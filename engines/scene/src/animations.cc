// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/scene/animations.hh"

#include <algorithm>
#include <cmath>

#include "manito/anim/rate.hh"
#include "manito/anim/tween.hh"

namespace manito::scene {

namespace {
double mix(double a, double b, double t) { return a + (b - a) * t; }

// Every mobject in the tree that has a path of its own.
void leaves(const MobPtr& m, std::vector<MobPtr>& out) {
  if (!m->path.empty()) out.push_back(m);
  for (const MobPtr& c : m->children) leaves(c, out);
}
void all(const MobPtr& m, std::vector<MobPtr>& out) {
  out.push_back(m);
  for (const MobPtr& c : m->children) all(c, out);
}
}  // namespace

Anim fade_in(MobPtr m, double scale) {
  Anim r;
  r.adds = {m};
  r.a.duration = anim::seconds(kDefaultRun);
  r.a.rate = [](double t) { return anim::smooth(t); };
  r.a.interpolate = [m, scale](double p) {
    std::vector<MobPtr> v;
    all(m, v);
    for (const MobPtr& k : v) {
      k->t.opacity = p;
      k->t.scale = mix(scale, 1.0, p);
    }
  };
  return r;
}

Anim fade_out(MobPtr m) {
  Anim r;
  r.adds = {m};
  r.a.duration = anim::seconds(kDefaultRun);
  r.a.rate = [](double t) { return anim::smooth(t); };
  r.a.interpolate = [m](double p) {
    std::vector<MobPtr> v;
    all(m, v);
    for (const MobPtr& k : v) k->t.opacity = 1.0 - p;
  };
  return r;
}

Anim create(MobPtr m) {
  Anim r;
  r.adds = {m};
  r.a.duration = anim::seconds(kDefaultRun);
  r.a.rate = [](double t) { return anim::smooth(t); };  // Manim's Create keeps the default rate
  r.a.interpolate = [m](double p) {
    std::vector<MobPtr> v;
    leaves(m, v);
    for (const MobPtr& k : v) {
      k->t.draw_a = 0;
      k->t.draw_b = p;
      // Fill (if any) appears with the outline, like ShowPartial.
    }
  };
  return r;
}

Anim write(MobPtr m) {
  std::vector<MobPtr> glyphs;
  leaves(m, glyphs);
  const size_t n = std::max<size_t>(glyphs.size(), 1);
  const double lag = std::min(4.0 / static_cast<double>(n), 0.2);

  // DrawBorderThenFill per glyph: first half draws the outline, second half
  // fades the fill in while the outline fades out.
  std::vector<anim::Animation> kids;
  for (const MobPtr& g : glyphs) {
    anim::Animation a;
    a.duration = anim::seconds(1.0);
    a.rate = anim::linear;
    a.interpolate = [g](double q) {
      g->t.outline = 2.0;
      if (q <= 0) {
        g->t.draw_a = 0; g->t.draw_b = 0;
        g->t.fill_mul = 0; g->t.stroke_mul = 0;
      } else if (q < 0.5) {
        g->t.draw_a = 0; g->t.draw_b = 2 * q;
        g->t.fill_mul = 0; g->t.stroke_mul = 1;
      } else {
        const double f = (q - 0.5) * 2;
        g->t.draw_a = 0; g->t.draw_b = 1;
        g->t.fill_mul = f; g->t.stroke_mul = 1 - f;
      }
    };
    kids.push_back(std::move(a));
  }
  Anim r;
  r.adds = {m};
  r.a = anim::lagged_start(std::move(kids), lag);
  // Manim: 1 s for short text, 2 s for 15+ pieces.
  r.a.duration = anim::seconds(glyphs.size() < 15 ? 1.0 : 2.0);
  return r;
}

Anim shift(MobPtr m, Vec2 to, Vec2 from) {
  Anim r;
  r.adds = {m};
  r.a.duration = anim::seconds(kDefaultRun);
  r.a.rate = [](double t) { return anim::smooth(t); };
  r.a.interpolate = [m, from, to](double p) {
    std::vector<MobPtr> v;
    all(m, v);
    const Vec2 d{mix(from.x, to.x, p), mix(from.y, to.y, p)};
    for (const MobPtr& k : v) k->t.shift = d;
  };
  return r;
}

Anim camera_to(Camera* cam, double fw, Vec2 fc, double tw, Vec2 tc) {
  Anim r;
  r.a.duration = anim::seconds(kDefaultRun);
  r.a.rate = [](double t) { return anim::smooth(t); };
  r.a.interpolate = [cam, fw, fc, tw, tc](double p) {
    cam->width = mix(fw, tw, p);
    cam->center = {mix(fc.x, tc.x, p), mix(fc.y, tc.y, p)};
  };
  return r;
}

}  // namespace manito::scene
