// Black Hole ('bhole'), task BH2 (lane BH2, the engine side): an effect built only in 421Thalamus (no web version; the web engine
// lets the sound through). It makes long sounds short: each band of the sound falls into the "horizon" after its attack, on its
// own time, so the texture stays while the tail is swallowed. Contract: docs/black-hole-device.md (ids, ranges, defaults in
// section 4). Exact DSP: docs/black-hole-dsp.md (lane BH1; it wins over the contract's starting values).
//
// Steps (docs/lanes/bh2-next.md): E1 the collapse core in Live: the detector ladder (dsp 1.2), the two-pass exact bank
// (1.3), the control law (1.4) with Mass, Depth, Sense, Stable orbit, Texture, Horizon (with sync), Plunge, Edge, Grain, the
// tidal times (1.5); triggers Onsets, Grid, Sidechain (the key input, as the Ducker) and Both; Mix, Level, Listen. Every other id
// of the contract is read and clamped already (S below) and acts from its step on (E2 Redshift, Tidal smear and tear, Spin;
// E3 Photon ring, Disk, Hawking, Orbit, Freeze, White hole; E4 Space; E5 Deep, Morph, the display report).
// E2 and E3a (this, in line with BH1's runs 2 and 3, docs/black-hole-dsp.md 2.2 and 3.2 to 3.6): the fall bank. Each raw band of
// pass 1 goes into its own line, read by a head that falls behind (Redshift way B: pitch and time sink together; Tear detunes the
// bands + and - in turn; Dilate is how far a head may fall behind before it jumps forward by whole periods, in phase). A trigger
// starts a new head at delay 0 (the attack is never touched). Dim is a gain inside the band's gain; Smear a small extra lag per
// band. r' = 1 - Mass (1 - r) is what all of this reads. Spin turns each band's falling share on an equal-power circle (Kepler:
// faster near the horizon; Doppler: a lag and a beam gain; Haas: the far ear a little later); Heat saturates per band at its own
// level; Turbulence moves each band's gain and lag slowly at random. All of it is weighted by the band's fall weight, which is
// exactly 0 while the band is kept. The heads' sum goes through pass 2 as before. Listen Swallowed plays each raw band x (1 - G).
//
// E3c: Freeze (dsp 2.3: a looped grain per band, Hang under the band's peak, sinking over Linger) and White hole (2.4: the sound
// runs late by a look-ahead of up to 500 ms, reported as latency; each hit swells along the mirrored fall and stops dead).
// E4: Space, the reverb (dsp 4, dev_blackhole_space.h), placed Before, After or on Hawking (4.8), crossed at equal power.
// E5a: the tuned defaults of dsp 5.1 (Redshift 12, Bend 1.0, Fade 13.6 dB); Morph as dsp 5.2 (numbers move to State B's,
// whole-number knobs rounded, switches and notes take B's from 50 %); a switch that moves the sound at once (Place, Blueshift,
// Direction, To output 2) changes at the bottom of a 10 ms dip, never a click; the display report (drRead, 56 numbers).
//
// E5b: Quality Deep (dsp 1.6, 2.5; dev_blackhole_deep.h): the Live path with fourth-root band gains, then an STFT 1024 / 256
// whose Grain bin groups (8 to 256) run the control law per hop with the other half (sqrt of their gain); onsets come from the
// Live detector through a look of N / 4. Everything else (ring, ghosts, Orbit, Hawking, the dry sound) is delayed by N, and N
// is reported as latency. Deep works with Polarity Black; with White the device runs Live (not prototyped by BH1).
// A switch into Deep holds the output down for N frames at the bottom of the dip (the rings are kept warm in Live).
// Real-time rules: no allocation, locks or system calls in process() (all state is fixed arrays sized for 24 bands; settings are
// read only when a new message arrived, pv); every knob moves through a smoother; tiny values are flushed in every recursive state.
//
// How a call runs (24 Dec 2026, "Make Black Hole and Quasar lighter"; the output is the one-sample-at-a-time form's, bit for
// bit). A chunk of up to 32 frames: its input and the detector ladder first (they depend on nothing that follows), then frame by
// frame the followers and the triggers of all bands. The sound itself is made in pieces (sound()), each ending just before the
// next trigger or control step: between two of those every band runs on its own, so a piece goes through band by band with the
// band's state in registers, two bands or the two channels in one (al_v2.h). A dip (a rebuild, a switch) runs frame by frame.
#pragma once
#include "../../dsp/al_biquad.h"
#include "../../dsp/al_v2.h"
#include "device.h"
#include "../../dsp/al_dsp.h"
#include "dev_blackhole_space.h"
#include "dev_blackhole_deep.h"
#include <array>
#include <vector>
#include <cstring>

namespace al {
namespace bh2 {

using namespace al::dsp;
#if defined(__GNUC__) || defined(__clang__)
#define BH_INLINE inline __attribute__((always_inline))
#else
#define BH_INLINE inline
#endif
constexpr int kMaxK = 24;          // Live: min(Grain, 24) bands (dsp 1.3)
constexpr int kShapeN = 257;       // the fall's shape table (dsp 1.5)

// the shared biquad, its corner kept between 5 Hz and 0.45 x the rate: a Butterworth low or high pass, a band pass with its peak at 1
struct Bq : Biquad {
    void make(double f, double sr, bool hp) { f = clampd(f, 5.0, sr * 0.45); shape(hp ? highpass(f, 0.70710678118654752, sr) : lowpass(f, 0.70710678118654752, sr)); }
    void makeBp(double f, double Q, double sr) { shape(bandpass(clampd(f, 5.0, sr * 0.45), Q, sr)); }
    double t(double x) { return run(x); }   // no flush here: process() runs under flush-to-zero (NodeFloatState)
};

// two biquads side by side (two lanes, each with its own coefficients): the two channels of the sound bank (same coefficients),
// or the low and high pass of one detector stage. Every one of them is a Butterworth low or high pass, so b2 = b0 and
// b1 = 2 b0 (low) or -2 b0 (high), exactly: the runs below use that
struct Bq2 {
    V2 b0 = {1, 1}, b1 = {0, 0}, a1 = {0, 0}, a2 = {0, 0}, z1 = {0, 0}, z2 = {0, 0};
    void make(int l, const Bq& q) { b0[l] = q.b0; b1[l] = q.b1; a1[l] = q.a1; a2[l] = q.a2; }
    void reset() { z1 = z2 = v2(0); }
};

// the note values of the contract ('1/1' .. '1/64') and the sync kinds, in beats
inline double noteBeats(const JValue& v, double def) {
    if (v.t != JValue::String) return def;
    const std::string& s = v.s;
    if (s == "1/1") return 4; if (s == "1/2") return 2; if (s == "1/4") return 1; if (s == "1/8") return 0.5;
    if (s == "1/16") return 0.25; if (s == "1/32") return 0.125; if (s == "1/64") return 0.0625; return def;
}
inline double syncMul(const JValue& v) {
    if (v.t != JValue::String) return 1;
    const std::string& s = v.s;
    if (s == "Dotted" || s == "dotted") return 1.5; if (s == "Triplet" || s == "triplet") return 2.0 / 3; return 1;
}
inline bool syncFree(const JValue& v, bool def) {
    if (v.t != JValue::String) return def;
    return v.s == "Free" || v.s == "free";
}

// every id of the contract (section 4), clamped to its range; numbers in the contract's own units
struct S {
    // Mass
    double mass = 60, depth = -90, sense = 6, hold = 20, tex = 80;
    // Horizon
    double hor = 180; bool hfree = true; double hbeats = 0.5;
    double plunge = 70, edge = 50;
    int trig = 0;                 // 0 Onsets, 1 Grid, 2 Sidechain, 3 Both (Onsets + Grid)
    double gbeats = 0.5; bool white = false;
    // Freeze
    double hang = -90, linger = 2;
    // Redshift
    double shift = 12, bend = 1.0, dim = 50, dilate = 30; bool blue = false;
    // Tidal
    double tilt = 0, tstr = 1, smear = 20, tear = 0;
    // Spin
    double spin = 0, srate = 0.5; bool sfree = true; double sbeats = 1; double kepler = 50, dopp = 30, swid = 100; int sdir = 1;
    // Disk
    int grain = 32; double heat = 0, turb = 10; bool deep = false;
    // Photon ring
    double ring = 0; int orbits = 0; double pgap = 40, pfade = 13.6, glow = 0;
    // Hawking
    double hawk = -90, htemp = 50, hdel = 0; bool hdfree = true; double hdbeats = 1; bool hout = false;
    // Orbit
    double cap = 0, oper = 250; bool ofree = false; double obeats = 0.5; double odec = 6, insp = 0;
    // Space
    double sp = 0; int place = 1; double curve = 50, expn = 60, pdel = 0; bool pdfree = true; double pdbeats = 0.5;
    double lo = 0, hi = 0, res = 0, drift = 20, drate = 0.5, loop = 0; bool shold = false, smute = false;
    // Global
    int listen = 0;               // 0 All, 1 Kept, 2 Swallowed
    double mix = 100, level = 0, morph = 0;
    bool dshow = true;            // E5: the display report is made only while the page shows the panel (p.dshow, default on)
};
// E5: the switches that move the sound at once; a change (by hand or by Morph crossing 50 %) waits for the bottom of a 10 ms dip
struct Sw { int place = 1, sdir = 1; bool blue = false, hout = false; };
inline Sw swOf(const S& s) { Sw w; w.place = s.place; w.sdir = s.sdir; w.blue = s.blue; w.hout = s.hout; return w; }
inline void swTo(S& s, const Sw& w) { s.place = w.place; s.sdir = w.sdir; s.blue = w.blue; s.hout = w.hout; }
inline bool swDiff(const Sw& a, const Sw& b) { return a.place != b.place || a.sdir != b.sdir || a.blue != b.blue || a.hout != b.hout; }

// tanh to about 1e-4 inside +-4.97 (a rational form), exactly +-1 outside: Heat's saturation (dsp 3.5) without a library call
inline double bhTanh(double x) {
    if (x > 4.97) return 1; if (x < -4.97) return -1;
    const double x2 = x * x;
    return x * (135135 + x2 * (17325 + x2 * (378 + x2))) / (135135 + x2 * (62370 + x2 * (3150 + x2 * 28)));
}
// e^y for |y| under about 1.5 (10^(dB / 20) of Turbulence and the beam, at most 12 dB) to about 1e-6: e^(y/4) by Taylor, squared twice
inline double bhExp(double y) {
    const double z = 0.25 * y, e4 = 1 + z * (1 + z * (0.5 + z * (1.0 / 6 + z * (1.0 / 24 + z * (1.0 / 120 + z * (1.0 / 720)))))), e2 = e4 * e4;
    return e2 * e2;
}
inline V2 bhTanh2(V2 x) {   // both lanes; the same bits
    const V2 x2 = x * x, y = x * (v2(135135) + x2 * (v2(17325) + x2 * (v2(378) + x2))) / (v2(135135) + x2 * (v2(62370) + x2 * (v2(3150) + x2 * v2(28))));
    return sel2(gt2(x, v2(4.97)), v2(1), sel2(lt2(x, v2(-4.97)), v2(-1), y));
}
// sin on 0 .. pi/2 to about 6e-8 (Taylor to x^11): the Spin circle's pan law per sample, the same rounding for Left and Right
inline double bhSin(double x) {
    const double x2 = x * x;
    return x * (1 + x2 * (-1.0 / 6 + x2 * (1.0 / 120 + x2 * (-1.0 / 5040 + x2 * (1.0 / 362880 + x2 * (-1.0 / 39916800))))));
}
inline V2 bhExp2(V2 y) {
    const V2 z = v2(0.25) * y, e4 = v2(1) + z * (v2(1) + z * (v2(0.5) + z * (v2(1.0 / 6) + z * (v2(1.0 / 24) + z * (v2(1.0 / 120) + z * v2(1.0 / 720)))))), e2 = e4 * e4;
    return e2 * e2;
}
inline V2 bhSin2(V2 x) {
    const V2 x2 = x * x;
    return x * (v2(1) + x2 * (v2(-1.0 / 6) + x2 * (v2(1.0 / 120) + x2 * (v2(-1.0 / 5040) + x2 * (v2(1.0 / 362880) + x2 * v2(-1.0 / 39916800))))));
}

struct BlackHole : Processor {
    RenderContext& c;
    double sr;
    S s;
    int lastPv = -1;
    // the bank (dsp 1.2 and 1.3)
    int K = 24, Kwant = 24;
    double edges[kMaxK - 1] = {0}, fc[kMaxK] = {0}, pos[kMaxK] = {0};
    Bq2 det[kMaxK - 1][2];                         // the detector ladder (mono, measuring only): lane 0 low pass, lane 1 high pass, two in series
    Bq2 p1[kMaxK - 1], p2[kMaxK - 1];              // the two passes, lane = channel
    // the control law per band (dsp 1.4)
    double cAtt[kMaxK] = {}, cRel[kMaxK] = {}, cClose[kMaxK] = {};
    double e[kMaxK], sl[kMaxK], pk[kMaxK], gt[kMaxK], qt[kMaxK], q[kMaxK], r[kMaxK], tidal[kMaxK];   // band gain G = q^2 (Dim included)
    double qr[kMaxK], qd[kMaxK], lagC[kMaxK], lagD[kMaxK], fwC[kMaxK], fwD[kMaxK], rhoC[kMaxK], rhoD[kMaxK], rhoP[kMaxK], lagP[kMaxK], ctlDt = 1;   // tuning: qt, the Smear / Turbulence lag, the Orbit feed weight and the head's ratio reached in a straight line
    // over one control step; the ratio and the lag start at the new value and go on along the last step's slope, as
    // BH1's per-sample law does (a staircase in the read point was zipper noise above 4 kHz: centroid up to 2 x BH1's reference)
    int kCtl = 8, ctl = 0; bool anyTrig = false;   // the control step: every kCtl samples (about 170 us), at once on a trigger
    double arr[kMaxK]; long long tOwn[kMaxK], tTrig[kMaxK], now = 0; bool ext[kMaxK];   // arr: the frame (a whole number) the band's last trigger reached the sound; own onset and trigger: the frame they came at
    static constexpr double kLong = 1099511627776.0;   // 2^40 frames: 'never'
    double since(int b) const { return (double)now - arr[b]; }
    double arrMax = 0, detMax = 0;   // the newest of arr and of detLast
    long long ownLast = -(1LL << 40);   // the newest own onset of any band
    double cUp = 0, cDown = 0, cOpen = 0, thr = 0;
    long lockN = 0, linkWin = 0, spanWin = 0, minPeak = 0; int linkCount = 3, reach = 3;
    // the fall's shape (dsp 1.5): three curves, blended by Plunge
    double tExp[kShapeN], tLin[kShapeN], tFall[kShapeN];
    // smoothed knobs
    Smoother sFloor, sTex, sHold, sHor, sPlunge, sP, sMix, sLevel, sKept, sSwal, sSpin, sWid, sHeat;
    // the grid and the key
    double gridIdx = NAN; double keyE = 0, keyS = 0, cKeyA = 0, cKeyR = 0; long keyLock = 0;
    // Grain changes: the bank is rebuilt under a short dip (5 ms out, 5 ms in), never a click
    int fadeLeft = 0, fadeLen = 240; bool rebuildPending = false;
    // read-outs (the display report comes with E5)
    long triggers = 0; double redNow = 0; long splices = 0;
    long long lastCtl = 0; bool snapCtl = true; int nTrig = 0;

