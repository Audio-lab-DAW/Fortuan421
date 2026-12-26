// Fortuan Native: the Automation editor, on its lane in the arrangement. See auto_editor.h.
#include "arrange/auto_editor.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>

#include "arrange/arrange.h"
#include "arrange/auto_bend.h"
#include "arrange/auto_tile.h"
#include "arrange/draw_util.h"
#include "arrange/lane_hand.h"
#include "arrange/shapes_window.h"
#include "include/core/SkPath.h"
#include "song/shape.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
using song::Pt;
using Dots = std::vector<Pt>;
const char* kStep = "Automation editor";
constexpr double kJump = 1e-3;                 // beats between the two dots of a jump
constexpr double kLeast = 1 / 16.0;            // the shortest range
constexpr float kPad = 12, kGapT = 6;

Pt P(double b, double v, std::string s = "", double c = 0) { Pt p; p.b = b; p.v = v; p.s = std::move(s); p.c = c; return p; }

bool same(const Dots& a, const Dots& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (std::fabs(a[i].b - b[i].b) > 1e-6 || std::fabs(a[i].v - b[i].v) > 1e-6 || std::fabs(a[i].c - b[i].c) > 1e-6 || a[i].s != b[i].s) return false;
  return true;
}

// a number as short as it can be: "4", "2.5"
std::string num(double v, int dec = 2) {
  char t[32];
  std::snprintf(t, sizeof t, "%.*f", dec, v);
  std::string s = t;
  if (s.find('.') != std::string::npos) { while (s.back() == '0') s.pop_back(); if (s.back() == '.') s.pop_back(); }
  if (s == "-0") s = "0";
  return s[0] == '-' ? "\xE2\x88\x92" + s.substr(1) : s;
}
std::string signedNum(double v, int dec = 2) { return (v > 0 ? "+" : "") + num(v, dec); }
std::string pct(double v) { return signedNum(std::round(v * 100), 0) + " %"; }
std::string barsText(double n) { return num(n) + (std::fabs(n - 1) < 1e-6 ? " bar" : " bars"); }

std::vector<float> drawn(const Dots& p, double a, double b, int n = 72) {
  std::vector<float> r;
  if (p.empty()) return r;
  for (int i = 0; i <= n; ++i) r.push_back((float)song::ptsAt(p, a + (b - a) * i / n, 0.5));
  return r;
}
// the line in the pictures of what changes a line: a hill, a smaller one, and a start and an end that differ
const Dots& example() {
  static const Dots p = {P(0, 0.3, "sc", -1), P(4, 0.75, "sc", -1), P(8, 0.35, "sc", -1), P(11, 0.58, "sc", -1), P(16, 0.4)};
  return p;
}
}  // namespace

// ============================================================================================ the strip over the lane

class RangeStrip : public View {
 public:
  explicit RangeStrip(AutoEditor* e, ArrangeScreen* s) : fE(e), fS(s) {
    height(AutoEditor::kStrip);
    alignSelf(3);
    shrink(0);
    clips = true;
    tip = "The range that is worked on: drag it along, pull its ends, or draw a new one beside it";
  }
  std::string describe() const override { return "Range"; }
  std::string hintAt(SkPoint p) const override {
    const int k = fE->rangePart(p.x());
    return k == 3 ? "Range \xC2\xB7 Drag: move it \xC2\xB7 On the playhead it stays with the playhead \xC2\xB7 Double-click: zoom to it \xC2\xB7 Right-click: other ranges \xC2\xB7 Alt: off the grid"
         : k ? "Range \xC2\xB7 Drag: longer or shorter \xC2\xB7 Alt: off the grid" : "Range \xC2\xB7 Drag: draw a new one here \xC2\xB7 Right-click: other ranges";
  }
  Cursor cursorAt(SkPoint p, uint32_t) const override {
    if (fHeld) return fHeld == 3 ? Cursor::Grabbing : Cursor::SizeH;
    const int k = fE->rangePart(p.x());
    return k == 3 ? Cursor::Grab : k ? Cursor::SizeH : Cursor::Cross;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& th = x.th;
    const SkRect r = bounds();
    c->drawRect(r, fillP(winBody(th.panel2)));
    song::Song* S = fS->song();
    if (!S) return;
    // the bars, so that the range can be put on one
    const double b0 = std::max(0.0, fE->laneBeat(r.left())), b1 = fE->laneBeat(r.right());
    const double bar = std::max(0.25, S->sigs.pos(b0).len);
    double step = bar;
    while (step * fS->view().ppb < 28) step *= 2;
    for (double t = S->sigs.pos(b0).start; t < b1; t += step) c->drawLine(fE->laneX(t), r.bottom() - 6, fE->laneX(t), r.bottom(), lineP(th.line));
    const float x0 = fE->laneX(fE->r0), x1 = std::max(x0 + 6, fE->laneX(fE->r1));
    const SkRect q = SkRect::MakeLTRB(x0, 2, x1, r.bottom());
    if (q.right() < r.left() || q.left() > r.right()) return;
    const bool hot = hovered() || fHeld;
    c->drawRRect(SkRRect::MakeRectXY(q, ctlCorner(4), ctlCorner(4)), fillP(mix(th.accentFill, wellBody(th.chrome), hot ? 0.95f : 0.75f)));
    const SkColor ink = th.onAccent;
    if (q.width() > 26)
      for (float X : {q.left() + 4, q.left() + 7, q.right() - 5, q.right() - 8}) c->drawRect(SkRect::MakeXYWH(X, q.top() + 5, 1, q.height() - 10), fillP(withAlpha(ink, 0.8f)));
    // what it is and how long, in the part that can be seen
    const float l = std::max(q.left() + 14, r.left() + 8), room = std::min(q.right() - 14, r.right() - 8) - l;
    const std::string n = fE->rangeName(), len = barsText(fE->bars());
    std::string s = n + "  \xC2\xB7  " + len;
    if (textW(x, s, 10.5f) > room) s = len;
    if (textW(x, s, 10.5f) <= room) textAt(c, x, s, l + (room - textW(x, s, 10.5f)) / 2, r.centerY() + 5, 10.5f, ink);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down && e.button == 1) {
      const SkRect w = winRect();
      fE->rangeMenu({w.left() + p.x(), w.top() + p.y()});
      return true;
    }
    if (e.kind == PointerEvent::Down && e.button == 0) {
      const int k = fE->rangePart(p.x());
      if (k == 3 && e.clicks >= 2) { fE->lookAt(); return true; }
      fHeld = k ? k : 4;
      fE->rangePress(fHeld, fE->laneBeat(p.x()));
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Move && fHeld) { fE->rangeDrag(fE->laneBeat(p.x()), e.mods & kAlt); return true; }
    if (e.kind == PointerEvent::Up && fHeld) { fHeld = 0; fE->rangeDrop(); invalidate(); return true; }
    return false;
  }

 private:
  AutoEditor* fE;
  ArrangeScreen* fS;
  int fHeld = 0;
};

// ============================================================================================ the shape: a picture of it that opens the list

