// Sleep (Instrument::restsExact): every instrument, with its own settings and with knobs at random, plays a note, is silent
// for 9 s and plays another one. With and without sleep every sample must be the same (below 1e-30 a tail's last denormals).
// ./rest_check [instrument] ; prints one line each, exit 1 when one differs.
#include "../instrument.h"
#include <chrono>
#include <cstdio>
#include <random>
using namespace al::inst;
struct Run { std::vector<float> o; double idle = 0; bool slept = false; };
static Run run(const std::string& name, int seed, bool rest) {
    Instrument::restOn() = rest;
    auto I = makeInstrument(name); I->prepare(48000); Run r;
    std::mt19937 g((unsigned)seed * 7919u);
    if (seed) for (auto& p : I->params()) { const double u = (g() % 1000) / 999.0; if (g() % 3 == 0) I->set(p.key, p.min + (p.max - p.min) * u); }
    al::JValue none; I->setJson(none);
    const int Q = 128; const long at2 = 48000L * 10 / Q * Q; float L[Q], R[Q]; int n = 0;
    struct N { long on, off; int p; } notes[] = {{100, 12100, 48}, {at2 + 37, at2 + 12037, 55}};
    for (long pos = 0; pos < at2 + 48000; pos += Q) {
        for (auto& x : notes) {
            if (x.on >= pos && x.on < pos + Q) I->noteOn((int)(x.on - pos), x.p, .8, x.off - x.on);
            if (x.off >= pos && x.off < pos + Q) I->noteOff((int)(x.off - pos), x.p);
        }
        if (pos / Q == at2 / Q - 40 && seed == 8) I->ctl(2, 0, .5);   // a bend that arrives while it sleeps
        I->songPos(pos, 0);
        const auto t = std::chrono::steady_clock::now(); I->process(L, R, Q);
        if (pos > at2 - 48000 && pos < at2) { r.idle += std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t).count(); n++; if (I->asleep()) r.slept = true; }
        r.o.insert(r.o.end(), L, L + Q); r.o.insert(r.o.end(), R, R + Q);
    }
    r.idle /= n; return r;
}
int main(int c, char** v) {
    int bad = 0;
    for (auto& kv : instrumentRegistry()) {
        if (c > 1 && kv.first != v[1]) continue;
        int slept = 0, same = 0; double before = 0, after = 0, worst = 0;
        for (int seed = 0; seed <= 8; seed++) {
            const Run a = run(kv.first, seed, false), b = run(kv.first, seed, true); double w = 0;
            for (size_t i = 0; i < a.o.size(); i++) w = std::max(w, (double)std::fabs(a.o[i] - b.o[i]));
            slept += b.slept; same += w < 1e-30; worst = std::max(worst, w); before += a.idle / 9; after += b.idle / 9;
        }
        if (same != 9) bad++;
        std::printf("%s %-8s slept in %d of 9, silent it cost %6.0f ns, now %5.0f ns%s\n", same == 9 ? "ok  " : "FAIL", kv.first.c_str(), slept, before, after, same == 9 ? "" : (", differs by " + std::to_string(worst)).c_str());
    }
    std::printf("%s\n", bad ? "FAIL" : "PASS"); return bad ? 1 : 0;
}
