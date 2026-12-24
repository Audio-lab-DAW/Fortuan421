// Fortuan Native: casts for Ballistic (devices/cast.h). Three sounds made here from scratch are heard, played back by the real
// instrument and compared with the original, blended, changed cycle by cycle, kept in a song, undone, saved, and played by
// 421Thalamus (null device).
//   fortuan_native_cast_test --out DIR     (exit 0 = every check passed; the sounds go to DIR as WAV files)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <functional>
#include <numeric>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "../../dsp/al_fft.h"
#include "../../instruments/instrument.h"
#include "devices/cast.h"
#include "files/audio.h"
#include "json.h"
#include "song/engine.h"
#include "song/song.h"

namespace fs = std::filesystem;
namespace cast = fn::dev::cast;
using fm::Value;
using Vec = std::vector<float>;
using clk = std::chrono::steady_clock;

namespace {
constexpr double kRate = 44100, kTau = 6.283185307179586;
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
std::string num(double x, int digits = 2) { char b[40]; std::snprintf(b, sizeof b, "%.*f", digits, x); return b; }
double ms(clk::time_point a) { return std::chrono::duration<double, std::milli>(clk::now() - a).count(); }
Value parse(const std::string& t) { Value v; std::string e; if (!fm::json::read(t, v, e)) std::printf("json: %s\n", e.c_str()); return v; }

// ---- the sounds
struct Noise {  // the same on every machine: the standard fixes mt19937's numbers, but not its distributions
  std::mt19937 g;
  explicit Noise(unsigned seed) : g(seed) {}
  double flat() { return g() / 2147483648.0 - 1; }
  double bell() { double s = 0; for (int i = 0; i < 12; ++i) s += flat(); return s / 2; }
};
double clip01(double x) { return std::clamp(x, 0.0, 1.0); }
void toPeak(std::vector<double>& x) {
  double m = 0;
  for (double v : x) m = std::max(m, std::fabs(v));
  for (double& v : x) v *= .9 / m;
}
Vec floats(const std::vector<double>& x) { return {x.begin(), x.end()}; }

Vec pluck(double f0 = 196, double dur = 2.6) {  // a plucked string
  Noise r(3);
  const int n = (int)(dur * kRate), L = (int)(kRate / f0);
  const double frac = kRate / f0 - L;
  std::vector<double> b((size_t)L + 2), out((size_t)n);
  for (double& v : b) v = r.flat();
  std::deque<double> q;
  for (int i = 0; i <= L; ++i) q.push_back(.25 * (i ? b[(size_t)i - 1] : 0) + .5 * b[(size_t)i] + .25 * b[(size_t)i + 1]);
  double before = 0;
  for (int i = 0; i < n; ++i) {
    const double x = q[0] * (1 - frac) + q[1] * frac;
    q.pop_front();
    q.push_back(.5 * (x + before) * .9972);
    before = x;
    out[(size_t)i] = x + r.flat() * std::exp(-i / kRate / .004) * .5;
  }
  toPeak(out);
  return floats(out);
}
Vec voice(double f0 = 220, double dur = 2.6) {  // a sung "ah" that slides up into the note and gets a vibrato
  Noise r(5);
  const size_t n = (size_t)(dur * kRate);
  struct Formant { double f, width, gain; };
  const Formant A[] = {{730, 110, 1}, {1090, 120, .7}, {2440, 180, .35}, {3400, 250, .2}}, E[] = {{530, 100, 1}, {1840, 140, .6}, {2480, 180, .4}, {3500, 250, .2}};
  auto gain = [](double f, const Formant* F) { double g = 0; for (int i = 0; i < 4; ++i) g += F[i].gain / std::sqrt(1 + std::pow((f - F[i].f) / (F[i].width / 2), 2)); return g; };
  std::vector<double> out(n), env(n);
  const int most = (int)(.45 * kRate / (f0 * 1.1));
  double phase = 0;
  for (size_t i = 0; i < n; ++i) {
    const double t = i / kRate, in = clip01((t - .45) / .5);
    const double f = f0 * std::exp2((-1.6 * std::exp(-t / .07) + .38 * in * std::sin(kTau * 5.6 * t + .4) + .05 * std::sin(kTau * .7 * t)) / 12);
    phase += kTau * f / kRate;
    env[i] = std::pow(clip01(t / .09), 1.5) * std::pow(clip01((dur - t) / .35), 1.3) * (1 + .08 * std::sin(kTau * 5.6 * t + 1.2) * in);
    const double mix = clip01((t - 1.2) / 1.2) * .6;
    for (int h = 1; h <= most; ++h) out[i] += ((1 - mix) * gain(f * h, A) + mix * gain(f * h, E)) / std::pow(h, .9) * std::sin(h * phase + .3 * h);
    out[i] *= env[i];
  }
  toPeak(out);
  std::vector<double> w(n + 6);
  for (double& v : w) v = r.bell();
  for (size_t i = 0; i < n; ++i) out[i] += (w[i] + w[i + 1] + w[i + 2] + w[i + 3] + w[i + 4] + w[i + 5]) / 6 * (.06 * std::exp(-(double)i / kRate / .05) + .012 * env[i]);
  toPeak(out);
  return floats(out);
}
Vec brass(double f0 = 146.83, double dur = 2.6) {  // a swell that gets brighter as it gets louder
  Noise r(7);
  const size_t n = (size_t)(dur * kRate);
  std::vector<double> out(n);
  const int most = (int)(.45 * kRate / (f0 * 1.05));
  double phase = 0;
  for (size_t i = 0; i < n; ++i) {
    const double t = i / kRate, env = clip01(t / .06) * (.55 + .45 * clip01((t - .1) / 1.1)) * clip01((dur - t) / .25);
    phase += kTau * f0 * std::exp2((.35 * std::exp(-t / .03) + .03 * std::sin(kTau * 4.3 * t) * clip01(t - .8)) / 12) / kRate;
    const double bright = .25 + .75 * std::pow(env, 1.6);
    for (int h = 1; h <= most; ++h) out[i] += std::exp(-(h - 1) * (.42 - .34 * bright)) * std::sin(h * phase + .11 * h * h);
    out[i] *= env;
  }
  toPeak(out);
  for (size_t i = 0; i < n; ++i) out[i] += r.bell() * .08 * std::exp(-(double)i / kRate / .025);
  toPeak(out);
  return floats(out);
}

// ---- measuring
constexpr int kWin = 2048;
std::vector<std::vector<double>> spectra(const Vec& x) {  // power, one row every 1024 samples
  al::dsp::RealFft<double> fft(kWin);
  std::vector<double> in(kWin);
  std::vector<std::complex<double>> X(kWin / 2 + 1);
  std::vector<std::vector<double>> o;
  for (size_t p = 0; p + kWin <= x.size(); p += kWin / 2) {
    for (int i = 0; i < kWin; ++i) in[(size_t)i] = x[p + (size_t)i] * (.5 - .5 * std::cos(kTau * i / kWin)) / (kWin / 2);
    fft.forward(in.data(), X.data());
    std::vector<double> row(kWin / 2);
    for (int k = 0; k < kWin / 2; ++k) row[(size_t)k] = std::norm(X[(size_t)k]);
    o.push_back(std::move(row));
  }
  return o;
}
double centre(const Vec& x) {
  double a = 0, b = 0;
  for (auto& row : spectra(x)) for (size_t k = 1; k < row.size(); ++k) a += row[k] * k * kRate / kWin, b += row[k];
  return a / b;
}
double energy(const Vec& x) { double s = 0; for (float v : x) s += (double)v * v; return s; }
// how far two sounds are from each other: 24 bands over time, decibels, counted where the first is within 50 dB of its loudest
double apart(const Vec& a, Vec b, bool sameLoudness = true) {
  const size_t n = std::min(a.size(), b.size());
  Vec x(a.begin(), a.begin() + (long)n);
  b.resize(n);
  if (sameLoudness) { const double g = std::sqrt(energy(x) / std::max(1e-12, energy(b))); for (float& v : b) v = (float)(v * g); }
  auto bands = [](const Vec& s) {
    std::vector<double> o;
    for (auto& row : spectra(s)) {
      double e[24] = {};
      for (size_t k = 0; k < row.size(); ++k) if (const double q = std::log(std::max(1.0, k * kRate / kWin) / 60) / std::log(16000. / 60) * 24; q >= 0 && q < 24) e[(int)q] += row[k];
      for (double v : e) o.push_back(10 * std::log10(v + 1e-12));
    }
    return o;
  };
  const auto A = bands(x), B = bands(b);
  const double top = *std::max_element(A.begin(), A.end());
  double s = 0;
  int c = 0;
  for (size_t i = 0; i < A.size(); ++i) if (A[i] > top - 50) s += std::fabs(A[i] - B[i]), ++c;
  return s / c;
}
// the pitch's way between 1.2 and 2.2 seconds, highest less lowest, in semitones (the best match one cycle later, round `hz`)
double vibrato(const Vec& x, double hz) {
  std::vector<double> st;
  const int N = 2048, lo = (int)(kRate / hz / 1.12), hi = (int)(kRate / hz * 1.12) + 1;
  for (size_t p = (size_t)(1.2 * kRate); p < (size_t)(2.2 * kRate); p += 256) {
    auto like = [&](int lag) { double ab = 0, aa = 0, bb = 0; for (int i = 0; i < N; ++i) { const double a = x[p + (size_t)i], b = x[p + (size_t)(i + lag)]; ab += a * b, aa += a * a, bb += b * b; } return ab / std::sqrt(aa * bb + 1e-20); };
    int best = lo;
    double top = -2;
    for (int l = lo; l <= hi; ++l) if (const double v = like(l); v > top) top = v, best = l;
    const double a = like(best - 1), c = like(best + 1), at = best + .5 * (a - c) / (a - 2 * top + c);
    st.push_back(12 * std::log2(kRate / at / hz));
  }
  return *std::max_element(st.begin(), st.end()) - *std::min_element(st.begin(), st.end());
}

// ---- Ballistic alone, dry, no filter: what oscillator A plays
Value ballistic(const cast::Cast* c, const std::string& more = "") {
  Value I = parse("{\"preset\":\"venom\",\"al\":0.8,\"bl\":0,\"fo\":0,\"dt\":0,\"s1\":1,\"a1\":0.001,\"r1\":0.005,\"cm\":0,\"arn\":0,\"brn\":0,\"vol\":0.5" + more + "}");
  return c ? fm::objWith(fm::objWith(I, fm::key("acn"), Value::num((double)c->number)), fm::key("_casta"), cast::write(*c)) : I;
}
Vec play(const cast::Cast& c, int note, double secs) {
  al::JValue v;
  std::string err;
  cast::Cast one = c;
  if (!one.number) one.number = 1;
  if (!al::parseJson(fm::json::toText(ballistic(&one)), v, err)) std::printf("json: %s\n", err.c_str());
  auto I = al::inst::makeInstrument("venom");
  I->prepare(kRate);
  I->setTempo(120);
  I->setJson(v);
  Vec L((size_t)(secs * kRate)), R(L.size());
  I->noteOn(0, note, 1);
  for (size_t p = 0; p < L.size(); p += 256) I->process(&L[p], &R[p], (int)std::min<size_t>(256, L.size() - p));
  return L;
}

double farthest(const cast::Cast& a, const cast::Cast& b) {  // the largest difference of any number in two casts; 9 when they are not alike at all
  if (a.pos.size() != b.pos.size() || a.pitch.size() != b.pitch.size() || a.level.size() != b.level.size() || a.attack.size() != b.attack.size() || a.root != b.root) return 9;
  double d = std::max(std::fabs(a.cents - b.cents), std::fabs(a.len - b.len));
  auto see = [&](double x, double y) { d = std::max(d, std::fabs(x - y)); };
  for (size_t i = 0; i < a.pos.size(); ++i) {
    see(a.pos[i], b.pos[i]);
    for (size_t h = 0; h < a.cycles[i].a.size(); ++h) see(a.cycles[i].a[h], b.cycles[i].a[h]), see(a.cycles[i].b[h], b.cycles[i].b[h]);
  }
  for (size_t i = 0; i < a.pitch.size(); ++i) see(a.pitch[i].at, b.pitch[i].at), see(a.pitch[i].v, b.pitch[i].v);
  for (size_t i = 0; i < a.level.size(); ++i) see(a.level[i].at, b.level[i].at), see(a.level[i].v, b.level[i].v);
  for (size_t i = 0; i < a.attack.size(); ++i) see(a.attack[i], b.attack[i]);
  see(a.attackRate, b.attackRate), see(a.attackEnd, b.attackEnd), see(a.attackFade, b.attackFade);
  return d;
}
double peakOf(const cast::Cast& c, size_t i) { double m = 0; for (float v : fn::dev::wave::synth(c.cycles[i], 2048)) m = std::max(m, (double)std::fabs(v)); return m; }
bool rising(const cast::Cast& c) {
  for (size_t i = 0; i < c.pos.size(); ++i) if (c.pos[i] < 0 || c.pos[i] > 1 || (i && c.pos[i] < c.pos[i - 1])) return false;
  return c.pos.size() == c.cycles.size();
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "cast-out";
  for (int i = 1; i + 1 < argc; i += 2) if (std::string(argv[i]) == "--out") out = argv[i + 1];
  fs::create_directories(out);
  auto wav = [&](const std::string& name, const Vec& x) {
    fn::files::Pcm p;
    p.L = p.R = x;
    p.sr = kRate;
    std::string err;
    if (!fn::files::writeAudio(out + "/" + name + ".wav", p, {}, err)) std::printf("%s: %s\n", name.c_str(), err.c_str());
  };

  // ---- listening, and the sound rebuilt by the instrument
  struct Want { const char* name; Vec x; int root, cycles, slack; double attackMs, slackMs, low, high; };
  std::vector<Want> W = {{"pluck", pluck(), 55, 12, 3, 5, 3, 0, 0}, {"voice", voice(), 57, 32, 0, 24, 5, -1.17, .40}, {"brass", brass(), 50, 15, 3, 34, 8, -.03, .12}};
  std::vector<cast::Cast> C;
  for (auto& w : W) {
    const std::string n = w.name;
    const auto t = clk::now();
    cast::Listened L = cast::analyse(w.x, kRate);
    const double took = ms(t);
    check(L.ok(), n + ": heard " + L.error);
    if (!L.ok()) return 1;
    const cast::Cast& c = L.cast;
    double lo = 0, hi = 0;
    for (auto& p : c.pitch) lo = std::min(lo, p.v), hi = std::max(hi, p.v);
    check(c.root == w.root, n + ": root " + std::to_string(c.root));
    check(std::abs((int)c.pos.size() - w.cycles) <= w.slack, n + ": keeps " + std::to_string(c.pos.size()) + " of " + std::to_string(L.heard) + " cycles");
    check(std::fabs(c.attackEnd * 1000 - w.attackMs) <= w.slackMs, n + ": attack " + num(c.attackEnd * 1000, 1) + " ms");
    check(std::fabs(lo - w.low) <= .05 && std::fabs(hi - w.high) <= .05, n + ": pitch " + num(lo) + " to " + num(hi) + " semitones");
    check(took < 150 || std::getenv("AL_CHECK_SLOW"), n + ": heard in " + num(took, 0) + " ms");
    check(!L.cut && c.pitch.size() <= (size_t)cast::kMostPoints && c.level.size() <= (size_t)cast::kMostPoints && rising(c), n + ": " + std::to_string(c.pitch.size()) + " pitch and " + std::to_string(c.level.size()) + " level points");
    const Vec y = play(c, c.root, c.len);
    check(apart(w.x, y) < 2, n + ": rebuilt " + num(apart(w.x, y)) + " dB a band from the original");
    wav(n, w.x);
    wav(n + "-cast", y);
    C.push_back(c);
    C.back().name = n;
    C.back().number = (long long)C.size();
  }
  const cast::Cast &P = C[0], &V = C[1];

  // ---- the blend: how it sounds, measured at the same key
  {
    const int key = 57;
    const double hz = 220, secs = 2.5;
    const Vec p = play(P, key, secs), v = play(V, key, secs);
    const double cp = centre(p), cv = centre(v), vv = vibrato(v, hz);
    check(std::fabs(vv - .69) < .05 && vibrato(p, hz) < .05, "vibrato: the voice " + num(vv) + ", the pluck " + num(vibrato(p, hz)) + " semitones");
    const double want[] = {.17, .35, .52};
    for (int i = 0; i < 3; ++i) {
      cast::Mix m;
      m.m = .25 * (i + 1);
      const auto t = clk::now();
      const cast::Cast b = cast::blend(P, V, m);
      const double took = ms(t);
      const Vec y = play(b, key, secs);
      const double vb = vibrato(y, hz), cb = centre(y);
      const std::string n = "blend " + std::to_string(25 * (i + 1)) + " %: ";
      // the centre is weighed by loudness over the whole note, so close to one end it may stand a little outside: 2 %
      check(std::fabs(vb - want[i]) < .05, n + "vibrato " + num(vb) + " semitones");
      check(cb > std::min(cp, cv) * .98 && cb < std::max(cp, cv) * 1.02, n + "spectral centre " + num(cb, 0) + " Hz, of " + num(cp, 0) + " and " + num(cv, 0));
      check(rising(b) && b.cycles.size() <= (size_t)cast::kMostCycles, n + std::to_string(b.cycles.size()) + " cycles, made in " + num(took, 1) + " ms");
      wav("blend-" + std::to_string(25 * (i + 1)), y);
    }
    for (int i = 0; i < 2; ++i) {
      cast::Mix m;
      m.m = i;
      const double d = apart(i ? v : p, play(cast::blend(P, V, m), key, secs), false);
      check(d < .1, std::string("a blend at the end of ") + (i ? "B" : "A") + " is that sound: " + num(d, 4) + " dB away");
    }
    cast::Mix m;  // every part from one side
    m.tone = m.attack = cast::From::A;
    m.pitch = m.level = m.timing = cast::From::B;
    const Vec y = play(cast::blend(P, V, m), key, secs);
    check(std::fabs(vibrato(y, hz) - vv) < .05, "the pluck's overtones with the voice's pitch: vibrato " + num(vibrato(y, hz)));
    m = {};
    m.pitch = cast::From::None;
    m.attack = cast::From::None;
    const cast::Cast flat = cast::blend(P, V, m);
    double most = 0;
    for (auto& q : flat.pitch) most = std::max(most, std::fabs(q.v));
    check(most == 0 && flat.attack.empty(), "a blend with no pitch curve and no attack has none");
    m = {};
    m.time = {{0, 0}, {.4, 0}, {.8, 1}, {1, 1}};
    const cast::Cast turn = cast::blend(P, V, m);
    auto like = [](const fn::dev::wave::Frame& a, const fn::dev::wave::Frame& b) { double ab = 0, aa = 0, bb = 0; for (size_t h = 1; h < a.a.size(); ++h) { const double x = std::hypot(a.a[h], a.b[h]), y = std::hypot(b.a[h], b.b[h]); ab += x * y, aa += x * x, bb += y * y; } return ab / std::sqrt(aa * bb); };
    const auto s = cast::cycleAt(turn, .2), e = cast::cycleAt(turn, .9);
    check(like(s, cast::cycleAt(P, .2)) > .98 && like(e, cast::cycleAt(V, .9)) > .98, "a mix that moves in time begins as A and ends as B (" + num(like(s, cast::cycleAt(P, .2)), 3) + ", " + num(like(e, cast::cycleAt(V, .9)), 3) + ")");
    m.deep = true;
    m.attack = cast::From::B;
    long long a = 0, b = 0;
    const Value kept = m.write(1, 2);
    const cast::Mix again = cast::Mix::read(kept, &a, &b);
    check(a == 1 && b == 2 && again.deep && again.attack == cast::From::B && again.time.size() == 4 && fm::json::toText(again.write(a, b)) == fm::json::toText(kept), "a blend's settings are kept");
  }

  // ---- settings, and sounds that cannot be heard
  {
    cast::Settings s;
    s.root = 45;
    s.maxCycles = 8;
    s.pick = cast::Pick::Even;
    s.attack = false;
    const cast::Cast c = cast::analyse(W[1].x, kRate, s).cast;
    check(c.root == 45 && c.cycles.size() == 8 && c.attack.empty(), "a given root, 8 cycles, no attack");
    check(fm::json::toText(cast::Settings::read(s.write()).write()) == fm::json::toText(s.write()), "the settings are kept");
    s = {};
    s.pick = cast::Pick::Loudest;
    s.maxCycles = 16;
    check(rising(cast::analyse(W[2].x, kRate, s).cast), "the loudest cycles, in order");
    const std::string no = "No steady pitch found. Try a single note.";
    Noise r(11);
    Vec hiss(60000);
    for (float& v : hiss) v = (float)(.3 * r.flat());
    check(cast::analyse(hiss, kRate).error == no, "noise: \"" + cast::analyse(hiss, kRate).error + "\"");
    check(!cast::analyse(Vec(60000), kRate).ok() && !cast::analyse({}, kRate).ok() && !cast::analyse(Vec(30, .5f), kRate).ok(), "silence, nothing and 30 samples are refused");
    Vec broken(30000, std::nanf(""));
    check(!cast::analyse(broken, kRate).ok(), "samples that are no numbers are refused");
    Vec tone((size_t)(13 * 48000));
    for (size_t i = 0; i < tone.size(); ++i) tone[i] = (float)(.5 * std::sin(kTau * 440 * (double)i / 48000));
    const auto t = clk::now();
    const cast::Listened L = cast::analyse(tone, 48000);
    check(L.ok() && L.cut && L.loops && L.cast.root == 69 && std::fabs(L.cast.len - cast::kLongest) < .05, "13 seconds are cut at 12, a tone that lasts can loop (" + num(ms(t), 0) + " ms)");
  }

  // ---- the cycle tools
  {
    std::vector<int> all(V.cycles.size()), some = {3, 1, 2};
    std::iota(all.begin(), all.end(), 0);
    auto tool = [&](const char* name, const std::function<void(cast::Cast&)>& f, const std::function<bool(const cast::Cast&)>& good) {
      cast::Cast c = V;
      f(c);
      bool peaks = true;
      for (size_t i = 0; i < c.cycles.size(); ++i) peaks &= std::fabs(peakOf(c, i) - 1) < .02;
      check(rising(c) && peaks && good(c), std::string("cycles: ") + name);
    };
    auto off = [](const cast::Cast& c, int from) { double m = 0; for (auto& f : c.cycles) for (size_t h = (size_t)from; h < f.a.size(); h += 2) m = std::max(m, std::hypot((double)f.a[h], (double)f.b[h])); return m == 0; };
    tool("normalise", [&](cast::Cast& c) { for (auto& f : c.cycles) for (auto& x : f.b) x *= .3; for (auto& f : c.cycles) for (auto& x : f.a) x *= .3; cast::normalise(c, all); }, [&](const cast::Cast& c) { return farthest(c, V) < .02; });
    tool("line up", [&](cast::Cast& c) { cast::lineUp(c, all); }, [](const cast::Cast& c) { for (auto& f : c.cycles) if (std::fabs(f.b[1]) > 1e-3 || f.a[1] < 0) return false; return true; });
    tool("odd only", [&](cast::Cast& c) { cast::oddOnly(c, all); }, [&](const cast::Cast& c) { return off(c, 2); });
    tool("even only", [&](cast::Cast& c) { cast::evenOnly(c, all); }, [&](const cast::Cast& c) { return off(c, 1); });
    tool("no fundamental", [&](cast::Cast& c) { cast::noFundamental(c, all); }, [](const cast::Cast& c) { for (auto& f : c.cycles) if (f.a[1] != 0 || f.b[1] != 0) return false; return true; });
    tool("halve", [&](cast::Cast& c) { cast::halve(c, all); }, [&](const cast::Cast& c) { return c.cycles.size() == V.cycles.size() / 2; });
    tool("spread evenly", [&](cast::Cast& c) { cast::spreadEvenly(c, all); }, [](const cast::Cast& c) { const double d = c.pos[1] - c.pos[0]; for (size_t i = 1; i < c.pos.size(); ++i) if (std::fabs(c.pos[i] - c.pos[i - 1] - d) > 1e-9) return false; return true; });
    tool("reverse, twice", [&](cast::Cast& c) { cast::reverse(c, all); cast::reverse(c, all); }, [&](const cast::Cast& c) { return farthest(c, V) < 1e-9; });
    tool("reverse three", [&](cast::Cast& c) { cast::reverse(c, some); }, [&](const cast::Cast& c) { return c.cycles[1].b == V.cycles[3].b && c.cycles[0].b == V.cycles[0].b; });
    tool("shuffle", [&](cast::Cast& c) { cast::shuffle(c, all, 4); }, [&](const cast::Cast& c) { cast::Cast d = V; cast::shuffle(d, all, 4); return farthest(c, d) == 0 && farthest(c, V) > .01; });
    cast::Cast none = V;
    for (auto f : {cast::normalise, cast::lineUp, cast::oddOnly, cast::halve, cast::reverse}) f(none, {}), f(none, {-4, 99});
    check(farthest(none, V) < 1e-9, "cycles: nothing selected, nothing changed");
  }

  // ---- the song: one undo step, the file, the scene, the sound
  {
    std::string notes;  // one every half beat, so there is always a new one to hear
    for (int i = 0; i < 120; ++i) notes += std::string(i ? "," : "") + "{\"s\":" + num(i * .5, 1) + ",\"l\":0.4,\"p\":57,\"v\":0.9}";
    auto track = [&](const char* id, const std::string& inst) { return std::string("{\"id\":\"") + id + "\",\"name\":\"" + id + "\",\"kind\":\"inst\",\"color\":\"#7a8bff\",\"vol\":0.8,\"pan\":0,\"fx\":[],\"sends\":{},\"lanes\":[],\"clips\":[{\"id\":\"c" + id + "\",\"name\":\"C\",\"start\":0,\"len\":64,\"off\":0,\"notes\":[" + notes + "]}],\"inst\":" + inst + "}"; };
    fn::song::Song s;
    s.openValue(parse("{\"bpm\":120,\"master\":0.8,\"tracks\":[" + track("t1", fm::json::toText(ballistic(nullptr))) + "," + track("t2", fm::json::toText(ballistic(nullptr, ",\"bl\":0.8"))) + "]}"), "Casts");
    const std::string before = fm::json::toText(s.value());
    auto list = [&] { return s.value().get("casts"); };
    auto inst = [&](int t) { return s.value().get("tracks").at((uint32_t)t).get("inst"); };
    check(cast::newNumber(list()) > 0 && cast::newNumber(list()) != cast::newNumber(list()) && cast::readAll(list()).empty(), "a song without casts has none, and no number comes twice");
    cast::Cast quiet = V;  // the same sound, 60 dB down after its first moment
    quiet.number = 3;
    quiet.name = "quiet";
    quiet.attack.clear();
    quiet.level = {{0, -60}, {1, -60}};
    s.setCasts(fm::makeArr({cast::write(P), cast::write(V), cast::write(quiet)}), "Add casts", [](const Value& I) { return cast::play(cast::play(I, 2, 0), 1, 1); });
    check(cast::playing(inst(0)) == 2 && cast::playing(inst(0), 1) == 1 && cast::newNumber(list()) > 3, "both oscillators of Ballistic play a cast");
    s.undo();
    check(fm::json::toText(s.value()) == before, "one undo takes the casts and the choice back");
    s.redo();
    check(list().size() == 3 && cast::playing(inst(0)) == 2, "and one redo brings them");
    const Value moved = cast::repoint(inst(0), 2, 9);
    check(cast::playing(moved) == 9 && cast::playing(moved, 1) == 1 && cast::repoint(inst(0), 5, 9).isNull(), "an edited cast's new number reaches the devices that play it");

    std::string err;
    check(s.save(out + "/casts.421", err), "the song is saved " + err);
    fn::song::Song r;
    check(r.open(out + "/casts.421", err), "and opened " + err);
    const auto K = cast::readAll(r.value().get("casts"));
    const double d = K.size() == 3 ? std::max(farthest(K[0], P), farthest(K[1], V)) : 9;
    check(d < 6e-4 && K[0].name == "pluck" && K[1].number == 2, "its casts come back as they were, to the three digits kept (largest difference " + num(d, 7) + ")");
    check(K.size() == 3 && fm::json::toText(cast::write(K[0])) == fm::json::toText(r.value().get("casts").at(0)), "and are written the same again");
    std::printf("     a cast in the song: %.0f kB (pluck), %.0f kB (voice); the file %.0f kB\n", fm::json::toText(cast::write(P)).size() / 1e3, fm::json::toText(cast::write(V)).size() / 1e3, (double)fs::file_size(out + "/casts.421") / 1e3);
    check(cast::readAll(parse("[5,{},{\"k\":4,\"h16\":\"???\",\"pos\":[0,0.5]},{\"k\":5,\"pos\":\"x\",\"len\":-1}]")).size() <= 4, "broken records do no harm");

    fn::dev::sound::CastShape pic;
    check(cast::shape(r.value().get("casts"), 2, pic) && pic.w.size() == V.cycles.size() && pic.pos.size() == pic.w.size() && pic.name == "voice" && pic.root == 57 && std::fabs(pic.attack - V.attackEnd) < 1e-5 && pic.pitch.size() == V.pitch.size(), "Ballistic's picture gets the same cast");
    check(!cast::shape(r.value().get("casts"), 7, pic), "and none for a number the song does not have");

    const std::string scene = fm::json::toText(r.sceneLive(48000, out));
    check(scene.find("\"_casta\"") != std::string::npos && scene.find("\"_castb\"") != std::string::npos, "the engine gets the casts that are played");
    check(scene.find("\"quiet\"") == std::string::npos, "and only those");

    fn::song::useThalamus(argv[0]);
    auto E = fn::song::makeEngine();
    if (!E->hasSound()) {
      check(false, "421Thalamus is linked");
    } else {
      auto load = [&] {
        bool done = false, good = false;
        E->loadScene(r.sceneLive(48000, out), out, false, [&](bool ok, std::string) { done = true, good = ok; });
        for (const auto t = clk::now(); !done && ms(t) < 30000;) { E->poll(); std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
        return good;
      };
      auto level = [&](double wait, double look) {
        std::vector<std::pair<std::string, fn::song::Meter>> m;
        float top = 0;
        for (const auto t = clk::now(); ms(t) < wait + look;) {
          E->poll();
          m.clear();
          if (E->meters(m) && ms(t) > wait) for (auto& [id, k] : m) if (id == "t1") top = std::max({top, (float)k.l, (float)k.r});
          std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return (double)top;
      };
      const Value held = parse("{\"acl\":1,\"acz\":2,\"aca\":0.4,\"acv\":0.3,\"bl\":0}");
      auto use = [&](long long n) {
        r.setCasts(r.value().get("casts"), "Pick a cast", [&](const Value& I) {
          Value v = cast::play(I, n);
          for (uint32_t i = 0; i < held.obj()->size(); ++i) v = fm::objWith(v, held.obj()->keyAt(i), held.obj()->valAt(i));
          return v;
        });
        return load();
      };
      check(use(2), "the engine takes the song");
      E->play(0);
      const double loud = level(700, 300);
      check(loud > .01, "a cast is heard through 421Thalamus (" + num(loud, 3) + ")");
      check(use(3), "another cast while the song plays");
      const double soft = level(700, 300);
      check(soft > loud * 1e-5 && soft < loud * .05, "and it is the one that sounds (" + num(soft, 5) + ")");
      check(use(0), "back to the table");
      const double table = level(700, 300);
      check(table > .01, "the table is heard again (" + num(table, 3) + ")");
      E->stop();
    }
  }
  std::printf("cast_test: %d of %d checks passed\n", gChecks - gFails, gChecks);
  return gFails ? 1 : 0;
}
