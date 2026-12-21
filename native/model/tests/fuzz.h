// Task NUI stage 2 (T2): random edits, undos, redos and amends on the model, every operation mirrored into
// al::doc::Document (native/engine/doc/doc.h) as the reference. After every step the structural hashes agree, every
// step's inverse operations lead from its root after back to its root before, and undoing everything gives back the
// loaded root itself (the same node). Design section 12 point 3.
#pragma once
#include "../store.h"
#include "../hash.h"
#include "../../engine/doc/doc.h"
#include <cstdio>
#include <random>

namespace fm {
namespace fuzz {

struct Rng {
    std::mt19937_64 g;
    explicit Rng(uint64_t s) : g(s) {}
    double u() { return std::uniform_real_distribution<double>(0, 1)(g); }
    uint32_t n(uint32_t k) { return k ? (uint32_t)(g() % k) : 0; }
    bool p(double x) { return u() < x; }
};

inline Value randomScalar(Rng& r) {
    switch (r.n(6)) {
        case 0: return Value::num(std::floor(r.u() * 1000));
        case 1: return Value::num((r.u() - 0.5) * std::pow(10, (int)r.n(30) - 15));
        case 2: return Value::boolean(r.p(0.5));
        case 3: return Value();
        case 4: { static const char* s[] = {"Bass", "", "é€😀", "a\"b\\c\n", "\x01", "Kick 2"}; return Value::str(s[r.n(6)]); }
        default: return Value::num(r.n(128));
    }
}
inline Value randomValue(Rng& r, const Value& root, int depth = 0) {
    if (depth < 2 && r.p(0.15)) { ObjBuilder b; uint32_t n = r.n(4); for (uint32_t i = 0; i < n; i++) b.set(key(r.p(0.2) ? std::to_string(r.n(12)) : "k" + std::to_string(r.n(6))), randomValue(r, root, depth + 1)); return b.build(); }
    if (depth < 2 && r.p(0.1)) { std::vector<Value> xs; uint32_t n = r.n(4); for (uint32_t i = 0; i < n; i++) xs.push_back(randomValue(r, root, depth + 1)); return makeArr(std::move(xs)); }
    if (depth == 0 && r.p(0.1)) {                         // a shared part of the song (copy of a subtree)
        const Value* c = &root;
        for (int k = 0; k < 4 && (c->isArr() || c->isObj()) && c->size(); k++) {
            uint32_t i = r.n((uint32_t)c->size());
            c = c->isArr() ? &c->arr()->vals()[i] : &c->obj()->valAt(i);
        }
        return *c;
    }
    return randomScalar(r);
}

// a random path to an existing container (biased towards tracks, clips and notes)
inline Path randomPath(Rng& r, const Value& root) {
    Path p; const Value* c = &root;
    auto keyed = [&](const char* k) -> bool { const Value* x = c->find(k); if (!x) return false; p.push_back(Seg::key(k)); c = x; return true; };
    if (r.p(0.6) && keyed("tracks") && c->isArr() && c->size()) {
        uint32_t i = r.n((uint32_t)c->size()); p.push_back(Seg::idx(i)); c = &c->arr()->vals()[i];
        if (r.p(0.6) && keyed("clips") && c->isArr() && c->size()) {
            uint32_t j = r.n((uint32_t)c->size()); p.push_back(Seg::idx(j)); c = &c->arr()->vals()[j];
            if (r.p(0.5) && keyed("notes") && c->isArr() && c->size() && r.p(0.6)) { uint32_t k = r.n((uint32_t)c->size()); p.push_back(Seg::idx(k)); c = &c->arr()->vals()[k]; }
        } else if (r.p(0.3) && keyed("fx") && c->isArr() && c->size()) {
            uint32_t j = r.n((uint32_t)c->size()); p.push_back(Seg::idx(j)); c = &c->arr()->vals()[j];
            if (r.p(0.7)) keyed("p");
        }
        return p;
    }
    p.clear(); c = &root;
    while ((c->isArr() || c->isObj()) && c->size() && r.p(0.6)) {
        uint32_t i = r.n((uint32_t)c->size());
        const Value* x = c->isArr() ? &c->arr()->vals()[i] : &c->obj()->valAt(i);
        if (!x->isArr() && !x->isObj()) break;
        p.push_back(c->isArr() ? Seg::idx(i) : Seg::key(c->obj()->keyAt(i)));
        c = x;
    }
    return p;
}

// one random change inside tx (may do nothing when the place does not fit)
inline void randomChange(Rng& r, Tx& tx) {
    const Value& root = tx.root();
    Path p = randomPath(r, root);
    const Value* c = lookup(root, p);
    if (!c) return;
    // song-shaped moves: a track or a clip moved (rm + ins in one step)
    if (c->isArr() && c->size() > 1 && r.p(0.25)) {
        uint32_t n = (uint32_t)c->size(), from = r.n(n); Value x = c->at(from);   // c dies with the old root: read it first
        if (tx.remove(p, from)) tx.insert(p, r.n(n), x);
        return;
    }
    if (c->isArr()) {
        uint32_t n = (uint32_t)c->size();
        int what = (int)r.n(3);
        if (what == 0 || n == 0) tx.insert(p, r.n(n + 1), r.p(0.4) && n ? c->at(r.n(n)) : randomValue(r, root));
        else if (what == 1) tx.remove(p, r.n(n));
        else { Path q = p; q.push_back(Seg::idx(r.n(n))); tx.set(q, randomValue(r, root)); }
        return;
    }
    if (c->isObj()) {
        uint32_t n = (uint32_t)c->size();
        int what = (int)r.n(4);
        if (what == 0 || n == 0) {                          // a new key (index-like keys too: their place is JSON.parse's)
            std::string k = r.p(0.25) ? std::to_string(r.n(20)) : "nk" + std::to_string(r.n(50));
            Path q = p; q.push_back(Seg::key(k)); tx.set(q, randomValue(r, root));
        } else if (what == 1) tx.erase(p, c->obj()->keyAt(r.n(n)));
        else { Path q = p; q.push_back(Seg::key(c->obj()->keyAt(r.n(n)))); tx.set(q, randomValue(r, root)); }
    }
}

inline al::doc::Op toDocOp(const Op& op) {
    std::string t = json::toText(opToValue(op)), err;
    al::doc::Val j; al::doc::Op d;
    if (!al::doc::parse(t, j, err) || !al::doc::readOp(j, d, err)) { fprintf(stderr, "op wire form: %s\n", err.c_str()); abort(); }
    return d;
}

struct Result { int steps = 0, edits = 0, amends = 0, undos = 0, redos = 0, aborts = 0, ops = 0; bool ok = true; std::string why; double editUs = 0; };

// loaded and dv: the same song read by the model and by doc.h (parsed once per file by the caller)
inline Result run(const Value& loaded, const al::doc::Val& dv, uint64_t seed, int steps) {
    Result res;
    Rng r(seed);
    std::string err;
    Store st; st.load(loaded);
    al::doc::Document doc; doc.historyLimit = (size_t)-1; doc.load(dv);
    int stepNo = 0; std::string curStep;
    auto fail = [&](const std::string& w) { res.ok = false; res.why = "step " + std::to_string(res.steps) + ": " + w; };
    if (hashOf(st.root()) != al::doc::hashOf(doc.root)) { fail("hash differs after load"); return res; }
    double tEdit = 0; int nEdit = 0;
    for (int s = 0; s < steps && res.ok; s++) {
        res.steps++;
        double x = r.u();
        if (x < 0.15) {
            bool a = st.undo(); std::string label; auto ops = doc.undoStep(label);
            if (a != !ops.empty()) { fail("undo disagrees"); break; }
            if (a) res.undos++;
        } else if (x < 0.25) {
            bool a = st.redo(); std::string label; auto ops = doc.redoStep(label);
            if (a != !ops.empty()) { fail("redo disagrees"); break; }
            if (a) res.redos++;
        } else {
            bool amend = x < 0.35;
            Tx tx = amend ? st.amend() : st.begin("edit " + std::to_string(s));
            uint32_t n = 1 + r.n(4);
            for (uint32_t i = 0; i < n; i++) randomChange(r, tx);
            if (r.p(0.05)) { Value before = st.root(); tx.abort(); res.aborts++; if (!before.sameNode(st.root())) fail("abort changed the root"); continue; }
            bool merging = tx.amending();
            std::vector<Op> ops = tx.ops();
            auto t0 = std::chrono::steady_clock::now();
            tx.commit();
            tEdit += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); nEdit++;
            if (ops.empty()) continue;
            if (!merging) curStep = "s" + std::to_string(++stepNo);
            std::vector<al::doc::Op> dops; for (auto& op : ops) dops.push_back(toDocOp(op));
            if (!doc.edit(doc.seq, curStep, "edit", std::move(dops), err)) { fail("reference refused: " + err); break; }
            res.ops += (int)ops.size();
            if (merging) res.amends++; else res.edits++;
            const Step& top = st.undoSteps().back();
            Value back = top.after;
            if (!applyAll(back, inverseAll(top.ops), err)) { fail("inverse refused: " + err); break; }
            if (!equal(back, top.before)) { fail("inverse operations do not reach the root before"); break; }
        }
        if (hashOf(st.root()) != al::doc::hashOf(doc.root)) { fail("hash differs"); break; }
    }
    if (res.ok) {
        while (st.undo()) {}
        std::string label; while (!doc.undoStep(label).empty()) {}
        if (!st.root().sameNode(loaded)) fail("undo of everything is not the loaded root");
        else if (al::doc::hashOf(doc.root) != hashOf(loaded)) fail("reference undo of everything differs");
    }
    res.editUs = nEdit ? tEdit / nEdit * 1e6 : 0;
    return res;
}

}  // namespace fuzz
}  // namespace fm
