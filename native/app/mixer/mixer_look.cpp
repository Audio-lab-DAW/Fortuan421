#include "mixer/mixer_look.h"
#include "mixer/pic_view.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "core/safe_text.h"
#include "core/ui/materials.h"
#include "mixer/fader_looks.h"
#include "mixer/strip_draw.h"
#include "yoga/Yoga.h"

namespace fn::ui {
namespace {

constexpr SkColor kOrange = 0xffff9d3c, kTrack = 0xff4f8dff;

SkPaint ink(SkColor c) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(c);
  return p;
}
SkPaint pen(SkColor c, float w = 1.4f) {
  SkPaint p = ink(c);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  return p;
}
void box(SkCanvas* c, float x, float y, float w, float h, SkColor col, float r = 1.5f) {
  if (w > 0 && h > 0) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x, y, w, h), r, r), ink(col));
}
bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }

// the inks of one picture: dimmed as a whole when it is not lit
struct Inks {
  SkColor hi, lo, face, acc, ok, unit, rec, org, trk;
  Inks(const Theme& t, bool lit) {
    const float a = lit ? 1.f : 0.5f;
    hi = withAlpha(t.ink, a);
    lo = withAlpha(t.mut, lit ? 0.8f : 0.45f);
    face = withAlpha(mix(t.ink, t.panel2, 0.22f), lit ? 1.f : 0.7f);
    acc = withAlpha(t.accent, a);
    ok = withAlpha(t.ok, a);
    unit = withAlpha(t.unit, a);
    rec = withAlpha(t.rec, a);
    org = withAlpha(kOrange, a);
    trk = withAlpha(kTrack, a);
  }
};

constexpr SkColor kLowC = 0xffff8a6a, kMidC = 0xffe2bf63, kHighC = 0xff7fd6c2, kBadC = 0xffff4b6a;  // the three parts of the sound; a clash

// the pictures of a channel (MixerOpts::pic + 1, 0 = none), as they look when a sound plays. 3, 5 and 7 were the stereo
// field, the level meters and the fun pictures: they draw what stands in their place
void drawPic(SkCanvas* c, const Theme& t, const Inks& k, int pic, const SkRect& r) {
  c->drawRRect(SkRRect::MakeRectXY(r, 2, 2), ink(t.display));
  c->save();
  c->clipRect(r.makeInset(1, 1));
  const float w = r.width(), h = r.height(), cx = r.centerX(), cy = r.centerY();
  auto wob = [](float q) { return std::fabs(std::sin(q * 0.9f) * std::cos(q * 0.23f + 0.4f)); };
  const float a = SkColorGetA(k.hi) / 255.f;  // dimmed as a whole when it is not lit
  auto band = [&](int i, float v, SkColor col) {  // one of Tone's three bands, as an outline
    const float bw = (w - 8) / 3, x0 = r.left() + 3 + i * (bw + 1), bh = (h - 5) * v;
    const SkRect q = SkRect::MakeXYWH(x0, r.bottom() - 2 - bh, bw, bh);
    c->drawRect(q, ink(withAlpha(col, 0.16f * a)));
    c->drawRect(q.makeInset(.5f, .5f), pen(withAlpha(col, a), 1));
    return q;
  };
  switch (pic == 3 ? 1 : pic == 5 || pic == 7 ? 2 : pic) {
    case 0: c->drawLine(cx - 6, cy + 6, cx + 6, cy - 6, pen(k.lo)); break;
    case 1:  // the stereoscope: the cross with a cloud in it
      c->drawLine(cx, r.top() + 3, cx, r.bottom() - 3, pen(withAlpha(k.lo, 0.5f), 0.8f));
      c->drawLine(r.left() + 4, cy, r.right() - 4, cy, pen(withAlpha(k.lo, 0.5f), 0.8f));
      for (int i = 0; i < 34; ++i) {
        const float q = i * 2.4f, d = std::sqrt(i / 34.f) * h * 0.42f;
        c->drawCircle(cx + std::cos(q) * d * 0.62f + std::sin(q) * d * 0.4f, cy - std::sin(q) * d, 0.8f, ink(k.acc));
      }
      break;
    case 2:
      for (float q = 2; q < w - 2; q += 2) { const float v = 1 + wob(q) * h * 0.38f; box(c, r.left() + q, cy - v, 1.3f, 2 * v, k.trk, 0.6f); }
      break;
    case 4:  // the spectrogram: fine, bright where a pitch sounds
      for (float q = 1; q < w - 1; q += 1.5f)
        for (int b = 0; b < 10; ++b) box(c, r.left() + q, r.bottom() - 1 - (b + 1) * (h - 2) / 10, 1.5f, (h - 2) / 10, withAlpha(k.trk, std::clamp(wob(q * 0.7f + b * 3.1f) * (1.15f - b * 0.09f) * wob(q * 0.21f + 1), 0.04f, 0.95f)), 0);
      break;
    case 6: {  // the spectrum: one curve from low to high
      SkPathBuilder b;
      b.moveTo(r.left() + 2, r.bottom() - 2 - h * 0.5f);
      for (int i = 1; i <= 12; ++i) b.lineTo(r.left() + 2 + (w - 4) * i / 12, r.bottom() - 2 - h * (0.68f - 0.045f * i) * (0.6f + 0.4f * wob(i * 3.f + 1)));
      const SkPath line = b.snapshot();
      b.lineTo(r.right() - 2, r.bottom() - 1).lineTo(r.left() + 2, r.bottom() - 1).close();
      c->drawPath(b.detach(), ink(withAlpha(k.trk, 0.22f * a)));
      c->drawPath(line, pen(k.trk, 1.3f));
      break;
    }
    case 8: {
      SkPathBuilder b;
      b.moveTo(r.left() + 2, cy + h * 0.28f);
      b.cubicTo(r.left() + w * 0.2f, cy - h * 0.1f, r.left() + w * 0.28f, cy - h * 0.42f, r.left() + w * 0.42f, cy);
      b.cubicTo(r.left() + w * 0.55f, cy + h * 0.36f, r.left() + w * 0.66f, cy - h * 0.22f, r.right() - 2, cy - h * 0.2f);
      c->drawLine(r.left() + 2, cy, r.right() - 2, cy, pen(withAlpha(k.lo, 0.4f), 0.8f));
      c->drawPath(b.detach(), pen(k.trk, 1.6f));
      break;
    }
    case 9: band(0, 0.86f, kLowC); band(1, 0.5f, kMidC); band(2, 0.28f, kHighC); break;  // Tone
    case 10: {  // Clash: the other channel as a dashed line, red where both are strong
      band(0, 0.3f, kLowC);
      const SkRect m = band(1, 0.8f, kMidC);
      band(2, 0.4f, kHighC);
      for (float y = m.top() + 5; y < m.bottom() - 1; y += 3) c->drawRect(SkRect::MakeXYWH(m.left(), y, m.width(), 1.3f), ink(withAlpha(kBadC, 0.85f * a)));
      c->drawRect(SkRect::MakeXYWH(m.left(), m.top() + 2, m.width(), 1.5f), ink(withAlpha(kBadC, a)));
      break;
    }
    case 11: {  // Punch: the body, the hit on top of it
      const SkRect q = SkRect::MakeLTRB(r.left() + 4, cy - h * 0.2f, r.right() - 4, cy + h * 0.2f);
      c->drawRect(q.makeInset(.5f, .5f), pen(withAlpha(k.lo, 0.5f), 1));
      c->drawRect(SkRect::MakeLTRB(q.left(), q.top(), q.left() + q.width() * 0.5f, q.bottom()), ink(withAlpha(k.trk, 0.35f * a)));
      c->drawRect(SkRect::MakeLTRB(q.left() + q.width() * 0.5f, q.top(), q.left() + q.width() * 0.82f, q.bottom()), ink(k.trk));
      c->drawRect(SkRect::MakeXYWH(q.left() + q.width() * 0.82f - 1, q.top() - 2, 1.5f, q.height() + 4), ink(k.hi));
      break;
    }
    case 12: {  // Ride: the level against its band, red where it leaves it
      c->drawRect(SkRect::MakeLTRB(r.left() + 1, cy - h * 0.16f, r.right() - 1, cy + h * 0.16f), ink(withAlpha(k.lo, 0.3f)));
      SkPoint last{r.left() + 2, cy};
      for (int i = 1; i <= 12; ++i) {
        const float v = std::sin(i * 0.9f) * 0.1f + (i > 6 && i < 10 ? -0.3f : 0);
        const SkPoint q{r.left() + 2 + (w - 4) * i / 12, cy + v * h};
        c->drawLine(last, q, pen(std::fabs(v) > 0.16f ? withAlpha(kBadC, a) : k.trk, 1.4f));
        last = q;
      }
      break;
    }
    default: break;
  }
  c->restore();
}

