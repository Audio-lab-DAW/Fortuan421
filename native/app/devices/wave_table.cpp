// Fortuan Native: the song's own wavetables (see wave_table.h).
#include "devices/wave_table.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <ctime>

#include "devices/inst_pics.h"
#include "devices/inst_sound.h"
#include "edits.h"

namespace fn::dev::wave {
using fm::Value;
namespace {
const std::array<double, 2048>& sine() {
  static const auto t = [] {
    std::array<double, 2048> o{};
    for (int i = 0; i < 2048; ++i) o[i] = std::sin(6.283185307179586 * i / 2048);
    return o;
  }();
  return t;
}
double round5(double x) { return std::round(x * 1e5) / 1e5; }
std::string cut(const std::string& s, size_t n) {
  size_t k = std::min(s.size(), n);
  while (k > 0 && k < s.size() && (s[k] & 0xC0) == 0x80) --k;  // not inside a UTF-8 character
  return s.substr(0, k);
}
Cycle cycleAt(const std::vector<float>& x, double from, double len) {
  Cycle o(2048);
  for (int k = 0; k < 2048; ++k) {
    const double p = from + k * len / 2048;
    const size_t i = (size_t)p;
    const float a = i < x.size() ? x[i] : 0, b = i + 1 < x.size() ? x[i + 1] : a;
    o[k] = a + (b - a) * (float)(p - i);
  }
  return o;
}
// how long one turn of the sound is at s, in samples; 0: it has no pitch there
int period(const std::vector<float>& x, size_t s, int window) {
  const int n = std::min<int>(window, (int)(x.size() - s));
  double e0 = 0;
  for (int i = 0; i < n; ++i) e0 += (double)x[s + i] * x[s + i];
  if (e0 < 1e-9) return 0;
  const int most = std::min(2048, n / 2);
  std::vector<double> r(most + 1, 0);
  double top = 0;
  for (int L = 32; L <= most; ++L) {
    double c = 0, e = 0;
    for (int i = 0; i < n - L; ++i) { c += (double)x[s + i] * x[s + i + L]; e += (double)x[s + i + L] * x[s + i + L]; }
    r[L] = c / std::sqrt(e0 * e + 1e-12);
    top = std::max(top, r[L]);
  }
  if (top < .35) return 0;
  for (int L = 33; L < most; ++L) if (r[L] >= .9 * top && r[L] >= r[L - 1] && r[L] >= r[L + 1]) return L;
  return 0;
}
Value row(const std::vector<double>& v) {
  std::vector<Value> o;
  for (double x : v) o.push_back(Value::num(x));
  return fm::makeArr(std::move(o));
}
std::vector<double> rowOf(const Value& v) {
  std::vector<double> o(kHarmonics, 0);
  for (size_t i = 1; i < v.size() && i < o.size(); ++i) if (const double x = v.at(i).num(); std::isfinite(x)) o[i] = x;
  return o;
}
double number(const Value& v) { return v.isNum() ? v.num() : std::atof(std::string(v.str()).c_str()); }
bool venom(const Value& inst) { return inst.get("preset").str() == "venom"; }
}  // namespace

Frame analyse(const Cycle& c) {
  const auto& S = sine();
  const int N = (int)c.size();
  Frame f{std::vector<double>(kHarmonics, 0), std::vector<double>(kHarmonics, 0)};
  if (!N) { f.a[1] = 1; return f; }
  double mean = 0, e = 0;
  for (float x : c) mean += x;
  mean /= N;
  const int st = 2048 / N;
  for (int n = 1; n < kHarmonics; ++n) {
    double s = 0, k = 0;
    for (int i = 0; i < N; ++i) {
      const int ph = (int)(((long long)n * i * st) & 2047);
      const double v = c[i] - mean;
      s += v * S[ph];
      k += v * S[(ph + 512) & 2047];
    }
    f.a[n] = 2 * s / N;
    f.b[n] = 2 * k / N;
    e += f.a[n] * f.a[n] + f.b[n] * f.b[n];
  }
  if (e <= 1e-18) { std::fill(f.a.begin(), f.a.end(), 0.); std::fill(f.b.begin(), f.b.end(), 0.); f.a[1] = 1; return f; }
  const double g = 1 / std::sqrt(e);
  for (int n = 1; n < kHarmonics; ++n) { f.a[n] = round5(f.a[n] * g); f.b[n] = round5(f.b[n] * g); }
  return f;
}

Cycle synth(const Frame& f, int N) {
  const auto& S = sine();
  const int st = 2048 / N;
  std::vector<double> o(N, 0);
  for (int n = 1; n < kHarmonics; ++n) {
    if (f.a[n] == 0 && f.b[n] == 0) continue;
    for (int i = 0; i < N; ++i) {
      const int ph = (int)(((long long)n * i * st) & 2047);
      o[i] += f.a[n] * S[ph] + f.b[n] * S[(ph + 512) & 2047];
    }
  }
  return Cycle(o.begin(), o.end());
}

void normalize(Frame& f) { f = analyse(synth(f, 2048)); }
void smooth(Frame& f) {
  for (int n = 1; n < kHarmonics; ++n) {
    const double g = 1 / (1 + std::pow(n / 24., 2));
    f.a[n] *= g;
    f.b[n] *= g;
  }
  normalize(f);
}
void flip(Frame& f) { for (int n = 1; n < kHarmonics; ++n) { f.a[n] = -f.a[n]; f.b[n] = -f.b[n]; } }

Table make(const std::string& name, const std::vector<Cycle>& cycles) {
  Table t;
  t.name = cut(name.empty() ? "My table" : name, 28);
  for (size_t i = 0; i < cycles.size() && i < (size_t)kFrames; ++i) t.frames.push_back(analyse(cycles[i]));
  return t;
}

std::vector<Cycle> slice(const std::vector<float>& x) {
  const size_t L = x.size();
  std::vector<Cycle> o;
  for (size_t fs : {2048, 1024, 512, 256})
    if (L >= fs && L % fs == 0 && L / fs <= 512) {
      const size_t nf = L / fs, pick = std::min<size_t>(kFrames, nf);
      for (size_t i = 0; i < pick; ++i) o.push_back(cycleAt(x, (pick > 1 ? std::round(i * (nf - 1.) / (pick - 1)) : 0) * fs, (double)fs));
      return o;
    }
  if (L <= 6000) return {cycleAt(x, 0, (double)L)};
  const int W = 4096;
  for (int p = 0; p < kFrames; ++p) {
    const size_t s = (size_t)(p / 15. * (double)(L - W - 1));
    const int T = period(x, s, W);
    o.push_back(cycleAt(x, (double)s, T ? T : 2048));
  }
  return o;
}

Table read(const Value& v) {
  Table t;
  t.number = (long long)number(v.get("k"));
  t.name = std::string(v.get("name").str());
  const Value a = v.get("a"), b = v.get("b");
  for (size_t i = 0; i < a.size() && i < (size_t)kFrames; ++i) t.frames.push_back({rowOf(a.at(i)), rowOf(i < b.size() ? b.at(i) : Value())});
  return t;
}
Value write(const Table& t) {
  std::vector<Value> a, b;
  for (auto& f : t.frames) { a.push_back(row(f.a)); b.push_back(row(f.b)); }
  fm::ObjBuilder o;
  o.set(fm::key("k"), Value::num((double)t.number));
  o.set(fm::key("name"), Value::str(t.name));
  o.set(fm::key("a"), fm::makeArr(std::move(a)));
  o.set(fm::key("b"), fm::makeArr(std::move(b)));
  return o.build();
}
std::vector<Table> readAll(const Value& wtu) {
  std::vector<Table> o;
  for (size_t i = 0; i < wtu.size(); ++i) o.push_back(read(wtu.at(i)));
  return o;
}

long long newNumber(const Value& wtu) {
  static long long last = 0;
  for (size_t i = 0; i < wtu.size(); ++i) last = std::max(last, (long long)number(wtu.at(i).get("k")));
  return last = std::max((long long)std::time(nullptr) - 1780000000LL, last + 1);
}

long long playing(const Value& inst, int osc) {
  if (venom(inst)) return std::max(0LL, (long long)number(inst.get(osc ? "bw" : "aw")) - 16);
  const std::string w(inst.get("wt").str());
  return w.size() > 1 && w[0] == 'u' ? std::atoll(w.c_str() + 1) : 0;
}
Value play(const Value& inst, long long n, int osc) {
  if (venom(inst)) return fm::objWith(inst, fm::key(osc ? "bw" : "aw"), Value::num(n ? (double)(16 + n) : 0));
  return fm::objWith(inst, fm::key("wt"), Value::str(n ? "u" + std::to_string(n) : "basic"));
}
Value repoint(const Value& inst, long long from, long long to) {
  const std::string type(inst.get("preset").str());
  if (type != "wtab" && type != "venom") return Value();
  Value o = inst;
  bool any = false;
  for (int osc = 0; osc < (type == "venom" ? 2 : 1); ++osc)
    if (from && playing(o, osc) == from) { o = play(o, to, osc); any = true; }
  return any ? o : Value();
}

Table copyOf(const Value& inst, const Value& wtu) {
  const long long own = playing(inst);
  Table t;
  if (own)
    for (size_t i = 0; i < wtu.size(); ++i)
      if ((long long)number(wtu.at(i).get("k")) == own) { t = read(wtu.at(i)); t.name = cut(t.name + " copy", 28); }
  if (t.frames.empty() && venom(inst)) {
    const int i = own ? 0 : std::clamp((int)number(inst.get("aw")), -8, 15);
    t = make(builtInTableName(true, std::to_string(i)) + " copy", sound::venomCycles(i));
  } else if (t.frames.empty()) {
    const std::string w = own || inst.get("wt").str().empty() ? "basic" : std::string(inst.get("wt").str());
    t.name = cut(builtInTableName(false, w) + " copy", 28);
    for (auto& a : sound::tableHarmonics(w)) {
      Frame f{a, std::vector<double>(kHarmonics, 0)};
      f.a.resize(kHarmonics, 0);
      for (double& x : f.a) x = round5(x);
      t.frames.push_back(std::move(f));
    }
  }
  t.number = newNumber(wtu);
  return t;
}

}  // namespace fn::dev::wave
