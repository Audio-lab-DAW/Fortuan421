// Fortuan Native: the elastic box (song/range_shape.h). Clips, notes and curves of a range in the shape its handles gave it.
#include "song/range_shape.h"

#include <algorithm>
#include <cmath>
#include <set>

#include "edits.h"
#include "scene.h"
#include "song/arrange_time.h"
#include "song/range_work.h"
#include "song/shape.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
constexpr double kPi = 3.14159265358979323846;
Value N(double v) { return Value::num(std::round(v * 1e6) / 1e6); }
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }
Value without(const Value& o, const char* k) { return o.find(k) ? fm::objWithout(o, fm::key(k)) : o; }
double smooth(double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); }
// the hill of the Automation editor's bend: 1 at `at`, 0 at both ends
double hill(double u) { return 0.5 - 0.5 * std::cos(2 * kPi * std::clamp(u, 0.0, 1.0)); }
}  // namespace

// ================================================================================================ the shape

double RangeShape::soften(double u) const { return soft > 1e-6 ? smooth(std::min(u, 1 - u) / std::min(soft, 0.5)) : 1; }

double RangeShape::curve(double u, double f) const {
  const double B = bottom(u), T = top(u), v = B + f * (T - B) + bend * hill(u);
  return f + (v - f) * soften(u);
}

double RangeShape::gain(double u) const {
  // a side that goes up is louder there; upside down is as loud as the right way up
  const double g = std::fabs((t0 - b0) + ((t1 - b1y) - (t0 - b0)) * u) * std::max(0.0, 1 + slant * (2 * u - 1) + bend * hill(u));
  return std::clamp(1 + (g - 1) * soften(u), 0.0, 4.0);
}

double RangeShape::place(double u) const {
  u = std::clamp(u, 0.0, 1.0);
  if (back) u = 1 - u;
  if (mid == 0.5) return u;
  return std::pow(u, std::log(std::clamp(mid, 0.05, 0.95)) / std::log(0.5));
}

bool flatPiece(double lo, double hi) { return hi - lo < 0.005; }

std::vector<Pt> shapePts(const std::vector<Pt>& piece, const RangeShape& s, double lo, double hi, double rowLo, double rowHi) {
  if (piece.empty() || s.len() <= 0) return piece;
  const double len = s.len(), to = s.len1();
  const bool flat = flatPiece(lo, hi), leans = s.leanT || s.leanB;
  // lines that become curves need dots in between; fitPts makes few bent lines of them again
  const bool fine = s.bend || s.soft > 1e-6 || s.mid != 0.5 || (s.slant || s.t0 - s.b0 != s.t1 - s.b1y) || leans;
  std::vector<Pt> in;
  if (!fine) in = piece;
  else {
    const std::vector<Pt> b = bake(piece);
    const bool dense = s.bend || s.soft > 1e-6 || s.mid != 0.5;
    for (size_t i = 0; i < b.size(); ++i) {
      in.push_back(b[i]);
      if (i + 1 >= b.size()) break;
      const Pt &p = b[i], &q = b[i + 1];
      const double d = q.b - p.b, dv = std::fabs(q.v - p.v);
      if (d < 1e-6) continue;
      int n = 1;
      if (dense) n = std::clamp((int)std::ceil(d / len * 64), 1, 64);
      if (p.c != 0) n = std::max(n, 16);
      else if (!dense && dv < 1e-6 && !(s.slant || s.t0 != s.t1 || s.b0 != s.b1y)) n = 1;
      else if (!dense && dv > 1e-6 && !leans) n = std::max(n, 8);  // a line in a box that is no longer square is bent
      if (n > 1) in.back().c = 0;
      for (int j = 1; j < n; ++j) { Pt m; m.b = p.b + d * j / n; m.v = p.v + (q.v - p.v) * segF((double)j / n, p); in.push_back(m); }
    }
  }
  std::vector<Pt> out;
  for (Pt q : in) {
    const double u = std::clamp(q.b / len, 0.0, 1.0);
    const double span = flat ? 1 : hi - lo, base = flat ? (s.heldTop ? hi - 1 : lo) : lo;  // a flat piece: the lane's whole height is the box
    const double f = (q.v - base) / span;
    const double v = std::clamp(base + span * s.curve(u, f), 0.0, 1.0);
    if (q.r > 0 && !flat) q.r = std::min(1.0, q.r * std::fabs(s.gain(u)));
    const double row = rowLo + (rowHi - rowLo) * (flat ? 0.5 : std::clamp((q.v - lo) / (hi - lo), 0.0, 1.0));
    q.v = v;
    q.b = std::clamp(s.place(u) * to + (leans ? s.lean(row) : 0), 0.0, to);
    out.push_back(std::move(q));
  }
  if (s.back) {
    std::vector<Pt> r(out.rbegin(), out.rend());
    for (size_t i = 0; i + 1 < r.size(); ++i) { const Pt& q = out[out.size() - 2 - i]; r[i].s = q.s; r[i].c = -q.c; }  // a line's bend sits on its first dot
    r.back().s.clear();
    r.back().c = 0;
    std::vector<Pt> h;  // a step holds its first value, which is the later one now
    for (size_t i = 0; i < r.size(); ++i) {
      if (r[i].s != "h" || i + 1 >= r.size()) { h.push_back(r[i]); continue; }
      Pt q = r[i];
      q.s.clear();
      h.push_back(q);
      if (std::fabs(r[i + 1].v - q.v) > 1e-9) { Pt j; j.b = q.b; j.v = r[i + 1].v; h.push_back(j); }
    }
    out = std::move(h);
  }
  if (leans) {
    // a line has one value at a time: where the slope leans over itself it falls straight down
    double at = 0;
    for (Pt& q : out) { q.b = std::max(q.b, at); at = q.b; }
    Pt e = out.front();
    e.c = 0;
    e.s.clear();
    if (e.b > 1e-6) { e.b = 0; e.r = 0; out.insert(out.begin(), e); }
    e = out.back();
    if (e.b < to - 1e-6) { out.back().c = 0; out.back().s.clear(); e.b = to; e.c = 0; e.s.clear(); e.r = 0; out.push_back(e); }
  }
  if (fine) out = fitPts(out, 0, to, 0.002);
  if (!out.empty()) { out.front().b = 0; out.back().b = to; }
  return out;
}