    // ---- the fall bank (dsp 2.2): per band and input channel a line of the raw band of pass 1, read by two heads A and B ----
    std::vector<float> ln[kMaxK]; long lnMask = 0, lnW = 0; double lnMax = 0;   // left and right in turn; the first kGuard frames once more after the end, so a read never wraps
    static constexpr long kGuard = 3;
    double DA[kMaxK], DB[kMaxK], rho[kMaxK], rhoB[kMaxK], per[kMaxK], Wk[kMaxK], cents[kMaxK];
    double oA[kMaxK][2] = {}, oB[kMaxK][2] = {};    // the lags on top of the head's delay, per output channel (Smear, Doppler, Haas, Turbulence)
    int fk[kMaxK] = {}; long ft[kMaxK] = {}; double fLa[kMaxK] = {}, fLb[kMaxK] = {}; bool bLive[kMaxK] = {}, pendOut[kMaxK] = {};
    double Dcap = 480, ms5 = 240, ms05 = 24, ms025 = 12;
    // dsp 3.2 and 3.3: r' (Mass scales the depth of the fall), the fall weight ws (raw and smoothed), the spin phase per band
    double rP[kMaxK], wsRaw[kMaxK], ws[kMaxK], sph[kMaxK], sS[kMaxK], sZ[kMaxK], rotC[kMaxK], rotS[kMaxK], fSp[kMaxK], fRot[kMaxK];
    double lagS[kMaxK], dopA[kMaxK], haasA[kMaxK], midT[kMaxK], mid[kMaxK], hk[kMaxK], beamF[kMaxK], dirK[kMaxK], tLag[kMaxK] = {}; bool spinRest = false;
    // dsp 3.5 Heat: a peak follower per band; 3.6 Turbulence: a slow random value per band (the same on every render)
    double hen[kMaxK], cHen[kMaxK];
    uint32_t tSeed[kMaxK]; double tLast[kMaxK], tNew[kMaxK], tProg[kMaxK], tN[kMaxK];
    double cMid = 0;
    // ---- E3b: Photon ring (dsp 3.7), Hawking (3.8), Orbit and Inspiral (3.9) ----
    std::vector<float> rgL, rgR, hwL, hwR, obL, obR; long rgMask = 0, hwMask = 0, obMask = 0, xW = 0;
    Smoother sRingE, sFade, sOrb, sGap, sGlow, sHawk, sHdel, sTau, sCap, sOper, sFb, sAll;
    Bq glowF[2]; double glowHz = -1, win8 = 384, win32 = 1536;
    Bq hhp[2]; double hTauC = -1, hEnv = 0, cHu = 0, cHd = 0, hNorm = 1, nHp[2] = {0, 0}, nLp[2] = {0, 0}, nHx[2] = {0, 0}, cNh = 0, cNl = 0; uint32_t hSeed[2] = {421u, 4242u};
    bool hOn = false, rOn = false, oOn = false;
    bool oDead = false; long oQuietW = 0;   // task NB: the Orbit loop cleared under -160 dB
    double oD = 0, oDold = 0, oGold = 0, oGnew = 1, oMg = 1, oMgT = 1, oTc = 0, oP0 = 0, oLive = 0, c10 = 0, oFeed[2] = {0, 0};
    long long oT0 = 0, lastTrigNow = -(1LL << 40); bool oMerged = false;
    double ringA[2] = {0, 0};
    long hawkN = 0; double hawkLvl = 0, orbLvl = 0; bool exAct = false; long exQuiet = 0;
    double cR[kMaxK] = {}, cD[kMaxK] = {}, cPe[kMaxK] = {}, cG[kMaxK], cDim[kMaxK], cLg[kMaxK], cWs[kMaxK], cTx[kMaxK] = {}, cTe[kMaxK]; int cEp[kMaxK] = {}, epoch = 1;   // the control step's cache per band
    // ---- E3c: Freeze (dsp 2.3): per band a grain (raw, per channel) looped by two readers, Hang dB under the band's peak ----
    std::vector<float> gz[kMaxK][2]; long gzCap = 0;
    double L0[kMaxK] = {}, fzPk[kMaxK] = {}, gN[kMaxK] = {}, gRate[kMaxK] = {}, gRmul[kMaxK] = {}, gDim[kMaxK] = {}, gPh[kMaxK] = {}, gEnv[kMaxK] = {}, gDec[kMaxK] = {};
    long gL[kMaxK] = {}, gT[kMaxK] = {}, gEnd[kMaxK] = {}, gFd[kMaxK] = {}; bool fzTaken[kMaxK] = {};
    double hangG = 0, frzLvl = 0, ms10 = 480, iMs10 = 1.0 / 480, iMs5 = 1.0 / 240, gIL[kMaxK] = {}; bool fzOn = false; int nGhost = 0;
    // ---- E3c: White hole (dsp 2.4): the sound runs laCur samples late; the detector hears it first. Onsets wait in a queue per
    // band until the sound reaches them; the next one tells each band how far its swell has come ----
    static constexpr int kQ = 32;
    long laCur = 0, laWant = 0; bool whiteCur = false, modePending = false;
    std::vector<float> dlyL, dlyR; long dlyMask = 0, dlyW = 0;
    long long qT[kMaxK][kQ]; bool qO[kMaxK][kQ]; int wqH[kMaxK] = {}, qN[kMaxK] = {};
    double detLast[kMaxK]; double Tcur = 1, closeS[kMaxK] = {};
    double Ik[kMaxK][kShapeN];
    // ---- E4: Space, the reverb (dsp 4); Place Before, After or Hawking (4.8) ----
    BhSpace spc; Smoother sSp; bool spRun = false;
    // AGC 6: Smear, Turbulence, Doppler and Mass glide (20 ms) before they reach the read lags; AGC 7: Inspiral's gain change fades
    Smoother sSmr, sTrb, sDop, sMs; double kSmr = 0, kTrb = 0, kDop = 0, kMs = 0, cM[kMaxK] = {}, ogX = 0, ogLast = 1, ogK = 0;
    double lastBpm = 0, ikKey[6] = {-1e300, 0, 0, 0, 0, 0};
    // ---- E5: switches wait for the dip; the display report (contract 4, docs/black-hole-display.md: 56 numbers, a window of
    // about 21 ms; the meter thread reads the last one) ----
    // ---- E5b: Deep ----
    BhDeep dp; bool deepCur = false; int gCur = 0; long dipHold = 0;
    static constexpr int kDq = 8;
    long long dqT[kMaxK][kDq] = {}; int dqH[kMaxK] = {}, dqN[kMaxK] = {}; bool bTrig[kMaxK] = {};
    double ge[BhDeep::kMaxG], gsl[BhDeep::kMaxG], gpk[BhDeep::kMaxG], gq[BhDeep::kMaxG], gTid[BhDeep::kMaxG];
    double gcA[BhDeep::kMaxG], gcR[BhDeep::kMaxG], gcC[BhDeep::kMaxG]; long long gsince[BhDeep::kMaxG]; bool gext[BhDeep::kMaxG]; int gBand[BhDeep::kMaxG];
    double hUp = 0, hDown = 0, hOpen = 1;
    Sw swNew; bool swPending = false; double plR = 1;   // plR: Space fades in at its new Place over 10 ms
    // ---- task BH2 (QS2 T6): the identity path. Mass 0, Space off and quiet, no Photon ring, Hawking, Orbit, Freeze, White or
    // Deep, no dip: the output is the input times Level, bit for bit (measured). Once that has held for 0.1 s of sound, a block
    // runs only the detector ladder (so onsets, the display and a later fall stay right) and skips both passes, the heads, the
    // extras and Space. Any message (or a tempo change) leaves it at once; leaving clears the newest 150 ms of the lines. A switch
    // to White within the line's length after leaving stays silent until its look-ahead holds fresh sound (as on a fresh start) ----
    bool idOn = false; long idN = 0; long long idLeftAt = -(1LL << 40);
    bool noOnsets = false;   // set by an owner whose notes are the only trigger (Quasar): the detector's slow level is left out
    bool oFeedOn = false;   // Orbit hears the falling sound in this piece
    bool idCalm() const {
        return s.mass == 0 && kMs == 0 && !sMs.moving() && sHor.v >= 1e29 && s.sp == 0 && sSp.v == 0 && !spRun && !exAct && exQuiet == 0
            && oLive <= 1e-9 && !fzOn && nGhost == 0 && laCur == 0 && !whiteCur && !deepCur && !s.deep && !s.white && fadeLeft <= 0
            && !rebuildPending && !modePending && !swPending && dipHold == 0 && plR >= 1 && s.listen != 2
            && !sKept.moving() && !sSwal.moving() && !sAll.moving() && !sMix.moving() && !sLevel.moving();
    }
    void idLeave() {
        idOn = false; idN = 0; lastCtl = now; gridIdx = NAN; idLeftAt = now;
        const long w = std::min<long>(lnMask + 1, (long)(0.150 * sr));
        for (int k = 0; k < K; k++) for (long j = 0; j < w; j++) putLine(k, lnW - j, v2(0));
        for (int i = 0; i < kMaxK - 1; i++) { p1[i].reset(); p2[i].reset(); }
    }
    // ---- the working arrays of one chunk (frame, then band; the raw bands: band, then frame) ----
    static constexpr int kChunk = 32;
    double xIn[kChunk][2], xSp[kChunk][2], spAh[kChunk], aBand[kChunk][kMaxK] = {};   // the input, the input after Space Before, Space's amount, each band's level
    V2 raw[kMaxK][kChunk];
    double qH[kChunk][kMaxK], wsH[kChunk][kMaxK], midH[kChunk][kMaxK], fwH[kChunk][kMaxK], daH[kChunk][kMaxK];   // q, the fall weight, the band's gain, the Orbit feed, the head
    struct Knobs { double d, tex, T, hold, pa, pe, spin, wid, heat, gridNext; bool trig; } kn[kChunk];
    double eH[kChunk][kMaxK]; const double* eN = e;   // the followers of the chunk; eN: the row of the frame at hand
    long long tChunk = 0; int segAt = 0; double dipNow = 1; bool spLate = false, idCand = false; float* outL = nullptr; float* outR = nullptr; int outAt = 0;
    static constexpr int kDrN = 56;
    float drV[kDrN] = {}; uint32_t drSeq = 0; long drC = 0, drWin = 1000; double flash = 0, flashPk = 0, cFlash = 0; long drTrig = 0; long long drLastTrig = -(1LL << 40), drGap = 1920;

    explicit BlackHole(RenderContext& cx) : c(cx), sr(cx.sampleRate) {
        buildShape(); for (double& v : cTe) v = 1;
        for (Smoother* m : {&sFloor, &sTex, &sPlunge, &sP, &sKept, &sSwal}) m->setTime(10, sr);
        sMix.setTime(5, sr); sLevel.setTime(5, sr); sHold.setTime(20, sr); sHor.setTime(20, sr); sSpin.setTime(20, sr); sWid.setTime(20, sr); sHeat.setTime(20, sr);
        fadeLen = std::max(16, (int)(0.005 * sr)); kCtl = std::max(1, (int)std::lround(sr / 6000));
        cUp = cof(0.015); cDown = cof(0.100); cKeyA = cof(0.001); cKeyR = cof(0.020); cOpen = cof(0.0005); thr = dbToGain(-66);
        lockN = steps(0.040); linkWin = steps(0.008); spanWin = steps(0.020);
        ms5 = 0.005 * sr; ms05 = 0.0005 * sr; ms025 = 0.00025 * sr;
        cMid = 1 - std::exp(-1.0 / std::max(1, kCtl));
        // the lines: 1.15 s (Dilate's 500 ms, Smear's 80 ms and the splice search; in White the 500 ms look-ahead and a swell
        // reading up to 500 ms ahead of it), sized here, never in process()
        long n = 1; while (n < (long)(1.15 * sr) + 64) n <<= 1; lnMask = n - 1; lnMax = (double)(n - 8);
        for (auto& v : ln) v.assign((size_t)(2 * (n + kGuard)), 0.0f);
        gzCap = (long)(0.13 * sr) + 64; for (auto& b : gz) for (auto& v : b) v.assign((size_t)gzCap, 0.0f);
        { long m = 1; while (m < (long)(0.5 * sr) + 64) m <<= 1; dlyMask = m - 1; dlyL.assign((size_t)m, 0.f); dlyR.assign((size_t)m, 0.f); }
        ms10 = 0.010 * sr; iMs10 = 1 / ms10; iMs5 = 1 / (0.005 * sr);
        for (int k = 0; k < kMaxK; k++) {
            hk[k] = k * 0.6180339887; hk[k] -= std::floor(hk[k]);
            tSeed[k] = (uint32_t)((uint64_t)k * 2654435761u + 12345u);
            tLast[k] = tNew[k] = tSeed[k] / 4294967296.0; tProg[k] = 0; tN[k] = tLast[k];
            nextTurb(k);
        }
        for (Smoother* m : {&sRingE, &sFade, &sOrb, &sGlow, &sHawk, &sCap, &sFb, &sAll}) m->setTime(20, sr);
        sGap.setTime(50, sr); sHdel.setTime(50, sr); sTau.setTime(30, sr); sOper.setTime(50, sr);
        win8 = 0.008 * sr; win32 = 0.032 * sr; c10 = 1 / (0.010 * sr); cHu = cof(0.005); cHd = cof(0.050);
        { long m = 1; while (m < (long)(0.62 * sr) + 64) m <<= 1; rgMask = m - 1; rgL.assign((size_t)m, 0.f); rgR.assign((size_t)m, 0.f); }
        { long m = 1; while (m < (long)(2.05 * sr) + 64) m <<= 1; hwMask = obMask = m - 1; hwL.assign((size_t)m, 0.f); hwR.assign((size_t)m, 0.f); obL.assign((size_t)m, 0.f); obR.assign((size_t)m, 0.f); }
        spc.prepare(sr); sSp.setTime(20, sr);
        for (Smoother* m : {&sSmr, &sTrb, &sDop, &sMs}) m->setTime(20, sr);
        ogK = std::exp(-1.0 / (0.010 * sr));
        dp.prepare(sr);
        { const double fsH = sr / dp.H; hUp = 1 - std::exp(-1 / (0.015 * fsH)); hDown = 1 - std::exp(-1 / (0.100 * fsH)); hOpen = 1 - std::exp(-1 / (0.0005 * fsH)); }
        drWin = std::max(64L, (long)std::lround(sr / 48)); cFlash = std::exp(-1 / (0.12 * sr)); drGap = (long long)(0.040 * sr);
        build(24);
        resetBands();
    }
    // a 4-point Catmull-Rom read 'del' samples behind the newest of a ring line (whole numbers return the sample itself)
    static double rdv(const float* v, long mask, long w, double del, double mx) {
        del = clampd(del, 0, mx);
        const long ip = (long)del; const double f = del - ip; const long i0 = w - ip;
        const double p0 = v[i0 & mask];
        if (f == 0) return p0;
        const double p1 = v[(i0 - 1) & mask], p2 = v[(i0 - 2) & mask], pm = ip >= 1 ? (double)v[(i0 + 1) & mask] : p0;
        return p0 + 0.5 * f * (p1 - pm + f * (2 * pm - 5 * p0 + 4 * p1 - p2 + f * (3 * (p0 - p1) + p2 - pm)));
    }
    double cof(double t) const { return 1 - std::exp(-1 / (t * sr)); }   // dsp 1.4: c(t) = 1 - exp(-1 / (t fs))
    long steps(double secs) const { return std::max(1L, (long)std::lround(secs * sr)); }
    // a key reads on while this track is silent; long tails (Freeze's ghosts, Orbit) keep it running past the engine's 3 s of silence
    bool runsOnSilence() const override { return (keyL != nullptr && s.trig == 2) || nGhost > 0 || oLive > 1e-9 || (spRun && spc.quiet < (long)(0.5 * sr)); }
    void nextTurb(int k) { tLast[k] = tNew[k]; tSeed[k] = tSeed[k] * 1664525u + 1013904223u; tNew[k] = tSeed[k] / 4294967296.0; }

    // ---- the shape table (dsp 1.5) ----
    void buildShape() {
        const double e5 = std::exp(-5.0);
        for (int i = 0; i < kShapeN; i++) {
            const double u = (double)i / (kShapeN - 1);
            tExp[i] = (std::exp(-5 * u) - e5) / (1 - e5);
            tLin[i] = 1 - u;
            // free fall from rest: u(r) = (2 / pi) (acos(sqrt r) + sqrt(r (1 - r))), falling from u(1) = 0 to u(0) = 1; inverted by bisection
            double a = 0, b = 1;
            for (int it = 0; it < 60; it++) {
                const double m = 0.5 * (a + b), um = (2 / kPi) * (std::acos(std::sqrt(m)) + std::sqrt(m * (1 - m)));
                if (um > u) a = m; else b = m;
            }
            tFall[i] = i == 0 ? 1.0 : i == kShapeN - 1 ? 0.0 : 0.5 * (a + b);
        }
    }
    double shape(double u, double a) const {
        if (u <= 0) return 1; if (u >= 1) return 0;
        const double x = u * (kShapeN - 1); const int i = std::min(kShapeN - 2, (int)x); const double f = x - i;
        auto at = [&](const double* t) { return t[i] + (t[i + 1] - t[i]) * f; };
        return a <= 1 ? (1 - a) * at(tExp) + a * at(tLin) : (2 - a) * at(tLin) + (a - 1) * at(tFall);
    }

