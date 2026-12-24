// Fortuan Native: Ballistic's two windows for casts (devices/cast.h). Edit cast: a recorded sound's cycles at their places, its
// pitch and level curve, its waves in 3D, the cycle tools, and how it was listened to. Blend: two casts become a third, part by
// part. Both stay on their track and oscillator, follow undo, and draw only when something changed.
// docs/native-ui/devices.md, "Casts".
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "arrange/arrange.h"
#include "devices/cast.h"
#include "devices/choice_strip.h"
#include "devices/dock.h"
#include "devices/wave_stack.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "pianoroll/note_ops.h"
#include "rest/casts.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "rest/track_sheet.h"

namespace fn::rest {
namespace cast = dev::cast;
namespace wave = dev::wave;
using cast::Cast;
using cast::Curve;
using fm::Value;

namespace {
constexpr SkColor kColA = 0xffffb648, kColB = 0xff6fc3ff;  // as the panel's oscillators
constexpr const char* kEdit = "cast-edit";
constexpr const char* kBlend = "cast-blend";
constexpr double kDeepest = 60;  // decibels: the foot of a level curve

SkPaint fillOf(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint lineOf(SkColor c, float w) { SkPaint p = fillOf(c); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(w); return p; }
void well(SkCanvas* c, const Ctx& x, const SkRect& r) {
  c->drawRRect(SkRRect::MakeRectXY(r, ui::ctlCorner(4), ui::ctlCorner(4)), fillOf(x.th.light ? ui::shade(x.th.line, -.06f) : x.th.display));
}
std::string word() {  // the shown name inside a sentence
  std::string s = cast::kShownName;
  if (!s.empty()) s[0] = (char)std::tolower((unsigned char)s[0]);
  return s;
}
std::string say(const char* form, double v) { char b[64]; std::snprintf(b, sizeof b, form, v); return b; }
std::string info(const Cast& c) {
  std::string s = std::to_string(c.cycles.size()) + (c.cycles.size() == 1 ? " cycle" : " cycles") + " \xC2\xB7 " + say("%.2f s", c.len);
  s += c.attack.empty() ? " \xC2\xB7 no attack" : " \xC2\xB7 attack " + say("%.0f ms", c.attackEnd * 1000);
  return s + " \xC2\xB7 root " + pr::noteName(c.root);
}
double attackShare(const Cast& c) { return c.attack.empty() ? 0 : std::clamp(c.attackEnd / c.len, 0., 1.); }

// ================================================================================================= the pictures
// a cast's waves in 3D, turned by hand, with its two curves under them
class CastPicture : public View {
 public:
  CastPicture(float h, dev::StackView* view, std::string name, bool curves) : fView(view), fName(std::move(name)), fCurves(curves) {
    height(h);
    cursor = Cursor::Point;
    tip = "Drag to turn it, double-click to turn it back";
  }
  std::string describe() const override { return fName; }
  bool dragsLayer(SkPoint) const override { return false; }
  std::string empty = "Choose a sound";
  void set(const Cast* c, SkColor colour, const std::vector<int>& lit = {}) {
    fColour = colour;
    fLit = lit;
    fWaves.clear();
    fS = {};
    fPitch.clear();
    fLevel.clear();
    if (c && !c->cycles.empty()) {
      for (const wave::Frame& f : c->cycles) {
        wave::Frame q = f;  // 128 points show no more than this, and it is redrawn while Mix is dragged
        for (size_t h = 49; h < q.a.size(); ++h) q.a[h] = q.b[h] = 0;
        fWaves.push_back(wave::synth(q, 128));
      }
      fS.pos.assign(c->pos.begin(), c->pos.end());
      for (double u : c->pos) fS.height.push_back(std::max(.04f, (float)std::pow(10., cast::at(c->level, u) / 20)));
      fAttack = (float)attackShare(*c);
      fPitch = c->pitch;
      fLevel = c->level;
    }
    fS.w = &fWaves;
    invalidate();
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down && e.button == 0) {
      if (e.clicks >= 2) { fView->back(); invalidate(); return true; }
      fDown = true;
      fAt = p;
      fFrom = *fView;
      return true;
    }
    if (!fDown) return false;
    if (e.kind == PointerEvent::Move) {
      *fView = dev::StackView::turned(fFrom, p - fAt);
      invalidate();
    } else if (e.kind == PointerEvent::Up) fDown = false;
    return true;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds();
    well(c, x, b);
    if (!fS.size()) {
      drawText(c, x, empty, 12, b.centerY() + 4, 12, x.th.mut);
      return;
    }
    SkRect box = b.makeInset(8, 8);
    if (fCurves) box.fBottom -= 2 * kStrip;
    const dev::StackRoom room(box, *fView);
    dev::StackLook k;
    k.colour = fColour;
    k.attack = fAttack;
    dev::drawStack(c, room, fS, k);
    for (int i : fLit) if (i >= 0 && i < (int)fS.size()) dev::drawStackLine(c, room, fS, fS.pos[(size_t)i], 0, SK_ColorWHITE, 1.4f);
    if (!fCurves) return;
    strip(c, x, SkRect::MakeXYWH(8, b.bottom() - 2 * kStrip - 4, b.width() - 16, kStrip - 4), fPitch, true);
    strip(c, x, SkRect::MakeXYWH(8, b.bottom() - kStrip - 4, b.width() - 16, kStrip - 4), fLevel, false);
  }

 private:
  static constexpr float kStrip = 26, kName = 32;
  void strip(SkCanvas* c, const Ctx& x, SkRect r, const Curve& v, bool pitch) const {
    drawText(c, x, pitch ? "Pitch" : "Level", r.left(), r.centerY() + 3.5f, 10, x.th.mut);
    r.fLeft += kName;
    double top = .25;
    for (const cast::Point& p : v) top = std::max(top, std::fabs(p.v));
    auto y = [&](double q) { return pitch ? r.centerY() - (float)(q / top) * (r.height() / 2 - 1) : r.top() + 1 + (float)std::clamp(-q / kDeepest, 0., 1.) * (r.height() - 2); };
    c->drawLine(r.left(), y(0), r.right(), y(0), lineOf(ui::withAlpha(x.th.ink, .12f), 1));
    SkPathBuilder p;
    p.moveTo(r.left(), y(cast::at(v, 0)));
    for (const cast::Point& q : v) p.lineTo(r.left() + (float)q.at * r.width(), y(q.v));
    p.lineTo(r.right(), y(cast::at(v, 1)));
    c->drawPath(p.detach(), lineOf(fColour, 1.3f));
  }
  dev::StackView* fView;  // kept by the window: this view is made anew after every change
  std::string fName;
  bool fCurves;
  std::vector<dev::CycleWave> fWaves;
  dev::StackCycles fS;
  Curve fPitch, fLevel;
  std::vector<int> fLit;
  SkColor fColour = kColA;
  float fAttack = 0;
  bool fDown = false;
  SkPoint fAt{};
  dev::StackView fFrom;
};

// a curve over the sound's length with its points: drag one, double-click adds one or takes it away
class CurveEdit : public View {
 public:
  enum Kind { Pitch, Level, Share };
  CurveEdit(Kind kind, float h, Curve v, double attack, SkColor colour) : value(std::move(v)), fKind(kind), fAttack(attack), fColour(colour) {
    height(h);
    cursor = Cursor::Point;
    tip = "Drag a point to move it, double-click to add one or take one away";
    range();
  }
  std::string describe() const override { return fKind == Pitch ? "pitch curve" : fKind == Level ? "level curve" : "mix over time"; }
  bool dragsLayer(SkPoint) const override { return false; }
  Curve value;
  std::function<void(bool done)> onChange;  // done: the hand let go
  std::function<void()> onFull;
  double seconds = 1;
  SkPoint where(const cast::Point& p) const { return {kIn + (float)p.at * (bounds().width() - 2 * kIn), kIn + (float)((fTop - p.v) / (fTop - fFoot)) * (bounds().height() - 2 * kIn)}; }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down && e.button == 0) {
      fMoved = false;
      fHeld = pointAt(p);
      if (e.clicks < 2) { invalidate(); return true; }
      if (fHeld >= 0) {
        if (value.size() > 1) value.erase(value.begin() + fHeld);
        else { fHeld = -1; return true; }
      } else {
        if (value.size() >= (size_t)cast::kMostPoints) { if (onFull) onFull(); return true; }
        const cast::Point q = under(p);
        value.insert(std::upper_bound(value.begin(), value.end(), q.at, [](double a, const cast::Point& b) { return a < b.at; }), q);
      }
      fHeld = -1;
      range();
      invalidate();
      if (onChange) onChange(true);
      return true;
    }
    if (fHeld < 0 || fHeld >= (int)value.size()) return e.kind != PointerEvent::Leave;
    if (e.kind == PointerEvent::Move) {
      cast::Point q = under(p);
      q.at = std::clamp(q.at, fHeld ? value[(size_t)fHeld - 1].at + 1e-4 : 0., fHeld + 1 < (int)value.size() ? value[(size_t)fHeld + 1].at - 1e-4 : 1.);
      if (q.at == value[(size_t)fHeld].at && q.v == value[(size_t)fHeld].v) return true;
      value[(size_t)fHeld] = q;
      fMoved = true;
      invalidate();
      if (onChange) onChange(false);
    } else if (e.kind == PointerEvent::Up) {
      fHeld = -1;
      range();
      invalidate();
      if (fMoved && onChange) onChange(true);
    }
    return true;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds();
    well(c, x, b);
    c->save();
    c->clipRect(b);
    if (fAttack > 0) c->drawRect(SkRect::MakeLTRB(kIn, 0, where({fAttack, 0}).x(), b.bottom()), fillOf(ui::withAlpha(x.th.ink, .1f)));
    const float y0 = where({0, fKind == Share ? .5 : 0}).y();
    c->drawLine(kIn, y0, b.right() - kIn, y0, lineOf(ui::withAlpha(x.th.ink, .14f), 1));
    SkPathBuilder p;
    p.moveTo(where({0, cast::at(value, 0)}));
    for (const cast::Point& q : value) p.lineTo(where(q));
    p.lineTo(where({1, cast::at(value, 1)}));
    c->drawPath(p.detach(), lineOf(fColour, 1.6f));
    for (size_t i = 0; i < value.size(); ++i) c->drawCircle(where(value[i]), (int)i == fHeld ? 4.5f : 3, fillOf((int)i == fHeld ? SK_ColorWHITE : fColour));
    c->restore();
    if (fKind == Share) {
      drawText(c, x, "B", 3, 12, 10, kColB);
      drawText(c, x, "A", 3, b.bottom() - 5, 10, kColA);
    }
    const std::string s = fHeld >= 0 && fHeld < (int)value.size() ? say("%.2f s", value[(size_t)fHeld].at * seconds) + "  " + read(value[(size_t)fHeld].v)
                        : fKind == Pitch ? "\xC2\xB1" + say("%.2g st", fTop) : fKind == Level ? say("%.0f dB", fFoot) : std::string();
    drawText(c, x, s, b.right() - 6, fKind == Level ? b.bottom() - 5 : 12, 10, x.th.mut, true);
  }

