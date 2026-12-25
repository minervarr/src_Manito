// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "manito/anim/timeline.hh"
#include "manito/scene/animations.hh"
#include "manito/scene/camera.hh"
#include "manito/scene/color.hh"
#include "manito/scene/mobject.hh"

class Canvas;

namespace manito::scene {

// Glyph fills held back for the Exact coverage path: pixel-space path, colour and alpha.
struct ExactGlyph {
  Path px;
  Color color;
  double alpha = 1;
};

// A scene records its animations in construct() and can then render any frame
// by time. After construct() the state is irrelevant: evaluate() rebuilds it
// from the explicit start/end values the animations carry.
class Scene {
 public:
  virtual ~Scene() = default;
  virtual void construct() = 0;

  Camera camera;
  Color background = palette::BLACK;

  // Runs construct() for a W x H output at `fps` (sets the camera aspect
  // first). Like Manim, every play() and wait() is rounded up to a whole number
  // of frames at this rate, so timelines match Manim's frame for frame.
  void build(int width, int height, int fps = 60);

  // Manim's self.play(...). `run_time` < 0 keeps each animation's own duration.
  void play(std::vector<Anim> anims, double run_time = -1);
  void wait(double seconds);
  // Shows `m` from the start with no animation (Manim's self.add).
  void add(MobPtr m);
  // Manim's m.add_updater(fn): runs `fn` after the animations on every frame
  // from now on. Unlike Manim it is never paused while `m` is animated:
  // Manim reverts the mobject to its default stroke width during Create and
  // FadeIn, so lines change thickness when an animation starts and ends.
  void add_updater(MobPtr m, std::function<void()> fn);

  anim::Tick duration() const { return timeline_.duration(); }
  // Positions everything at time `t` and draws into `canvas`.
  void render(anim::Tick t, Canvas& canvas, int width, int height);

  // Exact text (opt-in): glyph fills are collected during render() instead of drawn, so the caller
  // can rasterize them with the font engine's Exact path (manito::tex::composite_exact) over the
  // frame. Cleared at the start of every render().
  void set_exact_text(bool on) { exact_text_ = on; }
  const std::vector<ExactGlyph>& exact_glyphs() const { return exact_glyphs_; }

 private:
  // Advances the cursor to the next frame boundary after `seconds`.
  void pad_to_frames(double seconds);
  struct Updater {
    MobPtr m;
    anim::Tick from;
    double stroke0;  // construct-time stroke width, restored every frame
    std::function<void()> fn;
  };
  std::vector<Updater> updaters_;
  int fps_ = 60;
  std::int64_t frames_ = 0;  // frames consumed so far; the cursor sits on this boundary
  anim::Timeline timeline_;
  std::vector<MobPtr> mobjects_;
  bool exact_text_ = false;
  std::vector<ExactGlyph> exact_glyphs_;
};

// Draws a mobject tree through the camera (used by Scene::render). With `exact` non-null,
// fill-only glyphs are NOT sent to the canvas; they are appended to *exact instead.
void draw_mobject(const Mobject& m, const Camera& cam, Canvas& canvas, double W, double H,
                  std::vector<ExactGlyph>* exact = nullptr);

}  // namespace manito::scene
