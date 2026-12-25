// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/anim/rate.hh"

#include <algorithm>
#include <cmath>

namespace manito::anim {

namespace {
double sigmoid(double x) { return 1.0 / (1.0 + std::exp(-x)); }
constexpr double kPi = 3.14159265358979323846;
}  // namespace

double linear(double t) { return t; }

double smooth(double t, double inflection) {
  const double error = sigmoid(-inflection / 2.0);
  const double v = (sigmoid(inflection * (t - 0.5)) - error) / (1.0 - 2.0 * error);
  return std::clamp(v, 0.0, 1.0);
}

double rush_into(double t) { return 2.0 * smooth(t / 2.0); }
double rush_from(double t) { return 2.0 * smooth(t / 2.0 + 0.5) - 1.0; }

double slow_into(double t) { return std::sqrt(1.0 - (1.0 - t) * (1.0 - t)); }

double double_smooth(double t) {
  return t < 0.5 ? 0.5 * smooth(2.0 * t) : 0.5 * (1.0 + smooth(2.0 * t - 1.0));
}

double there_and_back(double t, double inflection) {
  return smooth(t < 0.5 ? 2.0 * t : 2.0 * (1.0 - t), inflection);
}

double ease_in_sine(double t) { return 1.0 - std::cos(t * kPi / 2.0); }
double ease_out_sine(double t) { return std::sin(t * kPi / 2.0); }
double ease_in_out_sine(double t) { return -(std::cos(kPi * t) - 1.0) / 2.0; }

}  // namespace manito::anim
