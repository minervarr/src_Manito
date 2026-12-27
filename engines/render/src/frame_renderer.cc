// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/render/frame_renderer.hh"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vulkan/vulkan.h>
#include <stdexcept>
#include <utility>

#include "asset_io.hh"
#include "headless.hh"
#include "renderer.hh"
#include "renderer_vk.hh"
#include "asset_reader.hh"
#include "exact_gpu.hh"
#ifdef MANITO_HAVE_VKC
#include <vkc/context.hh>
#endif
#include "manito/render/surface.hh"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

namespace manito::render {

namespace {
struct RootReader : AssetReader {
  std::string root;
  explicit RootReader(std::string r) : root(std::move(r)) {}
  bool read(const char* path, std::vector<uint8_t>& out) override {
    std::string full = path;
    if (path[0] != '/') full = root + path;
    FILE* f = std::fopen(full.c_str(), "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    long n = std::ftell(f);
    if (n < 0) { std::fclose(f); return false; }
    std::fseek(f, 0, SEEK_SET);
    out.resize(static_cast<size_t>(n));
    size_t got = std::fread(out.data(), 1, out.size(), f);
    std::fclose(f);
    return got == out.size() && !out.empty();
  }
};
}  // namespace

struct FrameRenderer::Impl {
  RootReader assets;
  std::unique_ptr<SurfaceProvider> surface;
  Renderer renderer;
  Layers layers;
  FrameRenderer::Timing timing;
#ifdef MANITO_HAVE_VKC
  std::unique_ptr<vkc::Device> exact_device;  // adopted from `renderer`; must die before it
#endif
  // Frame reuse: the output is a pure function of the three draw lists (and the
  // fill grid), so an identical list gives identical pixels without the GPU.
  Layers prev;
  std::vector<uint8_t> prev_rgba;
  uint32_t prev_w = 0, prev_h = 0;
  bool have_prev = false;
  Path prev_path = Path::Ordered;
  // Headless surface when the driver has one (Mesa); otherwise the one the platform installed
  // (manito/render/surface.hh). MANITO_SURFACE=platform forces the installed one.
  static std::unique_ptr<SurfaceProvider> make_surface(uint32_t w, uint32_t h) {
    const char* force = std::getenv("MANITO_SURFACE");
    const bool want_platform = force && std::string(force) != "headless";
    if (!want_platform && headless_surface_supported()) return std::make_unique<HeadlessSurfaceProvider>(w, h);
    if (fallback_surface()) {
      if (auto surface = fallback_surface()(w, h)) return surface;
    }
    throw std::runtime_error("VK_EXT_headless_surface not available and no platform surface installed or usable");
  }
  Impl(uint32_t w, uint32_t h, const std::string& root)
      : assets(root), surface(make_surface(w, h)), renderer(*surface, assets, 3) {
    renderer.setPresentEnabled(false);
    renderer.setFillGrid(4);
  }
};

FrameRenderer::FrameRenderer(uint32_t w, uint32_t h, std::string root) {
  impl_ = std::make_unique<Impl>(w, h, root);
}
FrameRenderer::~FrameRenderer() = default;

bool FrameRenderer::init_exact_gpu(vfe::exact::Rasterizer& r, std::string* why) {
#ifdef MANITO_HAVE_VKC
  const vce::vk::DeviceInterop info = vce::vk::deviceInterop(impl_->renderer);
  vkc::ExternalDevice ext;
  ext.get_instance_proc_addr = reinterpret_cast<void*>(info.getInstanceProcAddr);
  ext.instance = info.instance;
  ext.physical_device = info.physicalDevice;
  ext.device = info.device;
  ext.queue_family = info.queueFamily;
  ext.queue_index = info.queueIndex;
  ext.timeline_semaphore = info.enabled.timelineSemaphore;
  ext.fp64 = info.enabled.shaderFloat64;
  ext.int64 = info.enabled.shaderInt64;
  ext.int16 = info.enabled.shaderInt16;
  ext.int8 = info.enabled.shaderInt8;
  ext.storage_16bit = info.enabled.storage16bit;
  ext.storage_8bit = info.enabled.storage8bit;
  ext.buffer_device_address = info.enabled.bufferDeviceAddress;
  ext.memory_budget = info.enabled.memoryBudget;
  ext.cache_dir = "-";
  std::vector<vkc::Advisory> adv;
  auto imp = vkc::import_device(ext, &adv);
  if (!imp.ok()) {
    if (why) *why = "vk_compute refused the renderer's device: " + imp.status().message;
    return false;
  }
  impl_->exact_device = std::move(imp.value());
  struct Fwd final : vfe::AssetReader {  // the canvas reader and the font engine's are distinct types
    ::AssetReader& in;
    explicit Fwd(::AssetReader& i) : in(i) {}
    bool read(const char* path, std::vector<uint8_t>& out) override { return in.read(path, out); }
  } exact_assets(impl_->assets);
  if (!r.initGpu(impl_->exact_device.get(), exact_assets, why)) { impl_->exact_device.reset(); return false; }
  return true;
#else
  (void)r;
  if (why) *why = "built without vk_compute";
  return false;
#endif
}

const FrameRenderer::Timing& FrameRenderer::last_timing() const { return impl_->timing; }

void FrameRenderer::set_fill_grid(int n) {
  impl_->renderer.setFillGrid(n);
  impl_->have_prev = false;
}

uint32_t FrameRenderer::width() const { return impl_->renderer.width(); }
uint32_t FrameRenderer::height() const { return impl_->renderer.height(); }
std::string FrameRenderer::device_name() const { return impl_->renderer.deviceName(); }

// Asks the Vulkan loader for the device the renderer picked (matched by name;
// the framework only exposes the name) and reads its ids and driver info.
std::string FrameRenderer::fingerprint() const {
  const std::string name = device_name();
  VkApplicationInfo app{};
  app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
  app.apiVersion = VK_API_VERSION_1_1;
  VkInstanceCreateInfo ci{};
  ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
  ci.pApplicationInfo = &app;
  VkInstance inst = VK_NULL_HANDLE;
  std::string out = "name=" + name;
  if (vkCreateInstance(&ci, nullptr, &inst) != VK_SUCCESS) return out;
  uint32_t n = 0;
  vkEnumeratePhysicalDevices(inst, &n, nullptr);
  std::vector<VkPhysicalDevice> devs(n);
  vkEnumeratePhysicalDevices(inst, &n, devs.data());
  for (VkPhysicalDevice d : devs) {
    VkPhysicalDeviceDriverProperties drv{};
    drv.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES;
    VkPhysicalDeviceProperties2 p2{};
    p2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    p2.pNext = &drv;
    vkGetPhysicalDeviceProperties2(d, &p2);
    if (name != p2.properties.deviceName) continue;
    char buf[1024];
    std::snprintf(buf, sizeof buf, "vendor=0x%04x device=0x%04x name=%s driver=%s %s driverVersion=0x%08x api=%u.%u.%u",
                  p2.properties.vendorID, p2.properties.deviceID, p2.properties.deviceName, drv.driverName,
                  drv.driverInfo, p2.properties.driverVersion, VK_API_VERSION_MAJOR(p2.properties.apiVersion),
                  VK_API_VERSION_MINOR(p2.properties.apiVersion), VK_API_VERSION_PATCH(p2.properties.apiVersion));
    out = buf;
    break;
  }
  vkDestroyInstance(inst, nullptr);
  return out;
}

bool FrameRenderer::render(const std::function<void(Canvas&)>& draw, Frame& out, Path path) {
  Layers& l = impl_->layers;
  l.curves.clear();
  l.shapes.clear();
  l.front_shapes.clear();
  Canvas canvas(l.curves, width(), height(), 0, 0, 0, 0);
  if (path == Path::Fast) canvas.useShapes(&l.shapes);
  auto now = [] { return std::chrono::steady_clock::now(); };
  auto ns = [](auto a, auto b) { return (int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(b - a).count(); };
  const auto t0 = now();
  draw(canvas);
  const auto t1 = now();
  Impl& I = *impl_;
  if (I.have_prev && I.prev_path == path && !std::getenv("MANITO_NO_REUSE") && l.curves == I.prev.curves &&
      l.shapes == I.prev.shapes && l.front_shapes == I.prev.front_shapes) {
    // Same draw lists as the last frame: reuse its pixels (bit-identical).
    out.rgba = I.prev_rgba;
    out.width = I.prev_w;
    out.height = I.prev_h;
    I.timing = {ns(t0, t1), 0, 0, true};
    return true;
  }
  I.renderer.draw(l.curves, 0, {}, {}, {}, l.shapes, l.front_shapes);
  const auto t2 = now();
  const bool ok = I.renderer.readbackLastFrame(out.rgba, out.width, out.height);
  const auto t3 = now();
  I.timing = {ns(t0, t1), ns(t1, t2), ns(t2, t3), false};
  I.have_prev = ok;
  if (ok) {
    I.prev.curves.swap(l.curves);  // l is cleared at the next render anyway
    I.prev.shapes.swap(l.shapes);
    I.prev.front_shapes.swap(l.front_shapes);
    I.prev_path = path;
    I.prev_rgba = out.rgba;
    I.prev_w = out.width;
    I.prev_h = out.height;
  }
  return ok;
}

bool write_png(const std::string& path, const Frame& f) {
  return stbi_write_png(path.c_str(), (int)f.width, (int)f.height, 4,
                        f.rgba.data(), (int)(f.width * 4)) != 0;
}

}  // namespace manito::render