    // ---- the bank (dsp 1.2, 1.3): edges on the ERB-rate scale from 70 Hz to 14 kHz ----
    static double erb(double f) { return 21.4 * std::log10(1 + 0.00437 * f); }
    static double erbInv(double E) { return (std::pow(10.0, E / 21.4) - 1) / 0.00437; }
    void build(int k) {
        K = std::max(8, std::min(kMaxK, k));
        const double E0 = erb(70), E1 = erb(std::min(14000.0, sr * 0.45));
        for (int i = 0; i < K - 1; i++) edges[i] = std::min(erbInv(E0 + i * (E1 - E0) / (K - 2)), sr * 0.45);
        for (int b = 0; b < K; b++) {
            const double lo = b == 0 ? 0.6 * edges[0] : edges[b - 1];
            const double hi = b == K - 1 ? std::min(1.3 * edges[K - 2], 0.45 * sr) : edges[b];
            fc[b] = std::sqrt(lo * hi);
            pos[b] = (double)b / (K - 1);
            cAtt[b] = cof(clampd(0.35 / fc[b], 0.0002, 0.004));
            cRel[b] = cof(clampd(3 / fc[b], 0.003, 0.040));
            cClose[b] = cof(clampd(0.5 / fc[b], 0.004, 0.008));
            cHen[b] = cof(clampd(4 / fc[b], 0.005, 0.060));
            per[b] = sr / fc[b];
            Wk[b] = std::max(1.0, (double)std::lround(0.012 * fc[b])) * per[b];   // whole periods, about 12 ms
            tLag[b] = std::min(0.0015, 0.1 / fc[b]);
            beamF[b] = 1.5 + 3 * clampd(std::log2(fc[b] / 500) / 3, 0, 1);
            L0[b] = 2 * std::max(1.0, (double)std::lround(0.070 * fc[b] / 2)) * per[b];   // dsp 2.3: the grain's search length
            closeS[b] = clampd(0.5 / fc[b], 0.004, 0.008) * sr;
        }
        for (int i = 0; i < K - 1; i++) {
            Bq lp, hp; lp.make(edges[i], sr, false); hp.make(edges[i], sr, true);
            for (int j = 0; j < 2; j++) { det[i][j].make(0, lp); det[i][j].make(1, hp); det[i][j].reset(); }
            for (int ch = 0; ch < 2; ch++) { p1[i].make(ch, lp); p2[i].make(ch, hp); }
            p1[i].reset(); p2[i].reset();
        }
        linkCount = std::max(3, (K + 7) / 8); reach = (int)std::lround(K / 8.0);
        tidalTimes(); directions();
    }
    void directions() { for (int b = 0; b < kMaxK; b++) dirK[b] = s.sdir == 0 ? -1.0 : s.sdir == 1 ? 1.0 : (b & 1 ? -1.0 : 1.0); }
    void resetBands() {
        const double d = sFloor.v > 0 ? sFloor.v : 1;   // a band starts swallowed (at the floor)
        for (int b = 0; b < kMaxK; b++) {
            e[b] = sl[b] = pk[b] = 0; gt[b] = d; qt[b] = q[b] = qr[b] = std::sqrt(d); qd[b] = 0; r[b] = 0; ph[b] = 2;
            arr[b] = (double)now - kLong; tOwn[b] = tTrig[b] = now - (1LL << 40); ext[b] = false;
            DA[b] = DB[b] = 0; rho[b] = rhoB[b] = rhoC[b] = rhoP[b] = 1; rhoD[b] = 0; lagP[b] = 0; cents[b] = 0; fk[b] = 0; ft[b] = 0; bLive[b] = pendOut[b] = false;
            oA[b][0] = oA[b][1] = oB[b][0] = oB[b][1] = 0;
            rP[b] = 1; wsRaw[b] = ws[b] = 0; sph[b] = 0; sS[b] = 0; sZ[b] = 1; rotC[b] = 1; rotS[b] = 0; fSp[b] = 0; fRot[b] = -1;
            fwC[b] = fwD[b] = 0; lagS[b] = lagC[b] = lagD[b] = dopA[b] = haasA[b] = 0; midT[b] = mid[b] = 1; cEp[b] = 0; hen[b] = 1e-6;
            fzPk[b] = 0; fzTaken[b] = true; gL[b] = 0; gFd[b] = 0; wqH[b] = qN[b] = 0; detLast[b] = (double)now - kLong;
        }
        ownLast = now - (1LL << 40); arrMax = detMax = (double)now - kLong;
    }
    double ph[kMaxK];   // the band's fall clock (u of dsp 1.5)

    // ---- settings: read only when a message arrived (pv) or before the first block ----
    const JValue& at(const char* k) const { return p.at(k); }
    double num(const char* k, double def, double lo, double hi) const {
        const JValue& x = at(k);
        double v = x.t == JValue::Number ? x.n : x.t == JValue::Bool ? (x.b ? 1 : 0) : def;
        if (!std::isfinite(v)) v = def;
        // Morph (E5 completes it): every numeric knob moves toward State B's value
        if (s.morph > 0) { const JValue& b = at("b"); if (b.t == JValue::Object) { const JValue& y = b[k]; if (y.t == JValue::Number && std::isfinite(y.n)) v += (y.n - v) * s.morph / 100; } }
        return clampd(v, lo, hi);
    }
    // a switch: the value of p, or State B's from Morph 50 % on
    const JValue& sw(const char* k) const {
        if (s.morph >= 50) { const JValue& b = at("b"); if (b.t == JValue::Object) { const JValue& y = b[k]; if (y.t != JValue::Undefined && y.t != JValue::Null) return y; } }
        return at(k);
    }
    bool isStr(const char* k, const char* v) const { const JValue& x = sw(k); return x.t == JValue::String && x.s == v; }
    bool flag(const char* k) const { const JValue& x = sw(k); return Params::truthy(x) && !(x.t == JValue::String && (x.s == "0" || x.s == "false")); }

    void readSettings() {
        s.morph = 0; s.morph = num("morph", 0, 0, 100);
        s.mass = num("mass", 60, 0, 150); s.depth = num("depth", -90, -90, -6); s.sense = num("sense", 6, 1, 24);
        s.hold = num("hold", 20, 0, 500); s.tex = num("tex", 80, 0, 100);
        s.hor = num("hor", 180, 5, 4000); s.hfree = syncFree(sw("hsync"), true); s.hbeats = noteBeats(sw("hnote"), 0.5) * syncMul(sw("hsync"));
        s.plunge = num("plunge", 70, 0, 100); s.edge = num("edge", 50, 0, 100);
        s.trig = isStr("trig", "Grid") ? 1 : isStr("trig", "Sidechain") ? 2 : isStr("trig", "Both") ? 3 : 0;
        s.gbeats = noteBeats(sw("gnote"), 0.5) * syncMul(sw("gsync"));
        s.white = isStr("pol", "White");
        s.hang = num("hang", -90, -90, -12); s.linger = num("linger", 2, 0.1, 20);
        s.shift = num("shift", 12, 0, 36); s.bend = num("bend", 1.0, 0.25, 4); s.dim = num("dim", 50, 0, 100);
        s.dilate = num("dilate", 30, 0, 100); s.blue = flag("blue");
        s.tilt = num("tilt", 0, -100, 100); s.tstr = num("tstr", 1, 0, 4); s.smear = num("smear", 20, 0, 100); s.tear = num("tear", 0, 0, 100);
        s.spin = num("spin", 0, 0, 100); s.srate = num("srate", 0.5, 0.05, 12); s.sfree = syncFree(sw("ssync"), true);
        s.sbeats = noteBeats(sw("snote"), 1) * syncMul(sw("ssync")); s.kepler = num("kepler", 50, 0, 100); s.dopp = num("dopp", 30, 0, 100);
        s.swid = num("swid", 100, 0, 200); s.sdir = isStr("sdir", "Left") ? 0 : isStr("sdir", "Both") ? 2 : 1;
        s.grain = (int)std::lround(num("grain", 32, 8, 256)); s.heat = num("heat", 0, 0, 100); s.turb = num("turb", 10, 0, 100);
        s.deep = isStr("q", "Deep");
        s.ring = num("ring", 0, -12, 12); s.orbits = (int)std::lround(num("orbits", 0, 0, 6)); s.pgap = num("pgap", 40, 5, 250);
        s.pfade = num("pfade", 13.6, 3, 30); s.glow = num("glow", 0, 0, 100);
        s.hawk = num("hawk", -90, -90, 0); s.htemp = num("htemp", 50, 0, 100); s.hdel = num("hdel", 0, 0, 2000);
        s.hdfree = syncFree(sw("hdsync"), true); s.hdbeats = noteBeats(sw("hdnote"), 1) * syncMul(sw("hdsync")); s.hout = flag("hout");
        s.cap = num("cap", 0, 0, 100); s.oper = num("oper", 250, 20, 2000); s.ofree = syncFree(sw("osync"), false);
        s.obeats = noteBeats(sw("onote"), 0.5) * syncMul(sw("osync")); s.odec = num("odec", 6, 1, 24); s.insp = num("insp", 0, 0, 100);
        s.sp = num("sp", 0, 0, 100); s.place = isStr("place", "Before") ? 0 : isStr("place", "Hawking") ? 2 : 1;
        s.curve = num("curve", 50, -100, 100); s.expn = num("exp", 60, 0, 100); s.pdel = num("pdel", 0, 0, 2000);
        s.pdfree = syncFree(sw("pdsync"), true); s.pdbeats = noteBeats(sw("pdnote"), 0.5) * syncMul(sw("pdsync"));
        s.lo = num("lo", 0, -18, 12); s.hi = num("hi", 0, -18, 12); s.res = num("res", 0, 0, 100);
        s.drift = num("drift", 20, 0, 100); s.drate = num("drate", 0.5, 0.05, 10); s.loop = num("loop", 0, 0, 100);
        s.shold = flag("shold"); s.smute = flag("smute");
        s.listen = isStr("listen", "Kept") ? 1 : isStr("listen", "Swallowed") ? 2 : 0;
        s.mix = num("mix", 100, 0, 100); s.level = num("level", 0, -24, 12);
        { const JValue& x = at("dshow"); s.dshow = x.t == JValue::Undefined || x.t == JValue::Null || flag("dshow"); }
        epoch++;
    }
    double bpm() const { const double b = c.bpm; return b > 1 ? b : 120; }
    // the targets of the smoothed knobs (dsp 1.5)
    void targets(bool snap) {
        const double m = s.mass / 100, over = std::max(0.0, m - 1) / 0.5;
        const double d = dbToGain(s.depth * std::min(m, 1.0));
        const double tex = 1 - (1 - s.tex / 100) * std::min(m, 1.0);
        const double horS = s.hfree ? s.hor / 1000 : s.hbeats * 60 / bpm();
        const double T = m <= 0 ? 1e30 : std::max(1.0, horS * sr * (1 - 0.6 * over));
        const double hold = s.hold / 1000 * sr * (1 - over);
        const double pEdge = 1.5 * std::pow(3.0, (50 - s.edge) / 50);
        if ((T >= 1e29) != (sHor.v >= 1e29)) sHor.snap(T);   // AGC 5: Mass leaving 0 does not glide down from 'never'
        sFloor.set(d); sTex.set(tex); sHor.set(T); sHold.set(hold); sPlunge.set(s.plunge / 50); sP.set(pEdge);
        sMix.set(s.mix / 100); sLevel.set(dbToGain(s.level)); sSpin.set(s.spin / 100); sWid.set(s.swid / 100); sHeat.set(6 * s.heat / 100);
        sRingE.set(dbToGain(s.ring)); sFade.set(dbToGain(-s.pfade)); sOrb.set(s.orbits); sGap.set(s.pgap / 1000 * sr); sGlow.set(s.glow / 100 * 8);
        sHawk.set(s.hawk <= -90 ? 0.0 : dbToGain(s.hawk)); sHdel.set(std::min(2.0, s.hdfree ? s.hdel / 1000 : s.hdbeats * 60 / bpm()) * sr);
        sTau.set(clampd(s.htemp / 100 * std::exp2((60 - s.mass) / 60), 0, 1));
        sCap.set(s.cap / 100); sOper.set(clampd(s.ofree ? s.oper / 1000 : s.obeats * 60 / bpm(), 0.002, 2.0) * sr); sFb.set(dbToGain(-s.odec));
        sAll.set(s.listen == 0 ? 1 : 0);
        sSmr.set(s.smear); sTrb.set(s.turb); sDop.set(s.dopp); sMs.set(s.mass);
        if (snap) for (Smoother* x : {&sSmr, &sTrb, &sDop, &sMs}) x->snap(x->target);
        kSmr = sSmr.v; kTrb = sTrb.v; kDop = sDop.v; kMs = sMs.v; lastBpm = bpm();
        { const bool a = s.ring != 0 || s.orbits > 0 || s.glow > 0 || s.hawk > -90 || s.cap > 0; if (exAct && !a) exQuiet = std::max(1L, (long)(0.6 * sr)); exAct = a; if (snap) exQuiet = a ? 0 : 1; }
        { const double gh = 8000 * std::exp2(-s.mass / 75); if (gh != glowHz) { glowHz = gh; for (auto& b : glowF) { const double z1 = b.z1, z2 = b.z2; b.makeBp(gh, 10, sr); b.z1 = z1; b.z2 = z2; } } }
        sKept.set(s.listen == 2 ? 0 : 1); sSwal.set(s.listen == 2 ? 1 : 0);
        if (snap) for (Smoother* x : {&sFloor, &sTex, &sHor, &sHold, &sPlunge, &sP, &sMix, &sLevel, &sKept, &sSwal, &sSpin, &sWid, &sHeat, &sRingE, &sFade, &sOrb, &sGap, &sGlow, &sHawk, &sHdel, &sTau, &sCap, &sOper, &sFb, &sAll}) x->snap(x->target);
        Kwant = std::min(s.grain, kMaxK);
        Dcap = 0.010 * sr * std::pow(50.0, s.dilate / 100);   // dsp 2.2 step 5: how far a head may fall behind
        tidalTimes(); directions();
        // E3c: Freeze is off at -90 dB and in White; the look-ahead of White (also what the delay compensation is told)
        hangG = s.hang <= -90 ? 0.0 : dbToGain(s.hang); fzOn = hangG > 0 && !s.white;
        laWant = laFromP();
        if (s.white) { const double k[6] = {s.shift, s.bend, s.plunge, s.tear, s.blue ? 1.0 : 0.0, s.mass}; bool same = true;   // AGC 2: only when its inputs moved
            for (int j = 0; j < 6; j++) if (k[j] != ikKey[j]) { same = false; ikKey[j] = k[j]; }
            if (!same) buildIk(); }
        else ikKey[0] = -1e300;
        // E4: Space
        sSp.set(s.sp / 100); if (snap) sSp.snap(sSp.target);
        if (snap) { spc.curve = s.curve; spc.expn = s.expn; spc.pdelS = s.pdfree ? s.pdel / 1000 : s.pdbeats * 60 / bpm(); spc.lo = s.lo; spc.hi = s.hi; spc.res = s.res;
            spc.drift = s.drift; spc.drate = s.drate; spc.loop = s.loop; spc.hold = s.shold; spc.mute = s.smute; spc.design(true); }
        else spc.set(s.curve, s.expn, s.pdfree ? s.pdel / 1000 : s.pdbeats * 60 / bpm(), s.lo, s.hi, s.res, s.drift, s.drate, s.loop, s.shold, s.smute);
    }
    // dsp 2.4: I_k(u) = integral from 0 to u of (1 - rho_k(shape(u'))) du', 257 points a band (u' = 0 at the onset, 1 a fall away)
    void buildIk() {
        const double m = std::min(s.mass / 100, 1.0), sgn = s.blue ? 1.0 : -1.0, pa = s.plunge / 50;
        for (int b = 0; b < kMaxK; b++) {
            double acc = 0, prev = 0;
            for (int i = 0; i < kShapeN; i++) {
                const double u = (double)i / (kShapeN - 1), fl = m * (1 - shape(u, pa));
                const double w = fl > 0 ? std::exp(s.bend * std::log(fl)) : 0.0;
                const double ct = w > 0 ? sgn * 100 * s.shift * w + (b & 1 ? -1.0 : 1.0) * 50 * (s.tear / 100) * w : 0.0;
                const double v = 1 - std::exp2(ct / 1200);
                if (i > 0) acc += 0.5 * (prev + v) / (kShapeN - 1);
                prev = v; Ik[b][i] = acc;
            }
        }
    }
    double ikAt(int b, double u) const {
        const double x = clampd(u, 0, 1) * (kShapeN - 1); const int i = std::min(kShapeN - 2, (int)x); const double f = x - i;
        return Ik[b][i] + (Ik[b][i + 1] - Ik[b][i]) * f;
    }
    // the look-ahead in frames, read straight from the settings (so the delay compensation can ask before the first block):
    // min(the longest band's fall time, 500 ms) in White, 0 in Black and with Trigger = Grid (the next tick is known).
    // Morph is left out here (a morphed Horizon longer than this is cut to it: T_w = min(T_k, LA)).
    // AGC 4: a switch as sw() reads it (State B's from Morph 50 % on), straight from p
    const JValue& pSw(const char* k) const {
        if (pNum("morph", 0, 0, 100) >= 50) { const JValue& bb = p.at("b"); if (bb.t == JValue::Object) { const JValue& y = bb[k]; if (y.t != JValue::Undefined && y.t != JValue::Null) return y; } }
        return p.at(k);
    }
    bool pIs(const char* k, const char* v) const { const JValue& x = pSw(k); return x.t == JValue::String && x.s == v; }
    double pNum(const char* k, double def, double lo, double hi) const {
        const JValue& x = p.at(k); double v = x.t == JValue::Number ? x.n : def; if (!std::isfinite(v)) v = def; return clampd(v, lo, hi);
    }
    long laFromP() const {
        if (!pIs("pol", "White") || pIs("trig", "Grid")) return 0;
        const double m = pNum("mass", 60, 0, 150) / 100, over = std::max(0.0, m - 1) / 0.5;
        const double horS = syncFree(pSw("hsync"), true) ? pNum("hor", 180, 5, 4000) / 1000 : noteBeats(pSw("hnote"), 0.5) * syncMul(pSw("hsync")) * 60 / bpm();
        const double tk = std::fabs(pNum("tilt", 0, -100, 100) / 100 * pNum("tstr", 1, 0, 4) / 2);
        const double T = m <= 0 ? 1e9 : horS * (1 - 0.6 * over) * std::exp2(tk);
        return std::lround(std::min(T, 0.5) * sr);
    }
    bool deepFromP() const { return pIs("q", "Deep") && !pIs("pol", "White"); }
    int addedLatency() const override { return (int)laFromP() + (deepFromP() ? dp.latency() : 0); }
    int maxAddedLatency() const override { return addedLatency(); }
    int lookAhead() const override { return addedLatency(); }
    // E5b: the groups of Grain, the Live band that holds each group's centre, their constants at the hop rate; all start swallowed
    void deepGroups() {
        dp.groups(s.grain); gCur = s.grain;
        const double fsH = sr / dp.H, d = sFloor.v > 0 ? sFloor.v : 1, tk = s.tilt / 100 * s.tstr / 2;
        for (int j = 0; j < dp.G; j++) {
            int b = 0; while (b < K - 1 && dp.gCen[j] > edges[b]) b++;
            gBand[j] = b; const double f = dp.gCen[j];
            gcA[j] = 1 - std::exp(-1 / (clampd(0.35 / f, 0.0002, 0.004) * fsH)); gcR[j] = 1 - std::exp(-1 / (clampd(3 / f, 0.003, 0.040) * fsH));
            gcC[j] = 1 - std::exp(-1 / (clampd(0.5 / f, 0.004, 0.008) * fsH));
            gTid[j] = std::exp2(-tk * (2 * dp.gPos[j] - 1));
            ge[j] = gsl[j] = gpk[j] = 0; gq[j] = std::sqrt(d); dp.gain[j] = gq[j]; gsince[j] = 1LL << 40; gext[j] = false;
        }
        for (int b = 0; b < kMaxK; b++) dqH[b] = dqN[b] = 0;
    }
    // dsp 1.4 steps 1, 3, 4, 5 per group, once a hop (outside triggers only: the Live detector's onsets, Grid and the key, through the look)
    void deepHop(const double* E, int G, double d, double tex, double T, double hold, double pa, double pe) {
        const long long look = now - dp.N / 4;
        for (int b = 0; b < K; b++) { bTrig[b] = false; while (dqN[b] > 0 && dqT[b][dqH[b]] <= look) { bTrig[b] = true; dqH[b] = (dqH[b] + 1) % kDq; dqN[b]--; } }
        const bool still = T >= 1e29; const long peakN = std::max(minPeak, steps(0.005));
        for (int j = 0; j < G; j++) {
            const double a = E[j];
            ge[j] += (a - ge[j]) * (a > ge[j] ? gcA[j] : gcR[j]);
            gsl[j] += (ge[j] - gsl[j]) * (ge[j] > gsl[j] ? hUp : hDown);
            if (gsince[j] < (1LL << 40)) gsince[j] += dp.H;
            if (bTrig[gBand[j]]) { gsince[j] = 0; gsl[j] = ge[j]; gpk[j] = ge[j]; gext[j] = true; }
            if (gsince[j] < lockN && ge[j] > gsl[j]) gsl[j] = ge[j];
            if (gsince[j] < hold + peakN && ge[j] > gpk[j]) gpk[j] = ge[j];
            double rr = 1;
            if (!still) { const double u = ((double)gsince[j] - hold) / std::max((double)dp.H, T * gTid[j]); rr = u <= 0 ? 1.0 : u >= 1 ? 0.0 : shape(u, pa); }
            const double g = rr >= 1 ? 1.0 : rr <= 0 ? d : d + (1 - d) * std::pow(rr, pe);
            double gg = g;
            if (tex < 1 && gpk[j] > 0) {
                const double gp = ge[j] > gpk[j] * g ? gpk[j] * g / ge[j] : 1.0;
                gg = gp >= 1 ? std::pow(g, tex) : std::pow(g, tex) * std::pow(std::max(gp, 1e-12), 1 - tex);
            }
            const double v = std::sqrt(gg);
            gq[j] += (v - gq[j]) * (v > gq[j] ? (gext[j] ? gcC[j] : hOpen) : gcC[j]);
            if (std::fabs(gq[j] - v) < 1e-12) gq[j] = v;
            dp.gain[j] = gq[j];
        }
    }

