// Fortuan Native: rotate what is in a clip (Shift+Option+Command-drag; Ilja, 24 Dec 2026, number 16 of the advanced gestures):
// what leaves on one side comes back on the other, the clip stays where it is.
//
// Notes, controllers, envelopes and the gain line go round in the song while the hand moves. A recording cannot start in its
// middle, so when the hand lets go its two halves are written into a new recording in their new order (the samples as they are,
// nothing is stretched or rendered) and the warp markers go with them. That recording holds just what the clip plays.
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "edits.h"
#include "scene.h"
#include "song/arrange_time.h"
#include "song/shape.h"
#include "song/song.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
Value N(double v) { return Value::num(std::round(v * 1e6) / 1e6); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }
Value without(const Value& o, const char* k) { return o.find(k) ? fm::objWithout(o, fm::key(k)) : o; }
bool isMidi(const Value& c) { return c.get("notes").isArr(); }
double round6(double v) { return std::round(v * 1e6) / 1e6; }

double wrap(double d, double len) {  // 0 .. len
  d = std::fmod(d, len);
  if (d < 0) d += len;
  return len - d < 1e-6 ? 0 : d;
}

// a line's dots between a and a + len go round by d (0 < d < len); the dots outside stay
std::vector<Pt> turnedLine(const std::vector<Pt>& p, double a, double len, double d) {
  constexpr double kUp = 1e5;  // a time line without beats before 0
  if (std::none_of(p.begin(), p.end(), [&](const Pt& q) { return q.b >= a - 1e-6 && q.b <= a + len + 1e-6; })) return p;
  std::vector<Pt> in = p, r;
  for (Pt& q : in) q.b += kUp - a;
  for (const Pt& q : p) if (q.b < a - 1e-6) r.push_back(q);
  for (Pt q : relayPoints(in, {{kUp + len - d, kUp + len, kUp}, {kUp, kUp + len - d, kUp + d}})) { q.b += a - kUp; r.push_back(q); }
  for (const Pt& q : p) if (q.b > a + len + 1e-6) r.push_back(q);
  return r;
}
Value turnedDots(const Value& list, double a, double len, double d) { return pointsValue(turnedLine(Song::pointsFrom(list), a, len, d)); }

// a controller's values hold until the next one: the one that sounds at the new start is written there
Value turnedSteps(const Value& list, double a, double len, double d) {
  std::vector<Value> in, out;
  Value seam, first;
  for (size_t i = 0; i < list.size(); ++i) {
    const Value q = list.at(i);
    const double b = num(q.get("b"));
    if (b <= a + 1e-6) first = q;
    if (b <= a + len - d + 1e-6) seam = q;
    if (b < a - 1e-6 || b >= a + len - 1e-6) { out.push_back(q); continue; }
    in.push_back(with(q, "b", N(a + wrap(b - a + d, len))));
  }
  if (in.empty()) return list;
  auto add = [&](const Value& v, double at) { if (v.isObj() && std::none_of(in.begin(), in.end(), [&](const Value& q) { return std::fabs(num(q.get("b")) - at) < 1e-6; })) in.push_back(with(v, "b", N(at))); };
  add(seam, a);
  add(first, a + d);
  out.insert(out.end(), in.begin(), in.end());
  std::stable_sort(out.begin(), out.end(), [](const Value& x, const Value& y) { return num(x.get("b")) < num(y.get("b")); });
  return fm::makeArr(std::move(out));
}

Value eachKey(const Value& o, const std::function<Value(const std::string&, const Value&)>& f) {
  Value r = o;
  if (const fm::ObjRep* q = o.obj()) for (uint32_t i = 0; i < q->size(); ++i) r = fm::objWith(r, q->keyAt(i), f(std::string(fm::keyText(q->keyAt(i))), q->valAt(i)));
  return r;
}

