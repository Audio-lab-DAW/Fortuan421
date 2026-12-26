// Fortuan Native: the Remove silence window (designed with Ilja, 24 and 25 Dec 2026: round three of the design page).
//
//   - What it does to the clips happens in the song at once, in front of the user: the parts are real clips while the window is
//     open (Song::tryClips), so they move up, get quieter or fall apart in the arrangement, and the song plays them like that.
//     The blue button keeps them, the X or Escape puts everything back. All of it is one undo step.
//   - What the recording is (vocals, drums, speech, an instrument) is heard when it opens (kind.h) and sets everything up.
//   - One picture of one pause, and a thin line from every control to the part of it that the control changes. The end of a
//     sound always stands at a quarter and the next start at three quarters, so the picture stands still while a dial turns.
//   - On the clips: the same plain picture, the threshold as a line that can be dragged, a click keeps a part or lets it go.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <unordered_map>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "clipfx/panel.h"
#include "clipfx/silence.h"
#include "clipfx/tools.h"
#include "core/ui/flat.h"
#include "core/ui/win_tab.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathBuilder.h"
#include "include/effects/SkDashPathEffect.h"
#include "yoga/Yoga.h"

namespace fn::clipfx {
using fm::Value;
using namespace ui;

namespace {
constexpr float kLow = -72;  // the foot of every picture, dB
const char* const kMinus = "\xE2\x88\x92";

std::string msText(double v) {
  char b[24];
  if (v >= 1) std::snprintf(b, sizeof b, "%.2f s", v);
  else std::snprintf(b, sizeof b, "%d ms", (int)std::lround(v * 1000));
  return b;
}
std::string dbText(double v) { return (v < 0 ? kMinus : "") + std::to_string((int)std::lround(std::fabs(v))) + " dB"; }
float yOf(double db, float top, float h) { return top + h - (float)((std::clamp(db, (double)kLow, 0.0) - kLow) / -kLow) * h; }

// ---- the settings: key, name, range, step, how the travel bends
enum What { Nothing, Thr, Post, Pre, Gap, Fade, Leave, Down };
struct Range { const char* name; double lo, hi, step, bend; std::string (*text)(double); const char* tip; };
const Range& rangeOf(What w) {
  static const Range R[] = {
      {"", 0, 1, 1, 1, msText, ""},
      {"Threshold", -66, -6, 1, 1, dbText, "Louder than this is sound"},
      {"Keep after", 0, 1, .01, 2.4, msText, "Extra time after each sound, for its tail"},
      {"Keep before", 0, .3, .002, 2.4, msText, "Extra time before each sound, for a soft start"},
      {"Skip pauses under", .02, 2, .01, 2.4, msText, "Shorter pauses are left alone"},
      {"Fade at cuts", 0, .1, .001, 1.6, msText, "So a cut never clicks"},
      {"Pause to leave", 0, 1.5, .05, 1.4, msText, "This much of each gap stays"},
      {"Quieter by", 3, 36, 1, 1, dbText, "How far the pauses go down"},
  };
  return R[w];
}
double& field(SilenceOpts& o, What w) {
  switch (w) {
    case Post: return o.post;
    case Pre: return o.pre;
    case Gap: return o.gap;
    case Fade: return o.fade;
    case Leave: return o.leave;
    case Down: return o.down;
    default: return o.thrDb;
  }
}
float travel(What w, double v) { const Range& r = rangeOf(w); return (float)std::pow(std::clamp((v - r.lo) / (r.hi - r.lo), 0.0, 1.0), 1 / r.bend); }
double valueAt(What w, float t) { const Range& r = rangeOf(w); return std::clamp(std::round((r.lo + (r.hi - r.lo) * std::pow(std::clamp(t, 0.f, 1.f), r.bend)) / r.step) * r.step, r.lo, r.hi); }

// a control that says when the pointer or the keys are on it: its line and its part of the picture light up
template <class B>
class Lit : public B {
 public:
  using B::B;
  std::function<void(bool)> onLit;
  void hoverWithin(bool in) override { B::hoverWithin(in); if (onLit) onLit(in || this->focused()); }
  void focusChanged() override { B::focusChanged(); if (onLit) onLit(this->focused()); }
};

// ---- the six results
struct Result { Silence what; const char *name, *button, *step, *say; };
const Result kResult[] = {
    {Silence::Cut, "Cut out", "Remove silence", "Remove silence", "Pauses are cut out. Every part stays where it was in the song."},
    {Silence::Close, "Close gaps", "Remove silence", "Remove silence", "Pauses are cut out and the later parts move up to fill them."},
    {Silence::Ends, "Trim ends", "Trim clip", "Trim silent ends", "Only the silence before the first sound and after the last one goes."},
    {Silence::Split, "Only split", "Split clip", "Split at pauses", "Nothing is removed. The clip is cut at every pause, so you can move the parts yourself."},
    {Silence::Quiet, "Turn down", "Turn down", "Turn pauses down", "The clip stays whole. The pauses get quieter, which sounds more natural than nothing at all."},
    {Silence::Swap, "Only pauses", "Keep only pauses", "Keep only pauses", "The other way round: the sounds go and only the pauses stay, for room noise or bleed."},
};

class Tile : public View {
 public:
  Tile(int i, std::function<void(int)> pick) : fI(i), fPick(std::move(pick)) { width(62).height(47); cursor = Cursor::Point; tip = kResult[i].say; }
  bool canFocus() const override { return true; }
  bool enterPresses() const override { return true; }
  void setOn(bool on) { if (on != fOn) { fOn = on; invalidate(); } }
  bool on() const { return fOn; }
  std::string describe() const override { return kResult[fI].name; }
  bool pointer(const PointerEvent& e, SkPoint) override { if (e.kind == PointerEvent::Down && e.button == 0) { fPick(fI); return true; } return false; }
  bool key(const KeyEvent& e) override { if (e.down && (e.key == Key::Enter || e.key == Key::Space)) { fPick(fI); return true; } return false; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& th = x.th;
    const SkRect r = bounds();
    c->drawRRect(cornered(r, 3), fillP(fOn ? mix(th.accentFill, th.panel, 0.32f) : hovered() ? mix(th.ink, th.well, 0.08f) : wellGround(th.well)));
    c->drawRRect(cornered(r.makeInset(0.5f, 0.5f), 3), lineP(fOn ? th.accent : boxEdge(th.line)));
    const SkColor ink = fOn ? th.ink : th.lab;
    const std::string n = kResult[fI].name;
    textAt(c, x, n, std::round(r.centerX() - textW(x, n, 10) / 2), r.bottom() - 6, 10, ink);
    c->save();  // the clip afterwards, on a drawing 56 x 22
    c->translate(std::round(r.centerX() - 24.5f), 5);
    c->scale(0.875f, 0.875f);
    auto box = [&](float px, float w, float h) { c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(px, 11 - h / 2, w, h), 1, 1), fillP(ink)); };
    auto gone = [&](float px, float w) {
      SkPaint p = lineP(withAlpha(ink, .55f), 1);
      p.setAntiAlias(true);
      const SkScalar dash[2] = {2, 2};
      p.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(dash, 2), 0));
      c->drawRect(SkRect::MakeXYWH(px, 3, w, 16), p);
    };
    auto cut = [&](float px) { c->drawRect(SkRect::MakeXYWH(px - .5f, 1, 1, 20), fillP(ink)); };
    switch (kResult[fI].what) {
      case Silence::Cut: gone(17, 7); gone(38, 6); box(2, 14, 16); box(25, 12, 16); box(45, 9, 16); break;
      case Silence::Close: {
        box(2, 14, 16); box(17, 12, 16); box(30, 9, 16);
        SkPaint p = lineP(ink, 1.5f);
        p.setAntiAlias(true);
        c->drawLine(53, 11, 43, 11, p); c->drawLine(47, 7, 43, 11, p); c->drawLine(47, 15, 43, 11, p);
        break;
      }
      case Silence::Ends: gone(2, 8); gone(46, 8); box(11, 34, 16); break;
      case Silence::Split: box(2, 13, 16); box(16, 8, 5); box(25, 12, 16); box(38, 6, 5); box(45, 9, 16); for (float q : {15.5f, 24.5f, 37.5f, 44.5f}) cut(q); break;
      case Silence::Quiet: box(2, 14, 16); box(16, 9, 6); box(25, 12, 16); box(37, 8, 6); box(45, 9, 16); break;
      case Silence::Swap: gone(2, 14); gone(25, 12); gone(45, 9); box(17, 7, 6); box(38, 6, 6); break;
    }
    c->restore();
  }

 private:
  int fI;
  bool fOn = false;
  std::function<void(int)> fPick;
};

