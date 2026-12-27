// SPDX-License-Identifier: AGPL-3.0-or-later
// The platform seam of the frame renderer. It uses VK_EXT_headless_surface where the driver has it; a program on a
// system whose driver lacks it (NVIDIA proprietary) installs its own surface here before creating a FrameRenderer.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>

#include "platform.hh"

namespace manito::render {

// Returns nullptr when this system cannot provide one.
using SurfaceFactory = std::function<std::unique_ptr<SurfaceProvider>(uint32_t width, uint32_t height)>;

inline SurfaceFactory& fallback_surface() {
  static SurfaceFactory factory;
  return factory;
}

}  // namespace manito::render
