// Fortuan Native: the Mixer's level, spectrum, stereo and fun pictures (pic_view.h). The movements are the old app's (mxFun).
#include "mixer/pic_view.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

#include "core/text.h"
#include "core/ui/materials.h"
#include "core/ui/theme.h"
#include "core/safe_text.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkSurface.h"
#include "include/effects/SkGradientShader.h"

namespace fn::ui {
namespace {
constexpr float kPi = 3.14159265f;
struct Name { const char *id, *name; };
constexpr Name kNames[] = {{"fly", "Fireflies"}, {"liq", "Liquid surface"}, {"kal", "Kaleidoscope"}, {"ball", "Bouncing balls"}, {"fount", "Particle fountain"}};

float scaled(float v) { return v > 1e-5f ? std::clamp((20 * std::log10(v) + 54) / 54, 0.f, 1.f) : 0; }
SkPaint fill(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }

// a soft light or a small ball: a radial gradient (few and small: no picture cache needed)
void glow(SkCanvas* c, float x, float y, float r, SkColor col, float a) {
  if (r <= 0 || a <= 0) return;
  const SkColor cs[] = {withAlpha(SK_ColorWHITE, .95f * a), withAlpha(col, .9f * a), withAlpha(col, .28f * a), withAlpha(col, 0)};
  const SkScalar at[] = {0, .16f, .45f, 1};
  SkPaint p;
  p.setShader(SkGradientShader::MakeRadial({x, y}, r, cs, at, 4, SkTileMode::kClamp));
  p.setBlendMode(SkBlendMode::kPlus);
  c->drawRect(SkRect::MakeLTRB(x - r, y - r, x + r, y + r), p);
}
void ball(SkCanvas* c, float x, float y, float r, SkColor col, float a = 1) {
  const SkColor cs[] = {withAlpha(0xffdceaf8, a), withAlpha(col, a), withAlpha(0xff080e28, a)};
  const SkScalar at[] = {0, .42f, 1};
  SkPaint p;
  p.setAntiAlias(true);
  p.setShader(SkGradientShader::MakeRadial({x - r * .26f, y - r * .34f}, r * 1.35f, cs, at, 3, SkTileMode::kClamp));
  c->drawCircle(x, y, r, p);
}
}  // namespace

const char* PicView::animId(int a) { return kNames[std::clamp(a, 0, kAnims - 1)].id; }
const char* PicView::animName(int a) { return kNames[std::clamp(a, 0, kAnims - 1)].name; }
int PicView::animOf(const std::string& id) { for (int i = 0; i < kAnims; ++i) if (id == kNames[i].id) return i; return 0; }

struct PicView::State {
  int anim = -1;
  float w = 0, h = 0;
  int seed = 12345;
  float rnd() { seed = (int)((int64_t)seed * 16807 % 2147483647); return (float)(seed / 2147483647.0); }
  struct Fly { float x, y, vx = 0, vy = 0, p, s; };
  std::vector<Fly> flies;
  float a = 0, va = 0, hh = 0, rp = 0;                 // liquid: tilt, its speed, height, ripple
  struct Bubble { float x, y, s; };
  std::vector<Bubble> bubbles;
  std::vector<float> pts;                              // kaleidoscope
  struct Ball { float y = 0, v = 0, pk = 0; };
  Ball balls[5];
  struct Drop { float x, y, vx, vy, l; int c; };
  std::vector<Drop> drops;
  float acc = 0, top = 0;
};

PicView::PicView() { outset = 0; }
PicView::~PicView() = default;

void PicView::set(Kind k, Anim a, const Look& l) {
  if (k == fKind && a == fAnim && l == fLook) return;
  fKind = k;
  fAnim = a;
  fLook = l;
  fDots.clear();  // they were placed for the look before
  invalidate();
}

void PicView::push(float l, float r, const std::vector<int8_t>& sc) {
  const float pk = std::max(l, r);
  if (pk <= 0 && !fMoving) return;  // silence and at rest
  fHit = fHit || (pk > .02f && pk > fPrev * 1.35f + .02f);  // an onset
  fPrev = std::max(pk, fPrev * .8f);
  fL = l;
  fR = r;
  if (fKind != Levels && sc != fScope) { fScope = sc; fNew = true; }
  fPushed = window() ? now() : 0;
  if (!fMoving && window()) { fMoving = true; fLast = now(); animate(); }
}

bool PicView::tick(double t) {
  if (!MixerRate::due(window(), t, fLast)) return true;  // as often as the Mixer's levels
  const float dt = (float)std::clamp(t - fLast, 0.0, 0.05);
  fLast = t;
  if (t - fPushed > 0.4) fL = fR = 0;
  step(dt);
  invalidate();
  if (fL > 0 || fR > 0) return true;
  bool rest = t - fPushed > 0.4;
  if (fKind == Stereo) rest = rest && fDots.empty();
  else if (fKind == Levels) rest = rest && fShowL < .004f && fShowR < .004f && fHoldL < .004f && fHoldR < .004f;
  else if (fKind == Bars) { for (int i = 0; i < kPicBands; ++i) rest = rest && fBand[i] < .004f && fCap[i] < .004f; }
  else {
    rest = rest && fLv < .02f && std::fabs(fBal) < .05f;
    if (fS && fAnim == Fountain) rest = rest && fS->drops.empty();
    if (fS && fAnim == Balls) for (auto& b : fS->balls) rest = rest && b.y <= 0 && b.v == 0;
  }
  if (rest) { fMoving = false; return false; }
  return true;
}

SkColor PicView::funColor(int i, float v) const {
  static constexpr SkColor kLogo[] = {0xff4c8dff, 0xff4cc9f0, 0xff3ecf8e, 0xffb583ff};
  const PicScheme s = fLook.colors;
  if (s == PicScheme::Default || s == PicScheme::Logo) return kLogo[(i % 100) & 3];
  if (s == PicScheme::Tri && i >= 100) return picPosColor(s, (i - 100) / 4.f, .95f, fLook.track);
  const PicBands b = picThree(fBand);
  if (s == PicScheme::Track) return picPosColor(s, 0, std::clamp(.4f + v * .6f, 0.f, 1.f), fLook.track);
  return picColor(s, s == PicScheme::Tri ? .95f : s == PicScheme::Bass ? 1 : std::clamp(.4f + v * .6f, 0.f, 1.f), fLook.track, b);
}

void PicView::step(float dt) {
  const float pk = std::max(fL, fR);
  fT += dt;
  if (fKind == Levels) {
    auto one = [&](float v, float& show, float& hold, double& at) {
      const float n = scaled(v);
      show = n > show ? n : std::max(0.f, std::max(n, show - dt * 1.4f));
      if (n >= hold) { hold = n; at = fLast; }
      else if (fLast - at > 1.2) hold = std::max(show, hold - dt * 1.2f);
    };
    one(fL, fShowL, fHoldL, fHoldTL);
    one(fR, fShowR, fHoldR, fHoldTR);
    return;
  }
  if (fKind == Stereo) {
    const size_t keep = fLook.trail ? 9 : 5;  // without trails a short afterglow: single pictures flicker
    if (pk <= 0) {
      if (!fDots.empty()) fDots.pop_back();
      return;
    }
    std::vector<Dot> ds;
    const float k = .75f * std::sqrt(std::min(pk, 1.f));  // as the plain stereo dots
    double sl = 0, sr = 0, sc = 0;
    for (size_t f = 0; f + 1 < fScope.size(); f += 2) {
      const float L = fScope[f] / 127.f, R = fScope[f + 1] / 127.f;
      sl += L * L; sr += R * R; sc += L * R;
      if (f % 8) continue;  // 64 dots of the 256 frames
      Dot d;
      if (fLook.polar) {  // up = mono, 45 degrees = one side only, flatter = out of phase; a ring every 12 dB
        float m = (L + R) / 2 * pk, s = (R - L) / 2 * pk;
        if (m < 0) { m = -m; s = -s; }
        const float lev = std::hypot(m, s);
        if (lev < 1e-5f) continue;
        const float r = std::clamp((20 * std::log10(lev) + 48) / 48, 0.f, 1.f), a = std::atan2(s, m);
        d = {std::sin(a) * r, std::cos(a) * r, std::min(1.f, lev * 1.98f)};
      } else {
        d = {(R - L) * k * .7f, (L + R) * k * .5f, 0};
        d.v = std::min(1.f, std::hypot(d.x, d.y));
      }
      ds.push_back(d);
    }
    if (fNew || fDots.empty()) fDots.insert(fDots.begin(), std::move(ds));
    else fDots.front() = std::move(ds);  // the same picture again: no step in the trail
    fNew = false;
    if (fDots.size() > keep) fDots.resize(keep);
    const float e = std::min(1.f, dt * 5), cc = sl * sr > 1e-9 ? (float)(sc / std::sqrt(sl * sr)) : 0;
    fCorr += (cc - fCorr) * e;
    fBal += ((sl + sr > 1e-9 ? (float)((sr - sl) / (sr + sl)) : 0) - fBal) * e;
    fWide += (std::clamp(1 - cc, 0.f, 2.f) / 2 - fWide) * e;
    if (fLook.colors == PicScheme::Tri || fLook.colors == PicScheme::Bass) picSpectrum(fScope, pk, fBand);
    return;
  }
  float now[kPicBands] = {};
  if (pk > 0) picSpectrum(fScope, pk, now);
  for (int i = 0; i < kPicBands; ++i) {
    fBand[i] = now[i] > fBand[i] ? now[i] : std::max(0.f, fBand[i] * std::pow(.03f, dt) - .001f);
    fCap[i] = std::max(fBand[i], fCap[i] - dt * .4f);
  }
  if (fKind == Bars) return;
  const float lvT = scaled(pk), k = std::pow(.12f, dt);
  fLv = lvT > fLv ? lvT : fLv * k + lvT * (1 - k);
  const float balT = fL + fR > 1e-5f ? (fR - fL) / (fR + fL) : 0;
  fBal += (balT - fBal) * std::min(1.f, dt * 6);
  const bool hit = fHit;
  fHit = false;
  const float W = bounds().width(), H = bounds().height(), lv = fLv, bal = fBal, t = (float)fT;
  if (W < 4 || H < 4) return;
  if (!fS || fS->anim != fAnim || fS->w != W || fS->h != H) {
    fS = std::make_unique<State>();
    fS->anim = fAnim;
    fS->w = W;
    fS->h = H;
  }
  State& s = *fS;
  if (fAnim == Fly) {
    if (s.flies.empty())
      for (int i = 0; i < 22; ++i) { State::Fly f; f.x = s.rnd() * W; f.y = s.rnd() * H; f.p = s.rnd() * 6.28f; f.s = .6f + s.rnd() * .8f; s.flies.push_back(f); }
    const float tx = W / 2 + bal * W * .38f;
    for (auto& f : s.flies) {
      const float gx = tx + std::sin(t * .6f * f.s + f.p) * W * .22f, gy = H * (.15f + .7f * ((std::sin(t * .37f * f.s + f.p * 1.7f) + 1) / 2));
      f.vx += ((gx - f.x) * 1.4f - f.vx * .9f) * dt;
      f.vy += ((gy - f.y) * .9f - f.vy * .9f) * dt + (hit ? (s.rnd() - .5f) * 40 : 0);
      f.x = std::clamp(f.x + f.vx * dt * 1.6f, 2.f, W - 2);
      f.y = std::clamp(f.y + f.vy * dt * 1.6f, 2.f, H - 2);
    }
  } else if (fAnim == Liquid) {
    if (s.bubbles.empty()) for (int i = 0; i < 7; ++i) { const float x = s.rnd(), y = s.rnd(); s.bubbles.push_back({x, y, .5f + s.rnd()}); }
    s.hh += (lv - s.hh) * std::min(1.f, dt * 5);
    s.va += ((-bal * .55f - s.a) * 38 - s.va * 3.2f) * dt;
    s.a += s.va * dt;
    if (hit) s.rp = std::min(1.4f, s.rp + .35f + lv * .5f);
    s.rp *= std::pow(.25f, dt);
    for (auto& b : s.bubbles) { b.y -= dt * (.08f + lv * .5f) * b.s; if (b.y < 0) { b.y = 1; b.x = s.rnd(); } }
  } else if (fAnim == Kaleido) {
    constexpr int M = 48;
    s.pts.resize(M);
    const size_t n = fScope.size() / 2;
    if (pk > 0 && n >= M) for (int i = 0; i < M; ++i) s.pts[(size_t)i] += (std::clamp(fScope[(size_t)i * (n / M) * 2] / 127.f * .9f, -1.f, 1.f) - s.pts[(size_t)i]) * .6f;
    else for (float& p : s.pts) p *= .9f;
  } else if (fAnim == Balls) {
    const float cw = W / 5, r = std::max(2.5f, std::min(cw * .36f, 9.f)), fl = H - 5, gv = H * 3.2f, top = std::max(4.f, fl - r * 2 - 4);
    for (int i = 0; i < 5; ++i) {
      static constexpr int from[] = {0, 5, 9, 15, 20, kPicBands};
      float v = 0;
      for (int b = from[i]; b < from[i + 1]; ++b) v = std::max(v, now[b]);
      State::Ball& b = s.balls[i];
      const float tg = v * top;
      b.v -= gv * dt;
      b.y += b.v * dt;
      if (b.y <= 0) { b.y = 0; b.v = tg > 3 ? std::sqrt(2 * gv * tg) : 0; }
      else if (b.v > -1) { const float mh = b.y + b.v * b.v / (2 * gv); if (tg > mh + 6) b.v = std::sqrt(2 * gv * (tg - b.y)); }
      b.pk = std::max(b.pk - dt * top * .35f, b.y);
    }
  } else {
    constexpr size_t kMax = 70;
    const float r = std::max(2.f, std::min(W / 30, 3.6f)), gv = H * 2.4f, hT = lv * (H - r * 2 - 8);
    s.top = std::max(s.top - dt * H * .25f, hT);
    s.acc += dt * (pk > 0 ? lv * lv * 70 : 0);
    int n = (int)s.acc;
    s.acc -= (float)n;
    if (hit) n += (int)std::lround(6 + lv * 10);
    while (n-- > 0 && s.drops.size() < kMax) {
      const float v = std::sqrt(2 * gv * std::max(4.f, hT)) * (.85f + s.rnd() * .3f);
      State::Drop q;
      q.x = W / 2 + (s.rnd() - .5f) * 4; q.y = H - r - 2;
      q.vx = (s.rnd() - .5f) * W * .9f + bal * W * 1.1f; q.vy = -v;
      q.l = 2.5f + s.rnd() * 1.5f; q.c = (int)(s.rnd() * 4);
      s.drops.push_back(q);
    }
    for (size_t i = s.drops.size(); i-- > 0;) {
      auto& q = s.drops[i];
      q.vy += gv * dt; q.x += q.vx * dt; q.y += q.vy * dt; q.l -= dt;
      if (q.x < r) { q.x = r; q.vx *= -.8f; } else if (q.x > W - r) { q.x = W - r; q.vx *= -.8f; }
      if (q.y < r) { q.y = r; q.vy *= -.8f; }
      if (q.y > H - r) { q.y = H - r; q.vy *= -.5f; q.vx *= .92f; }
      if (q.l <= 0) { q = s.drops.back(); s.drops.pop_back(); }
    }
    for (size_t i = 0; i < s.drops.size(); ++i)
      for (size_t j = i + 1; j < s.drops.size(); ++j) {
        auto &a = s.drops[i], &b = s.drops[j];
        const float dx = b.x - a.x, dy = b.y - a.y, dd = dx * dx + dy * dy;
        if (dd >= 4 * r * r || dd < 1e-6f) continue;
        const float d = std::sqrt(dd), nx = dx / d, ny = dy / d, rv = (b.vx - a.vx) * nx + (b.vy - a.vy) * ny, ov = (2 * r - d) / 2;
        a.x -= nx * ov; a.y -= ny * ov; b.x += nx * ov; b.y += ny * ov;
        if (rv < 0) { const float z = -rv * .92f; a.vx -= z * nx; a.vy -= z * ny; b.vx += z * nx; b.vy += z * ny; }
      }
  }
}

void PicView::paint(SkCanvas* c, const Ctx& x) {
  ++frames;
  const SkRect b = bounds();
  c->save();
  c->clipRect(b);
  if (fKind == Fun) paintFun(c, x);
  else {
    if (fKind != Stereo || fLook.phase) c->drawRect(b, fill(mix(x.th.display, SK_ColorBLACK, 0.6f)));  // (the stereo picture brings its own)
    if (fKind == Levels) paintLevels(c, x);
    else if (fKind == Stereo) paintStereo(c, x);
    else paintBars(c, x);
  }
  c->restore();
}

void PicView::paintLevels(SkCanvas* c, const Ctx& x) {
  const float W = bounds().width(), H = bounds().height(), bw = (W - 14) / 2;
  const PicScheme s = fLook.colors;
  std::vector<SkColor> cs;
  std::vector<SkScalar> at;
  auto stop = [&](float a, SkColor col) { at.push_back(a); cs.push_back(col); };
  if (s == PicScheme::Default || s == PicScheme::Zones) for (auto [a, col] : {std::pair<float, SkColor>{0, 0xff2fae6f}, {.62f, 0xff3ecf8e}, {.78f, 0xfff5c84c}, {.92f, 0xffff8a1f}, {1.f, 0xffff3d2e}}) stop(a, col);
  else if (s == PicScheme::Track) { stop(0, mix(SK_ColorBLACK, fLook.track, .3f)); stop(1, fLook.track); }
  else for (int i = 0; i <= 6; ++i) stop(i / 6.f, picPosColor(s, i / 6.f, i / 6.f, fLook.track));
  const SkPoint pts[] = {{0, H}, {0, 0}};
  SkPaint g;
  g.setShader(SkGradientShader::MakeLinear(pts, cs.data(), at.data(), (int)cs.size(), SkTileMode::kClamp));
  for (int k = 0; k < 2; ++k) {
    const float x0 = 6 + k * (bw + 2), v = k ? fShowR : fShowL, h = k ? fHoldR : fHoldL;
    c->drawRect(SkRect::MakeXYWH(x0, 0, bw, H), fill(0xff14161c));
    c->drawRect(SkRect::MakeXYWH(x0, H - v * H, bw, v * H), g);
    if (fLook.hold && h > .01f) c->drawRect(SkRect::MakeXYWH(x0, std::max(0.f, H - h * H), bw, 1.5f), fill(h >= .999f ? 0xffff3b3b : 0xffffffff));
  }
  if (fLook.ticks)
    for (float db : {0.f, -6.f, -12.f, -24.f, -36.f, -48.f}) c->drawRect(SkRect::MakeXYWH(1, std::clamp(H - (db + 54) / 54 * H, 0.f, H - 1), 4, 1), fill(withAlpha(x.th.ink, .35f)));
}

void PicView::paintBars(SkCanvas* c, const Ctx&) {
  const float W = bounds().width(), H = bounds().height();
  const int bars = std::clamp((int)(H / 4), 6, kPicBands);
  const PicScheme s = fLook.colors == PicScheme::Default ? PicScheme::Heat : fLook.colors;
  const bool mir = fLook.mirror;
  for (int b = 0; b < bars; ++b) {  // bass at the bottom
    const int i0 = b * kPicBands / bars, i1 = std::max(i0 + 1, (b + 1) * kPicBands / bars);
    float v = 0, cap = 0;
    for (int i = i0; i < i1; ++i) { v = std::max(v, fBand[i]); cap = std::max(cap, fCap[i]); }
    const float y = H - (b + 1) * H / bars, h = H / bars - 1.2f, w = v * (W - 6), cw = cap * (W - 6), pos = (float)b / bars;
    const SkColor col = s == PicScheme::Track ? fLook.track : picPosColor(s, pos, s == PicScheme::Tri ? .5f + v * .5f : v, fLook.track);
    if (v > .01f) c->drawRect(SkRect::MakeXYWH(mir ? W / 2 - w / 2 : 3, y + .6f, w, h), fill(withAlpha(col, .35f + v * .65f)));
    if (!fLook.caps || cap < .02f) continue;
    const SkPaint p = fill(0xe6ffffff);
    if (mir) { c->drawRect(SkRect::MakeXYWH(W / 2 - cw / 2 - 1, y + .6f, 1.5f, h), p); c->drawRect(SkRect::MakeXYWH(W / 2 + cw / 2 - .5f, y + .6f, 1.5f, h), p); }
    else c->drawRect(SkRect::MakeXYWH(3 + cw, y + .6f, 1.5f, h), p);
  }
}

// The stereo picture's still part (ground, rings, lines, letters), drawn into the rectangle w x h at the canvas's origin.
// The shape follows the box: the polar view is half an ellipse, wide and high as the box, so left, right, 45 degrees
// (one side only) and every 12 dB stay on the same lines as in a half circle.
void PicView::paintStereoGround(SkCanvas* c, const Ctx& x, float w, float h) const {
  auto line = [&](float x0, float y0, float x1, float y1, SkColor col) {
    SkPaint p = fill(col);
    p.setStrokeWidth(1);
    c->drawLine(x0, y0, x1, y1, p);
  };
  const SkColor faint = withAlpha(x.th.line, .5f), soft = withAlpha(x.th.ink, .14f), mut = withAlpha(x.th.ink, .45f);
  const StereoBox g = stereoBox(w, h);
  c->drawRect(SkRect::MakeWH(w, h), fill(mix(x.th.display, SK_ColorBLACK, 0.6f)));
  if (fLook.polar) {
    const SkRect o = SkRect::MakeLTRB(g.cx - g.rx, g.cy - g.ry, g.cx + g.rx, g.cy + g.ry);
    c->drawArc(o, 180, 45, true, fill(0x18ff4d6d));  // out of phase
    c->drawArc(o, 315, 45, true, fill(0x18ff4d6d));
    SkPaint p = fill(soft);
    p.setStyle(SkPaint::kStroke_Style);
    for (int i = fLook.grid ? 1 : 4; i <= 4; ++i) c->drawArc(o.makeInset(g.rx * (1 - i / 4.f), g.ry * (1 - i / 4.f)), 180, 180, false, p);
    line(g.cx - g.rx, g.cy, g.cx + g.rx, g.cy, faint);
    line(g.cx, g.cy, g.cx, g.cy - g.ry, faint);
    const float d = .7071f;
    if (fLook.grid) { line(g.cx, g.cy, g.cx - g.rx * d, g.cy - g.ry * d, soft); line(g.cx, g.cy, g.cx + g.rx * d, g.cy - g.ry * d, soft); }
    return;
  }
  line(g.cx, 3, g.cx, h - 3, faint);
  line(3, g.cy, w - 3, g.cy, faint);
  if (!fLook.grid) return;
  line(2, 2, w - 2, h - 2, soft);
  line(w - 2, 2, 2, h - 2, soft);
  if (std::min(w, h) < 30) return;
  SkFont f = x.text.mono();
  f.setSize(7);
  utf8::draw(c, "L", 2, 8, f, fill(mut));
  utf8::draw(c, "R", w - 2 - utf8::width(f, "R"), 8, f, fill(mut));
  utf8::draw(c, "M", g.cx + 2, h - 3, f, fill(mut));
}

PicView::StereoBox PicView::stereoBox(float w, float h) const {
  if (fLook.polar) return {w / 2, h - 3, std::max(1.f, w / 2 - 2), std::max(1.f, h - 5)};
  return {w / 2, h / 2, std::max(1.f, w / 2 - 2), std::max(1.f, h / 2 - 2)};
}

// Every channel shows the same ground, 30 times a second: it is drawn once per size and place within a pixel and then
// copied as one picture. The first look at a size is drawn directly (while a width is dragged, nothing is kept).
void PicView::stereoGround(SkCanvas* c, const Ctx& x, float w, float h) const {
  const SkMatrix m = c->getLocalToDeviceAs3x3();
  const float k = m.getScaleX();
  if (!m.isScaleTranslate() || k <= 0 || m.getScaleY() != k) { paintStereoGround(c, x, w, h); return; }
  struct Kept { sk_sp<SkImage> img; int seen = 0; };
  static std::map<std::array<float, 9>, Kept> kept;
  const float ox = std::floor(m.getTranslateX()), oy = std::floor(m.getTranslateY());
  const float qx = std::round((m.getTranslateX() - ox) * 8) / 8, qy = std::round((m.getTranslateY() - oy) * 8) / 8;
  auto col = [](SkColor a) { return (float)(a & 0xffffff); };  // 24 bits: exact in a float
  if (kept.size() > 48) kept.clear();
  Kept& t = kept[{w, h, k, qx, qy, col(x.th.display), col(x.th.line), col(x.th.ink), (float)(fLook.polar * 2 + fLook.grid)}];
  if (!t.img && ++t.seen > 1) {
    if (auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul((int)std::ceil(w * k + qx) + 1, (int)std::ceil(h * k + qy) + 1, c->imageInfo().refColorSpace()))) {
      SkCanvas* q = s->getCanvas();
      q->clear(SK_ColorTRANSPARENT);
      q->translate(qx, qy);
      q->scale(k, k);
      paintStereoGround(q, x, w, h);
      t.img = s->makeImageSnapshot();
    }
  }
  if (!t.img) { paintStereoGround(c, x, w, h); return; }
  c->save();
  c->resetMatrix();
  c->drawImage(t.img, ox, oy);
  c->restore();
}

