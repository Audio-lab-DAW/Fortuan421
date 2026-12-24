// Fortuan Native: the measuring devices' pictures (24 Dec 2026): Spectrum, Loudness, Tuner and the nine views of the Meter.
// What they show is measured by the sound engine and kept in a Gauge (gauge.h). Each picture has two parts: paint() draws
// what stands still (scales, names), kept as an image; live() draws the values over it, at most 30 times a second and only
// while sound passes. What you can take hold of: the range and the level scale (the two bars beside a spectrum), its slope,
// how the held peak falls, the loudness you aim for, the peak limit, the Tuner's reference and its Transpose.
#include <algorithm>
#include <array>
#include <cmath>

#include "core/safe_text.h"
#include "devices/gauge.h"
#include "devices/inst_pics_kit.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkImage.h"
#include "include/core/SkSamplingOptions.h"
#include "scene.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {
constexpr SkColor kGood = kTone, kHigh = kBand[1], kFar = kBand[0];
constexpr float kDim = .45f;
const Gauge& gaugeOf(const PicArgs& a) {
  static const Gauge nothing{};
  return a.gauge ? *a.gauge : nothing;
}

// ------------------------------------------------------------------------------------------------- text that runs
// Values change up to 30 times a second: set straight with a font, digits in cells of one width, no paragraph.
bool plain(const std::string& s) { return std::all_of(s.begin(), s.end(), [](unsigned char ch) { return ch < 128; }); }
float says(SkCanvas* c, const PicArgs& a, const std::string& s, float x, float y, SkColor col, float size, int align = 0, int weight = 400) {
  if (!a.text || s.empty()) return 0;
  const SkFont f = a.text->inter(weight, size);
  const SkPaint ink = fill(col);
  if (!plain(s) || s.find_first_of("0123456789") == std::string::npos) {
    const float w = utf8::width(f, s);
    utf8::draw(c, s, x - (align == 1 ? w / 2 : align == 2 ? w : 0), y, f, ink);
    return w;
  }
  // word by word: drawDigits gives a space the width of a digit, too much between words
  const float gap = utf8::width(f, " ");
  float w = -gap;
  for (int turn = 0; turn < 2; ++turn) {  // first how wide it is, then the ink
    if (turn) x -= align == 1 ? w / 2 : align == 2 ? w : 0;
    for (size_t i = 0; i <= s.size();) {
      const size_t e = std::min(s.find(' ', i), s.size());
      const std::string_view word(s.data() + i, e - i);
      if (turn) { utf8::drawDigits(c, word, x, y, f, ink); x += utf8::digitsWidth(f, word) + gap; }
      else w += utf8::digitsWidth(f, word) + gap;
      i = e + 1;
    }
  }
  return w;
}
const std::string kNothing = "\xE2\x80\x93";
std::string loudText(float v) { return v > -69 ? fmt("%.1f", v) : kNothing; }
std::string dbText(float v) { return v > -89 ? fmt("%.1f", v) : kNothing; }
std::string tunerNote(int p) {  // as tuners and the label "A4 reference" name them: A4 = 69
  static const char* N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  return N[((p % 12) + 12) % 12];
}
std::string octaveOf(int p) { return std::to_string((int)std::floor(p / 12.) - 1); }

void box(SkCanvas* c, float l, float t, float r, float b, const SkPaint& p, float round = 3) { c->drawRRect(cornered(SkRect::MakeLTRB(l, t, r, b), round), p); }
void block(SkCanvas* c, float l, float t, float r, float b, SkColor col) { if (r > l && b > t) c->drawRect(SkRect::MakeLTRB(l, t, r, b), fill(col)); }

// a small word to click
struct Chip { SkRect r; const char* says; };
bool in(const SkRect& r, SkPoint p) { return SkRect(r).makeOutset(3, 3).contains(p.x(), p.y()); }
void chip(SkCanvas* c, const PicArgs& a, const PicUi& u, const Chip& q, SkColor col = SK_ColorWHITE) {
  const bool over = in(q.r, u.at);
  c->drawRRect(cornered(q.r, 4), fill(withAlpha(col, over ? .22f : .09f)));
  says(c, a, q.says, q.r.centerX(), q.r.centerY() + 3.2f, withAlpha(col, over ? 1 : .75f), 9, 1);
}

// ------------------------------------------------------------------------------------------------- a spectrum
struct SpecBox {
  float L, T, R, B;
  double lo, hi, top, floor, slope;
  bool bars = false;  // with the two bars that zoom: range under it, levels beside it
  float x(double hz) const { return L + (R - L) * (float)(std::log(hz / lo) / std::log(hi / lo)); }
  double hz(float px) const { return lo * std::pow(hi / lo, clampd((px - L) / (R - L), 0, 1)); }
  float y(double db) const { return B - (B - T) * (float)clampd((db - floor) / (top - floor), 0, 1); }
  double db(float py) const { return floor + (top - floor) * (B - py) / (B - T); }
  // the bar under it: 20 Hz to 22 kHz whatever the range is
  static constexpr double kLo = 20, kHi = 22000;
  float barY() const { return B + 25; }
  float bx(double f) const { return L + (R - L) * (float)(std::log(f / kLo) / std::log(kHi / kLo)); }
  double bhz(float px) const { return kLo * std::pow(kHi / kLo, clampd((px - L) / (R - L), 0, 1)); }
  // the bar beside it: 6 to -120 dB
  static constexpr double kTop = 6, kFloor = -120;
  static constexpr float kBarX = 8;
  float by(double v) const { return T + (B - T) * (float)((kTop - v) / (kTop - kFloor)); }
  double bdb(float py) const { return kTop - (kTop - kFloor) * clampd((py - T) / (B - T), 0, 1); }
  // the slope as a line through the middle of the plot; what the picture lifts to the right
  float midX() const { return (L + R) / 2; }
  float midY() const { return T + (B - T) * .55f; }
  double midHz() const { return std::sqrt(lo * hi); }
  float handX() const { return (float)std::min<double>(R - 34, x(std::min(hi, midHz() * 8))); }
  double handOct() const { return std::log2(hz(handX()) / midHz()); }
  float perDb() const { return (B - T) / (float)(top - floor); }
  float handY() const { return std::max(T + 8, midY() - (float)(slope * handOct()) * perDb()); }
};

SpecBox specBox(const V& v, SkSize z) {  // the Spectrum
  SpecBox S{38, 26, z.width() - 24, z.height() - 40, v("lo", 20), v("hi", 20000), v("top", -6), v("floor", -96), v("slope", 3), true};
  S.hi = std::max(S.hi, S.lo * 2);
  S.top = std::max(S.top, S.floor + 12);
  return S;
}

std::string hzShort(double f) { return f >= 1000 ? fmt(std::fmod(f, 1000) ? "%.1fk" : "%.0fk", f / 1000) : fmt("%.0f", f); }

void specGrid(SkCanvas* c, const PicArgs& a, const SpecBox& S, bool names = true) {
  block(c, S.L, S.T, S.R, S.B, white(.025f));
  const bool fine = S.hi / S.lo <= 40;
  float last = -100;
  for (double dec = 10; dec <= 10000; dec *= 10)
    for (int m = 1; m < 10; ++m) {
      const double f = dec * m;
      if (f < S.lo * .999 || f > S.hi * 1.001) continue;
      const float px = S.x(f);
      vline(c, px, S.T, S.B, stroke(white(m == 1 ? .13f : .045f), 1));
      const bool said = m == 1 || m == 2 || m == 5 || (fine && (m == 3 || m == 4 || m == 6 || m == 8));
      if (names && said && px - last > 26 && px < S.R - 8) { text(c, a, hzShort(f), px, S.B + 11, white(m == 1 ? .55f : .35f), 8, 1); last = px; }
    }
  const double by = S.top - S.floor > 66 ? 24 : 12;
  for (double q = std::ceil(S.floor / by) * by; q <= S.top; q += by) {
    if (q <= S.floor || q > S.top - 1) continue;
    hline(c, S.y(q), S.L, S.R, stroke(white(q == 0 ? .16f : .06f), 1));
    if (names) text(c, a, fmt("%.0f", q), S.L - 4, S.y(q) + 3, white(.35f), 8, 2);
  }
  if (!S.bars) return;
  auto rail = [&](SkRect all, SkRect on) {
    c->drawRoundRect(all, 2, 2, fill(white(.08f)));
    c->drawRoundRect(on, 2, 2, fill(withAlpha(a.col, .45f)));
  };
  rail(SkRect::MakeLTRB(S.L, S.barY() - 2, S.R, S.barY() + 2), SkRect::MakeLTRB(S.bx(S.lo), S.barY() - 2, S.bx(S.hi), S.barY() + 2));
  rail(SkRect::MakeLTRB(S.kBarX - 2, S.T, S.kBarX + 2, S.B), SkRect::MakeLTRB(S.kBarX - 2, S.by(S.top), S.kBarX + 2, S.by(S.floor)));
}