// one flat shape of a sound on the dB scale, from x0 to x1. at(i): dB of column i (also a little outside); face(i): which of
// `col` it is filled with
template <class At, class Face>
void flatShape(SkCanvas* c, float x0, float x1, float top, float h, At&& at, Face&& face, const SkColor* col) {
  const int n = (int)std::lround(x1 - x0);
  if (n <= 0) return;
  static thread_local std::vector<float> v;
  v.resize((size_t)n + 7);
  for (int i = -3; i < n + 4; ++i) v[(size_t)(i + 3)] = at(i);
  auto y = [&](int i) { float s = 0; int k = 0; for (int q = 0; q < 7; ++q) if (const float d = v[(size_t)(i + q)]; d > -900) { s += d; ++k; } return yOf(k ? s / (float)k : kLow, top, h); };
  for (int i = 0; i < n;) {
    const int f = face(i);
    int e = i + 1;
    while (e < n && face(e) == f) ++e;
    if (col[f]) {
      SkPathBuilder p;
      p.moveTo(x0 + (float)i, top + h);
      for (int q = i; q < e; ++q) p.lineTo(x0 + (float)q + (q == i ? 0.f : .5f), y(q));
      p.lineTo(x0 + (float)e, y(e - 1));
      p.lineTo(x0 + (float)e, top + h);
      p.close();
      c->drawPath(p.detach(), fillP(col[f]));
    }
    i = e;
  }
}
float dbAt(const Loud& l, double a, double b) { return a < 0 || a >= l.seconds ? -1000.f : 20 * std::log10(std::max(l.top(a, b), 1e-5f)); }

// one clip the window works on, as it was when it opened
struct Source {
  std::string id, track;
  Value was;
  ClipJob job;
  Loud loud;
  double t0 = 0;                    // where it starts in the song, seconds
  Kind kind = Kind::Vocals;
  SilenceOpts o;
  double found = -45;               // the threshold found for it
  std::vector<double> hand;         // clicked parts: seconds of the clip
  std::vector<Span> raw, made;      // sounds and pauses as found; with the clicks and the chosen result
  SilencePlan plan;
  std::vector<std::string> ids;     // names for its parts
  Buf sound;                        // as it sounds, for Play
};

class SilenceWin;

// the picture of one pause, the four controls around it and the lines between them
class Stage : public View {
 public:
  explicit Stage(SilenceWin* w);
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  Cursor cursorAt(SkPoint p, uint32_t) const override;
  bool dragsLayer(SkPoint p) const override { return !pic().contains(p.x(), p.y()); }
  void hoverChanged() override;
  std::string describe() const override { return "remove silence picture"; }
  static SkRect pic() { return SkRect::MakeXYWH(94, 0, 322, 142); }
  static constexpr float kW = 416, kH = 224;
  // where a time of the clip is in the picture
  struct Look {
    bool ok = false, left = false, right = false, fold = false;
    double a = 0, b = 0, e0 = 0, s1 = 0, scale = 1;
    float x(double s) const;
    double at(float x) const;
  };
  Look look() const;

 private:
  What zone(SkPoint p, int* side = nullptr) const;
  SilenceWin* fW;
  What fDrag = Nothing;
};

class SilenceWin : public Box, public SilenceWork {
 public:
  SilenceWin(ClipFx& fx, ArrangeScreen& arr, std::vector<Source> src);
  ~SilenceWin() override;
  std::string describe() const override { return "Remove silence"; }

  // ---- what the picture reads
  Source& lead() { return fSrc[0]; }
  bool tied() const { return fSrc.size() > 1 && fSame->on(); }
  What hot = Nothing;
  void light(What w) { if (w == hot) return; hot = w; fStage->invalidate(); fArr.timeline()->invalidate(); }
  Silence mode() const { return kResult[fMode].what; }
  void put(What w, double v);
  double get(What w) { return field(lead().o, w); }
  void step(int d);
  int pauses() const { int n = 0; for (const Span& s : fSrc[0].raw) n += !s.keep; return n; }
  const Span* pause() const {
    int n = 0;
    for (const Span& s : fSrc[0].raw) if (!s.keep && n++ == fAt) return &s;
    return nullptr;
  }
  bool hold = false;            // the hand has something in the picture
  double heardAt() const;       // the lead clip's second that sounds now, -1 = none
  SkColor colour(const Theme& th) const { const int t = fArr.song()->trackIndex(fSrc[0].track); return t < 0 ? th.accent : th.clipCol(fArr.song()->tracks[(size_t)t].color); }

  // ---- on the clips: what the arrangement asks of it
  struct OnClips : ClipWork {
    SilenceWin* w;
    explicit OnClips(SilenceWin* win) : w(win) {}
    bool draws(const std::string& id) const override { return w->fParts.count(id) > 0; }
    void drawClip(SkCanvas* c, const Ctx& x, const std::string& id, const SkRect& body, float x0, float ppb) override { w->paintPart(c, x, id, body, x0, ppb); }
    void drawOver(SkCanvas* c, const Ctx& x) override { w->paintClips(c, x); }
    bool pointer(const PointerEvent& e, SkPoint p) override { return w->onClips(e, p); }
    bool cursor(SkPoint p, Cursor& c) const override { return w->shape(p, c); }
    void escape() override { w->cancel(); }
  };

