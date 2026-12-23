// Fortuan Native: the VST3 plug-ins of a song. A plug-in's own settings are one long text only the plug-in can read. They are no
// part of the undo history (a plug-in has an undo of its own): the tracks name each plug-in by its key, and what is set in it
// lies beside the tracks in the saved file, view value "plugs" = {key: {st: settings as base64}}.
//   - 421Thalamus takes the settings once per opened song ("open" in the scene) and tells the app when they changed
//     (plugins/plugins.h, PluginHost::onState), so an undo or another edit never sets a plug-in back.
//   - One key is one plug-in in the engine. A duplicated track or device comes with the same key; here the copy gets its own.
//   - A device that leaves its song (copied, a preset, a template) carries its settings inside, as "state". Where it is put
//     into a song it becomes a new plug-in with these settings.
#include <cmath>
#include <algorithm>
#include <functional>
#include <map>
#include <unordered_set>

#include "devices/song_link.h"
#include "edits.h"
#include "song/song.h"

namespace fn::song {
namespace {
using fm::Value;

std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }

using Fix = std::function<Value(const Value& plug, const std::string& where)>;

Value fixDevice(const Value& d, const std::string& where, const Fix& f) {
  const Value p = dev::songPlug(d);
  if (!p.isObj()) return d;
  const Value q = f(p, where);
  return q.sameNode(p) ? d : with(d, d.get("preset").isStr() ? "vst3" : "p", q);
}

Value fixList(const Value& L, const std::string& where, const Fix& f) {
  std::vector<Value> out;
  bool any = false;
  for (size_t i = 0; i < L.size(); ++i) {
    const Value d = L.at(i);
    out.push_back(fixDevice(d, where + "/" + text(d.get("id")), f));
    any |= !out.back().sameNode(d);
  }
  return any ? fm::makeArr(std::move(out)) : L;
}

// the plug-ins of a track: its instrument, its effects, the effects of the other A / B version
Value fixTrack(Value t, const Fix& f) {
  const std::string id = text(t.get("id"));
  auto put = [&](Value& o, const char* k, const Value& v) { if (!v.sameNode(o.get(k))) o = with(o, k, v); };
  if (t.get("inst").isObj()) put(t, "inst", fixDevice(t.get("inst"), id, f));
  if (t.get("fx").size()) put(t, "fx", fixList(t.get("fx"), id, f));
  if (Value ab = t.get("fxAB"); ab.isObj()) {
    for (const char* k : {"a", "b"}) if (ab.get(k).size()) put(ab, k, fixList(ab.get(k), "ab " + id, f));
    put(t, "fxAB", ab);
  }
  return t;
}

void eachPlug(const Value& root, const std::function<void(const Value&, const std::string&)>& f) {
  const Fix look = [&](const Value& p, const std::string& where) { f(p, where); return p; };
  const Value T = root.get("tracks");
  for (size_t i = 0; i < T.size(); ++i) fixTrack(T.at(i), look);
  fixList(root.get("mfx"), "@master", look);
}

// every plug-in key anywhere in v (archived tracks too); `seen`: the steps of a history share nearly all they hold
void keysIn(const Value& v, std::unordered_set<const void*>& seen, std::set<std::string>& out) {
  if (v.isArr()) {
    if (v.size() && (v.at(0).isObj() || v.at(0).isArr())) for (size_t i = 0; i < v.size(); ++i) keysIn(v.at(i), seen, out);
    return;
  }
  const fm::ObjRep* o = v.obj();
  if (!o || !seen.insert(o).second) return;
  if (v.get("path").isStr() && v.get("key").isStr()) { out.insert(text(v.get("key"))); return; }
  for (uint32_t i = 0; i < o->size(); ++i) {
    const std::string& k = fm::keyText(o->keyAt(i));
    if (k != "clips" && k != "notes" && k != "pauto" && k != "lanes") keysIn(o->valAt(i), seen, out);
  }
}
}  // namespace