class ShapeButton : public View {
 public:
  static constexpr float kW = 132;
  explicit ShapeButton(AutoEditor* e) : fE(e) {
    width(kW).height(AutoTile::kH);
    shrink(0);
    cursor = Cursor::Point;
    tip = "Fill the range with a shape: a picture list of all of them, your own too";
  }
  bool canFocus() const override { return true; }
  bool enterPresses() const override { return true; }
  std::string describe() const override { return "Shape"; }
  void refresh() { fDrawn = false; invalidate(); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& th = x.th;
    const SkRect w = SkRect::MakeWH(bounds().width(), 46);
    const bool on = !fE->gen.empty(), hot = hovered() || fHeld;
    const float rad = ctlCorner(5);
    c->drawRRect(SkRRect::MakeRectXY(w, rad, rad), fillP(wellBody(th.chrome)));
    SkPaint e = lineP(hot ? th.lab : on ? th.accent : th.line);
    e.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(w.makeInset(0.5f, 0.5f), rad, rad), e);
    if (!fDrawn) { fDrawn = true; fY = on ? drawn(fE->preview(), 0, 1, 160) : std::vector<float>(); }
    const SkRect r = w.makeInset(7, 7);
    SkPath p;
    for (size_t i = 0; i < fY.size(); ++i) {
      const float X = r.left() + (r.width() - 12) * (float)i / (float)(fY.size() - 1), Y = r.top() + (1 - fY[i]) * r.height();
      if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
    }
    if (on) {
      SkPaint q = lineP(th.accent, 1.7f);
      q.setAntiAlias(true);
      c->drawPath(p, q);
    } else {
      const char* s = "Pick a shape";
      textAt(c, x, s, r.left() + (r.width() - 12 - textW(x, s, 11.5f)) / 2, r.centerY() + 4, 11.5f, hot ? th.ink : th.lab);
    }
    SkPath v;
    const float vx = w.right() - 11, vy = w.centerY();
    v.moveTo(vx - 4, vy - 2); v.lineTo(vx, vy + 2); v.lineTo(vx + 4, vy - 2);
    SkPaint q = lineP(hot ? th.ink : th.lab, 1.5f);
    q.setAntiAlias(true);
    c->drawPath(v, q);
    const AutoShape* sh = autoShape(fE->gen);
    textAt(c, x, sh ? sh->name : "No shape", 0, 61, 10.5f, on ? th.ink : th.lab);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down && e.button == 0) { fHeld = true; invalidate(); return true; }
    if (e.kind == PointerEvent::Up && fHeld) { fHeld = false; invalidate(); if (bounds().contains(p.x(), p.y())) fE->openShapes(); return true; }
    return e.kind == PointerEvent::Move && fHeld;
  }
  bool key(const KeyEvent& e) override { if (e.key != Key::Enter) return false; fE->openShapes(); return true; }

 private:
  AutoEditor* fE;
  std::vector<float> fY;
  bool fDrawn = false, fHeld = false;
};

// ============================================================================================ the controls

namespace {
class Rule : public View {  // between the shape and what changes the line
 public:
  Rule() { width(1).height(AutoTile::kH - 8); shrink(0); YGNodeStyleSetMargin(node(), YGEdgeHorizontal, 8); }
  void paint(SkCanvas* c, const Ctx& x) override { c->drawRect(bounds(), fillP(x.th.line)); }
  bool hitSelf(SkPoint) const override { return false; }
};
class Air : public View {  // the lane shows through
 public:
  bool hitSelf(SkPoint) const override { return false; }
};
constexpr float kRateW = 78;
constexpr float kGroupH = AutoTile::kH - AutoTile::kLow, kGroupGap = 17;  // the name over a group of controls; between two groups (a line stands in it)
constexpr float kMovesW = 6 * AutoTile::kW + 3 * kGapT + 2 * kGroupGap;
class Group : public View {  // controls that belong together, their name over them and a line before all but the first
 public:
  Group(const char* name, bool first) : fName(name), fFirst(first) {
    row().gap(kGapT).shrink(0);
    YGNodeStyleSetPadding(node(), YGEdgeTop, kGroupH);
    if (!first) YGNodeStyleSetMargin(node(), YGEdgeLeft, kGroupGap);
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    textAt(c, x, fName, 0, 9, 9.5f, x.th.mut);
    if (!fFirst) c->drawRect(SkRect::MakeLTRB(-kGroupGap / 2 - 0.5f, kGroupH, -kGroupGap / 2 + 0.5f, bounds().height()), fillP(x.th.line));
  }
  bool hitSelf(SkPoint) const override { return false; }

 private:
  std::string fName;
  bool fFirst;
};
constexpr float kShapesW = ShapeButton::kW + kGapT + (AutoTile::kW + kGapT) + kRateW + kGapT + 4 * (AutoTile::kW + kGapT);  // the widest a shape needs
}  // namespace