// the eight stereo pictures (PicView::Scope), as they look with a sound that is a little wide
void drawScopeLook(SkCanvas* c, const Theme& t, const Inks& k, int kind, const SkRect& r) {
  c->drawRRect(SkRRect::MakeRectXY(r, 2, 2), ink(t.display));
  c->save();
  c->clipRect(r.makeInset(1, 1));
  const float w = r.width(), h = r.height(), cx = r.centerX(), cy = r.centerY(), by = r.bottom() - 2, rx = w / 2 - 3, ry = h - 5;
  const SkPaint grid = pen(withAlpha(k.lo, 0.5f), 0.8f);
  const float a = SkColorGetA(k.hi) / 255.f;
  auto dome = [&] { c->drawArc(SkRect::MakeLTRB(cx - rx, by - ry, cx + rx, by + ry), 180, 180, false, grid); };
  auto at = [&](float ang, float d) { return SkPoint{cx + std::sin(ang) * d * rx, by - std::cos(ang) * d * ry}; };
  auto bell = [](float q, float wd) { return std::exp(-q * q / (wd * wd)); };
  switch (kind) {
    case 0:  // Dots
      dome();
      for (int i = 0; i < 26; ++i) c->drawCircle(at(std::sin(i * 2.4f) * 0.55f, 0.25f + 0.65f * std::fabs(std::sin(i * 1.7f))), 0.75f, ink(k.acc));
      break;
    case 1: {  // Outline
      dome();
      SkPathBuilder b;
      b.moveTo(cx, by);
      for (int i = -8; i <= 8; ++i) b.lineTo(at(i * 0.13f, 0.9f * bell(i / 8.f, 0.55f)));
      b.close();
      const SkPath p = b.detach();
      c->drawPath(p, ink(withAlpha(k.acc, 0.26f * a)));
      c->drawPath(p, pen(k.acc, 1.1f));
      break;
    }
    case 2:  // Rays
      dome();
      for (int i = -4; i <= 4; ++i) c->drawLine({cx, by}, at(i * 0.22f, 0.92f * bell(i / 4.f, 0.6f)), pen(k.acc, 1.2f));
      break;
    case 3: {  // Cross
      SkPathBuilder b;
      b.moveTo(cx, r.top() + 2).lineTo(r.right() - 3, cy).lineTo(cx, r.bottom() - 2).lineTo(r.left() + 3, cy).close();
      c->drawPath(b.detach(), grid);
      c->drawLine(cx, r.top() + 2, cx, r.bottom() - 2, grid);
      c->drawLine(r.left() + 3, cy, r.right() - 3, cy, grid);
      for (int i = 0; i < 26; ++i) {
        const float u = std::sin(i * 1.9f) * 0.7f, v = std::sin(i * 2.7f + 1) * 0.3f * (1 - std::fabs(u));
        c->drawCircle(cx + v * rx, cy - u * (h / 2 - 3), 0.75f, ink(k.acc));
      }
      break;
    }
    case 4: {  // Bar
      const SkRect q = SkRect::MakeLTRB(r.left() + 3, cy - h * 0.22f, r.right() - 3, cy + h * 0.08f);
      c->drawRect(q, ink(withAlpha(k.lo, 0.25f)));
      c->drawRect(SkRect::MakeLTRB(cx - q.width() * 0.22f, q.top(), cx + q.width() * 0.3f, q.bottom()), ink(withAlpha(k.acc, 0.6f * a)));
      c->drawRect(SkRect::MakeXYWH(cx + q.width() * 0.04f - 1, q.top() - 1, 2, q.height() + 2), ink(k.hi));
      c->drawRect(SkRect::MakeLTRB(cx, q.bottom() + 3, cx + q.width() * 0.3f, q.bottom() + 4.5f), ink(k.ok));
      break;
    }
    case 5: {  // Curve
      for (float q : {r.left() + w / 3, cx, r.right() - w / 3}) c->drawLine(q, r.top() + 1, q, r.bottom() - 1, grid);
      SkPathBuilder b;
      for (int i = 0; i <= 16; ++i) { const SkPoint p{r.left() + 2 + (w - 4) * i / 16, by - (h - 5) * bell((i - 8) / 8.f, 0.38f)}; i ? b.lineTo(p) : b.moveTo(p); }
      c->drawPath(b.detach(), pen(k.acc, 1.2f));
      break;
    }
    case 6:  // Over time: the newest row on top
      for (int row = 0; row < 6; ++row) {
        const float mid = cx + std::sin(row * 0.9f) * w * 0.16f, half = w * (0.1f + 0.04f * std::fabs(std::sin(row * 1.3f)));
        c->drawRect(SkRect::MakeLTRB(mid - half, r.top() + 2 + row * (h - 4) / 6, mid + half, r.top() + 2 + (row + 1) * (h - 4) / 6 - 0.6f), ink(withAlpha(k.acc, (0.9f - row * 0.11f) * a)));
      }
      break;
    default: {  // By pitch: thin at the low notes, wide at the high ones
      c->drawLine(r.left() + 2, cy, r.right() - 2, cy, grid);
      SkPathBuilder b;
      b.moveTo(r.left() + 2, cy - 0.5f);
      for (int i = 1; i <= 8; ++i) b.lineTo(r.left() + 2 + (w - 4) * i / 8, cy - 0.5f - (h / 2 - 3) * (i / 8.f) * (0.6f + 0.4f * std::fabs(std::sin(i * 1.3f))));
      for (int i = 8; i >= 0; --i) b.lineTo(r.left() + 2 + (w - 4) * i / 8, cy + 0.5f + (h / 2 - 3) * (i / 8.f) * (0.6f + 0.4f * std::fabs(std::sin(i * 1.3f))));
      b.close();
      const SkPath p = b.detach();
      c->drawPath(p, ink(withAlpha(k.acc, 0.24f * a)));
      c->drawPath(p, pen(k.acc, 1.1f));
      break;
    }
  }
  c->restore();
}

// Column, Twin column and Colour bars: the level in the channel's colour, the average solid under the lighter peak
static void drawColumnDesign(SkCanvas* c, const Theme& t, int n, const SkRect& r, bool lit) {
  const ColumnSize cs = columnSize(n, false);
  c->save();
  c->clipRect(r);
  if (!lit) c->saveLayerAlphaf(&r, 0.6f);
  const float s = 0.8f;
  c->translate(r.left(), r.top());
  c->scale(s, s);
  const float w = r.width() / s, h = r.height() / s, mw = 2 * cs.bar + cs.gap, x0 = std::round((w - mw) / 2), y = h * 0.42f;
  const SkColor well = mix(kTrack, t.display, 0.13f);
  if (n == kTwinColumn) for (float x : {x0, x0 + cs.bar + cs.gap}) box(c, x, 1, cs.bar, h - 2, well, 3.5f);
  else box(c, x0 - 1, 1, mw + 2, h - 2, well, n == kColourBars ? 2 : 4);
  for (int i = 0; i < 2; ++i) {
    const float x = x0 + i * (cs.bar + cs.gap), top = h * (0.34f + 0.07f * i), avg = top + h * 0.16f;
    box(c, x, top, cs.bar, avg - top, withAlpha(kTrack, 0.34f), 0);
    box(c, x, avg, cs.bar, h - 1 - avg, kTrack, 0);
  }
  if (n == kColourBars) {  // the bar with a pointer
    box(c, x0 - 5, y - 2.5f, mw + 8, 5, 0xfff1f2f5, 1);
    SkPathBuilder p;
    p.moveTo(x0 + mw + 2, y).lineTo(x0 + mw + 9, y - 4.5f).lineTo(x0 + mw + 9, y + 4.5f).close();
    c->drawPath(p.detach(), ink(0xfff1f2f5));
  } else box(c, x0 - 8, y - 1, mw + 16, 2, 0xfff2f3f7, 0);  // a plain line
  if (!lit) c->restore();
  c->restore();
}

