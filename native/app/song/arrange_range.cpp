// Fortuan Native (task W1-C): cut, copy, paste, move, mute and split a time range over tracks and lanes. A range is taken
// out of, and laid over, the song with the same pieces of time as a section block (song/arrange_time.h), one track or lane
// at a time, so repeat chains, fades, envelopes and bent lines are cut the same way everywhere.
#include "song/arrange_range.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include "edits.h"
#include "json.h"
#include "scene.h"
#include "song/arrange_time.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
fm::KeyId K(const char* k) { return fm::key(k); }
Value Str(std::string_view s) { return Value::str(s); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, K(k), std::move(v)); }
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

// tracks a range can move over: what the eye sees, without groups and returns
std::vector<int> openTracks(const Song& s) {
  std::vector<int> r;
  for (size_t i = 0; i < s.tracks.size(); ++i) if (!s.tracks[i].hidden && !s.tracks[i].bus) r.push_back((int)i);
  return r;
}
int shifted(const Song& s, int track, int d) {  // -1 = there is no such track
  if (d == 0) return track;
  const std::vector<int> o = openTracks(s);
  auto it = std::find(o.begin(), o.end(), track);
  if (it == o.end()) return -1;
  const int k = int(it - o.begin()) + d;
  return k >= 0 && k < (int)o.size() ? o[k] : -1;
}
bool strip(const std::string& pid, const std::string& tid) { return pid == "t:" + tid + ":vol" || pid == "t:" + tid + ":pan"; }

// the song's clips and lanes while one edit works on them
struct Work {
  const Song& s;
  Value root;
  std::map<int, std::vector<Value>> cl;
  std::map<std::string, std::vector<Pt>> pa;
  std::map<int, std::set<std::string>> show;
  Work(const Song& song, const Value& r) : s(song), root(r) {}
  std::vector<Value>& clips(int t) {
    auto it = cl.find(t);
    if (it == cl.end()) it = cl.emplace(t, items(root.get("tracks").at(t).get("clips"))).first;
    return it->second;
  }
  std::vector<Pt>& lane(const std::string& pid) {
    auto it = pa.find(pid);
    if (it == pa.end()) { auto p = s.pauto.find(pid); it = pa.emplace(pid, p == s.pauto.end() ? std::vector<Pt>() : p->second).first; }
    return it->second;
  }
  void write(fm::Tx& t) {
    for (auto& [ti, c] : cl) t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips"))}, fm::makeArr(std::vector<Value>(c)));
    if (!pa.empty()) {
      Value PA = root.get("pauto").isObj() ? root.get("pauto") : fm::emptyObj();
      for (auto& [pid, p] : pa) if (!p.empty() || PA.find(pid)) PA = with(PA, pid.c_str(), pointsValue(p));
      t.set({Seg::key(K("pauto"))}, PA);
    }
    for (auto& [ti, keys] : show) {  // a lane that got something is shown
      std::vector<Value> L = items(root.get("tracks").at(ti).get("lanes"));
      bool any = false;
      for (const std::string& k : keys)
        if (std::none_of(L.begin(), L.end(), [&](const Value& v) { return text(v) == k; })) { L.push_back(Str(k)); any = true; }
      if (any) t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("lanes"))}, fm::makeArr(std::move(L)));
    }
  }
};

// the track's clips laid out anew; locked ones stay as they are
void relayFree(Work& w, int t, const std::vector<TimeSeg>& segs) {
  std::vector<Value> held, open;
  for (const Value& v : w.clips(t)) (w.s.held(text(v.get("id"))) ? held : open).push_back(v);
  open = relayClips(open, segs);
  open.insert(open.end(), held.begin(), held.end());
  w.clips(t) = std::move(open);
}
// a locked clip in the range: this edit leaves it alone, and the user hears why
void tellHeld(const Song& s, const RangeSel& r) {
  for (int t : r.tracks)
    for (const Clip& c : s.tracks[(size_t)t].clips) if (c.held && c.start < r.b - 1e-6 && c.start + c.len > r.a + 1e-6) { if (Song::onHeld) Song::onHeld(); return; }
}

