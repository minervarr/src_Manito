// SPDX-License-Identifier: AGPL-3.0-or-later
// Mobjects: a path (or a group of children) with a style and a small set of
// animated "transient" fields. Animations only write the transient fields, so
// the geometry never drifts and any frame can be evaluated from scratch.
#pragma once
#include <memory>
#include <vector>

#include "manito/path/path.hh"
#include "manito/scene/color.hh"

namespace manito::scene {

using path::Path;
using path::Vec2;

struct Style {
  Color stroke = palette::WHITE;
  Color fill = palette::WHITE;
  double stroke_width = 0;     // Manim units (see renderer for the px formula)
  double stroke_opacity = 1;
  double fill_opacity = 0;
};

// Written by animations every frame; defaults mean "drawn normally".
struct Transient {
  double opacity = 1;      // multiplies stroke and fill
  double stroke_mul = 1;
  double fill_mul = 1;
  double draw_a = 0, draw_b = 1;  // visible fraction of the path (Create)
  double scale = 1;        // about the mobject's own centre (FadeIn scale)
  Vec2 shift{0, 0};        // world-unit offset applied after scale (shift animation)
  double outline = 0;      // extra stroke width (Write's border)
};

class Mobject;
using MobPtr = std::shared_ptr<Mobject>;

class Mobject {
 public:
  Path path;
  Style style;
  Transient t;
  bool axis_rect = false;  // exact axis-aligned rectangle: SDF fast path
  bool glyph = false;      // one text/math glyph: eligible for the Exact coverage path
  std::vector<MobPtr> children;

  path::Bounds bounds() const;  // own path plus all children
  Vec2 center() const { return bounds().center(); }
  double width() const { return bounds().width(); }
  double height() const { return bounds().height(); }

  Mobject& shift(Vec2 d);
  Mobject& scale_about(double s, Vec2 p);
  Mobject& scale(double s) { return scale_about(s, center()); }
  Mobject& move_to(Vec2 p) { return shift(p - center()); }
  Mobject& move_to(const Mobject& o) { return move_to(o.center()); }
  Mobject& set_height(double h);
  // Places this so the edge facing `point` sits `buff` from it. `dir` is the
  // direction from `point` towards this (UP = {0,1}).
  Mobject& next_to(Vec2 point, Vec2 dir, double buff);
  Mobject& set_stroke_width(double w);  // recursive
  Mobject& set_fill(Color c, double opacity);
  Mobject& set_stroke(Color c, double width);
};

// ---- builders ----
MobPtr make_group(std::vector<MobPtr> children);
// Axis-aligned filled square with its lower-left at (x,y) -- Manim's Square,
// default stroke width 4.
MobPtr make_square(double side, Color stroke, Color fill, double fill_opacity);
MobPtr make_arc(Vec2 center, double radius, double start_angle, double angle, Color c);
// Axis-aligned rectangle around `m` grown by `buff` (BackgroundRectangle).
MobPtr make_background_rectangle(const Mobject& m, Color c, double fill_opacity, double buff);
// A group with one filled child per path (text and math glyphs).
MobPtr make_glyph_group(const std::vector<Path>& glyphs, Color fill);

}  // namespace manito::scene
