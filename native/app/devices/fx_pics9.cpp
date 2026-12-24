// Fortuan Native: Synapse's picture (24 Dec 2026), the same touch engine as the other effects' (fx_pics3.cpp).
// Synapse hears a sound as a place between its eight directions and plays that place back. The field shows where the sound is on
// the first two of them, the two lanes beside it the third and the fourth: a dot in each pulls the whole cloud elsewhere (the
// Shapes), the ring says how far it swings (Width). At the sides what goes in, with the Gate, and what comes out; below the
// sixteen bands it plays, tone and Noise. While sound passes the engine tells all of that (synapse_dev.h, publish); at rest the
// picture shows a made-up beat, from numbers the networks gave for it (synapse_table.h).
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <memory>

#include "devices/inst_pics_kit.h"
#include "devices/synapse_table.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {
using synapse::kBands;
constexpr double kBeatDb = -18.1;             // how loud the made-up beat is
constexpr double kFar = 5;                    // the field reaches from -5 to 5
constexpr size_t kIn = 2, kOut = 3, kRuns = 7, kPlace = 8, kLive = 16;  // where the report has them

double toDb(double gain) { return gain > 1e-5 ? 20 * std::log10(gain) : -100; }
double plus(double a, double b) { return 10 * std::log10(std::pow(10, a / 10) + std::pow(10, b / 10)); }  // two sounds together, dB

struct SnpsBox {
  const synapse::Model* m = &synapse::kModels[0];
  float iL = 10, fL = 34, fT = 24, fR = 162, fB = 152, aL = 172, bL = 190, oL = 212, oR = 232, oT = 40, sL = 10, sR = 200, sT = 162, sB = 192;
  double in, gate, s[4], width, noise, mix, level;
  SnpsBox(const DeviceDef& d, const DeviceState& st) {
    V v{d, st};
    const std::string id = v.text("m", "proxima");
    for (const auto& q : synapse::kModels) if (id == q.id) m = &q;
    in = clampd(v("in"), -24, 24); gate = clampd(v("gate", -100), -100, -20); width = clampd(v("width", 100), 0, 200) / 100;
    noise = clampd(v("noise"), -60, 12); mix = clampd(v("mix", 100), 0, 100) / 100; level = clampd(v("level"), -60, 12);
    s[0] = clampd(v("s1"), -3, 3); s[1] = clampd(v("s2"), -3, 3); s[2] = clampd(v("s3"), -3, 3); s[3] = clampd(v("s4"), -3, 3);
  }
  float x(double q) const { return (fL + fR) / 2 + (fR - fL) / 2 * (float)(clampd(q, -kFar, kFar) / kFar); }
  float y(double q) const { return (fT + fB) / 2 - (fB - fT) / 2 * (float)(clampd(q, -kFar, kFar) / kFar); }
  double unit() const { return (fR - fL) / 2 / kFar; }                                       // points for one step of a Shape
  float ring() const { return 9 + 22 * (float)width; }
  float ly(double db) const { return fB - (fB - fT) * (float)clampd((db + 84) / 90, 0, 1); }  // the levels at the sides, -84 to 6 dB
  double perDb() const { return (fB - fT) / 90; }
  float by(double db) const { return sB - (sB - sT) * (float)clampd((db + 86) / 76, 0, 1); }  // the bands, -86 to -10 dB
  float bx(int b) const { return sL + (sR - sL) * (float)b / kBands; }
  float mx() const { return 212 + 28 * (float)mix; }
  SkRect word() const { return SkRect::MakeLTRB(6, 1, 170, 20); }

