// Fortuan Native: Double (the Push's button and the command clip.double). A MIDI clip or loop becomes twice as long with its
// notes, controllers and envelopes written out a second time; an audio clip, or a clip that is repeated already, gets as many
// repeats again. Nothing that comes after it on the track is moved or covered: without room it stays as it is.
#include <algorithm>
#include <cmath>

#include "scene.h"
#include "song/env_layers.h"
#include "song/shape.h"
#include "song/song.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }

// the dots of 0..len, then the same again; where the line's end and start differ it jumps at the seam, as a loop does
std::vector<Pt> twice(const std::vector<Pt>& p, double len) {
  std::vector<Pt> r;
  if (p.empty()) return r;
  const double a = ptsAt(p, 0, p.front().v), z = ptsAt(p, len, p.back().v);
  for (double o : {0.0, len}) {
    auto edge = [&](double b, double v) { Pt q; q.b = b; q.v = v; r.push_back(q); };
    if (std::fabs(a - z) > 1e-6 && p.front().b > 1e-6 && o > 0) edge(o, a);
    for (Pt q : p)
      if (q.b >= -1e-6 && q.b <= len + 1e-6) { q.b += o; r.push_back(q); }
    if (std::fabs(a - z) > 1e-6 && (r.empty() || r.back().b < o + len - 1e-6)) edge(o + len, z);
  }
  return r;
}

Value doubled(const Value& clip, bool slot) {
  const Clip k = Song::clipFrom(clip);
  const double off = num(clip.get("off")), len = num(clip.get("len"), 4), end = off + len;
  Value c = with(clip, "len", Value::num(len * 2));
  std::vector<Song::ENote> ns;
  for (Song::ENote n : Song::notesFrom(clip.get("notes"))) {
    if (n.s >= end - 1e-9) continue;  // behind the clip's end: never heard, it must not turn up now
    n.l = std::min(n.l, end - n.s);
    ns.push_back(n);
    if (n.s < off - 1e-9) continue;
    n.s += len;
    ns.push_back(n);
  }
  c = with(c, "notes", Song::notesValue(ns));
  if (Value cc = clip.get("cc"); cc.isObj()) {
    for (uint32_t i = 0; i < clip.get("cc").obj()->size(); ++i) {
      const Value L = clip.get("cc").obj()->valAt(i);
      if (!L.isArr()) continue;
      std::vector<Value> a, b;
      for (size_t q = 0; q < L.size(); ++q) {
        const double at = num(L.at(q).get("b"));
        if (at >= end - 1e-9) continue;
        a.push_back(L.at(q));
        if (at >= off - 1e-9) b.push_back(with(L.at(q), "b", Value::num(at + len)));
      }
      a.insert(a.end(), b.begin(), b.end());
      cc = fm::objWith(cc, clip.get("cc").obj()->keyAt(i), fm::makeArr(std::move(a)));
    }
    c = with(c, "cc", cc);
  }
  auto own = [&](const std::string& key) { return slot && k.envLoop.count(key) > 0; };  // it repeats by a length of its own
  if (Value E = clip.get("env"); E.isObj()) {
    for (auto& [key, pts] : k.env)
      if (!own(key) && !pts.empty() && E.find(fm::key(key))) E = fm::objWith(E, fm::key(key), ptsValue(twice(pts, len)));
    c = with(c, "env", E);
  }
  if (Value E = clip.get("envL"); E.isObj()) {
    for (auto& [key, layers] : k.envL) {
      const Value L = E.get(key.c_str());
      if (own(key) || !L.isArr() || L.size() != layers.size()) continue;
      std::vector<Value> out;
      for (size_t i = 0; i < layers.size(); ++i) {
        const EnvLayer& l = layers[i];
        if (!l.win) { out.push_back(with(L.at(i), "pts", ptsValue(twice(l.pts, len)))); continue; }
        out.push_back(L.at(i));
        if (l.s >= len - 1e-6 || l.e <= 1e-6) continue;  // hidden behind an edge
        std::vector<Pt> p = l.pts;
        for (Pt& q : p) q.b += len;
        out.push_back(with(with(with(with(L.at(i), "id", Value::str(newLayerId())), "pts", ptsValue(p)), "s", Value::num(std::max(0.0, l.s) + len)),
                           "e", Value::num(std::min(len, l.e) + len)));
      }
      E = fm::objWith(E, fm::key(key), fm::makeArr(std::move(out)));
    }
    c = with(c, "envL", E);
  }
  return c;
}
}  // namespace

double Song::roomAfter(const std::string& id) const {
  int ti, ci;
  if (!findClip(id, ti, ci)) return 0;
  const std::vector<std::string> chain = chainOf(id);
  double end = 0, next = 1e12;
  for (const Clip& c : tracks[(size_t)ti].clips)
    if (std::find(chain.begin(), chain.end(), c.id) != chain.end()) end = std::max(end, c.start + c.len);
  for (const Clip& c : tracks[(size_t)ti].clips)
    if (c.start >= end - 1e-6 && std::find(chain.begin(), chain.end(), c.id) == chain.end()) next = std::min(next, c.start);
  return next - end;
}

std::string Song::doubleClip(const std::string& id) {
  std::string st, ss;
  if (findSlot(id, st, ss)) {
    const Value c = slotValue(st, ss);
    if (!c.get("notes").isArr()) return "An audio loop repeats by itself";
    if (num(c.get("len"), 4) > 512) return "This loop is long enough";
    return putSlot(st, ss, doubled(c, true), "Double the loop") ? "" : "Nothing to double";
  }
  int ti, ci;
  if (!findClip(id, ti, ci)) return "No clip here to double";
  const Clip& c = tracks[(size_t)ti].clips[(size_t)ci];
  if (c.held) return "This clip is locked";
  Repeats r;
  if (!openRepeats(id, r)) return "No clip here to double";
  if (roomAfter(id) < r.b - r.a - 1e-6) return "No room: another clip follows";
  if (!c.midi || r.n > 1) {
    fStore.closeStep();
    if (!layRepeats(r, r.a, r.b + (r.b - r.a), false)) return "Nothing to double";
    return "";
  }
  return editClip(id, "Double the clip", [](Value& v) { v = doubled(v, false); return true; }) ? "" : "Nothing to double";
}

}  // namespace fn::song
