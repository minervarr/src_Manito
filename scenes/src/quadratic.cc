// SPDX-License-Identifier: AGPL-3.0-or-later
#include "quadratic.hh"

#include <cmath>

#include "manito/path/path.hh"
#include "manito/scenes/text_mobjects.hh"

namespace manito::scenes {

using namespace scene;

namespace {
constexpr double kPi = 3.14159265358979323846;

// An open stroke-only path (no fill).
MobPtr stroke_path(Path p, Color c, double width) {
  auto m = std::make_shared<Mobject>();
  m->path = std::move(p);
  m->style.stroke = c;
  m->style.stroke_width = width;
  m->style.stroke_opacity = 1;
  m->style.fill_opacity = 0;
  return m;
}

MobPtr dot(Vec2 at, double radius, Color c) {
  auto m = std::make_shared<Mobject>();
  m->path = path::arc(at, radius, 0, 2 * kPi);
  m->style.fill = c;
  m->style.fill_opacity = 1;
  m->style.stroke_width = 0;
  return m;
}
}  // namespace

void QuadraticFormula::construct() {
  background = bg;

  // Title appears in the middle, then moves to the top edge.
  MobPtr title = Text("Quadratic equations", 44);
  play({write(title)}, 1.2);
  wait(0.3);
  play({shift(title, {0, 3.1})}, 1.0);

  MobPtr eq = MathTex("ax^2+bx+c=0", 48, palette::WHITE);
  eq->set_height(0.7);
  eq->move_to({-3.6, 1.5});
  play({write(eq)}, 1.5);
  wait(0.4);

  // The formula sits on a translucent backing. The backing is added before the
  // text so it is drawn first: a translucent SDF shape drawn after winding-
  // filled glyphs would be hidden (ADR 0001, row 2).
  MobPtr formula = MathTex(R"(x=\frac{-b\pm\sqrt{b^2-4ac}}{2a})", 48, palette::GOLD);
  formula->set_height(1.5);
  formula->move_to({-3.6, -0.7});
  MobPtr backing = make_background_rectangle(*formula, palette::BLUE_D, 0.25,
                                             0.2 * formula->height());
  play({fade_in(backing), write(formula)}, 2.5);
  wait(0.5);

  // y = x^2 - 1 as one quadratic Bezier over x in [-2, 2], scaled and placed
  // on the right. The curve is exactly this parabola, not an approximation.
  const double s = 0.75;
  const Vec2 origin{3.8, -0.8};
  path::PathBuilder pb;
  pb.move_to({origin.x - 2 * s, origin.y + 3 * s});
  pb.quad_to({origin.x, origin.y - 5 * s}, {origin.x + 2 * s, origin.y + 3 * s});
  MobPtr parabola = stroke_path(pb.finish(), palette::TEAL, 5);
  MobPtr axis = stroke_path(path::polyline_path({{origin.x - 2.2 * s, origin.y},
                                                 {origin.x + 2.2 * s, origin.y}}, false),
                            palette::GREY_B, 2.5);
  play({create(axis), create(parabola)}, 1.5);

  // The two roots, x = -1 and x = 1.
  MobPtr r1 = dot({origin.x - s, origin.y}, 0.09, palette::YELLOW_D);
  MobPtr r2 = dot({origin.x + s, origin.y}, 0.09, palette::YELLOW_D);
  MobPtr l1 = MathTex("x_1", 48, palette::YELLOW_D);
  MobPtr l2 = MathTex("x_2", 48, palette::YELLOW_D);
  l1->set_height(0.35);
  l2->set_height(0.35);
  // Labels sit below the axis and outside the roots, where the curve is above it.
  l1->next_to({origin.x - s - 0.35, origin.y}, {0, -1}, 0.15);
  l2->next_to({origin.x + s + 0.35, origin.y}, {0, -1}, 0.15);
  play({fade_in(r1, 3.0), fade_in(r2, 3.0), fade_in(l1), fade_in(l2)}, 1.0);

  // The whole right panel slides up to line up with the left column.
  const Vec2 up{0, 0.6};
  play({shift(axis, up), shift(parabola, up), shift(r1, up), shift(r2, up),
        shift(l1, up), shift(l2, up)}, 1.2);
  wait(2.0);
}

}  // namespace manito::scenes