// the line of the slope and, at the right edge, how far the held peak falls in a second
void specMarks(SkCanvas* c, const PicArgs& a, const SpecBox& S, bool hold, double fall) {
  const float x0 = 2 * S.midX() - S.handX(), y0 = 2 * S.midY() - S.handY();
  c->drawLine(std::max(S.L, x0), std::min(S.B, y0), S.handX(), S.handY(), stroke(withAlpha(kSoft, .35f), 1, true));
  if (!hold) return;
  const float x = S.R - 10, y = S.T + 6 + (float)fall / 180 * 56;
  c->drawLine(x - 5, S.T + 4, x + 5, S.T + 4, stroke(white(.5f), 1));
  c->drawLine(x, S.T + 4, x, y, stroke(white(.3f), 1, true, 2, 2));
}

SkPath specPath(const std::vector<float>& db, double lo, double hi, const SpecBox& S, float& x0, float& x1) {
  SkPathBuilder b;
  const int n = (int)db.size();
  const float a = S.x(lo), e = S.x(hi);
  const double oct0 = std::log2(lo / 1000), octs = std::log2(hi / lo);
  bool on = false;
  for (int i = 0; i < n; ++i) {
    const float u = i / (float)(n - 1), px = a + (e - a) * u;
    if (px < S.L - 1 || px > S.R + 1) continue;
    const float py = S.y(db[(size_t)i] + S.slope * (oct0 + octs * u));
    if (on) b.lineTo(px, py); else { b.moveTo(px, py); x0 = px; }
    x1 = px;
    on = true;
  }
  return b.detach();
}

void specLive(SkCanvas* c, const PicArgs& a, const Gauge& g, const SpecBox& S, bool hold) {
  c->save();
  c->clipRect(SkRect::MakeLTRB(S.L, S.T, S.R, S.B));
  float x0 = S.L, x1 = S.R;
  if (g.db.size() > 1 && *std::max_element(g.db.begin(), g.db.end()) > Gauge::kNone) {
    const SkPath p = specPath(g.db, g.lo, g.hi, S, x0, x1);
    SkPathBuilder f(p);
    f.lineTo(x1, S.B).lineTo(x0, S.B).close();
    c->drawPath(f.detach(), down(S.T, S.B, withAlpha(a.col, .34f), withAlpha(a.col, .06f)));
    if (hold && !g.held.empty()) c->drawPath(specPath(g.held, g.lo, g.hi, S, x0, x1), stroke(white(.4f), 1));
    c->drawPath(p, stroke(a.col, 1.5f));
  }
  if (g.kept.size() > 1) c->drawPath(specPath(g.kept, g.keptLo, g.keptHi, S, x0, x1), stroke(withAlpha(kAmber, .9f), 1.2f, true, 4, 3));
  c->restore();
}

// the names of the strongest peaks over the curve, with the cents they are off: green = in the song's key, amber = outside
void specNotes(SkCanvas* c, const PicArgs& a, const Gauge& g, const SpecBox& S) {
  const int key = picKeyRoot() < 0 ? 0 : fm::scene::rot12(fm::scene::scaleBits(picKeyScale()), picKeyRoot());
  std::vector<Gauge::Top> all = g.tops;
  std::sort(all.begin(), all.end(), [](const Gauge::Top& x, const Gauge::Top& y) { return x.age > y.age; });  // the one that is there longest keeps its place
  std::vector<SkRect> taken;
  int said = 0;
  for (const Gauge::Top& t : all) {
    if (t.age < .15f || t.hz < S.lo || t.hz > S.hi || said == 5) continue;
    const int cents = (int)std::lround((69 + 12 * std::log2(t.hz / 440) - t.note) * 100);
    const float x = S.x(t.hz);
    float y = std::max(S.T + 10, S.y(t.db + S.slope * std::log2(t.hz / 1000)) - 7);
    const std::string more = std::abs(cents) < 10 ? "" : fmt("%+d", cents);
    const float w = 13 + (more.empty() ? 0 : 15.f);
    if (std::fabs(S.handX() - (x + w / 2 - 6)) < w / 2 + 12 && std::fabs(S.handY() - (y - 4)) < 14) y = std::max(S.T + 10, S.handY() - 10);  // over the slope's dot
    const SkRect r = SkRect::MakeLTRB(x - 9, y - 9, x - 9 + w + 5, y + 2);
    if (r.right() > S.R || std::any_of(taken.begin(), taken.end(), [&](const SkRect& q) { return SkRect::Intersects(q, r); })) continue;
    taken.push_back(r);
    ++said;
    const float see = std::min(1.f, (t.age - .15f) / .2f) * std::clamp(1 - t.gone / .35f, 0.f, 1.f);
    const SkColor col = !key ? SK_ColorWHITE : key >> (((t.note % 12) + 12) % 12) & 1 ? kGood : kHigh;
    const float at = x - 7 + says(c, a, noteName(t.note), x - 7, y, withAlpha(col, .95f * see), 9, 0, 600);
    if (!more.empty()) says(c, a, more, at + 2, y, white(.5f * see), 7.5f);
  }
}

std::string pitchText(double hz) {  // "55.0 Hz · A0", the note named as in the piano roll
  const int n = (int)std::lround(69 + 12 * std::log2(hz / 440));
  return (hz >= 1000 ? fmt("%.2f kHz", hz / 1000) : fmt("%.1f Hz", hz)) + " \xC2\xB7 " + noteName(n);
}

// the loudest pitch as a dot on the curve; its reading, or the one under the pointer
void specReading(SkCanvas* c, const PicArgs& a, const PicUi& u, const Gauge& g, const SpecBox& S, float x, float y) {
  if (u.at.x() >= S.L && u.at.x() <= S.R && u.at.y() >= S.T && u.at.y() <= S.B) {
    const double f = S.hz(u.at.x());
    vline(c, u.at.x(), S.T, S.B, stroke(white(.35f), 1));
    hline(c, u.at.y(), S.L, S.R, stroke(white(.15f), 1));
    std::string s = pitchText(f);
    if (g.db.size() > 1 && f >= g.lo && f <= g.hi) {
      const float v = g.db[(size_t)std::lround(std::log(f / g.lo) / std::log(g.hi / g.lo) * (g.db.size() - 1))];
      if (v > -140) s += fmt(" \xC2\xB7 %.1f dB", v);
    }
    says(c, a, s, x, y, white(.9f), 10, 0, 600);
    return;
  }
  const double f = g.loudestHz();
  if (!(f > 0)) return;
  const float v = g.db[(size_t)g.loudest()], py = S.y(v + S.slope * std::log2(f / 1000));
  if (py < S.B - 2) c->drawCircle(S.x(f), py, 2.6f, fill(SK_ColorWHITE));
  const float w = says(c, a, "Loudest", x, y, white(kDim), 9.5f);
  says(c, a, pitchText(f) + fmt(" \xC2\xB7 %.1f dB", v), x + w + 6, y, white(.9f), 10, 0, 600);
}

void waiting(SkCanvas* c, const PicArgs& a, float x, float y) { says(c, a, "Press play to measure", x, y, white(kDim), 10.5f, 1); }

Chip keepChip(const Gauge* g, float right) {
  return {SkRect::MakeXYWH(right - 58, 5, 58, 15), g && !g->kept.empty() ? "Clear line" : "Keep line"};
}
bool peakOn(const V& v, const char* k) { const std::string s = v.text(k, "1"); return s == "1" || s == "true"; }

void rangeHandles(const DeviceDef& d, const SpecBox& S, std::vector<PicHandle>& o) {
  o.push_back(handle("lo", S.bx(S.lo), S.barY(), SK_ColorWHITE, "From " + hzText(S.lo), {"lo"}, [S, a = lo(d, "lo", 20), b = hi(d, "lo", 1000)](DeviceState& s, SkPoint p, SkPoint) {
    s.v["lo"] = clampd(S.bhz(p.x()), a, b);
  }));
  o.push_back(handle("hi", S.bx(S.hi), S.barY(), SK_ColorWHITE, "Up to " + hzText(S.hi), {"hi"}, [S, a = lo(d, "hi", 2000), b = hi(d, "hi", 22000)](DeviceState& s, SkPoint p, SkPoint) {
    s.v["hi"] = clampd(S.bhz(p.x()), a, b);
  }));
}
void slopeHandle(const DeviceDef& d, const SpecBox& S, std::vector<PicHandle>& o) {
  o.push_back(handle("slope", S.handX(), S.handY(), kSoft, fmt("Slope %.1f dB per octave", S.slope), {"slope"}, [S, a = lo(d, "slope", 0), b = hi(d, "slope", 9)](DeviceState& s, SkPoint p, SkPoint) {
    s.v["slope"] = clampd((S.midY() - p.y()) / (S.handOct() * S.perDb()), a, b);
  }));
}
void fallHandle(const DeviceDef& d, const V& v, const SpecBox& S, std::vector<PicHandle>& o) {
  const double f = v("decay", .35);
  o.push_back(handle("decay", S.R - 10, S.T + 6 + (float)(f / 3) * 56, SK_ColorWHITE, f > 0 ? fmt("Peak falls %.0f dB a second", f * 60) : std::string("Peak stays"), {"decay"},
                     [S, a = lo(d, "decay", 0), b = hi(d, "decay", 3)](DeviceState& s, SkPoint p, SkPoint) { s.v["decay"] = clampd((p.y() - S.T - 6) / 56 * 3, a, b); }));
}

