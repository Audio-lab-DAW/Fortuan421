// Fortuan Native: the playhead's drawing parts (arrange/playhead.h).
#include "arrange/playhead.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/draw_util.h"
#include "arrange/loop_hand.h"
#include "include/core/SkPath.h"
#include "include/effects/SkGradientShader.h"
#include "include/effects/SkRuntimeEffect.h"

namespace fn::ui::ph {
namespace {

constexpr SkColor kDark = 0xff0e0f12;  // the small boxes' ground: the same in every theme, the text on it is light

SkPaint pen(SkColor c, float w) {
  SkPaint p;
  p.setColor(c);
  p.setStroke(true);
  p.setStrokeWidth(w);
  p.setAntiAlias(true);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  return p;
}
float lerp(float a, float b, float t) { return a + (b - a) * t; }
SkRect lineRect(const View* v, const Look& l, float px, float top, float bottom) {
  const float k = v->pixelScale(), lw = 1 / k + (l.width - 1);
  return LinePos::line(v, px, l.style == "hair" && l.width <= 1 ? (k >= 1.5f ? 3 : 2) / k : lw, top, bottom);  // bold: a crisp 2-3 device pixels
}
// keepSeen: from the ground's colour to what lies over the line there. The same numbers as seenOn()
constexpr float kSinkA = 0.26f, kSinkB = 0.34f;  // so much difference in lightness or less: sunk in .. or more: left alone. A narrow step: a light
// line half way to dark is as bright as the ground itself
constexpr char kSeenSkSL[] = R"(
uniform float line;
uniform float strength;
half4 main(half4 g) {
  float l = dot(float3(g.rgb), float3(0.299, 0.587, 0.114));
  float a = strength * (1 - smoothstep(0.26, 0.34, abs(l - line)));
  half3 ink = l > 0.5 ? g.rgb * 0.16 : mix(g.rgb, half3(1), 0.92);
  return half4(ink * half(a), half(a));
}
)";
SkRuntimeEffect* seenEffect() {
  static sk_sp<SkRuntimeEffect> e = [] {
    auto r = SkRuntimeEffect::MakeForColorFilter(SkString(kSeenSkSL));
    if (!r.effect) std::fprintf(stderr, "playhead: %s\n", r.errorText.c_str());
    return r.effect;
  }();
  return e.get();
}
float lightness(SkColor c) { return (0.299f * SkColorGetR(c) + 0.587f * SkColorGetG(c) + 0.114f * SkColorGetB(c)) / 255; }
SkFont numFont(const Ctx& x, float size = 9) {
  SkFont f = x.text.mono();
  f.setSize(size);
  f.setEmbolden(true);
  return f;
}
// the shield: a small box with a point; hw = half its width, sh = the box's share of the height
SkPath shield(float px, float y, float mh, float hw, float share) {
  const float sh = std::round(mh * share), r = 1.5f;
  SkPath m;
  m.moveTo(px - hw + r, y);
  m.lineTo(px + hw - r, y);
  m.quadTo(px + hw, y, px + hw, y + r);
  m.lineTo(px + hw, y + sh);
  m.lineTo(px, y + mh);
  m.lineTo(px - hw, y + sh);
  m.lineTo(px - hw, y + r);
  m.quadTo(px - hw, y, px - hw + r, y);
  m.close();
  return m;
}
bool flagRight(float px, float w, float viewW) { return px + 1 + w < viewW - 1; }

}  // namespace

SkColor baseColor(const Theme& th, const Look& l) { return th.lk ? th.lkPlay : pageC(l.color); }
SkColor lineColor(const Theme& th, const Look& l, const Now& n) { return n.rec && l.recLook ? kRec : baseColor(th, l); }
SkColor headColor(const Theme& th, const Look& l, const Now& n) {
  if (n.rec && l.recLook) return kRec;
  if (n.loop && l.loopLook) return loopHi();
  return baseColor(th, l);
}
float lineAlpha(const Look& l, const Now& n) { return l.playLook ? lerp(0.6f, 1, n.play) : 1; }
bool hasHead(const Look& l) { return l.head != "none"; }
float lineTop(const Look& l, const Rows& r) {
  // under a see-through shield the hairline begins in its middle; beside a flag and without a marker at the row's top
  if (l.head == "flag" || l.head == "none") return r.a;
  return r.a + std::round((r.b - r.a) / 2);
}