// ================================================================================================ clips

namespace {
bool isMidi(const Value& c) { return c.get("notes").isArr(); }
Value ownClip(Value c) { for (const char* k : {"rg", "rgL", "rgO", "link", "wg"}) c = without(c, k); return c; }

// the clip's envelopes turned round
Value envBack(Value c, double len) {
  auto turn = [len](const Value& l) {
    if (!l.isArr()) return l;
    std::vector<Pt> p = pointsOf(l);
    std::vector<Pt> r(p.rbegin(), p.rend());
    for (Pt& q : r) q.b = len - q.b;
    for (size_t i = 0; i + 1 < r.size(); ++i) { const Pt& q = p[p.size() - 2 - i]; r[i].s = q.s; r[i].c = -q.c; }
    if (!r.empty()) { r.back().s.clear(); r.back().c = 0; }
    return pointsValue(r);
  };
  for (const char* f : {"env", "envL"}) {
    const Value O = c.get(f);
    const fm::ObjRep* o = O.obj();
    if (!o) continue;
    fm::ObjBuilder nb;
    for (uint32_t i = 0; i < o->size(); ++i) {
      const Value& v = o->valAt(i);
      if (!f[3]) { nb.set(o->keyAt(i), turn(v)); continue; }
      std::vector<Value> ls;
      for (size_t j = 0; j < v.size(); ++j) {
        Value l = v.at(j);
        const double s = num(l.get("s")), e = num(l.get("e"));
        l = with(l, "pts", turn(l.get("pts")));
        if (l.get("e").isNum() || l.get("s").isNum()) l = with(with(l, "s", N(len - e)), "e", N(len - s));
        ls.push_back(l);
      }
      nb.set(o->keyAt(i), fm::makeArr(std::move(ls)));
    }
    c = with(c, f, nb.build());
  }
  return c;
}

// a clip that is `len` long at `p` beats of the new piece (already as much longer or shorter as the piece is)
struct ClipJob {
  const RangeShape& s;
  double to;                    // the new piece's length
  double lo, hi;                // the lowest and highest pitch in it
  std::pair<double, double> row;  // the part of the box's height its track takes
  double was(double at) const { return std::clamp(at / to, 0.0, 1.0); }
  double now(double at) const { return s.place(was(at)) * to; }
};

Value shapeNotes(Value c, const ClipJob& j, double p, double len, double p1, double len1) {
  const double off = num(c.get("off"));
  std::vector<Song::ENote> ns;
  for (Song::ENote n : Song::notesFrom(c.get("notes"))) {
    const double x0 = std::max(off, n.s), x1 = std::min(off + len, n.s + n.l);
    if (x1 - x0 < 1e-6) continue;
    const double f = j.hi > j.lo ? (n.p - j.lo) / (j.hi - j.lo) : 0.5;
    const double u = j.was(p + x0 - off), strength = j.s.strength();
    double a = j.now(p + x0 - off), z = j.now(p + x1 - off);
    if (z < a) std::swap(a, z);
    const double lean = j.s.lean(j.row.first + (j.row.second - j.row.first) * f);
    n.l = std::max(1 / 64.0, z - a);
    n.s = std::clamp(a + lean - p1, 0.0, std::max(0.0, len1 - 1 / 64.0));
    n.l = std::min(n.l, len1 - n.s);
    n.qo = n.ql = 0;
    n.v = std::clamp(n.v * j.s.gain(u), 0.01, 1.0);
    if (strength < 0) n.p = std::clamp((int)std::lround(j.lo + j.hi - n.p), 0, 127);  // upside down: high notes are low ones
    if (n.raw.find("gr")) n.raw = without(n.raw, "gr");
    ns.push_back(std::move(n));
  }
  c = without(with(with(c, "notes", Song::notesValue(ns)), "off", N(0)), "groove");
  if (const Value cc = c.get("cc"); const fm::ObjRep* o = cc.obj()) {
    fm::ObjBuilder nb;
    for (uint32_t i = 0; i < o->size(); ++i) {
      std::vector<Pt> q;
      for (Pt d : pointsOf(o->valAt(i))) {
        if (d.b < off - 1e-6 || d.b > off + len + 1e-6) continue;
        d.b = j.now(p + d.b - off) - p1;
        q.push_back(std::move(d));
      }
      std::stable_sort(q.begin(), q.end(), [](const Pt& x, const Pt& y) { return x.b < y.b; });
      nb.set(o->keyAt(i), pointsValue(q));
    }
    c = with(c, "cc", nb.build());
  }
  return c;
}

Value shapeAudio(Value c, const ClipJob& j, double p, double len, double p1, double len1) {
  const double off = num(c.get("off"));
  const bool rev0 = fm::scene::truthy(c.get("cd").get("rev")), rev1 = rev0 != j.s.back;
  // rubber time: more markers, each where its moment lies now
  if (j.s.mid != 0.5) {
    Value W = c.get("warp");
    std::vector<WarpPt> w = Song::warpPts(W), r;
    if (w.size() > 1) {
      auto secAt = [&](double b) {
        size_t i = 1;
        while (i + 1 < w.size() && w[i].b < b) ++i;
        const WarpPt &x = w[i - 1], &y = w[i];
        return x.s + (y.s - x.s) * (b - x.b) / std::max(1e-9, y.b - x.b);
      };
      const double x1 = off + len, n0 = off / std::max(1e-9, len) * len1;
      // a beat of the recording is heard at now(...); a clip that plays backwards is turned round after the warp
      auto to = [&](double b) { const double at = j.now(p + (rev0 ? x1 - b : b - off)) - p1; return rev1 ? len1 - at : at; };
      std::vector<double> at;
      for (const WarpPt& q : w) if (q.b > off + 1e-6 && q.b < x1 - 1e-6) at.push_back(q.b);
      const int n = std::clamp((int)std::ceil(len * 2), 4, 128);
      for (int i = 0; i <= n; ++i) at.push_back(off + len * i / n);
      std::sort(at.begin(), at.end());
      const double before = w.front().b, after = w.back().b;
      auto put = [&](double b, double nb) {
        WarpPt q;
        q.s = secAt(b);
        q.b = nb;
        if (r.empty() || (q.b > r.back().b + 1e-4 && q.s > r.back().s + 1e-5)) r.push_back(q);
      };
      if (before < off - 1e-6) put(before, n0 - (off - before));
      for (double b : at) put(b, n0 + to(b));
      if (after > x1 + 1e-6) put(after, n0 + len1 + (after - x1));
      const double low = r.front().b;  // the recording begins at beat 0 of the warp
      if (before >= -1e-6 && std::fabs(low) > 1e-9 && before < off - 1e-6) for (WarpPt& q : r) q.b -= low;
      c = with(c, "off", N(std::max(0.0, before < off - 1e-6 && before >= -1e-6 ? n0 - low : n0)));
      c = with(c, "warp", without(without(without(with(W, "pts", Song::warpPtsValue(std::move(r))), "qg"), "qa"), "gr"));
    }
  }
  // loudness: the same all along is the clip's own level, else a line on its Gain line
  if (!j.s.level()) {
    const double o1 = num(c.get("off")), g0 = j.s.gain(j.was(p));
    bool same = true;
    for (int i = 1; i <= 8; ++i) same = same && std::fabs(j.s.gain(j.was(p + len * i / 8)) - g0) < 1e-4;
    auto dB = [](double g) { return g < 1e-3 ? -60.0 : std::max(-60.0, 20 * std::log10(g)); };
    if (same && g0 > 0.06) c = with(c, "gain", N(std::clamp(num(c.get("gain")) + dB(g0), -48.0, 24.0)));
    else if (!same || g0 <= 0.06) {
      Value cd = c.get("cd").isObj() ? c.get("cd") : fm::emptyObj();
      const Value old = cd.get("gl");
      std::vector<std::pair<double, double>> was;
      if (old.isArr()) for (size_t i = 0; i < old.size(); ++i) was.push_back({num(old.at(i).get("x")), num(old.at(i).get("v"))});
      auto line = [&](double x) {
        if (was.empty()) return 0.0;
        if (x <= was[0].first) return was[0].second;
        for (size_t i = 1; i < was.size(); ++i) if (x <= was[i].first) return was[i - 1].second + (was[i].second - was[i - 1].second) * (x - was[i - 1].first) / std::max(1e-9, was[i].first - was[i - 1].first);
        return was.back().second;
      };
      const int n = same ? 1 : 24;
      std::vector<std::pair<double, double>> dots;
      for (int i = 0; i <= n; ++i) {  // the line counts in beats of the recording, before the clip is turned round
        const double q = len * i / n, heard = j.now(p + q) - p1;
        dots.push_back({o1 + (rev1 ? len1 - heard : heard), std::clamp(line(off + (rev0 ? len - q : q)) + dB(j.s.gain(j.was(p + q))), -60.0, 24.0)});
      }
      std::sort(dots.begin(), dots.end());
      std::vector<Value> g;
      for (const auto& [x, v] : dots) g.push_back(with(with(fm::emptyObj(), "x", N(x)), "v", N(v)));
      c = with(c, "cd", with(cd, "gl", fm::makeArr(std::move(g))));
    }
  }
  if (j.s.back) {
    Value cd = c.get("cd").isObj() ? c.get("cd") : fm::emptyObj();
    c = with(c, "cd", rev1 ? with(cd, "rev", Value::boolean(true)) : without(cd, "rev"));
    for (auto [a, b] : {std::pair{"fi", "fo"}, {"fic", "foc"}, {"fis", "fos"}}) {  // the fades change ends too
      const Value x = c.get(a), y = c.get(b);
      c = y.isNull() ? without(c, a) : with(c, a, y);
      c = x.isNull() ? without(c, b) : with(c, b, x);
    }
  }
  return c;
}
}  // namespace

