// Fortuan Native (task NUI stage 9): device panels (see panel.h).
#include "scene.h"
#include "core/ui/materials.h"
#include "devices/pic_controls.h"
#include "devices/note_lengths.h"
#include "devices/panel.h"
#include "arrange/float_glass.h"
#include "devices/add_sketch.h"
#include "devices/cast.h"
#include "devices/choice_strip.h"
#include "devices/corner.h"
#include "devices/main_dials.h"
#include "devices/melt_places.h"

#include "devices/train_box.h"
#include "devices/plug_face.h"
#include "devices/dev_mods.h"
#include "devices/duck.h"
#include "devices/family.h"
#include "clips/clips.h"
#include "devices/drum_pads.h"
#include "devices/mouth_kit.h"
#include "devices/song_link.h"

#include "devices/eq.h"
#include "devices/gauge.h"
#include "devices/own_presets.h"
#include "devices/preset_wheel.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <tuple>
#include <unordered_map>
#include <utility>

#include "core/safe_text.h"
#include "core/text.h"
#include "devices/track_pick.h"
#include "devices/design.h"
#include "devices/pic_switch.h"
#include "devices/pic_tools.h"
#include "devices/vol_shape.h"
#include "mixer/mixer.h"
#include "pianoroll/note_ops.h"
#include "include/core/SkCanvas.h"
#include "include/effects/SkDashPathEffect.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/utils/SkParsePath.h"
#include "modules/skparagraph/include/Paragraph.h"
#include "song/engine.h"
#include "core/ui/flat.h"
#include "core/ui/win_tab.h"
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
  Lit light(this, c, x);
  if (fIcon == Difference && on) light.lamp(b, x.th.accentFill);
  light.ready();
  SkColor ink = on && lit ? pageC(lit) : (hovered() ? x.th.ink : x.th.lab);
  if (hovered() || fDown) {
    SkPaint bg;
    bg.setAntiAlias(true);
    bg.setColor(withAlpha(x.th.ink, fDown ? 0.16f : 0.08f));
    if (!disc || x.th.flat) c->drawRRect(cornered(b, 3), bg);
  }
  if (disc && !x.th.flat) {  // the web rail's round buttons: a dark face with a hairline, lighter on hover (the flat look: the sign alone)
    SkPaint f;
    f.setAntiAlias(true);
    f.setColor(fDown ? pageC(0xff3a3d47) : hovered() ? pageC(0xff33363f) : pageC(0xff272930));
    float rad = std::min(b.width(), b.height()) / 2 - 0.5f;
    c->drawCircle(b.centerX(), b.centerY(), rad, f);
    c->drawCircle(b.centerX(), b.centerY(), rad, line(withAlpha(pageC(SK_ColorWHITE), 0.1f), 1));
  }
  SkRect r = SkRect::MakeXYWH(b.centerX() - 5.5f, b.centerY() - 5.5f, 11, 11);
  if (word) {
    const SkFont f = x.text.inter(600, 9);
    const std::string w = word;
    r.offset(0, -4.5f);
    SkPaint t;
    t.setAntiAlias(true);
    t.setColor(ink);
    utf8::draw(c, w, b.centerX() - utf8::width(f, w) / 2, r.centerY() + 12.5f, f, t);
  }
  SkPaint p = line(ink, 1.5f);
  switch (fIcon) {
    case Power: {
      SkPathBuilder a;
      a.addArc(r, -60, 300);
      c->drawPath(a.detach(), p);
      c->drawLine(r.centerX(), r.top() - 1, r.centerX(), r.centerY(), p);
      if (on && lit && !x.th.flat) {
        SkPaint g;
        g.setAntiAlias(true);
        g.setColor(withAlpha(lit, 0.25f));
        c->drawCircle(r.centerX(), r.centerY(), 8, g);
      }
      break;
    }
    case Map: drawMapIcon(c, r.makeOutset(1, 0), ink, 1.3f); break;
    case Difference: {  // the Greek delta; lit while only the difference is heard
      SkPathBuilder a;
      a.moveTo(r.centerX(), r.top() + 0.5f).lineTo(r.right(), r.bottom() - 0.5f).lineTo(r.left(), r.bottom() - 0.5f).close();
      if (on) {
        SkPaint g;
        g.setAntiAlias(true);
        g.setColor(x.th.accentFill);
        c->drawRRect(cornered(b, 5), g);
        light.edge(b, ctlCorner(5), true);
      }
      SkPaint q = line(on ? x.th.onAccent : ink, 1.5f);
      q.setStrokeJoin(SkPaint::kRound_Join);
      c->drawPath(a.detach(), q);
      break;
    }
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
    case Similar:
      pads::drawSimilar(c, r.makeInset(0.5f, 1.5f), ink, 1.4f);
      if (steps) for (const int s : {-1, 1}) pads::drawChevron(c, {b.centerX() + s * 13.f, b.centerY()}, s, hovered() && fPart == s ? x.th.ink : x.th.mut, 1.2f);
      break;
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
    case Save: {  // a floppy disk
      const SkPaint q = line(ink, 1.3f);
      SkPathBuilder a;
      a.moveTo(r.left(), r.top()).lineTo(r.right() - 2.5f, r.top()).lineTo(r.right(), r.top() + 2.5f).lineTo(r.right(), r.bottom())
          .lineTo(r.left(), r.bottom()).close();
      a.moveTo(r.left() + 3, r.top()).lineTo(r.left() + 3, r.top() + 3.5f).lineTo(r.right() - 3.5f, r.top() + 3.5f).lineTo(r.right() - 3.5f, r.top());
      a.moveTo(r.left() + 2.5f, r.bottom()).lineTo(r.left() + 2.5f, r.top() + 6.5f).lineTo(r.right() - 2.5f, r.top() + 6.5f).lineTo(r.right() - 2.5f, r.bottom());
      c->drawPath(a.detach(), q);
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
    case Remotes: {  // four small dials
      SkPaint q = line(ink, 1.2f);
      const float a = r.left() + 2.4f, b2 = r.left() + 8.6f, t = r.top() + 2.4f, u = r.top() + 8.6f;
      for (SkPoint o : {SkPoint{a, t}, {b2, t}, {a, u}, {b2, u}}) c->drawCircle(o, 2.2f, q);
      c->drawLine(a, t, a, t - 1.8f, q);
      c->drawLine(b2, t, b2 + 1.2f, t - 1.2f, q);
      c->drawLine(a, u, a - 1.3f, u + 1.2f, q);
      c->drawLine(b2, u, b2 + 1.8f, u, q);
      break;
    }
    case Mods: {  // the modulators: a dot that sends an arrow
      SkPaint q = line(ink, 1.5f), d;
      d.setAntiAlias(true);
      d.setColor(ink);
      const float y = r.centerY();
      c->drawCircle(r.left() + 1.5f, y, 2.8f, d);
      c->drawLine(r.left() + 5, y, r.right() + 1, y, q);
      SkPathBuilder a;
      a.moveTo(r.right() - 2, y - 3).lineTo(r.right() + 1, y).lineTo(r.right() - 2, y + 3);
      c->drawPath(a.detach(), q);
      break;
    }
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
  if (count > 0) {
    auto t = x.text.paragraph(std::to_string(count), 9, ink, 20);
    t->paint(c, b.right() - t->getLongestLine(), b.bottom() - t->getHeight() + 3);
  }
}

bool IconButton::pointer(const PointerEvent& e, SkPoint p) {
  if (e.button == 1 && onRight) {
    if (e.kind == PointerEvent::Down) onRight();
    return true;
  }
  if (steps) {
    const int part = p.x() < bounds().centerX() - 7 ? -1 : p.x() > bounds().centerX() + 7 ? 1 : 0;
    if (part != fPart) { fPart = part; invalidate(); }
  }
  if (e.button != 0) return false;
  if (e.kind == PointerEvent::Down) { fDown = true; invalidate(); return true; }
  if (e.kind == PointerEvent::Up && fDown) {
    fDown = false;
    shift = e.mods & kShift;
    dir = shift || (steps && fPart < 0) ? -1 : 1;
    invalidate();
    if (!bounds().contains(p.x(), p.y())) return true;
    if (onAlt && (e.mods & kAlt)) onAlt();
    else if (onClick) onClick();
    return true;
  }
  return fDown;
}

// ------------------------------------------------------------------------------------------------- PictureView
PictureView::PictureView(const DeviceDef& d, DeviceState& s, float w, float h) : fD(d), fS(s), fPair(touchPair(d)) {
  screen = true;
  width(w).height(h);
  if (d.type == "eq") fEq = std::make_unique<EqGraph>();
  if (d.type == "duck") fDuck = std::make_unique<DuckGraph>();
  fInst = ownPic(d.type, d.inst);
  if (d.type == "arp") tip = "Drag over the bars: how loud each step plays, down to silent. Drag a number under them: that step's transpose (double-click: 0)";
  if (fInst) return;  // the grab points say what they do themselves
  tip = fPair.x ? "Drag the picture: " + fPair.x->label + (fPair.y ? " left/right, " + fPair.y->label + " up/down" : "") : "";
}

void PictureView::setClock(const PicClock& at) {
  if (!fInst || !fInst->head || !fInst->place || !window()) return;
  const double to = fInst->place(fD, fS, at);
  if (to < 0 && fPlace < 0) return;
  const SkSize z = SkSize::Make(bounds().width(), bounds().height());
  const PicArgs args{fD, fS, fD.color, window()->theme()};
  const SkRect was = fPlace < 0 ? SkRect::MakeEmpty() : fInst->head(nullptr, z, args, fPlace);
  const SkRect is = to < 0 ? SkRect::MakeEmpty() : fInst->head(nullptr, z, args, to);
  if (fPlace >= 0 && to >= 0 && std::fabs(was.centerX() - is.centerX()) < .5f) return;
  fPlace = to;
  if (!was.isEmpty()) View::invalidate(was);
  if (!is.isEmpty()) View::invalidate(is);
}

void PictureView::runs(double beat) {
  const double t = now();
  const bool plays = t - fRanAt < .25 && beat != fRan;  // twice in a row: it plays; once: it was only put there
  fRan = beat;
  fRanAt = t;
  if (!plays || !window()) return;
  const std::vector<float> at{(float)beat};
  static const std::vector<NoteIn> begin{{60, 1}}, none;  // Moving ends by itself when nobody tells it any more
  if (!fMove.feed(fMove.on ? none : begin, 1, false, &at, t)) return;
  fStill.stale = true;
  animate();
}

void PictureView::told(const std::vector<float>& report) {
  if (!moves() || !fInst->told || !window()) return;
  const bool shows = fInst->told(report);
  if (shows) fToldAt = now();
  if (!shows && !(fMove.on && fInst->waits && now() - fToldAt < fInst->waits(fD, fS))) {  // nothing to show any more: Moving ends by itself, and shows that until then
    if (fMove.on) fMove.notes.report = report;
    return;
  }
  static const std::vector<NoteIn> begin{{60, 1}}, none;
  if (!fMove.feed(fMove.on ? none : begin, 1, false, &report, now())) return;
  fStill.stale = true;
  animate();
}

void PictureView::paint(SkCanvas* c, const Ctx& x) {
  PicArgs args{fD, fS, fD.color, x.th, false, voice ? voice() : nullptr, &x.text, fEq.get(), fDuck.get()};
  fUi.mic = args.voice && args.voice->on;
  args.from = from.c_str();
  if (fInst) {
    const SkColor ground = wellGround(0xff07080c);
    SkRRect rr = x.th.flat ? SkRRect::MakeRect(bounds()) : SkRRect::MakeRectXY(bounds(), 6, 6);  // flat: it lies in the panel's well (DevicePanel::paint)
    c->save();
    c->clipRRect(rr, !x.th.flat);
    c->drawColor(ground);
    const SkSize z = SkSize::Make(bounds().width(), bounds().height());
    if (fInst->live) {  // a measuring device: its scales stand still, the values move
      args.gauge = gauges().find(fS.id);
      args.under = true;
      fStill.draw(c, z, x.th.id, [&](SkCanvas* q) { q->drawColor(ground); fInst->paint(q, z, args, fUi); });
      fInst->live(c, z, args, fUi);
      ++movePaints;
    } else if (fInst->over && fDuck && fDuck->live(now())) {
      args.under = true;
      fStill.draw(c, z, x.th.id, [&](SkCanvas* q) { q->drawColor(ground); fInst->paint(q, z, args, fUi); });
      fInst->over(c, z, args, fUi);
      ++movePaints;
    } else if (fMove.on) {
      args.under = true;
      fStill.draw(c, z, x.th.id, [&](SkCanvas* q) { q->drawColor(ground); fInst->paint(q, z, args, fUi); });
      args.heard = &fMove.notes;
      fInst->move(c, z, args, fUi);
      ++movePaints;
    } else if (fPlace >= 0) {  // the song's place moves over it
      fStill.draw(c, z, x.th.id, [&](SkCanvas* q) { q->drawColor(ground); fInst->paint(q, z, args, fUi); });
      fInst->head(c, z, args, fPlace);
      ++movePaints;
    } else {
      fInst->paint(c, z, args, fUi);
      ++fPaints;
    }
    paintHandles(c, z, args, handles(), fHot, fDrag);
    c->restore();
    if (!x.th.flat) c->drawRRect(rr, line(0x8c000000, 1));
    return;
  }
  if (fD.type == "grid" && fD.inst) return;  // the patch lies over it (GridView)
  drawPicture(c, bounds(), args);
  if ((fDrag || hovered()) && (fPair.x || fPair.y)) {  // numbers while touching (the page's instrument touch engine)
    std::string t;
    if (fPair.x) t += fPair.x->label + " " + fPair.x->format(fS.get(fD, fPair.x->k));
    if (fPair.y) t += (t.empty() ? "" : "   ") + fPair.y->label + " " + fPair.y->format(fS.get(fD, fPair.y->k));
    auto para = x.text.paragraph(t, x.th.fs1, withAlpha(x.th.ink, fDrag ? 0.95f : 0.6f), bounds().width() - 12);
    para->paint(c, 6, bounds().bottom() - 18);
  }
}

double PictureView::tail() const {
  if (fInst->tail) return fInst->tail(fD, fS);
  auto it = fS.v.find("r");
  const ParamDef* p = fD.param("r");
  return std::clamp((it != fS.v.end() ? it->second : p ? p->def : .3) + .1, .25, 6.);
}

void PictureView::heard(const std::vector<NoteIn>& in, float level, bool stopped, const std::vector<float>* report) {
  if (!moves() || !fMove.feed(in, level, stopped, report, now())) return;
  fStill.stale = true;
  animate();
}

bool PictureView::moveTick(double t) {
  if (fMove.on && window() && !window()->beat(t)) return true;
  if (!fMove.due(t, tail())) return fMove.on;
  if (!fMove.on) fStill.drop();
  View::invalidate();
  return fMove.on;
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
  if (fHeld.view) { fHeld.set(fS, p, d); invalidate(); return; }
  const auto was = fS.v;
  const auto wasText = fS.s;
  const bool lists = std::any_of(fHeld.keys.begin(), fHeld.keys.end(), [](const std::string& k) { return k.rfind("n:", 0) == 0; });
  const auto wasList = lists ? fS.nest : std::map<std::string, fm::Value>();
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
    if (q.rfind("n:", 0) == 0) {  // a list of the state that is heard while it moves (a Rack's chains)
      const std::string k = q.substr(2);
      const auto a = wasList.find(k);
      const auto b = fS.nest.find(k);
      if (b != fS.nest.end() && (a == wasList.end() || !fm::equal(a->second, b->second))) keys.push_back(k);
      continue;
    }
    const auto a = was.find(q);
    const auto b = fS.v.find(q);
    if (b != fS.v.end() && (a == was.end() || a->second != b->second)) keys.push_back(q);
  }
  if (!keys.empty()) sent(keys);
}

const char* PictureView::slidesAt(SkPoint p) const {
  return fInst && fInst->slides && !fDrag ? fInst->slides(fS, SkSize::Make(bounds().width(), bounds().height()), p) : nullptr;
}

const char* PictureView::turnsAt(SkPoint p) const {
  const SkSize z = SkSize::Make(bounds().width(), bounds().height());
  return fInst && fInst->turns && handleAt(handles(), p) < 0 ? fInst->turns(fS, z, p) : nullptr;
}

std::string PictureView::hintAt(SkPoint p) const {
  if (const char* t = slidesAt(p)) return t;
  if (const char* t = fDrag ? nullptr : turnsAt(p)) return t;
  if (!fInst || !fInst->pads) return {};
  int part = 0;
  if (pads::hitPart(SkSize::Make(bounds().width(), bounds().height()), p, part) < 0) return {};
  if (part == 1) return "Click: mute or unmute this pad";
  if (part >= 2 && onPadSwap) return "Click: swap this pad for the next similar sound · The left arrow, or Shift click: one step back · Right-click: the most similar sounds, lock, all pads";
  return onPadSwap ? "Click: play this pad and show its dials · Right-click: similar sounds, lock" : "Click: play this pad and show its dials";
}

// the touch engine: the nearest grab point lights up under the mouse; a drag moves its values; elsewhere a click plays
bool PictureView::handlePointer(const PointerEvent& e, SkPoint p) {
  const SkSize z = SkSize::Make(bounds().width(), bounds().height());
  std::vector<std::string> keys;
  if (e.kind == PointerEvent::Down) pressAt = p;
  if (fInst->pads && !fHeard) {
    int part = 0;
    const int i = pads::hitPart(z, p, part);
    const bool mute = part == 1;
    if (e.kind == PointerEvent::Move && i != fUi.hover) { fUi.hover = i; invalidate(); }
    // similar sounds: a right click on a pad opens its menu, its swap box swaps it (Shift: one step back)
    if (e.kind == PointerEvent::Down && e.button == 1 && i >= 0 && onPadSwap) { onPadSwap(i, 0, p); return true; }
    if (e.kind == PointerEvent::Down && e.button == 0 && part >= 2 && onPadSwap) { onPadSwap(i, part == 3 || (e.mods & kShift) ? -1 : 1, p); return true; }
    if (e.kind != PointerEvent::Down || e.button != 0 || i < 0) return false;
    if (onPad) onPad(i, mute, e.clicks);
    if (!mute && onHear) { fHeard = true; onHear(fHeardPitch = 36 + i, true); }
    return true;
  }
  if (e.kind == PointerEvent::Down) {
    if (e.button == 1 && !fDrag && fInst->right && fInst->right(fD, fS, z, p, keys)) { sent(keys); return true; }
    if (e.button == 1 && !fDrag && !fUi.draw && fInst->tools && onTools) { onTools({e.x, e.y}); return true; }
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
    if (beside && fInst->tapFirst && fInst->tap(fD, fS, z, p, keys)) { sent(keys); return true; }
    if (beside && fInst->jump != InstPic::No) {
      float best = 1e9f;
      for (int k = 0; k < (int)hs.size(); ++k) {
        const float gap = SkPoint::Distance({hs[k].x, hs[k].look == PicHandle::Line ? p.y() : hs[k].y}, p);
        if (gap < best) { best = gap; i = k; }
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
    if (i < 0 && fInst->paper && fInst->paper(z, p)) {
      fDrag = fPen = fPaper = true;
      if (sheetStroke(fS, z, p, 0, e.mods & kShift, keys)) sent(keys); else invalidate();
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
    if (onHold) for (auto& k : fHeld.keys) if (k.rfind("c:", 0) != 0 && k.rfind("n:", 0) != 0) onHold(k, 0);
    if (beside && fInst->jump != InstPic::Near) {  // it comes to the pointer
      fLast = {fHeld.x, fInst->jump == InstPic::Across || fHeld.look == PicHandle::Line ? p.y() : fHeld.y};
      moveHeld(p, 1);
    }
    if (fInst->during && onHear) onHear(fHeardPitch = fInst->hearPitch, true);
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move) {
    if (fInst->live && fUi.at != p) { fUi.at = p; View::invalidate(); }  // the reading under the pointer
    if (fPaper) { if (sheetStroke(fS, z, p, 1, e.mods & kShift, keys)) sent(keys); else invalidate(); return true; }
    if (fPen) { if (penMove(fD, fS, fUi, z, p, keys)) sent(keys); return true; }
    if (fHeard) return true;
    if (fDrag && fHeld.look == PicHandle::Throw) { fUi.pts = {fLast, p}; invalidate(); return true; }
    if (fDrag && fHeld.button) return true;
    if (fDrag && fHeld.click && !fPart && SkPoint::Distance(p, fLast) < 3) return true;  // still a click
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
  if (fPaper) {
    fPen = fPaper = false;
    if (sheetStroke(fS, z, p, 2, false, keys)) sent(keys);
  } else if (fPen) {
    fPen = false;
    const bool more = penUp(fD, fS, fUi, keys);
    if (more) sent(keys);
    keys.assign(1, fD.type == "kick" ? "drawn" : "fd");  // the kick is made anew; the Fractal has been playing it all along
    sent(keys);
  } else {
    fUi.span = 0;
    if (fHeld.button) { fHeld.set(fS, {0, 0}, {0, 0}); sent(fHeld.keys); }
    if (fHeld.letGo) { fHeld.letGo(fS); sent(fHeld.keys); }
    if (fHeld.look == PicHandle::Throw) { fUi.pts.clear(); fHeld.set(fS, p, {p.x() - fLast.x(), p.y() - fLast.y()}); fPart = true; }
    if (onHold) for (auto& k : fHeld.keys) if (k.rfind("c:", 0) != 0 && k.rfind("n:", 0) != 0) onHold(k, 2);
    if (fHeld.click && !fPart && (!fHeld.view || SkPoint::Distance(p, fLast) < 3) && fInst->tap && fInst->tap(fD, fS, z, p, keys)) sent(keys);
    if (fPart) sent({fHeld.part});
    fPart = false;
    if (fInst->during && onHear) onHear(fHeardPitch, false);
  }
  if ((fD.type == "kick" || fInst->after || fHeld.hear) && onHear) { onHear(fInst->hearPitch, true); onHear(fInst->hearPitch, false); }  // hear what changed
  invalidate();
  return true;
}

bool PictureView::pointer(const PointerEvent& e, SkPoint p) {
  if (fD.type == "arp" && fS.steps.size() == 16) {  // the lower half is drawn with the pointer, the grab points are the touch engine's
    const bool press = e.kind == PointerEvent::Down && e.button == 0;
    if (fStep >= 0 || (press && p.y() >= stepmap::inner(bounds()).top() && handleAt(handles(), p) < 0)) return stepPointer(e, p);
  }
  if (fInst) return handlePointer(e, p);
  if (fEq) return eqPointer(e, p);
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
  for (IconButton* b : {fVis, fPar}) { b->width(stacked ? kRailH : kHalf).height(stacked ? kRailH : kH); b->lit = 0xffeef0f5; }
}

void TwinButton::setShown(bool visual, bool params) {
  fVis->on = visual;
  fPar->on = params;
  fVis->alpha = visual ? 1 : 0.5f;
  fPar->alpha = params ? 1 : 0.5f;
  invalidate();
}

bool TwinButton::pointer(const PointerEvent& e, SkPoint) {
  if (e.kind != PointerEvent::Down || e.button != 1 || !onMenu) return false;
  onMenu({e.x, e.y});
  return true;
}

void TwinButton::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  ui::flatFace(c, x.th, b, {});
  SkPaint p = line(withAlpha(x.th.light ? SK_ColorBLACK : SK_ColorWHITE, 0.28f), 1);
  if (fStacked) c->drawLine(4, b.centerY(), b.right() - 4, b.centerY(), p);
  else c->drawLine(b.centerX(), 3, b.centerX(), b.bottom() - 3, p);
}

// ------------------------------------------------------------------------------------------------- DevicePanel
// The picture of a plug-in is the door to its window (Ilja, 23 Dec 2026): one click opens it, the next closes it. A rim in
// the accent colour says that it is open; under the pointer a small sign in the corner says what a click does.
namespace {
class PlugDoor : public View {
 public:
  PlugDoor(std::string name, std::function<void()> click, std::function<bool()> open) : fName(std::move(name)), fClick(std::move(click)), fOpen(std::move(open)) {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    for (YGEdge e : {YGEdgeLeft, YGEdgeTop, YGEdgeRight, YGEdgeBottom}) YGNodeStyleSetPosition(node(), e, 0);
    cursor = Cursor::Point;
    tip = "Open or close the window of " + fName;
  }
  std::string describe() const override { return "Open its window"; }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.button != 0) return false;
    if (e.kind == PointerEvent::Down) { fDown = true; invalidate(); return true; }
    if (e.kind == PointerEvent::Up) {
      const bool was = std::exchange(fDown, false);
      invalidate();
      if (was && hovered() && fClick) fClick();
      return true;
    }
    return fDown;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds().makeInset(1, 1);
    const bool open = fOpen && fOpen();
    SkPaint p;
    p.setAntiAlias(true);
    if (fDown) { p.setColor(withAlpha(SK_ColorBLACK, 0.28f)); c->drawRRect(cornered(b, 6), p); }  // pressed in
    else if (hovered()) { p.setColor(withAlpha(SK_ColorWHITE, 0.07f)); c->drawRRect(cornered(b, 6), p); }
    if (open || hovered()) {
      p.setStyle(SkPaint::kStroke_Style);
      p.setStrokeWidth(open ? 1.5f : 1);
      p.setColor(withAlpha(open ? x.th.accent : x.th.ink, open ? 0.95f : 0.35f));
      c->drawRRect(cornered(b.makeInset(0.5f, 0.5f), 6), p);
    }
    if (!hovered() && !open) return;
    // the sign: a small window, with an arrow out of it while it is closed
    const SkRect s = SkRect::MakeXYWH(b.right() - 21, b.top() + 5, 16, 16);
    p.setStyle(SkPaint::kFill_Style);
    p.setColor(withAlpha(SK_ColorBLACK, 0.55f));
    c->drawRRect(cornered(s, x.th.flat ? 4 : 8), p);
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1.2f);
    p.setStrokeCap(SkPaint::kRound_Cap);
    p.setColor(open ? mix(x.th.accent, SK_ColorWHITE, 0.5f) : SK_ColorWHITE);
    const SkRect w = SkRect::MakeXYWH(s.left() + 4, s.top() + 4.5f, 8, 7);
    c->drawRRect(SkRRect::MakeRectXY(w, 1.5f, 1.5f), p);
    c->drawLine(w.left(), w.top() + 2.2f, w.right(), w.top() + 2.2f, p);
  }

 private:
  std::string fName;
  std::function<void()> fClick;
  std::function<bool()> fOpen;
  bool fDown = false;
};
}  // namespace

