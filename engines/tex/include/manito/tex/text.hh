// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "manito/path/path.hh"

namespace manito::tex {

// A font offered by fontconfig (or any other source), for select_font().
// `spacing` is fontconfig's value: 0 or unset = proportional, 90 = dual,
// 100 = mono, 110 = charcell. `lang` is fontconfig's '|'-separated language list.
struct FontCandidate {
  std::string path;
  std::string family;
  int spacing = 0;
  std::string lang;
};

// True when a face is fit for Latin text: proportional (spacing < 90, so
// neither mono, charcell nor the dual-width CJK faces such as IPAMincho), not a
// CJK face (lists ja, ko or zh*) and it covers English.
bool font_candidate_ok(const FontCandidate& c);

// Path of the first acceptable candidate, in the given order; empty if none.
// Pure (no fontconfig, no file access): the candidates are injected.
std::string select_font(const std::vector<FontCandidate>& candidates);

// Default face: $MANITO_FONT if set (used as is), else the first fontconfig
// serif that select_font() accepts (the system serif is what Manim's Text
// resolves to, minus monospaced and CJK hits), else the Latin Modern Roman
// bundled with the font engine, else a named proportional face (Latin Modern
// Roman, DejaVu Serif, Liberation Serif), else a short list of common files.
// Empty when none is found.
std::string default_font_path();

// One path per visible glyph (spaces produce none), in world units with y up,
// baseline at y=0 and the layout starting at x=0. `font_size` follows Manim's
// scale: an em is font_size/100 world units (48 -> 0.48). Shaped with HarfBuzz
// when it was found at build time (GPOS kerning, ligatures, mark positioning,
// right-to-left runs); otherwise font_core advances plus GPOS pair kerning.
// Outlines come from a process-wide vfe::OutlineCache: each font file is opened
// once and each glyph decomposed once. Returns false when the font cannot be
// loaded.
bool text_glyphs(std::string_view utf8, const std::string& font_path, double font_size,
                 std::vector<path::Path>& out);

}  // namespace manito::tex
