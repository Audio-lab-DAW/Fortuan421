// Fortuan Native (task NUI stage 15): sample listening engine (listen.h).
#include "ai/listen.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <cctype>
#include <cstdlib>

#include "../engine/jobs/aj_listen.h"

namespace fs = std::filesystem;

namespace {
std::string U8(const fs::path& p) { auto u = p.u8string(); return std::string(u.begin(), u.end()); }
}  // namespace

namespace fn::ai {

namespace {
const char* kNote[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
const double kMaj[12] = {6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88};
const double kMin[12] = {6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17};

struct Word { const char* n; double SampleInfo::*k; double t; int d; };
const Word kWords[] = {{"bright", &SampleInfo::br, .62, 1}, {"dark", &SampleInfo::br, .3, -1}, {"punchy", &SampleInfo::pu, .6, 1},
                       {"soft", &SampleInfo::pu, .22, -1},  {"noisy", &SampleInfo::nz, .42, 1}, {"tonal", &SampleInfo::tn, .55, 1},
                       {"bassy", &SampleInfo::lo, .42, 1},  {"airy", &SampleInfo::ai, .2, 1}};

std::vector<double> weights() {
  std::vector<double> w;
  for (int i = 0; i < 12; ++i) w.push_back(i < 6 ? 1 : .7);
  for (int i = 0; i < 6; ++i) w.push_back(.6);
  for (int i = 0; i < 8; ++i) w.push_back(.8);
  for (double v : {1.2, .8, 1.0, 1.0, 1.0, .7, .5, .8}) w.push_back(v);
  return w;
}

// tempo: from the file name ("128bpm", "_128_"), else from the hits' spacing (loops only)
double tempoOf(const Audio& a, const std::string& name, double secs) {
  // a 2-3 digit number followed by "bpm", or standing alone between separators
  std::string low = name;
  for (auto& c : low) c = (char)std::tolower((unsigned char)c);
  for (size_t i = 0; i < low.size(); ++i) {
    if (!std::isdigit((unsigned char)low[i]) || (i && std::isdigit((unsigned char)low[i - 1]))) continue;
    size_t j = i;
    while (j < low.size() && std::isdigit((unsigned char)low[j])) ++j;
    if (j - i < 2 || j - i > 3) continue;
    const double b = std::atof(low.substr(i, j - i).c_str());
    size_t k = j;
    while (k < low.size() && low[k] == ' ') ++k;
    const bool tagged = low.compare(k, 3, "bpm") == 0;
    const auto sep = [](char c) { return c == ' ' || c == '_' || c == '-'; };
    const bool alone = i > 0 && sep(low[i - 1]) && j < low.size() && sep(low[j]);
    if ((tagged || alone) && b >= 60 && b <= 200) return b;
  }
  if (secs < 1.5 || secs > 40) return 0;
  // whole bars: try 1, 2, 4, 8, 16 bars of 4 beats; keep a tempo between 80 and 175
  for (int bars : {1, 2, 4, 8, 16}) {
    const double b = bars * 4 * 60 / secs;
    if (b >= 80 && b <= 175) return std::round(b * 10) / 10;
  }
  return 0;
}

std::string peaksOf(const Audio& a) {
  const size_t n = a.frames(), P = 48;
  std::vector<float> v(P, 0.f);
  float mx = 1e-9f;
  for (size_t p = 0; p < P; ++p) {
    const size_t s = p * n / P, e = (p + 1) * n / P;
    for (size_t i = s; i < e; ++i) v[p] = std::max({v[p], std::fabs(a.L()[i]), std::fabs(a.R()[i])});
    mx = std::max(mx, v[p]);
  }
  std::string out;
  for (float x : v) {
    const int q = (int)std::lround(std::sqrt(x / mx) * 35);
    out += (char)(q < 10 ? '0' + q : 'a' + q - 10);
  }
  return out;
}
}  // namespace

std::string keyName(int r, int m) { return r < 0 ? "" : std::string(kNote[r % 12]) + (m == 1 ? "m" : ""); }

SampleInfo analyse(const Audio& in, const std::string& name) {
  SampleInfo a;
  a.v = 2;
  if (in.frames() == 0) { a.kind = "?"; return a; }
  a.d = std::round(in.seconds() * 100) / 100;
  if (in.seconds() > 120) { a.kind = "long"; return a; }
  const float* L = in.L();
  const float* R = in.R();
  const size_t n = in.frames();
  a.bpm = tempoOf(in, name, in.seconds());
  a.kind = in.seconds() < 1.5 || a.bpm == 0 ? (in.seconds() < 1.5 ? "one-shot" : "long") : "loop";
  if (a.kind == "one-shot") a.bpm = 0;
  al::aj::Feat F = al::aj::feat(L, R, n, in.sr);
  if (F.ok) {
    a.br = F.br; a.pu = F.pu; a.nz = F.nz; a.lo = F.lo; a.tn = F.tn; a.ai = F.ai;
    a.fp = F.fp;
    std::vector<std::pair<std::string, double>> w;
    for (auto& k : kWords) {
      const double v = a.*(k.k), x = k.d > 0 ? v - k.t : k.t - v;
      if (x > 0) w.emplace_back(k.n, x);
    }
    std::sort(w.begin(), w.end(), [](auto& p, auto& q) { return p.second > q.second; });
    auto has = [&](const char* s) { for (auto& p : w) if (p.first == s) return true; return false; };
    for (auto& p : w) {
      if ((p.first == "soft" && has("punchy")) || (p.first == "dark" && has("bright"))) continue;
      if (a.words.size() < 3) a.words.push_back(p.first);
    }
  }
  a.ch = al::aj::chroma(L, n, in.sr);
  al::aj::Key K = al::aj::key(L, in.ch.size() > 1 ? R : nullptr, n, in.sr);
  if (K.ok && a.nz <= .45) { a.keyRoot = K.r; a.keyMode = K.m; }
  a.peaks = peaksOf(in);
  return a;
}

SongKey songKeyFromNotes(const std::vector<std::pair<int, double>>& notes, double bpm) {
  SongKey k;
  k.bpm = bpm;
  if (notes.size() < 8) return k;
  double h[12] = {};
  for (auto& [p, l] : notes) h[((p % 12) + 12) % 12] += std::min(4.0, l > 0 ? l : .25);
  double best = -2;
  for (int r = 0; r < 12; ++r)
    for (int m = 0; m < 2; ++m) {
      const double* P = m ? kMin : kMaj;
      double mp = 0, mc = 0;
      for (int i = 0; i < 12; ++i) { mp += P[i]; mc += h[(i + r) % 12]; }
      mp /= 12; mc /= 12;
      double A = 0, B = 0, D = 0;
      for (int i = 0; i < 12; ++i) { const double u = P[i] - mp, v = h[(i + r) % 12] - mc; A += u * v; B += u * u; D += v * v; }
      const double c = A / std::sqrt(B * D > 0 ? B * D : 1);
      if (c > best) { best = c; k.root = r; k.mode = m; }
    }
  if (best < .55) k.root = -1;
  return k;
}

Fit SampleLibrary::fits(const SampleInfo& a, const SongKey& song) {
  Fit f;
  std::vector<std::string> why;
  double ks = -1, ts = -1;
  auto scale = [](int r, int m) {
    std::vector<bool> s(12, false);
    const int root = m == 1 ? (r + 3) % 12 : r;
    for (int i : {0, 2, 4, 5, 7, 9, 11}) s[(root + i) % 12] = true;
    return s;
  };
  if (song.root >= 0) {
    const auto sk = scale(song.root, song.mode);
    const std::string kn = keyName(song.root, song.mode);
    if (a.keyRoot < 0 || a.nz > .45) {
    } else if (a.ch.size() == 12) {
      double in = 0;
      for (int i = 0; i < 12; ++i) if (sk[i]) in += a.ch[i];
      ks = std::clamp((in - .6) / .15, 0.0, 1.0);
      why.push_back(keyName(a.keyRoot, a.keyMode) + (ks >= .6 ? " fits " : ks >= .3 ? " is close to " : " clashes with ") + kn);
    } else {
      const auto ss = scale(a.keyRoot, a.keyMode);
      int c = 0;
      for (int i = 0; i < 12; ++i) c += ss[i] && sk[i];
      ks = c / 7.0 >= .99 ? 1 : c / 7.0 >= .85 ? .6 : 0;
      why.push_back(keyName(a.keyRoot, a.keyMode) + (ks >= .6 ? " fits " : " clashes with ") + kn);
    }
  }
  if (a.bpm > 0 && a.kind != "one-shot") {
    double r = song.bpm / a.bpm;
    while (r > 1.5) r /= 2;
    while (r < .75) r *= 2;
    const double dv = std::fabs(r - 1);
    ts = std::max(0.0, 1 - dv / .12);
    why.push_back(std::to_string((int)std::lround(a.bpm)) + " BPM" + (dv <= .03 ? " matches " : dv <= .08 ? " is near " : " is far from ") +
                  std::to_string((int)std::lround(song.bpm)));
  }
  double s = 0;
  int c = 0;
  if (ks >= 0) { s += ks; ++c; }
  if (ts >= 0) { s += ts; ++c; }
  f.s = c ? std::round(s / c * 100) / 100 : .5;
  f.key = ks < 0 ? -1 : ks >= .6;
  f.tempo = ts < 0 ? -1 : ts >= .66;
  for (size_t i = 0; i < why.size(); ++i) f.why += (i ? ", " : "") + why[i];
  if (f.why.empty()) f.why = song.root >= 0 ? "no key or tempo in this file" : "the song has no key yet";
  return f;
}

void SampleLibrary::add(const std::string& path) {
  for (auto& s : fS) if (s.path == path) return;
  Sample s;
  s.path = path;
  s.name = U8(fs::u8path(path).stem());
  fS.push_back(std::move(s));
}

void SampleLibrary::addFolder(const std::string& dir) {
  std::error_code ec;
  for (fs::recursive_directory_iterator it(fs::u8path(dir), ec), end; it != end; it.increment(ec)) {
    if (ec) break;
    if (!it->is_regular_file(ec)) continue;
    std::string ext = U8(it->path().extension());
    for (auto& ch : ext) ch = (char)std::tolower((unsigned char)ch);
    if (ext == ".wav" || ext == ".wave") add(U8(it->path()));
  }
}

int SampleLibrary::todo() const {
  int n = 0;
  for (auto& s : fS) n += s.a.v < 2;
  return n;
}

int SampleLibrary::runIdle(int max, const std::atomic<bool>& stop) {
  int done = 0;
  for (auto& s : fS) {
    if (done >= max || stop) break;
    if (s.a.v >= 2) continue;
    Audio a;
    std::string err;
    std::error_code ec;
    if (fs::file_size(fs::u8path(s.path), ec) > 24'000'000 || !readWav(s.path, a, err)) {
      s.a = SampleInfo{};
      s.a.v = 2;
      s.a.kind = fs::file_size(fs::u8path(s.path), ec) > 24'000'000 ? "long" : "?";
    } else {
      s.a = analyse(a, s.name);
    }
    ++done;
  }
  return done;
}

SampleLibrary::Stats SampleLibrary::stats() const {
  Stats st;
  const size_t D = weights().size();
  st.m.assign(D, 0);
  st.sd.assign(D, 0);
  std::vector<double> q(D, 0);
  for (auto& s : fS) {
    if (s.a.fp.size() != D) continue;
    ++st.c;
    for (size_t i = 0; i < D; ++i) { st.m[i] += s.a.fp[i]; q[i] += s.a.fp[i] * s.a.fp[i]; }
  }
  for (size_t i = 0; i < D; ++i) {
    if (st.c) { st.m[i] /= st.c; st.sd[i] = std::sqrt(std::max(0.0, q[i] / st.c - st.m[i] * st.m[i])); }
    st.sd[i] = std::max(st.sd[i], .08);
  }
  return st;
}

std::vector<std::pair<const Sample*, double>> SampleLibrary::similar(const SampleInfo& to, int n, const std::string& notPath,
                                                                     bool sameKind) const {
  std::vector<std::pair<const Sample*, double>> out;
  const auto W = weights();
  if (to.fp.size() != W.size()) return out;
  const Stats st = stats();
  auto group = [](const std::string& k) { return k == "one-shot" ? 1 : k == "loop" ? 2 : 3; };
  for (auto& s : fS) {
    if (s.path == notPath || s.a.fp.size() != W.size()) continue;
    if (sameKind && group(s.a.kind) != group(to.kind)) continue;
    double sum = 0, ws = 0;
    for (size_t i = 0; i < W.size(); ++i) { const double d = (to.fp[i] - s.a.fp[i]) / st.sd[i]; sum += W[i] * d * d; ws += W[i]; }
    const double d = std::sqrt(sum / ws);
    out.emplace_back(&s, std::round(std::exp(-d * d / 2) * 1000) / 1000);
  }
  std::sort(out.begin(), out.end(), [](auto& p, auto& q) { return p.second > q.second; });
  if ((int)out.size() > n) out.resize(n);
  return out;
}

frame::Json SampleLibrary::save() const {
  frame::Json arr = frame::Json::array();
  for (auto& s : fS) {
    if (s.a.v < 2) continue;
    frame::Json e = frame::Json::object();
    e.set("path", s.path).set("d", s.a.d).set("bpm", s.a.bpm).set("kind", s.a.kind).set("kr", s.a.keyRoot).set("km", s.a.keyMode);
    e.set("br", s.a.br).set("pu", s.a.pu).set("nz", s.a.nz).set("lo", s.a.lo).set("tn", s.a.tn).set("ai", s.a.ai).set("pk", s.a.peaks);
    frame::Json fp = frame::Json::array(), ch = frame::Json::array(), w = frame::Json::array();
    for (double v : s.a.fp) fp.push(v);
    for (double v : s.a.ch) ch.push(v);
    for (auto& x : s.a.words) w.push(x);
    e.set("fp", fp).set("ch", ch).set("w", w);
    arr.push(e);
  }
  frame::Json j = frame::Json::object();
  j.set("v", 2).set("samples", arr);
  return j;
}

void SampleLibrary::load(const frame::Json& j) {
  auto* arr = j.find("samples");
  if (!arr) return;
  for (auto& e : arr->a) {
    const std::string p = e.get("path");
    if (p.empty()) continue;
    add(p);
    Sample& s = fS.back().path == p ? fS.back() : *std::find_if(fS.begin(), fS.end(), [&](auto& x) { return x.path == p; });
    SampleInfo& a = s.a;
    a.v = 2;
    a.d = e.getNum("d"); a.bpm = e.getNum("bpm"); a.kind = e.get("kind");
    a.keyRoot = (int)e.getNum("kr", -1); a.keyMode = (int)e.getNum("km");
    a.br = e.getNum("br"); a.pu = e.getNum("pu"); a.nz = e.getNum("nz"); a.lo = e.getNum("lo"); a.tn = e.getNum("tn"); a.ai = e.getNum("ai");
    a.peaks = e.get("pk");
    a.fp.clear(); a.ch.clear(); a.words.clear();
    if (auto* x = e.find("fp")) for (auto& v : x->a) a.fp.push_back(v.num());
    if (auto* x = e.find("ch")) for (auto& v : x->a) a.ch.push_back(v.num());
    if (auto* x = e.find("w")) for (auto& v : x->a) a.words.push_back(v.str());
  }
}

}  // namespace fn::ai
