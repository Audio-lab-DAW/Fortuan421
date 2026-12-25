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
#include "song/range_work.h"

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

using Work = RangeWork;

// the track's clips laid out anew; locked ones stay as they are
void relayFree(Work& w, int t, const std::vector<TimeSeg>& segs) {
  std::vector<Value> held, open;
  for (const Value& v : w.clips(t)) (w.s.held(text(v.get("id"))) ? held : open).push_back(v);
  open = relayClips(open, segs);
  open.insert(open.end(), held.begin(), held.end());
  w.clips(t) = std::move(open);
}
// a locked clip in the range: this edit leaves it alone, and the user hears why
void tellHeld(const Song& s, const std::vector<RangeSel>& rs) {
  for (const RangeSel& r : rs) for (int t : r.tracks)
    for (const Clip& c : s.tracks[(size_t)t].clips) if (c.held && c.start < r.b - 1e-6 && c.start + c.len > r.a + 1e-6) { if (Song::onHeld) Song::onHeld(); return; }
}

}  // namespace

std::string textOf(const Value& v) { return text(v); }

std::vector<Value>& RangeWork::clips(int t) {
  auto it = cl.find(t);
  if (it == cl.end()) it = cl.emplace(t, items(root.get("tracks").at(t).get("clips"))).first;
  return it->second;
}

std::vector<Pt>& RangeWork::lane(const std::string& pid) {
  auto it = pa.find(pid);
  if (it == pa.end()) { auto p = base->find(pid); it = pa.emplace(pid, p == base->end() ? std::vector<Pt>() : p->second).first; }
  return it->second;
}

