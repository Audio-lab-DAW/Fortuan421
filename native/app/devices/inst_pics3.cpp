// Fortuan Native: the own pictures of Emit, Vector Grain, Vector FM and Orbit (see inst_pics.h), drawn after the web app's.
// Their particles come from the instrument's own code (inst_sound.h), a moment into a held C3.
#include <cstdlib>

#include "devices/inst_pics_kit.h"
#include "devices/inst_sound.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkImage.h"
#include "json.h"

namespace fn::dev {
using namespace pic;
using fm::Value;

namespace {
std::function<std::vector<float>(const std::string&, double&)> gAudio;
constexpr float kTwin = 26;  // the show / hide button covers this much of the picture's top right corner
constexpr double kPi = 3.14159265358979;

SkColor hsl(float h, float s, float l) {
  const float v = l + s * std::min(l, 1 - l);
  const float hsv[3] = {std::fmod(h, 360.f), v > 0 ? 2 * (1 - l / v) : 0, v};
  return SkHSVToColor(hsv);
}
SkPaint add(SkPaint p) { p.setBlendMode(SkBlendMode::kPlus); return p; }
bool on(const V& v, const char* k, bool dflt = false) { const std::string t = v.text(k, dflt ? "1" : "0"); return t == "1" || t == "true"; }
std::string json(const DeviceState& s, const char* k) {
  std::string o;
  auto it = s.nest.find(k);
  if (it != s.nest.end() && it->second.isArr()) fm::json::write(o, it->second);
  return o;
}

// ================================================================================================= Emit: the spectrum and two emitters
constexpr SkColor kEm[2] = {0xffff9a3c, 0xffff5fa2};
struct EmitBox {
  float W, H;
  explicit EmitBox(SkSize z) : W(z.width() - kTwin - 2), H(z.height()) {}
  SkRect rect(const V& v, int k) const {
    const std::string n = std::to_string(k + 1);
    const double w = clampd(v(("rw" + n).c_str(), .1), .005, 1), h = clampd(v(("rh" + n).c_str(), .3), .005, 1);
    const double x = clampd(v(("rx" + n).c_str(), k ? .7 : .1), 0, 1 - w), y = clampd(v(("ry" + n).c_str(), .35), 0, 1 - h);
    return SkRect::MakeXYWH((float)x * W, H - (float)(y + h) * H, (float)w * W, (float)h * H);
  }
  double screen(double deg) const { return std::atan2(-std::sin(deg * kPi / 180) * 2 * H, std::cos(deg * kPi / 180) * W); }  // an engine angle as drawn
  SkPoint tip(const SkRect& r, double deg, float len = 36) const {
    const double a = screen(deg);
    return {r.centerX() + (float)std::cos(a) * len, r.centerY() + (float)std::sin(a) * len};
  }
};
void fft(std::vector<float>& re, std::vector<float>& im, const std::vector<SkPoint>& turn) {
  const size_t n = re.size();
  for (size_t i = 1, j = 0; i < n; ++i) {
    size_t b = n >> 1;
    for (; j & b; b >>= 1) j ^= b;
    j ^= b;
    if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
  }
  for (size_t len = 2; len <= n; len <<= 1)
    for (size_t k = 0; k < len / 2; ++k) {
      const float c = turn[k * (n / len)].x(), s = turn[k * (n / len)].y();
      for (size_t i = k; i < n; i += len) {
        const size_t j = i + len / 2;
        const float x = re[j] * c - im[j] * s, y = re[j] * s + im[j] * c;
        re[j] = re[i] - x; im[j] = im[i] - y;
        re[i] += x; im[i] += y;
      }
    }
}
struct Spectrum { sk_sp<SkImage> img; float a = .9f; };
// the sample left to right, 40 Hz to 16 kHz bottom to top; worked out once per sample
const Spectrum& spectrum(const std::string& id) {
  return memo<Spectrum>("spec|" + id, [&] {
    Spectrum o;
    double sr = 32000;
    const std::vector<float> x = id.empty() || id[0] == '@' ? sound::builtInSample(id, sr) : gAudio ? gAudio(id, sr) : std::vector<float>();
    if (x.empty()) return o;
    constexpr int W = 320, H = 96, N = 2048;
    std::vector<float> re(N), im(N), mag(W * H), bell(N);
    std::vector<SkPoint> turn(N / 2);
    for (int i = 0; i < N; ++i) bell[i] = (float)(.5 - .5 * std::cos(2 * kPi * i / N));
    for (int i = 0; i < N / 2; ++i) turn[i] = {(float)std::cos(2 * kPi * i / N), (float)-std::sin(2 * kPi * i / N)};
    float mx = 1e-9f;
    auto edge = [&](int r) { return 40 * std::pow(400., r / (double)H) * N / sr; };
    for (int c = 0; c < W; ++c) {
      const long at = std::lround((c + .5) / W * x.size() - N / 2);
      for (int i = 0; i < N; ++i) {
        const long j = at + i;
        re[i] = j >= 0 && j < (long)x.size() ? x[j] * bell[i] : 0;
        im[i] = 0;
      }
      fft(re, im, turn);
      for (int r = 0; r < H; ++r) {
        const double a = edge(r), b = std::max(a + 1, edge(r + 1));
        float m = 0;
        for (int k = (int)a; k < b && k < N / 2; ++k) m = std::max(m, re[k] * re[k] + im[k] * im[k]);
        mag[r * W + c] = m;
        mx = std::max(mx, m);
      }
    }
    static const float S[5][4] = {{0, 5, 6, 10}, {.3f, 18, 24, 84}, {.6f, 52, 96, 220}, {.82f, 76, 201, 240}, {1, 235, 250, 255}};
    SkBitmap bm;
    bm.allocPixels(SkImageInfo::MakeN32(W, H, kOpaque_SkAlphaType));
    double sum = 0;
    for (int r = 0; r < H; ++r) for (int c = 0; c < W; ++c) {
      const float v = (float)clampd((10 * std::log10(mag[r * W + c] / mx + 1e-12) + 72) / 72, 0, 1);
      sum += v;
      int k = 1;
      while (k < 4 && v > S[k][0]) ++k;
      const float f = (v - S[k - 1][0]) / (S[k][0] - S[k - 1][0]);
      auto q = [&](int i) { return (U8CPU)(S[k - 1][i] + (S[k][i] - S[k - 1][i]) * f); };
      *bm.getAddr32(c, H - 1 - r) = SkPreMultiplyColor(SkColorSetRGB(q(1), q(2), q(3)));
    }
    bm.setImmutable();
    o.img = bm.asImage();
    o.a = (float)clampd(.3 / (sum / (W * H) + .01), .4, .9);  // a sound that fills the picture is darker, so the particles stay visible
    return o;
  });
}
bool emitterOn(const V& v, int k) { return on(v, k ? "on2" : "on1", !k); }
void emitDots(SkCanvas* c, const EmitBox& G, const std::vector<sound::Dot>& dots, float loud) {
  c->save();
  c->clipRect(SkRect::MakeWH(G.W, G.H));
  for (auto& d : dots) {
    const float x = d.x * G.W, y = G.H - d.y * G.H, al = std::min(1.f, d.a) * loud;
    if (al <= .01f) continue;
    c->drawCircle(x, y, 6, add(fill(withAlpha(d.slot ? 0xffff5fa2 : 0xffffaa50, al * .22f))));
    c->drawCircle(x, y, 2, add(fill(withAlpha(0xffffecd6, al * .95f))));
  }
  c->restore();
}
// while a note sounds the particles run: the engine's own movement, a frame's time further each time
struct Running {
  std::string key, parts;
  std::shared_ptr<sound::Swarm> swarm;
  double t = 0;
};
const sound::Swarm& running(const PicArgs& a, const std::string& parts, const std::function<std::shared_ptr<sound::Swarm>()>& make) {
  auto r = std::static_pointer_cast<Running>(a.heard->kept);
  const std::string key = keyOf(a.s);
  const auto* n = a.heard->last();
  const bool first = n && a.heard->notes.size() == 1 && r && r->t < n->t;  // it had fallen silent: the particles start anew
  if (!r || r->parts != parts || first) {
    r = std::make_shared<Running>();
    r->parts = parts;
    r->key = key;
    r->swarm = make();
    r->swarm->step(.03);
    a.heard->kept = r;
  } else {
    if (r->key != key) { r->key = key; r->swarm->set(a.s.v, a.s.s); }
    r->swarm->step(clampd(a.heard->now - r->t, 0, .1));
  }
  r->t = a.heard->now;
  return *r->swarm;
}
// how loud it is, for the ones that fade out as a whole
float swell(const PicArgs& a, double r) {
  float l = 0;
  for (const auto& n : a.heard->notes) l = std::max(l, n.held() ? 1.f : (float)clampd(1 - (a.heard->age(n) - a.heard->dur(n)) / std::max(.05, r), 0, 1));
  return l;
}
double cloudTail(const DeviceDef& d, const DeviceState& s) { return clampd(V{d, s}("rel", .5) + .1, .25, 6); }
double emitTail(const DeviceDef& d, const DeviceState& s) { return clampd(V{d, s}("life1", 1.5), .3, 4); }

void emitPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  EmitBox G(z);
  c->drawRect(SkRect::MakeWH(z.width(), z.height()), fill(0xff05060a));
  const Spectrum& S = spectrum(v.text("buf", "@choir"));
  if (S.img) {
    SkPaint p;
    p.setAlphaf(S.a);
    c->drawImageRect(S.img, SkRect::MakeWH(G.W, G.H), SkSamplingOptions(SkFilterMode::kLinear), &p);
  }
  for (int f : {100, 1000, 10000}) {
    const float y = G.H - (float)(std::log(f / 40.) / std::log(400.)) * G.H;
    hline(c, y, 0, G.W, stroke(white(.07f), 1));
    text(c, a, f >= 1000 ? std::to_string(f / 1000) + "k" : std::to_string(f), 4, y - 3, white(.32f), 8);
  }
  for (int k = 1; k >= 0; --k) {
    if (!emitterOn(v, k)) continue;
    const std::string n = std::to_string(k + 1);
    const SkColor col = kEm[k];
    const SkRect R = G.rect(v, k);
    const double ang = v(("ang" + n).c_str(), 0), wid = v(("wid" + n).c_str(), 30);
    const SkPoint m{R.centerX(), R.centerY()};
    c->drawRect(R, fill(withAlpha(col, .13f)));
    c->drawRect(R.makeInset(.5f, .5f), stroke(col, 1.5f));
    for (int back = 0; back <= (on(v, ("bip" + n).c_str()) ? 180 : 0); back += 180) {
      if (wid >= 359) c->drawCircle(m, 25, fill(withAlpha(col, .18f)));
      else if (wid > 1) {
        SkPathBuilder p;
        p.moveTo(m);
        const int N = std::max(2, (int)std::lround(wid / 12));
        for (int i = 0; i <= N; ++i) p.lineTo(G.tip(R, ang + back - wid / 2 + wid * i / N, 25));
        c->drawPath(p.close().detach(), fill(withAlpha(col, .23f)));
      }
      c->drawLine(m, G.tip(R, ang + back), stroke(withAlpha(col, back ? .53f : 1), 1.5f));
    }
    c->drawCircle(m, 2.5f, fill(col));
    text(c, a, n, R.left() + 3, R.top() + 10, col, 9, 0, true);
  }
  if (!a.under) emitDots(c, G, memo<std::vector<sound::Dot>>(keyOf(a.s), [&] { return sound::emit(a.s.v, a.s.s); }), 1);
  text(c, a, "drag an emitter, its corner or its white dot · click beside it to hear it", 6, z.height() - 6, white(.4f), 8.5f);
}
void emitMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const auto& S = running(a, "", [&] { return sound::emitSwarm(a.s.v, a.s.s); });
  emitDots(c, EmitBox(z), S.dots, swell(a, emitTail(a.d, a.s)));
}
void emitHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  EmitBox G(z);
  for (int k = 0; k < 2; ++k) {
    if (!emitterOn(v, k)) continue;
    const std::string n = std::to_string(k + 1);
    const SkRect R = G.rect(v, k);
    const double ang = v(("ang" + n).c_str(), 0);
    const SkPoint t = G.tip(R, ang);
    auto dir = handle("ang" + n, t.x(), t.y(), SK_ColorWHITE, fmt("Direction %.0f°", ang), {"ang" + n}, [G, R, n](DeviceState& s, SkPoint p, SkPoint) {
      double a = std::round(std::atan2(-(p.y() - R.centerY()) / (2 * G.H), (p.x() - R.centerX()) / G.W) * 180 / kPi);
      s.v["ang" + n] = a < 0 ? a + 360 : a;
    });
    dir.look = PicHandle::Bright;
    o.push_back(dir);
    auto size = handle("size" + n, R.right(), R.bottom(), kEm[k], fmt("Size %.0f × %.0f%%", R.width() / G.W * 100, R.height() / G.H * 100), {"rw" + n, "rh" + n, "ry" + n},
                       [G, R, n](DeviceState& s, SkPoint p, SkPoint) {  // the top edge stays
                         const double top = 1 - R.top() / G.H, h = clampd((p.y() - R.top()) / G.H, .01, top);
                         s.v["rw" + n] = clampd((p.x() - R.left()) / G.W, .01, 1 - R.left() / G.W);
                         s.v["rh" + n] = h;
                         s.v["ry" + n] = top - h;
                       });
    size.look = PicHandle::Bright;
    size.reach = 9;
    o.push_back(size);
    auto body = handle("move" + n, R.centerX(), R.centerY(), kEm[k], fmt("Emitter %d at %.0f, %.0f%%", k + 1, R.left() / G.W * 100, 100 - R.bottom() / G.H * 100),
                       {"rx" + n, "ry" + n}, [G, R, n](DeviceState& s, SkPoint, SkPoint q) {
                         s.v["rx" + n] = clampd((R.left() + q.x()) / G.W, 0, 1 - R.width() / G.W);
                         s.v["ry" + n] = clampd(1 - (R.bottom() + q.y()) / G.H, 0, 1 - R.height() / G.H);
                       });
    body.look = PicHandle::Box;
    body.box = R.makeOutset(3, 3);
    o.push_back(body);
  }
}

