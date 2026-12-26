#include "devices/wave_stack.h"

#include "devices/inst_pics_kit.h"

namespace fn::dev {
using namespace pic;

namespace {
constexpr SkColor kRoom = 0xff07080c;  // the picture's ground
constexpr float kDeep = 1.7f, kHigh = .52f, kFar = .1f;  // the room's depth and height, and how much smaller the back looks
}  // namespace

void StackCycles::around(float place, size_t& i, size_t& j, float& t) const {
  const size_t n = size();
  i = 0;
  while (i + 2 < n && pos[i + 1] <= place) ++i;
  j = std::min(n - 1, i + 1);
  const float gap = pos[j] - pos[i];
  t = gap > 1e-6f ? std::clamp((place - pos[i]) / gap, 0.f, 1.f) : 0;
}
CycleWave StackCycles::at(float place) const {
  if (!size()) return CycleWave(128);
  size_t i, j;
  float t;
  around(place, i, j, t);
  CycleWave o = (*w)[i];
  const CycleWave& b = (*w)[j];
  for (size_t k = 0; k < o.size(); ++k) o[k] += (b[k % b.size()] - o[k]) * t;
  return o;
}
float StackCycles::heightAt(float place) const {
  if (height.size() < size() || !size()) return 1;
  size_t i, j;
  float t;
  around(place, i, j, t);
  return height[i] + (height[j] - height[i]) * t;
}

StackRoom::StackRoom(const SkRect& box, const StackView& v)
    : fCy(std::cos(v.yaw)), fSy(std::sin(v.yaw)), fCt(std::cos(v.tilt)), fSt(std::sin(v.tilt)), fSide(v.yaw >= 0 ? 1.f : -1.f),
      fWide(std::clamp(.65f * box.width() / std::max(1.f, box.height()), 1.f, 2.4f)) {  // a flat box gets a wide room, so the usual view fills it
  // as large as the box allows from every side
  float l = 1e9f, t = 1e9f, r = -1e9f, b = -1e9f;
  for (int i = 0; i < 8; ++i) {
    const SkPoint q = flat(i & 1 ? 1.f : -1.f, i & 2 ? 1.f : 0.f, i & 4 ? 1.f : 0.f);
    l = std::min(l, q.x()); r = std::max(r, q.x());
    t = std::min(t, q.y()); b = std::max(b, q.y());
  }
  for (float z : {0.f, 1.f}) {  // the rail, with room for a number beside it
    const SkPoint q = flat(fSide * (kRail1 + .1f), 0, z);
    l = std::min(l, q.x()); r = std::max(r, q.x());
    b = std::max(b, q.y());
  }
  fK = std::min(box.width() / std::max(.01f, r - l), box.height() / std::max(.01f, b - t));
  fX = box.centerX() - (l + r) / 2 * fK;
  fY = box.centerY() - (t + b) / 2 * fK;
}
SkPoint StackRoom::flat(float x, float y, float z) const {
  const float X = x * fWide, Y = y * kHigh, Z = (z - .5f) * kDeep;
  const float x1 = X * fCy + Z * fSy, z1 = -X * fSy + Z * fCy;
  const float y1 = Y * fCt + z1 * fSt, z2 = -Y * fSt + z1 * fCt;
  const float k = 1 / (1 + z2 * kFar);
  return {x1 * k, -y1 * k};
}
SkPoint StackRoom::at(float x, float y, float z) const {
  const SkPoint q = flat(x, y, z);
  return {fX + q.x() * fK, fY + q.y() * fK};
}
SkPath StackRoom::line(const CycleWave& w, float place, float height, size_t points) const {
  SkPathBuilder p;
  const size_t n = w.size(), step = std::max<size_t>(1, n / std::max<size_t>(8, points));
  for (size_t k = 0; k <= n; k += step) {
    const SkPoint q = at(-1 + 2.f * k / n, (.5f + .5f * w[k % n]) * height, place);
    if (k) p.lineTo(q); else p.moveTo(q);
  }
  return p.detach();
}
SkPath StackRoom::curtain(const SkPath& line, float place) const {
  SkPathBuilder p(line);
  p.lineTo(at(1, 0, place)).lineTo(at(-1, 0, place)).close();
  return p.detach();
}
std::pair<SkPoint, SkPoint> StackRoom::rail(float place) const { return {at(fSide * kRail0, 0, place), at(fSide * kRail1, 0, place)}; }

double StackRoom::along(SkPoint p) const {
  const SkPoint a = onRail(0), d = onRail(1) - a;
  const float want = SkPoint::DotProduct(p - a, d);
  float lo = 0, hi = 1;  // the back is drawn smaller, so the places are not even on the picture
  for (int i = 0; i < 20; ++i) {
    const float m = (lo + hi) / 2;
    (SkPoint::DotProduct(onRail(m) - a, d) < want ? lo : hi) = m;
  }
  return (lo + hi) / 2;
}
bool StackRoom::byRail(SkPoint p) const {
  const SkPoint a = onRail(0);
  SkPoint d = onRail(1) - a;
  const float len = d.length();
  if (len < 30) return false;
  d.scale(1 / len);
  SkPoint out{-d.y(), d.x()};  // away from the waves
  const auto edge = rail(.5f);
  if (SkPoint::DotProduct(edge.second - edge.first, out) < 0) out.negate();
  const float u = SkPoint::DotProduct(p - a, d), v = SkPoint::DotProduct(p - a, out);
  return u > -10 && u < len + 10 && v > -7 && v < 20;
}

void drawStack(SkCanvas* c, const StackRoom& r, const StackCycles& s, const StackLook& k) {
  const int n = (int)s.size();
  if (!n) return;
  // the ground, and the rail beside the waves with what happens along it
  const SkPoint ground[4] = {r.at(-1, 0, 0), r.at(1, 0, 0), r.at(1, 0, 1), r.at(-1, 0, 1)};
  c->drawPath(SkPathBuilder().addPolygon({ground, 4}, true).detach(), stroke(white(.12f * k.dim), 1));
  auto band = [&](float a, float b, SkColor col) {
    a = std::clamp(a, 0.f, 1.f);
    b = std::clamp(b, 0.f, 1.f);
    if (b <= a) return;
    const auto p = r.rail(a), q = r.rail(b);
    const SkPoint quad[4] = {p.first, p.second, q.second, q.first};
    c->drawPath(SkPathBuilder().addPolygon({quad, 4}, true).detach(), fill(col));
  };
  band(0, 1, white(.05f * k.dim));
  band(0, k.attack, white(.22f * k.dim));
  if (k.loop0 >= 0) band(k.loop0, k.loop1, withAlpha(k.colour, .35f * k.dim));
  if (k.reach0 >= 0) band(k.reach0, k.reach1, withAlpha(k.colour, .35f * k.dim));
  for (int i = 0; i < n; ++i) {
    const auto t = r.rail(s.pos[i]);
    c->drawLine(t.first, t.second, stroke(white(.3f * k.dim), 1));
  }
  // from the back to the front (yaw stays under a right angle, so the last place is always the farthest)
  const size_t points = n > 24 ? 64 : 128;
  // what stands in front hides what is behind: a solid wall under each line, its hard edge lies under the line itself
  const SkColor room = ui::wellBody(kRoom);
  SkPaint wall = fill(ui::mix(k.colour, room, .055f * k.dim)), litWall = fill(ui::mix(k.colour, room, .26f * k.dim));
  wall.setAntiAlias(false);
  litWall.setAntiAlias(false);
  auto sounding = [&] {
    const SkPath p = r.line(s.at(k.sounding), k.sounding, s.heightAt(k.sounding));
    c->drawPath(r.curtain(p, k.sounding), litWall);
    c->drawPath(p, stroke(withAlpha(k.colour, k.dim), 2));
    const auto t = r.rail(k.sounding);
    c->drawLine(t.first, t.second, stroke(withAlpha(k.colour, k.dim), 2));
  };
  bool lit = k.sounding < 0;
  for (int i = n - 1; i >= 0; --i) {
    const float z = s.pos[i];
    if (!lit && z <= k.sounding) {
      sounding();
      lit = true;
      if (std::fabs(z - k.sounding) < 1e-4f) continue;  // the lit one is this one
    }
    const SkPath p = r.line((*s.w)[i], z, s.heightAt(z), points);
    c->drawPath(r.curtain(p, z), wall);
    const bool played = z >= k.from - 1e-4f && z <= k.to + 1e-4f;
    c->drawPath(p, stroke(withAlpha(k.colour, k.dim * (played ? .3f + .35f * (1 - z) : .13f)), n > 24 ? .9f : 1.1f));
  }
  if (!lit) sounding();
}

void drawStackLine(SkCanvas* c, const StackRoom& r, const StackCycles& s, float place, float lift, SkColor colour, float width) {
  if (!s.size()) return;
  c->drawPath(r.line(s.at(place), place, s.heightAt(place) * lift), stroke(colour, width));
  const auto t = r.rail(place);
  c->drawLine(t.first, t.second, stroke(colour, width));
}

}  // namespace fn::dev
