// Fortuan song model (task NUI stage 2, T3): change signals and the id index.
//
// After each commit, amend, undo or redo the old root is compared with the new one where their pointers differ, and
// one ChangeSet says which objects changed. Objects with identity are those with a string "id" (tracks, clips,
// devices, sections, modulators, envelope layers, archive entries, ...) plus the song itself (id ""). A change inside
// an object without an id (a note, an envelope point, a device's "p") is reported on the nearest owner with an id,
// with the key under the owner that holds it. Exact rule (checked by the test): an object is reported when its own
// text changed, its own text being the object written out with every nested object that has an id replaced by that id;
// or when it was added, removed or moved to another owner.
// Subscriptions run on the writing thread at the end of the commit, each subscriber once.
// The index (id -> owner and place) is updated from change sets (only added, removed and moved objects); it is
// built by a full walk only on load.
#pragma once
#include "store.h"
#include <algorithm>
#include <functional>
#include <unordered_map>
#include <unordered_set>

namespace fm {

enum class Kind : uint8_t {
#define KIND(K) K,
#include "schema.def"
};
inline const char* kindName(Kind k) {
    switch (k) {
#define KIND(K) case Kind::K: return #K;
#include "schema.def"
    }
    return "?";
}
// the kind of objects held in an array under key k
inline Kind listKind(KeyId k) {
    static const std::vector<std::pair<KeyId, Kind>> table = [] {
        std::vector<std::pair<KeyId, Kind>> t;
#define LIST(K, keyName) t.emplace_back(key(keyName), Kind::K);
#include "schema.def"
        return t;
    }();
    for (auto& e : table) if (e.first == k) return e.second;
    return Kind::Other;
}

inline KeyId kIdKey() { static const KeyId k = key("id"); return k; }
// the object's id when it has a string one
inline bool idOf(const Value& v, std::string_view& out) {
    const Value* x = v.find(kIdKey());
    if (!x || !x->isStr()) return false;
    out = x->str(); return true;
}
inline bool hasId(const Value& v) { std::string_view s; return v.isObj() && idOf(v, s); }

struct Change {
    enum : uint8_t { Changed = 1, Added = 2, Removed = 4, Moved = 8, Children = 16 };
    std::string id;                    // "" = the song
    Kind kind = Kind::Other;
    uint8_t flags = 0;                 // Moved: now under another owner or key; Children: a list of objects with ids changed (adds, removes, order)
    std::vector<KeyId> keys;           // own keys whose value changed (for a deeper change: the key under this object that holds it)
    int32_t first = -1, last = -1;     // a changed array of plain values (notes): first and last changed index of the first such array
    bool has(KeyId k) const { return std::find(keys.begin(), keys.end(), k) != keys.end(); }
};
struct ChangeSet {
    Store::Cause cause = Store::Cause::Edit;
    std::vector<Change> changes;
    const Change* find(std::string_view id) const { for (auto& c : changes) if (c.id == id) return &c; return nullptr; }
    bool empty() const { return changes.empty(); }
};

// ---------------------------------------------------------------- the id index
struct IndexEntry {
    std::string owner;                 // id of the owner ("" = the song)
    Path rel;                          // from the owner to the array that holds the object (inList) or to the object itself
    bool inList = false;
    Kind kind = Kind::Other;
};

class Index {
public:
    void build(const Value& root) { map_.clear(); walk(root, "", Path(), Kind::Song); }
    const IndexEntry* find(std::string_view id) const { auto it = map_.find(std::string(id)); return it == map_.end() ? nullptr : &it->second; }
    size_t size() const { return map_.size(); }
    // the path of an object in root (empty Path for the song); false when the id is unknown
    bool pathOf(const Value& root, std::string_view id, Path& out) const {
        out.clear();
        if (id.empty()) return true;
        return resolve(root, id, out, 0);
    }
    const Value* nodeOf(const Value& root, std::string_view id) const { Path p; if (!pathOf(root, id, p)) return nullptr; return lookup(root, p); }

