// Fortuan Native: how well timing/beats.cpp follows made-up free playing, and timing/lineup.cpp finds the words of a second voice.
// Not part of the build or the checks: a bench for whoever tunes them. Numbers in docs/native-ui/tempo-lineup.md.
//   g++ -O2 -std=c++20 -Inative/app -Inative/third_party/llvm-libc tools/native-app/timing_eval.cpp native/app/timing/{beats,frames,lineup}.cpp native/app/midiwin/pulse.cpp -o /tmp/timing_eval
//   /tmp/timing_eval [recordings of each kind, 40]
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

#include "timing/beats.h"
#include "timing/lineup.h"

using namespace fn::timing;
static std::mt19937 R(7);
static double U(double a, double b) { return std::uniform_real_distribution<double>(a, b)(R); }
static double bell(double s) { return std::normal_distribution<double>(0, s)(R); }

// a player: a tempo that wanders (up to `swing` away), accents on 1, notes left out, `off` seconds beside the beat
struct Take { std::vector<Press> p; std::vector<double> beat; };
static Take play(const std::string& kind, double bpm, int bars, double swing, double off) {
  Take k;
  double t = U(0, 1.5);
  const double a = U(0, 6.28), b = U(0, 6.28);
  const int n = bars * 4;
  for (int i = 0; i <= n; ++i) {
    k.beat.push_back(t);
    const double x = (double)i / n, T = 60 / (bpm * (1 + swing * (0.6 * std::sin(6.28 * x + a) + 0.4 * std::sin(17 * x + b))));
    auto hit = [&](double at, double w, double low) { k.p.push_back({t + at * T + bell(off), w, low}); };
    const bool one = i % 4 == 0;
    if (i == n) { hit(0, 1, 5); break; }
    if (kind == "drums") { hit(0, one ? 12 : 9, i % 2 ? 1 : 12); hit(0.5, 5, 0); }
    else if (kind == "strum") { if (one || U(0, 1) < .85) hit(0, one ? 12 : 8, one ? 9 : 4); if (U(0, 1) < .7) hit(.5, 6, 3); if (U(0, 1) < .2) hit(.75, 5, 2); }
    else if (kind == "piano") { if (i % 2 == 0 || U(0, 1) < .6) hit(0, one ? 10 : 7, one ? 10 : 3); if (U(0, 1) < .5) hit(.5, 5, 1); if (U(0, 1) < .15) hit(.25, 4, 1); }
    else if (kind == "sparse") { if (i % 2 == 0) hit(0, one ? 10 : 7, one ? 8 : 3); else if (U(0, 1) < .3) hit(.5, 5, 1); }
    else if (kind == "rests") { if ((i / 8) % 4 != 3 || i % 8 == 0) hit(0, one ? 10 : 7, one ? 8 : 3); if ((i / 8) % 4 != 3 && U(0, 1) < .6) hit(.5, 5, 1); }
    t += T;
  }
  std::sort(k.p.begin(), k.p.end(), [](auto& a, auto& b) { return a.t < b.t; });
  return k;
}

// a sung word: a tone with overtones shaped by two formants, a noise at its start for some
struct Word { double a, len, hz, f1, f2, noise; };
static std::vector<float> sing(const std::vector<Word>& W, double secs, double pitch, double tone, double hiss, bool gaps) {
  const double sr = 48000;
  std::vector<float> o((size_t)(secs * sr), 0.f);
  for (auto& w : W) {
    double ph = 0;
    const size_t i0 = (size_t)std::max(0.0, w.a * sr), i1 = std::min(o.size(), (size_t)((w.a + w.len) * sr));
    for (size_t i = i0; i < i1; ++i) {
      const double t = (i - i0) / sr, x = t / w.len, hz = w.hz * pitch * (1 + .01 * std::sin(6.28 * 5.5 * t));
      ph += 6.283185 * hz / sr;
      double v = 0;
      for (int h = 1; h <= 14; ++h) { const double f = h * hz; v += std::sin(h * ph) / std::pow(h, tone) * (.15 + std::exp(-std::pow((f - w.f1) / 160, 2)) + .7 * std::exp(-std::pow((f - w.f2) / 260, 2))); }
      const double e = std::min({1.0, t / .02, (w.len - t) / (gaps ? .05 : .015)}) * (.7 + .3 * std::sin(3.14 * x));
      o[i] += (float)(.2 * v * e);
      if (t < w.noise) o[i] += (float)(U(-.12, .12) * std::sin(3.14 * t / w.noise));
    }
  }
  for (float& v : o) v += (float)U(-hiss, hiss);
  return o;
}