  // how loud a band is with the made-up beat, dB: part 0 the tone, 1 the noise
  double band(int part, int b) const {
    auto along = [&](const int16_t (&t)[4][2][kBands], double rest, double at) {  // a Shape's row: known at -3, -1.5, 0, 1.5, 3
      const double k[5] = {(double)t[0][part][b], (double)t[1][part][b], rest, (double)t[2][part][b], (double)t[3][part][b]};
      const double u = (at + 3) / 1.5;
      const int i = std::clamp((int)u, 0, 3);
      return k[i] + (k[i + 1] - k[i]) * (u - i) - rest;
    };
    const double rest = m->rest[part][b], w0 = m->width[0][part][b], w50 = m->width[1][part][b];
    double moving = rest, still = w0;
    for (int j = 0; j < 4; ++j) { moving += along(m->shape[j], rest, s[j]); still += along(m->still[j], w0, s[j]); }
    double q;
    if (width <= 1) {  // from the place standing still to the place that swings
      const double half = rest > w0 + 1 ? clampd((w50 - w0) / (rest - w0), 0, 1) : .5;
      const double u = width < .5 ? half * width * 2 : half + (1 - half) * (width * 2 - 1);
      q = still + (moving - still) * u;
    } else {
      const double a = m->width[2][part][b] - rest, c = m->width[3][part][b] - rest;
      q = moving + (width < 1.5 ? a * (width - 1) * 2 : a + (c - a) * (width - 1.5) * 2);
    }
    return std::min(q / 2 + (part ? toDb(noise <= -59.9 ? 0 : std::pow(10, noise / 20)) : 0), 0.);
  }
  double band(int b) const { return plus(band(0, b), band(1, b)); }
  double out() const {  // the network's own loudness, before Level and Mix
    double p = -100;
    for (int b = 0; b < kBands; ++b) p = plus(p, band(b));
    return p;
  }
  bool shut() const { return gate > -99.9 && kBeatDb + 12 + in < gate; }  // even the beat's hits stay under the Gate
};

void snpsLevels(SkCanvas* c, const SnpsBox& M, SkColor col, double in, double out) {  // in: after Input; out: the network's own
  auto bar = [&](float x0, float x1, double db, SkColor k) { if (db > -84) c->drawRect(SkRect::MakeLTRB(x0, M.ly(db), x1, M.fB), fill(k)); };
  bar(M.iL + 1, M.iL + 11, in, white(.5f));
  bar(M.oL + 1, M.oL + 9, in - M.in + toDb(1 - M.mix), white(.4f));
  bar(M.oL + 11, M.oR - 1, out + M.level + toDb(M.mix), withAlpha(col, .9f));
}
void snpsBands(SkCanvas* c, const SnpsBox& M, SkColor col, const std::function<double(int)>& all, const std::function<double(int)>& tone) {
  for (int b = 0; b < kBands; ++b) {
    const float x0 = M.bx(b) + 1, x1 = M.bx(b + 1) - 1, y = M.by(all(b)), t = tone ? std::max(y, M.by(tone(b))) : y;
    if (t < M.sB) c->drawRect(SkRect::MakeLTRB(x0, t, x1, M.sB), fill(withAlpha(col, .85f)));
    if (t - y > .4f) c->drawRect(SkRect::MakeLTRB(x0, y, x1, t), fill(withAlpha(kAmber, .75f)));
  }
}

void snpsPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const SnpsBox M(a.d, a.s);
  const SkColor col = a.col;
  std::string name = M.m->id;
  if (const ChoiceDef* q = a.d.choice("m")) for (auto& [id, says] : q->opts) if (id == name) { name = says; break; }
  text(c, a, "Plays " + name, M.word().left() + 4, 13, col, 9.5f, 0, true);
  const SkRect field = SkRect::MakeLTRB(M.fL, M.fT, M.fR, M.fB);
  c->drawRRect(SkRRect::MakeRectXY(field, 4, 4), fill(white(.04f)));
  vline(c, M.x(0), M.fT, M.fB, stroke(white(.1f), 1));
  hline(c, M.y(0), M.fL, M.fR, stroke(white(.1f), 1));
  text(c, a, "Shape 1", M.fR - 4, M.fB - 4, white(.4f), 8, 2);
  text(c, a, "Shape 2", M.fL + 4, M.fT + 10, white(.4f), 8);
  for (float x : {M.aL, M.bL}) {
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x, M.oT, 12, M.fB - M.oT), 3, 3), fill(white(.04f)));
    hline(c, M.y(0), x, x + 12, stroke(white(.14f), 1));
    text(c, a, x == M.aL ? "3" : "4", x + 6, M.oT - 4, white(.4f), 8, 1);
  }
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(M.iL, M.fT, M.iL + 12, M.fB), 3, 3), fill(white(.05f)));
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(M.oL, M.oT, M.oR, M.fB), 3, 3), fill(white(.05f)));
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(M.sL, M.sT, M.sR, M.sB), 3, 3), fill(white(.035f)));
  text(c, a, "In", M.iL + 6, M.fB + 8, white(.4f), 8, 1);
  text(c, a, "Out", (M.oL + M.oR) / 2, M.fB + 8, white(.4f), 8, 1);
  // Mix: how much of the way from the sound as it came to the network's
  hline(c, M.sT + 21, 212, 240, stroke(white(.25f), 1));
  hline(c, M.sT + 21, 212, M.mx(), stroke(withAlpha(col, .9f), 1.6f));
  text(c, a, "Mix", 212, M.sT + 11, white(.4f), 8);
  if (!a.under) {  // the example: the made-up beat
    const float r = 1.1f;
    for (const auto& f : M.m->path) {
      double q[4];
      for (int j = 0; j < 4; ++j) q[j] = f[j] / 16. * M.width + M.s[j];
      const SkColor k = withAlpha(col, M.shut() ? .12f : .42f);
      c->drawCircle(M.x(q[0]), M.y(q[1]), r, fill(k));
      for (int j = 2; j < 4; ++j) { const float x = j == 2 ? M.aL : M.bL, y = std::max(M.y(q[j]), M.oT + 1); c->drawLine(x + 2, y, x + 10, y, stroke(withAlpha(k, M.shut() ? .08f : .25f), 1)); }
    }
    snpsLevels(c, M, col, kBeatDb + M.in, M.shut() ? -100 : M.out());
    if (!M.shut()) snpsBands(c, M, col, [&](int b) { return M.band(b); }, [&](int b) { return M.band(0, b); });
  }
  if (M.gate > -99.9) hline(c, M.ly(M.gate), M.iL - 3, M.iL + 15, stroke(kAmber, 1.2f));
  c->save();
  c->clipRect(field);
  c->drawCircle(M.x(M.s[0]), M.y(M.s[1]), M.ring(), stroke(white(.5f), 1, true, 3, 3));
  c->restore();
}

