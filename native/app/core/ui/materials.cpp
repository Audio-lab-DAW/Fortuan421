// Fortuan Native (task NUI stage 5): see materials.h.
#include "core/ui/materials.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <unordered_map>

#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkShader.h"
#include "include/core/SkSurface.h"
#include "include/core/SkVertices.h"
#include "include/effects/SkGradientShader.h"
#include "include/effects/SkImageFilters.h"
#include "include/effects/SkRuntimeEffect.h"
#include "../../../dsp/al_fft.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {

// ---- the light program: one shader for raised bands (mode 0), sunk-in walls (1) and surface pools (2).
// Brightness per lamp = power / (1 + (d/s)^3), flattened at the top (Ilja 9 Dec: highlights next to a lamp were too
// harsh), plus a faint glint within 7 pt. Bands are the outline's bevel facing the lamp, tapering where it turns away.
const char* kLightSkSL = R"(
uniform float4 rc;     // receiver rect l t r b (local points)
uniform float rad;     // corner radius
uniform float bw;      // band width
uniform float mode;    // 0 raised, 1 sunk-in, 2 pool
uniform float n;       // lamps in use
uniform float str;     // strength
uniform float4 lp[8];  // lamp x y spread power
uniform float4 lc[8];  // lamp colour
half4 main(float2 p) {
  float2 c = (rc.xy + rc.zw) * 0.5;
  float2 h = (rc.zw - rc.xy) * 0.5;
  float2 q = abs(p - c) - h + rad;
  float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - rad;
  float ins = -d;
  float m = 1.0;
  float2 nrm = float2(0.0);
  if (mode < 1.5) {
    m = clamp(ins + 0.5, 0.0, 1.0) * clamp(bw - ins + 0.5, 0.0, 1.0);
    float2 s = sign(p - c);
    if (q.x > 0.0 && q.y > 0.0) nrm = normalize(q) * s;
    else if (q.x > q.y) nrm = float2(s.x, 0.0);
    else nrm = float2(0.0, s.y);
  }
  float3 acc = float3(0.0);
  for (int i = 0; i < 8; i++) {
    if (float(i) < n) {
      float2 dl = lp[i].xy - p;
      float dd = length(dl);
      float face = 1.0;
      if (mode < 1.5) {
        face = dot(nrm, dl / max(dd, 0.001));
        if (mode > 0.5) face = -face;
        face = smoothstep(0.12, 0.5, face);
      }
      float x = dd / lp[i].z;
      float I = lp[i].w / (1.0 + x * x * x);
      float soft = 0.62 * pow(I, 0.6) * (1.0 - 0.4 * min(I, 1.0));
      float gl = 0.2 * lp[i].w * clamp(1.0 - dd / 7.0, 0.0, 1.0);
      float cut = 1.0 - smoothstep(3.0 * lp[i].z, 6.0 * lp[i].z, dd);  // ends exactly at the reach
      acc += lc[i].rgb * (soft + gl) * face * cut;
    }
  }
  acc = clamp(acc * m * str, 0.0, 1.0);
  return half4(half3(acc), half(max(acc.r, max(acc.g, acc.b))));
}
)";

SkRuntimeEffect* lightEffect() {
  static sk_sp<SkRuntimeEffect> e = [] {
    auto r = SkRuntimeEffect::MakeForShader(SkString(kLightSkSL));
    if (!r.effect) std::fprintf(stderr, "light shader: %s\n", r.errorText.c_str());
    return r.effect;
  }();
  return e.get();
}

// ---- the light of flat buttons (class Lit): lamps are rectangles, so the whole edge next to a lit button is lit.
// The light model (redone 22 Dec 2026, Ilja: "more realistic", glow 80% weaker, cast light 20% weaker and without a glow
// of its own). It follows how a small backlit cap lights a matte panel (docs/native-ui/materials.md, "Light model"):
// - mode 2, the glow on the panel round a lamp: the cap shines from `hh` points above the panel, so the panel gets
//   hh^3 / (d^2 + hh^2)^1.5 of it (inverse square times the cosine of the angle it arrives at): bright only right at
//   the cap, then a long faint tail, and no edge where it stops (a smooth window to nothing at the halo's reach).
// - mode 0 / 1, light caught by a raised edge / a sunk-in wall: inverse square with the lamp's size (1 / (1 + (d/s)^2)),
//   Lambert's cosine for how far the edge faces the lamp, the same smooth window at the reach. It is a reflection, so it
//   is one hairline that stays inside the shape it lands on (`px` = one device pixel, so nothing spills outside on a
//   retina screen) and it is scaled by how much that surface reflects (`pw`): a black screen gives back less than a
//   button, a button that is lit itself hardly shows it.
const char* kLitSkSL = R"(
uniform float4 rc;
uniform float rad;
uniform float bw;
uniform float mode;
uniform float n;
uniform float pw;
uniform float px;
uniform float4 lr[8];  // lamp l t r b
uniform float4 lc[8];  // lamp colour, spread
// How much of the half circle in front of an edge one side of a lit button (a to b) fills, seen from the point p on
// that edge: (sin tb - sin ta) / 2, the angles taken from the edge's normal. This is the exact light a flat, evenly
// shining strip throws on a matte wall (Lambert's cosine law, summed over the strip): 1 when the strip fills the
// whole view, the cosine when it is small and off to one side, nothing when it is behind the edge.
float side(float2 p, float2 nrm, float2 a, float2 b) {
  float2 va = a - p, vb = b - p;
  float da = dot(nrm, va), db = dot(nrm, vb);
  if (da <= 0.0 && db <= 0.0) return 0.0;
  float sa = (nrm.x * va.y - nrm.y * va.x) / max(length(va), 0.0001);
  float sb = (nrm.x * vb.y - nrm.y * vb.x) / max(length(vb), 0.0001);
  if (da < 0.0 || db < 0.0) {  // the strip dips behind the edge: it ends at the horizon, where the sine is 1 or -1
    float2 x = va + (vb - va) * (da / (da - db));
    float sx = sign(nrm.x * x.y - nrm.y * x.x);
    if (da < 0.0) sa = sx; else sb = sx;
  }
  return 0.5 * abs(sb - sa);
}
half4 main(float2 p) {
  float2 c = (rc.xy + rc.zw) * 0.5;
  float2 h = (rc.zw - rc.xy) * 0.5;
  float2 q = abs(p - c) - h + rad;
  float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - rad;
  if (mode > 1.5) {
    if (d <= 0.0) return half4(0.0);
    float hh = 3.5;
    float e = hh * hh * hh / pow(d * d + hh * hh, 1.5);
    float t = clamp(d / 20.0, 0.0, 1.0);
    float win = (1.0 - t * t) * (1.0 - t * t);
    float a = clamp(pw * e * win, 0.0, 1.0);
    return half4(half3(lc[0].rgb * a), half(a));
  }
  // only the edge itself: one line of even width, sharp on both sides, with no fade into the face
  float ins = -d;
  float m = clamp(ins / px + 0.5, 0.0, 1.0) * clamp((bw - ins) / px + 0.5, 0.0, 1.0);
  if (m <= 0.0) return half4(0.0);
  float2 s = sign(p - c);
  float2 nrm = q.x > 0.0 && q.y > 0.0 ? normalize(q) * s : (q.x > q.y ? float2(s.x, 0.0) : float2(0.0, s.y));
  if (mode > 0.5) nrm = -nrm;  // a sunk-in box: the wall looks into the box
  const float cap = 4.0;       // how high a lit cap stands over the panel, points
  float3 acc = float3(0.0);
  float al = 0.0;
  for (int i = 0; i < 8; i++) {
    if (float(i) < n) {
      float4 L = lr[i];
      // the sides of the lamp that look at this point (none when the point is inside the lamp)
      float e = 0.0;
      if (p.x < L.x) e += side(p, nrm, float2(L.x, L.y), float2(L.x, L.w));
      if (p.x > L.z) e += side(p, nrm, float2(L.z, L.y), float2(L.z, L.w));
      if (p.y < L.y) e += side(p, nrm, float2(L.x, L.y), float2(L.z, L.y));
      if (p.y > L.w) e += side(p, nrm, float2(L.x, L.w), float2(L.z, L.w));
      // the cap is low: from further away it fills less of the view upwards (cap / distance), which with the
      // width above gives the inverse square law far away and an even light close by
      float dd = length(clamp(p, L.xy, L.zw) - p);
      float up = cap / sqrt(cap * cap + dd * dd);
      float t = clamp(dd / (lc[i].w * 2.6), 0.0, 1.0);
      float win = 1.0 - t * t * t * t;  // a soft end at the reach, where the light is under 3% anyway
      float a = pw * e * up * win * win;
      acc += lc[i].rgb * a;
      al += a;
    }
  }
  acc = clamp(acc * m, 0.0, 1.0);
  return half4(half3(acc), half(clamp(max(al * m, max(acc.r, max(acc.g, acc.b))), 0.0, 1.0)));
}
)";
SkRuntimeEffect* litEffect() {
  static sk_sp<SkRuntimeEffect> e = [] {
    auto r = SkRuntimeEffect::MakeForShader(SkString(kLitSkSL));
    if (!r.effect) std::fprintf(stderr, "lit shader: %s\n", r.errorText.c_str());
    return r.effect;
  }();
  return e.get();
}
float spreadOf(const SkRect& r) { return (6 + 0.3f * std::min(30.f, std::max(r.width(), r.height()))) * 1.3f; }
float reachOf(const SkRect& r) { return spreadOf(r) * 2.6f; }
float gapOf(const SkRect& a, const SkRect& b) {
  float dx = std::max({a.left() - b.right(), 0.f, b.left() - a.right()}), dy = std::max({a.top() - b.bottom(), 0.f, b.top() - a.bottom()});
  return std::sqrt(dx * dx + dy * dy);
}
// light stays in its room: the Mixer's lamps never shine on the tracks behind it
const View* roomOf(const View* v) {
  while (!v->lightRoom && v->parent()) v = v->parent();
  return v;
}

float distToRect(SkPoint p, const SkRect& r) {
  float dx = std::max({r.left() - p.x(), 0.f, p.x() - r.right()});
  float dy = std::max({r.top() - p.y(), 0.f, p.y() - r.bottom()});
  return std::sqrt(dx * dx + dy * dy);
}