void line(SkCanvas* c, const View* v, const Look& l, SkColor col, float px, float top, float bottom, bool dashed) {
  if (bottom <= top) return;
  const float lw = 1 / v->pixelScale() + (l.width - 1);
  const SkRect r = lineRect(v, l, px, top, bottom);
  if (dashed) {  // the count-in: the song has not started
    for (float y = top; y < bottom; y += 7) c->drawRect(SkRect::MakeLTRB(r.left(), y, r.right(), std::min(bottom, y + 3.5f)), fillP(col));
    return;
  }
  if (l.style == "glow") {
    const float a = SkColorGetA(col) / 255.f;
    c->drawRect(SkRect::MakeLTRB(px - 6 - lw / 2, top, px + 6 + lw / 2, bottom), fillP(withAlpha(col, 0.1f * a)));
    c->drawRect(SkRect::MakeLTRB(px - 2.5f - lw / 2, top, px + 2.5f + lw / 2, bottom), fillP(withAlpha(col, 0.2f * a)));
  }
  c->drawRect(r, fillP(col));
}

void clipPiece(SkCanvas* c, const View* v, const Look& l, SkColor clip, float alpha, float px, float top, float bottom) {
  if (bottom <= top) return;
  c->drawRect(lineRect(v, l, px, top, bottom), fillP(withAlpha(clipTint(clip), alpha)));
}
// lighter than the clip itself, so the line never sinks into a clip of its own colour
SkColor clipTint(SkColor clip) { return mix(clip, SK_ColorWHITE, 0.5f); }

float seenShare(const Look& l, const Now& n) { return std::sqrt(lineAlpha(l, n)) * (n.rec && l.recLook ? 0.45f : 0.9f); }

void keepSeen(SkCanvas* c, View* v, const Look& l, SkColor col, float strength, float px, float top, float bottom) {
  if (!l.contrast || bottom <= top || strength <= 0.01f || !v->window()) return;
  SkRuntimeEffect* fx = seenEffect();
  if (!fx) return;
  const SkRect r = lineRect(v, l, px, top, bottom);
  // three looks at the ground, a little above, a little below and at the place itself, mixed evenly: over a thin line or
  // the edge of a wave the playhead goes over in steps instead of jumping between light and dark
  constexpr float kAt[] = {-1.5f, 1.5f, 0};
  const float want = strength;
  for (int i = 0; i < 3; ++i) {
    const float u[2] = {lightness(col), want / (3 - i * want)};
    SkPaint p;
    p.setColorFilter(fx->makeColorFilter(SkData::MakeWithCopy(u, sizeof u)));
    if (!v->window()->drawUnder(c, r, kAt[i], p)) return;
  }
}

SkColor seenOn(SkColor col, SkColor ground, float strength) {
  const float l = lightness(ground), t = std::clamp((std::fabs(l - lightness(col)) - kSinkA) / (kSinkB - kSinkA), 0.f, 1.f);
  const SkColor ink = l > 0.5f ? mix(SK_ColorBLACK, ground, 0.84f) : mix(SK_ColorWHITE, ground, 0.92f);
  return mix(ink, col, strength * (1 - t * t * (3 - 2 * t)));
}

void levelTick(SkCanvas* c, SkColor clip, float px, float cy, float level) {
  if (level <= 0.03f) return;
  const float len = 1.5f + std::min(1.f, level) * 6.5f;
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(px - len, cy - 1, px + len, cy + 1), 1, 1), fillP(withAlpha(mix(clip, SK_ColorWHITE, 0.45f), 0.85f)));
}