void drawFaderDesign(SkCanvas* c, const Theme& t, const Inks& k, int n, const SkRect& r, bool lit) {
  if (ownFaderLook(n)) { drawColumnDesign(c, t, n, r, lit); return; }
  const FaderLook& l = faderLook(n);
  // drawn at 80 %, so a whole cap fits
  c->save();
  c->clipRect(r);
  if (!lit) c->saveLayerAlphaf(&r, 0.6f);
  const float s = 0.8f;
  c->translate(r.left(), r.top());
  c->scale(s, s);
  const float w = r.width() / s, h = r.height() / s;
  const float lane = l.side ? l.capW : std::max(l.bars, l.capW), all = lane + (l.side ? 3 + l.bars : 0);
  const float x0 = (w - all) / 2, y = h * 0.42f;
  const SkRect ln = SkRect::MakeXYWH(x0, 2, lane, h - 4);
  box(c, x0, 0, lane, h, withAlpha(t.display, 0.8f), 2);
  paintFaderGroove(c, l, ln, y, kTrack);
  const float bx = l.side ? ln.right() + 3 : ln.centerX() - l.bars / 2;
  for (int i = 0; i < 2; ++i) {
    const float x = i ? bx + l.bars - l.bar : bx, top = h * (0.3f + 0.08f * i), step = l.segOn > 0 ? l.segOn + l.segGap : 2;
    for (float yy = h - 2 - step; yy > 2; yy -= step) {
      const float at = 1 - yy / h;
      const SkColor col = yy < top ? withAlpha(k.lo, 0.18f) : l.tint == 2 ? t.meter[1] : at > 0.62f ? t.meter[2] : t.meter[1];
      box(c, x, yy, l.bar, l.segOn > 0 ? l.segOn : step + 0.3f, col, 0);
    }
  }
  const SkRect cap = SkRect::MakeXYWH(ln.centerX() - l.capW / 2, y - l.capH / 2, l.capW, l.capH);
  paintFaderCap(c, l, cap, kTrack, false);
  if (!lit) c->restore();
  c->restore();
}

void strips(SkCanvas* c, const Inks& k, const SkRect& r, float w, int n, bool master = false) {
  const float gap = 2, all = n * w + (n - 1) * gap;
  float x = r.centerX() - all / 2;
  for (int i = 0; i < n; ++i, x += w + gap) {
    const bool m = master && i == n - 1;
    box(c, x, r.top() + 2, w, r.height() - 4, m ? k.acc : k.face, 1.5f);
    if (!m) box(c, x, r.top() + 2, w, 2.5f, k.trk, 1);
    box(c, x + w / 2 - 0.7f, r.top() + 8, 1.4f, r.height() - 13, m ? k.hi : k.lo, 0.7f);
    box(c, x + w / 2 - std::min(4.f, w * 0.3f), r.top() + 11 + (i * 5) % 7, std::min(8.f, w * 0.6f), 3, k.hi, 1);
  }
}

void dial(SkCanvas* c, const Inks& k, float cx, float cy, float rad, float from, float sweep) {
  c->drawArc(SkRect::MakeLTRB(cx - rad, cy - rad, cx + rad, cy + rad), from, sweep, false, pen(k.lo, 2));
  c->drawArc(SkRect::MakeLTRB(cx - rad, cy - rad, cx + rad, cy + rad), -90, 40, false, pen(k.acc, 2));
  const float a = -50 * 3.14159265f / 180;
  c->drawLine(cx + std::cos(a) * rad * 0.35f, cy + std::sin(a) * rad * 0.35f, cx + std::cos(a) * rad * 0.8f, cy + std::sin(a) * rad * 0.8f, pen(k.hi, 1.6f));
}

void arrow(SkCanvas* c, float x0, float y0, float x1, float y1, SkColor col, float head = 3.5f, float w = 1.5f) {
  c->drawLine(x0, y0, x1, y1, pen(col, w));
  const float a = std::atan2(y1 - y0, x1 - x0);
  for (float d : {2.5f, -2.5f}) c->drawLine(x1, y1, x1 + std::cos(a + d) * head, y1 + std::sin(a + d) * head, pen(col, w));
}

void speaker(SkCanvas* c, float x, float cy, float s, SkColor col) {
  SkPathBuilder b;
  b.moveTo(x, cy - s * 0.25f).lineTo(x + s * 0.3f, cy - s * 0.25f).lineTo(x + s * 0.65f, cy - s * 0.55f);
  b.lineTo(x + s * 0.65f, cy + s * 0.55f).lineTo(x + s * 0.3f, cy + s * 0.25f).lineTo(x, cy + s * 0.25f).close();
  c->drawPath(b.detach(), ink(col));
}

}  // namespace

void lookText(SkCanvas* c, const Ctx& x, const std::string& s, float px, float base, float size, SkColor col, float maxW, bool centre, bool bold) {
  if (s.empty()) return;
  SkFont f = x.text.ui();
  f.setSize(size);
  if (bold) f.setEmbolden(true);
  float w = utf8::width(f, s);
  if (w > maxW && w > 0) {
    f.setSize(std::max(7.f, size * maxW / w - 0.05f));
    w = utf8::width(f, s);
  }
  utf8::draw(c, s, centre ? px - w / 2 : px, base, f, ink(col));
}