uint32_t hash32(uint32_t x) {
  x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; x ^= x >> 16;
  return x;
}

// texture tiles, made once: 256 px drawn at 128 pt (sharp at 2x, the page's tiles are ~154-169 px at 1x)
sk_sp<SkImage> makeTile(Texture t) {
  const int N = 256;
  SkBitmap bm;
  bm.allocPixels(SkImageInfo::MakeN32Premul(N, N));
  // coarse value noise (paper fibres / blotches), wraps at the tile edge
  auto coarse = [&](int x, int y, int cell) {
    int gx = x / cell, gy = y / cell, n = N / cell;
    float fx = float(x % cell) / cell, fy = float(y % cell) / cell;
    auto v = [&](int i, int j) { return (hash32(uint32_t(((i + n) % n) * 7919 + ((j + n) % n) * 104729 + cell)) & 1023) / 1023.f; };
    float a = v(gx, gy), b = v(gx + 1, gy), c = v(gx, gy + 1), d = v(gx + 1, gy + 1);
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy;
  };
  for (int y = 0; y < N; ++y)
    for (int x = 0; x < N; ++x) {
      float h = (hash32(uint32_t(y * N + x) * 2654435761u + (t == Texture::Paper ? 17 : 3)) & 4095) / 4095.f;
      float v;  // -1 dark .. +1 light
      if (t == Texture::Grain) {
        v = (h - 0.5f) * 2;                      // fine grain, stronger dark half (TXR: darker darks)
        if (v < 0) v *= 1.5f; else v *= 0.69f;
      } else {
        v = (coarse(x, y, 32) - 0.5f) * 0.35f + (coarse(x, y, 8) - 0.5f) * 0.35f + (h - 0.5f) * 1.1f;
        if (v < 0) v *= 1.5f; else v *= 0.69f;
      }
      v = std::clamp(v, -1.f, 1.f);
      uint8_t a = (uint8_t)std::lround(std::fabs(v) * 90);
      uint8_t c = v > 0 ? a : 0;  // premultiplied white or black
      *bm.getAddr32(x, y) = SkPreMultiplyARGB(a, v > 0 ? 255 : 0, v > 0 ? 255 : 0, v > 0 ? 255 : 0);
      (void)c;
    }
  bm.setImmutable();
  return bm.asImage();
}

SkRRect inset(const SkRRect& rr, float d) {
  SkRRect o;
  rr.inset(d, d, &o);
  return o;
}

SkPaint solid(SkColor c) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(c);
  return p;
}

}  // namespace

// ================================================================================================== light engine

int LightEngine::addLamp(const Lamp& l) {
  int id = fNext++;
  fLamps[id] = l;
  relight(Lamp{l.at, l.color, 0, l.spread}, l);
  return id;
}

void LightEngine::removeLamp(int id) {
  auto it = fLamps.find(id);
  if (it == fLamps.end()) return;
  Lamp old = it->second;
  fLamps.erase(it);
  if (fWin.root()) relight(old, Lamp{old.at, old.color, 0, old.spread});
}

const Lamp* LightEngine::lamp(int id) const {
  auto it = fLamps.find(id);
  return it == fLamps.end() ? nullptr : &it->second;
}

void LightEngine::setPower(int id, float power) {
  auto it = fLamps.find(id);
  if (it == fLamps.end() || it->second.power == power) return;
  Lamp old = it->second;
  it->second.power = power;
  relight(old, it->second);
}

void LightEngine::move(int id, SkPoint at) {
  auto it = fLamps.find(id);
  if (it == fLamps.end() || it->second.at == at) return;
  Lamp old = it->second;
  it->second.at = at;
  relight(old, it->second);
}

void LightEngine::setColor(int id, SkColor c) {
  auto it = fLamps.find(id);
  if (it == fLamps.end() || it->second.color == c) return;
  Lamp old = it->second;
  it->second.color = c;
  relight(old, it->second);
}

// only receivers that were painted (on screen) and lie within reach of the lamp are redrawn, and only the part of
// them the lamp reaches
void LightEngine::relight(const Lamp& a, const Lamp& b) {
  lastRelit = 0;
  for (auto& [v, r] : fRecv) {
    SkRect part = SkRect::MakeEmpty();
    for (const Lamp* l : {&a, &b}) {
      if (l->power <= 0) continue;
      float R = l->reach();
      if (distToRect(l->at, r) > R) continue;
      SkRect lr = SkRect::MakeLTRB(l->at.x() - R, l->at.y() - R, l->at.x() + R, l->at.y() + R);
      if (lr.intersect(r)) part.join(lr);
    }
    if (part.isEmpty()) continue;
    part.offset(-r.x(), -r.y());
    v->invalidate(part);
    ++lastRelit;
  }
}

void LightEngine::band(SkCanvas* c, View* v, const SkRRect& rr, bool raised, float width, int skipLamp) {
  draw(c, v, rr, raised ? 0 : 1, width, 1.f, skipLamp);
}

void LightEngine::pool(SkCanvas* c, View* v, const SkRRect& rr, float strength) { draw(c, v, rr, 2, 0, strength); }

void LightEngine::draw(SkCanvas* c, View* v, const SkRRect& rr, int mode, float width, float strength, int skip) {
  const SkRect wr = v->winRect();
  const float ws = v->winScale();
  const SkRect rl = rr.rect(), rw = SkRect::MakeXYWH(wr.x() + rl.x() * ws, wr.y() + rl.y() * ws, rl.width() * ws, rl.height() * ws);
  // remember the receiver (union of what it lights) so a relight finds it
  auto it = fRecv.find(v);
  if (it == fRecv.end()) fRecv[v] = rw;
  else it->second.join(rw);
  // the up to 8 nearest lamps that reach it
  struct Near { float d; const Lamp* l; };
  Near near[64];
  int nn = 0;
  for (auto& [id, l] : fLamps) {
    if (l.power <= 0 || id == skip) continue;
    float d = distToRect(l.at, rw);
    if (d > l.reach() || nn == 64) continue;
    near[nn++] = {d, &l};
  }
  if (!nn) { ++lampsSkipped; return; }
  std::sort(near, near + nn, [](const Near& a, const Near& b) { return a.d < b.d; });
  nn = std::min(nn, 8);
  SkRuntimeEffect* fx = lightEffect();
  if (!fx) return;
  SkRuntimeShaderBuilder sb(sk_ref_sp(fx));
  const SkRect& r = rr.rect();
  sb.uniform("rc") = SkV4{r.left(), r.top(), r.right(), r.bottom()};
  sb.uniform("rad") = rr.getSimpleRadii().x();
  sb.uniform("bw") = width;
  sb.uniform("mode") = (float)mode;
  sb.uniform("n") = (float)nn;
  sb.uniform("str") = strength;
  SkV4 lp[8] = {}, lc[8] = {};
  for (int i = 0; i < nn; ++i) {
    const Lamp& l = *near[i].l;
    lp[i] = {(l.at.x() - wr.x()) / ws, (l.at.y() - wr.y()) / ws, l.spread, l.power};
    SkColor4f c4 = SkColor4f::FromColor(l.color);
    lc[i] = {c4.fR, c4.fG, c4.fB, 1};
  }
  sb.uniform("lp").set(lp, 8);
  sb.uniform("lc").set(lc, 8);
  SkPaint p;
  p.setShader(sb.makeShader());
  p.setBlendMode(SkBlendMode::kPlus);
  c->save();
  c->clipRRect(rr, true);
  c->drawRect(r.makeOutset(1, 1), p);
  c->restore();
  ++bandsDrawn;
}

// ---- the lamps of flat buttons

float LightEngine::power = LightEngine::kPower;

void LightEngine::forget(View* v) {
  fRecv.erase(v);
  auto it = fOwn.find(v);
  if (it == fOwn.end()) return;
  Own o = std::move(it->second);
  fOwn.erase(it);
  if (fWin.root()) relightAround(nullptr, o, SkRect::MakeEmpty());
}

void LightEngine::received(View* v) { fRecv[v] = v->winRect(); }

// what the lamps in `o` reach is drawn again. Works on rectangles kept from the last paint: it also runs while views are being freed.
// `redrawn` = the part of v (window points) that is being drawn right now, with the new lamps
void LightEngine::relightAround(View* v, const Own& o, const SkRect& redrawn) {
  lastRelit = 0;
  for (const Spec& s : o.s) {
    const SkRect w = s.r.makeOffset(o.at.x(), o.at.y());
    const float R = reachOf(s.r);
    if (v && Lit::kGlow > 0) {  // the glow's room; without a glow only what catches the light changes
      SkRect g = w.makeOutset(Lit::kHalo, Lit::kHalo);
      if (!redrawn.contains(g)) fWin.invalidateFrom(nullptr, g);
    }
    for (auto& [rv, r] : fRecv) {
      if (gapOf(w, r) > R) continue;
      SkRect part = w.makeOutset(R, R);
      if (!part.intersect(r) || (rv == v && redrawn.contains(part))) continue;
      fWin.invalidateFrom(nullptr, part);
      ++lastRelit;
    }
  }
}

void LightEngine::setSpecs(View* v, std::vector<Spec> s, const SkRect& redrawn) {
  const SkRect wr = v->winRect();
  const SkPoint at{wr.x(), wr.y()};
  auto it = fOwn.find(v);
  if (it == fOwn.end() && s.empty()) return;
  if (it != fOwn.end() && it->second.s == s && it->second.at == at) return;
  Own old = it != fOwn.end() ? std::move(it->second) : Own{{}, at};
  Own now{std::move(s), at};
  // only the lamps that changed
  Own gone{{}, old.at}, fresh{{}, at};
  const bool moved = old.at != at;
  for (const Spec& a : old.s) if (moved || std::find(now.s.begin(), now.s.end(), a) == now.s.end()) gone.s.push_back(a);
  for (const Spec& a : now.s) if (moved || std::find(old.s.begin(), old.s.end(), a) == old.s.end()) fresh.s.push_back(a);
  if (now.s.empty()) fOwn.erase(v);
  else fOwn[v] = std::move(now);
  relightAround(v, gone, redrawn);
  relightAround(v, fresh, redrawn);
}

