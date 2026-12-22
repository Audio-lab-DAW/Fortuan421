// Fortuan Native (task NUI stage 9): device panels (see panel.h).
#include "devices/panel.h"

#include "devices/own_presets.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "core/text.h"
#include "devices/track_pick.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "modules/skparagraph/include/Paragraph.h"
#include "yoga/Yoga.h"

namespace fn::dev {
using namespace fn::ui;

namespace {
SkPaint line(SkColor c, float w) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  p.setColor(c);
  return p;
}
constexpr float kPanelH = 214;   // the page's device height
constexpr float kPicW = 196, kPicH = kPanelH - 12;  // task WLP: the picture fills the device height
}  // namespace

void drawMapIcon(SkCanvas* c, const SkRect& r, SkColor col, float w) {
  // a folded map: three panels, zig-zag top and bottom, a route across
  float x0 = r.left(), x3 = r.right(), y0 = r.top(), y1 = r.bottom();
  float x1 = x0 + r.width() / 3, x2 = x0 + 2 * r.width() / 3, d = r.height() * 0.12f;
  SkPathBuilder p;
  p.moveTo(x0, y0 + d).lineTo(x1, y0).lineTo(x2, y0 + d).lineTo(x3, y0).lineTo(x3, y1 - d).lineTo(x2, y1).lineTo(x1, y1 - d)
      .lineTo(x0, y1).close();
  c->drawPath(p.detach(), line(col, w));
  c->drawLine(x1, y0, x1, y1 - d, line(withAlpha(col, 0.7f), w * 0.8f));
  c->drawLine(x2, y0 + d, x2, y1, line(withAlpha(col, 0.7f), w * 0.8f));
}

// ------------------------------------------------------------------------------------------------- IconButton
IconButton::IconButton(Icon i, std::function<void()> click, std::string t) : onClick(std::move(click)), fIcon(i) {
  tip = std::move(t);
  width(20).height(18);
}

void IconButton::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  SkColor ink = on && lit ? lit : (hovered() ? x.th.ink : x.th.lab);
  if (hovered() || fDown) {
    SkPaint bg;
    bg.setAntiAlias(true);
    bg.setColor(withAlpha(x.th.ink, fDown ? 0.16f : 0.08f));
    if (!disc) c->drawRRect(SkRRect::MakeRectXY(b, 3, 3), bg);
  }
  if (disc) {  // the web rail's round buttons: a dark face with a hairline, lighter on hover
    SkPaint f;
    f.setAntiAlias(true);
    f.setColor(fDown ? 0xff3a3d47 : hovered() ? 0xff33363f : 0xff272930);
    float rad = std::min(b.width(), b.height()) / 2 - 0.5f;
    c->drawCircle(b.centerX(), b.centerY(), rad, f);
    c->drawCircle(b.centerX(), b.centerY(), rad, line(withAlpha(SK_ColorWHITE, 0.1f), 1));
  }
  SkRect r = SkRect::MakeXYWH(b.centerX() - 5.5f, b.centerY() - 5.5f, 11, 11);
  SkPaint p = line(ink, 1.5f);
  switch (fIcon) {
    case Power: {
      SkPathBuilder a;
      a.addArc(r, -60, 300);
      c->drawPath(a.detach(), p);
      c->drawLine(r.centerX(), r.top() - 1, r.centerX(), r.centerY(), p);
      if (on && lit) {
        SkPaint g;
        g.setAntiAlias(true);
        g.setColor(withAlpha(lit, 0.25f));
        c->drawCircle(r.centerX(), r.centerY(), 8, g);
      }
      break;
    }
    case Map: drawMapIcon(c, r.makeOutset(1, 0), ink, 1.3f); break;
    case Fold: c->drawLine(r.left(), r.centerY(), r.right(), r.centerY(), p); break;
    case Close:
      c->drawLine(r.left() + 1, r.top() + 1, r.right() - 1, r.bottom() - 1, p);
      c->drawLine(r.right() - 1, r.top() + 1, r.left() + 1, r.bottom() - 1, p);
      break;
    case Prev: case Next: {
      float s = fIcon == Prev ? 1 : -1, cx = r.centerX();
      SkPathBuilder a;
      a.moveTo(cx + 2.5f * s, r.top() + 1).lineTo(cx - 2.5f * s, r.centerY()).lineTo(cx + 2.5f * s, r.bottom() - 1);
      c->drawPath(a.detach(), p);
      break;
    }
    case Plus:
      c->drawLine(r.left(), r.centerY(), r.right(), r.centerY(), p);
      c->drawLine(r.centerX(), r.top(), r.centerX(), r.bottom(), p);
      break;
    case Picture: {  // the visual part: a framed wave
      SkPaint q = line(ink, 1.3f);
      c->drawRoundRect(r, 2, 2, q);
      SkPathBuilder a;
      a.moveTo(r.left() + 2, r.centerY() + 1).lineTo(r.left() + 4.5f, r.top() + 3.5f).lineTo(r.centerX() + 1, r.bottom() - 3)
          .lineTo(r.right() - 2, r.top() + 4);
      c->drawPath(a.detach(), q);
      break;
    }
    case Sliders: {  // the parameters: three dots on lines (the page's sliders icon)
      SkPaint q = line(ink, 1.3f);
      for (int i = 0; i < 3; ++i) {
        float y = r.top() + 1.5f + i * 4, k = i == 1 ? 0.3f : i == 0 ? 0.7f : 0.5f;
        c->drawLine(r.left(), y, r.right(), y, q);
        SkPaint d;
        d.setAntiAlias(true);
        d.setColor(ink);
        c->drawCircle(r.left() + r.width() * k, y, 1.9f, d);
      }
      break;
    }
    case Pin: {  // the page's pin
      SkPaint q = line(ink, 1.3f);
      const float cx = r.centerX();
      SkPathBuilder a;
      a.moveTo(cx - 2.4f, r.top() - 0.5f).lineTo(cx + 2.4f, r.top() - 0.5f).lineTo(cx + 2, r.top() + 3.5f).lineTo(cx + 4, r.top() + 5.6f)
          .lineTo(cx + 4, r.top() + 6.8f).lineTo(cx - 4, r.top() + 6.8f).lineTo(cx - 4, r.top() + 5.6f).lineTo(cx - 2, r.top() + 3.5f).close();
      c->drawPath(a.detach(), q);
      c->drawLine(cx, r.top() + 6.8f, cx, r.bottom() + 0.5f, q);
      break;
    }
    case Trash: {
      SkPaint q = line(ink, 1.3f);
      c->drawLine(r.left(), r.top() + 2, r.right(), r.top() + 2, q);
      c->drawLine(r.centerX() - 2, r.top(), r.centerX() + 2, r.top(), q);
      SkPathBuilder a;
      a.moveTo(r.left() + 1.5f, r.top() + 2).lineTo(r.left() + 2.5f, r.bottom()).lineTo(r.right() - 2.5f, r.bottom())
          .lineTo(r.right() - 1.5f, r.top() + 2);
      c->drawPath(a.detach(), q);
      c->drawLine(r.centerX(), r.top() + 4.5f, r.centerX(), r.bottom() - 2, q);
      break;
    }
    case Mods:  // the modulators: four rings
      for (int i = 0; i < 4; ++i)
        c->drawCircle(r.left() + (i % 2 ? 8.4f : 2.6f), r.top() + (i / 2 ? 8.4f : 2.6f), 2.1f, line(ink, 1.3f));
      break;
    case Change: {  // two arrows, one each way
      SkPaint q = line(ink, 1.3f);
      SkPathBuilder a;
      a.moveTo(r.left(), r.top() + 3).lineTo(r.right(), r.top() + 3).moveTo(r.right() - 2.6f, r.top() + 0.4f).lineTo(r.right(), r.top() + 3)
          .lineTo(r.right() - 2.6f, r.top() + 5.6f);
      a.moveTo(r.right(), r.bottom() - 3).lineTo(r.left(), r.bottom() - 3).moveTo(r.left() + 2.6f, r.bottom() - 5.6f)
          .lineTo(r.left(), r.bottom() - 3).lineTo(r.left() + 2.6f, r.bottom() - 0.4f);
      c->drawPath(a.detach(), q);
      break;
    }
  }
}

