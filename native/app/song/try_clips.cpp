// Fortuan Native: clips that a window lays into the song while it is open (Remove silence; Ilja, 25 Dec 2026: what happens to
// the silence is live). Every change of the window's settings lays them anew from the clips as they were, in one undo step.
// Mute, a fader or any other edit made meanwhile is a step of its own on top of it and stays, whether the window's work is
// kept or taken back (Store::redoStep, dropStep).
#include <algorithm>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "song/song.h"
#include "song/arrange_time.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
fm::Path clipsAt(uint32_t track) { return {Seg::key(fm::key("tracks")), Seg::idx(track), Seg::key(fm::key("clips"))}; }

using Now = std::unordered_map<std::string, size_t>;  // a clip's id, and which of `with` stands for it

void laid(fm::Tx& t, const Now& of, const std::vector<Song::Try::Clip>& with) {
  const Value T = t.root().get("tracks");
  for (uint32_t i = 0; i < T.size(); ++i) {
    const Value C = T.at(i).get("clips");
    std::vector<Value> out;
    std::vector<size_t> done;
    for (size_t j = 0; j < C.size(); ++j) {
      const auto it = of.find(text(C.at(j).get("id")));
      if (it == of.end()) { out.push_back(C.at(j)); continue; }
      if (std::find(done.begin(), done.end(), it->second) != done.end()) continue;
      done.push_back(it->second);
      for (const Value& v : with[it->second].now) out.push_back(v);
    }
    if (!done.empty()) t.set(clipsAt(i), fm::makeArr(std::move(out)));
  }
}
void lanesIn(fm::Tx& t, const std::map<std::string, std::vector<Pt>>& lanes) {
  if (lanes.empty()) return;
  Value P = t.root().get("pauto");
  if (!P.isObj()) P = fm::emptyObj();
  for (const auto& [pid, p] : lanes) if (!p.empty() || P.find(pid)) P = fm::objWith(P, fm::key(pid), pointsValue(p));
  t.set({Seg::key(fm::key("pauto"))}, P);
}
// the lanes as they were, for every lane that moved
std::map<std::string, std::vector<Pt>> lanesWere(const Song::Try& t) {
  std::map<std::string, std::vector<Pt>> r;
  const Value P = t.before.get("pauto");
  for (const auto& [pid, p] : t.lanes) r[pid] = Song::pointsFrom(P.get(pid));
  return r;
}
Now standing(const Song::Try& t) {
  Now of;
  for (size_t i = 0; i < t.clips.size(); ++i) {
    of[t.clips[i].from] = i;
    for (const Value& v : t.clips[i].now) of[text(v.get("id"))] = i;
  }
  return of;
}
}  // namespace

bool Song::tryClips(Try& t, std::vector<Try::Clip> with, const std::vector<TryMove>& moved, const std::vector<TryMove>& cleared, const char* label) {
  const bool first = !t.before.isObj();
  if (first) {
    t.before = value();
    t.clips.clear();
    for (const Try::Clip& c : with) t.clips.push_back({c.from, {}});
  }
  if (with.size() != t.clips.size()) return false;
  const Now of = standing(t);
  std::map<std::string, std::vector<Pt>> lanes = lanesWere(t);
  for (auto& [pid, p] : lanesAfter(t.before, moved, cleared)) lanes[pid] = std::move(p);
  auto put = [&](fm::Tx& x) { laid(x, of, with); lanesIn(x, lanes); };
  if (first) {
    fm::Tx x = fStore.begin(label);
    put(x);
    if (!x.commit()) return false;
    fStore.closeStep();
  } else if (!fStore.redoStep(t.before, put, label)) {
    return false;
  }
  t.clips = std::move(with);
  t.lanes = std::move(lanes);
  return true;
}

bool Song::tryThere(const Try& t) const {
  const auto& S = fStore.undoSteps();
  return !t.before.isObj() || std::any_of(S.rbegin(), S.rend(), [&](const fm::Step& s) { return s.before.sameNode(t.before); });
}

bool Song::tryStands(const Try& t) const {
  if (!t.before.isObj()) return true;
  size_t want = 0, there = 0;
  std::unordered_map<std::string, Value> now;
  for (const Try::Clip& c : t.clips) for (const Value& v : c.now) { now[text(v.get("id"))] = v; ++want; }
  const Value T = value().get("tracks");
  for (size_t i = 0; i < T.size(); ++i) {
    const Value C = T.at(i).get("clips");
    for (size_t j = 0; j < C.size(); ++j)
      if (const auto it = now.find(text(C.at(j).get("id"))); it != now.end()) { if (!it->second.sameNode(C.at(j)) && !fm::equal(it->second, C.at(j))) return false; ++there; }
  }
  return there == want;
}

bool Song::dropTry(Try& t) {
  if (!t.before.isObj()) return false;
  const Now of = standing(t);
  std::vector<Try::Clip> was = t.clips;
  const Value T = t.before.get("tracks");
  for (Try::Clip& c : was) {
    c.now.clear();
    for (size_t i = 0; i < T.size(); ++i) {
      const Value C = T.at(i).get("clips");
      for (size_t j = 0; j < C.size(); ++j) if (text(C.at(j).get("id")) == c.from) c.now.push_back(C.at(j));
    }
  }
  const auto lanes = lanesWere(t);
  const bool ok = fStore.dropStep(t.before, [&](fm::Tx& x) { laid(x, of, was); lanesIn(x, lanes); });
  t = Try();
  return ok;
}

}  // namespace fn::song