AutoEditor::AutoEditor(ArrangeScreen* s, int track, int lane, const std::string& clipId) : fS(s), fClip(clipId) {
  song::Song* S = s->song();
  fTrack = S->tracks[track].id;
  fKey = S->tracks[track].lanes[lane].key;
  fParam = S->tracks[track].lanes[lane].param;
  coversMeters = true;
  outset = 0;
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(node(), YGEdgeLeft, 0);
  widthPct(100);

  fStrip = add<RangeStrip>(this, s);
  fGap = add<Air>();
  fBend = add<BendBand>(this);

  fRow = add<View>();
  fRow->row().alignItems(1).gap(8).height(kRow).padding(0, kPad).shrink(0);
  fRow->fit(1);
  fRangeBtn = fRow->add<Button>("", [this] { const SkRect w = fRangeBtn->winRect(); rangeMenu({w.left(), w.bottom() + 2}); })->drop();
  fRangeBtn->tip = "What is worked on: from the playhead, the clip, the loop, the whole lane, or where you put it on the lane";
  fRow->add<Label>("Start", 2, Label::Lab)->oneLine();
  fStart = fRow->add<NumberField>(1, 1, 9999, "bar", 2);
  fStart->step = 1;
  fStart->tip = "The bar it starts at. Drag up or down, click to type";
  fStart->onChange = [this](double v) {
    const auto& G = fS->song()->sigs;
    const int bar = (int)std::floor(v - 1 + 1e-9);
    const double at = G.barStart(bar);
    setStart(at + (v - 1 - bar) * G.pos(at + 1e-6).len);
  };
  fRow->add<Label>("Length", 2, Label::Lab)->oneLine();
  fLen = fRow->add<NumberField>(4, 0.02, 9999, "bars", 2);
  fLen->step = 1;
  fLen->tip = "How long it is. Drag up or down, click to type";
  fLen->onChange = [this](double v) { setBars(v); };
  fRow->add<Button>("\xC3\xB7" "2", [this] { setBars(bars() / 2); })->tip = "Half as long";
  fRow->add<Button>("\xC3\x97" "2", [this] { setBars(bars() * 2); })->tip = "Twice as long";
  // Flip and Reverse are buttons, so they stand with the buttons and stay lit while they are on (Ilja, 26 Dec 2026)
  auto flips = [&](const char* name, const char* tp, bool AutoControls::*f) {
    Button* b = fRow->add<Button>(name, [this, f] { this->*f = !(this->*f); show(); run("", true); });
    b->tip = tp;
    return b;
  };
  fFlipBtn = flips("Flip", "Upside down", &AutoControls::flip);
  fRevBtn = flips("Reverse", "Back to front", &AutoControls::reverse);
  fBackBtn = fRow->add<Button>("", [this] { goBack(); });
  fBackBtn->tip = "Back to the clip you left, with the changes you made there";
  fRow->add<View>()->grow();
  fInfo = fRow->add<Label>("", 1, Label::Mut);
  fInfo->oneLine();
  fResetBtn = fRow->add<Button>("Reset", [this] { reset(); });
  fResetBtn->tip = "The lane as it was when the editor opened, every control back";
  Button* done = fRow->add<Button>("Done", [this] { finish(true); });
  done->tip = "Closes the editor and zooms back out. Everything you did stays, as one undo step";
  done->setOn(true);

  fTiles = add<View>();
  fTiles->row().wrap().gap(8);
  YGNodeStyleSetPadding(fTiles->node(), YGEdgeHorizontal, kPad);
  fTiles->fit(1);
  fShapeBox = fTiles->add<View>();
  fShapeBox->row().gap(kGapT);
  fShape = fShapeBox->add<ShapeButton>(this);
  fSep = fTiles->add<Rule>();
  fMoveBox = fTiles->add<View>();
  fMoveBox->row();
  View* group = nullptr;
  auto groupOf = [&](const char* name) { group = fMoveBox->add<Group>(name, group == nullptr); };

  // what changes the line: each picture is the example line, sent through this one control
  auto move = [&](const char* name, const char* tp, AutoTile::Way way, double AutoControls::*f, const char* tag, std::function<std::string(double)> say) {
    AutoTile* t = group->add<AutoTile>(name, tp, std::move(way), &(this->*f));
    t->setLow();
    t->say = std::move(say);
    t->onChange = [this, tag] { run(tag, false); };
    t->onDone = [this] { settle(); };
    t->picture = [this, f](std::vector<float>& was, std::vector<float>& now) {
      AutoControls c;
      c.*f = this->*f;
      if (f == &AutoControls::slide) c.slide = slide / std::max(1e-6, r1 - r0) * 16;
      was = drawn(example(), 0, 16);
      now = c.*f == 0 ? was : drawn(autoWork(c, example(), 0, 16), 0, 16);
    };
    fMoves.push_back(t);
    return t;
  };
  groupOf("Time");
  move("Slide", "Slides the line along in time. What leaves the range comes back in on its other side", {-1, 1, 0, 2}, &AutoControls::slide, "slide", [this](double v) {
    const double bar = std::max(0.25, fS->song()->sigs.pos(r0).len);
    return std::fabs(v) >= bar - 1e-9 ? signedNum(v / bar) + " bar" : signedNum(v) + " beat";
  })->look = AutoTile::Handle;
  move("Timing", "Everything in the range comes earlier or later. Its two ends stay", {-1, 1, 0, 1.4, {-0.5, -0.25, 0.25, 0.5}}, &AutoControls::shift, "shift",
       [](double v) { return num(std::fabs(v) * 100, 0) + (v < 0 ? "% early" : "% late"); });
  groupOf("Value");
  move("Size", "Bigger or smaller moves, around their middle", {-1, 3, 0, 1.5, {-0.75, -0.5, -0.25, 0.25, 0.5, 1, 2}}, &AutoControls::scale, "scale",
       [](double v) { return "\xC3\x97" + num(1 + v); });
  move("Level", "All of it up or down", {-1, 1, 0, 1.6, {-0.5, -0.25, -0.1, 0.1, 0.25, 0.5}}, &AutoControls::offset, "offset", pct);
  // its dial is the other way round: turned to the right, the line goes down to the right
  move("Tilt", "To the right: down at the end. To the left: up at the end", {-1, 1, 0, 1.6, {-0.5, -0.25, -0.1, 0.1, 0.25, 0.5}}, &AutoControls::ramp, "ramp", pct)->turned = true;
  groupOf("Clean up");
  AutoTile* few = move("Simplify", "Fewer dots for the same line", {0, 1, 0, 1, {0.25, 0.5, 0.75}}, &AutoControls::simplify, "simplify", [](double v) { return num(v * 100, 0) + " %"; });
  few->dots = true;
  few->picture = [this](std::vector<float>&, std::vector<float>& now) {  // a wobbly line and the dots that are left of it
    now.clear();
    Dots p;
    for (int i = 0; i <= 28; ++i) p.push_back(P(i, song::ptsAt(example(), i * 16 / 28.0, 0.5) + 0.05 * std::sin(i * 2.3)));
    if (simplify > 0) p = song::simplifyPts(p, 0.004 * std::pow(50.0, simplify));
    for (int i = 0; i <= 28; ++i)
      if (std::any_of(p.begin(), p.end(), [i](const Pt& q) { return std::lround(q.b) == i; })) now.push_back((float)song::ptsAt(p, i, 0.5));
  };

  // where to start: what is selected, else the clip, else the whole lane
  const LaneHand& h = s->timeline()->hand();
  if (const std::vector<int> d = h.dots(); d.size() > 1 && h.dotLine().track == fTrack && h.dotLine().key == fKey && h.dotLine().clip == (fParam ? "" : fClip)) {
    int ti, ci;
    const double at = !fParam && S->findClip(fClip, ti, ci) ? S->tracks[ti].clips[ci].start : 0;
    if (const Dots* p = h.points(h.dotLine())) { fDotsA = at + (*p)[(size_t)d.front()].b; fDotsB = at + (*p)[(size_t)d.back()].b; }
  }
  const bool sel = std::any_of(S->tracks[track].clips.begin(), S->tracks[track].clips.end(), [&](const song::Clip& c) { return s->sel.count(c.id); });
  if (fParam) for (const song::Clip& c : S->tracks[track].clips) if (s->sel.count(c.id)) { fClip = c.id; break; }
  std::vector<Range> order = {Range::Dots, Range::Selection};
  if (!fParam || sel) order.push_back(Range::Clip);
  for (Range r : {Range::Lane, Range::Loop, Range::Bars}) order.push_back(r);
  for (Range r : order) if (setRange(r)) break;
  fSteps = {step()};
  show();
}

AutoEditor::~AutoEditor() {
  if (View::alive(fLib)) { View* v = fLib; fLib = nullptr; if (v->window()) v->window()->closeLayer(v); }
  if (View::alive(fS) && fS->autoEd == this) fS->autoEd = nullptr;
}

AutoTile* AutoEditor::tile(const std::string& name) const {
  for (const auto* v : {&fOwn, &fMoves}) for (AutoTile* t : *v) if (t->name() == name) return t;
  return nullptr;
}

// the shape as it is set, over 0..1: no more than a few cycles, or the picture is a grey block
Dots AutoEditor::preview(double* n) const {
  const AutoShape* sh = autoShape(gen);
  if (!sh) return {};
  const double all = sh->rate ? cycleCount(r0, r1) : 1, most = gen == "random" ? 24 : gen == "smooth" ? 12 : 8;
  if (n) *n = std::min(all, most);
  return autoGenerate(*this, 0, 1, std::min(all, most));
}