// the clip's envelopes: they count from the clip's start. One with a length of its own runs by itself
Value turnedEnvelopes(Value c, double a, double len, double d) {
  auto loops = [&](const std::string& k) { return num(c.get("envLoop").get(k)) > 0; };
  if (c.get("env").isObj()) c = with(c, "env", eachKey(c.get("env"), [&](const std::string& k, const Value& l) { return loops(k) ? l : turnedDots(l, a, len, d); }));
  if (!c.get("envL").isObj()) return c;
  return with(c, "envL", eachKey(c.get("envL"), [&](const std::string& k, const Value& L) {
    if (loops(k)) return L;
    std::vector<Value> r;
    for (size_t i = 0; i < L.size(); ++i) {
      const Value l = L.at(i);
      if (!l.get("s").isNum() || !l.get("e").isNum()) { r.push_back(with(l, "pts", turnedDots(l.get("pts"), a, len, d))); continue; }
      // a layer with a window of its own: it moves as a whole, or in two where it goes over the end
      const double s = num(l.get("s")), e = num(l.get("e"));
      if (e <= a + 1e-6 || s >= a + len - 1e-6) { r.push_back(l); continue; }
      auto part = [&](double by, bool fresh) {
        const double ps = std::max(s + by, a), pe = std::min(e + by, a + len);
        if (pe - ps < 1e-6) return false;
        std::vector<Pt> p = Song::pointsFrom(l.get("pts"));
        for (Pt& q : p) q.b += by;
        Value v = with(with(with(l, "pts", pointsValue(p)), "s", N(ps)), "e", N(pe));
        r.push_back(fresh ? with(v, "id", Value::str("L" + fm::edits::newId())) : v);
        return true;
      };
      part(d - len, part(d, false));
    }
    return fm::makeArr(std::move(r));
  }));
}

Value turnedMidi(Value c, double a, double len, double d) {
  std::vector<Song::ENote> ns = Song::notesFrom(c.get("notes"));
  for (Song::ENote& n : ns) if (n.s >= a - 1e-6 && n.s < a + len - 1e-6) n.s = round6(a + wrap(n.s - a + d, len));
  c = with(c, "notes", Song::notesValue(ns));
  if (c.get("cc").isObj()) c = with(c, "cc", eachKey(c.get("cc"), [&](const std::string&, const Value& l) { return turnedSteps(l, a, len, d); }));
  return c;
}

double along(const std::vector<WarpPt>& w, double v, double WarpPt::*from, double WarpPt::*to) {
  size_t i = 1;
  while (i + 1 < w.size() && w[i].*from < v) ++i;
  const WarpPt &p = w[i - 1], &q = w[i];
  return p.*to + (q.*to - p.*to) * (v - p.*from) / std::max(1e-9, q.*from - p.*from);
}
}  // namespace

bool Song::openTurn(const std::vector<std::string>& ids, Turn& t) const {
  t = Turn();
  std::set<std::string> in;
  for (const std::string& id : freeOf(ids)) for (const std::string& q : chainOf(id)) in.insert(q);
  for (const Track& tr : tracks)
    for (const Clip& k : tr.clips) {
      if (!in.count(k.id)) continue;
      Turn::Part p;
      p.id = k.id;
      p.was = clipValue(k.id);
      p.midi = k.midi;
      const bool rep = k.chain >= 0 && p.was.get("rgO").isNum() && k.rgL > 0;  // repeats: the whole of one goes round in all of them
      p.a = rep ? num(p.was.get("rgO")) : k.off;
      p.len = rep ? k.rgL : k.len;
      if (!k.midi) {
        const Value cd = p.was.get("cd");
        if (cd.get("pe").isObj() || cd.get("sp").isObj() || cd.get("sl").isObj()) { t.why = "This clip has pitch edits, spectral edits or slices, which lie at places in its recording. Bounce it in place first, then rotate that."; continue; }
        if (k.buf.empty() || !audio.count(k.buf)) { t.why = "The recording of this clip is not in the song."; continue; }
      }
      if (p.len > 1e-3) t.parts.push_back(std::move(p));
    }
  return !t.parts.empty();
}