void drawMixerLook(SkCanvas* c, const Ctx& x, const std::string& n, const SkRect& r, bool lit) {
  const Theme& t = x.th;
  const Inks k(t, lit);
  const float cx = r.centerX(), cy = r.centerY(), w = r.width(), h = r.height(), l = r.left(), y = r.top();
  if (starts(n, "pic.")) {
    drawPic(c, t, k, std::atoi(n.c_str() + 4), SkRect::MakeXYWH(cx - std::min(w, 46.f) / 2, y, std::min(w, 46.f), h));
  } else if (starts(n, "scope.")) {
    drawScopeLook(c, t, k, std::atoi(n.c_str() + 6), SkRect::MakeXYWH(cx - std::min(w, 46.f) / 2, y, std::min(w, 46.f), h));
  } else if (starts(n, "fader.")) {
    drawFaderDesign(c, t, k, std::atoi(n.c_str() + 6), r, lit);
  } else if (starts(n, "speed.")) {  // the level after a hit: straight down, a slope, a long slope
    const float a = cx - 15, b = cx + 17, top = y + 3, bot = r.bottom() - 3;
    const float end = n == "speed.fast" ? a + 3 : n == "speed.normal" ? cx + 3 : b;
    SkPathBuilder p;
    p.moveTo(a, bot).lineTo(a, top).lineTo(end, bot).close();
    c->drawPath(p.detach(), ink(withAlpha(k.ok, lit ? 0.35f : 0.18f)));
    c->drawLine(a, bot, b, bot, pen(k.lo, 1));
    c->drawLine(a, bot, a, top, pen(k.ok, 2));
    c->drawLine(a, top, end, bot, pen(k.ok, 2));
  } else if (n == "hold") {
    box(c, cx - 7, y + 1, 14, h - 2, t.display, 2);
    for (int i = 0; i < 2; ++i) box(c, cx - 5 + i * 5.5f, y + h * 0.5f, 4.5f, h * 0.5f - 2, k.ok, 1);
    box(c, cx - 10, y + h * 0.22f, 20, 2, k.unit, 0.5f);
  } else if (n == "faders") {
    for (int i = 0; i < 3; ++i) { const float q = cx - 14 + i * 14; box(c, q - 0.8f, y + 2, 1.6f, h - 4, k.lo, 0.8f); box(c, q - 5, y + h * (0.28f + 0.16f * ((i * 2) % 3)), 10, 5, k.hi, 1.5f); }
  } else if (n == "levels") {
    for (int i = 0; i < 6; ++i) { const float v = (h - 4) * (0.45f + 0.09f * ((i * 3) % 6)), q = cx - 20 + i * 7; box(c, q, y + 2, 5.5f, h - 4, t.display, 1); box(c, q, r.bottom() - 2 - v, 5.5f, v, k.ok, 1); }
  } else if (n == "width.64") strips(c, k, r, 6, 5);
  else if (n == "width.84") strips(c, k, r, 10, 3);
  else if (n == "width.120") strips(c, k, r, 18, 2);
  else if (n == "width.compact") strips(c, k, r, 4, 7);
  else if (n == "width.reset") {
    strips(c, k, SkRect::MakeLTRB(l, y, r.right(), r.bottom() - 6), 8, 3);
    for (int i = -1; i <= 1; ++i) c->drawLine(cx + i * 10 - 3, r.bottom() - 2, cx + i * 10 + 3, r.bottom() - 2, pen(k.acc, 1.5f));
  } else if (n == "pinMaster") {
    strips(c, k, r, 8, 4, true);
    c->drawCircle(cx + 15, y + 3, 2.5f, ink(k.org));
  } else if (n == "groupBand") {
    for (int i = 0; i < 3; ++i) { const float q = cx - 19 + i * 13; box(c, q, y + 2, 12, h - 4, k.face, 1.5f); box(c, q, y + 2, 12, 3, k.trk, 1); box(c, q, y + 6, 12, 3, k.org, 0); }
  } else if (n == "effectSigns") {  // three effect tiles, each with its bar: orange, blue, yellow
    static constexpr SkColor sign[3] = {0xffff9a3d, 0xff4c8dff, 0xfff5c84c};
    static constexpr float len[3] = {0.7f, 0.45f, 0.9f};
    const float th = (h - 4) / 3;
    for (int i = 0; i < 3; ++i) {
      const float q = y + 1 + i * (th + 1);
      box(c, cx - 19, q, 38, th, k.face, 1.5f);
      box(c, cx - 17, q + th - 2, 34 * len[i], 2, sign[i], 0);
    }
  } else if (n == "impact") {  // the bars of three channels, the heavy one in red, the instrument's part stronger
    static constexpr float len[3] = {0.35f, 1, 0.6f};
    const SkColor col[3] = {strip::kSignShape, strip::kSignClip, strip::kSignDrive};
    const int n3 = h > 22 ? 3 : 2;
    const float bh = 4, step = (h - 2 - bh) / (n3 - 1), bw = std::min(w, 38.f);
    for (int i = 0; i < n3; ++i) {
      const float q = y + 1 + i * step;
      box(c, cx - bw / 2, q, bw, bh, k.face, 0);
      box(c, cx - bw / 2, q, bw * len[i], bh, withAlpha(col[i], 0.55f), 0);
      box(c, cx - bw / 2, q, bw * len[i] * 0.6f, bh, col[i], 0);
    }
  } else if (n == "clipFlash") {
    for (int i = 0; i < 3; ++i) box(c, cx - 19 + i * 13, y + 2, 12, h - 4, i == 1 ? k.rec : k.face, 1.5f);
    box(c, cx - 0.8f, y + 7, 1.6f, h * 0.35f, SK_ColorWHITE, 0.8f);
    c->drawCircle(cx, y + 7 + h * 0.35f + 4, 1.2f, ink(SK_ColorWHITE));
  } else if (n == "fx") {
    const float rh = (h - 2) / 2;
    for (int i = 0; i < 2; ++i) { box(c, l, y + i * (rh + 2), w, rh, k.face, 2); c->drawCircle(l + 5, y + i * (rh + 2) + rh / 2, 1.8f, ink(i ? k.lo : k.ok)); box(c, l + 10, y + i * (rh + 2) + rh / 2 - 1, w * (0.5f - 0.14f * i), 2, k.hi, 1); }
  } else if (n == "sends" || n == "sendsOnOpen") {
    const float a = l + (n == "sends" ? 0 : w / 2 - 18), ww = n == "sends" ? w : 36;
    for (int i = 0; i < 2; ++i) { const float q = y + h * (0.3f + 0.4f * i) - 1.5f; box(c, a, q, ww, 3, withAlpha(k.lo, 0.5f), 1.5f); box(c, a, q, ww * (0.66f - 0.3f * i), 3, k.acc, 1.5f); c->drawCircle(a + ww * (0.66f - 0.3f * i), q + 1.5f, 2.8f, ink(k.hi)); }
  } else if (n == "send.pre" || n == "send.post") {  // a fader, and the send leaving above or below it
    const bool pre = n == "send.pre";
    const float fx = cx - 9;
    box(c, fx - 0.8f, y + 1, 1.6f, h - 2, k.lo, 0.8f);
    box(c, fx - 6, cy - 3, 12, 6, k.hi, 1.5f);
    const float q = pre ? y + 5 : r.bottom() - 5;
    arrow(c, fx + 1, q, fx + 24, q, k.acc);
  } else if (n == "cables") {
    const float a = cx - std::min(w * 0.4f, 24.f), b = cx + std::min(w * 0.4f, 24.f);
    for (int i = 0; i < 2; ++i) {
      SkPathBuilder p;
      p.moveTo(a + i * 12, y + 4).cubicTo(a + i * 12, r.bottom() + 5, b - 2, r.bottom() + 5, b, y + 4);
      c->drawPath(p.detach(), pen(i ? k.org : k.acc, 1.7f));
      c->drawCircle(a + i * 12, y + 4, 2.4f, ink(i ? k.org : k.acc));
    }
    c->drawCircle(b, y + 4, 2.8f, ink(k.hi));
  } else if (n == "out") {
    box(c, l, y, w, h, k.face, 2);
    arrow(c, l + 5, cy, l + 15, cy, k.acc, 3);
    lookText(c, x, "Master", l + 20, cy + 3.2f, 9, k.hi, w - 24);
  } else if (n == "number") {
    lookText(c, x, "1", l + 1, cy + 3.5f, 10, k.unit, 8, false, true);
    lookText(c, x, "Drums", l + 11, cy + 3.5f, 10, withAlpha(t.ink, 1), w - 12, false, true);
  } else if (n == "notes") {  // a line of small writing
    lookText(c, x, "More click at 3 kHz?", l + 1, cy + 3, 8.5f, k.hi, w - 2);
  } else if (n == "clashmark") {  // a picture with the rival's number in its corner
    box(c, l, y, w, h, t.display, 2);
    SkPathBuilder p;
    p.moveTo(l + 3, r.bottom() - 4).cubicTo(l + w * .25f, y + 2, l + w * .45f, r.bottom() - 2, l + w * .7f, cy);
    c->drawPath(p.detach(), pen(k.lo, 1.2f));
    lookText(c, x, "17", r.right() - 13, y + 9.5f, 9, withAlpha(0xffff5a5a, lit ? 1.f : 0.4f), 12, false, true);
  } else if (n == "scale" || n == "reduction" || n == "meterzone") {
    // drawn by the ChannelMap around its fader
  } else if (n == "value") lookText(c, x, "-6.0 dB", cx, cy + 3.4f, 9.5f, k.unit, w, true);
  else if (n == "peak") {
    box(c, l + 2, y + 1, w - 4, h - 2, withAlpha(k.org, 0.22f), 2);
    lookText(c, x, "peak -0.3", cx, cy + 3.2f, 9, k.org, w - 8, true);
  } else if (n == "pan" || n == "pan.slider") {
    const float ww = std::min(w, 60.f);
    box(c, cx - ww / 2, cy - 5, ww, 10, t.display, 2);
    box(c, cx - 0.4f, cy - 4, 0.8f, 8, k.lo, 0);
    box(c, cx + ww * 0.14f - 1.3f, cy - 4, 2.6f, 8, k.hi, 1);
  } else if (n == "pan.half") dial(c, k, cx, r.bottom() - 5, 13, 180, 180);
  else if (n == "pan.under" || n == "pan.bar" || n == "pan.arc") {
    if (n == "pan.arc") {
      const SkRect a = SkRect::MakeXYWH(cx - 13, r.bottom() - 18, 26, 26);
      c->drawArc(a, 200, 140, false, pen(k.lo, 1.5f));
      c->drawArc(a, 262, 45, false, pen(k.unit, 3));
    } else {
      const float ww = std::min(w, 60.f);
      box(c, cx - ww / 2, cy - 5, ww, n == "pan.bar" ? 10 : 7, t.display, 2);
      if (n == "pan.bar") box(c, cx - ww * 0.12f, cy - 4, ww * 0.5f, 8, withAlpha(k.unit, 0.6f), 1);
      box(c, cx + ww * 0.14f - 1.3f, n == "pan.bar" ? cy - 6 : cy + 1, 2.6f, n == "pan.bar" ? 12 : 7, k.hi, 1);
    }
  } else if (n == "pan.full") dial(c, k, cx, cy + 1, 10, 135, 270);
  else if (n == "pan.auto") {
    box(c, cx - 23, cy - 4, 24, 8, t.display, 2);
    box(c, cx - 9, cy - 3, 2.4f, 6, k.hi, 1);
    dial(c, k, cx + 15, cy + 5, 9, 180, 180);
  } else if (n == "buttons") {
    const float bw = std::min(20.f, w / 2 - 2);
    box(c, cx - bw - 1.5f, y, bw, h, k.face, 2);
    box(c, cx + 1.5f, y, bw, h, k.unit, 2);
    lookText(c, x, "M", cx - 1.5f - bw / 2, cy + 3.2f, 9, k.hi, bw, true, true);
    lookText(c, x, "S", cx + 1.5f + bw / 2, cy + 3.2f, 9, 0xff16181d, bw, true, true);
  } else if (n == "loudness") {
    box(c, l, y, w, h, t.display, 2);
    lookText(c, x, "-14.2 LUFS", cx, cy + 3.4f, 9.5f, k.unit, w - 6, true);
  } else if (n == "truepeak") {
    box(c, l, y, w, h, t.display, 2);
    lookText(c, x, "-1.0 dBTP", cx, cy + 3.4f, 9.5f, k.org, w - 6, true);
  } else if (n == "target") {
    box(c, l, y, w, h, t.display, 2);
    box(c, l + 5, cy - 1.5f, w - 10, 3, withAlpha(k.lo, 0.5f), 1.5f);
    box(c, l + 5, cy - 1.5f, (w - 10) * 0.6f, 3, k.ok, 1.5f);
    box(c, l + 5 + (w - 10) * 0.72f, cy - 6, 2, 12, k.hi, 1);
  } else if (n == "correlation") {
    box(c, l, y, w, h, t.display, 2);
    lookText(c, x, "-1", l + 4, cy + 3, 8, k.lo, 12);
    lookText(c, x, "+1", r.right() - 14, cy + 3, 8, k.lo, 12);
    box(c, l + 18, cy - 1, w - 36, 2, withAlpha(k.lo, 0.6f), 1);
    c->drawCircle(l + 18 + (w - 36) * 0.78f, cy, 3, ink(k.ok));
  } else if (n == "tool.vca") {  // one fader that moves three
    for (int i = 0; i < 4; ++i) { const float q = cx - 18 + i * 12 + (i ? 3 : 0); box(c, q - 0.8f, y + 2, 1.6f, h - 4, k.lo, 0.8f); box(c, q - 4.5f, cy - 2 + (i ? 1 : -2), 9, 5, i ? k.hi : k.acc, 1.5f); }
  } else if (n == "tool.snapshots") {
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(cx - 14, cy - 7, 28, 17), 3, 3), pen(k.hi, 1.6f));
    box(c, cx - 5, cy - 11, 10, 4, k.hi, 1);
    c->drawCircle(cx, cy + 1.5f, 4.8f, pen(k.acc, 1.8f));
  } else if (n == "tool.routing") {
    const SkPoint a[3] = {{cx - 17, y + 4}, {cx - 17, cy}, {cx - 17, r.bottom() - 4}};
    for (int i = 0; i < 3; ++i) { c->drawLine(a[i].x(), a[i].y(), i < 2 ? cx : cx + 16, i < 2 ? y + h * 0.33f : cy, pen(k.lo, 1.3f)); c->drawCircle(a[i].x(), a[i].y(), 3, ink(k.trk)); }
    c->drawLine(cx, y + h * 0.33f, cx + 16, cy, pen(k.lo, 1.3f));
    c->drawCircle(cx, y + h * 0.33f, 3, ink(k.org));
    c->drawCircle(cx + 16, cy, 4, ink(k.hi));
  } else if (n == "tool.guard") {
    SkPathBuilder p;
    p.moveTo(cx, y + 1).lineTo(cx + 11, y + 5).cubicTo(cx + 11, cy + 5, cx + 6, r.bottom() - 2, cx, r.bottom()).cubicTo(cx - 6, r.bottom() - 2, cx - 11, cy + 5, cx - 11, y + 5).close();
    c->drawPath(p.detach(), pen(k.hi, 1.6f));
    SkPathBuilder q;
    q.moveTo(cx - 4.5f, cy).lineTo(cx - 1, cy + 3.5f).lineTo(cx + 5, cy - 3.5f);
    c->drawPath(q.detach(), pen(k.ok, 2));
  } else if (n == "tool.fit") {
    c->drawLine(cx - 18, y + 3, cx + 18, y + 3, pen(k.rec, 1.6f));
    for (int i = 0; i < 3; ++i) box(c, cx - 14 + i * 10, y + 9 + (i * 3) % 5, 7, h - 11 - (i * 3) % 5, k.ok, 1);
    arrow(c, cx + 19, y + 6, cx + 19, r.bottom() - 2, k.hi, 3.5f);
  } else if (n == "tool.loss") {
    SkPathBuilder p;
    p.moveTo(cx - 20, cy - 4).cubicTo(cx - 10, cy - 7, cx - 6, cy - 4, cx - 3, cy + 7).cubicTo(cx, cy + 10, cx + 3, cy + 4, cx + 6, cy - 3).cubicTo(cx + 10, cy - 7, cx + 15, cy - 5, cx + 20, cy - 4);
    c->drawLine(cx - 20, cy - 5, cx + 20, cy - 5, pen(withAlpha(k.lo, 0.6f), 1));
    c->drawPath(p.detach(), pen(k.org, 1.8f));
  } else if (n == "tool.mono") {
    c->drawCircle(cx - 4, cy, 9, pen(k.trk, 1.7f));
    c->drawCircle(cx + 4, cy, 9, pen(k.org, 1.7f));
  } else if (n == "tool.dim") {
    speaker(c, cx - 15, cy, 17, k.hi);
    arrow(c, cx + 8, cy - 7, cx + 8, cy + 7, k.acc, 4, 1.8f);
  } else if (n == "tool.swap") {
    lookText(c, x, "L", cx - 17, cy + 4.5f, 12, k.hi, 12, false, true);
    lookText(c, x, "R", cx + 9, cy + 4.5f, 12, k.hi, 12, false, true);
    arrow(c, cx - 5, cy - 4, cx + 5, cy - 4, k.acc, 3);
    arrow(c, cx + 5, cy + 4, cx - 5, cy + 4, k.acc, 3);
  } else if (n == "names.top" || n == "names.bottom") {  // two channels, their names on top or at the foot
    const float ky = n == "names.top" ? y + 2 : r.bottom() - 8;
    for (int i = 0; i < 2; ++i) {
      const float q = cx - 15 + i * 16;
      box(c, q, y + 2, 14, h - 4, k.face, 1.5f);
      box(c, q, ky, 14, 6, i ? k.org : k.trk, 1.5f);
    }
  } else if (starts(n, "tiles.")) {  // an instrument and two effects in that look
    if (h < 22) {  // in a list: the same, smaller
      c->save();
      c->translate(cx, cy);
      c->scale(0.45f, 0.45f);
      drawMixerLook(c, x, n, SkRect::MakeLTRB(-20, -13, 20, 13), lit);
      c->restore();
      return;
    }
    const int q = std::atoi(n.c_str() + 6);
    const float rh = (h - 4) / 3, a = cx - 19;
    if (q == strip::kTileWell) box(c, a - 2, y, 42, h, t.display, 3);
    if (q == strip::kTileLine) box(c, a + 2.5f, y + rh / 2, 1, h - rh, k.trk, 0);
    for (int i = 0; i < 3; ++i) {
      const float e = y + i * (rh + 2);
      const SkColor co = i ? k.ok : k.trk;
      if (q != strip::kTileWell && q != strip::kTileLine) box(c, a, e, 38, rh, i || q == strip::kTileEdge ? k.face : k.trk, q == strip::kTileEdge ? 0 : 1.5f);
      if (q == strip::kTileEdge) box(c, a, e, 2, rh, co, 0);
      else if (q == strip::kTilePicture && i) c->drawLine(a + 3, e + rh - 2, a + 9, e + 2, pen(k.trk, 1.3f));
      else if (i || q == strip::kTileLine) c->drawCircle(a + 3, e + rh / 2, i ? 1.6f : 2.4f, ink(co));
      box(c, a + (q == strip::kTilePicture && i ? 13 : 8), e + rh / 2 - 1, i ? 15 : 20, 2, i || q == strip::kTiles || q == strip::kTilePicture ? k.hi : k.trk, 0.8f);
    }
  } else if (n == "tool.a" || n == "tool.b") {
    lookText(c, x, n == "tool.a" ? "A" : "B", cx, cy + 7, 20, k.hi, 30, true, true);
  } else if (n == "tool.copyAB" || n == "tool.copyBA") {
    const bool ab = n == "tool.copyAB";
    lookText(c, x, ab ? "A" : "B", cx - 20, cy + 5, 13, k.hi, 14, false, true);
    lookText(c, x, ab ? "B" : "A", cx + 11, cy + 5, 13, k.hi, 14, false, true);
    arrow(c, cx - 7, cy, cx + 7, cy, k.acc);
  }
}