DevicePanel::DevicePanel(const DeviceDef& d, DeviceState s, DeviceHost* host) : fD(d), fS(std::move(s)), fHost(host) {
  card = 10;
  if (fS.preset.rfind(kOwnPreset, 0) == 0) fOwnLast = fS.preset.substr(kOwnPreset.size());
  build();
}

namespace {
constexpr float kRailW = 28;  // the side rail with the name
constexpr float kPad = 6;  // around and between the picture and the parameter card
}  // namespace

void DevicePanel::paint(SkCanvas* c, const Ctx& x) {
  // task WLP: the web device frame: a dark body, rounded 10, a hairline edge (the rail paints its own colour tint)
  // the flat look: a panel like every other, the theme's panel grey with one thin line (cardBody, cardEdge, cardCorner)
  SkRect b = bounds();
  const float rad = cardCorner(10);
  SkRRect rr = SkRRect::MakeRectXY(b, rad, rad);
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(cardBody(pageC(0xff0c0d11)));
  c->drawRRect(rr, p);
  // the picture is one well from the rail to the controls, over the whole height; the controls stand on the panel itself
  if (x.th.flat && fPic && !fPic->hidden()) {
    const SkRect at = fPic->frame().makeOffset(fBody->frame().left(), fBody->frame().top()).makeOutset(kPad, 0);
    p.setColor(withAlpha(x.th.display, fPic->alpha));
    c->drawRect(SkRect::MakeLTRB(std::max(at.left(), kRailW), 1, std::min(fBig ? b.right() - 1 : at.right(), b.right() - 1), fBig ? at.bottom() + kPad : b.bottom() - 1), p);
  }
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), rad, rad), line(cardEdge(withAlpha(pageC(SK_ColorWHITE), fS.on ? 0.1f : 0.06f)), 1));
}

// what is picked in the chain: the rail on a tint of the accent, no line around the device (Ilja, 23 Dec 2026)
static void pickedRail(SkCanvas* c, const Ctx& x, const SkRect& r) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(withAlpha(x.th.accent, 0.34f));
  const float rad = cardCorner(10);
  c->save();
  c->clipRect(r);
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(r.left() + 1, r.top() + 1, r.right() + 12, r.bottom() - 1), rad, rad), p);
  c->restore();
}

bool RailGrab::pointer(const PointerEvent& e, bool on, bool picked, const std::function<void(uint32_t)>& pick,
                       const std::function<void(int, SkPoint, bool)>& drag) {
  if (e.kind == PointerEvent::Down && e.button == 0 && on) {
    held = true;
    moving = false;
    at = {e.x, e.y};
    late = picked && !(e.mods & (kPrimary | kShift));
    if (!late && pick) pick(e.mods);
    return true;
  }
  if (!held || (e.kind != PointerEvent::Move && e.kind != PointerEvent::Up)) return false;
  const bool up = e.kind == PointerEvent::Up;
  if (!moving && !up) moving = std::hypot(e.x - at.x(), e.y - at.y()) > 5;
  if (up) held = false;
  if (moving) { if (drag) drag(up ? 2 : 1, {e.x, e.y}, (e.mods & (kAlt | kShift)) != 0); }
  else if (up && late && pick) pick(0);
  return true;
}

namespace {
// Fractal's own title (Ilja, 7 Dec 2026): heavy italic letters cut into five thin slices, every other one moved a little, over a
// measuring scale with a longer tick every fifth; no glow, a darker blue. The letters are Inter Black Italic (OFL) as a path.
constexpr SkColor kFractalBlue = 0xff36a6e6;
void fractalTitle(SkCanvas* c, float cx, float cy, float room, SkColor col, float alpha) {
  static const SkPath letters = SkParsePath::FromSVGString(
      "M0.02 15.6 2.01 3.6H10.46L10.02 6.22H4.83L4.38 8.93H9.06L8.63 11.49H3.96L3.28 15.6ZM11.96 15.6 13.95 3.6H19.12Q20.46 3"
      ".6 21.38 4.08Q22.3 4.57 22.71 5.48Q23.12 6.4 22.91 7.67Q22.7 8.96 21.98 9.85Q21.26 10.73 20.15 11.18Q19.04 11.64 17.67"
      " 11.64H14.58L15 9.11H17.43Q18.01 9.11 18.45 8.96Q18.88 8.82 19.15 8.5Q19.43 8.19 19.51 7.67Q19.64 6.91 19.21 6.56Q18.7"
      "8 6.21 17.91 6.21H16.77L15.21 15.6ZM18.45 15.6 16.43 10.09H19.9L22 15.6ZM24.88 15.6 30.76 3.6H35.21L37.25 15.6H33.69L3"
      "3.07 10.94Q32.87 9.43 32.75 7.8Q32.62 6.17 32.53 4.55H33.27Q32.67 6.17 32.05 7.8Q31.44 9.43 30.75 10.94L28.65 15.6ZM28"
      ".14 13.3 28.54 10.86H35.15L34.75 13.3ZM46.43 15.76Q44.94 15.76 43.81 15.19Q42.68 14.62 42.04 13.51Q41.41 12.41 41.41 1"
      "0.81Q41.41 9.31 41.88 7.97Q42.35 6.64 43.24 5.62Q44.12 4.59 45.36 4.01Q46.6 3.43 48.13 3.43Q49.26 3.43 50.18 3.73Q51.1"
      "1 4.03 51.76 4.61Q52.41 5.18 52.73 6.03Q53.06 6.87 52.99 7.98H49.69Q49.7 7.59 49.62 7.28Q49.53 6.96 49.33 6.74Q49.12 6"
      ".51 48.82 6.39Q48.51 6.27 48.09 6.27Q47.23 6.27 46.6 6.68Q45.96 7.09 45.54 7.76Q45.13 8.44 44.92 9.24Q44.72 10.03 44.7"
      "2 10.81Q44.72 11.52 44.94 11.99Q45.16 12.46 45.59 12.69Q46.02 12.93 46.64 12.93Q47.12 12.93 47.53 12.8Q47.93 12.68 48."
      "26 12.46Q48.59 12.23 48.82 11.92Q49.05 11.6 49.17 11.22H52.48Q52.29 11.98 51.8 12.78Q51.32 13.58 50.55 14.25Q49.79 14."
      "93 48.75 15.35Q47.71 15.76 46.43 15.76ZM56.57 6.22 57.01 3.6H67.43L67 6.22H63.41L61.86 15.6H58.6L60.16 6.22ZM68.57 15."
      "6 74.45 3.6H78.89L80.94 15.6H77.38L76.76 10.94Q76.56 9.43 76.43 7.8Q76.31 6.17 76.22 4.55H76.96Q76.36 6.17 75.74 7.8Q7"
      "5.12 9.43 74.44 10.94L72.34 15.6ZM71.83 13.3 72.23 10.86H78.84L78.43 13.3ZM84.38 15.6 86.37 3.6H89.63L88.07 12.97H92.9"
      "2L92.49 15.6Z").value_or(SkPath());
  constexpr float W = 124, H = 22, y0 = 2.9f, h = 13.2f / 5;
  const float k = std::min(1.f, room / W);
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(withAlpha(col, alpha));
  c->save();
  c->translate(cx - H * k / 2, cy + W * k / 2);
  c->rotate(-90);
  c->scale(k, k);
  for (int i = 0; i < 5; ++i) {
    c->save();
    c->clipRect(SkRect::MakeXYWH(0, y0 + i * h, W, h - 0.45f), true);
    c->translate(i % 2 ? 1.9f : 2.6f, 0);
    c->drawPath(letters, p);
    c->restore();
  }
  SkPathBuilder t;
  for (int i = 0; i < 31; ++i) t.moveTo(2 + i * 4.f, 21.6f).lineTo(2 + i * 4.f, 21.6f - (i % 5 ? 1.7f : 3.2f));
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(0.8f);
  p.setColor(withAlpha(col, 0.55f * alpha));
  c->drawPath(t.detach(), p);
  c->restore();
}

// the side rail: the device colour faintly behind, a hairline at its right, the name sideways (read bottom to top)
// in the room between the top and bottom buttons
}  // namespace
class DeviceRail : public View {
 public:
  DeviceRail(std::string name, SkColor col, const bool* on, std::string brief = "") : fName(std::move(name)), fBrief(std::move(brief)), fCol(col), fOn(on) {}
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    if (!x.th.flat) {  // the flat look: the panel's own grey, the device's colour stays on its controls and its picture
      p.setColor(mix(fCol, pageC(0xff1b1d24), 0.09f));
      c->save();
      c->clipRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(0, 0, b.right() + 12, b.bottom()), 10, 10), true);
      c->drawRect(b, p);
      c->restore();
    }
    p.setColor(boxEdge(withAlpha(pageC(SK_ColorWHITE), 0.07f)));
    c->drawRect(SkRect::MakeXYWH(b.right() - 1, x.th.flat ? 1 : 0, 1, b.height() - (x.th.flat ? 2 : 0)), p);
    if (picked) pickedRail(c, x, b);
    // the free room: the grow spacer between the top and the bottom buttons
    if (!room) return;
    SkRect fr = room->frame();
    float top = fr.top(), bot = fr.bottom();
    float len = bot - top - 12;
    if (len < 20) return;
    if (wordmark) { fractalTitle(c, b.centerX(), (top + bot) / 2, len, fCol, *fOn ? 1.f : 0.45f); return; }
    auto text = [&](const std::string& s) { return x.text.paragraph(s, x.th.fs2, withAlpha(pageC(0xffe6e8ee), *fOn ? 1.f : 0.45f), 1000, true); };
    auto para = text(fName);
    // no room for the whole name: first the Mixer's short name (Ilja, 25 Dec 2026), and only when that is too long as well
    // is it written smaller; never cut (task CTX)
    fShort = !fBrief.empty() && para->getMaxIntrinsicWidth() + 1 > len;
    if (fShort) para = text(fBrief);
    const float w = para->getMaxIntrinsicWidth() + 1, k = std::min(1.f, len / w);
    const float h = para->getHeight();
    c->save();
    float cy = (top + bot) / 2;
    c->translate(b.centerX() - h * k / 2, cy + w * k / 2);
    c->rotate(-90);
    c->scale(k, k);
    c->clipRect(SkRect::MakeWH(w, h));
    para->paint(c, 0, 0);
    c->restore();
  }
  std::string describe() const override { return "rail " + fName; }
  const View* room = nullptr;  // the spacer the name stands in
  bool wordmark = false;  // Fractal: its own title
  bool shortened() const { return fShort; }  // the short name stands there: the tooltip says the whole one
  std::string shownName() const { return fShort ? fBrief : fName; }
  bool picked = false;
  void pick(bool on) { if (on != picked) { picked = on; invalidate(); } }

 private:
  std::string fName, fBrief;  // fBrief: the Mixer's short name, "" = none
  bool fShort = false;
  SkColor fCol;
  const bool* fOn;
};
namespace {


// the parameter side's card (the page's .dvface: a lighter rounded face with a hairline)
// the title over a designed group: a short line in the device's colour and the name, so the eye finds the groups first.
// Normal writing with one capital, semibold, the size and colour of small labels (Ilja, 24 Dec 2026, his pick LB1: no
// capitals); an abbreviation in a name stays as it is written. The room is the one the small capitals had.
class GroupTitle : public View {
 public:
  GroupTitle(std::string name, SkColor col) : fName(std::move(name)), fCol(col) {
    if (!fName.empty() && fName[0] >= 'a' && fName[0] <= 'z') fName[0] = (char)(fName[0] - 'a' + 'A');
    height(11).width(8 + 6.6f * (float)fName.size()).shrink(0);
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(withAlpha(pageC(fCol), 0.9f));
    if (!x.th.flat) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(1, 2.5f, 3, 6), 1.5f, 1.5f), p);  // the flat look: the name alone
    SkFont f = x.text.inter(600, x.th.fs1);
    if (const float w = utf8::width(f, fName), room = bounds().width() - 8; w > room && w > 0) f.setSize(std::max(8.f, x.th.fs1 * room / w));  // a long name in a narrow group
    SkPaint t;
    t.setAntiAlias(true);
    t.setColor(x.th.lab);
    utf8::draw(c, fName, x.th.flat ? 1 : 8, 9.5f, f, t);
  }
  bool hitSelf(SkPoint) const override { return false; }
  std::string describe() const override { return "group " + fName; }

 private:
  std::string fName;
  SkColor fCol;
};

class ParamCard : public View {
 public:
  void paint(SkCanvas* c, const Ctx& x) override {
    // a thin rounded line around the controls in every theme (Ilja, 25 Dec 2026: "otherwise, it looks too empty"); in the flat
    // look nothing but the line, the panel's own grey goes on inside it
    SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(pageC(0xff1a1c23));
    if (!x.th.flat) c->drawRRect(SkRRect::MakeRectXY(b, 10, 10), p);
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), 10, 10), line(withAlpha(pageC(SK_ColorWHITE), 0.12f), 1));
  }
};

// the preset group (‹ name ›) in one dark box, in every theme (Ilja, 25 Dec 2026)
class PresetPill : public View {
 public:
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(pageC(0xff121318));
    c->drawRRect(SkRRect::MakeRectXY(b, 5, 5), p);
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), 5, 5), line(withAlpha(pageC(SK_ColorWHITE), 0.08f), 1));
  }
};

// hidden halves per device id, so a rebuilt chain (a device added) keeps what the user hid
std::unordered_map<std::string, int>& shownMemo() {
  static std::unordered_map<std::string, int> m;
  return m;
}
}  // namespace

namespace {
std::string shortChoiceName(const std::string& label) {
  if (label.size() <= 24) return label;
  static const std::pair<const char*, const char*> k[] = {
      {"The wave of the ", ""},  // the choices say "Carrier: sine", "Mod: saw"
      {"Ready-made rolls", "Roll"}, {"Off: Speed sets", "Pulse tuning"},
      {"The key the voice", "Key"}, {"Where your voice", "Range"}};
  for (auto& [from, to] : k)
    if (label.rfind(from, 0) == 0) return to;
  return label.substr(0, label.find_first_of(".:,;"));
}
// a balance between two names: 1 = dry and wet (a mix), 2 = left and right (a pan); 0 = an amount
int balanceParam(const ParamDef& q) {
  // the names a balance of dry and wet goes by (Keystone and Drum Bus write "Dry/wet", Echo Tape "Blend")
  if (q.label == "Mix" || q.label == "Wet" || q.label == "Dry/Wet" || q.label == "Dry/wet" || q.label == "Blend") return 1;
  if ((q.label == "Pan" || q.label == "Balance") && q.lo < 0 && q.hi > 0) return 2;
  return 0;
}
}  // namespace

// similar sounds: the instruments that get the swap button beside their presets (the ones Fortuan can play by itself)
static bool similarButton(const DeviceDef& d, const DeviceState& s) {
  if (!d.inst || d.plug() || s.pad >= 0) return false;
  for (const char* t : {"vst3", "vxsyn", "vxkit", "cortex"}) if (d.type == t) return false;
  return true;
}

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
  for (int k = 0; k < (int)fD.presets.size(); ++k) if (fD.presets[k].id == fS.preset) return fD.presets[k].twin < 0 ? k : fD.presets[k].twin;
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
    m.checked = i == presetIndex();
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
  // "Group|Name": one submenu per group. A group that comes back further down the list (presets added later sit at
  // the end) joins its first submenu, so no group name stands in the menu twice.
  const size_t first = items.size();
  for (int i = 0; i < n; ++i) {
    auto& p = fD.presets[i];
    if (p.twin >= 0) continue;
    if (p.folder.empty()) { items.push_back(row(p.name, p.id, i)); continue; }
    size_t g = first;
    while (g < items.size() && !(items[g].label == p.folder && !items[g].kids.empty())) ++g;
    if (g == items.size()) items.push_back(ui::MenuItem{p.folder});
    items[g].kids.push_back(row(p.name, p.id, i));
  }
  std::vector<ui::MenuItem> low = ownMenu();
  if (items.empty() && low.empty()) items.push_back(ui::MenuItem{"No presets yet", nullptr, "", false, false, false, true});
  if (!items.empty() && !low.empty()) items.push_back({"-"});
  for (auto& m : low) items.push_back(std::move(m));
  return items;
}

std::vector<PresetGroup> DevicePanel::presetGroups() const {
  std::vector<PresetGroup> gs;
  auto put = [&](const std::string& folder, const std::string& name, int i) {
    const std::string g = folder.empty() ? "Presets" : folder;
    auto it = std::find_if(gs.begin(), gs.end(), [&](const PresetGroup& x) { return x.name == g; });
    if (it == gs.end()) it = gs.insert(gs.end(), PresetGroup{g, {}, {}});
    it->names.push_back(name);
    it->at.push_back(i);
  };
  const int n = (int)fD.presets.size();
  const auto own = ownNames();
  for (int k = 0; k < (int)own.size(); ++k) put("My presets", own[(size_t)k], n + k);
  for (int i = 0; i < n; ++i) if (fD.presets[(size_t)i].twin < 0) put(fD.presets[(size_t)i].folder, fD.presets[(size_t)i].name, i);
  return gs;
}

bool DevicePanel::fromOwn() const {
  const auto own = ownNames();
  return !fOwnLast.empty() && std::find(own.begin(), own.end(), fOwnLast) != own.end();
}

void DevicePanel::openPresets(SkRect box) {
  if (!window() || PresetWheel::open(*this, fHost, box)) return;
  openMenu(*window(), presetMenu(), {box.left(), box.bottom() + 2});  // no presets yet: saving one
}

void DevicePanel::askSave() {
  for (auto& m : ownMenu()) if (m.label.rfind("Save as my preset", 0) == 0) { m.run(); return; }
}

