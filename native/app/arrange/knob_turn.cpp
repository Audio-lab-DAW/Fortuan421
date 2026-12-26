// Fortuan Native: knobs turned from a controller (the Push, MIDI learn). A controller sends a message per click, up to a few
// hundred a second: the engine hears each one, the song value and the views follow once a frame, one turn = one undo step.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "mixer/mixer.h"

namespace fn::ui {
namespace {
constexpr double kRest = 0.6;  // a knob without a touch sensor: this long without a step ends the turn
double masterGain(double db) { return song::masterGainAt(db); }
}  // namespace

double ArrangeScreen::knobNow(const std::string& pid) const {
  if (!fSong) return -1;
  if (const int m = liveMacroOf(pid); m >= 0) {
    const int p = handsPart();
    return m == kFillKey ? (fillOn() ? 1 : 0) : p < 0 ? -1 : partHand(p, m).v;
  }
  auto t = fTurns.find(pid);
  if (t != fTurns.end()) return t->second.n;
  if (pid == "ms") return song::taperPos(fSong->masterDb);
  const song::Knob k = song::findKnob(song::knobTracks(fSong->shown(), pid), pid);
  if (!k) return -1;
  const KnobLook l = knobLook(pid);  // its automation is on: where the line is now
  return l.lane && l.on ? l.v : k.base();
}

void ArrangeScreen::turnKnob(const std::string& pid, double n) {
  if (!fSong) return;
  n = std::clamp(n, 0.0, 1.0);
  if (const int m = liveMacroOf(pid); m >= 0) {
    if (m == kFillKey) setFill(n >= 0.5);
    else turnPartHand(handsPart(), m, n);
    return;
  }
  if (mapping() >= 0) { mapKnob(pid, true); return; }  // a controller's knob is moved while a macro is being mapped
  auto it = fTurns.find(pid);
  const bool first = it == fTurns.end();
  if (pid == "ms") {
    const double db = song::taperDb(n);
    if (fMixer) fMixer->live("@master", "gain", masterGain(db <= -60 ? -60 : db + (fMixer->guardOn() ? fMixer->guardDb() : 0)));
  } else {
    const song::Knob k = song::findKnob(song::knobTracks(fSong->shown(), pid), pid);
    if (!k) return;
    const Touched t = touchKnob(pid, n, first ? 0 : 1);
    if (t == Touched::Free) sendKnob(k, n);
    if (t == Touched::Written) {  // Touch / Latch: the lane takes it, the song's own value stays
      fTurns[pid] = {n, now(), false};
      wake();
      return;
    }
  }
  fTurns[pid] = {n, now(), true};
  wake();
}

void ArrangeScreen::hearKnob(const std::string& pid, double n) {
  if (!fSong) return;
  if (const song::Knob k = song::findKnob(song::knobTracks(fSong->shown(), pid), pid)) sendKnob(k, std::clamp(n, 0.0, 1.0));
}

void ArrangeScreen::holdKnob(const std::string& pid, bool on) {
  if (const int m = liveMacroOf(pid); m >= 0) { if (m != kFillKey) holdPartHand(handsPart(), m, on); return; }
  if (on) { fHands.insert(pid); return; }
  fHands.erase(pid);
  if (fTurns.count(pid)) endTurn(pid);
}

void ArrangeScreen::writeTurn(const std::string& pid, double n) {
  if (pid == "ms") {
    if (fMasterLive) fSong->amendNext();
    fSong->label("Master level");
    fSong->setMasterDb(song::taperDb(n));
    fMasterLive = true;
    return;
  }
  const song::Knob k = song::findKnob(song::knobTracks(fSong->shown(), pid), pid);
  if (!k) return;
  const bool mix = k.kind == song::Knob::Vol || k.kind == song::Knob::Pan;  // a sound in the Stage's room goes along
  if (mix) fMixer->alongBegin(k.ti);
  fSong->setKnob(pid, k.real(n), true);
  if (mix) fMixer->along(k.ti, k.kind == song::Knob::Vol ? k.real(n) : -9, k.kind == song::Knob::Pan ? fSong->tracks[(size_t)k.ti].panMid() : -9, 1);
  if (k.kind == song::Knob::Mod) pushAuto();  // a modulator's dial goes to the engine with what it moves
  // a send that was closed has no connection in the engine's scene yet
  if (k.kind == song::Knob::Send && k.value <= 0 && n > 0 && !fLinks.count(pid)) reloadEngine();
  // the same for the track's own Gain and Width: at rest they have no device there
  if (k.kind == song::Knob::Own && !fLinks.count(pid) && song::findKnob(fSong->shown().get("tracks"), pid).fx >= 0) reloadEngine();
}

void ArrangeScreen::endTurn(const std::string& pid) {
  auto it = fTurns.find(pid);
  if (it == fTurns.end()) return;
  const Turn t = it->second;
  if (t.dirty) writeTurn(pid, t.n);
  fTurns.erase(it);
  if (pid == "ms") fMasterLive = false;
  else touchKnob(pid, t.n, 2);
  if (!fTurns.empty()) return;  // another knob is still turning: they share the undo step
  fMixer->alongEnd(-1);
  fSong->endGesture();
  edited(false);
}

bool ArrangeScreen::stepTurns(double t) {
  if (!fSong) { fTurns.clear(); return false; }
  bool wrote = false;
  std::vector<std::string> rest;
  for (auto& [pid, u] : fTurns) {
    if (u.dirty) { u.dirty = false; writeTurn(pid, u.n); wrote = true; }
    if (t - u.at > kRest && !fHands.count(pid)) rest.push_back(pid);
  }
  if (wrote) {
    fHeaders->invalidate();
    mixerFadersSync();
    if (!fMixer->hidden()) fMixer->valuesChanged();
    if (onSongChanged) onSongChanged();  // the devices dock's dials
  }
  for (const std::string& p : rest) endTurn(p);
  return !fTurns.empty();
}

}  // namespace fn::ui
