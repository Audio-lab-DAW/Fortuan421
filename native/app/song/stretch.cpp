// Fortuan Native: clips made longer or shorter with everything in them (Shift and drag on a clip's edge, as in Ableton Live).
// A MIDI clip's notes, controllers and envelopes keep their places in it, so it plays slower or faster. An audio clip gets warp
// (its markers move apart or together), so it changes its length and keeps its pitch, unless its warp mode is Re-Pitch.
//
// Several clips are stretched as one block: they keep their rhythm against each other. Everything is worked out from the clips as
// they were when the drag began, so nothing gets lost on the way. What clips share (linked copies, repeats, clips warped
// together) stays shared among the ones that are stretched; copies that stay as they are, are no longer linked to them.
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "edits.h"
#include "scene.h"
#include "song/song.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
Value N(double v) { return Value::num(std::round(v * 1e6) / 1e6); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }
Value without(const Value& o, const char* k) { return o.find(k) ? fm::objWithout(o, fm::key(k)) : o; }
bool isMidi(const Value& c) { return c.get("notes").isArr(); }

// these numbers of an object times k
Value times(Value o, std::initializer_list<const char*> keys, double k) {
  for (const char* q : keys) if (o.get(q).isNum()) o = with(o, q, N(num(o.get(q)) * k));
  return o;
}
Value each(const Value& list, const std::function<Value(const Value&)>& f) {
  if (!list.isArr()) return list;
  std::vector<Value> r;
  for (size_t i = 0; i < list.size(); ++i) r.push_back(f(list.at(i)));
  return fm::makeArr(std::move(r));
}
Value eachKey(Value o, const std::function<Value(const Value&)>& f) {
  const Value from = o;
  if (const fm::ObjRep* r = from.obj()) for (uint32_t i = 0; i < r->size(); ++i) o = fm::objWith(o, r->keyAt(i), f(r->valAt(i)));
  return o;
}
Value dots(const Value& list, double k) { return each(list, [k](const Value& q) { return times(q, {"b"}, k); }); }

// what a MIDI clip or one of its versions plays; a note's own slides and pressure count in parts of the note
Value played(Value c, double k) {
  if (c.get("notes").isArr()) {
    std::vector<Song::ENote> ns = Song::notesFrom(c.get("notes"));
    for (Song::ENote& n : ns) { n.s *= k; n.l *= k; n.qo *= k; n.ql *= k; if (n.raw.find("gr")) n.raw = without(n.raw, "gr"); }
    c = with(c, "notes", Song::notesValue(ns));
    if (c.find("groove")) c = without(c, "groove");  // at another speed the 1/16 are others: what it moved stays where it is
  }
  if (c.get("cc").isObj()) c = with(c, "cc", eachKey(c.get("cc"), [k](const Value& l) { return dots(l, k); }));
  return c;
}
// a shape painted in the Spectrum window, in beats of the clip's audio
Value shape(Value e, double k) {
  e = times(e, {"t0", "t1"}, k);
  if (e.get("pts").isArr())
    e = with(e, "pts", each(e.get("pts"), [k](const Value& p) {
      if (!p.isArr() || p.size() < 2) return p;
      std::vector<Value> q;
      for (size_t i = 0; i < p.size(); ++i) q.push_back(i ? p.at(i) : N(num(p.at(i)) * k));
      return fm::makeArr(std::move(q));
    }));
  if (e.get("parts").isArr()) e = with(e, "parts", each(e.get("parts"), [k](const Value& p) { return shape(p, k); }));
  return e;
}
// the clip's own devices: the gain line and the spectral edits count in beats, the Pitch Editor's notes in seconds after the warp
Value devices(Value cd, double k) {
  if (cd.get("gl").isArr()) cd = with(cd, "gl", each(cd.get("gl"), [k](const Value& q) { return times(q, {"x"}, k); }));
  if (const Value pe = cd.get("pe"); pe.get("n").isArr()) cd = with(cd, "pe", with(pe, "n", each(pe.get("n"), [k](const Value& q) { return times(q, {"s", "e", "t"}, k); })));
  if (const Value sp = cd.get("sp"); sp.get("edits").isArr()) cd = with(cd, "sp", with(sp, "edits", each(sp.get("edits"), [k](const Value& e) { return shape(e, k); })));
  return cd;
}

Value stretched(Value c, double k) {
  c = times(c, {"len", "off", "rgL", "rgO", "fi", "fo"}, k);
  if (c.get("env").isObj()) c = with(c, "env", eachKey(c.get("env"), [k](const Value& l) { return dots(l, k); }));
  if (c.get("envL").isObj())
    c = with(c, "envL", eachKey(c.get("envL"), [k](const Value& L) { return each(L, [k](const Value& l) { return times(with(l, "pts", dots(l.get("pts"), k)), {"s", "e"}, k); }); }));
  if (isMidi(c)) {
    c = played(c, k);
    if (c.get("vers").isArr()) c = with(c, "vers", each(c.get("vers"), [k](const Value& v) { return played(v, k); }));
    return c;
  }
  if (Value W = c.get("warp"); W.isObj()) {
    std::vector<WarpPt> w = Song::warpPts(W);
    for (WarpPt& q : w) { q.b *= k; q.o = NAN; }  // off the grid now: what Quantize moved stays where it is
    c = with(c, "warp", without(without(without(with(W, "pts", Song::warpPtsValue(std::move(w))), "qg"), "qa"), "gr"));
  }
  if (c.get("wg").isObj()) c = with(c, "wg", times(c.get("wg"), {"a"}, k));
  if (c.get("cd").isObj()) c = with(c, "cd", devices(c.get("cd"), k));
  return c;
}
}  // namespace

