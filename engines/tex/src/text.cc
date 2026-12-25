// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/tex/text.hh"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <unordered_map>

#include "manito/path/path.hh"
#include "outline_cache.hh"  // vfe::OutlineCache (font_core)

#ifdef MANITO_HAVE_HARFBUZZ
#include <hb.h>
#endif

namespace manito::tex {

// ---- font selection ------------------------------------------------------
// fontconfig spacing values: 0 proportional, 90 dual, 100 mono, 110 charcell.
// Dual-width faces (the CJK serifs, e.g. IPAMincho) look monospaced for Latin
// text, so everything from 90 up is rejected.
bool font_candidate_ok(const FontCandidate& c) {
  if (c.path.empty()) return false;
  if (c.spacing >= 90) return false;
  // Non-Latin primary scripts: a face that lists a CJK language is a CJK face
  // that merely also covers ASCII.
  size_t i = 0;
  bool en = c.lang.empty();
  while (i <= c.lang.size()) {
    size_t j = c.lang.find('|', i);
    if (j == std::string::npos) j = c.lang.size();
    const std::string l = c.lang.substr(i, j - i);
    if (l == "en") en = true;
    if (l == "ja" || l == "ko" || l.rfind("zh", 0) == 0) return false;
    i = j + 1;
  }
  return en;
}

std::string select_font(const std::vector<FontCandidate>& candidates) {
  for (const FontCandidate& c : candidates)
    if (font_candidate_ok(c)) return c.path;
  return {};
}

namespace {
bool file_exists(const std::string& p) { return !p.empty() && std::ifstream(p).good(); }

// `fc-match -s` of a pattern, in fontconfig's preference order. Empty when
// fc-match is missing.
std::vector<FontCandidate> fontconfig_candidates(const char* pattern, bool sorted) {
  std::vector<FontCandidate> out;
  const std::string cmd = std::string("fc-match ") + (sorted ? "-s " : "") +
                          "-f '%{file}\t%{family[0]}\t%{spacing}\t%{lang}\n' '" + pattern +
                          "' 2>/dev/null";
  FILE* p = ::popen(cmd.c_str(), "r");
  if (!p) return out;
  char buf[8192];
  while (std::fgets(buf, sizeof buf, p) && out.size() < 40) {
    std::string line = buf;
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
    FontCandidate c;
    size_t a = line.find('\t');
    if (a == std::string::npos) continue;
    size_t b = line.find('\t', a + 1);
    if (b == std::string::npos) continue;
    size_t d = line.find('\t', b + 1);
    if (d == std::string::npos) continue;
    c.path = line.substr(0, a);
    c.family = line.substr(a + 1, b - a - 1);
    const std::string sp = line.substr(b + 1, d - b - 1);
    c.spacing = sp.empty() ? 0 : std::atoi(sp.c_str());
    c.lang = line.substr(d + 1);
    if (file_exists(c.path)) out.push_back(std::move(c));
  }
  ::pclose(p);
  return out;
}

std::string choose_default_font() {
  // 1. The system serif (what Manim's Text uses), skipping monospaced/CJK hits.
  if (std::string s = select_font(fontconfig_candidates("serif", true)); !s.empty()) return s;
  // 2. The Latin Modern Roman shipped with the font engine submodule.
#ifdef MANITO_BUNDLED_FONT
  if (file_exists(MANITO_BUNDLED_FONT)) return MANITO_BUNDLED_FONT;
#endif
  // 3. Known proportional faces by name; fc-match falls back silently, so the
  // family must really be the one asked for.
  for (const char* fam : {"Latin Modern Roman", "DejaVu Serif", "Liberation Serif"}) {
    for (const FontCandidate& c : fontconfig_candidates(fam, false))
      if (c.family.find(fam) != std::string::npos && font_candidate_ok(c)) return c.path;
  }
  static const char* const kCandidates[] = {
      "/usr/share/fonts/liberation/LiberationSerif-Regular.ttf",
      "/usr/share/fonts/TTF/DejaVuSerif.ttf",
      "/usr/share/fonts/liberation/LiberationSans-Regular.ttf",
      "/usr/share/fonts/TTF/DejaVuSans.ttf",
      "/usr/share/fonts/dejavu/DejaVuSans.ttf",
      "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
      "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
      "/usr/share/fonts/OTF/FiraSans-Book.otf",
  };
  for (const char* c : kCandidates)
    if (file_exists(c)) return c;
  return {};
}
}  // namespace

std::string default_font_path() {
  if (const char* e = std::getenv("MANITO_FONT"); e && *e) return e;
  static const std::string chosen = choose_default_font();
  return chosen;
}

// ---- per-face cache ---------------------------------------------------------
namespace {

// One entry per font file, kept for the life of the process: the bytes, the
// vfe face (outlines, advances, kerning) and, with HarfBuzz, the shaping font.
struct Face {
  std::vector<uint8_t> bytes;
  vfe::FaceId id = vfe::kNoFace;
  double upem = 1000.0;
#ifdef MANITO_HAVE_HARFBUZZ
  hb_font_t* hb = nullptr;
  ~Face() { if (hb) hb_font_destroy(hb); }
#endif
};

vfe::OutlineCache& outlines() {
  static vfe::OutlineCache c;
  return c;
}

// nullptr when the file cannot be loaded. Entries never move or die.
const Face* face_for(const std::string& font_path) {
  static std::mutex mu;
  static std::unordered_map<std::string, std::unique_ptr<Face>> faces;
  if (font_path.empty()) return nullptr;
  std::lock_guard<std::mutex> lock(mu);
  auto it = faces.find(font_path);
  if (it != faces.end()) return it->second.get();
  std::unique_ptr<Face> f;
  std::ifstream in(font_path, std::ios::binary);
  if (in) {
    auto face = std::make_unique<Face>();
    face->bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    if (!face->bytes.empty()) {
      face->id = outlines().addFace(face->bytes.data(), face->bytes.size());
      if (face->id != vfe::kNoFace) {
        if (uint32_t u = outlines().unitsPerEm(face->id)) face->upem = u;
#ifdef MANITO_HAVE_HARFBUZZ
        hb_blob_t* blob = hb_blob_create(reinterpret_cast<const char*>(face->bytes.data()),
                                         static_cast<unsigned>(face->bytes.size()),
                                         HB_MEMORY_MODE_READONLY, nullptr, nullptr);
        hb_face_t* hbface = hb_face_create(blob, 0);
        hb_blob_destroy(blob);
        face->hb = hb_font_create(hbface);
        hb_face_destroy(hbface);
        const int upem = static_cast<int>(face->upem);
        hb_font_set_scale(face->hb, upem, upem);
#endif
        f = std::move(face);
      }
    }
  }
  const Face* raw = f.get();
  faces.emplace(font_path, std::move(f));  // failures are cached too (nullptr)
  return raw;
}

// Next code point of a UTF-8 string; returns 0 at the end or on bad input.
[[maybe_unused]] uint32_t next_cp(std::string_view s, size_t& i) {
  if (i >= s.size()) return 0;
  const unsigned char c = static_cast<unsigned char>(s[i++]);
  if (c < 0x80) return c;
  int extra = (c >= 0xF0) ? 3 : (c >= 0xE0) ? 2 : 1;
  uint32_t cp = c & (0x3F >> extra);
  while (extra-- > 0 && i < s.size()) cp = (cp << 6) | (static_cast<unsigned char>(s[i++]) & 0x3F);
  return cp;
}

path::Path glyph_path(const vfe::GlyphContours& g, double em_world, double ox, double oy) {
  path::PathBuilder pb;
  auto pt = [&](vfe::OutlinePoint p) {
    return path::Vec2{ox + p.x * em_world, oy + p.y * em_world};
  };
  for (const vfe::OutlineContour& c : g.contours) {
    pb.close();  // end the previous contour
    pb.move_to(pt(c.start));
    for (const vfe::OutlineSeg& s : c.segs) {
      switch (s.kind) {
        case vfe::OutlineSegKind::Line: pb.line_to(pt(s.p[0])); break;
        case vfe::OutlineSegKind::Quad: pb.quad_to(pt(s.p[0]), pt(s.p[1])); break;
        case vfe::OutlineSegKind::Cubic: pb.cubic_to(pt(s.p[0]), pt(s.p[1]), pt(s.p[2])); break;
      }
    }
  }
  pb.close();
  return pb.finish();
}

}  // namespace

bool text_glyphs(std::string_view utf8, const std::string& font_path, double font_size,
                 std::vector<path::Path>& out) {
  out.clear();
  const Face* face = face_for(font_path);
  if (!face) return false;
  vfe::OutlineCache& oc = outlines();
  // Work in em units (no hinting) and scale to world units ourselves.
  const double em_world = font_size / 100.0;

  // One entry per glyph to draw: glyph id plus where its pen sits (em).
  struct Placed { uint32_t gid; double x, y; };
  std::vector<Placed> placed;
#ifdef MANITO_HAVE_HARFBUZZ
  // Shaping (GPOS kerning, ligatures, mark positioning, right-to-left runs).
  hb_buffer_t* buf = hb_buffer_create();
  hb_buffer_add_utf8(buf, utf8.data(), static_cast<int>(utf8.size()), 0,
                     static_cast<int>(utf8.size()));
  hb_buffer_guess_segment_properties(buf);
  hb_shape(face->hb, buf, nullptr, 0);
  unsigned n = 0;
  const hb_glyph_info_t* info = hb_buffer_get_glyph_infos(buf, &n);
  const hb_glyph_position_t* pos = hb_buffer_get_glyph_positions(buf, &n);
  double pen = 0;
  for (unsigned k = 0; k < n; ++k) {
    placed.push_back({info[k].codepoint, (pen + pos[k].x_offset) / face->upem,
                      pos[k].y_offset / face->upem});
    pen += pos[k].x_advance;
  }
  hb_buffer_destroy(buf);
#else
  // No HarfBuzz: font_core advances plus its GPOS pair kerning.
  double pen = 0;
  uint32_t prev_cp = 0;
  size_t i = 0;
  while (uint32_t cp = next_cp(utf8, i)) {
    const uint32_t gid = oc.glyphIndex(face->id, cp);
    if (prev_cp) pen += oc.kernEm(face->id, prev_cp, cp);
    placed.push_back({gid, pen, 0.0});
    pen += oc.advance(face->id, gid);
    prev_cp = cp;
  }
#endif
  for (const Placed& pl : placed) {
    const vfe::GlyphContours* g = oc.get(face->id, pl.gid);
    if (!g || g->empty()) continue;
    path::Path p = glyph_path(*g, em_world, pl.x * em_world, pl.y * em_world);
    if (!p.empty()) out.push_back(std::move(p));
  }
  return true;
}

}  // namespace manito::tex
