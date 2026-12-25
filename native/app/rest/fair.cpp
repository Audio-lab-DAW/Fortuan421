// Fortuan Native (task W1-E): fair compare, as in the old app. Alt + click on an effect's on/off switches it off and lifts or
// lowers its track by the level the effect was adding, so you judge its sound and not its loudness. The level is measured on
// this track over the loop (or 8 bars around the playhead), after the effect against before it; while the song plays it is
// heard in the song itself, which plays on. The match is in Song::fair:
// only what you hear, not in the file, exports or undo, and gone when the effect is on again.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "devices/catalog.h"
#include "devices/dock.h"
#include "devices/song_link.h"
#include "rest/mixstore.h"
#include "rest/mixwin.h"
#include "rest/rest_util.h"

namespace fn::rest {
namespace {
bool gBusy = false;
// While the song plays the effect is heard in it, not measured apart: two seconds, or up to eight until it has sounded.
class FairEar : public ui::View {
 public:
  FairEar(AppCore& app, std::string track, int fx, std::function<void(bool, bool, double)> done) : fApp(app), fTrack(std::move(track)), fFx(fx), fDone(std::move(done)) { setHidden(true); }
  void begin() { ask(true); }
  void wake(double) override {
    fSec += 2;
    fApp.arrangement()->engine().watchDevice(fTrack, fFx, false, [this](bool ok, double in, double out) {
      const bool sounds = in > 1e-6 && out > 1e-6;
      if (ok && !sounds && fSec < 8 && fApp.arrangement()->playing()) return ask(true);
      auto done = std::move(fDone);
      const double db = ok && sounds ? 10 * std::log10(out / in) : 0;
      setHidden(true);
      done(ok, sounds, db);
    });
  }

