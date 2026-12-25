// Fortuan Native: grooves of a clip, see groove.h.
#include "song/groove.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

#include "edits.h"
#include "song/song.h"

namespace fn::song {
namespace {
using fm::Seg;
using fm::Value;

double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }
Value without(const Value& o, const char* k) { return o.find(k) ? fm::objWithout(o, fm::key(k)) : o; }
double r6(double d) { return std::round(d * 1e6) / 1e6; }

constexpr double kStep = 0.25;    // a 1/16, beats
constexpr double kReach = 0.3;    // of a 1/16: further from its place than this and a hit is left alone (1/3 is a triplet)
constexpr double kGap = 0.1;      // of a 1/16: two steps never come closer
constexpr double kShare = 0.1;    // of a 1/16: bars that nowhere differ more than this from each other are one bar played again

// steps that would change places or lie on each other (a hand-made or damaged groove) keep a little room
void inOrder(Groove& g) {
  for (double& t : g.t) t = std::clamp(t, -0.9, 0.9);
  for (int i = 1; i < g.steps(); ++i) g.t[(size_t)i] = std::max(g.t[(size_t)i], g.t[(size_t)i - 1] - 1 + kGap);
}

double within(double x) { return x / kStep - std::floor(x / kStep + 1e-7); }  // the place inside its 1/16, 0..1

// where the note came from; written for one that did not move too: it is not new any more (grooveNew)
void remember(Song::ENote& n, double s0, double v0) {
  if (!n.raw.isObj()) n.raw = fm::emptyObj();
  n.raw = with(n.raw, "gr", fm::makeArr({Value::num(r6(s0 - n.s)), Value::num(r6(within(n.s))), Value::num(r6(v0 - n.v)), Value::num(n.v)}));
}
void ungroove(Song::ENote& n) {  // back to its own place and velocity
  n.s = Song::ownStart(n);
  n.v = Song::ownVel(n);
  n.raw = without(n.raw, "gr");
}

struct Worked { int moved = 0, left = 0; };

// ns: notes at their own places. Chords of three notes and more keep how they were strummed. only: just these (null = all)
Worked groove(std::vector<Song::ENote>& ns, const Groove& g, const SigMap& sigs, double start, double off, double len, double timing, double accents, const std::vector<char>* only) {
  Worked w;
  const double base = start - off;
  struct On { size_t i; GroovePlace p; };
  std::map<long, std::vector<On>> steps;  // by the line it belongs to
  for (size_t i = 0; i < ns.size(); ++i) {
    if (only && !(*only)[i]) continue;
    GroovePlace p;
    if (!groovePlace(g, sigs, start, base + ns[i].s, p)) { if (ns[i].s >= off - 1e-9 && ns[i].s < off + len) ++w.left; remember(ns[i], ns[i].s, ns[i].v); continue; }
    steps[std::lround(p.line / kStep * 16)].push_back({i, p});
  }
  for (auto& [line, on] : steps) {
    std::vector<int> pitches;
    double first = 1e9;  // of the notes of this step
    for (const On& o : on) { pitches.push_back(ns[o.i].p); first = std::min(first, base + ns[o.i].s); }
    std::sort(pitches.begin(), pitches.end());
    const bool chord = std::unique(pitches.begin(), pitches.end()) - pitches.begin() >= 3;
    for (const On& o : on) {
      Song::ENote& n = ns[o.i];
      const double s0 = n.s, v0 = n.v;
      const double lowest = s0 >= off - 1e-9 ? off + (chord ? s0 + base - first : 0) : 0;  // the clip's first notes stay inside it
      n.s = r6(std::max(lowest, s0 + (o.p.to - (chord ? first : base + s0)) * timing));
      n.v = std::round(std::clamp(v0 * (1 + (g.v[(size_t)o.p.step] - 1) * accents), 0.02, 1.0) * 1e4) / 1e4;
      if (std::fabs(n.s - s0) > 1e-6 && s0 >= off - 1e-9 && s0 < off + len) ++w.moved;
      remember(n, s0, v0);
    }
  }
  return w;
}

double pct(const Value& v) { return v.isNum() ? std::clamp(v.num(), 0.0, 1.0) : 1; }
GrooveSet setOf(const Value& G) { return {pct(G.get("tm")), pct(G.get("ac")), num(G.get("off")) > 0}; }
Value stored(const Groove& g, const GrooveSet& s) {
  Value G = g.value();
  if (s.timing < 1) G = with(G, "tm", Value::num(s.timing));
  if (s.accents < 1) G = with(G, "ac", Value::num(s.accents));
  if (s.off) G = with(G, "off", Value::num(1));
  return G;
}
}  // namespace