// the controls that belong to the shape stand beside its picture; without a shape there are none
void AutoEditor::buildShape() {
  if (fBuilt == gen && fBuiltUnit == unit) return;
  fBuilt = gen;
  fBuiltUnit = unit;
  while (fShapeBox->children().size() > 1) fShapeBox->removeChild(fShapeBox->children().back().get());
  fOwn.clear();
  fUnit = nullptr;
  fCycles = fRate = nullptr;
  fShapeBox->relayout();
  const AutoShape* sh = autoShape(gen);
  if (!sh) return;
  auto mine = [&](AutoTile* t, const char* tag) {
    t->onChange = [this, tag] { fShape->refresh(); for (AutoTile* o : fOwn) o->refresh(); run(tag, false); };
    t->onDone = [this] { settle(); };
    fOwn.push_back(t);
    return t;
  };
  // a picture of the shape with two of its cycles
  auto two = [this, sh](std::vector<float>&, std::vector<float>& now) {
    AutoControls c = *this;
    c.lo = 0.04; c.hi = 0.96;
    c.speed = 0;
    now = drawn(autoGenerate(c, 0, 1, gen == "random" ? 6 : sh->rate && sh->usual > 1 ? 2 : 1), 0, 1);
  };
  if (sh->rate) {
    AutoTile::Way w;
    w.steps = unit == InRange ? std::vector<double>{1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 16, 20, 24, 32, 48, 64}
            : unit == PerBar ? std::vector<double>{0.125, 0.25, 0.5, 1, 2, 3, 4, 6, 8, 12, 16, 24, 32}
                             : std::vector<double>{0.1, 0.25, 0.5, 1, 1.5, 2, 3, 4, 5, 6, 8, 10, 12, 16, 20, 30};
    w.rest = sh->usual;
    AutoTile* t = mine(fShapeBox->add<AutoTile>(sh->rate, "How many there are: in the range, in every bar or in a second", w, &cycles), "cycles");
    t->always = true;
    t->say = [](double v) { return v == 0.125 ? std::string("1/8") : v == 0.25 ? "1/4" : v == 0.5 ? "1/2" : num(v); };
    t->picture = [this](std::vector<float>&, std::vector<float>& now) {
      AutoControls c = *this;
      c.lo = 0.04; c.hi = 0.96;
      c.speed = 0;
      now = drawn(autoGenerate(c, 0, 1, std::min(24.0, cycleCount(r0, r1))), 0, 1, 180);
    };
    const auto change = t->onChange;
    t->onChange = [this, change] { change(); showRange(); };
    View* col = fShapeBox->add<View>();
    col->width(kRateW).gap(4).shrink(0);
    auto field = [&](double mn, double mx, int dec, double step) {
      NumberField* f = col->add<NumberField>(cycles, mn, mx, "", dec);
      f->width(kRateW);
      f->step = step;
      f->tip = "The number itself: drag up or down, click to type";
      f->onChange = [this](double v) { cycles = v; for (AutoTile* o : fOwn) o->refresh(); fShape->refresh(); run("cycles", true); };
      return f;
    };
    fCycles = unit == InRange ? field(1, 256, 0, 1) : nullptr;
    fRate = unit == InRange ? nullptr : field(0.05, 64, 2, 0.25);
    static const char* kUnits[3] = {"in range", "per bar", "per sec"};
    fUnit = col->add<Button>(std::string(kUnits[unit]) + " \xE2\x96\xBE", [this] {
      std::vector<MenuItem> m;
      const char* what[3] = {"So many in the range, however long it is", "So many in every bar", "So many in a second (Hz)"};
      const char* full[3] = {"In the range", "Per bar", "Per second"};
      for (int u = 0; u < 3; ++u) {
        MenuItem i;
        i.label = full[u];
        i.sub = what[u];
        i.check = true;
        i.checked = unit == u;
        i.run = [this, u] { if (View::alive(this)) setUnit(u); };
        m.push_back(std::move(i));
      }
      const SkRect w = fUnit->winRect();
      openMenu(*window(), std::move(m), {w.left(), w.bottom() + 2});
    });
    fUnit->width(kRateW);
    fUnit->tip = "What is counted: in the whole range, per bar, or per second";
  }
  for (const ShapeParam& p : sh->params) {
    AutoTile::Way w{p.lo, p.hi, p.rest};
    AutoTile* t = nullptr;
    if (p.k == ShapeParam::Count) {
      for (int i = (int)p.lo; i <= (int)p.hi; ++i) w.steps.push_back(i);
      fCount = count > 0 ? count : p.rest;
      t = mine(fShapeBox->add<AutoTile>(p.name, p.tip, w, &fCount), "count");
      const auto change = t->onChange;
      t->onChange = [this, change] { count = (int)std::lround(fCount); change(); };
      t->say = [](double v) { return num(v, 0); };
      t->tells = true;
    } else if (p.k == ShapeParam::Form) {
      if (form < 0) form = p.rest;
      for (double h : {0.25, 0.5, 0.75}) if (h > p.lo && h < p.hi && std::fabs(h - p.rest) > 0.02) w.holds.push_back(h);
      t = mine(fShapeBox->add<AutoTile>(p.name, p.tip, w, &form), "form");
      t->say = [](double v) { return num(v * 100, 0) + " %"; };
      t->tells = true;  // a shape always has a width or a peak
    } else {
      w.power = 1.4;
      w.holds = {-0.5, -0.25, 0.25, 0.5};
      t = mine(fShapeBox->add<AutoTile>(p.name, p.tip, w, &curve), "curve");
      t->say = pct;
    }
    t->picture = two;
  }
  if (sh->rate) {
    AutoTile* t = mine(fShapeBox->add<AutoTile>("Speed", "Left: it starts slow and gets faster. Right: it starts fast and slows down", AutoTile::Way{-1, 1, 0, 1.4, {-0.5, 0.5}}, &speed), "speed");
    t->say = [](double v) { return num(std::fabs(v) * 100, 0) + (v < 0 ? "% up" : "% down"); };
    t->picture = [this](std::vector<float>&, std::vector<float>& now) {
      AutoControls c;
      c.gen = "tri";
      c.lo = 0.1; c.hi = 0.9;
      c.speed = speed;
      now = drawn(autoGenerate(c, 0, 1, 6), 0, 1, 144);
    };
  }
  if (gen == "random" || gen == "smooth") {
    AutoTile* t = fShapeBox->add<AutoTile>("New", "Another random pattern", nullptr, [this] { ++seed; fShape->refresh(); for (AutoTile* o : fOwn) o->refresh(); run("", true); });
    t->picture = two;
    fOwn.push_back(t);
  }
  AutoTile* t = nullptr;
  if (gen == "flat") {
    fLevel = (lo + hi) / 2;
    t = mine(fShapeBox->add<AutoTile>("Height", "How high the line lies", AutoTile::Way{0, 1, 0.5, 1, {0.25, 0.75}}, &fLevel), "level");
    t->say = [](double v) { return num(v * 100, 0) + " %"; };
    t->always = true;
    const auto change = t->onChange;
    t->onChange = [this, change] { lo = hi = fLevel; change(); };
    t->picture = [this](std::vector<float>&, std::vector<float>& now) { now.assign(2, (float)fLevel); };
  } else {
    t = mine(fShapeBox->add<AutoTile>("Between", "Its lowest and its highest value", AutoTile::Way{0, 1, 1}, &hi), "span");
    t->low = &lo;
    t->tells = true;
    t->say = [this](double v) { return num(lo * 100, 0) + "\xE2\x80\x93" + num(v * 100, 0) + " %"; };
    t->picture = [this](std::vector<float>&, std::vector<float>& now) {
      const AutoShape* s = autoShape(gen);
      now = s ? drawn(autoGenerate(*this, 0, 1, s->rate ? 3 : 1), 0, 1) : std::vector<float>();
    };
  }
}

// ============================================================================================ where it stands

bool AutoEditor::twoRows(float w) const { return w < kPad * 2 + kShapesW + 8 + 17 + 8 + kMovesW; }
float AutoEditor::panel(float w) const { return BendBand::kH + kRow + (twoRows(w) ? 2 * AutoTile::kH + 8 : AutoTile::kH) + 8; }
float AutoEditor::laneX(double beat) const { return float((beat - fS->view().x0) * fS->view().ppb); }
double AutoEditor::laneBeat(float x) const { return fS->view().x0 + x / fS->view().ppb; }
float AutoEditor::curveH() const { return fS->laneHeight(track(), lane()); }

std::vector<std::pair<float, const char*>> AutoEditor::names() const {
  const float y = kStrip + curveH(), t = y + BendBand::kH + kRow;
  std::vector<std::pair<float, const char*>> n{{kStrip / 2, "Range"}, {y + BendBand::kH / 2, "Bend"}, {t + 23, "Shape"}};
  if (twoRows(fS->timelineWidth())) n.push_back({t + AutoTile::kH + 8 + 20, "Change"});
  return n;
}

void AutoEditor::place() {
  const int t = track(), l = lane();
  if (t < 0 || l < 0) return;
  const float top = fS->laneTop(t, l) - kStrip, h = curveH(), W = fS->timelineWidth();
  const bool two = twoRows(W);
  if (top != fTop || h != fGapH || two != fTwo) {
    fTop = top;
    fGapH = h;
    fTwo = two;
    YGNodeStyleSetPosition(node(), YGEdgeTop, top);
    fGap->height(h);
    fSep->setHidden(two);
    if (two) fShapeBox->widthPct(100); else YGNodeStyleSetWidthAuto(fShapeBox->node());
    height(kStrip + h + panel(W));
    relayout();
  }
  invalidate();
}

