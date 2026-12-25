// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/path/path.hh"

#include <algorithm>
#include <cmath>

namespace manito::path {

namespace {
constexpr double kPi = 3.14159265358979323846;

struct Cubic {
  Vec2 p0, p1, p2, p3;
};

Vec2 lerp(Vec2 a, Vec2 b, double t) { return a + (b - a) * t; }

Vec2 eval(const Cubic& c, double t) {
  const Vec2 a = lerp(c.p0, c.p1, t), b = lerp(c.p1, c.p2, t), d = lerp(c.p2, c.p3, t);
  return lerp(lerp(a, b, t), lerp(b, d, t), t);
}

// Sub-curve of c over [t0,t1] (de Casteljau, twice).
Cubic sub(const Cubic& c, double t0, double t1) {
  auto split_right = [](const Cubic& q, double t) {  // keeps [t,1]
    const Vec2 a = lerp(q.p0, q.p1, t), b = lerp(q.p1, q.p2, t), d = lerp(q.p2, q.p3, t);
    const Vec2 e = lerp(a, b, t), f = lerp(b, d, t);
    return Cubic{lerp(e, f, t), f, d, q.p3};
  };
  auto split_left = [](const Cubic& q, double t) {  // keeps [0,t]
    const Vec2 a = lerp(q.p0, q.p1, t), b = lerp(q.p1, q.p2, t), d = lerp(q.p2, q.p3, t);
    const Vec2 e = lerp(a, b, t), f = lerp(b, d, t);
    return Cubic{q.p0, a, e, lerp(e, f, t)};
  };
  Cubic r = t0 > 0 ? split_right(c, t0) : c;
  if (t1 < 1) {
    const double u = t0 < 1 ? (t1 - t0) / (1 - t0) : 1.0;
    r = split_left(r, u);
  }
  return r;
}

Cubic segment(const Contour& c, size_t i) {
  return {c.pts[3 * i], c.pts[3 * i + 1], c.pts[3 * i + 2], c.pts[3 * i + 3]};
}

void append(Contour& c, const Cubic& q) {
  if (c.pts.empty()) c.pts.push_back(q.p0);
  c.pts.push_back(q.p1);
  c.pts.push_back(q.p2);
  c.pts.push_back(q.p3);
}

double len(Vec2 v) { return std::hypot(v.x, v.y); }
}  // namespace

size_t Path::segments() const {
  size_t n = 0;
  for (const Contour& c : contours) n += c.segments();
  return n;
}

Path arc(Vec2 center, double radius, double start_angle, double angle) {
  Path p;
  if (angle == 0 || radius == 0) return p;
  const int n = std::max(1, static_cast<int>(std::ceil(std::fabs(angle) / (kPi / 2) - 1e-9)));
  const double step = angle / n;
  const double k = 4.0 / 3.0 * std::tan(step / 4.0);
  Contour c;
  for (int i = 0; i < n; ++i) {
    const double a0 = start_angle + step * i, a1 = a0 + step;
    const Vec2 p0{center.x + radius * std::cos(a0), center.y + radius * std::sin(a0)};
    const Vec2 p3{center.x + radius * std::cos(a1), center.y + radius * std::sin(a1)};
    const Vec2 p1{p0.x - k * radius * std::sin(a0), p0.y + k * radius * std::cos(a0)};
    const Vec2 p2{p3.x + k * radius * std::sin(a1), p3.y - k * radius * std::cos(a1)};
    append(c, {p0, p1, p2, p3});
  }
  c.closed = std::fabs(std::fabs(angle) - 2 * kPi) < 1e-9;
  p.contours.push_back(std::move(c));
  return p;
}

Path polyline_path(const std::vector<Vec2>& pts, bool closed) {
  PathBuilder b;
  if (pts.empty()) return {};
  b.move_to(pts[0]);
  for (size_t i = 1; i < pts.size(); ++i) b.line_to(pts[i]);
  if (closed) b.close();
  return b.finish();
}

Path rectangle(double x0, double y0, double x1, double y1) {
  return polyline_path({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, true);
}

void PathBuilder::move_to(Vec2 p) {
  path_.contours.emplace_back();
  path_.contours.back().pts.push_back(p);
  cur_ = start_ = p;
  open_ = true;
}
void PathBuilder::line_to(Vec2 p) {
  if (!open_) move_to(cur_);
  cubic_to(lerp(cur_, p, 1.0 / 3), lerp(cur_, p, 2.0 / 3), p);
}
void PathBuilder::quad_to(Vec2 c, Vec2 p) {
  cubic_to(cur_ + (c - cur_) * (2.0 / 3), p + (c - p) * (2.0 / 3), p);
}
void PathBuilder::cubic_to(Vec2 c1, Vec2 c2, Vec2 p) {
  if (!open_) move_to(cur_);
  Contour& k = path_.contours.back();
  k.pts.push_back(c1);
  k.pts.push_back(c2);
  k.pts.push_back(p);
  cur_ = p;
}
void PathBuilder::close() {
  if (!open_) return;
  if (len(cur_ - start_) > 1e-12) line_to(start_);
  path_.contours.back().closed = true;
  cur_ = start_;
  open_ = false;  // a following segment starts a new contour at the start point
}
Path PathBuilder::finish() {
  // Drop contours that never got a segment.
  auto& cs = path_.contours;
  cs.erase(std::remove_if(cs.begin(), cs.end(),
                          [](const Contour& c) { return c.segments() == 0; }),
           cs.end());
  open_ = false;
  return std::move(path_);
}

Path transform(const Path& p, const Affine& m) {
  Path r = p;
  for (Contour& c : r.contours)
    for (Vec2& q : c.pts) q = m.apply(q);
  return r;
}

std::vector<Polyline> flatten(const Path& p, double tol) {
  std::vector<Polyline> out;
  for (const Contour& c : p.contours) {
    if (c.segments() == 0) continue;
    Polyline pl;
    pl.closed = c.closed;
    pl.pts.push_back(c.pts[0]);
    for (size_t i = 0; i < c.segments(); ++i) {
      const Cubic q = segment(c, i);
      const double dd = std::max(len(q.p0 - q.p1 * 2.0 + q.p2), len(q.p1 - q.p2 * 2.0 + q.p3));
      int n = static_cast<int>(std::ceil(std::sqrt(6.0 * dd / (8.0 * std::max(tol, 1e-12)))));
      n = std::clamp(n, 1, 256);
      for (int k = 1; k <= n; ++k) pl.pts.push_back(eval(q, static_cast<double>(k) / n));
    }
    if (pl.closed && pl.pts.size() > 1 && len(pl.pts.front() - pl.pts.back()) < 1e-9)
      pl.pts.pop_back();
    out.push_back(std::move(pl));
  }
  return out;
}

Bounds bounds(const Path& p) {
  Bounds b;
  for (const Polyline& pl : flatten(p, 1e-3)) {
    for (Vec2 q : pl.pts) {
      if (!b.valid) { b.min = b.max = q; b.valid = true; continue; }
      b.min.x = std::min(b.min.x, q.x); b.min.y = std::min(b.min.y, q.y);
      b.max.x = std::max(b.max.x, q.x); b.max.y = std::max(b.max.y, q.y);
    }
  }
  return b;
}

Path partial(const Path& p, double a, double b) {
  a = std::clamp(a, 0.0, 1.0);
  b = std::clamp(b, 0.0, 1.0);
  if (a <= 0 && b >= 1) return p;
  Path r;
  const size_t total = p.segments();
  if (total == 0 || b <= a) return r;
  const double lo = a * static_cast<double>(total), hi = b * static_cast<double>(total);
  size_t base = 0;
  for (const Contour& c : p.contours) {
    const size_t n = c.segments();
    // Segments [base, base+n) of the whole sequence, global span [lo,hi).
    const double cl = std::max(lo, static_cast<double>(base));
    const double ch = std::min(hi, static_cast<double>(base + n));
    if (ch > cl) {
      Contour out;
      for (size_t i = 0; i < n; ++i) {
        const double s0 = static_cast<double>(base + i), s1 = s0 + 1;
        const double t0 = std::clamp(cl - s0, 0.0, 1.0), t1 = std::clamp(ch - s0, 0.0, 1.0);
        if (t1 - t0 <= 1e-12 || s1 <= cl || s0 >= ch) continue;
        append(out, sub(segment(c, i), t0, t1));
      }
      // Whole contour kept -> keep its closed flag; a cut contour is open.
      out.closed = c.closed && cl <= static_cast<double>(base) && ch >= static_cast<double>(base + n);
      if (out.segments() > 0) r.contours.push_back(std::move(out));
    }
    base += n;
  }
  return r;
}

Path interpolate(const Path& a, const Path& b, double t) {
  if (a.contours.size() != b.contours.size()) return a;
  Path r = a;
  for (size_t i = 0; i < r.contours.size(); ++i) {
    if (a.contours[i].pts.size() != b.contours[i].pts.size()) return a;
    for (size_t k = 0; k < r.contours[i].pts.size(); ++k)
      r.contours[i].pts[k] = lerp(a.contours[i].pts[k], b.contours[i].pts[k], t);
  }
  return r;
}

}  // namespace manito::path