void LightEngine::gather(View* v, std::vector<Spec>& out) const {
  if (fOwn.empty() || power <= 0) return;
  const View* room = roomOf(v);
  const SkRect wr = v->winRect(), me = wr;
  for (auto& [o, own] : fOwn) {
    SkRect vis = SkRect::MakeLTRB(-1e6f, -1e6f, 1e6f, 1e6f);
    bool shown = roomOf(o) == room;
    for (const View* p = o; p && shown; p = p->parent()) {
      if (p->hidden()) shown = false;
      if (p->clips && !vis.intersect(p->winRect())) shown = false;
    }
    if (!shown) continue;
    const SkRect ow = o->winRect();
    for (const Spec& s : own.s) {
      SkRect w = s.r.makeOffset(ow.x(), ow.y());
      if (!SkRect::Intersects(w, vis) || gapOf(w, me) > reachOf(s.r)) continue;
      out.push_back({w.makeOffset(-wr.x(), -wr.y()), s.color});
    }
  }
}

void Lit::ready() {
  Window* w = fV->window();
  if (!w) return;
  if (LightEngine::power <= 0) fOwn.clear();
  for (auto& s : fOwn) s.color = litColor(fX.th, s.color);  // the light has the colour of the button's face
  const SkRect wr = fV->winRect();
  w->materials().light.setSpecs(fV, fOwn, fC->getLocalClipBounds().makeOffset(wr.x(), wr.y()));
}

namespace {
// The same light is drawn again and again (every row has the same R beside the same buttons), so it is kept as a small
// picture: the first time a light is seen it is drawn by the shader, from the second time on it is one small image.
// A size that changes every frame (a channel being widened) is therefore never turned into pictures.
struct LitTile {
  sk_sp<SkImage> img;
  int seen = 0;
};
std::unordered_map<std::string, LitTile>& litTiles() {
  static std::unordered_map<std::string, LitTile> t;
  return t;
}

// draws the light `u` (rc at 0,0) over `area` (local points, relative to rc's corner) with rc's corner at `at`
struct LitUniforms {
  float w = 0, h = 0, rad = 0, bw = 0, mode = 0, n = 0, pw = 0, px = 1;
  SkV4 lr[8] = {}, lc[8] = {};
};
void drawLight(SkCanvas* c, SkPoint at, const SkRect& area, LitUniforms& u) {
  const SkMatrix m = c->getTotalMatrix();
  const float k = m.getScaleX();
  // corner on a quarter of a device pixel, so the pictures can be reused while rows move
  SkPoint d = m.mapPoint(at);
  u.px = k > 0 ? 1 / k : 1;
  const float qx = std::round(d.x() * 4) / 4, qy = std::round(d.y() * 4) / 4;
  const float ox = std::floor(qx), oy = std::floor(qy);
  for (auto& v : u.lr) { v.x = std::round(v.x * 16) / 16; v.y = std::round(v.y * 16) / 16; v.z = std::round(v.z * 16) / 16; v.w = std::round(v.w * 16) / 16; }
  auto shader = [&] {
    SkRuntimeShaderBuilder sb(sk_ref_sp(litEffect()));
    sb.uniform("rc") = SkV4{0, 0, u.w, u.h};
    sb.uniform("rad") = u.rad;
    sb.uniform("bw") = u.bw;
    sb.uniform("mode") = u.mode;
    sb.uniform("n") = u.n;
    sb.uniform("pw") = u.pw;
    sb.uniform("px") = u.px;
    sb.uniform("lr").set(u.lr, 8);
    sb.uniform("lc").set(u.lc, 8);
    SkPaint p;
    p.setShader(sb.makeShader());
    return p;
  };
  auto direct = [&](SkCanvas* cc, float x, float y) {
    cc->save();
    cc->setMatrix(SkMatrix::Translate(x, y).preScale(k, k));
    cc->drawRect(area, shader());
    cc->restore();
  };
  if (!m.isScaleTranslate() || k <= 0 || m.getScaleY() != k) {
    c->save();
    c->translate(at.x(), at.y());
    c->drawRect(area, shader());
    c->restore();
    return;
  }
  const float head[8] = {k, qx - ox, qy - oy, area.left(), area.top(), area.right(), area.bottom(), 0};
  std::string key(reinterpret_cast<const char*>(head), sizeof head);
  key.append(reinterpret_cast<const char*>(&u), sizeof u);
  auto& tiles = litTiles();
  static size_t bytes = 0;
  if (tiles.size() > 600 || bytes > (16u << 20)) { tiles.clear(); bytes = 0; }  // at most 16 MB of small pictures
  LitTile& t = tiles[key];
  const float px = std::floor(area.left() * k), py = std::floor(area.top() * k);
  if (!t.img && ++t.seen > 1) {
    const int w = (int)std::ceil(area.right() * k - px) + 2, h = (int)std::ceil(area.bottom() * k - py) + 2;
    if (auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(w, h, c->imageInfo().refColorSpace()))) {
      s->getCanvas()->clear(SK_ColorTRANSPARENT);
      direct(s->getCanvas(), qx - ox - px, qy - oy - py);
      t.img = s->makeImageSnapshot();
      bytes += size_t(w) * h * 4;
    }
  }
  if (!t.img) { direct(c, qx, qy); return; }
  c->save();
  c->resetMatrix();
  c->drawImage(t.img, ox + px, oy + py);
  c->restore();
}
}  // namespace

void Lit::halo(const SkRect& area, float strength) {
  if (kGlow <= 0 || LightEngine::power <= 0 || !litEffect()) return;  // no glow around a lit button (kGlow, materials.h)
  for (const auto& s : fOwn) {
    const SkRect g = s.r.makeOutset(kHalo, kHalo);
    SkRect in = g;
    if (!in.intersect(area) || fC->quickReject(in)) continue;
    LitUniforms u;
    SkColor4f k = SkColor4f::FromColor(s.color);
    u.w = s.r.width();
    u.h = s.r.height();
    u.rad = 3;
    u.mode = 2;
    u.n = 1;
    u.pw = LightEngine::power * kGlow * strength;
    u.lc[0] = {k.fR, k.fG, k.fB, 1};
    fC->save();
    fC->clipRect(in);
    drawLight(fC, {s.r.left(), s.r.top()}, SkRect::MakeLTRB(-kHalo, -kHalo, u.w + kHalo, u.h + kHalo), u);
    fC->restore();
  }
}

void Lit::draw(const SkRect& r, float radius, int mode, float reflects) {
  Window* w = fV->window();
  if (!w || LightEngine::power <= 0) return;
  LightEngine& L = w->materials().light;
  if (!fGathered) {
    fGathered = true;
    L.received(fV);
    L.gather(fV, fNear);
  }
  if (fNear.empty() || r.isEmpty() || fC->quickReject(r)) return;
  struct Near { float d; const LightEngine::Spec* s; };
  Near near[32];
  int n = 0;
  for (const auto& s : fNear) {
    if (n == 32) break;
    if (r.contains(s.r.centerX(), s.r.centerY())) continue;  // its own lamp lights no edge of itself
    float d = gapOf(s.r, r);
    if (d < reachOf(s.r)) near[n++] = {d, &s};
  }
  if (!n || !litEffect()) return;
  std::sort(near, near + n, [](const Near& a, const Near& b) { return a.d < b.d; });
  n = std::min(n, 8);
  LitUniforms u;
  u.w = r.width();
  u.h = r.height();
  u.rad = radius;
  u.bw = kEdge;
  u.mode = (float)mode;
  u.n = (float)n;
  u.pw = LightEngine::power * kCast * reflects;
  for (int i = 0; i < n; ++i) {
    const auto& s = *near[i].s;
    u.lr[i] = {s.r.left() - r.left(), s.r.top() - r.top(), s.r.right() - r.left(), s.r.bottom() - r.top()};
    SkColor4f k = SkColor4f::FromColor(mix(s.color, SK_ColorWHITE, 0.86f));
    u.lc[i] = {k.fR, k.fG, k.fB, spreadOf(s.r)};
  }
  drawLight(fC, {r.left(), r.top()}, SkRect::MakeWH(u.w, u.h), u);
  ++L.bandsDrawn;
}

void Lit::edge(const SkRect& r, float radius, bool on) { draw(r, radius, 0, on ? kOnFace : 1); }
void Lit::screen(const SkRect& r, float radius) { draw(r, radius, 1, kScreen); }

int Lit::stale = 0;
int Lit::dark = 0;
bool Lit::darkKeep = false;
std::vector<std::string> Lit::darkLog;

void Lit::button(const SkRect& r, Face f) {
  // a button drawn off must not have been named a lamp: its glow would stay on the panel after it is switched off
  if (!f.on)
    for (const auto& s : fOwn)
      if (s.r.contains(r.centerX(), r.centerY()) && r.contains(s.r.centerX(), s.r.centerY())) ++stale;
  if (f.on && !f.dim && LightEngine::power > 0 && !fC->quickReject(r)) {  // and a button drawn on must have been named one: else it is lit and lights nothing beside it
    bool named = false;
    for (const auto& s : fOwn) named = named || (s.r.contains(r.centerX(), r.centerY()) && r.contains(s.r.centerX(), s.r.centerY()));
    if (!named) {
      ++dark;
      if (darkKeep && darkLog.size() < 400) darkLog.push_back(fV->describe() + " @ " + std::to_string((int)r.left()) + "," + std::to_string((int)r.top()));
    }
  }
  f.lamp = f.on && LightEngine::power > 0;
  flatFace(fC, fDress ? *fDress : fX.th, r, f);
  draw(r, f.radius < 0 ? fX.th.radius + 1 : f.radius, 0, f.on ? kOnFace : 1);
  if (fDress && f.on) {  // a lit button on a track of nearly its own colour: a white line shows that it is on (a blue Solo on a blue track)
    SkPaint e = solid(fDress->ink);
    e.setStyle(SkPaint::kStroke_Style);
    e.setStrokeWidth(1.5f);
    e.setAntiAlias(true);
    const float q = f.radius < 0 ? fX.th.radius + 1 : f.radius;
    fC->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.75f, 0.75f), q, q), e);
  }
}

// ================================================================================================== textures, wells

