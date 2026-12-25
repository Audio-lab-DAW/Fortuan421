// Fortuan Native: the clip's own devices in the devices dock (see dock.h). The cards; their pictures are in dock_pics.cpp.
#include "clipfx/dock.h"

#include "../../engine/jobs/aj_pitch.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <tuple>

#include "arrange/draw_util.h"
#include "arrange/float_glass.h"
#include "clipfx/effects.h"
#include "clipfx/pitch.h"
#include "clipfx/slices.h"
#include "clipfx/tools.h"
#include "devices/panel.h"
#include "edits.h"
#include "../../engine/jobs/aj_listen.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "json.h"
#include "pianoroll/note_ops.h"
#include "rest/rest.h"
#include "scene.h"
#include "spectral/repair.h"
#include "core/ui/win_tab.h"
#include "spectral/view.h"

namespace fn::clipfx {
using fm::Value;
using namespace ui;

namespace {
Value N(double d) { return Value::num(d); }
Value B(bool b) { return Value::boolean(b); }
Value T(const std::string& s) { return Value::str(s); }
Value some(double d) { return d != 0 ? N(d) : Value(); }
bool on(const Value& v) { return fm::scene::truthy(v); }
std::string str(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
std::string fmt(const char* f, double v) { char b[48]; std::snprintf(b, sizeof b, f, v); return b; }
Value objOf(const Value& v) { return v.isObj() ? v : fm::emptyObj(); }
Value with(const Value& o, const std::string& k, Value v) { return v.isNull() ? fm::objWithout(objOf(o), fm::key(k)) : fm::objWith(objOf(o), fm::key(k), std::move(v)); }
std::string many(int n, const char* one) { return std::to_string(n) + " " + one + (n == 1 ? "" : "s"); }
constexpr float kCardH = 214;

// the level of the clip before any device
class GainFader : public ValueView {
 public:
  GainFader() { width(44); defaultValue = fV = 0.5f; }
  double db() const { return fV * 48 - 24; }
  void setDb(double db) { setValue((float)((db + 24) / 48)); }
  bool held() const { return fDragging; }
  std::string describe() const override { return "clip gain"; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void hoverChanged() override { invalidate(); }
  void valueChanged() override { invalidate(); }
};

void GainFader::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const float cx = b.centerX(), top = 22, bot = b.height() - 24;
  x.text.paragraph("Gain", x.th.fs1, x.th.lab, 60)->paint(c, cx - 11, 3);
  // the narrow fader of the universal controls: a sunk groove, the bar from 0 dB, a thin light line where it stands
  const float mid = (top + bot) / 2;
  drawFader(c, x.th, SkRect::MakeLTRB(cx - 7, top, cx + 7, bot), fV, 0.5f, FaderKind::Narrow, fDragging || hovered());
  SkPaint stroke;
  stroke.setAntiAlias(true);
  stroke.setStyle(SkPaint::kStroke_Style);
  stroke.setStrokeWidth(1);
  stroke.setColor(x.th.lab);
  c->drawLine(cx - 13, mid, cx - 10, mid, stroke);  // 0 dB
  c->drawLine(cx + 10, mid, cx + 13, mid, stroke);
  char t[16];
  const double d = db();
  if (std::abs(d) < 0.05) std::snprintf(t, sizeof t, "0.0");
  else std::snprintf(t, sizeof t, d < 0 ? "\xE2\x88\x92%.1f" : "+%.1f", std::abs(d));
  auto v = x.text.paragraph(t, x.th.fs1, x.th.ink, 60);
  v->paint(c, cx - v->getMaxIntrinsicWidth() / 2, b.height() - 18);
}

bool GainFader::pointer(const PointerEvent& e, SkPoint p) {
  const float len = std::max(1.f, bounds().height() - 46);
  if (e.kind == PointerEvent::Down && e.button == 0) {
    if (e.clicks >= 2) { fDragging = false; setValue(defaultValue, true); return true; }
    fDragging = true;
    fDragStart = p.y();
    fV0 = fV;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fDragging) {
    const float want = fV0 + (fDragStart - p.y()) / len * ((e.mods & kShift) ? fine : 1.f);
    setValue(std::abs(want - 0.5f) < 0.006f ? 0.5f : want, true);
    return true;
  }
  if (e.kind == PointerEvent::Up && fDragging) { fDragging = false; invalidate(); return true; }
  return false;
}

bool GainFader::scroll(const ScrollEvent& e, SkPoint) {
  if (e.dy == 0 || std::abs(e.dx) > std::abs(e.dy)) return false;  // sideways moves the chain
  setValue(fV + (e.dy > 0 ? 0.5f : -0.5f) / 48, true);  // up = louder
  return true;
}

// a dial or fader that says when a change is over: the mouse lets go, a double-click, the wheel or the keys pause
template <class Base>
class Ends : public Base {
 public:
  using Base::Base;
  std::function<void()> onEnd;
  bool pointer(const PointerEvent& e, SkPoint p) override {
    const float v = this->value();
    const bool r = Base::pointer(e, p);
    fMoved = fMoved || this->value() != v;
    if (e.kind == PointerEvent::Up || (e.kind == PointerEvent::Down && e.clicks >= 2)) over();
    return r;
  }
  bool scroll(const ScrollEvent& e, SkPoint p) override { return paused([&] { return Base::scroll(e, p); }); }
  bool key(const KeyEvent& e) override { return paused([&] { return Base::key(e); }); }
  void wake(double) override { if (!this->held()) over(); }

 private:
  template <class F>
  bool paused(F f) {
    const float v = this->value();
    const bool r = f();
    if (this->value() != v) { fMoved = true; this->wakeAt(this->now() + .4); }
    return r;
  }
  void over() { if (fMoved) { fMoved = false; if (onEnd) onEnd(); } }
  bool fMoved = false;
};

class RangeDial : public Ends<Dial> {
 public:
  RangeDial(const std::string& name, double lo, double hi, double step, const std::function<std::string(double)>& show)
      : Ends<Dial>(name, 38.f), fLo(lo), fHi(hi), fStep(step) {
    format = [this, show](float t) { return show(val(t)); };
    bipolar = lo < 0 && hi > 0;
    if (step > 0 && (hi - lo) / step < 128) steps = (int)std::lround((hi - lo) / step) + 1;
    refresh();
  }
  double val(float t) const {
    const double v = fLo + (fHi - fLo) * t;
    return fStep > 0 ? std::clamp(std::round(v / fStep) * fStep, fLo, fHi) : v;
  }
  void to(double v) { setValue((float)((std::clamp(v, fLo, fHi) - fLo) / (fHi - fLo))); }
  void def(double v) { defaultValue = (float)((v - fLo) / (fHi - fLo)); }

 private:
  double fLo, fHi, fStep;
};

// a power button that is on
SkColor litPower() { return flatLook() ? pageTheme().accentFill : 0xff63ccff; }

// a device: the track devices' dark body with the title on top
class Card : public View {
 public:
  explicit Card(std::string name) : fName(std::move(name)) { height(kCardH).padding(8, 10).gap(6).shrink(0); card = 10; }
  bool dim = false;
  void paint(SkCanvas* c, const Ctx&) override {
    const SkRect b = bounds();
    const float q = cardCorner(10);
    c->drawRRect(SkRRect::MakeRectXY(b, q, q), fillP(cardBody(0xff0c0d11)));
    SkPaint e = lineP(cardEdge(withAlpha(SK_ColorWHITE, dim ? .06f : .1f)));
    e.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(.5f, .5f), q, q), e);
  }
  std::string describe() const override { return "clip device " + fName; }

 private:
  std::string fName;
};

// a small shape button of the Fades tab: the fade's curve as its picture
class ShapeButton : public Button {
 public:
  ShapeButton(int shape, bool out, std::function<void()> run) : Button("", std::move(run)), fShape(shape), fOut(out) { width(34).height(24); }
  void paint(SkCanvas* c, const Ctx& x) override {
    Button::paint(c, x);
    const SkRect r = SkRect::MakeXYWH(bounds().centerX() - 9, bounds().centerY() - 5, 18, 10);
    SkPath p;
    for (int i = 0; i <= 16; ++i) {
      const double u = i / 16.0, v = fadeShape(fOut ? 1 - u : u, fShape == 1 ? -.5 : fShape == 2 ? .5 : 0, fShape == 3);
      const SkPoint q{r.left() + float(u) * r.width(), r.bottom() - float(v) * r.height()};
      i ? p.lineTo(q) : p.moveTo(q);
    }
    SkPaint s = lineP(fOn ? x.th.onAccent : x.th.ink, 1.8f);
    s.setAntiAlias(true);
    c->drawPath(p, s);
  }
  std::string describe() const override { return tip; }

 private:
  int fShape;
  bool fOut;
};

// "Rendered" / "Rendering…" with its light
class RenderLamp : public View {
 public:
  explicit RenderLamp(ClipDock& d) : fD(d) { height(18); tip = "Clip devices are rendered once in the background, so they cost nothing while the song plays"; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkColor k = x.th.flat ? (fBusy ? x.th.warn : x.th.ok) : fBusy ? 0xfff5c84c : 0xff6fe0a0;
    c->drawCircle(4, 9, 3.5f, fillP(k));
    textAt(c, x, fBusy ? "Rendering\u2026" : "Rendered", 13, 13, 11, k);
  }
  void sync() { if (fD.rendering() != fBusy) { fBusy = !fBusy; invalidate(); } }
  std::string describe() const override { return fBusy ? "Rendering" : "Rendered"; }