bool Song::turnNotes(const Turn& t, double by, bool live) {
  fm::Tx x = tx("Rotate clips", live);
  bool any = false;
  for (const Turn::Part& p : t.parts) {
    int ti, ci;
    if (!p.midi || !findClip(p.id, ti, ci)) continue;
    const double d = wrap(by, p.len);
    Value c = p.was;
    if (d > 0) c = turnedEnvelopes(turnedMidi(c, p.a, p.len, d), p.a - num(c.get("off")), p.len, d);
    x.set({Seg::key(fm::key("tracks")), Seg::idx((uint32_t)ti), Seg::key(fm::key("clips")), Seg::idx((uint32_t)ci)}, c);
    any = true;
  }
  return any && done(x, live);
}

bool Song::turnSound(const Turn& t, double by, const ReadSound& read, std::string& err) {
  struct Made { std::string buf; double secs = 0; std::vector<WarpPt> warp; };
  std::map<std::string, Made> made;                       // clips that play the same part of a recording get one new recording
  std::map<std::string, std::pair<int, std::string>> links;  // the ones that were linked stay linked when they still are the same
  std::vector<std::pair<std::string, Value>> out;
  std::vector<std::string> keys;
  for (const Turn::Part& p : t.parts) {
    int ti, ci;
    keys.emplace_back();
    if (p.midi || !findClip(p.id, ti, ci)) continue;
    const Clip k = clipFrom(p.was);
    double d = wrap(k.rev ? -by : by, p.len), len = p.len;
    if (d <= 0) continue;
    if (tempo.on() && !k.warpOn) {  // it runs at its own speed: its content counts beats of the first tempo
      len = tempo.line(k.start + p.len) - tempo.line(k.start);
      d = len - (tempo.line(k.start + p.len - d) - tempo.line(k.start));
    }
    const bool warped = k.warpOn && k.warp.size() > 1;
    auto secOf = [&](double b) { return warped ? along(k.warp, b, &WarpPt::b, &WarpPt::s) : b * 60 / bpm; };
    std::string key = k.buf + "|" + std::to_string(round6(p.a)) + "|" + std::to_string(round6(len)) + "|" + std::to_string(round6(d));
    if (warped) for (const WarpPt& w : k.warp) key += "|" + std::to_string(round6(w.s)) + "," + std::to_string(round6(w.b));
    Made& m = made[key];
    if (m.buf.empty()) {
      std::vector<float> L, R;
      double sr = 0;
      if (!read(k.buf, L, R, sr) || L.empty() || sr <= 0) { if (err.empty()) err = "The recording could not be read."; return false; }
      const double s0 = secOf(p.a), s1 = secOf(p.a + len), sq = secOf(p.a + len - d);
      const long i0 = std::lround(s0 * sr), i1 = std::max(i0 + 2, std::lround(s1 * sr)), iq = std::clamp(std::lround(sq * sr), i0 + 1, i1 - 1);
      auto turned = [&](const std::vector<float>& a) {  // silence where the clip reaches past its recording
        std::vector<float> r;
        r.reserve((size_t)(i1 - i0));
        auto at = [&](long i) { return i >= 0 && i < (long)a.size() ? a[(size_t)i] : 0.f; };
        for (long i = iq; i < i1; ++i) r.push_back(at(i));
        const size_t seam = r.size();
        for (long i = i0; i < iq; ++i) r.push_back(at(i));
        // the old end meets the old start: a jump there would click, so it fades out over 3 ms. A loop has none and stays as it is
        const float jump = r[seam] - r[seam - 1];
        const size_t n = std::min<size_t>((size_t)(sr * 0.003), r.size() - seam);
        if (std::fabs(jump) > 0.02f) for (size_t i = 0; i < n; ++i) r[seam + i] -= jump * (1 - (float)i / (float)n);
        return r;
      };
      m.secs = (i1 - i0) / sr;
      m.warp.push_back({0, 0});
      if (warped) {  // the markers inside go along, and one lies where the ends met
        const double b0 = p.a, bq = p.a + len - d, b1 = p.a + len;
        for (const WarpPt& w : k.warp) if (w.b > bq + 1e-4 && w.b < b1 - 1e-4) { WarpPt q = w; q.s = w.s - sq; q.b = w.b - bq; q.o = NAN; m.warp.push_back(q); }
        m.warp.push_back({s1 - sq, d});
        for (const WarpPt& w : k.warp) if (w.b > b0 + 1e-4 && w.b < bq - 1e-4) { WarpPt q = w; q.s = w.s - s0 + s1 - sq; q.b = w.b - b0 + d; q.o = NAN; m.warp.push_back(q); }
      }
      m.warp.push_back({m.secs, len});
      const std::vector<float> nl = turned(L), nr = R.empty() ? std::vector<float>() : turned(R);
      m.buf = addAudio(nl, nr, sr, err);
      if (m.buf.empty()) return false;
    }
    Value c = turnedEnvelopes(p.was, p.a - num(p.was.get("off")), p.len, wrap(by, p.len));
    if (const Value gl = c.get("cd").get("gl"); gl.isArr() && gl.size()) {  // the gain line counts in beats of the recording
      std::vector<Pt> g;
      for (size_t i = 0; i < gl.size(); ++i) { Pt q; q.b = num(gl.at(i).get("x")); q.v = num(gl.at(i).get("v")); q.c = num(gl.at(i).get("c")); g.push_back(q); }
      std::vector<Value> r;
      for (const Pt& q : turnedLine(g, p.a, len, d)) {
        if (q.b < p.a - 1e-6 || q.b > p.a + len + 1e-6) continue;
        Value v = with(with(fm::emptyObj(), "x", N(q.b - p.a)), "v", N(q.v));
        r.push_back(q.c != 0 ? with(v, "c", N(q.c)) : v);
      }
      c = with(c, "cd", with(c.get("cd"), "gl", fm::makeArr(std::move(r))));
    }
    c = with(with(with(c, "buf", Value::str(m.buf)), "dur", Value::num(m.secs)), "off", N(num(c.get("off")) - p.a));
    if (c.get("rgO").isNum()) c = with(c, "rgO", N(num(c.get("rgO")) - p.a));
    if (warped) c = with(c, "warp", without(without(without(with(c.get("warp"), "pts", warpPtsValue(m.warp)), "qg"), "qa"), "gr"));
    else if (c.get("warp").isObj()) c = with(c, "warp", without(c.get("warp"), "pts"));
    c = without(c, "wg");
    if (const std::string l = text(c.get("link")); !l.empty()) { keys.back() = l + key; ++links[keys.back()].first; }
    out.push_back({p.id, c});
  }
  if (out.empty()) return false;
  // links: by the clips' new recordings
  std::map<std::string, std::string> keyOf;
  { size_t i = 0; for (const Turn::Part& p : t.parts) keyOf[p.id] = keys[i++]; }
  fm::Tx x = tx("Rotate clips", false);
  for (auto& [id, c] : out) {
    int ti, ci;
    if (!findClip(id, ti, ci)) continue;
    if (const std::string& k = keyOf[id]; !k.empty()) {
      auto& [n, own] = links[k];
      if (own.empty()) own = "lk" + fm::edits::newId();
      c = n > 1 ? with(c, "link", Value::str(own)) : without(c, "link");
    }
    x.set({Seg::key(fm::key("tracks")), Seg::idx((uint32_t)ti), Seg::key(fm::key("clips")), Seg::idx((uint32_t)ci)}, c);
  }
  fWarpEach = true;  // each brings its own markers
  const bool ok = done(x, false);
  fWarpEach = false;
  return ok;
}

}  // namespace fn::song