std::vector<ui::MenuItem> DevicePanel::ownMenu() {
  std::vector<ui::MenuItem> items;
  if (!fHost || !fHost->ownSave || !fHost->askName) return items;
  // the name box stays open while the song may change under it: the panel is looked up again when it closes
  auto ask = [h = fHost, id = fS.id](const std::string& title, const std::string& first, void (DevicePanel::*then)(const std::string&)) {
    h->askName(title, first, [h, id, then](const std::string& name) {
      if (DevicePanel* p = h->panelOf ? h->panelOf(id) : nullptr) (p->*then)(OwnPresets::clean(name));
    });
  };
  const bool have = fromOwn();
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

float DevicePanel::picHeight() const { return fBig ? bigEq.height() : kPicH; }

SkSize DevicePanel::bigEqWindow() { return {bigEq.width() + 2 * kPad + 26 + 10, bigEq.height() + 230 + 37}; }

float DevicePanel::picWidth() const {
  if (fD.type == "eq") return fBig ? bigEq.width() : 440;
  if (fD.type == "grid" && fD.inst) return 640;
  const InstPic* ip = ownPic(fD.type, fD.inst);
  return ip ? ip->width : kPicW;
}

void DevicePanel::editGrid(const fm::Value& g, const std::string& key) {
  fS.nest["g"] = g;
  if (!fS.preset.empty()) { fS.preset.clear(); sync(); }
  fPic->invalidate();
  emit(key);
}

void DevicePanel::editPlace(int place, const DeviceState& in, const std::string& key) {
  melts::put(fS, place, in);
  fS.preset.clear();
  sync();
  fPic->invalidate();
  emit(std::string(place ? "b:" : "a:") + key);
}

void DevicePanel::placeMenu(int place, bool presets, SkPoint at) {
  if (!window()) return;
  auto pick = [this, place](DeviceState in) { editPlace(place, in, "preset"); };
  openMenu(*window(), presets ? melts::presets(fS, place, pick) : melts::instruments(fS, place, pick), at);
}

void DevicePanel::buildGrid() {
  GridHost h;
  h.patch = [this] { auto it = fS.nest.find("g"); return it != fS.nest.end() ? it->second : fD.start.get("g"); };
  h.edit = [this](const fm::Value& g, const std::string& key) { editGrid(g, key); };
  h.hear = [this](int pitch, bool on) { if (fHost && fHost->hear) fHost->hear(pitch, on); };
  h.bigEditor = [this] { if (fHost && fHost->gridEditor) fHost->gridEditor(); };
  h.bigOpen = [this] { return fHost && fHost->gridOpen && fHost->gridOpen(); };
  GridLook* kept = fHost && fHost->gridLook ? fHost->gridLook() : nullptr;
  const bool open = h.bigOpen();
  fGrid = fPic->add<GridView>(std::move(h), false, kept ? *kept : GridLook());
  fGrid->width(picWidth()).height(kPicH);
  fGrid->frameOf = [this](SkRect& r) { return fHost && fHost->gridFrame && fHost->gridFrame(r); };
  fGrid->onLook = [this] { if (GridLook* k = fHost && fHost->gridLook && !fHost->gridOpen() ? fHost->gridLook() : nullptr) *k = fGrid->look(); };
  if (open) fGrid->bigChanged();
}

// a dial of the device: its scale, read-out, and what a turn, a press and a right click do
void DevicePanel::wireDial(Dial* d, const ParamDef* q) {
  d->defaultValue = (float)q->toNorm(q->def);
  d->bipolar = q->lo < 0 && q->hi > 0;
  if (q->count && q->hi - q->lo < 128) d->steps = (int)std::lround(q->hi - q->lo) + 1;  // it clicks in its states
  // a balance between two names is a needle (docs/native-ui/controls.md): dry and wet, left and right
  d->dryWet = balanceParam(*q) == 1;
  if (balanceParam(*q) == 2) d->setSides("L", "R");
  d->format = [this, q](float t) { return valueText(*q, t); };
  if (fD.type == "vst3") d->slowText = true, d->format = [this, q](float t) { return plugText(fS.s.count("key") ? fS.s.at("key") : "", q->k, t); };
  if (q->unit == "sdlM") d->format = [this, q](float t) { const std::string n = noteText(fS, *q, t); return !n.empty() ? n : delayText(delaySnap(q->fromNorm(t)), fS.s["u"] == "smp"); };
  d->tip = q->says() + mainNote(fD, q->k);
  d->onChange = [this, q](float t) {
    if (fSyncing) return;
    fS.v[q->k] = q->unit == "sdlM" ? delaySnap(q->fromNorm(t)) : q->fromNorm(t);
    fS.nl.erase(q->k);  // the hand lets the note length go
    fS.preset.clear();
    if (fD.type == "sdly") sync();
    fPic->invalidate();
    for (auto& f : fPairChecks) f();
    emit(q->k);
  };
  d->onPress = [this, q] { if (fHost && fHost->touch) fHost->touch(fS, q->k, 0); };
  d->onRelease = [this, q] { if (fHost && fHost->touch) fHost->touch(fS, q->k, 2); };
  d->onMenu = [this, q](SkPoint at) { if (fHost && fHost->knobMenu) fHost->knobMenu(fS, q->k, at); };
  d->refresh();  // its face follows what it is for
  fDials.push_back({q->k, d});
}

// A parameter as a one-line slider: the name in front, the bar with the number inside (ui::Slider's Named look). What
// it is for chooses its look (docs/native-ui/controls.md): a value that goes two ways from the middle is an underline, a
// count of a few steps is a row of blocks that fills up to it, a longer count clicks. It does all a dial does: the value,
// the hand taking and letting go (automation Touch), the right-click menu, the lane dot and the modulators' range.
void DevicePanel::wireSlider(Slider* s, const ParamDef* q) {
  const int states = q->count && q->hi - q->lo < 128 ? (int)std::lround(q->hi - q->lo) + 1 : 0;
  const bool twoWay = q->lo < 0 && q->hi > 0 && !states;
  s->setLook(twoWay ? Slider::Under : states >= 2 && states <= 6 ? Slider::Blocks : Slider::Named, q->label);
  s->steps = states;
  s->color = fD.color;
  s->defaultValue = (float)q->toNorm(q->def);
  s->bipolar = q->lo < 0 && q->hi > 0;
  s->format = [this, q](float t) { return valueText(*q, t); };
  s->tip = q->says() + mainNote(fD, q->k);
  s->onChange = [this, q](float t) {
    if (fSyncing) return;
    double v = q->fromNorm(t);
    if (q->count) v = std::round(v);  // a slider has no clicks of its own: whole states only
    fS.v[q->k] = v;
    fS.nl.erase(q->k);
    fS.preset.clear();
    fPic->invalidate();
    emit(q->k);
  };
  s->onPress = [this, q] { if (fHost && fHost->touch) fHost->touch(fS, q->k, 0); };
  s->onLetGo = [this, q] { if (fHost && fHost->touch) fHost->touch(fS, q->k, 2); };
  s->onMenu = [this, q](SkPoint at) { if (fHost && fHost->knobMenu) fHost->knobMenu(fS, q->k, at); };
  fSliders.push_back({q->k, s});
}

// a choice as a button: a switch, a list, or something it does
void DevicePanel::addChoice(View* cr, const ChoiceDef* ch) {
  const std::string k = ch->k;
  auto* b = cr->add<Button>(ch->label);
  b->tip = ch->says();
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

// A designed group (design.h): its title, then columns of rows in sunk-in screens. The group's main dial is larger, fine
// settings are small, and a choice of a few things stands side by side instead of behind a list.
namespace {
// Two dials that face each other and the small picture between them, drawn from where the two stand (design.h, "a ^ b"
// and "a [] b"): two times draw the rise and the fall they set, two cuts the band they leave. Flat, one line, no light.
class PairMark : public View {
 public:
  static constexpr float kW = 18;
  PairMark(int kind, float dial, float high) : fKind(kind), fDial(dial) { width(kW).height(high).shrink(0); }
  const Dial *a = nullptr, *b = nullptr;
  // the picture again when one of its two dials has moved
  void check() {
    const float va = a ? a->shown() : 0.5f, vb = b ? b->shown() : 0.5f;
    if (va == fA && vb == fB) return;
    fA = va; fB = vb;
    invalidate();
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    fA = a ? a->shown() : 0.5f; fB = b ? b->shown() : 0.5f;
    const float w = 14, h = 7, x0 = (kW - w) / 2, y1 = 2 + fDial / 2 + h / 2, y0 = y1 - h;  // level with the two rings
    SkPathBuilder pb;
    if (fKind == 1) {  // up as slowly as the first, down as slowly as the second
      const float up = 1.5f + 4 * fA, down = 1.5f + 4 * fB;
      pb.moveTo(x0, y1); pb.lineTo(x0 + up, y0); pb.lineTo(x0 + w - down, y0); pb.lineTo(x0 + w, y1);
    } else {  // what is left between the low cut and the high cut
      const float lo = 5 * fA, hi = 5 * (1 - fB);
      pb.moveTo(x0, y1); pb.lineTo(x0 + lo, y1); pb.lineTo(x0 + lo + 1.5f, y0); pb.lineTo(x0 + w - hi - 1.5f, y0); pb.lineTo(x0 + w - hi, y1); pb.lineTo(x0 + w, y1);
    }
    SkPaint p;
    p.setAntiAlias(true);
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1.2f);
    p.setStrokeJoin(SkPaint::kRound_Join);
    p.setStrokeCap(SkPaint::kRound_Cap);
    p.setColor(x.th.mut);
    c->drawPath(pb.detach(), p);
  }
  bool cuts() const { return fKind == 2; }
  bool hitSelf(SkPoint) const override { return false; }
  std::string describe() const override { return fKind == 1 ? "pair of times" : "pair of cuts"; }

 private:
  int fKind;
  float fDial, fA = -1, fB = -1;
};
// room for a one-line slider's bar: worth grabbing, and the longest number it can show inside. Its name stands in front;
// the sliders of a stack share the widest name (Slider::nameRoom), so their bars begin on one line
float sliderBar(const ParamDef& q) {
  const size_t num = std::max(q.format(q.lo).size(), q.format(q.hi).size());
  return std::max(74.f, 5.6f * (float)num + 20);
}
constexpr float kSliderGap = 8;  // between the name and the bar (ui::Slider)
// how high and how wide a dial of the design stands (ui::Dial: three sizes, a balance is a needle between two names)
float dialSize(int job) { return job == 1 ? Dial::kLead : job == 2 ? Dial::kTrim : Dial::kStd; }
float dialHigh(const ParamDef& q, int job) { return job == 1 ? 72 : job == 2 && !balanceParam(q) ? 50 : 58; }
// a dial is as wide as its longest number (ui::Dial::refresh measures it; here it is counted from the letters, rather
// too much than too little): its width never follows its value
float valueRoom(const ParamDef& q, int job) {
  auto letters = [](const std::string& s) {
    float n = 0;
    for (unsigned char ch : s) {
      if ((ch & 0xC0) == 0x80) continue;
      n += ch == '.' || ch == ' ' || ch == ':' || ch == ',' || ch == '\'' ? 0.5f : 1;
    }
    return n;
  };
  float most = letters(q.format(q.def));
  for (int i = 0; i <= 8; ++i) most = std::max(most, letters(q.format(q.fromNorm(i / 8.0))));
  return std::min(std::ceil(most * (job == 1 ? 8.3f : 7.3f)), Dial::room(Dial::Cap, dialSize(job)) + 4) + 4;
}
float dialWide(const ParamDef& q, int job) {
  return std::max(Dial::room(balanceParam(q) ? Dial::Needle : Dial::Cap, dialSize(job), balanceParam(q) == 2 ? 1 : 3), valueRoom(q, job));
}
}  // namespace

// a row that begins with a choice and holds one-line sliders is a line of a table: the sliders stand in it
static bool lineRow(const std::vector<Cell>& cells) {
  return !cells.empty() && cells[0].choice && std::any_of(cells.begin(), cells.end(), [](const Cell& c) { return !c.choice && c.job == 3; });
}
// the width of a choice's button with its longest answer
static float choiceRoom(const ChoiceDef& ch) {
  size_t longest = 0;
  for (auto& o : ch.opts) longest = std::max(longest, o.second.size());
  return 18 + 6.8f * (float)(ch.label.size() + (ch.opts.empty() ? 0 : 2 + longest));
}

View* DevicePanel::buildGroup(View* page, const Section& s, bool title) {
  View* sec = page->add<View>();
  sec->gap(3).shrink(0);
  if (title && !s.name.empty()) sec->add<GroupTitle>(s.name, fD.color);
  // one sunk-in screen for all the group's dials: columns side by side, each a stack; choices stand over or under it
  View* body = sec->add<View>();
  body->gap(4).alignItems(0);
  DialRow* well = nullptr;
  View* free = nullptr;  // a floating group's dials
  View* picks = nullptr;
  auto choice = [&](const Cell& cell) {
    const ChoiceDef* ch = fD.choice(cell.k);
    const bool tools = cell.k == kToolsCell && fPic->inst() && fPic->inst()->tools;
    if (!ch && !tools) return;
    if (!picks) {
      picks = body->add<View>();
      picks->row().gap(4).alignItems(3);
    }
    if (tools) {
      picks->add<PicTools>(fPic->inst()->tools)->onPick = [this](const std::string& id) { runTool(id); };
      return;
    }
    if (castChoice(ch->k)) { addCast(picks, ch); return; }
    if (!ch->check && !ch->action() && !ch->presets() && !tableChoice(ch->k) && !modelChoice(ch->k) && ChoiceStrip::fits(ch->opts)) {
      auto* st = picks->add<ChoiceStrip>(shortChoiceName(ch->label), ch->opts, fD.color);
      if (title && ch->label == s.name) st->bare();
      st->onPick = [this, ch](const std::string& v) {
        fS.s[ch->k] = v;
        fS.preset.clear();
        if (fPresetLabel) fPresetLabel->setText(presetText());
        fPic->invalidate();
        emit("c:" + ch->k);
      };
      st->onMenu = [this, ch](SkPoint at) { choiceMenu(ch, at); };
      fStrips.push_back({ch->k, st});
    } else {
      addChoice(picks, ch);
    }
  };
  for (auto& col : s.cols) {
    // rows of a column stand under each other dial by dial: "a b / c d" = a over c, b over d
    size_t wide = 0;
    for (auto& cells : col) {
      size_t n = 0;
      picks = nullptr;  // the choices of one row stand side by side, the next row's under them
      const bool lined = lineRow(cells);
      auto place = [&](ptrdiff_t at) {  // as wide as the widest that stands there in any line
        float most = 0;
        for (auto& row : col) {
          if (!lineRow(row) || at >= (ptrdiff_t)row.size()) continue;
          const Cell& o = row[(size_t)at];
          if (o.choice) { if (const ChoiceDef* ch = fD.choice(o.k)) most = std::max(most, choiceRoom(*ch)); }
          else if (const ParamDef* q = fD.param(o.k)) most = std::max(most, Slider::nameRoom(q->label) + kSliderGap + sliderBar(*q));
        }
        return most;
      };
      for (auto& cell : cells) {
        if (cell.choice) {
          const size_t had = fChoices.size();
          choice(cell);
          if (lined && fChoices.size() > had) fChoices.back().second->minWidth(place(&cell - cells.data()));  // a table: the rows' places stand under each other
        } else if (lined && cell.job == 3) {
          if (const ParamDef* q = fD.param(cell.k)) wireSlider(picks->add<Slider>(place(&cell - cells.data())), q);
        } else ++n;
      }
      wide = std::max(wide, n);
    }
    // the dial a row has at place j (a pair's mark draws from its two dials)
    auto dialOfRow = [&](size_t r, size_t j) -> Dial* {
      size_t n = 0;
      for (auto& cell : col[r]) {
        if (cell.choice || cell.job == 3) continue;
        if (n++ == j) return dial(cell.k);
      }
      return nullptr;
    };
    std::vector<std::pair<PairMark*, size_t>> open;  // marks that wait for their second dial, and their row
    // the column's one-line sliders stand under each other in one stack, after its dials
    std::vector<const ParamDef*> lines;
    for (auto& cells : col)
      if (!lineRow(cells)) for (auto& cell : cells)
        if (!cell.choice && cell.job == 3) if (const ParamDef* q = fD.param(cell.k)) lines.push_back(q);
    for (size_t j = 0; j < wide; ++j) {
      View* stack = nullptr;
      for (auto& cells : col) {
        size_t n = 0;
        for (auto& cell : cells) {
          if (cell.choice || cell.job == 3) continue;
          if (n++ != j) continue;
          const ParamDef* q = fD.param(cell.k);
          if (!q) continue;
          const float size = dialSize(cell.job);
          if (s.floats) {
            if (!free) {
              free = body->add<View>();
              free->row().padding(0, 3).gap(4).alignItems(1);
              picks = nullptr;
            }
            if (!stack) {
              stack = free->add<View>();
              stack->gap(1).alignItems(1);
            }
            Dial* dl = stack->add<Dial>(q->label, size);
            dl->color = fD.color;
            wireDial(dl, q);
            continue;
          }
          if (!well) {
            well = body->add<DialRow>();
            well->row().padding(4, 5).gap(4).alignItems(1);
            picks = nullptr;  // choices named after the dials stand under them
          }
          if (!stack) {
            stack = well->add<View>();
            stack->gap(1).alignItems(1);
          }
          wireDial(well->addDialIn(stack, q->label, fD.color, size), q);
        }
      }
      // a pair: the dial that was just made answers the mark the dial before it opened, and this stack's own marks
      // stand in a narrow column after it, level with their dials
      for (auto& [mark, row] : open) if (Dial* d = dialOfRow(row, j)) { mark->b = d; if (mark->cuts()) d->rev = true, d->refresh(); mark->check(); }
      open.clear();
      bool any = false;
      for (auto& cells : col) { size_t n = 0; for (auto& cell : cells) { if (cell.choice || cell.job == 3) continue; if (n++ == j && cell.pair) any = true; } }
      if (any) {
        View* mid = (s.floats ? free : static_cast<View*>(well))->add<View>();
        mid->gap(1).alignItems(1).shrink(0);
        for (size_t r = 0; r < col.size(); ++r) {
          size_t n = 0;
          for (auto& cell : col[r]) {
            if (cell.choice || cell.job == 3) continue;
            if (n++ != j) continue;
            const ParamDef* q = fD.param(cell.k);
            if (!q) continue;
            if (!cell.pair) { mid->add<View>()->width(1).height(dialHigh(*q, cell.job)).shrink(0); continue; }
            auto* m = mid->add<PairMark>(cell.pair, dialSize(cell.job), dialHigh(*q, cell.job));
            m->a = dialOfRow(r, j);
            fPairChecks.push_back([m] { m->check(); });
            open.push_back({m, r});
          }
        }
      }
    }
    if (!lines.empty()) {
      View* host = nullptr;
      if (s.floats) {
        if (!free) { free = body->add<View>(); free->row().padding(0, 3).gap(4).alignItems(1); picks = nullptr; }
        host = free;
      } else {
        if (!well) { well = body->add<DialRow>(); well->row().padding(4, 5).gap(4).alignItems(1); picks = nullptr; }
        host = well;
      }
      View* stack = host->add<View>();
      stack->gap(3).alignItems(0);
      float nameW = 0, barW = 0;
      for (const ParamDef* q : lines) { nameW = std::max(nameW, Slider::nameRoom(q->label)); barW = std::max(barW, sliderBar(*q)); }
      for (const ParamDef* q : lines) {
        Slider* sl = stack->add<Slider>(nameW + kSliderGap + barW);
        wireSlider(sl, q);
        sl->nameWidth = nameW;  // one stack, one line where the bars begin
      }
    }
  }
  return sec;
}

// The pages whose last column reaches down into the corner of the numbers (corner.h): that much wider, so that it ends beside
// them. devices_test finds the ones that need it ("cover no control in any tab").
static float cornerRoom(const DeviceDef& d, int tab) {
  static const struct { const char* type; bool inst; int tab; float room; } k[] = {
      {"crush", false, 0, 34}, {"pshift", false, 0, 56}, {"prism", false, 0, 18}, {"tala", false, 0, 22}, {"sdly", false, 0, 44},
      {"acen", true, 7, 50}, {"meldo", true, 1, 12}, {"meldo", true, 2, 12}};
  for (auto& q : k) if (d.type == q.type && d.inst == q.inst && tab == q.tab) return q.room;
  return 0;
}

// The groups of a designed page stand in columns that use the card's whole height. The first column begins under the
// presets; the next ones begin at the card's top, beside them (Ilja, 23 Dec 2026). The order stays the order of the sound:
// down a column, then the next column.
void DevicePanel::packGroups(View* page, const Tab& t, View* header) {
  const float room = kPanelH - 2 * kPad - 12, gap = 4;
  // how much room a group will take, from what it holds (nothing is laid out yet while the panel is built). Rather a
  // little too much than too little: a group that is thought smaller than it is would fall out of the card.
  auto size = [this](const Section& s) {
    float w = s.name.empty() ? 0 : 6.6f * s.name.size() + 12, h = s.name.empty() ? 0 : 14, picksH = 0, dialsW = 0, dialsH = 0;
    for (auto& col : s.cols) {
      std::vector<SkSize> stack;
      std::set<size_t> pairAt;  // after these dials stands a pair's small picture
      float linesName = 0, linesBar = 0, linesH = 0;  // the column's one-line sliders: the widest name, the widest bar
      for (auto& cells : col) {
        size_t n = 0;
        float rowW = 0, rowH = 0;
        for (auto& cell : cells) {
          if (cell.k == kToolsCell) {
            const InstPic* pic = fPic->inst();
            if (pic && pic->tools) { rowW += PicTools::kCell * (float)pic->tools->size(); rowH = std::max(rowH, PicTools::kH); }
            continue;
          }
          if (cell.choice) {
            const ChoiceDef* ch = fD.choice(cell.k);
            if (!ch) continue;
            const bool strip = !ch->check && !ch->action() && !ch->presets() && !tableChoice(ch->k) && !modelChoice(ch->k) && ChoiceStrip::fits(ch->opts);
            float cw = 18;
            if (strip) { for (auto& o : ch->opts) cw += 6.4f * o.second.size() + 14; }
            else cw = choiceRoom(*ch);
            rowW += cw + (rowW > 0 ? 4 : 0);
            rowH = std::max(rowH, strip && ch->label != s.name ? 38.f : 26.f);  // a strip without its name is as high as a button
            continue;
          }
          const ParamDef* q = fD.param(cell.k);
          if (!q) continue;
          if (cell.job == 3 && rowW > 0) { rowW += 4 + Slider::nameRoom(q->label) + kSliderGap + sliderBar(*q); continue; }  // a line of a table
          if (cell.job == 3) {
            linesName = std::max(linesName, Slider::nameRoom(q->label));
            linesBar = std::max(linesBar, sliderBar(*q));
            linesH += 18 + (linesH > 0 ? 3 : 0);
            continue;
          }
          if (stack.size() <= n) stack.resize(n + 1, SkSize::Make(0, 0));
          const float lw = 5.9f * q->label.size() + 6;
          stack[n].fWidth = std::max(stack[n].fWidth, std::max(lw, dialWide(*q, cell.job)));
          stack[n].fHeight += dialHigh(*q, cell.job) + (stack[n].fHeight > 0 ? 1 : 0);
          if (cell.pair) pairAt.insert(n);
          ++n;
        }
        if (rowH > 0) { picksH += rowH + 4; w = std::max(w, rowW); }
      }
      for (auto& z : stack) { dialsW += z.width() + 4; dialsH = std::max(dialsH, z.height()); }
      dialsW += (float)pairAt.size() * (PairMark::kW + 4);
      if (linesH > 0) { dialsW += linesName + kSliderGap + linesBar + 4; dialsH = std::max(dialsH, linesH); }
    }
    if (dialsH > 0) { w = std::max(w, dialsW + (s.floats ? 2 : 6)); h += dialsH + (s.floats ? 0 : 8); }
    return SkSize::Make(w, h + picksH);
  };
  // Every way to cut the row of groups into columns and shelves (a shelf = groups side by side) keeps the order of the
  // sound; the narrowest one that fits the card's height wins. At most nine groups: a few thousand ways, once per build.
  // Groups that wait for a word of the same choice ("model=dial") take turns: they share one place, as big as the biggest needs.
  auto turnOf = [&](size_t i) { const std::string& w = t.sections[i].when; const size_t e = w.find('='); return e == std::string::npos ? std::string() : w.substr(0, e); };
  std::vector<std::vector<size_t>> place;
  std::vector<SkSize> z;
  for (size_t i = 0; i < t.sections.size(); ++i) {
    if (i && !turnOf(i).empty() && turnOf(i) == turnOf(i - 1)) place.back().push_back(i);
    else place.push_back({i});
  }
  for (auto& p : place) {
    std::map<std::string, SkSize> sum;
    for (size_t i : p) {
      const SkSize q = size(t.sections[i]);
      SkSize& a = sum[t.sections[i].when];
      a = SkSize::Make(a.width() + (a.width() > 0 ? 6 : 0) + q.width(), std::max(a.height(), q.height()));
    }
    SkSize most = SkSize::Make(0, 0);
    for (auto& [w, a] : sum) most = SkSize::Make(std::max(most.width(), a.width()), std::max(most.height(), a.height()));
    z.push_back(most);
  }
  const size_t n = place.size();
  // the presets row with what a device adds to it, and a second line of buttons under it
  const float headW = std::max(250 + (hasSidechain(fD.type) ? 80 : 0) + (fD.type == "duck" ? 70 : 0) + fHeadMore + (similarButton(fD, fS) ? 41 : 0), fHeadExtra ? 430.f : 0.f);
  const float headH = header ? 32 + (fHeadExtra ? 30 : 0) : 0;
  float switchW = 0;
  if (const DeviceFamily* fam = familyOfType(fD.type, fD.inst)) {  // as wide as its longest text
    size_t longest = 0;
    for (auto& m : fam->modes) longest = std::max(longest, m.label.size());
    switchW = 6.8f * (float)(fam->name.size() + 2 + longest) + 34;
  }
  std::vector<int> cut(n, 0), best;  // before group i: 0 beside, 1 a new shelf, 2 a new column
  float bestW = 1e9f;
  std::function<void(size_t)> walk = [&](size_t i) {
    if (i == n) {
      float total = 0, colW = header ? headW : 0, colH = headH, shW = 0, shH = 0;
      bool ok = true;
      int cols = 1;
      size_t shelf0 = 0;  // the first group of the shelf that is being filled
      std::vector<SkSize> done;  // the columns before the last one
      for (size_t k = 0; k < n && ok; ++k) {
        if (k && cut[k] == 0) { shW += 6 + z[k].width(); const float h2 = std::max(shH, z[k].height()); colH += h2 - shH; shH = h2; }
        else {
          if (cut[k] == 2) { done.push_back(SkSize::Make(colW, colH)); total += colW + 6; colW = 0; colH = 0; ++cols; }
          else if (colH > 0) colH += gap;
          shW = z[k].width(); shH = z[k].height(); colH += shH;
          shelf0 = k;
        }
        colW = std::max(colW, shW);
        if (colH > room + 0.5f) ok = false;
      }
      if (ok && switchW > 0) {
        // A merged device's mode switch stands in the card's lower right corner: nothing may reach under it. In the last
        // column only the groups of its bottom shelf that stand under the switch count (a short Output group beside a tall
        // one leaves the corner free); of the columns before it, as far as the switch reaches, the whole height.
        const float low = room - 30 + 0.5f, top = colH - shH;
        float from = colW - shW;  // from the card's right edge to the bottom shelf's right end
        if (from > 0.5f && top - gap > low) ok = false;  // right of the shelf, what stands above it ends too low
        for (size_t k = n; k-- > shelf0 && from < switchW; from += z[k].width() + 6)
          if (top + z[k].height() > low) ok = false;
        float fromRight = colW + 6;
        for (size_t c = done.size(); c-- > 0 && fromRight < switchW; fromRight += done[c].width() + 6)
          if (done[c].height() > low) ok = false;
      }
      total += colW + cols * 0.01f;  // of two equally wide ways the one with fewer columns
      if (ok && total < bestW) { bestW = total; best = cut; }
      return;
    }
    // the first group stands under the presets, or, when it is too high for that, starts the next column
    for (int c = (i ? 0 : 1); c < (i || header ? 3 : 2); ++c) { cut[i] = c; walk(i + 1); }
  };
  if (n <= 10) walk(0);
  if (best.empty()) { best.assign(n, 2); if (n) best[0] = 1; }  // nothing fits (or too many groups): one group per column
  page->row().gap(6).alignItems(0);
  View *col = page->add<View>(), *shelf = nullptr;
  col->gap(gap).alignItems(0);
  if (header) {
    col->addChild(header->parent()->takeChild(header));
    if (fHeadExtra) col->addChild(fHeadExtra->parent()->takeChild(fHeadExtra));  // it stays the line under the presets
    fHeadPacked = true;
  }
  for (size_t k = 0; k < n; ++k) {
    if (best[k] == 2) { col = page->add<View>(); col->gap(gap).alignItems(0); shelf = nullptr; }
    if (!shelf || best[k] != 0) { shelf = col->add<View>(); shelf->row().gap(6).alignItems(0); }
    View* into = shelf;
    if (!t.sections[place[k][0]].when.empty()) {
      into = shelf->add<View>();
      into->row().gap(6).alignItems(0).shrink(0);
      fStacks.push_back(into);  // nobody's turn: it takes no room
    }
    for (size_t i : place[k]) {
      View* g = buildGroup(into, t.sections[i], true);
      if (!t.sections[i].when.empty()) fWhen.push_back({g, t.sections[i].when});
    }
  }
}

void DevicePanel::build() {
  fBig = fD.type == "eq" && fHost && fHost->floating && fHost->floating(fS.id);
  height(kPanelH).padding(0).alignItems(3);
  if (fBig) YGNodeStyleSetHeightAuto(node());
  clips = true;
  row();
  // ---- task WLP: the side rail (the web device's left column): power, the name sideways, remove
  const bool fractal = fS.type == "crk" && fS.pad < 0;
  auto* rail = add<DeviceRail>(fS.pad >= 0 ? "Kick in " + pads::noteName(fS.pad) : fD.name, fractal ? kFractalBlue : fD.color, &fS.on, fS.pad >= 0 ? "" : fxBrief(fD.type));
  rail->width(kRailW).alignItems(1).padding(5, 0).gap(2);
  fRail = rail;
  if (!fS.inst && fHost && fHost->drag) rail->tip = "Double-click: fold or open. Alt + double-click: all devices. Drag to move this device along the chain, or onto another track's header or Mixer strip. Alt or Shift: a copy. Cmd / Ctrl or Shift + click: pick several, to group them";
  else if (fHost && fHost->delay) rail->tip = "Double-click: fold or open. Alt + double-click: all devices. Right-click: menu";
  rail->tipFirst = [this, rail] {
    const std::string late = fHost && fHost->delay && fS.pad < 0 ? fHost->delay(fS.id) : "";
    return !rail->shortened() ? late : late.empty() ? fD.name : fD.name + " \xC2\xB7 " + late;
  };
  fPower = rail->add<IconButton>(IconButton::Power, [this] {
    fS.on = !fS.on;
    fPower->on = fS.on;
    fPower->invalidate();
    invalidate();
    emit("on");
  }, "On / off");
  if (!fD.inst && fHost && fHost->fair) {
    fPower->tip = "On / off. Alt + click: switch off with the level matched, for a fair compare";
    fPower->onAlt = [this] { fHost->fair(fS.id); };
  }
  fPower->on = fS.on;
  fPower->lit = fD.color;
  fPower->disc = true;
  fPower->width(22).height(22);
  if (fHost && fHost->placed) fPower->setHidden(true);  // Electrum switches both places together
  if (!fD.inst && !fD.midi && fS.pad < 0 && fHost && fHost->difference) {
    fDiffBtn = rail->add<IconButton>(IconButton::Difference, [this] { fHost->difference(fS.id); },
                                     "Difference: hear only what this effect changes, what it adds and what it takes away. Click again for the song. It is never saved or exported");
    fDiffBtn->width(22).height(20);
    fDiffBtn->on = fHost->differs && fHost->differs(fS.id);
  }
  if (fHost && fHost->remotesView) {
    fRcBtn = rail->add<IconButton>(IconButton::Remotes, [this] { showRemotes(!fRcOpen); }, "Remote Controls");
    fRcBtn->width(22).height(20);
    fRcBtn->lit = fD.color;
  }
  const bool inside = fHost && fHost->modsView && fHost->modsTrack;
  fModsBtn = rail->add<IconButton>(IconButton::Mods, [this, inside] {
    if (inside) showMods(!fModsOpen);
    else if (fHost && fHost->modulators) fHost->modulators(fS.id);
  }, "Modulators");
  fModsBtn->width(22).height(20);
  if (fHost && !inside && !fHost->modulators) fModsBtn->setHidden(true);  // Clip FX: rendered once, nothing moves them
  auto vis = [this] { showVisual(!fShowVis); };
  auto par = [this] { showParams(!fShowPar); };
  fRailTwin = rail->add<TwinButton>(true, vis, par);  // only while folded: both halves are hidden then
  View* room = rail->add<View>();
  room->grow(1);
  rail->room = room;
  rail->wordmark = fractal;
  if (fHost && fHost->change) {
    auto* ch = rail->add<IconButton>(IconButton::Change, [this] { fHost->change(fS.id); },
                                     std::string("Change: try other ") + (fS.inst ? "instruments on this track" : "effects in this place of the chain") +
                                         ". One click swaps it, a double-click keeps it, Escape brings this one back.");
    ch->width(22).height(20);
    fChangeBtn = ch;
  }
  auto* rm = rail->add<IconButton>(IconButton::Trash, [this] { if (fHost && fHost->remove) fHost->remove(fS.id); }, "Remove this device");
  if (fHost && fHost->placed) rm->setHidden(true);
  rm->width(22).height(20);
  if (!fD.inst && song::reducesGain(fD.type)) {  // on the rail's right edge, beside the name
    room->width(28);
    fRed = room->add<MeterView>(MeterView::Reduction, 3, 10);
    YGNodeStyleSetPositionType(fRed->node(), YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(fRed->node(), YGEdgeRight, 2);
    YGNodeStyleSetPosition(fRed->node(), YGEdgeTop, 4);
    YGNodeStyleSetPosition(fRed->node(), YGEdgeBottom, 4);
    YGNodeStyleSetHeightAuto(fRed->node());
    fRed->setHidden(true);
  }
  fName = nullptr;
  if (inside) {
    fMods = add<DeviceMods>(this, fHost);
    fModsOpen = fHost->modsView(fS.id).first;
    fMods->setHidden(!fModsOpen);
    syncMods();
  }
  // ---- body: picture | parameters
  fBody = add<View>();
  fBody->row().padding(kPad).gap(kPad).alignItems(3);
  if (fBig) fBody->wrap().width(bigEq.width() + 2 * kPad);  // the graph takes the first line, the controls the second
  fPic = fBody->add<PictureView>(fD, fS, picWidth(), picHeight());
  if (fD.type == "grid" && fD.inst) buildGrid();
  fPic->onTouch = [this](const std::string& k) {
    if (k.rfind("menu:", 0) == 0) {
      const SkRect r = fPic->winRect();
      if (const ChoiceDef* ch = fD.choice(k.substr(5))) choiceMenu(ch, {r.left() + fPic->pressAt.x(), r.top() + fPic->pressAt.y()});
      else if (fD.type == "venom") linkMenu(k.substr(5), {r.left() + fPic->pressAt.x(), r.top() + fPic->pressAt.y()});
      return;
    }
    if (k.rfind("place:", 0) == 0) {  // Electrum's picture: "place:a:inst", "place:a:preset", "place:a:open"
      const SkRect r = fPic->winRect();
      const int at = k[6] == 'b';
      if (k.substr(8) != "open") placeMenu(at, k.substr(8) == "preset", {r.left() + fPic->pressAt.x(), r.top() + fPic->pressAt.y()});
      else if (fHost && fHost->openPlace) fHost->openPlace(at);
      return;
    }
    if (k.rfind("tab:", 0) == 0) { selectTab(std::atoi(k.c_str() + 4)); return; }
    if (k == "open:rack") {
      if (fHost && fHost->rackWindow) fHost->rackWindow(fS.id);
      return;
    }
    if (fPic->inst() && !fS.preset.empty()) fS.preset.clear();
    if (const int osc = fD.type == "venom" ? wavetableOf(k) : -1; osc >= 0 && fTab < 2 && fTab != osc) selectTab(osc);  // the controls follow the hand
    if (fD.type == "kick" && (k == "pc" || k == "ac")) { sync(); return; }  // the pen is still down: the kick is made anew when it lifts
    sync();
    emit(k);
  };
  fPic->onTools = [this](SkPoint at) { toolsMenu(at); };
  fPic->onHold = [this](const std::string& k, int phase) { if (fHost && fHost->touch) fHost->touch(fS, k, phase); };
  fPic->onHear = [this](int pitch, bool on) { if (fHost && fHost->hear) fHost->hear(fS.pad >= 0 ? 36 + fS.pad : pitch, on); };
  if ((fD.inst && hearsVoice(fD.type)) || fD.type == "sing") fPic->voice = [this] { return voiceNow(); };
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
  fPic->onPadSwap = [this](int pad, int dir, SkPoint at) {
    if (!fHost || !fHost->similar) return;
    const SkRect w = fPic->winRect();
    fHost->similar((dir ? "pad:" : "padmenu:") + std::to_string(pad), dir, {w.left() + at.x(), w.top() + at.y()});
  };
  fPic->onSteps = [this] { fS.preset.clear(); if (fPresetLabel) fPresetLabel->setText(presetText()); emit("steps"); };
  if (wantsLive()) {  // stage 9b: a level meter at the picture's right edge (drawn in the window's one meter pass)
    fPic->row().justify(2).alignItems(2).padding(6);
    fMeter = fPic->add<MeterView>(MeterView::StereoBar, 8, kPicH - 40);  // below the twin button
  }
  if (fD.family == Family::Plugin && fHost && fHost->openPluginWindow) {
    fPic->add<PlugDoor>(fD.name, [this] { fHost->openPluginWindow(fS); }, [this] { return fHost->pluginWindowOpen && fHost->pluginWindowOpen(fS); });
  }
  if (fRcBtn) { fRc = fBody->add<View>(); fRc->setHidden(true); }
  View* side = fBody->add<ParamCard>();
  fSide = side;
  side->alignItems(0).gap(5).padding(6, 8);
  if (fBig) side->width(bigEq.width());  // it fills the line under the graph
  // the preset row (top left) with the tabs next to it
  View* topRow = fTopRow = side->add<View>();
  topRow->row().alignItems(1).gap(6).alignSelf(3);
  View* top = topRow->add<PresetPill>();
  top->row().alignItems(1).gap(1).padding(1, 3);
  top->add<IconButton>(IconButton::Prev, [this] { stepPreset(-1); }, "Previous preset");
  auto* pb = top->add<PresetButton>(presetText());
  pb->onStep = [this](int d) { stepPreset(d); };
  pb->onArrow = [this, pb](Key k) {
    openPresets(pb->winRect());
    if (View* w = window() ? window()->topLayer() : nullptr) { KeyEvent e; e.key = k; w->key(e); }
  };
  pb->tip = "Presets: click, then the arrow keys play them live (scroll to step, right-click for the list)";
  pb->width(132).shrink(0);  // the same size for every preset (Ilja, 22 Dec 2026); a longer name ends in dots, the wheel shows it whole
  pb->label()->shrink(1);
  pb->label()->scrolls = 4;  // a name: the layout check lets it end in dots
  fPresetLabel = pb->label();
  fPresetBtn = pb;
  pb->onClick = [this, pb] {
    pb->focus();  // after the wheel closes the arrow keys open it again
    openPresets(pb->winRect());
  };
  pb->onRightClick = [this, pb] {
    const SkRect r = pb->winRect();
    openMenu(*window(), presetMenu(), {r.left(), r.bottom() + 2});
  };
  top->add<IconButton>(IconButton::Next, [this] { stepPreset(1); }, "Next preset");
  if (similarButton(fD, fS) && fHost && fHost->similar) {  // similar sounds (native/app/similar)
    const bool kit = fD.type == "drums", smp = fD.type == "sampler" || fD.type == "emit" || fD.type == "vgrain";
    auto* sim = top->add<IconButton>(IconButton::Similar, [] {},
                                     kit ? "Similar sounds: swap every pad for a sound like the one it has (the arrows go back and on, right-click for more; locked pads stay)"
                                         : smp ? "Similar sound: swap the sample for one of your samples that sounds like it (the arrows go back and on, right-click for the list)"
                                               : "Similar sound: swap to the preset that sounds most like this one (the arrows go back and on, right-click for the list)");
    sim->onClick = [this, sim] { fHost->similar("inst", sim->dir, {sim->winRect().left(), sim->winRect().bottom() + 2}); };
    sim->onRight = [this, sim] { fHost->similar("menu", 0, {sim->winRect().left(), sim->winRect().bottom() + 2}); };
    sim->cmd = "similar.next";
    sim->steps = true;  // arrows of its own (Ilja, 25 Dec 2026)
    sim->width(40);
  }
  fTabsBar = topRow->add<View>();
  fTabsBar->row().gap(2).shrink(0);
  if (fPic->inst() && fPic->inst()->pen) buildPen();
  if (fPic->inst() && fPic->inst()->pads) buildPads(topRow);
  if (fD.type == "vxsyn" || fD.type == "sing") buildVoice(topRow);
  if (fD.inst && fD.type == "vxkit") {
    View* row = fHeadExtra = side->add<View>();
    row->row().gap(4).alignItems(1).shrink(0);
    buildVoice(row);
  }
  // the modulators (Map) at the card's top right, where the web device had its eye / pin buttons
  topRow->add<View>()->grow(1);  // pushes the rest to the right; the card is as wide as the row needs
  // the pin, at the card's top right as in the web app
  if (fHost && fHost->floatDevice && fS.pad < 0) {
    const bool out = fHost->floating && fHost->floating(fS.id);
    auto* pin = topRow->add<IconButton>(IconButton::Pin, [this, out] { out ? fHost->unfloat(fS.id) : fHost->floatDevice(fS.id); },
                                      out ? "Unpin: put this device back in the device panel"
                                          : "Pin: show this device in its own window over the arrangement, so you can watch and change it while you work on other tracks");
    pin->width(22).height(20);
    pin->on = out;
    pin->lit = fD.color;
  }
  if (fS.pad < 0 && !(fHost && fHost->placed)) topRow->add<IconButton>(IconButton::Map, [this] { if (fHost && fHost->modulators) fHost->modulators(fS.id); }, "Map: let an LFO, envelope or sidechain move this device's knobs");
  if (hasSidechain(fD.type) && fHost && fHost->sidechainMenu) {  // which track the device listens to
    fKeyBtn = topRow->add<Button>("Sidechain", [this] { sidechainMenu(); })->drop();
    fKeyBtn->shrink(0);
    fKeyBtn->tip = "Sidechain: the track this device listens to";
  }
  if (fD.type == "duck" && fHost && fHost->openDuck) {
    auto* b = topRow->add<Button>("Window", [this] { fHost->openDuck(fS.id); });
    b->shrink(0);
    b->tip = "Open the sidechain window: every setting with the live picture, and it stays while you work on other tracks";
  }
  for (int i = 0; i < (int)fD.tabs.size() && fD.tabs.size() > 1; ++i) {
    auto* b = fTabsBar->add<Button>(fD.tabs[i].name, [this, i] { selectTab(i); });
    b->tip = fD.tabs[i].tip;
    if (fD.inst && fD.type == "venom" && i < 2) YGNodeStyleSetMargin(b->node(), YGEdgeRight, 6);  // two things, not the halves of one switch
    fTabBtns.push_back(b);
  }
  View* pagesIn = side;
  if (fD.type == "eq") {  // the band editor, with the EQ's own dials beside it
    pagesIn = side->add<View>();
    pagesIn->row().gap(8).alignItems(0);
    if (fBig) { pagesIn->alignSelf(3); pagesIn->add<View>()->grow(1); }  // the band's controls in the middle, the EQ's own dials at the right
    buildEq(pagesIn);
    if (fBig) pagesIn->add<View>()->grow(1);
  }
  // pages
  bool t0Packed = false;
  for (auto& t : fD.tabs) {
    View* page = pagesIn->add<View>();
    page->row().wrap().gap(6).alignItems(0);
    if (t.width > 0) page->width(t.width);
    if (const float more = cornerRoom(fD, (int)(&t - fD.tabs.data())); more > 0) YGNodeStyleSetPadding(page->node(), YGEdgeRight, more);
    if (fD.inst && fD.type == "cortex" && &t == &fD.tabs.front()) buildMic(page);
    if (fD.inst && fD.type == "cortex" && t.name == "Train" && fHost && fHost->train) {
      TrainBox::Host h;
      h.live = fHost->train;
      h.ask = [this](TrainAsk a, const std::string& text) { if (fHost->trainAsk) fHost->trainAsk(fS, a, text); };
      h.song = fHost->samples;
      fTrain = page->add<TrainBox>(std::move(h));
    }
    if (fD.designed && fD.tabs.size() == 1 && pagesIn == side && page->children().empty()) {
      packGroups(page, t, topRow);
      t0Packed = true;
    }
    View* stack = nullptr;  // a column of groups under each other
    for (size_t i = 0; i < t.sections.size(); ++i) {
      const Section& s = t.sections[i];
      if (t0Packed) break;
      if (!s.cols.empty()) {
        if (!s.under) stack = nullptr;
        if (!stack && i + 1 < t.sections.size() && t.sections[i + 1].under) {
          stack = page->add<View>();
          stack->gap(fD.type == "venom" ? 0 : 4).alignItems(0).shrink(0);  // Ballistic's Tune ends just above the numbers in the corner
          fStacks.push_back(stack);
        }
        View* g = buildGroup(stack ? stack : page, s, t.sections.size() > 1 || fD.designed);
        if (!s.when.empty()) fWhen.push_back({g, s.when});
        continue;
      }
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
      const size_t per = (size_t)s.perRow;
      for (size_t i = 0; i < ps.size(); i += per) {
        DialRow* row = dialsCol->add<DialRow>();
        row->row().padding(4, 4).gap(2);
        for (size_t j = i; j < std::min(ps.size(), i + per); ++j) {
          const ParamDef* q = ps[j];
          wireDial(row->addDial(q->label, fD.color, Dial::kStd), q);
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
          if (fD.type == "eq") { dialsCol->alignItems(0); cr->width(215); }  // two short rows
        }
        for (auto& k : s.choices) {
          const ChoiceDef* ch = fD.choice(k);
          if (!ch) continue;
          addChoice(cr, ch);
        }
      }
    }
    fPages.push_back(page);
  }
  // the card's free lower right corner: the switch between a merged device's modes, then the Mix and the Gain in the bend of its line
  View* corner = side->add<View>();
  if (fD.blends() && fD.type != "mband") corner->alignItems(2).gap(4);  // the switch over the numbers: beside them it is wider than a small card
  else corner->row().alignItems(1).gap(6);
  YGNodeStyleSetPositionType(corner->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(corner->node(), YGEdgeRight, 1);
  YGNodeStyleSetPosition(corner->node(), YGEdgeBottom, 1);
  YGNodeStyleSetMaxWidthPercent(corner->node(), 99);  // with a wide font (Windows) the mode button gives way, the row stays in the card
  if (fHost && fHost->modeItems && fS.pad < 0)
    if (const DeviceFamily* fam = familyOfType(fD.type, fD.inst)) {  // one of a merged device's modes: switch to another
      fModeBtn = corner->add<Button>("", [this] {
        const SkRect r = fModeBtn->winRect();
        auto items = fHost->modeItems(fS.id);
        if (window() && !items.empty()) openMenu(*window(), std::move(items), {r.left(), r.bottom() + 2});
      })->drop();
      fModeBtn->height(20).shrink(1);
      if (fD.blends()) YGNodeStyleSetMargin(fModeBtn->node(), YGEdgeRight, 6);
      fModeBtn->tip = fam->name + (fam->inst ? ": pick another one, the notes and the effects stay" : ": the same device in another mode. The knobs both modes have keep their settings");
    }
  if (!fD.midi) buildCorner(corner);
  if (fRc) {  // the first 8 dials, then the sliders if there is room; the panel remembers whether it was open
    fRcFirst = {RemotePage{"Page 1", {}}};
    size_t at = 0;
    auto first = [&](const std::string& k, const View* c) {
      if (at >= 8) return;
      bool sometimes = false;  // a control that shows only while a setting is on is no first choice
      for (auto& w : fWhen) if (w.when[0] != '!') for (const View* v = c; v && v != this; v = v->parent()) sometimes = sometimes || v == w.group;
      if (!sometimes) fRcFirst[0].s[at++] = k;
    };
    const MainDials& top = mainDials(fD);  // the two that change the sound the most stand in front
    for (const std::string& m : {top.a, top.b}) {
      for (auto& [k, d] : fDials) if (k == m) first(k, d);
      for (auto& [k, sl] : fSliders) if (k == m) first(k, sl);
    }
    for (auto& [k, d] : fDials) if (k != top.a && k != top.b) first(k, d);
    for (auto& [k, sl] : fSliders) if (k != top.a && k != top.b) first(k, sl);
    if (fDials.empty() && fSliders.empty()) fRcBtn->setHidden(true);
    else std::tie(fRcOpen, fRcPage) = fHost->remotesView(fS.id);
  }
  if (fD.type == "sdly") buildDelay(side);
  fCtl = fPic->add<PicControls>(this);
  // the twin button lies over both halves, so it comes last
  fTwin = fBody->add<TwinButton>(false, vis, par);
  fTwin->onMenu = fRailTwin->onMenu = [this](SkPoint at) { openMenu(*window(), pictureMenu(), at); };
  if (fBig) fTwin->setHidden(true);  // the window is the graph with its controls: nothing to fold
  YGNodeStyleSetPositionType(fTwin->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(fTwin->node(), YGEdgeTop, 12);  // the preset box's own top: the body's 6 and the card's 6
  if (fD.type == "eq" && !fChoices.empty()) {  // beside the Analyser switch, as the web app's "..." was
    auto* b = fChoices.back().second->parent()->add<Button>("Display...", [this] { eqDisplayMenu(); })->drop();
    b->tip = "Analyser display: speed, resolution, tilt, range and the peak line";
    fEqDisplay = b;
    if (!fBig && fHost && fHost->floatDevice && fS.pad < 0) {
      auto* w = b->parent()->add<Button>("Window", [this] { fHost->floatDevice(fS.id); });
      w->tip = "Open this EQ in its own large window. It stays while you work on other tracks";
    }
  }
  selectTab(0);
  sync();
  int bits = fHost && fHost->shownView && !fS.id.empty() ? fHost->shownView(fS.id) : -1;
  if (bits < 0) if (auto it = shownMemo().find(fS.id); it != shownMemo().end()) bits = it->second;
  if (bits > 0) {  // (0 = never folded)
    fShowVis = bits & 1;
    fShowPar = bits & 2;
    if (bits >> 2) fBefore = bits >> 2;
    if (folded() && fHost && fHost->floating && fHost->floating(fS.id)) { fShowVis = fBefore & 1; fShowPar = fBefore & 2; }  // a window of its own opens open
  }
  applyShown();
  if (fRcOpen) buildRemotes();
}

// ---- Sample Delay: the value to type, one step earlier or later, and back in time
double DevicePanel::delaySnap(double ms) const {
  auto it = fS.s.find("u");
  if (it == fS.s.end() || it->second != "smp") return std::round(ms * 100) / 100;
  return std::round(std::lround(ms * soundRate() / 1000) * 1000 / soundRate() * 1e4) / 1e4;  // a whole sample
}

void DevicePanel::buildDelay(View* side) {
  View* row = side->add<View>();
  row->row().gap(4).alignItems(1);
  auto step = [this](IconButton* b, int d) {
    b->onClick = [this, b, d] { setDelay(fS.v["ms"] + d * (b->shift ? 10 : 1) * (fS.s["u"] == "smp" ? 1000 / soundRate() : 1.0)); };
  };
  step(row->add<IconButton>(IconButton::Prev, nullptr, "One step earlier (Shift: 10)"), -1);
  fDelayMs = row->add<NumberField>(0, -200, 200, "ms", 2);
  fDelayMs->step = 1;
  fDelayMs->onChange = [this](double v) { if (!fSyncing) setDelay(v); };
  const double n = std::floor(200 * soundRate() / 1000);
  fDelaySmp = row->add<NumberField>(0, -n, n, "smp", 0);
  fDelaySmp->step = 1;
  fDelaySmp->onChange = [this](double v) { if (!fSyncing) setDelay(std::round(v) * 1000 / soundRate()); };
  fDelayMs->tip = fDelaySmp->tip = "Drag, or click to type a value. Negative is earlier";
  step(row->add<IconButton>(IconButton::Next, nullptr, "One step later (Shift: 10)"), 1);
  row->add<Button>("0", [this] { setDelay(0); })->tip = "Back in time (0)";
}

void DevicePanel::setDelay(double ms) {
  ms = std::clamp(std::round(ms * 1e4) / 1e4, -200.0, 200.0);
  if (ms != fS.v["ms"]) setValue("ms", ms);
}

const std::string kStar = "\xE2\x98\x85 ";
// Wavetable and Ballistic also play the song's own tables: "u<number>" in Wavetable, 16 + the number in Ballistic
bool DevicePanel::tableChoice(const std::string& k) const {
  return fD.inst && ((fD.type == "wtab" && k == "wt") || (fD.type == "venom" && (k == "aw" || k == "bw")));
}
std::string DevicePanel::tableId(const std::string& n) const { return fD.type == "wtab" ? "u" + n : std::to_string(16 + std::atoll(n.c_str())); }

// ---- Ballistic's Source (docs/native-ui/devices.md, "Casts"): blocks Table | Cast, and the cast's name with its list
namespace {
// which cast an oscillator had when it went back to its table, by device and setting: only while the app runs
std::unordered_map<std::string, std::string>& castMemo() {
  static std::unordered_map<std::string, std::string> m;
  return m;
}
}  // namespace

bool DevicePanel::holds(const std::string& when) const {
  const bool off = when[0] == '!';
  std::string k = when.substr(off), is;  // "key": it is on; "key=a,b": its word is a or b
  if (const size_t e = k.find('='); e != std::string::npos) { is = "," + k.substr(e + 1) + ","; k.resize(e); }
  const auto s = fS.s.find(k);
  if (!is.empty()) return (s != fS.s.end() && is.find("," + s->second + ",") != std::string::npos) != off;
  const auto v = fS.v.find(k);
  const bool on = s != fS.s.end() ? s->second == "true" || std::atof(s->second.c_str()) != 0 : v != fS.v.end() && v->second != 0;
  return on != off;
}

bool DevicePanel::parted(const View* v) const {
  for (; v && v != this; v = v->parent())
    for (auto& w : fWhen) if (w.group == v && !holds(w.when)) return true;
  return false;
}

std::string DevicePanel::castName(const std::string& k) const {
  if (!holds(k)) return {};
  const std::string& n = fS.s.at(k);
  if (const fm::Value r = cast::builtIn(std::atoll(n.c_str())); r.isObj()) return std::string(r.get("name").str());
  if (fHost && fHost->casts) for (auto& [number, name] : fHost->casts()) if (number == n) return name;
  return std::string("Missing ") + cast::kShownName;
}

void DevicePanel::addCast(View* to, const ChoiceDef* ch) {
  View* box = to->add<View>();
  box->gap(4).alignItems(0);
  auto* st = box->add<ChoiceStrip>(ch->label, std::vector<std::pair<std::string, std::string>>{{"0", "Table"}, {"1", cast::kShownName}}, fD.color);
  auto* b = box->add<Button>("");
  st->onPick = [this, ch, st](const std::string& v) {
    if (v == "0") { pickCast(ch, "0"); return; }
    const auto have = fHost && fHost->casts ? fHost->casts() : std::vector<std::pair<std::string, std::string>>();
    std::string n = have.empty() ? "" : have.back().first;
    const std::string& was = castMemo()[fS.id + "/" + ch->k];
    for (auto& [number, name] : have) if (number == was) n = number;
    if (cast::builtIn(std::atoll(was.c_str())).isObj()) n = was;
    if (!n.empty()) { pickCast(ch, n); return; }
    syncCasts();  // the song has none yet: it stays with its table until one is made
    const SkRect r = st->winRect();
    castMenu(ch, {r.left(), r.bottom() + 2});
  };
  st->onMenu = [this, ch](SkPoint at) { castMenu(ch, at); };
  b->onClick = [this, ch, b] {
    const SkRect r = b->winRect();
    castMenu(ch, {r.left(), r.bottom() + 2});
  };
  b->width(118).shrink(0);
  b->label()->shrink(1);
  b->label()->scrolls = 4;  // a name: the layout check lets it end in dots
  fCastStrips.push_back({ch->k, st});
  fChoices.push_back({ch->k, b});
}

void DevicePanel::pickCast(const ChoiceDef* ch, const std::string& number) {
  if (holds(ch->k)) castMemo()[fS.id + "/" + ch->k] = fS.s[ch->k];
  if (fS.s[ch->k] == number) { sync(); return; }
  fS.s[ch->k] = number;
  fS.nums.insert(ch->k);
  fS.preset.clear();
  sync();
  emit("c:" + ch->k);
}

void DevicePanel::syncCasts() {
  for (auto& [k, st] : fCastStrips) st->setValue(holds(k) ? "1" : "0");
  for (auto& w : fWhen) w.group->setHidden(!holds(w.when));
  for (View* s : fStacks) {  // a column with nothing in it takes no room
    bool any = false;
    for (auto& c : s->children()) any = any || !c->hidden();
    s->setHidden(!any);
  }
}

void DevicePanel::castMenu(const ChoiceDef* ch, SkPoint at) {
  if (!window()) return;
  const int osc = ch->k[0] == 'b';
  std::vector<ui::MenuItem> items;
  if (fHost && fHost->casts)
    for (auto& [n, name] : fHost->casts()) {
      ui::MenuItem m{name, [this, ch, n = n] { pickCast(ch, n); }};
      m.check = true;
      m.checked = fS.s[ch->k] == n;
      items.push_back(std::move(m));
    }
  if (fHost && fHost->castAsk) {
    auto ask = [this, osc](std::string what) { return [this, osc, what = std::move(what)] { if (fHost && fHost->castAsk) fHost->castAsk(fS, osc, what); }; };
    ui::MenuItem own{"From Fortuan", {}};  // the app's own, by kind
    for (const cast::Shelf& shelf : cast::shelves()) {
      ui::MenuItem kind{shelf.name, {}};
      for (const auto& [k, name] : shelf.sounds) {
        const std::string n = std::to_string(k);
        ui::MenuItem m{name, ask("own:" + n)};
        m.check = true;
        m.checked = fS.s[ch->k] == n;
        kind.kids.push_back(std::move(m));
      }
      own.kids.push_back(std::move(kind));
    }
    items.push_back(std::move(own));
    ui::MenuItem from{"From a sound\xE2\x80\xA6", {}};
    if (fHost->samples) for (auto& [id, name] : fHost->samples()) from.kids.push_back({name, ask("audio:" + id)});
    from.kids.push_back({"Load a file\xE2\x80\xA6", ask("file")});
    from.tip = std::string("Listens to a recorded sound and makes a ") + cast::kShownName + " of it: its waves, its pitch curve, its level curve and its attack";
    items.push_back(std::move(from));
    if (fHost->castCan && fHost->castCan("blend")) items.push_back({"Blend two\xE2\x80\xA6", ask("blend")});
    if (fHost->castCan && fHost->castCan("edit") && holds(ch->k)) items.push_back({"Edit\xE2\x80\xA6", ask("edit")});
  }
  if (!items.empty()) openMenu(*window(), std::move(items), at);
}

// ---- Talavera's own sounds
static std::vector<std::string> commaList(const std::string& s) {
  std::vector<std::string> o;
  for (size_t i = 0; i < s.size();) {
    const size_t e = std::min(s.find(',', i), s.size());
    if (e > i) o.push_back(s.substr(i, e - i));
    i = e + 1;
  }
  return o;
}

void DevicePanel::soundsMenu(const ChoiceDef* ch, SkPoint at) {
  if (!window()) return;
  const std::vector<std::string> has = commaList(fS.s[ch->k]);
  auto put = [this, ch](const std::vector<std::string>& ids) {
    std::string s;
    for (const std::string& i : ids) s += (s.empty() ? "" : ",") + i;
    fS.s[ch->k] = s;
    if (!s.empty()) fS.s["tiles"] = "own";
    fS.preset.clear();
    sync();
    emit("c:" + ch->k);
  };
  std::vector<ui::MenuItem> items;
  if (fHost && fHost->loadSample) items.push_back({"Load a file\xE2\x80\xA6", [this, put, has] {
    fHost->loadSample([put, has](const std::string& id) { if (id.empty()) return; auto v = has; if (std::find(v.begin(), v.end(), id) == v.end()) v.push_back(id); put(v); });
  }});
  if (fHost && fHost->samples) {
    const auto all = fHost->samples();
    if (!all.empty()) items.push_back(ui::MenuItem{"-"});
    for (const auto& [id, name] : all) {
      const bool in = std::find(has.begin(), has.end(), id) != has.end();
      ui::MenuItem m{name, [put, has, id = id, in] { auto v = has; if (in) std::erase(v, id); else v.push_back(id); put(v); }};
      m.check = true;
      m.checked = in;
      items.push_back(std::move(m));
    }
  }
  if (!has.empty()) { items.push_back(ui::MenuItem{"-"}); items.push_back({"Take all out", [put] { put({}); }}); }
  if (!items.empty()) openMenu(*window(), std::move(items), at);
}

void DevicePanel::tilesPicked(const std::string& key) {
  if ((fD.type != "tala" && fD.type != "chim") || fD.inst || key != "c:tiles" || !window()) return;
  const std::string t = fS.s["tiles"];
  if (t == "track" && fS.keySrc.empty() && fKeyBtn && fHost && fHost->sidechainMenu) sidechainMenu();
  if (t == "own" && fS.s["own"].empty())
    for (auto& [k, b] : fChoices) if (k == "own") if (const ChoiceDef* ch = fD.choice(k)) { const SkRect r = b->winRect(); soundsMenu(ch, {r.left(), r.bottom() + 2}); }
}

// ---- the Volume Shaper (vol_shape.h)
bool DevicePanel::keyed() const { return !fS.keySrc.empty() && (fD.type != "ftvs" || vshape::start(fS) != vshape::Start::Bars); }

void DevicePanel::volShaped(const std::string& key) {
  if (fD.type != "ftvs" || fD.inst) return;
  if (key == "c:trig") {
    const auto from = vshape::start(fS);
    if (from != vshape::Start::Bars && fHost && fHost->triggerTrack) {
      const std::string src = fHost->triggerTrack(fS, from == vshape::Start::Notes);
      if (src != fS.keySrc) fS.s["nf"].clear();
      fS.keySrc = src;
    }
  } else if (key == "c:bs") {  // a band picked while the sound is whole: split it
    const std::string& b = fS.s["bs"];
    if (vshape::bands(fS) == 1 && b != "111") fS.s["bnd"] = b.size() > 1 && b[1] == '1' ? "3" : "2";
  } else if (key != "c:bnd" && key != "c:nf") return;
  sync();
}

std::string DevicePanel::choiceSays(const ChoiceDef* ch) const {
  const auto it = fS.s.find(ch->k);
  const std::string v = it == fS.s.end() ? "" : it->second;
  if (trackChoice(ch->k) && !v.empty()) {  // a track's id: its name
    const std::string n = fHost && fHost->trackLook ? fHost->trackLook(v).first : std::string();
    return n.empty() ? "missing track" : n;
  }
  if (soundsChoice(ch->k)) {
    const std::vector<std::string> ids = commaList(v);
    if (ids.empty()) return {};
    if (ids.size() > 1) return std::to_string(ids.size()) + " sounds";
    if (fHost && fHost->samples) for (auto& [id, name] : fHost->samples()) if (id == ids[0]) return name;
    return "missing sound";
  }
  if (!ownList(ch->k) || fD.type != "ftvs") return {};
  if (ch->k == "nf") {
    if (v.empty()) return {};
    if (fHost && fHost->trackNotes) for (auto& [p, name] : fHost->trackNotes(fS.keySrc)) if (std::to_string(p) == v) return name;
    return pr::noteName(std::atoi(v.c_str()));
  }
  if (vshape::bands(fS) != 2) return {};
  const auto on = vshape::follow(fS);
  return on[0] && on[2] ? "All" : on[0] ? "Low" : "High";
}

// the list of a choice's values
void DevicePanel::choiceMenu(const ChoiceDef* ch, SkPoint at) {
  if (castChoice(ch->k)) { castMenu(ch, at); return; }
  if (soundsChoice(ch->k)) { soundsMenu(ch, at); return; }
  if (ownList(ch->k) && !trackChoice(ch->k) && window()) {
    std::vector<std::pair<std::string, std::string>> opts = ch->opts;
    const std::string says = choiceSays(ch);
    if (ch->k == "nf" && fHost && fHost->trackNotes)
      for (auto& [p, name] : fHost->trackNotes(fS.keySrc)) opts.push_back({std::to_string(p), name});
    if (ch->k == "bs" && vshape::bands(fS) == 2)
      std::erase_if(opts, [](auto& o) { return o.first != "100" && o.first != "001" && o.first != "111"; });
    std::vector<ui::MenuItem> items;
    for (auto& [v, l] : opts) {
      ui::MenuItem m{l, [this, ch, v = v] {
        fS.s[ch->k] = v;
        fS.preset.clear();
        sync();
        emit("c:" + ch->k);
      }};
      m.check = true;
      m.checked = says.empty() ? fS.s[ch->k] == v || (fS.s[ch->k].empty() && &v == &opts.front().first) : l == says;
      items.push_back(std::move(m));
    }
    openMenu(*window(), std::move(items), at);
    return;
  }
  if (trackChoice(ch->k) && fHost && fHost->noteTracks && window()) {  // the song's tracks that play notes
    auto now = fS.s.find(ch->k);
    openMenu(*window(), fHost->noteTracks(now == fS.s.end() ? std::string() : now->second, fD.type == "kstone" || fD.type == "tide" || fD.type == "ntide" || fm::scene::songNotesFx(fD.type), [this, ch](std::string id) {
      fS.s[ch->k] = std::move(id);
      sync();
      emit("c:" + ch->k);
    }), at);
    return;
  }
  std::vector<ui::MenuItem> items;
  const bool sample = fD.inst && ch->k == "buf";
  auto opts = ch->opts;
  if (sample && fHost && fHost->samples) {  // the song's own audio, before "Load a file"
    auto own = fHost->samples();
    opts.insert(opts.end() - 1, own.begin(), own.end());
  }
  if (tableChoice(ch->k) && fHost && fHost->tables)  // the song's own wavetables
    for (auto& [n, name] : fHost->tables()) opts.push_back({tableId(n), kStar + name});
  const size_t models = opts.size();
  if (modelChoice(ch->k) && fHost && fHost->models) for (auto& [id, name] : fHost->models()) opts.push_back({id, "Mine \xC2\xB7 " + name});
  for (auto& [v, l] : opts) {
    ui::MenuItem m{l, [this, ch, sample, mine = opts.size() > models && v.rfind("mine-", 0) == 0, v = v] {
      if (mine) { if (fHost && fHost->useModel) fHost->useModel(fS, ch->k, v); return; }  // it goes into the song too
      if (ch->presets()) {  // the instrument's preset list
        for (int i = 0; i < (int)fD.presets.size(); ++i) if (fD.presets[i].id == v) applyPreset(i);
        return;
      }
      fS.s[ch->k] = v;
      if (tableChoice(ch->k) && fD.type == "venom") fS.nums.insert(ch->k);  // the engine wants a number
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
      if (pads::own(ch->k)) { fS.preset.clear(); if (ch->k == "pad:chk") pads::store(fS); else pads::typed(fS); }
      sync();
      emit("c:" + ch->k);
    }};
    m.check = true;
    m.checked = (ch->presets() ? fS.preset : fS.s[ch->k]) == v;
    items.push_back(m);
  }
  openMenu(*window(), items, at);
}

// Ballistic's matrix: the list of sources ("msN") or targets ("mtN") of one link
void DevicePanel::linkMenu(const std::string& key, SkPoint at) {
  if (key.size() < 3 || !window()) return;
  const bool source = key[1] == 's';
  const std::string n = key.substr(2);
  std::vector<ui::MenuItem> items;
  const int now = (int)fS.v["m" + std::string(source ? "s" : "t") + n];
  for (int i = 0; i < (source ? kBallisticSources : kBallisticTargets); ++i) {
    ui::MenuItem m{i ? (source ? ballisticSource(i) : ballisticTarget(i)) : "None", [this, key, n, source, i] {
      fS.v[key] = i;
      const bool whole = fS.v["ms" + n] >= 1 && fS.v["mt" + n] >= 1;
      if (whole && fS.v["ma" + n] == 0) { fS.v["ma" + n] = .5; emit("ma" + n); }  // a new link does something at once
      fS.preset.clear();
      sync();
      emit(key);
      if (!source && i == 0) return;
      if (source && i && fS.v["mt" + n] < 1) fPic->onTouch("menu:mt" + n);  // a source alone does nothing: its target next
    }};
    m.check = true;
    m.checked = i == now;
    items.push_back(m);
  }
  openMenu(*window(), items, at);
}

void DevicePanel::canvasPut(const char* key, const std::string& text) {
  fS.s[key] = text;
  fS.preset.clear();
  sync();
  fPic->invalidate();
  emit(std::string("c:") + key);
}

// Canvas: a photo that becomes the picture, a sound that lies under it
void DevicePanel::canvasFile(bool photo) {
  if (!fHost) return;
  auto put = [this, w = std::weak_ptr<int>(fAlive)](const char* key, const std::string& text) { if (!w.expired() && !text.empty()) canvasPut(key, text); };
  if (!photo) { if (fHost->loadSample) fHost->loadSample([put](const std::string& id) { put("buf", id); }); return; }
  if (fHost->loadPicture) fHost->loadPicture([put](const std::string& sheet) { put("pic", sheet); });
}

// one of the picture's tools: the whole curve or row of steps changes at once, one undo step
void DevicePanel::runTool(const std::string& id) {
  const InstPic* pic = fPic->inst();
  if (fD.type == "canvs" && (id == "photo" || id == "sound")) { canvasFile(id == "photo"); return; }
  std::vector<std::string> keys;
  if (!pic) return;
  if (id == "copy" && pic->code && window()) {
    window()->host().setClipboardText(pic->code(fS));
    window()->notify("Code copied", 1);
    return;
  }
  if (id == "paste" && pic->fromCode && window()) {
    if (!pic->fromCode(fS, window()->host().clipboardText(), keys)) { window()->notify("No code to paste: copy one first", 2); return; }
  } else if (!pic->tool || !pic->tool(fD, fS, id, keys)) return;
  fS.preset.clear();
  sync();
  fPic->invalidate();
  for (auto& k : keys) emit(k);
}

void DevicePanel::toolsMenu(SkPoint at) {
  if (!window() || !fPic->inst() || !fPic->inst()->tools) return;
  std::vector<ui::MenuItem> items;
  for (auto& t : *fPic->inst()->tools) {
    ui::MenuItem m{t.name, [this, id = std::string(t.id)] { runTool(id); }};
    m.icon = [id = std::string(t.id)](SkCanvas* c, SkPoint mid, SkColor ink) { drawToolSign(c, id, mid, ink); };
    m.tip = t.tip;
    items.push_back(std::move(m));
  }
  openMenu(*window(), std::move(items), at);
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
  } else if (what == "@pin" || what == "@ppre") {  // Electrum's places
    const ui::Button* b = nullptr;
    for (auto& [k, x] : fChoices) if (k == ch.k) b = x;
    if (b) placeMenu(ch.k[0] == 'b', what == "@ppre", {b->winRect().left(), b->winRect().bottom() + 2});
  } else if (what == "@popen") {
    if (fHost && fHost->openPlace) fHost->openPlace(ch.k[0] == 'b');
  } else if (what == "@pswap") {
    melts::swap(fS);
    fS.preset.clear();
    sync();
    fPic->invalidate();
    emit("c:swap");
  } else if (what == "@zones") {
    if (fHost && fHost->zones) fHost->zones();
  } else if (what == "@tables") {
    if (fHost && fHost->tablesEditor) fHost->tablesEditor();
  } else if (what == "@setb") {  // these settings become the other end of Morph
    fS.nest["b"] = stateB(fS);
    sync();
    emit("b");
  } else if (what == "@kill") {  // Echo Tape: each new number empties its loop
    fS.v["kill"] = std::fmod((fS.v.count("kill") ? fS.v["kill"] : 0) + 1, 1000);
    sync();
    emit("kill");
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
    const float k = flatCorner(2);
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(wellGround(0xff0a0b0e));
    c->drawRoundRect(r, flatLook() ? k : 3, flatLook() ? k : 3, p);
    if (fV <= 0) return;
    c->save();
    c->clipRect(SkRect::MakeWH(r.width() * fV, r.height()));
    p.setColor(fV > .94f ? 0xffff5a50 : fV > .8f ? 0xfff5c84c : 0xff3ecf8e);
    c->drawRoundRect(r, flatLook() ? k : 3, flatLook() ? k : 3, p);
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
  if (fD.type == "sing") {
    addVoice(row, VoiceAsk::Listen, "Listen", "Turn the microphone on and play this track's instrument with your voice, or by beatboxing with Mode at Drums. The input comes from Settings > Audio. Use headphones");
    return;
  }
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
  addVoice(row, VoiceAsk::Listen, "Microphone on", "What you sing, hum or play into the microphone plays Cortex. Notes play it too. Click to switch the microphone off or on");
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
  // Cortex's picture only says whether the microphone is on: a look at the input's level once a second does not paint it again
  if (std::exchange(fPicHears, v->on) != v->on || (shows && fD.type != "cortex")) fPic->invalidate();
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
        b->setText(fD.type == "cortex" ? (v->on ? "Microphone on" : "Microphone off") : v->on ? "Listening" : "Listen");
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
  fPadStack->tip = "Put a Kick designer on the " + pads::noteName(0) + " kick pad";
  auto* def = row->add<Button>("Default kit", [this] { pads::reset(fS); padsChanged("pads"); });
  def->tip = "Put the default sounds back on all 16 pads";
  fHeadMore = 264;  // the three buttons with a short pad name
}

void DevicePanel::padsChanged(const std::string& key) {
  fS.preset.clear();
  sync();
  emit(key);
}

void DevicePanel::buildPen() {
  View* row = picSwitchRow(fPic);
  float w = 3;
  auto add = [&](PicSwitch::Sign sign, const char* name, std::string tip) {
    auto* b = row->add<PicSwitch>(sign, name, std::move(tip));
    w += b->wide() + 2;
    return b;
  };
  if (fPic->inst()->modes) {
    PicSwitch* m[2];
    for (int i = 0; i < 2; ++i) m[i] = add(PicSwitch::Word, i ? "Amp" : "Pitch", i ? "The picture shows and shapes the kick's level" : "The picture shows and shapes the kick's pitch");
    m[0]->on = true;
    auto pick = [this, a = m[0], b = m[1]](bool amp) {
      fPic->ui().amp = amp;
      a->on = !amp;
      b->on = amp;
      a->invalidate();
      b->invalidate();
      sync();
    };
    m[0]->onClick = [pick] { pick(false); };
    m[1]->onClick = [pick] { pick(true); };
  }
  auto* draw = add(PicSwitch::Pencil, "Draw", fD.type == "kick" ? "Draw: draw the curve on the picture. Without it, drag the dots"
                                                                   : "Draw: draw anything from left to right on the picture and it is played as you draw. Without it, drag the dots and lines");
  draw->onClick = [this, draw] {
    draw->on = !draw->on;
    fPic->ui().draw = draw->on;
    draw->invalidate();
    fPic->invalidate();
  };
  fPenReset = add(PicSwitch::Undo, "Reset", "Reset: forget what was drawn, the dials set the curve again");
  static_cast<PicSwitch*>(fPenReset)->onClick = [this] {
    std::vector<std::string> keys;
    if (!penReset(fD, fS, fPic->ui(), keys)) return;
    fS.preset.clear();
    sync();
    emit("drawn");
  };
  fPic->ui().tools = w;
}

std::vector<ui::MenuItem> DevicePanel::pictureMenu() {
  std::vector<ui::MenuItem> items;
  ui::MenuItem head{fD.name};
  head.head = true;
  items.push_back(head);
  ui::MenuItem open{fShowPar ? "Hide the parameters" : "Show the parameters", [this] { showParams(!fShowPar); }};
  open.sub = "Same as a click on the right half";
  items.push_back(open);
  items.push_back({"-"});
  ui::MenuItem when{"When the parameters are hidden"};
  when.head = true;
  items.push_back(when);
  const std::string kept = fHost && fHost->picView ? fHost->picView(fS.id) : "";
  const bool ready = PicControls::ready(*this), onPic = kept.empty() ? fD.type == "eq" : kept == "picture";
  ui::MenuItem hover{"Hover reveal", [this] { setPicMode("hover"); }};
  hover.sub = "A clean picture; the controls appear while the mouse is over the device";
  hover.check = true;
  hover.checked = !onPic;
  items.push_back(hover);
  ui::MenuItem pic{"On the picture", [this] { setPicMode("picture"); }};
  pic.sub = ready ? "Each control sits at the part of the picture it changes" : "Not ready on this device yet: it shows hover reveal until then";
  pic.check = true;
  pic.checked = onPic;
  items.push_back(pic);
  return items;
}

void DevicePanel::setPicMode(const std::string& mode) {
  if (fHost && fHost->setPicView) fHost->setPicView(fS.id, mode);
  applyShown();
}

void DevicePanel::hoverWithin(bool in) { if (fCtl) fCtl->setInside(in); }

void DevicePanel::sidechainMenu(const SkPoint* at) {
  const bool notes = fD.type == "ftvs" && vshape::start(fS) == vshape::Start::Notes;  // it starts from a track's notes, not its sound
  auto set = [this, notes](std::string src, bool pre) {
    if (fD.type == "ftvs" && src != fS.keySrc) fS.s["nf"].clear();  // another track has other notes
    fS.keySrc = std::move(src);
    fS.keyPre = pre;
    if (fD.type == "ftvs") fS.s["trig"] = fS.keySrc.empty() ? "" : notes ? "note" : "audio";  // these two start by themselves unless told to listen
    if ((fD.type == "tala" || fD.type == "chim") && !fS.keySrc.empty()) fS.s["tiles"] = "track";
    if (fD.type == "bhole") fS.s["trig"] = fS.keySrc.empty() ? "Onsets" : "Sidechain";
    sync();
    emit("sidechain");
  };
  auto pick = [this, set](std::string id) { set(id, fS.keySrc.empty() || fS.keyPre); };
  auto items = notes && fHost->noteTracks ? fHost->noteTracks(fS.keySrc, true, pick) : fHost->sidechainMenu(fS, pick);
  if (!fS.keySrc.empty() && !notes) {
    items.push_back(ui::MenuItem{"-"});
    ui::MenuItem m{"Listen before its fader and mute", [this, set] { set(fS.keySrc, !fS.keyPre); }};
    m.check = true;
    m.checked = fS.keyPre;
    items.push_back(m);
  }
  SkRect r = fKeyBtn->winRect();
  openMenu(*window(), items, at ? *at : SkPoint{r.left(), r.bottom() + 2});
}

void DevicePanel::showVisual(bool on) { show(on, fShowPar); }
void DevicePanel::showParams(bool on) { show(fShowVis, on); }

void DevicePanel::keepShown() {
  if (fS.id.empty()) return;
  const int bits = (fShowVis ? 1 : 0) | (fShowPar ? 2 : 0) | fBefore << 2;
  shownMemo()[fS.id] = bits;
  if (fHost && fHost->setShownView) fHost->setShownView(fS.id, bits);
}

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
  if (!folded()) fBefore = (fShowVis ? 1 : 0) | (fShowPar ? 2 : 0);
  fShowVis = vis;
  fShowPar = par;
  keepShown();
  if (!window() || Tween::instant || fW0 <= 0) { applyShown(); return; }
  fTwin->setShown(vis, par);
  fMotion = Fading;
  fMove.start(0, 1, now(), fGoPar ? 0.13 : fGoVis ? 0.09 : 0);
  animate();
}

float DevicePanel::twinX() const {
  // both shown: the split sits exactly on the border. One shown: the whole button moves inside that part.
  const float picW = fRcOpen ? kRemotesW : picWidth(), full = 2 * TwinButton::kHalf;
  return !fShowVis ? kPad + 6 : !fShowPar ? kPad + picW - full - 6 : kPad + picW + kPad + 1 - TwinButton::kHalf;  // its dividing line stands on the card's left edge (Ilja, 23 Dec 2026)
}

float DevicePanel::topPad() const { return fShowVis ? TwinButton::kHalf - 1 : 2 * TwinButton::kHalf + 4; }  // the presets start right of the button

bool DevicePanel::tick(double now) {
  if (fMotion == Still) return false;
  if (fMotion == Fading) {
    if (fMove.running(now)) {
      const float a = 1 - fMove.at(now);
      if (fGoVis) { fPic->alpha = a; fPic->invalidate(); }
      if (fGoPar) { fSide->alpha = a; fSide->invalidate(); }
      return true;
    }
    fPic->alpha = fSide->alpha = 1;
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
  YGNodeStyleSetPosition(fTwin->node(), YGEdgeLeft, fTwin0 + (twinX() - fTwin0) * k);
  YGNodeStyleSetPadding(fTopRow->node(), YGEdgeLeft, fPad0 + (topPad() - fPad0) * k);
  if (fHeadPacked && fPresetBtn) fPresetBtn->width(132 + TwinButton::kHalf - 1 - (fPad0 + (topPad() - fPad0) * k));
  if (fComeVis) fPic->alpha = k;
  if (fComePar) fSide->alpha = k;
  relayout();
  invalidate();
}

void DevicePanel::endSlide() {
  fMotion = Still;
  fPic->alpha = fSide->alpha = 1;
  YGNodeStyleSetPosition(fSide->node(), YGEdgeLeft, 0);
  YGNodeStyleSetWidthAuto(node());
  applyShown();
}

void DevicePanel::showMods(bool on) {
  if (!fMods || on == fModsOpen) return;
  fModsOpen = on;
  fMods->setHidden(!on);
  fHost->setModsView(fS.id, on, fMods->opened());
  syncMods();
  relayout();
}

void DevicePanel::syncMods() {
  if (!fMods) return;
  fMods->sync();
  const int n = fMods->count();
  fModsBtn->on = fModsOpen || n > 0;
  fModsBtn->lit = fModsOpen ? fD.color : 0xff7fe3b0;
  fModsBtn->count = n;
  fModsBtn->tip = std::string(fModsOpen ? "Hide" : "Show") + " this device's modulators" + (n ? " (" + std::to_string(n) + ")" : "");
  fModsBtn->invalidate();
  stripButtons();
}

// folded, the name needs the room: only the buttons that say or stop something stay
void DevicePanel::stripButtons() {
  if (fRcBtn) fRcBtn->setHidden(fFolded);
  if (fChangeBtn) fChangeBtn->setHidden(fFolded);
  if (fMods) fModsBtn->setHidden(fFolded && !fModsOpen && !fMods->count());
}

void DevicePanel::setBeat(double beat) {
  if (fModsOpen) fMods->setBeat(beat);
  if (!fPic || fPic->hidden() || !fPic->inst()) return;
  if (fPic->inst()->song) { fPic->runs(beat); return; }
  if (!fPic->inst()->head) return;
  PicClock at{beat};
  if (fD.type == "ftvs" && fHost && fHost->starts && vshape::start(fS) == vshape::Start::Notes) {
    const std::vector<double>& on = fHost->starts(fS);
    const auto it = std::upper_bound(on.begin(), on.end(), beat);
    if (it != on.begin()) at.since = beat - *std::prev(it);
  }
  fPic->setClock(at);
}

void DevicePanel::applyShown() {
  fPic->setHidden(!fShowVis || fRcOpen);
  if (fRc) {
    fRc->setHidden(!fShowVis || !fRcOpen);
    fRcBtn->on = fRcOpen;
    fRcBtn->tip = std::string(fRcOpen ? "Hide" : "Show") + " Remote Controls (8 dials you map to any dial of this device)";
    fRcBtn->invalidate();
    if (fRcMap >= 0 && fRc->hidden()) mapRemote(-1);
  }
  fSide->setHidden(!fShowPar);
  const bool ctl = fShowVis && !fShowPar && !fRcOpen;
  fCtl->setHidden(!ctl);
  if (ctl) {
    const std::string kept = fHost && fHost->picView ? fHost->picView(fS.id) : "";
    fCtl->setMode(kept.empty() ? fD.type == "eq" : kept == "picture");
    fCtl->changed();
  }
  fFolded = !fShowVis && !fShowPar;
  fBody->setHidden(fFolded);
  if (fRed) fRed->setHidden(!fFolded);
  stripButtons();
  fTwin->setShown(fShowVis, fShowPar);
  fRailTwin->setShown(fShowVis, fShowPar);
  fRailTwin->setHidden(!fFolded);
  YGNodeStyleSetPosition(fTwin->node(), YGEdgeLeft, twinX());
  YGNodeStyleSetPadding(fTopRow->node(), YGEdgeLeft, topPad());
  if (fHeadPacked && fPresetBtn) fPresetBtn->width(132 + TwinButton::kHalf - 1 - topPad());  // the row keeps one width with and without the picture: the presets button gives the twin button its room
  invalidate();
  relayout();
}

void DevicePanel::sync() {
  fSyncing = true;
  if (fCorner)
    for (CornerValue* v : {fCorner->gain(), fCorner->mix()})
      if (v && !v->held()) { auto it = fS.v.find(v->def().k); v->setReal(it == fS.v.end() ? v->def().def : it->second); }
  if (fHost && fHost->cornerSync) fHost->cornerSync(fS.id);
  for (auto& [k, d] : fDials) {
    if (k.rfind("band.", 0) == 0) {
      if (fBand < 0 || fBand >= (int)fS.bands.size()) continue;
      const ParamDef& q = eqBandParam(k);
      d->setValue((float)q.toNorm(eqBandValue(fS.bands[fBand], k)));
      d->refresh();
      continue;
    }
    const ParamDef* q = fD.param(k);
    if (k == glideDial(fD)) d->setName(fS.v.count("gkey") && fS.v.at("gkey") >= .5 ? q->k == "slide" ? "Key slide" : "Key glide" : q->label);
    if (fD.inst && fD.type == "etrum") if (const std::string n = melts::dialName(fS, k); !n.empty()) d->setName(n);
    d->setValue((float)q->toNorm(fS.get(fD, k)));
    d->refresh();
  }
  for (auto& f : fPairChecks) f();
  for (auto& [k, s] : fSliders)
    if (!s->dragging()) s->setValue((float)fD.param(k)->toNorm(fS.get(fD, k)));
  syncCasts();
  if (fPic && fHost && fHost->castBusy && !fCastStrips.empty()) for (int osc = 0; osc < 2; ++osc) fPic->ui().busy[osc] = fHost->castBusy(osc);
  for (auto& [k, b] : fChoices) {
    const ChoiceDef* ch = fD.choice(k);
    if (castChoice(k)) {
      const std::string name = castName(k);
      b->setHidden(name.empty());
      b->setText(name + " \xE2\x96\xBE");
      b->tip = name + ": pick another one, or make one from a sound";
      continue;
    }
    std::string v = ch->presets() ? fS.preset : fS.s.count(k) ? fS.s.at(k) : "";
    if (ch->check) b->setOn(v == "1" || v == "true");
    else {
      // "Name: choice". The page describes some choices in whole sentences: those go in the tip, the button gets a short
      // name or only the choice (task CTX: never a text that stops in the middle)
      const std::string name = shortChoiceName(ch->label);
      std::string opt;
      for (auto& [ov, ol] : ch->opts)
        if (ov == v) opt = ol;
      std::string shown = name.empty() ? opt : opt.empty() ? name : name + ": " + opt;
      if (shown.size() > 30 && !opt.empty() && ch->k.size() == 4 && ch->k.compare(1, 3, "pre") == 0) shown = opt;  // a preset says it all
      if (fD.inst && k == "buf" && !v.empty() && v[0] != '@') {  // the song's own audio
        shown = (name.empty() ? "" : name + ": ") + "your audio";
        if (fHost && fHost->samples) for (auto& [id, file] : fHost->samples()) if (id == v) shown = (name.empty() ? "" : name + ": ") + file;
      }
      if (fD.type == "canvs" && k == "pic" && v.compare(0, 1, "C") == 0) shown = name + ": yours";
      if (modelChoice(k) && v.rfind("mine-", 0) == 0) {
        opt = "your own model";
        if (fHost && fHost->models) for (auto& [id, n] : fHost->models()) if (id == v) opt = n;
        shown = name + ": " + opt;
      }
      if (ch->action()) {
        shown = ch->label;
        if (!v.empty()) shown += ": " + v;
        if (ch->opts[0].first == "@pin") {
          const DeviceDef* in = melts::def(fS, ch->k[0] == 'b');
          shown = (in ? in->name : ch->label) + " \xE2\x96\xBE";
        }
        if (ch->opts[0].first == "@ppre") {
          const std::string name = melts::presetName(fS, ch->k[0] == 'b');
          shown = (name.empty() ? "Presets" : name) + " \xE2\x96\xBE";
        }
        if (ch->opts[0].first == "@ab") {
          const bool has = fS.nest.count("b");
          b->setEnabled(has);
          shown = has && fS.get(fD, "morph") >= 50 ? "A/B: B" : "A/B: A";
        }
      }
      if (const std::string says = choiceSays(ch); !says.empty()) {
        opt = says;
        shown = (name.empty() ? ch->label : name) + ": " + opt;
      }
      if (shown.empty()) shown = ch->label;
      b->tip = opt.empty() ? ch->label : ch->label + ": " + opt;
      if (k == "zones") {  // lit, with how many there are
        auto z = fS.nest.find("npz");
        const size_t n = z == fS.nest.end() ? 0 : z->second.size();
        b->setOn(n > 0);
        if (n) shown += " " + std::to_string(n);
      }
      if (tableChoice(k) && fHost && fHost->tables)
        for (auto& [n, name] : fHost->tables()) if (tableId(n) == v) shown = ch->label + ": " + kStar + name;
      b->setText(shown);
    }
  }
  for (auto& [k, st] : fStrips) {
    const ChoiceDef* ch = fD.choice(k);
    auto it = fS.s.find(k);
    st->setValue(it != fS.s.end() && !it->second.empty() ? it->second : !ch->def.empty() ? ch->def : ch->opts[0].first);
  }
  if (fPadName) {
    const int i = pads::selected(fS);
    fPadName->setText(pads::name(fS, i) + "  " + pads::noteName(i));
    fPadStack->setHidden(pads::kickPad(fS) >= 0);
    for (auto& [k, b] : fChoices) if (k == "pad:kp") b->setHidden(fS.s["pad:type"] != "kick");
  }
  if (fModeBtn)
    if (const DeviceFamily* fam = familyOfType(fD.type, fD.inst)) fModeBtn->setText(fam->name + ": " + fam->modes[(size_t)modeOf(*fam, fS)].label + "  \xE2\x96\xBE");
  if (fKeyBtn) {
    fKeyBtn->setText(fS.keySrc.empty() ? "Sidechain" : "Sidechain: " + fHost->sidechainName(fS));
    fKeyBtn->setOn(keyed());
  }
  if (std::string from = fS.keySrc.empty() || !fHost || !fHost->sidechainName ? std::string() : fHost->sidechainName(fS); from != fPic->from) {
    fPic->from = std::move(from);
    fPic->invalidate();
  }
  auto pale = [&](View* v, const std::string& k) {  // it does nothing as the device stands now
    const float a = vshape::idle(fD.type, fS, k) ? .45f : 1;
    if (v->alpha == a) return;
    v->alpha = a;
    v->invalidate();
  };
  for (auto& [k, d] : fDials) pale(d, k);
  for (auto& [k, s] : fSliders) pale(s, k);
  for (auto& [k, b] : fChoices) pale(b, k);
  for (auto& [k, b] : fStrips) pale(b, k);
  if (DuckGraph* g = fPic->duck(); g && fHost && fHost->trackLook) {
    auto [own, col] = fHost->trackLook("");
    g->own = {own, col};
    g->src = {};
    if (!fS.keySrc.empty()) { auto [n, k] = fHost->trackLook(fS.keySrc); g->src = {n, k}; }
  }
  if (fDelayMs) {
    const bool smp = fS.s["u"] == "smp";
    fDelayMs->setValue(fS.v["ms"]);
    fDelaySmp->setValue((double)std::lround(fS.v["ms"] * soundRate() / 1000));
    fDelayMs->setHidden(smp);
    fDelaySmp->setHidden(!smp);
  }
  voiceChanged();
  if (fPresetLabel) fPresetLabel->setText(presetText());
  syncRemotes();
  fPower->on = fS.on;
  fPower->invalidate();
  fPic->invalidate();
  fSyncing = false;
  if (fCtl) fCtl->changed();
}

void DevicePanel::setDifference(bool on) {
  if (!fDiffBtn || fDiffBtn->on == on) return;
  fDiffBtn->on = on;
  fDiffBtn->invalidate();
}

// ---- the Gain and the Mix in the corner (corner.h)
void DevicePanel::buildCorner(View* to) {
  fCorner = to->add<DeviceCorner>(fD, true);
  for (CornerValue* v : {fCorner->gain(), fCorner->mix()}) {
    if (!v) continue;
    const std::string k = v->def().k;
    v->onChange = [this, v, k](float) {
      if (fSyncing) return;
      fS.v[k] = v->real();  // (no setting of the device: its preset keeps its name)
      emit(k);
      if (View::alive(this) && fHost && fHost->cornerSync) fHost->cornerSync(fS.id);
    };
    v->onPress = [this, k] { if (fHost && fHost->touch) fHost->touch(fS, k, 0); };
    v->onLetGo = [this, k] { if (fHost && fHost->touch) fHost->touch(fS, k, 2); };
    v->onMenu = [this](SkPoint) { openCorner(); };
  }
  fCorner->onMatch = [this] { matchLevel(); };
}

CornerValue* DevicePanel::gain() const { return fCorner ? fCorner->gain() : nullptr; }

void DevicePanel::openCorner() { if (fCorner && fHost && fHost->openCorner) fHost->openCorner(*this, fCorner->winRect()); }

void DevicePanel::setCommon(const std::string& k, double v) {
  fS.v[k] = v;
  sync();
  emit(k);
}

void DevicePanel::cornerBack() {
  for (auto [k, rest] : kCommonRest) if (fS.v.count(k)) fS.v[k] = rest;
  sync();
  emit("corner");
}

void DevicePanel::setLevel(const LevelNow& l) {
  fLevelNow = l;
  if (fCorner && fShowPar && !fFolded) fCorner->setLevel(l);
}

// Match level: the Gain that makes the device as loud as without it. Heard in the song while it plays, else measured in it
void DevicePanel::matchLevel() {
  if (fMatching || !fS.on || fD.inst || !fHost || !fHost->match || !fHost->panelOf) return;
  auto it = fS.v.find("og");
  const double was = it == fS.v.end() ? 0 : it->second;
  DeviceHost* h = fHost;
  fMatching = true;
  h->match(fS.id, [h, id = fS.id, was](bool ok, double db) { if (DevicePanel* p = h->panelOf(id)) p->matched(ok, db, was); });
  if (View::alive(this) && h->cornerSync) h->cornerSync(fS.id);
}

void DevicePanel::matched(bool ok, double db, double was) {
  fMatching = false;
  char b[24];
  std::snprintf(b, sizeof b, "%.1f dB", std::fabs(db));
  std::string say;
  if (!ok) say = "Nothing sounds here, so there was no level to match. Try it where " + fD.name + " can be heard.";
  else if (std::fabs(db) < 0.1) say = fD.name + " is as loud as without it already.";
  else {
    const double want = std::round((was - db) * 10) / 10, to = std::clamp(want, -24.0, 24.0);
    setCommon("og", to);
    say = fD.name + " made the sound " + b + (db > 0 ? " louder" : " quieter") + (to == want ? ". Its Gain makes up for it now." : ". Its Gain makes up for it as far as it goes.");
  }
  if (window()) window()->notify(say, 0);
  if (fHost && fHost->cornerSync) fHost->cornerSync(fS.id);
}

void DevicePanel::emit(const std::string& k) {
  if (fD.inst && fD.type == "psyb" && psyRollPicked(fS, k)) sync();  // a ready-made roll brings its steps
  if (!fD.inst && fD.type == "pcorr" && ownNotesPicked(fD, fS, k)) sync();
  volShaped(k);
  tilesPicked(k);
  syncRemotes();
  if (fHost && fHost->changed) fHost->changed(fS, k);
}

void DevicePanel::setState(const DeviceState& s) {
  if (fRcOpen && !(s.rc == fS.rc)) remotesLater();
  const int pad = fPadName ? pads::selected(fS) : -1;
  fS = s;
  if (fS.preset.rfind(kOwnPreset, 0) == 0) fOwnLast = fS.preset.substr(kOwnPreset.size());
  if (pad >= 0 && pad != pads::selected(fS)) pads::select(fS, pad);  // the pad being worked on stays (undo, another screen)
  if (fEqBox) eqBands();
  sync();
  invalidate();
}

void DevicePanel::showPad(int pad) {
  if (!fPadName || pad < 0 || pad > 15 || pad == pads::selected(fS)) return;
  pads::select(fS, pad);
  sync();
  invalidate();
}

void DevicePanel::setValue(const std::string& k, double v) {
  if (k.rfind("band.", 0) == 0) { setBand(k, v); return; }
  fS.v[k] = v;
  fS.nl.erase(k);
  fS.preset.clear();
  sync();
  emit(k);
}

// ---- note lengths (note_lengths.h)
std::string DevicePanel::valueText(const ParamDef& q, float t) const {
  if (fD.inst && fD.type == "etrum" && !melts::dialName(fS, q.k).empty()) {
    DeviceState s = fS;
    s.v[q.k] = q.fromNorm(t);
    return melts::dialValue(s, q.k);
  }
  const std::string n = noteText(fS, q, t);
  return n.empty() ? q.format(q.fromNorm(t)) : n;
}

double DevicePanel::noteHeld(const std::string& k) const {
  auto it = fS.nl.find(k);
  const ParamDef* q = fD.param(k);
  return it != fS.nl.end() && q && holdsNote(*q, fS.get(fD, k), it->second, picTempo()) ? it->second : 0;
}

void DevicePanel::setNote(const std::string& k, double beats) {
  if (k.rfind("band.", 0) == 0) { setBand(k, noteValue(eqBandParam(k), beats, picTempo())); return; }
  const ParamDef* q = fD.param(k);
  if (!q || !noteFits(*q, beats, picTempo())) return;
  auto hold = [&](const ParamDef& p, double b) {
    fS.v[p.k] = std::clamp(noteValue(p, b, picTempo()), p.lo, p.hi);
    fS.nl[p.k] = b;
  };
  // a device in its own rhythm list plays that, not the dial: the list hands the time over
  const auto [list, open] = freeChoice(fD.type, k);
  const bool frees = !list.empty() && fD.choice(list) && fS.s[list] != open;
  if (frees && fD.type == "etape")  // both sides of the Echo Tape leave the list together: each keeps the length it played
    for (auto [note, time] : {std::pair<const char*, const char*>{"note", "time"}, {"noteR", "timeR"}}) {
      const int part = std::max(1, std::atoi(fS.s[note].c_str() + std::min<size_t>(2, fS.s[note].size())));
      if (const ParamDef* p = fD.param(time)) hold(*p, 4.0 / part * (fS.s[list] == "dotted" ? 1.5 : fS.s[list] == "triplet" ? 2 / 3.0 : 1));
    }
  if (frees) fS.s[list] = open;
  hold(*q, beats);
  fS.preset.clear();
  sync();
  emit(frees ? "c:" + list : k);
}

void DevicePanel::freeNote(const std::string& k) {
  if (!fS.nl.erase(k)) return;
  sync();
  emit("noteLen");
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
  if (fRcMap >= 0 && fRc) fRc->parent()->invalidate();  // other dials to pick from
  if (fD.inst && fD.type == "venom" && fPic) {  // Ballistic's picture shows the part its tab is about
    setPicTab(fS.id, std::min(fTab, 8));  // FX and Space share one picture
    fPic->invalidate();
  }
  updateLooks(false);
}

// the preset wheel: one step per wheel notch (or ~30 points of trackpad travel)
bool PresetButton::scroll(const ScrollEvent& e, SkPoint) {
  if (e.dy == 0 || std::fabs(e.dx) > std::fabs(e.dy)) return false;  // sideways moves the chain: a sound is never changed on the way
  fAcc += e.dy;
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
  if (e.key == Key::Down || e.key == Key::Up || e.key == Key::Right || e.key == Key::Left) { if (onArrow) onArrow(e.key); return true; }
  return ui::Button::key(e);
}

void DevicePanel::stepPreset(int d) {
  int n = presetCount();
  if (!n) return;
  int i = presetIndex();
  if (i < 0) i = d > 0 ? -1 : 0;
  auto doubled = [&](int k) { return k < (int)fD.presets.size() && fD.presets[(size_t)k].twin >= 0; };
  int to = ((i + d) % n + n) % n;
  for (int k = 0; k < n && doubled(to); ++k) to = ((to + (d < 0 ? -1 : 1)) % n + n) % n;
  applyPreset(to);
}

// fold = both halves hidden: only the rail with the sideways title stays
void DevicePanel::setFolded(bool f) {
  if (f == folded()) return;
  show(!f && (fBefore & 1), !f && (fBefore & 2));
}

void DevicePanel::updateLooks(bool moving) {
  fModsMove = false;
  if (!fHost || !fHost->look || (moving && fFolded)) return;
  if (fRcOpen && fShowVis) {
    const auto pages = remotes();
    for (int i = 0; i < 8; ++i)
      if (Dial* d = fRcDials[i]; d && (!moving || d->look().lane || d->look().mod)) {
        ++looksAsked;
        d->setLook(fHost->look(fS.id, pages[fRcPage].s[i]));
        fModsMove = fModsMove || (d->look().mod && (d->look().live || d->look().shown));
      }
  }
  int asked = 0;
  for (auto& [k, d] : fDials) {
    if (k.rfind("band.", 0) == 0) continue;  // the Pro EQ's bands have no lanes yet
    if (moving) {
      if (!d->look().lane && !d->look().mod) continue;
      bool shown = true;
      for (const View* v = d; v && v != this; v = v->parent()) shown = shown && !v->hidden();
      if (!shown && fCtl->hidden()) continue;
    }
    ++looksAsked;
    ++asked;
    d->setLook(fHost->look(fS.id, k));
    fModsMove = fModsMove || (d->look().mod && (d->look().live || d->look().shown));
  }
  for (auto& f : fPairChecks) f();  // a lane moves a dial: the picture between a pair follows
  for (auto& [k, s] : fSliders) {  // a slider shows the same lane dot and modulator range
    if (moving) {
      if (!s->marks().lane && !s->marks().mod) continue;
      bool shown = true;
      for (const View* v = s; v && v != this; v = v->parent()) shown = shown && !v->hidden();
      if (!shown && fCtl->hidden()) continue;  // the controls on the picture show it too
    }
    ++looksAsked;
    ++asked;
    s->setMarks(fHost->look(fS.id, k));
    fModsMove = fModsMove || (s->marks().mod && (s->marks().live || s->marks().shown));
  }
  if (fCorner && fShowPar)
    for (CornerValue* v : {fCorner->gain(), fCorner->mix()}) {
      if (!v || (moving && !v->marks().lane && !v->marks().mod)) continue;
      ++looksAsked;
      ++asked;
      v->setMarks(fHost->look(fS.id, v->def().k));
      fModsMove = fModsMove || (v->marks().mod && (v->marks().live || v->marks().shown));
    }
  if (asked) fCtl->changed();
  if (fMods && modsOpen() && fMods->updateLooks(moving)) fModsMove = true;
}

bool DevicePanel::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.button == 0 && e.clicks == 2 && p.x() < kRailW && !fBig && !(e.mods & (kPrimary | kShift))) {
    const bool f = !folded();
    if (fHost && fHost->foldDevice) fHost->foldDevice(fS.id, f, (e.mods & kAlt) != 0);
    else setFolded(f);
    return true;
  }
  if (fHost && fS.pad < 0 && (fHost->drag || fHost->pick) &&
      fRailGrab.pointer(e, p.x() < kRailW, picked(), [this](uint32_t m) { if (fHost->pick) fHost->pick(fS.id, m); },
                        [this](int phase, SkPoint win, bool copy) { if (fHost->drag) fHost->drag(fS.id, phase, win, copy); })) return true;
  if (e.kind != PointerEvent::Down || e.button != 1 || fS.pad >= 0 || !fHost || !fHost->deviceMenu || (fS.inst && !fHost->pick)) return false;
  fHost->deviceMenu(fS.id, {e.x, e.y});
  return true;
}

void DevicePanel::setPicked(bool on) { if (fRail) fRail->pick(on); }
bool DevicePanel::picked() const { return fRail && fRail->picked; }

Dial* DevicePanel::dial(const std::string& k) const {
  for (auto& [kk, d] : fDials) if (kk == k && !parted(d)) return d;  // the one that shows, where a group stands in for another
  for (auto& [kk, d] : fDials) if (kk == k) return d;
  return nullptr;
}

Slider* DevicePanel::slider(const std::string& k) const {
  for (auto& [kk, s] : fSliders) if (kk == k) return s;
  return nullptr;
}

void DevicePanel::eachDial(const std::function<void(const std::string&, const View*)>& f) const {
  for (auto& [k, d] : fDials) {
    bool shown = true;
    for (const View* v = d; v && v != this; v = v->parent()) shown = shown && !v->hidden();
    if (shown) f(k, d);
  }
  for (auto& [k, s] : fSliders) {  // a modulator can be dropped on a one-line slider as on a dial
    bool shown = true;
    for (const View* v = s; v && v != this; v = v->parent()) shown = shown && !v->hidden();
    if (shown) f(k, s);
  }
  if (!fRcOpen || !fShowVis) return;
  const auto pages = remotes();
  for (int i = 0; i < 8; ++i) if (fRcDials[i]) f(pages[fRcPage].s[i], fRcDials[i]);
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
    FloatHolder::moved(this);
    invalidate();
    return true;
  }
  bool hitSelf(SkPoint) const override { return false; }  // between the devices: the arrangement
  void laidOut() override { if (onPlaced) onPlaced(); }
  std::function<void()> onPlaced;
};

class PluginCard : public View {
 public:
  PluginCard(DeviceHost* h, std::string id) : fHost(h), fId(std::move(id)) { card = 10; }
  void pick(bool on) { if (on != fPicked) { fPicked = on; invalidate(); } }
  void paint(SkCanvas* c, const Ctx& x) override {
    View::paint(c, x);
    if (fPicked) pickedRail(c, x, SkRect::MakeXYWH(0, 0, 8, bounds().height()));
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (fHost && fHost->pick && fGrab.pointer(e, true, fPicked, [this](uint32_t m) { fHost->pick(fId, m); },
                                              [this](int phase, SkPoint win, bool copy) { if (fHost->drag) fHost->drag(fId, phase, win, copy); })) return true;
    if (e.kind != PointerEvent::Down || e.button != 1 || !fHost || !fHost->deviceMenu) return false;
    fHost->deviceMenu(fId, {e.x, e.y});
    return true;
  }

 private:
  DeviceHost* fHost;
  std::string fId;
  bool fPicked = false;
  RailGrab fGrab;
};

// between two devices of a group: a band that joins them, in the colour of the group's rail
constexpr float kBand = 0.2f;
SkRect jointAt(const SkRect& b) { return SkRect::MakeLTRB(b.left() - 1, b.top() + 12, b.right() + 1, b.bottom() - 12); }
void joint(SkCanvas* c, const Ctx& x, const SkRect& b) {
  SkPaint p;
  p.setColor(cardBody(pageC(0xff17181d)));
  const SkRect r = jointAt(b);
  c->drawRect(r, p);
  p.setColor(withAlpha(x.th.ink, kBand));
  c->drawRect(r, p);
}
}  // namespace

