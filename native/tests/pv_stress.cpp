// for: task VE3
// The parameter table (engine/core/param_table.h, task VE3 of the value engine) alone, as the engine uses it.
//
// Part 1, threads: one writer posts values for H handles on N nodes while TWO reader threads take them, each only the nodes it
// owns; the nodes change owner all the time (the owner itself hands a node over after its scan, as the engine's two audio
// threads do at the playback queue's frontier). Built with -fsanitize=thread in CI, so a race on the mailbox or on the
// owner's fields is reported. Checked in every build: a value taken is one that was posted (base and raw of one post, never
// half of each), a handle's values arrive in order, and after the writer stops every handle ends on its last posted value.
//
// Part 2, the device side: Processor::setNum(idx, v) does what set({key: v}) does (the Filter, bit for bit); a chain block run
// in pieces with nothing changing gives the same bits as one call; a ramp gives the device four steps inside the block, the
// key input's position and the block's frame follow the pieces, and the number ends exactly on its goal.
//   pv_stress [seconds]      prints one line per check, exit code 0 when every check held
#include "../engine/core/param_table.h"
#include "../engine/core/graph.h"
#include "../engine/core/dev_filt.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <random>
#include <thread>

using namespace al;
static int fails = 0, total = 0;
static void check(const std::string& name, bool ok, double v) { total++; if (!ok) fails++; printf("%s %-78s %.9g\n", ok ? "ok  " : "FAIL", name.c_str(), v); fflush(stdout); }

static void threads(double seconds) {
    const int N = 24, H = 600;
    ParamTable T(H, N);
    for (int h = 0; h < H; h++) { T.e[h].node = h % 25 == 24 ? -2 : h % N; T.e[h].kind = ParamTable::VOL; }
    T.e[7].kind = ParamTable::NONE;   // a handle that did not resolve
    for (int h = 0; h < H; h += 3) { T.e[h].map.resize(65); for (int i = 0; i < 65; i++) T.e[h].map[(size_t)i] = i * 2.0; }   // these are posted without a raw value
    T.index();
    std::atomic<int> owner[N + 1]; for (int i = 0; i <= N; i++) owner[i].store(i & 1);
    std::atomic<bool> stop{false}, done{false};
    std::vector<uint32_t> lastPost((size_t)H, 0), lastGot((size_t)H, 0);
    std::atomic<uint64_t> posted{0}, taken{0}, torn{0}, backwards{0}, wrongOwner{0}, handovers{0};
    auto reader = [&](int me) {
        std::mt19937 rng(77u + (unsigned)me); int idle = 0;
        while (true) {
            const bool last = done.load();
            for (int s : T.used) {
                if (owner[s].load(std::memory_order_acquire) != me) continue;
                taken += (uint64_t)T.take(s, [&](ParamTable::Ent& x, double v, float b) {
                    const int h = (int)(&x - T.e.get());
                    const uint32_t q = (uint32_t)std::lround((double)b * 4096.0);            // base carries the post's number (mod 4096)
                    const double want = x.map.empty() ? (double)q * 3.0 : (double)b * 128.0;   // raw of the same post, or the map at base
                    if (std::fabs(v - want) > 1e-6) torn++;
                    if (T.slotOf(x) != s) wrongOwner++;
                    const uint32_t prev = lastGot[(size_t)h];                                   // owner only: travels with the node
                    if (((q - prev) & 4095u) > 2048u) backwards++;
                    lastGot[(size_t)h] = q; x.out.store(b);
                });
                if (!last && (rng() & 31u) == 0) { owner[s].store(1 - me, std::memory_order_release); handovers++; }   // the node goes to the other thread
            }
            if (last && ++idle > 3) break;
            std::this_thread::yield();
        }
    };
    std::thread r0(reader, 0), r1(reader, 1);
    std::thread w([&] {
        std::mt19937 rng(5); uint32_t k = 0;
        while (!stop.load()) {
            for (int i = 0; i < 64; i++) {
                const int h = (int)(rng() % (unsigned)H); k = (k + 1) & 4095u; if (!k) k = 1;
                const uint32_t q = (lastPost[(size_t)h] + 1 + (rng() & 7u)) & 4095u;
                const bool viaMap = h % 3 == 0;
                if (T.post(h, (float)q / 4096.f, viaMap ? 0.0 : (double)q * 3.0, !viaMap)) { lastPost[(size_t)h] = q; posted++; }
                if ((rng() & 255u) == 0) T.setHold(h, (rng() & 1u) != 0);
            }
            std::this_thread::sleep_for(std::chrono::microseconds(50 + (rng() & 255u)));
        }
    });
    std::this_thread::sleep_for(std::chrono::milliseconds((int)(seconds * 1000)));
    stop = true; w.join();
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    done = true; r0.join(); r1.join();
    int notLast = 0; for (int h = 0; h < H; h++) if (h != 7 && lastGot[(size_t)h] != lastPost[(size_t)h]) notLast++;
    check("table: values were posted and taken under two reader threads", posted.load() > 1000 && taken.load() > 100, (double)taken.load());
    check("table: nodes changed owner while values travelled", handovers.load() > 100, (double)handovers.load());
    check("table: a value taken is one whole post (base and raw never mixed)", torn.load() == 0, (double)torn.load());
    check("table: a handle's values arrive in order", backwards.load() == 0, (double)backwards.load());
    check("table: a thread takes only its own nodes' handles", wrongOwner.load() == 0, (double)wrongOwner.load());
    check("table: every handle ends on its last posted value", notLast == 0, notLast);
    check("table: an unresolved handle takes no value", !T.post(7, .5f, 1, true) && !T.post(H, .5f, 1, true) && !T.post(-1, .5f, 1, true), 0);
}