void clear(Work& w, const RangeSel& r) {
  const std::vector<TimeSeg> hole = {{0, r.a, 0}, {r.b, kSongEnd, r.b}};
  for (int t : r.tracks) relayFree(w, t, hole);
  for (const std::string& p : r.pids) { auto& l = w.lane(p); l = relayPoints(l, hole); }
}

RangeData take(Work& w, const RangeSel& r, bool held = true) {  // held: the locked clips too (a copy)
  RangeData d;
  d.len = r.b - r.a;
  const std::vector<TimeSeg> in = {{r.a, r.b, 0, true}};
  for (int t : r.tracks) {
    std::vector<Value> c = w.clips(t);
    if (!held) c.erase(std::remove_if(c.begin(), c.end(), [&](const Value& v) { return w.s.held(text(v.get("id"))); }), c.end());
    for (Value& v : c) if (v.find("lock")) v = fm::objWithout(v, K("lock"));  // a copy is open
    d.rows.push_back({t, w.s.tracks[t].kind == "audio", relayClips(c, in)});
  }
  for (const std::string& pid : r.pids) {
    const std::vector<Pt>& src = w.lane(pid);
    if (src.empty()) continue;
    std::vector<Pt> p = takePoints(src, r.a, r.b);
    int ti = -1;
    for (size_t i = 0; i < w.s.tracks.size(); ++i) if (pid.rfind("t:" + w.s.tracks[i].id + ":", 0) == 0) ti = (int)i;
    d.lanes.push_back({ti, pid, std::move(p)});
  }
  return d;
}

void put(Work& w, const RangeData& d, double at, int dt) {
  std::set<std::string> ids, chains;  // ids in use anywhere: a piece that comes back alone keeps its own
  for (size_t i = 0; i < w.s.tracks.size(); ++i) for (const Value& c : w.clips((int)i)) { ids.insert(text(c.get("id"))); chains.insert(text(c.get("rg"))); chains.insert(text(c.get("tie"))); }
  std::map<std::string, std::string> rg;
  for (const RangeData::Row& row : d.rows) {
    const int t = shifted(w.s, row.track, dt);
    if (t < 0) continue;
    auto& c = w.clips(t);  // a clip that is there stays, the new one lies on it (the drag mode Overlap)
    for (Value v : row.clips) {
      v = with(v, "start", Value::num(std::round((num(v.get("start")) + at) * 1e6) / 1e6));
      if (!ids.insert(text(v.get("id"))).second) { v = with(v, "id", Str(fm::edits::newId())); ids.insert(text(v.get("id"))); }
      const std::string ch = text(v.get("rg"));
      if (!ch.empty()) {
        if (!rg.count(ch)) rg[ch] = chains.count(ch) ? fm::edits::newId() : ch;
        v = with(v, "rg", Str(rg[ch]));
      }
      if (const std::string q = text(v.get("tie")); !q.empty()) {  // copies are tied to each other, not to where they came from
        if (!rg.count(q)) rg[q] = chains.count(q) ? "tie" + fm::edits::newId() : q;
        v = with(v, "tie", Str(rg[q]));
      }
      c.push_back(v);
    }
  }
  for (const RangeData::Lane& l : d.lanes) {
    std::string pid = l.pid;
    if (dt) {  // on another track only the volume and pan lanes mean the same
      const int t = l.track < 0 ? -1 : shifted(w.s, l.track, dt);
      if (t < 0 || !strip(pid, w.s.tracks[l.track].id)) continue;
      pid = "t:" + w.s.tracks[t].id + pid.substr(pid.rfind(':'));
      w.show[t].insert("p:" + pid);
    }
    std::vector<Pt>& dst = w.lane(pid);
    dst = layPoints(dst, l.pts, at, d.len);
  }
}
}  // namespace

RangeData Song::copyRange(const RangeSel& r) const {
  Work w(*this, value());
  return r.b > r.a ? take(w, r) : RangeData();
}

bool Song::clearRange(const RangeSel& r, const char* label) {
  if (r.b <= r.a || (r.tracks.empty() && r.pids.empty())) return false;
  fm::Tx t = tx(label, false);
  Work w(*this, t.root());
  tellHeld(*this, r);
  clear(w, r);
  w.write(t);
  return t.commit();
}

