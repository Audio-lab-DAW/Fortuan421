// Fortuan song model (task NUI stage 2, T5): the parameter registry, one table for the UI and the engine.
//
// Ids as the page's PAREG (paEnum): m:master, t:<track>:vol|pan, t:<track>:sd-<return> (a send), f:<track>:<fx>:<key>,
// f:@master:<fx>:<key> (master effects), i:<track>:<key> (an instrument number). Each entry knows where its base value
// lives (object id + key path), its range and scale, and its engine target as a `pmap` entry of
// docs/native-state-protocol.md section 13 ({h, n, k, i, key, from, map, ramp}); handles are 1..N of one generation.
// Ranges and scales of effect knobs come from native/model/params.json (tools/native-lab/model_params_dump.js, from the
// page's FXDEF); a key the table does not know gets no map (raw values only).
// The registry is built from the song at load and again only when a change set adds, removes or moves something, or
// changes the keys holding effects, sends or the instrument (generation + 1, a new pmap); value changes keep it.
// Gestures (the value engine's rule VE1): while a knob is held, values go out as pv through the registry and the song
// does not change; on release one Tx writes the final value (one undo step).
#pragma once
#include "edits.h"
#include <cmath>
#include <functional>

namespace fm {

struct Spec { double min = 0, max = 1, def = 0; std::string unit; bool log = false; bool known = false; };

class FxTable {
public:
    bool load(const std::string& text, std::string& err) {
        Value v; if (!json::read(text, v, err)) return false;
        Value fx = v.get("fx");
        if (!fx.isObj()) { err = "params.json has no fx"; return false; }
        for (uint32_t i = 0; i < fx.obj()->size(); i++) {
            auto& m = specs_[keyText(fx.obj()->keyAt(i))];
            Value p = fx.obj()->valAt(i).get("p");
            if (!p.isObj()) continue;
            for (uint32_t k = 0; k < p.obj()->size(); k++) {
                Value a = p.obj()->valAt(k); Spec s;
                s.min = a.at(0).num(); s.max = a.at(1).num(); s.def = a.at(2).num(); s.unit = std::string(a.at(3).str()); s.log = a.at(4).num() != 0; s.known = true;
                m[keyText(p.obj()->keyAt(k))] = s;
            }
        }
        return true;
    }
    const Spec* find(std::string_view type, std::string_view key) const {
        auto t = specs_.find(std::string(type)); if (t == specs_.end()) return nullptr;
        auto k = t->second.find(std::string(key)); return k == t->second.end() ? nullptr : &k->second;
    }
    size_t types() const { return specs_.size(); }
private:
    std::unordered_map<std::string, std::unordered_map<std::string, Spec>> specs_;
};

struct ParamEntry {
    std::string id;                 // registry id (PAREG)
    std::string owner;              // id of the object holding the value ("" = the song)
    std::vector<KeyId> keyPath;     // from the owner to the number
    Spec spec;
    // engine target (pmap)
    uint32_t h = 0;
    std::string n, k, key, from;    // node ("@master" for the master), kind (vol, pan, gain, fx, inst, send), key, sending track
    int32_t i = -1;                 // fx index in the track's chain
    bool ramp = false;
    double live = 0;                // the engine's value report (VE8) fills this; the UI draws from it
};

// knob position 0..1 <-> value (linear, or exponential for log knobs as the page's specD)
inline double specValue(const Spec& s, double n) {
    if (s.log && s.min > 0 && s.max > 0) return s.min * std::pow(s.max / s.min, n);
    return s.min + (s.max - s.min) * n;
}
inline double specNorm(const Spec& s, double v) {
    double n = (s.log && s.min > 0 && s.max > 0 && v > 0) ? std::log(v / s.min) / std::log(s.max / s.min) : (s.max != s.min ? (v - s.min) / (s.max - s.min) : 0);
    return n < 0 ? 0 : n > 1 ? 1 : n;
}

class Params {
public:
    Params(Store& st, Signals& sig, const FxTable& table) : st_(st), sig_(sig), table_(table) {
        build();
        token_ = sig.onAny([this](const ChangeSet& cs) { if (structural(cs)) build(); });
    }
    ~Params() { sig_.off(token_); }
    Params(const Params&) = delete;
    Params& operator=(const Params&) = delete;

