// Fortuan Native: the Gain and the Mix in the corner of every device, and the card of their right click (corner.h).
#include "devices/corner.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "devices/choice_strip.h"
#include "devices/panel.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"

namespace fn::dev {
using namespace ui;

namespace {
constexpr float kPadX = 7, kBent = 9, kSoft = 4;
constexpr float kMixW = 84, kGainW = 82, kJumpW = 40;
constexpr double kFillIn = 0.08, kFillOut = 0.45;
SkPaint solid(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
// the box: its lower right corner follows the bent line round the controls, the one across from it is a little soft
SkRRect boxShape(const SkRect& b, bool bent) {
  SkRRect r;
  const float in = bent ? kSoft : 2, out = bent ? kBent : 2;
  const SkVector radii[4] = {{in, in}, {bent ? 0.f : 2.f, bent ? 0.f : 2.f}, {out, out}, {bent ? 0.f : 2.f, bent ? 0.f : 2.f}};
  r.setRectRadii(b, radii);
  return r;
}
std::string signedDb(double d) {
  char t[16];
  if (std::fabs(d) < 0.05) return "0.0";
  std::snprintf(t, sizeof t, d < 0 ? "\xE2\x88\x92%.1f" : "+%.1f", std::fabs(d));
  return t;
}
std::string plainDb(double d) {
  char t[16];
  std::snprintf(t, sizeof t, "%.1f dB", std::fabs(d));
  return t;
}
double stateOf(const DeviceState& s, const char* k) {
  if (auto it = s.v.find(k); it != s.v.end()) return it->second;
  for (auto [key, rest] : kCommonRest) if (std::string_view(key) == k) return rest;
  return 0;
}
bool lowOn(double hz) { return hz > 20.5; }
bool highOn(double hz) { return hz < 19900; }
}  // namespace

float levelPlace(float peak) { return peak < 1e-4f ? 0 : std::clamp((20 * std::log10(peak) + 42) / 48, 0.f, 1.f); }

// ------------------------------------------------------------------------------------------------- CornerValue
CornerValue::CornerValue(const ParamDef& q, std::string name, float w, bool line) : fQ(q), fName(std::move(name)), fLine(line) {
  width(w).height(DeviceCorner::kH).shrink(0);
  cursor = Cursor::SizeV;
  defaultValue = fV = (float)fQ.toNorm(fQ.def);
}

double CornerValue::real() const {
  const double v = fQ.fromNorm(fV);
  return fQ.unit == "dB" ? std::round(v * 10) / 10 : std::round(v);
}

std::string CornerValue::hintAt(SkPoint) const {
  return fName == "Gain" ? "Gain: how loud this device comes out (\xE2\x88\x92" "24 to +24 dB). The line is its level. Drag up or down, double-click for 0 dB, right-click for more"
                         : "Mix: how much of the untouched sound comes back in. Drag up or down, double-click for 100 %, right-click for more";
}

void CornerValue::setMarks(const DialLook& l) {
  const bool same = l.lane == fMarks.lane && l.on == fMarks.on && l.mod == fMarks.mod && std::fabs(l.v - fMarks.v) < 1e-4f && std::fabs(l.lo - fMarks.lo) < 1e-4f &&
                    std::fabs(l.hi - fMarks.hi) < 1e-4f && std::fabs(l.now - fMarks.now) < 2e-3f && l.color == fMarks.color;
  fMarks = l;
  if (!same) invalidate();
}

SkRect CornerValue::line() const {
  const SkRect b = bounds();
  return SkRect::MakeLTRB(kPadX, b.height() - 4.5f, b.width() - kPadX - 2, b.height() - 2.5f);
}

void CornerValue::setLevel(float peak) {
  const float w = std::max(1.f, 2 * line().width());
  const float at = std::round(levelPlace(peak) * w) / w;  // half points: a level that looks the same redraws nothing
  const bool hot = peak > 1;
  if (at > 0 && fTold <= 0) wakeAt(now() + 0.4);
  if (at > 0) fTold = now();
  if (at == fLevel && hot == fHot) return;
  fLevel = at;
  fHot = hot;
  invalidate(line().makeOutset(1, 1));
}

void CornerValue::wake(double t) {  // nothing told for a while (the song stopped, the device sleeps): the line goes back
  if (fTold <= 0) return;
  if (t - fTold < 0.35) { wakeAt(fTold + 0.4); return; }
  fTold = 0;
  setLevel(0);
}

void CornerValue::fill(bool on) {
  if (on == fTurnFill) return;
  fTurnFill = on;
  fFill.start(fFill.at(now()), on ? 1.f : 0.f, now(), on ? kFillIn : kFillOut);
  animate();
  invalidate();
}

bool CornerValue::tick(double t) {
  invalidate();
  return fFill.running(t);
}

void CornerValue::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const float v = shown(), rest = defaultValue;
  const bool set = std::fabs(v - rest) > 0.002f, touched = hovered() || fDragging;
  if (const float k = fFill.at(x.now); k > 0.004f) {  // faint, and only while a hand moves it
    const float a = b.width() * std::min(v, rest), z = b.width() * std::max(v, rest);
    c->drawRect(SkRect::MakeLTRB(a, 0, z, b.height()), solid(withAlpha(x.th.accent, 0.20f * k)));
  }
  const SkColor ink = set || touched ? x.th.ink : x.th.lab;
  auto n = x.text.paragraph(fName, x.th.fs2, x.th.lab, 80);
  const float y = std::round((b.height() - 3 - n->getHeight()) / 2);
  n->paint(c, kPadX, y);
  const double r = fQ.fromNorm(v);
  auto t = x.text.paragraph(fQ.unit == "dB" ? signedDb(r) : fQ.format(r), x.th.fs2, ink, 80);
  t->paint(c, b.width() - kPadX - 2 - t->getMaxIntrinsicWidth(), y);
  if (fLine) {
    const SkRect l = line();
    c->drawRRect(SkRRect::MakeRectXY(l, 1, 1), solid(withAlpha(x.th.ink, 0.10f)));
    if (fLevel > 0) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(l.left(), l.top(), std::max(1.f, l.width() * fLevel), l.height()), 1, 1), solid(fHot ? x.th.over : mix(x.th.meter[1], x.th.lab, 0.6f)));
  }
  const float x0 = kPadX, w = b.width() - 2 * kPadX - 2;
  if (fMarks.mod) {  // how far the modulators push it, and where they hold it now
    const SkColor col = fMarks.color ? fMarks.color : x.th.accent;
    c->drawRect(SkRect::MakeLTRB(x0 + w * std::clamp(fMarks.lo, 0.f, 1.f), 1, x0 + w * std::clamp(fMarks.hi, 0.f, 1.f), 2), solid(withAlpha(col, 0.6f)));
    if (fMarks.live || fMarks.shown) c->drawRect(SkRect::MakeXYWH(x0 + w * std::clamp(fMarks.now, 0.f, 1.f) - 1, 0.5f, 2, 2), solid(col));
  }
  if (fMarks.lane) {
    SkPaint p = solid(x.th.rec);
    if (!fMarks.on) { p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(1); }
    c->drawCircle(3.5f, y + 7, fMarks.on ? 2.f : 1.6f, p);
  }
}

