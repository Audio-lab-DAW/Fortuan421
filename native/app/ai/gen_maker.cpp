// Fortuan Native: what the Generate window makes (gen_maker.h).
#include "ai/gen_maker.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "../engine/jobs/aj_pitch.h"

namespace fn::ai::gen {

namespace {
struct Rand {  // the old app's generator, so a seed gives the notes it gave there
  uint32_t a;
  explicit Rand(uint32_t seed) : a(seed ? seed : 1) {}
  double operator()() {
    a += 0x6D2B79F5u;
    uint32_t t = (a ^ a >> 15) * (1 | a);
    t = (t + (t ^ t >> 7) * (61 | t)) ^ t;
    return (t ^ t >> 14) / 4294967296.0;
  }
};
constexpr double kShort = 1 / 64.0;
int pc(int p) { return ((p % 12) + 12) % 12; }
int nearPitch(int cls, int ref) { const int p = ref + pc(cls - ref); return p - ref > 5 ? p - 12 : p; }
bool in(const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); }
std::vector<int> tones(const LaneChord& c) { std::vector<int> v; for (int i : pr::chordQ(c.q).iv) v.push_back(pc(c.r + i)); return v; }
const Genre& genreOf(const State& s) { const Genre* g = genre(s.genre); return g ? *g : genres()[0]; }

// the chord at a clip beat: the song's lane, else the genre's progression, one chord a bar from the clip's start
LaneChord chordAt(const State& s, const Target& t, double b) {
  if (const LaneChord* c = pr::chordAt(t.lane, t.start + b - t.off)) return *c;
  const auto& p = genreOf(s).prog;
  const auto& x = p[(size_t)std::max(0.0, std::floor((b - t.off) / 4 + 1e-9)) % p.size()];
  LaneChord c;
  c.r = (t.key.tonic() + x.first) % 12;
  c.q = x.second;
  return c;
}

// notes of one pitch never overlap
std::vector<GNote> tidy(std::vector<GNote> n) {
  std::sort(n.begin(), n.end(), [](auto& x, auto& y) { return x.s < y.s || (x.s == y.s && x.p < y.p); });
  std::array<int, 128> last;
  last.fill(-1);
  for (size_t i = 0; i < n.size(); ++i) {
    n[i].p = std::clamp(n[i].p, 0, 127);
    int& q = last[(size_t)n[i].p];
    if (q >= 0 && n[(size_t)q].s + n[(size_t)q].l > n[i].s) n[(size_t)q].l = std::max(kShort, n[i].s - n[(size_t)q].s);
    q = (int)i;
  }
  for (auto& x : n) {
    x.s = std::round(x.s * 1e5) / 1e5;
    x.l = std::round(x.l * 1e5) / 1e5;
    x.v = std::round(std::clamp(x.v, .05, 1.0) * 1e3) / 1e3;
  }
  return n;
}

std::vector<GNote> hits(const State& st, const Target& t, const Eu& P, bool bass, Rand R) {
  std::vector<GNote> out;
  const double d = P.res, len = t.len;
  if (!(d > 0) || P.steps < 1) return out;
  const auto pat = pattern(P);
  std::vector<int> at;
  for (int j = 0; j * d < len - 1e-9; ++j) if (pat[(size_t)(j % P.steps)]) at.push_back(j);
  const int first = int(std::find(pat.begin(), pat.end(), true) - pat.begin());
  const double hm = P.hum / 100.0, acc = P.acc / 100.0;
  auto when = [&](int j) { return j * d + (j % 2 == 1 && P.swing > 50 ? d * (2 * P.swing / 100.0 - 1) : 0); };
  int bi = 0;
  for (size_t n = 0; n < at.size(); ++n) {
    if (R() * 100 >= P.prob) continue;
    const int j = at[n], i = j % P.steps;
    double s = when(j);
    double v = P.vel == "beat" ? (std::fabs(std::fmod(j * d, 1)) < 1e-6 ? 1 : 1 - acc)
             : P.vel == "ramp" ? 1 - acc + acc * (i + 1) / P.steps
             : P.vel == "rand" ? 1 - acc * R()
             : P.vel == "flat" ? 1 - acc / 2
                               : (i == first ? 1 : std::max(.2, 1 - acc));
    if (hm > 0) { s += (R() * 2 - 1) * .03 * hm; v += (R() * 2 - 1) * .2 * hm; }
    s = std::clamp(s, 0.0, std::max(0.0, len - kShort));
    const double next = n + 1 < at.size() ? std::min(len, when(at[n + 1])) : len;
    const double l = std::max(kShort, std::min(P.tie ? next - s : d * P.len, len - s));
    int p = P.pitch;
    if (bass) {
      if (P.fol) p = nearPitch(chordAt(st, t, t.off + s).r, P.pitch);
      if (P.bmove == "oct" && bi % 2) p += 12;
      else if (P.bmove == "fifth" && bi % 4 == 2) p += 7;
      ++bi;
    }
    if (!bass && P.rat && R() * 100 < P.rat) {
      const int k = d <= .125 ? 2 : R() < .5 ? 2 : 3;
      for (int r = 0; r < k; ++r) if (s + r * d / k < len - 1e-9) out.push_back({t.off + s + r * d / k, std::min(d / k * .8, len - s - r * d / k), p, v * (1 - r * .12)});
      continue;
    }
    out.push_back({t.off + s, l, p, v});
  }
  return out;
}

const char* rhythm(const std::string& role) {  // one bar of sixteenths: x usually a note, o sometimes, . rarely
  return role == "pluck" ? "..x.o.x..x.o.x.o" : role == "arp" ? "xoxoxoxoxoxoxoxo" : role == "bassl" ? "x..o..x...o.x..o" : role == "hook" ? "x.o.x...o.x.x..." : "x..o..x.o.x...o.";
}

std::vector<GNote> melody(const State& st, const Target& t, const Me& P) {
  Rand R(P.seed);
  std::vector<int> pool;
  for (int p = P.lo; p <= P.hi; ++p) if (pr::inScale(p, P.key.root, P.key.mask())) pool.push_back(p);
  std::vector<GNote> out;
  if (pool.empty() || !(P.res > 0)) return out;
  const int top = (int)pool.size() - 1;
  const double d = P.res, len = t.len, a = t.off;
  if (P.form == "free") {
    int ix = (int)pool.size() / 2;
    for (double b = 0; b < len - 1e-9; b += d) {
      if (R() * 100 >= P.dens) continue;
      ix = std::clamp(ix + (int)std::lround((R() * 2 - 1) * P.leap), 0, top);
      const double v = std::fabs(std::fmod(b, 1)) < 1e-6 ? .9 : .55 + R() * .3;
      const int gap = R() < .2 ? 2 : 1;
      out.push_back({a + b, std::min(d * P.len * gap, len - b), pool[(size_t)ix], v});
    }
    return tidy(out);
  }
  const int spb = std::max(1, (int)std::lround(4 / d));
  const char* T = rhythm(P.role);
  struct Bar { std::vector<bool> on; std::vector<int> move; };
  auto bar = [&] {
    Bar b;
    bool any = false;
    for (int k = 0; k < spb; ++k) {
      const char c = T[(k * 16 / spb) % 16];
      const bool x = R() * 100 < (c == 'x' ? P.dens + 25 : c == 'o' ? P.dens * .5 : P.dens * .15);
      b.on.push_back(x);
      any |= x;
      b.move.push_back((int)std::lround((R() * 2 - 1) * P.leap));
    }
    if (!any) b.on[0] = true;
    return b;
  };
  const Bar A = bar(), B = bar();
  const int bars = std::max(1, (int)std::ceil(len / 4 - 1e-9));
  const std::string F = P.form + "AAAA";
  auto closest = [&](const std::function<bool(int)>& want, int from) {
    int b = -1;
    for (int k = 0; k <= top; ++k) if (want(pc(pool[(size_t)k])) && (b < 0 || std::abs(k - from) < std::abs(b - from))) b = k;
    return b < 0 ? from : b;
  };
  std::vector<char> last;  // the phrase's last note: it may ring
  int ix = (int)pool.size() / 2;
  for (int br = 0; br < bars; ++br) {
    const Bar& m = F[(size_t)(br % 4)] == 'B' ? B : A;
    const bool end = P.role != "arp" && (br % 4 == 3 || br == bars - 1);
    for (int k = 0; k < spb; ++k) {
      const double s = br * 4 + k * d;
      if (s >= len - 1e-9) break;
      const LaneChord ch = chordAt(st, t, a + s);
      const auto ct = tones(ch);
      const bool strong = std::fabs(std::fmod(k * d, 1)) < 1e-6;
      if (end && k == spb * 3 / 4) {
        const int home = br == bars - 1 && in(ct, P.key.root % 12) ? P.key.root % 12 : ch.r;
        ix = closest([&](int c) { return c == home; }, ix);
        out.push_back({a + s, 4 - k * d, pool[(size_t)ix], .85});
        last.push_back(1);
        break;
      }
      if (!m.on[(size_t)k]) continue;
      if (P.role == "arp") {
        std::vector<int> c;
        for (int p : pool) if (in(ct, pc(p))) c.push_back(p);
        if (c.empty()) continue;
        const size_t from = std::min(c.size() - 1, c.size() / 3), n = std::min<size_t>(4, c.size() - from);
        out.push_back({a + s, 0, c[from + (size_t)k % n], strong ? .9 : .6});
        last.push_back(0);
        continue;
      }
      int i = std::clamp(ix + m.move[(size_t)k] + (P.form == "AAAA" && br % 2 && k == spb / 2 ? 1 : 0), 0, top);
      if (P.role == "bassl" && k == 0) i = closest([&](int c) { return c == ch.r; }, i);
      else if (P.fol && strong) i = closest([&](int c) { return in(ct, c); }, i);
      ix = i;
      out.push_back({a + s, 0, pool[(size_t)i], strong ? .92 : .6 + R() * .25});
      last.push_back(0);
    }
  }
  const double sw = P.swing > 50 ? d * (2 * P.swing / 100.0 - 1) : 0;
  for (size_t i = 0; i < out.size(); ++i) {
    const double room = (i + 1 < out.size() ? out[i + 1].s : a + len) - out[i].s;
    out[i].l = std::max(kShort, std::min(last[i] ? std::max(d * P.len, out[i].l) : d * P.len, room));
  }
  if (sw > 0) for (auto& n : out) if (std::lround((n.s - a) / d) % 2 == 1) { n.s += sw; n.l = std::max(kShort, n.l - sw); }
  return tidy(out);
}

// small random shifts in timing and loudness, inside the clip
std::vector<GNote> loosen(std::vector<GNote> n, const Target& t, int hum, uint32_t seed) {
  if (hum <= 0) return n;
  Rand R(seed * 31 + 7);
  const double k = hum / 100.0, end = t.off + t.len;
  for (auto& x : n) {
    x.s = std::clamp(x.s + (R() * 2 - 1) * .03 * k, t.off, std::max(t.off, end - kShort));
    x.l = std::max(kShort, std::min(x.l, end - x.s));
    x.v = std::clamp(x.v + (R() * 2 - 1) * .2 * k, .05, 1.0);
  }
  return tidy(std::move(n));
}

struct Coloured { std::vector<int> iv; std::string q; };
Coloured colour(const LaneChord& c, const std::string& ext, const Key& k) {
  const auto base = pr::chordQ(c.q).iv;
  if (base.size() < 3) return {base, c.q};
  const bool minor = base[1] == 3, dim = base[2] == 6;
  std::vector<int> iv(base.begin(), base.begin() + 3);
  std::string q = c.q;
  if (ext == "7" || ext == "9") {
    if (base.size() > 3) iv = base;
    else {
      const bool dom = !minor && !dim && !pr::inScale(c.r + 11, k.tonic(), 0x5AD);  // the seventh of the key itself
      iv.push_back(dim ? 9 : minor ? 10 : dom ? 10 : 11);
      q = dim ? "dim7" : minor ? "min7" : dom ? "dom7" : "maj7";
    }
    if (ext == "9" && !dim && iv.back() < 13) iv.push_back(14);
  } else if (ext == "sus2" && !dim) { iv = {0, 2, 7}; q = "sus2"; }
  else if (ext == "sus4" && !dim) { iv = {0, 5, 7}; q = "sus4"; }
  else if (base.size() > 3) q = dim ? "dim" : minor ? "min" : "maj";
  return {iv, q};
}

std::vector<int> voice(int r, const std::vector<int>& iv, const std::string& how, int centre, const std::vector<int>& prev) {
  const int root = nearPitch(r, centre - 5);
  std::vector<int> ps;
  for (int i : iv) ps.push_back(root + i);
  if (how == "spread" && iv.size() > 2) {
    ps = {root - 12, root + iv[2], root + iv[1] + 12};
    for (size_t i = 3; i < iv.size(); ++i) ps.push_back(root + iv[i] + 12);
  } else if (how == "lead" || how == "drop2") {
    const auto close = ps;
    double best = 1e18;
    for (size_t inv = 0; inv < iv.size(); ++inv)
      for (int sh : {-12, 0, 12}) {
        auto v = close;
        for (size_t k = 0; k < v.size(); ++k) v[k] += (k < inv ? 12 : 0) + sh;
        std::sort(v.begin(), v.end());
        double mid = 0;
        for (int p : v) mid += p;
        double cost = std::fabs(mid / (double)v.size() - centre) * (prev.empty() ? 1 : .35);
        for (size_t k = 0; k < std::min(v.size(), prev.size()); ++k) cost += std::abs(v[k] - prev[k]);
        if (cost < best) { best = cost; ps = v; }
      }
    if (how == "drop2" && ps.size() > 2) ps[ps.size() - 2] -= 12;
  }
  ps.erase(std::remove_if(ps.begin(), ps.end(), [](int p) { return p < 0 || p > 127; }), ps.end());
  std::sort(ps.begin(), ps.end());
  return ps;
}

std::vector<GNote> chordNotes(const State& st, const Target& t, const Ch& C, const std::vector<LaneChord>& list) {
  std::vector<GNote> out;
  const double nl = C.len * .25, clipEnd = t.off + t.len;
  std::vector<int> prev;
  for (size_t ci = 0; ci < list.size(); ++ci) {
    const LaneChord& h = list[ci];
    const double hs = t.off + h.b - t.start, he = hs + h.l;
    const auto ps = voice(h.r, colour(h, C.ext, t.key).iv, C.voi, C.oct, prev);
    prev = C.voi == "lead" ? ps : std::vector<int>();
    if (ps.empty()) continue;
    auto add = [&](double s, double l, double v, int strum) {
      if (s >= he - 1e-9) return;
      for (size_t k = 0; k < ps.size(); ++k) {
        const double o = strum ? (double)(strum > 0 ? k : ps.size() - 1 - k) * .03 : 0;
        out.push_back({s + o, std::max(kShort, std::min(l, he - s) - o), ps[k], v});
      }
    };
    if (C.rh == "whole") add(hs, h.l - .02, .78, 0);
    else if (C.rh == "push") {
      const double early = ci ? .5 : 0;
      for (int p : ps) out.push_back({hs - early, h.l + early - (ci + 1 < list.size() ? .5 : 0) - .02, p, .8});
    } else if (C.rh == "stab") {
      for (double b = 0; b < h.l - 1e-9; b += 4) for (double x : {.5, 1.5, 2.5, 3.5}) add(hs + b + x, nl, .88, 0);
    } else if (C.rh == "strum") {
      static const struct { double x; int dir; double v; } S[] = {{0, 1, .86}, {1.5, -1, .66}, {2, 1, .8}, {3, -1, .66}};
      for (double b = 0; b < h.l - 1e-9; b += 4) for (auto& s : S) add(hs + b + s.x, std::max(nl, .4), s.v, s.dir);
    } else if (C.rh == "arp") {
      auto seq = ps;
      for (int p : ps) if (p + 12 <= 127) seq.push_back(p + 12);
      for (int k = 0; k * .25 < h.l - 1e-9; ++k) out.push_back({hs + k * .25, std::max(kShort, std::min(nl, h.l - k * .25)), seq[(size_t)k % seq.size()], k % 4 ? .62 : .86});
    } else if (C.rh == "euclid") {
      const Eu& E = st.eu;
      const auto pat = pattern(E);
      for (int j = (int)std::ceil((hs - t.off) / E.res - 1e-9); t.off + j * E.res < he - 1e-9; ++j)
        if (pat[(size_t)(j % E.steps)]) add(t.off + j * E.res, E.res * std::max(.25, E.len), .85, 0);
    }
  }
  for (auto& n : out) n.l = std::max(kShort, std::min(n.l, clipEnd - n.s));
  return tidy(out);
}

// ---- Match
double corr(const std::array<double, 12>& h, const double* P, int r) {
  double mp = 0, mc = 0, a = 0, b = 0, d = 0;
  for (int i = 0; i < 12; ++i) { mp += P[i] / 12; mc += h[(size_t)((i + r) % 12)] / 12; }
  for (int i = 0; i < 12; ++i) { const double u = P[i] - mp, v = h[(size_t)((i + r) % 12)] - mc; a += u * v; b += u * u; d += v * v; }
  return b > 0 && d > 0 ? a / std::sqrt(b * d) : 0;
}
// the best path when every change costs `pen`
std::vector<int> path(const std::vector<std::vector<double>>& sc, double pen) {
  if (sc.empty()) return {};
  const size_t N = sc[0].size();
  std::vector<double> prev = sc[0];
  std::vector<std::vector<int>> back;
  auto top = [](const std::vector<double>& v) { return int(std::max_element(v.begin(), v.end()) - v.begin()); };
  for (size_t t = 1; t < sc.size(); ++t) {
    const int bi = top(prev);
    std::vector<double> cur(N);
    std::vector<int> bt(N);
    for (size_t j = 0; j < N; ++j) {
      const double mv = prev[(size_t)bi] - pen;
      const bool stay = prev[j] >= mv;
      cur[j] = (stay ? prev[j] : mv) + sc[t][j];
      bt[j] = stay ? (int)j : bi;
    }
    back.push_back(std::move(bt));
    prev = std::move(cur);
  }
  std::vector<int> out(sc.size());
  out.back() = top(prev);
  for (size_t t = back.size(); t-- > 0;) out[t] = back[t][(size_t)out[t + 1]];
  return out;
}
const BarKey& keyAt(const Found& f, double songBeat) {
  return f.keys[(size_t)std::clamp((int)std::floor((songBeat - f.b0) / 4), 0, (int)f.keys.size() - 1)];
}
int tonicOf(const BarKey& k) { return k.minor ? k.r : (k.r + 9) % 12; }

std::vector<GNote> matched(const State& s, const Target& t0, const Heard& h) {
  const Found f = find(h, s.ma.bars, s.ma.q7);
  if (f.keys.empty()) return {};
  Target t = t0;
  t.lane = laneWith(t0.lane, t0.start, t0.start + t0.len, f.chords);
  const Genre& G = genreOf(s);
  const std::string& m = s.ma.make;
  if (m == "pad" || m == "keys" || m == "stab") {
    State x = s;
    x.ch.prog = "track";
    const int D = s.ma.dens;
    x.ch.rh = D < 0 ? (m == "pad" ? "whole" : m == "keys" ? "push" : "stab") : D < 35 ? (m == "keys" ? "push" : "whole") : D < 55 ? "strum" : D < 75 ? "stab" : "arp";
    static const char* V[] = {"lead", "drop2", "spread"};
    x.ch.voi = s.ma.seed > 1 ? V[s.ma.seed % 3] : m == "pad" ? "spread" : "lead";  // another take: the chords laid out another way
    x.ch.ext = s.ma.q7 || m == "pad" ? "7" : "tri";
    x.ch.oct = m == "stab" ? 64 : 60;
    x.ch.len = 2;
    t.key.root = tonicOf(f.keys[0]);
    t.key.scale = 2;
    return chordNotes(x, t, x.ch, chordsOf(x, t));
  }
  if (m == "bass") {
    State x = s;
    x.role = "sub";
    preset(x, t.key);
    x.eu.seed = s.ma.seed;
    if (s.ma.dens >= 0) setBusy(x, s.ma.dens / 100.0);
    if (s.ma.seed > 1) x.eu.rot = (int)(s.ma.seed % 4) % std::max(1, x.eu.steps);
    x.eu.pitch = nearPitch(tonicOf(f.keys[0]), 40);
    return tidy(hits(x, t, x.eu, true, Rand(s.ma.seed)));
  }
  // a counter melody: away from the source's register, only where the source rests, on the notes of the key of that bar
  const int mid = h.mid < 0 ? 64 : h.mid;
  Me M;
  M.form = "ABAB"; M.role = "lead"; M.seed = s.ma.seed; M.dens = s.ma.dens < 0 ? 55 : 10 + s.ma.dens * 9 / 10; M.leap = 2; M.len = .9; M.swing = G.swing;
  M.lo = mid < 67 ? mid + 5 : mid - 19;
  M.hi = mid < 67 ? mid + 19 : mid - 5;
  if (M.lo < 36) { M.lo = 36; M.hi = 50; }
  if (M.hi > 96) { M.hi = 96; M.lo = 82; }
  M.key.root = f.keys[0].r;
  M.key.scale = f.keys[0].minor ? 2 : 1;
  auto busy = [&](double b) { const auto i = h.beats.find((int)std::floor(b)); return i != h.beats.end() && (h.audio ? i->second.v > .35 : i->second.e > 0); };
  std::vector<GNote> out;
  for (GNote n : melody(s, t, M)) {
    const double b = t.start + n.s - t.off;
    if (busy(b) || busy(b + std::min(n.l, .5))) continue;
    n.l = std::min(n.l, [&] { double e = std::floor(b) + 1; while (e < b + n.l && !busy(e)) e += 1; return e - b; }());  // it stops when the source comes back
    n.p = pr::snapToScale(n.p, tonicOf(keyAt(f, b)), 0x5AD);
    out.push_back(n);
  }
  return tidy(out);
}
}  // namespace