float flagWidth(const Ctx& x, const std::string& text) { return std::ceil(utf8::width(numFont(x), text)) + 8; }

void head(SkCanvas* c, const Ctx& x, const Look& l, const Now& n, const Rows& r, float px, float viewW) {
  if (!hasHead(l)) return;
  const SkColor col = headColor(x.th, l, n);
  const bool own = col != baseColor(x.th, l);          // red or yellow: the fill takes the colour too
  const float y = r.a, mh = r.b - r.a, pa = l.playLook ? n.play : 1, A = n.alpha;
  const float rim = (l.playLook ? lerp(0.78f, 1, n.play) : 1) * A;
  c->save();
  if (n.grab > 0.01f) {  // under the pointer it grows a little: it can be taken
    const float s = 1 + n.grab * 0.2f, my = y + mh / 2;
    c->translate(px, my);
    c->scale(s, s);
    c->translate(-px, -my);
  }
  if (l.head == "flag") {
    const float w = flagWidth(x, n.flag), fx = flagRight(px, w, viewW) ? px + 0.5f : px - 0.5f - w, fy = y + 1.5f, fh = std::min(11.f, mh - 2);
    const SkRRect box = SkRRect::MakeRectXY(SkRect::MakeXYWH(fx, fy, w, fh), 2.5f, 2.5f);
    if (!n.hollow) c->drawRRect(box, fillP(withAlpha(mix(col, kDark, 0.1f + 0.14f * pa), 0.92f * A)));
    c->drawRRect(box, pen(withAlpha(col, 0.85f * rim), 1));
    if (!n.hollow) utf8::draw(c, n.flag, fx + 4, fy + fh / 2 + 3.2f, numFont(x), fillP(withAlpha(mix(col, SK_ColorWHITE, 0.75f), A)));
    c->restore();
    return;
  }
  const bool slim = l.head == "slim";
  const SkPath m = shield(px, y, mh, slim ? 4 : 5.5f, slim ? 0.42f : 0.55f);
  float fill = 0;
  SkColor ground = own ? col : mix(col, pageC(0xffe1e4ec), 0.4f);  // a light glass, a little of the line's colour in it
  if (l.head == "shield" || slim) fill = l.playLook ? lerp(0.14f, 0.34f, pa) : 0.26f;  // see-through: the ruler's numbers show
  else if (l.head == "tint") { fill = l.playLook ? lerp(0.34f, 0.6f, pa) : 0.5f; ground = col; }
  else if (l.head == "outline") fill = l.playLook ? 0.16f * pa : 0;
  if (x.th.lk && !own) ground = x.th.lkPlay;
  if (fill > 0 && !n.hollow) c->drawPath(m, fillP(withAlpha(ground, fill * A)));
  c->drawPath(m, pen(withAlpha(col, (l.head == "outline" ? 0.95f : 0.85f) * rim), l.head == "outline" ? 1.25f : 1));
  c->restore();
  if (n.grab > 0.02f && !n.held && A >= 1) {  // two small arrows: drag me
    const SkPaint p = pen(withAlpha(col, 0.7f * n.grab), 1.2f);
    const float my = y + mh / 2;
    for (int d : {-1, 1}) {
      SkPath a;
      a.moveTo(px + d * 10.5f, my - 3);
      a.lineTo(px + d * 13.5f, my);
      a.lineTo(px + d * 10.5f, my + 3);
      c->drawPath(a, p);
    }
  }
}

void wash(SkCanvas* c, const Theme& th, float x0, float x1, float top, float bottom, float amount) {
  if (x1 <= x0 || amount <= 0.01f) return;
  SkPaint p;  // no antialiasing: one plain blended rectangle
  p.setColor(withAlpha(th.light ? SK_ColorBLACK : SK_ColorWHITE, 0.04f * amount));
  c->drawRect(SkRect::MakeLTRB(std::floor(x0), top, std::floor(x1), bottom), p);
}