    uint32_t gen() const { return gen_; }
    const std::vector<ParamEntry>& entries() const { return list_; }
    const ParamEntry* find(std::string_view id) const { auto it = byId_.find(std::string(id)); return it == byId_.end() ? nullptr : &list_[it->second]; }
    ParamEntry* find(std::string_view id) { auto it = byId_.find(std::string(id)); return it == byId_.end() ? nullptr : &list_[it->second]; }

    // the base value in the current song (nan when the place is gone)
    double value(const ParamEntry& e) const {
        Path p; if (!sig_.pathOf(e.owner, p)) return std::nan("");
        for (KeyId k : e.keyPath) p.push_back(Seg::key(k));
        const Value* v = lookup(st_.root(), p);
        return v && v->isNum() ? v->num() : std::nan("");
    }

    // the pmap message's list (protocol section 13), as JSON text
    std::string pmapList() const {
        std::string o = "[";
        for (size_t x = 0; x < list_.size(); x++) {
            const ParamEntry& e = list_[x];
            if (x) o += ',';
            o += "{\"h\":" + std::to_string(e.h) + ",\"n\":"; json::writeString(o, e.n);
            o += ",\"k\":"; json::writeString(o, e.k);
            if (e.i >= 0) o += ",\"i\":" + std::to_string(e.i);
            if (!e.key.empty()) { o += ",\"key\":"; json::writeString(o, e.key); }
            if (!e.from.empty()) { o += ",\"from\":"; json::writeString(o, e.from); }
            if (e.spec.known) {
                o += ",\"map\":[";
                for (int j = 0; j < 65; j++) { if (j) o += ','; json::writeNumber(o, specValue(e.spec, j / 64.0)); }
                o += ']';
            }
            if (e.ramp) o += ",\"ramp\":1";
            o += '}';
        }
        return o + "]";
    }

