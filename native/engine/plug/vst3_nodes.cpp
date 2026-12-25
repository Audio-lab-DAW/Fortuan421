// VST3, CLAP and Audio Unit plug-ins as engine nodes (task NB, N4). Built into alengine only when the VST 3 SDK is there (AL_WITH_VST3).
// A plug-in instrument is an inst::Instrument (notes at their exact frames: Instrument::process splits the block at each
// note, so every note reaches the plug-in at offset 0 of a span); a plug-in effect is a Processor that is not a worklet
// (no silence rule, no tiny-value guard, its own float state). Both report the plug-in's latency, which the bus graph's
// delay compensation already reads (inst->latency(), maxAddedLatency()).
// The instances live in a cache keyed by the page's key, so loading the project again keeps them (see plug_hooks.h).
#include "vst3_nodes.h"
#include "plug_hooks.h"
#include "plug_ui.h"
#include "plug_snap.h"
#include "ara_link.h"   // task ARA stage 2
#include "../../common/json.h"
#include "../../host/plugin_api.h"
#include "../../host/live_tools.h"   // task VRC: EventKind
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <map>
#include <mutex>
#include <set>
#include <thread>

namespace al {
std::atomic<int> vst3Busy{0};            // task NB, item 6: a state read or write, or a window opening, is under way (the slow-block log)
namespace { struct BusyMark { BusyMark() { vst3Busy++; } ~BusyMark() { vst3Busy--; } }; }
namespace {

std::string b64enc(const std::vector<uint8_t>& d) {
    static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o; o.reserve((d.size() + 2) / 3 * 4);
    for (size_t i = 0; i < d.size(); i += 3) {
        uint32_t v = (uint32_t)d[i] << 16 | (i + 1 < d.size() ? (uint32_t)d[i + 1] << 8 : 0) | (i + 2 < d.size() ? d[i + 2] : 0);
        o += T[v >> 18 & 63]; o += T[v >> 12 & 63]; o += i + 1 < d.size() ? T[v >> 6 & 63] : '='; o += i + 2 < d.size() ? T[v & 63] : '=';
    }
    return o;
}
bool b64dec(const std::string& s, std::vector<uint8_t>& out) {
    out.clear(); uint32_t v = 0; int bits = 0;
    for (char c : s) {
        int x;
        if (c >= 'A' && c <= 'Z') x = c - 'A'; else if (c >= 'a' && c <= 'z') x = c - 'a' + 26; else if (c >= '0' && c <= '9') x = c - '0' + 52;
        else if (c == '+' || c == '-') x = 62; else if (c == '/' || c == '_') x = 63; else if (c == '=' || c == '\n' || c == '\r' || c == ' ') continue; else return false;
        v = v << 6 | (uint32_t)x; bits += 6;
        if (bits >= 8) { bits -= 8; out.push_back((uint8_t)(v >> bits & 255)); }
    }
    return true;
}

struct Entry {
    std::shared_ptr<PluginInstance> p;
    std::string path, uid, stateApplied, preset;   // preset: the one its device in the song came with ("prs", plugin_api.h presetRefs)
    double sr = 0;
    bool instrument = false, used = false;
    bool ahead = false;   // made for the next song of a set, which is loaded beside the one that plays (vst3Ahead)
    // task NB, item 6 (the user's report: one 30 ms block, Phase Plant): the 5 s read-back asks the plug-in for its state
    // only when it changed (an edit, a gesture or a restart since the last read), its window is open, or a minute passed;
    // a plug-in serialising a large state can hold its own audio lock meanwhile
    long long stamp = -1; std::chrono::steady_clock::time_point readAt{};
    int serial = 0;   // task NB RL1: this instance's number (a new one each time a plug-in is made), so the page can tell instances apart
    // task ARA stage 2: the page asked for ARA ("ara":true in the spec); link: the plug-in's ARA document when it bound (it
    // keeps the plug-in alive, so it is let go first, on the main thread)
    bool araWanted = false; std::shared_ptr<AraLink> link; std::string araWhy;
    // Fortuan Native ("open" in the spec, the number of the opened song): the song's state goes into the plug-in once per opened
    // song; after that the plug-in itself knows best, a scene never sets it back. touched: something changed since the last read
    double open = 0; std::shared_ptr<std::atomic<bool>> touched = std::make_shared<std::atomic<bool>>(false);
    // when it was made or got the song's settings (ms, steady clock): what it reports by itself soon after is still its loading
    std::shared_ptr<std::atomic<long long>> setAt = std::make_shared<std::atomic<long long>>(0);
    int vrcRestarts = -1;   // task VRC: restarts seen by the last plugvals (a restart = every value again)
};
int gSerial = 0;
thread_local bool tAhead = false, tClash = false;
long long steadyMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
const long long kSettleMs = 30000;   // a big sample library goes on loading that long
std::mutex vrcOutM; std::function<void(const std::string&)> vrcOut;   // task VRC: where plug-in events go (the engine's writer)
// task VPW (Ilja, 17 Dec 2026): a plug-in window the engine closes itself (its instance was let go: swapped while browsing,
// removed) tells the page, so the page's frame for it goes too (it stayed as a black box with the old name)
void vpwSayClosed(const std::string& key) {
    std::function<void(const std::string&)> out; { std::lock_guard<std::mutex> g(vrcOutM); out = vrcOut; }
    if (out) out("{\"ev\":\"editor\",\"key\":" + jstr(key) + ",\"open\":false}");
}
std::mutex gM;
std::map<std::string, Entry> gCache;
void sayHand(const std::string& key) {
    std::function<void(const std::string&)> out; { std::lock_guard<std::mutex> g(vrcOutM); out = vrcOut; }
    if (out) out("{\"ev\":\"editor\",\"key\":" + jstr(key) + ",\"hand\":true}");
}
std::vector<std::string> gLog;

const int kMaxBlockPlug = 4096;

std::shared_ptr<PluginInstance> obtain(const JValue& spec, double sr, bool instrument, std::string& err, std::shared_ptr<AraLink>* linkOut = nullptr) {
    const std::string path = spec["path"].str(), uid = spec["uid"].str();
    if (path.empty()) { err = "the plug-in has no path"; return nullptr; }
    std::string key = spec["key"].str(); if (key.empty()) key = path + "|" + uid + (instrument ? "|i" : "|e");
    const std::string st = spec["state"].str();
    const bool wantAra = !instrument && spec["ara"].t == JValue::Bool && spec["ara"].b;   // task ARA stage 2
    std::lock_guard<std::mutex> g(gM);
    auto it = gCache.find(key);
    const double open = spec["open"].num(0);
    if (tAhead && it != gCache.end() && !it->second.ahead) { tClash = true; err = "the song that plays uses the same plug-in"; return nullptr; }   // (a copy of the song: its plug-ins have the same names)
    std::vector<uint8_t> carry;   // the settings of an instance that has to be made again (another sample rate), or of the one this is a copy of
    if (it != gCache.end() && (it->second.path != path || it->second.uid != uid || it->second.sr != sr || it->second.araWanted != wantAra ||
                              (open > 0 && it->second.open > 0 && it->second.open != open && st.empty()))) {   // (another song, where it was never touched)
        std::shared_ptr<PluginInstance> old = it->second.p; std::shared_ptr<AraLink> oldL = it->second.link;
        const bool same = open > 0 && it->second.open == open && it->second.path == path && it->second.uid == uid;
        gCache.erase(it); it = gCache.end();
        bool was = false;
        if (same) { BusyMark bm; plugUiSync([&] { if (!old->getState(carry)) carry.clear(); }); }
        plugUiSync([&] { was = plugUiClose(key); oldL.reset(); old.reset(); });   // its window closes, and it is let go on the main thread
        if (was) vpwSayClosed(key);   // task VPW
    }
    if (it == gCache.end()) {
        PluginFormat* F = formatOf(path);
        PluginInfo info; info.format = F->name(); info.path = path; info.uid = uid; info.name = spec["name"].str();
        std::shared_ptr<PluginInstance> p; bool started = false;
        std::shared_ptr<AraLink> link; std::string araWhy;
        // 0.9: made and started on the main thread (the plug-in's UI thread), as VST3 plug-ins expect
        plugUiSync([&] {
            // whoever lets go of it last (a track of the graph before, on the engine's own thread), the plug-in itself always
            // ends on the main thread: Melodyne crashed when it was ended elsewhere while it still analysed
            if (auto made = F->create(info, err)) p = std::shared_ptr<PluginInstance>(made.release(), plugUiDelete<PluginInstance>);
            // task ARA stage 2: bound to its ARA document before it is switched on (ARA's rule); refused: a plain VST3 effect
            if (p && wantAra) { link = AraLink::make(p, plugLabel(spec), araWhy); }
            if (p) started = p->prepare(sr, kMaxBlockPlug, false, err);
            if (p && !started) { link.reset(); p.reset(); }
        });
        if (!p) { if (err.empty()) err = (started ? "could not start " : "could not load ") + plugLabel(spec); return nullptr; }
        if (const std::string from = spec["from"].str(); carry.empty() && !from.empty() && from != key) {   // a duplicated device: as the first one is now
            auto o = gCache.find(from);
            if (o != gCache.end() && o->second.path == path && o->second.uid == uid) {
                BusyMark bm; std::shared_ptr<PluginInstance> op = o->second.p;
                plugUiSync([&] { if (!op->getState(carry)) carry.clear(); });
            }
        }
        Entry e; e.p = p; e.path = path; e.uid = uid; e.sr = sr; e.instrument = instrument; e.serial = ++gSerial;
        e.araWanted = wantAra; e.link = link; e.araWhy = link ? std::string() : araWhy;
        if (wantAra) gLog.push_back(plugLabel(spec) + (link ? ": ARA on (" + link->factoryName + ")" : ": ARA not used: " + araWhy));
        it = gCache.emplace(key, e).first;
        {   // task VRC (alengine 1.55): gestures, restarts and preset loads from the plug-in tell the page to read its values again
            const std::string k = key;
            *it->second.setAt = steadyMs();
            e.p->setEventSink([k, touched = it->second.touched, setAt = it->second.setAt](uint32_t kind, uint32_t arg) {
                const char* w = kind == evGestureBegin ? "begin" : kind == evGestureEnd ? "end" : kind == evRestart ? "restart" : kind == evPresetLoaded ? "preset" : kind == evStateSet ? "state" : nullptr;
                if (!w) return;
                if (kind == evGestureBegin || kind == evGestureEnd || kind == evPresetLoaded) *touched = true;
                std::function<void(const std::string&)> out; { std::lock_guard<std::mutex> g(vrcOutM); out = vrcOut; }
                if (out) out("{\"ev\":\"plug\",\"key\":" + jstr(k) + ",\"k\":\"" + w + "\",\"id\":" + std::to_string(arg) + (steadyMs() - *setAt < kSettleMs ? ",\"new\":1" : "") + "}");
            });
        }
        gLog.push_back("loaded " + plugLabel(spec) + " (" + key + ")");
        for (const std::string& l : e.p->diag().setup) if (l.rfind("live controllers:", 0) == 0) gLog.push_back(plugLabel(spec) + ": " + l);   // task NB P1F
    }
    Entry& e = it->second;
    if (!carry.empty()) {
        *e.setAt = steadyMs();
        BusyMark bm; plugUiSync([&] { e.p->setState(carry); });
        e.open = open; *e.touched = true;
    } else if (!st.empty() && (open > 0 ? e.open != open : st != e.stateApplied)) {
        std::vector<uint8_t> bytes;
        bool took = false;
        *e.setAt = steadyMs();
        if (b64dec(st, bytes) && !bytes.empty()) { BusyMark bm; plugUiSync([&] { took = e.p->setState(bytes); }); }
        if (took) { e.stateApplied = st; *e.touched = false; }
        else gLog.push_back("state not taken by " + plugLabel(spec));
    }
    // a device the Browser made from one of the plug-in's own presets: loaded once, until the song has settings for it
    if (const std::string prs = spec["prs"].str(); prs != e.preset) {
        e.preset = prs;
        if (!prs.empty() && st.empty() && carry.empty()) {
            std::string why; bool ok = false;
            *e.setAt = steadyMs();
            { BusyMark bm; plugUiSync([&] { PresetInfo f; ok = findPreset(e.p->presets(), prs, f) ? e.p->loadPreset(f, why) : false; }); }
            if (ok) { e.stamp = -1; *e.touched = true; }
            else gLog.push_back(plugLabel(spec) + ": its preset " + prs + " was not loaded" + (why.empty() ? "" : " (" + why + ")"));
        }
    }
    if (open > 0) e.open = open;
    e.used = true; e.ahead = tAhead;
    if (linkOut) *linkOut = e.link;
    return e.p;
}

// "p12": the plug-in's parameter 12, as the app's knobs, lanes and modulators name it; -1 = another key
long long plugParamId(const std::string& k) {
    if (k.size() < 2 || k.size() > 11 || k[0] != 'p') return -1;
    long long id = 0;
    for (size_t i = 1; i < k.size(); i++) { if (k[i] < '0' || k[i] > '9') return -1; id = id * 10 + (k[i] - '0'); }
    return id <= 0xFFFFFFFFll ? id : -1;
}

class VstInstrument : public inst::Instrument {
public:
    bool restsExact() const override { return false; }   // a plug-in may play by itself
    explicit VstInstrument(std::shared_ptr<PluginInstance> p) : p_(std::move(p)) { notes_.reserve(kMaxEvents); }
    const std::vector<inst::ParamInfo>& params() const override { static const std::vector<inst::ParamInfo> none; return none; }
    void setJson(const JValue& o) override { set("og", o["og"].num(0)); }   // the device's Gain; the rest is the plug-in's own
    const void* shared() const override { return p_.get(); }
    int latency() const override { return p_->latencySamples(); }
    void songPos(long frame, double beat0) override { at_ = frame; beat0_ = beat0; song_ = true; }
    // task NB, live notes: controllers go to the plug-in (its IMidiMapping); sustain too, when the plug-in maps it
    bool control(int kind, int num, double v) override {
        if (kind < 1 || kind > 3 || notes_.size() >= kMaxEvents) return false;
        if (kind == 1 && num == 64 && !p_->mapsController(64)) return false;
        NoteEvent e; e.offset = 0; e.kind = kind; e.pitch = num & 127; e.velocity = (float)v; notes_.push_back(e);
        return true;
    }
protected:
    void setExtra(const std::string& k, double v) override { if (const long long id = plugParamId(k); id >= 0) p_->automate((uint32_t)id, v); }   // a lane or a modulator (audio thread)
    void onNoteOn(int pitch, double vel) override { note(true, pitch, vel); }
    void onNoteOff(int pitch) override { note(false, pitch, 0); }
    void onAllOff() override {
        for (int k = 0; k < 128; k++) if (held_[k]) { note(false, k, 0); }
    }
    void renderSpan(float* L, float* R, int n) override {
        float* out[2] = {L, R};
        ProcessContext c; c.sampleRate = sr_; c.tempo = bpm_;
        c.playing = RenderContext::rolling() && song_;   // where the song is: a plug-in's own arpeggiator or synced LFO sits on its bars
        c.samplePos = c.playing ? at_ : pos_;
        if (c.playing) c.beat = beat0_ + (double)at_ * bpm_ / 60 / sr_;
        NodeFloatState fs;
        if (!p_->process(nullptr, 0, out, 2, n, notes_.data(), (int)notes_.size(), c)) { std::memset(L, 0, sizeof(float) * n); std::memset(R, 0, sizeof(float) * n); }
        notes_.clear(); pos_ += n; at_ += n;
    }
private:
    void note(bool on, int pitch, double vel) {
        if (pitch < 0 || pitch > 127 || notes_.size() >= kMaxEvents) return;
        if (!on && !held_[pitch]) return;
        held_[pitch] = on;
        NoteEvent e; e.offset = 0; e.on = on; e.pitch = pitch; e.velocity = (float)vel; notes_.push_back(e);
    }
    std::shared_ptr<PluginInstance> p_;
    std::vector<NoteEvent> notes_;
    bool held_[128] = {};
    int64_t pos_ = 0, at_ = 0;   // frames since it was made; the song's frame
    double beat0_ = 0; bool song_ = false;
};

class VstFx : public Processor {
public:
    VstFx(std::shared_ptr<PluginInstance> p, RenderContext& ctx, std::shared_ptr<AraLink> link) : p_(std::move(p)), link_(std::move(link)), ctx_(ctx) {}
    AraLink* link() const { return link_.get(); }
    const void* shared() const override { return p_.get(); }
    // a lane or a modulator (audio thread): the numbers "p12" among the settings are the plug-in's parameters
    void set(const JValue& np) override {
        p.assign(np); pv++;
        for (const auto& kv : np.o) if (const long long id = plugParamId(kv.first); id >= 0 && kv.second.t == JValue::Number) p_->automate((uint32_t)id, kv.second.n);
    }
    void setNum(int idx, double v) override {
        auto& e = p.v.o[(size_t)idx];
        e.second.t = JValue::Number; e.second.n = v; pv++;
        if (const long long id = plugParamId(e.first); id >= 0) p_->automate((uint32_t)id, v);
    }
    bool worklet() const override { return false; }
    int addedLatency() const override { return p_->latencySamples(); }
    int maxAddedLatency() const override { return p_->latencySamples(); }
    int lookAhead() const override { return p_->latencySamples(); }
    void flushTiny() override {}
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        monoOut = false;
        if (n > kMaxBlockPlug) n = kMaxBlockPlug;
        const float* in[2] = {L, monoIn ? L : R};
        float* out[2] = {oL, oR};
        ProcessContext c; c.sampleRate = sr; c.samplePos = pos_;
        if (const double b = double(ctx_.bpm); b > 1) c.tempo = b;   // the song's own tempo at this block
        c.playing = RenderContext::rolling();
        if (c.playing) { const double f = ctx_.currentFrame; c.samplePos = (int64_t)std::llround(f); c.beat = double(ctx_.beat0) + f * c.tempo / 60 / sr; }
        if (link_) {   // task ARA stage 2: the plug-in plays the song's clips: it needs the song's frame and whether it plays
            if (!link_->enter()) { std::memset(oL, 0, sizeof(float) * n); std::memset(oR, 0, sizeof(float) * n); pos_ += n; return; }
            c.samplePos = (int64_t)std::llround((double)RenderContext::ThreadFrame());
        }
        NodeFloatState fs;
        if (!p_->process(in, 2, out, 2, n, nullptr, 0, c)) { std::memcpy(oL, L, sizeof(float) * n); std::memcpy(oR, in[1], sizeof(float) * n); }
        if (link_) { link_->levels(oL, oR, n, c.samplePos); link_->leave(); }   // task ARA: the clips' own gain and fades
        pos_ += n;
    }
    double sr = 48000;
private:
    std::shared_ptr<PluginInstance> p_;
    std::shared_ptr<AraLink> link_;
    RenderContext& ctx_;
    int64_t pos_ = 0;
};

}  // namespace
std::atomic<long long> vst3Skipped{0};   // state reads left out because nothing changed
std::atomic<bool> vst3Off{false};        // task NUI13: the native app's safe mode (no plug-in is loaded)

