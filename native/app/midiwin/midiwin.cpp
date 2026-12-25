// Fortuan Native (task NGP, worker midiwin): the hub, settings and commands of Capture and Chord Match (see midiwin.h).
#include "midiwin/midiwin.h"
#include "arrange/bar_buttons.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "frame/frame.h"
#include "song/song.h"

namespace fn::midiwin {

struct Hub::Out : PadSink {
  Hub& h;
  explicit Out(Hub& hub) : h(hub) {}
  void pads(const std::array<PadLook, 64>&) override {}
  void note(int half, int pitch, float vel, bool on) override {
    std::string t = half == 0 ? h.cm.topTrack : h.cm.bottomTrack;
    if (t.empty()) t = h.currentTrack();
    if (h.noteOut) h.noteOut(half, t, pitch, vel, on);
    // what Chord Match plays is played: it goes into the capture ring like any other note
    if (on) h.noteOn(t, pitch, vel); else h.noteOff(t, pitch);
  }
};

Hub::Hub() : fOut(std::make_unique<Out>(*this)) {
  clock = [] { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
}

Hub::~Hub() = default;

Hub& hub() {
  static Hub h;
  return h;
}

static song::SigMap barsOf(const NoteSink* k) { return k && k->sigs() ? *k->sigs() : song::SigMap(); }

void Hub::noteOn(const std::string& track, int p, float v, double age) {
  int pass = 0;
  double b = sink ? sink->heard(age, &pass) : NAN;
  if (sink) ring.barSec = barsOf(sink).at(sink->playhead()).barLen() * 60 / std::max(20.0, sink->bpm());  // for the phrases
  ring.noteOn(track, p, v, now() - age, b);
  played.on(p);
  changed();
  if (onNote) onNote(track, p, v, true, b, pass);
}
void Hub::noteOff(const std::string& track, int p, double age) {
  int pass = 0;
  double b = sink ? sink->heard(age, &pass) : NAN;
  double t = now() - age;
  ring.noteOff(track, p, t, b);
  played.off(p);
  ring.prune(t);
  changed();
  if (onNote) onNote(track, p, 0, false, b, pass);
}
void Hub::control(const std::string& track, const std::string& label, int cc, double value) {
  ring.control(track, label, cc, value, now());
  changed();
}

std::string Hub::currentTrack() const {
  if (sink) {
    int i = sink->selectedTrack();
    if (i >= 0 && i < sink->trackCount()) return sink->trackId(i);
  }
  auto t = ring.tracks();
  return t.empty() ? "" : t[0];
}

int Hub::waiting() const {
  int n = (int)ring.phrase(currentTrack(), now()).size();
  return n ? n : (int)ring.phrase("", now()).size();
}

void Hub::forgetNotes(const std::vector<uint64_t>& ids) {
  if (listening()) stopListen();
  ring.forgetNotes(ids);
  changed();
}

// ---- Listen

void Hub::listen(const std::vector<uint64_t>& ids) {
  stopListen();
  std::vector<const PlayedNote*> N;
  for (uint64_t id : ids) if (const PlayedNote* n = ring.note(id)) N.push_back(n);
  if (N.empty()) return;
  std::stable_sort(N.begin(), N.end(), [](const PlayedNote* a, const PlayedNote* b) { return a->t0 < b->t0; });
  double cut = N[0]->t0, end = N[0]->t0;  // cut = the silence left out so far (and the start)
  for (const PlayedNote* n : N) {
    if (n->t0 - end > 1.5) cut += n->t0 - end - 1.5;
    end = std::max(end, n->t1);
    std::string t = n->track;
    if (t.empty() || (sink && sink->indexOf(t) < 0)) t = currentTrack();
    fListen.ev.push_back({n->t0 - cut, n->t0, t, n->p, n->v, true});
    fListen.ev.push_back({std::max(n->t0 + 0.03, n->t1) - cut, n->t1, t, n->p, 0, false});
  }
  std::stable_sort(fListen.ev.begin(), fListen.ev.end(), [](const Listen::Ev& a, const Listen::Ev& b) { return a.t < b.t; });
  fListen.ids = ids;
  fListen.i = 0;
  fListen.t0 = now();
  if (onListen) onListen();
  listenTick();
}

void Hub::stopListen() {
  if (!listening()) return;
  const auto sounding = fListen.sounding;  // what still sounds is let go
  if (listenOut) for (auto& n : sounding) listenOut(n.first, n.second, 0, false);
  fListen = {};
  if (onListen) onListen();
}

double Hub::listenAt() const {
  if (!listening()) return NAN;
  const double t = now() - fListen.t0;
  const Listen::Ev* at = &fListen.ev[0];
  for (const Listen::Ev& e : fListen.ev) { if (e.t > t) break; at = &e; }
  return at->was + std::max(0.0, std::min(t - at->t, 1.5));
}

void Hub::listenTick() {
  if (!listening()) return;
  const double t = now() - fListen.t0;
  while (fListen.i < fListen.ev.size() && fListen.ev[fListen.i].t <= t + 0.002) {
    const Listen::Ev& e = fListen.ev[fListen.i++];
    auto& S = fListen.sounding;
    const auto key = std::make_pair(e.track, e.p);
    auto it = std::find(S.begin(), S.end(), key);
    if (e.on && it == S.end()) S.push_back(key);
    if (!e.on) { if (it == S.end()) continue; S.erase(it); }  // (a repeated key: its first release let go of it)
    if (listenOut) listenOut(e.track, e.p, e.v, e.on);
  }
  if (fListen.i >= fListen.ev.size()) { fListen = {}; if (onListen) onListen(); return; }
  if (listenWake) listenWake(fListen.ev[fListen.i].t - t);
}

std::string Hub::captureNow() {
  std::string tr = currentTrack();
  auto ids = ring.phrase(tr, now());
  if (ids.empty()) ids = ring.phrase("", now());
  if (ids.empty()) return "Nothing played yet. Play something on the keyboard or a MIDI controller, then capture it.";
  return place(ids, ring.set.atPlayhead, tr);
}

// ---- task CPT: the tempo of free playing
Hub::Tempo Hub::tempoOf(const std::vector<uint64_t>& ids) const {
  Tempo T;
  if (ids.empty()) return T;
  T.song = sink ? sink->bpm() : 120;
  T.blank = sink && sink->blank();
  const uint64_t key = *std::min_element(ids.begin(), ids.end());
  Seen& S = fSeen[key];
  if (S.version == version && S.n == ids.size() && S.last == ids.back() && S.song == T.song && S.blank == T.blank && S.on == ring.set.findTempo) return S.t;
  T.free = ring.set.findTempo && sink && ring.playedFree(ids);
  auto it = fBeat.find(key);
  T.pick = it == fBeat.end() ? Beat::Auto : it->second;
  if (T.free) {
    // a song with clips keeps its tempo: only a beat near it fits the song
    const PulseRange r = T.blank ? PulseRange{} : PulseRange{T.song * 0.87, T.song * 1.15, T.song, 0.3};
    T.pulse = ring.pulse(ids, r);
    if (!T.blank && (T.pick == Beat::Half || T.pick == Beat::Double)) T.pick = Beat::Auto;  // the song says which level
    if (T.pick == Beat::Half && T.pulse.bpm / 2 >= 30) T.pulse = T.pulse.scaled(0.5);
    if (T.pick == Beat::Double && T.pulse.bpm * 2 <= 300) T.pulse = T.pulse.scaled(2);
    T.bpm = T.pulse.bpm;
    T.found = T.pulse.found;
    if (T.pick == Beat::AsPlayed) T.pulse.found = false;
  }
  if (fSeen.size() > 64) fSeen.clear();
  Seen& W = fSeen[key];
  W.version = version; W.last = ids.back(); W.n = ids.size(); W.song = T.song; W.blank = T.blank; W.on = ring.set.findTempo; W.t = T;
  return T;
}

void Hub::pickTempo(const std::vector<uint64_t>& ids, Beat b) {
  if (ids.empty()) return;
  const uint64_t key = *std::min_element(ids.begin(), ids.end());
  if (b == Beat::Auto) fBeat.erase(key); else fBeat[key] = b;
  if (fBeat.size() > 256) fBeat.erase(fBeat.begin());  // the oldest notes first
  ++tempoPicks;
  changed();
}

CapturedClip Hub::clipOf(const std::vector<uint64_t>& ids, bool atPlayhead) {
  const Tempo T = tempoOf(ids);
  const bool keep = ring.set.atPlayhead;  // build() reads Place it from the settings
  ring.set.atPlayhead = atPlayhead;
  CapturedClip C = ring.build(ids, T.song, sink ? sink->sigs() : nullptr, T.free ? &T.pulse : nullptr);
  ring.set.atPlayhead = keep;
  if (C.onBeat && T.blank) C.setBpm = std::clamp(std::round(C.played), 20.0, 999.0);
  return C;
}

// what a kept phrase's tempo did, for the message
static std::string tempoSaid(const CapturedClip& C) {
  if (!C.onBeat) return "";
  char b[120];
  if (!std::isnan(C.setBpm)) snprintf(b, sizeof b, " The song now runs at %.0f bpm, the tempo you played.", C.setBpm);
  else snprintf(b, sizeof b, " You played at about %.0f bpm: it is laid onto the song's beat.", C.played);
  return b;
}

std::string Hub::place(const std::vector<uint64_t>& ids, bool atPlayhead, const std::string& playedOn) {
  CapturedClip C = clipOf(ids, atPlayhead);
  if (C.notes.empty()) return "Select a take with notes first.";
  if (!sink || !sink->trackCount()) return "Open a song first: the captured notes go onto one of its tracks.";
  int t = sink->targetFor(C.track.empty() ? playedOn : C.track);
  if (t < 0) return "Add an instrument track first.";
  double start = C.timed ? C.at : barsOf(sink).barAt(sink->playhead());
  if (sink->place(t, start, C).empty()) return "The captured notes could not be placed.";
  ring.markUsed(C.from);
  changed();
  int n = (int)C.notes.size();
  return "Captured " + std::to_string(n) + " note" + (n > 1 ? "s" : "") + " into " + sink->trackName(t) + " at bar " +
         barsOf(sink).bar(start) + (C.timed ? ", exactly where you played them." : ".") + tempoSaid(C);
}

std::string Hub::placeAt(const std::vector<uint64_t>& ids, int track, double beat, const std::string& playedOn) {
  CapturedClip C = clipOf(ids, true);  // the notes keep their timing from the first one; the drop says where
  if (C.notes.empty()) return "Choose some notes first.";
  if (!sink || !sink->trackCount()) return "Open a song first: the captured notes go onto one of its tracks.";
  int t = track >= 0 && track < sink->trackCount() && sink->canHoldNotes(track) ? track : sink->targetFor(C.track.empty() ? playedOn : C.track);
  if (t < 0) return "Add an instrument track first.";
  double start = std::max(0.0, beat);
  if (sink->place(t, start, C).empty()) return "The captured notes could not be placed.";
  ring.markUsed(C.from);
  changed();
  int n = (int)C.notes.size();
  const std::string b = barsOf(sink).barBeat(start);
  return "Dropped " + std::to_string(n) + " note" + (n > 1 ? "s" : "") + " onto " + sink->trackName(t) + " at " + b + "." + tempoSaid(C);
}

void Hub::padDown(int x, int y, float vel) {
  if (cm.isChordPad(x, y)) padSel = cm.chordIndex(x, y);
  cm.press(x, y, vel, fOut.get(), now());
  if (cm.nextDue() >= 0 && wakeIn) wakeIn(cm.nextDue() - now());
  repaintPush();
  cmbChanged();
}
void Hub::strumTick() {
  if (cm.nextDue() < 0) return;
  const double t = now();
  const bool due = cm.nextDue() <= t;
  cm.tick(t, fOut.get());
  if (cm.nextDue() >= 0 && wakeIn) wakeIn(cm.nextDue() - t);
  if (due) { repaintPush(); cmbChanged(); }
}
void Hub::padUp(int x, int y) {
  cm.release(x, y, fOut.get());
  repaintPush();
  cmbChanged();
}
void Hub::turnZone(int dial, int d) {
  cm.turnZone(dial, d, fOut.get(), now());
  if (cm.nextDue() >= 0 && wakeIn) wakeIn(cm.nextDue() - now());
  zonesChanged();
}
void Hub::chordBar(int64_t bar) {
  const int was = cm.cur();
  cm.playBar(bar, fOut.get(), now());
  if (cm.nextDue() >= 0 && wakeIn) wakeIn(cm.nextDue() - now());
  if (cm.cur() != was) cmbChanged();
}
void Hub::strum(int string) { cm.pluck(string, .75f, fOut.get()); }
void Hub::strumEnd() { cm.letRing(fOut.get()); }
void Hub::zonesChanged() {
  if (prefs) {
    frame::Json j = frame::Json::object();
    const ZoneState& z = cm.zone;
    j.set("spice", z.spice).set("width", z.width).set("ms", z.strumMs).set("last", z.lastMs).set("bass", z.bass).set("oct", z.oct);
    prefs->set("cmb.zone", j);
  }
  repaintPush();
  cmbChanged();
}
void Hub::repaintPush() { if (push) cm.paint(*push); }
void Hub::cmbChanged() {
  changed();
  if (onCmbChange) onCmbChange();
  const auto watch = cmbWatch;  // (one may take itself out while it runs)
  for (auto& w : watch) if (w.second) w.second();
}

// ---- settings

namespace {
double quantOf(const std::string& s) { return s == "1/16" ? 0.25 : s == "1/8" ? 0.5 : s == "1/4" ? 1 : 0; }

std::string token(const Chord& c, char job) {
  std::string t = noteName(c.r, false) + chordType(c.q).shown + "@" + std::to_string(std::clamp(c.o, 0, 9));
  if (c.inv >= 0) t += "^" + std::to_string(std::min(c.inv, 9));
  if (job) t += std::string(".") + job;
  return t;
}
}  // namespace

void Hub::saveCmb() {
  if (!prefs) return;
  prefs->set("cmb.hint", frame::Json(cm.hintsOn));
  prefs->set("cmb.set", frame::Json(cm.current().name));
  frame::Json pins = frame::Json::array(), own = frame::Json::array();
  for (int i = (int)cm.own.size(); i < cm.count(); ++i) if (cm.pinned(i)) pins.push(frame::Json(cm.set(i).name));
  for (const ChordSet& s : cm.own) {
    frame::Json o = frame::Json::object();
    std::string ch;
    for (int i = 0; i < kChordPads; ++i) ch += (i ? " " : "") + (s.has[i] ? token(s.ch[i], s.job[i]) : std::string("-"));
    const SetCfg& c = s.cfg;
    o.set("name", s.name).set("pin", s.pin).set("ks", c.ks).set("kr", c.kr).set("rows", c.rows).set("vo", c.vo).set("cs", c.cs)
        .set("fit", c.fit).set("mo", c.mo).set("ms", c.ms).set("sd", c.sd).set("ch", ch);
    if (!s.pads.empty()) {
      frame::Json pads = frame::Json::array();
      for (auto& [n, st] : s.pads) {
        frame::Json q = frame::Json::object();
        q.set("n", n).set("c", (double)(st.color & 0xffffff)).set("own", st.color != 0).set("fx", st.fx).set("b", st.bright);
        pads.push(std::move(q));
      }
      o.set("pads", pads);
    }
    own.push(std::move(o));
  }
  prefs->set("cmb.pins", pins);
  prefs->set("cmb.own", own);
}

void Hub::bind(frame::Prefs& p) {
  prefs = &p;
  p.define("cmb.hint", frame::Json(true));
  p.define("cmb.set", frame::Json(""));
  p.define("cmb.padPage", frame::Json("groups"));  // hold Note on the Push: "groups" or "grid" (everything at once)
  auto apply = [this] {
    ring.set.quant = quantOf(prefs->text("midi.capQuantize"));
    if (!prefs->get("midi.capGap").isNull()) ring.set.gapSec = prefs->number("midi.capGap");
    if (!prefs->get("midi.capLookBack").isNull()) ring.set.lookBackMin = prefs->number("midi.capLookBack");
    if (!prefs->get("midi.capLength").isNull()) ring.set.lengthSec = clampLength(prefs->number("midi.capLength"));
    ring.set.atPlayhead = prefs->text("midi.capPlace") == "playhead";
    ring.set.findTempo = prefs->text("midi.capTempo") != "song";
    const bool autoP = prefs->text("midi.capPhrases") != "gap";
    if (autoP != ring.set.autoPhrases) { ring.set.autoPhrases = autoP; changed(); }
    sound.setLength(ring.set.lengthSec);
  };
  apply();
  p.observe([apply](const std::string& id) { if (id.rfind("midi.cap", 0) == 0) apply(); });
  p.define("cmb.zones", frame::Json(true));  // chords, what changes them, melody; off = the set's own rows
  cm.hintsOn = p.flag("cmb.hint");
  cm.zones = p.flag("cmb.zones");
  if (const frame::Json z = p.get("cmb.zone"); z.type == frame::Json::Obj) {
    cm.zone.spice = std::clamp((int)z.getNum("spice", 0), 0, 3);
    cm.zone.width = std::clamp((int)z.getNum("width", 0), 0, 3);
    cm.zone.strumMs = std::clamp((int)z.getNum("ms", 0), 0, 120);
    cm.zone.lastMs = std::clamp((int)z.getNum("last", 40), 10, 120);
    cm.zone.bass = std::clamp((int)z.getNum("bass", 0), 0, 2);
    cm.zone.oct = std::clamp((int)z.getNum("oct", 0), -2, 2);
  }
  p.observe([this](const std::string& id) {  // changed in Settings > Chord sets
    if (id == "cmb.hint" && cm.hintsOn != prefs->flag("cmb.hint")) { cm.hintsOn = prefs->flag("cmb.hint"); cmbChanged(); repaintPush(); }
    if (id == "cmb.padPage") repaintPush();
    if (id == "cmb.zones" && cm.zones != prefs->flag("cmb.zones")) { cm.silence(fOut.get()); cm.zones = prefs->flag("cmb.zones"); cmbChanged(); repaintPush(); }
  });
  addChordSetsPage(this);
  // your own sets (copy-on-edit), then pins of built-ins, then the set in use
  frame::Json own = p.get("cmb.own");
  if (own.type == frame::Json::Arr && !own.a.empty()) {
    std::vector<ChordSet> sets;
    for (const frame::Json& o : own.a) {
      ChordSet s;
      s.name = o.get("name");
      s.pin = o.find("pin") && o.find("pin")->boolean();
      s.cfg.ks = o.get("ks");
      s.cfg.kr = (int)o.getNum("kr");
      s.cfg.rows = (int)o.getNum("rows", 2);
      s.cfg.vo = o.get("vo", "close");
      s.cfg.cs = (int)o.getNum("cs");
      s.cfg.fit = o.get("fit", "chord");
      s.cfg.mo = (int)o.getNum("mo");
      s.cfg.ms = (int)o.getNum("ms", 40);
      s.cfg.sd = o.get("sd", "up");
      if (const frame::Json* ps = o.find("pads"))
        for (const frame::Json& q : ps->a) {
          PadStyle st;
          if (q.find("own") && q.find("own")->boolean()) st.color = 0xff000000u | (SkColor)q.getNum("c");
          st.fx = std::clamp((int)q.getNum("fx"), 0, (int)padEffects().size() - 1);
          st.bright = std::clamp((int)q.getNum("b"), 0, 2);
          const int n = (int)q.getNum("n", -1);
          if (n >= 0 && n < 64 && !st.plain()) s.pads[n] = st;
        }
      std::string ch = o.get("ch"), tok;
      int i = 0;
      for (size_t k = 0; k <= ch.size() && i < kChordPads; ++k) {
        if (k == ch.size() || ch[k] == ' ') {
          if (!tok.empty()) {
            Chord c;
            char jb = 0;
            if (tok != "-" && parseChordToken(tok, &c, &jb)) { s.has[i] = true; s.ch[i] = c; s.job[i] = jb; }
            ++i;
          }
          tok.clear();
        } else tok += ch[k];
      }
      sets.push_back(s);
    }
    cm.own = sets;
  }
  frame::Json pins = p.get("cmb.pins");
  for (const frame::Json& n : pins.a)
    for (int i = (int)cm.own.size(); i < cm.count(); ++i) if (cm.set(i).name == n.str()) cm.setPin(i, true);
  std::string cur = p.text("cmb.set");
  for (int i = 0; i < cm.count(); ++i) if (cm.set(i).name == cur) { cm.load(i); break; }
  cm.recent.clear();
}

// ---- commands

void registerCommands(frame::Registry& r, ui::Window& w, Hub& h) {
  ui::Window* win = &w;
  Hub* hp = &h;
  auto mid = [win] { return SkPoint{std::max(20.f, win->size().width() / 2 - 300), 70}; };
  r.add({"transport.capture", "Capture what you just played", "Transport", "capture midi retro phrase take record",
         Key::C, kPrimary | kShift, [win, hp] { win->notify(hp->captureNow(), 1); }, nullptr, nullptr});
  r.add({"capture.window", "Open the capture panel", "Transport", "capture window lanes timeline keep", Key::Unknown, 0,
         [win, hp] { openCapture(*win, *hp); }, nullptr, nullptr});
  r.add({"capture.history", "Capture history", "Transport", "capture takes history", Key::Unknown, 0,
         [win, hp] { openCaptureHistory(*win, *hp); }, nullptr, nullptr});
  r.add({"capture.menu", "Capture settings", "Transport", "capture quantize phrase silence look back place", Key::Unknown, 0,
         [win, hp, mid] { captureMenu(*win, *hp, mid()); }, nullptr, nullptr});
  r.add({"capture.forget", "Forget the notes played so far", "Transport", "capture clear", Key::Unknown, 0,
         [win, hp] { hp->ring.forget(); hp->changed(); win->notify("Captured notes cleared.", 0); },
         [hp] { return !hp->ring.notes().empty(); }, nullptr});
  r.add({"view.chordMemory", "Chord Match (chords on top, matching notes below, on the Push pads)", "View",
         "chord memory match pads push progression", Key::Unknown, 0, [win, hp] { openChordMatch(*win, *hp); }, nullptr, nullptr});
  r.add({"browser.chords", "Chord Match presets", "View", "chord sets presets library styles moods progressions", Key::Unknown, 0,
         [win, hp, mid] { openChordPicker(*win, *hp, mid()); }, nullptr, nullptr});
  r.add({"chordMatch.hints", "Hint the next chords", "View", "chord match next hints", Key::Unknown, 0,
         [hp] { hp->cm.hintsOn = !hp->cm.hintsOn; hp->saveCmb(); hp->cmbChanged(); hp->repaintPush(); }, nullptr,
         [hp] { return hp->cm.hintsOn; }});
}

namespace {
// wakes the hub when a strummed note is due; nothing runs while no note is waiting
class StrumClock : public ui::View {
 public:
  explicit StrumClock(Hub& h) : fH(h) {
    setHidden(true);
    h.wakeIn = [this](double s) { wakeAt(now() + std::max(0.0, s)); };
  }
  ~StrumClock() override { fH.wakeIn = nullptr; }
  void wake(double) override { fH.strumTick(); }

 private:
  Hub& fH;
};
// the same for Listen: a wake when its next note is due
class ListenClock : public ui::View {
 public:
  explicit ListenClock(Hub& h) : fH(h) {
    setHidden(true);
    h.listenWake = [this](double s) { wakeAt(now() + std::max(0.0, s)); };
  }
  ~ListenClock() override { fH.listenWake = nullptr; }
  void wake(double) override { fH.listenTick(); }

 private:
  Hub& fH;
};
}  // namespace

void install(frame::AppFrame& f, ui::Window& w, ui::ArrangeScreen* arr, Hub& h) {
  if (w.root()) { w.root()->add<StrumClock>(h); w.root()->add<ListenClock>(h); }
  static SongSink sink;
  if (arr) {
    sink.song = [arr] { return arr->song(); };
    sink.beat = [arr] { return arr->beatNow(); };
    sink.running = [arr] { return arr->playing(); };
    sink.heardAt = [arr](double age, int* pass) { return arr->playing() ? arr->engine().heardBeat(age, pass) : NAN; };
    arr->onPlayed = [&h](const std::string& track, int p, float v, bool on, double age) { on ? h.noteOn(track, p, v, age) : h.noteOff(track, p, age); };
    sink.selected = [arr] { return arr->selTrack; };
    sink.edited = [arr] { arr->edited(true); };
    h.sink = &sink;
    // the Capture button draws the phrase that waits: the selected track's, else the last one played
    arr->captureButton()->read = [&h](bool* held) {
      const std::string sel = h.currentTrack();
      const double now = h.now();
      std::vector<ui::BarNote> out;
      for (const std::string& t : {sel, std::string()}) {
        for (uint64_t id : h.ring.phrase(t, now)) if (const PlayedNote* n = h.ring.note(id)) out.push_back({n->t0, n->t1, n->p});
        for (const PlayedNote& n : h.ring.openNotes(now)) {
          *held = true;  // also a key held on another track: it is kept too
          if (t.empty() || n.track == t) out.push_back({n.t0, n.t1, n.p});
        }
        if (!out.empty()) break;
      }
      return out;
    };
    arr->heldNotes = [&h] {
      std::vector<int> v;
      for (const PlayedNote& n : h.ring.openNotes(h.now())) v.push_back(n.p);
      return v;
    };
    h.onChanged = [arr, alive = std::weak_ptr<bool>(arr->captureButton()->alive)] { if (!alive.expired()) arr->captureChanged(); };
    // task NGP2: Chord Match's pads (window and Push) sound on the track's instrument through 421Thalamus's live notes
    if (!h.noteOut)
      h.noteOut = [arr](int, const std::string& track, int pitch, float vel, bool on) {
        if (!track.empty()) arr->engine().note(track, on, pitch, vel);
      };
    if (!h.listenOut)
      h.listenOut = [arr](const std::string& track, int pitch, float vel, bool on) {
        if (!track.empty()) arr->engine().note(track, on, pitch, vel);
      };
    // task CPH: a drop over the arrangement's timeline lands on the track row and the snapped beat under the pointer
    h.dropAt = [arr](SkPoint p) {
      Hub::DropSpot d;
      ui::ArrTimeline* tl = arr->timeline();
      if (!tl || !arr->song() || !tl->window() || tl->hidden()) return d;
      SkRect r = tl->winRect();
      if (!r.contains(p.x(), p.y())) return d;
      auto& V = arr->view();
      int t = arr->trackAtY(p.y() - r.top() + V.y0);
      if (t < 0) return d;
      d.ok = true;
      d.track = t;
      d.beat = arr->landBeat(V.x0 + (p.x() - r.left()) / V.ppb);
      d.ppb = (float)V.ppb;
      float top = r.top() + arr->rowTop(t) - V.y0;
      d.row = SkRect::MakeLTRB(r.left() + (float)((d.beat - V.x0) * V.ppb), top, r.right(), top + arr->rowHeight(t));
      return d;
    };
  }
  h.bind(f.prefs);
  registerCommands(f.cmds, w, h);
  f.cmds.install(w);
}

}  // namespace fn::midiwin