 private:
  static constexpr float kIn = 14;
  std::string read(double v) const { return fKind == Pitch ? say("%+.2f st", v) : fKind == Level ? say("%.1f dB", v) : say("%.0f %% B", v * 100); }
  void range() {
    fTop = fKind == Level ? 0 : 1;
    fFoot = fKind == Level ? -kDeepest : 0;
    if (fKind != Pitch) return;
    double most = 0;
    for (const cast::Point& p : value) most = std::max(most, std::fabs(p.v));
    for (double r : {.5, 1., 2., 6., 12., 24., 48.}) { fTop = r; if (most <= r * .9) break; }
    fFoot = -fTop;
  }
  cast::Point under(SkPoint p) const {
    const double u = (p.x() - kIn) / std::max(1.f, bounds().width() - 2 * kIn), v = (p.y() - kIn) / std::max(1.f, bounds().height() - 2 * kIn);
    return {std::clamp(u, 0., 1.), fTop + (fFoot - fTop) * std::clamp(v, 0., 1.)};
  }
  int pointAt(SkPoint p) const {
    int best = -1;
    float d = 8;
    for (size_t i = 0; i < value.size(); ++i) if (const float q = SkPoint::Distance(p, where(value[i])); q < d) { d = q; best = (int)i; }
    return best;
  }
  Kind fKind;
  double fAttack, fTop = 1, fFoot = 0;
  SkColor fColour;
  int fHeld = -1;
  bool fMoved = false;
};

