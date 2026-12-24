// Makes native/app/devices/synapse_table.h: what Synapse's own networks do with a made-up beat, so that its picture can show the
// four Shapes, Width and Noise without running a network in the app.
//   synapse_picture OUT.h
// For each model: how the eight directions move over one second of the beat, and how loud the sixteen bands come out, the tone
// and the noise by themselves, with every control at rest, then with one Shape at -3, -1.5, 1.5, 3 and with Width at 0, 50, 150,
// 200 %, and one Shape at a time with Width at 0. The picture adds these up, which is close but not exact: the network is not linear.
// Build (repository's root; cmake -S native/instruments -B /tmp/binst && cmake --build /tmp/binst --target al_instruments):
//   g++ -O2 -std=c++20 -mno-sse4.2 -DLIBC_NAMESPACE=__llvm_libc_al -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include \
//       tools/native-lab/synapse_picture.cpp /tmp/binst/CMakeFiles/al_instruments.dir/*.o -o /tmp/synapse_picture
//   (add the .a files that build's inst_check links)
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "../../native/instruments/synapse_nn.h"

using namespace al::snps;
namespace {
constexpr double kRate = 48000;
std::vector<float> beat() {  // two seconds at 120 BPM: kick, snare, hats, and a bass note under them
  std::vector<float> x((size_t)(2 * kRate), 0.f);
  uint32_t r = 7;
  auto noise = [&] { r = r * 1664525u + 1013904223u; return (double)(r >> 8) / 8388608. - 1; };
  auto add = [&](double at, double len, auto&& f) { for (size_t i = 0, a = (size_t)(at * kRate); i < (size_t)(len * kRate) && a + i < x.size(); ++i) x[a + i] += (float)f((double)i / kRate); };
  for (double t : {0., .5, 1., 1.5}) add(t, .22, [](double s) { return .5 * std::sin(6.2831853 * (48 * s + 5.5 * (1 - std::exp(-s * 28)))) * std::exp(-s * 14); });
  for (double t : {.5, 1.5}) { double lp = 0; add(t, .18, [&](double s) { lp += (noise() - lp) * .5; return (.28 * lp + .16 * std::sin(6.2831853 * 190 * s)) * std::exp(-s * 24); }); }
  for (int k = 0; k < 8; ++k) { double was = 0; add(k * .25 + .125, .06, [&](double s) { const double n = noise(), h = n - was; was = n; return .09 * h * std::exp(-s * 70); }); }
  for (int k = 0; k < 8; ++k) add(k * .25, .2, [&](double s) { double v = 0; for (int h = 1; h < 14; ++h) v += std::sin(6.2831853 * (k % 4 == 3 ? 73.4 : 55) * h * s) / h; return .1 * v * std::min(1., s * 300) * std::min(1., (.2 - s) * 60); });
  return x;
}
struct Run { std::array<double, kM> power{}; std::vector<std::array<float, 8>> z; double in = 0; };
Run run(const Model& m, const std::vector<float>& x, const Controls& k) {
  Stream s;
  s.make(&m);
  Run o;
  int n = 0;
  for (int turn = 0; turn < 2; ++turn)  // the second time round counts: the network has heard the beat before it
    for (float v : x) {
      if (!s.push(v)) continue;
      s.decode(k);
      if (!turn) continue;
      ++n;
      for (int b = 0; b < kM; ++b) o.power[(size_t)b] += (double)s.bandLv[b] * s.bandLv[b];
      std::array<float, 8> z;
      for (int j = 0; j < 8; ++j) z[(size_t)j] = s.zPca[j];
      o.z.push_back(z);
    }
  for (double& p : o.power) p /= n;
  return o;
}
int db(double p) { return (int)std::lround(std::max(-100., 10 * std::log10(std::max(1e-12, p))) * 2); }  // half decibels
}  // namespace