bool IconButton::pointer(const PointerEvent& e, SkPoint p) {
  if (e.button != 0) return false;
  if (e.kind == PointerEvent::Down) { fDown = true; invalidate(); return true; }
  if (e.kind == PointerEvent::Up && fDown) {
    fDown = false;
    invalidate();
    if (bounds().contains(p.x(), p.y()) && onClick) onClick();
    return true;
  }
  return fDown;
}

// ------------------------------------------------------------------------------------------------- GainFader
GainFader::GainFader() {
  width(30);
  defaultValue = fV = 0.5f;
  tip = "Gain: turn this device up or down (\xE2\x88\x92" "24 to +24 dB). Double-click for 0 dB.";
}

void GainFader::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const float cx = b.centerX(), top = 22, bot = b.height() - 24, y = bot - fV * (bot - top);
  x.text.paragraph("Gain", x.th.fs1, x.th.lab, 60)->paint(c, cx - 11, 3);
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(0xff2b2e38);
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(cx - 2.5f, top, cx + 2.5f, bot), 2.5f, 2.5f), p);
  p.setColor(withAlpha(x.th.accent, 0.8f));
  const float mid = (top + bot) / 2;
  if (std::abs(y - mid) > 0.5f) c->drawRect(SkRect::MakeLTRB(cx - 1.5f, std::min(y, mid), cx + 1.5f, std::max(y, mid)), p);
  c->drawLine(cx - 13, mid, cx - 10, mid, line(x.th.lab, 1));  // 0 dB
  c->drawLine(cx + 10, mid, cx + 13, mid, line(x.th.lab, 1));
  const SkRRect cap = SkRRect::MakeRectXY(SkRect::MakeXYWH(cx - 9, y - 4, 18, 8), 2.5f, 2.5f);
  p.setColor(fDragging ? 0xffe6e8ee : hovered() ? 0xffc9ccd6 : 0xff9ea3b1);
  c->drawRRect(cap, p);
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
  setValue(fV + (e.dy < 0 ? 0.5f : -0.5f) / 48, true);
  return true;
}

// ------------------------------------------------------------------------------------------------- PictureView
PictureView::PictureView(const DeviceDef& d, DeviceState& s, float w, float h) : fD(d), fS(s), fPair(touchPair(d)) {
  width(w).height(h);
  tip = d.type == "arp" ? "Drag over the bars: how loud each step plays, down to silent. Drag a number under them: that step's transpose (double-click: 0)"
        : fPair.x ? "Drag the picture: " + fPair.x->label + (fPair.y ? " left/right, " + fPair.y->label + " up/down" : "") : "";
}

void PictureView::paint(SkCanvas* c, const Ctx& x) {
  drawPicture(c, bounds(), PicArgs{fD, fS, fD.color, x.th, false, live, &x.text});
  if (fD.type != "arp" && (fDrag || hovered()) && (fPair.x || fPair.y)) {  // numbers while touching (the page's instrument touch engine)
    std::string t;
    if (fPair.x) t += fPair.x->label + " " + fPair.x->format(fS.get(fD, fPair.x->k));
    if (fPair.y) t += (t.empty() ? "" : "   ") + fPair.y->label + " " + fPair.y->format(fS.get(fD, fPair.y->k));
    auto para = x.text.paragraph(t, x.th.fs1, withAlpha(x.th.ink, fDrag ? 0.95f : 0.6f), bounds().width() - 12);
    para->paint(c, 6, bounds().bottom() - 18);
  }
}

bool PictureView::scroll(const ScrollEvent& e, SkPoint) {
  if (fD.type != "eq" || selBand < 0 || selBand >= (int)fS.bands.size()) return false;
  auto& b = fS.bands[selBand];
  b.q = std::clamp(b.q * std::pow(1.01, -e.dy), 0.1, 18.0);
  invalidate();
  if (onBand) onBand(selBand, false);
  return true;
}

// the Arpeggiator's steps: drag over the bars to draw how loud each step plays (down to silent); drag a number under them
// up or down to transpose that step, double-click it for 0
bool PictureView::stepPointer(const PointerEvent& e, SkPoint p) {
  const SkRect in = stepmap::inner(bounds());
  const int at = stepmap::step(in, p.x());
  auto level = [&] {
    double v = std::clamp((stepmap::bars(in).bottom() - p.y()) / stepmap::bars(in).height(), 0.f, 1.f);
    if (v < .04) v = 0;
    // a fast drag passes steps between two moves: draw them too
    int a = fStep < 0 ? at : fStep, d = at >= a ? 1 : -1;
    for (int i = a;; i += d) { fS.steps[i].v = v; if (i == at) break; }
    fStep = at;
  };
  if (e.kind == PointerEvent::Down && e.button == 0) {
    fDrag = true;
    fLast = p;
    fTrans = p.y() > stepmap::bars(in).bottom() + 2;
    fStep = -1;
    if (fTrans) {
      fStep = at;
      fStepTr = fS.steps[at].tr;
      if (e.clicks >= 2) { fS.steps[at].tr = fStepTr = 0; if (onSteps) onSteps(); }
    } else {
      level();
      if (onSteps) onSteps();
    }
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag) {
    if (fTrans) fS.steps[fStep].tr = std::clamp(fStepTr + (int)std::lround((fLast.y() - p.y()) / 4), -24, 24);
    else level();
    invalidate();
    if (onSteps) onSteps();
    return true;
  }
  if (e.kind == PointerEvent::Up && fDrag) { fDrag = false; fStep = -1; invalidate(); return true; }
  return false;
}

bool PictureView::pointer(const PointerEvent& e, SkPoint p) {
  if (fD.type == "arp" && fS.steps.size() == 16) return stepPointer(e, p);
  if (fD.type == "eq") {  // the band editor
    SkRect in = eqmap::inner(bounds());
    auto dotOf = [&](const Band& b) {
      bool cut = b.t == "highpass" || b.t == "lowpass" || b.t == "notch" || b.t == "bandpass";
      return SkPoint{eqmap::x(in, b.f), cut ? in.centerY() : eqmap::y(in, b.g)};
    };
    if (e.kind == PointerEvent::Down && e.button == 0) {
      int hit = -1;
      float best = 12;
      for (int i = 0; i < (int)fS.bands.size(); ++i) {
        float d = SkPoint::Distance(dotOf(fS.bands[i]), p);
        if (d < best) { best = d; hit = i; }
      }
      if (hit >= 0 && (e.mods & kAlt)) {
        fS.bands.erase(fS.bands.begin() + hit);
        selBand = std::min(selBand, (int)fS.bands.size() - 1);
        invalidate();
        if (onBand) onBand(selBand, true);
        return true;
      }
      if (hit < 0 && e.clicks >= 2 && fS.bands.size() < 12) {
        fS.bands.push_back(Band{"peaking", eqmap::hz(in, p.x()), 1, eqmap::db(in, p.y()), true});
        selBand = (int)fS.bands.size() - 1;
        invalidate();
        if (onBand) onBand(selBand, true);
        return true;
      }
      if (hit < 0) return false;
      selBand = hit;
      fDrag = true;
      fLast = p;
      if (onBand) onBand(hit, false);
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Move && fDrag && selBand >= 0 && selBand < (int)fS.bands.size()) {
      auto& b = fS.bands[selBand];
      b.f = eqmap::hz(in, p.x());
      if (b.t != "highpass" && b.t != "lowpass" && b.t != "notch" && b.t != "bandpass") b.g = eqmap::db(in, p.y());
      b.on = true;
      invalidate();
      if (onBand) onBand(selBand, false);
      return true;
    }
    if (e.kind == PointerEvent::Up && fDrag) { fDrag = false; invalidate(); return true; }
    return false;
  }
  if (e.button != 0 && e.kind != PointerEvent::Move) return false;
  if (e.kind == PointerEvent::Down) {
    if (!fPair.x && !fPair.y) return false;
    fDrag = true;
    fLast = p;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag) {
    float k = (e.mods & kShift) ? 0.1f : 1.f;
    auto move = [&](const ParamDef* q, float d) {
      if (!q) return;
      double t = q->toNorm(fS.get(fD, q->k)) + d * k;
      fS.v[q->k] = q->fromNorm(std::clamp(t, 0.0, 1.0));
      if (onTouch) onTouch(q->k);
    };
    move(fPair.x, (p.x() - fLast.x()) / bounds().width());
    move(fPair.y, (fLast.y() - p.y()) / bounds().height());
    fLast = p;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Up && fDrag) {
    fDrag = false;
    invalidate();
    return true;
  }
  return false;
}

