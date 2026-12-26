#include "arrange/live_icons.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "arrange/draw_util.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/utils/SkParsePath.h"

namespace fn::ui {

namespace {
constexpr float kPi = 3.14159265f;
float soft(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
float way(float a, float b, float k) { return a + (b - a) * k; }

SkPaint round(SkColor col, float w) {
  SkPaint p = lineP(col, w);
  p.setAntiAlias(true);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  return p;
}

const SkPath& svg(const char* d) {
  static std::unordered_map<const char*, SkPath> cache;
  auto it = cache.find(d);
  if (it != cache.end()) return it->second;
  return cache.emplace(d, SkParsePath::FromSVGString(d).value_or(SkPath())).first->second;
}

// the designs are drawn on a field 24 high: it stands on the middle of the icon's place, a little taller than that
struct Field {
  Field(SkCanvas* c, const SkRect& r, float wide, float more = 2) : fC(c) {
    const float k = (r.height() + more) / 24;
    c->save();
    c->translate(r.centerX() - wide * k / 2, r.centerY() - 12 * k);
    c->scale(k, k);
  }
  ~Field() { fC->restore(); }
  SkCanvas* fC;
};
}  // namespace

// ============================================================================================ a move

bool MovingButton::run(double len, bool always) {
  if (Tween::instant || (calm && !always) || !window()) return false;
  fLen = len;
  fStart = fDrawn = -1;
  fT = 0;
  animate();
  return true;
}

bool MovingButton::tick(double now) {
  if (fLen <= 0) return false;
  if (fStart < 0) fStart = now;  // the first frame: at rest the window's clock stood
  const double t = now - fStart;
  if (t >= fLen) {
    fLen = 0;
    fT = -1;
    ended();
    invalidate();
    return false;
  }
  if (fDrawn >= 0 && now - fDrawn < fStep) return true;
  fDrawn = now;
  fT = (float)t;
  invalidate();
  return true;
}

// ============================================================================================ Browser

ShelfButton::ShelfButton(std::string text, std::function<void()> click) : WebButton(std::move(text), nullptr, std::move(click)) { pictured = true; }

void ShelfButton::sync() {
  const float to = isOpen && isOpen() ? 1.f : hovered() ? 0.45f : 0.f;
  if (fOut.aim(to, 0.26)) animate();
}

bool ShelfButton::tick(double now) {
  fNow = now;
  const bool more = fOut.step(now);
  invalidate();
  return more;
}

void ShelfButton::picture(SkCanvas* c, const Ctx&, const SkRect& r, SkColor ink) const {
  Field f(c, r, 27);
  const SkPaint line = round(ink, 2.2f), solid = fillP(ink);
  const float p = fOut.at(fNow);
  c->drawLine(1.5f, 22.5f, 25.5f, 22.5f, line);
  c->drawRect(SkRect::MakeXYWH(3, 5, 4.3f, 16), solid);
  c->drawRect(SkRect::MakeXYWH(9, 3, 4.3f, 18), solid);
  c->translate(17.7f + p * 0.6f, 21);
  c->rotate(20 * p);
  c->drawRect(SkRect::MakeXYWH(-2.2f, -17, 4.4f, 17), solid);
}

// ============================================================================================ Archive

BoxButton::BoxButton(std::function<void()> click) : MovingButton("", nullptr, std::move(click)) { pictured = true; }

void BoxButton::holds(size_t n) {
  if (n == fN) return;
  const bool more = fN != SIZE_MAX && n > fN;
  fN = n;
  if (more) fIn = run(0.95);
}

void BoxButton::hoverChanged() {
  WebButton::hoverChanged();
  if (hovered() && !running()) run(0.7);
}

void BoxButton::picture(SkCanvas* c, const Ctx&, const SkRect& r, SkColor ink) const {
  Field f(c, r, 26, 1);
  const float len = fIn ? 0.95f : 0.7f, u = ran() < 0 ? 0 : ran() / len, up = soft(std::min(u, 1 - u) * 5);
  // the box, with its handle left open
  SkPathBuilder box;
  box.setFillType(SkPathFillType::kEvenOdd);
  box.addRect(SkRect::MakeLTRB(3.5f, 10.5f, 22.5f, 22));
  box.addRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(9, 13.5f, 17, 15.7f), 1, 1));
  c->drawPath(box.detach(), fillP(ink));
  if (fIn && up > 0.6f && u < 0.6f) {
    const float y = way(0, 9, soft((u - 0.12f) * 2.6f));
    c->drawLine(10.5f, y, 18.5f, y, round(ink, 2.4f));
  }
  c->translate(1.5f, 9.2f);
  c->rotate(-17 * up);
  c->drawRect(SkRect::MakeLTRB(0, -5, 23, 0), fillP(ink));
}

