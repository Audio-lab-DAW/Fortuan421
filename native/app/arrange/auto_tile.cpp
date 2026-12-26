// Fortuan Native: the tiles of the Automation editor. See auto_tile.h.
#include "arrange/auto_tile.h"

#include <algorithm>
#include <cmath>

#include "arrange/draw_util.h"
#include "core/ui/type_value.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

AutoTile::AutoTile(std::string name, std::string t, Way way, double* value) : fName(std::move(name)), fWay(std::move(way)), fV(value) {
  width(kW).height(kH);
  shrink(0);
  tip = std::move(t);
}
AutoTile::AutoTile(std::string name, std::string t, std::function<bool()> on, std::function<void()> click) : fName(std::move(name)), fOn(std::move(on)), fClick(std::move(click)) {
  width(kSmall).height(kH);
  shrink(0);
  tip = std::move(t);
}

bool AutoTile::off() const {
  if (always) return false;
  if (fClick) return !fOn || !fOn();
  if (low) return *low <= 0.0005 && *fV >= 0.9995;
  return std::fabs(*fV - fWay.rest) < 1e-9;
}
double AutoTile::place(double v) const {
  if (!fWay.steps.empty()) {
    size_t best = 0;
    for (size_t i = 1; i < fWay.steps.size(); ++i) if (std::fabs(fWay.steps[i] - v) < std::fabs(fWay.steps[best] - v)) best = i;
    return fWay.steps.size() < 2 ? 0 : (double)best / (double)(fWay.steps.size() - 1);
  }
  const double d = v - fWay.rest, side = d >= 0 ? fWay.hi - fWay.rest : fWay.rest - fWay.lo;
  return side <= 0 ? 0 : std::copysign(std::pow(std::clamp(std::fabs(d) / side, 0.0, 1.0), 1 / fWay.power), d);
}
double AutoTile::at(double p) const {
  if (!fWay.steps.empty()) return fWay.steps[(size_t)std::lround(std::clamp(p, 0.0, 1.0) * (double)(fWay.steps.size() - 1))];
  const double k = std::pow(std::min(1.0, std::fabs(p)), fWay.power);
  return fWay.rest + (p >= 0 ? fWay.hi - fWay.rest : fWay.lo - fWay.rest) * k;
}
void AutoTile::set(double v) {
  if (!fV || std::fabs(v - *fV) < 1e-12) return;
  *fV = v;
  refresh();
  if (onChange) onChange();
}
void AutoTile::refresh() { fDrawn = false; invalidate(); }

SkRect AutoTile::control() const {
  const float w = bounds().width();
  switch (shown()) {
    case Handle: return SkRect::MakeLTRB(0, 29 - fUp, w, 43 - fUp);
    case Turn: return SkRect::MakeLTRB(0, 35 - fUp, 24, 59 - fUp);
    default: return SkRect::MakeLTRB(0, 34 - fUp, w, 60 - fUp - (fUp > 0 ? 1 : 0));
  }
}
SkRect AutoTile::number() const {
  const float w = bounds().width();
  switch (shown()) {
    case Handle: return SkRect::MakeLTRB(w - 40, 46 - fUp, w, bounds().height());
    case Turn: return SkRect::MakeLTRB(28, 48 - fUp, w, bounds().height());
    default: return SkRect::MakeLTRB(w * 0.55f, control().top(), w, control().bottom());
  }
}
float AutoTile::where() const {
  const double p = place(*fV);
  return float(two() ? (p + 1) / 2 : std::fabs(p));
}

std::string AutoTile::hintAt(SkPoint) const {
  if (fClick) return tip;
  return tip + (low ? " \xC2\xB7 Drag its top, its bottom or the middle" : shown() == Turn ? " \xC2\xB7 Drag up or sideways \xC2\xB7 Shift: finer \xC2\xB7 Click the value: type" : " \xC2\xB7 Drag sideways \xC2\xB7 Shift: finer \xC2\xB7 Click the value: type") + " \xC2\xB7 Double-click: off";
}
Cursor AutoTile::cursorAt(SkPoint, uint32_t) const { return fClick ? Cursor::Point : low ? Cursor::SizeV : Cursor::SizeH; }