// ================================================================================================= Spectrum
void specLiveAll(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi& u) {
  V v{a.d, a.s};
  const SpecBox S = specBox(v, z);
  const Gauge& g = gaugeOf(a);
  specLive(c, a, g, S, peakOn(v, "peak"));
  specNotes(c, a, g, S);
  if (g.db.empty()) waiting(c, a, (S.L + S.R) / 2, (S.T + S.B) / 2);
  specReading(c, a, u, g, S, 8, 16);
  if (!g.db.empty()) chip(c, a, u, keepChip(&g, z.width() - 54), kAmber);
}
void specPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi& u) {
  V v{a.d, a.s};
  const SpecBox S = specBox(v, z);
  specGrid(c, a, S);
  specMarks(c, a, S, peakOn(v, "peak"), v("decay", .35) * 60);
  if (!a.under) specLiveAll(c, z, a, u);
}
void specHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const SpecBox S = specBox(v, z);
  o.push_back(handle("top", S.kBarX, S.by(S.top), SK_ColorWHITE, fmt("Top %.0f dB", S.top), {"top"}, [S, a = lo(d, "top", -60), b = hi(d, "top", 6)](DeviceState& s, SkPoint p, SkPoint) {
    s.v["top"] = clampd(std::max(S.bdb(p.y()), S.floor + 12), a, b);
  }));
  o.push_back(handle("floor", S.kBarX, S.by(S.floor), SK_ColorWHITE, fmt("Floor %.0f dB", S.floor), {"floor"}, [S, a = lo(d, "floor", -120), b = hi(d, "floor", -40)](DeviceState& s, SkPoint p, SkPoint) {
    s.v["floor"] = clampd(std::min(S.bdb(p.y()), S.top - 12), a, b);
  }));
  slopeHandle(d, S, o);
  rangeHandles(d, S, o);
  if (peakOn(v, "peak")) fallHandle(d, v, S, o);
}
bool keepTap(const DeviceState& s, const Chip& q, SkPoint p) {
  Gauge* g = gauges().find(s.id);
  if (!g || g->db.empty() || !in(q.r, p)) return false;
  if (g->kept.empty()) g->keep(); else g->letGo();
  return true;
}
bool specTap(const DeviceDef&, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>&) { return keepTap(s, keepChip(nullptr, z.width() - 54), p); }

// ================================================================================================= loudness: the pieces
struct Status { std::string says; SkColor col; std::string more; };
Status statusOf(const Gauge& g, const GaugeTarget& t) {
  if (!(g.last.I > -69)) return {"Waiting for sound", white(kDim), ""};
  const double d = g.last.I - t.lufs;
  if (std::fabs(d) <= t.within) return {"On target", kGood, fmt("%s %.0f LUFS", t.name.c_str(), t.lufs)};
  if (d > 0) return {fmt("Over by %.1f LU", d), d > 3 ? kFar : kHigh, t.stream ? fmt("%s turns it down %.1f dB", t.name.c_str(), d) : "Louder than the target"};
  return {fmt("Under by %.1f LU", -d), kSoft, t.stream ? "May play quieter than others" : "Quieter than the target"};
}
// Spotify asks for more room when a song is louder than its target
double limitNow(const Gauge& g, const GaugeTarget& t) { return t.key == "spot" && g.last.I > -14 ? -2 : t.peak; }

constexpr double kLoudLo = -40;
struct HistBox {
  float L, T, R, B;
  float y(double lufs) const { return B - (B - T) * (float)clampd((lufs - kLoudLo) / -kLoudLo, 0, 1); }
  double lufs(float py) const { return kLoudLo + (B - py) / (B - T) * -kLoudLo; }
};
void histGrid(SkCanvas* c, const PicArgs& a, const HistBox& H, const GaugeTarget& t, bool names) {
  block(c, H.L, H.T, H.R, H.B, white(.025f));
  for (int q = 0; q >= -40; q -= 10) {
    if (q < 0 && q > -40) hline(c, H.y(q), H.L, H.R, stroke(white(.07f), 1));
    if (names && q > -40) text(c, a, std::to_string(q), H.L - 4, H.y(q) + (q ? 3 : 7), white(.35f), 8, 2);
  }
  block(c, H.L, H.y(t.lufs + t.within), H.R, H.y(t.lufs - t.within), withAlpha(kGood, .16f));
  hline(c, H.y(t.lufs), H.L, H.R, stroke(withAlpha(kGood, .8f), 1));
}
// momentary faint, short-term over it, the integrated value as a dashed line; the last minute, or everything since the reset
void histLive(SkCanvas* c, const PicArgs& a, const Gauge& g, const HistBox& H) {
  const int n = g.history, span = std::max(600, n), w = (int)(H.R - H.L);
  if (n > 1) {
    c->save();
    c->clipRect(SkRect::MakeLTRB(H.L, H.T, H.R, H.B));
    const int every = std::max(1, span / std::max(1, w));  // several readings on one point: the loudest
    for (int pass = 0; pass < 2; ++pass) {
      SkPathBuilder b;
      bool on = false;
      for (int k = 0; k < n; k += every) {
        float v = -90;
        for (int q = k; q < std::min(n, k + every); ++q) v = std::max(v, pass ? g.shortTerm(q) : g.momentary(q));
        if (v < -69) { on = false; continue; }
        const float px = H.R - (H.R - H.L) * k / (float)span, py = H.y(v);
        if (on) b.lineTo(px, py); else b.moveTo(px, py);
        on = true;
      }
      c->drawPath(b.detach(), stroke(pass ? SK_ColorWHITE : withAlpha(a.col, .55f), pass ? 1.5f : 1));
    }
    if (g.last.I > -69) hline(c, H.y(g.last.I), H.L, H.R, stroke(withAlpha(kAmber, .9f), 1, true, 4, 3));
    c->restore();
  }
  says(c, a, span > 600 ? fmt("%.1f min", span / 600.) : "1 min", H.L + 3, H.B - 4, white(.3f), 8);
}

struct PeakBox {  // -24 .. +3 dBTP
  float L, T, R, B;
  float y(double v) const { return B - (B - T) * (float)clampd((v + 24) / 27, 0, 1); }
  double db(float py) const { return (B - py) / (B - T) * 27 - 24; }
};
void peakGrid(SkCanvas* c, const PeakBox& P, double limit) {
  const float w = (P.R - P.L - 3) / 2;
  for (int i = 0; i < 2; ++i) block(c, P.L + i * (w + 3), P.T, P.L + i * (w + 3) + w, P.B, white(.06f));
  c->drawLine(P.L - 5, P.y(limit), P.R + 2, P.y(limit), stroke(kFar, 1.2f));
}
void peakLive(SkCanvas* c, const PicArgs& a, const Gauge& g, const PeakBox& P, double limit) {
  const float w = (P.R - P.L - 3) / 2, v[2] = {g.last.tpL, g.last.tpR};
  for (int i = 0; i < 2; ++i) {
    const float x = P.L + i * (w + 3);
    if (g.peak[i] > -24) block(c, x, P.y(g.peak[i]), x + w, P.B, withAlpha(g.peak[i] > limit ? kFar : a.col, .65f));
    if (v[i] > -24) block(c, x, P.y(v[i]) - 1, x + w, P.y(v[i]) + 1, v[i] > limit ? kFar : SK_ColorWHITE);  // the highest since the reset
  }
}

