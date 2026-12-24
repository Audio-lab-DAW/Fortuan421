// Fortuan Native: what the windows of one track's instrument share (Zones, Tables, and Ballistic's two for casts).
#pragma once
#include <memory>
#include <string>
#include <utility>

#include "arrange/arrange.h"
#include "devices/dock.h"
#include "rest/rest_util.h"
#include "song/engine.h"
#include "value.h"

namespace fn::rest {

// text that counts when Enter is pressed or the field is left
class Entry : public ui::TextField {
 public:
  Entry(const std::string& text, const std::string& name, float w) : TextField(text, name, w), fWas(text) { onEnter = [this](const std::string&) { take(); }; }
  std::function<void(const std::string&)> onDone;
  void focusChanged() override { TextField::focusChanged(); if (!focused()) take(); }
 private:
  void take() {
    if (value() == fWas) return;
    fWas = value();
    if (onDone) onDone(fWas);
  }
  std::string fWas;
};

// a sheet of one track's instrument: made anew at the next frame after a change, never inside a click
class TrackSheet : public Sheet {
 public:
  TrackSheet(AppCore& app, const std::string& title, float w, std::string track) : Sheet(title, w), fApp(app), fTrack(std::move(track)) { note->setHidden(true); }
  void later() { fFill = true; wakeAt(now()); }
  virtual void songChanged() = 0;
  int track() const { song::Song* S = songOf(fApp); return S ? S->trackIndex(fTrack) : -1; }
  fm::Value inst() const { const int t = track(); return t < 0 ? fm::Value() : songOf(fApp)->trackValue(t).get("inst"); }

 protected:
  virtual void fill() = 0;
  // the instrument plays a note for a moment (after: seconds to wait, while the engine takes a new sound)
  void hear(int pitch, double vel, double after = 0) {
    quiet();
    fNote = pitch;
    fVel = vel;
    fAt = -1;
    fWait = after;
    wakeAt(now());
  }
  void quiet() {
    if (fOn) if (auto* A = fApp.arrangement()) A->engine().note(fTrack, false, fNote, 0);
    fOn = false;
    fNote = -1;
  }
  void wake(double t) override {
    if (fFill) { fFill = false; fill(); relayout(); invalidate(); }
    if (fNote < 0) return;
    if (fAt < 0) fAt = t + fWait;  // counted from the first frame after the click
    if (t >= fAt && !fOn) {
      fOn = true;
      fApp.arrangement()->engine().note(fTrack, true, fNote, (float)fVel);
      fAt = t + 1.2;
    } else if (t >= fAt) {
      quiet();
      return;
    }
    wakeAt(fAt);
  }
  // what the dock still holds of a dial move goes first, or it would write over the edit
  song::Song* ready() { fApp.devicesDock()->flush(); return songOf(fApp); }
  AppCore& fApp;
  std::string fTrack;

 private:
  bool fFill = false, fOn = false;
  int fNote = -1;
  double fVel = .8, fAt = -1, fWait = 0;
};

// opens one and gives it the keys
template <class S> void showSheet(AppCore& app, const char* id, std::unique_ptr<S> s) {
  S* p = s.get();
  openSheet(app, id, std::move(s));
  p->start();
  p->focus();
}

}  // namespace fn::rest