 private:
  ClipDock& fD;
  bool fBusy = false;
};

struct Pre { const char* name; double st, ct; bool rev, pol, mono, swap; };
const Pre kClip[] = {{"Clean", 0, 0, 0, 0, 0, 0}, {"Octave up", 12, 0, 0, 0, 0, 0}, {"Octave down", -12, 0, 0, 0, 0, 0}, {"Fifth up", 7, 0, 0, 0, 0, 0},
                     {"Detune −10 ct", 0, -10, 0, 0, 0, 0}, {"Reverse", 0, 0, 1, 0, 0, 0}, {"Mono", 0, 0, 0, 0, 1, 0},
                     {"Flip polarity", 0, 0, 0, 1, 0, 0}, {"Swap left and right", 0, 0, 0, 0, 0, 1}};

struct RepPre { const char* name; std::vector<std::pair<const char*, double>> p; };
struct RepParam { const char* key; const char* name; double lo, hi, step, def; const char* unit; };
struct RepDev { const char* key; const char* title; const char* note; std::vector<RepParam> par; std::vector<RepPre> pre; };
const std::vector<RepDev>& repairDevs() {
  static const std::vector<RepDev> D = {
      {"click", "De-click", "Finds short clicks and pops and fills them from the sound on both sides.",
       {{"s", "Sensitivity", 0, 100, 1, 55, "%"}, {"ml", "Max length", 1, 12, .5, 4, "ms"}},
       {{"Default", {{"s", 55}, {"ml", 4}}}, {"Gentle", {{"s", 35}, {"ml", 2}}}, {"Vinyl crackle", {{"s", 75}, {"ml", 6}}}}},
      {"hum", "De-hum", "",
       {{"h", "Harmonics", 1, 12, 1, 4, ""}, {"d", "Depth", 0, 48, 1, 30, "dB"}, {"w", "Width", 2, 40, 1, 12, "%"}},
       {{"Default", {{"f", 0}, {"h", 4}, {"d", 30}, {"w", 12}}}, {"Mains 50 Hz", {{"f", 50}, {"h", 6}, {"d", 36}, {"w", 10}}},
        {"Mains 60 Hz", {{"f", 60}, {"h", 6}, {"d", 36}, {"w", 10}}}, {"Light", {{"f", 0}, {"h", 2}, {"d", 18}, {"w", 8}}}}},
      {"noise", "De-noise", "",
       {{"r", "Reduce", 0, 40, .5, 12, "dB"}, {"s", "Sensitivity", 0, 100, 1, 60, "%"}, {"sm", "Smooth", 0, 100, 1, 30, "%"}},
       {{"Default", {{"r", 12}, {"s", 60}, {"sm", 30}}}, {"Gentle", {{"r", 8}, {"s", 45}, {"sm", 40}}}, {"Strong", {{"r", 24}, {"s", 75}, {"sm", 50}}}}},
      {"verb", "De-reverb", "Takes some of the room out of a recording: the tail that rings after each sound.",
       {{"a", "Amount", 0, 100, 1, 50, "%"}, {"t", "Room decay", .2, 4, .05, 1.2, "s"}, {"r", "Floor", 0, 30, 1, 12, "dB"}},
       {{"Default", {{"a", 50}, {"t", 1.2}, {"r", 12}}}, {"Small room", {{"a", 40}, {"t", .6}, {"r", 10}}}, {"Big hall", {{"a", 70}, {"t", 2.5}, {"r", 18}}}}},
      {"ess", "De-ess", "Turns down sharp \u201cs\u201d and \u201ct\u201d sounds above the frequency when they go over the threshold.",
       {{"f", "Frequency", 2000, 12000, 50, 6000, "Hz"}, {"th", "Threshold", -60, 0, 1, -30, "dB"}, {"r", "Reduce", 0, 24, .5, 8, "dB"}},
       {{"Default", {{"f", 6000}, {"th", -30}, {"r", 8}}}, {"Soft", {{"f", 7000}, {"th", -26}, {"r", 5}}}, {"Hard", {{"f", 5000}, {"th", -34}, {"r", 12}}}}}};
  return D;
}

// Clip FX chains made of the effects the clip renderer has
struct FxPre { const char* name; std::vector<std::pair<const char*, std::vector<std::pair<const char*, Value>>>> fx; double tail; };
const std::vector<FxPre>& fxPresets() {
  static const std::vector<FxPre> P = {
      {"Clean", {}, 0},
      {"Throw delay", {{"delay", {{"sync", T("1/8 dotted")}, {"feedback", N(45)}, {"mix", N(35)}}}}, 4},
      {"Reverb wash", {{"reverb", {{"decay", N(4.5)}, {"mix", N(45)}, {"predelay", N(20)}}}}, 8},
      {"Warm drive", {{"drive", {{"drive", N(28)}, {"mix", N(80)}}}}, 0},
      {"Telephone", {{"filter", {{"freq", N(2600)}, {"q", N(2)}}}, {"drive", {{"drive", N(40)}, {"mix", N(60)}}}}, 0},
      {"Vocal polish", {{"comp", {{"threshold", N(-24)}, {"ratio", N(3)}, {"attack", N(8)}, {"release", N(150)}, {"makeup", N(4)}}}, {"reverb", {{"decay", N(1.6)}, {"mix", N(15)}}}}, 2},
      {"Tape echo", {{"tdelay", {{"feedback", N(55)}, {"mix", N(30)}}}}, 6},
      {"Dream blur", {{"blur", {{"mix", N(55)}}}}, 4}};
  return P;
}

const char* const kGain[] = {"Flat", "Swell in", "Fade away", "Dip in the middle", "Pump every beat", "Gate 1/8"};
std::vector<GainPt> gainPreset(int i, double off, double len, double start) {
  std::vector<GainPt> g;
  auto at = [&](double u, double v, double c = 0) { g.push_back({off + u * len, v, c}); };
  if (i == 1) { at(0, -18, -.5); at(1, 0); }
  else if (i == 2) { at(0, 0, .5); at(1, -18); }
  else if (i == 3) { at(0, 0); at(.3, -6); at(.7, -6); at(1, 0); }
  else if (i == 4) {
    for (double k = std::ceil(start - 1e-6); k < start + len; k += 1) {
      const double b = off + (k - start);
      if (b < off - 1e-6) continue;
      g.push_back({b, -14, .6});
      g.push_back({std::min(off + len, b + .5), 0, 0});
      if (b + .97 < off + len) g.push_back({b + .97, 0, 0});
    }
  } else if (i == 5) {
    for (double b = 0; b < len - 1e-6; b += .5) {
      g.push_back({off + b, 0, 0});
      g.push_back({off + std::min(len, b + .24), 0, 0});
      g.push_back({off + std::min(len, b + .26), -30, 0});
      g.push_back({off + std::min(len, b + .49), -30, 0});
    }
  }
  std::stable_sort(g.begin(), g.end(), [](const GainPt& a, const GainPt& b) { return a.x < b.x; });
  return g;
}

// ---- Slice & Rearrange: the page's seeded random and its presets, so a seed gives what it gave there
struct Rng {
  uint32_t a;
  double operator()() {
    a += 0x6D2B79F5u;
    uint32_t t = (a ^ (a >> 15)) * (1u | a);
    t = (t + (t ^ (t >> 7)) * (61u | t)) ^ t;
    return (t ^ (t >> 14)) / 4294967296.0;
  }
};
const char* const kSlice[] = {"Original", "Backwards order", "Every 2nd reversed", "Stutter fills", "Octave jumps", "Half the pads muted"};
std::vector<SlicePad> slicePreset(int k, int n) {
  std::vector<SlicePad> p((size_t)n);
  for (int i = 0; i < n; ++i) {
    SlicePad& q = p[(size_t)i];
    q.i = k == 1 ? n - 1 - i : i;
    if (k == 2) q.r = i % 2 == 1;
    if (k == 3) q.x = i == n - 1 ? 4 : i % 4 == 3 ? 2 : 1;
    if (k == 4) q.st = i % 4 == 2 ? 12 : 0;
    if (k == 5) q.m = i % 2 == 1;
  }
  return p;
}
bool samePads(const std::vector<SlicePad>& a, const std::vector<SlicePad>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (a[i].i != b[i].i || a[i].r != b[i].r || a[i].m != b[i].m || std::max(1, a[i].x) != std::max(1, b[i].x) || a[i].st != b[i].st || a[i].g != b[i].g) return false;
  return true;
}
void randomPads(SliceSet& s, bool more) {
  Rng r{(uint32_t)std::max(1, s.seed)};
  const double a = s.amt;
  std::vector<SlicePad>& p = s.p;
  for (int j = (int)p.size() - 1; j > 0; --j) {
    if (r() > a) continue;
    std::swap(p[(size_t)j], p[(size_t)std::floor(r() * (j + 1))]);
  }
  if (more)
    for (size_t j = 0; j < p.size(); ++j) {
      SlicePad& q = p[j];
      q.r = r() < a * .3;
      q.x = r() < a * .25 ? (r() < .6 ? 2 : 4) : 1;
      const double st[] = {-12, -5, 7, 12};
      q.st = r() < a * .15 ? st[(int)std::floor(r() * 4)] : 0;
      q.m = j > 0 && r() < a * .12;
    }
  s.seed = s.seed % 99999 + 1;
}

const char* const kNotes[] = {"C", "C♯", "D", "E♭", "E", "F", "F♯", "G", "A♭", "A", "B♭", "B"};
std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
}  // namespace

std::vector<SlicePad> pads(const ClipDock& d) { return playOrder(d.job().sl, (int)d.cuts().size()); }

// ================================================================================================= the cards

class Builder {
 public:
  Builder(ClipDock& d) : D(d), J(d.job()) {}
  ClipDock& D;
  const ClipJob& J;  // the dock's own copy: always the clip as it is now

  void all() {
    clip();
    arrow(); pitch();
    const Value rp = D.val().get("cd").get("sp").get("rp");
    for (auto& r : repairDevs()) if (rp.get(r.key).isObj()) { arrow(); repair(r); }
    if (D.val().get("cd").get("sp").get("edits").size()) { arrow(); spectrum(); }
    arrow(); repairTile();
    arrow(); effects();
    for (size_t i = 0; i < J.fx.size(); ++i) { arrow(); effect(i); }
    arrow(); gain();
    arrow(); slices();
    arrow(); out();
  }

 private:
  void arrow() { D.fRow->add<dev::ChainGap>(kCardH); }
  Card* card(const std::string& title, Label** state = nullptr, View** head = nullptr) {
    Card* c = D.fRow->add<Card>(title);
    View* h = c->add<View>();
    h->row().alignItems(1).gap(6).height(20);
    if (head) *head = h;
    h->add<Label>(title, 2, Label::Ink, 600);
    if (state) *state = h->add<Label>("", 1, Label::Mut);
    return c;
  }
  // picture left, parameters right
  View* body(Card* c, std::unique_ptr<View> pic, float w, float side) {
    View* b = c->add<View>();
    b->row().gap(14).alignItems(3).grow(1);
    View* p = b->addChild(std::move(pic));
    p->width(w).shrink(0);
    D.fPics.push_back(p);
    View* s = b->add<View>();
    s->gap(8).width(side).shrink(0);
    return s;
  }
  View* line(View* p, float gap = 6) { View* r = p->add<View>(); r->row().gap(gap).alignItems(1).wrap(); return r; }
  void sync(std::function<void()> f) { f(); D.fSyncs.push_back(std::move(f)); }
  Button* button(View* p, const std::string& text, const std::string& tip, std::function<void()> run) {
    Button* b = p->add<Button>(text, std::move(run));
    b->height(24).shrink(0);
    b->tip = tip;
    return b;
  }
  // the preset box: its name now, a menu of all
  using Presets = std::function<std::vector<ui::MenuItem>()>;
  void presets(View* p, std::function<std::string()> name, Presets items, const std::string& tip) {
    p->add<Label>("Preset", 2, Label::Ink);
    auto* b = p->add<dev::PresetButton>("");
    b->height(24).minWidth(130).shrink(0);
    b->tip = tip;
    auto pick = [items](int d) {  // the wheel steps through the presets
      std::vector<ui::MenuItem> M = items();
      int at = -1, n = 0;
      for (auto& m : M) { if (m.check) { if (m.checked) at = n; ++n; } }
      if (!n) return;
      const int to = at < 0 ? 0 : std::clamp(at + d, 0, n - 1);
      int k = 0;
      if (to != at) for (auto& m : M) if (m.check && k++ == to) { auto run = m.run; run(); break; }
    };
    b->onStep = pick;
    b->onClick = [b, items] { const SkRect r = b->winRect(); if (b->window()) openMenu(*b->window(), items(), {r.left(), r.bottom() + 2}); };
    sync([b, name] { b->setText(name() + "  \u25BE"); });
  }
  static ui::MenuItem choice(const std::string& name, bool now, std::function<void()> run) {
    ui::MenuItem m{name, std::move(run)};
    m.check = true;
    m.checked = now;
    return m;
  }
  void menuButton(View* p, const std::string& tip, std::function<std::string()> text, Presets items) {
    Button* b = button(p, "", tip, nullptr);
    b->onClick = [b, items] { const SkRect r = b->winRect(); if (b->window()) openMenu(*b->window(), items(), {r.left(), r.bottom() + 2}); };
    sync([b, text] { b->setText(text() + " \u25BE"); });
  }
  void tabs(View* p, const char* device, const std::vector<std::pair<const char*, const char*>>& t) {
    View* r = p->add<View>();
    r->row().gap(4);
    for (auto& [k, name] : t) button(r, name, "", [d = &D, device, k = std::string(k)] { d->pickTab(device, k); })->setOn(D.tab(device) == k);
  }
  RangeDial* dial(View* row, const std::string& name, double lo, double hi, double step, double def, std::function<std::string(double)> show,
                  std::function<double()> get, std::function<void(double)> put, bool song = true) {
    auto* k = row->add<RangeDial>(name, lo, hi, step, show);
    k->def(def);
    k->onChange = [k, put](float t) { put(k->val(t)); };
    if (song) k->onEnd = [d = &D] { d->end(); };
    else k->onEnd = [d = &D] { d->pickTab("", ""); };
    sync([k, get] { if (!k->held()) k->to(get()); });
    return k;
  }
  static std::function<std::string(double)> unit(const char* f, const char* u) {
    return [f = std::string(f), u = std::string(u)](double v) { return fmt(f.c_str(), std::fabs(v) < 1e-9 ? 0 : v) + (u.empty() ? "" : " " + u); };
  }
  Label* note(View* p, const std::string& t) { Label* l = p->add<Label>(t, 1, Label::Mut); l->lines(4); return l; }
  void say(const std::string& s) { D.M().notify(s, 1); }
  frame::Json& kept(const char* list) {
    if (!D.fKept.find(list)) D.fKept.set(list, frame::Json::array());
    for (auto& [k, v] : D.fKept.o) if (k == list) return v;
    return D.fKept;
  }

