// SPDX-License-Identifier: AGPL-3.0-or-later
// Adaptive sampling of y = f(x) into polylines (the core of a function graph).
// Pure CPU, no dependency besides path.hh.
#pragma once
#include <cmath>
#include <functional>
#include <limits>
#include <vector>

#include "manito/path/path.hh"

namespace manito::path {

struct SampleOptions {
  // Largest allowed distance in y between f and the chord of an interval, probed
  // at the 1/4, 1/2 and 3/4 points (same units as f: callers sample in world
  // units, so this is a world-space error).
  double tolerance = 1e-3;
  int initial_intervals = 16;  // uniform start grid, so a feature cannot hide between 2 points
  int max_depth = 14;          // bisections per initial interval
  // Values outside [y_min, y_max] and non-finite values (pole, sqrt of a
  // negative number) end the current run: the graph is broken there.
  double y_min = -std::numeric_limits<double>::infinity();
  double y_max = std::numeric_limits<double>::infinity();
};

// Samples f on [x0, x1] and returns the visible runs (each with >= 2 points),
// with strictly increasing x inside and across runs.
std::vector<std::vector<Vec2>> sample_adaptive(const std::function<double(double)>& f,
                                               double x0, double x1,
                                               const SampleOptions& opt = {});

// Open polyline contours (one per run) as a Path.
Path runs_to_path(const std::vector<std::vector<Vec2>>& runs);

}  // namespace manito::path
