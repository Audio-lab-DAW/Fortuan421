// Fortuan Native: the camera of the Mixer's Stage view (mixer/stage.h). A room is a box in metres; this turns its points into
// points on the screen and back, cuts lines and faces where they pass behind the eye, and nothing else: no state of the
// song, no drawing of its own.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

#include "include/core/SkPath.h"
#include "include/core/SkPoint.h"
#include "include/core/SkRect.h"

namespace fn::ui {

// a point of the room in metres: x to the right, y up from the floor, z to the front; 0 is the middle of the floor
struct V3 {
  float x = 0, y = 0, z = 0;
};
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 norm(V3 a) { const float l = length(a); return l > 1e-9f ? a * (1 / l) : a; }
inline V3 between(V3 a, V3 b, float t) { return a + (b - a) * t; }

struct RoomCam {
  enum View { Outside = 0, Inside, Top };
  static constexpr float kNear = 0.2f;  // nothing nearer to the eye than this is drawn
  static constexpr float kPitchLo = 0.06f, kPitchHi = 1.4f, kInLo = -0.5f, kInHi = 0.9f;

  // w, d, h: the room; the picture fits into `box`; ears: where the listener's head is (the eye, inside)
  void set(View v, float yaw, float pitch, float zoom, float w, float d, float h, const SkRect& box, V3 ears) {
    if (v == Inside) {
      C = {ears.x, 1.5f, ears.z};
      F = {std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
      R = norm(cross({0, 1, 0}, F));
      U = cross(F, R);
      s = box.height() / 2 / std::tan(0.72f) * zoom;
      ox = box.centerX();
      oy = box.centerY();
      return;
    }
    const bool top = v == Top;
    if (top) { yaw = 0; pitch = 1.52f; }
    const float big = std::max({w, d, h * 1.4f}), dist = big * 1.25f + 4;
    const V3 T{0, top ? 0 : h * 0.34f, 0};
    C = {T.x - dist * std::sin(yaw) * std::cos(pitch), T.y + dist * std::sin(pitch), T.z - dist * std::cos(yaw) * std::cos(pitch)};
    F = norm(T - C);
    R = norm(cross({0, 1, 0}, F));
    U = cross(F, R);
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;  // the box fills the picture, however it is turned
    for (float x : {-w / 2, w / 2})
      for (float z : {-d / 2, d / 2})
        for (float y : {0.f, top ? 0.f : h}) {
          const V3 c = cam({x, y, z});
          const float qx = c.x / c.z, qy = -c.y / c.z;
          x0 = std::min(x0, qx); x1 = std::max(x1, qx);
          y0 = std::min(y0, qy); y1 = std::max(y1, qy);
        }
    s = std::min(box.width() / std::max(1e-6f, x1 - x0), box.height() / std::max(1e-6f, y1 - y0)) * zoom;
    ox = box.centerX() - (x0 + x1) / 2 * s;
    oy = box.centerY() - (y0 + y1) / 2 * s;
  }

  V3 cam(V3 p) const { const V3 d = p - C; return {dot(d, R), dot(d, U), dot(d, F)}; }
  SkPoint scr(V3 c) const { return {c.x / c.z * s + ox, -c.y / c.z * s + oy}; }
  float size(float metres, float depth) const { return s * metres / std::max(kNear, depth); }
  // where a point is on the screen; false = behind the eye
  bool at(V3 p, SkPoint& q, float* depth = nullptr) const {
    const V3 c = cam(p);
    if (depth) *depth = c.z;
    if (c.z < kNear) return false;
    q = scr(c);
    return true;
  }
  // the point at height y that lies under a point of the screen
  bool onPlane(SkPoint q, float y, V3& out) const {
    const float a = (q.x() - ox) / s, b = -(q.y() - oy) / s;
    const V3 dir = norm(R * a + U * b + F);
    if (std::fabs(dir.y) < 1e-4f) return false;
    const float t = (y - C.y) / dir.y;
    if (t <= 0 || t >= 400) return false;
    out = {C.x + t * dir.x, y, C.z + t * dir.z};
    return true;
  }
  void line(SkPath& p, V3 a, V3 b) const {
    V3 ca = cam(a), cb = cam(b);
    if (ca.z < kNear && cb.z < kNear) return;
    if (ca.z < kNear) ca = between(ca, cb, (kNear - ca.z) / (cb.z - ca.z));
    else if (cb.z < kNear) cb = between(ca, cb, (kNear - ca.z) / (cb.z - ca.z));
    p.moveTo(scr(ca));
    p.lineTo(scr(cb));
  }
  // one line through all of them, broken only where it passes behind the eye (so that dashes run on around a bend)
  void lines(SkPath& p, const std::vector<V3>& v, bool closed = false) const {
    bool open = false;  // the last piece ended at this piece's start
    const size_t n = v.size() + (closed && v.size() > 2 ? 1 : 0);
    for (size_t i = 1; i < n; ++i) {
      const V3 a = cam(v[i - 1]), b = cam(v[i % v.size()]);
      if (a.z >= kNear && b.z >= kNear) {
        if (!open) p.moveTo(scr(a));
        p.lineTo(scr(b));
        open = true;
      } else {
        line(p, v[i - 1], v[i % v.size()]);
        open = false;
      }
    }
  }
  // a face; false = nothing of it is in front of the eye
  bool face(SkPath& p, const std::vector<V3>& v) const {
    std::vector<V3> out;
    for (size_t i = 0; i < v.size(); ++i) {
      const V3 a = cam(v[i]), b = cam(v[(i + 1) % v.size()]);
      const bool in = a.z >= kNear, next = b.z >= kNear;
      if (in) out.push_back(a);
      if (in != next) out.push_back(between(a, b, (kNear - a.z) / (b.z - a.z)));
    }
    if (out.size() < 3) return false;
    for (size_t i = 0; i < out.size(); ++i) i ? p.lineTo(scr(out[i])) : p.moveTo(scr(out[i]));
    p.close();
    return true;
  }
  static std::vector<V3> ring(V3 c, float r, int n = 40) {
    std::vector<V3> v;
    v.reserve((size_t)n);
    for (int i = 0; i < n; ++i) { const float a = (float)i / (float)n * 6.2831853f; v.push_back({c.x + r * std::cos(a), c.y, c.z + r * std::sin(a)}); }
    return v;
  }

  V3 C, R{1, 0, 0}, U{0, 1, 0}, F{0, 0, 1};
  float s = 1, ox = 0, oy = 0;
};

}  // namespace fn::ui
