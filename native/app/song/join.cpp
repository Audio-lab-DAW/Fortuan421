// Fortuan Native: Join clips (Cmd+J, the clip menu, the Glue tool). The picked clips of a track become one clip from the first
// one's start to the last one's end; the empty space between them becomes part of it. Every note, controller and envelope
// stays where it sounds. Audio can stay the recording it is only when its pieces lie end to end as they were cut; anything
// else is rendered into one new recording with silence in the gaps (rest/bounce.cpp), which joinRenders() tells beforehand.
#include <algorithm>
#include <cmath>
#include <set>

#include "scene.h"
#include "song/env_layers.h"
#include "song/song.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
constexpr double kTouch = 1e-4;  // beats: closer than this two clips touch
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
Value N(double d) { return Value::num(std::round(d * 1e6) / 1e6); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }
Value without(const Value& o, const char* k) { return fm::objWithout(o, fm::key(k)); }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
bool isMidi(const Value& c) { return c.get("notes").isArr(); }
bool muted(const Value& c) { return fm::scene::truthy(c.get("mute")); }
double startOf(const Value& c) { return num(c.get("start")); }
double lenOf(const Value& c) { return num(c.get("len"), 4); }
double endOf(const Value& c) { return startOf(c) + lenOf(c); }

// pieces of one recording lying end to end the way a cut leaves them, with nothing done to one that the others do not have
bool oneRecording(const std::vector<Value>& P) {
  for (size_t i = 1; i < P.size(); ++i) {
    const Value &a = P[i - 1], &b = P[i];
    if (text(a.get("buf")) != text(b.get("buf")) || std::fabs(startOf(b) - endOf(a)) > .01) return false;
    if (std::fabs(num(b.get("off")) - num(a.get("off")) - lenOf(a)) > .01) return false;
    if (num(a.get("gain")) != num(b.get("gain")) || muted(a) != muted(b) || num(a.get("fo")) > kTouch || num(b.get("fi")) > kTouch) return false;
    for (const char* k : {"cd", "warp"}) if (!fm::equal(a.get(k), b.get(k))) return false;
    if (fm::scene::truthy(a.get("cd").get("rev"))) return false;  // backwards, the pieces play in the other order
  }
  return true;
}

// the clips' envelopes of one parameter in the joined clip's beats. A layer plays where its own clip was, so what lay in a gap
// before still does; the two halves a cut made of a layer are one again
std::vector<EnvLayer> joinedLayers(const std::vector<Value>& P, const std::string& key, double at, double len) {
  std::vector<EnvLayer> out;
  for (const Value& v : P) {
    const Clip c = Song::clipFrom(v);
    const auto it = c.envL.find(key);
    if (it == c.envL.end() || c.envOff.count(key)) continue;  // a bypassed one is not heard
    const double d = c.start - at;
    for (const EnvLayer& l : it->second) {
      const EnvWin w = envWin(c, l);
      if (w.e <= w.s + kEnvEps || l.pts.empty()) continue;
      EnvLayer n = l;
      n.id = newLayerId();  // linked copies carry the same ids
      n.win = true;
      n.s = w.s + d;
      n.e = w.e + d;
      for (Pt& p : n.pts) p.b += d;
      auto same = [&](const EnvLayer& o) {
        if (std::fabs(o.e - n.s) > kTouch || o.z != n.z || o.pts.size() != n.pts.size()) return false;
        for (size_t i = 0; i < n.pts.size(); ++i)
          if (std::fabs(o.pts[i].b - n.pts[i].b) > kTouch || std::fabs(o.pts[i].v - n.pts[i].v) > 1e-6 || o.pts[i].c != n.pts[i].c || o.pts[i].s != n.pts[i].s) return false;
        return true;
      };
      const auto o = std::find_if(out.begin(), out.end(), same);
      if (o != out.end()) o->e = n.e;
      else out.push_back(std::move(n));
    }
  }
  for (EnvLayer& l : out) if (std::fabs(l.s) < kTouch && std::fabs(l.e - len) < kTouch) l.win = false;
  return out;
}

