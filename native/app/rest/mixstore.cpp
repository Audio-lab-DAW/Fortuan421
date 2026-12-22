// Fortuan Native (task W1-E): the store of track measurements, see mixstore.h.
#include "rest/mixstore.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <functional>

#include "arrange/arrange.h"
#include "devices/catalog.h"
#include "rest/analysis.h"
#include "rest/rest_util.h"

namespace fn::rest {

namespace {
MixStore* gStore = nullptr;
constexpr double kQuietSec = 1.5;  // this long after the last edit or Stop
}  // namespace

MixStore::MixStore(AppCore& app) : fApp(app) { setHidden(true); }
MixStore::~MixStore() { if (gStore == this) gStore = nullptr; }
MixStore& MixStore::of(AppCore& app) {
  if (!gStore || gStore->window() != &app.ui()) gStore = app.ui().root()->add<MixStore>(app);
  return *gStore;
}

MixStore::Now MixStore::state() const {
  Now n;
  if (song::Song* s = songOf(fApp)) {
    n.seq = s->history().seq();
    n.song = s;
    analysisRange(*s, n.from, n.to);
  }
  return n;
}
bool MixStore::fresh() const { return fLatest && state() == fLatestOf; }

void MixStore::want() {
  if (fresh() || !songOf(fApp)) return;
  fFailed = false;
  fWant = true;
  fSeen = state();
  clock(0.02);
  tell();
}
void MixStore::drop() {
  fWant = false;
  if (fRunning && fApp.arrangement()) fApp.arrangement()->engine().cancelBounce();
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

void MixStore::clock(double in) {
  const double t = now() + in;
  if (fWakeAt > now() && fWakeAt <= t) return;
  fWakeAt = t;
  wakeAt(t);
}

std::string MixStore::status() const {
  ui::ArrangeScreen* A = fApp.arrangement();
  if (!A) return "";
  if (fRunning) {
    const int pct = (int)std::lround(100 * std::clamp(A->engine().bounceProgress(), 0.0, 1.0));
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
  const Now n = state();
  const bool changed = !(n == fSeen);
  if (changed) {
    fSeen = n;
    fQuietAt = t + kQuietSec;
    // an edit while a pass runs: that pass is of the song before it
    if (fRunning) { fWant = true; A->engine().cancelBounce(); }
    const bool keep = std::any_of(fListen.begin(), fListen.end(), [](const Listener& l) { return l.keep; });
    if (keep && n.song && !fresh() && (!fLatest || fLatest->tookSec < kAutoSec)) fWant = true;
  }
  if (A->playing()) fQuietAt = t + kQuietSec;
  if (fWant && !fRunning) {
    if (!n.song) fWant = false;
    else if (fresh()) { fWant = false; tell(); }
    else if (t >= fQuietAt) start();
  }
  if (changed || status() != fTold) tell();
  // a look now and then while somebody waits or watches; none otherwise
  if (fRunning) clock(0.1);
  else if (fWant) clock(0.25);
  else if (!fListen.empty()) clock(1);
}

void MixStore::start() {
  song::Song* S = songOf(fApp);
  fWant = false;
  double a, b;
  std::string what;
  analysisRange(*S, a, b, &what);
  const Now of = state();
  pass(a, b, what, [this, of](Snap s, bool again) {
    fFailed = !s && !again;
    if (s) { fLatest = s; fLatestOf = of; }
    else if (again && !fListen.empty()) { fWant = true; fQuietAt = now() + kQuietSec; }  // somebody played or edited
    clock(0.25);
    tell();
  });
}

void MixStore::pass(double from, double to, const std::string& what, std::function<void(Snap, bool)> done) {
  ui::ArrangeScreen* A = fApp.arrangement();
  song::Song* S = songOf(fApp);
  if (!A || !S) return done(nullptr, false);
  if (fRunning) return done(nullptr, true);
  auto snap = std::make_shared<MixSnap>();
  snap->from = from;
  snap->to = to;
  snap->what = what;
  snap->bpm = std::max(1.0, S->bpm);
  const std::string scene = mixScene(*S);
  size_t key = std::hash<std::string>()(scene);
  for (size_t h : {std::hash<std::string>()(S->autoListJson()), std::hash<double>()(from), std::hash<double>()(to)}) key ^= h + 0x9e3779b97f4a7c15ull + (key << 6) + (key >> 2);
  for (auto& k : fKept) if (k.first == key) return done(k.second, false);
  std::vector<std::string> own;
  for (auto& t : S->tracks) if (!t.bus && !t.group) own.push_back(t.id);
  const std::string out = renderDir() + "/mix.mixm";
  fRunning = true;
  fSeen = state();
  const double t0 = now();
  AppCore* ap = &fApp;
  clock(0.05);
  A->engine().measure(scene, out, from, to, renderDir(), [ap, this, snap, key, own, out, t0, done](bool ok, std::string res) {
    if (gStore != this) return;
    snap->tookSec = now() - t0;
    if (!ok) {
      fRunning = false;
      done(nullptr, res.find("\"cancelled\":true") != std::string::npos || res.find("\"busy\":true") != std::string::npos);
      return;
    }
    background(*ap, [this, snap, key, own, out, done]() -> std::function<void()> {
      const bool got = al::mm::read(out, snap->r);
      std::error_code ec;
      std::filesystem::remove(out, ec);
      if (got) prepare(*snap, own);
      return [this, snap, key, got, done] {
        if (gStore != this) return;
        fRunning = false;
        if (got) {
          fKept.insert(fKept.begin(), {key, snap});
          if (fKept.size() > 3) fKept.pop_back();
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
