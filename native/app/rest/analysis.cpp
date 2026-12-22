// Fortuan Native (task NGP7 part B): renders and measurements, see analysis.h.
#include "rest/analysis.h"

#include "../../dsp/al_level.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <filesystem>
#include <memory>

#include "../../dsp/al_fft.h"
#include "arrange/arrange.h"
#include "ai/ai.h"
#include "core/app_core.h"
#include "json.h"
#include "rest/rest_util.h"
#include "song/song.h"

namespace fn::rest {

namespace fs = std::filesystem;
using fm::Value;

std::string renderDir() {
  fs::path p = fs::temp_directory_path() / "fortuan-render";
  std::error_code ec;
  fs::create_directories(p, ec);
  return p.string();
}

namespace {
void renderNext(AppCore* ap, std::shared_ptr<std::vector<RenderReq>> q, size_t i, std::shared_ptr<std::vector<std::string>> got,
                std::function<void(std::vector<std::string>)> done) {
  ui::ArrangeScreen* A = ap->arrangement();
  if (i >= q->size() || !A) { done(*got); return; }
  const RenderReq& r = (*q)[i];
  song::Engine::BounceJob j;
  j.scene = r.scene;
  j.out = r.out;
  j.from = r.from;
  j.to = r.to;
  j.tail = r.tail;
  j.rate = r.rate;
  bouncePending(*ap, 1);
  A->engine().bounce(j, renderDir(), [ap, q, i, got, done](bool ok, std::string) {
    bouncePending(*ap, -1);
    got->push_back(ok && fs::exists((*q)[i].out) ? (*q)[i].out : "");
    renderNext(ap, q, i + 1, got, done);
  });
}
Value parse(const std::string& t) { Value v; std::string e; fm::json::read(t, v, e); return v; }
}  // namespace

void renderAll(AppCore& app, std::vector<RenderReq> reqs, std::function<void(std::vector<std::string>)> done) {
  auto q = std::make_shared<std::vector<RenderReq>>(std::move(reqs));
  renderNext(&app, q, 0, std::make_shared<std::vector<std::string>>(), std::move(done));
}

std::string mixScene(song::Song& s) { return s.sceneJson(48000, s.audioDir()); }

std::string trackScene(song::Song& s, const std::string& trackId, int upTo) {
  std::string sc = s.sceneJsonOnly(48000, s.audioDir(), {trackId});
  if (upTo < 0) return sc;
  Value v = parse(sc), N = v.get("nodes");
  std::vector<Value> ns;
  for (size_t i = 0; i < N.size(); ++i) {
    Value n = N.at(i);
    if (std::string(n.get("id").str()) == trackId) {
      Value F = n.get("fx");
      std::vector<Value> keep;
      for (size_t k = 0; k < F.size() && (int)k < upTo; ++k) keep.push_back(F.at(k));
      n = fm::objWith(n, fm::key("fx"), fm::makeArr(std::move(keep)));
    }
    ns.push_back(n);
  }
  return fm::json::toText(fm::objWith(v, fm::key("nodes"), fm::makeArr(std::move(ns))));
}

double songEndBeat(const song::Song& s) {
  double e = 4;
  for (auto& t : s.tracks) for (auto& c : t.clips) e = std::max(e, c.start + c.len);
  return e;
}

void analysisRange(const song::Song& s, double& a, double& b, std::string* what) {
  if (s.loopOn && s.loopB > s.loopA) { a = s.loopA; b = s.loopB; if (what) *what = "the loop"; return; }
  a = 0;
  b = songEndBeat(s);
  if (what) *what = "the whole song";
}

std::vector<std::string> playingTracks(const song::Song& s) {
  std::vector<std::string> v;
  for (auto& t : s.tracks) if (!t.bus && !t.group && !t.clips.empty()) v.push_back(t.id);
  return v;
}

bool loadWav(const std::string& path, ai::Audio& out) {
  if (path.empty()) return false;
  std::string e;
  return ai::readWav(path, out, e) && out.frames() > 0;
}

void background(AppCore& app, std::function<std::function<void()>()> w) {
  if (ai::AiServices* a = app.ai()) {
    a->work([w](ai::Jobs::Cancel) { return w(); });
    return;
  }
  if (auto then = w()) then();
}

// ---------------------------------------------------------------- measurements
namespace {
std::vector<double> blockEnergy(const ai::Audio& a, double blockSec, size_t& bl) {
  bl = std::max<size_t>(1, (size_t)std::lround(a.sr * blockSec));
  const size_t nb = a.frames() / bl;
  std::vector<double> E(nb, 0);
  for (auto& c : a.ch)
    for (size_t j = 0; j < nb; ++j) {
      double s = 0;
      for (size_t i = j * bl, e = i + bl; i < e; ++i) s += (double)c[i] * c[i];
      E[j] += s;
    }
  return E;
}
}  // namespace

double loudestStart(const ai::Audio& a, double win) {
  size_t bl;
  std::vector<double> E = blockEnergy(a, 0.1, bl);
  const size_t k = std::max<size_t>(1, (size_t)std::lround(win / 0.1));
  if (E.size() <= k) return 0;
  double s = 0;
  for (size_t j = 0; j < k; ++j) s += E[j];
  double bv = s;
  size_t bi = 0;
  for (size_t j = k; j < E.size(); ++j) {
    s += E[j] - E[j - k];
    if (s > bv) { bv = s; bi = j - k + 1; }
  }
  return bi * 0.1;
}

std::vector<Moment> loudestMoments(const ai::Audio& a, int n, double minGap) {
  const size_t bl = std::max<size_t>(1, (size_t)(a.sr * 0.05));
  std::vector<Moment> all;
  for (size_t i = 0; i + bl <= a.frames(); i += bl) {
    float pk = 0;
    for (auto& c : a.ch) pk = std::max(pk, al::dsp::peak(c.data() + i, bl));
    all.push_back({i / a.sr, pk > 0 ? 20 * std::log10((double)pk) : -120});
  }
  std::sort(all.begin(), all.end(), [](const Moment& x, const Moment& y) { return x.peakDb > y.peakDb; });
  std::vector<Moment> out;
  for (auto& m : all) {
    bool tooClose = false;
    for (auto& o : out) tooClose = tooClose || std::fabs(o.t - m.t) < minGap;
    if (!tooClose) out.push_back(m);
    if ((int)out.size() >= n) break;
  }
  return out;
}

namespace {
// centroid of one mono block (Hz)
double centroid(al::dsp::RealFft<double>& fft, const std::vector<float>& m, size_t at, size_t n, double sr) {
  const size_t N = fft.size();
  std::vector<double> y(N);
  std::vector<std::complex<double>> x(N / 2 + 1);
  for (size_t i = 0; i < N; ++i) {
    const size_t k = at + i * n / N;
    const double w = 0.5 - 0.5 * std::cos(2 * ai::kPi * i / (N - 1));
    y[i] = k < m.size() ? m[k] * w : 0;
  }
  fft.forward(y.data(), x.data());
  double num = 0, den = 0;
  for (size_t i = 1; i < N / 2; ++i) { double mag = std::abs(x[i]); num += mag * i * sr / N; den += mag; }
  return den > 1e-9 ? num / den : 0;
}
}  // namespace

Energy energyCurve(const ai::Audio& mix, const std::vector<ai::Audio>& stems, double seg) {
  Energy e;
  e.seg = seg;
  const size_t n = std::max<size_t>(1, (size_t)(mix.sr * seg)), nt = mix.frames() / n;
  std::vector<float> m = ai::mono(mix);
  al::dsp::RealFft<double> fft(2048);
  std::vector<std::vector<float>> sms;
  for (auto& s : stems) sms.push_back(ai::mono(s));
  for (size_t j = 0; j < nt; ++j) {
    e.db.push_back(std::max(-90.0, ai::rmsDb(m.data() + j * n, n)));
    e.bright.push_back(centroid(fft, m, j * n, n, mix.sr));
    int c = 0;
    for (size_t k = 0; k < stems.size(); ++k) {
      const size_t sn = std::max<size_t>(1, (size_t)(stems[k].sr * seg));
      if ((j + 1) * sn > sms[k].size()) continue;
      c += ai::rmsDb(sms[k].data() + j * sn, sn) > -50;
    }
    e.count.push_back(c);
  }
  return e;
}

FreqMap freqMap(const std::vector<ai::Audio>& stems, double seg, int bands) {
  FreqMap f;
  f.seg = seg;
  f.nb = bands;
  for (int i = 0; i <= bands; ++i) f.edges.push_back(30 * std::pow(16000.0 / 30, (double)i / bands));
  size_t frames = 0;
  double sr = 48000;
  for (auto& s : stems) { frames = std::max(frames, s.frames()); sr = s.sr; }
  const size_t n = std::max<size_t>(1, (size_t)(sr * seg));
  f.nt = (int)(frames / n);
  f.own.assign((size_t)f.nt * bands, -1);
  f.lvl.assign((size_t)f.nt * bands, -120);
  std::vector<double> tot((size_t)f.nt * bands, 0);
  const size_t N = 4096;
  al::dsp::RealFft<double> fft(N);
  std::vector<double> y(N);
  std::vector<std::complex<double>> x(N / 2 + 1);
  for (size_t si = 0; si < stems.size(); ++si) {
    std::vector<float> m = ai::mono(stems[si]);
    for (int t = 0; t < f.nt; ++t) {
      const size_t at = (size_t)t * n + (n > N ? (n - N) / 2 : 0);
      for (size_t i = 0; i < N; ++i) y[i] = at + i < m.size() ? m[at + i] * (0.5 - 0.5 * std::cos(2 * ai::kPi * i / (N - 1))) : 0;
      fft.forward(y.data(), x.data());
      std::vector<double> e(bands, 0);
      for (size_t k = 1; k < N / 2; ++k) {
        const double hz = k * sr / N;
        if (hz < f.edges[0] || hz >= f.edges.back()) continue;
        const int b = std::clamp((int)(std::log(hz / 30) / std::log(16000.0 / 30) * bands), 0, bands - 1);
        e[b] += al::dsp::power(x[k]) / ((double)N * N);
      }
      // owner per cell: the stem with the most energy in that band
      for (int b = 0; b < bands; ++b) {
        const size_t c = (size_t)t * bands + b;
        tot[c] += e[b];
        const float db = e[b] > 1e-14 ? (float)(10 * std::log10(e[b])) : -140.f;
        if (db > -90 && (f.own[c] < 0 || db > f.lvl[c])) { f.own[c] = (int)si; f.lvl[c] = db; }
      }
    }
  }
  for (size_t c = 0; c < tot.size(); ++c) if (tot[c] > 1e-14 && f.own[c] >= 0) f.lvl[c] = (float)(10 * std::log10(tot[c]));
  return f;
}

double fundamentalHz(const ai::Audio& a, double lo, double hi) {
  if (!a.frames()) return 0;
  const double start = loudestStart(a, 0.4);
  std::vector<float> m = ai::mono(a);
  const size_t N = 16384, at = (size_t)(start * a.sr);
  std::vector<double> y(N);
  std::vector<std::complex<double>> x(N / 2 + 1);
  for (size_t i = 0; i < N; ++i) y[i] = at + i < m.size() ? m[at + i] * (0.5 - 0.5 * std::cos(2 * ai::kPi * i / (N - 1))) : 0;
  al::dsp::RealFft<double>(N).forward(y.data(), x.data());
  size_t bk = 0;
  double bv = 0;
  for (size_t k = (size_t)(lo * N / a.sr); k <= (size_t)(hi * N / a.sr) && k + 1 < N / 2; ++k)
    if (std::abs(x[k]) > bv) { bv = std::abs(x[k]); bk = k; }
  if (!bk) return 0;
  const double y0 = std::abs(x[bk - 1]), y1 = std::abs(x[bk]), y2 = std::abs(x[bk + 1]);
  const double d = (y0 - 2 * y1 + y2) != 0 ? 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2) : 0;
  return (bk + d) * a.sr / N;
}

