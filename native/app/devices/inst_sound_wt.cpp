// Fortuan Native: the waves of Wavetable and Ballistic and the built-in samples, for their pictures (see inst_sound.h).
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <memory>

#include "devices/inst_sound.h"

#define al fn_pic_al  // as in inst_sound.cpp
#include "../../instruments/instrument.h"
#undef REGISTER_AL_INSTRUMENT
#define REGISTER_AL_INSTRUMENT(preset, Type) static_assert(true, "")
#include "../../instruments/builtin_samples.h"
#include "../../instruments/wt_tables.h"
#include "../../instruments/venom.cpp"

namespace fn::dev::sound {
namespace {
constexpr int kPts = 128, kBars = 28;
const double kTurn = 6.283185307179586;
void level(std::vector<float>& w) {
  float m = 1e-9f;
  for (float x : w) m = std::max(m, std::fabs(x));
  for (float& x : w) x /= m;
}
std::function<bool(long long, Parts&)> gOwn;
// the last few waves of a song, by their number: only the one that was not asked for the longest goes (the ones before an
// edit), so the two an instrument draws at the same time stay where they are
template <class K, class T>
struct Recent {
  std::map<K, std::pair<T, long>> m;
  long n = 0;
  T* find(const K& k) {
    auto it = m.find(k);
    if (it == m.end()) return nullptr;
    it->second.second = ++n;
    return &it->second.first;
  }
  T& add(const K& k) {
    if (m.size() > 12) m.erase(std::min_element(m.begin(), m.end(), [](auto& a, auto& b) { return a.second.second < b.second.second; }));
    auto& e = m[k];
    e.second = ++n;
    return e.first;
  }
};
// a table of the song itself, `frames` steps along it; null: there is none with that number
const WaveTable* own(long long number, int frames) {
  static Recent<std::pair<long long, int>, WaveTable> made;
  if (const WaveTable* T = made.find({number, frames})) return T;
  Parts P;
  if (!gOwn || !gOwn(number, P) || P.a.empty() || P.b.size() != P.a.size()) return nullptr;
  WaveTable& T = made.add({number, frames});
  const int n = (int)P.a.size();
  auto at = [](const std::vector<double>& v, int h) { return h < (int)v.size() ? v[h] : 0.; };
  for (int f = 0; f < frames; ++f) {
    const double p = f / double(frames - 1) * (n - 1);
    const int i0 = std::min(n - 1, (int)p), i1 = std::min(n - 1, i0 + 1);
    const double t = p - i0;
    std::vector<float> w(kPts), bars(kBars + 1);
    std::vector<double> A(64), B(64);
    for (int h = 1; h < 64; ++h) {
      A[h] = at(P.a[i0], h) * (1 - t) + at(P.a[i1], h) * t;
      B[h] = at(P.b[i0], h) * (1 - t) + at(P.b[i1], h) * t;
      if (h <= kBars) bars[h] = (float)std::hypot(A[h], B[h]);
    }
    for (int k = 0; k < kPts; ++k) {
      double v = 0;
      for (int h = 1; h < 64; ++h) v += A[h] * std::sin(kTurn * h * k / kPts) + B[h] * std::cos(kTurn * h * k / kPts);
      w[k] = (float)v;
    }
    level(w);
    T.w.push_back(std::move(w));
    T.a.push_back(std::move(bars));
  }
  return &T;
}
}  // namespace

void setOwnTables(std::function<bool(long long, Parts&)> f) { gOwn = std::move(f); }

namespace {
std::function<bool(long long, CastShape&)> gCasts;
}
void setOwnCasts(std::function<bool(long long, CastShape&)> f) { gCasts = std::move(f); }
const CastShape* ownCast(long long number) {
  if (number <= 0) return nullptr;
  static Recent<long long, CastShape> made;
  if (const CastShape* c = made.find(number)) return c;
  CastShape s;
  if (!gCasts || !gCasts(number, s) || s.w.empty() || s.pos.size() != s.w.size()) return nullptr;
  for (auto& w : s.w) if (w.empty()) return nullptr;
  return &(made.add(number) = std::move(s));
}

std::vector<std::vector<double>> tableHarmonics(const std::string& name) {
  namespace wt = fn_pic_al::inst::wtt;
  int ti = 0;
  for (int i = 0; i < wt::kNT; ++i) if (name == wt::kWtNames[i]) ti = i;
  std::vector<std::vector<double>> o;
  for (int f = 0; f < wt::WTF; ++f) { const auto a = wt::wtFrame(ti, f); o.emplace_back(a.begin(), a.end()); }
  return o;
}

std::vector<std::vector<float>> venomCycles(int i) {
  namespace v = fn_pic_al::inst;
  const std::vector<float> b = v::buildTable(v::tabIndex(i));
  std::vector<std::vector<float>> o;
  for (int f = 0; f < v::NF; ++f) { const float* p = b.data() + (size_t)(f * v::NM) * v::TW; o.emplace_back(p, p + v::TS); }
  return o;
}

const WaveTable& wavetable(const std::string& name) {
  namespace wt = fn_pic_al::inst::wtt;
  if (name.size() > 1 && name[0] == 'u')
    if (const WaveTable* T = own(std::atoll(name.c_str() + 1), wt::WTF)) return *T;
  static std::map<std::string, WaveTable> made;
  int ti = 0;
  for (int i = 0; i < wt::kNT; ++i) if (name == wt::kWtNames[i]) ti = i;
  WaveTable& T = made[wt::kWtNames[ti]];
  if (!T.w.empty()) return T;
  for (int f = 0; f < wt::WTF; ++f) {
    const auto a = wt::wtFrame(ti, f);
    std::vector<float> w(kPts);
    for (int k = 0; k < kPts; ++k) {
      double v = 0;
      for (int n = 1; n < 64; ++n) v += a[n] * std::sin(kTurn * n * k / kPts);
      w[k] = (float)v;
    }
    level(w);
    T.w.push_back(std::move(w));
    T.a.emplace_back(a.begin(), a.begin() + kBars + 1);
  }
  return T;
}

const WaveTable& venomTable(long long number) {
  if (number >= 16)
    if (const WaveTable* T = own(number - 16, fn_pic_al::inst::NF)) return *T;
  static std::map<int, WaveTable> made;
  const int i = fn_pic_al::inst::tabIndex(number);
  WaveTable& T = made[i];
  if (!T.w.empty()) return T;
  const std::vector<float> b = fn_pic_al::inst::buildTable(i);
  for (int f = 0; f < fn_pic_al::inst::NF; ++f) {
    std::vector<float> w(kPts);
    for (int k = 0; k < kPts; ++k) w[k] = b[(size_t)(f * fn_pic_al::inst::NM) * fn_pic_al::inst::TW + k * fn_pic_al::inst::TS / kPts];
    T.w.push_back(std::move(w));
  }
  return T;
}

std::vector<float> builtInSample(const std::string& id, double sr) {
  auto b = fn_pic_al::inst::smp::makeBuiltIn(id == "@glass" || id == "@rain" ? id : "@choir", sr);
  return *b.L;
}

}  // namespace fn::dev::sound