  // ------------------------------------------------------------------------------------------- Audio Clip
  static bool isPre(const ClipJob& j, const Pre& p) {
    return j.st == p.st && j.ct == p.ct && j.fm == 0 && j.rev == p.rev && j.pol == p.pol && j.mono == p.mono && j.swap == p.swap;
  }
  static bool isOwn(const ClipJob& j, const frame::Json& o) {
    return j.st == o.getNum("st") && j.ct == o.getNum("ct") && j.fm == o.getNum("fm") && j.rev == (o.getNum("rev") != 0) && j.pol == (o.getNum("pol") != 0) &&
           j.mono == (o.getNum("mono") != 0) && j.swap == (o.getNum("swap") != 0);
  }
  void clip() {
    Card* c = card("Audio Clip");
    View* s = body(c, clipPicture(D), 300, 470);
    View* top = line(s, 8);
    ClipDock* d = &D;
    presets(top, [d] {
      const ClipJob& j = d->job();
      for (auto& p : kClip) if (isPre(j, p)) return std::string(p.name);
      if (const auto* L = d->fKept.find("clip")) for (auto& o : L->a) if (isOwn(j, o)) return o.get("n");
      return std::string("Custom");
    }, [d] {
      std::vector<ui::MenuItem> M;
      const ClipJob& j = d->job();
      for (auto& p : kClip)
        M.push_back(choice(p.name, isPre(j, p), [d, p] {
          d->cd({{"st", some(p.st)}, {"ct", some(p.ct)}, {"fm", Value()}, {"rev", p.rev ? B(true) : Value()}, {"pol", p.pol ? B(true) : Value()},
                 {"mono", p.mono ? B(true) : Value()}, {"swap", p.swap ? B(true) : Value()}}, "Clip preset");
        }));
      if (const auto* L = d->fKept.find("clip"))
        for (auto& o : L->a)
          M.push_back(choice(o.get("n"), isOwn(j, o), [d, o] {
            KeyEdits k;
            for (const char* q : {"st", "ct", "fm"}) k.push_back({q, some(o.getNum(q))});
            for (const char* q : {"rev", "pol", "mono", "swap"}) k.push_back({q, o.getNum(q) != 0 ? B(true) : Value()});
            d->cd(k, "Clip preset");
          }));
      M.push_back({"-"});
      M.push_back({"Save as preset\u2026", [d] {
        const ClipJob& j = d->job();
        Builder b(*d);
        frame::Json& L = b.kept("clip");
        frame::Json o = frame::Json::object();
        const std::string n = "My clip preset " + std::to_string(L.a.size() + 1);
        o.set("n", n).set("st", j.st).set("ct", j.ct).set("fm", j.fm).set("rev", j.rev ? 1 : 0).set("pol", j.pol ? 1 : 0).set("mono", j.mono ? 1 : 0).set("swap", j.swap ? 1 : 0);
        L.push(o);
        d->keep();
        b.say("Saved as \u201c" + n + "\u201d.");
        d->changed();
      }});
      return M;
    }, "Presets of the Audio Clip device (scroll steps through them)");
    tabs(top, "clip", {{"clip", "Clip"}, {"fades", "Fades"}, {"warp", "Warp"}, {"spread", "Spread"}});
    const std::string t = D.tab("clip");
    if (t == "fades") fades(s);
    else if (t == "warp") warp(s);
    else if (t == "spread") spread(s);
    else basics(s);
    auto* g = c->children().back()->add<Ends<GainFader>>();
    g->width(44).height(172).shrink(0);
    g->tip = "Clip gain: the level of this clip before any device (−24 to +24 dB). Double-click for 0 dB.";
    g->onChange = [d, g](float) { d->set({{"gain", N(std::round(g->db() * 10) / 10)}}, "Clip gain", true); };
    g->onEnd = [d] { d->end(); };
    sync([d, g] { if (!g->held()) g->setDb(std::clamp(d->job().gain, -24.0, 24.0)); });
  }

  void toggle(View* p, const char* text, const char* key, const char* tip, const char* label) {
    ClipDock* d = &D;
    Button* b = button(p, text, tip, [d, key, label] { d->cd({{key, on(d->val().get("cd").get(key)) ? Value() : B(true)}}, label); });
    sync([d, b, key] { b->setOn(on(d->val().get("cd").get(key))); });
  }
  void basics(View* s) {
    ClipDock* d = &D;
    View* r = line(s, 16);
    dial(r, "Transpose", -24, 24, 1, 0, unit("%+.0f", "st"), [d] { return d->job().st; }, [d](double v) { d->cd({{"st", some(v)}}, "Transpose", true); });
    dial(r, "Fine", -100, 100, 1, 0, unit("%+.0f", "ct"), [d] { return d->job().ct; }, [d](double v) { d->cd({{"ct", some(v)}}, "Fine tune", true); });
    dial(r, "Formant", -12, 12, .5, 0, unit("%+.1f", "st"), [d] { return d->job().fm; }, [d](double v) { d->cd({{"fm", some(v)}}, "Formant", true); })->tip =
        "Formant: moves the voice character up or down without changing the notes";
    s->add<Label>("Direction and channels", 1, Label::Lab, 600);
    View* b = line(s);
    toggle(b, "◀ Reverse", "rev", "Play the clip backwards (switch it off any time)", "Reverse");
    toggle(b, "Ø Polarity", "pol", "Flip the polarity (phase) of the clip", "Polarity");
    toggle(b, "Mono", "mono", "Sum the clip to mono", "Mono");
    toggle(b, "L⇄R Swap", "swap", "Swap the left and right channels", "Swap channels");
    button(b, "Normalize", "Set the gain so the loudest peak is at −1 dBFS", [d] { if (d->hooks().normalize) d->hooks().normalize({d->clipId()}); });
  }

  void fades(View* s) {
    ClipDock* d = &D;
    View* r = line(s, 16);
    const double half = std::max(.25, J.len / 2);
    auto beats = unit("%.2f", "beats");
    auto pct = [](double v) { return fmt("%.0f %%", v * 100); };
    dial(r, "Fade in", 0, half, 0, 0, beats, [d] { return d->job().fi; }, [d](double v) { d->set({{"fi", N(std::clamp(v, 0.0, d->job().len - d->job().fo))}}, "Fade", true); });
    dial(r, "In curve", -1, 1, 0, 0, pct, [d] { return d->job().fic; }, [d](double v) { d->set({{"fic", some(std::fabs(v) < .06 ? 0 : v)}}, "Fade curve", true); });
    dial(r, "Fade out", 0, half, 0, 0, beats, [d] { return d->job().fo; }, [d](double v) { d->set({{"fo", N(std::clamp(v, 0.0, d->job().len - d->job().fi))}}, "Fade", true); });
    dial(r, "Out curve", -1, 1, 0, 0, pct, [d] { return d->job().foc; }, [d](double v) { d->set({{"foc", some(std::fabs(v) < .06 ? 0 : v)}}, "Fade curve", true); });
    View* b = line(s, 5);
    for (int k = 0; k < 2; ++k) {
      const bool out = k == 1;
      b->add<Label>(out ? "Out" : "In", 1, Label::Lab, 600);
      const char* names[] = {"straight", "slow start", "fast start", "S-curve: slow start and slow end"};
      for (int q = 0; q < 4; ++q) {
        const double v = q == 1 ? -.5 : q == 2 ? .5 : 0;  // the exponent is 4^-v: below 0 the fade stays low first
        auto* x = b->add<ShapeButton>(q, out, [d, out, q, v] {
          d->set({{out ? "foc" : "fic", some(v)}, {out ? "fos" : "fis", q == 3 ? B(true) : Value()}}, "Fade shape");
        });
        x->tip = std::string(out ? "Fade out: " : "Fade in: ") + names[q];
        sync([d, x, out, q, v] {
          const ClipJob& j = d->job();
          const bool S = out ? j.fos : j.fis;
          x->setOn(q == 3 ? S : !S && (out ? j.foc : j.fic) == v);
        });
      }
      if (!out) b->add<View>()->width(6);
    }
    button(b, "No fades", "Take both fades away", [d] { d->set({{"fi", N(0)}, {"fo", N(0)}}, "Remove fades"); });
  }

  void warp(View* s) {
    ClipDock* d = &D;
    View* r = line(s);
    button(r, J.warp.on ? "Warp on" : "Warp off", "Stretch the clip to the song tempo with warp markers", [d] { if (d->hooks().warp) d->hooks().warp(d->clipId()); })->setOn(J.warp.on);
    if (!J.warp.on) { note(s, "Turn warp on to fit the clip to the song tempo, then move hits and markers on the clip."); return; }
    for (auto& [k, name] : std::vector<std::pair<std::string, std::string>>{{"", "Smooth"}, {"beats", "Beats"}, {"pitch", "Re-Pitch"}, {"cx", "Complex"}}) {
      Button* b = button(r, name, "Warp mode", [d, k = k] { if (d->hooks().warpMode) d->hooks().warpMode(d->clipId(), k); });
      sync([d, b, k = k] { b->setOn(d->job().warp.mode == k || (k.empty() && d->job().warp.mode == "smooth")); });
    }
    View* q = line(s, 10);
    Label* l = q->add<Label>("", 1, Label::Lab);
    sync([d, l] {
      const int m = std::max(0, (int)d->job().warp.pts.size() - 2);
      l->setText((d->sound() ? std::to_string(d->sound()->hits.size()) : "\u2026") + " hits   " + many(m, "marker"));
    });
    button(q, "Warp tool", "Warp tool: widen the clip in place and drag its hits", [d] { if (d->hooks().warpTool) d->hooks().warpTool(d->clipId()); })->cmd = "wz.tool";
    menuButton(q, "Pull the hits onto the grid", [] { return std::string("Quantize"); }, [d] {
      std::vector<ui::MenuItem> M;
      auto head = [&](const char* t) { ui::MenuItem m{t}; m.head = true; M.push_back(m); };
      auto it = [&](const char* n, double g, double a) { M.push_back({n, [d, g, a] { if (d->hooks().quantize) d->hooks().quantize(d->clipId(), g, a); }}); };
      head("Quantize: pull the hits onto the grid");
      it("1/4", 1, 1); it("1/8", .5, 1); it("1/16", .25, 1); it("1/32", .125, 1);
      M.push_back({"-"});
      head("Halfway (keeps some feel)");
      it("1/8 · 50%", .5, .5); it("1/16 · 50%", .25, .5);
      return M;
    });
    note(s, "In the picture: drag a yellow marker to move it (Shift = no snap), double-click to add one on the nearest hit, right-click a marker to remove it.");
  }

  double keptNum(const char* k, double def) { return D.fKept.getNum(k, def); }
  void spread(View* s) {
    ClipDock* d = &D;
    Label* l = note(s, "");
    sync([d, l] {
      l->setText(many((int)d->audioSelection().size(), "audio clip") + " selected. Spread gives each one a different gain or pitch: Random, or a ramp in time order.");
    });
    View* r = line(s, 16);
    auto own = [&](const char* name, const char* key, double hi, double step, double def, const char* f, const char* u) {
      dial(r, name, 0, hi, step, def, unit(f, u), [d, key, def] { return d->fKept.getNum(key, def); }, [d, key](double v) { d->fKept.set(key, v); }, false);
    };
    own("Gain ±", "spg", 12, .1, 3, "%.1f", "dB");
    own("Pitch ±", "sps", 12, 1, 0, "%.0f", "st");
    own("Fine ±", "spc", 50, 1, 10, "%.0f", "ct");
    View* b = line(s);
    for (auto& [name, mode] : std::vector<std::pair<const char*, int>>{{"Random", 0}, {"Ramp up", 1}, {"Ramp down", 2}, {"Reset", 3}}) {
      Button* x = button(b, name, "", [d, mode = mode] { Builder(*d).spreadNow(mode); });
      if (mode < 3) sync([d, x] { x->setEnabled(d->audioSelection().size() > 1); });
    }
  }
  void spreadNow(int mode) {
    const std::vector<std::string> L = D.audioSelection();
    if (L.empty()) return;
    static std::mt19937 rng{std::random_device{}()};
    std::uniform_real_distribution<double> R(-1, 1);
    const double g = keptNum("spg", 3), st = keptNum("sps", 0), ct = keptNum("spc", 10);
    const int n = (int)L.size();
    bool first = true;
    for (int i = 0; i < n; ++i) {
      const double u = mode == 0 ? R(rng) : n < 2 ? 0 : (mode == 1 ? -1 : 1) * (1 - 2.0 * i / (n - 1)), w = mode == 0 ? R(rng) : u;
      const Value v = D.M().clip(L[(size_t)i]);
      Value cd = v.get("cd");
      KeyEdits k;
      if (mode == 3 || g != 0) k.push_back({"gain", N(mode == 3 ? 0 : std::clamp(std::round(u * g * 10) / 10, -24.0, 24.0))});
      if (mode == 3 || st != 0) cd = with(cd, "st", some(mode == 3 ? 0 : std::round(u * st)));
      if (mode == 3 || ct != 0) cd = with(cd, "ct", some(mode == 3 ? 0 : std::round(w * ct)));
      if (cd.isObj()) k.push_back({"cd", cd});
      D.M().setClip(L[(size_t)i], k, "Spread", !first || n > 1);  // one undo step for all of them
      first = false;
    }
    D.end();
    say(mode == 3 ? "Gain and pitch reset on " + many(n, "clip") + "." : "Spread over " + many(n, "clip") + ".");
  }

