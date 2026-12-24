// Fortuan Native: "Make the tempo follow this clip" and "Line up with the lead" (the windows: timing/, what they hear: timing/beats.h
// and timing/lineup.h). docs/native-ui/tempo-lineup.md.
//
// Both move sound in seconds while the song counts in beats. A clip is carried from one tempo map to another by one function that
// says where every second of the song goes: the same distance for all of them (the tempo follows a recording: the recording stays as
// it was played), or each word its own way (a second voice goes onto the lead: its markers are set, everything in it goes along).
#include <algorithm>
#include <cmath>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "song/song.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
using Line = std::vector<std::pair<double, double>>;  // (seconds of a recording, seconds of the song), rising
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
double r6(double v) { return std::round(v * 1e6) / 1e6; }
Value N(double v) { return Value::num(r6(v)); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }
Value without(const Value& o, const char* k) { return o.find(k) ? fm::objWithout(o, fm::key(k)) : o; }
bool isMidi(const Value& c) { return c.get("notes").isArr(); }
bool warped(const Value& c) { return c.get("warp").get("on").isBool() && c.get("warp").get("on").boolean() && c.get("warp").get("pts").size() > 1; }

Value each(const Value& list, const std::function<Value(const Value&)>& f) {
  if (!list.isArr()) return list;
  std::vector<Value> r;
  for (size_t i = 0; i < list.size(); ++i) r.push_back(f(list.at(i)));
  return fm::makeArr(std::move(r));
}
Value eachKey(Value o, const std::function<Value(const Value&)>& f) {
  const Value from = o;
  if (const fm::ObjRep* r = from.obj()) for (uint32_t i = 0; i < r->size(); ++i) o = fm::objWith(o, r->keyAt(i), f(r->valAt(i)));
  return o;
}
using To = std::function<double(double)>;
Value at(Value o, std::initializer_list<const char*> keys, const To& f) {
  for (const char* q : keys) if (o.get(q).isNum()) o = with(o, q, N(f(num(o.get(q)))));
  return o;
}
Value dots(const Value& list, const To& f) { return each(list, [&](const Value& q) { return at(q, {"b"}, f); }); }

double along(const Line& L, double x) {  // the first and the last stretch carried on
  size_t i = 1;
  while (i + 1 < L.size() && L[i].first < x) ++i;
  return L[i - 1].second + (L[i].second - L[i - 1].second) * (x - L[i - 1].first) / std::max(1e-9, L[i].first - L[i - 1].first);
}
Line turned(Line L) { for (auto& p : L) std::swap(p.first, p.second); return L; }

// a shape painted in the Spectrum window, in beats of the clip's audio
Value shape(Value e, const To& f) {
  e = at(e, {"t0", "t1"}, f);
  if (e.get("pts").isArr())
    e = with(e, "pts", each(e.get("pts"), [&](const Value& p) {
      if (!p.isArr() || p.size() < 2) return p;
      std::vector<Value> q;
      for (size_t i = 0; i < p.size(); ++i) q.push_back(i ? p.at(i) : N(f(num(p.at(i)))));
      return fm::makeArr(std::move(q));
    }));
  if (e.get("parts").isArr()) e = with(e, "parts", each(e.get("parts"), [&](const Value& p) { return shape(p, f); }));
  return e;
}

// what counts in beats of the clip's audio at the first tempo (gain line, spectral edits) or in seconds of it (Pitch Editor)
Value devices(Value c, const To& beats, const To& secs) {
  Value cd = c.get("cd");
  if (!cd.isObj()) return c;
  if (cd.get("gl").isArr()) cd = with(cd, "gl", each(cd.get("gl"), [&](const Value& q) { return at(q, {"x"}, beats); }));
  if (const Value sp = cd.get("sp"); sp.get("edits").isArr()) cd = with(cd, "sp", with(sp, "edits", each(sp.get("edits"), [&](const Value& e) { return shape(e, beats); })));
  if (const Value pe = cd.get("pe"); secs && pe.get("n").isArr()) cd = with(cd, "pe", with(pe, "n", each(pe.get("n"), [&](const Value& q) { return at(q, {"s", "e", "t"}, secs); })));
  return with(c, "cd", cd);
}

