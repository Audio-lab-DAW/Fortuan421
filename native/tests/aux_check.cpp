// task NB 0.84 (BH2 E3's 'NB needs': Black Hole's Hawking 'hout'): a device's SECOND OUTPUT, routed to another track.
// A test device ('nbauxtest', registered only in this check) passes its input through and adds half of it to its second
// output. Checks: the taker hears exactly what the same signal would give through a plain connection (bits), with a send
// level too; nobody taking it = no buffer; an unknown device id fails the load with a sentence; a loop through a second
// output is refused; a source track (with its own buffer) taking a second output hears both; the two-buffer split keeps a
// source and its taker on the same path (a live taker pulls its source live; the master taking one keeps it live); the
// silent frames a window runs again after a skip write nothing.
//   build/alauxcheck
#include "../engine/mix/scene_load.h"
#include "../common/wav.h"
#include <cmath>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>

using namespace al;
static int fails = 0, oks = 0;
static void ok(bool c, const char* what) { if (c) { oks++; printf("ok   %s\n", what); } else { fails++; printf("FAIL %s\n", what); } }

struct AuxTest : Processor {
    explicit AuxTest(RenderContext&) {}
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        float* aL = auxOutL(); float* aR = auxOutR();
        for (int i = 0; i < n; i++) { oL[i] = L[i]; oR[i] = R[i]; if (aL) { aL[i] += 0.5f * L[i]; aR[i] += 0.5f * R[i]; } }
        calls++;
    }
    void flushTiny() override {}
    int calls = 0;
};

static std::string dir;
static void wav(const std::string& name, float k, int frames, int silentFrom = -1) {
    Wav w; w.sr = 48000; w.ch = 2; w.data.resize((size_t)frames * 2);
    for (int i = 0; i < frames; i++) { const float x = (silentFrom >= 0 && i >= silentFrom) ? 0.f : k * (float)std::sin(i * 0.031) * (0.6f + 0.3f * (float)std::sin(i * 0.0007)); w.data[i * 2] = x; w.data[i * 2 + 1] = -0.7f * x; }
    wavWrite(dir + "/" + name, w);
}
static bool load(const std::string& json, BusGraph& g, std::string& err, size_t& frames) {
    const std::string p = dir + "/scene.json"; std::ofstream(p) << json;
    return loadScene(p, g, frames, {}, err);
}
static std::vector<float> run(BusGraph& g, size_t n, int node, std::vector<float>* aux = nullptr) {
    std::vector<float> out, oL(g.quantum), oR(g.quantum);
    for (size_t pos = 0; pos < n; pos += g.quantum) {
        g.renderQuantum(pos, oL.data(), oR.data());
        for (int i = 0; i < g.quantum; i++) out.push_back(g.nodes[node].oL[i]);
        if (aux && !g.nodes[0].aux.empty()) for (int i = 0; i < g.quantum; i++) aux->push_back(g.nodes[0].aux[0].L[i]);
    }
    return out;
}