// ---- the groove itself
bool Groove::moves() const { return std::any_of(t.begin(), t.end(), [](double x) { return std::fabs(x) > 0.004; }); }

Groove Groove::from(const Value& G) {
  Groove g;
  const Value d = G.get("d"), T = d.get("t"), V = d.get("v"), H = d.get("h");
  if (!T.isArr() || T.size() < 1) return g;
  const size_t n = std::min<size_t>(T.size(), 256);
  g.name = G.get("name").isStr() ? std::string(G.get("name").str()) : "Groove";
  g.bar = std::clamp((int)num(d.get("n"), 16), 1, 64);
  for (size_t i = 0; i < n; ++i) {
    g.t.push_back(num(T.at(i)));
    g.v.push_back(std::clamp(num(V.isArr() && i < V.size() ? V.at(i) : Value(), 1), 0.0, 2.0));
    g.hit.push_back(!H.isArr() || (i < H.size() && num(H.at(i)) > 0));
  }
  if (g.steps() % g.bar) g.bar = g.steps();
  inOrder(g);
  return g;
}

Value Groove::value() const {
  std::vector<Value> T, V, H;
  for (size_t i = 0; i < t.size(); ++i) { T.push_back(Value::num(std::round(t[i] * 1e4) / 1e4)); V.push_back(Value::num(std::round(v[i] * 1e3) / 1e3)); H.push_back(Value::num(hit[i] ? 1 : 0)); }
  fm::ObjBuilder d, o;
  d.set(fm::key("t"), fm::makeArr(std::move(T)));
  d.set(fm::key("v"), fm::makeArr(std::move(V)));
  d.set(fm::key("h"), fm::makeArr(std::move(H)));
  if (bar != 16) d.set(fm::key("n"), Value::num(bar));
  o.set(fm::key("name"), Value::str(name));
  o.set(fm::key("d"), d.build());
  return o.build();
}

std::string grooveMs(double ms) {
  const long n = std::lround(std::fabs(ms));
  return n < 1 ? "on the grid" : std::to_string(n) + " ms " + (ms < 0 ? "earlier" : "later");
}

