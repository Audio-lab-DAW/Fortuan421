// Fortuan Native (task NTE): the old app's other half of the note editor's bar: Quantize, the Shape menu, the chord
// Draw stamps, scale lock, the Quantize panel's button, and the Feel (groove pool, humanize, chords of the key), Chance and
// Slide windows, Generate and Sing; in the docked window as a second row, in the clip as a second round bar. Also the
// controller lane under the notes and the docked window's height. Feel edits are live: the notes move while a slider does,
// closing keeps them, Revert puts them back to how they were when the window opened.
#include <algorithm>
#include <chrono>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "edits.h"
#include "pianoroll/piano_roll.h"
#include "core/ui/win_tab.h"
#include "pianoroll/pic_look.h"

namespace fn::ui {
using fm::Value;

namespace {
double nowS() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
SkPoint below(View* b, float d = 2) { const SkRect r = b->winRect(); return {r.left(), r.bottom() + d}; }
MenuItem choice(const std::string& l, bool on, std::function<void()> f) { MenuItem m; m.label = l; m.check = true; m.checked = on; m.run = std::move(f); return m; }

// the frame the three windows share: title, what it works on, close
class NoteWindow : public Box {
 public:
  NoteWindow(PianoRoll* r, PianoRoll::Win kind, const char* title, float w) : Box(Box::Panel, 6, true), fR(r), fKind(kind) {
    width(w).padding(10).gap(8);
    fHead = add<View>();
    fHead->row().alignItems(1).gap(6);
    fCount = fHead->add<Label>("", 1, Label::Mut);
    addWinTab(this, fHead, title, [this] { closeMe(); });
  }
  bool key(const KeyEvent& e) override {
    if (e.down && e.key == Key::Escape) { closeMe(); return true; }
    return false;
  }
  void closeMe() {
    PianoRoll* r = fR;
    const PianoRoll::Win k = fKind;
    if (window()) window()->closeLayer(this);
    r->toolWindowClosed(k);
  }

 protected:
  // label, slider, read-out; `set` gets the value on every move, onDone runs `done`
  struct Row { Slider* s; Label* out; double lo, hi, step; std::string unit; };
  Row slider(View* to, const char* name, double lo, double hi, double step, const char* unit, const char* tip, std::function<void(double)> set, std::function<void()> done, float labelW = 90) {
    View* r = to->add<View>();
    r->row().alignItems(1).gap(6);
    (void)labelW;
    // little room: the slider of the universal controls with its name and number inside
    Slider* s = r->add<Slider>(150);
    s->setLook(Slider::Text, name);
    s->grow();
    s->tip = tip;
    Row w{s, nullptr, lo, hi, step, unit};
    s->onChange = [w, set](float f) { const double v = std::round((w.lo + f * (w.hi - w.lo)) / w.step) * w.step; show(w, v, false); set(v); };
    s->onDone = std::move(done);
    return w;
  }
  static void show(const Row& w, double v, bool move = true) {
    if (move) w.s->setValue(float((v - w.lo) / (w.hi - w.lo)));
    w.s->setRead(std::to_string((int)std::lround(v)) + w.unit);
  }
  std::string countText(const char* none) const {
    const int n = fR->selCount();
    return n ? std::to_string(n) + " note" + (n == 1 ? "" : "s") + " selected" : none;
  }
  PianoRoll* fR;
  PianoRoll::Win fKind;
  View* fHead;
  Label* fCount;
};

// ======================================================================= Feel
class GrooveTile : public Button {
 public:
  GrooveTile(const pr::PoolGroove& g, std::function<void()> f) : Button(g.name, std::move(f)), fG(g) {
    height(54).padding(0, 6);
    alignItems(0).justify(0);
    fLabel->lines(1);
    tip = g.name + " (" + g.kind + ")";
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    Button::paint(c, x);
    const float L = 7, B = bounds().bottom() - 7, st = (bounds().width() - 14) / 16;
    for (int i = 0; i < 16; ++i) {
      const float h = 3 + float(fG.v[i]) * 20, px = L + i * st;
      c->drawRect(SkRect::MakeXYWH(px, B - h, std::max(2.f, st * 0.55f), h), fillP(i % 4 == 0 ? 0xff4cc9f0 : 0xff4c6a8f));
      if (std::fabs(fG.t[i]) > 0.01) c->drawCircle(px + 1.7f + float(fG.t[i]) * st, B + 3, 1.6f, fillP(0xfff5c84c));
    }
  }

 private:
  pr::PoolGroove fG;
};

class HumanView : public View {  // 16 steps with the spread the settings give
 public:
  HumanView(const pr::Human* h, PianoRoll* r) : fH(h), fR(r) { height(54); }
  bool hitSelf(SkPoint) const override { return false; }
  void paint(SkCanvas* c, const Ctx& x) override {
    std::vector<pr::Note> ns(16);
    for (int i = 0; i < 16; ++i) { ns[i].s = i * 0.25; ns[i].v = 0.75; }
    song::Song* S = fR->screen()->song();
    pr::humanize(ns, {}, *fH, 0, S ? S->tempo.bpmAt(fR->clipStart) : 120);
    c->drawRoundRect(bounds(), 5, 5, fillP(x.th.display));
    const float w = (bounds().width() - 20) / 16, b = bounds().bottom() - 5;
    for (int i = 0; i < 16; ++i) {
      const float gx = 10 + i * w, h = float(ns[i].v) * 40;
      c->drawRect(SkRect::MakeXYWH(gx, 6, 1, 42), fillP(0x14ffffff));
      c->drawRoundRect(SkRect::MakeXYWH(10 + float(ns[i].s / 0.25) * w, b - h, 7, h), 1.5f, 1.5f, fillP(i % 4 == 0 ? 0xff4cc9f0 : 0xffb583ff));
    }
  }

