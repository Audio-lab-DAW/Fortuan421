// Fortuan Native (task NUI stage 10): note edits for the piano roll. Notes stay in the page's shape (c.notes:
// [{s,l,p,v, m, qo, ql, nex, ch, rt, cd ...}]); each write is one transaction on the stage 2 store (live = one undo step
// per drag, closed by endGesture), so undo, the engine's scene and saving all see the same notes.
#include <algorithm>
#include <cmath>

#include "edits.h"
#include "scene.h"
#include "song/song.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
fm::KeyId K(const char* k) { return fm::key(k); }
Value N(double d) { return Value::num(d); }
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, K(k), std::move(v)); }
Value without(const Value& o, const char* k) { return fm::objWithout(o, K(k)); }
double r6(double d) { return std::round(d * 1e6) / 1e6; }
}  // namespace

std::vector<Song::ENote> Song::clipNotes(const std::string& id) const {
  return notesFrom(clipValue(id).get("notes"));
}

std::vector<Song::ENote> Song::notesFrom(const fm::Value& A) {
  std::vector<ENote> r;
  for (size_t i = 0; i < A.size(); ++i) {
    Value n = A.at(i);
    ENote e;
    e.s = num(n.get("s"));
    e.l = std::max(1 / 64.0, num(n.get("l"), 0.25));
    e.v = std::clamp(num(n.get("v"), 1), 0.0, 1.0);
    e.p = std::clamp((int)num(n.get("p"), 60), 0, 127);
    e.m = fm::scene::truthy(n.get("m"));
    e.qo = num(n.get("qo"));
    e.ql = num(n.get("ql"));
    e.raw = n;
    r.push_back(std::move(e));
  }
  return r;
}

fm::Value Song::notesValue(const std::vector<ENote>& in, double* endOut) {
  std::vector<ENote> ns = in;
  std::stable_sort(ns.begin(), ns.end(), [](const ENote& a, const ENote& b) { return a.s < b.s || (a.s == b.s && a.p < b.p); });
  std::vector<Value> out;
  double end = 0;
  for (const ENote& e : ns) {
    Value n = e.raw.isObj() ? e.raw : fm::emptyObj();
    n = without(n, "sel");
    n = with(n, "s", N(r6(std::max(0.0, e.s))));
    n = with(n, "l", N(r6(std::max(1 / 64.0, e.l))));
    n = with(n, "p", N(std::clamp(e.p, 0, 127)));
    n = with(n, "v", N(std::round(std::clamp(e.v, 0.0, 1.0) * 1e4) / 1e4));
    n = e.m ? with(n, "m", Value::boolean(true)) : without(n, "m");
    n = std::fabs(e.qo) > 1e-9 ? with(n, "qo", N(r6(e.qo))) : without(n, "qo");
    n = std::fabs(e.ql) > 1e-9 ? with(n, "ql", N(r6(e.ql))) : without(n, "ql");
    end = std::max(end, e.s + e.l);
    out.push_back(n);
  }
  if (endOut) *endOut = end;
  return fm::makeArr(std::move(out));
}

bool Song::setClipNotes(const std::string& id, std::vector<ENote> ns, bool live, const char* label) {
  int ti, ci;
  if (std::string st, ss; findSlot(id, st, ss)) {  // a launcher slot's loop, grown to whole bars like a song clip
    fm::Tx t = tx(label, live);
    double end = 0;
    Value c = with(slotValue(st, ss), "notes", notesValue(ns, &end));
    const double off = num(c.get("off")), len = num(c.get("len"), 4);
    if (end > off + len + 1e-9) c = with(c, "len", N(std::ceil((end - off) / 4 - 1e-9) * 4));
    t.set(slotPath(st, ss), c);
    return done(t, live);
  }
  if (!findClip(id, ti, ci)) return false;
  fm::Tx t = tx(label, live);
  fm::Path cp{Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips")), Seg::idx((uint32_t)ci)};
  Value c = t.root().get("tracks").at(ti).get("clips").at(ci);
  double end = 0;
  c = with(c, "notes", notesValue(ns, &end));
  double off = num(c.get("off")), len = num(c.get("len"), 4);
  if (end > off + len + 1e-9 && chainOf(id).size() < 2) {  // a repeat never grows past its seam
    const double bar = sigs.at(num(c.get("start"))).barLen();
    c = with(c, "len", N(std::ceil((end - off) / bar - 1e-9) * bar));
  }
  t.set(cp, c);
  return done(t, live);
}

bool Song::editTrack(int ti, const char* label, const std::function<bool(fm::Value&)>& f) {
  if (ti < 0 || ti >= (int)tracks.size()) return false;
  fm::Tx t = tx(label, false);
  Value v = t.root().get("tracks").at(ti);
  if (!f(v)) return false;
  t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti)}, v);
  return done(t, false);
}

bool Song::setCortexModel(int ti, const std::string& key, const std::string& id, Value model, const char* label) {
  fm::Tx t = tx(label, false);
  if (model.isObj()) t.set({Seg::key(K("crxModels"))}, fm::objWith(t.root().get("crxModels"), fm::key(id), std::move(model)));
  if (const Value T = t.root().get("tracks"); ti >= 0 && ti < (int)T.size())
    if (const Value I = T.at((size_t)ti).get("inst"); I.isObj() && I.get("preset").str() == "cortex")
      t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("inst")), Seg::key(fm::key(key))}, Value::str(id));
  return done(t, false);
}

