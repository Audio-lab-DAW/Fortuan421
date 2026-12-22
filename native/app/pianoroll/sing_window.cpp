// Fortuan Native (task NTE): the old app's Sing window (Sing to notes): Notes, Chords or Drums from the microphone. Listen plays the
// track's instrument live, Record starts the song and writes into the open clip. The finding of notes is pianoroll/sing.*.
// It ticks on the window's frame clock only while the microphone is on (it must be read then, and its picture moves).
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "include/core/SkPathBuilder.h"
#include "pianoroll/piano_roll.h"
#include "pianoroll/sing.h"

namespace fn::ui {

namespace {
SkPoint below(View* b, float d = 2) { const SkRect r = b->winRect(); return {r.left(), r.bottom() + d}; }
constexpr SkColor kGreen = 0xff3ecf8e;

class LevelBar : public View {
 public:
  LevelBar() { height(5).grow(); }
  void set(float v) { v = std::clamp(v, 0.f, 1.f); if (std::fabs(v - fV) * bounds().width() >= 0.5f) { fV = v; invalidate(); } }
  void paint(SkCanvas* c, const Ctx& x) override {
    c->drawRoundRect(bounds(), 2.5f, 2.5f, fillP(0x18ffffff));
    if (fV > 0) c->drawRoundRect(SkRect::MakeWH(bounds().width() * fV, bounds().height()), 2.5f, 2.5f, fillP(kGreen));
  }

 private:
  float fV = 0;
};

// the last four seconds: the pitch over the rows of the key, the note's name, the drum just heard
class SingView : public View {
 public:
  explicit SingView(const pr::Sing* s) : fS(s) { height(84); clips = true; tip = "What the microphone hears: the line is the pitch, the lighter rows are the notes of the key"; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const float w = bounds().width(), h = bounds().height();
    c->drawRoundRect(bounds(), 5, 5, fillP(x.th.display));
    int lo = 45, hi = 84;
    double last = 60, mn = 1e9, mx = -1e9;
    for (const auto& f : fS->trace) if (f.m > 0) { mn = std::min(mn, f.m); mx = std::max(mx, f.m); last = f.m; }
    if (mx > 0) { lo = std::min(lo, (int)std::floor(mn) - 2); hi = std::max(hi, (int)std::ceil(mx) + 2); }
    if (hi - lo > 40) { lo = (int)std::lround(last - 20); hi = lo + 40; }
    auto Y = [&](double m) { return h - float((m - lo) / (hi - lo)) * h; };
    int root;
    unsigned mask;
    fS->keyOf(root, mask);
    for (int m = lo; m <= hi; ++m)
      if (!mask || pr::inScale(m, root, mask))
        c->drawRect(SkRect::MakeLTRB(0, Y(m + .5), w, std::max(Y(m + .5) + 1, Y(m - .5) - 0.5f)), fillP(m % 12 == 0 ? 0x1affffff : 0x0affffff));
    const double t0 = fS->now() - 4;
    SkPathBuilder p;
    bool open = false;
    for (const auto& f : fS->trace) {
      if (f.m <= 0) { open = false; continue; }
      const float px = float((f.t - t0) / 4) * w, py = Y(f.m);
      open ? p.lineTo(px, py) : p.moveTo(px, py);
      open = true;
    }
    SkPaint sp = fillP(kGreen);
    sp.setAntiAlias(true);
    sp.setStyle(SkPaint::kStroke_Style);
    sp.setStrokeWidth(1.6f);
    sp.setStrokeJoin(SkPaint::kRound_Join);
    c->drawPath(p.detach(), sp);
    if (fS->sounding() >= 0) textAt(c, x, pr::noteName(fS->sounding()), w - 34, 15, 12, 0xffffffff, false, true);
    if (fS->o.mode == 2 && fS->lastDrum >= 0 && fS->now() - fS->lastDrumT < .26) {
      static const char* n[] = {"KICK", "SNARE", "HAT"};
      textAt(c, x, n[fS->lastDrum], 9, 22, 16, 0xffffffff, false, true);
    }
  }

