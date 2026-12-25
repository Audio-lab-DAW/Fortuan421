#include "core/ui/live_sign.h"

#include <algorithm>
#include <cmath>

#include "core/ui/anim.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"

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
}  // namespace

float signWidth(Sign s, float h) {
  const float w = s == Sign::Cassette ? 32 : s == Sign::Cartouche ? 33 : s == Sign::Reel ? 34 : 22;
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

SignView::SignView(Sign s, float h) : fSign(s) {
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
