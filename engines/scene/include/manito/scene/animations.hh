// SPDX-License-Identifier: AGPL-3.0-or-later
// Manim-style animation factories. Each returns an `Anim`: an
// anim::Animation plus the mobjects the scene must add when it is played.
#pragma once
#include <vector>

#include "manito/anim/timeline.hh"
#include "manito/scene/camera.hh"
#include "manito/scene/mobject.hh"

namespace manito::scene {

struct Anim {
  anim::Animation a;
  std::vector<MobPtr> adds;
};

constexpr double kDefaultRun = 1.0;  // seconds

// FadeIn(m, scale=s): opacity 0->1 while scaling s->1 about m's centre.
Anim fade_in(MobPtr m, double scale = 1.0);
// FadeOut(m): opacity 1->0.
Anim fade_out(MobPtr m);
// Create(m): draws the path from nothing to complete (smooth rate, as in
// Manim CE: Create does not override the default).
Anim create(MobPtr m);
// Write(m): per-child draw-border-then-fill, lagged across children (linear).
Anim write(MobPtr m);
// m.animate.shift(...): moves m (and its children) from offset `from` to offset
// `to`, in world units, relative to its construct-time position. Animations
// only write values (the scene is a pure function of time), so the start is
// explicit: a second shift passes the end of the first as `from`.
Anim shift(MobPtr m, Vec2 to, Vec2 from = {0, 0});

// frame.animate.set(width).move_to(center) with explicit start values.
Anim camera_to(Camera* cam, double from_width, Vec2 from_center, double to_width,
               Vec2 to_center);

}  // namespace manito::scene