// ============================================================================================ Snap

MagnetButton::MagnetButton(std::string text) : MovingButton(std::move(text), nullptr) { pictured = true; fStep = 0; }

void MagnetButton::snapped(double at) {
  if (std::fabs(at - fAt) < 1e-6) return;
  const bool first = fAt < -1e17;  // the place it was taken from is no snap
  fAt = at;
  if (!first && !(running() && ran() < kJump / 2)) run(kJump);
}

void MagnetButton::picture(SkCanvas* c, const Ctx&, const SkRect& r, SkColor ink) const {
  Field f(c, r, 26, 1);
  SkPaint line = round(ink, 4.6f);
  line.setStrokeCap(SkPaint::kButt_Cap);
  c->save();
  c->translate(26, 22);
  c->rotate(180);  // its poles look down, where the pieces come from
  c->drawPath(svg("M6.5 8V10.5a6.5 6.5 0 0 0 13 0V8M6.5 2V6M19.5 2V6"), line);
  c->restore();
  if (ran() < 0) return;
  const float u = std::clamp(ran() / (float)kJump, 0.f, 1.f), k = u * u;  // faster and faster, then it is there
  for (float s : {-1.f, 1.f}) c->drawCircle(13 + s * way(14, 6.5f, k), way(24.6f, 22.3f, k), 2.1f, fillP(ink));
}

// ============================================================================================ Time Machine

HistoryButton::HistoryButton(std::function<void()> click) : WebButton("", nullptr, std::move(click)) { pictured = true; }

void HistoryButton::turn() {
  if (Tween::instant || MovingButton::calm || !window()) return;
  if (fLeft <= 0) { fLast = -1; fLeft = 1; animate(); }
  else if (fLeft < 0.5f) fLeft += 1;
}

bool HistoryButton::tick(double now) {
  if (fLeft <= 0) return false;
  if (fLast < 0) { fLast = now; return true; }
  if (now - fLast < 0.030) return true;
  const float dt = (float)std::min(now - fLast, 0.1);
  fLast = now;
  fLeft = std::max(0.f, fLeft - dt * std::min(1.7f, 0.12f + 4 * fLeft));  // it runs out softly
  invalidate();
  return fLeft > 0;
}

void HistoryButton::picture(SkCanvas* c, const Ctx&, const SkRect& r, SkColor ink) const {
  Field f(c, r, 25, 1);
  const SkPaint line = round(ink, 2.2f);
  c->drawPath(svg("M4.5 7.5A10 10 0 1 1 3 12.5M4 2.5V8H9.5"), line);
  c->translate(13, 12.5f);
  const float a = fLeft * 2 * kPi, b = 2.1f + 0.9f * std::sin(std::min(fLeft, 1.f) * kPi);  // the long hand and the short one
  c->drawLine(0, 0, 6 * std::sin(a), -6 * std::cos(a), line);
  c->drawLine(0, 0, 4.2f * std::sin(b), -4.2f * std::cos(b), line);
}

// ============================================================================================ Messages

BellButton::BellButton(std::function<void()> click) : MovingButton("", nullptr, std::move(click)) { pictured = true; }

void BellButton::picture(SkCanvas* c, const Ctx&, const SkRect& r, SkColor ink) const {
  Field f(c, r, 24, 1);
  const float t = ran(), a = t < 0 ? 0 : 22 * std::exp(-2.2f * t) * std::sin(t * 13) * std::min(1.f, ((float)kRing - t) * 4);
  c->translate(12, 2.5f);
  c->save();
  c->rotate(a * 1.5f);
  c->drawCircle(0, 17.6f, 2.5f, fillP(ink));
  c->restore();
  c->rotate(a);
  c->drawPath(svg("M-8.5 14C-6.200 11.8 -7 1 0 1S6.200 11.8 8.500 14z"), round(ink, 2));
}