int main() {
    registerCoreDevices();
    deviceRegistry()["nbauxtest"] = [](RenderContext& c) { return std::unique_ptr<Processor>(new AuxTest(c)); };
    // 14 Dec 2026: mkdtemp does not exist on Windows (the build there stopped on it); a folder of our own under the system's temp folder
    {
        namespace fs = std::filesystem;
        const fs::path d = fs::temp_directory_path() / ("alaux" + std::to_string((unsigned long long)std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::create_directories(d); dir = d.generic_string();
    }
    const int N = 48000;
    wav("a.wav", 1.f, N); wav("half.wav", 0.5f, N); wav("b.wav", 0.3f, N);
    const std::string head = "{\"sr\":48000,\"quantum\":128,\"frames\":48000,\"nodes\":[";
    std::string err; size_t fr = 0;

    // 1. a return takes A's device's second output; the same return fed by a track playing exactly half of A, plainly
    {
        BusGraph g; const bool ld = load(head + "{\"id\":\"A\",\"in\":\"a.wav\",\"fx\":[{\"type\":\"nbauxtest\",\"id\":\"77\",\"p\":{}}]},"
            "{\"id\":\"R\",\"kind\":\"return\",\"vol\":0.8,\"pan\":0.3}],\"inputs\":{\"R\":[{\"from\":\"A\",\"dev\":\"77\"}],\"@master\":[{\"from\":\"A\"},{\"from\":\"R\"}]}}", g, err, fr);
        ok(ld, "a scene whose return takes a device's second output loads"); if (!ld) printf("     %s\n", err.c_str());
        BusGraph h; const bool lh = load(head + "{\"id\":\"H\",\"in\":\"half.wav\"},{\"id\":\"R\",\"kind\":\"return\",\"vol\":0.8,\"pan\":0.3}],"
            "\"inputs\":{\"R\":[{\"from\":\"H\"}],\"@master\":[{\"from\":\"H\"},{\"from\":\"R\"}]}}", h, err, fr);
        ok(lh, "the reference scene loads");
        if (ld && lh) {
            std::vector<float> ax; const auto a = run(g, N, 1, &ax); const auto b = run(h, N, 1);
            bool same = a.size() == b.size(); double e = 0; for (size_t i = 0; same && i < a.size(); i++) { if (a[i] != b[i]) same = false; e += (double)a[i] * a[i]; }
            ok(same && e > 1, "the taker hears the second output bit for bit as a plain connection of the same signal");
            ok(g.nodes[0].aux.size() == 1 && ax.size() == (size_t)N, "one second-output buffer, on the source track");
            bool pass = true; std::vector<float> aL(g.quantum), aR(g.quantum);
            ok(g.nodes[0].chain->slot(0).dev->proc().auxL != nullptr, "the device was handed its second output");
            (void)pass; (void)aL; (void)aR;
        }
    }
    // 2. a send level on the connection
    {
        BusGraph g, h;
        const bool ld = load(head + "{\"id\":\"A\",\"in\":\"a.wav\",\"fx\":[{\"type\":\"nbauxtest\",\"id\":\"x9\",\"p\":{}}]},{\"id\":\"R\",\"kind\":\"return\"}],"
            "\"inputs\":{\"R\":[{\"from\":\"A\",\"dev\":\"x9\",\"send\":0.25}],\"@master\":[{\"from\":\"R\"}]}}", g, err, fr);
        const bool lh = load(head + "{\"id\":\"H\",\"in\":\"half.wav\"},{\"id\":\"R\",\"kind\":\"return\"}],\"inputs\":{\"R\":[{\"from\":\"H\",\"send\":0.25}],\"@master\":[{\"from\":\"R\"}]}}", h, err, fr);
        bool same = ld && lh;
        if (same) { const auto a = run(g, 9600, 1), b = run(h, 9600, 1); for (size_t i = 0; i < a.size(); i++) if (a[i] != b[i]) { same = false; break; } }
        ok(same, "a send level on a second output works as on a plain send (bits)");
    }
    // 3. nobody takes it: no buffer, the device writes nothing
    {
        BusGraph g; const bool ld = load(head + "{\"id\":\"A\",\"in\":\"a.wav\",\"fx\":[{\"type\":\"nbauxtest\",\"id\":\"77\",\"p\":{}}]}],\"inputs\":{\"@master\":[{\"from\":\"A\"}]}}", g, err, fr);
        if (ld) run(g, 1280, 0);
        ok(ld && g.nodes[0].aux.empty() && g.nodes[0].chain->slot(0).dev->proc().auxL == nullptr && !g.auxAny, "nobody takes it: no buffer and a null pointer");
    }
    // 4. an unknown device id fails the load with a sentence; 5. a loop through a second output is refused
    {
        BusGraph g; const bool ld = load(head + "{\"id\":\"A\",\"in\":\"a.wav\",\"fx\":[{\"type\":\"nbauxtest\",\"id\":\"77\",\"p\":{}}]},{\"id\":\"R\",\"kind\":\"return\"}],"
            "\"inputs\":{\"R\":[{\"from\":\"A\",\"dev\":\"78\"}],\"@master\":[{\"from\":\"R\"}]}}", g, err, fr);
        ok(!ld && err.find("unknown device 78") != std::string::npos, "an unknown device id: the load fails and says so"); printf("     %s\n", err.c_str());
        BusGraph h; const bool lh = load(head + "{\"id\":\"G\",\"kind\":\"group\",\"fx\":[{\"type\":\"nbauxtest\",\"id\":\"5\",\"p\":{}}]},{\"id\":\"R\",\"kind\":\"return\"}],"
            "\"inputs\":{\"R\":[{\"from\":\"G\",\"dev\":\"5\"}],\"G\":[{\"from\":\"R\"}],\"@master\":[{\"from\":\"G\"}]}}", h, err, fr);
        ok(!lh && err.find("loop") != std::string::npos, "a loop through a second output is refused"); printf("     %s\n", err.c_str());
    }
    // 6. a source track (its own buffer) taking a second output hears both
    {
        BusGraph g, h, k;
        const bool ld = load(head + "{\"id\":\"A\",\"in\":\"a.wav\",\"fx\":[{\"type\":\"nbauxtest\",\"id\":\"77\",\"p\":{}}]},{\"id\":\"B\",\"in\":\"b.wav\"}],"
            "\"inputs\":{\"B\":[{\"from\":\"A\",\"dev\":\"77\"}],\"@master\":[{\"from\":\"A\"},{\"from\":\"B\"}]}}", g, err, fr);
        const bool lh = load(head + "{\"id\":\"B\",\"in\":\"b.wav\"}],\"inputs\":{\"@master\":[{\"from\":\"B\"}]}}", h, err, fr);
        const bool lk = load(head + "{\"id\":\"H\",\"in\":\"half.wav\"}],\"inputs\":{\"@master\":[{\"from\":\"H\"}]}}", k, err, fr);
        bool good = ld && lh && lk; double worst = 0;
        if (good) { const auto a = run(g, 9600, 1), b = run(h, 9600, 0), c = run(k, 9600, 0); for (size_t i = 0; i < a.size(); i++) worst = std::max(worst, (double)std::fabs(a[i] - (b[i] + c[i]))); }
        ok(good && worst < 1e-6, "a track with its own source hears its source plus the second output it takes");
    }
    // 7. two buffers: the taker live pulls its source live; the source live makes the taker live; the master keeps a source live
    {
        BusGraph g; const bool ld = load(head + "{\"id\":\"A\",\"in\":\"a.wav\",\"fx\":[{\"type\":\"nbauxtest\",\"id\":\"77\",\"p\":{}}]},{\"id\":\"C\",\"in\":\"b.wav\"},{\"id\":\"R\",\"kind\":\"return\"}],"
            "\"inputs\":{\"R\":[{\"from\":\"A\",\"dev\":\"77\"},{\"from\":\"C\"}],\"@master\":[{\"from\":\"A\"},{\"from\":\"R\"},{\"from\":\"C\"}]}}", g, err, fr);
        if (ld) {
            uint8_t want[3] = {0, 0, 0}, live[3] = {9, 9, 9};
            g.liveClosure(want, live); ok(!live[0] && !live[1] && !live[2], "nothing wanted: nothing live");
            want[1] = 1; g.liveClosure(want, live); ok(live[1] && live[2] && live[0], "a live track feeding the taker makes the taker live, and the taker pulls the second output's source live");
            want[1] = 0; want[0] = 1; g.liveClosure(want, live); ok(live[0] && live[2] && !live[1], "the source live: its taker live, the other track not");
        } else ok(false, "two-buffer scene loads");
        BusGraph m; const bool lm = load(head + "{\"id\":\"A\",\"in\":\"a.wav\",\"fx\":[{\"type\":\"nbauxtest\",\"id\":\"77\",\"p\":{}}]},{\"id\":\"C\",\"in\":\"b.wav\"}],"
            "\"inputs\":{\"@master\":[{\"from\":\"A\",\"dev\":\"77\"},{\"from\":\"C\"}]}}", m, err, fr);
        if (lm) { uint8_t want[2] = {0, 0}, live[2] = {0, 0}; m.liveClosure(want, live); ok(live[0] && !live[1], "the master taking a second output keeps its source on the live path"); }
        else ok(false, "master scene loads");
    }
    // 8. a window that starts silent and gets sound later, called in 32-frame pieces (the device's own buffer): the held-back
    // silent frames run again but write no second output, so it stays exactly half the input
    {
        RenderContext ctx; ctx.sampleRate = 48000; ctx.quantum = 128;
        WorkletShell sh(std::unique_ptr<Processor>(new AuxTest(ctx)), ctx);
        const int M = 48000 * 6; std::vector<float> in((size_t)M, 0.f);
        for (int i = 48000 * 5 + 50; i < M; i++) in[i] = 0.4f * (float)std::sin(i * 0.05);
        std::vector<float> aL(128), aR(128), oL(32), oR(32); double worst = 0;
        for (int pos = 0; pos < M; pos += 128) {
            std::fill(aL.begin(), aL.end(), 0.f); std::fill(aR.begin(), aR.end(), 0.f);
            for (int k = 0; k < 128; k += 32) {
                ctx.currentFrame = pos + k; sh.proc().auxL = aL.data() + k; sh.proc().auxR = aR.data() + k;   // the bus graph's quantum is the call here
                sh.process(in.data() + pos + k, in.data() + pos + k, oL.data(), oR.data(), 32);
            }
            for (int i = 0; i < 128; i++) worst = std::max(worst, (double)std::fabs(aL[i] - 0.5f * in[pos + i]));
        }
        printf("     catch-up frames run again: %ld, largest difference: %g\n", sh.catchUpFrames(), worst);
        ok(sh.catchUpFrames() > 0 && worst < 1e-7, "after a skip the second output is exactly half the input (frames run again write nothing)");
    }
    printf("%s aux_check %d/%d\n", fails ? "FAIL" : "PASS", oks, oks + fails);
    return fails ? 1 : 0;
}