  // ------------------------------------------------------------------------------------------- Pitch Editor
  static std::vector<rest::PeNote> found(ClipDock* d) { return rest::peNotes(d->val()); }
  static std::vector<int> picked(ClipDock* d, size_t n) {
    std::vector<int> L;
    for (int i : d->notes) if (i < (int)n) L.push_back(i);
    if (L.empty()) for (int i = 0; i < (int)n; ++i) L.push_back(i);
    return L;
  }
  static void eachNote(ClipDock* d, const char* label, bool live, const std::function<void(rest::PeNote&)>& f) {
    std::vector<rest::PeNote> n = found(d);
    for (int i : picked(d, n.size())) f(n[(size_t)i]);
    d->set({{"cd", rest::peWithNotes(d->val(), n).get("cd")}}, label, live);
  }
  struct Key { int root = 0; std::string scale = "chromatic"; unsigned mask = 0xFFF; bool own = false; };
  static Key keyOf(ClipDock* d) {
    Key k;
    if (d->hooks().key) d->hooks().key(k.root, k.scale);
    const Value pe = d->val().get("cd").get("pe");
    if (pe.get("key").isNum()) { k.root = (int)pe.get("key").num(); k.own = true; }
    if (pe.get("sc").isStr()) { k.scale = str(pe.get("sc")); k.own = true; }
    k.root = ((k.root % 12) + 12) % 12;
    k.scale = lower(k.scale);
    for (auto& s : pr::scales()) if (lower(s.name) == k.scale) k.mask = s.mask;
    return k;
  }
  static void toScale(ClipDock* d, rest::PeNote& n, double amt) {
    const Key k = keyOf(d);
    const double m = n.p + n.d;
    double best = std::round(m), off = 99;
    for (int i = -6; i <= 6; ++i) {
      const int q = (int)std::lround(m) + i;
      if (pr::inScale(q, k.root, k.mask) && std::fabs(q - m) < off) { off = std::fabs(q - m); best = q; }
    }
    n.d = std::round((best - n.p) * amt * 1000) / 1000;
  }
  static void find(ClipDock* d) {
    if (!d->hooks().work || !d->sound() || !d->sound()->used) { d->M().notify("Still reading the clip, try again in a moment.", 1); return; }
    auto b = d->sound()->used;
    const std::string id = d->clipId();
    const double t0 = d->job().offSec();
    d->M().notify("Finding the notes\u2026", 0);
    d->hooks().work([d, b, id, t0, alive = d->fAlive]() -> std::function<void()> {
      std::vector<float> m(b->frames(), 0.f);
      for (auto& c : b->ch) for (size_t i = 0; i < m.size(); ++i) m[i] += c[i] / (float)b->ch.size();
      std::vector<rest::PeNote> n = rest::peFind(m, b->sr);
      for (auto& q : n) { q.s += t0; q.e += t0; }
      return [d, n, id, alive] {
        if (!*alive) return;
        const Value v = d->M().clip(id);
        if (!v.isObj()) return;
        if (n.empty()) { d->M().notify("No sung or played notes found in this clip (the Pitch Editor works on one voice or instrument at a time)", 1); return; }
        d->notes.clear();
        d->M().setClip(id, {{"cd", rest::peWithFound(v, n).get("cd")}}, "Find the notes");
      };
    });
  }
  static void join(ClipDock* d) {
    std::vector<rest::PeNote> n = found(d);
    std::vector<int> L;
    for (int i : d->notes) if (i < (int)n.size()) L.push_back(i);
    std::sort(L.begin(), L.end(), [&](int a, int b) { return n[(size_t)a].s < n[(size_t)b].s; });
    if (L.size() < 2) { d->M().notify("Select two or more notes that follow each other, then Join.", 1); return; }
    std::set<int> gone;
    for (size_t i = L.size(); i-- > 1;) {
      auto &p = n[(size_t)L[i - 1]], &q = n[(size_t)L[i]];
      if (q.s - p.e > .15 || std::fabs(p.t - q.t) > .001 || std::fabs(p.k - q.k) > .001) continue;
      const double a = p.e - p.s, b = q.e - q.s, to = p.p + p.d;
      p.p = std::round((p.p * a + q.p * b) / std::max(1e-6, a + b) * 1000) / 1000;
      if (p.d != 0) p.d = std::round((to - p.p) * 1000) / 1000;
      p.e = q.e;
      p.pl.clear();
      gone.insert(L[i]);
    }
    if (gone.empty()) { d->M().notify("Those notes do not follow each other closely enough to join.", 1); return; }
    for (auto it = gone.rbegin(); it != gone.rend(); ++it) n.erase(n.begin() + *it);
    d->notes.clear();
    d->set({{"cd", rest::peWithNotes(d->val(), n).get("cd")}}, "Join notes");
  }
  void pitch() {
    ClipDock* d = &D;
    if (found(d).empty()) {
      Card* c = card("Pitch Editor");
      c->width(300);
      note(c, "Shows the notes of a voice or a solo instrument as blobs you can drag to retune, with drift, vibrato, formant and gain per note.")->lines(4);
      button(c, "Find the notes", "", [d] { find(d); });
      return;
    }
    Label* st;
    View* head;
    Card* c = card("Pitch Editor", &st, &head);
    sync([d, st] {
      const auto n = found(d);
      const int e = (int)std::count_if(n.begin(), n.end(), rest::peEdited);
      st->setText(many((int)n.size(), "note") + (e ? " · " + std::to_string(e) + " changed" : "") + (d->rendering() ? " · rendering\u2026" : ""));
    });
    head->add<View>()->grow(1);
    button(head, "On the clip", "Edit the notes right on the clip in the arrangement (Pitch tool)", [d] { if (d->hooks().pitchTool) d->hooks().pitchTool(d->clipId()); })->height(20);
    button(head, "\u2922", "Open the Pitch Editor in a large window", [d] { d->pitchWindow(!d->pitchWindowOpen()); })->height(20);
    View* s = body(c, pitchPicture(D), 440, 400);
    View* top = line(s, 8);
    presets(top, [d] { return d->notes.empty() ? std::string("For every note") : "For " + std::to_string(d->notes.size()) + " selected"; }, [d] {
      std::vector<ui::MenuItem> M;
      auto add = [&](const char* n, std::function<void(rest::PeNote&)> f) { M.push_back({n, [d, n, f] { eachNote(d, n, false, f); }}); };
      add("Natural", [](rest::PeNote& n) { n.d = n.dr = 0; n.vb = 1; });
      add("Gentle tune", [d](rest::PeNote& n) { toScale(d, n, .5); n.dr = .3; });
      add("Tight tune", [d](rest::PeNote& n) { toScale(d, n, 1); n.dr = .8; n.vb = .7; });
      add("Robot", [d](rest::PeNote& n) { toScale(d, n, 1); n.dr = 1; n.vb = 0; });
      add("Wide vibrato", [](rest::PeNote& n) { n.vb = 1.6; });
      add("Reset every note", [](rest::PeNote& n) { rest::PeNote q; q.s = n.s; q.e = n.e; q.p = n.p; n = q; });
      return M;
    }, "Presets for the picked notes, or every note");
    tabs(top, "pitch", {{"note", "Note"}, {"correct", "Correct"}});
    auto first = [d](auto get) { return [d, get] { const auto n = found(d); return n.empty() ? 0.0 : get(n[(size_t)picked(d, n.size())[0]]); }; };
    if (D.tab("pitch") == "note") {
      Label* l = note(s, "");
      sync([d, l] {
        l->setText((d->notes.empty() ? std::string("No note selected: the knobs change every note") : many((int)d->notes.size(), "note") + " selected") +
                   ". Drag a note up or down (Alt = free), double-click to split, drag on empty space to select.");
      });
      View* r = line(s, 8);
      dial(r, "Pitch", -12, 12, .01, 0, unit("%+.2f", "st"), first([](auto& n) { return n.d; }), [d](double v) { eachNote(d, "Retune notes", true, [v](auto& n) { n.d = std::fabs(v) < .02 ? 0 : v; }); });
      dial(r, "Drift", 0, 1, .01, 0, unit("%.2f", ""), first([](auto& n) { return n.dr; }), [d](double v) { eachNote(d, "Flatten drift", true, [v](auto& n) { n.dr = v; }); });
      dial(r, "Vibrato", 0, 2, .01, 1, unit("%.2f", ""), first([](auto& n) { return n.vb; }), [d](double v) { eachNote(d, "Vibrato", true, [v](auto& n) { n.vb = v; }); });
      dial(r, "Formant", -12, 12, .1, 0, unit("%+.1f", "st"), first([](auto& n) { return n.fm; }), [d](double v) { eachNote(d, "Note formant", true, [v](auto& n) { n.fm = v; }); });
      dial(r, "Gain", -24, 12, .1, 0, unit("%+.1f", "dB"), first([](auto& n) { return n.g; }), [d](double v) { eachNote(d, "Note gain", true, [v](auto& n) { n.g = v; }); });
      return;
    }
    View* r = line(s);
    auto setPe = [d](const char* k, Value v, const Key& now) {
      Value pe = objOf(d->val().get("cd").get("pe"));
      if (!pe.get("key").isNum()) pe = with(pe, "key", N(now.root));
      if (!pe.get("sc").isStr()) pe = with(pe, "sc", T(now.scale));
      d->cd({{"pe", with(pe, k, v)}}, "Key of the pitch snap");
    };
    r->add<Label>("Key", 1, Label::Lab);
    menuButton(r, "The key notes snap to", [d] { return std::string(kNotes[keyOf(d).root]); }, [d, setPe] {
      std::vector<ui::MenuItem> M;
      const Key k = keyOf(d);
      for (int i = 0; i < 12; ++i) M.push_back(choice(kNotes[i], i == k.root, [setPe, i, k] { setPe("key", N(i), k); }));
      return M;
    });
    r->add<Label>("Scale", 1, Label::Lab);
    menuButton(r, "The scale notes snap to", [d] { return keyOf(d).scale; }, [d, setPe] {
      std::vector<ui::MenuItem> M;
      const Key k = keyOf(d);
      for (auto& q : pr::scales()) { const std::string n = lower(q.name); M.push_back(choice(n, n == k.scale, [setPe, n, k] { setPe("sc", T(n), k); })); }
      return M;
    });
    Label* from = r->add<Label>("", 1, Label::Mut);
    sync([d, from] { from->setText(keyOf(d).own ? "" : "(from the note editor)"); });
    View* a = line(s, 10);
    dial(a, "Amount", 0, 1, .01, 1, unit("%.2f", ""), [d] { return d->fKept.getNum("peAmt", 1); }, [d](double v) { d->fKept.set("peAmt", v); }, false);
    View* b = a->add<View>();
    b->row().gap(6).wrap().width(300);
    button(b, "Snap to scale", "Moves each note to the nearest note of the key, by the Amount", [d] { const double q = d->fKept.getNum("peAmt", 1); eachNote(d, "Snap to the key", false, [d, q](auto& n) { toScale(d, n, q); }); });
    button(b, "Flatten drift", "Takes out the slow wandering of the pitch inside each note, by the Amount (vibrato stays)", [d] { const double q = d->fKept.getNum("peAmt", 1); eachNote(d, "Flatten drift", false, [q](auto& n) { n.dr = q; }); });
    button(b, "Join", "Joins the selected notes that follow each other", [d] { join(d); });
    button(b, "Reset", "The picked notes, or every note, as they were sung", [d] { eachNote(d, "Reset notes", false, [](auto& n) { rest::PeNote q; q.s = n.s; q.e = n.e; q.p = n.p; n = q; }); });
    button(b, "Find again", "Finds the notes again (after trimming the clip); edits stay on the notes they overlap", [d] { find(d); });
  }