void PicView::paintStereo(SkCanvas* c, const Ctx& x) {
  const float W = bounds().width(), H = bounds().height();
  constexpr float kSide = 32, kBelow = 34;  // the read-out's room beside or under the picture
  float w = W, h = H, rx = 0, ry = 0, rw = 0;
  if (fLook.phase) {
    if (H - W >= kBelow) { h = H - kBelow; rx = 2; ry = h + 2; rw = W - 4; }
    else {  // a flat picture: the dots on the left, the read-out on the right
      w = std::min(W, std::max(16.f, W - kSide - 2));
      rx = w + 4; ry = std::max(0.f, (H - kBelow) / 2); rw = W - rx - 1;
    }
  }
  SkFont f = x.text.mono();
  f.setSize(7);
  auto text = [&](const std::string& s, float px, float py, SkColor col, int al = -1) {
    const float tw = al < 0 ? 0 : utf8::width(f, s);
    utf8::draw(c, s, px - (al == 0 ? tw / 2 : al > 0 ? tw : 0), py, f, fill(col));
  };
  const SkColor ink = withAlpha(x.th.ink, .75f), mut = withAlpha(x.th.ink, .45f);
  const StereoBox g = stereoBox(w, h);
  c->save();
  c->clipRect(SkRect::MakeWH(w, h));
  stereoGround(c, x, w, h);
  const PicScheme s = fLook.colors;
  const PicBands b3 = picThree(fBand);
  constexpr int kSteps = 6;
  std::vector<SkPoint> pts[kSteps];
  for (size_t i = fDots.size(); i-- > 0;) {
    for (auto& q : pts) q.clear();
    for (const Dot& d : fDots[i])
      pts[std::min(kSteps - 1, (int)(d.v * kSteps))].push_back({g.cx + std::clamp(d.x, -1.f, 1.f) * g.rx, g.cy - std::clamp(d.y, -1.f, 1.f) * g.ry});
    for (int k = 0; k < kSteps; ++k) {
      if (pts[k].empty()) continue;
      SkPaint p = fill(withAlpha(s == PicScheme::Default ? x.th.accent : picColor(s, (k + .5f) / kSteps, fLook.track, b3), .7f * std::pow(fLook.trail ? .72f : .55f, (float)i)));
      p.setStrokeWidth(1.5f);
      c->drawPoints(SkCanvas::kPoints_PointMode, {pts[k].data(), pts[k].size()}, p);
    }
  }
  c->restore();
  if (!fLook.phase || rw < 14) return;
  const bool wide = rw >= 52;
  char t[16];
  auto bar = [&](float y, float v, SkColor col) {
    c->drawRect(SkRect::MakeXYWH(rx, y, rw, 3), fill(withAlpha(x.th.ink, .1f)));
    const float mid = rx + rw / 2, at = rx + (v + 1) / 2 * rw;
    c->drawRect(SkRect::MakeLTRB(std::min(mid, at), y, std::max(mid, at), y + 3), fill(col));
    c->drawRect(SkRect::MakeXYWH(at - .75f, y - 1, 1.5f, 5), fill(x.th.ink));
  };
  const SkColor bad = 0xffff5c7c;
  std::snprintf(t, sizeof t, "%s%.2f", fCorr < -.004f ? "\u2212" : "+", std::fabs(fCorr));
  text(wide ? "PHASE" : "P", rx, ry + 6, mut);
  text(t, rx + rw, ry + 6, fCorr < 0 ? bad : ink, 1);
  bar(ry + 9, std::clamp(fCorr, -1.f, 1.f), fCorr < 0 ? bad : s == PicScheme::Default ? x.th.accent : picColor(s, .5f + fCorr * .4f, fLook.track, b3));
  text(wide ? "BALANCE" : "B", rx, ry + 20, mut);
  const int bl = (int)std::lround(fBal * 100);
  if (bl) std::snprintf(t, sizeof t, "%s%d", bl < 0 ? "L" : "R", std::abs(bl)); else std::snprintf(t, sizeof t, "C");
  text(t, rx + rw, ry + 20, ink, 1);
  bar(ry + 23, std::clamp(fBal, -1.f, 1.f), withAlpha(x.th.ink, .4f));
  text(wide ? "WIDTH" : "W", rx, ry + 34, mut);
  std::snprintf(t, sizeof t, "%d%%", (int)std::lround(fWide * 200));
  text(t, rx + rw, ry + 34, ink, 1);
}

