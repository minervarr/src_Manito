// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <string_view>

#include "manito/path/path.hh"

namespace manito::path {

// Parses an SVG path `d` attribute: M m L l H h V v C c S s Q q T t Z z.
// SVG is y-down; the result keeps the SVG coordinates as written (callers
// flip y when they map into world space). Arcs (A/a) are not supported and
// fail the parse. Returns false on malformed input; `out` is then unspecified.
bool parse_svg_path(std::string_view d, Path& out);

}  // namespace manito::path