void ChainGap::paint(SkCanvas* c, const Ctx& x) { if (joined) joint(c, x, bounds()); }

ChainHead::ChainHead(ChainGroup g, DeviceHost* host) : fG(std::move(g)), fHost(host) {
  row().alignItems(3).width(fG.folded ? 28 + 118 : 28).height(kPanelH).shrink(0);
  card = 10;
  auto* rail = fRail = add<DeviceRail>(fG.name, SK_ColorGRAY, &fG.on);
  rail->width(28).alignItems(1).padding(5, 0).gap(2);
  rail->tip = "Click: pick the whole group. Drag it along the chain, onto another track or into your library. Double-click: fold it";
  auto button = [&](IconButton::Icon i, std::function<void(const std::string&)> DeviceHost::*what, std::string text) {
    auto* b = rail->add<IconButton>(i, [this, what] { if (fHost && fHost->*what) (fHost->*what)(fG.id); }, std::move(text));
    b->width(22).height(22);
    return b;
  };
  fPower = button(IconButton::Power, &DeviceHost::switchGroup, "The whole group on / off");
  fPower->on = fG.on;
  fPower->lit = 0xffe6e8ee;  // colour: the rail's writing, a group has no colour of its own
  fPower->disc = true;
  fFold = button(fG.folded ? IconButton::Next : IconButton::Prev, &DeviceHost::foldGroup, fG.folded ? "Show its devices" : "Fold its devices away");
  View* room = rail->add<View>();
  room->grow(1);
  rail->room = room;
  fSave = button(IconButton::Save, &DeviceHost::saveGroup, "Save this chain in your library");
  if (!fG.folded) return;
  View* list = add<View>();
  list->grow(1).shrink(1).padding(9, 9).gap(4);
  const size_t most = 9, n = fG.names.size();
  for (size_t i = 0; i < n && i < (n > most ? most - 1 : most); ++i) {
    auto* l = list->add<Label>(fG.names[i], 1, Label::Ink);
    l->oneLine();
  }
  if (n > most) list->add<Label>("and " + std::to_string(n - most + 1) + " more", 1, Label::Lab);
}

