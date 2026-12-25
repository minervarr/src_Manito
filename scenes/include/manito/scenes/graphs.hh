// SPDX-License-Identifier: AGPL-3.0-or-later
// Axes and function graphs (Manim names: Axes, plot, get_graph_label). Both are
// plain mobjects, so create(), fade_in(), shift() and friends work on them.
//
// Coordinates: the axes box (x_length by y_length world units) is centred on
// `center`; c2p() maps graph coordinates to world coordinates. A graph is
// sampled when plot() is called, so position the axes (config.center) before
// plotting: moving the axes mobject later does not move graphs made before.
#pragma once
#include <array>
#include <functional>
#include <memory>
#include <string>

#include "manito/scene/mobject.hh"

namespace manito::scenes {

struct AxesConfig {
  std::array<double, 3> x_range{-5, 5, 1};   // min, max, tick step
  std::array<double, 3> y_range{-3, 3, 1};
  double x_length = 10, y_length = 6;        // world units
  scene::Vec2 center{0, 0};
  scene::Color color = scene::palette::GREY_B;
  double stroke_width = 3;
  bool tips = true;                          // arrow tips at the positive ends
  bool numbers = true;                       // tick labels (font text, no LaTeX)
  double label_font_size = 22;
  double tick_size = 0.12;                   // full tick length, world units
};

// A function graph: a stroke-only path through adaptive samples of f.
class FunctionGraph : public scene::Mobject {
 public:
  std::function<double(double)> f;
  double x_min = 0, x_max = 0;
};

class Axes : public scene::Mobject {
 public:
  explicit Axes(const AxesConfig& cfg = {});

  const AxesConfig config;
  // Parts, also reachable as children in this order: axis lines and ticks (a
  // stroke-only path, the one to Create), arrow tips (filled), tick labels.
  scene::MobPtr lines, tips, labels;

  scene::Vec2 c2p(double x, double y) const;     // graph -> world
  scene::Vec2 c2p(scene::Vec2 p) const { return c2p(p.x, p.y); }
  scene::Vec2 p2c(scene::Vec2 w) const;          // world -> graph

  // Manim's axes.plot(f, x_range=...): y = f(x) over `x_range` (default: the
  // axes' x range), clipped to the axes' y range (the graph breaks where f is
  // outside it or undefined). `tolerance` is the sampling error in world units.
  std::shared_ptr<FunctionGraph> plot(std::function<double(double)> f,
                                      scene::Color color = scene::palette::BLUE_D,
                                      double stroke_width = 4, double tolerance = 0.002) const;
  std::shared_ptr<FunctionGraph> plot(std::function<double(double)> f, double x_min, double x_max,
                                      scene::Color color = scene::palette::BLUE_D,
                                      double stroke_width = 4, double tolerance = 0.002) const;

  // Manim's axes.get_graph_label(graph, label, x_val, direction): a MathTex
  // (LaTeX) of `latex`, next to the graph point at x = x_val, on the side `dir`.
  scene::MobPtr get_graph_label(const FunctionGraph& g, const std::string& latex, double x_val,
                                scene::Vec2 dir = {1, 1}, double buff = 0.15,
                                scene::Color color = scene::palette::WHITE,
                                double height = 0.45) const;
};

}  // namespace manito::scenes
