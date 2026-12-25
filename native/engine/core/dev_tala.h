// Talavera ('tala'), 25 Dec 2026: the sound that comes in is laid again out of small pieces of other sounds, like a wall of tiles.
//
// The tiles come from one of our own sets (tala_sets.inc: presets of our instruments, played when the device is made), from a
// sound of the user's (giveSound), from another track while it plays (the key input) or from what went through before.
// How the tiles are chosen was compared on drums, chords, a voice and a loop (pull request of 25 Dec 2026): one tile at a time by
// loudness, brightness, noise and pitch (the CataRT way), the many-tiles search of The Concatenator (Tralie and Cantil, 2024),
// and the way below, which fits the spectrum nearly as well as the second, keeps the hits and the rhythm far better than either,
// and costs a sixth of it:
//   when    at each hit of the input (spectral_kit.h Hits) and else every Tile size, counted from the song's beat
//   which   the input's next 43 ms in bands against every tile at seven pitches (three semitones down to three up), level-free,
//           on the root-like scale the ear has; then up to six layers, each against what the layers before left over. A tile that
//           could simply go on gets a bonus (Sticky), one just used a small malus, a hit wants a tile that is a hit
//   how loud  gains that fit the sum of the layers to the input's bands (Kullback-Leibler, 12 rounds); each tile lies left or
//           right as the input's bands under it do
//   join    a new tile starts where its wave matches what still sounds (within 5 ms); the crossfade keeps the level for tiles
//           that match and for tiles that do not; on a hit the old ones end in 4 ms and the new one starts in 1 ms
//   level   the whole follows the input's loudness curve (Rhythm)
// Tiles that change pitch are read with a 32-tap sinc whose cut-off falls with the speed (al_sincread.h).
// Late by about 55 ms ("quick": 35 ms), which is what it hears ahead; the dry sound waits as long.
// Real-time rules: sets are made and judged in ready() or giveSound() on the loading thread; process() does not allocate or lock.
// Report (drRead): see report().
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "../../dsp/al_biquad.h"
#include "../../dsp/al_fft.h"
#include "../../dsp/al_loudness.h"
#include "../../dsp/al_resample.h"
#include "../../dsp/al_sincread.h"
#include "../../instruments/instrument.h"
#include "device.h"
#include "song_notes.h"
#include "spectral_kit.h"

