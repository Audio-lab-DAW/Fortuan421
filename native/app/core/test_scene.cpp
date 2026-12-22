// Fortuan Native (task NUI stage 3): see test_scene.h.
#include "core/test_scene.h"

#include <cmath>
#include <cstdio>

#include "core/text.h"
#include "core/safe_text.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRRect.h"

namespace fn {

static uint32_t rnd(uint32_t& s) {  // xorshift: the same scene on every machine and in every test
  s ^= s << 13;
  s ^= s >> 17;
  s ^= s << 5;
  return s;
}
static float frand(uint32_t& s) { return (rnd(s) & 0xFFFFFF) / float(0x1000000); }

void TestScene::setCount(int n) {
  if (n < 0) n = 0;
  uint32_t s = 0x421F0A;
  fShapes.resize(n);
  for (auto& sh : fShapes) {
    sh.u = frand(s);
    sh.v = frand(s);
    sh.ax = 6 + frand(s) * 40;
    sh.ay = 6 + frand(s) * 30;
    sh.fx = 0.05f + frand(s) * 0.6f;
    sh.fy = 0.05f + frand(s) * 0.6f;
    sh.ph = frand(s) * 6.2831853f;
    sh.size = 3 + frand(s) * 11;
    sh.kind = rnd(s) % 4;
    sh.color = rnd(s) % 16;
  }
}

static SkColor palette(int i) {
  static const SkColor k[16] = {0xFF4FC3F7, 0xFF81C784, 0xFFFFB74D, 0xFFE57373, 0xFFBA68C8, 0xFF4DB6AC,
                                0xFFFFF176, 0xFF7986CB, 0xFFF06292, 0xFFAED581, 0xFF90A4AE, 0xFFFF8A65,
                                0xFF64B5F6, 0xFFDCE775, 0xFF9575CD, 0xFF4DD0E1};
  return k[i & 15];
}

void TestScene::draw(SkCanvas* c, const TextKit& text, float w, float h, double t, float panX, float panY,
                     float zoom) const {
  // background with a faint grid (like the arrangement)
  c->drawColor(SkColorSetRGB(24, 26, 32));
  SkPaint grid;
  grid.setColor(SkColorSetRGB(36, 39, 47));
  for (float x = std::fmod(panX, 40.f * zoom); x < w; x += 40 * zoom) c->drawLine(x, 0, x, h, grid);
  for (float y = std::fmod(panY, 40.f * zoom); y < h; y += 40 * zoom) c->drawLine(0, y, w, y, grid);

  c->save();
  c->translate(panX, panY);
  c->scale(zoom, zoom);
  SkPaint fill[16], stroke[16];
  for (int i = 0; i < 16; ++i) {
    fill[i].setAntiAlias(true);
    fill[i].setColor(palette(i));
    stroke[i] = fill[i];
    stroke[i].setStyle(SkPaint::kStroke_Style);
    stroke[i].setStrokeWidth(1.5f);
    stroke[i].setStrokeCap(SkPaint::kRound_Cap);
  }
  const float tf = (float)std::fmod(t, 3600.0);
  for (const Shape& s : fShapes) {
    float x = s.u * w + s.ax * std::sin(6.2831853f * s.fx * tf + s.ph);
    float y = s.v * h + s.ay * std::cos(6.2831853f * s.fy * tf + s.ph * 1.3f);
    float r = s.size * (0.8f + 0.2f * std::sin(tf * 2 + s.ph));
    switch (s.kind) {
      case 0: c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x - r, y - r * 0.6f, 2 * r, 1.2f * r), 3, 3), fill[s.color]); break;
      case 1: c->drawCircle(x, y, r * 0.7f, fill[s.color]); break;
      case 2: c->drawCircle(x, y, r * 0.8f, stroke[s.color]); break;
      default: {
        float a = tf * (s.fx + 0.2f) * 3 + s.ph;
        c->drawLine(x - r * std::cos(a), y - r * std::sin(a), x + r * std::cos(a), y + r * std::sin(a), stroke[s.color]);
      }
    }
  }
  c->restore();

  // 120 animated number labels in a strip at the bottom (glyph cache, no shaping per frame)
  SkPaint lab;
  lab.setAntiAlias(true);
  lab.setColor(SkColorSetRGB(200, 206, 216));
  const SkFont& f = text.mono();
  char b[16];
  for (int i = 0; i < 120; ++i) {
    float x = 12 + (i % 20) * ((w - 24) / 20);
    float y = h - 92 + (i / 20) * 14;
    std::snprintf(b, sizeof b, "%+6.1f dB", -60 + 60 * (0.5 + 0.5 * std::sin(tf * (0.7 + i * 0.013) + i)));
    utf8::draw(c, b, x, y, f, lab);
  }
}

}  // namespace fn
