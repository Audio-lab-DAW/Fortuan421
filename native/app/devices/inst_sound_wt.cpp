// Fortuan Native: the waves of Wavetable and Venom and the built-in samples, for their pictures (see inst_sound.h).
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
}  // namespace

const WaveTable& wavetable(const std::string& name) {
  namespace wt = fn_pic_al::inst::wtt;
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

const WaveTable& venomTable(int i) {
  static std::map<int, WaveTable> made;
  i = std::clamp(i, 0, fn_pic_al::inst::NTAB - 1);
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
