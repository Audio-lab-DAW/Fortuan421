// Fortuan Native (task W1-C): the song's time line as a whole. Sections (S.sections) and markers (S.markers
// [{id,name,b,color}]), and every edit that moves time on all tracks at once: insert, delete, duplicate time, a section
// dragged or copied as a block, all scenes laid out as a song. Such an edit is a list of pieces (TimeSeg): each piece of
// the old time line and the beat it starts at now. Clips are cut only where their two sides part; the chord lane, the
// automation lanes, bar notes, the energy line, loop takes, sections and markers all go through the same list.
#include "song/arrange_time.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include "edits.h"
#include "json.h"
#include "scene.h"
#include "song/shape.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
fm::KeyId K(const char* k) { return fm::key(k); }
Value N(double d) { return Value::num(d); }
Value Str(std::string_view s) { return Value::str(s); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, K(k), std::move(v)); }
Value without(const Value& o, const char* k) { return o.find(k) ? fm::objWithout(o, K(k)) : o; }
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
std::string text(const Value& v) {
  if (v.isStr()) return std::string(v.str());
  if (v.isNum()) { std::string o; fm::json::writeNumber(o, v.num()); return o; }
  return "";
}
std::vector<Value> items(const Value& a) {
  std::vector<Value> r;
  for (size_t i = 0; i < a.size(); ++i) r.push_back(a.at(i));
  return r;
}
fm::Path rootKey(const char* k) { return {Seg::key(K(k))}; }
fm::Path clipsP(int t) { return {Seg::key(K("tracks")), Seg::idx((uint32_t)t), Seg::key(K("clips"))}; }
std::string rid() { return fm::edits::newId(); }
double r6(double v) { return std::round(v * 1e6) / 1e6; }
std::string hex(SkColor c) {
  char t[16];
  std::snprintf(t, sizeof t, "#%02x%02x%02x", SkColorGetR(c), SkColorGetG(c), SkColorGetB(c));
  return t;
}

// neighbours that stay neighbours become one piece, so nothing is cut between them
std::vector<TimeSeg> joined(const std::vector<TimeSeg>& in) {
  std::vector<TimeSeg> r;
  for (const TimeSeg& s : in) {
    if (s.b - s.a < 1e-9) continue;
    if (!r.empty() && r.back().copy == s.copy && std::fabs(r.back().b - s.a) < 1e-9 && std::fabs(r.back().to + (s.a - r.back().a) - s.to) < 1e-9) {
      r.back().b = s.b;
      continue;
    }
    r.push_back(s);
  }
  return r;
}
std::vector<TimeSeg> byPlace(std::vector<TimeSeg> s) {
  std::stable_sort(s.begin(), s.end(), [](const TimeSeg& x, const TimeSeg& y) { return x.to < y.to; });
  return s;
}
// where a single beat goes (every copy of it); a deleted beat goes nowhere
std::vector<std::pair<double, bool>> placesOf(const std::vector<TimeSeg>& segs, double b) {
  std::vector<std::pair<double, bool>> r;
  for (const TimeSeg& s : segs) if (b >= s.a - 1e-9 && b < s.b - 1e-9) r.push_back({s.to + std::max(0.0, b - s.a), s.copy});
  return r;
}

// sections and chords: things with a start and a length. bridge: a gap opened inside one makes it longer
std::vector<Value> relaySpans(const std::vector<Value>& in, const char* sk, const char* lk, double defLen, const std::vector<TimeSeg>& segs, bool bridge) {
  struct P { double at, len, sa, sb; size_t src; bool copy, own; };
  std::vector<P> ps;
  for (size_t i = 0; i < in.size(); ++i) {
    const double s = num(in[i].get(sk)), len = std::max(1e-3, num(in[i].get(lk), defLen));
    for (const TimeSeg& g : segs) {
      const double lo = std::max(s, g.a), hi = std::min(s + len, g.b);
      if (hi - lo > 0.01 || (lo == s && hi == s + len && hi > lo)) ps.push_back({g.to + (lo - g.a), hi - lo, lo, hi, i, g.copy, false});
    }
  }
  std::stable_sort(ps.begin(), ps.end(), [](const P& x, const P& y) { return x.at < y.at - 1e-9; });
  std::vector<P> out;
  for (const P& p : ps) {
    if (!out.empty() && out.back().src == p.src && std::fabs(out.back().sb - p.sa) < 1e-6 && (bridge || std::fabs(out.back().at + out.back().len - p.at) < 1e-6)) {
      out.back().len = p.at + p.len - out.back().at;
      out.back().sb = p.sb;
      out.back().copy = out.back().copy && p.copy;
    } else out.push_back(p);
  }
  std::vector<Value> r;
  std::vector<bool> kept(in.size(), false);
  for (int pass = 0; pass < 2; ++pass)  // which piece keeps the id: the first that is no copy
    for (P& p : out) if (!kept[p.src] && (pass || !p.copy)) kept[p.src] = p.own = true;
  for (const P& p : out) {
    Value v = in[p.src];
    if (!p.own && v.find("id")) v = with(v, "id", Str(rid()));
    r.push_back(with(with(v, sk, N(r6(p.at))), lk, N(r6(p.len))));
  }
  return r;
}