std::function<void(const std::string&)> Song::plugCopied;

std::string Song::plugState(const std::string& key) const { return text(fFile.view.get("plugs").get(key).get("st")); }

bool Song::setPlugState(const std::string& key, const std::string& st, bool byItself) {
  if (key.empty() || st.empty()) return false;
  const bool stays = byItself && !dirty();
  fPlugFrom.erase(key);
  std::vector<std::string> to{key};
  for (auto it = fPlugFrom.begin(); it != fPlugFrom.end();) {  // copies made a moment ago
    if (it->second != key) { ++it; continue; }
    to.push_back(it->first);
    it = fPlugFrom.erase(it);
  }
  Value P = fFile.view.get("plugs");
  if (!P.isObj()) P = fm::emptyObj();
  bool any = false;
  for (const std::string& k : to) {
    const Value one = P.get(k);
    if (text(one.get("st")) == st) continue;
    P = with(P, k.c_str(), with(one.isObj() ? one : fm::emptyObj(), "st", Value::str(st)));
    any = true;
  }
  if (!any) return false;
  setViewValue("plugs", P);
  if (stays) fViewDirty = false;
  else ++plugEdits;
  return true;
}

// The plug-in's device, wherever it stands: a track's instrument or effect, or an effect on the master.
namespace {
bool isPlug(const Value& d, const std::string& key) { const Value p = dev::songPlug(d); return p.isObj() && text(p.get("key")) == key; }
bool isOn(const Value& d) { const Value on = d.get("on"); return !(on.isBool() && !on.boolean()); }
// track: -1 = the master; slot: -1 = the instrument. False: it is not there.
bool findPlug(const Value& root, const std::string& key, int& track, int& slot, bool& on) {
  const Value T = root.get("tracks");
  for (size_t i = 0; i <= T.size(); ++i) {
    const bool master = i == T.size();
    const Value t = master ? Value() : T.at(i);
    if (!master && t.get("inst").isObj() && isPlug(t.get("inst"), key)) { track = (int)i; slot = -1; on = isOn(t.get("inst")); return true; }
    const Value F = master ? root.get("mfx") : t.get("fx");
    for (size_t k = 0; k < F.size(); ++k)
      if (isPlug(F.at(k), key)) { track = master ? -1 : (int)i; slot = (int)k; on = isOn(F.at(k)); return true; }
  }
  return false;
}
}  // namespace

int Song::plugOn(const std::string& key) const {
  int t = 0, slot = 0;
  bool on = true;
  return findPlug(fStore.root(), key, t, slot, on) ? (on ? 1 : 0) : -1;
}

void Song::setPlugOn(const std::string& key, bool on) {
  int t = 0, slot = 0;
  bool was = true;
  if (!findPlug(fStore.root(), key, t, slot, was) || was == on) return;
  if (slot >= 0) { setFxOn(t, slot, on); return; }
  mixSet(on ? "Instrument on" : "Instrument off", t, "inst", with(fStore.root().get("tracks").at((size_t)t).get("inst"), "on", Value::boolean(on)));
}

double Song::plugZoom(const std::string& key) const { return fFile.view.get("plugs").get(key).get("zm").num(); }

void Song::setPlugBases(const std::string& key, const std::map<std::string, double>& b) {
  const Value P = fFile.view.get("plugs"), one = P.get(key), was = one.get("b");
  bool same = (was.isObj() ? was.obj()->size() : 0) == b.size();
  for (auto& [k, v] : b) same = same && was.get(k).isNum() && std::fabs(was.get(k).num() - v) < 1e-9;
  if (same) return;
  fm::ObjBuilder o;
  for (auto& [k, v] : b) o.set(fm::key(k), Value::num(v));
  const Value to = one.isObj() ? one : fm::emptyObj();
  setViewValue("plugs", with(P.isObj() ? P : fm::emptyObj(), key.c_str(), b.empty() ? fm::objWithout(to, fm::key("b")) : with(to, "b", o.build())));
  ++plugEdits;
}