  // ---- SilenceWork
  void songEdited() override;
  void songGone() override { fTry = {}; leave(); close(); }
  void songEnds() override { cancel(); }

  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape && e.down) { cancel(); return true; }
    return false;
  }
  bool tick(double now) override;

  void cancel();
  void keep();

 private:
  friend class Stage;
  void lay();               // the clips anew, and the window with them
  void settle();            // the engine hears of it once the hand rests
  void sync();
  void setKind(Kind k);
  void leave();             // off the arrangement
  void close() { quiet(); if (window()) window()->closeLayer(this); }
  void find();              // the thresholds for the kinds as they are
  Loud together(double& from) const;
  void paintPart(SkCanvas* c, const Ctx& x, const std::string& id, const SkRect& body, float x0, float ppb);
  void paintClips(SkCanvas* c, const Ctx& x);
  bool onClips(const PointerEvent& e, SkPoint p);
  bool shape(SkPoint p, Cursor& c) const;
  struct Band { bool ok = false; float x0 = 0, x1 = 0, top = 0, h = 0; };
  Band band(const Source& s) const;                   // the clip's place in the timeline, all its parts together
  double secondsAt(const Source& s, float x) const;   // the clip's second under x, -1 = none
  float xAt(const Source& s, double sec) const;       // the other way
  const SilenceOpts& optsOf(const Source& s) const { return tied() ? fSrc[0].o : s.o; }
  // ---- listening
  enum Hear { HResult, HGone, HAll };
  void play(double from);   // seconds of the song, as the original lies there
  void quiet();
  double songAt() const;    // where the original lies that sounds now
  void lines();             // redraws the moving line
  template <class T> T* control(What w, T* v);

  ClipFx& fFx;
  std::shared_ptr<ClipFx> fHold;
  ArrangeScreen& fArr;
  std::vector<Source> fSrc;
  song::Song::Try fTry;
  std::vector<std::string> fSelWas;
  double fBpm = 0;
  std::unordered_map<std::string, std::pair<int, int>> fParts;  // a clip in the song: whose part it is, and which
  int fMode = 0, fAt = 0;
  double fAtSec = -1;           // the middle of the pause in the picture: it stays the one shown while a setting changes
  bool fSelf = false, fDone = false;
  int fGrab = 0;                // the hand on the clips: 1 = the threshold, 2 = a part was clicked
  OnClips fClips{this};
  double fDue = -1;
  Hear fHear = HResult;
  bool fPlaying = false;
  double fFrom = 0, fSince = 0, fLen = 0, fBase = 0;  // where in the mix it began, when (frame clock), its length, the song second it starts at
  int fLine = 0;

  Stage* fStage = nullptr;
  Button *fKind = nullptr, *fAuto = nullptr, *fPlay = nullptr, *fGo = nullptr;
  Toggle* fSame = nullptr;
  View* fSameRow = nullptr;
  Label *fSay = nullptr, *fInfo = nullptr;
  std::vector<Tile*> fTiles;
  std::vector<Button*> fHears;
  Lit<Dial>*fThr = nullptr, *fPost = nullptr, *fPre = nullptr;
  Lit<Slider>*fGap = nullptr, *fFade = nullptr, *fLeave = nullptr, *fDown = nullptr;
};

void place(View* v, float x, float y) {
  YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(v->node(), YGEdgeLeft, x);
  YGNodeStyleSetPosition(v->node(), YGEdgeTop, y);
}

// ======================================================================= the window

template <class T> T* SilenceWin::control(What w, T* v) {
  v->tip = std::string(rangeOf(w).tip) + ". Double-click for the usual value.";
  v->format = [w](float t) { return rangeOf(w).text(valueAt(w, t)); };
  v->onChange = [this, w](float t) { put(w, valueAt(w, t)); };
  v->onLit = [this, w](bool on) { if (on) light(w); else if (hot == w && !hold) light(Nothing); };
  return v;
}

SilenceWin::SilenceWin(ClipFx& fx, ArrangeScreen& arr, std::vector<Source> src)
    : Box(Box::Panel2, 8, true), fFx(fx), fHold(fx.shared_from_this()), fArr(arr), fSrc(std::move(src)) {
  width(652).padding(12).gap(10);
  outset = 14;
  fSelWas = arr.selected();
  fBpm = arr.song()->bpm;

  View* top = add<View>();
  top->row().alignItems(1).gap(10);
  fKind = top->add<Button>("", [this] {
    std::vector<ui::MenuItem> m;
    for (int k = 0; k < kKinds; ++k) { ui::MenuItem i; i.label = kKindName[k]; i.check = true; i.checked = (int)lead().kind == k; i.run = [this, k] { setKind((Kind)k); }; m.push_back(i); }
    const SkRect r = fKind->winRect();
    openMenu(*window(), m, {r.left(), r.bottom() + 2}, this);
  })->drop();
  fKind->tip = "What the recording is. Fortuan hears it by itself and sets everything up for it; choose another one here if it is wrong.";
  fSameRow = top->add<View>();
  fSameRow->row().alignItems(1).gap(6);
  // several microphones of one take: cut together, so they stay in step
  bool take = fSrc.size() > 1;
  for (const Source& s : fSrc) take = take && std::fabs(s.t0 - fSrc[0].t0) < .02 && (&s == &fSrc[0] || s.track != fSrc[0].track);
  fSame = fSameRow->add<Toggle>(take, [this](bool) { find(); lay(); });
  fSameRow->add<Label>(fSrc.size() == 2 ? "Same cuts on both clips" : "Same cuts on all " + std::to_string(fSrc.size()) + " clips", 1, Label::Lab);
  fSameRow->tip = "For one take on several microphones: a cut in one is a cut in all";
  fSameRow->setHidden(fSrc.size() < 2);
  addWinTab(this, top, fSrc.size() > 1 ? "Remove silence \xC2\xB7 " + std::to_string(fSrc.size()) + " clips" : "Remove silence", [this] { cancel(); });

  View* mid = add<View>();
  mid->row().gap(16);
  fStage = mid->add<Stage>(this);
  auto dial = [&](What w, float size, float cx, float y) {
    Lit<Dial>* d = control(w, fStage->add<Lit<Dial>>(rangeOf(w).name, size));
    d->refresh();  // its number in the words of `format`
    place(d, cx - Dial::room(size == Dial::kLead ? Dial::Lead : Dial::Cap, size) / 2, y);
    return d;
  };
  const SkRect P = Stage::pic();
  fThr = dial(Thr, Dial::kLead, 38, 14);
  fAuto = fStage->add<Button>("Auto", [this] { find(); put(Thr, lead().found); });
  fAuto->width(52);
  fAuto->tip = "Finds the threshold by itself, between the quiet and the loud of the recording";
  place(fAuto, 12, 92);
  fPost = dial(Post, Dial::kStd, P.left() + P.width() * .19f, 166);
  fPre = dial(Pre, Dial::kStd, P.left() + P.width() * .81f, 166);
  Label* g = fStage->add<Label>(rangeOf(Gap).name, 1, Label::Lab);
  g->center().oneLine();
  g->width(116);
  place(g, P.centerX() - 58, 173);
  fGap = control(Gap, fStage->add<Lit<Slider>>(104.f));
  fGap->setLook(Slider::Text, "");
  place(fGap, P.centerX() - 52, 190);

  View* right = mid->add<View>();
  right->width(196).gap(6);
  right->add<Label>("What happens to the silence", 2, Label::Ink, 600);
  for (int r = 0; r < 2; ++r) {
    View* row = right->add<View>();
    row->row().gap(5);
    for (int i = 0; i < 3; ++i) fTiles.push_back(row->add<Tile>(r * 3 + i, [this](int k) { fMode = k; lay(); }));
  }
  fSay = right->add<Label>("", 1, Label::Lab);
  fSay->lines(3);
  fSay->height(46);
  auto slider = [&](What w) {
    Lit<Slider>* s = control(w, right->add<Lit<Slider>>(196.f));
    s->setLook(Slider::Named, rangeOf(w).name);
    s->nameWidth = 92;
    return s;
  };
  fFade = slider(Fade);
  fLeave = slider(Leave);
  fDown = slider(Down);

  View* foot = add<View>();
  foot->row().alignItems(1).gap(8);
  fPlay = foot->add<Button>("Play", [this] { if (fPlaying) quiet(); else play(fSrc[0].t0); });
  fPlay->width(54);
  fPlay->tip = "Plays the clip by itself. The song's own Play plays the result too, with everything else.";
  View* what = foot->add<View>();
  what->row().gap(2);
  const char* const hear[] = {"Result", "What goes", "Original"};
  for (int i = 0; i < 3; ++i) fHears.push_back(what->add<Button>(hear[i], [this, i] { const double at = songAt(); fHear = (Hear)i; if (fPlaying) play(at); sync(); }));
  fInfo = foot->add<Label>("", 2, Label::Ink);
  fInfo->oneLine();
  fInfo->grow();
  fGo = foot->add<Button>("Remove silence", [this] { keep(); });

  fArr.clipWork = &fClips;
  fFx.silence = this;
  find();
  for (Source& s : fSrc) s.o.thrDb = s.found;
  lay();
  fAt = pauses() > 1 && !fSrc[0].raw[0].keep ? 1 : 0;  // the first pause with a sound before it
  if (const Span* q = pause()) fAtSec = (q->a + q->b) / 2;
}