bool texturesOn = true;

void drawTexture(SkCanvas* c, const SkRRect& rr, Texture t, float amount) {
  if (!texturesOn || flatLook()) return;  // the flat look has no grain and no paper: a surface is one grey
  static sk_sp<SkImage> tiles[2] = {makeTile(Texture::Grain), makeTile(Texture::Paper)};
  const sk_sp<SkImage>& img = tiles[t == Texture::Paper ? 1 : 0];
  SkMatrix lm = SkMatrix::Scale(t == Texture::Paper ? 0.62f : 0.66f, t == Texture::Paper ? 0.62f : 0.66f);
  SkPaint p;
  p.setShader(img->makeShader(SkTileMode::kRepeat, SkTileMode::kRepeat, SkSamplingOptions(SkFilterMode::kLinear), &lm));
  p.setAlphaf(std::clamp(amount, 0.f, 1.f));
  p.setAntiAlias(true);
  c->drawRRect(rr, p);
}

void drawWell(SkCanvas* c, const Theme& th, const SkRRect& rr, SkColor fillC) {
  const SkRect r = rr.rect();
  if (th.flat) {  // the flat look: sunk is one grey step darker, no walls, no cast shadow, no lit lip
    c->drawRRect(rr, solid(th.well));
    return;
  }
  c->drawRRect(rr, solid(fillC));
  c->save();
  c->clipRRect(rr, true);
  // crisp dark top wall + short soft cast shadow
  SkPoint pts[2] = {{0, r.top()}, {0, r.top() + 7}};
  const bool paper = th.light && SkColorGetG(fillC) > 128;  // a light well: softer walls
  SkColor cs[3] = {SkColorSetARGB(paper ? 45 : 150, 0, 0, 0), SkColorSetARGB(paper ? 14 : 40, 0, 0, 0), SK_ColorTRANSPARENT};
  float pos[3] = {0, 0.25f, 1};
  SkPaint sh;
  sh.setShader(SkGradientShader::MakeLinear(pts, cs, pos, 3, SkTileMode::kClamp));
  c->drawRect(SkRect::MakeLTRB(r.left(), r.top(), r.right(), r.top() + 7), sh);
  // side walls, faint
  SkPoint ps[2] = {{r.left(), 0}, {r.left() + 4, 0}};
  SkColor ss[2] = {SkColorSetARGB(paper ? 18 : 60, 0, 0, 0), SK_ColorTRANSPARENT};
  sh.setShader(SkGradientShader::MakeLinear(ps, ss, nullptr, 2, SkTileMode::kClamp));
  c->drawRect(SkRect::MakeLTRB(r.left(), r.top(), r.left() + 4, r.bottom()), sh);
  SkPoint pr[2] = {{r.right(), 0}, {r.right() - 4, 0}};
  sh.setShader(SkGradientShader::MakeLinear(pr, ss, nullptr, 2, SkTileMode::kClamp));
  c->drawRect(SkRect::MakeLTRB(r.right() - 4, r.top(), r.right(), r.bottom()), sh);
  c->restore();
  // lit bottom lip just outside the well
  SkPaint lip = solid(th.light ? SkColorSetARGB(150, 255, 255, 255) : SkColorSetARGB(22, 255, 255, 255));
  lip.setStyle(SkPaint::kStroke_Style);
  lip.setStrokeWidth(1);
  c->save();
  c->clipRect(SkRect::MakeLTRB(r.left(), r.centerY(), r.right(), r.bottom() + 2));
  c->drawRRect(rr.makeOffset(0, 0.5f), lip);
  c->restore();
}

// ================================================================================================== meters

double MixerRate::hz = 0;
bool MixerRate::due(Window* w, double t, double last) {
  if (t == last) return false;  // it moved in this frame already
  if (hz <= 0) return true;     // every frame
  if (t > last && t - last < 1 / hz - 0.002) return false;
  return hz > 60 || !w || w->beat(t);
}

double MeterView::rate = 30;
bool MeterView::settling = false;
float MeterView::fall = 0;
int MeterView::maxGhosts = 6;
bool MeterView::holdPeaks = true;

MeterView::MeterView(Kind k, float w, float h) : fKind(k) {
  width(w).height(h);
  outset = 0;
  if (k == Sign || k == Cut) bare = true;
}

void MeterView::setLevel(float l, float r) {
  // a sign moves in whole points of its length (a Cut in 32 steps), so one that does the same as before redraws nothing
  if (fKind == Sign || fKind == Cut) {
    const float steps = fKind == Cut ? 32 : std::max(8.f, std::round(bounds().width()));
    l = std::round(std::clamp(l, 0.f, 1.f) * steps) / steps;
  }
  fPend[0] = std::clamp(l, 0.f, 1.f);
  fPend[1] = r < 0 ? fPend[0] : std::clamp(r, 0.f, 1.f);
  fHasPend = true;
  if (window()) take(now());
}

void MeterView::setAverage(float l, float r) {
  fAvgPend[0] = std::clamp(l, 0.f, 1.f);
  fAvgPend[1] = r < 0 ? fAvgPend[0] : std::clamp(r, 0.f, 1.f);
}

void MeterView::setColumn(SkColor colour, float lead, float zero) {
  if (colour == fColumn && lead == fLead && zero == fZero) return;
  fColumn = colour;
  fLead = lead;
  fZero = zero;
  invalidate();
}

void MeterView::setScope(const std::vector<SkPoint>& lr) {
  if (!fClouds.empty() && !lr.empty() && lr == fClouds.front()) return;  // the same picture again: nothing to draw
  if (lr.empty() && fClouds.empty() && !fHasPend) return;
  fPendScope = lr;
  fHasPend = true;
  if (window()) take(now());
}

// the gate: slots on one grid of the frame clock, so every meter of the window changes in the same frames, 30 a second.
// The Mixer's go as often as MixerRate says: with every frame of the screen, or that long after they last moved (an
// interval and not a grid: a grid as fast as the screen would miss a frame whenever the frame's time falls just short).
void MeterView::take(double t) {
  if (!fHasPend) return;
  Window* w = window();
  double per, next;  // how many of these steps make a second (for what falls); when to look again
  if (mixer) {
    const double hz = MixerRate::hz;
    auto later = [&](double last) {
      if (hz <= 0) return t + 1e-4;  // the next frame
      const double at = last + 1 / hz - 0.002;
      return at > t ? at : hz <= 60 && w ? w->nextBeat() : t + 1e-4;
    };
    if (!MixerRate::due(w, t, fLast)) {
      fWaking = true;
      wakeAt(later(fLast));
      return;
    }
    per = 1 / std::clamp(t - fLast, 1 / 1000.0, hz > 0 ? 2 / hz : 1 / 30.0);
    fLast = t;
    next = later(t);
  } else {
    if (w && !w->beat(t)) {  // between two beats: at the next one, with everything else that moves
      fWaking = true;
      wakeAt(w->nextBeat());
      return;
    }
    const double rate = rateNow(), slot = std::floor(t * rate);
    next = (slot + 1) / rate + 1e-6;
    if (slot == fLast) {
      fWaking = true;
      wakeAt(next);
      return;
    }
    fLast = slot;
    per = rate;
  }
  fHasPend = false;
  bool changed = false, falling = false;
  double again = -1;  // no new level needed, but something still moves later: when
  for (int ch = 0; ch < 2; ++ch) {
    float s = fPend[ch];
    if (fall > 0 && s < fShown[ch] && fKind != Scope) {  // falls back slowly, also after the last level came
      s = std::max(s, fShown[ch] - float(fall / per));
      if (s > fPend[ch]) falling = true;
    }
    float pk = fPeak[ch];
    if (s >= pk) { pk = s; fPeakT[ch] = t; }
    else if (t - fPeakT[ch] > kPeakHold) pk = std::max(s, pk - float(1.5 / per));
    if (fKind == Reduction || fKind == Sign || fKind == Cut) pk = s;  // no peak line
    // the line comes down by itself: when the sound stops no more levels come, and it used to stay there for good
    if (pk > s) again = again < 0 ? fPeakT[ch] + kPeakHold : std::min(again, fPeakT[ch] + kPeakHold);
    if (s != fShown[ch] || pk != fPeak[ch]) changed = true;
    fShown[ch] = s;
    fPeak[ch] = pk;
    if (fTint == Column) {  // the average never stands above the level it is drawn over
      const float a = std::min(fAvgPend[ch], s);
      if (std::fabs(a - fAvg[ch]) > 0.002f || (a <= 0) != (fAvg[ch] <= 0)) { fAvg[ch] = a; changed = true; }
    }
  }
  if (fTint == Column) {  // the range of the last seconds: the loudest moment of each quarter second
    const double q = std::floor(t * 4);
    const float lv = std::max(fShown[0], fShown[1]);
    if (q != fSpanAt) {
      fSpanAt = q;
      for (int i = kSpan - 1; i > 0; --i) fSpan[i] = fSpan[i - 1];
      fSpan[0] = lv;
      fSpanN = std::min(kSpan, fSpanN + 1);
    } else fSpan[0] = std::max(fSpan[0], lv);
    float lo = 1, hi = 0;
    for (int i = 0; i < fSpanN; ++i) { lo = std::min(lo, fSpan[i]); hi = std::max(hi, fSpan[i]); }
    if (hi <= 0.004f) { lo = 1; hi = 0; fSpanN = 0; }  // silence: no line, and the next sound starts a new one
    if (std::fabs(lo - fLo) > 0.004f || std::fabs(hi - fHi) > 0.004f) { fLo = lo; fHi = hi; changed = changed || fLead > 0; }
  }
  if (fKind == Scope) {
    const bool sound = !fPendScope.empty();
    fClouds.push_front(std::move(fPendScope));
    fPendScope.clear();
    const size_t keep = 1 + (size_t)std::clamp(ghosts, 0, maxGhosts);
    if (fClouds.size() > keep) fClouds.resize(keep);
    changed = true;
    if (!sound) {  // silence: the ghosts move on until the last one is gone
      if (std::all_of(fClouds.begin(), fClouds.end(), [](auto& q) { return q.empty(); })) fClouds.clear();
      else falling = true;
    }
  }
  // (wakeAt keeps the earlier of two times, so a level that comes while a line stands is not kept waiting)
  if (falling || again >= 0) { fHasPend = true; fWaking = true; wakeAt(falling ? next : std::max(next, again + 1e-3)); }
  if (changed) invalidate();
}