// ------------------------------------------------------------------------------------------------- TwinButton
TwinButton::TwinButton(bool stacked, std::function<void()> visual, std::function<void()> params) : fStacked(stacked) {
  if (!stacked) row();
  fVis = add<IconButton>(IconButton::Picture, std::move(visual), "Show / hide the visual part");
  fPar = add<IconButton>(IconButton::Sliders, std::move(params), "Show / hide the parameters");
  for (IconButton* b : {fVis, fPar}) { b->width(stacked ? kH : kHalf).height(kH); b->lit = 0xffeef0f5; }
}

void TwinButton::setShown(bool visual, bool params) {
  fVis->on = visual;
  fPar->on = params;
  fVis->alpha = visual ? 1 : 0.5f;
  fPar->alpha = params ? 1 : 0.5f;
  invalidate();
}

void TwinButton::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  ui::flatFace(c, x.th, b, {});
  SkPaint p = line(withAlpha(x.th.light ? SK_ColorBLACK : SK_ColorWHITE, 0.28f), 1);
  if (fStacked) c->drawLine(4, b.centerY(), b.right() - 4, b.centerY(), p);
  else c->drawLine(b.centerX(), 3, b.centerX(), b.bottom() - 3, p);
}

// ------------------------------------------------------------------------------------------------- DevicePanel
DevicePanel::DevicePanel(const DeviceDef& d, DeviceState s, DeviceHost* host) : fD(d), fS(std::move(s)), fHost(host) {
  if (fS.preset.rfind(kOwnPreset, 0) == 0) fOwnLast = fS.preset.substr(kOwnPreset.size());
  build();
}

void DevicePanel::paint(SkCanvas* c, const Ctx& x) {
  // task WLP: the web device frame: a dark body, rounded 10, a hairline edge (the rail paints its own colour tint)
  SkRect b = bounds();
  SkRRect rr = SkRRect::MakeRectXY(b, 10, 10);
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(0xff0c0d11);
  c->drawRRect(rr, p);
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), 10, 10), line(withAlpha(SK_ColorWHITE, fS.on ? 0.1f : 0.06f), 1));
}

namespace {
// the side rail: the device colour faintly behind, a hairline at its right, the name sideways (read bottom to top)
// in the room between the top and bottom buttons
class DeviceRail : public View {
 public:
  DeviceRail(std::string name, SkColor col, const bool* on) : fName(std::move(name)), fCol(col), fOn(on) {}
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(mix(fCol, 0xff1b1d24, 0.09f));
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(0, 0, b.right() + 12, b.bottom()), 10, 10), true);
    c->drawRect(b, p);
    c->restore();
    p.setColor(withAlpha(SK_ColorWHITE, 0.07f));
    c->drawRect(SkRect::MakeXYWH(b.right() - 1, 0, 1, b.height()), p);
    // the free room: the grow spacer between the top and the bottom buttons
    if (!room) return;
    SkRect fr = room->frame();
    float top = fr.top(), bot = fr.bottom();
    float len = bot - top - 12;
    if (len < 20) return;
    auto para = x.text.paragraph(fName, x.th.fs2, withAlpha(0xffe6e8ee, *fOn ? 1.f : 0.45f), 1000, true);
    float w = std::min(para->getMaxIntrinsicWidth(), len), h = para->getHeight();
    c->save();
    float cy = (top + bot) / 2;
    c->translate(b.centerX() - h / 2, cy + w / 2);
    c->rotate(-90);
    c->clipRect(SkRect::MakeWH(w, h));
    para->paint(c, 0, 0);
    c->restore();
  }
  std::string describe() const override { return "rail " + fName; }
  const View* room = nullptr;  // the spacer the name stands in

 private:
  std::string fName;
  SkColor fCol;
  const bool* fOn;
};

constexpr float kPad = 6;  // around and between the picture and the parameter card

// the parameter side's card (the page's .dvface: a lighter rounded face with a hairline)
class ParamCard : public View {
 public:
  void paint(SkCanvas* c, const Ctx&) override {
    SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(0xff1a1c23);
    c->drawRRect(SkRRect::MakeRectXY(b, 10, 10), p);
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), 10, 10), line(withAlpha(SK_ColorWHITE, 0.12f), 1));
  }
};

// the preset group (‹ name ›) on its own dark pill
class PresetPill : public View {
 public:
  void paint(SkCanvas* c, const Ctx&) override {
    SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(0xff121318);
    c->drawRRect(SkRRect::MakeRectXY(b, 5, 5), p);
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), 5, 5), line(withAlpha(SK_ColorWHITE, 0.08f), 1));
  }
};

// hidden halves per device id, so a rebuilt chain (a device added) keeps what the user hid
std::unordered_map<std::string, int>& shownMemo() {
  static std::unordered_map<std::string, int> m;
  return m;
}
}  // namespace

std::string DevicePanel::presetText() const {
  if (fS.preset.rfind(kOwnPreset, 0) == 0) return fS.preset.substr(kOwnPreset.size());
  for (auto& p : fD.presets)
    if (p.id == fS.preset) return p.name;
  return presetCount() ? "Presets" : "No presets";
}

std::vector<std::string> DevicePanel::ownNames() const {
  return fHost && fHost->ownNames ? fHost->ownNames(fS) : std::vector<std::string>();
}

int DevicePanel::presetIndex() const {
  for (int k = 0; k < (int)fD.presets.size(); ++k) if (fD.presets[k].id == fS.preset) return k;
  const auto own = ownNames();
  for (int k = 0; k < (int)own.size(); ++k) if (kOwnPreset + own[k] == fS.preset) return (int)fD.presets.size() + k;
  return -1;
}

std::string DevicePanel::presetFolder(int i) const { return i < (int)fD.presets.size() ? fD.presets[i].folder : kOwnPreset; }

