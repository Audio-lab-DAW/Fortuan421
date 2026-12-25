// The native instruments' "does it work" checks (task NB2, N5): for every registered instrument (or the ones named
// on the command line), with a pattern of notes at 48 kHz:
//   sound   it makes sound (peak above -40 dB) and no runaway level (peak under +6 dB)
//   finite  no NaN or infinity anywhere, also with every knob at both ends
//   ends    after the notes it falls to silence (last 100 ms under -100 dB)
//   live    the same notes without their lengths (played live) sound and end
//   blocks  the same bits at 37, 128 and 512 frames per call (notes on their exact frame) and on a second render
//   knobs   every main knob, moved to either end, changes the sound
//   cpu     time per second of sound (one core), and the tail of silence is not slower than sound (denormals)
// inst_check [--wav DIR] [preset ...]   (writes DIR/<preset>.wav to listen to)
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include "../instrument.h"
#include "../hits.h"   // task NB (SND-8a, 8b): the Kick hit v2 checks
#include "presets_ni.h"   // task NI: the presets of the instruments it ports

using namespace al::inst;
namespace al { namespace inst { double vxsynVoiceOut(Instrument* I); double vxsynInputFrames(Instrument* I); } }   // task VX-5, NP 13 (vx_synth.cpp)

namespace {
const double SR = 48000;
bool gLive = false;   // notes without their length (played live)
struct N { double t, dur; int pitch; double vel; };

std::vector<N> patternFor(const std::string& preset) {
    std::vector<N> v;
    if (preset == "drums" || preset == "vxkit") {   // vxkit (task VX-5): the Mouth Kit plays 7 of these notes
        for (int i = 0; i < 16; i++) v.push_back({.05 + i * .22, .1, 36 + i, .9});
        for (int i = 0; i < 8; i++) v.push_back({3.7 + i * .125, .05, i % 2 ? 42 : 46, .8});   // hats choking the open hat
        v.push_back({3.7, .1, 36, 1});
        return v;
    }
    if (preset == "kick") {
        const int p[] = {36, 36, 40, 43, 36, 31, 36, 36};
        for (int i = 0; i < 8; i++) v.push_back({.05 + i * .4138, .1, p[i], i == 2 ? .6 : 1});
        for (int i = 0; i < 4; i++) v.push_back({3.4 + i * .06, .05, 36, 1});   // fast retriggers: the choke
        return v;
    }
    // melodic: a 145 BPM sixteenth line with rests, accents (velocity above .88), a few overlaps (slides), a held note and a chord
    const double s16 = 60.0 / 145 / 4;
    const int line[] = {40, 40, 40, 52, 40, 43, 40, 47, 40, 40, 45, 40, 52, 40, 43, 38};
    for (int i = 0; i < 16; i++) {
        if (i % 4 == 0) continue;
        const bool slide = i == 6 || i == 13;
        v.push_back({.05 + i * s16, slide ? s16 * 1.3 : s16 * .6, line[i], i % 3 == 0 ? .95 : .75});
    }
    v.push_back({1.8, 1.0, 45, .8});
    for (int p : {57, 60, 64}) v.push_back({3.0, .6, p, .7});
    return v;
}

struct Render { std::vector<float> L, R; double sec = 0, tailSec = 0, tailLen = 0; };   // tail: the quiet blocks after the notes (task NI run 8)

Render render(Instrument& I, const std::vector<N>& pat, int block, double len, double tail) {
    const long total = (long)((len + tail) * SR), soundEnd = (long)(len * SR);
    Render r; r.L.assign(total, 0); r.R.assign(total, 0);
    struct E { long f; int on, pitch; double vel; long len; };
    std::vector<E> ev;
    for (const N& n : pat) { const long f0 = (long)std::llround(n.t * SR), f1 = (long)std::llround((n.t + n.dur) * SR); ev.push_back({f0, 1, n.pitch, n.vel, f1 - f0}); ev.push_back({f1, 0, n.pitch, 0, 0}); }
    std::stable_sort(ev.begin(), ev.end(), [](const E& a, const E& b) { return a.f < b.f; });
    size_t k = 0;
    for (long pos = 0; pos < total; pos += block) {
        const int n = (int)std::min<long>(block, total - pos);
        while (k < ev.size() && ev[k].f < pos + n) {
            const int off = (int)(ev[k].f - pos);
            if (ev[k].on) I.noteOn(off, ev[k].pitch, ev[k].vel, gLive ? -1 : ev[k].len); else I.noteOff(off, ev[k].pitch);
            k++;
        }
        const auto t0 = std::chrono::steady_clock::now();
        I.process(&r.L[pos], &r.R[pos], n);
        const double dt = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        // task NI run 8: the denormal check times only the blocks of the tail that are quiet (under -80 dBFS): an
        // instrument whose notes ring or bounce on past the pattern (Bounce) is still working there, not stalling
        if (pos >= soundEnd) {
            float q = 0;
            for (int i = 0; i < n; i++) q = std::max(q, std::max(std::fabs(r.L[pos + i]), std::fabs(r.R[pos + i])));
            if (q < 1e-4f) { r.tailSec += dt; r.tailLen += (double)n / SR; }
        } else r.sec += dt;
    }
    return r;
}

std::unique_ptr<Instrument> fresh(const std::string& preset) {
    auto I = makeInstrument(preset);
    I->prepare(SR);
    I->setTempo(145);
    return I;
}

double peakOf(const Render& r, long a = 0, long b = -1) {
    if (b < 0) b = (long)r.L.size();
    double p = 0;
    for (long i = a; i < b; i++) p = std::max(p, (double)std::max(std::fabs(r.L[i]), std::fabs(r.R[i])));
    return p;
}
bool finite(const Render& r) {
    for (size_t i = 0; i < r.L.size(); i++) if (!std::isfinite(r.L[i]) || !std::isfinite(r.R[i])) return false;
    return true;
}
double diffRms(const Render& a, const Render& b) {
    double s = 0;
    for (size_t i = 0; i < a.L.size(); i++) { const double d = a.L[i] - b.L[i], e = a.R[i] - b.R[i]; s += d * d + e * e; }
    return std::sqrt(s / (2.0 * a.L.size()));
}
double rms(const Render& a) {
    double s = 0;
    for (size_t i = 0; i < a.L.size(); i++) s += (double)a.L[i] * a.L[i] + (double)a.R[i] * a.R[i];
    return std::sqrt(s / (2.0 * a.L.size()));
}
bool same(const Render& a, const Render& b) {
    return a.L.size() == b.L.size() && !std::memcmp(a.L.data(), b.L.data(), a.L.size() * 4) && !std::memcmp(a.R.data(), b.R.data(), a.R.size() * 4);
}
void writeWav(const std::string& path, const Render& r) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    const uint32_t n = (uint32_t)r.L.size(), data = n * 8, sr = (uint32_t)SR, br = sr * 8;
    const uint16_t fmt = 3, ch = 2, ba = 8, bits = 32;
    const uint32_t riff = 36 + data, f16 = 16;
    std::fwrite("RIFF", 1, 4, f); std::fwrite(&riff, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f); std::fwrite(&f16, 4, 1, f);
    std::fwrite(&fmt, 2, 1, f); std::fwrite(&ch, 2, 1, f); std::fwrite(&sr, 4, 1, f); std::fwrite(&br, 4, 1, f);
    std::fwrite(&ba, 2, 1, f); std::fwrite(&bits, 2, 1, f); std::fwrite("data", 1, 4, f); std::fwrite(&data, 4, 1, f);
    for (uint32_t i = 0; i < n; i++) { std::fwrite(&r.L[i], 4, 1, f); std::fwrite(&r.R[i], 4, 1, f); }
    std::fclose(f);
}
}  // namespace