 private:
  const pr::Human* fH;
  PianoRoll* fR;
};

struct FeelState { int groove = 0; double t = 100, v = 60, r = 0; pr::Human h; int kind = 0, inv = 0, oct = 0; double strum = 0; };
FeelState& feelState() { static FeelState s; return s; }  // kept while the app runs, as in the old app

class FeelWindow : public NoteWindow {
 public:
  FeelWindow(PianoRoll* r, int tab) : NoteWindow(r, PianoRoll::WFeel, "Feel", 440) {
    fOpen = r->notes;
    View* t = add<View>();
    t->row().gap(3);
    t->add<Button>("Quantize", [this] { PianoRoll* q = fR; closeMe(); q->openQuantize(); })->grow();
    const char* n[] = {"Groove pool", "Humanize", "Chords"};
    for (int i = 0; i < 3; ++i) { fTab[i] = t->add<Button>(n[i], [this, i] { setTab(i); }); fTab[i]->grow(); }
    fBody = add<View>();
    fBody->gap(8);
    setTab(tab);
    r->fWinRefresh[PianoRoll::WFeel] = [this] { refresh(); };
  }
  void setTab(int i) {
    fTabI = i;
    fBase.clear();
    for (int k = 0; k < 3; ++k) fTab[k]->setOn(k == i);
    fBody->clearChildren();
    fTiles.clear();
    FeelState& f = feelState();
    auto change = [this] { apply(false); };
    auto done = [this] { apply(true); };
    if (i == 0) {
      song::Song* S = fR->screen()->song();
      fPool = pr::groovePool(S ? S->value().get("grooves") : Value());
      f.groove = std::clamp(f.groove, 0, (int)fPool.size() - 1);
      View* row = nullptr;
      for (int k = 0; k <= (int)fPool.size(); ++k) {
        if (k % 3 == 0) { row = fBody->add<View>(); row->row().gap(5); }
        Button* b;
        if (k < (int)fPool.size()) b = row->add<GrooveTile>(fPool[k], [this, k] { feelState().groove = k; apply(true); });
        else {
          b = row->add<Button>("+ From this clip", [this] { extract(); });
          b->height(54);
          b->tip = "Save this clip's timing and accents as a groove";
        }
        b->width(136);
        if (k < (int)fPool.size()) { b->setOn(k == f.groove); fTiles.push_back(b); }
      }
      show(slider(fBody, "Timing", 0, 100, 1, "%", "How much of the groove's timing", [change](double v) { feelState().t = v; change(); }, done), f.t);
      show(slider(fBody, "Accents", 0, 100, 1, "%", "How much of the groove's accents", [change](double v) { feelState().v = v; change(); }, done), f.v);
      show(slider(fBody, "Random", 0, 30, 1, " ms", "A little chance in every start", [change](double v) { feelState().r = v; change(); }, done), f.r);
    } else if (i == 1) {
      fViz = fBody->add<HumanView>(&f.h, fR);
      show(slider(fBody, "Timing spread", 0, 40, 1, " ms", "How far notes wander from their place", [change](double v) { feelState().h.t = v; change(); }, done), f.h.t);
      show(slider(fBody, "Velocity spread", 0, 50, 1, "%", "How uneven the loudness gets", [change](double v) { feelState().h.v = v; change(); }, done), f.h.v);
      show(slider(fBody, "Length spread", 0, 40, 1, "%", "How uneven the lengths get", [change](double v) { feelState().h.l = v; change(); }, done), f.h.l);
      show(slider(fBody, "Push / drag", -20, 20, 1, " ms", "Everything earlier (left) or later (right)", [change](double v) { feelState().h.b = v; change(); }, done), f.h.b);
      View* row = fBody->add<View>();
      row->row().gap(6);
      row->add<Button>("New variation", [this] { ++feelState().h.seed; apply(true); })->tip = "The same spread, other notes";
      Button* k = row->add<Button>("Keep notes on the beat tight");
      k->setOn(f.h.tight);
      k->onClick = [this, k] { bool& t = feelState().h.tight; t = !t; k->setOn(t); apply(true); };
    } else {
      chords();
    }
    if (i < 2) {
      View* row = fBody->add<View>();
      row->row().alignItems(1).gap(6);
      fInfo = row->add<Label>("", 1, Label::Mut);
      fInfo->grow();
      row->add<Button>("Revert", [this] { revert(); })->tip = "The notes go back to how they were when you opened this window";
    } else fInfo = nullptr;
    refresh();
    relayout();
  }
  int tab() const { return fTabI; }
  std::string describe() const override { return "feel"; }