SilenceWin::~SilenceWin() {
  if (fDone) return;
  fDone = true;  // the app closed it: as the X does
  if (fFx.silence == this) fFx.silence = nullptr;
  if (!View::alive(&fArr)) return;
  if (fArr.clipWork == &fClips) fArr.clipWork = nullptr;
  if (song::Song* S = fArr.song(); S && S->tryThere(fTry) && S->dropTry(fTry)) fArr.edited(true);
}

void SilenceWin::leave() {
  fDone = true;
  if (fArr.clipWork == &fClips) fArr.clipWork = nullptr;
  if (fFx.silence == this) fFx.silence = nullptr;
  fArr.timeline()->invalidate();
}

void SilenceWin::cancel() {
  if (fDone) return;
  quiet();
  leave();
  if (fArr.song()->dropTry(fTry)) {
    fArr.sel = {fSelWas.begin(), fSelWas.end()};
    fArr.edited(true);
  }
  close();
}

void SilenceWin::keep() {
  if (fDone || !fTry.before.isObj()) return;
  quiet();
  leave();
  const std::string said = std::string(kResult[fMode].step) + ": " + fInfo->text() + ". Undo brings everything back.";
  fTry = {};
  fArr.edited(true);
  fFx.model().notify(said, 1);
  close();
}

void SilenceWin::songEdited() {
  song::Song* S = fArr.song();
  if (fSelf || fDone || !S) return;
  if (!S->tryThere(fTry)) { fTry = {}; leave(); close(); return; }  // undone
  if (!S->tryStands(fTry)) {                                        // the user took the clips in the hand: they are the result now
    fTry = {};
    leave();
    fFx.model().notify("The clips stay as they are now. Undo brings the silence back.", 1);
    close();
    return;
  }
  if (S->bpm != fBpm) {
    fBpm = S->bpm;
    for (Source& s : fSrc) { s.job = fFx.model().job(s.was); if (Buf a; usedPart(fFx.model(), s.was, a)) s.loud = loudOf(a); s.t0 = s.job.tempo.on() ? s.job.tempo.secOf(s.job.start) : s.job.start * s.job.spb(); }
    lay();
  }
}

Loud SilenceWin::together(double& from) const {
  Loud c;
  from = 1e18;
  double to = 0;
  for (const Source& s : fSrc) { from = std::min(from, s.t0); to = std::max(to, s.t0 + s.loud.seconds); }
  c.seconds = to - from;
  c.peak.assign((size_t)std::ceil(c.seconds / c.block), 0.f);
  for (const Source& s : fSrc)
    for (size_t i = 0; i < s.loud.peak.size(); ++i) {
      const size_t q = (size_t)std::max(0.0, (s.t0 - from + (double)i * s.loud.block) / c.block);
      if (q < c.peak.size()) c.peak[q] = std::max(c.peak[q], s.loud.peak[i]);
    }
  return c;
}

void SilenceWin::find() {
  double from;
  const double both = tied() ? silenceThreshold(together(from), fSrc[0].kind) : 0;
  for (Source& s : fSrc) s.found = tied() ? both : silenceThreshold(s.loud, s.kind);
}

void SilenceWin::setKind(Kind k) {
  for (Source& s : fSrc) {
    const SilenceOpts was = s.o;
    s.kind = k;
    s.o = silenceFor(k);
    s.o.leave = was.leave;
    s.o.down = was.down;
    s.hand.clear();
  }
  find();
  for (Source& s : fSrc) s.o.thrDb = s.found;
  lay();
}

void SilenceWin::put(What w, double v) {
  const bool own = w == Thr && v == lead().found;  // Auto: every clip its own
  for (Source& s : fSrc) field(s.o, w) = own ? s.found : v;
  if (fTiles.empty()) return;
  lay();
}

void SilenceWin::step(int d) {
  const int n = pauses();
  if (n < 2) return;
  fAt = ((fAt + d) % n + n) % n;
  if (const Span* q = pause()) fAtSec = (q->a + q->b) / 2;
  fStage->invalidate();
  fArr.timeline()->invalidate();
}

void SilenceWin::lay() {
  song::Song* S = fArr.song();
  if (fDone || !S) return;
  const SilenceOpts o = lead().o;
  std::vector<Span> all;
  double from = 0;
  if (tied()) {
    const Loud c = together(from);
    all = silenceFind(c, o);
  }
  std::vector<song::Song::Try::Clip> now;
  std::vector<song::Song::TryMove> moved, cleared;
  std::vector<std::string> sel;
  bool any = false;
  for (Source& s : fSrc) {
    if (tied()) {  // its piece of the common cuts
      s.raw.clear();
      const double d = s.t0 - from;
      for (const Span& q : all) {
        const double a = std::max(0.0, q.a - d), b = std::min(s.loud.seconds, q.b - d);
        if (b - a > 1e-6) s.raw.push_back({a, b, q.keep});
      }
    } else {
      s.raw = silenceFind(s.loud, s.o);
    }
    std::vector<double> hand = s.hand;
    if (tied()) { hand.clear(); for (double t : lead().hand) hand.push_back(t + lead().t0 - s.t0); }
    s.made = silenceMade(s.raw, hand, mode());
    if (s.ids.empty()) s.ids.push_back(s.id);
    s.plan = silencePlan(s.was, s.job, s.track, s.made, optsOf(s), mode(), s.ids);
    any = any || !s.plan.now.empty();
    now.push_back({s.id, s.plan.now.empty() ? std::vector<Value>{s.was} : s.plan.now});
    for (const Value& v : now.back().now) sel.push_back(std::string(v.get("id").str()));
    moved.insert(moved.end(), s.plan.moved.begin(), s.plan.moved.end());
    cleared.insert(cleared.end(), s.plan.cleared.begin(), s.plan.cleared.end());
  }
  if (any || fTry.before.isObj()) {
    fSelf = true;
    const bool ok = S->tryClips(fTry, std::move(now), moved, cleared, kResult[fMode].step);
    if (ok) {
      fArr.sel = {sel.begin(), sel.end()};
      fArr.liveEdited();
    }
    fSelf = false;
    if (!ok) { fTry = {}; leave(); close(); return; }
  }
  fParts.clear();
  for (size_t i = 0; i < fSrc.size(); ++i) for (size_t k = 0; k < fSrc[i].plan.parts.size(); ++k) fParts[fSrc[i].plan.parts[k].id] = {(int)i, (int)k};
  if (fAtSec >= 0) {  // the pause it showed, or the one closest to it
    int n = 0;
    double best = 1e18;
    for (const Span& q : fSrc[0].raw) {
      if (q.keep) continue;
      if (const double d = std::max({0.0, q.a - fAtSec, fAtSec - q.b}); d < best) { best = d; fAt = n; }
      ++n;
    }
  }
  fDue = window() ? View::now() : 0;
  if (window()) animate();
  sync();
  fArr.timeline()->invalidate();
}

