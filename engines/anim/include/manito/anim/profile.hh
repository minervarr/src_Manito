// SPDX-License-Identifier: AGPL-3.0-or-later
// Lightweight per-stage timing, enabled with MANITO_PROFILE=1 (off: one
// predictable branch per scope, no clock reads). Accumulated per stage and
// printed once by profile::report().
#pragma once
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace manito::profile {

enum Stage { Eval, Transform, Flatten, Emit, GpuDraw, Readback, Write, kStages };
inline const char* const kNames[kStages] = {
    "scene evaluation (timeline+updaters)", "path transform/partial/bounds", "path flatten",
    "canvas record emission",               "GPU record+submit (draw)",     "GPU wait+readback",
    "ffmpeg pipe write"};

inline bool enabled() {
  static const bool on = [] { const char* e = std::getenv("MANITO_PROFILE"); return e && *e && *e != '0'; }();
  return on;
}
inline std::int64_t (&ns())[kStages] { static std::int64_t v[kStages] = {}; return v; }
inline std::int64_t now() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
             std::chrono::steady_clock::now().time_since_epoch()).count();
}
inline std::int64_t& reused() { static std::int64_t v = 0; return v; }
inline void add(Stage s, std::int64_t d) { ns()[s] += d; }

struct Scope {
  Stage s; std::int64_t t0;
  explicit Scope(Stage st) : s(st), t0(enabled() ? now() : 0) {}
  ~Scope() { if (t0) add(s, now() - t0); }
};

inline void report(std::int64_t frames, double wall_s) {
  if (!enabled()) return;
  std::int64_t sum = 0;
  for (int i = 0; i < kStages; ++i) sum += ns()[i];
  std::fprintf(stderr, "MANITO_PROFILE: %lld frames, wall %.2f s\n", (long long)frames, wall_s);
  for (int i = 0; i < kStages; ++i)
    std::fprintf(stderr, "  %-38s %9.3f s  %7.3f ms/frame  %5.1f %%\n", kNames[i], ns()[i] / 1e9,
                 frames ? ns()[i] / 1e6 / frames : 0.0, wall_s > 0 ? 100.0 * ns()[i] / 1e9 / wall_s : 0.0);
  std::fprintf(stderr, "  frames reused without GPU: %lld\n", (long long)reused());
  std::fprintf(stderr, "  %-38s %9.3f s\n", "sum of stages", sum / 1e9);
}

}  // namespace manito::profile
