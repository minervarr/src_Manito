// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/anim/tween.hh"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

namespace manito::anim {

Animation group(std::vector<Animation> children, std::vector<Tick> offsets) {
  offsets.resize(children.size(), 0);
  Tick total = 0;
  for (size_t i = 0; i < children.size(); ++i) {
    offsets[i] = std::max<Tick>(offsets[i], 0);
    total = std::max(total, offsets[i] + std::max<Tick>(children[i].duration, 0));
  }
  auto kids = std::make_shared<std::vector<Animation>>(std::move(children));
  auto offs = std::make_shared<std::vector<Tick>>(std::move(offsets));
  Animation g;
  g.duration = total;
  g.rate = linear;
  g.interpolate = [kids, offs, total](double p) {
    const double t = p * static_cast<double>(total);  // ticks into the group
    // Unstarted children first (latest first, progress 0), then the started
    // ones in order -- same rule as Timeline::evaluate.
    for (size_t i = kids->size(); i-- > 0;) {
      const Animation& c = (*kids)[i];
      if (t < static_cast<double>((*offs)[i]) && c.interpolate) c.interpolate(0.0);
    }
    for (size_t i = 0; i < kids->size(); ++i) {
      const Animation& c = (*kids)[i];
      const double start = static_cast<double>((*offs)[i]);
      if (t < start) continue;
      const double dur = static_cast<double>(c.duration);
      const double alpha = dur > 0 ? std::min((t - start) / dur, 1.0) : 1.0;
      const double q = alpha >= 1.0 ? 1.0 : (c.rate ? c.rate(alpha) : alpha);
      if (c.interpolate) c.interpolate(q);
    }
  };
  return g;
}

Animation lagged_start(std::vector<Animation> children, double lag_ratio) {
  std::vector<Tick> offsets(children.size(), 0);
  Tick at = 0;
  for (size_t i = 0; i < children.size(); ++i) {
    offsets[i] = at;
    at += static_cast<Tick>(std::llround(
        lag_ratio * static_cast<double>(std::max<Tick>(children[i].duration, 0))));
  }
  return group(std::move(children), std::move(offsets));
}

}  // namespace manito::anim
