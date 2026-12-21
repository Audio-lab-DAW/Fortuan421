// Fortuan song model (task NUI stage 2, T3): named edits, built on Tx. Each feature's stage adds its own here.
//
//   Tx tx = store.begin("Move clip");
//   edits::moveClip(tx, sig, clipId, 16.0, "");    // objects by id: call sites never count array positions
//   tx.commit();
// Objects are found by id through the signals index (the committed root) and checked against the Tx's root, so
// several edits in one Tx work; an object added in the same Tx is found by a search instead. Every function returns
// false (and leaves the Tx as it was for that call) when an id is unknown.
#pragma once
#include "song.h"
#include <random>

namespace fm {
namespace edits {

// the path of the object with this id in tx's root
inline bool find(const Tx& tx, const Signals& sig, std::string_view id, Path& out) {
    if (sig.index().pathOf(tx.root(), id, out)) return true;
    // added in this Tx (not indexed yet): search
    struct S {
        static bool rec(const Value& v, std::string_view id, Path& p) {
            std::string_view x;
            if (v.isObj() && idOf(v, x) && x == id) return true;
            if (const ObjRep* o = v.obj()) for (uint32_t i = 0; i < o->size(); i++) { p.push_back(Seg::key(o->keyAt(i))); if (rec(o->valAt(i), id, p)) return true; p.pop_back(); }
            else if (const ArrRep* a = v.arr()) for (uint32_t i = 0; i < a->n; i++) { p.push_back(Seg::idx(i)); if (rec(a->vals()[i], id, p)) return true; p.pop_back(); }
            return false;
        }
    };
    out.clear();
    return !id.empty() && S::rec(tx.root(), id, out);
}

// a new id as the page's rid(): 8 characters of base 36
inline std::string newId() {
    static thread_local std::mt19937_64 g{std::random_device{}()};
    static const char* d = "0123456789abcdefghijklmnopqrstuvwxyz";
    std::string s(8, '0');
    for (auto& c : s) c = d[g() % 36];
    return s;
}

inline Path child(Path p, KeyId k) { p.push_back(Seg::key(k)); return p; }
inline Path childAt(Path p, uint32_t i) { p.push_back(Seg::idx(i)); return p; }

// ---- any object by id
inline bool setField(Tx& tx, const Signals& sig, std::string_view id, KeyId k, Value v) {
    Path p; if (!find(tx, sig, id, p)) return false;
    return tx.set(child(p, k), std::move(v));
}
inline bool eraseField(Tx& tx, const Signals& sig, std::string_view id, KeyId k) {
    Path p; if (!find(tx, sig, id, p)) return false;
    const Value* o = lookup(tx.root(), p);
    if (!o || !o->find(k)) return true;
    return tx.erase(p, k);
}
// remove the object with this id from the array that holds it
inline bool removeById(Tx& tx, const Signals& sig, std::string_view id) {
    Path p; if (!find(tx, sig, id, p) || p.empty() || !p.back().isIndex) return false;
    uint32_t i = p.back().i; p.pop_back();
    return tx.remove(p, i);
}
// move the object with this id to index `to` of the same array (clamped)
inline bool moveInList(Tx& tx, const Signals& sig, std::string_view id, uint32_t to) {
    Path p; if (!find(tx, sig, id, p) || p.empty() || !p.back().isIndex) return false;
    uint32_t from = p.back().i; p.pop_back();
    const Value* a = lookup(tx.root(), p);
    if (!a || !a->isArr()) return false;
    uint32_t n = (uint32_t)a->size();
    if (to >= n) to = n - 1;
    if (to == from) return true;
    Value v = a->at(from);
    return tx.remove(p, from) && tx.insert(p, to, std::move(v));
}
// insert into the array under key k of the object `ownerId` ("" = the song); creates the array when missing
inline bool insertInto(Tx& tx, const Signals& sig, std::string_view ownerId, KeyId k, uint32_t at, Value v) {
    Path p; if (!find(tx, sig, ownerId, p)) return false;
    const Value* o = lookup(tx.root(), p);
    if (!o || !o->isObj()) return false;
    const Value* a = o->find(k);
    Path ap = child(p, k);
    if (!a || !a->isArr()) { if (!tx.set(ap, emptyArr())) return false; a = lookup(tx.root(), ap); }
    if (at > a->size()) at = (uint32_t)a->size();
    return tx.insert(ap, at, std::move(v));
}

// ---- tracks
inline bool addTrack(Tx& tx, const Signals& sig, Value track, uint32_t at) { return insertInto(tx, sig, "", f::Song::tracks.k, at, std::move(track)); }
inline bool removeTrack(Tx& tx, const Signals& sig, std::string_view id) { return removeById(tx, sig, id); }
inline bool moveTrack(Tx& tx, const Signals& sig, std::string_view id, uint32_t to) { return moveInList(tx, sig, id, to); }
inline bool renameTrack(Tx& tx, const Signals& sig, std::string_view id, std::string_view name) { return setField(tx, sig, id, f::Track::name.k, Value::str(name)); }
inline bool setTrackVol(Tx& tx, const Signals& sig, std::string_view id, double v) { return setField(tx, sig, id, f::Track::vol.k, Value::num(v)); }
inline bool setTrackPan(Tx& tx, const Signals& sig, std::string_view id, double v) { return setField(tx, sig, id, f::Track::pan.k, Value::num(v)); }
// into a group track (kind "group"): t.grp = group id, as the page does
inline bool groupInto(Tx& tx, const Signals& sig, std::string_view id, std::string_view groupId) { return setField(tx, sig, id, f::Track::grp.k, Value::str(groupId)); }
inline bool ungroup(Tx& tx, const Signals& sig, std::string_view id) { return eraseField(tx, sig, id, f::Track::grp.k); }

// ---- clips
inline bool addClip(Tx& tx, const Signals& sig, std::string_view trackId, Value clip) {
    Path p; if (!find(tx, sig, trackId, p)) return false;
    const Value* cl = lookup(tx.root(), child(p, f::Track::clips.k));
    return insertInto(tx, sig, trackId, f::Track::clips.k, cl && cl->isArr() ? (uint32_t)cl->size() : 0, std::move(clip));
}
inline bool removeClip(Tx& tx, const Signals& sig, std::string_view id) { return removeById(tx, sig, id); }
// a new start; toTrack non-empty moves the clip to the end of that track's clips
inline bool moveClip(Tx& tx, const Signals& sig, std::string_view id, double start, std::string_view toTrack) {
    if (!setField(tx, sig, id, f::Clip::start.k, Value::num(start))) return false;
    if (toTrack.empty()) return true;
    Path p; if (!find(tx, sig, id, p)) return false;
    Value clip = *lookup(tx.root(), p);
    std::string cid(id);
    return removeById(tx, sig, cid) && addClip(tx, sig, toTrack, std::move(clip));
}
inline bool resizeClip(Tx& tx, const Signals& sig, std::string_view id, double start, double len, double off) {
    return setField(tx, sig, id, f::Clip::start.k, Value::num(start)) && setField(tx, sig, id, f::Clip::len.k, Value::num(len)) &&
           setField(tx, sig, id, f::Clip::off.k, Value::num(off));
}

// ---- notes {s,l,p,v}
inline Value note(double s, double l, double p, double v) {
    ObjBuilder b(4);
    b.setFast(f::Note::s.k, Value::num(s)); b.setFast(f::Note::l.k, Value::num(l)); b.setFast(f::Note::p.k, Value::num(p)); b.setFast(f::Note::v.k, Value::num(v));
    return b.build();
}
inline bool addNote(Tx& tx, const Signals& sig, std::string_view clipId, Value n) {
    Path p; if (!find(tx, sig, clipId, p)) return false;
    const Value* ns = lookup(tx.root(), child(p, f::Clip::notes.k));
    return insertInto(tx, sig, clipId, f::Clip::notes.k, ns && ns->isArr() ? (uint32_t)ns->size() : 0, std::move(n));
}
inline bool removeNote(Tx& tx, const Signals& sig, std::string_view clipId, uint32_t i) {
    Path p; if (!find(tx, sig, clipId, p)) return false;
    return tx.remove(child(p, f::Clip::notes.k), i);
}
inline bool setNote(Tx& tx, const Signals& sig, std::string_view clipId, uint32_t i, Value n) {
    Path p; if (!find(tx, sig, clipId, p)) return false;
    Path np = childAt(child(p, f::Clip::notes.k), i);
    if (!lookup(tx.root(), np)) return false;
    return tx.set(np, std::move(n));
}

// ---- devices {id,type,on,p}
inline Value device(std::string_view type, Value params) {
    ObjBuilder b(4);
    b.setFast(kIdKey(), Value::str(newId())); b.setFast(f::Device::type.k, Value::str(type)); b.setFast(f::Device::on.k, Value::boolean(true)); b.setFast(f::Device::p.k, std::move(params));
    return b.build();
}
inline bool addDevice(Tx& tx, const Signals& sig, std::string_view trackId, Value dev, uint32_t at) {
    return insertInto(tx, sig, trackId, trackId.empty() ? f::Song::mfx.k : f::Track::fx.k, at, std::move(dev));
}
inline bool removeDevice(Tx& tx, const Signals& sig, std::string_view id) { return removeById(tx, sig, id); }
inline bool moveDevice(Tx& tx, const Signals& sig, std::string_view id, uint32_t to) { return moveInList(tx, sig, id, to); }
inline bool setDeviceOn(Tx& tx, const Signals& sig, std::string_view id, bool on) { return setField(tx, sig, id, f::Device::on.k, Value::boolean(on)); }
inline bool setDeviceParam(Tx& tx, const Signals& sig, std::string_view id, std::string_view param, Value v) {
    Path p; if (!find(tx, sig, id, p)) return false;
    Path pp = child(p, f::Device::p.k);
    const Value* params = lookup(tx.root(), pp);
    if (!params || !params->isObj()) { ObjBuilder b; b.set(key(param), std::move(v)); return tx.set(pp, b.build()); }
    return tx.set(child(pp, key(param)), std::move(v));
}

// ---- sections {id,name,start,len,color}
inline Value section(std::string_view name, double start, double len, std::string_view color) {
    ObjBuilder b(5);
    b.setFast(kIdKey(), Value::str(newId())); b.setFast(f::Section::name.k, Value::str(name)); b.setFast(f::Section::start.k, Value::num(start));
    b.setFast(f::Section::len.k, Value::num(len)); b.setFast(f::Section::color.k, Value::str(color));
    return b.build();
}
inline bool addSection(Tx& tx, const Signals& sig, Value sec) {
    const Value* s = lookup(tx.root(), {Seg::key(f::Song::sections.k)});
    return insertInto(tx, sig, "", f::Song::sections.k, s && s->isArr() ? (uint32_t)s->size() : 0, std::move(sec));
}
inline bool removeSection(Tx& tx, const Signals& sig, std::string_view id) { return removeById(tx, sig, id); }
inline bool setSection(Tx& tx, const Signals& sig, std::string_view id, double start, double len) {
    return setField(tx, sig, id, f::Section::start.k, Value::num(start)) && setField(tx, sig, id, f::Section::len.k, Value::num(len));
}

}  // namespace edits
}  // namespace fm