void RangeWork::write(fm::Tx& t) {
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

void RangeWork::follow(const RangeSel& r, double from, double by) {
  const std::vector<TimeSeg> segs = {{0, from, 0}, {from, kSongEnd, from + by}};
  for (int t : r.tracks) relayFree(*this, t, segs);
  for (const std::string& p : r.pids) if (auto& l = lane(p); !l.empty()) l = relayPoints(l, segs);
}

void RangeWork::clear(const RangeSel& r) {
  RangeWork& w = *this;
  const std::vector<TimeSeg> hole = {{0, r.a, 0}, {r.b, kSongEnd, r.b}};
  for (int t : r.tracks) relayFree(w, t, hole);
  for (const std::string& p : r.pids) { auto& l = w.lane(p); l = relayPoints(l, hole); }
}

RangeData RangeWork::take(const RangeSel& r, bool held) {
  RangeWork& w = *this;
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

void RangeWork::put(const RangeData& d, double at, int dt) {
  RangeWork& w = *this;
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
std::vector<Pt> layLane(const std::vector<Pt>& dst, const std::vector<Pt>& piece, double len, double at, double holeA, double holeB) {
  constexpr double kFar = 1e6;  // a second time line behind the song's: the piece lies there while both are joined
  if (piece.empty()) return dst;
  const double z = at + len;
  std::vector<Pt> all = dst;
  Pt e;
  e.b = kFar - 1;
  e.v = dst.empty() ? piece.back().v : dst.back().v;
  if (dst.empty()) { Pt s; s.b = 0; s.v = piece.front().v; all.push_back(s); s.b = holeB; s.v = e.v; all.push_back(s); }
  all.push_back(e);
  for (Pt x : piece) { x.b += kFar; all.push_back(x); }
  std::vector<Pt> out = relayPoints(all, {{0, holeA, 0}, {kFar, kFar + len, at}, {holeB, kFar - 1, holeB}});
  // the piece's own first and last dots go where the line runs straight through them
  for (size_t i = 1; i + 1 < out.size();) {
    const Pt &p = out[i - 1], &q = out[i], &n = out[i + 1];
    const bool edge = std::fabs(q.b - at) < 2e-3 || std::fabs(q.b - z) < 2e-3;
    const double f = n.b - p.b > 1e-9 ? (q.b - p.b) / (n.b - p.b) : 0;
    if (edge && p.s.empty() && q.s.empty() && !p.c && !q.c && std::fabs(p.v + (n.v - p.v) * f - q.v) < 1e-5) out.erase(out.begin() + (long)i);
    else ++i;
  }
  return out;
}

std::vector<RangeSel> rangesApart(const std::vector<RangeSel>& in) {
  if (in.size() < 2) return in;
  using Part = std::pair<double, double>;
  auto merged = [](std::vector<Part> v) {
    std::sort(v.begin(), v.end());
    std::vector<Part> r;
    for (const Part& p : v) {
      if (!r.empty() && p.first < r.back().second - 1e-9) r.back().second = std::max(r.back().second, p.second);
      else r.push_back(p);
    }
    return r;
  };
  std::map<int, std::vector<Part>> tr;
  std::map<std::string, std::vector<Part>> pa;
  for (const RangeSel& r : in) {
    if (r.b <= r.a) continue;
    for (int t : r.tracks) tr[t].push_back({r.a, r.b});
    for (const std::string& p : r.pids) pa[p].push_back({r.a, r.b});
  }
  std::map<Part, RangeSel> out;
  auto of = [&](const Part& p) -> RangeSel& { RangeSel& r = out[p]; r.a = p.first; r.b = p.second; return r; };
  for (auto& [t, v] : tr) for (const Part& p : merged(v)) of(p).tracks.push_back(t);
  for (auto& [k, v] : pa) for (const Part& p : merged(v)) of(p).pids.push_back(k);
  std::vector<RangeSel> r;
  for (auto& [p, x] : out) r.push_back(std::move(x));
  return r;
}

RangeData Song::copyRange(const RangeSel& r) const {
  Work w(*this, value());
  return r.b > r.a ? w.take(r) : RangeData();
}

std::vector<RangeData> Song::copyRanges(const std::vector<RangeSel>& in) const {
  std::vector<RangeData> out;
  Work w(*this, value());
  const std::vector<RangeSel> rs = rangesApart(in);
  double a = 1e300;
  for (const RangeSel& r : rs) a = std::min(a, r.a);
  for (const RangeSel& r : rs) {
    if (r.b <= r.a) continue;
    RangeData d = w.take(r);
    if (d.empty()) continue;
    d.at = r.a - a;
    out.push_back(std::move(d));
  }
  return out;
}

bool Song::clearRange(const RangeSel& r, const char* label) { return clearRanges({r}, label); }

bool Song::clearRanges(const std::vector<RangeSel>& rs, const char* label) {
  fm::Tx t = tx(label, false);
  Work w(*this, t.root());
  bool any = false;
  const std::vector<RangeSel> apart = rangesApart(rs);
  for (const RangeSel& r : apart) if (r.b > r.a && (!r.tracks.empty() || !r.pids.empty())) { w.clear(r); any = true; }
  if (!any) return false;
  tellHeld(*this, apart);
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

bool Song::pasteRange(const RangeData& d, double at, int dt, const char* label) { return pasteRanges({d}, at - d.at, dt, label); }

bool Song::pasteRanges(const std::vector<RangeData>& ds, double at, int dt, const char* label) {
  if (ds.empty()) return false;
  for (const RangeData& d : ds) if (d.empty() || !rangeFits(d, dt)) return false;
  fm::Tx t = tx(label, false);
  Work w(*this, t.root());
  for (const RangeData& d : ds) w.put(d, std::max(0.0, at + d.at), dt);
  w.write(t);
  return t.commit();
}

bool Song::moveRange(const RangeSel& r, double at, int dt, bool copy) { return moveRanges({r}, std::max(0.0, at) - r.a, dt, copy); }

// everything is lifted first and laid down after: a range may land where another one was
bool Song::moveRanges(const std::vector<RangeSel>& in, double by, int dt, bool copy) {
  const std::vector<RangeSel> rs = rangesApart(in);
  double a = 1e300;
  for (const RangeSel& r : rs) a = std::min(a, r.a);
  by = std::max(by, -a);
  if (rs.empty() || (std::fabs(by) < 1e-9 && dt == 0)) return false;
  fm::Tx t = tx(copy ? (rs.size() > 1 ? "Copy ranges" : "Copy range") : rs.size() > 1 ? "Move ranges" : "Move range", false);
  Work w(*this, t.root());
  if (!copy) tellHeld(*this, rs);
  std::vector<std::pair<RangeData, double>> lifted;
  for (const RangeSel& r : rs) {
    if (r.b <= r.a) return false;
    RangeData d = w.take(r, copy);  // a locked clip stays where it is, a copy of it may go
    if (d.empty()) continue;
    if (!rangeFits(d, dt)) return false;
    lifted.push_back({std::move(d), r.a + by});
  }
  if (lifted.empty()) return false;
  if (!copy) for (const RangeSel& r : rs) w.clear(r);
  for (const auto& [d, at] : lifted) w.put(d, at, dt);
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

bool Song::splitRange(const RangeSel& r) { return splitRanges({r}); }

bool Song::splitRanges(const std::vector<RangeSel>& rs) {
  fm::Tx t = tx("Split at the range's edges", false);
  Work w(*this, t.root());
  bool any = false;
  for (const RangeSel& r : rangesApart(rs)) {
    if (r.b <= r.a) continue;
    for (int k : r.tracks) { relayFree(w, k, {{0, r.a, 0}, {r.a, r.b, r.a}, {r.b, kSongEnd, r.b}}); any = true; }
  }
  if (!any) return false;
  w.write(t);
  return t.commit();
}

bool Song::muteRange(const RangeSel& r) { return muteRanges({r}); }

bool Song::muteRanges(const std::vector<RangeSel>& in) {
  fm::Tx t = tx("Mute range", false);
  Work w(*this, t.root());
  const std::vector<RangeSel> rs = rangesApart(in);
  bool all = true, any = false;
  auto inside = [](const RangeSel& r, const Value& c) { return num(c.get("start")) >= r.a - 0.02 && num(c.get("start")) + num(c.get("len"), 4) <= r.b + 0.02; };
  for (const RangeSel& r : rs) {
    if (r.b <= r.a) continue;
    for (int k : r.tracks) {
      relayFree(w, k, {{0, r.a, 0}, {r.a, r.b, r.a}, {r.b, kSongEnd, r.b}});
      for (const Value& v : w.clips(k)) if (inside(r, v)) { any = true; all = all && fm::scene::truthy(v.get("mute")); }
    }
  }
  if (!any) return false;
  for (const RangeSel& r : rs)
    for (int k : r.tracks) for (Value& v : w.clips(k)) if (inside(r, v)) v = with(v, "mute", Value::boolean(!all));
  w.write(t);
  return t.commit();
}

// ---- a range made longer or shorter with all it holds (its clips: song/stretch.cpp)

bool Song::openRangeStretch(const RangeSel& r, RangeStretch& s) const {
  s = RangeStretch();
  s.r = r;
  if (r.b <= r.a) return false;
  std::vector<std::string> in;
  for (int t : r.tracks) {
    std::vector<Value>& rest = s.rest[t];
    for (const Clip& c : tracks[(size_t)t].clips) {
      if (!c.held && c.start >= r.a - 1e-3 && c.start + c.len <= r.b + 1e-3) in.push_back(c.id);  // a locked one stays as it is
      else rest.push_back(clipValue(c.id));
    }
  }
  if (!in.empty() && !openStretch(in, s.clips, false)) return false;
  s.clips.a = r.a;  // the range is stretched, silence at its ends too
  s.clips.b = r.b;
  s.clips.least = std::max(s.clips.least, std::min(1.0, 1 / 16.0 / (r.b - r.a)));
  Work w(*this, value());
  for (RangeData::Lane& l : w.take(r).lanes) {
    s.lanes[l.pid] = w.lane(l.pid);
    s.inner[l.pid] = std::move(l.pts);
  }
  if (s.ok()) tellHeld(*this, {r});
  return s.ok();
}

bool Song::stretchRange(const RangeStretch& s, double k, bool left, bool live) {
  k = stretchBy(s.clips, k, left);
  const double a = s.r.a, b = s.r.b, len = (b - a) * k, na = left ? b - len : a, nb = na + len;
  const double holeA = std::min(a, na), holeB = std::max(b, nb);  // longer: what it grows over goes; shorter: the rest stays empty
  const std::map<std::string, Value> now = stretchedClips(s.clips, k, left);
  fm::Tx t = tx("Stretch range", live);
  Work w(*this, t.root());
  for (const auto& [ti, rest] : s.rest) {
    std::vector<Value> c, locked;
    for (const Value& v : rest) (held(text(v.get("id"))) ? locked : c).push_back(v);
    if (holeB - holeA > b - a + 1e-9) c = relayClips(c, {{0, holeA, 0}, {holeB, kSongEnd, holeB}});
    c.insert(c.end(), locked.begin(), locked.end());
    for (const Value& v : w.clips(ti)) if (const auto it = now.find(text(v.get("id"))); it != now.end()) c.push_back(it->second);
    w.clips(ti) = std::move(c);
  }
  for (const auto& [pid, base] : s.lanes) {
    std::vector<Pt> in = s.inner.at(pid);
    for (Pt& q : in) q.b *= k;
    w.lane(pid) = std::fabs(k - 1) < 1e-9 ? base : layLane(base, in, len, na, holeA, holeB);
  }
  w.write(t);
  fWarpEach = true;  // as in stretchClips
  const bool ok = done(t, live);
  fWarpEach = false;
  return ok;
}

}  // namespace fn::song
