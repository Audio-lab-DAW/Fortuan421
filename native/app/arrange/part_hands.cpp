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
  const std::string t = song::pidTrack(pid);
  double b = fBeat;
  if (fPartPlay.held(t)) fPartPlay.heldBeat(t, b);
  return fSong->partValueAt(fSong->partById(partAt(pid)), pid, b, playing() ? fPartPlay.roundOf(t) : 0, v);
}

bool ArrangeScreen::partAtNow(const std::string& track, song::PartAt& at) const {
  if (!fSong || !playing()) return false;
  if (!fPartPlay.on()) {
    const std::vector<double> S = fSong->partSpans(track);
    for (size_t i = 0; i + 4 < S.size(); i += 5)
      if (fBeat >= S[i] && fBeat < S[i + 1]) {
        const double k = std::floor((fBeat - S[i + 2]) / S[i + 3] + 1e-9);
        at = {S[i + 2] + k * S[i + 3], S[i + 3], (int)(S[i + 4] + k)};
        return true;
      }
    return false;
  }
  double a = 0, b = 0;
  uint32_t no = 0;
  int round = fPartPlay.now().pass;
  if (!liveSpanOf(fSong->trackIndex(track), a, b)) return false;
  fPartPlay.heldRound(track, no, round);
  at = {a, b - a, std::max(1, round)};
  return true;
}

// the next round: what a macro with chance moves stands elsewhere now, and the engine has it there already
void ArrangeScreen::roundsMoved() {
  if (!fPartPlay.on()) { fRounds = 0; return; }
  uint64_t r = fPartPlay.roundOf("");
  if (fPartPlay.anyHeld()) for (const auto& h : fPartPlay.holds()) r = r * 1099511628211ull + fPartPlay.roundOf(h.track);
  if (r == fRounds) return;
  fRounds = r;
  for (int i = 0; i < (int)fSong->sections.size(); ++i) if (!fSong->partMix(i).picks.empty()) { handsMoved(); return; }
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
  if (fPartPlay.on()) for (const KnobTurn& t : fKnobTurns) if (partAt(t.id) == t.part) h[t.id] = t.v;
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
  if (!fSong) { fPartTurns.clear(); fKnobTurns.clear(); return false; }
  bool wrote = false, over = false;
  for (PartTurn& q : fPartTurns) {
    if (q.dirty) {
      q.dirty = false;
      if (const int i = fSong->partById(q.part); i >= 0) fSong->setPartMacro(i, q.m, q.x, "Turn a macro of a part", true);
      wrote = true;
    }
    over = over || (!q.held && t - q.at > kRest);
  }
  for (KnobTurn& q : fKnobTurns) {
    if (std::exchange(q.dirty, false)) {
      if (const int i = q.lane ? -1 : fSong->partById(q.part); i >= 0) fSong->setPartSnap(i, {{q.id, q.v}}, {}, "Move a knob of a part's mix", true);
      wrote = true;
    }
    over = over || (!q.held && t - q.at > kRest);
  }
  if (wrote) handsMoved();
  if (over) endPartTurns(false);
  return !fPartTurns.empty() || !fKnobTurns.empty();
}

// the ones let go are written; the last one closes the undo step
void ArrangeScreen::endPartTurns(bool all) {
  if (!fSong || (fPartTurns.empty() && fKnobTurns.empty())) return;
  const double t = now();
  std::vector<PartTurn> stay;
  const auto was = fPartsAuto.hand;
  for (PartTurn& q : fPartTurns) {
    if (!all && (q.held || t - q.at <= kRest)) { stay.push_back(q); continue; }
    if (const int i = q.dirty ? fSong->partById(q.part) : -1; i >= 0) fSong->setPartMacro(i, q.m, q.x, "Turn a macro of a part", true);
  }
  fPartTurns = std::move(stay);
  std::vector<KnobTurn> hold;
  for (KnobTurn& q : fKnobTurns) {
    if (!all && (q.held || t - q.at <= kRest)) { hold.push_back(q); continue; }
    if (const int i = q.dirty && !q.lane ? fSong->partById(q.part) : -1; i >= 0) fSong->setPartSnap(i, {{q.id, q.v}}, {}, "Move a knob of a part's mix", true);
  }
  fKnobTurns = std::move(hold);
  takeHands(false);
  if (onPartHand) for (const auto& [id, v] : was) if (!fPartsAuto.hand.count(id)) onPartHand(id, v, 2);
  if (fPartTurns.empty() && fKnobTurns.empty()) { fSong->endGesture(); edited(false); }
  handsMoved();
}

