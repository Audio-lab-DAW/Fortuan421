// Fortuan Native (task W1-E): the store of track measurements, see mixstore.h.
#include "rest/mixstore.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <functional>
#include <utility>

#include "arrange/arrange.h"
#include "devices/catalog.h"
#include "rest/analysis.h"
#include "rest/rest_util.h"

namespace fn::rest {

namespace {
MixStore* gStore[MixStore::kScopes] = {};
std::vector<std::pair<size_t, MixStore::Snap>> gKept;  // by what they depend on (the scene, the automation, the range)
bool live(const MixStore* s) { for (auto* g : gStore) if (g == s) return true; return false; }
constexpr double kQuietSec = 1.5;  // this long after the last edit or Stop
}  // namespace

MixStore::MixStore(AppCore& app, Scope s) : fScope(s), fApp(app) { setHidden(true); }
MixStore::~MixStore() { if (gStore[fScope] == this) gStore[fScope] = nullptr; }
MixStore& MixStore::of(AppCore& app, Scope s) {
  if (!gStore[s] || gStore[s]->window() != &app.ui()) {
    gStore[s] = app.ui().root()->add<MixStore>(app, s);
    if (ui::ArrangeScreen* A = app.arrangement()) A->onSound = [] { for (auto* g : gStore) if (g) g->look(); };
  }
  return *gStore[s];
}

void MixStore::range(double& a, double& b, std::string* what) const {
  const song::Song& S = *songOf(fApp);
  if (fScope == Whole) { a = 0; b = songEndBeat(S); if (what) *what = "the whole song"; return; }
  if (fScope == Arc) {
    const double end = songEndBeat(S);
    a = std::min(fPiece * kPiece, std::max(0.0, end - 1));
    b = std::max(a + 1, std::min(end, a + kPiece));
    if (what) *what = "the whole song";
    return;
  }
  if (fScope == Song) return analysisRange(S, a, b, what);
  if (S.loopOn && S.loopB > S.loopA) {
    a = S.loopA;
    b = std::min(S.loopB, a + 64);
    if (what) *what = S.loopB > b ? "the first 16 bars of the loop" : "the loop";
    return;
  }
  ui::ArrangeScreen* A = fApp.arrangement();
  // the playhead moves while the song plays: the bars stay the ones from before
  if (A->playing() && fSeen.song == &S && fSeen.to > fSeen.from) { a = fSeen.from; b = fSeen.to; }
  else { const int bar = std::max(0, S.sigs.pos(std::max(0.0, A->beatNow())).bar - 4); a = S.sigs.barStart(bar); b = S.sigs.barStart(bar + 8); }
  if (what) *what = "8 bars around the playhead";
}

MixStore::Now MixStore::state() const {
  Now n;
  if (song::Song* s = songOf(fApp)) {
    n.seq = s->history().seq();
    n.song = s;
    range(n.from, n.to);
  }
  return n;
}
bool MixStore::fresh() const { return fLatest && (fScope != Arc || fArcDone) && state() == fLatestOf; }

void MixStore::want() {
  if (fresh() || !songOf(fApp)) return;
  if (const Now n = state(); fScope == Arc && (n.seq != fLatestOf.seq || n.song != fLatestOf.song)) { fPiece = 0; fArcDone = false; }
  fFailed = false;
  fWant = true;
  fSeen = state();
  clock(0.02);
  tell();
}
void MixStore::again() {
  gKept.erase(std::remove_if(gKept.begin(), gKept.end(), [&](auto& k) { return k.second == fLatest; }), gKept.end());
  fLatestOf = {};
  fPiece = 0;
  fArcDone = false;
  want();
}
void MixStore::drop() {
  fWant = false;
  if (fRunning && !fByHand && fApp.arrangement()) fApp.arrangement()->engine().cancelBounce();
}

void MixStore::listen(const void* who, std::function<void()> f, bool keep) {
  forget(who);
  fListen.push_back({who, std::move(f), keep});
  clock(0.5);
}
void MixStore::forget(const void* who) {
  fListen.erase(std::remove_if(fListen.begin(), fListen.end(), [&](const Listener& l) { return l.who == who; }), fListen.end());
  if (fListen.empty()) drop();
}

void MixStore::look() { if (!fListen.empty() || fRunning || fWant) clock(0.02); }

void MixStore::clock(double in) {
  const double t = now() + in;
  if (fWakeAt > now() && fWakeAt <= t) return;
  fWakeAt = t;
  wakeAt(t);
}

std::string MixStore::status() const {
  ui::ArrangeScreen* A = fApp.arrangement();
  if (!A) return "";
  const double pieces = fScope == Arc && songOf(fApp) ? std::max(1.0, std::ceil(songEndBeat(*songOf(fApp)) / kPiece)) : 1;
  if (fRunning || (fWant && fPiece > 0 && !A->playing())) {
    const int pct = (int)std::lround(100 * (fPiece + (fRunning ? std::clamp(A->engine().bounceProgress(), 0.0, 1.0) : 0)) / pieces);
    return "Measuring" + (pct > 0 && pct < 100 ? " " + std::to_string(pct) + " %" : std::string()) + "…";
  }
  if (fWant) return A->playing() ? "Measures when you stop" : "Measuring…";
  if (fFailed) return "The engine could not measure this song";
  if (fLatest && !fresh()) return "Changed since it was measured";
  return "";
}

void MixStore::tell() {
  fTold = status();
  const auto l = fListen;  // a listener may close its window
  for (auto& x : l) x.f();
}

void MixStore::wake(double t) {
  fWakeAt = 0;
  ui::ArrangeScreen* A = fApp.arrangement();
  if (!A) return;
  if (fRunning) A->engine().poll();  // the arrangement asks the engine for its answers only while it plays
  Now n = state();
  const bool changed = !(n == fSeen);
  if (changed) {
    if (fScope == Arc) { fPiece = 0; fArcDone = false; n = state(); }
    fSeen = n;
    fQuietAt = t + kQuietSec;
    // an edit while a pass runs: that pass is of the song before it
    if (fRunning && !fByHand) { fWant = true; A->engine().cancelBounce(); }
    const bool keep = std::any_of(fListen.begin(), fListen.end(), [](const Listener& l) { return l.keep; });
    if (keep && n.song && !fresh() && (!fLatest || fScope == Arc || fLatest->tookSec < kAutoSec)) fWant = true;
  }
  if (A->playing()) fQuietAt = t + kQuietSec;
  if (fWant && !fRunning) {
    if (!n.song) fWant = false;
    else if (fresh()) { fWant = false; tell(); }
    else if (t >= fQuietAt) start();
  }
  if (changed || status() != fTold) tell();
  // a pending wake keeps the window's frame clock going, so the store has one only while it waits or measures; else it
  // sleeps until an edit calls look()
  if (fRunning) clock(0.1);
  else if (fWant) clock(0.25);
}

void MixStore::start() {
  song::Song* S = songOf(fApp);
  fWant = false;
  double a, b;
  std::string what;
  range(a, b, &what);
  const Now of = state();
  pass(a, b, what, [this, of](Snap s, bool again) {
    fFailed = !s && !again;
    if (s) {
      fLatest = s;
      fLatestOf = of;
      if (fScope == Arc && state() == of) {
        fArcDone = !songOf(fApp) || s->to >= songEndBeat(*songOf(fApp)) - 1e-6;
        if (!fArcDone && !fListen.empty()) {  // the next piece at once
          ++fPiece;
          fSeen = state();
          fWant = true;
          tell();
          return clock(0.02);
        }
      }
    }
    else if (again && !fListen.empty()) { fWant = true; fQuietAt = now() + kQuietSec; }  // somebody played or edited
    clock(0.25);
    tell();
  });
}

void MixStore::ended() {
  fRunning = fByHand = false;
  if (auto f = std::exchange(fNext, nullptr)) f();
}

void MixStore::pass(double from, double to, const std::string& what, std::function<void(Snap, bool)> done, const std::string& only, bool byHand) {
  byHand = byHand || !only.empty();
  ui::ArrangeScreen* A = fApp.arrangement();
  song::Song* S = songOf(fApp);
  if (!A || !S) return done(nullptr, false);
  if (fRunning && byHand && !fByHand && !fNext) {
    fNext = [=, this] { pass(from, to, what, done, only, byHand); };
    fWant = !fListen.empty();
    A->engine().cancelBounce();
    return;
  }
  if (fRunning) return done(nullptr, true);
  auto snap = std::make_shared<MixSnap>();
  snap->from = from;
  snap->to = to;
  snap->what = what;
  snap->bpm = std::max(1.0, S->bpm);
  snap->tempo = S->tempo;
  snap->sigs = S->sigs;
  const std::string scene = only.empty() ? mixScene(*S) : S->sceneJsonOnly(48000, S->audioDir(), {only});
  song::Song::AutoArgs au;
  if (!only.empty()) au.only = {only};
  const std::string autoList = S->autoListJson(au);
  size_t key = std::hash<std::string>()(scene);
  for (size_t h : {std::hash<std::string>()(autoList), std::hash<double>()(from), std::hash<double>()(to)}) key ^= h + 0x9e3779b97f4a7c15ull + (key << 6) + (key >> 2);
  for (auto& k : gKept) if (k.first == key) return done(k.second, false);
  std::vector<std::string> own;
  for (auto& t : S->tracks) if (!t.bus && !t.group) own.push_back(t.id);
  const std::string out = renderDir() + "/mix" + std::to_string((int)fScope) + ".mixm";
  fRunning = true;
  fByHand = byHand;
  fSeen = state();
  const double t0 = now();
  AppCore* ap = &fApp;
  clock(0.05);
  song::Engine::BounceJob job;
  job.scene = scene;
  job.autoList = autoList;
  job.out = out;
  job.from = from;
  job.to = to;
  A->engine().measure(job, renderDir(), [ap, this, snap, key, own, out, t0, done](bool ok, std::string res) {
    if (!live(this)) return;
    snap->tookSec = now() - t0;
    if (!ok) {
      ended();
      done(nullptr, res.find("\"cancelled\":true") != std::string::npos || res.find("\"busy\":true") != std::string::npos);
      return;
    }
    background(*ap, [this, snap, key, own, out, done]() -> std::function<void()> {
      const bool got = al::mm::read(out, snap->r);
      std::error_code ec;
      std::filesystem::remove(out, ec);
      if (got) prepare(*snap, own);
      return [this, snap, key, got, done] {
        if (!live(this)) return;
        ended();
        if (got && fScope != Arc) {
          gKept.insert(gKept.begin(), {key, snap});
          if (gKept.size() > 5) gKept.pop_back();
        }
        done(got ? snap : nullptr, false);
      };
    });
  });
}

std::vector<TrackInfo> trackInfos(AppCore& app) {
  std::vector<TrackInfo> out;
  song::Song* S = songOf(app);
  if (!S) return out;
  const auto& cat = dev::Catalog::get();
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    const song::Track& t = S->tracks[i];
    TrackInfo x;
    x.id = t.id;
    x.name = t.name;
    x.bus = t.bus || t.group;
    x.vol = t.vol;
    const fm::Value v = S->trackValue((int)i);
    if (v.get("trim").isNum()) x.trim = v.get("trim").num();
    if (v.get("width").isNum()) x.width = v.get("width").num();
    for (auto& l : t.lanes) if (l.param && !l.off && l.key.size() > 4 && l.key.compare(l.key.size() - 4, 4, ":vol") == 0) x.volLane = true;
    for (auto& f : t.fx) { const auto* d = cat.fx(f.type); x.devices.push_back({f.id, d ? d->name : f.type}); }
    out.push_back(std::move(x));
  }
  return out;
}

}  // namespace fn::rest
