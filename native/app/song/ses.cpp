// Fortuan Native (task NUI stage 11): the clip launcher's data (S.ses = {v:1, sc:[{id,n}], sl:{trackId:{sceneId:clip}}, q})
// and its edits. Same shapes as the page (ftF8*): a slot clip is a normal clip with start 0 whose len is its loop length;
// scenes named "Dock N" are the loop dock's loops. Every edit is one undo step in the stage 2 store.
#include <algorithm>
#include <cmath>

#include "edits.h"
#include "json.h"
#include "scene.h"
#include "song/song.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
fm::KeyId K(const char* k) { return fm::key(k); }
Value N(double d) { return Value::num(d); }
Value Str(std::string_view s) { return Value::str(s); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, K(k), std::move(v)); }
Value without(const Value& o, const char* k) { return fm::objWithout(o, K(k)); }
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
std::string text(const Value& v) {
  if (v.isStr()) return std::string(v.str());
  if (v.isNum()) { std::string o; fm::json::writeNumber(o, v.num()); return o; }
  return "";
}
std::vector<Value> items(const Value& a) {
  std::vector<Value> r;
  for (size_t i = 0; i < a.size(); ++i) r.push_back(a.at(i));
  return r;
}
std::string rid() { return fm::edits::newId(); }
fm::Path sesP() { return {Seg::key(K("ses"))}; }

Value emptySes() {
  fm::ObjBuilder o;
  o.set(K("v"), N(1));
  o.set(K("sc"), fm::emptyArr());
  o.set(K("sl"), fm::emptyObj());
  return o.build();
}
Value sesOf(const Value& root) {
  Value s = root.get("ses");
  if (!s.isObj() || !s.get("sc").isArr()) return emptySes();
  if (!s.get("sl").isObj()) s = with(s, "sl", fm::emptyObj());
  return s;
}
// puts (or with a null clip removes) one slot; empty rows are dropped as the page's ftF8Done does
Value setSlotIn(Value s, const std::string& track, const std::string& scene, const Value& clip, bool remove) {
  Value sl = s.get("sl");
  Value row = sl.get(track.c_str());
  if (!row.isObj()) row = fm::emptyObj();
  row = remove ? without(row, scene.c_str()) : with(row, scene.c_str(), clip);
  bool empty = row.obj() && row.obj()->size() == 0;
  sl = empty ? without(sl, track.c_str()) : with(sl, track.c_str(), row);
  return with(s, "sl", sl);
}
Value slotClip(const Value& c, double len = -1) {
  Value x = c;
  x = with(x, "id", Str("c" + rid()));
  x = with(x, "start", N(0));
  if (len > 0) x = with(x, "len", N(len));
  for (const char* k : {"rg", "rgL", "envL"}) if (x.find(k)) x = without(x, k);
  return x;
}
}  // namespace

void Song::readSes() {
  ses = Session();
  Value S = fStore.root().get("ses");
  if (!S.isObj()) return;
  ses.q = num(S.get("q"), 1);
  Value sc = S.get("sc");
  for (size_t i = 0; i < sc.size(); ++i) ses.scenes.push_back({text(sc.at(i).get("id")), text(sc.at(i).get("n"))});
  Value sl = S.get("sl");
  if (const fm::ObjRep* o = sl.obj())
    for (uint32_t i = 0; i < o->size(); ++i) {
      std::string tid(fm::Keys::get().text(o->keyAt(i)));
      Value row = o->valAt(i);
      const fm::ObjRep* r = row.obj();
      if (!r) continue;
      for (uint32_t j = 0; j < r->size(); ++j) {
        std::string sid(fm::Keys::get().text(r->keyAt(j)));
        Value c = r->valAt(j);
        if (!c.isObj()) continue;
        Clip x;
        x.id = text(c.get("id"));
        x.name = text(c.get("name"));
        x.len = std::max(0.0625, num(c.get("len"), 4));
        x.off = num(c.get("off"));
        x.mute = fm::scene::truthy(c.get("mute"));
        x.buf = text(c.get("buf"));
        x.dur = num(c.get("dur"));
        Value N_ = c.get("notes");
        x.midi = N_.isArr();
        for (size_t q = 0; q < N_.size(); ++q) {
          Value n = N_.at(q);
          Note o2;
          o2.s = (float)(num(n.get("s")) - x.off);
          o2.l = (float)std::max(0.01, num(n.get("l"), 0.25));
          o2.v = (float)num(n.get("v"), 1);
          o2.p = (uint8_t)std::clamp((int)num(n.get("p"), 60), 0, 127);
          if (o2.s + o2.l <= 0 || o2.s >= x.len) continue;
          x.lo = std::min<int>(x.lo, o2.p);
          x.hi = std::max<int>(x.hi, o2.p);
          x.notes.push_back(o2);
        }
        ses.slots[tid][sid] = std::move(x);
      }
    }
}