std::vector<ui::MenuItem> DevicePanel::presetMenu() {
  std::vector<ui::MenuItem> items;
  auto row = [this](const std::string& name, const std::string& id, int i) {
    ui::MenuItem m{name, [this, i] { applyPreset(i); }};
    m.preview = [this, i] { applyPreset(i); };  // task WLP: the arrow keys play each preset at once
    m.check = true;
    m.checked = id == fS.preset;
    return m;
  };
  const auto own = ownNames();
  const int n = (int)fD.presets.size();
  if (!own.empty()) {
    ui::MenuItem mine{"My presets"};
    for (int k = 0; k < (int)own.size(); ++k) mine.kids.push_back(row(own[k], kOwnPreset + own[k], n + k));
    items.push_back(std::move(mine));
    if (n) items.push_back({"-"});
  }
  std::string folder;
  for (int i = 0; i < n; ++i) {
    auto& p = fD.presets[i];
    if (p.folder.empty()) { folder.clear(); items.push_back(row(p.name, p.id, i)); continue; }
    if (p.folder != folder) { folder = p.folder; items.push_back(ui::MenuItem{folder}); }  // "Group|Name": one submenu per group
    items.back().kids.push_back(row(p.name, p.id, i));
  }
  if (!fHost || !fHost->ownSave || !fHost->askName) {
    if (items.empty()) items.push_back(ui::MenuItem{"No presets yet", nullptr, "", false, false, false, true});
    return items;
  }
  if (!items.empty()) items.push_back({"-"});
  // the name box stays open while the song may change under it: the panel is looked up again when it closes
  auto ask = [h = fHost, id = fS.id](const std::string& title, const std::string& first, void (DevicePanel::*then)(const std::string&)) {
    h->askName(title, first, [h, id, then](const std::string& name) {
      if (DevicePanel* p = h->panelOf ? h->panelOf(id) : nullptr) (p->*then)(OwnPresets::clean(name));
    });
  };
  const bool have = !fOwnLast.empty() && std::find(own.begin(), own.end(), fOwnLast) != own.end();
  const std::string q = "\xE2\x80\x9C" + fOwnLast + "\xE2\x80\x9D";
  if (have && fS.preset != kOwnPreset + fOwnLast) items.push_back({"Save changes to " + q, [this] { ownSave(std::string(fOwnLast)); }});
  items.push_back({"Save as my preset\xE2\x80\xA6", [ask, first = have ? fOwnLast : fD.name] { ask("Name of your preset", first, &DevicePanel::ownSave); }});
  if (have) {
    items.push_back({"Rename " + q + "\xE2\x80\xA6", [ask, first = fOwnLast] { ask("New name", first, &DevicePanel::ownRename); }});
    ui::MenuItem del{"Delete " + q, [this, nm = fOwnLast] {
      fHost->ownRemove(fS, nm);
      if (fS.preset == kOwnPreset + nm) fS.preset.clear();
      fOwnLast.clear();
      sync();
    }};
    del.danger = true;
    items.push_back(std::move(del));
  }
  return items;
}

void DevicePanel::ownSave(const std::string& name) {
  if (name.empty()) return;
  fHost->ownSave(fS, name);
  fOwnLast = name;
  fS.preset = kOwnPreset + name;
  sync();
}

void DevicePanel::ownRename(const std::string& name) {
  if (name.empty() || fOwnLast.empty()) return;
  fHost->ownRename(fS, fOwnLast, name);
  if (fS.preset == kOwnPreset + fOwnLast) fS.preset = kOwnPreset + name;
  fOwnLast = name;
  sync();
}

