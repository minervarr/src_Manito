// SPDX-License-Identifier: AGPL-3.0-or-later
// Timeline: records animations at integer-tick times and evaluates them as a
// pure function of time, so any frame can be rendered in any order (and in
// parallel) with no drift at any fps.
#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "manito/anim/rate.hh"

namespace manito::anim {

// Time unit: nanoseconds. Integer so frame times are exact and deterministic.
using Tick = std::int64_t;
constexpr Tick kTicksPerSecond = 1'000'000'000;

Tick seconds(double s);        // rounds to nearest tick
double to_seconds(Tick t);
// Exact time of frame `frame` at `fps` (integer rounding, no accumulation).
Tick frame_time(std::int64_t frame, std::int64_t fps);
// Number of frames needed to cover `duration` at `fps` (ceil).
std::int64_t frame_count(Tick duration, std::int64_t fps);

struct Animation {
  Tick duration = kTicksPerSecond;  // 1 s, like Manim's default run_time
  RateFn rate = [](double t) { return smooth(t); };
  // Called with progress in [0,1] after the rate function is applied.
  std::function<void(double)> interpolate;
};

class Timeline {
 public:
  // Appends `a` at the current cursor and advances the cursor by its duration.
  void play(Animation a);
  // Advances the cursor without animating anything.
  void wait(Tick duration);
  Tick duration() const { return cursor_; }

  // Registers an updater active for t in [from, to] (use kForever for no end).
  // It is called by evaluate() with the time since `from`, after all
  // animations, in registration order. Does not advance the cursor.
  static constexpr Tick kForever = INT64_MAX;
  void updater(Tick from, Tick to, std::function<void(Tick)> fn);

  // Applies every animation: not-yet-started ones at progress 0 (latest first,
  // so the earliest animation's initial state wins), then started ones in play
  // order -- finished at progress 1, running at rate(alpha). Each
  // animation carries explicit from/to values, so the result depends only on
  // `t`, never on the state the animated objects were in before the call.
  void evaluate(Tick t) const;

 private:
  struct Entry {
    Tick start;
    Animation anim;
  };
  struct Updater {
    Tick from, to;
    std::function<void(Tick)> fn;
  };
  std::vector<Entry> entries_;
  std::vector<Updater> updaters_;
  Tick cursor_ = 0;
};

}  // namespace manito::anim