std::string Song::addScene(const std::string& name) {
  fm::Tx t = tx("Add scene", false);
  Value s = sesOf(t.root());
  std::vector<Value> sc = items(s.get("sc"));
  std::string id = "sc" + rid();
  fm::ObjBuilder o;
  o.set(K("id"), Str(id));
  o.set(K("n"), Str(name.empty() ? "Scene " + std::to_string(sc.size() + 1) : name));
  sc.push_back(o.build());
  t.set(sesP(), with(s, "sc", fm::makeArr(std::move(sc))));
  return t.commit() ? id : "";
}

static int sceneIdx(const std::vector<Value>& sc, const std::string& id) {
  for (size_t i = 0; i < sc.size(); ++i) if (text(sc[i].get("id")) == id) return (int)i;
  return -1;
}

bool Song::renameScene(const std::string& id, const std::string& name) {
  fm::Tx t = tx("Rename scene", false);
  Value s = sesOf(t.root());
  std::vector<Value> sc = items(s.get("sc"));
  int i = sceneIdx(sc, id);
  if (i < 0) return false;
  sc[i] = with(sc[i], "n", Str(name));
  t.set(sesP(), with(s, "sc", fm::makeArr(std::move(sc))));
  return t.commit();
}

bool Song::deleteScene(const std::string& id) {
  fm::Tx t = tx("Delete scene", false);
  Value s = sesOf(t.root());
  std::vector<Value> sc = items(s.get("sc"));
  int i = sceneIdx(sc, id);
  if (i < 0) return false;
  sc.erase(sc.begin() + i);
  s = with(s, "sc", fm::makeArr(std::move(sc)));
  Value sl = s.get("sl");
  if (const fm::ObjRep* o = sl.obj()) {
    std::vector<std::string> tids;
    for (uint32_t k = 0; k < o->size(); ++k) tids.push_back(std::string(fm::Keys::get().text(o->keyAt(k))));
    for (const std::string& tid : tids) s = setSlotIn(s, tid, id, Value(), true);
  }
  t.set(sesP(), s);
  return t.commit();
}

bool Song::moveScene(const std::string& id, int dir) {
  fm::Tx t = tx("Move scene", false);
  Value s = sesOf(t.root());
  std::vector<Value> sc = items(s.get("sc"));
  int i = sceneIdx(sc, id), j = i + dir;
  if (i < 0 || j < 0 || j >= (int)sc.size()) return false;
  std::swap(sc[i], sc[j]);
  t.set(sesP(), with(s, "sc", fm::makeArr(std::move(sc))));
  return t.commit();
}

std::string Song::duplicateScene(const std::string& id) {
  fm::Tx t = tx("Duplicate scene", false);
  Value s = sesOf(t.root());
  std::vector<Value> sc = items(s.get("sc"));
  int i = sceneIdx(sc, id);
  if (i < 0) return "";
  std::string nid = "sc" + rid();
  fm::ObjBuilder o;
  o.set(K("id"), Str(nid));
  o.set(K("n"), Str(text(sc[i].get("n")) + " copy"));
  sc.insert(sc.begin() + i + 1, o.build());
  s = with(s, "sc", fm::makeArr(std::move(sc)));
  std::vector<std::pair<std::string, Value>> add;
  if (const fm::ObjRep* r = s.get("sl").obj())
    for (uint32_t k = 0; k < r->size(); ++k) {
      Value c = r->valAt(k).get(id.c_str());
      if (c.isObj()) add.push_back({std::string(fm::Keys::get().text(r->keyAt(k))), slotClip(c)});
    }
  for (auto& [tid, c] : add) s = setSlotIn(s, tid, nid, c, false);
  t.set(sesP(), s);
  return t.commit() ? nid : "";
}