void DevicePanel::build() {
  height(kPanelH).padding(0).alignItems(3);
  clips = true;
  row();
  // ---- task WLP: the side rail (the web device's left column): power, the name sideways, remove
  auto* rail = add<DeviceRail>(fD.name, fD.color, &fS.on);
  rail->width(28).alignItems(1).padding(5, 0).gap(4);
  fPower = rail->add<IconButton>(IconButton::Power, [this] {
    fS.on = !fS.on;
    fPower->on = fS.on;
    fPower->invalidate();
    invalidate();
    emit("on");
  }, "On / off");
  fPower->on = fS.on;
  fPower->lit = fD.color;
  fPower->disc = true;
  fPower->width(22).height(22);
  auto* mods = rail->add<IconButton>(IconButton::Mods, [this] { if (fHost && fHost->modulators) fHost->modulators(fS.id); }, "Modulators");
  mods->width(22).height(20);
  auto vis = [this] { showVisual(!fShowVis); };
  auto par = [this] { showParams(!fShowPar); };
  fRailTwin = rail->add<TwinButton>(true, vis, par);  // only while folded: both halves are hidden then
  View* room = rail->add<View>();
  room->grow(1);
  rail->room = room;
  if (fHost && fHost->change) {
    auto* ch = rail->add<IconButton>(IconButton::Change, [this] { fHost->change(fS.id); },
                                     std::string("Change: try other ") + (fS.inst ? "instruments on this track" : "effects in this place of the chain") +
                                         ". One click swaps it, a double-click keeps it, Escape brings this one back.");
    ch->width(22).height(20);
  }
  auto* rm = rail->add<IconButton>(IconButton::Trash, [this] { if (fHost && fHost->remove) fHost->remove(fS.id); }, "Remove");
  rm->width(22).height(20);
  fName = nullptr;
  // ---- body: picture | parameters
  fBody = add<View>();
  fBody->row().padding(kPad).gap(kPad).alignItems(3);
  fPic = fBody->add<PictureView>(fD, fS, fD.type == "eq" ? 300 : kPicW, kPicH);
  fPic->onTouch = [this](const std::string& k) { sync(); emit(k); };
  fPic->onSteps = [this] { fS.preset.clear(); if (fPresetLabel) fPresetLabel->setText(presetText()); emit("steps"); };
  if (wantsLive()) {  // stage 9b: a level meter at the picture's right edge (drawn in the window's one meter pass)
    fPic->live = &fLive;
    fPic->row().justify(2).alignItems(2).padding(6);
    fMeter = fPic->add<MeterView>(MeterView::StereoBar, 8, kPicH - 40);  // below the twin button
  }
  View* side = fBody->add<ParamCard>();
  fSide = side;
  side->alignItems(0).gap(5).padding(6, 8);
  // the preset row (top left) with the tabs next to it
  View* topRow = fTopRow = side->add<View>();
  topRow->row().alignItems(1).gap(6).alignSelf(3);
  View* top = topRow->add<PresetPill>();
  top->row().alignItems(1).gap(1).padding(1, 3);
  top->add<IconButton>(IconButton::Prev, [this] { stepPreset(-1); }, "Previous preset");
  auto* pb = top->add<PresetButton>(presetText());
  pb->onStep = [this](int d) { stepPreset(d); };
  pb->onGroup = [this](int d) { stepGroup(d); };
  pb->tip = "Presets (scroll to step through them; click, then the arrow keys play them live)";
  pb->minWidth(96);
  fPresetLabel = pb->label();
  pb->onClick = [this, pb] {
    std::vector<ui::MenuItem> items = presetMenu();
    SkRect r = pb->winRect();
    pb->focus();  // after the menu closes the arrow keys keep stepping through the presets
    openMenu(*window(), items, {r.left(), r.bottom() + 2});
  };
  top->add<IconButton>(IconButton::Next, [this] { stepPreset(1); }, "Next preset");
  fTabsBar = topRow->add<View>();
  fTabsBar->row().gap(2).shrink(0);
  // the modulators (Map) at the card's top right, where the web device had its eye / pin buttons
  topRow->add<View>()->grow(1);  // pushes the rest to the right; the card is as wide as the row needs
  // the pin, at the card's top right as in the web app
  if (fHost && fHost->floatDevice) {
    const bool out = fHost->floating && fHost->floating(fS.id);
    auto* pin = topRow->add<IconButton>(IconButton::Pin, [this, out] { out ? fHost->unfloat(fS.id) : fHost->floatDevice(fS.id); },
                                      out ? "Unpin: put this device back in the device panel"
                                          : "Pin: show this device in its own window over the arrangement, so you can watch and change it while you work on other tracks");
    pin->width(22).height(20);
    pin->on = out;
    pin->lit = fD.color;
  }
  topRow->add<IconButton>(IconButton::Map, [this] { if (fHost && fHost->modulators) fHost->modulators(fS.id); }, "Modulators");
  if (hasSidechain(fD.type) && fHost && fHost->sidechainMenu) {  // which track the device listens to
    fKeyBtn = topRow->add<Button>("Sidechain", [this] { sidechainMenu(); });
    fKeyBtn->shrink(0);
    fKeyBtn->tip = "Sidechain: the track this device listens to";
  }
  for (int i = 0; i < (int)fD.tabs.size() && fD.tabs.size() > 1; ++i) {
    auto* b = fTabsBar->add<Button>(fD.tabs[i].name, [this, i] { selectTab(i); });
    b->tip = fD.tabs[i].tip;
    fTabBtns.push_back(b);
  }
  View* pagesIn = side;
  if (fD.type == "eq") {  // the band editor, with the EQ's own dials beside it
    pagesIn = side->add<View>();
    pagesIn->row().gap(8).alignItems(0);
    buildEq(pagesIn);
  }
  // pages
  for (auto& t : fD.tabs) {
    View* page = pagesIn->add<View>();
    page->row().wrap().gap(6).alignItems(0);
    for (auto& s : t.sections) {
      View* sec = page->add<View>();
      sec->gap(3);
      std::vector<const ParamDef*> ps;
      for (auto& k : s.params) if (auto* q = fD.param(k)) ps.push_back(q);
      if (t.sections.size() > 1 && !s.name.empty()) sec->add<Label>(s.name, 1, Label::Mut, 600);
      View* bodyRow = sec->add<View>();
      bodyRow->row().gap(6).alignItems(0);
      View* dialsCol = bodyRow->add<View>();
      dialsCol->gap(3);
      // dials in rows of 6 on one lit screen per row
      for (size_t i = 0; i < ps.size(); i += 6) {
        DialRow* row = dialsCol->add<DialRow>();
        row->row().padding(4, 4).gap(2);
        for (size_t j = i; j < std::min(ps.size(), i + 6); ++j) {
          const ParamDef* q = ps[j];
          Dial* d = row->addDial(q->label, fD.color, ps.size() > 6 ? 28 : 32);
          d->defaultValue = (float)q->toNorm(q->def);
          d->bipolar = q->lo < 0 && q->hi > 0;
          d->format = [q](float t) { return q->format(q->fromNorm(t)); };
          d->tip = q->label;
          d->onChange = [this, q](float t) {
            if (fSyncing) return;
            fS.v[q->k] = q->fromNorm(t);
            fS.preset.clear();
            fPic->invalidate();
            emit(q->k);
          };
          d->onPress = [this, q] { if (fHost && fHost->touch) fHost->touch(fS, q->k, 0); };
          d->onRelease = [this, q] { if (fHost && fHost->touch) fHost->touch(fS, q->k, 2); };
          d->onMenu = [this, q](SkPoint at) { if (fHost && fHost->knobMenu) fHost->knobMenu(fS, q->k, at); };
          fDials.push_back({q->k, d});
        }
      }
      if (!s.choices.empty()) {
        // choices: under one row of dials, beside two (a column that wraps into more columns)
        View* cr;
        if (ps.size() > 6 || (ps.empty() && s.choices.size() > 4)) {
          cr = bodyRow->add<View>();
          cr->wrap().gap(4).height(ps.empty() ? 150 : 140);
        } else {
          cr = dialsCol->add<View>();
          cr->row().wrap().gap(4);
        }
        for (auto& k : s.choices) {
          const ChoiceDef* ch = fD.choice(k);
          if (!ch) continue;
          auto* b = cr->add<Button>(ch->label);
          b->tip = ch->label;
          if (ch->check) {
            b->toggles();
            b->onClick = [this, ch, b] {
              fS.s[ch->k] = b->on() ? "1" : "0";
              emit("c:" + ch->k);
            };
          } else {
            b->onClick = [this, ch, b] {
              std::vector<ui::MenuItem> items;
              for (auto& [v, l] : ch->opts) {
                ui::MenuItem m{l, [this, ch, v = v] { fS.s[ch->k] = v; sync(); emit("c:" + ch->k); }};
                m.check = true;
                m.checked = fS.s[ch->k] == v;
                items.push_back(m);
              }
              SkRect r = b->winRect();
              openMenu(*window(), items, {r.left(), r.bottom() + 2});
            };
          }
          fChoices.push_back({k, b});
        }
      }
    }
    fPages.push_back(page);
  }
  if (!fD.midi) {
    fGain = fBody->add<GainFader>();
    fGain->onChange = [this](float) {
      if (fSyncing) return;
      fS.v["og"] = std::round(fGain->db() * 10) / 10;
      emit("og");
    };
  }
  // the twin button lies over both halves, so it comes last
  fTwin = fBody->add<TwinButton>(false, vis, par);
  YGNodeStyleSetPositionType(fTwin->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(fTwin->node(), YGEdgeTop, 13);
  selectTab(0);
  sync();
  auto it = shownMemo().find(fS.id);
  if (it != shownMemo().end()) { fShowVis = it->second & 1; fShowPar = it->second & 2; }
  applyShown();
}

void DevicePanel::sidechainMenu() {
  auto set = [this](std::string src, bool pre) {
    fS.keySrc = std::move(src);
    fS.keyPre = pre;
    if (fD.type == "ftvs") fS.s["trig"] = fS.keySrc.empty() ? "" : "audio";  // these two start by themselves unless told to listen
    if (fD.type == "bhole") fS.s["trig"] = fS.keySrc.empty() ? "Onsets" : "Sidechain";
    sync();
    emit("sidechain");
  };
  auto items = fHost->sidechainMenu(fS, [this, set](std::string id) { set(id, fS.keySrc.empty() || fS.keyPre); });
  if (!fS.keySrc.empty()) {
    items.push_back(ui::MenuItem{"-"});
    ui::MenuItem m{"Listen before its fader and mute", [this, set] { set(fS.keySrc, !fS.keyPre); }};
    m.check = true;
    m.checked = fS.keyPre;
    items.push_back(m);
  }
  SkRect r = fKeyBtn->winRect();
  openMenu(*window(), items, {r.left(), r.bottom() + 2});
}

void DevicePanel::showVisual(bool on) { show(on, fShowPar); }
void DevicePanel::showParams(bool on) { show(fShowVis, on); }

void DevicePanel::show(bool vis, bool par) {
  if (vis == fShowVis && par == fShowPar) return;
  if (fMotion != Still) endSlide();  // a second click: go on from where it stands
  fW0 = bounds().width();
  fTwin0 = twinX();
  fPad0 = topPad();
  fGoVis = fShowVis && !vis;
  fGoPar = fShowPar && !par;
  fComeVis = vis && !fShowVis;
  fComePar = par && !fShowPar;
  fShowVis = vis;
  fShowPar = par;
  if (!fS.id.empty()) shownMemo()[fS.id] = (vis ? 1 : 0) | (par ? 2 : 0);
  if (!window() || Tween::instant || fW0 <= 0) { applyShown(); return; }
  fTwin->setShown(vis, par);
  fMotion = Fading;
  fMove.start(0, 1, now(), fGoPar ? 0.13 : fGoVis ? 0.09 : 0);
  animate();
}

float DevicePanel::twinX() const {
  // both shown: the split sits exactly on the border. One shown: the whole button moves inside that part.
  const float picW = fD.type == "eq" ? 300 : kPicW, full = 2 * TwinButton::kHalf;
  return !fShowVis ? kPad + 6 : !fShowPar ? kPad + picW - full - 6 : kPad + picW + kPad / 2 - TwinButton::kHalf;
}

float DevicePanel::topPad() const { return fShowVis ? TwinButton::kHalf - 4 : 2 * TwinButton::kHalf + 4; }  // the presets start right of the button

bool DevicePanel::tick(double now) {
  if (fMotion == Still) return false;
  if (fMotion == Fading) {
    if (fMove.running(now)) {
      const float a = 1 - fMove.at(now);
      if (fGoVis) { fPic->alpha = a; fPic->invalidate(); }
      if (fGoPar) { fSide->alpha = a; fSide->invalidate(); if (fGain) { fGain->alpha = a; fGain->invalidate(); } }
      return true;
    }
    fPic->alpha = fSide->alpha = 1;
    if (fGain) fGain->alpha = 1;
    applyShown();
    YGNodeCalculateLayout(node(), YGUndefined, YGUndefined, YGDirectionLTR);  // how wide it is going to be
    fW1 = YGNodeLayoutGetWidth(node());
    fMotion = Moving;
    fMove.start(0, 1, now, 0.2);
  }
  if (!fMove.running(now)) { endSlide(); return false; }
  slideTo(now);
  return true;
}

void DevicePanel::slideTo(double now) {
  const float k = fMove.at(now), w = fW0 + (fW1 - fW0) * k;
  width(w);
  const bool pic = fComeVis || fGoVis;  // the parameters stand right of the picture: they go along
  const float off = pic && !fComePar ? w - fW1 : 0;
  YGNodeStyleSetPosition(fSide->node(), YGEdgeLeft, off);
  if (fGain) YGNodeStyleSetPosition(fGain->node(), YGEdgeLeft, off);
  YGNodeStyleSetPosition(fTwin->node(), YGEdgeLeft, fTwin0 + (twinX() - fTwin0) * k);
  YGNodeStyleSetPadding(fTopRow->node(), YGEdgeLeft, fPad0 + (topPad() - fPad0) * k);
  if (fComeVis) fPic->alpha = k;
  if (fComePar) { fSide->alpha = k; if (fGain) fGain->alpha = k; }
  relayout();
  invalidate();
}

void DevicePanel::endSlide() {
  fMotion = Still;
  fPic->alpha = fSide->alpha = 1;
  YGNodeStyleSetPosition(fSide->node(), YGEdgeLeft, 0);
  if (fGain) { fGain->alpha = 1; YGNodeStyleSetPosition(fGain->node(), YGEdgeLeft, 0); }
  YGNodeStyleSetWidthAuto(node());
  applyShown();
}

void DevicePanel::applyShown() {
  fPic->setHidden(!fShowVis);
  fSide->setHidden(!fShowPar);
  if (fGain) fGain->setHidden(!fShowPar);
  fFolded = !fShowVis && !fShowPar;
  fBody->setHidden(fFolded);
  fTwin->setShown(fShowVis, fShowPar);
  fRailTwin->setShown(fShowVis, fShowPar);
  fRailTwin->setHidden(!fFolded);
  YGNodeStyleSetPosition(fTwin->node(), YGEdgeLeft, twinX());
  YGNodeStyleSetPadding(fTopRow->node(), YGEdgeLeft, topPad());
  if (!fS.id.empty()) shownMemo()[fS.id] = (fShowVis ? 1 : 0) | (fShowPar ? 2 : 0);
  invalidate();
  relayout();
}

// ---- Pro EQ: band chips, then the selected band's frequency / gain / width, type, on and remove
void DevicePanel::buildEq(View* side) {
  fEqBox = side->add<View>();
  fEqBox->gap(4);
  fPic->selBand = fS.bands.empty() ? -1 : 0;
  fPic->onBand = [this](int b, bool rebuild) {
    fS.preset.clear();
    if (rebuild) { fBand = b; eqBands(); }
    else if (b != fBand) selectBand(b);
    else sync();
    emit("bands");
  };
  eqBands();
}

void DevicePanel::eqLater() {  // a button inside the band area asked: rebuild after its click returns
  fEqDirty = true;
  wakeAt(now());
}

void DevicePanel::wake(double) {
  if (fEqDirty) {
    fEqDirty = false;
    eqBands();
  }
}

void DevicePanel::selectBand(int i) {
  fBand = i;
  fPic->selBand = i;
  eqBands();
}

void DevicePanel::eqBands() {
  if (!fEqBox) return;
  fEqBox->clearChildren();
  fDials.erase(std::remove_if(fDials.begin(), fDials.end(), [](auto& d) { return d.first.rfind("band.", 0) == 0; }), fDials.end());
  fBand = fS.bands.empty() ? -1 : std::clamp(fBand, 0, (int)fS.bands.size() - 1);
  fPic->selBand = fBand;
  View* chips = fEqBox->add<View>();
  chips->row().gap(2).alignItems(1);
  for (int i = 0; i < (int)fS.bands.size(); ++i) {
    auto* b = chips->add<Button>(std::to_string(i + 1), [this, i] { fBand = i; eqLater(); });
    b->tip = std::string("Band ") + std::to_string(i + 1) + ": " + bandTypeName(fS.bands[i].t);
    b->setOn(i == fBand);
    b->label()->colorFn = [i, this](const Theme& th) { return fS.bands[i].on ? eqmap::bandColor(i) : th.dis; };
    b->label()->refresh();
  }
  if (fS.bands.size() < 12)
    chips->add<IconButton>(IconButton::Plus, [this] {
      fS.bands.push_back(Band{"peaking", 1000, 1, 0, true});
      fBand = (int)fS.bands.size() - 1;
      eqLater();
      fPic->invalidate();
      emit("bands");
    }, "Add a band");
  if (fBand < 0) { relayout(); return; }
  Band& B = fS.bands[fBand];
  View* row = fEqBox->add<View>();
  row->row().gap(6).alignItems(0);
  DialRow* dr = row->add<DialRow>();
  dr->row().padding(4, 4).gap(2);
  static const ParamDef kF{"band.f", "Freq", "Hz", 20, 20000, 1000, true}, kG{"band.g", "Gain", "dB", -18, 18, 0},
      kQ{"band.q", "Q", "", 0.1, 18, 1, true};
  for (const ParamDef* q : {&kF, &kG, &kQ}) {
    Dial* d = dr->addDial(q->label, eqmap::bandColor(fBand), 32);
    d->defaultValue = (float)q->toNorm(q->def);
    d->bipolar = q == &kG;
    d->format = [q](float t) { return q->format(q->fromNorm(t)); };
    d->onChange = [this, q](float t) {
      if (fSyncing || fBand < 0) return;
      Band& b = fS.bands[fBand];
      double v = q->fromNorm(t);
      if (q->k == "band.f") b.f = v; else if (q->k == "band.g") b.g = v; else b.q = v;
      b.on = true;
      fS.preset.clear();
      fPic->invalidate();
      emit("bands");
    };
    fDials.push_back({q->k, d});
  }
  View* col = row->add<View>();
  col->gap(4);
  auto* type = col->add<Button>(bandTypeName(B.t));
  type->onClick = [this, type] {
    std::vector<ui::MenuItem> items;
    for (auto& t : kBandTypes) {
      ui::MenuItem m{bandTypeName(t), [this, t] { fS.bands[fBand].t = t; eqLater(); fPic->invalidate(); emit("bands"); }};
      m.check = true;
      m.checked = fS.bands[fBand].t == t;
      items.push_back(m);
    }
    SkRect r = type->winRect();
    openMenu(*window(), items, {r.left(), r.bottom() + 2});
  };
  auto* on = col->add<Button>("On");
  on->toggles();
  on->setOn(B.on);
  on->onClick = [this, on] { fS.bands[fBand].on = on->on(); eqLater(); fPic->invalidate(); emit("bands"); };
  col->add<Button>("Remove", [this] {
    fS.bands.erase(fS.bands.begin() + fBand);
    eqLater();
    fPic->invalidate();
    emit("bands");
  });
  sync();
  relayout();
}

void DevicePanel::sync() {
  fSyncing = true;
  if (fGain && !fGain->held()) { auto og = fS.v.find("og"); fGain->setDb(og == fS.v.end() ? 0 : og->second); }
  for (auto& [k, d] : fDials) {
    if (k.rfind("band.", 0) == 0) {
      if (fBand < 0 || fBand >= (int)fS.bands.size()) continue;
      const Band& b = fS.bands[fBand];
      double v = k == "band.f" ? b.f : k == "band.g" ? b.g : b.q;
      ParamDef q{k, "", k == "band.f" ? "Hz" : k == "band.g" ? "dB" : "", k == "band.f" ? 20. : k == "band.g" ? -18. : 0.1,
                 k == "band.f" ? 20000. : k == "band.g" ? 18. : 18., 0, k != "band.g"};
      d->setValue((float)q.toNorm(v));
      d->refresh();
      continue;
    }
    const ParamDef* q = fD.param(k);
    d->setValue((float)q->toNorm(fS.get(fD, k)));
    d->refresh();
  }
  for (auto& [k, b] : fChoices) {
    const ChoiceDef* ch = fD.choice(k);
    std::string v = fS.s.count(k) ? fS.s.at(k) : "";
    if (ch->check) b->setOn(v == "1" || v == "true");
    else {
      std::string shown = ch->label;
      for (auto& [ov, ol] : ch->opts)
        if (ov == v) shown = ch->label + ": " + ol;
      if (shown.size() > 30) {  // keep the button short; the whole text is in its tooltip
        b->tip = shown;
        size_t cut = 28;
        while (cut > 0 && (shown[cut] & 0xC0) == 0x80) --cut;  // not inside a UTF-8 character
        shown = shown.substr(0, cut) + "\xE2\x80\xA6";
      }
      b->setText(shown);
    }
  }
  if (fKeyBtn) {
    fKeyBtn->setText(fS.keySrc.empty() ? "Sidechain" : "Sidechain: " + fHost->sidechainName(fS));
    fKeyBtn->setOn(!fS.keySrc.empty());
  }
  if (fPresetLabel) fPresetLabel->setText(presetText());
  fPower->on = fS.on;
  fPower->invalidate();
  fPic->invalidate();
  fSyncing = false;
}

void DevicePanel::emit(const std::string& k) {
  if (fHost && fHost->changed) fHost->changed(fS, k);
}

void DevicePanel::setState(const DeviceState& s) {
  fS = s;
  if (fS.preset.rfind(kOwnPreset, 0) == 0) fOwnLast = fS.preset.substr(kOwnPreset.size());
  if (fEqBox) eqBands();
  sync();
  invalidate();
}

void DevicePanel::setValue(const std::string& k, double v) {
  fS.v[k] = v;
  fS.preset.clear();
  sync();
  emit(k);
}

void DevicePanel::applyPreset(int i) {
  if (i >= (int)fD.presets.size()) {
    const auto own = ownNames();
    const size_t k = (size_t)i - fD.presets.size();
    if (k < own.size() && fHost->ownApply) fHost->ownApply(fS.id, own[k]);  // (it comes back through setState)
    return;
  }
  if (i < 0) return;
  fS.apply(fD, fD.presets[i]);
  if (fEqBox) eqBands();
  sync();
  emit("preset");
}

void DevicePanel::selectTab(int i) {
  fTab = std::clamp(i, 0, (int)fPages.size() - 1);
  for (int k = 0; k < (int)fPages.size(); ++k) fPages[k]->setHidden(k != fTab);
  for (int k = 0; k < (int)fTabBtns.size(); ++k) fTabBtns[k]->setOn(k == fTab);
  updateLooks(false);
}

// the preset wheel: one step per wheel notch (or ~30 points of trackpad travel)
bool PresetButton::scroll(const ScrollEvent& e, SkPoint) {
  fAcc += std::fabs(e.dy) >= std::fabs(e.dx) ? e.dy : e.dx;
  float step = e.precise ? 30.f : 1.f;
  while (std::fabs(fAcc) >= step) {
    int d = fAcc > 0 ? -1 : 1;  // wheel up = previous
    fAcc += d * step;
    if (onStep) onStep(d);
  }
  return true;
}

bool PresetButton::key(const KeyEvent& e) {
  if (e.mods & (kPrimary | kAlt)) return ui::Button::key(e);
  if (e.key == Key::Down || e.key == Key::Up) { if (onStep) onStep(e.key == Key::Down ? 1 : -1); return true; }
  if (e.key == Key::Right || e.key == Key::Left) { if (onGroup) onGroup(e.key == Key::Right ? 1 : -1); return true; }
  return ui::Button::key(e);
}

void DevicePanel::stepGroup(int d) {
  int n = presetCount();
  if (!n) return;
  int i = std::max(0, presetIndex());
  // the group starts: index of the first preset of every group, in list order
  std::vector<int> starts;
  for (int k = 0; k < n; ++k) if (k == 0 || presetFolder(k) != presetFolder(k - 1)) starts.push_back(k);
  int g = 0;
  for (int s = 0; s < (int)starts.size(); ++s) if (starts[s] <= i) g = s;
  if (starts.size() < 2) { stepPreset(d); return; }  // one group: left / right step like up / down
  int m = (int)starts.size();
  applyPreset(starts[((g + d) % m + m) % m]);
}

void DevicePanel::stepPreset(int d) {
  int n = presetCount();
  if (!n) return;
  int i = presetIndex();
  if (i < 0) i = d > 0 ? -1 : 0;
  applyPreset(((i + d) % n + n) % n);
}

// fold = both halves hidden: only the rail with the sideways title stays (the chain closes up at once, no motion)
void DevicePanel::setFolded(bool f) {
  if (f == fFolded) return;
  show(!f, !f);
}

void DevicePanel::updateLooks(bool moving) {
  if (!fHost || !fHost->look || (moving && fFolded)) return;
  for (auto& [k, d] : fDials) {
    if (k.rfind("band.", 0) == 0) continue;  // the Pro EQ's bands have no lanes yet
    if (moving) {
      if (!d->look().lane && !d->look().mod) continue;
      bool shown = true;
      for (const View* v = d; v && v != this; v = v->parent()) shown = shown && !v->hidden();
      if (!shown) continue;
    }
    ++looksAsked;
    d->setLook(fHost->look(fS.id, k));
  }
}

bool DevicePanel::pointer(const PointerEvent& e, SkPoint) {
  if (e.kind != PointerEvent::Down || e.button != 1 || fS.inst || !fHost || !fHost->deviceMenu) return false;
  fHost->deviceMenu(fS.id, {e.x, e.y});
  return true;
}

Dial* DevicePanel::dial(const std::string& k) const {
  for (auto& [kk, d] : fDials) if (kk == k) return d;
  return nullptr;
}

// ------------------------------------------------------------------------------------------------- DeviceChain
namespace {
class ChainRow : public View {  // scrolls sideways with the wheel / trackpad
 public:
  bool scroll(const ScrollEvent& e, SkPoint) override {
    View* row = children().empty() ? nullptr : children()[0].get();
    if (!row) return false;
    float over = std::max(0.f, row->frame().width() - bounds().width());
    float d = std::fabs(e.dx) > std::fabs(e.dy) ? e.dx : e.dy;
    scrollOff.fX = std::clamp(scrollOff.x() + d, -over, 0.f);
    invalidate();
    return true;
  }
  bool hitSelf(SkPoint) const override { return true; }
};

class PluginCard : public View {
 public:
  PluginCard(DeviceHost* h, std::string id) : fHost(h), fId(std::move(id)) {}
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind != PointerEvent::Down || e.button != 1 || !fHost || !fHost->deviceMenu) return false;
    fHost->deviceMenu(fId, {e.x, e.y});
    return true;
  }

 private:
  DeviceHost* fHost;
  std::string fId;
};
}  // namespace