std::vector<bool> pattern(const Eu& e) {
  if (!e.hand) return euclid(e.steps, e.hits, e.rot);
  std::vector<bool> v((size_t)std::max(0, e.steps));
  for (size_t i = 0; i < v.size() && i < 32; ++i) v[i] = e.own >> i & 1;
  return v;
}
namespace {
void byHand(Eu& e, const std::vector<bool>& v) {
  e.own = 0;
  e.hits = 0;
  for (size_t i = 0; i < v.size() && i < 32; ++i) if (v[i]) { e.own |= 1u << i; ++e.hits; }
  e.hand = true;
}
}  // namespace
void setStep(Eu& e, int i, bool on) {
  auto v = pattern(e);
  if (i < 0 || i >= (int)v.size()) return;
  v[(size_t)i] = on;
  byHand(e, v);
}
void setSteps(Eu& e, int n) {
  n = std::clamp(n, 2, 32);
  auto v = pattern(e);
  e.steps = n;
  e.rot = std::min(e.rot, n - 1);
  if (e.hand) { v.resize((size_t)n, false); byHand(e, v); }
  else e.hits = std::min(e.hits, n);
}
void setTurn(Eu& e, int rot) {
  if (e.hand && e.steps > 0) {
    const auto v = pattern(e);
    auto w = v;
    for (int i = 0; i < e.steps; ++i) w[(size_t)(((i + rot - e.rot) % e.steps + e.steps) % e.steps)] = v[(size_t)i];
    byHand(e, w);
  }
  e.rot = rot;
}
void setHits(Eu& e, int n) {
  n = std::clamp(n, 0, e.steps);
  if (e.hand && n == e.hits) return;
  e.hand = false;
  e.hits = n;
}

