// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "manito/scene/scene.hh"

namespace manito::scenes {

struct SceneEntry {
  const char* name;
  std::unique_ptr<scene::Scene> (*make)();
};
// Explicit table (no static constructors).
const std::vector<SceneEntry>& all_scenes();
std::unique_ptr<scene::Scene> make_scene(const std::string& name);

}  // namespace manito::scenes