  // ------------------------------------------------------------------------------------------- Repair
  static Value rep(ClipDock* d, const std::string& k) { return d->val().get("cd").get("sp").get("rp").get(k); }
  static void setRep(ClipDock* d, const std::string& k, Value v, const char* label, bool live = false) {
    const Value sp = d->val().get("cd").get("sp");
    d->cd({{"sp", with(sp, "rp", with(sp.get("rp"), k, std::move(v)))}}, label, live);
  }
  static double par(ClipDock* d, const std::string& k, const char* p, double def) { const Value v = rep(d, k).get("p").get(p); return v.isNum() ? v.num() : def; }
  static void setPar(ClipDock* d, const std::string& k, const char* p, Value v, const char* label, bool live = false) {
    const Value r = rep(d, k);
    setRep(d, k, with(r, "p", with(r.get("p"), p, std::move(v))), label, live);
  }
  void beforeAfter(View* p, const std::string& what, std::function<bool()> before, std::function<void(bool)> put) {
    View* r = p->add<View>();
    r->row().gap(2);
    Button* a = button(r, "Before", "Hear the clip without " + what, [put] { put(true); });
    Button* b = button(r, "After", "Hear the clip with " + what, [put] { put(false); });
    sync([a, b, before] { a->setOn(before()); b->setOn(!before()); });
  }
  void repair(const RepDev& R) {
    ClipDock* d = &D;
    const std::string k = R.key;
    const RepDev* rd = &R;
    Card* c = D.fRow->add<Card>(R.title);
    View* h = c->add<View>();
    h->row().alignItems(1).gap(6).height(20);
    auto isOn = [d, k] { const Value v = rep(d, k).get("on"); return !v.isBool() || v.boolean(); };
    auto* pw = h->add<dev::IconButton>(dev::IconButton::Power, [d, k, isOn] { setRep(d, k, with(rep(d, k), "on", B(!isOn())), "Repair device on / off"); }, "On / off");
    h->add<Label>(R.title, 2, Label::Ink, 600)->grow(1);
    h->add<dev::IconButton>(dev::IconButton::Close, [d, k] { setRep(d, k, Value(), "Remove a repair device"); }, std::string("Remove ") + R.title);
    View* s = body(c, repairPicture(D, k), 260, 380);
    sync([pw, c, isOn] { pw->on = isOn(); pw->lit = litPower(); c->dim = !isOn(); pw->invalidate(); c->invalidate(); });
    View* top = line(s, 8);
    auto is = [d, k, rd](const RepPre& p) {
      for (auto& [q, v] : p.p) {
        double def = 0;
        for (auto& x : rd->par) if (std::string(x.key) == q) def = x.def;
        if (par(d, k, q, def) != v) return false;
      }
      return true;
    };
    presets(top, [rd, is] { for (auto& p : rd->pre) if (is(p)) return std::string(p.name); return std::string("Custom"); }, [d, k, rd, is] {
      std::vector<ui::MenuItem> M;
      for (auto& p : rd->pre)
        M.push_back(choice(p.name, is(p), [d, k, &p] {
          const Value r = rep(d, k);
          Value q = r.get("p");  // a learned noise print stays
          for (auto& [n, v] : p.p) q = with(q, n, N(v));
          setRep(d, k, with(r, "p", q), "Repair preset");
        }));
      return M;
    }, std::string("Presets of ") + R.title);
    beforeAfter(top, "this device", [d, k] { return on(rep(d, k).get("ab")); }, [d, k](bool b) { setRep(d, k, with(rep(d, k), "ab", b ? N(1) : Value()), "Before / after"); });
    View* r = line(s, 14);
    for (auto& p : R.par)
      dial(r, p.name, p.lo, p.hi, p.step, p.def, unit(p.step < .1 ? "%.2f" : p.step < 1 ? "%.1f" : "%.0f", p.unit), [d, k, &p] { return par(d, k, p.key, p.def); },
           [d, k, &p](double v) { setPar(d, k, p.key, N(v), p.name, true); });
    View* b = line(s);
    if (k == "click") {
      Label* l = b->add<Label>("", 1, Label::Lab);
      sync([d, l] { l->setText("Clicks fixed  " + (d->clicks() ? std::to_string(d->clicks()->size()) : std::string("\u2026"))); });
    } else if (k == "hum") {
      for (auto& [f, name] : std::vector<std::pair<int, const char*>>{{0, "Auto"}, {50, "50 Hz"}, {60, "60 Hz"}}) {
        Button* x = button(b, name, "The mains frequency", [d, k, f = f] { setPar(d, k, "f", N(f), "Hum frequency"); });
        sync([d, k, x, f = f] { x->setOn((int)par(d, k, "f", 0) == f); });
      }
      Label* l = b->add<Label>("", 1, Label::Mut);
      sync([d, k, l] { l->setText(par(d, k, "f", 0) == 0 && d->measure() ? "Found " + std::to_string((int)d->measure()->hum) + " Hz" : ""); });
    } else if (k == "noise") {
      const bool has = rep(d, k).get("p").get("np").size() == 64;
      button(b, "Learn noise", "Learn the noise from your selection in the Spectrum window, or from the quietest part of the clip", [d] { learn(d); })->setOn(has);
      if (has) button(b, "Auto", "Forget the learned print and find the noise by itself", [d, k] {
        const Value q = rep(d, k);
        setRep(d, k, with(q, "p", with(with(q.get("p"), "np", Value()), "nps", Value())), "Forget the noise print");
      });
      Button* x = button(b, "Hear the noise only", "Hear only what De-noise takes away (switch off again to hear the clip)", [d, k] {
        setPar(d, k, "dl", par(d, k, "dl", 0) != 0 ? Value() : N(1), "Hear the noise only");
      });
      sync([d, k, x] { x->setOn(par(d, k, "dl", 0) != 0); });
      note(s, has ? "Noise print learned from " + (rep(d, k).get("p").get("nps").isStr() ? str(rep(d, k).get("p").get("nps")) : std::string("the clip")) + "."
                  : "Auto: the noise is the quietest level of every frequency in the clip.");
    }
    if (*R.note) note(s, R.note);
  }
  static void learned(ClipDock* d, const std::vector<float>& print, const char* from) {
    std::vector<Value> np;
    for (float v : print) np.push_back(N(std::round(v * 10) / 10));
    const Value r = rep(d, "noise");
    setRep(d, "noise", with(r, "p", with(with(r.get("p"), "np", fm::makeArr(std::move(np))), "nps", T(from))), "Learn noise");
    d->M().notify(std::string("Noise print learned from ") + from + ".", 1);
  }
  // the selection in the Spectrum window, or the quietest half second of the clip, becomes the noise print
  static void learn(ClipDock* d) {
    if (std::vector<float> p; spectral::editorNoisePrint(d->clipId(), p)) {
      if (p.empty()) d->M().notify("Select at least a twentieth of a second of noise.", 1);
      else learned(d, p, "your selection");
      return;
    }
    const ClipMeasure* m = d->measure();
    if (!m || !d->sound() || !d->sound()->used) { d->M().notify("Still listening to the clip, try again in a moment.", 1); return; }
    const double cell = m->seconds / ClipMeasure::kT;
    const int w = std::clamp((int)std::lround(.5 / std::max(1e-6, cell)), 1, ClipMeasure::kT);
    double best = 1e30;
    int at = 0;
    for (int i = 0; i + w <= ClipMeasure::kT; ++i) {
      double s = 0;
      for (int j = i * ClipMeasure::kB; j < (i + w) * ClipMeasure::kB; ++j) s += std::pow(10, m->level[(size_t)j] / 10);
      if (s < best) { best = s; at = i; }
    }
    const Buf& u = *d->sound()->used;
    const Buf q = u.slice((size_t)(at * cell * u.sr), (size_t)std::max(4096.0, w * cell * u.sr));
    learned(d, spectral::learnNoise(q.ch, q.sr), "the quietest part");
  }
  void spectrum() {
    ClipDock* d = &D;
    Label* st;
    Card* c = card("Spectral", &st);
    sync([d, st] { st->setText(many((int)d->val().get("cd").get("sp").get("edits").size(), "edit")); });
    View* s = body(c, repairPicture(D, "spec"), 260, 330);
    auto sp = [d] { return d->val().get("cd").get("sp"); };
    beforeAfter(line(s), "the spectral edits", [sp] { return on(sp().get("eab")); }, [d, sp](bool b) { d->cd({{"sp", with(sp(), "eab", b ? B(true) : Value())}}, "Before / after"); });
    View* r = line(s);
    button(r, "Open spectral editor", "See the clip’s frequencies and paint sounds out", [d] { if (d->hooks().spectral) d->hooks().spectral(d->clipId()); })->setOn(true);
    button(r, "Clear edits", "", [d, sp] { d->cd({{"sp", with(sp(), "edits", Value())}}, "Clear the spectral edits"); });
    note(s, "Paint out a cough, a chair squeak or a phone ring: select it in the picture of the frequencies, then Heal, Attenuate or Erase. Every edit stays a shape you can switch off, move or delete.");
  }
  void repairTile() {
    ClipDock* d = &D;
    Card* c = card("Repair");
    c->width(150).gap(4);
    for (auto& R : repairDevs()) {
      if (rep(d, R.key).isObj()) continue;
      button(c, std::string("＋ ") + R.title, R.note, [d, R = &R] {
        Value p = fm::emptyObj();
        for (auto& [n, v] : R->pre[0].p) p = with(p, n, N(v));
        setRep(d, R->key, with(with(fm::emptyObj(), "on", B(true)), "p", p), "Add a repair device");
      })->height(23);
    }
    button(c, "Spectral editor", "See the clip’s frequencies and paint sounds out", [d] { if (d->hooks().spectral) d->hooks().spectral(d->clipId()); })->height(23);
  }