void SilenceWin::sync() {
  const SilenceOpts& o = lead().o;
  SilenceOpts usual = silenceFor(lead().kind);
  usual.thrDb = lead().found;
  auto set = [&](auto* v, What w) { v->defaultValue = travel(w, field(usual, w)); v->setValue(travel(w, get(w))); };
  set(fThr, Thr); set(fPost, Post); set(fPre, Pre); set(fGap, Gap); set(fFade, Fade); set(fLeave, Leave); set(fDown, Down);
  fAuto->setOn(o.thrDb == lead().found);
  fKind->setText(std::string(kKindName[(int)lead().kind]) + " \xE2\x96\xBE");
  for (size_t i = 0; i < fTiles.size(); ++i) fTiles[i]->setOn((int)i == fMode);
  fSay->setText(kResult[fMode].say);
  fFade->setHidden(mode() == Silence::Split);
  fLeave->setHidden(mode() != Silence::Close);
  fDown->setHidden(mode() != Silence::Quiet);

  int stay = 0;
  double gone = 0;
  bool sound = false;
  for (const Source& s : fSrc) {
    stay += s.plan.now.empty() ? 1 : s.plan.stay;
    if (!s.plan.now.empty()) gone += s.plan.gone;
    for (const Span& q : s.raw) sound = sound || q.keep;
  }
  char t[96];
  if (!sound) std::snprintf(t, sizeof t, "Nothing is louder than the threshold");
  else if (gone <= 0) std::snprintf(t, sizeof t, "No silence at this threshold");
  else if (mode() == Silence::Quiet) std::snprintf(t, sizeof t, "%.1f s gets quieter", gone);
  else std::snprintf(t, sizeof t, "%d %s, %.1f s %s", stay, stay == 1 ? "part stays" : "parts stay", gone, mode() == Silence::Split ? "is quiet" : "goes");
  fInfo->setText(t);
  fGo->setText(kResult[fMode].button);
  fGo->setOn(gone > 0);
  fGo->setEnabled(gone > 0);
  fPlay->setText(fPlaying ? "Stop" : "Play");
  for (int i = 0; i < 3; ++i) fHears[(size_t)i]->setOn(fHear == i);
  fStage->invalidate();
}

void SilenceWin::settle() {
  fSelf = true;
  fArr.edited(true);
  fSelf = false;
  if (fPlaying) play(songAt());
}

bool SilenceWin::tick(double t) {
  if (fDone) return false;
  if (fDue >= 0 && t - fDue >= .12) { fDue = -1; settle(); }
  if (fPlaying) {
    if (fArr.playing() || t - fSince + fFrom >= fLen) quiet();
    else lines();
  }
  return fDue >= 0 || fPlaying;
}

// ======================================================================= listening

void SilenceWin::play(double from) {
  song::Song* S = fArr.song();
  if (!S) return;
  fArr.engine().previewStop();
  if (fArr.playing()) fArr.stop();
  double end = 0, sr = 0;
  fBase = 1e18;
  for (Source& s : fSrc) {
    if (!s.sound.frames()) s.sound = clipSound(fFx.model(), s.was, true);
    if (!s.sound.frames()) continue;
    if (sr <= 0) sr = s.sound.sr;
    fBase = std::min(fBase, s.t0);
    end = std::max(end, s.t0 + s.sound.seconds());
  }
  if (sr <= 0) { fPlaying = false; fFx.model().notify("This clip's audio is not ready yet", 2); sync(); return; }
  const size_t N = (size_t)std::ceil((end - fBase) * sr);
  auto L = std::make_shared<std::vector<float>>(N, 0.f), R = std::make_shared<std::vector<float>>(N, 0.f);
  for (const Source& s : fSrc) {
    if (!s.sound.frames()) continue;
    const std::vector<float>&l = s.sound.ch[0], &r = s.sound.ch.back();
    const double step = s.sound.sr / sr, fade = std::max(.002, optsOf(s).fade), len = s.sound.seconds();
    // a piece of the recording to a place of its own, with a fade at each end that is a cut, or a level it fades to
    auto lay1 = [&](double a, double b, double at, float g, float beside) {
      const double f = std::min(fade, (b - a) / 2);
      const size_t n = (size_t)std::max(0.0, std::round((b - a) * sr)), put = (size_t)std::max(0.0, std::round((s.t0 - fBase + at) * sr));
      for (size_t i = 0; i < n && put + i < N; ++i) {
        const double t = (double)i / sr, q = (a * sr + (double)i) * step;
        const size_t k = (size_t)q;
        if (k + 1 >= l.size()) break;
        double e = 1;
        if (a > 1e-6) e = std::min(e, t / f);
        if (b < len - 1e-6) e = std::min(e, (b - a - t) / f);
        const float w = (float)(q - (double)k), v = beside + (g - beside) * (float)std::clamp(e, 0.0, 1.0);
        (*L)[put + i] += v * (l[k] + (l[k + 1] - l[k]) * w);
        (*R)[put + i] += v * (r[k] + (r[k + 1] - r[k]) * w);
      }
    };
    const bool same = s.plan.now.empty();
    if (fHear == HAll || (fHear == HResult && (same || mode() == Silence::Split))) { lay1(0, len, 0, 1, 1); continue; }
    if (fHear == HGone) {
      if (!same) for (const Span& q : s.made) if (!q.keep) lay1(q.a, q.b, q.a, 1, 0);
      continue;
    }
    if (mode() == Silence::Quiet) {
      const float g = (float)std::pow(10, -optsOf(s).down / 20);
      for (const Span& q : s.made) lay1(q.a, q.b, q.a, q.keep ? 1 : g, 1);
      continue;
    }
    for (const SilencePlan::Part& q : s.plan.parts) lay1(q.a, q.b, q.at, 1, 0);
  }
  // `from` is a place in the original: with closed gaps the result has it earlier
  double at = from - fBase;
  if (fHear == HResult && mode() == Silence::Close) {
    const double t = from - lead().t0;
    double to = 0;
    for (const SilencePlan::Part& q : lead().plan.parts) { if (t < q.a) { to = q.at; break; } to = q.at + std::min(t, q.b) - q.a; if (t < q.b) break; }
    at = lead().t0 - fBase + to;
  }
  fLen = (double)N / sr;
  if (at < 0 || at > fLen - .05) at = 0;
  fArr.engine().previewFrom(L, R, sr, at);
  fPlaying = true;
  fFrom = at;
  fSince = now();
  animate();
  sync();
}

void SilenceWin::quiet() {
  if (!fPlaying) return;
  fPlaying = false;
  fArr.engine().previewStop();
  fArr.timeline()->invalidate();
  sync();
}

double SilenceWin::heardAt() const {
  if (!fPlaying) return -1;
  const Source& s = fSrc[0];
  const double t = fBase + fFrom + now() - fSince - s.t0;
  if (fHear != HResult || mode() != Silence::Close) return t < 0 || t > s.loud.seconds ? -1 : t;
  for (const SilencePlan::Part& q : s.plan.parts) if (t >= q.at && t < q.at + q.b - q.a) return q.a + t - q.at;
  return -1;
}
double SilenceWin::songAt() const {
  if (!fPlaying) return fSrc[0].t0;
  const double h = heardAt();
  return h >= 0 ? fSrc[0].t0 + h : fBase + fFrom + now() - fSince;
}

void SilenceWin::lines() {
  const Band b = band(fSrc[0]);
  const double h = heardAt();
  const int x = b.ok && h >= 0 ? (int)std::lround(xAt(fSrc[0], h)) : -100000;
  if (x == fLine) return;
  for (const Source& s : fSrc)
    if (const Band q = band(s); q.ok)
      for (int k : {fLine, x}) if (k > -100000) fArr.timeline()->invalidate(SkRect::MakeXYWH((float)k - 2, q.top - 1, 5, q.h + 2));
  fLine = x;
  if (const Stage::Look k = fStage->look(); k.ok) fStage->invalidate(Stage::pic());
}

// ======================================================================= on the clips