struct Trail { std::deque<std::array<float, 4>> at; std::vector<float> last; };  // the places of the last moments, the oldest first

void snpsMove(SkCanvas* c, SkSize, const PicArgs& a, const PicUi&) {
  const SnpsBox M(a.d, a.s);
  const std::vector<float>& r = a.heard->report;
  if (r.size() < kLive + kBands) return;
  if (!a.heard->kept) a.heard->kept = std::make_shared<Trail>();
  Trail& T = *std::static_pointer_cast<Trail>(a.heard->kept);
  if (T.last != r) {
    T.last = r;
    std::array<float, 4> q;
    for (size_t j = 0; j < 4; ++j) q[j] = (float)(r[kPlace + j] * M.width + M.s[j]);
    T.at.push_back(q);
    if (T.at.size() > 18) T.at.pop_front();
  }
  const bool silent = r[kOut] < -90;
  for (size_t i = 1; i < T.at.size(); ++i)
    c->drawLine(M.x(T.at[i - 1][0]), M.y(T.at[i - 1][1]), M.x(T.at[i][0]), M.y(T.at[i][1]), stroke(withAlpha(a.col, (silent ? .25f : .75f) * (float)i / (float)T.at.size()), 1.4f));
  const auto& q = T.at.back();
  c->drawCircle(M.x(q[0]), M.y(q[1]), 3, fill(silent ? white(.4f) : SK_ColorWHITE));
  for (int j = 2; j < 4; ++j) { const float x = j == 2 ? M.aL : M.bL, y = std::max(M.y(q[(size_t)j]), M.oT + 1); c->drawRect(SkRect::MakeXYWH(x + 1, y - 1, 10, 2), fill(white(silent ? .4f : .95f))); }
  snpsLevels(c, M, a.col, r[kIn], r[kOut]);
  if (!silent) snpsBands(c, M, a.col, [&](int b) { return r[kLive + (size_t)b]; }, nullptr);
  if (M.gate > -99.9) hline(c, M.ly(M.gate), M.iL - 3, M.iL + 15, stroke(kAmber, 1.2f));
}
bool snpsTold(const std::vector<float>& r) { return r.size() >= kLive + kBands && r[kRuns] > .5f; }