    // dsp 1.5: tidal_k = 2^(-(Tilt / 100) (2 pos_k - 1) Stretch / 2)
    void tidalTimes() { const double tk = s.tilt / 100 * s.tstr / 2; for (int b = 0; b < kMaxK; b++) tidal[b] = std::exp2(-tk * (2 * pos[b] - 1)); }
    // dsp 2.2 step 3: a trigger. If head A had fallen behind (or a fade runs), A becomes B and a new A starts at delay 0.
    // kind 1: own or linked onset (A in over 0.5 ms, B out as fast as the gain opens, moving on at its last ratio);
    // kind 2: an outside trigger (an equal-gain raised-cosine crossfade over the band's close time; waits for a splice to end)
    void startSwitch(int b, int kind) {
        if (!(DA[b] + std::max(oA[b][0], oA[b][1]) > 0.5 || fk[b])) return;
        DB[b] = DA[b]; oB[b][0] = oA[b][0]; oB[b][1] = oA[b][1]; bLive[b] = false; rhoB[b] = rhoC[b];
        DA[b] = 0; fk[b] = kind; ft[b] = 0; pendOut[b] = false;
        if (kind == 1) { fLa[b] = ms05; fLb[b] = clampd((DB[b] + std::max(oB[b][0], oB[b][1])) / 2, ms025, ms05); }
        else fLa[b] = clampd(0.5 / fc[b], 0.004, 0.008) * sr;
    }
    void trigger(int b, bool outside) {
        sl[b] = eN[b]; pk[b] = eN[b]; detLast[b] = detMax = (double)now;
        if (whiteCur && laCur > 0) {   // White: the onset waits until the late sound reaches it (dropped if the queue is full)
            if (qN[b] < kQ) { const int j = (wqH[b] + qN[b]) % kQ; qT[b][j] = now; qO[b][j] = outside; qN[b]++; }
            return;
        }
        arrive(b, outside);
    }
    // the trigger as the sound meets it (at once in Black; laCur later in White)
    void arrive(int b, bool outside) {
        arr[b] = arrMax = (double)now; ph[b] = 0; ext[b] = outside; anyTrig = true; nTrig++;
        if (deepCur && dqN[b] < kDq) { dqT[b][(dqH[b] + dqN[b]) % kDq] = now; dqN[b]++; }
        fzPk[b] = 0; fzTaken[b] = false;
        if (whiteCur) return;   // White: the head reaches delay 0 exactly at the onset, no switch (dsp 2.4)
        if (outside && fk[b] == 3) pendOut[b] = true; else startSwitch(b, outside ? 2 : 1);
    }
    // White: when the band's next onset reaches the sound (-1: none known)
    double nextOn(int b, double gridNext) const {
        if (qN[b] > 0) return (double)(qT[b][wqH[b]] + laCur);
        return laCur == 0 ? gridNext : -1;
    }
    double twOf(int b) const { const double t = std::max(1.0, Tcur * tidal[b]); return laCur > 0 ? std::min(t, (double)laCur) : t; }
    long long detAge(int b) const { return now - (long long)detLast[b]; }   // counted from the detector's own trigger (in Black the same as since)
    // dsp 2.2 step 5: the splice. The new read point is W_k + d nearer (Redshift) or further (Blueshift); d (within half a period)
    // puts the two heads in phase: the largest sum(a b) / sqrt(sum(b b)) over the stretch the old head just played (a) and the same
    // length before the new read point (b), on the mono sum, in steps of a 48th of a period. Both stretches are where the head
    // really reads: head delay + the Smear / Turbulence lag 'off' (tuning: without it Smear 60 % spliced out of phase, up to 5 dB
    // dips against BH1's reference). Returns the new delay, or -1.
    double spliceTo(int k, bool blue, double maxNew, double off, long w) const {   // w: the newest frame of the line at this moment
        const double P = per[k]; const int stp = P >= 96 ? (int)(P / 48) : 1, half = (int)(P / 2) + 1;
        const int len = (int)std::max(P, 0.002 * sr);
        const long ia = (long)std::ceil(DA[k] + off);   // the whole sample at or before the read point (BH1's lab)
        const float* L = ln[k].data();
        double best = -1e300, bestD = -1;
        for (int d = -half; d <= half; d += stp) {
            const double wj = std::floor(Wk[k]), nd = blue ? DA[k] + wj - d : DA[k] - wj - d;   // a whole-sample jump: the shift weighed is the shift made
            if (nd < 0 || nd > maxNew || nd + off < 3) continue;
            const long ib = ia + (long)(nd - DA[k]);
            double ab = 0, bb = 0;
            for (int j = 0; j < len; j += stp) {
                const long pa = 2 * ((w - ia - j) & lnMask), pb = 2 * ((w - ib - j) & lnMask);
                const double a = (double)L[pa] + L[pa + 1], bv = (double)L[pb] + L[pb + 1];
                ab += a * bv; bb += bv * bv;
            }
            const double sc = ab / std::sqrt(bb + 1e-30);
            if (sc > best) { best = sc; bestD = nd; }
        }
        return bestD;
    }
    void putLine(int k, long at, V2 x) { const long j = at & lnMask; float* v = ln[k].data(); st2f(v + 2 * j, x); if (j < kGuard) st2f(v + 2 * (j + lnMask + 1), x); }
    // a read of a line (both channels), 'del' samples behind its frame w (4-point Catmull-Rom; a whole number gives the sample itself)
    BH_INLINE V2 rd(const float* v, long w, double del) const {
        del = clampd(del, 0, lnMax);
        const long ip = (long)del; const V2 f = v2(del - ip), h = v2(0.5) * f;
        const float* a = v + 2 * ((w - ip - 2) & lnMask);
        const V2 p2 = ld2f(a), p1 = ld2f(a + 2), p0 = ld2f(a + 4), pm = ip >= 1 ? ld2f(a + 6) : p0;
        return p0 + h * (p1 - pm + f * (pm + pm - v2(5) * p0 + v2(4) * p1 - p2 + f * (v2(3) * (p0 - p1) + p2 - pm)));
    }

    // dsp 1.4 steps 4 and 5: the radius and the target gain of every band (the press of Texture included); then (dsp 2.2, 3.2 to
    // 3.6) r', Dim inside the gain target, the head's ratio (Redshift, Tear), the fall weight, Turbulence, the spin's rate and lags
    void control(double d, double tex, double T, double hold, double pa, double pe, double gridNext) {
        const long long dt = now - lastCtl; lastCtl = now; ctlDt = (double)std::max<long long>(1, dt);
        const bool still = T >= 1e29;   // Mass 0: nothing falls
        const double m = std::min(kMs / 100, 1.0), sgn = s.blue ? 1.0 : -1.0, dimA = s.dim / 100, turbA = kTrb / 100;   // AGC 6: the glided values
        const double smearL = (kSmr / 100) * (kSmr / 100) * 0.080 * sr;
        const double spinV = sSpin.v, dg = std::min(1.0, spinV * 20) * kDop / 100;   // Doppler (lag and beam) is off with Spin at 0
        const double rate = s.sfree ? s.srate : 1 / std::max(1e-3, s.sbeats * 60 / bpm());
        double tot = 0, wsum = 0;
        Tcur = T;
        for (int b = 0; b < K; b++) {
            double rr;
            if (whiteCur) {
                // dsp 2.4: the mirrored fall. Kept through Stable orbit after an onset; before the next one a swell along shape(u)
                rr = 0;
                if (still || since(b) <= hold) rr = 1;
                else { const double nx = nextOn(b, gridNext); if (nx >= 0) { const double u = (nx - (double)now) / twOf(b); if (u < 1) rr = shape(u, pa); } }
            } else {
                if (still || since(b) <= hold) ph[b] = still ? 0 : std::min(ph[b], 0.0);
                else ph[b] += (double)std::min<long long>(dt, (long long)(since(b) - hold)) / std::max(1.0, T * tidal[b]);
                rr = still ? 1.0 : shape(ph[b], pa);
            }
            r[b] = rr;
            if (rr != cR[b] || d != cD[b] || pe != cPe[b] || m != cM[b] || cEp[b] != epoch) {
                cR[b] = rr; cD[b] = d; cPe[b] = pe; cM[b] = m; cEp[b] = epoch;
                cG[b] = rr >= 1 ? 1.0 : rr <= 0 ? d : d + (1 - d) * std::pow(rr, pe); cLg[b] = std::log(std::max(cG[b], 1e-12));
                const double fl = m * (1 - rr);
                cWs[b] = std::sqrt(fl);
                cDim[b] = 1;
                if (dimA > 0 && fl > 0) {
                    const double x = dimA * fl;
                    if (!s.blue) { const double cut = 18000 * std::exp(x * -5.703782474656201), a4 = fc[b] / 18000, c4 = fc[b] / cut; cDim[b] = std::sqrt((1 + a4 * a4 * a4 * a4) / (1 + c4 * c4 * c4 * c4)); }
                    else { const double cut = 20 * std::exp(x * 4.605170185988092), a4 = 20 / fc[b], c4 = cut / fc[b]; cDim[b] = std::sqrt((1 + a4 * a4 * a4 * a4) / (1 + c4 * c4 * c4 * c4)); }
                }
                const double w = fl > 0 ? std::exp(s.bend * std::log(fl)) : 0.0;
                cents[b] = w > 0 ? sgn * 100 * s.shift * w + (b & 1 ? -1.0 : 1.0) * 50 * (s.tear / 100) * w : 0.0;
                rho[b] = cents[b] == 0 ? 1.0 : std::exp2(cents[b] / 1200);
            }
            const double g = cG[b];
            double gg;
            if (whiteCur || tex >= 1 || pk[b] <= 0) gg = g;   // no Texture press in White
            else {
                const double gp = eN[b] > pk[b] * g ? pk[b] * g / eN[b] : 1.0;
                if (gp >= 1) { const double x = tex * cLg[b]; if (x != cTx[b]) { cTx[b] = x; cTe[b] = std::exp(x); } }
                gg = gp >= 1 ? cTe[b] : tex <= 0 ? gp : std::exp(tex * cLg[b] + (1 - tex) * std::log(std::max(gp, 1e-12)));
            }
            // dsp 3.2: r' = 1 - m (1 - r) reads everywhere outside the gain law
            const double rp = 1 - m * (1 - rr), fall = 1 - rp; rP[b] = rp;
            // Dim (dsp 2.2): a gain per band from a 12 dB/octave low pass (Blueshift: a high pass) whose cutoff moves with the fall;
            // the ratio of the head: Redshift (Blueshift) and Tear (dsp 2.2 step 1). Both in the cache above (they follow r' alone)
            const double core = gg;
            gg *= cDim[b];
            gt[b] = gg; qt[b] = deepCur ? std::sqrt(std::sqrt(core) * cDim[b]) : std::sqrt(gg);   // Deep: half the fall in front (dsp 2.5)
            const double lw = eN[b] * gg; tot += lw * cents[b]; wsum += lw;
            // the fall weight (dsp 3.3)
            wsRaw[b] = cWs[b];
            if (spinV <= 0) continue;   // (below, two bands at a time)
            // Turbulence (dsp 3.6): a new value every 1 / (4 Hz (1 + 2 (1 - r'))), half-cosine between
            tProg[b] += (double)dt * 4 * (1 + 2 * fall) / sr;
            while (tProg[b] >= 1) { tProg[b] -= 1; nextTurb(b); }
            const double n = tLast[b] + (tNew[b] - tLast[b]) * (0.5 - 0.5 * bhSin(1.5707963267948966 - kPi * tProg[b]));   // cos(pi t) on 0..1
            tN[b] = n;
            lagS[b] = smearL * hk[b] * fall + turbA * tLag[b] * sr * wsRaw[b] * n;
            double gdb = turbA * 6 * ws[b] * (2 * n - 1);
            // Spin (dsp 3.3, 3.4): the rate (Kepler), the phase (held at the front while the band is kept), Doppler and Haas lags
            if (spinV > 0) {
                const double f = std::min(40.0, rate * (1 + s.kepler / 100 * (std::pow((rp + 0.5) / 1.5, -1.5) - 1)));
                fSp[b] = f;
                if (f != fRot[b]) { fRot[b] = f; rotC[b] = std::cos(kTau * f / sr); rotS[b] = std::sin(kTau * f / sr); }
                if (ws[b] < 0.005) { sph[b] = 0; sS[b] = 0; sZ[b] = 1; }
                else { sS[b] = std::sin(kTau * sph[b]); sZ[b] = std::cos(kTau * sph[b]); }
                dopA[b] = dg * std::min(0.003, 0.0044 / std::max(f, 1e-6)) * sr * wsRaw[b];
                haasA[b] = spinV * std::min(0.0004, 0.25 / fc[b]) * sr * wsRaw[b];
                gdb += dg * ws[b] * (-sS[b]) * beamF[b];
            }
            midT[b] = gdb == 0 ? 1.0 : bhExp(gdb * 0.11512925464970229);
        }
        if (spinV <= 0) {
            if (!spinRest) { spinRest = true; for (int b = 0; b < kMaxK; b++) { fSp[b] = 0; dopA[b] = haasA[b] = 0; sph[b] = 0; sS[b] = 0; sZ[b] = 1; } }
            const V2 one = v2(1), half = v2(0.5);
            for (int b = 0; b < K; b += 2) {
                const V2 fall = one - ld2(rP + b); V2 tp = ld2(tProg + b) + v2((double)dt * 4) * (one + v2(2) * fall) / v2(sr); st2(tProg + b, tp);
                if (any2(ge2(tp, one))) { for (int l = b; l < b + 2; l++) while (tProg[l] >= 1) { tProg[l] -= 1; nextTurb(l); } tp = ld2(tProg + b); }
                const V2 t0 = ld2(tLast + b), n = t0 + (ld2(tNew + b) - t0) * (half - half * bhSin2(v2(1.5707963267948966) - v2(kPi) * tp)); st2(tN + b, n);
                st2(lagS + b, v2(smearL) * ld2(hk + b) * fall + v2(turbA) * ld2(tLag + b) * v2(sr) * ld2(wsRaw + b) * n);
                st2(midT + b, bhExp2(v2(turbA * 6) * ld2(ws + b) * (v2(2) * n - one) * v2(0.11512925464970229)));
            }
        } else spinRest = false;
        redNow = wsum > 0 ? tot / wsum / 100 : 0;
        if (snapCtl) {
            snapCtl = false;
            for (int b = 0; b < K; b++) { q[b] = qr[b] = qt[b]; qd[b] = 0; lagC[b] = lagS[b]; lagD[b] = 0; fwC[b] = 4 * r[b] * (1 - r[b]) * cDim[b]; fwD[b] = 0; rhoC[b] = rhoP[b] = rho[b]; rhoD[b] = 0; lagP[b] = lagS[b]; ws[b] = wsRaw[b]; mid[b] = midT[b]; }
        }
    }

