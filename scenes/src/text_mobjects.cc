// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/scenes/text_mobjects.hh"

#include <stdexcept>

#include "manito/tex/mathtex.hh"
#include "manito/tex/text.hh"

namespace manito::scenes {

scene::MobPtr Text(const std::string& s, double font_size, scene::Color c) {
  std::vector<path::Path> glyphs;
  if (!tex::text_glyphs(s, tex::default_font_path(), font_size, glyphs))
    throw std::runtime_error("no usable font (set MANITO_FONT to a .ttf/.otf)");
  scene::MobPtr m = scene::make_glyph_group(glyphs, c);
  m->move_to({0, 0});
  return m;
}

scene::MobPtr MathTex(const std::string& latex, double font_size, scene::Color c) {
  std::vector<path::Path> glyphs;
  std::string err;
  if (!tex::math_glyphs(latex, font_size, glyphs, err)) throw std::runtime_error(err);
  scene::MobPtr m = scene::make_glyph_group(glyphs, c);
  m->move_to({0, 0});
  return m;
}

}  // namespace manito::scenes
