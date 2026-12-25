// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Exact text coverage for Manito paths (T30): the font engine's Exact path (vfe::exact, any affine
// matrix, no atlas, nothing baked in advance) rasterizes the cubic paths text_glyphs() produces,
// into an 8-bit coverage bitmap. The engine's CPU model is the reference and runs without Vulkan;
// pass a vfe::exact::Rasterizer that has a vk_compute device and the same call runs on the GPU
// (overlapping contours are redone by the CPU model, as the engine documents).
#include <cstdint>
#include <vector>

#include "manito/path/path.hh"

namespace vfe::exact { class Rasterizer; }

namespace manito::tex {

// world_to_pixel maps the path's world units to pixels of a w x h bitmap (y down in the bitmap).
// out gets w*h bytes (255 = fully covered), nonzero winding, overlaps united. `gpu` may be null.
// Returns false when w or h is not positive or the GPU call failed (out then holds the CPU result).
bool exact_coverage(const std::vector<path::Path>& glyphs, const path::Affine& world_to_pixel,
                    int w, int h, std::vector<uint8_t>& out,
                    vfe::exact::Rasterizer* gpu = nullptr);

// One glyph already in pixel space with its colour (0..1 floats) and alpha.
struct PixelGlyph {
  path::Path px;
  float r = 1, g = 1, b = 1, alpha = 1;
};

// Paints the glyphs over an RGBA8 frame (w*h*4 bytes, top row first) with the Exact coverage:
// one coverage bitmap per distinct colour+alpha (glyphs of one colour are united), then
// source-over with coverage*alpha, in the frame's own (sRGB-coded) values. Returns false if a
// coverage call failed (the CPU result was still applied).
bool composite_exact(uint8_t* rgba, int w, int h, const std::vector<PixelGlyph>& glyphs,
                     vfe::exact::Rasterizer* gpu = nullptr);

}  // namespace manito::tex