// ================================================================================================= what both windows do
class CastSheet : public TrackSheet {
 public:
  CastSheet(AppCore& app, const std::string& title, float w, std::string track, int osc) : TrackSheet(app, title, w, std::move(track)), fOsc(osc) {}
  int osc() const { return fOsc; }
  const std::string& trackId() const { return fTrack; }

 protected:
  SkColor own() const { return fOsc ? kColB : kColA; }
  bool ours() const { return inst().get("preset").str() == "venom"; }
  Value all() const { song::Song* S = songOf(fApp); return S ? S->value().get("casts") : Value(); }
  Value record(long long n) const {
    return cast::find(all(), n);
  }
  long long plays() const { return cast::playing(inst(), fOsc); }
  using Inst = std::function<Value(const Value& inst)>;  // an instrument after the change; null: it stays
  // the list with cast `was` changed to v (v null: without it; none with that number: added). A blend made from it goes on
  // being made from it under its new number
  Value listWith(long long was, const Value& v) const {
    std::vector<Value> o;
    const Value C = all();
    const long long now = v.isObj() ? (long long)v.get("k").num() : 0;
    bool in = false;
    for (size_t i = 0; i < C.size(); ++i) {
      Value r = C.at(i);
      if (was && (long long)r.get("k").num() == was) { in = true; if (v.isObj()) o.push_back(v); continue; }
      Value m = r.get("mix");
      if (was && now && m.isObj()) {
        bool any = false;
        for (const char* side : {"a", "b"}) if ((long long)m.get(side).num() == was) { m = fm::objWith(m, fm::key(side), Value::num((double)now)); any = true; }
        if (any) r = fm::objWith(r, fm::key("mix"), m);
      }
      o.push_back(r);
    }
    if (!in && v.isObj()) o.push_back(v);
    return fm::makeArr(std::move(o));
  }
  // one undo step: the song's list, every instrument (everyone), then this window's (mine)
  void put(Value list, const std::string& label, const Inst& everyone = {}, const Inst& mine = {}) {
    song::Song* S = ready();
    const int at = track();
    if (!S || at < 0) return;
    int nth = 0;  // setCasts asks for every track that has an instrument, in their order
    for (int i = 0; i < at; ++i) nth += S->trackValue(i).get("inst").isObj();
    S->setCasts(std::move(list), label.c_str(), [&, k = 0](const Value& I) mutable {
      Value v = everyone ? everyone(I) : Value();
      if (k++ == nth && mine) v = mine(v.isObj() ? v : I);
      return v;
    });
    note_();
    fApp.arrangement()->edited(true);
    fApp.devicesDock()->tablesChanged();
  }
  void note_() { fSeen = all(); fSeenInst = inst(); }  // what the window knows of the song
  bool same() const { return all().sameNode(fSeen) && inst().sameNode(fSeenInst); }
  View* line(View* in, float gap = 6) {
    View* row = in->add<View>();
    row->row().wrap().alignItems(1).gap(gap);
    return row;
  }
  ui::Button* button(View* row, const std::string& t, const std::string& tip, std::function<void()> f, bool on = true) {
    auto* b = row->add<ui::Button>(t, std::move(f));
    b->tip = tip;
    b->shrink(0);
    b->setEnabled(on);
    return b;
  }
  Value fSeen, fSeenInst;
  int fOsc;
};

// ================================================================================================= Edit cast
class EditSheet : public CastSheet {
 public:
  EditSheet(AppCore& app, std::string track, int osc) : CastSheet(app, std::string("Edit ") + word() + " \xC2\xB7 " + (osc ? "B" : "A"), 880, std::move(track), osc) {}
  void songChanged() override {
    if (!ours()) { quiet(); close(); return; }
    if (same()) return;
    load();
    later();
  }
  void start() { load(); fill(); }