// ================================================================================================= the vector field of Vector Grain and Vector FM
struct Field {
  float fx0 = 22, fx1, fy0 = 10, fy1, bx = 10, by, wy0, wy1;
  explicit Field(SkSize z) : fx1(z.width() - kTwin - 4), fy1(z.height() - 54), by(z.height() - 45), wy0(z.height() - 34), wy1(z.height() - 8) {}
  float x(double v) const { return fx0 + (float)(v + 1) * .5f * (fx1 - fx0); }
  float y(double v) const { return fy1 - (float)(v + 1) * .5f * (fy1 - fy0); }
};
struct Range { double x0, x1, y0, y1; };
Range rangeOf(const V& v) {
  Range r;
  r.x0 = clampd(v("x0", 0), 0, .96); r.x1 = clampd(v("x1", 1), r.x0 + .04, 1);
  r.y0 = clampd(v("y0", 0), 0, .96); r.y1 = clampd(v("y1", 1), r.y0 + .04, 1);
  return r;
}
void fieldPaint(SkCanvas* c, SkSize z, const Field& G, const V& v, SkColor ac, SkColor bg) {
  c->drawRect(SkRect::MakeWH(z.width(), z.height()), fill(bg));
  const float cx = G.x(0), cy = G.y(0), W = G.fx1 - G.fx0, H = G.fy1 - G.fy0;
  for (float r : {.25f, .5f, .75f, 1.f}) c->drawOval(SkRect::MakeLTRB(cx - W / 2 * r, cy - H / 2 * r, cx + W / 2 * r, cy + H / 2 * r), stroke(white(.055f), 1));
  hline(c, cy, G.fx0, G.fx1, stroke(white(.055f), 1));
  vline(c, cx, G.fy0, G.fy1, stroke(white(.055f), 1));
  const Range R = rangeOf(v);
  const double sc = v("sc", 100) / 100;
  auto cs = [&](double q) { return clampd((q * 2 - 1) * sc, -1, 1); };
  const SkRect box = SkRect::MakeLTRB(G.x(cs(R.x0)), G.y(cs(R.y1)), G.x(cs(R.x1)), G.y(cs(R.y0)));
  c->drawRect(box, fill(withAlpha(ac, .045f)));
  c->drawRect(box.makeInset(.5f, .5f), stroke(withAlpha(ac, .3f), 1, true, 3, 4));
  c->drawRect(SkRect::MakeLTRB(G.fx0, G.by - 2, G.fx1, G.by + 2), fill(white(.08f)));
  c->drawRect(SkRect::MakeLTRB(G.fx0 + (float)R.x0 * W, G.by - 2, G.fx0 + (float)R.x1 * W, G.by + 2), fill(ac));
  c->drawRect(SkRect::MakeLTRB(G.bx - 2, G.fy0, G.bx + 2, G.fy1), fill(white(.08f)));
  c->drawRect(SkRect::MakeLTRB(G.bx - 2, G.fy1 - (float)R.y1 * H, G.bx + 2, G.fy1 - (float)R.y0 * H), fill(ac));
}
void rangeHandles(const V& v, const Field& G, SkColor ac, std::vector<PicHandle>& o) {
  const Range R = rangeOf(v);
  const float W = G.fx1 - G.fx0, H = G.fy1 - G.fy0;
  auto snap = [](double q) { return std::round(q * 200) / 200; };
  for (int i = 0; i < 4; ++i) {
    const bool hor = i < 2, high = i & 1;
    const std::string k = std::string(hor ? "x" : "y") + (high ? "1" : "0");
    const double at = i == 0 ? R.x0 : i == 1 ? R.x1 : i == 2 ? R.y0 : R.y1, other = i == 0 ? R.x1 : i == 1 ? R.x0 : i == 2 ? R.y1 : R.y0;
    auto h = handle(k, hor ? G.fx0 + (float)at * W : G.bx, hor ? G.by : G.fy1 - (float)at * H, 0xfff3fffb,
                    std::string(hor ? "X " : "Y ") + (high ? "to " : "from ") + pct(at * 100), {k}, [=](DeviceState& s, SkPoint p, SkPoint) {
                      const double q = snap(hor ? (p.x() - G.fx0) / W : (G.fy1 - p.y()) / H);
                      s.v[k] = high ? clampd(q, other + .04, 1) : clampd(q, 0, other - .04);
                    });
    h.look = PicHandle::Bright;
    h.reach = 9;
    o.push_back(std::move(h));
  }
  for (bool hor : {true, false}) {  // the middle of a bar moves the whole range
    const double a = hor ? R.x0 : R.y0, b = hor ? R.x1 : R.y1;
    const std::string k = hor ? "x" : "y";
    const SkRect box = hor ? SkRect::MakeLTRB(G.fx0 + (float)a * W, G.by - 6, G.fx0 + (float)b * W, G.by + 6)
                           : SkRect::MakeLTRB(G.bx - 6, G.fy1 - (float)b * H, G.bx + 6, G.fy1 - (float)a * H);
    auto h = handle(k + "both", box.centerX(), box.centerY(), ac, std::string(hor ? "X " : "Y ") + pct(a * 100) + " to " + pct(b * 100), {k + "0", k + "1"},
                    [=](DeviceState& s, SkPoint, SkPoint q) {
                      const double d = clampd(snap(hor ? q.x() / W : -q.y() / H), -a, 1 - b);
                      s.v[k + "0"] = a + d;
                      s.v[k + "1"] = b + d;
                    });
    h.look = PicHandle::Box;
    h.box = box;
    o.push_back(std::move(h));
  }
}
void trails(SkCanvas* c, const Field& G, const std::vector<sound::Dot>& dots, SkColor (*col)(int)) {
  c->save();
  c->clipRect(SkRect::MakeLTRB(G.fx0 - 6, G.fy0 - 6, G.fx1 + 6, G.fy1 + 6));
  for (auto& d : dots) {
    const float r = 2.6f + d.mass * 3.4f, x = G.x(d.x), y = G.y(d.y);
    float px = x, py = y;
    for (size_t q = 0; q < d.trail.size(); ++q) {
      const float nx = G.x(d.trail[q].first), ny = G.y(d.trail[q].second);
      if (std::fabs(nx - px) + std::fabs(ny - py) > (G.fx1 - G.fx0) * .3f) break;
      c->drawLine(px, py, nx, ny, add(stroke(withAlpha(col(d.slot), .4f * (1 - (q + 1) / 14.f)), r * (1 - (q + 1) / 16.f))));
      px = nx;
      py = ny;
    }
    c->drawCircle(x, y, r * 3.2f, add(fill(withAlpha(col(d.slot), .16f))));
    c->drawCircle(x, y, r, add(fill(withAlpha(col(d.slot), .8f))));
  }
  c->restore();
}