int main(int n, char** v) {
  if (n < 2) return std::puts("synapse_picture OUT.h"), 1;
  FILE* f = std::fopen(v[1], "w");
  if (!f) return 1;
  std::fprintf(f, "// Made by tools/native-lab/synapse_picture.cpp: what Synapse's networks do with a made-up beat. Do not edit by hand.\n#pragma once\n#include <cstdint>\n\n"
                  "namespace fn::dev::synapse {\n"
                  "constexpr int kFrames = 94, kBands = 16;  // one second of the beat, one frame in two\n"
                  "struct Model {\n  const char* id;\n  int8_t path[kFrames][8];       // the eight directions, in sixteenths of a standard deviation\n"
                  "  int16_t rest[2][kBands];       // half decibels: the tone, the noise\n"
                  "  int16_t shape[4][4][2][kBands];  // Shape 1 to 4 at -3, -1.5, 1.5, 3\n  int16_t width[4][2][kBands];   // Width at 0, 50, 150, 200 %%\n  int16_t still[4][4][2][kBands];  // the Shapes again with Width at 0\n};\n"
                  "constexpr Model kModels[] = {\n");
  const std::vector<float> x = beat();
  double e = 0;
  for (float q : x) e += (double)q * q;
  std::printf("the beat: %.1f dB\n", 10 * std::log10(e / (double)x.size()));
  for (const char* id : {"proxima", "quasar", "drums", "base"}) {
    const SnpsBuiltinEntry* b = builtinTable();
    while (b->id && std::string(b->id) != id) ++b;
    std::string err;
    const auto m = b->id ? parseModel((const uint8_t*)b->words, b->bytes, err) : nullptr;
    if (!m) return std::printf("%s: %s\n", id, err.c_str()), 1;
    auto bands = [&](Controls k) {  // the tone by itself; what the noise adds
      k.noise = 0;
      const Run t = run(*m, x, k);
      k.noise = 1;
      const Run a = run(*m, x, k);
      std::string s = "{{";
      for (int q = 0; q < kM; ++q) s += std::to_string(db(t.power[(size_t)q])) + (q < kM - 1 ? "," : "},{");
      for (int q = 0; q < kM; ++q) s += std::to_string(db(std::max(0., a.power[(size_t)q] - t.power[(size_t)q]))) + (q < kM - 1 ? "," : "}}");
      return s;
    };
    Controls k;
    k.width = 1;
    k.noise = 1;
    const Run r = run(*m, x, k);
    std::fprintf(f, "  {\"%s\", {", id);
    double most = 0;
    for (int i = 0; i < 94; ++i) {
      std::fprintf(f, "%s{", i ? "," : "");
      for (int j = 0; j < 8; ++j) {
        const float z = r.z[(size_t)i * 2][(size_t)j];
        most = std::max(most, (double)std::fabs(z));
        std::fprintf(f, "%d%s", (int)std::clamp(std::lround(z * 16), -127l, 127l), j < 7 ? "," : "}");
      }
    }
    auto shapes = [&](float width) {
      for (int s = 0; s < 4; ++s) {
        std::fprintf(f, "%s{", s ? ",\n    " : "{");
        for (int i = 0; i < 4; ++i) {
          Controls q = k;
          q.width = width;
          q.shape[s] = (float[]){-3, -1.5f, 1.5f, 3}[i];
          std::fprintf(f, "%s%s", i ? "," : "", bands(q).c_str());
        }
        std::fprintf(f, "}");
      }
      std::fprintf(f, "}");
    };
    std::fprintf(f, "},\n   %s,\n   ", bands(k).c_str());
    shapes(1);
    std::fprintf(f, ",\n   {");
    for (int i = 0; i < 4; ++i) {
      Controls q = k;
      q.width = (float[]){0, .5f, 1.5f, 2}[i];
      std::fprintf(f, "%s%s", i ? "," : "", bands(q).c_str());
    }
    std::fprintf(f, "},\n   ");
    shapes(0);
    std::fprintf(f, "},\n");
    std::printf("%s: bands", id);
    for (int q = 0; q < kM; ++q) std::printf(" %.0f", 10 * std::log10(r.power[(size_t)q] + 1e-12));
    std::printf(", furthest %.1f\n", most);
  }
  std::fprintf(f, "};\n}  // namespace fn::dev::synapse\n");
  std::fclose(f);
  return 0;
}
