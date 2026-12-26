// See loop_hand.h.
#include "arrange/loop_hand.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "core/ui/anim.h"
#include "core/ui/view.h"
#include "include/core/SkPath.h"
#include "include/core/SkShader.h"
#include "include/effects/SkGradientShader.h"
#include "include/effects/SkRuntimeEffect.h"

namespace fn::ui {

LoopSpan loopSpan(const ArrangeScreen* A, double beat0, double ppb) {
  LoopSpan L;
  L.has = A->loopNow(L.on, L.a, L.b) && L.b > L.a;
  L.on = L.on && L.has;
  if (L.has) { L.x1 = float((L.a - beat0) * ppb); L.x2 = float((L.b - beat0) * ppb); }
  return L;
}

namespace {
struct LoopColour { const char* id; SkColor col, light, hi, ink; };  // light = on a light theme
constexpr LoopColour kColours[] = {
    {"yellow", 0xffd6a92e, 0xffd6a92e, 0xffecc95c, 0xff1d1604},  // colour: the loop's own, the same in every theme
    {"grey", 0xffc8c8cc, 0xff8a8a90, 0xffe0e0e4, 0xff161618},    // colour: the same
    {"blue", 0xff4c8dff, 0xff3f7ff0, 0xff82b0ff, 0xff06142e},    // colour: the same
};
const LoopColour* gColour = &kColours[0];

constexpr float kInLight = 1.18f, kInDark = 0.84f;  // a number beside the loop, on a light stripe and between two
constexpr float kFlag = 6, kBand = 0.20f, kFilled = 0.60f, kLines = 0.80f, kStripe = 5, kStripeA = 0.0125f, kOff = 0.45f;

// an upright line that stands inside the loop, sharp: at its start right of x, at its end left of it
SkRect endLine(const View* v, float x, int end, float width, float top, float bottom) {
  const float k = v->pixelScale(), w = std::max(1.f, std::round(width * k)) / k, at = LinePos::snap(v, x);
  return end == 1 ? SkRect::MakeLTRB(at, top, at + w, bottom) : SkRect::MakeLTRB(at - w, top, at, bottom);
}

// lays the colour over the band but never makes anything under it fainter: a light number stays light, on paper a dark one dark
constexpr char kFillSkSL[] = R"(
uniform float3 ink;
uniform float share;
uniform float paper;
half4 main(half4 g) {
  half3 m = mix(g.rgb, half3(ink), half(share));
  return half4(paper > 0.5 ? min(g.rgb, m) : max(g.rgb, m), g.a);
}
)";
SkRuntimeEffect* fillEffect() {
  static sk_sp<SkRuntimeEffect> e = [] {
    auto r = SkRuntimeEffect::MakeForColorFilter(SkString(kFillSkSL));
    if (!r.effect) std::fprintf(stderr, "loop: %s\n", r.errorText.c_str());
    return r.effect;
  }();
  return e.get();
}
}  // namespace

static const LoopColour& colourOf(const std::string& id) {
  for (const LoopColour& k : kColours) if (id == k.id) return k;
  return kColours[0];
}
void setLoopColour(const std::string& id) { gColour = &colourOf(id); }
SkColor loopColOf(const std::string& id) { const LoopColour& k = colourOf(id); return pageTheme().light ? k.light : k.col; }
SkColor loopCol() { return pageTheme().light ? gColour->light : gColour->col; }
SkColor loopHi(bool onDark) { return pageTheme().light && !onDark ? gColour->light : gColour->hi; }
SkColor loopInk() { return gColour->ink; }

bool LoopGlow::step(float dt, bool& changed) {
  bool busy = false;
  for (int i = 1; i <= 3; ++i) {
    const float to = at == i ? 1.f : 0.f;
    if (h[i] == to) continue;
    h[i] = Tween::instant ? to : to > h[i] ? std::min(to, h[i] + dt * 8) : std::max(to, h[i] - dt * 8);
    changed = true;
    busy = busy || h[i] != to;
  }
  return busy;
}

float loopLabelAt(const LoopSpan& L, const LoopGlow& g, double beat, float own) {
  if (!L.has) return own;
  if (std::fabs(beat - L.a) < 1e-6) return std::max(own, kFlag + 2);
  return std::fabs(beat - L.b) < 1e-6 ? own + g.h[2] * (kFlag - 1) : own;  // the second flag folds out there
}