void ChainHead::setOn(bool on) {
  if (on == fG.on) return;
  fG.on = fPower->on = on;
  invalidate();
}
void ChainHead::setPicked(bool on) { fRail->pick(on); }
bool ChainHead::picked() const { return fRail->picked; }

void ChainHead::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const float rad = cardCorner(10);
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(cardBody(pageC(0xff17181d)));
  c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), p);
  p.setColor(withAlpha(x.th.ink, kBand));  // the rail is lighter than a device's: the group is told from its devices
  c->save();
  c->clipRect(SkRect::MakeWH(28, b.height()));
  c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), p);
  c->restore();
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), rad, rad), line(cardEdge(withAlpha(pageC(SK_ColorWHITE), 0.1f)), 1));
}

bool ChainHead::pointer(const PointerEvent& e, SkPoint) {
  if (!fHost) return false;
  if (e.kind == PointerEvent::Down && e.button == 0 && e.clicks == 2 && !(e.mods & (kPrimary | kShift))) {
    if (fHost->foldGroup) fHost->foldGroup(fG.id);
    return true;
  }
  if (fGrab.pointer(e, true, picked(), [this](uint32_t m) { if (fHost->pickGroup) fHost->pickGroup(fG.id, m); },
                    [this](int phase, SkPoint win, bool copy) { if (fHost->dragGroup) fHost->dragGroup(fG.id, phase, win, copy); })) return true;
  if (e.kind != PointerEvent::Down || e.button != 1 || !fHost->groupMenu) return false;
  fHost->groupMenu(fG.id, {e.x, e.y});
  return true;
}