// ============================================================================================ a tile

LookTile::LookTile(std::string look, std::string name, float w, float h) : fLook(std::move(look)), fName(std::move(name)) {
  width(w).height(h);
  cursor = Cursor::Point;
}

void LookTile::paint(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  const SkRect b = bounds();
  const bool lit = on && on();
  const float rad = strip::corner(5, strip::kCtlR);
  const SkRRect rr = SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), rad, rad);
  c->drawRRect(rr, ink(lit ? mix(t.accentFill, t.panel2, 0.34f) : mix(t.ink, t.panel2, hovered() ? 0.12f : 0.05f)));
  c->drawRRect(rr, pen(lit ? t.accent : withAlpha(t.ink, hovered() ? 0.25f : 0.1f), 1));
  const SkRect pic = SkRect::MakeLTRB(b.left() + 4, b.top() + 5, b.right() - 4, named ? b.bottom() - 19 : b.bottom() - 4);
  if (fLevel >= 0) {  // the speed's demo: a level that falls
    const SkRect m = SkRect::MakeXYWH(pic.centerX() - 7, pic.top(), 14, pic.height());
    box(c, m.left(), m.top(), 14, m.height(), t.display, 2);
    const float v = (m.height() - 3) * fLevel;
    for (int i = 0; i < 2; ++i) box(c, m.left() + 1.5f + i * 5.7f, m.bottom() - 1.5f - v, 5, v, t.ok, 1);
  } else if (draw) draw(c, x, pic, lit || !on || hovered());
  else drawMixerLook(c, x, fLook, pic, lit || !on || hovered());
  if (named) lookText(c, x, name(), b.centerX(), b.bottom() - 6.5f, 10.5f, lit || !on ? t.ink : t.lab, b.width() - 6, true);
  if (lamp) drawTick(c, t, SkRect::MakeXYWH(b.right() - 14, b.top() + 4, 10, 10), lit ? 1.f : 0.f, hovered());  // a switch: its tick box
  if (changed && changed()) c->drawCircle(b.left() + 6, b.top() + 6, 1.8f, ink(t.unit));
}

