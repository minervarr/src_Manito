// SPDX-License-Identifier: AGPL-3.0-or-later
// Offline frame renderer: a headless Vulkan surface plus the vk_canvas
// Renderer. The caller draws into a Canvas each frame and gets RGBA8 back.
// No window, no compositor, no resolution or frame-rate limit of its own.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "canvas.hh"

namespace vfe::exact { class Rasterizer; }

namespace manito::render {

struct Frame {
  std::vector<uint8_t> rgba;  // tightly packed, row-major, top row first
  uint32_t width = 0, height = 0;
};

// What a draw callback fills. Pass the vectors to the Canvas it builds.
struct Layers {
  std::vector<float> curves;       // winding fills + capsules
  std::vector<float> shapes;       // SDF shapes (painter order)
  std::vector<float> front_shapes; // SDF layer above the winding fills
};

// Which pipeline carries SDF primitives.
//  Ordered: everything goes through the compute pass, so rects, strokes and
//           fills composite in strict draw order (translucent fills stack).
//  Fast:    rects/strokes use the SDF shape quads, drawn below the compute
//           layer (the older behaviour, see ADR 0001).
enum class Path { Ordered, Fast };

class FrameRenderer {
 public:
  // `asset_root` must contain shaders/*.spv (defaults to the build tree).
  FrameRenderer(uint32_t width, uint32_t height,
                std::string asset_root = MANITO_ASSET_ROOT);
  ~FrameRenderer();
  FrameRenderer(const FrameRenderer&) = delete;
  FrameRenderer& operator=(const FrameRenderer&) = delete;

  uint32_t width() const;
  uint32_t height() const;
  std::string device_name() const;
  // Identity of the GPU/driver that produces the pixels, one line: vendor and
  // device ids, name, driver name/info/version. Frames are only guaranteed
  // equal between equal fingerprints (see docs/parte.tex).
  std::string fingerprint() const;

  // Draws one frame. Returns false when the GPU path failed. When the draw
  // lists equal the previous frame's, the GPU is skipped and the previous
  // pixels are copied (bit-identical; MANITO_NO_REUSE=1 disables this).
  bool render(const std::function<void(Canvas&)>& draw, Frame& out,
              Path path = Path::Ordered);

  // Antialiasing grid for filled paths and glyphs (default 4: 16 samples on
  // the pixels a fill edge touches; 1 = hard edges, cheapest).
  void set_fill_grid(int n);

  // Nanoseconds of the last render(): the draw callback, the GPU record and
  // submit, and the GPU wait plus readback copy. Used by MANITO_PROFILE.
  struct Timing { int64_t callback_ns = 0, draw_ns = 0, readback_ns = 0; bool reused = false; };
  const Timing& last_timing() const;

  // Puts the font engine's Exact rasterizer on THIS renderer's Vulkan device (vk_compute imports it:
  // one device, no second context). True when `r` now runs on the GPU. False, with `*why`, when this
  // build has no vk_compute or the device is refused: `r` then stays on the CPU model, which gives the
  // same pixels within one byte. Call before the first render(); the device stays valid while this
  // FrameRenderer lives, so `r` must be destroyed first.
  bool init_exact_gpu(vfe::exact::Rasterizer& r, std::string* why = nullptr);

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

bool write_png(const std::string& path, const Frame& f);

}  // namespace manito::render