// ---- reading it
std::string grooveFrom(const std::vector<GrooveHit>& hits, const SigMap& sigs, double anchor, double end, const std::string& name, Groove& out) {
  if (hits.size() < 3) return "There are too few notes or hits to read a groove from";
  const SigMap::Pos first = sigs.pos(std::max(0.0, anchor) + 1e-6);
  const int perBar = std::clamp((int)std::lround(first.len / kStep), 1, 64);
  struct H { int bar, step; double t, v; };
  std::vector<H> hs;
  int bars = 1;
  for (const GrooveHit& h : hits) {
    if (h.beat < anchor - 0.06 || h.beat >= end - 1e-6) continue;
    const double at = (h.beat - first.start) / kStep;  // the bars all count as the first one: a groove has one metre
    const long k = std::lround(at);
    if (k < 0) continue;
    if (h.beat > end - 0.06 && k * kStep + first.start >= end - 1e-6) continue;  // the next bar's first hit, a touch early
    hs.push_back({(int)(k / perBar), (int)(k % perBar), at - (double)k, std::max(0.0, h.vel)});
    bars = std::max(bars, hs.back().bar + 1);
  }
  if (hs.size() < 3) return "There are too few notes or hits to read a groove from";
  // swung eighths: the second one stands past the middle of the beat, closest to the last 1/16. A beat that has something
  // there and nothing on its 2nd and 3rd 1/16 is one of those: it is the 3rd, played late
  {
    std::map<std::pair<int, int>, unsigned> has;  // bar and beat -> which 1/16 play
    double sum = 0; int n = 0, other = 0;
    for (const H& h : hs) has[{h.bar, h.step / 4}] |= 1u << (h.step % 4);
    for (const H& h : hs) {
      const unsigned m = has[{h.bar, h.step / 4}];
      if (h.step % 4 == 3 && !(m & 6u)) { sum += h.t; ++n; }
      else if (h.step % 4 == 1 || h.step % 4 == 2) ++other;
    }
    if (n >= 2 && sum / n < -0.18 && other * 3 <= n)
      for (H& h : hs) if (h.step % 4 == 3 && !(has[{h.bar, h.step / 4}] & 6u)) { --h.step; h.t += 1; }
  }
  // is it on the song's beat at all? A recording at another speed has its hits anywhere
  {
    double S[4] = {}, Q[4] = {}; int n[4] = {};
    for (const H& h : hs) { const int k = h.step % 4; S[k] += h.t; Q[k] += h.t * h.t; ++n[k]; }
    double var = 0; int all = 0;
    for (int k = 0; k < 4; ++k) if (n[k] > 1) { var += Q[k] - S[k] * S[k] / n[k]; all += n[k]; }
    if (all >= 6 && std::sqrt(var / all) > 0.23) return "Its hits do not follow the song's beat. Warp it to the song's tempo first, then extract the groove";
  }
  // each step of each bar: its loudest hit
  std::map<std::pair<int, int>, H> best;
  for (const H& h : hs) { auto [it, fresh] = best.insert({{h.bar, h.step}, h}); if (!fresh && h.v > it->second.v) it->second = h; }
  auto fold = [&](int B, std::vector<double>& t, std::vector<double>& v, std::vector<int>& n) {
    t.assign((size_t)(B * perBar), 0); v = t; n.assign(t.size(), 0);
    for (auto& [k, h] : best) { const size_t i = (size_t)(k.first % B * perBar + k.second); t[i] += h.t; v[i] += h.v; ++n[i]; }
    for (size_t i = 0; i < t.size(); ++i) if (n[i]) { t[i] /= n[i]; v[i] /= n[i]; }
  };
  std::vector<double> t, v;
  std::vector<int> n;
  for (int B : {1, 2, 4}) {
    fold(B, t, v, n);
    if (B >= bars || B == 4) break;
    double e = 0;
    for (auto& [k, h] : best) e = std::max(e, std::fabs(h.t - t[(size_t)(k.first % B * perBar + k.second)]));
    if (e < kShare) break;
  }
  const int N = (int)t.size();
  double mean = 0; int cnt = 0;
  for (int i = 0; i < N; ++i) if (n[(size_t)i]) { mean += v[(size_t)i]; ++cnt; }
  mean = cnt ? mean / cnt : 0;
  Groove g;
  g.name = name;
  g.bar = perBar;
  g.t.assign((size_t)N, 0); g.v.assign((size_t)N, 1); g.hit.assign((size_t)N, 0);
  for (int i = 0; i < N; ++i) if (n[(size_t)i]) { g.hit[(size_t)i] = 1; g.t[(size_t)i] = t[(size_t)i]; g.v[(size_t)i] = mean > 1e-9 ? std::clamp(v[(size_t)i] / mean, 0.2, 1.6) : 1; }
  // the steps nobody played: as the same place of the other half bars and beats was played, else on the grid
  for (int i = 0; i < N; ++i) {
    if (g.hit[(size_t)i]) continue;
    bool got = false;
    for (int cls : {8, 4}) {
      double T = 0, V = 0; int m = 0;
      for (int k = 0; k < N; ++k) if (g.hit[(size_t)k] && k % cls == i % cls) { T += g.t[(size_t)k]; V += g.v[(size_t)k]; ++m; }
      if (!m) continue;
      g.t[(size_t)i] = T / m; g.v[(size_t)i] = V / m;
      got = true;
      break;
    }
    if (got) continue;
    // between swung eighths the empty 1/16 stand in the middle, so quicker notes still come in order
    const auto swung8 = [&](int k) { k = (k % N + N) % N; return g.hit[(size_t)k] ? g.t[(size_t)k] : 0; };
    const double a = swung8(i - 1), z = swung8(i + 1);
    if (std::fabs(a) > 0.4 || std::fabs(z) > 0.4) g.t[(size_t)i] = (a + z) / 2;
  }
  inOrder(g);
  out = std::move(g);
  return {};
}