double lastBeat(const Value& root) {
  double e = 0;
  const Value T = root.get("tracks"), Q = root.get("sections");
  for (size_t i = 0; i < T.size(); ++i) {
    const Value C = T.at(i).get("clips");
    for (size_t j = 0; j < C.size(); ++j) e = std::max(e, num(C.at(j).get("start")) + num(C.at(j).get("len"), 4));
  }
  for (size_t i = 0; i < Q.size(); ++i) e = std::max(e, num(Q.at(i).get("start")) + num(Q.at(i).get("len"), 4));
  return e;
}
}  // namespace

// one track's clips. Uncut clips keep everything; a chain of repeats stays a chain inside each piece
std::vector<Value> relayClips(const std::vector<Value>& in, const std::vector<TimeSeg>& segs, const TempoMap* tempo) {
  auto part = [&](const Value& c, double at, Value& l, Value& r) { if (tempo && tempo->on()) cutClipBy(c, at, l, r, *tempo); else cutClipValue(c, at, l, r); };
  std::vector<Value> out;
  std::set<std::string> used, chains;
  std::vector<TimeSeg> order = segs;
  std::stable_sort(order.begin(), order.end(), [](const TimeSeg& x, const TimeSeg& y) { return x.copy < y.copy; });
  for (const TimeSeg& g : order) {
    std::map<std::string, std::string> rg;     // the chain's id in this piece
    std::map<std::string, int> count;
    const size_t first = out.size();
    for (const Value& c0 : in) {
      const double s = num(c0.get("start")), len = num(c0.get("len"), 4), e = s + len;
      double lo = std::max(s, g.a), hi = std::min(e, g.b);
      if (lo - s <= 0.01) lo = s;
      if (e - hi <= 0.01) hi = e;
      if (hi - lo <= 0.01) continue;
      Value c = c0;
      const bool cut = lo > s || hi < e;
      if (hi < e) { Value l, r; part(c, hi - s, l, r); c = l; }
      if (lo > s) { Value l, r; part(c, lo - s, l, r); c = r; }
      const std::string id = text(c0.get("id"));
      c = with(c, "id", Str(used.insert(id).second ? id : rid()));
      c = with(c, "start", N(std::max(0.0, r6(g.to + (lo - g.a)))));
      if (g.copy) c = without(without(c, "ltTk"), "ltPass");  // a copied take is a clip of its own
      const std::string ch = text(c0.get("rg"));
      if (!ch.empty()) {
        if (cut) c = without(without(without(c, "rg"), "rgL"), "rgO");
        else {
          if (!rg.count(ch)) rg[ch] = chains.insert(ch).second ? ch : rid();
          c = with(c, "rg", Str(rg[ch]));
          ++count[rg[ch]];
        }
      }
      out.push_back(c);
    }
    for (size_t i = first; i < out.size(); ++i) {
      const std::string ch = text(out[i].get("rg"));
      if (!ch.empty() && count[ch] < 2) out[i] = without(without(without(out[i], "rg"), "rgL"), "rgO");
    }
  }
  return out;
}

const std::vector<SkColor>& sectionColors() {
  static const std::vector<SkColor> c = {0xff4cc9f0, 0xff7a8bff, 0xffb388ff, 0xfff472b6, 0xfff87171, 0xfffb923c,
                                         0xfffacc15, 0xffa3e635, 0xff34d399, 0xff2dd4bf, 0xff94a3b8, 0xffd6b48c};
  return c;
}

// ------------------------------------------------------------------------------------------------ automation

