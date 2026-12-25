// Fortuan Native: versions of a whole track (number 15 of Ilja's picks, 24 Dec 2026). A track with more than one keeps
//   t.tv = {cur: id, list: [{id, name?, clips, lanes, tk?, pauto, pautoOff}, ...]}
// The version that plays lives where a track's clips, lanes, takes (t.tk) and automation (S.pauto "t:<track>:...") always are:
// its entry in the list holds only its id and name, so everything else in the app works on it without knowing of versions.
// The others wait in their entries. Devices, mixer and sends belong to the track and are the same in every version.
#include <algorithm>
#include <map>

#include "edits.h"
#include "scene.h"
#include "song/arrange_time.h"
#include "song/shape.h"
#include "song/song.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
fm::KeyId K(const char* k) { return fm::key(k); }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
Value Str(const std::string& s) { return Value::str(s); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, K(k), std::move(v)); }
Value without(const Value& o, const char* k) { return o.find(k) ? fm::objWithout(o, K(k)) : o; }
std::vector<Value> items(const Value& a) {
  std::vector<Value> r;
  for (size_t i = 0; i < a.size(); ++i) r.push_back(a.at(i));
  return r;
}
constexpr const char* kAuto[] = {"pauto", "pautoOff", "pautoT"};
constexpr const char* kHeld[] = {"clips", "lanes", "tk", "pauto", "pautoOff", "pautoT"};

// this track's automation out of the song (into `mine`)
Value lift(const Value& all, const std::string& head, Value& mine) {
  Value rest = all;
  mine = fm::emptyObj();
  if (const fm::ObjRep* o = all.obj())
    for (uint32_t i = 0; i < o->size(); ++i)
      if (fm::keyText(o->keyAt(i)).rfind(head, 0) == 0) {
        mine = fm::objWith(mine, o->keyAt(i), o->valAt(i));
        rest = fm::objWithout(rest, o->keyAt(i));
      }
  return rest;
}
Value lay(Value all, const Value& mine) {
  if (const fm::ObjRep* o = mine.obj()) {
    if (o->size() && !all.isObj()) all = fm::emptyObj();
    for (uint32_t i = 0; i < o->size(); ++i) all = fm::objWith(all, o->keyAt(i), o->valAt(i));
  }
  return all;
}

// clips that go on beside the ones they were copied from: ids, repeat chains and links of their own
Value ownIds(const Value& clips) {
  std::map<std::string, std::string> to;
  std::vector<Value> out;
  for (Value c : items(clips)) {
    c = with(c, "id", Str(fm::edits::newId()));
    for (const char* k : {"rg", "link"})
      if (const std::string was = text(c.get(k)); !was.empty()) {
        std::string& n = to[k + was];
        if (n.empty()) n = (std::string(k) == "rg" ? "rg" : "lk") + fm::edits::newId();
        c = with(c, k, Str(n));
      }
    if (const Value g = c.get("wg"); !text(g.get("g")).empty()) c = without(c, "wg");  // warped together with clips that wait now
    out.push_back(c);
  }
  return fm::makeArr(std::move(out));
}

struct Work {
  fm::Tx& t;
  int ti;
  Value tr;
  std::string head;
  Value held[2];
  Work(fm::Tx& tx, int i) : t(tx), ti(i), tr(tx.root().get("tracks").at((size_t)i)), head("t:" + text(tr.get("id")) + ":") {}
  std::vector<Value> list() const { return items(tr.get("tv").get("list")); }
  std::string cur() const { return text(tr.get("tv").get("cur")); }
  void setList(std::vector<Value> l, const std::string& cur) {
    fm::ObjBuilder b;
    b.set(K("cur"), Str(cur));
    b.set(K("list"), fm::makeArr(std::move(l)));
    tr = with(tr, "tv", b.build());
  }
  // what plays now goes into its entry
  Value stash(Value entry) {
    entry = with(with(entry, "clips", tr.get("clips").isArr() ? tr.get("clips") : fm::emptyArr()), "lanes", tr.get("lanes").isArr() ? tr.get("lanes") : fm::emptyArr());
    if (tr.find("tk")) entry = with(entry, "tk", tr.get("tk"));
    for (const char* k : kAuto) {
      Value mine;
      const Value all = t.root().get(k);
      const Value rest = lift(all, head, mine);
      if (mine.obj()->size()) { entry = with(entry, k, mine); t.set({Seg::key(K(k))}, rest); }
    }
    return entry;
  }
  // an entry's content plays; the entry keeps its id and name
  Value load(Value entry) {
    tr = with(with(tr, "clips", entry.get("clips").isArr() ? entry.get("clips") : fm::emptyArr()), "lanes", entry.get("lanes").isArr() ? entry.get("lanes") : fm::emptyArr());
    tr = entry.find("tk") ? with(tr, "tk", entry.get("tk")) : without(tr, "tk");
    for (const char* k : kAuto) if (entry.get(k).isObj() && entry.get(k).obj()->size()) t.set({Seg::key(K(k))}, lay(t.root().get(k), entry.get(k)));
    for (const char* k : kHeld) entry = without(entry, k);
    return entry;
  }
  void write() { t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti)}, tr); }
};
}  // namespace

