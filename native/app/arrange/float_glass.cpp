#include "arrange/float_glass.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

#include "core/ui/materials.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkImageFilters.h"
#include "include/effects/SkRuntimeEffect.h"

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

// Frosted glass (Ilja, 23 Dec 2026: the transport bar must look like actual frosted glass, with diffraction).
// Real frosted glass is a pane with one ground side: every grain of the rough side is a tiny lens that throws the light
// from behind a little its own way. That is what makes it milky, and it is why the grain shows the colours behind it
// instead of lying on top as a printed pattern. Glass also bends blue more than red, so each grain and the pane's
// bevelled rim split what is behind them into faint colour fringes. The shader does just that with the kept soft picture:
// - a grain normal (two sizes of smooth noise, in points, so it stands still and is the same in a part and in a whole
//   frame) moves the place where the picture is read, a few points; the picture is read three times, red a little
//   nearer and blue a little further (dispersion);
// - within `kBevel` points of the rim the pane curves: the picture is pulled in from inside along the rim's normal, with
//   the same split, and the rim catches a hairline of light with a faint spectrum in it;
// - then the pane's own body: the tint, a little milk, a grain of light per device pixel.
// Cost: three reads of the small picture and two of the grain tile per pixel of the bar, no noise worked out per pixel,
// and only for the pixels a frame paints anyway.
constexpr float kBevel = 9;
const char* kFrostSkSL = R"(
uniform shader pic;
uniform shader grain;  // the ground side, made once: r, g = which way a grain throws the light, b = a grain's own glint
uniform float4 box;    // the pane: left, top, right, bottom
uniform float rad;
uniform half4 tint;    // rgb, a = how much of it
uniform float px;      // one device pixel in points
uniform float bevel;
float sd(float2 p) {
  float2 q = abs(p - (box.xy + box.zw) * 0.5) - (box.zw - box.xy) * 0.5 + rad;
  return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - rad;
}
half4 main(float2 p) {
  float d = sd(p);
  float2 n = float2(sd(p + float2(0.5, 0)) - sd(p - float2(0.5, 0)), sd(p + float2(0, 0.5)) - sd(p - float2(0, 0.5)));
  n = n / max(length(n), 1e-4);
  float edge = smoothstep(-bevel, 0.0, d);
  edge *= edge;
  half4 gr = grain.eval(p * 2.0);                            // two texels a point
  float2 g = (float2(gr.rg) - 0.5) * 1.8;                    // fine grain and a slower waviness
  float2 o = g * 9.0 - n * edge * 12.0;
  half3 c = half3(pic.eval(p + o * 0.70).r, pic.eval(p + o).g, pic.eval(p + o * 1.36).b);
  c = mix(c, tint.rgb, tint.a);
  c += half3(0.030, 0.032, 0.036);                           // milk
  c += (grain.eval(floor(p / px) + 0.5).b - 0.5) * 0.030;         // sparkle of single grains
  c += half(g.x) * 0.022;
  float h = fract(p.x / 140.0 + p.y / 50.0 + g.y * 0.08);  // the rim splits the light: a faint spectrum along it
  half3 spec = half3(clamp(abs(fract(h + float3(0.0, 0.667, 0.333)) * 6.0 - 3.0) - 1.0, 0.0, 1.0));
  float rim = smoothstep(-1.6, -0.2, d);
  c += spec * half(0.040 * edge + 0.075 * rim) + half(0.10 * rim * max(0.0, -n.y) + 0.035 * edge * max(0.0, -n.y));
  c -= half(0.05 * edge * max(0.0, n.y));
  return half4(clamp(c, 0.0, 1.0), 1.0);
}
)";
// the ground side as a tile that repeats every 120 points without a seam: smooth noise on a grid of 1.5 and of 5 points
sk_sp<SkShader> grainTile() {
  static sk_sp<SkImage> img = [] {
    constexpr int N = 240;
    auto h = [](int x, int y, uint32_t k) {
      uint32_t v = (uint32_t)x * 0x9E3779B1u ^ (uint32_t)y * 0x85EBCA77u ^ k * 0xC2B2AE3Du;
      v ^= v >> 15; v *= 0x2C1B3C6Du; v ^= v >> 12; v *= 0x297A2D39u; v ^= v >> 15;
      return (float)(v & 0xffff) / 65535.f;
    };
    auto vn = [&](int x, int y, int cell, uint32_t k) {
      const int n = N / cell, ix = x / cell, iy = y / cell;
      float fx = (float)(x % cell) / cell, fy = (float)(y % cell) / cell;
      fx = fx * fx * (3 - 2 * fx);
      fy = fy * fy * (3 - 2 * fy);
      auto at = [&](int i, int j) { return h(i % n, j % n, k); };
      const float a = at(ix, iy) + (at(ix + 1, iy) - at(ix, iy)) * fx, b = at(ix, iy + 1) + (at(ix + 1, iy + 1) - at(ix, iy + 1)) * fx;
      return a + (b - a) * fy - 0.5f;
    };
    SkBitmap bm;
    bm.allocPixels(SkImageInfo::Make(N, N, kRGBA_8888_SkColorType, kOpaque_SkAlphaType));
    for (int y = 0; y < N; ++y) {
      uint32_t* row = bm.getAddr32(0, y);
      for (int x = 0; x < N; ++x) {
        auto to8 = [](float v) { return (uint32_t)std::clamp((int)std::lround((v / 1.8f + 0.5f) * 255), 0, 255); };
        const uint32_t r = to8(vn(x, y, 3, 1) + vn(x, y, 10, 2) * 0.8f), g = to8(vn(x, y, 3, 3) + vn(x, y, 10, 4) * 0.8f);
        row[x] = r | g << 8 | (uint32_t)(h(x, y, 5) * 255) << 16 | 0xff000000u;
      }
    }
    bm.setImmutable();
    return bm.asImage();
  }();
  return img ? img->makeRawShader(SkTileMode::kRepeat, SkTileMode::kRepeat, SkSamplingOptions(SkFilterMode::kLinear)) : nullptr;
}
SkRuntimeEffect* frostEffect() {
  static sk_sp<SkRuntimeEffect> e = [] {
    auto r = SkRuntimeEffect::MakeForShader(SkString(kFrostSkSL));
    if (!r.effect) std::fprintf(stderr, "frost shader: %s\n", r.errorText.c_str());
    return r.effect;
  }();
  return e.get();
}
}  // namespace

