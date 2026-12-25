// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/scenes/registry.hh"

#include "fibonacci.hh"
#include "graph_demo.hh"
#include "quadratic.hh"

namespace manito::scenes {

const std::vector<SceneEntry>& all_scenes() {
  static const std::vector<SceneEntry> table = {
      {"FibonacciSpiral", [] { return std::unique_ptr<scene::Scene>(new FibonacciSpiral()); }},
      {"QuadraticFormula", [] { return std::unique_ptr<scene::Scene>(new QuadraticFormula()); }},
      {"GraphDemo", [] { return std::unique_ptr<scene::Scene>(new GraphDemo()); }},
      {"FibonacciShort", [] { return std::unique_ptr<scene::Scene>(new FibonacciShort()); }},
  };
  return table;
}

std::unique_ptr<scene::Scene> make_scene(const std::string& name) {
  for (const SceneEntry& e : all_scenes())
    if (name == e.name) return e.make();
  return nullptr;
}

}  // namespace manito::scenes