// ---- task ARA (own functions; docs/ara-plan.md) ----
namespace {
// the song's tempo map as the scene being loaded gave it: handed to the ARA documents on the main thread, right before a
// track's clips are (nothing is done for a song without ARA plug-ins)
std::mutex araCtxM; std::vector<AraTempo> araCtxTempo; int araCtxNum = 4, araCtxDen = 4; bool araCtxNew = false;
void araContextNow() {
    std::vector<AraTempo> t; int n, d;
    { std::lock_guard<std::mutex> g(araCtxM); if (!araCtxNew) return; araCtxNew = false; t = araCtxTempo; n = araCtxNum; d = araCtxDen; }
    araSetContext(t, n, d);
}
std::shared_ptr<AraLink> araLinkOf(const std::string& key) {
    std::lock_guard<std::mutex> g(gM);
    auto it = gCache.find(key);
    return it == gCache.end() ? nullptr : it->second.link;
}
}  // namespace

// {"cmd":"ara","action":...}: save (every document's edits, base64), load (a song's saved edits: "docs" as save gave them),
// select (key, "clips":"[\"id\",..]": the clips the user selected, by their id in the scene, shown in the plug-in's editor), notes (key, clip id: the notes
// the plug-in found in that clip). Answers the JSON fields.
std::string vst3AraJson(const std::string& action, const std::string& key, const std::string& arg, const std::string& clip) {
    if (action == "save") {
        std::vector<AraArchive> a;
        { BusyMark bm; plugUiSync([&] { a = araStoreArchives(); }); }
        std::string s = "\"ok\":true,\"docs\":[";
        for (size_t i = 0; i < a.size(); i++)
            s += std::string(i ? "," : "") + "{\"factory\":" + jstr(a[i].factory) + ",\"id\":" + jstr(a[i].archiveId) + ",\"name\":" + jstr(a[i].name) + ",\"data\":" + jstr(b64enc(a[i].data)) + "}";
        return s + "]";
    }
    if (action == "load") {
        std::vector<AraArchive> a;
        JValue v; std::string err;
        if (!arg.empty() && parseJson(arg, v, err) && v.t == JValue::Array)
            for (const JValue& x : v.a) {
                AraArchive r; r.factory = x["factory"].str(); r.archiveId = x["id"].str(); r.name = x["name"].str();
                if (r.factory.empty() || !b64dec(x["data"].str(), r.data) || r.data.empty()) continue;
                a.push_back(std::move(r));
            }
        const size_t n = a.size();
        { BusyMark bm; plugUiSync([&] { araSetArchives(std::move(a)); }); }
        return "\"ok\":true,\"docs\":" + std::to_string(n);
    }
    if (action == "status") { std::string r; plugUiSync([&] { r = araStatusJson(); }); return "\"ok\":true," + r; }
    if (action == "pump") return "\"ok\":true";   // the reports go out with every command (vst3AraPump)
    std::shared_ptr<AraLink> l = araLinkOf(key);
    if (!l) return "\"ok\":false,\"error\":\"no ARA plug-in with that key\"";
    if (action == "select") {
        std::vector<std::string> idx; JValue v; std::string err;
        if (!arg.empty() && parseJson(arg, v, err) && v.t == JValue::Array) for (const JValue& x : v.a) idx.push_back(x.str());
        bool ok = false;
        { BusyMark bm; plugUiSync([&] { ok = l->select(idx); l.reset(); }); }
        return ok ? "\"ok\":true" : "\"ok\":false,\"error\":\"the plug-in has no ARA editor view\"";
    }
    if (action == "notes") {
        std::string r;
        { BusyMark bm; plugUiSync([&] { r = l->notesJson(clip); l.reset(); }); }
        return r;
    }
    plugUiSync([&] { l.reset(); });
    return "\"ok\":false,\"error\":\"ara: action is save, load, select, notes or pump\"";
}