// where each second of a clip's recording plays in the song
Line lineOf(const Value& c, double dur, const TempoMap& m) {
  const double start = num(c.get("start")), off = num(c.get("off"));
  if (!warped(c)) { const double t = m.secOf(start) - off * 60 / m.first(); return {{0, t}, {dur, t + dur}}; }
  const double og = start - off;
  Line L;
  for (const WarpPt& q : Song::warpPts(c.get("warp"))) L.push_back({q.s, q.b});
  if (m.on()) { L = warpLine(L, dur, og, m); for (auto& p : L) p.second += m.secOf(og); }
  else for (auto& p : L) p.second = m.secOf(og + p.second);
  return L;
}
// the same as markers, with one more at every change of the tempo between them; og = the song beat of the recording's start
std::vector<WarpPt> marksOf(const Line& L, double og, const TempoMap& m) {
  Line o = L;
  auto cut = [&](double sec) { if (sec > L.front().second + .01 && sec < L.back().second - .01) o.push_back({along(turned(L), sec), sec}); };
  if (m.on())
    for (size_t i = 0; i < m.pts.size(); ++i) {
      cut(m.pts[i].s);
      if (m.pts[i].ramp && i + 1 < m.pts.size()) for (double b = std::floor(m.pts[i].b) + 1; b < m.pts[i + 1].b; ++b) cut(m.secOf(b));
    }
  std::sort(o.begin(), o.end());
  std::vector<WarpPt> w;
  for (const auto& [s, sec] : o) {
    const double b = m.beatOf(sec) - og;
    if (!w.empty() && (s - w.back().s < .002 || b - w.back().b < .001)) { if (s >= L.back().first - 1e-9 && w.size() > 1) w.back() = {s, b}; continue; }
    w.push_back({s, b});
  }
  return w;
}