 private:
  const pr::Sing* fS;
};
}  // namespace

class SingWindow : public Box {
 public:
  explicit SingWindow(PianoRoll* r) : Box(Box::Panel, 6, true), fR(r) {
    width(340).padding(10).gap(8);
    fSing.o = r->singOpts;
    fSing.onSound = [this](int p, float v, bool on) { fR->screen()->engine().note(fTrack, on, p, v); };
    fSing.onMeasured = [this](int g) { window()->notify("Room noise measured. The gate is now at " + std::to_string(g) + " dB.", 1); changed(); };
    fSing.onTaught = [this](int k) { window()->notify(std::string("Learned your ") + pr::singDrumName(k) + ".", 1); changed(); };
    View* h = add<View>();
    h->row().alignItems(1).gap(8);
    h->add<Label>("Sing to notes", 3, Label::Ink, 700);
    fLevel = h->add<LevelBar>();
    h->add<Button>("×", [this] { close(); })->tip = "Close (Esc)";
    View* m = add<View>();
    m->row().gap(4);
    static const char* kMode[] = {"Notes", "Chords", "Drums"};
    static const char* kModeTip[] = {"Hum or sing one note at a time. The synth of this track plays it live.",
                                     "Sing the root note: the track plays and writes a whole chord on it.",
                                     "Beatbox: kick, snare and hi-hat sounds play the drum pads of this track."};
    for (int i = 0; i < 3; ++i) { fMode[i] = m->add<Button>(kMode[i], [this, i] { fSing.o.mode = i; changed(); }); fMode[i]->grow(); fMode[i]->tip = kModeTip[i]; }
    View* b = add<View>();
    b->row().gap(6);
    fListen = b->add<Button>("Listen", [this] { fOn || fWait ? stop() : start(nullptr); });
    fListen->grow();
    fListen->tip = "Turn the microphone on and hear the track's instrument follow your voice, without recording. Use headphones.";
    fRec = b->add<Button>("● Record", [this] { record(); });
    fRec->grow();
    fRec->tip = "Start the song (with the count-in and metronome you set) and write what you sing into this clip. Click again to stop.";
    b->add<Button>("From a file…", [this] { fR->runCommand("note.sing"); })->tip = "Make notes from a recording you already have";
    fView = add<SingView>(&fSing);
    fHint = add<Label>("", 1, Label::Mut);
    fHint->lines(3);
    fOpenBtn = add<Button>("", [this] { fShow = !fShow; refresh(); });
    fSet = add<View>();
    fSet->gap(6);
    settings();
    fTeach = add<View>();
    fTeach->gap(6);
    fTeach->add<Label>("Make each sound four times to teach it (otherwise a standard guess is used):", 1, Label::Mut)->lines(2);
    View* t = fTeach->add<View>();
    t->row().gap(4);
    for (int k = 0; k < 3; ++k) {
      fTk[k] = t->add<Button>("", [this, k] {
        if (fSing.teaching() == k) { fSing.teach(-1); refresh(); return; }
        start([this, k] { fSing.teach(k); refresh(); });
      });
      fTk[k]->grow().padding(0, 4);
      fTk[k]->tip = std::string("Beatbox a ") + (k == 2 ? "hi-hat" : pr::singDrumName(k)) + " four times";
    }
    t->add<Button>("Reset", [this] { for (bool& x : fSing.o.taught) x = false; fSing.teach(-1); changed(); })->tip = "Back to the standard sounds";
    follow();
    const bool d = drumTrack();
    if (d != (fSing.o.mode == 2)) fSing.o.mode = d ? 2 : 0;
    refresh();
  }
  std::string describe() const override { return "sing"; }
  bool key(const KeyEvent& e) override {
    if (e.down && e.key == Key::Escape) { close(); return true; }
    return false;
  }
  void close() {
    stop();
    *fAlive = false;
    PianoRoll* r = fR;
    if (window()) window()->closeLayer(this);
    r->toolWindowClosed(PianoRoll::WSing);
  }
  bool tick(double) override {
    if (!fOn) return false;
    song::Song* S = song();
    if (!S) { stop(); return false; }
    if (fR->clipId != fClip) {  // another clip was opened: the take stays in its own clip
      finish(true);
      fSing.start(fRate);
      follow();
      refresh();
    }
    follow();
    fX.clear();
    fBlk.clear();
    const double rate = fR->screen()->engine().hearTake(fX, fBlk);
    if (rate > 0 && rate != fRate) { fRate = rate; fSing.start(rate); }
    size_t at = 0;
    for (const auto& b : fBlk) { if (fOn) fSing.feed(fX.data() + at, b.frames, b.beat); at += (size_t)b.frames; }
    if (fSing.taking()) {
      const uint64_t q = S->store().seq();
      if (q != fSeq) { rebase(); fSeq = q; }
      show();
      if (fSing.wrapped()) { fR->commitLive("Sing to notes", false); fSeq = S->store().seq(); }  // the next round plays what this one wrote
      const bool play = fR->screen()->playing();
      fPlayed = fPlayed || play;
      if (play && !S->loopOn && fR->screen()->beatNow() >= fR->clipStart + fR->clipLen) finish(false);
      else if (!play && fPlayed) finish(true);
    }
    fLevel->set(float((fSing.db + 70) / 60));
    fView->invalidate();
    if (fSing.teachCount() != fTeachSeen) refresh();
    return true;
  }
  void refresh() {
    const pr::SingOpts& o = fSing.o;
    const bool drums = o.mode == 2, rec = fSing.taking();
    for (int i = 0; i < 3; ++i) fMode[i]->setOn(i == o.mode);
    fListen->setText(fOn ? "Listening" : "Listen");
    fListen->setOn(fOn);
    fRec->setText(rec ? "■ Stop" : "● Record");
    fRec->setOn(rec);
    song::Song* S = song();
    int ti, ci;
    const std::string clip = S && S->findClip(fClip, ti, ci) && !S->tracks[ti].clips[ci].name.empty() ? S->tracks[ti].clips[ci].name : "the clip";
    fHint->setText(!fOn ? (drums ? "Press Listen, then beatbox: kick, snare and hi-hat sounds play the pads of this track."
                                 : "Press Listen, then hum or sing. Use headphones so the speakers do not feed back into the microphone.")
                   : rec ? "Recording into " + clip + ". Sing on the beat; notes are written as you go."
                         : "Listening. Nothing is written until you press Record.");
    fOpenBtn->setText(fShow ? "Settings ▾" : "Settings ▸");
    fSet->setHidden(!fShow);
    fTeach->setHidden(!drums);
    for (auto& r : fRows) {
      r.view->setHidden(r.show == 'n' ? drums : r.show == 'c' ? o.mode != 1 : r.show == 'k' ? o.key != 2 : false);
      if (r.btn && r.text) r.btn->setText(r.text());
      if (r.slider) {
        const int v = *r.value;
        if (!r.slider->dragging()) r.slider->setValue(float(v - r.lo) / float(r.hi - r.lo));
        r.out->setText(std::to_string(v) + r.unit);
      }
    }
    fMeasure->setText(fSing.measuring() ? "Quiet…" : "Measure");
    fMeasure->setOn(fSing.measuring());
    fTeachSeen = fSing.teachCount();
    for (int k = 0; k < 3; ++k) {
      const bool t = fSing.teaching() == k;
      fTk[k]->setOn(t);
      fTk[k]->setText(t ? std::to_string(fTeachSeen) + "/4" : std::string("Teach ") + pr::singDrumName(k) + (o.taught[k] ? " ✓" : ""));
    }
  }
  pr::Sing& sing() { return fSing; }