// task WLP: the grey arrow between the devices (the signal goes left to right)
void ChainArrow::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  float cy = b.centerY(), l = b.left() + 2, r = b.right() - 2;
  SkPaint p = line(withAlpha(x.th.ink, 0.38f), 1.5f);
  c->drawLine(l, cy, r, cy, p);
  SkPathBuilder a;
  a.moveTo(r - 4, cy - 3.5f).lineTo(r, cy).lineTo(r - 4, cy + 3.5f);
  c->drawPath(a.detach(), p);
}

// task WLP: the empty slot at the end of the chain: a dark frame with the golden-spiral sketch and "+ Add effect"
AddSlot::AddSlot(std::function<void()> click) {
  width(130).height(kPanelH).alignItems(1).justify(1);
  fBtn = add<Button>("\xEF\xBC\x8B Add effect", std::move(click));
  fBtn->height(30);
  fBtn->tip = "Add an effect after the last device";
}

void AddSlot::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  SkRRect rr = SkRRect::MakeRectXY(b, 10, 10);
  SkPaint f;
  f.setAntiAlias(true);
  f.setColor(0xff17181d);
  c->drawRRect(rr, f);
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), 10, 10), line(withAlpha(SK_ColorWHITE, 0.08f), 1));
  // the sketch: golden rectangles with their quarter arcs, very faint
  c->save();
  c->clipRRect(rr, true);
  SkPaint q = line(withAlpha(x.th.ink, 0.13f), 1);
  SkRect r = b.makeInset(6, 30);
  c->drawRect(r, q);
  float s = r.width();
  SkRect sq = SkRect::MakeXYWH(r.left(), r.bottom() - s, s, s);
  for (int i = 0; i < 5 && s > 4; ++i) {
    c->drawRect(sq, q);
    SkPathBuilder a;
    a.addArc(SkRect::MakeXYWH(sq.left() + (i % 4 == 0 || i % 4 == 3 ? 0 : -s), sq.top() + (i % 4 < 2 ? 0 : -s), 2 * s, 2 * s),
             180 + 90 * (i % 4), 90);
    c->drawPath(a.detach(), q);
    float n = s * 0.618f;
    switch (i % 4) {
      case 0: sq = SkRect::MakeXYWH(sq.right() - n, sq.top() - n, n, n); break;
      case 1: sq = SkRect::MakeXYWH(sq.left() - n, sq.top(), n, n); break;
      case 2: sq = SkRect::MakeXYWH(sq.left(), sq.bottom(), n, n); break;
      default: sq = SkRect::MakeXYWH(sq.right(), sq.bottom() - n, n, n); break;
    }
    s = n;
  }
  c->restore();
}

