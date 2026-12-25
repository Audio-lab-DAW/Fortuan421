#include "core/ui/live_sign.h"

#include <algorithm>
#include <cmath>

#include "core/ui/anim.h"
#include "core/ui/theme.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/core/SkPathUtils.h"

namespace fn::ui {
namespace {
constexpr float kGrid = 24;       // the signs are drawn on a field 24 high
constexpr double kTurn = 180;     // degrees a second
constexpr float kDeg = 57.29578f;

SkRect round(SkPoint o, float r) { return SkRect::MakeLTRB(o.x() - r, o.y() - r, o.x() + r, o.y() + r); }
float angle(double turned, double speed) { return (float)std::fmod(turned * kTurn * speed, 360.0); }

// a full circle with a gap w wide straight through it: two caps
void slotted(SkPathBuilder& p, SkPoint o, float r, float w, float deg) {
  const float a = std::asin(w / 2 / r) * kDeg;
  for (float side : {0.f, 180.f}) {
    p.arcTo(round(o, r), deg + side + a, 180 - 2 * a, true);
    p.close();
  }
}
// a full circle with a round hole in the middle and a gap from there to its edge
void notched(SkPathBuilder& p, SkPoint o, float r, float hole, float w, float deg) {
  const float a = std::asin(w / 2 / r) * kDeg, b = std::asin(std::min(1.f, w / 2 / hole)) * kDeg;
  p.arcTo(round(o, r), deg + a, 360 - 2 * a, true);
  p.arcTo(round(o, hole), deg + 360 - b, -(360 - 2 * b), false);
  p.close();
}
SkPoint around(SkPoint o, float r, float a) { return {o.x() + r * std::cos(a), o.y() + r * std::sin(a)}; }
SkColor faded(SkColor c, float a) { return SkColorSetA(c, (U8CPU)std::lround(SkColorGetA(c) * std::clamp(a, 0.f, 1.f))); }
constexpr float kPi = 3.14159265f;

// the holes in the piano's paper: start, length, row; the pattern comes round after 36
constexpr float kHoles[][3] = {{0, 6, 3}, {7, 3, 1}, {8, 5, 2}, {14, 4, 0}, {16, 7, 3}, {20, 3, 1}, {25, 5, 2}, {30, 4, 0}};
}  // namespace

float signWidth(Sign s, float h) {
  float w = 24;
  switch (s) {
    case Sign::Cassette: w = 32; break;
    case Sign::Cartouche: w = 33; break;
    case Sign::Reel: case Sign::Prism: w = 34; break;
    case Sign::Mic: w = 22; break;
    case Sign::Crystal: case Sign::Radar: w = 24; break;
    case Sign::Dish: case Sign::Press: w = 28; break;
    case Sign::Cradle: w = 40; break;
    case Sign::Roll: w = 30; break;
    case Sign::Record: w = 29; break;
  }
  return w * h / kGrid;
}

void drawSign(SkCanvas* c, Sign s, SkPoint at, float h, SkColor ink, double turned, float value) {
  SkAutoCanvasRestore ar(c, true);
  c->translate(at.x(), at.y());
  c->scale(h / kGrid, h / kGrid);
  SkPaint fill;
  fill.setAntiAlias(true);
  fill.setColor(ink);
  SkPaint line = fill;
  line.setStyle(SkPaint::kStroke_Style);
  line.setStrokeWidth(2);
  line.setStrokeCap(SkPaint::kRound_Cap);
  line.setStrokeJoin(SkPaint::kRound_Join);
  SkPathBuilder p;
  switch (s) {
    case Sign::Cassette: {
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(1.5f, 3.5f, 29, 17), 1, 1), line);
      SkPathBuilder foot;
      foot.moveTo(10, 20.5f); foot.lineTo(11.6f, 17.1f); foot.lineTo(20.4f, 17.1f); foot.lineTo(22, 20.5f);
      line.setStrokeWidth(1.6f);
      c->drawPath(foot.detach(), line);
      const float a = angle(turned, 1);
      slotted(p, {10.5f, 10.3f}, 3.4f, 1.7f, a);
      slotted(p, {21.5f, 10.3f}, 3.4f, 1.7f, a + 90);
      c->drawPath(p.detach(), fill);
      break;
    }
    case Sign::Cartouche: {
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(1.5f, 3.5f, 26, 17), 8.5f, 8.5f), line);
      c->drawLine(31.5f, 4, 31.5f, 20, line);
      // the tape goes from the left pack to the right one: what one loses in area the other wins
      const float k = value < 0 ? 0.3f : std::min(value, 1.f), big = 5.2f * 5.2f, small = 2.4f * 2.4f;
      const float l = std::sqrt(big + (small - big) * k), r = std::sqrt(small + (big - small) * k);
      // the packs turn at one speed, whatever their size: a speed that follows the size would make them jump as it changes
      notched(p, {9.7f, 12}, l, 1.2f, 1.5f, angle(turned, 1));
      notched(p, {19.3f, 12}, r, 1.2f, 1.5f, angle(turned, 1) + 120);
      c->drawPath(p.detach(), fill);
      break;
    }
    case Sign::Reel: {
      line.setStrokeWidth(1.8f);
      c->drawLine(12.93f, 3.96f, 29.7f, 9.03f, line);
      c->drawLine(12.93f, 20.04f, 29.7f, 14.97f, line);
      const SkPoint o{10.5f, 12};
      p.setFillType(SkPathFillType::kEvenOdd);
      p.addCircle(o.x(), o.y(), 9.3f);
      p.addCircle(o.x(), o.y(), 1.5f);
      const float a = angle(turned, 0.7);
      for (int i = 0; i < 3; ++i) {
        const float q = (a - 90 + 120 * i) / kDeg;
        p.addCircle(o.x() + 5.4f * std::cos(q), o.y() + 5.4f * std::sin(q), 2.4f);
      }
      c->drawPath(p.detach(), fill);
      SkPathBuilder roller;
      notched(roller, {28.8f, 12}, 4, 0.8f, 1.6f, angle(turned, 1.63));
      c->drawPath(roller.detach(), fill);
      break;
    }
    case Sign::Mic: {
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(6, 1.5f, 10, 13), 5, 5), line);
      SkPathBuilder stand;
      stand.arcTo(SkRect::MakeLTRB(2.5f, 2, 19.5f, 19), 180, -180, true);
      stand.moveTo(11, 19); stand.lineTo(11, 22.5f);
      stand.moveTo(7, 22.5f); stand.lineTo(15, 22.5f);
      c->drawPath(stand.detach(), line);
      line.setStrokeWidth(5.6f);
      if (value > 0) c->drawLine(11, 11.3f, 11, 11.2f - 6.3f * std::min(value, 1.f), line);
      break;
    }
    case Sign::Prism: {
      c->drawLine(1, 15.5f, 9, 12.3f, line);
      // the glass, with a slot where the light goes through it
      p.moveTo(14, 3); p.lineTo(18.02f, 10.8f); p.lineTo(9.98f, 10.8f); p.close();
      p.moveTo(9.21f, 12.3f); p.lineTo(18.79f, 12.3f); p.lineTo(23, 20.5f); p.lineTo(5, 20.5f); p.close();
      c->drawPath(p.detach(), fill);
      const Theme& th = pageTheme();
      const SkColor beams[4] = {th.meter[3], th.meter[2], th.meter[1], th.accent};
      for (int i = 0; i < 4; ++i) {
        const float k = value < 0 ? 0.8f + 0.2f * (float)std::sin(turned * 4 - i * 1.3) : std::clamp(value * 4 - i, 0.f, 1.f);
        if (k <= 0.03f) continue;
        line.setColor(beams[i]);
        c->drawLine(20.5f, 12.2f, 20.5f + 12.3f * k, 12.2f + (4.5f + 4.8f * i - 12.2f) * k, line);
      }
      break;
    }
    case Sign::Crystal: {
      const float k = value < 0 ? 0.62f + 0.38f * (float)std::sin(turned * 1.6) : std::min(value, 1.f);
      const float arm = 10 * std::min(1.f, 0.34f + k * 1.1f), twig = 4.2f * std::clamp((k - 0.4f) / 0.6f, 0.f, 1.f);
      const SkPoint o{12, 12};
      for (int i = 0; i < 6; ++i) {
        const float a = i * kPi / 3 - kPi / 2;
        p.moveTo(o); p.lineTo(around(o, arm, a));
        if (twig <= 0.1f) continue;
        const SkPoint fork = around(o, 5.8f, a);
        p.moveTo(around(fork, twig, a + 0.9f)); p.lineTo(fork); p.lineTo(around(fork, twig, a - 0.9f));
      }
      line.setStrokeWidth(1.7f);
      c->drawPath(p.detach(), line);
      break;
    }
    case Sign::Radar: {
      const SkPoint o{12, 12};
      c->drawCircle(o, 10.2f, line);
      const double turn = turned * 150;
      const float a = (float)std::fmod(turn, 360.0);
      for (int i = 0; i < 2; ++i) {  // the light behind the beam, in two steps
        fill.setColor(faded(ink, i ? 0.3f : 0.6f));
        SkPathBuilder w;
        w.moveTo(o); w.arcTo(round(o, 9.1f), a - 30 * (i + 1), 30, false); w.close();
        c->drawPath(w.detach(), fill);
      }
      c->drawLine(o, around(o, 9, a / kDeg), line);
      constexpr float dots[3][3] = {{16.5f, 7.5f, 315}, {7, 9, 211}, {13.5f, 17.5f, 75}};  // where, and at which angle the beam finds it
      for (auto& d : dots) {
        const float since = std::fmod(a - d[2] + 720, 360.f);
        fill.setColor(faded(ink, std::max(0.12f, 1 - since / 300)));
        c->drawCircle(d[0], d[1], 1.9f, fill);
      }
      break;
    }
    case Sign::Dish: {
      c->save();
      c->translate(10, 11);
      c->rotate(45);
      line.setStrokeWidth(1.8f);
      p.addArc(round({0, 0}, 8.5f), 0, 180); p.close();
      c->drawPath(p.detach(), line);
      const float k = value < 0 ? 0.6f : std::min(value, 1.f);
      if (k > 0.02f) {
        const float up = std::asin(8.2f * (1 - k) / 8.5f) * kDeg;
        SkPathBuilder in;
        in.addArc(round({0, 0}, 8.5f), up, 180 - 2 * up); in.close();
        c->drawPath(in.detach(), fill);
      }
      line.setStrokeWidth(1.7f);
      c->drawLine(0, 0, 0, -4, line);
      c->drawCircle(0, -4.5f, 1.7f, fill);
      c->restore();
      SkPathBuilder foot;
      foot.moveTo(6, 18.5f); foot.lineTo(3.5f, 22.5f); foot.lineTo(13, 22.5f);
      line.setStrokeWidth(2);
      c->drawPath(foot.detach(), line);
      line.setStrokeWidth(1.7f);
      for (double o : {0.0, 0.5}) {  // waves that come in
        const float f = (float)std::fmod(turned * 0.9 + o, 1.0);
        line.setColor(faded(ink, std::min({1.f, f * 4, (1 - f) * 4})));
        c->drawArc(round({13.2f, 7.8f}, 7.7f - 4.2f * f), -45 - 0.55f * kDeg, 1.1f * kDeg, false, line);
      }
      break;
    }
    case Sign::Cradle: {
      c->drawLine(5, 2.5f, 35, 2.5f, line);
      line.setStrokeWidth(1.3f);
      const float a = (float)std::sin(turned * 4.4) * 30 / kDeg;
      for (int i = 0; i < 5; ++i) {
        const float x = 10 + 5.f * i, q = i == 0 ? std::max(0.f, a) : i == 4 ? std::min(0.f, a) : 0;
        const SkPoint top{x, 3};
        c->drawLine(top, around(top, 13, q + kPi / 2), line);
        c->drawCircle(around(top, 15.5f, q + kPi / 2), 2.5f, fill);
      }
      break;
    }
    case Sign::Roll: {
      c->drawLine(2, 1.5f, 2, 22.5f, line);
      c->drawLine(28, 1.5f, 28, 22.5f, line);
      p.setFillType(SkPathFillType::kEvenOdd);
      p.addRect(SkRect::MakeXYWH(4.5f, 3.5f, 21, 17));
      for (auto& n : kHoles) {
        const float x = (float)std::fmod(n[0] + 36 - std::fmod(turned * 6, 36.0), 36.0) - 3;
        const float l = std::max(5.5f, x), r = std::min(24.5f, x + n[1]), y = 6.6f + n[2] * 3.6f;
        if (r - l > 0.3f) p.addRect(SkRect::MakeLTRB(l, y - 1.25f, r, y + 1.25f));
      }
      c->drawPath(p.detach(), fill);
      break;
    }
    case Sign::Record: {
      const SkPoint o{11.5f, 12};
      p.setFillType(SkPathFillType::kEvenOdd);
      p.addCircle(o.x(), o.y(), 10.5f);
      p.addCircle(o.x(), o.y(), 1.6f);
      const float a = angle(turned, 1);
      for (float side : {0.f, 180.f})  // the light on the grooves
        for (auto [r, half] : {std::pair{7.45f, 14.8f}, {4.83f, 27.1f}}) {
          p.arcTo(round(o, r + 0.85f), a + side - half, 2 * half, true);
          p.arcTo(round(o, r - 0.85f), a + side + half, -2 * half, false);
          p.close();
        }
      c->save();
      SkPaint wide = line;  // the arm stands clear of the record
      wide.setStrokeWidth(5);
      SkPathBuilder arm;
      arm.moveTo(26, 6); arm.lineTo(26, 13.5f); arm.lineTo(19.2f, 18.9f);
      const SkPath bent = arm.detach();
      c->clipPath(skpathutils::FillPathWithPaint(bent, wide), SkClipOp::kDifference, true);
      c->drawPath(p.detach(), fill);
      c->restore();
      c->drawPath(bent, line);
      c->drawCircle(26, 4, 2.5f, fill);
      break;
    }
    case Sign::Press: {
      SkPathBuilder frame;
      frame.moveTo(4, 19); frame.lineTo(4, 2); frame.lineTo(24, 2); frame.lineTo(24, 19);
      c->drawPath(frame.detach(), line);
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(1.5f, 19, 25, 4), 0.6f, 0.6f), fill);
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(7.5f, 16, 13, 1.9f), 0.9f, 0.9f), fill);
      const float k = (float)std::fmod(turned * 0.7, 1.0), z = k < 0.35f ? k / 0.35f : k < 0.5f ? 1 : k < 0.85f ? 1 - (k - 0.5f) / 0.35f : 0;
      const float y = 4.7f + 6.8f * z * z * (3 - 2 * z);
      line.setStrokeWidth(2.6f);
      c->drawLine(14, 2, 14, y, line);
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(6, y, 16, 4), 0.6f, 0.6f), fill);
      break;
    }
  }
}