int AutoEditor::rangePart(float x) const {
  const float a = laneX(r0), b = std::max(a + 6, laneX(r1)), in = std::min(10.f, (b - a) / 3);
  if (x < a - 4 || x > b + 4) return 0;
  return x < a + in ? 1 : x > b - in ? 2 : 3;
}
int AutoEditor::edgeAt(SkPoint p) const {
  if (p.y() < kStrip || p.y() >= kStrip + curveH()) return 0;
  const float a = std::fabs(p.x() - laneX(r0)), b = std::fabs(p.x() - laneX(r1));
  if (std::min(a, b) > 4) return 0;
  ArrHit h;  // a dot of the line that lies on the edge comes first
  h.zone = ArrHit::Lane;
  h.track = track();
  h.lane = lane();
  if (h.track < 0 || h.lane < 0 || fS->timeline()->hand().onDot({p.x(), p.y() - kStrip + fS->laneTop(h.track, h.lane) - fS->view().y0}, h)) return 0;
  return a <= b ? 1 : 2;
}
bool AutoEditor::hitSelf(SkPoint p) const { return p.y() < kStrip || p.y() >= kStrip + curveH() || edgeAt(p); }
Cursor AutoEditor::cursorAt(SkPoint p, uint32_t) const { return fHand.part || edgeAt(p) ? Cursor::SizeH : Cursor::None; }
std::string AutoEditor::hintAt(SkPoint p) const { return edgeAt(p) ? "Range \xC2\xB7 Drag: longer or shorter \xC2\xB7 Alt: off the grid" : ""; }
void AutoEditor::covers(std::vector<SkRRect>& out) const {  // the playhead goes on over the strip, the lane and the band under it
  SkRect r = winRect();
  r.fTop += (kStrip + curveH() + BendBand::kH) * winScale();
  if (r.height() > 0) out.push_back(SkRRect::MakeRect(r));
}
bool AutoEditor::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down) {
    const int k = e.button == 0 ? edgeAt(p) : 0;
    if (k) rangePress(k, laneBeat(p.x()));
    return true;
  }
  if (e.kind == PointerEvent::Move && fHand.part) { rangeDrag(laneBeat(p.x()), e.mods & kAlt); return true; }
  if (e.kind == PointerEvent::Up && fHand.part) { rangeDrop(); return true; }
  return false;
}
bool AutoEditor::scroll(const ScrollEvent& e, SkPoint p) {  // the arrangement moves and zooms, as beside it
  return fS->timeline()->scroll(e, {p.x(), p.y() + frame().top() - fS->view().y0});
}

void AutoEditor::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const SkRect r = bounds();
  const float y0 = kStrip, y1 = kStrip + curveH(), a = laneX(r0), b = laneX(r1);
  c->drawRect(SkRect::MakeLTRB(r.left(), y1, r.right(), r.bottom()), fillP(winBody(th.panel2)));
  const SkPaint veil = fillP(withAlpha(SK_ColorBLACK, th.light ? 0.16f : 0.38f));
  if (a > r.left()) c->drawRect(SkRect::MakeLTRB(r.left(), y0, std::min(a, r.right()), y1), veil);
  if (b < r.right()) c->drawRect(SkRect::MakeLTRB(std::max(b, r.left()), y0, r.right(), y1), veil);
  for (float X : {a, b}) {
    if (X < r.left() - 4 || X > r.right() + 4) continue;
    c->drawRect(SkRect::MakeXYWH(X - 0.75f, y0, 1.5f, y1 - y0), fillP(th.accent));
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(X - 2.5f, (y0 + y1) / 2 - 11, 5, 22), 1.5f, 1.5f), fillP(th.accent));
  }
}
void AutoEditor::paintOver(SkCanvas* c, const Ctx& x) {  // one line around all of it
  const SkRect r = bounds();
  const SkPaint l = fillP(winEdge(x.th.line));
  c->drawRect(SkRect::MakeXYWH(r.left(), 0, r.width(), 1), l);
  c->drawRect(SkRect::MakeXYWH(r.left(), r.bottom() - 1, r.width(), 1), l);
}

// ============================================================================================ what it works on

int AutoEditor::track() const { return fS->song() ? fS->song()->trackIndex(fTrack) : -1; }
int AutoEditor::lane() const {
  const int t = track();
  if (t < 0) return -1;
  const auto& L = fS->song()->tracks[t].lanes;
  for (size_t i = 0; i < L.size(); ++i) if (L[i].key == fKey) return (int)i;
  return -1;
}
const Dots& AutoEditor::now(const std::string& clip) const {
  static const Dots none;
  const Dots* p = fS->song() ? fS->song()->lanePoints(track(), fKey, clip) : nullptr;
  return p ? *p : none;
}
// the dots the pipeline starts from; what a clip had is noted the first time it comes under the range
Dots& AutoEditor::base(const std::string& clip) {
  auto it = fBase.find(clip);
  if (it != fBase.end()) return it->second;
  fOrig.emplace(clip, now(clip));
  return fBase.emplace(clip, now(clip)).first->second;
}

std::vector<AutoEditor::Part> AutoEditor::parts() const {
  if (fParam) return {{"", 0, 1e12}};
  std::vector<Part> r;
  const int t = track();
  if (t < 0) return r;
  for (const song::Clip& c : fS->song()->tracks[t].clips)
    if (c.start < r1 - 1e-6 && c.start + c.len > r0 + 1e-6) r.push_back({c.id, c.start, c.start + c.len});
  std::sort(r.begin(), r.end(), [](const Part& a, const Part& b) { return a.at < b.at; });
  return r;
}

bool AutoEditor::rangeOf(Range r, double& a, double& b) const {
  song::Song* S = fS->song();
  const int t = track();
  if (!S || t < 0) return false;
  const std::vector<song::Clip>& C = S->tracks[t].clips;
  switch (r) {
    case Range::Free: a = r0; b = r1; return true;
    case Range::Selection: if (!fS->timeRange(a, b)) return false; break;
    case Range::Dots: a = fDotsA; b = fDotsB; break;
    case Range::Loop: if (!S->loopOn) return false; a = S->loopA; b = S->loopB; break;
    case Range::Bars: {
      a = std::max(0.0, fS->beatNow());
      b = barsOn(a, fBars);
      return true;
    }
    case Range::Lane:
      if (fParam) {
        const Dots& p = now("");
        if (p.size() < 2) return false;
        a = p.front().b;
        b = p.back().b;
      } else {
        if (C.empty()) return false;
        a = 1e12;
        b = 0;
        for (const song::Clip& c : C) { a = std::min(a, c.start); b = std::max(b, c.start + c.len); }
      }
      break;
    case Range::Clip: {
      const song::Clip* k = nullptr;
      for (const song::Clip& c : C) if (c.id == fClip) k = &c;
      if (!k && fParam) {  // none was clicked: the one under the playhead, else the first
        for (const song::Clip& c : C) if (fS->beatNow() >= c.start && fS->beatNow() < c.start + c.len) k = &c;
        if (!k && !C.empty()) k = &C.front();
      }
      if (!k) return false;
      a = k->start;
      b = k->start + k->len;
      break;
    }
  }
  return b > a + 1e-6;
}

bool AutoEditor::setRange(Range r) {
  double a, b;
  if (!rangeOf(r, a, b)) return false;
  fRange = r;
  moveRange(a, b);
  if (r == Range::Selection) {  // the marked time becomes the range: one frame on the lane, not two
    fRange = Range::Free;
    fS->setRange({});
  }
  showRange();
  return true;
}
void AutoEditor::moveRange(double a, double b) {
  r0 = a;
  r1 = b;
  if (fRange == Range::Bars) fBars = std::max(0.01, fS->song()->sigs.barsIn(a, b));
  redrawLane();
}
double AutoEditor::bars() const { return fS->song() ? fS->song()->sigs.barsIn(r0, r1) : fBars; }

