// SPDX-License-Identifier: AGPL-3.0-or-later
// Renders one part of an export into a .manitoparte file, resuming if the file
// already holds valid frames.
#include <algorithm>

#include "manito/anim/timeline.hh"
#include "manito/parte/parte.hh"
#include "manito/render/frame_renderer.hh"
#include "manito/scenes/registry.hh"

namespace manito::parte {

bool render_part(const RenderPlan& plan, std::string& err) {
  std::unique_ptr<scene::Scene> sc = scenes::make_scene(plan.scene_name);
  if (!sc) { err = "unknown scene '" + plan.scene_name + "'"; return false; }
  if (plan.part_k < 1 || plan.part_k > plan.part_n) { err = "part K must satisfy 1 <= K <= N"; return false; }
  try {
    sc->build(plan.width, plan.height, plan.fps);
    int64_t total = anim::frame_count(sc->duration(), plan.fps);
    if (plan.frame_limit >= 0) total = std::min(total, plan.frame_limit);
    if (plan.part_n > total) { err = "more parts than frames"; return false; }

    render::FrameRenderer fr(static_cast<uint32_t>(plan.width), static_cast<uint32_t>(plan.height));
    Manifest m;
    m.scene_name = plan.scene_name;
    m.scene_hash = scene_hash(plan.scene_name, sc->duration());
    m.width = plan.width; m.height = plan.height; m.fps = plan.fps; m.quality = plan.quality;
    m.total_frames = total;
    m.part_k = plan.part_k; m.part_n = plan.part_n;
    split_range(total, plan.part_k, plan.part_n, m.first_frame, m.end_frame);
    m.manito_version = manito_version();
    m.framework_version = framework_version();
    m.fingerprint = fr.fingerprint();
    if (plan.on_device) plan.on_device(m.fingerprint);

    PartWriter w;
    int64_t resumed = 0;
    if (!w.open(plan.out_path, m, resumed, err)) return false;
    render::Frame frame;
    const int64_t count = m.frame_count();
    if (plan.progress) plan.progress(resumed, count);
    for (int64_t i = resumed; i < count; ++i) {
      const anim::Tick t = anim::frame_time(m.first_frame + i, plan.fps);
      if (!fr.render([&](Canvas& c) { sc->render(t, c, plan.width, plan.height); }, frame)) {
        err = "GPU render failed at frame " + std::to_string(m.first_frame + i);
        return false;
      }
      if (!w.append(frame.rgba.data(), frame.rgba.size(), err)) return false;
      if (plan.progress) plan.progress(i + 1, count);
    }
    return true;
  } catch (const std::exception& e) {
    err = e.what();
    return false;
  }
}

}  // namespace manito::parte
