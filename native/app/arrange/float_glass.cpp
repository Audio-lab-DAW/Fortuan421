#include "arrange/float_glass.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

#include "core/ui/materials.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkBlurTypes.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"
#include "include/core/SkMaskFilter.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkImageFilters.h"
#include "include/effects/SkRuntimeEffect.h"

namespace fn::ui {
namespace {
constexpr float kDown = 4;    // the picture's size: one pixel for this many of the window's points (8 was too soft for Ilja)
constexpr float kBlur = 8;    // points: soft, but what is behind keeps its shapes (Ilja, 23 Dec: "a little bit more sharper"; at 6 the levels behind the devices panel get too clear)
constexpr float kReach = 24;  // how far outside a panel the picture is read
SkPaint fillOf(SkColor col) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(col);
  return p;
}

// Frosted glass (Ilja, 23 Dec 2026: the transport bar must look like actual frosted glass; no rainbow, one must see
// through it, and it must not look like dirty glass). Etched glass is a clear pane with one matt side: every grain of that
// side is a tiny lens that throws the light from behind a little its own way. The grains are far smaller than anything
// one looks at and perfectly even, which is the whole look: a clean soft picture behind an even, very fine grain.
// The shader does just that with the kept soft picture, in one read of it:
// - a grain normal, one value a device pixel and even everywhere (grainTile), moves the place where the picture is read
//   by a few points: what is behind is scattered, never coloured;
// - within `kBevel` points of the rim the pane curves and pulls the picture in from inside along the rim's normal;
// - then the pane's own body: a thin tint so that the bar's texts stay readable, an even veil of scattered light (which
//   shows the pane on a dark, empty song too), the matt surface's own fine light, a white hairline on the upper rim.
// No colour is split anywhere, and nothing in it is slower than a few pixels (no patches, no waviness).
// Cost: one read of the small picture and one of the grain tile per pixel of the bar, no noise worked out per pixel,
// and only for the pixels a frame paints anyway.
constexpr float kBevel = 9;
const char* kFrostSkSL = R"(
uniform shader pic;
uniform shader grain;  // the etched side, made once: r, g = which way a grain throws the light, b = its own light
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
  half4 gr = grain.eval(p / px);                             // one texel a device pixel: as fine as the screen shows
  float2 g = (float2(gr.rg) - 0.5) * 21.0;                   // points; even everywhere, no patches
  half3 c = pic.eval(p + g - n * edge * 10.0).rgb;           // scattered by the grain, bent by the curved rim
  c = mix(c, tint.rgb, tint.a);
  c += (half3(0.93, 0.96, 1.0) - c) * 0.085;                 // scattered light: an even, cool white veil
  c += (gr.b - 0.5) * 0.050;                                 // the matt surface itself
  float up = max(0.0, -n.y);
  c += half(0.16 * smoothstep(-1.4, -0.2, d) * (0.35 + 0.65 * up) + 0.045 * edge * up);  // the rim's hairline of light
  c -= half(0.05 * edge * max(0.0, n.y));
  return half4(clamp(c, 0.0, 1.0), 1.0);
}
)";
// The etched side as a tile of 256 device pixels that repeats without a seam. Ilja (23 Dec 2026) found the first grain
// (smooth noise in two sizes, uneven milk) "dirty glass": anything slower than a few pixels reads as smudges. Etched
// glass is perfectly even, so this is noise with everything slow taken out (white noise minus its own soft copy, "blue"
// noise): no patch is lighter or throws further than the next, and the repeat cannot be seen.
sk_sp<SkShader> grainTile() {
  static sk_sp<SkImage> img = [] {
    constexpr int N = 256;
    auto h = [](int x, int y, uint32_t k) {
      uint32_t v = (uint32_t)x * 0x9E3779B1u ^ (uint32_t)y * 0x85EBCA77u ^ k * 0xC2B2AE3Du;
      v ^= v >> 15; v *= 0x2C1B3C6Du; v ^= v >> 12; v *= 0x297A2D39u; v ^= v >> 15;
      return (float)(v & 0xffff) / 65535.f;
    };
    static const float kW[5] = {0.06136f, 0.24477f, 0.38774f, 0.24477f, 0.06136f};  // a soft copy, sigma 1 pixel
    auto fine = [&](int x, int y, uint32_t k) {
      float lo = 0;
      for (int j = -2; j <= 2; ++j) for (int i = -2; i <= 2; ++i) lo += kW[i + 2] * kW[j + 2] * h((x + i + N) % N, (y + j + N) % N, k);
      return h(x, y, k) - lo;  // about -0.75 .. 0.75
    };
    SkBitmap bm;
    bm.allocPixels(SkImageInfo::Make(N, N, kRGBA_8888_SkColorType, kOpaque_SkAlphaType));
    for (int y = 0; y < N; ++y) {
      uint32_t* row = bm.getAddr32(0, y);
      for (int x = 0; x < N; ++x) {
        auto to8 = [](float v) { return (uint32_t)std::clamp((int)std::lround((v * 0.6f + 0.5f) * 255), 0, 255); };
        row[x] = to8(fine(x, y, 1)) | to8(fine(x, y, 2)) << 8 | to8(fine(x, y, 3)) << 16 | 0xff000000u;
      }
    }
    bm.setImmutable();
    return bm.asImage();
  }();
  return img ? img->makeRawShader(SkTileMode::kRepeat, SkTileMode::kRepeat, SkSamplingOptions(SkFilterMode::kNearest)) : nullptr;
}
// The shadow under a floating device (Ilja, 23 Dec 2026: the devices must stand out from what is behind them; then: the glow
// softer, wider and much fainter, the shadow closer, "a better shadow instead of just a black spread"). Three layers, as
// light from above gives them: a fine dark line where the card nearly touches what is under it, the shadow itself, close
// and a little downwards, and a wide, faint dimming all around. They are blurred once, into one small picture with nine
// parts; a card of any size only stretches its middle, and what lies under the card itself is left out. So it costs one
// picture per card, and only when the place around a card is painted anyway.
constexpr float kShade = 32;  // how far it reaches
constexpr int kShadeSide = 2 * ((int)kShade + 24) + 1;
sk_sp<SkImage> shadeOf(bool light) {
  static sk_sp<SkImage> kept[2];
  sk_sp<SkImage>& img = kept[light];
  if (img) return img;
  SkBitmap bm;
  bm.allocPixels(SkImageInfo::MakeN32Premul(kShadeSide, kShadeSide));
  bm.eraseColor(SK_ColorTRANSPARENT);
  SkCanvas c(bm);
  const SkRRect card = SkRRect::MakeRectXY(SkRect::MakeWH(kShadeSide, kShadeSide).makeInset(kShade, kShade), 10, 10);
  auto soft = [&](float sigma, float down, float alpha) {
    SkPaint p = fillOf(SkColorSetARGB((int)std::lround(255 * alpha), 0, 0, 0));
    p.setMaskFilter(SkMaskFilter::MakeBlur(kNormal_SkBlurStyle, sigma));
    c.drawRRect(card.makeOffset(0, down), p);
  };
  const float k = light ? 0.45f : 1;
  soft(11, 1, 0.24f * k);     // the dimming around it
  soft(3.2f, 2.5f, 0.5f * k);  // the shadow
  soft(0.9f, 0.8f, 0.4f * k);  // where it nearly touches
  bm.setImmutable();
  return img = bm.asImage();
}
void drawShade(SkCanvas* c, SkRect r, float windowW, bool light) {
  if (r.left() < 1) r.fLeft -= 60;  // a card that is cut off by the window's edge goes on behind it
  if (r.right() > windowW - 1) r.fRight += 60;
  static const int at[2] = {kShadeSide / 2, kShadeSide / 2 + 1};
  static const SkCanvas::Lattice::RectType kinds[9] = {SkCanvas::Lattice::kDefault, SkCanvas::Lattice::kDefault, SkCanvas::Lattice::kDefault,
                                                       SkCanvas::Lattice::kDefault, SkCanvas::Lattice::kTransparent, SkCanvas::Lattice::kDefault,
                                                       SkCanvas::Lattice::kDefault, SkCanvas::Lattice::kDefault, SkCanvas::Lattice::kDefault};
  const SkCanvas::Lattice nine{at, at, kinds, 2, 2, nullptr, nullptr};
  c->drawImageLattice(shadeOf(light).get(), nine, r.makeOutset(kShade, kShade), SkFilterMode::kLinear, nullptr);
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
  r.outset(kReach, kReach);
  r.fBottom = std::min(r.fBottom, clear());
  const Window* w = window();
  const SkPoint a = toLocal({0, 0}), z = w ? toLocal({w->size().width(), w->size().height()}) : a;
  return r.intersect(SkRect::MakeLTRB(a.x(), a.y(), z.x(), z.y())) ? r : SkRect::MakeEmpty();
}

SkRect FloatHolder::shades() const {
  SkRect r = SkRect::MakeEmpty();
  for (const Panel& p : fPanels) if (p.shade) r.join(p.r.makeOutset(kShade, kShade));
  return r;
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
      if (h->window() && h->window()->floating.main) {
        SkRect r = h->shades();
        h->window()->floating.rects = h->collect();
        r.join(h->shades());
        if (!r.isEmpty()) h->invalidate(r);  // the shadows reach further than the row that moved
      }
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
  for (const Panel& p : fPanels) if (p.shade && !c->quickReject(p.r.makeOutset(kShade, kShade))) drawShade(c, p.r, b.width(), x.th.light);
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