bool CornerValue::pointer(const PointerEvent& e, SkPoint) {
  if (e.kind == PointerEvent::Down && e.button == 1) {
    if (onMenu) onMenu({e.x, e.y});
    return true;
  }
  if (e.kind == PointerEvent::Down && e.button == 0) {
    fV = shown();  // the hand goes on from where the lane had it
    if (onPress) onPress();
    if (!View::alive(this)) return true;
    if (e.clicks >= 2) {
      fDragging = false;
      setValue(defaultValue, true);
      if (View::alive(this) && onLetGo) onLetGo();
      return true;
    }
    fDragging = true;
    fDragStart = e.y;
    fV0 = fV;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fDragging) {
    const float want = std::clamp(fV0 + (fDragStart - e.y) / 190 * ((e.mods & kShift) ? fine : 1.f), 0.f, 1.f);
    if (std::fabs(e.y - fDragStart) > 0.5f) fill(true);
    setValue(fLine && std::fabs(want - defaultValue) < 0.009f && !(e.mods & kShift) ? defaultValue : want, true);
    return true;
  }
  if (e.kind == PointerEvent::Up && fDragging) {
    fDragging = false;
    fill(false);
    invalidate();
    if (onLetGo) onLetGo();
    return true;
  }
  return false;
}

bool CornerValue::scroll(const ScrollEvent& e, SkPoint) {
  if (e.dy == 0 || std::fabs(e.dx) > std::fabs(e.dy)) return false;  // sideways moves the chain
  setValue(std::clamp(fV + (e.dy > 0 ? 1.f : -1.f) / 96, 0.f, 1.f), true);  // up = more: half a dB, about 1 %
  return true;
}

