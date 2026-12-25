// Fortuan Native: the macros, the XY pad and the Fill of Live's parts, the arrangement's side (song/part_macros.h). What a part
// brings lies in the engine's automation list as steps (Song::partSteps), so a part's values are there on its first beat or
// glide in; while a macro is in the hand its knobs leave the steps and follow the hand. Nothing here has a clock of its own: a
// turn is written once a frame from the arrangement's tick, and only while one is open.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/live_stage.h"
#include "mixer/mixer.h"

namespace fn::ui {
namespace {
constexpr double kRest = 0.6;  // a dial without a touch sensor: this long without a step ends the turn
}

int ArrangeScreen::liveMacroOf(const std::string& pid) {
  if (pid.rfind("lm:", 0) != 0) return -1;
  const std::string k = pid.substr(3);
  if (k.size() == 1 && k[0] >= '0' && k[0] < '0' + song::kPartMacros) return k[0] - '0';
  return k == "x" ? song::kPadX : k == "y" ? song::kPadY : k == "fill" ? kFillKey : -1;
}
std::string ArrangeScreen::liveMacroPid(int m) {
  return m == song::kPadX ? "lm:x" : m == song::kPadY ? "lm:y" : m == kFillKey ? "lm:fill" : "lm:" + std::to_string(m);
}
std::string ArrangeScreen::liveMacroName(int m) const {
  if (m == kFillKey) return "Fill";
  const int p = handsPart();
  if (const std::string n = p < 0 ? "" : partHand(p, m).name; !n.empty()) return n;
  return m == song::kPadX ? "XY pad, left to right" : m == song::kPadY ? "XY pad, down to up" : "Macro " + std::to_string(m + 1);
}

int ArrangeScreen::handsPart() const {
  if (!fSong) return -1;
  return fPartPlay.on() ? fSong->partById(fPartPlay.part()) : fSong->sectionAt(playing() ? fBeat : fCursor);
}

// ============================================================================================ who holds a knob

std::string ArrangeScreen::partAt(const std::string& pid) const {
  const std::string t = song::pidTrack(pid), held = fPartPlay.heldPart(t);
  return held.empty() ? fPartPlay.part() : held;
}

bool ArrangeScreen::liveKnob(const std::string& pid, double& v) const {
  if (!fSong || !fPartPlay.on()) return false;
  if (fPartsAuto.fill)
    for (const song::FillTo& f : fSong->liveFill()) if (f.id == pid) { v = f.v; return true; }
  if (const auto h = fPartsAuto.hand.find(pid); h != fPartsAuto.hand.end()) { v = h->second; return true; }
  const auto& B = fSong->partBrings(fSong->partById(partAt(pid)));
  const auto it = B.find(pid);
  if (it == B.end()) return false;
  v = it->second;
  return true;
}

// ============================================================================================ a macro is turned

song::PartMacro ArrangeScreen::partHand(int part, int m) const {
  if (!fSong || part < 0 || part >= (int)fSong->sections.size() || m < 0 || m >= song::kPartHands) return {};
  for (const PartTurn& t : fPartTurns) if (t.m == m && t.part == fSong->sections[(size_t)part].id) return t.x;
  return fSong->partMacros(part)[(size_t)m];
}

// the knobs of every macro in the hand whose part is heard on their track. A knob two macros move goes with the one turned last
void ArrangeScreen::takeHands(bool send) {
  std::map<std::string, double> h;
  if (fPartPlay.on())
    for (const PartTurn& t : fPartTurns) for (const song::MacroTo& k : t.x.to) if (partAt(k.id) == t.part) h[k.id] = k.at(t.x.v);
  bool other = h.size() != fPartsAuto.hand.size();
  for (auto a = h.begin(), b = fPartsAuto.hand.begin(); !other && a != h.end(); ++a, ++b) other = a->first != b->first;
  const auto was = std::exchange(fPartsAuto.hand, h);
  if (other) pushAuto();
  if (!send || fPartsAuto.fill) return;  // (the Fill's knobs stay where it holds them)
  for (const auto& [id, v] : h) {
    if (const auto w = was.find(id); !other && w != was.end() && w->second == v) continue;
    if (const song::Knob k = song::findKnob(song::knobTracks(fSong->shown(), id), id)) sendKnob(k, v);
    if (onPartHand) onPartHand(id, v, was.count(id) ? 1 : 0);
  }
}

void ArrangeScreen::turnPartHand(int part, int m, double v) {
  if (!fSong || part < 0 || part >= (int)fSong->sections.size() || m < 0 || m >= song::kPartHands) return;
  fSong->nameParts();
  const std::string id = fSong->sections[(size_t)part].id;
  auto t = std::find_if(fPartTurns.begin(), fPartTurns.end(), [&](const PartTurn& q) { return q.m == m && q.part == id; });
  PartTurn q = t == fPartTurns.end() ? PartTurn{id, m, partHand(part, m), 0, false, false} : *t;
  if (t != fPartTurns.end()) fPartTurns.erase(t);  // the last one turned stands last
  v = std::clamp(v, 0.0, 1.0);
  q.dirty = q.dirty || std::fabs(v - q.x.v) > 1e-6;  // a press alone writes nothing
  q.x.v = v;
  q.at = now();
  fPartTurns.push_back(std::move(q));
  takeHands(true);
  wake();
}

void ArrangeScreen::holdPartHand(int part, int m, bool on) {
  if (!fSong || part < 0 || part >= (int)fSong->sections.size() || m < 0 || m >= song::kPartHands) return;
  const std::string id = fSong->sections[(size_t)part].id;
  if (on) {
    turnPartHand(part, m, partHand(part, m).v);
    fPartTurns.back().held = true;
    return;
  }
  bool any = false;
  for (PartTurn& t : fPartTurns) if (t.m == m && (t.part == id || t.held)) { t.held = false; t.at = -1e9; any = true; }  // (another part may play by now)
  if (any) endPartTurns(false);
}

bool ArrangeScreen::stepPartTurns(double t) {
  if (!fSong) { fPartTurns.clear(); return false; }
  bool wrote = false, over = false;
  for (PartTurn& q : fPartTurns) {
    if (q.dirty) {
      q.dirty = false;
      if (const int i = fSong->partById(q.part); i >= 0) fSong->setPartMacro(i, q.m, q.x, "Turn a macro of a part", true);
      wrote = true;
    }
    over = over || (!q.held && t - q.at > kRest);
  }
  if (wrote) handsMoved();
  if (over) endPartTurns(false);
  return !fPartTurns.empty();
}

// the ones let go are written; the last one closes the undo step
void ArrangeScreen::endPartTurns(bool all) {
  if (!fSong || fPartTurns.empty()) return;
  const double t = now();
  std::vector<PartTurn> stay;
  const auto was = fPartsAuto.hand;
  for (PartTurn& q : fPartTurns) {
    if (!all && (q.held || t - q.at <= kRest)) { stay.push_back(q); continue; }
    if (const int i = q.dirty ? fSong->partById(q.part) : -1; i >= 0) fSong->setPartMacro(i, q.m, q.x, "Turn a macro of a part", true);
  }
  fPartTurns = std::move(stay);
  takeHands(false);
  if (onPartHand) for (const auto& [id, v] : was) if (!fPartsAuto.hand.count(id)) onPartHand(id, v, 2);
  if (fPartTurns.empty()) { fSong->endGesture(); edited(false); }
  handsMoved();
}

// a knob a macro of the part holds, moved by hand: the macro goes to where that puts it, the song's own value stays
bool ArrangeScreen::touchPartKnob(const std::string& pid, double v, int phase) {
  double at = 0;
  if (!liveKnob(pid, at)) return false;
  if (fPartsAuto.fill) for (const song::FillTo& f : fSong->liveFill()) if (f.id == pid) return true;
  const int part = fSong->partById(partAt(pid));
  int m = -1;
  for (const PartTurn& t : fPartTurns) if (t.part == fSong->sections[(size_t)part].id && t.x.find(pid)) m = t.m;
  if (m < 0) for (int k = 0; k < song::kPartHands; ++k) if (partHand(part, k).find(pid)) m = k;
  if (m < 0) return false;
  if (phase == 2) { holdPartHand(part, m, false); return true; }
  const song::PartMacro x = partHand(part, m);
  const song::MacroTo to = *x.find(pid);
  if (phase == 0) holdPartHand(part, m, true);
  turnPartHand(part, m, to.fixed() ? x.v : to.back(std::clamp(v, 0.0, 1.0)));
  return true;
}

// ============================================================================================ its name and its knobs

bool ArrangeScreen::editPartHand(int part, int m, const song::PartMacro& x, const char* label, bool live) {
  if (!fSong) return false;
  if (!live) endPartTurns(true);
  if (!fSong->setPartMacro(part, m, x, label, live)) return false;
  if (!live) { edited(false); handsMoved(); return true; }
  laneHeld();
  sendPartValues();
  handsMoved();
  return true;
}
bool ArrangeScreen::editFill(const std::vector<song::FillTo>& f, const char* label, bool live) {
  if (!fSong) return false;
  if (!live) endPartTurns(true);
  if (!fSong->setLiveFill(f, label, live)) return false;
  if (!live) edited(false);
  else { laneHeld(); sendPartValues(); }
  handsMoved();
  return true;
}
void ArrangeScreen::endPartEdit() {
  if (!fSong) return;
  fSong->endGesture();
  edited(false);
  handsMoved();
}

// ============================================================================================ the Fill

void ArrangeScreen::setFill(bool on) {
  if (!fSong || on == fPartsAuto.fill || (on && !fPartPlay.on())) return;
  const std::vector<song::FillTo> F = fSong->liveFill();
  fPartsAuto.fill = on;
  fFillPart = fPartPlay.part();
  pushAuto();
  sendPartValues();
  if (onPartHand)
    for (const song::FillTo& f : F) {
      double v = f.v;
      if (!on && !liveKnob(f.id, v)) { const KnobLook l = knobLook(f.id); const song::Knob k = song::findKnob(song::knobTracks(fSong->shown(), f.id), f.id); if (!k) continue; v = l.lane && l.on ? l.v : k.base(); }
      if (on) onPartHand(f.id, v, 0);
      else { onPartHand(f.id, v, 1); onPartHand(f.id, v, 2); }
    }
  handsMoved();
}

// ============================================================================================ another part

void ArrangeScreen::partsHeard() {
  if (!fSong) return;
  std::string is = fPartPlay.on() ? "+" + fPartPlay.part() : "";
  if (fPartPlay.anyHeld()) for (const song::Track& t : fSong->tracks) if (const std::string h = fPartPlay.heldPart(t.id); !h.empty()) is += "|" + t.id + "=" + h;
  if (is == fHandsOf) return;
  const bool turned = fHandsOf.empty() != is.empty();
  fHandsOf = is;
  if (fPartsAuto.fill && (!fPartPlay.on() || fPartPlay.part() != fFillPart)) setFill(false);  // it was over at the seam already
  if (!fPartTurns.empty()) takeHands(false);
  if (fSong->livePids().empty()) return;
  if (turned || fPartsAuto.fill) pushAuto();
  sendPartValues(true);
  handsMoved();
}

void ArrangeScreen::sendPartValues(bool again) {
  if (!fSong || playing() || fEngine->loading()) return;
  std::string s;
  if (fPartPlay.on())
    for (const std::string& id : fSong->livePids()) {
      const song::Knob k = song::findKnob(song::knobTracks(fSong->shown(), id), id);
      if (!k) continue;
      double v = 0;
      if (!liveKnob(id, v)) { const KnobLook l = knobLook(id); v = l.lane && l.on ? l.v : k.base(); }
      const std::string e = song::knobParam(k, v, k.ti < (int)fSong->tracks.size() ? fSong->liveGain(k.ti) : 1);
      if (!e.empty()) s += (s.empty() ? "[" : ",") + e;
    }
  if (!s.empty()) s += "]";
  if (s == fPartSent && !again) return;
  fPartSent = s;
  if (!s.empty()) fEngine->params(s);
}

// the views that show knobs, and the Stage window
void ArrangeScreen::handsMoved() {
  fHeaders->invalidate();
  if (!fMixer->hidden()) fMixer->valuesChanged();
  if (onMix) onMix();      // the devices' dials
  if (onNumbers) onNumbers();
  if (stageWin) stageWin->hands();
  if (onHands) onHands();
}

}  // namespace fn::ui