void MeterView::wake(double t) {
  fWaking = false;
  take(t);
}

void MeterView::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  if (fKind == Scope && (folded || ownGround)) {  // the pan box is drawn by the strip
  } else if (fKind == Scope) {
    c->drawRect(b, solid(mix(x.th.display, SK_ColorBLACK, 0.6f)));
    SkPaint ax = solid(withAlpha(x.th.line, 0.5f));
    ax.setStrokeWidth(1);
    c->drawLine(b.centerX(), b.top() + 3, b.centerX(), b.bottom() - 3, ax);
    c->drawLine(b.left() + 3, b.centerY(), b.right() - 3, b.centerY(), ax);
  } else if (fBar <= 0 && !bare) {  // a fader design draws its own wells around its groove
    c->drawRect(b, solid(mix(x.th.display, SK_ColorBLACK, 0.55f)));
  }
  if (const float pk = std::max(fPeak[0], fPeak[1]); arrow && holdPeaks && pk > 0.01f) {
    // its middle on a whole pixel, so both slopes are the same at every place
    const float k = pixelScale(), y = std::round((b.bottom() - pk * b.height()) * k) / k, x1 = b.left() - kArrowGap;
    SkPathBuilder p;
    p.moveTo(x1, y);
    p.lineTo(x1 - kArrowW, y - kArrowH / 2);
    p.lineTo(x1 - kArrowW, y + kArrowH / 2);
    p.close();
    c->drawPath(p.detach(), solid(withAlpha(x.th.ink, 0.85f)));
  }
  if (Window* w = window()) w->materials().meters.submit(this, c);
}

void MeterView::setOwn(SkColor colour) {
  if (fTint == Own && fColumn == colour) return;
  fTint = Own;
  fColumn = colour;
  arrow = false;
  bare = true;
  invalidate();
}

void MeterView::setLook(float bar, float segOn, float segGap, int tint) {
  if (bar == fBar && segOn == fSegOn && segGap == fSegGap && tint == fTint) return;
  fBar = bar;
  fSegOn = segOn;
  fSegGap = segGap;
  fTint = tint;
  invalidate();
}

void MeterView::column(const Theme& th, const SkRect& b, std::vector<SkRect>& rs, std::vector<SkColor>& top, std::vector<SkColor>& bot,
                       std::vector<size_t>* lines) const {
  const float left = b.left() + fLead, H = b.height();
  const float bw = std::min(fBar > 0 ? fBar : (b.right() - left - 1) / 2, (b.right() - left) / 2), gap = b.right() - left - 2 * bw;
  const float zero = fZero;  // 0 dB: what stands above it is drawn white
  const SkColor over = 0xffffffff;
  auto yAt = [&](float v) { return b.bottom() - v * H; };
  auto put = [&](float x0, float x1, float a, float z, SkColor k) {
    if (z <= a) return;
    rs.push_back(SkRect::MakeLTRB(x0, yAt(z), x1, yAt(a)));
    top.push_back(k);
    bot.push_back(k);
  };
  for (int ch = 0; ch < 2; ++ch) {
    const float x0 = left + ch * (bw + gap), x1 = x0 + bw, lv = fShown[ch], av = fAvg[ch];
    if (fSegOn > 0) {  // in steps, as lamps: a step is lit when the level reaches its middle; amber from -6 dB, red from 0
      const float step = fSegOn + fSegGap, amber = zero * 0.7079f;
      for (float y = 0; y + fSegOn <= H + 0.5f && (y + fSegOn / 2) / H <= lv; y += step) {
        const float at = (y + fSegOn / 2) / H, y1 = b.bottom() - y;
        const SkColor k0 = at > zero ? th.meter[3] : at > amber ? th.meter[2] : fColumn, k = at <= av ? k0 : withAlpha(k0, 0.45f);
        auto brick = [&](float in, float cut) { rs.push_back(SkRect::MakeLTRB(x0 + in, y1 - fSegOn + cut, x1 - in, y1 - cut)); top.push_back(k); bot.push_back(k); };
        if (!roundSteps) brick(0, 0);
        else {
          brick(1, 0);
          rs.push_back(SkRect::MakeLTRB(x0, y1 - fSegOn + 1, x0 + 1, y1 - 1)); top.push_back(k); bot.push_back(k);
          rs.push_back(SkRect::MakeLTRB(x1 - 1, y1 - fSegOn + 1, x1, y1 - 1)); top.push_back(k); bot.push_back(k);
        }
      }
      continue;
    }
    put(x0, x1, std::min(av, zero), std::min(lv, zero), withAlpha(fColumn, 0.34f));  // the peak, light, over the average
    put(x0, x1, std::max(av, zero), lv, withAlpha(over, 0.34f));
    put(x0, x1, 0, std::min(av, zero), fColumn);                                      // the average, solid
    put(x0, x1, zero, av, over);
    if (holdPeaks && fPeak[ch] > 0.01f) {
      const float y = yAt(fPeak[ch]);
      if (lines) lines->push_back(rs.size());
      rs.push_back(SkRect::MakeLTRB(x0, y, x1, std::min(b.bottom(), y + 1.5f)));
      top.push_back(fPeak[ch] > zero + 0.004f ? th.meter[3] : withAlpha(over, 0.85f));  // red once it went over 0 dB
      bot.push_back(top.back());
    }
  }
  if (fLead >= 2 && fHi > fLo) put(b.left(), b.left() + 2, fLo, fHi, withAlpha(mix(fColumn, over, 0.65f), 0.6f));
}

void MeterView::quads(const Theme& th, std::vector<SkRect>& rs, std::vector<SkColor>& top,
                      std::vector<SkColor>& bot, std::vector<size_t>* lines) const {
  const SkRect b = bounds();
  if (fKind == Scope) {
    const float s = std::min(b.width(), b.height()) / 2 - 2, sx = fillBox ? b.width() / 2 - 2 : s, sy = fillBox ? b.height() / 2 - 2 : s, cx = b.centerX(), cy = b.centerY(), d = 1.3f;
    const SkColor one = dots == Dots::Accent ? withAlpha(th.accent, 0.6f) : 0xffe8ecf4;
    // older pictures are fainter and thinner: the whole trail costs about three pictures
    for (size_t age = fClouds.size(); age-- > 0;) {
     const float fade = std::pow(0.68f, (float)age);
     const size_t step = age < 2 ? 1 : age < 4 ? 2 : 4;
     auto faded = [&](SkColor k) { return age ? SkColorSetA(k, (U8CPU)std::lround(SkColorGetA(k) * fade)) : k; };
     for (size_t i = age % step; i < fClouds[age].size(); i += step) {
      const SkPoint& p = fClouds[age][i];
      if (folded) {
        const float hw = b.width() / 2 - 2, px = cx + std::clamp(p.x(), -1.f, 1.f) * hw, py = b.bottom() - 2 - std::min(1.f, std::fabs(p.y())) * (b.height() - 4);
        rs.push_back(SkRect::MakeLTRB(px - d / 2, py - d / 2, px + d / 2, py + d / 2));
        top.push_back(faded(std::signbit(p.y()) ? 0xccff4d6d : withAlpha(th.accent, 0.8f)));
        bot.push_back(top.back());
        continue;
      }
      const float a = std::max(std::fabs(p.x()), std::fabs(p.y())) / 1.25f;
      const SkColor col = marksPhase && std::fabs(p.x()) > std::fabs(p.y()) ? 0xccff4d6d : dots == Dots::Heat ? HistoryView::heatColor(std::pow(std::min(1.f, a), 0.7f)) : one;
      float px = cx + std::clamp(p.x(), -1.f, 1.f) * sx, py = cy - std::clamp(p.y(), -1.f, 1.f) * sy;
      rs.push_back(SkRect::MakeLTRB(px - d / 2, py - d / 2, px + d / 2, py + d / 2));
      top.push_back(faded(col));
      bot.push_back(top.back());
     }
    }
    return;
  }
  if (fKind == Reduction) {
    if (fShown[0] <= 0.004f) return;
    rs.push_back(across ? SkRect::MakeLTRB(b.right() - fShown[0] * b.width(), b.top(), b.right(), b.bottom()) : SkRect::MakeLTRB(b.left(), b.top(), b.right(), b.top() + fShown[0] * b.height()));
    top.push_back(th.flat ? 0xfff79f3f : 0xffffb45a);  // one even colour in the flat look
    bot.push_back(th.flat ? 0xfff79f3f : 0xfff08a24);
    return;
  }
  if (fKind == Sign) {
    if (fShown[0] <= 0) return;
    rs.push_back(SkRect::MakeLTRB(b.left(), b.top(), b.left() + fShown[0] * b.width(), b.bottom()));
    top.push_back(fColumn);
    bot.push_back(fColumn);
    return;
  }
  if (fKind == Cut) {
    const float y = b.bottom() - fZero * b.height(), k = fShown[0];
    if (k > 0 && y - 1 > b.top()) {
      rs.push_back(SkRect::MakeLTRB(b.left(), b.top(), b.right(), y - 1));
      top.push_back(withAlpha(fColumn, (th.flat ? 0.35f : 0.15f) * k));
      bot.push_back(withAlpha(fColumn, (th.flat ? 0.35f : 0.6f) * k));
    }
    rs.push_back(SkRect::MakeLTRB(b.left(), y - 1, b.right(), y + 0.5f));
    top.push_back(withAlpha(fColumn, 0.3f + 0.7f * k));
    bot.push_back(top.back());
    return;
  }
  if (across && fTint == Column) {  // drawn standing, then laid down
    const size_t n = rs.size();
    const SkRect stand = SkRect::MakeXYWH(0, 0, b.height(), b.width());
    column(th, stand, rs, top, bot, lines);
    for (size_t i = n; i < rs.size(); ++i) {
      const SkRect q = rs[i];
      rs[i] = SkRect::MakeLTRB(b.left() + stand.bottom() - q.bottom(), b.top() + q.left(), b.left() + stand.bottom() - q.top(), b.top() + q.right());
    }
    return;
  }
  if (fTint == Column) { column(th, b, rs, top, bot, lines); return; }
  const SkColor g0 = th.meter[0], g1 = th.meter[1], y1 = th.meter[2], r1 = th.meter[3];
  const int chs = fKind == StereoBar ? 2 : 1;
  const float bw = fBar > 0 && chs == 2 ? std::min(fBar, b.width() / 2) : (b.width() - (chs == 2 ? 1 : 0)) / chs;
  const float gap = chs == 2 ? b.width() - 2 * bw : 0;
  for (int ch = 0; ch < chs; ++ch) {
    float x0 = b.left() + ch * (bw + gap), x1 = x0 + bw;
    float lv = fShown[ch], H = b.height();
    auto yAt = [&](float v) { return b.bottom() - v * H; };
    const float s1 = fTint == Own ? 45.f / 54 : .7f, s2 = fTint == Own ? 51.f / 54 : .9f;  // the headers' scale is 54 dB high
    struct Seg { float a, z; SkColor ca, cz; } segs[3] = {{0, s1, g0, g1}, {s1, s2, g1, y1}, {s2, 1, y1, r1}};
    if (fSegOn > 0 || fTint != Gradient) {  // a fader design of its own: segments or stepped / whole-bar colours
      auto colAt = [&](float v) {
        if (fTint == Steps || fTint == Own) return v > s2 ? r1 : v > s1 ? y1 : fTint == Own ? fColumn : g1;
        for (auto& s : segs) if (v <= s.z) return mix(s.cz, s.ca, (v - s.a) / (s.z - s.a));
        return r1;
      };
      auto put = [&](float a, float z, SkColor k) {
        rs.push_back(SkRect::MakeLTRB(x0, yAt(z), x1, yAt(a)));
        top.push_back(k);
        bot.push_back(k);
      };
      if (fSegOn > 0) {
        const float step = fSegOn + fSegGap;
        for (float y = 0; y < lv * H; y += step) {
          const float a = y / H, z = std::min((y + fSegOn) / H, lv);
          put(a, z, colAt(fTint == Whole ? lv : (a + z) / 2));
        }
      } else if (fTint == Whole) {
        if (lv > 0) put(0, lv, colAt(lv));
      } else {
        for (auto& s : segs) if (lv > s.a) put(s.a, std::min(lv, s.z), colAt((s.a + s.z) / 2));
      }
    } else for (auto& s : segs) {
      if (lv <= s.a) break;
      float z = std::min(lv, s.z);
      SkColor cz = mix(s.cz, s.ca, (z - s.a) / (s.z - s.a));
      rs.push_back(SkRect::MakeLTRB(x0, yAt(z), x1, yAt(s.a)));
      top.push_back(cz);
      bot.push_back(s.ca);
    }
    if (fTint == Own) {
      const float pk = std::max(fPeak[0], fPeak[1]);
      if (ch == 1 && holdPeaks && pk > 0.01f) {  // one line over both
        if (lines) lines->push_back(rs.size());
        rs.push_back(SkRect::MakeLTRB(b.left(), yAt(pk), b.right(), std::min(b.bottom(), yAt(pk) + 1.25f)));
        top.push_back(withAlpha(SK_ColorWHITE, 0.9f));
        bot.push_back(top.back());
      }
    } else if (holdPeaks && !arrow && fPeak[ch] > 0.01f) {
      float y = yAt(fPeak[ch]);
      if (lines) lines->push_back(rs.size());
      SkColor pc = fPeak[ch] > 0.98f ? r1 : withAlpha(th.ink, 0.85f);
      rs.push_back(SkRect::MakeLTRB(x0, y, x1, std::min(b.bottom(), y + 1.25f)));
      top.push_back(pc);
      bot.push_back(pc);
    }
    if (fOver) {
      if (lines) lines->push_back(rs.size());
      rs.push_back(SkRect::MakeLTRB(ch ? x0 - gap : x0, b.top(), x1, b.top() + kOverH));  // over the gap too: one mark
      top.push_back(r1);
      bot.push_back(r1);
    }
  }
}