 private:
  struct Row {
    View* view = nullptr;
    char show = 0;  // 0 always, n not for drums, c chords only, k own key only
    Button* btn = nullptr;
    std::function<std::string()> text;
    Slider* slider = nullptr;
    Label* out = nullptr;
    int* value = nullptr;
    int lo = 0, hi = 1;
    const char* unit = "";
  };
  song::Song* song() const { return fR->screen()->song(); }

  View* line(const char* name, char show) {
    View* r = fSet->add<View>();
    r->row().alignItems(1).gap(6);
    r->add<Label>(name, 1, Label::Lab)->width(74);
    fRows.push_back({});
    fRows.back().view = r;
    fRows.back().show = show;
    return r;
  }
  Button* drop(View* r, std::vector<std::string> names, std::function<int()> get, std::function<void(int)> set, const char* tip) {
    Button* b = r->add<Button>("");
    b->grow();
    b->tip = tip;
    if (fRows.back().btn) { const Row prev = fRows.back(); fRows.push_back(prev); }  // two in one line
    fRows.back().btn = b;
    fRows.back().text = [names, get] { return names[(size_t)std::clamp(get(), 0, (int)names.size() - 1)] + " ▾"; };
    b->onClick = [this, b, names, get, set] {
      std::vector<MenuItem> it;
      for (int i = 0; i < (int)names.size(); ++i) {
        MenuItem m;
        m.label = names[(size_t)i];
        m.check = true;
        m.checked = i == get();
        m.run = [this, set, i] { set(i); changed(); };
        it.push_back(m);
      }
      openMenu(*window(), it, below(b));
    };
    return b;
  }
  void slider(const char* name, char show, int* v, int lo, int hi, int step, const char* unit, const char* tip) {
    View* r = line(name, show);
    Row& w = fRows.back();
    w.value = v; w.lo = lo; w.hi = hi; w.unit = unit;
    w.slider = r->add<Slider>(110);
    w.slider->grow();
    w.slider->tip = tip;
    w.out = r->add<Label>("", 1, Label::Ink);
    w.out->width(44);
    w.slider->onChange = [this, v, lo, hi, step](float f) { *v = lo + (int)std::lround(f * float(hi - lo) / float(step)) * step; refresh(); };
    w.slider->onDone = [this] { changed(); };
  }
  void settings() {
    pr::SingOpts& o = fSing.o;
    drop(line("Stay in key", 0), {"Free (any note)", "Project key", "Choose key"}, [&o] { return o.key; }, [&o](int i) { o.key = i; },
         "Free: every semitone. Project key: notes snap to the key of the project. Choose key: pick root and scale below.");
    View* k = line("Key", 'k');
    static const std::vector<std::string> kRoot = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    drop(k, kRoot, [&o] { return o.root; }, [&o](int i) { o.root = i; }, "The key's root note");
    std::vector<std::string> sc;
    for (const auto& s : pr::scales()) if (s.mask != 0xFFF) sc.push_back(s.name);
    drop(k, sc, [&o, sc] { return (int)(std::find(sc.begin(), sc.end(), o.scale) - sc.begin()); }, [&o, sc](int i) { o.scale = sc[(size_t)i]; }, "The key's scale");
    drop(line("Voice", 'n'), {"Low (bass, baritone)", "Middle", "High (soprano, whistle)"}, [&o] { return o.voice; }, [&o](int i) { o.voice = i; },
         "Where your voice lives. A narrower range avoids octave mistakes.");
    drop(line("Response", 'n'), {"Fast", "Balanced", "Steady"}, [&o] { return o.resp; }, [&o](int i) { o.resp = i; },
         "Fast reacts sooner but may flicker. Steady ignores wobbles and short slips.");
    drop(line("Chord", 'c'), std::vector<std::string>(pr::singChords().begin(), pr::singChords().end()), [&o] { return o.chord; }, [&o](int i) { o.chord = i; },
         "Auto builds the triad that belongs to the key on the note you sing.");
    slider("Gate", 0, &o.gate, -70, -20, 1, " dB", "Sounds quieter than this are ignored");
    fMeasure = fRows.back().view->add<Button>("Measure", [this] { start([this] { fSing.measure(); refresh(); }); });
    fMeasure->tip = "Stay quiet for two seconds: the gate is set just above the noise of your room";
    static const double kQ[] = {0, .125, .25, .5, 1};
    drop(line("Quantize", 0), {"Off", "1/32", "1/16", "1/8", "1/4"}, [&o] { int i = 0; while (i < 4 && kQ[i] != o.quant) ++i; return i; }, [&o](int i) { o.quant = kQ[i]; },
         "Where notes start and how long they are");
    drop(line("Octave", 'n'), {"2 lower", "1 lower", "As sung", "1 higher", "2 higher"}, [&o] { return o.oct + 2; }, [&o](int i) { o.oct = i - 2; },
         "Play and write the notes higher or lower than you sing");
    slider("Min length", 'n', &o.minMs, 20, 250, 10, " ms", "Shorter blips are thrown away");
    slider("Release", 'n', &o.relMs, 30, 300, 10, " ms", "How long a pause must last before the note ends");
    drop(line("Loudness", 0), {"Sets the velocity", "Fixed velocity"}, [&o] { return o.vel ? 0 : 1; }, [&o](int i) { o.vel = i == 0; }, "Louder singing writes harder notes");
    drop(line("Takes", 0), {"Add to the clip", "Replace the clip's notes"}, [&o] { return o.replace ? 1 : 0; }, [&o](int i) { o.replace = i == 1; },
         "Add: new notes go beside the old ones. Replace: the clip's notes are cleared when you start.");
    drop(line("Chord bass", 'c'), {"Off", "Root an octave lower"}, [&o] { return o.bass ? 1 : 0; }, [&o](int i) { o.bass = i == 1; }, "Adds the root one octave lower");
  }
  void changed() {
    fR->singOpts = fSing.o;
    fR->settingsChanged();
    refresh();
  }

