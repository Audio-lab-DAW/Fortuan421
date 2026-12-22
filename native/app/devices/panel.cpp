// Fortuan Native (task NUI stage 9): device panels (see panel.h).
#include "devices/panel.h"
#include "clips/clips.h"
#include "devices/drum_pads.h"
#include "devices/mouth_kit.h"
#include "devices/song_link.h"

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
  cursor = Cursor::Point;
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

// ------------------------------------------------------------------------------------------------- PictureView
PictureView::PictureView(const DeviceDef& d, DeviceState& s, float w, float h) : fD(d), fS(s), fPair(touchPair(d)) {
  width(w).height(h);
  if (d.inst) fInst = instPic(d.type);
  if (fInst) return;  // the grab points say what they do themselves
  tip = d.type == "arp" ? "Drag over the bars: how loud each step plays, down to silent. Drag a number under them: that step's transpose (double-click: 0)"
        : fPair.x ? "Drag the picture: " + fPair.x->label + (fPair.y ? " left/right, " + fPair.y->label + " up/down" : "") : "";
}

void PictureView::paint(SkCanvas* c, const Ctx& x) {
  PicArgs args{fD, fS, fD.color, x.th, false, live, voice ? voice() : nullptr, &x.text};
  if (fInst) {
    SkRRect rr = SkRRect::MakeRectXY(bounds(), 6, 6);
    c->save();
    c->clipRRect(rr, true);
    c->drawColor(0xff07080c);
    const SkSize z = SkSize::Make(bounds().width(), bounds().height());
    fInst->paint(c, z, args, fUi);
    paintHandles(c, z, args, handles(), fHot, fDrag);
    c->restore();
    c->drawRRect(rr, line(0x8c000000, 1));
    return;
  }
  drawPicture(c, bounds(), args);
  if (fD.type != "arp" && (fDrag || hovered()) && (fPair.x || fPair.y)) {  // numbers while touching (the page's instrument touch engine)
    std::string t;
    if (fPair.x) t += fPair.x->label + " " + fPair.x->format(fS.get(fD, fPair.x->k));
    if (fPair.y) t += (t.empty() ? "" : "   ") + fPair.y->label + " " + fPair.y->format(fS.get(fD, fPair.y->k));
    auto para = x.text.paragraph(t, x.th.fs1, withAlpha(x.th.ink, fDrag ? 0.95f : 0.6f), bounds().width() - 12);
    para->paint(c, 6, bounds().bottom() - 18);
  }
}