void scopeGrid(SkCanvas* c, const PicArgs& a, float x, float y, float r) {
  c->drawCircle(x, y, r, stroke(white(.12f), 1));
  const float q = r * .7071f;
  c->drawLine(x - q, y - q, x + q, y + q, stroke(white(.07f), 1));
  c->drawLine(x + q, y - q, x - q, y + q, stroke(white(.07f), 1));
  c->drawLine(x, y - r, x, y + r, stroke(white(.07f), 1));
  text(c, a, "L", x - q - 3, y - q - 1, white(.4f), 8, 2);
  text(c, a, "R", x + q + 3, y - q - 1, white(.4f), 8);
}
// an upright line = mono; left and right lie on the diagonals
void scopeLive(SkCanvas* c, const PicArgs& a, const Gauge& g, float x, float y, float r) {
  for (int k = Gauge::kTrail - 1; k >= 0; --k) {
    const auto& d = g.dots(k);
    if (d.empty()) continue;
    std::vector<SkPoint> p;
    p.reserve(d.size() / 2);
    for (size_t i = 0; i + 1 < d.size(); i += 2) {
      float sx = (d[i + 1] - d[i]) * .7071f, sy = (d[i] + d[i + 1]) * .7071f;
      if (sx * sx + sy * sy < 1e-8f) continue;
      const float len = std::sqrt(sx * sx + sy * sy);
      if (len > 1) { sx /= len; sy /= len; }
      p.push_back({x + sx * r, y - sy * r});
    }
    SkPaint q = stroke(withAlpha(a.col, .85f - .3f * k), 1.7f);
    q.setStrokeCap(SkPaint::kRound_Cap);
    if (!p.empty()) c->drawPoints(SkCanvas::kPoints_PointMode, {p.data(), p.size()}, q);
  }
}

void corrGrid(SkCanvas* c, const PicArgs& a, float x0, float x1, float y, bool name = true) {
  if (name) text(c, a, "Correlation", x0, y - 5, white(kDim), x1 - x0 < 90 ? 8 : 9);
  block(c, x0, y, (x0 + x1) / 2, y + 6, withAlpha(kFar, .18f));
  block(c, (x0 + x1) / 2, y, x1, y + 6, white(.08f));
}
void corrLive(SkCanvas* c, const PicArgs& a, const Gauge& g, float x0, float x1, float y, bool number = true) {
  if (!g.live && std::fabs(g.corr) < .01f) return;
  auto X = [&](float v) { return x0 + (x1 - x0) * (std::clamp(v, -1.f, 1.f) + 1) / 2; };
  const float v = g.corr;
  block(c, std::min(X(0), X(v)), y, std::max(X(0), X(v)), y + 6, v < 0 ? kFar : kGood);
  block(c, X(v) - 1, y - 2, X(v) + 1, y + 8, SK_ColorWHITE);
  if (g.live) block(c, X(g.corrLow), y, X(g.corrLow) + 1, y + 6, white(.55f));
  if (number) says(c, a, fmt("%+.2f", v), x1, y - 5, v < 0 ? kFar : white(.9f), x1 - x0 < 90 ? 8.5f : 9.5f, 2, 600);
}

const char* kBandNames[4] = {"Low", "Low mid", "High mid", "High"};
void widthGrid(SkCanvas* c, const PicArgs& a, float x0, float x1, float y, float step) {
  for (int b = 0; b < 4; ++b) {
    text(c, a, kBandNames[b], x0, y + b * step + 6.5f, white(kDim), 8.5f);
    block(c, x0 + 42, y + b * step, x1, y + b * step + 6, white(.07f));
  }
}
void widthLive(SkCanvas* c, const Gauge& g, float x0, float x1, float y, float step) {
  for (int b = 0; b < 4; ++b) {
    float side = 0;
    const float k = g.bandCorr(b, &side);
    if (k > 1.5f) continue;
    block(c, x0 + 42, y + b * step, x0 + 42 + std::max(2.f, (x1 - x0 - 42) * std::min(1.f, side * 2)), y + b * step + 6, k < 0 ? kFar : kSoft);
  }
}

Chip resetChip(float x, float y) { return {SkRect::MakeXYWH(x, y, 38, 14), "Reset"}; }

void targetTo(const DeviceDef& d, DeviceState& s, const double* lufs, const double* peak) {
  const GaugeTarget was = gaugeTarget(d, s);  // a ready-made target becomes the device's own one, from where it stood
  s.s["tgt"] = "custom";
  s.v["tlufs"] = clampd(lufs ? *lufs : was.lufs, lo(d, "tlufs", -30), hi(d, "tlufs", -5));
  s.v["ttp"] = clampd(peak ? *peak : was.peak, lo(d, "ttp", -6), hi(d, "ttp", 0));
}

// ================================================================================================= Loudness
struct LoudBox {
  HistBox H;
  PeakBox P;
  float gx, gy, gr;
  explicit LoudBox(SkSize z) {
    const float B = z.height() - 14;
    H = {34, 76, z.width() - 148, B};
    P = {z.width() - 48, 76, z.width() - 29, B};
    gr = 38; gx = z.width() - 100; gy = 76 + gr;
  }
};
const float kCols4[4] = {118, 174, 230, 284};
void loudLive(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi& u) {
  const Gauge& g = gaugeOf(a);
  const LoudBox G(z);
  const GaugeTarget t = gaugeTarget(a.d, a.s);
  const Status st = statusOf(g, t);
  const float w = says(c, a, loudText(g.last.I), 10, 47, g.last.I > -69 ? st.col : white(.9f), 26, 0, 600);
  says(c, a, "LUFS", 13 + w, 47, white(kDim), 9);
  says(c, a, st.says, 10, 62, st.col, 10.5f, 0, 600);
  auto cell = [&](int i, const std::string& v, const std::string& more, SkColor col = SK_ColorWHITE, SkColor under = white(.4f)) {
    says(c, a, v, kCols4[i], 34, withAlpha(col, .95f), 15, 0, 600);
    says(c, a, more, kCols4[i], 47, under, 8.5f);
  };
  cell(0, loudText(g.last.M), g.maxM > -69 ? fmt("max %.1f", g.maxM) : "");
  cell(1, loudText(g.last.S), g.maxS > -69 ? fmt("max %.1f", g.maxS) : "");
  cell(2, g.last.I > -69 ? fmt("%.1f", g.last.lra) : kNothing, g.last.I > -69 && g.settling() ? "settling" : "LU");
  const bool over = g.truePeak() > t.peak;
  cell(3, dbText(g.truePeak()), over ? fmt("over %.1f dBTP", t.peak) : "dBTP", over ? kFar : SK_ColorWHITE, over ? kFar : white(.4f));
  histLive(c, a, g, G.H);
  if (!g.history) waiting(c, a, (G.H.L + G.H.R) / 2, G.H.T + 22);
  scopeLive(c, a, g, G.gx, G.gy, G.gr);
  corrLive(c, a, g, G.gx - G.gr, G.gx + G.gr, G.H.B - 6);
  peakLive(c, a, g, G.P, t.peak);
  if (g.history) chip(c, a, u, resetChip(62, 5));
}
void loudPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi& u) {
  const LoudBox G(z);
  const GaugeTarget t = gaugeTarget(a.d, a.s);
  text(c, a, "Integrated", 10, 15, white(kDim), 9);
  const char* names[4] = {"Momentary", "Short-term", "Range", "True peak"};
  for (int i = 0; i < 4; ++i) text(c, a, names[i], kCols4[i], 15, white(kDim), 9);
  histGrid(c, a, G.H, t, true);
  scopeGrid(c, a, G.gx, G.gy, G.gr);
  corrGrid(c, a, G.gx - G.gr, G.gx + G.gr, G.H.B - 6);
  peakGrid(c, G.P, t.peak);
  if (!a.under) loudLive(c, z, a, u);
}
void loudHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const LoudBox G(z);
  const double t = v("target", -14), p = v("tpmax", -1);
  o.push_back(handle("target", G.H.R, G.H.y(t), kGood, fmt("Target %.1f LUFS", t), {"target"}, [H = G.H, a = lo(d, "target", -30), b = hi(d, "target", -5)](DeviceState& s, SkPoint p, SkPoint) {
    s.v["target"] = clampd(H.lufs(p.y()), a, b);
  }));
  o.push_back(handle("tpmax", G.P.L - 5, G.P.y(p), kFar, fmt("Peak limit %.1f dBTP", p), {"tpmax"}, [P = G.P, a = lo(d, "tpmax", -6), b = hi(d, "tpmax", 0)](DeviceState& s, SkPoint p, SkPoint) {
    s.v["tpmax"] = clampd(P.db(p.y()), a, b);
  }));
}
bool resetTap(const DeviceState& s, const Chip& q, SkPoint p) {
  const Gauge* g = gauges().find(s.id);
  if (!g || !g->history || !in(q.r, p)) return false;
  gauges().reset(s.id);
  return true;
}
bool loudTap(const DeviceDef&, DeviceState& s, SkSize, SkPoint p, std::vector<std::string>&) { return resetTap(s, resetChip(62, 5), p); }

