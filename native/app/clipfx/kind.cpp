// Fortuan Native: see kind.h.
#include "clipfx/kind.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <complex>

#include "../../dsp/al_fft.h"

namespace fn::clipfx {

const char* const kKindName[kKinds] = {"Vocals", "Drums", "Speech", "Guitar and keys"};

namespace {
constexpr double kRate = 16000;  // everything is heard at this rate, so a recording's own rate makes no difference
constexpr int kWin = 1024, kHop = 320, kEnv = 32;
constexpr double kPiece = 4;     // seconds
constexpr int kPieces = 8;

// a piece of the clip, both channels together, at kRate
std::vector<float> heard(const Buf& a, size_t from, size_t n) {
  const double step = a.sr / kRate, cut = std::min(1.0, 1 / step) * 0.94;
  const int half = (int)std::ceil(12 * std::max(1.0, step));
  const size_t frames = a.frames();
  std::vector<float> in(n + 2 * (size_t)half + 2, 0.f);
  for (const auto& c : a.ch)
    for (size_t i = 0; i < in.size(); ++i) {
      const ptrdiff_t q = (ptrdiff_t)(from + i) - half;
      if (q >= 0 && (size_t)q < frames) in[i] += c[(size_t)q] / (float)a.ch.size();
    }
  constexpr int kPhases = 32;
  std::vector<float> tap((size_t)(kPhases + 1) * (size_t)(2 * half + 1));
  for (int p = 0; p <= kPhases; ++p)
    for (int k = -half; k <= half; ++k) {
      const double t = k - (double)p / kPhases, x = kPi * t * cut, w = std::fabs(t) >= half ? 0 : 0.5 + 0.5 * std::cos(kPi * t / half);
      tap[(size_t)p * (size_t)(2 * half + 1) + (size_t)(k + half)] = (float)((std::fabs(x) < 1e-9 ? 1 : std::sin(x) / x) * w * cut);
    }
  std::vector<float> out((size_t)((double)n / step));
  for (size_t i = 0; i < out.size(); ++i) {
    const double at = (double)i * step;
    const size_t q = (size_t)at;
    const float* t = &tap[(size_t)std::lround((at - (double)q) * kPhases) * (size_t)(2 * half + 1)];
    const float* x = &in[q];
    float s = 0;
    for (int k = 0; k <= 2 * half; ++k) s += x[k] * t[k];
    out[i] = s;
  }
  return out;
}

double dbOf(double p) { return 10 * std::log10(std::max(p, 1e-12)); }
double part(std::vector<double> v, double q) {
  if (v.empty()) return 0;
  const size_t i = (size_t)std::lround(q * (double)(v.size() - 1));
  std::nth_element(v.begin(), v.begin() + (ptrdiff_t)i, v.end());
  return v[i];
}
double mean(const std::vector<double>& v) { double s = 0; for (double x : v) s += x; return v.empty() ? 0 : s / (double)v.size(); }
double spread(const std::vector<double>& v) { const double m = mean(v); double s = 0; for (double x : v) s += (x - m) * (x - m); return v.empty() ? 0 : std::sqrt(s / (double)v.size()); }
double together(const std::vector<double>& a, const std::vector<double>& b) {
  const double ma = mean(a), mb = mean(b);
  double ab = 0, aa = 1e-9, bb = 1e-9;
  for (size_t i = 0; i < a.size(); ++i) { ab += (a[i] - ma) * (b[i] - mb); aa += (a[i] - ma) * (a[i] - ma); bb += (b[i] - mb) * (b[i] - mb); }
  return ab / std::sqrt(aa * bb);
}
}  // namespace

KindMarks kindMarks(const Buf& a) {
  KindMarks R;
  const size_t n = a.frames(), one = (size_t)(kPiece * a.sr);
  if (a.ch.empty() || n < (size_t)(0.25 * a.sr)) return R;
  // where it sounds: pieces of four seconds, without the ones 30 dB under the loudest, spread over the clip
  std::vector<std::pair<size_t, double>> all;
  double top = 0;
  for (size_t at = 0; at < n; at += one) {
    double s = 0;
    const size_t e = std::min(n, at + one);
    for (const auto& c : a.ch) for (size_t i = at; i < e; i += 7) s += (double)c[i] * c[i];
    all.push_back({at, s});
    top = std::max(top, s);
  }
  if (top <= 1e-9) return R;
  std::erase_if(all, [&](const auto& p) { return p.second < top * 1e-3; });
  std::vector<size_t> pick;
  const int k = std::min<int>(kPieces, (int)all.size());
  for (int i = 0; i < k; ++i) pick.push_back(all[(size_t)((double)(i + 0.5) * (double)all.size() / k)].first);

  al::dsp::RealFft<float> spec((size_t)kWin), corr((size_t)kWin * 2);
  std::vector<std::complex<float>> X((size_t)kWin / 2 + 1), C((size_t)kWin + 1);
  std::vector<float> win((size_t)kWin), buf((size_t)kWin), pad((size_t)kWin * 2), ac((size_t)kWin * 2);
  for (int i = 0; i < kWin; ++i) win[(size_t)i] = (float)(0.5 - 0.5 * std::cos(2 * kPi * (i + 0.5) / kWin));
  const double hz = kRate / kWin;
  struct Frame { double db, clear, st, high, low, mid, flat, cent; bool next; };
  std::vector<Frame> F;
  std::vector<double> rises, falls, flux, wave;
  for (size_t at : pick) {
    const std::vector<float> x = heard(a, at, std::min(one, n - at));
    if (x.size() < (size_t)kWin) continue;
    // ---- the level every 2 ms: how it starts and dies away
    std::vector<double> E(x.size() / kEnv);
    double most = -200;
    for (size_t i = 0; i < E.size(); ++i) { double s = 0; for (int q = 0; q < kEnv; ++q) s += (double)x[i * kEnv + (size_t)q] * x[i * kEnv + (size_t)q]; E[i] = dbOf(s / kEnv); most = std::max(most, E[i]); }
    std::vector<double> S(E.size());  // 10 ms
    for (size_t i = 0; i < E.size(); ++i) { double s = 0; int c = 0; for (size_t q = i > 2 ? i - 2 : 0; q <= i + 2 && q < E.size(); ++q) { s += std::pow(10, E[q] / 10); ++c; } S[i] = std::max(most - 50, dbOf(s / c)); }
    size_t last = 0;
    for (size_t i = 25; i + 60 < S.size(); ++i) {
      if (S[i] < most - 25) continue;
      if (i < last + 25) continue;
      const double before = *std::min_element(S.begin() + (ptrdiff_t)i - 25, S.begin() + (ptrdiff_t)i);
      if (S[i] - before < 9 || S[i] < *std::max_element(S.begin() + (ptrdiff_t)i, S.begin() + (ptrdiff_t)i + 6)) continue;
      last = i;
      rises.push_back(S[i] - S[i - 6]);        // dB in the last 12 ms before its top
      falls.push_back(S[i] - S[i + 50]);       // dB lost 100 ms after it
    }
    // ---- a voice speaks 3 to 7 syllables a second
    double in = 0, sum = 1e-9;
    std::vector<double> L;
    for (size_t i = 0; i + 5 <= S.size(); i += 5) L.push_back(S[i]);
    const double ml = mean(L);
    for (double f = 0.5; f < 16; f *= 1.19) {
      double re = 0, im = 0;
      for (size_t i = 0; i < L.size(); ++i) { const double w = 2 * kPi * f * (double)i * 0.01; re += (L[i] - ml) * std::cos(w); im += (L[i] - ml) * std::sin(w); }
      const double p = re * re + im * im;
      sum += p;
      if (f > 2.5 && f < 8) in += p;
    }
    wave.push_back(in / sum);
    // ---- the frames that sound
    std::vector<double> was;
    bool next = false;
    for (size_t i = 0; i + (size_t)kWin <= x.size(); i += (size_t)kHop) {
      double e = 0;
      for (int q = 0; q < kWin; ++q) { buf[(size_t)q] = x[i + (size_t)q] * win[(size_t)q]; e += (double)buf[(size_t)q] * buf[(size_t)q]; }
      Frame f{dbOf(e / kWin / 0.375), 0, 0, 0, 0, 0, 0, 0, next};
      if (f.db < most - 32) { next = false; was.clear(); continue; }
      next = true;
      spec.forward(buf.data(), X.data());
      double tot = 1e-12, hi = 0, lo = 0, mi = 0, ce = 0, lg = 0;
      int cnt = 0;
      std::vector<double> bands(24, 0);
      for (int b = (int)(50 / hz) + 1; b * hz < 7400; ++b) {
        const double p = std::norm(X[(size_t)b]) + 1e-14, h = b * hz;
        tot += p; ce += p * h; lg += std::log(p); ++cnt;
        if (h > 4000) hi += p;
        if (h < 180) lo += p;
        if (h > 300 && h < 3000) mi += p;
        bands[(size_t)std::min(23.0, 24 * std::log2(1 + h / 500) / std::log2(1 + 7400 / 500.0))] += p;
      }
      f.high = dbOf(hi / tot + 1e-5); f.low = dbOf(lo / tot + 1e-5); f.mid = mi / tot; f.cent = std::log2(std::max(50.0, ce / tot));
      f.flat = lg / cnt / std::log(10) * 10 - dbOf(tot / cnt);
      std::vector<double> now(24);
      for (size_t b = 0; b < 24; ++b) now[b] = std::sqrt(bands[b] / tot);
      if (!was.empty()) { double d = 0; for (size_t b = 0; b < 24; ++b) d += now[b] * was[b]; flux.push_back(1 - d); }
      was = now;
      // the pitch: how well the sound repeats itself, 65 to 1000 Hz
      std::fill(pad.begin(), pad.end(), 0.f);
      std::copy(x.begin() + (ptrdiff_t)i, x.begin() + (ptrdiff_t)i + kWin, pad.begin());
      corr.forward(pad.data(), C.data());
      for (auto& q : C) q = {std::norm(q), 0};
      corr.inverse(C.data(), ac.data());
      double head = 0, tail = 0;
      for (int q = 0; q < kWin; ++q) { const double v = (double)x[i + (size_t)q] * x[i + (size_t)q]; head += v; tail += v; }
      std::vector<double> N(260, 0);
      for (int lag = 0; lag < 260; ++lag) {
        N[(size_t)lag] = 2 * ac[(size_t)lag] / std::max(1e-9, head + tail);
        head -= (double)x[i + (size_t)(kWin - 1 - lag)] * x[i + (size_t)(kWin - 1 - lag)];
        tail -= (double)x[i + (size_t)lag] * x[i + (size_t)lag];
      }
      double best = 0;
      for (int lag = 16; lag < 247; ++lag) if (N[(size_t)lag] >= N[(size_t)lag - 1] && N[(size_t)lag] > N[(size_t)lag + 1]) best = std::max(best, N[(size_t)lag]);
      for (int lag = 16; lag < 247; ++lag)
        if (N[(size_t)lag] >= N[(size_t)lag - 1] && N[(size_t)lag] > N[(size_t)lag + 1] && N[(size_t)lag] > 0.9 * best) {
          const double a0 = N[(size_t)lag - 1], b0 = N[(size_t)lag], c0 = N[(size_t)lag + 1], d = a0 - 2 * b0 + c0;
          f.st = 12 * std::log2(kRate / (lag + (std::fabs(d) > 1e-12 ? 0.5 * (a0 - c0) / d : 0)) / 55);
          break;
        }
      f.clear = std::clamp(best, 0.0, 1.0);
      F.push_back(f);
    }
  }
  if (F.size() < 8) return R;
  std::vector<double> clear, high, low, mid, flat, cent, st, jump, runs;
  double steady = 0, pairs = 0, run = 0;
  for (size_t i = 0; i < F.size(); ++i) {
    const Frame& f = F[i];
    clear.push_back(f.clear); high.push_back(f.high); low.push_back(f.low); mid.push_back(f.mid); flat.push_back(f.flat); cent.push_back(f.cent);
    if (f.clear > 0.75) st.push_back(f.st);
    if (i && f.next && f.clear > 0.75 && F[i - 1].clear > 0.75) {
      const double d = std::fabs(f.st - F[i - 1].st);
      ++pairs;
      if (d < 0.22) { ++steady; ++run; } else { runs.push_back(run); run = 0; }
      if (d < 4) jump.push_back(d);
    } else { if (run) runs.push_back(run); run = 0; }
  }
  if (run) runs.push_back(run);
  double voiced = 0;
  for (double c : clear) voiced += c > 0.75;
  R.ok = true;
  R.v = {voiced / (double)F.size(),
         mean(clear),
         pairs > 5 ? steady / pairs : 0,
         part(jump, 0.5),
         std::log2(1 + part(runs, 0.9)),
         st.empty() ? 0 : part(st, 0.5) / 12,
         st.empty() ? 0 : (part(st, 0.9) - part(st, 0.1)) / 12,
         mean(high) / 10,
         spread(high) / 10,
         together(clear, high),
         mean(low) / 10,
         mean(mid),
         mean(flat) / 10,
         spread(flat) / 10,
         mean(cent),
         spread(cent),
         mean(flux) * 5,
         rises.empty() ? 0 : part(rises, 0.6) / 10,
         falls.empty() ? 0 : part(falls, 0.5) / 10,
         mean(wave)};
  return R;
}

namespace {
// how much each mark speaks for each kind, and where it starts from. Worked out from 741 recordings (voices, drum kits, basses and
// other instruments of 90 songs, single drums, readers in five languages); songs it had not heard: 93 % right
const double kFor[kKinds][kKindMarks + 1] = {
    {0.7859, 0.7140, -0.2177, -0.1555, 0.0658, 0.2085, -0.0965, -0.0213, -0.6559, -1.0544, -0.8286, 1.0086, 0.1668, -1.1677, 0.1986, 0.6099,
     0.9079, -0.3415, -1.0806, -3.0359, -2.2716},
    {-0.7182, -1.1995, -0.7708, 1.3545, -0.1859, 0.0682, 0.3084, 0.4660, -0.4783, 1.7076, 0.1730, -2.3020, 0.2035, 0.4191, -0.1929, 1.3156,
     -3.4240, 0.4348, 1.1512, 1.3053, 4.7403},
    {1.2268, 1.5085, -0.2983, 0.8390, -0.1763, -0.2924, -0.4302, -0.3267, 2.8794, -1.4215, 0.4271, 0.6746, -0.1089, 0.0152, -0.2355,
     -0.4761, 10.2524, -0.2937, 0.5344, -3.1250, -2.9757},
    {-1.2945, -1.0230, 1.2868, -2.0380, 0.2964, 0.0157, 0.2183, -0.1181, -1.7452, 0.7683, 0.2285, 0.6187, -0.2614, 0.7334, 0.2298, -1.4493,
     -7.7363, 0.2005, -0.6050, 4.8557, 0.5069},
};
constexpr double kSpeechLess = 0.6;  // a voice in a song is sung more often than spoken

struct Word { const char* w; Kind k; bool whole; };
const Word kWords[] = {
    {"speech", Kind::Speech, false}, {"spoken", Kind::Speech, false}, {"podcast", Kind::Speech, false}, {"dialog", Kind::Speech, false}, {"narrat", Kind::Speech, false},
    {"interview", Kind::Speech, false}, {"voiceover", Kind::Speech, false}, {"talk", Kind::Speech, true},
    {"vox", Kind::Vocals, false}, {"vocal", Kind::Vocals, false}, {"voc", Kind::Vocals, true}, {"vocs", Kind::Vocals, true}, {"sing", Kind::Vocals, true}, {"singer", Kind::Vocals, true},
    {"singing", Kind::Vocals, true}, {"choir", Kind::Vocals, false}, {"adlib", Kind::Vocals, false}, {"acapella", Kind::Vocals, false},
    {"drum", Kind::Drums, false}, {"kick", Kind::Drums, false}, {"snare", Kind::Drums, false}, {"hat", Kind::Drums, true}, {"hats", Kind::Drums, true}, {"hihat", Kind::Drums, false},
    {"tom", Kind::Drums, true}, {"toms", Kind::Drums, true}, {"perc", Kind::Drums, false}, {"clap", Kind::Drums, false}, {"cymbal", Kind::Drums, false}, {"overhead", Kind::Drums, false},
    {"guitar", Kind::Instrument, false}, {"gtr", Kind::Instrument, false}, {"piano", Kind::Instrument, false}, {"keys", Kind::Instrument, true}, {"synth", Kind::Instrument, false},
    {"bass", Kind::Instrument, true}, {"strings", Kind::Instrument, true}, {"organ", Kind::Instrument, true}, {"rhodes", Kind::Instrument, false}, {"violin", Kind::Instrument, false},
    {"cello", Kind::Instrument, false}, {"sax", Kind::Instrument, false}, {"trumpet", Kind::Instrument, false}, {"flute", Kind::Instrument, false},
};
}  // namespace

KindHeard kindOf(const Buf& a, const std::string& name) {
  std::array<double, kKinds> s{};
  if (const KindMarks m = kindMarks(a); m.ok)
    for (int k = 0; k < kKinds; ++k) {
      s[(size_t)k] = kFor[k][kKindMarks] - (k == (int)Kind::Speech ? kSpeechLess : 0);
      for (int i = 0; i < kKindMarks; ++i) s[(size_t)k] += kFor[k][i] * m.v[(size_t)i];
    }
  // words of the name, each one counted once for its kind
  std::string low;
  for (char c : name) low += std::isalpha((unsigned char)c) ? (char)std::tolower((unsigned char)c) : ' ';
  low = " " + low + " ";
  std::array<bool, kKinds> said{};
  for (const Word& w : kWords)
    if (low.find(std::string(" ") + w.w + (w.whole ? " " : "")) != std::string::npos) said[(size_t)w.k] = true;
  for (int k = 0; k < kKinds; ++k) if (said[(size_t)k]) s[(size_t)k] += 3;
  KindHeard r;
  const double top = *std::max_element(s.begin(), s.end());
  double sum = 0;
  for (int k = 0; k < kKinds; ++k) sum += r.p[(size_t)k] = std::exp(s[(size_t)k] - top);
  for (double& p : r.p) p /= sum;
  r.kind = (Kind)(std::max_element(r.p.begin(), r.p.end()) - r.p.begin());
  return r;
}

}  // namespace fn::clipfx
