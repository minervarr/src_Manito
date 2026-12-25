// SPDX-License-Identifier: AGPL-3.0-or-later
// Second shipped scene: the quadratic formula next to its parabola. It exists
// to exercise what FibonacciSpiral does not: a stroke-only Bezier curve,
// several MathTex pieces (\frac, \sqrt, \pm), the shift animation, and a
// backing rectangle placed under the text (ADR 0001).
#pragma once
#include "manito/scene/scene.hh"

namespace manito::scenes {

class QuadraticFormula : public scene::Scene {
 public:
  scene::Color bg = scene::rgb8(0x0b0f19);
  void construct() override;
};

}  // namespace manito::scenes