const char* Song::noVersions(int ti) const {
  if (ti < 0 || ti >= (int)tracks.size()) return "Select a track first.";
  if (tracks[(size_t)ti].bus || tracks[(size_t)ti].group) return "Groups and returns have no versions, only the tracks in them.";
  if (tracks[(size_t)ti].frozen) return "This track is frozen. Unfreeze it to change its version.";
  if (liveOn) return "Versions belong to the song. Go back to Arrange to change them.";
  return nullptr;
}

bool Song::addVersion(int ti, bool copy, const std::string& name) {
  if (noVersions(ti)) return false;
  fm::Tx t = tx(copy ? "New version as a copy" : "New track version", false);
  Work w(t, ti);
  std::vector<Value> L = w.list();
  std::string cur = w.cur();
  if (L.empty()) { cur = "v" + fm::edits::newId(); L.push_back(with(fm::emptyObj(), "id", Str(cur))); }
  size_t at = 0;
  while (at + 1 < L.size() && text(L[at].get("id")) != cur) ++at;
  Value fresh = with(fm::emptyObj(), "id", Str("v" + fm::edits::newId()));
  if (!name.empty()) fresh = with(fresh, "name", Str(name));
  L[at] = w.stash(L[at]);
  if (copy) {
    Value c = with(L[at], "clips", ownIds(L[at].get("clips")));
    c = with(c, "id", fresh.get("id"));
    fresh = name.empty() ? without(c, "name") : with(c, "name", Str(name));
  }
  const std::string id = text(fresh.get("id"));
  L.push_back(w.load(fresh));
  w.setList(std::move(L), id);
  w.write();
  return done(t, false);
}

bool Song::useVersion(int ti, int i) {
  if (noVersions(ti) || i < 0 || i >= (int)tracks[(size_t)ti].versions.size() || i == tracks[(size_t)ti].version) return false;
  fm::Tx t = tx("Switch track version", false);
  Work w(t, ti);
  std::vector<Value> L = w.list();
  const size_t was = (size_t)tracks[(size_t)ti].version;
  L[was] = w.stash(L[was]);
  L[(size_t)i] = w.load(L[(size_t)i]);
  const std::string id = text(L[(size_t)i].get("id"));
  w.setList(std::move(L), id);
  w.write();
  return done(t, false);
}

bool Song::renameVersion(int ti, int i, const std::string& name) {
  if (ti < 0 || ti >= (int)tracks.size() || i < 0 || i >= (int)tracks[(size_t)ti].versions.size()) return false;
  fm::Tx t = tx("Rename track version", false);
  Work w(t, ti);
  std::vector<Value> L = w.list();
  if (text(L[(size_t)i].get("name")) == name) return false;
  L[(size_t)i] = name.empty() ? without(L[(size_t)i], "name") : with(L[(size_t)i], "name", Str(name));
  w.setList(std::move(L), w.cur());
  w.write();
  return done(t, false);
}

bool Song::deleteVersion(int ti, int i) {
  if (noVersions(ti) || i < 0 || i >= (int)tracks[(size_t)ti].versions.size()) return false;
  fm::Tx t = tx("Delete track version", false);
  Work w(t, ti);
  std::vector<Value> L = w.list();
  std::string cur = w.cur();
  if (i == tracks[(size_t)ti].version) {  // the one that plays: the one before it, or the first, plays instead
    const size_t to = i ? (size_t)i - 1 : 1;
    w.stash(L[(size_t)i]);
    L[to] = w.load(L[to]);
    cur = text(L[to].get("id"));
  }
  L.erase(L.begin() + i);
  if (L.size() < 2) w.tr = without(w.tr, "tv");  // one left: an ordinary track again
  else w.setList(std::move(L), cur);
  w.write();
  return done(t, false);
}

void Song::readVersions(const Value& t, Track& k) {
  const Value L = t.get("tv").get("list");
  const std::string cur = text(t.get("tv").get("cur"));
  if (L.size() < 2) return;
  for (size_t i = 0; i < L.size(); ++i) {
    k.versions.push_back(text(L.at(i).get("name")));
    if (text(L.at(i).get("id")) == cur) k.version = (int)i;
  }
}

Value relayVersions(const Value& t, const std::vector<TimeSeg>& segs) {
  std::vector<Value> L = items(t.get("tv").get("list"));
  bool any = false;
  for (Value& v : L) {
    if (v.get("clips").size()) { v = with(v, "clips", fm::makeArr(relayClips(items(v.get("clips")), segs))); any = true; }
    if (const Value tk = v.get("tk"); tk.isObj() && tk.get("a").isNum())
      for (const TimeSeg& g : segs)
        if (const double a = tk.get("a").num(); !g.copy && a >= g.a - 1e-6 && a < g.b - 1e-6) { v = with(v, "tk", with(tk, "a", Value::num(a - g.a + g.to))); break; }
    if (const Value P = v.get("pauto"); P.isObj() && P.obj()->size()) {
      Value np = P;
      const fm::ObjRep* o = P.obj();
      for (uint32_t i = 0; i < o->size(); ++i)
        if (o->valAt(i).size()) np = fm::objWith(np, o->keyAt(i), pointsValue(relayPoints(pointsOf(o->valAt(i)), segs)));
      v = with(v, "pauto", np);
      any = true;
    }
  }
  return any ? with(t.get("tv"), "list", fm::makeArr(std::move(L))) : Value();
}

}  // namespace fn::song
