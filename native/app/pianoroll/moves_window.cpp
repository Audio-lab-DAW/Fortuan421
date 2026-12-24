// Fortuan Native: the small windows for the moves of note_moves.h (Ilja's picks 20, 21, 22 and 27 of 24 Dec 2026) and the
// little box that takes a typed velocity (11). The edit itself is MoveEdit (moves_edit.h).
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "arrange/arrange.h"
#include "pianoroll/note_bars.h"
#include "pianoroll/note_window.h"
#include "pianoroll/piano_roll.h"
#include "pianoroll/tick_line.h"

namespace fn::ui {

// ======================================================================= the edit
namespace {
constexpr size_t kMostSteps = 60;

bool same(const std::vector<pr::Note>& a, const std::vector<pr::Note>& b) {
  if (a.size() != b.size()) return false;
  auto eq = [](double x, double y) { return std::fabs(x - y) < 1e-5; };
  for (size_t i = 0; i < a.size(); ++i)
    if (a[i].p != b[i].p || a[i].m != b[i].m || a[i].part != b[i].part || !eq(a[i].s, b[i].s) || !eq(a[i].l, b[i].l) || std::fabs(a[i].v - b[i].v) > 1e-3) return false;
  return true;
}
// in the order the song keeps them (PianoRoll::write)
void inOrder(std::vector<pr::Note>& ns, std::vector<char>& sel) {
  std::vector<size_t> o(ns.size());
  for (size_t i = 0; i < o.size(); ++i) o[i] = i;
  std::stable_sort(o.begin(), o.end(), [&](size_t a, size_t b) {
    const pr::Note &x = ns[a], &y = ns[b];
    return x.s != y.s ? x.s < y.s : x.p != y.p ? x.p < y.p : x.part < y.part;
  });
  std::vector<pr::Note> n;
  std::vector<char> s;
  for (size_t i : o) { n.push_back(ns[i]); s.push_back(sel[i]); }
  ns = std::move(n);
  sel = std::move(s);
}
std::string clipsOf(const PianoRoll* r) {
  std::string s;
  for (const auto& p : r->parts) s += p.clipId + " ";
  return s;
}
}  // namespace

const char* MoveEdit::label() const { return kind == Arpeggio ? "Arpeggiate" : kind == Shuffle ? "Shuffle notes" : kind == Speed ? "Speed up / slow down" : "Flam and grace notes"; }

void MoveEdit::drop() {
  fBase.clear();
  fBaseSel.clear();
  fSteps.clear();
  fNow = {};
  order = {};
  curve.x = curve.y = 0.5;
  fChords = fNoRoom = 0;
  fLive = false;
}

void MoveEdit::take() {
  if (!fBase.empty()) return;
  fBase = fR->notes;
  fBaseSel = fR->sel;
  fBaseSel.resize(fBase.size(), 0);
  fClips = clipsOf(fR);
  fLoads = fR->stats.loads;
}

void MoveEdit::start(Kind k) {
  kind = k;
  drop();
}

void MoveEdit::apply(bool done) {
  song::Song* S = fR->screen()->song();
  if (!S || kind == None || fR->notes.empty()) return;
  take();
  std::vector<pr::Note> ns = fBase;
  std::vector<char> sel = fBaseSel;
  const double bpm = S->tempo.bpmAt(fR->clipStart);
  fChords = fNoRoom = 0;
  if (kind == Speed) pr::warp(ns, sel, curve);  // one curve over all of them, in several clips too
  else pr::eachPart(ns, sel, [&](std::vector<pr::Note>& n, std::vector<char>& s) {
    if (kind == Arpeggio) fChords += pr::arpeggiate(n, s, arp);
    else if (kind == Shuffle) pr::shuffle(n, s, order);
    else fNoRoom += pr::flam(n, s, flam, bpm, n.empty() ? 0 : fR->partAt(n[0].part).from());
  });
  inOrder(ns, sel);
  if (!fLive && same(ns, fR->notes)) return;  // nothing to write, no undo step
  fNow = Step{ns, sel, arp, flam, curve, order};
  fMine = true;
  fR->notes = std::move(ns);
  fR->sel = std::move(sel);
  fR->commitLive(label(), done);
  fMine = false;
  fLive = !done;
  if (done) {
    fSteps.push_back(fNow);
    if (fSteps.size() > kMostSteps) fSteps.erase(fSteps.begin());
  }
}

void MoveEdit::again(What w) {
  take();
  (w == Pitches ? order.pitch : w == Loudness ? order.vel : order.len) = ++fSeed;
  apply(true);
}

void MoveEdit::straight() {
  curve.x = curve.y = 0.5;
  apply(true);
}

void MoveEdit::putBack() {
  if (fBase.empty()) return;
  order = {};
  curve.x = curve.y = 0.5;
  fChords = fNoRoom = 0;
  if (!fLive && same(fBase, fR->notes)) return;
  fMine = true;
  fR->notes = fBase;
  fR->sel = fBaseSel;
  fR->commit("Put the notes back");
  fMine = false;
  fLive = false;
}

bool MoveEdit::changed() {
  if (fMine || fBase.empty()) return false;
  const bool loaded = fR->stats.loads != fLoads;  // undo, redo: the notes come from the song
  fLoads = fR->stats.loads;
  std::vector<char> now = fR->sel;
  now.resize(fR->notes.size(), 0);
  auto here = [&](const std::vector<pr::Note>& n, const std::vector<char>& s) { return same(n, fR->notes) && (loaded || s == now); };
  auto back = [&](const std::vector<char>& s) {
    if (s == now) return;
    fMine = true;
    fR->sel = s;
    fR->notesChanged();
    fMine = false;
  };
  if (fClips == clipsOf(fR)) {
    if (fLive && here(fNow.notes, fNow.sel)) return false;  // a control is still moving
    for (size_t i = fSteps.size(); i-- > 0;) {
      const Step& k = fSteps[i];
      if (!here(k.notes, k.sel)) continue;
      arp = k.arp; flam = k.flam; curve = k.curve; order = k.order;
      back(std::vector<char>(k.sel));
      return false;
    }
    if (here(fBase, fBaseSel)) {
      order = {};
      curve.x = curve.y = 0.5;
      back(std::vector<char>(fBaseSel));
      return false;
    }
  }
  drop();
  return true;
}

std::pair<double, double> MoveEdit::span() const {
  const std::vector<pr::Note>& ns = fBase.empty() ? fR->notes : fBase;
  const std::vector<char>& sel = fBase.empty() ? fR->sel : fBaseSel;
  const bool some = std::find(sel.begin(), sel.end(), 1) != sel.end();
  double a = 1e18, z = -1e18;
  for (size_t i = 0; i < ns.size(); ++i)
    if (!some || (i < sel.size() && sel[i])) { a = std::min(a, ns[i].s); z = std::max(z, ns[i].s + ns[i].l); }
  return z > a ? std::pair{a, z} : std::pair{0.0, 0.0};
}

// ======================================================================= the windows
namespace {
constexpr float kMovesW = 390;
const char* titleOf(MoveEdit::Kind k) { return k == MoveEdit::Arpeggio ? "Arpeggiate" : k == MoveEdit::Shuffle ? "Shuffle" : k == MoveEdit::Speed ? "Speed up / slow down" : "Flam and grace notes"; }

class MovesWindow : public NoteWindow {
 public:
  MovesWindow(PianoRoll* r, MoveEdit::Kind k) : NoteWindow(r, PianoRoll::WMoves, titleOf(k), kMovesW), fE(r->moves()) {
    fE.start(k);
    fBody = add<View>();
    fBody->gap(8);
    if (k == MoveEdit::Arpeggio) arp();
    else if (k == MoveEdit::Shuffle) shuffle();
    else if (k == MoveEdit::Speed) speed();
    else flam();
    View* row = add<View>();
    row->row().alignItems(1).gap(6);
    fInfo = row->add<Label>("", 1, Label::Mut);
    fInfo->grow();
    fBack = row->add<Button>("Put back", [this] { fE.putBack(); refresh(); });
    fBack->tip = "The notes go back to how they were";
    r->fWinRefresh[PianoRoll::WMoves] = [this] { fE.changed(); refresh(); };
    refresh();
  }
  std::string describe() const override { return "note moves"; }