void MeterPass::submit(MeterView* m, SkCanvas* c) { fQ.push_back({m, c->getLocalToDevice(), c->getDeviceClipBounds()}); }

void MeterPass::flush(SkCanvas* c, const Theme& th) {
  if (fQ.empty()) return;
  fPos.clear();
  fCol.clear();
  std::vector<SkRect> rs;
  std::vector<SkColor> top, bot;
  int quads = 0;
  for (const Item& it : fQ) {
    rs.clear(); top.clear(); bot.clear();
    fLines.clear();
    it.m->quads(th, rs, top, bot, &fLines);
    const bool even = it.m->evenSides();
    const SkMatrix m = it.mat.asM33();
    const SkRect clip = SkRect::Make(it.clip);
    for (size_t i = 0, ln = 0; i < rs.size(); ++i) {
      SkRect d = m.mapRect(rs[i]);
      const float dw = d.width(), dh = d.height();
      // whole device pixels: crisp bars without antialiasing
      d = SkRect::MakeLTRB(std::round(d.left()), std::round(d.top()), std::round(d.right()), std::round(d.bottom()));
      // both edges rounded each for itself make equal things one pixel different, depending on where they stand: a line's
      // thickness and the width of a pair's two bars are rounded as a size
      const bool line = ln < fLines.size() && fLines[ln] == i;
      if (line) ++ln;
      if (it.m->across ? even : line) d.fBottom = d.fTop + std::max(1.f, std::floor(dh + 0.01f));
      if (it.m->across ? line : even) d.fRight = d.fLeft + std::max(1.f, std::floor(dw + 0.01f));
      if (d.height() < 1 && rs[i].height() > 0) d.fBottom = d.fTop + 1;
      if (d.width() < 1) d.fRight = d.fLeft + 1;
      SkRect k = d;
      if (!k.intersect(clip)) continue;
      // colours follow the clipped top/bottom
      auto at = [&](float y) { return mix(bot[i], top[i], (y - d.top()) / std::max(1.f, d.height())); };
      SkColor ct = at(k.top()), cb = at(k.bottom());
      SkPoint q[6] = {{k.left(), k.top()}, {k.right(), k.top()}, {k.right(), k.bottom()},
                      {k.left(), k.top()}, {k.right(), k.bottom()}, {k.left(), k.bottom()}};
      SkColor qc[6] = {ct, ct, cb, ct, cb, cb};
      fPos.insert(fPos.end(), q, q + 6);
      fCol.insert(fCol.end(), qc, qc + 6);
      ++quads;
    }
  }
  lastMeters = (int)fQ.size();
  lastQuads = quads;
  fQ.clear();
  if (!quads) return;
  auto v = SkVertices::MakeCopy(SkVertices::kTriangles_VertexMode, (int)fPos.size(), fPos.data(), nullptr, fCol.data());
  c->save();
  c->resetMatrix();
  SkPaint p;
  c->drawVertices(v, SkBlendMode::kDst, p);  // kDst = the vertex colours (no shader)
  c->restore();
  ++draws;
  totalQuads += quads;
}

// ================================================================================================== history (task NPF)

double HistoryView::fps = 60;

SkColor HistoryView::heatColor(float v) {
  static constexpr struct { float at; SkColor c; } kHeat[] = {{0, 0xff1b2a6b}, {0.22f, 0xff2f6bff}, {0.45f, 0xff25d0c8},
                                                             {0.65f, 0xffffd23f}, {0.85f, 0xffff8a1f}, {1, 0xffff5f46}};
  v = std::clamp(v, 0.f, 1.f);
  int i = 1;
  while (i < 5 && v > kHeat[i].at) ++i;
  return mix(kHeat[i].c, kHeat[i - 1].c, (v - kHeat[i - 1].at) / (kHeat[i].at - kHeat[i - 1].at));
}

const char* HistoryView::kindName(Kind k) { return k == Wave ? "Wave" : k == Field ? "Stereo field" : "Spectrogram"; }

HistoryView::HistoryView(Kind k, float w, float h) : fKind(k) {
  width(w).height(h);
  outset = 0;
}

void HistoryView::setKind(Kind k) {
  if (k == fKind) return;
  fKind = k;
  clear();
}

void HistoryView::setColors(PicScheme s, SkColor track, int waveStyle) {
  if (s == fScheme && track == fTrack && waveStyle == fWaveStyle) return;
  fScheme = s;
  fTrack = track;
  fWaveStyle = waveStyle;
  fSurf.reset();  // drawn again from the ring, in the new colours
  invalidate();
}

void HistoryView::setMarks(bool hits, bool clips, bool centre) {
  if (hits == fHits && clips == fClips && centre == fCentre) return;
  fHits = hits;
  fClips = clips;
  fCentre = centre;
  fSurf.reset();
  invalidate();
}

void HistoryView::clear() {
  fRing.clear();
  fCount = fDrawn = 0;
  fPos = 0;
  fSurf.reset();
  invalidate();
}

namespace {
// meters' dB scale: -54 dB .. 0 dB -> 0..1
float histLevel(float v) {
  float db = v > 1e-5f ? 20 * std::log10(v) : -90;
  return std::clamp((db + 54) / 54, 0.f, 1.f);
}
}  // namespace