    // index every object with an id inside v (v itself included when it has one); owner = id of the object holding v
    void addTree(const Value& v, const std::string& owner, const Path& rel, bool inList, Kind kind) {
        std::string_view id;
        if (v.isObj() && idOf(v, id)) {
            IndexEntry e; e.owner = owner; e.rel = rel; e.inList = inList; e.kind = kind;
            std::string sid(id);
            map_[sid] = std::move(e);
            walk(v, sid, Path(), kind);
        } else walk(v, owner, rel, kind);
    }
    void removeTree(const Value& v) {
        std::string_view id;
        if (v.isObj() && idOf(v, id)) map_.erase(std::string(id));
        forChildren(v, [&](const Value& c) { removeTree(c); });
    }

private:
    template <class F> static void forChildren(const Value& v, F f) {
        if (const ArrRep* a = v.arr()) for (uint32_t i = 0; i < a->n; i++) f(a->vals()[i]);
        else if (const ObjRep* o = v.obj()) for (uint32_t i = 0; i < o->size(); i++) f(o->valAt(i));
    }
    // index the objects with ids below v (not v itself); owner owns v, rel leads from owner to v
    void walk(const Value& v, const std::string& owner, const Path& rel, Kind) {
        if (const ObjRep* o = v.obj()) {
            for (uint32_t i = 0; i < o->size(); i++) {
                const Value& c = o->valAt(i);
                if (!c.isObj() && !c.isArr()) continue;
                Path r = rel; r.push_back(Seg::key(o->keyAt(i)));
                if (c.isArr()) {
                    Kind k = listKind(o->keyAt(i));
                    const ArrRep* a = c.arr();
                    for (uint32_t j = 0; j < a->n; j++) {
                        const Value& x = a->vals()[j];
                        if (hasId(x)) addTree(x, owner, r, true, k);
                        else if (x.isObj() || x.isArr()) { Path r2 = r; r2.push_back(Seg::idx(j)); walk(x, owner, r2, k); }
                    }
                } else if (hasId(c)) addTree(c, owner, r, false, Kind::Other);
                else walk(c, owner, r, Kind::Other);
            }
        } else if (const ArrRep* a = v.arr()) {
            for (uint32_t j = 0; j < a->n; j++) {
                const Value& x = a->vals()[j];
                if (hasId(x)) addTree(x, owner, rel, true, Kind::Other);
                else if (x.isObj() || x.isArr()) { Path r2 = rel; r2.push_back(Seg::idx(j)); walk(x, owner, r2, Kind::Other); }
            }
        }
    }
    bool resolve(const Value& root, std::string_view id, Path& out, int depth) const {
        if (depth > 64) return false;
        auto it = map_.find(std::string(id));
        if (it == map_.end()) return false;
        const IndexEntry& e = it->second;
        if (!e.owner.empty() && !resolve(root, e.owner, out, depth + 1)) return false;
        for (auto& s : e.rel) out.push_back(s);
        if (!e.inList) return true;
        const Value* arr = lookup(root, out);
        if (!arr || !arr->isArr()) return false;
        const ArrRep* a = arr->arr();
        for (uint32_t i = 0; i < a->n; i++) { std::string_view x; if (a->vals()[i].isObj() && idOf(a->vals()[i], x) && x == id) { out.push_back(Seg::idx(i)); return true; } }
        return false;
    }
    std::unordered_map<std::string, IndexEntry> map_;
};

// ---------------------------------------------------------------- the diff
class Differ {
public:
    ChangeSet run(const Value& before, const Value& after, Store::Cause cause) {
        cs_ = ChangeSet(); cs_.cause = cause; pos_.clear();
        if (!before.sameNode(after)) objPair(before, after, "", Kind::Song);
        // an object that went away in one place and came in another moved: compare its two versions (this can find
        // more moves inside); objects inside one that only went away or only came are reported too
        std::unordered_map<std::string_view, size_t> gonePos;
        size_t scanned = 0;
        auto scanGone = [&] { for (; scanned < removed.size(); scanned++) { std::string_view id; idOf(removed[scanned].node, id); gonePos.emplace(id, scanned); } };
        scanGone();
        std::unordered_set<std::string_view> moved;
        for (size_t i = 0; i < added.size(); i++) {
            std::string_view id; idOf(added[i].node, id);
            auto it = gonePos.find(id);
            if (it == gonePos.end()) continue;
            moved.insert(id);
            Value a = removed[it->second].node, b = added[i].node;   // copies: the vectors may grow
            objPair(a, b, id, added[i].kind);
            scanGone();
        }
        for (auto& p : removed) { std::string_view id; idOf(p.node, id); if (!moved.count(id)) nested(p.node, Change::Removed); }
        for (auto& p : added) { std::string_view id; idOf(p.node, id); if (!moved.count(id)) nested(p.node, Change::Added); }
        return std::move(cs_);
    }
    // what was added and removed (with their places), for the index
    struct Place { Value node; std::string owner; Path rel; bool inList; Kind kind; };
    std::vector<Place> added, removed;
    void clearPlaces() { added.clear(); removed.clear(); }

private:
    ChangeSet cs_;
    std::unordered_map<std::string, size_t> pos_;
    Change& entry(std::string_view id, Kind kind) {
        auto it = pos_.find(std::string(id));
        if (it != pos_.end()) return cs_.changes[it->second];
        Change c; c.id = std::string(id); c.kind = kind;
        pos_.emplace(c.id, cs_.changes.size());
        cs_.changes.push_back(std::move(c));
        return cs_.changes.back();
    }
    void ownChange(std::string_view owner, Kind kind, KeyId k) {
        Change& c = entry(owner, kind);
        c.flags |= Change::Changed;
        if (!c.has(k)) c.keys.push_back(k);
    }
    void gone(const Value& v, const std::string& owner, const Path& rel, bool inList, Kind kind) {
        std::string_view id; idOf(v, id);
        Change& c = entry(id, kind); c.flags |= Change::Removed;
        removed.push_back({v, owner, rel, inList, kind});
    }
    void came(const Value& v, const std::string& owner, const Path& rel, bool inList, Kind kind) {
        std::string_view id; idOf(v, id);
        Change& c = entry(id, kind); c.flags |= Change::Added;
        added.push_back({v, owner, rel, inList, kind});
    }
    // two versions of the object with id (both have it, or both are the song)
    void objPair(const Value& a, const Value& b, std::string_view id, Kind kind) {
        if (a.sameNode(b)) return;
        std::string owner(id);
        const ObjRep* x = a.obj(); const ObjRep* y = b.obj();
        // keys of b in order, then keys only in a
        for (uint32_t i = 0; i < y->size(); i++) {
            KeyId k = y->keyAt(i);
            const Value* av = a.find(k);
            const Value& bv = y->valAt(i);
            if (av && av->sameNode(bv)) continue;
            Path rel{Seg::key(k)};
            if (inner(av, &bv, owner, kind, rel, k)) ownChange(owner, kind, k);
        }
        for (uint32_t i = 0; i < x->size(); i++) {
            KeyId k = x->keyAt(i);
            if (b.find(k)) continue;
            Path rel{Seg::key(k)};
            inner(&x->valAt(i), nullptr, owner, kind, rel, k);
            ownChange(owner, kind, k);
        }
    }
    // a value under an owner changed from a to b (either may be missing); returns true when the owner's own text changed.
    // Objects with ids inside are reported on their own.
    bool inner(const Value* a, const Value* b, const std::string& owner, Kind ownerKind, const Path& rel, KeyId topKey) {
        if (a && b && a->sameNode(*b)) return false;
        std::string_view ia, ib;
        bool aId = a && a->isObj() && idOf(*a, ia), bId = b && b->isObj() && idOf(*b, ib);
        if (aId || bId) {                                     // an object with identity held directly (not in a list)
            if (aId && bId && ia == ib) { objPair(*a, *b, ia, Kind::Other); return false; }
            if (aId) gone(*a, owner, rel, false, Kind::Other); else if (a) dropInner(*a, owner, rel);
            if (bId) came(*b, owner, rel, false, Kind::Other); else if (b) addInner(*b, owner, rel);
            return true;
        }
        if (a && b && !a->isObj() && !a->isArr() && equal(*a, *b)) return false;   // a new node with the same text
        if (!a || !b || a->tag() != b->tag() || (!a->isObj() && !a->isArr())) {
            if (a) dropInner(*a, owner, rel);
            if (b) addInner(*b, owner, rel);
            return true;
        }
        if (a->isObj()) {
            bool own = false;
            const ObjRep* y = b->obj(); const ObjRep* x = a->obj();
            for (uint32_t i = 0; i < y->size(); i++) {
                const Value* av = a->find(y->keyAt(i));
                if (av && av->sameNode(y->valAt(i))) continue;
                Path r = rel; r.push_back(Seg::key(y->keyAt(i)));
                own |= inner(av, &y->valAt(i), owner, ownerKind, r, topKey);
            }
            for (uint32_t i = 0; i < x->size(); i++) if (!b->find(x->keyAt(i))) { Path r = rel; r.push_back(Seg::key(x->keyAt(i))); inner(&x->valAt(i), nullptr, owner, ownerKind, r, topKey); own = true; }
            return own;
        }
        // arrays
        const ArrRep* x = a->arr(); const ArrRep* y = b->arr();
        bool idList = false;
        for (uint32_t i = 0; i < x->n && !idList; i++) idList = hasId(x->vals()[i]);
        for (uint32_t i = 0; i < y->n && !idList; i++) idList = hasId(y->vals()[i]);
        Kind lk = rel.back().isIndex ? Kind::Other : listKind(rel.back().k);
        if (idList) return idListPair(x, y, owner, ownerKind, rel, lk, topKey);
        // plain values (notes): index by index; when lengths differ the rest counts as changed
        bool own = false; int32_t first = -1, last = -1;
        uint32_t n = std::max(x->n, y->n);
        for (uint32_t i = 0; i < n; i++) {
            const Value* av = i < x->n ? &x->vals()[i] : nullptr;
            const Value* bv = i < y->n ? &y->vals()[i] : nullptr;
            if (av && bv && av->sameNode(*bv)) continue;
            Path r = rel; r.push_back(Seg::idx(i));
            bool ch = (av && bv) ? inner(av, bv, owner, ownerKind, r, topKey) : (av ? (dropInner(*av, owner, r), true) : (addInner(*bv, owner, r), true));
            if (ch) { own = true; if (first < 0) first = (int32_t)i; last = (int32_t)i; }
        }
        if (own) { Change& c = entry(owner, ownerKind); if (c.first < 0) { c.first = first; c.last = last; } }
        return own;
    }
    // a list whose elements have ids: matched by id; adds, removes and order changes are the owner's own change
    bool idListPair(const ArrRep* x, const ArrRep* y, const std::string& owner, Kind ownerKind, const Path& rel, Kind lk, KeyId topKey) {
        std::unordered_map<std::string_view, uint32_t> old;
        for (uint32_t i = 0; i < x->n; i++) { std::string_view id; if (x->vals()[i].isObj() && idOf(x->vals()[i], id)) old.emplace(id, i); }
        bool own = x->n != y->n;
        std::unordered_set<std::string_view> seen;
        for (uint32_t i = 0; i < y->n; i++) {
            const Value& bv = y->vals()[i];
            std::string_view id;
            if (bv.isObj() && idOf(bv, id)) {
                seen.insert(id);
                auto it = old.find(id);
                if (it == old.end()) { came(bv, owner, rel, true, lk); own = true; continue; }
                if (it->second != i) own = true;
                objPair(x->vals()[it->second], bv, id, lk);
            } else {                                          // a plain value among objects with ids
                const Value* av = i < x->n ? &x->vals()[i] : nullptr;
                Path r = rel; r.push_back(Seg::idx(i));
                if (!av || !av->sameNode(bv)) { if (av && !hasId(*av)) own |= inner(av, &bv, owner, ownerKind, r, topKey); else { addInner(bv, owner, r); own = true; } }
            }
        }
        for (uint32_t i = 0; i < x->n; i++) {
            const Value& av = x->vals()[i];
            std::string_view id;
            if (av.isObj() && idOf(av, id)) { if (!seen.count(id)) { gone(av, owner, rel, true, lk); own = true; } }
            else if (i >= y->n || hasId(y->vals()[i])) { Path r = rel; r.push_back(Seg::idx(i)); dropInner(av, owner, r); own = true; }
        }
        if (own) entry(owner, ownerKind).flags |= Change::Children;
        return own;
    }
    // objects with ids nested inside v (not v) get the flag
    void nested(const Value& v, uint8_t flag) {
        auto rec = [&](auto&& self, const Value& x, Kind k, bool top) -> void {
            if (!top && hasId(x)) { std::string_view id; idOf(x, id); entry(id, k).flags |= flag; }
            if (const ObjRep* o = x.obj()) for (uint32_t i = 0; i < o->size(); i++) {
                const Value& c = o->valAt(i);
                if (c.isArr()) { Kind lk = listKind(o->keyAt(i)); for (uint32_t j = 0; j < c.arr()->n; j++) self(self, c.arr()->vals()[j], lk, false); }
                else if (c.isObj()) self(self, c, Kind::Other, false);
            } else if (const ArrRep* a = x.arr()) for (uint32_t j = 0; j < a->n; j++) self(self, a->vals()[j], Kind::Other, false);
        };
        rec(rec, v, Kind::Other, true);
    }
    // every object with an id inside v went away / came (v has no id itself)
    void dropInner(const Value& v, const std::string& owner, const Path& rel) { scan(v, owner, rel, false); }
    void addInner(const Value& v, const std::string& owner, const Path& rel) { scan(v, owner, rel, true); }
    void scan(const Value& v, const std::string& owner, const Path& rel, bool add) {
        auto visit = [&](const Value& c, const Path& r, bool inList, Kind k) {
            if (hasId(c)) { if (add) came(c, owner, r, inList, k); else gone(c, owner, r, inList, k); }
            else scan(c, owner, r, add);
        };
        if (const ObjRep* o = v.obj()) for (uint32_t i = 0; i < o->size(); i++) { Path r = rel; r.push_back(Seg::key(o->keyAt(i))); if (o->valAt(i).isObj() || o->valAt(i).isArr()) visit(o->valAt(i), r, false, Kind::Other); }
        else if (const ArrRep* a = v.arr()) {
            Kind lk = !rel.empty() && !rel.back().isIndex ? listKind(rel.back().k) : Kind::Other;
            for (uint32_t i = 0; i < a->n; i++) {
                const Value& c = a->vals()[i];
                if (hasId(c)) visit(c, rel, true, lk);
                else if (c.isObj() || c.isArr()) { Path r = rel; r.push_back(Seg::idx(i)); scan(c, owner, r, add); }
            }
        }
    }
};

// ---------------------------------------------------------------- signals: diff + index + subscribers
class Signals {
public:
    using Fn = std::function<void(const Change&)>;
    using AnyFn = std::function<void(const ChangeSet&)>;
    explicit Signals(Store& st) : st_(st) {
        index_.build(st.root());
        token_ = st.listen([this](Store::Cause c, const Value& a, const Value& b, const std::vector<Op>&) { onStore(c, a, b); });
    }
    ~Signals() { st_.unlisten(token_); }
    Signals(const Signals&) = delete;
    Signals& operator=(const Signals&) = delete;

