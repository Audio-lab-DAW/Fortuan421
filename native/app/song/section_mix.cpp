// Fortuan Native: a mix of its own for every section of the song (section_mix.h).
#include "song/section_mix.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <set>

#include "devices/catalog.h"
#include "devices/song_link.h"
#include "edits.h"
#include "json.h"
#include "scene.h"
#include "song/knobs.h"
#include "song/shape.h"
#include "song/song.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
fm::KeyId K(const char* k) { return fm::key(k); }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : ""; }
double num(const Value& v, double d) { return v.isNum() ? v.num() : v.isBool() ? (v.boolean() ? 1 : 0) : d; }
bool onOf(const Value& f) { const Value on = f.get("on"); return !(on.isBool() && !on.boolean()); }
double flag(const Value& v) { return fm::scene::truthy(v) ? 1 : 0; }

// the dials of an effect a section can have its own place for (nullptr: none, a plug-in or an unknown device)
const std::vector<dev::ParamDef>* dials(const Value& f) {
  if (dev::songPlug(f).isObj()) return nullptr;
  const dev::DeviceDef* d = dev::Catalog::get().fx(text(f.get("type")));
  return d && d->automates() ? &d->params : nullptr;
}
// the snapshot's entry of an effect, when it is still the same kind of device
Value entryOf(const Value& r, const Value& f) {
  const std::string id = text(f.get("id"));
  if (id.empty()) return Value();
  const Value q = r.get("fx").get(id);
  return q.isObj() && (q.get("t").isNull() || text(q.get("t")) == text(f.get("type"))) ? q : Value();
}
Value mixedFx(const Value& f, const Value& q) {
  if (!q.isObj()) return f;
  Value o = f;
  if (q.get("on").isBool() && mixSwitches(text(f.get("type"))) && onOf(q) != onOf(f)) o = fm::objWith(o, K("on"), Value::boolean(onOf(q)));
  const Value p = f.get("p"), w = q.get("p");
  if (const auto* L = w.isObj() ? dials(f) : nullptr) {
    Value n = p.isObj() ? p : fm::emptyObj();
    for (const dev::ParamDef& d : *L) {
      const double a = num(p.get(d.k), d.def), b = num(w.get(d.k), d.def);
      if (a != b) n = fm::objWith(n, fm::key(d.k), p.get(d.k).isBool() ? Value::boolean(b >= .5) : Value::num(b));
    }
    if (!p.isObj() ? n.obj()->size() > 0 : !n.sameNode(p)) o = fm::objWith(o, K("p"), n);
  }
  return o;
}
Value snapOf(const Value& root, const std::string& id, int* at = nullptr) {
  const Value L = root.get("snaps");
  for (size_t i = 0; !id.empty() && i < L.size(); ++i)
    if (text(L.at(i).get("id")) == id) { if (at) *at = (int)i; return L.at(i); }
  return Value();
}
double levelOf(const Value& sends, const std::string& rid) { return std::max(0.0, num(sends.get(rid), 0)); }
// a track's sends in a mix: the ones it holds; a send to a return that is newer than the mix stays as in the song
Value sendsOf(const Value& t, const Value& mix) {
  const Value own = t.get("sends"), s = mix.get(text(t.get("id"))).get("sends");
  if (!s.isObj()) return own;
  Value o = s;
  for (uint32_t i = 0; own.isObj() && i < own.obj()->size(); ++i)
    if (const std::string& k = fm::keyText(own.obj()->keyAt(i)); !s.find(k) && !mix.find(k)) o = fm::objWith(o, own.obj()->keyAt(i), own.obj()->valAt(i));
  return o;
}
// where a track sits in a mix. Whether its pan is split (song/split_pan.cpp) is the song's: a mix that was made the other way is
// turned into it, so it sounds the same (split) or sits in the middle of its two sides (not split)
struct Place { double pan, l, r; };
bool splitOf(const Value& t) { return fm::scene::truthy(t.get("split").get("on")); }
Place placeOf(const Value& t, const Value& mix) {
  auto read = [](const Value& v, double pan) { const Value s = v.get("split"); return Place{num(v.get("pan"), pan), num(s.get("l"), -1), num(s.get("r"), 1)}; };
  const Place own = read(t, 0);
  if (!mix.get("pan").isNum()) return own;
  const Place m = read(mix, 0);
  if (splitOf(t)) return splitOf(mix) ? m : Place{0, panSide(-1, m.pan), panSide(1, m.pan)};
  return {splitOf(mix) ? (panSide(m.l, m.pan) + panSide(m.r, m.pan)) / 2 : m.pan, own.l, own.r};
}
Value splitObj(bool on, const Place& p) {
  fm::ObjBuilder o;
  o.set(K("on"), Value::boolean(on));
  o.set(K("l"), Value::num(p.l));
  o.set(K("r"), Value::num(p.r));
  return o.build();
}
}  // namespace

bool mixSwitches(const std::string& type) { return !type.empty() && !fm::scene::noteFxType(type) && type != "sdly" && type != "sing"; }

