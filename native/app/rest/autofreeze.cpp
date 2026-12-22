// Fortuan Native: when the engine freezes heavy tracks in the background, see autofreeze.h.
#include "rest/autofreeze.h"

#include <algorithm>
#include <filesystem>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "frame/settings.h"
#include "rest/analysis.h"
#include "rest/rest_util.h"

namespace fn::rest {

namespace { constexpr const char* kSetting = "performance.freeze"; }

AutoFreeze::AutoFreeze(AppCore& app) : fApp(app) {
  setHidden(true);
  frame::settingLive()[kSetting].hint = [this] { return hint(); };
  fWasOn = on();
}
AutoFreeze::~AutoFreeze() {
  *fAlive = false;
  frame::settingLive().erase(kSetting);
}

std::string AutoFreeze::folder() { return (std::filesystem::path(renderDir()) / "freeze").generic_string(); }
bool AutoFreeze::on() const { return fApp.frame().prefs.flag(kSetting); }

std::string AutoFreeze::hint() const {
  const std::string what = "While nothing plays, tracks that need a lot of processor power and that nobody edits are recorded, and play from the recording. "
                           "Touch a track and it plays itself again. The song stays the same; uses up to " + std::to_string(kMemoryMB) + " MB of memory";
  if (!on()) return what;
  if (fRunning) return what + ". Recording a track now…";
  return what + (fFrozen == 0 ? ". No track plays from a recording now" : fFrozen == 1 ? ". 1 track plays from a recording now" : ". " + std::to_string(fFrozen) + " tracks play from a recording now");
}

void AutoFreeze::clock(double in) { wakeAt(now() + in); }

void AutoFreeze::look() {
  if (!on()) return;
  fPending = true;
  fSceneAsked = false;
  fBusy = 0;
  fQuietAt = now() + kQuietSec;
  if (!fRunning) clock(kQuietSec);  // also while it plays: just after Stop the engine may still say so
}

void AutoFreeze::changed() {
  const bool is = on();
  if (is == fWasOn) return;
  fWasOn = is;
  if (is) return look();
  fPending = false;
  fFrozen = 0;
  if (ui::ArrangeScreen* A = fApp.arrangement())
    A->engine().send("{\"cmd\":\"freeze\",\"off\":true,\"dir\":" + frame::Json(folder()).dump() + "}", nullptr);
}

void AutoFreeze::wake(double t) {
  ui::ArrangeScreen* A = fApp.arrangement();
  if (!A) return;
  if (fRunning) {  // the arrangement asks the engine for its answers only while it plays
    A->engine().poll();
    if (fRunning) return clock(0.25);
  }
  if (!fPending || !on() || A->playing() || A->recording()) return;  // Stop calls look()
  if (t < fQuietAt) return clock(fQuietAt - t);
  if (A->engine().loading()) return clock(0.5);
  step();
}

void AutoFreeze::step() {
  fRunning = true;
  char least[32];
  std::snprintf(least, sizeof least, "%.3f", share);
  fApp.arrangement()->engine().send("{\"cmd\":\"freeze\",\"min\":" + std::string(least) + ",\"maxMB\":" + std::to_string(kMemoryMB) + ",\"diskMB\":" + std::to_string(kDiskMB) +
                                        ",\"dir\":" + frame::Json(folder()).dump() + "}",
                                    [this, alive = fAlive](const std::string& a) { if (*alive) answer(a); });
  clock(0.05);
}

void AutoFreeze::answer(const std::string& a) {
  fRunning = false;
  if (!on()) return;
  bool ok = false;
  const frame::Json j = frame::Json::parse(a, &ok);
  auto is = [&](const char* k) { const frame::Json* v = ok ? j.find(k) : nullptr; return v && v->b; };
  if (const frame::Json* n = ok ? j.find("frozen") : nullptr) fFrozen = (int)n->num();
  if (ok && j.find("made")) return clock(0.02);  // it is taken over by the next step, which records the next track
  if (is("cancelled")) { fQuietAt = std::max(fQuietAt, now() + kQuietSec); return clock(kQuietSec); }
  if (is("busy")) { if (++fBusy <= 20) clock(1.5); return; }  // a key was just played, another render runs; not for ever (no sound card)
  if (is("dirty") && !fSceneAsked) {  // knobs moved since the engine got the song: it gets it as it is now
    fSceneAsked = true;
    fApp.arrangement()->soundChanged(true);
    return clock(0.5);
  }
  fPending = false;  // nothing left: asleep until the next Stop, edit or selection
}

}  // namespace fn::rest