 private:
  void refresh() {
    const int n = fR->selCount();
    if (fInfo) fInfo->setText("Live on " + (n ? std::to_string(n) + " selected notes" : "all " + std::to_string(fR->notes.size()) + " notes") + ".");
    if (!fMine) fBase.clear();  // the notes or the selection changed elsewhere: the next move starts from there
  }
  void apply(bool done) {
    song::Song* S = fR->screen()->song();
    if (!S || fR->notes.empty()) return;
    if (fBase.empty()) { fBase = fR->notes; fSel = fR->sel; }
    std::vector<int> which;
    for (size_t i = 0; i < fSel.size(); ++i) if (fSel[i]) which.push_back((int)i);
    std::vector<pr::Note> ns = fBase;
    const FeelState& f = feelState();
    if (fTabI == 0) pr::applyGroove(ns, which, fPool[f.groove], f.groove, fR->songOff(), f.t, f.v, f.r, S->tempo.bpmAt(fR->clipStart));
    else pr::humanize(ns, which, f.h, fR->songOff(), S->tempo.bpmAt(fR->clipStart));
    for (int k = 0; k < (int)fTiles.size(); ++k) fTiles[k]->setOn(k == f.groove);
    if (fViz && fTabI == 1) fViz->invalidate();
    fMine = true;
    fR->notes = std::move(ns);
    fR->sel = fSel;
    fR->commitLive(fTabI == 0 ? "Groove" : "Humanize", done);
    fMine = false;
  }
  void revert() {
    fR->notes = fOpen;
    fR->sel.assign(fOpen.size(), 0);
    fBase.clear();
    fR->commit("Revert the feel");
  }
  void extract() {
    song::Song* S = fR->screen()->song();
    if (!S || fR->notes.empty()) { window()->notify("Open a clip with notes first.", 0); return; }
    int ti, ci;
    std::string name = "Clip";
    if (S->findClip(fR->clipId, ti, ci) && !S->tracks[ti].clips[ci].name.empty()) name = S->tracks[ti].clips[ci].name;
    Value g = S->value().get("grooves");
    std::vector<Value> l;
    for (size_t i = 0; i < g.size(); ++i) l.push_back(g.at(i));
    l.push_back(pr::grooveValue(pr::grooveOf(fR->notes, fR->songOff(), name + " groove")));
    S->setSongKey("grooves", fm::makeArr(std::move(l)));
    feelState().groove = (int)(pr::grooves().size() + g.size());
    window()->notify("Saved this clip's timing and accents to your groove pool.", 1);
    window()->wakeAt(this, 0);  // rebuilt after this click: the button that was pressed is one of the tiles
  }
  void wake(double) override { setTab(fTabI); }
  void chords() {
    const unsigned mask = fR->scale > 0 ? pr::scales()[fR->scale].mask : 0xFFF;
    const auto cs = pr::keyChords(fR->root, mask);
    if (cs.empty()) {
      fBody->add<Label>("Pick a key and a 7-note scale (major, minor, harmonic minor, dorian) in the bar to get its chords here.", 1, Label::Mut)->lines(3);
      return;
    }
    View* row = fBody->add<View>();
    row->row().gap(4);
    for (int i = 0; i < 7; ++i) {
      Button* b = row->add<Button>(cs[i].roman + "  " + cs[i].name, [this, i] { addChord(i); });
      b->grow();
      b->height(44).padding(0, 2);
      b->tip = std::string(cs[i].role == 'T' ? "Tonic" : cs[i].role == 'S' ? "Subdominant" : "Dominant") + ": click to add it at the playhead";
    }
    auto seg = [&](std::vector<const char*> names, int* val, std::vector<Button*>* keep) {
      View* r = fBody->add<View>();
      r->row().gap(3);
      for (int i = 0; i < (int)names.size(); ++i) {
        Button* b = r->add<Button>(names[i], [val, i, keep] { *val = i; for (int k = 0; k < (int)keep->size(); ++k) (*keep)[k]->setOn(k == i); });
        b->grow();
        b->setOn(*val == i);
        keep->push_back(b);
      }
      return r;
    };
    fKind.clear(); fInv.clear();
    FeelState& f = feelState();
    seg({"Triad", "7th", "sus2", "sus4", "add9"}, &f.kind, &fKind);
    View* r = seg({"Root", "1st inv", "2nd inv"}, &f.inv, &fInv);
    Label* oct = nullptr;
    auto o = [&](const char* l, int d) { r->add<Button>(l, [this, d] { FeelState& s = feelState(); s.oct = std::clamp(s.oct + d, -2, 2); fOct->setText("Octave " + std::string(s.oct > 0 ? "+" : "") + std::to_string(s.oct)); }); };
    o("Oct −", -1);
    o("Oct +", 1);
    (void)oct;
    show(slider(fBody, "Strum", 0, 80, 1, " ms", "The chord's notes start one after the other", [](double v) { feelState().strum = v; }, {}), f.strum);
    fOct = fBody->add<Label>("Octave " + std::string(f.oct > 0 ? "+" : "") + std::to_string(f.oct), 1, Label::Mut);
    fBody->add<Label>("Click a chord to add it at the playhead, as long as the last note you drew.", 1, Label::Mut)->lines(2);
  }
  void addChord(int i) {
    song::Song* S = fR->screen()->song();
    if (!S) return;
    const FeelState& f = feelState();
    const std::vector<int> ps = pr::keyChordPitches(fR->root, pr::scales()[fR->scale].mask, i, f.kind, f.inv, f.oct);
    const double s = std::clamp(fR->screen()->beatNow() - fR->clipStart + fR->clipOff, fR->clipOff, std::max(fR->clipOff, fR->clipOff + fR->clipLen - fR->lastLen));
    fR->sel.assign(fR->notes.size(), 0);
    for (size_t k = 0; k < ps.size(); ++k) {
      pr::Note n;
      n.p = ps[k]; n.s = s + k * f.strum / 1000 * S->tempo.bpmAt(fR->clipStart) / 60; n.l = fR->lastLen; n.v = fR->lastVel;
      fR->notes.push_back(n);
      fR->sel.push_back(1);
    }
    fR->commit("Add a chord");
    fR->hear(ps, (float)fR->lastVel, true);
    fR->hearOff();
  }