// ============================================================================================ the keyboard window

KeysButton::KeysButton(std::function<void()> click) : MovingButton("", nullptr, std::move(click)) { pictured = true; }

uint32_t KeysButton::keyOf(int pitch) {
  static constexpr int key[12] = {0, 4, 1, 5, 2, 3, 6, 0, 4, 1, 5, 2};  // C C# D D# E F F# G G# A A# B
  return 1u << key[((pitch % 12) + 12) % 12];
}

void KeysButton::hold(uint32_t keys) {
  if (keys == fHeld) return;
  const uint32_t up = fHeld & ~keys;
  fHeld = keys;
  const uint32_t was = fShown;
  if (Tween::instant || !window()) fShown = keys;
  else {
    fShown |= keys;
    if (up) run(0.11, true);  // a short note can be seen too
  }
  if (fShown != was) invalidate();
}

void KeysButton::picture(SkCanvas* c, const Ctx& x, const SkRect& r, SkColor ink) const {
  constexpr float w = 20, h = 14, key = w / 4, bw = 2.8f, bh = 7.6f;
  SkAutoCanvasRestore ar(c, true);
  c->translate(std::round(r.centerX() - w / 2), std::round(r.centerY() - h / 2));
  const bool on = onFn ? onFn() : fOn;
  const SkColor down = on ? ink : x.th.flat ? x.th.accent : pageC(0xff4cc9f0);  // on its lit face the key is filled in the writing's colour
  const SkRRect frame = SkRRect::MakeRectXY(SkRect::MakeWH(w, h), 1.8f, 1.8f);
  auto black = [&](int i, float more) { return SkRect::MakeXYWH(key * (i + 1) - bw / 2, 0, bw, bh + ((fShown >> (4 + i)) & 1 ? 1.6f : 0) + more); };
  {
    SkAutoCanvasRestore in(c, true);
    for (int i = 0; i < 3; ++i) c->clipRect(black(i, 1).makeOutset(1, 0), SkClipOp::kDifference, true);
    for (int i = 0; i < 4; ++i) {
      if (!((fShown >> i) & 1)) continue;
      SkRRect k;
      const float a = i == 0 ? 1.8f : 0.4f, b = i == 3 ? 1.8f : 0.4f;
      const SkVector rad[4] = {{a, a}, {b, b}, {b, b}, {a, a}};
      k.setRectRadii(SkRect::MakeXYWH(i * key, 0, key, h), rad);
      c->drawRRect(k, fillP(down));
    }
    const SkPaint line = round(ink, 1.1f);
    for (int i = 1; i < 4; ++i) c->drawLine(i * key, 0.5f, i * key, h - 0.5f, line);
  }
  c->drawRRect(frame, round(ink, 1.3f));
  for (int i = 0; i < 3; ++i) c->drawRect(black(i, 0), fillP((fShown >> (4 + i)) & 1 ? down : ink));
}

// ============================================================================================ Low latency

BoltButton::BoltButton(std::string text, std::function<void()> click) : MovingButton(std::move(text), nullptr, std::move(click)) { pictured = true; }

void BoltButton::picture(SkCanvas* c, const Ctx&, const SkRect& r, SkColor ink) const {
  Field f(c, r, 24, 1);
  c->drawPath(svg("M13.6 1.5L4.6 13.4H11L9.4 22.500L19 10H12.700z"), fillP(ink));
  if (ran() < 0) return;
  const float t = ran() / (float)kPass;
  static constexpr float streak[2][4] = {{6, 0, 9, 3}, {17, 0.3f, 7, 0}};  // height, when, how long, how far from the bolt
  for (auto& s : streak) {
    const float u = std::clamp((t - s[1]) / 0.7f, 0.f, 1.f);
    if (u <= 0 || u >= 1) continue;
    const float end = way(5, -12, soft(u)) - s[3], len = s[2] * std::sin(u * kPi);
    c->drawLine(end, s[0], end + len, s[0], round(withAlpha(ink, 0.6f * std::sin(u * kPi)), 1.8f));
  }
}

// ============================================================================================ Record automation

