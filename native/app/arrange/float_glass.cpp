#include "arrange/float_glass.h"

#include <algorithm>
#include <cmath>

#include "core/ui/materials.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkImageFilters.h"

namespace fn::ui {
namespace {
constexpr float kDown = 8;    // the picture's size: one pixel for this many of the window's points
constexpr float kBlur = 14;   // points
SkPaint fillOf(SkColor col) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(col);
  return p;
}
}  // namespace

void FloatHolder::floats(View* part, Panels f) { fParts.push_back({part, std::move(f)}); }

bool FloatHolder::floating(const View* v) const {
  return std::any_of(fParts.begin(), fParts.end(), [v](const Part& p) { return p.v == v; });
}

float FloatHolder::clear() const {
  float y = 0;
  if (fParts.empty()) return 0;
  for (auto& k : children()) {
    if (k->hidden() || k->frame().height() <= 0) continue;
    if (!floating(k.get())) return k->frame().top();
    y = k->frame().bottom();
  }
  return y > 0 ? bounds().height() : 0;
}

bool FloatHolder::behind(const View* part) {
  const View* top = part;
  for (const View* p = part ? part->parent() : nullptr; p; top = p, p = p->parent())
    if (const FloatHolder* h = p->asFloatHolder()) return h->floating(top) && top->frame().top() < h->clear();
  return false;
}

// the see-through panels and what the blur reaches around them, down to the first solid part
SkRect FloatHolder::all() const {
  SkRect r = SkRect::MakeEmpty();
  for (const Panel& p : fPanels) if (p.tint < 1) r.join(p.r);
  if (r.isEmpty()) return r;
  r.outset(kBlur * 2, kBlur * 2);
  r.fBottom = std::min(r.fBottom, clear());
  const Window* w = window();
  const SkPoint a = toLocal({0, 0}), z = w ? toLocal({w->size().width(), w->size().height()}) : a;
  return r.intersect(SkRect::MakeLTRB(a.x(), a.y(), z.x(), z.y())) ? r : SkRect::MakeEmpty();
}

std::vector<SkRect> FloatHolder::collect() {
  fPanels.clear();
  fExtras.clear();
  const float end = hidden() ? 0 : clear();
  if (end > 0)
    for (auto& k : children()) {
      if (k->hidden() || k->frame().height() <= 0 || k->frame().top() >= end) continue;
      std::vector<Panel> own;
      std::vector<SkRect> ex;
      for (const Part& p : fParts) if (p.v == k.get()) p.f(own, ex);
      const float s = k->fitScale();
      auto to = [&](const SkRect& r) { return SkRect::MakeXYWH(k->frame().left() + r.left() * s, k->frame().top() + r.top() * s, r.width() * s, r.height() * s); };
      for (Panel& p : own) { p.r = to(p.r); p.radius *= s; fPanels.push_back(p); }
      for (const SkRect& r : ex) fExtras.push_back(to(r));
    }
  const SkRect at = winRect();
  const float s = winScale();
  std::vector<SkRect> rects;
  for (const Panel& p : fPanels) {
    const float in = p.tint < 1 ? 0 : p.radius * 0.3f;  // beside its round corners the arrangement shows as it is
    const SkRect r = p.r.makeInset(in, in);
    if (!r.isEmpty()) rects.push_back(SkRect::MakeXYWH(at.left() + r.left() * s, at.top() + r.top() * s, r.width() * s, r.height() * s));
  }
  return rects;
}

void FloatHolder::moved(const View* in) {
  for (const View* p = in ? in->parent() : nullptr; p; p = p->parent())
    if (p->asFloatHolder()) {
      auto* h = static_cast<FloatHolder*>(const_cast<View*>(p));
      if (h->window() && h->window()->floating.main) h->window()->floating.rects = h->collect();
      return;
    }
}

float FloatHolder::place(View* main) {
  Window* w = window();
  if (!w) return 0;
  std::vector<SkRect> rects = collect();
  const float end = hidden() ? 0 : clear(), s = winScale();
  if (rects != w->floating.rects) invalidate();
  w->floating.main = main;
  w->floating.rects = std::move(rects);
  w->floating.changed = [this](float area) {
    if (!texturesOn) return;
    fStale = true;
    float whole = 0;
    for (const SkRect& r : window()->floating.rects) whole += r.width() * r.height();
    wakeAt(std::max(now(), fTaken + (area < whole * 0.02f ? 0.5 : 0.05)));
  };
  if (all().isEmpty()) { fSmall.reset(); fSoft.reset(); fPic.reset(); }
  fStale = true;
  return main ? end * s : 0;
}