int AutoTile::spanPart(float y) const {
  const SkRect r = well().makeInset(0, 5);
  const float t = r.top() + float(1 - *fV) * r.height(), b = r.top() + float(1 - *low) * r.height();
  if (std::fabs(y - t) <= 5 && std::fabs(y - t) <= std::fabs(y - b)) return 1;
  if (std::fabs(y - b) <= 5) return 2;
  return y < t ? 1 : y > b ? 2 : 3;
}

void AutoTile::drag(double by) {
  const double rest = fWay.rest, least = fWay.steps.empty() && rest > fWay.lo ? -1 : 0, most = !fWay.steps.empty() || rest < fWay.hi ? 1 : 0;
  fP = std::clamp(fP + by, least, most);
  double v = at(fP);
  if (fWay.steps.empty() && !(window() && (window()->mods() & kShift))) {
    double least = 0.045;
    for (double h : fWay.holds) if (const double d = std::fabs(place(h) - fP); d < least) { least = d; v = h; }
    if (std::fabs(fP) < 0.045) v = rest;
  }
  set(v);
}

bool AutoTile::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.button == 0) {
    if (fClick) { fHeld = true; invalidate(); return true; }
    if (e.clicks >= 2) {
      if (low) { *low = 0; *fV = 1; refresh(); if (onChange) onChange(); }
      else set(fWay.rest);
      fHeld = false;
      done();
      return true;
    }
    fHeld = true;
    fMoved = false;
    fOnNumber = !low && ((e.mods & kPrimary) || number().contains(p.x(), p.y()));
    fAt = p;
    if (low) { fPart = spanPart(p.y()); fHi0 = *fV; fLo0 = *low; }
    else fP = place(*fV);
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Down && e.button == 1 && !fClick && !low && window()) {
    std::vector<double> all = fWay.steps.empty() ? fWay.holds : fWay.steps;
    if (fWay.steps.empty() && std::find(all.begin(), all.end(), fWay.rest) == all.end()) all.push_back(fWay.rest);
    std::sort(all.begin(), all.end());
    std::vector<MenuItem> m;
    for (double v : all) {
      MenuItem i;
      i.label = v == fWay.rest && !always && !tells ? "Off" : say ? say(v) : std::to_string(v);
      i.check = true;
      i.checked = std::fabs(v - *fV) < 1e-9;
      i.run = [this, v] { if (View::alive(this)) { set(v); done(); } };
      m.push_back(std::move(i));
    }
    const SkRect w = winRect();
    openMenu(*window(), std::move(m), {w.left() + p.x(), w.top() + p.y()});
    return true;
  }
  if (e.kind == PointerEvent::Move && fHeld) {
    if (fClick) return true;
    const double k = e.mods & kShift ? 0.1 : 1;
    if (low) {
      const double d = (fAt.y() - p.y()) / (well().height() - 10) * k;
      double h = fHi0, l = fLo0;
      auto hold = [](double v) { v = std::clamp(v, 0.0, 1.0); return v < 0.015 ? 0 : v > 0.985 ? 1 : v; };
      if (fPart == 1) h = std::max(hold(h + d), l);
      else if (fPart == 2) l = std::min(hold(l + d), h);
      else { const double by = std::clamp(d, -l, 1 - h); h += by; l += by; }
      if (h == *fV && l == *low) return true;
      *fV = h;
      *low = l;
      refresh();
      if (onChange) onChange();
      return true;
    }
    // a dial is turned by going up as well as by going right; a turned dial goes the other way
    const float by = (shown() == Turn ? (p.x() - fAt.x()) - (p.y() - fAt.y()) : p.x() - fAt.x()) * (turned ? -1.f : 1.f);
    if (std::fabs(by) < (fOnNumber && !fMoved ? 3.f : 0.01f)) return true;
    fMoved = true;
    const double way = fWay.steps.empty() ? 120 : std::max(100.0, 9.0 * (double)fWay.steps.size());
    drag(by / way * k);
    fAt = p;
    return true;
  }
  if (e.kind == PointerEvent::Up && fHeld) {
    fHeld = false;
    invalidate();
    if (fClick) { if (bounds().contains(p.x(), p.y())) { const auto f = fClick; f(); } return true; }
    if (fOnNumber && !fMoved) { type(); return true; }
    done();
    return true;
  }
  return false;
}
void AutoTile::type() {
  if (!say) return;
  auto words = [this](float p) { return say(at(place01(p))); };
  typeOver(this, number(), say(*fV), [this, words](const std::string& t) {
    float p = 0;
    if (!valueFromText(t, words, 0, fWay.steps.empty() ? 0 : (int)fWay.steps.size(), &p)) return;
    set(at(place01(p)));
    done();
  });
}

