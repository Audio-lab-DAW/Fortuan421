// alrender: offline renders through the native engine core (task NB-N3a).
//   alrender list                                   the device types the core has
//   alrender latency <catalog.json>                 how late every effect of the app's list is with its first settings: what it
//                                                    declares and what noise sent through it shows, as JSON lines
//   alrender cases <cases.json> <in.wav> <outdir> [block]   one output WAV per case, timing as JSON lines;
//                                                    block: frames per call (default 128, the web engine's)
// cases.json: {"cases":[{"name":"limit-trans","chain":[{"type":"limit","p":{...}}]}, ...]}
// The settings "p" are those the page posts to the worklet (see tools/native-lab/make_ref_core.py).
#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>
#include "../common/json.h"
#include "../common/wav.h"
#include "core/graph.h"
#include "core/offline_fx.h"

using namespace al;

static bool readFile(const std::string& p, std::string& s) {
    std::ifstream f(p, std::ios::binary); if (!f) return false;
    std::stringstream b; b << f.rdbuf(); s = b.str(); return true;
}
static bool wavWrite(const std::string& path, int sr, const std::vector<float>& L, const std::vector<float>& R) {
    FILE* f = fopen(path.c_str(), "wb"); if (!f) return false;
    const uint32_t n = (uint32_t)L.size(), bytes = n * 8;
    auto u32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
    fwrite("RIFF", 1, 4, f); u32(36 + bytes); fwrite("WAVEfmt ", 1, 8, f); u32(16); u16(3); u16(2); u32((uint32_t)sr); u32((uint32_t)sr * 8); u16(8); u16(32);
    fwrite("data", 1, 4, f); u32(bytes);
    std::vector<float> il(2 * (size_t)n); for (uint32_t i = 0; i < n; i++) { il[2 * i] = L[i]; il[2 * i + 1] = R[i]; }
    fwrite(il.data(), 4, il.size(), f); fclose(f); return true;
}

// The lag (0 to `most` frames) at which the output looks most like the noise that went in.
static int heardLag(const std::vector<float>& in, const std::vector<float>& out, int most) {
    int at = 0; double top = 0;
    for (int d = 0; d <= most; d++) {
        double s = 0; for (size_t i = (size_t)d; i < out.size(); i++) s += (double)in[i - d] * out[i];
        if (std::fabs(s) > top) { top = std::fabs(s); at = d; }
    }
    return at;
}
static int latencies(const std::string& path) {
    std::string src, err;
    JValue cat; if (!readFile(path, src) || !parseJson(src, cat, err)) { fprintf(stderr, "cannot read %s %s\n", path.c_str(), err.c_str()); return 2; }
    const double sr = 48000; const size_t N = 128 * 160;
    std::vector<float> in(N); uint32_t x = 2463534242u;
    for (auto& v : in) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; v = (float)((double)x / 4294967295.0 - .5) * .2f; }
    for (auto& d : cat["fx"].a) {
        const std::string type = d["type"].str();
        RenderContext ctx; ctx.sampleRate = sr; ctx.quantum = 128; ctx.bpm = 120;
        AppRandom rnd("latency"); ctx.appRandom = &rnd;
        // a new device: the dials' own values, then the preset it starts with (the first one when none is named)
        JValue p; p.t = JValue::Object;
        auto put = [&](const std::string& k, const JValue& v) { for (auto& kv : p.o) if (kv.first == k) { kv.second = v; return; } p.o.emplace_back(k, v); };
        for (auto& k : d["p"].a) if (k["s"].a.size() > 2) put(k["k"].str(), k["s"].a[2]);
        const JValue* first = nullptr;
        for (auto& q : d["presets"].a) if (!first || q["id"].str() == d["start"].str()) first = &q;
        if (first) for (auto& kv : (*first)["v"].o) put(kv.first, kv.second);
        Chain ch(ctx);
        if (!ch.add(type, p, err)) { printf("{\"type\":%s,\"skipped\":true}\n", jstr(type).c_str()); continue; }
        ctx.appRandom = nullptr;
        std::vector<float> L(N), R(N); std::vector<float> a(128), b(128);
        for (size_t at = 0; at < N; at += 128) {
            ctx.currentFrame = (double)at; std::copy(in.begin() + at, in.begin() + at + 128, a.begin()); b = a; bool mono = false;
            ch.process(a.data(), b.data(), 128, &mono);
            std::copy(a.begin(), a.end(), L.begin() + at); std::copy(b.begin(), b.end(), R.begin() + at);
        }
        const Processor& pr = ch.slot(0).dev->proc();
        printf("{\"type\":%s,\"name\":%s,\"declared\":%d,\"asSource\":%d,\"heard\":%d}\n", jstr(type).c_str(), jstr(d["name"].str()).c_str(),
               std::max(pr.lookAhead(), pr.addedLatency()), std::max(pr.lookAhead(), pr.maxAddedLatency()), heardLag(in, L, 4096));
    }
    return 0;
}