bool PictureView::scroll(const ScrollEvent& e, SkPoint p) {
  if (fInst && fInst->wheel && e.dy != 0) {
    std::vector<std::string> keys;
    if (fInst->wheel(fD, fS, SkSize::Make(bounds().width(), bounds().height()), p, e.dy, keys)) sent(keys);
    return true;
  }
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

std::vector<PicHandle> PictureView::handles() const {
  std::vector<PicHandle> o;
  if (fInst) fInst->handles(fD, fS, SkSize::Make(bounds().width(), bounds().height()), fUi, o);
  return o;
}

void PictureView::sent(const std::vector<std::string>& keys) {
  invalidate();
  if (onTouch) for (auto& k : keys) onTouch(k);
}

void PictureView::moveHeld(SkPoint p, float k) {
  const SkPoint d{(p.x() - fLast.x()) * k, (p.y() - fLast.y()) * k};
  const auto was = fS.v;
  const auto wasText = fS.s;
  // from the handle's own middle, so it does not jump to the pointer when it was taken at its edge
  fHeld.set(fS, {fHeld.x + d.x(), (fHeld.look == PicHandle::Line ? fLast.y() : fHeld.y) + d.y()}, d);
  if (!fHeld.part.empty()) { fPart = true; invalidate(); return; }
  std::vector<std::string> keys;
  for (auto& q : fHeld.keys) {
    if (q.rfind("c:", 0) == 0) {
      const auto a = wasText.find(q.substr(2));
      const auto b = fS.s.find(q.substr(2));
      if (b != fS.s.end() && (a == wasText.end() || a->second != b->second)) keys.push_back(q);
      continue;
    }
    const auto a = was.find(q);
    const auto b = fS.v.find(q);
    if (b != fS.v.end() && (a == was.end() || a->second != b->second)) keys.push_back(q);
  }
  if (!keys.empty()) sent(keys);
}

// the touch engine: the nearest grab point lights up under the mouse; a drag moves its values; elsewhere a click plays
bool PictureView::handlePointer(const PointerEvent& e, SkPoint p) {
  const SkSize z = SkSize::Make(bounds().width(), bounds().height());
  std::vector<std::string> keys;
  if (e.kind == PointerEvent::Down) pressAt = p;
  if (fInst->pads && !fHeard) {
    bool mute = false;
    const int i = pads::hit(z, p, mute);
    if (e.kind == PointerEvent::Move && i != fUi.hover) { fUi.hover = i; invalidate(); }
    if (e.kind != PointerEvent::Down || e.button != 0 || i < 0) return false;
    if (onPad) onPad(i, mute, e.clicks);
    if (!mute && onHear) { fHeard = true; onHear(fHeardPitch = 36 + i, true); }
    return true;
  }
  if (e.kind == PointerEvent::Down) {
    if (e.button == 1 && !fDrag && fInst->right && fInst->right(fD, fS, z, p, keys)) { sent(keys); return true; }
    if (e.button != 0) return false;
    if (fUi.draw) {
      fDrag = fPen = true;
      if (penDown(fD, fS, fUi, z, p, keys)) sent(keys);
      return true;
    }
    if (e.clicks == 2 && fInst->twice && fInst->twice(fD, fS, z, p, keys)) { sent(keys); return true; }
    auto hs = handles();
    int i = handleAt(hs, p);
    const bool beside = i < 0;
    if (beside && fInst->jump != InstPic::No) {
      float best = 1e9f;
      for (int k = 0; k < (int)hs.size(); ++k) {
        const float far = SkPoint::Distance({hs[k].x, hs[k].look == PicHandle::Line ? p.y() : hs[k].y}, p);
        if (far < best) { best = far; i = k; }
      }
    }
    PicHandle taken;
    if (i < 0 && fInst->press && fInst->press(fD, fS, z, p, taken)) {
      fHeld = std::move(taken);
      fHot = fHeld.id;
      fDrag = true;
      fLast = p;
      if (fHeld.look == PicHandle::Throw) fUi.pts = {p, p};
      if (fHeld.button) { fHeld.set(fS, {1, 0}, {0, 0}); sent(fHeld.keys); }
      if (fHeld.now) {
        fHeld.x = p.x();
        fHeld.y = p.y();
        moveHeld(p, 1);
      }
      invalidate();
      return true;
    }
    if (i < 0) {
      const bool tapped = fInst->tap && fInst->tap(fD, fS, z, p, keys);
      if (tapped) sent(keys);
      const int note = fInst->pitchAt ? fInst->pitchAt(fS, z, p) : tapped ? -1 : fInst->hearPitch;
      if (!fInst->hear || !onHear || note < 0) return tapped;
      fHeard = true;
      onHear(fHeardPitch = note, true);
      return true;
    }
    fHeld = hs[i];
    fHot = fHeld.id;
    fDrag = true;
    fLast = p;
    if (fD.type == "kick") fUi.span = std::max(.12, fS.get(fD, "len") * 1.08);  // the time axis stands still while a dot moves
    if (onHold) for (auto& k : fHeld.keys) if (k.rfind("c:", 0) != 0) onHold(k, 0);
    if (beside && fInst->jump != InstPic::Near) {  // it comes to the pointer
      fLast = {fHeld.x, fInst->jump == InstPic::Across || fHeld.look == PicHandle::Line ? p.y() : fHeld.y};
      moveHeld(p, 1);
    }
    if (fInst->during && onHear) onHear(fHeardPitch = fInst->hearPitch, true);
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move) {
    if (fPen) { if (penMove(fD, fS, fUi, z, p, keys)) sent(keys); return true; }
    if (fHeard) return true;
    if (fDrag && fHeld.look == PicHandle::Throw) { fUi.pts = {fLast, p}; invalidate(); return true; }
    if (fDrag && fHeld.button) return true;
    if (fDrag) {
      moveHeld(p, (e.mods & kShift) ? 0.1f : 1.f);  // Shift = fine, as on a dial
      return true;
    }
    auto hs = handles();
    const int i = handleAt(hs, p);
    const std::string hot = i < 0 ? "" : hs[i].id;
    if (hot != fHot) { fHot = hot; invalidate(); }
    return false;
  }
  if (e.kind != PointerEvent::Up) return false;
  if (fHeard) { fHeard = false; onHear(fHeardPitch, false); return true; }
  if (!fDrag) return false;
  fDrag = false;
  if (fPen) {
    fPen = false;
    const bool more = penUp(fD, fS, fUi, keys);
    if (more) sent(keys);
    keys.assign(1, fD.type == "kick" ? "drawn" : "fd");  // the kick is made anew; the Fractal has been playing it all along
    sent(keys);
  } else {
    fUi.span = 0;
    if (fHeld.button) { fHeld.set(fS, {0, 0}, {0, 0}); sent(fHeld.keys); }
    if (fHeld.look == PicHandle::Throw) { fUi.pts.clear(); fHeld.set(fS, p, {p.x() - fLast.x(), p.y() - fLast.y()}); fPart = true; }
    if (onHold) for (auto& k : fHeld.keys) if (k.rfind("c:", 0) != 0) onHold(k, 2);
    if (fPart) sent({fHeld.part});
    fPart = false;
    if (fInst->during && onHear) onHear(fHeardPitch, false);
  }
  if ((fD.type == "kick" || fInst->after || fHeld.hear) && onHear) { onHear(fInst->hearPitch, true); onHear(fInst->hearPitch, false); }  // hear what changed
  invalidate();
  return true;
}

bool PictureView::pointer(const PointerEvent& e, SkPoint p) {
  if (fInst) return handlePointer(e, p);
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
    const auto& k = children();
    if (k.size() < 3) return;
    SkRect fr = k[2]->frame();
    float top = fr.top(), bot = fr.bottom();
    float room = bot - top - 12;
    if (room < 20) return;
    auto para = x.text.paragraph(fName, x.th.fs2, withAlpha(0xffe6e8ee, *fOn ? 1.f : 0.45f), 1000, true);
    float w = std::min(para->getMaxIntrinsicWidth(), room), h = para->getHeight();
    c->save();
    float cy = (top + bot) / 2;
    c->translate(b.centerX() - h / 2, cy + w / 2);
    c->rotate(-90);
    c->clipRect(SkRect::MakeWH(w, h));
    para->paint(c, 0, 0);
    c->restore();
  }
  std::string describe() const override { return "rail " + fName; }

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
  auto* rail = add<DeviceRail>(fS.pad >= 0 ? "Kick in " + pads::noteName(fS.pad) : fD.name, fD.color, &fS.on);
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
  auto vis = [this] { showVisual(!fShowVis); };
  auto par = [this] { showParams(!fShowPar); };
  fRailTwin = rail->add<TwinButton>(true, vis, par);  // only while folded: both halves are hidden then
  View* room = rail->add<View>();
  room->grow(1);
  auto* rm = rail->add<IconButton>(IconButton::Trash, [this] { if (fHost && fHost->remove) fHost->remove(fS.id); }, "Remove");
  rm->width(22).height(20);
  fName = nullptr;
  // ---- body: picture | parameters
  fBody = add<View>();
  fBody->row().padding(kPad).gap(kPad).alignItems(3);
  const InstPic* ip = fD.inst ? instPic(fD.type) : nullptr;
  fPic = fBody->add<PictureView>(fD, fS, fD.type == "eq" ? 300 : ip ? ip->width : kPicW, kPicH);
  fPic->onTouch = [this](const std::string& k) {
    if (k.rfind("menu:", 0) == 0) {
      const SkRect r = fPic->winRect();
      if (const ChoiceDef* ch = fD.choice(k.substr(5))) choiceMenu(ch, {r.left() + fPic->pressAt.x(), r.top() + fPic->pressAt.y()});
      return;
    }
    if (fPic->inst() && !fS.preset.empty()) fS.preset.clear();
    if (fD.type == "kick" && (k == "pc" || k == "ac")) { sync(); return; }  // the pen is still down: the kick is made anew when it lifts
    sync();
    emit(k);
  };
  fPic->onHold = [this](const std::string& k, int phase) { if (fHost && fHost->touch) fHost->touch(fS, k, phase); };
  fPic->onHear = [this](int pitch, bool on) { if (fHost && fHost->hear) fHost->hear(fS.pad >= 0 ? 36 + fS.pad : pitch, on); };
  if (fD.inst && hearsVoice(fD.type)) fPic->voice = [this] { return voiceNow(); };
  fPic->onPad = [this](int pad, bool mute, int clicks) {
    if (mute) {
      pads::setMuted(fS, pad, !pads::muted(fS, pad));
      padsChanged("pad:mute:" + std::to_string(pad));
    } else if (pad != pads::selected(fS)) {
      pads::select(fS, pad);
      sync();
      emit("psel");
    }
  };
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
  if (fPic->inst() && fPic->inst()->pen) buildPen(topRow);
  if (fPic->inst() && fPic->inst()->pads) buildPads(topRow);
  if (fD.inst && fD.type == "vxsyn") buildVoice(topRow);
  if (fD.inst && fD.type == "vxkit") {
    View* row = side->add<View>();
    row->row().gap(4).alignItems(1).shrink(0);
    buildVoice(row);
  }
  // the modulators (Map) at the card's top right, where the web device had its eye / pin buttons
  topRow->add<View>()->grow(1);  // pushes the rest to the right; the card is as wide as the row needs
  if (fS.pad < 0) topRow->add<IconButton>(IconButton::Map, [this] { if (fHost && fHost->modulators) fHost->modulators(fS.id); }, "Modulators");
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
    if (fD.inst && fD.type == "cortex" && &t == &fD.tabs.front()) buildMic(page);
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
        if (ps.size() > 6 || (ps.empty() && s.choices.size() > 4) || s.choices.size() > 6) {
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
              if (ch->action()) { act(*ch); return; }
              const SkRect r = b->winRect();
              choiceMenu(ch, {r.left(), r.bottom() + 2});
            };
          }
          fChoices.push_back({k, b});
        }
      }
    }
    fPages.push_back(page);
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