Value mixedTrack(const Value& t, const Value& mix) {
  const Value r = mix.get(text(t.get("id")));
  if (!t.isObj() || !r.isObj()) return t;
  Value o = t;
  if (const Value v = r.get("vol"); v.isNum() && num(t.get("vol"), 0.8) != v.num()) o = fm::objWith(o, K("vol"), v);
  const Place own = placeOf(t, Value()), at = placeOf(t, r);
  if (at.pan != own.pan) o = fm::objWith(o, K("pan"), Value::num(at.pan));
  if (at.l != own.l || at.r != own.r) o = fm::objWith(o, K("split"), splitObj(true, at));
  for (const char* k : {"mute", "solo"})
    if (const Value v = r.get(k); !v.isNull() && flag(v) != flag(t.get(k))) o = fm::objWith(o, K(k), Value::boolean(flag(v) > 0));
  if (const Value s = sendsOf(t, mix); s.isObj()) {
    std::set<std::string> ks;
    for (const Value& x : {s, t.get("sends")}) for (uint32_t i = 0; x.isObj() && i < x.obj()->size(); ++i) ks.insert(fm::keyText(x.obj()->keyAt(i)));
    bool same = true;
    for (const std::string& k : ks) same = same && levelOf(s, k) == levelOf(t.get("sends"), k);
    if (!same) o = fm::objWith(o, K("sends"), s);
  }
  if (const Value F = t.get("fx"); F.size() && r.get("fx").isObj()) {
    std::vector<Value> xs;
    bool any = false;
    for (size_t i = 0; i < F.size(); ++i) {
      xs.push_back(mixedFx(F.at(i), entryOf(r, F.at(i))));
      any = any || !xs.back().sameNode(F.at(i));
    }
    if (any) o = fm::objWith(o, K("fx"), fm::makeArr(std::move(xs)));
  }
  return o;
}

// ---------------------------------------------------------------------------------------------------- the plan

const MixPlan::Var* MixPlan::var(const std::string& pid) const {
  for (const Var& v : vars) if (v.pid == pid) return &v;
  return nullptr;
}
int MixPlan::mixAt(double beat) const {
  int m = 0;
  for (const Seg& s : segs) { if (s.b > beat + 1e-9) break; m = s.m; }
  return m;
}
double MixPlan::at(const std::vector<double>& v, double beat) const {
  size_t i = 0;
  while (i + 1 < segs.size() && segs[i + 1].b <= beat + 1e-9) ++i;
  if (segs.empty()) return v.empty() ? 0 : v[0];
  const double to = v[segs[i].m];
  if (i == 0 || segs[i].fade <= 0 || beat >= segs[i].b + segs[i].fade) return to;
  const double was = v[segs[i - 1].m];
  return was + (to - was) * std::clamp((beat - segs[i].b) / segs[i].fade, 0.0, 1.0);
}

double Song::mixFade() const { return std::clamp(num(value().get("mixFade"), 1 / 16.0), 0.0, 1.0); }

// the snapshot of the section under a beat, read from the song value (the typed copy may not be made yet)
std::string Song::mixUnder(double beat) const {
  const Value L = value().get("sections");
  int r = -1;
  double at = 0;
  for (size_t i = 0; i < L.size(); ++i) {  // as sectionAt: the one that starts last
    const double s = num(L.at(i).get("start"), 0), len = std::max(0.25, num(L.at(i).get("len"), 4));
    if (beat >= s - 1e-9 && beat < s + len - 1e-9 && (r < 0 || s >= at)) { r = (int)i; at = s; }
  }
  const std::string id = r < 0 ? "" : text(L.at((size_t)r).get("mix"));
  return snapOf(value(), id).get("d").isObj() ? id : "";
}

std::string Song::sectionMix(int i) const {
  return i >= 0 && i < (int)sections.size() && snapOf(value(), sections[i].mix).isObj() ? sections[i].mix : "";
}
std::string Song::mixName(const std::string& id) const { return text(snapOf(value(), id).get("name")); }

