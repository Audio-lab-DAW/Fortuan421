// Fortuan Native: the automation under a clip goes along when the clip is moved, copied, cut or pasted (Ilja, 24 Dec 2026, number 1
// of the advanced gestures), as in Ableton Live and Bitwig. "Lock automation to the song" (S.autoStay) keeps the lanes in place.
//
// Nothing is added up during a drag: every step compares the clips with the song as it was before the first one (fCarryRoot) and
// works the lanes out from that song's lanes. So a clip that is dragged over other automation and back leaves no trace, and the
// clips that the drag mode Shuffle pushes along take their automation with them too.
//
// On another track a volume, pan or send lane means the same. A device's lane does not: it stays where its device is.
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "scene.h"
#include "song/arrange_time.h"
#include "song/knobs.h"
#include "song/shape.h"
#include "song/song.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
fm::Path root(const char* k) { return {Seg::key(fm::key(k))}; }

struct Piece {
  std::string from, to;  // track ids
  double a = 0, b = 0, at = 0;
  bool leaves = false;   // its old place is empty now
};
using Lanes = std::map<std::string, std::vector<Pt>>;

// the same knob on another track; "" = that track has none like it
std::string knobOn(const std::string& pid, const std::string& from, const std::string& to, const Value& T) {
  if (from == to) return pid;
  const std::string own = "t:" + from + ":";
  if (pid.rfind(own, 0) != 0) return "";
  const std::string what = pid.substr(own.size());
  if (what != "vol" && what != "pan" && what.rfind("sd-", 0) != 0) return "";
  const std::string r = "t:" + to + ":" + what;
  return findKnob(T, r) ? r : "";
}
void hole(std::vector<Pt>& lane, double a, double b) {
  lane = relayPoints(lane, {{0, a, 0}, {b, kSongEnd, b}});
  tidyPoints(lane, a);
  tidyPoints(lane, b);
}
// pieces side by side that go the same way are one
std::vector<Piece> joined(std::vector<Piece> p) {
  std::sort(p.begin(), p.end(), [](const Piece& x, const Piece& y) { return std::tie(x.from, x.to, x.leaves, x.a) < std::tie(y.from, y.to, y.leaves, y.a); });
  std::vector<Piece> r;
  for (const Piece& q : p) {
    if (!r.empty()) {
      Piece& l = r.back();
      if (l.from == q.from && l.to == q.to && l.leaves == q.leaves && q.a <= l.b + 1e-6 && std::fabs((q.at - q.a) - (l.at - l.a)) < 1e-6) { l.b = std::max(l.b, q.b); continue; }
    }
    r.push_back(q);
  }
  return r;
}
// the lanes that change when these pieces move. left: the ones that could not go along
Lanes carried(const std::unordered_map<std::string, std::vector<Pt>>& was, const std::vector<Piece>& all, const Value& T, std::set<std::string>& left, std::set<std::pair<std::string, std::string>>& onto) {
  Lanes out;
  auto lane = [&](const std::string& pid) -> std::vector<Pt>& {
    auto it = out.find(pid);
    if (it == out.end()) { const auto w = was.find(pid); it = out.emplace(pid, w == was.end() ? std::vector<Pt>() : w->second).first; }
    return it->second;
  };
  struct Lay { std::string to; std::vector<Pt> pts; double at, len; };
  std::vector<Lay> lays;
  for (const auto& [pid, src] : was) {
    if (src.empty()) continue;
    const std::string tid = pidTrack(pid);
    std::vector<const Piece*> mine;
    for (const Piece& q : all) if (q.from == tid) mine.push_back(&q);
    for (const Piece* q : mine) {
      const std::string to = knobOn(pid, q->from, q->to, T);
      if (to.empty()) { left.insert(pid); continue; }
      if (to != pid) onto.insert({pid, to});
      // the whole lane lies under what moves: it moves as it is, with no dots left behind
      const bool whole = mine.size() == 1 && q->leaves && src.front().b >= q->a - 1e-6 && src.back().b <= q->b + 1e-6;
      if (whole && to == pid) {
        std::vector<Pt> p = src;
        for (Pt& x : p) x.b += q->at - q->a;
        out[pid] = std::move(p);
        continue;
      }
      lays.push_back({to, takePoints(src, q->a, q->b), q->at, q->b - q->a});
      if (whole) out[pid] = {};
      else if (q->leaves) hole(lane(pid), q->a, q->b);
    }
  }
  for (const Lay& l : lays) {
    std::vector<Pt>& d = lane(l.to);
    d = layPoints(d, l.pts, l.at, l.len, d.empty() ? findKnob(T, l.to).base() : NAN);
  }
  return out;
}
Value written(Value PA, const Lanes& L) {
  if (!PA.isObj()) PA = fm::emptyObj();
  for (const auto& [pid, p] : L) if (!p.empty() || PA.find(pid)) PA = fm::objWith(PA, fm::key(pid), pointsValue(p));
  return PA;
}
bool showIn(fm::Tx& t, const std::string& pid) {  // the lane is shown under its track
  const Value T = t.root().get("tracks");
  for (size_t i = 0; i < T.size(); ++i) {
    if (text(T.at(i).get("id")) != pidTrack(pid)) continue;
    const Value L = T.at(i).get("lanes");
    std::vector<Value> r;
    for (size_t k = 0; k < L.size(); ++k) { if (text(L.at(k)) == "p:" + pid) return false; r.push_back(L.at(k)); }
    r.push_back(Value::str("p:" + pid));
    t.set({Seg::key(fm::key("tracks")), Seg::idx((uint32_t)i), Seg::key(fm::key("lanes"))}, fm::makeArr(std::move(r)));
    return true;
  }
  return false;
}
bool laneShown(const Song& s, const std::string& pid) {
  for (const Track& t : s.tracks) for (const Lane& l : t.lanes) if (l.key == "p:" + pid) return true;
  return false;
}
std::unordered_map<std::string, std::vector<Pt>> lanesOf(const Value& PA) {
  std::unordered_map<std::string, std::vector<Pt>> r;
  if (const fm::ObjRep* o = PA.obj()) for (uint32_t i = 0; i < o->size(); ++i) if (o->valAt(i).size()) r[std::string(fm::keyText(o->keyAt(i)))] = Song::pointsFrom(o->valAt(i));
  return r;
}
}  // namespace