// ================================================================================================= Meter
const Chip kBack = {SkRect::MakeXYWH(8, 5, 58, 15), "Overview"};
constexpr float kTitleY = 16.5f;
std::string viewOf(const DeviceState& s) {
  auto it = s.s.find("view");
  return it == s.s.end() || it->second.empty() ? "over" : it->second;
}
SpecBox meterSpec(const V& v, SkSize z, const std::string& view) {
  const double sl = v("slope", 4.5);
  if (view == "over") return {150, 108, 288, z.height() - 10, 20, 20000, -12, -96, sl};
  if (view == "low") return {34, 28, z.width() - 162, z.height() - 22, 20, 200, 0, -72, sl};
  SpecBox S{38, 26, z.width() - 24, z.height() - 40, v("lo", 20), v("hi", 20000), -6, -96, sl, false};
  S.hi = std::max(S.hi, S.lo * 2);
  return S;
}
struct MeterBox {
  HistBox H{};
  PeakBox P{};
  float sx = 0, sy = 0, sr = 0;  // the stereo picture
  MeterBox(SkSize z, const std::string& view) {
    const float R = z.width() - 24, B = z.height() - 10;
    if (view == "over") { H = {150, 8, 288, 96}; sx = 352; sy = 50; sr = 38; }
    if (view == "loud") H = {184, 28, R - 62, B - 4};
    if (view == "lev") P = {36, 28, 82, B - 14};
    if (view == "st") { sr = (B - 28) / 2; sx = 24 + sr; sy = 28 + sr; }
  }
};
const std::pair<const char*, SkRect> kTiles[] = {{"lev", SkRect::MakeLTRB(6, 74, 142, 194)}, {"loud", SkRect::MakeLTRB(146, 4, 292, 100)},
                                                 {"spec", SkRect::MakeLTRB(146, 104, 292, 196)}, {"st", SkRect::MakeLTRB(298, 4, 414, 196)}};

// name left, value right
void row(SkCanvas* c, const PicArgs& a, float x0, float x1, float y, const std::string& v, SkColor col = SK_ColorWHITE) { says(c, a, v, x1, y, withAlpha(col, .95f), 10.5f, 2, 600); (void)x0; }
void rowName(SkCanvas* c, const PicArgs& a, float x0, float y, const char* n) { text(c, a, n, x0, y, white(kDim), 9); }

constexpr double kLevLo = -60;
float levY(const PeakBox& P, double v) { return P.B - (P.B - P.T) * (float)clampd((v - kLevLo) / -kLevLo, 0, 1); }
double levDb(const PeakBox& P, float py) { return kLevLo + (P.B - py) / (P.B - P.T) * -kLevLo; }

struct WaveBox { float L, T, R, B; float mid() const { return (T + B) / 2; } float half() const { return (B - T) / 2; } };
WaveBox waveBox(SkSize z) { return {22, 28, z.width() - 24, z.height() - 14}; }  // four seconds, a pixel for 10 ms

const std::array<SkColor, 256>& heat(SkColor col) {  // from the glass through the device's colour to white
  static std::map<SkColor, std::array<SkColor, 256>> all;
  auto it = all.find(col);
  if (it != all.end()) return it->second;
  auto& t = all[col];
  auto mix = [](SkColor a, SkColor b, float k) {
    auto m = [&](int x, int y) { return (U8CPU)std::lround(x + (y - x) * k); };
    return SkColorSetRGB(m(SkColorGetR(a), SkColorGetR(b)), m(SkColorGetG(a), SkColorGetG(b)), m(SkColorGetB(a), SkColorGetB(b)));
  };
  const SkColor dark = wellGround(0xff07080c);
  for (int i = 0; i < 256; ++i) t[(size_t)i] = i < 150 ? mix(dark, col, i / 150.f) : mix(col, SK_ColorWHITE, (i - 150) / 105.f);
  return t;
}