// ------------------------------------------------------------------------------------------------- DeviceCorner
class DeviceCorner::Jump : public View {
 public:
  Jump(DeviceCorner* o) : fO(o) {
    width(kJumpW).height(kH).shrink(0);
    cursor = Cursor::Point;
    setHidden(true);
    tip = "This device makes the sound this much louder. Click to match: as loud as without it, so you judge the sound and not the loudness";
  }
  void set(float dB) {
    const bool show = dB > (hidden() ? 6.f : 5.f);
    const float d = std::round(dB * 2) / 2;
    if (show == !hidden() && (d == fDb || !show)) return;
    fDb = d;
    setHidden(!show);
    invalidate();
    relayout();
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    auto t = x.text.paragraph(signedDb(fDb), x.th.fs2, hovered() ? x.th.ink : x.th.warn, 60);
    t->paint(c, (bounds().width() - t->getMaxIntrinsicWidth()) / 2, std::round((bounds().height() - 3 - t->getHeight()) / 2));  // on the line of the others
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.button != 0) return false;
    if (e.kind == PointerEvent::Up && bounds().contains(p.x(), p.y()) && fO->onMatch) fO->onMatch();
    return true;
  }
  void hoverChanged() override { invalidate(); }
  std::string describe() const override { return "louder by"; }

 private:
  DeviceCorner* fO;
  float fDb = 0;
};

DeviceCorner::DeviceCorner(const DeviceDef& d, bool bent) : fBent(bent) {
  row().alignItems(1).height(kH).shrink(0);
  fJump = add<Jump>(this);
  static const ParamDef gain{"og", "Gain", "dB", -24, 24, 0};
  const ParamDef* g = d.param("og");
  for (const ParamDef* q : d.common()) if (q->k == "omx") fMix = add<CornerValue>(*q, "Mix", kMixW, false);
  fGain = add<CornerValue>(g ? *g : gain, "Gain", kGainW, true);
}

float DeviceCorner::widest(const DeviceDef& d) { return kGainW + (d.blends() ? kMixW : 0) + (d.inst ? 0 : kJumpW); }

bool DeviceCorner::jumps() const { return !fJump->hidden(); }

void DeviceCorner::setLevel(const LevelNow& l) {
  fGain->setLevel(l.peak);
  if (!fGain->held()) fJump->set(l.louder);
}

void DeviceCorner::paint(SkCanvas* c, const Ctx& x) {
  c->drawRRect(boxShape(bounds(), fBent), solid(x.th.well));
  c->clipRRect(boxShape(bounds(), fBent), true);  // the faint fill keeps the bend
  auto line = [&](const View* v) { c->drawRect(SkRect::MakeXYWH(v->frame().left() - 0.5f, 4, 1, bounds().height() - 9), solid(withAlpha(x.th.ink, 0.14f))); };
  if (fMix) line(fGain);
  if (!fJump->hidden()) line(fMix ? fMix : fGain);
}