    // ---- one frame of one band through the fall bank (dsp 2.2), Heat (3.5) and the Spin circle (3.4); i: the frame in the chunk,
    // at: its time, w: the newest frame of the line then; returns the band's two outputs ----
    BH_INLINE V2 fallBand(int k, int i, long long at, long w, double wd, double wx, bool spinOn) {
        const double age = (double)at - arr[k];
        const double rk = rhoC[k]; rhoC[k] += rhoD[k];
        double gA = 1, gB = 0;
        if (whiteCur) {
            // dsp 2.4: during a swell D_A = -T_w I_k(u) (a negative delay reads ahead, inside the look-ahead), else 0; a jump of
            // more than 2 samples (a swell starting) is an equal-gain crossfade over the band's close time
            double nd = 0;
            if (age > kn[i].hold) { const double nx = nextOn(k, kn[i].gridNext); if (nx >= 0) { const double tw = twOf(k), u = (nx - (double)at) / tw; if (u < 1) nd = -tw * ikAt(k, u); } }
            nd = clampd(nd, -(double)laCur, lnMax * 0.5);
            if (!fk[k] && std::fabs(nd - DA[k]) > 2) { DB[k] = DA[k]; oB[k][0] = oA[k][0]; oB[k][1] = oA[k][1]; bLive[k] = false; fk[k] = 2; ft[k] = 0; fLa[k] = closeS[k]; }
            DA[k] = nd;
            if (fk[k]) {
                const double u = std::min(1.0, (double)++ft[k] / fLa[k]); gA = 0.5 - 0.5 * std::cos(kPi * u); gB = 1 - gA;
                if (u >= 1) { fk[k] = 0; gA = 1; gB = 0; }
            }
        } else {
        DA[k] += 1 - rk;
        if (fk[k] == 1) { DB[k] += 1 - rhoB[k]; if (DB[k] < 0) DB[k] = 0; }
        else if (fk[k]) { DB[k] += 1 - rk; if (DB[k] < 0) DB[k] = 0; }
        if (fk[k]) {
            const double t = (double)++ft[k];
            bool done;
            if (fk[k] == 1) { gA = std::min(1.0, t / fLa[k]); gB = std::max(0.0, 1 - t / fLb[k]); done = t >= std::max(fLa[k], fLb[k]); }
            else { const double u = std::min(1.0, t / fLa[k]); gA = 0.5 - 0.5 * std::cos(kPi * u); gB = 1 - gA; done = t >= fLa[k]; }
            if (done) { const bool po = pendOut[k]; fk[k] = 0; pendOut[k] = false; gA = 1; gB = 0; if (po) { startSwitch(k, 2); if (fk[k]) { gA = 0; gB = 1; } } }
            if (DA[k] < 0) DA[k] = 0;
        } else if (DA[k] > 0 && DA[k] >= std::max(Dcap, Wk[k] + per[k])) {
            // the limit (Dilate): jump forward by whole periods, in phase
            const double nd = spliceTo(k, false, lnMax, 0.5 * (oA[k][0] + oA[k][1]) + lagD[k], w);
            if (nd >= 0) { DB[k] = DA[k]; bLive[k] = true; DA[k] = nd; fk[k] = 3; ft[k] = 0; fLa[k] = std::max(1.0, std::min(0.008 * sr, Wk[k] / 2)); gA = 0; gB = 1; splices++; }
        } else if (DA[k] < 0) {
            // Blueshift: the head would read ahead of the input; splice the other way once the attack is far enough behind
            const double maxNew = age - ms5;
            double nd = -1;
            if (age >= Wk[k] + per[k] + ms5) nd = spliceTo(k, true, std::min(maxNew, lnMax), 0.5 * (oA[k][0] + oA[k][1]) + lagD[k], w);
            if (nd >= 0) { DB[k] = 0; bLive[k] = true; DA[k] = nd; fk[k] = 3; ft[k] = 0; fLa[k] = std::max(1.0, std::min(0.008 * sr, Wk[k] / 2)); gA = 0; gB = 1; splices++; }
            else DA[k] = 0;
        }
        }
        const double la = (double)laCur;   // White: every read is the look-ahead later (0 in Black)
        // the lags (dsp 3.4, 3.6): Smear and Turbulence (both outputs), Doppler (both), Haas (the far ear)
        const double x = spinOn ? dirK[k] * sS[k] : 0.0;
        const double base = std::max(0.0, lagC[k]) + (spinOn ? dopA[k] * (1 - sZ[k]) * 0.5 : 0.0); lagC[k] += lagD[k];
        oA[k][0] = base + haasA[k] * std::max(0.0, x); oA[k][1] = base + haasA[k] * std::max(0.0, -x);
        const double* ob = bLive[k] ? oA[k] : oB[k];
        const float* L = ln[k].data();
        // one read gives both channels at one delay: hl = the pair for the left output, hr = for the right (the same while nothing spins)
        V2 hl, hr;
        const bool direct = gB == 0 && DA[k] == 0 && oA[k][0] == 0 && oA[k][1] == 0;
        if (direct) hl = hr = raw[k][i];
        else {
            const double dL = la + DA[k] + oA[k][0], dR = la + DA[k] + oA[k][1];
            hl = v2(gA) * rd(L, w, dL); hr = dR == dL ? hl : v2(gA) * rd(L, w, dR);
            if (gB > 0) {
                const double eL = la + DB[k] + ob[0], eR = la + DB[k] + ob[1];
                const V2 bl = rd(L, w, eL);
                hl += v2(gB) * bl; hr += v2(gB) * (eR == eL ? bl : rd(L, w, eR));
            }
        }
        // Heat: a saturation whose drive point follows the band's own envelope (the same colour at any level)
        // (the follower rests while Heat is 0: it rises at once, so it is right from the first sample Heat acts)
        const double D = kn[i].heat * wsH[i][k];
        if (D > 0) {
            const double pkv = std::max(std::fabs(hl[0]), std::fabs(hr[1]));
            hen[k] = pkv > hen[k] ? pkv : hen[k] + (pkv - hen[k]) * cHen[k]; if (hen[k] < 1e-6) hen[k] = 1e-6;
            const V2 gD = v2(D / hen[k]), nrm = v2(std::sqrt(1 + (D / 1.6) * (D / 1.6)));
            auto sat = [&](V2 h) { const V2 v = gD * h; return sel2(lt2(abs2(v), v2(1e-4)), h * nrm, h * (bhTanh2(v) / v) * nrm); };
            hl = sat(hl); hr = spinOn ? sat(hr) : hl;
        } else hen[k] = 1e-6;
        // the circle on the band's mid: equal power, Width (over 100 % the far side gets a little of the near side, inverted)
        const double md = midH[i][k];
        if (!spinOn) return v2(md) * hl;
        const double a = kn[i].spin * wsH[i][k];
        const double th = 0.7853981633974483 * (1 + wd * x);
        V2 g = v2(1.4142135623730951) * bhSin2(v2(1.5707963267948966 - th, th));
        if (wx > 0) { const double ax = wx * std::fabs(x); g -= v2(ax) * V2{g[1], g[0]}; }
        const V2 own = {hl[0], hr[1]}, sum = {hl[0] + hl[1], hr[0] + hr[1]};
        const V2 out = v2(md) * (v2(1 - a) * own + v2(a) * g * sum * v2(0.5));
        // the phase moves on (it stays at the front while the band is kept)
        if (wsH[i][k] < 0.005) { sS[k] = 0; sZ[k] = 1; sph[k] = 0; }
        else { const double s0 = sS[k]; sS[k] = s0 * rotC[k] + sZ[k] * rotS[k]; sZ[k] = sZ[k] * rotC[k] - s0 * rotS[k]; sph[k] += fSp[k] / sr; sph[k] -= std::floor(sph[k]); }
        return out;
    }
    // band k over the frames i0 .. i0 + m of the chunk, its two outputs into o. The usual case, a head that falls behind with
    // nothing to fade, runs on its own; everything else, and the frame where that case ends, goes through fallBand
    // (late: the line takes each frame just before it is read. Blueshift's splice looks past the newest frame when a head runs more
    // than twice as fast, and must find there what it finds frame by frame, whatever the piece)
    void heads(int k, int i0, int m, long w0, bool spinOn, bool heatOn, bool late, V2* o) {
        int i = 0; const V2* bk = raw[k] + i0;
        if (!whiteCur && !spinOn && !heatOn && !fk[k]) {
            double D = DA[k], rk = rhoC[k], lg = lagC[k], bs = 0; const double rd1 = rhoD[k], lg1 = lagD[k], lim = std::max(Dcap, Wk[k] + per[k]);
            hen[k] = 1e-6;
            const float* L = ln[k].data();
            if (!late && D == 0 && rk == 1 && rd1 == 0 && lg == 0 && lg1 == 0) { for (; i < m; i++) { o[i] = v2(midH[i0 + i][k]) * bk[i]; daH[i0 + i][k] = 0; } }
            else {
                for (; i < m; i++) {
                    const double nd = D + (1 - rk);
                    if (nd < 0 || nd >= lim) break;
                    if (late) putLine(k, w0 + i, bk[i]);
                    D = nd; rk += rd1; bs = lg > 0 ? lg : 0.0; lg += lg1;
                    const double del = D + bs;
                    o[i] = v2(midH[i0 + i][k]) * (del == 0 ? bk[i] : rd(L, w0 + i, del)); daH[i0 + i][k] = D;
                }
            }
            if (i > 0) { DA[k] = D; rhoC[k] = rk; lagC[k] = lg; oA[k][0] = oA[k][1] = bs; }
        }
        for (; i < m; i++) {
            const int c1 = i0 + i; const double wid = kn[c1].wid;
            if (late) putLine(k, w0 + i, bk[i]);
            o[i] = fallBand(k, c1, tChunk + c1, w0 + i, std::min(wid, 1.0), 0.3 * std::max(wid - 1, 0.0), spinOn);
            daH[c1][k] = DA[k];
        }
    }

    // ---- the smoothers over the frames i0 .. i0 + m: they run on q = sqrt(gain) (the factor each of the two passes applies) and on
    // the fall weight, mirrored; the band's gain (Turbulence, the beam) glides while the sound spins and steps without it
    // (Turbulence alone moves slowly: steps at the control rate are far under hearing) ----
    void glide(int i0, int m, bool spinOn) {
        const V2 cO = v2(cOpen), eps = v2(1e-12), cMd = v2(cMid);
        for (int b = 0; b < K; b += 2) {
            V2 Q = ld2(q + b), R = ld2(qr + b), D = ld2(qd + b), W = ld2(ws + b), M = ld2(mid + b);
            const V2 T = ld2(qt + b), wr = ld2(wsRaw + b), mt = ld2(midT + b), cC = ld2(cClose + b);
            if (!spinOn) M = mt;
            if (!any2(ne2(D, v2(0)) | ne2(Q, R) | ne2(W, wr) | ne2(M, mt))) {
                for (int i = i0; i < i0 + m; i++) { st2(qH[i] + b, Q); st2(wsH[i] + b, W); st2(midH[i] + b, M); }
                st2(mid + b, M); continue;
            }
            const V2 up = sel2(M2{ext[b] ? -1LL : 0LL, ext[b + 1] ? -1LL : 0LL}, cC, cO); const M2 dp1 = gt2(D, v2(0));
            for (int i = i0; i < i0 + m; i++) {
                R += D; const M2 hit = ne2(D, v2(0)) & ~(dp1 ^ ge2(R, T)); R = sel2(hit, T, R); D = only2(~hit, D);
                const V2 v = Q + (R - Q) * sel2(gt2(R, Q), up, cC); Q = sel2(lt2(abs2(v - R), eps), R, v);
                const V2 u = W + (wr - W) * sel2(gt2(wr, W), cC, up); W = sel2(lt2(abs2(u - wr), eps), wr, u);
                if (spinOn) { const V2 g = M + (mt - M) * cMd; M = sel2(lt2(abs2(g - mt), eps), mt, g); }
                st2(qH[i] + b, Q); st2(wsH[i] + b, W); st2(midH[i] + b, M);
            }
            st2(q + b, Q); st2(qr + b, R); st2(qd + b, D); st2(ws + b, W); st2(mid + b, M);
        }
        for (int b = 0; b < K; b += 2) {   // Orbit's feed
            const V2 D = ld2(fwD + b); V2 F = ld2(fwC + b); const M2 mv = ne2(D, v2(0));
            if (!any2(mv)) { if (oFeedOn) for (int i = i0; i < i0 + m; i++) st2(fwH[i] + b, F); continue; }
            if (!oFeedOn) { for (int i = 0; i < m; i++) { F += D; F = only2(~(mv & lt2(abs2(F), v2(1e-15))), F); } st2(fwC + b, F); continue; }
            for (int i = i0; i < i0 + m; i++) { F += D; F = only2(~(mv & lt2(abs2(F), v2(1e-15))), F); st2(fwH[i] + b, F); }
            st2(fwC + b, F);
        }
    }

