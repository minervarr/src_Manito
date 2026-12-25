// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <cstdint>

namespace manito::scene {

struct Color {
  double r = 1, g = 1, b = 1;  // sRGB, 0..1
};

constexpr Color rgb8(uint32_t hex) {
  return {((hex >> 16) & 0xFF) / 255.0, ((hex >> 8) & 0xFF) / 255.0, (hex & 0xFF) / 255.0};
}

// Manim Community Edition palette (the subset scenes commonly use). Values
// follow Manim CE >= 0.18, checked against a real render of FibonacciSpiral
// (GREEN_D #77B05D and PURPLE_D #715582 differ from older releases).
namespace palette {
constexpr Color WHITE = rgb8(0xFFFFFF);
constexpr Color BLACK = rgb8(0x000000);
constexpr Color GREY_B = rgb8(0xBBBBBB);
constexpr Color BLUE_D = rgb8(0x29ABCA);
constexpr Color TEAL_D = rgb8(0x55C1A7);
constexpr Color TEAL = rgb8(0x5CD0B3);
constexpr Color GREEN_D = rgb8(0x77B05D);
constexpr Color YELLOW_D = rgb8(0xF4D345);
constexpr Color ORANGE = rgb8(0xFF862F);
constexpr Color RED_D = rgb8(0xE65A4C);
constexpr Color PURPLE_D = rgb8(0x715582);
constexpr Color GOLD = rgb8(0xF0AC5F);
}  // namespace palette

}  // namespace manito::scene