bool FloatHolder::frostOn = true;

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
    if (SkRuntimeEffect* fx = p.frost && frostOn ? frostEffect() : nullptr) {
      const SkMatrix at = SkMatrix::RectToRect(SkRect::Make(fPic->bounds()), fPicAt);
      const SkColor4f t = SkColor4f::FromColor(p.color);
      SkRuntimeShaderBuilder sb(sk_ref_sp(fx));
      sb.child("pic") = fPic->makeShader(SkTileMode::kClamp, SkTileMode::kClamp, SkSamplingOptions(SkFilterMode::kLinear), &at);
      sb.child("grain") = grainTile();
      sb.uniform("box") = SkV4{p.r.left(), p.r.top(), p.r.right(), p.r.bottom()};
      sb.uniform("rad") = p.radius;
      sb.uniform("tint") = SkV4{t.fR, t.fG, t.fB, p.tint};
      sb.uniform("px") = 1 / std::max(0.1f, c->getLocalToDeviceAs3x3().getScaleX());
      sb.uniform("bevel") = std::min(kBevel, p.r.height() * 0.3f);
      SkPaint glass;
      glass.setAntiAlias(true);
      glass.setShader(sb.makeShader());
      c->drawRRect(rr, glass);
      continue;
    }
    c->save();
    c->clipRRect(rr, true);
    c->drawImageRect(fPic, fPicAt, SkSamplingOptions(SkFilterMode::kLinear), nullptr);
    c->drawRect(p.r, fillOf(withAlpha(p.color, p.tint)));
    c->restore();
  }
}

}  // namespace fn::ui