const MixPlan& Song::mixPlan() const {
  static const MixPlan none;
  if (liveOn || playOnly) return none;  // a Live page and clips on their own have a time of their own
  if (fPlanOf.sameNode(value()) && fPlan) return *fPlan;
  auto P = std::make_shared<MixPlan>();
  fPlanOf = value();
  fPlan = P;
  const Value& S = value();
  std::set<double> cuts{0};
  bool any = false;
  for (size_t i = 0; i < sections.size(); ++i) {
    any = any || !sectionMix((int)i).empty();
    cuts.insert(std::max(0.0, sections[i].start));
    cuts.insert(std::max(0.0, sections[i].start + sections[i].len));
  }
  if (!any) return *P;
  P->ids = {""};
  P->d = {Value()};
  for (double b : cuts) {
    const std::string id = sectionMix(sectionAt(b));
    int m = 0;
    while (m < (int)P->ids.size() && P->ids[m] != id) ++m;
    if (m == (int)P->ids.size()) { P->ids.push_back(id); P->d.push_back(snapOf(S, id).get("d")); }
    if (!P->segs.empty() && P->segs.back().m == m) continue;
    P->segs.push_back({b, m, 0});
  }
  for (size_t i = 1; i < P->segs.size(); ++i) {
    P->segs[i].fade = mixFade() * barBeats(P->segs[i].b);
    if (i + 1 < P->segs.size()) P->segs[i].fade = std::min(P->segs[i].fade, P->segs[i + 1].b - P->segs[i].b);
  }
  const size_t M = P->ids.size();
  auto add = [&](MixPlan::Var::Kind kind, std::string pid, int ti, std::vector<double> v, bool always = false) {
    if (always || std::any_of(v.begin(), v.end(), [&](double x) { return x != v[0]; })) P->vars.push_back({kind, std::move(pid), ti, std::move(v)});
  };
  auto each = [&](auto f) { std::vector<double> v(M); for (size_t m = 0; m < M; ++m) v[m] = f(m); return v; };
  const Value T = S.get("tracks");
  P->mute.assign(M, std::vector<char>(T.size(), 0));
  P->solo = P->mute;
  bool switches = false;  // some Mute or Solo is not the same everywhere: then any track's level may change
  for (size_t i = 0; i < T.size(); ++i)
    for (size_t m = 0; m < M; ++m) {
      const Value t = T.at(i), r = P->d[m].get("tracks").get(text(t.get("id")));
      P->mute[m][i] = flag(m && !r.get("mute").isNull() ? r.get("mute") : t.get("mute")) > 0;
      P->solo[m][i] = flag(m && !r.get("solo").isNull() ? r.get("solo") : t.get("solo")) > 0;
      switches = switches || P->mute[m][i] != P->mute[0][i] || P->solo[m][i] != P->solo[0][i];
    }
  for (size_t i = 0; i < T.size(); ++i) {
    const Value t = T.at(i);
    const std::string id = text(t.get("id")), head = "t:" + id + ":";
    std::vector<Value> r(M);
    for (size_t m = 1; m < M; ++m) r[m] = P->d[m].get("tracks").get(id);
    add(MixPlan::Var::Vol, head + "vol", (int)i, each([&](size_t m) { return num(r[m].get("vol"), num(t.get("vol"), 0.8)); }), switches);
    std::vector<Place> at;
    for (size_t m = 0; m < M; ++m) at.push_back(placeOf(t, r[m]));
    add(MixPlan::Var::Pan, head + "pan", (int)i, each([&](size_t m) { return at[m].pan; }));
    if (splitOf(t)) {
      add(MixPlan::Var::Pan, head + "panl", (int)i, each([&](size_t m) { return at[m].l; }));
      add(MixPlan::Var::Pan, head + "panr", (int)i, each([&](size_t m) { return at[m].r; }));
    }
    if (text(t.get("kind")) != "return") {
      std::set<std::string> to;
      std::vector<Value> sent(M);  // the sends in each mix
      for (size_t m = 0; m < M; ++m) {
        const Value s = sent[m] = sendsOf(t, P->d[m].get("tracks"));
        for (uint32_t k = 0; s.isObj() && k < s.obj()->size(); ++k) to.insert(fm::keyText(s.obj()->keyAt(k)));
      }
      for (const std::string& rid : to)
        if (rid != id && trackIndex(rid) >= 0)
          add(MixPlan::Var::Send, head + "sd-" + rid, (int)i, each([&](size_t m) { return std::min(1.0, levelOf(sent[m], rid)); }));
    }
    const Value F = t.get("fx");
    for (size_t j = 0; j < F.size(); ++j) {
      const Value f = F.at(j);
      std::vector<Value> q(M);
      bool has = false;
      for (size_t m = 1; m < M; ++m) { q[m] = entryOf(r[m], f); has = has || q[m].isObj(); }
      if (!has) continue;
      const std::string fh = "f:" + id + ":" + text(f.get("id")) + ":";
      if (mixSwitches(text(f.get("type")))) add(MixPlan::Var::Gate, fh + "@on", (int)i, each([&](size_t m) { return onOf(q[m].get("on").isBool() ? q[m] : f) ? 1.0 : 0.0; }));
      if (const auto* L = dials(f))
        for (const dev::ParamDef& d : *L) add(MixPlan::Var::Fx, fh + d.k, (int)i, each([&](size_t m) { return num((q[m].get("p").isObj() ? q[m] : f).get("p").get(d.k), d.def); }));
    }
  }
  add(MixPlan::Var::Master, "ms", -1, each([&](size_t m) { return std::clamp(num(P->d[m].get("master"), num(S.get("master"), 0)), -60.0, 6.0); }));
  return *P;
}

bool Song::sectionRuled(const std::string& pid) const {
  const MixPlan& P = mixPlan();
  if (!P || !P.var(pid)) return false;
  auto it = pauto.find(pid);
  if (it == pauto.end() || it->second.empty() || laneOff(pid)) return true;
  const int t = trackIndex(pidTrack(pid));
  return t >= 0 && !tracks[t].read;
}
bool Song::sectionValue(const std::string& pid, double beat, double& v) const {
  if (!sectionRuled(pid)) return false;
  const MixPlan& P = mixPlan();
  v = P.at(P.var(pid)->v, beat);
  return true;
}

