// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/tex/exact_coverage.hh"

#include <algorithm>

#include "exact_gpu.hh"

namespace manito::tex {
namespace {

void toSegs(const path::Path& p, std::vector<vfe::exact::Seg>& out) {
  for (const path::Contour& c : p.contours) {
    const size_t n = c.segments();
    for (size_t i = 0; i < n; ++i) {
      vfe::exact::Seg s;
      s.kind = vfe::exact::kCubic;
      for (int k = 0; k < 4; ++k) {
        s.p[k][0] = (float)c.pts[3 * i + (size_t)k].x;
        s.p[k][1] = (float)c.pts[3 * i + (size_t)k].y;
      }
      out.push_back(s);
    }
    // A contour that is not marked closed still fills as closed (nonzero fill closes it).
    if (n && !c.closed) {
      const path::Vec2 a = c.pts.back(), b = c.pts.front();
      if (a.x != b.x || a.y != b.y) {
        vfe::exact::Seg s;
        s.kind = vfe::exact::kLine;
        s.p[0][0] = (float)a.x; s.p[0][1] = (float)a.y;
        s.p[1][0] = (float)b.x; s.p[1][1] = (float)b.y;
        out.push_back(s);
      }
    }
  }
}

}  // namespace

bool exact_coverage(const std::vector<path::Path>& glyphs, const path::Affine& m, int w, int h,
                    std::vector<uint8_t>& out, vfe::exact::Rasterizer* gpu) {
  if (w <= 0 || h <= 0) return false;
  out.assign((size_t)w * (size_t)h, 0);
  vfe::exact::Xf xf;
  xf.a = (float)m.a; xf.b = (float)m.b; xf.c = (float)m.c; xf.d = (float)m.d;
  xf.tx = (float)m.tx; xf.ty = (float)m.ty;

  // One cell per glyph would leave gaps between them; the whole run is ONE cell (one set of
  // curves), so overlapping glyphs are united like overlapping contours.
  std::vector<vfe::exact::Seg> segs;
  for (const path::Path& g : glyphs) toSegs(g, segs);
  if (segs.empty()) return true;

  std::vector<int32_t> acc;
  std::vector<vfe::AreaEdge> scratch;
  std::vector<uint8_t> cpu;
  vfe::exact::rasterize(segs, xf, w, h, cpu, acc, scratch);
  out = cpu;
  if (!gpu || gpu->backend() != vfe::exact::Rasterizer::Backend::Gpu) return true;

  vfe::exact::Cell cell;
  cell.segs = &segs; cell.xf = xf; cell.w = w; cell.h = h;
  std::vector<std::vector<uint8_t>> cov;
  if (!gpu->rasterize({cell}, cov) || cov.size() != 1 || cov[0].size() != out.size()) return false;
  out = std::move(cov[0]);
  return true;
}

bool composite_exact(uint8_t* rgba, int w, int h, const std::vector<PixelGlyph>& glyphs,
                     vfe::exact::Rasterizer* gpu) {
  if (!rgba || w <= 0 || h <= 0) return false;
  bool ok = true;
  std::vector<bool> done(glyphs.size(), false);
  for (size_t i = 0; i < glyphs.size(); ++i) {
    if (done[i]) continue;
    std::vector<path::Path> group;  // same colour + alpha, painted in the order met
    for (size_t j = i; j < glyphs.size(); ++j) {
      if (done[j]) continue;
      const PixelGlyph& a = glyphs[i]; const PixelGlyph& b = glyphs[j];
      if (a.r != b.r || a.g != b.g || a.b != b.b || a.alpha != b.alpha) continue;
      group.push_back(b.px);
      done[j] = true;
    }
    std::vector<uint8_t> cov;
    if (!exact_coverage(group, path::Affine{}, w, h, cov, gpu)) { ok = false; continue; }
    const PixelGlyph& c = glyphs[i];
    const float col[3] = {c.r * 255.0f, c.g * 255.0f, c.b * 255.0f};
    for (size_t k = 0; k < cov.size(); ++k) {
      if (!cov[k]) continue;
      const float a = (cov[k] / 255.0f) * c.alpha;
      uint8_t* d = rgba + k * 4;
      for (int ch = 0; ch < 3; ++ch) {
        const float v = d[ch] + (col[ch] - d[ch]) * a;
        d[ch] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v + 0.5f);
      }
    }
  }
  return ok;
}

}  // namespace manito::tex
