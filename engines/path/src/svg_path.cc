// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/path/svg_path.hh"

#include <cctype>
#include <cstdlib>
#include <string>

namespace manito::path {

namespace {
struct Lexer {
  std::string_view s;
  size_t i = 0;
  void skip() {
    while (i < s.size() && (std::isspace(static_cast<unsigned char>(s[i])) || s[i] == ',')) ++i;
  }
  bool at_number() {
    skip();
    if (i >= s.size()) return false;
    const char c = s[i];
    return std::isdigit(static_cast<unsigned char>(c)) || c == '-' || c == '+' || c == '.';
  }
  bool number(double& v) {
    skip();
    if (i >= s.size()) return false;
    const std::string tmp(s.substr(i, 64));
    char* end = nullptr;
    v = std::strtod(tmp.c_str(), &end);
    if (end == tmp.c_str()) return false;
    i += static_cast<size_t>(end - tmp.c_str());
    return true;
  }
};
}  // namespace

bool parse_svg_path(std::string_view d, Path& out) {
  Lexer lx{d};
  PathBuilder pb;
  Vec2 last_ctrl{};   // for S/T reflection
  char prev = 0;
  char cmd = 0;
  for (;;) {
    lx.skip();
    if (lx.i >= d.size()) break;
    const char c = d[lx.i];
    if (std::isalpha(static_cast<unsigned char>(c))) {
      cmd = c;
      ++lx.i;
      if (cmd == 'Z' || cmd == 'z') {
        pb.close();
        prev = 'z';
        continue;
      }
    } else if (cmd == 0 || cmd == 'Z' || cmd == 'z') {
      return false;
    }
    const bool rel = std::islower(static_cast<unsigned char>(cmd)) != 0;
    const Vec2 o = rel ? pb.current() : Vec2{0, 0};
    double v[6];
    auto get = [&](int n) {
      for (int k = 0; k < n; ++k)
        if (!lx.number(v[k])) return false;
      return true;
    };
    switch (cmd) {
      case 'M': case 'm':
        if (!get(2)) return false;
        pb.move_to({o.x + v[0], o.y + v[1]});
        cmd = rel ? 'l' : 'L';  // extra pairs are implicit line-tos
        break;
      case 'L': case 'l':
        if (!get(2)) return false;
        pb.line_to({o.x + v[0], o.y + v[1]});
        break;
      case 'H': case 'h':
        if (!get(1)) return false;
        pb.line_to({(rel ? o.x : 0) + v[0], pb.current().y});
        break;
      case 'V': case 'v':
        if (!get(1)) return false;
        pb.line_to({pb.current().x, (rel ? o.y : 0) + v[0]});
        break;
      case 'C': case 'c': {
        if (!get(6)) return false;
        const Vec2 c1{o.x + v[0], o.y + v[1]}, c2{o.x + v[2], o.y + v[3]},
            p{o.x + v[4], o.y + v[5]};
        pb.cubic_to(c1, c2, p);
        last_ctrl = c2;
        break;
      }
      case 'S': case 's': {
        if (!get(4)) return false;
        const Vec2 cur = pb.current();
        const bool chain = prev == 'C' || prev == 'c' || prev == 'S' || prev == 's';
        const Vec2 c1 = chain ? cur + (cur - last_ctrl) : cur;
        const Vec2 c2{o.x + v[0], o.y + v[1]}, p{o.x + v[2], o.y + v[3]};
        pb.cubic_to(c1, c2, p);
        last_ctrl = c2;
        break;
      }
      case 'Q': case 'q': {
        if (!get(4)) return false;
        const Vec2 q{o.x + v[0], o.y + v[1]}, p{o.x + v[2], o.y + v[3]};
        pb.quad_to(q, p);
        last_ctrl = q;
        break;
      }
      case 'T': case 't': {
        if (!get(2)) return false;
        const Vec2 cur = pb.current();
        const bool chain = prev == 'Q' || prev == 'q' || prev == 'T' || prev == 't';
        const Vec2 q = chain ? cur + (cur - last_ctrl) : cur;
        pb.quad_to(q, {o.x + v[0], o.y + v[1]});
        last_ctrl = q;
        break;
      }
      default:
        return false;  // arcs and anything unknown
    }
    prev = cmd;
    // After the first coordinate set of a command, further numbers repeat it.
    if (!lx.at_number()) continue;
  }
  out = pb.finish();
  return true;
}

}  // namespace manito::path
