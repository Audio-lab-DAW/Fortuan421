// task NB FX run 48: the MIDI devices in the native engine: Chord ('chord'), Arpeggiator ('arp'), MIDI Toolkit ('mutil')
// and Bouncy Notes ('bnotes'). They change notes before the instrument, never the sound: in a chain they pass the audio
// through untouched (output = input, bit for bit).
//   - Chord: the engine itself turns every note the track's instrument gets (clip notes AND keys played live) into the
//     chord: one note per interval of p.notes (default [0]), the i-th started i x strum ms later, the added notes at
//     vel % of the velocity (the root keeps its own), each released strum-shifted too, as the page's synth() does. The
//     bus node reads the settings below at every note (bus_graph.h, BusNode::nOn/nOff), so a turned knob or a new chord
//     acts on the next note with no reload; a strummed note waits in the node's own small queue (no allocation).
//   - Arpeggiator, MIDI Toolkit, Bouncy Notes: the page sends each clip's notes after its own note devices (mfxNotes,
//     the same code the web engine plays them through), so the patterns are the web version's to the note; a changed
//     knob changes the notes and the project is sent again. Keys played live go to the instrument unchanged (as in the
//     web version, which applies these three to clips only).
#pragma once
#include <cmath>
#include <cstring>
#include <atomic>
#include "device.h"
#include "../../instruments/sing_front.h"   // task SNG3: the Sing device's front

namespace al {
namespace midi {

struct Pass : Processor {
    explicit Pass(RenderContext&) {}
    bool worklet() const override { return false; }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (oL != L) std::memcpy(oL, L, sizeof(float) * (size_t)n);
        if (oR != R) std::memcpy(oR, R, sizeof(float) * (size_t)n);
    }
    void flushTiny() override {}
};

struct Chord : Pass {
    static constexpr int kMax = 16;
    int n = 1; int iv[kMax] = {0};   // the intervals in semitones, in the device's order (the strum order)
    double strumMs = 0, vel = .85;
    explicit Chord(RenderContext& c) : Pass(c) {}
    void ready() override { parse(); }
    void set(const JValue& np) override { Processor::set(np); parse(); }
    void parse() {
        const JValue& a = p.at("notes");
        if (a.t == JValue::Array && !a.a.empty()) {
            n = 0;
            for (auto& x : a.a) { if (n >= kMax) break; const double v = Params::toNumber(x); if (std::isfinite(v)) iv[n++] = (int)std::lround(std::max(-96.0, std::min(96.0, v))); }
            if (n == 0) { n = 1; iv[0] = 0; }
        } else if (a.t == JValue::Undefined || a.t == JValue::Null || a.t == JValue::Array) { n = 1; iv[0] = 0; }
        const double s = Params::toNumber(p.at("strum")); strumMs = std::isfinite(s) ? std::max(0.0, std::min(500.0, s)) : 0;
        const JValue& vv = p.at("vel");
        const double v = Params::toNumber(vv); vel = (vv.t == JValue::Undefined || !std::isfinite(v)) ? .85 : std::max(0.0, std::min(1.0, v / 100));
    }
};

// task SNG3 (alengine 1.54): the Sing device ('sing', the page's task SNG2). In a chain it passes the audio through untouched;
// when the track is monitored (the page asks for mode In while Sing listens) the bus node hands the input to front (sing_front.h)
// before the instrument renders, and the notes it finds play the track's instrument (BusNode::singRun, bus_graph.h).
// Settings: resp Instant / Fast / Steady, gate dB, rel ms, range (Low and Middle: low notes on), glide %, oct, vel %, and the
// page's key while Stay in key is Project key: km (scale as a 12-bit mask), kr (root). set() runs on the control thread: it
// parses into want and moves gen; the audio thread takes want when gen moved (settings it gets mid-note end that note first).
struct Sing : Pass {
    struct Want { sng::SegOpts so; bool low = true; double glide = 0, vel = 100; int oct = 0; };
    Want want; std::atomic<int> gen{1}; int seen = 0;
    sng::Front front;
    explicit Sing(RenderContext& c) : Pass(c) { front.make(c.sampleRate > 0 ? c.sampleRate : 48000); }
    void ready() override { parse(); }
    void set(const JValue& np) override { Processor::set(np); parse(); }
    double num(const char* k, double def, double lo, double hi) const {
        const JValue& v = p.at(k); const double x = Params::toNumber(v);
        return (v.t == JValue::Undefined || v.t == JValue::Null || !std::isfinite(x)) ? def : std::max(lo, std::min(hi, x));
    }
    std::string text(const char* k, const char* def) const { const JValue& v = p.at(k); return v.t == JValue::String ? v.s : std::string(def); }
    void parse() {
        Want w; const std::string resp = text("resp", "fast");
        int r0 = 2, r1 = 4, r2 = 12;   // SGD.RESP: frames to start a note, to change it, of silence to end it
        if (resp == "instant") { r0 = 1; r1 = 3; r2 = 12; } else if (resp == "steady") { r0 = 5; r1 = 6; r2 = 15; }
        w.so.on = r0; w.so.ch = r1; w.so.rel = std::max(r2, (int)sng::jsRound(num("rel", 60, 30, 300) / 4));
        w.so.gate = num("gate", -48, -70, -20);
        const double km = num("km", 0, 0, 4095);
        w.so.snap = text("key", "free") == "project" && km > 0; w.so.mask = (uint16_t)km; w.so.root = (int)num("kr", 0, 0, 11);
        w.low = text("range", "mid") != "high";
        w.glide = num("glide", 0, 0, 100); w.vel = num("vel", 100, 0, 100); w.oct = (int)sng::jsRound(num("oct", 0, -2, 2));
        want = w; gen.fetch_add(1, std::memory_order_release);
    }
    // the audio thread: take new settings (note finder ones restart it; Glide / Octave / Loudness act at once)
    template <class E> void take(E&& emit) {
        const int g = gen.load(std::memory_order_acquire); if (g == seen) return;
        const bool first = seen == 0; seen = g; const Want w = want;
        const auto& a = front.seg.o; const auto& b = w.so;
        const bool segChanged = first || a.on != b.on || a.ch != b.ch || a.rel != b.rel || a.gate != b.gate || a.snap != b.snap || a.mask != b.mask || a.root != b.root || w.low != front.low;
        if (segChanged) front.settings(w.so, w.low, emit, 0);
        front.glide = w.glide; front.vel = w.vel; front.oct = w.oct;
    }
};

}  // namespace midi
}  // namespace al
