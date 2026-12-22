// Fortuan Native: the settings of the song's VST3 plug-ins find their way into the song (song/plugs.cpp, plugins/plugins.h).
// A touched plug-in is read two seconds after the last touch, when the song stands; a save, another tab and the end of the app
// read first. Nothing runs while nothing is touched.
#include "cmds/more_commands.h"
#include "core/app_core.h"
#include "devices/song_link.h"
#include "plugins/plugins.h"
#include "song/song.h"
#include "yoga/Yoga.h"

namespace fn {

class AppCore::PlugClock : public ui::View {
 public:
  explicit PlugClock(AppCore& a) : fA(a) {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    width(0).height(0);
  }
  bool hitSelf(SkPoint) const override { return false; }
  void touch() { fAt = -1; wakeAt(now()); }  // counted from the next frame: after a rest now() is old
  void wake(double t) override {
    if (!fA.fPlug || !fA.fPlug->anyTouched()) return;
    if (fAt < 0) fAt = t + 2;
    if (t < fAt - 1e-6) { wakeAt(fAt); return; }
    if (fA.fArr->playing()) { wakeAt(t + 5); return; }  // some plug-ins hold their own sound up while they write their settings
    fA.fPlug->readTouched();
  }

 private:
  AppCore& fA;
  double fAt = -1;
};

void AppCore::wirePlugs() {
  auto* clock = fUi.root()->add<PlugClock>(*this);
  fPlug->onTouched = [clock] { clock->touch(); };
  fPlug->onState = [this](const std::string& key, const std::string& state) {
    song::Song* to = fArr->song();
    if (!to || !to->knowsPlug(key)) {  // a song that was on screen a moment ago
      to = nullptr;
      for (auto& t : fTabs) if (t.song && t.song->knowsPlug(key)) { to = t.song.get(); break; }
    }
    if (!to) return;
    const bool was = to->dirty();
    if (to->setPlugState(key, state) && !was) showTabs();
  };
  song::Song::beforeWrite = [this](const song::Song& s) { if (&s == fArr->song()) settlePlugs(); };
  song::Song::plugCopied = [this](const std::string& key) { fPlug->touched(key); fPlug->readTouched(); };
  dev::plugLeaves = [this](const fm::Value& device) {
    settlePlugs();
    return fArr->song() ? fArr->song()->withPlugStates(device) : device;
  };
}

void AppCore::addPlugin(const plug::Found& p) {
  const std::string type = dev::plugType(p.path, p.uid);
  const bool ok = p.inst ? cmds::addInstrumentTrack(*this, type) >= 0 : cmds::addEffect(*this, fArr->selTrack, type);
  if (ok) showDevices(true);
  fUi.notify(ok ? "Added " + p.name : p.inst ? "Open a song first" : "Pick a track that takes effects first", ok ? 1 : 0);
}

void AppCore::unwirePlugs() {
  song::Song::beforeWrite = nullptr;
  song::Song::plugCopied = nullptr;
  dev::plugLeaves = nullptr;
}

void AppCore::settlePlugs() {
  if (!fPlug || fSettling) return;
  fSettling = true;  // (an answer that arrives meanwhile may want to save, too)
  fPlug->settle();
  fSettling = false;
}

}  // namespace fn