void meterLive(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi& u) {
  const Gauge& g = gaugeOf(a);
  V v{a.d, a.s};
  const std::string view = viewOf(a.s);
  const MeterBox M(z, view);
  const GaugeTarget t = gaugeTarget(a.d, a.s);
  const Status st = statusOf(g, t);
  const double limit = limitNow(g, t);
  const float R = z.width() - 24;
  const SkColor main = g.last.I > -69 ? st.col : white(.9f), peakCol = g.truePeak() > limit ? kFar : SK_ColorWHITE;
  if (view != "over") chip(c, a, u, kBack);

  if (view == "over") {
    for (auto& [k, r] : kTiles) if (r.contains(u.at.x(), u.at.y())) c->drawRRect(cornered(r, 5), fill(white(.05f)));  // a click opens it
    const float w = says(c, a, loudText(g.last.I), 10, 41, main, 27, 0, 600);
    says(c, a, "LUFS", 13 + w, 41, white(kDim), 9);
    says(c, a, st.says, 10, 56, st.col, 10.5f, 0, 600);
    says(c, a, st.more, 10, 68, white(.4f), 8);
    float y = 88;
    auto line = [&](const std::string& s, SkColor col = SK_ColorWHITE) { row(c, a, 10, 136, y, s, col); y += 14.5f; };
    line(loudText(g.last.S));
    line(loudText(g.last.M));
    line(dbText(g.truePeak()), peakCol);
    line(g.last.I > -69 ? fmt("%.1f", g.last.lra) : kNothing, g.settling() ? flatPage(0x73ffffff) : SK_ColorWHITE);
    line(g.plr() > 0 ? fmt("%.1f", g.plr()) : kNothing);
    line(g.psr > 0 ? fmt("%.1f", g.psr) : kNothing, g.psr > 0 && g.psr < 6 ? kHigh : SK_ColorWHITE);
    histLive(c, a, g, M.H);
    specLive(c, a, g, meterSpec(v, z, view), peakOn(v, "hold"));
    scopeLive(c, a, g, M.sx, M.sy, M.sr);
    corrLive(c, a, g, 304, 408, 106);
    widthLive(c, g, 304, 408, 128, 17);
    if (g.history) chip(c, a, u, resetChip(62, 5));
    if (!g.history && g.db.empty()) waiting(c, a, 219, 55);
    return;
  }
  if (view == "loud") {
    const float w = says(c, a, loudText(g.last.I), 10, 62, main, 28, 0, 600);
    says(c, a, "LUFS", 14 + w, 62, white(kDim), 9);
    says(c, a, st.says, 10, 78, st.col, 10.5f, 0, 600);
    says(c, a, st.more, 10, 90, white(.4f), 8.5f);
    float y = 108;
    auto line = [&](const std::string& s, SkColor col = SK_ColorWHITE) { row(c, a, 10, 156, y, s, col); y += 14; };
    line(loudText(g.last.S) + (g.maxS > -69 ? fmt("  max %.1f", g.maxS) : ""));
    line(loudText(g.last.M) + (g.maxM > -69 ? fmt("  max %.1f", g.maxM) : ""));
    line(dbText(g.truePeak()), peakCol);
    line(g.last.I > -69 ? fmt("%.1f", g.last.lra) + (g.settling() ? " settling" : "") : kNothing, g.settling() ? flatPage(0x73ffffff) : SK_ColorWHITE);
    line(g.plr() > 0 ? fmt("%.1f", g.plr()) : kNothing);
    line(g.psr > 0 ? fmt("%.1f", g.psr) : kNothing, g.psr > 0 && g.psr < 6 ? kHigh : SK_ColorWHITE);
    histLive(c, a, g, M.H);
    if (!g.history) waiting(c, a, (M.H.L + M.H.R) / 2, M.H.T + 30);
    for (int i = 0; i < 2; ++i) {  // momentary and short-term as bars
      const float x = R - 44 + i * 23, q = i ? g.last.S : g.last.M;
      const SkColor col = std::fabs(q - t.lufs) <= t.within ? kGood : q > t.lufs ? kHigh : a.col;
      if (q > -69) block(c, x, M.H.y(q), x + 18, M.H.B, withAlpha(col, .75f));
    }
    if (g.history) chip(c, a, u, resetChip(130, 5));
    return;
  }
  if (view == "lev") {
    const float w = (M.P.R - M.P.L - 4) / 2;
    for (int i = 0; i < 2; ++i) {
      const float x = M.P.L + i * (w + 4);
      if (g.peak[i] > kLevLo) block(c, x, levY(M.P, g.peak[i]), x + w, M.P.B, withAlpha(g.peak[i] > -.1f ? kFar : g.peak[i] > -6 ? kHigh : a.col, .5f));
      if (g.rms[i] > kLevLo) block(c, x + 3, levY(M.P, g.rms[i]), x + w - 3, M.P.B, g.rms[i] > -6 ? kHigh : kGood);
      if (g.hold[i] > kLevLo) block(c, x, levY(M.P, g.hold[i]) - 1, x + w, levY(M.P, g.hold[i]) + 1, g.hold[i] > -.1f ? kFar : SK_ColorWHITE);
    }
    auto two = [&](float y, float l, float r, double over) {
      says(c, a, dbText(l), 226, y, withAlpha(l > over ? kFar : SK_ColorWHITE, .95f), 10.5f, 2, 600);
      says(c, a, dbText(r), 268, y, withAlpha(r > over ? kFar : SK_ColorWHITE, .95f), 10.5f, 2, 600);
    };
    two(54, g.peak[0], g.peak[1], 0);
    two(69, g.rms[0], g.rms[1], 0);
    two(84, g.last.tpL, g.last.tpR, limit);
    row(c, a, 112, 268, 108, dbText(g.maxPeak), g.maxPeak > -.01f ? kFar : SK_ColorWHITE);
    row(c, a, 112, 268, 123, g.crest > 0 ? fmt("%.1f", g.crest) : kNothing);
    row(c, a, 112, 268, 138, g.psr > 0 ? fmt("%.1f", g.psr) : kNothing, g.psr > 0 && g.psr < 6 ? kHigh : SK_ColorWHITE);
    row(c, a, 112, 268, 153, g.plr() > 0 ? fmt("%.1f", g.plr()) : kNothing);
    if (g.maxPeak > -.01f) says(c, a, "Clipped: a sample reached full scale", 112, 176, kFar, 9.5f, 0, 600);
    else if (g.truePeak() > limit) says(c, a, fmt("Peaks over %.1f dBTP", limit), 112, 176, kFar, 9.5f, 0, 600);
    corrLive(c, a, g, 298, R, 54);
    const float bal = g.live ? g.rms[1] - g.rms[0] : 0, mid = (298 + R) / 2;
    says(c, a, std::fabs(bal) < .1f ? "Centre" : fmt("%s +%.1f dB", bal > 0 ? "R" : "L", std::fabs(bal)), R, 89, white(.9f), 9.5f, 2, 600);
    const float to = mid + (R - 298) / 2 * std::clamp(bal / 12, -1.f, 1.f);
    block(c, std::min(mid, to) - 1, 94, std::max(mid, to) + 1, 100, a.col);
    if (g.history) chip(c, a, u, resetChip(130, 5));
    else waiting(c, a, 190, 190);
    return;
  }
  if (view == "spec" || view == "low") {
    const SpecBox S = meterSpec(v, z, view);
    specLive(c, a, g, S, peakOn(v, "hold"));
    specNotes(c, a, g, S);
    if (g.db.empty()) waiting(c, a, (S.L + S.R) / 2, (S.T + S.B) / 2);
    specReading(c, a, u, g, S, 74, kTitleY);
    if (!g.db.empty()) chip(c, a, u, keepChip(&g, z.width() - 54), kAmber);
    if (view == "spec") return;
    const float x = S.R + 14, k = g.bandCorr(0);  // is the bass safe in mono?
    if (k > 1.5f) return;
    const SkColor col = k < 0 ? kFar : k >= .8f ? kGood : kHigh;
    says(c, a, fmt("%+.2f", k), x, 66, col, 22, 0, 600);
    says(c, a, k >= .8f ? "Safe in mono" : k < 0 ? "Cancels in mono" : "Too wide for a club", x, 82, col, 10, 0, 600);
    const float all = g.mid[0] + g.side[0];
    const float lost = 10 * std::log10(std::max(1e-9f, g.mid[0] / all));
    row(c, a, x, R, 104, fmt("%.1f dB", lost > -.05f ? 0 : lost));
    row(c, a, x, R, 119, fmt("%.0f %%", 100 * g.side[0] / all));
    corrLive(c, a, g, x, R, 150);
    return;
  }
  if (view == "sgram") {
    const SkRect r = SkRect::MakeLTRB(38, 28, R, z.height() - 14);
    const int n = (int)std::min<uint64_t>(g.cols, Gauge::kCols);
    if (n) {
      const auto& L = heat(a.col);
      SkBitmap bm;
      bm.allocN32Pixels(n, Gauge::kRows);
      for (int q = 0; q < n; ++q) {
        const uint8_t* s = g.col(g.cols - (uint64_t)n + (uint64_t)q);
        for (int i = 0; i < Gauge::kRows; ++i) *bm.getAddr32(q, Gauge::kRows - 1 - i) = SkPreMultiplyColor(L[s[i]]);
      }
      bm.setImmutable();
      const float w = r.width() * n / Gauge::kCols;
      c->drawImageRect(bm.asImage(), SkRect::MakeLTRB(r.right() - w, r.top(), r.right(), r.bottom()), SkSamplingOptions(SkFilterMode::kLinear));
    } else waiting(c, a, r.centerX(), r.centerY());
    const double f = g.loudestHz();
    if (f > 0) says(c, a, "Loudest " + pitchText(f), 150, kTitleY, white(.75f), 9.5f);
    return;
  }
  if (view == "st") {
    scopeLive(c, a, g, M.sx, M.sy, M.sr);
    if (!g.live && g.dots(0).empty()) waiting(c, a, M.sx, M.sy + 4);
    const float x = 206;
    corrLive(c, a, g, x, R, 44);
    const float bal = g.live ? g.rms[1] - g.rms[0] : 0, mid = (x + R) / 2, to = mid + (R - x) / 2 * std::clamp(bal / 12, -1.f, 1.f);
    says(c, a, std::fabs(bal) < .1f ? "Centre" : fmt("%s +%.1f dB", bal > 0 ? "R" : "L", std::fabs(bal)), R, 69, white(.9f), 9.5f, 2, 600);
    block(c, std::min(mid, to) - 1, 74, std::max(mid, to) + 1, 80, a.col);
    widthLive(c, g, x, R, 106, 17);
    const float k = g.bandCorr(0);
    if (k < 1.5f) says(c, a, k >= .8f ? "Bass is safe in mono" : k < 0 ? "Bass cancels in mono" : "Bass is wide: check it in mono", x, 186, k < 0 ? kFar : k >= .8f ? kGood : kHigh, 9.5f, 0, 600);
    return;
  }
  if (view == "wave") {
    const WaveBox W = waveBox(z);
    if (!g.waves) { waiting(c, a, (W.L + W.R) / 2, W.mid() - 8); return; }
    c->save();
    c->clipRect(SkRect::MakeLTRB(W.L, W.T, W.R, W.B));
    SkPathBuilder ok, over;
    const float most = (float)std::pow(10, t.peak / 20);
    for (int i = 0; i < g.waves; ++i) {
      const float x = W.R - i + 10 - g.waveSlid - .5f;
      if (x < W.L) break;
      const auto [l, h] = g.wave(i);
      (h > most || l < -most ? over : ok).moveTo(x, W.mid() - std::min(1.f, h) * W.half() - .3f).lineTo(x, W.mid() - std::max(-1.f, l) * W.half() + .3f);
    }
    c->drawPath(ok.detach(), stroke(a.col, 1));
    c->drawPath(over.detach(), stroke(kFar, 1));
    c->restore();
    return;
  }
  // Minimal: large enough to read from across the room
  const float w = says(c, a, loudText(g.last.I), 14, 104, main, 58, 0, 600);
  says(c, a, "LUFS", 20 + w, 104, white(kDim), 12);
  says(c, a, st.says, 14, 128, st.col, 14, 0, 600);
  says(c, a, st.more, 14, 146, white(.4f), 10);
  says(c, a, loudText(g.last.S), R, 74, white(.95f), 26, 2, 600);
  says(c, a, dbText(g.truePeak()), R, 124, withAlpha(peakCol, .95f), 26, 2, 600);
  says(c, a, g.plr() > 0 ? fmt("%.1f", g.plr()) : kNothing, R, 174, white(.95f), 26, 2, 600);
  if (g.history) chip(c, a, u, resetChip(130, 5));
}

void meterPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi& u) {
  V v{a.d, a.s};
  const std::string view = viewOf(a.s);
  const MeterBox M(z, view);
  const GaugeTarget t = gaugeTarget(a.d, a.s);
  const float R = z.width() - 24;
  auto title = [&](const char* s) { text(c, a, s, 74, kTitleY, white(.75f), 9.5f, 0, true); };
  if (view == "over") {
    text(c, a, "Integrated", 10, 15, white(kDim), 9);
    float y = 88;
    for (const char* n : {"Short-term", "Momentary", "True peak", "Range", "PLR", "PSR"}) { rowName(c, a, 10, y, n); y += 14.5f; }
    histGrid(c, a, M.H, t, false);
    specGrid(c, a, meterSpec(v, z, view), false);
    scopeGrid(c, a, M.sx, M.sy, M.sr);
    corrGrid(c, a, 304, 408, 106);
    widthGrid(c, a, 304, 408, 128, 17);
  } else if (view == "loud") {
    title("Loudness");
    text(c, a, "Integrated", 10, 35, white(kDim), 9);
    float y = 108;
    for (const char* n : {"Short-term", "Momentary", "True peak", "Range", "PLR", "PSR"}) { rowName(c, a, 10, y, n); y += 14; }
    histGrid(c, a, M.H, t, true);
    for (int i = 0; i < 2; ++i) {
      block(c, R - 44 + i * 23, M.H.T, R - 26 + i * 23, M.H.B, white(.05f));
      text(c, a, i ? "S" : "M", R - 35 + i * 23, M.H.B + 10, white(kDim), 8.5f, 1);
    }
    c->drawLine(R - 46, M.H.y(t.lufs), R, M.H.y(t.lufs), stroke(withAlpha(kGood, .8f), 1));
  } else if (view == "lev") {
    title("Levels");
    const float w = (M.P.R - M.P.L - 4) / 2;
    for (int i = 0; i < 2; ++i) {
      block(c, M.P.L + i * (w + 4), M.P.T, M.P.L + i * (w + 4) + w, M.P.B, white(.05f));
      text(c, a, i ? "R" : "L", M.P.L + i * (w + 4) + w / 2, M.P.B + 11, white(kDim), 8.5f, 1);
    }
    for (int q : {0, -6, -12, -24, -36, -48}) { hline(c, levY(M.P, q), M.P.L, M.P.R, stroke(white(.08f), 1)); text(c, a, std::to_string(q), M.P.L - 5, levY(M.P, q) + (q ? 3 : 6), white(.35f), 8, 2); }
    c->drawLine(M.P.L - 2, levY(M.P, t.peak), M.P.R + 8, levY(M.P, t.peak), stroke(kFar, 1.2f));
    text(c, a, "Left", 226, 39, white(.35f), 8.5f, 2);
    text(c, a, "Right", 268, 39, white(.35f), 8.5f, 2);
    float y = 54;
    for (const char* n : {"Peak", "RMS", "True peak, highest"}) { rowName(c, a, 112, y, n); y += 15; }
    y = 108;
    for (const char* n : {"Peak, highest", "Crest of 3 s", "PSR", "PLR"}) { rowName(c, a, 112, y, n); y += 15; }
    corrGrid(c, a, 298, R, 54);
    text(c, a, "Balance", 298, 89, white(kDim), 9);
    block(c, 298, 94, R, 100, white(.07f));
    vline(c, (298 + R) / 2, 92, 102, stroke(white(.3f), 1));
    text(c, a, "Crest: peak over average", 298, 124, white(.3f), 8.5f);
    text(c, a, "PSR: true peak over short-term", 298, 137, white(.3f), 8.5f);
    text(c, a, "PLR: true peak over integrated", 298, 150, white(.3f), 8.5f);
  } else if (view == "spec") {
    SpecBox S = meterSpec(v, z, view);
    S.bars = false;
    specGrid(c, a, S);
    c->drawRoundRect(SkRect::MakeLTRB(S.L, S.barY() - 2, S.R, S.barY() + 2), 2, 2, fill(white(.08f)));
    c->drawRoundRect(SkRect::MakeLTRB(S.bx(S.lo), S.barY() - 2, S.bx(S.hi), S.barY() + 2), 2, 2, fill(withAlpha(a.col, .45f)));
    specMarks(c, a, S, peakOn(v, "hold"), v("decay", .3) * 60);
  } else if (view == "low") {
    const SpecBox S = meterSpec(v, z, view);
    block(c, S.L, S.T, S.x(60), S.B, withAlpha(kSoft, .07f));
    block(c, S.x(60), S.T, S.x(120), S.B, withAlpha(kHigh, .06f));
    text(c, a, "Sub", S.L + 5, S.T + 12, withAlpha(kSoft, .8f), 8.5f);
    text(c, a, "Punch", S.x(60) + 5, S.T + 12, withAlpha(kHigh, .8f), 8.5f);
    text(c, a, "Upper bass", S.x(120) + 5, S.T + 12, white(.45f), 8.5f);
    specGrid(c, a, S);
    specMarks(c, a, S, false, 0);
    const float x = S.R + 14;
    text(c, a, "Below 150 Hz in mono", x, 39, white(kDim), 9);
    rowName(c, a, x, 104, "Lost in mono");
    rowName(c, a, x, 119, "Side part");
    corrGrid(c, a, x, R, 150);
    text(c, a, "Aim for +0.8 to +1", x, 176, white(.3f), 8.5f);
  } else if (view == "sgram") {
    title("Spectrogram");
    const SpecBox S{38, 28, R, z.height() - 14, 20, 20000, 0, -90, 0};
    block(c, S.L, S.T, S.R, S.B, white(.02f));
    for (double f : {50., 100., 200., 500., 1000., 2000., 5000., 10000.}) {
      const float y = S.B - (S.B - S.T) * (float)(std::log(f / 20) / std::log(1000.));
      block(c, S.L - 5, y, S.L - 1, y + 1, white(.4f));
      text(c, a, hzShort(f), S.L - 8, y + 3, white(f == 100 || f == 1000 || f == 10000 ? .6f : .35f), 8, 2);
    }
    text(c, a, "10 s ago", S.L, S.B + 10, white(.3f), 8);
    text(c, a, "now", S.R, S.B + 10, white(.3f), 8, 2);
  } else if (view == "st") {
    title("Stereo");
    scopeGrid(c, a, M.sx, M.sy, M.sr);
    corrGrid(c, a, 206, R, 44);
    text(c, a, "Balance", 206, 69, white(kDim), 9);
    block(c, 206, 74, R, 80, white(.07f));
    vline(c, (206 + R) / 2, 72, 82, stroke(white(.3f), 1));
    text(c, a, "Width", 206, 99, white(kDim), 9);
    widthGrid(c, a, 206, R, 106, 17);
  } else if (view == "wave") {
    title("Waveform");
    const WaveBox W = waveBox(z);
    block(c, W.L, W.T, W.R, W.B, white(.025f));
    hline(c, W.mid(), W.L, W.R, stroke(white(.12f), 1));
    const float q = (float)std::pow(10, t.peak / 20) * W.half();
    for (float s : {-1.f, 1.f}) hline(c, W.mid() + s * q, W.L, W.R, stroke(withAlpha(kFar, .6f), 1));
    hline(c, W.mid() - W.half() / 2, W.L, W.R, stroke(white(.05f), 1));
    hline(c, W.mid() + W.half() / 2, W.L, W.R, stroke(white(.05f), 1));
    for (int q : {0, -6}) for (float s : {-1.f, 1.f}) text(c, a, std::to_string(q), W.L - 5, W.mid() + s * (float)std::pow(10, q / 20.) * W.half() + 3, white(.35f), 8, 2);
    text(c, a, "4 s ago", W.L, W.B + 9, white(.3f), 8);
    text(c, a, "now", W.R, W.B + 9, white(.3f), 8, 2);
  } else {
    title("Minimal");
    text(c, a, "Integrated", 14, 44, white(kDim), 10);
    text(c, a, "Short-term", R, 48, white(kDim), 10, 2);
    text(c, a, "True peak", R, 98, white(kDim), 10, 2);
    text(c, a, "PLR", R, 148, white(kDim), 10, 2);
  }
  if (!a.under) meterLive(c, z, a, u);
}

void meterHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const std::string view = viewOf(s);
  const MeterBox M(z, view);
  const GaugeTarget t = gaugeTarget(d, s);
  const std::vector<std::string> keys = {"tlufs", "ttp", "c:tgt"};
  if (view == "over" || view == "loud")
    o.push_back(handle("target", M.H.R, M.H.y(t.lufs), kGood, fmt("Target %.1f LUFS", t.lufs), keys, [d = &d, H = M.H](DeviceState& s, SkPoint p, SkPoint) {
      const double to = H.lufs(p.y());
      targetTo(*d, s, &to, nullptr);
    }));
  if (view == "lev")
    o.push_back(handle("limit", M.P.R + 8, levY(M.P, t.peak), kFar, fmt("Peak limit %.1f dBTP", t.peak), {"ttp", "tlufs", "c:tgt"}, [d = &d, P = M.P](DeviceState& s, SkPoint p, SkPoint) {
      const double to = levDb(P, p.y());
      targetTo(*d, s, nullptr, &to);
    }));
  if (view == "wave") {
    const WaveBox W = waveBox(z);
    o.push_back(handle("limit", W.R - 40, W.mid() - (float)std::pow(10, t.peak / 20) * W.half(), kFar, fmt("Peak limit %.1f dBTP", t.peak), {"ttp", "tlufs", "c:tgt"}, [d = &d, W](DeviceState& s, SkPoint p, SkPoint) {
      const double to = 20 * std::log10(std::max(.01f, (W.mid() - p.y()) / W.half()));
      targetTo(*d, s, nullptr, &to);
    }));
  }
  if (view == "spec" || view == "low") {
    const SpecBox S = meterSpec(v, z, view);
    slopeHandle(d, S, o);
    if (view == "low") return;
    rangeHandles(d, S, o);
    if (peakOn(v, "hold")) fallHandle(d, v, S, o);
  }
}
bool meterTap(const DeviceDef&, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const std::string view = viewOf(s);
  auto go = [&](const char* to) { s.s["view"] = to; keys.push_back("c:view"); return true; };
  if (view == "over") {
    if (resetTap(s, resetChip(62, 5), p)) return true;
    for (auto& [k, r] : kTiles) if (r.contains(p.x(), p.y())) return go(k);
    return false;
  }
  if (in(kBack.r, p)) return go("over");
  if (view == "spec" || view == "low") return keepTap(s, keepChip(nullptr, z.width() - 54), p);
  return view != "st" && view != "sgram" && view != "wave" && resetTap(s, resetChip(130, 5), p);
}