int Song::scenesFromSections() {
  fm::Tx t = tx("Scenes from sections", false);
  Value s = sesOf(t.root());
  std::vector<Value> sc = items(s.get("sc"));
  int added = 0;
  for (const Section& x : sections) {
    bool have = false;
    for (const Value& v : sc) if (text(v.get("n")) == x.name) have = true;
    if (have || x.name.empty()) continue;
    fm::ObjBuilder o;
    o.set(K("id"), Str("sc" + rid()));
    o.set(K("n"), Str(x.name));
    sc.push_back(o.build());
    ++added;
  }
  if (!added) return 0;
  t.set(sesP(), with(s, "sc", fm::makeArr(std::move(sc))));
  return t.commit() ? added : 0;
}

bool Song::newSlotClip(const std::string& track, const std::string& scene, double len) {
  int ti = trackIndex(track);
  if (ti < 0 || tracks[ti].bus || tracks[ti].kind == "audio") return false;
  fm::Tx t = tx("New clip in a slot", false);
  Value s = sesOf(t.root());
  if (sceneIdx(items(s.get("sc")), scene) < 0) return false;
  fm::ObjBuilder o;
  o.set(K("id"), Str("c" + rid()));
  o.set(K("name"), Str("Clip"));
  o.set(K("start"), N(0));
  o.set(K("len"), N(std::max(1.0, len)));
  o.set(K("off"), N(0));
  o.set(K("notes"), fm::emptyArr());
  t.set(sesP(), setSlotIn(s, track, scene, o.build(), false));
  return t.commit();
}

bool Song::slotFromClip(const std::string& clipId, const std::string& scene, bool move) {
  int ti, ci;
  if (!findClip(clipId, ti, ci)) return false;
  fm::Tx t = tx(move ? "Move clip to a slot" : "Copy clip to a slot", false);
  Value root = t.root();
  Value c = root.get("tracks").at(ti).get("clips").at(ci);
  Value s = sesOf(root);
  if (sceneIdx(items(s.get("sc")), scene) < 0) return false;
  t.set(sesP(), setSlotIn(s, tracks[ti].id, scene, slotClip(c), false));
  if (move) {
    std::vector<Value> cl = items(root.get("tracks").at(ti).get("clips"));
    cl.erase(cl.begin() + ci);
    t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips"))}, fm::makeArr(std::move(cl)));
  }
  return t.commit();
}

bool Song::clearSlot(const std::string& track, const std::string& scene) {
  if (!ses.slot(track, scene)) return false;
  fm::Tx t = tx("Clear slot", false);
  t.set(sesP(), setSlotIn(sesOf(t.root()), track, scene, Value(), true));
  return t.commit();
}

bool Song::setSlotLen(const std::string& track, const std::string& scene, double len) {
  if (!ses.slot(track, scene)) return false;
  fm::Tx t = tx("Slot loop length", false);
  Value s = sesOf(t.root());
  Value c = s.get("sl").get(track.c_str()).get(scene.c_str());
  t.set(sesP(), setSlotIn(s, track, scene, with(c, "len", N(std::max(0.25, len))), false));
  return t.commit();
}

bool Song::setQuant(double q) {
  fm::Tx t = tx("Launch quantise", false);
  t.set(sesP(), with(sesOf(t.root()), "q", N(q)));
  return t.commit();
}

bool Song::moveSlot(const std::string& track, const std::string& from, const std::string& to, bool copy) {
  if (from == to || !ses.slot(track, from)) return false;
  fm::Tx t = tx(copy ? "Copy slot" : "Move slot", false);
  Value s = sesOf(t.root());
  Value c = s.get("sl").get(track.c_str()).get(from.c_str());
  if (sceneIdx(items(s.get("sc")), to) < 0 || !c.isObj()) return false;
  s = setSlotIn(s, track, to, slotClip(c), false);
  if (!copy) s = setSlotIn(s, track, from, Value(), true);
  t.set(sesP(), s);
  return t.commit();
}

