// Fortuan Native: a crossfade pulled over the border of two audio clips (24 Dec 2026, number 8 of the advanced gestures). Both clips
// play on past the border for as long as their recordings go, and fade over what they share. The sound stays where it is in the song.
#include <algorithm>
#include <cmath>
#include <string>

#include "edits.h"
#include "scene.h"
#include "song/song.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
double num(const Value& v, double d = 0) { return v.isNum() ? v.num() : d; }
Value N(double v) { return Value::num(std::round(v * 1e6) / 1e6); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }
Value without(const Value& o, const char* k) { return o.find(k) ? fm::objWithout(o, fm::key(k)) : o; }
fm::Path clipP(int t, int c) { return {Seg::key(fm::key("tracks")), Seg::idx((uint32_t)t), Seg::key(fm::key("clips")), Seg::idx((uint32_t)c)}; }
Value single(Value c) { return without(without(without(std::move(c), "rg"), "rgL"), "rgO"); }  // a repeat with a crossfade is a clip of its own
}  // namespace

bool Song::blends(const Clip& a, const Clip& b) {
  if (a.midi || b.midi || a.held || b.held || a.buf.empty() || b.buf.empty() || (a.chain >= 0 && a.chain == b.chain)) return false;
  const double over = a.start + a.len - b.start;
  if (b.start <= a.start + 1e-6 || b.start + b.len <= a.start + a.len + 1e-6) return false;
  return std::fabs(over) < 1e-3 || (over > 0 && std::fabs(a.fo - over) < 1e-3 && std::fabs(b.fi - over) < 1e-3);  // overlapping clips without the fades are no crossfade
}

bool Song::openBlend(const std::string& ia, const std::string& ib, Blend& x) const {
  x = Blend();
  int ta, ca, tb, cb;
  if (!findClip(ia, ta, ca) || !findClip(ib, tb, cb) || ta != tb) return false;
  const Clip &a = tracks[(size_t)ta].clips[(size_t)ca], &b = tracks[(size_t)tb].clips[(size_t)cb];
  if (!blends(a, b)) return false;
  x.a = ia;
  x.b = ib;
  const Value list = value().get("tracks").at((size_t)ta).get("clips");
  x.was[0] = list.at((size_t)ca);
  x.was[1] = list.at((size_t)cb);
  const double end = a.start + a.len, over = end - b.start;
  x.w = over < 1e-3 ? 0 : over;
  x.at = x.w > 0 ? b.start + over / 2 : b.start;
  const Value longest = edged(x.was[0], a.start, 1e6), first = edged(x.was[1], 0, b.start + b.len, true);
  x.hi = std::max(end, a.start + num(longest.get("len")));
  x.lo = std::min(b.start, num(first.get("start")));
  x.before = a.start + a.fi;
  x.after = b.start + b.len - b.fo;
  return true;
}

bool Song::setBlend(const Blend& x, double at, double left, double right, bool live) {
  int ta, ca, tb, cb;
  if (!findClip(x.a, ta, ca) || !findClip(x.b, tb, cb) || ta != tb) return false;
  // the middle first: the shared part keeps its length on the way to the end of a recording or a fade
  left = std::max(0.0, left);
  right = std::max(0.0, right);
  const double lo = std::max(x.lo, x.before), hi = std::min(x.hi, x.after);
  if (hi < lo) return false;
  if (at != x.at) at = lo + left <= hi - right ? std::clamp(at, lo + left, hi - right) : x.at;
  double from = std::max(at - left, std::min(lo, at)), to = std::min(at + right, std::max(hi, at));
  if (to - from < 1 / 256.0) from = to = at;
  const double w = to - from;
  const double sa = num(x.was[0].get("start")), eb = num(x.was[1].get("start")) + num(x.was[1].get("len"), 4);
  Value a = single(edged(x.was[0], sa, to - sa)), b = single(edged(x.was[1], from, eb - from, true));
  auto fade = [&](Value c, bool in) {
    const char *f = in ? "fi" : "fo", *bend = in ? "fic" : "foc", *shape = in ? "fis" : "fos", *mark = in ? "xi" : "xo";
    if (w <= 0) return without(without(without(without(c, f), bend), shape), mark);
    if (x.w <= 0) c = with(without(c, shape), bend, N(.5));  // a new one: equal power, as the Crossfade command makes it
    return with(with(c, f, N(w)), mark, N(w));
  };
  fm::Tx t = tx("Crossfade", live);
  t.set(clipP(ta, ca), fade(a, false));
  t.set(clipP(tb, cb), fade(b, true));
  return done(t, live);
}

bool Song::blendCurve(const Blend& x, double curve, bool live) {
  int ta, ca, tb, cb;
  if (!findClip(x.a, ta, ca) || !findClip(x.b, tb, cb)) return false;
  const Value v = N(std::round(std::clamp(curve, -1.0, 1.0) * 100) / 100);
  fm::Tx t = tx("Crossfade curve", live);
  t.set(clipP(ta, ca), with(without(x.was[0], "fos"), "foc", v));
  t.set(clipP(tb, cb), with(without(x.was[1], "fis"), "fic", v));
  return done(t, live);
}

}  // namespace fn::song