// ================================================================================================= Tuner
struct TuneBox {
  float L = 18, R, T = 40, hT = 108, hB = 146, sT = 152, sB = 167, barY = 190;
  double ref;
  int trans;
  std::string mode;
  TuneBox(const V& v, SkSize z) : R(z.width() - 26), ref(v("ref", 440)), trans((int)std::lround(v("trans", 0))), mode(v.text("mode", "chrom")) { barY = z.height() - 10; }
  float mid() const { return (L + R) / 2; }
  float x(double cents) const { return mid() + (R - L) / 2 * (float)clampd(cents / 50, -1, 1); }
  float hy(double cents) const { return (hT + hB) / 2 - (hB - hT) / 2 * (float)clampd(cents / 50, -1, 1); }
  // the two sliders at the foot
  float refL() const { return L; }
  float refR() const { return mid() - 12; }
  float trL() const { return mid() + 12; }
  float trR() const { return R; }
  float refX() const { return refL() + (refR() - refL()) * (float)((ref - 400) / 80); }
  float trX() const { return trL() + (trR() - trL()) * (float)((trans + 12) / 24.); }
};
void tunerLive(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const Gauge& g = gaugeOf(a);
  V v{a.d, a.s};
  const TuneBox G(v, z);
  const bool sounds = g.hz > 0, shown = g.heldHz > 0 && (sounds || peakOn(v, "hold"));
  const TunedNote n = tuned(shown ? g.heldHz : 0, G.ref, G.trans, G.mode);
  const double off = std::fabs(n.cents);
  const SkColor col = !sounds ? white(.4f) : off <= 5 ? kGood : off <= 20 ? kHigh : kFar;
  if (n.note >= 0) {
    c->drawLine(G.x(n.cents), G.T - 9, G.x(n.cents), G.T + 9, stroke(col, 3));
    c->drawCircle(G.x(n.cents), G.T, 5, fill(col));
    const float w = says(c, a, tunerNote(n.note), G.mid(), 94, sounds ? col : white(.4f), 42, 1, 600);
    says(c, a, octaveOf(n.note), G.mid() + w / 2 + 3, 94, white(.45f), 14, 0, 600);
    says(c, a, fmt("%+.1f cents", n.cents), G.L, 78, white(sounds ? .9f : .4f), 11, 0, 600);
    says(c, a, off <= 5 ? "In tune" : n.cents < 0 ? "Too low, tune up" : "Too high, tune down", G.L, 92, col, 9.5f);
    says(c, a, fmt("%.1f Hz", g.heldHz), G.R, 78, white(sounds ? .9f : .4f), 11, 2, 600);
  } else says(c, a, "Play a note", G.mid(), 84, white(kDim), 12, 1);
  // the last notes: how far each was from the one it was nearest to
  if (g.notes > 1) {
    SkPathBuilder b;
    bool on = false;
    int was = -1;
    for (int i = 0; i < g.notes; ++i) {
      const TunedNote q = tuned(g.noteHz(i), G.ref, G.trans, G.mode);
      const float x = G.R - (G.R - G.L) * i / (float)Gauge::kNotes;
      if (q.note < 0) { on = false; continue; }
      if (on && q.note == was) b.lineTo(x, G.hy(q.cents)); else b.moveTo(x, G.hy(q.cents));
      on = true;
      was = q.note;
    }
    c->drawPath(b.detach(), stroke(a.col, 1.6f));
  }
  // the string, or the key, it is nearest to
  const auto& s = tuningStrings(G.mode);
  const int cells = s.empty() ? 12 : (int)s.size();
  const int at = n.note < 0 ? -1 : s.empty() ? n.note % 12 : n.string;
  if (at < 0) return;
  const float w = (G.R - G.L) / cells;
  box(c, G.L + at * w + 1, G.sT, G.L + (at + 1) * w - 1, G.sB, fill(sounds ? col : white(.25f)));
  says(c, a, tunerNote(s.empty() ? at : s[(size_t)at] + G.trans) + (s.empty() ? "" : octaveOf(s[(size_t)at] + G.trans)), G.L + (at + .5f) * w, G.sB - 4.2f, SK_ColorBLACK, 9.5f, 1, 600);
}
void tunerPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi& u) {
  V v{a.d, a.s};
  const TuneBox G(v, z);
  block(c, G.L, G.T - 3, G.R, G.T + 3, withAlpha(kFar, .16f));
  block(c, G.x(-20), G.T - 3, G.x(20), G.T + 3, withAlpha(kHigh, .28f));
  block(c, G.x(-5), G.T - 3, G.x(5), G.T + 3, withAlpha(kGood, .6f));
  for (int k = -50; k <= 50; k += 10) vline(c, G.x(k), G.T - (k ? 6 : 10), G.T + (k ? 6 : 10), stroke(white(k ? .22f : .6f), 1));
  text(c, a, "-50", G.L, G.T - 12, white(.35f), 8);
  text(c, a, "in tune", G.mid(), G.T - 14, white(.45f), 8, 1);
  text(c, a, "cents", G.L + 24, G.T - 12, white(.25f), 8);
  block(c, G.L, G.hT, G.R, G.hB, white(.03f));
  block(c, G.L, G.hy(5), G.R, G.hy(-5), withAlpha(kGood, .12f));
  hline(c, G.hy(0), G.L, G.R, stroke(white(.16f), 1));
  const auto& s = tuningStrings(G.mode);
  const int cells = s.empty() ? 12 : (int)s.size();
  const float w = (G.R - G.L) / cells;
  for (int i = 0; i < cells; ++i) {
    const int p = s.empty() ? i : s[(size_t)i] + G.trans;
    const bool black = s.empty() && (i == 1 || i == 3 || i == 6 || i == 8 || i == 10);
    box(c, G.L + i * w + 1, G.sT, G.L + (i + 1) * w - 1, G.sB, fill(white(black ? .05f : .1f)));
    text(c, a, tunerNote(p) + (s.empty() ? "" : octaveOf(p)), G.L + (i + .5f) * w, G.sB - 4.2f, white(black ? .4f : .65f), 9, 1);
  }
  auto rail = [&](float x0, float x1, float from, float to) {
    c->drawRoundRect(SkRect::MakeLTRB(x0, G.barY - 2, x1, G.barY + 2), 2, 2, fill(white(.1f)));
    c->drawRoundRect(SkRect::MakeLTRB(std::min(from, to), G.barY - 2, std::max(from, to), G.barY + 2), 2, 2, fill(withAlpha(a.col, .5f)));
  };
  rail(G.refL(), G.refR(), G.refL() + (G.refR() - G.refL()) / 2, G.refX());
  rail(G.trL(), G.trR(), (G.trL() + G.trR()) / 2, G.trX());
  text(c, a, fmt("A4 = %.0f Hz", G.ref), G.refL(), G.barY - 8, white(.5f), 8.5f);
  text(c, a, G.trans ? fmt("Strings %+d semitones", G.trans) : std::string("Transpose"), G.trL(), G.barY - 8, white(.5f), 8.5f);
  if (!a.under) tunerLive(c, z, a, u);
}
void tunerHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const TuneBox G(v, z);
  o.push_back(handle("ref", G.refX(), G.barY, SK_ColorWHITE, fmt("A4 reference %.0f Hz", G.ref), {"ref"}, [G](DeviceState& s, SkPoint p, SkPoint) {
    s.v["ref"] = std::round(400 + 80 * clampd((p.x() - G.refL()) / (G.refR() - G.refL()), 0, 1));
  }));
  o.push_back(handle("trans", G.trX(), G.barY, SK_ColorWHITE, fmt("Transpose %+d", G.trans), {"trans"}, [G](DeviceState& s, SkPoint p, SkPoint) {
    s.v["trans"] = std::round(-12 + 24 * clampd((p.x() - G.trL()) / (G.trR() - G.trL()), 0, 1));
  }));
}

}  // namespace

void meterPics(std::map<std::string, InstPic>& o) {
  auto add = [&](const char* type, float width, decltype(InstPic::paint) paint, decltype(InstPic::live) live, decltype(InstPic::handles) handles, decltype(InstPic::tap) tap) {
    InstPic p{width, paint, handles};  // a press beside the grab points is a click: Reset, Keep line, another view
    p.live = live;
    p.tap = tap;
    o[type] = p;
  };
  add("spec", 360, specPaint, specLiveAll, specHandles, specTap);
  add("loud", 380, loudPaint, loudLive, loudHandles, loudTap);
  add("measure", 440, meterPaint, meterLive, meterHandles, meterTap);
  add("tuner", 300, tunerPaint, tunerLive, tunerHandles, nullptr);
}

}  // namespace fn::dev
