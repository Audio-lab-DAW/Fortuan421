// task NP 19 (lane V, 5 Dec): script devices (task XT-EX6's "script" in a device file, the small language of
// docs/script-language.md) in 421Brain, device type "xs". The page plays such a device with a worklet that runs JavaScript
// its own compiler (xtScCompile) wrote. This engine runs no user text and no JavaScript: the page compiles the same script
// (xtScLex and xtScParser, then its block 'task NP 19', npXsGen) into a small list of NUMBERS for a stack machine, and this
// file checks that list and runs it.
//
// What the page sends: p = {
//   c:  the program as JSON text {"nv": variables, "np": knobs, "k": [constants], "i": [init ops], "b": [block ops], "s": [sample ops]},
//   v:  the knob values (clamped to their ranges by the page, in the order of the script's param lines),
//   rs: a counter the page raises when Reset safety is pressed }.
//
// The ops (an op code, then its operands, all whole numbers):
//   1 k CONST    2 i LDV   3 i STV   4 i LDP   5 IN0   6 IN1   7 LDO0   8 LDO1   9 STO0   10 STO1   11 SR
//   12 MEMLD (index popped, ToInt32 & mask)   13 MEMST (value, then index popped)   14 NEG   15 NOT (x == 0 ? 1 : 0)
//   16 + 17 - 18 * 19 / 20 % 21 < 22 > 23 <= 24 >= 25 == 26 != 27 && 28 || (all give 1 or 0 like the page's JavaScript)
//   30 f CALL (f: sin cos tan tanh atan abs sqrt exp log floor ceil round sign min max pow clamp blend db noise, by index)
//   40 a JZ (jump to a when the popped value is exactly 0)   41 a JMP   42 d n LOOP (counter d = n)   43 d a NEXT (--counter d > 0: jump to a)
// The check before anything runs: every op known, operands in range, the stack never below 0 nor above 64 and empty at every
// jump and at its target, jumps forward except NEXT, loops 1..64 and 3 deep at most, at most 4096 ops per section, and the
// steps a sample can take (loops multiplied out) at most 4000 (the page refuses above 2000). A program that fails the
// check is left out: the device passes its input untouched (still through the safety stage).
//
// How it runs, as the page's worklet (xtScHost): blocks of 128 frames; the knobs glide (20 ms) and then follow at 0.3 per
// block; the first block sets them and runs init:; every block runs block:, every frame sample: with in0/in1 and out0/out1
// (out = in until set); outputs above 8 are clamped, a broken number (NaN) gives silence for that frame and then clears the
// variables and the memory (Float32, 131072) and runs init: again; a block that takes more than 1.5 times its own duration
// counts a strike, 6 strikes and the script is bypassed until Reset safety. noise() is a seeded xorshift (bounces equal).
// Then the safety stage (dev_xu.h's Safety, XT_SG ported) ALWAYS runs on the output.
// Close in sound, not bit for bit (streamline N1). Written for Fortuan 4:2:1; no third-party code.
#pragma once
#include <chrono>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include "dev_shape.h"
#include "dev_xu.h"
#include "device.h"
#include "json_value.h"
#include "np_sg_out.h"   // task NP 21: the frame's read-outs (safety, cost, scope) go to the page
#include "xs_prog.h"   // task NP 20: Prog and the stack machine (Vm), shared with the script instrument

namespace al {
namespace xs {

struct XsDevice : shape::GridDevice {
    static constexpr int Q = 128;
    Prog P;
    std::string cs_;
    std::vector<double> v, pTgt, pGl, pCur;
    std::vector<float> m = std::vector<float>(MEM, 0.f);
    Vm vm;   // task NP 20: the stack machine (Vm in xs_prog.h; was exec, call and noise here)
    bool first = true, byp = false;
    double strk = 0, rs_ = 0;
    long nan_ = 0, trips_ = 0;
    xu::Safety sg;
    npsg::Reporter rep;   // task NP 21