 private:
  // the sound from its start to its end: a mark for each cycle, the attack shaded
  class Marks : public View {
   public:
    explicit Marks(EditSheet* s) : fS(s) {
      height(kTop + 58);
      cursor = Cursor::Point;
      tip = "Drag a mark to move its cycle. Drag above the marks to choose cycles for the tools";
    }
    std::string describe() const override { return "cycles"; }
    bool dragsLayer(SkPoint) const override { return false; }
    float x(double u) const { return kIn + (float)u * (bounds().width() - 2 * kIn); }
    bool pointer(const PointerEvent& e, SkPoint p) override {
      Cast& c = fS->fCast;
      if (e.kind == PointerEvent::Down && e.button == 0) {
        fMoved = false;
        fMode = 0;
        if (c.cycles.empty()) return true;
        if (p.y() < kTop) {
          fMode = 2;
          fFrom = fTo = p.x();
          fKeep = e.mods & kShift ? fS->fSel : std::vector<int>();
          choose();
          return true;
        }
        fHeld = 0;
        for (size_t i = 0; i < c.pos.size(); ++i) if (std::fabs(x(c.pos[i]) - p.x()) < std::fabs(x(c.pos[(size_t)fHeld]) - p.x())) fHeld = (int)i;
        if (std::fabs(x(c.pos[(size_t)fHeld]) - p.x()) < 6) { fMode = 1; fOff = x(c.pos[(size_t)fHeld]) - p.x(); }
        return true;
      }
      if (!fMode) return e.kind != PointerEvent::Leave;
      if (e.kind == PointerEvent::Move && fMode == 2) { fTo = p.x(); choose(); }
      else if (e.kind == PointerEvent::Move) {
        const size_t i = (size_t)fHeld;
        const double lo = i ? c.pos[i - 1] + 1e-4 : 0, hi = i + 1 < c.pos.size() ? c.pos[i + 1] - 1e-4 : 1;
        const double u = std::clamp((double)(p.x() + fOff - kIn) / std::max(1.f, bounds().width() - 2 * kIn), std::min(lo, hi), hi);
        if (u != c.pos[i]) { c.pos[i] = u; fMoved = true; invalidate(); fS->look(); }
      } else if (e.kind == PointerEvent::Up) {
        const int mode = fMode;
        fMode = 0;
        invalidate();
        if (mode == 1 && fMoved) fS->commit("Move a cycle");
        else if (mode == 1) {  // a click chooses that one; with Shift it joins or leaves the others
          std::vector<int>& s = fS->fSel;
          auto it = std::find(s.begin(), s.end(), fHeld);
          if (!(e.mods & kShift)) s = {fHeld};
          else if (it != s.end()) s.erase(it);
          else s.push_back(fHeld);
          fS->chosen();
        }
      }
      return true;
    }
    void paint(SkCanvas* c, const Ctx& q) override {
      const SkRect b = bounds();
      const Cast& k = fS->fCast;
      well(c, q, b);
      const float foot = b.bottom() - 6;
      c->drawRect(SkRect::MakeLTRB(kIn, kTop, x(attackShare(k)), foot), fillOf(ui::withAlpha(q.th.ink, .14f)));
      // how loud the sound is all along, behind the marks
      SkPathBuilder p;
      p.moveTo(x(0), foot);
      for (int i = 0; i <= 120; ++i) p.lineTo(x(i / 120.), foot - (float)std::pow(10., cast::at(k.level, i / 120.) / 20) * (foot - kTop));
      p.lineTo(x(1), foot);
      p.close();
      c->drawPath(p.detach(), fillOf(ui::withAlpha(fS->own(), .13f)));
      if (fMode == 2) c->drawRect(SkRect::MakeLTRB(std::min(fFrom, fTo), 2, std::max(fFrom, fTo), foot), fillOf(ui::withAlpha(q.th.ink, .12f)));
      const bool some = !fS->fSel.empty();
      for (size_t i = 0; i < k.pos.size(); ++i) {
        const bool on = std::find(fS->fSel.begin(), fS->fSel.end(), (int)i) != fS->fSel.end(), held = fMode == 1 && fHeld == (int)i;
        const float X = x(k.pos[i]);
        c->drawLine(X, on || held ? 4 : kTop, X, foot, lineOf(on || held ? SK_ColorWHITE : ui::withAlpha(fS->own(), some ? .5f : .95f), held ? 2 : 1.3f));
      }
    }

   private:
    static constexpr float kTop = 16, kIn = 14;
    void choose() {
      const float a = std::min(fFrom, fTo), z = std::max(fFrom, fTo);
      std::vector<int> s = fKeep;
      for (size_t i = 0; i < fS->fCast.pos.size(); ++i)
        if (const float X = x(fS->fCast.pos[i]); X >= a && X <= z && std::find(s.begin(), s.end(), (int)i) == s.end()) s.push_back((int)i);
      fS->fSel = std::move(s);
      fS->chosen();
    }
    EditSheet* fS;
    int fMode = 0, fHeld = 0;  // 1: a mark moves, 2: a stretch is chosen
    float fFrom = 0, fTo = 0, fOff = 0;
    bool fMoved = false;
    std::vector<int> fKeep;
  };

  void load() {
    note_();
    const long long n = record(plays()).isObj() ? plays() : fCast.number;  // a table played now: the cast stays in the window
    const Value r = record(n);
    if (r.sameNode(fRecord)) return;
    fRecord = r;
    fCast = r.isObj() ? cast::read(r) : Cast();
    fHow = cast::Settings::read(fCast.set);
    fSel.erase(std::remove_if(fSel.begin(), fSel.end(), [&](int i) { return i >= (int)fCast.cycles.size(); }), fSel.end());
  }
  std::vector<int> which() const {  // none chosen: all of them
    if (!fSel.empty()) return fSel;
    std::vector<int> o;
    for (int i = 0; i < (int)fCast.cycles.size(); ++i) o.push_back(i);
    return o;
  }
  void look() { if (fPicture) fPicture->set(&fCast, own(), fSel); }
  std::string count() const { return fSel.empty() ? "All " + std::to_string(fCast.cycles.size()) + " cycles" : std::to_string(fSel.size()) + " of " + std::to_string(fCast.cycles.size()) + " cycles"; }
  void chosen() {
    if (fMarks) fMarks->invalidate();
    if (fCount) fCount->setText(count());
    look();
  }
  // the working copy goes into the song under a new number, and whoever played it plays it on. One of the app's own stays as
  // it is: the song gets a copy, and this oscillator alone plays that
  void commit(const std::string& label) {
    const long long was = fCast.number;
    fCast.number = cast::newNumber(all());
    fCast.mix = Value();  // edited by hand it is a sound of its own, no longer the blend of two
    if (was < 0) put(listWith(0, cast::write(fCast)), label, {}, [this](const Value& I) { return cast::play(I, fCast.number, fOsc); });
    else put(listWith(was, cast::write(fCast)), label, [was, now = fCast.number](const Value& I) { return cast::repoint(I, was, now); });
    fRecord = record(fCast.number);
    later();
    hear(fCast.root, .8, .25);
  }
  void tool(const char* label, const std::function<void(Cast&, const std::vector<int>&)>& f) {
    const size_t n = fCast.cycles.size();
    f(fCast, which());
    if (fCast.cycles.size() != n) fSel.clear();
    commit(label);
  }
  void smooth(Curve& c) {
    Curve o = c;
    for (cast::Point& p : o) {
      double s = 0;
      for (int k = -4; k <= 4; ++k) s += cast::at(c, std::clamp(p.at + k * .01, 0., 1.));
      p.v = s / 9;
    }
    c = std::move(o);
  }
  void again() {
    CastSource s;
    s.audio = fCast.audio;
    s.name = fCast.name;
    fListening = true;
    later();
    AppCore* ap = &fApp;
    auto still = [id = fTrack, osc = fOsc]() -> EditSheet* {  // the window can be closed or gone to another sound meanwhile
      auto* w = static_cast<EditSheet*>(findSheet(kEdit));
      return w && w->fTrack == id && w->fOsc == osc ? w : nullptr;
    };
    listenToSound(*ap, std::move(s), fHow, [still, n = fCast.number](CastMade m) {
      EditSheet* w = still();
      if (!w) return;
      w->fListening = false;
      w->later();
      if (w->fCast.number != n) return;
      m.cast.number = n;
      w->fCast = std::move(m.cast);
      w->fSel.clear();
      w->commit("Listen again");
    }, [still] { if (EditSheet* w = still()) { w->fListening = false; w->later(); } });
  }