bool Song::setSlotName(const std::string& track, const std::string& scene, const std::string& name) {
  if (!ses.slot(track, scene)) return false;
  fm::Tx t = tx("Rename clip", false);
  Value s = sesOf(t.root());
  Value c = s.get("sl").get(track.c_str()).get(scene.c_str());
  t.set(sesP(), setSlotIn(s, track, scene, with(c, "name", Str(name)), false));
  return t.commit();
}

std::string Song::dockClip(const std::string& clipId) {
  int ti, ci;
  if (!findClip(clipId, ti, ci)) return "";
  const std::string track = tracks[ti].id;
  fm::Tx t = tx("Park clip in the loop dock", false);
  Value root = t.root();
  Value c = root.get("tracks").at(ti).get("clips").at(ci);
  Value s = sesOf(root);
  std::vector<Value> sc = items(s.get("sc"));
  // the first dock scene where this track is free, else a new "Dock N"
  std::string scene;
  int nDock = 0;
  for (const Value& v : sc) {
    std::string n = text(v.get("n"));
    if (n.rfind("Dock ", 0) != 0) continue;
    ++nDock;
    if (scene.empty() && !s.get("sl").get(track.c_str()).get(text(v.get("id")).c_str()).isObj()) scene = text(v.get("id"));
  }
  if (scene.empty()) {
    scene = "sc" + rid();
    fm::ObjBuilder o;
    o.set(K("id"), Str(scene));
    o.set(K("n"), Str("Dock " + std::to_string(nDock + 1)));
    sc.push_back(o.build());
    s = with(s, "sc", fm::makeArr(std::move(sc)));
  }
  t.set(sesP(), setSlotIn(s, track, scene, slotClip(c), false));
  return t.commit() ? scene : "";
}

bool Song::placeScene(const std::string& scene, double at) {
  fm::Tx t = tx("Place scene in the song", false);
  Value root = t.root();
  Value s = sesOf(root);
  bool any = false;
  std::vector<std::pair<int, Value>> add;
  for (size_t ti = 0; ti < tracks.size(); ++ti) {
    Value c = s.get("sl").get(tracks[ti].id.c_str()).get(scene.c_str());
    if (!c.isObj()) continue;
    c = with(with(c, "id", Str("c" + rid())), "start", N(std::max(0.0, at)));
    add.push_back({(int)ti, c});
    any = true;
  }
  if (!any) return false;
  for (auto& [ti, c] : add) {
    std::vector<Value> cl = items(root.get("tracks").at(ti).get("clips"));
    cl.push_back(c);
    t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips"))}, fm::makeArr(std::move(cl)));
  }
  return t.commit();
}

std::string Song::trackClipsJson(const std::string& track) const {
  fm::scene::Options o;
  o.sampleRate = 48000;
  Value sc = fm::scene::build(value(), o);
  Value nodes = sc.get("nodes");
  for (size_t i = 0; i < nodes.size(); ++i) {
    Value n = nodes.at(i);
    if (text(n.get("id")) != track || !n.get("clips").isArr()) continue;
    return "{\"clips\":" + fm::json::toText(n.get("clips")) + "}";
  }
  return "";
}

std::string Song::slotClipsJson(const std::string& track, const std::string& scene, double at, double span) const {
  const Value c = fStore.root().get("ses").get("sl").get(track.c_str()).get(scene.c_str());
  if (!c.isObj() || !c.get("notes").isArr()) return "";
  const double len = std::max(0.25, num(c.get("len"), 4));
  std::vector<Value> out;
  int n = std::max(1, (int)std::ceil(span / len));
  for (int k = 0; k < n && k < 2000; ++k) {
    double b = at + k * len;
    fm::ObjBuilder o;
    o.set(K("s"), N(b));
    o.set(K("l"), N(len));
    o.set(K("off"), N(num(c.get("off"))));
    o.set(K("notes"), c.get("notes"));
    out.push_back(o.build());
  }
  return "{\"clips\":" + fm::json::toText(fm::makeArr(std::move(out))) + "}";
}

}  // namespace fn::song
