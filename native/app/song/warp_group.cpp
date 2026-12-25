// Fortuan Native (task CWB): what the warp bar does to a clip, and clips warped together (the page's tasks WFX and WGM).
//
// A groove (c.warp.gr, song/groove.h) is Quantize with other lines: every 1/16 where the groove has it.
//
// Quantize is a setting of the clip (c.warp.qg = the grid in beats, qa = how far, 0..1): a marker it moved keeps where it was
// (pts[i].o), so Amount moves it live and Off puts it back. One marker takes a grid line, the one on the loudest hit; the ones
// between two of them keep their place between them, so markers never pile up. The markers Find Hit Markers made carry pts[i].h:
// Sensitivity takes only those away. A marker dragged by hand is neither: it stays.
//
// Clips warped together: c.wg = {g: the group, o: seconds and a: beats of the recording's start against the group, r: the
// reference}. They share one set of markers; the clip that was edited leads, and the ones that play at the same time get the same
// markers at their own place in the recording, in the same undo step. The repeats of a clip are one clip: they share the warp too.
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "edits.h"
#include "song/song.h"

namespace fn::song {
namespace {
using fm::Seg;
using fm::Value;

double num(const Value& v, double d = 0) { return v.tag() == Value::Num ? v.num() : d; }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
Value put(const Value& c, const char* k, const Value& v) {
  if (v.tag() == Value::Null) return c.find(k) ? fm::objWithout(c, fm::key(k)) : c;
  return fm::objWith(c, fm::key(k), v);
}
std::vector<Seg> clipPath(size_t t, size_t c) { return {Seg::key(fm::key("tracks")), Seg::idx((uint32_t)t), Seg::key(fm::key("clips")), Seg::idx((uint32_t)c)}; }
double at(const std::vector<WarpPt>& P, double s) {  // seconds of the recording -> beats, the first and last stretch carried on
  size_t i = 1;
  while (i + 1 < P.size() && P[i].s < s) ++i;
  return P[i - 1].b + (P[i].b - P[i - 1].b) * (s - P[i - 1].s) / std::max(1e-9, P[i].s - P[i - 1].s);
}
void inOrder(std::vector<WarpPt>& w) { std::sort(w.begin(), w.end(), [](const WarpPt& a, const WarpPt& b) { return a.s < b.s; }); }
// the markers as they are without Quantize
void unquantize(std::vector<WarpPt>& w) { for (WarpPt& q : w) { q.b = q.base(); q.o = NAN; } }

// where a clip's recording sits against its group; without `a` (never written by this version) its own place
struct Place { double o, a; };
Place placeOf(const Value& c) { return {num(c.get("wg").get("o")), num(c.get("wg").get("a"), num(c.get("start")) - num(c.get("off")))}; }

// the leader's markers for a member of its group (the page's wgDerive)
std::vector<WarpPt> derive(const Value& L, const Value& m) {
  const std::vector<WarpPt> P = Song::warpPts(L.get("warp")), O = Song::warpPts(m.get("warp"));
  if (P.size() < 2) return {};
  const Place pl = placeOf(L), pm = placeOf(m);
  const double sh = pl.o - pm.o, db = pl.a - pm.a;  // a second s of the member is the leader's s + sh
  double dur = num(m.get("dur"));
  if (dur <= 0) dur = O.size() > 1 ? O.back().s : 0;
  if (dur <= 0) return {};
  const double lo = P.front().s - sh, hi = P.back().s - sh;
  std::vector<WarpPt> out;
  // parts of this clip's audio the leader does not reach keep their own markers
  if (lo > 1e-4) { for (const WarpPt& q : O) if (q.s < lo - 1e-4) out.push_back(q); }
  else out.push_back({0, at(P, sh) + db});
  std::vector<double> ends;
  for (size_t i = 0; i < P.size(); ++i) {
    const double s = P[i].s - sh;
    if (s <= 1e-4 || s >= dur - 1e-4) continue;
    WarpPt q = P[i];
    q.s = s; q.b += db; q.o += db;
    if (i == 0 || i + 1 == P.size()) ends.push_back(s);
    out.push_back(q);
  }
  if (hi < dur - 1e-4) { for (const WarpPt& q : O) if (q.s > hi + 1e-4) out.push_back(q); }
  else out.push_back({dur, at(P, dur + sh) + db});
  inOrder(out);
  std::vector<WarpPt> r;
  for (WarpPt q : out) {
    if (!r.empty() && q.s - r.back().s < 1e-4) continue;
    if (!r.empty() && q.b < r.back().b + .001) { q.b = r.back().b + .001; q.o = NAN; }
    r.push_back(q);
  }
  if (r.size() < 2) return {};
  r.front().s = 0;
  r.back().s = dur;
  for (size_t i = r.size() - 1; i-- > 1;)  // the leader's own ends are only needed where the line bends there
    if (std::count(ends.begin(), ends.end(), r[i].s) && std::fabs(r[i - 1].b + (r[i + 1].b - r[i - 1].b) * (r[i].s - r[i - 1].s) / (r[i + 1].s - r[i - 1].s) - r[i].b) < 1e-5)
      r.erase(r.begin() + (long)i);
  return r;
}
bool together(const Value& a, const Value& b) {
  const double as = num(a.get("start")), bs = num(b.get("start"));
  return as < bs + num(b.get("len")) - 1e-6 && as + num(a.get("len")) > bs + 1e-6;
}
}  // namespace

std::vector<WarpPt> Song::warpPts(const Value& warp) {
  const Value P = warp.get("pts");
  std::vector<WarpPt> w;
  for (size_t i = 0; i < P.size(); ++i) {
    const Value q = P.at(i);
    w.push_back({num(q.get("s")), num(q.get("b")), num(q.get("o"), NAN), num(q.get("h")) > 0});
  }
  inOrder(w);
  return w;
}
Value Song::warpPtsValue(std::vector<WarpPt> w) {
  inOrder(w);
  std::vector<Value> a;
  for (const WarpPt& q : w) {
    fm::ObjBuilder x;
    x.set(fm::key("s"), Value::num(q.s));
    x.set(fm::key("b"), Value::num(q.b));
    if (!std::isnan(q.o)) x.set(fm::key("o"), Value::num(q.o));
    if (q.hit) x.set(fm::key("h"), Value::num(1));
    a.push_back(x.build());
  }
  return fm::makeArr(std::move(a));
}

// the grid line closest to a song beat; the lines start at every bar line (triplets and 5/8 bars stay on the bars)
namespace {
std::vector<WarpPt> marksOf(const Song& S, const Clip& c) { return c.warpOn && c.warp.size() >= 2 ? c.warp : S.plainWarp(c); }
}  // namespace

double Song::beatOfSecond(const Clip& c, double sec) const {
  const std::vector<WarpPt> w = marksOf(*this, c);
  if (w.size() < 2) return c.start;
  size_t i = 1;
  while (i + 1 < w.size() && w[i].s < sec) ++i;
  const WarpPt &p = w[i - 1], &q = w[i];
  const double k = q.s > p.s ? (sec - p.s) / (q.s - p.s) : 0;
  return c.start - c.off + p.b + k * (q.b - p.b);
}

double Song::secondOfBeat(const Clip& c, double beat) const {
  const std::vector<WarpPt> w = marksOf(*this, c);
  if (w.size() < 2) return 0;
  const double b = beat - c.start + c.off;
  size_t i = 1;
  while (i + 1 < w.size() && w[i].b < b) ++i;
  const WarpPt &p = w[i - 1], &q = w[i];
  return p.s + (q.b > p.b ? (b - p.b) / (q.b - p.b) : 0) * (q.s - p.s);
}

double Song::gridLine(double beat, double grid) const {
  if (grid <= 0) return beat;
  if (beat <= 0) return std::round(beat / grid) * grid;
  const SigMap::Pos p = sigs.pos(beat);
  const double q = p.start + std::round((beat - p.start) / grid) * grid, end = p.start + p.len;
  return std::fabs(end - beat) < std::fabs(q - beat) || q > end ? end : q;
}

std::vector<WarpPt> Song::quantizedWarp(const Clip& c, std::vector<WarpPt> w, double grid, double amount, const Groove* g) const {
  inOrder(w);
  unquantize(w);
  if (grid <= 0 || w.size() < 3) return w;
  const double og = c.start - c.off, lo = w.front().b + .01, hi = w.back().b - .01;
  const auto pk = peaks.find(c.buf);
  auto level = [&](double s) {  // how loud the 30 ms after a marker are
    if (pk == peaks.end() || pk->second.n() < 1 || pk->second.sr <= 0) return 0;
    const Peaks& P = pk->second;
    const double bin = P.frames / P.sr / P.n();
    int v = 0;
    for (int i = std::max(0, (int)(s / bin)); i < P.n() && i * bin <= s + .03; ++i) v = std::max({v, std::abs((int)P.mm[2 * i]), std::abs((int)P.mm[2 * i + 1])});
    return v;
  };
  struct Win { size_t i; double to, dist; int loud; };
  std::vector<Win> wins{{0, w.front().b, 0, 0}};  // in order: the lines rise with the markers
  for (size_t i = 1; i + 1 < w.size(); ++i) {
    GroovePlace p;
    if (g && !groovePlace(*g, sigs, c.start, og + w[i].b, p)) continue;  // between the 1/16: it moves along with the ones around it
    const double to = (g ? p.to : gridLine(og + w[i].b, grid)) - og;
    if (to < lo || to > hi) continue;
    const Win k{i, to, std::fabs(to - w[i].b), level(w[i].s)};
    if (Win& l = wins.back(); l.i && std::fabs(l.to - to) < 1e-6) { if (k.loud > l.loud || (k.loud == l.loud && k.dist < l.dist)) l = k; }
    else wins.push_back(k);
  }
  wins.push_back({w.size() - 1, w.back().b, 0, 0});
  std::vector<double> to(w.size());
  for (size_t k = 1; k < wins.size(); ++k) {
    const Win &a = wins[k - 1], &z = wins[k];
    for (size_t i = a.i; i <= z.i; ++i) to[i] = a.to + (z.to - a.to) * (w[i].b - w[a.i].b) / std::max(1e-9, w[z.i].b - w[a.i].b);
  }
  for (size_t i = 1; i + 1 < w.size(); ++i) { w[i].o = w[i].b; w[i].b += (to[i] - w[i].b) * amount; }
  return w;
}

std::vector<WarpPt> Song::warpMarks(const Clip& c) const {
  if (c.warp.size() > 1) return c.warp;
  Clip k = c;
  if (const auto p = peaks.find(c.buf); k.dur <= 0 && p != peaks.end() && p->second.sr > 0) k.dur = p->second.frames / p->second.sr;
  return plainWarp(k);
}

bool Song::setWarpQuantize(const std::string& id, double grid, double amount, bool live) {
  int ti, ci;
  if (!findClip(id, ti, ci) || tracks[ti].clips[ci].midi) return false;
  const Clip& c = tracks[ti].clips[ci];
  amount = std::clamp(amount, 0.0, 1.0);
  const Value pts = warpPtsValue(quantizedWarp(c, warpMarks(c), grid, amount));
  return editClip(id, grid > 0 ? "Quantize warp markers" : "Quantize off", [&](Value& v) {
    Value w = v.get("warp").isObj() ? v.get("warp") : fm::emptyObj();
    w = put(put(w, "on", Value::boolean(true)), "pts", pts);
    if (!w.get("mode").isStr()) w = put(w, "mode", Value::str("beats"));
    w = put(put(put(w, "qg", grid > 0 ? Value::num(grid) : Value()), "qa", grid > 0 && amount < 1 ? Value::num(amount) : Value()), "gr", Value());
    v = put(v, "warp", w);
    return true;
  }, live);
}

int Song::setWarpHits(const std::string& id, const std::vector<double>& secs, double sens, bool fresh, bool live) {
  int ti, ci;
  if (!findClip(id, ti, ci) || tracks[ti].clips[ci].midi) return -1;
  const Clip& c = tracks[ti].clips[ci];
  std::vector<WarpPt> w = warpMarks(c);
  inOrder(w);
  unquantize(w);
  for (size_t i = w.size() - 1; i-- > 1;) {
    // pressed anew: markers that move nothing go as well; the ones moved by hand stay, so the clip keeps its timing
    const bool idle = fresh && std::fabs(w[i - 1].b + (w[i + 1].b - w[i - 1].b) * (w[i].s - w[i - 1].s) / std::max(1e-9, w[i + 1].s - w[i - 1].s) - w[i].b) < .005;
    if (w[i].hit || idle) w.erase(w.begin() + (long)i);
  }
  const std::vector<WarpPt> own = w;
  int n = 0;
  size_t k = 0;
  for (double s : secs) {  // rising
    if (s < own.front().s + .02 || s > own.back().s - .02) continue;
    while (k + 1 < own.size() && own[k + 1].s <= s) ++k;
    if (s - own[k].s < .03 || (k + 1 < own.size() && own[k + 1].s - s < .03)) continue;
    w.push_back({s, at(own, s), NAN, true});
    ++n;
  }
  const Value v0 = clipValue(id).get("warp");
  if (const double g = num(v0.get("qg")); g > 0) w = quantizedWarp(c, w, g, num(v0.get("qa"), 1), c.groove.get());
  return editClip(id, "Hit markers", [&](Value& v) {
    Value W = v.get("warp").isObj() ? v.get("warp") : fm::emptyObj();
    W = put(put(W, "on", Value::boolean(true)), "pts", warpPtsValue(w));
    if (!W.get("mode").isStr()) W = put(W, "mode", Value::str("beats"));
    v = put(v, "warp", put(W, "hs", n ? Value::num(sens) : Value()));
    return true;
  }, live) ? n : -1;
}

// ---- together

std::vector<std::string> Song::warpGroup(const std::string& id) const {
  int ti, ci;
  if (!findClip(id, ti, ci)) return {};
  const Clip& c = tracks[ti].clips[ci];
  if (c.wg.empty()) return {id};
  std::vector<std::string> o;
  for (const Track& t : tracks)
    for (const Clip& k : t.clips) {
      if (k.id != id && (k.wg != c.wg || k.midi || k.start >= c.start + c.len - 1e-6 || k.start + k.len <= c.start + 1e-6)) continue;
      if (&k != &c && &t == &tracks[ti]) continue;  // one clip a track
      o.push_back(k.id);
      break;
    }
  if (!std::count(o.begin(), o.end(), id)) o.push_back(id);
  return o;
}

double Song::warpShift(const Clip& from, const Clip& to) const { return to.wgO - from.wgO; }

bool Song::linkWarps(const std::string& lead, const std::vector<std::string>& ids) {
  int ti, ci;
  if (!findClip(lead, ti, ci) || tracks[ti].clips[ci].midi) return false;
  const Clip& L = tracks[ti].clips[ci];
  const std::string g = L.wg.empty() ? "wg" + fm::edits::newId() : L.wg;
  fm::Tx t = tx("Warp together", false);
  Value lv = t.root().get("tracks").at(ti).get("clips").at(ci);
  if (!lv.get("wg").isObj()) {
    fm::ObjBuilder w;
    w.set(fm::key("g"), Value::str(g));
    w.set(fm::key("o"), Value::num(0));
    w.set(fm::key("a"), Value::num(L.start - L.off));
    lv = put(lv, "wg", w.build());
    t.set(clipPath(ti, ci), lv);
  }
  const Place pl = placeOf(lv);
  const double t0 = tempo.secOf(recStart(L));
  int n = 0;
  for (const std::string& id : ids) {
    int a, b;
    if (id == lead || !findClip(id, a, b) || tracks[a].clips[b].midi || tracks[a].clips[b].wg == g) continue;
    const Clip& k = tracks[a].clips[b];
    fm::ObjBuilder w;
    w.set(fm::key("g"), Value::str(g));
    w.set(fm::key("o"), Value::num(pl.o + t0 - tempo.secOf(recStart(k))));  // the same second of the song, as both were recorded
    w.set(fm::key("a"), Value::num(pl.a + (k.start - k.off) - (L.start - L.off)));
    t.set(clipPath(a, b), put(t.root().get("tracks").at(a).get("clips").at(b), "wg", w.build()));
    ++n;
  }
  if (!n) return false;
  followWarp(t, lead);
  return done(t, false);
}

bool Song::unlinkWarps(const std::vector<std::string>& ids) {
  fm::Tx t = tx("Unlink warp", false);
  bool any = false;
  for (const std::string& id : ids) {
    int a, b;
    if (!findClip(id, a, b) || tracks[a].clips[b].wg.empty()) continue;
    t.set(clipPath(a, b), put(t.root().get("tracks").at(a).get("clips").at(b), "wg", Value()));
    any = true;
  }
  return any && done(t, false);
}

bool Song::starWarp(const std::string& id) {
  int ti, ci;
  if (!findClip(id, ti, ci) || tracks[ti].clips[ci].wg.empty()) return false;
  const bool on = !tracks[ti].clips[ci].wgRef;
  fm::Tx t = tx("Warp reference", false);
  for (const std::string& k : warpGroup(id)) {
    int a, b;
    findClip(k, a, b);
    const Value c = t.root().get("tracks").at(a).get("clips").at(b);
    t.set(clipPath(a, b), put(c, "wg", put(c.get("wg"), "r", on && k == id ? Value::num(1) : Value())));
  }
  return done(t, false);
}

bool Song::setWarpValues(const std::vector<std::pair<std::string, Value>>& v, const char* label) {
  fm::Tx t = tx(label, false);
  bool any = false;
  for (const auto& [id, W] : v) {
    int a, b;
    if (!findClip(id, a, b)) continue;
    const Value c = t.root().get("tracks").at(a).get("clips").at(b);
    if (fm::equal(c.get("warp"), W)) continue;
    t.set(clipPath(a, b), warpSwitched(c, put(c, "warp", W), tempo));
    any = true;
  }
  if (!any) return false;
  fWarpEach = true;  // each clip its own way: nobody leads
  const bool ok = done(t, false);
  fWarpEach = false;
  return ok;
}

// the clips of its group take the warp of `lead`, which plays at the same time
void Song::followWarp(fm::Tx& t, const std::string& lead) const {
  const Value T = t.root().get("tracks");
  Value L;
  for (size_t i = 0; i < T.size() && L.isNull(); ++i)
    for (size_t j = 0; j < T.at(i).get("clips").size(); ++j) if (text(T.at(i).get("clips").at(j).get("id")) == lead) { L = T.at(i).get("clips").at(j); break; }
  const std::string g = text(L.get("wg").get("g"));
  if (g.empty() || !L.get("warp").isObj()) return;
  for (size_t i = 0; i < T.size(); ++i) {
    const Value C = T.at(i).get("clips");
    for (size_t j = 0; j < C.size(); ++j) {
      const Value m = C.at(j);
      if (text(m.get("wg").get("g")) != g || text(m.get("id")) == lead || !together(L, m)) continue;
      Value W = m.get("warp").isObj() ? m.get("warp") : fm::emptyObj();
      for (const char* k : {"on", "mode", "mp", "q", "tg", "bp", "qg", "qa", "gr", "hs"}) W = put(W, k, L.get("warp").get(k));  // set on one, set on all
      W = put(W, "au", Value());
      if (const auto P = derive(L, m); P.size() > 1) W = put(W, "pts", warpPtsValue(P));
      if (!W.get("pts").isArr() || fm::equal(W, m.get("warp"))) continue;
      t.set(clipPath(i, j), warpSwitched(m, put(m, "warp", W), tempo));
    }
  }
}

void Song::shareWarp(fm::Tx& t) const {
  const Value before = value().get("tracks"), T = t.root().get("tracks");
  if (before.sameNode(T)) return;
  auto changed = [&](const Value& now, auto&& each) {  // the clips whose warp is another one than before the edit
    for (size_t i = 0; i < now.size(); ++i) {
      if (i < before.size() && before.at(i).sameNode(now.at(i))) continue;
      const Value C = now.at(i).get("clips"), B = i < before.size() ? before.at(i).get("clips") : Value();
      if (C.sameNode(B)) continue;
      for (size_t j = 0; j < C.size(); ++j) {
        const Value c = C.at(j);
        if (!c.get("warp").isObj() || (!c.get("wg").isObj() && !c.find("rg"))) continue;
        for (size_t q = 0; q < B.size(); ++q) {
          const size_t at = (j + q) % B.size();
          if (!fm::equal(B.at(at).get("id"), c.get("id"))) continue;
          if (!B.at(at).get("warp").sameNode(c.get("warp")) && !fm::equal(B.at(at).get("warp"), c.get("warp"))) each(i, c);
          break;
        }
      }
    }
  };
  if (!fWarpEach) {
    std::vector<std::string> lead;
    std::set<std::string> did;
    changed(T, [&](size_t, const Value& c) { if (c.get("wg").isObj() && did.insert(text(c.get("wg").get("g"))).second) lead.push_back(text(c.get("id"))); });
    for (const std::string& id : lead) followWarp(t, id);
  }
  const Value N = t.root().get("tracks");
  std::set<std::string> did;
  changed(N, [&](size_t i, const Value& c) {
    const std::string rg = text(c.get("rg"));
    if (rg.empty() || !did.insert(rg).second) return;
    const Value C = N.at(i).get("clips");
    for (size_t j = 0; j < C.size(); ++j) {
      const Value d = C.at(j);
      if (text(d.get("rg")) != rg || !fm::equal(d.get("buf"), c.get("buf")) || fm::equal(d.get("id"), c.get("id"))) continue;
      t.set(clipPath(i, j), warpSwitched(d, put(d, "warp", c.get("warp")), tempo));
    }
  });
}

}  // namespace fn::song