  void curveRow(View* col, bool pitch) {
    View* row = line(col);
    row->add<ui::Label>(pitch ? "Pitch curve" : "Level curve", 1, ui::Label::Lab)->width(76);
    Curve& c = pitch ? fCast.pitch : fCast.level;
    button(row, "Smooth", pitch ? "Even out the pitch curve" : "Even out the level curve", [this, pitch, &c] { smooth(c); commit(pitch ? "Smooth a pitch curve" : "Smooth a level curve"); }, c.size() > 2);
    button(row, pitch ? "Flat" : "Full level", pitch ? "Stay on the key's pitch all along" : "As loud all along as the loudest cycle", [this, pitch, &c] {
      c = {{0, 0}, {1, 0}};
      commit(pitch ? "Flat pitch curve" : "Full level");
    });
    auto* e = col->add<CurveEdit>(pitch ? CurveEdit::Pitch : CurveEdit::Level, 84, c, attackShare(fCast), own());
    e->seconds = fCast.len;
    e->onFull = [this] { fApp.ui().notify("A curve has " + std::to_string(cast::kMostPoints) + " points at most", 0); };
    e->onChange = [this, e, &c, pitch](bool done) {
      c = e->value;
      if (!pitch) { fMarks->invalidate(); look(); }
      if (done) commit(pitch ? "Edit a pitch curve" : "Edit a level curve");
    };
  }
  void fill() override {
    body->clearChildren();
    fMarks = nullptr;
    fPicture = nullptr;
    fCount = nullptr;
    if (fCast.cycles.empty()) {
      body->add<ui::Label>("This oscillator plays a table. Choose " + std::string(cast::kShownName) + " under Source and load a sound to edit it here.", 1, ui::Label::Mut)->lines(2);
      return;
    }
    View* row = line(body);
    auto* name = row->add<Entry>(fCast.name, "Name", 200);
    name->onDone = [this](const std::string& s) {  // it sounds the same: it keeps its number
      std::string t = s;
      while (!t.empty() && t.back() == ' ') t.pop_back();
      if (t.empty()) { later(); return; }
      fCast.name = t;
      if (fCast.number < 0) { commit("Rename a " + word()); return; }
      put(listWith(fCast.number, cast::write(fCast)), "Rename a " + word());
      fRecord = record(fCast.number);
      later();
    };
    row->add<ui::Label>(info(fCast), 1, ui::Label::Mut);
    button(row, "Delete", "Take it out of the song. Whoever plays it plays its table again", [this] {
      const long long gone = fCast.number;
      put(listWith(gone, Value()), "Delete a " + word(), [gone](const Value& I) { return cast::repoint(I, gone, 0); });
      quiet();
      load();
      later();
    })->setHidden(fCast.number < 0);
    if (fCast.number < 0) row->add<ui::Label>("Comes with Fortuan. The first change makes a copy of it in your song", 1, ui::Label::Mut);

    View* two = body->add<View>();
    two->row().gap(12);
    View* left = two->add<View>();
    left->gap(6).width(540);
    fMarks = left->add<Marks>(this);
    curveRow(left, true);
    curveRow(left, false);
    fPicture = two->add<CastPicture>(318.f, &fView, "waves", false);
    fPicture->grow();
    look();

    row = line(body);
    fCount = row->add<ui::Label>(count(), 1, ui::Label::Ink);
    fCount->width(94);
    fCount->tip = "What the tools change";
    const int n = (int)which().size();
    button(row, "Normalize", "Every cycle as strong as the others", [this] { tool("Normalize cycles", cast::normalise); });
    button(row, "Line up", "Turn the cycles so that all of them start with the fundamental at zero", [this] { tool("Line up cycles", cast::lineUp); });
    button(row, "Odd only", "Keep only the odd harmonics", [this] { tool("Odd harmonics only", cast::oddOnly); });
    button(row, "Even only", "Keep only the even harmonics", [this] { tool("Even harmonics only", cast::evenOnly); });
    button(row, "No fundamental", "Take out the lowest harmonic", [this] { tool("No fundamental", cast::noFundamental); });
    button(row, "Halve", "Take out every second cycle", [this] { tool("Halve the cycles", cast::halve); }, n > 1);
    button(row, "Spread evenly", "The same distance between all of them", [this] { tool("Spread cycles evenly", cast::spreadEvenly); }, n > 2);
    button(row, "Reverse", "The last one first", [this] { tool("Reverse cycles", cast::reverse); }, n > 1);
    button(row, "Shuffle", "In any order", [this] { tool("Shuffle cycles", [](Cast& c, const std::vector<int>& w) { cast::shuffle(c, w, (unsigned)c.number); }); }, n > 1);

    // how it is listened to: counts at the next "Listen again"
    song::Song* S = songOf(fApp);
    const bool there = S && !fCast.audio.empty() && !S->wavPath(fCast.audio).empty();
    row = line(body, 10);
    row->alignItems(2);
    auto* root = row->add<Entry>(fHow.root < 0 ? "" : pr::noteName(fHow.root), "Root: auto", 84);
    root->tip = "The note it was recorded at, such as " + pr::noteName(fCast.root) + ". Empty: found by listening";
    root->onDone = [this](const std::string& s) {
      fHow.root = s.empty() ? -1 : noteFromText(s);
      if (!s.empty() && fHow.root < 0) { fApp.ui().notify("That is no note. Write one such as " + pr::noteName(fCast.root), 0); later(); }
    };
    auto* most = row->add<ui::Slider>(150);
    most->setLook(ui::Slider::Named, "Most cycles");
    most->steps = cast::kMostCycles - 8 + 1;
    most->color = own();
    most->format = [](float v) { return std::to_string(8 + (int)std::lround(v * (cast::kMostCycles - 8))); };
    most->setValue((float)(fHow.maxCycles - 8) / (cast::kMostCycles - 8));
    most->tip = "How many cycles are kept at most";
    most->onChange = [this](float v) { fHow.maxCycles = 8 + (int)std::lround(v * (cast::kMostCycles - 8)); };
    auto* pick = row->add<dev::ChoiceStrip>("Which cycles stay", std::vector<std::pair<std::string, std::string>>{{"adaptive", "Where it moves"}, {"even", "Evenly"}, {"loudest", "Loudest"}}, own());
    pick->setValue(fHow.pick == cast::Pick::Even ? "even" : fHow.pick == cast::Pick::Loudest ? "loudest" : "adaptive");
    pick->onPick = [this, pick](const std::string& v) {
      fHow.pick = v == "even" ? cast::Pick::Even : v == "loudest" ? cast::Pick::Loudest : cast::Pick::Adaptive;
      pick->setValue(v);
    };
    View* at = row->add<View>();
    at->row().alignItems(1).gap(6);
    at->add<ui::Toggle>(fHow.attack, [this](bool on) { fHow.attack = on; })->tip = "Keep the start of the recording, before its cycles repeat";
    at->add<ui::Label>("Attack", 1, ui::Label::Lab);
    button(row, fListening ? "Listening\xE2\x80\xA6" : "Listen again", there ? "Make it anew from the recording with these settings. Your changes to it go" : fCast.audio.empty() ? "There is no recording of it in the song" : "The recording is not in the song any more", [this] { again(); }, there && !fListening);
  }