int main(int argc, char** argv) {
    registerCoreDevices();
    std::string cmd = argc > 1 ? argv[1] : "";
    if (cmd == "list") {
        printf("[");
        bool first = true;
        for (auto& kv : deviceRegistry()) { printf("%s%s", first ? "" : ",", jstr(kv.first).c_str()); first = false; }
        printf("]\n");
        return 0;
    }
    if (cmd == "latency" && argc >= 3) return latencies(argv[2]);
    if (cmd == "cases" && argc >= 5) {
        std::string src, err;
        if (!readFile(argv[2], src)) { fprintf(stderr, "cannot read %s\n", argv[2]); return 2; }
        JValue cj; if (!parseJson(src, cj, err)) { fprintf(stderr, "cases: %s\n", err.c_str()); return 2; }
        Wav in; if (!wavRead(argv[3], in, err)) { fprintf(stderr, "%s\n", err.c_str()); return 2; }
        const size_t N = in.frames();
        std::vector<float> iL(N), iR(N);
        for (size_t i = 0; i < N; i++) { iL[i] = in.data[i * in.ch]; iR[i] = in.data[i * in.ch + (in.ch > 1 ? 1 : 0)]; }
        const int block = argc >= 6 ? atoi(argv[5]) : kQuantum;
        int bad = 0;
        for (auto& c : cj["cases"].a) {
            RenderContext ctx; ctx.sampleRate = in.sr;
            ctx.quantum = (int)cj["quantum"].num(128);
            ctx.bpm = c["bpm"].num(cj["bpm"].num(120)); ctx.beat0 = cj["beat0"].num(0);
            for (auto& d : c["chain"].a) if (d["type"].str() == "side") { ctx.bpm = d["bpm"].num(ctx.bpm); ctx.beat0 = d["beat0"].num(ctx.beat0); }   // the song's tempo (task NB-N3g)
            Chain ch(ctx);
            bool ok = true;
            std::vector<std::unique_ptr<AppRandom>> rnds;   // the app's RND() as the reference seeded it for each device (task NB-N3i)
            for (auto& d : c["chain"].a) {
                ctx.appRandom = nullptr;
                if (d["seed"].t == JValue::String) { rnds.emplace_back(new AppRandom(d["seed"].str())); ctx.appRandom = rnds.back().get(); }
                if (!ch.add(d["type"].str(), d["p"], err)) { ok = false; break; }
            }
            ctx.appRandom = nullptr;
            const std::string name = c["name"].str();
            if (!ok) { printf("{\"name\":%s,\"ok\":false,\"error\":%s}\n", jstr(name).c_str(), jstr(err).c_str()); bad++; continue; }
            std::vector<float> oL, oR;
            auto t0 = std::chrono::steady_clock::now();
            renderChain(ch, iL, iR, oL, oR, block);
            double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
            const double blocks = (double)(N + kQuantum - 1) / kQuantum;  // time per 128 frames
            wavWrite(std::string(argv[4]) + "/" + name + ".wav", in.sr, oL, oR);
            printf("{\"name\":%s,\"ok\":true,\"usPerBlock\":%.4f,\"realtimeX\":%.1f}\n", jstr(name).c_str(), us / blocks,
                   (N / (double)in.sr) / (us / 1e6));
        }
        return bad ? 1 : 0;
    }
    fprintf(stderr, "usage: alrender list | alrender latency <catalog.json> | alrender cases <cases.json> <in.wav> <outdir>\n");
    return 2;
}