namespace {
std::vector<float> restLine() {
  std::vector<float> y((size_t)CurveButton::kN);
  for (int i = 0; i < CurveButton::kN; ++i) y[(size_t)i] = 0.5f + 0.42f * std::sin(i * 0.36f - 1.2f) * (0.7f + 0.3f * std::sin(i * 0.13f));
  return y;
}
}  // namespace

CurveButton::CurveButton(std::string text, std::function<void()> click) : WebButton(std::move(text), nullptr, std::move(click)), fY(restLine()) { pictured = true; }

void CurveButton::rest() {
  fY = restLine();
  fPen = false;
  fLast = -1;
  invalidate();
}

void CurveButton::heard(double now, double v, bool writing) {
  if (writing != fPen) { fPen = writing; invalidate(); }
  if (v < 0) return;  // nothing plays: the line stays as it is
  if (fLast >= 0 && now - fLast < kStep) return;
  fLast = now;
  const float y = std::clamp((float)v, 0.f, 1.f);
  const bool level = std::all_of(fY.begin(), fY.end(), [y](float o) { return std::fabs(o - y) < 0.004f; });
  if (level) return;  // it holds: the same picture
  std::move(fY.begin() + 1, fY.end(), fY.begin());
  fY.back() = y;
  invalidate();
}

void CurveButton::picture(SkCanvas* c, const Ctx& x, const SkRect& r, SkColor ink) const {
  const float left = std::round(r.centerX() - 15), top = r.top() + 4.4f, h = r.height() - 6.6f;
  auto y = [&](size_t i) { return top + h * (1 - fY[i]); };
  SkPathBuilder p;
  p.moveTo(left, y(0));
  for (size_t i = 1; i < fY.size(); ++i) p.lineTo(left + (float)i, y(i));
  c->drawPath(p.detach(), round(ink, 1.6f));
  const SkPoint end{left + (float)fY.size() - 1, y(fY.size() - 1)};
  const bool on = onFn ? onFn() : fOn;
  const SkColor red = calmC(pageC(0xffff5a5a));
  if (fPen) {  // a pen that stands on the line's end
    SkAutoCanvasRestore ar(c, true);
    c->translate(end.x(), end.y());
    c->scale(0.54f, 0.54f);
    c->drawPath(svg("M0 0L1-5.500L9.500-14L13-10.500L4.500-2z"), fillP(red));
    return;
  }
  SkPaint dot = fillP(red);
  if (!on) { dot.setStroke(true); dot.setStrokeWidth(1.4f); }
  c->drawCircle(end.x() + 2.4f, end.y(), on ? 2.9f : 2.3f, dot);
}

// ============================================================================================ the Mixer's sliders

// Short on purpose (Ilja, 26 Dec 2026): seen, and over before anyone waits for it
double slidersLength(SlidersMove m) { return m == SlidersMove::Close ? 0.36 : m == SlidersMove::Open ? 0.26 : 0; }

SlidersPose slidersAt(SlidersMove m, float t, const float (&at)[3]) {
  SlidersPose p;
  for (int i = 0; i < 3; ++i) p.y[i] = at[i];
  if (m == SlidersMove::None) return p;
  const float u = std::clamp(t / (float)slidersLength(m), 0.f, 1.f);
  static constexpr float kWay[3] = {-1, 1, -1};  // the outer two go up while the middle one goes down
  for (int i = 0; i < 3; ++i) {
    const float rest = at[i], late = i * 0.08f;
    if (m == SlidersMove::Close) {
      // up to the spring of its stream, down with it into the one, and out of that again to its place
      const float up = soft(u / 0.2f), in = std::clamp((u - 0.2f - late) / 0.34f, 0.f, 1.f), out = soft((u - 0.68f - late * 0.7f) / 0.2f);
      p.y[i] = way(way(way(rest, 3, up), 21, in * in * (1.6f - 0.6f * in)), rest, out);
    } else {
      const float s = std::clamp((u - late) / (1 - 2 * 0.08f), 0.f, 1.f);
      p.y[i] = std::clamp(rest + kWay[i] * 4.5f * std::sin(s * 2 * kPi) * (1 - 0.45f * s), SlidersPose::kUp, SlidersPose::kDown);
    }
  }
  if (m == SlidersMove::Close) p.bend = soft(u / 0.22f) - soft((u - 0.64f) / 0.26f);
  return p;
}

