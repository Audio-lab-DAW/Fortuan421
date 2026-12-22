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
  if (song::Song* S = A->song()) { song::Song::AutoArgs a; if (!r.track.empty()) a.only = {r.track}; j.autoList = S->autoListJson(a); }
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
}  // namespace

void renderAll(AppCore& app, std::vector<RenderReq> reqs, std::function<void(std::vector<std::string>)> done) {
  auto q = std::make_shared<std::vector<RenderReq>>(std::move(reqs));
  renderNext(&app, q, 0, std::make_shared<std::vector<std::string>>(), std::move(done));
}

std::string mixScene(song::Song& s) { return s.sceneJson(48000, s.audioDir()); }

std::string trackScene(song::Song& s, const std::string& trackId, int upTo) {
  std::string sc = s.sceneJsonOnly(48000, s.audioDir(), {trackId});
  if (upTo < 0) return sc;
  Value v;
  std::string err;
  if (!fm::json::read(sc, v, err)) return sc;
  const Value N = v.get("nodes");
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