void Song::setPlugZoom(const std::string& key, double z) {
  if (std::fabs(plugZoom(key) - z) < 0.001) return;
  const Value P = fFile.view.get("plugs"), one = P.get(key);
  setViewValue("plugs", with(P.isObj() ? P : fm::emptyObj(), key.c_str(), with(one.isObj() ? one : fm::emptyObj(), "zm", Value::num(z))));
  ++plugEdits;
}

// Ilja, 23 Dec 2026: a plug-in's window opens by itself on its track, and one that was closed stays closed.
bool Song::plugShut(const std::string& key) const { return fFile.view.get("plugs").get(key).get("shut").isBool() && fFile.view.get("plugs").get(key).get("shut").boolean(); }

void Song::setPlugShut(const std::string& key, bool shut) {
  if (plugShut(key) == shut) return;
  const Value P = fFile.view.get("plugs"), one = P.get(key), to = one.isObj() ? one : fm::emptyObj();
  setViewValue("plugs", with(P.isObj() ? P : fm::emptyObj(), key.c_str(), shut ? with(to, "shut", Value::boolean(true)) : fm::objWithout(to, fm::key("shut"))));
  ++plugEdits;
}

// after a song was read: the keys it knows; tidy: settings of plug-ins that are gone for good go
void Song::openPlugs(bool tidy) {
  static uint64_t opened = 0;
  fOpenNo = ++opened;
  fPlugFrom.clear();
  fPlugKeys.clear();
  std::unordered_set<const void*> seen;
  keysIn(value(), seen, fPlugKeys);
  const Value P = fFile.view.get("plugs");
  if (!tidy || !P.isObj() || !P.obj()->size()) return;
  for (auto& s : fStore.undoSteps()) keysIn(s.before, seen, fPlugKeys);
  for (auto& s : fStore.redoSteps()) keysIn(s.after, seen, fPlugKeys);
  fm::ObjBuilder b;
  for (uint32_t i = 0; i < P.obj()->size(); ++i)
    if (fPlugKeys.count(fm::keyText(P.obj()->keyAt(i)))) b.set(P.obj()->keyAt(i), P.obj()->valAt(i));
  fFile.view = with(fFile.view, "plugs", b.build());
}