void startMark(SkCanvas* c, const View* v, SkColor col, SkColor ground, const Rows& r, float px) {
  // a small solid arrow on the ruler's lower edge: the times stand above it (their feet are 3 points over r.b), so it never
  // lies on one. A rim of the ruler's own colour keeps it apart from the ticks and the sections' line
  const float mid = LinePos::line(v, px, 1 / v->pixelScale(), 0, 1).centerX();
  SkPath a;
  a.moveTo(mid - 4.5f, r.h - 6.2f);
  a.lineTo(mid + 4.5f, r.h - 6.2f);
  a.lineTo(mid, r.h - 0.4f);
  a.close();
  c->save();
  c->clipRect(SkRect::MakeLTRB(px - 8, r.h - 7.6f, px + 8, r.h));
  c->drawPath(a, pen(ground, 2.6f));
  c->drawPath(a, fillP(mix(col, ground, 0.9f)));
  c->restore();
}

void recStrip(SkCanvas* c, const Rows& r, float x0, float x1) {
  if (x1 <= x0) return;
  c->drawRect(SkRect::MakeLTRB(x0, r.b + 1, x1, r.h - 1), fillP(withAlpha(kRec, 0.62f)));
}

void ghostLine(SkCanvas* c, const View* v, float px, float top, float bottom, float amount) {
  if (amount <= 0.01f) return;
  const SkRect r = LinePos::line(v, px, 1 / v->pixelScale(), top, bottom);
  const SkPaint p = fillP(withAlpha(loopHi(), 0.7f * amount));
  for (float y = top; y < bottom; y += 6) c->drawRect(SkRect::MakeLTRB(r.left(), y, r.right(), std::min(bottom, y + 3)), p);
}

void readout(SkCanvas* c, const Ctx& x, SkColor col, const Rows& r, float px, float viewW, const std::string& text, bool onBar) {
  if (text.empty()) return;
  const SkFont f = numFont(x);
  const float w = std::ceil(utf8::width(f, text)) + 12, h = std::min(13.f, r.a - 2.5f), bx = std::clamp(px - w / 2, 2.f, std::max(2.f, viewW - w - 2));
  const SkRRect box = SkRRect::MakeRectXY(SkRect::MakeXYWH(bx, 1.5f, w, h), 4, 4);
  c->drawRRect(box, fillP(withAlpha(kDark, 0.94f)));
  c->drawRRect(box, pen(onBar ? kOnBar : withAlpha(col, 0.45f), 1));
  utf8::draw(c, text, bx + 6, 1.5f + h / 2 + 3.2f, f, fillP(onBar ? kOnBar : withAlpha(SK_ColorWHITE, 0.95f)));
}

void countIn(SkCanvas* c, const Ctx&, SkColor col, const Rows& r, float px, float viewW, int beats, int at) {
  beats = std::clamp(beats, 1, 12);
  const float w = 12 + (beats - 1) * 6.f + 6, h = std::min(12.f, r.a - 3), cx = std::clamp(px, w / 2 + 2, std::max(w / 2 + 2, viewW - w / 2 - 2));
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(cx - w / 2, 2, w, h), h / 2, h / 2), fillP(withAlpha(kDark, 0.92f)));
  for (int d = 0; d < beats; ++d)
    c->drawCircle(cx - w / 2 + 9 + d * 6.f, 2 + h / 2, d == at ? 2.4f : 1.9f, fillP(withAlpha(col, d <= at ? 1 : 0.28f)));
}