void Song::setSounds(const char* key, Value list, const char* label, const std::function<Value(const Value& inst)>& inst) {
  fm::Tx t = tx(label, false);
  const Value T = t.root().get("tracks");
  if (!list.isNull()) t.set({Seg::key(K(key))}, std::move(list));
  for (size_t i = 0; inst && i < T.size(); ++i)
    if (const Value I = T.at(i).get("inst"); I.isObj())
      if (Value v = inst(I); v.isObj()) t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)i), Seg::key(K("inst"))}, std::move(v));
  done(t, false);
}

bool Song::editClip(const std::string& id, const char* label, const std::function<bool(fm::Value&)>& f, bool live) {
  int ti, ci;
  if (std::string st, ss; findSlot(id, st, ss)) {
    fm::Tx t = tx(label, false);
    Value v = slotValue(st, ss);
    if (!f(v)) return false;
    t.set(slotPath(st, ss), v);
    return done(t, false);
  }
  if (!findClip(id, ti, ci)) return false;
  fm::Tx t = tx(label, live);
  Value v = t.root().get("tracks").at(ti).get("clips").at(ci);
  const Value v0 = v;
  if (!f(v)) return false;
  v = warpSwitched(v0, v, tempo);
  t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips")), Seg::idx((uint32_t)ci)}, v);
  return done(t, live);
}

bool Song::linkClips(const std::vector<std::string>& a, const std::vector<std::string>& b) {
  if (a.size() != b.size() || a.empty()) return false;
  fm::Tx t = tx("Link clips", false);
  bool any = false;
  for (size_t k = 0; k < a.size(); ++k) {
    int ta, ca, tb, cb;
    if (!findClip(a[k], ta, ca) || !findClip(b[k], tb, cb)) continue;
    Value A = t.root().get("tracks").at(ta).get("clips").at(ca);
    std::string L = A.get("link").isStr() ? std::string(A.get("link").str()) : "";
    if (L.empty()) L = "lk" + fm::edits::newId();
    t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ta), Seg::key(K("clips")), Seg::idx((uint32_t)ca)}, with(A, "link", Value::str(L)));
    Value B = t.root().get("tracks").at(tb).get("clips").at(cb);
    t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)tb), Seg::key(K("clips")), Seg::idx((uint32_t)cb)}, with(B, "link", Value::str(L)));
    any = true;
  }
  if (!any) return false;
  return done(t, false);
}

int Song::unlinkClips(const std::vector<std::string>& ids) {
  fm::Tx t = tx("Make unique", false);
  int n = 0;
  for (const std::string& id : ids) {
    int ti, ci;
    if (!findClip(id, ti, ci)) continue;
    Value C = t.root().get("tracks").at(ti).get("clips").at(ci);
    if (!C.get("link").isStr()) continue;
    t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips")), Seg::idx((uint32_t)ci)}, without(C, "link"));
    ++n;
  }
  if (!n) return 0;
  return done(t, false) ? n : 0;
}

fm::Value Song::clipValue(const std::string& id) const {
  int ti, ci;
  if (std::string st, ss; findSlot(id, st, ss)) return slotValue(st, ss);
  if (!findClip(id, ti, ci)) return Value();
  return value().get("tracks").at(ti).get("clips").at(ci);
}
fm::Value Song::trackValue(int ti) const {
  if (ti < 0 || ti >= (int)tracks.size()) return Value();
  return shown().get("tracks").at(ti);  // with the mix of the section the playhead is in
}

std::string Song::addMidiClip(int ti, double start, double len, const char* label) {
  if (ti < 0 || ti >= (int)tracks.size()) return "";
  const Track& tr = tracks[ti];
  if (tr.group || tr.bus || tr.kind == "audio") return "";
  fm::Tx t = tx(label, false);
  fm::Path p{Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips"))};
  Value cl = t.root().get("tracks").at(ti).get("clips");
  std::vector<Value> v;
  for (size_t i = 0; i < cl.size(); ++i) v.push_back(cl.at(i));
  std::string id = fm::edits::newId();
  fm::ObjBuilder b;
  b.set(K("id"), Value::str(id));
  b.set(K("name"), Value::str(tr.name));
  b.set(K("start"), N(std::max(0.0, start)));
  b.set(K("len"), N(std::max(0.25, len)));
  b.set(K("off"), N(0));
  b.set(K("notes"), fm::makeArr({}));
  v.push_back(b.build());
  t.set(p, fm::makeArr(std::move(v)));
  return t.commit() ? id : "";
}

std::vector<Song::LaneChord> Song::chords() const {
  std::vector<LaneChord> r;
  Value A = value().get("chords");
  for (size_t i = 0; i < A.size(); ++i) {
    Value c = A.at(i);
    LaneChord k;
    k.b = num(c.get("b"));
    k.l = std::max(1 / 16.0, num(c.get("l"), 4));
    k.r = (((int)num(c.get("r")) % 12) + 12) % 12;
    if (c.get("q").isStr()) k.q = std::string(c.get("q").str());
    r.push_back(k);
  }
  std::sort(r.begin(), r.end(), [](const LaneChord& a, const LaneChord& b) { return a.b < b.b; });
  return r;
}

bool Song::setChords(std::vector<LaneChord> cs, const char* label) {
  std::sort(cs.begin(), cs.end(), [](const LaneChord& a, const LaneChord& b) { return a.b < b.b; });
  fm::Tx t = tx(label, false);
  std::vector<Value> out;
  for (const LaneChord& k : cs) {
    Value c = fm::emptyObj();
    c = with(c, "b", N(r6(std::max(0.0, k.b))));
    c = with(c, "l", N(r6(std::max(1 / 16.0, k.l))));
    c = with(c, "r", N(k.r));
    c = with(c, "q", Value::str(k.q));
    out.push_back(c);
  }
  t.set(fm::Path{Seg::key(K("chords"))}, fm::makeArr(std::move(out)));
  return done(t, false);
}

}  // namespace fn::song