    // ---- the sound of the frames i0 .. i0 + m of the chunk (no trigger and no control step inside, except at the first) ----
    void sound(int i0, int m) {
        if (m <= 0) return;
        // a tail of Orbit after its knobs went to 0, or the last frame before the extras go to rest: what the next frame does hangs on this one's sound
        if (m > 1 && ((!exAct && (exQuiet > 0 ? exQuiet <= m : oLive > 1e-9)) || (sCap.target <= 0 && (sCap.v > 0 || oLive > 0)))) { for (int i = 0; i < m; i++) sound(i0 + i, 1); return; }
        const int i1 = i0 + m; const bool spinOn = s.spin > 0 || sSpin.target > 0 || kn[i0].spin > 0, heatOn = kn[i0].heat > 0 || kn[i1 - 1].heat > 0;
        if (m > 1 && !(s.spin > 0) && kn[i0].spin > 0 && !(kn[i1 - 1].spin > 0)) { for (int i = 0; i < m; i++) sound(i0 + i, 1); return; }   // Spin comes to rest inside
        const long w0 = lnW + 1;
        // the Photon ring's and Glow's knobs, and which frames feed them (what the last frame's extras said)
        bool rF[kChunk], oF[kChunk], anyR = false; double rk[kChunk][6];
        for (int i = 0; i < m; i++) {
            rF[i] = rOn; oF[i] = i == 0 ? oOn : oOn && sCap.target > 0; anyR = anyR || rOn;
            if (!exAct && exQuiet > 0 && --exQuiet == 0) for (Smoother* x : {&sRingE, &sFade, &sOrb, &sGap, &sGlow, &sHawk, &sHdel, &sTau, &sCap, &sOper, &sFb}) x->snap(x->target);
            if (!exAct && exQuiet == 0 && oLive <= 1e-9) continue;   // the extras rest
            rOn = sRingE.target != 1 || sRingE.moving() || sOrb.target > 0 || sOrb.moving() || sGlow.target > 0 || sGlow.moving();
            rk[i][0] = tk(sRingE); rk[i][1] = tk(sFade); rk[i][2] = tk(sOrb); rk[i][3] = tk(sGap); rk[i][4] = tk(sGlow); rk[i][5] = rOn;
            if (sCap.target > 0) oOn = true;
        }
        oFeedOn = oF[0] || oF[m - 1];
        glide(i0, m, spinOn);
        // ---- pass 1: the raw bands into their lines; the swallowed sound (each raw band x (1 - its gain), dsp 3.8) ----
        const V2 zero = v2(0);
        V2 pr[kChunk], sw1[kChunk], ringV[kChunk], feedV[kChunk], ac[kChunk], oo[kChunk], hd[kChunk], x1[kChunk];
        for (int i = 0; i < m; i++) { pr[i] = sw1[i] = ringV[i] = feedV[i] = ac[i] = oo[i] = zero; x1[i] = ld2(xSp[i0 + i]); }
        {
            int k = 0;
            for (; k + 1 < K - 1; k += 2) {   // two bands in step: the filters of the bank all hear the same input
                Bq2 &A = p1[k], &B = p1[k + 1]; const V2 a0 = A.b0, aa = A.a1, ab = A.a2, b0 = B.b0, ba = B.a1, bb = B.a2; V2 az = A.z1, aw = A.z2, bz = B.z1, bw = B.z2;
                V2 *ra = raw[k] + i0, *rb = raw[k + 1] + i0;
                for (int i = 0; i < m; i++) {
                    const V2 x = x1[i], ta = a0 * x, tb = b0 * x, ya = ta + az, yb = tb + bz;
                    az = ta + ta - aa * ya + aw; aw = ta - ab * ya; bz = tb + tb - ba * yb + bw; bw = tb - bb * yb;
                    ra[i] = ya - pr[i]; rb[i] = yb - ya; pr[i] = yb;
                }
                A.z1 = az; A.z2 = aw; B.z1 = bz; B.z2 = bw;
            }
            for (; k < K - 1; k++) {
                Bq2& A = p1[k]; const V2 a0 = A.b0, aa = A.a1, ab = A.a2; V2 az = A.z1, aw = A.z2;
                for (int i = 0; i < m; i++) { const V2 ta = a0 * x1[i], ya = ta + az; az = ta + ta - aa * ya + aw; aw = ta - ab * ya; raw[k][i0 + i] = ya - pr[i]; pr[i] = ya; }
                A.z1 = az; A.z2 = aw;
            }
            for (int i = 0; i < m; i++) raw[K - 1][i0 + i] = x1[i] - pr[i];
        }
        lnW += m;
        const bool late = s.blue && !whiteCur;
        const long j0 = w0 & lnMask; const bool flat = j0 >= kGuard && j0 + m <= lnMask + 1;
        // the swallowed sound is made while something hears it: Listen, Hawking, Deep's rings (in Live those are kept warm without
        // it: a switch to Deep stays silent until they hold fresh sound)
        const bool needSw = deepCur || sSwal.v != 0 || sSwal.target != 0 || sHawk.v != 0 || sHawk.target != 0;
        for (int k = 0; k < K; k++) {
            V2* bk = raw[k] + i0;
            if (late) {}
            else if (flat) { float* v = ln[k].data() + 2 * j0; for (int i = 0; i < m; i++) st2f(v + 2 * i, bk[i]); }
            else for (int i = 0; i < m; i++) putLine(k, w0 + i, bk[i]);
            if (laCur > 0) { const float* v = ln[k].data(); for (int i = 0; i < m; i++) bk[i] = ld2f(v + 2 * ((w0 + i - laCur) & lnMask)); }   // White: the line takes the band as it arrives; everything else hears it laCur later
            if (needSw) for (int i = 0; i < m; i++) { const double g = qH[i0 + i][k], G = deepCur ? g * g * g * g : g * g; sw1[i] += v2(1 - G) * bk[i]; }   // Deep: the front holds half the fall
            // the Photon ring's attack: each raw band x its full gain, for 8 ms after its trigger, faded out by 32 ms
            if (anyR && (double)(tChunk + i0) - arr[k] < win32) for (int i = 0; i < m; i++) {
                const double t = (double)(tChunk + i0 + i) - arr[k];
                if (!rF[i] || !(t < win32)) continue;
                const double g = qH[i0 + i][k], G = deepCur ? g * g * g * g : g * g, wa = t < win8 ? 1.0 : 0.5 + 0.5 * bhSin(1.5707963267948966 - kPi * (t - win8) / (win32 - win8));
                ringV[i] += v2(wa * G) * bk[i];
            }
        }
        // ---- the heads, Heat and Spin per band, x q, summed; then pass 2: c_0 = y - H_0, c_i = H_(i-1) - H_i, c_(K-1) = H_(K-2) ----
        for (int k = 0; k < K; k++) {
            heads(k, i0, m, w0, spinOn, heatOn, late, hd);
            for (int i = 0; i < m; i++) ac[i] += v2(qH[i0 + i][k]) * hd[i];
            if (oFeedOn) for (int i = 0; i < m; i++) if (oF[i]) feedV[i] += v2(fwH[i0 + i][k]) * hd[i];
        }
        for (int i = 0; i < m; i++) hd[i] = ac[i];
        {
            int k = 0;
            for (; k + 1 < K - 1; k += 2) {
                Bq2 &A = p2[k], &B = p2[k + 1]; const V2 a0 = A.b0, aa = A.a1, ab = A.a2, b0 = B.b0, ba = B.a1, bb = B.a2; V2 az = A.z1, aw = A.z2, bz = B.z1, bw = B.z2;
                for (int i = 0; i < m; i++) {
                    const V2 x = ac[i], ta = a0 * x, tb = b0 * x, ya = ta + az, yb = tb + bz; const double* g = qH[i0 + i] + k;
                    az = aw - (ta + ta + aa * ya); aw = ta - ab * ya; bz = bw - (tb + tb + ba * yb); bw = tb - bb * yb;
                    oo[i] = oo[i] + v2(g[0]) * (hd[i] - ya) + v2(g[1]) * (ya - yb); hd[i] = yb;
                }
                A.z1 = az; A.z2 = aw; B.z1 = bz; B.z2 = bw;
            }
            for (; k < K - 1; k++) {
                Bq2& A = p2[k]; const V2 a0 = A.b0, aa = A.a1, ab = A.a2; V2 az = A.z1, aw = A.z2;
                for (int i = 0; i < m; i++) { const V2 ta = a0 * ac[i], ya = ta + az; az = aw - (ta + ta + aa * ya); aw = ta - ab * ya; oo[i] += v2(qH[i0 + i][k]) * (hd[i] - ya); hd[i] = ya; }
                A.z1 = az; A.z2 = aw;
            }
            for (int i = 0; i < m; i++) oo[i] += v2(qH[i0 + i][K - 1]) * hd[i];
        }
        // ---- what is added after the bank. 'now' is each frame's own time meanwhile ----
        const long long nowEnd = now, t0 = tChunk + i0;
        V2 exV[kChunk], hkV[kChunk], drV2[kChunk];
        for (int i = 0; i < m; i++) { exV[i] = hkV[i] = zero; drV2[i] = ld2(xIn[i0 + i]); }   // the dry sound for Mix is the input as it came (before Space)
        // ---- E3b: Photon ring (kept), Orbit (falling), Hawking (the swallowed sound); at rest their lines take silence ----
        if (!exAct && exQuiet == 0 && oLive <= 1e-9) extrasRest(m, kn[i0].trig, t0);
        else for (int i = 0; i < m; i++) {
            now = t0 + i;
            double y[2] = {oo[i][0], oo[i][1]}, ex[2] = {0, 0}, hk2[2] = {0, 0}; const double swv[2] = {sw1[i][0], sw1[i][1]};
            ringA[0] = ringV[i][0]; ringA[1] = ringV[i][1]; oFeed[0] = feedV[i][0]; oFeed[1] = feedV[i][1];
            extras(y, swv, ex, hk2, kn[i0 + i].trig, rk[i]);
            oo[i] = ld2(y); exV[i] = ld2(ex); hkV[i] = ld2(hk2);
        }
        if (fzOn || nGhost > 0) for (int i = 0; i < m; i++) { now = t0 + i; double ex[2] = {exV[i][0], exV[i][1]}; freeze(ex, i0 + i, w0 + i); exV[i] = ld2(ex); }   // the ghosts belong to the falling part (with Orbit)
        for (int i = 0; i < m; i++) { const long at = (dlyW + 1 + i) & dlyMask; dlyL[at] = (float)xIn[i0 + i][0]; dlyR[at] = (float)xIn[i0 + i][1]; }
        if (laCur > 0) for (int i = 0; i < m; i++) { const long at = (dlyW + 1 + i - laCur) & dlyMask; drV2[i] = v2(dlyL[at], dlyR[at]); }   // White: the dry sound runs as late as the wet
        dlyW += m;
        // ---- E5b: Deep: the kept sound through the STFT, everything else N frames late with it ----
        if (deepCur) for (int i = 0; i < m; i++) {
            now = t0 + i; const Knobs& kb = kn[i0 + i]; double y[2];
            const double au[BhDeep::kAux] = {exV[i][0], exV[i][1], hkV[i][0], hkV[i][1], sw1[i][0], sw1[i][1], drV2[i][0], drV2[i][1]}; double ao[BhDeep::kAux];
            dp.tick(oo[i][0], oo[i][1], 0.5 * (xSp[i0 + i][0] + xSp[i0 + i][1]), au, y[0], y[1], ao, [&](const double* E, int G) { deepHop(E, G, kb.d, kb.tex, kb.T, kb.hold, kb.pa, kb.pe); });
            oo[i] = ld2(y); exV[i] = ld2(ao); hkV[i] = ld2(ao + 2); sw1[i] = ld2(ao + 4); drV2[i] = ld2(ao + 6);
        } else dp.feed(m, oo, xSp + i0, exV, hkV, sw1, drV2);   // Live: keep the rings warm, so a switch to Deep starts without a step
        // ---- frame by frame: Space, Listen, Mix, Level ----
        float* const aoL = s.hout ? auxOutL() : nullptr; float* const aoR = s.hout ? auxOutR() : nullptr;
        const bool noSpace = sSp.v == 0 && sSp.target == 0 && !spRun && plR >= 1;
        for (int i = 0; i < m; i++) {
            const int c1 = i0 + i; now = t0 + i;
            // ---- E4: Place After (main = core + ring + ghost + orbit gets the space, Hawking is added dry) or Hawking (only it) ----
            const double spA = noSpace ? 0.0 : spLate ? spaceStep() : spAh[c1];
            if (s.place == 2 && !noSpace) { double x[2] = {hkV[i][0], hkV[i][1]}; spaceMix(x, spA); hkV[i] = ld2(x); }
            if (aoL) {   // AGC 8: the second output goes through the same dip and guard as the main one
                const double a0 = hkV[i][0] * dipNow, a1 = hkV[i][1] * dipNow;
                aoL[outAt + c1] += std::isfinite(a0) ? (float)a0 : 0.f; if (aoR) aoR[outAt + c1] += std::isfinite(a1) ? (float)a1 : 0.f;
            }
            const double kept = tk(sKept), swal = tk(sSwal), all = tk(sAll), mix = tk(sMix), lev = tk(sLevel);
            V2 mn = v2(kept) * oo[i] + v2(all) * exV[i] + v2(swal) * sw1[i];
            if (s.place == 1 && !noSpace) { double x[2] = {mn[0], mn[1]}; spaceMix(x, spA); mn = ld2(x); }
            const V2 dr = drV2[i], hk = hkV[i];
            if (idCand) {   // QS2 T6: count samples of sound where the full path gave exactly the input
                const V2 df = abs2(mn + v2(all) * hk - dr); const double dv = std::max(df[0], df[1]) + std::fabs(hk[0]) + std::fabs(hk[1]);
                if (dv > 1e-12 || fadeLeft > 0) idN = 0; else if (std::fabs(dr[0]) + std::fabs(dr[1]) > 1e-6) idN++;
            }
            const V2 wet = s.hout ? mn : mn + v2(all) * hk, o = (dr + (wet - dr) * v2(mix)) * v2(lev) * v2(dipNow);
            for (int ch = 0; ch < 2; ch++) {
                double x = o[ch];
                if (!std::isfinite(x)) { x = 0; if (!emDone) { emDone = true; emergency(); } }   // AGC 9: once a block
                (ch ? outR : outL)[outAt + c1] = (float)x;
            }
            flashStep(kn[c1].trig);
        }
        now = nowEnd;
    }
    static BH_INLINE double tk(Smoother& x) { return x.moving() ? x.tick() : x.v; }
    // ---- E4: Space runs while it is up or its tail still sounds (half a second of silence ends it); its amount this frame ----
    double spaceStep() {
        if (plR < 1) plR = std::min(1.0, plR + iMs10);
        const double a = tk(sSp) * plR;
        spRun = sSp.target > 0 || a > 0 || (spRun && spc.quiet < (long)(0.5 * sr));
        return a;
    }
    // ---- E5: the display report ----
    void flashStep(bool trig) {
        if (trig) { flash = 1; if (now - drLastTrig > drGap) drTrig++; drLastTrig = now; } else flash *= cFlash;   // a hit counts once
        if (flash > flashPk) flashPk = flash;
        if (s.dshow && ++drC >= drWin) { drC = 0; report(); }
    }

