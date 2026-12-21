// Fortuan song model (task NUI stage 2, T2): operations, applied by path copy.
//
// The four shapes of native/engine/doc/doc.h and docs/native-state-protocol.md, each carrying the old value:
//   set  p v [w]  put v at p; w is the value it replaces (no w: the key is new). On an array p ends in an index < length.
//   del  p w      remove the object key at p; w is its value.
//   ins  p v      insert v into the array at index p.back() (0 to length).
//   rm   p w      remove the array element at index p.back(); w is its value.
// apply() never changes a node: it builds new nodes along p and shares the rest, so the root before stays valid
// (history, snapshots on other threads). The wire form ({"o","p","v","w"}) is doc.h's, byte for byte.
#pragma once
#include "json.h"
#include <string>
#include <vector>

namespace fm {

struct Seg {
    bool isIndex = false; uint32_t i = 0; KeyId k = kNoKey;
    static Seg idx(uint32_t i) { Seg s; s.isIndex = true; s.i = i; return s; }
    static Seg key(KeyId k) { Seg s; s.k = k; return s; }
    static Seg key(std::string_view k) { return key(fm::key(k)); }
    bool operator==(const Seg& o) const { return isIndex == o.isIndex && (isIndex ? i == o.i : k == o.k); }
};
using Path = std::vector<Seg>;

inline Path path(std::initializer_list<Seg> s) { return Path(s); }

struct Op {
    enum Kind : uint8_t { Set, Del, Ins, Rm } kind = Set;
    Path p;
    bool hasV = false, hasW = false;
    Value v, w;
};

inline Op inverse(const Op& op) {
    Op r; r.p = op.p;
    switch (op.kind) {
        case Op::Set:
            if (op.hasW) { r.kind = Op::Set; r.hasV = true; r.v = op.w; r.hasW = true; r.w = op.v; }
            else { r.kind = Op::Del; r.hasW = true; r.w = op.v; }
            break;
        case Op::Del: r.kind = Op::Set; r.hasV = true; r.v = op.w; break;
        case Op::Ins: r.kind = Op::Rm; r.hasW = true; r.w = op.v; break;
        case Op::Rm: r.kind = Op::Ins; r.hasV = true; r.v = op.w; break;
    }
    return r;
}
inline std::vector<Op> inverseAll(const std::vector<Op>& ops) {
    std::vector<Op> r; r.reserve(ops.size());
    for (size_t k = ops.size(); k-- > 0;) r.push_back(inverse(ops[k]));
    return r;
}

// the value at p, or nullptr
inline const Value* lookup(const Value& root, const Path& p, size_t n = (size_t)-1) {
    if (n > p.size()) n = p.size();
    const Value* c = &root;
    for (size_t k = 0; k < n; k++) {
        const Seg& s = p[k];
        if (s.isIndex) { const ArrRep* a = c->arr(); if (!a || s.i >= a->n) return nullptr; c = &a->vals()[s.i]; }
        else { c = c->find(s.k); if (!c) return nullptr; }
    }
    return c;
}

namespace detail {
// rebuilds node with the change at p[depth..]; false and err on a refusal (nothing built is kept)
inline bool applyAt(const Value& node, const Op& op, size_t depth, Value& out, std::string& err) {
    const Seg& s = op.p[depth];
    bool last = depth + 1 == op.p.size();
    if (!last) {
        const Value* child = nullptr;
        if (s.isIndex) { const ArrRep* a = node.arr(); if (!a || s.i >= a->n) { err = "path not found"; return false; } child = &a->vals()[s.i]; }
        else { child = node.find(s.k); if (!child) { err = "path not found"; return false; } }
        Value nc;
        if (!applyAt(*child, op, depth + 1, nc, err)) return false;
        out = s.isIndex ? arrWith(node, s.i, std::move(nc)) : objWith(node, s.k, std::move(nc));
        return true;
    }
    switch (op.kind) {
        case Op::Set:
            if (s.isIndex) {
                const ArrRep* a = node.arr();
                if (!a || s.i >= a->n) { err = "index out of range"; return false; }
                if (!op.hasW || !equal(a->vals()[s.i], op.w)) { err = "old value differs"; return false; }
                out = arrWith(node, s.i, op.v);
            } else {
                if (!node.isObj()) { err = "not an object"; return false; }
                const Value* x = node.find(s.k);
                if (op.hasW) { if (!x || !equal(*x, op.w)) { err = "old value differs"; return false; } }
                else if (x) { err = "key exists already"; return false; }
                out = objWith(node, s.k, op.v);
            }
            return true;
        case Op::Del: {
            if (!node.isObj()) { err = "not an object"; return false; }
            const Value* x = node.find(s.k);
            if (!x) { err = "key not found"; return false; }
            if (!equal(*x, op.w)) { err = "old value differs"; return false; }
            out = objWithout(node, s.k);
            return true;
        }
        case Op::Ins: {
            const ArrRep* a = node.arr();
            if (!a || s.i > a->n) { err = "index out of range"; return false; }
            out = arrInserted(node, s.i, op.v);
            return true;
        }
        case Op::Rm: {
            const ArrRep* a = node.arr();
            if (!a || s.i >= a->n) { err = "index out of range"; return false; }
            if (!equal(a->vals()[s.i], op.w)) { err = "old value differs"; return false; }
            out = arrRemoved(node, s.i);
            return true;
        }
    }
    return false;
}
}  // namespace detail

// One operation; on a refusal root is unchanged and err says why.
inline bool apply(Value& root, const Op& op, std::string& err) {
    if (op.p.empty()) {
        if (op.kind != Op::Set) { err = "only set may address the root"; return false; }
        if (!op.hasW || !equal(root, op.w)) { err = "old value differs at the root"; return false; }
        root = op.v; return true;
    }
    if ((op.kind == Op::Ins || op.kind == Op::Rm) && !op.p.back().isIndex) { err = "ins or rm needs an index"; return false; }
    if (op.kind == Op::Del && op.p.back().isIndex) { err = "del needs a key"; return false; }
    Value out;
    if (!detail::applyAt(root, op, 0, out, err)) return false;
    root = std::move(out);
    return true;
}
// All or nothing (the old root is simply kept on a refusal).
inline bool applyAll(Value& root, const std::vector<Op>& ops, std::string& err, size_t* failedAt = nullptr) {
    Value r = root;
    for (size_t i = 0; i < ops.size(); i++)
        if (!apply(r, ops[i], err)) { if (failedAt) *failedAt = i; return false; }
    root = std::move(r);
    return true;
}

// ---------------------------------------------------------------- wire form, as doc.h's opToJson / readOp
inline Value opToValue(const Op& op) {
    static const KeyId kO = key("o"), kP = key("p"), kV = key("v"), kW = key("w");
    static const char* names[] = {"set", "del", "ins", "rm"};
    ObjBuilder b;
    b.setFast(kO, Value::str(names[op.kind]));
    std::vector<Value> p; p.reserve(op.p.size());
    for (auto& s : op.p) p.push_back(s.isIndex ? Value::num(s.i) : Value::str(keyText(s.k)));
    b.setFast(kP, makeArr(std::move(p)));
    if (op.hasV) b.setFast(kV, op.v);
    if (op.hasW) b.setFast(kW, op.w);
    return b.build();
}
inline bool readOp(const Value& j, Op& op, std::string& err) {
    if (!j.isObj()) { err = "an operation must be an object"; return false; }
    const Value* o = j.find("o"); const Value* p = j.find("p");
    if (!o || !o->isStr()) { err = "operation without o"; return false; }
    auto n = o->str();
    if (n == "set") op.kind = Op::Set; else if (n == "del") op.kind = Op::Del;
    else if (n == "ins") op.kind = Op::Ins; else if (n == "rm") op.kind = Op::Rm;
    else { err = "unknown operation " + std::string(n); return false; }
    if (!p || !p->isArr()) { err = "operation without a path"; return false; }
    op.p.clear();
    for (uint32_t k = 0; k < p->arr()->n; k++) {
        const Value& s = p->arr()->vals()[k];
        if (s.isStr()) op.p.push_back(Seg::key(s.str()));
        else if (s.isNum() && s.num() >= 0 && s.num() < 4294967296.0 && s.num() == std::floor(s.num())) op.p.push_back(Seg::idx((uint32_t)s.num()));
        else { err = "bad path segment"; return false; }
    }
    op.hasV = op.hasW = false; op.v = Value(); op.w = Value();
    if (const Value* v = j.find("v")) { op.hasV = true; op.v = *v; }
    if (const Value* w = j.find("w")) { op.hasW = true; op.w = *w; }
    if ((op.kind == Op::Set || op.kind == Op::Ins) && !op.hasV) { err = "set or ins without v"; return false; }
    if ((op.kind == Op::Del || op.kind == Op::Rm) && !op.hasW) { err = "del or rm without w"; return false; }
    if ((op.kind == Op::Ins || op.kind == Op::Rm) && (op.p.empty() || !op.p.back().isIndex)) { err = "ins or rm needs an index"; return false; }
    if (op.kind == Op::Del && (op.p.empty() || op.p.back().isIndex)) { err = "del needs a key"; return false; }
    return true;
}

// bytes an operation keeps alive, counted as doc.h does (old values included)
inline size_t approxBytes(const std::vector<Op>& ops) {
    size_t n = 0;
    for (auto& op : ops) { n += sizeof(Op) + op.p.size() * sizeof(Seg); if (op.hasV) n += approxBytes(op.v) + sizeof(Value); if (op.hasW) n += approxBytes(op.w) + sizeof(Value); }
    return n;
}

}  // namespace fm