    // ---- gestures: values only through the registry while held; one undo step on release
    using Sink = std::function<void(const ParamEntry&, double base, double raw)>;   // pv out (to the engine and the views)
    void setSink(Sink s) { sink_ = std::move(s); }
    class Gesture {
    public:
        Gesture(Params* p, std::string id) : p_(p), id_(std::move(id)) {}
        Gesture(Gesture&& o) noexcept : p_(o.p_), id_(std::move(o.id_)), last_(o.last_), moved_(o.moved_) { o.p_ = nullptr; }
        ~Gesture() { if (p_) end(); }
        bool move(double raw) {
            ParamEntry* e = p_ ? p_->find(id_) : nullptr;
            if (!e) return false;
            last_ = raw; moved_ = true; e->live = raw;
            if (p_->sink_) p_->sink_(*e, specNorm(e->spec, raw), raw);
            return true;
        }
        // writes the last value into the song as one step; returns false when nothing moved or the place is gone
        bool end() {
            Params* p = p_; p_ = nullptr;
            if (!p || !moved_) return false;
            ParamEntry* e = p->find(id_);
            if (!e) return false;
            Path path; if (!p->sig_.pathOf(e->owner, path)) return false;
            for (KeyId k : e->keyPath) path.push_back(Seg::key(k));
            Tx tx = p->st_.begin("Change " + id_);
            if (!tx.set(path, Value::num(last_))) return false;
            return tx.commit();
        }
    private:
        Params* p_; std::string id_; double last_ = 0; bool moved_ = false;
    };
    Gesture gesture(std::string id) { return Gesture(this, std::move(id)); }

private:
    // true when the set of knobs changes (not when a knob's value moves)
    bool structural(const ChangeSet& cs) const {
        static const KeyId kFx = key("fx"), kMfx = key("mfx"), kSends = key("sends"), kInst = key("inst"), kTracks = key("tracks"), kP = key("p"), kType = key("type");
        for (auto& c : cs.changes) {
            if (c.flags & (Change::Added | Change::Removed | Change::Moved)) {
                if (c.kind == Kind::Track || c.kind == Kind::Device || c.kind == Kind::Song) return true;
                continue;
            }
            for (KeyId k : c.keys) {
                if (c.kind == Kind::Song && (k == kTracks || k == kMfx)) return true;
                if (c.kind == Kind::Track && (k == kFx || k == kSends || k == kInst)) return true;
                if (c.kind == Kind::Device && k == kType) return true;
                if (c.kind == Kind::Device && k == kP && knobCount(c.id) != countOf(c.id)) return true;
            }
        }
        return false;
    }
    size_t countOf(const std::string& owner) const { auto it = perOwner_.find(owner); return it == perOwner_.end() ? 0 : it->second; }
    size_t knobCount(const std::string& id) const {
        Path p; if (!sig_.pathOf(id, p)) return 0;
        const Value* d = lookup(st_.root(), p); if (!d) return 0;
        Value pv = d->get("p"); if (!pv.isObj()) return 0;
        size_t n = 0; for (uint32_t k = 0; k < pv.obj()->size(); k++) if (pv.obj()->valAt(k).isNum()) n++;
        return n;
    }
    void add(ParamEntry e) { perOwner_[e.owner]++; e.h = (uint32_t)list_.size() + 1; byId_[e.id] = list_.size(); list_.push_back(std::move(e)); }
    void addFx(const Value& dev, const std::string& trackId, const std::string& node, int32_t idx) {
        std::string_view did; if (!idOf(dev, did)) return;
        std::string type(dev.get("type").str());
        Value p = dev.get("p");
        if (!p.isObj()) return;
        for (uint32_t k = 0; k < p.obj()->size(); k++) {
            if (!p.obj()->valAt(k).isNum()) continue;
            const std::string& kn = keyText(p.obj()->keyAt(k));
            ParamEntry e; e.id = "f:" + trackId + ":" + std::string(did) + ":" + kn; e.owner = std::string(did); e.keyPath = {key("p"), p.obj()->keyAt(k)};
            if (const Spec* s = table_.find(type, kn)) e.spec = *s;
            e.n = node; e.k = "fx"; e.i = idx; e.key = kn; e.ramp = true;
            add(std::move(e));
        }
    }
    void build() {
        list_.clear(); byId_.clear(); perOwner_.clear(); gen_++;
        const Value& S = st_.root();
        { ParamEntry e; e.id = "m:master"; e.owner = ""; e.keyPath = {key("master")}; e.n = "@master"; e.k = "gain"; e.spec.min = -60; e.spec.max = 6; add(std::move(e)); }
        Value mfx = S.get("mfx");
        for (uint32_t j = 0; j < mfx.size(); j++) addFx(mfx.at(j), "@master", "@master", (int32_t)j);
        Value tracks = S.get("tracks");
        for (uint32_t t = 0; t < tracks.size(); t++) {
            Value tr = tracks.at(t); std::string_view tid; if (!idOf(tr, tid)) continue;
            std::string T(tid);
            { ParamEntry e; e.id = "t:" + T + ":vol"; e.owner = T; e.keyPath = {key("vol")}; e.n = T; e.k = "vol"; e.spec.min = 0; e.spec.max = 2; add(std::move(e)); }
            { ParamEntry e; e.id = "t:" + T + ":pan"; e.owner = T; e.keyPath = {key("pan")}; e.n = T; e.k = "pan"; e.spec.min = -1; e.spec.max = 1; add(std::move(e)); }
            Value sends = tr.get("sends");
            if (sends.isObj()) for (uint32_t k = 0; k < sends.obj()->size(); k++) {
                if (!sends.obj()->valAt(k).isNum()) continue;
                const std::string& ret = keyText(sends.obj()->keyAt(k));
                ParamEntry e; e.id = "t:" + T + ":sd-" + ret; e.owner = T; e.keyPath = {key("sends"), sends.obj()->keyAt(k)}; e.n = ret; e.k = "send"; e.from = T; e.spec.min = 0; e.spec.max = 1;
                add(std::move(e));
            }
            Value fx = tr.get("fx");
            for (uint32_t j = 0; j < fx.size(); j++) addFx(fx.at(j), T, T, (int32_t)j);
            Value inst = tr.get("inst");
            if (inst.isObj()) for (uint32_t k = 0; k < inst.obj()->size(); k++) {
                if (!inst.obj()->valAt(k).isNum()) continue;
                const std::string& kn = keyText(inst.obj()->keyAt(k));
                ParamEntry e; e.id = "i:" + T + ":" + kn; e.owner = T; e.keyPath = {key("inst"), inst.obj()->keyAt(k)}; e.n = T; e.k = "inst"; e.key = kn;
                add(std::move(e));
            }
        }
    }
    Store& st_; Signals& sig_; const FxTable& table_;
    size_t token_ = 0;
    uint32_t gen_ = 0;
    std::vector<ParamEntry> list_;
    std::unordered_map<std::string, size_t> byId_;
    std::unordered_map<std::string, size_t> perOwner_;
    Sink sink_;
};

}  // namespace fm
