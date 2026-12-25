// SPDX-License-Identifier: AGPL-3.0-or-later
#include "manito/tex/mathtex.hh"

#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

namespace manito::tex {

namespace {

uint64_t fnv1a(std::string_view s) {
  uint64_t h = 1469598103934665603ull;
  for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; }
  return h;
}

bool mkdirs(const std::string& dir) {
  std::string cur;
  for (size_t i = 0; i <= dir.size(); ++i) {
    if (i == dir.size() || dir[i] == '/') {
      if (!cur.empty() && cur != "/") ::mkdir(cur.c_str(), 0755);
    }
    if (i < dir.size()) cur += dir[i];
  }
  struct stat st;
  return ::stat(dir.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

bool read_file(const std::string& path, std::string& out) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  std::stringstream ss;
  ss << f.rdbuf();
  out = ss.str();
  return true;
}

// Runs argv in `cwd`, silencing output. Returns the exit status or -1.
int run(const std::vector<std::string>& argv, const std::string& cwd) {
  const pid_t pid = ::fork();
  if (pid < 0) return -1;
  if (pid == 0) {
    if (::chdir(cwd.c_str()) != 0) _exit(126);
    FILE* nul = std::freopen("/dev/null", "w", stdout);
    (void)nul;
    nul = std::freopen("/dev/null", "w", stderr);
    std::vector<char*> a;
    for (const std::string& s : argv) a.push_back(const_cast<char*>(s.c_str()));
    a.push_back(nullptr);
    ::execvp(a[0], a.data());
    _exit(127);
  }
  int status = 0;
  if (::waitpid(pid, &status, 0) < 0) return -1;
  return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

std::string default_cache() {
  if (const char* c = std::getenv("MANITO_CACHE")) return std::string(c) + "/tex";
  if (const char* h = std::getenv("HOME")) return std::string(h) + "/.cache/manito/tex";
  return "/tmp/manito-cache/tex";
}

}  // namespace

bool math_glyphs(std::string_view body, double font_size, std::vector<path::Path>& out,
                 std::string& error, const std::string& cache_dir) {
  const std::string doc =
      "\\documentclass[preview]{standalone}\n"
      "\\usepackage{amsmath,amssymb}\n"
      "\\begin{document}\n\\begin{align*}\n" + std::string(body) +
      "\n\\end{align*}\n\\end{document}\n";
  const std::string root = cache_dir.empty() ? default_cache() : cache_dir;
  char key[32];
  std::snprintf(key, sizeof key, "%016llx", static_cast<unsigned long long>(fnv1a(doc)));
  const std::string dir = root + "/" + key;
  const std::string svg_path = dir + "/out.svg";

  std::string svg;
  if (!read_file(svg_path, svg)) {
    if (!mkdirs(dir)) { error = "cannot create cache directory " + dir; return false; }
    {
      std::ofstream f(dir + "/t.tex");
      f << doc;
    }
    if (run({"latex", "-interaction=nonstopmode", "-halt-on-error", "t.tex"}, dir) != 0) {
      error = "latex failed for: " + std::string(body) + " (see " + dir + "/t.log)";
      return false;
    }
    if (run({"dvisvgm", "--no-fonts", "--exact-bbox", "-o", "out.svg", "t.dvi"}, dir) != 0 ||
        !read_file(svg_path, svg)) {
      error = "dvisvgm failed for: " + std::string(body);
      return false;
    }
  }

  std::vector<path::Path> raw;
  if (!svg_to_paths(svg, raw)) { error = "no glyphs in dvisvgm output"; return false; }
  // SVG units (pt, y down) -> world units (y up).
  const double k = font_size / 960.0;
  out.clear();
  for (const path::Path& p : raw)
    out.push_back(path::transform(p, path::Affine{k, 0, 0, -k, 0, 0}));
  return true;
}

}  // namespace manito::tex