// the list of a choice's values
void DevicePanel::choiceMenu(const ChoiceDef* ch, SkPoint at) {
  std::vector<ui::MenuItem> items;
  const bool sample = fD.inst && ch->k == "buf";
  auto opts = ch->opts;
  if (sample && fHost && fHost->samples) {  // the song's own audio, before "Load a file"
    auto own = fHost->samples();
    opts.insert(opts.end() - 1, own.begin(), own.end());
  }
  for (auto& [v, l] : opts) {
    ui::MenuItem m{l, [this, ch, sample, v = v] {
      if (ch->presets()) {  // the instrument's preset list
        for (int i = 0; i < (int)fD.presets.size(); ++i) if (fD.presets[i].id == v) applyPreset(i);
        return;
      }
      fS.s[ch->k] = v;
      if (sample && v == "@load") {
        if (!fHost || !fHost->loadSample) return;
        fHost->loadSample([this, w = std::weak_ptr<int>(fAlive)](const std::string& id) {
          if (w.expired()) return;
          fS.s["buf"] = id;
          sync();
          emit("c:buf");
        });
        return;
      }
      if (fD.type == "sampler" && ch->k == "mode" && v == "classic") fS.s["loop"] = "1";  // Classic loops by itself
      if (fD.type == "sfx" && ch->k == "kind") fS.nest["pc"] = fS.nest["ac"] = fm::Value();  // a new effect has its own curves
      if (pads::own(ch->k)) { fS.preset.clear(); pads::typed(fS); }
      sync();
      emit("c:" + ch->k);
    }};
    m.check = true;
    m.checked = (ch->presets() ? fS.preset : fS.s[ch->k]) == v;
    items.push_back(m);
  }
  openMenu(*window(), items, at);
}