unsigned Key::mask() const { return pr::scales()[scale > 0 && scale < (int)pr::scales().size() ? (size_t)scale : 2].mask; }
bool Key::minor() const { return (mask() >> 3 & 1) && !(mask() >> 4 & 1); }

const std::vector<Role>& roles() {
  static const std::vector<Role> R = {{"kit", "Full kit", Euclid}, {"kick", "Kick", Euclid}, {"snare", "Snare / clap", Euclid}, {"hats", "Closed hats", Euclid},
      {"ohat", "Open hat", Euclid}, {"perc", "Percussion", Euclid}, {"sub", "Sub bass", Euclid}, {"b808", "808", Euclid}, {"offb", "Off-beat bass", Euclid},
      {"lead", "Lead synth", Melody}, {"pluck", "Pluck", Melody}, {"arp", "Arp", Melody}, {"bassl", "Bass line", Melody}, {"hook", "Vocal-style hook", Melody},
      {"pad", "Pad", Chords}, {"keys", "Keys / piano", Chords}, {"stabs", "Stabs and chops", Chords}, {"strum", "Guitar strum", Chords}, {"arpch", "Arpeggiated chords", Chords}};
  return R;
}
const char* const kLayers[5] = {"kick", "snare", "hats", "ohat", "perc"};
const char* layerName(int i) { static const char* N[] = {"Kick", "Snare", "Hats", "Open hat", "Perc"}; return N[i]; }

