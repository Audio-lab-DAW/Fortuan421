// Fortuan Native: clips tied together and locked clips (Ilja, 24 Dec 2026, numbers 9 and 24 of the advanced gestures).
//   clip.tie = an id: the clips with the same one are picked, moved, copied, cut, deleted and muted together. The selection takes
//     all of them (ArrangeScreen::select), so every command that works on it does. A copy is a group of its own.
//   clip.lock = true: nothing moves, trims, cuts or deletes the clip, or changes its gain and fades. A clip tied to a locked one
//     is held too. Its notes, name and colour can still be edited, and a copy of it is open.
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

std::function<void()> Song::onHeld;

namespace {
Value put(const Value& c, const char* k, const Value& v) {
  if (v.tag() == Value::Null) return c.find(k) ? fm::objWithout(c, fm::key(k)) : c;
  return fm::objWith(c, fm::key(k), v);
}
fm::Path clipP(int t, int c) { return {Seg::key(fm::key("tracks")), Seg::idx((uint32_t)t), Seg::key(fm::key("clips")), Seg::idx((uint32_t)c)}; }
}  // namespace

void Song::holdFlags() {
  struct Group { std::set<std::string> clips; bool lock = false; };  // a repeated clip counts once
  std::map<std::string, Group> g;
  for (const Track& t : tracks)
    for (const Clip& c : t.clips) if (!c.tie.empty()) { Group& q = g[c.tie]; q.clips.insert(c.chain >= 0 ? "chain" + std::to_string(c.chain) : c.id); q.lock = q.lock || c.lock; }
  if (g.empty()) return;
  for (Track& t : tracks)
    for (Clip& c : t.clips) if (!c.tie.empty()) if (const Group& q = g[c.tie]; q.clips.size() > 1) { c.tied = true; c.held = q.lock; }
}

std::vector<std::string> Song::tiedTo(const std::string& id) const {
  int ti, ci;
  if (!findClip(id, ti, ci)) return {};
  const Clip& c = tracks[(size_t)ti].clips[(size_t)ci];
  if (!c.tied) return chainOf(id);
  std::vector<std::string> r;
  for (const Track& t : tracks) for (const Clip& k : t.clips) if (k.tie == c.tie) r.push_back(k.id);
  return r;
}

bool Song::tieClips(const std::vector<std::string>& ids) {
  std::set<std::string> in, ties, clips;
  bool loose = false;
  for (const std::string& id : ids)
    for (const std::string& q : tiedTo(id)) {
      int a, b;
      if (!findClip(q, a, b)) continue;
      const Clip& c = tracks[(size_t)a].clips[(size_t)b];
      in.insert(q);
      clips.insert(c.chain >= 0 ? "chain" + std::to_string(c.chain) : c.id);
      if (c.tied) ties.insert(c.tie);
      else loose = true;
    }
  if (clips.size() < 2 || (!loose && ties.size() == 1)) return false;
  const Value id = Value::str("tie" + fm::edits::newId());
  fm::Tx t = fStore.begin("Tie clips together");
  for (const std::string& q : in) if (int a, b; findClip(q, a, b)) t.set(clipP(a, b), put(clipValue(q), "tie", id));
  return t.commit();
}

bool Song::untieClips(const std::vector<std::string>& ids) {
  std::set<std::string> in;
  for (const std::string& id : ids) for (const std::string& q : tiedTo(id)) if (int a, b; findClip(q, a, b) && tracks[(size_t)a].clips[(size_t)b].tied) in.insert(q);
  if (in.empty()) return false;
  fm::Tx t = fStore.begin("Untie clips");
  for (const std::string& q : in) if (int a, b; findClip(q, a, b)) t.set(clipP(a, b), put(clipValue(q), "tie", Value()));
  return t.commit();
}

bool Song::lockClips(const std::vector<std::string>& ids, bool on) {
  std::set<std::string> in;
  for (const std::string& id : ids) for (const std::string& q : tiedTo(id)) if (int a, b; findClip(q, a, b) && tracks[(size_t)a].clips[(size_t)b].lock != on) in.insert(q);
  if (in.empty()) return false;
  fm::Tx t = fStore.begin(on ? "Lock clips" : "Unlock clips");
  for (const std::string& q : in) if (int a, b; findClip(q, a, b)) t.set(clipP(a, b), put(clipValue(q), "lock", on ? Value::boolean(true) : Value()));
  return t.commit();
}

bool Song::held(const std::string& id) const {
  int a, b;
  return findClip(id, a, b) && tracks[(size_t)a].clips[(size_t)b].held;
}

std::vector<std::string> Song::freeOf(const std::vector<std::string>& ids) const {
  std::vector<std::string> r;
  for (const std::string& id : ids) if (!held(id)) r.push_back(id);
  if (r.size() < ids.size() && onHeld) onHeld();
  return r;
}

}  // namespace fn::song
