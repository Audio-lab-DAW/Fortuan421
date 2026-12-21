// Task NUI stage 2 (T3): the change sets name exactly the objects whose own text changed (design section 12 point 4),
// and the id index finds every object after every edit, undo and redo. Own text = the object written out with each
// nested object that has an id replaced by its id. Expected = own text changed, or the id is only on one side, or its
// owner (or the key path to it) changed. Random edits as tests/fuzz.h, with fresh ids for copied subtrees.
#pragma once
#include "fuzz.h"
#include "../signals.h"
#include <map>
#include <set>

namespace fm {
namespace sigtest {

struct Info { std::string text, owner, where; };

inline void own(std::string& o, const Value& v, bool top) {
    std::string_view id;
    if (!top && v.isObj() && idOf(v, id)) { o += "\x01#"; o += id; return; }
    switch (v.tag()) {
        case Value::Arr: { o += '['; for (uint32_t i = 0; i < v.arr()->n; i++) { if (i) o += ','; own(o, v.arr()->vals()[i], false); } o += ']'; break; }
        case Value::Obj: {
            const ObjRep* r = v.obj(); o += '{';
            for (uint32_t i = 0; i < r->size(); i++) { if (i) o += ','; json::writeString(o, keyText(r->keyAt(i))); o += ':'; own(o, r->valAt(i), false); }
            o += '}'; break;
        }
        default: json::write(o, v);
    }
}
inline void collect(const Value& v, const std::string& owner, const std::string& where, std::map<std::string, Info>& out) {
    std::string_view id;
    std::string me = owner, w = where;
    if (v.isObj() && idOf(v, id)) {
        Info in; own(in.text, v, true); in.owner = owner; in.where = where;
        out[std::string(id)] = in;            // duplicates: the generator avoids them
        me = std::string(id); w.clear();
    }
    if (const ObjRep* o = v.obj()) for (uint32_t i = 0; i < o->size(); i++) collect(o->valAt(i), me, w + "." + keyText(o->keyAt(i)), out);
    else if (const ArrRep* a = v.arr()) for (uint32_t i = 0; i < a->n; i++) collect(a->vals()[i], me, w + (hasId(a->vals()[i]) ? std::string("[]") : "[" + std::to_string(i) + "]"), out);
}
inline std::map<std::string, Info> infos(const Value& root) {
    std::map<std::string, Info> m;
    Info s; own(s.text, root, true); m[""] = s;
    collect(root, "", "", m);
    m[""] = s;
    return m;
}

// a copy of v with every id renewed (so copies never repeat an id)
inline Value freshIds(const Value& v, fuzz::Rng& r) {
    if (const ObjRep* o = v.obj()) {
        ObjBuilder b(o->size());
        for (uint32_t i = 0; i < o->size(); i++) {
            if (o->keyAt(i) == kIdKey() && o->valAt(i).isStr()) b.setFast(o->keyAt(i), Value::str("f" + std::to_string(r.g() % 100000000000ull)));
            else b.setFast(o->keyAt(i), freshIds(o->valAt(i), r));
        }
        return b.build();
    }
    if (const ArrRep* a = v.arr()) { std::vector<Value> xs; for (uint32_t i = 0; i < a->n; i++) xs.push_back(freshIds(a->vals()[i], r)); return makeArr(std::move(xs)); }
    return v;
}
// does any value in v carry an "id" key? (the generic generator must not set or move bare ids)
inline bool touchesIds(const Op& op) {
    for (auto& s : op.p) if (!s.isIndex && s.k == kIdKey()) return true;
    return false;
}

struct Result { int steps = 0, changes = 0, checked = 0; bool ok = true; std::string why; double diffUs = 0; };

inline Result run(const Value& loaded, uint64_t seed, int steps) {
    Result res; fuzz::Rng r(seed);
    Store st; st.load(loaded);
    Signals sig(st);
    int anyCalls = 0; size_t kindCalls = 0;
    sig.onAny([&](const ChangeSet&) { anyCalls++; });
    sig.onKind(Kind::Track, [&](const Change&) { kindCalls++; });
    auto before = infos(st.root());
    double tDiff = 0; int nDiff = 0;
    for (int s = 0; s < steps && res.ok; s++) {
        res.steps++;
        int callsBefore = anyCalls;
        double x = r.u();
        Value rootBefore = st.root();
        std::string desc;
        if (x < 0.15) { desc = "undo"; if (st.canUndo()) for (auto& op : st.undoSteps().back().ops) desc += " " + json::toText(opToValue(op)).substr(0, 300); st.undo(); }
        else if (x < 0.22) { desc = "redo"; st.redo(); }
        else {
            Tx tx = x < 0.3 ? st.amend() : st.begin("e");
            uint32_t n = 1 + r.n(3);
            for (uint32_t i = 0; i < n; i++) {
                const Value& root = tx.root();
                Path p = fuzz::randomPath(r, root);
                const Value* c = lookup(root, p);
                if (!c) continue;
                if (c->isArr() && c->size() > 1 && r.p(0.25)) {
                    uint32_t len = (uint32_t)c->size(), from = r.n(len); Value v = c->at(from);
                    uint32_t to = r.n(len);
                    if (tx.remove(p, from)) {
                        // sometimes into another list of the same kind (a clip to another track)
                        if (p.size() >= 3 && r.p(0.3) && p[0].isIndex == false) {
                            Path q = p; const Value* tr = lookup(tx.root(), Path(p.begin(), p.begin() + 1));
                            if (tr && tr->isArr() && tr->size() > 1 && p[1].isIndex) { q[1] = Seg::idx(r.n((uint32_t)tr->size())); const Value* dst = lookup(tx.root(), q); if (dst && dst->isArr()) { tx.insert(q, r.n((uint32_t)dst->size() + 1), v); continue; } }
                        }
                        tx.insert(p, std::min(to, len - 1), v);
                    }
                    continue;
                }
                Value nv = freshIds(fuzz::randomValue(r, root), r);
                if (c->isArr()) {
                    uint32_t len = (uint32_t)c->size(); int what = (int)r.n(3);
                    if (what == 0 || len == 0) tx.insert(p, r.n(len + 1), r.p(0.4) && len ? freshIds(c->at(r.n(len)), r) : nv);
                    else if (what == 1) tx.remove(p, r.n(len));
                    else { Path q = p; q.push_back(Seg::idx(r.n(len))); tx.set(q, nv); }
                } else if (c->isObj()) {
                    uint32_t len = (uint32_t)c->size(); int what = (int)r.n(4);
                    if (what == 0 || len == 0) { Path q = p; q.push_back(Seg::key(r.p(0.25) ? std::to_string(r.n(20)) : "nk" + std::to_string(r.n(50)))); tx.set(q, nv); }
                    else {
                        KeyId k = c->obj()->keyAt(r.n(len));
                        if (k == kIdKey()) continue;    // ids are not edited in place
                        if (what == 1) tx.erase(p, k); else { Path q = p; q.push_back(Seg::key(k)); tx.set(q, nv); }
                    }
                }
            }
            desc = tx.amending() ? "amend" : "edit";
            for (auto& op : tx.ops()) desc += " " + json::toText(opToValue(op)).substr(0, 300);
            auto t0 = std::chrono::steady_clock::now();
            tx.commit();
            tDiff += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); nDiff++;
        }
        auto after = infos(st.root());
        std::set<std::string> want, got;
        for (auto& kv : after) {
            auto it = before.find(kv.first);
            if (it == before.end() || it->second.text != kv.second.text || it->second.owner != kv.second.owner || it->second.where != kv.second.where) want.insert(kv.first);
        }
        for (auto& kv : before) if (!after.count(kv.first)) want.insert(kv.first);
        bool changed = !rootBefore.sameNode(st.root());
        if (changed) for (auto& c : sig.last().changes) got.insert(c.id);
        if (changed && anyCalls != callsBefore + (want.empty() ? 0 : 1)) { res.ok = false; res.why = "step " + std::to_string(s) + ": onAny not called once (" + std::to_string(want.size()) + " wanted)\n  " + desc; break; }
        if (want != got) {
            res.ok = false; res.why = "step " + std::to_string(s) + ": change set differs; want";
            for (auto& w : want) if (!got.count(w)) res.why += " +" + (w.empty() ? std::string("<song>") : w);
            res.why += " got extra";
            for (auto& g : got) if (!want.count(g)) res.why += " " + (g.empty() ? std::string("<song>") : g);
            res.why += "\n  " + desc;
            break;
        }
        res.changes += (int)got.size();
        // the index: every object found by its id, with its owner
        for (auto& kv : after) {
            if (kv.first.empty()) continue;
            Path p;
            if (!sig.pathOf(kv.first, p)) { res.ok = false; res.why = "step " + std::to_string(s) + ": index lost " + kv.first; break; }
            const Value* v = lookup(st.root(), p); std::string_view id;
            if (!v || !idOf(*v, id) || id != kv.first) { res.ok = false; res.why = "step " + std::to_string(s) + ": index path wrong for " + kv.first; break; }
            const IndexEntry* e = sig.index().find(kv.first);
            if (!e || e->owner != kv.second.owner) { res.ok = false; res.why = "step " + std::to_string(s) + ": index owner wrong for " + kv.first; break; }
            res.checked++;
        }
        if (res.ok && sig.index().size() != after.size() - 1) { res.ok = false; res.why = "step " + std::to_string(s) + ": index has " + std::to_string(sig.index().size()) + " ids, song " + std::to_string(after.size() - 1); }
        before = std::move(after);
    }
    (void)kindCalls;
    res.diffUs = nDiff ? tDiff / nDiff * 1e6 : 0;
    return res;
}

}  // namespace sigtest
}  // namespace fm