const std::vector<Classic>& classics() {
  static const std::vector<Classic> C = {
      {"pop", "Pop: I V vi IV", {{3, "maj"}, {10, "maj"}, {0, "min"}, {8, "maj"}}}, {"sad", "Sad: vi IV I V", {{0, "min"}, {8, "maj"}, {3, "maj"}, {10, "maj"}}},
      {"fif", "50s: I vi IV V", {{3, "maj"}, {0, "min"}, {8, "maj"}, {10, "maj"}}}, {"epic", "Epic: i VI VII i", {{0, "min"}, {8, "maj"}, {10, "maj"}, {0, "min"}}},
      {"and", "Andalusian: i VII VI V", {{0, "min"}, {10, "maj"}, {8, "maj"}, {7, "maj"}}}, {"jazz", "Jazz: ii V I I", {{5, "min7"}, {10, "dom7"}, {3, "maj7"}, {3, "maj7"}}},
      {"soul", "Neo-soul: ii V I vi", {{5, "min7"}, {10, "dom7"}, {3, "maj7"}, {0, "min7"}}}, {"dor", "Dorian: i IV", {{0, "min7"}, {5, "dom7"}}},
      {"dark", "Dark: i iv i V", {{0, "min"}, {5, "min"}, {0, "min"}, {7, "maj"}}}};
  return C;
}

namespace {
Eu fromRole(const EuRole& r, int swing, uint32_t seed, int pitch) {
  Eu e;
  e.steps = r.steps; e.hits = r.hits; e.rot = r.rot; e.res = r.step; e.len = r.len; e.vel = r.vel; e.prob = r.chance; e.rat = r.rolls; e.tie = r.hold;
  e.swing = swing; e.hum = 10; e.seed = seed; e.pitch = pitch;
  return e;
}
const EuRole& layerRole(const Genre& g, int i) { return i == 0 ? g.kick : i == 1 ? g.snare : i == 2 ? g.hats : i == 3 ? g.ohat : g.perc; }
int layerPitch(const Genre& g, int i) { static const int P[] = {36, 38, 42, 46, 37}; return i == 4 && g.cowbell ? 56 : P[i]; }
}  // namespace

void preset(State& s, const Key& k) {
  s.mine.clear();
  const Genre& G = genreOf(s);
  const Role* r = nullptr;
  for (auto& x : roles()) if (s.role == x.id) r = &x;
  if (!r) return;
  s.tab = r->tab;
  if (r->tab == Melody) {
    Me& M = s.me;
    M.role = s.role; M.swing = G.swing; M.res = .25; M.fol = true; M.key = k;
    if (k.scale <= 0) M.key.scale = 2;
    if (s.role == "pluck") { M.lo = 60; M.hi = 76; M.dens = 60; M.leap = 2; M.len = .5; M.form = "ABAB"; }
    else if (s.role == "arp") { M.lo = 57; M.hi = 79; M.dens = 100; M.leap = 2; M.len = .8; M.form = "AAAA"; }
    else if (s.role == "bassl") { M.lo = 33; M.hi = 52; M.dens = 55; M.leap = 2; M.len = .9; M.form = "AAAA"; }
    else if (s.role == "hook") { M.lo = 64; M.hi = 79; M.dens = 45; M.leap = 2; M.len = 1.6; M.form = "AABA"; }
    else { M.lo = 60; M.hi = 79; M.dens = 55; M.leap = 3; M.len = .9; M.form = "AABA"; }
    return;
  }
  if (r->tab == Chords) {
    Ch& C = s.ch;
    C.bars = 1; C.len = 2; C.oct = 60; C.ext = "7"; C.voi = "lead";
    if (s.role == "pad") { C.voi = "spread"; C.rh = "whole"; }
    else if (s.role == "keys") C.rh = "push";
    else if (s.role == "stabs") { C.rh = "stab"; C.ext = "tri"; C.oct = 64; }
    else if (s.role == "strum") { C.voi = "drop2"; C.rh = "strum"; C.ext = "tri"; C.oct = 57; }
    else { C.rh = "arp"; C.len = 3; }
    for (const char* g : {"Lo-fi hip-hop", "R&B / neo-soul", "UK garage", "Amapiano"}) if (G.name == g && C.ext == "7") C.ext = "9";
    if (C.prog != "track" && C.prog != "set") C.prog = "g0";
    return;
  }
  const uint32_t seed = s.eu.seed;
  if (s.isKit()) {
    for (int i = 0; i < 5; ++i) {
      const bool on = s.kit[(size_t)i].on;  // a drum that is off stays off in another genre
      s.kit[(size_t)i] = fromRole(layerRole(G, i), G.swing, seed * 7 + (uint32_t)i, layerPitch(G, i));
      s.kit[(size_t)i].on = on;
    }
    s.kit[0].hum = 4;
    return;
  }
  for (int i = 0; i < 5; ++i) if (s.role == kLayers[i]) { s.eu = fromRole(layerRole(G, i), G.swing, seed, layerPitch(G, i)); return; }
  EuRole b = G.bass;
  if (s.role == "b808") { b = EuRole(); b.steps = 8; b.hits = 3; b.step = .5; b.len = 4; b.hold = true; }
  if (s.role == "offb") { b = EuRole(); b.steps = 16; b.hits = 4; b.rot = 2; b.len = .9; }
  s.eu = fromRole(b, G.swing, seed, nearPitch(k.tonic(), s.role == "b808" ? 36 : 40));
  s.eu.fol = true;
  s.eu.hum = 0;
  s.eu.bmove = s.role == "offb" || (s.role == "sub" && G.octaves) ? "oct" : "root";
}

