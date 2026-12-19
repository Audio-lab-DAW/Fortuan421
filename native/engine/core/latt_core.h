// Lattice ('latt'), task LTC (19 Dec 2026, Ilja: "start all 3 of them"; contract docs/physical-devices.md section 4): a
// mass-spring grid, the shared sound core of the instrument (native/instruments/latt.cpp) and the effect (dev_latt.h).
// The web engine plays the same samples: index.html's latCore (tools/edits/lat/lat_core.js) is this file line for line; any
// change here goes there too. Check: tools/native-lab/lat_check.py (in ci_local).
//
// The grid: masses on a Square, Rectangle 2:1, Circle or String (1D) grid (8x8 .. 24x24; the string has 2N points), each joined
// to its 4 (2) neighbours by springs. K is the grid's Laplacian with the edge rule (a Fixed edge pulls to 0, a Free edge does
// not pull, Clamped one side: only the left side pulls). Each sample (explicit finite differences, Bilbao's stiff membrane):
//   (1 + s0) u+ = 2u - (1 - s0) u- - a0 u - l2 K u - m2 K(K u) - s1 (K u - K u-) + force at the strike
// l2: tension, m2: stiffness (Stiffness moves the highest modes up: membrane ... plate), s0: Decay of the lowest mode, s1: High
// damping (the highest mode dies 10^(3 x High damping) times faster). The lowest mode is tuned exactly to the note (its
// eigenvalue D1 per shape x grid x edge is in DT, tools/native-lab/lat_geom.py); the stability limit (a0 + l2 Dm + m2 Dm^2 +
// 2 s1 Dm < 4, Dm the highest eigenvalue) is kept with a margin: a note too high for the grid is lowered and reported.
// Free edges: a weak anchor a0 and a force with no net push (the grid does not drift away).
// Collisions: Rattle picks a share of the points (a fixed shuffle) that hit a limit Gap away: Snare wires (below, the hits make
// a sizzle of noise), Loose plate (both sides, bounces), Sitar buzz (below, soft), Chain (both sides, each link its own gap).
// Maths: kexp / kcos of our own (no library function in the sound: the web engine gives the same bits in any browser).
// Exciters: Mallet (a raised cosine, width from Hardness and velocity), Pluck (3 ms of filtered noise), Bow (friction at the
// strike point while the key is held), Audio (the input), plus Noise (dB) while held. Two pick-ups (Pick-up x, y, Width) read
// the grid's speed. Voices 1..4 (each its own grid; the oldest fades in 3 ms). Effect mode: one voice at Key note rung by the
// input, Mix against the dry sound.
// Display report (64 numbers): [0] voices, [1] newest Hz, [2] shape, [3] columns, [4] rows, [5] note lowered (1), [6] rattle hits
// since the last report, [7] exciting, [8..56] 7 x 7 heights of the newest voice (-9 outside a round grid), [57] its largest.
// Real-time rules: fixed arrays only; settings read at block starts when something changed; no allocation, lock or file access
// in render().
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>