bool Song::setAutoStays(bool on) {
  if (on == fAutoStays) return false;
  fm::Tx t = fStore.begin(on ? "Lock automation to the song" : "Automation follows the clips");
  t.set(root("autoStay"), Value::boolean(on));
  return t.commit();
}

void Song::carryFrom(bool live) {
  if (live && fLive && fCarryRoot.isObj()) return;  // the drag goes on
  fCarryRoot = value();
  fCarryOf.clear();
  fCarryShow.clear();
  fCarryLeft = 0;
}

void Song::carryLanes(fm::Tx& t, bool live) {
  if (fAutoStays || !fCarryRoot.isObj()) return;
  const Value PA = fCarryRoot.get("pauto"), T0 = fCarryRoot.get("tracks"), T = t.root().get("tracks");
  bool any = false;
  if (const fm::ObjRep* o = PA.obj()) for (uint32_t i = 0; i < o->size() && !any; ++i) any = o->valAt(i).size() > 0;
  if (!any) return;
  // the clips of the tracks that changed, before and now
  std::map<std::string, Value> old;
  for (size_t i = 0; i < T0.size(); ++i) old[text(T0.at(i).get("id"))] = T0.at(i);
  struct At { std::string track; double start = 0, len = 0; };
  std::unordered_map<std::string, At> was;
  std::vector<std::pair<std::string, At>> now;
  auto read = [](const Value& tr, const std::string& tid, auto&& f) {
    const Value C = tr.get("clips");
    for (size_t j = 0; j < C.size(); ++j) f(text(C.at(j).get("id")), At{tid, num(C.at(j).get("start")), num(C.at(j).get("len"), 4)});
  };
  for (size_t i = 0; i < T.size(); ++i) {
    const std::string tid = text(T.at(i).get("id"));
    const auto o = old.find(tid);
    if (o != old.end() && o->second.get("clips").sameNode(T.at(i).get("clips"))) continue;
    if (o != old.end()) read(o->second, tid, [&](const std::string& id, const At& a) { was[id] = a; });
    read(T.at(i), tid, [&](const std::string& id, const At& a) { now.push_back({id, a}); });
  }
  std::vector<Piece> ps;
  std::vector<std::string> from;  // whose place each piece left
  std::set<std::string> stays;    // a copy lies where the clip was
  for (const auto& [id, a] : now) {
    const auto of = fCarryOf.find(id);
    const bool copy = of != fCarryOf.end();
    const auto w = was.find(copy ? of->second : id);
    if (w == was.end() || std::fabs(w->second.len - a.len) > 1e-6) continue;  // a new clip, or a piece of one
    if (w->second.track == a.track && std::fabs(w->second.start - a.start) < 1e-9) { if (copy) stays.insert(w->first); continue; }
    ps.push_back({w->second.track, a.track, w->second.start, w->second.start + a.len, a.start, !copy});
    from.push_back(w->first);
  }
  for (size_t i = 0; i < ps.size(); ++i) if (stays.count(from[i])) ps[i].leaves = false;
  std::set<std::string> left;
  std::set<std::pair<std::string, std::string>> onto;
  const Lanes L = ps.empty() ? Lanes() : carried(lanesOf(PA), joined(ps), T, left, onto);
  fCarryLeft = (int)left.size();
  fCarryShow.clear();
  for (const auto& [a, b] : onto) if (laneShown(*this, a)) fCarryShow.insert(b);
  if (!L.empty() || !t.root().get("pauto").sameNode(PA)) t.set(root("pauto"), L.empty() ? PA : written(PA, L));
  if (!live) for (const std::string& pid : std::exchange(fCarryShow, {})) showIn(t, pid);
}