State fresh(const Key& k) { State s; preset(s, k); return s; }

void vary(State& s, uint32_t seed) {
  if (s.tab == Melody) { s.me.seed = seed; return; }
  if (s.tab == Match) { s.ma.seed = seed; return; }
  if (s.tab == Chords) {  // the next progression; the song's own chords: the next voicing
    Ch& C = s.ch;
    if (C.prog == "track" || C.prog == "set") { C.voi = C.voi == "lead" ? "drop2" : C.voi == "drop2" ? "spread" : "lead"; return; }
    std::vector<std::string> all = {"g0", "g1"};
    for (auto& c : classics()) all.push_back(std::string("c:") + c.id);
    const auto i = std::find(all.begin(), all.end(), C.prog);
    C.prog = i == all.end() || i + 1 == all.end() ? all[0] : *(i + 1);
    return;
  }
  // Euclid is even by nature, so another take also turns the softer layers and changes how many hits they have
  Rand R(seed);
  auto turn = [&](Eu& e, bool free) {
    e.seed = seed;
    if (!free) return;
    e.hand = false;
    e.hits = std::clamp(e.hits + (int)std::lround((R() * 2 - 1) * 2), 1, e.steps);
    e.rot = (int)(R() * e.steps) % e.steps;
  };
  if (!s.isKit()) { turn(s.eu, s.role != "kick" && s.role != "snare"); return; }
  int free = 0;
  for (int i = 2; i < 5; ++i) free += s.kit[(size_t)i].on;
  for (int i = 0; i < 5; ++i) {  // kick and snare hold the beat, the hats move a little, the percussion is new; what was set by hand stays
    Eu& e = s.kit[(size_t)i];
    if (!e.hand) {
      if (i == 4 || !free) turn(e, true);
      else if (i >= 2) e.hits = std::clamp(e.hits + (int)std::lround((R() * 2 - 1) * (i == 2 ? 2 : 1)), 1, e.steps);
    }
    e.seed = seed * 7 + (uint32_t)i;
  }
}

// ---------------------------------------------------------------- kinds, busy and loose
Kind kindOf(const State& s) { return s.tab == Melody ? Tune : s.tab == Chords ? Harmony : s.tab == Match ? Follow : s.tab == Change ? Edit : s.isBass() ? Bass : Drums; }

void copyKind(State& to, const State& from) {
  to.tab = from.tab;
  to.genre = from.genre;
  to.role = from.role;
  to.mine = from.mine;
  switch (kindOf(from)) {
    case Drums: to.kit = from.kit; if (!from.isKit()) to.eu = from.eu; break;
    case Bass: to.eu = from.eu; break;
    case Tune: to.me = from.me; break;
    case Harmony: to.ch = from.ch; break;
    case Follow: to.ma = from.ma; break;
    default: break;
  }
}

namespace {
// the hits a layer has in its genre, on as many steps as it has now
double usual(const State& s, int i) {
  const EuRole& r = layerRole(genreOf(s), i);
  return r.steps > 0 ? (double)r.hits * s.kit[(size_t)i].steps / r.steps : 0;
}
// the layers busy moves: hats and percussion; kick and snare when they are all there is
std::vector<int> movers(const State& s) {
  std::vector<int> a, b;
  for (int i = 0; i < 5; ++i) if (s.kit[(size_t)i].on && !s.kit[(size_t)i].hand && usual(s, i) > 0) (i < 2 ? a : b).push_back(i);
  return b.empty() ? a : b;
}
int bassRoom(const Eu& e) { return std::max(1, e.steps - 3); }
}  // namespace

double busy(const State& s) {
  double x = .5;
  switch (kindOf(s)) {
    case Drums: {
      double is = 0, was = 0;
      for (int i : movers(s)) { is += s.kit[(size_t)i].hits; was += usual(s, i); }
      if (was > 0) x = (is / was - .35) / 1.3;
      break;
    }
    case Bass: x = (s.eu.hits - 1.0) / bassRoom(s.eu); break;
    case Tune: x = (s.me.dens - 10) / 90.0; break;
    case Harmony: x = s.ch.rh == "whole" ? .15 : s.ch.rh == "push" ? .28 : s.ch.rh == "strum" ? .45 : s.ch.rh == "stab" ? .65 : s.ch.rh == "arp" ? .88 : .5; break;
    case Follow: x = s.ma.dens >= 0 ? s.ma.dens / 100.0 : s.ma.make == "pad" ? .15 : s.ma.make == "keys" ? .28 : s.ma.make == "stab" ? .65 : .5; break;
    default: break;
  }
  return std::clamp(x, 0.0, 1.0);
}

void setBusy(State& s, double x) {
  x = std::clamp(x, 0.0, 1.0);
  switch (kindOf(s)) {
    case Drums:
      for (int i : movers(s)) {
        Eu& e = s.kit[(size_t)i];
        e.hits = std::clamp((int)std::lround(usual(s, i) * (.35 + x * 1.3)), 1, e.steps);
      }
      break;
    case Bass: setHits(s.eu, 1 + (int)std::lround(x * bassRoom(s.eu))); break;
    case Tune: s.me.dens = (int)std::lround(10 + x * 90); break;
    case Harmony: s.ch.rh = x < .35 ? (s.ch.rh == "push" ? "push" : "whole") : x < .55 ? "strum" : x < .75 ? "stab" : "arp"; break;
    case Follow: s.ma.dens = (int)std::lround(x * 100); break;
    default: break;
  }
}

double loose(const State& s) {
  switch (kindOf(s)) {
    case Drums: return s.kit[1].hum / 100.0;
    case Bass: return s.eu.hum / 100.0;
    case Tune: return s.me.hum / 100.0;
    case Harmony: return s.ch.hum / 100.0;
    case Follow: return s.ma.hum / 100.0;
    default: return 0;
  }
}

void setLoose(State& s, double y) {
  const int h = (int)std::lround(std::clamp(y, 0.0, 1.0) * 100);
  switch (kindOf(s)) {
    case Drums: for (int i = 0; i < 5; ++i) s.kit[(size_t)i].hum = i ? h : (int)std::lround(h * .4); break;  // the kick stays closer to the grid
    case Bass: s.eu.hum = h; break;
    case Tune: s.me.hum = h; break;
    case Harmony: s.ch.hum = h; break;
    case Follow: s.ma.hum = h; break;
    default: break;
  }
}

std::vector<LaneChord> laneWith(const std::vector<LaneChord>& lane, double a, double b, const std::vector<LaneChord>& put) {
  std::vector<LaneChord> out;
  for (LaneChord c : lane) {
    const double e = c.b + c.l;
    if (e <= a + 1e-6 || c.b >= b - 1e-6) { out.push_back(c); continue; }
    if (c.b < a - 1e-6) { LaneChord x = c; x.l = a - c.b; out.push_back(x); }  // what sticks out stays
    if (e > b + 1e-6) { LaneChord x = c; x.b = b; x.l = e - b; out.push_back(x); }
  }
  for (LaneChord c : put) {
    const double e = std::min(b, c.b + c.l);
    c.b = std::max(a, c.b);
    c.l = e - c.b;
    if (c.l > 1e-6) out.push_back(c);
  }
  std::sort(out.begin(), out.end(), [](auto& x, auto& y) { return x.b < y.b; });
  return out;
}