// ================================================================================================ the song

bool Song::openRangeShape(const RangeSel& r, RangeHold& h) const {
  h = RangeHold();
  if (!openRangeStretch(r, h.s)) return false;
  h.root = value();
  h.all = pauto;
  h.curves = !h.s.inner.empty();
  for (const auto& [id, c] : h.s.clips.from) (isMidi(c) ? h.notes : h.sound) = true;
  return true;
}

double Song::shapeLeast(const RangeHold& h) const { return h.s.clips.was.empty() ? std::min(1.0, 1 / 16.0 / (h.s.r.b - h.s.r.a)) : h.s.clips.least; }
double Song::shapeMost(const RangeHold& h) const { return h.s.clips.was.empty() ? 1e9 : h.s.clips.most; }

bool Song::shapeRange(const RangeHold& h, const RangeShape& f, const char* label, bool live) {
  const double a = f.a, b = f.b, len = b - a, to = f.b1 - f.a1;
  if (!h.ok() || len <= 0 || to <= 0) return false;
  if (h.pick.on()) return shapePick(h, f, label, live);
  fm::Tx t = tx(label, live);
  RangeWork w(*this, h.root, h.all);
  const RangeSel& r = h.s.r;
  if (f.fill) {
    std::vector<RangeData> bits;
    std::vector<double> at;
    // whole copies on both sides of it, the outermost ones cut
    for (double x = a + std::floor((f.a1 - a) / len + 1e-9) * len; x < f.b1 - 1e-6; x += len) {
      const double x0 = std::max(x, f.a1), x1 = std::min(x + len, f.b1);
      if (x1 - x0 < 1e-6) continue;
      RangeSel part = r;
      part.a = a + (x0 - x);
      part.b = a + (x1 - x);
      bits.push_back(w.take(part, false));
      at.push_back(x0);
    }
    RangeSel hole = r;
    hole.a = std::min(a, f.a1);
    hole.b = f.room ? b : std::max(b, f.b1);
    w.clear(hole);
    if (f.room) w.follow(r, b, f.b1 - f.a1 - len);
    for (size_t i = 0; i < bits.size(); ++i) w.put(bits[i], at[i], 0);
    w.write(t);
    return done(t, live);
  }
  const double stay = f.room ? a : f.a1;  // with room its start stays and what follows makes way
  const double holeA = std::min(a, stay), holeB = f.room ? b : std::max(b, f.b1);
  const bool plain = f.level() && !f.timed();
  std::map<std::string, Value> now = stretchedClips(h.s.clips, to / len, false);  // as long as it is now, from its old start
  std::map<int, std::pair<double, double>> pitch;
  for (const auto& [ti, rest] : h.s.rest) {
    double lo = 1e9, hi = -1e9;
    for (const Value& v : w.clips(ti))
      if (auto it = now.find(textOf(v.get("id"))); it != now.end() && isMidi(it->second))
        for (const ENote& n : notesFrom(it->second.get("notes"))) {
          const double o = num(it->second.get("off"));
          if (n.s + n.l > o && n.s < o + num(it->second.get("len"), 4)) { lo = std::min(lo, (double)n.p); hi = std::max(hi, (double)n.p); }
        }
    pitch[ti] = {lo, hi};
  }
  for (const auto& [ti, rest] : h.s.rest) {
    std::vector<Value> c, locked;
    for (const Value& v : rest) (held(textOf(v.get("id"))) ? locked : c).push_back(v);
    if (f.room) c = relayClips(c, {{0, b, 0}, {b, kSongEnd, a + to}});
    else if (holeB - holeA > len + 1e-9 || holeA < a - 1e-9) c = relayClips(c, {{0, holeA, 0}, {holeB, kSongEnd, holeB}});
    c.insert(c.end(), locked.begin(), locked.end());
    const auto rowIt = h.rowOf.find(ti);
    const std::pair<double, double> row = rowIt == h.rowOf.end() ? std::pair{0.0, 1.0} : rowIt->second;
    const ClipJob j{f, to, pitch[ti].first, pitch[ti].second, row};
    for (const Value& v : w.clips(ti)) {
      const auto it = now.find(textOf(v.get("id")));
      if (it == now.end()) continue;
      Value x = it->second;
      const double p = num(x.get("start")) - a, n = num(x.get("len"), 4);
      if (plain) { c.push_back(with(x, "start", N(stay + p))); continue; }
      double p1 = j.now(p), z1 = j.now(p + n);
      if (z1 < p1) std::swap(p1, z1);
      const double n1 = std::max(1 / 64.0, z1 - p1);
      x = ownClip(x);
      if (f.mid != 0.5) x = clipEnvMoved(x, [&](double q) { return f.back ? q * n1 / n : j.now(p + q) - p1; });
      if (f.back) x = envBack(x, n1);
      x = isMidi(x) ? shapeNotes(x, j, p, n, p1, n1) : shapeAudio(x, j, p, n, p1, n1);
      x = with(with(x, "start", N(stay + p1)), "len", N(n1));
      // a recording has no high and low: it goes sideways as its row does, and what leaves the piece is cut
      if (!isMidi(x) && (f.leanT || f.leanB) && h.rowOf.size() + h.laneOf.size() > 1) {
        const double d = f.lean((row.first + row.second) / 2), s0 = stay + p1 + d, e0 = s0 + n1;
        x = with(x, "start", N(std::max(0.0, s0)));
        for (Value& q : relayClips({x}, {{0, stay, 0}, {stay, stay + to, stay}, {stay + to, kSongEnd, stay + to}})) {
          const double q0 = num(q.get("start"));
          if (q0 >= stay - 1e-6 && q0 < stay + to - 1e-6 && q0 < e0) c.push_back(q);
        }
        continue;
      }
      c.push_back(x);
    }
    w.clips(ti) = std::move(c);
  }
  for (const auto& [pid, base] : h.s.lanes) {
    const std::vector<Pt>& in = h.s.inner.at(pid);
    if (in.empty()) continue;
    const auto row = h.laneOf.find(pid);
    RangeShape q = f;
    if (row == h.laneOf.end()) {  // not on the screen: its time follows, its values stay
      q = RangeShape();
      q.a = f.a; q.b = f.b; q.a1 = f.a1; q.b1 = f.b1; q.mid = f.mid; q.back = f.back;
    }
    if (q.still() && !f.room) { w.lane(pid) = base; continue; }
    double lo = 1, hi = 0;
    for (const Pt& d : bake(in)) { lo = std::min(lo, d.v); hi = std::max(hi, d.v); }
    std::vector<Pt> piece = shapePts(in, q, lo, hi, row == h.laneOf.end() ? 0 : row->second.first, row == h.laneOf.end() ? 1 : row->second.second);
    std::vector<Pt> line = base;
    if (f.room && std::fabs(to - len) > 1e-9) {
      line = relayPoints(base, {{0, b, 0}, {b, kSongEnd, a + to}});
      w.lane(pid) = layLane(line, piece, to, a, a, a + to);
    } else {
      // where it got shorter the line holds the piece's ends up to where they were
      const double lead = stay - holeA, all = holeB - holeA;
      for (Pt& d : piece) d.b += lead;
      if (lead > 1e-6) { Pt d; d.v = piece.front().v; piece.insert(piece.begin(), d); }
      if (lead + to < all - 1e-6) { Pt d; d.b = all; d.v = piece.back().v; piece.back().s.clear(); piece.back().c = 0; piece.push_back(d); }
      w.lane(pid) = layLane(base, piece, all, holeA, holeA, holeB);
    }
  }
  w.write(t);
  fWarpEach = true;  // as in stretchClips
  const bool ok = done(t, live);
  fWarpEach = false;
  return ok;
}