// ---------------------------------------------------------------------------------------------------- what the screen shows

Value Song::mixedSong(const Value& root, const std::string& id) const {
  const Value d = snapOf(root, id).get("d");
  if (!d.isObj()) return root;
  const Value T = root.get("tracks"), R = d.get("tracks");
  std::vector<Value> xs;
  bool any = false;
  for (size_t i = 0; i < T.size(); ++i) {
    xs.push_back(mixedTrack(T.at(i), R));
    any = any || !xs.back().sameNode(T.at(i));
  }
  Value S = any ? fm::objWith(root, K("tracks"), fm::makeArr(std::move(xs))) : root;
  if (d.get("master").isNum() && num(root.get("master"), 0) != d.get("master").num()) S = fm::objWith(S, K("master"), d.get("master"));
  return S;
}
const Value& Song::shown() const {
  if (fMixId.empty()) return value();
  if (!fShownOf.sameNode(value()) || fShownId != fMixId || fShown.isNull()) {
    fShown = mixedSong(value(), fMixId);
    fShownOf = value();
    fShownId = fMixId;
  }
  return fShown;
}

bool Song::showMixAt(double beat) {
  fMixBeat = beat;
  const std::string id = liveOn ? "" : mixUnder(beat);
  if (id == fMixId) return false;
  fMixId = id;
  takeMix();
  return true;
}
// the typed copy takes the mix that shows, without reading the song's clips and notes again
void Song::takeMix() {
  const Value& S = shown();
  const Value T = S.get("tracks");
  for (size_t i = 0; i < tracks.size() && i < T.size(); ++i) {
    const Value t = T.at(i);
    Track& k = tracks[i];
    k.mute = fm::scene::truthy(t.get("mute"));
    k.solo = fm::scene::truthy(t.get("solo"));
    k.vol = num(t.get("vol"), 0.8);
    k.pan = num(t.get("pan"), 0);
    k.split = splitOf(t);
    k.panL = num(t.get("split").get("l"), -1);
    k.panR = num(t.get("split").get("r"), 1);
    k.sends.clear();
    const Value s = t.get("sends");
    for (uint32_t q = 0; s.isObj() && q < s.obj()->size(); ++q) k.sends.push_back({fm::keyText(s.obj()->keyAt(q)), num(s.obj()->valAt(q), 0)});
    const Value F = t.get("fx");
    for (size_t j = 0; j < k.fx.size() && j < F.size(); ++j) k.fx[j].on = onOf(F.at(j));
  }
  masterDb = std::clamp(num(S.get("master"), 0), -60.0, 6.0);
  mutesOver();
  ++version;
}

// ---------------------------------------------------------------------------------------------------- the hand

