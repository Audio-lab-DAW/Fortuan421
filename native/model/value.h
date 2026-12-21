// Fortuan song model (task NUI stage 2, T1): immutable JSON-shaped values with shared parts.
//
// A song is a tree of Values. Strings, arrays and objects are immutable once built and reference counted (atomic, so a
// root can be handed to another thread and read there without locks). An edit never changes a node: it builds new
// nodes along the path it touched and shares everything else (ops.h). Equal pointers mean equal content, which makes
// change finding, undo and incremental saving cheap.
//
// Objects keep the key order JSON.parse gives in the page: keys that are canonical array indexes ("0" to "4294967294",
// no leading zero) first in number order, then the others in insertion order. Every builder here keeps that rule, so
// writing a tree gives the same bytes as JSON.stringify of the page's object.
//
// Keys are interned (KeyId). Objects with the same keys in the same order share one Shape. Shapes and keys live for
// the life of the process (append-only tables, readable from any thread).
// Design: docs/native-ui/song-model.md, sections 4 and 11.
#pragma once
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <new>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace fm {

using KeyId = uint32_t;
constexpr KeyId kNoKey = 0xFFFFFFFFu;
constexpr uint32_t kNotIndex = 0xFFFFFFFFu;

// ---------------------------------------------------------------- interned keys
// Append-only: a key's text never moves once interned, so keyText() needs no lock.
class Keys {
public:
    static Keys& get() { static Keys* k = new Keys; return *k; }   // never destroyed: keys live for the process
    KeyId intern(std::string_view s) {
        std::lock_guard<std::mutex> g(mu_);
        auto it = map_.find(s);
        if (it != map_.end()) return it->second;
        uint32_t id = count_.load(std::memory_order_relaxed);
        uint32_t chunk = id >> kChunkBits, slot = id & (kChunkSize - 1);
        if (chunk >= kMaxChunks) abort();   // 268 million distinct keys: a bug, not a song
        if (!chunks_[chunk].load(std::memory_order_relaxed)) chunks_[chunk].store(new Entry[kChunkSize], std::memory_order_release);
        Entry& e = chunks_[chunk].load(std::memory_order_relaxed)[slot];
        e.text = new std::string(s);
        e.index = indexOf(s);
        map_.emplace(std::string_view(*e.text), id);
        count_.store(id + 1, std::memory_order_release);
        return id;
    }
    // KeyId of an already interned key, or kNoKey (does not intern)
    KeyId find(std::string_view s) {
        std::lock_guard<std::mutex> g(mu_);
        auto it = map_.find(s);
        return it == map_.end() ? kNoKey : it->second;
    }
    const std::string& text(KeyId id) const { return *entry(id).text; }
    uint32_t index(KeyId id) const { return entry(id).index; }   // the array index the key spells, or kNotIndex
    uint32_t count() const { return count_.load(std::memory_order_acquire); }

    // "0".."4294967294" without a leading zero: JSON.parse puts these first, in number order
    static uint32_t indexOf(std::string_view s) {
        if (s.empty() || s.size() > 10) return kNotIndex;
        if (s.size() > 1 && s[0] == '0') return kNotIndex;
        uint64_t v = 0;
        for (char c : s) { if (c < '0' || c > '9') return kNotIndex; v = v * 10 + (uint64_t)(c - '0'); }
        return v <= 4294967294ull ? (uint32_t)v : kNotIndex;
    }

private:
    struct Entry { const std::string* text = nullptr; uint32_t index = kNotIndex; };
    static constexpr uint32_t kChunkBits = 12, kChunkSize = 1u << kChunkBits, kMaxChunks = 1u << 16;
    const Entry& entry(KeyId id) const { return chunks_[id >> kChunkBits].load(std::memory_order_acquire)[id & (kChunkSize - 1)]; }
    Keys() { for (auto& c : chunks_) c.store(nullptr, std::memory_order_relaxed); }
    std::mutex mu_;
    std::unordered_map<std::string_view, KeyId> map_;
    std::atomic<uint32_t> count_{0};
    std::atomic<Entry*> chunks_[kMaxChunks];
};
inline KeyId key(std::string_view s) { return Keys::get().intern(s); }
inline const std::string& keyText(KeyId k) { return Keys::get().text(k); }

// ---------------------------------------------------------------- shapes
// The ordered key list of an object. Interned: the same key list gives the same Shape pointer.
struct Shape {
    uint32_t n = 0;
    uint32_t tableMask = 0;          // n > 8: open-addressing table of slot+1 by KeyId
    const KeyId* keys = nullptr;
    const uint32_t* table = nullptr;
    int slot(KeyId k) const {
        if (!tableMask) { for (uint32_t i = 0; i < n; i++) if (keys[i] == k) return (int)i; return -1; }
        uint32_t h = (k * 2654435761u) & tableMask;
        while (table[h]) { if (keys[table[h] - 1] == k) return (int)(table[h] - 1); h = (h + 1) & tableMask; }
        return -1;
    }
};

class Shapes {
public:
    static Shapes& get() { static Shapes* s = new Shapes; return *s; }   // never destroyed: shapes live for the process
    const Shape* of(const KeyId* keys, uint32_t n) {
        if (n == 0) return &empty_;
        std::string sig((const char*)keys, n * sizeof(KeyId));
        std::lock_guard<std::mutex> g(mu_);
        auto it = map_.find(sig);
        if (it != map_.end()) return it->second;
        Shape* s = new Shape;
        s->n = n;
        KeyId* ks = new KeyId[n];
        memcpy(ks, keys, n * sizeof(KeyId));
        s->keys = ks;
        if (n > 8) {
            uint32_t cap = 16; while (cap < n * 2) cap <<= 1;
            uint32_t* t = new uint32_t[cap]();
            for (uint32_t i = 0; i < n; i++) { uint32_t h = (ks[i] * 2654435761u) & (cap - 1); while (t[h]) h = (h + 1) & (cap - 1); t[h] = i + 1; }
            s->table = t; s->tableMask = cap - 1;
        }
        map_.emplace(std::move(sig), s);
        count_++;
        return s;
    }
    size_t count() { std::lock_guard<std::mutex> g(mu_); return count_; }
    const Shape* empty() const { return &empty_; }
private:
    std::mutex mu_;
    std::unordered_map<std::string, const Shape*> map_;
    size_t count_ = 0;
    Shape empty_;
};

// ---------------------------------------------------------------- values
struct StrRep; struct ArrRep; struct ObjRep;

class Value {
public:
    enum Tag : uint8_t { Null, False, True, Num, Str, Arr, Obj };

    Value() : tag_(Null) { u_.n = 0; }
    static Value null() { return Value(); }
    static Value boolean(bool b) { Value v; v.tag_ = b ? True : False; return v; }
    static Value num(double d) { Value v; v.tag_ = Num; v.u_.n = d; return v; }
    static Value str(std::string_view s);
    Value(const Value& o) : tag_(o.tag_), u_(o.u_) { retain(); }
    Value(Value&& o) noexcept : tag_(o.tag_), u_(o.u_) { o.tag_ = Null; o.u_.n = 0; }
    Value& operator=(const Value& o) { if (this != &o) { o.retain(); release(); tag_ = o.tag_; u_ = o.u_; } return *this; }
    Value& operator=(Value&& o) noexcept { if (this != &o) { release(); tag_ = o.tag_; u_ = o.u_; o.tag_ = Null; o.u_.n = 0; } return *this; }
    ~Value() { release(); }

    Tag tag() const { return tag_; }
    bool isNull() const { return tag_ == Null; }
    bool isBool() const { return tag_ == False || tag_ == True; }
    bool isNum() const { return tag_ == Num; }
    bool isStr() const { return tag_ == Str; }
    bool isArr() const { return tag_ == Arr; }
    bool isObj() const { return tag_ == Obj; }
    bool boolean() const { return tag_ == True; }
    double num() const { return tag_ == Num ? u_.n : 0; }
    std::string_view str() const;
    const ArrRep* arr() const { return tag_ == Arr ? u_.a : nullptr; }
    const ObjRep* obj() const { return tag_ == Obj ? u_.o : nullptr; }

    // the node pointer (null for scalars): equal pointers mean the same immutable node
    const void* node() const { return tag_ >= Str ? (const void*)u_.s : nullptr; }
    bool sameNode(const Value& o) const { return tag_ == o.tag_ && (tag_ >= Str ? u_.s == o.u_.s : (tag_ != Num || memcmp(&u_.n, &o.u_.n, 8) == 0)); }

    // object and array access (null Value when absent or the wrong kind)
    size_t size() const;
    Value at(size_t i) const;
    const Value* find(KeyId k) const;
    const Value* find(std::string_view k) const { KeyId id = Keys::get().find(k); return id == kNoKey ? nullptr : find(id); }
    Value get(std::string_view k) const { const Value* v = find(k); return v ? *v : Value(); }

    // adopt a rep with its reference already counted
    static Value adoptStr(const StrRep* s) { Value v; v.tag_ = Str; v.u_.s = s; return v; }
    static Value adoptArr(const ArrRep* a) { Value v; v.tag_ = Arr; v.u_.a = a; return v; }
    static Value adoptObj(const ObjRep* o) { Value v; v.tag_ = Obj; v.u_.o = o; return v; }

private:
    void retain() const;
    void release();
    Tag tag_;
    union U { double n; const StrRep* s; const ArrRep* a; const ObjRep* o; } u_;
};
static_assert(sizeof(Value) == 16, "Value is 16 bytes");

struct StrRep {
    mutable std::atomic<uint32_t> rc;
    uint32_t len;
    char chars[1];
    static const StrRep* make(std::string_view s) {
        void* m = ::operator new(sizeof(StrRep) + s.size());   // chars[1] already holds the terminating zero
        StrRep* r = new (m) StrRep;
        r->rc.store(1, std::memory_order_relaxed);
        r->len = (uint32_t)s.size();
        memcpy(r->chars, s.data(), s.size());
        r->chars[s.size()] = 0;
        return r;
    }
private:
    StrRep() {}
};

struct ArrRep {
    mutable std::atomic<uint32_t> rc;
    uint32_t n;
    Value* vals() { return reinterpret_cast<Value*>(this + 1); }
    const Value* vals() const { return reinterpret_cast<const Value*>(this + 1); }
    // n uninitialised slots: the caller placement-news every one
    static ArrRep* alloc(uint32_t n) {
        void* m = ::operator new(sizeof(ArrRep) + (size_t)n * sizeof(Value));
        ArrRep* r = new (m) ArrRep;
        r->rc.store(1, std::memory_order_relaxed);
        r->n = n;
        return r;
    }
    static void destroy(const ArrRep* r) {
        ArrRep* w = const_cast<ArrRep*>(r);
        for (uint32_t i = 0; i < w->n; i++) w->vals()[i].~Value();
        w->~ArrRep();
        ::operator delete(w);
    }
private:
    ArrRep() {}
};
static_assert(sizeof(ArrRep) % alignof(Value) == 0, "array header keeps values aligned");

struct ObjRep {
    mutable std::atomic<uint32_t> rc;
    const Shape* shape;
    Value* vals() { return reinterpret_cast<Value*>(this + 1); }
    const Value* vals() const { return reinterpret_cast<const Value*>(this + 1); }
    uint32_t size() const { return shape->n; }
    KeyId keyAt(uint32_t i) const { return shape->keys[i]; }
    const Value& valAt(uint32_t i) const { return vals()[i]; }
    static ObjRep* alloc(const Shape* s) {
        void* m = ::operator new(sizeof(ObjRep) + (size_t)s->n * sizeof(Value));
        ObjRep* r = new (m) ObjRep;
        r->rc.store(1, std::memory_order_relaxed);
        r->shape = s;
        return r;
    }
    static void destroy(const ObjRep* r) {
        ObjRep* w = const_cast<ObjRep*>(r);
        for (uint32_t i = 0; i < w->shape->n; i++) w->vals()[i].~Value();
        w->~ObjRep();
        ::operator delete(w);
    }
private:
    ObjRep() {}
};
static_assert(sizeof(ObjRep) % alignof(Value) == 0, "object header keeps values aligned");

inline Value Value::str(std::string_view s) { return adoptStr(StrRep::make(s)); }
inline std::string_view Value::str() const { return tag_ == Str ? std::string_view(u_.s->chars, u_.s->len) : std::string_view(); }
inline void Value::retain() const {
    if (tag_ == Str) u_.s->rc.fetch_add(1, std::memory_order_relaxed);
    else if (tag_ == Arr) u_.a->rc.fetch_add(1, std::memory_order_relaxed);
    else if (tag_ == Obj) u_.o->rc.fetch_add(1, std::memory_order_relaxed);
}
inline void Value::release() {
    if (tag_ == Str) { if (u_.s->rc.fetch_sub(1, std::memory_order_acq_rel) == 1) { const StrRep* s = u_.s; ::operator delete(const_cast<StrRep*>(s)); } }
    else if (tag_ == Arr) { if (u_.a->rc.fetch_sub(1, std::memory_order_acq_rel) == 1) ArrRep::destroy(u_.a); }
    else if (tag_ == Obj) { if (u_.o->rc.fetch_sub(1, std::memory_order_acq_rel) == 1) ObjRep::destroy(u_.o); }
    tag_ = Null;
}
inline size_t Value::size() const { return tag_ == Arr ? u_.a->n : tag_ == Obj ? u_.o->size() : 0; }
inline Value Value::at(size_t i) const { return tag_ == Arr && i < u_.a->n ? u_.a->vals()[i] : Value(); }
inline const Value* Value::find(KeyId k) const {
    if (tag_ != Obj) return nullptr;
    int s = u_.o->shape->slot(k);
    return s < 0 ? nullptr : &u_.o->vals()[s];
}

// ---------------------------------------------------------------- building
// Arrays from a vector of values.
inline Value makeArr(std::vector<Value>&& xs) {
    ArrRep* r = ArrRep::alloc((uint32_t)xs.size());
    for (size_t i = 0; i < xs.size(); i++) new (&r->vals()[i]) Value(std::move(xs[i]));
    return Value::adoptArr(r);
}
inline Value emptyArr() { return makeArr({}); }

// Objects: add keys in any order; build() applies the JSON.parse order rule. A repeated key keeps its first place and
// takes the last value (JSON.parse's behaviour).
class ObjBuilder {
public:
    ObjBuilder() {}
    explicit ObjBuilder(size_t reserve) { kv_.reserve(reserve); }
    void set(KeyId k, Value v) {
        if (kv_.size() < 32) {                                    // small objects: linear is fastest
            for (auto& e : kv_) if (e.first == k) { e.second = std::move(v); return; }
            kv_.emplace_back(k, std::move(v));
            return;
        }
        if (pos_.empty()) for (size_t i = 0; i < kv_.size(); i++) pos_.emplace(kv_[i].first, i);
        auto it = pos_.find(k);
        if (it != pos_.end()) { kv_[it->second].second = std::move(v); return; }
        pos_.emplace(k, kv_.size());
        kv_.emplace_back(k, std::move(v));
    }
    void setFast(KeyId k, Value v) { kv_.emplace_back(k, std::move(v)); }   // the caller knows k is new
    bool has(KeyId k) const { for (auto& e : kv_) if (e.first == k) return true; return false; }
    size_t size() const { return kv_.size(); }
    Value build() {
        auto& K = Keys::get();
        bool anyIdx = false;
        for (auto& e : kv_) if (K.index(e.first) != kNotIndex) { anyIdx = true; break; }
        if (anyIdx) {
            std::vector<std::pair<KeyId, Value>> idx, rest;
            for (auto& e : kv_) (K.index(e.first) != kNotIndex ? idx : rest).push_back(std::move(e));
            std::stable_sort(idx.begin(), idx.end(), [&](const auto& a, const auto& b) { return K.index(a.first) < K.index(b.first); });
            kv_.clear();
            for (auto& e : idx) kv_.push_back(std::move(e));
            for (auto& e : rest) kv_.push_back(std::move(e));
        }
        std::vector<KeyId> keys(kv_.size());
        for (size_t i = 0; i < kv_.size(); i++) keys[i] = kv_[i].first;
        const Shape* s = Shapes::get().of(keys.data(), (uint32_t)keys.size());
        ObjRep* r = ObjRep::alloc(s);
        for (size_t i = 0; i < kv_.size(); i++) new (&r->vals()[i]) Value(std::move(kv_[i].second));
        kv_.clear(); pos_.clear();
        return Value::adoptObj(r);
    }
private:
    std::vector<std::pair<KeyId, Value>> kv_;
    std::unordered_map<KeyId, size_t> pos_;
};
inline Value emptyObj() { return ObjBuilder().build(); }

// ---------------------------------------------------------------- path copy: new nodes, old ones shared
// An object with key k set to v (added at its JSON.parse place when new).
inline Value objWith(const Value& o, KeyId k, Value v) {
    const ObjRep* r = o.obj();
    if (!r) { ObjBuilder b; b.set(k, std::move(v)); return b.build(); }
    int s = r->shape->slot(k);
    if (s >= 0) {
        ObjRep* n = ObjRep::alloc(r->shape);
        for (uint32_t i = 0; i < r->size(); i++) new (&n->vals()[i]) Value(i == (uint32_t)s ? std::move(v) : r->valAt(i));
        return Value::adoptObj(n);
    }
    ObjBuilder b(r->size() + 1);
    for (uint32_t i = 0; i < r->size(); i++) b.setFast(r->keyAt(i), r->valAt(i));
    b.setFast(k, std::move(v));
    return b.build();
}
inline Value objWithout(const Value& o, KeyId k) {
    const ObjRep* r = o.obj();
    if (!r) return o;
    ObjBuilder b(r->size());
    for (uint32_t i = 0; i < r->size(); i++) if (r->keyAt(i) != k) b.setFast(r->keyAt(i), r->valAt(i));
    return b.build();
}
inline Value arrWith(const Value& a, size_t i, Value v) {
    const ArrRep* r = a.arr();
    ArrRep* n = ArrRep::alloc(r->n);
    for (uint32_t k = 0; k < r->n; k++) new (&n->vals()[k]) Value(k == i ? std::move(v) : r->vals()[k]);
    return Value::adoptArr(n);
}
inline Value arrInserted(const Value& a, size_t i, Value v) {
    const ArrRep* r = a.arr();
    uint32_t len = r ? r->n : 0;
    ArrRep* n = ArrRep::alloc(len + 1);
    for (uint32_t k = 0, j = 0; k <= len; k++) new (&n->vals()[k]) Value(k == i ? std::move(v) : r->vals()[j++]);
    return Value::adoptArr(n);
}
inline Value arrRemoved(const Value& a, size_t i) {
    const ArrRep* r = a.arr();
    ArrRep* n = ArrRep::alloc(r->n - 1);
    for (uint32_t k = 0, j = 0; k < r->n; k++) if (k != i) new (&n->vals()[j++]) Value(r->vals()[k]);
    return Value::adoptArr(n);
}

// ---------------------------------------------------------------- equality and size
// -0 equals 0 (JSON cannot tell them apart). Shared nodes compare in one step.
inline bool equal(const Value& x, const Value& y) {
    if (x.tag() != y.tag()) return false;
    switch (x.tag()) {
        case Value::Null: case Value::False: case Value::True: return true;
        case Value::Num: return x.num() == y.num();
        case Value::Str: return x.node() == y.node() || x.str() == y.str();
        case Value::Arr: {
            if (x.node() == y.node()) return true;
            const ArrRep* a = x.arr(); const ArrRep* b = y.arr();
            if (a->n != b->n) return false;
            for (uint32_t i = 0; i < a->n; i++) if (!equal(a->vals()[i], b->vals()[i])) return false;
            return true;
        }
        case Value::Obj: {
            if (x.node() == y.node()) return true;
            const ObjRep* a = x.obj(); const ObjRep* b = y.obj();
            if (a->size() != b->size()) return false;
            if (a->shape == b->shape) { for (uint32_t i = 0; i < a->size(); i++) if (!equal(a->valAt(i), b->valAt(i))) return false; return true; }
            for (uint32_t i = 0; i < a->size(); i++) { const Value* w = y.find(a->keyAt(i)); if (!w || !equal(a->valAt(i), *w)) return false; }
            return true;
        }
    }
    return false;
}

// Bytes a value holds on its own (shared nodes counted each time they are reached; for budgets, not for accounting).
inline size_t approxBytes(const Value& v) {
    switch (v.tag()) {
        case Value::Str: return sizeof(StrRep) + v.str().size();
        case Value::Arr: { size_t n = sizeof(ArrRep) + v.size() * sizeof(Value); for (uint32_t i = 0; i < v.arr()->n; i++) n += approxBytes(v.arr()->vals()[i]) ; return n; }
        case Value::Obj: { size_t n = sizeof(ObjRep) + v.size() * sizeof(Value); for (uint32_t i = 0; i < v.obj()->size(); i++) n += approxBytes(v.obj()->valAt(i)); return n; }
        default: return 0;
    }
}

}  // namespace fm
