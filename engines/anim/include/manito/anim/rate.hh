// SPDX-License-Identifier: AGPL-3.0-or-later
// Rate functions: map normalised time t in [0,1] to progress. Same shapes as
// Manim Community's rate_functions, so scenes line up.
#pragma once
#include <functional>

namespace manito::anim {

using RateFn = std::function<double(double)>;

double linear(double t);
double smooth(double t, double inflection = 10.0);
double rush_into(double t);
double rush_from(double t);
double slow_into(double t);
double double_smooth(double t);
double there_and_back(double t, double inflection = 10.0);
double ease_in_sine(double t);
double ease_out_sine(double t);
double ease_in_out_sine(double t);

}  // namespace manito::anim
