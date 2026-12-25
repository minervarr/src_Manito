// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/parte/parte.hh"

#include <zlib.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <map>
#include <set>

#include "manito/parte/sha256.hh"

#ifndef MANITO_VERSION
#define MANITO_VERSION "unknown"
#endif
#ifndef MANITO_FRAMEWORK_VERSION
#define MANITO_FRAMEWORK_VERSION "unknown"
#endif
#ifndef MANITO_SCENES_HASH
#define MANITO_SCENES_HASH "unknown"
#endif

namespace manito::parte {
namespace {

constexpr char kMagic[8] = {'M', 'A', 'N', 'I', 'T', 'O', 'P', 'T'};
constexpr char kRecMagic[4] = {'F', 'R', 'A', 'M'};
constexpr size_t kRecHeader = 4 + 8 + 1 + 4 + 4 + 32;  // 53 bytes
constexpr int kZlibLevel = 6;  // fixed: same input, same zlib, same bytes

void put32(std::vector<uint8_t>& v, uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back((x >> (8 * i)) & 255); }
void put64(std::vector<uint8_t>& v, uint64_t x) { for (int i = 0; i < 8; ++i) v.push_back((x >> (8 * i)) & 255); }
uint32_t get32(const uint8_t* p) { uint32_t x = 0; for (int i = 3; i >= 0; --i) x = (x << 8) | p[i]; return x; }
uint64_t get64(const uint8_t* p) { uint64_t x = 0; for (int i = 7; i >= 0; --i) x = (x << 8) | p[i]; return x; }

std::string hex_of(const std::array<uint8_t, 32>& d) {
  static const char* h = "0123456789abcdef";
  std::string s;
  for (uint8_t b : d) { s += h[b >> 4]; s += h[b & 15]; }
  return s;
}
std::string hash_raw(const uint8_t* p, size_t n) {
  Sha256 s;
  s.update(p, n);
  return s.hex();
}
void raw_digest(const std::string& hex, uint8_t out[32]) {
  auto nib = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
  for (int i = 0; i < 32; ++i) out[i] = static_cast<uint8_t>(nib(hex[2 * i]) << 4 | nib(hex[2 * i + 1]));
}

std::string clean(std::string s) {
  for (char& c : s) if (c == '\n' || c == '\r') c = ' ';
  return s;
}

// Reads a whole prefix of a part file record by record.
struct Reader {
  std::FILE* f = nullptr;
  Manifest m;
  uint64_t pos = 0, size = 0;
  int64_t next_index = 0;
  std::string error;
  bool bad_magic = false;
  ~Reader() { if (f) std::fclose(f); }

  bool open(const std::string& path) {
    f = std::fopen(path.c_str(), "rb");
    if (!f) { error = "cannot open " + path; return false; }
    std::fseek(f, 0, SEEK_END);
    size = static_cast<uint64_t>(std::ftell(f));
    std::fseek(f, 0, SEEK_SET);
    uint8_t h[16];
    if (std::fread(h, 1, 16, f) != 16) { error = "file too short for a header"; return false; }
    if (std::memcmp(h, kMagic, 8) != 0) { bad_magic = true; error = "not a part file (bad magic)"; return false; }
    if (get32(h + 8) != kFormatVersion) { bad_magic = true; error = "unsupported part format version"; return false; }
    const uint32_t len = get32(h + 12);
    if (len > (1u << 20) || 16 + uint64_t(len) + 32 > size) { error = "torn manifest"; return false; }
    std::string text(len, '\0');
    uint8_t want[32];
    if (std::fread(&text[0], 1, len, f) != len || std::fread(want, 1, 32, f) != 32) { error = "torn manifest"; return false; }
    uint8_t got[32];
    raw_digest(hash_raw(reinterpret_cast<const uint8_t*>(text.data()), text.size()), got);
    if (std::memcmp(got, want, 32) != 0) { error = "manifest hash mismatch"; return false; }
    if (!Manifest::parse(text, m)) { error = "manifest does not parse"; return false; }
    pos = 16 + len + 32;
    next_index = m.first_frame;
    return true;
  }