  Button* fTab[3] = {};
  View *fBody = nullptr, *fViz = nullptr;
  Label *fInfo = nullptr, *fOct = nullptr;
  std::vector<Button*> fTiles, fKind, fInv;
  std::vector<pr::PoolGroove> fPool;
  std::vector<pr::Note> fOpen, fBase;  // the notes when the window opened, and before this tab's edit
  std::vector<char> fSel;
  int fTabI = 0;
  bool fMine = false;
};

// ======================================================================= Chance
class ChanceWindow : public NoteWindow {
 public:
  explicit ChanceWindow(PianoRoll* r) : NoteWindow(r, PianoRoll::WChance, "Note play", 320) {
    fBody = add<View>();
    fBody->gap(8);
    fCh = slider(fBody, "Chance", 0, 100, 5, "%",
                 "How often the note plays: 100 % every time, 50 % about every other time. It is decided by the song's seed, so the song plays and exports the same each time.",
                 [this](double v) { each([v](pr::Note& n) { pr::setChance(n, v / 100); }, "Note chance", false); }, [this] { fR->commitLive("Note chance", true); }, 62);
    View* rt = fBody->add<View>();
    rt->row().alignItems(1).gap(2);
    rt->add<Label>("Ratchet", 1, Label::Lab)->width(66);
    for (int n : {1, 2, 3, 4, 6, 8}) {
      Button* b = rt->add<Button>(n == 1 ? "Off" : std::to_string(n) + "x", [this, n] { each([n](pr::Note& x) { pr::setRatchet(x, n); }, "Note ratchet", true); });
      b->tip = n == 1 ? "One hit, as drawn" : "The note plays " + std::to_string(n) + " quick hits";
      fRt.push_back({n, b});
    }
    View* cd = fBody->add<View>();
    cd->row().alignItems(1).gap(2);
    cd->add<Label>("Plays on", 1, Label::Lab)->width(66);
    fCd = cd->add<Button>("Always", [this] {
      std::vector<MenuItem> it;
      const std::string cur = first() ? pr::condOf(*first()) : "";
      for (const auto& c : pr::conditions())
        it.push_back(choice(c.label, cur == c.id, [this, id = std::string(c.id)] { each([id](pr::Note& n) { pr::setCond(n, id); }, "Note condition", true); }));
      openMenu(*window(), it, below(fCd));
    });
    fCd->grow();
    fCd->tip = "Which passes of the loop play the note. Without a loop, only the first pass plays.";
    View* f = fBody->add<View>();
    f->row().gap(6);
    f->add<Button>("Reset notes", [this] { each([](pr::Note& n) { pr::setChance(n, 1); pr::setRatchet(n, 1); pr::setCond(n, ""); }, "Reset note play", true); })->tip =
        "Remove chance, ratchet and condition from the selected notes";
    f->add<View>()->grow();
    Button* roll = add<Button>("Re-roll", [this] {
      song::Song* S = fR->screen()->song();
      if (!S) return;
      S->setSongKey("chSeed", Value::num(1 + std::floor(std::fmod(nowS() * 1e6, 2147483000.0))));
      fR->screen()->edited(true);
      window()->notify("Chance rolled again: this song now plays a different set of the chancy notes.", 1);
    });
    roll->tip = "Roll the dice again: the chancy notes play a different set";
    refresh();
    r->fWinRefresh[PianoRoll::WChance] = [this] { refresh(); };
  }
  std::string describe() const override { return "chance"; }

 private:
  const pr::Note* first() const { const auto s = fR->selected(); return s.empty() ? nullptr : &fR->notes[s[0]]; }
  void each(const std::function<void(pr::Note&)>& f, const char* label, bool done) {
    const auto s = fR->selected();
    if (s.empty()) return;
    for (int i : s) f(fR->notes[i]);
    if (done) fR->commit(label); else fR->commitLive(label, false);
  }
  void refresh() {
    const pr::Note* n = first();
    fCount->setText(countText("Select notes first."));
    fBody->setEnabled(n != nullptr);
    show(fCh, n ? std::round(pr::chanceOf(*n) * 100) : 100);
    for (auto& [k, b] : fRt) b->setOn((n ? pr::ratchetOf(*n) : 1) == k);
    const std::string cd = n ? pr::condOf(*n) : "";
    for (const auto& c : pr::conditions()) if (cd == c.id) fCd->setText(c.label);
  }
  View* fBody;
  Row fCh{};
  std::vector<std::pair<int, Button*>> fRt;
  Button* fCd = nullptr;
};

// ======================================================================= Slide and pressure
class SlideWindow : public NoteWindow {
 public:
  explicit SlideWindow(PianoRoll* r) : NoteWindow(r, PianoRoll::WSlide, "Slide and pressure", 330) {
    fBody = add<View>();
    fBody->gap(8);
    fSk = pick("Slide", "The pitch glides while the note plays. Drawn on the note as a line.", true);
    fSa = slider(fBody, "Range", 1, 24, 1, " st", "How far the slide goes, in semitones (12 = one octave)", [this](double v) { fA = v; set(true, false); }, [this] { fR->commitLive("Note slide", true); }, 62);
    fPk = pick("Pressure", "How hard the note is pressed over its length: a swell, a hump or a dip in its loudness.", false);
    fPd = slider(fBody, "Depth", 0, 100, 5, "%", "How strong the pressure shape is: 100 % goes down to silence at its low point", [this](double v) { fD = v / 100; set(false, false); },
                 [this] { fR->commitLive("Note pressure", true); }, 62);
    View* f = fBody->add<View>();
    f->row();
    f->add<Button>("Reset notes", [this] { fS = fP = ""; set(true, true); set(false, true); })->tip = "Remove slide and pressure from the selected notes";
    refresh();
    r->fWinRefresh[PianoRoll::WSlide] = [this] { refresh(); };
  }
  std::string describe() const override { return "slide"; }