namespace al {
namespace tala {

using spk::cl;
constexpr int kShifts = 7, kMid = 3, kWallW = 14, kWallH = 10;   // semitones -3 .. +3; the picture's wall

struct SetPart { const char* set; bool pitched; const char* inst; float sec; int note[8]; int notes; const char* preset; };
inline const std::vector<SetPart>& setParts() {
    static const std::vector<SetPart> P = {
#include "tala_sets.inc"
    };
    return P;
}

// The tiles: a sound and, for many places in it, what stands there. A place is judged over one window from where it starts.
struct Wall {
    double sr = 48000; int W = 2048, hop = 1024, cap = 0, n = 0, B = 0; bool live = false;
    spk::Bands bands;
    std::vector<spk::Bands::Tie> tie[kShifts];
    std::vector<float> L, R;              // the sound; live: a ring
    std::vector<long long> pos;           // where place i starts (live: a running count)
    std::vector<uint8_t> hit, cell;       // it is a hit; its cell on the picture's wall
    std::vector<int8_t> pitch;            // its pitch class, -1: none
    std::vector<float> F[kShifts], G[kShifts], sum;   // [band][place]: the bands, and the same level-free on the ear's scale; the level
    std::vector<float> loud, bright;
    // work space
    dsp::RealFft<float> fft; std::vector<float> win, buf, pw, row; std::vector<std::complex<float>> X;
    explicit Wall(int window, double rate) : sr(rate), W(window), fft((size_t)window) {
        bands.init(W, sr); B = bands.n; hop = spk::sized(1024, sr);
        for (int s = 0; s < kShifts; s++) { tie[s].reserve((size_t)bands.most()); bands.ties(s - kMid, tie[s]); }
        win.resize((size_t)W); for (int i = 0; i < W; i++) win[(size_t)i] = (float)((.5 - .5 * std::cos(spk::kTau * i / W)) * 2 / W);
        buf.resize((size_t)W); pw.resize((size_t)W / 2 + 1); row.resize((size_t)B); X.resize((size_t)W / 2 + 1);
    }
    void room(int places) {
        cap = places; pos.assign((size_t)cap, -1); hit.assign((size_t)cap, 0); cell.assign((size_t)cap, 0); pitch.assign((size_t)cap, -1);
        sum.assign((size_t)cap, 0.f); loud.assign((size_t)cap, 0.f); bright.assign((size_t)cap, 0.f);
        for (int s = 0; s < kShifts; s++) { F[s].assign((size_t)cap * B, 0.f); G[s].assign((size_t)cap * B, 0.f); }
    }
    // the note that stands out in a spectrum: each strong peak as the 1st to 5th partial of a tone; 0 = none
    double tone(const float* p) const {
        const double b = sr / W; const int K = W / 2; double all = 0; struct Pk { double f, a; } pk[10]; int m = 0;
        for (int k = 2; k < std::min(K - 2, (int)(5000 / b)); k++) {
            all += p[k]; if (!(p[k] > p[k - 1] && p[k] >= p[k + 1] && p[k] > p[k - 2] && p[k] > p[k + 2])) continue;
            const double l = std::log(p[k - 1] + 1e-20), c = std::log(p[k] + 1e-20), r = std::log(p[k + 1] + 1e-20), den = l - 2 * c + r, o = den < -1e-9 ? .5 * (l - r) / den : 0;
            Pk q{(k + cl(o, -.5, .5)) * b, std::sqrt((double)p[k])};
            int at = std::min(m, 9); if (m == 10 && pk[9].a >= q.a) continue; if (m < 10) m++;
            while (at > 0 && pk[at - 1].a < q.a) { pk[at] = pk[at - 1]; at--; } pk[at] = q;
        }
        if (!m || all <= 0) return 0;
        double tot = 0, best = 0, bf = 0; for (int i = 0; i < m; i++) tot += pk[i].a;
        double inPk = 0; for (int i = 0; i < m; i++) inPk += pk[i].a * pk[i].a * 2.5; if (inPk < .45 * all) return 0;   // noise
        for (int i = 0; i < std::min(m, 4); i++) for (int h = 1; h <= 5; h++) {
            const double f0 = pk[i].f / h; if (f0 < 35 || f0 > 2500) continue; double s = 0, wsum = 0, wf = 0;
            for (int j = 0; j < m; j++) { const double q = pk[j].f / f0, r = std::round(q); if (r < 1 || r > 12) continue; const double off = std::fabs(q - r); if (off < .035 * std::max(1.0, r * .5)) { s += pk[j].a * std::pow(.86, r - 1); wsum += pk[j].a; wf += pk[j].a * pk[j].f / r; } }
            if (s > best * 1.02) { best = s; bf = wf / wsum; }
        }
        return best > .5 * tot * .7 ? bf : 0;
    }
    // judges the window in buf (mono, not yet windowed) and writes it as place i
    void judge(int i, long long at, bool isHit, int note) {
        for (int k = 0; k < W; k++) buf[(size_t)k] *= win[(size_t)k];
        fft.forward(buf.data(), X.data()); for (int k = 0; k <= W / 2; k++) pw[(size_t)k] = dsp::power(X[(size_t)k]);
        double s0 = 0, cen = 0;
        for (int s = 0; s < kShifts; s++) {
            bands.read(tie[s], pw.data(), row.data()); double nn = 0;
            for (int b = 0; b < B; b++) { const float a = row[(size_t)b]; F[s][(size_t)b * cap + i] = a; const float g = std::pow(a + 1e-9f, .6f); row[(size_t)b] = g; nn += g * g; if (s == kMid) { s0 += a; cen += a * std::log2(bands.edge[(size_t)b + 1]); } }
            const float k = nn > 0 ? (float)(1 / std::sqrt(nn)) : 0.f; for (int b = 0; b < B; b++) G[s][(size_t)b * cap + i] = row[(size_t)b] * k;
        }
        pos[(size_t)i] = at; hit[(size_t)i] = isHit; sum[(size_t)i] = (float)s0; loud[(size_t)i] = (float)(20 * std::log10(s0 + 1e-6)); bright[(size_t)i] = (float)(cen / std::max(s0, 1e-12));
        int pc = -1; if (note != -2) { const double f = tone(pw.data()); if (f > 0) pc = note >= 0 ? note % 12 : ((int)std::lround(69 + 12 * std::log2(f / 440)) % 12 + 12) % 12; }
        pitch[(size_t)i] = (int8_t)pc;
    }
    void hush(int i) { for (int s = 0; s < kShifts; s++) for (int b = 0; b < B; b++) G[s][(size_t)b * cap + i] = 0; sum[(size_t)i] = 0; }
    // the whole of a sound that does not change: every hop, and each of its hits. notes: {from, note} in order, note -2: no pitch
    void lay(const std::vector<std::pair<long long, int>>& notes, bool wholeTone) {
        const long long N = (long long)L.size(); std::vector<long long> at; std::vector<uint8_t> isHit;
        for (long long p = 0; p + W + W / 2 < N; p += hop) { at.push_back(p); isHit.push_back(0); }
        spk::Hits H; H.init(sr); const long long pre = (long long)std::lround(.001 * sr);
        for (long long k = 0; k < N; k++) { int o = 0; if (H.feed(.5f * (L[(size_t)k] + R[(size_t)k]), o)) { const long long p = std::max(0LL, k + 1 - o - pre); if (p + W + W / 2 < N) { at.push_back(p); isHit.push_back(1); } } }
        room((int)at.size()); n = cap; size_t q = 0;
        std::vector<int> note((size_t)n, wholeTone ? -1 : -2);
        for (int i = 0; i < n; i++) { if (i && at[(size_t)i] < at[(size_t)i - 1]) q = 0; while (q + 1 < notes.size() && notes[q + 1].first <= at[(size_t)i] + W / 4) q++; if (!notes.empty()) note[(size_t)i] = notes[q].second; }
        for (int i = 0; i < n; i++) { for (int k = 0; k < W; k++) buf[(size_t)k] = .5f * (L[(size_t)(at[(size_t)i] + k)] + R[(size_t)(at[(size_t)i] + k)]); judge(i, at[(size_t)i], isHit[(size_t)i] != 0, note[(size_t)i]); }
        std::vector<float> s = sum; std::sort(s.begin(), s.end()); const float least = n ? .02f * s[(size_t)(n * .9)] : 0;
        for (int i = 0; i < n; i++) if (sum[(size_t)i] <= least) hush(i);
        // the wall: from dark to bright by rank, so it is laid evenly; loud ones on top
        auto rank = [&](const std::vector<float>& v, int to, std::vector<int>& out) { std::vector<int> o((size_t)n); for (int i = 0; i < n; i++) o[(size_t)i] = i; std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return v[(size_t)a] < v[(size_t)b]; }); out.resize((size_t)n); for (int i = 0; i < n; i++) out[(size_t)o[(size_t)i]] = (int)((long long)i * to / n); };
        std::vector<int> cx, cy; rank(bright, kWallW, cx); rank(loud, kWallH, cy); for (int i = 0; i < n; i++) cell[(size_t)i] = (uint8_t)(cx[(size_t)i] + kWallW * (kWallH - 1 - cy[(size_t)i]));
    }
};

// Presets of our own instruments, each played note after note at 48 kHz, one behind the other in its own sound. Every part comes out
// equally loud. Chimera's built-in sounds are played by this too
struct Take { std::vector<float> l, r; };
inline std::vector<Take> playParts(const std::vector<const SetPart*>& P) {
    const double sr = 48000;
    std::vector<Take> T(P.size()); std::atomic<size_t> next{0};
    auto play = [&] {
        for (size_t i; (i = next++) < P.size();) {
            const SetPart& p = *P[i]; auto I = inst::makeInstrument(p.inst); if (!I) continue;   // a tool without the instruments
            JValue v; std::string e; if (!parseJson(p.preset, v, e)) continue;
            I->prepare(sr); I->setTempo(120); I->setJson(v);
            const long each = std::lround(p.sec * sr), lead = std::lround(.01 * sr), N = each * p.notes; Take& t = T[i]; t.l.assign((size_t)N, 0.f); t.r = t.l;
            for (long g0 = 0; g0 < N; g0 += 128) {
                const int c = (int)std::min(128L, N - g0);
                for (int k = 0; k < p.notes; k++) { const long on = each * k + lead, off = on + std::lround(each * .8); if (on >= g0 && on < g0 + c) I->noteOn((int)(on - g0), p.note[k], .9, off - on); if (off >= g0 && off < g0 + c) I->noteOff((int)(off - g0), p.note[k]); }
                I->process(&t.l[(size_t)g0], &t.r[(size_t)g0], c);
            }
            // every part at the same level (the loudest 50 ms), its ends soft
            const long w = std::lround(.05 * sr); double s = 0, top = 1e-9; for (long k = 0; k < N; k++) { auto q = [&](long j) { return (double)t.l[(size_t)j] * t.l[(size_t)j] + (double)t.r[(size_t)j] * t.r[(size_t)j]; }; s += q(k); if (k >= w) s -= q(k - w); top = std::max(top, s / (2 * w)); }
            const float gn = (float)(.2 / std::sqrt(top)); const long f = std::lround(.004 * sr);
            for (long k = 0; k < N; k++) { const float e2 = gn * (float)std::min(1.0, std::min(k, N - 1 - k) / (double)f); t.l[(size_t)k] *= std::isfinite(t.l[(size_t)k]) ? e2 : 0; t.r[(size_t)k] *= std::isfinite(t.r[(size_t)k]) ? e2 : 0; }
        }
    };
#ifdef __EMSCRIPTEN__
    play();
#else
    { std::vector<std::thread> th; const size_t c = std::min<size_t>(P.size(), std::max(1u, std::min(8u, std::thread::hardware_concurrency()))); for (size_t k = 1; k < c; k++) th.emplace_back(play); play(); for (auto& t : th) t.join(); }
#endif
    return T;
}

