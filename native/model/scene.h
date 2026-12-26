// SPDX-License-Identifier: GPL-3.0-or-later
// The engine's scene built from the song model (task NUI stage 2, T6): the C++ form of the page's nbScene
// (native/bridge/page-nb.js) with trkAudible, mxDestT, nbSdRids, nbFx and niSmpInst. 421Thalamus loads the result
// with its "project" command, the offline renderer albus renders it.
//
// Left out on purpose (Ilja, 21 Dec: the native app has to play, not be bit-for-bit with the web app):
//  - audio clips and the Sampler's own file: audio decoding comes with a later stage; an audio track is sent with no clips;
//  - sqOf (the Quality switch's own table per device): an effect's "q" is passed on as p._sq as it is (fxList).
#pragma once
#include "value.h"
#include "json.h"
#include "../dsp/al_stage_room.h"   // the Stage's rooms and walls by name (numbers only, no sound code)
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace fm { namespace scene {

inline Value (*appCast)(long long number) = nullptr;   // the app's own casts (numbers under 0), set once before any song is opened

struct Options {
    double sampleRate = 48000;
    double headroomDb = -6;      // UI.headroom's default
    bool bitPerfect = false;     // UI.bitPerfect
};

inline bool truthy(const Value& v) {
    if (v.isBool()) return v.boolean();
    if (v.isNum()) return v.num() != 0 && !std::isnan(v.num());
    if (v.isStr()) return !v.str().empty();
    return v.isArr() || v.isObj();
}
// JS +x for a field that should be a number (strings with numbers count, the rest is NaN -> 0 by "||0")
inline double numOr0(const Value& v) {
    if (v.isNum()) return std::isnan(v.num()) ? 0 : v.num();
    if (v.isBool()) return v.boolean() ? 1 : 0;
    if (v.isStr()) { std::string s(v.str()); char* e = nullptr; double d = std::strtod(s.c_str(), &e); return (e && *e == 0 && !s.empty()) ? d : 0; }
    return 0;
}
inline std::string idText(const Value& v) {
    if (v.isStr()) return std::string(v.str());
    if (v.isNum()) { std::string o; json::writeNumber(o, v.num()); return o; }
    return "";
}

// task NGP7 (the page's ftnApply, task FT-F10): note chance ch (0..1), ratchet rt (2..8 quick hits) and condition cd ('1:2',
// 'first', '!first') decided when the scene is made: the roll comes from the song's seed (S.chSeed), the clip, the note and
// the pass, so a song plays and exports the same until the seed changes. Notes without them pass through untouched.
inline int32_t chanceStr(const std::string& s) {
    uint32_t h = 7;
    for (unsigned char c : s) h = (h ^ c) * 16777619u;
    return (int32_t)h;
}
inline double chanceH(int32_t a, int32_t b, int32_t c, int32_t d) {
    uint32_t h = ((uint32_t)a ^ 0x9e3779b9u);
    for (int32_t x : {b, c, d}) { h = (h ^ (uint32_t)x) * 0x85ebca6bu; h ^= h >> 13; h = h * 0xc2b2ae35u; h ^= h >> 16; }
    return (double)h / 4294967296.0;
}
inline bool chanceCondOk(const std::string& cd, int pass) {
    if (cd.empty()) return true;
    if (cd == "first") return pass == 0;
    if (cd == "!first") return pass > 0;
    if (cd.size() == 3 && cd[1] == ':' && cd[0] >= '0' && cd[0] <= '9' && cd[2] >= '1' && cd[2] <= '9') return pass % (cd[2] - '0') == (cd[0] - '0') - 1;
    return true;
}
inline Value chanceNotes(const std::string& clipId, const Value& notes, int32_t seed, int pass) {
    if (!notes.isArr()) return notes;
    auto has = [](const Value& n) {
        if (!n.isObj() || truthy(n.get("m"))) return false;
        Value ch = n.get("ch"), rt = n.get("rt"), cd = n.get("cd");
        return (ch.isNum() && ch.num() < 1) || (rt.isNum() && rt.num() > 1) || (cd.isStr() && !cd.str().empty());
    };
    bool any = false;
    for (size_t i = 0; i < notes.size() && !any; i++) any = has(notes.at(i));
    if (!any) return notes;
    if (!seed) seed = 1;
    const int32_t cid = chanceStr(clipId);
    std::vector<Value> out;
    for (size_t i = 0; i < notes.size(); i++) {
        Value n = notes.at(i);
        if (!has(n)) { out.push_back(n); continue; }
        if (!chanceCondOk(n.get("cd").isStr() ? std::string(n.get("cd").str()) : "", pass)) continue;
        Value ch = n.get("ch");
        if (ch.isNum() && ch.num() < 1) {
            const double p = numOr0(n.get("p")), st = numOr0(n.get("s"));
            const double r = truthy(n.get("cg")) ? chanceH(seed, cid, (int32_t)(1e6 + numOr0(n.get("cg"))), pass)
                                                 : chanceH(seed, cid, (int32_t)(p * 100003 + std::round(st * 480)), pass);
            if (!(r < ch.num())) continue;
        }
        int rt = (int)numOr0(n.get("rt"));
        rt = rt < 1 ? 1 : rt > 8 ? 8 : rt;
        Value b = objWithout(objWithout(objWithout(n, key("ch")), key("cd")), key("rt"));
        if (rt < 2) { out.push_back(b); continue; }
        const double s0 = numOr0(n.get("s")), d = numOr0(n.get("l")) / rt;
        for (int k = 0; k < rt; k++) {
            Value h = objWith(objWith(b, key("s"), Value::num(std::round((s0 + k * d) * 1e6) / 1e6)), key("l"), Value::num(std::round(d * 0.8 * 1e6) / 1e6));
            if (k < rt - 1) h = objWithout(h, key("sl"));
            out.push_back(h);
        }
    }
    return makeArr(std::move(out));
}

// "FX off" on a track (t.fxByp): its effects are skipped, each keeps its own switch; devices that change the notes stay
inline bool noteFxType(std::string_view t) {   // the list is also in engine/core/dev_midifx.h (isNoteDevice)
    static const std::string_view T[] = {"arp", "mutil", "bnotes", "chord", "ndelay", "nlen", "nlatch", "nstrum", "nquant", "nvel", "nfilt", "nmono", "nrand", "nrep", "nacc", "nharm", "nseq", "nbend", "nlfo", "ntide", "ncan", "colny", "nhab", "nmet", "nffl", "nans"};
    for (auto k : T) if (t == k) return true;
    return false;
}
// a note device that can follow the song's key (its choice "scale" says "project")
inline bool keyedNoteFx(std::string_view t) { return t == "mutil" || t == "nrand" || t == "nseq"; }
// The devices that follow the song's notes the general way (engine/core/song_notes.h): p.src says where the allowed notes come
// from ("song" the song's key, "scale" an own one in p.scale and p.root, "chords" the chord lane, "track" the notes of the track
// p.srcT, "off" any note) and the scene puts p.kp, p.kr and p.tl beside it (songNotes below). Effects, note devices and
// instruments alike: a new device needs its type here, nothing else.
inline bool songNotesFx(std::string_view t) {
    static const std::string_view T[] = {
        // G1 notes
        "colny", "ncan", "nmet", "nhab", "nffl", "nans",
        // G2 time
        "colib",
        // G3 spectrum
        "tala",
        "chim", "dune",
        // Meld filters: the Filter's Ring in key
        "filter2",
        // G4 ringing and feedback
        "ceiba", "obsid", "serp", "carou",
        // G5 instruments
        "starl", "canvs",
        // the two-part synth
        "meldo",
        // the unison of the wavetable synths in steps of the key
        "venom", "wtab",
    };
    for (auto k : T) if (t == k) return true;
    return false;
}
// does this slot of a track's fx list reach the engine? (the scene's index counts these)
// f.sx: a section's mix switches it (app/song/section_mix.h), so it is there also while it is off, with "gate" 0
inline bool fxInScene(const Value& f, bool byp) {
    if (!truthy(f) || !truthy(f.get("type"))) return false;
    Value on = f.get("on");
    return (!(on.isBool() && !on.boolean()) || truthy(f.get("sx"))) && !(byp && !noteFxType(f.get("type").str()));
}
// How many ms a track plays later (or, negative, earlier): its Sample Delay devices ('sdly', p.ms) and an old song's t.ltNg,
// together -200..200 (the page's ltNgMs). The device has no processor: its time goes into the track's delay (nudgeUs).
constexpr double kTimingMax = 200;
inline double sampleDelayMs(const Value& fx) {
    if (fx.get("type").str() != "sdly") return 0;
    Value on = fx.get("on"); if (on.isBool() && !on.boolean()) return 0;
    return std::max(-kTimingMax, std::min(kTimingMax, numOr0(fx.get("p").get("ms"))));
}
inline double timingMs(const Value& t) {
    double v = std::max(-kTimingMax, std::min(kTimingMax, std::round(numOr0(t.get("ltNg")) * 100) / 100));
    Value F = t.get("fx");
    for (size_t i = 0; i < F.size(); i++) v += sampleDelayMs(F.at(i));
    return std::max(-kTimingMax, std::min(kTimingMax, std::round(v * 1e4) / 1e4));
}
// a scene without its tracks' timing: for a clip or a note rendered on its own (an early track would lose its first ms)
inline Value withoutTiming(const Value& sc) {
    std::vector<Value> ns; Value N = sc.get("nodes");
    for (size_t i = 0; i < N.size(); i++) ns.push_back(objWithout(N.at(i), key("nudgeUs")));
    return objWith(objWithout(sc, key("nudgeLeadUs")), key("nodes"), makeArr(std::move(ns)));
}

// ---- the Stage's room ("Space" on the Mixer's Stage; docs/stage-space.md) ----
// The song keeps:  S.space {on, room, wall, out, amt, tail}   the room: "booth" "studio" "club" "hall" "church" "open"; its walls:
//                    "wood" "concrete" "curtains" "glass"; out: "speakers" or "headphones"; amt: the room's amount in dB;
//                    tail: its ring's length in % (50..200)
//                  t.sp {on, x, y, z, w, amt}   a track's place: metres from the listener's ears (x right, y front, z up),
//                    w how much of its own width it keeps (0..1), amt its own share of the room in dB
// The scene: a placed track's node ends with a 'stage' device (pan 0), and one hidden return, '@space', carries the room's
// ring; the engine's side is engine/core/dev_stage.h.
constexpr const char* kStageRing = "@space";     // the hidden return's id
constexpr const char* kStageRingFx = "@tail";
// The track's own Gain, Width, phase and Bass mono are 'util' devices in its fx list, behind the song's own. The engine finds
// their knobs by these ids ("d" in params, auto and pmap), so their places in the list say nothing.
constexpr const char* kOwnFx = "@own";          // behind the devices: Width, phase, Bass mono, and the Gain of a song from before 1.859
constexpr const char* kFrontFx = "@in";         // before the devices ("front"): the Gain
constexpr const char* kStageFx = "@stage";       // the id of a placed track's 'stage' device in the scene
constexpr double kStageX = 0, kStageY = 2, kStageZ = 0;   // where a sound stands before it is moved: two metres in front
inline bool spaceOn(const Value& song) { return truthy(song.get("space").get("on")); }

// where the notes of a track begin, in song beats, sorted, each beat once: placed as the engine plays its clips (scene_load.h), muted
// clips and notes left out, notes of a muted track kept. only: one pitch, -1 = every note. The Volume Shaper's start (dev_md.h, Vs)
inline std::vector<double> noteStarts(const Value& track, int only = -1) {
    auto num = [](const Value& v, double none) { return v.isNum() ? v.num() : none; };
    auto on = [](const Value& v) { return (v.isBool() && v.boolean()) || (v.isNum() && v.num() != 0); };
    std::vector<double> o; const Value cl = track.get("clips");
    for (size_t c = 0; c < cl.size(); c++) {
        const Value C = cl.at(c), N = C.get("notes");
        if (on(C.get("mute"))) continue;
        const double cs = num(C.get("start"), 0), len = num(C.get("len"), 1e9), off = num(C.get("off"), 0);
        for (size_t n = 0; n < N.size(); n++) {
            const Value nt = N.at(n); const double ns = num(nt.get("s"), 0);
            if (on(nt.get("m")) || ns < off || ns >= off + len || (only >= 0 && (int)num(nt.get("p"), 60) != only)) continue;
            o.push_back(std::round((cs + ns - off) * 1e6) / 1e6);
        }
    }
    std::sort(o.begin(), o.end());
    o.erase(std::unique(o.begin(), o.end()), o.end());
    return o;
}

// ---- pitch classes as 12 bits (bit i = that note sounds, 0 = C): Keystone's key (keystoneKey below) and its picture
inline int rot12(int m, int r) { r = ((r % 12) + 12) % 12; return ((m << r) | (m >> (12 - r))) & 4095; }
inline int scaleBits(std::string_view s) {   // a scale from C; 0: no such scale. The song key's names and Keystone's own
    static const struct { const char* k; int m; } T[] = {
        {"major", 0xAB5}, {"minor", 0x5AD}, {"dorian", 0x6AD}, {"phrygian", 0x5AB}, {"lydian", 0xAD5}, {"mixolydian", 0x6B5}, {"locrian", 0x56B},
        {"harmonic minor", 0x9AD}, {"melodic minor", 0xAAD}, {"major pentatonic", 0x295}, {"minor pentatonic", 0x4A9}, {"blues", 0x4E9},
        {"whole tone", 0x555}, {"root and fifth", 0x081}, {"major chord", 0x091}, {"minor chord", 0x089}};
    for (auto& t : T) if (s == t.k) return t.m;
    return 0;
}

class Builder {
public:
    Builder(const Value& song, Options o = {}) : S_(song), opt_(o) {
        Value tr = S_.get("tracks");
        for (size_t i = 0; i < tr.size(); i++) { Value t = tr.at(i); std::string id = idText(t.get("id")); if (!id.empty() && !byId_.count(id)) byId_[id] = t; }
        readMixSends();
    }

    Value build() {
        Value tracks = S_.get("tracks");
        bool solo = false;
        for (size_t i = 0; i < tracks.size(); i++) if (truthy(tracks.at(i).get("solo"))) solo = true;
        std::vector<Value> nodes;
        std::vector<std::pair<std::string, std::vector<Value>>> inputs{{"@master", {}}};
        auto add = [&](const std::string& to, Value c) {
            for (auto& e : inputs) if (e.first == to) { e.second.push_back(std::move(c)); return; }
            inputs.push_back({to, {std::move(c)}});
        };
        const bool room = spaceOn(S_);          // the Stage's room (S.space, t.sp)
        std::vector<std::string> placed;        // the tracks heard from a place in it
        // the tracks' timing (Sample Delay): an early track makes the others wait
        int nudgeLead = 0;
        std::unordered_map<std::string, int> nudge = nudgeUs(&nudgeLead);
        for (size_t i = 0; i < tracks.size(); i++) {
            Value t = tracks.at(i);
            std::string id = idText(t.get("id"));
            std::string kind(t.get("kind").str());
            bool bus = kind == "group" || kind == "return";
            bool aud = audible(t, solo);
            Value inst = t.get("inst");
            if (truthy(t.get("frz"))) inst = Value();   // task RST-A: a frozen track plays its recording, an audio clip
            ObjBuilder n;
            n.set(key("id"), Value::str(id));
            n.set(key("kind"), Value::str(bus ? kind : (truthy(inst) ? "midi" : "audio")));
            n.set(key("vol"), Value::num(aud ? numOr0(t.get("vol")) * vcaGain(t) : 0));   // NUI8: times its VCA (ftF27G)
            const bool inRoom = room && staged(t);   // the Stage's room: this track is heard from its place in it
            n.set(key("pan"), Value::num(numOr0(t.get("pan"))));   // in the room its place says where it is; its pan only keeps the loudness it gave (BusGraph::stagePanGain)
            if (truthy(t.get("split").get("on"))) {   // split stereo pan: where its left and its right channel sit; pan moves both
                const Value l = t.get("split").get("l"), r = t.get("split").get("r");
                n.set(key("panl"), Value::num(l.isNum() ? l.num() : -1)); n.set(key("panr"), Value::num(r.isNum() ? r.num() : 1));
            }
            if (inRoom) {
                // its devices, then its own Gain, Width, phase and Bass mono (as a device, so they come before the room),
                // then its place in the room; the room's ring gets its share through a send of its own ("sp")
                std::vector<Value> L; const Value F = fxList(t.get("fx"), truthy(t.get("fxByp")), idText(t.get("id")));
                for (size_t k = 0; k < F.size(); k++) L.push_back(F.at(k));
                if (ownBehind(t)) L.push_back(ownFx(t));
                L.push_back(stageFx(t));
                if (ownBefore(t)) L.push_back(frontFx(t));
                n.set(key("fx"), makeArr(std::move(L)));
                placed.push_back(id);
            } else {
            // the track's own Gain (trim dB), Width (%), phase and Bass mono, from the channel panel beside the devices
            Value F = fxList(t.get("fx"), truthy(t.get("fxByp")), idText(t.get("id")));
            if (const bool behind = ownBehind(t), before = ownBefore(t); behind || before) {
                std::vector<Value> L;
                for (size_t k = 0; k < F.size(); k++) L.push_back(F.at(k));
                if (behind) L.push_back(ownFx(t));
                if (before) L.push_back(frontFx(t));
                F = makeArr(std::move(L));
            }
            n.set(key("fx"), F);
            }
            { auto it = nudge.find(id); if (it != nudge.end() && it->second > 0) n.set(key("nudgeUs"), Value::num(it->second)); }
            if (!bus && truthy(inst)) {
                Value I = instOf(inst);
                if (std::string_view p = I.get("preset").str(); p == "vxsyn" || p == "vxkit") I = objWith(I, key("npvk"), Value::str(idText(t.get("id"))));  // the name these two answer the microphone under
                n.set(key("inst"), I);
                std::vector<Value> clips;
                Value cl = t.get("clips");
                for (size_t c = 0; c < cl.size(); c++) {
                    Value C = cl.at(c);
                    if (!truthy(C.get("notes")) || truthy(C.get("mute"))) continue;
                    ObjBuilder o;
                    if (!C.get("start").isNull()) o.set(key("s"), C.get("start"));
                    if (!C.get("len").isNull()) o.set(key("l"), C.get("len"));
                    o.set(key("off"), truthy(C.get("off")) ? C.get("off") : Value::num(0));
                    o.set(key("notes"), chanceNotes(idText(C.get("id")), C.get("notes"), (int32_t)numOr0(S_.get("chSeed")), 0));
                    Value cc = C.get("cc");
                    if (cc.isObj()) {
                        ObjBuilder cb; bool any = false;
                        for (uint32_t k = 0; k < cc.obj()->size(); k++) {
                            const std::string& kn = keyText(cc.obj()->keyAt(k));
                            Value lane = cc.obj()->valAt(k);
                            bool digits = !kn.empty() && kn.find_first_not_of("0123456789") == std::string::npos;
                            if ((kn == "pb" || digits) && truthy(lane) && lane.size()) { cb.set(cc.obj()->keyAt(k), lane); any = true; }
                        }
                        if (any) o.set(key("cc"), cb.build());
                        if (any && C.get("pbr").isNum() && C.get("pbr").num() != 2) o.set(key("pbr"), C.get("pbr"));  // bend range, semitones
                    }
                    clips.push_back(o.build());
                }
                n.set(key("clips"), makeArr(std::move(clips)));
            } else if (!bus) {
                n.set(key("aclips"), emptyArr());
            }
            nodes.push_back(n.build());
            const Value* d = dest(t);
            std::string did = d ? idText(d->get("id")) : "";
            std::string to = d && byId_.count(did) && did != id ? did : "@master";
            { ObjBuilder c; c.set(key("from"), Value::str(id)); add(to, c.build()); }
            if (kind != "return") {
                Value sends = t.get("sends");
                for (const std::string& rid : sendRids(t, id)) {
                    double lv = numOr0(sends.get(rid));
                    if ((!(lv > 0) && !sendLane(id, rid)) || !byId_.count(rid) || rid == id) continue;
                    ObjBuilder c; c.set(key("from"), Value::str(id)); c.set(key("send"), Value::num(std::max(0.0, lv)));
                    if (truthy(t.get("sendPre").get(rid))) c.set(key("pre"), Value::boolean(true));   // NUI8: a pre-fader send (alengine 'sendPre')
                    add(rid, c.build());
                }
            }
        }
        if (!placed.empty()) {
            // the room's ring: one hidden return for the whole song. Each placed track sends to it what its place in the
            // room says ("sp": the engine takes the level from the track's 'stage' device), and it plays into the Master.
            ObjBuilder n, f;
            f.set(key("type"), Value::str("stagetail")); f.set(key("id"), Value::str(kStageRingFx)); f.set(key("p"), stageRoom(ObjBuilder()).build());
            n.set(key("id"), Value::str(kStageRing)); n.set(key("kind"), Value::str("return"));
            n.set(key("vol"), Value::num(1)); n.set(key("pan"), Value::num(0));
            n.set(key("fx"), makeArr({f.build()}));
            nodes.push_back(n.build());
            for (const std::string& id : placed) { ObjBuilder c; c.set(key("from"), Value::str(id)); c.set(key("sp"), Value::boolean(true)); add(kStageRing, c.build()); }
            { ObjBuilder c; c.set(key("from"), Value::str(kStageRing)); add("@master", c.build()); }
        }
        ObjBuilder sc;
        sc.set(key("sr"), Value::num(opt_.sampleRate));
        sc.set(key("quantum"), Value::num(128));
        sc.set(key("bpm"), S_.get("bpm"));
        sc.set(key("master"), Value::num(masterGain()));
        sc.set(key("masterFx"), fxList(S_.get("mfx")));
        if (truthy(S_.get("bmono").get("on"))) {  // Bass mono on the whole mix, before the master's effects
            const Value f = S_.get("bmono").get("f");
            sc.set(key("masterBmono"), Value::num(f.isNum() && f.num() > 0 ? f.num() : 120));
        }
        if (nudgeLead > 0) sc.set(key("nudgeLeadUs"), Value::num(nudgeLead));
        sc.set(key("nodes"), makeArr(std::move(nodes)));
        ObjBuilder in;
        for (auto& e : inputs) in.set(key(e.first), makeArr(std::move(e.second)));
        sc.set(key("inputs"), in.build());
        return sc.build();
    }

    // ---- the Stage's room (S.space and t.sp; docs/stage-space.md) ----
    // Is this track heard from a place in the room (when the room is on)? Switched on for it (t.sp.on), not a return, and no
    // group it plays through is in the room itself: then the whole group comes from the group's place.
    bool staged(const Value& t) const {
        if (!truthy(t.get("sp").get("on")) || t.get("kind").str() == "return") return false;
        const Value* d = dest(t);
        for (int n = 0; d && n < 64; n++) { if (truthy(d->get("sp").get("on")) && d->get("kind").str() != "return") return false; d = dest(*d); }
        return true;
    }
    // Where the track's Gain sits: before its devices (Ilja, 25 Dec 2026: GP1). A song from before that has its Gain behind them,
    // and keeps it there, so it sounds as it did: a Gain that is not 0 without the mark "trimIn". Turning the Gain writes the
    // mark, true or false, so it does not change places on its way through 0.
    static double ownGain(const Value& t) { return t.get("trim").isNum() ? t.get("trim").num() : 0; }
    static bool gainFront(const Value& t) { const Value* in = t.find("trimIn"); return in ? truthy(*in) : ownGain(t) == 0; }
    // is one of the song's lanes or modulators on this knob of the track? (its device has to be there then, at any value)
    bool moved(const Value& t, const char* knob) const {
        const std::string pid = "t:" + idText(t.get("id")) + ":" + knob;
        if (const Value L = S_.get("pauto").get(pid); truthy(L) && L.size()) return true;
        const Value M = t.get("mods");
        for (size_t i = 0; i < M.size(); i++) { const Value R = M.at(i).get("routes");
            for (size_t r = 0; r < R.size(); r++) if (idText(R.at(r).get("pid")) == pid) return true; }
        return false;
    }
    // "ownLive", only in the copy a recording of the track is made from: what stays live behind the recording and must not be
    // in it as well, also not when a lane or a modulator moves it ("behind": Width, phase, Bass mono; "all": the Gain too)
    static bool staysLive(const Value& t, const char* which) { const std::string_view l = t.get("ownLive").str(); return l == "all" || l == which; }
    // (a frozen track's recording has it already, unless it was made before the devices)
    bool ownBefore(const Value& t) const { return gainFront(t) && !staysLive(t, "all") && t.get("frz").get("mode").str() != "post" && (ownGain(t) != 0 || moved(t, "gain")); }
    bool ownBehind(const Value& t) const {
        if (staysLive(t, "behind")) return false;
        return !gainFront(t) || (t.get("width").isNum() && t.get("width").num() != 100) || truthy(t.get("phase")) || truthy(t.get("bmono").get("on")) || moved(t, "width");
    }
    // where its 'stage' device stands in its node's fx list: the number the engine knows it by (lanes, live moves)
    static int stageFxAt(const Value& t) {
        int n = 0; const Value F = t.get("fx"); const bool byp = truthy(t.get("fxByp"));
        for (size_t i = 0; i < F.size(); i++) if (fxInScene(F.at(i), byp)) n++;
        return n + (Builder(emptyObj()).ownBehind(t) ? 1 : 0);
    }

    // Per track id the delay in microseconds its timing asks for (the engine's nudgeUs; the page's ltNgPlan). A source track
    // carries its whole path: its own timing and that of every group it goes through (a group holds nothing itself). A return
    // only goes later: its sound comes from the sends. Every source waits for the earliest one (*lead = that wait, nudgeLeadUs).
    std::unordered_map<std::string, int> nudgeUs(int* lead = nullptr) const {
        std::unordered_map<std::string, int> out;
        Value tracks = S_.get("tracks");
        std::unordered_map<std::string, double> ms;
        bool any = false;
        for (size_t i = 0; i < tracks.size(); i++) { Value t = tracks.at(i); const double v = timingMs(t); ms[idText(t.get("id"))] = v; any = any || v != 0; }
        if (!any) return out;
        std::unordered_set<std::string> recv;
        for (size_t i = 0; i < tracks.size(); i++) { Value t = tracks.at(i); if (const Value* d = dest(t)) recv.insert(idText(d->get("id"))); }
        auto us = [](double v) { return (int)(v < 0 ? -std::round(-v * 1000) : std::round(v * 1000)); };
        auto path = [&](const Value& t) {
            double sum = 0; std::unordered_set<std::string> seen;
            const Value* x = &t;
            for (int n = 0; x && n < 64; n++) {
                const std::string id = idText(x->get("id"));
                if (!seen.insert(id).second) break;
                const bool ret = x->get("kind").str() == "return";
                sum += !ret ? ms[id] : x == &t ? std::max(0.0, ms[id]) : 0;
                x = dest(*x);
            }
            return sum;
        };
        int sh = 0;
        std::vector<std::pair<std::string, int>> src;
        for (size_t i = 0; i < tracks.size(); i++) {
            Value t = tracks.at(i);
            std::string id = idText(t.get("id")), kind(t.get("kind").str());
            if (kind == "group" || recv.count(id)) continue;
            const int p = us(path(t));
            if (kind == "return") { out[id] = std::max(0, p); continue; }
            src.push_back({id, p});
            if (-p > sh) sh = -p;
        }
        for (auto& e : src) out[e.first] = sh + e.second;
        if (lead) *lead = sh;
        return out;
    }

    // the same notes for a modulator that goes in key (engine/core/mod_graph.h InKey): the song's key, or the chords of the chord lane
    Value knobNotes(bool chords) const { return songNotes(chords ? objWith(emptyObj(), key("src"), Value::str("chords")) : emptyObj()); }

private:
    const Value* track(const std::string& id) const { auto it = byId_.find(id); return it == byId_.end() ? nullptr : &it->second; }
    const Value* grpOf(const Value& t) const {
        Value g = t.get("grp"); if (!truthy(g)) return nullptr;
        const Value* G = track(idText(g));
        if (!G || G->get("kind").str() != "group" || idText(G->get("id")) == idText(t.get("id"))) return nullptr;
        return G;
    }
    std::vector<const Value*> grpAnc(const Value& t) const {
        std::vector<const Value*> out; const Value* g = grpOf(t); int n = 0;
        while (g && n++ < 12) { out.push_back(g); g = grpOf(*g); }
        return out;
    }
    bool audible(const Value& t, bool solo) const {
        auto anc = grpAnc(t);
        if (truthy(t.get("mute"))) return false;
        for (auto* g : anc) if (truthy(g->get("mute"))) return false;
        if (!solo) return true;
        if (t.get("kind").str() == "return") return true;
        if (truthy(t.get("solo"))) return true;
        for (auto* g : anc) if (truthy(g->get("solo"))) return true;
        if (t.get("kind").str() == "group") {
            std::string gid = idText(t.get("id"));
            Value tracks = S_.get("tracks");
            for (size_t i = 0; i < tracks.size(); i++) {
                Value m = tracks.at(i);
                if (!truthy(m.get("solo")) || truthy(m.get("mute"))) continue;
                for (auto* g : grpAnc(m)) if (idText(g->get("id")) == gid) return true;
            }
        }
        return false;
    }
    const Value* rawOut(const Value& x) const {
        Value o = x.get("out"); if (!truthy(o) || o.str() == "master") return nullptr;
        return track(idText(o));
    }
    const Value* rawDest(const Value& x) const {   // mxRawDest with MXRV off
        Value o = x.get("out");
        if (truthy(o)) { if (o.str() == "master") return nullptr; if (const Value* t = track(idText(o))) return t; }
        return grpOf(x);
    }
    bool reach(const Value* b, const Value& a) const {   // abxReach: does b's path lead back to a?
        std::unordered_set<std::string> seen; std::vector<const Value*> st{b};
        std::string aid = idText(a.get("id"));
        while (!st.empty()) {
            const Value* x = st.back(); st.pop_back();
            if (!x) continue;
            std::string xid = idText(x->get("id"));
            if (!seen.insert(xid).second) continue;
            if (xid == aid) return true;
            if (const Value* g = rawDest(*x)) st.push_back(g);
        }
        return false;
    }
    const Value* dest(const Value& t) const {   // mxDestT
        const Value* o = rawOut(t);
        if (o && idText(o->get("id")) != idText(t.get("id")) && !reach(o, t)) return o;
        if (t.get("out").str() == "master") return nullptr;
        return grpOf(t);
    }
    bool sendLane(const std::string& tid, const std::string& rid) const {
        Value L = S_.get("pauto").get("t:" + tid + ":sd-" + rid);
        return (truthy(L) && L.size()) || modSends(tid).count(rid) || mixSends_.count(tid + ":" + rid);
    }
    // the sends some section's mix opens (S.sections[].mix names one of S.snaps; app/song/section_mix.h): they are connected at any
    // time, and so are the song's own while a mix is laid over it (S.mixOwn: the tracks without that mix)
    void readMixSends() {
        std::unordered_set<std::string> ids; Value Q = S_.get("sections");
        for (size_t i = 0; i < Q.size(); i++) { std::string m = idText(Q.at(i).get("mix")); if (!m.empty()) ids.insert(m); }
        if (ids.empty()) return;
        auto take = [&](const std::string& tid, const Value& s) {
            if (s.isObj()) for (uint32_t k = 0; k < s.obj()->size(); k++) if (numOr0(s.obj()->valAt(k)) > 0) mixSends_.insert(tid + ":" + keyText(s.obj()->keyAt(k)));
        };
        Value own = S_.get("mixOwn"), L = S_.get("snaps");
        for (size_t i = 0; i < own.size(); i++) take(idText(own.at(i).get("id")), own.at(i).get("sends"));
        for (size_t i = 0; i < L.size(); i++) {
            if (!ids.count(idText(L.at(i).get("id")))) continue;
            Value T = L.at(i).get("d").get("tracks");
            if (T.isObj()) for (uint32_t k = 0; k < T.obj()->size(); k++) take(keyText(T.obj()->keyAt(k)), T.obj()->valAt(k).get("sends"));
        }
    }
    std::unordered_set<std::string> mixSends_;   // "<track>:<return>"
    // the returns a modulator of the track opens (t.mods[].routes[].pid "t:<track>:sd-<return>")
    std::unordered_set<std::string> modSends(const std::string& tid) const {
        std::unordered_set<std::string> o; const std::string p = "t:" + tid + ":sd-";
        auto it = byId_.find(tid); if (it == byId_.end()) return o;
        Value M = it->second.get("mods");
        for (size_t i = 0; i < M.size(); i++) { Value R = M.at(i).get("routes");
            for (size_t r = 0; r < R.size(); r++) { std::string id = idText(R.at(r).get("pid")); if (id.compare(0, p.size(), p) == 0) o.insert(id.substr(p.size())); } }
        return o;
    }
    std::vector<std::string> sendRids(const Value& t, const std::string& tid) const {
        std::vector<std::string> o; std::unordered_set<std::string> seen;
        Value s = t.get("sends");
        if (s.isObj()) for (uint32_t k = 0; k < s.obj()->size(); k++) { const std::string& r = keyText(s.obj()->keyAt(k)); if (seen.insert(r).second) o.push_back(r); }
        Value A = S_.get("pauto"); std::string p = "t:" + tid + ":sd-";
        if (A.isObj()) for (uint32_t k = 0; k < A.obj()->size(); k++) {
            const std::string& kn = keyText(A.obj()->keyAt(k));
            Value L = A.obj()->valAt(k);
            if (kn.compare(0, p.size(), p) == 0 && truthy(L) && L.size()) { std::string r = kn.substr(p.size()); if (seen.insert(r).second) o.push_back(r); }
        }
        for (const std::string& r : modSends(tid)) if (seen.insert(r).second) o.push_back(r);
        std::vector<std::string> mix;   // (sorted: the same song, the same scene)
        for (const std::string& m : mixSends_) if (m.compare(0, tid.size() + 1, tid + ":") == 0) mix.push_back(m.substr(tid.size() + 1));
        std::sort(mix.begin(), mix.end());
        for (const std::string& r : mix) if (seen.insert(r).second) o.push_back(r);
        return o;
    }
    // the room as both of the Stage's devices take it (numbers, so every one of them changes while it plays)
    ObjBuilder stageRoom(ObjBuilder o) const {
        const Value sp = S_.get("space");
        o.set(key("room"), Value::num(al::stage::roomIndex(std::string(sp.get("room").str()).c_str())));
        o.set(key("wall"), Value::num(al::stage::wallIndex(std::string(sp.get("wall").str()).c_str())));
        o.set(key("size"), Value::num(1));
        o.set(key("tail"), Value::num(sp.get("tail").isNum() ? std::max(50.0, std::min(200.0, sp.get("tail").num())) : 100));
        o.set(key("ramt"), Value::num(sp.get("amt").isNum() ? std::max(-24.0, std::min(12.0, sp.get("amt").num())) : 0));
        o.set(key("out"), Value::num(sp.get("out").str() == "headphones" ? 1 : 0));
        return o;
    }
    Value stageFx(const Value& t) const {
        const Value p = t.get("sp");
        auto num = [&](const char* k, double d) { const Value v = p.get(k); return Value::num(v.isNum() && !std::isnan(v.num()) ? v.num() : d); };
        ObjBuilder o;
        o.set(key("x"), num("x", kStageX)); o.set(key("y"), num("y", kStageY)); o.set(key("z"), num("z", kStageZ));
        o.set(key("w"), num("w", 1)); o.set(key("amt"), num("amt", 0));
        ObjBuilder f;
        f.set(key("type"), Value::str("stage")); f.set(key("id"), Value::str(kStageFx)); f.set(key("p"), stageRoom(std::move(o)).build());
        return f.build();
    }
    static Value frontFx(const Value& t) {
        ObjBuilder o, u;
        o.set(key("gain"), Value::num(ownGain(t))); o.set(key("width"), Value::num(100));
        u.set(key("type"), Value::str("util")); u.set(key("id"), Value::str(kFrontFx)); u.set(key("front"), Value::boolean(true)); u.set(key("p"), o.build());
        return u.build();
    }
    static Value ownFx(const Value& t) {
        const bool ph = truthy(t.get("phase"));
        ObjBuilder o;
        o.set(key("gain"), Value::num(gainFront(t) ? 0 : ownGain(t)));
        o.set(key("width"), Value::num(t.get("width").isNum() ? t.get("width").num() : 100));
        o.set(key("phl"), Value::boolean(ph)); o.set(key("phr"), Value::boolean(ph));
        const Value f = t.get("bmono").get("f");
        o.set(key("bmf"), Value::num(truthy(t.get("bmono").get("on")) ? (f.isNum() && f.num() > 0 ? f.num() : 120) : 0));
        ObjBuilder u;
        u.set(key("type"), Value::str("util")); u.set(key("id"), Value::str(kOwnFx)); u.set(key("p"), o.build());
        return u.build();
    }
    Value fxList(const Value& list, bool byp = false, const std::string& track = "") const {   // nbFx
        std::vector<Value> out;
        for (size_t i = 0; i < list.size(); i++) {
            Value f = list.at(i);
            if (!fxInScene(f, byp)) continue;
            ObjBuilder o;
            o.set(key("type"), f.get("type"));
            Value id = f.get("id"); if (!id.isNull()) o.set(key("id"), id);
            if (truthy(f.get("sx"))) { Value on = f.get("on"); o.set(key("gate"), Value::num(on.isBool() && !on.boolean() ? 0 : 1)); }
            Value p = f.get("p"); if (!p.isObj()) p = emptyObj();
            if (keyedNoteFx(f.get("type").str()) && p.get("scale").str() == "project") {   // the song's key (S.prKey, set in the note editor)
                Value k = S_.get("prKey"); const std::string sc(k.get("scale").str());
                p = objWith(p, key("scale"), Value::str(sc.empty() || sc == "none" || sc == "chromatic" ? "off" : sc));
                p = objWith(p, key("root"), Value::num(numOr0(k.get("root"))));
            }
            if (f.get("type").str() == "nharm") p = objWith(p, key("hcl"), Value::str(chordLane(p.get("kv").isNum() && p.get("kv").num() == 1)));   // Harmonize: the chord lane
            if (const std::string_view ty = f.get("type").str(); ty == "fila" || ty == "rmat" || ty == "latt") p = bodyKey(p, ty, true);   // Filament, Resonant Matter, Lattice: the song's key
            if (f.get("type").str() == "kstone") p = keystoneKey(p);   // Keystone: the notes its tail keeps, and when they change
            if (songNotesFx(f.get("type").str())) p = songNotes(p, track);   // the notes it may use, and when they change
            if (const auto ty = f.get("type").str(); ty == "ncan" || ty == "nans") p = objWith(p, key("cn"), canonNotes(p.get("from").str() == "track" ? idText(p.get("srcM")) : track));   // the melody it reads
            if (const std::string_view ty = f.get("type").str(); (ty == "tide" && p.get("src").str() != "even") || (ty == "ntide" && p.get("src").str() != "held" && p.get("src").str() != "off")) p = keystoneKey(objWith(p, key("kv"), Value::num(1)));   // Tide and Tide Notes: the notes their bands and their melody sit on, from the same three places
            if (f.get("type").str() == "sing") p = singKey(p, track);   // Sing: the key it stays in, the chords it harmonises with
            if (f.get("type").str() == "ftvs" && p.get("trig").str() == "note") {   // Volume Shaper: the notes that start its curve (p.tb)
                const auto it = byId_.find(idText(p.get("src"))); const std::string nf = idText(p.get("nf"));
                std::vector<Value> tb;
                if (it != byId_.end()) for (double b : noteStarts(it->second, nf.empty() ? -1 : std::atoi(nf.c_str()))) tb.push_back(Value::num(b));
                p = objWith(p, key("tb"), makeArr(std::move(tb)));
            }
            if (f.get("type").str() == "ftvs" && idText(p.get("bnd")) == "2") {   // two bands are low and high: the engine reads the first two marks
                const std::string b = idText(p.get("bs"));
                auto on = [&](size_t i) { return i < b.size() && b[i] == '1'; };
                p = objWith(p, key("bs"), Value::str(b.empty() ? "10" : std::string(on(0) ? "1" : "0") + (on(1) || on(2) ? "1" : "0")));
            }
            // the name a Pro EQ's live spectrum and a measuring device's readings come under (eqs_spec.h, dev_tap.h)
            if (const std::string_view ty = f.get("type").str(); id.isStr() && (ty == "eq" || ty == "loud" || ty == "spec" || ty == "tuner" || ty == "measure")) p = objWith(p, key("_nbid"), id);
            // the Quality switch (task SE1): "High quality everywhere" writes the effect's "q" ('clean' or 'classic', rest_a.cpp);
            // the devices read it as p._sq (Drive, Saturate, Auto Filter, Space, Tape Delay, Comb, Clouds). A saved p._sq wins.
            { Value q = f.get("q"); if (q.isStr() && !q.str().empty() && p.get("_sq").isNull()) p = objWith(p, key("_sq"), q); }
            o.set(key("p"), p);
            out.push_back(o.build());
        }
        return makeArr(std::move(out));
    }
    // ---- Keystone ('kstone', engine/core/dev_kstone.h) keeps the notes of a key in its tail. The engine does not know the song:
    // it reads the notes as p.kp, 12 bits (bit i = pitch class i sounds), and for the sources "chords" and "track" as p.tl, a
    // flat list [beat, bits, beat, bits, ...] in song beats (bits 0 = nothing sounds there: the engine then holds the last
    // chord or falls back to kp). The web app worked both out on the page (kstDerive); here the scene does, on every load.
    static int chordBits(const std::string& q, int root) {   // a chord of the lane: every kind the lane can hold (pr::chordQualities)
        static const struct { const char* q; int iv[5]; } Q[] = {
            {"maj", {0, 4, 7, -1, -1}}, {"min", {0, 3, 7, -1, -1}}, {"dim", {0, 3, 6, -1, -1}}, {"aug", {0, 4, 8, -1, -1}}, {"sus2", {0, 2, 7, -1, -1}},
            {"sus4", {0, 5, 7, -1, -1}}, {"maj7", {0, 4, 7, 11, -1}}, {"min7", {0, 3, 7, 10, -1}}, {"dom7", {0, 4, 7, 10, -1}}, {"m7b5", {0, 3, 6, 10, -1}},
            {"6", {0, 4, 7, 9, -1}}, {"m6", {0, 3, 7, 9, -1}}, {"9", {0, 4, 7, 10, 14}}, {"add9", {0, 4, 7, 14, -1}}, {"7sus4", {0, 5, 7, 10, -1}},
            {"dim7", {0, 3, 6, 9, -1}}, {"madd9", {0, 3, 7, 14, -1}}, {"maj9", {0, 4, 7, 11, 14}}, {"m9", {0, 3, 7, 10, 14}}, {"5", {0, 7, -1, -1, -1}},
            {"69", {0, 4, 7, 9, 14}}, {"mmaj7", {0, 3, 7, 11, -1}}, {"7b9", {0, 4, 7, 10, 13}}, {"7#9", {0, 4, 7, 10, 15}}, {"7#5", {0, 4, 8, 10, -1}},
            {"9sus4", {0, 5, 7, 10, 14}}, {"13", {0, 4, 10, 14, 21}}, {"m11", {0, 3, 10, 14, 17}}, {"maj7#11", {0, 4, 7, 11, 18}},
            {"7", {0, 4, 7, 10, -1}}, {"m7", {0, 3, 7, 10, -1}}, {"m", {0, 3, 7, -1, -1}}};
        const int* iv = Q[0].iv;
        for (auto& x : Q) if (q == x.q) iv = x.iv;
        int m = 0;
        for (int k = 0; k < 5; k++) if (iv[k] >= 0) m |= 1 << ((((root + iv[k]) % 12) + 12) % 12);
        return m;
    }
    int songKeyBits() const {   // the song's key (S.prKey, set in the note editor); every note while the song has none
        Value K = S_.get("prKey");
        const int m = K.isObj() ? scaleBits(K.get("scale").str()) : 0;
        return m ? rot12(m, (int)numOr0(K.get("root"))) : 4095;
    }
    struct KeyLine {   // [beat, bits] steps: a step at the same beat replaces the one before, a step that changes nothing is left out
        std::vector<std::pair<double, int>> v;
        void push(double b, int m) {
            if (v.size() >= 1024) return;   // the engine reads at most 1024 steps
            if (!v.empty() && std::fabs(v.back().first - b) < 1e-9) { v.back().second = m; if (v.size() >= 2 && v[v.size() - 2].second == m) v.pop_back(); return; }
            if (!v.empty() && v.back().second == m) return;
            v.push_back({std::round(b * 1e6) / 1e6, m});
        }
        Value value() const { std::vector<Value> o; o.reserve(v.size() * 2); for (auto& e : v) { o.push_back(Value::num(e.first)); o.push_back(Value::num(e.second)); } return makeArr(std::move(o)); }
    };
    Value keystoneChords() const {   // the chord lane; a gap between two chords is a step to 0
        struct C { double b, l; int m; };
        std::vector<C> L; Value A = S_.get("chords");
        for (size_t i = 0; i < A.size(); i++) { Value c = A.at(i); L.push_back({numOr0(c.get("b")), c.get("l").isNull() ? 4 : numOr0(c.get("l")), chordBits(std::string(c.get("q").str()), (int)numOr0(c.get("r")))}); }
        std::stable_sort(L.begin(), L.end(), [](const C& a, const C& b) { return a.b < b.b; });
        KeyLine k;
        for (size_t i = 0; i < L.size(); i++) {
            k.push(L[i].b, L[i].m);
            const double e = L[i].b + L[i].l;
            if (i + 1 >= L.size() || L[i + 1].b > e + 1e-9) k.push(e, 0);
        }
        return k.value();
    }
    Value keystoneTrack(const std::string& tid) const {   // the notes that sound on a track, placed as the engine plays its clips (scene_load.h)
        KeyLine k;
        auto it = byId_.find(tid);
        if (tid.empty() || it == byId_.end()) return k.value();
        struct E { double b; int d, pc; };
        std::vector<E> ev; Value cl = it->second.get("clips");
        for (size_t c = 0; c < cl.size(); c++) {
            Value C = cl.at(c);
            if (!truthy(C.get("notes")) || truthy(C.get("mute"))) continue;
            const double cs = numOr0(C.get("start")), len = C.get("len").isNull() ? 1e9 : numOr0(C.get("len")), off = numOr0(C.get("off"));
            Value N = C.get("notes");
            for (size_t n = 0; n < N.size(); n++) {
                Value nt = N.at(n);
                if (nt.get("m").isBool() && nt.get("m").boolean()) continue;
                const double ns = numOr0(nt.get("s")), nl = std::max(1e-3, nt.get("l").isNull() ? 0.25 : numOr0(nt.get("l")));
                if (ns < off || ns >= off + len) continue;
                const double on = std::round((cs + ns - off) * 1e6) / 1e6, end = std::round(std::min(cs + ns - off + nl, cs + len) * 1e6) / 1e6;
                const int pc = ((((int)(nt.get("p").isNull() ? 60 : numOr0(nt.get("p")))) % 12) + 12) % 12;
                ev.push_back({on, 1, pc}); ev.push_back({std::max(end, on), -1, pc});
            }
        }
        std::stable_sort(ev.begin(), ev.end(), [](const E& a, const E& b) { return a.b != b.b ? a.b < b.b : a.d < b.d; });
        int cnt[12] = {0};
        for (size_t i = 0; i < ev.size();) {
            const double b = ev[i].b;
            while (i < ev.size() && ev[i].b == b) { cnt[ev[i].pc] += ev[i].d; i++; }
            int m = 0;
            for (int j = 0; j < 12; j++) if (cnt[j] > 0) m |= 1 << j;
            k.push(b, m);
        }
        return k.value();
    }
    // The chords the other tracks play, for a song without a chord lane, as [beat, bits, ...]: for every two beats the triad that
    // holds most of what sounds there. Long, low and key-bound notes count more; a chord stays while the next is no clear winner.
    // Drums, muted tracks and the device's own track are left out; where nobody plays, a gap
    Value heardChords(int kp, const std::string& self) const {
        constexpr double kWin = 2; constexpr size_t kMost = 2048;
        struct W { double pc[12] = {}; int low = 999; };
        std::vector<W> w; Value T = S_.get("tracks");
        for (size_t i = 0; i < T.size(); i++) {
            const Value t = T.at(i); const std::string_view inst = t.get("inst").get("preset").str();
            if (idText(t.get("id")) == self || truthy(t.get("mute")) || inst.empty()) continue;
            if (inst == "drums" || inst == "kick" || inst == "perc" || inst == "zsnare" || inst == "zclap" || inst == "zhat" || inst == "ztom" || inst == "vxkit" || inst == "sfx") continue;
            const Value cl = t.get("clips");
            for (size_t c = 0; c < cl.size(); c++) {
                const Value C = cl.at(c), N = C.get("notes"); if (!truthy(N) || truthy(C.get("mute"))) continue;
                const double cs = numOr0(C.get("start")), off = numOr0(C.get("off")), len = C.get("len").isNull() ? 1e9 : numOr0(C.get("len"));
                for (size_t n = 0; n < N.size(); n++) {
                    const Value x = N.at(n); const double s = numOr0(x.get("s")); if (truthy(x.get("m")) || s < off || s >= off + len) continue;
                    const int q = x.get("p").isNull() ? 60 : (int)numOr0(x.get("p")); const double a = std::max(0.0, cs + s - off), z = std::min(cs + s - off + std::max(.1, x.get("l").isNull() ? .25 : numOr0(x.get("l"))), cs + len);
                    for (size_t k = (size_t)(a / kWin); k < kMost && k * kWin < z; k++) {
                        if (w.size() <= k) w.resize(k + 1);
                        const double in = std::min(z, (k + 1) * kWin) - std::max(a, k * kWin); if (in <= 0) continue;
                        w[k].pc[((q % 12) + 12) % 12] += in; if (in > .2) w[k].low = std::min(w[k].low, q);
                    }
                }
            }
        }
        KeyLine line; int before = 0;
        for (size_t k = 0; k < w.size(); k++) {
            double all = 0; for (double v : w[k].pc) all += v;
            int best = 0; double top = -1e9, stay = -1e9;
            if (all > .2) for (int r = 0; r < 12; r++) for (int kind = 0; kind < 3; kind++) {
                const int m = 1 << r | 1 << ((r + (kind ? 3 : 4)) % 12) | 1 << ((r + (kind == 2 ? 6 : 7)) % 12); double s = kind == 2 ? -.15 * all : 0;
                for (int q = 0; q < 12; q++) s += m >> q & 1 ? std::min(w[k].pc[q], .5 * all) : -.6 * w[k].pc[q];
                if (w[k].low < 999 && w[k].low % 12 == r) s += .25 * all;
                for (int q = 0; q < 12; q++) if ((m >> q & 1) && !(kp >> q & 1)) s -= .2 * all;
                if (m == before) stay = s; if (s > top) { top = s; best = m; }
            }
            if (best && before && stay >= top - .08 * all) best = before;
            line.push(k * kWin, best); before = best;
        }
        if (before) line.push((double)w.size() * kWin, 0);
        return line.value();
    }
    // The Canon's melody (engine/core/dev_canon.h): the notes of a track's clips as phrases, and where each is played. Clips
    // with the same notes share a phrase; the same clip again right behind itself makes one long piece.
    Value canonNotes(const std::string& tid) const {
        std::vector<Value> ph, sg;
        auto it = byId_.find(tid);
        if (it != byId_.end()) {
            struct G { double b, l; size_t f; };
            std::vector<G> gs;
            std::unordered_map<std::string, size_t> seen;
            size_t notes = 0;
            Value cl = it->second.get("clips");
            for (size_t c = 0; c < cl.size(); c++) {
                Value C = cl.at(c);
                if (!truthy(C.get("notes")) || truthy(C.get("mute"))) continue;
                const double cs = numOr0(C.get("start")), off = numOr0(C.get("off"));
                Value N = chanceNotes(idText(C.get("id")), C.get("notes"), (int32_t)numOr0(S_.get("chSeed")), 0);
                double len = C.get("len").isNull() ? 0 : numOr0(C.get("len"));
                if (len <= 0) for (size_t n = 0; n < N.size(); n++) len = std::max(len, std::ceil((numOr0(N.at(n).get("s")) + numOr0(N.at(n).get("l"))) / 4) * 4 - off);
                if (len <= 0) continue;
                auto r = [](double x) { return std::round(x * 1e6) / 1e6; };
                std::vector<double> v{r(len)};
                for (size_t n = 0; n < N.size(); n++) {
                    Value nt = N.at(n);
                    if (nt.get("m").isBool() && nt.get("m").boolean()) continue;
                    const double ns = numOr0(nt.get("s")), nl = std::max(1e-3, nt.get("l").isNull() ? 0.25 : numOr0(nt.get("l")));
                    if (ns < off || ns >= off + len) continue;
                    v.insert(v.end(), {r(ns - off), r(std::min(nl, off + len - ns)), nt.get("p").isNull() ? 60 : numOr0(nt.get("p")), nt.get("v").isNull() ? 0.8 : numOr0(nt.get("v"))});
                }
                std::string id(reinterpret_cast<const char*>(v.data()), v.size() * sizeof(double));
                auto f = seen.find(id);
                if (f == seen.end()) {
                    if (ph.size() >= 512 || notes + v.size() / 4 > 4096) continue;   // the engine keeps no more
                    notes += v.size() / 4;
                    std::vector<Value> o;
                    o.reserve(v.size());
                    for (double x : v) o.push_back(Value::num(x));
                    f = seen.emplace(std::move(id), ph.size()).first;
                    ph.push_back(makeArr(std::move(o)));
                }
                gs.push_back({cs, len, f->second});
            }
            std::stable_sort(gs.begin(), gs.end(), [](const G& a, const G& b) { return a.b < b.b; });
            std::vector<G> out;
            for (auto& g : gs) {
                if (!out.empty() && out.back().f == g.f && std::fabs(out.back().b + out.back().l - g.b) < 1e-6) out.back().l += g.l;
                else if (out.size() < 1024) out.push_back(g);
            }
            for (auto& g : out) { sg.push_back(Value::num(g.b)); sg.push_back(Value::num(g.l)); sg.push_back(Value::num((double)g.f)); }
        }
        ObjBuilder o;
        o.set(key("ph"), makeArr(std::move(ph)));
        o.set(key("sg"), makeArr(std::move(sg)));
        return o.build();
    }
    // "kv": 1 marks a Keystone saved since the key reaches it. One from before (no kv) kept the notes of C major whatever its
    // panel said (the engine's value without kp): it stays so, a saved song sounds as it did; the app shows it as C major.
    Value keystoneKey(Value p) const {
        if (!(p.get("kv").isNum() && p.get("kv").num() == 1)) return p;
        const std::string src(p.get("src").str());
        int kp = songKeyBits();
        if (src == "scale") { const int m = scaleBits(p.get("scale").str()); kp = rot12(m ? m : 0x5AD, (int)numOr0(p.get("root"))); }
        p = objWith(p, key("kp"), Value::num(kp));
        if (src == "chords") p = objWith(p, key("tl"), keystoneChords());
        else if (src == "track") p = objWith(p, key("tl"), keystoneTrack(idText(p.get("srcT"))));
        return p;
    }
    // the same for every device in songNotesFx
    Value songNotes(Value p, const std::string& self = {}) const {
        const std::string src(p.get("src").str());
        const Value K = S_.get("prKey");
        int kp = songKeyBits(), kr = kp == 4095 ? -1 : (((int)numOr0(K.get("root"))) % 12 + 12) % 12;
        if (src == "off") { kp = 4095; kr = -1; }
        if (src == "scale") { const int m = scaleBits(p.get("scale").str()); kr = (((int)numOr0(p.get("root"))) % 12 + 12) % 12; kp = rot12(m ? m : 0x5AD, kr); }
        p = objWith(objWith(p, key("kp"), Value::num(kp)), key("kr"), Value::num(kr));
        if (src == "chords") return objWith(p, key("tl"), keystoneChords());
        if (src == "track") return objWith(p, key("tl"), keystoneTrack(idText(p.get("srcT"))));
        if (src == "fit" || src == "bass") return objWith(p, key("tl"), ledByChords(kp, self, src == "bass"));
        return p;
    }
    // the root of the chord with the notes m: what the chord lane says there, else the note with a fifth (or a flat one) above it
    int chordRoot(double beat, int m) const {
        const Value A = S_.get("chords"); int r = -1;
        for (size_t i = 0; i < A.size(); i++) { const Value c = A.at(i); const double b = numOr0(c.get("b")); if (std::fabs(b - beat) < 1e-6) r = (((int)numOr0(c.get("r"))) % 12 + 12) % 12; }
        for (int fifth : {7, 6}) for (int q = 0; r < 0 && q < 12; q++) if ((m >> q & 1) && (m >> ((q + fifth) % 12) & 1) && (m >> ((q + 3) % 12) & 1 || m >> ((q + 4) % 12) & 1)) r = q;
        for (int q = 0; r < 0 && q < 12; q++) if (m >> q & 1) r = q;
        return r;
    }
    // the key led by the chord lane: at each chord the key without the notes a semitone above one of its notes, and in the bits
    // 12 to 23 the chord (engine/core/song_notes.h). A song without a key: the chord and the notes a whole tone above its own.
    // An empty chord lane: the chords that the other tracks play. bass: the bits 24 to 27 say the chord's root + 1
    Value ledByChords(int kp, const std::string& self, bool bass) const {
        const Value L = truthy(S_.get("chords")) && S_.get("chords").size() ? keystoneChords() : heardChords(kp, self); std::vector<Value> o; o.reserve(L.size());
        for (size_t i = 0; i + 1 < L.size(); i += 2) {
            const int m = (int)L.at(i + 1).num(), rubs = rot12(m, 1) & ~m, fit = m | ((kp == 4095 ? rot12(m, 2) : kp) & ~rubs);
            o.push_back(L.at(i)); o.push_back(Value::num(m ? fit | m << 12 | (bass ? (chordRoot(numOr0(L.at(i)), m) + 1) << 24 : 0) : 0));
        }
        return makeArr(std::move(o));
    }
    // the chord lane (S.chords [{b,l,r,q}]) as the engine's note devices read it: "beat,length,mask;..." in song beats, bit i
    // of mask = pitch class i sounds in the chord (midi::Harmonize::readLane)
    // every: with every kind of chord the lane can hold. A Harmonize from before 1.852 (no "kv": 1) knew nine and played the
    // others as major (a half-diminished one too); a saved song keeps that sound
    std::string chordLane(bool every = false) const {
        static const struct { const char* q; int iv[4]; } Q[] = {{"maj", {0, 4, 7, -1}}, {"min", {0, 3, 7, -1}}, {"dim", {0, 3, 6, -1}}, {"aug", {0, 4, 8, -1}},
            {"sus2", {0, 2, 7, -1}}, {"sus4", {0, 5, 7, -1}}, {"maj7", {0, 4, 7, 11}}, {"min7", {0, 3, 7, 10}}, {"dom7", {0, 4, 7, 10}}};
        std::string out; Value A = S_.get("chords");
        for (size_t i = 0; i < A.size() && i < 256; i++) {
            Value c = A.at(i); const std::string q(c.get("q").str()); const int* iv = Q[0].iv;
            for (auto& x : Q) if (q == x.q) iv = x.iv;
            const int r = ((((int)numOr0(c.get("r"))) % 12) + 12) % 12; int m = 0;
            for (int k = 0; k < 4; k++) if (iv[k] >= 0) m |= 1 << ((r + iv[k]) % 12);
            if (every) m = chordBits(q, r);
            const double l = c.get("l").isNull() ? 4 : numOr0(c.get("l"));
            char b[64]; std::snprintf(b, sizeof b, "%s%.6g,%.6g,%d", out.empty() ? "" : ";", numOr0(c.get("b")), l, m);
            out += b;
        }
        return out;
    }
    // ---- Sing ('sing', midi::Sing in engine/core/dev_midi.h) plays the track's instrument with a voice. What it cannot know by
    // itself: the song's key as "km" (12 bits from the root, 0 = the song has none) and "kr" (the root) for "Stay in key" and the
    // harmony, the chord lane as "hcl", "hc" for the chord while the song stands, and "tn", the name it answers the microphone under.
    Value singKey(Value p, const std::string& track) const {
        const Value K = S_.get("prKey"); const int m = K.isObj() ? scaleBits(K.get("scale").str()) : 0;
        p = objWith(p, key("km"), Value::num(m));
        p = objWith(p, key("kr"), Value::num(m ? (((int)numOr0(K.get("root")) % 12) + 12) % 12 : 0));
        if (p.get("harm").str() == "chord") {
            const Value first = S_.get("chords").at(0);
            p = objWith(p, key("hcl"), Value::str(chordLane(true)));
            p = objWith(p, key("hc"), Value::num(first.isObj() ? chordBits(std::string(first.get("q").str()), (int)numOr0(first.get("r"))) : 0));
        }
        return track.empty() ? p : objWith(p, key("tn"), Value::str(track));
    }
    Value instOf(const Value& I) const {
        const Value o = instOwn(I);
        return truthy(I.get("gkey")) && !songNotesFx(I.get("preset").str()) ? songNotes(o) : o;   // its Glide lands on the song's notes (inst::KeyGlide)
    }
    Value instOwn(const Value& I) const {   // niSmpInst without the user's own sample file
        std::string preset(I.get("preset").str());
        if (preset == "grid") return gridInst(I);
        if (preset == "etrum") return etrumInst(I);
        if (preset == "wtab" || preset == "venom") return wtuInst(songNotes(I), preset);
        if (preset == "vxsyn") return singInst(I);
        if (preset == "fila" || preset == "rmat" || preset == "latt") return bodyKey(I, preset, false);
        if (songNotesFx(preset)) return songNotes(I);
        return I;
    }
    // Filament, Resonant Matter and Lattice, as effects and as instruments in Mode Effect: "Pitch from: Song key" rings at the key's
    // note in the octave of Note. The engines read knote (a name or a number); Filament's sympathetic strings in the song's key read
    // "kroot" (0 = C) and "kmin" (1: a minor third). "kv": 1 marks a device since the key reaches it; one from before stayed at its
    // Note (and its strings at a major chord on the played note), and still does. A Resonant Matter from before let the sound of its
    // track through as an effect: it does that at Mix 0 with the dry sound in stereo ("sd").
    Value bodyKey(Value p, std::string_view type, bool fx) const {
        if (!(p.get("kv").isNum() && p.get("kv").num() == 1)) return fx && type == "rmat" ? objWith(objWith(p, key("mix"), Value::num(0)), key("sd"), Value::num(1)) : p;
        Value K = S_.get("prKey");
        const int bits = K.isObj() ? scaleBits(K.get("scale").str()) : 0;
        const bool strings = type == "fila" && p.get("syset").str() == "Song key";
        if (!bits) return strings ? objWith(p, key("kroot"), Value::num(-1)) : p;   // a song without a key: Note, the played note
        const int root = (((int)numOr0(K.get("root"))) % 12 + 12) % 12;
        if (p.get("ksrc").str() == "Song key") {
            static const char* const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
            const Value n = p.get("knote");
            if (n.isNum()) p = objWith(p, key("knote"), Value::num(std::floor(n.num() / 12) * 12 + root));
            else {
                const std::string s(n.str()); const size_t at = s.find_first_of("-0123456789");
                p = objWith(p, key("knote"), Value::str(N[root] + (at == std::string::npos ? std::string("3") : s.substr(at))));
            }
        }
        if (strings) {
            const bool minor = (bits & 0x18) == 0x08;   // a minor third and no major one
            p = objWith(objWith(p, key("kroot"), Value::num(root)), key("kmin"), Value::num(minor ? 1 : 0));
        }
        return p;
    }
    Value singInst(const Value& I) const {   // the Sing Synth's key: "kr" the root (-1 = any note), "ks" the scale; the song's own key when it says "project"
        const std::string k(I.get("key").str()); std::string sc(I.get("scale").str()); double root = -1;
        if (k.empty() || k == "project") {
            Value K = S_.get("prKey"); const std::string p(K.get("scale").str());
            if (K.isObj() && p != "none" && p != "chromatic") root = numOr0(K.get("root"));
            sc = p == "major" ? "major" : p == "dorian" ? "dorian" : p.rfind("harmonic", 0) == 0 ? "harm" : p == "minor pentatonic" ? "penta" : "minor";
        } else if (k != "free") root = numOr0(Value::str(k));
        return objWith(objWith(I, key("kr"), Value::num(root)), key("ks"), Value::str(sc.empty() ? "minor" : sc));
    }
    Value wtuInst(const Value& I, const std::string& preset) const {
        Value W = S_.get("wtu"), C = S_.get("casts");
        auto byNumber = [](const Value& L, double k) -> Value { for (size_t i = 0; i < L.size(); i++) if (L.at(i).get("k").isNum() && L.at(i).get("k").num() == k) return L.at(i); return Value(); };
        auto find = [&](double k) { return byNumber(W, k); };
        Value o = I;
        if (preset == "venom")   // the casts its two oscillators play: S.casts, or under 0 one that comes with the app (native/app/devices/cast.h)
            for (int c = 0; c < 2; c++) {
                const double k = numOr0(I.get(c ? "bcn" : "acn"));
                if (Value R = k > 0 ? byNumber(C, k) : k < 0 && appCast ? appCast((long long)k) : Value(); !R.isNull()) o = objWith(o, key(c ? "_castb" : "_casta"), R);
            }
        if (!W.isArr() || !W.size()) return o;
        if (preset == "wtab") {
            std::string w = I.get("wt").isNum() ? idText(I.get("wt")) : std::string(I.get("wt").str());
            if (!w.empty() && w[0] == 'u') { Value R = find(numOr0(Value::str(w.substr(1)))); if (!R.isNull()) o = objWith(o, key("_wtu"), R); }
        } else {
            int a = (int)numOr0(I.get("aw")), b = (int)numOr0(I.get("bw"));
            if (a >= 16) { Value R = find(a - 16); if (!R.isNull()) o = objWith(o, key("_wtua"), R); }
            if (b >= 16) { Value R = find(b - 16); if (!R.isNull()) o = objWith(o, key("_wtub"), R); }
        }
        return o;
    }
    // Electrum: the instruments in its two places, each as it would be on a track of its own; its numbers go flat, "a.cut", so that a
    // dial in a place reaches the engine while the song plays (native/instruments/etrum.cpp)
    Value etrumInst(const Value& I) const {
        Value o = I;
        for (const char* k : {"a", "b"}) {
            if (!I.get(k).isObj() || I.get(k).get("preset").str() == "etrum") continue;
            const Value J = instOf(I.get(k)); ObjBuilder rest;
            for (uint32_t i = 0; J.isObj() && i < J.obj()->size(); i++) {
                const Value v = J.obj()->valAt(i);
                if (v.isNum()) o = objWith(o, key(std::string(k) + "." + keyText(J.obj()->keyAt(i))), v); else rest.set(J.obj()->keyAt(i), v);
            }
            o = objWith(o, key(k), rest.build());
        }
        return o;
    }
    Value gridInst(const Value& I) const {
        Value G = I.get("g"); Value M = G.get("mods");
        if (!M.isArr()) return I;
        Value o = I; std::vector<Value> mods;
        for (size_t i = 0; i < M.size(); i++) {
            Value m = M.at(i); ObjBuilder p; Value mp = m.get("p");
            if (mp.isObj()) for (uint32_t k = 0; k < mp.obj()->size(); k++) {
                Value v = mp.obj()->valAt(k); const std::string& kn = keyText(mp.obj()->keyAt(k));
                if (v.isNum()) o = objWith(o, key("g" + std::to_string(i) + "_" + kn), v); else p.set(mp.obj()->keyAt(k), v);
            }
            ObjBuilder mb; mb.set(key("id"), m.get("id")); mb.set(key("type"), m.get("type")); mb.set(key("p"), p.build());
            mods.push_back(mb.build());
        }
        std::vector<Value> cables; Value C = G.get("cables");
        for (size_t i = 0; i < C.size(); i++) {
            Value c = C.at(i); ObjBuilder cb;
            for (const char* k : {"a", "ao", "b", "bi"}) cb.set(key(k), c.get(k));
            cables.push_back(cb.build());
        }
        for (size_t i = 0; i < M.size(); i++) for (const char* k : {"swarm", "arcade", "rain", "chord"}) if (M.at(i).get("type").str() == k) o = objWith(o, key("kp"), Value::num(songKeyBits()));   // sounds that stand on notes of the key
        ObjBuilder g; g.set(key("mods"), makeArr(std::move(mods))); g.set(key("cables"), makeArr(std::move(cables)));
        return objWith(o, key("g"), g.build());
    }
    double vcaGain(const Value& t) const {   // the page's ftF27G: a VCA's level multiplies its members' faders
        Value id = t.get("vca"), V = S_.get("vca");
        if (!truthy(id) || !V.isArr()) return 1;
        for (size_t i = 0; i < V.size(); i++) {
            Value v = V.at(i);
            if (idText(v.get("id")) != idText(id)) continue;
            double db = numOr0(v.get("db"));
            return truthy(v.get("mute")) || db <= -60 ? 0 : std::pow(10, db / 20);
        }
        return 1;
    }
    double masterGain() const {
        double m = numOr0(S_.get("master"));
        Value hg = S_.get("hg");   // NUI8: the headroom guard's turn-down (S.hg.g, dB <= 0) while it is on
        if (hg.isObj() && truthy(hg.get("on"))) m += std::min(0.0, numOr0(hg.get("g")));
        if (m <= -60) return 0;
        return (opt_.bitPerfect ? 1 : std::pow(10, opt_.headroomDb / 20)) * std::pow(10, m / 20);
    }

    Value S_;
    Options opt_;
    std::unordered_map<std::string, Value> byId_;
};

inline Value build(const Value& song, Options o = {}) { return Builder(song, o).build(); }

}} // namespace fm::scene