SilenceWin::Band SilenceWin::band(const Source& s) const {
  Band b;
  const song::Song* S = fArr.song();
  int t, i;
  if (!S || s.plan.parts.empty() || !S->findClip(s.plan.parts[0].id, t, i)) return b;
  ArrTimeline* L = fArr.timeline();
  const SkRect r = ArrTimeline::clipBody(L->clipRect(t, i));
  const SilencePlan::Part& last = s.plan.parts.back();
  const double end = mode() == Silence::Close ? s.job.beatsAt(last.at + last.b - last.a) : s.job.len;
  b.x0 = L->xOf(s.job.start);
  b.x1 = L->xOf(s.job.start + end);
  b.top = r.top();
  b.h = r.height();
  b.ok = r.height() > 6;
  return b;
}
double SilenceWin::secondsAt(const Source& s, float x) const {
  const double t = s.job.secAt(fArr.timeline()->beatAt(x) - s.job.start);
  if (t < 0) return -1;
  if (mode() != Silence::Close) return t < s.loud.seconds ? t : -1;
  for (const SilencePlan::Part& q : s.plan.parts) if (t >= q.at && t < q.at + q.b - q.a) return q.a + t - q.at;
  return -1;
}
float SilenceWin::xAt(const Source& s, double sec) const {
  double t = sec;
  if (mode() == Silence::Close) {
    t = 0;
    for (const SilencePlan::Part& q : s.plan.parts) { if (sec < q.a) { t = q.at; break; } t = q.at + std::min(sec, q.b) - q.a; if (sec < q.b) break; }
  }
  return fArr.timeline()->xOf(s.job.start + s.job.beatsAt(t));
}

void SilenceWin::paintPart(SkCanvas* c, const Ctx& x, const std::string& id, const SkRect& body, float x0, float ppb) {
  const auto it = fParts.find(id);
  if (it == fParts.end() || body.height() < 4) return;
  const Source& s = fSrc[(size_t)it->second.first];
  const SilencePlan::Part& p = s.plan.parts[(size_t)it->second.second];
  SkRect see;
  if (!c->getLocalClipBounds(&see) || !see.intersect(body)) return;
  const float a = std::floor(see.left()), b = std::ceil(see.right());
  const double from = s.job.beatsAt(p.at);  // beats of the clip where this part begins
  auto sec = [&](int i) { return p.a + s.job.secAt(from + (a + (float)i - x0) / ppb) - p.at; };
  const bool down = mode() == Silence::Quiet && !s.plan.now.empty();
  size_t k = 0;
  auto quietAt = [&](double t) {  // in a pause that goes down
    while (k + 1 < s.made.size() && t >= s.made[k].b) ++k;
    while (k > 0 && t < s.made[k].a) --k;
    return down && !s.made.empty() && !s.made[k].keep;
  };
  const SkColor ink = mix(x.th.ink, x.th.clipCol(colour(x.th)), x.th.light ? 0.75f : 0.55f);
  const SkColor col[2] = {ink, withAlpha(ink, .45f)};
  const int faint = p.keep ? 0 : 1;
  c->save();
  c->clipRect(body);
  flatShape(c, a, b, body.top(), body.height(),
            [&](int i) { const double t = sec(i), n = sec(i + 1); if (t < p.a - 1e-6 || t >= p.b) return -1000.f; return dbAt(s.loud, t, n) - (quietAt(t) ? (float)optsOf(s).down : 0.f); },
            [&](int i) { return faint | (quietAt(sec(i)) ? 1 : 0); }, col);
  c->restore();
}

void SilenceWin::paintClips(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  SkRect see;
  if (!c->getLocalClipBounds(&see)) return;
  for (size_t n = 0; n < fSrc.size(); ++n) {
    const Source& s = fSrc[n];
    const Band b = band(s);
    if (!b.ok || b.x1 < see.left() || b.x0 > see.right() || b.top > see.bottom() || b.top + b.h < see.top()) continue;
    // what went, as a faint trace where it was: a click brings it back
    if (mode() != Silence::Close && !s.plan.now.empty() && s.plan.now.size() == s.plan.parts.size() && mode() != Silence::Quiet && mode() != Silence::Split) {
      const SkColor col[1] = {withAlpha(th.ink, .16f)};
      for (const Span& q : s.made) {
        if (q.keep) continue;
        const float l = std::max(std::floor(see.left()), std::round(xAt(s, q.a))), r = std::min(std::ceil(see.right()), std::round(xAt(s, q.b)));
        if (r - l < 1) continue;
        ArrTimeline* L = fArr.timeline();
        auto sec = [&](int i) { return s.job.secAt(L->beatAt(l + (float)i) - s.job.start); };
        flatShape(c, l, r, b.top, b.h, [&](int i) { const double t = sec(i); return t < q.a || t >= q.b ? -1000.f : dbAt(s.loud, t, sec(i + 1)); }, [](int) { return 0; }, col);
      }
    }
    const float y = std::round(yOf(optsOf(s).thrDb, b.top, b.h));
    c->drawRect(SkRect::MakeLTRB(b.x0, y, b.x1, y + 1), fillP(hot == Thr ? th.ink : th.accent));
    const std::string tag = dbText(optsOf(s).thrDb);
    const float w = textW(x, tag, 10) + 8, tx = std::clamp(8.f, b.x0, std::max(b.x0, b.x1 - w));
    if (b.h > 26 && b.x1 - b.x0 > w + 8) {
      const float ty = y - 14 < b.top ? y + 1 : y - 14;
      c->drawRRect(cornered(SkRect::MakeXYWH(tx, ty, w, 14), 3), fillP(hot == Thr ? th.ink : th.accent));
      textAt(c, x, tag, tx + 4, ty + 10.5f, 10, inkOn(hot == Thr ? th.ink : th.accent));
    }
    if (n) continue;
    if (const Span* q = pause()) {  // the pause the window's picture shows
      const float l = xAt(s, q->a), r = std::max(l + 3, xAt(s, q->b));
      c->drawRect(SkRect::MakeLTRB(l, b.top + b.h - 2, r, b.top + b.h), fillP(th.ink));
    }
  }
  if (const double h = heardAt(); h >= 0)
    for (const Source& s : fSrc) if (const Band b = band(s); b.ok) c->drawRect(SkRect::MakeXYWH(std::round(xAt(fSrc[0], h)), b.top, 1, b.h), fillP(th.ink));
}

bool SilenceWin::shape(SkPoint p, Cursor& c) const {
  for (const Source& s : fSrc) {
    const Band b = band(s);
    if (!b.ok || p.y() < b.top || p.y() > b.top + b.h || p.x() < b.x0 || p.x() > b.x1) continue;
    if (std::fabs(p.y() - yOf(optsOf(s).thrDb, b.top, b.h)) <= 4) { c = Cursor::SizeV; return true; }
    if (mode() == Silence::Ends || secondsAt(s, p.x()) < 0) return false;
    c = Cursor::Point;
    return true;
  }
  return false;
}

bool SilenceWin::onClips(const PointerEvent& e, SkPoint p) {
  if (fGrab) {
    if (e.kind == PointerEvent::Move && fGrab == 1) {
      if (const Band b = band(fSrc[0]); b.ok) put(Thr, std::clamp(std::round(kLow - (double)((p.y() - b.top) / b.h) * kLow - kLow), -66.0, -6.0));
    }
    if (e.kind == PointerEvent::Up) { fGrab = 0; hold = false; light(Nothing); }
    return true;
  }
  if (e.kind != PointerEvent::Down || e.button != 0) return false;
  for (Source& s : fSrc) {
    const Band b = band(s);
    if (!b.ok || p.y() < b.top || p.y() > b.top + b.h || p.x() < b.x0 || p.x() > b.x1) continue;
    if (std::fabs(p.y() - yOf(optsOf(s).thrDb, b.top, b.h)) <= 4) {
      if (e.clicks >= 2) { put(Thr, lead().found); fGrab = 2; return true; }
      fGrab = 1;
      hold = true;
      light(Thr);
      return true;
    }
    const double t = secondsAt(s, p.x());
    if (mode() == Silence::Ends || t < 0) return false;
    Source& own = tied() ? lead() : s;
    const double at = t + s.t0 - own.t0;
    for (const Span& q : s.raw) {
      if (t < q.a || t >= q.b) continue;
      const double d = s.t0 - own.t0;
      const auto in = std::find_if(own.hand.begin(), own.hand.end(), [&](double h) { return h >= q.a + d && h < q.b + d; });
      if (in != own.hand.end()) own.hand.erase(in); else own.hand.push_back(at);
      break;
    }
    fGrab = 2;
    lay();
    return true;
  }
  return false;
}