// ================================================================================================= Vector Grain
constexpr SkColor kTeal = 0xff3ee0c0, kLilac = 0xffa98bff;
SkColor grainCol(int s) { return hsl(165 + s * 47.f, .85f, .66f); }
const std::vector<float>& outline(const std::string& id) {  // the loudest sample of each of 300 pieces
  return memo<std::vector<float>>("outline|" + id, [&] {
    double sr = 11025;
    const std::vector<float> x = id.empty() || id[0] == '@' ? sound::builtInSample(id, sr) : gAudio ? gAudio(id, sr) : std::vector<float>();
    std::vector<float> o(300, 0.f);
    float mx = 1e-9f;
    for (size_t i = 0; i < x.size(); ++i) { float& q = o[i * 300 / x.size()]; q = std::max(q, std::fabs(x[i])); mx = std::max(mx, q); }
    for (auto& q : o) q /= mx;
    return o;
  });
}
void grainDots(SkCanvas* c, const Field& G, const std::vector<sound::Dot>& dots) {
  trails(c, G, dots, grainCol);
  for (auto& d : dots) c->drawCircle(G.x(d.x), G.y(d.y), (2.6f + d.mass * 3.4f) * .45f, fill(white(.72f)));
  const float W = G.fx1 - G.fx0;
  for (auto& d : dots) {  // the piece each one loops
    const float x = G.fx0 + d.start * W, wd = std::max(1.5f, std::min(1.f, d.size) * W), end = G.fx0 + W;
    const SkColor col = grainCol(d.slot);
    c->drawRect(SkRect::MakeLTRB(x, G.wy0, std::min(end, x + wd), G.wy1), fill(withAlpha(col, .15f)));
    if (x + wd > end) c->drawRect(SkRect::MakeLTRB(G.fx0, G.wy0, G.fx0 + x + wd - end, G.wy1), fill(withAlpha(col, .15f)));
    c->drawRect(SkRect::MakeXYWH(x, G.wy0, 1.5f, G.wy1 - G.wy0), fill(withAlpha(col, .7f)));
  }
}
struct Faded {  // draws through one layer only while it fades out
  SkCanvas* c;
  bool on;
  Faded(SkCanvas* c, SkSize z, float a) : c(c), on(a < .99f) { if (on) { const SkRect r = SkRect::MakeSize(z); c->saveLayerAlphaf(&r, a); } }
  ~Faded() { if (on) c->restore(); }
};
void grainMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const auto& S = running(a, "", [&] { return sound::grainSwarm(a.s.v, a.s.s, picTempo()); });
  Faded f(c, z, swell(a, V{a.d, a.s}("rel", .5)));
  grainDots(c, Field(z), S.dots);
}
void grainPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  Field G(z);
  fieldPaint(c, z, G, v, kTeal, 0xff04060a);
  const auto& w = outline(v.text("buf", "@choir"));
  const float W = G.fx1 - G.fx0, mid = (G.wy0 + G.wy1) / 2, H = (G.wy1 - G.wy0) / 2;
  SkPathBuilder p;
  for (int i = 0; i < (int)W; ++i) {
    const float h = std::max(.5f, w[std::min(299, (int)(i * 300 / W))] * H);
    p.moveTo(G.fx0 + i + .5f, mid - h).lineTo(G.fx0 + i + .5f, mid + h);
  }
  c->drawPath(p.detach(), stroke(0x5796aac8, 1));
  const double bpm = picTempo();
  if (!a.under) grainDots(c, G, memo<std::vector<sound::Dot>>(keyOf(a.s, fmt("|%g", bpm)), [&] { return sound::grains(a.s.v, a.s.s, bpm); }));
  text(c, a, "drag the bars: where the particles may move · click to hear it", G.fx0 + 6, G.fy0 + 10, white(.4f), 8.5f);
}
void grainHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) { rangeHandles(V{d, s}, Field(z), kTeal, o); }