 private:
  void ask(bool on) { fApp.arrangement()->engine().watchDevice(fTrack, fFx, on, nullptr); wakeAt(now() + 2); }
  AppCore& fApp;
  std::string fTrack;
  int fFx;
  double fSec = 0;
  std::function<void(bool, bool, double)> fDone;
};

const song::Fx* slotOf(const song::Song& S, const std::string& track, const std::string& fx, int& t, int& i) {
  t = S.trackIndex(track);
  if (t >= 0) for (i = 0; i < (int)S.tracks[t].fx.size(); ++i) if (S.tracks[t].fx[i].id == fx) return &S.tracks[t].fx[i];
  return nullptr;
}
std::string nameOf(const std::string& type) { const auto* d = dev::Catalog::get().fx(type); return d ? d->name : type; }

void setOn(AppCore& app, int t, int i, bool on, double db, bool compare = false) {
  song::Song* S = songOf(app);
  const std::string track = S->tracks[t].id, fx = S->tracks[t].fx[i].id;
  S->fair.erase(track);
  // songs saved before had the compare as a mark on the effect
  const std::string step = (on ? "Switch on " : "Switch off ") + nameOf(S->tracks[t].fx[i].type);
  S->editTrack(t, step.c_str(), [&](fm::Value& tv) {
    std::vector<fm::Value> xs;
    const fm::Value F = tv.get("fx");
    for (size_t k = 0; k < F.size(); ++k)
      xs.push_back(F.at(k).get("id").str() == fx ? fm::objWithout(fm::objWith(F.at(k), fm::key("on"), fm::Value::boolean(on)), fm::key("xf")) : F.at(k));
    tv = fm::objWith(tv, fm::key("fx"), fm::makeArr(std::move(xs)));
    return true;
  });
  if (compare) S->fair[track] = {fx, std::pow(10, db / 20)};
  app.arrangement()->edited(true);
}

// what the effect adds, in dB; false = nothing to compare
bool addedDb(AppCore& app, const MixStore::Snap& m, int t, const std::string& fx, double& db) {
  const int k = m ? m->find(songOf(app)->tracks[t].id) : -1;
  if (k < 0) return false;
  const auto st = stepsOf(app, m->r.tracks[k], songOf(app)->tracks[t]);
  const Step* before = nullptr;
  for (auto& s : st) {
    if (s.kind == Step::Device && s.id == fx) {
      if (!before || s.rms <= -139 || before->rms <= -139) return false;
      db = s.rms - before->rms;
      return true;
    }
    if (s.kind == Step::Source || s.kind == Step::Device) before = &s;
  }
  return false;
}
}  // namespace

// How much louder the effect makes its track: heard in the song while it plays, else measured over the loop. done: ok = it could be
// measured, sounds = there was something to measure. False: another one is being measured
bool addedLevel(AppCore& app, int track, const std::string& fx, std::function<void(bool ok, bool sounds, double db)> done) {
  song::Song* S = songOf(app);
  if (!S || gBusy || track < 0 || track >= (int)S->tracks.size()) return false;
  int t, i;
  const std::string id = S->tracks[track].id;
  const auto* f = slotOf(*S, id, fx, t, i);
  if (!f || !f->on) return false;
  AppCore* ap = &app;
  auto finish = [done = std::move(done)](bool ok, bool sounds, double db) { gBusy = false; done(ok, sounds, db); };
  const auto* d = dev::Catalog::get().fx(f->type);
  gBusy = true;
  auto listen = [ap, S, id, fx, finish] {
    int t, i;
    if (songOf(*ap) != S || !slotOf(*S, id, fx, t, i)) return finish(false, false, 0);
    auto* e = ap->ui().root()->add<FairEar>(*ap, id, dev::sceneFxIndex(S->trackValue(t).get("fx"), i), finish);
    e->begin();
  };
  auto measured = [ap, S, id, fx, finish, listen](MixStore::Snap m, bool again) {
    if (!m && again && ap->arrangement()->playing()) return listen();  // somebody pressed Play meanwhile
    int t, i;
    double db = 0;
    const bool sounds = m && songOf(*ap) == S && slotOf(*S, id, fx, t, i) && addedDb(*ap, m, t, fx, db);
    finish(!!m, sounds, db);
  };
  MixStore& st = MixStore::of(app, MixStore::Bars);
  if (st.fresh() || (d && d->midi)) { measured(st.latest() ? st.latest() : std::make_shared<const MixSnap>(), false); return true; }
  if (app.arrangement()->playing()) { listen(); return true; }
  double a, b;
  st.bars(a, b);
  st.pass(a, b, "", measured, id);
  return true;
}

void fairCompare(AppCore& app, int track, const std::string& fx) {
  song::Song* S = songOf(app);
  if (!S || gBusy || track < 0 || track >= (int)S->tracks.size()) return;
  int t, i;
  const std::string id = S->tracks[track].id;
  const auto* f = slotOf(*S, id, fx, t, i);
  if (!f) return;
  if (!f->on) return setOn(app, t, i, true, 0);
  AppCore* ap = &app;
  if (!MixStore::of(app, MixStore::Bars).fresh()) ap->ui().notify("Measuring " + nameOf(f->type) + "\xE2\x80\xA6", 0);
  addedLevel(app, track, fx, [ap, S, id, fx](bool ok, bool, double db) {
    if (songOf(*ap) != S) return;
    int t, i;
    const auto* f = slotOf(*S, id, fx, t, i);
    if (!f || !f->on) return;
    const std::string nm = nameOf(f->type), tn = S->tracks[t].name;
    db = std::fabs(db) < 0.1 ? 0 : std::clamp(db, -18.0, 18.0);
    setOn(*ap, t, i, false, db, true);
    char n[24];
    std::snprintf(n, sizeof n, "%.1f dB", std::fabs(db));
    if (db != 0) ap->ui().notify(nm + " is off and " + tn + " is " + (db > 0 ? "lifted" : "lowered") + " by " + n + ", the level " + nm + " was adding. Switch " + nm + " on again to hear it as it is.", 0);
    else if (!ok) ap->ui().notify(nm + " is off. Its level could not be measured, so the track is not changed.", 2);
    else ap->ui().notify(nm + " is off. There was no level to match here, so the track is not changed.", 0);
  });
}

void installFair(AppCore& app, Reg& C) {
  AppCore* ap = &app;
  app.arrangement()->onPlace = [ap] { mixPlaced(*ap); refsPlaced(*ap); };
  app.arrangement()->onAdded = [ap](int t, const std::string& fx, std::function<void(bool, double)> done) {
    if (!addedLevel(*ap, t, fx, [done](bool ok, bool sounds, double db) { done(ok && sounds, db); })) done(false, 0);
  };
  app.arrangement()->onFair = [ap](int t, const std::string& fx) { fairCompare(*ap, t, fx); };
  C("fx.fair", "Fair compare: the selected track's last effect off and on", "Edit", "compare bypass a b fair", [ap] {
    song::Song* S = songOf(*ap);
    if (!S) return needSong(*ap);
    const int t = ap->arrangement()->selTrack;
    if (t < 0 || t >= (int)S->tracks.size() || S->tracks[t].fx.empty()) { ap->ui().notify("The selected track has no effect to compare", 2); return; }
    fairCompare(*ap, t, S->tracks[t].fx.back().id);
  });
  C("fx.difference", "Difference: hear only what the selected track's last effect changes, or the song again", "Edit", "delta difference listen effect only wet dry change adds takes away", [ap] {
    song::Song* S = songOf(*ap);
    if (!S) return needSong(*ap);
    dev::DevicesDock* D = ap->devicesDock();
    if (D->differs()) { D->endDifference(); ap->ui().notify("You hear the song again", 0); return; }
    const int t = ap->arrangement()->selTrack;
    std::string fx;
    if (t >= 0 && t < (int)S->tracks.size())
      for (const auto& f : S->tracks[t].fx) if (const auto* d = dev::Catalog::get().fx(f.type); !(d && d->midi)) fx = f.id;
    if (fx.empty()) { ap->ui().notify("The selected track has no effect to listen to", 2); return; }
    if (D->hidden()) { ap->ui().notify("Open the arrangement first: the button that ends it is on the effect", 0); return; }
    D->setFolded(false);
    D->showClip(false);
    D->setTrack(t);
    D->listenDifference(fx);
  });
  C("fx.fairOff", "End fair compare: switch the compared device back on", "Edit", "compare bypass end", [ap] {
    song::Song* S = songOf(*ap);
    if (!S) return needSong(*ap);
    const int t = ap->arrangement()->selTrack;
    if (t < 0 || t >= (int)S->tracks.size()) { ap->ui().notify("No fair compare is running on this track.", 0); return; }
    std::string fx;
    const auto q = S->fair.find(S->tracks[t].id);
    if (q != S->fair.end()) fx = q->second.fx;
    const fm::Value F = S->trackValue(t).get("fx");
    for (size_t i = 0; fx.empty() && i < F.size(); ++i) if (F.at(i).get("xf").isBool()) fx = std::string(F.at(i).get("id").str());
    int t2, i2;
    if (fx.empty() || !slotOf(*S, S->tracks[t].id, fx, t2, i2)) { ap->ui().notify("No fair compare is running on this track.", 0); return; }
    setOn(*ap, t2, i2, true, 0);
    ap->ui().notify("The compared device is on again", 0);
  });
}

}  // namespace fn::rest