void FloatHolder::wake(double) { if (const SkRect r = all(); fStale && !r.isEmpty()) invalidate(r); }

void FloatHolder::covers(std::vector<SkRRect>& out) const {
  const SkRect at = winRect();
  const float s = winScale(), end = clear();
  auto to = [&](const SkRect& r) { return SkRect::MakeXYWH(at.left() + r.left() * s, at.top() + r.top() * s, r.width() * s, r.height() * s); };
  for (const Panel& p : fPanels) out.push_back(SkRRect::MakeRectXY(to(p.r), p.radius * s, p.radius * s));
  for (const SkRect& r : fExtras) out.push_back(SkRRect::MakeRect(to(r)));
  if (end < bounds().height()) out.push_back(SkRRect::MakeRect(to(SkRect::MakeLTRB(0, end, bounds().width(), bounds().height()))));
}

// what this frame has painted so far under the panels, small and soft
void FloatHolder::take(SkCanvas* c) {
  SkSurface* from = c->getSurface();
  if (!from) { fPic.reset(); return; }
  const SkMatrix m = c->getLocalToDeviceAs3x3();
  SkIRect px;
  if (!px.intersect(m.mapRect(all()).roundOut(), SkIRect::MakeWH(from->width(), from->height()))) return;
  sk_sp<SkImage> now0 = from->makeImageSnapshot(px);
  if (!now0) return;
  const float k = std::max(0.1f, m.getScaleX());
  const SkISize sz{std::max(1, (int)std::ceil(px.width() / k / kDown)), std::max(1, (int)std::ceil(px.height() / k / kDown))};
  if (!fSmall || fSmall->width() != sz.width() || fSmall->height() != sz.height()) {
    const SkImageInfo ii = SkImageInfo::MakeN32Premul(sz, c->imageInfo().refColorSpace());
    fSmall = c->makeSurface(ii);
    fSoft = c->makeSurface(ii);
  }
  if (!fSmall || !fSoft) { fPic.reset(); return; }
  SkPaint copy;
  copy.setBlendMode(SkBlendMode::kSrc);
  const SkRect to = SkRect::Make(sz);
  fSmall->getCanvas()->drawImageRect(now0, to, SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear), &copy);
  copy.setImageFilter(SkImageFilters::Blur(kBlur / kDown, kBlur / kDown, SkTileMode::kClamp, nullptr, to));
  fPic.reset();  // or the surface keeps the old picture and copies itself
  fSoft->getCanvas()->drawImage(fSmall->makeImageSnapshot(), 0, 0, SkSamplingOptions(), &copy);
  fPic = fSoft->makeImageSnapshot();
  SkMatrix back;
  if (m.invert(&back)) fPicAt = back.mapRect(SkRect::Make(px));
  fStale = false;
  fTaken = now();
  ++pictures;
}

void FloatHolder::paint(SkCanvas* c, const Ctx& x) {
  const float end = clear();
  const SkRect b = bounds();
  if (end < b.height()) c->drawRect(SkRect::MakeLTRB(0, end, b.width(), b.height()), fillOf(pageC(0xff121417)));
  if (fPanels.empty()) return;
  if (const SkRect g = all(); !texturesOn || g.isEmpty()) fPic.reset();
  // only a frame that has painted everything under the panels can be their picture
  else if ((fStale || !fPic || window()->drawingAll()) && c->getLocalClipBounds().makeOutset(0.5f, 0.5f).contains(g)) take(c);
  for (const Panel& p : fPanels) {
    if (!p.color) continue;
    const SkRRect rr = SkRRect::MakeRectXY(p.r, p.radius, p.radius);
    if (!fPic || p.tint >= 1) { c->drawRRect(rr, fillOf(p.color)); continue; }
    c->save();
    c->clipRRect(rr, true);
    c->drawImageRect(fPic, fPicAt, SkSamplingOptions(SkFilterMode::kLinear), nullptr);
    c->drawRect(p.r, fillOf(withAlpha(p.color, p.tint)));
    c->restore();
  }
}

}  // namespace fn::ui
