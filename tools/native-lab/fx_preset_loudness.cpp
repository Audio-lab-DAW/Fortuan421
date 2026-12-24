// How much louder or quieter does an effect's preset make the sound? (24 Dec 2026: a new Saturator was 16 dB louder than the
// sound that went in, so a track jumped when it was added.)
// Sends three made-up sounds through the effect with 421Thalamus's own devices (48 kHz, block 128, 120 BPM): a drum loop,
// plucked chords and a lead line, six seconds each, and measures them K weighted as BS.1770 does.
// tools/native-lab/fx_preset_loudness.py gives it the presets, reads the numbers and works out the levels.
//   fx_preset_loudness TYPE presets.json      presets.json: [{"id": ..., "p": {the settings}}, ...]
//   prints a line each: id  then for drums, chords, lead: the change in dB, the highest peak
// Build (repository's root; first cmake -S native -B /tmp/beng -G Ninja -DCMAKE_BUILD_TYPE=Release && ninja -C /tmp/beng thalamus al_instruments):
//   g++ -O2 -std=c++20 -Inative -Inative/engine/thalamus -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include
//       tools/native-lab/fx_preset_loudness.cpp $(find /tmp/beng -path '*al_instruments.dir*' -name '*.o') /tmp/beng/libthalamus.a
//       /tmp/beng/libal_fdlibm.a /tmp/beng/cargo/release/librustfft_ffi.a -lpthread -ldl -o /tmp/fx_preset_loudness
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "engine/core/device.h"

namespace al { void registerCoreDevices(); }
using namespace al;

namespace {
constexpr int kRate = 48000, kFrames = kRate * 6, kBlock = 128;
constexpr double kTurn = 6.283185307179586;
struct Sound { std::vector<float> ch[2]; };

double kWeighted(const Sound& s) {  // the mean power in dB after the two filters of BS.1770-4
    static const double c[2][5] = {{1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, .73248077421585},
                                   {1, -2, 1, -1.99004745483398, .99007225036621}};
    double sum = 0;
    for (auto& ch : s.ch) {
        double z[2][2] = {};
        for (float x : ch) {
            double v = std::isfinite(x) ? x : 0;
            for (int f = 0; f < 2; f++) {
                const double y = c[f][0] * v + z[f][0];
                z[f][0] = c[f][1] * v - c[f][3] * y + z[f][1]; z[f][1] = c[f][2] * v - c[f][4] * y; v = y;
            }
            sum += v * v;
        }
    }
    return 10 * std::log10(sum / kFrames + 1e-18);
}

Sound material(int kind) {
    Sound s;
    unsigned seed = 7;
    double phase = 0;
    for (int i = 0; i < kFrames; i++) {
        seed = seed * 1103515245u + 12345u;
        const double noise = ((seed >> 16) & 0x7fff) / 16384. - 1, t = (double)i / kRate;
        double x = 0;
        if (kind == 0) {          // a kick on every beat, a snare on the second, hats between
            const double b = std::fmod(t, .5), q = std::fmod(t + .5, 1.), h = std::fmod(t, .125);
            x = .8 * std::sin(kTurn * (45 * b + 9 * (1 - std::exp(-b * 30)))) * std::exp(-b * 9) + .3 * noise * std::exp(-q * 18) + .12 * noise * std::exp(-h * 60);
        } else if (kind == 1) {   // a plucked chord a second
            const double b = std::fmod(t, 1.);
            for (double f : {220., 261.63, 329.63, 440.}) x += .13 * (2 * std::fmod(f * t, 1.) - 1) * std::exp(-b * 2.2);
        } else {                  // a saw line with vibrato
            phase += 180 * std::pow(2, std::floor(std::fmod(t * 2, 4)) * 2 / 12.) * (1 + .01 * std::sin(kTurn * 5 * t)) / kRate;
            x = std::fmod(t, .5) < .38 ? .35 * (2 * std::fmod(phase, 1.) - 1) : 0;
        }
        s.ch[0].push_back((float)x);
        s.ch[1].push_back((float)(x * .92));
    }
    return s;
}

Sound through(const std::string& type, const JValue& p, const Sound& in) {
    RenderContext c;
    c.sampleRate = kRate;
    auto d = deviceRegistry()[type](c);
    d->init(p);
    d->ready();
    Sound out;
    for (auto& ch : out.ch) ch.assign(kFrames, 0.f);
    for (int i = 0; i + kBlock <= kFrames; i += kBlock) {
        d->winStart = i; d->winOff = 0; c.currentFrame = i;   // the effects that follow the song's beat read it
        d->process(&in.ch[0][(size_t)i], &in.ch[1][(size_t)i], &out.ch[0][(size_t)i], &out.ch[1][(size_t)i], kBlock);
    }
    return out;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) return 1;
    registerCoreDevices();
    if (!deviceRegistry().count(argv[1])) { std::fprintf(stderr, "no effect %s\n", argv[1]); return 2; }
    std::ifstream f(argv[2]); std::stringstream ss; ss << f.rdbuf();
    JValue all; std::string err;
    if (!parseJson(ss.str(), all, err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 2; }
    const Sound in[3] = {material(0), material(1), material(2)};
    double dry[3];
    for (int k = 0; k < 3; k++) dry[k] = kWeighted(in[k]);
    for (auto& q : all.a) {
        std::printf("%s", q["id"].str().c_str());
        for (int k = 0; k < 3; k++) {
            const Sound out = through(argv[1], q["p"], in[k]);
            float peak = 0;
            for (auto& ch : out.ch) for (float v : ch) peak = std::max(peak, std::fabs(v));
            std::printf("\t%.2f\t%.2f", kWeighted(out) - dry[k], peak);
        }
        std::printf("\n");
    }
}