// ======================================================================= the picture

Stage::Stage(SilenceWin* w) : fW(w) { width(kW).height(kH); }

Stage::Look Stage::look() const {
  Look k;
  const Source& s = fW->lead();
  const Span* q = fW->pause();
  if (!q) return k;
  k.ok = true;
  k.a = q->a;
  k.b = q->b;
  k.left = q->a > 1e-6;
  k.right = q->b < s.loud.seconds - 1e-6;
  k.e0 = k.left ? std::max(0.0, q->a - s.o.post) : q->a;
  k.s1 = k.right ? std::min(s.loud.seconds, q->b + s.o.pre) : q->b;
  const double gap = std::max(1e-3, k.s1 - k.e0);
  k.fold = gap > 1.3;
  k.scale = pic().width() / 2 / (k.fold ? 1.3 : gap);
  return k;
}
float Stage::Look::x(double s) const {
  const SkRect P = pic();
  const float l = P.left() + P.width() / 4 + (float)((s - e0) * scale), r = P.right() - P.width() / 4 - (float)((s1 - s) * scale);
  if (!fold) return l;
  return s - e0 < s1 - s ? std::min(l, P.centerX() - 6) : std::max(r, P.centerX() + 6);
}
double Stage::Look::at(float px) const {
  const SkRect P = pic();
  if (fold && px > P.centerX()) return s1 - (P.right() - P.width() / 4 - px) / scale;
  return e0 + (px - P.left() - P.width() / 4) / scale;
}

What Stage::zone(SkPoint p, int* side) const {
  if (side) *side = 0;
  const SkRect P = pic();
  if (!P.contains(p.x(), p.y())) return Nothing;
  if (fW->pauses() > 1 && side) {
    if (p.x() < P.left() + 20) { *side = -1; return Nothing; }
    if (p.x() > P.right() - 20) { *side = 1; return Nothing; }
  }
  if (const Look k = look(); k.ok) {
    const float l = k.x(k.a), r = k.x(k.b);
    const bool a = k.left && std::fabs(p.x() - l) <= 5, b = k.right && std::fabs(p.x() - r) <= 5;
    if (a && (!b || p.x() <= (l + r) / 2)) return Post;
    if (b) return Pre;
  }
  return std::fabs(p.y() - yOf(fW->lead().o.thrDb, P.top(), P.height())) <= 5 ? Thr : Nothing;
}
Cursor Stage::cursorAt(SkPoint p, uint32_t) const {
  int side;
  const What w = fDrag != Nothing ? fDrag : zone(p, &side);
  if (w == Nothing) return fDrag == Nothing && side ? Cursor::Point : Cursor::None;
  return w == Thr ? Cursor::SizeV : Cursor::SizeH;
}
void Stage::hoverChanged() {
  if (!hovered() && fDrag == Nothing) fW->light(Nothing);
  invalidate();
}

bool Stage::pointer(const PointerEvent& e, SkPoint p) {
  int side = 0;
  if (e.kind == PointerEvent::Down && e.button == 0) {
    const What w = zone(p, &side);
    if (side) { fW->step(side); return true; }
    if (w == Nothing) return false;
    if (e.clicks >= 2) {
      SilenceOpts usual = silenceFor(fW->lead().kind);
      usual.thrDb = fW->lead().found;
      fW->put(w, field(usual, w));
      return true;
    }
    fDrag = w;
    fW->hold = true;
    fW->light(w);
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag == Nothing) {
    if (hovered()) fW->light(zone(p, &side));  // not while it is on a control in here: that one lights its own
    return false;
  }
  if (e.kind == PointerEvent::Move) {
    const SkRect P = pic();
    const Look k = look();
    auto to = [&](What w, double v, double most) { const Range& r = rangeOf(w); fW->put(w, std::clamp(std::round(v / r.step) * r.step, r.lo, std::clamp(most, r.lo, r.hi))); };
    if (fDrag == Thr) to(Thr, kLow - (double)((p.y() - P.top()) / P.height()) * kLow - kLow, -6);
    else if (k.ok && fDrag == Post && k.left) to(Post, k.at(std::min(p.x(), k.fold ? P.centerX() - 6 : P.right())) - k.e0, k.b - k.e0 - .02);  // never over the other cut
    else if (k.ok && fDrag == Pre && k.right) to(Pre, k.s1 - k.at(std::max(p.x(), k.fold ? P.centerX() + 6 : P.left())), k.s1 - k.a - .02);
    return true;
  }
  if (e.kind == PointerEvent::Up && fDrag != Nothing) {
    fDrag = Nothing;
    fW->hold = false;
    fW->light(zone(p, &side));
    return true;
  }
  return false;
}