  // ------------------------------------------------------------------------------------------- Clip FX
  static std::string fxName(const std::string& type) {
    for (auto& [t, n] : fxTypes()) if (t == type) return n;
    const dev::DeviceDef* D = dev::Catalog::get().fx(type);
    return D ? D->name : type;
  }
  static void setFx(ClipDock* d, const std::vector<FxSpec>& fx, const char* label, bool live = false) { d->cd({{"fx", fx.empty() ? Value() : fxValue(fx)}}, label, live); }
  // the clip without the beats Ring out added
  static KeyEdits unring(ClipDock* d, Value cd) {
    KeyEdits k;
    if (d->job().ring > 0) { k.push_back({"len", N(std::max(.25, d->job().len - d->job().ring))}); cd = with(cd, "ring", Value()); }
    k.push_back({"cd", cd});
    return k;
  }
  static void chain(ClipDock* d, std::vector<FxSpec> fx, double tail, const std::string& name, const char* label) {
    for (FxSpec& f : fx) f.id = fm::edits::newId();
    Value cd = with(with(with(d->val().get("cd"), "fx", fx.empty() ? Value() : fxValue(fx)), "tail", some(tail)), "fxPre", name.empty() ? Value() : T(name));
    d->set(unring(d, cd), label);
  }
  static std::vector<ui::MenuItem> addMenu(ClipDock* d) {
    return clipFxMenu([d](const std::string& t) { auto c = d->job().fx; c.push_back(makeFx(t)); setFx(d, c, "Add Clip FX"); });
  }
  void addButton(View* p) {
    ClipDock* d = &D;
    Button* b = button(p, "＋ Add effect", "What you add goes onto this clip only", nullptr);
    b->onClick = [d, b] { const SkRect r = b->winRect(); if (b->window()) openMenu(*b->window(), addMenu(d), {r.left(), r.bottom() + 2}); };
  }
  void effects() {
    ClipDock* d = &D;
    Label* st;
    Card* c = card("Clip FX", &st);
    st->setText(D.val().get("cdu").isObj() ? "committed" : J.fx.empty() ? "" : many((int)J.fx.size(), "effect"));
    auto list = std::make_unique<ScrollView>();
    View* L = list->content();
    L->gap(4).padding(6);
    if (J.fx.empty()) L->add<Label>("No effects yet.", 1, Label::Mut);
    for (size_t i = 0; i < J.fx.size(); ++i) {
      View* r = L->add<View>();
      r->row().alignItems(1).gap(3).height(24);
      auto edit = [d, i](const char* label, std::function<void(std::vector<FxSpec>&)> f) {
        return [d, i, label, f] { auto x = d->job().fx; if (i < x.size()) { f(x); setFx(d, x, label); } };
      };
      auto* pw = r->add<dev::IconButton>(dev::IconButton::Power, edit("Clip FX on / off", [i](auto& x) { x[i].on = !x[i].on; }), "On / off");
      sync([d, pw, i] { if (i < d->job().fx.size()) { pw->on = d->job().fx[i].on; pw->lit = litPower(); pw->invalidate(); } });
      r->add<Label>(fxName(J.fx[i].type), 1, Label::Ink)->grow(1);
      auto small = [&](const char* t, const char* tip, std::function<void()> run) { Button* b = r->add<Button>(t, std::move(run)); b->height(20); b->tip = tip; return b; };
      small("↑", "Earlier in the chain", edit("Move Clip FX", [i](auto& x) { if (i) std::swap(x[i], x[i - 1]); }))->setEnabled(i > 0);
      small("↓", "Later in the chain", edit("Move Clip FX", [i](auto& x) { if (i + 1 < x.size()) std::swap(x[i], x[i + 1]); }))->setEnabled(i + 1 < J.fx.size());
      small("✕", "Remove", edit("Remove Clip FX", [i](auto& x) { x.erase(x.begin() + (long)i); }));
    }
    addButton(L);
    View* s = body(c, std::move(list), 260, 350);
    View* top = line(s, 8);
    auto types = [](const std::vector<FxSpec>& f) { std::string t; for (auto& x : f) t += x.type + ","; return t; };
    auto preset = [](const FxPre& p) {
      std::vector<FxSpec> f;
      for (auto& [t, q] : p.fx) { FxSpec x = makeFx(t); for (auto& [k, v] : q) x.p = with(x.p, k, v); f.push_back(x); }
      return f;
    };
    auto own = [](const frame::Json& o) {
      ClipJob j;
      Value v;
      std::string e;
      if (fm::json::read("{\"cd\":{\"fx\":" + (o.find("fx") ? o.find("fx")->dump() : "[]") + "}}", v, e)) j = parseClip(v, 120);
      return j.fx;
    };
    auto name = [d, types, preset, own]() -> std::string {
      if (d->job().fx.empty()) return "Clean";
      const std::string n = str(d->val().get("cd").get("fxPre")), t = types(d->job().fx);
      for (auto& p : fxPresets()) if (n == p.name && types(preset(p)) == t) return n;
      if (const auto* L = d->fKept.find("fx")) for (auto& o : L->a) if (o.get("n") == n && types(own(o)) == t) return n;
      return "Custom";
    };
    presets(top, name, [d, name, preset, own] {
      std::vector<ui::MenuItem> M;
      const std::string now = name();
      for (auto& p : fxPresets()) M.push_back(choice(p.name, now == p.name, [d, preset, &p] { chain(d, preset(p), p.tail, p.name, "Clip FX preset"); }));
      if (const auto* L = d->fKept.find("fx")) for (auto& o : L->a) M.push_back(choice(o.get("n"), now == o.get("n"), [d, own, o] { chain(d, own(o), o.getNum("tail"), o.get("n"), "Clip FX preset"); }));
      M.push_back({"-"});
      ui::MenuItem s{"Save as preset\u2026", [d] {
        Builder b(*d);
        frame::Json& L = b.kept("fx");
        frame::Json o = frame::Json::object();
        const std::string n = "My clip FX " + std::to_string(L.a.size() + 1);
        o.set("n", n).set("fx", frame::Json::parse(fm::json::toText(fxValue(d->job().fx)))).set("tail", d->job().tail);
        L.push(o);
        d->keep();
        b.say("Saved as \u201c" + n + "\u201d.");
      }};
      s.disabled = d->job().fx.empty();
      M.push_back(s);
      return M;
    }, "Chains of clip effects");
    View* r = line(s);
    addButton(r);
    button(r, "Clear", "Take every effect off this clip", [d] { d->set(unring(d, with(d->val().get("cd"), "fx", Value())), "Clear Clip FX"); })->setEnabled(!J.fx.empty());
    note(s, "Effects here belong to this clip only. They are rendered once into the clip, so they cost nothing while the song plays. Tail, Commit and Copy chain are on the Clip out tile.");
  }
  // the device itself, as on a track
  void effect(size_t i) {
    ClipDock* d = &D;
    const std::string id = J.fx[i].id;
    for (const dev::DeviceState& s : fxStates({J.fx[i]})) {
      const dev::DeviceDef* def = dev::Catalog::get().fx(s.type);
      if (!def) continue;
      dev::DevicePanel* p = D.fRow->add<dev::DevicePanel>(*def, s, &D.fFxHost);
      D.fSyncs.push_back([d, p, id] {
        if (d->fFxOwn == id) return;  // the panel that asked shows it already
        for (auto& f : d->job().fx) if (f.id == id) for (auto& s : fxStates({f})) p->setState(s);
      });
    }
  }

  // ------------------------------------------------------------------------------------------- Gain Line
  static void setLine(ClipDock* d, const std::vector<GainPt>& g, const char* label) { d->cd({{"gl", g.empty() ? Value() : gainLineValue(g)}}, label); }
  void gain() {
    ClipDock* d = &D;
    Label* st;
    Card* c = card("Gain Line", &st);
    sync([d, st] { st->setText(d->job().gl.empty() ? "" : many((int)d->job().gl.size(), "dot")); });
    View* s = body(c, gainPicture(D), 260, 350);
    View* top = line(s, 8);
    presets(top, [d] { return std::string(d->job().gl.empty() ? "Flat" : "Custom"); }, [d] {
      std::vector<ui::MenuItem> M;
      for (int i = 0; i < 6; ++i)
        M.push_back({kGain[i], [d, i] { setLine(d, gainPreset(i, d->job().off, d->job().len, d->val().get("start").num()), "Gain line preset"); }});
      if (const auto* L = d->fKept.find("gl"))
        for (auto& o : L->a)
          M.push_back({o.get("n"), [d, o] {
            std::vector<GainPt> g;
            if (const auto* p = o.find("p")) for (auto& q : p->a) g.push_back({d->job().off + q.getNum("u") * d->job().len, q.getNum("v"), q.getNum("c")});
            setLine(d, g, "Gain line preset");
          }});
      M.push_back({"-"});
      M.push_back({"Save as preset\u2026", [d] {
        Builder b(*d);
        frame::Json& L = b.kept("gl");
        frame::Json o = frame::Json::object(), p = frame::Json::array();
        const std::string n = "My gain line " + std::to_string(L.a.size() + 1);
        for (auto& q : d->job().gl) { frame::Json x = frame::Json::object(); x.set("u", (q.x - d->job().off) / d->job().len).set("v", q.v).set("c", q.c); p.push(x); }
        o.set("n", n).set("p", p);
        L.push(o);
        d->keep();
        b.say("Saved as \u201c" + n + "\u201d.");
      }});
      return M;
    }, "Gain line presets");
    tabs(top, "gain", {{"line", "Line"}, {"phr", "Phrases"}});
    View* r = line(s);
    if (D.tab("gain") == "line") {
      Button* on = button(r, "Draw on clips", "Draw and move the gain line right on the clips in the arrangement", [d] { d->fx().setDrawing(!d->fx().drawing()); });
      sync([d, on] { on->setOn(d->fx().drawing()); });
      Button* a = button(r, "Reset", "A flat line", [d] { setLine(d, {}, "Clear gain line"); });
      Button* b = button(r, "Copy to selected clips", "The other selected audio clips get the same line", [d] {
        const auto L = d->audioSelection();
        int n = 0;
        for (auto& id : L) {
          if (id == d->clipId()) continue;
          const Value v = d->M().clip(id);
          std::vector<GainPt> g = d->job().gl;
          for (auto& p : g) p.x = v.get("off").num() + (p.x - d->job().off) / d->job().len * v.get("len").num();
          setCd(d->M(), id, {{"gl", gainLineValue(g)}}, "Copy the gain line", true);
          ++n;
        }
        d->end();
        d->M().notify("Gain line copied to " + many(n, "clip") + ".", 1);
      });
      sync([d, a, b] { a->setEnabled(!d->job().gl.empty()); b->setEnabled(!d->job().gl.empty() && d->audioSelection().size() > 1); });
      note(s, "Click the line to add a dot, drag to move it, drag on empty space to draw. Double-click removes a dot, Shift-drag bends the line. It shapes the clip’s level before the track’s devices.");
      return;
    }
    const bool fix = D.fKept.getNum("phFix", 0) != 0;
    button(r, "Match the loudest", "", [d] { d->fKept.set("phFix", 0); d->pickTab("gain", "phr"); })->setOn(!fix);
    button(r, "Target level", "", [d] { d->fKept.set("phFix", 1); d->pickTab("gain", "phr"); })->setOn(fix);
    View* k = line(s, 14);
    auto own = [&](const char* name, const char* key, double lo, double hi, double step, double def, const char* f, const char* u) {
      dial(k, name, lo, hi, step, def, unit(f, u), [d, key, def] { return d->fKept.getNum(key, def); }, [d, key](double v) { d->fKept.set(key, v); }, false);
    };
    if (fix) own("Target", "phDb", -24, 0, .5, -6, "%.1f", "dB");
    own("Strength", "phAmt", 0, 100, 1, 100, "%.0f", "%");
    own("Pause", "phGap", .125, 2, .125, .5, "%.2f", "beats");
    button(line(s), "Even out phrases", "Finds the phrases (sound between pauses) and sets dots so each phrase gets the same level", [d] {
      const int n = phrases(d);
      d->M().notify(n ? "Evened out " + many(n, "phrase") + "." : "No phrases found in this clip.", 1);
    });
  }
  // sound between pauses = a phrase; each gets dots that bring it to the same level
  static int phrases(ClipDock* d) {
    if (!d->sound() || !d->sound()->used) return 0;
    const Buf& b = *d->sound()->used;
    const ClipJob& j = d->job();
    const size_t step = std::max<size_t>(1, (size_t)(b.sr * .005));
    const double perBeat = j.spbHere() * b.sr / (double)step;
    auto beat = [&](double i) { return j.beatsAt(i * (double)step / b.sr); };
    std::vector<double> amp;
    double top = 0;
    for (size_t i = 0; i < b.frames(); i += step) {
      float m = 0;
      for (auto& c : b.ch) for (size_t k = i; k < std::min(b.frames(), i + step); ++k) m = std::max(m, std::fabs(c[k]));
      amp.push_back(m);
      top = std::max(top, (double)m);
    }
    if (top < 1e-5) return 0;
    const double th = std::max(top * std::pow(10, -1.5), std::pow(10, -54 / 20.0));
    const long gap = std::max(1L, std::lround(d->fKept.getNum("phGap", .5) * perBeat)), least = std::max(1L, std::lround(.125 * perBeat));
    struct Ph { long a, b; double db; };
    std::vector<Ph> P;
    long s = -1, last = -1000000000;
    auto close = [&] { if (s >= 0 && last - s >= least) P.push_back({s, last, 0}); };
    for (long i = 0; i < (long)amp.size(); ++i) {
      if (amp[(size_t)i] < th) continue;
      if (s < 0 || i - last > gap) { close(); s = i; }
      last = i;
    }
    close();
    if (P.empty()) return 0;
    double loud = -200;
    for (Ph& p : P) {
      std::vector<double> v(amp.begin() + p.a, amp.begin() + p.b + 1);
      std::sort(v.begin(), v.end());
      p.db = 20 * std::log10(std::max(1e-6, v[(size_t)(v.size() * .9)]));
      loud = std::max(loud, p.db);
    }
    const double to = d->fKept.getNum("phFix", 0) != 0 ? d->fKept.getNum("phDb", -6) : loud, amt = d->fKept.getNum("phAmt", 100) / 100, r = std::min(.0625, .5 / perBeat);
    std::vector<GainPt> g;
    for (const Ph& p : P) {
      const double v = std::round(std::clamp((to - p.db) * amt, -24.0, 12.0) * 10) / 10;
      g.push_back({std::max(j.off, j.off + beat((double)p.a) - r), v, 0});
      g.push_back({std::min(j.off + j.len, j.off + beat((double)p.b + 1)), v, 0});
    }
    setLine(d, g, "Even out phrases");
    return (int)P.size();
  }