// ================================================================================================= Vector FM and Orbit: the operators
SkColor fmCol(int s) { return hsl(252 + s * 43.f, .9f, .7f); }
constexpr SkColor kBall[8] = {0xffffb347, 0xff7fd6ff, 0xffff8fb1, 0xff8ff0c8, 0xffb9a4ff, 0xffffe27a, 0xffff9d6b, 0xff9fb4ff};
SkColor ballCol(int s) { return kBall[s & 7]; }
struct Chains {  // how the operators are joined
  bool pair;
  int L, alg;
  explicit Chains(const V& v) {
    const int ops = std::max(1, std::atoi(v.text("ops", "1").c_str()));
    const std::string g = v.text("alg", "s");
    pair = on(v, "pn") || ops < 2;
    L = pair ? 2 : ops;
    alg = pair ? 0 : g == "i" ? 1 : g == "o" ? 2 : 0;
  }
};
// every carrier with its overtones, low notes on the left
void overtones(SkCanvas* c, const PicArgs& a, float x0, float x1, float y0, float y1, const Chains& C, const std::vector<sound::Operator>& op, SkColor (*col)(int)) {
  const float H = y1 - y0;
  auto X = [&](double f) { return x0 + (x1 - x0) * (float)(std::log(f / 30) / std::log(16000 / 30.)); };
  auto bessel = [](int k, double x) { double s = 0; for (int i = 0; i < 20; ++i) { const double t = (i + .5) * kPi / 20; s += std::cos(k * t - x * std::sin(t)); } return s / 20; };
  c->drawRect(SkRect::MakeLTRB(x0, y0, x1, y1), fill(0x0da0b9ff));
  for (int f : {100, 1000, 10000}) {
    vline(c, X(f), y0, y1, stroke(0x24afc6ff, 1));
    text(c, a, f == 100 ? "100" : f == 1000 ? "1k" : "10k", X(f) + 3, y0 + 8, 0x4dbed0ff, 8);
  }
  const int n = (int)op.size();
  for (int k = 0; k < n; ++k) {
    if (!op[k].heard) continue;
    const int b = k - k % C.L, len = std::min(C.L, n - b), m = C.alg == 2 ? b + len - 1 : b + 1;
    const double fm = len > 1 ? op[m].hz : 0, ix = len > 1 ? std::min(24.f, op[m].index) : 0;
    const int K = fm > 0 && ix > .01 ? std::min(12, (int)std::ceil(ix) + 2) : 0;
    for (int q = -K; q <= K; ++q) {
      const double f = std::fabs(op[k].hz + q * fm), am = K ? std::fabs(bessel(std::abs(q), ix)) : 1;
      if (f < 30 || f > 16000 || am < .02) continue;
      const float h = std::max(1.5f, H * (float)std::min(1., am * 1.15)), x = X(f);
      c->drawRect(SkRect::MakeLTRB(x - .75f, y1 - h, x + .75f, y1), fill(withAlpha(col(op[k].slot), .75f * (.35f + .65f * (float)am))));
    }
  }
}
// which one bends which (white lines), a ring round the ones you hear, and round a pair one that grows with Index
template <class At>
void joints(SkCanvas* c, const Chains& C, const std::vector<sound::Dot>& dots, const std::vector<sound::Operator>& ops, SkColor (*col)(int), float base, float perMass, At at) {
  std::map<int, const sound::Dot*> by;
  for (auto& d : dots) by[d.slot] = &d;
  const int n = (int)ops.size();
  for (int k = 0; k < n; ++k) {
    auto it = by.find(ops[k].slot);
    if (it == by.end()) continue;
    const SkPoint p = at(*it->second);
    const float r = base + it->second->mass * perMass;
    if (ops[k].heard) c->drawCircle(p, r + 2.6f, stroke(white(.78f), 1.2f));
    else if (C.pair) {
      const float ix = std::min(1.f, ops[k].index / 8);
      if (ix > .02f) c->drawCircle(p, r + 5 + ix * 8, stroke(withAlpha(col(it->first), .2f + .4f * ix), 1));
    } else {
      const int b = k - k % C.L;
      const SkPaint l = stroke(white(.16f + .45f * std::min(1.f, ops[k].index / 6)), 1);
      for (int q = C.alg == 0 ? k - 1 : b; q < (C.alg == 1 ? b + 1 : k); ++q)
        if (auto t = by.find(ops[q].slot); t != by.end()) c->drawLine(p, at(*t->second), l);
    }
  }
}
const sound::FmField& fmField(const DeviceState& s, bool orbit) {
  const std::string balls = orbit ? json(s, "balls") : "", masses = orbit ? json(s, "bm") : "";
  return memo<sound::FmField>(keyOf(s, balls + "|" + masses), [&] { return sound::fmField(orbit, s.v, s.s, balls, masses); });
}
void fmDots(SkCanvas* c, const PicArgs& a, const Field& G, const std::vector<sound::Dot>& dots, const std::vector<sound::Operator>& ops) {
  const Chains C(V{a.d, a.s});
  trails(c, G, dots, fmCol);
  joints(c, C, dots, ops, fmCol, 2.6f, 3.4f, [&](const sound::Dot& d) { return SkPoint{G.x(d.x), G.y(d.y)}; });
  overtones(c, a, G.fx0, G.fx1, G.wy0, G.wy1, C, ops, fmCol);
}
void fmMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const auto& S = running(a, "", [&] { return sound::fieldSwarm(false, a.s.v, a.s.s, "", ""); });
  Faded f(c, z, swell(a, V{a.d, a.s}("rel", .5)));
  fmDots(c, a, Field(z), S.dots, S.ops);
}
void fmPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  Field G(z);
  fieldPaint(c, z, G, v, kLilac, 0xff05050c);
  if (!a.under) { const auto& F = fmField(a.s, false); fmDots(c, a, G, F.dots, F.ops); }
  text(c, a, "drag the bars: where the particles may move · click to hear it", G.fx0 + 6, G.fy0 + 10, white(.4f), 8.5f);
}
void fmHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) { rangeHandles(V{d, s}, Field(z), kLilac, o); }