int main(int argc, char** argv) {
    std::string wav;
    std::vector<std::string> only;
    for (int i = 1; i < argc; i++) {
        if (!std::strcmp(argv[i], "--wav") && i + 1 < argc) wav = argv[++i];
        else only.push_back(argv[i]);
    }
    // this week's five (the other names registered are the same instruments under the app's preset keys)
    if (only.empty()) for (const char* k : {"kick", "drums", "psyb", "acid", "analog", "plant", "sfx", "zsnare", "zclap", "zhat", "ztom", "sbass", "perc", "sampler", "venom", "wtab", "growl", "crk", "orb", "vfm", "bball", "emit", "vgrain", "grid", "fm6", "vxsyn", "vxkit"}) if (makeInstrument(k)) only.push_back(k);
    int fails = 0;
    for (const std::string& name : only) {
        if (!makeInstrument(name)) { std::printf("%-8s FAIL not registered\n", name.c_str()); fails++; continue; }
        const auto pat = patternFor(name);
        const double len = 4.6, tail = 3.0;
        auto I = fresh(name);
        const Render ref = render(*I, pat, 128, len, tail);
        std::vector<std::string> bad;
        const double pk = peakOf(ref), pkDb = 20 * std::log10(std::max(1e-12, pk));
        if (pk < .01) bad.push_back("silent");
        if (pk > 2.0) bad.push_back("runaway level");
        if (!finite(ref)) bad.push_back("NaN or inf");
        const double endPk = peakOf(ref, (long)ref.L.size() - (long)(.1 * SR));
        if (endPk > 1e-5) bad.push_back("does not end (" + std::to_string(endPk) + ")");
        for (int b : {37, 512}) { auto J = fresh(name); if (!same(ref, render(*J, pat, b, len, tail))) bad.push_back("differs at " + std::to_string(b) + " frames per call"); }
        { auto J = fresh(name); if (!same(ref, render(*J, pat, 128, len, tail))) bad.push_back("second render differs"); }
        {   // played live: the same notes without their lengths
            gLive = true; auto J = fresh(name); const Render x = render(*J, pat, 64, len, tail); gLive = false;
            if (!finite(x) || peakOf(x) < .01 || peakOf(x) > 2.0 || peakOf(x, (long)x.L.size() - (long)(.1 * SR)) > 1e-5) bad.push_back("played live (no note lengths) fails");
        }
        int knobs = 0, knobsOk = 0;
        const double r0 = std::max(1e-9, rms(ref));
        for (const ParamInfo& pi : I->params()) {
            if (!pi.main) continue;
            knobs++;
            bool moved = false, ok = true;
            for (double v : {pi.min, pi.max}) {
                if (v == pi.def) continue;
                auto J = fresh(name);
                J->set(pi.key, v);
                const Render x = render(*J, pat, 128, len, tail);
                if (!finite(x) || peakOf(x) > std::max(4.0, 4.5 * pk))  /* a level knob may add its own dB */ { ok = false; bad.push_back(pi.key + "=" + std::to_string(v) + " NaN or runaway"); }
                if (diffRms(ref, x) > 1e-4 * r0) moved = true;
            }
            if (!moved) bad.push_back("knob " + pi.key + " does nothing");
            else if (ok) knobsOk++;
        }
        const double cpu = ref.sec / len * 100, tailCpu = ref.tailLen >= .3 ? ref.tailSec / ref.tailLen * 100 : 0;
        if (cpu > 25) bad.push_back("CPU " + std::to_string(cpu) + "%");
        if (tailCpu > std::max(2.0, cpu * 1.5)) bad.push_back("silent tail is slow (denormals?)");
        std::printf("%-8s %s  peak %.1f dB, knobs %d of %d, CPU %.2f%% of a core (tail %.2f%%)%s\n", name.c_str(), bad.empty() ? "ok  " : "FAIL",
                    pkDb, knobsOk, knobs, cpu, tailCpu, bad.empty() ? "" : ":");
        for (const std::string& b : bad) std::printf("           - %s\n", b.c_str());
        if (!bad.empty()) fails++;
        if (!wav.empty()) writeWav(wav + "/" + name + ".wav", ref);
    }
    // the project's own objects reach the instruments (the bridge hands t.inst to setJson)
    {
        const char* cases[][2] = {
            {"pluck", "{\"preset\":\"pluck\",\"wave\":\"triangle\",\"det\":0,\"cutoff\":5000,\"res\":6,\"a\":0.002,\"d\":0.18,\"s\":0,\"r\":0.2,\"gain\":0.5}"},
            {"reese", "{\"preset\":\"reese\",\"wave\":\"sawtooth\",\"det\":22,\"cutoff\":900,\"res\":2,\"a\":0.01,\"d\":0.3,\"s\":0.9,\"r\":0.2,\"gain\":0.35}"},
            {"sub", "{\"preset\":\"sub\",\"wave\":\"sine\",\"det\":0,\"cutoff\":900,\"res\":1,\"a\":0.003,\"d\":0.2,\"s\":0.9,\"r\":0.1,\"gain\":0.6}"},
            {"square", "{\"preset\":\"square\",\"wave\":\"square\",\"det\":5,\"cutoff\":2400,\"res\":3,\"a\":0.005,\"d\":0.2,\"s\":0.7,\"r\":0.2,\"gain\":0.3}"},
            {"psyb", "{\"preset\":\"psyb\",\"ft\":\"12\",\"cut\":600,\"res\":40,\"fe\":3,\"sub\":30,\"so\":1,\"oc\":-1,\"rt\":false,\"go\":true,\"gt\":50,\"lv\":-3}"},
            {"acid", "{\"preset\":\"acid\",\"wave\":\"square\",\"cut\":260,\"res\":18,\"env\":60,\"dec\":0.22,\"acc\":55,\"slide\":0.06,\"dist\":50,\"gain\":0.35}"},
            {"kick", "{\"preset\":\"kick\",\"tune\":36,\"click\":80,\"ctype\":\"knock\",\"kt\":true,\"gain\":0.5}"},
            {"plant", "{\"preset\":\"plant\",\"w1\":\"sine\",\"w2\":\"sine\",\"morph\":0,\"uni\":2,\"det\":6,\"width\":60,\"cut\":14000,\"res\":0.7,\"fenv\":0,\"a\":0.002,\"d\":1.8,\"s\":0,\"r\":1.6,\"lfo\":0.3,\"lamt\":0,\"space\":55,\"sub\":0,\"noise\":0,\"fm\":62,\"ratio\":3.5,\"gain\":0.5,\"pp\":\"bell\"}"},
            {"sfx", "{\"preset\":\"sfx\",\"kind\":\"laser\",\"tone\":60,\"space\":40,\"gain\":0.5,\"pc\":[1,[0.2,0.6],0],\"ac\":[1,[0.5,0.9],0.2]}"},
            {"sbass", "{\"preset\":\"sbass\",\"wv\":\"s\",\"gm\":\"o\",\"rt\":false,\"oc\":-1,\"shp\":100,\"cut\":350,\"att\":0.002,\"dec\":0.1,\"sus\":0,\"rel\":0.015,\"vs\":0,\"og\":-3,\"ipk\":\"psys\"}"},
            {"perc", "{\"preset\":\"perc\",\"rt\":\"plate\",\"tune\":12,\"decay\":4,\"mat\":100,\"pos\":0.31,\"stiff\":90,\"noise\":2,\"inh\":30,\"bright\":18000,\"pk\":\"crystal\",\"gain\":0.6}"},
            {"sampler", "{\"preset\":\"sampler\",\"buf\":\"@glass\",\"mode\":\"grain\",\"pos\":0.4,\"size\":0.4,\"dens\":20,\"spray\":25,\"scan\":2,\"prand\":3,\"a\":0.05,\"r\":0.5,\"cut\":9000,\"ftype\":\"lowpass\",\"rev\":false,\"loop\":null,\"gain\":0.6}"},
            {"venom", "{\"preset\":\"venom\",\"aw\":2,\"ap\":0.3,\"aun\":3,\"aud\":0.18,\"bw\":9,\"bl\":0.45,\"sl\":0.55,\"ft\":0,\"fc\":650,\"fr\":0.5,\"l1y\":1,\"l1i\":3,\"mono\":1,\"dt\":1,\"mb\":150,\"ms\":[1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0],\"mt\":[1,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0],\"ma\":[0.55,0.35,0,0,0,0,0,0,0,0,0,0,0,0,0,0],\"vol\":0.5}"},
            {"wtab", "{\"preset\":\"wtab\",\"wt\":\"growl\",\"pos\":0.3,\"lamt\":70,\"lfoRate\":2.2,\"cut\":1500,\"res\":4,\"fenv\":30,\"sub\":30,\"d\":0.25,\"s\":0.7,\"r\":0.1,\"gain\":0.5,\"ftype\":\"lowpass\"}"},
            {"growl", "{\"preset\":\"growl\",\"fm\":35,\"ratio\":1,\"shape\":70,\"det\":26,\"va\":20,\"vb\":65,\"q\":9,\"mfm\":35,\"drive\":70,\"squash\":80,\"sub\":50,\"tone\":8000,\"rate\":\"1/4\",\"lsh\":\"tri\",\"wide\":55,\"gain\":0.6}"},
            {"crk", "{\"preset\":\"crk\",\"ns\":3,\"l1\":60,\"l2\":100,\"l3\":30,\"spd\":62,\"len\":30,\"shp\":0,\"sm\":0,\"wv\":\"sub\",\"tone\":900,\"sub\":80,\"kf\":\"c\",\"rtg\":false,\"oc\":0,\"md\":\"p\"}"},
            {"orb", "{\"preset\":\"orb\",\"num\":4,\"rat\":3,\"rn\":true,\"idx\":1.5,\"ft\":\"lp\",\"cut\":1800,\"q\":2,\"td\":\"pitch\",\"ad\":60,\"snap\":\"whole tone\",\"rvs\":true,\"balls\":[[0.5,0,0.8],0,null,[-0.3,0.4,0.2,0.5,0.5]],\"bm\":[2,1,1,0.5]}"},
            {"vfm", "{\"preset\":\"vfm\",\"num\":8,\"ops\":3,\"alg\":\"o\",\"rat\":1.41,\"idx\":3,\"cw\":\"2\",\"mw\":\"1\",\"mot\":\"w\",\"flow\":60,\"ft\":\"bp\",\"cut\":900,\"x0\":0.2,\"x1\":0.7}"},
            {"bball", "{\"preset\":\"bball\",\"mat\":\"m\",\"sync\":\"1/8\",\"bmode\":\"half\",\"hold\":\"n\",\"auto\":true,\"ivl\":\"1/8\",\"dec\":3,\"hard\":70,\"rdir\":60,\"seed\":7,\"voices\":4}"},
            {"emit", "{\"preset\":\"emit\",\"buf\":\"@glass\",\"on2\":true,\"ang2\":180,\"pit2\":7,\"ms1\":\"up\",\"mt1\":\"ang\",\"ma1\":100,\"edx\":1,\"ym1\":true,\"gain\":0.9}"},
            {"vgrain", "{\"preset\":\"vgrain\",\"buf\":\"@glass\",\"num\":4,\"mot\":\"w\",\"tx\":\"pitch\",\"ty\":\"rev\",\"ay\":100,\"sync\":true,\"div\":\".25\",\"gpit\":12}"},
            {"grid", "{\"preset\":\"grid\",\"gain\":0.6,\"g\":{\"mods\":[{\"id\":\"s\",\"type\":\"super\",\"p\":{}},{\"id\":\"e\",\"type\":\"adsr\",\"p\":{}},{\"id\":\"f\",\"type\":\"ladder\",\"p\":{}},{\"id\":\"v\",\"type\":\"vca\",\"p\":{}},{\"id\":\"r\",\"type\":\"verb\",\"p\":{}},{\"id\":\"o\",\"type\":\"out\",\"p\":{}}],\"cables\":[{\"a\":\"s\",\"ao\":0,\"b\":\"f\",\"bi\":0},{\"a\":\"e\",\"ao\":0,\"b\":\"f\",\"bi\":1},{\"a\":\"f\",\"ao\":0,\"b\":\"v\",\"bi\":0},{\"a\":\"e\",\"ao\":0,\"b\":\"v\",\"bi\":1},{\"a\":\"v\",\"ao\":0,\"b\":\"r\",\"bi\":0},{\"a\":\"r\",\"ao\":0,\"b\":\"o\",\"bi\":0}]},\"g0_det\":32,\"g1_a\":0.005,\"g1_s\":0.7,\"g2_cut\":3800,\"g2_res\":1.2,\"g4_size\":2.2,\"g4_mix\":28,\"g5_lvl\":0.6}"},
            {"fm6", "{\"preset\":\"fm6\",\"alg\":1,\"kf\":true,\"gain\":0.7,\"att\":0.002,\"dec\":2.4,\"sus\":0.05,\"rel\":0.5,\"fb\":0,\"ei\":85,\"vi\":40,\"wd\":55,\"cpit\":0,\"cfin\":0,\"r1\":1,\"l1\":90,\"t1\":0,\"r2\":14,\"l2\":30,\"t2\":0,\"r3\":1,\"l3\":70,\"t3\":0,\"r4\":1,\"l4\":42,\"t4\":0,\"r5\":1,\"l5\":26,\"t5\":6,\"r6\":1,\"l6\":18,\"t6\":0,\"r\":0.95,\"ipk\":\"ep\"}"},
            {"zhat", "{\"preset\":\"zhat\",\"pitch\":11,\"tone\":11500,\"hp\":8000,\"noise\":25,\"dec\":0.6,\"drive\":25,\"gain\":0.7,\"vt\":0,\"rr\":0,\"ipk\":\"bopen\"}"},
            {"drums", "{\"preset\":\"drums\",\"gain\":0.5,\"pads\":[{\"type\":\"kd\",\"k\":{\"tune\":28,\"len\":0.6},\"tune\":0,\"dec\":1,\"tone\":0.5,\"lvl\":0.8,\"pan\":0},{\"type\":\"clap\",\"tune\":3,\"lvl\":1,\"pan\":-0.5,\"mute\":false}]}"}};
        for (auto& c : cases) {
            if (!makeInstrument(c[0])) continue;
            al::JValue v; std::string err;
            if (!al::parseJson(c[1], v, err)) { std::printf("json     FAIL %s: %s\n", c[0], err.c_str()); fails++; continue; }
            const auto pat = patternFor(c[0]);
            auto A = fresh(c[0]), B = fresh(c[0]);
            B->setJson(v);
            const Render a = render(*A, pat, 128, 4.6, 1), b = render(*B, pat, 128, 4.6, 1);
            const bool ok = finite(b) && peakOf(b) > .01 && diffRms(a, b) > 1e-4 * rms(a);
            std::printf("json     %s %s from the project's object\n", ok ? "ok  " : "FAIL", c[0]);
            if (!ok) fails++;
        }
    }
    // task W2-A: the Drum kit's choke. A long pad rings, then another one plays: what is left of the first after it (1.1 to 1.4 s)
    if (makeInstrument("drums")) {
        auto left = [&](const char* longPad, const char* c1, const char* shortPad, const char* c2) {
            const std::string pads = std::string("{\"preset\":\"drums\",\"pads\":[{\"type\":\"") + longPad + "\",\"dec\":4,\"lvl\":1,\"k\":{\"len\":2,\"tail\":100}" + c1 +
                "},{\"type\":\"" + shortPad + "\",\"dec\":0.5,\"lvl\":1" + c2 + "}]}";
            al::JValue v; std::string err;
            auto K = fresh("drums");
            if (!al::parseJson(pads, v, err)) return -1.0;
            K->setJson(v);
            const Render r = render(*K, {{.1, .1, 36, 1}, {.6, .05, 37, 1}}, 128, 1.5, 0);
            double m = 0;
            for (size_t i = (size_t)(1.1 * SR); i < (size_t)(1.4 * SR); i++) m = std::max(m, (double)std::fabs(r.L[i]));
            return m;
        };
        const char *g1 = ",\"chk\":\"1\"", *g2 = ",\"chk\":\"2\"", *never = ",\"chk\":\"off\"";
        struct { const char* what; double v; bool rings; } T[] = {
            {"crash, no choke set", left("crash", "", "cowbell", ""), true}, {"crash and cowbell in group 1", left("crash", g1, "cowbell", g1), false},
            {"crash in group 1, cowbell in 2", left("crash", g1, "cowbell", g2), true}, {"Kick designer and rim in group 1", left("kd", g1, "rim", g1), false},
            {"Kick designer, no choke set", left("kd", "", "rim", ""), true}, {"open and closed hat as always", left("ohat", "", "chat", ""), false},
            {"open hat that is never choked", left("ohat", never, "chat", ""), true}};
        for (auto& t : T) {
            const bool ok = t.rings ? t.v > .002 : t.v >= 0 && t.v < 1e-5;
            std::printf("choke    %s %s: %.5f left\n", ok ? "ok  " : "FAIL", t.what, t.v);
            if (!ok) fails++;
        }
    }
    // task NI: every preset of the instruments task NI ported, as the project hands it (setJson): one low and one
    // middle note with their lengths, then a long tail. Each one: finite, sounds (peak above -40 dB), no runaway (peak
    // under +3 dB), ends (last 100 ms under -100 dB), and no click at the note's start or end (the biggest sample step in
    // the 3 ms after the start and after the end stays within 2 x the biggest step while the note sounds; the FX kinds
    // Thud, Tom drop and Rim and the Tom designer with Click up start with a click on purpose)
    {
        int pOk = 0, pN = 0;
        std::string all = kNiPresets; size_t a = 0;
        while (a < all.size()) {
            size_t b = all.find('\n', a); if (b == std::string::npos) b = all.size();
            const std::string line = all.substr(a, b - a); a = b + 1;
            if (line.size() < 3) continue;
            al::JValue v; std::string err;
            if (!al::parseJson(line, v, err)) { std::printf("preset   FAIL json: %s\n", err.c_str()); fails++; continue; }
            const std::string in = v["preset"].str(), nm = v["kind"].t == al::JValue::String ? v["kind"].s : v["pp"].t == al::JValue::String ? v["pp"].s : v["ipk"].t == al::JValue::String ? v["ipk"].s : v["pk"].str("?");
            if (!makeInstrument(in)) continue;
            pN++;
            auto I = fresh(in); I->setJson(v);
            const double t0 = .05, d = .6, t1 = 1.2;
            double gTail = 0;   // task NI run 11: the Grid rings as long as its patch says (the longest envelope, then its echoes and rooms in a row)
            if (in == "grid") {
                double env = 0, fx = 0;
                for (const al::JValue& m : v["g"]["mods"].a) {
                    const std::string ty = m["type"].str(); const al::JValue& q = m["p"];
                    if (ty == "adsr") env = std::max(env, 3 * q["r"].num(.4) + q["a"].num(.01) + 1);
                    if (ty == "ad") env = std::max(env, q["a"].num(.005) + 2.5 * q["d"].num(.4) + 1);
                    if (ty == "delay") fx += q["time"].num(.25) * std::log(1e-5) / std::log(std::max(.01, q["fb"].num(40) / 100)) + .5;
                    if (ty == "verb") fx += q["size"].num(1.8);
                }
                gTail = env + fx;
            }
            const Render r = render(*I, {{t0, d, 48, .9}, {t1, d, 60, .7}}, 128, 2.0, std::max({4.5, 3 + 1.8 * v["r"].num(0) + (in == "wtab" ? v["a"].num(0) : 0), 1.3 * v["decay"].num(0), 2 + 3.2 * v["r1"].num(0), gTail}));   // a long release or ring: its own time (the Wavetable holds a note through its Attack, as the app)
            const double pk = peakOf(r), endPk = peakOf(r, (long)r.L.size() - (long)(.1 * SR));
            auto step = [&](double x, double y) { double m = 0; for (long i = std::max(1L, (long)(x * SR)); i < (long)(y * SR); i++) m = std::max(m, (double)std::max(std::fabs(r.L[i] - r.L[i - 1]), std::fabs(r.R[i] - r.R[i - 1]))); return m; };
            const double body = std::max(step(t0 + .003, t0 + d), 1e-4);
            const double sOn = step(t0, t0 + .003), sOff = step(t0 + d, t0 + d + .003);
            std::vector<std::string> bad;
            if (!finite(r)) bad.push_back("NaN");
            if (pk < .01) bad.push_back("silent");
            if (pk > 1.41) bad.push_back("too loud");
            if (endPk > 1e-5) bad.push_back("does not end");
            const bool clickKind = (in == "sfx" && (nm == "thud" || nm == "tom" || nm == "rim")) || (in == "ztom" && v["click"].num(0) > 0)
                                   || (in == "perc" && v["noise"].num(0) >= 20)
                                   || (in == "bball" && v["sync"].str("off") != "off");   // Bounce in time: the first landing IS the note's start   // Percussion's strike noise (Tom, Wood block)   // their click IS the attack (the app's too)
            if (sOn > 2 * body + 1e-4 && !clickKind) bad.push_back("click at the start");
            if (sOff > 2 * body + 1e-4) bad.push_back("click at the end");
            if (bad.empty()) pOk++;
            std::printf("preset   %s %-6s %-9s peak %5.1f dB, steps start %.3f end %.3f (sounding %.3f)%s", bad.empty() ? "ok  " : "FAIL", in.c_str(), nm.c_str(),
                        20 * std::log10(std::max(1e-9, pk)), sOn, sOff, body, bad.empty() ? "\n" : ":");
            for (size_t k = 0; k < bad.size(); k++) std::printf(" %s%s", bad[k].c_str(), k + 1 < bad.size() ? "," : "\n");
            if (!wav.empty()) writeWav(wav + "/" + in + "-" + nm + ".wav", r);
        }
        if (pOk != pN) fails++;
        std::printf("preset   %d of %d presets work\n", pOk, pN);
    }
    // task NB (H20, lane L's list): a knob turned while a note sounds reaches the sounding voice within 10 ms (plus
    // the instrument's latency) and without a click (the biggest step in the 30 ms after the turn stays within 1.6 x the
    // biggest of the unchanged note and of the changed sound 40 to 90 ms later)
    {
        struct G { const char* inst; const char* setup; const char* key; double to; };
        const G cases[] = {
            {"analog", "", "cutoff", 600}, {"analog", "", "res", 10}, {"analog", "", "det", 25}, {"analog", "det=0", "det", 20},
            {"analog", "", "gain", .2}, {"analog", "", "s", .2},
            {"acid", "", "cut", 1500}, {"acid", "", "res", 4}, {"acid", "", "dist", 90}, {"acid", "", "gain", .1},
            {"psyb", "as=.8", "cut", 1500}, {"psyb", "as=.8", "res", 60}, {"psyb", "as=.8", "mix", 80}, {"psyb", "as=.8", "sub", 60},
            {"psyb", "as=.8", "lv", -8}, {"psyb", "as=.8", "drv", 60}, {"psyb", "as=.8;sat=0", "sat", 70}, {"psyb", "as=.8;res=70", "ld", 80},
            {"kick", "len=1.5", "tune", 36}, {"kick", "len=1.5", "start", 2000}, {"kick", "len=1.5", "sweep", .15}, {"kick", "len=1.5", "bend", 20},
            {"kick", "len=1.5", "len", 2}, {"kick", "len=1.5", "tail", 80}, {"kick", "len=1.5", "drive", 70},
            {"kick", "len=1.5", "gain", .3}, {"drums", "", "gain", .3},
            // task NI: Plant and FX (FX: a long riser, so the note sounds through the turn)
            {"plant", "a=.005", "cut", 600}, {"plant", "a=.005", "res", 12}, {"plant", "a=.005", "uni", 1}, {"plant", "a=.005;uni=1", "uni", 7},
            {"plant", "a=.005", "det", 50}, {"plant", "a=.005", "morph", 1}, {"plant", "a=.005", "fm", 70}, {"plant", "a=.005;fm=50", "ratio", 3.5},
            {"plant", "a=.005", "sub", 90}, {"plant", "a=.005", "noise", 60}, {"plant", "a=.005", "s", .2}, {"plant", "a=.005", "lamt", 80},
            {"plant", "a=.005", "space", 90}, {"plant", "a=.005", "gain", .1}, {"plant", "a=.005", "width", 0},
            {"sfx", "", "tone", 5}, {"sfx", "", "len", 3}, {"sfx", "", "wob", 80}, {"sfx", "", "space", 90}, {"sfx", "", "gain", .1},
            // task NI: the drum designers (long settings, so the hit still sounds at the turn)
            {"zsnare", "dec=.8;nd=.6", "tune", 300}, {"zsnare", "dec=.8;nd=.6", "snap", 10}, {"zsnare", "dec=.8;nd=.6", "gain", .2},
            {"zclap", "tail=.7", "freq", 3000}, {"zclap", "tail=.7", "gain", .2}, {"zhat", "dec=1.2", "tone", 4000},
            {"zhat", "dec=1.2", "drive", 90}, {"zhat", "dec=1.2", "gain", .2}, {"ztom", "dec=1.4", "tune", 300}, {"ztom", "dec=1.4", "body", 20},
            {"ztom", "dec=1.4", "gain", .2}, {"ztom", "dec=1.4", "vt", 100},
            // task NI run 2: the Sub (a held note) and Percussion (a long ring; Material and Inharmonic glide too, but
            // what they change, how fast the upper modes fall and a few % of their pitch, needs more than 10 ms to show)
            {"sbass", "", "shp", 100}, {"sbass", "", "h2", 60}, {"sbass", "", "h3", 60}, {"sbass", "", "drv", 80},
            {"sbass", "drv=50", "asy", 80}, {"sbass", "", "oct", 80}, {"sbass", "", "ss", 100}, {"sbass", "", "tp", 100},
            {"sbass", "shp=60", "wid", 100}, {"sbass", "", "kt", 100}, {"sbass", "", "cut", 60}, {"sbass", "", "lc", 80},
            {"sbass", "", "sus", .2}, {"sbass", "", "og", -12},
            {"perc", "decay=4", "tune", 7}, {"perc", "decay=4", "decay", .3}, {"perc", "decay=4", "pos", .5},
            {"perc", "decay=4", "stiff", 95}, {"perc", "decay=4", "bright", 600}, {"perc", "decay=4", "gain", .2},
            // task NI run 3: the Sampler (Classic, the choir looped while held)
            {"sampler", "a=.005", "tune", 7}, {"sampler", "a=.005", "cut", 500}, {"sampler", "a=.005;cut=2000", "res", 15},
            {"sampler", "a=.005;cut=1000;d=4", "fenv", 80}, {"sampler", "a=.005;cut=2000", "lfoa", 60}, {"sampler", "a=.005;s=.5", "s", 1},
            {"sampler", "a=.005", "gain", .2},
            // task NI run 4: Ballistic (the default patch, a held note; Unison and B level fade their voices in)
            {"venom", "", "ap", 1}, {"venom", "", "al", .2}, {"venom", "", "fc", 500}, {"venom", "", "fr", .9}, {"venom", "", "fd", .8},
            {"venom", "s2=.8", "fe", .8}, {"venom", "", "s1", .2}, {"venom", "", "sl", .8}, {"venom", "", "nl", .5}, {"venom", "", "cm", .8},
            {"venom", "", "vol", .1}, {"venom", "", "og", -12}, {"venom", "", "fma", .6}, {"venom", "", "bl", .7}, {"venom", "", "aun", 7},
            {"venom", "aun=5", "aud", 1}, {"venom", "aun=5", "abl", 0}, {"venom", "awm=2", "awa", .7}, {"venom", "dt=1", "dd", 1},
            {"venom", "dt=1", "dm", 0}, {"venom", "aun=5", "wd", 0}, {"venom", "aun=5", "mb", 250}, {"venom", "", "afi", 50},
            // task NI run 5: the Wavetable (a held note; Voices fades its oscillators in; Scan depth from the sine frame, as a scan
            // across the saw and square frames has their own steeper edges in the turn's 30 ms)
            {"wtab", "", "pos", .9}, {"wtab", "lamt=60", "lfoRate", 8}, {"wtab", "pos=0", "lamt", 30}, {"wtab", "pd=4", "penv", -80},
            {"wtab", "", "uni", 5}, {"wtab", "uni=3", "det", 50}, {"wtab", "uni=3", "width", 0}, {"wtab", "", "cut", 500},
            {"wtab", "cut=1500", "res", 12}, {"wtab", "d=4", "fenv", 80}, {"wtab", "", "sub", 80}, {"wtab", "", "noise", 50},
            {"wtab", "", "s", .2}, {"wtab", "", "gain", .1}, {"wtab", "", "og", -12},
            // task NI run 6: the Growl (every knob on a held note; Scrape and Squeal with their own turned up)
            {"growl", "", "fm", 90}, {"growl", "", "ratio", 3}, {"growl", "", "shape", 90}, {"growl", "", "det", 30}, {"growl", "det=20", "det", 0},
            {"growl", "", "sub", 100}, {"growl", "", "va", 90}, {"growl", "", "vb", 10}, {"growl", "", "q", 20}, {"growl", "", "mouth", 20},
            {"growl", "", "depth", 20}, {"growl", "", "mfm", -80}, {"growl", "", "scr", 80}, {"growl", "scr=60", "scrR", 120}, {"growl", "", "sq", 80},
            {"growl", "sq=60", "sq1", 2500}, {"growl", "", "drive", 100}, {"growl", "", "fold", 60}, {"growl", "", "crush", 40},
            {"growl", "", "squash", 0}, {"growl", "", "tone", 1200}, {"growl", "", "wide", 100}, {"growl", "", "gain", .1},
            // task NI run 6: the Fractal (Mix, Phaser, Tone, Output glide; the pattern's knobs enter as one band-limited
            // jump, checked with the pulses at audio rate so the change shows at once)
            {"crk", "", "mix", 0}, {"crk", "spd=80", "pha", 80}, {"crk", "spd=80;tone=4000", "tone", 800}, {"crk", "spd=80", "og", -12},
            {"crk", "spd=80", "l1", 100}, {"crk", "spd=80", "len", 90}, {"crk", "spd=80;sm=0", "shp", 80}, {"crk", "spd=80", "spd", 90},
            {"crk", "spd=80", "spr", 100}, {"crk", "spd=80", "ns", 6},
            // task NI run 7: Orbit and Vector FM (a held note). The motion's knobs (Gravity, Centre, Magnet, Drag, Mass) glide
            // too, but they change forces: the particles, and so the sound, take more than 10 ms to move differently; Voices
            // takes effect from the next note (a note keeps the particles it started with, as the app)
            {"orb", "", "gain", .1}, {"orb", "", "ggn", .2}, {"orb", "", "idx", 8}, {"orb", "", "rat", 5}, {"orb", "", "cpit", 7},
            {"orb", "", "cfin", 40}, {"orb", "", "sus", .2}, {"orb", "", "gpan", -1}, {"orb", "", "ax", -100}, {"orb", "", "ay", 100},
            {"orb", "", "sc", 200}, {"orb", "", "spd", 400}, {"orb", "", "ei", 100}, {"orb", "", "og", -12},
            {"vfm", "", "gain", .1}, {"vfm", "", "ggn", .2}, {"vfm", "", "idx", 8}, {"vfm", "", "rat", 5}, {"vfm", "", "cpit", 7},
            {"vfm", "", "sus", .2}, {"vfm", "", "gpan", -1}, {"vfm", "", "ax", -100}, {"vfm", "", "ay", 100}, {"vfm", "", "sc", 200},
            {"vfm", "", "spd", 400}, {"vfm", "", "ei", 100}, {"vfm", "", "og", -12},
            // task NI run 8: Bounce (the default marimba, its first landing at 0.3 s still rings at the turn): what rings glides
            // (Decay, Damping, Tune, Fine, Key spread, Output); Hardness, Brightness, Dynamics and Click shape the next landing
            {"bball", "", "dec", .1}, {"bball", "dmp=0", "dmp", 100}, {"bball", "", "tune", 7}, {"bball", "", "fine", 40},
            {"bball", "", "spr", 100}, {"bball", "", "og", -12},
            // task NI run 9: Emit (a held note, its particles alive): Level, Output, the emitter's Level, Flt width, Q and
            // Pitch reach the sounding particles (Glide, Angle, Force and the region act on the next movement step)
            {"emit", "", "gain", .1}, {"emit", "", "og", -12}, {"emit", "", "lv1", .1}, {"emit", "", "fw1", .4},
            {"emit", "", "fq1", 8}, {"emit", "", "pit1", 7}, {"emit", "", "fw1", 8},
            // task NI run 10: Vector Grain (a held note). Start, Size, Fade and Reverse glide too but are taken over at the
            // next pass through each loop (so they never click), up to Size later; the motion's knobs move the particles
            {"vgrain", "", "gain", .1}, {"vgrain", "", "og", -12}, {"vgrain", "", "ggn", .1}, {"vgrain", "", "gpan", -1},
            {"vgrain", "", "gpit", 7}, {"vgrain", "", "sus", .2}, {"vgrain", "", "ax", -100},
            // task NI run 12: FM6 (a held note in Twin fans with every operator up; the Algorithm crossfades over 10 ms; Op 5's
            // Fine on a higher Ratio, so a few cents show within 10 ms)
            {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "gain", 0.1}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "cv", 100}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "mf", 60}, {"fm6", "alg=7;r2=3;l2=70;l3=50;l4=60;l5=50;l6=40", "hf", 60}, /* Key > Mod is heard above C3 only, this note is lower */ {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "og", -12}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "dec", 0.05},
            {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "sus", 0.2}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "fb", 80}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "ei", 100},
            {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "vi", 0}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "wd", 0}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "cpit", 7},
            {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "cfin", 50}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "alg", 0}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "alg", 3},
            {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "r1", 3.5}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "l1", 30}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "t1", 30},
            {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "r2", 3.5}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "l2", 10}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "t2", 30},
            {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "r3", 3.5}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "l3", 10}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "t3", 30},
            {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "r4", 3.5}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "l4", 10}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "t4", 30},
            {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "r5", 3.5}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "l5", 10}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40;r5=4", "t5", 30},
            {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "r6", 3.5}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "l6", 10}, {"fm6", "alg=7;l2=70;l3=50;l4=60;l5=50;l6=40", "t6", 30},
            // task NI run 11: the Grid, every module's numbers are knobs "g<module>_<key>" (the default patch; then presets
            // with the other modules: a held note)
            {"grid", "", "gain", .1}, {"grid", "", "g0_semi", 7}, {"grid", "", "g1_cut", 4000}, {"grid", "", "g1_res", 15},
            {"grid", "", "g2_s", .1}, {"grid", "", "g5_lvl", .1}, {"grid", "", "g1_mod", 0},
            {"grid", "@supersaw", "g0_det", 0}, {"grid", "@supersaw", "g2_cut", 600}, {"grid", "@supersaw", "g4_mix", 0}, {"grid", "@supersaw", "g5_mix", 90},
            {"grid", "@hoover", "g2_drive", 100}, {"grid", "@hoover", "g3_pan", -1}, {"grid", "@growl", "g1_amt", 100},
            {"grid", "@cz", "g0_morph", 1}, {"grid", "@squarelead", "g0_width", 80}, {"grid", "@chip", "g1_bits", 2},
            {"grid", "@glass", "g1_ratio", 7}, {"grid", "@choir", "g1_res", 20}, {"grid", "@acid", "g6_time", .05},
            {"grid", "@vibes", "g6_mod", 100}, {"grid", "@wurli", "g4_rate", 12}};
        // (the Kick's Click sounds only at the hit's start: it reaches the next hit; a drum pad's own knobs too)
        int gOk = 0, gN = 0;
        for (const G& c : cases) {
            if (!makeInstrument(c.inst)) continue;
            gN++;
            auto setup = [&](Instrument& I) {
                std::string st = c.setup; size_t a = 0;
                while (a < st.size()) { size_t b = st.find(';', a); if (b == std::string::npos) b = st.size(); const std::string kv = st.substr(a, b - a);
                    if (!kv.empty() && kv[0] == '@') {   // task NI run 11: a Grid preset by its key
                        const std::string all = kNiPresets, tag = "\"ipk\":\"" + kv.substr(1) + "\"";
                        size_t p0 = 0;
                        while (p0 < all.size()) { size_t p1 = all.find('\n', p0); if (p1 == std::string::npos) p1 = all.size();
                            const std::string ln = all.substr(p0, p1 - p0); p0 = p1 + 1;
                            if (ln.find("\"preset\":\"grid\"") != std::string::npos && ln.find(tag) != std::string::npos) { al::JValue pv; std::string er; if (al::parseJson(ln, pv, er)) I.setJson(pv); break; } }
                        a = b + 1; continue;
                    }
                    const size_t e = kv.find('='); if (e != std::string::npos) I.set(kv.substr(0, e), std::atof(kv.c_str() + e + 1)); a = b + 1; }
            };
            const std::string in = c.inst;
            const long blk = 128, t0 = (long)(.5 * SR) / blk * blk, total = (long)(1.0 * SR);
            auto run = [&](bool turn) {
                auto I = fresh(in); setup(*I);
                Render r; r.L.assign(total, 0); r.R.assign(total, 0);
                for (long pos = 0; pos < total; pos += blk) {
                    if (pos == 0) {
                        if (in == "drums") { for (int k = 36; k < 52; k++) I->noteOn(0, k, .9); }
                        else if (in == "kick" || in[0] == 'z') I->noteOn(0, in == "ztom" ? 60 : 36, in == "ztom" ? .6 : 1);
                        else I->noteOn(0, 45, .8);
                    }
                    if (turn && pos == t0) I->set(c.key, c.to);
                    I->process(&r.L[pos], &r.R[pos], (int)std::min(blk, total - pos));
                }
                return std::make_pair(r, I->latency());
            };
            const auto A = run(false), B = run(true);
            const Render& a = A.first; const Render& b = B.first;
            const double ref = std::max(1e-6, peakOf(a, t0 - (long)(.05 * SR), t0));
            long reach = -1;
            for (long i = t0; i < total; i++) if (std::fabs(b.L[i] - a.L[i]) > .01 * ref) { reach = i - t0; break; }
            auto step = [](const Render& r, long x, long y) { double m = 0; for (long i = x + 1; i < y; i++) m = std::max(m, (double)std::fabs(r.L[i] - r.L[i - 1])); return m; };
            const long w = (long)(.03 * SR);
            const double sTurn = step(b, t0, t0 + w), sRef = std::max(step(a, t0, t0 + w), step(b, t0 + (long)(.04 * SR), t0 + (long)(.09 * SR)));
            const double ms = reach < 0 ? -1 : reach * 1000 / SR, lim = 10 + B.second * 1000 / SR;
            const bool ok = finite(b) && reach >= 0 && ms <= lim && sTurn <= 1.6 * sRef + 1e-4;
            if (ok) gOk++;
            std::printf("glide    %s %-6s %-6s %s-> %-6g reaches the sounding note in %.1f ms, step %.3f (unchanged %.3f)\n", ok ? "ok  " : "FAIL", c.inst, c.key,
                        c.setup[0] ? (std::string(c.setup) + " ").c_str() : "", c.to, ms, sTurn, sRef);
        }
        if (gOk != gN) fails++;
        std::printf("glide    %d of %d knobs glide on sounding notes\n", gOk, gN);
    }
    // task NB (alengine 0.19): live pitch bend and the mod wheel on a sounding note: a full bend up lands 2 semitones
    // higher (pitch by autocorrelation, within 1 %), the wheel makes a vibrato (the pitch swings at least 1.5 %), and
    // neither clicks (the biggest step in the 30 ms after it stays within 1.6 x the unchanged note's)
    {
        auto pitchAt = [](const Render& r, long c, double lo, double hi) {   // Hz, from 60 ms around sample c
            const long w = (long)(.04 * SR), a0 = (long)(SR / hi), a1 = (long)(SR / lo);
            double best = -1e30; long bl = a0;
            std::vector<double> sc(a1 + 2, 0);
            for (long l = a0; l <= a1 + 1; l++) { double s = 0, e = 1e-12; for (long i = c; i < c + w; i++) { s += r.L[i] * r.L[i + l]; e += r.L[i + l] * r.L[i + l]; } sc[l] = s / std::sqrt(e); }
            for (long l = a0 + 1; l <= a1; l++) if (sc[l] > best) { best = sc[l]; bl = l; }
            double d = 0; const double y0 = sc[bl - 1], y1 = sc[bl], y2 = sc[bl + 1], den = y0 - 2 * y1 + y2;
            if (std::fabs(den) > 1e-12) d = .5 * (y0 - y2) / den;
            return SR / (bl + d);
        };
        int bOk = 0, bN = 0;
        const char* insts[] = {"analog", "acid", "psyb", "plant", "sbass", "venom", "wtab", "growl", "crk", "orb", "vfm", "bball", "emit", "vgrain", "grid", "fm6"};
        for (const char* in : insts) {
            if (!makeInstrument(in)) continue;
            const long blk = 128, t0 = (long)(.5 * SR) / blk * blk, total = (long)(1.4 * SR);
            auto run = [&](int what) {   // 0 nothing, 1 full bend up, 2 the mod wheel
                auto I = fresh(in);
                if (std::string(in) == "acid") { I->set("res", 0); I->set("env", 0); I->set("cut", 3000); }
                if (std::string(in) == "psyb") { I->set("as", .9); I->set("fe", 0); I->set("cut", 2500); I->set("sub", 0); }
                if (std::string(in) == "crk") { I->set("mix", 0); I->setJson(al::JValue()); }
                if (std::string(in) == "growl") { for (auto kv : {std::make_pair("fm", 0.0), {"shape", 0.0}, {"mouth", 0.0}, {"sub", 0.0}, {"squash", 0.0}, {"drive", 0.0}, {"wide", 0.0}}) I->set(kv.first, kv.second); I->setJson(al::JValue()); }
                if (std::string(in) == "vgrain") { I->set("spd", 0); I->set("num", 1); I->set("gsz", 600); I->set("gfd", 20); I->set("ax", 0); I->set("ay", 0); }   // one still loop
                if (std::string(in) == "emit") { I->set("frc1", 0); I->set("fw1", 8); I->set("rate1", 20); I->set("grn1", 30); }   // particles that stay on their spot, the band wide open
                if (std::string(in) == "plant") { for (auto kv : {std::make_pair("uni", 1.0), {"fenv", 0.0}, {"lamt", 0.0}, {"space", 0.0}, {"sub", 0.0}, {"cut", 3000.0}, {"a", .005}}) I->set(kv.first, kv.second); I->setJson(al::JValue()); }
                Render r; r.L.assign(total, 0); r.R.assign(total, 0);
                for (long pos = 0; pos < total; pos += blk) {
                    if (pos == 0) I->noteOn(0, 45, .8);
                    if (pos == t0 && what == 1) I->control(2, 0, 1);
                    if (pos == t0 && what == 2) I->control(1, 1, 1);
                    I->process(&r.L[pos], &r.R[pos], (int)std::min(blk, total - pos));
                }
                return r;
            };
            const Render a = run(0), b = run(1), m = run(2);
            auto step = [](const Render& r, long x, long y) { double s = 0; for (long i = x + 1; i < y; i++) s = std::max(s, (double)std::fabs(r.L[i] - r.L[i - 1])); return s; };
            const long w = (long)(.03 * SR);
            const double f0 = pitchAt(a, t0 + (long)(.2 * SR), 60, 300), f1 = pitchAt(b, t0 + (long)(.2 * SR), 60, 300);
            const double ratio = f1 / f0, want = std::pow(2.0, 2.0 / 12);
            double vmin = 1e9, vmax = 0;
            for (int k = 0; k < 12; k++) { const double f = pitchAt(m, t0 + (long)(.15 * SR) + k * (long)(.03 * SR), 60, 300); vmin = std::min(vmin, f); vmax = std::max(vmax, f); }
            const double sRef = step(a, t0, t0 + w);
            const bool okB = finite(b) && std::fabs(ratio / want - 1) < .01 && step(b, t0, t0 + w) <= 1.6 * sRef + 1e-4;
            const bool okM = finite(m) && vmax / vmin > 1.015 && step(m, t0, t0 + w) <= 1.6 * sRef + 1e-4;
            bN += 2; bOk += okB + okM;
            std::printf("bend     %s %-6s full bend up: %.1f Hz -> %.1f Hz (x%.4f, want x%.4f), step %.3f (unchanged %.3f)\n", okB ? "ok  " : "FAIL", in, f0, f1, ratio, want, step(b, t0, t0 + w), sRef);
            std::printf("mod      %s %-6s mod wheel: vibrato %.1f to %.1f Hz (x%.4f), step %.3f\n", okM ? "ok  " : "FAIL", in, vmin, vmax, vmax / vmin, step(m, t0, t0 + w));
        }
        if (bOk != bN) fails++;
        std::printf("bend     %d of %d bend and mod wheel checks pass\n", bOk, bN);
    }
    // task NI run 6: the Fractal's pattern sits on the song's clock (songPos, called by the engine before every block):
    // at 120 BPM a 1/16 step is 6000 frames, the 3-step pattern repeats every 18000. A note at song frame 18000 sounds
    // as a note at frame 0 (same bits after the note); at song frame 6000 (one step on) it is chopped differently; a jump
    // of the song (a loop back) restarts the pattern cleanly (no NaN, no step above the chopped sound's own)
    if (makeInstrument("crk")) {
        auto run = [](long start, long jumpAt, long jumpTo) {
            auto I = makeInstrument("crk"); I->prepare(SR); I->setTempo(120); I->setJson(al::JValue());
            const long blk = 128, total = (long)(1.2 * SR); Render r; r.L.assign(total, 0); r.R.assign(total, 0);
            long song = start;
            for (long pos = 0; pos < total; pos += blk) {
                if (jumpAt >= 0 && pos == jumpAt) song = jumpTo;
                I->songPos(song, 0);
                if (pos == 0) I->noteOn(0, 45, .8);
                I->process(&r.L[pos], &r.R[pos], (int)std::min(blk, total - pos));
                song += blk;
            }
            return r;
        };
        const Render a = run(0, -1, 0), b = run(18000, -1, 0), c = run(6000, -1, 0), d = run(0, 38400, 0);
        const bool okSame = same(a, b), okDiff = diffRms(a, c) > .05 * rms(a);
        double st = 0, ref = 0;
        for (long i = 38401; i < 38400 + 2400; i++) st = std::max(st, (double)std::fabs(d.L[i] - d.L[i - 1]));
        for (long i = 20001; i < 38000; i++) ref = std::max(ref, (double)std::fabs(a.L[i] - a.L[i - 1]));
        const bool okJump = finite(d) && st <= 1.6 * ref + 1e-4;
        std::printf("fractal  %s pattern on the song's clock      a note 3 steps later: %s, 1 step later differs by %.0f %% rms\n", okSame && okDiff ? "ok  " : "FAIL", okSame ? "same bits" : "DIFFERS", 100 * diffRms(a, c) / std::max(1e-9, rms(a)));
        std::printf("fractal  %s a loop back restarts cleanly    step %.3f (chopped sound's own %.3f)\n", okJump ? "ok  " : "FAIL", st, ref);
        if (!(okSame && okDiff && okJump)) fails++;
    }
    // task NI run 5: the user's own tables (SND-10b, the project's S.wtu record, sent by the page as "_wtu" for the
    // Wavetable and "_wtua"/"_wtub" for Ballistic): a record of one saw frame plays as the built-in saw, a sine record as the
    // sine; a table the record of which did not come plays the Basic table (no crash); a Ballistic record plays on A
    if (makeInstrument("wtab") && makeInstrument("venom")) {
        auto rec = [](int k, bool saw) {
            std::string a = "[0", b = "[0";
            double e = 0; for (int n = 1; n < 256; n++) e += saw ? 1.0 / (n * n) : (n == 1);
            for (int n = 1; n < 256; n++) { char t[32]; std::snprintf(t, sizeof t, ",%.6g", saw ? 1.0 / n / std::sqrt(e) : (n == 1 ? 1.0 : 0.0)); a += t; b += ",0"; }
            a += "]"; b += "]";
            return "{\"k\":" + std::to_string(k) + ",\"name\":\"t\",\"a\":[" + a + "],\"b\":[" + b + "]}";
        };
        auto run = [&](const std::string& js) {
            al::JValue v; std::string err; al::parseJson(js, v, err);
            auto I = fresh(v["preset"].str()); I->setJson(v);
            return render(*I, {{.05, .5, 45, .9}}, 128, .7, .5);
        };
        auto corr = [](const Render& a, const Render& b) { double ab = 0, aa = 1e-12, bb = 1e-12; for (size_t i = 0; i < a.L.size(); i++) { ab += a.L[i] * b.L[i]; aa += a.L[i] * a.L[i]; bb += b.L[i] * b.L[i]; } return ab / std::sqrt(aa * bb); };
        const std::string W = "{\"preset\":\"wtab\",\"uni\":1,\"cut\":18000,\"res\":0.1,\"a\":0.003,\"s\":1,";
        int uOk = 0, uN = 0; char buf[200];
        auto line = [&](bool ok, const char* what, const std::string& d) { uN++; uOk += ok; std::printf("usertab  %s %-40s %s\n", ok ? "ok  " : "FAIL", what, d.c_str()); };
        {
            const Render u = run(W + "\"wt\":\"u5\",\"pos\":0,\"_wtu\":" + rec(5, true) + "}"), b = run(W + "\"wt\":\"basic\",\"pos\":" + std::to_string(6.0 / 7) + "}");
            const double c = corr(u, b); std::snprintf(buf, sizeof buf, "correlation with the built-in saw %.4f, rms %.4f / %.4f", c, rms(u), rms(b));
            line(finite(u) && c > .999, "Wavetable: a saw record plays as the saw", buf);
        }
        {
            const Render u = run(W + "\"wt\":\"u7\",\"pos\":0.5,\"_wtu\":" + rec(7, false) + "}"), b = run(W + "\"wt\":\"basic\",\"pos\":0}");
            const double c = corr(u, b); std::snprintf(buf, sizeof buf, "correlation with the built-in sine %.4f", c);
            line(finite(u) && c > .999, "Wavetable: a sine record plays as the sine", buf);
        }
        {
            const Render u = run(W + "\"wt\":\"u9\",\"pos\":0}"), b = run(W + "\"wt\":\"basic\",\"pos\":0}");
            std::snprintf(buf, sizeof buf, "correlation with Basic %.4f", corr(u, b));
            line(finite(u) && same(u, b), "Wavetable: a missing record plays Basic", buf);
        }
        {
            const std::string V = "{\"preset\":\"venom\",\"aun\":1,\"bl\":0,\"al\":0.8,\"fo\":0,\"dt\":0,\"s1\":1,\"a1\":0.003,\"fc\":20000,\"fr\":0,\"cm\":0,\"mono\":0,";
            const Render u = run(V + "\"aw\":21,\"ap\":0,\"_wtua\":" + rec(5, true) + "}"), b = run(V + "\"aw\":0,\"ap\":" + std::to_string(10.0 / 15) + "}"), z = run(V + "\"aw\":0,\"ap\":0}");
            const double c = std::fabs(corr(u, b)), lv = 20 * std::log10(rms(u) / std::max(1e-12, rms(b)));
            std::snprintf(buf, sizeof buf, "|correlation| with Ballistic's saw frame %.4f, level %+.2f dB, vs the sine frame %.4f", c, lv, std::fabs(corr(u, z)));
            // (the built-in saw is drawn in time and peaks at 1; a record's 255 harmonics overshoot by about 18 %
            // (Gibbs), so the peak-levelled table sits about 1.4 dB lower, as in the app)
            line(finite(u) && c > .98 && std::fabs(lv) < 2 && std::fabs(corr(u, z)) < .95, "Ballistic: a saw record on A plays the saw", buf);
        }
        if (uOk != uN) fails++;
        std::printf("usertab  %d of %d user table checks pass\n", uOk, uN);
    }
    // task NB: Psy Bass v2 (lane L's SND-6a): Ladder drive rounds a screaming resonance, Blip starts the note high and
    // comes back, Snap attack starts at once without a click, Ladder drive 0 is the old ladder
    if (makeInstrument("psyb")) {
        const long blk = 128, total = (long)(.6 * SR);
        auto run = [&](const char* setup, int pitch = 45) {
            auto I = fresh("psyb");
            std::string st = setup; size_t a = 0;
            while (a < st.size()) { size_t b = st.find(';', a); if (b == std::string::npos) b = st.size(); const std::string kv = st.substr(a, b - a);
                const size_t e = kv.find('='); if (e != std::string::npos) I->set(kv.substr(0, e), std::atof(kv.c_str() + e + 1)); a = b + 1; }
            Render r; r.L.assign(total, 0); r.R.assign(total, 0);
            for (long pos = 0; pos < total; pos += blk) { if (pos == 0) I->noteOn(0, pitch, 1.0); I->process(&r.L[pos], &r.R[pos], (int)std::min(blk, total - pos)); }
            return r;
        };
        auto ups = [](const Render& r, long x, long y) { int n = 0; for (long i = x + 1; i < y; i++) if (r.L[i - 1] < 0 && r.L[i] >= 0) n++; return n; };
        auto stepMax = [](const Render& r, long x, long y) { double m = 0; for (long i = x + 1; i < y; i++) m = std::max(m, (double)std::fabs(r.L[i] - r.L[i - 1])); return m; };
        int vOk = 0, vN = 0;
        auto line = [&](bool ok, const char* what, const std::string& d) { vN++; vOk += ok; std::printf("psyb v2  %s %-34s %s\n", ok ? "ok  " : "FAIL", what, d.c_str()); };
        char buf[200];
        {   // the ladder at 95 % resonance: drive rounds the ringing
            const Render a = run("as=.9;res=95;ld=0;sat=0"), b = run("as=.9;res=95;ld=80;sat=0");
            const double pa = peakOf(a), pb = peakOf(b);
            std::snprintf(buf, sizeof buf, "peak %.2f at 0 %%, %.2f at 80 %%", pa, pb);
            line(finite(b) && pb < .9 * pa && pb > .05, "Ladder drive rounds resonance", buf);
        }
        {   // Blip 12 st, 15 ms: the first 30 ms run faster than later; by 200 ms it is the plain note
            const char* base = "as=.9;fe=0;tk=0;cut=3000;sub=0;sat=0;res=0";
            const Render a = run(base, 69), b = run((std::string(base) + ";bl=12;bt=.015").c_str(), 69);
            const long w0 = (long)(.002 * SR), w1 = (long)(.03 * SR), l0 = (long)(.2 * SR), l1 = (long)(.4 * SR);
            const int ea = ups(a, w0, w1), eb = ups(b, w0, w1), la = ups(a, l0, l1), lb = ups(b, l0, l1);
            std::snprintf(buf, sizeof buf, "cycles in 2-30 ms: %d plain, %d blip; 200-400 ms: %d, %d", ea, eb, la, lb);
            line(finite(b) && eb >= ea * 1.3 && std::abs(la - lb) <= 1, "Blip starts high and comes back", buf);
        }
        {   // Snap attack with Attack at 50 ms: full level within about 1 ms, no click
            const char* base = "as=.9;aa=.05;fe=0;tk=0;cut=1500;sub=0";
            const Render a = run(base), b = run((std::string(base) + ";snap=1").c_str());
            const long lat = 20, t1 = lat + (long)(.0015 * SR);
            const double full = peakOf(b, (long)(.1 * SR), (long)(.2 * SR));
            double eb = 0, ea = 0; for (long i = t1; i < t1 + (long)(.004 * SR); i++) { eb = std::max(eb, (double)std::fabs(b.L[i])); ea = std::max(ea, (double)std::fabs(a.L[i])); }
            const double s0 = stepMax(b, 0, lat + (long)(.002 * SR)), sRef = stepMax(b, (long)(.1 * SR), (long)(.2 * SR));
            std::snprintf(buf, sizeof buf, "1.5-5.5 ms level %.2f of full (Attack alone %.2f), start step %.3f (sounding %.3f)", eb / full, ea / full, s0, sRef);
            line(finite(b) && eb > .6 * full && eb > 1.5 * ea && s0 <= 1.6 * sRef + 1e-4, "Snap attack: at once, no click", buf);
        }
        {   // the knobs reach a project's object (setJson): ld, bl, bt, snap
            auto I = fresh("psyb");
            al::JValue o; o.t = al::JValue::Object;
            auto num = [&](const char* k, double v) { al::JValue x; x.t = al::JValue::Number; x.n = v; o.o.push_back({k, x}); };
            num("ld", 60); num("bl", 7); num("bt", .03); { al::JValue x; x.t = al::JValue::Bool; x.b = true; o.o.push_back({"snap", x}); }
            I->setJson(o);
            std::snprintf(buf, sizeof buf, "ld %g, bl %g, bt %g", I->get("ld"), I->get("bl"), I->get("bt"));
            line(I->get("ld") == 60 && I->get("bl") == 7 && I->get("bt") == .03, "project values reach the engine", buf);
        }
        if (vOk != vN) fails++;
        std::printf("psyb v2  %d of %d checks pass\n", vOk, vN);
    }

    // task NB (SND-8a, 8b port): the Kick designer's hit, second version: made at 4x (no fold-back when driven hard),
    // the "zap" click, the drawn pitch and level curves, no peak above full scale
    if (makeInstrument("kick")) {
        int vOk = 0, vN = 0;
        char buf[220];
        auto line = [&](bool ok, const char* what, const std::string& d) { vN++; vOk += ok; std::printf("kick v2  %s %-36s %s\n", ok ? "ok  " : "FAIL", what, d.c_str()); };
        auto fin = [](const std::vector<float>& v) { for (float x : v) if (!std::isfinite(x)) return false; return true; };
        auto pk = [](const std::vector<float>& v, size_t a = 0, size_t b = (size_t)-1) { double m = 0; for (size_t i = a; i < std::min(b, v.size()); i++) m = std::max(m, (double)std::fabs(v[i])); return m; };
        auto rms = [](const std::vector<float>& v, size_t a, size_t b) { double e = 0; b = std::min(b, v.size()); for (size_t i = a; i < b; i++) e += (double)v[i] * v[i]; return std::sqrt(e / std::max<size_t>(1, b - a)); };
        auto ups = [](const std::vector<float>& v, size_t a, size_t b) { int n = 0; for (size_t i = a + 1; i < std::min(b, v.size()); i++) if (v[i - 1] < 0 && v[i] >= 0) n++; return n; };
        {   // a steady 1100 Hz body driven at 100 %: energy away from its harmonics (fold-back) in 100 ms, old port against v2
            al::kick::KickParams o; o.tune = 69 + 12 * std::log2(1100.0 / 440); o.start = 0; o.sweep = .008; o.len = .4; o.tail = 100; o.click = 0; o.drive = 100;
            al::kick2::Params q; q.tune = o.tune; q.start = 0; q.sweep = .008; q.len = .4; q.tail = 100; q.click = 0; q.drive = 100;
            const std::vector<float> a = al::kick::render(o, SR), b = al::kick2::render(q, SR);
            auto alias = [&](const std::vector<float>& v) {
                const size_t N = 4800, s0 = (size_t)(.05 * SR); double inH = 0, off = 0;
                for (int k = 1; k < 2000; k++) {   // bins of 10 Hz up to 20 kHz, Hann window
                    double re = 0, im = 0;
                    for (size_t i = 0; i < N; i++) { const double w = .5 - .5 * std::cos(2 * M_PI * i / N), x = v[s0 + i] * w, ph = 2 * M_PI * k * i / N; re += x * std::cos(ph); im -= x * std::sin(ph); }
                    const double e = re * re + im * im, hz = k * 10.0, r = std::fmod(hz, 1100.0);
                    if (r <= 30 || r >= 1070) inH += e; else off += e;
                }
                return off / std::max(1e-30, inH + off);
            };
            const double fa = alias(a), fb = alias(b);
            std::snprintf(buf, sizeof buf, "energy off the harmonics: first port %.2e, v2 %.2e (%.1f dB less)", fa, fb, 10 * std::log10(fa / std::max(1e-30, fb)));
            line(fin(b) && fb < fa / 10, "Drive 100: no fold-back (4x, ADAA)", buf);
        }
        {   // the five clicks: each one sounds in the first 10 ms and differs from the others; zap is a falling chirp
            al::kick2::Params q; q.click = 100; q.drive = 20;
            std::vector<std::vector<float>> h; bool ok = true; std::string d;
            for (const char* c : {"off", "tick", "snap", "knock", "noise", "zap"}) { q.ctype = c; h.push_back(al::kick2::render(q, SR)); ok = ok && fin(h.back()) && pk(h.back()) < 1.0; }
            double minDiff = 1e9;
            for (size_t i = 1; i < h.size(); i++) { double e = 0; for (size_t k = 0; k < (size_t)(.01 * SR); k++) { const double x = h[i][k] - h[0][k]; e += x * x; } minDiff = std::min(minDiff, std::sqrt(e / (.01 * SR))); }
            const int z0 = ups(h[5], 0, (size_t)(.002 * SR)), z1 = ups(h[5], (size_t)(.008 * SR), (size_t)(.01 * SR));
            std::snprintf(buf, sizeof buf, "smallest change from 'off' in 10 ms %.3f rms; zap's cycles 0-2 ms %d, 8-10 ms %d", minDiff, z0, z1);
            line(ok && minDiff > .01 && z0 > z1, "five clicks, zap included", buf);
        }
        auto viaJson = [&](const char* pc, const char* ac, double tune) {   // the instrument, as the bridge hands it a project's object
            auto I = fresh("kick");
            al::JValue o; o.t = al::JValue::Object;
            auto num = [&](const char* k, double v) { al::JValue x; x.t = al::JValue::Number; x.n = v; o.o.push_back({k, x}); };
            auto cur = [&](const char* k, const char* spec) {   // "x:y,x:y"
                if (!spec) return;
                al::JValue arr; arr.t = al::JValue::Array; std::string s = spec; size_t a = 0;
                while (a < s.size()) { size_t b = s.find(',', a); if (b == std::string::npos) b = s.size(); const std::string pr = s.substr(a, b - a); const size_t c = pr.find(':');
                    al::JValue e; e.t = al::JValue::Array; al::JValue x0, y0; x0.t = y0.t = al::JValue::Number; x0.n = std::atof(pr.substr(0, c).c_str()); y0.n = std::atof(pr.c_str() + c + 1);
                    e.a.push_back(x0); e.a.push_back(y0); arr.a.push_back(e); a = b + 1; }
                o.o.push_back({k, arr});
            };
            num("tune", tune); num("len", .5); num("click", 0); num("drive", 0); num("tail", 60); num("gain", 1); cur("pc", pc); cur("ac", ac);
            I->setJson(o);
            const long total = (long)(.6 * SR); std::vector<float> L(total, 0), R(total, 0);
            for (long pos = 0; pos < total; pos += 128) { if (pos == 0) I->noteOn(0, 36, 1.0); I->process(&L[pos], &R[pos], (int)std::min(128L, total - pos)); }
            return L;
        };
        {   // a drawn pitch curve two octaves up for 40 ms; Tune +12 moves the whole curve up an octave
            const auto flat = viaJson("0:0,0.5:0", nullptr, 33), drawn = viaJson("0:24,0.04:24,0.05:0,0.5:0", nullptr, 33), up = viaJson("0:24,0.04:24,0.05:0,0.5:0", nullptr, 45);
            const size_t a = (size_t)(.005 * SR), b = (size_t)(.035 * SR), c = (size_t)(.1 * SR), d = (size_t)(.3 * SR);
            const int f0 = ups(flat, a, b), f1 = ups(drawn, a, b), l1 = ups(drawn, c, d), l2 = ups(up, c, d);
            std::snprintf(buf, sizeof buf, "cycles 5-35 ms: flat %d, drawn %d; 100-300 ms: %d, Tune +12: %d", f0, f1, l1, l2);
            line(fin(drawn) && f1 >= 3 * f0 && std::abs(l2 - 2 * l1) <= 2, "drawn pitch curve, Tune moves it", buf);
        }
        {   // a drawn level curve that rises late: louder at 60 % of the length than at 5 %; the dots' curve the other way
            const auto dots = viaJson(nullptr, nullptr, 33), drawn = viaJson(nullptr, "0:0.15,0.6:1,1:0", 33);
            const size_t e0 = (size_t)(.01 * SR), e1 = (size_t)(.04 * SR), m0 = (size_t)(.28 * SR), m1 = (size_t)(.31 * SR);
            const double a0 = rms(dots, e0, e1), a1 = rms(dots, m0, m1), b0 = rms(drawn, e0, e1), b1 = rms(drawn, m0, m1);
            std::snprintf(buf, sizeof buf, "rms early/late: dots %.3f/%.3f, drawn %.3f/%.3f", a0, a1, b0, b1);
            line(fin(drawn) && a1 < a0 && b1 > 2 * b0, "drawn level curve", buf);
        }
        {   // the hardest preset (Hardstyle: drive 96, punch 1300 Hz) never reaches full scale; the body sits near .95
            al::kick2::Params q; q.tune = 30; q.start = 1300; q.sweep = .13; q.bend = 68; q.len = .5; q.tail = 52; q.click = 60; q.drive = 96;
            const auto h = al::kick2::render(q, SR);
            const double p = pk(h), body = pk(h, (size_t)(.006 * SR));
            std::snprintf(buf, sizeof buf, "peak %.4f, body %.3f", p, body);
            line(fin(h) && p < 1.0 && body > .85, "Hardstyle: no peak above full scale", buf);
        }
        if (vOk != vN) fails++;
        std::printf("kick v2  %d of %d checks pass\n", vOk, vN);
    }
    // task NI run 3: the Sampler's own cases: the user's sample (setSample, as scene_load hands the project's "sfile"),
    // its pitch by key, Rev, Loop while held, One-shot past the note's end, Grains on a user sample, no sample = silence
    if (makeInstrument("sampler")) {
        int sOk = 0, sN = 0;
        auto line = [&](bool ok, const char* what, const std::string& d) { sN++; sOk += ok; std::printf("sampler  %s %-40s %s\n", ok ? "ok  " : "FAIL", what, d.c_str()); };
        auto obj = [](const std::string& js) { al::JValue v; std::string e; al::parseJson(js, v, e); return v; };
        const size_t n = (size_t)SR;   // a 1 s 220 Hz tone that falls away (its second half quieter: Rev shows)
        auto l = std::make_shared<std::vector<float>>(n), r = std::make_shared<std::vector<float>>(n);
        for (size_t i = 0; i < n; i++) { const double t = i / SR; (*l)[i] = (*r)[i] = (float)(.8 * std::sin(2 * M_PI * 220 * t) * std::exp(-3 * t) * std::min(1.0, t / .002) * std::min(1.0, (1 - t) / .002)); }
        auto play = [&](const std::string& js, bool user, int pitch, double dur, double total) {
            auto I = fresh("sampler"); I->setJson(obj(js)); if (user) I->setSample(l, r);
            Render x = render(*I, {{.01, dur, pitch, 1}}, 128, total, 0);
            return x;
        };
        auto ups = [](const Render& x, double a, double b) { int c = 0; for (long i = (long)(a * SR) + 1; i < (long)(b * SR) && i < (long)x.L.size(); i++) if (x.L[i - 1] < 0 && x.L[i] >= 0) c++; return c; };
        auto rmsAt = [](const Render& x, double a, double b) { double e = 0; long k = 0; for (long i = (long)(a * SR); i < (long)(b * SR) && i < (long)x.L.size(); i++, k++) e += (double)x.L[i] * x.L[i]; return std::sqrt(e / std::max(1L, k)); };
        char d[200];
        const std::string base = "{\"preset\":\"sampler\",\"buf\":\"BUF1\",\"mode\":\"oneshot\",\"start\":0,\"end\":1,\"a\":0.001,\"d\":0.3,\"s\":1,\"r\":0.05,\"cut\":18000,\"res\":0.7,\"ftype\":\"off\",\"rev\":false,\"loop\":null,\"gain\":1}";
        {   const Render a = play(base, true, 60, .1, 1.2), b = play(base, true, 72, .1, 1.2);
            const int ca = ups(a, .05, .35), cb = ups(b, .05, .35);
            std::snprintf(d, sizeof d, "cycles 50-350 ms: key 60 %d (66 expected), key 72 %d", ca, cb);
            line(finite(a) && std::abs(ca - 66) <= 2 && std::abs(cb - 2 * ca) <= 3, "user sample at its pitch, an octave up", d); }
        {   const Render a = play(base, true, 60, .1, 1.2);
            std::snprintf(d, sizeof d, "rms at 0.5-0.6 s %.4f (the note was 0.1 s)", rmsAt(a, .5, .6));
            line(rmsAt(a, .5, .6) > .01 && peakOf(a, (long)(1.05 * SR)) < 1e-6, "One-shot plays on past the note, then ends", d); }
        {   std::string rv = base; rv.replace(rv.find("\"rev\":false"), 11, "\"rev\":true");
            const Render a = play(base, true, 60, .1, 1.2), b = play(rv, true, 60, .1, 1.2);
            std::snprintf(d, sizeof d, "first 0.2 s / 0.6-0.8 s: forward %.3f/%.3f, Rev %.3f/%.3f", rmsAt(a, .02, .2), rmsAt(a, .6, .8), rmsAt(b, .02, .2), rmsAt(b, .6, .8));
            line(rmsAt(a, .02, .2) > rmsAt(a, .6, .8) && rmsAt(b, .02, .2) < rmsAt(b, .6, .8), "Rev plays it backwards", d); }
        {   std::string cl = base; cl.replace(cl.find("\"oneshot\""), 9, "\"classic\""); cl.replace(cl.find("\"end\":1"), 7, "\"end\":0.3");
            const Render a = play(cl, true, 60, 2.0, 2.5);
            std::string nl = cl; nl.replace(nl.find("\"loop\":null"), 11, "\"loop\":false");
            const Render b = play(nl, true, 60, 2.0, 2.5);
            std::snprintf(d, sizeof d, "rms at 1.5-1.9 s: Loop on %.4f, off %.6f", rmsAt(a, 1.5, 1.9), rmsAt(b, 1.5, 1.9));
            line(finite(a) && rmsAt(a, 1.5, 1.9) > .05 && rmsAt(b, 1.5, 1.9) < .02, "Classic loops Start..End while held", d); }
        {   const std::string gr = "{\"preset\":\"sampler\",\"buf\":\"BUF1\",\"mode\":\"grain\",\"pos\":0.2,\"size\":0.1,\"dens\":30,\"spray\":30,\"scan\":0,\"prand\":5,\"a\":0.05,\"d\":0.3,\"s\":1,\"r\":0.3,\"cut\":12000,\"res\":0.7,\"ftype\":\"lowpass\",\"rev\":false,\"loop\":null,\"gain\":0.6}";
            const Render a = play(gr, true, 60, 2.0, 3.0);
            std::snprintf(d, sizeof d, "rms at 1.5-1.9 s %.4f, L/R differ %s, end %.1e", rmsAt(a, 1.5, 1.9), diffRms(a, a) == 0 && a.L != a.R ? "yes" : "no", peakOf(a, (long)(2.9 * SR)));
            line(finite(a) && rmsAt(a, 1.5, 1.9) > .01 && a.L != a.R && peakOf(a, (long)(2.9 * SR)) < 1e-6, "Grains hold a user sample, spread, end", d); }
        {   const Render a = play(base, false, 60, .5, 1.0);
            line(finite(a) && peakOf(a) == 0, "a sample that has not reached the engine: silence", "no crash"); }
        if (sOk != sN) fails++;
        std::printf("sampler  %d of %d checks pass\n", sOk, sN);
    }

    // task VX-5: the Sing Synth's voice frames (cc 102 pitch, cc 103 loudness, brightness and breath, which runs a frame):
    // a voice sung 30 cents sharp of C4 for 0.6 s in A minor, then G#4 (not in A minor): the synth plays C4, then A4
    // or G4 (snapped into the key), and falls silent after the voice stops; A4 = 440 Hz means 69
    if (std::find(only.begin(), only.end(), std::string("vxsyn")) != only.end()) {
        int vN = 0, vOk = 0;
        auto I = makeInstrument("vxsyn"); I->prepare(SR);
        I->setText("ks", "minor"); I->set("kr", 9); I->set("rt", 0); I->setText("lat", "fast");
        std::vector<float> L((size_t)(2.0 * SR)), R2((size_t)(2.0 * SR));
        double out1 = -1, out2 = -1; const int hop = 120;   // 2.5 ms frames
        for (long pos = 0; pos < (long)L.size(); pos += hop) {
            const double t = pos / SR; const double m = t < .6 ? 60.3 : t < 1.2 ? 68.1 : 0;
            I->control(1, 102, m / 128); I->control(1, 103, (200.0 * 65536 + 100 * 256 + 10) / 16777216.0);
            I->process(&L[pos], &R2[pos], hop);
            if (t > .5 && t < .6) out1 = vxsynVoiceOut(I.get());
            if (t > 1.1 && t < 1.2) out2 = vxsynVoiceOut(I.get());
        }
        auto pkA = [&](double a, double b) { double q = 0; for (long i = (long)(a * SR); i < (long)(b * SR); i++) q = std::max(q, (double)std::fabs(L[i])); return q; };
        vN++; if (std::fabs(out1 - 60) < .05) vOk++; else std::printf("vxsyn voice: 60.3 sung played %.3f, not 60\n", out1);
        vN++; if (std::fabs(out2 - 67) < .05 || std::fabs(out2 - 69) < .05) vOk++; else std::printf("vxsyn voice: 68.1 sung played %.3f, not 67 or 69\n", out2);
        vN++; if (pkA(.2, .6) > .01) vOk++; else std::printf("vxsyn voice: silent while singing\n");
        vN++; if (pkA(1.7, 2.0) < 1e-4) vOk++; else std::printf("vxsyn voice: still sounds after the voice stopped\n");
        std::printf("vxsyn voice frames: %d of %d\n", vOk, vN);
        if (vOk != vN) fails++;
        // task NP 13: the microphone in 421Brain: a sung tone (a pulse-like voice with overtones, 30 cents sharp of C4) handed
        // to input() as the engine does, 128 frames at a time: the synth plays C4 in A minor; a quiet input (below the gate)
        // plays nothing; inputEnd() closes the gate
        int iN = 0, iOk = 0;
        auto J = makeInstrument("vxsyn"); J->prepare(SR);
        J->setText("ks", "minor"); J->set("kr", 9); J->set("rt", 0); J->setText("lat", "fast");
        const double f0 = 440 * std::pow(2, (60.3 - 69) / 12); std::vector<float> L2((size_t)(2.4 * SR)), R3(L2.size()), X(128);
        double o1 = -1, ph = 0; bool nan = false;
        for (long pos = 0; pos + 128 <= (long)L2.size(); pos += 128) {
            const double t = pos / SR, a = t < 1.0 ? .3 : t < 1.6 ? .0003 : 0;
            for (int i = 0; i < 128; i++) { double v = 0; for (int h = 1; h <= 6; h++) v += std::sin(6.283185307179586 * ph * h) / h; X[i] = (float)(a * v * .6); ph += f0 / SR; if (ph >= 1) ph -= 1; }
            if (t < 2.0) J->input(X.data(), 128); else if (t < 2.0 + 128 / SR) J->inputEnd();
            J->process(&L2[pos], &R3[pos], 128);
            if (t > .8 && t < .9) o1 = vxsynVoiceOut(J.get());
        }
        for (float v : L2) if (!std::isfinite(v)) nan = true;
        auto pkB = [&](double a, double b) { double q = 0; for (long i = (long)(a * SR); i < (long)(b * SR) && i < (long)L2.size(); i++) q = std::max(q, (double)std::fabs(L2[i])); return q; };
        iN++; if (std::fabs(o1 - 60) < .05) iOk++; else std::printf("vxsyn input: 60.3 sung into the input played %.3f, not 60\n", o1);
        iN++; if (pkB(.3, .9) > .01 && !nan) iOk++; else std::printf("vxsyn input: silent (or NaN) while singing into the input\n");
        iN++; if (pkB(1.4, 1.6) < 1e-4) iOk++; else std::printf("vxsyn input: a voice below the gate still sounds (%.5f)\n", pkB(1.4, 1.6));
        iN++; if (vxsynInputFrames(J.get()) > 600) iOk++; else std::printf("vxsyn input: only %.0f tracker frames\n", vxsynInputFrames(J.get()));
        iN++; if (vxsynVoiceOut(J.get()) < 0) iOk++; else std::printf("vxsyn input: the gate stays open after inputEnd\n");
        std::printf("vxsyn input (task NP 13): %d of %d\n", iOk, iN);
        if (iOk != iN) fails++;
    }
    // task SE4 (24 Dec 2026): Grid's Drive and Wavefolder keep the top end. A sine through each at its lowest setting,
    // played at C4 and at G9 (12.5 kHz): the high note's fundamental is within 1.2 dB of the low note's (it was 3.3 dB
    // down), and a note through a patch without them is as it was (the same level at both pitches)
    if (std::find(only.begin(), only.end(), std::string("grid")) != only.end()) {
        int gN = 0, gOk = 0;
        auto level = [&](const char* mod, int pitch) {
            std::string j = std::string("{\"preset\":\"grid\",\"gain\":0.6,\"g\":{\"mods\":[{\"id\":\"o\",\"type\":\"osc\",\"p\":{\"wave\":\"sine\",\"semi\":0,\"fm\":0}},") + mod +
                "{\"id\":\"u\",\"type\":\"out\",\"p\":{\"lvl\":0.5}}],\"cables\":[" + (*mod ? "{\"a\":\"o\",\"ao\":0,\"b\":\"d\",\"bi\":0},{\"a\":\"d\",\"ao\":0,\"b\":\"u\",\"bi\":0}" : "{\"a\":\"o\",\"ao\":0,\"b\":\"u\",\"bi\":0}") + "]}}";
            al::JValue v; std::string err; if (!al::parseJson(j, v, err)) return -1.0;
            auto I = fresh("grid"); I->setJson(v);
            const Render r = render(*I, {{0, 1.0, pitch, .8}}, 128, 1.0, .2);
            const double f = 440 * std::pow(2, (pitch - 69) / 12.0), w = 6.283185307179586 * f / SR; double c = 0, q = 0;   // the fundamental, 0.3 s to 0.9 s
            for (long i = (long)(.3 * SR); i < (long)(.9 * SR); i++) { c += r.L[i] * std::cos(w * i); q += r.L[i] * std::sin(w * i); }
            return std::sqrt(c * c + q * q) / (.3 * SR);
        };
        const char* mods[3] = {"", "{\"id\":\"d\",\"type\":\"drive\",\"p\":{\"drive\":0}},", "{\"id\":\"d\",\"type\":\"fold\",\"p\":{\"amt\":0}},"};
        const char* names[3] = {"no module", "Drive", "Wavefolder"};
        for (int k = 0; k < 3; k++) {
            const double lo = level(mods[k], 60), hi = level(mods[k], 127), d = 20 * std::log10(std::max(hi, 1e-12) / std::max(lo, 1e-12));
            gN++; if (lo > .01 && std::fabs(d) < (k ? 1.2 : .3)) gOk++; else std::printf("grid top end: %s: 12.5 kHz is %.2f dB against C4 (level %.4f)\n", names[k], d, lo);
        }
        std::printf("grid top end (task SE4): %d of %d\n", gOk, gN);
        if (gOk != gN) fails++;
    }
    // task SE6 (24 Dec 2026): Grid's voice runs at twice the song's rate, four times with "clean", once with "classic".
    // A saw at C5 through full Drive: what folds back under 20 kHz falls by 8 dB with twice and 5 dB more with four times, the
    // note stays as loud. A patch with every way through the voice (Noise, a Reverb of the voice's own) gives the same bits
    // at any block size, and at 96 kHz the standard form is the light one, bit for bit
    if (std::find(only.begin(), only.end(), std::string("grid")) != only.end()) {
        int gN = 0, gOk = 0;
        auto play = [&](const std::string& mods, const std::string& cables, const char* q, const std::vector<N>& notes, int block, double len, double rate = SR) {
            al::JValue v; std::string err;
            al::parseJson("{\"preset\":\"grid\",\"gain\":0.6,\"quality\":\"" + std::string(q) + "\",\"g\":{\"mods\":[" + mods + "],\"cables\":[" + cables + "]}}", v, err);
            auto I = fresh("grid"); if (rate != SR) { I->prepare(rate); I->setTempo(145); }
            I->setJson(v);
            return render(*I, notes, block, len, .1);
        };
        auto wire = [](const char* a, const char* b) { return std::string("{\"a\":\"") + a + "\",\"ao\":0,\"b\":\"" + b + "\",\"bi\":0}"; };
        const std::string osc = "{\"id\":\"o\",\"type\":\"osc\",\"p\":{\"wave\":\"sawtooth\",\"semi\":0,\"fm\":0}},", drv = "{\"id\":\"d\",\"type\":\"drive\",\"p\":{\"drive\":100}},",
                          out = "{\"id\":\"u\",\"type\":\"out\",\"p\":{\"lvl\":0.5}}";
        const char* forms[3] = {"classic", "", "clean"};
        double fold[3], loud[3];
        for (int k = 0; k < 3; k++) {
            const Render r = play(osc + drv + out, wire("o", "d") + "," + wire("d", "u"), forms[k], {{0, 1.0, 72, .9}}, 128, 1.0);
            const int W = 32768; const long from = (long)(.3 * SR); const double f0 = 440 * std::pow(2, 3 / 12.0), pi = 3.14159265358979323846;
            std::vector<std::complex<double>> x(W);
            for (int i = 0; i < W; i++) { const double p = 2 * pi * i / W; x[i] = r.L[from + i] * (.35875 - .48829 * std::cos(p) + .14128 * std::cos(2 * p) - .01168 * std::cos(3 * p)); }
            for (int i = 1, j = 0; i < W; i++) { int b = W >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(x[i], x[j]); }
            for (int m = 2; m <= W; m <<= 1) for (int i = 0; i < m / 2; i++) { const std::complex<double> w = std::polar(1.0, -2 * pi * i / m); for (int j = i; j < W; j += m) { const auto a = x[j], b = x[j + m / 2] * w; x[j] = a + b; x[j + m / 2] = a - b; } }
            double want = 0, wrong = 0;   // the bins of the note's own partials (6 on each side), and all others
            for (int i = 20; i < 20000 * W / SR; i++) { const double h = i * SR / W / f0, off = std::fabs(h - std::round(h)) * f0 * W / SR; (off < 6 && h > .5 ? want : wrong) += std::norm(x[i]); }
            fold[k] = 10 * std::log10(wrong / want); loud[k] = 10 * std::log10(want);
        }
        std::printf("grid fold-back (task SE6): a saw at C5 through full Drive, classic %.1f dB, standard %.1f dB, clean %.1f dB\n", fold[0], fold[1], fold[2]);
        gN++; if (fold[1] < fold[0] - 8 && fold[2] < fold[1] - 5) gOk++; else std::printf("grid fold-back: the finer forms do not fold back less\n");
        gN++; if (std::fabs(loud[1] - loud[0]) < .3 && std::fabs(loud[2] - loud[0]) < .3) gOk++; else std::printf("grid fold-back: level %.2f dB (standard) and %.2f dB (clean) against classic\n", loud[1] - loud[0], loud[2] - loud[0]);
        // Noise and saw through a Reverb of the voice's own (it stands before a filter), Drive after it
        const std::string many = osc + drv + "{\"id\":\"n\",\"type\":\"noise\",\"p\":{}},{\"id\":\"m\",\"type\":\"mix\",\"p\":{}},{\"id\":\"r\",\"type\":\"verb\",\"p\":{}},{\"id\":\"f\",\"type\":\"filt\",\"p\":{}}," + out;
        const std::string ways = wire("o", "m") + ",{\"a\":\"n\",\"ao\":0,\"b\":\"m\",\"bi\":1}," + wire("m", "r") + "," + wire("r", "f") + "," + wire("f", "d") + "," + wire("d", "u");
        const std::vector<N> notes = {{.01, .3, 48, .9}, {.1, .2, 60, .7}, {.2, .3, 67, .8}, {.45, .1, 72, 1}};
        for (int k = 0; k < 3; k++) {
            const Render a = play(many, ways, forms[k], notes, 128, .8);
            gN++; if (peakOf(a) > .003 && finite(a) && same(a, play(many, ways, forms[k], notes, 37, .8)) && same(a, play(many, ways, forms[k], notes, 1024, .8))) gOk++;
            else std::printf("grid fold-back: \"%s\" is silent (peak %.4f), not finite, or changes with the block size\n", forms[k], peakOf(a));
        }
        gN++; if (same(play(many, ways, "", notes, 128, .8, 96000), play(many, ways, "classic", notes, 128, .8, 96000))) gOk++; else std::printf("grid fold-back: at 96 kHz the standard form is not the light one\n");
        std::printf("grid fold-back (task SE6): %d of %d\n", gOk, gN);
        if (gOk != gN) fails++;
    }
    std::printf("%s: %d of %zu instruments work\n", fails ? "FAIL" : "PASS", (int)only.size() - fails, only.size());
    return fails ? 1 : 0;
}