std::string noteName(double hz, double* cents) {
  static const char* N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  if (hz <= 0) { if (cents) *cents = 0; return "-"; }
  const double m = 69 + 12 * std::log2(hz / 440);
  const int r = (int)std::lround(m);
  if (cents) *cents = (m - r) * 100;
  return std::string(N[((r % 12) + 12) % 12]) + std::to_string(r / 12 - 1);
}

std::vector<PhraseCheck> phraseChecks(const song::Song& s, int len, int off) {
  std::vector<PhraseCheck> out;
  const int bars = (int)std::ceil(songEndBeat(s) / 4 - 1e-9);
  char b[200];
  const int body = bars - off;
  std::snprintf(b, sizeof b, "%d bars after bar %d: %s", body, off + 1, body % len == 0 ? "whole phrases" : "the last phrase is short");
  out.push_back({body % len == 0, "The song is whole phrases long", b});
  int bad = 0;
  std::string first;
  for (auto& sec : s.sections) {
    const double bar = sec.start / 4 - off;
    if (std::fabs(bar - std::round(bar / len) * len) > 1e-6) { ++bad; if (first.empty()) first = sec.name; }
  }
  std::snprintf(b, sizeof b, bad ? "%d section(s) start between phrase lines (first: %s)" : "every section starts on a phrase line", bad, first.c_str());
  out.push_back({bad == 0, "Sections start on phrase lines", b});
  auto isBeat = [](const song::Track& t) {
    std::string n = t.name;
    for (auto& c : n) c = (char)std::tolower((unsigned char)c);
    for (const char* k : {"kick", "drum", "hat", "perc", "beat", "clap", "snare", "loop"}) if (n.find(k) != std::string::npos) return true;
    return false;
  };
  auto playing = [&](double a, double z, int& beat, int& other) {
    beat = other = 0;
    for (auto& t : s.tracks) {
      if (t.bus || t.mute) continue;
      bool on = false;
      for (auto& c : t.clips) on = on || (!c.mute && c.start < z && c.start + c.len > a);
      if (on) (isBeat(t) ? beat : other)++;
    }
  };
  int bt, ot;
  playing(off * 4.0, (off + len) * 4.0, bt, ot);
  std::snprintf(b, sizeof b, "first %d bars: %d beat track(s), %d other track(s)", len, bt, ot);
  out.push_back({bt > 0 && ot <= 1, "The intro is mixable (a beat, little else)", b});
  const double end = bars * 4.0;
  playing(end - len * 4.0, end, bt, ot);
  std::snprintf(b, sizeof b, "last %d bars: %d beat track(s), %d other track(s)", len, bt, ot);
  out.push_back({bt > 0 && ot <= 1, "The outro is mixable (a beat, little else)", b});
  return out;
}

}  // namespace fn::rest