// One of our sets, played once and shared by every Talavera that uses it. It is always played and judged at 48 kHz and then brought
// to the song's rate, so the same tiles are chosen at every rate. W48: the window at 48 kHz.
inline std::shared_ptr<const Wall> builtIn(const std::string& set, double rate, int W48) {
    static std::mutex m; static std::map<std::string, std::weak_ptr<const Wall>> have; static std::shared_ptr<const Wall> last[4]; static int at = 0;
    const double sr = 48000; const int W = W48; const std::string id = set + "/" + std::to_string((int)rate) + "/" + std::to_string(W);
    std::lock_guard<std::mutex> g(m);
    if (auto w = have[id].lock()) return w;
    std::vector<const SetPart*> P; for (const SetPart& p : setParts()) if (set == p.set) P.push_back(&p);
    if (P.empty()) return nullptr;
    std::vector<Take> T = playParts(P);
    auto w = std::make_shared<Wall>(W, sr); std::vector<std::pair<long long, int>> notes;
    for (size_t i = 0; i < P.size(); i++) { if (T[i].l.empty()) continue; for (int k = 0; k < P[i]->notes; k++) notes.push_back({(long long)w->L.size() + std::lround(P[i]->sec * sr) * k, P[i]->pitched ? P[i]->note[k] : -2}); w->L.insert(w->L.end(), T[i].l.begin(), T[i].l.end()); w->R.insert(w->R.end(), T[i].r.begin(), T[i].r.end()); }
    w->L.resize(w->L.size() + (size_t)(W * 2), 0.f); w->R.resize(w->L.size(), 0.f);
    w->lay(notes, false);
    if (rate != sr) {
        const size_t N = w->L.size(), M = (size_t)std::llround(N * rate / sr);
        for (auto* c : {&w->L, &w->R}) { std::vector<float> o(M); dsp::resample(c->data(), N, 1, sr, rate, o.data(), M); c->swap(o); }
        for (long long& p : w->pos) p = std::llround(p * rate / sr);
        w->hop = spk::sized(w->hop, rate); w->W = spk::sized(W, rate); w->sr = rate;
    }
    std::shared_ptr<const Wall> r = w; have[id] = r; last[at++ & 3] = r; return r;
}

inline uint32_t mixBits(uint32_t a, uint32_t b) { uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu; h ^= h >> 15; h *= 0xC2B2AE3Du; h ^= h >> 13; h *= 0x27D4EB2Fu; return h ^ (h >> 16); }
inline double chance(uint32_t a, uint32_t b) { return mixBits(a, b) / 4294967296.0; }

struct Talavera : Processor {
    static constexpr int kVoices = 24, kLayers = 6, kMaxB = 96;
    RenderContext& ctx; double sr;
    int W = 2048, E = 336, lead = 240, lat = 2624;   // window, half the loudness curve's reach, how long before a tile its choice is made
    enum { Set, Own, Track, Self } from = Set; int tune = 1;   // 0 as they are, 1 follows the pitch, 2 in key
    bool quick = false; std::shared_ptr<const Wall> wall; std::unique_ptr<Wall> ring;   // ring: Track and Self
    const Wall* A = nullptr;
    // the target
    spk::Bands bands; std::vector<spk::Bands::Tie> tie; int tieAt = 1000;
    dsp::ComplexFft<float> fft; std::vector<float> win, re, im, pl, pr; float vL[kMaxB], vR[kMaxB], v[kMaxB];
    std::vector<float> inL, inR, yL, yR; int M = 0;   // rings of the input and of the laid tiles (before the loudness curve)
    long long now = 0, out = 0; bool begun = false;   // samples in; samples laid (out = now - lat + E)
    spk::Hits hits; struct When { long long at; uint32_t k; bool hit; }; When q[256]; int qa = 0, qn = 0; long long lastAt = -1000000; double u0 = 0; long long gridNo = 0; bool gridOn = false;
    struct Voice { bool on = false, ending = false; double x = 0, step = 1; int shift = 0, layer = 0, place = 0; float g = 0, goal = 0, pl = 1, pr = 1, plT = 1, prT = 1; int fi = 0, fiN = 1, fo = 0, foN = 1; float rho = 0; } vo[kVoices];
    std::vector<float> score, use, oldW, newW;
    // the loudness curves: running sums of the energy, so a mean over any stretch is two reads. The stretch around a place (7 ms
    // to either side) stops at a hit: what comes before a hit is measured without it, and the hit without what came before
    // as loud as the ear says: both weighted as a loudness meter does (BS.1770)
    std::vector<double> sumT, sumY; long long edge[8]; int edgeAt = 0; dsp::Biquad kT[4], kY[4];
    static double heard(dsp::Biquad* k, double l, double r) { const double a = k[1].run(k[0].run(l)), b = k[3].run(k[2].run(r)); return a * a + b * b; }
    double gain = 1, gSm = .5;
    // settings
    SongNotes notes; double size = 80, faith = 1, stick = .12, rhythm = 1, width = 1, keep = 0, rev = 0, mix = 1; int layers = 4, pitch = 0; uint32_t seed = 1; double syncBeats = 0;
    double mixS = 1, keepS = 0, wideS = 1, sm = 0; int lastPv = -1;
    struct Lr { double z[4] = {0, 0, 0, 0}; } lo[2], hd[2], hw[2]; double svG = 0, keepHz = 0, keepAt = 0, keepOn = 0, rhythmS = 1;
    // live tiles
    spk::Hits kh; long long rw = 0; int slot = 0, hitSlot = 0; long long pendHit[8]; int pendN = 0; int hopC = 0; float rtop = 1e-9f;
    // report
    float rep[64] = {}; uint32_t rs = 0; int rc = 0, hitCount = 0; float tb = 0, tl = 0;

    explicit Talavera(RenderContext& c) : ctx(c), sr(c.sampleRate) { dsp::sincBank(); }

    static double num(const Params& p, const char* k, double d) { const double x = p.num(k); return std::isfinite(x) ? x : d; }
    int lookAhead() const override { return lat; }
    bool runsOnSilence() const override { return true; }
    double tailSleepSec() const override { return from == Track || from == Self ? 0 : 3; }