void drawLoopHatch(SkCanvas* c, const Theme& th, float left, float right, float top, float height, double beat0, double ppb) {
  if (right <= left) return;
  const float wide = kStripe * 1.41421356f;  // at 45 degrees, measured along the ruler
  const double step = wide * 2, x0 = -beat0 * ppb;
  c->save();
  c->clipRect(SkRect::MakeLTRB(left, top, right, top + height));
  SkPath path;
  for (double g = x0 + std::floor((left - height - x0) / step) * step; g < right; g += step) {
    const float x = float(g);
    path.moveTo(x + height, top);
    path.lineTo(x + height + wide, top);
    path.lineTo(x + wide, top + height);
    path.lineTo(x, top + height);
    path.close();
  }
  SkPaint p;
  p.setColor4f(th.light ? SkColor4f{0, 0, 0, kStripeA} : SkColor4f{1, 1, 0.7f, kStripeA});  // on the cool grey of the bars, beside yellow, plain white
  // looked purple (Ilja, 26 Dec 2026): with less blue the stripe comes out as an even grey
  p.setAntiAlias(true);
  c->drawPath(path, p);
  c->restore();
}

SkPaint loopNumber(const LoopSpan& L, double beat, SkColor col, float top, float height, double beat0, double ppb) {
  SkPaint p = fillP(col);
  if (loopShare(L, beat) == 1) return p;
  const double step = kStripe * 1.41421356 * 2;  // the stripes of drawLoopHatch: x + y is the same along one of them
  const float x = float(std::fmod(-beat0 * ppb, step)) + height, d = float(step / 2);
  const SkPoint at[2] = {{x, top}, {x + d, top + d}};
  const float a = SkColorGetA(col) / 255.f;
  SkColor4f in = SkColor4f::FromColor(col), out = in;
  in.fA = std::min(1.f, a * kInLight);
  out.fA = a * kInDark;
  const SkColor4f ink[6] = {out, in, in, out, out, out};
  const float stop[6] = {0, 0.05f, 0.45f, 0.5f, 0.95f, 1};
  p.setColor(SK_ColorBLACK);
  p.setShader(SkGradientShader::MakeLinear(at, ink, SkColorSpace::MakeSRGB(), stop, 6, SkTileMode::kRepeat));
  return p;
}

void drawLoopBand(SkCanvas* c, const Theme& th, const View* v, const LoopSpan& L, float top, float bottom, const LoopGlow& g) {
  const float a = LinePos::snap(v, L.x1), b = std::max(a + 2, LinePos::snap(v, L.x2)), z = std::min(kFlag, (b - a) / 2);
  const SkColor col = L.on ? loopCol() : th.flat ? th.ink : pageC(0xffe4e4e6);
  const float share = L.on ? 1 : kOff;
  c->drawRect(SkRect::MakeLTRB(a, top, b, bottom), fillP(withAlpha(col, share * (kBand + 0.05f * g.h[3]))));
  for (int end : {1, 2}) {  // the flag and the line under it, one shape
    const float x = end == 1 ? a : b, d = end == 1 ? 1 : -1, h = g.h[end];
    SkPath p;
    p.moveTo(x, top);
    p.lineTo(x + d * z, top);
    p.lineTo(x + d, top + z - 1);
    p.lineTo(x + d, bottom);
    p.lineTo(x, bottom);
    p.close();
    if (h > 0) {  // under the pointer a second flag folds out on the other side
      p.moveTo(x, top);
      p.lineTo(x, top + z);
      p.lineTo(x - d * z * h, top);
      p.close();
    }
    c->drawPath(p, fillP(withAlpha(h > 0 ? mix(th.light ? SK_ColorBLACK : SK_ColorWHITE, col, 0.95f * h) : col, L.on ? 1 : share + 0.15f * h)));
  }
}

void drawPlayed(SkCanvas* c, const Theme& th, View* v, const SkRect& r, SkColor col, float share) {
  const SkColor4f k = SkColor4f::FromColor(col);
  if (SkRuntimeEffect* fx = fillEffect(); fx && v->window()) {
    const float u[5] = {k.fR, k.fG, k.fB, share, th.light ? 1.f : 0.f};
    SkPaint p;
    p.setColorFilter(fx->makeColorFilter(SkData::MakeWithCopy(u, sizeof u)));
    if (v->window()->drawUnder(c, r, 0, p)) return;
  }
  c->drawRect(r, fillP(withAlpha(col, share)));
}