void PicView::paintFun(SkCanvas* c, const Ctx&) {
  const float W = bounds().width(), H = bounds().height(), lv = fLv, bal = fBal, t = (float)fT;
  {
    const SkPoint pts[] = {{0, 0}, {0, H}};
    const SkColor cs[] = {0xff07080b, 0xff0b1222};
    SkPaint p;
    p.setShader(SkGradientShader::MakeLinear(pts, cs, nullptr, 2, SkTileMode::kClamp));
    c->drawRect(bounds(), p);
  }
  if (!fS || fS->anim != fAnim || W < 4 || H < 4) return;
  State& s = *fS;
  if (fAnim == Fly) {
    const int lit = (int)std::lround(22 * (.25f + .75f * lv));
    for (int i = 0; i < (int)s.flies.size(); ++i) {
      const auto& f = s.flies[(size_t)i];
      const bool on = i < lit;
      const float tw = .55f + .45f * std::sin(t * (2 + f.s * 2) + f.p), a = on ? std::clamp((.25f + .75f * lv) * tw, 0.f, 1.f) : .08f;
      glow(c, f.x, f.y, (2.2f + lv * 4.5f) * f.s * (on ? 1 : .6f) * 2.2f, funColor(i, lv), a);
    }
  } else if (fAnim == Liquid) {
    const float base = H - (H * .06f + H * .84f * s.hh);
    auto sy = [&](float x) { return base + s.a * (x - W / 2) * (H / W) * .5f + std::sin(x * .16f + t * 4.2f) * s.rp * 3.5f + std::sin(x * .07f - t * 2.1f) * (1 + lv * 2.2f); };
    const SkColor c1 = funColor(1, lv), c2 = funColor(0, lv * .5f);
    SkPathBuilder body, line;
    body.moveTo(0, H);
    for (float x = 0; x <= W + 3; x += 3) { body.lineTo(x, sy(x)); x > 0 ? line.lineTo(x, sy(x)) : line.moveTo(x, sy(x)); }
    body.lineTo(W, H);
    body.close();
    const SkPoint pts[] = {{0, base - 12}, {0, H}};
    const SkColor cs[] = {withAlpha(c1, .85f), SkColorSetARGB(230, SkColorGetR(c2) >> 2, SkColorGetG(c2) >> 2, SkColorGetB(c2) >> 1)};
    SkPaint p;
    p.setAntiAlias(true);
    p.setShader(SkGradientShader::MakeLinear(pts, cs, nullptr, 2, SkTileMode::kClamp));
    c->drawPath(body.detach(), p);
    SkPaint l = fill(withAlpha(0xffdceaf8, .85f));
    l.setStyle(SkPaint::kStroke_Style);
    l.setStrokeWidth(1.4f);
    c->drawPath(line.detach(), l);
    for (auto& b : s.bubbles) {
      const float x = b.x * W, y = H - (H - base) * (1 - b.y);
      if (y >= sy(x) + 3) ball(c, x, y, 1.6f * b.s, c1, .35f);
    }
    for (float d : {0.f, -12.f, -24.f, -36.f}) {
      const float y = H - (H * .06f + H * .84f * ((d + 54) / 54));
      c->drawRect(SkRect::MakeXYWH(0, y, 3, 1), fill(0x2effffff));
      c->drawRect(SkRect::MakeXYWH(W - 3, y, 3, 1), fill(0x2effffff));
    }
  } else if (fAnim == Kaleido) {
    const float cx = W / 2, cy = H / 2, Rm = std::min(W, H) / 2 - 3, ys = std::clamp((H / 2 - 3) / Rm, 1.f, 2.4f), R = Rm * (.3f + .7f * lv), wd = kPi / 4;
    const int M = (int)s.pts.size();
    const SkColor c1 = funColor(1, lv), c2 = funColor(3, lv);
    if (M) {
      SkPathBuilder pb;
      for (int i = 0; i < M; ++i) {
        const float r = R * (.12f + .88f * i / M), an = wd * (.08f + .8f * i / M) + s.pts[(size_t)i] * wd * .3f;
        i ? pb.lineTo(std::cos(an) * r, std::sin(an) * r) : pb.moveTo(std::cos(an) * r, std::sin(an) * r);
      }
      pb.lineTo(0, 0);
      const SkPath wedge = pb.detach();
      c->save();
      c->translate(cx, cy);
      c->scale(1, ys);
      for (int k = 0; k < 8; ++k) {
        c->save();
        c->rotate((t * .25f + bal * .8f + k * wd) * 180 / kPi);
        if (k & 1) c->scale(1, -1);
        c->drawPath(wedge, fill(withAlpha(k & 1 ? c1 : c2, .08f + .2f * lv)));
        SkPaint l = fill(withAlpha(k & 1 ? c2 : c1, .45f + .55f * lv));
        l.setStyle(SkPaint::kStroke_Style);
        l.setStrokeWidth(1 + lv * 1.8f);
        c->drawPath(wedge, l);
        c->restore();
      }
      c->restore();
    }
    SkPaint o = fill(0x14ffffff);
    o.setStyle(SkPaint::kStroke_Style);
    c->drawOval(SkRect::MakeLTRB(cx - Rm, cy - Rm * ys, cx + Rm, cy + Rm * ys), o);
    ball(c, cx, cy, 3 + lv * 5, c1, .5f + .5f * lv);
  } else if (fAnim == Balls) {
    const float cw = W / 5, r = std::max(2.5f, std::min(cw * .36f, 9.f)), fl = H - 5, top = std::max(4.f, fl - r * 2 - 4);
    c->drawRect(SkRect::MakeXYWH(2, fl + 1, W - 4, 1), fill(0x12ffffff));
    for (int i = 0; i < 5; ++i) {
      const auto& b = s.balls[i];
      const float x = cw * (i + .5f), y = fl - r - b.y, sh = 1 - std::clamp(b.y / top, 0.f, 1.f);
      c->drawRect(SkRect::MakeXYWH(x - cw * .4f, 4, cw * .8f, fl - 4), fill(0x09ffffff));
      c->drawRect(SkRect::MakeXYWH(x - r * .8f, fl - r - b.pk - r - 3, r * 1.6f, 1), fill(0x59ffffff));
      const float sw = r * (.5f + .6f * sh);
      c->drawOval(SkRect::MakeLTRB(x - sw, fl + 1 - r * .3f, x + sw, fl + 1 + r * .3f), fill(withAlpha(SK_ColorBLACK, .2f + .35f * sh)));
      ball(c, x, y, r, funColor(fLook.colors == PicScheme::Tri ? 100 + i : i, b.y / top));
    }
  } else {
    const float r = std::max(2.f, std::min(W / 30, 3.6f));
    if (s.top > 2) for (float x = 2; x < W - 2; x += 5) c->drawRect(SkRect::MakeXYWH(x, H - r - 2 - s.top, 2.5f, 1), fill(0x38ffffff));
    for (auto& q : s.drops) ball(c, q.x, q.y, r, funColor(q.c, lv), std::clamp(q.l, 0.f, 1.f));
    c->drawRect(SkRect::MakeXYWH(W / 2 - 4, H - 2, 8, 2), fill(withAlpha(0xffdceaf8, .25f)));
  }
}

}  // namespace fn::ui
