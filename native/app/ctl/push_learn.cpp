// Fortuan Native: the Push tutorial (see push_learn.h).
#include "ctl/push_learn.h"

#include <algorithm>

#include "ctl/hub.h"
#include "ctl/push1.h"
#include "ctl/push_map.h"
#include "frame/store.h"

namespace fn::ctl {

namespace {
constexpr uint64_t row(int y) { return uint64_t(0xff) << (8 * y); }
constexpr uint64_t kAll = ~uint64_t(0), kTop2 = row(7) | row(6), kTop4 = row(7) | row(6) | row(5) | row(4), kLow5 = row(0) | row(1) | row(2) | row(3) | row(4),
                   kHeights = kAll & ~row(0), kStrengths = 0xf0f0f0f0ull, kKit = 0x0f0f0f0full, kTools = row(5) & ~(uint64_t(1) << 47), kHoldPad = uint64_t(1) << 47;
constexpr double kHoldSec = .7, kCheerAt = .75, kNextAt = 1.35, kRecallSec = 8;
}  // namespace

const std::vector<const char*>& lessonChapters() {
  static const std::vector<const char*> c = {"First steps", "Sound", "Rhythm", "Fix and shape", "Chords and melody", "Live", "Make it yours"};
  return c;
}

const std::vector<Lesson>& lessons() {
  using S = LearnStep;
  using namespace pic;
  static const std::vector<Lesson> L = {
      // ---- First steps
      {"play", "Play the pads", Note, 0, Note, {
          {S::Pads, {}, "Play five different pads", "Every lit pad fits the key of your song, so you can't play a wrong note. The coloured ones are its root note.", kAll, 5},
          {S::Press, {"octup"}, "Press Octave Up", "The pads play higher. The number that rolls in is the octave you are in."},
          {S::Press, {"octdn"}, "Press Octave Down", "And back."}}},
      {"where", "Find your way", Help, 0, None, {
          {S::Hold, {"select"}, "Hold Select and look at the pads. Then let go", "A map of all sixteen pages. Each one has its own picture and colour, here and everywhere else."},
          {S::HoldPad, {"select"}, "Hold Select and press one of the pictures", "That page opens. The first line of the display always says where you are.", kAll},
          {S::Press, {"note"}, "Press Note: you play again", "Note always brings you back to playing."}}},
      {"peek", "Just take a look", Vol, 0, Note, {
          {S::Hold, {"vol"}, "Hold Volume, look around, then let go", "Hold a page's button and you only visit it. Let go and you are back where you were."},
          {S::Hold, {"pan"}, "Now the same with Pan & Send", "It works with every page. A tap goes there and stays."}}},
      {"transport", "Start, stop and move", Play, 0, None, {
          {S::Press, {"play"}, "Press Play", "The song runs."},
          {S::Press, {"play"}, "Press Play again: it stops", "Two quick presses go back to where you started."},
          {S::Turn, {"encT"}, "Turn the left dial, the one that clicks", "One beat a click through the song. The pads show the whole song meanwhile.", 0, 4},
          {S::HoldTurn, {"shift", "encT"}, "Hold Shift and turn the same dial", "With Shift it sets the tempo."}}},
      {"ask", "Ask any button", User, 0, None, {
          {S::HoldAny, {"user"}, "Hold User and press any other button", "It only explains itself on the display. Nothing else happens, so you can try them all."}}},
      {"mem0", "From memory: first steps", Lock, 0, Note, {
          {S::Press, {"octup"}, "Play one octave higher", "No lights this time. They come after a moment if you need them."},
          {S::Hold, {"select"}, "Look at the map of all pages", "You did this in Find your way."},
          {S::Hold, {"vol"}, "Look at the levels without staying there", "Hold, look, let go."},
          {S::Press, {"octdn"}, "And back down an octave", "Done: you can find everything now."}}, true},
      // ---- Sound
      {"dials", "Turn a sound", pic::Device, 1, pic::Device, {
          {S::Turn, {"enc0"}, "Turn the first dial over the display", "The pads draw its curve while you turn. The display shows eight dials at a time.", 0, 6},
          {S::HoldTurn, {"shift", "enc0"}, "Hold Shift and turn it again", "Ten times finer."},
          {S::Press, {"undo"}, "Press Undo: the sound is as it was", "One turn is one step back."}}},
      {"browse", "Try other sounds", Browse, 1, pic::Device, {
          {S::Press, {"browse"}, "Press Browse", "The presets of this instrument. Play the pads meanwhile and hear each one."},
          {S::Press, {"browse"}, "Press Browse again: back", "Select would keep the one you hear."}}},
      {"mixer", "Levels with a finger", Vol, 1, Vol, {
          {S::Pads, {}, "Press a height in one of the columns", "A column is a track. Its level glides to where you press.", kHeights, 1},
          {S::Press, {"undo"}, "Press Undo: the level is back", "Undo works for everything you do on the Push."},
          {S::Press, {"vol"}, "Press Volume: close the Mixer", ""}}},
      {"mute", "Mute and Solo", Mute, 1, None, {
          {S::Press, {"mute"}, "Press Mute", "Now the upper row of buttons mutes tracks."},
          {S::Press, {"up0"}, "Press the first button above the pads", "The first track is silent. Its picture runs over the pads."},
          {S::Press, {"up0"}, "Press it again: the track is back", ""},
          {S::Press, {"mute"}, "Press Mute: the row arms tracks again", "Solo works the same way."}}},
      {"key", "Key and scale", Scales, 1, None, {
          {S::Press, {"scales"}, "Press Scales", "The first two dials choose the key and the scale. The pads change with them."},
          {S::Press, {"scales"}, "Press Scales again: back", ""},
          {S::Hold, {"scales"}, "Or hold it, look, and let go", "Good for a quick change while you play."}}},
      // ---- Rhythm
      {"click", "The click", Metro, 2, None, {
          {S::Press, {"metro"}, "Press Metronome", "It clicks when the song runs."},
          {S::HoldTurn, {"metro", "encT"}, "Hold it and turn the left dial", "How loud it clicks. The left dial does another job with many buttons held."},
          {S::Press, {"metro"}, "Press Metronome: off", ""}}},
      {"repeat", "Repeat", Repeat, 2, Note, {
          {S::Press, {"repeat"}, "Press Repeat", "The arpeggiator is on, and its dials are on the display."},
          {S::PadHold, {}, "Hold a pad, or a few together", "Each note lights as it is played.", kAll},
          {S::Press, {"sc41"}, "Press 1/8 in the right column", "The right column is the speed."},
          {S::Press, {"repeat"}, "Press Repeat: off", "Hold it instead of a tap to only change its settings."}}},
      {"accent", "Accent", Accent, 2, None, {
          {S::Press, {"accent"}, "Press Accent", "Every pad you hit plays at full strength now."},
          {S::Press, {"accent"}, "Press Accent: off", ""}}},
      {"drums", "Drums and steps", Drum, 2, Drum, {
          {S::Pads, {}, "Play the drums in the lower left corner", "Each sound has its colour. The last one you hit is the chosen one.", kKit, 2},
          {S::Pads, {}, "Press pads in the lower right corner", "The chosen drum in sixteen strengths, soft to loud.", kStrengths, 3},
          {S::Pads, {}, "Press a step in the four upper rows", "One pad is a sixteenth note. Press it again and it is gone.", kTop4, 1},
          {S::PadTurn, {"enc0"}, "Hold a step and turn the first dial", "How strong this one step is. Dial 2: how long, dial 3: earlier or later.", kTop4}}},
      {"record", "Record", Rec, 2, None, {
          {S::Press, {"rec"}, "Press Record", "4 3 2 1 runs over the pads when the count-in is on. Then play something."},
          {S::Press, {"play"}, "Press Play: stop", ""},
          {S::Press, {"undo"}, "Press Undo: the take is gone", "Or keep it, then skip this step."}}},
      {"mem2", "From memory: rhythm", Lock, 2, Note, {
          {S::Press, {"repeat"}, "Switch the arpeggiator on", "No lights this time."},
          {S::Press, {"repeat"}, "And off", ""},
          {S::HoldTurn, {"metro", "encT"}, "Make the click louder or softer", "Hold something, turn the left dial."}}, true},
      // ---- Fix and shape
      {"undo", "Go back in time", Undo, 3, None, {
          {S::Hold, {"undo"}, "Hold Undo and look at the pads", "Your history: one pad is one step."},
          {S::HoldTurn, {"undo", "encT"}, "Hold Undo and turn the left dial left, then right", "You walk back and forward through all you did."}}},
      {"delete", "Delete", Delete, 3, None, {
          {S::Hold, {"delete"}, "Hold Delete, look, and let go", "What can go turns red. A press on something red deletes it. If you only let go, nothing happens."}}},
      {"copy", "How many copies", Dup, 3, None, {
          {S::HoldTurn, {"dup", "encT"}, "Hold Duplicate and turn the left dial, then let go", "The number on the pads is how many copies you get."},
          {S::Press, {"undo"}, "Press Undo: the copies are gone", ""}}},
      {"loop", "Loop a few bars", Loop, 3, None, {
          {S::HoldPad, {"shift", "play"}, "Hold Shift and Play, press the first bar", "One pad is one bar of the song. Hold the first bar and press the last one for a longer loop.", kAll}}},
      {"second", "Second jobs", Lock, 3, None, {
          {S::Hold, {"shift"}, "Hold Shift and look at the buttons", "Only the ones with a second job stay lit."},
          {S::Hold, {"clip"}, "Hold Clip", "The notes of your clip run over the pads."}}},
      // ---- Chords and melody
      {"chords", "Chord Match", Chord, 4, Note, {
          {S::Press, {"shift", "note"}, "Hold Shift and press Note", "Chords in the two upper rows, a melody below."},
          {S::Pads, {}, "Play three chords in the two upper rows", "The ones that breathe go well after the chord you played.", kTop2, 3},
          {S::Pads, {}, "Play the melody below", "The bright columns always fit the chord. The ones between are steps on the way.", kLow5, 5}}},
      {"colour", "Colour a chord", Chord, 4, Chord, {
          {S::Pads, {}, "Play a chord, then press pads of the white row", "Bass, 7, 9, Sus, two inversions, Strum. The chord you hold changes at once.", kTools, 2},
          {S::Turn, {"enc0"}, "Turn the first dial: Spice", "From plain to rich. Dial 2: how wide, 3: strum, 4: bass.", 0, 8}}},
      {"hands", "Hands free", Lock, 4, Chord, {
          {S::Pads, {}, "Press the yellow pad: Hold", "The next chord goes on when you let go, so both hands play the melody.", kHoldPad, 1},
          {S::Pads, {}, "Play a chord and let go", "", kTop2, 1},
          {S::Strip, {"strip"}, "Slide a finger over the touch strip", "You strum the chord like a guitar."},
          {S::Pads, {}, "Press the yellow pad: it stops", "", kHoldPad, 1}}},
      {"prog", "Chords that play themselves", Session, 4, Chord, {
          {S::PadPads, {}, "Hold the yellow pad, tap four chords, let go", "They play one after the other, a bar each. The next one blinks before it comes.", kTop2, 4, 47},
          {S::Pads, {}, "Play a melody over them", "The bright columns move with every chord.", kLow5, 5},
          {S::Pads, {}, "Press the yellow pad: they stop", "Hold it a moment without a chord and Fortuan picks four for you.", kHoldPad, 1}}},
      // ---- Live
      {"parts", "Play your parts", Session, 5, None, {
          {S::Press, {"session"}, "Press Session: Live", "Every row is a track, every column a part of your song."},
          {S::Press, {"up1"}, "Press the second button above the pads", "That part waits for the bar, then it takes over."},
          {S::Hold, {"session"}, "Hold Session: the song as a map", "Press a part there to go to it."}}},
      {"keep", "Keep a track going", Lock, 5, Session, {
          {S::Press, {"sc43"}, "Press the first button of the right column", "This track stays in its part while the others go on."},
          {S::Press, {"sc43"}, "Press it again: it goes with the others", ""}}},
      {"livedials", "Your dials in Live", pic::Device, 5, Session, {
          {S::Turn, {"enc0"}, "Turn the first dial", "It moves what you chose for this part. You choose it in this window under Live setup.", 0, 4}}},
      // ---- Make it yours
      {"light", "Light check", Accent, 6, None, {
          {S::Light, {}, "Two pads light: press the brighter one", "About a minute. Then Fortuan knows how many steps of brightness you can see on your Push."}}}};
  return L;
}

const Lesson* lessonFor(const std::string& id) {
  const std::string c = id.rfind("pad", 0) == 0 ? "" : id;
  for (auto& l : lessons()) {
    if (l.recall) continue;
    if (c.empty()) return &l;  // a pad: play them
    for (auto& s : l.steps) for (auto& i : s.ids) if (i == c && c != "shift" && c != "undo") return &l;
  }
  for (auto& l : lessons()) if (l.id == (c == "shift" ? std::string("second") : c)) return &l;
  return nullptr;
}

PushLearn::PushLearn(Hub& hub) : fHub(hub) {
  if (auto* p = hub.prefs())
    if (const frame::Json j = p->get("midi.pushLearn"); j.type == frame::Json::Arr)
      for (auto& x : j.a) if (x.type == frame::Json::Str) fDone.insert(x.s);
}
PushLearn::~PushLearn() {
  onChange = nullptr;
  stop();
}

void PushLearn::hook(bool on) {
  Push1* p = fHub.push();
  if (!on) {
    if (fP && fP == p) {
      fP->onButton = nullptr;
      fP->onTurn = nullptr;
      fP->onPad = nullptr;
      fP->onStrip = nullptr;
      fP->setHint({}, 0);
      fP->teach("");
    }
    fP = nullptr;
    return;
  }
  fP = p;
  if (!p) return;
  p->onButton = [this](int cc, bool down) { button(cc, down); };
  p->onTurn = [this](int cc) { turn(cc); };
  p->onPad = [this](int i, bool down) { pad(i, down); };
  p->onStrip = [this] { if (const LearnStep* s = now(); s && s->act == LearnStep::Strip && !right() && !showing() && ++fTurns >= 4) ok(); };
}

bool PushLearn::start(const std::string& id) {
  const Lesson* l = nullptr;
  for (auto& x : lessons()) if (id == x.id) l = &x;
  if (!l || !fHub.push()) return false;
  stop();
  fL = l;
  if (l->at != pic::None && fHub.push()->pageNow() != l->at) fHub.push()->goPage(l->at);
  hook(true);
  fDown.clear();
  enter(0);
  return true;
}
void PushLearn::stop() {
  if (!fL) return;
  if (fP && fP == fHub.push() && fP->lightCheck().on()) fP->stopLightCheck();
  hook(false);
  fL = nullptr;
  fPlay.clear();
  fDoneT = fHoldT = -1;
  if (onChange) onChange();
}
void PushLearn::pushChanged() {
  if (fL && fP != fHub.push()) { fP = nullptr; stop(); }
}

void PushLearn::enter(int k) {
  fStep = std::max(0, k);
  fTurns = 0;
  fSeen.clear();
  fReady = fCheered = fLit = false;
  fHoldT = fDoneT = -1;
  fStepT = fHub.now();
  fPlay.clear();
  if (fL && finished()) {
    fDone.insert(fL->id);
    if (auto* p = fHub.prefs()) {
      frame::Json j = frame::Json::array();
      for (auto& d : fDone) j.push(d);
      p->set("midi.pushLearn", j);
    }
  }
  if (const LearnStep* s = now(); s && s->act == LearnStep::Light && fP) fP->startLightCheck();
  hint();
  if (onChange) onChange();
  ask();
}

int PushLearn::ccOf(size_t i) const {
  const LearnStep* s = now();
  const PushControl* c = s && i < s->ids.size() ? pushControl(s->ids[i]) : nullptr;
  return c ? c->num : -1;
}
bool PushLearn::holds(size_t i) const { return fDown.count(ccOf(i)) > 0; }

int PushLearn::count() const {
  const LearnStep* s = now();
  if (!s) return 0;
  return s->act == LearnStep::Turn ? std::min(s->n, fTurns) : std::min(s->n, (int)fSeen.size());
}
bool PushLearn::lights() const { return fL && (!fL->recall || fLit || (fStepT >= 0 && fHub.now() - fStepT >= kRecallSec)); }

std::vector<std::string> PushLearn::marks() const {
  const LearnStep* s = now();
  if (!s || right() || !lights()) return {};
  std::vector<std::string> r = s->ids;
  if (s->act == LearnStep::HoldPad && s->ids.size() == 2 && holds(0) && holds(1)) r.clear();
  if (s->act == LearnStep::Press && s->ids.size() == 2 && holds(0)) r = {s->ids[1]};
  if (s->act == LearnStep::HoldTurn && holds(0)) r = {s->ids[1]};
  return r;
}

void PushLearn::hint() {
  if (!fP) return;
  const LearnStep* s = now();
  if (!s) { fP->setHint({}, 0); fP->teach(finished() ? "Lesson done. More in the Push window" : ""); return; }
  fP->teach(std::to_string(fStep + 1) + "/" + std::to_string(fL->steps.size()) + "  " + s->say);
  std::vector<int> b;
  uint64_t pads = 0;
  if (!right() && !showing() && lights()) {
    for (const std::string& id : marks()) if (const PushControl* c = pushControl(id); c && c->kind == PushControl::Button) b.push_back(c->num);
    const bool held = s->act != LearnStep::HoldPad || (holds(0) && (s->ids.size() < 2 || holds(1)));
    if (s->pads && s->pads != kAll && held) pads = s->pads;
    if (s->act == LearnStep::PadPads && s->first >= 0 && !fPads.count(s->first)) pads = uint64_t(1) << s->first;
    for (int i : fSeen) pads &= ~(uint64_t(1) << i);
  }
  fP->setHint(b, pads);
}

void PushLearn::ok() {
  if (right()) return;
  fDoneT = fHub.now();
  fCheered = false;
  hint();
  if (onChange) onChange();
  ask();
}

void PushLearn::button(int cc, bool down) {
  if (showing()) return;
  if (down) fDown.insert(cc); else fDown.erase(cc);
  const LearnStep* s = now();
  if (!s || right()) return;
  const int a = ccOf(0), b = ccOf(1);
  switch (s->act) {
    case LearnStep::Press:
      if (s->ids.size() == 1 ? !down && cc == a && fReady : !down && cc == b && fReady) ok();
      else if (down && cc == (s->ids.size() == 1 ? a : b) && (s->ids.size() == 1 || holds(0))) fReady = true;
      break;
    case LearnStep::Hold:
      if (cc != a) break;
      if (down) fHoldT = fHub.now();
      else { if (fHoldT >= 0 && fHub.now() - fHoldT >= kHoldSec - .02) ok(); fHoldT = -1; }
      break;
    case LearnStep::HoldTurn:
      if (cc == a && !down) { if (fReady) ok(); else fTurns = 0; }
      break;
    case LearnStep::HoldPad:
      if (!down && fReady && (cc == a || cc == b)) ok();
      break;
    case LearnStep::HoldAny:
      if (down && cc != a && holds(0)) fReady = true;
      if (!down && cc == a && fReady) ok();
      break;
    default: break;
  }
  if (!right()) hint();
  if (onChange) onChange();
  ask();
}

void PushLearn::turn(int cc) {
  if (showing()) return;
  const LearnStep* s = now();
  if (!s || right()) return;
  const bool mine = !s->ids.empty() && cc == ccOf(s->ids.size() - 1);
  if (!mine) return;
  ++fTurns;
  if (s->act == LearnStep::Turn && fTurns >= s->n) ok();
  else if (s->act == LearnStep::HoldTurn && holds(0) && fTurns >= 2) fReady = true;
  else if (s->act == LearnStep::PadTurn && fTurns >= 2) for (int i : fPads) if (s->pads >> i & 1) { ok(); break; }
  if (onChange) onChange();
}

void PushLearn::pad(int i, bool down) {
  if (showing()) return;
  if (down) fPads.insert(i); else fPads.erase(i);
  const LearnStep* s = now();
  if (!s || right()) return;
  const bool mine = s->pads >> i & 1;
  switch (s->act) {
    case LearnStep::Pads:
      if (!down && mine) { fSeen.insert(i); if ((int)fSeen.size() >= s->n) ok(); }
      break;
    case LearnStep::PadHold:
      if (down && mine && fHoldT < 0) fHoldT = fHub.now();
      if (!down && fPads.empty()) { if (fHoldT >= 0 && fHub.now() - fHoldT >= kHoldSec - .02) ok(); fHoldT = -1; }
      break;
    case LearnStep::HoldPad:
      if (down && mine && holds(0) && (s->ids.size() < 2 || holds(1))) fReady = true;
      break;
    case LearnStep::PadPads:
      if (down && mine && fPads.count(s->first)) fSeen.insert(i);
      if (!down && i == s->first && !fSeen.empty()) ok();
      break;
    default: break;
  }
  if (!right()) hint();
  if (onChange) onChange();
  ask();
}

void PushLearn::skip() { if (fL && !finished()) { if (fP && fP->lightCheck().on()) fP->stopLightCheck(); enter(fStep + 1); } }
void PushLearn::back() { if (fL && fStep > 0) enter(fStep - 1); }
void PushLearn::light() {
  fLit = true;
  hint();
  if (onChange) onChange();
}

void PushLearn::later(double after, std::function<void(Push1&)> f) { fPlay.push_back({fHub.now() + after, std::move(f)}); }

// the same messages a hand would send, so what you see is what will happen
void PushLearn::show() {
  const LearnStep* s = now();
  if (!s || !fP || showing() || right() || s->act == LearnStep::Light) return;
  const int a = ccOf(0), b = ccOf(1);
  auto press = [this](double t, int cc) { later(t, [cc](Push1& p) { p.mirrorButton(cc, true); }); };
  auto let = [this](double t, int cc) { later(t, [cc](Push1& p) { p.mirrorButton(cc, false); }); };
  auto hit = [this](double t, int i) { later(t, [i](Push1& p) { p.mirrorPad(i, true, 90); }); };
  auto off = [this](double t, int i) { later(t, [i](Push1& p) { p.mirrorPad(i, false); }); };
  auto turns = [this](double t, int cc) {
    for (int k = 0; k < 12; k++) later(t + k * .09, [cc, k](Push1& p) { p.mirrorDial(cc, k < 6 ? 1 : -1); });
    return t + 12 * .09;
  };
  std::vector<int> some;  // pads of the step, well apart
  for (int k = 0; k < 64 && (int)some.size() < std::max(1, s->n); k++) {
    const int i = s->pads == kAll ? (k * 9) % 64 : k * 5 % 64;
    if ((s->pads >> i & 1) && std::find(some.begin(), some.end(), i) == some.end()) some.push_back(i);
  }
  double t = .3;
  switch (s->act) {
    case LearnStep::Press:
      if (s->ids.size() == 2) { press(t, a); press(t + .5, b); let(t + .7, b); let(t + 1, a); }
      else { press(t, a); let(t + .2, a); }
      break;
    case LearnStep::Hold: press(t, a); let(t + 2.2, a); break;
    case LearnStep::HoldTurn: press(t, a); let(turns(t + .6, b) + .4, a); break;
    case LearnStep::HoldPad: {
      press(t, a);
      if (b >= 0) press(t + .3, b);
      const int i = some.empty() ? 0 : some[0];
      hit(t + 1.2, i);
      off(t + 1.4, i);
      if (b >= 0) let(t + 2, b);
      let(t + 2.1, a);
      break;
    }
    case LearnStep::HoldAny: {
      const int d = pushControl("quantize")->num;
      press(t, a); press(t + .8, d); let(t + 1, d); let(t + 3, a);
      break;
    }
    case LearnStep::Turn: turns(t, a); break;
    case LearnStep::Pads:
      for (int i : some) { hit(t, i); off(t + .25, i); t += .35; }
      break;
    case LearnStep::PadHold: hit(t, 0); hit(t + .02, 2); off(t + 1.6, 0); off(t + 1.62, 2); break;
    case LearnStep::PadTurn: { const int i = some.empty() ? 56 : some[0]; hit(t, i); off(turns(t + .4, a) + .3, i); break; }
    case LearnStep::PadPads:
      hit(t, s->first);
      for (int i : some) { t += .45; hit(t, i); off(t + .25, i); }
      off(t + .7, s->first);
      break;
    case LearnStep::Strip:
      for (int k = 0; k <= 12; k++) later(t + k * .07, [k](Push1& p) { p.mirrorStrip(-1 + k / 6.f, true); });
      later(t + 1, [](Push1& p) { p.mirrorStrip(0, false); });
      break;
    default: break;
  }
  std::stable_sort(fPlay.begin(), fPlay.end(), [](auto& x, auto& y) { return x.first < y.first; });
  hint();
  if (onChange) onChange();
  ask();
}

void PushLearn::ask() {
  if (!wakeAt || !fL) return;
  double t = -1;
  auto take = [&](double x) { if (t < 0 || x < t) t = x; };
  if (!fPlay.empty()) take(fPlay.front().first);
  if (right()) take(fDoneT + (fCheered ? kNextAt : kCheerAt));
  if (fL->recall && !fLit && now() && !right()) take(fStepT + kRecallSec);
  if (const LearnStep* s = now(); s && s->act == LearnStep::Light && !right()) take(fHub.now() + .2);
  if (t >= 0) wakeAt(t);
}

void PushLearn::tick(double t) {
  if (!fL) return;
  bool ended = false;
  while (!fPlay.empty() && fPlay.front().first <= t + .002) {
    auto f = std::move(fPlay.front().second);
    if (fPlay.size() > 1) { fPlay.erase(fPlay.begin()); if (fP) f(*fP); }
    else { if (fP) f(*fP); fPlay.clear(); ended = true; }  // (while the last one runs it still is the show)
  }
  if (ended) { fDown.clear(); fPads.clear(); hint(); if (onChange) onChange(); }
  if (const LearnStep* s = now(); s && s->act == LearnStep::Light && !right() && fP && !fP->lightCheck().on()) {
    if (fP->lightCheck().round() < LightCheck::kRounds) { stop(); return; }  // a button stopped it
    ok();
  }
  if (fL->recall && !fLit && now() && !right() && t - fStepT >= kRecallSec - .002) light();
  if (right()) {
    if (!fCheered && t >= fDoneT + kCheerAt - .002) { fCheered = true; if (fP) fP->cheer(); }
    if (t >= fDoneT + kNextAt - .002) { enter(fStep + 1); return; }
  }
  ask();
}

const Lesson* PushLearn::next() const {
  for (auto& l : lessons()) if (!done(l.id)) return &l;
  return nullptr;
}
void PushLearn::forget() {
  fDone.clear();
  if (auto* p = fHub.prefs()) p->set("midi.pushLearn", frame::Json::array());
  if (onChange) onChange();
}

}  // namespace fn::ctl