void Stage::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const SkRect P = pic();
  const Source& s = fW->lead();
  const SilenceOpts& o = s.o;
  const Look k = look();
  const What hot = fW->hot;
  const Silence mode = fW->mode();
  const SkColor ground = wellGround(th.well), own = fW->colour(th);
  const SkColor col[4] = {own, mix(own, ground, .5f), mix(own, ground, .2f), 0};  // stays, extra or quieter, goes, no sound there
  auto lineCol = [&](What w) { return hot == w ? th.ink : mix(th.mut, ground, .8f); };
  c->drawRRect(cornered(P, 3), fillP(ground));
  c->save();
  c->clipRRect(cornered(P, 3), true);

  if (!k.ok) {  // no pause: the whole clip, so that the threshold can be put where it should be
    const double per = s.loud.seconds / P.width();
    flatShape(c, P.left(), P.right(), P.top(), P.height(), [&](int i) { return dbAt(s.loud, i * per, (i + 1) * per); }, [&](int) { return s.plan.now.empty() ? 2 : 1; }, col);
    bool sound = false;
    for (const Span& q : s.raw) sound = sound || q.keep;
    const std::string t = sound ? "No pause at this threshold" : "Nothing is louder than the threshold";
    textAt(c, x, t, std::round(P.centerX() - textW(x, t, 12) / 2), P.top() + 20, 12, th.ink);
  } else {
    bool keeps = false;  // what happens to this pause
    for (const Span& q : s.made) if ((k.a + k.b) / 2 >= q.a && (k.a + k.b) / 2 < q.b) keeps = q.keep;
    const bool swap = mode == Silence::Swap, soft = mode == Silence::Quiet || mode == Silence::Split;
    auto shape = [&](float l, float r) {
      const double per = 1 / k.scale;
      flatShape(c, l, r, P.top(), P.height(),
                [&](int i) { const double t = k.at(l + (float)i + .5f) - per / 2; return dbAt(s.loud, t, t + per) - (mode == Silence::Quiet && !keeps && t >= k.a && t < k.b ? (float)o.down : 0.f); },
                [&](int i) {
                  const double t = k.at(l + (float)i + .5f);
                  const bool in = t >= k.a && t < k.b;
                  if ((!k.left && t < k.a) || (!k.right && t >= k.b)) return 3;
                  if (in) return keeps ? 0 : soft ? 1 : 2;
                  if (swap) return 2;
                  return !keeps && (t > k.e0 && t < k.s1) ? 1 : 0;
                }, col);
    };
    if (k.fold) {
      shape(P.left(), std::floor(P.centerX()) - 5);
      shape(std::floor(P.centerX()) + 5, P.right());
      SkPaint l = lineP(th.mut, 1);
      l.setAntiAlias(true);
      for (float q : {-2.5f, 2.5f}) c->drawLine(P.centerX() + q - 2.5f, P.centerY() + 7, P.centerX() + q + 2.5f, P.centerY() - 7, l);
    } else {
      shape(P.left(), P.right());
    }
    if (hot == Gap) {  // how long a pause has to be
      const float l = k.x(k.e0), r = std::min(k.x(k.e0 + o.gap), P.right());
      c->drawRect(SkRect::MakeLTRB(l, P.bottom() - 24, std::max(l + 1, r), P.bottom()), fillP(withAlpha(th.accent, .4f)));
    }
    if ((hot == Fade || hot == Down) && !keeps && mode != Silence::Split) {  // the volume over the cut
      const float hi = P.top() + 8, lo = mode == Silence::Quiet ? hi + (float)(o.down / -kLow) * P.height() : P.bottom() - 3;
      const double in = mode == Silence::Quiet ? o.fade : 0, out = o.fade - in;
      const float A = swap ? lo : hi, B = swap ? hi : lo;
      SkPathBuilder p;
      p.moveTo(P.left(), k.left ? A : B);
      if (k.left) { p.lineTo(k.x(k.a - (swap ? 0 : out)), A); p.lineTo(k.x(k.a + (swap ? o.fade : in)), B); }
      if (k.right) { p.lineTo(k.x(k.b - (swap ? o.fade : in)), B); p.lineTo(k.x(k.b + (swap ? 0 : out)), A); }
      p.lineTo(P.right(), k.right ? A : B);
      SkPaint l = lineP(th.ink, 1.5f);
      l.setAntiAlias(true);
      c->drawPath(p.detach(), l);
    }
    if (k.left) c->drawRect(SkRect::MakeXYWH(std::round(k.x(k.a)), P.top(), 1, P.height()), fillP(hot == Post ? th.ink : th.lab));
    if (k.right) c->drawRect(SkRect::MakeXYWH(std::round(k.x(k.b)), P.top(), 1, P.height()), fillP(hot == Pre ? th.ink : th.lab));
    if (const double h = fW->heardAt(); h >= k.at(P.left()) && h < k.at(P.right())) c->drawRect(SkRect::MakeXYWH(std::round(k.x(h)), P.top(), 1, P.height()), fillP(th.ink));
  }
  const float y = std::round(yOf(o.thrDb, P.top(), P.height()));
  const SkColor tc = hot == Thr ? th.ink : th.accent;
  c->drawRect(SkRect::MakeLTRB(P.left(), y, P.right(), y + 1), fillP(tc));
  if (hovered() && fW->pauses() > 1 && fDrag == Nothing) {
    SkPaint l = lineP(th.ink, 1.5f);
    l.setAntiAlias(true);
    for (float d : {-1.f, 1.f}) {
      const float q = d < 0 ? P.left() + 10 : P.right() - 10;
      c->drawRRect(cornered(SkRect::MakeXYWH(q - 8, P.centerY() - 14, 16, 28), 3), fillP(withAlpha(ground, .8f)));
      c->drawLine(q - d * 2, P.centerY() - 5, q + d * 3, P.centerY(), l);
      c->drawLine(q + d * 3, P.centerY(), q - d * 2, P.centerY() + 5, l);
    }
  }
  c->restore();

  // ---- the lines from the controls to their parts
  auto H = [&](float a, float b, float q, SkColor f) { c->drawRect(SkRect::MakeLTRB(std::min(a, b), q, std::max(a, b) + 1, q + 1), fillP(f)); };
  auto V = [&](float q, float a, float b, SkColor f) { c->drawRect(SkRect::MakeLTRB(q, std::min(a, b), q + 1, std::max(a, b) + 1), fillP(f)); };
  H(64, 79, 38, tc);
  V(79, 38, y, tc);
  H(79, P.left() - 1, y, tc);
  if (!k.ok) return;
  const float A = std::round(k.x(k.a)), B = std::round(k.x(k.b)), dl = std::round(P.left() + P.width() * .19f), dr = std::round(P.left() + P.width() * .81f), foot = P.bottom();
  auto elbow = [&](float cut, float dial, What w) { const SkColor f = lineCol(w); V(cut, foot, 158, f); H(cut, dial, 158, f); V(dial, 158, 165, f); };
  if (k.left) elbow(A, dl, Post);
  if (k.right) elbow(B, dr, Pre);
  if (B - A > 8) {  // the pause itself, measured from cut to cut
    const SkColor f = lineCol(Gap);
    const float m = std::round((A + B) / 2), mid = std::round(P.centerX());
    H(A + 3, B - 3, 149, f);
    V(A + 3, 146, 152, f);
    V(B - 3, 146, 152, f);
    V(m, 149, 162, f);
    if (m != mid) H(m, mid, 162, f);
    V(mid, 162, 169, f);
  }
}

}  // namespace

View* openSilence(ClipFx& fx, ArrangeScreen& arr, const std::vector<std::string>& asked) {
  song::Song* S = arr.song();
  ClipModel& M = fx.model();
  if (!S) return nullptr;
  if (fx.silence) fx.silence->songEnds();
  std::vector<std::string> ids;
  for (const std::string& id : asked) {
    const Value c = M.clip(id);
    if (!c.isObj() || c.get("notes").isArr()) continue;
    for (const std::string& q : S->chainOf(id)) if (std::find(ids.begin(), ids.end(), q) == ids.end()) ids.push_back(q);
  }
  if (ids.empty()) { M.notify("Select an audio clip first", 1); return nullptr; }
  ids = S->freeOf(ids);
  std::vector<Source> src;
  std::map<std::string, Kind> kinds;  // by track: heard once
  int turned = 0, away = 0;
  for (const std::string& id : ids) {
    int t, i;
    if (!S->findClip(id, t, i)) continue;
    Source s;
    s.id = id;
    s.track = S->tracks[(size_t)t].id;
    s.was = M.clip(id);
    s.job = M.job(s.was);
    if (s.job.rev || s.job.sl.on) { ++turned; continue; }
    Buf a;
    if (!usedPart(M, s.was, a) || !a.frames()) { ++away; continue; }
    s.loud = loudOf(a);
    s.t0 = s.job.tempo.on() ? s.job.tempo.secOf(s.job.start) : s.job.start * s.job.spb();
    auto k = kinds.find(s.track);
    if (k == kinds.end()) k = kinds.emplace(s.track, kindOf(a, s.job.name + " " + S->tracks[(size_t)t].name).kind).first;
    s.kind = k->second;
    s.o = silenceFor(s.kind);
    src.push_back(std::move(s));
  }
  if (turned) M.notify(turned == 1 && src.empty() ? "This clip plays reversed or in slices. Bounce it in place first, then remove its silence." : "Clips that play reversed or in slices are left out. Bounce them in place first.", 1);
  else if (away) M.notify("This clip's audio is not ready yet", 2);
  if (src.empty()) return nullptr;
  // under the clips, or above them: not over what it changes
  SkPoint at{140, 140};
  SkRect r = SkRect::MakeEmpty();
  for (const Source& s : src) if (int t, i; S->findClip(s.id, t, i)) { const SkRect q = arr.timeline()->clipWinRect(t, i); if (r.isEmpty()) r = q; else r.join(q); }
  if (!r.isEmpty()) {
    const float H = fx.window().size().height(), W = fx.window().size().width();
    at = {std::clamp(r.left(), 8.f, std::max(8.f, W - 670)), r.bottom() + 12};
    if (at.y() + 330 > H && r.top() - 342 > 40) at.fY = r.top() - 342;
  }
  View* v = fx.window().openLayer(std::make_unique<SilenceWin>(fx, arr, std::move(src)), at, false, false);
  v->animate();
  return v;
}

}  // namespace fn::clipfx