std::vector<LaneChord> chordsOf(const State& s, const Target& t) {
  std::vector<LaneChord> out;
  const double end = t.start + t.len;
  if (s.ch.prog == "track") return laneWith({}, t.start, end, t.lane);
  std::vector<LaneChord> seq;
  if (s.ch.prog == "set") seq = t.set;
  else {
    const Genre& G = genreOf(s);
    const auto* p = s.ch.prog == "g1" && !G.alt.empty() ? &G.alt : &G.prog;
    for (auto& c : classics()) if (s.ch.prog == std::string("c:") + c.id) p = &c.prog;
    for (auto& x : *p) { LaneChord c; c.r = (t.key.tonic() + x.first) % 12; c.q = x.second; seq.push_back(c); }
  }
  if (seq.empty()) return out;
  const double L = std::max(.5, s.ch.bars) * 4;
  for (int i = 0; i * L < t.len - 1e-9; ++i) {
    LaneChord c = seq[(size_t)i % seq.size()];
    c.b = t.start + i * L;
    c.l = std::min(L, t.len - i * L);
    out.push_back(c);
  }
  return out;
}

std::vector<LaneChord> laneFor(const State& s, const Target& t, const Heard* h) {
  if (s.tab == Match && s.ma.song && h) return laneWith({}, t.start, t.start + t.len, find(*h, s.ma.bars, s.ma.q7).chords);
  if (s.tab != Chords || !s.ch.song || s.ch.prog == "track") return {};
  auto l = chordsOf(s, t);
  for (auto& c : l) c.q = colour(c, s.ch.ext, t.key).q;
  return l;
}

std::vector<GNote> make(const State& s, const Target& t, const Heard* h) {
  if (s.tab == Melody) return loosen(melody(s, t, s.me), t, s.me.hum, s.me.seed);
  if (s.tab == Chords) return loosen(chordNotes(s, t, s.ch, chordsOf(s, t)), t, s.ch.hum, 5);
  if (s.tab == Match) return h ? loosen(matched(s, t, *h), t, s.ma.hum, s.ma.seed) : std::vector<GNote>();
  if (!s.isKit()) return tidy(hits(s, t, s.eu, s.isBass() || s.eu.fol, Rand(s.eu.seed)));
  std::vector<GNote> out;
  for (auto& L : s.kit) {
    if (!L.on) continue;
    const auto v = hits(s, t, L, false, Rand(L.seed));
    out.insert(out.end(), v.begin(), v.end());
  }
  return tidy(out);
}

// ---------------------------------------------------------------- Match
Heard hearNotes(const std::vector<pr::Note>& notes, double start, double off, double len) {
  Heard h;
  h.a = start;
  h.b = start + len;
  std::vector<int> all;
  for (auto& n : notes) {
    if (n.m) continue;
    const double s0 = std::max(start, start + n.s - off), s1 = std::min(h.b, start + n.s - off + n.l);
    if (s1 <= s0) continue;
    all.push_back(n.p);
    for (double b = std::floor(s0); b < s1 - 1e-9; b += 1) {
      const double ov = std::min(s1, b + 1) - std::max(s0, b);
      Beat& x = h.beats[(int)b];
      x.ch[(size_t)pc(n.p)] += ov * n.v * (std::fabs(std::max(s0, b) - b) < .13 ? 1.5 : 1);
      x.e += ov;
      x.v = 1;
      x.n = 1;
    }
  }
  if (!all.empty()) { std::nth_element(all.begin(), all.begin() + (long)all.size() / 2, all.end()); h.mid = all[all.size() / 2]; }
  return h;
}

Heard hearAudio(const Audio& a, double start, double len, const std::function<double(double)>& beatAt) {
  Heard h;
  h.a = start;
  h.b = start + len;
  h.audio = true;
  if (!a.frames()) return h;
  const std::vector<float> m = mono(a);
  const al::aj::A2m r = al::aj::a2m(m.data(), m.size(), a.sr);
  float top = -1e9f;
  for (float v : r.rms) top = std::max(top, v);
  if (top < -70) return h;  // silence
  std::vector<int> all;
  for (int f = 0; f < r.F; ++f) {
    const double sb = beatAt((f * r.H + r.W / 2.0) / a.sr);
    if (sb >= h.b) break;
    const double b = std::floor(sb + 1e-9);
    Beat& x = h.beats[(int)b];
    ++x.n;
    const float db = r.rms[(size_t)f];
    if (db <= top - 30) continue;
    const double w = sb - b < .25 ? 1.5 : 1, loud = std::pow(10, (db - top) / 20.0);
    x.e += loud;
    x.v += 1;
    const float* sal = &r.sal[(size_t)f * (size_t)r.NB];
    const float sm = *std::max_element(sal, sal + r.NB);
    // only the tops: a strong note also lifts its neighbours a semitone away
    std::array<bool, 12> top12{};
    if (sm > 0)
      for (int q = 0; q < r.NB; ++q) {
        if (sal[q] / sm <= .35 || (q && sal[q - 1] > sal[q]) || (q + 1 < r.NB && sal[q + 1] >= sal[q])) continue;
        x.ch[(size_t)((36 + q) % 12)] += (sal[q] / sm - .35) * w * loud;
        top12[(size_t)((36 + q) % 12)] = true;
      }
    if (r.f0[(size_t)f] > 40 && r.ap[(size_t)f] < .35) {
      const int p = (int)std::lround(69 + 12 * std::log2(r.f0[(size_t)f] / 440.0));
      if (top12[(size_t)pc(p)]) x.ch[(size_t)pc(p)] += 1.5 * loud * w;  // in a chord the one pitch heard can lie between its notes
      all.push_back(p);
    }
  }
  for (auto& [b, x] : h.beats) x.v = x.n ? x.v / x.n : 0;
  if (!all.empty()) { std::nth_element(all.begin(), all.begin() + (long)all.size() / 2, all.end()); h.mid = all[all.size() / 2]; }
  return h;
}