  // ------------------------------------------------------------------------------------------- Slice & Rearrange
  static void setSl(ClipDock* d, const char* label, bool live, const std::function<void(SliceSet&)>& f) {
    SliceSet s = d->job().sl;
    s.p = pads(*d);
    f(s);
    d->cd({{"sl", sliceValue(s)}}, label, live);
  }
  void slices() {
    ClipDock* d = &D;
    Card* c = card("Slice & Rearrange");
    if (!J.sl.on) {
      c->width(300);
      const bool was = D.val().get("cd").get("sl").isObj();
      note(c, "Cut this clip into slices, then drag them into a new order, reverse, stutter, mute or re-pitch each one.");
      button(c, was ? "Switch on" : "Slice it", "Cut the clip at its hits into pads you can reorder, reverse, repeat and re-pitch", [d, was] {
        SliceSet s = d->job().sl;
        if (!was) { s = SliceSet(); s.gr = .5; s.n = 8; s.amt = .5; }
        s.on = true;
        d->slot = 0;
        d->cd({{"sl", sliceValue(s)}}, "Slice");
      });
      return;
    }
    View* s = body(c, slicePicture(D), 620, 400);
    View* top = line(s, 8);
    auto name = [d] {
      const auto p = pads(*d);
      for (int i = 0; i < 6; ++i) if (samePads(p, slicePreset(i, (int)p.size()))) return std::string(kSlice[i]);
      return std::string("Custom");
    };
    presets(top, name, [d, name] {
      std::vector<ui::MenuItem> M;
      const std::string now = name();
      for (int i = 0; i < 6; ++i) M.push_back(choice(kSlice[i], now == kSlice[i], [d, i] { setSl(d, "Slice preset", false, [i](SliceSet& s) { s.p = slicePreset(i, (int)s.p.size()); }); }));
      return M;
    }, "Orders to start from");
    tabs(top, "slice", {{"slices", "Slices"}, {"pad", "Pad"}, {"rnd", "Random"}});
    const std::string t = D.tab("slice");
    auto reset = [d] { setSl(d, "Reset slices", false, [](SliceSet& s) { s.p.clear(); }); };
    if (t == "slices") {
      View* r = line(s);
      r->add<Label>("Cut at", 1, Label::Lab);
      auto by = [&](const char* k, const char* text, const char* tip) {
        button(r, text, tip, [d, k = std::string(k)] { setSl(d, "Slice by", false, [k](SliceSet& s) { if (k == "equal" && s.by != "equal") s.n = 8; if (k != s.by) s.by = k; }); })->setOn(J.sl.by == k);
      };
      by("hits", "Hits", "At the clip’s hits");
      by("grid", "Grid", "On the beat grid");
      by("equal", "Equal parts", "In equal parts");
      by("bars", "Bars", "Every few bars");
      if (J.sl.by == "grid") {
        static const std::vector<std::pair<double, const char*>> G = {{.25, "1/16"}, {.5, "1/8"}, {1, "1/4"}, {2, "1/2"}, {4, "1 bar"}};
        menuButton(r, "Grid size", [d] { for (auto& [v, n] : G) if (v == d->job().sl.gr) return std::string(n); return fmt("%g beats", d->job().sl.gr); }, [d] {
          std::vector<ui::MenuItem> M;
          for (auto& [v, n] : G) M.push_back(choice(n, v == d->job().sl.gr, [d, v = v] { setSl(d, "Slice grid", false, [v](SliceSet& s) { s.gr = v; }); }));
          return M;
        });
      } else if (J.sl.by != "hits") {
        const bool eq = J.sl.by == "equal";
        menuButton(r, eq ? "How many parts" : "Bars per slice", [d] { return std::to_string(d->job().sl.n); }, [d, eq] {
          std::vector<ui::MenuItem> M;
          for (int v : eq ? std::vector<int>{2, 3, 4, 6, 8, 12, 16, 24, 32} : std::vector<int>{1, 2, 4})
            M.push_back(choice(std::to_string(v), v == d->job().sl.n, [d, v] { setSl(d, "Slice count", false, [v](SliceSet& s) { s.n = v; }); }));
          return M;
        });
      }
      Label* l = note(s, "");
      sync([d, l] {
        l->setText(many((int)d->cuts().size(), "slice") + (d->job().sl.by == "hits" && !d->sound() ? " (finding the hits\u2026)" : "") + ". Drag pads to change the order; click a pad to hear it and edit it in Pad.");
      });
      View* b = line(s);
      button(b, "Reset order and edits", "", reset);
      button(b, "To drum pads", "A drum track with one pad per slice and a clip that plays your order", [d] { d->fx().toDrumPads(d->clipId()); });
      button(b, "To Sampler\u2026", "Open the Slice window: to drum pads or to the Sampler", [d] { if (d->hooks().slicer) d->hooks().slicer(d->clipId()); });
      button(b, "Switch off", "Hear the clip as it was (your slices are kept)", [d] { setSl(d, "Slices off", false, [](SliceSet& s) { s.on = false; }); });
      return;
    }
    if (t == "pad") {
      Label* l = note(s, "");
      auto pad = [d] { const auto p = pads(*d); return p.empty() ? SlicePad() : p[(size_t)std::clamp(d->slot, 0, (int)p.size() - 1)]; };
      auto edit = [d](const char* label, bool live, std::function<void(SlicePad&)> f) {
        setSl(d, label, live, [d, f](SliceSet& s) { if (d->slot >= 0 && d->slot < (int)s.p.size()) f(s.p[(size_t)d->slot]); });
      };
      sync([d, l, pad] { l->setText("Pad " + std::to_string(d->slot + 1) + ": slice " + std::to_string(pad().i + 1) + " of " + std::to_string(d->cuts().size())); });
      View* r = line(s, 14);
      dial(r, "Pitch", -24, 24, 1, 0, unit("%+.0f", "st"), [pad] { return pad().st; }, [edit](double v) { edit("Slice pitch", true, [v](SlicePad& p) { p.st = v; }); });
      dial(r, "Gain", -24, 12, .5, 0, unit("%+.1f", "dB"), [pad] { return pad().g; }, [edit](double v) { edit("Slice gain", true, [v](SlicePad& p) { p.g = v; }); });
      View* b = line(s);
      Button* rv = button(b, "Reverse", "Play this slice backwards", [edit] { edit("Reverse a slice", false, [](SlicePad& p) { p.r = !p.r; }); });
      sync([rv, pad] { rv->setOn(pad().r); });
      for (int n : {1, 2, 4}) {
        Button* x = button(b, "x" + std::to_string(n), n == 1 ? "Play once" : n == 2 ? "Stutter: the first half twice" : "Stutter: the first quarter four times", [edit, n] { edit("Stutter", false, [n](SlicePad& p) { p.x = n; }); });
        sync([x, n, pad] { x->setOn(std::max(1, pad().x) == n); });
      }
      Button* m = button(b, "Mute", "Silence this pad", [edit] { edit("Mute a slice", false, [](SlicePad& p) { p.m = !p.m; }); });
      sync([m, pad] { m->setOn(pad().m); });
      button(b, "Reset pad", "", [edit] { edit("Reset a pad", false, [](SlicePad& p) { SlicePad q; q.i = p.i; p = q; }); });
      return;
    }
    View* r = line(s, 14);
    dial(r, "Amount", 0, 1, .01, .5, [](double v) { return fmt("%.0f %%", v * 100); }, [d] { return d->job().sl.amt; }, [d](double v) { setSl(d, "Random amount", true, [v](SliceSet& s) { s.amt = v; }); });
    r->add<Label>("Seed", 1, Label::Lab);
    auto* f = r->add<NumberField>(J.sl.seed, 1, 99999, "", 0);
    f->width(76);
    f->step = 1;
    f->tip = "Same seed, same result";
    f->onChange = [d](double v) { setSl(d, "Seed", false, [v](SliceSet& s) { s.seed = std::clamp((int)std::lround(v), 1, 99999); }); };
    sync([d, f] { if (!f->editing()) f->setValue(d->job().sl.seed); });
    View* b = line(s);
    button(b, "Shuffle", "A new order (Amount = how many pads move)", [d] { setSl(d, "Shuffle slices", false, [](SliceSet& s) { randomPads(s, false); }); });
    button(b, "Randomize", "New order plus reverses, stutters, octaves and mutes", [d] { setSl(d, "Randomize slices", false, [](SliceSet& s) { randomPads(s, true); }); });
    button(b, "Reset", "", reset);
    note(s, "Each press uses the seed, then moves it on by one. Type a seed to get a result back.");
  }

  // ------------------------------------------------------------------------------------------- Clip out
  void out() {
    ClipDock* d = &D;
    Card* c = card("Clip out");
    c->width(214).gap(4);
    auto* lamp = c->add<RenderLamp>(D);
    sync([lamp] { lamp->sync(); });
    View* r = line(c, 8);
    dial(r, "Tail", 0, 16, .25, 0, unit("%.2f", "beats"), [d] { return d->job().tail; }, [d](double v) {
      const ClipJob& j = d->job();
      Value cd = with(d->val().get("cd"), "tail", some(v));
      KeyEdits k;
      if (j.ring > 0) { k.push_back({"len", N(std::max(.25, j.len - j.ring + v))}); cd = with(cd, "ring", some(v)); }
      k.push_back({"cd", cd});
      d->set(k, "Clip FX tail", true);
    });
    Button* ring = button(r, "Ring out", "Make the clip longer by the tail so delays and reverbs ring out past the end", [d] {
      const ClipJob& j = d->job();
      if (j.ring > 0) d->set(unring(d, d->val().get("cd")), "Ring out off");
      else if (j.tail > 0) d->set({{"len", N(j.len + j.tail)}, {"cd", with(d->val().get("cd"), "ring", N(j.tail))}}, "Ring out");
    });
    sync([d, ring] { ring->setOn(d->job().ring > 0); ring->setEnabled(d->job().ring > 0 || d->job().tail > 0); });
    View* a = line(c, 4);
    const bool done = D.val().get("cdu").isObj();
    Button* co = button(a, done ? "Uncommit" : "Commit", done ? "Back to the original audio with all clip devices" : "Bake every clip device into new audio. Everything is kept, so Uncommit can bring it back.", [d, done] {
      if (done) uncommit(d->M(), d->clipId());
      else if (commit(d->M(), d->clipId(), d->fx().dir())) d->M().notify("Committed. Uncommit brings the original back.", 1);
      else d->M().notify("Nothing to commit on this clip.", 1);
    });
    co->setOn(done);
    co->height(21);
    Button* cp = button(a, "Copy chain", "Copy this clip’s Clip FX chain", [d] { copyChain(d->M(), d->clipId()); d->M().notify("Clip FX chain copied.", 1); d->changed(); });
    cp->height(21);
    View* b = line(c, 4);
    Button* pa = button(b, "Paste chain", "", [d] { pasteChain(d->M(), {d->clipId()}); });
    pa->height(21);
    Button* to = button(b, "", "Give the other selected audio clips the same chain", [d] {
      const auto L = d->audioSelection();
      int n = 0;
      for (auto& id : L) {
        if (id == d->clipId()) continue;
        auto f = d->job().fx;
        for (auto& x : f) x.id = fm::edits::newId();
        setCd(d->M(), id, {{"fx", fxValue(f)}, {"tail", some(d->job().tail)}}, "Copy Clip FX", true);
        ++n;
      }
      d->end();
      d->M().notify("Clip FX copied to " + many(n, "clip") + ".", 1);
    });
    to->height(21);
    sync([d, done, co, cp, pa, to] {
      const int n = std::max(0, (int)d->audioSelection().size() - 1);
      co->setEnabled(done || needsRenderNow(d));
      cp->setEnabled(!d->job().fx.empty());
      pa->setEnabled(hasChain());
      to->setText("To " + std::to_string(n) + " sel.");
      to->setEnabled(n > 0 && !d->job().fx.empty());
    });
    Button* t = button(c, "", "Go on to the track’s devices", [d] { if (d->hooks().track) d->hooks().track(); });
    t->height(22);
    sync([d, t] { t->setText("→ Track devices · " + std::to_string(d->hooks().trackFx ? d->hooks().trackFx(d->clipId()) : 0)); });
  }
  static bool needsRenderNow(ClipDock* d) { const auto* s = d->fx().cache().state(d->clipId()); return s && !s->key.empty(); }
};

// ================================================================================================= the row