SkRect offRect(const Ctx& x, const Rows& r, bool left, float viewW, const std::string& text) {
  SkFont f = x.text.inter(600, 9);
  const float w = std::ceil(utf8::width(f, text)) + 18;
  return SkRect::MakeXYWH(left ? 3 : viewW - w - 3, r.a + 1.5f, w, std::min(11.f, r.b - r.a - 2));
}
void offPointer(SkCanvas* c, const Ctx& x, SkColor col, const SkRect& at, bool left, const std::string& text, bool hot) {
  const SkRRect box = SkRRect::MakeRectXY(at, at.height() / 2, at.height() / 2);
  c->drawRRect(box, fillP(withAlpha(kDark, 0.92f)));
  c->drawRRect(box, pen(withAlpha(col, hot ? 0.95f : 0.55f), 1));
  const float ax = left ? at.left() + 6.5f : at.right() - 6.5f, d = left ? -1 : 1, my = at.centerY();
  SkPath a;
  a.moveTo(ax - d * 1.5f, my - 3);
  a.lineTo(ax + d * 1.5f, my);
  a.lineTo(ax - d * 1.5f, my + 3);
  c->drawPath(a, pen(col, 1.3f));
  utf8::draw(c, text, left ? at.left() + 12 : at.left() + 6, my + 3.2f, x.text.inter(600, 9), fillP(withAlpha(SK_ColorWHITE, hot ? 1 : 0.88f)));
}

SkRect actionsRect(const Rows& r, float px, float viewW) {
  const bool right = px + 9 + kActW < viewW - 2;
  return SkRect::MakeXYWH(right ? px + 9 : px - 9 - kActW, std::max(0.f, r.a - 1.5f), kActW, std::min(kActH, r.h - (r.a - 1.5f)));
}
int actionAt(const SkRect& pill, SkPoint p) {
  if (!pill.contains(p.x(), p.y())) return -1;
  return std::clamp(int((p.x() - pill.left() - 5) / 19), 0, kActs - 1);
}
const char* actionName(int i) {
  static const char* const k[kActs] = {"Split here", "New song part here", "Loop starts here", "Loop ends here"};
  return i >= 0 && i < kActs ? k[i] : "";
}
void actionIcon(SkCanvas* c, int i, SkPoint m, SkColor ink) {
  const SkPaint p = pen(ink, 1.2f);
  const float cx = m.x(), cy = m.y();
  if (i == 0) {  // scissors
    c->drawCircle(cx - 2.6f, cy + 3, 1.6f, p);
    c->drawCircle(cx + 2.6f, cy + 3, 1.6f, p);
    c->drawLine(cx - 1.8f, cy + 1.6f, cx + 2.8f, cy - 4.5f, p);
    c->drawLine(cx + 1.8f, cy + 1.6f, cx - 2.8f, cy - 4.5f, p);
  } else if (i == 1) {  // a small flag: a part of the song begins
    c->drawLine(cx - 2.5f, cy - 4.5f, cx - 2.5f, cy + 4.5f, p);
    SkPath f;
    f.moveTo(cx - 2.5f, cy - 4.5f);
    f.lineTo(cx + 3.8f, cy - 2);
    f.lineTo(cx - 2.5f, cy + 0.5f);
    f.close();
    c->drawPath(f, fillP(ink));
  } else {  // the loop's start [ or end ]
    const float d = i == 2 ? -1 : 1;
    SkPath b;
    b.moveTo(cx - d * 1.5f, cy - 4);
    b.lineTo(cx + d * 2, cy - 4);
    b.lineTo(cx + d * 2, cy + 4);
    b.lineTo(cx - d * 1.5f, cy + 4);
    c->drawPath(b, p);
    c->drawCircle(cx - d * 2.2f, cy, 1, fillP(ink));
  }
}
void actions(SkCanvas* c, const Theme&, const SkRect& pill, float px, float amount, int hot) {
  if (amount <= 0.01f) return;
  const bool right = pill.left() > px;
  c->save();
  c->clipRect(right ? SkRect::MakeLTRB(pill.left() - 1, pill.top() - 1, pill.left() + pill.width() * amount + 1, pill.bottom() + 1)
                    : SkRect::MakeLTRB(pill.right() - pill.width() * amount - 1, pill.top() - 1, pill.right() + 1, pill.bottom() + 1));
  const SkRRect box = SkRRect::MakeRectXY(pill.makeInset(0.5f, 0.5f), pill.height() / 2, pill.height() / 2);
  c->drawRRect(box, fillP(withAlpha(kDark, 0.96f * amount)));
  c->drawRRect(box, pen(withAlpha(SK_ColorWHITE, 0.22f * amount), 1));
  for (int i = 0; i < kActs; ++i) {
    const SkPoint m{pill.left() + 14.5f + i * 19, pill.centerY()};
    if (i == hot) c->drawCircle(m.x(), m.y(), 7.5f, fillP(withAlpha(SK_ColorWHITE, 0.16f)));
    actionIcon(c, i, m, withAlpha(i >= 2 ? loopHi(true) : SkColorSetRGB(235, 237, 243), (i == hot ? 1 : 0.85f) * amount));
  }
  c->restore();
}