// `v` is the new value of a track's key (track -1: of the song's), made from what shows. What belongs to the mix of the section
// that shows goes into it, the rest into the song.
void Song::putMix(fm::Tx& x, int track, const char* key, Value v) {
  const std::string k(key);
  if (k == "mute" && track >= 0 && track < (int)tracks.size())  // the part that plays holds this Mute: it goes in there
    if (const int i = heardPart(tracks[(size_t)track].id); i >= 0 && partMix(i).mutes.count(tracks[(size_t)track].id)) {
      const fm::Path at{Seg::key(K("sections")), Seg::idx((uint32_t)i), Seg::key(K("snap"))};
      x.set(at, fm::objWith(x.root().get("sections").at((size_t)i).get("snap"), fm::key(partMutePid(tracks[(size_t)track].id)), Value::num(flag(v))));
      return;
    }
  const fm::Path own = track < 0 ? fm::Path{Seg::key(K(key))} : fm::Path{Seg::key(K("tracks")), Seg::idx((uint32_t)track), Seg::key(K(key))};
  int at = -1;
  const Value root = x.root();
  const bool level = track < 0 ? k == "master" : k == "vol" || k == "pan" || k == "split" || k == "mute" || k == "solo" || k == "sends";
  const Value snap = level || (track >= 0 && k == "fx") ? snapOf(root, fMixId, &at) : Value();
  if (!snap.get("d").isObj() || v.isNull()) { x.set(own, std::move(v)); return; }
  ++mixWrites;
  const fm::Path in{Seg::key(K("snaps")), Seg::idx((uint32_t)at), Seg::key(K("d"))};
  auto put = [&](const Value& d) { fm::Path p = in; x.set(p, d); };
  const Value d = snap.get("d");
  if (track < 0) { put(fm::objWith(d, K("master"), v)); return; }
  const Value t = root.get("tracks").at((size_t)track);
  const std::string id = text(t.get("id"));
  const Value R = d.get("tracks").isObj() ? d.get("tracks") : fm::emptyObj();
  Value r = R.get(id).isObj() ? R.get(id) : fm::emptyObj();
  if (k == "pan" || k == "split") {  // a track's place goes in whole
    bool on = splitOf(t);
    Place p = placeOf(t, r);
    if (k == "pan") p.pan = v.num();
    else {
      if (const bool to = fm::scene::truthy(v.get("on")); to != on) {  // split or not: the whole song, and what it has outside this mix stays where it sounds
        const Place o = placeOf(fm::objWith(t, K("split"), splitObj(to, placeOf(t, Value()))), t);
        x.set(own, splitObj(to, o));
        x.set({Seg::key(K("tracks")), Seg::idx((uint32_t)track), Seg::key(K("pan"))}, Value::num(o.pan));
        on = to;
      }
      p.l = num(v.get("l"), -1);
      p.r = num(v.get("r"), 1);
    }
    r = fm::objWith(r, K("pan"), Value::num(p.pan));
    r = on ? fm::objWith(r, K("split"), splitObj(true, p)) : fm::objWithout(r, K("split"));
    put(fm::objWith(d, K("tracks"), fm::objWith(R, fm::key(id), r)));
    return;
  }
  if (level) { put(fm::objWith(d, K("tracks"), fm::objWith(R, fm::key(id), fm::objWith(r, K(key), v)))); return; }
  // the effects: a dial or a switch that is not where it showed goes into the mix, and the song keeps its own place of it
  const Value F = t.get("fx");
  Value Q = r.get("fx").isObj() ? r.get("fx") : fm::emptyObj();
  std::vector<Value> xs;
  bool mix = false, song = v.size() != F.size();
  for (size_t i = 0; i < v.size(); ++i) {
    Value f = v.at(i), g;
    const std::string fid = text(f.get("id"));
    for (size_t j = 0; j < F.size() && !fid.empty(); ++j) if (text(F.at(j).get("id")) == fid) g = F.at(j);
    Value q = g.isObj() ? Q.get(fid) : Value();
    if (q.isObj() && text(f.get("type")) != text(g.get("type"))) { Q = fm::objWithout(Q, fm::key(fid)); mix = true; q = Value(); }  // another device in its place
    if (q.isObj() && !entryOf(r, g).isObj()) q = Value();
    if (q.isObj()) {
      const Value was = mixedFx(g, q), q0 = q;
      if (mixSwitches(text(f.get("type")))) {
        if (onOf(f) != onOf(was)) q = fm::objWith(q, K("on"), Value::boolean(onOf(f)));
        if (onOf(f) != onOf(g)) f = fm::objWith(f, K("on"), Value::boolean(onOf(g)));
      }
      if (const auto* L = q.get("p").isObj() ? dials(g) : nullptr) {
        const Value gp = g.get("p"), wp = was.get("p");
        Value qp = q.get("p"), fp = f.get("p").isObj() ? f.get("p") : fm::emptyObj();
        for (const dev::ParamDef& p : *L) {
          const double n = num(fp.get(p.k), p.def);
          if (n != num(wp.get(p.k), p.def)) qp = fm::objWith(qp, fm::key(p.k), Value::num(n));
          if (n == num(gp.get(p.k), p.def)) continue;
          fp = gp.get(p.k).isNull() ? fm::objWithout(fp, fm::key(p.k)) : fm::objWith(fp, fm::key(p.k), gp.get(p.k));
        }
        if (!qp.sameNode(q.get("p"))) q = fm::objWith(q, K("p"), qp);
        if (!fp.sameNode(f.get("p")) && f.get("p").isObj()) f = fm::objWith(f, K("p"), fp);
      }
      if (!q.sameNode(q0)) { Q = fm::objWith(Q, fm::key(fid), q); mix = true; }
      if (!f.sameNode(g) && fm::json::toText(f) == fm::json::toText(g)) f = g;
    }
    song = song || i >= F.size() || !f.sameNode(F.at(i));
    xs.push_back(f);
  }
  if (mix) put(fm::objWith(d, K("tracks"), fm::objWith(R, fm::key(id), fm::objWith(r, K("fx"), Q))));
  if (song || !mix) x.set(own, fm::makeArr(std::move(xs)));
}

// Before every step: an effect whose switch is not the same in every mix is in the engine's scene also while it is off, with a
// switch the engine turns (f.sx; fm::scene::fxInScene). The mark follows the sections and the snapshots.
void Song::markSwitched(fm::Tx& x) const {
  const Value R = x.root(), &W = value();
  auto same = [&](const char* k) { return R.get(k).sameNode(W.get(k)); };
  if (same("tracks") && same("sections") && same("snaps")) return;
  std::set<std::string> ids, before;
  for (const Value* S : {&R, &W}) {
    const Value L = S->get("sections");
    for (size_t i = 0; i < L.size(); ++i) if (const std::string m = text(L.at(i).get("mix")); !m.empty()) (S == &R ? ids : before).insert(m);
  }
  if (ids.empty() && before.empty()) return;
  std::vector<Value> mixes;
  for (const std::string& id : ids) if (const Value d = snapOf(R, id).get("d"); d.isObj()) mixes.push_back(d.get("tracks"));
  const Value T = R.get("tracks");
  for (size_t i = 0; i < T.size(); ++i) {
    const Value F = T.at(i).get("fx");
    for (size_t j = 0; j < F.size(); ++j) {
      const Value f = F.at(j);
      bool want = false;
      if (mixSwitches(text(f.get("type"))))
        for (const Value& m : mixes) if (const Value q = entryOf(m.get(text(T.at(i).get("id"))), f); q.get("on").isBool() && onOf(q) != onOf(f)) want = true;
      if (want == fm::scene::truthy(f.get("sx"))) continue;
      const fm::Path p{Seg::key(K("tracks")), Seg::idx((uint32_t)i), Seg::key(K("fx")), Seg::idx((uint32_t)j)};
      if (want) { fm::Path q = p; q.push_back(Seg::key(K("sx"))); x.set(q, Value::boolean(true)); }
      else x.erase(p, K("sx"));
    }
  }
}