 private:
  Button* pick(const char* name, const char* tip, bool slide) {
    View* r = fBody->add<View>();
    r->row().alignItems(1).gap(2);
    r->add<Label>(name, 1, Label::Lab)->width(66);
    Button* b = r->add<Button>("");
    b->grow();
    b->tip = tip;
    b->onClick = [this, b, slide] {
      std::vector<MenuItem> it;
      for (const auto& s : slide ? pr::slideShapes() : pr::pressShapes())
        it.push_back(choice(s.label, (slide ? fS : fP) == s.id, [this, slide, id = std::string(s.id)] { (slide ? fS : fP) = id; set(slide, true); }));
      openMenu(*window(), it, below(b));
    };
    return b;
  }
  void set(bool slide, bool done) {
    const auto s = fR->selected();
    if (s.empty()) return;
    const std::string id = slide ? fS : fP;
    for (int i : s) if (slide) pr::setSlideShape(fR->notes[i], id, fA); else pr::setPressShape(fR->notes[i], id, fD);
    const char* l = slide ? "Note slide" : "Note pressure";
    if (done) fR->commit(l); else fR->commitLive(l, false);
  }
  void refresh() {
    const auto s = fR->selected();
    fCount->setText(countText("Select notes first."));
    fBody->setEnabled(!s.empty());
    if (!s.empty()) { fS = pr::slideShapeOf(fR->notes[s[0]], &fA); fP = pr::pressShapeOf(fR->notes[s[0]], &fD); }
    show(fSa, fA);
    show(fPd, fD * 100);
    for (const auto& k : pr::slideShapes()) if (fS == k.id) fSk->setText(k.label);
    for (const auto& k : pr::pressShapes()) if (fP == k.id) fPk->setText(k.label);
  }
  View* fBody;
  Button *fSk = nullptr, *fPk = nullptr;
  Row fSa{}, fPd{};
  std::string fS, fP;
  double fA = 2, fD = 0.7;
};
// the docked window's top edge: drag = taller or shorter, double-click = the devices panel's height
class DockEdge : public View {
 public:
  explicit DockEdge(PianoRoll* r) : fR(r) {
    tip = "Drag to make the note editor taller or shorter. Double-click to give it the height of the devices panel";
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(node(), YGEdgeLeft, 0);
    YGNodeStyleSetPosition(node(), YGEdgeTop, 0);
    YGNodeStyleSetWidthPercent(node(), 100);
    height(5);
  }
  void hoverChanged() override { invalidate(); }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (hovered() || fDrag) c->drawRect(SkRect::MakeXYWH(0, 0, bounds().width(), 2), fillP(withAlpha(x.th.accent, 0.8f)));
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    const float y = winRect().top() + p.y();
    if (e.kind == PointerEvent::Down && e.button == 0) {
      if (e.clicks >= 2) { fR->setDockHeight(fR->screen()->devicesHeight ? fR->screen()->devicesHeight() : 262, true); return true; }
      fDrag = true; fY = y; fH = fR->winRect().height();  // what is shown: a low window can hold less than dockH
      return true;
    }
    if (e.kind == PointerEvent::Move && fDrag) { fR->setDockHeight(fH - (y - fY), false); return true; }
    if (e.kind == PointerEvent::Up && fDrag) { fDrag = false; fR->setDockHeight(fR->dockH, true); return true; }
    return false;
  }

 private:
  PianoRoll* fR;
  bool fDrag = false;
  float fY = 0, fH = 0;
};
}  // namespace

View* addDockEdge(PianoRoll* r) { return r->add<DockEdge>(r); }

// =====================================================================================================================
// the buttons
void PianoRoll::buildFxBar() {
  buildFxRow(false);
  buildFxRow(true);
}

namespace {
constexpr int kWinOrder[] = {PianoRoll::WFeel, PianoRoll::WChance, PianoRoll::WSlide, -1, PianoRoll::WSing};  // -1 = Generate
const char* winName(int w) { return w == PianoRoll::WFeel ? "Feel" : w == PianoRoll::WChance ? "Chance" : w == PianoRoll::WSlide ? "Slide" : w == PianoRoll::WSing ? "Sing" : "Generate"; }
const char* winTip(int w) {
  return w == PianoRoll::WFeel ? "Groove pool, humanize and the chords of the key"
       : w == PianoRoll::WChance ? "Make a note play only sometimes, as a roll of quick hits, or on certain passes of the loop"
       : w == PianoRoll::WSlide ? "Glide the pitch and shape the loudness of the selected notes"
       : w == PianoRoll::WSing ? "Sing to notes: hum a melody or chord, or beatbox a rhythm, and it is written into this clip"
                               : "Make drums, melodies, chords and basses";
}
// the docked row: it folds when it gets narrow
class FxBar : public Box {
 public:
  FxBar() : Box(Box::Chrome) {}
  std::function<void(float)> onWidth;
  void laidOut() override { if (const float w = bounds().width(); w != fW) { fW = w; onWidth(w); } }
 private:
  float fW = 0;
};
}  // namespace