    void ready() override {
        const std::string t = p.orStr("tiles", "bells"), qy = p.orStr("resp", "best"), tn = p.orStr("tune", "follow");
        from = t == "own" ? Own : t == "track" ? Track : t == "self" ? Self : Set; quick = qy == "quick"; tune = tn == "off" ? 0 : tn == "key" ? 2 : 1;
        W = spk::sized(quick ? 1024 : 2048, sr); E = (int)std::lround((quick ? .005 : .007) * sr); lead = (int)std::lround(.005 * sr); lat = W + E + lead;
        const std::string sy = p.orStr("sync", "off"); syncBeats = sy == "off" ? 0 : sy == "1/64" ? 1 / 16. : sy == "1/32" ? 1 / 8. : sy == "1/24" ? 1 / 6. : sy == "1/16" ? 1 / 4. : sy == "1/12" ? 1 / 3. : sy == "1/8" ? 1 / 2. : sy == "1/4" ? 1. : 0;
        bands.init(W, sr); tie.reserve((size_t)bands.most()); fft.init((size_t)W); win.resize((size_t)W); for (int i = 0; i < W; i++) win[(size_t)i] = (float)((.5 - .5 * std::cos(spk::kTau * i / W)) * 2 / W);
        re.assign((size_t)W, 0.f); im = re; pl.assign((size_t)W / 2 + 1, 0.f); pr = pl;
        M = 1; while (M < lat + 2 * W + 8192) M <<= 1; inL.assign((size_t)M, 0.f); inR = inL; yL = inL; yR = inL;
        sumT.assign((size_t)M, 0.0); sumY = sumT; for (long long& e : edge) e = -1000000000; hits.init(sr); for (dsp::Biquad* k : {kT, kT + 2, kY, kY + 2}) dsp::kWeighting(sr, k[0], k[1]); sm = 1 - std::exp(-1 / (.02 * sr)); gSm = 1 - std::exp(-1 / (.0012 * sr));
        oldW.assign((size_t)(.02 * sr) + 8, 0.f); newW.assign((size_t)(.032 * sr) + 64, 0.f);
        if (from == Set) { wall = builtIn(t, sr, quick ? 1024 : 2048); if (!wall) wall = builtIn("bells", sr, quick ? 1024 : 2048); A = wall.get(); }
        else if (from == Track || from == Self) {
            ring = std::make_unique<Wall>(W, sr); ring->live = true; int len = 1; while (len < 21 * sr) len <<= 1; ring->L.assign((size_t)len, 0.f); ring->R = ring->L;
            ring->room((int)(len / ring->hop) + 128); ring->n = ring->cap; kh.init(sr); A = ring.get();
        }
        sizeUp(); apply(true);
    }
    // the user's own sound, on the loading thread, after ready(). A level of its own, like our sets
    void giveSound(const std::vector<float>& l, const std::vector<float>& r) override {
        if (from != Own || l.size() < (size_t)(W * 2)) return;
        auto w = std::make_shared<Wall>(W, sr); const size_t most = (size_t)(180 * sr); w->L.assign(l.begin(), l.begin() + (long)std::min(most, l.size())); w->R.assign(r.begin(), r.begin() + (long)std::min(most, r.size())); w->R.resize(w->L.size(), 0.f);
        double s = 0; for (size_t i = 0; i < w->L.size(); i++) { if (!std::isfinite(w->L[i])) w->L[i] = 0; if (!std::isfinite(w->R[i])) w->R[i] = 0; s += (double)w->L[i] * w->L[i] + (double)w->R[i] * w->R[i]; }
        const float g = (float)(.12 / std::sqrt(s / (2.0 * w->L.size()) + 1e-9)); for (float& x : w->L) x *= g; for (float& x : w->R) x *= g;
        w->L.resize(w->L.size() + (size_t)(W * 2), 0.f); w->R.resize(w->L.size(), 0.f); w->lay({}, true); wall = w; A = wall.get(); sizeUp();
    }
    void sizeUp() { score.assign(A ? (size_t)A->cap : 0, 0.f); use.assign(A ? (size_t)A->cap : 0, 0.f); }

    void apply(bool first = false) {
        lastPv = pv; notes.read(p);
        size = cl(num(p, "size", 80), 25, 400); faith = cl(num(p, "faith", 100), 0, 100) / 100; stick = .3 * cl(num(p, "stick", 40), 0, 100) / 100; rhythm = cl(num(p, "rhythm", 100), 0, 100) / 100;
        width = cl(num(p, "width", 100), 0, 150) / 100; keepHz = cl(num(p, "keep", 0), 0, 600); rev = cl(num(p, "rev", 0), 0, 100) / 100; mix = cl(num(p, "mix", 100), 0, 100) / 100;
        layers = (int)std::lround(cl(num(p, "layers", 4), 1, kLayers)); pitch = (int)std::lround(cl(num(p, "pitch", 0), -24, 24)); seed = (uint32_t)std::lround(cl(num(p, "seed", 1), 0, 9999));
        if (pitch != tieAt) { bands.ties(pitch, tie); tieAt = pitch; }
        if (first) { mixS = A ? mix : 0; wideS = width; rhythmS = rhythm; keepAt = std::max(20.0, keepHz); svG = std::tan(3.141592653589793 * keepAt / sr); keepOn = keepHz > 0 ? 1 : 0; }
    }