namespace al {
namespace latt {

constexpr double kPi = 3.14159265358979323846;
constexpr int kV = 4, kMaxP = 577, kBlk = 32, kDrN = 64, kIn = 8192, kNPar = 21;
constexpr double kBudget = 3.9;
static const char* const kGrids[] = {"8x8", "12x12", "16x16", "24x24"};
static const int kGSide[] = {8, 12, 16, 24};
static const char* const kShapes[] = {"Square", "Rectangle 2:1", "Circle", "String (1D)"};
static const char* const kEdges[] = {"Fixed", "Free", "Clamped one side"};
static const char* const kRTypes[] = {"Snare wires", "Loose plate", "Sitar buzz", "Chain"};
static const char* const kExcs[] = {"Mallet", "Pluck", "Bow", "Audio"};
static const char* const kModes[] = {"Instrument", "Effect"};
static const char* const kHifis[] = {"Off", "On"};
// Hi-Fi: the grid runs at twice the rate and a 7-tap half-band filter brings it back (cleaner rattle and high notes; twice the work)
static const double HB[7] = {-0.0322, 0, 0.2822, 0.5, 0.2822, 0, -0.0322};
// the lowest mode (D1, the smallest eigenvalue above 0) and the highest (Dm) of K for each shape x grid x edge
static const double DT[4][4][3][2] = {
    {{{0.241229517, 7.75877048}, {0.152240935, 7.69551813}, {0.0340538006, 7.71270352}}, {{0.11623273, 7.88376727}, {0.0681483474, 7.86370331}, {0.0157705974, 7.86901797}},
     {{0.0681076013, 7.9318924}, {0.0384294392, 7.92314112}, {0.00905615485, 7.92542796}}, {{0.0315411947, 7.96845881}, {0.0171102773, 7.96577945}, {0.0041092145, 7.96646975}}},
    {{{0.50258077, 7.49741923}, {0.152240935, 7.26197263}, {0.0340538006, 7.27915802}}, {{0.256178629, 7.74382137}, {0.0681483474, 7.66390246}, {0.0157705974, 7.66921713}},
     {{0.154668559, 7.84533144}, {0.0384294392, 7.80932963}, {0.00905615485, 7.81161646}}, {{0.0738869625, 7.92611304}, {0.0171102773, 7.91474138}, {0.0041092145, 7.91543168}}},
    {{{0.285265592, 7.71473441}, {0.189121382, 7.65148711}, {0.0738532772, 7.68517723}}, {{0.143018271, 7.85698173}, {0.0899768224, 7.83519727}, {0.0368353587, 7.8465703}},
     {{0.0792208385, 7.92077916}, {0.0496223779, 7.91199493}, {0.0204370434, 7.9164941}}, {{0.0381136834, 7.96188632}, {0.0232182692, 7.95911551}, {0.00991048459, 7.96052028}}},
    {{{0.0340538006, 3.9659462}, {0.0384294392, 3.96157056}, {0.00905615485, 3.96385739}}, {{0.0157705974, 3.9842294}, {0.0171102773, 3.98288972}, {0.0041092145, 3.98358003}},
     {{0.00905615485, 3.99094385}, {0.00963054666, 3.99036945}, {0.00233554634, 3.99066327}}, {{0.0041092145, 3.99589079}, {0.00428215352, 3.99571785}, {0.00104886191, 3.99580565}}}};
// the force scale per shape x grid: a medium hit moves the grid about 1 (the Gap's unit)
static const double GN[4][4] = {{.98, 1.72, 2.96, 5.9}, {.63, 1.21, 1.97, 3.82}, {.83, 1.57, 2.62, 4.97}, {.38, .54, .71, 1.02}};
// the knobs: key, min, max, default (the page's PAR, same order)
struct Par { const char* key; double lo, hi, def; };
static const Par PAR[kNPar] = {{"tens", 0, 100, 50}, {"stiff", 0, 100, 20}, {"loss", .01, 10, .8}, {"hiloss", 0, 100, 40}, {"rattle", 0, 100, 0}, {"gap", 0, 100, 30},
    {"sx", 0, 100, 30}, {"sy", 0, 100, 40}, {"px", 0, 100, 70}, {"py", 0, 100, 60}, {"hard", 0, 100, 50}, {"bpres", 0, 100, 50}, {"bspd", 0, 100, 50},
    {"noise", -90, 0, -90}, {"pwid", 0, 100, 50}, {"voices", 1, 4, 2}, {"tune", -36, 36, 0}, {"fine", -100, 100, 0}, {"knote", 0, 127, 48}, {"mix", 0, 100, 100},
    {"gain", -24, 12, 0}};
enum { P_TENS, P_STIFF, P_LOSS, P_HILOSS, P_RATTLE, P_GAP, P_SX, P_SY, P_PX, P_PY, P_HARD, P_BPRES, P_BSPD, P_NOISE, P_PWID, P_VOICES, P_TUNE, P_FINE, P_KNOTE, P_MIX, P_GAIN };

inline double clampd(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline long lroundJs(double x) { return x < 0 ? -(long)std::floor(-x + 0.5) : (long)std::floor(x + 0.5); }   // as the page's Math.round
// exp and cos of our own (plain arithmetic, the same bits as the page's kexp / kcos in every browser; correct to about 1e-15)
constexpr double LN2H = 0.6931471803691238, LN2L = 1.9082149292705877e-10, IL2 = 1.4426950408889634;
inline double kexp(double x) {
    if (x < -700) return 0;
    if (x > 700) x = 700;
    const double k = std::floor(x * IL2 + .5), r = x - k * LN2H - k * LN2L; double p = 1;
    for (int i = 17; i >= 1; i--) p = 1 + r * p / i;
    double s = 1; if (k > 0) for (int i = 0; i < k; i++) s *= 2; else for (int i = 0; i < -k; i++) s *= .5;
    return p * s;
}
inline double kcos(double x) {
    const double t = 2 * kPi, k = std::floor(x / t + .5), r = x - k * t, r2 = r * r; double p = 1;
    for (int i = 30; i >= 2; i -= 2) p = 1 - r2 * p / (i * (i - 1));
    return p;
}
inline double kpow10(double x) { return kexp(x * 2.302585092994046); }
inline double kpow2(double x) { return kexp(x * 0.6931471805599453); }
inline double softLimit(double x, double knee, double ceil) {
    const double a = std::fabs(x); if (a <= knee) return x;
    const double room = ceil - knee, over = a - knee, y = knee + room * over / (over + room); return x < 0 ? -y : y;
}
// a note name as the page's list writes it ('C3' = 48, 'A#-1' = 10): its number, or -1
inline int noteOfName(const char* s) {
    if (!s || !*s) return -1;
    static const int base[7] = {9, 11, 0, 2, 4, 5, 7};   // A B C D E F G
    if (*s < 'A' || *s > 'G') return -1;
    int n = base[*s - 'A']; s++;
    if (*s == '#') { n++; s++; }
    int sg = 1; if (*s == '-') { sg = -1; s++; }
    if (*s < '0' || *s > '9') return -1;
    int o = 0; while (*s >= '0' && *s <= '9') { o = o * 10 + (*s - '0'); s++; }
    if (*s) return -1;
    const int m = n + (sg * o + 1) * 12; return m < 0 || m > 127 ? -1 : m;
}
template <size_t N> int nameIdx(const char* const (&L)[N], const std::string& s) { for (size_t i = 0; i < N; i++) if (s == L[i]) return (int)i; return -1; }

// xorshift32: the same numbers as the page's
struct Rng {
    uint32_t s = 0x9E3779B9u;
    void seed(uint32_t x) { s = x ? x : 0x9E3779B9u; }
    uint32_t next() { uint32_t x = s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; s = x; return x; }
    double uni() { return next() / 4294967296.0; }
    double white() { return next() / 2147483648.0 - 1; }
};

struct Voice {
    bool on, held; int note; long long born; double vel; int fade, fadeN;
    double ua[kMaxP], ub[kMaxP], la[kMaxP], lb[kMaxP]; int cur;
    double l2, m2, sa, a0, s1, inv, c1, fN, oN, hz; int cap;
    long eK, eW; double eA, eLp, bEnv, nEnv, sz, hpL, pk; long quiet; long hits;
};
inline void clearVoice(Voice& v) {   // a new voice (as the page's new Voice()): every number 0 except these
    std::memset(&v, 0, sizeof v);
    v.note = 60; v.vel = 1; v.fadeN = 1; v.sa = 1; v.inv = 1; v.c1 = 1;
}
inline void clearGrid(Voice& v) { for (int i = 0; i < kMaxP; i++) { v.ua[i] = v.ub[i] = v.la[i] = v.lb[i] = 0; } }

class Core {
public:
    Core() { for (int k = 0; k < kNPar; k++) vals_[k] = PAR[k].def; v_ = new Voice[kV]; std::memset(drV, 0, sizeof drV); }
    ~Core() { delete[] v_; }
    Core(const Core&) = delete;
    Core& operator=(const Core&) = delete;
    float drV[kDrN]; uint32_t drSeq = 0;
    double pm = 1;   // the pitch factor (bend, vibrato): the instrument's pmFn at each block start; 1 in the web engine and the effect
    double (*pmFn)(void*) = nullptr; void* pmCtx = nullptr;

    void prepare(double sr) { sr_ = sr; reset(); }
    void reset() {
        for (int i = 0; i < kV; i++) clearVoice(v_[i]);
        dcL_ = dcR_ = 0; rng_.seed(0x1A771CE5u); count_ = 0; blk_ = 0; dirty_ = true; repN_ = 0; pm = 1; pmU_ = 1; had_ = 0; drSeq = 0;
        std::memset(inBuf_, 0, sizeof inBuf_); inW_ = inR_ = 0; clearHb(); gKey_ = -1; rKey_ = -1; readAll();
    }
    // a knob by its key (clamped to its range); false: not a knob of Lattice
    bool setNum(const std::string& key, double x) {
        if (!std::isfinite(x)) return false;
        for (int k = 0; k < kNPar; k++) if (key == PAR[k].key) { vals_[k] = clampd(x, PAR[k].lo, PAR[k].hi); dirty_ = true; return true; }
        return setSelIdx(key, x);
    }
    // a switch by its name ("Circle") or its place (a number)
    bool setText(const std::string& key, const std::string& s) {
        int i = -1;
        if (key == "grid") { if ((i = nameIdx(kGrids, s)) >= 0) grA_ = i; }
        else if (key == "gshape") { if ((i = nameIdx(kShapes, s)) >= 0) shA_ = i; }
        else if (key == "edge") { if ((i = nameIdx(kEdges, s)) >= 0) edA_ = i; }
        else if (key == "rtype") { if ((i = nameIdx(kRTypes, s)) >= 0) rtA_ = i; }
        else if (key == "exc") { if ((i = nameIdx(kExcs, s)) >= 0) exA_ = i; }
        else if (key == "mode") { if ((i = nameIdx(kModes, s)) >= 0) moA_ = i; }
        else if (key == "hifi") { if ((i = nameIdx(kHifis, s)) >= 0) hqA_ = i; }
        else if (key == "knote") { if ((i = noteOfName(s.c_str())) >= 0) vals_[P_KNOTE] = i; }
        else return false;
        dirty_ = true; return true;
    }
    bool setSelIdx(const std::string& key, double x) {
        const double f = std::floor(x);
        if (key == "grid") grA_ = (int)clampd(f, 0, 3);
        else if (key == "gshape") shA_ = (int)clampd(f, 0, 3);
        else if (key == "edge") edA_ = (int)clampd(f, 0, 2);
        else if (key == "rtype") rtA_ = (int)clampd(f, 0, 3);
        else if (key == "exc") exA_ = (int)clampd(f, 0, 3);
        else if (key == "mode") moA_ = (int)clampd(f, 0, 1);
        else if (key == "hifi") hqA_ = (int)clampd(f, 0, 1);
        else return false;
        dirty_ = true; return true;
    }
    void forceEffect() { moA_ = 1; dirty_ = true; }
    void touch() { dirty_ = true; }

    void noteOn(int pitch, double vel) {
        update(); if (!(vel > 0)) { noteOff(pitch); return; }
        if (mo_ == 1) return;
        const int poly = (int)lroundJs(clampd(vals_[P_VOICES], 1, 4)); int live = 0; Voice* slot = nullptr;
        for (int i = 0; i < kV; i++) if (v_[i].on && v_[i].fade == 0) live++;
        if (live >= poly) {
            Voice* old = nullptr;
            for (int i = 0; i < kV; i++) { Voice& v = v_[i]; if (v.on && v.fade == 0 && (!old || v.born < old->born)) old = &v; }
            if (old) old->fade = old->fadeN = std::max(1, (int)(.003 * ir_));
        }
        for (int i = 0; i < kV; i++) if (!v_[i].on) { slot = &v_[i]; break; }
        if (!slot) for (int i = 0; i < kV; i++) { Voice& v = v_[i]; if (!slot || (v.fade > 0 && (slot->fade == 0 || v.fade < slot->fade))) slot = &v; }
        clearGrid(*slot); slot->cur = 0;
        start(*slot, pitch, vel);
    }
    void noteOff(int pitch) { update(); if (mo_ == 1) return; for (int i = 0; i < kV; i++) { Voice& v = v_[i]; if (v.on && v.held && v.note == pitch) v.held = false; } }
    void allOff() { for (int i = 0; i < kV; i++) { Voice& v = v_[i]; if (v.on) { v.held = false; v.fade = v.fadeN = std::max(1, (int)(.003 * ir_)); } } }
    void input(const float* x, int n) { for (int i = 0; i < n; i++) { inBuf_[inW_ & (kIn - 1)] = x[i]; inW_++; } }
    bool wantsInput() const { return ex_ == 3 || exA_ == 3 || moA_ == 1; }
    int voices() const { int n = 0; for (int i = 0; i < kV; i++) if (v_[i].on) n++; return n; }
    void quiet() { for (int i = 0; i < kV; i++) v_[i].on = false; dcL_ = dcR_ = 0; }
    double loss() const { return vals_[P_LOSS]; }

    // writes n frames (the instrument and the effect call this between their events)
    void render(float* L, float* R, int n) {
        double o[2];
        for (int i = 0; i < n; i++) {
            if (blk_ == 0) blockStart();
            double inx = 0;
            if (ex_ == 3 && inR_ < inW_) { inx = inBuf_[inR_ & (kIn - 1)]; inR_++; }
            double sl, sr2;
            if (!hq_) { o[0] = 0; o[1] = 0; for (int k = 0; k < kV; k++) if (v_[k].on) tick(v_[k], inx, o); sl = o[0]; sr2 = o[1]; }
            else {
                for (int s = 0; s < 2; s++) {
                    o[0] = 0; o[1] = 0; for (int k = 0; k < kV; k++) if (v_[k].on) tick(v_[k], inx, o);
                    for (int j = 6; j > 0; j--) { hbL_[j] = hbL_[j - 1]; hbR_[j] = hbR_[j - 1]; } hbL_[0] = o[0]; hbR_[0] = o[1];
                }
                sl = 0; sr2 = 0; for (int j = 0; j < 7; j++) { sl += HB[j] * hbL_[j]; sr2 += HB[j] * hbR_[j]; }
            }
            dcL_ += .0005 * (sl - dcL_); dcR_ += .0005 * (sr2 - dcR_);
            double yl = sl - dcL_, yr = sr2 - dcR_;
            if (!std::isfinite(yl) || !std::isfinite(yr)) { emergency(); yl = yr = 0; }
            if (mo_ == 1) { yl = inx + mix_ * (yl - inx); yr = inx + mix_ * (yr - inx); }
            L[i] = (float)softLimit(yl, .9, 1); R[i] = (float)softLimit(yr, .9, 1); count_++;
            if (++blk_ == kBlk) { blk_ = 0; blockEnd(); }
        }
    }

private:
    // ---- settings ----
    double sr_ = 48000, vals_[kNPar];
    int grA_ = 1, shA_ = 0, edA_ = 0, rtA_ = 0, exA_ = 0, moA_ = 0, hqA_ = 0, hq_ = 0; bool dirty_ = true; double ir_ = 48000, hbL_[7] = {}, hbR_[7] = {};
    void clearHb() { for (int j = 0; j < 7; j++) { hbL_[j] = 0; hbR_[j] = 0; } }
    int gr_ = 1, sh_ = 0, ed_ = 0, rt_ = 0, ex_ = 0, mo_ = 0, gKey_ = -1; long rKey_ = -1;
    int C_ = 1, R_ = 1, n_ = 0, nr_ = 0, si_ = 0, ns_ = 0, pL_ = 0, pR_ = 0, knote_ = 48;
    double D1_ = 1, Dm_ = 4, tens_ = 50, stiff_ = 0, loss_ = 1, hiloss_ = 0, rattle_ = 0, gap_ = 0, hard_ = 50, bpres_ = 0, bspd_ = 0, ng_ = 0, pwid_ = 0;
    double tune_ = 0, fine_ = 0, mix_ = 1, gain_ = 1, gTh_ = 1, aHp_ = 0, szD_ = 0, bAi_ = 0, bRc_ = 0, nAi_ = 0, nRc_ = 0;
    int nb_[4 * kMaxP]; double deg_[kMaxP]; int gx_[kMaxP], gy_[kMaxP], map_[48 * 48], rp_[kMaxP]; double rg_[kMaxP]; int sp_[5]; double sw_[5];
    // ---- state ----
    Voice* v_ = nullptr;
    double dcL_ = 0, dcR_ = 0, pmU_ = 1, inBuf_[kIn];
    uint64_t inW_ = 0, inR_ = 0;
    Rng rng_; long long count_ = 0; int blk_ = 0, repN_ = 0, had_ = 0;

    // the grid: active points, their 4 neighbours (missing ones point at the zero slot n), and the spring count (a fixed edge counts)
    void geometry() {
        const int sh = sh_, N = kGSide[gr_], ed = ed_; int C = N, R = N;
        if (sh == 3) { C = 2 * N; R = 1; } else if (sh == 1) { R = N / 2; }
        C_ = C; R_ = R; int n = 0;
        for (int y = 0; y < R; y++) for (int x = 0; x < C; x++) {
            const double dx = x + .5 - C / 2.0, dy = y + .5 - R / 2.0; const bool ok = sh != 2 || dx * dx + dy * dy <= (C / 2.0) * (C / 2.0);
            map_[y * C + x] = ok ? n : -1; if (ok) { gx_[n] = x; gy_[n] = y; n++; }
        }
        n_ = n; const int dn = sh == 3 ? 2 : 4; static const int DX[4] = {-1, 1, 0, 0}, DY[4] = {0, 0, -1, 1};
        for (int i = 0; i < n; i++) {
            const int x = gx_[i], y = gy_[i]; double d = 0;
            for (int k = 0; k < 4; k++) {
                int j = n;
                if (k < dn) {
                    const int xx = x + DX[k], yy = y + DY[k];
                    if (xx >= 0 && xx < C && yy >= 0 && yy < R && map_[yy * C + xx] >= 0) { j = map_[yy * C + xx]; d += 1; }
                    else if (ed == 0 || (ed == 2 && x < C / 2.0 && (DX[k] == -1 || sh == 2))) d += 1;
                }
                nb_[4 * i + k] = j;
            }
            deg_[i] = d;
        }
        D1_ = DT[sh][gr_][ed][0]; Dm_ = DT[sh][gr_][ed][1];
        for (int k = 0; k < kV; k++) clearGrid(v_[k]);
    }
    // the nearest active point to (fx, fy) in 0..1
    int near(double fx, double fy) const {
        const int C = C_, R = R_, x = (int)lroundJs(fx * (C - 1)), y = (int)lroundJs(fy * (R - 1));
        if (map_[y * C + x] >= 0) return map_[y * C + x];
        int b = 0; double bd = 1e30;
        for (int i = 0; i < n_; i++) { const double dx = gx_[i] - x, dy = gy_[i] - y, d = dx * dx + dy * dy; if (d < bd) { bd = d; b = i; } }
        return b;
    }
    // the rattling points: a fixed shuffle, the first Rattle share of the points; Chain gives each link its own gap
    void rattlers() {
        const int n = n_; Rng r; r.seed(0xC0111DE5u);
        for (int i = 0; i < n; i++) rp_[i] = i;
        for (int i = n - 1; i > 0; i--) { const int j = (int)(r.next() % (uint32_t)(i + 1)), t = rp_[i]; rp_[i] = rp_[j]; rp_[j] = t; }
        nr_ = (int)lroundJs(rattle_ * .5 * n);
        for (int i = 0; i < n; i++) rg_[i] = rt_ == 3 ? .5 + r.uni() : 1;
    }
    void readAll() {
        hq_ = hqA_; ir_ = sr_ * (hq_ ? 2 : 1); const double sr = ir_;
        gr_ = grA_; sh_ = shA_; ed_ = edA_; rt_ = rtA_; ex_ = exA_; mo_ = moA_; if (mo_ == 1) ex_ = 3;
        const int gk = gr_ * 100 + sh_ * 10 + ed_ + hq_ * 1000; if (gk != gKey_) { gKey_ = gk; geometry(); rKey_ = -1; clearHb(); }
        tens_ = vals_[P_TENS]; stiff_ = vals_[P_STIFF] / 100; loss_ = vals_[P_LOSS]; hiloss_ = vals_[P_HILOSS] / 100; rattle_ = vals_[P_RATTLE] / 100; gap_ = vals_[P_GAP] / 100;
        hard_ = vals_[P_HARD]; bpres_ = vals_[P_BPRES] / 100; bspd_ = vals_[P_BSPD] / 100; ng_ = vals_[P_NOISE] > -89.5 ? kpow10(vals_[P_NOISE] / 20) : 0; pwid_ = vals_[P_PWID] / 100;
        tune_ = vals_[P_TUNE]; fine_ = vals_[P_FINE]; knote_ = (int)lroundJs(vals_[P_KNOTE]); mix_ = vals_[P_MIX] / 100; gain_ = kpow10(vals_[P_GAIN] / 20);
        const long rk = (long)gKey_ * 1000 + lroundJs(rattle_ * 200) + (long)rt_ * 500000; if (rk != rKey_) { rKey_ = rk; rattlers(); }
        gTh_ = .03 + gap_ * std::sqrt(gap_);
        si_ = near(vals_[P_SX] / 100, vals_[P_SY] / 100);
        // the strike's neighbours share the force more with a soft mallet
        const int s = si_; const double soft = .5 * (1 - hard_ / 100); sp_[0] = s; sw_[0] = 1; int ns = 1;
        for (int k = 0; k < 4; k++) { const int j = nb_[4 * s + k]; if (j < n_) { sp_[ns] = j; sw_[ns] = soft; ns++; } }
        ns_ = ns;
        double ws = 0; for (int k = 0; k < ns; k++) ws += sw_[k];
        for (int k = 0; k < ns; k++) sw_[k] /= ws;
        const double pw = pwid_ * .3, ppx = vals_[P_PX] / 100, ppy = vals_[P_PY] / 100; pL_ = near(clampd(ppx - pw, 0, 1), ppy); pR_ = near(clampd(ppx + pw, 0, 1), ppy);
        aHp_ = 1 - kexp(-2 * kPi * 2500 / sr); szD_ = kexp(-1 / (.004 * sr));
        bAi_ = 1 / (.02 * sr); bRc_ = kexp(-1 / (.03 * sr)); nAi_ = 1 / (.01 * sr); nRc_ = kexp(-1 / (.05 * sr));
    }
    double noteHz(int n) const { return 440 * kpow2((n - 69 + tune_ + fine_ / 100) / 12) * kpow2((tens_ - 50) / 50); }
    // the per-note part: tension and stiffness from the note, the stability limit, the force and output scales
    void design(Voice& v) {
        const double sr = ir_, D1 = D1_, Dm = Dm_; double f = noteHz(v.note) * pm; if (f > .2 * sr) f = .2 * sr;
        // losses: the lowest mode dies in Decay, the highest High damping times faster (s1 is the frequency-dependent part, kept stable)
        const double g1 = 6.907755 / (loss_ * sr), gm = g1 * kpow10(3 * hiloss_); double s1 = 2 * (gm - g1) / (Dm - D1); if (s1 > .4 / Dm) s1 = .4 / Dm;
        double s0 = g1 - .5 * s1 * D1; if (s0 < 0) s0 = 0;
        const double As1 = s1 * D1, w0 = 2 * kPi * f / sr, q = std::sqrt((1 + s0) * (1 - s0 - As1));
        const double A1 = 2 - As1 - 2 * kcos(w0) * q, a0 = ed_ == 1 ? .01 * A1 : 0, Ap = A1 - a0, sg = 8 * stiff_ * stiff_ * D1 / Dm;
        double l2 = Ap / (D1 * (1 + sg)), m2 = l2 * sg / D1; const double top = l2 * Dm + m2 * Dm * Dm, room = kBudget - a0 - 2 * s1 * Dm; v.cap = 0;
        if (top > room) { const double c = room / top; l2 *= c; m2 *= c; v.cap = 1; }
        const double Ae = a0 + l2 * D1 + m2 * D1 * D1, cw = clampd((2 - Ae - As1) / (2 * q), -1, 1); v.hz = std::acos(cw) * sr / (2 * kPi);
        v.l2 = l2; v.m2 = m2; v.a0 = a0; v.s1 = s1; v.inv = 1 / (1 + s0); v.c1 = 1 - s0;
        const double sa = std::sqrt(Ae); v.sa = sa; v.fN = sa * GN[sh_][gr_] * (hq_ ? .5 : 1); v.oN = .2 / sa;
    }
    void start(Voice& v, int note, double vel) {
        v.on = true; v.held = true; v.note = note; v.vel = vel; v.born = count_; v.fade = 0; v.pk = 0; v.quiet = 0; v.sz = 0; v.hits = 0;
        design(v);
        const double h = clampd(hard_ + (vel - .7) * 40, 0, 100); long W = lroundJs(ir_ * (4e-4 + 6e-3 * (1 - h / 100) * (1 - h / 100))); if (W < 2) W = 2;
        v.eK = 0; v.eW = ex_ == 0 ? W : ex_ == 1 ? lroundJs(.003 * ir_) : 0; v.eA = (.3 + .7 * vel); v.eLp = 0; v.bEnv = 0; v.nEnv = 0;
    }
    void update() {
        if (!dirty_) return;
        dirty_ = false; const int og = gKey_, om = mo_; readAll();
        if (gKey_ != og || mo_ != om) { for (int i = 0; i < kV; i++) v_[i].on = false; return; }
        // effect mode: a new Note (or a played note) retunes the ringing surface
        if (mo_ == 1 && v_[0].on) v_[0].note = knote_;
        for (int i = 0; i < kV; i++) if (v_[i].on) design(v_[i]);
    }
    void blockStart() {
        update();
        if (pmFn) pm = pmFn(pmCtx);
        if (mo_ == 1 && !v_[0].on) { Voice& v = v_[0]; clearGrid(v); v.cur = 0; start(v, knote_, 1); }
        const bool pmc = pm != pmU_; if (pmc) for (int i = 0; i < kV; i++) if (v_[i].on) design(v_[i]);
        pmU_ = pm;
    }
    // one sample of one voice: the force at the strike, the grid step, the collisions, the two pick-ups
    inline void tick(Voice& v, double inx, double* o) {
        const int n = n_; const int* nb = nb_; const double* deg = deg_;
        double* u = v.cur ? v.ub : v.ua; double* up = v.cur ? v.ua : v.ub; double* Lc = v.cur ? v.lb : v.la; double* Lp = v.cur ? v.la : v.lb;
        double F = 0; const int ex = ex_, si = si_;
        if (v.eK < v.eW) { if (ex == 0) F = (1 - kcos(2 * kPi * v.eK / v.eW)) * v.eA * .5; else { v.eLp += (.15 + .8 * hard_ / 100) * (rng_.white() - v.eLp); F = v.eLp * v.eA * 2; } v.eK++; }
        if (ex == 2) {
            if (v.held) { v.bEnv += bAi_; if (v.bEnv > 1) v.bEnv = 1; } else v.bEnv *= bRc_;
            if (v.bEnv > 1e-6) { const double dv = (.05 + bspd_) * v.bEnv - (u[si] - up[si]) / v.sa; F += (.05 + .95 * bpres_) * v.bEnv * 2 * dv * .07 / (.0049 + dv * dv) * (hq_ ? 10 : 5); }
        } else if (ex == 3) F += inx * 2;
        if (ng_ > 0) { if (v.held) { v.nEnv += nAi_; if (v.nEnv > 1) v.nEnv = 1; } else v.nEnv *= nRc_; if (v.nEnv > 1e-6) F += rng_.white() * ng_ * v.nEnv * .5; }
        u[n] = 0; Lc[n] = 0;
        for (int i = 0; i < n; i++) { const int b = 4 * i; Lc[i] = deg[i] * u[i] - u[nb[b]] - u[nb[b + 1]] - u[nb[b + 2]] - u[nb[b + 3]]; }
        const double l2 = v.l2, m2 = v.m2, a0 = v.a0, s1 = v.s1, inv = v.inv, c1 = v.c1;
        // the step (positions past +-8 are held there: never a blow-up)
        if (m2 > 0) {
            for (int i = 0; i < n; i++) {
                const int b = 4 * i; const double x = u[i], lc = Lc[i], mm = deg[i] * lc - Lc[nb[b]] - Lc[nb[b + 1]] - Lc[nb[b + 2]] - Lc[nb[b + 3]];
                double y = (2 * x - c1 * up[i] - a0 * x - l2 * lc - m2 * mm - s1 * (lc - Lp[i])) * inv; if (y > 8) y = 8; else if (y < -8) y = -8; up[i] = y;
            }
        } else for (int i = 0; i < n; i++) { const double x = u[i], lc = Lc[i]; double y = (2 * x - c1 * up[i] - a0 * x - l2 * lc - s1 * (lc - Lp[i])) * inv; if (y > 8) y = 8; else if (y < -8) y = -8; up[i] = y; }
        if (F != 0) {
            const double g = F * v.fN * inv;
            for (int k = 0; k < ns_; k++) { const int j = sp_[k]; double y = up[j] + g * sw_[k]; if (y > 8) y = 8; else if (y < -8) y = -8; up[j] = y; }
            if (ed_ == 1) { const double z = g / n; for (int i = 0; i < n; i++) up[i] -= z; }
        }
        // the collisions: up is the new position now
        const int nr = nr_; double sz = 0;
        if (nr > 0) {
            const int rt = rt_; const double th = gTh_;
            for (int k = 0; k < nr; k++) {
                const int i = rp_[k]; const double x = up[i], g = th * rg_[i];
                if (rt == 0 || rt == 2) { if (x < -g) { const double q = -g - x; up[i] = -g + (rt == 0 ? .2 : .6) * q; if (rt == 0) sz += q; v.hits++; } }
                else { const double a = std::fabs(x); if (a > g) { const double q = a - g, s = x < 0 ? -1 : 1; up[i] = s * (g - (rt == 1 ? .5 : .3) * q); sz += (rt == 1 ? .3 : .6) * q; v.hits++; } }
            }
        }
        v.sz = v.sz * szD_ + sz; double hs = 0;
        if (v.sz > 1e-7) { const double w = rng_.white(); v.hpL += aHp_ * (w - v.hpL); hs = (w - v.hpL) * v.sz * .3; }
        const double oN = v.oN, yl = (up[pL_] - u[pL_]) * oN + hs, yr = (up[pR_] - u[pR_]) * oN + hs;
        v.cur ^= 1;
        const double pa = std::fabs(yl) + std::fabs(yr); if (pa > v.pk) v.pk = pa;
        double g = gain_;
        if (v.fade > 0) { g *= (double)v.fade / v.fadeN; if (--v.fade == 0) { v.on = false; return; } }
        o[0] += g * yl; o[1] += g * yr;
    }
    void blockEnd() {
        for (int i = 0; i < kV; i++) {
            Voice& v = v_[i]; if (!v.on) continue;
            const bool exciting = v.eK < v.eW || (ex_ == 2 && v.bEnv > 1e-6) || (ng_ > 0 && v.nEnv > 1e-6) || mo_ == 1;
            if (v.pk < 1e-6) v.quiet += kBlk; else v.quiet = 0;
            v.pk = 0;
            if (!exciting && v.quiet > 4096) v.on = false;
        }
        repN_ += kBlk;
        if (repN_ >= sr_ / 30) { repN_ = 0; const int n = voices(); if (n || had_) { had_ = n ? 1 : 0; report(); } }
    }
    void report() {
        Voice* nv = nullptr; int n = 0;
        for (int i = 0; i < kV; i++) if (v_[i].on) { n++; if (!nv || v_[i].born > nv->born) nv = &v_[i]; }
        float* d = drV; for (int k = 0; k < kDrN; k++) d[k] = 0;
        d[0] = (float)n; d[2] = (float)sh_; d[3] = (float)C_; d[4] = (float)R_;
        if (nv) {
            d[1] = (float)nv->hz; d[5] = (float)nv->cap; d[6] = (float)nv->hits; d[7] = nv->eK < nv->eW || nv->bEnv > .01 || mo_ == 1 ? 1.f : 0.f; nv->hits = 0;
            const double* u = nv->cur ? nv->ub : nv->ua; double mx = 0;
            for (int j = 0; j < 7; j++) for (int i = 0; i < 7; i++) {
                int k;
                if (R_ == 1) { const int x = (int)lroundJs((double)(j * 7 + i) * (C_ - 1) / 48); k = map_[x]; }
                else { const int x = (int)lroundJs((double)i * (C_ - 1) / 6), y = (int)lroundJs((double)j * (R_ - 1) / 6); k = map_[y * C_ + x]; }
                const double h = k >= 0 ? u[k] : -9; d[8 + j * 7 + i] = (float)h; if (k >= 0 && std::fabs(h) > mx) mx = std::fabs(h);
            }
            d[57] = (float)mx;
        }
        drSeq++;
    }
    void emergency() { for (int i = 0; i < kV; i++) { clearGrid(v_[i]); v_[i].sz = 0; } dcL_ = dcR_ = 0; clearHb(); }
};

}  // namespace latt
}  // namespace al