// so many bars from a beat on
double AutoEditor::barsOn(double a, double n) const {
  const auto& G = fS->song()->sigs;
  double b = a;
  while (n > 1e-9) {
    const auto p = G.pos(b + 1e-6);
    const double left = std::max(1e-6, p.start + p.len - b), part = left / p.len;  // up to the next bar line: a new time signature may begin there
    if (n < part) return b + n * p.len;
    b += left;
    n -= part;
  }
  return b;
}
void AutoEditor::setBars(double n) {
  const double b = std::max(r0 + kLeast, barsOn(r0, std::clamp(n, 0.01, 9999.0)));
  if (fRange != Range::Bars) fRange = Range::Free;
  moveRange(r0, b);
  run("length", true);
  fS->autoSeen(r0, r1);
}
void AutoEditor::setStart(double at) {
  const double len = r1 - r0;
  at = std::max(0.0, at);
  named(at, at + len, std::fabs(at - fS->beatNow()) < 1e-6);
  moveRange(at, at + len);
  run("start", true);
  fS->autoSeen(r0, r1);
}

// which range that is, so that it goes on following what it was put on
void AutoEditor::named(double a, double b, bool onHead) {
  fRange = Range::Free;
  for (Range r : {Range::Clip, Range::Loop, Range::Lane})
    if (double x, y; rangeOf(r, x, y) && std::fabs(x - a) < 1e-6 && std::fabs(y - b) < 1e-6) { fRange = r; return; }
  if (onHead) fRange = Range::Bars;
}

void AutoEditor::rangePress(int part, double at) {
  fHand = {part, at, r0, r1, false};
  if (window()) focus();
}
void AutoEditor::rangeDrag(double at, bool free) {
  if (!fHand.part) return;
  const double ppb = fS->view().ppb, head = fS->beatNow();
  if (!fHand.moved && std::fabs(at - fHand.at) * ppb < 3) return;
  bool onHead = false;
  auto snap = [&](double b) {  // the playhead holds before the grid does
    if (!free && std::fabs(b - head) * ppb < 8) { onHead = true; return head; }
    return std::max(0.0, fS->snapBeat(b, free));
  };
  double a = fHand.a, b = fHand.b;
  const bool was = fRange == Range::Bars;
  if (fHand.part == 4) {
    const double from = snap(fHand.at), to = snap(at);
    a = std::min(from, to);
    b = std::max(from, to);
    onHead = std::fabs(a - head) < 1e-9;
    if (b - a < kLeast) return;
  } else if (fHand.part == 3) {
    a = snap(fHand.a + at - fHand.at);
    b = a + fHand.b - fHand.a;
  } else if (fHand.part == 1) {
    a = std::min(snap(fHand.a + at - fHand.at), b - kLeast);
    onHead = std::fabs(a - head) < 1e-9;
  } else {
    b = std::max(snap(fHand.b + at - fHand.at), a + kLeast);
    onHead = was;  // from the playhead, only longer or shorter
  }
  fHand.moved = true;
  if (std::fabs(a - r0) < 1e-9 && std::fabs(b - r1) < 1e-9) return;
  named(a, b, onHead);
  moveRange(a, b);
  if (idle() && fAt == 0) showRange(); else run("range", false);
}
void AutoEditor::rangeDrop() {
  const bool moved = fHand.moved;
  fHand = {};
  fS->snapHold(false);
  if (!moved) return;
  if (!(idle() && fAt == 0)) run("range", true);
  settle();
}

std::string AutoEditor::rangeName() const {
  switch (fRange) {
    case Range::Bars: return "From the playhead";
    case Range::Loop: return "Loop";
    case Range::Lane: return "Whole lane";
    case Range::Dots: return "Selected dots";
    case Range::Clip: {
      std::string n;
      int a, b;
      if (fS->song() && fS->song()->findClip(fClip, a, b)) n = fS->song()->tracks[a].clips[b].name;
      if (n.size() > 24) n = utf8::cut(n, 23) + "\xE2\x80\xA6";
      return n.empty() ? "Clip" : "Clip " + n;
    }
    default: return "Bar " + fS->song()->sigs.barBeat(r0) + " to " + fS->song()->sigs.barBeat(r1);
  }
}

void AutoEditor::rangeMenu(SkPoint at) {
  if (!window() || !fS->song()) return;
  const auto& G = fS->song()->sigs;
  std::vector<MenuItem> m;
  for (auto [r, l] : std::vector<std::pair<Range, const char*>>{{Range::Bars, "From the playhead"}, {Range::Clip, "Clip"}, {Range::Loop, "Loop"}, {Range::Lane, "Whole lane"},
                                                                {Range::Selection, "Marked time"}, {Range::Dots, "Selected dots"}}) {
    double a = 0, b = 0;
    const bool ok = rangeOf(r, a, b);
    if (!ok && (r == Range::Selection || r == Range::Dots)) continue;
    MenuItem i;
    i.label = l;
    i.check = true;
    i.checked = r == fRange;
    i.disabled = !ok;
    if (ok) i.value = "bar " + G.barBeat(a) + ", " + barsText(G.barsIn(a, b));
    i.run = [this, r = r] { if (View::alive(this) && setRange(r)) { run("", true); lookAt(); } };
    m.push_back(std::move(i));
  }
  m.push_back({"-"});
  MenuItem z;
  z.label = "Zoom to the range";
  z.run = [this] { if (View::alive(this)) lookAt(); };
  m.push_back(std::move(z));
  openMenu(*window(), std::move(m), at);
}

void AutoEditor::lookAt() {
  if (fS->autoEd != this) return;
  fS->autoFollow(fTrack, fKey, r0, r1);
}

// ============================================================================================ the pipeline

// how many cycles the range holds
double AutoEditor::cycleCount(double a, double b) const {
  const song::Song* S = fS->song();
  if (unit == PerBar) return cycles * S->sigs.barsIn(a, b);
  if (unit == Hz) return cycles * S->tempo.span(a, b);
  return cycles;
}
void AutoEditor::setUnit(int u) {  // the shape stays as it is, only the number says it another way
  const double n = cycleCount(r0, r1);
  if (u == unit) return;
  unit = u;
  cycles = 1;
  const double one = cycleCount(r0, r1);
  cycles = u == InRange ? std::clamp(std::round(n), 1.0, 64.0) : std::clamp(std::round(n / std::max(1e-6, one) * 100) / 100, 0.05, 64.0);
  show();
  run("", true);
}
void AutoEditor::pickShape(const std::string& id, const Dots& own) {
  const AutoShape *was = autoShape(gen), *sh = autoShape(id);
  if (gen != id) {  // what only the old shape had is gone; how many there are stays, where the new one counts the same thing
    form = -1;
    count = 0;
    curve = 0;
    if (gen == "flat" && lo == hi) { lo = 0; hi = 1; }
    if (sh && sh->rate && (!was || !was->rate ? unit == InRange : std::strcmp(was->rate, sh->rate) != 0 || was->usual != sh->usual)) {
      cycles = sh->usual;
      if (unit != InRange) cycles = std::max(1.0, std::round(sh->usual / std::max(1.0, unit == PerBar ? bars() : fS->song()->tempo.span(r0, r1))));
    }
  }
  gen = id;
  mine = own;
  show();
  run("", true);
}
void AutoEditor::openShapes() {
  if (!window()) return;
  if (View::alive(fLib) && fLib->window()) { window()->closeLayer(fLib); fLib = nullptr; return; }
  const SkRect r = fShape->winRect();
  auto v = std::make_unique<ShapesWindow>(fS, this);
  const float h = v->tall(), w = ShapesWindow::kW, W = window()->size().width(), H = window()->size().height();
  // under the button, else over it, else beside it
  float x = r.left(), y = r.top() + 48;
  if (y + h > H - 8) y = r.top() - 4 - h;
  if (y < 8) { x = r.right() + 8; y = std::max(8.f, H - 8 - h); }
  fLib = window()->openLayer(std::move(v), {std::clamp(x, 4.f, std::max(4.f, W - w - 4)), y}, false, true);
}
Dots AutoEditor::rangeShape() const {
  Dots r;
  const double len = r1 - r0;
  if (len < 1e-6) return r;
  for (const Part& q : parts()) {
    Dots s = autoSlice(now(q.clip), std::max(r0, q.at) - q.at, std::min(r1, q.end) - q.at);
    for (Pt& p : s) { p.b = std::clamp((p.b + q.at - r0) / len, 0.0, 1.0); p.raw = {}; r.push_back(p); }
  }
  if (r.size() > 200) r = song::fitPts(song::bake(r), 0, 1, 0.002);
  return r;
}