// a button that does something at once: the words Proxima Centauri speaks, State B and the way to it (Quasar, Proxima Centauri)
void DevicePanel::act(const ChoiceDef& ch) {
  const std::string& what = ch.opts[0].first;
  if (what == "@type") {
    if (!window()) return;
    ui::askText(*window(), ch.label, fS.s[ch.k], [this, k = ch.k](const std::string& n) {
      size_t cut = std::min<size_t>(n.size(), 200);
      while (cut > 0 && cut < n.size() && (n[cut] & 0xC0) == 0x80) --cut;  // not inside a UTF-8 character
      fS.s[k] = n.substr(0, cut);
      fS.preset.clear();
      sync();
      emit("c:" + k);
    });
  } else if (what == "@setb") {  // these settings become the other end of Morph
    fS.nest["b"] = stateB(fS);
    sync();
    emit("b");
  } else if (what == "@ab" && fS.nest.count("b")) {  // from one end to the other
    fS.v["morph"] = fS.get(fD, "morph") >= 50 ? 0 : 100;
    sync();
    emit("morph");
  }
}

// ---- the microphone: Sing Synth, Mouth Kit, Cortex (files/voice_in.h)
namespace {
std::string shortText(const std::string& s, size_t n) {
  if (s.size() <= n) return s;
  while (n > 0 && (s[n] & 0xC0) == 0x80) --n;  // not inside a UTF-8 character
  return s.substr(0, n) + "\xE2\x80\xA6";
}
}  // namespace