Value withEnvelopes(Value c, const std::vector<Value>& P, double at, double len) {
  for (const char* k : {"vol", "pan", "cut", "res"}) {
    const std::vector<EnvLayer> L = joinedLayers(P, k, at, len);
    std::vector<Value> ls;
    const EnvLayer* top = nullptr;
    for (const EnvLayer& l : L) {
      if (!top || l.z >= top->z) top = &l;
      Value x = with(with(with(fm::emptyObj(), "id", Value::str(l.id)), "z", Value::num(l.z)), "pts", ptsValue(l.pts));
      if (l.win) x = with(with(x, "s", N(l.s)), "e", N(l.e));
      ls.push_back(x);
    }
    for (const char* f : {"envL", "env", "envOff", "envLoop"}) {
      Value O = c.get(f);
      if (O.isObj() && O.find(k)) c = with(c, f, without(O, k));
    }
    if (!top) continue;
    c = with(c, "envL", with(c.get("envL").isObj() ? c.get("envL") : fm::emptyObj(), k, fm::makeArr(std::move(ls))));
    c = with(c, "env", with(c.get("env").isObj() ? c.get("env") : fm::emptyObj(), k, ptsValue(top->pts)));
  }
  return c;
}

// a note that rang on over the cut, seen from the clip it began in: the clip that goes on there holds the same note
bool ringsOn(const std::vector<Value>& P, const Value& from, const Song::ENote& n) {
  for (const Value& c : P) {
    if (std::fabs(startOf(c) - endOf(from)) > kTouch || muted(c) != muted(from)) continue;
    const double d = (startOf(from) - num(from.get("off"))) - (startOf(c) - num(c.get("off")));
    for (const Song::ENote& m : Song::notesFrom(c.get("notes")))
      if (m.p == n.p && std::fabs(m.s - n.s - d) < kTouch && std::fabs(m.l - n.l) < kTouch && m.s < num(c.get("off")) - kTouch) return true;
  }
  return false;
}

Value joinedNotes(Value g, const std::vector<Value>& P, double at, double end, bool allMuted) {
  std::vector<Song::ENote> notes;
  for (const Value& c : P) {
    const double off = num(c.get("off")), len = lenOf(c);
    for (Song::ENote n : Song::notesFrom(c.get("notes"))) {
      if (n.s < off - 1e-9 || n.s >= off + len - 1e-9) continue;  // outside its clip: never heard, it must not turn up now
      if (n.s + n.l > off + len) n.l = ringsOn(P, c, n) ? std::min(n.l, end - startOf(c) + off - n.s) : off + len - n.s;
      n.s += startOf(c) - off - at;
      n.m = n.m || (muted(c) && !allMuted);  // a muted clip's notes stay silent, and stay there
      notes.push_back(std::move(n));
    }
  }
  g = with(g, "notes", Song::notesValue(notes));

  // controllers. The bend goes back to the middle and the mod wheel to 0 where a clip ends (scene_load.h): written out here
  double range = 0;
  for (const Value& c : P) if (c.get("cc").get("pb").size()) range = std::max(range, num(c.get("pbr"), 2));
  std::vector<std::pair<std::string, std::vector<Value>>> lanes;
  for (const Value& c : P) {
    if (muted(c) && !allMuted) continue;
    const Value C = c.get("cc");
    if (!C.isObj()) continue;
    const double off = num(c.get("off")), len = lenOf(c), d = startOf(c) - off - at;
    for (uint32_t i = 0; i < C.obj()->size(); ++i) {
      const std::string k = fm::keyText(C.obj()->keyAt(i));
      const Value L = C.obj()->valAt(i);
      const bool bend = k == "pb";
      const double scale = bend && range > 0 ? num(c.get("pbr"), 2) / range : 1;
      std::vector<Value> pts;
      for (size_t q = 0; q < L.size(); ++q) {
        const double b = num(L.at(q).get("b"), -1);
        if (b < off - 1e-9 || b > off + len + 1e-9) continue;
        Value p = with(L.at(q), "b", N(b + d));
        if (scale != 1) p = with(p, "v", N(.5 + (num(p.get("v"), .5) - .5) * scale));
        pts.push_back(p);
      }
      if (pts.empty()) continue;
      if ((bend || k == "1") && endOf(c) < end - kTouch) pts.push_back(with(with(fm::emptyObj(), "b", N(endOf(c) - at)), "v", Value::num(bend ? .5 : 0)));
      auto l = std::find_if(lanes.begin(), lanes.end(), [&](auto& x) { return x.first == k; });
      if (l == lanes.end()) l = lanes.insert(lanes.end(), {k, {}});
      l->second.insert(l->second.end(), pts.begin(), pts.end());
    }
  }
  g = without(g, "cc");
  if (!lanes.empty()) {
    Value cc = fm::emptyObj();
    for (auto& [k, L] : lanes) {
      std::stable_sort(L.begin(), L.end(), [](const Value& a, const Value& b) { return num(a.get("b")) < num(b.get("b")); });
      cc = with(cc, k.c_str(), fm::makeArr(std::move(L)));
    }
    g = with(g, "cc", cc);
  }
  if (range > 0) g = with(g, "pbr", Value::num(range));
  for (const char* k : {"steps", "ver", "vers"}) g = without(g, k);  // a step pattern or another version covers one of the clips only
  return with(g, "off", Value::num(0));
}

