// task BH2 AGC 2: knob steps mid-fall without a click (albus cannot move a knob mid-render). Build and run:
//   g++ -O2 -std=c++17 -Inative/engine/core -Inative/third_party/llvm-libc{,/include} tools/native-lab/bh2_knob_bench.cpp build/libal_fdlibm.a -o /tmp/bkb && /tmp/bkb
// Pass: the second-difference peak in the 15 ms after each step is under 2x that of the same render with no step.
#include "json_value.h"
#include "dev_blackhole.h"
#include <cstdio>
#include <cmath>
#include <string>
using namespace al;
static JValue J(const std::string& s){ JValue v; std::string e; parseJson(s, v, e); return v; }
// chord notes with 5 ms attacks every 400 ms; a knob message at 'at' s; returns the second-difference peak in 15 ms after it
static double run(const char* base, const char* chg, double sr, double at, double* tailPk) {
  RenderContext c; c.sampleRate = sr; c.bpm = 120;
  bh2::BlackHole d(c); d.init(J(base));
  const int B = 64, N = (int)(2.0 * sr); std::vector<float> L(B), R(B), oL(B), oR(B), out(N);
  for (int i0 = 0; i0 < N; i0 += B) {
    if (i0 <= (int)(at * sr) && i0 + B > (int)(at * sr) && chg) d.set(J(chg));
    for (int i = 0; i < B; i++) { int k = i0 + i; double t = k / sr, ph = std::fmod(t, 0.4); double env = std::min(1.0, ph / 0.005);
      double x = 0.3 * env * (std::sin(6.283 * 220 * t) + 0.5 * std::sin(6.283 * 331 * t) + 0.3 * std::sin(6.283 * 1490 * t)); L[i] = R[i] = (float)x; }
    c.currentFrame = i0; d.process(L.data(), R.data(), oL.data(), oR.data(), B);
    for (int i = 0; i < B; i++) if (i0 + i < N) out[i0 + i] = oL[i];
  }
  int a = (int)(at * sr); double pk = 0; for (int k = a; k < a + (int)(0.015 * sr); k++) pk = std::max(pk, (double)std::fabs(out[k] - 2 * out[k - 1] + out[k - 2]));
  double ref = 0; for (int k = a - (int)(0.4 * sr); k < a - (int)(0.4 * sr) + (int)(0.015 * sr); k++) ref = std::max(ref, (double)std::fabs(out[k] - 2 * out[k - 1] + out[k - 2]));
  bool fin = true; for (float v : out) if (!std::isfinite(v)) fin = false;
  if (tailPk) *tailPk = ref;
  return fin ? pk : 1e9;
}
// AGC 10b: Space alone (Mass 0) on a 110 Hz sine, Curve below 0; a knob message at 1 s; second-difference peak in the 100 ms after
static double runSp(const char* base, const char* chg) {
  RenderContext c; c.sampleRate = 48000; c.bpm = 120; bh2::BlackHole d(c); d.init(J(base));
  const int B = 64, N = 96000; std::vector<float> L(B), o1(B), o2(B), out(N);
  for (int i0 = 0; i0 < N; i0 += B) { if (chg && i0 == 48000) d.set(J(chg)); for (int i = 0; i < B; i++) L[i] = (float)(0.3 * std::sin(6.2831853 * 110 * (i0 + i) / 48000.0));
    c.currentFrame = i0; d.process(L.data(), L.data(), o1.data(), o2.data(), B); for (int i = 0; i < B; i++) out[i0 + i] = o1[i]; }
  double pk = 0; for (int k = 48000; k < 48000 + 4800; k++) pk = std::max(pk, (double)std::fabs(out[k] - 2 * out[k - 1] + out[k - 2])); return pk;
}
int main() { int bad = 0;
  struct C { const char* n; const char* b; const char* c; } cs[] = {
    {"smear 0->100", "{\"hor\":700,\"smear\":0,\"turb\":0}", "{\"smear\":100}"},
    {"turb 0->100", "{\"hor\":700,\"turb\":0,\"spin\":0}", "{\"turb\":100}"},
    {"dopp 0->100", "{\"hor\":700,\"spin\":60,\"dopp\":0}", "{\"dopp\":100}"},
    {"mass 30->120", "{\"hor\":700,\"mass\":30}", "{\"mass\":120}"},
    {"insp 0->80", "{\"cap\":80,\"oper\":120,\"insp\":0}", "{\"insp\":80}"},
    {"insp 80->0", "{\"cap\":80,\"oper\":120,\"insp\":80}", "{\"insp\":0}"},
    {"pdel 100->300", "{\"sp\":80,\"pdel\":100}", "{\"pdel\":300}"},
    {"mass 0->60 (id)", "{\"mass\":0}", "{\"mass\":60}"},        // task BH2 (QS2 T6): leaving the identity path
    {"mass 0->ring (id)", "{\"mass\":0}", "{\"ring\":6,\"mass\":40}"},
    {"mass 0->White (id)", "{\"mass\":0}", "{\"pol\":\"White\",\"mass\":60}"},
  };
  for (auto& x : cs) for (double sr : {48000.0}) { double r1; double a = run(x.b, x.c, sr, 1.27, &r1); double r2; double b = run(x.b, nullptr, sr, 1.27, &r2);
    printf("%-14s change %.4f  no-change %.4f  ratio %.2f\n", x.n, a, b, a / std::max(b, 1e-9)); if (a > 2 * b) bad++; }
  { const char* b = "{\"mass\":0,\"sp\":100,\"curve\":-60}"; const double r0 = runSp(b, nullptr);
    for (const char* ch : {"{\"curve\":-20}", "{\"exp\":95}", "{\"pdel\":200}"}) { const double a = runSp(b, ch); printf("space %-14s change %.2e  no-change %.2e  ratio %.2f\n", ch, a, r0, a / r0); if (a > 20 * r0) bad++; } }
  printf("%s\n", bad ? "FAIL" : "PASS"); return bad ? 1 : 0;
}