bool groovePlace(const Groove& g, const SigMap& sigs, double anchor, double beat, GroovePlace& out) {
  if (g.empty()) return false;
  const int first = sigs.pos(std::max(0.0, anchor) + 1e-6).bar, bars = std::max(1, g.steps() / g.bar);
  const SigMap::Pos p = sigs.pos(std::max(0.0, beat) + 1e-7);
  const double at = (beat - p.start) / kStep;
  const int in = std::max(1, (int)std::lround(p.len / kStep)), k0 = (int)std::floor(at);
  double best = 1e9;
  for (int k = k0 - 1; k <= k0 + 2; ++k) {
    int bar = p.bar, st = k;
    if (st < 0) { if (beat < 1e-6 && p.bar == 0) continue; st += in; --bar; }
    else if (st >= in) { st -= in; ++bar; }
    const int step = (((bar - first) % bars + bars) % bars) * g.bar + st % g.bar;
    const double to = k + g.t[(size_t)step], d = std::min(std::fabs(at - k), std::fabs(at - to));
    if (d < best - 1e-9) { best = d; out = {step, p.start + k * kStep, p.start + to * kStep}; }
  }
  return best <= kReach;
}

// ---- on the song's clips
double Song::ownStart(const ENote& n) {
  const Value G = n.raw.get("gr");
  if (!G.isArr() || G.size() < 4) return n.s;
  const double off = std::fabs(within(n.s) - num(G.at(1)));
  return std::min(off, 1 - off) < 1e-4 ? std::max(0.0, n.s + num(G.at(0))) : n.s;
}
double Song::ownVel(const ENote& n) {
  const Value G = n.raw.get("gr");
  return G.isArr() && G.size() > 3 && std::fabs(n.v - num(G.at(3))) < 2e-4 ? std::clamp(n.v + num(G.at(2)), 0.0, 1.0) : n.v;
}

void Song::readGroove(const Value& c, Clip& x) {
  const Value G = x.midi ? c.get("groove") : c.get("warp").get("gr");
  if (!G.isObj()) return;
  Groove g = Groove::from(G);
  if (g.empty()) return;
  x.groove = std::make_shared<const Groove>(std::move(g));
  x.grooveSet = setOf(G);
}

void Song::grooveNew(const std::string& id, std::vector<ENote>& ns) const {
  const Value c = clipValue(id), G = c.get("groove");
  if (!G.isObj()) return;
  std::vector<char> fresh(ns.size());
  for (size_t i = 0; i < ns.size(); ++i) fresh[i] = !ns[i].raw.get("gr").isArr();
  if (num(G.get("off")) > 0) return;
  if (std::count(fresh.begin(), fresh.end(), 1)) groove(ns, Groove::from(G), sigs, num(c.get("start")), num(c.get("off")), std::max(0.0625, num(c.get("len"), 4)), pct(G.get("tm")), pct(G.get("ac")), &fresh);
}