ChainHead* DeviceChain::head(const std::string& group) const {
  for (auto* h : fHeads) if (h->group().id == group) return h;
  return nullptr;
}

void DeviceChain::showPicked(const std::vector<std::string>& ids) {
  auto on = [&](const std::string& id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
  for (auto* p : fPanels) p->setPicked(p->state().pad < 0 && on(p->state().id));
  for (auto& [id, v] : fPlugCards) static_cast<PluginCard*>(v)->pick(on(id));
  for (auto* h : fHeads) h->setPicked(std::all_of(h->group().ids.begin(), h->group().ids.end(), on));
}

// ---- the places to add a device: between two of them (ChainPlus) and after the last one (AddSlot). One look (Ilja, 25 Dec
// 2026): a slim card like a device, the "+" and its words upwards as the devices' names, one colour on every track.
namespace {
constexpr float kCross = 5, kCrossRoom = 19;  // the "+": half its size, and how far over its middle's lower edge the words start
const char* addWords(bool note, bool both, int part) { return both ? part ? "Plug-in" : "Effect" : note ? "Add note effect" : "Add effect"; }

void addCross(SkCanvas* c, float cx, float cy, float k, SkColor col, float w) {
  SkPaint p = line(col, w);
  p.setStrokeCap(SkPaint::kRound_Cap);
  c->drawLine(cx - k, cy, cx + k, cy, p);
  c->drawLine(cx, cy - k, cx, cy + k, p);
}

void addCard(SkCanvas* c, const Ctx& x, const SkRect& b, bool lit, bool down, float a) {
  const float r = std::min(cardCorner(10), b.width() / 2);
  const SkColor ground = x.th.flat ? x.th.panel : pageC(0xff17181d);
  SkPaint f;
  f.setAntiAlias(true);
  f.setColor(glassCard ? withAlpha(x.th.ink, (down ? 0.1f : lit ? 0.05f : 0) * a) : withAlpha(mix(x.th.ink, ground, down ? 0.1f : lit ? 0.05f : 0), a));
  c->drawRRect(SkRRect::MakeRectXY(b, r, r), f);
  const SkColor edge = lit ? withAlpha(x.th.ink, 0.28f) : cardEdge(withAlpha(pageC(SK_ColorWHITE), 0.08f));
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), r, r), line(withAlpha(edge, (float)SkColorGetA(edge) / 255 * a), 1));
}