    size_t on(std::string id, Fn fn) { subs_.push_back({std::move(id), Kind::Other, false, std::move(fn), nullptr}); return subs_.size() - 1; }
    size_t onKind(Kind k, Fn fn) { subs_.push_back({std::string(), k, true, std::move(fn), nullptr}); return subs_.size() - 1; }
    size_t onAny(AnyFn fn) { subs_.push_back({std::string(), Kind::Other, false, nullptr, std::move(fn)}); return subs_.size() - 1; }
    void off(size_t s) { if (s < subs_.size()) subs_[s] = Sub(); }

    const Index& index() const { return index_; }
    const ChangeSet& last() const { return last_; }
    bool pathOf(std::string_view id, Path& out) const { return index_.pathOf(st_.root(), id, out); }

private:
    struct Sub { std::string id; Kind kind = Kind::Other; bool byKind = false; Fn fn; AnyFn any; };
    void onStore(Store::Cause c, const Value& before, const Value& after) {
        if (c == Store::Cause::Load) { index_.build(after); last_ = ChangeSet(); last_.cause = c; Change ch; ch.flags = Change::Changed; ch.kind = Kind::Song; last_.changes.push_back(ch); }
        else {
            diff_.clearPlaces();
            last_ = diff_.run(before, after, c);
            for (auto& p : diff_.removed) index_.removeTree(p.node);
            for (auto& p : diff_.added) index_.addTree(p.node, p.owner, p.rel, p.inList, p.kind);
            for (auto& ch : last_.changes) if ((ch.flags & Change::Added) && (ch.flags & Change::Removed)) { ch.flags &= (uint8_t)~(Change::Added | Change::Removed); ch.flags |= Change::Moved; }
            diff_.clearPlaces();
        }
        if (last_.empty()) return;
        for (auto& s : subs_) {
            if (s.any) s.any(last_);
            else if (s.fn && s.byKind) { for (auto& ch : last_.changes) if (ch.kind == s.kind) s.fn(ch); }
            else if (s.fn) { if (const Change* ch = last_.find(s.id)) s.fn(*ch); }
        }
    }
    Store& st_;
    size_t token_;
    Index index_;
    Differ diff_;
    ChangeSet last_;
    std::vector<Sub> subs_;
};

}  // namespace fm