// a knob the part holds, moved by hand; the song's own value stays. On a macro: the macro goes to where that puts it. In the
// part's own mix: the mix takes the new value. On a Live lane: it stands where the hand has it until it is let go
bool ArrangeScreen::touchPartKnob(const std::string& pid, double v, int phase) {
  double at = 0;
  if (!liveKnob(pid, at)) return false;
  if (fPartsAuto.fill) for (const song::FillTo& f : fSong->liveFill()) if (f.id == pid) return true;
  const int part = fSong->partById(partAt(pid));
  if (part < 0) return false;
  v = std::clamp(v, 0.0, 1.0);
  auto turn = std::find_if(fKnobTurns.begin(), fKnobTurns.end(), [&](const KnobTurn& q) { return q.id == pid; });
  if (turn != fKnobTurns.end() && phase == 2) {
    turn->held = false;
    turn->at = -1e9;
    endPartTurns(false);
    return true;
  }
  const bool lane = !fSong->partLane(part, pid).empty();
  if (turn != fKnobTurns.end() || lane || !fSong->partMix(part).macro.count(pid)) {
    if (phase == 2) return true;
    if (turn == fKnobTurns.end()) { fKnobTurns.push_back({fSong->sections[(size_t)part].id, pid, at, 0, false, false, lane}); turn = std::prev(fKnobTurns.end()); }
    if (phase == 0) turn->held = true;
    turn->dirty = turn->dirty || std::fabs(v - turn->v) > 1e-6;
    turn->v = v;
    turn->at = now();
    takeHands(true);
    wake();
    return true;
  }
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

// ============================================================================================ the part's own mix

bool ArrangeScreen::editPartMix(int part, const std::map<std::string, double>& put, const std::vector<std::string>& take, const char* label, bool live) {
  if (!fSong) return false;
  if (!live) endPartTurns(true);
  if (!fSong->setPartSnap(part, put, take, label, live)) return false;
  if (!live) edited(false);
  else { laneHeld(); sendPartValues(); }
  handsMoved();
  return true;
}
bool ArrangeScreen::storePartMix(int part) {
  if (!fSong || part < 0 || part >= (int)fSong->sections.size()) return false;
  endPartTurns(true);
  const auto M = fSong->mixNow([this](const std::string& pid, double& v) { const KnobLook l = knobLook(pid); if (l.lane && l.on) v = l.v; return l.lane && l.on; });
  return editPartMix(part, M, {}, "Store the mix in a part");
}
bool ArrangeScreen::storePartKnob(int part, const std::string& pid) {
  if (!fSong || part < 0 || part >= (int)fSong->sections.size()) return false;
  const song::Knob k = song::findKnob(song::knobTracks(fSong->shown(), pid), pid);
  if (!k || pid == "ms") return false;
  if (fSong->partMix(part).snap.count(pid)) return editPartMix(part, {}, {pid}, "Take a knob out of a part's mix");
  const KnobLook l = knobLook(pid);
  return editPartMix(part, {{pid, l.lane && l.on ? l.v : k.base()}}, {}, "Store a knob in a part");
}

std::vector<MenuItem> ArrangeScreen::partMixItems(int part) {
  std::vector<MenuItem> v;
  if (!fSong || part < 0 || part >= (int)fSong->sections.size()) return v;
  fSong->nameParts();
  const song::PartMix& P = fSong->partMix(part);
  const size_t n = P.snap.size() + P.mutes.size();
  auto with = [this, id = fSong->sections[(size_t)part].id](std::function<void(int)> f) { return [this, id, f] { if (const int k = fSong ? fSong->partById(id) : -1; k >= 0) f(k); }; };
  MenuItem all{n ? "Store the mix again" : "Store the mix in this part", with([this](int k) { storePartMix(k); })};
  all.sub = "levels, pans, sends and Mutes as they stand now";
  v.push_back(std::move(all));
  MenuItem some{"Choose what it holds…", with([this](int k) { mapPartHand(k, kMixKey); })};
  if (n) some.value = std::to_string(n);
  some.sub = "click any knob or fader";
  v.push_back(std::move(some));
  if (n) v.push_back({"Forget its mix", with([this](int k) {
    const song::PartMix& P = fSong->partMix(k);
    std::vector<std::string> out;
    for (const auto& [id, x] : P.snap) out.push_back(id);
    for (const auto& [id, x] : P.mutes) out.push_back(song::Song::partMutePid(id));
    editPartMix(k, {}, out, "Forget a part's mix");
  })});
  return v;
}

void ArrangeScreen::partKnobItems(const std::string& pid, std::vector<MenuItem>& out) {
  if (!fSong || fSong->sections.empty() || pid == "ms" || liveMacroOf(pid) >= 0 || !song::findKnob(song::knobTracks(fSong->shown(), pid), pid)) return;
  const int part = handsPart();
  MenuItem m{"Live"};
  if (part >= 0) {
    fSong->nameParts();
    const song::Section& s = fSong->sections[(size_t)part];
    MenuItem q{"Store in “" + s.name + "”", [this, pid, id = s.id] { if (const int k = fSong->partById(id); k >= 0) storePartKnob(k, pid); }};
    q.check = true;
    q.checked = fSong->partMix(part).snap.count(pid) > 0;
    q.sub = "it comes back whenever this part plays in Live";
    m.kids.push_back(std::move(q));
  }
  if (fSong->trackIndex(song::pidTrack(pid)) >= 0) {
    MenuItem q{"Show Live automation", [this, pid] { showKnobLane(pid, true); }};
    q.sub = "a line per part, played only in Live";
    m.kids.push_back(std::move(q));
  }
  if (!m.kids.empty()) out.push_back(std::move(m));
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
  if (fPartPlay.on()) {
    std::map<std::string, std::string> held;
    for (const auto& h : fPartPlay.holds()) held[h.track] = h.part;
    hearPartMutes(fPartPlay.part(), held);
  } else hearPartMutes("", {});
  if (is == fHandsOf) return;
  const bool turned = fHandsOf.empty() != is.empty();
  fHandsOf = is;
  if (fPartsAuto.fill && (!fPartPlay.on() || fPartPlay.part() != fFillPart)) setFill(false);  // it was over at the seam already
  if (!fPartTurns.empty() || !fKnobTurns.empty()) takeHands(false);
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

// the parts' own Mutes show on the tracks, as a section's do (section_mixes.cpp)
void ArrangeScreen::hearPartMutes(const std::string& part, const std::map<std::string, std::string>& held) {
  std::vector<char> was;
  for (const song::Track& t : fSong->tracks) was.push_back(t.mute);
  fSong->hearParts(part, held);
  bool other = false;
  for (size_t i = 0; i < was.size(); ++i) other = other || was[i] != (char)fSong->tracks[i].mute;
  if (!other) return;
  fTimeline->invalidate();
  fHeaders->invalidate();
  if (onMix) onMix();
}

// the views that show knobs, and the Stage window
void ArrangeScreen::handsMoved() {
  fHeaders->invalidate();
  if (!fMixer->hidden()) fMixer->valuesChanged();
  if (onMix) onMix();      // the devices' dials
  if (onNumbers) onNumbers();
  tellHands();
  if (onHands) onHands();
}
void ArrangeScreen::tellHands() {
  if (stageWin) stageWin->hands();
  for (auto& w : liveWatch) w.second();
}

}  // namespace fn::ui