bool AutoTile::key(const KeyEvent& e) {
  if (e.mods & (kPrimary | kAlt)) return false;
  if (fClick) { if (e.key != Key::Enter) return false; const auto f = fClick; f(); return true; }
  const int d = (e.key == Key::Up || e.key == Key::Right ? 1 : e.key == Key::Down || e.key == Key::Left ? -1 : 0) * (turned ? -1 : 1);
  if (low || (!d && e.key != Key::Delete && e.key != Key::Backspace)) return false;
  if (!d) { set(fWay.rest); done(); return true; }
  fP = place(*fV);
  if (!fWay.steps.empty()) fP += (double)d / (double)std::max<size_t>(1, fWay.steps.size() - 1);
  else fP += d * (e.mods & kShift ? 0.01 : 0.05);
  const double least = fWay.steps.empty() && fWay.rest > fWay.lo ? -1 : 0;
  set(at(std::clamp(fP, least, 1.0)));
  done();
  return true;
}

void AutoTile::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const SkRect w = well();
  const bool rest = off(), hot = (hovered() || fHeld) && enabled();
  const SkColor on = th.accent, ground = wellBody(th.chrome);
  const float rad = ctlCorner(5);
  c->drawRRect(SkRRect::MakeRectXY(w, rad, rad), fillP(rest || !fClick ? ground : mix(th.accentFill, ground, 0.45f)));
  if (!fDrawn) {
    fDrawn = true;
    fWas.clear();
    fNow.clear();
    if (picture) picture(fWas, fNow);
  }
  c->save();
  c->clipRRect(SkRRect::MakeRectXY(w, rad, rad), true);
  const SkRect r = w.makeInset(5, 5);
  auto Y = [&](float v) { return r.top() + (1 - std::clamp(v, 0.f, 1.f)) * r.height(); };
  auto line = [&](const std::vector<float>& v, SkColor k, float width) {
    if (v.size() < 2) return;
    SkPath p;
    for (size_t i = 0; i < v.size(); ++i) {
      const float X = r.left() + r.width() * (float)i / (float)(v.size() - 1);
      if (i) p.lineTo(X, Y(v[i])); else p.moveTo(X, Y(v[i]));
    }
    SkPaint q = lineP(k, width);
    q.setAntiAlias(true);
    c->drawPath(p, q);
  };
  if (low) {  // the span: what lies between the two values is lit
    const float t = Y((float)*fV), b = Y((float)*low);
    c->drawRect(SkRect::MakeLTRB(w.left(), t, w.right(), b), fillP(withAlpha(rest ? th.mut : on, rest ? 0.10f : 0.22f)));
    line(fNow, rest ? th.mut : on, 1.3f);
    for (float y : {t, b}) {
      c->drawRect(SkRect::MakeLTRB(w.left(), y - 0.75f, w.right(), y + 0.75f), fillP(rest ? th.mut : on));
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(w.centerX() - 7, y - 2, 14, 4), 1, 1), fillP(hot ? th.ink : rest ? th.lab : on));
    }
  } else {
    if (!rest || fClick) line(fWas, withAlpha(th.mut, 0.7f), 1);
    line(fNow, rest ? th.mut : fClick ? th.ink : on, rest ? 1.2f : 1.6f);
    if (dots) for (size_t i = 0; i < fNow.size(); ++i) if (fNow[i] >= 0) c->drawCircle(r.left() + r.width() * (float)i / (float)(fNow.size() - 1), Y(fNow[i]), 1.8f, fillP(rest ? th.lab : on));
  }
  c->restore();
  if ((hot && (low || fClick)) || focused()) {
    SkPaint e = lineP(hot ? th.lab : on);
    e.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(w.makeInset(0.5f, 0.5f), rad, rad), e);
  }
  const float W = bounds().width();
  const SkColor track = mix(th.mut, th.line, 0.25f), face0 = mix(th.btnTop, th.btnBot, 0.5f);
  const SkColor face = hot ? mix(face0, th.light ? SK_ColorBLACK : SK_ColorWHITE, 0.93f) : face0;
  const std::string v = fClick ? "" : rest && !tells ? "off" : say ? say(*fV) : "";
  auto fitted = [&](const std::string& s, float room, float size) { while (size > 8 && textW(x, s, size) > room) size -= 0.5f; return size; };
  if (fClick) {  // a button: a raised face with its name, lit while it is on
    const SkRect b = SkRect::MakeLTRB(0, w.bottom() + 6, W, bounds().height() - 2);
    const SkColor body = fHeld ? mix(face0, SK_ColorBLACK, 0.85f) : rest ? face : mix(th.accentFill, face0, 0.6f);
    c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), fillP(body));
    SkPaint e = lineP(withAlpha(th.light ? SK_ColorBLACK : SK_ColorWHITE, 0.09f));
    e.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), rad, rad), e);
    const float size = fitted(fName, W - 8, 10.5f);
    textAt(c, x, fName, b.centerX() - textW(x, fName, size) / 2, b.centerY() + 3.5f, size, th.ink);
    return;
  }
  if (low) {  // a span is moved in its picture: the name and the two values under it
    const float ty = w.bottom() + 18, vw = textW(x, v, 9.5f), room = W - (v.empty() ? 0 : vw + 4), size = fitted(fName, room, 10.5f);
    if (textW(x, fName, size) <= room) textAt(c, x, fName, 0, ty, size, rest ? th.lab : th.ink);
    if (!v.empty()) textAt(c, x, v, W - vw, ty, 9.5f, rest ? th.mut : on);
    return;
  }
  const SkRect k = control();
  const float at = where(), zero = two() ? 0.5f : 0;
  switch (shown()) {
    case Handle: {  // a track and a handle
      const float l = k.left() + 6, r = k.right() - 6, y = k.centerY(), hx = l + at * (r - l), zx = l + zero * (r - l);
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(l - 2, y - 2, r + 2, y + 2), 2, 2), fillP(track));
      if (two()) c->drawRect(SkRect::MakeLTRB(zx - 0.5f, y - 6, zx + 0.5f, y + 6), fillP(th.mut));
      if (!rest) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(std::min(zx, hx), y - 2, std::max(zx, hx), y + 2), 2, 2), fillP(on));
      c->drawCircle(hx, y, hot ? 6.5f : 6, fillP(hot ? th.ink : mix(th.ink, th.mut, 0.75f)));
      SkPaint e = lineP(withAlpha(SK_ColorBLACK, 0.45f));
      e.setAntiAlias(true);
      c->drawCircle(hx, y, hot ? 6.5f : 6, e);
      const float ty = fUp > 0 ? 58 - fUp - 1 : 58, vw = textW(x, v, 9.5f), room = W - vw - 4, size = fitted(fName, room, 10.5f);
      if (textW(x, fName, size) <= room) textAt(c, x, fName, 0, ty, size, rest ? th.lab : th.ink);
      textAt(c, x, v, W - vw, ty, 9.5f, rest ? th.mut : on);
      break;
    }
    case Turn: {  // the small dial of the devices: a ring that fills from its rest, a cap and a pointer
      const float cx = k.centerX(), cy = k.centerY(), s = k.width() / 30, shownAt = turned ? 1 - at : at;
      const float av = 135 + 270 * shownAt, from = 135 + 270 * (two() ? 0.5f : turned ? 1.f : 0.f);
      SkPaint ring = lineP(track, 1.4f), lit = lineP(on, 1.4f), hand = lineP(rest ? th.lab : th.ink, 1.6f);
      for (SkPaint* q : {&ring, &lit, &hand}) { q->setAntiAlias(true); q->setStrokeCap(SkPaint::kRound_Cap); }
      const SkRect o = SkRect::MakeLTRB(cx - 12.6f * s, cy - 12.6f * s, cx + 12.6f * s, cy + 12.6f * s);
      c->drawArc(o, 135, 270, false, ring);
      if (!rest && std::fabs(av - from) > 0.5f) c->drawArc(o, std::min(from, av), std::fabs(av - from), false, lit);
      c->drawCircle(cx, cy, 9.4f * s, fillP(face));
      SkPaint edge = lineP(track);
      edge.setAntiAlias(true);
      c->drawCircle(cx, cy, 9.4f * s, edge);
      const float a = av * 3.14159265f / 180;
      c->drawLine(cx + std::cos(a) * 3.6f * s, cy + std::sin(a) * 3.6f * s, cx + std::cos(a) * 8.2f * s, cy + std::sin(a) * 8.2f * s, hand);
      const float tx = k.right() + 5, room = W - tx, size = fitted(fName, room, 10.5f);
      textAt(c, x, fName, tx, 45 - fUp, size, rest ? th.lab : th.ink);
      textAt(c, x, v, tx, 58 - fUp - (fUp > 0 ? 0.5f : 0), fitted(v, room, 9.5f), rest ? th.mut : on);
      break;
    }
    default: {  // a bar that fills, the name and the value inside
      const float edge = k.left() + 1 + at * (k.width() - 2), zx = k.left() + zero * k.width();
      c->drawRRect(SkRRect::MakeRectXY(k, rad, rad), fillP(face));
      c->save();
      c->clipRRect(SkRRect::MakeRectXY(k, rad, rad), true);
      if (!rest) c->drawRect(SkRect::MakeLTRB(std::min(zx, edge), k.top(), std::max(zx, edge), k.bottom()), fillP(mix(on, face0, 0.4f)));
      if (two()) c->drawRect(SkRect::MakeLTRB(zx - 0.5f, k.bottom() - 5, zx + 0.5f, k.bottom()), fillP(th.mut));
      c->drawRect(SkRect::MakeLTRB(edge - 1, k.top(), edge + 1, k.bottom()), fillP(rest ? th.mut : on));
      c->restore();
      SkPaint e = lineP(withAlpha(th.light ? SK_ColorBLACK : SK_ColorWHITE, hot ? 0.22f : 0.09f));
      e.setAntiAlias(true);
      c->drawRRect(SkRRect::MakeRectXY(k.makeInset(0.5f, 0.5f), rad, rad), e);
      const float ty = k.centerY() + 3.5f, vw = textW(x, v, 9.5f), room = k.width() - 12 - vw - 4, size = fitted(fName, room, 10.5f);
      if (textW(x, fName, size) <= room) textAt(c, x, fName, k.left() + 6, ty, size, rest ? th.lab : th.ink);
      textAt(c, x, v, k.right() - 6 - vw, ty, 9.5f, rest ? th.lab : th.ink);
      break;
    }
  }
}

}  // namespace fn::ui