  bool drumTrack() const {
    song::Song* S = song();
    if (!S || fR->track < 0) return false;
    const fm::Value I = S->trackValue(fR->track).get("inst");
    return std::string(I.get("type").str()) == "drums" || std::string(I.get("preset").str()) == "drums";
  }
  // the clip, tempo, key and pads as they are now
  void follow() {
    song::Song* S = song();
    fClip = fR->clipId;
    fTrack = fR->trackId;
    fSing.clipStart = fR->clipStart;
    fSing.clipLen = fR->clipLen;
    fSing.clipOff = fR->clipOff;
    if (S) fSing.bpm = S->bpm;
    fSing.keyRoot = fR->root;
    fSing.keyMask = fR->scale > 0 ? pr::scales()[(size_t)fR->scale].mask : 0;
  }
  void findPads() {
    static const std::vector<std::string> kType[3] = {{"kick"}, {"snare", "clap", "rim"}, {"chat", "ohat"}};
    static const int kStd[3] = {36, 38, 42};
    song::Song* S = song();
    const fm::Value P = S && fR->track >= 0 ? S->trackValue(fR->track).get("inst").get("pads") : fm::Value();
    for (int k = 0; k < 3; ++k) {
      fSing.pads[k] = kStd[k];
      bool found = false;
      for (const std::string& t : kType[k])
        for (size_t i = 0; i < P.size() && !found; ++i)
          if (std::string(P.at(i).get("type").str()) == t && !P.at(i).get("mute").boolean()) { fSing.pads[k] = 36 + (int)i; found = true; }
    }
  }