int main(int argc, char** argv) {
  const int N = argc > 1 ? std::atoi(argv[1]) : 40;
  std::printf("beats: within 40 ms of the played ones (also counted right at half or double speed)\n");
  for (double swing : {.03, .1, .2})
    for (const char* kind : {"drums", "strum", "piano", "sparse", "rests"}) {
      int good = 0, oct = 0, none = 0, one = 0;
      double all = 0, err = 0;
      for (int i = 0; i < N; ++i) {
        const Take k = play(kind, U(70, 150), 16, swing, .012);
        const Beats b = findBeats(k.p);
        if (!b.found) { ++none; continue; }
        auto score = [&](const std::vector<double>& real) {
          int ok = 0;
          for (double t : b.at) { double d = 1; for (double r : real) d = std::min(d, std::fabs(r - t)); ok += d < .04; if (d < .04) err += d; }
          return (double)ok / (double)std::max(b.at.size(), real.size());
        };
        std::vector<double> half, half2, twice;
        for (size_t j = 0; j < k.beat.size(); ++j) { (j % 2 ? half2 : half).push_back(k.beat[j]); twice.push_back(k.beat[j]); if (j + 1 < k.beat.size()) twice.push_back((k.beat[j] + k.beat[j + 1]) / 2); }
        const double s = score(k.beat), h = std::max({score(half), score(half2), score(twice)});
        all += std::max(s, h);
        if (s > .9) { ++good; double d = 9; for (size_t j = 0; j < k.beat.size(); j += 4) d = std::min(d, std::fabs(k.beat[j] - b.at[(size_t)b.one])); one += d < .05; }
        else if (h > .9) ++oct;
      }
      std::printf("  tempo +-%2.0f %%  %-7s right %3d%%  half/double %3d%%  none %3d%%  beat 1 right %3d%% of the right ones  beats on average %3.0f%%\n", swing * 100, kind, 100 * good / N, 100 * oct / N, 100 * none / N, good ? 100 * one / good : 0, 100 * all / N);
    }
  std::printf("words: how far they are from the lead's, before and after (starts), milliseconds\n");
  for (const char* kind : {"double", "octave", "backing", "di+amp", "legato", "same"}) {
    const std::string q = kind;
    double was = 0, is = 0, worst = 0, ends = 0;
    int c = 0, missed = 0, ce = 0;
    for (int i = 0; i < std::max(2, N / 8); ++i) {
      std::vector<Word> A, B;
      double t = .4;
      for (int j = 0; j < 14; ++j) {
        const double len = U(.16, .6), hz = 110 * std::pow(2, U(0, 1.2));
        A.push_back({t, len, hz, U(300, 800), U(1000, 2600), j % 3 ? .0 : .05});
        t += len + (q == "legato" ? .0 : U(.0, 1) < .3 ? U(.3, .7) : U(.05, .15));
      }
      double d = q == "same" ? 0 : U(-.1, .1);
      for (auto w : A) {
        if (q != "same") d = std::clamp(d + U(-.09, .09), -.25, .25);
        w.a += d;
        w.len *= q == "same" ? 1 : U(.85, 1.15);
        if (q != "di+amp") { w.f1 *= U(.9, 1.1); w.f2 *= U(.9, 1.1); }
        B.push_back(w);
      }
      for (size_t j = 1; j < B.size(); ++j) B[j - 1].len = std::min(B[j - 1].len, std::max(.08, B[j].a - B[j - 1].a - (q == "legato" ? 0 : .02)));
      const auto a = sing(A, t + 1, 1, 1, .0005, true), b = sing(B, t + 1, q == "octave" ? 2 : q == "backing" ? 1.26 : 1, q == "di+amp" ? .5 : 1.1, .001, true);
      const auto P = lineUp(framesOf(a.data(), nullptr, a.size(), 48000), framesOf(b.data(), nullptr, b.size(), 48000), .5);
      auto put = [&](double x) {
        if (P.empty()) return x;
        if (x <= P[0].from) return x + P[0].to - P[0].from;
        for (size_t k = 1; k < P.size(); ++k) if (x <= P[k].from) return P[k - 1].to + (P[k].to - P[k - 1].to) * (x - P[k - 1].from) / (P[k].from - P[k - 1].from);
        return x + P.back().to - P.back().from;
      };
      for (size_t j = 0; j < A.size(); ++j) {
        const double e0 = std::fabs(B[j].a - A[j].a), e1 = std::fabs(put(B[j].a) - A[j].a);
        was += e0; is += e1; worst = std::max(worst, e1); ++c;
        missed += e1 > .04;
        ends += std::fabs(put(B[j].a + B[j].len) - A[j].a - A[j].len); ++ce;
      }
    }
    std::printf("  %-8s before %4.0f  after %4.0f  worst %4.0f  over 40 ms %3d%%  ends after %4.0f\n", kind, 1000 * was / c, 1000 * is / c, 1000 * worst, 100 * missed / c, 1000 * ends / ce);
  }
}
