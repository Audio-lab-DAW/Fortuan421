// Fortuan Native: a song change put together from many small ones (song_edit.h).
#include "ai/song_edit.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <unordered_map>

#include "devices/catalog.h"
#include "devices/song_link.h"
#include "edits.h"
#include "song/knobs.h"
#include "scene.h"

namespace fn::ai {
namespace {
using fm::key;

Value with(const Value& o, const char* k, Value v) { return v.isNull() ? fm::objWithout(o, key(k)) : fm::objWith(o, key(k), std::move(v)); }
double r4(double v) { return std::round(v * 1e4) / 1e4; }

}  // namespace

std::string textOf(const Value& v) { return v.isStr() ? std::string(v.str()) : ""; }
double numOf(const Value& v, double def) { return v.isNum() && !std::isnan(v.num()) ? v.num() : def; }

std::vector<Value> listOf(const Value& arr) {
  std::vector<Value> o;
  for (size_t i = 0; i < arr.size() && arr.isArr(); ++i) o.push_back(arr.at(i));
  return o;
}

double faderGain(double n) { return n <= 0.001 ? 0 : std::pow(10, song::taperDb(n) / 20); }
double faderPos(double gain) { return song::gainPos(gain); }

// ---------------------------------------------------------------------------------------------------- Edit
Edit::Edit(const Value& song) : tracks(listOf(song.get("tracks"))), fRoot(song) {}

Value Edit::build() const {
  const Value old = fRoot.get("tracks");
  bool same = old.isArr() && old.size() == tracks.size();
  for (size_t i = 0; same && i < tracks.size(); ++i) same = tracks[i].sameNode(old.at(i));
  return same ? fRoot : with(fRoot, "tracks", fm::makeArr(std::vector<Value>(tracks)));
}

int Edit::track(const std::string& id) const {
  for (size_t i = 0; i < tracks.size(); ++i) if (!id.empty() && textOf(tracks[i].get("id")) == id) return (int)i;
  return -1;
}
void Edit::set(int t, const char* k, Value v) { tracks[(size_t)t] = with(tracks[(size_t)t], k, std::move(v)); }
void Edit::setTop(const char* k, Value v) { fRoot = with(fRoot, k, std::move(v)); }

int Edit::addTrack(const std::string& kind, const std::string& name, const std::string& color, const std::string& id) {
  fm::ObjBuilder o;
  o.set(key("id"), vStr(id.empty() ? "t" + fm::edits::newId() : id));
  o.set(key("kind"), vStr(kind));
  o.set(key("name"), vStr(name));
  o.set(key("color"), vStr(color));
  o.set(key("vol"), vNum(0.8));
  o.set(key("pan"), vNum(0));
  o.set(key("mute"), vBool(false));
  o.set(key("solo"), vBool(false));
  o.set(key("fx"), fm::emptyArr());
  o.set(key("clips"), fm::emptyArr());
  tracks.push_back(o.build());
  return (int)tracks.size() - 1;
}

int Edit::addInstrument(const std::string& type, const std::string& name, const std::string& id) {
  const dev::DeviceDef* d = dev::Catalog::get().inst(type);
  if (!d) return -1;
  char c[16];
  std::snprintf(c, sizeof c, "#%06x", (unsigned)(d->color & 0xffffff));
  const int t = addTrack("inst", name, c, id);
  set(t, "inst", dev::newInst(*d));
  return t;
}

int Edit::addReturn(const std::string& fxType, const std::string& name, const Params& p, const std::string& id) {
  const int t = addTrack("return", name, "#6fb7c9", id);
  Params q{{"mix", vNum(100)}};
  q.insert(q.end(), p.begin(), p.end());
  addFx(t, fxType, "", q);
  return t;
}

int Edit::group(const std::vector<std::string>& ids, const std::string& name, const std::string& id) {
  std::string parent;
  bool first = true;
  for (auto& x : ids) {  // the group goes into the group all of them are in
    const int t = track(x);
    if (t < 0) continue;
    const std::string g = textOf(tracks[(size_t)t].get("grp"));
    if (first) parent = g;
    else if (g != parent) parent.clear();
    first = false;
  }
  const int at = addTrack("group", name, "#9aa3b5", id);
  Value g = tracks[(size_t)at];
  tracks.pop_back();
  if (!parent.empty()) g = with(g, "grp", vStr(parent));
  const std::string gid = textOf(g.get("id"));
  // a member that is a group brings its own members along
  std::set<std::string> moved(ids.begin(), ids.end());
  for (bool grew = true; grew;) {
    grew = false;
    for (auto& t : tracks) if (moved.count(textOf(t.get("grp"))) && moved.insert(textOf(t.get("id"))).second) grew = true;
  }
  std::vector<Value> out, members;
  size_t place = 0;
  for (auto& t : tracks) {
    const std::string x = textOf(t.get("id"));
    if (!moved.count(x)) { out.push_back(t); continue; }
    if (members.empty()) place = out.size();
    members.push_back(std::count(ids.begin(), ids.end(), x) ? with(t, "grp", vStr(gid)) : t);
  }
  members.insert(members.begin(), g);
  out.insert(out.begin() + (long)place, members.begin(), members.end());
  tracks = std::move(out);
  return track(gid);
}

void Edit::removeTrack(const std::string& id) {
  const int t = track(id);
  if (t < 0) return;
  const Value up = tracks[(size_t)t].get("grp");
  tracks.erase(tracks.begin() + t);
  for (auto& x : tracks) {
    if (textOf(x.get("grp")) == id) x = with(x, "grp", up);
    if (x.get("sends").find(id)) x = with(x, "sends", with(x.get("sends"), id.c_str(), Value()));
  }
}

bool Edit::feeds(const std::string& from, const std::string& to) const {
  std::set<std::string> seen;
  std::vector<std::string> todo{from};
  while (!todo.empty()) {
    const std::string x = todo.back();
    todo.pop_back();
    if (x == to) return true;
    const int t = track(x);
    if (t < 0 || !seen.insert(x).second) continue;
    const Value& v = tracks[(size_t)t];
    const std::string out = textOf(v.get("out")), grp = textOf(v.get("grp"));
    if (!out.empty() && out != "master") todo.push_back(out);
    else if (out.empty() && !grp.empty()) todo.push_back(grp);
    if (const fm::ObjRep* s = v.get("sends").obj())
      for (uint32_t i = 0; i < s->size(); ++i) if (numOf(s->valAt(i)) > 0) todo.push_back(fm::keyText(s->keyAt(i)));
  }
  return false;
}

std::vector<Value> Edit::fxOf(int t) const { return listOf(t < 0 ? fRoot.get("mfx") : tracks[(size_t)t].get("fx")); }
void Edit::putFx(int t, std::vector<Value> fx) {
  if (t < 0) setTop("mfx", fm::makeArr(std::move(fx)));
  else set(t, "fx", fm::makeArr(std::move(fx)));
}

std::string Edit::addFx(int t, const std::string& type, const std::string& preset, const Params& p, bool first) {
  const dev::DeviceDef* d = dev::Catalog::get().fx(type);
  if (!d) return "";
  const std::string id = "fx" + fm::edits::newId();
  dev::DeviceState s = dev::DeviceState::fresh(*d, id);
  for (auto& x : d->presets) if (x.id == preset) s.apply(*d, x);
  Value f = dev::fxValue(Value(), s), q = f.get("p");
  for (auto& [k, v] : p) q = with(q, k, v);
  f = with(f, "p", q);
  std::vector<Value> fx = fxOf(t);
  fx.insert(first ? fx.begin() : fx.end(), f);
  putFx(t, std::move(fx));
  return id;
}

bool Edit::editFx(int t, const std::string& fxId, const std::function<void(Value&)>& f) {
  std::vector<Value> fx = fxOf(t);
  for (auto& x : fx)
    if (textOf(x.get("id")) == fxId) { f(x); putFx(t, std::move(fx)); return true; }
  return false;
}
void Edit::setParam(int t, const std::string& fxId, const char* k, Value v) {
  editFx(t, fxId, [&](Value& f) { f = with(f, "p", with(f.get("p"), k, v)); });
}
void Edit::setBand(int t, const std::string& fxId, int band, const Params& p) {
  editFx(t, fxId, [&](Value& f) {
    std::vector<Value> b = listOf(f.get("p").get("bands"));
    while ((int)b.size() <= band) {  // a band that does nothing yet
      fm::ObjBuilder o;
      o.set(key("t"), vStr("peaking"));
      o.set(key("f"), vNum(1000));
      o.set(key("g"), vNum(0));
      o.set(key("q"), vNum(1));
      o.set(key("on"), vBool(false));
      o.set(key("sl"), vNum(12));
      o.set(key("pl"), vStr("st"));
      b.push_back(o.build());
    }
    for (auto& [k, v] : p) b[(size_t)band] = with(b[(size_t)band], k, v);
    f = with(f, "p", with(f.get("p"), "bands", fm::makeArr(std::move(b))));
  });
}
void Edit::removeFx(int t, const std::string& fxId) {
  std::vector<Value> fx = fxOf(t);
  fx.erase(std::remove_if(fx.begin(), fx.end(), [&](const Value& f) { return textOf(f.get("id")) == fxId; }), fx.end());
  putFx(t, std::move(fx));
}

void Edit::send(int t, const std::string& ret, double level) {
  Value s = tracks[(size_t)t].get("sends");
  set(t, "sends", fm::objWith(s.isObj() ? s : fm::emptyObj(), key(ret), vNum(std::clamp(level, 0.0, 1.0))));
}

Value noteValue(const GNote& n) {
  fm::ObjBuilder o;
  o.set(key("s"), vNum(r4(n.s)));
  o.set(key("l"), vNum(r4(n.l)));
  o.set(key("p"), vNum(n.p));
  o.set(key("v"), vNum(std::round(n.v * 1e3) / 1e3));
  return o.build();
}

std::string Edit::addClip(int t, double start, double len, const std::string& name, const std::vector<GNote>& notes) {
  const std::string id = "c" + fm::edits::newId();
  std::vector<GNote> ns = notes;
  std::stable_sort(ns.begin(), ns.end(), [](const GNote& a, const GNote& b) { return a.s != b.s ? a.s < b.s : a.p < b.p; });
  std::vector<Value> nv;
  for (auto& n : ns) nv.push_back(noteValue(n));
  fm::ObjBuilder c;
  c.set(key("id"), vStr(id));
  c.set(key("name"), vStr(name));
  c.set(key("start"), vNum(start));
  c.set(key("len"), vNum(len));
  c.set(key("off"), vNum(0));
  c.set(key("notes"), fm::makeArr(std::move(nv)));
  Value v = c.build();
  editClips(t, [&](std::vector<Value>& cs) { cs.push_back(v); });
  return id;
}
void Edit::editClips(int t, const std::function<void(std::vector<Value>&)>& f) {
  std::vector<Value> cs = listOf(tracks[(size_t)t].get("clips"));
  f(cs);
  set(t, "clips", fm::makeArr(std::move(cs)));
}

double Edit::lineAt(const std::string& pid, double beat, double own) const {
  const Value P = fRoot.get("pauto").get(pid);
  const size_t n = P.isArr() ? P.size() : 0;
  if (!n) return own;
  auto b = [&](size_t i) { return numOf(P.at(i).get("b")); };
  auto v = [&](size_t i) { return numOf(P.at(i).get("v")); };
  if (beat <= b(0)) return v(0);
  for (size_t i = 1; i < n; ++i)
    if (beat <= b(i)) return b(i) <= b(i - 1) ? v(i) : v(i - 1) + (v(i) - v(i - 1)) * (beat - b(i - 1)) / (b(i) - b(i - 1));
  return v(n - 1);
}

bool Edit::line(const std::string& pid, const std::string& label, double a, double b, const std::vector<std::pair<double, double>>& mid, double own) {
  if (fm::scene::truthy(fRoot.get("pautoOff").get(pid))) return false;  // a line that is switched off stays as it is
  auto pt = [](double beat, double v) {
    fm::ObjBuilder o;
    o.set(key("b"), vNum(r4(beat)));
    o.set(key("v"), vNum(r4(std::clamp(v, 0.0, 1.0))));
    return o.build();
  };
  std::vector<Value> out;
  const Value P = fRoot.get("pauto").get(pid);
  for (auto& x : listOf(P)) if (numOf(x.get("b")) < a - 1e-6) out.push_back(x);
  out.push_back(pt(a, lineAt(pid, a, own)));
  for (auto& [x, v] : mid) out.push_back(pt(std::clamp(x, a, b), v));
  out.push_back(pt(b, lineAt(pid, b, own)));
  for (auto& x : listOf(P)) if (numOf(x.get("b")) > b + 1e-6) out.push_back(x);
  auto put = [&](const char* top, Value v) {
    const Value o = fRoot.get(top);
    setTop(top, fm::objWith(o.isObj() ? o : fm::emptyObj(), key(pid), std::move(v)));
  };
  put("pauto", fm::makeArr(std::move(out)));
  if (!fRoot.get("pautoL").find(pid)) put("pautoL", vStr(label));
  return true;
}

std::vector<SongNote> notesOf(const Value& c) {
  std::vector<SongNote> out;
  const double start = numOf(c.get("start")), len = numOf(c.get("len")), off = numOf(c.get("off"));
  const Value ns = c.get("notes");
  for (size_t i = 0; ns.isArr() && i < ns.size(); ++i) {
    const Value n = ns.at(i);
    const double s = numOf(n.get("s"));
    if (s < off - 1e-6 || s >= off + len - 1e-6 || fm::scene::truthy(n.get("m"))) continue;
    out.push_back({start + s - off, numOf(n.get("l"), .25), numOf(n.get("v"), .8), (int)std::lround(numOf(n.get("p"), 60))});
  }
  return out;
}

// ---------------------------------------------------------------------------------------------------- mergeChange
namespace {
std::string idOf(const Value& v) { return v.isObj() ? textOf(v.get("id")) : ""; }
bool byId(const Value& a) {
  if (!a.isArr()) return false;
  for (size_t i = 0; i < a.size(); ++i) if (idOf(a.at(i)).empty()) return false;
  return true;
}

Value mergeLists(const Value& was, const Value& want, const Value& live) {
  std::unordered_map<std::string, Value> A, W;
  std::vector<std::string> a, w, l;
  for (auto& x : listOf(was)) { a.push_back(idOf(x)); A[a.back()] = x; }
  for (auto& x : listOf(want)) { w.push_back(idOf(x)); W[w.back()] = x; }
  std::unordered_map<std::string, Value> out;
  for (auto& x : listOf(live)) {
    const std::string id = idOf(x);
    const bool inA = A.count(id) > 0, inW = W.count(id) > 0;
    if (inA && !inW) continue;  // the change takes it out
    l.push_back(id);
    out[id] = inA ? mergeChange(A[id], W[id], x) : x;
  }
  for (auto& id : w) if (!A.count(id) && !out.count(id)) out[id] = W[id];  // the change brings it (one that is there stays)
  // the order: as it is now with the new ones behind their neighbour, or as the change orders them when it moves something
  auto common = [&](const std::vector<std::string>& v) {
    std::vector<std::string> o;
    for (auto& id : v) if (A.count(id) && W.count(id)) o.push_back(id);
    return o;
  };
  const bool moved = common(a) != common(w);
  std::vector<std::string> base, extra;
  if (moved) {
    for (auto& id : w) if (out.count(id)) base.push_back(id);
    extra = l;
  } else {
    base = l;
    extra = w;
  }
  std::set<std::string> have(base.begin(), base.end());
  for (size_t i = 0; i < extra.size(); ++i) {
    if (have.count(extra[i]) || !out.count(extra[i])) continue;
    size_t at = 0;
    for (size_t j = i; j-- > 0;) {
      auto it = std::find(base.begin(), base.end(), extra[j]);
      if (it != base.end()) { at = (size_t)(it - base.begin()) + 1; break; }
    }
    base.insert(base.begin() + (long)at, extra[i]);
    have.insert(extra[i]);
  }
  std::vector<Value> r;
  for (auto& id : base) r.push_back(out[id]);
  return fm::makeArr(std::move(r));
}
}  // namespace

Value mergeChange(const Value& was, const Value& want, const Value& live) {
  if (was.sameNode(want) || fm::equal(was, want)) return live;
  if (was.isObj() && want.isObj() && live.isObj()) {
    Value o = live;
    const fm::ObjRep *A = was.obj(), *W = want.obj();
    for (uint32_t i = 0; i < W->size(); ++i) {
      const Value *a = was.find(W->keyAt(i)), *l = live.find(W->keyAt(i));
      const Value& w = W->valAt(i);
      if (a && (a->sameNode(w) || fm::equal(*a, w))) continue;
      o = fm::objWith(o, W->keyAt(i), a && l ? mergeChange(*a, w, *l) : w);
    }
    for (uint32_t i = 0; i < A->size(); ++i) if (!want.find(A->keyAt(i))) o = fm::objWithout(o, A->keyAt(i));
    return o;
  }
  if (byId(was) && byId(want) && byId(live)) return mergeLists(was, want, live);
  return want;
}

}  // namespace fn::ai
