// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "platform.hh"

namespace manito::render {
class X11Surface : public SurfaceProvider {
 public:
  X11Surface(uint32_t w, uint32_t h);
  ~X11Surface() override;
  std::vector<const char*> instance_extensions() const override;
  VceSurface create(VceInstance instance) override;
  SurfaceExtent extent() const override { return extent_; }
 private:
  struct Impl;
  SurfaceExtent extent_;
  std::unique_ptr<Impl> impl_;
};
bool x11_available();
}  // namespace manito::render