bool LookTile::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down) {
    if (e.button == 1 && !rightClick) return true;
    fDown = true;
    return true;
  }
  if (e.kind == PointerEvent::Up && std::exchange(fDown, false) && bounds().contains(p.x(), p.y())) {
    const SkRect r = winRect();
    if (e.button == 1) rightClick({r.left() + p.x(), r.top() + p.y()});
    else if (click) { auto f = click; f(); }  // (it may close the window this tile is in)
    return true;
  }
  return e.kind == PointerEvent::Up;
}

bool LookTile::key(const KeyEvent& e) {
  if (e.key != Key::Enter && e.key != Key::Space) return false;
  if (click) { auto f = click; f(); }
  return true;
}

void LookTile::hoverChanged() {
  if (fallsBy >= 0) {
    fLevel = hovered() && !Tween::instant ? 1.f : -1.f;
    fDrop = -1;
    if (fLevel > 0) animate();
  }
  invalidate();
}

bool LookTile::tick(double now) {
  if (fLevel < 0) return false;
  if (fDrop < 0) fDrop = now;
  const double s = now - fDrop - 0.25;  // it stands a moment, then falls
  if (s <= 0) return true;
  fLevel = fallsBy > 0 ? std::max(0.f, 1 - (float)s * fallsBy) : 0;
  const bool rest = s > (fallsBy > 0 ? 1 / fallsBy : 0) + 0.35;
  if (rest) fLevel = -1;  // back to the picture
  invalidate();
  return !rest;
}

// ============================================================================================ a channel, part by part

namespace {
constexpr float kMapPad = 8, kMapZone = 26;
}

ChannelMap::ChannelMap(MixBind b, bool master, float w, float tight) : fB(std::move(b)), fMaster(master) {
  if (master)
    fParts = {{"mixer.masterLoudness", "Loudness and peak", "loudness", "Short-term loudness in LUFS and the highest true peak", 22},
              {"mixer.masterTruePeak", "True peak", "truepeak", "The highest true peak, which is what streaming services check. Click it in the Mixer to reset", 22},
              {"mixer.masterTarget", "Loudness target", "target", "How far the mix is from the loudness target. Click it in the Mixer to choose another", 22},
              {"mixer.masterCorrelation", "Stereo correlation", "correlation", "+1 is mono, 0 is very wide, below 0 can vanish in mono. Needs a tall Mixer", 22}};
  else  // from top to bottom as they stand in a channel (pic.on is no setting of its own: mixer.picture is 0 without a picture)
    fParts = {{"mixer.channelNumber", "Channel number", "number", "The number in front of each channel name", 22},
              {"mixer.notes", "Notes", "notes", "A line beside each channel's name for a note to yourself. Click it in the Mixer to write", 17},
              {"pic.on", "Picture", "pic", "The picture of the sound over each channel's effects", 26},
              {"mixer.clashMarks", "Clash marks", "clashmark", "On every picture: the number of the channel that fights this one for the same part of the sound", 18},
              {"mixer.showFx", "Effects", "fx", "The list of the instrument and effects on each channel", 39},
              {"mixer.effectSigns", "Live effect signs", "signs", "A small bar on an effect while it works: orange turns the sound down, blue shapes or adds, yellow is drive, red is a clipper", 20},
              {"mixer.showSends", "Sends", "sends", "The send amounts to return channels", 24},
              {"mixer.showOut", "Output", "out", "Where the channel goes: Master or a group", 20},
              {"mixer.showPan", "Pan and stereo picture", "pan", "The pan screen above the fader, with the stereo picture in it", 22},
              {"mixer.showPeak", "Highest peak", "peak", "A small number over each level. Click it to reset, Shift and click to reset all", 16},
              {"mixer.showScale", "dB scale", "scale", "The numbers beside the fader", kMapZone},
              {"mixer.showReduction", "Gain reduction", "reduction", "A thin orange bar beside the fader of a channel with a compressor, limiter, gate or ducker: how far it turns the sound down now", kMapZone},
              {"mixer.showValue", "Volume number", "value", "The fader setting in dB under the fader", 17},
              {"mixer.showButtons", "Mute, solo, record", "buttons", "The buttons at the bottom of each channel", 21},
              {"mixer.impact", "Performance impact", "impact", "How much of the processor each channel needs, which device in it needs the most, and a bar to compare the channels. Click it in the Mixer for the whole list", 22},
              {"mixer.cables", "Cables", "cables", "Sends, group outputs and sidechains as cables under the channels. Drag from the dot under a channel to make a new one", 24}};
  float h = 2 * kMapPad + (master ? 14 : 0);
  for (auto& p : fParts) { p.h = std::round(p.h * tight); h += p.h; }
  width(w).height(h);
  cursor = Cursor::Point;
}

std::vector<int> ChannelMap::order() const {
  std::vector<int> o;
  const bool low = !fMaster && fB.get("mixer.names") == "bottom";
  for (int i = low ? 1 : 0; i < (int)fParts.size(); ++i) {
    o.push_back(i);
    if (low && fParts[i].look == "impact") o.push_back(0);  // the name at the foot of the channel, over the cables
  }
  return o;
}

SkRect ChannelMap::partRect(int i) const {
  float y = kMapPad + (fMaster ? 14 : 0);
  for (int k : order()) {
    if (k == i) break;
    y += fParts[k].h;
  }
  return SkRect::MakeXYWH(0, y, bounds().width(), fParts[i].h);
}

int ChannelMap::at(SkPoint p) const {
  for (int i = 0; i < (int)fParts.size(); ++i) if (partRect(i).contains(p.x(), p.y())) return i;
  return -1;
}