// ---- a device in its own window

PinnedCard::PinnedCard(const DeviceDef& d, DeviceState s, DeviceHost* host) : fD(d), fId(s.id), fHost(host) {
  row().alignItems(3).width(150).height(kPanelH);
  tip = "Bring its window to the front";
  auto* rail = add<DeviceRail>(d.name, d.color, nullptr);
  rail->width(28).alignItems(1).padding(5, 0).gap(4);
  auto* pin = rail->add<IconButton>(IconButton::Pin, [this] { fHost->unfloat(fId); }, "Unpin: put this device back here");
  pin->width(22).height(20);
  pin->on = true;
  pin->lit = d.color;
  View* text = add<View>();
  text->grow(1).shrink(1).padding(12, 8).gap(4).justify(1);
  text->add<Label>(d.name, 2, Label::Ink, 600);
  text->add<Label>("Pinned", 1, Label::Ink, 600);
  for (const char* t : {"Shown in its own", "window. Click to", "bring it to the", "front."}) text->add<Label>(t, 1, Label::Lab);
}

void PinnedCard::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(0xff0c0d11);
  c->drawRRect(SkRRect::MakeRectXY(b, 10, 10), p);
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), 10, 10), line(withAlpha(hovered() ? fD.color : SK_ColorWHITE, hovered() ? 0.5f : 0.1f), 1));
}

