// Fortuan Native: see silence.h.
#include "clipfx/silence.h"

#include <algorithm>
#include <cmath>

#include "clipfx/pipeline.h"
#include "clipfx/pitch.h"
#include "edits.h"

namespace fn::clipfx {
using fm::Value;

namespace {
constexpr double kFloor = -72;
Value N(double d) { return Value::num(d); }
Value with(const Value& v, const char* k, Value x) { return fm::objWith(v, fm::key(k), std::move(x)); }
double dbOf(float g) { return 20 * std::log10(std::max((double)g, 1e-5)); }
}  // namespace

SilenceOpts silenceFor(Kind k) {
  SilenceOpts o;
  switch (k) {
    case Kind::Vocals: break;
    case Kind::Drums: o.gap = 0.1; o.pre = 0.004; o.post = 0.18; o.fade = 0.006; o.min = 0.01; o.hyst = 2; break;
    case Kind::Speech: o.gap = 0.45; o.pre = 0.08; o.post = 0.2; o.fade = 0.02; o.min = 0.12; o.hyst = 6; break;
    case Kind::Instrument: o.gap = 0.4; o.pre = 0.02; o.post = 0.35; o.fade = 0.02; o.min = 0.05; o.hyst = 10; break;
  }
  return o;
}

bool usedPart(ClipModel& m, const Value& c, Buf& out) {
  auto src = m.source(c.get("buf").isStr() ? std::string(c.get("buf").str()) : std::string());
  if (!src) return false;
  const ClipJob j = m.job(c);
  Buf w;
  if (j.warp.on) w = warpRender(*src, j);
  const Buf& b = j.warp.on ? w : *src;
  out = b.slice((size_t)std::llround(j.offSec() * b.sr), (size_t)std::llround(j.lenSec() * b.sr));
  return true;
}

Loud loudOf(const Buf& a) {
  Loud c;
  const size_t F = std::max<size_t>(1, (size_t)std::lround(a.sr * .001));
  c.block = (double)F / a.sr;
  c.seconds = (double)a.frames() / a.sr;
  c.peak.assign((a.frames() + F - 1) / F, 0.f);
  for (auto& ch : a.ch) for (size_t i = 0; i < ch.size(); ++i) c.peak[i / F] = std::max(c.peak[i / F], std::fabs(ch[i]));
  return c;
}
float Loud::top(double a, double b) const {
  const size_t from = (size_t)std::max(0.0, a / block), to = std::max(from + 1, (size_t)std::max(0.0, b / block));
  float m = 0;
  for (size_t i = from; i < to && i < peak.size(); ++i) m = std::max(m, peak[i]);
  return m;
}

std::vector<Span> silenceFind(const Loud& c, const SilenceOpts& o) {
  const float hi = (float)dbToGain(o.thrDb), lo = (float)dbToGain(o.thrDb - o.hyst);
  const int n = (int)c.peak.size(), gap = std::max(1, (int)std::lround(o.gap / c.block));
  std::vector<std::pair<double, double>> r;
  auto add = [&](int from, int to) {
    if ((to - from) * c.block < o.min) return;
    const double s = std::max(0.0, from * c.block - o.pre), e = std::min(c.seconds, to * c.block + o.post);
    if (!r.empty() && s <= r.back().second) r.back().second = std::max(r.back().second, e);
    else r.push_back({s, e});
  };
  int from = -1, last = 0;
  for (int i = 0; i < n; ++i) {
    const float p = c.peak[(size_t)i];
    if (from < 0) { if (p >= hi) { from = i; last = i + 1; } }
    else if (p >= lo) last = i + 1;
    else if (i - last > gap) { add(from, last); from = -1; }
  }
  if (from >= 0) add(from, last);
  std::vector<Span> q;
  double at = 0;
  for (auto& [a, b] : r) {
    if (a > at) q.push_back({at, a, false});
    q.push_back({a, b, true});
    at = b;
  }
  if (at < c.seconds) q.push_back({at, c.seconds, false});
  return q;
}

std::vector<Span> silenceMade(std::vector<Span> q, const std::vector<double>& hand, Silence what) {
  for (Span& s : q) if (std::count_if(hand.begin(), hand.end(), [&](double t) { return t >= s.a && t < s.b; }) % 2) s.keep = !s.keep;
  if (what == Silence::Swap) for (Span& s : q) s.keep = !s.keep;
  if (what == Silence::Ends) {
    size_t a = 0, b = q.size();
    while (a < b && !q[a].keep) ++a;
    while (b > a && !q[b - 1].keep) --b;
    for (size_t i = 0; i < q.size(); ++i) q[i].keep = i >= a && i < b;
  }
  std::vector<Span> m;
  for (const Span& s : q) {
    if (!m.empty() && m.back().keep == s.keep) m.back().b = s.b;
    else m.push_back(s);
  }
  return m;
}

double silenceThreshold(const Loud& c, Kind k) {
  if (c.peak.empty()) return -45;
  if (k == Kind::Drums) return std::clamp(std::round(dbOf(*std::max_element(c.peak.begin(), c.peak.end())) - 16), -66.0, -6.0);
  std::vector<double> h(73, 0);
  double n = 0, s = 0;
  for (size_t i = 0; i < c.peak.size(); i += 10) {
    float m = 0;
    for (size_t q = i; q < i + 10 && q < c.peak.size(); ++q) m = std::max(m, c.peak[q]);
    if (m < 1e-5f) continue;  // no sound at all says nothing about where the quiet of the room ends
    ++h[(size_t)std::clamp((int)std::lround(dbOf(m) - kFloor), 0, 72)];
  }
  for (size_t i = 0; i < h.size(); ++i) { n += h[i]; s += (double)i * h[i]; }
  if (n < 1) return -45;
  double w = 0, q = 0, best = -1;
  int at = 30;
  for (int i = 0; i < 73; ++i) {
    w += h[(size_t)i];
    q += i * h[(size_t)i];
    if (w <= 0 || w >= n) continue;
    const double d = q / w - (s - q) / (n - w), z = w * (n - w) * d * d;
    if (z > best + 1e-9) { best = z; at = i; }
  }
  return std::clamp(at + kFloor + 1, -66.0, -6.0);
}

SilencePlan silencePlan(const Value& clip, const ClipJob& j, const std::string& track, const std::vector<Span>& made, const SilenceOpts& o, Silence what,
                        std::vector<std::string>& ids) {
  SilencePlan P;
  const double len = clip.get("len").isNum() ? clip.get("len").num() : 4, all = j.lenSec();
  const std::string id = clip.get("id").isStr() ? std::string(clip.get("id").str()) : std::string();
  for (const Span& s : made) {
    if (s.keep) ++P.stay;
    else P.gone += s.b - s.a;
  }
  auto whole = [&] { P.parts = {{id, 0, all, 0, true}}; };
  if (P.gone <= 1e-6 || !P.stay) { whole(); return P; }
  auto beat = [&](double sec) { const double b = j.beatsAt(sec); return b < .01 ? 0.0 : b > len - .01 ? len : b; };

  if (what == Silence::Quiet) {  // the clip stays whole: its gain line goes down over the pauses, on top of the line it has
    whole();
    const Value cd = clip.get("cd").isObj() ? clip.get("cd") : fm::emptyObj();
    const std::vector<GainPt> was = j.gl;
    std::vector<std::pair<double, double>> down;  // seconds, how far down (0..1)
    auto dot = [&](double t, double k) { down.push_back({std::clamp(t, 0.0, all), k}); };
    for (size_t i = 0; i < made.size(); ++i) {
      if (made[i].keep) continue;
      const double f = std::min(o.fade, (made[i].b - made[i].a) / 2);
      if (i) { dot(made[i].a, 0); dot(made[i].a + f, 1); } else dot(0, 1);
      if (i + 1 < made.size()) { dot(made[i].b - f, 1); dot(made[i].b, 0); } else dot(all, 1);
    }
    if (down.front().first > 0) down.insert(down.begin(), {0, 0});
    if (down.back().first < all) down.push_back({all, 0});
    const double off = j.off;
    auto depth = [&](double t) {
      for (size_t i = 1; i < down.size(); ++i)
        if (t <= down[i].first) { const double d = down[i].first - down[i - 1].first; return d < 1e-9 ? down[i].second : down[i - 1].second + (down[i].second - down[i - 1].second) * (t - down[i - 1].first) / d; }
      return down.back().second;
    };
    std::vector<GainPt> g;
    for (const auto& [t, k] : down) { const double x = off + j.beatsAt(t); g.push_back({x, std::max(-60.0, (was.empty() ? 0 : gainLineAt(was, x)) - o.down * k), 0}); }
    for (const GainPt& p : was) {
      const double t = j.secAt(p.x - off);
      const bool in = p.x > off && p.x < off + len;
      g.push_back({p.x, in ? std::max(-60.0, p.v - o.down * depth(t)) : p.v, p.c});
    }
    std::stable_sort(g.begin(), g.end(), [](const GainPt& a, const GainPt& b) { return a.x < b.x; });
    P.now = {with(clip, "cd", with(cd, "gl", gainLineValue(g)))};
    return P;
  }

  std::vector<std::pair<double, double>> cut;
  std::vector<bool> keep;
  for (const Span& s : made) {
    if (!s.keep && what != Silence::Split) continue;
    const double a = beat(s.a), b = beat(s.b);
    if (b - a < 1e-4) continue;
    cut.push_back({a, b});
    keep.push_back(s.keep);
  }
  P.now = song::Song::partsOf(clip, cut, j.tempo);
  if (P.now.size() != cut.size()) { P.now.clear(); whole(); return P; }
  while (ids.size() < P.now.size()) ids.push_back(ids.empty() ? id : fm::edits::newId());
  double put = 0;  // Close gaps: where the next part goes, seconds from the clip's start
  for (size_t i = 0; i < cut.size(); ++i) {
    const auto [a, b] = cut[i];
    const double sa = j.secAt(a), sb = j.secAt(b), sec = sb - sa;
    Value v = with(P.now[i], "id", Value::str(ids[i]));
    double at = sa, l = b - a;
    if (what == Silence::Close) {
      if (i) put += std::min(o.leave, sa - j.secAt(cut[i - 1].second));
      at = put;
      const double from = j.beatsAt(at);
      if (!j.warp.on && j.tempo.on()) l = j.beatsAt(at + sec) - from;  // a recording that is not warped keeps its seconds
      put = j.secAt(from + l);
      v = with(with(v, "start", N(j.start + from)), "len", N(l));
      if (std::fabs(at - sa) > 1e-9) P.moved.push_back({track, j.start + a, j.start + b, j.start + from});
    }
    if (what != Silence::Split) {  // a short fade at every cut; the clip's own ends keep theirs
      const double from = j.beatsAt(at), f = std::min(o.fade, sec / 2);
      if (a > 1e-9) v = with(v, "fi", N(j.beatsAt(at + f) - from));
      if (b < len - 1e-9) v = with(v, "fo", N(from + l - j.beatsAt(std::max(0.0, j.secAt(from + l) - f))));
    }
    P.now[i] = v;
    P.parts.push_back({ids[i], sa, sb, at, (bool)keep[i]});
  }
  if (what == Silence::Close && !P.moved.empty()) P.cleared.push_back({track, j.start + j.beatsAt(put), j.start + len, 0});
  return P;
}

}  // namespace fn::clipfx