 private:
  void arp() {
    keys({{"Up", "From the lowest note to the highest"}, {"Down", "From the highest note to the lowest"}, {"Up + down", "Up, then down again"}, {"As played", "In the order the notes start"}}, fOrder,
         [this](int i) { fE.arp.order = i; use(true); });
    keys({{"1/4", ""}, {"1/8", ""}, {"1/8T", ""}, {"1/16", ""}, {"1/16T", ""}, {"1/32", ""}}, fStep, [this](int i) { fE.arp.step = kStep[i]; use(true); });
    for (Button* b : fStep) b->tip = "How long from one note to the next";
    fGate = slider(fBody, "Length", 10, 200, 5, "%", "How long each note lasts: 100 % reaches the next one", [this](double v) { fE.arp.gate = (int)v; use(false); }, [this] { use(true); });
  }
  void shuffle() {
    std::vector<Button*> b;
    keys({{"Pitches", "The notes keep their places and swap their pitches"}, {"Velocities", "The notes swap how hard they play"}, {"Lengths", "The notes swap how long they are"}}, b,
         [this](int i) { fE.again((MoveEdit::What)i); refresh(); });
    fMix = b;
  }
  void speed() {
    fAmount = slider(fBody, "Slower / faster", -100, 100, 1, "%", "Left: slower towards the end. Right: faster towards the end. Or drag the dot of the curve over the notes",
                     [this](double v) { fE.curve.amount(v / 100); use(false); }, [this] { use(true); });
    std::vector<Button*> b;
    keys({{"Slow down", "The notes get slower towards the end"}, {"Even", "As they were"}, {"Speed up", "The notes get faster towards the end"}}, b, [this](int i) { fE.curve.amount((i - 1) * 0.5); use(true); });
    fTick = fBody->add<TickLine>("Lengths too");
    fTick->onClick = [this] { fE.curve.lengths = !fE.curve.lengths; use(true); };
  }
  void flam() {
    keys({{"1 note", ""}, {"2 notes", ""}, {"3 notes", ""}, {"4 notes", ""}}, fCount, [this](int i) { fE.flam.count = i + 1; use(true); });
    for (Button* b : fCount) b->tip = "How many small notes come before each note";
    fEarly = slider(fBody, "Early", 5, 80, 1, " ms", "How far the small notes are apart, and before the note", [this](double v) { fE.flam.early = v; use(false); }, [this] { use(true); });
    fSoft = slider(fBody, "Velocity", 10, 100, 1, "%", "How hard the small notes play, against the note itself", [this](double v) { fE.flam.soft = (int)v; use(false); }, [this] { use(true); });
    if (!fR->drums()) {
      fSemis = slider(fBody, "Pitch", -12, 12, 1, " st", "Where the small notes come from: 0 is the note's own pitch", [this](double v) { fE.flam.semis = (int)v; use(false); }, [this] { use(true); });
    } else fE.flam.semis = 0;
  }
  void keys(std::vector<std::pair<const char*, const char*>> names, std::vector<Button*>& keep, std::function<void(int)> f) {
    View* r = fBody->add<View>();
    r->row().gap(3);
    for (int i = 0; i < (int)names.size(); ++i) {
      Button* b = r->add<Button>(names[(size_t)i].first, [f, i] { f(i); });
      b->grow();
      b->tip = names[(size_t)i].second;
      keep.push_back(b);
    }
  }
  void use(bool done) {
    fE.apply(done);
    refresh();
  }
  void refresh() {
    for (int i = 0; i < (int)fOrder.size(); ++i) fOrder[(size_t)i]->setOn(fE.arp.order == i);
    for (int i = 0; i < (int)fStep.size(); ++i) fStep[(size_t)i]->setOn(std::fabs(fE.arp.step - kStep[i]) < 1e-6);
    for (int i = 0; i < (int)fCount.size(); ++i) fCount[(size_t)i]->setOn(fE.flam.count == i + 1);
    for (int i = 0; i < (int)fMix.size(); ++i) fMix[(size_t)i]->setOn((i == 0 ? fE.order.pitch : i == 1 ? fE.order.vel : fE.order.len) != 0);
    if (fGate.s) show(fGate, fE.arp.gate);
    if (fAmount.s) show(fAmount, std::round(fE.curve.amount() * 100));
    if (fTick) fTick->setOn(fE.curve.lengths);
    if (fEarly.s) { show(fEarly, fE.flam.early); show(fSoft, fE.flam.soft); }
    if (fSemis.s) show(fSemis, fE.flam.semis);
    const int n = fR->selCount();
    std::string say = "Works on " + (n ? std::to_string(n) + " selected note" + (n == 1 ? "" : "s") : "all notes") + ".";
    if (fR->notes.empty()) say = "This clip has no notes.";
    else if (fE.kind == MoveEdit::Arpeggio && fE.chords()) say = std::to_string(fE.chords()) + (fE.chords() == 1 ? " chord" : " chords") + " arpeggiated.";
    else if (fE.kind == MoveEdit::Arpeggio && !fE.made()) say = "Select notes that sound together.";
    else if (fE.kind == MoveEdit::Shuffle && fE.made()) say = "Click again for another order.";
    else if (fE.kind == MoveEdit::Flam && fE.noRoom()) say = std::to_string(fE.noRoom()) + (fE.noRoom() == 1 ? " note has" : " notes have") + " no room before " + (fE.noRoom() == 1 ? "it." : "them.");
    fInfo->setText(say);
    fBack->setEnabled(fE.made());
    if (fE.kind == MoveEdit::Speed) for (PrCanvas* q : fR->canvases()) q->invalidate();
  }
  static constexpr double kStep[] = {1, .5, 1 / 3.0, .25, 1 / 6.0, .125};
  MoveEdit& fE;
  View* fBody = nullptr;
  std::vector<Button*> fOrder, fStep, fCount, fMix;
  Row fGate{}, fAmount{}, fEarly{}, fSoft{}, fSemis{};
  TickLine* fTick = nullptr;
  Label* fInfo = nullptr;
  Button* fBack = nullptr;
};

// one number, typed: it closes with Enter, Escape or a click beside it
class VelocityBox : public Box {
 public:
  VelocityBox(PianoRoll* r, int now) : Box(Box::Panel, 6, true), fR(r) {
    row().alignItems(1).gap(8).padding(8);
    add<Label>("Velocity", 1, Label::Lab);
    field = add<TextField>(std::to_string(now), "Velocity", 52.f);
    add<Label>("0 to 127, or +10", 1, Label::Mut);
    field->onEnter = [this](const std::string& t) { take(t); };
  }
  bool key(const KeyEvent& e) override {
    if (!e.down || e.key != Key::Escape) return false;
    leave();
    return true;
  }
  std::string describe() const override { return "velocity"; }
  TextField* field;