  Cast fCast;
  Value fRecord;
  cast::Settings fHow;
  std::vector<int> fSel;
  dev::StackView fView;
  bool fListening = false;
  Marks* fMarks = nullptr;
  CastPicture* fPicture = nullptr;
  ui::Label* fCount = nullptr;
};

// ================================================================================================= Blend
class BlendSheet : public CastSheet {
 public:
  BlendSheet(AppCore& app, std::string track, int osc) : CastSheet(app, std::string("Blend two \xC2\xB7 ") + (osc ? "B" : "A"), 900, std::move(track), osc) {}
  void songChanged() override {
    if (!ours()) { quiet(); close(); return; }
    if (same()) return;
    follow();
    later();
  }
  void start() {
    fWasInst = inst();
    fWasNumber = plays();
    fWasRecord = record(fWasNumber);
    follow();
    if (!fNumber) side(0, fWasNumber);
    fill();
  }

 private:
  // the sources and the settings of the blend the oscillator plays; it plays none (any more): the window keeps its own
  void follow() {
    note_();
    const long long n = plays();
    const Value r = record(n);
    if (r.get("mix").isObj()) {
      if (r.sameNode(fRecord)) return;
      long long a = 0, b = 0;
      fHow = cast::Mix::read(r.get("mix"), &a, &b);
      fDrawn = false;
      side(0, a);
      side(1, b);
      fNumber = n;
      fRecord = r;
    } else {
      if (!record(fNumber).isObj()) { fNumber = 0; fRecord = Value(); }
      for (int i = 0; i < 2; ++i) if (!record(fSide[i].number).isObj()) side(i, 0);
    }
  }
  void side(int i, long long n) {
    const Value r = record(n);
    fSide[i] = r.isObj() ? cast::read(r) : Cast();
  }
  bool both() const { return !fSide[0].cycles.empty() && !fSide[1].cycles.empty(); }
  double share() const {  // how much of B the colour shows
    if (fHow.time.empty()) return fHow.m;
    double s = 0;
    for (int i = 0; i <= 16; ++i) s += cast::at(fHow.time, i / 16.) / 17;
    return s;
  }
  // the blend as the window stands now, in its picture; not in the song yet
  void redo() {
    fRedo = false;
    if (both()) fOut = cast::blend(fSide[0], fSide[1], fHow);
    if (!fPicture) return;
    fPicture->set(both() ? &fOut : nullptr, ui::mix(kColB, kColA, (float)share()));
    fName->setText(both() ? fOut.name : "");
    fInfo->setText(both() ? info(fOut) : "");
  }
  void soon() { fRedo = true; wakeAt(now()); }  // at the next frame, however often the hand moved until then

  // one undo step: the result is in the song (in the place of the one before) and the oscillator plays it
  void commit(const std::string& label, const Value* source = nullptr) {
    fSaveAt = 0;
    redo();
    if (!both()) {
      if (source) put(listWith(0, *source), label);
      return;
    }
    const long long was = std::max(0LL, fNumber), first = source ? (long long)source->get("k").num() : 0;
    const Value C = source ? listWith(0, *source) : all();
    fNumber = std::max(cast::newNumber(C), first + 1);
    fOut.number = fNumber;
    Value list = listWith(was, cast::write(fOut));
    if (source) {  // the sound that was just listened to, before the blend that is made of it
      std::vector<Value> o;
      for (size_t i = 0; i < list.size(); ++i) { if ((long long)list.at(i).get("k").num() == fNumber) o.push_back(*source); o.push_back(list.at(i)); }
      list = fm::makeArr(std::move(o));
    }
    const bool back = cast::at(fOut.level, .95) > -30;
    put(std::move(list), label, [was, now = fNumber](const Value& I) { return cast::repoint(I, was, now); }, [this, back](const Value& I) {
      // from a table to a sound: from its start; else the oscillator's dials stay as they are
      return cast::playing(I, fOsc) ? cast::play(I, fNumber, fOsc) : playedFresh(I, fNumber, fOsc, back);
    });
    fRecord = record(fNumber);
    fMade = true;
    hear(fOut.root, .8, .25);
  }
  void done() {
    if (both() && (!fNumber || fSaveAt > 0 || fRedo)) commit("Blend two " + word() + "s");
    close();
  }
  void cancel() {  // what the oscillator played before, and no result in the song
    fSaveAt = 0;
    quiet();
    if (fMade && fNumber && !record(fNumber).sameNode(fWasRecord)) {
      const long long gone = fNumber, was = fWasRecord.get("mix").isObj() ? std::max(0LL, fWasNumber) : 0;
      put(listWith(gone, was ? fWasRecord : Value()), "Cancel a blend", [gone, was](const Value& I) { return cast::repoint(I, gone, was); }, [this](const Value& I) {
        Value v = I;
        const std::string o = fOsc ? "b" : "a";
        for (const char* k : {"cn", "cb", "ce", "co", "cj", "cz", "l"}) {
          const Value before = fWasInst.get((o + k).c_str());
          v = before.isNum() || before.isStr() ? fm::objWith(v, fm::key(o + k), before) : fm::objWithout(v, fm::key(o + k));
        }
        return v;
      });
    }
    close();
  }