// ---------------------------------------------------------------------------------------------------- sections and snapshots

Value Song::captureMix(bool settings) const {
  fm::ObjBuilder tr;
  const Value T = shown().get("tracks");
  for (size_t i = 0; i < T.size(); ++i) {
    const Value t = T.at(i);
    fm::ObjBuilder r;
    r.set(K("vol"), t.get("vol").isNum() ? t.get("vol") : Value::num(0.8));
    r.set(K("pan"), t.get("pan").isNum() ? t.get("pan") : Value::num(0));
    if (t.get("split").isObj()) r.set(K("split"), t.get("split"));
    r.set(K("mute"), Value::boolean(fm::scene::truthy(t.get("mute"))));
    r.set(K("solo"), Value::boolean(fm::scene::truthy(t.get("solo"))));
    r.set(K("sends"), t.get("sends").isObj() ? t.get("sends") : fm::emptyObj());
    r.set(K("pre"), t.get("sendPre").isObj() ? t.get("sendPre") : fm::emptyObj());
    fm::ObjBuilder fx;
    const Value F = t.get("fx");
    for (size_t j = 0; j < F.size(); ++j) {
      const Value f = F.at(j);
      fm::ObjBuilder q;
      q.set(K("on"), Value::boolean(onOf(f)));
      if (settings) { q.set(K("t"), Value::str(text(f.get("type")))); q.set(K("p"), f.get("p").isObj() ? f.get("p") : fm::emptyObj()); }
      if (const std::string fid = fm::scene::idText(f.get("id")); !fid.empty()) fx.set(fm::key(fid), q.build());
    }
    r.set(K("fx"), fx.build());
    if (const std::string id = fm::scene::idText(t.get("id")); !id.empty()) tr.set(fm::key(id), r.build());
  }
  fm::ObjBuilder d;
  d.set(K("tracks"), tr.build());
  d.set(K("master"), Value::num(masterDb));
  return d.build();
}

std::string Song::keepMix(const std::string& name) {
  const std::string id = fm::edits::newId();
  fm::ObjBuilder b;
  b.set(K("id"), Value::str(id));
  b.set(K("name"), Value::str(name));
  b.set(K("at"), Value::num(std::round(std::chrono::duration<double, std::milli>(std::chrono::system_clock::now().time_since_epoch()).count())));
  b.set(K("d"), captureMix());
  return addSnap(b.build()) ? id : "";
}
bool Song::addSnap(Value s) {
  fm::Tx x = tx(named("Save snapshot").c_str(), false);
  std::vector<Value> xs;
  const Value L = x.root().get("snaps");
  for (size_t i = 0; i < L.size(); ++i) xs.push_back(L.at(i));
  xs.push_back(std::move(s));
  x.set({Seg::key(K("snaps"))}, fm::makeArr(std::move(xs)));
  return done(x, false);
}

bool Song::setSectionMix(const std::vector<int>& which, const std::string& id) {
  fm::Tx x = tx(id.empty() ? "Section without its own mix" : "Mix for a section", false);
  const Value L = x.root().get("sections");
  std::vector<Value> xs;
  bool any = false;
  for (size_t i = 0; i < L.size(); ++i) {
    Value s = L.at(i);
    if (std::count(which.begin(), which.end(), (int)i) && text(s.get("mix")) != id) {
      s = id.empty() ? fm::objWithout(s, K("mix")) : fm::objWith(s, K("mix"), Value::str(id));
      any = true;
    }
    xs.push_back(s);
  }
  if (!any) return false;
  x.set({Seg::key(K("sections"))}, fm::makeArr(std::move(xs)));
  return done(x, false);
}
std::string Song::newSectionMix(int i) {
  if (i < 0 || i >= (int)sections.size()) return "";
  std::string name = sections[i].name.empty() ? "Section" : sections[i].name;
  const Value L = value().get("snaps");
  auto taken = [&](const std::string& n) { for (size_t k = 0; k < L.size(); ++k) if (text(L.at(k).get("name")) == n) return true; return false; };
  if (taken(name)) { int n = 2; while (taken(name + " " + std::to_string(n))) ++n; name += " " + std::to_string(n); }
  label("Mix for a section");
  const std::string id = keepMix(name);
  if (id.empty()) return "";
  amendNext();
  setSectionMix({i}, id);
  return id;
}
bool Song::mixesOn() const { return (bool)mixPlan(); }
bool Song::setMixFade(double bars) {
  if (std::fabs(bars - mixFade()) < 1e-9) return false;
  setTop("mixFade", Value::num(std::clamp(bars, 0.0, 1.0)), "Fade between section mixes");
  return true;
}