std::vector<Pt> relayPoints(std::vector<Pt> p, const std::vector<TimeSeg>& segsIn) {
  if (p.empty()) return p;
  const std::vector<TimeSeg> segs = byPlace(joined(segsIn));
  // a dot at every edge that falls between two dots; a bent or shaped line there becomes short straight ones first
  std::vector<double> edges;
  for (const TimeSeg& s : segs) for (double e : {s.a, s.b}) if (e > 0 && e < kSongEnd / 2) edges.push_back(e);
  auto isEdge = [&](double b) { return std::any_of(edges.begin(), edges.end(), [&](double e) { return std::fabs(e - b) < 1e-6; }); };
  std::vector<Pt> q;
  std::vector<bool> made;
  auto put = [&](const Pt& x, bool m) { q.push_back(x); made.push_back(m); };
  for (size_t i = 0; i < p.size(); ++i) {
    if (i + 1 >= p.size()) { put(p[i], false); break; }
    std::vector<double> in;
    for (double e : edges) if (e > p[i].b + 1e-6 && e < p[i + 1].b - 1e-6) in.push_back(e);
    if (in.empty()) { put(p[i], false); continue; }
    std::sort(in.begin(), in.end());
    in.erase(std::unique(in.begin(), in.end(), [](double x, double y) { return std::fabs(x - y) < 1e-6; }), in.end());
    std::vector<Pt> run;
    if (p[i].s.empty() && p[i].c == 0) run = {p[i], p[i + 1]};
    else if (p[i].s.empty()) {
      for (int k = 0; k <= 32; ++k) { Pt x; x.b = p[i].b + (p[i + 1].b - p[i].b) * k / 32; x.v = p[i].v + (p[i + 1].v - p[i].v) * crvF(k / 32.0, p[i].c); run.push_back(x); }
    } else run = bake({p[i], p[i + 1]});
    run.front().raw = p[i].raw;
    run.front().r = p[i].r;
    const std::vector<Pt> flat = run;
    for (double e : in) {
      if (std::any_of(run.begin(), run.end(), [&](const Pt& x) { return std::fabs(x.b - e) < 1e-6; })) continue;
      Pt x;
      x.b = e;
      x.v = ptsAt(flat, e, 0);
      run.push_back(x);
    }
    std::stable_sort(run.begin(), run.end(), [](const Pt& x, const Pt& y) { return x.b < y.b; });
    for (size_t k = 0; k + 1 < run.size(); ++k) put(run[k], k > 0 && isEdge(run[k].b));
  }
  std::vector<Pt> r;
  std::vector<bool> rm;
  for (const TimeSeg& g : segs) {
    // the values just inside both edges
    double va = q.front().v, vb = q.front().v;
    int ia = -1;
    for (size_t i = 0; i < q.size(); ++i) if (q[i].b <= g.a + 1e-6) { va = q[i].v; ia = (int)i; }
    vb = va;
    for (size_t i = 0; i < q.size(); ++i) if (q[i].b > g.a + 1e-6 && q[i].b <= g.b + 1e-6) { vb = q[i].v; if (std::fabs(q[i].b - g.b) < 1e-6) break; }
    if (g.a > 0 || g.to > 0) {
      Pt s;
      const bool own = ia >= 0 && std::fabs(q[ia].b - g.a) < 1e-6;
      if (own) s = q[ia];
      s.b = g.to;
      s.v = va;
      r.push_back(s);
      rm.push_back(!own || made[ia]);
    } else
      for (size_t i = 0; i < q.size(); ++i) if (q[i].b <= g.a + 1e-6) { r.push_back(q[i]); rm.push_back(made[i]); }
    for (size_t i = 0; i < q.size(); ++i)
      if (q[i].b > g.a + 1e-6 && q[i].b < g.b - 1e-6) { Pt s = q[i]; s.b = g.to + (s.b - g.a); r.push_back(s); rm.push_back(made[i]); }
    if (g.b < kSongEnd / 2) {
      Pt s;
      s.b = g.to + (g.b - g.a);
      s.v = vb;
      r.push_back(s);
      rm.push_back(true);
    }
  }
  // the dots added at the edges go again where the line runs on without them; where it jumps, the end comes just before
  for (size_t i = 0; i < r.size();) {
    const bool first = i == 0, last = i + 1 == r.size();
    bool drop = false;
    if (rm[i]) {
      if (first && last) drop = false;
      else if (first) drop = std::fabs(r[1].v - r[0].v) < 1e-5 && r[0].s.empty();
      else if (last) drop = std::fabs(r[i - 1].v - r[i].v) < 1e-5 && (r[i - 1].s.empty());
      else if (std::fabs(r[i + 1].b - r[i].b) < 1e-6) drop = std::fabs(r[i + 1].v - r[i].v) < 1e-5;
      else if (std::fabs(r[i - 1].b - r[i].b) < 1e-6) drop = std::fabs(r[i - 1].v - r[i].v) < 1e-5 && rm[i - 1];
      else if (r[i - 1].s.empty() && r[i - 1].c == 0 && r[i].s.empty() && r[i].c == 0) {
        const double f = (r[i].b - r[i - 1].b) / (r[i + 1].b - r[i - 1].b);
        drop = std::fabs(r[i - 1].v + (r[i + 1].v - r[i - 1].v) * f - r[i].v) < 1e-5;
      }
    }
    if (drop) { r.erase(r.begin() + i); rm.erase(rm.begin() + i); if (i) --i; }
    else ++i;
  }
  for (size_t i = 0; i + 1 < r.size(); ++i)
    if (std::fabs(r[i + 1].b - r[i].b) < 1e-6 && std::fabs(r[i + 1].v - r[i].v) > 1e-5 && rm[i])
      r[i].b = std::max(i ? r[i - 1].b : 0.0, r[i].b - 1e-3);
  return r;
}