    // ---- E3b, after pass 2 (dsp 3.7 to 3.9). y: the kept sound, gets the Photon ring added; ex: Orbit; hk: Hawking ----
    // all four off and settled: the lines take silence, nothing else runs
    void extrasRest(int m, bool trig, long long at) {
        if (trig) lastTrigNow = at;
        for (int i = 0; i < m; i++) { xW++; rgL[xW & rgMask] = rgR[xW & rgMask] = 0.f; obL[xW & obMask] = obR[xW & obMask] = 0.f; hwL[xW & hwMask] = hwR[xW & hwMask] = 0.f; }
        rOn = oOn = false; oLive = 0; if (hTauC >= 0) { hTauC = -1; hEnv = 0; for (auto& h : hhp) h.reset(); nHp[0] = nHp[1] = nLp[0] = nLp[1] = nHx[0] = nHx[1] = 0; }
        for (auto& b : glowF) b.reset();
    }
    void extras(double* y, const double* swv, double* ex, double* hk, bool trig, const double* rk) {   // rk: this frame's ring knobs (sound())
        xW++;
        const double e = rk[0], f = rk[1], orb = rk[2], gap = rk[3], glow = rk[4]; const bool rNow = rk[5] != 0;
        rgL[xW & rgMask] = (float)ringA[0]; rgR[xW & rgMask] = (float)ringA[1];
        if (rNow) {
            double sc[2] = {0, 0}, tn = 0, fn = 1, gk = gap;
            const double mx = (double)rgMask - 4, ms1 = 0.001 * sr;
            for (int n = 1; n <= 6; n++) {
                tn += std::max(gk, ms1); gk *= 0.6; fn *= f;
                const double w = clampd(orb - n + 1, 0, 1);
                if (w > 0) { const double g = fn * w; sc[0] += g * rdv(rgL.data(), rgMask, xW, tn, mx); sc[1] += g * rdv(rgR.data(), rgMask, xW, tn, mx); }
            }
            for (int ch = 0; ch < 2; ch++) {
                y[ch] += (e - 1) * ringA[ch] + e * sc[ch];
                if (glow > 0) y[ch] += glow * glowF[ch].t(e * (ringA[ch] + sc[ch])); else glowF[ch].reset();
            }
        }
        // Orbit: a feedback loop fed by the sound in mid-fall; Inspiral shortens it on the real law until it merges
        const double cap = tk(sCap), P0 = tk(sOper), fb = tk(sFb);
        oOn = cap > 0 || sCap.target > 0 || oLive > 1e-9;
        if (trig) { if (now - lastTrigNow > (long long)(0.040 * sr)) orbitEvent(P0); lastTrigNow = now; }
        if (oOn) {
            const double m = std::min(s.mass / 100, 1.0), fd = cap * std::sqrt(std::max(0.0, 1 - fb * fb)) * m;
            double D = P0, og = 1;
            if (s.insp > 0) {
                if (!oMerged) {
                    const double x = (double)(now - oT0) / std::max(1.0, oTc);
                    if (x < 1) {
                        const double l1 = std::log(1 - x);
                        D = oP0 * std::exp(0.375 * l1);
                        const double ratio = 1 + 0.375 * (oP0 / oTc) * std::exp(-0.625 * l1);
                        if (ratio >= 8 || D <= 0.001 * sr) { oMerged = true; oMgT = 0; }
                    } else { oMerged = true; oMgT = 0; D = 0.001 * sr; }
                } else D = std::max(oD, 0.001 * sr);
                og = std::min(std::exp(2.0 / 3 * std::log(std::max(1e-9, oP0 / std::max(D, 1.0)))), 4.0);
            }
            if (ogX != 0) { og += ogX; ogX *= ogK; if (std::fabs(ogX) < 1e-7) ogX = 0; }   // AGC 7: Inspiral turned to 0 fades its gain
            ogLast = og;
            oD = D;
            if (oMg != oMgT) { oMg += oMgT > oMg ? c10 : -c10; if (oMg < 0) oMg = 0; if (oMg > 1) oMg = 1; if (std::fabs(oMg - oMgT) < c10) oMg = oMgT; }
            if (oGold > 0) { oGold -= c10; if (oGold < 0) oGold = 0; }
            if (oGnew < 1) { oGnew += c10; if (oGnew > 1) oGnew = 1; }
            const double mx = (double)obMask - 4;
            double lv = 0;
            for (int ch = 0; ch < 2; ch++) {
                std::vector<float>& L = ch ? obR : obL;
                double rd2 = oGnew * rdv(L.data(), obMask, xW - 1, D - 1, mx);
                if (oGold > 0) rd2 += oGold * rdv(L.data(), obMask, xW - 1, oDold - 1, mx);
                rd2 *= oMg;
                const float wv = (float)(fd * oFeed[ch] + fb * rd2);
                L[xW & obMask] = wv;
                if (wv > 1e-8f || wv < -1e-8f) oQuietW = 0;   // task NB: how long the loop has only taken values under -160 dB
                ex[ch] = rd2 * og; lv += std::fabs(rd2);
            }
            oLive += (lv - oLive) * 0.001;
            // task NB (API-38b's 'NB needs'): once everything the loop can still read (the last max(D, old D) + 8 frames written)
            // is under -160 dB, the loop is cleared, so Space gets an input of exactly 0 and the device can stop with the sound
            // (Inspiral Riser ran ~13 s longer on a trickle)
            oQuietW++;
            if (oQuietW > (long)std::min((double)obMask, std::max(D, oGold > 0 ? oDold : 0.0) + 8)) {
                if (!oDead) { std::fill(obL.begin(), obL.end(), 0.f); std::fill(obR.begin(), obR.end(), 0.f); oLive = 0; ex[0] = ex[1] = 0; oDead = true; }
            } else oDead = false;
        } else { obL[xW & obMask] = 0.f; obR[xW & obMask] = 0.f; oLive = 0; }
        // Hawking: the swallowed sound, high-passed by its temperature, with a noise shimmer, Radiation dB, Delay later
        const double hg = tk(sHawk), hd = tk(sHdel), tau = tk(sTau);
        hOn = hg > 0 || sHawk.target > 0;
        if (hOn) {
            if (std::fabs(tau - hTauC) > 1e-4) {
                hTauC = tau;
                Bq b; b.make(40 * std::pow(100.0, tau), sr, true);
                for (auto& h : hhp) { const double z1 = h.z1, z2 = h.z2; h = b; h.z1 = z1; h.z2 = z2; }
                const double fcn = 500 * std::pow(16.0, tau), a = fcn * 0.6484197773255048, bb = std::min(fcn * 1.5422108254079407, 0.45 * sr);
                cNh = std::exp(-kTau * a / sr); cNl = 1 - std::exp(-kTau * bb / sr);
                hNorm = 1 / std::sqrt((1.0 / 3) / (sr / 2) * (kPi / 2) * bb * bb / (a + bb));
            }
            const double h0 = hhp[0].t(swv[0]), h1 = hhp[1].t(swv[1]);
            const double am = 0.5 * (std::fabs(h0) + std::fabs(h1));
            hEnv += (am - hEnv) * (am > hEnv ? cHu : cHd);
            double hv[2] = {h0, h1};
            for (int ch = 0; ch < 2; ch++) {
                hSeed[ch] = hSeed[ch] * 1664525u + 1013904223u;
                const double w = hSeed[ch] / 2147483648.0 - 1;
                const double hp = cNh * (nHp[ch] + w - nHx[ch]); nHx[ch] = w; nHp[ch] = hp;   // first-order high pass
                nLp[ch] += (hp - nLp[ch]) * cNl;                                              // first-order low pass
                hv[ch] += 0.7 * tau * hEnv * nLp[ch] * hNorm;
            }
            hwL[xW & hwMask] = (float)hv[0]; hwR[xW & hwMask] = (float)hv[1];
            const double mx = (double)hwMask - 4;
            hk[0] = hg * rdv(hwL.data(), hwMask, xW, hd, mx); hk[1] = hg * rdv(hwR.data(), hwMask, xW, hd, mx);
            hawkLvl += (0.5 * (hk[0] * hk[0] + hk[1] * hk[1]) - hawkLvl) * 0.0004;
        } else {
            hwL[xW & hwMask] = 0.f; hwR[xW & hwMask] = 0.f;   // off: the delay line fills with silence
            if (hTauC >= 0) { hTauC = -1; hEnv = 0; for (auto& h : hhp) h.reset(); nHp[0] = nHp[1] = nLp[0] = nLp[1] = nHx[0] = nHx[1] = 0; }
        }
    }
    // dsp 3.9: an event (a trigger with no other in the 40 ms before) restarts the inspiral; a merged or shortened loop gets a new head at Period
    // AGC 7: Inspiral moved while a loop rings: the loop length and its gain go on from where they are
    void inspChange(double old) {
        if (oMerged && s.insp > 0) return;   // already merged: the next event starts again
        if (s.insp > 0) {
            if (old > 0 && oP0 > 1 && oD > 1 && oD <= oP0) {   // same law, new speed: the point of the curve that gives today's D
                oTc = 3.75 * oP0 / (s.insp / 100);
                const double x0 = 1 - std::pow(oD / oP0, 1 / 0.375);
                oT0 = now - (long long)std::llround(x0 * oTc);
            } else { oP0 = oD > 1 ? oD : sOper.v; oT0 = now; oTc = 3.75 * oP0 / (s.insp / 100); }
        } else {   // Inspiral off: the loop goes back to Period through the head crossfade, its gain fades back to 1
            const double P0 = sOper.v;
            if (std::fabs(oD - P0) > 0.5) { oDold = oD; oGold = oGnew; oGnew = 0; oD = P0; }
            ogX = ogLast - 1; oMerged = false;
        }
    }
    void orbitEvent(double P0) {
        oT0 = now; oP0 = P0; oTc = s.insp > 0 ? 3.75 * P0 / (s.insp / 100) : 0;
        if (oMerged || std::fabs(oD - P0) > 0.5) { oDold = oD; oGold = oMerged ? 0.0 : oMg * oGnew; oGnew = 0; oD = P0; }
        oMerged = false; oMgT = 1; oMg = 1;
    }

    // ---- E3c: Freeze (dsp 2.3). Per band, once per trigger, a grain is taken where the band has fallen to Hang (or to the
    // horizon) and looped by two readers half a grain apart; it sinks by Redshift more semitones and dies over Linger ----
    void takeGrain(int k, double D, long w) {   // D: how far the head is behind, w: the newest frame of the line
        const double P = per[k]; const int stp = P >= 96 ? (int)(P / 48) : 1, st2 = 2 * stp, half = (int)(P / 2);
        const long ia = std::max(0L, (long)std::lround(D));
        const int len = std::max(1, (int)(L0[k] / 2)), c0 = (int)std::lround(L0[k] / 2);
        const float* A = ln[k].data();
        double best = -1e300; long tau = c0;
        for (int d = std::max(1, c0 - half); d <= c0 + half; d += st2) {
            double ab = 0, bb = 0;
            for (int j = 0; j < len; j += st2) {
                const long pa = 2 * ((w - ia - j) & lnMask), pb = 2 * ((w - ia - d - j) & lnMask);
                const double a = (double)A[pa] + A[pa + 1], b = (double)A[pb] + A[pb + 1];
                ab += a * b; bb += b * b;
            }
            const double sc = ab / std::sqrt(bb + 1e-30);
            if (sc > best) { best = sc; tau = d; }
        }
        const long L = std::min(gzCap - 2, 2 * tau);
        double e2 = 0;
        for (int ch = 0; ch < 2; ch++) {
            float* g = gz[k][ch].data();
            for (long j = 0; j < L; j++) { const float v = A[2 * ((w - ia - (L - 1) + j) & lnMask) + ch]; g[j] = v; e2 += (double)v * v; }
        }
        const double rms = std::sqrt(e2 / (2.0 * std::max(1L, L)));
        if (rms < 1e-4 || L < 4) { gL[k] = 0; return; }   // under -80 dBFS: no ghost
        const double m = std::min(s.mass / 100, 1.0), sgn = s.blue ? 1.0 : -1.0, lg = s.linger * sr;
        gL[k] = L; gIL[k] = 1.0 / L; gN[k] = std::min(hangG * fzPk[k] / (1.414 * rms), 63.0957344480193);
        gRate[k] = rho[k]; gRmul[k] = std::exp2(sgn * s.shift / 12 / lg);
        gDim[k] = dimGain(k, m); gPh[k] = 0; gT[k] = 0; gEnv[k] = 1; gDec[k] = std::pow(10.0, -3 / lg); gEnd[k] = (long)(1.67 * lg); gFd[k] = 0;
    }
    // Dim's gain of band k at fall fl (the same law as control's cache)
    double dimGain(int b, double fl) const {
        const double x = s.dim / 100 * fl; if (x <= 0) return 1;
        if (!s.blue) { const double cut = 18000 * std::exp(x * -5.703782474656201), a4 = fc[b] / 18000, c4 = fc[b] / cut; return std::sqrt((1 + a4 * a4 * a4 * a4) / (1 + c4 * c4 * c4 * c4)); }
        const double cut = 20 * std::exp(x * 4.605170185988092), a4 = 20 / fc[b], c4 = cut / fc[b]; return std::sqrt((1 + a4 * a4 * a4 * a4) / (1 + c4 * c4 * c4 * c4));
    }
    void freeze(double* gh, int i, long w) {   // frame i of the chunk
        nGhost = 0;
        for (int k = 0; k < K; k++) {
            if (fzOn) {
                const double a = std::max(std::fabs(raw[k][i][0]), std::fabs(raw[k][i][1])); if (a > fzPk[k]) fzPk[k] = a;
                if (!fzTaken[k] && since(k) >= L0[k] + per[k] + ms10 && (qH[i][k] * qH[i][k] <= hangG || r[k] <= 0)) {
                    if (gL[k] > 0 && gFd[k] == 0) gFd[k] = (long)ms5;   // a ghost still sounds: fade it out over 5 ms first
                    else if (gL[k] == 0) { fzTaken[k] = true; takeGrain(k, daH[i][k], w); }
                }
            }
            if (gL[k] == 0) continue;
            nGhost++;
            const double Lg = (double)gL[k];
            double env = gT[k] < (long)ms10 ? (double)gT[k] * iMs10 * gEnv[k] : gEnv[k];
            if (gFd[k] > 0) { env *= (double)gFd[k] * iMs5; if (--gFd[k] == 0) { gL[k] = 0; continue; } }
            const double ph = gPh[k], ph2 = ph + 0.5 >= 1 ? ph - 0.5 : ph + 0.5;
            const double sx = kPi * ph, sv = bhSin(sx <= 1.5707963267948966 ? sx : kPi - sx), w1 = sv * sv;   // 0.5 - 0.5 cos(2 pi ph)
            const double g = gN[k] * env * gDim[k];
            const double x1 = ph * Lg, x2 = ph2 * Lg; const long i1 = (long)x1, i2 = (long)x2; const double f1 = x1 - i1, f2 = x2 - i2;
            const long j1 = i1 + 1 >= gL[k] ? 0 : i1 + 1, j2 = i2 + 1 >= gL[k] ? 0 : i2 + 1;
            for (int ch = 0; ch < 2; ch++) {
                const float* G = gz[k][ch].data();
                const double a = G[i1] + (G[j1] - G[i1]) * f1, b = G[i2] + (G[j2] - G[i2]) * f2;
                gh[ch] += g * (w1 * a + (1 - w1) * b);
            }
            gPh[k] += gRate[k] * gIL[k]; if (gPh[k] >= 1) gPh[k] -= std::floor(gPh[k]);
            gRate[k] *= gRmul[k]; gEnv[k] *= gDec[k];
            if (++gT[k] >= gEnd[k]) gL[k] = 0;
        }
        frzLvl += (0.5 * (gh[0] * gh[0] + gh[1] * gh[1]) - frzLvl) * 0.0004;
    }

    // E4: the Space knob crosses dry and wet at equal power (dsp 4.2); x is replaced by the mix. Space 0 (and its tail gone): not run
    void spaceMix(double* x, double a) {
        if (!spRun) return;
        const bool up = sSp.target > 0;
        double in[2] = {up || a > 0 ? x[0] : 0.0, up || a > 0 ? x[1] : 0.0}, w[2];
        spc.tick(in, w, up);
        const double th = a * 1.5707963267948966, cg = bhSin(1.5707963267948966 - th), sg = bhSin(th);
        x[0] = cg * x[0] + sg * w[0]; x[1] = cg * x[1] + sg * w[1];
    }