    // ---- what comes in
    void hear(const float* L, const float* R, int n) {
        const double bpm = std::max(1.0, (double)ctx.bpm), unit = syncBeats > 0 ? syncBeats : size * .001 * bpm / 60, du = bpm / 60 / sr / unit;
        const double f0 = winStart + winOff + winShift, z = ctx.beat0 / unit + 1e-6;   // counted from the song's frames, so a tile falls on the same frame in every block size
        if (!gridOn || std::fabs(z + f0 * du - u0) > 2) { gridOn = true; gridNo = (long long)std::floor(z + f0 * du) - 1; }
        const int mask = M - 1;
        for (int i = 0; i < n; i++) {
            const float l = std::isfinite(L[i]) ? L[i] : 0.f, r = std::isfinite(R[i]) ? R[i] : 0.f; inL[(size_t)(now & mask)] = l; inR[(size_t)(now & mask)] = r; sumT[(size_t)(now & mask)] = sumT[(size_t)((now - 1) & mask)] + heard(kT, l, r);
            const long long g = (long long)std::floor(z + (f0 + i) * du); if (g != gridNo) { gridNo = g; push(now, (uint32_t)g, false); }
            int at = 0; if (hits.feed(.5f * (l + r), at)) { push(now + 1 - at, (uint32_t)gridNo, true); hitCount++; }
            now++;
        }
        u0 = z + (f0 + n) * du;
        if (ring) { const float* kl = from == Self ? L : keyL ? keyL + keyPos : nullptr; const float* kr = from == Self ? R : keyR ? keyR + keyPos : kl; record(kl, kr, n); }
    }
    double winShift = 0;   // frames of the block already done (process cuts it)
    void push(long long at, uint32_t k, bool hit) {   // in order of place; a hit is told a little late
        if (qn >= 256) return; int i = qn++; while (i > 0 && q[(qa + i - 1) & 255].at > at) { q[(qa + i) & 255] = q[(qa + i - 1) & 255]; i--; } q[(qa + i) & 255] = {at, k, hit};
    }
    void record(const float* L, const float* R, int n) {
        Wall& w = *ring; const long long mask = (long long)w.L.size() - 1;
        for (int i = 0; i < n; i++) {
            const float l = L && std::isfinite(L[i]) ? L[i] : 0.f, r = R && std::isfinite(R[i]) ? R[i] : 0.f; w.L[(size_t)(rw & mask)] = l; w.R[(size_t)(rw & mask)] = r; rw++;
            int at = 0; if (kh.feed(.5f * (l + r), at) && pendN < 8) pendHit[pendN++] = rw - at - std::lround(.001 * sr);
            const int grid = w.cap - 128;
            if (++hopC >= w.hop) { hopC = 0; if (rw >= W) { place(slot, rw - W, false); slot = (slot + 1) % grid; } }
            else if (pendN && rw - pendHit[0] >= W && hopC == w.hop / 2) { place(grid + hitSlot, pendHit[0], true); hitSlot = (hitSlot + 1) & 127; for (int k = 1; k < pendN; k++) pendHit[k - 1] = pendHit[k]; pendN--; }
        }
    }
    void place(int i, long long at, bool hit) {
        Wall& w = *ring; const long long mask = (long long)w.L.size() - 1; if (at < 0) return;
        for (int k = 0; k < W; k++) w.buf[(size_t)k] = .5f * (w.L[(size_t)((at + k) & mask)] + w.R[(size_t)((at + k) & mask)]);
        w.judge(i, at, hit, -1); rtop = std::max(w.sum[(size_t)i], rtop * .9993f); if (w.sum[(size_t)i] < .02f * rtop || w.sum[(size_t)i] < 1e-5f) w.hush(i);
        const int cx = (int)cl((w.bright[(size_t)i] - 7) / 6 * kWallW, 0, kWallW - 1), cyy = (int)cl(-(20 * std::log10(w.sum[(size_t)i] / rtop + 1e-6)) / 36 * kWallH, 0, kWallH - 1); w.cell[(size_t)i] = (uint8_t)(cx + kWallW * cyy);
    }

    // ---- choosing
    float tileAt(const std::vector<float>& s, long long i) const { if (A->live) return s[(size_t)(i & ((long long)A->L.size() - 1))]; return i < 0 || i >= (long long)A->L.size() ? 0.f : s[(size_t)i]; }
    // how far a tile may start from the ring's end: it must not run into what is not there yet, nor be written over
    bool reachable(int i, double step) const {
        const long long at = A->pos[(size_t)i]; if (at < 0) return false; const double len = span() * 1.3 + W;
        if (!A->live) return at + (long long)len < (long long)A->L.size() + W; const long long age = rw - (now - lat + E - out) - at; return age > (long long)(len * std::max(1.0, step)) && age < (long long)A->L.size() - (long long)(len * 2);
    }
    double span() const { const double bpm = std::max(1.0, (double)ctx.bpm); return (syncBeats > 0 ? syncBeats * 60 / bpm : size * .001) * sr; }

