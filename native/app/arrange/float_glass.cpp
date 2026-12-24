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
// - then the pane's own body: a black see-through tint (Ilja, 23 Dec 2026: black instead of the white veil of scattered
//   light it had first) and the matt surface's own fine light. The white hairline on the upper rim is gone from the
//   transport bar (Ilja, 23 Dec 2026: "I don't like the white outline around it"): its islands end in a dark edge and a
//   soft shadow (Panel::shade), which show the pane on a dark, empty song. Panel::rim brings the hairline back.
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
uniform float throwBy; // how far a grain throws the light, points
uniform float vivid;   // saturation of the picture
uniform float rim;     // the white hairline on the upper rim: 1 = as the first glass had it, 0 = none
half4 main(float2 p) {
  float2 s = p - (box.xy + box.zw) * 0.5;
  float2 q = abs(s) - (box.zw - box.xy) * 0.5 + rad;
  float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - rad;  // how far outside the pane (below 0: inside)
  float2 n = q.x > 0.0 && q.y > 0.0 ? normalize(q) : (q.x > q.y ? float2(1, 0) : float2(0, 1));  // the rim's normal
  n *= sign(s);
  float edge = smoothstep(-bevel, 0.0, d);
  edge *= edge;
  half4 gr = grain.eval(p / px);                             // one texel a device pixel: as fine as the screen shows
  float2 g = (float2(gr.rg) - 0.5) * throwBy;                  // points; even everywhere, no patches
  half3 c = pic.eval(p + g - n * edge * 10.0).rgb;           // scattered by the grain, bent by the curved rim
  c = mix(half3(dot(c, half3(0.299, 0.587, 0.114))), c, half(vivid));
  c = mix(c, tint.rgb, tint.a);
  c += (gr.b - 0.5) * 0.034;                                 // the matt surface itself; no white veil (Ilja: a black tint)
  float up = max(0.0, -n.y);
  c += half(rim * (0.16 * smoothstep(-1.4, -0.2, d) * (0.35 + 0.65 * up) + 0.045 * edge * up));  // the rim's hairline of light
  c -= half(0.05 * edge * max(0.0, n.y));
  c *= half(1.0 - (1.0 - rim) * 0.5 * smoothstep(-1.3, -0.1, d));  // no outline: the pane only gets darker at its very edge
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
// The shadow under a floating device (Ilja, 23 Dec 2026: the devices must stand out from what is behind them; the dark glow
// faint, soft and wide; the shadow close, rather sharp, and at an angle, as if the light came from the top left). Three
// layers: a fine dark line where the card nearly touches what is under it, the shadow itself, close, to the right and
// downwards, and a wide, faint dimming all around. They are blurred once, into one small picture with nine parts; a card of
// any size only stretches its middle, and what lies under the card itself is left out. So it costs one picture per card,
// and only when the place around a card is painted anyway.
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
  auto soft = [&](float sigma, float off, float alpha) {
    SkPaint p = fillOf(SkColorSetARGB((int)std::lround(255 * alpha), 0, 0, 0));
    p.setMaskFilter(SkMaskFilter::MakeBlur(kNormal_SkBlurStyle, sigma));
    c.drawRRect(card.makeOffset(off, off), p);
  };
  const float k = light ? 0.45f : 1;
  soft(10, 2, 0.15f * k);      // the dimming around it
  soft(1.8f, 3.5f, 0.42f * k);  // the shadow
  soft(0.7f, 0.7f, 0.3f * k);  // where it nearly touches
  bm.setImmutable();
  return img = bm.asImage();
}
void drawShade(SkCanvas* c, const SkRect& r, bool light);
void drawShade(SkCanvas* c, SkRect r, float windowW, bool light) {
  if (r.left() < 1) r.fLeft -= 60;  // a card that is cut off by the window's edge goes on behind it
  if (r.right() > windowW - 1) r.fRight += 60;
  drawShade(c, r, light);
}
void drawShade(SkCanvas* c, const SkRect& r, bool light) {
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
SkPaint frostPaint(SkCanvas* c, SkRuntimeEffect* fx, const sk_sp<SkImage>& pic, const SkRect& picAt, const SkRect& r, float radius, SkColor color, float tint, float rim, float bevel, float throwBy, float vivid) {
  const SkMatrix at = SkMatrix::RectToRect(SkRect::Make(pic->bounds()), picAt);
  const SkColor4f t = SkColor4f::FromColor(color);
  SkRuntimeShaderBuilder sb(sk_ref_sp(fx));
  sb.child("pic") = pic->makeShader(SkTileMode::kClamp, SkTileMode::kClamp, SkSamplingOptions(SkFilterMode::kLinear), &at);
  sb.child("grain") = grainTile();
  sb.uniform("box") = SkV4{r.left(), r.top(), r.right(), r.bottom()};
  sb.uniform("rad") = radius;
  sb.uniform("tint") = SkV4{t.fR, t.fG, t.fB, tint};
  sb.uniform("px") = 1 / std::max(0.1f, c->getLocalToDeviceAs3x3().getScaleX());
  sb.uniform("bevel") = bevel;
  sb.uniform("rim") = rim;
  sb.uniform("throwBy") = throwBy;
  sb.uniform("vivid") = vivid;
  SkPaint glass;
  glass.setAntiAlias(true);
  glass.setShader(sb.makeShader());
  return glass;
}
}  // namespace