void PianoRoll::buildFxRow(bool pic) {
  FxRow& f = fFx[pic];
  if (pic) {
    f.bar = add<PicBar>();
    YGNodeStyleSetPositionType(f.bar->node(), YGPositionTypeAbsolute);
    f.bar->setHidden(true);
  } else {
    FxBar* b = add<FxBar>();
    b->onWidth = [this](float w) { foldFx(fFx[0], w); };
    b->row().alignItems(1).gap(3).padding(0, 8);
    b->height(28);
    f.bar = b;
  }
  auto button = [&](const char* text, bool drop, int fold, std::function<void()> run, const char* tip) {
    Button* b = pic ? f.bar->add<PicPill>(Ic::None, text, drop, std::move(run)) : f.bar->add<Button>(std::string(text) + (drop ? " ▾" : ""), std::move(run));
    b->tip = tip;
    f.items.push_back({b, 0, fold});
    return b;
  };
  auto space = [&](int fold) {
    View* v = pic ? f.bar->add<PicSep>() : f.bar->add<View>();
    if (!pic) v->width(8);
    f.items.push_back({v, pic ? 7.f : 8.f, fold});
  };
  auto slider = [&](const char* name, float w, int fold, const char* tip) {
    Slider* s = f.bar->add<Slider>(w);
    s->setLook(Slider::Flat, name);
    s->tip = tip;
    s->defaultValue = 0;
    s->onDone = [this] { fQuant.edit(true); };
    f.items.push_back({s, w, fold});
    return s;
  };
  // ---- quantize: always there
  f.go = button("Quantize", false, 0, [this] { quantize(); }, "Quantize the selected notes, or all, with the grid, strength and swing beside it");
  f.go->cmd = "note.quantize";
  f.grid = button("1/16", true, 0, nullptr, "The grid the notes go to");
  f.grid->onClick = [this, &f, pic] { openMenu(*window(), gridItems(), below(f.grid, pic ? 4 : 2)); };
  f.strength = slider("Strength", 150, 0, "How far the notes go from where they were played (0 %) to the grid (100 %). You hear it while you drag");
  f.strength->onChange = [this](float v) { fQuant.setStrength((int)std::lround(v * 100), false); };
  f.swing = slider("Swing", 110, 3, "Every second grid line comes later: 50 % is straight, 67 % a triplet shuffle");
  f.swing->onChange = [this](float v) { q.sw = 50 + (int)std::lround(v * 25); fQuant.moved(false); };
  f.adv = button("Advanced", false, 0, [this] { openQuantize(); }, "Everything else for quantizing: a picture of what happens, grooves, feel, lengths and ready-made settings");
  f.adv->cmd = "note.quantizeWindow";
  space(0);
  // ---- the rest
  Button* sh = button("Shape", true, 2, nullptr, "Strum chords, flip pitches, reverse, or move an octave up or down");
  sh->onClick = [this, sh, pic] { openMenu(*window(), shapeItems(), below(sh, pic ? 4 : 2)); };
  f.stamp = button("Chord: none", pic, 2, nullptr, "Chord: Draw and Paint write a whole chord with one click");
  f.stamp->onClick = [this, &f, pic] { openMenu(*window(), stampItems(), below(f.stamp, pic ? 4 : 2)); };
  if (!pic) fLockBtn = button("Scale lock", false, 2, [this] { scaleLock = !scaleLock; refreshBar(); }, "Scale lock: new and moved notes, and the keyboard piano, stay on the notes of the key");
  space(1);
  for (int w : kWinOrder) {
    Button* b = button(winName(w), false, 1, [this, w] { openFx(w); }, winTip(w));
    if (w >= 0) f.win[w] = b;
  }
  f.more = button("More", true, 0, nullptr, "The tools there is no room for here");
  f.more->onClick = [this, &f, pic] { openMenu(*window(), moreItems(), below(f.more, pic ? 4 : 2)); };
  f.more->setHidden(true);
}

void PianoRoll::openFx(int w) {
  if (w == WFeel) openFeel(fWin[WFeel] ? -1 : 0);
  else if (w == WChance) openChance();
  else if (w == WSlide) openSlide();
  else if (w == WSing) openSing();
  else runCommand("note.generate");
}

float PianoRoll::fxWidth(const FxRow& f, int fold) const {
  const bool pic = &f == &fFx[1];
  float w = pic ? 13 : 16;
  int n = 0;
  for (const auto& i : f.items) {
    if (i.v == f.more ? !fold : i.fold && i.fold <= fold) continue;
    w += i.w > 0 ? i.w : pic ? static_cast<PicPill*>(i.v)->wantW() : static_cast<Button*>(i.v)->label()->measure(1e4f, false, 1e4f, false).width() + 18;
    ++n;
  }
  return w + (pic ? 4.f : 3.f) * std::max(0, n - 1);
}
void PianoRoll::foldFx(FxRow& f, float room) {
  int fold = 0;
  while (fold < 3 && fxWidth(f, fold) > room) ++fold;
  if (fold == f.fold) return;
  f.fold = fold;
  for (const auto& i : f.items) i.v->setHidden(i.v == f.more ? !fold : i.fold && i.fold <= fold);
  refreshFxBar();
}
float PianoRoll::fxBarWidth() const { return fxWidth(fFx[1], fFx[1].fold); }
View* PianoRoll::fxAnchor(int w) const { const FxRow& f = fFx[inClip]; return f.win[w]->hidden() ? f.more : f.win[w]; }

std::vector<MenuItem> PianoRoll::moreItems() {
  std::vector<MenuItem> it;
  if (fFx[inClip].fold >= 2) {
    MenuItem a, b, c;
    a.label = "Shape"; a.kids = shapeItems();
    b.label = std::string("Chord: ") + pr::stampNames()[opts.stamp]; b.kids = stampItems();
    c.label = "Scale lock"; c.check = true; c.checked = scaleLock; c.run = [this] { scaleLock = !scaleLock; refreshBar(); };
    it = {a, b, c};
  }
  for (int w : kWinOrder) {
    MenuItem m; m.label = winName(w); m.sub = winTip(w); m.check = w >= 0; m.checked = w >= 0 && fWin[w];
    m.run = [this, w] { openFx(w); };
    it.push_back(m);
  }
  return it;
}

std::vector<MenuItem> PianoRoll::gridItems() {
  std::vector<MenuItem> it;
  for (int v : {0, 4, 8, 16, 32, 64}) {
    MenuItem m; m.label = v ? "1/" + std::to_string(v) : "Same as Snap"; m.check = true; m.checked = q.src == 0 && q.g == v;
    m.run = [this, v] { q.src = 0; q.g = v; fQuant.moved(); };
    it.push_back(m);
  }
  MenuItem line; line.label = "-";
  it.push_back(line);
  for (auto [k, l] : {std::pair{'s', "Straight"}, {'t', "Triplet"}, {'d', "Dotted"}, {'a', "Auto: straight or triplet, beat by beat"}}) {
    MenuItem m; m.label = l; m.check = true; m.checked = q.src == 0 && q.g && q.mod == k;
    m.run = [this, k = k] { q.src = 0; q.mod = k; if (!q.g) q.g = pr::nearestGrid(snapStep()); fQuant.moved(); };
    it.push_back(m);
  }
  return it;
}

