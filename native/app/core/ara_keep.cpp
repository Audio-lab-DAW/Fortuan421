// Fortuan Native: ARA plug-ins (Melodyne...) in the app (task ARA; plugins/ara_host.h, docs/ara-plan.md).
//   - what is edited in an ARA plug-in goes into the song: two seconds after the plug-in said its content changed (when the
//     song stands), before every save, and when another song takes the engine;
//   - the clips selected on a track with an ARA plug-in are shown in the plug-in's editor;
//   - "Edit in / with <plug-in>" on an audio clip opens the clip in the plug-in (and puts the plug-in first on the track);
//   - the plug-in's own Play, Stop and Locate drive the song.
// Nothing runs while no ARA plug-in works in the song: the clock below only wakes then (four times a second, no frame).
#include "cmds/more_commands.h"
#include "core/app_core.h"
#include "devices/catalog.h"
#include "devices/song_link.h"
#include "edits.h"
#include "plugins/ara_host.h"
#include "plugins/plugins.h"
#include "scene.h"
#include "song/song.h"
#include "yoga/Yoga.h"

namespace fn {
namespace {
std::string araTxt(const fm::Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
}  // namespace

class AppCore::AraClock : public ui::View {
 public:
  explicit AraClock(AppCore& a) : fA(a) {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    width(0).height(0);
  }
  bool hitSelf(SkPoint) const override { return false; }
  void changed() { fDue = true; fAt = -1; wakeAt(now()); }  // counted from the next frame: after a rest now() is old
  void watch() { wakeAt(now()); }
  void wake(double t) override {
    plug::AraHost* a = fA.fAra.get();
    if (!a) return;
    double next = -1;
    if (fDue) {
      if (fAt < 0) fAt = t + 2;
      if (t >= fAt - 1e-6) {
        if (fA.fArr->playing()) fAt = t + 5;  // a plug-in may hold its own sound up while it writes its edits
        else { fDue = false; a->read(); }
      }
      if (fDue) next = fAt;
    }
    if (a->live() || !fA.fAraWant.key.empty()) {
      fA.araTick(t);
      next = next < 0 ? t + 0.25 : std::min(next, t + 0.25);
    }
    if (next >= 0) wakeAt(next);
  }