std::map<std::string, std::vector<Pt>> Song::lanesAfter(const Value& song, const std::vector<TryMove>& moved, const std::vector<TryMove>& cleared) const {
  if (fAutoStays || (moved.empty() && cleared.empty())) return {};
  const auto was = lanesOf(song.get("pauto"));
  std::vector<Piece> ps;
  for (const TryMove& m : moved) ps.push_back({m.track, m.track, m.a, m.b, m.at, true});
  std::set<std::string> left;
  std::set<std::pair<std::string, std::string>> onto;
  Lanes L = carried(was, joined(ps), song.get("tracks"), left, onto);
  for (const TryMove& m : cleared)
    for (auto& [pid, p] : L) if (pidTrack(pid) == m.track && !p.empty()) hole(p, m.a, m.b);
  return L;
}

bool Song::showCarried() {
  if (fCarryShow.empty()) return false;
  fm::Tx t = fStore.amend();
  bool any = false;
  for (const std::string& pid : std::exchange(fCarryShow, {})) any = showIn(t, pid) || any;
  return any && t.commit();
}

// ---- cut and paste: the lanes' pieces lie in the copied clip (_a), by their knobs
Value Song::withLanes(const Value& clip, const std::string& track) const {
  const double a = num(clip.get("start")), b = a + num(clip.get("len"), 4);
  fm::ObjBuilder o;
  bool any = false;
  for (const auto& [pid, p] : pauto) if (!p.empty() && pidTrack(pid) == track) { o.set(fm::key(pid), pointsValue(takePoints(p, a, b))); any = true; }
  return any ? fm::objWith(clip, fm::key("_a"), o.build()) : clip;
}

void Song::pasteLanes(fm::Tx& t, const std::vector<PastedLanes>& in) {
  fCarryLeft = 0;
  if (fAutoStays) return;
  Lanes L;
  const Value T = t.root().get("tracks");
  std::set<std::string> show, left;
  for (const PastedLanes& q : in) {
    const fm::ObjRep* o = q.lanes.obj();
    if (!o) continue;
    for (uint32_t i = 0; i < o->size(); ++i) {
      const std::string pid(fm::keyText(o->keyAt(i))), to = knobOn(pid, pidTrack(pid), q.track, T);
      if (to.empty() || !findKnob(T, to)) { left.insert(pid); continue; }
      auto it = L.find(to);
      if (it == L.end()) { const auto w = pauto.find(to); it = L.emplace(to, w == pauto.end() ? std::vector<Pt>() : w->second).first; }
      it->second = layPoints(it->second, pointsFrom(o->valAt(i)), q.at, q.len, it->second.empty() ? findKnob(T, to).base() : NAN);
      if (to != pid && laneShown(*this, pid)) show.insert(to);
    }
  }
  fCarryLeft = (int)left.size();
  if (!L.empty()) t.set(root("pauto"), written(t.root().get("pauto"), L));
  for (const std::string& pid : show) showIn(t, pid);
}

bool Song::cutOut(const std::vector<std::string>& ids) {
  std::vector<Piece> ps;
  std::set<std::string> seen;
  for (const std::string& id : ids)
    for (const std::string& q : chainOf(id)) {
      int a, b;
      if (!seen.insert(q).second || !findClip(q, a, b) || tracks[(size_t)a].clips[(size_t)b].held) continue;
      const Clip& c = tracks[(size_t)a].clips[(size_t)b];
      ps.push_back({tracks[(size_t)a].id, tracks[(size_t)a].id, c.start, c.start + c.len, c.start, true});
    }
  if (!deleteClips(ids)) return false;
  if (fAutoStays) return true;
  Lanes L;
  ps = joined(ps);
  for (const auto& [pid, p] : pauto) {
    if (p.empty()) continue;
    for (const Piece& q : ps) {
      if (q.from != pidTrack(pid)) continue;
      auto it = L.emplace(pid, p).first;
      if (p.front().b >= q.a - 1e-6 && p.back().b <= q.b + 1e-6) it->second.clear();
      else if (!it->second.empty()) hole(it->second, q.a, q.b);
    }
  }
  if (L.empty()) return true;
  fm::Tx t = fStore.amend();
  t.set(root("pauto"), written(t.root().get("pauto"), L));
  t.commit();
  return true;
}

}  // namespace fn::song