 private:
  void take(const std::string& t) {
    PianoRoll* r = fR;
    if (const auto d = pr::readStep(t, false)) r->typeVelocity(*d, true);
    else {
      char* e = nullptr;
      const double v = std::strtod(t.c_str(), &e);
      if (e == t.c_str() || !(v >= 0 && v <= 127)) { window()->notify("“" + t + "” is not a velocity. Try a number from 0 to 127, or +10.", 0); return; }
      r->typeVelocity(v, false);
      r->lastVel = std::clamp(v / 127, 1 / 127.0, 1.0);
    }
    leave();
  }
  void leave() {
    PianoRoll* r = fR;
    window()->closeLayer(this);
    r->canvas()->focus();
  }
  PianoRoll* fR;
};
}  // namespace

std::vector<MenuItem> PianoRoll::moveItems() {
  using K = MoveEdit;
  std::vector<MenuItem> it;
  auto add = [&](const char* l, MoveEdit::Kind k, int what) { MenuItem m; m.label = l; m.run = [this, k, what] { openMoves(k, what); }; it.push_back(std::move(m)); };
  add("Arpeggiate...", K::Arpeggio, 0);
  add("Shuffle pitches...", K::Shuffle, K::Pitches);
  add("Shuffle velocities...", K::Shuffle, K::Loudness);
  add("Shuffle lengths...", K::Shuffle, K::Lengths);
  add("Speed up / slow down...", K::Speed, 0);
  add("Flam and grace notes...", K::Flam, 0);
  return it;
}

void PianoRoll::openMoves(MoveEdit::Kind k, int what) {
  if (!window() || clipId.empty()) return;
  if (MovesWindow* w = static_cast<MovesWindow*>(fWin[WMoves])) {
    if (fMoves.kind == k) {
      const bool front = window()->bringBack(w);
      if (k == MoveEdit::Shuffle) { fMoves.again((MoveEdit::What)what); notesChanged(); }
      else if (!front) w->closeMe();
      return;
    }
    w->closeMe();
  }
  if (notes.empty()) { window()->notify("There are no notes here yet.", 0); return; }
  const SkRect r = winRect();
  fWin[WMoves] = window()->openLayer(std::make_unique<MovesWindow>(this, k), {std::max(4.f, r.right() - kMovesW - 16), std::max(4.f, r.top() + 4)}, false, false);
  // the notes change at once, with the settings used last; the speed waits for its curve
  if (k == MoveEdit::Shuffle) fMoves.again((MoveEdit::What)what);
  else if (k != MoveEdit::Speed) fMoves.apply(true);
  if (fWinRefresh[WMoves]) fWinRefresh[WMoves]();
  refreshBar();
}

void PianoRoll::openTypeVelocity() {
  if (!window() || clipId.empty()) return;
  const std::vector<int> s = selected();
  if (s.empty()) { window()->notify("Select notes first, then type their velocity.", 0); return; }
  const pr::Note& n = notes[(size_t)s[0]];
  const PrCanvas* q = canvasOf(partAt(n.part).clipId);
  if (!q) q = canvas();
  const SkRect in = q->winRect(), box = q->noteRect(n);
  const float x = std::clamp(in.left() + box.left(), in.left() + q->KEYW, std::max(in.left() + q->KEYW, in.right() - 230));
  const float y = std::clamp(in.top() + box.top() - 48, in.top() + PrCanvas::RUL, std::max(in.top() + PrCanvas::RUL, in.top() + q->gridBottom() - 44));
  auto b = std::make_unique<VelocityBox>(this, (int)std::lround(n.v * 127));
  TextField* f = b->field;
  window()->openLayer(std::move(b), {x, y}, false, true);
  f->focus();
  f->selectAll();
}

}  // namespace fn::ui