// ---------------------------------------------------------------------------------------------------- the engine's list

namespace {
// the steps of one knob: v = its place 0..1 in each mix. fade false: it jumps (whole numbers)
std::vector<Pt> stepsOf(const MixPlan& P, const std::vector<double>& v, bool fade) {
  std::vector<Pt> o;
  auto dot = [&](double b, double y) { Pt p; p.b = b; p.v = y; o.push_back(p); };
  dot(P.segs[0].b, v[P.segs[0].m]);
  for (size_t i = 1; i < P.segs.size(); ++i) {
    const double was = v[P.segs[i - 1].m], now = v[P.segs[i].m], b = P.segs[i].b;
    if (was == now) continue;
    const double f = fade ? P.segs[i].fade : 0;
    if (f > 1e-6) { dot(b, was); dot(b + f, now); }
    else { dot(b - 1e-6, was); dot(b, now); }  // on the section's first beat it is there
  }
  return o;
}
void addPts(std::string& o, const std::vector<Pt>& pts) {
  o += ",\"pts\":[";
  for (size_t i = 0; i < pts.size(); ++i) {
    if (i) o += ',';
    fm::json::writeNumber(o, pts[i].b); o += ',';
    fm::json::writeNumber(o, pts[i].v); o += ',';
    fm::json::writeNumber(o, pts[i].c);
  }
  o += "]";
}
void addMap(std::string& o, const std::vector<double>& m) {
  o += ",\"map\":[";
  for (size_t i = 0; i < m.size(); ++i) { if (i) o += ','; fm::json::writeNumber(o, m[i]); }
  o += "]";
}
}  // namespace

std::vector<Pt> Song::sectionSteps(const std::string& pid, const Knob& k) const {
  const MixPlan& P = mixPlan();
  const MixPlan::Var* q = P ? P.var(pid) : nullptr;
  if (!q) return {};
  std::vector<double> v;
  for (double x : q->v) v.push_back(k.norm(x));
  return stepsOf(P, v, !(k.def && k.def->count));
}

std::vector<char> Song::heardIn(int track, const std::vector<std::string>& only) const {
  const MixPlan& P = mixPlan();
  std::vector<char> o;
  for (size_t m = 0; m < P.ids.size(); ++m) {
    const bool solo = only.empty() && std::count(P.solo[m].begin(), P.solo[m].end(), 1) > 0;
    o.push_back(audibleWith(track, solo, P.mute[m], P.solo[m]));
  }
  return o;
}

// a volume lane rules, but a section that mutes the track still silences it
std::vector<Pt> Song::mutedLane(const std::vector<Pt>& L, const std::vector<char>& heard) const {
  const MixPlan& P = mixPlan();
  if (L.empty() || std::count(heard.begin(), heard.end(), 1) == (long)heard.size()) return L;
  const std::vector<Pt> gate = stepsOf(P, std::vector<double>(heard.begin(), heard.end()), true);
  std::set<double> bs;
  for (const Pt& p : gate) bs.insert(p.b);
  std::vector<Pt> out;
  auto dot = [&](double b, double y) { Pt p; p.b = b; p.v = y * ptsAt(gate, b, 1); out.push_back(p); };
  for (size_t i = 0; i + 1 < L.size(); ++i) {  // a bend a step falls into is laid out in straight pieces
    const bool cut = std::any_of(gate.begin(), gate.end(), [&](const Pt& p) { return p.b > L[i].b && p.b < L[i + 1].b; });
    if (!cut || L[i].c == 0) continue;
    for (int s = 1; s < 32; ++s) bs.insert(L[i].b + (L[i + 1].b - L[i].b) * s / 32);
  }
  auto it = bs.begin();
  for (size_t i = 0; i < L.size(); ++i) {
    for (; it != bs.end() && *it < L[i].b - 1e-9; ++it) dot(*it, ptsAt(L, *it, 0));
    while (it != bs.end() && *it <= L[i].b + 1e-9) ++it;
    dot(L[i].b, L[i].v);
    const bool whole = it == bs.end() || i + 1 >= L.size() || *it >= L[i + 1].b;
    if (whole) out.back().c = L[i].c;
  }
  for (; it != bs.end(); ++it) dot(*it, ptsAt(L, *it, 0));
  return out;
}

double Song::masterGainNow(double db, bool live) const {
  const Value hg = value().get("hg");
  if (fm::scene::truthy(hg.get("on"))) db = db <= -60 ? db : db + std::min(0.0, live && std::isfinite(guardLive) ? guardLive : num(hg.get("g"), 0));
  return masterGainAt(db);
}

