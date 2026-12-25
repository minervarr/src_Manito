// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <string>

#include "manito/scene/mobject.hh"

namespace manito::scenes {

// Manim's Text(str, font_size=...): centred at the origin. Throws
// std::runtime_error when no font is available.
scene::MobPtr Text(const std::string& s, double font_size = 48,
                   scene::Color c = scene::palette::WHITE);
// Manim's MathTex(latex, color=...): centred at the origin, one child per
// glyph or rule. Throws std::runtime_error when LaTeX fails.
scene::MobPtr MathTex(const std::string& latex, double font_size = 48,
                      scene::Color c = scene::palette::WHITE);

}  // namespace manito::scenes