    explicit XsDevice(RenderContext& c) : GridDevice(c, (unsigned)Q) { sg.prepare(c.sampleRate); vm.sr = c.sampleRate; rep.prepare(c.sampleRate); }
    bool keepsMono() const override { return false; }
    bool built = false;
    void ready() override { built = true; apply(); }
    void ensure() override { if (!built) { built = true; apply(); } }
    void set(const JValue& np) override { Processor::set(np); built = true; apply(); }
    std::vector<std::pair<std::string, double>> meters() const override {
        return {{"gr", sg.grSeen}, {"nan", (double)(nan_ + sg.nan)}, {"trips", (double)sg.nTrips}, {"muted", (sg.mute > 0 || sg.held) ? 1.0 : 0.0},
                {"held", sg.held ? 1.0 : 0.0}, {"trip", byp ? 1.0 : 0.0}, {"ops", (double)(P.ok ? P.steps : 0)}, {"ok", P.ok ? 1.0 : 0.0}};
    }
    void apply() {
        const JValue& c = p.at("c");
        if (c.t == JValue::String && c.s != cs_) {
            cs_ = c.s; P.parse(c.s); if (P.inst) P.ok = false;   // task NP 20: an instrument's program is not an effect
            v.assign(std::max(1, P.nv), 0.0); std::fill(m.begin(), m.end(), 0.f);
            pTgt.assign(std::max(1, P.np), 0.0); pGl.assign(pTgt.size(), 0.0); pCur.assign(pTgt.size(), 0.0);
            first = true; byp = false; strk = 0;
        }
        const JValue& vv = p.at("v");
        if (vv.t == JValue::Array) for (size_t j = 0; j < vv.a.size() && j < pTgt.size(); j++) { const double x = vv.a[j].num(0); if (std::isfinite(x)) pTgt[j] = x; }
        const double r = p.nnNum("rs", 0);
        if (r != rs_) { rs_ = r; sg.reset(); byp = false; strk = 0; nan_ = 0; }
        const JValue& sid = p.at("sid"); if (sid.t == JValue::String) rep.setId(sid.s);   // task NP 21
        rep.setTap(p.nnNum("tp", 0) > 0);
    }
    void exec(const std::vector<int>& c) { vm.V = v.data(); vm.Pp = pCur.data(); vm.M = m.data(); vm.exec(c, P.k.data()); }
    void restart() { std::fill(v.begin(), v.end(), 0.0); std::fill(m.begin(), m.end(), 0.f); exec(P.sec[0]); }
    void block(float* L, float* R, double frame) override {
        (void)frame;
        if (P.ok && !byp) {
            const auto t0 = std::chrono::steady_clock::now();
            const double gl = std::exp(-(double)Q / (.02 * ctx.sampleRate));
            if (first) { pGl = pTgt; pCur = pTgt; restart(); first = false; }
            else for (size_t j = 0; j < pCur.size(); j++) { pGl[j] = pTgt[j] + (pGl[j] - pTgt[j]) * gl; pCur[j] += (pGl[j] - pCur[j]) * .3; }
            exec(P.sec[1]);
            long bad = 0;
            for (int i = 0; i < Q; i++) {
                vm.in0 = L[i]; vm.in1 = R[i]; vm.out0 = vm.in0; vm.out1 = vm.in1;
                exec(P.sec[2]);
                const double out0 = vm.out0, out1 = vm.out1;
                if (out0 == out0 && out1 == out1) { L[i] = (float)(out0 > 8 ? 8 : out0 < -8 ? -8 : out0); R[i] = (float)(out1 > 8 ? 8 : out1 < -8 ? -8 : out1); }
                else { bad++; L[i] = 0; R[i] = 0; }
            }
            if (bad) { nan_ += bad; restart(); }
            const double dt = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), blk = Q / ctx.sampleRate;
            if (dt > blk * 1.5) { strk += 1; if (strk >= 6) { byp = true; trips_++; } }
            else if (strk > 0) strk -= .02;
            rep.spent(dt, Q);
        }
        sg.run(L, R, Q);
        rep.run(L, R, Q, sg, nan_, byp, 0);   // task NP 21
    }
};

}  // namespace xs
}  // namespace al