// ------------------------------------------------------------------------------------------------ the time line

std::vector<Pt> takePoints(const std::vector<Pt>& lane, double a, double b) {
  std::vector<Pt> p = relayPoints(lane, {{a, b, 0, true}});
  if (p.empty()) return p;
  Pt x;
  if (p.front().b > 1e-6) { x.b = 0; x.v = ptsAt(p, 0, 0); p.insert(p.begin(), x); }
  if (p.back().b < b - a - 1e-6) { x.b = b - a; x.v = p.back().v; p.push_back(x); }
  return p;
}
void tidyPoints(std::vector<Pt>& d, double at) {
  for (size_t i = 1; i + 1 < d.size();) {
    const Pt &p = d[i - 1], &q = d[i], &n = d[i + 1];
    const double f = n.b - p.b > 1e-9 ? (q.b - p.b) / (n.b - p.b) : 0;
    if (std::fabs(q.b - at) < 2e-3 && p.s.empty() && q.s.empty() && !p.c && !q.c && std::fabs(p.v + (n.v - p.v) * f - q.v) < 1e-5) d.erase(d.begin() + (long)i);
    else ++i;
  }
}
std::vector<Pt> layPoints(const std::vector<Pt>& lane, const std::vector<Pt>& piece, double at, double len, double rest) {
  constexpr double kApart = 1e6;  // a second time line behind the song's: the piece lies there while both are joined
  if (piece.empty()) return lane;
  const double z = at + len;
  std::vector<Pt> all = lane;
  Pt e;
  e.b = kApart - 1;
  if (lane.empty()) {
    Pt s;
    s.b = 0;
    s.v = std::isnan(rest) ? piece.front().v : rest;
    all.push_back(s);
    s.b = z;
    s.v = std::isnan(rest) ? piece.back().v : rest;
    all.push_back(s);
  }
  e.v = all.back().v;
  all.push_back(e);
  for (Pt x : piece) { x.b += kApart; all.push_back(x); }
  std::vector<Pt> r = relayPoints(all, {{0, at, 0}, {kApart, kApart + len, at}, {z, kApart - 1, z}});
  // the piece's own first and last dots go where the line runs straight through them
  tidyPoints(r, at);
  tidyPoints(r, z);
  return r;
}

std::vector<TimeSeg> blockSegs(double a, double b, double to, bool copy) {
  const double d = b - a;
  if (!(d > 0) || a < 0) return {};
  to = std::max(0.0, to);
  if (to > a + 1e-9 && to < b - 1e-9) return {};
  if (copy) return {{0, to, 0}, {a, b, to, true}, {to, kSongEnd, to + d}};
  if (std::fabs(to - a) < 1e-9 || std::fabs(to - b) < 1e-9) return {};
  if (to > b) return {{0, a, 0}, {b, to, a}, {a, b, to - d}, {to, kSongEnd, to}};
  return {{0, to, 0}, {a, b, to}, {to, a, to + d}, {b, kSongEnd, b}};
}

// tempo changes: the tempo in force at each cut starts its piece; a glide cut at the end of a piece ends there
std::vector<TempoPt> relayTempo(const TempoMap& m, const std::vector<TimeSeg>& segs) {
  std::vector<std::pair<int, TempoPt>> out;
  for (const TimeSeg& g : segs) {
    bool own = false;
    for (const TempoPt& q : m.pts)
      if (q.b >= g.a - 1e-6 && q.b < g.b - 1e-6) { own = own || std::fabs(q.b - g.a) < 1e-6; out.push_back({1, {r6(q.b - g.a + g.to), q.bpm, q.ramp}}); }
    auto in = [&](double b) { size_t i = 0; while (i + 1 < m.pts.size() && m.pts[i + 1].b <= b + 1e-6) ++i; return i; };
    if (!own) out.push_back({2, {r6(g.to), m.bpmAt(g.a), m.pts[in(g.a)].ramp && in(g.a) + 1 < m.pts.size()}});
    if (g.b < kSongEnd / 2) {
      const size_t i = in(g.b - 1e-5);
      if (m.pts[i].ramp && i + 1 < m.pts.size()) out.push_back({0, {r6(std::max(g.to, g.to + (g.b - g.a) - 1e-3)), m.bpmAt(g.b - 1e-7), false}});  // just before what follows
    }
  }
  std::stable_sort(out.begin(), out.end(), [](const auto& x, const auto& y) { return std::fabs(x.second.b - y.second.b) > 1e-9 ? x.second.b < y.second.b : x.first < y.first; });
  std::vector<TempoPt> r;
  for (const auto& [o, q] : out) if (r.empty() || r.back().ramp || q.ramp || std::fabs(r.back().bpm - q.bpm) > 1e-9) r.push_back(q);
  if (!r.empty()) r[0].b = 0;
  return r;
}