void drawSliders(SkCanvas* c, const SkRect& r, const SlidersPose& p, SkColor ink) {
  constexpr float kTop = 1.5f, kJoin = 14, kEnd = 22.5f, kMid = SlidersPose::kWide / 2;
  Field f(c, r, SlidersPose::kWide);
  const float b = std::clamp(p.bend, 0.f, 1.f), ring = way(3, 2.3f, b);
  SkPoint at[3];
  SkPath line[3];
  for (int i = 0; i < 3; ++i) {
    const float x = 4.5f + 9.5f * i, to = way(x, kMid, b);
    SkPathBuilder pb;
    pb.moveTo(x, kTop);
    pb.cubicTo(x, 8, to, 7, to, kJoin);
    pb.lineTo(to, kEnd);
    line[i] = pb.detach();
    // the place on the line at the ring's height: the curve goes down all the way, so halving finds it
    float lo = 0, hi = 1;
    auto bez = [](float a, float b1, float c1, float d, float t) { const float q = 1 - t; return q * q * q * a + 3 * q * q * t * b1 + 3 * q * t * t * c1 + t * t * t * d; };
    for (int k = 0; k < 14; ++k) { const float m = (lo + hi) / 2; (bez(kTop, 8, 7, kJoin, m) < p.y[i] ? lo : hi) = m; }
    at[i] = {p.y[i] >= kJoin ? to : bez(x, x, to, to, lo), p.y[i]};
  }
  {
    SkAutoCanvasRestore open(c, true);  // the rings are hollow: no line runs through them, until they are drops
    if (b < 0.98f)
      for (const SkPoint& a : at) {
        SkPathBuilder hole;
        hole.addCircle(a.x(), a.y(), ring);
        c->clipPath(hole.detach(), SkClipOp::kDifference, true);
      }
    for (const SkPath& l : line) c->drawPath(l, round(ink, 1.8f));
    if (b > 0.02f) c->drawLine(kMid, kJoin, kMid, kEnd, round(withAlpha(ink, soft(b * 3 - 2)), 3));  // the one is thicker
  }
  const float g = std::clamp(p.grip, 0.f, 1.f) * (1 - b);
  if (g > 0.02f) {  // where 0 dB is
    const float zero = SlidersPose::at(std::sqrt(0.5f));
    for (int i = 0; i < 3; ++i) c->drawLine(4.5f + 9.5f * i - 4.5f, zero, 4.5f + 9.5f * i + 4.5f, zero, round(withAlpha(ink, 0.45f * g), 1));
  }
  for (const SkPoint& a : at) {
    // a ring at rest; under the pointer it widens into a fader's cap, solid
    const float w = way(ring, 3.7f, g), h = way(ring, 2.4f, g), q = way(ring, 1.2f, g);
    const SkRRect cap = SkRRect::MakeRectXY(SkRect::MakeLTRB(a.x() - w, a.y() - h, a.x() + w, a.y() + h), q, q);
    if (const float solid = std::max(b, g); solid > 0.02f) c->drawRRect(cap, fillP(withAlpha(ink, solid)));
    c->drawRRect(cap, round(ink, 1.8f * (1 - 0.5f * g)));
  }
}

// ============================================================================================ the assistant