    void decide(long long at, uint32_t k, bool hit) {
        if (!A || !A->n) { endAll(at, hit); return; }
        const int mask = M - 1, B = bands.n, N = A->n;
        for (int i = 0; i < W; i++) { re[(size_t)i] = inL[(size_t)((at + i) & mask)] * win[(size_t)i]; im[(size_t)i] = inR[(size_t)((at + i) & mask)] * win[(size_t)i]; }
        fft.run(re.data(), im.data(), false);
        for (int i = 0; i <= W / 2; i++) { const int j = i ? W - i : 0; const float a = re[(size_t)i], b = im[(size_t)i], c = re[(size_t)j], d = im[(size_t)j]; pl[(size_t)i] = .25f * ((a + c) * (a + c) + (b - d) * (b - d)); pr[(size_t)i] = .25f * ((b + d) * (b + d) + (c - a) * (c - a)); }
        bands.read(tie, pl.data(), vL); bands.read(tie, pr.data(), vR); double tot = 0, cen = 0;
        for (int b = 0; b < B; b++) { v[b] = std::sqrt(.5f * (vL[b] * vL[b] + vR[b] * vR[b])); tot += v[b]; cen += v[b] * std::log2(bands.edge[(size_t)b + 1]); }
        tl = (float)(20 * std::log10(tot + 1e-6)); tb = (float)(cen / std::max(tot, 1e-12));
        if (tot < 3e-5) { endAll(at, hit); return; }
        for (int i = 0; i < N; i++) use[(size_t)i] *= .8f;
        float res[kMaxB], rr[kMaxB]; double whole = 0; for (int b = 0; b < B; b++) { res[b] = v[b]; whole += std::pow((double)v[b], 1.2); } whole = std::sqrt(whole);
        const uint16_t keyBits = tune == 2 ? notes.at(songBeat(at)) : 0xFFF; const int s0 = tune ? 0 : kMid, s1 = tune ? kShifts : kMid + 1;
        int pick[kLayers], ps[kLayers], np = 0; float h[kLayers]; const double loose = (1 - faith) * (1 - faith) * .55; const uint32_t dice = mixBits(seed * 7919u + 13, k * 2 + hit);
        for (int l = 0; l < layers; l++) {
            double nr = 0; for (int b = 0; b < B; b++) { rr[b] = res[b] > 0 ? std::pow(res[b], .6f) : 0.f; nr += rr[b] * rr[b]; } nr = std::sqrt(nr); if (nr < .25 * whole || nr <= 0) break;
            const float inv = (float)(1 / nr); for (int b = 0; b < B; b++) rr[b] *= inv;
            float best = -9; int bi = -1, bs = kMid;
            for (int s = s0; s < s1; s++) {
                float* sc = score.data(); const float* G = A->G[s].data(); const int cap = A->cap;
                for (int c0 = 0; c0 < N; c0 += 512) {   // pieces that stay in the first cache
                    const int c1 = std::min(N, c0 + 512); for (int i = c0; i < c1; i++) sc[i] = 0;
                    for (int b = 0; b < B; b++) { const float r = rr[b]; if (r < .004f) continue; const float* g = G + (size_t)b * cap; for (int i = c0; i < c1; i++) sc[i] += r * g[i]; }
                }
                if (!hit) for (const Voice& o : vo) if (o.on && !o.ending && o.shift == s - kMid && o.step > 0) goOn(o, at, sc);
                const float off = std::abs(s - kMid) * .006f; const double st = std::exp2((s - kMid) / 12.0);
                for (int i = 0; i < N; i++) {
                    if (sc[i] <= 0) continue; float x = sc[i] - .03f * use[(size_t)i] - off + (hit && A->hit[(size_t)i] ? .25f : 0.f);
                    if (keyBits != 0xFFF && A->pitch[(size_t)i] >= 0 && !SongNotes::in(keyBits, A->pitch[(size_t)i] + s - kMid)) x -= .3f;
                    if (x + loose <= best) continue; if (loose > 0) x += (float)(loose * chance(dice + (uint32_t)l * 977u + (uint32_t)s * 131u, (uint32_t)i));
                    if (x > best && reachable(i, st)) { bool twice = false; for (int j = 0; j < np; j++) twice |= pick[j] == i && ps[j] == s; if (!twice) { best = x; bi = i; bs = s; } }
                }
            }
            if (bi < 0) break; pick[np] = bi; ps[np] = bs; np++;
            fit(pick, ps, np, h);
            for (int b = 0; b < B; b++) { float y = 0; for (int j = 0; j < np; j++) y += h[j] * A->F[ps[j]][(size_t)b * A->cap + (size_t)pick[j]]; res[b] = v[b] - y; }
            for (int i = std::max(0, bi - 2); i <= std::min(N - 1, bi + 2); i++) use[(size_t)i] += 1;
        }
        if (!np) { endAll(at, hit); return; }
        lay(at, hit, dice, pick, ps, h, np);
    }
    // a tile that sounds could go on: its place now, one hop to either side
    void goOn(const Voice& o, long long at, float* sc) const {
        const double x = o.x + o.step * (double)(at - out);
        if (A->live || from == Own) { for (int i = 0; i < A->n; i++) if (A->pos[(size_t)i] >= 0 && std::fabs(A->pos[(size_t)i] - x) <= A->hop / 2 + 1 && !A->hit[(size_t)i]) sc[i] += (float)stick; return; }
        const long long j = std::llround(x / (1024 * sr / 48000)); if (j >= 0 && j < A->n && !A->hit[(size_t)j]) sc[j] += (float)stick;
    }
    void fit(const int* pick, const int* ps, int np, float* h) const {   // gains by Kullback-Leibler rounds
        const int B = bands.n; double vs = 0; float ds[kLayers]; for (int b = 0; b < B; b++) vs += v[b]; double all = 0;
        for (int j = 0; j < np; j++) { double s = 0; for (int b = 0; b < B; b++) s += A->F[ps[j]][(size_t)b * A->cap + (size_t)pick[j]]; ds[j] = (float)(s + 1e-9); all += s; }
        for (int j = 0; j < np; j++) h[j] = (float)(vs / (all + 1e-9));
        for (int t = 0; t < 12; t++) { float up[kLayers] = {0, 0, 0, 0, 0, 0};
            for (int b = 0; b < B; b++) { float y = 1e-9f; for (int j = 0; j < np; j++) y += h[j] * A->F[ps[j]][(size_t)b * A->cap + (size_t)pick[j]]; const float r = v[b] / y; for (int j = 0; j < np; j++) up[j] += r * A->F[ps[j]][(size_t)b * A->cap + (size_t)pick[j]]; }
            for (int j = 0; j < np; j++) h[j] *= up[j] / ds[j]; }
        for (int j = 0; j < np; j++) h[j] = std::min(h[j], 24.f);
    }
    double songBeat(long long at) const { return ctx.beat0 + (winStart + winOff + winShift - (double)(now - at)) * (double)ctx.bpm / 60 / sr; }
    int freeVoice() { int w = 0; float least = 1e9f; for (int i = 0; i < kVoices; i++) { if (!vo[i].on) return i; const float s = vo[i].ending ? vo[i].g * (1 - (float)vo[i].fo / vo[i].foN) : 1e8f; if (s < least) { least = s; w = i; } } return w; }
    void endAll(long long at, bool hit) { const int f = (int)((hit ? .004 : .02) * sr); for (Voice& o : vo) if (o.on && !o.ending) { o.ending = true; o.fo = 0; o.foN = f; o.rho = 0; (void)at; } }