void AutoEditor::run(const char* tag, bool send) {
  song::Song* S = fS->song();
  const int t = track();
  if (fDone || fBusy || !S || t < 0) return;
  fBusy = true;
  const double a = r0, b = std::max(r0 + 1e-6, r1);
  const std::vector<Part> under = parts();
  DotsBy out;
  for (const Part& q : under) base(q.clip);
  for (const auto& [clip, p] : fBase) out[clip] = p;  // outside the range: as it was
  if (!idle()) {
    Dots mid;
    for (const Part& q : under) {
      Dots s = autoSlice(base(q.clip), std::max(a, q.at) - q.at, std::min(b, q.end) - q.at);
      for (Pt& p : s) p.b += q.at;
      mid.insert(mid.end(), s.begin(), s.end());
    }
    if (!gen.empty()) mid = autoGenerate(*this, a, b, cycleCount(a, b));
    mid = autoWork(*this, std::move(mid), a, b);
    if (!mid.empty()) for (const Part& q : under) {
      const double A = std::max(a, q.at), B = std::min(b, q.end);
      Dots s = autoSlice(mid, A, B);
      for (Pt& p : s) p.b -= q.at;
      // what lies before and after the range keeps its line up to the edge; where the value jumps there, a second dot
      const Dots& was = base(q.clip);
      Dots all;
      if (!was.empty() && A > q.at + 1e-6 && fRange != Range::Lane) {
        const double e = A - q.at;
        Dots l = autoSlice(was, std::min(was.front().b, e), e);
        if (std::fabs(l.back().v - s.front().v) < 1e-6) l.pop_back(); else l.back().b = std::max(l.size() > 1 ? l[l.size() - 2].b : 0.0, e - kJump);
        all = std::move(l);
      }
      Dots r;
      if (!was.empty() && B < q.end - 1e-6 && fRange != Range::Lane) {
        const double e = B - q.at;
        r = autoSlice(was, e, std::max(was.back().b, e));
        if (std::fabs(r.front().v - s.back().v) < 1e-6) s.pop_back(); else r.front().b = std::min(r.size() > 1 ? r[1].b : 1e12, e + kJump);
      }
      all.insert(all.end(), s.begin(), s.end());
      all.insert(all.end(), r.begin(), r.end());
      out[q.clip] = std::move(all);
    }
  }
  if (fParam && out[""].empty() && !now("").empty() && !fOrig[""].empty()) {  // the last dot was taken away: the lane stays, at rest
    song::Lane L;
    L.key = fKey;
    L.param = true;
    out[""] = {P(a, fS->laneRest(L))};
  }
  // write what differs; copies that are linked follow the first one by themselves
  const bool ours = fAt > 0 && !S->history().undoSteps().empty() && S->history().undoSteps().back().label == kStep;
  const bool join = *tag && fTag == tag && ours;
  bool wrote = false;
  std::set<std::string> links;
  auto link = [&](const std::string& clip) { int ti, ci; return S->findClip(clip, ti, ci) ? S->tracks[ti].clips[ci].link : std::string(); };
  std::vector<std::string> order;
  for (const Part& q : under) if (const std::string l = link(q.clip); l.empty() || links.insert(l).second) order.push_back(q.clip);
  for (const auto& [clip, p] : out)
    if (std::none_of(under.begin(), under.end(), [&, id = clip](const Part& q) { return q.clip == id; }))
      if (const std::string l = link(clip); l.empty() || links.insert(l).second) order.push_back(clip);
  for (const std::string& clip : order) {
    const Dots& p = out[clip];
    if (same(now(clip), p)) continue;
    if (!wrote && join) S->amendNext();
    S->setPoints(t, fKey, clip, p, true, kStep);
    wrote = true;
  }
  S->endLive();  // whatever is edited next elsewhere is a step of its own; the same control again joins this one
  for (const auto& [clip, p] : fBase) fOut[clip] = now(clip);
  if (wrote) {
    if (!join) { fSteps.resize((size_t)fAt + 1); fSteps.push_back({}); ++fAt; }
    fSendLater = true;
  }
  fSteps[(size_t)fAt] = step();
  fTag = wrote || join ? tag : "";  // nothing changed yet: what comes next is a step of its own, not part of the one before
  if (fSendLater && (send || fParam)) {
    if (fParam) fS->autoChanged(); else fS->envelopesChanged();
    fSendLater = false;
  } else if (wrote) redrawLane();
  fBusy = false;
  showRange();
}

void AutoEditor::settle() {
  fTag.clear();
  if (fS->song()) fS->song()->endGesture();
  if (!fSendLater || fDone) return;
  fSendLater = false;
  fBusy = true;
  fS->envelopesChanged();
  fBusy = false;
}

void AutoEditor::reset() {
  static_cast<AutoControls&>(*this) = AutoControls();
  for (auto& [c, p] : fBase) p = fOrig[c];
  show();
  run("", true);
}

// ============================================================================================ undo, Apply, Cancel

AutoEditor::Step AutoEditor::step() const { return {*this, fRange, r0, r1, fBase, fOut}; }

// how many of the newest undo steps are this window's
int AutoEditor::ourSteps() const {
  const auto& u = fS->song()->history().undoSteps();
  int n = 0;
  while (n < fAt && n < (int)u.size() && u[u.size() - 1 - (size_t)n].label == kStep) ++n;
  return n;
}

void AutoEditor::takeBack() {
  song::Song* S = fS->song();
  if (!S || fAt == 0) return;
  const bool busy = fBusy;
  fBusy = true;
  if (ourSteps() >= fAt) for (int i = 0; i < fAt; ++i) S->undo();
  else {  // something else was changed in between: that stays
    for (const auto& [clip, p] : fOrig) if (!same(now(clip), p)) S->setPoints(track(), fKey, clip, p, true, kStep);
    S->endGesture();
  }
  fAt = 0;
  fBusy = busy;
}

void AutoEditor::finish(bool keep) {
  if (fDone) return;
  fDone = true;
  if (song::Song* S = fS->song()) {
    S->endGesture();
    redrawLane();
    if (!keep) takeBack();
    else if (fAt > 1 && ourSteps() >= fAt) S->squashSince(S->history().undoSteps().size() - (size_t)fAt, kStep);
    if (fParam) { fS->edited(false); fS->autoChanged(); } else fS->envelopesChanged();
  }
  if (View::alive(fLib) && window()) window()->closeLayer(fLib);
  fLib = nullptr;
  fS->closeAutoEditor(this);
}