void HistoryView::push(float l, float r, const std::vector<int8_t>& sc, uint8_t mark) {
  Col col{};
  col.mark = mark;
  const float pk = std::max(l, r);
  const size_t frames = sc.size() / 2;
  if (fKind == Wave) {
    col.a = linear ? std::clamp(l, 0.f, 1.f) * 0.94f : histLevel(l);
    col.b = linear ? std::clamp(r, 0.f, 1.f) * 0.94f : histLevel(r);
    col.c = std::clamp(pk, 0.f, 1.f);
    if (fScheme == PicScheme::Tri || fScheme == PicScheme::Bass) picSpectrum(sc, pk, col.band);
  } else if (fKind == Field) {
    // where the sound sits (balance -1 left .. +1 right) and how wide it is (0 mono .. 1 opposite phase)
    double sl = 0, sr = 0, sm = 0, ss = 0;
    for (size_t f = 0; f < frames; ++f) {
      double L = sc[2 * f] / 127.0, R = sc[2 * f + 1] / 127.0;
      sl += L * L; sr += R * R; sm += (L + R) * (L + R); ss += (L - R) * (L - R);
    }
    if (frames) {
      col.a = float((sr - sl) / (sl + sr + 1e-9));
      col.b = float(std::sqrt(ss / (sm + ss + 1e-9)));
    } else {
      col.a = (r - l) / (r + l + 1e-6f);
      col.b = 0.3f;
    }
    col.c = histLevel(pk);
  } else {
    // 64 pitches, spaced like the ear hears them; a column keeps some of the one before it, so a short look at the
    // sound (5 ms) does not make the picture sparkle
    float f[kPicFine];
    picFine(sc, pk, f);
    const Col* before = fCount && !fRing.empty() ? &fRing[(fCount - 1) % fRing.size()] : nullptr;
    for (int i = 0; i < kPicFine; ++i) {
      const float v = before ? std::max(f[i] * 0.65f + before->fine[i] / 255.f * 0.35f, f[i] * 0.9f) : f[i];
      col.fine[i] = (uint8_t)std::lround(std::clamp(v, 0.f, 1.f) * 255);
    }
  }
  const size_t N = std::max<size_t>(8, (size_t)std::ceil(bounds().width()) + 4);
  if (fRing.size() != N) { fRing.assign(N, Col{}); fCount = fDrawn = 0; fPos = 0; fSurf.reset(); }
  fRing[fCount % N] = col;
  ++fCount;
  const double t = window() ? now() : 0;
  if (fRateT0 < 0) { fRateT0 = t; fRateN0 = fCount; }
  else if (t - fRateT0 >= 0.5) {  // the column rate the scroll follows (the engine's meter lines a second)
    double inst = double(fCount - fRateN0) / (t - fRateT0);
    if (t - fRateT0 < 2) fRate = std::clamp(0.7 * fRate + 0.3 * inst, 5.0, 240.0);
    fRateT0 = t;
    fRateN0 = fCount;
  }
  fLastPush = t;
  if (fCount == 1) fPos = 1;
  if (!fTicking && window()) { fTicking = true; fLastTick = t; animate(); }
}

bool HistoryView::tick(double t) {
  // the scroll moves only on the frames that redraw it (at most `fps` a second), so a partial frame equals a full one
  const bool turn = mixer ? MixerRate::due(window(), t, fLastInval) : !(t - fLastInval < 1.0 / fps - 0.002 || !window()->beat(t));
  if (t - fLastPush <= 0.6 && !turn) return true;
  const double dt = fLastTick < 0 ? 0 : std::clamp(t - fLastTick, 0.0, 0.1);
  fLastTick = t;
  const double newest = (double)fCount, target = newest - 1.5;  // 1.5 columns behind: jitter never shows a hole
  if (t - fLastPush > 0.6) {  // nothing new (stopped): settle on the newest column and stop asking for frames
    fPos = newest;
    fTicking = false;
    invalidate();
    return false;
  }
  fPos += fRate * dt;
  fPos += (target - fPos) * std::min(1.0, dt * 3);
  if (target - fPos > 6) fPos = target;
  fPos = std::min(fPos, newest);
  fLastInval = t;
  invalidate();
  return true;
}

void HistoryView::drawCol(SkCanvas* rc, const Col& col, float x0, float w, float h, const Theme& th) const {
  SkPaint p;
  p.setAntiAlias(false);
  if (fKind == Wave) {
    const float mid = std::round(h / 2);
    // task WLP: the web's Beat / Bars lines under the wave, Clip marks over it; Heat off = white
    if ((col.mark & kBar) && showBar) {
      p.setColor(SkColorSetARGB(60, 255, 255, 255));
      rc->drawRect(SkRect::MakeLTRB(x0, 0, x0 + 1, h), p);
    } else if ((col.mark & (kBar | kBeat)) && showBeat) {
      p.setColor(SkColorSetARGB(24, 255, 255, 255));
      rc->drawRect(SkRect::MakeLTRB(x0, 0, x0 + 1, h), p);
    }
    const int step = std::min(15, (int)(std::pow(col.c, heatPow) * 16));
    const SkColor ink = fScheme != PicScheme::Default ? picColor(fScheme, (step + 0.5f) / 16, fTrack, picThree(col.band)) : heat ? heatColor((step + 0.5f) / 16) : 0xffe8ecf4;
    const float y0 = mid - col.a * (mid - 1), y1 = mid + col.b * (h - mid - 1);
    if (fWaveStyle != 1) {
      p.setColor(fWaveStyle == 2 ? withAlpha(ink, 0.35f) : ink);
      if (col.a > 0) rc->drawRect(SkRect::MakeLTRB(x0, y0, x0 + w, mid), p);
      if (col.b > 0) rc->drawRect(SkRect::MakeLTRB(x0, mid, x0 + w, y1), p);
    }
    if (fWaveStyle) {
      p.setColor(ink);
      const float t = std::max(1.f, std::round(h / 40));
      if (col.a > 0) rc->drawRect(SkRect::MakeLTRB(x0, y0, x0 + w, std::min(mid, y0 + t)), p);
      if (col.b > 0) rc->drawRect(SkRect::MakeLTRB(x0, std::max(mid, y1 - t), x0 + w, y1), p);
    }
    if (fCentre) {
      p.setColor(SkColorSetARGB(col.c > 0 ? 70 : 40, 255, 255, 255));
      rc->drawRect(SkRect::MakeLTRB(x0, mid, x0 + w, mid + 1), p);
    }
    if (fHits && (col.mark & kHit)) {
      p.setColor(SkColorSetARGB(110, 255, 255, 255));
      rc->drawRect(SkRect::MakeLTRB(x0, 0, x0 + 1, h), p);
    }
    if (fClips && (col.mark & (kClipL | kClipR))) {  // left is up, right is down
      const float d = std::max(3.f, std::round(h / 14));
      p.setColor(0xffff4d6d);
      if (col.mark & kClipL) rc->drawRect(SkRect::MakeLTRB(x0, 0, x0 + w, d), p);
      if (col.mark & kClipR) rc->drawRect(SkRect::MakeLTRB(x0, h - d, x0 + w, h), p);
    }
    if ((col.mark & kClip) && showClip) {
      p.setColor(0xffff2d55);
      rc->drawRect(SkRect::MakeLTRB(x0, 0, x0 + std::max(w, 2.f), 4), p);
    }
  } else if (fKind == Field) {
    if (col.c <= 0) return;
    const float cy = h / 2 + col.a * h * 0.45f, half = (0.05f + col.b * 0.9f) * h / 2;
    p.setColor(withAlpha(fScheme == PicScheme::Default ? th.accent : picColor(fScheme, col.c, fTrack, {}), 0.25f + 0.75f * col.c));
    rc->drawRect(SkRect::MakeLTRB(x0, std::max(0.f, cy - half), x0 + w, std::min(h, cy + half)), p);
    p.setColor(withAlpha(th.ink, 0.35f + 0.65f * col.c));
    rc->drawRect(SkRect::MakeLTRB(x0, cy - 0.5f, x0 + w, cy + 0.5f), p);
  } else {
    // one strip of triangles from the bottom to the top: each pitch has its colour in the middle of its row and the
    // colours run into each other between two rows, so the picture has no blocks at any height
    auto colour = [&](int r) {
      const float v = col.fine[r] / 255.f, pos = r / (kPicFine - 1.f);
      SkColor k = v < 0.5f ? mix(th.accent, 0xff102a5a, v * 2) : v < 0.85f ? mix(0xfff2c94c, th.accent, (v - 0.5f) / 0.35f)
                                                                         : mix(0xffffffff, 0xfff2c94c, (v - 0.85f) / 0.15f);  // dark blue -> accent -> yellow -> white
      if (fScheme != PicScheme::Default) k = picPosColor(fScheme, pos, v, fTrack);
      return v < 0.14f ? mix(k, fBg, std::max(0.f, (v - 0.02f) / 0.12f)) : k;  // the quietest runs into the ground
    };
    SkPoint pos[2 * (kPicFine + 2)];
    SkColor cols[2 * (kPicFine + 2)];
    int n = 0;
    auto put = [&](float y, SkColor k) { pos[n] = {x0, y}; cols[n++] = k; pos[n] = {x0 + w, y}; cols[n++] = k; };
    put(h, colour(0));
    for (int r = 0; r < kPicFine; ++r) put(h - (r + 0.5f) * h / kPicFine, colour(r));
    put(0, colour(kPicFine - 1));
    rc->drawVertices(SkVertices::MakeCopy(SkVertices::kTriangleStrip_VertexMode, n, pos, nullptr, cols), SkBlendMode::kDst, p);
  }
}

void HistoryView::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const Theme& th = x.th;
  const SkColor bg = mix(th.display, SK_ColorBLACK, 0.6f);
  c->drawRect(b, solid(bg));
  ++frames;
  if (fRing.empty()) {
    SkPaint ax = solid(withAlpha(th.line, 0.5f));
    c->drawLine(b.left() + 2, b.centerY(), b.right() - 2, b.centerY(), ax);
    return;
  }
  const size_t N = fRing.size();
  const float k = std::max(0.25f, c->getLocalToDeviceAs3x3().getScaleX());
  const int pxW = (int)std::ceil(N * k), pxH = std::max(1, (int)std::ceil(b.height() * k));
  if (!fSurf || fScale != k || fBg != bg || fSurf->height() != pxH || fSurf->width() != pxW) {
    SkImageInfo ii = SkImageInfo::MakeN32Premul(pxW, pxH);
    fSurf = c->makeSurface(ii);
    if (!fSurf) fSurf = SkSurfaces::Raster(ii);
    if (!fSurf) return;
    fSurf->getCanvas()->clear(bg);
    fScale = k;
    fBg = bg;
    fDrawn = fCount > N ? fCount - N : 0;
  }
  if (fDrawn + N < fCount) fDrawn = fCount - N;
  SkCanvas* rc = fSurf->getCanvas();
  SkPaint clr = solid(bg);
  clr.setBlendMode(SkBlendMode::kSrc);
  for (; fDrawn < fCount; ++fDrawn) {  // only the new columns are drawn
    size_t s = fDrawn % N;
    float x0 = std::round(s * k), x1 = std::round((s + 1) * k);
    rc->drawRect(SkRect::MakeLTRB(x0, 0, x1, (float)pxH), clr);
    drawCol(rc, fRing[s], x0, x1 - x0, (float)pxH, th);
    ++columnsDrawn;
  }
  sk_sp<SkImage> img = fSurf->makeImageSnapshot();
  const double blk = std::floor(fPos / (double)N) * (double)N;
  const float x0 = b.right() - float(fPos - blk);
  c->save();
  c->clipRect(b);
  const SkSamplingOptions smp(SkFilterMode::kLinear);
  const SkRect src = SkRect::MakeWH((float)pxW, (float)pxH);
  c->drawImageRect(img, src, SkRect::MakeXYWH(x0, b.top(), (float)N, b.height()), smp, nullptr, SkCanvas::kStrict_SrcRectConstraint);
  if (x0 > b.left()) c->drawImageRect(img, src, SkRect::MakeXYWH(x0 - (float)N, b.top(), (float)N, b.height()), smp, nullptr, SkCanvas::kStrict_SrcRectConstraint);
  c->restore();
}