// ================================================================================================= Orbit: the chart
struct Chart {
  float cx, cy, R, sx0 = 22, sx1, wy0, wy1;
  double sc;
  Chart(const V& v, SkSize z) : sx1(z.width() - kTwin - 4), wy0(z.height() - 34), wy1(z.height() - 8), sc(std::max(.05, v("sc", 100) / 100)) {
    R = (z.height() - 58) / 2;
    cx = (sx0 + sx1) / 2 + 56;  // the table is on the left
    cy = 12 + R;
  }
  SkPoint at(double x, double y) const { return {cx + (float)(x * sc) * R, cy - (float)(y * sc) * R}; }
  float star(const V& v) const { return std::max(3.f, (float)((.04 + .06 * clampd(v("cen", 40), 0, 100) / 100) * R * sc)); }
};
struct Kepler { double cx, cy, a, b, ux, uy; bool ok = false; };
Kepler kepler(double x, double y, double vx, double vy, double gm) {  // the path under the star's pull alone
  Kepler K{};
  const double r = std::hypot(x, y), v2 = vx * vx + vy * vy;
  if (!(gm > 0) || r < 1e-4) return K;
  const double E = v2 / 2 - gm / r;
  if (!(E < 0)) return K;
  const double a = -gm / (2 * E), rv = x * vx + y * vy, ex = ((v2 - gm / r) * x - rv * vx) / gm, ey = ((v2 - gm / r) * y - rv * vy) / gm, e = std::hypot(ex, ey);
  if (e >= .999) return K;
  const double ux = e < 1e-6 ? x / r : ex / e, uy = e < 1e-6 ? y / r : ey / e;
  return {-a * e * ux, -a * e * uy, a, a * std::sqrt(1 - e * e), ux, uy, true};
}
SkPoint along(const Chart& G, const Kepler& K, double t) {
  const double c = std::cos(t), s = std::sin(t);
  return G.at(K.cx + K.a * c * K.ux - K.b * s * K.uy, K.cy + K.a * c * K.uy + K.b * s * K.ux);
}
SkPath ellipse(const Chart& G, const Kepler& K) {
  SkPathBuilder p;
  for (int i = 0; i < 64; ++i) { const SkPoint q = along(G, K, i / 64. * 2 * kPi); if (i) p.lineTo(q); else p.moveTo(q); }
  return p.close().detach();
}
double pull(const V& v) { return 4 * v("cen", 40) / 100 * std::max(0., v("grav", 30) / 100); }
Kepler pathOf(const sound::Dot& d, double gm, double kp) {  // with Precession the ellipse itself turns
  const double r2 = d.x * d.x + d.y * d.y + 1e-9, vr = (d.vx * d.x + d.vy * d.y) / r2;
  return kepler(d.x, d.y, vr * d.x + (d.vx - vr * d.x) / kp, vr * d.y + (d.vy - vr * d.y) / kp, gm);
}
void orbitField(SkCanvas* c, const PicArgs& a, const Chart& G, const std::vector<sound::Dot>& dots, const std::vector<sound::Operator>& ops, double gm, double kp, double spd) {
  const Chains C(V{a.d, a.s});
  c->save();
  c->clipRect(SkRect::MakeLTRB(G.cx - G.R - 8, G.cy - G.R - 8, G.cx + G.R + 8, G.cy + G.R + 8));
  for (auto& d : dots) {
    const Kepler K = pathOf(d, gm, kp);
    if (!K.ok) continue;
    c->drawPath(ellipse(G, K), stroke(withAlpha(ballCol(d.slot), .34f), 1));
    const SkPoint q = along(G, K, 0);
    c->drawRect(SkRect::MakeLTRB(q.x() - 1.5f, q.y() - 1.5f, q.x() + 1.5f, q.y() + 1.5f), fill(withAlpha(ballCol(d.slot), .75f)));
    if (spd <= 0) continue;
    // the piece it has just come along
    const double dx = d.x - K.cx, dy = d.y - K.cy, th = std::atan2((dy * K.ux - dx * K.uy) / K.b, (dx * K.ux + dy * K.uy) / K.a), co = std::cos(th), si = std::sin(th);
    const double way = d.x * d.vy - d.y * d.vx >= 0 ? 1 : -1;
    const double step = way * std::min(2.4, std::hypot(d.vx, d.vy) * spd * .3 / (std::sqrt(K.a * K.a * si * si + K.b * K.b * co * co) + 1e-6)) / 10;
    for (int part = 0; part < 2; ++part) {
      SkPathBuilder p;
      p.moveTo(along(G, K, th - step * part * 5));
      for (int i = 1; i <= 5; ++i) p.lineTo(along(G, K, th - step * (part * 5 + i)));
      c->drawPath(p.detach(), stroke(withAlpha(ballCol(d.slot), part ? .2f : .6f), 1.5f));
    }
  }
  for (auto& d : dots) {
    const SkPoint p = G.at(d.x, d.y);
    const float rad = 2.2f + d.mass * 2.8f;
    const double sp = std::hypot(d.vx, d.vy) * spd;
    if (sp > .02) {
      const float len = std::min(18.f, (float)sp * G.R * .11f), ux = (float)(d.vx * spd / sp), uy = (float)(-d.vy * spd / sp);
      c->drawLine(p.x() + ux * (rad + 1), p.y() + uy * (rad + 1), p.x() + ux * (rad + 1 + len), p.y() + uy * (rad + 1 + len), stroke(withAlpha(ballCol(d.slot), .65f), 1));
    }
    c->drawCircle(p, rad, fill(ballCol(d.slot)));
    if (!a.heard && dots.size() <= 8) text(c, a, std::to_string(d.slot + 1), p.x() + rad + 4, p.y() - rad - 2, withAlpha(ballCol(d.slot), .5f), 8);
  }
  joints(c, C, dots, ops, ballCol, 2.2f, 2.8f, [&](const sound::Dot& d) { return G.at(d.x, d.y); });
  c->restore();
  overtones(c, a, G.sx0, G.sx1, G.wy0, G.wy1, C, ops, ballCol);
}
void orbitMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const std::string balls = json(a.s, "balls"), masses = json(a.s, "bm");
  const auto& S = running(a, balls + "|" + masses, [&] { return sound::fieldSwarm(true, a.s.v, a.s.s, balls, masses); });
  Faded f(c, z, swell(a, v("rel", .5)));
  orbitField(c, a, Chart(v, z), S.dots, S.ops, pull(v), 1 + v("pre", 0) / 100 * .25, v("spd", 100) / 100);
}
void orbitPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi& u) {
  V v{a.d, a.s};
  Chart G(v, z);
  const auto& F = fmField(a.s, true);
  const Chains C(v);
  const double gm = pull(v), kp = 1 + v("pre", 0) / 100 * .25, spd = v("spd", 100) / 100;
  c->drawRect(SkRect::MakeWH(z.width(), z.height()), fill(0xff04060d));
  uint32_t r = 0x2f6e2b1;
  auto rnd = [&] { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return r / 4294967296.f; };
  for (int i = 0; i < 66; ++i) {
    const float x = rnd() * z.width(), y = rnd() * (G.wy0 - 4);
    if (x > 128) c->drawRect(SkRect::MakeXYWH(std::floor(x), std::floor(y), 1, 1), fill(withAlpha(0xffcdd8ff, i % 3 == 0 ? .16f : i % 3 == 1 ? .3f : .5f)));
  }
  // the chart: rings, a spoke every 30 degrees, a tick every 10
  for (float q : {.25f, .5f, .75f}) c->drawCircle(G.cx, G.cy, G.R * q, stroke(0x13a0b9ff, 1));
  SkPathBuilder spokes, ticks;
  for (int i = 0; i < 36; ++i) {
    const float co = (float)std::cos(i * kPi / 18), si = (float)std::sin(i * kPi / 18), l = i % 3 ? 2.5f : 5.5f;
    ticks.moveTo(G.cx + co * G.R, G.cy - si * G.R).lineTo(G.cx + co * (G.R - l), G.cy - si * (G.R - l));
    if (i % 3 == 0) spokes.moveTo(G.cx + co * G.R * .25f, G.cy - si * G.R * .25f).lineTo(G.cx + co * G.R, G.cy - si * G.R);
  }
  c->drawPath(spokes.detach(), stroke(0x13a0b9ff, 1));
  c->drawPath(ticks.detach(), stroke(0x42afc6ff, 1));
  c->drawCircle(G.cx, G.cy, G.R, stroke(0x42afc6ff, 1));
  text(c, a, "0°", G.cx + G.R - 17, G.cy - 3, 0x57bed0ff, 8);
  text(c, a, "90°", G.cx + 3, G.cy - G.R + 14, 0x57bed0ff, 8);
  text(c, a, "180°", G.cx - G.R + 8, G.cy - 3, 0x57bed0ff, 8);
  text(c, a, "270°", G.cx + 3, G.cy + G.R - 8, 0x57bed0ff, 8);
  if (const double t = v("trn", 0) / 100; t > 0) c->drawLine(G.cx, G.cy, G.cx + G.R, G.cy, stroke(withAlpha(0xffffb347, (float)(.3 + .4 * t)), 1, true, 2, 3));
  const float sr = G.star(v);
  c->drawCircle(G.cx, G.cy, sr * 3, fill(0x14ffba68));
  c->drawCircle(G.cx, G.cy, sr * 1.9f, fill(0x24ffba68));
  c->drawCircle(G.cx, G.cy, sr, fill(0xffffe2b4));
  c->drawCircle(G.cx, G.cy, sr + 3, stroke(0x80ffd6a0, 1));

  text(c, a, fmt("ORBIT  N %d  GM %.2f", (int)F.dots.size(), gm), 12, 16, 0x9ec8d6ff, 8);
  static const float col[4] = {20, 34, 62, 90};
  static const char* head[4] = {"#", "a", "e", "T"};
  for (int i = 0; i < 4; ++i) text(c, a, head[i], col[i], 27, 0x4dc8d6ff, 8);
  auto num = [](double q) { return q < 10 ? fmt("%.2f", q) : q < 100 ? fmt("%.1f", q) : std::string(">99"); };
  const float row = std::min(10.f, (G.cy + G.R - 29) / std::max<size_t>(1, F.dots.size()));
  float ty = 27;
  std::vector<Kepler> Ks;
  for (auto& d : F.dots) Ks.push_back(pathOf(d, gm, kp));
  if (!a.under) orbitField(c, a, G, F.dots, F.ops, gm, kp, spd);
  for (size_t i = 0; i < F.dots.size(); ++i) {  // a: half the long axis, e: how stretched, T: seconds for one round
    const Kepler& K = Ks[i];
    ty += row;
    c->drawRect(SkRect::MakeXYWH(12, ty - 5.5f, 4, 4), fill(ballCol(F.dots[i].slot)));
    const SkColor w = 0xa8dfe7ff;
    text(c, a, std::to_string(F.dots[i].slot + 1), col[0], ty, w, 8);
    if (!K.ok) { text(c, a, "open orbit", col[1], ty, w, 8); continue; }
    text(c, a, num(K.a), col[1], ty, w, 8);
    text(c, a, fmt("%.2f", std::sqrt(std::max(0., 1 - K.b * K.b / (K.a * K.a)))), col[2], ty, w, 8);
    text(c, a, spd > 0 ? num(2 * kPi * std::sqrt(K.a * K.a * K.a / gm) / spd) + "s" : "--", col[3], ty, w, 8);
  }

  if (u.pts.size() != 2) return;  // a ball in the hand: the way it is thrown and the orbit it will get
  const SkPoint p = u.pts[0], q = u.pts[1], d = q - p;
  c->drawCircle(p, 3.5f, fill(white(.9f)));
  if (d.length() < 5) return;
  const double vx = d.x() / G.R / G.sc, vy = -d.y() / G.R / G.sc, k = std::sqrt(std::max(gm, .25));
  const Kepler K = kepler((p.x() - G.cx) / G.R / G.sc, (G.cy - p.y()) / G.R / G.sc, vx * k, vy * k, gm);
  if (K.ok) c->drawPath(ellipse(G, K), stroke(white(.55f), 1, true, 3, 4));
  c->drawLine(p, q, stroke(SK_ColorWHITE, 1.6f));
  const float an = std::atan2(d.y(), d.x());
  for (float s : {-.45f, .45f}) c->drawLine(q.x(), q.y(), q.x() - 8 * std::cos(an + s), q.y() - 8 * std::sin(an + s), stroke(SK_ColorWHITE, 1.6f));
  text(c, a, fmt("speed %.2f", std::hypot(vx, vy)), q.x() + 8, q.y() - 6, white(.8f), 9);
}