void ChannelMap::paint(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  const SkRect b = bounds();
  const SkColor lead = 0xff35c3d6;  // the channel in the picture, in a colour of its own
  constexpr float sw = 86, sx = 4, in = sx + 6, iw = sw - 12, dot = sx + sw, kx = dot + 24, side = 13, tx = kx + side + 7;
  // the strip itself (the cables hang under it)
  const float top = 2, bottom = fMaster ? b.bottom() - 2 : partRect((int)fParts.size() - 1).top() - 1;
  const SkRRect body = SkRRect::MakeRectXY(SkRect::MakeLTRB(sx, top, sx + sw, bottom), std::min(6.f, t.radiusL), std::min(6.f, t.radiusL));
  c->drawRRect(body, ink(pageC(strip::kSlate)));
  c->drawRRect(body, pen(pageC(0xff2f343e), 1));
  if (fMaster) lookText(c, x, "Master", in, top + 15, 10, t.ink, iw, false, true);
  if (!fMaster) {  // the fader and its levels in the design in use: always there, across the two parts beside it
    int z = 0;
    while (fParts[z].look != "scale") ++z;
    const SkRect a = partRect(z), q = SkRect::MakeLTRB(sx + sw / 2 - 16, a.top() + 2, sx + sw / 2 + 16, partRect(z + 1).bottom() - 2);
    drawMixerLook(c, x, "fader." + fB.get("mixer.fader"), q, true);
    const bool sc = fB.on("mixer.showScale"), rd = fB.on("mixer.showReduction");
    static const char* db[3] = {"0", "-12", "-40"};
    for (int i = 0; i < 3; ++i) lookText(c, x, db[i], in, q.top() + 8 + i * (q.height() - 10) / 2, 9, withAlpha(t.lab, sc ? 1 : 0.2f), 16);
    const SkRect g = SkRect::MakeXYWH(sx + sw - 13, q.top(), 4, q.height());
    box(c, g.left(), g.top(), 4, g.height(), rd ? t.display : withAlpha(t.ink, 0.06f), 1);
    if (rd) box(c, g.left(), g.top(), 4, g.height() * 0.4f, kOrange, 1);
  }
  for (int i = 0; i < (int)fParts.size(); ++i) {
    const Part& p = fParts[i];
    const SkRect r = partRect(i);
    const bool lit = fB.on(p.id), hot = i == fHot || (focused() && window() && window()->keyFocus && i == fKey);
    if (hot) box(c, dot + 1, r.top() + 0.5f, r.width() - dot - 2, r.height() - 1, withAlpha(t.accent, 0.14f), 3);
    const SkRect pr = SkRect::MakeLTRB(in, r.top() + 2, in + iw, r.bottom() - 2);
    if (p.look != "scale" && p.look != "reduction") {
      const bool key = p.look == "number";  // (the name is always there: only its number goes)
      if (!lit && !key) {  // hidden: its place, and what would stand there, faint
        SkPaint d = pen(withAlpha(t.ink, hot ? 0.5f : 0.22f), 1);
        const SkScalar dash[2] = {3, 3};
        d.setPathEffect(SkDashPathEffect::Make({dash, 2}, 0));
        c->drawRRect(SkRRect::MakeRectXY(pr.makeInset(0.5f, 0.5f), 2, 2), d);
        c->saveLayerAlphaf(&r, hot ? 0.4f : 0.16f);
      }
      if (key) {
        const SkRect k = pr.makeOutset(3, 0);
        box(c, k.left(), k.top(), k.width(), k.height(), lead, 4);
        lookText(c, x, lit ? "15  Lead" : "Lead", k.centerX(), k.centerY() + 3.8f, 10.5f, strip::kKeyInk, iw, true, true);
      } else if (p.look == "pic") {
        const std::string v = fB.get("mixer.picture");
        c->save();
        c->clipRect(pr);
        drawMixerLook(c, x, "pic." + (v == "0" || v.empty() ? std::string("2") : v), pr, true);
        c->restore();
      } else if (p.look == "clashmark") lookText(c, x, "fights 17", pr.centerX(), pr.centerY() + 3.2f, 9.5f, pageC(0xffff4b6a), iw, true, true);
      else if (p.look == "fx") {  // the instrument and one effect, in the look the tiles have
        const SkRect a = SkRect::MakeXYWH(pr.left(), pr.centerY() - strip::kTileStep + 1, iw, 2 * strip::kTileStep - 2);
        strip::tileGround(c, a, 2, 2, lead);
        strip::instTile(c, x, strip::wellRow(a, 0), "acen", lead);
        strip::fxTile(c, x, strip::wellRow(a, 1), "eq", true, false, true, lead);
      } else if (p.look == "signs") {  // the next effect, at work
        const SkRect a = SkRect::MakeXYWH(pr.left(), pr.centerY() - strip::kTileH / 2, iw, strip::kTileH), s = strip::tileSign(a);
        strip::fxTile(c, x, a, "comp", true, false, true, lead);
        c->drawRect(SkRect::MakeXYWH(s.left(), s.top(), s.width() * 0.6f, s.height()), ink(strip::kSignDown));
      } else if (p.look == "pan") {  // the stereo picture in its screen
        const std::string v = fB.get("mixer.stereoPicture");
        box(c, pr.left(), pr.top(), iw, pr.height(), t.display, 2);
        drawMixerLook(c, x, "scope." + std::to_string(PicView::scopeOf(v)), pr, true);
      } else drawMixerLook(c, x, p.look, pr, true);
      if (!lit && !key) c->restore();
    }
    // the line to its tick box, and its name
    const float y = std::round(r.centerY());
    const SkColor line = lit ? t.accent : mix(t.lab, t.panel2, 0.4f);
    c->drawRect(SkRect::MakeLTRB(dot, y - 0.5f, kx - 4, y + 0.5f), ink(line));
    c->drawCircle(dot, y, 2.5f, ink(line));
    drawTick(c, t, SkRect::MakeXYWH(kx, y - side / 2, side, side), lit ? 1.f : 0.f, hot);
    lookText(c, x, p.name, tx, y + 4, 11.5f, lit || hot ? t.ink : t.lab, b.right() - tx - (fB.changed ? 10 : 2));
    if (fB.changed && fB.changed(p.id)) c->drawCircle(b.right() - 5, y, 1.8f, ink(t.unit));
  }
}

bool ChannelMap::pointer(const PointerEvent& e, SkPoint p) {
  const int i = at(p);
  if (e.kind == PointerEvent::Move) {
    if (i != fHot) { fHot = i; invalidate(); }
    return true;
  }
  if (e.kind == PointerEvent::Down) { fDown = i; return true; }
  if (e.kind == PointerEvent::Up) {
    const int d = std::exchange(fDown, -1);
    if (d < 0 || d != i) return true;
    const SkRect r = winRect();
    if (e.button == 1) { if (fB.menu) fB.menu(fParts[i].id, {r.left() + p.x(), r.top() + p.y()}); }
    else { fKey = i; turn(i); }
    return true;
  }
  return false;
}

bool ChannelMap::key(const KeyEvent& e) {
  const int n = (int)fParts.size();
  if (e.key == Key::Down || e.key == Key::Up) {
    const std::vector<int> o = order();
    const int at = (int)(std::find(o.begin(), o.end(), fKey) - o.begin());
    fKey = o[(size_t)((at + (e.key == Key::Down ? 1 : n - 1)) % n)];
    invalidate();
    return true;
  }
  if (e.key == Key::Space || e.key == Key::Enter) { turn(fKey); return true; }
  return false;
}

void ChannelMap::hoverChanged() { if (!hovered()) fHot = -1; invalidate(); }

std::string ChannelMap::hintAt(SkPoint p) const {
  const int i = at(p);
  return i < 0 ? "Click a part to show or hide it" : fParts[i].name + ": " + fParts[i].tip;
}

// ============================================================================================ sections

View* lookHead(View* to, const std::string& title, std::function<std::string()> now, bool strong) {
  class Head : public View {
   public:
    Head(std::string t, std::function<std::string()> n, bool s) : fT(std::move(t)), fN(std::move(n)), fStrong(s) { height(16); }
    bool hitSelf(SkPoint) const override { return false; }
    std::string describe() const override { return fT; }
    void paint(SkCanvas* c, const Ctx& x) override {
      const SkRect b = bounds();
      SkFont f = x.text.ui();
      f.setSize(11.5f);
      f.setEmbolden(true);
      const float w = f.measureText(fT.data(), fT.size(), SkTextEncoding::kUTF8);
      lookText(c, x, fT, 0, 12, 11.5f, fStrong ? x.th.ink : x.th.lab, b.width(), false, true);
      if (fN) lookText(c, x, fN(), w + 8, 12, 11.5f, x.th.accent, b.width() - w - 8);
    }
    std::string fT;
    std::function<std::string()> fN;
    bool fStrong;
  };
  return to->add<Head>(title, std::move(now), strong);
}

// ============================================================================================ a drop-down, a choice of words

LookDrop::LookDrop(std::string said, std::function<void()> click) : fSaid(std::move(said)), fClick(std::move(click)) { cursor = Cursor::Point; }

void LookDrop::paint(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  const SkRect b = bounds();
  const bool lit = open && open(), pic = (bool)look;
  const float rad = std::min(5.f, t.radiusL);
  const SkRRect rr = SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), rad, rad);
  c->drawRRect(rr, ink(mix(t.ink, t.panel2, hovered() || fDown ? 0.12f : 0.05f)));
  c->drawRRect(rr, pen(lit ? t.accent : withAlpha(t.ink, hovered() ? 0.25f : 0.12f), 1));
  float at = 9;
  if (pic) {
    const SkRect r = SkRect::MakeXYWH(b.left() + 8, b.top() + 5, 40, b.height() - 10);
    drawMixerLook(c, x, look(), r, true);
    at = r.right() + 9;
  }
  lookText(c, x, name ? name() : fSaid, at, b.centerY() + 4, pic ? 12 : 11, t.ink, b.right() - 20 - at, false, pic);
  SkPathBuilder p;  // the arrow: up while it is open
  const float ax = b.right() - 12, ay = b.centerY(), d = lit ? -1.8f : 1.8f;
  p.moveTo(ax - 3.6f, ay - d).lineTo(ax, ay + d).lineTo(ax + 3.6f, ay - d);
  c->drawPath(p.detach(), pen(lit ? t.accent : t.lab, 1.5f));
}

