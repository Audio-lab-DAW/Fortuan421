// Fortuan Native: pictures of the macro devices and of what stands on their keys (decks/draw.h).
#include "decks/draw.h"

#include <algorithm>
#include <cmath>

#include "arrange/draw_util.h"
#include "include/core/SkBlurTypes.h"
#include "include/core/SkMaskFilter.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/core/SkSurface.h"
#include "include/effects/SkGradientShader.h"

namespace fn::decks {
using namespace ui;

namespace {
SkColor shade(SkColor c, float k) {  // k > 0 lighter, < 0 darker
  auto one = [&](int v) { return (U8CPU)std::clamp((int)std::lround(k >= 0 ? v + (255 - v) * k : v * (1 + k)), 0, 255); };
  return SkColorSetARGB(SkColorGetA(c), one((int)SkColorGetR(c)), one((int)SkColorGetG(c)), one((int)SkColorGetB(c)));
}
bool isLight(SkColor c) { return SkColorGetR(c) * 3 + SkColorGetG(c) * 6 + SkColorGetB(c) > 1400; }
SkPaint down(const SkRect& r, SkColor a, SkColor b) {
  SkPaint p = fillP(a);
  const SkPoint pts[2] = {{r.left(), r.top()}, {r.left(), r.bottom()}};
  const SkColor cs[2] = {a, b};
  p.setShader(SkGradientShader::MakeLinear(pts, cs, nullptr, 2, SkTileMode::kClamp));
  return p;
}
SkPaint edge(SkColor c, float w) {
  SkPaint p = fillP(c);
  p.setStroke(true);
  p.setStrokeWidth(w);
  return p;
}
SkPaint soft(SkColor c, float sigma) {
  SkPaint p = fillP(c);
  p.setMaskFilter(SkMaskFilter::MakeBlur(kNormal_SkBlurStyle, sigma));
  return p;
}
SkRRect around(const SkRect& r, float k) { return SkRRect::MakeRectXY(r, k, k); }
SkRRect shapeOf(const Control& c) { return c.round ? SkRRect::MakeOval(c.r) : around(c.r, std::min(10.f, std::min(c.r.width(), c.r.height()) * 0.16f)); }

// words in at most `lines` lines around cy, as large as they fit
void words(SkCanvas* c, const Ctx& x, const std::string& s, const SkRect& r, float size, int lines, SkColor col, bool bold) {
  if (s.empty()) return;
  std::vector<std::string> out{s};
  auto wide = [&](const std::string& t, float z) { return textW(x, t, z); };
  if (lines > 1 && wide(s, size) > r.width()) {  // in two where that is most even
    size_t best = std::string::npos;
    float least = 1e9f;
    for (size_t p = s.find(' '); p != std::string::npos; p = s.find(' ', p + 1)) {
      const float w = std::max(wide(s.substr(0, p), size), wide(s.substr(p + 1), size));
      if (w < least) least = w, best = p;
    }
    if (best != std::string::npos) out = {s.substr(0, best), s.substr(best + 1)};
  }
  float z = size;
  for (const std::string& t : out) if (const float w = wide(t, size); w > r.width()) z = std::min(z, size * r.width() / w);
  z = std::max(z, size * 0.72f);
  const float step = z * 1.12f, h = step * (float)out.size();
  float y = r.centerY() - h / 2 + z * 0.86f;
  for (std::string t : out) {
    if (wide(t, z) > r.width()) {
      while (!t.empty() && wide(t + "…", z) > r.width()) {
        do t.pop_back(); while (!t.empty() && ((unsigned char)t.back() & 0xc0) == 0x80);
        if (!t.empty() && (unsigned char)t.back() >= 0xc0) t.pop_back();
      }
      t += "…";
    }
    textAt(c, x, t, r.centerX() - wide(t, z) / 2, y, z, col, false, bold);
    y += step;
  }
}

void knurl(SkCanvas* c, const SkRect& r, SkColor cap) {
  const float R = r.width() / 2, cx = r.centerX(), cy = r.centerY();
  const int n = std::clamp((int)(R * 1.1f), 24, 90);
  SkPathBuilder b;
  for (int i = 0; i < n; ++i) {
    const float a = 6.2831853f * (float)i / (float)n, s = std::sin(a), k = std::cos(a);
    b.moveTo(cx + k * R * 0.9f, cy + s * R * 0.9f);
    b.lineTo(cx + k * R * 0.99f, cy + s * R * 0.99f);
  }
  c->drawPath(b.detach(), edge(shade(cap, isLight(cap) ? -0.35f : 0.16f), std::max(0.8f, R * 0.025f)));
}

void drawCap(SkCanvas* c, const Model& m, const Control& k) {
  const SkRRect s = shapeOf(k);
  if (k.part == Part::Read) return;
  if (k.part == Part::Dial || k.part == Part::Ring) {
    const SkColor cap = k.part == Part::Ring ? shade(m.body, isLight(m.body) ? -0.12f : 0.07f) : m.cap;
    const SkRect r = k.r;
    if (!k.round) {  // a roller: a drum seen from the side
      c->drawRRect(around(r.makeOutset(4, 4), 8), fillP(0xff050506));  // colour: the real device and its screen, no theme changes them
      c->drawRRect(around(r, 6), down(r, shade(cap, -0.55f), shade(cap, -0.5f)));
      const float mid = r.centerY();
      for (float t = -0.95f; t <= 0.96f; t += 0.19f) {
        const float y = mid + std::sin(t * 1.5f) * r.height() / 2 * 0.98f, l = std::cos(t * 1.5f);
        c->drawLine(r.left() + 3, y, r.right() - 3, y, edge(withAlpha(shade(cap, 0.2f), 0.2f + 0.7f * l), 2.2f));
      }
      return;
    }
    c->drawOval(r.makeOutset(3, 3).makeOffset(0, r.width() * 0.05f), soft(withAlpha(SK_ColorBLACK, 0.55f), r.width() * 0.05f));
    c->drawOval(r.makeOutset(2, 2), fillP(0xff060607));  // colour: the real device and its screen, no theme changes them
    c->drawOval(r, down(r, shade(cap, 0.12f), shade(cap, -0.3f)));
    if (k.part == Part::Dial && !k.px) knurl(c, r, cap);
    const SkRect top = r.makeInset(r.width() * 0.09f, r.width() * 0.09f);
    c->drawOval(top, down(top, shade(cap, 0.2f), shade(cap, -0.12f)));
    c->drawOval(top, edge(withAlpha(SK_ColorWHITE, isLight(cap) ? 0.5f : 0.13f), 1.2f));
    if (k.part == Part::Dial && !k.px && !k.presses) c->drawCircle(r.centerX(), r.centerY() - r.height() * 0.3f, r.width() * 0.07f, down(top, shade(cap, -0.35f), shade(cap, -0.1f)));  // a hollow for the finger
    return;
  }
  // keys and buttons: a rim in the body, the cap in it
  c->drawRRect(SkRRect::MakeRectXY(k.r.makeOutset(2, 2), s.getSimpleRadii().x() + 2, s.getSimpleRadii().y() + 2), fillP(withAlpha(SK_ColorBLACK, 0.75f)));
  if (k.part == Part::Key) {
    c->drawRRect(s, down(k.r, 0xff1a1b1e, 0xff0c0d0f));  // colour: the real device and its screen, no theme changes them
    return;
  }
  const SkColor cap = k.light && k.round ? 0xff222327 : m.cap;  // colour: the real device and its screen, no theme changes them
  c->drawRRect(s, down(k.r, shade(cap, 0.14f), shade(cap, -0.14f)));
  c->drawRRect(SkRRect::MakeRectXY(k.r.makeInset(1, 1), s.getSimpleRadii().x() - 1, s.getSimpleRadii().y() - 1), edge(withAlpha(SK_ColorWHITE, isLight(cap) ? 0.55f : 0.1f), 1.2f));
}
}  // namespace

void drawBody(SkCanvas* c, const Model& m, bool light) {
  const SkRect all = SkRect::MakeWH(m.w, m.h);
  const float k = std::max(m.w, m.h) / 500;
  const SkRRect s = around(all, std::min(m.corner, std::min(m.w, m.h) / 2));
  c->drawRRect(s.makeOffset(0, 7 * k), soft(withAlpha(SK_ColorBLACK, light ? 0.3f : 0.55f), 9 * k));
  c->drawRRect(s, down(all, shade(m.body, 0.13f), shade(m.body, -0.14f)));
  {
    SkRRect in = s;
    in.inset(1.2f * k, 1.2f * k);
    c->drawRRect(in, edge(withAlpha(SK_ColorWHITE, isLight(m.body) ? 0.6f : 0.12f), 1.4f * k));
    c->drawRRect(s, edge(withAlpha(SK_ColorBLACK, 0.55f), 1 * k));
  }
  if (!m.glass.isEmpty()) {
    const SkRRect g = around(m.glass, 16);
    c->drawRRect(g, fillP(m.plate));
    c->save();  // the room mirrors in it a little
    c->clipRRect(g, true);
    SkPathBuilder b;
    b.moveTo(m.glass.left(), m.glass.top());
    b.lineTo(m.glass.left() + m.glass.width() * 0.62f, m.glass.top());
    b.lineTo(m.glass.left() + m.glass.width() * 0.3f, m.glass.bottom());
    b.lineTo(m.glass.left(), m.glass.bottom());
    b.close();
    c->drawPath(b.detach(), down(m.glass, withAlpha(SK_ColorWHITE, 0.07f), withAlpha(SK_ColorWHITE, 0.01f)));
    c->restore();
    c->drawRRect(g, edge(withAlpha(SK_ColorWHITE, 0.07f), 1 * k));
  }
  for (const Control& q : m.controls) if (q.part != Part::Dial) drawCap(c, m, q);  // a wheel lies on its ring
  for (const Control& q : m.controls) if (q.part == Part::Dial) drawCap(c, m, q);
}

void drawScreen(SkCanvas* c, const Ctx& x, const SkRect& r, const Face& f, Part part, bool round) {
  SkAutoCanvasRestore back(c, true);
  const float w = r.width(), h = r.height(), k = std::min(w, h);
  if (round) c->clipRRect(SkRRect::MakeOval(r), true); else c->clipRect(r, true);
  c->drawRect(r, fillP(SK_ColorBLACK));
  if (f.text.empty()) return;
  const float a = f.dim ? 0.38f : 1;
  if (part == Part::Dial || part == Part::Read) {
    // the wheel's round screen and the strips beside the dials: what it turns, how far it is
    const SkRect in = round ? r.makeInset(w * 0.17f, h * 0.2f) : r.makeInset(k * 0.08f, k * 0.09f);
    const bool tall = h > w;
    const float name = round ? h * 0.085f : tall ? w * 0.2f : h * 0.17f;
    const SkColor ink = withAlpha(0xffb9bfca, a);  // colour: the real device and its screen, no theme changes them
    if (f.value.empty()) {
      const float z = std::min(in.width(), in.height()) * (tall ? 0.6f : 0.42f);
      if (f.icon) f.icon(c, SkRect::MakeXYWH(in.centerX() - z / 2, in.top() + in.height() * 0.08f, z, z), withAlpha(f.color, a));
      words(c, x, f.text, SkRect::MakeLTRB(in.left(), in.top() + in.height() * 0.56f, in.right(), in.bottom()), name, tall ? 2 : 1, ink, false);
    } else {
      words(c, x, f.text, SkRect::MakeLTRB(in.left(), in.top(), in.right(), in.top() + in.height() * 0.36f), name, tall ? 2 : 1, ink, false);
      words(c, x, f.value, SkRect::MakeLTRB(in.left(), in.top() + in.height() * 0.36f, in.right(), in.top() + in.height() * 0.8f), name * (tall ? 1.15f : 1.5f), 1, withAlpha(SK_ColorWHITE, a), true);
    }
    if (f.level >= 0) {
      if (round) {
        const SkRect o = r.makeInset(w * 0.05f, h * 0.05f);
        SkPaint p = edge(0xff2b2e35, w * 0.035f);  // colour: the real device and its screen, no theme changes them
        p.setStrokeCap(SkPaint::kRound_Cap);
        c->drawArc(o, 135, 270, false, p);
        p.setColor(f.color);
        const float from = f.both ? 0.5f : 0.f;
        c->drawArc(o, 135 + 270 * std::min(from, f.level), 270 * std::fabs(f.level - from), false, p);
      } else {
        const SkRect bar = SkRect::MakeLTRB(in.left(), in.bottom() - k * 0.07f, in.right(), in.bottom());
        c->drawRRect(around(bar, bar.height() / 2), fillP(0xff2b2e35));  // colour: the real device and its screen, no theme changes them
        const float from = f.both ? 0.5f : 0.f, lo = std::min(from, f.level), hi = std::max(from, f.level);
        c->drawRRect(around(SkRect::MakeLTRB(bar.left() + bar.width() * lo, bar.top(), std::max(bar.left() + bar.width() * lo + bar.height(), bar.left() + bar.width() * hi), bar.bottom()), bar.height() / 2), fillP(f.color));
      }
    }
    return;
  }
  // a key: its picture and its name; what is on glows in its colour
  if (f.on) c->drawRect(r, down(r, shade(f.color, 0.08f), shade(f.color, -0.16f)));
  else c->drawRect(r, down(r, 0xff25272d, 0xff131417));  // colour: the real device and its screen, no theme changes them
  const bool dark = f.on && isLight(f.color);
  const SkColor ink = f.on ? (dark ? 0xff0b0c0f : SK_ColorWHITE) : withAlpha(0xffe6e9ef, a), pic = f.on ? ink : withAlpha(f.color, a);  // colour: the real device and its screen, no theme changes them
  const float z = k * (f.value.empty() ? 0.42f : 0.32f);
  if (f.icon) f.icon(c, SkRect::MakeXYWH(r.centerX() - z / 2, r.top() + k * (f.value.empty() ? 0.13f : 0.09f), z, z), pic);
  const SkRect text = SkRect::MakeLTRB(r.left() + w * 0.05f, r.top() + h * (!f.icon ? 0.1f : f.value.empty() ? 0.6f : 0.43f), r.right() - w * 0.05f, r.bottom() - h * (f.value.empty() ? 0.05f : 0.3f));
  words(c, x, f.text, text, k * (f.icon ? 0.165f : 0.24f), f.value.empty() ? 2 : 1, ink, false);
  if (!f.value.empty()) words(c, x, f.value, SkRect::MakeLTRB(text.left(), r.bottom() - h * 0.32f, text.right(), r.bottom() - h * 0.05f), k * 0.17f, 1, f.on ? ink : SK_ColorWHITE, true);
}

void drawControl(SkCanvas* c, const Ctx& x, const Model& m, int control, const Face& f, bool pressed) {
  const Control& k = m.controls[(size_t)control];
  if (k.px) {
    if (k.part == Part::Dial) {  // the wheel with a screen in its middle
      drawScreen(c, x, k.r.makeInset(k.r.width() * 0.13f, k.r.width() * 0.13f), f, k.part, true);
      return;
    }
    SkAutoCanvasRestore back(c, true);
    if (k.part == Part::Key) c->clipRRect(shapeOf(k), true);
    drawScreen(c, x, k.r, f, k.part, false);
    if (k.part == Part::Key) c->drawRRect(shapeOf(k), edge(withAlpha(SK_ColorWHITE, 0.12f), 2));
    if (pressed) c->drawRRect(shapeOf(k), fillP(withAlpha(SK_ColorWHITE, 0.25f)));
    return;
  }
  const bool roller = k.part == Part::Dial && !k.round;
  const SkColor cap = k.light && k.round ? 0xff222327 : k.part == Part::Ring ? m.body : m.cap;  // colour: the real device and its screen, no theme changes them
  if (k.light && !f.text.empty()) {
    const SkColor on = 0xff000000 | (lightOf(f, false) & 0xffffff);
    c->drawRRect(shapeOf(k), soft(withAlpha(on, f.on ? 0.8f : 0.35f), k.r.height() * 0.16f));
    c->drawRRect(shapeOf(k), edge(on, k.round ? 3.f : 2.f));
  }
  if (k.part == Part::Ring) return;  // the wheel is on it; its name stands in the line of help
  if (pressed) c->drawRRect(shapeOf(k), fillP(withAlpha(SK_ColorWHITE, 0.25f)));
  const SkColor ink = isLight(cap) ? 0xff17181b : 0xffeef0f4;  // colour: the real device and its screen, no theme changes them
  if (f.text.empty()) {
    if (!k.print.empty()) words(c, x, k.print, k.r.makeInset(k.r.width() * 0.12f, k.r.height() * 0.12f), std::min(k.r.height() * 0.45f, k.r.width() * 0.4f), 1, withAlpha(ink, 0.5f), false);
    return;
  }
  const float a = f.dim ? 0.4f : 1, s = std::min(k.r.width(), k.r.height());
  if (roller || !f.icon) {
    words(c, x, f.text, k.r.makeInset(k.r.width() * 0.08f, k.r.height() * 0.1f), std::min(k.r.height() * 0.4f, k.r.width() * 0.24f), 2, withAlpha(ink, a), false);
    return;
  }
  // where there is room its name stands under the picture
  const bool named = k.r.height() > 58 && k.r.width() > 58 && k.part != Part::Dial;
  const float z = s * (named ? 0.4f : k.part == Part::Dial ? 0.42f : 0.58f);
  f.icon(c, SkRect::MakeXYWH(k.r.centerX() - z / 2, named ? k.r.centerY() - z * 0.95f : k.r.centerY() - z / 2, z, z), withAlpha(ink, a));
  if (named) words(c, x, f.text, SkRect::MakeLTRB(k.r.left() + 4, k.r.centerY() + z * 0.12f, k.r.right() - 4, k.r.centerY() + z * 0.12f + s * 0.4f), std::min(17.f, s * 0.19f), 2, withAlpha(ink, a), false);
}

Image screenOf(const Ctx& x, const Control& k, const Face& f, Part look) {
  Image i;
  i.w = k.px;
  i.h = k.py;
  i.rgba.resize((size_t)(i.w * i.h) * 4);
  auto s = SkSurfaces::WrapPixels(SkImageInfo::Make(i.w, i.h, kRGBA_8888_SkColorType, kPremul_SkAlphaType), i.rgba.data(), (size_t)i.w * 4);
  if (s) drawScreen(s->getCanvas(), x, SkRect::MakeIWH(i.w, i.h), f, look, k.round);
  return i;
}

uint32_t lightOf(const Face& f, bool page) {
  if (page) return 0xffffffff;
  if (f.text.empty()) return 0;
  const uint32_t rgb = f.color & 0xffffff;
  if (f.on) return 0xff000000 | rgb;
  auto part = [&](int s) { return (uint32_t)std::max(1, (int)((rgb >> s & 0xff) * (f.dim ? 0.08f : 0.28f))) << s; };  // quiet while it is off
  return part(16) | part(8) | part(0);
}

}  // namespace fn::decks