    void process(const float* IL, const float* IR, float* oL, float* oR, int n) override {
        NodeFloatState fz;   // flush-to-zero and denormals-are-zero for this call (restored on return): no denormal stalls
        const bool first = lastPv < 0;
        const bool msgMoved = pv != lastPv;
        if (pv != lastPv) {
            const Sw cur = swOf(s);   // s always holds the switches that play
            const double inspOld = s.insp;
            readSettings();
            if (!first && s.insp != inspOld && oOn) inspChange(inspOld);
            if (!first) {   // a switch moved: the old one plays until the bottom of the dip
                const Sw nw = swOf(s);
                if (swDiff(nw, cur)) { swNew = nw; swPending = true; swTo(s, cur); } else swPending = false;
            }
            targets(first); lastPv = pv;
            if (first) { whiteCur = s.white; laCur = laWant; if (Kwant != K) build(Kwant); resetBands(); deepCur = s.deep && !s.white; if (deepCur) { dp.reset(); deepGroups(); } }
            else {
                if (Kwant != K) rebuildPending = true;
                if (s.white != whiteCur || laWant != laCur || (s.deep && !s.white) != deepCur) modePending = true;   // White or Deep on or off, or the look-ahead moved
                if (deepCur && s.grain != gCur) rebuildPending = true;
                if ((rebuildPending || modePending || swPending) && fadeLeft <= 0) fadeLeft = 2 * fadeLen;
            }
        } else if ((!s.hfree || !s.hdfree || !s.ofree || !s.pdfree) && bpm() != lastBpm) { targets(false); if (idOn) idLeave(); }   // AGC 2: synced times follow a tempo change, once
        if (idOn && (msgMoved || !idCalm())) idLeave();   // QS2 T6: any message leaves the identity path
        idCand = !idOn && !first && idCalm();   // this block may count toward it
        const double senseF = dbToGain(s.sense), linkF = dbToGain(s.sense / 4);
        // ---- outside triggers and the smoothed knobs move frame by frame; the sound follows in pieces (sound()) ----
        const bool onsets = s.trig == 0 || s.trig == 3 || (s.trig == 2 && !keyL);   // Sidechain with no key connected: own onsets
        const bool grid = s.trig == 1 || s.trig == 3;
        const bool key = s.trig == 2 && keyL;
        const float* kL = keyL ? keyL + keyPos : nullptr; const float* kR = keyR ? keyR + keyPos : kL;
        const double beatPerFrame = bpm() / 60 / sr, gstep = std::max(1e-6, s.gbeats);
        const long peakN = std::max(minPeak, steps(0.005));
        if (!grid) gridIdx = NAN;
        const V2 vThr = v2(thr), vSense = v2(senseF), vUp = v2(cUp), vDown = v2(cDown);
        const bool slowOn = !noOnsets;
        const bool sLate = !idOn; outL = oL; outR = oR;
        emDone = false;
        for (int i0 = 0, m = 0; i0 < n; i0 += m) {
            // ---- a chunk: the input, Space Before, the dip (then one frame at a time) ----
            if (fadeLeft <= 0 && (rebuildPending || modePending || swPending)) fadeLeft = 2 * fadeLen;   // arrived while a dip was rising
            m = fadeLeft > 0 ? 1 : std::min(n - i0, kChunk);
            outAt = i0; spLate = sLate && m > 1 && s.place != 0;
            for (int j = 0; j < m; j++) {
                double xl0 = IL[i0 + j], xr0 = IR[i0 + j];
                if (!std::isfinite(xl0) || !std::isfinite(xr0)) { xl0 = std::isfinite(xl0) ? xl0 : 0.0; xr0 = std::isfinite(xr0) ? xr0 : 0.0; }   // AGC 9
                xIn[j][0] = xSp[j][0] = xl0; xIn[j][1] = xSp[j][1] = xr0; spAh[j] = 0;
                if (sLate && !spLate) { spAh[j] = spaceStep(); if (s.place == 0) spaceMix(xSp[j], spAh[j]); }   // Before: the whole device works on the mix (the detector hears the space too)
            }
            dipNow = 1;
            if (fadeLeft > 0) {   // ---- Grain changed: the bank is rebuilt at the bottom of a 5 ms dip ----
                if (swPending && fadeLeft == fadeLen) { if (swNew.place != s.place) plR = 0; swTo(s, swNew); swPending = false; epoch++; targets(false); }
                if (rebuildPending && fadeLeft == fadeLen) { build(Kwant); resetBands(); rebuildPending = false; if (deepCur) deepGroups(); }
                if (modePending && fadeLeft == fadeLen) { whiteCur = s.white; laCur = laWant; resetBands(); modePending = false;
                    const bool dw = s.deep && !s.white; if (dw != deepCur || dw) { if (dw) { dp.clearOut(); dipHold = dp.latency(); deepGroups(); } deepCur = dw; }
                    if (whiteCur && laCur > 0 && now - idLeftAt < lnMask) dipHold = std::max(dipHold, laCur + (long)(0.06 * sr)); }
                const double lin = fadeLeft > fadeLen ? (double)(fadeLeft - fadeLen) / fadeLen : 1 - (double)fadeLeft / fadeLen;
                dipNow = lin * lin * (3 - 2 * lin);   // E5: an S curve, no corner at the ends
                if (dipHold > 0) { dipHold--; dipNow = 0; fadeLeft++; }   // E5b: into Deep, silent while the overlap-add fills
                fadeLeft--;
            }
            // ---- the detector ladder on the mono sum (dsp 1.2): each band's level ----
            {
                double rest[kChunk];
                for (int j = 0; j < m; j++) rest[j] = 0.5 * (xSp[j][0] + xSp[j][1]);
                for (int b = 0; b < K - 1; b++) {
                    Bq2 &A = det[b][0], &B = det[b][1]; const V2 a0 = A.b0, a1 = A.b1, aa = A.a1, ab = A.a2; V2 az = A.z1, aw = A.z2, bz = B.z1, bw = B.z2;   // the same filter twice
                    for (int j = 0; j < m; j++) {
                        const V2 x = v2(rest[j]), t = a0 * x, y = t + az; az = a1 * x - aa * y + aw; aw = t - ab * y;
                        const V2 u = a0 * y, z = u + bz; bz = a1 * y - aa * z + bw; bw = u - ab * z;
                        aBand[j][b] = std::fabs(z[0]); rest[j] = z[1];
                    }
                    A.z1 = az; A.z2 = aw; B.z1 = bz; B.z2 = bw;
                }
                for (int j = 0; j < m; j++) aBand[j][K - 1] = std::fabs(rest[j]);
                for (int b = 0; b < K; b += 2) {   // and its follower
                    V2 E = ld2(e + b); const V2 cA = ld2(cAtt + b), cR = ld2(cRel + b);
                    for (int j = 0; j < m; j++) { const V2 a = ld2(aBand[j] + b); E += (a - E) * sel2(gt2(a, E), cA, cR); st2(eH[j] + b, E); }
                }
            }
            // the smoothed knobs, one row a frame (the identity path leaves them where they are)
            bool mv = false;
            for (const Smoother* x : {&sFloor, &sTex, &sHor, &sHold, &sPlunge, &sP, &sSpin, &sWid, &sHeat}) mv = mv || x->moving();
            const Knobs k0 = {sFloor.v, sTex.v, sHor.v, sHold.v, sPlunge.v, sP.v, sSpin.v, sWid.v, sHeat.v, -1, false};
            tChunk = now + 1; segAt = 0;
            for (int j = 0; j < m; j++) {
                const int i = i0 + j; Knobs& kb = kn[j];
                // ---- outside triggers: the grid tick, the key's onset ----
                bool outside = false; anyTrig = false; nTrig = 0; now++;
                if (grid) {
                    const double beat = (double)c.beat0 + (winStart + winOff + i) * beatPerFrame;   // AGC 1: where this call sits in its 128-frame window
                    const double idx = std::floor(beat / gstep + 1e-9);
                    if (std::isnan(gridIdx)) { gridIdx = idx; if (beat / gstep - idx < beatPerFrame / gstep) outside = true; }
                    else if (idx != gridIdx) { gridIdx = idx; outside = true; }
                    kb.gridNext = (double)now + ((idx + 1) * gstep - beat) / beatPerFrame;   // White with Grid: the next tick is known
                } else kb.gridNext = -1;
                if (key) {
                    const double a = 0.5 * std::fabs((double)kL[i] + (double)kR[i]);
                    keyE += (a - keyE) * (a > keyE ? cKeyA : cKeyR);
                    keyS += (keyE - keyS) * (keyE > keyS ? cUp : cDown);
                    if (keyLock > 0) keyLock--;
                    else if (keyE > thr && keyE > keyS * senseF) { outside = true; keyLock = lockN; keyS = keyE; }
                }
                if (!mv || idOn) { const double gn = kb.gridNext; kb = k0; kb.gridNext = gn; }
                else {
                    kb.d = tk(sFloor); kb.tex = tk(sTex); kb.T = tk(sHor); kb.hold = tk(sHold); kb.pa = tk(sPlunge); kb.pe = tk(sP);
                    kb.spin = tk(sSpin); kb.wid = tk(sWid); kb.heat = tk(sHeat);
                }
                // steps 1 and 3: the slow level of every band, who starts, then the slow level's lock and the peak. The lock (40 ms
                // after a trigger) and the peak's time (Stable orbit and 5 ms) are asked for only while any band is inside them
                eN = eH[j];
                M2 anyS = {0, 0};
                bool own[kMaxK]; const double nd = (double)now;
                const bool lk = nd - detMax < (double)lockN, pkOn = !idOn && nd - arrMax < kb.hold + (double)peakN;
                if (slowOn) {
                    if (!lk) for (int b = 0; b < K; b += 2) {
                        const V2 E = ld2(eN + b); V2 S1 = ld2(sl + b); S1 += (E - S1) * sel2(gt2(E, S1), vUp, vDown); st2(sl + b, S1);
                        anyS |= gt2(E, vThr) & gt2(E, S1 * vSense);
                    }
                    else for (int b = 0; b < K; b += 2) {
                        const V2 E = ld2(eN + b); V2 S1 = ld2(sl + b); S1 += (E - S1) * sel2(gt2(E, S1), vUp, vDown);
                        const M2 lock = gt2(ld2(detLast + b), v2(nd - (double)lockN));
                        anyS |= gt2(E, vThr) & gt2(E, S1 * vSense) & ~lock;
                        if (!idOn) S1 = sel2(lock & gt2(E, S1), E, S1);
                        st2(sl + b, S1);
                    }
                }
                if (pkOn) for (int b = 0; b < K; b += 2) { const V2 E = ld2(eN + b), P1 = ld2(pk + b); st2(pk + b, sel2(lt2(v2(nd) - ld2(arr + b), v2(kb.hold + (double)peakN)) & gt2(E, P1), E, P1)); }
                const bool starts = onsets && any2(anyS);
                if (starts) for (int b = 0; b < K; b++) own[b] = detAge(b) >= lockN && eN[b] > thr && eN[b] > sl[b] * senseF;
                auto before = [&] { if (!idOn && segAt < j) { sound(segAt, j - segAt); segAt = j; } };   // the sound up to here still plays without what comes now
                if (outside) { before(); for (int b = 0; b < K; b++) trigger(b, true); }
                else if (starts) { before(); for (int b = 0; b < K; b++) if (own[b]) { trigger(b, false); tOwn[b] = tTrig[b] = now; ownLast = now; triggers++; } }
                // step 2: linked onsets (a broad hit pulls in the bands around it)
                if (onsets && now - ownLast < linkWin) {
                    int nOwn = 0, kmin = kMaxK, kmax = -1;
                    for (int b = 0; b < K; b++) if (now - tOwn[b] < linkWin) nOwn++;
                    if (nOwn >= linkCount) {
                        for (int b = 0; b < K; b++) if (now - tTrig[b] < spanWin) { kmin = std::min(kmin, b); kmax = std::max(kmax, b); }
                        for (int b = 0; b < K; b++) {
                            if (detAge(b) < lockN || eN[b] <= thr) continue;
                            if ((b >= kmin - reach && b <= kmax + reach) || eN[b] > sl[b] * linkF) { before(); trigger(b, false); tTrig[b] = now; }
                        }
                    }
                }
                kb.trig = anyTrig;
                if (idOn) {   // QS2 T6: the identity path (the input times Level, as the full path gives it here)
                    dlyW++; dlyL[dlyW & dlyMask] = (float)xIn[j][0]; dlyR[dlyW & dlyMask] = (float)xIn[j][1];
                    const double lev = tk(sLevel) * dipNow;
                    double o0 = xIn[j][0] * lev, o1 = xIn[j][1] * lev;
                    if (!std::isfinite(o0)) o0 = 0; if (!std::isfinite(o1)) o1 = 0;
                    oL[i] = (float)o0; oR[i] = (float)o1;
                    flashStep(anyTrig);
                    continue;
                }
                // White: the onsets the late sound has reached now
                if (whiteCur && laCur > 0) for (int b = 0; b < K; b++) while (qN[b] > 0 && qT[b][wqH[b]] + laCur <= now) { before(); const bool o = qO[b][wqH[b]]; wqH[b] = (wqH[b] + 1) % kQ; qN[b]--; arrive(b, o); }
                kb.trig = anyTrig;
                if (sSmr.moving()) kSmr = sSmr.tick(); if (sTrb.moving()) kTrb = sTrb.tick(); if (sDop.moving()) kDop = sDop.tick(); if (sMs.moving()) kMs = sMs.tick();
                // steps 4 and 5: radius and target gain every kCtl samples (and at once on any trigger, so attacks stay exact);
                // the smoothed values move every sample
                if (anyTrig || snapCtl || ++ctl >= kCtl) {
                    before();
                    ctl = 0; control(kb.d, kb.tex, kb.T, kb.hold, kb.pa, kb.pe, kb.gridNext);
                    // tuning (BH1 reference): the new target is reached in a straight line over the next control step; a band that
                    // has just triggered takes it at once (attacks stay exact)
                    if (!anyTrig && kCtl > 1) for (int b = 0; b < K; b += 2) {
                        const V2 ck = v2((double)kCtl), cd = v2(ctlDt), rr = ld2(r + b), ls = ld2(lagS + b), rh = ld2(rho + b);
                        st2(qd + b, (ld2(qt + b) - ld2(qr + b)) / ck); st2(fwD + b, (v2(4) * rr * (v2(1) - rr) * ld2(cDim + b) - ld2(fwC + b)) / ck);
                        st2(lagD + b, (ls - ld2(lagP + b)) / cd); st2(lagC + b, ls); st2(lagP + b, ls);
                        st2(rhoD + b, (rh - ld2(rhoP + b)) / cd); st2(rhoC + b, rh); st2(rhoP + b, rh);
                    }
                    else for (int b = 0; b < K; b++) {
                        const double fw = 4 * r[b] * (1 - r[b]) * cDim[b];
                        if (since(b) == 0 || kCtl <= 1) { qr[b] = qt[b]; qd[b] = 0; lagC[b] = lagP[b] = lagS[b]; lagD[b] = 0; fwC[b] = fw; fwD[b] = 0; rhoC[b] = rhoP[b] = rho[b]; rhoD[b] = 0; }
                        else {
                            qd[b] = (qt[b] - qr[b]) / kCtl; fwD[b] = (fw - fwC[b]) / kCtl;
                            lagD[b] = (lagS[b] - lagP[b]) / ctlDt; lagC[b] = lagP[b] = lagS[b];
                            rhoD[b] = (rho[b] - rhoP[b]) / ctlDt; rhoC[b] = rhoP[b] = rho[b];
                        }
                    }
                }
                // the display report reads every band as it stands: the sound catches up on the frame it falls on
                if (j + 1 == m || (s.dshow && drC + (j + 1 - segAt) >= drWin)) { sound(segAt, j + 1 - segAt); segAt = j + 1; }
            }
            std::memcpy(e, eH[m - 1], sizeof e); eN = e;
        }
        if (idCand && idN >= (long)(0.1 * sr) && idCalm()) idOn = true;
        else if (!idCand) idN = 0;
    }
    // contract 4 and docs/black-hole-display.md: 0..23 band levels in dB (what the band lets through, lows first), 24..47 the
    // radii r' (1 = in orbit), 48 attack flash, 49 spin phase, 50 orbit phase, 51 orbit level dB, 52 Hawking level dB, 53 freeze
    // 0..1, 54 redshift now in semitones (positive = down), 55 triggers counted. Bands past K read as silent and in orbit.
    static float drDb(double a) { return (float)(a > 1e-6 ? 20 * std::log10(a) : -120.0); }
    void report() {
        for (int b = 0; b < kMaxK; b++) {
            const bool on = b < K;
            drV[b] = on ? drDb(eN[b] * q[b] * q[b]) : -120.f;
            drV[kMaxK + b] = on ? (float)clampd(rP[b], 0, 1) : 1.f;
        }
        drV[48] = (float)clampd(flashPk, 0, 1); flashPk = flash;
        { int bm = -1; double wm = 0.005; for (int b = 0; b < K; b++) if (ws[b] > wm) { wm = ws[b]; bm = b; }
          drV[49] = bm >= 0 ? (float)sph[bm] : 0.f; }   // the spin phase of the band that falls most
        drV[50] = oOn && oD > 1 ? (float)std::fmod((double)(now - oT0) / oD, 1.0) : 0.f;
        drV[51] = drDb(0.5 * oLive);
        drV[52] = (float)(hawkLvl > 1e-12 ? 10 * std::log10(hawkLvl) : -120.0);
        drV[53] = K > 0 ? (float)clampd((double)nGhost / K, 0, 1) : 0.f;
        drV[54] = (float)(-redNow);
        drV[55] = (float)drTrig;
        for (float& v : drV) if (!std::isfinite(v)) v = 0;
        drSeq++;
    }
    int drRead(float* o, uint32_t& seq) const override {
        if (!s.dshow || drSeq == 0) return 0;
        seq = drSeq; for (int k = 0; k < kDrN; k++) o[k] = drV[k]; return kDrN;
    }
    bool emDone = false;
    void emergency() {
        for (int i = 0; i < kMaxK - 1; i++) { det[i][0].reset(); det[i][1].reset(); p1[i].reset(); p2[i].reset(); }
        resetBands();
        for (auto& v : ln) std::fill(v.begin(), v.end(), 0.0f);
        for (auto& a : aBand) for (double& v : a) v = 0;
        for (auto& a : eH) for (double& v : a) v = 0;
        for (auto* v : {&rgL, &rgR, &hwL, &hwR, &obL, &obR, &dlyL, &dlyR}) std::fill(v->begin(), v->end(), 0.0f);
        for (auto& b : glowF) b.reset();
        for (auto& b : hhp) b.reset();
        spc.reset(); dp.reset(); if (deepCur) deepGroups();   // AGC 9: the group state too
        hEnv = 0; oLive = 0; oMerged = false; oGold = 0; oGnew = 1; oMg = oMgT = 1; hTauC = -1;
        snapCtl = true;
    }
    std::vector<std::pair<std::string, double>> meters() const override { return {{"bands", (double)K}, {"triggers", (double)triggers}, {"redshift", redNow}, {"splices", (double)splices}, {"hawking", hawkLvl > 0 ? 10 * std::log10(hawkLvl) : -200},
        {"freeze", frzLvl > 0 ? 10 * std::log10(frzLvl) : -200}, {"lookahead", (double)laCur}}; }
    void flushTiny() override {}
};

}  // namespace bh2
}  // namespace al
