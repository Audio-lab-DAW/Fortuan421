// Fortuan Native: the ten tutorials Ilja picked on 26 Dec 2026 (Look around, Your first beat, Record your voice or a guitar, Save and
// export a song, Chords that fit, A melody over chords, Synth basics, Effects, From loop to song, Levels, pan, sends and groups).
// Each step says what it checks, its live line, where it happens, how it is done, and what has to be there first.
#include <filesystem>

#include "arrange/sections.h"
#include "devices/dock.h"
#include "devices/panel.h"
#include "files/files.h"
#include "lessons/runner.h"
#include "mixer/mixer.h"
#include "pianoroll/extras.h"
#include "pianoroll/piano_roll.h"
#include "song/arrange_range.h"

namespace fn::lessons {

void addMoreLessons(std::vector<LessonDef>& L) {
  L.insert(L.begin(), {
    {"lm.lookAround", "Look around", 2, "First steps", {
      {"la.play", "Press Play", "Space does it, too. The song starts where the playhead stands."},
      {"la.stop", "Stop it again", "Space again. Stop twice goes back to the start."},
      {"la.notes", "Open a clip's notes", "Double-click a clip of an instrument track. Its notes open."},
      {"la.devices", "Open Devices", "The button on a track shows its instrument and effects."},
      {"la.browser", "Open the Browser", "Instruments, effects, sounds and your files. Drag one onto a track."},
      {"la.mixer", "Open the Mixer", "One channel per track: level, pan, sends and effects."}}},
    {"lm.firstBeat", "Your first beat", 4, "First steps", {
      {"fb.track", "Add a drum track", "Click + Instrument under the tracks and choose Drum kit."},
      {"fb.clip", "Make an empty clip", "Double-click an empty place in the drum track."},
      {"fb.kick", "Put a kick on every beat", "Double-click the clip, then double-click each green place."},
      {"fb.snare", "Snare on beats 2 and 4", "Double-click both green places in the Snare row."},
      {"fb.hats", "Hats between the kicks", "Double-click the green places in the Closed hat row."},
      {"fb.loop", "Loop it and listen", "Click the clip, press {loop.selection} to loop it, then press Play."}}},
    {"lm.recordVoice", "Record your voice or a guitar", 4, "First steps", {
      {"rv.track", "Add an audio track", "Click + Audio under the tracks."},
      {"rv.arm", "Arm it for recording", "Click the round record button on the track. Right-click it to choose the input."},
      {"rv.count", "Turn the count-in on", "Right-click the metronome and set Count-in bars to 1."},
      {"rv.record", "Press Record and sing or play", "Use headphones, so the microphone does not hear the song."},
      {"rv.take", "Stop: there is your take", "Press Record or Space again. The take lies on the track."}}},
    {"lm.saveExport", "Save and export a song", 3, "First steps", {
      {"se.save", "Save the song", "Press {project.save} and give it a name."},
      {"se.open", "Open Export", "Press {file.export}, or File > Export."},
      {"se.preset", "Choose what it is for", "Streaming, Club or Archive sets format and loudness for you."},
      {"se.stems", "One file per track, too", "Turn on Also export stems, for a mix or a remix elsewhere."},
      {"se.write", "Export it", "Click Export… and choose a folder."}}},
    {"lm.chords", "Chords that fit", 4, "Writing", {
      {"ch.row", "Show the chord lane", "View > Chord Lane, or type chord lane into the ? menu."},
      {"ch.four", "Put in four chords", "Right-click the lane and choose Fill from the chord set. A double-click adds single ones."},
      {"ch.track", "Let a track play them", "Right-click the lane: New track that follows > Chords."},
      {"playing", "Press Play and listen", "Change a chord while it plays: the track follows."}}},
    {"lm.melody", "A melody over chords", 4, "Writing", {
      {"me.clip", "Open an empty clip", "Double-click an empty place in an instrument track."},
      {"me.notes", "Draw a short melody", "Double-click to place notes. The green ones fit the chords."},
      {"me.velocity", "Some notes softer", "Drag the marks under the notes up or down."},
      {"me.quantize", "Quantize the timing", "Some notes sit a little off, as if you had played them. Click Quantize."},
      {"playing", "Press Play and listen", "Drag a note up or down while it plays."}}},
    {"lm.synthBasics", "Synth basics", 5, "Sound", {
      {"sy.play", "Play a synth", "Any synth with Cutoff and an envelope, and a few notes in the loop."},
      {"sy.cutoff", "Move Cutoff", "Lower takes the bright part away, higher lets it through.", true, true},
      {"sy.res", "Turn Resonance up", "A peak right at the cutoff. More gives a sharper tone."},
      {"sy.pluck", "Make it a pluck", "Short Decay, no Sustain: every note fades at once."},
      {"sy.pad", "Make it a pad", "Slow Attack, high Sustain, long Release: notes swell and stay."}}},
    {"lm.effects", "Effects: delay, reverb, EQ", 4, "Sound", {
      {"ef.delay", "Add a delay", "Click + Add effect, type delay, press Enter."},
      {"ef.mix", "Turn its Mix up", "Mix is how much of the echo you hear."},
      {"ef.reverb", "Add a reverb behind it", "The same way: + Add effect, type reverb."},
      {"ef.eq", "Cut the lows with an EQ", "Double-click the first point to turn it on, then drag it to 150 Hz."},
      {"ef.hear", "Hear only the difference", "Click Difference on the reverb: only what it adds is heard."}}},
    {"lm.loopToSong", "From loop to song", 5, "Arranging", {
      {"ls.repeat", "Repeat your loop", "Select all clips and press {clip.duplicate} a few times."},
      {"ls.sections", "Mark Intro, Main and End", "Drag along the strip above the tracks, once for each part."},
      {"ls.intro", "Fewer tracks in the first section", "Right-drag over the green clips, then right-click one of them and choose Mute."},
      {"ls.end", "Fewer tracks in the last one", "The same at the end: let parts leave one by one."},
      {"ls.play", "Play it through, loop off", "Turn Loop off and play from the start."}}},
    {"lm.levels", "Levels, pan, sends and groups", 4, "Mixing", {
      {"lv.open", "Open the Mixer", "Every track has a channel, the Master stands apart."},
      {"lv.level", "Pull a channel down 3 dB", "Drag its fader. Turning others down makes room for one."},
      {"lv.pan", "Move it to one side", "Drag Pan. Kick and bass stay in the middle."},
      {"lv.send", "Send it to a reverb", "Drag the send up. Many tracks can share one return."},
      {"lv.group", "Group two tracks", "Shift-click two track names, then press {track.group}."}}},
  });
}

namespace {
using ENote = song::Song::ENote;
ENote note(int p, double s, double l = .25, double v = .85) { ENote n; n.p = p; n.s = s; n.l = l; n.v = v; return n; }
const song::Track& T(Runner& R, int t) { return R.S()->tracks[(size_t)t]; }
bool kit(Runner& R, int t) { return T(R, t).kind == "inst" && song::playsAsKit(R.instOf(t), T(R, t).name); }

// ---- the tracks these tutorials work on: their own, the selected one if it fits, else the first that fits
int pick(Runner& R, const std::string& who, const std::function<bool(int)>& fits) {
  if (const int t = R.own(who); t >= 0) return t;
  const int sel = R.A()->selTrack, n = (int)R.S()->tracks.size();
  if (const auto it = R.note.find("t:" + who); it != R.note.end())  // the one the step before worked on
    if (const int t = R.trackOf(it->second); t >= 0 && fits(t)) return t;
  int got = sel >= 0 && sel < n && fits(sel) ? sel : -1;
  for (int t = 0; got < 0 && t < n; ++t) if (fits(t)) got = t;
  if (got >= 0) R.note["t:" + who] = T(R, got).id;
  return got;
}
int drumTrk(Runner& R) { return pick(R, "drums", [&](int t) { return kit(R, t); }); }
int leadTrk(Runner& R) { return pick(R, "lead", [&](int t) { return T(R, t).kind == "inst" && !kit(R, t) && !has(R.instOf(t), {"kick"}) && !has(T(R, t).name, {"kick", "bass"}) && !R.S()->trackValue(t).get("chf").isObj(); }); }
int voiceTrk(Runner& R) { return pick(R, "voice", [&](int t) { return T(R, t).kind == "audio"; }); }
int synthTrk(Runner& R) {
  return pick(R, "synth", [&](int t) {
    if (T(R, t).kind != "inst") return false;
    const dev::DeviceDef* d = dev::Catalog::get().inst(R.instOf(t));
    for (const char* k : {"cutoff", "res", "a", "d", "s", "r"}) if (!d || !d->param(k)) return false;
    return true;
  });
}
int soundTrk(Runner& R) { return pick(R, "sound", [&](int t) { return (T(R, t).kind == "inst" || T(R, t).kind == "audio") && !T(R, t).clips.empty(); }); }
int mixTrk(Runner& R) {
  auto sounds = [&](int t) { return T(R, t).kind == "inst" || T(R, t).kind == "audio"; };
  const int t = pick(R, "mix", [&](int k) { return sounds(k) && !has(T(R, k).name, {"kick", "bass"}); });
  return t >= 0 ? t : pick(R, "mix", sounds);  // kick and bass alone: then one of them
}

Notes arpeggio() {  // two bars of A minor and F
  Notes L;
  const int a[] = {57, 60, 64, 69, 64, 60, 64, 60}, f[] = {53, 57, 60, 65, 60, 57, 60, 57};
  for (int k = 0; k < 8; ++k) { L.push_back(note(a[k], k * .5, .45)); L.push_back(note(f[k], 4 + k * .5, .45)); }
  std::sort(L.begin(), L.end(), [](auto& x, auto& y) { return x.s < y.s; });
  return L;
}
int addSynth(Runner& R, const std::string& who) { return R.newTrack(who, "keys", "Synth", "#4c8dff", .6, arpeggio(), 8); }

// the view shows this piece of a track
void bring(Runner& R, int t, double a, double b) {
  if (t < 0) return;
  ui::ArrangeScreen* A = R.A();
  A->showRow(t);
  const float w = A->timeline()->bounds().width(), x0 = A->timeline()->xOf(a), x1 = A->timeline()->xOf(b);
  if (w < 50 || (x0 >= 0 && x1 <= w)) return;
  ui::ArrView v = A->view();
  if ((b - a) * v.ppb > w * .8) v.ppb = w * .8 / (b - a);
  v.x0 = std::max(0.0, a - w * .1 / v.ppb);
  A->showView(v);
}
void bringClip(Runner& R, const std::string& id) {
  int t, c;
  if (!id.empty() && R.S()->findClip(id, t, c)) bring(R, t, T(R, t).clips[(size_t)c].start, T(R, t).clips[(size_t)c].start + std::min(16.0, T(R, t).clips[(size_t)c].len));
}

// ---- a clip of the tutorial's own on a track, in the first free place from the loop or the playhead on
double freePlace(Runner& R, int t, double len) {
  double a = R.here().a;
  for (bool moved = true; moved;) {
    moved = false;
    for (auto& c : T(R, t).clips) if (c.start < a + len - 1e-6 && c.start + c.len > a + 1e-6) { a = std::ceil((c.start + c.len) / 4 - 1e-6) * 4; moved = true; }
  }
  return a;
}
std::string newClip(Runner& R, int t) {  // the one made during this tutorial, "" = none yet
  if (t < 0) return "";
  if (auto it = R.note.find("clip"); it != R.note.end()) {
    int ti, ci;
    if (R.S()->findClip(it->second, ti, ci) && ti == t) return it->second;
  }
  for (auto& c : T(R, t).clips) if (c.midi && !R.clips0.count(c.id)) return R.note["clip"] = c.id;
  return "";
}
bool makeClip(Runner& R, int t, double len) {
  if (t < 0) return false;
  if (!newClip(R, t).empty()) return true;
  const std::string id = R.S()->addMidiClip(t, freePlace(R, t, len), len, "Tutorial: add a clip");
  if (id.empty()) return false;
  R.note["clip"] = id;
  R.A()->edited(true);
  bringClip(R, id);
  return true;
}
}  // namespace

Place emptyPlace(Runner& R, int t, double len) {
  Place p;
  if (t < 0) return p;
  const double a = freePlace(R, t, len);
  p = lanePlace(R, a, a + len, 2);
  const SkRect h = headPlace(R, t, -1).r;  // the row beside its header
  const ui::ArrHeaders* H = R.A()->headers();
  const SkRect card = H->card(t), hw = H->winRect();
  if (p.r.isEmpty() || h.isEmpty()) return Place{};
  p.r = SkRect::MakeLTRB(p.r.left(), hw.top() + card.top() * H->winScale(), p.r.right(), hw.top() + card.bottom() * H->winScale());
  p.act = Place::Twice;
  p.ghost = {p.r.makeInset(1, 3)};
  return p;
}
Place needNotes(Runner& R, int t, const std::string& say) {
  for (auto& c : T(R, t).clips)
    if (c.midi && R.S()->clipNotes(c.id).empty()) {
      Notes L;
      for (int k = 0; k < 4; ++k) L.push_back(note(kit(R, t) || has(T(R, t).name, {"kick"}) ? 36 : has(T(R, t).name, {"bass"}) || has(R.instOf(t), {"bass"}) ? 33 : 57 + (k == 1 ? 3 : k == 2 ? 7 : 0), k, .25));
      Place p = notesPlace(R, t, c.id, L);
      if (p.first.empty()) p.first = say;
      return p;
    }
  Place p = emptyPlace(R, t, 4);
  p.first = say;
  return p;
}

namespace {
bool wantNotes(Runner& R, const std::string& clip, const Notes& want) { return !clip.empty() && missing(R, clip, want).empty(); }
bool putNotes(Runner& R, const std::string& clip, const Notes& want) {
  const Notes add = missing(R, clip, want);
  if (clip.empty()) return false;
  if (add.empty()) return true;
  Notes L = R.S()->clipNotes(clip);
  L.insert(L.end(), add.begin(), add.end());
  std::sort(L.begin(), L.end(), [](auto& a, auto& b) { return a.s < b.s; });
  if (!R.S()->setClipNotes(clip, std::move(L), false, "Tutorial: add notes")) return false;
  R.A()->edited(true);
  return true;
}

// ---- drums
int needDrums(Runner& R) { const int t = drumTrk(R); return t >= 0 ? t : R.newTrack("drums", "drums", "Drums", "#ff6b6b", .8, {}, 0); }
std::string drumClip(Runner& R) {
  const int t = drumTrk(R);
  if (t < 0) return "";
  std::string id = newClip(R, t);
  if (id.empty()) if (const song::Clip* c = R.clipOf(t); c && R.i > 1) id = c->id;  // gone on with later: the clip that is there
  return id;
}
Notes beat(int what) {
  Notes L;
  for (int b = 0; b < 4; ++b) {
    if (what == 0) L.push_back(note(36, b, .25, 1));
    if (what == 1 && b % 2) L.push_back(note(38, b, .25, .9));
    if (what == 2) L.push_back(note(42, b + .5, .25, .7));
  }
  return L;
}
Work drumStep(int what) {
  Work w;
  static const char* const name[] = {"kicks", "snares", "hats"};
  w.check = [what](Runner& R) { return wantNotes(R, drumClip(R), beat(what)); };
  w.live = [what](Runner& R) {
    const std::string c = drumClip(R);
    if (c.empty()) return std::string("No drum clip yet. Do it for me adds one.");
    const size_t all = beat(what).size();
    return std::to_string(all - missing(R, c, beat(what)).size()) + " of " + std::to_string(all) + " " + name[what] + " placed";
  };
  w.prepare = [](Runner& R) { const int t = needDrums(R); if (drumClip(R).empty()) makeClip(R, t, 4); };
  w.place = [what](Runner& R) { const std::string c = drumClip(R); return c.empty() ? emptyPlace(R, drumTrk(R), 4) : notesPlace(R, drumTrk(R), c, beat(what)); };
  w.slide = [what](Runner& R) { const std::string c = drumClip(R); return c.empty() ? Slide() : drawSlide(R, c, missing(R, c, beat(what))); };
  w.secs = 1.8;
  w.fix = [what](Runner& R) { return putNotes(R, drumClip(R), beat(what)); };
  w.enter = [](Runner& R) { bringClip(R, drumClip(R)); };
  return w;
}

// ---- several knobs, one after the other
struct Want { const char* key; double lo, hi, to; };
std::string wantPid(Runner& R, int t, int slot, const Want& w) { return slot < 0 ? instPid(R, t, w.key) : fxPid(R, t, slot, w.key); }
bool wantIs(Runner& R, int t, int slot, const Want& w) { const double v = knobReal(R, wantPid(R, t, slot, w)); return v >= w.lo - 1e-6 && v <= w.hi + 1e-6; }
Place wantPlace(Runner& R, int t, int slot, const std::vector<Want>& W, const std::string& goal = "") {
  for (auto& w : W)
    if (!wantIs(R, t, slot, w) || &w == &W.back()) {
      const std::string pid = wantPid(R, t, slot, w);
      const song::Knob k = song::findKnob(song::knobTracks(R.S()->shown(), pid), pid);
      return k ? knobPlace(R, pid, k.norm(w.lo), k.norm(w.hi), k.norm(w.to), goal) : Place{};
    }
  return {};
}
Slide wantSlide(Runner& R, int t, int slot, const std::vector<Want>& W) {
  auto L = std::make_shared<std::vector<Slide>>();
  for (auto& w : W) if (!wantIs(R, t, slot, w)) if (Slide s = turnSlide(R, wantPid(R, t, slot, w), w.to)) L->push_back(s);
  if (L->empty()) return nullptr;
  auto at = std::make_shared<size_t>(0);
  return [L, at](double k) {
    const double n = (double)L->size();
    while (*at < L->size() && k * n >= (double)*at + 1) (*L)[(*at)++](1);
    if (*at < L->size()) (*L)[*at](k * n - (double)*at);
  };
}
bool wantFix(Runner& R, int t, int slot, const std::vector<Want>& W) {
  if (t < 0) return false;
  for (auto& w : W)
    if (!wantIs(R, t, slot, w)) { if (slot < 0) R.setInst(t, w.key, w.to); else R.setFx(t, slot, {{w.key, w.to}}); }
  for (auto& w : W) if (!wantIs(R, t, slot, w)) return false;
  return true;
}
std::string wantLive(Runner& R, int t, int slot, const std::vector<Want>& W) {
  std::string s;
  for (auto& w : W) {
    const std::string pid = wantPid(R, t, slot, w);
    const song::Knob k = song::findKnob(song::knobTracks(R.S()->shown(), pid), pid);
    if (k) s += (s.empty() ? "" : " · ") + k.label + " " + k.text(k.base()) + (wantIs(R, t, slot, w) ? " ✓" : "");
  }
  return s;
}
Work synthStep(std::function<std::vector<Want>(Runner&)> wants, double secs) {
  Work w;
  w.check = [wants](Runner& R) { const int t = synthTrk(R); if (t < 0) return false; for (auto& x : wants(R)) if (!wantIs(R, t, -1, x)) return false; return true; };
  w.live = [wants](Runner& R) { const int t = synthTrk(R); return t < 0 ? std::string("No such synth yet. Do it for me adds one.") : wantLive(R, t, -1, wants(R)); };
  w.prepare = [](Runner& R) { if (synthTrk(R) < 0) addSynth(R, "synth"); };
  w.place = [wants](Runner& R) {
    const int t = synthTrk(R);
    Runner* r = &R;
    return t < 0 ? addTrackPlace(R, false, "First add a synth: + Instrument, then Soft keys", [r] { addSynth(*r, "synth"); }) : wantPlace(R, t, -1, wants(R));
  };
  w.slide = [wants](Runner& R) { const int t = synthTrk(R); return t < 0 ? Slide() : wantSlide(R, t, -1, wants(R)); };
  w.fix = [wants](Runner& R) { return wantFix(R, synthTrk(R), -1, wants(R)); };
  w.secs = secs;
  return w;
}

// ---- effects
int fxSlot(Runner& R, int t, const std::string& type) {
  if (t >= 0) for (size_t i = 0; i < T(R, t).fx.size(); ++i) if (T(R, t).fx[i].type == type) return (int)i;
  return -1;
}
int needSound(Runner& R) { const int t = soundTrk(R); return t >= 0 ? t : addSynth(R, "sound"); }
bool addEffect(Runner& R, int t, const char* type) {
  if (t < 0) return false;
  if (const int s = fxSlot(R, t, type); s >= 0) {
    if (!T(R, t).fx[(size_t)s].on) { R.S()->setFxOn(t, s, true); R.A()->edited(true); }
    return true;
  }
  const dev::DeviceDef* d = dev::Catalog::get().fx(type);
  if (!d) return false;
  R.S()->addFx(t, dev::newFx(*d, "fx" + fm::edits::newId()));
  R.A()->edited(true);
  if (dev::DevicesDock* D = R.app.devicesDock(); D && fxSlot(R, t, type) >= 0) D->showDevice(T(R, t).fx[(size_t)fxSlot(R, t, type)].id);
  return true;
}
Place soundPlace(Runner& R) {
  Runner* r = &R;
  for (int t = 0; t < (int)R.S()->tracks.size(); ++t) if (T(R, t).kind == "inst") return needNotes(R, t, "First give it some notes to play. Do it for me adds them");
  return addTrackPlace(R, false, "First a track with something to hear. Do it for me adds one", [r] { needSound(*r); });
}
Work fxStep(const char* type, const char* what) {
  const std::string ty = type, name = what;
  Work w;
  w.check = [ty](Runner& R) { const int t = soundTrk(R), s = fxSlot(R, t, ty); return s >= 0 && T(R, t).fx[(size_t)s].on; };
  w.live = [ty, name](Runner& R) {
    const int t = soundTrk(R), s = fxSlot(R, t, ty);
    return t < 0 ? std::string("No track with clips yet. Do it for me adds one.") : s < 0 ? "No " + name + " on " + T(R, t).name + " yet" : name + (T(R, t).fx[(size_t)s].on ? " is on ✓" : " is switched off");
  };
  w.prepare = [](Runner& R) { needSound(R); };
  w.place = [ty](Runner& R) {
    const int t = soundTrk(R), s = fxSlot(R, t, ty);
    return t < 0 ? soundPlace(R) : s < 0 ? addFxPlace(R, t, ty.c_str()) : devicePlace(R, t, T(R, t).fx[(size_t)s].id, true);
  };
  w.fix = [ty](Runner& R) { return addEffect(R, needSound(R), ty.c_str()); };
  return w;
}
// the EQ's low cut: its first band that cuts lows. on: is it on, f: where
bool lowCut(Runner& R, bool& on, double& f, int* band = nullptr) {
  const int t = soundTrk(R), s = fxSlot(R, t, "eq");
  if (s < 0) return false;
  const Value B = R.S()->trackValue(t).get("fx").at((size_t)s).get("p").get("bands");
  on = false;
  f = 0;
  for (size_t i = 0; B.isArr() && i < B.size(); ++i) {
    const Value b = B.at(i);
    if (sv(b.get("t")) != "highpass") continue;
    const bool is = !b.get("on").isBool() || b.get("on").boolean();
    if (f == 0 || (is && !on)) { f = b.get("f").num(); on = is; if (band) *band = (int)i; }
  }
  return T(R, t).fx[(size_t)s].on;
}
bool setLowCut(Runner& R, double hz) {
  const int t = soundTrk(R), s = fxSlot(R, t, "eq");
  if (s < 0) return false;
  R.S()->editTrack(t, "Tutorial: cut the lows", [&](Value& tr) {
    const Value F = tr.get("fx");
    std::vector<Value> xs;
    for (size_t i = 0; i < F.size(); ++i) {
      Value f = F.at(i);
      if ((int)i == s) {
        const Value p = f.get("p"), B = p.get("bands");
        std::vector<Value> bs;
        bool done = false;
        for (size_t k = 0; B.isArr() && k < B.size(); ++k) {
          Value b = B.at(k);
          if (!done && sv(b.get("t")) == "highpass") { b = fm::objWith(fm::objWith(b, fm::key("on"), Value::boolean(true)), fm::key("f"), Value::num(hz)); done = true; }
          bs.push_back(b);
        }
        if (!done) {
          fm::ObjBuilder b;
          b.set(fm::key("t"), Value::str("highpass"));
          b.set(fm::key("f"), Value::num(hz));
          b.set(fm::key("q"), Value::num(.7));
          b.set(fm::key("g"), Value::num(0));
          b.set(fm::key("on"), Value::boolean(true));
          b.set(fm::key("sl"), Value::num(24));
          bs.insert(bs.begin(), b.build());
        }
        f = fm::objWith(f, fm::key("p"), fm::objWith(p, fm::key("bands"), fm::makeArr(std::move(bs))));
      }
      xs.push_back(f);
    }
    tr = fm::objWith(tr, fm::key("fx"), fm::makeArr(std::move(xs)));
    return true;
  });
  R.A()->edited(true);
  return true;
}

// ---- chords
struct Chord { int r; const char* q; };
const Chord kFour[] = {{9, "min"}, {5, "maj"}, {0, "maj"}, {7, "maj"}};  // A minor, F, C, G
std::vector<song::Song::LaneChord> fourChords(Runner& R) {  // the lane with the four from the loop or the playhead on
  const double a = R.here().a;
  std::vector<song::Song::LaneChord> L;
  for (auto& c : R.S()->chords()) if (c.b + c.l <= a + 1e-6 || c.b >= a + 16 - 1e-6) L.push_back(c);
  for (int k = 0; k < 4; ++k) { song::Song::LaneChord c; c.b = a + 4 * k; c.l = 4; c.r = kFour[k].r; c.q = kFour[k].q; L.push_back(c); }
  return L;
}
int chordTrk(Runner& R) {
  for (int t = 0; t < (int)R.S()->tracks.size(); ++t) if (const Value v = R.S()->trackValue(t).get("chf"); v.isObj() && !T(R, t).clips.empty()) return t;
  return -1;
}
bool chordRowOn(Runner& R) { const ui::View* v = R.A()->chordRow; return v && !v->hidden(); }

// ---- a melody
Notes melody(Runner& R, const std::string& clip) {
  int t, c;
  if (!R.S()->findClip(clip, t, c)) return {};
  const song::Clip& k = T(R, t).clips[(size_t)c];
  const auto lane = R.S()->chords();
  static const double at[] = {0, .5, 1, 2, 4, 4.5, 5, 6}, len[] = {.45, .45, .9, 1.5, .45, .45, .9, 1.9};
  static const int step[] = {0, 1, 2, 1, 2, 1, 0, 2};
  Notes L;
  for (int i = 0; i < 8; ++i) {
    if (at[i] >= k.len - 1e-6) break;
    int root = 9;
    std::string q = "min";
    for (auto& h : lane) if (k.start + at[i] >= h.b - 1e-6 && k.start + at[i] < h.b + h.l - 1e-6) { root = h.r; q = h.q; }
    const bool minor = q.rfind("min", 0) == 0 || q.rfind("dim", 0) == 0;
    const int third = q.rfind("sus2", 0) == 0 ? 2 : q.rfind("sus", 0) == 0 ? 5 : minor ? 3 : 4;
    const int tone[] = {0, third, q.rfind("dim", 0) == 0 ? 6 : q.rfind("aug", 0) == 0 ? 8 : 7};
    int p = 60 + (root + tone[step[i]]) % 12;
    if (p < 64) p += 12;
    L.push_back(note(p, k.off + at[i], len[i], .8));
  }
  return L;
}
int needLead(Runner& R) { const int t = leadTrk(R); return t >= 0 ? t : R.newTrack("lead", "keys", "Melody", "#ffd23e", .7, {}, 0); }
std::string leadClip(Runner& R) {
  const int t = leadTrk(R);
  std::string id = newClip(R, t);
  if (ui::PianoRoll* P = R.A()->pianoRoll(); id.empty() && P->isOpen() && t >= 0 && P->trackId == T(R, t).id) id = P->clipId;
  if (id.empty() && R.i > 0) if (const song::Clip* c = R.clipOf(t)) id = c->id;
  return id;
}
void openNotes(Runner& R, const std::string& clip) { if (!clip.empty() && !(R.A()->pianoRoll()->isOpen() && R.A()->pianoRoll()->edits(clip))) R.A()->openPianoRoll(clip); }
double offGrid(Runner& R, const std::string& clip) { double m = 0; for (auto& n : R.S()->clipNotes(clip)) m = std::max(m, std::fabs(n.s * 4 - std::round(n.s * 4)) / 4); return m; }
void needMelody(Runner& R) {
  const int t = needLead(R);
  if (leadClip(R).empty()) makeClip(R, t, 8);
  if (R.S()->clipNotes(leadClip(R)).empty()) putNotes(R, leadClip(R), melody(R, leadClip(R)));
}

// ---- from loop to song
double songEnd(Runner& R) { double e = 0; for (auto& t : R.S()->tracks) for (auto& c : t.clips) e = std::max(e, c.start + c.len); return e; }
std::vector<int> soundingIn(Runner& R, double a, double b) {
  std::vector<int> L;
  for (int t = 0; t < (int)R.S()->tracks.size(); ++t)
    for (auto& c : T(R, t).clips) if (!c.mute && c.start < b - 1e-6 && c.start + c.len > a + 1e-6) { L.push_back(t); break; }
  return L;
}
std::vector<song::Section> parts(Runner& R) { std::vector<song::Section> L; for (auto& s : R.S()->sections) if (!s.side) L.push_back(s); return L; }
void needLoopSong(Runner& R) {  // three tracks with something in them, as long as the song
  auto full = [&] { int n = 0; for (auto& t : R.S()->tracks) n += !t.clips.empty(); return n; };
  if (songEnd(R) <= 0) R.addTrack(false);
  if (full() >= 2) return;
  const double end = songEnd(R);
  std::vector<int> made{R.addTrack(true)};
  if (full() < 3) made.push_back(addSynth(R, "synth"));
  for (int t : made)
    for (int k = 0; t >= 0 && k < 6; ++k) {
      double e = 0;
      std::vector<std::string> ids;
      for (auto& c : T(R, t).clips) { e = std::max(e, c.start + c.len); ids.push_back(c.id); }
      if (ids.empty() || e > end - 1e-6 || R.S()->duplicateClips(ids).empty()) break;
    }
  R.A()->edited(true);
}
bool repeatSong(Runner& R) {
  for (int k = 0; k < 6 && songEnd(R) < 48 - 1e-6; ++k) {
    std::vector<std::string> ids;
    for (auto& t : R.S()->tracks) for (auto& c : t.clips) ids.push_back(c.id);
    if (ids.empty() || R.S()->duplicateClips(ids).empty()) return false;
  }
  R.A()->edited(true);
  return songEnd(R) >= 48 - 1e-6;
}
bool threeParts(Runner& R) {
  if (parts(R).size() >= 3) return true;
  if (R.S()->sections.empty()) {
    const double e = std::max(12.0, std::ceil(songEnd(R) / 4 - 1e-6) * 4), q = std::max(4.0, std::floor(e / 16) * 4);
    R.S()->addSection("Intro", 0, q);
    R.S()->addSection("Main", q, e - 2 * q);
    R.S()->addSection("End", e - q, q);
  } else {
    while (parts(R).size() < 3) {
      double e = 0;
      for (auto& s : parts(R)) e = std::max(e, s.start + s.len);
      if (R.S()->addSection(parts(R).size() == 2 ? "End" : "Main", e, 16) < 0) return false;
    }
  }
  R.A()->edited(false);
  return parts(R).size() >= 3;
}
bool thinner(Runner& R, bool first) {  // this end has fewer tracks than the fullest section
  const auto L = parts(R);
  if (L.size() < 2) return false;
  const song::Section& s = first ? L.front() : L.back();
  size_t most = 0;
  for (auto& x : L) most = std::max(most, soundingIn(R, x.start, x.start + x.len).size());
  const size_t n = soundingIn(R, s.start, s.start + s.len).size();
  return n >= 1 && n < most;
}
bool thin(Runner& R, bool first) {
  if (thinner(R, first)) return true;
  const auto L = parts(R);
  if (L.size() < 2) return false;
  const song::Section& s = first ? L.front() : L.back();
  std::vector<int> in = soundingIn(R, s.start, s.start + s.len);
  if (in.size() < 2) return false;
  in.erase(in.begin());  // the first track stays
  song::RangeSel r;
  r.a = s.start;
  r.b = s.start + s.len;
  r.tracks = in;
  R.S()->muteRange(r);
  R.A()->edited(true);
  return thinner(R, first);
}
Work thinStep(bool first) {
  Work w;
  w.check = [first](Runner& R) { return thinner(R, first); };
  w.live = [first](Runner& R) {
    const auto L = parts(R);
    if (L.size() < 2) return std::string("No sections yet. Do it for me adds them.");
    const song::Section& s = first ? L.front() : L.back();
    size_t most = 0;
    for (auto& x : L) most = std::max(most, soundingIn(R, x.start, x.start + x.len).size());
    if (most < 2) return std::string("Only one track plays. Do it for me adds more.");
    return s.name + ": " + std::to_string(soundingIn(R, s.start, s.start + s.len).size()) + " tracks play · fullest section: " + std::to_string(most);
  };
  w.prepare = [](Runner& R) { needLoopSong(R); repeatSong(R); threeParts(R); };
  w.place = [first](Runner& R) {
    const auto L = parts(R);
    if (L.size() < 2) return lanePlace(R, 0, 16, 0);
    const song::Section& s = first ? L.front() : L.back();
    Place p = lanePlace(R, s.start, s.start + s.len, 0);
    bool all = true;
    std::vector<int> in = soundingIn(R, s.start, s.start + s.len);
    for (size_t k = 1; k < in.size(); ++k)
      for (size_t c = 0; c < T(R, in[k]).clips.size(); ++c) {
        const song::Clip& x = T(R, in[k]).clips[c];
        if (x.start < s.start + s.len - 1e-6 && x.start + x.len > s.start + 1e-6) if (const SkRect r = clipPlace(R, in[k], x.id).r; !r.isEmpty()) {
          p.ghost.push_back(r);
          all = all && R.A()->sel.count(x.id);
        }
      }
    if (p.ghost.empty()) return p;
    if (all) { Place one; one.r = p.ghost[0]; one = menuPlace(R, one, {"Mute"}); if (one.act == Place::Right) one.ghost = p.ghost; return one; }
    p.r = p.ghost[0];
    for (auto& g : p.ghost) p.r.join(g);
    p.act = Place::Sweep;
    return p;
  };
  w.fix = [first](Runner& R) { return thin(R, first); };
  w.enter = [first](Runner& R) { if (const auto L = parts(R); L.size() > 1) { const auto& s = first ? L.front() : L.back(); bring(R, 0, s.start, s.start + s.len); } };
  return w;
}

// ---- the Mixer
bool mixerOn(Runner& R) { return R.A()->mixer() && !R.A()->mixer()->hidden(); }
Place mixerFirst(Runner& R) {
  Place p = barPlace(R, "transport.mixer");
  p.first = "First open the Mixer: its button in the transport bar";
  Runner* r = &R;
  p.go = [r] { if (!mixerOn(*r)) r->A()->toggleMixer(); };
  return p;
}
void needTwo(Runner& R) {
  int n = 0;
  for (auto& t : R.S()->tracks) n += t.kind == "inst" || t.kind == "audio";
  if (n < 1) R.addTrack(false);
  if (mixTrk(R) < 0) addSynth(R, "mix");
}
std::string mixPid(Runner& R, const char* key) { const int t = mixTrk(R); return t < 0 ? "" : "t:" + T(R, t).id + ":" + key; }
double dB(double g) { return 20 * std::log10(std::max(1e-6, g)); }
Work mixStep(std::function<bool(Runner&)> check, std::function<std::string(Runner&)> live, std::function<std::string(Runner&)> pid, std::function<double(Runner&)> to, std::string goal) {
  Work w;
  w.check = std::move(check);
  w.live = std::move(live);
  w.prepare = needTwo;
  w.place = [pid, to, goal](Runner& R) {
    if (!mixerOn(R)) return mixerFirst(R);
    const std::string id = pid(R);
    const song::Knob k = id.empty() ? song::Knob() : song::findKnob(song::knobTracks(R.S()->shown(), id), id);
    if (!k) return Place{};
    const Place p = knobPlace(R, id, -1, -1, k.norm(to(R)), goal, true);
    return p.r.isEmpty() ? knobPlace(R, id, -1, -1, k.norm(to(R)), goal) : p;  // a low Mixer shows no sends: the channel beside the devices does
  };
  w.slide = [pid, to](Runner& R) { const std::string id = pid(R); return id.empty() ? Slide() : turnSlide(R, id, to(R)); };
  w.secs = 1.2;
  w.enter = [](Runner& R) { if (mixerOn(R)) R.A()->showInMixer(mixTrk(R)); };
  return w;
}
std::string firstReturn(Runner& R) { for (auto& t : R.S()->tracks) if (t.kind == "return") return t.id; return ""; }
double sendOf(Runner& R, int t, const std::string& ret) { if (t >= 0) for (auto& [id, v] : T(R, t).sends) if (id == ret) return v; return 0; }
double mostSent(Runner& R) { double m = 0; for (auto& t : R.S()->tracks) for (auto& [id, v] : t.sends) m = std::max(m, v); return m; }
std::string needReturn(Runner& R) {
  if (std::string id = firstReturn(R); !id.empty()) return id;
  const dev::DeviceDef* d = dev::Catalog::get().fx("reverb");
  Value fx = d ? dev::newFx(*d, "fx" + fm::edits::newId()) : Value();
  if (d) fx = fm::objWith(fx, fm::key("p"), fm::objWith(fx.get("p"), fm::key("mix"), Value::num(100)));  // a return plays only the effect
  const std::string id = R.S()->addReturn(fx, -1);
  R.A()->edited(true);
  return id;
}

// ---- the Export window
Place exportFirst(Runner& R) {
  Place p = keysPlace(R, SkRect::MakeEmpty(), {"file.export"});
  p.first = "First open Export: " + R.app.frame().cmds.keyText("file.export");
  Runner* r = &R;
  p.go = [r] { if (!exportWindow(*r)) r->app.fileServices().openExport(false); };
  return p;
}
}  // namespace

ui::View* exportWindow(Runner& R, ui::View** go) {
  for (ui::View* l : R.app.ui().layers())
    if (ui::View* v = findView(l, [](ui::View* b) { return b->canFocus() && b->describe() == "Export…"; }); v && findView(l, [](ui::View* b) { return b->describe() == "Streaming"; })) {
      if (go) *go = v;
      return l;
    }
  return nullptr;
}

void addMoreWorks(std::map<std::string, Work>& W) {
  // ---------------------------------------------------------------- Look around
  {
    auto something = [](Runner& R) { bool any = false; for (auto& t : R.S()->tracks) for (auto& c : t.clips) any = any || c.midi; if (!any) R.newTrack("synth", "keys", "Synth", "#4c8dff", .6, arpeggio(), 8); };
    Work w = {};
    w.check = [](Runner& R) { return R.playing(); };
    w.live = [](Runner& R) { return std::string(R.playing() ? "Playing ✓" : "Stopped"); };
    w.prepare = something;
    w.place = [](Runner& R) { return barPlace(R, "transport.play"); };
    w.fix = [](Runner& R) { if (!R.playing()) R.A()->play(R.A()->cursor()); return true; };
    W["la.play"] = w;
    w.check = [](Runner& R) { return !R.playing(); };
    w.prepare = nullptr;
    w.fix = [](Runner& R) { R.A()->stop(); return true; };
    W["la.stop"] = w;
  }
  {
    auto clip = [](Runner& R) {
      const int sel = R.A()->selTrack;
      if (sel >= 0 && sel < (int)R.S()->tracks.size()) if (const song::Clip* c = R.clipOf(sel)) return c->id;
      for (auto& t : R.S()->tracks) for (auto& c : t.clips) if (c.midi) return c.id;
      return std::string();
    };
    Work w;
    w.check = [](Runner& R) { return R.A()->pianoRoll()->isOpen(); };
    w.live = [](Runner& R) { ui::PianoRoll* P = R.A()->pianoRoll(); return P->isOpen() ? std::to_string(P->notes.size()) + " notes in this clip ✓" : std::string("No clip is open"); };
    w.prepare = [clip](Runner& R) { if (clip(R).empty()) R.newTrack("synth", "keys", "Synth", "#4c8dff", .6, arpeggio(), 8); bringClip(R, clip(R)); };
    w.place = [clip](Runner& R) {
      int t, c;
      if (const std::string id = clip(R); !id.empty() && R.S()->findClip(id, t, c)) return R.A()->pianoRoll()->isOpen() ? headPlace(R, t, -1) : clipPlace(R, t, id);
      for (int k = 0; k < (int)R.S()->tracks.size(); ++k) if (T(R, k).kind == "inst") return needNotes(R, k, "No clip with notes yet: double-click here to make one");
      Runner* r = &R;
      return addTrackPlace(R, false, "No clip with notes yet. Do it for me adds one", [r] { r->newTrack("synth", "keys", "Synth", "#4c8dff", .6, arpeggio(), 8); });
    };
    w.fix = [clip](Runner& R) { return R.A()->openPianoRoll(clip(R)); };
    w.enter = [clip](Runner& R) { bringClip(R, clip(R)); };
    w.leave = [](Runner& R) { R.A()->pianoRoll()->close(); };
    W["la.notes"] = w;
  }
  {
    auto on = [](Runner& R) { dev::DevicesDock* D = R.app.devicesDock(); return R.app.devicesOn() && D && !D->hidden() && !D->folded(); };
    Work w;
    w.check = on;
    w.live = [on](Runner& R) { const int t = R.A()->selTrack; return on(R) && t >= 0 && t < (int)R.S()->tracks.size() ? "Devices of " + T(R, t).name + " ✓" : std::string(on(R) ? "Devices are open ✓" : "Devices are closed"); };
    w.place = [on](Runner& R) {
      const int t = std::clamp(R.A()->selTrack, 0, std::max(0, (int)R.S()->tracks.size() - 1));
      if (on(R)) { Place p; p.r = viewRect(R, R.app.devicesDock()); return p; }
      return R.S()->tracks.empty() ? Place{} : headPlace(R, t, 3);
    };
    w.fix = [on](Runner& R) { R.app.showDevices(true); if (R.app.devicesDock()->folded()) R.app.devicesDock()->setFolded(false); return on(R); };
    W["la.devices"] = w;
  }
  {
    Work w;
    w.check = [](Runner& R) { dev::DevicesDock* D = R.app.devicesDock(); return D && D->browserShows(); };
    w.live = [](Runner& R) { return std::string(R.app.devicesDock()->browserShows() ? "The Browser is open ✓" : "The Browser is closed"); };
    w.place = [](Runner& R) { return barPlace(R, "top.samples"); };
    w.fix = [](Runner& R) { if (!R.app.devicesDock()->browserShows()) { R.app.browserRoom(); R.app.devicesDock()->toggleBrowser(); } return true; };
    w.leave = [](Runner& R) { if (R.app.devicesDock()->browserOpen()) R.app.devicesDock()->closeBrowser(); };
    W["la.browser"] = w;
  }
  {
    Work w;
    w.check = mixerOn;
    w.live = [](Runner& R) { return std::string(mixerOn(R) ? "The Mixer is open ✓" : "The Mixer is closed"); };
    w.place = [](Runner& R) { return barPlace(R, "transport.mixer"); };
    w.fix = [](Runner& R) { if (!mixerOn(R)) R.A()->toggleMixer(); return mixerOn(R); };
    W["lv.open"] = w;
    w.leave = [](Runner& R) { if (mixerOn(R)) R.A()->toggleMixer(); };
    W["la.mixer"] = w;
  }

  // ---------------------------------------------------------------- Your first beat
  {
    Work w;
    w.check = [](Runner& R) { return drumTrk(R) >= 0; };
    w.live = [](Runner& R) { const int t = drumTrk(R); return t < 0 ? std::string("No drum track yet") : T(R, t).name + " is a drum kit ✓"; };
    w.place = [](Runner& R) { const int t = drumTrk(R); return t >= 0 ? headPlace(R, t, -1) : addTrackPlace(R, false, "", nullptr, "drums"); };
    w.fix = [](Runner& R) { return needDrums(R) >= 0; };
    W["fb.track"] = w;
    Work c;
    c.check = [](Runner& R) { return !newClip(R, drumTrk(R)).empty(); };
    c.live = [](Runner& R) { return std::string(newClip(R, drumTrk(R)).empty() ? "No new clip yet" : "The clip is there ✓"); };
    c.prepare = [](Runner& R) { needDrums(R); };
    c.place = [](Runner& R) { const int t = drumTrk(R); const std::string id = newClip(R, t); return id.empty() ? emptyPlace(R, t, 4) : clipPlace(R, t, id); };
    c.fix = [](Runner& R) { return makeClip(R, needDrums(R), 4); };
    c.enter = [](Runner& R) { if (const int t = drumTrk(R); t >= 0) { const double a = freePlace(R, t, 4); bring(R, t, a, a + 4); } };
    W["fb.clip"] = c;
    W["fb.kick"] = drumStep(0);
    W["fb.snare"] = drumStep(1);
    W["fb.hats"] = drumStep(2);
    auto span = [](Runner& R, Runner::Span& r) {
      int t, k;
      if (const std::string id = drumClip(R); !id.empty() && R.S()->findClip(id, t, k)) { const song::Clip& x = T(R, t).clips[(size_t)k]; r = {x.start, x.start + x.len, ""}; return true; }
      return false;
    };
    Work l;
    l.check = [span](Runner& R) { Runner::Span r; return R.playing() && span(R, r) && R.S()->loopOn && R.S()->loopA <= r.a + .01 && R.S()->loopB >= r.b - .01 && R.S()->loopB - R.S()->loopA <= std::max(16.0, r.b - r.a) + .01; };
    l.live = [span](Runner& R) { Runner::Span r; return !span(R, r) ? std::string("No drum clip yet. Do it for me adds one.") : std::string(R.loops(r) ? "Looped" : "Not looped yet") + (R.playing() ? " · playing" : " · then press Play"); };
    l.prepare = [](Runner& R) { const int t = needDrums(R); if (drumClip(R).empty()) { makeClip(R, t, 4); for (int k : {0, 1, 2}) putNotes(R, drumClip(R), beat(k)); } };
    l.place = [span](Runner& R) {
      Runner::Span r;
      if (!span(R, r)) return Place{};
      if (R.loops(r)) return barPlace(R, "transport.play");
      int t, k;
      const std::string id = drumClip(R);
      if (!R.S()->findClip(id, t, k)) return Place{};
      Place p = clipPlace(R, t, id);
      p.act = Place::Click;
      const auto sel = R.A()->selected();
      return sel.size() == 1 && sel[0] == id ? keysPlace(R, p.r, {"loop.selection"}) : p;
    };
    l.fix = [span](Runner& R) { Runner::Span r; if (!span(R, r)) return false; R.loopTo(r, true); return R.loops(r); };  // the engine starts a moment later
    l.enter = [](Runner& R) { R.A()->pianoRoll()->close(); bringClip(R, drumClip(R)); };  // the clip lies under it
    W["fb.loop"] = l;
  }

  // ---------------------------------------------------------------- Record your voice or a guitar
  {
    Work w;
    w.check = [](Runner& R) { return voiceTrk(R) >= 0; };
    w.live = [](Runner& R) { const int t = voiceTrk(R); return t < 0 ? std::string("No audio track yet") : T(R, t).name + " is an audio track ✓"; };
    w.place = [](Runner& R) { const int t = voiceTrk(R); return t >= 0 ? headPlace(R, t, -1) : addTrackPlace(R, true, "", nullptr); };
    w.fix = [](Runner& R) { return voiceTrk(R) >= 0 || R.newTrack("voice", "", "Voice", "#4cc9f0", .8, {}, 0) >= 0; };
    auto needVoice = w.fix;
    W["rv.track"] = w;
    auto armed = [](Runner& R) { const int t = voiceTrk(R); return t >= 0 && R.A()->armed(T(R, t).id); };
    Work a;
    a.check = armed;
    a.live = [armed](Runner& R) { const int t = voiceTrk(R); return t < 0 ? std::string("No audio track yet. Do it for me adds one.") : (armed(R) ? "Armed ✓ · Input " : "Not armed · Input ") + R.app.fileServices().trackInput(t); };
    a.prepare = [needVoice](Runner& R) { needVoice(R); };
    a.place = [](Runner& R) { return headPlace(R, voiceTrk(R), 2); };
    a.fix = [needVoice](Runner& R) { needVoice(R); const int t = voiceTrk(R); if (t < 0) return false; R.A()->arm(T(R, t).id, true); return true; };
    W["rv.arm"] = a;
    Work c;
    c.check = [](Runner& R) { return R.app.frame().prefs.flag("midi.countIn"); };
    c.live = [](Runner& R) { return std::string(R.app.frame().prefs.flag("midi.countIn") ? "Count-in is on ✓" : "Count-in is off"); };
    c.place = [](Runner& R) {
      const Place base = barPlace(R, "transport.metronome");
      for (ui::View* l : R.app.ui().layers())
        if (ui::View* v = findView(l, [](ui::View* k) { return k->tip == "Bars of clicks before the song starts"; })) {
          Place p;
          p.r = viewRect(R, v);
          p.around = l->winRect();
          p.r.fLeft += p.r.width() * .62f;
          return p;
        }
      return menuPlace(R, base, {});
    };
    c.fix = [](Runner& R) { R.app.frame().prefs.set("midi.countIn", frame::Json(true)); return true; };
    W["rv.count"] = c;
    auto take = [](Runner& R) { for (auto& t : R.S()->tracks) for (auto& k : t.clips) if (!k.midi && !R.clips0.count(k.id)) return true; return false; };
    Work r;
    r.check = [take](Runner& R) { return R.app.fileServices().recording() || take(R); };
    r.live = [](Runner& R) { return std::string(R.app.fileServices().recording() ? "Recording ✓" : "Not recording"); };
    r.prepare = a.prepare;
    r.place = [](Runner& R) { return barPlace(R, "transport.record"); };
    r.fix = [a](Runner& R) { a.fix(R); if (!R.app.fileServices().recording()) R.app.fileServices().toggleRecord(); return true; };
    r.points = true;
    W["rv.record"] = r;
    Work s = r;
    s.check = [take](Runner& R) { return !R.app.fileServices().recording() && take(R); };
    s.live = [take](Runner& R) { return std::string(R.app.fileServices().recording() ? "Recording. Press Record again to stop" : take(R) ? "The take is on the track ✓" : "No take yet: press Record first"); };
    s.fix = [a](Runner& R) {
      const bool on = R.app.fileServices().recording();
      R.num["stopRecord"] = R.now() + (on ? .5 : 5);  // five seconds, then it stops by itself (Runner::goOn)
      if (!on) { a.fix(R); R.app.fileServices().toggleRecord(); }
      return true;
    };
    s.leave = [](Runner& R) { if (R.num.count("stopRecord") && R.app.fileServices().recording()) R.app.fileServices().toggleRecord(); R.num.erase("stopRecord"); };
    W["rv.take"] = s;
  }

  // ---------------------------------------------------------------- Save and export a song
  {
    Work w;
    w.check = [](Runner& R) { return !R.S()->path.empty() && !R.S()->dirty(); };
    w.live = [](Runner& R) { return R.S()->path.empty() ? std::string("Not saved yet") : R.S()->dirty() ? std::string("Saved before, changed since") : "Saved as " + std::filesystem::path(R.S()->path).filename().string() + " ✓"; };
    w.place = [](Runner& R) { SkRect r = R.A()->tabSignBox(); if (!r.isEmpty()) r.outset(6, 5); return keysPlace(R, r, {"project.save"}); };
    w.fix = [](Runner& R) { R.app.frame().cmds.run("project.save"); return true; };
    w.points = true;
    W["se.save"] = w;
    Work o;
    o.check = [](Runner& R) { return exportWindow(R) != nullptr; };
    o.live = [](Runner& R) { return std::string(exportWindow(R) ? "Export is open ✓" : "Export is closed"); };
    o.place = [](Runner& R) { return keysPlace(R, SkRect::MakeEmpty(), {"file.export"}); };
    o.fix = [](Runner& R) { if (!exportWindow(R)) R.app.fileServices().openExport(false); return exportWindow(R) != nullptr; };
    W["se.open"] = o;
    auto inWindow = [](Runner& R, const std::function<bool(ui::View*)>& is, bool line = false) {
      ui::View* l = exportWindow(R);
      if (!l) return exportFirst(R);
      Place p;
      ui::View* v = findView(l, is);
      intoView(R, v);
      p.r = viewRect(R, v);
      if (line && !p.r.isEmpty()) {  // the whole line of a setting: its switch is at the right end
        for (ui::View* q = v; q && q->winRect().height() < 50; q = q->parent()) p.r = viewRect(R, q);
        p.hold = {p.r.right() - 16, p.r.centerY()};
      }
      if (p.r.isEmpty()) p.r = viewRect(R, l);
      return p;
    };
    auto open = [](Runner& R) { if (!exportWindow(R)) R.app.fileServices().openExport(false); };
    Work c;
    c.check = [](Runner& R) { const std::string p = R.app.frame().prefs.text("export.preset"); return exportWindow(R) && !p.empty() && p != "custom"; };
    c.live = [](Runner& R) { const std::string p = R.app.frame().prefs.text("export.preset"); return p.empty() || p == "custom" ? std::string("Your own choices are set") : "Preset: " + p + (exportWindow(R) ? " ✓" : ""); };
    c.place = [inWindow](Runner& R) { return inWindow(R, [](ui::View* v) { return v->describe() == "Streaming" && v->canFocus(); }); };
    c.prepare = open;
    c.fix = [](Runner& R) { R.app.frame().prefs.set("export.preset", frame::Json("streaming")); return true; };
    W["se.preset"] = c;
    Work s;
    s.check = [](Runner& R) { return R.app.frame().prefs.flag("export.stems"); };
    s.live = [](Runner& R) { return std::string(R.app.frame().prefs.flag("export.stems") ? "Mix and one file per track ✓" : "The mix alone"); };
    s.place = [inWindow](Runner& R) { return inWindow(R, [](ui::View* v) { const ui::Label* l = v->asLabel(); return l && l->text().rfind("Also export stems", 0) == 0; }, true); };
    s.prepare = open;
    s.fix = [](Runner& R) { R.app.frame().prefs.set("export.stems", frame::Json(true)); return true; };
    W["se.stems"] = s;
    Work e;
    e.check = [](Runner& R) { files::Exporter* x = R.app.fileServices().exporter(); return x && !x->busy() && x->ok() && !x->written().empty(); };
    e.live = [](Runner& R) {
      files::Exporter* x = R.app.fileServices().exporter();
      return songEnd(R) <= 0 ? std::string("The song is empty. Do it for me adds a kick.") : !x ? std::string("Nothing exported yet") : x->busy() ? x->status() : x->ok() && !x->written().empty() ? std::to_string(x->written().size()) + (x->written().size() == 1 ? " file written ✓" : " files written ✓") : std::string("Nothing exported yet");
    };
    e.place = [](Runner& R) { ui::View* go = nullptr; if (!exportWindow(R, &go)) return exportFirst(R); Place p; p.r = viewRect(R, go); return p; };
    e.prepare = [open](Runner& R) { if (songEnd(R) <= 0) R.addTrack(false); open(R); };  // an empty song has nothing to export
    e.fix = [](Runner& R) { ui::View* go = nullptr; if (!exportWindow(R, &go)) return false; static_cast<ui::Button*>(go)->onClick(); return true; };
    e.points = true;
    W["se.write"] = e;
  }

  // ---------------------------------------------------------------- Chords that fit
  {
    Work w;
    w.check = chordRowOn;
    w.live = [](Runner& R) { return std::string(chordRowOn(R) ? "The chord lane is shown ✓" : "The chord lane is hidden"); };
    w.place = [](Runner& R) { return chordRowOn(R) ? lanePlace(R, R.here().a, R.here().a + 16, 1) : helpPlace(R, "view.chordLane", "chord lane"); };
    w.fix = [](Runner& R) { if (!chordRowOn(R)) R.A()->pianoRoll()->showChordRow(true); return chordRowOn(R); };
    W["ch.row"] = w;
    auto row = w.fix;
    auto four = [](Runner& R) { std::set<std::pair<int, std::string>> k; const auto L = R.S()->chords(); for (auto& c : L) k.insert({c.r, c.q}); return L.size() >= 4 && k.size() >= 3; };
    auto put = [](Runner& R) { R.S()->setChords(fourChords(R), "Tutorial: four chords"); R.A()->pianoRoll()->chordLaneChanged(); R.A()->edited(true); };
    Work f;
    f.check = four;
    f.live = [](Runner& R) { const size_t n = R.S()->chords().size(); return n >= 4 ? std::to_string(n) + " chords ✓" : std::to_string(n) + " of 4 chords"; };
    f.prepare = [row](Runner& R) { row(R); };
    f.place = [row](Runner& R) {
      const double a = R.here().a;
      if (!chordRowOn(R)) { Place p = lanePlace(R, a, a + 16, 2); p.first = "First show the chord lane: View > Chord Lane"; Runner* r = &R; p.go = [r, row] { row(*r); }; return p; }
      Place p = lanePlace(R, a, a + 16, 1);
      for (int k = 0; k < 4; ++k) {
        bool there = false;
        for (auto& c : R.S()->chords()) there = there || (c.b < a + 4 * k + 4 - 1e-6 && c.b + c.l > a + 4 * k + 1e-6);
        if (const SkRect r = lanePlace(R, a + 4 * k, a + 4 * k + 4, 1).r; !there && !r.isEmpty()) p.ghost.push_back(r.makeInset(1.5f, 1.5f));
      }
      p.act = Place::Click;
      return menuPlace(R, p, {"Chord lane", "Fill from the chord set"});
    };
    f.slide = [](Runner& R) -> Slide {
      const auto all = fourChords(R);
      auto n0 = std::make_shared<int>(0);
      Runner* r = &R;
      const double a = R.here().a;
      return [r, all, n0, a](double x) {
        const int n = std::min(4, (int)std::ceil(x * 4 - 1e-9));
        if (n <= *n0 || !r->S()) return;
        *n0 = n;
        auto L = all;
        L.erase(std::remove_if(L.begin(), L.end(), [&](auto& c) { return c.b >= a + 4 * n - 1e-6 && c.b < a + 16 - 1e-6; }), L.end());
        r->S()->setChords(L, "Tutorial: four chords");
        r->A()->edited(false);
      };
    };
    f.secs = 2;
    f.fix = [four, put](Runner& R) { if (!four(R)) put(R); R.A()->pianoRoll()->chordLaneChanged(); R.A()->edited(true); return four(R); };
    f.enter = [](Runner& R) { if (!R.S()->tracks.empty()) bring(R, std::max(0, R.A()->selTrack), R.here().a, R.here().a + 16); };
    W["ch.four"] = f;
    Work t;
    t.check = [](Runner& R) { return chordTrk(R) >= 0; };
    t.live = [](Runner& R) { const int k = chordTrk(R); return k < 0 ? std::string("No track follows the chords yet") : T(R, k).name + " plays the chords ✓"; };
    t.prepare = [row, four, put](Runner& R) { row(R); if (!four(R)) put(R); };
    t.place = [](Runner& R) { const int k = chordTrk(R); if (k >= 0) return headPlace(R, k, -1);
      double end = 0;  // beside the chords the lane has its own menu
      for (auto& c : R.S()->chords()) end = std::max(end, c.b + c.l);
      return chordRowOn(R) ? menuPlace(R, lanePlace(R, end + .5, end + 8, 1), {"Chord lane", "New track that follows", "Chords"}) : helpPlace(R, "view.chordLane", "chord lane"); };
    t.fix = [](Runner& R) {
      if (chordTrk(R) >= 0) return true;
      const int k = R.newTrack("chords", "keys", "Chords", "#c39bff", .6, {}, 0);
      if (k < 0) return false;
      pr::Follow f;
      f.m = "chords";
      f.rh = "qtr";
      f.o = 4;
      R.A()->pianoRoll()->setFollow(k, f, "Tutorial: follow the chords");
      return chordTrk(R) >= 0;
    };
    W["ch.track"] = t;
  }

  // ---------------------------------------------------------------- A melody over chords
  {
    Work w;
    w.check = [](Runner& R) { ui::PianoRoll* P = R.A()->pianoRoll(); const std::string c = leadClip(R); return P->isOpen() && !c.empty() && P->edits(c); };
    w.live = [](Runner& R) { return leadTrk(R) < 0 ? std::string("No instrument track yet. Do it for me adds one.") : std::string(leadClip(R).empty() ? "No new clip yet" : R.A()->pianoRoll()->isOpen() ? "The clip is open ✓" : "Now double-click the clip to open it"); };
    w.prepare = [](Runner& R) { needLead(R); };
    w.place = [](Runner& R) {
      const int t = leadTrk(R);
      Runner* r = &R;
      if (t < 0) return addTrackPlace(R, false, "First add an instrument: + Instrument", [r] { needLead(*r); });
      const std::string c = leadClip(R);
      return c.empty() ? emptyPlace(R, t, 8) : clipPlace(R, t, c);
    };
    w.fix = [](Runner& R) { if (!makeClip(R, needLead(R), 8)) return false; openNotes(R, leadClip(R)); return R.A()->pianoRoll()->isOpen(); };
    w.enter = [](Runner& R) { if (const int t = leadTrk(R); t >= 0) { const double a = freePlace(R, t, 8); bring(R, t, a, a + 8); } };
    W["me.clip"] = w;
    Work n;
    n.check = [](Runner& R) { std::set<int> p; size_t k = 0; for (auto& x : R.S()->clipNotes(leadClip(R))) { p.insert(x.p); ++k; } return k >= 5 && p.size() >= 3; };
    n.live = [](Runner& R) { std::set<int> p; size_t k = 0; for (auto& x : R.S()->clipNotes(leadClip(R))) { p.insert(x.p); ++k; } return std::to_string(k) + " notes on " + std::to_string(p.size()) + " pitches · at least 5 on 3"; };
    n.prepare = [](Runner& R) { const int t = needLead(R); if (leadClip(R).empty()) makeClip(R, t, 8); };
    n.place = [](Runner& R) { const std::string c = leadClip(R); return c.empty() ? Place{} : notesPlace(R, leadTrk(R), c, melody(R, c)); };
    n.slide = [](Runner& R) { const std::string c = leadClip(R); return c.empty() ? Slide() : drawSlide(R, c, missing(R, c, melody(R, c))); };
    n.secs = 2.6;
    n.fix = [](Runner& R) { const std::string c = leadClip(R); return putNotes(R, c, melody(R, c)); };
    W["me.notes"] = n;
    auto spread = [](Runner& R) { double lo = 1, hi = 0; for (auto& x : R.S()->clipNotes(leadClip(R))) { lo = std::min(lo, x.v); hi = std::max(hi, x.v); } return hi - lo; };
    Work v;
    v.check = [spread](Runner& R) { return spread(R) >= .25; };
    v.live = [spread](Runner& R) { return "Softest and loudest are " + fmt("%.0f", std::max(0.0, spread(R)) * 127) + " apart · aim for 32 or more"; };
    v.prepare = needMelody;
    v.place = [](Runner& R) {
      const std::string c = leadClip(R);
      if (c.empty()) return Place{};
      const Notes all = R.S()->clipNotes(c);
      Place p = notesPlace(R, leadTrk(R), c, {}, &all);
      if (!p.first.empty()) return p;
      ui::PianoRoll* P = R.A()->pianoRoll();
      const ui::PrCanvas* C = P->canvas();
      if (!C) return p;
      const SkRect w = C->winRect();
      const float k = C->winScale();
      const std::vector<SkRect> seenNotes = std::move(p.ghost);
      p.ghost.clear();
      p.way.clear();
      p.act = Place::Click;
      auto win = [&](const SkRect& r) { return SkRect::MakeXYWH(w.left() + r.left() * k, w.top() + r.top() * k, r.width() * k, r.height() * k); };
      if (const bool shut = !P->velLane; shut || (!P->laneKey.empty() && P->laneKey != "vel")) {
        p.r = win(shut ? C->velBtn() : C->laneNameRect("vel"));
        p.first = "First show the velocities: click Velocity";
        p.go = [P] { if (!P->velLane) P->velLane = true; if (!P->laneKey.empty()) P->setLane("vel"); P->drawAll(); };
        return p;
      }
      p.r = SkRect::MakeLTRB(w.left() + C->KEYW * k, w.top() + C->gridBottom() * k, w.right(), w.bottom());
      p.act = Place::Drag;
      p.by = {p.r.width() * .3f, p.r.height() * .25f};
      if (!seenNotes.empty()) {  // from the first mark, high, to the last one, low
        float a = 1e9f, z = -1e9f;
        for (auto& g : seenNotes) { a = std::min(a, g.left()); z = std::max(z, g.left()); }
        p.hold = {a + 2, p.r.top() + p.r.height() * .25f};
        p.by = {std::max(4.f, z - a), p.r.height() * .5f};
      }
      return p;
    };
    v.fix = [spread](Runner& R) {
      const std::string c = leadClip(R);
      Notes L = R.S()->clipNotes(c);
      for (size_t i = 0; i < L.size(); ++i) L[i].v = i % 2 ? .5 : .95;
      if (L.size() < 2 || !R.S()->setClipNotes(c, L, false, "Tutorial: softer notes")) return false;
      R.A()->edited(true);
      return spread(R) >= .25;
    };
    W["me.velocity"] = v;
    Work q;
    q.check = [](Runner& R) { const std::string c = leadClip(R); return !c.empty() && !R.S()->clipNotes(c).empty() && offGrid(R, c) < .02; };
    q.live = [](Runner& R) { int n = 0; for (auto& x : R.S()->clipNotes(leadClip(R))) n += std::fabs(x.s * 4 - std::round(x.s * 4)) / 4 >= .02; return n ? std::to_string(n) + (n == 1 ? " note is off the grid" : " notes are off the grid") : std::string("All notes sit on the grid ✓"); };
    q.prepare = needMelody;
    q.enter = [](Runner& R) {  // a tutorial's own clip: a few notes late, so that there is something to quantize
      const std::string c = leadClip(R);
      if (ui::PianoRoll* P = R.A()->pianoRoll(); P->isOpen()) { std::fill(P->sel.begin(), P->sel.end(), 0); P->drawAll(); }  // else only the picked note is quantized
      if (c.empty() || R.clips0.count(c) || R.note["loose"] == c || offGrid(R, c) >= .02) return;
      Notes L = R.S()->clipNotes(c);
      for (size_t i = 1; i < L.size(); i += 2) L[i].s += i % 4 == 1 ? .07 : .05;
      R.note["loose"] = c;
      if (!L.empty() && R.S()->setClipNotes(c, L, false, "Tutorial: a little late")) R.A()->edited(true);
    };
    q.place = [](Runner& R) {
      const std::string c = leadClip(R);
      if (c.empty()) return Place{};
      Place p = notesPlace(R, leadTrk(R), c, {});
      if (!p.first.empty()) return p;
      if (const SkRect r = viewRect(R, findView(R.app.ui().root(), [](ui::View* v) { return v->tip.rfind("Quantize the selected notes, or all", 0) == 0; })); !r.isEmpty()) p.r = r;
      else for (ui::View* l : R.app.ui().layers()) if (const SkRect q = viewRect(R, findView(l, [](ui::View* v) { return v->tip.rfind("Quantize the selected notes, or all", 0) == 0; })); !q.isEmpty()) p.r = q;
      p.act = Place::Click;
      return p;
    };
    q.fix = [](Runner& R) {
      const std::string c = leadClip(R);
      Notes L = R.S()->clipNotes(c);
      if (L.empty()) return false;
      for (auto& n : L) n.s = std::round(n.s * 4) / 4;
      if (offGrid(R, c) >= .02 && !R.S()->setClipNotes(c, L, false, "Tutorial: quantize")) return false;
      R.A()->edited(true);
      return offGrid(R, c) < .02;
    };
    W["me.quantize"] = q;
  }

  // ---------------------------------------------------------------- Synth basics
  {
    auto notes = [](Runner& R) { const int t = synthTrk(R); return t >= 0 && !T(R, t).mute && R.soundsIn(t, R.here()); };
    Work w;
    w.check = [notes](Runner& R) { return R.playing() && notes(R); };
    w.live = [notes](Runner& R) { const int t = synthTrk(R); return t < 0 ? std::string("No synth with Cutoff and an envelope yet. Do it for me adds one.") : !notes(R) ? T(R, t).name + " has no notes here. Do it for me adds some." : T(R, t).name + (R.playing() ? " plays ✓" : " is ready · press Play"); };
    w.place = [](Runner& R) {
      Runner* r = &R;
      return synthTrk(R) < 0 ? addTrackPlace(R, false, "First add a synth: + Instrument, then Soft keys", [r] { addSynth(*r, "synth"); })
             : !R.soundsIn(synthTrk(R), {0, 1e9, ""}) ? needNotes(R, synthTrk(R), "First give it some notes to play. Do it for me adds them") : barPlace(R, "transport.play");
    };
    w.prepare = [notes](Runner& R) {
      if (synthTrk(R) < 0) { addSynth(R, "synth"); return; }
      const int t = synthTrk(R);
      if (T(R, t).mute) R.A()->toggleTrack(t, "mute");
      if (notes(R)) return;
      const Runner::Span h = R.here();
      const std::string id = R.S()->addMidiClip(t, freePlace(R, t, 8), 8, "Tutorial: add a clip");
      if (!id.empty()) R.S()->setClipNotes(id, arpeggio(), false, "Tutorial: add notes");
      R.A()->edited(true);
      if (!notes(R)) for (auto& c : T(R, t).clips) if (c.id == id) R.A()->locate(c.start);
      (void)h;
    };
    w.fix = [notes](Runner& R) { if (!R.playing()) R.A()->play(R.here().a); return synthTrk(R) >= 0; };
    W["sy.play"] = w;
    // away from where it stood when the step began
    auto enter = [](Runner& R) { const int t = synthTrk(R); R.num["cut0"] = t < 0 ? 3000 : knobReal(R, instPid(R, t, "cutoff")); };
    Work c = synthStep([](Runner& R) {
      const double v = R.num.count("cut0") ? R.num["cut0"] : 3000;
      return v > 1200 ? std::vector<Want>{{"cutoff", 60, v / 2, std::min(500.0, v / 3)}} : std::vector<Want>{{"cutoff", std::min(17000.0, v * 2), 18000, std::max(4000.0, v * 3)}};
    }, 1.8);
    c.enter = enter;
    W["sy.cutoff"] = c;
    W["sy.res"] = synthStep([](Runner&) { return std::vector<Want>{{"res", 5, 14, 8}}; }, 1.4);
    W["sy.pluck"] = synthStep([](Runner&) { return std::vector<Want>{{"d", .01, .3, .18}, {"s", 0, .1, 0}}; }, 2.2);
    W["sy.pad"] = synthStep([](Runner&) { return std::vector<Want>{{"a", .2, 2, .4}, {"s", .5, 1, .8}, {"r", .6, 4, 1.2}}; }, 2.8);
  }

  // ---------------------------------------------------------------- Effects
  {
    W["ef.delay"] = fxStep("delay", "Echo delay");
    W["ef.reverb"] = fxStep("reverb", "Space reverb");
    const std::vector<Want> mix = {{"mix", 35, 70, 45}};
    auto slot = [](Runner& R) { return fxSlot(R, soundTrk(R), "delay"); };
    Work w;
    w.check = [mix, slot](Runner& R) { return slot(R) >= 0 && wantIs(R, soundTrk(R), slot(R), mix[0]); };
    w.live = [mix, slot](Runner& R) { return slot(R) < 0 ? std::string("No delay yet. Do it for me adds one.") : wantLive(R, soundTrk(R), slot(R), mix) + " · 35 to 70 %"; };
    w.prepare = [](Runner& R) { addEffect(R, needSound(R), "delay"); };
    w.place = [mix, slot](Runner& R) { const int t = soundTrk(R); return t < 0 ? soundPlace(R) : slot(R) < 0 ? addFxPlace(R, t, "delay") : wantPlace(R, t, slot(R), mix, ""); };
    w.slide = [mix, slot](Runner& R) { return slot(R) < 0 ? Slide() : wantSlide(R, soundTrk(R), slot(R), mix); };
    w.secs = 1.4;
    w.fix = [mix, slot](Runner& R) { return slot(R) >= 0 && wantFix(R, soundTrk(R), slot(R), mix); };
    W["ef.mix"] = w;
    Work e = fxStep("eq", "Pro EQ");
    e.check = [](Runner& R) { bool on; double f; return lowCut(R, on, f) && on && f >= 60 && f <= 400; };
    e.live = [](Runner& R) { bool on; double f; return !lowCut(R, on, f) ? std::string("No Pro EQ on this track yet") : !on ? std::string("Its low cut is off") : "Low cut at " + fmt("%.0f", f) + " Hz · 60 to 400"; };
    e.place = [](Runner& R) {
      const int t = soundTrk(R), s = fxSlot(R, t, "eq");
      if (t < 0) return soundPlace(R);
      if (s < 0) return addFxPlace(R, t, "eq");
      Place p = devicePlace(R, t, T(R, t).fx[(size_t)s].id, false);
      if (!p.first.empty()) return p;
      for (dev::DevicePanel* d : R.app.devicesDock()->chain()->panels())
        if (d->state().id == T(R, t).fx[(size_t)s].id)
          if (auto* v = static_cast<dev::PictureView*>(findView(d, [](ui::View* k) { return k->describe() == "picture eq"; })); v && v->eq()) {
            bool on;
            double f;
            int band = -1;
            if (!lowCut(R, on, f, &band) || band < 0) break;
            const SkRect in = dev::eqmap::inner(v->bounds()), w = v->winRect();
            const float k = v->winScale();
            const SkPoint at = v->eq()->dot(in, d->state(), band);
            p.r = SkRect::MakeXYWH(w.left() + at.x() * k - 9, w.top() + at.y() * k - 9, 18, 18);
            if (!on) { p.act = Place::Twice; return p; }
            p.act = Place::Drag;
            p.hold = {p.r.centerX(), p.r.centerY()};
            p.by = {(dev::eqmap::x(in, 150) - at.x()) * k, 0};
            p.goal = "150 Hz";
          }
      return p;
    };
    e.fix = [](Runner& R) { const int t = needSound(R); if (!addEffect(R, t, "eq")) return false; bool on; double f; return lowCut(R, on, f) && on && f >= 60 && f <= 400 ? true : setLowCut(R, 150); };
    W["ef.eq"] = e;
    auto rev = [](Runner& R) { const int t = soundTrk(R); int s = fxSlot(R, t, "reverb"); if (s < 0) s = fxSlot(R, t, "delay"); return s < 0 ? std::string() : T(R, t).fx[(size_t)s].id; };
    Work h;
    h.check = [](Runner& R) { return R.app.devicesDock()->differs(); };
    h.live = [](Runner& R) { return std::string(R.app.devicesDock()->differs() ? "You hear only the effect ✓" : R.playing() ? "You hear everything" : "Press Play, then Difference"); };
    h.prepare = [rev](Runner& R) { const int t = needSound(R); if (rev(R).empty()) addEffect(R, t, "reverb"); };
    h.place = [rev](Runner& R) {
      const int t = soundTrk(R);
      if (t < 0) return soundPlace(R);
      Place p = devicePlace(R, t, rev(R), false);
      if (!p.first.empty() || rev(R).empty()) return p;
      for (dev::DevicePanel* d : R.app.devicesDock()->chain()->panels())
        if (d->state().id == rev(R))
          if (SkRect r = viewRect(R, findView(d, [](ui::View* v) { return v->tip.find("ifference") != std::string::npos; })); !r.isEmpty()) p.r = r;
      return p;
    };
    h.fix = [rev](Runner& R) {
      const int t = soundTrk(R);
      if (t < 0 || rev(R).empty()) return false;
      R.A()->selectTrack(t);
      if (!R.playing()) R.A()->play(R.here().a);
      if (!R.app.devicesDock()->differs()) R.app.devicesDock()->listenDifference(rev(R));
      return true;
    };
    h.leave = [](Runner& R) { if (dev::DevicesDock* D = R.app.devicesDock(); D->differs()) D->endDifference(); };
    W["ef.hear"] = h;
  }

  // ---------------------------------------------------------------- From loop to song
  {
    Work w;
    w.check = [](Runner& R) { return songEnd(R) >= 48 - 1e-6; };
    w.live = [](Runner& R) { return songEnd(R) <= 0 ? std::string("The song is empty. Do it for me adds a loop.") : "The song is " + fmt("%.0f", std::ceil(songEnd(R) / 4)) + " bars long · at least 12"; };
    w.prepare = needLoopSong;
    w.place = [](Runner& R) {
      Place p;
      for (int t = 0; t < (int)R.S()->tracks.size(); ++t)
        for (auto& c : T(R, t).clips) if (const SkRect r = clipPlace(R, t, c.id).r; !r.isEmpty()) { if (p.r.isEmpty()) p.r = r; else p.r.join(r); }
      return keysPlace(R, p.r, {"edit.selectAll", "clip.duplicate"});
    };
    w.fix = repeatSong;
    W["ls.repeat"] = w;
    Work s;
    s.check = [](Runner& R) { return parts(R).size() >= 3; };
    s.live = [](Runner& R) { std::string n; for (auto& x : parts(R)) n += (n.empty() ? "" : ", ") + x.name; return std::to_string(parts(R).size()) + " of 3 sections" + (n.empty() || n.size() > 40 ? "" : ": " + n); };
    s.prepare = w.prepare;
    s.place = [](Runner& R) {  // the next one goes where none is yet
      for (ui::View* l : R.app.ui().layers())  // its name is asked
        if (ui::View* ok = l->describe() == "tutorial" || l->winId == "tutorial" ? nullptr : findView(l, [](ui::View* v) { return v->describe() == "OK"; })) {
          Place p;
          p.r = viewRect(R, ok);
          p.around = l->winRect();
          p.first = "Give it a name, then press OK";
          return p;
        }
      const auto L = parts(R);
      double a = 0;
      for (auto& x : L) a = std::max(a, x.start + x.len);
      const double e = std::max(48.0, std::ceil(songEnd(R) / 4 - 1e-6) * 4);
      const double b = L.size() >= 2 && e > a + 4 ? e : a + std::max(4.0, L.empty() ? std::floor(e / 16) * 4 : std::floor(e / 8) * 4);
      Place p = lanePlace(R, a, b, 0);
      p.act = Place::Drag;
      p.hold = {p.r.left() + 3, p.r.centerY()};
      p.by = {p.r.width() - 5, 0};
      p.way = "Drag";
      p.ghost = {p.r};
      return p;
    };
    s.fix = threeParts;
    s.enter = [](Runner& R) { if (!R.A()->sectionRowOn) R.A()->setSectionRow(true); if (!R.S()->tracks.empty()) bring(R, 0, 0, std::min(64.0, std::max(16.0, songEnd(R)))); };
    W["ls.sections"] = s;
    W["ls.intro"] = thinStep(true);
    W["ls.end"] = thinStep(false);
    Work l;
    l.check = [](Runner& R) { return R.playing() && !R.S()->loopOn; };
    l.live = [](Runner& R) { return std::string(R.S()->loopOn ? "Loop is on" : "Loop is off ✓") + (R.playing() ? " · playing" : " · press Play"); };
    l.prepare = w.prepare;
    l.place = [](Runner& R) { return barPlace(R, R.S()->loopOn ? "transport.loop" : "transport.play"); };
    l.fix = [](Runner& R) { if (R.S()->loopOn) R.A()->toggleLoop(); R.A()->play(0); return !R.S()->loopOn; };
    W["ls.play"] = l;
  }

  // ---------------------------------------------------------------- Levels, pan, sends and groups
  {
    auto lower3 = [](Runner& R) { const int t = mixTrk(R); return t < 0 ? .5 : R.num["vol0"] * std::pow(10, -3.2 / 20); };
    Work v = mixStep(
        [](Runner& R) { const int t = mixTrk(R); return t >= 0 && R.num.count("vol0") && dB(T(R, t).vol) <= dB(R.num["vol0"]) - 2.5; },
        [](Runner& R) { const int t = mixTrk(R); return t < 0 ? std::string("No track for it yet. Do it for me adds one.") : T(R, t).name + " " + fmt("%.1f", dB(T(R, t).vol)) + " dB · it began at " + fmt("%.1f", dB(R.num["vol0"])); },
        [](Runner& R) { return mixPid(R, "vol"); }, lower3, "3 dB down");
    auto was = [](Runner& R) { const int t = mixTrk(R); if (t >= 0) R.num["vol0"] = T(R, t).vol; else R.num.erase("vol0"); };
    v.enter = [was](Runner& R) { was(R); if (mixerOn(R)) R.A()->showInMixer(mixTrk(R)); };
    v.prepare = [was](Runner& R) { needTwo(R); if (!R.num.count("vol0")) was(R); };
    v.fix = [lower3](Runner& R) { const int t = mixTrk(R); if (t < 0) return false; if (dB(T(R, t).vol) > dB(R.num["vol0"]) - 2.5) R.setVol(t, lower3(R)); return true; };
    W["lv.level"] = v;
    Work p = mixStep(
        [](Runner& R) { const int t = mixTrk(R); return t >= 0 && std::fabs(T(R, t).pan) >= .2; },
        [](Runner& R) { const int t = mixTrk(R); return t < 0 ? std::string("No track for it yet. Do it for me adds one.") : T(R, t).name + (std::fabs(T(R, t).pan) < .005 ? " sits in the middle" : " " + fmt("%.0f", std::fabs(T(R, t).pan) * 100) + (T(R, t).pan < 0 ? " % left" : " % right")) + " · 20 % or more"; },
        [](Runner& R) { return mixPid(R, "pan"); }, [](Runner& R) { const int t = mixTrk(R); return t >= 0 && T(R, t).pan < 0 ? -.4 : .4; }, "");
    p.fix = [](Runner& R) { const int t = mixTrk(R); if (t < 0) return false; if (std::fabs(T(R, t).pan) < .2) { R.S()->setTrackNum(t, "pan", T(R, t).pan < 0 ? -.4 : .4); R.A()->edited(true); } return std::fabs(T(R, t).pan) >= .2; };
    W["lv.pan"] = p;
    Work s = mixStep(
        [](Runner& R) { return mostSent(R) >= .15; },
        [](Runner& R) { return firstReturn(R).empty() ? std::string("No return yet. Do it for me adds one with a reverb.") : "The strongest send is at " + fmt("%.0f", mostSent(R) * 100) + " % · 15 or more"; },
        [](Runner& R) { const std::string id = firstReturn(R); return id.empty() ? std::string() : mixPid(R, ("sd-" + id).c_str()); }, [](Runner&) { return .35; }, "");
    s.prepare = [](Runner& R) { needTwo(R); needReturn(R); };
    auto send = s.place;
    s.place = [send](Runner& R) {
      if (mixerOn(R) && firstReturn(R).empty()) {
        Place q = keysPlace(R, headPlace(R, mixTrk(R), -1).r, {"track.newReturn"});
        for (ui::MixerStrip* m : R.A()->mixer()->strips()) if (m->track() == mixTrk(R)) q.r = viewRect(R, m);
        q.first = "First add a return track: " + R.app.frame().cmds.keyText("track.newReturn");
        Runner* r = &R;
        q.go = [r] { needReturn(*r); };
        return q;
      }
      return send(R);
    };
    s.fix = [](Runner& R) { const int t = mixTrk(R); const std::string id = needReturn(R); if (t < 0 || id.empty()) return false; if (sendOf(R, t, id) < .15) R.S()->setSend(t, id, .35); R.A()->edited(true); return mostSent(R) >= .15; };
    W["lv.send"] = s;
    auto grouped = [](Runner& R) { std::map<std::string, int> n; for (auto& t : R.S()->tracks) if (!t.grp.empty()) ++n[t.grp]; for (auto& [g, k] : n) if (k >= 2) return true; return false; };
    auto pair = [](Runner& R) { std::vector<int> L; for (int t = 0; t < (int)R.S()->tracks.size() && L.size() < 2; ++t) if ((T(R, t).kind == "inst" || T(R, t).kind == "audio") && !T(R, t).group && T(R, t).grp.empty()) L.push_back(t); return L; };
    Work g;
    g.check = grouped;
    g.live = [grouped](Runner& R) { return std::string(grouped(R) ? "Two tracks share a group ✓" : "No group with two tracks yet"); };
    g.prepare = [grouped, pair](Runner& R) {
      needTwo(R);
      if (!grouped(R) && pair(R).size() < 2) R.newTrack("two", "keys", "Synth 2", "#4c8dff", .6, arpeggio(), 8);
    };
    g.place = [pair](Runner& R) {
      Place p;
      if (mixerOn(R)) {  // the Mixer lies over the headers
        p = barPlace(R, "transport.mixer");
        p.first = "First close the Mixer";
        Runner* r = &R;
        p.go = [r] { if (mixerOn(*r)) r->A()->toggleMixer(); };
        return p;
      }
      if (pair(R).size() < 2) { Runner* r = &R; return addTrackPlace(R, false, "First add another track", [r] { needTwo(*r); }); }
      for (int t : pair(R)) if (const SkRect r = headPlace(R, t, -1).r; !r.isEmpty()) { if (p.r.isEmpty()) p.r = r; else p.r.join(r); p.ghost.push_back(r); }
      const auto L = pair(R);
      if (L.size() == 2 && R.A()->trackSel.count(T(R, L[0]).id) && R.A()->trackSel.count(T(R, L[1]).id)) return keysPlace(R, p.r, {"track.group"});
      p.way = "Shift-click";
      return p;
    };
    g.fix = [grouped, pair](Runner& R) { if (grouped(R)) return true; const auto L = pair(R); if (L.size() < 2 || !R.S()->groupTracks(L)) return false; R.A()->edited(true); return grouped(R); };
    W["lv.group"] = g;
  }
}

}  // namespace fn::lessons
