// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "manito/path/path.hh"

namespace manito::scene {

using path::Vec2;

// Manim's MovingCamera frame: a centre and a width in world units; the height
// follows from the output aspect ratio. y points up.
struct Camera {
  Vec2 center{0, 0};
  double width = 8.0 * 16.0 / 9.0;  // Manim default frame: 14.2222 x 8
  double aspect = 16.0 / 9.0;       // output width / height

  double height() const { return width / aspect; }
  Vec2 bottom() const { return {center.x, center.y - height() / 2}; }
  // World point -> pixel (y down) for a W x H output.
  Vec2 to_pixel(Vec2 w, double W, double H) const {
    const double s = W / width;
    return {(w.x - center.x) * s + W / 2, H / 2 - (w.y - center.y) * s};
  }
  double pixels_per_unit(double W) const { return W / width; }
};

}  // namespace manito::scene