static JValue jv(const std::string& s) { JValue v; std::string e; if (!parseJson(s, v, e)) { fprintf(stderr, "bad json %s\n", s.c_str()); exit(2); } return v; }
static JValue one(const std::string& k, double v) { JValue o; o.t = JValue::Object; JValue n; n.t = JValue::Number; n.n = v; o.o.push_back({k, n}); return o; }
// a device with no smoothing: its gain is the number "g" as it stands at each call; it writes down what it was called with
struct Step : Processor {
    RenderContext& c; std::vector<double> g, frame; std::vector<int> len, kpos; int sets = 0;
    explicit Step(RenderContext& cx) : c(cx) {}
    void set(const JValue& np) override { Processor::set(np); sets++; }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        const double gg = p.num("g"); g.push_back(gg); len.push_back(n); kpos.push_back(keyPos); frame.push_back(winStart + winOff);
        for (int i = 0; i < n; i++) { oL[i] = (float)(L[i] * gg); oR[i] = (float)(R[i] * gg); }
    }
    void flushTiny() override {}
    bool runsOnSilence() const override { return true; }
};
static void device() {
    const int Q = 128, B = 400; const std::string init = "{\"freq\":900,\"res\":40,\"drive\":20,\"mix\":100,\"out\":0,\"type\":\"lp\"}";
    std::vector<float> in((size_t)Q * B); { std::mt19937 r(3); for (auto& x : in) x = (float)((int)(r() & 0xffff) - 32768) / 65536.f; }
    auto render = [&](int mode) {   // 0: set({key: v}); 1: setNum; 2: setNum, and every block in pieces with nothing changing
        RenderContext c; c.sampleRate = 48000; c.quantum = Q; Chain ch(c);
        std::unique_ptr<Processor> pr(new flt::Filter2(c)); pr->init(jv(init)); ch.addMade("filt2", jv(init), std::move(pr));
        Processor& P = ch.slot(0).dev->proc(); const int fi = P.numIdx("freq"), ri = P.numIdx("res");
        std::vector<float> L(in), R(in);
        for (int b = 0; b < B; b++) {
            if (b % 7 == 3) { const double f = 300 + 37.0 * b, q = 10 + (b % 50);
                if (mode == 0) { P.set(one("freq", f)); P.set(one("res", q)); } else { P.setNum(fi, f); P.setNum(ri, q); } }
            if (mode == 2) ch.slot(0).rampAdd(fi, P.numGet(fi), P.numGet(fi));
            c.currentFrame = (double)b * Q;
            ch.process(&L[(size_t)b * Q], &R[(size_t)b * Q], Q);
        }
        L.insert(L.end(), R.begin(), R.end()); return L;
    };
    const auto a = render(0), b = render(1), c2 = render(2);
    double e = 0; for (float x : a) e += (double)x * x;
    check("device: the Filter makes sound in the check", e > 1, e);
    check("device: setNum(idx, v) = set({key: v}), bit for bit (the Filter, 57 knob moves)", a == b, 0);
    check("device: a block run in four pieces with nothing changing = one call, bit for bit", b == c2, 0);

    RenderContext c; c.sampleRate = 48000; c.quantum = Q; Chain ch(c);
    Step* st = new Step(c); { std::unique_ptr<Processor> pr(st); pr->init(jv("{\"g\":0.2,\"x\":1}")); ch.addMade("step", jv("{}"), std::move(pr)); }
    const int gi = st->numIdx("g");
    std::vector<float> L((size_t)Q, 1.f), R((size_t)Q, 1.f), key((size_t)Q, 0.f);
    st->keyL = key.data(); st->keyR = key.data();
    c.currentFrame = 0; ch.process(L.data(), R.data(), Q);
    const bool plain = st->g.size() == 1 && st->len[0] == Q && st->g[0] == 0.2;
    std::fill(L.begin(), L.end(), 1.f); std::fill(R.begin(), R.end(), 1.f);
    const bool added = ch.slot(0).rampAdd(gi, st->numGet(gi), 1.0);
    ch.slot(0).rampAdd(gi, 0.9, 0.6);   // a newer goal while it waits: only the goal moves
    c.currentFrame = Q; ch.process(L.data(), R.data(), Q);
    bool steps = added && st->g.size() == 5;
    for (int j = 0; steps && j < 4; j++) steps = st->len[(size_t)j + 1] == 32 && std::fabs(st->g[(size_t)j + 1] - (0.2 + 0.4 * (j + 1) / 4.0)) < 1e-12 && st->kpos[(size_t)j + 1] == 32 * j && st->frame[(size_t)j + 1] == Q + 32.0 * j;
    check("device: without a ramp the block is one call", plain, (double)st->g.size());
    check("device: a ramp = four pieces of 32 frames, the number a quarter further before each, key position and frame follow", steps, (double)st->g.size());
    check("device: the number ends exactly on its goal, the ramp is used up", st->numGet(gi) == 0.6 && ch.slot(0).rampN == 0 && L[0] == (float)(0.2 + 0.1) && L[127] == 0.6f, st->numGet(gi));
    c.currentFrame = 2 * Q; ch.process(L.data(), R.data(), Q);
    check("device: the next block is one call again", st->g.size() == 6 && st->len[5] == Q && st->frame[5] == 2.0 * Q && ch.slot(0).dev->callOff == 0, (double)st->g.size());
    ch.slot(0).on = false; ch.slot(0).rampAdd(gi, 0.6, 0.25); ch.process(L.data(), R.data(), Q);
    check("device: a device that is off takes a waiting number at once", st->numGet(gi) == 0.25 && ch.slot(0).rampN == 0 && st->g.size() == 6, st->numGet(gi));
    const int before = st->sets; st->setNum(gi, 0.5);
    check("device: setNum tells the device through its own set(), once", st->sets == before + 1 && st->pv > 0, st->sets - before);
    bool full = true; ChainSlot& s = ch.slot(0); s.rampN = 0;
    for (int i = 0; i < ChainSlot::kRamps; i++) full = full && s.rampAdd(i + 10, 0, 1);
    check("device: more ramps than a slot holds are refused (the value then steps), a non-finite one too", full && !s.rampAdd(99, 0, 1) && !ChainSlot().rampAdd(0, NAN, 1), s.rampN);
    s.rampN = 0;
}

int main(int argc, char** argv) {
    const double secs = argc > 1 ? atof(argv[1]) : 3;
    threads(secs > 0 ? secs : 3);
    device();
    printf("{\"check\":\"pv_stress\",\"passed\":%d,\"of\":%d}\n", total - fails, total);
    return fails ? 1 : 0;
}