void PianoRoll::refreshQuant() {
  std::string g = q.src == 1 ? std::string(pr::grooves()[std::clamp(q.gv, 0, (int)pr::grooves().size() - 1)].name) : q.src == 2 ? std::string("Track") : pr::gridName(q, snapStep());
  const int str = fQuant.str;
  const bool open = fQWin && window() && window()->hasLayer(fQWin);
  for (FxRow& f : fFx) {
    if (!f.bar) continue;
    f.grid->setText(f.bar == fFx[0].bar ? g + " ▾" : g);
    f.strength->setValue(str / 100.f);
    f.strength->setRead(std::to_string(str) + " %");
    f.swing->setValue((q.sw - 50) / 25.f);
    f.swing->setRead(std::to_string(q.sw) + " %");
    f.adv->setOn(open);
  }
}

void PianoRoll::refreshFxBar() {
  if (!fFx[1].bar) return;
  refreshQuant();
  const std::string st = std::string("Chord: ") + pr::stampNames()[opts.stamp];
  for (FxRow& f : fFx) {
    f.stamp->setText(st);
    f.stamp->setOn(opts.stamp > 0);
    bool in = f.fold >= 2 && opts.stamp > 0;  // something on behind More
    for (int i = 0; i < kWins; ++i) { f.win[i]->setOn(fWin[i]); in |= f.fold >= 1 && fWin[i]; }
    f.more->setOn(in);
  }
  fLockBtn->setOn(scaleLock);
  if (!inClip) foldFx(fFx[0], fFx[0].bar->bounds().width());
}

std::vector<MenuItem> PianoRoll::shapeItems() {
  using F = pr::Fx;
  static const std::pair<const char*, F> L[] = {{"Strum", F::Strum}, {"Flip upside down", F::Flip}, {"Reverse", F::Reverse}, {"Octave up", F::OctaveUp}, {"Octave down", F::OctaveDown}};
  std::vector<MenuItem> it;
  for (auto [l, f] : L) { MenuItem m; m.label = l; m.run = [this, f = f] { noteFx(f); }; it.push_back(m); }
  return it;
}

void PianoRoll::runCommand(const char* id) { if (fS->runCmd) fS->runCmd(id); }

void PianoRoll::openFeel(int tab) {
  if (fWin[WFeel]) { static_cast<FeelWindow*>(fWin[WFeel])->closeMe(); return; }
  if (!window() || clipId.empty()) return;
  const SkRect r = winRect();
  fWin[WFeel] = window()->openLayer(std::make_unique<FeelWindow>(this, tab), {std::max(4.f, r.right() - 456), std::max(4.f, r.top() + 4)}, false, false);
  refreshBar();
}
void PianoRoll::openChance() {
  if (fWin[WChance]) { static_cast<ChanceWindow*>(fWin[WChance])->closeMe(); return; }
  if (!window() || clipId.empty()) return;
  fWin[WChance] = window()->openLayer(std::make_unique<ChanceWindow>(this), below(fxAnchor(WChance), 6), false, false);
  refreshBar();
}
void PianoRoll::openSlide() {
  if (fWin[WSlide]) { static_cast<SlideWindow*>(fWin[WSlide])->closeMe(); return; }
  if (!window() || clipId.empty()) return;
  fWin[WSlide] = window()->openLayer(std::make_unique<SlideWindow>(this), below(fxAnchor(WSlide), 6), false, false);
  refreshBar();
}

// =====================================================================================================================
// live edits
void PianoRoll::commitLive(const char* label, bool done) {
  song::Song* S = fS->song();
  if (!S || clipId.empty()) return;
  if (fLiveLabel != label || S->store().seq() != fLiveSeq) { S->endGesture(); fLiveLabel = label; fLiveAt = 0; }
  fCanvas->invalidate();
  if (!done && nowS() - fLiveAt < 0.15) return;  // drawn now, heard with the next one
  write(label, true);
  fLiveAt = nowS();
  fLiveSeq = S->store().seq();
  if (done) { S->endGesture(); fLiveLabel.clear(); }
}

void PianoRoll::setLiveQuant(int v, bool done) {
  song::Song* S = fS->song();
  v = std::clamp(v, 0, 100);
  if (!S || clipId.empty() || (v == liveQuant && !done)) return;
  if (v == liveQuant && fLiveLabel != "Live quantize") return;
  liveQuant = v;
  notes = pr::played(notes, {});
  if (v > 0) {
    prepareQuantize();
    pr::QOpts o = q;
    o.str = v;
    o.st = true;
    notes = pr::quantize(notes, {}, o, snapStep(), &quantizeStrums);
    q.str = v;  // what Q uses
  }
  commitQuant("Live quantize", v, done);
}

void PianoRoll::commitQuant(const char* label, int amount, bool done) {
  song::Song* S = fS->song();
  if (!S || clipId.empty()) return;
  if (amount >= 0) liveQuant = amount;
  const int v = liveQuant;
  // the amount goes into the clip in the same undo step as the notes
  const auto stats0 = stats.commits;
  commitLive(label, false);
  if (stats.commits != stats0 || done) {
    if (stats.commits == stats0) write(label, true);
    if (amount >= 0) {
      fCommitting = true;
      S->editClip(clipId, label, [v](Value& c) { c = v ? fm::objWith(c, fm::key("lq"), Value::num(v)) : fm::objWithout(c, fm::key("lq")); return true; }, true);
      fCommitting = false;
    }
    fLiveSeq = S->store().seq();
  }
  if (done) { S->endGesture(); fLiveLabel.clear(); }
  refreshBar();
}

// =====================================================================================================================
// the controller lane
void PianoRoll::loadLane() {
  song::Song* S = fS->song();
  Value c = S && !clipId.empty() ? S->clipValue(clipId) : Value();
  const Value lq = c.get("lq"), br = c.get("pbr");
  const int l = lq.isNum() ? std::clamp((int)lq.num(), 0, 100) : 0;
  bendRange = br.isNum() && br.num() > 0 ? (int)br.num() : 2;
  ccPts.clear();
  if (laneKey != "vel") {
    const Value p = c.get("cc").get(laneKey.c_str());
    for (size_t i = 0; i < p.size(); ++i) {
      const Value b = p.at(i).get("b"), v = p.at(i).get("v");
      if (b.isNum() && v.isNum()) ccPts.push_back({b.num(), std::clamp(v.num(), 0.0, 1.0)});
    }
  }
  if (l != liveQuant) { liveQuant = l; refreshFxBar(); }
}