// time signatures: the one in force at each cut starts its piece
SigMap relaySigs(const SigMap& m, const std::vector<TimeSeg>& segs) {
  std::vector<SigPt> out;
  for (const TimeSeg& g : segs) {
    SigPt s = m.at(g.a);
    s.b = g.to;
    out.push_back(s);
    for (const SigPt& q : m.list) if (q.b > g.a + 1e-6 && q.b < g.b - 1e-6) { s = q; s.b = r6(q.b - g.a + g.to); out.push_back(s); }
  }
  std::stable_sort(out.begin(), out.end(), [](const SigPt& x, const SigPt& y) { return x.b < y.b; });
  std::vector<SigPt> r;
  for (const SigPt& q : out) if (r.empty() || r.back().n != q.n || r.back().d != q.d) r.push_back(q);
  SigMap n;
  if (!r.empty()) n.set(r[0].n, r[0].d, std::vector<SigPt>(r.begin() + 1, r.end()));
  return n;
}

bool Song::relayTime(const std::vector<TimeSeg>& in, const char* label) {
  const std::vector<TimeSeg> segs = joined(in);
  if (segs.empty() || (segs.size() == 1 && segs[0].a == 0 && segs[0].to == 0)) return false;
  fm::Tx t = tx(label, false);
  const Value R = t.root();
  bool any = false;
  const Value T = R.get("tracks");
  for (size_t i = 0; i < T.size(); ++i) {
    const std::vector<Value> cl = items(T.at(i).get("clips"));
    if (!cl.empty()) { t.set(clipsP((int)i), fm::makeArr(relayClips(cl, segs))); any = true; }
    if (const Value tv = relayVersions(T.at(i), segs); tv.isObj()) { t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)i), Seg::key(K("tv"))}, tv); any = true; }
    const Value tk = T.at(i).get("tk");  // loop takes: the folder starts where its clips went
    if (tk.isObj() && tk.get("a").isNum())
      for (auto& [at, copy] : placesOf(segs, num(tk.get("a"))))
        if (!copy) { t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)i), Seg::key(K("tk"))}, with(tk, "a", N(r6(at)))); break; }
  }
  const double end0 = lastBeat(R);
  const std::vector<Value> secs = items(R.get("sections")), chs = items(R.get("chords")), mks = items(R.get("markers")), bns = items(R.get("barNotes"));
  if (!secs.empty()) { t.set(rootKey("sections"), fm::makeArr(relaySpans(secs, "start", "len", 4, segs, true))); any = true; }
  if (!chs.empty()) { t.set(rootKey("chords"), fm::makeArr(relaySpans(chs, "b", "l", 4, segs, false))); any = true; }
  if (!mks.empty()) {
    std::vector<Value> out;
    for (const Value& m : mks)
      for (auto& [at, copy] : placesOf(segs, num(m.get("b")))) {
        Value v = with(m, "b", N(r6(at)));
        out.push_back(copy ? with(v, "id", Str(rid())) : v);
      }
    std::stable_sort(out.begin(), out.end(), [](const Value& x, const Value& y) { return num(x.get("b")) < num(y.get("b")); });
    t.set(rootKey("markers"), fm::makeArr(std::move(out)));
    any = true;
  }
  if (tempo.on()) {
    const std::vector<TempoPt> L = relayTempo(tempo, segs);
    std::vector<Value> out;
    for (size_t i = 1; i < L.size(); ++i) {
      fm::ObjBuilder o;
      o.set(K("b"), N(L[i].b));
      o.set(K("bpm"), N(r6(L[i].bpm)));
      o.set(K("ramp"), Value::boolean(L[i].ramp));
      out.push_back(o.build());
    }
    t.set(rootKey("bpm"), N(r6(L[0].bpm)));
    t.set(rootKey("tempoRamp0"), Value::boolean(L[0].ramp));
    t.set(rootKey("tempo"), fm::makeArr(std::move(out)));
    any = true;
  }
  const SigMap bars = sigs.flat() ? sigs : relaySigs(sigs, segs);
  if (!sigs.flat()) {
    std::vector<Value> out;
    for (size_t i = 1; i < bars.list.size(); ++i) {
      fm::ObjBuilder o;
      o.set(K("b"), N(bars.list[i].b));
      o.set(K("n"), N(bars.list[i].n));
      o.set(K("d"), N(bars.list[i].d));
      out.push_back(o.build());
    }
    t.set(rootKey("sigN"), N(bars.list[0].n));
    t.set(rootKey("sigD"), N(bars.list[0].d));
    t.set(rootKey("sigs"), fm::makeArr(std::move(out)));
    any = true;
  }
  if (skipB > skipA) {  // the skipped part goes along while it stays one piece
    double a = -1, b = -1;
    for (const TimeSeg& g : segs) if (!g.copy && skipA >= g.a - 1e-6 && skipB <= g.b + 1e-6) { a = g.to + skipA - g.a; b = g.to + skipB - g.a; }
    if (a >= 0) t.set(rootKey("skipR"), with(with(R.get("skipR"), "a", N(r6(a))), "b", N(r6(b))));
    else t.erase({}, K("skipR"));
  }
  if (!bns.empty()) {  // notes pinned to bars
    std::vector<Value> out;
    for (const Value& n : bns)
      for (auto& [at, copy] : placesOf(segs, sigs.barStart((int)num(n.get("bar"), 1) - 1))) out.push_back(with(n, "bar", N(bars.pos(at + 1e-6).bar + 1)));
    std::stable_sort(out.begin(), out.end(), [](const Value& x, const Value& y) { return num(x.get("bar")) < num(y.get("bar")); });
    t.set(rootKey("barNotes"), fm::makeArr(std::move(out)));
    any = true;
  }
  const Value PA = R.get("pauto");
  if (const fm::ObjRep* o = PA.obj()) {
    Value np = PA;
    bool ch = false;
    for (uint32_t i = 0; i < o->size(); ++i) {
      auto it = pauto.find(std::string(fm::Keys::get().text(o->keyAt(i))));
      if (it == pauto.end() || it->second.empty()) continue;
      np = fm::objWith(np, o->keyAt(i), pointsValue(relayPoints(it->second, segs)));
      ch = true;
    }
    if (ch) { t.set(rootKey("pauto"), np); any = true; }
  }
  if (!any) return false;
  const std::vector<Value> arc = items(R.get("eArc"));  // the drawn energy line: cells over the whole song
  if (arc.size() > 1 && end0 > 0) {
    const double end1 = std::max(1e-6, lastBeat(t.root()));
    std::vector<Value> out;
    double lastV = num(arc[0]);
    for (size_t i = 0; i < arc.size(); ++i) {
      const double x = end1 * i / (arc.size() - 1);
      for (const TimeSeg& g : segs)
        if (x >= g.to && x < g.to + (g.b - g.a)) {
          const double f = std::clamp((g.a + x - g.to) / end0, 0.0, 1.0) * (arc.size() - 1);
          const size_t k = std::min(arc.size() - 2, (size_t)f);
          lastV = num(arc[k]) + (num(arc[k + 1]) - num(arc[k])) * (f - k);
        }
      out.push_back(N(std::round(lastV * 1000) / 1000));
    }
    t.set(rootKey("eArc"), fm::makeArr(std::move(out)));
  }
  return t.commit();
}