struct Move {
  TempoMap from, to;
  To sec;           // a second of the song before -> after
  Line bends;       // where `sec` bends (empty: it moves everything by the same distance)
};
// a clip as it is after the move, on its own: no longer linked, repeated or warped together with others
Value moved(const Value& was, double dur, const Move& M) {
  const double s0 = num(was.get("start")), len = num(was.get("len"), 4), off = num(was.get("off")), r = M.to.first() / M.from.first();
  auto beat = [&](double b) { return M.to.beatOf(M.sec(M.from.secOf(b))); };
  const double start = std::max(0.0, beat(s0));
  const To inClip = [&](double b) { return beat(s0 + b) - start; };
  Value c = was;
  for (const char* k : {"link", "rg", "rgL", "rgO", "wg"}) c = without(c, k);
  c = with(c, "start", N(start));
  c = with(c, "len", N(std::max(1 / 64.0, inClip(len))));
  if (num(c.get("fi")) > 0) c = with(c, "fi", N(std::max(0.0, inClip(num(c.get("fi"))))));
  if (num(c.get("fo")) > 0) c = with(c, "fo", N(std::max(0.0, inClip(len) - inClip(len - num(c.get("fo"))))));
  if (c.get("env").isObj()) c = with(c, "env", eachKey(c.get("env"), [&](const Value& l) { return dots(l, inClip); }));
  if (c.get("envL").isObj())
    c = with(c, "envL", eachKey(c.get("envL"), [&](const Value& L) { return each(L, [&](const Value& l) { return at(with(l, "pts", dots(l.get("pts"), inClip)), {"s", "e"}, inClip); }); }));
  if (isMidi(c)) {
    const double og = beat(s0 - off);  // where the content's beat 0 lies
    const To in = [&](double b) { return beat(s0 - off + b) - og; };
    auto played = [&](Value v) {
      if (v.get("notes").isArr()) {
        std::vector<Song::ENote> ns = Song::notesFrom(v.get("notes"));
        for (Song::ENote& n : ns) {
          const double s = in(n.s), l = in(n.s + n.l) - s, qs = in(n.s + n.qo);
          n.ql = n.ql != 0 ? in(n.s + n.qo + n.l + n.ql) - qs - l : 0;
          n.qo = n.qo != 0 ? qs - s : 0;
          n.s = s;
          n.l = l;
          n.raw = without(n.raw, "gr");  // the 1/16 are others now: what a groove moved stays where it is
        }
        v = without(v, "groove");
        v = with(v, "notes", Song::notesValue(ns));
      }
      if (v.get("cc").isObj()) v = with(v, "cc", eachKey(v.get("cc"), [&](const Value& l) { return dots(l, in); }));
      return v;
    };
    c = played(c);
    if (c.get("vers").isArr()) c = with(c, "vers", each(c.get("vers"), played));
    return with(c, "off", N(std::max(0.0, start - og)));
  }
  const bool w = warped(was);
  const double t0 = w ? M.from.secOf(s0 - off) : M.from.secOf(s0) - off * 60 / M.from.first();  // where the clip's audio starts
  if (!w && M.bends.empty()) return devices(with(c, "off", N(off * r)), [r](double x) { return x * r; }, nullptr);
  Line L = lineOf(was, dur, M.from);
  if (!M.bends.empty()) {
    const Line back = turned(L);
    const double lo = L.front().second + .005, hi = L.back().second - .005;
    for (const auto& p : M.bends) if (p.first > lo && p.first < hi) L.push_back({along(back, p.first), p.first});
    std::sort(L.begin(), L.end());
  }
  for (auto& p : L) p.second = M.sec(p.second);
  const double t1 = w ? M.sec(t0) : L.front().second, og = M.to.beatOf(t1);
  Value W = was.get("warp").isObj() ? was.get("warp") : fm::emptyObj();
  if (!W.get("mode").isStr()) W = with(W, "mode", Value::str("cx"));
  for (const char* k : {"qg", "qa", "hs", "au", "gr"}) W = without(W, k);
  W = with(with(W, "on", Value::boolean(true)), "pts", Song::warpPtsValue(marksOf(L, og, M.to)));
  c = with(with(c, "warp", W), "off", N(std::max(0.0, start - og)));
  const double k0 = 60 / M.from.first(), k1 = M.to.first() / 60;
  const To secs = [&](double x) { return M.sec(t0 + x) - t1; };
  return devices(c, [&](double x) { return secs(x * k0) * k1; }, M.bends.empty() ? To() : secs);
}
std::vector<Seg> clipPath(size_t t, size_t c) { return {Seg::key(fm::key("tracks")), Seg::idx((uint32_t)t), Seg::key(fm::key("clips")), Seg::idx((uint32_t)c)}; }
}  // namespace

double Song::recordingLength(const Clip& c) const {
  if (c.dur > 0) return c.dur;
  const auto p = peaks.find(c.buf);
  return p != peaks.end() && p->second.sr > 0 ? p->second.frames / p->second.sr : 0;
}
std::vector<std::pair<double, double>> Song::recordingLine(const std::string& id) const {
  int t, c;
  if (!findClip(id, t, c) || tracks[(size_t)t].clips[(size_t)c].midi) return {};
  const double dur = recordingLength(tracks[(size_t)t].clips[(size_t)c]);
  return dur > 0 ? lineOf(clipValue(id), dur, tempo) : Line{};
}

// ============================================================================================ the tempo follows a recording