void drawFrost(SkCanvas* c, const sk_sp<SkImage>& pic, const SkRect& picAt, const SkRect& r, float radius, SkColor color, float tint, float rim, float vivid) {
  const SkRRect rr = SkRRect::MakeRectXY(r, radius, radius);
  SkRuntimeEffect* fx = pic ? frostEffect() : nullptr;
  c->drawRRect(rr, fx ? frostPaint(c, fx, pic, picAt, r, radius, color, tint, rim, kBevel, 5, vivid) : fillOf(color));
}

void drawPaneShade(SkCanvas* c, const SkRect& r, bool light) { drawShade(c, r, light); }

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
  // The flat look: solid panes. With none left to see through, all() is empty, so no picture of what is behind is taken
  // or kept and nothing behind a pane asks for a new one. A pane a part paints itself (color 0) keeps its own corners.
  if (const Window* w = window(); w && w->theme().flat)
    for (Panel& p : fPanels) {
      p.tint = 1;
      p.frost = p.shade = false;
      p.rim = 0;
      if (!p.color) continue;
      p.color = w->theme().panel;
      p.line = w->theme().line;
      p.radius = std::min(p.radius, w->theme().radiusL);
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
    if (!texturesOn || all().isEmpty()) return;  // no pane to see through (the flat look): what changes behind them asks for nothing
    fStale = true;
    float whole = 0;
    for (const SkRect& r : window()->floating.rects) whole += r.width() * r.height();
    // A scroll behind the glass is followed in every frame (up to about 60 a second), a playhead or a level 20 times a
    // second. It was 20 and 2, and a note of a change only asked for a wake, which came a frame late: with the
    // see-through glass of 23 Dec that showed as standing frames and jumps, Ilja's "flicker". The change is known before
    // this frame is painted, so the panels go into this very frame when their time has come.
    const double hz = std::clamp(window()->host().displayHz(), 30.0, 480.0);
    const double due = fTaken + (area < whole * 0.02f ? 0.05 : 0.014);
    if (area >= whole * 0.02f && now() + 1 / hz >= due) window()->renewGlass(); else wakeAt(std::max(now(), due));
  };
  w->floating.glass = this;
  w->floating.kept = fKeeps;
  w->floating.reads = [this](const SkMatrix& m) { return reads(m); };
  w->floating.take = [this](SkCanvas* c, sk_sp<SkImage> behind, const SkIRect& px, const SkMatrix& m) { take(c, std::move(behind), px, m); };
  w->floating.panes = [this] {
    const SkRect at = winRect();
    const float k = winScale();
    std::vector<SkRect> out;
    for (const Panel& p : fPanels) if (p.tint < 1) out.push_back(SkRect::MakeXYWH(at.left() + p.r.left() * k, at.top() + p.r.top() * k, p.r.width() * k, p.r.height() * k));
    return out;
  };
  if (all().isEmpty()) { fSoft = {}; fPic.reset(); }
  fStale = true;
  return main ? end * s : 0;
}

void FloatHolder::wake(double) { if (const SkRect r = all(); fStale && !r.isEmpty()) window()->renewGlass(); }