void snpsHandles(const DeviceDef& d, const DeviceState& st, SkSize, const PicUi&, std::vector<PicHandle>& o) {
  const SnpsBox M(d, st);
  auto two = [](double q) { return std::round(q * 100) / 100; };
  o.push_back(handle("place", M.x(M.s[0]), M.y(M.s[1]), d.color, fmt("Shape 1 %+.2f, 2 %+.2f", M.s[0], M.s[1]), {"s1", "s2"}, [M, two](DeviceState& s, SkPoint, SkPoint m) {
    s.v["s1"] = two(clampd(M.s[0] + m.x() / M.unit(), -3, 3));
    s.v["s2"] = two(clampd(M.s[1] - m.y() / M.unit(), -3, 3));
  }));
  for (int j = 2; j < 4; ++j) {
    const std::string k = j == 2 ? "s3" : "s4";
    o.push_back(handle(k, (j == 2 ? M.aL : M.bL) + 6, M.y(M.s[j]), d.color, fmt("Shape %d %+.2f", j + 1, M.s[j]), {k}, [M, two, k, j](DeviceState& s, SkPoint, SkPoint m) {
      s.v[k] = two(clampd(M.s[j] - m.y() / M.unit(), -3, 3));
    }));
    o.back().reach = 10;
  }
  // Width: on its ring, on the side where there is more room
  const float sx = M.s[0] > 0 ? -1 : 1, sy = M.s[1] > 0 ? 1 : -1, e = .7071f;
  PicHandle w = handle("width", M.x(M.s[0]) + sx * M.ring() * e, M.y(M.s[1]) + sy * M.ring() * e, kSoft, "Width " + pct(M.width * 100), {"width"}, [M, sx, sy, e](DeviceState& s, SkPoint, SkPoint m) {
    s.v["width"] = std::round(clampd(M.width + (m.x() * sx + m.y() * sy) * e / 22, 0, 2) * 100);
  });
  w.look = PicHandle::Ring;
  w.reach = 9;
  o.push_back(std::move(w));
  PicHandle in = handle("in", M.iL + 6, M.ly(kBeatDb + M.in), SK_ColorWHITE, fmt("Input %+.1f dB", M.in), {"in"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    s.v["in"] = std::round(clampd(M.in - m.y() / M.perDb(), -24, 24) * 2) / 2;
  });
  in.reach = 10;
  o.push_back(std::move(in));
  // the Gate rests at the foot of the lane while it is off
  const bool off = M.gate <= -99.9;
  PicHandle g = handle("gate", M.iL + 15, off ? M.fB : M.ly(M.gate), kAmber, off ? "Gate off" : fmt("Gate %.0f dB", M.gate), {"gate"}, [M, off](DeviceState& s, SkPoint, SkPoint m) {
    const double to = std::round((off ? -84 : M.gate) - m.y() / M.perDb());
    s.v["gate"] = to <= -84 ? -100 : std::min(to, -20.);
  });
  g.look = PicHandle::Ring;
  g.reach = 9;
  o.push_back(std::move(g));
  const double wet = std::max(M.out() + M.level + toDb(M.mix), -84.);
  PicHandle l = handle("level", (M.oL + M.oR) / 2 + 5, std::max(M.ly(wet), M.oT), d.color, fmt("Level %+.1f dB", M.level), {"level"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    s.v["level"] = std::round(clampd(M.level - m.y() / M.perDb(), -60, 12) * 2) / 2;
  });
  l.reach = 10;
  o.push_back(std::move(l));
  PicHandle n = handle("noise", (M.bx(12) + M.bx(13)) / 2, M.by(M.band(1, 12)), kAmber, M.noise <= -59.9 ? "Noise off" : fmt("Noise %+.1f dB", M.noise), {"noise"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    s.v["noise"] = std::round(clampd(M.noise - m.y() / (M.sB - M.sT) * 76, -60, 12) * 2) / 2;
  });
  n.reach = 10;
  o.push_back(std::move(n));
  PicHandle x = handle("mix", M.mx(), M.sT + 21.5f, d.color, "Mix " + pct(M.mix * 100), {"mix"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    s.v["mix"] = std::round(clampd(M.mix + m.x() / 28, 0, 1) * 100);
  });
  x.reach = 10;
  o.push_back(std::move(x));
}
bool snpsTap(const DeviceDef& d, DeviceState& s, SkSize, SkPoint p, std::vector<std::string>& keys) {
  if (!SnpsBox(d, s).word().contains(p.x(), p.y())) return false;
  keys.push_back("menu:m");
  return true;
}
}  // namespace

void synapsePics(std::map<std::string, InstPic>& o) {
  InstPic p{250, snpsPaint, snpsHandles};
  p.tap = snpsTap;
  p.move = snpsMove;
  p.told = snpsTold;
  o["snps"] = p;
}
}  // namespace fn::dev