// a few times a second (the engine's latency thread): the ARA plug-ins report; answers the event lines to say
// timer: the call comes from the engine's own timer thread. Where no window loop runs (Linux, AL_ENGINE_NO_UI) plugUiSync
// runs a call on the caller's thread, and ARA wants one thread for a document: there the reports are taken with the
// commands instead (the thread every other ARA call comes from), at most ten times a second.
std::vector<std::string> vst3AraPump(bool timer) {
    std::vector<std::string> out;
    if (!araAny() || timer != plugUiWindows()) return out;
    if (!timer) {
        static std::chrono::steady_clock::time_point last{};
        const auto now = std::chrono::steady_clock::now();
        if (now - last < std::chrono::milliseconds(100)) return out;
        last = now;
    }
    plugUiSync([&] { out = araPump(); });
    return out;
}
// the engine ends (after its graph is gone): the ARA plug-ins are let go in ARA's order, documents before plug-ins, and ARA
// is closed in them. Other plug-ins stay as they are. Nothing on a thread the documents were not made on (the app on
// Linux ends from its main thread while no window loop runs).
void vst3AraShutdown() {
    bool home = false;
    plugUiSync([&] { home = araHome(); });
    if (!home) return;
    std::vector<std::pair<std::string, std::shared_ptr<PluginInstance>>> gone;
    std::vector<std::shared_ptr<AraLink>> goneL;
    {
        std::lock_guard<std::mutex> g(gM);
        for (auto it = gCache.begin(); it != gCache.end();) {
            if (!it->second.link) { ++it; continue; }
            goneL.push_back(std::move(it->second.link)); gone.emplace_back(it->first, std::move(it->second.p));
            it = gCache.erase(it);
        }
    }
    plugUiSync([&] { for (auto& kv : gone) plugUiClose(kv.first); goneL.clear(); gone.clear(); araShutdown(); });
}
// ---- end task ARA ----