    void lay(long long at, bool hit, uint32_t dice, const int* pick, const int* ps, const float* h, int np) {
        const int B = bands.n; const double sp = span(); const int X = hit ? (int)(.003 * sr) : (int)std::min(.02 * sr, .45 * sp), fiN = hit ? std::max(1, (int)(.001 * sr)) : X;
        bool stays[kVoices] = {}, used[kLayers] = {}; Voice add[kLayers]; int na = 0;
        for (int j = 0; j < np; j++) {
            float a = 0, b = 0; for (int i = 0; i < B; i++) { const float f = A->F[ps[j]][(size_t)i * A->cap + (size_t)pick[j]]; a += vL[i] * f; b += vR[i] * f; }
            const float nn = std::sqrt((a * a + b * b) * .5f) + 1e-12f, gl = a / nn, gr = b / nn;
            if (!hit) for (int i = 0; i < kVoices; i++) { Voice& o = vo[i]; if (!o.on || o.ending || stays[i] || o.shift != ps[j] - kMid || o.step <= 0 || A->hit[(size_t)pick[j]]) continue;
                if (std::fabs(o.x + o.step * (double)(at - out) - (double)A->pos[(size_t)pick[j]]) <= A->hop / 2 + 1) { stays[i] = true; used[j] = true; o.goal = h[j]; o.plT = gl; o.prT = gr; o.place = pick[j]; break; } }
            if (used[j]) continue;
            Voice& o = add[na++]; o = Voice(); o.on = true; o.shift = ps[j] - kMid; o.layer = j; o.place = pick[j]; o.step = std::exp2(o.shift / 12.0); o.x = (double)A->pos[(size_t)pick[j]]; o.g = o.goal = h[j]; o.pl = o.plT = gl; o.pr = o.prT = gr;
            if (!hit && rev > 0 && chance(dice, 5000u + (uint32_t)j) < rev) { o.x += std::max((double)W, sp * o.step); o.step = -o.step; }
        }
        // what still sounds and ends now, a little ahead: the new tiles look for the place where their wave matches it
        float rho = 0; const int len = (int)oldW.size() - 8, wait = hit ? lead - fiN : lead - X / 2 > 0 ? lead - X / 2 : 0, end = hit ? wait - 2 * X / 3 : wait;   // on a hit the old ones are nearly gone when the new one starts
        bool any = false; for (int i = 0; i < kVoices; i++) any |= vo[i].on && !vo[i].ending && !stays[i];
        if (!hit && any && na) {
            for (int t = 0; t < len; t++) { double s = 0; for (int i = 0; i < kVoices; i++) if (vo[i].on && !vo[i].ending && !stays[i]) { const double x = vo[i].x + vo[i].step * (t + wait); const long long xi = (long long)std::floor(x); const float f = (float)(x - (double)xi); s += vo[i].g * ((1 - f) * (tileAt(A->L, xi) + tileAt(A->R, xi)) + f * (tileAt(A->L, xi + 1) + tileAt(A->R, xi + 1))); } oldW[(size_t)t] = (float)s; }
            double eo = 1e-12; for (int t = 0; t < len; t += 2) eo += (double)oldW[(size_t)t] * oldW[(size_t)t]; const int S = (int)(.005 * sr); double wr = 0, ws = 0;
            for (int j = 0; j < na; j++) {
                Voice& o = add[j]; const int nw = len + 2 * S; for (int t = 0; t < nw && t < (int)newW.size(); t++) { const double x = o.x + o.step * (t - S); const long long xi = (long long)std::floor(x); const float f = (float)(x - (double)xi); newW[(size_t)t] = (1 - f) * (tileAt(A->L, xi) + tileAt(A->R, xi)) + f * (tileAt(A->L, xi + 1) + tileAt(A->R, xi + 1)); }
                const int lagStep = std::max(1, (int)(4 * sr / 48000)); double best = -9; int bl = 0;
                for (int lag = 0; lag + len <= nw && lag + len <= (int)newW.size(); lag += lagStep) { double c = 0, e = 1e-12; const float* z = &newW[(size_t)lag]; for (int t = 0; t < len; t += 4) { c += (double)z[t] * oldW[(size_t)t]; e += (double)z[t] * z[t]; } const double r = c / std::sqrt(e * eo * .5); if (r > best) { best = r; bl = lag; } }
                o.x += o.step * (bl - S); wr += cl(best, 0, 1) * o.g * o.g; ws += o.g * o.g;
            }
            rho = (float)cl(wr / std::max(ws, 1e-12), 0, 1);
        }
        for (int i = 0; i < kVoices; i++) { Voice& o = vo[i]; if (o.on && !o.ending && !stays[i]) { o.ending = true; o.fo = -end; o.foN = X; o.rho = hit ? 0 : rho; } }
        for (int j = 0; j < na; j++) { Voice& o = add[j]; const int i = freeVoice(); o.fi = -wait; o.fiN = fiN; o.rho = any && !hit ? rho : 0; vo[i] = o; }
        rs++; for (int i = 0; i < 6; i++) { rep[4 + 2 * i] = i < np ? (float)A->cell[(size_t)pick[i]] : -1.f; rep[5 + 2 * i] = i < np ? h[i] : 0.f; }
    }

    // ---- laying: the sum of the tiles that sound, into the rings yL and yR, n samples from `out`
    void voices(int n) {
        const dsp::SincBank& sb = dsp::sincBank(); const int mask = M - 1; const float gc = (float)(1 - std::exp(-1 / (.008 * sr)));
        for (int i = 0; i < n; i++) { yL[(size_t)((out + i) & mask)] = 0; yR[(size_t)((out + i) & mask)] = 0; }
        for (Voice& o : vo) {
            if (!o.on) continue; int i = 0;
            if (o.fi < 0) { const int w = std::min(n, -o.fi); o.fi += w; i = w; }   // not begun yet
            const int band = dsp::SincBank::band(std::fabs(o.step)); const long long lm = (long long)A->L.size() - 1;
            for (; i < n; i++) {
                float a = 1;
                if (o.fi < o.fiN) { const float f = (float)(o.fi + 1) / (float)(o.fiN + 1); o.fi++; const float s = std::sin(1.5707963f * f), c = std::cos(1.5707963f * f); a *= s / std::sqrt(1 + 2 * o.rho * s * c); }
                if (o.ending) { if (o.fo < 0) o.fo++; else { if (o.fo >= o.foN) { o.on = false; break; } const float f = (float)(o.fo + 1) / (float)(o.foN + 1); o.fo++; const float s = std::sin(1.5707963f * f), c = std::cos(1.5707963f * f); a *= c / std::sqrt(1 + 2 * o.rho * s * c); } }
                o.g += (o.goal - o.g) * gc; o.pl += (o.plT - o.pl) * gc; o.pr += (o.prT - o.pr) * gc;
                float l = 0, r = 0; const double fl = std::floor(o.x); const long long xi = (long long)fl;
                if (o.x == fl && (o.step == 1 || o.step == -1)) { l = tileAt(A->L, xi); r = tileAt(A->R, xi); }
                else {
                    const float* t = sb.taps(band, o.x - fl); const long long b0 = xi - (dsp::SincBank::ZC - 1);
                    if (A->live) for (int k = 0; k < dsp::SincBank::TAPS; k++) { const size_t w = (size_t)((b0 + k) & lm); l += t[k] * A->L[w]; r += t[k] * A->R[w]; }
                    else if (b0 >= 0 && b0 + dsp::SincBank::TAPS <= (long long)A->L.size()) { const float *pL = &A->L[(size_t)b0], *pR = &A->R[(size_t)b0]; for (int k = 0; k < dsp::SincBank::TAPS; k++) { l += t[k] * pL[k]; r += t[k] * pR[k]; } }
                }
                o.x += o.step; const size_t w = (size_t)((out + i) & mask); yL[w] += l * o.g * a * o.pl; yR[w] += r * o.g * a * o.pr;
            }
        }
    }
    // everything up to `till` (a count of the input's samples): choices fall exactly `lead` before their place, whatever the block
    void run(long long till) {
        while (out < till) {
            while (qn && q[qa].at - lead < out) { qa = (qa + 1) & 255; qn--; }   // too late (only at the very start)
            long long stop = till;
            if (qn) {
                const When e = q[qa]; const long long at = e.at - lead;
                if (at <= out) {
                    qa = (qa + 1) & 255; qn--; const double sp = span(); bool take = true;
                    if (!e.hit) { if ((double)(e.at - lastAt) < .4 * sp) take = false; for (int i = 0; i < qn && take; i++) { const When& f = q[(qa + i) & 255]; if (f.at - e.at > (long long)std::min(.35 * sp, W - .011 * sr)) break;   // hits further on are not told yet
                         if (f.hit) take = false; } }
                    else if (e.at - lastAt < (long long)(.02 * sr) && lastHit) take = false;
                    if (take) { if (e.hit) { edge[edgeAt] = e.at - (long long)(.001 * sr); edgeAt = (edgeAt + 1) & 7; } decide(e.at, e.k, e.hit); lastAt = e.at; lastHit = e.hit; } continue;
                }
                stop = std::min(stop, at);
            }
            const int n = (int)std::min<long long>(stop - out, 256); voices(n); for (int i = 0; i < n; i++, out++) { const size_t w = (size_t)(out & (M - 1)); sumY[w] = sumY[(size_t)((out - 1) & (M - 1))] + heard(kY, yL[w], yR[w]); }
        }
    }
    bool lastHit = false;