// how long "+ words" is, and drawing it upwards from `bottom`
float addWordsLen(const TextKit& k, const char* t) { return kCrossRoom + utf8::width(k.inter(500, 12.5f), t); }
void addWordsUp(SkCanvas* c, const Ctx& x, float cx, float bottom, const char* t, bool lit, float a) {
  const SkColor col = withAlpha(lit ? x.th.ink : x.th.lab, a);
  addCross(c, cx, bottom - kCross, kCross, col, 1.7f);
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(col);
  c->save();
  c->translate(cx + 4.5f, bottom - kCrossRoom);
  c->rotate(-90);
  utf8::draw(c, t, 0, 0, x.text.inter(500, 12.5f), p);
  c->restore();
}
}  // namespace

ChainPlus::ChainPlus(DeviceHost* host, bool note, std::string before) : fHost(host) {
  width(ChainGap::kGap).height(kPanelH).shrink(0);
  setUnder(0, 5, 3);  // the pointer finds it a little beyond the gap: the devices' own edges, nothing stands there
  fMove.jump(0);
  set(note, std::move(before));
}

void ChainPlus::set(bool note, std::string before, bool on) {
  fNote = note;
  fBefore = std::move(before);
  fOn = on;
  tip = !on ? "" : note ? "Add a note effect here, before the instrument: repeats, strum, latch, quantize and more" : "Add an effect at this place in the chain";
  if (!on && fOpen) { fOpen = false; fGo = true; wakeAt(now()); }
  invalidate();
}

bool ChainPlus::hitSelf(SkPoint p) const { return fOn && area().contains(p.x(), p.y()); }

float ChainPlus::tall() const { return bounds().height() * (0.62f + 0.38f * std::min(1.f, fExtra / (kOpen - ChainGap::kGap))); }

// the playhead stops at these (Ilja, 26 Dec 2026: "It should not go over these types of UI elements")
void ChainPlus::shows(const std::function<void(const SkRect& r)>& f) const {
  const SkRect b = bounds();
  if (joined) f(jointAt(b));
  if (fExtra < 0.5f) {
    if (fOn) f(SkRect::MakeLTRB(b.left(), b.centerY() - 6, b.right(), b.centerY() + 6));
    return;
  }
  const float w = b.width() - 6, h = tall(), top = b.centerY() - h / 2;
  if (fCol || !fBoth) { f(SkRect::MakeXYWH(b.centerX() - w / 2, top, w, h)); return; }
  for (int i = 0; i < 2; ++i) f(SkRect::MakeXYWH(b.centerX() - w / 2, top + i * ((h - 4) / 2 + 4), w, (h - 4) / 2));
}

void ChainPlus::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  if (joined) joint(c, x, b);
  const float cx = b.centerX(), cy = b.centerY(), e = std::min(1.f, fExtra / (kOpen - ChainGap::kGap));
  const SkColor ink = x.th.light ? x.th.ink : SkColor(0xfff4f5f8);  // one colour on every track and for every kind (Ilja, 23 Dec 2026)
  if (fExtra < 0.5f) {  // at rest a small "+" floats between the devices
    if (!fOn) return;
    const SkColor rim = x.th.light ? SK_ColorWHITE : SK_ColorBLACK;  // an outline and a small shadow lift it off what is behind
    c->save();
    c->clipRect(b);
    c->translate(0.7f, 0.9f);
    addCross(c, cx, cy, 2.75f, withAlpha(SK_ColorBLACK, x.th.light ? 0.25f : 0.6f), 3.5f);
    c->translate(-0.7f, -0.9f);
    addCross(c, cx, cy, 2.75f, withAlpha(rim, 0.8f), 3.5f);
    addCross(c, cx, cy, 2.75f, ink, 1.6f);
    c->restore();
    return;
  }
  // the card grows out of the seam, to the height of the devices, 3 points of air to them; two kinds = two cards
  const float w = b.width() - 6, h = tall();
  if (fCol) {  // a device in the hand: the slot it lands in, in the device's colour
    const float r = std::min(cardCorner(10), w / 2);
    const SkRRect card = SkRRect::MakeRectXY(SkRect::MakeXYWH(cx - w / 2, cy - h / 2, w, h), r, r);
    SkPaint f;
    f.setAntiAlias(true);
    f.setColor(withAlpha(mix(fCol, pageC(0xff1a1c22), 0.16f), 0.94f * e));
    c->drawRRect(card, f);
    SkPaint edge = line(withAlpha(fCol, 0.9f * e), 1.5f);
    const SkScalar dash[2] = {5, 4};
    edge.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(dash, 2), 0));
    SkRRect in = card;
    in.inset(0.75f, 0.75f);
    c->drawRRect(in, edge);
    addCross(c, cx, cy, fOn ? 2.75f + 2.25f * e : 5 * e, fCol, 1.75f);
    return;
  }
  const int n = fBoth ? 2 : 1;
  for (int i = 0; i < n; ++i) {  // (shows() names the same places)
    const bool lit = (hovered() && (n == 1 || fPart == i)) || (fHeld && i == std::min(fHeldPart, n - 1));
    const float ph = n == 2 ? (h - 4) / 2 : h, top = cy - h / 2 + (float)i * (ph + 4);
    addCard(c, x, SkRect::MakeXYWH(cx - w / 2, top, w, ph), lit, fDown && lit, e);
    const char* t = addWords(fNote, fBoth, i);
    if (e > 0.5f) addWordsUp(c, x, cx, top + (ph + addWordsLen(x.text, t)) / 2, t, lit, (e - 0.5f) * 2);
  }
}

