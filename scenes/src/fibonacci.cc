// SPDX-License-Identifier: AGPL-3.0-or-later
#include "fibonacci.hh"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "manito/scenes/text_mobjects.hh"

namespace manito::scenes {

using namespace scene;

namespace {
constexpr double kPi = 3.14159265358979323846;
const double kPhi = (1.0 + std::sqrt(5.0)) / 2.0;
}  // namespace

std::vector<FibonacciSpiral::Box> FibonacciSpiral::layout(const std::vector<long long>& fib) {
  // Square i is attached to the bounding box, cycling right, up, left, down.
  double x0 = 0, y0 = 0, x1 = 1, y1 = 1;
  std::vector<Box> boxes = {{0, 0, 1, 1}};
  for (size_t i = 1; i < fib.size(); ++i) {
    const double s = static_cast<double>(fib[i]);
    switch ((i - 1) % 4) {
      case 0: boxes.push_back({x1, y0, x1 + s, y0 + s}); x1 += s; break;
      case 1: boxes.push_back({x0, y1, x0 + s, y1 + s}); y1 += s; break;
      case 2: boxes.push_back({x0 - s, y1 - s, x0, y1}); x0 -= s; break;
      default: boxes.push_back({x1 - s, y0 - s, x1, y0}); y0 -= s; break;
    }
  }
  return boxes;
}

void FibonacciSpiral::construct() {
  background = bg;
  MobPtr title = Text(title_text, 44);
  play({write(title)}, 1.2);
  play({fade_out(title)}, 0.5);

  std::vector<long long> fib = {1, 1};
  while (static_cast<int>(fib.size()) < terms) fib.push_back(fib[fib.size() - 1] + fib[fib.size() - 2]);
  const std::vector<Box> boxes = layout(fib);

  // frame.move_to([0.5, 0.5, 0]).set(width=4): an instant jump.
  play({camera_to(&camera, camera.width, camera.center, 4.0, {0.5, 0.5})}, 0.0);

  for (size_t i = 0; i < boxes.size(); ++i) {
    const auto [left, bottom, right, top] = boxes[i];
    const double s = right - left;
    const Vec2 c{(left + right) / 2, (bottom + top) / 2};
    MobPtr sq = make_square(s, palette::WHITE, palette[i % palette.size()], 0.35);
    sq->move_to(c);
    MobPtr label = Text(std::to_string(fib[i]), 48);
    label->set_height(0.3 * s);
    label->move_to(c);

    // Arc of the spiral inside this square.
    const int d = i ? static_cast<int>((i - 1) % 4) : 3;
    Vec2 centre;
    double start;
    switch (d) {
      case 0: centre = {left, top}; start = -kPi / 2; break;
      case 1: centre = {left, bottom}; start = 0; break;
      case 2: centre = {right, bottom}; start = kPi / 2; break;
      default: centre = {right, top}; start = kPi; break;
    }
    MobPtr arc = make_arc(centre, s, start, kPi / 2, spiral_color);

    double x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18;
    for (size_t k = 0; k <= i; ++k) {
      x0 = std::min(x0, boxes[k][0]); y0 = std::min(y0, boxes[k][1]);
      x1 = std::max(x1, boxes[k][2]); y1 = std::max(y1, boxes[k][3]);
    }
    const double width = std::max(x1 - x0, (y1 - y0) * 16 / 9) * 1.4 + 2;

    // Stroke scales with the camera frame, so counter-scale it to keep lines
    // constant on screen.
    add_updater(sq, [this, sq] { sq->set_stroke_width(2.5 * camera.width / 14); });
    add_updater(arc, [this, arc] { arc->set_stroke_width(6.0 * camera.width / 14); });

    play({fade_in(sq, 0.8), fade_in(label),
          camera_to(&camera, camera.width, camera.center, width, {(x0 + x1) / 2, (y0 + y1) / 2})},
         square_time);
    play({create(arc)}, square_time * 0.8);
  }

  // Make room below the spiral for the ratio readout:
  // frame.animate.scale(1.2).shift(DOWN * frame.height * 0.1)
  {
    const double fh = camera.height();
    play({camera_to(&camera, camera.width, camera.center, camera.width * 1.2,
                    {camera.center.x, camera.center.y - fh * 0.1})},
         1.0);
  }

  char num[32];
  std::snprintf(num, sizeof num, "%.5f", static_cast<double>(fib.back()) / static_cast<double>(fib[fib.size() - 2]));
  char phi[32];
  std::snprintf(phi, sizeof phi, "%.5f", kPhi);
  MobPtr ratio = MathTex("\\frac{" + std::to_string(fib.back()) + "}{" +
                             std::to_string(fib[fib.size() - 2]) + "}\\approx" + num +
                             R"(\;\to\;\varphi\approx)" + phi,
                         48, palette::GOLD);
  ratio->scale(camera.width / 18);
  ratio->next_to(camera.bottom(), {0, 1}, camera.height() * 0.05);
  MobPtr backing = make_background_rectangle(*ratio, bg, 0.8, 0.2 * ratio->height());
  play({fade_in(backing), write(ratio)});
  wait(2.0);
}

}  // namespace manito::scenes