// ================================================================================================ what the Lasso took

// Only the picked dots and notes move; everything else, also between them, stays where it is. A note stays in its clip.
bool Song::shapePick(const RangeHold& h, const RangeShape& f, const char* label, bool live) {
  const double len = f.len(), to = f.len1();
  if (len <= 0 || to <= 0) return false;
  fm::Tx t = tx(label, live);
  RangeWork w(*this, h.root, h.all);
  h.now = {};
  auto where = [&](const std::pair<double, double>& row, double g) { return row.first + (row.second - row.first) * g; };
  for (const auto& [pid, idx] : h.pick.dots) {
    const std::vector<Pt> base = w.lane(pid);
    double lo = 1, hi = 0;
    for (int i : idx) if (i < (int)base.size()) { lo = std::min(lo, base[(size_t)i].v); hi = std::max(hi, base[(size_t)i].v); }
    if (lo > hi) continue;
    const bool flat = flatPiece(lo, hi);
    const double span = flat ? 1 : hi - lo, foot = flat ? (f.heldTop ? hi - 1 : lo) : lo;
    const auto r = h.laneOf.find(pid);
    const std::pair<double, double> row = r == h.laneOf.end() ? std::pair{0.0, 1.0} : r->second;
    std::vector<std::pair<Pt, bool>> all;
    const std::set<int> in(idx.begin(), idx.end());
    for (int i = 0; i < (int)base.size(); ++i) {
      Pt q = base[(size_t)i];
      if (!in.count(i)) { all.push_back({q, false}); continue; }
      const double u = std::clamp((q.b - f.a) / len, 0.0, 1.0), g = (q.v - foot) / span;
      q.b = std::max(0.0, f.a1 + f.place(u) * to + f.lean(where(row, flat ? 0.5 : g)));
      q.v = std::clamp(foot + span * f.curve(u, g), 0.0, 1.0);
      all.push_back({q, true});
    }
    std::stable_sort(all.begin(), all.end(), [](const auto& x, const auto& y) { return x.first.b < y.first.b; });
    std::vector<Pt> out;
    for (auto& [q, mine] : all) {
      if (mine) h.now.dots[pid].push_back((int)out.size());
      out.push_back(std::move(q));
    }
    w.lane(pid) = std::move(out);
  }
  for (int ti = 0; ti < (int)tracks.size() && !h.pick.notes.empty(); ++ti) {
    double lo = 1e9, hi = -1e9;
    auto picked = [&](const Value& c) { return h.pick.notes.find(textOf(c.get("id"))); };
    bool any = false;
    const Value cl = h.root.get("tracks").at((size_t)ti).get("clips");
    for (size_t k = 0; k < cl.size(); ++k)
      if (const auto it = picked(cl.at(k)); it != h.pick.notes.end()) {
        any = true;
        const std::vector<ENote> ns = notesFrom(cl.at(k).get("notes"));
        for (int i : it->second) if (i < (int)ns.size()) { lo = std::min(lo, (double)ns[(size_t)i].p); hi = std::max(hi, (double)ns[(size_t)i].p); }
      }
    if (!any) continue;
    const auto r = h.rowOf.find(ti);
    const std::pair<double, double> row = r == h.rowOf.end() ? std::pair{0.0, 1.0} : r->second;
    for (Value& c : w.clips(ti)) {
      const auto it = picked(c);
      if (it == h.pick.notes.end()) continue;
      const double off = num(c.get("off")), start = num(c.get("start")), room = num(c.get("len"), 4);
      std::vector<ENote> ns = notesFrom(c.get("notes"));
      const std::set<int> in(it->second.begin(), it->second.end());
      std::vector<std::pair<ENote, bool>> all;
      for (int i = 0; i < (int)ns.size(); ++i) {
        ENote n = ns[(size_t)i];
        if (in.count(i)) {
          const double u = (start + n.s - off - f.a) / len, g = hi > lo ? (n.p - lo) / (hi - lo) : 0.5;
          double x = f.place(u), y = f.place(u + n.l / len);
          if (y < x) std::swap(x, y);
          n.l = std::max(1 / 64.0, (y - x) * to);
          n.s = std::clamp(f.a1 + x * to + f.lean(where(row, g)) - start + off, off, std::max(off, off + room - 1 / 64.0));
          n.l = std::min(n.l, off + room - n.s);
          n.v = std::clamp(n.v * f.gain(u), 0.01, 1.0);
          if (f.strength() < 0) n.p = std::clamp((int)std::lround(lo + hi - n.p), 0, 127);
          n.qo = n.ql = 0;
          n.raw = without(n.raw, "gr");
        }
        all.push_back({std::move(n), in.count(i) > 0});
      }
      std::stable_sort(all.begin(), all.end(), [](const auto& x, const auto& y) { return x.first.s < y.first.s || (x.first.s == y.first.s && x.first.p < y.first.p); });  // as notesValue does
      ns.clear();
      for (auto& [n, mine] : all) {
        if (mine) h.now.notes[it->first].push_back((int)ns.size());
        ns.push_back(std::move(n));
      }
      c = with(c, "notes", notesValue(ns));
    }
  }
  w.write(t);
  return done(t, live);
}

bool Song::dropPick(const RangeHold& h, const char* label) {
  fm::Tx t = tx(label, false);
  RangeWork w(*this, value());
  auto without = [](auto list, const std::vector<int>& idx) {
    const std::set<int> in(idx.begin(), idx.end());
    decltype(list) r;
    for (int i = 0; i < (int)list.size(); ++i) if (!in.count(i)) r.push_back(std::move(list[(size_t)i]));
    return r;
  };
  for (const auto& [pid, idx] : h.pick.dots) w.lane(pid) = without(w.lane(pid), idx);
  for (int ti = 0; ti < (int)tracks.size() && !h.pick.notes.empty(); ++ti)
    if (std::any_of(tracks[(size_t)ti].clips.begin(), tracks[(size_t)ti].clips.end(), [&](const Clip& c) { return h.pick.notes.count(c.id) > 0; }))
      for (Value& c : w.clips(ti))
        if (const auto it = h.pick.notes.find(textOf(c.get("id"))); it != h.pick.notes.end()) c = with(c, "notes", notesValue(without(notesFrom(c.get("notes")), it->second)));
  w.write(t);
  return done(t, false);
}

}  // namespace fn::song