void PianoRoll::setLane(const std::string& k) {
  laneKey = k;
  velLane = true;
  loadLane();
  refreshBar();
  fCanvas->invalidate();
}

void PianoRoll::laneMenu(SkPoint at) {
  song::Song* S = fS->song();
  const Value cc = S ? S->clipValue(clipId).get("cc") : Value();
  auto used = [&](const std::string& k) { return cc.isObj() && cc.get(k.c_str()).size() > 0; };
  auto row = [&](const std::string& k) { return choice((used(k) ? "● " : "") + pr::ccName(k), k == laneKey, [this, k] { setLane(k); }); };
  auto head = [](const char* l) { MenuItem m; m.label = l; m.head = true; return m; };
  std::vector<MenuItem> it;
  std::vector<std::string> all = {"pb"};
  for (int i = 0; i < 128; ++i) all.push_back(std::to_string(i));
  bool any = false;
  for (const auto& k : all) if (used(k)) { if (!any) it.push_back(head("Used in this clip")); any = true; it.push_back(row(k)); }
  if (any) it.push_back({"-"});
  it.push_back(head("Common"));
  for (const auto& k : pr::ccCommon()) it.push_back(row(k));
  it.push_back({"-"});
  MenuItem a;
  a.label = "All controllers";
  for (int g = 0; g < 128; g += 16) {
    MenuItem m;
    m.label = "CC " + std::to_string(g) + " to " + std::to_string(g + 15);
    for (int i = g; i < g + 16; ++i) m.kids.push_back(row(std::to_string(i)));
    a.kids.push_back(m);
  }
  it.push_back(a);
  if (laneKey != "vel" && !ccPts.empty()) {
    it.push_back({"-"});
    MenuItem m;
    m.label = "Clear this lane";
    m.danger = true;
    m.run = [this] { ccPts.clear(); commitLane(); };
    it.push_back(m);
  }
  openMenu(*window(), it, at);
}

void PianoRoll::commitLane() {
  song::Song* S = fS->song();
  if (!S || clipId.empty() || laneKey == "vel") return;
  std::vector<Value> p;
  for (auto [b, v] : ccPts) {
    fm::ObjBuilder o;
    o.set(fm::key("b"), Value::num(std::round(b * 1e5) / 1e5));
    o.set(fm::key("v"), Value::num(std::round(v * 1e4) / 1e4));
    p.push_back(o.build());
  }
  const fm::KeyId k = fm::key(laneKey.c_str());
  fCommitting = true;
  S->editClip(clipId, "Draw a controller", [&](Value& c) {
    Value cc = c.get("cc").isObj() ? c.get("cc") : fm::emptyObj();
    cc = p.empty() ? fm::objWithout(cc, k) : fm::objWith(cc, k, fm::makeArr(std::move(p)));
    c = cc.size() ? fm::objWith(c, fm::key("cc"), cc) : fm::objWithout(c, fm::key("cc"));
    return true;
  });
  fS->edited(true);
  fCommitting = false;
  fCanvas->invalidate();
}

SkRect PrCanvas::laneBtn() const { return SkRect::MakeXYWH(bounds().width() - 158, gridBottom() + 6, 148, 18); }

void PrCanvas::drawCc(SkCanvas* c, const Ctx& x) {
  const float top = gridBottom(), W = bounds().width(), h = laneH();
  const SkColor col = pr::ccColor(fR->laneKey);
  const auto& P = fR->ccPts;
  auto Y = [&](double v) { return top + 6 + float(1 - v) * (h - 12); };
  c->save();
  c->clipRect(SkRect::MakeLTRB(KEYW, top + 1, W, bounds().height()));
  const double rest = pr::ccRest(fR->laneKey);
  if (rest == 0.5) c->drawRect(SkRect::MakeXYWH(KEYW, std::round(Y(0.5)), W - KEYW, 1), fillP(0x1fffffff));
  SkPaint line = lineP(col, 2);
  line.setAntiAlias(true);
  if (P.empty()) {
    line.setColor(withAlpha(col, 0.35f));
    c->drawLine(KEYW, Y(rest), W, Y(rest), line);
  } else {
    SkPath p;
    p.moveTo(KEYW, Y(P.front().second));
    for (auto [b, v] : P) p.lineTo(xOf(b), Y(v));
    p.lineTo(W, Y(P.back().second));
    c->drawPath(p, line);
    p.lineTo(W, top + h);
    p.lineTo(KEYW, top + h);
    p.close();
    c->drawPath(p, fillP(withAlpha(col, 0.16f)));
    if (ppb >= 20) for (auto [b, v] : P) if (const float px = xOf(b); px > KEYW - 3 && px < W + 3) c->drawCircle(px, Y(v), 2.2f, fillP(col));
  }
  if (fR->laneKey == "pb") {
    textAt(c, x, "+" + std::to_string(fR->bendRange) + " st", KEYW + 4, top + 14, 9, 0x73ffffff);
    textAt(c, x, "-" + std::to_string(fR->bendRange) + " st", KEYW + 4, top + h - 6, 9, 0x73ffffff);
  }
  c->restore();
}

void PianoRoll::setDockHeight(float h, bool save) {
  dockH = std::clamp(h, 150.f, std::max(150.f, fS->winRect().height() - 90));
  if (!inClip) height(dockH);
  relayout();
  fCanvas->invalidate();
  if (save) settingsChanged();
}

}  // namespace fn::ui