// the song keeps 16 places: null = the ball starts by itself, 0 = taken away, [x, y, mass, vx, vy] = put there by hand
std::vector<Value> places(const DeviceState& s, const char* k, size_t atLeast, const Value& empty) {
  std::vector<Value> o;
  if (auto it = s.nest.find(k); it != s.nest.end()) for (size_t i = 0; i < it->second.size() && i < 16; ++i) o.push_back(it->second.at(i));
  while (o.size() < atLeast) o.push_back(empty);
  return o;
}
bool gone(const std::vector<Value>& b, int i) { return i < (int)b.size() && b[i].isNum() && b[i].num() == 0; }
std::vector<int> ballsIn(const V& v) {
  const auto b = places(v.s, "balls", 0, Value());
  const int n = (int)std::lround(clampd(v("num", 5), 1, 16));
  std::vector<int> o;
  for (int i = 0; i < 16 && (int)o.size() < n; ++i) if (!gone(b, i)) o.push_back(i);
  return o;
}
void setMass(DeviceState& s, int i, double m) {
  auto b = places(s, "bm", 16, Value::num(1));
  b[i] = Value::num(m);
  s.nest["bm"] = fm::makeArr(std::move(b));
}
void dropBall(DeviceState& s, const DeviceDef& d, Value ball) {
  const auto in = ballsIn(V{d, s});
  int at = -1;
  for (int i = 0; i < 16 && at < 0; ++i) if (std::find(in.begin(), in.end(), i) == in.end()) at = i;
  if (at < 0) at = in.back();
  else s.v["num"] = std::min(16., in.size() + 1.);
  auto b = places(s, "balls", at + 1, Value());
  b[at] = std::move(ball);
  s.nest["balls"] = fm::makeArr(std::move(b));
  if (s.nest.count("bm")) setMass(s, at, 1);
}
int ballAt(const DeviceDef& d, const DeviceState& s, SkSize z, SkPoint p) {
  const Chart G(V{d, s}, z);
  int best = -1;
  float bd = 1e9f;
  for (auto& b : fmField(s, true).dots) {
    const float away = SkPoint::Distance(G.at(b.x, b.y), p);
    if (away < 9.2f + b.mass * 2.8f && away < bd) { bd = away; best = b.slot; }
  }
  return best;
}
void orbitHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const Chart G(v, z);
  const double cen = v("cen", 40);
  auto h = handle("cen", G.cx, G.cy, 0xffffe2b4, "Centre mass " + pct(cen), {"cen"}, [cen](DeviceState& s, SkPoint, SkPoint q) { s.v["cen"] = std::round(clampd(cen - q.y() * .8, 0, 100)); });
  h.look = PicHandle::Ring;
  h.reach = G.star(v) + 5;
  o.push_back(std::move(h));
}
bool orbitPress(const DeviceDef& d, const DeviceState& s, SkSize z, SkPoint p, PicHandle& held) {  // a click drops a ball, a drag throws it
  const Chart G(V{d, s}, z);
  const double x = (p.x() - G.cx) / G.R / G.sc, y = (G.cy - p.y()) / G.R / G.sc;
  if (on(V{d, s}, "pn") || std::hypot(x, y) > 1) return false;
  held = handle("throw", p.x(), p.y(), SK_ColorWHITE, "", {}, [G, x, y, &d](DeviceState& s, SkPoint, SkPoint q) {
    auto r3 = [](double u) { return Value::num(std::round(u * 1000) / 1000); };
    std::vector<Value> b{r3(x), r3(y), Value::num(.5)};
    if (q.length() >= 5) { b.push_back(r3(q.x() / G.R / G.sc)); b.push_back(r3(-q.y() / G.R / G.sc)); }
    dropBall(s, d, fm::makeArr(std::move(b)));
  });
  held.look = PicHandle::Throw;
  held.part = "balls";
  held.hear = true;
  return true;
}
bool orbitRight(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {  // takes a ball away; the last one stays
  if (on(V{d, s}, "pn")) return false;
  const int i = ballAt(d, s, z, p);
  const auto in = ballsIn(V{d, s});
  if (i < 0 || in.size() < 2) return false;
  auto b = places(s, "balls", i + 1, Value());
  b[i] = Value::num(0);
  s.nest["balls"] = fm::makeArr(std::move(b));
  s.v["num"] = (double)in.size() - 1;
  if (s.nest.count("bm")) setMass(s, i, 1);
  keys = {"balls"};
  return true;
}
bool orbitWheel(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, float dy, std::vector<std::string>& keys) {  // a ball's mass
  const int i = ballAt(d, s, z, p);
  if (i < 0) return false;
  const auto b = places(s, "bm", 16, Value::num(1));
  const double was = b[i].isNum() && b[i].num() > 0 ? b[i].num() : 1;
  setMass(s, i, std::round(clampd(was * std::pow(1.12, dy > 0 ? 1 : -1), .25, 4) * 1000) / 1000);
  keys = {"bm"};
  return true;
}
}  // namespace