  // 1 = frame read, 0 = clean end of file, -1 = bad or torn record (error set).
  int next(std::vector<uint8_t>& rgba, std::string& hex) {
    if (pos == size) return 0;
    uint8_t h[kRecHeader];
    if (size - pos < kRecHeader || std::fread(h, 1, kRecHeader, f) != kRecHeader) { error = "torn record header"; return -1; }
    if (std::memcmp(h, kRecMagic, 4) != 0) { error = "bad record magic"; return -1; }
    const uint64_t idx = get64(h + 4);
    const uint8_t method = h[12];
    const uint32_t raw_len = get32(h + 13), stored = get32(h + 17);
    if (static_cast<int64_t>(idx) != next_index) { error = "frame index out of order"; return -1; }
    if (next_index >= m.end_frame) { error = "more frames than the manifest range"; return -1; }
    if (raw_len != uint64_t(m.width) * m.height * 4 || method > 1 || (method == 0 && stored != raw_len)) { error = "bad record sizes"; return -1; }
    if (size - pos - kRecHeader < stored) { error = "torn frame payload"; return -1; }
    std::vector<uint8_t> payload(stored);
    if (std::fread(payload.data(), 1, stored, f) != stored) { error = "torn frame payload"; return -1; }
    if (method == 0) {
      rgba = std::move(payload);
    } else {
      rgba.resize(raw_len);
      uLongf n = raw_len;
      if (uncompress(rgba.data(), &n, payload.data(), stored) != Z_OK || n != raw_len) { error = "frame does not decompress"; return -1; }
    }
    uint8_t want[32];
    std::memcpy(want, h + 21, 32);
    hex = hash_raw(rgba.data(), rgba.size());
    uint8_t got[32];
    raw_digest(hex, got);
    if (std::memcmp(got, want, 32) != 0) { error = "frame hash mismatch"; return -1; }
    pos += kRecHeader + stored;
    ++next_index;
    return 1;
  }
};

}  // namespace

// ---- manifest ----------------------------------------------------------------
std::string Manifest::serialize() const {
  std::string s;
  auto kv = [&](const char* k, const std::string& v) { s += k; s += '='; s += clean(v); s += '\n'; };
  kv("scene", scene_name);
  kv("scene_hash", scene_hash);
  kv("width", std::to_string(width));
  kv("height", std::to_string(height));
  kv("fps", std::to_string(fps));
  kv("quality", quality);
  kv("pixels", "rgba8;fill_grid=4;path=ordered");
  kv("total_frames", std::to_string(total_frames));
  kv("part", std::to_string(part_k));
  kv("parts", std::to_string(part_n));
  kv("first_frame", std::to_string(first_frame));
  kv("end_frame", std::to_string(end_frame));
  kv("manito_version", manito_version);
  kv("framework_version", framework_version);
  kv("fingerprint", fingerprint);
  return s;
}

bool Manifest::parse(const std::string& text, Manifest& o) {
  std::map<std::string, std::string> kv;
  size_t i = 0;
  while (i < text.size()) {
    size_t e = text.find('\n', i);
    if (e == std::string::npos) return false;
    const std::string line = text.substr(i, e - i);
    const size_t eq = line.find('=');
    if (eq == std::string::npos) return false;
    kv[line.substr(0, eq)] = line.substr(eq + 1);
    i = e + 1;
  }
  for (const char* k : {"scene", "scene_hash", "width", "height", "fps", "quality", "total_frames", "part", "parts",
                        "first_frame", "end_frame", "manito_version", "framework_version", "fingerprint"})
    if (!kv.count(k)) return false;
  try {
    o.scene_name = kv["scene"]; o.scene_hash = kv["scene_hash"];
    o.width = std::stoi(kv["width"]); o.height = std::stoi(kv["height"]); o.fps = std::stoi(kv["fps"]);
    o.quality = kv["quality"];
    o.total_frames = std::stoll(kv["total_frames"]);
    o.part_k = std::stoi(kv["part"]); o.part_n = std::stoi(kv["parts"]);
    o.first_frame = std::stoll(kv["first_frame"]); o.end_frame = std::stoll(kv["end_frame"]);
    o.manito_version = kv["manito_version"]; o.framework_version = kv["framework_version"];
    o.fingerprint = kv["fingerprint"];
  } catch (...) { return false; }
  return o.width > 0 && o.height > 0 && o.fps > 0 && o.scene_hash.size() == 64 && o.end_frame >= o.first_frame &&
         o.first_frame >= 0 && o.part_k >= 1 && o.part_k <= o.part_n;
}

std::string Manifest::settings_diff(const Manifest& o) const {
  if (scene_hash != o.scene_hash) return "different scene hash (" + scene_name + " vs " + o.scene_name + ")";
  if (width != o.width || height != o.height) return "different resolution";
  if (fps != o.fps) return "different fps";
  if (quality != o.quality) return "different quality";
  if (total_frames != o.total_frames) return "different total frame count";
  if (part_n != o.part_n) return "different number of parts";
  return "";
}

void split_range(int64_t total, int k, int n, int64_t& first, int64_t& end) {
  first = total * (k - 1) / n;
  end = total * k / n;
}

std::string scene_hash(const std::string& name, int64_t duration_ticks) {
  return sha256_hex("manito-scene-v1\n" + name + "\n" MANITO_SCENES_HASH "\n" + std::to_string(duration_ticks));
}
std::string manito_version() { return MANITO_VERSION; }
std::string framework_version() { return MANITO_FRAMEWORK_VERSION; }

// ---- scan / read ---------------------------------------------------------------
ScanResult scan(const std::string& path) {
  ScanResult r;
  std::error_code ec;
  r.file_bytes = std::filesystem::exists(path, ec) ? std::filesystem::file_size(path, ec) : 0;
  Reader rd;
  if (!rd.open(path)) { r.error = rd.error; if (rd.bad_magic) r.valid_bytes = UINT64_MAX; return r; }
  r.header_ok = true;
  r.manifest = rd.m;
  r.valid_bytes = rd.pos;
  std::vector<uint8_t> rgba;
  std::string hex;
  for (;;) {
    const int s = rd.next(rgba, hex);
    if (s <= 0) { if (s < 0) r.error = rd.error; break; }
    r.hashes.push_back(hex);
    r.valid_bytes = rd.pos;
  }
  return r;
}

bool read_frames(const std::string& path,
                 const std::function<bool(int64_t, const std::vector<uint8_t>&)>& frame, std::string& err) {
  Reader rd;
  if (!rd.open(path)) { err = path + ": " + rd.error; return false; }
  std::vector<uint8_t> rgba;
  std::string hex;
  int s;
  while ((s = rd.next(rgba, hex)) > 0)
    if (!frame(rd.next_index - 1, rgba)) { err = "consumer stopped"; return false; }
  if (s < 0) { err = path + ": " + rd.error; return false; }
  return true;
}

// ---- writer ---------------------------------------------------------------------
PartWriter::~PartWriter() { close(); }
void PartWriter::close() { if (f_) { std::fclose(f_); f_ = nullptr; } }

bool PartWriter::open(const std::string& path, const Manifest& m, int64_t& resumed, std::string& err) {
  close();
  m_ = m;
  done_ = 0;
  resumed = 0;
  std::error_code ec;
  bool fresh = true;
  if (std::filesystem::exists(path, ec)) {
    const ScanResult s = scan(path);
    if (s.header_ok) {
      if (s.manifest.serialize() != m.serialize()) {
        err = path + " exists with a different manifest (other scene, settings, part, version or GPU); delete it or choose another -o";
        return false;
      }
      std::filesystem::resize_file(path, s.valid_bytes, ec);  // drop a torn tail
      if (ec) { err = "cannot truncate " + path; return false; }
      done_ = resumed = static_cast<int64_t>(s.hashes.size());
      fresh = false;
    } else if (s.valid_bytes == UINT64_MAX) {
      err = path + ": " + s.error + "; refusing to overwrite";
      return false;
    }  // else: the header itself was torn, nothing is lost by starting over
  }
  f_ = std::fopen(path.c_str(), fresh ? "wb" : "ab");
  if (!f_) { err = "cannot open " + path + " for writing"; return false; }
  if (fresh) {
    const std::string text = m.serialize();
    std::vector<uint8_t> h(kMagic, kMagic + 8);
    put32(h, kFormatVersion);
    put32(h, static_cast<uint32_t>(text.size()));
    h.insert(h.end(), text.begin(), text.end());
    uint8_t d[32];
    raw_digest(hash_raw(reinterpret_cast<const uint8_t*>(text.data()), text.size()), d);
    h.insert(h.end(), d, d + 32);
    if (std::fwrite(h.data(), 1, h.size(), f_) != h.size() || std::fflush(f_) != 0) { err = "write failed"; return false; }
  }
  return true;
}

bool PartWriter::append(const uint8_t* rgba, size_t bytes, std::string& err) {
  if (!f_ || bytes != size_t(m_.width) * m_.height * 4) { err = "bad frame size"; return false; }
  if (m_.first_frame + done_ >= m_.end_frame) { err = "part already complete"; return false; }
  uLongf cap = compressBound(static_cast<uLong>(bytes));
  std::vector<uint8_t> z(cap);
  uint8_t method = 1;
  if (compress2(z.data(), &cap, rgba, static_cast<uLong>(bytes), kZlibLevel) != Z_OK || cap >= bytes) method = 0;
  const uint8_t* payload = method ? z.data() : rgba;
  const uint32_t stored = method ? static_cast<uint32_t>(cap) : static_cast<uint32_t>(bytes);
  std::vector<uint8_t> h(kRecMagic, kRecMagic + 4);
  put64(h, static_cast<uint64_t>(m_.first_frame + done_));
  h.push_back(method);
  put32(h, static_cast<uint32_t>(bytes));
  put32(h, stored);
  uint8_t d[32];
  raw_digest(hash_raw(rgba, bytes), d);
  h.insert(h.end(), d, d + 32);
  // One buffer, one write: a kill tears at most this record.
  h.insert(h.end(), payload, payload + stored);
  if (std::fwrite(h.data(), 1, h.size(), f_) != h.size() || std::fflush(f_) != 0) { err = "write failed"; return false; }
  ++done_;
  return true;
}

// ---- merging --------------------------------------------------------------------
bool verify_parts(const std::vector<std::string>& paths, const JoinOptions& opt, JoinInfo& info, std::string& err) {
  if (paths.empty()) { err = "no parts given"; return false; }
  struct P { std::string path; Manifest m; };
  std::vector<P> parts;
  for (const std::string& p : paths) {
    const ScanResult s = scan(p);
    if (!s.header_ok) { err = p + ": " + s.error; return false; }
    if (!s.error.empty() || s.valid_bytes != s.file_bytes) { err = p + ": corrupt or torn (" + (s.error.empty() ? "trailing bytes" : s.error) + ")"; return false; }
    if (static_cast<int64_t>(s.hashes.size()) != s.manifest.frame_count()) {
      err = p + ": incomplete part (" + std::to_string(s.hashes.size()) + " of " + std::to_string(s.manifest.frame_count()) + " frames); resume it first";
      return false;
    }
    parts.push_back({p, s.manifest});
  }
  const Manifest& a = parts[0].m;
  std::set<std::string> fps;
  for (const P& p : parts) {
    const std::string d = a.settings_diff(p.m);
    if (!d.empty()) { err = p.path + ": " + d; return false; }
    if (!opt.allow_mixed && p.m.fingerprint != a.fingerprint) {
      err = p.path + ": rendered on a different GPU/driver (" + p.m.fingerprint + " vs " + a.fingerprint +
            "); frames differ across GPUs, pass --allow-mixed to accept";
      return false;
    }
    if (!opt.allow_mixed && (p.m.manito_version != a.manito_version || p.m.framework_version != a.framework_version)) {
      err = p.path + ": rendered with different Manito/framework versions; pass --allow-mixed to accept";
      return false;
    }
    fps.insert(p.m.fingerprint);
  }
  std::sort(parts.begin(), parts.end(), [](const P& x, const P& y) { return x.m.part_k < y.m.part_k; });
  if (static_cast<int>(parts.size()) != a.part_n) {
    err = "got " + std::to_string(parts.size()) + " parts, the export has " + std::to_string(a.part_n);
    for (int k = 1; k <= a.part_n; ++k) {
      bool have = false;
      for (const P& p : parts) have |= p.m.part_k == k;
      if (!have) { err += "; missing part " + std::to_string(k) + "/" + std::to_string(a.part_n); break; }
    }
    return false;
  }
  int64_t expect = 0;
  for (int i = 0; i < a.part_n; ++i) {
    const Manifest& m = parts[i].m;
    if (m.part_k != i + 1) { err = parts[i].path + ": duplicate part " + std::to_string(m.part_k); return false; }
    int64_t f, e;
    split_range(a.total_frames, m.part_k, m.part_n, f, e);
    if (m.first_frame != f || m.end_frame != e || m.first_frame != expect) {
      err = parts[i].path + ": frame range does not fit the even split (gap or overlap)";
      return false;
    }
    expect = m.end_frame;
  }
  if (expect != a.total_frames) { err = "parts do not cover all frames"; return false; }
  info.first = a;
  info.paths_sorted.clear();
  for (const P& p : parts) info.paths_sorted.push_back(p.path);
  info.fingerprints.assign(fps.begin(), fps.end());
  return true;
}

bool join_parts(const std::vector<std::string>& paths, const JoinOptions& opt, JoinInfo& info,
                const std::function<bool(const Manifest&, int64_t, const std::vector<uint8_t>&)>& frame,
                std::string& err) {
  if (!verify_parts(paths, opt, info, err)) return false;
  for (const std::string& p : info.paths_sorted) {
    Manifest m;
    Reader rd;
    if (!rd.open(p)) { err = p + ": " + rd.error; return false; }
    m = rd.m;
    if (!read_frames(p, [&](int64_t i, const std::vector<uint8_t>& px) { return frame(m, i, px); }, err)) return false;
  }
  return true;
}

}  // namespace manito::parte
