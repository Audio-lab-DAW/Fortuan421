// Fortuan Native: a random range on an automation dot (Pt::r). Every pass of the song (Play, a jump, each round of the loop)
// picks another value between v - r and v + r, inside 0 to 100 %. 421Thalamus picks (engine/core/rand_range.h); the same sum here
// shows what it picked. A dot goes to it as its lowest value and a weight, and the plain dots a shaped line becomes lean on
// both ends of their line, so the shape follows the picks.
#pragma once
#include <algorithm>
#include <string>
#include <vector>

#include "../../engine/core/rand_range.h"
#include "song/shape.h"

namespace fn::song {

inline double rndLow(const Pt& p) { return p.r > 0 ? std::max(0.0, p.v - p.r) : p.v; }
inline double rndHigh(const Pt& p) { return p.r > 0 ? std::min(1.0, p.v + p.r) : p.v; }
inline bool anyRandom(const std::vector<Pt>& p) { return std::any_of(p.begin(), p.end(), [](const Pt& q) { return q.r > 0; }); }

// which random dot of the list each one is (a tied dot shares its neighbour's pick)
inline std::vector<uint32_t> rndPlaces(const std::vector<Pt>& p) {
  std::vector<uint32_t> n(p.size(), 0);
  uint32_t k = 0;
  for (size_t i = 0; i < p.size(); ++i) {
    if (!(p[i].r > 0)) continue;
    if (p[i].tie && k) n[i] = k - 1;
    else n[i] = k++;
  }
  return n;
}

// a parameter lane's own number: its dots pick for themselves
inline uint32_t rndSalt(const std::string& pid) {
  uint32_t h = 2166136261u;
  for (unsigned char c : pid) h = (h ^ c) * 16777619u;
  return h;
}

// what 421Thalamus gets: plain dots (bake) with the random dots at their lowest, and beside them the weights; no weights = none
inline std::vector<Pt> bakeRandom(const std::vector<Pt>& p, std::vector<al::RandPt>& w) {
  w.clear();
  if (!anyRandom(p)) return bake(p);
  const std::vector<uint32_t> n = rndPlaces(p);
  std::vector<Pt> r;
  auto put = [&](Pt q, const al::RandPt& x) { r.push_back(std::move(q)); w.push_back(x); };
  auto width = [](const Pt& q) { return rndHigh(q) - rndLow(q); };
  for (size_t i = 0; i < p.size(); ++i) {
    const Pt& a = p[i];
    if (a.s.empty() || i + 1 >= p.size()) {
      Pt q = a;
      q.s.clear();
      q.v = rndLow(a);
      al::RandPt x;
      if (a.r > 0) x.add(n[i], width(a));
      put(q, x);
      continue;
    }
    const Pt& z = p[i + 1];
    Pt u = a, o = z;  // the shape from 0 to 1: how far each of its dots is on the way
    u.v = 0;
    o.v = 1;
    const std::vector<Pt> f = bake({u, o});
    for (size_t k = 0; k + 1 < f.size(); ++k) {
      Pt q;
      q.b = f[k].b;
      q.v = rndLow(a) + (rndLow(z) - rndLow(a)) * f[k].v;
      al::RandPt x;
      if (a.r > 0 && f[k].v < 1) x.add(n[i], width(a) * (1 - f[k].v));
      if (z.r > 0 && f[k].v > 0) x.add(n[i + 1], width(z) * f[k].v);
      put(q, x);
    }
  }
  return r;
}

// the dots as this pass plays them (pass 0 = the song stands: as they were drawn)
inline std::vector<Pt> pickedPts(std::vector<Pt> p, uint32_t pass, uint32_t salt) {
  if (!pass || !anyRandom(p)) return p;
  const std::vector<uint32_t> n = rndPlaces(p);
  for (size_t i = 0; i < p.size(); ++i)
    if (p[i].r > 0) p[i].v = rndLow(p[i]) + (rndHigh(p[i]) - rndLow(p[i])) * al::randPick(pass, salt, n[i]);
  return p;
}
inline double ptsAtPass(const std::vector<Pt>& p, double b, double def, uint32_t pass, const std::string& pid) {
  // only the two dots around the beat count (this runs for every open lane in every frame)
  const auto it = std::lower_bound(p.begin(), p.end(), b, [](const Pt& q, double x) { return q.b < x; });
  if (p.empty()) return def;
  const size_t z = std::min(size_t(it - p.begin()), p.size() - 1), a = z ? z - 1 : 0;
  std::vector<Pt> two = {p[a], p[z]};
  if (!pass || !(two[0].r > 0 || two[1].r > 0)) return ptsAt(two, b, def);
  uint32_t n = 0;
  for (size_t i = 0; i < a; ++i) n += p[i].r > 0;
  const uint32_t salt = rndSalt(pid);
  for (size_t k = 0; k < 2; ++k)
    if (Pt& q = two[k]; q.r > 0) q.v = rndLow(q) + (rndHigh(q) - rndLow(q)) * al::randPick(pass, salt, n + (k && a != z && two[0].r > 0 ? 1 : 0));
  return ptsAt(two, b, def);
}

}  // namespace fn::song
