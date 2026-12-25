// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <cstdint>
#include <string>

namespace manito::video {

struct Quality {
  const char* name;  // "l", "m", "h", "p", "k"
  int width, height, fps;
};
// Manim's presets: l 480p15, m 720p30, h 1080p60, p 1440p60, k 2160p60.
// Returns nullptr for an unknown name. Resolution and fps are otherwise free:
// callers may pass any size and rate to VideoWriter.
const Quality* find_quality(const std::string& name);

// Which encoder VideoWriter uses. Auto = hevc_nvenc if the GPU really encodes
// (checked once with a tiny test encode), else libx265, else libx264.
enum class Encoder { Auto, Nvenc, X265, X264 };
// Parses "auto|nvenc|x265|x264"; returns false for anything else.
bool parse_encoder(const std::string& name, Encoder& out);

struct VideoOptions {
  int width = 1920, height = 1080, fps = 60;
  Encoder encoder = Encoder::Auto;
  // Lossless archive: RGB 4:4:4 HEVC (bit-exact with the rendered frames)
  // instead of the lossy "upload" file (HEVC Main10, 4:2:0).
  bool master = false;
  int crf = 18;                    // libx264 path only (--encoder x264)
  std::string preset = "medium";   // libx264 path only
};

// Pipes RGBA frames (tightly packed, top row first) into ffmpeg.
class VideoWriter {
 public:
  VideoWriter() = default;
  ~VideoWriter();
  VideoWriter(const VideoWriter&) = delete;
  VideoWriter& operator=(const VideoWriter&) = delete;

  bool open(const std::string& path, const VideoOptions& opt, std::string& error);
  bool write(const uint8_t* rgba, size_t bytes);
  // Closes the pipe and waits for ffmpeg. Returns false if it failed.
  bool close(std::string& error);
  bool is_open() const { return fd_ >= 0; }
  // Description of the encoder chosen by open(), e.g. "hevc_nvenc (upload)".
  const std::string& encoder_name() const { return name_; }

 private:
  int fd_ = -1;
  int pid_ = -1;
  std::string name_;
};

}  // namespace manito::video