  void choose(int i, long long n) {
    side(i, n);
    commit("Blend two " + word() + "s");
    later();
  }
  void listen(int i, CastSource from) {
    fListening[i] = true;
    later();
    auto still = [id = fTrack, osc = fOsc]() -> BlendSheet* {
      auto* w = static_cast<BlendSheet*>(findSheet(kBlend));
      return w && w->fTrack == id && w->fOsc == osc ? w : nullptr;
    };
    listenToSound(fApp, std::move(from), {}, [still, i](CastMade m) {
      BlendSheet* w = still();
      if (!w) return;
      w->fListening[i] = false;
      m.cast.number = cast::newNumber(w->all());
      const Value r = cast::write(m.cast);
      w->fSide[i] = cast::read(r);
      w->commit("Blend two " + word() + "s", &r);
      w->later();
    }, [still, i] { if (BlendSheet* w = still()) { w->fListening[i] = false; w->later(); } });
  }
  void sounds(int i, ui::Button* at) {
    std::vector<ui::MenuItem> m;
    const Value C = all();
    for (size_t k = 0; k < C.size(); ++k) {
      const long long n = (long long)C.at(k).get("k").num();
      if (n == fNumber) continue;  // the result itself
      ui::MenuItem q{std::string(C.at(k).get("name").str()), [this, i, n] { choose(i, n); }};
      q.check = true;
      q.checked = n == fSide[i].number;
      m.push_back(std::move(q));
    }
    ui::MenuItem own{"From Fortuan", {}};
    for (size_t k = 0; k < cast::builtIns().size(); ++k) {
      const Value r = cast::builtIns().at(k);
      const long long n = (long long)r.get("k").num();
      if (k && r.get("mix").isObj() && !cast::builtIns().at(k - 1).get("mix").isObj()) own.kids.push_back({"-"});
      ui::MenuItem q{std::string(r.get("name").str()), [this, i, n] { choose(i, n); }};
      q.check = true;
      q.checked = n == fSide[i].number;
      own.kids.push_back(std::move(q));
    }
    m.push_back(std::move(own));
    ui::MenuItem from{"From a sound\xE2\x80\xA6", {}};
    if (auto& samples = fApp.devicesDock()->samples)
      for (auto& [id, name] : samples()) from.kids.push_back({name, [this, i, id = id] { CastSource s; s.audio = id; listen(i, std::move(s)); }});
    from.kids.push_back({"Load a file\xE2\x80\xA6", [this, i] {
      fApp.host().openFileDialog([i, id = fTrack](std::vector<std::string> p) {  // the dialog can outlive the window
        auto* w = static_cast<BlendSheet*>(findSheet(kBlend));
        if (!w || w->fTrack != id || p.empty()) return;
        CastSource s;
        s.file = p[0];
        w->listen(i, std::move(s));
      });
    }});
    m.push_back(std::move(from));
    const SkRect r = at->winRect();
    openMenu(*window(), std::move(m), {r.left(), r.bottom() + 2});
  }