Found find(const Heard& h, double perChord, bool sevenths) {
  static const double MAJ[12] = {6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88},
                      MIN[12] = {6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17};
  Found F;
  double all = 0;
  for (auto& [b, x] : h.beats) all += x.e;
  if (all <= 0 || h.b <= h.a) return F;
  const double b0 = F.b0 = std::floor(h.a / 4) * 4;
  const int nb = std::max(1, (int)std::ceil((h.b - b0) / 4 - 1e-9));
  auto sum = [&](double from, double beats, double& e) {
    std::array<double, 12> c{};
    for (double k = std::floor(from); k < from + beats - 1e-9; k += 1) {
      const auto i = h.beats.find((int)k);
      if (i == h.beats.end()) continue;
      for (size_t j = 0; j < 12; ++j) c[j] += i->second.ch[j];
      e += i->second.e;
    }
    return c;
  };
  double e = 0;
  std::vector<std::array<double, 12>> bar;
  for (int i = 0; i < nb; ++i) bar.push_back(sum(b0 + i * 4, 4, e));
  std::vector<std::vector<double>> ks;  // each bar with the two before and after it
  for (int i = 0; i < nb; ++i) {
    std::array<double, 12> c{};
    for (int k = std::max(0, i - 2); k <= std::min(nb - 1, i + 2); ++k) for (size_t j = 0; j < 12; ++j) c[j] += bar[(size_t)k][j] * (k == i ? 1.5 : 1);
    std::vector<double> s;
    for (int r = 0; r < 12; ++r) { s.push_back(corr(c, MAJ, r)); s.push_back(corr(c, MIN, r)); }
    ks.push_back(std::move(s));
  }
  const auto kp = path(ks, .35);
  for (int i = 0; i < nb; ++i) F.keys.push_back({i, b0 + i * 4, kp[(size_t)i] / 2, (kp[(size_t)i] & 1) == 1});

  struct Kind { int r; const char* q; std::vector<int> iv; std::array<double, 12> v; };
  std::vector<Kind> T;
  for (int r = 0; r < 12; ++r)
    for (const char* q : {"maj", "min", "dom7", "min7", "maj7"}) {
      Kind k{r, q, pr::chordQ(q).iv, {}};
      if (k.iv.size() > 3 && !sevenths) continue;
      for (size_t i = 0; i < k.iv.size(); ++i) k.v[(size_t)((r + k.iv[i]) % 12)] = i == 0 ? 1.3 : i == 1 ? 1.1 : 1;
      T.push_back(std::move(k));
    }
  const double L = std::max(.5, perChord) * 4;
  std::vector<std::vector<double>> sc;
  for (double s = b0; s < h.b - 1e-9; s += L) {
    double eg = 0;
    const auto c = sum(s, L, eg);
    double cc = 0;
    for (double x : c) cc += x * x;
    const BarKey& K = keyAt(F, s);
    std::vector<double> v;
    for (auto& k : T) {
      double dot = 0, kk = 0;
      for (size_t j = 0; j < 12; ++j) { dot += c[j] * k.v[j]; kk += k.v[j] * k.v[j]; }
      bool own = true;
      for (int i : k.iv) own &= pr::inScale(k.r + i, tonicOf(K), 0x5AD);
      const bool minor = k.iv[1] == 3;
      v.push_back((cc > 0 ? dot / std::sqrt(cc * kk) : 0) + (own ? .12 : 0) + (k.r == K.r && minor == K.minor ? .04 : 0) - (k.iv.size() > 3 ? .03 : 0));
    }
    sc.push_back(std::move(v));
  }
  const auto cp = path(sc, .1);
  for (size_t i = 0; i < cp.size(); ++i) {
    LaneChord c;
    c.b = std::max(h.a, b0 + (double)i * L);
    c.l = std::min(h.b, b0 + (double)(i + 1) * L) - c.b;
    c.r = T[(size_t)cp[i]].r;
    c.q = T[(size_t)cp[i]].q;
    if (c.l > 1e-6) F.chords.push_back(c);
  }
  return F;
}

std::string keyText(const Found& f) {
  std::string out;
  for (size_t i = 0; i < f.keys.size();) {
    size_t j = i;
    while (j + 1 < f.keys.size() && f.keys[j + 1].r == f.keys[i].r && f.keys[j + 1].minor == f.keys[i].minor) ++j;
    const int bar = (int)std::lround(f.b0 / 4) + 1;
    MusicKey k;
    k.root = f.keys[i].r;
    k.minor = f.keys[i].minor;
    out += (out.empty() ? "" : " · ") + std::string(i == j ? "Bar " : "Bars ") + std::to_string(bar + (int)i) + (j > i ? "–" + std::to_string(bar + (int)j) : "") + ": " + k.name();
    i = j + 1;
  }
  return out;
}

// ---------------------------------------------------------------- the Change tab
const std::vector<ChangeKind>& changes() {
  static const std::vector<ChangeKind> C = {{"rev", "Reverse", "Play the notes backwards in time"}, {"dbl", "Double time", "Twice as fast"}, {"half", "Half time", "Half as fast"},
      {"left", "Earlier", "One snap step earlier, around the clip"}, {"right", "Later", "One snap step later, around the clip"},
      {"swing", "Swing", "Delay every second sixteenth by the amount beside it"}, {"thin", "Thin out", "Remove every second note"}, {"inv", "Invert", "Mirror the pitches around their middle"},
      {"legato", "Legato", "Each note lasts until the next one"}, {"stac", "Staccato", "Shorter notes"}, {"hum", "Humanize", "Small random shifts in timing and loudness"},
      {"ramp", "Velocity ramp", "From soft to loud"}, {"fit", "Fit to scale", "Move every note to the nearest one of the key"}, {"up", "Octave up", "Twelve semitones higher"}, {"down", "Octave down", "Twelve semitones lower"}};
  return C;
}

int change(std::vector<pr::Note>& ns, const std::vector<int>& which, const std::string& w, double off, double len, double snap, int swing, const Key& k, uint32_t seed) {
  std::vector<int> ix;
  if (!which.empty()) { for (int i : which) if (i >= 0 && i < (int)ns.size()) ix.push_back(i); }
  else for (int i = 0; i < (int)ns.size(); ++i) if (ns[(size_t)i].s >= off - 1e-9 && ns[(size_t)i].s < off + len - 1e-9) ix.push_back(i);
  if (ix.empty()) return 0;
  std::stable_sort(ix.begin(), ix.end(), [&](int a, int b) { return ns[(size_t)a].s < ns[(size_t)b].s; });
  const double end = off + len, st = snap > 0 ? snap : 1 / 16.0;
  double lo = 1e18, hi = 0, hs = 0;
  int pl = 127, ph = 0;
  for (int i : ix) { auto& n = ns[(size_t)i]; lo = std::min(lo, n.s); hs = std::max(hs, n.s); hi = std::max(hi, n.s + n.l); pl = std::min(pl, n.p); ph = std::max(ph, n.p); }
  Rand R(seed);
  std::vector<int> gone;
  for (size_t q = 0; q < ix.size(); ++q) {
    auto& n = ns[(size_t)ix[q]];
    if (w == "rev") n.s = lo + hi - n.s - n.l;
    else if (w == "dbl") { n.s = lo + (n.s - lo) / 2; n.l = std::max(kShort, n.l / 2); }
    else if (w == "half") { n.s = lo + (n.s - lo) * 2; n.l *= 2; }
    else if (w == "left" || w == "right") {
      n.s = off + std::fmod(std::fmod(n.s + (w == "left" ? -st : st) - off, len) + len, len);
      if (n.s + n.l > end) n.l = std::max(kShort, end - n.s);
    } else if (w == "swing") {
      const double g = std::round((n.s - off) / .25);
      if (std::fabs(n.s - off - g * .25) < 1e-3 && std::lround(g) % 2) n.s += .25 * (2 * swing / 100.0 - 1);
    } else if (w == "thin") { if (q % 2) gone.push_back(ix[q]); }
    else if (w == "inv") n.p = pl + ph - n.p;
    else if (w == "legato") {
      double e = std::min(end, hi);
      for (size_t j = q + 1; j < ix.size(); ++j) if (ns[(size_t)ix[j]].s > n.s + 1e-6) { e = ns[(size_t)ix[j]].s; break; }
      n.l = std::max(kShort, e - n.s);
    } else if (w == "stac") n.l = std::max(kShort, std::min(n.l, st) * .5);
    else if (w == "hum") { n.s = std::clamp(n.s + (R() * 2 - 1) * .02, off, std::max(off, end - kShort)); n.v = std::clamp(n.v + (R() * 2 - 1) * .12, .05, 1.0); }
    else if (w == "ramp") n.v = .45 + .55 * (hs > lo ? (n.s - lo) / (hs - lo) : 1);
    else if (w == "fit") n.p = pr::snapToScale(n.p, k.root, k.mask());
    else if (w == "up" || w == "down") { const int p = n.p + (w == "up" ? 12 : -12); if (p >= 0 && p <= 127) n.p = p; }
    n.p = std::clamp(n.p, 0, 127);
  }
  if (!gone.empty()) pr::erase(ns, gone);
  return (int)ix.size();
}