// ------------------------------------------------------------------------------------------------- TouchPicture
TouchPicture::TouchPicture(SkColor color) : fColor(color) {
  height(64).alignSelf(3);
  cursor = Cursor::SizeH;
}

std::string TouchPicture::hintAt(SkPoint) const { return "The lit part is what the effect touches, from the bass on the left to the treble on the right. Drag its edges"; }

void TouchPicture::set(int part, double lo, double hi) {
  if (part == fPart && lo == fLo && hi == fHi) return;
  fPart = part;
  fLo = lo;
  fHi = hi;
  invalidate();
}

float TouchPicture::at(double hz) const { return 16 + (bounds().width() - 16) * (float)(std::log(std::clamp(hz, 20.0, 20000.0) / 20) / std::log(1000.0)); }

void TouchPicture::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds(), g = SkRect::MakeLTRB(16, 0, b.width(), b.height());
  const SkColor col = fColor ? fColor : x.th.accent;
  auto text = [&](const std::string& s, SkColor k, float cx, float cy, float room) {
    auto t = x.text.paragraph(s, x.th.fs1, k, 120);
    if (t->getMaxIntrinsicWidth() + 6 > room) return;
    t->paint(c, cx - t->getMaxIntrinsicWidth() / 2, cy - t->getHeight() / 2);
  };
  text("L", x.th.lab, 6, 9, 20);
  text("R", x.th.lab, 6, b.height() - 9, 20);
  c->save();
  c->clipRRect(SkRRect::MakeRectXY(g, 3, 3), true);
  c->drawRect(g, solid(x.th.well));
  // its rows: left over the middle to right
  std::vector<std::pair<float, float>> rows;
  const float h = g.height();
  if (fPart == 1) rows = {{h * .3f, h * .7f}};
  else if (fPart == 2) rows = {{0, h * .3f}, {h * .7f, h}};
  else if (fPart == 3) rows = {{0, h * .5f}};
  else if (fPart == 4) rows = {{h * .5f, h}};
  else rows = {{0, h}};
  const float a = lowOn(fLo) ? at(fLo) : g.left(), z = highOn(fHi) ? at(fHi) : g.right(), slope = 5;
  for (auto [t, u] : rows) {
    SkPathBuilder p;
    const float sa = lowOn(fLo) ? slope : 0, sz = highOn(fHi) ? slope : 0;
    p.moveTo(a - sa, u).lineTo(a + sa, t).lineTo(z - sz, t).lineTo(z + sz, u).close();
    const SkPath path = p.detach();
    c->drawPath(path, solid(withAlpha(col, 0.34f)));
    SkPaint e = solid(withAlpha(col, 0.9f));
    e.setStyle(SkPaint::kStroke_Style);
    e.setStrokeWidth(1);
    c->drawPath(path, e);
    if (u - t > 15) text("Effect", x.th.ink, (a + z) / 2, (t + u) / 2, z - a);
  }
  // and what stays as it was says so, once, where it has the most room
  const SkColor mut = x.th.lab;
  const float left = a - g.left() - slope, right = g.right() - z - slope;
  if (fPart == 1) text("Untouched", mut, g.centerX(), h * .85f, g.width());
  else if (fPart == 2) text("Untouched", mut, g.centerX(), h * .5f, g.width());
  else if (fPart == 3) text("Untouched", mut, g.centerX(), h * .75f, g.width());
  else if (fPart == 4) text("Untouched", mut, g.centerX(), h * .25f, g.width());
  else if (left >= right) text("Untouched", mut, g.left() + left / 2, h / 2, left);
  else text("Untouched", mut, g.right() - right / 2, h / 2, right);
  c->restore();
}