  using Options = std::vector<std::pair<std::string, std::string>>;
  void part(View* row, const char* name, const char* tip, cast::From& f, const char* none) {
    Options o{{"a", "A"}, {"mix", "Mix"}, {"b", "B"}};
    if (none) o.push_back({"none", none});
    auto* s = row->add<dev::ChoiceStrip>(name, o, own());
    s->tip = tip;
    s->setValue(f == cast::From::A ? "a" : f == cast::From::B ? "b" : f == cast::From::None ? "none" : "mix");
    s->onPick = [this, s, &f, name](const std::string& v) {
      f = v == "a" ? cast::From::A : v == "b" ? cast::From::B : v == "none" ? cast::From::None : cast::From::Mix;
      s->setValue(v);
      commit(std::string("Blend: ") + name);
    };
  }
  std::string way() const {
    const Curve& t = fHow.time;
    if (t.empty()) return "even";
    const bool line = !fDrawn && t.size() == 2 && t[0].at == 0 && t[1].at == 1;
    return line && t[0].v == 0 && t[1].v == 1 ? "ab" : line && t[0].v == 1 && t[1].v == 0 ? "ba" : "drawn";
  }
  void fill() override {
    body->clearChildren();
    View* row = body->add<View>();
    row->row().gap(12);
    auto column = [&](float w) { View* c = row->add<View>(); c->gap(6).width(w); return c; };
    auto source = [&](int i) {
      View* col = column(250);
      View* head = col->add<View>();
      head->row().alignItems(1).gap(8).justify(3).height(26);
      auto* l = head->add<ui::Label>(i ? "B" : "A", 3, ui::Label::Ink, 600);
      l->setColor(i ? kColB : kColA);
      const Cast& c = fSide[i];
      const bool have = !c.cycles.empty();
      auto* b = button(head, fListening[i] ? "Listening\xE2\x80\xA6" : (have ? c.name : std::string("Choose")) + " \xE2\x96\xBE", i ? "The second sound" : "The first sound", nullptr, !fListening[i]);
      b->shrink(1);
      b->onClick = [this, i, b] { sounds(i, b); };
      auto* p = col->add<CastPicture>(250.f, &fView, i ? "waves of B" : "waves of A", true);
      p->set(have ? &c : nullptr, i ? kColB : kColA);
      col->add<ui::Label>(have ? info(c) : "", 1, ui::Label::Mut)->oneLine();
    };
    source(0);
    View* mid = column(0);
    mid->grow();
    View* head = mid->add<View>();
    head->row().alignItems(1).gap(8).justify(3).height(26);
    head->add<ui::Label>("Result", 3, ui::Label::Ink, 600);
    fName = head->add<ui::Label>("", 2, ui::Label::Lab);
    fName->oneLine();
    fPicture = mid->add<CastPicture>(250.f, &fView, "waves of the blend", true);
    fPicture->empty = "Choose two sounds to blend";
    fInfo = mid->add<ui::Label>("", 1, ui::Label::Mut);
    fInfo->oneLine();
    source(1);

    View* set = body->add<View>();
    set->row().gap(12).justify(3).alignItems(1);
    View* l = set->add<View>();
    l->row().gap(10).width(336);
    part(l, "Attack", "Whose start it has, or none", fHow.attack, "None");
    part(l, "Tone", "Whose waves it has", fHow.tone, nullptr);
    part(l, "Timing", "Whose length and pitch it has, and when its waves change", fHow.timing, nullptr);
    fMix = set->add<ui::Dial>("Mix", ui::Dial::kLead);
    fMix->setStyle(ui::Dial::Lead);
    fMix->color = own();
    fMix->tip = "How much of B is in every part that is mixed";
    fMix->format = [](float v) { return std::to_string((int)std::lround(v * 100)) + " %"; };
    fMix->setValue((float)fHow.m);
    fMix->refresh();
    fMix->setEnabled(both() && fHow.time.empty());
    fMix->onChange = [this](float v) {
      fHow.m = v;
      soon();
      if (fMix->held()) fTurned = true;
      else { fSaveAt = now() + .35; wakeAt(fSaveAt); }  // the wheel or a key: when it has come to rest
    };
    fMix->onPress = [this] { fTurned = false; };
    fMix->onRelease = [this] { if (fTurned) commit("Blend: Mix"); fTurned = false; };
    View* r = set->add<View>();
    r->row().gap(10).width(368).justify(2);
    part(r, "Pitch curve", "Whose pitch curve it has, or none", fHow.pitch, "Flat");
    part(r, "Level curve", "Whose level curve it has, or none", fHow.level, "Flat");
    auto* deep = r->add<dev::ChoiceStrip>("Overtones", Options{{"even", "Even"}, {"deep", "Deep"}}, own());
    deep->tip = "Deep: what only one of the two sounds has goes away sooner";
    deep->setValue(fHow.deep ? "deep" : "even");
    deep->onPick = [this, deep](const std::string& v) { fHow.deep = v == "deep"; deep->setValue(v); commit("Blend: Overtones"); };

    View* time = body->add<View>();
    time->row().gap(14).alignItems(1);
    auto* over = time->add<dev::ChoiceStrip>("Over time", Options{{"even", "Even"}, {"ab", "A to B"}, {"ba", "B to A"}, {"drawn", "Drawn"}}, own());
    over->tip = "The mix from the start of the sound to its end";
    over->setValue(way());
    over->onPick = [this](const std::string& v) {
      fDrawn = v == "drawn";
      if (v == "even") fHow.time.clear();
      else if (v == "ab") fHow.time = {{0, 0}, {1, 1}};
      else if (v == "ba") fHow.time = {{0, 1}, {1, 0}};
      else if (fHow.time.empty()) fHow.time = {{0, fHow.m}, {1, fHow.m}};
      commit("Blend: Over time");
      later();  // Mix rests while a curve gives the mix; a drawn one is shown
    };
    if (way() == "drawn") {
      auto* e = time->add<CurveEdit>(CurveEdit::Share, 72, fHow.time, 0, own());
      e->grow();
      e->seconds = both() ? fOut.len : 1;
      e->onFull = [this] { fApp.ui().notify("A curve has " + std::to_string(cast::kMostPoints) + " points at most", 0); };
      e->onChange = [this, e](bool done) {
        fDrawn = true;
        fHow.time = e->value;
        if (done) commit("Blend: Over time");
        else soon();
      };
    }

    View* foot = body->add<View>();
    foot->row().gap(8).justify(2);
    button(foot, "Cancel", "Go back to what the oscillator played before", [this] { cancel(); });
    button(foot, "Done", "Keep the blend", [this] { done(); })->setOn(true);
    redo();
  }
  void wake(double t) override {
    if (fRedo) redo();
    if (fSaveAt > 0) {
      if (t >= fSaveAt) commit("Blend: Mix");
      else wakeAt(fSaveAt);
    }
    CastSheet::wake(t);
  }

  Cast fSide[2], fOut;
  cast::Mix fHow;
  long long fNumber = 0;             // the result's in the song; 0: not there yet
  Value fRecord;
  Value fWasInst, fWasRecord;        // for Cancel
  long long fWasNumber = 0;
  bool fMade = false, fRedo = false, fTurned = false, fDrawn = false, fListening[2] = {false, false};
  double fSaveAt = 0;
  dev::StackView fView;              // all three are seen from the same side
  CastPicture* fPicture = nullptr;
  ui::Label *fName = nullptr, *fInfo = nullptr;
  ui::Dial* fMix = nullptr;
};

template <class S> void openFor(AppCore& app, const char* id, const std::string& track, int osc) {
  song::Song* s = songOf(app);
  const int t = s ? s->trackIndex(track) : -1;
  if (t < 0 || s->trackValue(t).get("inst").get("preset").str() != "venom") return;
  showSheet(app, id, std::make_unique<S>(app, track, osc));
}
}  // namespace

void editCast(AppCore& app, const std::string& track, int osc) { openFor<EditSheet>(app, kEdit, track, osc); }
void blendCasts(AppCore& app, const std::string& track, int osc) { openFor<BlendSheet>(app, kBlend, track, osc); }

}  // namespace fn::rest
