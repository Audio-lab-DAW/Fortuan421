// MIDI clock and time code in 421Thalamus (task NGP8, 21 Dec 2026; the page's midi.sync, FT-F39).
//   SyncGen   on the device's thread, block by block: from the transport (playing, the graph frame the block's first sample
//             plays, frames per beat, the rate) the messages other devices follow, each at its sample in the block:
//             clock (0xF8, 24 a beat), Start (0xFA) from the song's start, Song Position (0xF2) + Continue (0xFB) from
//             anywhere else and after a jump while playing, Stop (0xFC); MIDI Time Code: quarter frames (0xF1, four a frame)
//             and a full-frame message (F0 7F 7F 01 01 hh mm ss ff F7) on start and on a jump; 24, 25, 29.97 drop-frame, 30 fps.
//   SyncFollow  what another device sends (any thread, with the time each byte came): the tempo from its clock, Start,
//             Continue, Stop, Song Position, and the time from MTC (quarter frames or full frames).
// No allocation, no lock; the engine passes the messages to the app through a ring (thal::syncDrain).
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <cstring>
#include <vector>

namespace al {
namespace sync {

struct Msg { int off = 0; uint8_t len = 0; uint8_t b[10] = {}; };

// hh:mm:ss:ff of a time in seconds at fps (29.97 = drop-frame: frame numbers 0 and 1 skipped each minute except every tenth)
inline void timecode(double sec, double fps, int& hh, int& mm, int& ss, int& ff) {
    if (sec < 0) sec = 0;
    if (std::fabs(fps - 29.97) < 0.01) {
        long long fr = (long long)std::floor(sec * 30000.0 / 1001.0);
        const long long D = fr / 17982, M = fr % 17982;   // frames in ten minutes
        fr += 18 * D + (M > 1 ? 2 * ((M - 2) / 1798) : 0);
        ff = (int)(fr % 30); ss = (int)(fr / 30 % 60); mm = (int)(fr / 1800 % 60); hh = (int)(fr / 108000 % 24);
        return;
    }
    const int F = (int)std::lround(fps);
    const long long fr = (long long)std::floor(sec * F + 1e-9);
    ff = (int)(fr % F); ss = (int)(fr / F % 60); mm = (int)(fr / ((long long)F * 60) % 60); hh = (int)(fr / ((long long)F * 3600) % 24);
}
inline int rateCode(double fps) { return fps < 24.5 ? 0 : fps < 25.5 ? 1 : fps < 29.99 ? 2 : 3; }
inline double fpsOfCode(int c) { return c == 0 ? 24 : c == 1 ? 25 : c == 2 ? 29.97 : 30; }

// The song's beats on the engine's line (task W2-F): w = beats at the line's one tempo (what frames count), b = the song's own
// beats, both rising; before the first point the line's tempo, after the last one `end` song beats per line beat.
struct BeatMap {
    std::vector<double> w, b; double end = 1;
    static double at(const std::vector<double>& x, const std::vector<double>& y, double v, double after) {
        const size_t N = x.size(), i = (size_t)(std::upper_bound(x.begin(), x.end(), v) - x.begin());
        if (i == 0) return y[0] + (v - x[0]);
        if (i >= N) return y[N - 1] + (v - x[N - 1]) * after;
        return y[i - 1] + (v - x[i - 1]) * (y[i] - y[i - 1]) / (x[i] - x[i - 1]);
    }
    double beat(double line) const { return at(w, b, line, end); }
    double line(double beat) const { return at(b, w, beat, 1 / end); }
};

struct SyncGen {
    bool clock = true, mtc = false; double fps = 25;
    // state
    bool was = false; long long next = -1;   // the frame the next block should start at while playing (-1 none)
    long long pulse = 0, qf = 0;             // the next clock pulse / quarter frame to send
    const BeatMap* map = nullptr;            // the song's tempo changes (null: one tempo, fpb)
    // another map while playing: the pulses go on from the song beat the next block starts at
    void setMap(const BeatMap* m) { map = m; if (was) again = true; }
    bool again = false;
    template <class Emit> void block(bool playing, long long f0, double fpb, double rate, int frames, Emit&& emit) {
        if (!(fpb > 0) || !(rate > 0) || frames <= 0) return;
        if (!playing || f0 < 0) {
            if (was) { if (clock) one(emit, 0, 0xFC); was = false; next = -1; }
            return;
        }
        const bool jump = was && next >= 0 && std::llabs(f0 - next) > 2;
        if (again && was && !jump) pulse = (long long)std::ceil((map ? map->beat(f0 / fpb) : f0 / fpb) * 24 - 1e-6);
        again = false;
        if (!was || jump) {
            const double beat = map ? map->beat(f0 / fpb) : f0 / fpb;
            if (jump && clock) one(emit, 0, 0xFC);
            if (clock) {
                if (std::fabs(beat) < 1e-6) one(emit, 0, 0xFA);
                else {
                    const int sp = (int)std::max(0.0, std::min(16383.0, std::floor(beat * 4 + 1e-9)));
                    Msg m; m.off = 0; m.len = 3; m.b[0] = 0xF2; m.b[1] = (uint8_t)(sp & 127); m.b[2] = (uint8_t)(sp >> 7); emit(m);
                    one(emit, 0, 0xFB);
                }
            }
            pulse = (long long)std::ceil(beat * 24 - 1e-9);
            if (mtc) {
                full(emit, 0, f0 / rate);
                qf = (long long)std::ceil(f0 / rate * fps * 4 - 1e-9);
                qf += (8 - qf % 8) % 8;   // quarter frames start a new group (piece 0)
            }
            was = true;
        }
        const long long f1 = f0 + frames;
        if (clock)
            for (;;) {
                const long long at = (long long)std::ceil((map ? map->line(pulse / 24.0) * fpb : pulse * fpb / 24.0) - (map ? 1e-6 : 1e-9));
                if (at >= f1) break;
                if (at >= f0) one(emit, (int)(at - f0), 0xF8);
                pulse++;
            }
        if (mtc)
            for (;;) {
                const double t = qf / (fps * 4);
                const long long at = (long long)std::ceil(t * rate - 1e-9);
                if (at >= f1) break;
                if (at >= f0) quarter(emit, (int)(at - f0), qf);
                qf++;
            }
        next = f1;
    }
    template <class Emit> static void one(Emit& emit, int off, uint8_t b) { Msg m; m.off = off; m.len = 1; m.b[0] = b; emit(m); }
    template <class Emit> void full(Emit& emit, int off, double sec) {
        int hh, mm, ss, ff; timecode(sec, fps, hh, mm, ss, ff);
        Msg m; m.off = off; m.len = 10;
        const uint8_t b[10] = {0xF0, 0x7F, 0x7F, 0x01, 0x01, (uint8_t)((rateCode(fps) << 5) | hh), (uint8_t)mm, (uint8_t)ss, (uint8_t)ff, 0xF7};
        std::memcpy(m.b, b, 10); emit(m);
    }
    // piece n of 8 carries a nibble of the time code of the group's first quarter frame (two frames per group)
    template <class Emit> void quarter(Emit& emit, int off, long long q) {
        const int n = (int)(q % 8); const long long g = q - n;
        int hh, mm, ss, ff; timecode(g / (fps * 4) + 1e-9, fps, hh, mm, ss, ff);
        int v = 0;
        switch (n) {
            case 0: v = ff & 15; break; case 1: v = ff >> 4; break; case 2: v = ss & 15; break; case 3: v = ss >> 4; break;
            case 4: v = mm & 15; break; case 5: v = mm >> 4; break; case 6: v = hh & 15; break; default: v = (hh >> 4) | (rateCode(fps) << 1); break;
        }
        Msg m; m.off = off; m.len = 2; m.b[0] = 0xF1; m.b[1] = (uint8_t)((n << 4) | v); emit(m);
    }
};

// following another device
struct SyncFollow {
    // what changed since the last take(): bits
    enum { kStart = 1, kStop = 2, kContinue = 4, kPos = 8, kTempo = 16, kTime = 32 };
    int changed = 0;
    bool running = false;
    double bpm = 0, posBeats = 0, timeSec = -1; int fpsCode = 1;
    double lastPulse = -1, iv[24] = {}; int ivN = 0, ivW = 0;
    int qn[8] = {}; int qHave = 0;
    uint8_t sx[12] = {}; int sxN = 0;
    void byte(uint8_t b, double t) {
        if (b == 0xF0) { sxN = 0; sx[sxN++] = b; return; }
        if (sxN > 0 && b < 0x80) { if (sxN < 12) sx[sxN++] = b; return; }
        if (b == 0xF7 && sxN > 0) {
            if (sxN == 9 && sx[1] == 0x7F && sx[3] == 0x01 && sx[4] == 0x01) {   // MTC full frame
                fpsCode = (sx[5] >> 5) & 3; setTime(sx[5] & 31, sx[6], sx[7], sx[8]);
            }
            sxN = 0; return;
        }
        sxN = 0;
        switch (b) {
            case 0xF8: {
                if (lastPulse >= 0) {
                    const double d = t - lastPulse;
                    if (d > 0.0005 && d < 0.25) { iv[ivW] = d; ivW = (ivW + 1) % 24; if (ivN < 24) ivN++; }
                    if (ivN >= 6) {
                        double s = 0; for (int i = 0; i < ivN; i++) s += iv[i];
                        const double nb = 60.0 / (24 * s / ivN), r = std::round(nb * 100) / 100;
                        if (std::fabs(r - bpm) >= 0.05) { bpm = r; changed |= kTempo; }
                    }
                }
                lastPulse = t;
                if (running) posBeats += 1.0 / 24;
                break;
            }
            case 0xFA: running = true; posBeats = 0; changed |= kStart; break;
            case 0xFB: running = true; changed |= kContinue; break;
            case 0xFC: running = false; changed |= kStop; break;
            default: break;
        }
    }
    void bytes(const uint8_t* b, int n, double t) {
        if (n >= 3 && b[0] == 0xF2) { posBeats = ((b[1] & 127) | ((b[2] & 127) << 7)) / 4.0; changed |= kPos; return; }
        if (n >= 2 && b[0] == 0xF1) { quarter(b[1]); return; }
        for (int i = 0; i < n; i++) byte(b[i], t);
    }
    void quarter(uint8_t d) {
        const int n = (d >> 4) & 7; qn[n] = d & 15; qHave |= 1 << n;
        if (n == 7 && qHave == 255) {
            fpsCode = (qn[7] >> 1) & 3;
            setTime(qn[6] | ((qn[7] & 1) << 4), qn[4] | (qn[5] << 4), qn[2] | (qn[3] << 4), qn[0] | (qn[1] << 4));
            qHave = 0;
        }
    }
    void setTime(int hh, int mm, int ss, int ff) {
        const double fps = fpsOfCode(fpsCode);
        timeSec = hh * 3600.0 + mm * 60.0 + ss + ff / (fps == 29.97 ? 30.0 : fps); changed |= kTime;
    }
    int take() { const int c = changed; changed = 0; return c; }
};

}  // namespace sync
}  // namespace al