// now() is old after a rest: every wait is counted from the next frame
void ChainPlus::hoverChanged() {
  if (!fOn && !fOpen) return;
  fAsked = true;
  fDue = -1;
  wakeAt(now());
}

void ChainPlus::slot(bool on, SkColor col) {
  if (on) fCol = col;
  if (on == fSlot) return;
  fSlot = on;
  fOpen = !on && fHeld;
  fGo = true;
  wakeAt(now());
}

void ChainPlus::kinds() { fBoth = !fNote && fHost && fHost->plugEffects && fHost->plugEffects(); }

void ChainPlus::hold(bool on, bool plug, bool atOnce) {
  on = on && fOn;
  if (on) fHeldPart = plug;
  invalidate();
  if (on == fHeld && !(on && atOnce)) return;
  fHeld = on;
  if (!on) { if (fOpen) hoverChanged(); return; }  // closes unless the pointer is on it
  if (fSlot) return;
  if (!fOpen) kinds();
  if (atOnce) { fOpen = true; fMove.jump(kOpen - ChainGap::kGap); put(kOpen - ChainGap::kGap); }
  else if (!fOpen) { fOpen = fGo = true; wakeAt(now()); }
}

void ChainPlus::wake(double t) {
  if (std::exchange(fStill, false) && window()) window()->hoverAgain();
  if (std::exchange(fGo, false)) slide(t);
  if (!fAsked) return;
  if (fDue < 0) fDue = t + (hovered() ? 0.09 : 0.18);
  if (t + 1e-4 < fDue) { wakeAt(fDue); return; }
  if (fDown) return;  // asked again when it is let go
  fAsked = false;
  if ((fOn && (hovered() || fHeld)) == fOpen || fSlot) return;
  fOpen = !fOpen;
  if (fOpen) kinds(), fPart = 0;
  slide(t);
}

void ChainPlus::slide(double t) {
  if (fOpen && !fSlot && fExtra < 0.5f) fCol = 0;
  fMove.start(fExtra, (fSlot ? kSlot : fOpen ? kOpen : ChainGap::kGap) - ChainGap::kGap, t, 0.2);
  animate();
}

void ChainPlus::put(float extra) {
  if (extra == fExtra) return;
  fExtra = extra;
  width(ChainGap::kGap + extra);
  if (onSlide) onSlide();
  relayout();
  invalidate();
}

bool ChainPlus::tick(double t) {
  put(fMove.at(t));
  if (fMove.running(t)) return true;
  if (fExtra < 0.5f) fCol = 0;
  fStill = true;  // the row has moved: once it is laid out, what the resting pointer is on now
  wakeAt(t);
  return false;
}

void ChainPlus::close() {
  fOpen = fDown = fSlot = fHeld = fGo = fAsked = fStill = false;
  fCol = 0;
  fMove.jump(0);
  put(0);
}

void ChainPlus::stilled() {  // hidden half open: closed when it shows again, or all open while the browser is open for it
  const bool held = fHeld;
  close();
  if (held) hold(true, fHeldPart, true);
}

bool ChainPlus::pointer(const PointerEvent& e, SkPoint p) {
  if (fBoth && !fDown && part(p.y()) != fPart) { fPart = part(p.y()); invalidate(); }
  if (e.button != 0 || !fOn) return false;
  if (e.kind == PointerEvent::Down) { fPart = part(p.y()); fDown = true; invalidate(); return true; }
  if (e.kind == PointerEvent::Up && fDown) {
    fDown = false;
    invalidate();
    if (hovered() != fOpen) hoverChanged();
    if (area().contains(p.x(), p.y()) && part(p.y()) == fPart && fHost && fHost->insertAt) fHost->insertAt(fNote, fBefore, fPart == 1);
    return true;
  }
  return fDown;
}

// The strip after the last device: one button. The drawing (add_sketch.cpp) stands over the words, never under them.
constexpr float kAddPad = 12;
const char* const kAddEffect = "Add effect";

AddSlot::AddSlot(DeviceHost* host) : fHost(host) {
  width(kWide).height(kPanelH).shrink(0);
  card = 10;
  tip = "Add an effect after the last device. Right click: choose the drawing";
}

void AddSlot::setSketch(const Sketch* k) {
  if (k == fSketch) return;
  fSketch = k;
  fLine = k ? k->stroked() : SkPath();
  fFill = k ? k->filled() : SkPath();
  invalidate();
}

SkRect AddSlot::drawing() const {
  if (!sketches || !fSketch || !window()) return SkRect::MakeEmpty();
  const SkRect b = bounds();
  const float bottom = b.fBottom - kAddPad - addWordsLen(window()->text(), kAddEffect) - 10, top = b.fTop + kAddPad;
  if (bottom - top < 16) return SkRect::MakeEmpty();
  fScaleTo = std::min(1.f, (bottom - top) / kSketchHigh);  // smaller as a whole, never pulled
  const float w = kSketchHalf * fScaleTo, h = kSketchHigh * fScaleTo;
  return SkRect::MakeXYWH(b.centerX() - w, std::round((bottom + top - h) / 2), 2 * w, h);  // centred in its room
}

void AddSlot::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  addCard(c, x, b, hovered(), fDown, 1);
  addWordsUp(c, x, b.centerX(), b.fBottom - kAddPad, kAddEffect, hovered(), 1);
  const SkRect at = drawing();
  if (at.isEmpty()) return;
  c->save();
  c->translate(b.centerX(), at.fTop);
  c->scale(fScaleTo, fScaleTo);
  drawSketch(c, fLine, fFill, x.th.ink, 0.26f);
  if (fGlow > 0) {  // lit from the words up to where the light has come
    c->clipRect(SkRect::MakeLTRB(-b.width() / 2, kSketchHigh + 2 - (kSketchHigh + 4) * fGlow, b.width() / 2, kSketchHigh + 2));
    drawSketch(c, fLine, fFill, x.th.ink, 0.4f);
  }
  c->restore();
}

void AddSlot::hoverChanged() {
  invalidate();
  fGo = true;
  wakeAt(now());  // now() is old after a rest: the light starts with the next frame
}

void AddSlot::wake(double t) {
  if (!std::exchange(fGo, false)) return;
  fMove.start(hovered() ? 0 : fGlow, hovered() && sketches ? 1.f : 0.f, t, hovered() ? 0.35 : 0.12);
  animate();
}

bool AddSlot::tick(double t) {
  fGlow = fMove.at(t);
  invalidate();
  return fMove.running(t);
}

void AddSlot::stilled() {
  fMove.jump(0);
  fGlow = 0;
  fDown = fGo = false;
}

bool AddSlot::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.button == 1 && fHost && fHost->sketchMenu) { fHost->sketchMenu({e.x, e.y}); return true; }
  if (e.button != 0) return false;
  if (e.kind == PointerEvent::Down) { fDown = true; invalidate(); return true; }
  if (e.kind == PointerEvent::Up && fDown) {
    fDown = false;
    invalidate();
    if (bounds().contains(p.x(), p.y()) && fHost && fHost->browse) fHost->browse(false);
    return true;
  }
  return fDown;
}

// ---- a device in its own window

PinnedCard::PinnedCard(const DeviceDef& d, DeviceState s, DeviceHost* host) : fD(d), fId(s.id), fHost(host) {
  row().alignItems(3).width(150).height(kPanelH);
  card = 10;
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
  const float rad = cardCorner(10);
  p.setColor(cardBody(0xff0c0d11));
  c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), p);
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), rad, rad), line(hovered() ? withAlpha(fD.color, 0.5f) : cardEdge(withAlpha(SK_ColorWHITE, 0.1f)), 1));
}

bool PinnedCard::pointer(const PointerEvent& e, SkPoint) {
  if (e.kind != PointerEvent::Down || e.button != 0) return false;
  fHost->raiseFloat(fId);
  return true;
}

FloatWindow::FloatWindow(const DeviceDef& d, DeviceState s, DeviceHost* host, std::string key) {
  winId = std::move(key);
  stays = true;
  outset = 10;
  padding(5).gap(5);
  View* head = add<View>();
  head->row().alignItems(1).gap(6).height(22).padding(0, 5);
  head->add<View>()->width(6);  // the track's dot is drawn here
  fTrack = head->add<Label>("", 1, Label::Lab);
  head->add<View>()->grow(1);
  const std::string id = s.id;
  auto* un = head->add<IconButton>(IconButton::Pin, [host, id] { host->unfloat(id); }, "Unpin: put this device back in the device panel");
  un->width(22).height(20);
  un->on = true;
  un->lit = d.color;
  addWinTab(this, head, d.name, [host, id] { host->unfloat(id); },
            [host, id] { return std::vector<ui::MenuItem>{{"Put it back in the device panel", [host, id] { host->unfloat(id); }}}; });
  setGlass(d.family == Family::Plugin ? "plugin" : "device");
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
  const float rad = winCorner(12);
  p.setColor(SkColorSetARGB(80, 0, 0, 0));
  if (!x.th.flat) c->drawRRect(SkRRect::MakeRectXY(b.makeOffset(0, 3).makeOutset(2, 2), 13, 13), p);
  p.setColor(winBody(0xff1b1d24));
  c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), p);
  const SkRect t = fTrack->frame(), h = fTrack->parent()->frame();
  p.setColor(fCol);
  c->drawCircle(h.left() + t.left() - 10, h.centerY(), 3.5f, p);
}

void FloatWindow::paintOver(SkCanvas* c, const Ctx& x) {
  const float rad = winCorner(12);
  c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), rad, rad), line(fFlash ? fCol : winEdge(withAlpha(SK_ColorWHITE, 0.16f)), fFlash ? 2 : 1));
}

DeviceChain::DeviceChain(DeviceHost* host) : fHost(host) {
  auto* s = add<ChainRow>();
  s->clips = true;
  s->scrolls = 1;
  s->grow(1);
  s->onPlaced = [this] { keepInRange(); };
  fScroll = s;
  View* all = s->add<Box>();
  all->row().alignItems(0).padding(0, kSide);
  YGNodeStyleSetPositionType(all->node(), YGPositionTypeAbsolute);
  fLead = all->add<Box>();
  fLead->row().alignItems(0);
  fFront = all->add<Box>();
  YGNodeStyleSetMargin(fFront->node(), YGEdgeRight, ChainGap::kGap);
  fFront->setHidden(true);
  fRow = all->add<Box>();
  fRow->row().alignItems(0);
}

void DeviceChain::setFirst(ChainPlus* p) {
  fFirst = p;
  p->onSlide = [this] { slid(); };
  fGaps = {p};
}

void DeviceChain::between(const std::function<void(const SkRect& win)>& f) const {
  const SkRect room = fScroll->winRect();
  auto out = [&](const View* v, const SkRect& r) {
    const SkRect w = v->winRect();
    const float k = v->winScale();
    SkRect at = SkRect::MakeXYWH(w.left() + r.left() * k, w.top() + r.top() * k, r.width() * k, r.height() * k);
    if (at.intersect(room)) f(at);
  };
  for (const ChainPlus* g : fGaps) if (g && !g->hidden()) g->shows([&](const SkRect& r) { out(g, r); });
  for (const ChainGap* g : fSeams) if (g->joined) out(g, jointAt(g->bounds()));
}

// a gap opens to both sides, so that the seam stays under the pointer: the whole row goes a little to the left
void DeviceChain::slid() {
  float l = 0;
  for (const ChainPlus* g : fGaps) if (g) l += g->left();
  YGNodeStyleSetMargin(fRow->parent()->node(), YGEdgeLeft, -l);
}

int DeviceChain::gapAt(float x) const {
  int i = 0;
  for (auto& s : fSpots) i += x > s.v->winRect().centerX();  // from left to right
  return i;
}

bool DeviceChain::takes(int g, bool note) const {
  const ChainPlus* p = gap(g);
  if (!p) return false;
  int notes = 0;
  for (auto& s : fSpots) {
    if (s.inst) return p->note() == note;
    notes += s.note;
  }
  return !note && g >= notes;  // no instrument, no notes
}

void DeviceChain::slot(int g, SkColor col) {
  for (size_t i = 0; i < fGaps.size(); ++i) if (fGaps[i]) fGaps[i]->slot((int)i == g, col);
}

void DeviceChain::hold(bool on, bool note, const std::string& before, bool plug) {
  fHold = {on, note, plug, before};
  holdOn(false);
}

void DeviceChain::holdOn(bool atOnce) {
  for (ChainPlus* g : fGaps) if (g) g->hold(fHold.on && g->note() == fHold.note && g->before() == fHold.before, fHold.plug, atOnce);
}

void DeviceChain::edge(int dir) {
  if (dir == fEdge) return;
  fEdge = dir;
  fEdgeT = -1;
  if (dir) animate();
}

bool DeviceChain::tick(double t) {
  if (!fEdge) return false;
  const float x = fScroll->scrollOff.x();
  if (fEdgeT >= 0) scrollTo(x - fEdge * 700 * (float)std::min(0.05, t - fEdgeT));
  const bool moved = fEdgeT < 0 || x != fScroll->scrollOff.x();
  fEdgeT = t;
  if (moved && onEdge) onEdge();
  if (!moved) fEdge = 0;  // the row's end
  return fEdge != 0;
}

void DeviceChain::showPanel(const std::string& id) {
  if (id == fToShow) return;
  fToShow = id;
  fShowOn = true;
  wakeAt(now());
}

const View* DeviceChain::spot(const std::string& id) const {
  for (auto& s : fSpots) if (s.id == id) return s.v;
  for (auto* h : fHeads) if (h->group().folded && std::find(h->group().ids.begin(), h->group().ids.end(), id) != h->group().ids.end()) return h;
  return nullptr;
}

// Yoga's numbers, not frame(): this also runs inside a layout, before the devices have their frames
float DeviceChain::into(const std::string& id, float x, bool middle) const {
  const View* p = spot(id);
  if (!p) return middle ? 0 : x;  // "" = the start of the chain
  float before = 0;  // the first of a group comes with the group's name
  for (auto* h : fHeads) if (!h->group().folded && !h->group().ids.empty() && h->group().ids[0] == id) before = YGNodeLayoutGetLeft(p->node()) - YGNodeLayoutGetLeft(h->node());
  const float room = fScroll->bounds().width(), w = YGNodeLayoutGetWidth(p->node()) + before;
  const float l = YGNodeLayoutGetLeft(fRow->node()) + YGNodeLayoutGetLeft(p->node()) - before;
  if (middle && w + 16 <= room) return (room - w) / 2 - l;
  if (l + w + 8 + x > room) x = room - l - w - 8;
  if (l - 8 + x < 0 || (middle && w + 16 > room)) x = 8 - l;  // wider than the room: from its start
  return x;
}

void DeviceChain::keepInRange() {
  if (fScroll->bounds().width() <= 0) return;
  float x = fScroll->scrollOff.x();
  if (!fNew.empty()) x = into(std::exchange(fNew, ""), x, false);
  if (!fFollow.empty()) {
    x = into(fFollow, x, false);
    if (const DevicePanel* p = panel(fFollow); !p || !p->sliding()) fFollow.clear();
  }
  x = std::clamp(x, -std::max(0.f, YGNodeLayoutGetWidth(fRow->parent()->node()) - fScroll->bounds().width()), 0.f);
  if (x == fScroll->scrollOff.x()) return;
  fScroll->scrollOff.fX = x;
  fScroll->invalidate();
}

void DeviceChain::scrollTo(float x) {
  x = std::clamp(x, -std::max(0.f, fRow->parent()->frame().width() - fScroll->bounds().width()), 0.f);
  if (x == fScroll->scrollOff.x()) return;
  fScroll->scrollOff.fX = x;
  FloatHolder::moved(fScroll);
  fScroll->invalidate();
}

void DeviceChain::wake(double t) {
  if (std::exchange(fRevealOn, false)) scrollTo(into(fReveal, 0, true));
  if (!std::exchange(fShowOn, false)) return;
  DevicePanel* p = panel(fToShow);
  if (!p) return;
  if (p->frame().width() <= 0) { fShowOn = true; wakeAt(t + 0.02); return; }  // just made: laid out in this frame
  scrollTo(into(fToShow, fScroll->scrollOff.x(), false));
}

DevicePanel* DeviceChain::panel(const std::string& id) const {
  for (auto* p : fPanels) if (p->state().id == id) return p;
  return nullptr;
}

void DeviceChain::reveal(const std::string& id) {
  fReveal = id;
  fRevealOn = true;
  wakeAt(now() + 0.03);  // after the dock has opened and laid out
}

void DeviceChain::setDevices(const std::vector<DeviceState>& list, const std::string& track, const std::vector<ChainGroup>& groups) {
  fNew.clear();
  if (track != fTrack) {
    fTrack = track;
    fToShow.clear();
    fScroll->scrollOff.fX = 0;
  } else {
    for (auto& s : list)
      if (fNew.empty() && std::find(fKinds.begin(), fKinds.end(), s.id + "/" + s.type) == fKinds.end()) fNew = s.id;
    for (auto& g : groups) if (fNew.empty() && !g.ids.empty() && std::none_of(fHeads.begin(), fHeads.end(), [&](ChainHead* h) { return h->group().id == g.id; })) fNew = g.ids[0];
  }
  fKinds.clear();
  for (auto& s : list) fKinds.push_back(s.id + "/" + s.type);
  fSeams.clear();
  fRow->clearChildren();
  fPanels.clear();
  fSpots.clear();
  fGaps.clear();
  fHeads.clear();
  fPlugCards.clear();
  if (fFirst) fFirst->close();
  auto seam = [&](bool joined) { fSeams.push_back(fRow->add<ChainGap>(kPanelH)); fSeams.back()->joined = joined; };
  std::string in;  // the group of the device before
  for (auto& s : list) {
    ChainPlus* g = fRow->children().empty() ? fFirst : nullptr;
    const DeviceDef* own = defOf(s);
    const ChainGroup* G = nullptr;
    for (auto& k : groups) if (std::find(k.ids.begin(), k.ids.end(), s.id) != k.ids.end()) G = &k;
    const bool first = G && G->id != in, inside = G && !first;
    in = G ? G->id : "";
    if (inside && G->folded) continue;
    auto spotOf = [&](const View* v) { fGaps.push_back(g); fSpots.push_back({s.id, s.inst, v, !s.inst && own && own->midi}); };
    if (!fRow->children().empty()) {  // between two devices: a place to add one (a drum kit's own kick stays with its kit)
      const bool pad = s.inst && s.pad >= 0, note = s.inst || (own && own->midi);
      if (pad) seam(inside);
      else {
        (g = fRow->add<ChainPlus>(fHost, note, s.inst ? "" : s.id))->onSlide = [this] { slid(); };
        g->joined = inside;
      }
    }
    if (first) {
      fHeads.push_back(fRow->add<ChainHead>(*G, fHost));
      if (G->folded) {  // one place in the chain for all of them
        fGaps.push_back(g);
        fSpots.push_back({s.id, G->inst, fHeads.back(), G->note});
        continue;
      }
      seam(true);
    }
    const std::string plug = s.type == "vst3" && s.s.count("key") ? s.s.at("key") : "";
    if (!plug.empty() && !plugFace(plug) && plugWanted) plugWanted(plug);
    if (s.type == "vst3" && !defOf(s)) {  // a plug-in that is not read (yet): a slim card
      View* card = fRow->add<PluginCard>(fHost, s.id);
      fPlugCards.push_back({s.id, card});
      card->width(150).height(214).padding(8).gap(6);
      spotOf(card);
      auto nm = s.s.count("name") ? s.s.at("name") : std::string("Plug-in");
      card->add<Label>(nm, 2, Label::Ink, 600);
      const PlugFace* f = plugFace(plug);
      auto* says = card->add<Label>(!f ? s.inst ? "Plug-in instrument" : "Plug-in effect" : f->why.empty() ? "Loading\xE2\x80\xA6" : f->why, 1, Label::Lab);
      if (f) says->tip = f->why;
      DeviceState st = s;
      card->add<Button>("Plug-in window", [this, st] { if (fHost && fHost->openPluginWindow) fHost->openPluginWindow(st); })->tip = "Open the window of " + nm;
      card->add<Button>("Parameters", [this, st] { if (fHost && fHost->openPlugin) fHost->openPlugin(st); })->tip = "Parameters, presets and Remote Controls of " + nm;
      card->add<Button>("Change", [this, id = s.id] { if (fHost && fHost->change) fHost->change(id); })->tip = "Try another plug-in or device in this place";
      if (!s.inst) card->add<Button>("Remove", [this, id = s.id] { if (fHost && fHost->remove) fHost->remove(id); });
      continue;
    }
    const DeviceDef* d = defOf(s);
    if (!d) continue;
    if (fHost && fHost->floating && fHost->floating(s.id)) { spotOf(fRow->add<PinnedCard>(*d, s, fHost)); continue; }
    fPanels.push_back(fRow->add<DevicePanel>(*d, s, fHost));
    spotOf(fPanels.back());
  }
  if (fRow->children().empty()) fGaps = {fFirst};
  else {  // only a gap beside "+ Add effect", but a device in the hand can land there
    auto* end = fRow->add<ChainPlus>(fHost, false, "");
    end->set(false, "", false);
    end->onSlide = [this] { slid(); };
    fGaps.push_back(end);
  }
  holdOn(true);  // the gaps are new: the one the browser is open for stands open
  slid();
  fAdd = fRow->add<AddSlot>(fHost);
  fAdd->setSketch(fSketch);
  relayout();
}

void DeviceChain::setSketch(const Sketch* s) {
  fSketch = s;
  if (fAdd) fAdd->setSketch(s);
}

void DevicePanel::setLive(float l, float r) {
  if (fMeter) fMeter->setLevel(l, r);
}

void DevicePanel::heard(const std::vector<NoteIn>& in, float level, bool stopped, const std::vector<float>* report) {
  if (!wantsNotes()) return;
  if (fGrid) { fGrid->heard(in, level, stopped); return; }
  if (fS.pad < 0) { fPic->heard(in, level, stopped, report); return; }
  std::vector<NoteIn> mine;  // the Kick designer beside the Drum kit: its own pad
  for (const NoteIn& n : in) if (n.pitch == 36 + fS.pad) { mine.push_back(n); mine.back().pitch = 36; }
  fPic->heard(mine, level, stopped, nullptr);
}

}  // namespace fn::dev