FollowPlan Song::followPlan(const FollowAsk& q) const {
  FollowPlan P;
  const std::vector<double>& T = q.beats;
  if (T.size() < 2 || q.one < 0 || q.one >= (int)T.size()) return P;
  for (size_t i = 1; i < T.size(); ++i) if (T[i] - T[i - 1] < .03) return P;
  const int n = (int)T.size();
  const std::set<std::string> stay(q.stay.begin(), q.stay.end());
  double first = 1e300, before = 1e300, after = -1e300;  // where the staying clips start (seconds), where the others start and end (beats)
  for (const Track& t : tracks)
    for (const Clip& c : t.clips) {
      if (stay.count(c.id)) first = std::min(first, tempo.secOf(c.start));
      else { before = std::min(before, c.start); after = std::max(after, c.start + c.len); }
    }
  if (first > 1e299) return P;
  const double u = q.unit > 0 ? q.unit : 1, lead = std::max(0.0, T[0] - first);
  // a change on every beat (or bar) that the ones before it do not hit within 3 ms by themselves
  const int bar = std::max(1, (int)std::lround(sigs.at(tempo.beatOf(T[(size_t)q.one])).barLen() / u));
  std::vector<int> stops;
  for (int i = 0; i < n; ++i) if (!q.bars || i == 0 || i == n - 1 || (i - q.one) % bar == 0) stops.push_back(i);
  P.slow = 1e9;
  std::vector<TempoPt> found;
  for (size_t a = 0; a + 1 < stops.size();) {
    size_t z = a + 1;
    for (size_t y = z + 1; y < stops.size(); ++y) {
      const double i0 = stops[a], t0 = T[(size_t)stops[a]], per = (T[(size_t)stops[y]] - t0) / (stops[y] - i0);
      bool ok = true;
      for (size_t k = a + 1; ok && k < y; ++k) ok = std::fabs(t0 + per * (stops[k] - i0) - T[(size_t)stops[k]]) < .003;
      if (!ok) break;
      z = y;
    }
    const double v = 60 * u * (stops[z] - stops[a]) / (T[(size_t)stops[z]] - T[(size_t)stops[a]]);
    if (v < 20 || v > 999) return P;
    P.slow = std::min(P.slow, v);
    P.fast = std::max(P.fast, v);
    found.push_back({stops[a] * u, r6(v), false});  // from the first beat, for now
    a = z;
  }
  // beat 1 goes on the bar line closest to where it is; further back when the beats or the clips before it would not fit
  double one = sigs.nearestBar(tempo.beatOf(T[(size_t)q.one])), p0 = 0;
  bool keep = false;
  for (int k = 0;; ++k) {
    if (k > 400) return P;
    p0 = one - q.one * u;
    if (p0 > -1e-6) {
      p0 = std::max(0.0, p0);
      keep = before < p0 - 1e-6 && before < tempo.beatOf(first) - 1e-6;  // something plays before it: the tempo stays there
      const double s0 = keep ? tempo.secOf(p0) : p0 * 60 / found[0].bpm;
      if (s0 >= lead - 1e-6) break;
    }
    one = sigs.barStart(sigs.pos(one + 1e-6).bar + 1);
  }
  std::vector<TempoPt> L;
  if (keep) for (const TempoPt& p : tempo.pts) if (p.b < p0 - 1e-6) L.push_back(p);
  if (keep && L.back().ramp && p0 - L.back().b > .01) L.push_back({p0 - .005, tempo.bpmAt(p0), false});  // a glide ends where it was by then
  for (TempoPt p : found) { p.b += p0; L.push_back(p); }
  const double end = p0 + (n - 1) * u;
  P.average = 60 * u * (n - 1) / (T.back() - T.front());
  if (after > end + 1e-6) {  // something plays after it: the tempo there comes back
    L.push_back({end, tempo.bpmAt(end), false});
    for (size_t i = 0; i < tempo.pts.size(); ++i) {
      if (i + 1 < tempo.pts.size() && tempo.pts[i].b <= end && tempo.pts[i + 1].b > end) L.back().ramp = tempo.pts[i].ramp;
      if (tempo.pts[i].b > end + 1e-6) L.push_back(tempo.pts[i]);
    }
  } else if (std::fabs(L.back().bpm - P.average) > .05) L.push_back({end, r6(P.average), false});
  if (!keep) L.front().b = 0;
  P.tempo = std::move(L);
  TempoMap now;
  now.set(P.tempo[0].bpm, P.tempo[0].ramp, {P.tempo.begin() + 1, P.tempo.end()});
  P.first = p0;
  P.one = one;
  P.shift = now.secOf(p0) - T[0];
  P.ok = true;
  return P;
}

