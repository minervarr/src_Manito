// SPDX-License-Identifier: AGPL-3.0-or-later
// C++ port of animations/educationEnglish/scenes/fibonacci.py (Manim CE).
#pragma once
#include <array>
#include <string>
#include <vector>

#include "manito/scene/scene.hh"

namespace manito::scenes {

class FibonacciSpiral : public scene::Scene {
 public:
  int terms = 10;
  std::vector<scene::Color> palette = {
      scene::palette::BLUE_D,   scene::palette::TEAL_D,   scene::palette::GREEN_D,
      scene::palette::YELLOW_D, scene::palette::ORANGE,   scene::palette::RED_D,
      scene::palette::PURPLE_D};
  scene::Color spiral_color = scene::palette::GOLD;
  double square_time = 0.9;
  std::string title_text = "The Fibonacci Spiral";
  scene::Color bg = scene::rgb8(0x0b0f19);

  void construct() override;

  using Box = std::array<double, 4>;  // left, bottom, right, top
  static std::vector<Box> layout(const std::vector<long long>& fib);
};

class FibonacciShort : public FibonacciSpiral {
 public:
  FibonacciShort() {
    terms = 8;
    square_time = 0.5;
    spiral_color = scene::palette::TEAL;
    title_text = "Golden Spiral";
  }
};

}  // namespace manito::scenes