void vst3Install() {
    setPluginMainPost([](std::function<void()> f) { plugUiPost(std::move(f)); });
    // task ARA: the song's tempo map and bar signature for ARA plug-ins (kept until a track's clips are handed over)
    plugHooks().araContext = [](const std::vector<AraTempo>& tempo, int num, int den) {
        std::lock_guard<std::mutex> g(araCtxM); araCtxTempo = tempo; araCtxNum = num; araCtxDen = den; araCtxNew = true;
    };
    plugHooks().makeInst = [](const JValue& spec, double sr, std::string& err) -> std::unique_ptr<inst::Instrument> {
        if (vst3Off.load()) { err = "safe mode: plug-ins are off"; return nullptr; }
        auto p = obtain(spec, sr, true, err);
        if (!p) return nullptr;
        return std::unique_ptr<inst::Instrument>(new VstInstrument(p));
    };
    plugHooks().makeFx = [](const JValue& spec, RenderContext& ctx, std::string& err) -> std::unique_ptr<Processor> {
        if (vst3Off.load()) { err = "safe mode: plug-ins are off"; return nullptr; }
        std::shared_ptr<AraLink> link;
        auto p = obtain(spec, ctx.sampleRate, false, err, &link);
        if (!p) return nullptr;
        VstFx* f = new VstFx(p, ctx, link); f->sr = ctx.sampleRate;
        return std::unique_ptr<Processor>(f);
    };
    // task ARA stage 2: the track's clips become the ARA document's regions (on the main thread, as ARA wants)
    plugHooks().araClips = [](Processor* fx, const std::vector<AraClip>& clips, double sr, double bpm, std::string& line) -> bool {
        VstFx* f = dynamic_cast<VstFx*>(fx);
        if (!f || !f->link()) return false;
        { BusyMark bm; plugUiSync([&] { araContextNow(); line = f->link()->setClips(clips, sr, bpm); }); }
        if (!line.empty()) { std::lock_guard<std::mutex> g(gM); gLog.push_back(line); }
        return true;
    };
}

