// SPDX-License-Identifier: AGPL-3.0-or-later
// Third shipped scene: axes with ticks and arrow tips, y = sin(x) drawn with
// Create, and a LaTeX label next to the curve.
#pragma once
#include "manito/scene/scene.hh"

namespace manito::scenes {

class GraphDemo : public scene::Scene {
 public:
  scene::Color bg = scene::rgb8(0x0b0f19);
  void construct() override;
};

}  // namespace manito::scenes