  void start(std::function<void()> then) {
    if (fOn) { if (then) then(); return; }
    if (fWait) return;
    if (fR->clipId.empty()) { window()->notify("Open a MIDI clip first.", 2); return; }
    fWait = true;
    song::Engine* E = &fR->screen()->engine();
    E->hear(true, fR->micInput ? fR->micInput() : "", [this, E, then, alive = fAlive](bool ok, const std::string&) {
      if (!*alive || !fWait) { if (ok) E->hear(false, "", nullptr); return; }  // closed or stopped in the meantime
      fWait = false;
      if (!ok) { window()->notify("The microphone could not be opened. Allow audio input for Fortuan first.", 3); refresh(); return; }
      fX.clear();
      fBlk.clear();
      const double rate = E->hearTake(fX, fBlk);  // what an earlier time left over
      fRate = rate > 0 ? rate : 48000;
      fOn = true;
      follow();
      findPads();
      fSing.start(fRate);
      if (then) then();
      refresh();
      animate();
    });
  }
  void stop() {
    fWait = false;
    if (!fOn) return;
    finish(true);
    fOn = false;
    fSing.stop();
    fR->screen()->engine().hear(false, "", nullptr);
    fLevel->set(0);
    fView->invalidate();
    refresh();
  }
  void record() {
    if (fSing.taking()) { finish(false); return; }
    start([this] {
      follow();
      findPads();
      ArrangeScreen* A = fR->screen();

      fBase = fR->notes;
      if (fSing.o.replace) {
        const double a = fR->clipOff, b = a + fR->clipLen;
        fBase.erase(std::remove_if(fBase.begin(), fBase.end(), [&](const pr::Note& n) { return n.s + n.l > a && n.s < b; }), fBase.end());
      }
      fSeq = song()->store().seq();
      fSing.beginTake();
      fPlayed = A->playing();
      if (!fPlayed) A->play(std::max(0.0, fR->clipStart));
      show();
      refresh();
    });
  }
  // the clip as it looks now: what was there and what was sung so far
  void show() {
    if (fR->clipId != fClip) return;
    const size_t n = fBase.size() + fSing.notes.size();
    const bool moved = n != fR->notes.size() || !fSing.notes.empty();
    if (!moved) return;
    fR->notes = fBase;
    fR->notes.insert(fR->notes.end(), fSing.notes.begin(), fSing.notes.end());
    fR->sel.assign(fR->notes.size(), 0);
    fR->canvas()->invalidate();
  }
  // the song was edited elsewhere while recording: its notes, without the ones this take wrote
  void rebase() {
    if (fR->clipId != fClip) return;
    fBase = song()->clipNotes(fClip);
    fBase.erase(std::remove_if(fBase.begin(), fBase.end(), [this](const pr::Note& n) {
      for (const auto& m : fSing.notes) if (m.p == n.p && std::fabs(m.s - n.s) < 1e-4) return true;
      return false;
    }), fBase.end());
  }
  // Record ends: the take, decoded again as a whole, goes into its clip as one undo step
  void finish(bool quiet) {
    if (!fSing.taking()) return;
    const bool wrote = !fSing.notes.empty() || fSing.o.replace;
    const std::vector<pr::Note> take = fSing.endTake();
    std::vector<pr::Note> all = fBase;
    all.insert(all.end(), take.begin(), take.end());
    if (fR->clipId == fClip) {
      fR->notes = all;
      fR->sel.assign(all.size(), 0);
      if (wrote || !take.empty()) fR->commitLive("Sing to notes", true);
      fR->canvas()->invalidate();
    } else if (song::Song* S = song(); S && !take.empty()) {
      S->endGesture();
      if (S->setClipNotes(fClip, all, false, "Sing to notes")) { fR->screen()->timeline()->dropPictures(); fR->screen()->edited(true); }
    }
    if (!quiet && fR->screen()->playing()) fR->screen()->stop();
    refresh();
  }