void AutoEditor::songEdited() {
  if (fBusy || fDone || !window()) return;
  song::Song* S = fS->song();
  int ti, ci;
  if (!S || lane() < 0 || (!fParam && !S->findClip(fClip, ti, ci))) { finish(true); return; }
  for (auto it = fBase.begin(); it != fBase.end();)  // clips that are gone
    if (!it->first.empty() && !S->findClip(it->first, ti, ci)) { fOut.erase(it->first); fOrig.erase(it->first); it = fBase.erase(it); } else ++it;
  auto is = [&](const DotsBy& d) { return std::all_of(fBase.begin(), fBase.end(), [&](const auto& k) { auto f = d.find(k.first); return same(now(k.first), f == d.end() ? (fOrig[k.first]) : f->second); }); };
  double a = r0, b = r1;
  if (!is(fOut)) {
    int found = -1;  // undo or redo of a step of this window: the controls go along
    for (int d = 1; d < (int)fSteps.size() && found < 0; ++d)
      for (int i : {fAt - d, fAt + d}) if (found < 0 && i >= 0 && i < (int)fSteps.size() && is(fSteps[(size_t)i].out)) found = i;
    if (found >= 0) {
      const Step s = fSteps[(size_t)found];
      fAt = found;
      static_cast<AutoControls&>(*this) = s.c;
      for (auto& [c, p] : fBase) { auto f = s.base.find(c); p = f == s.base.end() ? fOrig[c] : f->second; }
      if (s.range != Range::Bars) { fRange = s.range; moveRange(s.r0, s.r1); }
    } else {  // changed on the lane itself: that is the new start
      static_cast<AutoControls&>(*this) = AutoControls();
      for (auto& [c, p] : fBase) p = now(c);  // Reset still knows the line from before the editor
      fAt = 0;
      fSteps.assign(1, {});
    }
    for (auto& [c, p] : fBase) fOut[c] = now(c);
    fSteps[(size_t)fAt] = step();
    fTag.clear();
    show();
  } else if (fRange != Range::Free && rangeOf(fRange, a, b) && (std::fabs(a - r0) > 1e-6 || std::fabs(b - r1) > 1e-6)) {
    // the clip, the loop or the lane has another place or length now: what was done stays, the controls start again there
    if (!idle() && fRange != Range::Lane) { for (auto& [c, p] : fBase) p = now(c); static_cast<AutoControls&>(*this) = AutoControls(); show(); }
    if (idle()) moveRange(a, b);
  }
  showRange();
}

// ============================================================================================ following

void AutoEditor::clipPicked(const std::string& id) {
  song::Song* S = fS->song();
  int ti, ci;
  if (fBusy || fDone || id == fClip || !S || !S->findClip(id, ti, ci) || S->tracks[ti].id != fTrack) return;
  if (fParam && fRange != Range::Clip) { fClip = id; showRange(); return; }
  if (!fParam && fRange != Range::Clip) {  // the range spans clips: it stays, only the clip it is named after changes
    fClip = id;
    show();
    return;
  }
  // back at a clip that was left with changes: they come along
  for (size_t i = 0; i < fStash.size(); ++i)
    if (fStash[i].clip == id) { const Step s = fStash[i].s; fStash.erase(fStash.begin() + (long)i); switchClip(id, &s); return; }
  switchClip(id, nullptr);
}

void AutoEditor::goBack() {
  if (fStash.empty()) return;
  const Left l = fStash.front();
  fStash.pop_front();
  int ti, ci;
  if (fS->song() && fS->song()->findClip(l.clip, ti, ci)) switchClip(l.clip, &l.s);
  else show();
}

// another clip: the one that is left gets its old line back and its changes are kept aside
void AutoEditor::switchClip(const std::string& id, const Step* s) {
  if (fAt > 0) {
    fStash.push_front({fClip, step()});
    if (fStash.size() > 8) fStash.pop_back();
    takeBack();
    fBusy = true;
    if (fParam) fS->autoChanged(); else fS->envelopesChanged();
    fBusy = false;
  }
  redrawLane();
  fClip = id;
  fOrig.clear(); fBase.clear(); fOut.clear();
  fTag.clear();
  fAt = 0;
  static_cast<AutoControls&>(*this) = AutoControls();
  setRange(Range::Clip);
  for (const Part& q : parts()) base(q.clip);
  fSteps = {step()};
  if (s) {
    static_cast<AutoControls&>(*this) = s->c;
    for (const auto& [c, p] : s->base) if (int ti, ci; c.empty() || fS->song()->findClip(c, ti, ci)) { base(c); fBase[c] = p; }
    run("", true);
  }
  show();
  lookAt();
}

void AutoEditor::playheadTo(double beat) {
  if (fRange != Range::Bars || fDone || fBusy || fHand.part || std::fabs(beat - r0) < 1e-6) return;
  double a, b;
  if (!rangeOf(Range::Bars, a, b)) return;
  moveRange(a, b);
  if (idle() && fAt == 0) showRange(); else run("playhead", true);
}

// ============================================================================================ what is shown

void AutoEditor::redrawLane() { invalidate(); }

void AutoEditor::showRange() {
  song::Song* S = fS->song();
  if (!fInfo || !S) return;
  const std::string n = rangeName();
  fRangeBtn->setText((fRange == Range::Free ? std::string("Range") : n) + " \xE2\x96\xBE");
  const auto at = S->sigs.pos(r0 + 1e-9);
  const double start = 1 + at.bar + (r0 - at.start) / std::max(1e-6, at.len), len = bars();
  if (std::fabs(fStart->value() - start) > 1e-9) fStart->setValue(start);
  if (std::fabs(fLen->value() - len) > 1e-9) fLen->setValue(len);
  size_t k = 0;
  for (const Part& q : parts()) for (const Pt& p : now(q.clip)) if (q.at + p.b >= r0 - 1e-6 && q.at + p.b <= r1 + 1e-6) ++k;
  fInfo->setText(std::to_string(k) + (k == 1 ? " dot" : " dots"));
  if (NumberField* f = fCycles ? fCycles : fRate; f && !f->editing() && std::fabs(f->value() - cycles) > 1e-9) f->setValue(cycles);
  fResetBtn->setEnabled(fAt > 0 || !idle() || std::any_of(fBase.begin(), fBase.end(), [&](const auto& b) { auto o = fOrig.find(b.first); return o != fOrig.end() && !same(now(b.first), o->second); }));
  // Slide reaches half the range to each side, in steps of the grid that suits its length
  const double half = std::max(0.25, (r1 - r0) / 2);
  if (half != fHalf && !fMoves.empty()) {
    fHalf = half;
    AutoTile::Way w{-half, half, 0, half > 8 ? 2.0 : 1.5};
    for (double g = 0.25; g <= half; g *= 2) for (double m : {1.0, 1.5}) if (g * m <= half && (m == 1 || g >= 0.5)) { w.holds.push_back(g * m); w.holds.push_back(-g * m); }
    fMoves[0]->setWay(std::move(w));
  }
  invalidate();
}

void AutoEditor::show() {
  song::Song* S = fS->song();
  if (!S || track() < 0 || lane() < 0 || !fBackBtn) return;
  if (gen == "flat") fLevel = (lo + hi) / 2;
  if (const AutoShape* sh = autoShape(gen)) {
    if (const ShapeParam* p = sh->param(ShapeParam::Form); p && form < 0) form = p->rest;
    if (const ShapeParam* p = sh->param(ShapeParam::Count)) fCount = count > 0 ? count : p->rest;
  }
  buildShape();
  fShape->refresh();
  fFlipBtn->setOn(flip);
  fRevBtn->setOn(reverse);
  for (const auto* v : {&fOwn, &fMoves}) for (AutoTile* t : *v) t->refresh();
  fBend->invalidate();
  fBackBtn->setHidden(fStash.empty());
  if (!fStash.empty()) {
    int a, b;
    std::string n = S->findClip(fStash.front().clip, a, b) ? S->tracks[a].clips[b].name : std::string();
    if (n.size() > 24) n = utf8::cut(n, 23) + "\xE2\x80\xA6";
    fBackBtn->setText("Back to " + (n.empty() ? std::string("the clip before") : n));
  }
  showRange();
}

bool AutoEditor::key(const KeyEvent& e) {
  View* f = window() ? window()->focused() : nullptr;
  if ((f && f->typing()) || (e.mods & (kPrimary | kAlt | kShift))) return false;
  if (e.key == Key::Escape || e.key == Key::Enter) { finish(true); return true; }
  return false;
}

}  // namespace fn::ui
