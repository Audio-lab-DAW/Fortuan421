// The faint drawings behind "+ Add effect": see add_sketch.h for the rules.
#include "devices/add_sketch.h"

#include <algorithm>
#include <cmath>

#include "include/core/SkPathBuilder.h"

namespace fn::dev {
namespace {
constexpr float kPi = 3.14159265358979f;
constexpr float kPhi = 1.6180339887f;
constexpr float kEdge = 14;  // free room to the box's sides

// a curve as short straight pieces (a hairline needs no more)
template <class F>
void curve(SkPathBuilder& p, int n, bool close, F at) {
  for (int i = 0; i <= n - (close ? 1 : 0); ++i) {
    SkPoint q = at((float)i / (float)n);
    if (i == 0) p.moveTo(q); else p.lineTo(q);
  }
  if (close) p.close();
}
void circle(SkPathBuilder& p, float cx, float cy, float r) { p.addCircle(cx, cy, r); }
void arc(SkPathBuilder& p, float cx, float cy, float r, float a0, float a1) {
  int n = std::max(6, (int)(std::fabs(a1 - a0) * r / 3));
  curve(p, n, false, [&](float t) { float a = a0 + (a1 - a0) * t; return SkPoint{cx + r * std::cos(a), cy + r * std::sin(a)}; });
}
void seg(SkPathBuilder& p, float x0, float y0, float x1, float y1) { p.moveTo(x0, y0).lineTo(x1, y1); }

// 0: two golden spirals turning out of the middle (each quarter turn is 1.618 times wider), drawn in the box's own
// proportions so they end at its top and bottom
void spirals(SkPathBuilder& p, float cx, float cy, float R, float H) {
  const float turns = 4 * kPi, grow = std::log(kPhi) / kPi;  // 1.618 times wider every half turn
  for (float sign : {-1.f, 1.f})
    curve(p, 220, false, [&](float t) {
      float a = t * turns, r = std::exp(grow * (a - turns));  // 1 at the end, which is the top (or bottom) of the box
      return SkPoint{cx + sign * R * r * std::sin(a), cy - sign * H * r * std::cos(a)};
    });
}

// 1: two tones a fifth apart, drawn against each other (a 3:2 Lissajous figure)
void lissajous(SkPathBuilder& p, float cx, float cy, float R, float H) {
  float ry = H;
  curve(p, 240, true, [&](float t) { float a = t * 2 * kPi; return SkPoint{cx + R * std::sin(2 * a), cy + ry * std::sin(3 * a)}; });
}

// 2: a string and its first four overtones
void harmonics(SkPathBuilder& p, float cx, float cy, float R, float H) {
  for (int n = 1; n <= 4; ++n) {
    float a = R / (float)n;
    for (float sign : {-1.f, 1.f})
      curve(p, 120, false, [&](float t) { return SkPoint{cx + sign * a * std::sin(n * kPi * t), cy - H + 2 * H * t}; });
  }
}

// 3: three equal circles, each through the centre of the next
void circles(SkPathBuilder& p, float cx, float cy, float R, float H) {
  float r = std::min(R, H / 2), d = H - r;
  for (int i = -1; i <= 1; ++i) circle(p, cx, cy + i * d, r);
}

// 4: a room in perspective: the box again and again towards the middle, 1.618 times smaller each step
void tunnel(SkPathBuilder& p, float cx, float cy, float R, float H) {
  float k = 1;
  for (int i = 0; i < 5; ++i, k /= kPhi)
    p.addRect(SkRect::MakeLTRB(std::round(cx - R * k) + .5f, std::round(cy - H * k) + .5f, std::round(cx + R * k) - .5f, std::round(cy + H * k) - .5f));
  k *= kPhi;
  for (float sx : {-1.f, 1.f})
    for (float sy : {-1.f, 1.f}) seg(p, cx + sx * (R - .5f), cy + sy * (H - .5f), cx + sx * R * k, cy + sy * H * k);
}

// 5: a crystal: an icosahedron seen through, standing on a corner and drawn out to the box's height
void crystal(SkPathBuilder& p, float cx, float cy, float R, float H) {
  float v[12][3];
  int n = 0;
  for (int a = 0; a < 3; ++a)
    for (float s1 : {-1.f, 1.f})
      for (float s2 : {-1.f, 1.f}) {
        v[n][a] = 0, v[n][(a + 1) % 3] = s1, v[n][(a + 2) % 3] = s2 * kPhi;
        ++n;
      }
  const float len = std::sqrt(1 + kPhi * kPhi);
  const float t1 = std::atan2(1.f, kPhi), t3 = 0.31f;
  SkPoint q[12];
  float wide = 0;
  for (int i = 0; i < 12; ++i) {
    float x = v[i][0], y = v[i][1], z = v[i][2];
    float y1 = y * std::sin(t1) + z * std::cos(t1), z1 = -y * std::cos(t1) + z * std::sin(t1);  // corner (0,1,phi) up
    float x2 = x * std::cos(t3) + z1 * std::sin(t3), z2 = -x * std::sin(t3) + z1 * std::cos(t3);  // turned a little
    q[i] = {x2 / len, -(y1 + 0.16f * z2) / len};
    wide = std::max(wide, std::fabs(q[i].fX));
  }
  for (int i = 0; i < 12; ++i) q[i] = {cx + R * q[i].fX / wide, cy + H * q[i].fY};
  for (int i = 0; i < 12; ++i)
    for (int j = i + 1; j < 12; ++j) {
      float d = 0;
      for (int a = 0; a < 3; ++a) d += (v[i][a] - v[j][a]) * (v[i][a] - v[j][a]);
      if (std::fabs(d - 4) < .01f) p.moveTo(q[i]).lineTo(q[j]);  // an edge is 2 long
    }
}

// 6: sand on a ringing plate (a Chladni figure): the lines where the plate stands still
void plate(SkPathBuilder& p, float cx, float cy, float R, float H) {
  const int NX = 40, NY = std::max(8, (int)(NX * H / R));
  auto f = [&](int i, int j) {
    float x = (float)i / NX, y = (float)j / NY;
    return std::cos(2 * kPi * x) * std::cos(6 * kPi * y) + 0.75f * std::cos(4 * kPi * x) * std::cos(2 * kPi * y) + 0.18f;
  };
  auto X = [&](float i) { return cx - R + 2 * R * i / NX; };
  auto Y = [&](float j) { return cy - H + 2 * H * j / NY; };
  for (int j = 0; j < NY; ++j)
    for (int i = 0; i < NX; ++i) {
      float a = f(i, j), b = f(i + 1, j), c = f(i + 1, j + 1), d = f(i, j + 1);
      SkPoint e[4];
      int k = 0;
      if ((a < 0) != (b < 0)) e[k++] = {X(i + a / (a - b)), Y((float)j)};
      if ((b < 0) != (c < 0)) e[k++] = {X((float)i + 1), Y(j + b / (b - c))};
      if ((d < 0) != (c < 0)) e[k++] = {X(i + d / (d - c)), Y((float)j + 1)};
      if ((a < 0) != (d < 0)) e[k++] = {X((float)i), Y(j + a / (a - d))};
      if (k >= 2) p.moveTo(e[0]).lineTo(e[1]);
      if (k == 4) p.moveTo(e[2]).lineTo(e[3]);
    }
  p.addRect(SkRect::MakeLTRB(std::round(cx - R) + .5f, std::round(cy - H) + .5f, std::round(cx + R) - .5f, std::round(cy + H) - .5f));
}

// 7: rings from two points meeting (two tones beating)
void ripples(SkPathBuilder& p, float cx, float cy, float R, float H) {
  float d = H - R;  // the two centres, above and below the middle
  for (int k = 1; k <= 4; ++k) {
    circle(p, cx, cy - d, R * k / 4);
    circle(p, cx, cy + d, R * k / 4);
  }
}
}  // namespace

const char* addSketchName(int kind) {
  static const char* names[kAddSketches] = {"Golden spirals", "Fifth", "Overtones", "Three circles", "Room", "Crystal", "Ringing plate", "Two rings"};
  return names[((kind % kAddSketches) + kAddSketches) % kAddSketches];
}

SkPath addSketch(int kind, SkRect b) {
  SkPathBuilder p;
  float cx = b.centerX(), cy = b.centerY();
  float R = std::max(8.f, std::min(b.width(), b.height()) / 2 - kEdge), H = std::max(8.f, b.height() / 2 - kEdge);
  switch (((kind % kAddSketches) + kAddSketches) % kAddSketches) {
    case 0: spirals(p, cx, cy, R, H); break;
    case 1: lissajous(p, cx, cy, R, H); break;
    case 2: harmonics(p, cx, cy, R, H); break;
    case 3: circles(p, cx, cy, R, H); break;
    case 4: tunnel(p, cx, cy, R, H); break;
    case 5: crystal(p, cx, cy, R, H); break;
    case 6: plate(p, cx, cy, R, H); break;
    default: ripples(p, cx, cy, R, H); break;
  }
  return p.detach();
}
}  // namespace fn::dev
