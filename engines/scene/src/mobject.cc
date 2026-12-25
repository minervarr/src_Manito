// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/scene/mobject.hh"

#include <algorithm>
#include <cmath>

namespace manito::scene {

namespace {
void grow(path::Bounds& b, const path::Bounds& o) {
  if (!o.valid) return;
  if (!b.valid) { b = o; return; }
  b.min.x = std::min(b.min.x, o.min.x); b.min.y = std::min(b.min.y, o.min.y);
  b.max.x = std::max(b.max.x, o.max.x); b.max.y = std::max(b.max.y, o.max.y);
}
}  // namespace

path::Bounds Mobject::bounds() const {
  path::Bounds b = path::bounds(path);
  for (const MobPtr& c : children) grow(b, c->bounds());
  return b;
}

Mobject& Mobject::shift(Vec2 d) {
  path = path::transform(path, path::Affine::translate(d.x, d.y));
  for (const MobPtr& c : children) c->shift(d);
  return *this;
}

Mobject& Mobject::scale_about(double s, Vec2 p) {
  path = path::transform(path, path::Affine::scale_about(s, p));
  for (const MobPtr& c : children) c->scale_about(s, p);
  return *this;
}

Mobject& Mobject::set_height(double h) {
  const double cur = height();
  if (cur > 1e-12) scale(h / cur);
  return *this;
}

Mobject& Mobject::next_to(Vec2 point, Vec2 dir, double buff) {
  const path::Bounds b = bounds();
  if (!b.valid) return *this;
  // Edge of this facing `point` is the one opposite to `dir`.
  Vec2 edge = b.center();
  if (dir.x > 0) edge.x = b.min.x; else if (dir.x < 0) edge.x = b.max.x;
  if (dir.y > 0) edge.y = b.min.y; else if (dir.y < 0) edge.y = b.max.y;
  const Vec2 target{point.x + dir.x * buff, point.y + dir.y * buff};
  // Only move along the axes the direction names; centre on the others.
  Vec2 d{0, 0};
  d.x = dir.x != 0 ? target.x - edge.x : point.x - edge.x;
  d.y = dir.y != 0 ? target.y - edge.y : point.y - edge.y;
  return shift(d);
}

Mobject& Mobject::set_stroke_width(double w) {
  style.stroke_width = w;
  for (const MobPtr& c : children) c->set_stroke_width(w);
  return *this;
}
Mobject& Mobject::set_fill(Color c, double opacity) {
  style.fill = c;
  style.fill_opacity = opacity;
  for (const MobPtr& k : children) k->set_fill(c, opacity);
  return *this;
}
Mobject& Mobject::set_stroke(Color c, double width) {
  style.stroke = c;
  style.stroke_width = width;
  for (const MobPtr& k : children) k->set_stroke(c, width);
  return *this;
}

MobPtr make_group(std::vector<MobPtr> children) {
  auto m = std::make_shared<Mobject>();
  m->children = std::move(children);
  return m;
}

MobPtr make_square(double side, Color stroke, Color fill, double fill_opacity) {
  auto m = std::make_shared<Mobject>();
  m->path = path::rectangle(0, 0, side, side);
  m->axis_rect = true;
  m->style.stroke = stroke;
  m->style.fill = fill;
  m->style.fill_opacity = fill_opacity;
  m->style.stroke_width = 4;
  return m;
}

MobPtr make_arc(Vec2 center, double radius, double start_angle, double angle, Color c) {
  auto m = std::make_shared<Mobject>();
  m->path = path::arc(center, radius, start_angle, angle);
  m->style.stroke = c;
  m->style.stroke_width = 4;
  return m;
}

MobPtr make_background_rectangle(const Mobject& src, Color c, double fill_opacity, double buff) {
  const path::Bounds b = src.bounds();
  auto m = std::make_shared<Mobject>();
  m->path = path::rectangle(b.min.x - buff, b.min.y - buff, b.max.x + buff, b.max.y + buff);
  m->axis_rect = true;
  m->style.fill = c;
  m->style.stroke = c;
  m->style.fill_opacity = fill_opacity;
  m->style.stroke_width = 0;
  return m;
}

MobPtr make_glyph_group(const std::vector<Path>& glyphs, Color fill) {
  std::vector<MobPtr> kids;
  for (const Path& g : glyphs) {
    auto m = std::make_shared<Mobject>();
    m->path = g;
    m->style.fill = fill;
    m->style.stroke = fill;
    m->style.fill_opacity = 1;
    m->style.stroke_width = 0;
    m->glyph = true;
    kids.push_back(std::move(m));
  }
  return make_group(std::move(kids));
}

}  // namespace manito::scene
