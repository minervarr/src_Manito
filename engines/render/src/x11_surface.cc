// SPDX-License-Identifier: AGPL-3.0-or-later
// Fallback SurfaceProvider for GPUs whose Vulkan driver has no
// VK_EXT_headless_surface (the NVIDIA proprietary driver): an unmapped X11
// window. Nothing is ever presented or shown; only the swapchain exists.
#include "x11_surface.hh"

#ifdef MANITO_HAVE_X11
#include <X11/Xlib.h>
#include <vulkan/vulkan.h>

#include <cstdlib>
#include <stdexcept>

namespace manito::render {

struct X11Surface::Impl {
  Display* dpy = nullptr;
  Window win = 0;
};

X11Surface::X11Surface(uint32_t w, uint32_t h) : extent_{w, h}, impl_(new Impl) {
  impl_->dpy = XOpenDisplay(nullptr);
  if (!impl_->dpy) throw std::runtime_error("no headless Vulkan surface and no X11 display");
  impl_->win = XCreateSimpleWindow(impl_->dpy, DefaultRootWindow(impl_->dpy), 0, 0, w, h, 0, 0, 0);
  XSync(impl_->dpy, False);
}
X11Surface::~X11Surface() {
  if (impl_->dpy) {
    XDestroyWindow(impl_->dpy, impl_->win);
    XCloseDisplay(impl_->dpy);
  }
}
std::vector<const char*> X11Surface::instance_extensions() const { return {"VK_KHR_surface", "VK_KHR_xlib_surface"}; }
VceSurface X11Surface::create(VceInstance inst) {
  // Opaque handle <-> Vulkan handle (what renderer_vk.hh does; that header
  // is not included here because it pulls in canvas.hh, whose `struct Font`
  // clashes with Xlib's `Font` typedef).
  VkInstance instance = static_cast<VkInstance>(inst);
  auto fn = reinterpret_cast<PFN_vkCreateXlibSurfaceKHR>(vkGetInstanceProcAddr(instance, "vkCreateXlibSurfaceKHR"));
  if (!fn) return 0;
  VkXlibSurfaceCreateInfoKHR ci{};
  ci.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
  ci.dpy = impl_->dpy;
  ci.window = impl_->win;
  VkSurfaceKHR s = VK_NULL_HANDLE;
  if (fn(instance, &ci, nullptr, &s) != VK_SUCCESS) return 0;
#if VK_USE_64_BIT_PTR_DEFINES
  return reinterpret_cast<VceSurface>(s);
#else
  return static_cast<VceSurface>(s);
#endif
}
bool x11_available() { Display* d = XOpenDisplay(nullptr); if (d) XCloseDisplay(d); return d != nullptr; }
}  // namespace manito::render
#else
#include <stdexcept>
namespace manito::render {
struct X11Surface::Impl {};
X11Surface::X11Surface(uint32_t w, uint32_t h) : extent_{w, h} { throw std::runtime_error("built without X11"); }
X11Surface::~X11Surface() = default;
std::vector<const char*> X11Surface::instance_extensions() const { return {}; }
VceSurface X11Surface::create(VceInstance) { return 0; }
bool x11_available() { return false; }
}  // namespace manito::render
#endif