// before an edit goes into the store: every plug-in has a key of its own, and one that brings its settings is a new plug-in
void Song::settlePlugs(fm::Tx& tx) {
  struct At { std::string where, state; };
  std::map<std::string, At> was;
  std::map<std::string, std::vector<std::string>> now;  // key -> the places that use it
  bool fix = false;
  eachPlug(tx.root(), [&](const Value& p, const std::string& where) { now[text(p.get("key"))].push_back(where); });
  if (now.empty()) return;
  eachPlug(value(), [&](const Value& p, const std::string& where) { was[text(p.get("key"))] = {where, text(p.get("state"))}; });
  auto brings = [&](const Value& p) {  // settings that were not in this song before (an old song may hold them inside: those stay)
    const std::string st = text(p.get("state"));
    if (st.empty()) return false;
    auto w = was.find(text(p.get("key")));
    return w == was.end() || w->second.state != st;
  };
  for (auto& [k, L] : now) fix |= k.empty() || L.size() > 1;
  if (!fix) eachPlug(tx.root(), [&](const Value& p, const std::string&) { fix |= brings(p); });
  if (fix) {
    std::map<std::string, std::string> owner;  // the place that keeps the key: where it was, else the first
    for (auto& [k, L] : now) {
      auto w = was.find(k);
      owner[k] = w != was.end() && std::count(L.begin(), L.end(), w->second.where) ? w->second.where : L.front();
    }
    std::set<std::string> copied;
    Value P = fFile.view.get("plugs");
    if (!P.isObj()) P = fm::emptyObj();
    bool states = false;
    const Fix f = [&](const Value& p, const std::string& where) {
      const std::string k = text(p.get("key"));
      const bool own = brings(p);
      if (!own && !k.empty() && owner[k] == where) { owner[k] = "\n"; return p; }  // (the second at the same place is a copy too)
      const std::string n = "pl" + fm::edits::newId();
      std::string st = own ? text(p.get("state")) : text(P.get(k).get("st"));
      if (st.empty()) st = text(p.get("state"));
      if (!st.empty()) { P = with(P, n.c_str(), with(fm::emptyObj(), "st", Value::str(st))); states = true; }
      if (!own && !k.empty()) { fPlugFrom[n] = k; copied.insert(k); }
      fPlugKeys.insert(n);
      return with(fm::objWithout(p, fm::key("state")), "key", Value::str(n));
    };
    const Value T = tx.root().get("tracks");
    std::vector<std::pair<uint32_t, Value>> put;
    for (size_t i = 0; i < T.size(); ++i)
      if (Value t = fixTrack(T.at(i), f); !t.sameNode(T.at(i))) put.push_back({(uint32_t)i, t});
    const Value M = tx.root().get("mfx"), m = fixList(M, "@master", f);
    for (auto& [i, t] : put) tx.set({fm::Seg::key(fm::key("tracks")), fm::Seg::idx(i)}, t);
    if (!m.sameNode(M)) tx.set({fm::Seg::key(fm::key("mfx"))}, m);
    if (states) setViewValue("plugs", P);
    if (plugCopied) for (const std::string& k : copied) plugCopied(k);
  }
  for (auto& [k, L] : now) if (!k.empty()) fPlugKeys.insert(k);
}

// v (a song value, or one device) with the settings of its plug-ins inside, to leave this song
Value Song::withPlugStates(const Value& v) const {
  const Fix f = [&](const Value& p, const std::string&) {
    if (p.get("state").isStr() && plugState(text(p.get("key"))).empty()) return p;
    const std::string st = plugState(text(p.get("key")));
    return st.empty() ? p : with(p, "state", Value::str(st));
  };
  if (v.get("tracks").isArr()) {
    const Value T = v.get("tracks");
    std::vector<Value> out;
    for (size_t i = 0; i < T.size(); ++i) out.push_back(fixTrack(T.at(i), f));
    Value o = with(v, "tracks", fm::makeArr(std::move(out)));
    return v.get("mfx").size() ? with(o, "mfx", fixList(v.get("mfx"), "", f)) : o;
  }
  if (v.get("fx").isArr() || v.get("inst").isObj()) return fixTrack(v, f);
  return fixDevice(v, "", f);
}

// the engine's scene: each plug-in with its settings and the number of this opened song
Value Song::plugsInScene(const Value& sc) const {
  const Fix f = [&](const Value& p, const std::string&) {
    const std::string k = text(p.get("key"));
    Value q = with(p, "open", Value::num((double)fOpenNo));
    if (const Value st = fFile.view.get("plugs").get(k).get("st"); st.isStr()) q = with(q, "state", st);
    if (auto it = fPlugFrom.find(k); it != fPlugFrom.end()) q = with(q, "from", Value::str(it->second));
    return q;
  };
  Value out = sc;
  const Value N = sc.get("nodes");
  std::vector<Value> nodes;
  bool any = false;
  for (size_t i = 0; i < N.size(); ++i) {
    nodes.push_back(fixTrack(N.at(i), f));
    any |= !nodes.back().sameNode(N.at(i));
  }
  if (any) out = with(out, "nodes", fm::makeArr(std::move(nodes)));
  if (const Value M = sc.get("masterFx"), m = fixList(M, "", f); !m.sameNode(M)) out = with(out, "masterFx", m);
  return out;
}

}  // namespace fn::song