bool TouchPicture::pointer(const PointerEvent& e, SkPoint p) {
  if (e.button != 0) return false;
  if (e.kind == PointerEvent::Down) fDrag = std::fabs(p.x() - at(fLo)) <= std::fabs(p.x() - at(fHi)) ? 0 : 1;
  if (fDrag < 0) return false;
  const int d = fDrag;
  const int phase = e.kind == PointerEvent::Down ? 0 : e.kind == PointerEvent::Up ? 2 : 1;
  if (phase == 2) fDrag = -1;
  const double hz = 20 * std::pow(1000.0, std::clamp((p.x() - 16) / std::max(1.f, bounds().width() - 16), 0.f, 1.f));
  if (onCut) onCut(d == 1, d ? std::clamp(hz, 1000.0, 20000.0) : std::clamp(hz, 20.0, 2000.0), phase);
  return true;
}

std::string touchText(const DeviceState& s, const DeviceDef& d) {
  static const char* const kPart[] = {"", "the middle", "the sides", "the left side", "the right side"};
  const int part = std::clamp((int)std::lround(stateOf(s, "oms")), 0, 4);
  const double lo = stateOf(s, "olc"), hi = stateOf(s, "ohc");
  const ParamDef *L = d.param("olc"), *H = d.param("ohc");
  if (!L || !H) return "";
  if (!part && !lowOn(lo) && !highOn(hi)) return "The effect works on the whole sound.";
  std::string t = "The effect works only";
  if (part) t += std::string(" on ") + kPart[part];
  if (lowOn(lo) && highOn(hi)) t += " between " + L->format(lo) + " and " + H->format(hi);
  else if (lowOn(lo)) t += " above " + L->format(lo);
  else if (highOn(hi)) t += " below " + H->format(hi);
  // an effect that adds a sound of its own and is all wet: the untouched sound is not there to come back
  const ParamDef* m = d.param("mix");
  if (!part && m && (d.group == "Delay & space" || d.group == "Physical") && s.get(d, "mix") >= m->hi * 0.99) return t + ". Its Mix is 100 %, so there is no untouched sound beside it.";
  return t + ". The rest of the sound stays untouched.";
}

// ------------------------------------------------------------------------------------------------- CornerCard
class CornerCard::Bars : public View {  // how loud the sound goes in and comes out, over about a second
 public:
  explicit Bars(bool in) : fIn(in) { width(in ? 40 : 18).alignSelf(3).shrink(0); }
  void set(const LevelNow& l) {
    const float h = std::max(1.f, bounds().height());
    auto place = [&](float dB) { return std::round(std::clamp((dB + 48) / 48, 0.f, 1.f) * h) / h; };
    const float a = place(l.in), b = place(l.out);
    if (a == fA && b == fB) return;
    fA = a;
    fB = b;
    invalidate();
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const float w = 14, h = bounds().height() - 16;
    int i = 0;
    auto bar = [&](const char* name, float v) {
      const float l = i++ * (w + 8);
      const SkRect r = SkRect::MakeXYWH(l, 0, w, h);
      c->drawRRect(SkRRect::MakeRectXY(r, 2, 2), solid(x.th.well));
      if (v > 0) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(l, h * (1 - v), l + w, h), 2, 2), solid(mix(x.th.meter[1], x.th.lab, 0.6f)));
      auto t = x.text.paragraph(name, x.th.fs1, x.th.lab, 40);
      t->paint(c, l + (w - t->getMaxIntrinsicWidth()) / 2, h + 2);
    };
    if (fIn) bar("In", fA);
    bar("Out", fB);
  }
  bool hitSelf(SkPoint) const override { return false; }

 private:
  bool fIn;
  float fA = 0, fB = 0;
};