// op 0 inserts an empty gap of (b - a) beats at a, 1 deletes [a, b) and closes the gap, 2 duplicates [a, b) after itself
bool Song::editTime(int op, double a, double b) {
  if (!(b > a) || a < 0 || op < 0 || op > 2) return false;
  const double d = b - a;
  if (op == 0) return relayTime({{0, a, 0}, {a, kSongEnd, a + d}}, "Insert time");
  if (op == 1) return relayTime({{0, a, 0}, {b, kSongEnd, a}}, "Delete time");
  return relayTime({{0, b, 0}, {a, b, b, true}, {b, kSongEnd, b + d}}, "Duplicate time");
}

bool Song::moveBlock(double a, double b, double to, bool copy) {
  return relayTime(blockSegs(a, b, to, copy), copy ? "Copy section" : "Move section");
}

// Cut, copy and paste time: what lies on the song's own rows. Kept with beats from the start of the copied time
TimeMarks Song::copyMarks(double a, double b) const {
  TimeMarks m;
  const Value R = value();
  m.len = b - a;
  auto spans = [&](const char* list, const char* sk, const char* lk, std::vector<Value>& out) {
    for (const Value& v : items(R.get(list))) {
      const double s = num(v.get(sk)), lo = std::max(s, a), hi = std::min(s + num(v.get(lk), 4), b);
      if (hi - lo > 0.01) out.push_back(with(with(v, sk, N(r6(lo - a))), lk, N(r6(hi - lo))));
    }
  };
  spans("sections", "start", "len", m.sections);
  spans("chords", "b", "l", m.chords);
  for (const Value& v : items(R.get("markers"))) if (const double x = num(v.get("b")); x >= a - 1e-6 && x < b - 1e-6) m.markers.push_back(with(v, "b", N(r6(x - a))));
  return m;
}

