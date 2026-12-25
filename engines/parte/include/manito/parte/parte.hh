// SPDX-License-Identifier: AGPL-3.0-or-later
// Intermediate part files: a frame range rendered losslessly so that a long
// export can be split, resumed, merged and (later) rendered by other people.
// Model: musicAudioCreator's .brava (docs/24_brava.tex). Byte layout and
// rationale: docs/parte.tex.
#pragma once
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace manito::parte {

// THE one place where the extension lives (the author picks the final name).
constexpr const char* kExtension = ".manitoparte";
constexpr uint32_t kFormatVersion = 1;

// What a part file says about itself. Serialized as "key=value\n" lines in a
// fixed order, so equal manifests are equal bytes.
struct Manifest {
  std::string scene_name;
  std::string scene_hash;        // SHA-256 hex, see scene_hash()
  int width = 0, height = 0, fps = 0;
  std::string quality;           // preset name (l m h p k) or "custom"
  int64_t total_frames = 0;      // frames of the whole export
  int part_k = 1, part_n = 1;    // this is part K of N
  int64_t first_frame = 0;       // this part holds [first_frame, end_frame)
  int64_t end_frame = 0;
  std::string manito_version;
  std::string framework_version;
  std::string fingerprint;       // GPU vendor/device/driver that rendered it

  std::string serialize() const;
  static bool parse(const std::string& text, Manifest& out);
  int64_t frame_count() const { return end_frame - first_frame; }
  // Everything that must match across the parts of one export, except the
  // fingerprint and the versions (those have their own policy). Empty if equal.
  std::string settings_diff(const Manifest& o) const;
};

// Frames [first, end) of part k of n, split evenly (sizes differ by at most 1).
void split_range(int64_t total, int k, int n, int64_t& first, int64_t& end);

// SHA-256 of what defines a scene: its name, the hash of the scenes/ sources
// compiled into this binary, and the evaluated timeline length in ticks.
// (A scene is C++ code, so the source hash is the honest "definition".)
std::string scene_hash(const std::string& name, int64_t duration_ticks);
std::string manito_version();
std::string framework_version();

// ---- file access -------------------------------------------------------------
struct ScanResult {
  bool header_ok = false;            // magic, manifest and its hash are valid
  Manifest manifest;
  std::vector<std::string> hashes;   // hex SHA-256 of each valid frame, in order
  uint64_t valid_bytes = 0;          // file prefix that is fully valid
  uint64_t file_bytes = 0;
  std::string error;
};
// Validates a part file front to back: every record is decompressed and its
// SHA-256 checked. Stops at the first bad or torn record.
ScanResult scan(const std::string& path);

// Appends frames to a part file (creating it, or resuming a valid prefix).
class PartWriter {
 public:
  ~PartWriter();
  // New file, or resume: an existing file must carry exactly `m`; a torn tail
  // is truncated. `resumed_frames` = frames already valid.
  bool open(const std::string& path, const Manifest& m, int64_t& resumed_frames, std::string& err);
  // Appends frame `first_frame + frames_done()`; flushed before returning.
  bool append(const uint8_t* rgba, size_t bytes, std::string& err);
  int64_t frames_done() const { return done_; }
  void close();
 private:
  std::FILE* f_ = nullptr;
  Manifest m_;
  int64_t done_ = 0;
};

// Streams the frames of a valid file. `frame(index, rgba)` gets absolute
// frame numbers. Returns false (with err) on any hash or format error.
bool read_frames(const std::string& path,
                 const std::function<bool(int64_t, const std::vector<uint8_t>&)>& frame,
                 std::string& err);

// ---- merging ---------------------------------------------------------------
struct JoinOptions {
  bool allow_mixed = false;  // accept parts from different GPUs / versions
};
struct JoinInfo {
  Manifest first;                       // manifest of part 1 (common settings)
  std::vector<std::string> paths_sorted;  // in part order
  std::vector<std::string> fingerprints;  // distinct fingerprints seen
};
// Verifies: same scene hash and settings, parts 1..N present once, ranges
// contiguous and covering all frames, every part complete, every frame hash.
bool verify_parts(const std::vector<std::string>& paths, const JoinOptions& opt,
                  JoinInfo& info, std::string& err);
// verify_parts() then calls `frame` for every frame in order (hash-checked again).
bool join_parts(const std::vector<std::string>& paths, const JoinOptions& opt, JoinInfo& info,
                const std::function<bool(const Manifest&, int64_t, const std::vector<uint8_t>&)>& frame,
                std::string& err);

// ---- rendering -------------------------------------------------------------
struct RenderPlan {
  std::string scene_name;
  int width = 1920, height = 1080, fps = 60;
  std::string quality = "custom";
  int64_t frame_limit = -1;   // >= 0: only the first frames of the scene (tests)
  int part_k = 1, part_n = 1;
  std::string out_path;
  std::function<void(int64_t done, int64_t total)> progress;  // optional
  std::function<void(const std::string& fingerprint)> on_device;  // optional
};
// Renders (or resumes) one part. Skips frames already valid in out_path.
bool render_part(const RenderPlan& plan, std::string& err);

}  // namespace manito::parte
