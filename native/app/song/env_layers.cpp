// Fortuan Native: clip envelope layers, the page's tlLane / tlPlay / tlBack. See env_layers.h.
#include "song/env_layers.h"

#include <algorithm>
#include <cmath>
#include <set>

#include "edits.h"
#include "song/shape.h"

namespace fn::song {

double envRest(const std::string& k) { return k == "vol" ? 0.75 : k == "pan" ? 0.5 : k == "cut" ? 1 : 0; }

std::string newLayerId() { return "L" + fm::edits::newId(); }

void setEnvWin(const Clip& c, EnvLayer& l, double s, double e) {
  l.win = std::fabs(s) > kEnvEps || std::fabs(e - c.len) > kEnvEps;
  l.s = l.win ? s : 0;
  l.e = l.win ? e : 0;
}

double envTopZ(const Song& s) {
  double z = 0;
  for (const Track& t : s.tracks)
    for (const Clip& c : t.clips)
      for (const auto& [k, L] : c.envL)
        for (const EnvLayer& l : L) z = std::max(z, l.z);
  return z + 1;
}

namespace {
Pt edgeDot(double b, double v, double c = 0) { Pt p; p.b = b; p.v = v; p.c = c; p.edge = true; return p; }
// the bend a cut segment keeps from the dot before the cut
double bendBefore(const std::vector<Pt>& p, double b) {
  const Pt* pr = nullptr;
  for (const Pt& q : p) { if (q.b < b - kEnvEps) pr = &q; else break; }
  return pr && pr->s.empty() ? pr->c : 0;
}
}  // namespace

void deriveEnv(Track& t, const std::string& key) {
  struct Block { int clip; const EnvLayer* l; size_t i; double as, ae; };
  std::vector<Block> A;
  for (size_t j = 0; j < t.clips.size(); ++j) {
    const Clip& c = t.clips[j];
    auto it = c.envL.find(key);
    if (it == c.envL.end()) continue;
    for (size_t i = 0; i < it->second.size(); ++i) {
      const EnvLayer& l = it->second[i];
      const EnvWin w = envWin(c, l);
      if (w.e > w.s + kEnvEps && !l.pts.empty()) A.push_back({(int)j, &l, i, c.start + w.s, c.start + w.e});
    }
  }
  std::stable_sort(A.begin(), A.end(), [&](const Block& a, const Block& b) {
    if (a.l->z != b.l->z) return a.l->z < b.l->z;
    if (t.clips[a.clip].start != t.clips[b.clip].start) return t.clips[a.clip].start < t.clips[b.clip].start;
    return a.i < b.i;
  });
  std::vector<EnvPiece> P;
  for (size_t i = 0; i < A.size(); ++i) {
    std::vector<std::pair<double, double>> iv = {{A[i].as, A[i].ae}};
    for (size_t j = i + 1; j < A.size() && !iv.empty(); ++j) {  // what lies over it is cut out
      std::vector<std::pair<double, double>> n;
      for (auto [x, y] : iv) {
        if (A[j].ae <= x + kEnvEps || A[j].as >= y - kEnvEps) { n.push_back({x, y}); continue; }
        if (A[j].as > x + kEnvEps) n.push_back({x, A[j].as});
        if (A[j].ae < y - kEnvEps) n.push_back({A[j].ae, y});
      }
      iv.swap(n);
    }
    const double cs = t.clips[A[i].clip].start;
    for (auto [x, y] : iv) {
      if (y - x <= kEnvEps) continue;
      EnvPiece p;
      p.clip = A[i].clip;
      p.layer = A[i].l->id;
      p.as = x;
      p.ae = y;
      p.whole = iv.size() == 1 && std::fabs(x - A[i].as) < kEnvEps && std::fabs(y - A[i].ae) < kEnvEps;
      const std::vector<Pt>& L = A[i].l->pts;
      const double s = x - cs, e = y - cs, rest = envRest(key);
      for (const Pt& q : L) if (q.b >= s - kEnvEps && q.b <= e + kEnvEps) p.pts.push_back(q);
      if (L.front().b < s - kEnvEps && !(!p.pts.empty() && p.pts.front().b <= s + kEnvEps))
        p.pts.insert(p.pts.begin(), edgeDot(s, ptsAt(L, s, rest), bendBefore(L, s)));
      if (L.back().b > e + kEnvEps && !(!p.pts.empty() && p.pts.back().b >= e - kEnvEps)) p.pts.push_back(edgeDot(e, ptsAt(L, e, rest)));
      if (p.pts.empty()) p.pts.push_back(edgeDot(s, ptsAt(L, s, rest)));  // every dot is hidden: the held value shows
      P.push_back(std::move(p));
    }
  }
  std::sort(P.begin(), P.end(), [](const EnvPiece& a, const EnvPiece& b) { return a.as < b.as; });
  for (Clip& c : t.clips) c.env.erase(key);
  for (const EnvPiece& p : P) {
    std::vector<Pt>& f = t.clips[p.clip].env[key];
    f.insert(f.end(), p.pts.begin(), p.pts.end());
  }
  if (P.empty()) t.envP.erase(key);
  else t.envP[key] = std::move(P);
}

void deriveEnv(Track& t) {
  std::set<std::string> ks;
  for (const Clip& c : t.clips) for (const auto& [k, L] : c.envL) ks.insert(k);
  t.envP.clear();
  for (const std::string& k : ks) deriveEnv(t, k);
}

std::vector<Pt> envPlay(const Track& t, int clip, const std::string& key) {
  auto it = t.envP.find(key);
  if (it == t.envP.end() || clip < 0 || clip >= (int)t.clips.size()) return {};
  const Clip& c = t.clips[clip];
  const double a = c.start, z = c.start + c.len, d = envRest(key);
  std::vector<const EnvPiece*> P;
  for (const EnvPiece& p : it->second)
    if (p.ae > a + kEnvEps && p.as < z - kEnvEps && !p.pts.empty() && !t.clips[p.clip].envOff.count(key)) P.push_back(&p);
  std::vector<Pt> r;
  if (P.empty()) return r;
  auto dot = [&](double b, double v) { Pt q; q.b = b; q.v = v; r.push_back(q); };
  auto held = [&](double b, const Pt& p) { dot(b, p.v); r.back().r = p.r; };  // the first and last value hold to the window's ends
  for (size_t i = 0; i < P.size(); ++i) {
    const EnvPiece& g = *P[i];
    const double s = g.as - a, e = g.ae - a, sh = t.clips[g.clip].start - a;
    if (!(i == 0 && s <= kEnvEps) && !(i && g.as - P[i - 1]->ae <= 3e-4)) dot(s - 1e-4, d);
    if (g.pts.front().b + sh > s + kEnvEps) held(s, g.pts.front());
    bool lead = g.pts.front().b + sh > s + kEnvEps;
    for (Pt q : g.pts) { q.b += sh; q.tie = lead; lead = false; r.push_back(std::move(q)); }
    if (g.pts.back().b + sh < e - kEnvEps) { held(e, g.pts.back()); r.back().tie = true; }
    if (!(i + 1 < P.size() && P[i + 1]->as - g.ae <= 3e-4) && !(i + 1 == P.size() && e >= c.len - kEnvEps)) dot(e + 1e-4, d);
  }
  return r;
}

std::vector<EnvLayer> layersFromDots(const Track& t, int clip, const std::string& key, const std::vector<Pt>& dots) {
  const Clip& c = t.clips[clip];
  std::vector<EnvLayer> L;
  if (auto it = c.envL.find(key); it != c.envL.end()) L = it->second;
  std::vector<Pt> real;
  for (const Pt& q : dots) if (!q.edge) real.push_back(q);
  if (real.empty()) return {};
  struct Own { double s, e; size_t li; };
  std::vector<Own> own;
  if (auto it = t.envP.find(key); it != t.envP.end())
    for (const EnvPiece& p : it->second)
      if (p.clip == clip)
        for (size_t i = 0; i < L.size(); ++i) if (L[i].id == p.layer) own.push_back({p.as - c.start, p.ae - c.start, i});
  if (own.empty()) {  // nothing of its own shows: a new layer over the whole clip, on top
    EnvLayer n;
    n.id = newLayerId();
    for (const EnvLayer& l : L) n.z = std::max(n.z, l.z + 1);
    n.pts = std::move(real);
    L.push_back(std::move(n));
    return L;
  }
  // the visible dots go, the hidden ones stay
  for (size_t i = 0; i < L.size(); ++i)
    L[i].pts.erase(std::remove_if(L[i].pts.begin(), L[i].pts.end(), [&](const Pt& q) {
      for (const Own& o : own) if (o.li == i && q.b >= o.s - kEnvEps && q.b <= o.e + kEnvEps) return true;
      return false;
    }), L[i].pts.end());
  for (const Pt& q : real) {
    size_t best = 0;
    double bd = 1e300;
    for (size_t i = 0; i < own.size(); ++i) {
      const double d = q.b < own[i].s ? own[i].s - q.b : q.b > own[i].e ? q.b - own[i].e : 0;
      if (d < bd) { bd = d; best = i; }
    }
    EnvLayer& l = L[own[best].li];
    const EnvWin w = envWin(c, l);
    if (q.b < w.s - kEnvEps || q.b > w.e + kEnvEps) setEnvWin(c, l, std::min(w.s, q.b), std::max(w.e, q.b));
    l.pts.push_back(q);
  }
  for (EnvLayer& l : L) std::stable_sort(l.pts.begin(), l.pts.end(), [](const Pt& a, const Pt& b) { return a.b < b.b; });
  L.erase(std::remove_if(L.begin(), L.end(), [](const EnvLayer& l) { return l.pts.empty(); }), L.end());
  return L;
}

std::vector<Pt> pieceDots(const Track& t, const EnvPiece& p, double a, double b, double rest) {
  const double cs = t.clips[p.clip].start, lo = std::max(p.as, a), hi = std::min(p.ae, b);
  std::vector<Pt> r;
  for (Pt q : p.pts) {
    q.b += cs;
    if (q.b < lo - kEnvEps || q.b > hi + kEnvEps) continue;
    q.b = std::clamp(q.b, lo, hi);
    q.edge = false;
    r.push_back(std::move(q));
  }
  auto end = [&](double at, double c) { Pt q = edgeDot(at, ptsAt(p.pts, at - cs, rest), c); q.edge = false; return q; };
  if (r.empty() || r.front().b > lo + kEnvEps) r.insert(r.begin(), end(lo, bendBefore(p.pts, lo - cs)));
  if (r.back().b < hi - kEnvEps) r.push_back(end(hi, 0));
  return r;
}

}  // namespace fn::song