void FloatHolder::covers(std::vector<SkRRect>& out) const {
  const SkRect at = winRect();
  const float s = winScale(), end = clear();
  auto to = [&](const SkRect& r) { return SkRect::MakeXYWH(at.left() + r.left() * s, at.top() + r.top() * s, r.width() * s, r.height() * s); };
  for (const Panel& p : fPanels) out.push_back(SkRRect::MakeRectXY(to(p.r), p.radius * s, p.radius * s));
  for (const SkRect& r : fExtras) out.push_back(SkRRect::MakeRect(to(r)));
  if (end < bounds().height()) out.push_back(SkRRect::MakeRect(to(SkRect::MakeLTRB(0, end, bounds().width(), bounds().height()))));
}

// what this frame has painted so far under the panels, small and soft
sk_sp<SkImage> SoftPicture::take(SkCanvas* c, sk_sp<SkImage> now0, SkISize px, float k, float down, float blur) {
  const SkISize sz{std::max(1, (int)std::ceil(px.width() / k / down)), std::max(1, (int)std::ceil(px.height() / k / down))};
  if (!fSmall || fSmall->width() != sz.width() || fSmall->height() != sz.height()) {
    const SkImageInfo ii = SkImageInfo::MakeN32Premul(sz, c->imageInfo().refColorSpace());
    fSmall = c->makeSurface(ii);
    fSoft = c->makeSurface(ii);
  }
  if (!fSmall || !fSoft) { return nullptr; }
  SkPaint copy;
  copy.setBlendMode(SkBlendMode::kSrc);
  const SkRect to = SkRect::Make(sz);
  // Shrunk by halves, each an average of four pixels, down to the small picture. One step from full size (as it was)
  // reads only a few of the pixels, so a thin line, a note or a grid line came and went as it moved: the glass flickered
  // (Ilja, 23 Dec 2026). The halves are small surfaces kept between pictures.
  sk_sp<SkImage> img = now0;
  SkISize cur = px;
  const SkSamplingOptions lin(SkFilterMode::kLinear);
  for (size_t i = 0; cur.width() >= sz.width() * 2 && cur.height() >= sz.height() * 2 && i < 6; ++i) {
    const SkISize half{(cur.width() + 1) / 2, (cur.height() + 1) / 2};
    if (half.width() <= sz.width() && half.height() <= sz.height()) break;
    if (fHalf.size() <= i) fHalf.emplace_back();
    if (!fHalf[i] || fHalf[i]->width() != half.width() || fHalf[i]->height() != half.height()) fHalf[i] = c->makeSurface(SkImageInfo::MakeN32Premul(half, c->imageInfo().refColorSpace()));
    if (!fHalf[i]) break;
    fHalf[i]->getCanvas()->drawImageRect(img, SkRect::MakeWH(cur.width() * 0.5f, cur.height() * 0.5f), lin, &copy);
    img = fHalf[i]->makeImageSnapshot();
    cur = half;
  }
  fSmall->getCanvas()->drawImageRect(img, SkRect::Make(SkIRect::MakeSize(cur)), to, lin, &copy, SkCanvas::kFast_SrcRectConstraint);
  img.reset();
  copy.setImageFilter(SkImageFilters::Blur(blur / down, blur / down, SkTileMode::kClamp, nullptr, to));
  fSoft->getCanvas()->drawImage(fSmall->makeImageSnapshot(), 0, 0, SkSamplingOptions(), &copy);
  return fSoft->makeImageSnapshot();
}

SkIRect FloatHolder::reads(const SkMatrix& m) const {
  const SkRect r = all();
  return r.isEmpty() ? SkIRect::MakeEmpty() : m.mapRect(r).roundOut();
}

void FloatHolder::take(SkCanvas* c, sk_sp<SkImage> now0, const SkIRect& px, const SkMatrix& m) {
  if (!now0) { fPic.reset(); return; }
  fPic.reset();  // or the surface keeps the old picture and copies itself
  fPic = fSoft.take(c, std::move(now0), px.size(), std::max(0.1f, m.getScaleX()), kDown, kBlur);
  if (!fPic) return;
  SkMatrix back;
  if (m.invert(&back)) fPicAt = back.mapRect(SkRect::Make(px));
  fStale = false;
  fTaken = now();
  ++pictures;
}

