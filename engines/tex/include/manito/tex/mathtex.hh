// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "manito/path/path.hh"

namespace manito::tex {

// Parsed dvisvgm output (also usable on its own for tests): one path per
// placed glyph or rule, in SVG units (y down), already positioned.
bool svg_to_paths(std::string_view svg, std::vector<path::Path>& out);

// Compiles `latex_math` (the body of an align* environment) with `latex` and
// `dvisvgm`, parses the result and returns one path per glyph/rule in world
// units, y up, with the origin at the left end of the first baseline-ish point
// (the caller centres it). `font_size` follows Manim: an SVG unit (1 pt) is
// font_size/960 world units. Results are cached on disk under `cache_dir`
// (default $MANITO_CACHE or ~/.cache/manito/tex), keyed by a hash of the TeX.
// Returns false, with a message in `error`, when LaTeX fails.
bool math_glyphs(std::string_view latex_math, double font_size,
                 std::vector<path::Path>& out, std::string& error,
                 const std::string& cache_dir = "");

}  // namespace manito::tex