// ---------------------------------------------------------------- the length slider
double lenTop(double res) { return std::max(1.0, 16 / std::max(kShort, res)); }
double lenFrom(double f, double res) { return .05 * std::pow(lenTop(res) / .05, std::clamp(f, 0.0, 1.0)); }
double lenTo(double l, double res) { const double m = lenTop(res); return std::log(std::clamp(l, .05, m) / .05) / std::log(m / .05); }
std::string lenText(double l, double res) {
  char b[32];
  if (l < .995) { std::snprintf(b, sizeof b, "%d%%", (int)std::lround(l * 100)); return b; }
  const double beats = l * res;
  const double v = beats < 4 - 1e-6 ? std::round(l * 10) / 10 : std::round(beats) / 4;
  std::snprintf(b, sizeof b, "%g %s", v, beats < 4 - 1e-6 ? (v == 1 ? "step" : "steps") : (v == 1 ? "bar" : "bars"));
  return b;
}

// ---------------------------------------------------------------- kept settings
namespace {
using frame::Json;
Json ofEu(const Eu& e) {
  Json j;
  j.set("steps", e.steps).set("hits", e.hits).set("rot", e.rot).set("res", e.res).set("len", e.len).set("vel", e.vel).set("prob", e.prob).set("rat", e.rat)
      .set("tie", e.tie).set("swing", e.swing).set("hum", e.hum).set("acc", e.acc).set("seed", (double)e.seed).set("fol", e.fol).set("bmove", e.bmove).set("on", e.on).set("pitch", e.pitch);
  if (e.hand) j.set("own", (double)e.own);
  return j;
}
bool flag(const Json& j, const char* k, bool d) { const Json* x = j.find(k); return x ? x->boolean(d) : d; }
int whole(const Json& j, const char* k, int d, int lo, int hi) { return (int)std::clamp(j.getNum(k, d), (double)lo, (double)hi); }
uint32_t seedOf(const Json& j, uint32_t d) { return (uint32_t)std::clamp(j.getNum("seed", d), 0.0, 4294967295.0); }
Eu toEu(const Json* p, Eu e) {
  if (!p) return e;
  const Json& j = *p;
  e.steps = whole(j, "steps", e.steps, 2, 32); e.hits = whole(j, "hits", e.hits, 0, e.steps); e.rot = whole(j, "rot", e.rot, 0, 31);
  e.res = std::clamp(j.getNum("res", e.res), .125, 1.0); e.len = std::clamp(j.getNum("len", e.len), .05, 128.0); e.vel = j.get("vel", e.vel);
  e.prob = whole(j, "prob", e.prob, 0, 100); e.rat = whole(j, "rat", e.rat, 0, 100); e.tie = flag(j, "tie", e.tie); e.swing = whole(j, "swing", e.swing, 50, 75);
  e.hum = whole(j, "hum", e.hum, 0, 100); e.acc = whole(j, "acc", e.acc, 0, 100); e.seed = seedOf(j, e.seed); e.fol = flag(j, "fol", e.fol);
  e.bmove = j.get("bmove", e.bmove); e.on = flag(j, "on", e.on); e.pitch = whole(j, "pitch", e.pitch, 0, 127);
  e.hand = j.find("own") != nullptr;
  if (e.hand) e.own = (uint32_t)std::clamp(j.getNum("own", 0), 0.0, 4294967295.0);
  return e;
}
}  // namespace

Json toJson(const State& s) {
  Json k = Json::array();
  for (auto& e : s.kit) k.push(ofEu(e));
  Json m, c, a, j;
  m.set("seed", (double)s.me.seed).set("root", s.me.key.root).set("scale", s.me.key.scale).set("lo", s.me.lo).set("hi", s.me.hi).set("dens", s.me.dens).set("leap", s.me.leap)
      .set("swing", s.me.swing).set("res", s.me.res).set("len", s.me.len).set("form", s.me.form).set("role", s.me.role).set("fol", s.me.fol).set("hum", s.me.hum);
  c.set("prog", s.ch.prog).set("bars", s.ch.bars).set("ext", s.ch.ext).set("voi", s.ch.voi).set("rh", s.ch.rh).set("oct", s.ch.oct).set("len", s.ch.len).set("song", s.ch.song).set("hum", s.ch.hum);
  a.set("bars", s.ma.bars).set("q7", s.ma.q7).set("song", s.ma.song).set("make", s.ma.make).set("seed", (double)s.ma.seed).set("dens", s.ma.dens).set("hum", s.ma.hum);
  j.set("tab", (int)s.tab).set("genre", s.genre).set("role", s.role).set("layer", s.layer).set("add", s.add).set("eu", ofEu(s.eu)).set("kit", k).set("me", m).set("ch", c).set("ma", a);
  return j;
}

State fromJson(const Json& j, const State& base) {
  State s = base;
  s.tab = (Tab)whole(j, "tab", s.tab, 0, 4);
  if (genre(j.get("genre"))) s.genre = j.get("genre");
  s.role = j.get("role", s.role);
  s.layer = whole(j, "layer", s.layer, 0, 4);
  s.add = flag(j, "add", s.add);
  s.eu = toEu(j.find("eu"), s.eu);
  if (const Json* k = j.find("kit")) for (size_t i = 0; i < 5 && i < k->a.size(); ++i) s.kit[i] = toEu(&k->a[i], s.kit[i]);
  if (const Json* p = j.find("me")) {
    Me& m = s.me;
    m.seed = seedOf(*p, m.seed); m.key.root = whole(*p, "root", m.key.root, 0, 11); m.key.scale = whole(*p, "scale", m.key.scale, 1, (int)pr::scales().size() - 1);
    m.lo = whole(*p, "lo", m.lo, 0, 127); m.hi = whole(*p, "hi", m.hi, m.lo, 127); m.dens = whole(*p, "dens", m.dens, 0, 100); m.leap = whole(*p, "leap", m.leap, 1, 12);
    m.swing = whole(*p, "swing", m.swing, 50, 75); m.res = std::clamp(p->getNum("res", m.res), .125, 1.0); m.len = std::clamp(p->getNum("len", m.len), .05, 128.0);
    m.form = p->get("form", m.form); m.role = p->get("role", m.role); m.fol = flag(*p, "fol", m.fol); m.hum = whole(*p, "hum", 0, 0, 100);
  }
  if (const Json* p = j.find("ch")) {
    Ch& c = s.ch;
    c.prog = p->get("prog", c.prog); c.bars = std::clamp(p->getNum("bars", c.bars), .5, 2.0); c.ext = p->get("ext", c.ext); c.voi = p->get("voi", c.voi); c.rh = p->get("rh", c.rh);
    c.oct = whole(*p, "oct", c.oct, 24, 96); c.len = std::clamp(p->getNum("len", c.len), .05, 64.0); c.song = flag(*p, "song", c.song); c.hum = whole(*p, "hum", 0, 0, 100);
  }
  if (const Json* p = j.find("ma")) {
    Ma& m = s.ma;
    m.bars = std::clamp(p->getNum("bars", m.bars), .5, 2.0); m.q7 = flag(*p, "q7", m.q7); m.song = flag(*p, "song", m.song); m.make = p->get("make", m.make); m.seed = seedOf(*p, m.seed);
    m.dens = whole(*p, "dens", -1, -1, 100); m.hum = whole(*p, "hum", 0, 0, 100);
  }
  return s;
}

}  // namespace fn::ai::gen