CornerCard::CornerCard(DevicePanel& p, DeviceHost* host) : Box(Box::Panel, 6, true), fHost(host), fId(p.state().id) {
  const DeviceDef& d = p.def();
  const bool fx = !d.inst;
  width(334).padding(12).gap(8);
  View* head = add<View>();
  head->row().alignItems(1).gap(8);
  head->add<Label>(d.name, 2, Label::Ink, 600)->oneLine().grow(1);
  fLouder = head->add<Label>("", 1, Label::Lab);
  fLouder->oneLine();
  View* mid = add<View>();
  mid->row().gap(12).alignItems(3);
  View* rows = mid->add<View>();
  rows->gap(5).grow(1);
  for (const ParamDef* q : d.common()) if (q->k == "omx") addSlider(rows, q, "Mix");
  if (const ParamDef* g = d.param("og")) addSlider(rows, g, "Gain");
  if (fx) {
    View* b = rows->add<View>();
    b->row().gap(5);
    auto* m = b->add<Button>("Match level", [this] { if (DevicePanel* p = who()) p->matchLevel(); });
    m->tip = "Sets the Gain so that the device is as loud as without it: you judge its sound and not its loudness";
    m->grow(1);
    fButtons.push_back({"match", m});
  }
  fBars = mid->add<Bars>(fx);
  if (d.parts()) {
    add<Label>("What the effect touches", 1, Label::Lab)->oneLine();
    fPic = add<TouchPicture>(d.color);
    fPic->onCut = [this](bool high, double hz, int phase) {
      const char* k = high ? "ohc" : "olc";
      DevicePanel* p = who();
      if (!p) return;
      if (phase == 0 && fHost->touch) fHost->touch(p->state(), k, 0);
      if (phase == 1) put(k, hz);
      if (p = who(); phase == 2 && p && fHost->touch) fHost->touch(p->state(), k, 2);
    };
    fPart = add<ChoiceStrip>("Works on", std::vector<std::pair<std::string, std::string>>{{"0", "Stereo"}, {"1", "Middle"}, {"2", "Sides"}, {"3", "Left"}, {"4", "Right"}}, d.color);
    fPart->bare();
    fPart->tip = "Works on: which part of the stereo sound goes through the effect. The rest goes past it";
    fPart->onPick = [this](const std::string& v) { put("oms", std::atoi(v.c_str())); };
    View* cuts = add<View>();
    cuts->gap(5);
    addSlider(cuts, d.param("olc"), "Low cut");
    addSlider(cuts, d.param("ohc"), "High cut");
    fSays = add<Label>("", 1, Label::Ink);
    fSays->lines(2).height(30);
  }
  View* acts = add<View>();
  acts->row().gap(5).wrap();
  auto button = [&](const char* id, const char* text, const char* tip, std::function<void()> run) {
    auto* b = acts->add<Button>(text, std::move(run));
    b->tip = tip;
    fButtons.push_back({id, b});
  };
  if (fx && host->difference) button("diff", "Difference", "Hear only what this effect changes: its sound minus what went into it", [this] { fHost->difference(fId); sync(); });
  if (fx && host->fair) button("compare", "Compare", "Switches the effect off and keeps the loudness, so you hear what it does to the sound. Again: switches it on", [this] { fHost->fair(fId); sync(); });
  if (host->knobMenu && d.automates()) button("auto", "Automate", "A lane or a modulator for one of these", [this] {
    DevicePanel* p = who();
    if (!p || !window()) return;
    std::vector<ui::MenuItem> items;
    const SkRect r = this->button("auto")->winRect();
    const SkPoint at{r.left(), r.bottom() + 2};
    for (const ParamDef* q : p->def().common()) {
      const std::string k = q->k;
      items.push_back({q->label, [this, k, at] { if (DevicePanel* p = who()) fHost->knobMenu(p->state(), k, at); }});
    }
    openMenu(*window(), std::move(items), at, this);
  });
  button("back", "Set back", "Gain, Mix and what the effect touches as they were", [this] { if (DevicePanel* p = who()) p->cornerBack(); });
  sync();
}

SkPoint CornerCard::part(const std::string& v) const { return fPart ? fPart->placeOf(v) : SkPoint{0, 0}; }

DevicePanel* CornerCard::who() const { return fHost && fHost->panelOf ? fHost->panelOf(fId) : nullptr; }

void CornerCard::put(const std::string& k, double v) { if (DevicePanel* p = who()) p->setCommon(k, v); }