// The parts of a pane one can see, device pixels: solid button groups and read-outs (View::card) stand in one row on the
// bar and cover more than half of it, so the glass is worked out above, below and between them only.
std::vector<SkIRect> FloatHolder::seen(const Panel& p, const SkMatrix& m) const {
  const SkIRect all = m.mapRect(p.r).roundOut();
  const Window* w = window();
  if (!fKeeps || !w || !Window::glassApart) return {all};
  std::vector<SkIRect> solid;
  for (auto& k : fKeeps->children()) {
    if (k->hidden() || k->card <= 0 || k->alpha < 1) continue;
    const SkRect r = k->winRect();
    const SkPoint a = toLocal({r.left(), r.top()}), b = toLocal({r.right(), r.bottom()});
    const SkRect q = SkRect::MakeLTRB(a.x(), a.y(), b.x(), b.y());
    const float in = k->card * 0.3f + 0.5f;  // inside its round corners
    const SkIRect d = m.mapRect(q.makeInset(in, in)).roundIn();
    if (!d.isEmpty() && all.contains(d)) solid.push_back(d);
  }
  if (solid.empty()) return {all};
  int top = all.top(), bottom = all.bottom();
  for (const SkIRect& s : solid) { top = std::max(top, s.top()); bottom = std::min(bottom, s.bottom()); }
  if (bottom <= top) return {all};
  std::sort(solid.begin(), solid.end(), [](const SkIRect& a, const SkIRect& b) { return a.left() < b.left(); });
  std::vector<SkIRect> out{SkIRect::MakeLTRB(all.left(), all.top(), all.right(), top), SkIRect::MakeLTRB(all.left(), bottom, all.right(), all.bottom())};
  int x = all.left();
  for (const SkIRect& s : solid) {
    if (s.left() > x) out.push_back(SkIRect::MakeLTRB(x, top, s.left(), bottom));
    x = std::max(x, s.right());
  }
  if (x < all.right()) out.push_back(SkIRect::MakeLTRB(x, top, all.right(), bottom));
  return out;
}

void FloatHolder::paint(SkCanvas* c, const Ctx& x) {
  const float end = clear();
  const SkRect b = bounds();
  if (end < b.height()) c->drawRect(SkRect::MakeLTRB(0, end, b.width(), b.height()), fillOf(pageC(0xff121417)));
  if (fPanels.empty()) return;
  if (const SkRect g = all(); !texturesOn || g.isEmpty()) fPic.reset();
  // only a frame that has painted everything under the panels can be their picture
  else if (!window()->paintingAside() && (fStale || !fPic || window()->drawingAll()) && c->getLocalClipBounds().makeOutset(0.5f, 0.5f).contains(g)) {
    SkSurface* from = c->getSurface();
    const SkMatrix m = c->getLocalToDeviceAs3x3();
    SkIRect px = reads(m);
    if (!from) fPic.reset();
    else if (px.intersect(SkIRect::MakeWH(from->width(), from->height()))) take(c, from->makeImageSnapshot(px), px, m);
  }
  for (const Panel& p : fPanels) if (p.shade && !c->quickReject(p.r.makeOutset(kShade, kShade))) drawShade(c, p.r, b.width(), x.th.light);
  for (const Panel& p : fPanels) {
    if (!p.color) continue;
    const SkRRect rr = SkRRect::MakeRectXY(p.r, p.radius, p.radius);
    if (!fPic || p.tint >= 1) {
      c->drawRRect(rr, fillOf(p.color));
      if (p.line) {  // one thin line just inside the edge
        SkPaint edge = fillOf(p.line);
        edge.setStyle(SkPaint::kStroke_Style);
        edge.setStrokeWidth(1);
        c->drawRRect(SkRRect::MakeRectXY(p.r.makeInset(0.5f, 0.5f), p.radius, p.radius), edge);
      }
      continue;
    }
    if (SkRuntimeEffect* fx = p.frost && frostOn ? frostEffect() : nullptr) {
      const SkPaint glass = frostPaint(c, fx, fPic, fPicAt, p.r, p.radius, p.color, p.tint, p.rim, std::min(kBevel, p.r.height() * 0.3f), 21, 1);
      for (const SkIRect& r : seen(p, c->getLocalToDeviceAs3x3())) {
        c->save();
        const SkM44 m0 = c->getLocalToDevice();
        c->resetMatrix();
        c->clipIRect(r);
        c->setMatrix(m0);
        if (!c->isClipEmpty()) c->drawRRect(rr, glass);
        c->restore();
      }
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