bool Song::rangeFits(const RangeData& d, int dt) const {
  for (const RangeData::Row& row : d.rows) {
    const int t = shifted(*this, row.track, dt);
    if (row.clips.empty()) { if (dt && t < 0 && !tracks[row.track].bus) return false; continue; }
    if (t < 0 || tracks[t].bus || (tracks[t].kind == "audio") != row.audio) return false;
  }
  if (dt)
    for (const RangeData::Lane& l : d.lanes) if (d.rows.empty() && (l.track < 0 || !strip(l.pid, tracks[l.track].id) || shifted(*this, l.track, dt) < 0)) return false;
  return true;
}

bool Song::pasteRange(const RangeData& d, double at, int dt, const char* label) {
  if (d.empty() || !rangeFits(d, dt)) return false;
  fm::Tx t = tx(label, false);
  Work w(*this, t.root());
  put(w, d, std::max(0.0, at), dt);
  w.write(t);
  return t.commit();
}

bool Song::moveRange(const RangeSel& r, double at, int dt, bool copy) {
  at = std::max(0.0, at);
  if (r.b <= r.a || (std::fabs(at - r.a) < 1e-9 && dt == 0)) return false;
  fm::Tx t = tx(copy ? "Copy range" : "Move range", false);
  Work w(*this, t.root());
  if (!copy) tellHeld(*this, r);
  const RangeData d = take(w, r, copy);
  if (d.empty() || !rangeFits(d, dt)) return false;
  if (!copy) clear(w, r);
  put(w, d, at, dt);
  w.write(t);
  return t.commit();
}

bool Song::rippleRange(const RangeSel& r, double at) {
  const std::vector<TimeSeg> segs = blockSegs(r.a, r.b, std::max(0.0, at), false);
  if (r.b <= r.a || segs.empty()) return false;
  for (int k : r.tracks)  // everything behind it moves up: not with a locked clip there
    for (const Clip& c : tracks[(size_t)k].clips) if (c.held && c.start + c.len > std::min(r.a, at) + 1e-6 && c.start < std::max(r.b, at) - 1e-6) { if (onHeld) onHeld(); return false; }
  fm::Tx t = tx("Move range and close the gap", false);
  Work w(*this, t.root());
  for (int k : r.tracks) { auto& c = w.clips(k); c = relayClips(c, segs); }
  for (const std::string& p : r.pids) { auto& l = w.lane(p); if (!l.empty()) l = relayPoints(l, segs); }
  w.write(t);
  return t.commit();
}

bool Song::cutAcross(const std::vector<int>& on, double at) {
  bool any = false;
  for (int k : on) for (const Clip& c : tracks[k].clips) any = any || (!c.held && at > c.start + 0.01 && at < c.start + c.len - 0.01);
  if (!any) return false;
  fm::Tx t = tx("Cut", false);
  Work w(*this, t.root());
  for (int k : on) relayFree(w, k, {{0, at, 0}, {at, kSongEnd, at}});
  w.write(t);
  return t.commit();
}

bool Song::splitRange(const RangeSel& r) {
  if (r.b <= r.a || r.tracks.empty()) return false;
  fm::Tx t = tx("Split at the range's edges", false);
  Work w(*this, t.root());
  for (int k : r.tracks) relayFree(w, k, {{0, r.a, 0}, {r.a, r.b, r.a}, {r.b, kSongEnd, r.b}});
  w.write(t);
  return t.commit();
}

bool Song::muteRange(const RangeSel& r) {
  if (r.b <= r.a || r.tracks.empty()) return false;
  fm::Tx t = tx("Mute range", false);
  Work w(*this, t.root());
  bool all = true, any = false;
  auto inside = [&](const Value& c) { return num(c.get("start")) >= r.a - 0.02 && num(c.get("start")) + num(c.get("len"), 4) <= r.b + 0.02; };
  for (int k : r.tracks) {
    relayFree(w, k, {{0, r.a, 0}, {r.a, r.b, r.a}, {r.b, kSongEnd, r.b}});
    const auto& c = w.clips(k);
    for (const Value& v : c) if (inside(v)) { any = true; all = all && fm::scene::truthy(v.get("mute")); }
  }
  if (!any) return false;
  for (int k : r.tracks) for (Value& v : w.clips(k)) if (inside(v)) v = with(v, "mute", Value::boolean(!all));
  w.write(t);
  return t.commit();
}

}  // namespace fn::song