bool SignRun::step(double now) {
  if (fLast < 0) { fLast = now; return true; }
  if (now - fLast < 0.030) return false;  // a little under a thirtieth: 60 a second gives every second frame
  if (!Tween::instant) fTurned += std::min(now - fLast, 0.1);
  fLast = now;
  return true;
}

bool HeardSound::begin(const std::string& key, const std::function<void()>& play) {
  const int was = sounding ? sounding() : -1;
  play();
  const int no = sounding ? sounding() : -1;
  if (no < 0 || no == was) return any();  // it could not be read: what sounded before still does
  fKey = key;
  fNo = no;
  fRun.rest();
  return true;
}

HeardSound::Step HeardSound::tick(double now) {
  if (fNo < 0) return End;
  if (!fRun.step(now)) return Wait;
  if (sounding && sounding() == fNo) return Tween::instant ? Wait : Draw;
  fNo = -1;
  fRun.rest();
  return End;
}

SignView::SignView(Sign s, float h) : fSign(s), fH(h) {
  width(signWidth(s, h));
  height(h);
  shrink(0);
}

void SignView::run(bool on) {
  if (on == fOn) return;
  fOn = on;
  fRun.rest();
  if (on) animate();
  invalidate();
}

void SignView::show(Sign s) {
  if (s == fSign) return;
  fSign = s;
  width(signWidth(s, fH));
  relayout();
  invalidate();
}

void SignView::work(Sign s, float v) {
  show(s);
  value(v);
  if (hidden()) { setHidden(false); relayout(); }
  run(true);
}

void SignView::rest() {
  run(false);
  if (!hidden()) { setHidden(true); relayout(); }
}

void SignView::value(float v) {
  if (std::fabs(v - fValue) < 0.002f) return;
  fValue = v;
  invalidate();
}

void SignView::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  drawSign(c, fSign, {b.left(), b.top()}, b.height(), ink ? ink(x.th) : x.th.accent, fRun.turned(), fValue);
}

bool SignView::tick(double now) {
  if (fOn && fRun.step(now) && !Tween::instant) invalidate();
  return fOn;
}

}  // namespace fn::ui
