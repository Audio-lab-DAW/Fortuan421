// Electrum (etrum.cpp): two instruments in one, and the four ways of Melt between them.
// ./etrum_check ; prints one line each, exit 1 when something is wrong.
#include "../instrument.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
using namespace al::inst; using al::JValue; using al::parseJson;
static int fails = 0;
static void check(bool ok, const std::string& w) { if (!ok) fails++; std::printf("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); }
struct N { int on, off, k; double v; };
using Wave = std::vector<float>;
static std::unique_ptr<Instrument> make(const std::string& json, const char* type = "etrum") { JValue o; std::string e; if (!parseJson(json, o, e)) std::printf("json: %s\n", e.c_str()); auto I = makeInstrument(type); I->prepare(48000); I->setTempo(120); I->setJson(o); return I; }
static Wave play(Instrument& I, const std::vector<N>& notes, int n, int block = 256, const std::function<void(int)>& at = {}) {
    Wave L((size_t)n), R((size_t)n);
    for (int p = 0; p < n; p += block) {
        const int m = std::min(block, n - p); if (at) at(p);
        for (const N& q : notes) { if (q.on >= p && q.on < p + m) I.noteOn(q.on - p, q.k, q.v, q.off - q.on); if (q.off >= p && q.off < p + m) I.noteOff(q.off - p, q.k); }
        I.songPos(p, 0); I.songBeat(p / 24000.0, 1 / 24000.0, true); I.process(&L[(size_t)p], &R[(size_t)p], m);
    }
    return L;
}
static double level(const Wave& x, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; i++) e += x[i] * x[i]; return 10 * std::log10(e / (double)(b - a) + 1e-14); }
static double apart(const Wave& a, const Wave& b) { double w = 0; for (size_t i = 0; i < a.size(); i++) w = std::max(w, (double)std::fabs(a[i] - b[i])); return w; }
static double low(const Wave& x, double hz) { double z = 0, y = 0, e = 0, t = 1e-20; const double c = 1 - std::exp(-6.283 * hz / 48000); for (float v : x) { z += (v - z) * c; y += (z - y) * c; e += y * y; t += v * v; } return e / t; }
int main() {
    const std::string A = R"("a":{"preset":"analog"})", B = R"("b":{"preset":"plant"})";
    const std::vector<N> chord = {{100, 40000, 48, .8}, {100, 40000, 55, .7}, {24000, 60000, 60, .9}};
    auto one = [&](double melt, const std::string& more = "") { return make("{" + A + "," + B + ",\"melt\":" + std::to_string(melt) + more + "}"); };
    { auto a = make("{}", "analog"), b = make("{}", "plant"), e = one(0), f = one(100); const Wave x = play(*a, chord, 72000), y = play(*b, chord, 72000);
      check(apart(play(*e, chord, 72000), x) < 1e-5, "Melt at 0 is the instrument in A, as on a track of its own"); check(apart(play(*f, chord, 72000), y) < 1e-5, "Melt at 100 is the one in B"); }
    for (const char* way : {"fade", "split", "start", "open"}) {
        const std::string w = std::string(",\"way\":\"") + way + "\",\"hard\":40,\"long\":60"; auto a = one(45, w), b = one(45, w);
        const Wave x = play(*a, chord, 72000, 256), y = play(*b, chord, 72000, 37); check(apart(x, y) == 0, std::string(way) + ": the same bits at every block size"); check(level(x, 5000, 40000) > -60, std::string(way) + ": it sounds, " + std::to_string(level(x, 5000, 40000)) + " dB");
    }
    { const std::string w = ",\"way\":\"start\"";                       // 50: B takes over after .28 s
      auto a = make("{}", "analog"), e = one(50, w), g = one(50, w); const std::vector<N> tick = {{0, 9000, 48, .8}}, hold = {{0, 60000, 48, .8}};
      check(apart(play(*e, tick, 48000), play(*a, tick, 48000)) < 1e-5, "start: a short key plays A alone");
      auto b = make("{}", "plant"); const Wave x = play(*g, hold, 60000), late = play(*b, {{13576, 60000, 48, .8}}, 60000); Wave tx(x.end() - 14000, x.end()), tl(late.end() - 14000, late.end());
      check(apart(tx, tl) < 2e-3, "start: a held one ends as B alone"); }
    { auto lo = one(60, ",\"way\":\"split\""), al = one(0), bl = one(100);
      auto s0 = one(2, ",\"way\":\"split\""), s1 = one(98, ",\"way\":\"split\""); check(level(play(*s0, chord, 48000), 5000, 40000) > level(play(*al, chord, 48000), 5000, 40000) - 3 && level(play(*s1, chord, 48000), 5000, 40000) > level(play(*bl, chord, 48000), 5000, 40000) - 3, "split: whole at both ends");
      auto same = make(R"({"a":{"preset":"plant"},"b":{"preset":"analog"},"way":"split","melt":65,"blev":-36})"), full = make("{}", "plant"); check(low(play(*same, chord, 48000), 300) > low(play(*full, chord, 48000), 300) * 1.02, "split: A keeps its low tones"); }
    { auto e = make(R"({"a":{"preset":"kick"},"b":{"preset":"plant"},"way":"open","melt":95})"); const Wave x = play(*e, {{0, 90000, 48, .9}}, 96000); check(level(x, 0, 6000) > level(x, 80000, 90000) + 25, "open: B closes when A is over"); }
    {   // nothing jumps when Melt or the way is moved under a held chord
        auto rough = [](const Wave& x, int a, int b) { double w = 0; for (int i = a; i < b; i++) w = std::max(w, (double)std::fabs(x[(size_t)i] - 3 * x[(size_t)i - 1] + 3 * x[(size_t)i - 2] - x[(size_t)i - 3])); return w; };
        const char* W[] = {"split", "open", "fade", "start", "fade"}; auto e = make(R"({"a":{"preset":"plant"},"b":{"preset":"plant"},"melt":30})"), f = make(R"({"a":{"preset":"plant"},"b":{"preset":"plant"},"melt":30})"); const std::vector<N> h = {{0, 96000, 48, .8}};
        const Wave still = play(*f, h, 96000), x = play(*e, h, 96000, 256, [&](int p) { if (p >= 24064 && p % 12288 == 0) e->setText("way", W[p / 12288 % 5]); if (p >= 24064) e->set("melt", 50 + 50 * std::sin(p / 9000.0)); });
        check(rough(x, 24000, 90000) < 2.5 * rough(still, 24000, 90000) + 1e-4, "no click while Melt and the way are moved: " + std::to_string(rough(x, 24000, 90000)) + " against " + std::to_string(rough(still, 24000, 90000))); }
    { auto e = make(R"({"a":{"preset":"analog"},"b":{"preset":"plant"},"melt":0,"am":[{"k":"cutoff","lo":60,"hi":12000,"log":1}],"a.cutoff":500})"); e->set("a1", 100); check(std::fabs(e->place(0)->get("cutoff") - 12000) < 1, "the first dial of A turns its cutoff: " + std::to_string(e->place(0)->get("cutoff")));
      e->set("a.cutoff", 900); check(std::fabs(e->place(0)->get("cutoff") - 900) < 1e-6, "a dial inside a place reaches it"); }
    { auto e = make(R"({"a":{"preset":"etrum"},"b":{"preset":"plant"}})"); check(!e->place(0) && e->place(1), "it does not stand inside itself"); play(*e, chord, 48000); }
    int silent = 0; for (auto& kv : instrumentRegistry()) {
        if (kv.first == "etrum" || kv.first == "vst3" || kv.first == "snps" || kv.first == "vxsyn") continue;
        auto e = make("{\"a\":{\"preset\":\"" + kv.first + "\"},\"b\":{\"preset\":\"analog\"},\"melt\":0}"), a = make("{}", kv.first.c_str()); const Wave x = play(*e, chord, 48000), y = play(*a, chord, 48000);
        bool fine = true; for (float v : x) fine &= std::isfinite(v); const double lx = level(x, 0, 48000), ly = level(y, 0, 48000); if (ly < -100) { silent++; continue; }
        if (!fine || std::fabs(lx - ly) > .5) check(false, kv.first + " in A: " + std::to_string(lx) + " against " + std::to_string(ly)); }
    std::printf("     every other instrument stands in A as it is (%d are silent without a sound of their own)\n", silent);
    { auto e = one(50), a = make("{}", "analog"), b = make("{}", "plant"); auto ms = [&](Instrument& I) { const auto t = std::chrono::steady_clock::now(); play(I, chord, 96000); return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count() / 2; }; const double q = ms(*a) + ms(*b), w = ms(*e); std::printf("     the two alone %.1f ms a second, melted %.1f\n", q, w); }
    std::printf("%s\n", fails ? "FAIL" : "PASS"); return fails != 0;
}
