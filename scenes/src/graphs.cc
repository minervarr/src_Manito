// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/scenes/graphs.hh"

#include <cmath>
#include <cstdio>

#include "manito/path/sample.hh"
#include "manito/scenes/text_mobjects.hh"

namespace manito::scenes {

using namespace scene;

namespace {
MobPtr stroke_only(Path p, Color c, double width) {
  auto m = std::make_shared<Mobject>();
  m->path = std::move(p);
  m->style.stroke = c;
  m->style.stroke_width = width;
  m->style.stroke_opacity = 1;
  m->style.fill_opacity = 0;
  return m;
}

std::string number_text(double v) {
  if (std::fabs(v) < 1e-9) v = 0;
  char buf[32];
  std::snprintf(buf, sizeof buf, "%g", v);
  return buf;
}

// Multiples of `step` inside [lo, hi].
std::vector<double> tick_values(double lo, double hi, double step) {
  std::vector<double> v;
  if (!(step > 0) || !(hi > lo)) return v;
  const long a = (long)std::ceil(lo / step - 1e-9), b = (long)std::floor(hi / step + 1e-9);
  for (long i = a; i <= b; ++i) v.push_back(i * step);
  return v;
}

// Splits every segment longer than `max_len` into equal pieces, so a Create
// animation (which counts segments, not length) draws at a steady pace.
Path subdivide_long(const Path& p, double max_len) {
  Path out;
  for (const path::Contour& c : p.contours) {
    path::PathBuilder b;
    for (size_t i = 0; i + 1 < c.pts.size(); i += 3) {
      const Vec2 a = c.pts[i], z = c.pts[i + 3];
      if (i == 0) b.move_to(a);
      const int n = std::max(1, (int)std::ceil(std::hypot(z.x - a.x, z.y - a.y) / max_len));
      for (int k = 1; k <= n; ++k) b.line_to(a + (z - a) * (double(k) / n));
    }
    for (path::Contour& oc : b.finish().contours) out.contours.push_back(std::move(oc));
  }
  return out;
}
}  // namespace

Axes::Axes(const AxesConfig& cfg) : config(cfg) {
  const AxesConfig& c = config;
  const double x0 = c.x_range[0], x1 = c.x_range[1], y0 = c.y_range[0], y1 = c.y_range[1];
  // The axes cross at (0,0), or at the nearest edge when 0 is outside the range.
  const double cx = std::min(std::max(0.0, x0), x1), cy = std::min(std::max(0.0, y0), y1);

  path::PathBuilder lb;
  lb.move_to(c2p(x0, cy));
  lb.line_to(c2p(x1, cy));
  lb.move_to(c2p(cx, y0));
  lb.line_to(c2p(cx, y1));
  const double h = c.tick_size / 2;
  const std::vector<double> xt = tick_values(x0, x1, c.x_range[2]), yt = tick_values(y0, y1, c.y_range[2]);
  for (double x : xt) {
    const Vec2 p = c2p(x, cy);
    lb.move_to({p.x, p.y - h});
    lb.line_to({p.x, p.y + h});
  }
  for (double y : yt) {
    const Vec2 p = c2p(cx, y);
    lb.move_to({p.x - h, p.y});
    lb.line_to({p.x + h, p.y});
  }
  lines = stroke_only(lb.finish(), c.color, c.stroke_width);

  tips = std::make_shared<Mobject>();
  if (c.tips) {
    const double len = 0.22, half = 0.1;
    const Vec2 e1 = c2p(x1, cy), e2 = c2p(cx, y1);
    tips->path = path::polyline_path({{e1.x + len, e1.y}, {e1.x, e1.y + half}, {e1.x, e1.y - half}}, true);
    for (path::Contour& oc : path::polyline_path({{e2.x, e2.y + len}, {e2.x - half, e2.y}, {e2.x + half, e2.y}}, true).contours)
      tips->path.contours.push_back(std::move(oc));
    tips->style.fill = c.color;
    tips->style.fill_opacity = 1;
    tips->style.stroke_width = 0;
  }

  labels = std::make_shared<Mobject>();
  if (c.numbers) {
    const Vec2 o = c2p(cx, cy);
    for (double x : xt) {
      if (x == cx && cx == 0) continue;  // "0" would sit on the crossing of both axes
      MobPtr t = Text(number_text(x), c.label_font_size, c.color);
      t->next_to({c2p(x, cy).x, o.y - h}, {0, -1}, 0.1);
      labels->children.push_back(t);
    }
    for (double y : yt) {
      if (y == cy && cy == 0) continue;
      MobPtr t = Text(number_text(y), c.label_font_size, c.color);
      t->next_to({o.x - h, c2p(cx, y).y}, {-1, 0}, 0.1);
      labels->children.push_back(t);
    }
  }
  children = {lines, tips, labels};
}

Vec2 Axes::c2p(double x, double y) const {
  const AxesConfig& c = config;
  const double sx = c.x_length / (c.x_range[1] - c.x_range[0]), sy = c.y_length / (c.y_range[1] - c.y_range[0]);
  return {c.center.x + (x - 0.5 * (c.x_range[0] + c.x_range[1])) * sx,
          c.center.y + (y - 0.5 * (c.y_range[0] + c.y_range[1])) * sy};
}

Vec2 Axes::p2c(Vec2 w) const {
  const AxesConfig& c = config;
  const double sx = c.x_length / (c.x_range[1] - c.x_range[0]), sy = c.y_length / (c.y_range[1] - c.y_range[0]);
  return {(w.x - c.center.x) / sx + 0.5 * (c.x_range[0] + c.x_range[1]),
          (w.y - c.center.y) / sy + 0.5 * (c.y_range[0] + c.y_range[1])};
}

std::shared_ptr<FunctionGraph> Axes::plot(std::function<double(double)> f, Color color,
                                          double stroke_width, double tolerance) const {
  return plot(std::move(f), config.x_range[0], config.x_range[1], color, stroke_width, tolerance);
}

std::shared_ptr<FunctionGraph> Axes::plot(std::function<double(double)> f, double x_min, double x_max,
                                          Color color, double stroke_width, double tolerance) const {
  auto g = std::make_shared<FunctionGraph>();
  g->f = f;
  g->x_min = x_min;
  g->x_max = x_max;
  // Sample in world units (x and y both scaled), so the tolerance means the same
  // thing in every direction and the y clip is the axes box.
  const Vec2 a = c2p(x_min, config.y_range[0]), b = c2p(x_max, config.y_range[1]);
  path::SampleOptions o;
  o.tolerance = tolerance;
  o.y_min = a.y;
  o.y_max = b.y;
  auto world = [this, f](double wx) { return c2p(0, f(p2c({wx, 0}).x)).y; };
  g->path = subdivide_long(path::runs_to_path(path::sample_adaptive(world, a.x, b.x, o)), 0.05);
  g->style.stroke = color;
  g->style.stroke_width = stroke_width;
  g->style.stroke_opacity = 1;
  g->style.fill_opacity = 0;
  return g;
}

MobPtr Axes::get_graph_label(const FunctionGraph& g, const std::string& latex, double x_val, Vec2 dir,
                             double buff, Color color, double height) const {
  MobPtr m = MathTex(latex, 48, color);
  m->set_height(height);
  const double n = std::hypot(dir.x, dir.y);
  if (n > 0) dir = dir * (1 / n);
  m->next_to(c2p(x_val, g.f(x_val)), dir, buff);
  return m;
}

}  // namespace manito::scenes