double picSeconds(const std::string& id) {
  if (!id.empty() && id[0] != '@' && !gAudio) return 0;
  const double& t = memo<double>("seconds|" + id, [&] {
    double sr = 11025;
    const std::vector<float> x = id.empty() || id[0] == '@' ? sound::builtInSample(id, sr) : gAudio(id, sr);
    return x.empty() ? 0 : x.size() / sr;
  });
  return t;
}
void setPicAudio(std::function<std::vector<float>(const std::string&, double&)> f) { gAudio = std::move(f); }

void addPics3(std::map<std::string, InstPic>& o) {
  auto put = [&](const char* t, float w, auto* paint, auto* handles) -> InstPic& {
    InstPic& p = o[t];
    p.width = w;
    p.paint = paint;
    p.handles = handles;
    p.hear = true;
    p.hearPitch = 60;
    return p;
  };
  auto go = [](InstPic& p, auto* move, auto* tail) -> InstPic& { p.move = move; p.tail = tail; return p; };
  go(put("emit", 440, emitPaint, emitHandles), emitMove, emitTail);
  go(put("vgrain", 440, grainPaint, grainHandles), grainMove, cloudTail);
  go(put("vfm", 440, fmPaint, fmHandles), fmMove, cloudTail);
  auto& orb = go(put("orb", 440, orbitPaint, orbitHandles), orbitMove, cloudTail);
  orb.press = orbitPress;
  orb.right = orbitRight;
  orb.wheel = orbitWheel;
}

}  // namespace fn::dev