  PianoRoll* fR;
  pr::Sing fSing;
  std::shared_ptr<bool> fAlive = std::make_shared<bool>(true);
  bool fOn = false, fWait = false, fShow = true, fPlayed = false;
  double fRate = 48000;
  std::string fClip, fTrack;
  uint64_t fSeq = 0;
  std::vector<pr::Note> fBase;
  std::vector<float> fX;
  std::vector<song::Engine::HearBlock> fBlk;
  LevelBar* fLevel = nullptr;
  SingView* fView = nullptr;
  Button *fMode[3] = {}, *fListen = nullptr, *fRec = nullptr, *fOpenBtn = nullptr, *fMeasure = nullptr, *fTk[3] = {};
  Label* fHint = nullptr;
  View *fSet = nullptr, *fTeach = nullptr;
  std::vector<Row> fRows;
  int fTeachSeen = 0;
};

void PianoRoll::openSing() {
  if (fWin[WSing]) { static_cast<SingWindow*>(fWin[WSing])->close(); return; }
  if (!window() || clipId.empty()) return;
  Button* b = inClip ? fPicWin[WSing] : fWinBtn[WSing];
  fWin[WSing] = window()->openLayer(std::make_unique<SingWindow>(this), below(b, 6), false, false);
  refreshBar();
}
void PianoRoll::closeSing() { if (fWin[WSing]) static_cast<SingWindow*>(fWin[WSing])->close(); }
pr::Sing* PianoRoll::sing() const { return fWin[WSing] ? &static_cast<SingWindow*>(fWin[WSing])->sing() : nullptr; }

}  // namespace fn::ui