// into empty time at..at + len that was made for it: a section that runs over that time ends there and goes on behind it
bool Song::pasteMarks(const TimeMarks& m, double at) {
  if (m.sections.empty() && m.chords.empty() && m.markers.empty()) return false;
  fm::Tx t = tx("Paste time", false);
  const Value R = t.root();
  auto put = [&](const char* list, const char* sk, const char* lk, const std::vector<Value>& in) {
    if (in.empty()) return;
    std::vector<Value> out;
    for (const Value& v : items(R.get(list))) {
      const double s = num(v.get(sk)), e = lk ? s + num(v.get(lk), 4) : s;
      if (!lk || e <= at + 1e-6 || s >= at + m.len - 1e-6) { out.push_back(v); continue; }
      if (at - s > 0.01) out.push_back(with(v, lk, N(r6(at - s))));
      if (e - at - m.len > 0.01) {
        Value r = with(with(v, sk, N(r6(at + m.len))), lk, N(r6(e - at - m.len)));
        if (at - s > 0.01 && r.find("id")) r = with(r, "id", Str(rid()));
        out.push_back(r);
      }
    }
    for (const Value& v : in) {
      Value n = with(v, sk, N(r6(num(v.get(sk)) + at)));
      out.push_back(v.find("id") ? with(n, "id", Str(rid())) : n);
    }
    std::stable_sort(out.begin(), out.end(), [&](const Value& x, const Value& y) { return num(x.get(sk)) < num(y.get(sk)); });
    t.set(rootKey(list), fm::makeArr(std::move(out)));
  };
  put("sections", "start", "len", m.sections);
  put("chords", "b", "l", m.chords);
  put("markers", "b", nullptr, m.markers);
  return t.commit();
}

// ------------------------------------------------------------------------------------------------ sections

int Song::sectionAt(double beat) const {
  int r = -1;  // the one that starts last (a short one inside a long one)
  for (size_t i = 0; i < sections.size(); ++i)
    if (beat >= sections[i].start - 1e-9 && beat < sections[i].start + sections[i].len - 1e-9 && (r < 0 || sections[i].start >= sections[r].start)) r = (int)i;
  return r;
}

int Song::addSection(const std::string& name, double start, double len, SkColor color) {
  start = std::max(0.0, start);
  if (color == 0) {  // the next colour of the palette
    color = sectionColors()[sections.size() % sectionColors().size()];
  }
  fm::Tx t = tx("Add section", false);
  std::vector<Value> L = items(t.root().get("sections"));
  size_t at = 0;
  while (at < L.size() && num(L[at].get("start")) <= start) ++at;
  L.insert(L.begin() + at, fm::edits::section(name, start, std::max(0.25, len), hex(color)));
  t.set(rootKey("sections"), fm::makeArr(std::move(L)));
  return t.commit() ? (int)at : -1;
}

bool Song::setSections(const std::vector<SectionEdit>& ed, const char* label, bool live) {
  fm::Tx t = tx(label, live);
  std::vector<Value> L = items(t.root().get("sections"));
  bool any = false;
  for (const SectionEdit& e : ed) {
    if (e.i < 0 || e.i >= (int)L.size()) continue;
    Value& s = L[e.i];
    if (e.start >= 0) s = with(s, "start", N(r6(e.start)));
    if (e.len > 0) s = with(s, "len", N(r6(std::max(0.25, e.len))));
    if (!e.name.empty()) s = with(s, "name", Str(e.name));
    if (e.color) s = with(s, "color", Str(hex(e.color)));
    any = true;
  }
  if (!any) return false;
  t.set(rootKey("sections"), fm::makeArr(std::move(L)));
  return done(t, live);
}

bool Song::removeSection(int i) {
  fm::Tx t = tx("Remove section", false);
  std::vector<Value> L = items(t.root().get("sections"));
  if (i < 0 || i >= (int)L.size()) return false;
  L.erase(L.begin() + i);
  t.set(rootKey("sections"), fm::makeArr(std::move(L)));
  return t.commit();
}

// ------------------------------------------------------------------------------------------------ markers

std::string Song::addMarker(const std::string& name, double beat, SkColor color) {
  fm::Tx t = tx("Add marker", false);
  std::vector<Value> L = items(t.root().get("markers"));
  const std::string id = "m" + rid();
  fm::ObjBuilder o;
  o.set(K("id"), Str(id));
  o.set(K("name"), Str(name.empty() ? "Marker " + std::to_string(L.size() + 1) : name));
  o.set(K("b"), N(r6(std::max(0.0, beat))));
  o.set(K("color"), Str(hex(color ? color : 0xfffacc15)));
  L.push_back(o.build());
  std::stable_sort(L.begin(), L.end(), [](const Value& x, const Value& y) { return num(x.get("b")) < num(y.get("b")); });
  t.set(rootKey("markers"), fm::makeArr(std::move(L)));
  return t.commit() ? id : "";
}

bool Song::setMarker(const std::string& id, double beat, const std::string& name, SkColor color, bool live) {
  fm::Tx t = tx(beat >= 0 ? "Move marker" : color ? "Marker colour" : "Rename marker", live);
  std::vector<Value> L = items(t.root().get("markers"));
  for (Value& m : L) {
    if (text(m.get("id")) != id) continue;
    if (beat >= 0) m = with(m, "b", N(r6(beat)));
    if (!name.empty()) m = with(m, "name", Str(name));
    if (color) m = with(m, "color", Str(hex(color)));
    t.set(rootKey("markers"), fm::makeArr(std::move(L)));
    return done(t, live);
  }
  return false;
}