ClipDock::ClipDock(std::shared_ptr<ClipFx> fx, ClipDockHooks h) : fFx(std::move(fx)), fH(std::move(h)) {
  clips = true;
  fRow = add<Box>();
  fRow->row().alignItems(0).padding(6, dev::DeviceChain::kSide).shrink(0).alignSelf(0);
  fFx->onChanged = [this] { changed(); };
  fFxHost.remove = [this](const std::string& id) {
    auto c = fJob.fx;
    c.erase(std::remove_if(c.begin(), c.end(), [&](const FxSpec& f) { return f.id == id; }), c.end());
    cd({{"fx", c.empty() ? Value() : fxValue(c)}}, "Remove Clip FX");
  };
  fFxHost.changed = [this](const dev::DeviceState& s, const std::string& key) {
    auto c = fJob.fx;
    if (!putFxState(c, s)) return;
    const bool live = key != "on" && key != "preset" && key.rfind("c:", 0) != 0;
    if (!live) endFx();
    fFxOwn = s.id;
    cd({{"fx", fxValue(c)}}, key == "on" ? "Clip FX on / off" : "Clip FX", live);
    fFxOwn.clear();
    if (live) { fFxEnd = now() + 0.4; wakeAt(fFxEnd); }
  };
}
void ClipDock::endFx() { if (fFxEnd >= 0) { fFxEnd = -1; end(); } }
void ClipDock::wake(double t) {  // a dial of a Clip FX device rests: its moves were one undo step
  if (fFxEnd < 0) return;
  if (t < fFxEnd - 1e-6) wakeAt(fFxEnd);
  else endFx();
}
ClipDock::~ClipDock() {
  endFx();
  *fAlive = false;
  pitchWindow(false);
  fFx->onChanged = nullptr;
}

bool ClipDock::scroll(const ScrollEvent& e, SkPoint) {
  const float over = std::max(0.f, fRow->frame().width() - bounds().width()), d = std::fabs(e.dx) > std::fabs(e.dy) ? e.dx : e.dy;
  scrollOff.fX = std::clamp(scrollOff.x() + d, -over, 0.f);
  FloatHolder::moved(this);
  invalidate();
  return true;
}

std::string ClipDock::tab(const std::string& dev) const {
  const std::string t = fKept.get("tab_" + dev);
  return !t.empty() ? t : dev == "clip" ? "clip" : dev == "pitch" ? "note" : dev == "gain" ? "line" : "slices";
}
void ClipDock::pickTab(const std::string& dev, const std::string& t) {
  if (!dev.empty()) { fKept.set("tab_" + dev, t); fRebuild = true; animate(); }
  keep();
}
void ClipDock::keep() { if (fH.save) fH.save(fKept.dump()); }
void ClipDock::setKept(const std::string& s) {
  bool ok = false;
  frame::Json j = frame::Json::parse(s, &ok);
  if (ok && j.type == frame::Json::Obj) fKept = std::move(j);
}

void ClipDock::set(const KeyEdits& k, const char* label, bool live) { M().setClip(fId, k, label, live); }
void ClipDock::cd(const KeyEdits& k, const char* label, bool live) { setCd(M(), fId, k, label, live); }
void ClipDock::end() { M().endGesture(); }

std::vector<std::string> ClipDock::audioSelection() const {
  std::vector<std::pair<double, std::string>> L;
  bool me = false;
  auto take = [&](const std::string& id) {
    const Value v = fFx->model().clip(id);
    if (!v.isObj() || v.get("notes").isArr()) return;
    L.push_back({v.get("start").num(), id});
    me = me || id == fId;
  };
  for (auto& id : fFx->model().selection()) take(id);
  if (!me && !fId.empty()) take(fId);
  std::sort(L.begin(), L.end());
  std::vector<std::string> o;
  for (auto& q : L) o.push_back(q.second);
  return o;
}

const WaveCols* ClipDock::wave() const { return fAfter ? &fAfterCols : fSound ? &fSound->cols : nullptr; }

std::vector<size_t> ClipDock::cuts() const {
  if (!fSound || !fSound->used) return {0};
  if (fJob.sl.by == "hits") return fSound->hitCuts;
  return sliceCuts(*fSound->used, fJob);
}

std::string ClipDock::shape() const {
  const Value cd = fJob.clip.get("cd"), sp = cd.get("sp");
  std::string s = fId + (fJob.warp.on ? "|w" : "|") + (fJob.clip.get("cdu").isObj() ? "u" : "") + (cd.get("pe").get("n").size() ? "p" : "") + (cd.get("sl").isObj() ? "S" : "");
  s += fJob.sl.on ? "|" + fJob.sl.by : "|";
  for (const char* k : {"click", "hum", "noise", "verb", "ess"}) if (sp.get("rp").get(k).isObj()) s += std::string("|") + k + (sp.get("rp").get(k).get("p").get("np").size() ? "L" : "");
  if (sp.get("edits").size()) s += "|spec";
  for (auto& f : fJob.fx) s += "|" + f.id + f.type;
  return s;
}

void ClipDock::show(const std::string& id) {
  if (id == fId) { changed(); return; }
  endFx();
  if (id.empty()) pitchWindow(false);
  fId = id;
  slot = 0;
  notes.clear();
  scrollOff = {0, 0};
  fSound.reset(); fAfter.reset(); fMeasure.reset(); fClicks.clear();
  fSoundKey.clear(); fAfterKey.clear(); fMeasureKey.clear(); fClicksKey.clear(); fCurveKey.clear();
  changed();
}

void ClipDock::changed() {
  if (fId.empty()) return;
  const Value v = M().clip(fId);
  if (!v.isObj()) return;  // gone: the app takes the row away
  fJob = M().job(v);
  const std::string c = M().trackColor(fId);
  if (c.size() == 7 && c[0] == '#') fCol = 0xff000000 | (SkColor)std::strtoul(c.c_str() + 1, nullptr, 16);
  if (shape() != fShape) { fRebuild = true; animate(); }
  else if (!fRebuild) for (auto& f : fSyncs) f();
  if (pitchWindowOpen() && rest::peNotes(fJob.clip).empty()) pitchWindow(false);
  listen();
  pictures();
}

void ClipDock::pictures() {
  for (View* p : fPics) p->invalidate();
  if (pitchWindowOpen()) fPitchBig->invalidate();
}

namespace {
class PitchWin : public Box {
 public:
  explicit PitchWin(ClipDock& d) : Box(Box::Panel2, 12, true), D(d) {
    padding(10).gap(6);
    outset = 14;
    floats = true;
    View* h = add<View>();
    h->row().alignItems(1).gap(12);
    h->add<Label>("Drag notes up/down (Alt = free) \u00b7 double-click splits \u00b7 Ctrl/\u2318+wheel zooms \u00b7 the knobs are in the dock", 1, Label::Mut)->grow(1).shrink(1);
    addWinTab(this, h, "Pitch Editor", [this] { D.pitchWindow(false); });
    pic = addChild(pitchPicture(d, true));
    pic->grow(1);
  }
  void fitTo(SkSize s) override { width(std::round(s.width() * .9f)).height(std::round(s.height() * .52f)); }
  bool key(const KeyEvent& e) override {
    if (!e.down || e.key != Key::Escape) return false;
    D.pitchWindow(false);
    return true;
  }
  std::string describe() const override { return "Pitch Editor window"; }
  View* pic;

 private:
  ClipDock& D;
};
}  // namespace

void ClipDock::pitchWindow(bool on) {
  if (on == pitchWindowOpen()) return;
  if (!on) {
    View* v = fPitchWin;
    fPitchWin = fPitchBig = nullptr;
    if (v->window()) v->window()->closeLayer(v);
    return;
  }
  if (!window() || fId.empty() || rest::peNotes(val()).empty()) return;
  auto w = std::make_unique<PitchWin>(*this);
  fPitchBig = w->pic;
  const SkSize s = window()->size();
  fPitchWin = window()->openLayer(std::move(w), {s.width() * .05f, s.height() * .09f}, false, false);
}

// the views are made anew on the next frame, never inside a click on one of them
bool ClipDock::tick(double) {
  if (fRebuild) { fRebuild = false; build(); }
  return false;
}

void ClipDock::build() {
  fShape = shape();
  fSyncs.clear();
  fPics.clear();
  fRow->clearChildren();
  ++builds;
  if (!fId.empty()) Builder(*this).all();
  relayout();
}

void ClipDock::listen() {
  if (fBusy || fId.empty() || !fH.work) return;
  const ClipJob j = fJob;
  const std::string id = fId, path = M().sourcePath(j.buf);
  char at[160];
  std::snprintf(at, sizeof at, "|%.5f|%.5f|%.4f", j.off, j.len, j.bpm);
  const std::string tk = tempoKey(j);
  std::string sk = path + at + tk;
  if (j.warp.on) sk += fm::json::toText(j.clip.get("warp"));
  const RenderCache::State* st = fFx->cache().state(id);
  const std::string ak = st && !st->key.empty() ? st->file : "", akey = ak.empty() ? "" : ak + at + tk;
  if (akey.empty() && !fAfterKey.empty()) { fAfterKey.clear(); fAfter.reset(); }
  const Value sp = j.clip.get("cd").get("sp"), rp = sp.get("rp");
  bool rep = sp.get("edits").size() > 0;
  for (const char* k : {"hum", "noise", "verb", "ess"}) rep = rep || rp.get(k).isObj();
  std::string ck;
  double cs = 55, cm = 4;
  if (rp.get("click").isObj()) {
    const Value p = rp.get("click").get("p");
    if (p.get("s").isNum()) cs = p.get("s").num();
    if (p.get("ml").isNum()) cm = p.get("ml").num();
    char b[64];
    std::snprintf(b, sizeof b, "|%.1f|%.1f", cs, cm);
    ck = sk + b;
  } else fClicksKey.clear();
  const bool doS = sk != fSoundKey, doA = !akey.empty() && akey != fAfterKey, doM = rep && sk != fMeasureKey, doC = !ck.empty() && ck != fClicksKey, doP = sk != fCurveKey && !rest::peNotes(j.clip).empty();
  if (path.empty() || !(doS || doA || doM || doC || doP)) return;
  fBusy = true;
  auto have = doS ? nullptr : fSound;
  fH.work([this, alive = fAlive, j, id, path, sk, ak, akey, ck, cs, cm, doA, doM, doC, doP, have]() -> std::function<void()> {
    auto S = have;
    if (!S) {
      S = std::make_shared<ClipSound>();
      if (auto rec = loadSource(path)) {
        auto u = std::make_shared<Buf>();
        const Buf* whole = rec.get();
        Buf w;
        if (j.warp.on) {
          w = warpRender(*rec, j);
          whole = &w;
          S->hits = al::aj::onsets(rec->ch[0].data(), rec->ch.back().data(), rec->frames(), rec->sr);
        }
        *u = whole->slice((size_t)std::llround(j.offSec() * whole->sr), (size_t)std::llround(j.lenSec() * whole->sr));
        S->cols = waveCols(*u, u->frames());
        SliceSet h;
        S->hitCuts = sliceCuts(*u, h, j.spb());
        S->used = u;
      }
      if (S->hitCuts.empty()) S->hitCuts = {0};
    }
    std::shared_ptr<const Buf> A;
    WaveCols ac;
    if (doA && (A = loadSource(ak))) ac = waveCols(*A, (size_t)std::llround(j.lenSec() * A->sr));
    std::shared_ptr<ClipMeasure> Q;
    if (doM && S->used) Q = measureClip(*S->used);
    std::vector<std::pair<int64_t, int64_t>> C;
    if (doC && S->used) C = spectral::findClicks(S->used->ch, S->used->sr, cs, cm);
    std::shared_ptr<al::aj::CpeCurve> P;
    if (doP && S->used && S->used->frames() >= 4096) {
      std::vector<float> m(S->used->frames(), 0.f);
      for (auto& c : S->used->ch) for (size_t i = 0; i < m.size(); ++i) m[i] += c[i] / (float)S->used->ch.size();
      P = std::make_shared<al::aj::CpeCurve>(al::aj::cpeCurve(al::aj::a2m(m.data(), m.size(), S->used->sr), std::round(j.offSec() * S->used->sr), 1, S->used->sr));
      if (P->F <= 0) P.reset();
    }
    return [=, this] {
      if (!*alive) return;
      fBusy = false;
      if (id == fId) {
        fSound = S; fSoundKey = sk;
        if (doA) { fAfter = A; fAfterCols = ac; fAfterKey = akey; }
        if (doM) { fMeasure = Q; fMeasureKey = sk; }
        if (doC) { fClicks = C; fClicksKey = ck; }
        if (doP) { fCurve = P; fCurveKey = sk; }
      }
      changed();  // shows it, and goes on with what was asked for meanwhile
    };
  });
}

}  // namespace fn::clipfx