    static double svLow(Lr& s, int k, double x, double g) {   // one Butterworth low pass, state-variable
        constexpr double r = 1.4142135623730951; double &a = s.z[2 * k], &b = s.z[2 * k + 1]; const double d = 1 / (1 + g * (g + r)), hp = (x - (g + r) * a - b) * d, bp = g * hp + a, lp = g * bp + b; a = g * hp + bp; b = g * bp + lp; return lp;
    }
    static double svHigh(Lr& s, int k, double x, double g) {
        constexpr double r = 1.4142135623730951; double &a = s.z[2 * k], &b = s.z[2 * k + 1]; const double d = 1 / (1 + g * (g + r)), hp = (x - (g + r) * a - b) * d, bp = g * hp + a, lp = g * bp + b; a = g * hp + bp; b = g * bp + lp; return hp;
    }

    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (lastPv != pv) apply();
        if (!begun) { begun = true; now = 0; out = -lat + E; }
        const int kp0 = keyPos;
        for (int d = 0; d < n;) { const int m = std::min(n - d, 512); winShift = d; keyPos = kp0 + d; part(L + d, R + d, oL + d, oR + d, m); d += m; }
        keyPos = kp0;
    }
    void part(const float* L, const float* R, float* oL, float* oR, int n) {
        const long long first = now; hear(L, R, n); run(now - lat + E); const int mask = M - 1; double pkO = 0;
        const double kt = keepHz > 0 ? 1 : 0, mix = !A || (from == Track && !keyL) ? 0 : this->mix;   // no tiles yet: the sound itself
        for (int i = 0; i < n; i++) {
            const long long d = first + i - lat, y = d + E; float x = 0, z = 0, yl = 0, yr = 0;
            if (d >= 0) { x = inL[(size_t)(d & mask)]; z = inR[(size_t)(d & mask)]; yl = yL[(size_t)(d & mask)]; yr = yR[(size_t)(d & mask)]; }
            long long a0 = d - E, b0 = y - 1; for (long long e : edge) { if (e <= d && e > a0) a0 = e; if (e > d && e - 1 < b0) b0 = e - 1; }
            double T = 0, Y = 0; if (b0 >= 0) { const size_t a = (size_t)((std::max(0LL, a0) - 1) & mask), b = (size_t)(b0 & mask); const double w = 1.0 / (double)(b0 - a0 + 1); T = std::max(0.0, sumT[b] - sumT[a]) * w; Y = std::max(0.0, sumY[b] - sumY[a]) * w; }
            const double raw = std::sqrt(T / (Y + 1e-9)); rhythmS += (rhythm - rhythmS) * sm; if (std::fabs(rhythm - rhythmS) < 1e-5) rhythmS = rhythm; double g = std::min(4.0, raw); if (rhythmS < 1) g = std::pow(g + 1e-6, rhythmS);
            if (kt > 0 && keepOn == 0) keepAt = std::max(20.0, keepHz);   // it comes in at its place and glides from then on
            if (kt > 0 && keepAt != keepHz) { keepAt += (std::max(20.0, keepHz) - keepAt) * sm; if (std::fabs(keepAt - keepHz) < .01) keepAt = keepHz; svG = 3.141592653589793 * keepAt / sr; svG += svG * svG * svG / 3; }
            gain += (g - gain) * gSm; mixS += (mix - mixS) * sm; wideS += (width - wideS) * sm; keepOn += (kt - keepOn) * sm;
            if (std::fabs(mix - mixS) < 1e-5) mixS = mix; if (std::fabs(width - wideS) < 1e-5) wideS = width; if (std::fabs(kt - keepOn) < 1e-5) keepOn = kt;
            double wl = yl * gain, wr = yr * gain; if (wideS != 1) { const double m = .5 * (wl + wr), s = .5 * (wl - wr) * wideS; wl = m + s; wr = m - s; }
            if (keepOn > 0) {   // Keep lows: under this place the sound itself, above it the tiles (4th-order Linkwitz-Riley)
                const double a = svLow(lo[0], 1, svLow(lo[0], 0, x, svG), svG), b = svLow(lo[1], 1, svLow(lo[1], 0, z, svG), svG), c = svHigh(hw[0], 1, svHigh(hw[0], 0, wl, svG), svG), e = svHigh(hw[1], 1, svHigh(hw[1], 0, wr, svG), svG);
                wl += keepOn * (a + c - wl); wr += keepOn * (b + e - wr);
            }
            pkO = std::max(pkO, std::max(std::fabs(wl), std::fabs(wr)));
            if (mixS == 0) { oL[i] = x; oR[i] = z; } else {   // the two are strangers: as loud half way as at the ends (less so where Keep lows gives both the same)
                double c = mixS == 1 ? 1 : 1 / std::sqrt(mixS * mixS + (1 - mixS) * (1 - mixS)); c = 1 + (c - 1) * (1 - .6 * keepOn);
                oL[i] = (float)(c * (x + mixS * (wl - x))); oR[i] = (float)(c * (z + mixS * (wr - z)));
            }
        }
        rep[2] = std::max(rep[2] * .97f, (float)pkO); if (keepHz <= 0 && keepOn == 0) { std::memset(lo, 0, sizeof lo); std::memset(hw, 0, sizeof hw); }
    }
    void flushTiny() override { for (dsp::Biquad* k : {kT, kY}) for (int i = 0; i < 4; i++) k[i].flushState(); for (auto* s : {lo, hw}) for (int c = 0; c < 2; c++) for (double& x : s[c].z) z(x); z(gain); }
    // [target's brightness 0..1, its level 0..1, output peak, hits so far (mod 4096), six times {cell on the wall or -1, gain}, six
    // numbers of 24 bits: which of the wall's 140 cells hold a tile]
    int drRead(float* o, uint32_t& seq) const override {
        std::memcpy(o, rep, sizeof(float) * 16); o[0] = (float)cl((tb - 7) / 6, 0, 1); o[1] = (float)cl((tl + 60) / 54, 0, 1); o[3] = (float)(hitCount & 4095);
        uint32_t w[6] = {0}; if (A) for (int i = 0; i < A->n; i++) if (A->sum[(size_t)i] > 0) w[A->cell[(size_t)i] / 24] |= 1u << (A->cell[(size_t)i] % 24);
        for (int i = 0; i < 6; i++) o[16 + i] = (float)w[i]; seq = rs; return 22;
    }
};

}  // namespace tala
}  // namespace al