bool LookDrop::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down) { fDown = e.button != 1; invalidate(); return true; }
  if (e.kind == PointerEvent::Up && std::exchange(fDown, false)) {
    invalidate();
    if (bounds().contains(p.x(), p.y()) && fClick) { auto f = fClick; f(); }
    return true;
  }
  return e.kind == PointerEvent::Up;
}

bool LookDrop::key(const KeyEvent& e) {
  if (e.key != Key::Enter && e.key != Key::Space) return false;
  if (fClick) { auto f = fClick; f(); }
  return true;
}

View* addSegments(View* to, const MixBind& b, const std::string& id, const std::vector<std::pair<std::string, std::string>>& options, const std::string& tip) {
  class Word : public View {
   public:
    Word(MixBind b, std::string id, std::string v, std::string n) : fB(std::move(b)), fId(std::move(id)), fV(std::move(v)), fN(std::move(n)) {
      grow(1).shrink(1).alignSelf(3);
      YGNodeStyleSetFlexBasis(node(), std::max(1.f, 8 + 6.f * (float)fN.size()));  // a longer word gets more room
      cursor = Cursor::Point;
    }
    void paint(SkCanvas* c, const Ctx& x) override {
      const Theme& t = x.th;
      const SkRect r = bounds();
      const bool lit = fB.get(fId) == fV;
      const float rad = std::min(3.5f, t.radius + 1);
      if (lit || hovered()) c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), ink(lit ? t.accentFill : withAlpha(t.ink, 0.07f)));
      lookText(c, x, fN, r.centerX(), r.centerY() + 3.9f, 11, lit ? t.onAccent : hovered() ? t.ink : t.lab, r.width() - 4, true, lit);
    }
    bool pointer(const PointerEvent& e, SkPoint p) override {
      if (e.kind == PointerEvent::Down) { fDown = true; return true; }
      if (e.kind == PointerEvent::Up && std::exchange(fDown, false) && bounds().contains(p.x(), p.y()) && e.button != 1) fB.set(fId, fV);
      return e.kind == PointerEvent::Up;
    }
    bool key(const KeyEvent& e) override {
      if (e.key != Key::Enter && e.key != Key::Space) return false;
      fB.set(fId, fV);
      return true;
    }
    bool canFocus() const override { return true; }
    void hoverChanged() override { invalidate(); }
    std::string describe() const override { return fN; }
    MixBind fB;
    std::string fId, fV, fN;
    bool fDown = false;
  };
  class Words : public View {
   public:
    void paint(SkCanvas* c, const Ctx& x) override {
      const float rad = std::min(5.f, x.th.radiusL);
      drawWell(c, x.th, SkRRect::MakeRectXY(bounds(), rad, rad), x.th.light ? pageC(strip::kWell) : mix(x.th.display, SK_ColorBLACK, 0.35f));
    }
  };
  View* w = to->add<Words>();
  w->row().padding(2).height(25);
  for (auto& [v, n] : options) w->add<Word>(b, id, v, n)->tip = tip;
  return w;
}

View* tileRow(View* to) {
  View* r = to->add<View>();
  r->row().wrap().gap(5);
  return r;
}

namespace {
void wire(LookTile* q, const MixBind& b, const std::string& id, const std::string& tip) {
  q->tip = tip;
  if (b.menu) q->rightClick = [m = b.menu, id](SkPoint at) { m(id, at); };
}
}  // namespace

LookTile* addSwitch(View* row, const MixBind& b, const std::string& id, const std::string& look, const std::string& name, const std::string& tip, float w) {
  LookTile* q = row->add<LookTile>(look, name, w);
  q->lamp = true;
  q->on = [b, id] { return b.on(id); };
  q->click = [b, id] { b.set(id, b.on(id) ? "0" : "1"); };
  if (b.changed) q->changed = [b, id] { return b.changed(id); };
  wire(q, b, id, tip);
  return q;
}

LookTile* addChoice(View* row, const MixBind& b, const std::string& id, const std::string& value, const std::string& look, const std::string& name, const std::string& tip, float w) {
  LookTile* q = row->add<LookTile>(look, name, w);
  q->on = [b, id, value] { return b.get(id) == value; };
  q->click = [b, id, value] { b.set(id, value); };
  wire(q, b, id, tip);
  return q;
}

namespace {
constexpr struct { const char *value, *name, *tip; float fall; } kSpeeds[] = {
    {"fast", "At once", "The levels drop at once when the sound does", 0},
    {"normal", "Normal", "The levels fall in half a second", 2.f},
    {"slow", "Slow", "The levels fall in about a second and a half: easy to read", 0.7f}};
// by the value of mixer.picture (MixerOpts::pic + 1); the values without a name are pictures that are gone
constexpr struct { const char *name, *tip; } kPics[] = {
    {"None", "No picture, more room for the faders"},
    {"Stereoscope", "Large, in the kind picked as the stereo picture. The pan under it becomes a plain line"},
    {"Wave", "The sound sliding by"},
    {"", ""},
    {"Spectrogram", "The spectrum over time"},
    {"", ""},
    {"Spectrum", "Every pitch, from low to high"},
    {"", ""},
    {"EQ curve", "What the channel's EQ does to it"},
    {"Tone", "Where the sound sits: low, middle, high"},
    {"Clash", "Which channel fights it, and where"},
    {"Punch", "How hard it hits against how loud it is"},
    {"Ride", "Where the level drifts, so you know where to ride the fader"}};
}  // namespace

std::string pictureName(const std::string& v) {
  int i = std::atoi(v.c_str());
  i = i == 3 ? 1 : i == 5 || i == 7 ? 2 : i;  // what stands in a gone picture's place
  return i >= 0 && i < (int)std::size(kPics) ? kPics[i].name : "";
}
std::string speedName(const std::string& v) {
  for (auto& s : kSpeeds) if (v == s.value) return s.name;
  return "";
}

void addLevelTiles(View* to, const MixBind& b, float w) {
  View* r = tileRow(to);
  for (auto& s : kSpeeds) addChoice(r, b, "mixer.meterBallistics", s.value, std::string("speed.") + s.value, s.name, s.tip, w)->fallsBy = s.fall;
  r->add<View>()->width(4);
  addSwitch(r, b, "mixer.peakHold", "hold", "Hold peaks", "A line stays at the highest level for a moment", w);
  addSwitch(r, b, "mixer.levelWells", "levels", "Big meters", "Level meters view: big meters instead of the faders", w);
}

// in the picture menu's order: the four that tell you something, the five that show the sound, none. halves = as two
// rows (Settings > Mixer); the Mixer's own menu has one row
void addPictureTiles(View* to, const MixBind& b, const std::string& id, float w, bool halves) {
  View* r = tileRow(to);
  for (int i : {9, 10, 11, 12}) addChoice(r, b, id, std::to_string(i), "pic." + std::to_string(i), kPics[i].name, kPics[i].tip, w);
  if (halves) {
    addChoice(r, b, id, "0", "pic.0", kPics[0].name, kPics[0].tip, w);
    r = tileRow(to);
  }
  for (int i : {2, 6, 4, 8, 1}) addChoice(r, b, id, std::to_string(i), "pic." + std::to_string(i), kPics[i].name, kPics[i].tip, w);
  if (!halves) addChoice(r, b, id, "0", "pic.0", kPics[0].name, kPics[0].tip, w);
}

void addScopeTiles(View* to, const MixBind& b, float w) {
  View* r = tileRow(to);
  for (int k = 0; k < PicView::kScopes; ++k)
    addChoice(r, b, "mixer.stereoPicture", PicView::scopeId(k), "scope." + std::to_string(k), PicView::scopeName(k), PicView::scopeTip(k), w);
}

// first: only the flat ones a channel starts with; the others are in Settings > Mixer and under a right-click on a fader
void addFaderTiles(View* to, const MixBind& b, float w, bool named, bool first) {
  View* r = tileRow(to);
  r->gap(4);
  for (int k = 0; k < (first ? (int)std::size(kFirstLooks) : kFaderLooks); ++k) {
    const int i = faderAt(k);
    LookTile* q = addChoice(r, b, "mixer.fader", std::to_string(i), "fader." + std::to_string(i), faderLook(i).name, faderLook(i).name, w);
    q->named = named;
    q->height(named ? 58 : 46);
  }
}

}  // namespace fn::ui