 private:
  AppCore& fA;
  double fAt = -1;
  bool fDue = false;
};

// the ARA plug-in that plays this track's clips: the first effect that reaches the engine and offers ARA (as Song's scene marks it)
bool AppCore::araOn(int track, std::string* key, std::string* name) const {
  song::Song* S = fArr->song();
  if (!S || !fPlug || !fPlug->araClips() || track < 0 || track >= (int)S->tracks.size()) return false;
  const fm::Value t = S->value().get("tracks").at((size_t)track);
  if (t.get("inst").isObj()) return false;
  const fm::Value F = t.get("fx");
  const bool byp = fm::scene::truthy(t.get("fxByp"));
  for (size_t i = 0; i < F.size(); ++i) {
    if (!fm::scene::fxInScene(F.at(i), byp)) continue;
    const fm::Value p = dev::songPlug(F.at(i));
    if (!p.isObj()) continue;
    const plug::Found* f = fPlug->find(araTxt(p.get("path")), araTxt(p.get("uid")));
    if (!f || !f->ara) continue;
    if (key) *key = araTxt(p.get("key"));
    if (name) *name = f->name;
    return true;
  }
  return false;
}

std::string AppCore::araOnClip(const std::string& clip) const {
  song::Song* S = fArr->song();
  std::string name;
  if (S)
    for (size_t i = 0; i < S->tracks.size(); ++i)
      for (auto& c : S->tracks[i].clips) if (c.id == clip) { araOn((int)i, nullptr, &name); return name; }
  return name;
}

// the clip opens in the ARA plug-in of its track; with: no such plug-in there yet, this one goes first on the track
void AppCore::araEdit(const std::string& clip, const plug::Found* with) {
  song::Song* S = fArr->song();
  if (!S || !fAra) return;
  int ti = -1;
  for (size_t i = 0; i < S->tracks.size() && ti < 0; ++i)
    for (auto& c : S->tracks[i].clips) if (c.id == clip && !c.midi) { ti = (int)i; break; }
  if (ti < 0) return;
  std::string key, name;
  if (!araOn(ti, &key, &name)) {
    if (!with) return;
    const dev::DeviceDef* d = dev::Catalog::get().fx(dev::plugType(with->path, with->uid));
    if (!d) { fUi.notify(with->name + " is not in the plug-in list any more: scan again", 2); return; }
    const fm::Value fx = dev::newFx(*d, "fx" + fm::edits::newId());
    const bool ok = S->editTrack(ti, "Add effect", [&](fm::Value& t) {
      std::vector<fm::Value> xs{fx};
      const fm::Value F = t.get("fx");
      for (size_t i = 0; i < F.size(); ++i) xs.push_back(F.at(i));
      t = fm::objWith(t, fm::key("fx"), fm::makeArr(std::move(xs)));
      return true;
    });
    if (!ok) return;
    fArr->edited(true);
    if (!araOn(ti, &key, &name)) { fUi.notify(with->name + " was added, but not as an ARA plug-in", 2); return; }
  }
  fAraWant = {key, clip, name, -1, false};
  if (fAraClock) fAraClock->watch();
}

// four times a second while an ARA plug-in works in the song: the selection, and a clip that waits for its plug-in
void AppCore::araTick(double now) {
  song::Song* S = fArr->song();
  if (!S || !fAra) return;
  for (size_t i = 0; i < S->tracks.size(); ++i) {  // the selected clips of each ARA track, said once when they change
    std::string key;
    if (!araOn((int)i, &key) || key.empty()) continue;
    std::vector<std::string> ids;
    std::string all;
    for (auto& c : S->tracks[i].clips) if (!c.midi && fArr->sel.count(c.id)) { ids.push_back(c.id); all += c.id + "\n"; }
    if (ids.empty()) continue;
    std::string& was = fAraSel[key];
    if (was == all) continue;
    was = all;
    fAra->select(key, ids);
  }
  if (fAraWant.key.empty() || fAraWant.asking) return;
  if (fAraWant.until < 0) fAraWant.until = now + 20;
  if (now > fAraWant.until) {
    fUi.notify(fAraWant.name + " did not load: its window could not open", 2);
    fAraWant = {};
    return;
  }
  fAraWant.asking = true;
  fPlug->loaded([this](std::vector<plug::Loaded> L, std::string) {
    fAraWant.asking = false;
    for (auto& l : L) {
      if (l.key != fAraWant.key) continue;
      const AraWant w = fAraWant;
      fAraWant = {};
      fAraSel[w.key] = w.clip + "\n";
      fAra->select(w.key, {w.clip});
      plug::openPluginEditor(fUi, *fPlug, l);
      return;
    }
  });
}

void AppCore::wireAra() {
  fAra = std::make_unique<plug::AraHost>(*fPlug);
  fAraClock = fUi.root()->add<AraClock>(*this);
  fAra->alive = [this](const song::Song* s) {
    if (fArr->song() == s) return true;
    for (auto& t : fTabs) if (t.song.get() == s) return true;
    return false;
  };
  fAra->onChanged = [this] { fAraClock->changed(); };
  fAra->onProgress = [this](const std::string&, double) { fAraClock->watch(); };
  fAra->onStored = [this](song::Song&) { showTabs(); };
  fAra->onTransport = [this](const std::string& what, double a, double) {
    song::Song* S = fArr->song();
    if (!S) return;
    if (what == "play") { if (!fArr->playing()) fArr->togglePlay(); }
    else if (what == "stop") { if (fArr->playing()) fArr->pressStop(); }
    else if (what == "locate") fArr->locate(std::max(0.0, S->tempo.on() ? S->tempo.beatOf(a) : a * fArr->engine().bpm() / 60));
  };
  fArr->onBeforeLoad = [this](bool other) {
    if (other) { fAraSel.clear(); fAra->open(fArr->song()); }
  };
  // after wirePlugs: a file of the open song is about to be made, the plug-ins' edits go in first
  auto prev = song::Song::beforeWrite;
  song::Song::beforeWrite = [this, prev](const song::Song& s) {
    if (prev) prev(s);
    if (&s != fArr->song() || !fAra || fAraSettling) return;
    fAraSettling = true;
    fAra->settle();
    fAraSettling = false;
  };
}

void AppCore::unwireAra() {
  fArr->onBeforeLoad = nullptr;
  fAra.reset();
  fAraClock = nullptr;
}

}  // namespace fn
