// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/video/video.hh"

#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <vector>

namespace manito::video {

namespace {
const Quality kQualities[] = {
    {"l", 854, 480, 15}, {"m", 1280, 720, 30}, {"h", 1920, 1080, 60},
    {"p", 2560, 1440, 60}, {"k", 3840, 2160, 60},
};
}  // namespace

const Quality* find_quality(const std::string& name) {
  for (const Quality& q : kQualities)
    if (name == q.name) return &q;
  return nullptr;
}

bool parse_encoder(const std::string& n, Encoder& out) {
  if (n == "auto") out = Encoder::Auto;
  else if (n == "nvenc") out = Encoder::Nvenc;
  else if (n == "x265") out = Encoder::X265;
  else if (n == "x264") out = Encoder::X264;
  else return false;
  return true;
}

namespace {
using Args = std::vector<std::string>;

// Encoder flags. Every NVENC flag below was accepted by the driver in a real
// 2 s 1080p60 test encode (2026-12-19, see ROADMAP.tex); none had to be dropped.
// Upload: HEVC Main10 from 10-bit 4:2:0, constant quality ~ CQ 14 with the
// slowest preset, two-pass full resolution, adaptive quantisation, B-frames.
const Args kNvencUpload = {
    "-c:v", "hevc_nvenc", "-preset", "p7", "-tune", "hq", "-profile:v", "main10",
    "-pix_fmt", "p010le", "-rc", "vbr", "-cq", "14", "-b:v", "0", "-multipass", "fullres",
    "-spatial-aq", "1", "-temporal-aq", "1", "-rc-lookahead", "32", "-bf", "4",
    "-b_ref_mode", "middle", "-tag:v", "hvc1", "-movflags", "+faststart"};
// Master: NVENC lossless, RGB kept as RGB (gbrp = planar 4:4:4 G,B,R): no
// colour-matrix conversion, so decoded frames equal the rendered RGBA8 bit for
// bit (verified: PSNR inf). yuv444p16le is accepted but NVENC silently encodes
// 10 bits and the RGB->YUV rounding is not invertible, so it is not lossless.
const Args kNvencMaster = {
    "-c:v", "hevc_nvenc", "-preset", "p7", "-tune", "lossless", "-profile:v", "rext",
    "-pix_fmt", "gbrp", "-tag:v", "hvc1", "-movflags", "+faststart"};
const Args kX265Upload = {"-c:v", "libx265", "-crf", "16", "-preset", "slow", "-pix_fmt",
                          "yuv420p10le", "-tag:v", "hvc1", "-movflags", "+faststart"};
const Args kX265Master = {"-c:v", "libx265", "-preset", "slow", "-x265-params", "lossless=1:log-level=error",
                          "-pix_fmt", "gbrp", "-tag:v", "hvc1", "-movflags", "+faststart"};

// Runs a program silently; true when it exits with 0.
bool run_quiet(const Args& args) {
  const pid_t pid = ::fork();
  if (pid < 0) return false;
  if (pid == 0) {
    const int nul = ::open("/dev/null", O_RDWR);
    if (nul >= 0) { ::dup2(nul, 0); ::dup2(nul, 1); ::dup2(nul, 2); }
    std::vector<char*> a;
    for (const std::string& s : args) a.push_back(const_cast<char*>(s.c_str()));
    a.push_back(nullptr);
    ::execvp(a[0], a.data());
    _exit(127);
  }
  int status = 0;
  if (::waitpid(pid, &status, 0) < 0) return false;
  return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

// Tiny real encode with the given encoder flags: tells whether the GPU/driver
// or library works, which `ffmpeg -encoders` (only a list) cannot.
bool probe(const Args& enc) {
  Args a = {"ffmpeg", "-v", "error", "-f", "lavfi", "-i", "color=size=256x256:rate=30",
            "-frames:v", "3"};
  for (size_t i = 0; i < enc.size(); ++i) {
    if (enc[i] == "-movflags") { ++i; continue; }  // muxer option, not for -f null
    a.push_back(enc[i]);
  }
  a.insert(a.end(), {"-f", "null", "-"});
  return run_quiet(a);
}

bool nvenc_ok(bool master) {
  static int cache[2] = {-1, -1};
  int& c = cache[master ? 1 : 0];
  if (c < 0) c = probe(master ? kNvencMaster : kNvencUpload) ? 1 : 0;
  return c == 1;
}
bool x265_ok(bool master) {
  static int cache[2] = {-1, -1};
  int& c = cache[master ? 1 : 0];
  if (c < 0) c = probe(master ? kX265Master : kX265Upload) ? 1 : 0;
  return c == 1;
}
}  // namespace

VideoWriter::~VideoWriter() {
  std::string ignored;
  if (fd_ >= 0) close(ignored);
}

bool VideoWriter::open(const std::string& path, const VideoOptions& o, std::string& error) {
  if (fd_ >= 0) { error = "already open"; return false; }
  if (o.width <= 0 || o.height <= 0 || o.fps <= 0) { error = "bad size or fps"; return false; }
  // NVENC HEVC refuses frames smaller than 144 px (measured); use x265 there.
  const bool nvenc_size = o.width >= 144 && o.height >= 144;
  Encoder e = o.encoder;
  if (e == Encoder::Auto) {
    if (nvenc_size && nvenc_ok(o.master)) e = Encoder::Nvenc;
    else if (x265_ok(o.master)) e = Encoder::X265;
    else e = Encoder::X264;
  } else if (e == Encoder::Nvenc && !(nvenc_size && nvenc_ok(o.master))) {
    error = "hevc_nvenc is not usable here (no NVIDIA GPU/driver, or frame under 144 px)";
    return false;
  } else if (e == Encoder::X265 && !x265_ok(o.master)) {
    error = "libx265 is not available in this ffmpeg";
    return false;
  }
  Args enc;
  // 4:2:0 formats need even dimensions; pad by one pixel instead of failing.
  // RGB masters keep the exact frame size.
  bool pad = !o.master;
  switch (e) {
    case Encoder::Nvenc:
      enc = o.master ? kNvencMaster : kNvencUpload;
      name_ = o.master ? "hevc_nvenc (master: lossless RGB 4:4:4)" : "hevc_nvenc (HEVC Main10, cq 14)";
      break;
    case Encoder::X265:
      enc = o.master ? kX265Master : kX265Upload;
      name_ = o.master ? "libx265 (master: lossless RGB 4:4:4)" : "libx265 (HEVC 10-bit, crf 16)";
      break;
    default:
      if (o.master) {
        enc = {"-c:v", "libx264rgb", "-preset", o.preset, "-qp", "0", "-pix_fmt", "rgb24",
               "-movflags", "+faststart"};
        name_ = "libx264rgb (master: lossless RGB)";
      } else {
        enc = {"-c:v", "libx264", "-preset", o.preset, "-crf", std::to_string(o.crf),
               "-pix_fmt", "yuv420p", "-movflags", "+faststart"};
        name_ = "libx264 (H.264, crf " + std::to_string(o.crf) + ")";
      }
  }
  // Input stays RGBA8: the renderer reads back 8 bits per channel. Feeding
  // rgba64le would need a 16-bit readback (future work, see ROADMAP.tex).
  const std::string size = std::to_string(o.width) + "x" + std::to_string(o.height);
  std::vector<std::string> args = {
      "ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgba",
      "-s", size, "-r", std::to_string(o.fps), "-i", "-", "-an"};
  if (pad) {
    // YUV outputs: convert with the BT.709 matrix (swscale's default is BT.601)
    // and tag the stream, so players and upload platforms do not guess the
    // matrix. RGB masters need neither.
    args.push_back("-vf");
    args.push_back("pad=ceil(iw/2)*2:ceil(ih/2)*2,scale=out_color_matrix=bt709:out_range=tv");
  }
  args.insert(args.end(), enc.begin(), enc.end());
  if (pad) {
    args.insert(args.end(), {"-colorspace", "bt709", "-color_primaries", "bt709",
                             "-color_trc", "bt709", "-color_range", "tv"});
    // hevc_nvenc ignores the primaries/transfer options in its VUI (measured);
    // write all three into the bitstream explicitly.
    const char* vui = "colour_primaries=1:transfer_characteristics=1:matrix_coefficients=1";
    args.push_back("-bsf:v");
    args.push_back(std::string(e == Encoder::X264 ? "h264_metadata=" : "hevc_metadata=") + vui);
  }
  args.push_back(path);
  int fds[2];
  if (::pipe(fds) != 0) { error = std::strerror(errno); return false; }
  ::signal(SIGPIPE, SIG_IGN);  // a dead ffmpeg should be an error, not a crash
  const pid_t pid = ::fork();
  if (pid < 0) { error = std::strerror(errno); ::close(fds[0]); ::close(fds[1]); return false; }
  if (pid == 0) {
    ::dup2(fds[0], STDIN_FILENO);
    ::close(fds[0]);
    ::close(fds[1]);
    std::vector<char*> a;
    for (std::string& s : args) a.push_back(s.data());
    a.push_back(nullptr);
    ::execvp(a[0], a.data());
    _exit(127);
  }
  ::close(fds[0]);
  fd_ = fds[1];
  pid_ = pid;
  return true;
}

bool VideoWriter::write(const uint8_t* rgba, size_t bytes) {
  size_t done = 0;
  while (done < bytes) {
    const ssize_t n = ::write(fd_, rgba + done, bytes - done);
    if (n < 0) {
      if (errno == EINTR) continue;
      return false;
    }
    done += static_cast<size_t>(n);
  }
  return true;
}

bool VideoWriter::close(std::string& error) {
  if (fd_ < 0) return true;
  ::close(fd_);
  fd_ = -1;
  int status = 0;
  const pid_t r = ::waitpid(pid_, &status, 0);
  pid_ = -1;
  if (r < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
    error = "ffmpeg failed (exit " + std::to_string(WIFEXITED(status) ? WEXITSTATUS(status) : -1) + ")";
    return false;
  }
  return true;
}

}  // namespace manito::video