bool Song::openStretch(const std::vector<std::string>& ids, Stretch& s, bool chains) const {
  s = Stretch();
  std::set<std::string> in;
  for (const std::string& id : freeOf(ids)) {
    in.insert(id);
    if (chains) for (const std::string& q : chainOf(id)) in.insert(q);  // a repeated clip is one clip
  }
  // what the clips share with others that stay as they are
  std::map<std::string, int> inside, all;
  auto shared = [](const Value& c) {
    std::vector<std::pair<const char*, std::string>> r;
    for (const char* k : {"link", "rg"}) if (const std::string v = text(c.get(k)); !v.empty()) r.push_back({k, v});
    if (const std::string g = text(c.get("wg").get("g")); !g.empty()) r.push_back({"wg", g});
    return r;
  };
  for (const Track& t : tracks)
    for (const Clip& k : t.clips) {
      const Value c = clipValue(k.id);
      for (auto& [key, v] : shared(c)) { ++all[key + v]; inside[key + v] += in.count(k.id) ? 1 : 0; }
      if (in.count(k.id)) s.was.push_back({k.id, c});
    }
  if (s.was.empty()) return false;
  s.a = 1e300;
  s.b = -1e300;
  std::map<std::string, std::string> own;  // a new id for the ones that leave the others
  for (const auto& [id, v] : s.was) {
    Value c = v;
    s.a = std::min(s.a, num(c.get("start")));
    s.b = std::max(s.b, num(c.get("start")) + num(c.get("len"), 4));
    for (auto& [key, g] : shared(c)) {
      const std::string q = key + g;
      if (inside[q] == all[q]) continue;
      if (inside[q] < 2 || std::string(key) == "wg") { c = without(c, key); continue; }
      std::string& n = own[q];
      if (n.empty()) n = (std::string(key) == "rg" ? "rg" : "lk") + fm::edits::newId();
      c = with(c, key, Value::str(n));
    }
    if (!isMidi(c)) {
      Clip k = clipFrom(c);
      s.least = std::max(s.least, 1 / 8.0);
      s.most = std::min(s.most, 8.0);
      if (!k.warpOn || k.warp.size() < 2) {  // it plays at its own speed: markers that keep it so, whatever it had before
        if (const auto p = peaks.find(k.buf); k.dur <= 0 && p != peaks.end() && p->second.sr > 0) k.dur = p->second.frames / p->second.sr;
        if (k.dur <= 0) return false;
        Value W = c.get("warp").isObj() ? c.get("warp") : fm::emptyObj();
        if (!W.get("mode").isStr()) { W = with(W, "mode", Value::str("cx")); s.fresh.push_back(id); }
        W = with(with(W, "on", Value::boolean(true)), "pts", warpPtsValue(plainWarp(k)));
        c = warpSwitched(c, with(c, "warp", W), tempo);
      }
    }
    s.least = std::max(s.least, std::min(1.0, 1 / 16.0 / std::max(1e-6, num(c.get("len"), 4))));
    s.from.push_back({id, c});
  }
  return true;
}

double Song::stretchBy(const Stretch& s, double k, bool left) const {
  if (left) k = std::min(k, s.b / std::max(1e-9, s.b - s.a));  // not past the song's start
  return std::clamp(k, s.least, std::max(s.least, s.most));
}

std::map<std::string, Value> Song::stretchedClips(const Stretch& s, double k, bool left) const {
  const bool same = std::fabs(k - 1) < 1e-9;  // back where it was: the clips as they were, without warp if they had none
  const double stay = left ? s.b : s.a;
  std::map<std::string, Value> now;
  for (const auto& [id, c] : same ? s.was : s.from) now[id] = same ? c : with(stretched(c, k), "start", N(std::max(0.0, stay + (num(c.get("start")) - stay) * k)));
  return now;
}

bool Song::stretchClips(const Stretch& s, double k, bool left, bool live) {
  const std::map<std::string, Value> now = stretchedClips(s, stretchBy(s, k, left), left);
  fm::Tx t = tx("Stretch clips", live);
  bool any = false;
  for (size_t i = 0; i < tracks.size(); ++i)
    for (size_t j = 0; j < tracks[i].clips.size(); ++j) {
      const auto it = now.find(tracks[i].clips[j].id);
      if (it == now.end()) continue;
      t.set({Seg::key(fm::key("tracks")), Seg::idx((uint32_t)i), Seg::key(fm::key("clips")), Seg::idx((uint32_t)j)}, it->second);
      any = true;
    }
  if (!any) return false;
  fWarpEach = true;  // the ones warped together are all in here, or on their own now: nobody leads
  const bool ok = done(t, live);
  fWarpEach = false;
  return ok;
}

}  // namespace fn::song
