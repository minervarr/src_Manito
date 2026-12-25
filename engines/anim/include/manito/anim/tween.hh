// SPDX-License-Identifier: AGPL-3.0-or-later
// Property tweening (Manim's `.animate`) and animation groups. Header-only
// and generic: T needs `T + T` and `double * T` (or provide a `lerp` overload
// found by ADL).
#pragma once
#include <vector>

#include "manito/anim/timeline.hh"

namespace manito::anim {

inline double lerp(double a, double b, double t) { return a + (b - a) * t; }

// Generic fallback for vector-like types.
template <class T>
T lerp(const T& a, const T& b, double t) {
  return a + (b - a) * t;
}

// Animates *target from `from` to `to`. `from` is explicit (not captured at
// play time) so evaluation stays a pure function of time.
template <class T>
Animation tween(T* target, T from, T to, Tick duration = kTicksPerSecond,
                RateFn rate = [](double t) { return smooth(t); }) {
  Animation a;
  a.duration = duration;
  a.rate = std::move(rate);
  a.interpolate = [target, from, to](double p) { *target = lerp(from, to, p); };
  return a;
}

// Runs `children` together; child i starts `offsets[i]` after the group
// starts (missing offsets count as 0). The group lasts until the last child
// ends, and its own rate is linear.
Animation group(std::vector<Animation> children, std::vector<Tick> offsets = {});

// Children start one after another with overlap: child i starts
// `lag_ratio * duration(child i-1)` after child i-1 (Manim's LaggedStart:
// 0 = all together, 1 = strictly sequential).
Animation lagged_start(std::vector<Animation> children, double lag_ratio = 0.05);

}  // namespace manito::anim