class DevicePanel::MicLevel : public View {
 public:
  void set(float db) {
    const float v = std::clamp((db + 60) / 60, 0.f, 1.f);
    if (std::fabs(v - fV) < .004f) return;
    fV = v;
    invalidate();
  }
  void paint(SkCanvas* c, const Ctx&) override {
    const SkRect r = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(0xff0a0b0e);
    c->drawRoundRect(r, 3, 3, p);
    if (fV <= 0) return;
    c->save();
    c->clipRect(SkRect::MakeWH(r.width() * fV, r.height()));
    p.setColor(fV > .94f ? 0xffff5a50 : fV > .8f ? 0xfff5c84c : 0xff3ecf8e);
    c->drawRoundRect(r, 3, 3, p);
    c->restore();
  }
  std::string describe() const override { return "microphone level"; }

 private:
  float fV = 0;
};

Button* DevicePanel::addVoice(View* to, VoiceAsk what, const char* text, const char* tip) {
  auto* b = to->add<Button>(text);
  b->onClick = [this, b, what] {
    if (!fHost || !fHost->voiceAsk) return;
    const SkRect r = b->winRect();
    fHost->voiceAsk(fS, what, {r.left(), r.bottom() + 2});
  };
  b->tip = tip;
  b->shrink(0);
  fVoice.push_back({what, b});
  return b;
}

Button* DevicePanel::voiceButton(VoiceAsk what) const {
  for (auto& [w, b] : fVoice) if (w == what) return b;
  return nullptr;
}

void DevicePanel::buildVoice(View* row) {
  if (fD.type == "vxsyn") {
    addVoice(row, VoiceAsk::Listen, "Listen", "Turn the microphone on and play the synth with your voice. The input comes from Settings > Audio. Use headphones");
    return;
  }
  addVoice(row, VoiceAsk::Listen, "Listen", "Turn the microphone on and play the kit by beatboxing. The input comes from Settings > Audio. Use headphones");
  addVoice(row, VoiceAsk::Target, "Plays this kit", "Which sounds the hits play: this kit's own pads, or another instrument track (a Drum kit, say). The take is written on that track");
  addVoice(row, VoiceAsk::Teach, "Teach kick", "Teach this pad your own sound: make it 8 times into the microphone. Kept for you in every project");
  addVoice(row, VoiceAsk::Forget, "Forget pad", "Forget what this pad learned");
  addVoice(row, VoiceAsk::ForgetAll, "Forget all", "Forget every pad's taught sounds");
}

void DevicePanel::buildMic(View* page) {
  View* sec = page->add<View>();
  sec->gap(4).width(196).shrink(0);
  sec->add<Label>("Microphone", 1, Label::Mut, 600);
  addVoice(sec, VoiceAsk::Input, "System default", "The input Fortuan listens to and records from (the same as in Settings > Audio)");
  addVoice(sec, VoiceAsk::Channel, "Channel: 1 and 2", "Which channel of the input: a microphone on input 1 is channel 1");
  View* row = sec->add<View>();
  row->row().gap(4);
  addVoice(row, VoiceAsk::Test, "Test", "Opens the input for 8 seconds and shows its level");
  addVoice(row, VoiceAsk::Listen, "Listen", "Cortex plays from this input. Press it again and the notes play it");
  fMicLevel = sec->add<MicLevel>();
  fMicLevel->height(8).alignSelf(3);
  fMicLine = sec->add<Label>("", 0, Label::Mut);
  fMicLine->height(40).alignSelf(3);
}

