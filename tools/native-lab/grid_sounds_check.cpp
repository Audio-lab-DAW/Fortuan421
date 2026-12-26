// Rosetta's sound engines as modules of the Grid: each sounds, stands beside a saw in loudness, gives the same bits at every block size,
// follows its cables and dials without a jump, and a patch without them is not touched by the song's key.
// Build: g++ -O2 -std=c++20 tools/native-lab/grid_sounds_check.cpp native/instruments/grid.cpp -o /tmp/grid_sounds_check
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "../../native/instruments/instrument.h"
using namespace al::inst; using al::JValue; using al::parseJson;
static int fails = 0;
static void check(bool ok, const std::string& w) { if (!ok) fails++; std::printf("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); }
static std::unique_ptr<Instrument> make(const std::string& type, const std::string& p, bool lfo = false, double sr = 48000) {
    JValue o; std::string e;
    parseJson(R"({"g":{"mods":[{"id":"a","type":")" + type + R"(","p":{)" + p + R"(}},{"id":"l","type":"lfo","p":{"rate":3}},{"id":"t","type":"atten","p":{"amt":0.4}},{"id":"o","type":"out","p":{"lvl":0.6}}],"cables":[{"a":"a","ao":0,"b":"o","bi":0},{"a":"l","ao":0,"b":"t","bi":0})" + std::string(lfo ? R"(,{"a":"t","ao":0,"b":"a","bi":0},{"a":"t","ao":0,"b":"a","bi":1})" : "") + "]}}", o, e);
    auto I = makeInstrument("grid"); I->setJson(o); I->prepare(sr); I->setTempo(120); I->setJson(o); I->set("gain", .6); return I;
}
static std::vector<float> play(Instrument& I, std::vector<int> keys, int n, int block, const std::function<void(int)>& at = {}) {
    std::vector<float> L((size_t)n), R((size_t)n); for (int k : keys) I.noteOn(0, k, .8);
    for (int i = 0; i < n; i += block) { if (at) at(i); I.process(&L[(size_t)i], &R[(size_t)i], std::min(block, n - i)); } return L;
}
static double rms(const std::vector<float>& x, size_t from = 4800) { double e = 0; for (size_t i = from; i < x.size(); i++) e += x[i] * x[i]; return 10 * std::log10(e / (double)(x.size() - from) + 1e-12); }
int main() {
    const char* T[] = {"swarm", "bend", "arcade", "endless", "kick", "dust", "modem", "rain", "chord", "reed", "papel"};
    auto saw = [&](int k) { auto I = make("osc", R"("wave":"sawtooth")"); return rms(play(*I, {k}, 48000, 256)); };
    const double ref = (saw(45) + saw(57) + saw(69)) / 3;
    for (const char* t : T) {
        double v[3], pk = 0; int j = 0; for (int k : {45, 57, 69}) { auto I = make(t, ""); auto x = play(*I, {k}, 48000, 256); v[j++] = rms(x) - ref; for (float q : x) pk = std::max(pk, (double)std::fabs(q)); }
        auto a = make(t, "", true), b = make(t, "", true); const bool same = play(*a, {45, 57}, 24000, 512) == play(*b, {45, 57}, 24000, 37);
        auto c = make(t, ""); const auto t0 = std::chrono::steady_clock::now(); play(*c, {45, 52, 57, 60}, 96000, 256); const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 2;
        char w[200]; std::snprintf(w, sizeof w, "%-8s against a saw %+5.1f %+5.1f %+5.1f dB, peak %.2f, four keys %.1f ms a second", t, v[0], v[1], v[2], pk, ms);
        const double m = (v[0] + v[1] + v[2]) / 3; check(m > -4 && m < 3 && pk < 1.2, w); check(same, std::string(t) + ": the same bits at every block size");
        auto d = make(t, ""), e = make(t, ""); d->set("kp", 0xAB5); const bool moved = play(*d, {58}, 24000, 256) != play(*e, {58}, 24000, 256); std::printf("     %s the key %s it\n", t, moved ? "moves" : "leaves");
        if (!std::strcmp(t, "swarm")) { auto s1 = make(t, R"("y":80)"), s2 = make(t, R"("y":80)"); s1->set("kp", 0xAB5); check(play(*s1, {58}, 24000, 256) != play(*s2, {58}, 24000, 256), "swarm spread over the key follows it"); }
        auto f = make(t, ""), g = make(t, ""); check(play(*f, {57}, 24000, 256, [&](int i) { if (i >= 12000 && i < 12256) { f->set("g0_x", 80); f->set("g0_y", 90); } }) != play(*g, {57}, 24000, 256), std::string(t) + ": its dials do something");
        for (double sr : {44100., 96000.}) { auto h = make(t, "", false, sr); const double q = rms(play(*h, {57}, (int)sr, 256)); check(std::fabs(q - ref - v[1]) < 1.5, std::string(t) + ": as loud at another rate, " + std::to_string(q - ref - v[1])); }
    }
    auto a = make("super", ""), b = make("super", ""); a->set("kp", 0xAB5); check(play(*a, {57}, 24000, 256) == play(*b, {57}, 24000, 256), "a patch without them: the key changes no bit");
    std::printf("%d failed\n", fails); return fails != 0;
}