void streak(SkCanvas* c, SkColor col, const Rows& r, float fromX, float toX, float amount) {
  if (amount <= 0.01f) return;
  const SkPoint pts[2] = {{fromX, 0}, {toX, 0}};
  const SkColor cs[2] = {withAlpha(col, 0), withAlpha(col, 0.7f * amount)};
  SkPaint p;
  p.setShader(SkGradientShader::MakeLinear(pts, cs, nullptr, 2, SkTileMode::kClamp));
  c->drawRect(SkRect::MakeLTRB(std::min(fromX, toX), r.b + 0.5f, std::max(fromX, toX), r.h - 0.5f), p);
  c->drawCircle(toX, r.a + (r.b - r.a) / 2, 6 + (1 - amount) * 10, pen(withAlpha(col, 0.55f * amount), 1.2f));
}
void streakLine(SkCanvas* c, const View* v, SkColor col, float px, float top, float bottom, float amount) {
  if (amount <= 0.01f) return;
  c->drawRect(LinePos::line(v, px, 1 / v->pixelScale(), top, bottom), fillP(withAlpha(col, 0.4f * amount)));
}

void skimLine(SkCanvas* c, const View* v, const Theme& th, float px, float top, float bottom, bool ruler, bool onBar) {
  // in the background: it only says "here", the playhead stays the one line that counts
  const SkColor ink = onBar ? kOnBar : (th.light ? SK_ColorBLACK : SK_ColorWHITE);
  c->drawRect(LinePos::line(v, px, 1 / v->pixelScale(), top, bottom), fillP(withAlpha(ink, ruler ? (onBar ? 0.5f : 0.3f) : (onBar ? 0.16f : 0.1f))));
}
void skimText(SkCanvas* c, const Ctx& x, const Rows& r, float px, float viewW, const std::string& text, bool onBar) {
  if (text.empty()) return;
  const SkFont f = numFont(x, 8.5f);
  const float w = std::ceil(utf8::width(f, text)) + 8, h = std::min(11.f, r.a - 3.5f), bx = std::clamp(px + 3, 2.f, std::max(2.f, viewW - w - 2));
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(bx, 2, w, h), 3, 3), fillP(withAlpha(kDark, 0.6f)));
  utf8::draw(c, text, bx + 4, 2 + h / 2 + 3, f, fillP(withAlpha(onBar ? kOnBar : SK_ColorWHITE, onBar ? 0.9f : 0.62f)));
}

std::string barText(int bar, int beat) {
  char t[32];
  std::snprintf(t, sizeof t, "%d.%d", bar, beat);
  return t;
}
std::string timeText(double sec, bool tenths) {
  char t[32];
  sec = std::max(0.0, sec);
  if (tenths) {
    const double s = std::floor(sec * 10 + 1e-6) / 10;
    std::snprintf(t, sizeof t, "%d:%04.1f", int(s / 60), std::fmod(s, 60));
  } else {
    std::snprintf(t, sizeof t, "%d:%02d", int(sec / 60), int(std::fmod(sec, 60)));
  }
  return t;
}

}  // namespace fn::ui::ph