std::vector<Value> picked(const Value& clips, const std::vector<std::string>& ids, bool midi) {
  std::vector<Value> P;
  for (size_t i = 0; i < clips.size(); ++i)
    if (isMidi(clips.at(i)) == midi && std::find(ids.begin(), ids.end(), text(clips.at(i).get("id"))) != ids.end()) P.push_back(clips.at(i));
  std::sort(P.begin(), P.end(), [](const Value& a, const Value& b) { return startOf(a) < startOf(b); });
  return P;
}
}  // namespace

Song::JoinPlan Song::joinPlan(const std::vector<std::string>& ids) const {
  JoinPlan r;
  const Value T = value().get("tracks");
  for (size_t i = 0; i < T.size(); ++i) {
    const Value C = T.at(i).get("clips");
    bool any = false;
    for (bool midi : {false, true}) {
      std::vector<Value> P = picked(C, ids, midi);
      if (P.size() < 2) continue;
      any = true;
      const double a = startOf(P[0]);
      double e = a;
      for (const Value& c : P) e = std::max(e, endOf(c));
      std::vector<std::string> mine;
      for (size_t k = 0; k < C.size(); ++k) {  // one that lies between them comes along: it would be hidden under the new clip
        const Value c = C.at(k);
        if (isMidi(c) == midi && startOf(c) >= a - kTouch && endOf(c) <= e + kTouch) mine.push_back(text(c.get("id")));
      }
      P = picked(C, mine, midi);
      double to = endOf(P[0]);
      for (const Value& c : P) {
        r.gaps = r.gaps || startOf(c) > to + kTouch;
        to = std::max(to, endOf(c));
      }
      if (!midi && !oneRecording(P)) r.render.insert(r.render.end(), mine.begin(), mine.end());
      r.ids.insert(r.ids.end(), mine.begin(), mine.end());
    }
    r.tracks += any;
  }
  return r;
}

bool Song::glueClips(const std::vector<std::string>& ids) {
  fm::Tx t = fStore.begin("Join clips");
  const Value T = t.root().get("tracks");
  bool any = false;
  for (size_t i = 0; i < T.size(); ++i) {
    const Value C = T.at(i).get("clips");
    std::set<std::string> gone;
    std::vector<Value> made;
    for (bool midi : {false, true}) {
      const std::vector<Value> P = picked(C, ids, midi);
      if (P.size() < 2 || (!midi && !oneRecording(P))) continue;
      const double at = startOf(P[0]);
      double end = at;
      bool allMuted = true;
      for (const Value& c : P) {
        end = std::max(end, endOf(c));
        allMuted = allMuted && muted(c);
        gone.insert(text(c.get("id")));
      }
      Value g = P[0];
      for (const char* k : {"rg", "rgL", "rgO", "link"}) g = without(g, k);  // a clip of its own: no repeat, no linked copy
      g = with(g, "len", N(end - at));
      if (midi) {
        g = joinedNotes(g, P, at, end, allMuted);
        g = with(g, "mute", Value::boolean(allMuted));
      } else {
        for (const char* k : {"fo", "foc", "fos", "xo"}) g = P.back().find(k) ? with(g, k, P.back().get(k)) : without(g, k);
      }
      made.push_back(withEnvelopes(g, P, at, end - at));
    }
    if (made.empty()) continue;
    std::vector<Value> out;
    for (size_t k = 0; k < C.size(); ++k) if (!gone.count(text(C.at(k).get("id")))) out.push_back(C.at(k));
    out.insert(out.end(), made.begin(), made.end());
    t.set({Seg::key(fm::key("tracks")), Seg::idx((uint32_t)i), Seg::key(fm::key("clips"))}, fm::makeArr(std::move(out)));
    any = true;
  }
  return any && t.commit();
}

}  // namespace fn::song
