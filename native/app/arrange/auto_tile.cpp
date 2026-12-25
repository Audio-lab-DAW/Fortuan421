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

std::string AutoTile::hintAt(SkPoint) const {
  if (fClick) return tip;
  return tip + (low ? " \xC2\xB7 Drag its top, its bottom or the middle" : " \xC2\xB7 Drag sideways \xC2\xB7 Shift: finer \xC2\xB7 Click the value: type") + " \xC2\xB7 Double-click: off";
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
    if (std::fabs(p.x() - fAt.x()) < (fOnNumber && !fMoved ? 3.f : 0.01f)) return true;
    fMoved = true;
    const double way = fWay.steps.empty() ? 120 : std::max(100.0, 9.0 * (double)fWay.steps.size());
    drag((p.x() - fAt.x()) / way * k);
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
  const int d = e.key == Key::Up || e.key == Key::Right ? 1 : e.key == Key::Down || e.key == Key::Left ? -1 : 0;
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
  if (hot || focused()) {
    SkPaint e = lineP(hot ? th.lab : on);
    e.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(w.makeInset(0.5f, 0.5f), rad, rad), e);
  }
  // where it stands: a thin line that grows out of its rest
  const float y = w.bottom() + 3;
  if (!fClick && !low) {
    const bool two = fWay.steps.empty() && fWay.rest > fWay.lo && fWay.rest < fWay.hi;
    const double p = place(*fV);
    const float zero = two ? w.centerX() : w.left(), to = two ? w.centerX() + float(p) * w.width() / 2 : w.left() + float(std::fabs(p)) * w.width();
    c->drawRect(SkRect::MakeLTRB(w.left(), y, w.right(), y + 2), fillP(mix(th.mut, th.line, 0.25f)));
    if (two) c->drawRect(SkRect::MakeLTRB(zero - 0.5f, y - 2, zero + 0.5f, y + 2), fillP(th.mut));
    if (!rest && std::fabs(to - zero) > 0.5f) c->drawRect(SkRect::MakeLTRB(std::min(zero, to), y, std::max(zero, to), y + 2), fillP(on));
    if (hot) c->drawRect(SkRect::MakeLTRB(to - 1, y - 2, to + 1, y + 3), fillP(th.ink));
  }
  const float ty = w.bottom() + 18;
  std::string v = fClick ? "" : rest && !tells ? "off" : say ? say(*fV) : "";
  const float vw = textW(x, v, 9.5f), room = w.width() - (v.empty() ? 0 : vw + 4);
  float size = 10.5f;
  while (size > 8 && textW(x, fName, size) > room) size -= 0.5f;
  if (textW(x, fName, size) <= room) textAt(c, x, fName, fClick ? w.centerX() - textW(x, fName, size) / 2 : 0, ty, size, rest ? th.lab : th.ink);
  if (!v.empty()) textAt(c, x, v, w.right() - vw, ty, 9.5f, rest ? th.mut : on);
}

}  // namespace fn::ui
