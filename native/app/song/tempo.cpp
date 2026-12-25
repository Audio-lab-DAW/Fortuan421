// Fortuan Native (task RST-A): see tempo.h.
#include "song/tempo.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "json.h"
#include "song/song.h"

namespace fn::song {
using fm::Value;

namespace {
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
Value N(double v) { return Value::num(v); }
double r6(double v) { return std::round(v * 1e6) / 1e6; }
}  // namespace

// ============================================================================================ tempo

void TempoMap::set(double bpm0, bool ramp0, std::vector<TempoPt> ch) {
  std::stable_sort(ch.begin(), ch.end(), [](const TempoPt& a, const TempoPt& b) { return a.b < b.b; });
  pts.assign(1, TempoPt{0, bpm0 > 0 ? bpm0 : 120, ramp0, 0});
  for (TempoPt& p : ch) {
    if (!(p.b > pts.back().b + 1e-9) || !(p.bpm > 0)) continue;
    const TempoPt& q = pts.back();
    const double L = p.b - q.b, k = ((q.ramp ? p.bpm : q.bpm) - q.bpm) / L;
    p.s = q.s + (std::fabs(k) < 1e-9 ? L * 60 / q.bpm : 60 / k * std::log(p.bpm / q.bpm));
    pts.push_back(p);
  }
}

double TempoMap::secOf(double b) const {
  if (!on() || b <= 0) return b * 60 / pts[0].bpm;
  size_t i = size_t(std::upper_bound(pts.begin(), pts.end(), b, [](double v, const TempoPt& p) { return v < p.b; }) - pts.begin()) - 1;
  const TempoPt& p = pts[i];
  const double d = b - p.b;
  if (i + 1 >= pts.size() || !p.ramp) return p.s + d * 60 / p.bpm;
  const double k = (pts[i + 1].bpm - p.bpm) / (pts[i + 1].b - p.b);
  return std::fabs(k) < 1e-9 ? p.s + d * 60 / p.bpm : p.s + 60 / k * std::log((p.bpm + k * d) / p.bpm);
}

double TempoMap::beatOf(double s) const {
  if (!on() || s <= 0) return s * pts[0].bpm / 60;
  size_t i = size_t(std::upper_bound(pts.begin(), pts.end(), s, [](double v, const TempoPt& p) { return v < p.s; }) - pts.begin()) - 1;
  const TempoPt& p = pts[i];
  const double d = s - p.s;
  if (i + 1 >= pts.size() || !p.ramp) return p.b + d * p.bpm / 60;
  const double k = (pts[i + 1].bpm - p.bpm) / (pts[i + 1].b - p.b);
  return std::fabs(k) < 1e-9 ? p.b + d * p.bpm / 60 : p.b + p.bpm * (std::exp(k * d / 60) - 1) / k;
}

double TempoMap::bpmAt(double b) const {
  if (!on() || b <= 0) return pts[0].bpm;
  size_t i = size_t(std::upper_bound(pts.begin(), pts.end(), b, [](double v, const TempoPt& p) { return v < p.b; }) - pts.begin()) - 1;
  const TempoPt& p = pts[i];
  if (i + 1 >= pts.size() || !p.ramp) return p.bpm;
  return p.bpm + (pts[i + 1].bpm - p.bpm) * (b - p.b) / (pts[i + 1].b - p.b);
}

bool TempoMap::operator==(const TempoMap& o) const {
  if (pts.size() != o.pts.size()) return false;
  for (size_t i = 0; i < pts.size(); ++i)
    if (pts[i].b != o.pts[i].b || pts[i].bpm != o.pts[i].bpm || pts[i].ramp != o.pts[i].ramp) return false;
  return true;
}

std::vector<std::pair<double, double>> warpLine(std::vector<std::pair<double, double>> p, double length, double og, const TempoMap& m) {
  std::sort(p.begin(), p.end());
  if (p.size() < 2) return p;
  auto rate = [&](size_t i) { return (p[i + 1].second - p[i].second) / std::max(1e-9, p[i + 1].first - p[i].first); };  // beats a second
  if (p.front().first > 1e-6) {
    const double b = p[0].second - p[0].first * rate(0);
    if (b >= 0) p.insert(p.begin(), {0, b});
  }
  if (length > p.back().first + 1e-6) p.push_back({length, p.back().second + (length - p.back().first) * rate(p.size() - 2)});
  std::vector<double> at;  // the song beats the straight lines have to break at
  for (size_t i = 0; i < m.pts.size(); ++i) {
    at.push_back(m.pts[i].b);
    if (!m.pts[i].ramp || i + 1 >= m.pts.size()) continue;
    const double a = std::max(m.pts[i].b, og + p.front().second), z = std::min(m.pts[i + 1].b, og + p.back().second);
    for (double b = std::floor(a * 2) / 2 + 0.5; b < z && at.size() < 20000; b += 0.5) if (b > a) at.push_back(b);
  }
  std::vector<std::pair<double, double>> o;
  for (size_t i = 0; i < p.size(); ++i) {
    o.push_back({p[i].first, m.span(og, og + p[i].second)});
    if (i + 1 >= p.size()) break;
    const double b0 = p[i].second, b1 = p[i + 1].second;
    if (b1 - b0 < 1e-6) continue;
    for (double b : at)
      if (b - og > b0 + 1e-4 && b - og < b1 - 1e-4) o.push_back({p[i].first + (p[i + 1].first - p[i].first) * (b - og - b0) / (b1 - b0), m.span(og, b)});
  }
  return o;
}

// ============================================================================================ time signatures

void SigMap::set(int n0, int d0, std::vector<SigPt> ch) {
  std::stable_sort(ch.begin(), ch.end(), [](const SigPt& a, const SigPt& b) { return a.b < b.b; });
  list.assign(1, SigPt{0, n0 > 0 ? n0 : 4, d0 > 0 ? d0 : 4, 0});
  for (const SigPt& q : ch) {
    if (!(q.b > 0) || q.n <= 0 || q.d <= 0) continue;
    const SigPt p = list.back();
    const int bars = std::max(1, (int)std::lround((q.b - p.b) / p.barLen()));
    list.push_back(SigPt{p.b + bars * p.barLen(), q.n, q.d, p.bar + bars});
  }
}
const SigPt& SigMap::at(double b) const {
  size_t i = list.size() - 1;
  while (i > 0 && list[i].b > b + 1e-9) --i;
  return list[i];
}
SigMap::Pos SigMap::pos(double b) const {
  const SigPt& g = at(b);
  const double L = g.barLen(), k = std::floor((b - g.b) / L + 1e-9);
  return {g.bar + (int)k, g.b + k * L, L, b - (g.b + k * L), &g};
}
double SigMap::barsIn(double a, double b) const {
  const Pos p = pos(std::max(0.0, a)), q = pos(std::max(0.0, b));
  return q.bar + q.in / q.len - p.bar - p.in / p.len;
}
std::string SigMap::bar(double b) const { return std::to_string(pos(std::max(0.0, b) + 1e-6).bar + 1); }
std::string SigMap::barBeat(double b) const {
  const Pos p = pos(std::max(0.0, b) + 1e-6);
  return std::to_string(p.bar + 1) + "." + std::to_string((int)(p.in * p.sig->d / 4.0) + 1);
}
double SigMap::barStart(int i) const {
  const SigPt* g = &list[0];
  for (const SigPt& q : list) if (q.bar <= i) g = &q;
  return g->b + (i - g->bar) * g->barLen();
}
double SigMap::nearestBar(double b) const {
  const Pos p = pos(std::max(0.0, b));
  return p.in > p.len / 2 ? p.start + p.len : p.start;
}

// ============================================================================================ onto the engine's line

namespace {
// a clip's envelopes {"vol": [[beat, value, bend], ...]}: beats from the clip's start, the song beat `at`
Value lineEnv(Value E, double at, const TempoMap& m) {
  if (!E.isObj()) return E;
  const Value from = E;
  auto line = [&](const Value& b) { return N(m.line(at + num(b)) - m.line(at)); };
  for (uint32_t k = 0; k < from.obj()->size(); ++k) {
    const Value L = from.obj()->valAt(k);
    std::vector<Value> out;
    for (size_t i = 0; i < L.size(); ++i) {
      const Value p = L.at(i);
      if (!p.isArr()) { out.push_back(fm::objWith(p, fm::key("b"), line(p.get("b")))); continue; }
      std::vector<Value> q;
      for (size_t j = 0; j < p.size(); ++j) q.push_back(j ? p.at(j) : line(p.at(j)));
      out.push_back(fm::makeArr(std::move(q)));
    }
    E = fm::objWith(E, from.obj()->keyAt(k), fm::makeArr(std::move(out)));
  }
  return E;
}

// one MIDI clip {s,l,off,notes,cc}: it starts at w(s), its notes and controller points are beats from there (off = 0)
Value lineClip(const Value& c, const TempoMap& m) {
  if (!c.isObj()) return c;
  const double cs = num(c.get("s")), cl = num(c.get("l"), 1e9), off = num(c.get("off"));
  const double s = m.line(cs), e = m.line(cs + cl);
  Value o = fm::objWith(c, fm::key("s"), N(s));
  o = fm::objWith(o, fm::key("l"), N(std::max(1e-6, e - s)));
  o = fm::objWith(o, fm::key("off"), N(0));
  Value ns = c.get("notes");
  if (ns.isArr()) {
    std::vector<Value> out;
    for (size_t i = 0; i < ns.size(); ++i) {
      Value n = ns.at(i);
      const double at = num(n.get("s"));
      if (at < off || at >= off + cl) continue;
      const double a = cs + at - off, z = std::min(a + num(n.get("l"), 0.25), cs + cl), wa = m.line(a);
      n = fm::objWith(n, fm::key("s"), N(wa - s));
      out.push_back(fm::objWith(n, fm::key("l"), N(std::max(1e-4, m.line(z) - wa))));
    }
    o = fm::objWith(o, fm::key("notes"), fm::makeArr(std::move(out)));
  }
  if (c.get("env").isObj()) o = fm::objWith(o, fm::key("env"), lineEnv(c.get("env"), cs, m));
  Value cc = c.get("cc");
  if (cc.isObj()) {
    for (uint32_t k = 0; k < cc.obj()->size(); ++k) {
      const Value L = cc.obj()->valAt(k);
      if (!L.isArr()) continue;
      std::vector<Value> out;
      for (size_t i = 0; i < L.size(); ++i) {
        const double b = num(L.at(i).get("b"));
        if (b >= off && b <= off + cl) out.push_back(fm::objWith(L.at(i), fm::key("b"), N(m.line(cs + b - off) - s)));
      }
      cc = fm::objWith(cc, cc.obj()->keyAt(k), fm::makeArr(std::move(out)));
    }
    o = fm::objWith(o, fm::key("cc"), cc);
  }
  return o;
}

Value lineClips(const Value& L, const TempoMap& m) {
  std::vector<Value> out;
  for (size_t i = 0; i < L.size(); ++i) out.push_back(lineClip(L.at(i), m));
  return fm::makeArr(std::move(out));
}

// an audio clip {at, dur, fi, fo, env}: `at` in beats, lengths in seconds at the first tempo
Value lineAudio(const Value& a, const TempoMap& m) {
  const double at = num(a.get("at")), bps = m.first() / 60, dur = num(a.get("dur")), end = at + dur * bps;
  Value o = fm::objWith(a, fm::key("at"), N(m.line(at)));
  if (dur > 0) o = fm::objWith(o, fm::key("dur"), N(m.span(at, end)));
  if (num(a.get("fi")) > 0) o = fm::objWith(o, fm::key("fi"), N(m.span(at, std::min(end, at + num(a.get("fi")) * bps))));
  if (num(a.get("fo")) > 0) o = fm::objWith(o, fm::key("fo"), N(m.span(std::max(at, end - num(a.get("fo")) * bps), end)));
  if (a.get("env").isObj()) o = fm::objWith(o, fm::key("env"), lineEnv(a.get("env"), at, m));
  return o;
}

}  // namespace

// 'tmap': [[line beat, song beat, bpm], ...] at every change, just before it, and every 1/8 beat of a glide
Value tmapOf(const TempoMap& m) {
  std::vector<Value> T;
  auto put = [&](double b, double bpm) { std::vector<Value> r{N(m.line(b)), N(b), N(bpm)}; T.push_back(fm::makeArr(std::move(r))); };
  int left = 8192;
  const double E = 1e-6;
  for (size_t i = 0; i < m.pts.size(); ++i) {
    const TempoPt& p = m.pts[i];
    put(p.b, p.bpm);
    if (i + 1 >= m.pts.size()) break;
    const TempoPt& n = m.pts[i + 1];
    const double L = n.b - p.b;
    if (p.ramp) {
      const int k = std::min(std::max(0, left), std::max(1, (int)std::ceil(L * 8)));
      left -= k;
      for (int j = 1; j < k; ++j) put(p.b + L * j / k, m.bpmAt(p.b + L * j / k));
    }
    if (n.b - E > p.b) put(n.b - E, p.ramp ? n.bpm : p.bpm);
  }
  return fm::makeArr(std::move(T));
}

Value lineNodeValue(const Value& node, const TempoMap& m) {
  Value n = node;
  if (n.get("clips").isArr()) n = fm::objWith(n, fm::key("clips"), lineClips(n.get("clips"), m));
  Value A = n.get("aclips");
  if (A.isArr()) {
    std::vector<Value> ac;
    for (size_t k = 0; k < A.size(); ++k) ac.push_back(lineAudio(A.at(k), m));
    n = fm::objWith(n, fm::key("aclips"), fm::makeArr(std::move(ac)));
  }
  return n;
}

std::string lineScene(const std::string& scene, const TempoMap& m) {
  Value sc;
  std::string err;
  if (!m.on() || !fm::json::read(scene, sc, err) || !sc.get("nodes").isArr()) return scene;
  Value nodes = sc.get("nodes");
  std::vector<Value> out;
  for (size_t i = 0; i < nodes.size(); ++i) out.push_back(lineNodeValue(nodes.at(i), m));
  sc = fm::objWith(sc, fm::key("nodes"), fm::makeArr(std::move(out)));
  return fm::json::toText(fm::objWith(sc, fm::key("tmap"), tmapOf(m)));
}

std::string lineNode(const std::string& node, const TempoMap& m) {
  Value n;
  std::string err;
  if (!m.on() || !fm::json::read(node, n, err) || !n.get("clips").isArr()) return node;
  return fm::json::toText(fm::objWith(n, fm::key("clips"), lineClips(n.get("clips"), m)));
}

std::string lineAuto(const std::string& list, const TempoMap& m) {
  Value L;
  std::string err;
  if (!m.on() || !fm::json::read(list, L, err) || !L.isArr()) return list;
  std::vector<Value> out;
  for (size_t i = 0; i < L.size(); ++i) {
    Value o = L.at(i), p = o.get("pts");
    if (p.isArr()) {
      std::vector<Value> q;
      for (size_t k = 0; k < p.size(); ++k) q.push_back(k % 3 == 0 ? N(m.line(num(p.at(k)))) : p.at(k));
      o = fm::objWith(o, fm::key("pts"), fm::makeArr(std::move(q)));
    }
    if (Value s = o.get("sp"); s.isArr()) {  // the parts for the modulators: from, to, where a round begins, its length, which round
      std::vector<Value> q;
      for (size_t k = 0; k + 4 < s.size(); k += 5) {
        const double c = num(s.at(k + 2)), at = m.line(c);
        for (double x : {m.line(num(s.at(k))), m.line(num(s.at(k + 1))), at, m.line(c + num(s.at(k + 3))) - at}) q.push_back(N(x));
        q.push_back(s.at(k + 4));
      }
      o = fm::objWith(o, fm::key("sp"), fm::makeArr(std::move(q)));
    }
    out.push_back(o);
  }
  return fm::json::toText(fm::makeArr(std::move(out)));
}

std::string unlineTakes(const std::string& body, const TempoMap& m) {
  if (!m.on()) return body;
  static const std::string key = "\"beat\":";
  std::string o;
  size_t i = 0;
  for (;;) {
    const size_t k = body.find(key, i);
    if (k == std::string::npos) return o + body.substr(i);
    const char* s = body.c_str() + k + key.size();
    char* e = nullptr;
    const double w = std::strtod(s, &e);
    o += body.substr(i, k + key.size() - i);
    if (e != s) fm::json::writeNumber(o, m.unline(w));
    i = k + key.size() + size_t(e - s);
  }
}

// ============================================================================================ the song's side

TempoMap tempoOf(const Value& S, double bpm) {
  std::vector<TempoPt> t;
  Value T = S.get("tempo");
  for (size_t i = 0; i < T.size(); ++i) {
    Value q = T.at(i);
    TempoPt p;
    p.b = num(q.get("b"));
    p.bpm = std::clamp(num(q.get("bpm"), 0), 0.0, 999.0);
    p.ramp = q.get("ramp").isBool() && q.get("ramp").boolean();
    if (p.bpm >= 1) t.push_back(p);
  }
  Value r0 = S.get("tempoRamp0");
  TempoMap m;
  m.set(bpm, r0.isBool() && r0.boolean(), std::move(t));
  return m;
}

SigMap sigsOf(const Value& S) {
  std::vector<SigPt> g;
  Value G = S.get("sigs");
  for (size_t i = 0; i < G.size(); ++i) {
    Value q = G.at(i);
    g.push_back(SigPt{num(q.get("b")), (int)std::clamp(num(q.get("n")), 0.0, 64.0), (int)std::clamp(num(q.get("d")), 0.0, 64.0), 0});
  }
  SigMap m;
  m.set((int)std::clamp(num(S.get("sigN"), 4), 1.0, 64.0), (int)std::clamp(num(S.get("sigD"), 4), 1.0, 64.0), std::move(g));
  return m;
}

void Song::readTempo() {
  const Value& S = value();
  tempo = tempoOf(S, bpm);
  sigs = sigsOf(S);
  Value K = S.get("skipR");
  skipA = num(K.get("a"));
  skipB = num(K.get("b"));
  if (!(skipB > skipA)) skipA = skipB = 0;
}

bool Song::setTempoMap(const std::vector<TempoPt>& L, bool live, const char* label) {
  if (L.empty()) return false;
  std::vector<Value> out;
  for (size_t i = 1; i < L.size(); ++i) {
    fm::ObjBuilder o;
    o.set(fm::key("b"), N(r6(L[i].b)));
    o.set(fm::key("bpm"), N(std::clamp(r6(L[i].bpm), 20.0, 999.0)));
    o.set(fm::key("ramp"), Value::boolean(L[i].ramp));
    out.push_back(o.build());
  }
  fm::Tx t = tx(label, live);
  t.set({fm::Seg::key(fm::key("bpm"))}, N(std::clamp(r6(L[0].bpm), 20.0, 999.0)));
  t.set({fm::Seg::key(fm::key("tempoRamp0"))}, Value::boolean(L[0].ramp));
  t.set({fm::Seg::key(fm::key("tempo"))}, fm::makeArr(std::move(out)));
  return done(t, live);
}

bool Song::setSigMap(const std::vector<SigPt>& L, bool live, const char* label) {
  if (L.empty()) return false;
  std::vector<Value> out;
  for (size_t i = 1; i < L.size(); ++i) {
    fm::ObjBuilder o;
    o.set(fm::key("b"), N(r6(L[i].b)));
    o.set(fm::key("n"), N(L[i].n));
    o.set(fm::key("d"), N(L[i].d));
    out.push_back(o.build());
  }
  fm::Tx t = tx(label, live);
  t.set({fm::Seg::key(fm::key("sigN"))}, N(L[0].n));
  t.set({fm::Seg::key(fm::key("sigD"))}, N(L[0].d));
  t.set({fm::Seg::key(fm::key("sigs"))}, fm::makeArr(std::move(out)));
  return done(t, live);
}

bool Song::addSig(double beat, int n, int d) {
  const double b = sigs.nearestBar(beat);
  std::vector<SigPt> L = sigs.list;
  if (b <= 1e-6) { L[0].n = n; L[0].d = d; }
  else {
    L.erase(std::remove_if(L.begin() + 1, L.end(), [&](const SigPt& q) { return std::fabs(q.b - b) < 1e-6; }), L.end());
    L.push_back(SigPt{b, n, d, 0});
    std::stable_sort(L.begin() + 1, L.end(), [](const SigPt& x, const SigPt& y) { return x.b < y.b; });
  }
  return setSigMap(L, false, "Time signature");
}

bool Song::setSkip(double a, double b) {
  fm::Tx t = tx(b > a ? "Skip part" : "Play the skipped part", false);
  if (b > a) {
    fm::ObjBuilder o;
    o.set(fm::key("a"), N(r6(std::max(0.0, a))));
    o.set(fm::key("b"), N(r6(b)));
    t.set({fm::Seg::key(fm::key("skipR"))}, o.build());
  } else {
    if (!(skipB > skipA)) return false;
    t.erase({}, fm::key("skipR"));
  }
  return done(t, false);
}

}  // namespace fn::song
