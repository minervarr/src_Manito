// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/path/sample.hh"

#include <algorithm>

namespace manito::path {

namespace {
struct Sampler {
  const std::function<double(double)>& f;
  const SampleOptions& o;
  std::vector<Vec2> out;  // x increasing; y may be NaN (invalid)

  bool valid(double y) const { return std::isfinite(y) && y >= o.y_min && y <= o.y_max; }

  void refine(double a, double fa, double b, double fb, int depth) {
    const double m = 0.5 * (a + b);
    const double q1 = 0.5 * (a + m), q3 = 0.5 * (m + b);
    const double f1 = f(q1), fm = f(m), f3 = f(q3);
    const bool all_ok = valid(fa) && valid(fb) && valid(f1) && valid(fm) && valid(f3);
    bool split;
    if (all_ok) {
      const double t = o.tolerance;
      split = std::fabs(f1 - (0.75 * fa + 0.25 * fb)) > t || std::fabs(fm - 0.5 * (fa + fb)) > t ||
              std::fabs(f3 - (0.25 * fa + 0.75 * fb)) > t;
    } else {
      // Something invalid inside: look for the edge, unless nothing at all is valid.
      split = valid(fa) || valid(fb) || valid(f1) || valid(fm) || valid(f3);
    }
    if (split && depth < o.max_depth && b - a > 0) {
      refine(a, fa, m, fm, depth + 1);
      refine(m, fm, b, fb, depth + 1);
    } else {
      out.push_back({b, fb});
    }
  }
};
}  // namespace

std::vector<std::vector<Vec2>> sample_adaptive(const std::function<double(double)>& f,
                                               double x0, double x1, const SampleOptions& opt) {
  std::vector<std::vector<Vec2>> runs;
  if (!(x1 > x0)) return runs;
  const int n = std::max(opt.initial_intervals, 1);
  Sampler s{f, opt, {}};
  double xa = x0, fa = f(x0);
  s.out.push_back({xa, fa});
  for (int i = 1; i <= n; ++i) {
    const double xb = i == n ? x1 : x0 + (x1 - x0) * i / n;
    const double fb = f(xb);
    s.refine(xa, fa, xb, fb, 0);
    xa = xb;
    fa = fb;
  }
  std::vector<Vec2> cur;
  auto flush = [&] {
    if (cur.size() >= 2) runs.push_back(std::move(cur));
    cur.clear();
  };
  for (const Vec2& p : s.out) {
    if (s.valid(p.y)) cur.push_back(p);
    else flush();
  }
  flush();
  return runs;
}

Path runs_to_path(const std::vector<std::vector<Vec2>>& runs) {
  Path p;
  for (const auto& r : runs) {
    Path one = polyline_path(r, false);
    for (Contour& c : one.contours) p.contours.push_back(std::move(c));
  }
  return p;
}

}  // namespace manito::path
