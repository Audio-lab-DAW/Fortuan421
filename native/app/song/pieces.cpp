// Fortuan Native: clips chopped into equal pieces, copies painted one after another, and a clip drawn as long as the hand goes.
// Everything is worked out from the clips as they were when the key or the mouse went down, so a step back brings them back
// exactly and one move is one undo step. Also the scene of one clip alone (the Listen tool).
#include <algorithm>
#include <cmath>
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
fm::Path clipsPath(size_t t) { return {Seg::key(fm::key("tracks")), Seg::idx((uint32_t)t), Seg::key(fm::key("clips"))}; }

// `was` in n equal pieces; the first keeps the clip's id
std::vector<Value> pieces(const Value& was, int n, const TempoMap& tempo) {
  std::vector<Value> out;
  Value rest = was;
  const double start = num(was.get("start")), len = num(was.get("len"), 4);
  for (int i = 1; i < n; ++i) {
    Value a, b;
    if (!Song::cutClip(rest, start + len * i / n, a, b, tempo)) break;
    out.push_back(a);
    rest = b;
  }
  out.push_back(rest);
  return out;
}
}  // namespace

bool Song::openChop(const std::vector<std::string>& ids, Chop& c) const {
  c = Chop();
  for (const std::string& id : freeOf(ids)) {  // locked clips stay whole
    int t, i;
    if (!findClip(id, t, i)) continue;
    c.was.push_back({clipValue(id), {id}});
  }
  return !c.was.empty();
}

int Song::chopMost(const Chop& c) const {
  double len = 1e9;
  for (const Chop::One& o : c.was) len = std::min(len, num(o.clip.get("len"), 4));
  return std::clamp((int)std::floor(len * 32 + 1e-6), 1, 256);  // no piece shorter than a 1/128 note
}

bool Song::chopClips(Chop& c, int n, bool live) {
  if (c.was.empty() || n < 1) return false;
  fm::Tx t = tx("Chop into pieces", live);
  const Value T = t.root().get("tracks");
  for (size_t i = 0; i < T.size(); ++i) {
    const Value C = T.at(i).get("clips");
    std::vector<Value> out;
    bool any = false;
    for (size_t k = 0; k < C.size(); ++k) {
      const std::string id = text(C.at(k).get("id"));
      Chop::One* one = nullptr;
      bool first = false;
      for (Chop::One& o : c.was)
        if (auto at = std::find(o.now.begin(), o.now.end(), id); at != o.now.end()) { one = &o; first = at == o.now.begin(); break; }
      if (!one) { out.push_back(C.at(k)); continue; }
      any = true;
      if (!first) continue;  // the first piece brings all of them
      for (Value& p : pieces(one->clip, n, tempo)) out.push_back(std::move(p));
    }
    if (any) t.set(clipsPath(i), fm::makeArr(std::move(out)));
  }
  // the new pieces' ids, read back from what was written
  for (Chop::One& o : c.was) o.now.clear();
  const Value T2 = t.root().get("tracks");
  for (Chop::One& o : c.was) {
    const std::string id = text(o.clip.get("id"));
    for (size_t i = 0; i < T2.size() && o.now.empty(); ++i) {
      const Value C = T2.at(i).get("clips");
      for (size_t k = 0; k < C.size(); ++k)
        if (text(C.at(k).get("id")) == id) { for (int q = 0; q < n && k + q < C.size(); ++q) o.now.push_back(text(C.at(k + q).get("id"))); break; }
    }
  }
  const bool ok = t.commit();
  if (live) fLive = true;
  return ok;
}

bool Song::openCopies(const std::string& id, Copies& c) const {
  c = Copies();
  int t, i;
  if (!findClip(id, t, i)) return false;
  c.track = t;
  c.a = 1e300;
  c.b = -1e300;
  for (const std::string& q : chainOf(id)) {  // a repeated clip is one clip
    const Value v = clipValue(q);
    c.was.push_back(v);
    c.a = std::min(c.a, num(v.get("start")));
    c.b = std::max(c.b, num(v.get("start")) + num(v.get("len"), 4));
  }
  return c.b > c.a;
}

bool Song::layCopies(Copies& c, int n, bool live) {
  const double len = c.b - c.a;
  n = std::max(n, -(int)std::floor(c.a / len + 1e-6));  // to the left: up to the song's start
  if (n == c.n || c.was.empty()) return false;
  carryFrom(live);  // the automation under the clip is painted with it
  fCarryOf.clear();
  fm::Tx t = tx("Paint copies", live);
  const Value C = t.root().get("tracks").at((size_t)c.track).get("clips");
  const std::set<std::string> old(c.ids.begin(), c.ids.end());
  std::vector<Value> out;
  for (size_t i = 0; i < C.size(); ++i) if (!old.count(text(C.at(i).get("id")))) out.push_back(C.at(i));
  c.ids.clear();
  for (int k = 1; k <= std::abs(n); ++k)
    for (const Value& w : c.was) {
      const std::string id = fm::edits::newId();
      Value v = without(without(without(without(without(w, "rg"), "rgL"), "rgO"), "tie"), "lock");  // clips of their own: no repeats, not tied, not locked
      out.push_back(with(with(v, "id", Value::str(id)), "start", N(num(w.get("start")) + (n > 0 ? k : -k) * len)));
      c.ids.push_back(id);
      fCarryOf[id] = text(w.get("id"));
    }
  c.n = n;
  t.set(clipsPath((size_t)c.track), fm::makeArr(std::move(out)));
  carryLanes(t, live);
  return done(t, live);
}

bool Song::spanClip(const std::string& id, double start, double len, bool live) {
  int ti, ci;
  if (!findClip(id, ti, ci)) return false;
  fm::Tx t = tx("Add MIDI clip", live);
  const Value c = t.root().get("tracks").at((size_t)ti).get("clips").at((size_t)ci);
  fm::Path p = clipsPath((size_t)ti);
  p.push_back(Seg::idx((uint32_t)ci));
  t.set(p, with(with(c, "start", N(std::max(0.0, start))), "len", N(std::max(1 / 16.0, len))));
  return done(t, live);
}

Value Song::sceneOfClip(const std::string& id, double sr, const std::string& audioDir) const {
  int ti, ci;
  if (!findClip(id, ti, ci)) return Value();
  PlayClips over;
  for (const Track& t : tracks) over[t.id];  // every other clip is silent
  over[tracks[(size_t)ti].id] = {without(clipValue(id), "mute")};
  std::set<std::string> open;  // the clip's track and the groups around it are heard, muted or not
  for (int t = ti, n = 0; t >= 0 && n < 32; ++n) {
    open.insert(tracks[(size_t)t].id);
    t = trackIndex(text(value().get("tracks").at((size_t)t).get("grp")));
  }
  const Value T = value().get("tracks");
  std::vector<Value> out;
  for (size_t i = 0; i < T.size(); ++i) {
    Value t = without(T.at(i), "solo");
    out.push_back(open.count(text(t.get("id"))) ? without(t, "mute") : t);
  }
  return sceneFrom(with(value(), "tracks", fm::makeArr(std::move(out))), sr, audioDir, &over);
}

}  // namespace fn::song
