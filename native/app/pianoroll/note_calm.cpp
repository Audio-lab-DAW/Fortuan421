// Fortuan Native: the note editor's calm colours, see note_calm.h. The numbers were chosen on the drawings for the Pad's
// blue (kRef); another colour is moved in lightness until it stands out from its ground as much as the blue does.
#include "pianoroll/note_calm.h"

#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"

namespace fn::ui {

int noteContrast = 0;
SkColor solidBody(const Theme& th) { return mix(th.panel, deep(th), 0.85f); }

namespace {
constexpr SkColor kRef = 0xff8f9bff, kRefClip = 0xff444967, kAmberInk = 0xffd9bd68;

struct Hls { float h, l, s; };
Hls hls(SkColor c) {
  const float r = SkColorGetR(c) / 255.f, g = SkColorGetG(c) / 255.f, b = SkColorGetB(c) / 255.f;
  const float hi = std::max({r, g, b}), lo = std::min({r, g, b}), d = hi - lo, l = (hi + lo) / 2;
  if (d < 1e-4f) return {0, l, 0};
  const float h = hi == r ? (g - b) / d : hi == g ? 2 + (b - r) / d : 4 + (r - g) / d;
  return {h < 0 ? h + 6 : h, l, d / (1 - std::fabs(2 * l - 1))};
}
SkColor rgb(float h, float l, float s) {
  const float a = s * std::min(l, 1 - l);
  auto one = [&](float n) {
    const float k = std::fmod(n + h * 2, 12.f);
    return (U8CPU)std::lround(255 * std::clamp(l - a * std::clamp(std::min(k - 3, 9 - k), -1.f, 1.f), 0.f, 1.f));
  };
  return SkColorSetRGB(one(0), one(8), one(4));
}
float lum(SkColor c) {
  auto one = [](unsigned v) { const float x = v / 255.f; return x <= 0.04045f ? x / 12.92f : std::pow((x + 0.055f) / 1.055f, 2.4f); };
  return 0.2126f * one(SkColorGetR(c)) + 0.7152f * one(SkColorGetG(c)) + 0.0722f * one(SkColorGetB(c));
}
SkColor atLum(float h, float s, float want) {
  float a = 0, z = 1;
  for (int i = 0; i < 9; ++i) (lum(rgb(h, (a + z) / 2, s)) < want ? a : z) = (a + z) / 2;
  return rgb(h, (a + z) / 2, s);
}
SkColor refTone(float l, float share) { return rgb(hls(kRef).h, l, share); }
float step(float soft, float medium, float strong) { return noteContrast <= 0 ? soft : noteContrast == 1 ? medium : strong; }
}  // namespace

SkColor calmAmber(bool light) { return light ? mix(0xffd6b452, SK_ColorBLACK, 0.72f) : 0xffd6b452; }

SkColor calmGround(SkColor clip, bool light) {
  const Hls k = hls(clip);
  if (light) return rgb(k.h, 0.93f, k.s * 0.35f);
  return atLum(k.h, k.s * 0.30f, lum(refTone(step(0.17f, 0.15f, 0.13f), 0.30f)));
}

CalmNotes calmNotes(SkColor clip, SkColor ground, bool inClip, bool light) {
  const Hls k = hls(clip);
  const SkColor on = inClip ? kRefClip : refTone(0.17f, 0.30f);
  const float g = lum(ground) + 0.05f, more = step(0, 0.05f, 0.10f);
  auto tone = [&](float l, float share) {
    const float r = (lum(refTone(l, share)) + 0.05f) / (lum(on) + 0.05f);  // the contrast the drawing has
    return atLum(k.h, k.s * share, std::clamp((light ? g / r : g * r) - 0.05f, 0.004f, 0.8f));
  };
  CalmNotes o;
  o.body0 = inClip ? tone(0.57f + more, 0.43f) : tone(0.40f + more, 0.33f);
  o.body1 = inClip ? tone(0.66f + more, 0.43f) : tone(0.49f + more, 0.33f);
  o.edge = inClip ? tone(0.77f + more * 0.7f, 0.49f) : tone(0.67f + more, 0.38f);
  o.flag = inClip ? tone(0.78f + more * 0.7f, 0.42f) : o.edge;
  o.picked = light ? 0xff22252e : inClip ? 0xffe6e9f4 : 0xffdfe2ec;
  o.onPicked = light ? 0xfff2f3f7 : 0xff141722;
  o.text = lum(mix(o.body1, o.body0, 0.75f)) > 0.19f ? 0xff14161d : 0xffe6e9f4;
  return o;
}

CalmGrid calmGrid(bool inClip) {
  if (inClip) { const float k = step(1, 1.25f, 1.5f); return {0.04f * k, 0.055f * k, 0.032f * k, 0.075f * k, 0.17f * k}; }
  const float k = step(1, 1.36f, 1.82f);
  return {0.032f * k, 0.04f * k, 0.022f * k, 0.05f * k, 0.11f * k};
}

CalmKeys calmKeys(const Theme& th, bool inClip) {
  if (!inClip && th.light) {
    const SkColor ink = mix(th.ink, SK_ColorWHITE, step(0.62f, 0.76f, 0.92f));
    return {withAlpha(SK_ColorWHITE, 0.3f), ink, mix(th.ink, ink, 0.5f), mix(kAmberInk, SK_ColorBLACK, 0.55f), 0xfff4f5f8, 0xff7d818d, withAlpha(ink, 0.45f)};
  }
  const SkColor name = pageC(noteContrast <= 0 ? 0xff8b91a2 : noteContrast == 1 ? 0xffa4aabb : 0xffcdd1dd);
  return {inClip ? pageC(0xff1a1c27) : withAlpha(0xff0a0c12, 0.33f), name, mix(pageC(0xffffffff), name, 0.3f), inClip && th.light ? mix(kAmberInk, SK_ColorBLACK, 0.55f) : kAmberInk,
          pageC(0xff787d8e), pageC(0xff252833), withAlpha(name, 0.55f)};
}

SkColor clipGround(const Theme& th, const song::Track& t, const song::Clip& k) {
  SkBitmap one;  // painted once on a single pixel: always what the arrangement paints
  one.allocN32Pixels(1, 1);
  SkCanvas c(one);
  c.clear(ArrTimeline::rowColor(th, true));
  ArrTimeline::clipFace(&c, th, SkRect::MakeLTRB(-4, -60, 5, 5), t, k, true);
  return one.getColor(0, 0);
}

}  // namespace fn::ui