void vst3BeginLoad() { std::lock_guard<std::mutex> g(gM); for (auto& kv : gCache) kv.second.used = kv.second.ahead; }
// the next song of a set: what this thread loads from now on belongs to it, and no load of the song that plays touches it. False at the
// end: one of its plug-ins is in use by the song that plays, so it can't be loaded beside it
void vst3Ahead(bool on) { tAhead = on; if (on) tClash = false; }
bool vst3AheadClash() { return tClash; }
// it is the song that plays now (take), or it is not wanted any more; vst3Sweep comes after
void vst3AheadOver(bool take) { std::lock_guard<std::mutex> g(gM); for (auto& kv : gCache) { kv.second.used = take ? kv.second.ahead : !kv.second.ahead; kv.second.ahead = false; } }

// after the new graph is in and the old one deleted: instances no project node uses any more are let go
// (0.9: their windows are closed and they are let go on the main thread)
int vst3Sweep() {
    std::vector<std::pair<std::string, std::shared_ptr<PluginInstance>>> gone;
    std::vector<std::pair<std::string, std::shared_ptr<PluginInstance>>> keep;   // Fortuan Native: changed since the last read
    std::vector<std::shared_ptr<AraLink>> goneL;   // task ARA stage 2: documents go before their plug-ins
    {
        std::lock_guard<std::mutex> g(gM);
        for (auto it = gCache.begin(); it != gCache.end();) { if (!it->second.used) { if (it->second.open > 0 && *it->second.touched) keep.emplace_back(it->first, it->second.p); gone.emplace_back(it->first, it->second.p); if (it->second.link) goneL.push_back(it->second.link); it = gCache.erase(it); } else ++it; }
    }
    const int n = (int)gone.size();
    // what the user set in it goes to the app first: undo brings the device back as it was
    for (auto& kv : keep) {
        std::vector<uint8_t> b; bool got = false;
        { BusyMark bm; plugUiSync([&] { got = kv.second->getState(b); }); }
        std::function<void(const std::string&)> out; { std::lock_guard<std::mutex> g(vrcOutM); out = vrcOut; }
        if (got && out) out("{\"ev\":\"plugstate\",\"key\":" + jstr(kv.first) + ",\"state\":" + jstr(b64enc(b)) + "}");
        plugUiSync([&] { kv.second.reset(); });
    }
    std::vector<std::string> shut;   // task VPW: the windows that were open, so the page drops their frames
    if (n) plugUiSync([&] { for (auto& kv : gone) if (plugUiClose(kv.first)) shut.push_back(kv.first); goneL.clear(); gone.clear(); });
    for (const std::string& k : shut) vpwSayClosed(k);
    return n;
}

std::string vst3TakeLog() { std::lock_guard<std::mutex> g(gM); std::string s = "["; for (size_t i = 0; i < gLog.size(); i++) s += (i ? "," : "") + jstr(gLog[i]); gLog.clear(); return s + "]"; }

std::string vst3StateJson(const std::string& key, bool all) {
    std::lock_guard<std::mutex> g(gM);
    std::string s = "\"states\":{"; bool first = true;
    std::vector<std::string> open; plugUiSync([&] { open = plugUiOpenKeys(); });
    const auto now = std::chrono::steady_clock::now();
    for (auto& kv : gCache) {
        if (!key.empty() && kv.first != key) continue;
        const EditStats es = kv.second.p->editStats();
        const long long stamp = (long long)es.performs + es.begins + es.restarts;
        const bool win = std::find(open.begin(), open.end(), kv.first) != open.end();
        if (!all && key.empty() && stamp == kv.second.stamp && !win && now - kv.second.readAt < std::chrono::seconds(60)) { vst3Skipped++; continue; }
        kv.second.stamp = stamp; kv.second.readAt = now;
        std::vector<uint8_t> b; bool got = false; PluginInstance* pi = kv.second.p.get();
        { BusyMark bm; plugUiSync([&] { got = pi->getState(b); }); }
        if (!got) continue;
        if (!win) *kv.second.touched = false;
        std::string enc = b64enc(b); kv.second.stateApplied = enc;   // the page will send this back: no need to set it again
        s += (first ? "" : ",") + jstr(kv.first) + ":{\"state\":" + jstr(enc) + ",\"latency\":" + std::to_string(kv.second.p->latencySamples()) + "}"; first = false;
    }
    return s + "}";
}

