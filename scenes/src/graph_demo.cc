// SPDX-License-Identifier: AGPL-3.0-or-later
#include "graph_demo.hh"

#include <cmath>

#include "manito/scenes/graphs.hh"
#include "manito/scenes/text_mobjects.hh"

namespace manito::scenes {

using namespace scene;

void GraphDemo::construct() {
  background = bg;
  MobPtr title = Text("Graphs and axes", 40);
  title->move_to({0, 3.4});
  play({write(title)}, 1.0);

  AxesConfig cfg;
  cfg.x_range = {-7, 7, 1};
  cfg.y_range = {-1.5, 1.5, 0.5};
  cfg.x_length = 12;
  cfg.y_length = 5.4;
  cfg.center = {0, -0.3};
  auto axes = std::make_shared<Axes>(cfg);
  play({create(axes->lines), fade_in(axes->tips), fade_in(axes->labels)}, 1.5);

  auto sine = axes->plot([](double x) { return std::sin(x); }, palette::TEAL, 5);
  play({create(sine)}, 2.5);

  MobPtr label = axes->get_graph_label(*sine, "y=\\sin x", 2.4, {1, 1}, 0.15, palette::YELLOW_D);
  play({write(label)}, 1.2);
  wait(1.0);
}

}  // namespace manito::scenes
