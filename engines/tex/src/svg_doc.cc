// SPDX-License-Identifier: AGPL-3.0-or-later
// Reads the small subset of SVG that `dvisvgm --no-fonts` writes: glyph
// <path id d> in <defs>, <use x y href> placements and <rect> rules.
#include <cstdlib>
#include <map>
#include <string>

#include "manito/path/svg_path.hh"
#include "manito/tex/mathtex.hh"

namespace manito::tex {

namespace {
// Value of attribute `name` in the tag text `tag`, or empty.
std::string attr(std::string_view tag, std::string_view name) {
  size_t pos = 0;
  while ((pos = tag.find(name, pos)) != std::string_view::npos) {
    const bool boundary = pos == 0 || tag[pos - 1] == ' ' || tag[pos - 1] == '\n' ||
                          tag[pos - 1] == '\t' || tag[pos - 1] == ':';
    size_t q = pos + name.size();
    if (boundary && q < tag.size() && tag[q] == '=') {
      ++q;
      if (q < tag.size() && (tag[q] == '\'' || tag[q] == '"')) {
        const char quote = tag[q++];
        const size_t e = tag.find(quote, q);
        if (e != std::string_view::npos) return std::string(tag.substr(q, e - q));
      }
    }
    pos += name.size();
  }
  return {};
}
double num(const std::string& s) { return s.empty() ? 0.0 : std::strtod(s.c_str(), nullptr); }
}  // namespace

bool svg_to_paths(std::string_view svg, std::vector<path::Path>& out) {
  out.clear();
  std::map<std::string, path::Path> defs;
  size_t i = 0;
  while ((i = svg.find('<', i)) != std::string_view::npos) {
    const size_t e = svg.find('>', i);
    if (e == std::string_view::npos) break;
    const std::string_view tag = svg.substr(i, e - i + 1);
    i = e + 1;
    if (tag.rfind("<path", 0) == 0) {
      const std::string id = attr(tag, "id"), d = attr(tag, "d");
      path::Path p;
      if (!id.empty() && path::parse_svg_path(d, p)) defs[id] = std::move(p);
    } else if (tag.rfind("<use", 0) == 0) {
      std::string href = attr(tag, "href");  // matches xlink:href too
      if (!href.empty() && href[0] == '#') href.erase(0, 1);
      auto it = defs.find(href);
      if (it == defs.end()) continue;
      out.push_back(path::transform(
          it->second, path::Affine::translate(num(attr(tag, "x")), num(attr(tag, "y")))));
    } else if (tag.rfind("<rect", 0) == 0) {
      const double x = num(attr(tag, "x")), y = num(attr(tag, "y"));
      const double w = num(attr(tag, "width")), h = num(attr(tag, "height"));
      if (w > 0 && h > 0) out.push_back(path::rectangle(x, y, x + w, y + h));
    }
  }
  return !out.empty();
}

}  // namespace manito::tex