bool PinnedCard::pointer(const PointerEvent& e, SkPoint) {
  if (e.kind != PointerEvent::Down || e.button != 0) return false;
  fHost->raiseFloat(fId);
  return true;
}

FloatWindow::FloatWindow(const DeviceDef& d, DeviceState s, DeviceHost* host, std::string key) {
  winId = std::move(key);
  outset = 10;
  padding(5).gap(5);
  View* head = add<View>();
  head->row().alignItems(1).gap(6).height(22).padding(0, 5);
  head->add<Label>(d.name, 2, Label::Ink, 600);
  head->add<View>()->width(12);  // the track's dot is drawn here
  fTrack = head->add<Label>("", 1, Label::Lab);
  head->add<View>()->grow(1);
  const std::string id = s.id;
  auto* un = head->add<IconButton>(IconButton::Pin, [host, id] { host->unfloat(id); }, "Unpin: put this device back in the device panel");
  un->width(22).height(20);
  un->on = true;
  un->lit = d.color;
  fPanel = add<DevicePanel>(d, std::move(s), host);
}

void FloatWindow::setTrack(const std::string& name, SkColor col) {
  if (name == fTrackName && col == fCol) return;
  fTrackName = name;
  fTrack->setText(name);
  fCol = col;
  invalidate();
}

void FloatWindow::flash() {
  fFlash = true;
  fFlashEnd = -1;  // counted from the next frame: after a rest now() is old
  wakeAt(now());
  invalidate();
}

void FloatWindow::wake(double t) {
  if (!fFlash) return;
  if (fFlashEnd < 0) { fFlashEnd = t + 0.75; wakeAt(fFlashEnd); return; }
  if (t < fFlashEnd - 1e-6) { wakeAt(fFlashEnd); return; }
  fFlash = false;
  invalidate();
}

void FloatWindow::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(SkColorSetARGB(80, 0, 0, 0));
  c->drawRRect(SkRRect::MakeRectXY(b.makeOffset(0, 3).makeOutset(2, 2), 13, 13), p);
  p.setColor(0xff1b1d24);
  c->drawRRect(SkRRect::MakeRectXY(b, 12, 12), p);
  const SkRect t = fTrack->frame(), h = fTrack->parent()->frame();
  p.setColor(fCol);
  c->drawCircle(h.left() + t.left() - 10, h.centerY(), 3.5f, p);
}

void FloatWindow::paintOver(SkCanvas* c, const Ctx& x) {
  c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), 12, 12), line(fFlash ? fCol : withAlpha(SK_ColorWHITE, 0.16f), fFlash ? 2 : 1));
}

DeviceChain::DeviceChain(DeviceHost* host) : fHost(host) {
  auto* s = add<ChainRow>();
  s->clips = true;
  s->grow(1);
  fScroll = nullptr;
  fRow = s->add<View>();
  fRow->row().alignItems(0).gap(4).padding(6, 4);
  YGNodeStyleSetPositionType(fRow->node(), YGPositionTypeAbsolute);
}

DevicePanel* DeviceChain::panel(const std::string& id) const {
  for (auto* p : fPanels) if (p->state().id == id) return p;
  return nullptr;
}

void DeviceChain::setDevices(const std::vector<DeviceState>& list) {
  fRow->clearChildren();
  fPanels.clear();
  const Catalog& cat = Catalog::get();
  for (auto& s : list) {
    if (!fRow->children().empty()) fRow->add<ChainArrow>()->width(14).height(kPanelH);
    if (s.type == "vst3") {  // a plug-in: a slim card in the chain; its own panel opens from it (stage 13's PluginDevice)
      View* card = fRow->add<PluginCard>(fHost, s.id);
      card->width(150).height(214).padding(8).gap(6);
      auto nm = s.s.count("name") ? s.s.at("name") : std::string("Plug-in");
      card->add<Label>(nm, 2, Label::Ink, 600);
      card->add<Label>("VST3", 1, Label::Lab);
      DeviceState st = s;
      card->add<Button>("Open", [this, st] { if (fHost && fHost->openPlugin) fHost->openPlugin(st); })->tip = "Open " + nm;
      card->add<Button>("Remove", [this, id = s.id] { if (fHost && fHost->remove) fHost->remove(id); });
      continue;
    }
    const DeviceDef* d = cat.find(s.type, s.inst);
    if (!d) continue;
    if (fHost && fHost->floating && fHost->floating(s.id)) { fRow->add<PinnedCard>(*d, s, fHost); continue; }
    fPanels.push_back(fRow->add<DevicePanel>(*d, s, fHost));
  }
  if (!fRow->children().empty()) fRow->add<ChainArrow>()->width(14).height(kPanelH);
  fRow->add<AddSlot>([this] { if (fHost && fHost->browse) fHost->browse(false); });
  relayout();
}

void DevicePanel::setLive(float l, float r, float corr, const std::vector<int8_t>* scope) {
  if (!wantsLive()) return;
  if (fMeter) fMeter->setLevel(l, r);
  bool was = fLive.on;
  fLive.on = l > 0.0005f || r > 0.0005f;
  if (!fLive.on && !was) return;
  double t = now();
  if (t - fLiveT < 1.0 / 30 && fLive.on) return;  // the picture follows at most 30 times a second
  fLiveT = t;
  fLive.l = l;
  fLive.r = r;
  fLive.corr = corr;
  if (scope) fLive.scope = *scope; else fLive.scope.clear();
  fLive.hist.push_back(std::max(l, r));
  if (fLive.hist.size() > 120) fLive.hist.erase(fLive.hist.begin());
  if (fPic && !fFolded) fPic->invalidate();
}

}  // namespace fn::dev