bool Song::removeMarker(const std::string& id) {
  fm::Tx t = tx("Delete marker", false);
  std::vector<Value> L = items(t.root().get("markers"));
  const size_t n = L.size();
  L.erase(std::remove_if(L.begin(), L.end(), [&](const Value& m) { return text(m.get("id")) == id; }), L.end());
  if (L.size() == n) return false;
  t.set(rootKey("markers"), fm::makeArr(std::move(L)));
  return t.commit();
}

// ------------------------------------------------------------------------------------------------ a track's name and colour

bool Song::renameTrack(int ti, const std::string& name) {
  if (ti < 0 || ti >= (int)tracks.size() || name.empty() || name == tracks[ti].name) return false;
  fm::Tx t = tx("Rename track", false);
  t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("name"))}, Str(name));
  const Value PL = t.root().get("pautoL");
  if (const fm::ObjRep* o = PL.obj()) {  // "Old name · Volume" on this track's lanes
    const std::string own = "t:" + tracks[ti].id + ":", old = tracks[ti].name + " \xC2\xB7 ";
    Value np = PL;
    bool ch = false;
    for (uint32_t i = 0; i < o->size(); ++i) {
      const std::string lab = text(o->valAt(i));
      if (fm::keyText(o->keyAt(i)).rfind(own, 0) != 0 || lab.rfind(old, 0) != 0) continue;
      np = fm::objWith(np, o->keyAt(i), Str(name + " \xC2\xB7 " + lab.substr(old.size())));
      ch = true;
    }
    if (ch) t.set(rootKey("pautoL"), np);
  }
  return t.commit();
}

bool Song::setTrackColor(int ti, SkColor color, bool members) {
  if (ti < 0 || ti >= (int)tracks.size()) return false;
  std::set<std::string> in = {tracks[ti].id};
  for (bool more = members; more;) {  // groups inside the group too
    more = false;
    for (const Track& k : tracks) if (!k.grp.empty() && in.count(k.grp)) more |= in.insert(k.id).second;
  }
  fm::Tx t = tx("Track colour", false);
  for (size_t i = 0; i < tracks.size(); ++i)
    if (in.count(tracks[i].id)) t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)i), Seg::key(K("color"))}, Str(hex(color)));
  return t.commit();
}

// ------------------------------------------------------------------------------------------------ scenes as a song

int Song::layOutScenes(double bars, double* from) {
  fm::Tx t = tx("Lay out all scenes", false);
  const Value R = t.root();
  const SigMap::Pos endP = sigs.pos(lastBeat(R));
  const double start = endP.in > 1e-6 ? endP.start + endP.len : endP.start;
  if (from) *from = start;
  const Value SL = R.get("ses").get("sl");
  std::vector<std::vector<Value>> cl(tracks.size());
  std::vector<bool> touched(tracks.size(), false);
  for (size_t i = 0; i < tracks.size(); ++i) cl[i] = items(R.get("tracks").at(i).get("clips"));
  std::vector<Value> secs = items(R.get("sections"));
  double at = start;
  int n = 0;
  for (const SesScene& sc : ses.scenes) {
    if (Session::isDock(sc)) continue;
    double L = 0;
    for (const Track& k : tracks) if (const Clip* c = ses.slot(k.id, sc.id)) L = std::max(L, c->len);
    if (L <= 0) continue;  // a scene without loops
    L = std::max(std::ceil(L / endP.len - 1e-6), std::max(1.0, bars)) * endP.len;
    for (size_t i = 0; i < tracks.size(); ++i) {
      const Value c = SL.get(tracks[i].id).get(sc.id);
      if (!c.isObj()) continue;
      const double len = std::max(0.0625, num(c.get("len"), 4));
      const int reps = std::max(1, (int)std::ceil(L / len - 1e-6));
      const std::string rg = reps > 1 ? rid() : "";
      for (int q = 0; q < reps && q < 4096; ++q) {
        Value x = with(with(c, "id", Str("c" + rid())), "start", N(r6(at + q * len)));
        const double l = std::min(len, L - q * len);
        x = with(x, "len", N(r6(l)));
        if (reps > 1) x = with(with(x, "rg", Str(rg)), "rgL", N(len));
        cl[i].push_back(x);
      }
      touched[i] = true;
    }
    secs.push_back(fm::edits::section(sc.name, at, L, hex(sectionColors()[secs.size() % sectionColors().size()])));
    at += L;
    ++n;
  }
  if (!n) return 0;
  for (size_t i = 0; i < cl.size(); ++i) if (touched[i]) t.set(clipsP((int)i), fm::makeArr(std::move(cl[i])));
  t.set(rootKey("sections"), fm::makeArr(std::move(secs)));
  return t.commit() ? n : 0;
}

}  // namespace fn::song
