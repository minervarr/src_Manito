// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/anim/timeline.hh"

#include <algorithm>
#include <cmath>
#include <utility>

namespace manito::anim {

Tick seconds(double s) {
  return static_cast<Tick>(std::llround(s * static_cast<double>(kTicksPerSecond)));
}

double to_seconds(Tick t) {
  return static_cast<double>(t) / static_cast<double>(kTicksPerSecond);
}

Tick frame_time(std::int64_t frame, std::int64_t fps) {
  // frame * 1e9 / fps with round-to-nearest, in 128-bit-safe integer math for
  // any realistic frame count.
  const __int128 num = static_cast<__int128>(frame) * kTicksPerSecond;
  return static_cast<Tick>((num + fps / 2) / fps);
}

std::int64_t frame_count(Tick duration, std::int64_t fps) {
  const __int128 num = static_cast<__int128>(duration) * fps;
  return static_cast<std::int64_t>((num + kTicksPerSecond - 1) / kTicksPerSecond);
}

void Timeline::play(Animation a) {
  const Tick start = cursor_;
  cursor_ += std::max<Tick>(a.duration, 0);
  entries_.push_back({start, std::move(a)});
}

void Timeline::wait(Tick duration) { cursor_ += std::max<Tick>(duration, 0); }

void Timeline::updater(Tick from, Tick to, std::function<void(Tick)> fn) {
  updaters_.push_back({from, to, std::move(fn)});
}

void Timeline::evaluate(Tick t) const {
  // Pass 1: animations that have not started, latest first, at progress 0.
  // Going backwards makes the earliest animation's initial state win when
  // several touch the same property (FadeIn then FadeOut leaves opacity 0).
  for (size_t i = entries_.size(); i-- > 0;) {
    const Entry& e = entries_[i];
    if (t < e.start && e.anim.interpolate) e.anim.interpolate(0.0);
  }
  // Pass 2: started animations in play order; later ones override earlier.
  for (const Entry& e : entries_) {
    if (t < e.start) continue;
    double alpha = 1.0;
    if (e.anim.duration > 0 && t < e.start + e.anim.duration) {
      alpha = static_cast<double>(t - e.start) / static_cast<double>(e.anim.duration);
    }
    const double p = alpha >= 1.0 ? 1.0 : (e.anim.rate ? e.anim.rate(alpha) : alpha);
    if (e.anim.interpolate) e.anim.interpolate(p);
  }
  for (const Updater& u : updaters_) {
    if (t >= u.from && t <= u.to && u.fn) u.fn(t - u.from);
  }
}

}  // namespace manito::anim
