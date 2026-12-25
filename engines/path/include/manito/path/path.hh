// SPDX-License-Identifier: AGPL-3.0-or-later
// Bezier paths in world coordinates (y up). Every segment is stored as a cubic
// (lines and quadratics are elevated), so interpolation, partial paths and
// flattening share one code path.
#pragma once
#include <cstddef>
#include <vector>

namespace manito::path {

struct Vec2 {
  double x = 0, y = 0;
};
inline Vec2 operator+(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
inline Vec2 operator-(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
inline Vec2 operator*(Vec2 a, double s) { return {a.x * s, a.y * s}; }

// 2x3 affine map: (x,y) -> (a*x + c*y + tx, b*x + d*y + ty).
struct Affine {
  double a = 1, b = 0, c = 0, d = 1, tx = 0, ty = 0;
  Vec2 apply(Vec2 p) const { return {a * p.x + c * p.y + tx, b * p.x + d * p.y + ty}; }
  static Affine translate(double x, double y) { return {1, 0, 0, 1, x, y}; }
  static Affine scale(double sx, double sy) { return {sx, 0, 0, sy, 0, 0}; }
  // Scale about a point.
  static Affine scale_about(double s, Vec2 p) {
    return {s, 0, 0, s, p.x - s * p.x, p.y - s * p.y};
  }
};

// pts = start + 3 control points per cubic segment (size == 1 + 3n, or empty).
struct Contour {
  std::vector<Vec2> pts;
  bool closed = false;
  size_t segments() const { return pts.size() >= 4 ? (pts.size() - 1) / 3 : 0; }
};

struct Path {
  std::vector<Contour> contours;
  bool empty() const { return contours.empty(); }
  size_t segments() const;
};

struct Polyline {
  std::vector<Vec2> pts;
  bool closed = false;
};

struct Bounds {
  Vec2 min{0, 0}, max{0, 0};
  bool valid = false;
  Vec2 center() const { return (min + max) * 0.5; }
  double width() const { return max.x - min.x; }
  double height() const { return max.y - min.y; }
};

// ---- builders ----
// Circular arc. `angle` may be negative; each piece covers at most 90 degrees.
Path arc(Vec2 center, double radius, double start_angle, double angle);
// Closed axis-aligned rectangle, counter-clockwise (y up).
Path rectangle(double x0, double y0, double x1, double y1);
Path polyline_path(const std::vector<Vec2>& pts, bool closed);

// ---- path builder for imperative construction (used by the SVG parser) ----
class PathBuilder {
 public:
  void move_to(Vec2 p);
  void line_to(Vec2 p);
  void quad_to(Vec2 c, Vec2 p);
  void cubic_to(Vec2 c1, Vec2 c2, Vec2 p);
  void close();
  Vec2 current() const { return cur_; }
  Vec2 start() const { return start_; }
  Path finish();

 private:
  Path path_;
  Vec2 cur_, start_;
  bool open_ = false;
};

// ---- operations ----
Path transform(const Path& p, const Affine& m);
// Flatten to polylines so that no point deviates more than `tolerance`.
std::vector<Polyline> flatten(const Path& p, double tolerance);
Bounds bounds(const Path& p);
// The portion between fractions [a,b] of the segment sequence (Manim's
// pointwise_become_partial: every cubic counts the same). a=0,b=1 returns p.
Path partial(const Path& p, double a, double b);
// Linear blend of two paths with identical topology; returns `a` otherwise.
Path interpolate(const Path& a, const Path& b, double t);

}  // namespace manito::path
