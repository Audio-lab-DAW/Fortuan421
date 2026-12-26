// The mixer's buses (task NB-N3d): tracks, groups, returns, sends, delay compensation and the master's chain,
// with the core's devices (native/engine/core) on every track, group, return and on the master.
// Portable C++; every check runs on Linux and on the Mac (tools/native-lab/run_bus.py).
//
// The shape is the web engine's export (renderMix in index.html), node for node:
//   a node (track, group or return): input -> devices -> delay (delay compensation) -> volume -> pan
//   a track's pan goes into its group's input, or the master's; each send is a gain from the track's pan into the
//   return's input; the master: gain -> devices -> out.
// Chromium's arithmetic for these (found by comparing with the app's own render, tools/native-lab/run_bus.py):
//   - an input with one connection passes that connection's samples on untouched; with two or more it starts from
//     zero and adds each in turn (AudioNodeInput::SumAllConnections), a mono connection into a stereo input to both
//     sides; with none it is one channel of silence;
//   - the delay compensation's DelayNode, at a whole number of samples, is an exact copy (measured: a delay of
//     d/48000 s with d = 1, 7, 96, 240, 2048 gives the input d samples later, bit for bit, at 128 and 512);
//   - gains and pans as in al_mix.h (N3b).
// The order in which a bus adds its connections is the order the export connects them, but with three or more
// Chromium keeps them in a hash set and its order changes between renders (N3b): `order` per bus reproduces one.
#pragma once
#include <atomic>
#include <chrono>
#include <climits>
#include "../../dsp/al_mix.h"
#include "../core/graph.h"
#include "../core/eqs_spec.h"   // task RST-A: a track's live spectrum
#include "../core/delay_ring.h"
#include "../core/dev_midi.h"   // task NB FX run 48: the Chord device
#include "../core/spec_taps.h"   // the app's analyser: single tracks' sound
#include "note_tap.h"
#include "part_clock.h"   // Live with parts
#include "node_pool.h"   // the tracks over all cores
#include "clip_env.h"   // task NB 1.25: clip envelopes
#include "../../instruments/instrument.h"   // task NB2's instruments, linked as the object library al_instruments
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace al {

// a note for a track's instrument, in frames from the start of the render (task NB: the instruments in the engine)
// on: 1 a note on, 0 a note off, 2 a controller from the clip's lanes (alengine 0.19: ctl is the kind of
// Instrument::control, pitch the controller's number, vel its value)
struct NoteEv { long frame = 0; int on = 1; int pitch = 60; double vel = 0.8; long len = -1; int ctl = 0; };

// an audio clip on a track (task NB, the bridge): a decoded buffer placed at a frame, from an offset, for a length
// The automatic background freeze (22 Dec 2026): what a track's instrument and devices play, recorded before the delay
// compensation and the fader, from the song's first frame on (silent past the end). With a loop also the loop's second pass
// (wL/wR, from the frame before wrapA on, one quantum past wrapB): there the tails of the pass before ring into the loop's start.
struct FrzTake {
    std::vector<float> L, R, wL, wR; long wrapA = -1, wrapB = -1;
    std::string sig, autoSig;   // the track, its loop and its automation it was made from (parts/freeze.inc)
    size_t bytes() const { return (L.size() + R.size() + wL.size() + wR.size()) * sizeof(float); }
    void at(bool wrap, long p, float& l, float& r) const {
        const std::vector<float>&a = wrap ? wL : L, &b = wrap ? wR : R; const long i = wrap ? p - wrapA + 1 : p;
        if (i >= 0 && i < (long)a.size()) { l = a[(size_t)i]; r = b[(size_t)i]; } else l = r = 0.f;
    }
};
struct AClip { long at = 0, off = 0, len = 0; float gain = 1; std::shared_ptr<const std::vector<float>> L, R;
    std::string src;   // task ARA stage 2: the sound file's name (an ARA audio source's id)
    std::string id;    // task ARA: the clip's id in the song ("id" in the scene), for ARA selection and notes; may be empty
    std::shared_ptr<ClipEnv> env;   // task NB 1.25: the clip's envelopes (mix/clip_env.h), null when none drawn
    long fi = 0, fo = 0; float ki = 1, ko = 1;   // task NB, clip fades: lengths in frames, curve exponents (the page's fadeK)
    bool si = false, so = false;   // task CDS: S-shaped fade in / out (raised cosine, then the curve exponent; the page's cdsF)
    static float sShape(float x) { return 0.5f - 0.5f * std::cos(3.14159265358979f * x); }
    // the clip's level at frame r from its start: the fade in and the fade out, the lower one wins (as the web engine)
    float level(long r) const {
        float g = 1.f;
        if (fi > 0 && r < fi) { float x = (float)r / (float)fi; if (si) x = sShape(x); g = ki == 1.f ? x : std::pow(x, ki); }
        if (fo > 0 && r > len - fo) { float x = std::max(0.f, (float)(len - r) / (float)fo); if (so) x = sShape(x); const float h = ko == 1.f ? x : std::pow(x, ko); if (h < g) g = h; }
        return g * gain;
    }
};

// task NB, live knobs: a gain that moves from a to b over n frames (a straight line, reaching b on the last frame)
inline void gainGlide(float a, float b, const float* in, float* out, int n) { for (int i = 0; i < n; i++) out[i] = in[i] * (a + (b - a) * (float)(i + 1) / n); }

struct BusConn { int from = -1; bool send = false; float level = 1; mutable float levelNow = -1.f; int aux = -1; std::string auxDev; bool pre = false;
    int late = 0; mutable DelayRing dl;      // late: the frames this connection waits (delay compensation, planDelays())
    bool stage = false; };                   // the Stage's room: a send whose level the source's 'stage' device gives (BusGraph::stageLevel)
// task NB 1.24: pre = a send taken before the fader (the source's preL/preR)   // task NB 0.84: aux >= 0: the source's second output aux[aux] (a device's, by its page fx id auxDev), not its pan   // a node's pan, directly or through a send gain
// task NB send lanes (alengine 0.45): a send's level changed by the page or a lane glides over one quantum (levelNow: the level the
// last quantum ended on, -1 before the first), so a throw or a drawn step never clicks

// task MWV: up to three tracks the page's spectrum shows over the master ("watched"): their sound (mono, after the fader and
// pan) goes on without gaps into a ring the meter thread reads. One writer (the thread that runs the node), no lock.
struct WatchRing { static constexpr size_t N = 1u << 13; std::atomic<float> v[N] = {}; std::atomic<uint64_t> w{0}; };
inline constexpr int WATCHN = 3;
inline WatchRing gWatch[WATCHN];
// task W2-C: what each slot of a chain was made from (scene_load.h: sceneDevSig; "" = never handed over), the slot of the
// playing chain it stands in for while a graph is made (-1: a device of its own), and its latency when the delays were planned
struct ChainMade { std::vector<std::string> sig; std::vector<int> from; std::vector<std::pair<int, int>> lat; };
struct BusNode {
    std::string id, kind;                    // kind: "audio", "group", "return"
    uint32_t tapId = 0;                      // set in the graph that plays: its instrument's notes go to the app's picture (note_tap.h)
    std::vector<float> srcL, srcR; bool hasSrc = false, srcMono = false;
    std::unique_ptr<Chain> chain;
    // task SM: what the scene built the instrument and the chain from, numbers and on/off knobs left out (those go as live
    // values); two graphs with the same signature for a track can hand the playing instrument and devices over. Empty: never.
    // task W2-C: per device (ChainMade), so a device added or moved leaves the others of its track playing.
    std::string instSig; std::shared_ptr<const JValue> src;   // src: the scene's node
    ChainMade made; bool instKept = false, lanesKept = false, wasSource = false, planSource = false; int instLat = 0;   // kept: a stand-in, the playing one takes its place in the swap
    const JValue& instCfg() const { static const JValue none; return src ? (*src)["inst"] : none; }
    int delay = 0;                           // delay compensation in samples
    DelayRing dl;                            // its line
    // delay compensation for look-ahead devices (planDelays()): a source track waits `head` frames before its devices when a key it
    // listens to arrives late; keyLate/keyDl: a key that arrives early waits (one per entry of `keys`, its sound in keyL/keyR)
    int head = 0; DelayRing headDl;
    struct KeyLine { int late = 0; DelayRing dl; std::vector<float> L, R; };
    std::vector<KeyLine> keyLines;
    float vol = 1, pan = 0;
    float panL = -1, panR = 1;               // split stereo pan: where its left and its right channel sit (al_mix.h, splitGains); -1 and 1 = off
    bool staged = false;                     // the Stage's room: its chain ends with a 'stage' device (scene_load.h), so its pan is not used
    // task NB, live knobs: the values the last quantum played; a change (the 'params' command) glides over one quantum
    float volNow = 1, panNow = 0, panLNow = -1, panRNow = 1;
    std::vector<int> fxMap;                  // the scene's fx index -> this chain's slot (-1: left out)
    std::vector<BusConn> in;                 // the connections into this node's input, in summing order
    // an instrument track (task NB): the instrument makes the source; its notes, sorted (offs before ons on one frame)
    std::unique_ptr<inst::Instrument> inst;
    bool instByp = false;          // task NB, item 5: a bypassed instrument stays loaded but plays nothing
    std::vector<NoteEv> notes; size_t notePos = 0;
    // ---- task NP 3 (lane V): per-note slides and pressure (FT-F14a, note.nex). A note with a slide (ps) or a pressure shape (pp)
    // plays on an expression lane: a second copy of the track's instrument (same settings and samples) that only plays such
    // notes, so its bend (Instrument::control kind 4, semitones) and its loudness (gp: frame -> gain, straight lines between
    // points, the page's pressure squared) move that note alone. Up to 4 lanes; overlapping expressive notes take another lane.
    // Notes without nex stay on the track's instrument: a track without them plays bit for bit as before. The lanes follow the
    // track instrument's knobs (synced every 4th quantum), sum into the track's source before its devices; no Chord device.
    struct NxLane { std::unique_ptr<inst::Instrument> inst; std::vector<NoteEv> notes; size_t pos = 0;
        std::vector<std::pair<long, float>> gp; size_t gk = 0; std::vector<float> L, R; bool stopped = false;
        std::vector<std::pair<long, float>> sp; size_t sk = 0; };   // sp: the pad slide of its notes (frame -> 0..1), see Slide
    std::vector<NxLane> nx; int nxTick = 0;
    static float nxLine(const std::vector<std::pair<long, float>>& p, size_t& k, long f) {
        while (k + 1 < p.size() && p[k + 1].first <= f) k++;
        const auto& a = p[k];
        if (f <= a.first || k + 1 >= p.size()) return a.second;
        const auto& b = p[k + 1];
        return a.second + (b.second - a.second) * (float)(f - a.first) / (float)std::max(1L, b.first - a.first);
    }
    static float nxGain(NxLane& x, long f) { return x.gp.empty() ? 1.f : nxLine(x.gp, x.gk, f); }
    // ---- the pad slide (alengine 1.89): the finger's place on the pad, 0 low .. 1 high, moves one dial of the instrument for that
    // note alone. The scene's node says which ("slide": {"k": dial, "a": how far -1..1, "lo", "hi", "log"}; without it nothing here
    // runs). 0.5 is the dial as the track has it, to the bit; from there it moves along the dial's own scale. The lanes (NxLane,
    // NpLv) set it for each quantum, all their other dials follow the track's instrument.
    struct Slide {
        std::string k; double a = 0, lo = 0, hi = 1; bool log = false;
        double at(double base, float v) const {
            if (v == .5f) return base;
            const bool lg = log && lo > 0 && hi > 0;
            const double b = std::max(lo, std::min(hi, base)), n = lg ? std::log(b / lo) / std::log(hi / lo) : (b - lo) / (hi - lo);
            const double t = std::max(0.0, std::min(1.0, n + a * (v - .5) * 2));
            return lg ? lo * std::pow(hi / lo, t) : lo + (hi - lo) * t;
        }
    } slide;
    void slideTo(inst::Instrument& in, float v) const { const double w = slide.at(inst->get(slide.k), v); if (in.get(slide.k) != w) in.set(slide.k, w); }
    void laneDials(inst::Instrument& in) const { for (const inst::ParamInfo& pi : inst->params()) { if (pi.key == slide.k) continue; const double a = inst->get(pi.key); if (in.get(pi.key) != a) in.set(pi.key, a); } }
    // ---- end task NP 3 (lanes) ----
    // ---- task NP 23 (lane V): live MPE (FT-F14b played live). An MPE controller plays each finger on its own channel with its
    // own pitch bend and pressure; with "npmpe": N in the scene the track has N live lanes (copies of its instrument, like the
    // NP 3 lanes) and the 'mpe' command plays a channel's note on a free lane, so its bend (control kind 4, semitones) and its
    // pressure (gain = pressure squared, glided over about 5 ms) move that note alone. No free lane: the track's own instrument
    // plays it without bend. An idle lane (released and quiet for a second) is not rendered: a track nobody plays costs nothing.
    struct NpLv { std::unique_ptr<inst::Instrument> inst; int ch = -1, pitch = -1; bool held = false, sync = true; float g = 1.f, gT = 1.f;
        long quiet = 1L << 30; uint64_t age = 0; std::vector<float> L, R; float s = .5f, sT = .5f; bool fresh = false; };   // s: its pad slide, on its way to sT; fresh: nothing of the note is heard yet
    std::vector<NpLv> npLv; int npLvTick = 0; uint64_t npAge = 0; int8_t npMainP[16] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
    static void npLvSync(BusNode& n, NpLv& x) { n.laneDials(*x.inst); x.inst->follow(*n.inst); x.inst->setOutDb(n.inst->outDb()); x.sync = false; }
    // true when a new key is held (the engine's held count goes up; not when the channel's key is replaced)
    bool npOn(int ch, int p, double v, int Q, double srr) {
        ch &= 15; bool was = npOff(ch, Q);
        int k = -1; uint64_t best = ~0ull;
        for (size_t i = 0; i < npLv.size(); i++) if (!npLv[i].held && npLv[i].age < best) { best = npLv[i].age; k = (int)i; }
        if (k < 0) { npMainP[ch] = (int8_t)p; nOn(0, p, v, -1, Q, srr); return !was; }
        NpLv& x = npLv[k];
        if (x.sync || x.quiet > 0) npLvSync(*this, x);
        x.inst->ctl(4, 0, 0); x.inst->noteOn(0, p, v, -1); NOTE_TAP.put(tapId, p, v, 0);
        x.ch = ch; x.pitch = p; x.held = true; x.g = x.gT = 1.f; x.s = x.sT = .5f; x.fresh = true; x.quiet = 0; x.age = ++npAge;
        return !was;
    }
    // true when a held key ended
    bool npOff(int ch, int Q) {
        ch &= 15;
        for (auto& x : npLv) if (x.held && x.ch == ch) { x.inst->noteOff(0, x.pitch); NOTE_TAP.put(tapId, x.pitch, 0, 0); x.held = false; x.ch = -1; return true; }
        if (npMainP[ch] >= 0) { nOff(0, npMainP[ch], Q); npMainP[ch] = -1; return true; }
        return false;
    }
    void npBend(int ch, double st) { ch &= 15; for (auto& x : npLv) if (x.held && x.ch == ch) { x.inst->ctl(4, 0, std::max(-48.0, std::min(48.0, st))); return; } }
    void npPress(int ch, double q) { ch &= 15; q = std::max(0.0, std::min(1.0, q)); for (auto& x : npLv) if (x.held && x.ch == ch) { x.gT = (float)(q * q); return; } }
    void npSlide(int ch, double v) { ch &= 15; for (auto& x : npLv) if (x.held && x.ch == ch) { x.sT = (float)std::max(0.0, std::min(1.0, v)); if (x.fresh) x.s = x.sT; return; } }
    int npClear() {   // the held keys that ended
        int k = 0;
        for (auto& x : npLv) { if (x.held) k++; x.inst->allNotesOff(0); x.inst->ctl(4, 0, 0); x.held = false; x.ch = -1; x.gT = 1.f; }
        for (auto& p : npMainP) if (p >= 0) { k++; p = -1; }
        return k;
    }
    // ---- end task NP 23 (lanes) ----
    // sidechain keys (task NB: the Ducker): chain slot -> the node whose output is its key (the trigger track)
    std::vector<std::pair<size_t, std::string>> keyNames; std::vector<std::pair<size_t, int>> keys;
    std::vector<size_t> keyPreSlots;         // the slots whose key is taken before the source's fader ("sc":{"src","tap":"fx"})
    bool keyPre(size_t slot) const { for (size_t s : keyPreSlots) if (s == slot) return true; return false; }
    // task KIN: notes from another track. A device slot (Comb and Resonator, p.psrc "notes") reads that track's newest note (noteNames/notes: slot, track);
    // an effect-mode Resonant Matter / Filament (inst ksrc "MIDI track") is played by that track's notes (instNoteSrc; the source lists it in fol)
    std::vector<std::pair<size_t, std::string>> noteNames; std::vector<std::pair<size_t, int>> kinSlots;
    std::string instNoteSrc; std::vector<BusNode*> fol; int lastNote = -1;
    // ---- task NB 0.84: the second outputs other tracks take from this node's devices (chain slot, a quantum each, zeroed per quantum) ----
    struct AuxOut { size_t slot = 0; std::vector<float> L, R; };
    std::vector<AuxOut> aux;
    int auxFind(size_t slot) const { for (size_t i = 0; i < aux.size(); i++) if (aux[i].slot == slot) return (int)i; return -1; }
    // ---- end task NB 0.84 ----
    std::vector<AClip> aclips;               // audio clips (task NB, the bridge); the track's source when it has no instrument
    bool ara = false;                        // task ARA stage 2: an ARA plug-in on this track plays its clips (the clips command reloads instead)
    uint32_t pass = 1;                       // which pass of the song this quantum belongs to (core/rand_range.h), set by the thread that renders the node
    std::vector<ClipEnv> cenv;               // task NB 1.25: the MIDI clips' envelopes and fades (empty when none), sorted by start
    bool isSource() const { return inst || hasSrc || !aclips.empty(); }
    uint8_t liveHeld[128] = {};              // task NB, live notes: keys held now (played live, not from clips)
    float livePress = 0;                     // how hard the pads or keys are pressed now, 0..1 (a Pressure modulator)
    uint8_t liveLast = 60;                   // the live key pressed last (a modulator that goes in key)
    uint32_t liveOns = 0;                    // task SLF: live keys pressed so far (a Note modulator restarts on a new one)
    int userDelay = -1;                      // the delay the scene asked for; prepare() adds the instruments' alignment
    int ownLat = 0;                          // task NB defaults (NP 5): the node's own latency (instrument + devices), set by planDelays()
    // task NB H29 (lane J's timing nudge, v0.471): this node's nudge in samples (the early shift plus its path's own nudges,
    // never below 0), added to the delay where the delay compensation sits; the same in playback and every render
    int nudge = 0;
    // while the track is played live (reduced latency, below), its delay drops to its own late nudge alone (no compensation
    // hold, no early shift), crossfaded between the two taps over 20 ms (no click, DelayRing). playedDelay: that delay
    int playedDelay = 0;
    // reduced latency (BusGraph::lowStep): how far this track's own song runs behind the graph's while it is on, the last jump
    // (lowTo, and lowFrom: the loop's end it came from, -1: Play or a jump, the clips rest until the others are heard), and the
    // frame its next quantum should start at. The thread that renders the node owns them
    static constexpr long NO_JUMP = LONG_MIN;
    long lowShift = 0, lowTo = NO_JUMP, lowFrom = -1, lowNext = -1; bool lowRest = false;
    bool lowTail = false;                    // the jump's old place has as much before it as the track runs behind: its end is still played
    // Live with parts (part_clock.h, BusGraph::partNode): this quantum's place in the song (partOn: partNode set it, renderNode
    // takes it), where the next one would start (PART_PLACED: the notes stand where the song does, PART_LOST: nowhere), the seam in
    // it, and a held track's own round (hB > hA): its place = hA + (tick - hBase) round its length. The thread that renders the node
    static constexpr long PART_PLACED = LONG_MIN, PART_LOST = LONG_MIN + 1;
    bool partOn = false, partLow = false; long partPos = 0, partNext = PART_PLACED; int cutN = -1; long cutOld = 0;
    long hA = 0, hB = 0, hShift = 0; long long hBase = 0; uint32_t hNo = 0, hRound = 1, partPass = 1;   // partPass: a held track counts its own rounds; hNo, hRound: the part it is held in and the round that began at hBase (partOfHold)
    float dcL = 0, dcR = 0; int dcK = 0, dcAt = 0;   // a recording cut in the middle: its last step is taken away over CUT_SOFT frames
    static constexpr int CUT_SOFT = 240;
    bool heldPart() const { return hB > hA; }
    // this quantum's output (after the pan): always stereo
    std::vector<float> oL, oR;
    // task NB, meters: sums since the meter thread last asked (device's thread only; engine_main.cpp publishes them)
    float mtPkL = 0, mtPkR = 0; double mtSsL = 0, mtSsR = 0, mtSlr = 0; uint32_t mtN = 0;
    // task NB scopes (alengine 0.62, task UF3's 'NB needs'): the last SCN frames after the fader and pan, for the page's
    // header and mixer scopes (a cloud of dots, not a few points); written beside the sums, read at the meter hand-over
    static constexpr int SCN = 256;
    // task NB 1.24 (pre-fader sends, task API-110's 'NB needs'): after the devices, delay compensation and the utility, before the
    // fader and the pan; filled only when a send takes it (preUsed), stereo (a mono chain copied to both)
    std::vector<float> preL, preR; bool preUsed = false;
    float scL[SCN] = {}, scR[SCN] = {}; uint32_t scW = 0;
    // task RST-A: the last frames for the spectrum overlay (the 'eqspec' reports, id "trk:<node id>"); only the playing
    // project's nodes have one, and it is written only while an overlay shows this track
    std::shared_ptr<eqs::Ring> specR;
    int8_t watchK = -1;   // task MWV: the ring this node fills (-1 = not watched), set at the meter hand-over
    // task NB, input monitoring (alengine 0.17, the user's H22 pick R3): the engine sets monOn (device's thread) from the
    // track's mode; the input's channels monC0/monC1 replace the track's source, crossfaded over 64 frames (monG)
    bool monOn = false; int monC0 = 0, monC1 = 0; float monG = 0;
    bool ovsRamp = false;   // task OVS: this quantum's output fades in over 64 frames (a track's frozen song state joining the stopped render)
    bool plug = false;   // task OVS: holds a VST3 plug-in (instrument or effect): kept called while the transport stands, if plug-ins are kept
    // task NP 25 (alengine 0.89): mode "add" (the Voice device's Live): the input times monGain is added to the track's sound
    bool monAdd = false; float monGain = 1.f;
    bool instIn = false;   // task NP 13 (alengine 0.57): the instrument is being handed the input (Sing Synth)
    bool fresh = true;                       // task NB H26: this node's first quantum since prepare() (pans set, not glided)
    float nsLive = 0;                        // the same on the device's thread (only that thread touches it)
    // ---- the automatic background freeze: this track plays from a recording of itself (BusGraph::frzRead, frzThaw). The
    // instrument and the devices stay where they are and rest. Only the thread that renders the node touches this.
    enum { FRZ_OFF, FRZ_ON, FRZ_WARM };      // warm: rendered again under the recording, which is heard until frzLeft is over, then the two are crossfaded
    std::shared_ptr<const FrzTake> frz; uint8_t frzM = FRZ_OFF; bool frzWrap = false;
    long frzNext = -1, frzLeft = 0; int frzFade = 0;   // the frame it plays next (-1: not known), the frames until the crossfade, the crossfade's place
    float frzDL = 0, frzDR = 0; int frzD = 0;          // after a jump: how far the sound just before the new place lies from what was heard, taken away over FRZ_DECLICK frames (an attack at the new place keeps its edge)
    static constexpr int FRZ_DECLICK = 128;
    // ---- end background freeze ----
    float ns = 0, nsNow = 0;                 // what a quantum of this node costs (smoothed, and the last one), in ns; only the playback path and an export measure and read it
    // ---- task NB costs (UF, FT-F37 'NB needs'): the scene's id of each chain slot's device (the page's fx id, '' when not
    // sent), and this quantum's per-slot times (scratch, sized in prepare(); never allocated on the device's thread) ----
    std::vector<std::string> slotIds; std::vector<uint64_t> slotNs;
    // ---- task NB FX run 48: the Chord device (dev_midi.h). Every note the instrument gets goes through nOn/nOff: with an
    // on Chord in the track's chain each note becomes the chord (strummed, the added notes at the device's velocity); a
    // note-off ends exactly the notes its note-on made (chs.held), even if the chord changed in between. A strummed note
    // past this quantum waits in chs.q at its frame on the node's own clock (chs.clock: the first frame of the next
    // process()); chordFlush() hands this quantum's ones to the instrument before it renders. No allocation.
    struct ChordState {
        struct Out { uint8_t n = 0; uint8_t p[midi::Chord::kMax]; int32_t d[midi::Chord::kMax]; };
        struct Pend { long at; int kind; int pitch; double vel; long len; };
        static constexpr int kQ = 512;
        Out held[128]; Pend q[kQ]; int nq = 0; long clock = 0;
    } chs;
    const midi::Chord* chordDev() const {
        if (!chain) return nullptr;
        for (size_t i = 0; i < chain->size(); i++) { ChainSlot& s = chain->slot(i); if (s.on && s.type == "chord") return static_cast<const midi::Chord*>(&s.dev->proc()); }
        return nullptr;
    }
    // ---- task SNG3 (alengine 1.54): the Sing device. While the track is monitored (mode In; the page asks for it while Sing
    // listens) its input, mono, goes through the on Sing's front before the instrument renders; the notes it finds go through
    // nOn / nOff (so the Chord and followers act on them too) at the input sample where they were found, the Glide slide as
    // control 4 (semitones; pitch bend +-2 for an instrument that does not take it). Monitoring off: everything ends. ----
    int sgHeld = -1; bool sgBent = false; int sgH[2] = {-1, -1};   // task SNG5: the harmony notes sounding with sgHeld
    midi::Sing* singDev() {
        if (!chain) return nullptr;
        for (size_t i = 0; i < chain->size(); i++) { ChainSlot& s = chain->slot(i); if (s.on && s.type == "sing") return static_cast<midi::Sing*>(&s.dev->proc()); }
        return nullptr;
    }
    void singRun(const float* monIn, int monCh, int monStride, int Q, double sr, float* x) {
        midi::Sing* sg = singDev();
        auto emit = [&](int off, int kind, int pitch, double v) {
            if (kind == 0) { nOn(off, pitch, v, -1, Q, sr); sgHeld = pitch;
                sgH[0] = sgH[1] = -1;   // task SNG5: the harmony voices start with the note
                if (sg) { sg->begun++; sg->lastVel = (float)v; sg->news = true; }
                if (sg && sg->harm) { int h[2]; const int n = sg->harmony(pitch, off, sr, h); const double hv = v * sg->hlev / 100.0;
                    for (int i = 0; i < n; i++) if (hv > 0) { nOn(off, h[i], hv, -1, Q, sr); sgH[i] = h[i]; } } }
            else if (kind == 1) { nOff(off, pitch, Q); if (sgHeld == pitch) sgHeld = -1;
                if (sg) sg->news = true;
                for (int& hx : sgH) if (hx >= 0) { nOff(off, hx, Q); hx = -1; } }
            else { if (!inst->ctl(4, 0, v)) inst->ctl(2, 0, std::max(-1.0, std::min(1.0, v / 2))); sgBent = v != 0; }
        };
        const bool listen = sg && monIn && monOn && !monAdd;
        if (!listen) {
            if (sg && sg->front.active) sg->front.stop(emit);
            else if (!sg && (sgHeld >= 0 || sgBent)) { if (sgHeld >= 0) emit(0, 1, sgHeld, 0); if (sgBent) emit(0, 2, 0, 0.0); }
            if (sg && sg->hearing) { sg->hearing = false; if (sg->drums) sg->ear->end(); singTell(*sg, true, Q, sr); }
            return;
        }
        if (sg->front.sr != sr) { sg->front.make(sr); sg->ear->make(sr); }   // only when the rate differs from the one they were built for
        const bool drums = sg->drums;
        sg->take(emit);
        if (sg->drums && !drums) singTell(*sg, true, Q, sr); else if (drums && !sg->drums) sg->ear->end();
        sg->hearing = true;
        const bool k0 = monC0 < monCh, k1 = monC1 < monCh && monC1 != monC0;
        for (int i = 0; i < Q; i++) { const float* f = monIn + (size_t)i * monStride; x[i] = k0 && k1 ? .5f * (f[monC0] + f[monC1]) : k0 ? f[monC0] : k1 ? f[monC1] : 0.f; }
        if (sg->drums) {   // Drums mode: the Mouth Kit's ear plays the General MIDI pads of the track's instrument (an app that sent no examples, or tells of its own hits, plays them itself)
            if (sg->front.active) sg->front.stop(emit);
            const double loud = sg->front.vel / 100;   // Loudness; the nearly silent closed hat that stops an open one stays as it is
            sg->ear->input(x, Q, [&](int off, int pitch, double v) { if (v > .02) v = .85 * (1 - loud) + loud * v; nOn(off, pitch, v, std::max(1L, (long)(.1 * sr)), Q, sr); });
            return;
        }
        sg->front.process(x, Q, emit);
        singTell(*sg, false, Q, sr);
    }
    // what Sing hears, to the app (instruments/sing_tell.h): when a note began or ended, and every 20 ms
    void singTell(midi::Sing& s, bool ends, int Q, double sr) {
        if (!s.tn[0]) return;
        s.since += Q;
        if (!ends && !s.news && s.since < (int)(.02 * sr)) return;
        const auto& tr = s.front.tr;
        sng::Heard e; std::memcpy(e.n, s.tn, sizeof e.n);
        e.raw = !ends && tr.voiced && tr.f0 > 0 ? (float)(69 + 12 * std::log2(tr.f0 / 440)) : 0.f;
        e.db = ends ? -120.f : (float)std::max(-120.0, tr.db); e.vel = s.lastVel; e.note = ends ? 0 : sgHeld; e.h[0] = ends ? -1 : sgH[0]; e.h[1] = ends ? -1 : sgH[1];
        e.count = s.begun; e.at = sng::heardClock();
        if (sng::tell(e)) { s.news = false; s.since = 0; }   // dropped: the next block tells it
    }
    void chordEmit(long at, int kind, int pitch, double vel, long len, int Q) {   // at: frames from the next process()'s start
        if (at < Q || chs.nq >= ChordState::kQ) { const int off = (int)std::max(0L, std::min(at, (long)Q - 1));
            if (kind) inst->noteOn(off, pitch, vel, len); else inst->noteOff(off, pitch); return; }
        chs.q[chs.nq++] = ChordState::Pend{chs.clock + at, kind, pitch, vel, len};
    }
    // ---- the note effects (Arpeggiator, MIDI Toolkit, Bouncy Notes; core/dev_midifx.h). With one of them on, every note the
    // instrument gets waits in noteBus until this block's noteFxRun() has taken it through the on note devices in the order
    // of the chain (the Chord among them); what comes out plays through rawOn/rawOff. noteBus is made in prepare().
    struct NoteBus { midi::NoteList in, a, b; };
    std::unique_ptr<NoteBus> noteBus;
    bool hasNoteFx() const {
        if (chain) for (size_t i = 0; i < chain->size(); i++) { const ChainSlot& s = chain->slot(i); if (s.on && midi::isNoteDevice(s.type)) return true; }
        return false;
    }
    template <class F> void eachNoteFx(F&& f) {
        if (chain) for (size_t i = 0; i < chain->size(); i++) { ChainSlot& s = chain->slot(i); if (s.on && (midi::isNoteDevice(s.type) || s.type == "chord")) f(static_cast<midi::NoteFx&>(s.dev->proc())); }
    }
    // still playing something by itself after the keys are up (a ball that bounces, an echo)
    bool noteFxBusy() { bool x = false; if (noteBus) eachNoteFx([&](midi::NoteFx& d) { x |= d.busy(); }); return x; }
    void noteFxReset() { if (!noteBus) return; noteBus->in.n = 0; eachNoteFx([](midi::NoteFx& d) { d.reset(); }); }
    const midi::NoteList& noteFxThrough(const midi::NoteFx::Ctx& c) {   // the waiting notes through the devices, one after the other
        midi::NoteList* x = &noteBus->in; midi::NoteList* y = &noteBus->a;
        for (int i = 1; i < x->n; i++) { const midi::NoteEvt e = x->e[i]; int j = i; for (; j > 0 && x->e[j - 1].at > e.at; j--) x->e[j] = x->e[j - 1]; x->e[j] = e; }   // by time (kept in order at one moment)
        eachNoteFx([&](midi::NoteFx& d) { y->n = 0; d.run(*x, *y, c); x = y; y = x == &noteBus->a ? &noteBus->b : &noteBus->a; });
        noteBus->in.n = 0;
        return *x;
    }
    void noteFxRun(const RenderContext& ctx, double sr, int Q, size_t pos, bool rolling) {
        if (!noteBus) return;
        midi::NoteFx::Ctx c; c.sr = sr; c.Q = Q; c.rolling = rolling; c.bpf = std::max(1.0, (double)ctx.bpm) / (60.0 * sr); c.beat = (double)ctx.beat0 + (double)(long)pos * c.bpf;
        const midi::NoteList& o = noteFxThrough(c);
        int seen = 0;
        for (int i = 0; i < o.n; i++) {
            const midi::NoteEvt& e = o.e[i]; const int off = (int)std::max(0L, std::min(e.at, (long)Q - 1));
            if (e.ctl) { const int bit = fxCtlBit(e.ctl, e.p); if (bit) { inst->ctl(e.ctl, e.p, e.v); seen |= bit; } }
            else if (e.on) rawOn(off, e.p, e.v, e.len, Q, sr); else rawOff(off, e.p, Q);
        }
        fxCtlEnd(fxCtl & ~seen); fxCtl = seen;
    }
    // the controllers the note devices hold on the instrument now (Bend, Note LFO): bit 1 the pitch, 2 the mod wheel, 4 pressure.
    // One that no device said again this block goes back to 0, so a device that is switched off or taken out leaves nothing bent.
    int fxCtl = 0;
    static int fxCtlBit(int kind, int num) { return kind == 4 ? 1 : kind == 1 && num == 1 ? 2 : kind == 3 ? 4 : 0; }
    void fxCtlEnd(int bits) { if (!inst) return; if (bits & 1) inst->ctl(4, 0, 0); if (bits & 2) inst->ctl(1, 1, 0); if (bits & 4) inst->ctl(3, 0, 0); }
    // a start or jump to a frame: the notes before it run through the devices unheard, in steps of a quarter second, from
    // the start of the longest note still held there (and as far back as a device remembers), at most 64 s
    template <class T> void noteFxWarm(const RenderContext& ctx, double sr, long frame, T&& tempoAt, int Q, bool rolling) {   // tempoAt(f): ctx has the song's tempo at frame f
        if (!noteBus) return;
        noteFxReset();
        midi::NoteFx::Ctx c; c.sr = sr; c.rolling = true; c.bpf = std::max(1.0, (double)ctx.lineBpm()) / (60.0 * sr);
        long mem = 0; eachNoteFx([&](midi::NoteFx& d) { mem = std::max(mem, d.memory(c)); });
        const long limit = std::max(0L, frame - (long)(64 * sr)); long from = std::max(limit, frame - mem);
        size_t e1 = 0; while (e1 < notes.size() && notes[e1].frame < frame) e1++;
        for (size_t i = 0; i < e1; i++) if (notes[i].on == 1 && notes[i].frame >= limit && notes[i].frame + notes[i].len > frame) { from = std::min(from, notes[i].frame); break; }
        size_t i = 0; while (i < e1 && notes[i].frame < from) i++;
        const long step = (long)(sr / 4);
        const bool chase = rolling && inst && !instByp && inst->chases(); double hv[128] = {}; long he[128] = {};   // the notes the devices hold on the instrument there (Instrument::chases)
        for (long f = from; f < frame; f += step) {
            tempoAt((size_t)f); c.bpf = std::max(1.0, (double)ctx.bpm) / (60.0 * sr);
            c.Q = std::min(step, frame - f); c.beat = (double)ctx.beat0 + (double)f * c.bpf;
            for (; i < e1 && notes[i].frame < f + c.Q; i++) { const NoteEv& e = notes[i]; if (e.on != 2) push(e.frame - f, e.pitch, e.vel, e.len, e.on == 1); }
            const midi::NoteList& o = noteFxThrough(c);
            if (chase) for (int k = 0; k < o.n; k++) { const midi::NoteEvt& e = o.e[k]; if (e.ctl || e.p < 0 || e.p > 127) continue;
                hv[e.p] = e.on ? e.v : 0; he[e.p] = e.on && e.len > 0 ? f + e.at + e.len : 0; }
        }
        if (chase) for (int p = 0; p < 128; p++) if (hv[p] > 0 && (!he[p] || he[p] > frame)) rawOn(0, p, hv[p], he[p] ? he[p] - frame : -1, Q, sr);
    }
    void push(long off, int pitch, double vel, long len, bool on) { midi::NoteEvt e; e.at = off; e.p = pitch; e.v = vel; e.len = len; e.on = on; noteBus->in.add(e); }
    void nOn(int off, int pitch, double vel, long len, int Q, double sr) { if (noteBus) push(off, pitch, vel, len, true); else rawOn(off, pitch, vel, len, Q, sr); }
    void nOff(int off, int pitch, int Q) { if (noteBus) push(off, pitch, 0, -1, false); else rawOff(off, pitch, Q); }
    // ---- end note effects ----
    void rawOn(int off, int pitch, double vel, long len, int Q, double sr) {
        NOTE_TAP.put(tapId, pitch, vel, len > 0 ? len / sr : 0);
        lastNote = pitch; for (BusNode* f : fol) if (f->inst && !f->instByp) f->inst->noteOn(off, pitch, vel, len);   // task KIN
        const midi::Chord* c = noteBus ? nullptr : chordDev(); ChordState::Out& o = chs.held[pitch & 127];
        if (!c || (c->n == 1 && c->iv[0] == 0)) { o.n = 0; inst->noteOn(off, pitch, vel, len); return; }
        if (o.n) for (int i = 0; i < o.n; i++) chordEmit(off + o.d[i], 0, o.p[i], 0, -1, Q);   // the same key again: its chord ends first
        o.n = 0;
        for (int i = 0; i < c->n; i++) {
            const int q = pitch + c->iv[i]; if (q < 0 || q > 127) continue;
            const double v = c->iv[i] == 0 ? vel : vel * c->vel; if (!(v > 0)) continue;
            const int32_t d = (int32_t)std::lround(i * c->strumMs * sr / 1000.0);
            o.p[o.n] = (uint8_t)q; o.d[o.n] = d; o.n++;
            chordEmit(off + d, 1, q, v, len, Q);
        }
    }
    void rawOff(int off, int pitch, int Q) {
        NOTE_TAP.put(tapId, pitch, 0, 0);
        for (BusNode* f : fol) if (f->inst && !f->instByp) f->inst->noteOff(off, pitch);   // task KIN
        ChordState::Out& o = chs.held[pitch & 127];
        if (!o.n) { inst->noteOff(off, pitch); return; }
        for (int i = 0; i < o.n; i++) chordEmit(off + o.d[i], 0, o.p[i], 0, -1, Q);
        o.n = 0;
    }
    void chordClear() { noteFxReset(); chs.nq = 0; for (auto& o : chs.held) o.n = 0; }
    void chordFlush(int Q) {   // before process(): this quantum's waiting notes, then the clock moves on by Q
        int k = 0;
        for (int i = 0; i < chs.nq; i++) {
            const ChordState::Pend e = chs.q[i];
            if (e.at < chs.clock + Q) { if (!instByp) { const int off = (int)std::max(0L, e.at - chs.clock); if (e.kind) inst->noteOn(off, e.pitch, e.vel, e.len); else inst->noteOff(off, e.pitch); } }
            else chs.q[k++] = e;
        }
        chs.nq = k; chs.clock += Q;
    }
};

struct BusGraph {
    double sr = 48000;
    int quantum = 512;
    float master = 1, masterNow = 1;         // masterNow: see BusNode::volNow
    std::vector<int> masterFxMap; std::vector<std::string> masterIds;   // masterIds: each slot's page id (as slotIds)
    RenderContext ctx;
    std::vector<std::unique_ptr<AppRandom>> seeded;   // an export's own random numbers, one set per device (SceneOpts::seed)
    // task NB tempo (NP 7's 'NB needs'): the song's tempo map on the engine's line (scene 'tmap'); empty: none
    std::vector<double> tmW, tmB, tmT;
    // the rendering thread's tempo for the block at pos: the song's bpm there and the beat0 that puts pos on the song's beat
    void songAt(long pos) { ctx.currentFrame = (double)std::max(0L, pos); tempoHere((size_t)std::max(0L, pos)); }   // Live with parts: a quantum may start a little before the song does
    void tempoHere(size_t pos) {
        if (tmW.empty()) { ctx.tempoOff(); return; }
        const double lb = ctx.lineBpm(), w = ctx.beat0.base + (double)pos * lb / (60.0 * sr);
        const size_t N = tmW.size(); size_t i = (size_t)(std::upper_bound(tmW.begin(), tmW.end(), w) - tmW.begin());
        double b, t;
        if (i == 0) { t = tmT[0]; b = tmB[0] - (tmW[0] - w) * t / lb; }
        else if (i >= N) { t = tmT[N - 1]; b = tmB[N - 1] + (w - tmW[N - 1]) * t / lb; }
        else { const double f = (w - tmW[i - 1]) / (tmW[i] - tmW[i - 1]); t = tmT[i - 1] + f * (tmT[i] - tmT[i - 1]); b = tmB[i - 1] + f * (tmB[i] - tmB[i - 1]); }
        ctx.tempoHere(t, b - (double)pos * t / (60.0 * sr));
    }
    std::unique_ptr<Chain> masterChain;
    ChainMade masterMade;
    // task W2-C: this graph takes the place of `o` with the same tempo: the devices kept from it hear this one's tempo changes
    void follow(const BusGraph& o) { ctx.bpm.as = o.ctx.bpm.me(); ctx.beat0.as = o.ctx.beat0.me(); }
    std::vector<BusNode> nodes;
    std::vector<BusConn> masterIn;
    int nudgeLead = 0;                       // task NB H29: the early shift in samples (every source waits it: part of the lead)
    // reduced latency: the engine's flags by node index (null in every render: exports never see them). 1: a track that may be
    // played (selected, open in the piano roll), 2: one that is about to be (armed); lowWay 0: switched off
    const std::atomic<uint8_t>* played = nullptr; int playedN = 0; const std::atomic<int>* lowWay = nullptr;
    std::vector<int> topo;                   // nodes in an order where every input is ready
    // ---- task NB costs (UF, FT-F37 'NB needs': costs:[{track,device,us}] in status). Only the live engine's graph times
    // (timeCosts, set by loadProject; exports and checks never do); the times never touch a sample. Per node, one writer at a
    // time (the device's thread or the playback path's thread), read by the command thread's status. ----
    static constexpr size_t kCostDevs = 48;
    struct CostAcc { std::atomic<uint64_t> inst{0}, rest{0}, frames{0}, full{0}, fullFrames{0}; std::atomic<uint64_t> dev[kCostDevs]; CostAcc() { for (auto& d : dev) d.store(0, std::memory_order_relaxed); } };
    bool timeCosts = false; std::unique_ptr<CostAcc[]> costs; size_t costN = 0;
    CostAcc masterCost; std::vector<uint64_t> masterNs;   // the master's own devices (Mixer > Performance impact)
    static uint64_t costNow() { return (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
    static void costAdd(std::atomic<uint64_t>& a, uint64_t v) { a.store(a.load(std::memory_order_relaxed) + v, std::memory_order_relaxed); }
    void costsInit() {   // after prepare(), before the graph plays (loadProject)
        lowSay.reset(new std::atomic<uint8_t>[nodes.size() + 1]); for (size_t i = 0; i <= nodes.size(); i++) lowSay[i].store(0);
        costN = nodes.size(); costs.reset(new CostAcc[costN ? costN : 1]);
        frzSay.reset(new std::atomic<uint8_t>[costN ? costN : 1]); for (size_t i = 0; i < costN; i++) frzSay[i].store(nodes[i].frzM);
        for (auto& n : nodes) n.slotNs.assign(std::min(kCostDevs, n.chain ? n.chain->size() : (size_t)0), 0);
        masterNs.assign(std::min(kCostDevs, masterChain ? masterChain->size() : (size_t)0), 0);
        timeCosts = true;
    }

    std::vector<std::string> keyDropped;     // task NB: keys played as no key (gone, or would close a loop), for the log
    int find(const std::string& id) const { for (size_t i = 0; i < nodes.size(); i++) if (nodes[i].id == id) return (int)i; return -1; }

    bool prepare(std::string& err) {
        ctx.sampleRate = sr; ctx.quantum = quantum; ctx.currentFrame = 0;
        for (auto& n : nodes) {
            n.keys.clear();
            // task NB (API-94 'NB needs', 7 Dec): a key naming a track that is gone plays as no key (the web engine's way), the song loads
            for (auto& kn : n.keyNames) { const int f = find(kn.second); if (f < 0) continue; n.keys.push_back({kn.first, f}); }
        }
        for (auto& n : nodes) { n.kinSlots.clear(); n.fol.clear(); }   // task KIN
        for (auto& n : nodes) {
            for (auto& kn : n.noteNames) { const int f = find(kn.second); if (f >= 0 && nodes[f].id != n.id) n.kinSlots.push_back({kn.first, f}); }
            if (!n.instNoteSrc.empty()) { const int f = find(n.instNoteSrc); if (f >= 0 && nodes[f].id != n.id) nodes[f].fol.push_back(&n); }
        }
        keyDropped.clear();
        for (auto& n : nodes) for (auto& kn : n.keyNames) if (find(kn.second) < 0) keyDropped.push_back(n.id + ": unknown key " + kn.second);
        // task NB (API 'NB needs', 7 Dec): a key that would close a loop plays as no key; a loop of the routing itself is still refused.
        // Keys are taken one by one; each one is kept only if the graph (connections + the keys kept so far) stays without a loop.
        {
            std::vector<std::vector<std::pair<size_t, int>>> want(nodes.size());
            for (size_t i = 0; i < nodes.size(); i++) { want[i].swap(nodes[i].keys); }
            auto acyclic = [&]() -> bool {
                std::vector<int> st(nodes.size(), 0); bool ok = true;
                std::function<void(int)> go = [&](int i) {
                    if (!ok || st[i] == 2) return; if (st[i] == 1) { ok = false; return; }
                    st[i] = 1;
                    for (auto& c : nodes[i].in) go(c.from);
                    for (auto& k : nodes[i].keys) go(k.second);
                    st[i] = 2;
                };
                for (size_t i = 0; i < nodes.size() && ok; i++) go((int)i);
                return ok;
            };
            const bool routingOk = acyclic();   // no keys yet: a loop here is the routing's own (refused below with its message)
            for (size_t i = 0; i < nodes.size(); i++) for (auto& k : want[i]) {
                nodes[i].keys.push_back(k);
                if (routingOk && !acyclic()) { nodes[i].keys.pop_back(); keyDropped.push_back(nodes[i].id + ": key " + nodes[k.second].id + " would close a loop"); }
            }
            for (auto& n : nodes) if (n.chain) for (size_t k = 0; k < n.chain->size(); k++) { Processor& pr = n.chain->slot(k).dev->proc(); pr.keyL = nullptr; pr.keyR = nullptr; }
        }
        // ---- task NB 0.84: a connection naming a device ("dev": its page fx id) takes that device's second output ----
        for (auto& n : nodes) n.aux.clear();
        auxAny = false;
        auto auxRes = [&](BusConn& c, const std::string& to) -> bool {
            if (c.auxDev.empty()) { c.aux = -1; return true; }
            BusNode& s = nodes[c.from]; int slot = -1;
            for (size_t k = 0; k < s.slotIds.size(); k++) if (s.slotIds[k] == c.auxDev) { slot = (int)k; break; }
            if (slot < 0 || !s.chain) { err = to + " takes the second output of an unknown device " + c.auxDev + " on " + s.id; return false; }
            int a = s.auxFind((size_t)slot);
            if (a < 0) { BusNode::AuxOut o; o.slot = (size_t)slot; s.aux.push_back(std::move(o)); a = (int)s.aux.size() - 1; }
            c.aux = a; auxAny = true; return true;
        };
        for (auto& n : nodes) for (auto& c : n.in) if (!auxRes(c, n.id)) return false;
        for (auto& c : masterIn) if (!auxRes(c, "the master")) return false;
        for (auto& n : nodes) for (auto& o : n.aux) { o.L.assign(quantum, 0.f); o.R.assign(quantum, 0.f); }
        auxForce.assign(nodes.size(), 0);
        // task NB 1.24: pre-fader sends: their sources keep a pre-fader copy; like a second output, source and taker on one path
        for (auto& n : nodes) { n.preUsed = false; n.preL.clear(); n.preR.clear(); }
        for (auto& n : nodes) for (auto& c : n.in) if (c.pre) { if (!c.send) c.pre = false; else { nodes[c.from].preUsed = true; auxAny = true; } }
        for (auto& c : masterIn) c.pre = false;
        for (auto& n : nodes) for (auto& k : n.keys) if (n.keyPre(k.first)) { nodes[k.second].preUsed = true; auxAny = true; }   // a sidechain that listens before the fader
        for (auto& n : nodes) if (n.preUsed) { n.preL.assign(quantum, 0.f); n.preR.assign(quantum, 0.f); }
        // ---- end task NB 0.84 ----
        // depth-first from the master: a node after everything that feeds it
        std::vector<int> state(nodes.size(), 0);
        topo.clear();
        std::function<bool(int)> visit = [&](int i) -> bool {
            if (state[i] == 2) return true;
            if (state[i] == 1) { err = "the routing has a loop at " + nodes[i].id; return false; }
            state[i] = 1;
            for (auto& c : nodes[i].in) if (!visit(c.from)) return false;
            for (auto& k : nodes[i].keys) if (!visit(k.second)) return false;   // a key is ready before the device that reads it
            state[i] = 2; topo.push_back(i); return true;
        };
        for (auto& c : masterIn) if (!visit(c.from)) return false;
        for (size_t i = 0; i < nodes.size(); i++) if (!visit((int)i)) return false;   // nodes that reach nothing still run (their devices keep time)
        // delay compensation (planDelays() below): every source is held back to the latest one, so the tracks stay in time
        for (auto& n : nodes) n.wasSource = n.isSource();   // task W2-C: as the graph was made (its clips may be swapped later)
        planDelays();
        startLines();
        for (auto& n : nodes) {
            n.notePos = 0;
            n.noteBus.reset(n.inst && n.hasNoteFx() ? new BusNode::NoteBus() : nullptr);
            // at one frame: note offs, then controllers, then note ons
            auto rk = [](const NoteEv& e) { return e.on == 0 ? 0 : e.on == 2 ? 1 : 2; };
            std::stable_sort(n.notes.begin(), n.notes.end(), [&](const NoteEv& a, const NoteEv& b) { return a.frame != b.frame ? a.frame < b.frame : rk(a) < rk(b); });
            for (auto& x : n.nx) {   // task NP 3: the expression lanes, the same order
                std::stable_sort(x.notes.begin(), x.notes.end(), [&](const NoteEv& a, const NoteEv& b) { return a.frame != b.frame ? a.frame < b.frame : rk(a) < rk(b); });
                x.pos = 0; x.gk = x.sk = 0; x.L.assign(quantum, 0.f); x.R.assign(quantum, 0.f); x.stopped = false;
            }
            for (auto& x : n.npLv) { x.L.assign(quantum, 0.f); x.R.assign(quantum, 0.f); }   // task NP 23
        }
        for (auto& n : nodes) { n.fresh = true; n.oL.assign(quantum, 0); n.oR.assign(quantum, 0); }
        for (auto* w : {&wL, &wR, &wtL, &wtR, &wvL, &wvR, &wsL, &wsR}) w->assign(quantum, 0.f);
        for (auto* w : {&pL, &pR, &ptL, &ptR, &pvL, &pvR, &psL, &psR}) w->assign(quantum, 0.f);
        ownL.resize(nodes.size()); ownR.resize(nodes.size()); for (size_t i = 0; i < nodes.size(); i++) { ownL[i] = nodes[i].oL.data(); ownR[i] = nodes[i].oR.data(); }
        fresh = true;
        planJobs();
        return true;
    }
    // Who waits for whom, for the thread pool (node_pool.h). The connections and the keys, and what else one node takes from
    // another: notes for an instrument or a device (task KIN) keep the order they have in `topo`, so the sound is the same.
    // Called by prepare(); again after the nodes or their connections changed, with the audio threads off the graph.
    JobPlan jobs;
    void planJobs() {
        std::vector<std::pair<int, int>> e; std::vector<int> at(nodes.size(), 0);
        for (size_t i = 0; i < topo.size(); i++) at[(size_t)topo[i]] = (int)i;
        auto tie = [&](int a, int b) { if (a != b) e.push_back(at[(size_t)a] < at[(size_t)b] ? std::make_pair(a, b) : std::make_pair(b, a)); };
        for (int i = 0; i < (int)nodes.size(); i++) {
            for (auto& c : nodes[i].in) e.push_back({c.from, i});
            for (auto& k : nodes[i].keys) e.push_back({k.second, i});
            for (auto& k : nodes[i].kinSlots) tie(k.second, i);
            for (BusNode* f : nodes[i].fol) tie(i, (int)(f - nodes.data()));
        }
        jobs.make((int)nodes.size(), e);
        poolW.assign((size_t)(NodePool::MAXT - 1) * 8 * (size_t)quantum, 0.f);
    }
    std::vector<float> poolW;                // the pool threads' own scratch, eight blocks each
    struct PoolJob { BusGraph* g; size_t pos; bool meter; const float* in; };
    static void poolRun(void* c, int ni, int worker) {
        const PoolJob& j = *(const PoolJob*)c; BusGraph& g = *j.g; const size_t Q = (size_t)g.quantum;
        float* w[8];
        if (worker == 0) { float* own[8] = {g.pL.data(), g.pR.data(), g.ptL.data(), g.ptR.data(), g.pvL.data(), g.pvR.data(), g.psL.data(), g.psR.data()}; std::copy(own, own + 8, w); }
        else for (size_t k = 0; k < 8; k++) w[k] = g.poolW.data() + ((size_t)(worker - 1) * 8 + k) * Q;
        RenderContext::rolling() = !g.liveOnly; g.songAt((long)j.pos);   // this thread's clock
        g.timedNode(ni, j.pos, w, j.in, j.meter);
    }
    void liveNode(int ni, size_t pos, float* const* w, const float* const* srcL, const float* const* srcR, const float* monIn) {
        const uint64_t t0 = costNow(); renderNode(ni, pos, w, srcL, srcR, monIn, true);
        const float d = (float)(costNow() - t0); float& s = nodes[ni].nsLive; s += (d - s) * (d > s ? 0.25f : 0.02f);
    }
    void timedNode(int ni, size_t pos, float* const* w, const float* in, bool meter) {
        const uint64_t t0 = costNow();
        renderNode(ni, pos, w, ownL.data(), ownR.data(), in, meter);
        BusNode& n = nodes[ni]; n.nsNow = (float)(costNow() - t0); n.ns += (n.nsNow - n.ns) * (n.nsNow > n.ns ? 0.25f : 0.02f);
    }
    bool poolFits(const NodePool* p, int threads) const { return p && threads > 1 && p->threads() > 1 && nodes.size() > 1 && nodes.size() <= (size_t)NodePool::MAXJ && jobs.size() == (int)nodes.size(); }
    // for a render that runs as fast as it can: how many threads are worth waking for a quantum that takes `ns` in all
    static int threadsFor(float ns, int most) { return std::max(1, std::min(most, (int)(ns / 25000.f) + 1)); }
    float nsAll() const { float s = 0; for (auto& n : nodes) s += n.ns; return s; }
    // the dear ones first: a long track that starts last is what everybody would wait for (now and then, no allocation)
    void sortJobs() { std::sort(jobs.order.begin(), jobs.order.end(), [&](int a, int b) { return nodes[a].ns != nodes[b].ns ? nodes[a].ns > nodes[b].ns : a < b; }); }

    // the latency the graph adds before a source's first sample is heard (the instruments' and look-ahead alignment)
    // (task NB H29: the nudges are left out of the maximum and the early shift is added: a track nudged late stays late)
    // (task NB, NP 5's 'NB needs' 1, 4 Dec: plus the source's own latency: every source is heard maxLat after its notes, so a
    // song whose instruments all report latency (Acid, Psy Bass: 20) is late by that much too, and a track beside a latent one
    // was cut 20 frames early in an export: the lead is the alignment target, not the largest added delay)
    // task NB 0.91 (BH2 E3c's 'NB needs'): a source's own latency exactly as prepare() counts it (instrument + its devices' most)
    // on a group or a return only what a device looks ahead counts: its grid devices are on the grid there and add nothing
    static int slotLat(BusNode& n, size_t k) {
        ChainSlot& s = n.chain->slot(k); if (!s.on) return 0;
        const Processor& pr = s.dev->proc();
        return n.isSource() ? std::max(pr.maxAddedLatency(), pr.lookAhead()) : pr.lookAhead();
    }
    static int latUpTo(BusNode& n, size_t slots) {   // the instrument and the first `slots` devices
        int l = n.inst ? n.inst->latency() : 0;
        if (n.chain) for (size_t k = 0; k < n.chain->size() && k < slots; k++) l += slotLat(n, k);
        return l;
    }
    static int ownLatOf(BusNode& n) { return latUpTo(n, (size_t)-1); }
    static bool looksAhead(BusNode& n) {
        if (n.chain) for (size_t k = 0; k < n.chain->size(); k++) if (n.chain->slot(k).on && n.chain->slot(k).dev->proc().lookAhead() > 0) return true;
        return false;
    }
    // ---- delay compensation for the whole graph (the old app's mxSolve). The longest path to the master sets the target; every
    // path waits for what it is missing, so all of them arrive on the same frame:
    //   - a source track waits after its devices (n.delay), as far as everything it feeds allows;
    //   - a connection (output or send) that needs more waits by itself (BusConn::late): the dry track beside a return with a compressor;
    //   - a key that would arrive late makes the listening track wait before its devices (n.head); one that arrives early waits (KeyLine).
    // The master's own devices delay the whole song alike and are not counted. With no look-ahead device in the graph only the
    // instruments' (and grid devices') latency is aligned, source by source, exactly as before (planned = false).
    // Returns how many nodes got another delay. The loading or command thread, no audio thread on the graph.
    bool planned = false; int target = 0;
    int planDelays() {
        const int N = (int)nodes.size(), top = (int)sr;
        std::vector<int> L(N), I(N, 0), A(N, 0), D(N, 0), H(N, 0);
        planned = false; target = 0;
        for (int i = 0; i < N; i++) {
            BusNode& n = nodes[i]; L[i] = ownLatOf(n); planned |= looksAhead(n);
            n.instLat = n.inst ? n.inst->latency() : 0; n.made.lat.resize(n.chain ? n.chain->size() : 0);   // task W2-C: for a stand-in in the next graph
            for (size_t k = 0; k < n.made.lat.size(); k++) { const Processor& pr = n.chain->slot(k).dev->proc(); n.made.lat[k] = {pr.maxAddedLatency(), pr.lookAhead()}; }
        }
        std::vector<std::vector<int>> eIn(N), eKey(N); std::vector<int> eOut(masterIn.size(), 0);
        for (int i = 0; i < N; i++) { eIn[i].assign(nodes[i].in.size(), 0); eKey[i].assign(nodes[i].keys.size(), 0); }
        // a second output leaves its track at the device that makes it, before the track's own delay: -1 for every other connection
        auto tap = [&](const BusConn& c) { return c.aux >= 0 ? latUpTo(nodes[c.from], nodes[c.from].aux[c.aux].slot + 1) : -1; };
        auto keyOn = [&](const BusNode& n, size_t slot) { return n.chain && slot < n.chain->size() && n.chain->slot(slot).on; };
        if (!planned) {
            for (int i = 0; i < N; i++) if (nodes[i].isSource()) target = std::max(target, L[i]);
            for (int i = 0; i < N; i++) if (nodes[i].isSource()) D[i] = target - L[i];
        } else {
            for (int i : topo) {   // forward: the earliest frame each node's sound can be ready
                BusNode& n = nodes[i]; int in = 0;
                for (auto& c : n.in) { if (n.isSource() && c.aux < 0) continue; const int t = tap(c); in = std::max(in, t >= 0 ? A[c.from] - L[c.from] + t : A[c.from]); }
                for (auto& k : n.keys) if (keyOn(n, k.first)) in = std::max(in, A[k.second] - latUpTo(n, k.first));
                A[i] = in + L[i];
            }
            for (auto& c : masterIn) { const BusNode& n = nodes[c.from]; if (n.isSource() || !n.in.empty()) target = std::max(target, A[c.from]); }   // an empty group or track holds nobody back
            std::vector<int> ro(N, INT_MAX);   // the earliest any taker needs the node's output
            for (auto& c : masterIn) if (c.aux < 0) ro[c.from] = std::min(ro[c.from], target);
            for (size_t q = topo.size(); q-- > 0;) {   // backward: as late as allowed, so the sources wait and the buses do not
                const int i = topo[q]; BusNode& n = nodes[i];
                const int r = ro[i] == INT_MAX ? target : ro[i];
                if (n.isSource()) { I[i] = A[i] - L[i]; H[i] = I[i]; D[i] = std::max(0, r - A[i]); }
                else I[i] = std::max(0, r - L[i]);
                for (auto& c : n.in) if (c.aux < 0 && !n.isSource()) ro[c.from] = std::min(ro[c.from], I[i]);
                for (auto& k : n.keys) if (keyOn(n, k.first)) ro[k.second] = std::min(ro[k.second], I[i] + latUpTo(n, k.first));
            }
            auto wait = [&](const BusConn& c, int need) { const int t = tap(c), at = t >= 0 ? I[c.from] + t : I[c.from] + L[c.from] + D[c.from]; return std::min(top, std::max(0, need - at)); };
            for (size_t q = 0; q < masterIn.size(); q++) eOut[q] = wait(masterIn[q], target);
            for (int i = 0; i < N; i++) {
                BusNode& n = nodes[i];
                for (size_t q = 0; q < n.in.size(); q++) if (!n.isSource() || n.in[q].aux >= 0) eIn[i][q] = wait(n.in[q], I[i]);
                for (size_t q = 0; q < n.keys.size(); q++) if (keyOn(n, n.keys[q].first)) { BusConn c; c.from = n.keys[q].second; eKey[i][q] = wait(c, I[i] + latUpTo(n, n.keys[q].first)); }
            }
        }
        int changed = 0; std::vector<uint8_t> moved(N, 0);
        for (size_t q = 0; q < masterIn.size(); q++) if (masterIn[q].late != eOut[q]) { masterIn[q].late = eOut[q]; moved[masterIn[q].from] = 1; }
        for (int i = 0; i < N; i++) {
            BusNode& n = nodes[i]; const bool source = n.isSource(); n.planSource = source;
            if (n.userDelay < 0) n.userDelay = n.delay;
            const int d = std::max(0, n.userDelay + std::min(top, D[i]) + std::max(0, n.nudge)), h = std::min(top, H[i]);
            if (d != n.delay || h != n.head) moved[i] = 1;
            n.delay = d; n.head = h; n.ownLat = L[i];
            n.playedDelay = source ? std::min(n.delay, std::max(0, n.nudge - std::max(0, nudgeLead))) : n.delay;   // task NB H29
            for (size_t q = 0; q < n.in.size(); q++) if (n.in[q].late != eIn[i][q]) { n.in[q].late = eIn[i][q]; moved[i] = 1; }
            n.keyLines.resize(n.keys.size());
            for (size_t q = 0; q < n.keys.size(); q++) if (n.keyLines[q].late != eKey[i][q]) { n.keyLines[q].late = eKey[i][q]; moved[i] = 1; }
        }
        for (uint8_t m : moved) changed += m;
        return changed;
    }
    // every delay line of the graph with the delay planned for it; the key lines' blocks
    template <class F> void eachLine(F&& f) {
        for (auto& c : masterIn) f(c.dl, c.late);
        for (auto& n : nodes) {
            f(n.dl, n.delay); f(n.headDl, n.head);
            for (auto& c : n.in) f(c.dl, c.late);
            for (auto& k : n.keyLines) { f(k.dl, k.late); if (k.dl.cap() && k.L.size() != (size_t)quantum) { k.L.assign(quantum, 0.f); k.R.assign(quantum, 0.f); } }
        }
    }
    void startLines() { eachLine([](DelayRing& r, int d) { r.make(d); r.start(d); }); }
    // ---- reduced latency: a track that is played or sung on is heard at once, nothing on its way waits (delay compensation makes
    // the others wait for the latest one). Its own clips stay in time with the other tracks: they, its note effects and what its
    // devices know of the song run lowShift frames behind the graph's place, which is what the track no longer waits. So nothing
    // in the song moves; only a key or the input comes sooner. It goes on when the input is listened to, with a track that is
    // armed, with the first key on one that may be played, or at Play for each of them, and stays on until the next Play or jump
    // (switching in mid-song starts the track's sounding notes again). ----
    std::unique_ptr<std::atomic<uint8_t>[]> lowSay;   // each node's state (only the playing project's graph has it)
    int waitOf(int late, int from) const { return isLow(from) ? 0 : late; }
    bool isLow(int ni) const { return lowSay && lowSay[(size_t)ni].load(std::memory_order_relaxed); }
    // what the track does not wait while it is on: before its devices, after them and on its way to its output
    int lowSkip(int ni) const {
        const BusNode& n = nodes[(size_t)ni]; int late = 0; bool any = false;
        auto way = [&](const std::vector<BusConn>& in) { for (auto& c : in) if (c.from == ni && !c.send && c.aux < 0) { late = any ? std::min(late, c.late) : c.late; any = true; } };
        way(masterIn); for (auto& o : nodes) way(o.in);
        return std::max(0, n.delay - n.playedDelay) + n.head + late;
    }
    long lowShiftOf(int ni) const { const int Q = quantum; return (long)((lowSkip(ni) + Q / 2) / Q) * Q; }   // whole quanta: at most half of one (1.3 ms) off
    // now: as soon as it can be; else at Play or a jump
    bool lowWanted(int ni, bool now) const {
        if (!lowSay || !played || ni >= playedN || (lowWay && !lowWay->load(std::memory_order_relaxed))) return false;
        const BusNode& n = nodes[(size_t)ni]; if (n.frzM != BusNode::FRZ_OFF || !n.isSource()) return false;
        return n.monOn || (n.inst && played[ni].load(std::memory_order_relaxed) >= (now ? 2 : 1));
    }
    // the place of the track's own song while the graph renders `pos` (before lowTo: the end of the pass before it, or a rest)
    static long lowPlace(const BusNode& n, long pos, bool* rest = nullptr) {
        const long p = pos - n.lowShift; if (rest) *rest = false;
        if (n.lowTo == BusNode::NO_JUMP || p >= n.lowTo) return p;
        if (n.lowFrom < 0) { if (rest) *rest = true; return p; }
        return n.lowTail ? n.lowFrom - (n.lowTo - p) : pos;   // a loop shorter than the wait: its clips play with the graph, as early as the keys
    }
    long placeOf(int ni, long pos) const { if (nodes[(size_t)ni].partOn) return nodes[(size_t)ni].partPos; return isLow(ni) ? lowPlace(nodes[(size_t)ni], pos) : pos; }
    // in mid-song: from this quantum on. What its clips hold here starts again, so nothing that sounds goes missing
    void lowEngage(int ni, long pos) {
        const int skip = lowSkip(ni); if (!skip && !isLow(ni)) return;
        BusNode& n = nodes[(size_t)ni]; n.lowShift = lowShiftOf(ni); lowSay[(size_t)ni].store(1, std::memory_order_relaxed);
        if (n.lowTo != BusNode::NO_JUMP && n.lowFrom < 0 && pos - n.lowShift < n.lowTo) n.lowTo = BusNode::NO_JUMP;
        const long p = std::max(0L, lowPlace(n, pos)); placeNode(n, (size_t)p); holdOn(n, p);
        for (int k = 0; k < 128; k++) if (n.inst && n.liveHeld[k]) n.nOn(0, k, 0.8, -1, quantum, sr);
        n.lowNext = lowPlace(n, pos); n.lowRest = false;
    }
    void holdOn(BusNode& n, long P) {   // after placeNode: the clips' notes that sound at P (an instrument that chases has them already)
        if (n.inst && !n.instByp && !n.inst->chases()) for (size_t i = 0; i < n.notePos; i++) { const NoteEv& e = n.notes[i];
            if (e.on == 1 && e.len > 0 && e.frame + e.len > P) n.nOn(0, e.pitch, e.vel, e.frame + e.len - P, quantum, sr); }
    }
    // before the node's quantum at pos: whether it is on, and the place of its own song. The thread that renders the node
    long lowStep(int ni, long pos) {
        BusNode& n = nodes[(size_t)ni]; n.lowRest = false;
        if (!isLow(ni)) { if (!lowWanted(ni, true)) return pos; lowEngage(ni, pos); if (!isLow(ni)) return pos; }
        else if (n.lowShift != lowShiftOf(ni)) lowEngage(ni, pos);   // a device on the way changed its latency
        const long p = lowPlace(n, pos, &n.lowRest), back = n.lowNext - p;
        if (n.lowRest) { n.lowNext = -1; return p; }
        if (back && !(back > 0 && back < quantum)) placeNode(n, (size_t)std::max(0L, p));   // the loop's start, or the end of the rest. A little back: the loop's end cut a quantum short
        n.lowNext = p + quantum;
        return p;
    }
    // ---- end reduced latency ----
    // ---- Live with parts (part_clock.h). partNode comes before a node's quantum, on the thread that renders it: the place of the
    // track's own song in it, and at a seam the notes: those before the seam at their frames, then the ones still sounding end,
    // exactly there. Keys held by hand, tails, delays and every device go on. Nothing is allocated. ----
    // the recordings that go on over the edge at place P: their sum just before it
    static void acrossEdge(const BusNode& n, long P, float& l, float& r) {
        l = r = 0;
        if (n.hasSrc) { const size_t k = (size_t)(P - 1); if (P > 0 && k < n.srcL.size()) { l = n.srcL[k]; r = n.srcMono ? l : k < n.srcR.size() ? n.srcR[k] : 0.f; } return; }
        for (const AClip& c : n.aclips) { if (c.at >= P || c.at + c.len <= P) continue;
            const long k = c.off + (P - 1 - c.at); if (k < 0 || k >= (long)c.L->size()) continue; const float g = c.level(P - 1 - c.at); l += (*c.L)[(size_t)k] * g; r += (*c.R)[(size_t)k] * g; }
    }
    // old: the place the track came to (PART_LOST: nowhere), n: the seam's frame in this quantum, to: its place from there on.
    // chase: notes that began before `to` and still sound there start now
    void partSeam(BusNode& nd, long old, int n, long to, bool chase) {
        const bool lost = old == BusNode::PART_LOST; const long end = lost ? 0 : old + n; const int Q = quantum;
        float al = 0, ar = 0, bl, br; if (!lost) acrossEdge(nd, end, al, ar); acrossEdge(nd, to, bl, br);
        nd.dcL = al - bl; nd.dcR = ar - br; nd.dcAt = n; nd.dcK = nd.dcL != 0 || nd.dcR != 0 ? BusNode::CUT_SOFT : 0;
        nd.cutN = n; nd.cutOld = lost ? LONG_MIN / 4 : old;
        if (!nd.inst) return;
        if (nd.instByp) { nd.notePos = firstAt(nd.notes, to); for (auto& x : nd.nx) x.pos = firstAt(x.notes, to); return; }
        const bool rolls = nd.inst->chases();
        auto controls = [&](const std::vector<NoteEv>& v, size_t k, inst::Instrument& in, bool lane) {   // the bend and the controllers as they stand there (the last value of each)
            bool any = false; for (auto& e : v) if (e.on == 2) { any = true; break; }
            if (lane) { in.ctl(4, 0, 0); in.ctl(1, 1, 0); } if (!any) return;
            int seen[16][2]; int ns = 0;
            for (size_t j = k; j-- > 0 && ns < 16;) { const NoteEv& e = v[j]; if (e.on != 2) continue;
                bool dup = false; for (int q = 0; q < ns; q++) dup = dup || (seen[q][0] == e.ctl && seen[q][1] == e.pitch);
                if (dup) continue; seen[ns][0] = e.ctl; seen[ns][1] = e.pitch; ns++; in.ctl(e.ctl, e.pitch, e.vel); }
            if (lane) return;
            bool pb = false, mw = false; for (int q = 0; q < ns; q++) { pb = pb || seen[q][0] == 2; mw = mw || (seen[q][0] == 1 && seen[q][1] == 1); }
            if (!pb) in.ctl(2, 0, 0); if (!mw) in.ctl(1, 1, 0);
        };
        if (nd.noteBus) {   // note effects: what they hold ends, and they stand as if the new place had been played up to here
            nd.inst->allNotesOff(0); nd.chordClear(); nd.notePos = firstAt(nd.notes, to);
            nd.noteFxWarm(ctx, sr, to, [&](size_t f) { tempoHere(f); }, Q, true);
            for (int k = 0; k < 128; k++) if (nd.liveHeld[k]) nd.nOn(n, k, 0.8, -1, Q, sr);
        } else {
            if (!lost) {
                while (nd.notePos < nd.notes.size() && nd.notes[nd.notePos].frame < end) {
                    const NoteEv& e = nd.notes[nd.notePos++]; const int off = (int)std::max(0L, e.frame - old);
                    if (e.on == 2) nd.inst->ctl(e.ctl, e.pitch, e.vel); else if (e.on) nd.nOn(off, e.pitch, e.vel, e.len, Q, sr); else nd.nOff(off, e.pitch, Q);
                }
                for (size_t i = 0; i < nd.notePos; i++) { const NoteEv& e = nd.notes[i]; if (e.on == 1 && e.len > 0 && e.frame + e.len >= end && !nd.liveHeld[e.pitch & 127]) nd.nOff(n, e.pitch, Q); }
            }
            nd.notePos = firstAt(nd.notes, to);
            if (chase || rolls) for (size_t i = 0; i < nd.notePos; i++) { const NoteEv& e = nd.notes[i];
                if (e.on == 1 && e.len > 0 && e.frame + e.len > to && !nd.liveHeld[e.pitch & 127]) nd.nOn(n, e.pitch, e.vel, e.frame + e.len - to, Q, sr); }
        }
        controls(nd.notes, nd.notePos, *nd.inst, false);
        for (auto& x : nd.nx) {
            if (!lost) {
                while (x.pos < x.notes.size() && x.notes[x.pos].frame < end) { const NoteEv& e = x.notes[x.pos++]; const int off = (int)std::max(0L, e.frame - old);
                    if (e.on == 2) x.inst->ctl(e.ctl, e.pitch, e.vel); else if (e.on) x.inst->noteOn(off, e.pitch, e.vel, e.len); else x.inst->noteOff(off, e.pitch); }
                for (size_t i = 0; i < x.pos; i++) { const NoteEv& e = x.notes[i]; if (e.on == 1 && e.len > 0 && e.frame + e.len >= end) x.inst->noteOff(n, e.pitch); }
            }
            x.pos = firstAt(x.notes, to); x.gk = x.sk = 0;
            if (chase || rolls) for (size_t i = 0; i < x.pos; i++) { const NoteEv& e = x.notes[i]; if (e.on == 1 && e.len > 0 && e.frame + e.len > to) x.inst->noteOn(n, e.pitch, e.vel, e.frame + e.len - to); }
            controls(x.notes, x.pos, *x.inst, true);
        }
    }
    // s: this quantum's clock; h: what the track is held to (null: nothing)
    void partNode(int ni, const PartNow& s, const PartCfg::Hold* h) {
        constexpr long PLACED = BusNode::PART_PLACED, LOST = BusNode::PART_LOST;
        BusNode& nd = nodes[(size_t)ni]; const int Q = quantum; long N = nd.partNext; nd.cutN = -1; nd.partOn = true;
        auto seam = [&](long old, int n, long to, bool chase) { if (nd.frzM) { frzThaw(ni, true, true); frzSet(nd, BusNode::FRZ_OFF); } partSeam(nd, old, n, to, chase); };
        if (s.rest) {   // a part's rule said stop: everything rests where the part ended, what rings goes on ringing
            if (s.cut >= 0) seam(N == PLACED ? (long)s.old : N, s.cut, (long)s.b, false);
            nd.partPos = (long)s.pos; nd.partNext = LOST; nd.lowRest = true; nd.hA = nd.hB = 0; nd.lowTo = BusNode::NO_JUMP; return;
        }
        // reduced latency (above): from here on when it is wanted (partLow: a key was pressed). The track then runs `shift` behind
        if (lowSay && !isLow(ni) && lowWanted(ni, !nd.partLow) && lowSkip(ni) > 0) lowSay[(size_t)ni].store(1, std::memory_order_relaxed);
        nd.partLow = false;
        const bool low = isLow(ni); if (low) nd.lowShift = lowShiftOf(ni);
        const long shift = low ? nd.lowShift : 0;
        if (s.cut >= 0) { nd.lowTo = (long)s.pos + s.cut; nd.lowFrom = N == LOST ? -1 : (long)s.old + s.cut; nd.lowTail = s.seamLen > shift && nd.lowFrom >= shift; }
        // the place of the track's own song, and the seam it meets in this quantum
        long p = (long)s.pos, old = (long)s.old, to = p + s.cut; int cut = s.cut; bool rest = false, chase = s.chase;
        if (low) {
            const long q = p - shift;
            if (nd.lowTo == BusNode::NO_JUMP || q >= nd.lowTo) { p = q; cut = -1; }
            else if (nd.lowFrom < 0 || nd.lowTail) {
                const bool meets = q + Q > nd.lowTo; to = nd.lowTo; cut = meets ? (int)(to - q) : -1;
                if (nd.lowFrom < 0) { p = q; old = LOST; rest = !meets; }
                else { old = nd.lowFrom - (nd.lowTo - q); p = meets ? q : old; }
            }   // else a part shorter than the wait: the clips play with the graph, as early as the keys
        }
        const bool was = nd.heldPart();
        if (s.on && h && h->b > h->a) {
            if (!was || nd.hA != (long)h->a || nd.hB != (long)h->b) {   // held from here on: it goes on where it is, or where it would be had the part before gone on
                const long a = (long)h->a, z = (long)h->b, len = z - a, here = N > LOST ? N : cut >= 0 ? old : p; long at = here;
                if (at < a || at > z) at = a + (long)(s.pa == h->a && s.pb == h->b ? partRound(s.tick - s.poff, len) : partRound((s.cut >= 0 ? s.old : s.pos) - s.a, len));
                nd.hA = a; nd.hB = z; nd.hBase = s.tick - (at - a); nd.hShift = shift; if (N == PLACED) N = here;
                partOfHold(s, h->a, h->b, nd.hBase, nd.hNo, nd.hRound);
            }
        } else if (was) { nd.hA = nd.hB = 0; chase = true; }
        if (nd.heldPart()) {
            if (nd.hShift != shift) { nd.hBase += shift - nd.hShift; nd.hShift = shift; }
            p = nd.hA + (long)partRound(s.tick - nd.hBase, nd.hB - nd.hA); cut = -1; rest = false; chase = false;
            nd.partPass = (uint32_t)nd.hBase + 1000003u * (uint32_t)((s.tick - nd.hBase + Q) / (nd.hB - nd.hA));
            if (p + Q > nd.hB) { cut = (int)(nd.hB - p); old = p; to = nd.hA; p = nd.hA - cut; }
        }
        if (!rest) {
            const long from = cut >= 0 ? old : p;   // where this quantum starts; the track may have come to another place (it was let go, its wait changed, a jump)
            if (N != PLACED && N != from && cut != 0) {
                const bool round = nd.heldPart() && N == nd.hB && from == nd.hA, late = !round && !nd.lowRest;
                if (cut < 0) { cut = 0; old = N; to = p; chase = late; } else if (old != LOST) seam(N, 0, from, late);
            } else if (cut == 0 && N != PLACED) old = N;
            if (cut >= 0) seam(old, cut, to, chase);
        }
        nd.lowRest = rest; nd.partPos = p; nd.partNext = s.leave ? PLACED : rest ? LOST : p + Q; nd.lowNext = p + Q;   // lowNext: Live goes off, lowStep goes on from here
    }
    // every node of one path (as seekSome)
    void partNodes(const PartNow& s, const PartCfg& c, const uint8_t* live, uint8_t which) {
        for (size_t i = 0; i < nodes.size(); i++) if (!live || (live[i] ? 1 : 0) == which) partNode((int)i, s, c.holds ? c.held((int)i) : nullptr);
    }
    // ---- end Live with parts ----
    int fadeLen() const { return std::max(64, (int)(sr * 0.02)); }
    // ---- end delay compensation ----
    // task NB 0.91: delay compensation again after a device changed its latency with a knob (Black Hole's White look-ahead
    // follows Horizon, Tilt and Mass; a Limiter's Look-ahead, the Pro EQ's Linear phase). The command thread, with every audio
    // thread off the graph (quiesce). A line that must be longer grows and keeps what it held; the sound fades from the old
    // delay to the new one over 20 ms (DelayRing). Returns how many nodes changed.
    int relatency() {
        const int changed = planDelays();
        eachLine([](DelayRing& r, int d) { r.grow(d); });
        return changed;
    }
    // task W2-C: the sources as planned, not isSource(): an audio thread may be swapping a track's clips while a command asks
    int sourceDelay() const {
        if (planned) { int u = 0; for (auto& n : nodes) if (n.planSource) u = std::max(u, n.userDelay); return target + u + std::max(0, nudgeLead); }
        int d = 0; for (auto& n : nodes) if (n.planSource) d = std::max(d, n.delay - std::max(0, n.nudge) + n.ownLat); return d + std::max(0, nudgeLead);
    }

    // task NB, the bridge: jump to a frame while the engine plays. Notes before it are skipped, every instrument is
    // silenced; devices keep their state (their tails ring on, as after a jump in the app). No allocation: safe on the
    // device's thread.
    // task NB, live notes: the delay lines are skipped while only live notes play; what they held is old, so it goes
    void clearDelays() { eachLine([](DelayRing& r, int) { r.clear(); }); }
    // loopEnd: the loop wraps there (-1: any other jump)
    // rolling: the song plays on from there (the notes held there go on in an instrument that chases); false: it stands
    void seek(size_t frame, long loopEnd = -1, bool rolling = true) { for (auto& n : nodes) jumpNode(n, frame, loopEnd, rolling); }
    void jumpNode(BusNode& n, size_t frame, long loopEnd = -1, bool rolling = true) {   // seekNode, and the note effects as they would stand there
        if (n.frzM) frzJump(n, (long)frame, loopEnd);
        n.partNext = n.heldPart() ? BusNode::PART_LOST : BusNode::PART_PLACED; n.dcK = 0;
        if (lowSay) {
            const int ni = (int)(&n - nodes.data());
            if (loopEnd >= 0) { if (isLow(ni)) { n.lowTo = (long)frame; n.lowFrom = loopEnd; n.lowTail = loopEnd - (long)frame > n.lowShift; return; } }   // the end of the pass is still to come
            else {
                const bool on = rolling && lowWanted(ni, false) && lowSkip(ni) > 0;
                lowSay[(size_t)ni].store(on, std::memory_order_relaxed); n.lowTo = BusNode::NO_JUMP; n.lowRest = false;
                if (on) { n.lowShift = lowShiftOf(ni); n.lowTo = (long)frame; n.lowFrom = -1; n.lowNext = -1; placeNode(n, frame, false); return; }
            }
        }
        placeNode(n, frame, rolling);
    }
    void placeNode(BusNode& n, size_t frame, bool rolling = true) {
        seekNode(n, frame);
        if (n.noteBus) { n.noteFxWarm(ctx, sr, (long)frame, [&](size_t f) { tempoHere(f); }, quantum, rolling); ctx.tempoOff(); }
        else if (rolling && n.inst && !n.instByp && n.inst->chases()) for (size_t i = 0; i < n.notePos; i++) { const NoteEv& e = n.notes[i];
            if (e.on == 1 && e.len > 0 && e.frame + e.len > (long)frame) n.rawOn(0, e.pitch, e.vel, e.frame + e.len - (long)frame, quantum, sr); }
    }
    // ---- the automatic background freeze ----
    std::unique_ptr<std::atomic<uint8_t>[]> frzSay;   // each node's frzM for the command thread (only the playing project's graph has it)
    void frzSet(BusNode& n, uint8_t m) { n.frzM = m; if (frzSay) frzSay[(size_t)(&n - nodes.data())].store(m, std::memory_order_release); }
    void frzJump(BusNode& n, long frame, long loopEnd) {
        const FrzTake& t = *n.frz; float a, b;
        if (loopEnd < 0) {   // Play, or a jump: from silence, as every track after a jump; a track on its way back is live from here
            n.frzNext = -1; n.frzWrap = false; if (n.frzM == BusNode::FRZ_WARM) frzSet(n, BusNode::FRZ_OFF);
            t.at(false, frame - 1, a, b); n.frzDL = -a; n.frzDR = -b; n.frzD = BusNode::FRZ_DECLICK; return;
        }
        float x, y; t.at(n.frzWrap, loopEnd - 1, x, y); n.frzNext = frame;
        n.frzWrap = t.wrapA == frame && t.wrapB == loopEnd;
        t.at(n.frzWrap, frame - 1, a, b); n.frzDL = x - a; n.frzDR = y - b; n.frzD = BusNode::FRZ_DECLICK;
    }
    static void frzRead(BusNode& n, long pos, float* L, float* R, int Q) {
        const FrzTake& t = *n.frz;
        if (n.frzWrap && pos >= t.wrapB) {   // the loop was switched off: on in the straight part
            float x, y, a, b; t.at(true, pos - 1, x, y); t.at(false, pos - 1, a, b);
            n.frzWrap = false; n.frzDL = x - a; n.frzDR = y - b; n.frzD = BusNode::FRZ_DECLICK;
        }
        const std::vector<float>&a = n.frzWrap ? t.wL : t.L, &b = n.frzWrap ? t.wR : t.R; const long o = n.frzWrap ? pos - t.wrapA + 1 : pos;
        const long have = std::max(0L, std::min((long)Q, (long)a.size() - o));
        if (o < 0 || have <= 0) { std::fill(L, L + Q, 0.f); std::fill(R, R + Q, 0.f); }
        else { std::copy(a.data() + o, a.data() + o + have, L); std::fill(L + have, L + Q, 0.f); std::copy(b.data() + o, b.data() + o + have, R); std::fill(R + have, R + Q, 0.f); }
        for (int i = 0; i < Q && n.frzD > 0; i++, n.frzD--) { const float k = (float)n.frzD / BusNode::FRZ_DECLICK; L[i] += n.frzDL * k; R[i] += n.frzDR * k; }
    }
    // The track goes back to its instrument and devices. now: at once (a knob, an edit, a key); else they first run unheard until
    // the notes sounding now have ended and the tails have built up. The transport stands: from the next sound on. Audio thread.
    void frzThaw(int ni, bool now, bool rolling) {
        BusNode& n = nodes[(size_t)ni];
        if (n.frzM == BusNode::FRZ_OFF) return;
        if (!rolling || n.frzNext < 0) { frzSet(n, BusNode::FRZ_OFF); return; }
        if (n.frzM == BusNode::FRZ_ON) {
            const long P = n.frzNext; long end = P;
            placeNode(n, (size_t)P);
            if (n.inst && !n.instByp) for (size_t i = 0; i < n.notePos; i++) { const NoteEv& e = n.notes[i];
                if (e.on == 1 && e.len > 0 && e.frame + e.len > P) { if (!n.inst->chases()) n.nOn(0, e.pitch, e.vel, e.frame + e.len - P, quantum, sr); end = std::max(end, e.frame + e.len); } }
            n.frzLeft = std::min(end - P, (long)(17 * sr)) + (long)(3 * sr); n.frzFade = 0; frzSet(n, BusNode::FRZ_WARM);
        }
        if (now) n.frzLeft = 0;
    }
    // ---- end background freeze ----
    static void seekNode(BusNode& n, size_t frame) {
        {
            if (!n.inst) return;
            size_t k = 0; while (k < n.notes.size() && n.notes[k].frame < (long)frame) k++;
            n.notePos = k; n.inst->allNotesOff(0); n.chordClear();   // task NB FX run 48
            for (auto& x : n.nx) {   // task NP 3: the expression lanes jump too; their bend and controllers as they stand at the frame
                size_t q = 0; while (q < x.notes.size() && x.notes[q].frame < (long)frame) q++;
                x.pos = q; x.inst->allNotesOff(0); x.inst->ctl(4, 0, 0); x.inst->ctl(1, 1, 0); x.gk = x.sk = 0;
                for (size_t j = 0; j < q; j++) { const NoteEv& e = x.notes[j];
                    if (e.on == 2) x.inst->ctl(e.ctl, e.pitch, e.vel);
                    else if (e.on == 1 && e.len > 0 && e.frame + e.len > (long)frame && !n.instByp && n.inst->chases()) x.inst->noteOn(0, e.pitch, e.vel, e.frame + e.len - (long)frame); }
            }
            // alengine 0.19: the clip lanes' bend and controllers as they stand at the frame (the last value of each)
            bool any = false; for (auto& e : n.notes) if (e.on == 2) { any = true; break; }
            if (!any) return;
            int seen[16][2]; int ns = 0;
            for (size_t j = k; j-- > 0;) {
                const NoteEv& e = n.notes[j]; if (e.on != 2) continue;
                bool dup = false; for (int q = 0; q < ns; q++) if (seen[q][0] == e.ctl && seen[q][1] == e.pitch) { dup = true; break; }
                if (dup) continue;
                if (ns < 16) { seen[ns][0] = e.ctl; seen[ns][1] = e.pitch; ns++; }
                n.inst->ctl(e.ctl, e.pitch, e.vel);
            }
            bool pb = false, mw = false; for (int q = 0; q < ns; q++) { if (seen[q][0] == 2) pb = true; if (seen[q][0] == 1 && seen[q][1] == 1) mw = true; }
            if (!pb) n.inst->ctl(2, 0, 0);
            if (!mw) n.inst->ctl(1, 1, 0);
        }
    }

    // ---- task NB launch (alengine 0.56, FT-F8b's 'NB needs'): a track's clips swapped while the song plays (the 'clips' command),
    // on the thread that renders the node, just before its quantum at frame P (no reload, the devices and the instrument keep
    // their state). A note the old clips hold at P (on before P, off at P or later) that the new clips do not hold the same way is
    // ended at once (through the Chord), so nothing hangs; everything of the new list from P on plays as usual. The page sends a
    // launch before its quantise point, where both lists agree, so a launch switches on the frame. No allocation (swaps).
    static void sortNotes(std::vector<NoteEv>& v) {   // as prepare(): at one frame note offs, then controllers, then note ons
        auto rk = [](const NoteEv& e) { return e.on == 0 ? 0 : e.on == 2 ? 1 : 2; };
        std::stable_sort(v.begin(), v.end(), [&](const NoteEv& a, const NoteEv& b) { return a.frame != b.frame ? a.frame < b.frame : rk(a) < rk(b); });
    }
    static size_t firstAt(const std::vector<NoteEv>& v, long P) {
        return (size_t)(std::lower_bound(v.begin(), v.end(), P, [](const NoteEv& e, long f) { return e.frame < f; }) - v.begin());
    }
    static bool holds(const std::vector<NoteEv>& v, const NoteEv& on, long P) {
        for (size_t i = firstAt(v, on.frame); i < v.size() && v[i].frame == on.frame; i++) { const NoteEv& e = v[i]; if (e.on == 1 && e.pitch == on.pitch && e.frame + e.len >= P) return true; }
        return false;
    }
    // notes/ac: the new lists (taken, the old ones handed back in them); returns how many sounding notes were ended
    static int swapClips(BusNode& n, std::vector<NoteEv>* notes, std::vector<AClip>* ac, long P, int Q, double sr, std::vector<ClipEnv>* cenv = nullptr, long long at = -1, bool rolling = true) {
        if (ac) n.aclips.swap(*ac);
        if (cenv) n.cenv.swap(*cenv);   // task NB 1.25
        int ended = 0;
        if (notes) {
            if (n.inst && !n.instByp) {
                const size_t e0 = firstAt(n.notes, P);
                for (size_t i = 0; i < e0; i++) { const NoteEv& e = n.notes[i]; if (e.on != 1 || e.len <= 0 || e.frame + e.len < P) continue;
                    if (!holds(*notes, e, P) && !n.liveHeld[e.pitch & 127]) { n.nOff(0, e.pitch, Q); ended++; } }
            }
            n.notes.swap(*notes);
            n.notePos = firstAt(n.notes, P);
            // task SPB: the launch point is a little behind (the playback path renders ahead of the sound): the notes that began
            // since then start now, so the downbeat is late by that much instead of missing. Further back (a jump) nothing is chased.
            // An instrument that chases (Psy Bass's roll) starts every note that the new clips hold here.
            const bool all = rolling && n.inst && n.inst->chases();
            if (n.inst && !n.instByp && (all || (at >= 0 && at < P && P - at < (long)(0.15 * sr))))
                for (size_t i = all ? 0 : firstAt(n.notes, (long)at); i < n.notePos; i++) { const NoteEv& e = n.notes[i];
                    if (e.on == 1 && e.len > 0 && e.frame + e.len > P && !n.liveHeld[e.pitch & 127] && !holds(*notes, e, P)) n.nOn(0, e.pitch, e.vel, e.frame + e.len - P, Q, sr); }
        }
        return ended;
    }
    // ---- end task NB launch ----

    // sums the connections into L/R; returns whether the result is mono (one mono connection, or none)
    // The Stage's room: what a placed track sends to the room's ring. Its 'stage' device (core/dev_stage.h, the last one of
    // its chain) works it out from where the sound stands; a track without one sends nothing.
    // How much louder this app's pan makes a sound whose left and right are the same: at pan p to the right it gives
    // (cos x, 1 + sin x) of it, x = p of a quarter turn, which is the middle's power times 1 + sin x (3 dB at the end).
    // In the room the place turns the sound and this keeps its level. (A track of one channel is taken as two alike.)
    static float splitAt(double v) { return (float)std::max(-1.0, std::min(1.0, v)); }
    static float stagePanGain(float pan) { const double p = std::min(1.0, std::fabs((double)pan)); return (float)std::sqrt(1 + fdlibm::sin(p * 1.5707963267948966)); }
    static float stageLevel(BusNode& nd) {
        if (!nd.chain) return 0.f;
        for (size_t k = nd.chain->size(); k-- > 0;) { ChainSlot& s = nd.chain->slot(k); if (s.dev && s.type == "stage") return std::max(0.f, s.dev->proc().stageSend()); }
        return 0.f;
    }
    // task NB H26: srcL/srcR[i] is node i's output for this quantum (its own oL/oR, or the playback path's queue)
    bool sumInputs(const std::vector<BusConn>& in, float* L, float* R, float* tmpL, float* tmpR, int Q, bool& silentNone, const float* const* srcL, const float* const* srcR) {
        silentNone = in.empty();
        if (in.empty()) { for (int i = 0; i < Q; i++) L[i] = R[i] = 0.f; return true; }
        auto connOut = [&](const BusConn& c, const float*& cl, const float*& cr) {
            // task NB 0.84: a device's second output (on the same path as this node: liveClosure ties them)
            const float* xl = c.aux >= 0 ? nodes[c.from].aux[c.aux].L.data() : c.pre ? nodes[c.from].preL.data() : srcL[c.from];   // task NB 1.24: pre
            const float* xr = c.aux >= 0 ? nodes[c.from].aux[c.aux].R.data() : c.pre ? nodes[c.from].preR.data() : srcR[c.from];
            if (c.dl.cap() && !liveOnly) {   // delay compensation: this connection waits
                for (int i = 0; i < Q; i++) { tmpL[i] = xl[i]; tmpR[i] = xr[i]; }
                c.dl.run(tmpL, tmpR, Q, waitOf(c.late, c.from), fadeLen());
                xl = tmpL; xr = tmpR;
            }
            if (!c.send) { cl = xl; cr = xr; return; }
            const float lv = c.stage ? stageLevel(nodes[c.from]) : c.level;
            if (c.levelNow < 0.f || c.levelNow == lv) { gainFixed(lv, xl, tmpL, Q); gainFixed(lv, xr, tmpR, Q); }
            else { gainGlide(c.levelNow, lv, xl, tmpL, Q); gainGlide(c.levelNow, lv, xr, tmpR, Q); }
            c.levelNow = lv;
            cl = tmpL; cr = tmpR;
        };
        if (in.size() == 1) { const float *cl, *cr; connOut(in[0], cl, cr); for (int i = 0; i < Q; i++) { L[i] = cl[i]; R[i] = cr[i]; } return false; }
        // AudioNodeInput::SumAllConnections: the summing bus is zeroed (flagged silent), the first connection is copied
        // into it (AudioChannel::SumFrom on a silent channel), the others added with Vadd. Copying, not 0 + x, keeps a
        // -0 (task NB-N3e: on the Mac the EQ's mid/side merger gave -0 + -0 where 0 + -0 + -0 is +0)
        bool first = true;
        for (auto& c : in) {
            const float *cl, *cr; connOut(c, cl, cr);
            if (first) { for (int i = 0; i < Q; i++) { L[i] = cl[i]; R[i] = cr[i]; } first = false; }
            else { addInto(cl, L, Q); addInto(cr, R, Q); }
        }
        return false;   // every node's output (a pan) is stereo
    }

    // scratch for one quantum, sized in prepare() so the live engine never allocates on the device's thread
    std::vector<float> wL, wR, wtL, wtR, wvL, wvR, wsL, wsR;
    bool fresh = true;                       // the first quantum since prepare(): pans are set, not glided
    // task NB, live notes: while the transport stands still the engine renders the graph for live playing only: no clip
    // notes, no audio clips, no delay compensation (nothing to line up with), so a key is heard as soon as possible
    bool liveOnly = false;
    // task NB, input monitoring: this quantum's input frames (stride monStride floats a frame), null when none is open
    const float* monIn = nullptr; int monCh = 0, monStride = 8;

    // task NB, meters: the sums the page's track meters read (after the fader and the pan)
    // task NB scopes: keep the node's last BusNode::SCN frames (no allocation, the device's or the playback path's thread)
    static void scopeAdd(BusNode& nd, const float* a, const float* b, int Q) {
        const int n = std::min(Q, BusNode::SCN); const float* pa = a + (Q - n); const float* pb = b + (Q - n); uint32_t w = nd.scW;
        for (int i = 0; i < n; i++) { const uint32_t k = w++ & (BusNode::SCN - 1); nd.scL[k] = pa[i]; nd.scR[k] = pb[i]; }
        nd.scW = w;
        sptap::tap(&nd, a, b, Q);
        if (nd.watchK >= 0) {   // task MWV
            WatchRing& r = gWatch[nd.watchK]; uint64_t u = r.w.load(std::memory_order_relaxed);
            for (int i = 0; i < Q; i++) r.v[(size_t)u++ & (WatchRing::N - 1)].store(0.5f * (a[i] + b[i]), std::memory_order_relaxed);
            r.w.store(u, std::memory_order_release);
        }
    }
    static void meterAdd(BusNode& nd, const float* a, const float* b, int Q) {
        scopeAdd(nd, a, b, Q);   // task NB scopes
        if (nd.specR) nd.specR->mono(a, b, Q);   // task RST-A
        float pl = nd.mtPkL, pr = nd.mtPkR; double sl = 0, sr2 = 0, slr = 0;
        for (int i = 0; i < Q; i++) { const float x = a[i], y = b[i]; pl = std::max(pl, std::fabs(x)); pr = std::max(pr, std::fabs(y)); sl += (double)x * x; sr2 += (double)y * y; slr += (double)x * y; }
        nd.mtPkL = pl; nd.mtPkR = pr; nd.mtSsL += sl; nd.mtSsR += sr2; nd.mtSlr += slr; nd.mtN += (uint32_t)Q;
    }
    // task NB 1.33: a track's audio clips summed into L/R for this quantum (each one where it overlaps it); split out of
    // renderNode so an instrument in Effect mode on an audio track hears the same sound (nbTrackAudio)
    void nbClips(BusNode& nd, float* L, float* R, int Q, size_t pos) {
        for (int i = 0; i < Q; i++) L[i] = R[i] = 0.f;
        const long p0 = (long)pos, p1 = p0 + Q;
        for (const AClip& c : nd.aclips) {
            if (c.at >= p1 || c.at + c.len <= p0) continue;
            const long a = std::max(p0, c.at), b = std::min(p1, c.at + c.len);
            const std::vector<float>& cl = *c.L; const std::vector<float>& cr = *c.R;
            const bool fd = (c.fi > 0 && a < c.at + c.fi) || (c.fo > 0 && b > c.at + c.len - c.fo);
            if (c.env) {   // task NB 1.25: the clip through its envelopes, 256 frames at a time
                float tL[256], tR[256];
                for (long f0 = a; f0 < b; f0 += 256) {
                    const int m = (int)std::min(256L, b - f0);
                    for (int j = 0; j < m; j++) { const long f = f0 + j, k = c.off + (f - c.at);
                        if (k < 0 || k >= (long)cl.size()) { tL[j] = tR[j] = 0.f; continue; }
                        const float g = fd ? c.level(f - c.at) : c.gain; tL[j] = cl[k] * g; tR[j] = cr[k] * g; }
                    c.env->process(tL, tR, m, f0 - c.at, nd.pass);
                    for (int j = 0; j < m; j++) { L[f0 + j - p0] += tL[j]; R[f0 + j - p0] += tR[j]; }
                }
                continue;
            }
            for (long f = a; f < b; f++) {
                const long k = c.off + (f - c.at);
                if (k < 0 || k >= (long)cl.size()) continue;
                const float g = fd ? c.level(f - c.at) : c.gain;
                L[f - p0] += cl[k] * g; R[f - p0] += cr[k] * g;
            }
        }
    }
    // Live with parts: a quantum with a seam: the old place's sound up to it, the new one's from there on, and no step where a recording was cut
    template <class F> void cutAudio(BusNode& nd, float* L, float* R, int Q, size_t pos, F&& read) {
        const int n = nd.cutN;
        if (n < 0) read(L, R, Q, pos); else { if (n > 0) read(L, R, n, (size_t)nd.cutOld); if (n < Q) read(L + n, R + n, Q - n, pos + (size_t)n); }
        if (nd.dcK > 0) { for (int i = nd.dcAt; i < Q && nd.dcK > 0; i++, nd.dcK--) { const float k = (float)nd.dcK / BusNode::CUT_SOFT; L[i] += nd.dcL * k; R[i] += nd.dcR * k; } nd.dcAt = 0; }
    }
    void nbTrackAudio(BusNode& nd, float* L, float* R, int Q, size_t pos) {
        cutAudio(nd, L, R, Q, pos, [&](float* l, float* r, int m, size_t p) { nbTrackSound(nd, l, r, m, p); });
    }
    void nbTrackSound(BusNode& nd, float* L, float* R, int Q, size_t pos) {
        if (nd.hasSrc) { for (int i = 0; i < Q; i++) { size_t k = pos + i; L[i] = k < nd.srcL.size() ? nd.srcL[k] : 0.f; R[i] = nd.srcMono ? L[i] : (k < nd.srcR.size() ? nd.srcR[k] : 0.f); } }
        else nbClips(nd, L, R, Q, pos);
    }
    // one node's quantum (task NB H26: split out of renderQuantum so the live path and the playback path each run their own
    // nodes). w: eight scratch blocks; srcL/srcR: every node's output this quantum; monIn: the input for monitoring or null
    void renderNode(int ni, size_t pos, float* const* w, const float* const* srcL, const float* const* srcR, const float* monIn, bool meter) {
        const int Q = quantum;
        float *L = w[0], *R = w[1], *tL = w[2], *tR = w[3], *vL = w[4], *vR = w[5];
        BusNode& nd = nodes[ni];
        const bool first = nd.fresh; nd.fresh = false;
        const bool tc = timeCosts && (size_t)ni < costN;   // task NB costs
        const uint64_t tc0 = tc ? costNow() : 0; uint64_t tcI = 0, tcD = 0;
        bool mono = false; const bool full = nd.frzM == BusNode::FRZ_OFF;
        const long at = nd.partOn && !liveOnly ? nd.partPos : lowSay && !liveOnly ? lowStep(ni, (long)pos) : (long)pos;   // Live with parts, reduced latency: the place of the track's own song
        if (liveOnly) { nd.lowRest = false; nd.cutN = -1; }
        if (at != (long)pos) songAt(at);
        if (nd.frzM == BusNode::FRZ_ON && !liveOnly) frzRead(nd, (long)pos, L, R, Q);   // the background freeze: the recording in place of the instrument and the devices
        else nodeSound(ni, (size_t)at, w, srcL, srcR, monIn, mono, tc, tc0, tcI, tcD);
        nd.partOn = false; nd.cutN = -1;
        if (at != (long)pos) songAt((long)pos);
        if (nd.frzM == BusNode::FRZ_WARM) {
            if (liveOnly) frzSet(nd, BusNode::FRZ_OFF);
            else {
                if (mono) { for (int i = 0; i < Q; i++) R[i] = L[i]; mono = false; }
                frzRead(nd, (long)pos, tL, tR, Q);
                if (nd.frzLeft > 0) { std::copy(tL, tL + Q, L); std::copy(tR, tR + Q, R); nd.frzLeft -= Q; }
                else {
                    const int F = std::max(1, (int)(0.03 * sr));
                    for (int i = 0; i < Q; i++) { const float k = std::min(1.f, (float)(nd.frzFade + i) / F); L[i] = tL[i] + (L[i] - tL[i]) * k; R[i] = tR[i] + (R[i] - tR[i]) * k; }
                    if ((nd.frzFade += Q) >= F) frzSet(nd, BusNode::FRZ_OFF);
                }
            }
        }
        if (nd.frzM && !liveOnly) nd.frzNext = (long)pos + Q;
        if (measure) measure->raw(ni, L, mono ? L : R, Q);
        // the delay after the devices: exact whole samples (DelayNode at d/sr, measured). task NB H29, the played-track rule: the
        // delay this node wants now; a change fades over 20 ms
        if (nd.dl.cap() && !liveOnly) nd.dl.run(L, R, Q, isLow(ni) ? nd.playedDelay : nd.delay, fadeLen());
        if (measure) measure->pre(ni, L, mono ? L : R, Q);
        if (nd.preUsed) { for (int i = 0; i < Q; i++) { nd.preL[i] = L[i]; nd.preR[i] = mono ? L[i] : R[i]; } }   // task NB 1.24: the pre-fader tap
        if (nd.volNow == nd.vol || first) { gainFixed(nd.vol, L, vL, Q); if (!mono) gainFixed(nd.vol, R, vR, Q); }
        else { gainGlide(nd.volNow, nd.vol, L, vL, Q); if (!mono) gainGlide(nd.volNow, nd.vol, R, vR, Q); }
        nd.volNow = nd.vol;
        const bool split = nd.panL != -1 || nd.panR != 1 || nd.panLNow != -1 || nd.panRNow != 1;
        // in the Stage's room only the loudness of the pan is left: a split one counts as the middle of its two channels
        auto mid = [&](float p, float l, float r) { return split && nd.staged ? (float)((panSide(l, p) + panSide(r, p)) / 2) : p; };
        const float pan = mid(nd.pan, nd.panL, nd.panR), panWas = mid(nd.panNow, nd.panLNow, nd.panRNow);
        if (nd.staged) {
            // The Stage's room: a placed track's place says where it is, so a pan knob or lane does not turn it. What the
            // pan still gives is its loudness (stagePanGain): the song was balanced with it, and so it keeps its balance
            // when Space goes on or off. A change glides over the quantum.
            const float g = stagePanGain(pan), g0 = first ? g : stagePanGain(panWas); const float* vr = mono ? vL : vR;
            if (g0 == g) { gainFixed(g, vL, nd.oL.data(), Q); gainFixed(g, vr, nd.oR.data(), Q); }
            else { gainGlide(g0, g, vL, nd.oL.data(), Q); gainGlide(g0, g, vr, nd.oR.data(), Q); }
        }
        else if (split) {
            const SplitGains g = splitGains(nd.panL, nd.panR, pan, mono);
            panSplit(first ? g : splitGains(nd.panLNow, nd.panRNow, nd.panNow, mono), g, vL, vR, mono, nd.oL.data(), nd.oR.data(), (size_t)Q);
        }
        else if (nd.panNow == pan || first) panFixed(pan, vL, vR, mono, nd.oL.data(), nd.oR.data(), Q, first);   // pan.value set at the start: the first quantum is sample-accurate
        else {                           // a live pan change: the old and the new pan crossfaded over the quantum, no step
            panFixed(nd.panNow, vL, vR, mono, tL, tR, Q, false);
            panFixed(pan, vL, vR, mono, nd.oL.data(), nd.oR.data(), Q, false);
            for (int i = 0; i < Q; i++) { const float k = (float)(i + 1) / Q; nd.oL[i] = tL[i] + (nd.oL[i] - tL[i]) * k; nd.oR[i] = tR[i] + (nd.oR[i] - tR[i]) * k; }
        }
        nd.panNow = nd.pan; nd.panLNow = nd.panL; nd.panRNow = nd.panR;
        if (nd.ovsRamp) {   // task OVS: no step where a track's state, frozen at Stop, starts to be rendered again
            nd.ovsRamp = false; const int F = std::min(Q, 64);
            for (int i = 0; i < F; i++) { const float k = (float)i / F; nd.oL[i] *= k; nd.oR[i] *= k; }
        }
        if (tc) {   // task NB costs: the rest (source, sums, delay, fader, pan) and the frames timed
            CostAcc& ca = costs[ni]; const uint64_t all = costNow() - tc0;
            costAdd(ca.inst, tcI); costAdd(ca.rest, all > tcI + tcD ? all - tcI - tcD : 0); costAdd(ca.frames, (uint64_t)Q);
            if (full && !liveOnly) { costAdd(ca.full, all); costAdd(ca.fullFrames, (uint64_t)Q); }   // what the track costs when it is not played from a recording
        }
        if (meter) {   // task NB, meters: after the fader and the pan, where the page's track meters listen
            const float* a = nd.oL.data(); const float* b = nd.oR.data(); float pl = nd.mtPkL, pr = nd.mtPkR; double sl = 0, sr2 = 0, slr = 0;
            for (int i = 0; i < Q; i++) { const float x = a[i], y = b[i]; pl = std::max(pl, std::fabs(x)); pr = std::max(pr, std::fabs(y)); sl += (double)x * x; sr2 += (double)y * y; slr += (double)x * y; }
            nd.mtPkL = pl; nd.mtPkR = pr; nd.mtSsL += sl; nd.mtSsR += sr2; nd.mtSlr += slr; nd.mtN += (uint32_t)Q;
            scopeAdd(nd, a, b, Q);   // task NB scopes
        }
    }
    void songBeat(inst::Instrument& in, size_t pos) const {
        const double bpf = std::max(1.0, (double)ctx.bpm) / (60.0 * sr); const double b = (double)ctx.beat0 + (double)(long)pos * bpf; in.keyBeat(b); in.songBeat(b, bpf, !liveOnly);
    }
    // a node's sound before the delay compensation: its source (instrument, clips or inputs), the monitored input and the devices
    void nodeSound(int ni, size_t pos, float* const* w, const float* const* srcL, const float* const* srcR, const float* monIn, bool& mono, bool tc, uint64_t tc0, uint64_t& tcI, uint64_t& tcD) {
        const int Q = quantum; float *L = w[0], *R = w[1], *sL = w[6], *sR = w[7];
        BusNode& nd = nodes[ni]; const bool rest = liveOnly || nd.lowRest;   // the track's clips stand still
        if (nd.inst) {                   // an instrument: this quantum's notes at their frames, then its block
            while (!rest && nd.notePos < nd.notes.size() && nd.notes[nd.notePos].frame < (long)(pos + Q)) {
                const NoteEv& e = nd.notes[nd.notePos++];
                const int off = (int)std::max(0L, e.frame - (long)pos);
                if (nd.instByp) continue;
                if (e.on == 2) nd.inst->ctl(e.ctl, e.pitch, e.vel); else if (e.on) nd.nOn(off, e.pitch, e.vel, e.len, Q, sr); else nd.nOff(off, e.pitch, Q);   // task NB FX run 48: through the Chord
            }
            if (!nd.instByp) nd.singRun(monIn, monCh, monStride, Q, sr, w[3]);   // task SNG3: the Sing device's notes
            if (!nd.instByp) nd.noteFxRun(ctx, sr, Q, pos, !liveOnly);   // the Arpeggiator, MIDI Toolkit and Bouncy Notes
            nd.chordFlush(Q);
            if (nd.instByp) { for (int i = 0; i < Q; i++) L[i] = R[i] = 0.f; } else
            { if (!tmW.empty()) nd.inst->setTempo(ctx.bpm);   // task NB tempo
            nd.inst->songPos(std::max(0L, (long)pos), ctx.beat0);   // task NI run 6: the song's clock (the Fractal's pattern sits on the song's grid)
            songBeat(*nd.inst, (size_t)std::max(0L, (long)pos));
            if (nd.inst->wantsInput()) {   // task NP 13: a monitored instrument that listens (the Sing Synth): this quantum's input, mono
                if (monIn && nd.monOn && !nd.monAdd) {   // task NP 25: not in mode "add"
                    const bool k0 = nd.monC0 < monCh, k1 = nd.monC1 < monCh && nd.monC1 != nd.monC0; float* x = w[2];
                    for (int i = 0; i < Q; i++) { const float* f = monIn + (size_t)i * monStride; x[i] = k0 && k1 ? .5f * (f[nd.monC0] + f[nd.monC1]) : k0 ? f[nd.monC0] : k1 ? f[nd.monC1] : 0.f; }
                    nd.inst->inputLive(true); nd.inst->input(x, Q); nd.instIn = true;
                } else if (!rest && (nd.hasSrc || !nd.aclips.empty())) {   // ---- task NB 1.33 (PHY2's NB needs): Effect mode on an
                    // audio track: the track's own sound (its audio clips or its buffer), mono, is the listening instrument's input
                    nbTrackAudio(nd, L, R, Q, pos); float* x = w[2];
                    for (int i = 0; i < Q; i++) { x[i] = .5f * (L[i] + R[i]); L[i] = R[i] = 0.f; }
                    nd.inst->inputLive(false); nd.inst->input(x, Q); nd.instIn = true;   // ---- end task NB 1.33 ----
                } else if (nd.instIn) { nd.inst->inputEnd(); nd.instIn = false; }
            }
            nd.inst->process(L, R, Q); }
            const double keyNow = (double)ctx.beat0 + (double)std::max(0L, (long)pos) * std::max(1.0, (double)ctx.bpm) / (60.0 * sr);   // for the lanes' glides in key
            if (!nd.nx.empty() && !nd.instByp) {   // task NP 3: the expression lanes, added to the instrument's block
                const bool sync = (nd.nxTick++ & 3) == 0;
                for (auto& x : nd.nx) {
                    if (rest) { if (!x.stopped) { x.inst->allNotesOff(0); x.stopped = true; } }
                    else {
                        x.stopped = false;
                        if (!x.sp.empty()) nd.slideTo(*x.inst, BusNode::nxLine(x.sp, x.sk, (long)pos + Q - 1));   // before the notes: one that starts here starts with its own
                        while (x.pos < x.notes.size() && x.notes[x.pos].frame < (long)(pos + Q)) {
                            const NoteEv& e = x.notes[x.pos++]; const int off = (int)std::max(0L, e.frame - (long)pos);
                            if (e.on == 2) x.inst->ctl(e.ctl, e.pitch, e.vel); else if (e.on) { x.inst->noteOn(off, e.pitch, e.vel, e.len); NOTE_TAP.put(nd.tapId, e.pitch, e.vel, e.len > 0 ? e.len / sr : 0); } else { x.inst->noteOff(off, e.pitch); NOTE_TAP.put(nd.tapId, e.pitch, 0, 0); }
                        }
                    }
                    if (sync) x.inst->setOutDb(nd.inst->outDb());
                    if (sync) nd.laneDials(*x.inst);
                    if (sync) x.inst->follow(*nd.inst);
                    if (!tmW.empty()) x.inst->setTempo(ctx.bpm);   // task NB tempo
                    x.inst->songPos(std::max(0L, (long)pos), ctx.beat0); x.inst->keyBeat(keyNow);
                    x.inst->process(x.L.data(), x.R.data(), Q);
                    for (int i = 0; i < Q; i++) { const float gq = BusNode::nxGain(x, (long)pos + i); L[i] += x.L[i] * gq; R[i] += x.R[i] * gq; }
                }
            }
            if (!nd.npLv.empty() && !nd.instByp) {   // task NP 23: live MPE lanes (only the ones playing or ringing)
                const bool sync = (nd.npLvTick++ & 3) == 0; const float k = 1.f - std::exp(-1.f / (0.005f * (float)sr)), sk = 1.f - std::exp(-(float)Q / (0.008f * (float)sr));
                for (auto& x : nd.npLv) {
                    if (!x.held && x.quiet >= (long)sr) continue;
                    if (sync) BusNode::npLvSync(nd, x);
                    if (!nd.slide.k.empty()) {   // the finger's steps are glided over about 8 ms
                        x.s += (x.sT - x.s) * sk; if (std::fabs(x.sT - x.s) < 1e-4f) x.s = x.sT;
                        nd.slideTo(*x.inst, x.s);
                    }
                    x.fresh = false;
                    if (!tmW.empty()) x.inst->setTempo(ctx.bpm);
                    x.inst->songPos(std::max(0L, (long)pos), ctx.beat0); x.inst->keyBeat(keyNow);
                    x.inst->process(x.L.data(), x.R.data(), Q);
                    float pk = 0.f, gg = x.g;
                    for (int i = 0; i < Q; i++) { gg += (x.gT - gg) * k; const float a = x.L[i] * gg, b = x.R[i] * gg; L[i] += a; R[i] += b; pk = std::max(pk, std::max(std::fabs(a), std::fabs(b))); }
                    x.g = gg;
                    if (x.held || pk > 1e-5f) x.quiet = 0; else x.quiet += Q;
                }
            }
            if (!rest && !nd.cenv.empty() && !nd.instByp) {   // task NB 1.25
                const int n = nd.cutN; if (n < 0) clipEnvApply(nd.cenv, L, R, Q, (long)pos, nd.pass);
                else { if (n > 0) clipEnvApply(nd.cenv, L, R, n, nd.cutOld, nd.pass); if (n < Q) clipEnvApply(nd.cenv, L + n, R + n, Q - n, (long)pos + n, nd.pass); }
            }
            mono = false;
            if (tc) tcI = costNow() - tc0;   // task NB costs: the instrument (and its expression lanes)
        } else if (rest && (nd.hasSrc || !nd.aclips.empty())) {   // task NB, live notes: sources stand still
            for (int i = 0; i < Q; i++) L[i] = R[i] = 0.f;
            if (nd.cutN > 0) nbTrackSound(nd, L, R, nd.cutN, (size_t)nd.cutOld);   // up to where the part stops
            if (nd.dcK > 0) { const int n = nd.cutN; nd.cutN = -1; cutAudio(nd, L, R, Q, pos, [](float*, float*, int, size_t) {}); nd.cutN = n; }
            mono = false;
        } else if (nd.hasSrc && (nd.cutN >= 0 || nd.dcK > 0)) { nbTrackAudio(nd, L, R, Q, pos); mono = nd.srcMono;
        } else if (nd.hasSrc) {                 // a buffer straight into the track's input: one connection, passed on as it is
            for (int i = 0; i < Q; i++) { size_t k = pos + i; L[i] = k < nd.srcL.size() ? nd.srcL[k] : 0.f; R[i] = nd.srcMono ? L[i] : (k < nd.srcR.size() ? nd.srcR[k] : 0.f); }
            mono = nd.srcMono;
        } else if (!nd.aclips.empty()) {        // audio clips (task NB, the bridge): each one where it overlaps this quantum
            nbTrackAudio(nd, L, R, Q, pos);   // task NB 1.33: the clip summing moved into nbClips (also feeds Effect mode)
            mono = false;
        } else { bool none; mono = sumInputs(nd.in, L, R, sL, sR, Q, none, srcL, srcR); }
        if (nd.headDl.cap() && !liveOnly) nd.headDl.run(L, R, Q, isLow(ni) ? 0 : nd.head, fadeLen());   // delay compensation: the track waits for a key
        if (auxAny && (nd.inst || nd.hasSrc || !nd.aclips.empty()))   // task NB 0.84: a source track also hears the second outputs it takes
            for (auto& c : nd.in) if (c.aux >= 0) {
                if (mono) { for (int i = 0; i < Q; i++) R[i] = L[i]; mono = false; }
                const BusNode::AuxOut& o = nodes[c.from].aux[c.aux]; const float g = c.send ? c.level : 1.f;
                const float *xl = o.L.data(), *xr = o.R.data();
                if (c.dl.cap() && !liveOnly) {
                    for (int i = 0; i < Q; i++) { sL[i] = xl[i]; sR[i] = xr[i]; }
                    c.dl.run(sL, sR, Q, waitOf(c.late, c.from), fadeLen()); xl = sL; xr = sR;
                }
                for (int i = 0; i < Q; i++) { L[i] += xl[i] * g; R[i] += xr[i] * g; }
            }
        if (monIn && nd.monAdd && (nd.monOn || nd.monG > 0.f)) {   // task NP 25: mode "add": the input (mono) added to the track's sound
            if (mono) { for (int i = 0; i < Q; i++) R[i] = L[i]; mono = false; }
            const float tg = nd.monOn ? 1.f : 0.f; float gm = nd.monG; const bool k0 = nd.monC0 < monCh, k1 = nd.monC1 < monCh && nd.monC1 != nd.monC0;
            for (int i = 0; i < Q; i++) {
                gm = tg > gm ? std::min(tg, gm + 1.f / 64) : std::max(tg, gm - 1.f / 64);
                const float* f = monIn + (size_t)i * monStride;
                const float x = (k0 && k1 ? .5f * (f[nd.monC0] + f[nd.monC1]) : k0 ? f[nd.monC0] : k1 ? f[nd.monC1] : 0.f) * nd.monGain * gm;
                L[i] += x; R[i] += x;
            }
            nd.monG = gm;
        } else
        if (monIn && (nd.monOn || nd.monG > 0.f) && !nd.inst) {   // task NB, input monitoring: the input in place of the source
            if (mono) { for (int i = 0; i < Q; i++) R[i] = L[i]; mono = false; }
            const float tg = nd.monOn ? 1.f : 0.f; float gm = nd.monG; const bool k0 = nd.monC0 < monCh, k1 = nd.monC1 < monCh;
            for (int i = 0; i < Q; i++) {
                gm = tg > gm ? std::min(tg, gm + 1.f / 64) : std::max(tg, gm - 1.f / 64);
                const float* f = monIn + (size_t)i * monStride; const float a = k0 ? f[nd.monC0] : 0.f, b = k1 ? f[nd.monC1] : 0.f;
                L[i] = L[i] * (1.f - gm) + a * gm; R[i] = R[i] * (1.f - gm) + b * gm;
            }
            nd.monG = gm;
        }
        for (size_t q = 0; q < nd.keys.size(); q++) {
            auto& k = nd.keys[q]; Processor& pr = nd.chain->slot(k.first).dev->proc(); const bool pre = nd.keyPre(k.first) && nodes[k.second].preUsed;   // tap "fx": the source before its own fader
            const float* kl = pre ? nodes[k.second].preL.data() : srcL[k.second]; const float* kr = pre ? nodes[k.second].preR.data() : srcR[k.second];
            BusNode::KeyLine* x = q < nd.keyLines.size() ? &nd.keyLines[q] : nullptr;
            if (x && x->dl.cap() && !liveOnly) {   // delay compensation: the key waits for this track
                std::copy(kl, kl + Q, x->L.begin()); std::copy(kr, kr + Q, x->R.begin());
                x->dl.run(x->L.data(), x->R.data(), Q, waitOf(x->late, k.second), fadeLen()); kl = x->L.data(); kr = x->R.data();
            }
            pr.keyL = kl; pr.keyR = kr;
        }
        for (auto& k : nd.kinSlots) nd.chain->slot(k.first).dev->proc().keyNote = nodes[k.second].lastNote;   // task KIN
        for (auto& o : nd.aux) {   // task NB 0.84: this quantum's second outputs start silent; the device adds into them
            std::fill(o.L.begin(), o.L.end(), 0.f); std::fill(o.R.begin(), o.R.end(), 0.f);
            Processor& pr = nd.chain->slot(o.slot).dev->proc(); pr.auxL = o.L.data(); pr.auxR = o.R.data();
        }
        if (measure) measure->in(ni, L, mono ? L : R, Q);   // task W1-E
        if (nd.chain && nd.chain->levels.load(std::memory_order_relaxed)) nd.chain->source.after(L, mono ? L : R, Q);
        if (nd.chain && nd.chain->size()) {
            bool anyOn = false; for (size_t k = 0; k < nd.chain->size(); k++) anyOn |= nd.chain->slot(k).on;
            if (anyOn) {
                if (tc && !nd.slotNs.empty()) {   // task NB costs: each device's time
                    uint64_t* ns = nd.slotNs.data(); const size_t m = nd.slotNs.size();
                    for (size_t k = 0; k < m; k++) ns[k] = 0;
                    nd.chain->process(L, R, Q, &mono, ns, m);
                    CostAcc& ca = costs[ni];
                    for (size_t k = 0; k < m; k++) if (ns[k]) { costAdd(ca.dev[k], ns[k]); tcD += ns[k]; }
                } else
                nd.chain->process(L, R, Q, &mono);   // a worklet device gives two channels, the Pro EQ keeps one
            }
        }
    }

    // an export: the nodes nobody can hear are not rendered (a stem's scene holds the whole song with the other tracks at volume 0).
    // moves[i] = 1: something moves node i's volume; ties: {a, b} = b also needs a (a modulator that listens to it)
    std::vector<uint8_t> unheard;
    void skipUnheard(const std::vector<uint8_t>& moves, const std::vector<std::pair<int, int>>& ties) {
        const size_t N = nodes.size(); std::vector<uint8_t> need(N, 0);
        auto loud = [&](int k) { return nodes[(size_t)k].vol != 0 || moves[(size_t)k]; };
        auto hear = [&](const std::vector<BusConn>& in) { for (auto& c : in) if (c.pre || c.aux >= 0 || loud(c.from)) need[(size_t)c.from] = 1; };
        hear(masterIn);
        for (bool more = true; more;) {
            const std::vector<uint8_t> was = need;
            for (size_t i = 0; i < N; i++) if (need[i]) {
                BusNode& n = nodes[i]; hear(n.in);
                for (auto& k : n.keys) if (n.keyPre(k.first) || loud(k.second)) need[(size_t)k.second] = 1;
                for (auto& k : n.kinSlots) need[(size_t)k.second] = 1;
            }
            for (size_t i = 0; i < N; i++) for (auto& f : nodes[i].fol) if (need[(size_t)(f - nodes.data())]) need[i] = 1;   // its notes play another track's instrument
            for (auto& t : ties) if (t.first >= 0 && t.second >= 0 && need[(size_t)t.second]) need[(size_t)t.first] = 1;
            more = was != need;
        }
        unheard.assign(N, 0); size_t k = 0;
        for (size_t i = 0; i < N; i++) if (!need[i]) { unheard[i] = 1; k++; std::fill(nodes[i].oL.begin(), nodes[i].oL.end(), 0.f); std::fill(nodes[i].oR.begin(), nodes[i].oR.end(), 0.f); }
        if (!k) unheard.clear();
    }

    // one quantum (quantum frames) at the absolute frame pos, into outL/outR (task NB: the live engine calls this
    // at any position; render() below calls it from 0, giving exactly the same bits as before)
    // pool (an export): the nodes on up to `threads` threads, the same bits
    void renderQuantum(size_t pos, float* outL, float* outR, NodePool* pool = nullptr, int threads = 1) {
        const int Q = quantum;
        if (poolFits(pool, threads)) {
            PoolJob j{this, pos, true, monIn}; pool->run(jobs, unheard.empty() ? nullptr : unheard.data(), poolRun, &j, threads);
            RenderContext::rolling() = !liveOnly; songAt((long)pos);
            mixMaster(Q, ownL.data(), ownR.data(), outL, outR); return;
        }
        float* w[8] = {wL.data(), wR.data(), wtL.data(), wtR.data(), wvL.data(), wvR.data(), wsL.data(), wsR.data()};
        RenderContext::rolling() = !liveOnly; songAt((long)pos);   // task NB tempo
        if (!unheard.empty()) { for (int ni : topo) if (!unheard[(size_t)ni]) timedNode(ni, pos, w, monIn, true); }
        else if (pool) for (int ni : topo) timedNode(ni, pos, w, monIn, true); else   // still measured: it may get dearer
        for (int ni : topo) liveNode(ni, pos, w, ownL.data(), ownR.data(), monIn);
        mixMaster(Q, ownL.data(), ownR.data(), outL, outR);
    }
    // task W1-E: the measuring export's ear on every node: the sound into its devices and after them (before the fader). Its
    // own oL/oR are the sound after the fader. Never set on the playing project.
    struct Measure { virtual ~Measure() {} virtual void in(int node, const float* L, const float* R, int n) = 0; virtual void pre(int node, const float* L, const float* R, int n) = 0;
        virtual void raw(int, const float*, const float*, int) {} };   // after the devices, before the delay compensation
    Measure* measure = nullptr;
    void mixMaster(int Q, const float* const* srcL, const float* const* srcR, float* outL, float* outR) {
        float *L = wL.data(), *R = wR.data(), *sL = wsL.data(), *sR = wsR.data();
        const bool first = fresh; fresh = false;
        bool none; sumInputs(masterIn, L, R, sL, sR, Q, none, srcL, srcR);
        if (masterNow == master || first) { gainFixed(master, L, L, Q); gainFixed(master, R, R, Q); }
        else { gainGlide(masterNow, master, L, L, Q); gainGlide(masterNow, master, R, R, Q); }
        masterNow = master;
        if (masterChain && masterChain->size()) {
            if (timeCosts && !masterNs.empty()) {   // each master device's time, as for the tracks
                std::fill(masterNs.begin(), masterNs.end(), 0);
                masterChain->process(L, R, Q, nullptr, masterNs.data(), masterNs.size());
                for (size_t k = 0; k < masterNs.size(); k++) if (masterNs[k]) costAdd(masterCost.dev[k], masterNs[k]);
            } else masterChain->process(L, R, Q);
        }
        if (timeCosts) costAdd(masterCost.frames, (uint64_t)Q);
        for (int i = 0; i < Q; i++) { outL[i] = L[i]; outR[i] = R[i]; }
    }

    // ---- task NB H26, two buffers (the user's yes, 1 Dec 13:00): a LIVE PATH, the device's thread at the device's small
    // buffer, for the tracks that are armed, monitored or played, and everything they feed (groups, returns, the master);
    // a PLAYBACK PATH, everything else, rendered ahead on its own thread into a queue. live[i] = 1: node i is on the live
    // path. A node's inputs on the playback path are always on it too (closure below), so the playback thread never reads
    // a live node; the live path reads a playback node's output from the queue (srcL/srcR).
    std::vector<const float*> ownL, ownR;    // every node's own oL/oR (the single path, and the playback path)
    std::vector<float> pL, pR, ptL, ptR, pvL, pvR, psL, psR;   // the playback path's own scratch
    // want -> the live set: a wanted node, anything it feeds (connections and sends) and any device keyed by it
    // task NB 0.84: a device's second output is not queued, so its track runs on the same path as every track that takes it:
    // a live taker pulls its source onto the live path too (auxForce: the sources pulled, scratch sized in prepare())
    bool auxAny = false; mutable std::vector<uint8_t> auxForce;
    void liveClosure(const uint8_t* want, uint8_t* live) const {
        const bool tie = auxAny && auxForce.size() == nodes.size();
        if (tie) { std::fill(auxForce.begin(), auxForce.end(), (uint8_t)0); for (auto& c : masterIn) if (c.aux >= 0) auxForce[c.from] = 1; }   // the master is always live
        for (int pass = 0; pass < 16; pass++) {
            for (int ni : topo) {
                const BusNode& nd = nodes[ni]; uint8_t v = (want[ni] || (tie && auxForce[ni])) ? 1 : 0;
                for (auto& c : nd.in) if (live[c.from]) { v = 1; break; }
                if (!v) for (auto& k : nd.keys) if (live[k.second]) { v = 1; break; }
                live[ni] = v;
            }
            if (!tie) return;
            bool more = false;
            for (int ni : topo) if (live[ni]) for (auto& k : nodes[ni].keys) if (nodes[ni].keyPre(k.first) && !live[k.second]) { auxForce[k.second] = 1; more = true; }
            for (int ni : topo) if (live[ni]) for (auto& c : nodes[ni].in) if ((c.aux >= 0 || c.pre) && !live[c.from]) { auxForce[c.from] = 1; more = true; }   // task NB 1.24: a pre-fader send too
            if (!more) return;
        }
    }
    // the playback path's quantum: its nodes only (live[i] == 0), each into its own oL/oR (no meters: the live path sums
    // them when it plays them, so the meters stay in time with the sound)
    void renderPlayback(size_t pos, const uint8_t* live, NodePool* pool = nullptr, int threads = 1) {
        if (poolFits(pool, threads)) { PoolJob j{this, pos, false, nullptr}; pool->run(jobs, live, poolRun, &j, threads); return; }
        float* w[8] = {pL.data(), pR.data(), ptL.data(), ptR.data(), pvL.data(), pvR.data(), psL.data(), psR.data()};
        RenderContext::rolling() = !liveOnly; songAt((long)pos);   // task NB tempo
        for (int ni : topo) if (!live[ni]) timedNode(ni, pos, w, nullptr, false);
    }
    // the live path's quantum: srcL/srcR already point at the queue for playback nodes and at oL/oR for live ones
    void renderLive(size_t pos, const uint8_t* live, const float* const* srcL, const float* const* srcR, float* outL, float* outR) {
        const int Q = quantum;
        float* w[8] = {wL.data(), wR.data(), wtL.data(), wtR.data(), wvL.data(), wvR.data(), wsL.data(), wsR.data()};
        RenderContext::rolling() = !liveOnly; songAt((long)pos);   // task NB tempo
        for (int ni : topo) {
            if (live[ni]) liveNode(ni, pos, w, srcL, srcR, monIn);
            else meterAdd(nodes[ni], srcL[ni], srcR[ni], Q);
        }
        mixMaster(Q, srcL, srcR, outL, outR);
    }
    // seek only the nodes one path owns (own[i] == want)
    void seekSome(size_t frame, const uint8_t* live, uint8_t which, long loopEnd = -1) {
        for (size_t i = 0; i < nodes.size(); i++) if ((live[i] ? 1 : 0) == which) jumpNode(nodes[i], frame, loopEnd);
    }

    void render(size_t n, float* outL, float* outR, NodePool* pool = nullptr, int threads = 1) {
        const int Q = quantum; int use = threads;
        std::vector<float> qL(Q), qR(Q);
        for (size_t pos = 0; pos < n; pos += Q) {
            const size_t keep = std::min<size_t>(Q, n - pos);
            if (pool && ((pos / Q) & 127) == 8) { sortJobs(); use = threadsFor(nsAll(), threads); }
            renderQuantum(pos, qL.data(), qR.data(), pool, use);
            for (size_t i = 0; i < keep; i++) { outL[pos + i] = qL[i]; outR[pos + i] = qR[i]; }
        }
    }
};

}  // namespace al
