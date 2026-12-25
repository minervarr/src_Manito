// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/scene/scene.hh"

#include <algorithm>
#include <cmath>

#include "canvas.hh"
#include "manito/anim/profile.hh"
#include "manito/anim/tween.hh"

namespace manito::scene {

void Scene::build(int width, int height, int fps) {
  fps_ = fps > 0 ? fps : 60;
  camera.aspect = static_cast<double>(width) / static_cast<double>(height);
  camera.width = 8.0 * camera.aspect;
  construct();
}

void Scene::play(std::vector<Anim> anims, double run_time) {
  std::vector<anim::Animation> kids;
  for (Anim& a : anims) {
    for (const MobPtr& m : a.adds)
      if (std::find(mobjects_.begin(), mobjects_.end(), m) == mobjects_.end())
        mobjects_.push_back(m);
    if (run_time >= 0) a.a.duration = anim::seconds(run_time);
    kids.push_back(std::move(a.a));
  }
  anim::Animation g = kids.size() == 1 ? std::move(kids[0]) : anim::group(std::move(kids));
  if (run_time >= 0) g.duration = anim::seconds(run_time);
  // Advance the construct-time state to the end of this play, as Manim does,
  // so the next animation reads the right start values.
  anim::Animation done = g;
  const double run = anim::to_seconds(g.duration);
  timeline_.play(std::move(g));
  pad_to_frames(run);
  if (done.interpolate) done.interpolate(1.0);
}

void Scene::pad_to_frames(double seconds) {
  // ceil(seconds * fps) frames, with a small epsilon against float noise. The
  // cursor snaps to the exact frame boundary so rounding never accumulates.
  const std::int64_t n = static_cast<std::int64_t>(std::ceil(seconds * fps_ - 1e-9));
  frames_ += std::max<std::int64_t>(n, 0);
  const anim::Tick want = anim::frame_time(frames_, fps_);
  if (want > timeline_.duration()) timeline_.wait(want - timeline_.duration());
}

void Scene::wait(double seconds) {
  timeline_.wait(anim::seconds(seconds));
  pad_to_frames(seconds);
}

void Scene::add(MobPtr m) {
  if (std::find(mobjects_.begin(), mobjects_.end(), m) == mobjects_.end())
    mobjects_.push_back(std::move(m));
}

void Scene::add_updater(MobPtr m, std::function<void()> fn) {
  const double w0 = m->style.stroke_width;
  updaters_.push_back({std::move(m), timeline_.duration(), w0, std::move(fn)});
}

void Scene::render(anim::Tick t, Canvas& canvas, int width, int height) {
  std::int64_t t_ev = manito::profile::enabled() ? manito::profile::now() : 0;
  timeline_.evaluate(t);
  // Updaters run after the animations. Each frame starts from the construct-
  // time value so the result depends only on `t`.
  for (const Updater& u : updaters_) u.m->set_stroke_width(u.stroke0);
  for (const Updater& u : updaters_) {
    if (t < u.from) continue;
    u.fn();
  }
  if (t_ev) manito::profile::add(manito::profile::Eval, manito::profile::now() - t_ev);
  const double W = width, H = height;
  canvas.rect(0, 0, static_cast<float>(W), static_cast<float>(H),
              ::Color{static_cast<float>(background.r), static_cast<float>(background.g),
                    static_cast<float>(background.b), 1.0f});
  exact_glyphs_.clear();
  for (const MobPtr& m : mobjects_)
    draw_mobject(*m, camera, canvas, W, H, exact_text_ ? &exact_glyphs_ : nullptr);
}

}  // namespace manito::scene