int Song::setGroove(const std::vector<std::string>& ids, const Groove* g, GrooveSet set, bool live, const char* label, GrooveWork* work) {
  set.timing = std::clamp(set.timing, 0.0, 1.0);
  set.accents = std::clamp(set.accents, 0.0, 1.0);
  const double timing = set.off ? 0 : set.timing, accents = set.off ? 0 : set.accents;
  std::vector<std::pair<fm::Path, Value>> put;
  int n = 0;
  for (const std::string& id : ids) {
    int ti, ci;
    std::string st, ss;
    const bool slot = findSlot(id, st, ss);
    if (!slot && !findClip(id, ti, ci)) continue;
    const Value v0 = slot ? slotValue(st, ss) : clipValue(id);
    Value v = v0;
    if (v.get("notes").isArr()) {
      if (!g && !v.get("groove").isObj()) continue;
      std::vector<ENote> ns = notesFrom(v.get("notes"));
      for (ENote& e : ns) ungroove(e);
      if (g && !set.off) {
        const Worked w = groove(ns, *g, sigs, num(v.get("start")), num(v.get("off")), std::max(0.0625, num(v.get("len"), 4)), timing, accents, nullptr);
        if (work) { work->moved += w.moved; work->left += w.left; }
      }
      v = with(v, "notes", notesValue(ns));
      if (g) {
        v = with(v, "groove", stored(*g, set));
      } else v = without(v, "groove");
    } else {
      if (slot || !v.get("buf").isStr()) continue;
      const Clip& c = tracks[(size_t)ti].clips[(size_t)ci];
      Value w = v.get("warp").isObj() ? v.get("warp") : fm::emptyObj();
      if (!g && !w.get("gr").isObj()) continue;
      const std::vector<WarpPt> marks = quantizedWarp(c, warpMarks(c), g ? kStep : 0, timing, g);
      if (g) {
        if (work) for (size_t i = 1; i + 1 < marks.size(); ++i) {
          const double at = marks[i].base();
          if (at < c.off - 1e-6 || at >= c.off + c.len) continue;
          GroovePlace p;
          if (!groovePlace(*g, sigs, c.start, c.start - c.off + at, p)) ++work->left;
          else if (std::fabs(marks[i].b - at) > 1e-5) ++work->moved;
        }
        Value G = stored(*g, set);
        if (!c.warpOn || num(w.get("gr").get("was")) > 0) G = with(G, "was", Value::num(1));  // it had no warp: none again without the groove
        w = with(with(with(with(w, "on", Value::boolean(true)), "pts", warpPtsValue(marks)), "gr", G), "qg", Value::num(kStep));
        w = timing < 1 ? with(w, "qa", Value::num(timing)) : without(w, "qa");
        if (!w.get("mode").isStr()) w = with(w, "mode", Value::str("beats"));
        v = with(v, "warp", w);
      } else {
        const bool was = num(w.get("gr").get("was")) > 0;
        // only markers on found hits: nothing of the user's own goes with them
        const bool mine = std::any_of(marks.begin(), marks.end(), [&](const WarpPt& q) { return !q.hit && &q != &marks.front() && &q != &marks.back(); });
        w = with(without(without(without(w, "gr"), "qg"), "qa"), "pts", warpPtsValue(marks));
        v = was && !mine ? without(v, "warp") : with(v, "warp", w);
      }
      v = warpSwitched(v0, v, tempo);
    }
    ++n;
    if (fm::equal(v, v0)) continue;
    put.push_back({slot ? slotPath(st, ss) : fm::Path{Seg::key(fm::key("tracks")), Seg::idx((uint32_t)ti), Seg::key(fm::key("clips")), Seg::idx((uint32_t)ci)}, v});
  }
  if (put.empty()) return n;
  fm::Tx t = tx(label, live);
  for (auto& [p, v] : put) t.set(p, v);
  return done(t, live) ? n : 0;
}

std::vector<Groove> Song::ownGrooves() const {
  std::vector<Groove> r;
  const Value L = value().get("grooves");
  for (size_t i = 0; i < L.size(); ++i) r.push_back(Groove::from(L.at(i)));  // one that cannot be read keeps its place, empty
  return r;
}

}  // namespace fn::song