void drawLoopFill(SkCanvas* c, const Theme& th, View* v, const LoopSpan& L, double beat, float top, float bottom) {
  if (!L.on || beat < L.a || beat >= L.b) return;
  const float a = LinePos::snap(v, L.x1), x = LinePos::snap(v, float(L.x1 + (beat - L.a) / (L.b - L.a) * (double(L.x2) - L.x1)));
  if (x <= a) return;
  drawPlayed(c, th, v, SkRect::MakeLTRB(a, top, x, bottom), loopCol(), kFilled);
}

void drawLoopLines(SkCanvas* c, const View* v, const LoopSpan& L, float top, float bottom) {
  if (!L.on) return;
  const SkPaint p = fillP(withAlpha(loopCol(), kLines));
  c->drawRect(endLine(v, L.x1, 1, 0.5f, top, bottom), p);
  c->drawRect(endLine(v, L.x2, 2, 0.5f, top, bottom), p);
}

void drawLoopReach(SkCanvas* c, const View* v, const LoopSpan& L, const LoopGlow& g, float top, float bottom) {
  if (!L.on) return;
  for (int end : {1, 2})
    if (g.h[end] > 0) c->drawRect(endLine(v, end == 1 ? L.x1 : L.x2, end, 1, top, bottom), fillP(withAlpha(loopCol(), 0.95f * g.h[end])));
}

int LoopHand::edgeAt(const LoopSpan& L, float x) {
  if (!L.has) return 0;
  if (std::fabs(x - L.x1) <= kReach) return 1;
  return std::fabs(x - L.x2) <= kReach ? 2 : 0;
}

void LoopHand::down(const LoopSpan& L, float x, double beat, bool row, bool edges) {
  x0 = x;
  beat0 = beat;
  moved = false;
  fOn = L.on; fA = L.a; fB = L.b;
  fNewEnd = 0;
  const int e = edges ? edgeAt(L, x) : 0;
  d = e == 1 ? D::EdgeA : e == 2 ? D::EdgeB : row && inBand(L, x) ? D::Band : D::Pending;
}

void LoopHand::newLoop(ArrangeScreen* A) {
  d = D::NewLoop;
  A->snapHold(true, false);
}

void LoopHand::drag(ArrangeScreen* A, float x, double ppb, double beat, const std::function<double(double)>& snap, double least) {
  if (d == D::None || d == D::Pending) return;
  if (d == D::NewLoop) {
    fNewEnd = beat >= beat0 ? 2 : 1;
    const double p = snap(beat0), q = snap(beat), lo = std::max(0.0, std::min(p, q)), hi = std::max(p, q);
    if (hi - lo >= least - 1e-9) { A->setLoopNow(true, lo, hi); moved = true; }
    return;
  }
  if (!moved && std::fabs(x - x0) < 4) return;
  if (!moved) A->snapHold(true, false);  // clip edges pull, the loop does not pull at itself
  moved = true;
  const double by = (x - x0) / ppb;
  if (d == D::EdgeA) A->setLoopNow(fOn, std::clamp(snap(fA + by), 0.0, std::max(0.0, fB - least)), fB);
  else if (d == D::EdgeB) A->setLoopNow(fOn, fA, std::max(fA + least, snap(fB + by)));
  else { const double a = std::max(0.0, snap(fA + by)); A->setLoopNow(fOn, a, a + (fB - fA)); }
}

LoopHand::D LoopHand::up(ArrangeScreen* A) {
  const D was = d;
  d = D::None;
  if (was == D::None || was == D::Pending) return was;
  A->snapHold(false);
  if (!moved && was == D::Band) { A->setLoopNow(!fOn, fA, fB); moved = true; }  // a click on the band: looping on / off
  if (moved) { A->loopDone(); return was; }
  return D::Pending;  // an end pressed and let go: a click
}

int LoopHand::hot() const {
  return d == D::EdgeA ? 1 : d == D::EdgeB ? 2 : d == D::Band ? 3 : d == D::NewLoop ? fNewEnd : 0;
}

void LoopHand::off(ArrangeScreen* A) {
  bool on = false;
  double a = 0, b = 0;
  A->loopNow(on, a, b);
  if (on) A->setLoopNow(false, a, b); else A->setLoopNow(false, 0, 0);
  A->loopDone();
}

}  // namespace fn::ui