bool Song::followClip(const FollowAsk& q) {
  const FollowPlan P = followPlan(q);
  if (!P.ok) return false;
  Move M;
  M.from = tempo;
  M.to.set(P.tempo[0].bpm, P.tempo[0].ramp, {P.tempo.begin() + 1, P.tempo.end()});
  M.sec = [d = P.shift](double s) { return s + d; };
  const std::set<std::string> stay(q.stay.begin(), q.stay.end());
  const double r = M.to.first() / M.from.first();
  fm::Tx t = tx("Tempo follows the clip", false);
  for (size_t i = 0; i < tracks.size(); ++i) {
    double folder = NAN;
    const Value tk = t.root().get("tracks").at(i).get("tk");
    for (size_t j = 0; j < tracks[i].clips.size(); ++j) {
      const Clip& k = tracks[i].clips[j];
      const Value c = t.root().get("tracks").at(i).get("clips").at(j);
      if (stay.count(k.id)) {
        const Value now = moved(c, std::max(.01, recordingLength(k)), M);
        if (tk.isObj() && std::fabs(num(tk.get("a"), -1) - k.start) < 1e-3) folder = num(now.get("start"));
        t.set(clipPath(i, j), now);
      } else if (!k.midi && !warped(c) && std::fabs(r - 1) > 1e-9) {  // its place in its recording counts beats of the first tempo
        t.set(clipPath(i, j), devices(with(c, "off", N(k.off * r)), [r](double x) { return x * r; }, nullptr));
      }
    }
    if (!std::isnan(folder)) t.set({Seg::key(fm::key("tracks")), Seg::idx((uint32_t)i), Seg::key(fm::key("tk"))}, with(tk, "a", N(folder)));  // its takes go along
  }
  std::vector<Value> pts;
  for (size_t i = 1; i < P.tempo.size(); ++i) {
    fm::ObjBuilder o;
    o.set(fm::key("b"), N(P.tempo[i].b));
    o.set(fm::key("bpm"), N(P.tempo[i].bpm));
    o.set(fm::key("ramp"), Value::boolean(P.tempo[i].ramp));
    pts.push_back(o.build());
  }
  t.set({Seg::key(fm::key("bpm"))}, N(P.tempo[0].bpm));
  t.set({Seg::key(fm::key("tempoRamp0"))}, Value::boolean(P.tempo[0].ramp));
  t.set({Seg::key(fm::key("tempo"))}, fm::makeArr(std::move(pts)));
  fWarpEach = true;  // each clip keeps its own sound: nobody leads
  const bool ok = done(t, false);
  fWarpEach = false;
  return ok;
}

// ============================================================================================ a second voice goes onto the lead

Value Song::linedUp(const Value& was, const std::vector<std::pair<double, double>>& ties, double amount) const {
  Line T;
  for (const auto& [from, to] : ties) {
    const double x = from + amount * (to - from);
    if (T.empty() || (from > T.back().first + .005 && x > T.back().second + .002)) T.push_back({from, x});
  }
  if (T.empty() || isMidi(was)) return was;
  Move M;
  M.from = M.to = tempo;
  M.bends = T;
  M.sec = [&T](double s) {
    if (s <= T.front().first) return s + T.front().second - T.front().first;
    if (s >= T.back().first) return s + T.back().second - T.back().first;
    return along(T, s);
  };
  const double dur = recordingLength(clipFrom(was));
  return dur > 0 ? moved(was, dur, M) : was;
}

bool Song::lineUpClips(const std::vector<LineUp>& list, double amount) {
  fm::Tx t = tx("Line up with the lead", false);
  bool any = false;
  for (const LineUp& u : list) {
    int ti, ci;
    if (!findClip(u.id, ti, ci)) continue;
    const Value now = amount > 1e-6 && !u.ties.empty() ? linedUp(u.was, u.ties, amount) : u.was;
    if (fm::equal(now, clipValue(u.id))) continue;
    t.set(clipPath((size_t)ti, (size_t)ci), now);
    any = true;
  }
  if (!any) return false;
  fWarpEach = true;  // only these clips: the lead stays as it is, whatever they shared
  const bool ok = done(t, false);
  fWarpEach = false;
  return ok;
}

}  // namespace fn::song