void drawAxolotl(SkCanvas* c, const SkRect& r, SkColor ink, float t) {
  SkAutoCanvasRestore ar(c, true);
  c->translate(r.left(), r.top());
  c->scale(r.width() / 20, r.height() / 20);
  float gill = 0, open = 1, look = 0;
  if (t >= 0) {
    const float u = std::clamp(t / (float)kAxolotlMove, 0.f, 1.f);
    gill = 9 * std::sin(u * kPi) * std::sin(u * 5 * 2 * kPi / 2);
    look = 0.75f * (soft((u - 0.12f) * 9) - 2 * soft((u - 0.42f) * 9) + soft((u - 0.7f) * 9));
    open = 1 - soft(1 - std::fabs(u - 0.88f) * 16);
  }
  for (int s = 0; s < 2; ++s) {
    SkAutoCanvasRestore side(c, true);
    c->rotate(s ? -gill : gill, s ? 14.7f : 5.3f, 11.4f);
    c->drawPath(svg(s ? "M14.700 9.600Q16.500 8.300 16.600 6.100M15.200 11.300Q17.300 10.900 18.300 9.200M14.700 13.200Q16.700 13.900 18 13"
                      : "M5.300 9.600Q3.500 8.300 3.400 6.100M4.800 11.300Q2.700 10.900 1.700 9.200M5.300 13.200Q3.300 13.900 2 13"), round(ink, 1.4f));
  }
  c->drawPath(svg("M15.200 11.400a5.200 3.900 0 1 1-10.400 0a5.200 3.900 0 1 1 10.400 0z"), round(ink, 1.6f));
  for (float cx : {7.9f, 12.1f}) c->drawOval(SkRect::MakeXYWH(cx + look - 0.85f, 10.9f - 0.85f * std::max(0.18f, open), 1.7f, 1.7f * std::max(0.18f, open)), fillP(ink));
  c->translate(look * 0.7f, 0);
  c->drawPath(svg("M8.800 12.900q1.200.7 2.400 0"), round(ink, 1.1f));
}

// ============================================================================================ T+ and the moon

void drawTimeSign(SkCanvas* c, const Ctx& x, const TimeSign& s, float k, float turn, SkColor amber, SkColor planet) {
  const SkFont f = x.text.inter(x.th.flat ? 600 : 700, s.size);
  const float half = s.size * 0.36f;  // from the letters' middle down to the line they stand on
  const float wT = utf8::width(f, "T");
  if (k <= 0) {
    const SkPoint t{s.plus.x() - utf8::width(f, "T+") + utf8::width(f, "+") / 2, s.plus.y() + half};
    utf8::draw(c, "T+", t.x(), t.y(), f, fillP(amber));
    return;
  }
  const float go = soft(k), a = turn * 2 * kPi + 0.6f, tilt = -18 * kPi / 180, rx = s.r * 2.25f, ry = s.r * 0.95f;
  const float ox = rx * std::cos(a), oy = ry * std::sin(a);
  const SkPoint orbit{s.at.x() + ox * std::cos(tilt) - oy * std::sin(tilt), s.at.y() + ox * std::sin(tilt) + oy * std::cos(tilt)};
  // the + takes a bow over the planet on its way to the orbit
  const SkPoint moon{way(s.plus.x(), orbit.x(), go), way(s.plus.y(), orbit.y(), go) - s.r * 1.1f * std::sin(go * kPi)};
  const bool before = k < 1 || std::sin(a) > 0;  // nearer to us than the planet
  auto drawMoon = [&] {
    const float arm = s.size * 0.27f * (1 - soft(k * 1.5f));
    if (arm > 0.2f) {
      const SkPaint p = round(amber, s.size * 0.12f);
      c->drawLine(moon.x() - arm, moon.y(), moon.x() + arm, moon.y(), p);
      c->drawLine(moon.x(), moon.y() - arm, moon.x(), moon.y() + arm, p);
    }
    c->drawCircle(moon, s.r * 0.46f * soft(k * 1.6f - 0.2f), fillP(amber));
  };
  {
    SkAutoCanvasRestore ar(c, true);
    c->rotate(-18, s.at.x(), s.at.y());
    c->drawOval(SkRect::MakeLTRB(s.at.x() - rx, s.at.y() - ry, s.at.x() + rx, s.at.y() + ry), round(withAlpha(planet, 0.42f * soft(k * 2 - 1)), 1));
  }
  if (!before) drawMoon();
  c->drawCircle(s.at, s.r * soft(k * 1.4f - 0.1f), fillP(planet));
  if (const float t = 1 - soft(k * 1.5f); t > 0.02f) {  // the T goes into the planet
    const SkPoint rest{s.plus.x() - utf8::width(f, "T+") + utf8::width(f, "+") / 2 + wT / 2, s.plus.y()};
    SkAutoCanvasRestore ar(c, true);
    c->translate(way(s.at.x(), rest.x(), t), way(s.at.y(), rest.y(), t));
    c->scale(t, t);
    utf8::draw(c, "T", -wT / 2, half, f, fillP(amber));
  }
  if (before) drawMoon();
}

}  // namespace fn::ui