// the knobs no lane and no modulator has: one entry each, with the exact values
void Song::sectionList(const AutoArgs& a, const std::vector<std::string>& listed, std::string& o) const {
  const MixPlan& P = mixPlan();
  if (!P || !a.sections) return;
  const Value T = value().get("tracks");
  for (const MixPlan::Var& q : P.vars) {
    if (std::count(listed.begin(), listed.end(), q.pid) || (a.held == q.pid && !a.held.empty()) || a.along.count(q.pid)) continue;
    std::string head;
    std::vector<double> v = q.v, map;
    bool fade = true;
    const Knob k = q.kind == MixPlan::Var::Master ? Knob() : q.kind == MixPlan::Var::Gate ? gateKnob(T, q.pid) : findKnob(T, q.pid);
    if (q.kind != MixPlan::Var::Master && (!k || (k.kind == Knob::Fx && k.fx < 0))) continue;
    switch (q.kind) {
      case MixPlan::Var::Vol: {
        const Track& t = tracks[q.ti];
        if (!a.only.empty() && !t.bus && !std::count(a.only.begin(), a.only.end(), t.id)) continue;
        const std::vector<char> on = heardIn(q.ti, a.only);
        const double g = vcaGain(t) / (a.live ? 1 : fairGain(t.id));
        for (size_t m = 0; m < v.size(); ++m) v[m] = on[m] ? v[m] * g : 0;
        if (std::all_of(v.begin(), v.end(), [&](double x) { return x == v[0]; })) continue;
      }
      [[fallthrough]];
      case MixPlan::Var::Master: {
        if (q.kind == MixPlan::Var::Master) for (double& x : v) x = masterGainNow(x, a.live);
        const double top = std::max(1e-9, *std::max_element(v.begin(), v.end()));
        for (double& x : v) x /= top;
        map = {0, top};
        break;
      }
      case MixPlan::Var::Pan: for (double& x : v) x = (std::clamp(x, -1.0, 1.0) + 1) / 2; map = {-1, 1}; break;
      case MixPlan::Var::Fx:
        if (k.def && k.def->count) {  // whole numbers: exactly these, without a fade
          std::vector<double> u = v;
          std::sort(u.begin(), u.end());
          u.erase(std::unique(u.begin(), u.end()), u.end());
          for (double& x : v) x = double(std::lower_bound(u.begin(), u.end(), x) - u.begin()) / double(u.size() - 1);
          map = u;
          fade = false;
        } else {
          for (double& x : v) x = k.norm(x);
          for (int j = 0; j < 65; ++j) map.push_back(k.real(j / 64.0));
        }
        break;
      default: break;
    }
    if (o.size() > 1) o += ',';
    o += "{" + (q.kind == MixPlan::Var::Master ? std::string("\"n\":\"@master\",\"k\":\"gain\"") : knobAddress(k));
    addPts(o, stepsOf(P, v, fade));
    if (!map.empty()) addMap(o, map);
    o += "}";
    if (a.pids) a.pids->push_back(q.pid);
  }
}

Knob Song::gateKnob(const Value& T, const std::string& pid) {
  Knob k;
  const std::string tid = pidTrack(pid), fid = pid.substr(tid.size() + 3, pid.size() - tid.size() - 3 - 4);  // ":@on"
  for (size_t i = 0; i < T.size(); ++i) {
    if (text(T.at(i).get("id")) != tid) continue;
    const Value F = T.at(i).get("fx");
    for (size_t j = 0; j < F.size(); ++j) {
      if (text(F.at(j).get("id")) != fid) continue;
      k.kind = Knob::Fx;
      k.pid = pid; k.track = tid; k.key = "@on"; k.ti = (int)i;
      k.fx = dev::sceneFxIndex(F, (int)j, fm::scene::truthy(T.at(i).get("fxByp")));
      k.value = onOf(F.at(j)) ? 1 : 0;
      return k;
    }
  }
  return k;
}

// where every knob the sections move stands in the mix that shows, for the engine while the song stands
std::string Song::sectionParams() const {
  const MixPlan& P = mixPlan();
  if (!P) return "";
  const Value T = shown().get("tracks");
  std::string o;
  for (const MixPlan::Var& q : P.vars) {
    if (!sectionRuled(q.pid)) continue;
    std::string e;
    if (q.kind == MixPlan::Var::Master) {
      e = "{\"n\":\"@master\",\"k\":\"gain\",\"v\":";
      fm::json::writeNumber(e, masterGainNow(masterDb, true));
      e += "}";
    } else {
      const Knob k = q.kind == MixPlan::Var::Gate ? gateKnob(T, q.pid) : findKnob(T, q.pid);
      if (!k || (k.kind == Knob::Fx && k.fx < 0)) continue;
      e = knobParam(k, q.kind == MixPlan::Var::Gate ? k.value : k.base(), liveGain(k.ti));
    }
    if (!e.empty()) o += (o.empty() ? "[" : ",") + e;
  }
  return o.empty() ? o : o + "]";
}

}  // namespace fn::song