std::string vst3ListJson() {
    std::lock_guard<std::mutex> g(gM);
    std::string s = "["; bool first = true;
    const int64_t now = (int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    for (auto& kv : gCache) {
        const PluginInfo& i = kv.second.p->info();
        const PluginInstance::RunState r = kv.second.p->runState();
        const long long idleMs = r.lastProcessNs > 0 ? (long long)((now - r.lastProcessNs) / 1000000) : -1;
        s += (first ? "" : ",") + std::string("{\"key\":") + jstr(kv.first) + ",\"name\":" + jstr(i.name) + ",\"vendor\":" + jstr(i.vendor) + ",\"instrument\":" + (kv.second.instrument ? "true" : "false") +
             ",\"latency\":" + std::to_string(kv.second.p->latencySamples()) + ",\"params\":" + std::to_string(kv.second.p->params().size()) +
             // task NB RL1: the instance and whether the host has it switched on and is calling it
             ",\"instance\":" + std::to_string(kv.second.serial) + ",\"active\":" + (r.active ? "true" : "false") + ",\"processing\":" + (r.processing ? "true" : "false") +
             ",\"blocks\":" + std::to_string(r.blocks) + ",\"idleMs\":" + std::to_string(idleMs) + ",\"why\":" + jstr(r.why) +
             // task ARA stage 2: the ARA side, when the page asked for it
             (kv.second.araWanted ? ",\"ara\":" + (kv.second.link ? "{\"on\":true,\"regions\":" + std::to_string(kv.second.link->regions()) + ",\"sources\":" + std::to_string(kv.second.link->sources()) +
                                    ",\"progress\":" + jnum(kv.second.link->progress()) + ",\"holds\":" + std::to_string(kv.second.link->holds()) + ",\"doc\":" + jstr(kv.second.link->factoryId) + "}" : "{\"on\":false,\"why\":" + jstr(kv.second.araWhy) + "}") : std::string()) + "}";
        first = false;
    }
    return s + "]";
}

// task NB RL1: the plug-in is switched off and set up again (setProcessing(false), setActive(false), then the whole
// validated set-up and setActive(true), setProcessing(true)) on the main thread. The caller has the device's thread off
// the graph. Its state and window stay (same object). Answers the JSON fields.
std::string vst3Renew(const std::string& key) {
    std::shared_ptr<PluginInstance> p; double sr = 0;
    {
        std::lock_guard<std::mutex> g(gM);
        auto it = gCache.find(key);
        if (it == gCache.end()) return "\"ok\":false,\"key\":" + jstr(key) + ",\"error\":" + jstr("this plug-in is not in the engine's project");
        p = it->second.p; sr = it->second.sr;
    }
    std::string err; bool ok = false;
    { BusyMark bm; plugUiSync([&] { ok = p->prepare(sr, kMaxBlockPlug, false, err); }); }
    const PluginInstance::RunState r = p->runState();
    { std::lock_guard<std::mutex> g(gM); gLog.push_back(std::string(ok ? "set up again " : "could not set up again ") + p->info().name + " (" + key + ")" + (ok ? "" : ": " + err)); }
    return std::string("\"ok\":") + (ok ? "true" : "false") + ",\"key\":" + jstr(key) + ",\"active\":" + (r.active ? "true" : "false") + ",\"processing\":" + (r.processing ? "true" : "false") + (ok ? "" : ",\"error\":" + jstr(err));
}

// task NB RL1: keys of the plug-ins that asked to be reloaded (restartComponent kReloadComponent) since the last call
std::vector<std::string> vst3TakeReload() {
    std::lock_guard<std::mutex> g(gM);
    std::vector<std::string> k;
    for (auto& kv : gCache) if (kv.second.p->takeReloadAsked()) k.push_back(kv.first);
    return k;
}
int vst3Count() { std::lock_guard<std::mutex> g(gM); return (int)gCache.size(); }

// the scan: every file in a separate process (this same program with --al-scan-one), so a bad plug-in cannot take the
// engine down; one JSON object per file. A few run side by side: most of a plug-in's start is waiting for the disk.
std::string vst3ScanJson(const std::string& selfExe, const PlugScan& w) {
    std::vector<ScanResult> R;
    std::string js = "\"hostArch\":" + jstr(hostArch()) + ",\"folders\":[";
    bool first = true;
    for (PluginFormat* F : pluginFormats()) {
        if (!w.formats.empty() && !w.formats.count(F->name())) continue;
        if (F->listsAll()) { if (w.folders.empty()) for (ScanResult& r : F->listAll()) R.push_back(std::move(r)); continue; }
        std::vector<std::string> folders = w.folders.empty() ? F->defaultFolders() : w.folders;
        folders.insert(folders.end(), w.more.begin(), w.more.end());
        for (const std::string& f : folders) { js += (first ? "" : ",") + jstr(f); first = false; }
        for (const std::string& b : F->findBundles(folders)) { ScanResult r; r.path = b; R.push_back(std::move(r)); }
    }
    std::vector<size_t> todo;
    for (size_t i = 0; i < R.size(); i++) {
        if (R[i].ok || !R[i].error.empty()) continue;   // listed by the system
        const auto k = w.known.find(R[i].path);
        if (k != w.known.end() && !k->second.empty() && bundleStamp(R[i].path) == k->second) { R[i].same = R[i].ok = true; R[i].stamp = k->second; }
        else todo.push_back(i);
    }
    std::atomic<size_t> next{0}; std::mutex stepM; int done = 0;
    auto work = [&] {
        for (size_t k; (k = next++) < todo.size();) {
            ScanResult r = scanOutOfProcess(selfExe, R[todo[k]].path, w.timeoutS);
            std::lock_guard<std::mutex> g(stepM);
            R[todo[k]] = std::move(r); done++;
            if (w.onStep) w.onStep(done, (int)todo.size(), std::filesystem::path(R[todo[k]].path).stem().string());
        }
    };
    const size_t n = std::min<size_t>(todo.size(), std::max(1u, std::min(4u, std::thread::hardware_concurrency() / 2)));
    std::vector<std::thread> T;
    for (size_t i = 0; i < n; i++) T.emplace_back(work);
    for (auto& t : T) t.join();
    js += "],\"looked\":" + std::to_string(todo.size()) + ",\"bundles\":[";
    int plugs = 0;
    for (size_t i = 0; i < R.size(); i++) { js += (i ? "," : "") + scanResultJson(R[i]); plugs += R[i].ok ? (int)R[i].plugins.size() : 0; }
    return js + "],\"plugins\":" + std::to_string(plugs);
}

// 0.9: the plug-in's own window. action "open" (brings it to the front when open), "close", "list" (what is open).
std::string vst3EditorJson(const std::string& key, const std::string& action, std::function<void(const std::string&)> onClosed, const PlugEditorArgs& ex) {
    if (action == "list") {
        std::vector<std::string> k; plugUiSync([&] { k = plugUiOpenKeys(); });
        std::string s = "\"ok\":true,\"windows\":" + std::string(plugUiWindows() ? "true" : "false") + ",\"open\":[";
        for (size_t i = 0; i < k.size(); i++) s += (i ? "," : "") + jstr(k[i]);
        return s + "]";
    }
    std::shared_ptr<PluginInstance> p; std::string name;
    {
        std::lock_guard<std::mutex> g(gM);
        auto it = gCache.find(key);
        if (it != gCache.end()) { p = it->second.p; name = p->info().name; if (action == "open") *it->second.touched = true; }
    }
    if (action == "close") {
        bool was = false; plugUiSync([&] { was = plugUiClose(key); });
        return "\"ok\":true,\"key\":" + jstr(key) + ",\"open\":false,\"wasOpen\":" + (was ? "true" : "false");
    }
    if (action == "behind" || action == "front") {   // task NB: Settings open / closed
        int n = 0; plugUiSync([&] { n = plugUiBehind(action == "behind"); });
        return "\"ok\":true,\"changed\":" + std::to_string(n);
    }
    if (action == "app") {   // task NB N1 part 2: the app went to the background, was hidden or minimised (false), or is back (true)
        int n = 0; plugUiSync([&] { n = plugUiApp(ex.shown); });
        return "\"ok\":true,\"changed\":" + std::to_string(n);
    }
    if (action == "frame") {   // task NB N1 part 2: the page's hole moved, showed or hid
        int w = 0, h = 0; std::string err; bool ok = false;
        plugUiSync([&] { ok = plugUiFrame(key, ex.fr, w, h, err); });
        if (!ok) return "\"ok\":false,\"key\":" + jstr(key) + ",\"error\":" + jstr(err);
        bool rz = false; double z = 1; plugUiSync([&] { rz = plugUiCanResize(key); z = plugUiZoomOf(key); });
        return "\"ok\":true,\"key\":" + jstr(key) + ",\"inApp\":true,\"shown\":" + (ex.fr.show ? "true" : "false") + ",\"resizable\":" + (rz ? "true" : "false") + ",\"zoom\":" + jnum(z) + ",\"width\":" + std::to_string(w) + ",\"height\":" + std::to_string(h);
    }
    if (action == "size") {   // task VF: the page's corner grip (w, h in points), for a plug-in that allows resizing
        if (!std::isfinite(ex.fr.w) || !std::isfinite(ex.fr.h) || ex.fr.w < 1 || ex.fr.h < 1 || ex.fr.w > 16384 || ex.fr.h > 16384)
            return "\"ok\":false,\"key\":" + jstr(key) + ",\"error\":\"the size is 1 to 16384 points\"";
        int w = (int)std::lround(ex.fr.w), h = (int)std::lround(ex.fr.h); std::string err; bool ok = false;
        double z = 1; plugUiSync([&] { ok = plugUiResize(key, w, h, err); z = plugUiZoomOf(key); });
        if (!ok) return "\"ok\":false,\"key\":" + jstr(key) + ",\"resizable\":false,\"error\":" + jstr(err);
        return "\"ok\":true,\"key\":" + jstr(key) + ",\"inApp\":true,\"resizable\":true,\"zoom\":" + jnum(z) + ",\"width\":" + std::to_string(w) + ",\"height\":" + std::to_string(h);
    }
    if (action == "zoom") {   // task VPW: the window tab's zoom menu
        if (!std::isfinite(ex.zoom) || ex.zoom < 0.25 || ex.zoom > 4) return "\"ok\":false,\"key\":" + jstr(key) + ",\"error\":\"the zoom is 0.5 to 3\"";
        int w = 0, h = 0; std::string err; bool ok = false; double z = 1;
        plugUiSync([&] { ok = plugUiZoom(key, ex.zoom, w, h, err); z = plugUiZoomOf(key); });
        if (!ok) return "\"ok\":false,\"key\":" + jstr(key) + ",\"error\":" + jstr(err);
        return "\"ok\":true,\"key\":" + jstr(key) + ",\"inApp\":true,\"zoom\":" + jnum(z) + ",\"width\":" + std::to_string(w) + ",\"height\":" + std::to_string(h);
    }
    if (action == "snap") {   // a small picture of the open window, for the Browser (plug_snap.h)
        std::string err; double ms = 0;   // ms: what the main thread waited for the plug-in
        const bool ok = plugSnapOpen(key, ex.file, err, [&ms](const std::function<void()>& f) {
            const auto t0 = std::chrono::steady_clock::now();
            plugUiSync(f);
            ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        });
        return std::string("\"ok\":") + (ok ? "true" : "false") + ",\"key\":" + jstr(key) + ",\"ms\":" + jnum(ms) + (ok ? "" : ",\"error\":" + jstr(err)) + (err == kPlugCovered ? ",\"covered\":true" : "");
    }
    if (action != "open") return "\"ok\":false,\"error\":\"action is open, close, list, behind, front, frame, size, zoom, snap or app\"";
    if (!p) return "\"ok\":false,\"key\":" + jstr(key) + ",\"error\":" + jstr("this plug-in is not loaded in the engine: turn on the native engine first");
    int w = 0, h = 0; std::string err; bool ok = false;
    BusyMark bm; plugUiSync([&] { ok = plugUiOpen(key, name.empty() ? std::string("Plug-in") : name, p, [key, onClosed] { if (onClosed) onClosed(key); }, w, h, err, ex.inApp); });
    if (!ok) return "\"ok\":false,\"key\":" + jstr(key) + ",\"error\":" + jstr(err);
    bool rz = false, room = false; if (ex.inApp) plugUiSync([&] { rz = plugUiCanResize(key); room = plugUiHasRoom(key); });   // task VF
    return "\"ok\":true,\"key\":" + jstr(key) + ",\"open\":true," + (ex.inApp ? std::string("\"inApp\":true,\"resizable\":") + (rz ? "true," : "false,") + "\"room\":" + (room ? "true," : "false,") : std::string()) + "\"width\":" + std::to_string(w) + ",\"height\":" + std::to_string(h);
}

void vst3CloseAllWindows() { plugUiSync([] { plugUiCloseAll(); }); }

// 0.9: the plug-ins whose latency changed since the last call (they said so, kLatencyChanged): "" when none, else a
// JSON array of {key, latency}; the engine then loads the project again so delay compensation takes the new value
std::string vst3TakeLatencyJson() {
    std::lock_guard<std::mutex> g(gM);
    std::string s; int n = 0;
    for (auto& kv : gCache) {
        if (!kv.second.p->takeLatencyChanged()) continue;
        s += (n++ ? "," : "") + std::string("{\"key\":") + jstr(kv.first) + ",\"latency\":" + std::to_string(kv.second.p->latencySamples()) + "}";
    }
    return n ? "[" + s + "]" : std::string();
}

bool vst3ScannerChild(int argc, char** argv, int& code) { return scannerChildMain(argc, argv, code) || plugShotChild(argc, argv, code) || plugPresetsChild(argc, argv, code); }


// ===== task VRC (alengine 1.55, Ilja 16 Dec: Bitwig-style VST devices): the plug-in's parameters and presets on the device
// panel. plugparams: every visible parameter (id, name, unit, default, steps, value, text, flags) and the presets the host
// can load (the root unit's program list, or .vstpreset files). plugset: set one ("id","v") or many ("list":"[[id,v],..]")
// from the panel, answers their texts. plugvals: what changed since the last call (the touched parameters; every value after
// a restart); "same":true when nothing did. plugpreset: load preset "i" and answer every value. All plug-in calls on the
// main thread (VST3's UI thread).
void vst3SetEventOut(std::function<void(const std::string&)> f) { std::lock_guard<std::mutex> g(vrcOutM); vrcOut = std::move(f); }
namespace {
std::shared_ptr<PluginInstance> vrcFind(const std::string& key, Entry** eo = nullptr) {
    auto it = gCache.find(key);
    if (it == gCache.end()) return nullptr;
    if (eo) *eo = &it->second;
    return it->second.p;
}
std::string vrcVal(PluginInstance* p, uint32_t id) {
    const double v = p->getParam(id);
    return "[" + std::to_string(id) + "," + jnum(v) + "," + jstr(p->paramText(id, v)) + "]";
}
std::string vrcAllVals(PluginInstance* p) {
    std::string s = "["; bool first = true; int n = 0;
    for (const ParamInfo& i : p->params()) { if (i.hidden) continue; if (++n > 4096) break; s += (first ? "" : ",") + vrcVal(p, i.id); first = false; }
    return s + "]";
}
}  // namespace
std::string vst3ParamsJson(const std::string& key) {
    std::lock_guard<std::mutex> g(gM);
    Entry* e = nullptr; std::shared_ptr<PluginInstance> p = vrcFind(key, &e);
    if (!p) return "\"ok\":false,\"key\":" + jstr(key) + ",\"error\":\"not loaded\"";
    std::string s = "\"ok\":true,\"key\":" + jstr(key) + ",\"params\":[";
    std::vector<PresetInfo> pr;
    plugUiSync([&] {
        bool first = true; int n = 0;
        for (const ParamInfo& i : p->params()) {
            if (i.hidden) continue; if (++n > 4096) break;
            const double v = p->getParam(i.id);
            s += std::string(first ? "" : ",") + "{\"id\":" + std::to_string(i.id) + ",\"n\":" + jstr(i.name) + ",\"u\":" + jstr(i.units) + ",\"d\":" + jnum(i.defaultValue) +
                 ",\"s\":" + std::to_string(i.steps) + ",\"v\":" + jnum(v) + ",\"t\":" + jstr(p->paramText(i.id, v)) +
                 (i.automatable ? "" : ",\"na\":1") + (i.readOnly ? ",\"ro\":1" : "") + (i.isBypass ? ",\"byp\":1" : "") + "}";
            first = false;
        }
        pr = p->presets();
    });
    s += "],\"prs\":" + jstr(e->preset) + ",\"presets\":[";
    const std::vector<std::string> refs = presetRefs(pr);
    for (size_t i = 0; i < pr.size() && i < 4096; i++) s += (i ? "," : "") + std::string("{\"i\":") + std::to_string(i) + ",\"n\":" + jstr(pr[i].name) + ",\"src\":" + jstr(pr[i].source == "program list" ? "list" : "file") + ",\"ref\":" + jstr(refs[i]) + "}";
    const EditStats es = p->editStats(); e->vrcRestarts = es.restarts; p->takeTouchedParams();
    return s + "]";
}
std::string vst3SetJson(const std::string& key, bool hasId, double id, double v, const std::string& list) {
    std::lock_guard<std::mutex> g(gM);
    Entry* e = nullptr; std::shared_ptr<PluginInstance> p = vrcFind(key, &e);
    if (!p) return "\"ok\":false,\"key\":" + jstr(key) + ",\"error\":\"not loaded\"";
    std::vector<std::pair<uint32_t, double>> L;
    if (hasId) L.push_back({(uint32_t)id, std::max(0.0, std::min(1.0, v))});
    if (!list.empty()) { JValue a; std::string err; if (parseJson(list, a, err) && a.t == JValue::Array) for (auto& x : a.a) if (x.t == JValue::Array && x.a.size() >= 2) L.push_back({(uint32_t)x.a[0].num(0), std::max(0.0, std::min(1.0, x.a[1].num(0)))}); }
    std::string s = "\"ok\":true,\"key\":" + jstr(key) + ",\"vals\":[";
    plugUiSync([&] { bool first = true; for (auto& kv : L) { p->setParam(kv.first, kv.second); s += (first ? "" : ",") + vrcVal(p.get(), kv.first); first = false; } });
    e->stamp = -1; *e->touched = true;   // the state is read back at the next save
    return s + "]";
}
// all of a plug-in's settings at once (one of the user's own presets), as 'plugstate' gives them
std::string vst3LoadJson(const std::string& key, const std::string& state) {
    std::lock_guard<std::mutex> g(gM);
    Entry* e = nullptr; std::shared_ptr<PluginInstance> p = vrcFind(key, &e);
    if (!p) return "\"ok\":false,\"key\":" + jstr(key) + ",\"error\":\"not loaded\"";
    std::vector<uint8_t> bytes; bool took = false;
    if (b64dec(state, bytes) && !bytes.empty()) { BusyMark bm; plugUiSync([&] { took = p->setState(bytes); }); }
    if (!took) return "\"ok\":false,\"key\":" + jstr(key) + ",\"error\":\"the plug-in did not take these settings\"";
    e->stamp = -1; *e->touched = true;
    return "\"ok\":true,\"key\":" + jstr(key);
}
std::string vst3ValsJson(const std::string& key) {
    std::lock_guard<std::mutex> g(gM);
    Entry* e = nullptr; std::shared_ptr<PluginInstance> p = vrcFind(key, &e);
    if (!p) return "\"ok\":false,\"key\":" + jstr(key) + ",\"error\":\"not loaded\"";
    const EditStats es = p->editStats();
    std::set<uint32_t> t = p->takeTouchedParams();
    const bool all = es.restarts != e->vrcRestarts; e->vrcRestarts = es.restarts;
    if (!all && t.empty()) return "\"ok\":true,\"key\":" + jstr(key) + ",\"same\":true";
    std::string s = "\"ok\":true,\"key\":" + jstr(key) + ",\"all\":" + (all ? "true" : "false") + ",\"vals\":";
    plugUiSync([&] {
        if (all) { s += vrcAllVals(p.get()); return; }
        s += "["; bool first = true; for (uint32_t id : t) { s += (first ? "" : ",") + vrcVal(p.get(), id); first = false; } s += "]";
    });
    return s;
}
// by its name (plugin_api.h presetRefs), or by its place in the list
std::string vst3PresetJson(const std::string& key, int index, const std::string& ref) {
    std::lock_guard<std::mutex> g(gM);
    Entry* e = nullptr; std::shared_ptr<PluginInstance> p = vrcFind(key, &e);
    if (!p) return "\"ok\":false,\"key\":" + jstr(key) + ",\"error\":\"not loaded\"";
    std::string err, s; bool ok = false;
    { BusyMark bm; plugUiSync([&] {
        std::vector<PresetInfo> pr = p->presets();
        PresetInfo one;
        if (ref.empty() ? index < 0 || index >= (int)pr.size() : !findPreset(pr, ref, one)) { err = "no such preset"; return; }
        ok = p->loadPreset(ref.empty() ? pr[(size_t)index] : one, err);
        if (ok) s = vrcAllVals(p.get());
    }); }
    if (!ok) return "\"ok\":false,\"key\":" + jstr(key) + ",\"error\":" + jstr(err.empty() ? std::string("not loaded") : err);
    e->stamp = -1; *e->touched = true; e->vrcRestarts = p->editStats().restarts; p->takeTouchedParams();
    return "\"ok\":true,\"key\":" + jstr(key) + (ref.empty() ? ",\"i\":" + std::to_string(index) : ",\"ref\":" + jstr(ref)) + ",\"vals\":" + s;
}
void plugUiHand(const std::string& key) { sayHand(key); }

}  // namespace al