// ================================================================================================== per window

void Materials::addBackdrop(View* v, float reach) {
  for (auto& b : backdrops)
    if (b.v == v) { b.reach = reach; return; }
  backdrops.push_back({v, reach});
}

void Materials::forget(View* v) {
  light.forget(v);
  backdrops.erase(std::remove_if(backdrops.begin(), backdrops.end(), [v](const Backdrop& b) { return b.v == v; }),
                  backdrops.end());
}

// ================================================================================================== views

LitButton::LitButton(std::string text, std::function<void()> onClick, SkColor lampColor)
    : Button(std::move(text), std::move(onClick)), fLampColor(lampColor) {
  outset = 4;
  glows = false;
  fLabel->colorFn = [this](const Theme& t) {
    if (!enabled()) return t.dis;
    if (!fOn) return t.btnInk;
    return t.flat ? inkOn(fLampColor) : SK_ColorWHITE;  // the whole face is the lamp's colour there: dark writing on a light one
  };
}

LitButton::~LitButton() {
  if (window() && fLamp) window()->materials().light.removeLamp(fLamp);
}

void LitButton::placeLamp() {
  Window* w = window();
  if (!w) return;
  SkRect r = winRect();
  SkPoint at{r.centerX(), r.centerY()};
  if (!fLamp) {
    Lamp l;
    l.at = at;
    l.color = fLampColor;
    l.power = fGlow.at(now());
    l.spread = 30;
    fLamp = w->materials().light.addLamp(l);
  } else {
    w->materials().light.move(fLamp, at);
  }
}

void LitButton::setLit(bool on) {
  setOn(on);
  fTarget = on ? 1.f : 0.f;
  fStart = true;  // the fade starts at the next frame (the window's clock stands still while idle)
  animate();
}

bool LitButton::tick(double t) {
  if (fStart) { fGlow.start(fGlow.at(t), fTarget, t, 0.15); fStart = false; }
  if (window() && fLamp) window()->materials().light.setPower(fLamp, fGlow.at(t));
  invalidate();
  return fGlow.running(t);
}

void LitButton::paint(SkCanvas* c, const Ctx& x) {
  placeLamp();
  Lit lit(this, c, x);  // a lamp of the light engine like every button that is on, so the plain buttons beside it catch its light
  if (fOn && enabled()) lit.lamp(bounds(), fLampColor);
  lit.ready();
  if (x.th.flat) {  // the flat look: a solid face in the lamp's colour, no shadow, no run of colours, no glow inside
    flatFace(c, x.th, bounds(), {fOn, hovered() && enabled(), fPressed && hovered(), !enabled(), fOn, fLampColor});
    lit.edge(bounds(), x.th.radius + 1, fOn);
    return;
  }
  const SkRRect rr = SkRRect::MakeRectXY(bounds(), x.th.radius, x.th.radius);
  // thrown shadow (no blur: a soft offset shape)
  c->drawRRect(rr.makeOffset(0, 1.5f), solid(SkColorSetARGB(70, 0, 0, 0)));
  float g = fGlow.at(x.now);
  const bool plain = !fOn || fLampColor == x.th.onTop;  // Button draws it, with the light that falls on it
  if (fOn && fLampColor != x.th.onTop) {  // latched: the face takes the lamp's colour (Rec red, Play green...)
    SkPaint f;
    f.setAntiAlias(true);
    SkPoint pts[2] = {{0, 0}, {0, bounds().height()}};
    SkColor cs[2] = {mix(fLampColor, SK_ColorWHITE, 0.85f), mix(fLampColor, SK_ColorBLACK, 0.7f)};
    f.setShader(SkGradientShader::MakeLinear(pts, cs, nullptr, 2, SkTileMode::kClamp));
    c->drawRRect(rr, f);
    SkPaint e = solid(mix(fLampColor, SK_ColorBLACK, 0.35f));
    e.setStyle(SkPaint::kStroke_Style);
    e.setStrokeWidth(1);
    c->drawRRect(inset(rr, 0.5f), e);
  } else {
    Button::paint(c, x);
  }
  if (g > 0.01f) {  // the lamp's own glow inside the face
    SkPaint p;
    SkColor cs[2] = {withAlpha(fLampColor, 0.45f * g), withAlpha(fLampColor, 0)};
    p.setShader(SkGradientShader::MakeRadial({bounds().centerX(), bounds().centerY()}, bounds().width() * 0.6f, cs,
                                             nullptr, 2, SkTileMode::kClamp));
    p.setBlendMode(SkBlendMode::kPlus);
    c->save();
    c->clipRRect(rr, true);
    c->drawRect(bounds(), p);
    c->restore();
  }
  if (!plain) lit.edge(bounds(), x.th.radius, true);  // lit by the other lamps (its own lights no edge of itself)
}

void MatPanel::paint(SkCanvas* c, const Ctx& x) {
  const SkRRect rr = SkRRect::MakeRectXY(bounds(), fRadius, fRadius);
  SkColor base = fTex == Texture::Paper ? (x.th.light ? x.th.panel : SkColorSetRGB(6, 7, 9)) : x.th.panel;
  c->drawRRect(rr, solid(base));
  drawTexture(c, rr, fTex, texAmount);
  if (takesLight && window()) window()->materials().light.pool(c, this, rr, fTex == Texture::Paper ? 0.07f : 0.12f);
  SkPaint e = solid(x.th.line);
  e.setStyle(SkPaint::kStroke_Style);
  e.setStrokeWidth(1);
  c->drawRRect(inset(rr, 0.5f), e);
}

// ---- glass

Glass::Glass(float radius, float blur) : fRadius(radius), fBlur(blur) { outset = blur * 4; }

Glass::~Glass() {
  if (window()) window()->materials().forget(this);
}

void Glass::paint(SkCanvas* c, const Ctx& x) {
  Window* w = window();
  if (!w) return;
  w->materials().addBackdrop(this, fBlur * 4);
  w->materials().meters.flush(c, x.th);  // meters under the glass are drawn first, so they blur too
  const SkRRect rr = SkRRect::MakeRectXY(bounds(), fRadius, fRadius);
  // drop shadow: two soft offset shapes (no blur filter)
  c->drawRRect(rr.makeOffset(0, 3), solid(SkColorSetARGB(40, 0, 0, 0)));
  c->drawRRect(rr.makeOffset(0, 1), solid(SkColorSetARGB(50, 0, 0, 0)));
  c->save();
  c->clipRRect(rr, true);
  auto blur = SkImageFilters::Blur(fBlur, fBlur, SkTileMode::kClamp, nullptr);
  SkRect b = bounds();
  c->saveLayer(SkCanvas::SaveLayerRec(&b, nullptr, blur.get(), 0));
  c->restore();
  c->drawRect(b, solid(withAlpha(x.th.glass, tint)));
  drawTexture(c, rr, Texture::Grain, 0.18f);
  // lit top edge, fading down the sides (the glass edge)
  SkPaint edge;
  edge.setAntiAlias(true);
  edge.setStyle(SkPaint::kStroke_Style);
  edge.setStrokeWidth(1);
  SkPoint pts[2] = {{0, b.top()}, {0, b.bottom()}};
  SkColor cs[3] = {SkColorSetARGB(70, 255, 255, 255), SkColorSetARGB(12, 255, 255, 255), SkColorSetARGB(25, 0, 0, 0)};
  edge.setShader(SkGradientShader::MakeLinear(pts, cs, nullptr, 3, SkTileMode::kClamp));
  c->drawRRect(inset(rr, 0.5f), edge);
  c->restore();
}

bool Glass::pointer(const PointerEvent& e, SkPoint p) {
  if (!draggable || e.button != 0) return false;
  if (e.kind == PointerEvent::Down) { fDrag = true; fGrab = p; return true; }
  if (e.kind == PointerEvent::Move && fDrag) {
    SkPoint d = p - fGrab;
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(node(), YGEdgeLeft, frame().x() + d.x());
    YGNodeStyleSetPosition(node(), YGEdgeTop, frame().y() + d.y());
    relayout();
    return true;
  }
  if (e.kind == PointerEvent::Up && fDrag) { fDrag = false; return true; }
  return false;
}

// ---- a row of dials (flat: it draws nothing)

DialRow::DialRow() {
  row().alignItems(1).gap(6).padding(8, 10);
  outset = 2;
}

Dial* DialRow::addDial(const std::string& name, SkColor color, float size) { return addDialIn(this, name, color, size); }

Dial* DialRow::addDialIn(View* into, const std::string& name, SkColor color, float size) {
  Dial* d = into->add<Dial>(name, size);
  d->color = color;
  fDials.push_back({d, color});
  return d;
}

SkColor DialRow::colorOf(const Dial* d) const {
  for (auto& [k, c] : fDials)
    if (k == d) return c;
  return 0;
}

void MeterWell::paint(SkCanvas* c, const Ctx& x) {
  const SkRRect rr = SkRRect::MakeRectXY(bounds(), 3, 3);
  drawWell(c, x.th, rr, mix(x.th.display, SK_ColorBLACK, 0.5f));
  if (window()) window()->materials().light.band(c, this, rr, false, 1.0f);
}

}  // namespace fn::ui