void DevicePanel::voiceChanged(bool shows) {
  if (fVoice.empty()) return;
  const VoiceLive* v = voiceNow();
  static const VoiceLive none;
  if (!v) v = &none;
  if (shows) fPic->invalidate();
  if (shows && fMicLevel) fMicLevel->set(v->on || v->testing ? (float)v->level : -120);
  const bool kit = fD.type == "vxkit";
  const int pad = kit ? mouth::selected(fS) : 0;
  int all = 0;
  for (int n : v->known) all += n;
  std::string sig = std::to_string(v->on) + std::to_string(v->testing) + "/" + std::to_string(v->teach) + "/" + std::to_string(v->taught) + "/" + std::to_string(pad) + "/" +
                    std::to_string(v->known[pad]) + "/" + std::to_string(all) + "/" + std::to_string(v->tone) + v->plays + "|" + v->line + "|" + v->input + "|" + v->channel;
  if (sig == fVoiceShown) return;
  fVoiceShown = std::move(sig);
  for (auto& [what, b] : fVoice) {
    switch (what) {
      case VoiceAsk::Listen:
        b->setText(v->on ? "Listening" : "Listen");
        b->setOn(v->on);
        break;
      case VoiceAsk::Teach:
        b->setText(v->teach >= 0 ? "Teaching " + std::to_string(v->taught) + "/" + std::to_string(VoiceLive::kTeach) : std::string("Teach ") + mouth::name(pad));
        b->setOn(v->teach >= 0);
        break;
      case VoiceAsk::Forget: b->setEnabled(v->known[pad] > 0); break;
      case VoiceAsk::ForgetAll: b->setEnabled(all > 0); break;
      case VoiceAsk::Target: b->setText(v->plays.empty() ? "Plays this kit" : "Plays " + shortText(v->plays, 18)); break;
      case VoiceAsk::Test:
        b->setText(v->testing ? "Stop test" : "Test");
        b->setOn(v->testing);
        break;
      case VoiceAsk::Input: b->setText(shortText(v->input.empty() ? "System default" : v->input, 26)); break;
      case VoiceAsk::Channel: b->setText("Channel: " + (v->channel.empty() ? std::string("1 and 2") : v->channel)); break;
    }
  }
  if (!fMicLine) return;
  fMicLine->setText(v->line);
  if (v->tone == VoiceLive::Plain) fMicLine->setRole(Label::Mut);
  else fMicLine->setColor(v->tone == VoiceLive::Good ? 0xff7fd99a : v->tone == VoiceLive::Warn ? 0xfff5c84c : 0xffff7a70);
}

void DevicePanel::buildPads(View* top) {
  View* row = top->add<View>();
  row->row().gap(2).shrink(0);
  fPadName = row->add<Button>("", [this] {
    if (!window()) return;
    ui::askText(*window(), "Rename pad", pads::name(fS, pads::selected(fS)), [this](const std::string& n) {
      if (n.empty()) return;
      size_t cut = std::min<size_t>(n.size(), 18);
      while (cut > 0 && cut < n.size() && (n[cut] & 0xC0) == 0x80) --cut;  // not inside a UTF-8 character
      pads::rename(fS, n.substr(0, cut));
      padsChanged("pad:name");
    });
  });
  fPadName->tip = "The pad the dials belong to. Click to rename it";
  fPadStack = row->add<Button>("+ Kick designer", [this] { pads::stackKick(fS); padsChanged("pads"); });
  fPadStack->tip = "Put a Kick designer on the C3 kick pad";
  auto* def = row->add<Button>("Default kit", [this] { pads::reset(fS); padsChanged("pads"); });
  def->tip = "Put the default sounds back on all 16 pads";
}

void DevicePanel::padsChanged(const std::string& key) {
  fS.preset.clear();
  sync();
  emit(key);
}

