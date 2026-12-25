// SPDX-License-Identifier: AGPL-3.0-or-later
// Mobject tree -> Canvas calls. The fast path (SDF rect and capsules) is used
// for squares and strokes; only arbitrary filled paths (glyphs) go through the
// winding-fill pass (roadmap rule 8).
#include <algorithm>
#include <cmath>
#include <vector>

#include "canvas.hh"
#include "manito/anim/profile.hh"
#include "manito/scene/scene.hh"

namespace manito::scene {

namespace {

::Color to_canvas(Color c, double alpha) {
  return ::Color{static_cast<float>(c.r), static_cast<float>(c.g), static_cast<float>(c.b),
                 static_cast<float>(std::clamp(alpha, 0.0, 1.0))};
}

void draw_one(const Mobject& m, const Camera& cam, Canvas& canvas, double W, double H,
              std::vector<ExactGlyph>* exact) {
  if (m.path.empty()) return;
  const Transient& t = m.t;
  const double fill_a = m.style.fill_opacity * t.opacity * t.fill_mul;
  const double sw = std::max(m.style.stroke_width, t.outline);
  const double stroke_a =
      (m.style.stroke_width > 0 ? m.style.stroke_opacity : 1.0) * t.opacity * t.stroke_mul;
  const Color stroke_c = m.style.stroke_width > 0 ? m.style.stroke : m.style.fill;
  if (fill_a <= 0.0 && (sw <= 0.0 || stroke_a <= 0.0)) return;

  namespace pf = manito::profile;
  const std::int64_t t_xf = pf::enabled() ? pf::now() : 0;
  Path p = m.path;
  if (t.scale != 1.0) {
    const path::Bounds b = path::bounds(p);
    if (b.valid) p = path::transform(p, path::Affine::scale_about(t.scale, b.center()));
  }
  if (t.shift.x != 0.0 || t.shift.y != 0.0)
    p = path::transform(p, path::Affine::translate(t.shift.x, t.shift.y));
  const bool partial = t.draw_a > 0.0 || t.draw_b < 1.0;
  if (partial) p = path::partial(p, t.draw_a, t.draw_b);
  if (p.empty()) { if (t_xf) pf::add(pf::Transform, pf::now() - t_xf); return; }

  // World -> pixel as one affine map (y flips).
  const double s = cam.pixels_per_unit(W);
  const path::Affine to_px{s, 0, 0, -s, W / 2 - s * cam.center.x, H / 2 + s * cam.center.y};
  p = path::transform(p, to_px);
  const double stroke_px = sw * 0.01 * s;  // Manim: width * 0.01 world units
  if (t_xf) pf::add(pf::Transform, pf::now() - t_xf);

  if (m.axis_rect && !partial) {
    pf::Scope emit(pf::Emit);
    const path::Bounds b = path::bounds(p);
    const float x = static_cast<float>(b.min.x), y = static_cast<float>(b.min.y);
    const float w = static_cast<float>(b.width()), h = static_cast<float>(b.height());
    if (fill_a > 0.0) canvas.rect(x, y, w, h, to_canvas(m.style.fill, fill_a));
    if (stroke_px > 0.0 && stroke_a > 0.0) {
      // Stroke is centred on the edge; rectOutline draws just inside its box.
      const float e = static_cast<float>(stroke_px * 0.5);
      canvas.rectOutline(x - e, y - e, w + 2 * e, h + 2 * e, to_canvas(stroke_c, stroke_a), 0.0f,
                         static_cast<float>(stroke_px));
    }
    return;
  }

  // Exact text: a fill-only glyph is held back whole (no stroke, not mid-Create), the caller
  // rasterizes it with the font engine's Exact path.
  if (exact && m.glyph && !partial && fill_a > 0.0 && !(stroke_px > 0.0 && stroke_a > 0.0)) {
    exact->push_back({p, m.style.fill, fill_a});
    return;
  }

  std::vector<path::Polyline> lines;
  { pf::Scope fl(pf::Flatten); lines = path::flatten(p, 0.2); }
  pf::Scope emit(pf::Emit);
  if (fill_a > 0.0 && !partial) {
    std::vector<float> xy;
    std::vector<int> lens;
    for (const path::Polyline& pl : lines) {
      if (pl.pts.size() < 3) continue;
      for (const Vec2& q : pl.pts) {
        xy.push_back(static_cast<float>(q.x));
        xy.push_back(static_cast<float>(q.y));
      }
      lens.push_back(static_cast<int>(pl.pts.size()));
    }
    if (!lens.empty())
      canvas.fillPolygons(xy.data(), lens.data(), static_cast<int>(lens.size()),
                          to_canvas(m.style.fill, fill_a));
  }
  if (stroke_px > 0.0 && stroke_a > 0.0) {
    for (const path::Polyline& pl : lines) {
      std::vector<float> xy;
      for (const Vec2& q : pl.pts) {
        xy.push_back(static_cast<float>(q.x));
        xy.push_back(static_cast<float>(q.y));
      }
      if (pl.closed && !pl.pts.empty()) {
        xy.push_back(static_cast<float>(pl.pts.front().x));
        xy.push_back(static_cast<float>(pl.pts.front().y));
      }
      if (xy.size() >= 4)
        canvas.polyline(xy.data(), static_cast<int>(xy.size() / 2),
                        static_cast<float>(stroke_px), to_canvas(stroke_c, stroke_a));
    }
  }
}

}  // namespace

void draw_mobject(const Mobject& m, const Camera& cam, Canvas& canvas, double W, double H,
                  std::vector<ExactGlyph>* exact) {
  draw_one(m, cam, canvas, W, H, exact);
  for (const MobPtr& c : m.children) draw_mobject(*c, cam, canvas, W, H, exact);
}

}  // namespace manito::scene
