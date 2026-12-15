// task SNG3 (alengine 1.54): the Sing device's front (sing_front.h) against the page's own run of the same voices
// (tools/sing/sing_ref.js writes DIR/*.wav + *.ref: the page's tracker frames and the Sing device's events). Checks per voice:
// the tracker frames (voicing, pitch, level), the notes (on / off, pitch, the frame they come at, velocity) and the Glide slide
// at every frame; then the front's CPU per second of voice. Exit 1 on a failure (lines start with FAIL).
//   node tools/sing/sing_ref.js /tmp/sing-ref && build/instruments/sing_check /tmp/sing-ref
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "../sing_front.h"

using namespace al;

struct Fr { int v; double m, db; };
struct E { long fr; int k, p; double v; };
static bool readWav(const std::string& f, std::vector<float>& x) {
    std::ifstream in(f, std::ios::binary); if (!in) return false;
    std::vector<char> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()); if (b.size() < 44) return false;
    const size_t n = (b.size() - 44) / 2; x.resize(n);
    for (size_t i = 0; i < n; i++) { int16_t s; std::memcpy(&s, &b[44 + 2 * i], 2); x[i] = s / 32768.f; }
    return true;
}
static std::vector<std::string> listRefs(const std::string& dir) {
    static const char* names[] = {"mid-vibrato-fast", "low-scoops-instant", "high-noisy-steady", "mid-clean-key"};
    std::vector<std::string> r; for (auto n : names) r.push_back(dir + "/" + n); return r;
}
int main(int argc, char** argv) {
    const std::string dir = argc > 1 ? argv[1] : "/tmp/sing-ref";
    int fails = 0; double secs = 0, ns = 0;
    for (const std::string& base : listRefs(dir)) {
        std::vector<float> x; if (!readWav(base + ".wav", x)) { printf("FAIL %s: no wav (run node tools/sing/sing_ref.js %s)\n", base.c_str(), dir.c_str()); fails++; continue; }
        std::ifstream in(base + ".ref"); std::string line, resp, range, key; double gate = -48, rel = 60, glide = 0, vel = 100; int oct = 0, mask = 0, root = 0;
        std::vector<Fr> F; std::vector<E> EV;
        while (std::getline(in, line)) {
            std::istringstream s(line); char t; s >> t;
            if (t == 'S') s >> resp >> gate >> rel >> range >> glide >> oct >> vel >> key >> mask >> root;
            else if (t == 'F') { long i; Fr f; s >> i >> f.v >> f.m >> f.db; F.push_back(f); }
            else if (t == 'E') { E e; s >> e.fr >> e.k >> e.p >> e.v; EV.push_back(e); }
        }
        // the device's settings exactly as midi::Sing::parse() makes them
        sng::SegOpts so; int r0 = 2, r1 = 4, r2 = 12;
        if (resp == "instant") { r0 = 1; r1 = 3; r2 = 12; } else if (resp == "steady") { r0 = 5; r1 = 6; r2 = 15; }
        so.on = r0; so.ch = r1; so.rel = std::max(r2, (int)sng::jsRound(rel / 4)); so.gate = gate;
        so.snap = key == "project" && mask > 0; so.mask = (uint16_t)mask; so.root = root;
        sng::Front fr; fr.make(48000);
        std::vector<Fr> G; std::vector<E> got;
        auto emit = [&](int, int k, int p, double v) { got.push_back(E{(long)fr.frames, k, p, v}); };
        fr.settings(so, range != "high", emit, 0); fr.glide = glide; fr.vel = vel; fr.oct = oct;
        // the frames: run once sample by sample, reading the tracker after each frame
        const auto t0 = std::chrono::steady_clock::now();
        long lastF = 0;
        for (size_t i = 0; i < x.size(); i += 128) {
            const int n = (int)std::min<size_t>(128, x.size() - i);
            for (int j = 0; j < n; j++) {
                fr.process(&x[i + j], 1, emit);
                if (fr.frames != lastF) { lastF = fr.frames; G.push_back(Fr{fr.tr.voiced ? 1 : 0, fr.tr.voiced ? 69 + 12 * std::log2(fr.tr.f0 / 440) : 0, fr.tr.db}); }
            }
        }
        // ---- frames ----
        const size_t nf = std::min(F.size(), G.size()); size_t agree = 0, both = 0; double dm = 0, ddb = 0;
        for (size_t i = 0; i < nf; i++) {
            if (F[i].v == G[i].v) agree++;
            if (F[i].v && G[i].v) { both++; dm = std::max(dm, std::fabs(F[i].m - G[i].m)); }
            if (F[i].db > -90) ddb = std::max(ddb, std::fabs(F[i].db - G[i].db));
        }
        const double va = nf ? (double)agree / nf : 0;
        // ---- notes (on / off) in order ----
        std::vector<E> a, b; for (auto& e : EV) if (e.k != 2) a.push_back(e); for (auto& e : got) if (e.k != 2) b.push_back(e);
        size_t same = 0; double dv = 0; long dfr = 0;
        for (size_t i = 0; i < std::min(a.size(), b.size()); i++)
            if (a[i].k == b[i].k && a[i].p == b[i].p && std::labs(a[i].fr - b[i].fr) <= 1) { same++; dfr = std::max(dfr, std::labs(a[i].fr - b[i].fr)); if (a[i].k == 0) dv = std::max(dv, std::fabs(a[i].v - b[i].v)); }
        const double na = a.size() ? (double)same / std::max(a.size(), b.size()) : 1;
        // ---- the Glide slide, as a value at every frame ----
        auto slideAt = [](const std::vector<E>& L, size_t nfr, std::vector<double>& s) { s.assign(nfr + 2, 0); size_t k = 0; double v = 0;
            for (size_t f = 0; f <= nfr + 1; f++) { while (k < L.size() && L[k].fr <= (long)f) { if (L[k].k == 2) v = L[k].v; k++; } s[f] = v; } };
        std::vector<double> sa, sb; slideAt(EV, nf, sa); slideAt(got, nf, sb);
        size_t sok = 0; for (size_t f = 1; f <= nf; f++) if (std::fabs(sa[f] - sb[f]) <= 0.05) sok++;
        const double sr = nf ? (double)sok / nf : 1;
        const bool ok = F.size() == G.size() && va >= 0.995 && dm < 0.02 && na >= 0.98 && dv < 0.01 && sr >= 0.98;
        printf("%s %s: frames %zu/%zu voicing %.4f pitch max %.5f st level max %.4f dB, notes %zu/%zu same (%.3f, max %ld frame, vel %.4f), slide %.4f\n",
               ok ? "ok  " : "FAIL", base.substr(base.find_last_of('/') + 1).c_str(), G.size(), F.size(), va, dm, ddb, b.size(), a.size(), na, dfr, dv, sr);
        if (!ok) fails++;
        // ---- CPU: the whole voice again through a fresh front, in 128-sample blocks ----
        sng::Front f2; f2.make(48000); int cnt = 0; auto e2 = [&](int, int, int, double) { cnt++; };
        f2.settings(so, range != "high", e2, 0); f2.glide = glide; f2.vel = vel; f2.oct = oct;
        const auto c0 = std::chrono::steady_clock::now();
        for (size_t i = 0; i < x.size(); i += 128) f2.process(&x[i], (int)std::min<size_t>(128, x.size() - i), e2);
        ns += std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - c0).count(); secs += x.size() / 48000.0;
        (void)t0;
    }
    printf("cpu Sing front: %.3f %% of a core while listening (%.1f s of voice)\n", secs > 0 ? 100.0 * ns / (secs * 1e9) : 0, secs);
    if (fails) printf("FAIL %d voice(s)\n", fails);
    return fails ? 1 : 0;
}