void CornerCard::addSlider(View* to, const ParamDef* q, const char* name) {
  auto* s = to->add<Slider>();
  s->setLook(Slider::Named, name);
  s->nameWidth = 56;
  s->alignSelf(3);
  s->bipolar = q->lo < 0;
  s->fromEnd = q->k == "ohc";
  s->defaultValue = (float)q->toNorm(q->def);
  const ParamDef def = *q;
  s->format = [def](float t) {
    const double v = def.fromNorm(t);
    if ((def.k == "olc" && !lowOn(v)) || (def.k == "ohc" && !highOn(v))) return std::string("Off");
    return def.format(v);
  };
  s->tip = q->says();
  s->onChange = [this, def](float t) {
    if (fSyncing) return;
    const double v = def.fromNorm(t);
    put(def.k, def.k == "og" ? std::round(v * 10) / 10 : std::round(v));
  };
  s->onPress = [this, k = q->k] { if (DevicePanel* p = who(); p && fHost->touch) fHost->touch(p->state(), k, 0); };
  s->onLetGo = [this, k = q->k] { if (DevicePanel* p = who(); p && fHost->touch) fHost->touch(p->state(), k, 2); };
  s->onMenu = [this, k = q->k](SkPoint at) { if (DevicePanel* p = who(); p && fHost->knobMenu) fHost->knobMenu(p->state(), k, at); };
  fSliders.push_back({q->k, s});
}

Slider* CornerCard::slider(const std::string& k) const {
  for (auto& [key, s] : fSliders) if (key == k) return s;
  return nullptr;
}
Button* CornerCard::button(const std::string& what) const {
  for (auto& [k, b] : fButtons) if (k == what) return b;
  return nullptr;
}

void CornerCard::sync() {
  DevicePanel* p = who();
  if (!p) { if (window() && window()->hasLayer(this)) window()->closeLayer(this); return; }
  const DeviceState& s = p->state();
  const DeviceDef& d = p->def();
  fSyncing = true;
  for (auto& [k, sl] : fSliders)
    if (!sl->dragging()) {
      if (const ParamDef* q = d.param(k)) sl->setValue((float)q->toNorm(stateOf(s, k.c_str())));
      if (fHost->look) sl->setMarks(fHost->look(fId, k));
    }
  if (fPic) fPic->set((int)std::lround(stateOf(s, "oms")), stateOf(s, "olc"), stateOf(s, "ohc"));
  if (fPart) fPart->setValue(std::to_string((int)std::lround(stateOf(s, "oms"))));
  if (fSays) fSays->setText(touchText(s, d));
  if (Button* m = button("match")) { m->setText(p->matching() ? "Listening\xE2\x80\xA6" : "Match level"); m->setEnabled(!p->matching() && s.on); }
  if (Button* b = button("diff")) { b->setOn(fHost->differs && fHost->differs(fId)); b->setEnabled(s.on); }
  if (Button* b = button("compare")) { b->setText(s.on ? "Compare" : "Switch on"); b->setOn(!s.on); }
  fSyncing = false;
  setLevel(p->levelNow());
}

void CornerCard::setLevel(const LevelNow& l) {
  fBars->set(l);
  if (!button("match")) return;
  const bool known = l.in > -70 && l.out > -90;
  fLouder->setText(!known ? "" : std::fabs(l.louder) < 0.25f ? "as loud as without it" : plainDb(l.louder) + (l.louder > 0 ? " louder" : " quieter"));
}

CornerCard* CornerCard::open(DevicePanel& p, DeviceHost* host, SkRect corner) {
  Window* w = p.window();
  if (!w || !host) return nullptr;
  auto* c = static_cast<CornerCard*>(w->openLayer(std::make_unique<CornerCard>(p, host), {corner.left(), corner.top()}, false, true));
  w->layoutNow();
  const SkRect b = c->bounds();
  w->placeLayer(c, {std::max(8.f, corner.right() - b.width()), std::max(8.f, corner.top() - b.height() - 6)});
  return c;
}

}  // namespace fn::dev