void DevicePanel::buildPen(View* top) {
  View* row = top->add<View>();
  row->row().gap(2).shrink(0);
  if (fPic->inst()->modes) {
    Button* m[2];
    for (int i = 0; i < 2; ++i) {
      m[i] = row->add<Button>(i ? "Amp" : "Pitch");
      m[i]->tip = i ? "The picture shows and shapes the kick's level" : "The picture shows and shapes the kick's pitch";
    }
    m[0]->setOn(true);
    auto pick = [this, a = m[0], b = m[1]](bool amp) {
      fPic->ui().amp = amp;
      a->setOn(!amp);
      b->setOn(amp);
      sync();
    };
    m[0]->onClick = [pick] { pick(false); };
    m[1]->onClick = [pick] { pick(true); };
  }
  auto* draw = row->add<Button>("Draw");
  draw->toggles();
  draw->tip = fD.type == "kick" ? "Draw the curve on the picture. Without it, drag the dots"
                                : "Draw anything from left to right on the picture and it is played as you draw. Without it, drag the dots and lines";
  draw->onClick = [this, draw] { fPic->ui().draw = draw->on(); fPic->invalidate(); };
  fPenReset = row->add<Button>("Reset", [this] {
    std::vector<std::string> keys;
    if (!penReset(fD, fS, fPic->ui(), keys)) return;
    fS.preset.clear();
    sync();
    emit("drawn");
  });
  fPenReset->tip = "Forget what was drawn: the dials set the curve again";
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

void DevicePanel::showVisual(bool on) { fShowVis = on; applyShown(); }
void DevicePanel::showParams(bool on) { fShowPar = on; applyShown(); }
void DevicePanel::applyShown() {
  fPic->setHidden(!fShowVis);
  fSide->setHidden(!fShowPar);
  fFolded = !fShowVis && !fShowPar;
  fBody->setHidden(fFolded);
  fTwin->setShown(fShowVis, fShowPar);
  fRailTwin->setShown(fShowVis, fShowPar);
  fRailTwin->setHidden(!fFolded);
  // both shown: the split sits exactly on the border. One shown: the whole button moves inside that part.
  const InstPic* ip = fPic->inst();
  const float picW = fD.type == "eq" ? 300 : ip ? ip->width : kPicW, full = 2 * TwinButton::kHalf;
  float x = !fShowVis ? kPad + 6 : !fShowPar ? kPad + picW - full - 6 : kPad + picW + kPad / 2 - TwinButton::kHalf;
  YGNodeStyleSetPosition(fTwin->node(), YGEdgeLeft, x);
  // the presets start right of the button
  YGNodeStyleSetPadding(fTopRow->node(), YGEdgeLeft, fShowVis ? TwinButton::kHalf - 4 : full + 4);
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
    std::string v = ch->presets() ? fS.preset : fS.s.count(k) ? fS.s.at(k) : "";
    if (ch->check) b->setOn(v == "1" || v == "true");
    else {
      std::string shown = ch->label;
      if (ch->action()) {
        if (!v.empty()) shown += ": " + v;
        if (ch->opts[0].first == "@ab") {
          const bool has = fS.nest.count("b");
          b->setEnabled(has);
          shown = has && fS.get(fD, "morph") >= 50 ? "A/B: B" : "A/B: A";
        }
      }
      for (auto& [ov, ol] : ch->opts)
        if (ov == v) shown = ch->label + ": " + ol;
      if (fD.inst && k == "buf" && !v.empty() && v[0] != '@') {  // the song's own audio
        shown = ch->label + ": your audio";
        if (fHost && fHost->samples) for (auto& [id, name] : fHost->samples()) if (id == v) shown = ch->label + ": " + name;
      }
      if (shown.size() > 30) {  // keep the button short; the whole text is in its tooltip
        b->tip = shown;
        size_t cut = 28;
        while (cut > 0 && (shown[cut] & 0xC0) == 0x80) --cut;  // not inside a UTF-8 character
        shown = shown.substr(0, cut) + "\xE2\x80\xA6";
      }
      b->setText(shown);
    }
  }
  if (fPadName) {
    const int i = pads::selected(fS);
    fPadName->setText(pads::name(fS, i) + "  " + pads::noteName(i));
    fPadStack->setHidden(pads::kickPad(fS) >= 0);
    for (auto& [k, b] : fChoices) if (k == "pad:kp") b->setHidden(fS.s["pad:type"] != "kick");
  }
  if (fKeyBtn) {
    fKeyBtn->setText(fS.keySrc.empty() ? "Sidechain" : "Sidechain: " + fHost->sidechainName(fS));
    fKeyBtn->setOn(!fS.keySrc.empty());
  }
  voiceChanged();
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
  const int pad = fPadName ? pads::selected(fS) : -1;
  fS = s;
  if (fS.preset.rfind(kOwnPreset, 0) == 0) fOwnLast = fS.preset.substr(kOwnPreset.size());
  if (pad >= 0 && pad != pads::selected(fS)) pads::select(fS, pad);  // the pad being worked on stays (undo, another screen)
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
  fShowVis = fShowPar = !f;
  applyShown();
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

void DevicePanel::eachDial(const std::function<void(const std::string&, const Dial*)>& f) const {
  for (auto& [k, d] : fDials) {
    bool shown = true;
    for (const View* v = d; v && v != this; v = v->parent()) shown = shown && !v->hidden();
    if (shown) f(k, d);
  }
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
