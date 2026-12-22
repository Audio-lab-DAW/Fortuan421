// Fortuan Native (task NGP clipfx): see tools.h.
#include "clipfx/tools.h"

#include <algorithm>
#include <cmath>

#include "clipfx/pipeline.h"
#include "edits.h"

namespace fn::clipfx {
using fm::Value;

namespace {
Value N(double d) { return Value::num(d); }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
Value gChain;
}  // namespace

bool setCd(ClipModel& m, const std::string& id, const KeyEdits& keys, const char* label, bool live) {
  Value c = m.clip(id);
  if (!c.isObj()) return false;
  Value cd = c.get("cd").isObj() ? c.get("cd") : fm::emptyObj();
  for (auto& [k, v] : keys) cd = v.isNull() ? fm::objWithout(cd, fm::key(k)) : fm::objWith(cd, fm::key(k), v);
  return m.setClip(id, {{"cd", cd}}, label, live);
}

std::vector<std::pair<double, double>> soundRegions(const Buf& a, const StripOpts& o) {
  std::vector<std::pair<double, double>> r;
  const size_t N = a.frames();
  if (!N) return r;
  const size_t F = std::max<size_t>(1, (size_t)(a.sr * 0.005));
  const float thr = (float)dbToGain(o.thrDb);
  double start = -1, lastLoud = -1;
  for (size_t i = 0; i < N; i += F) {
    float pk = 0;
    for (auto& c : a.ch) for (size_t k = i; k < std::min(N, i + F); ++k) pk = std::max(pk, std::fabs(c[k]));
    double t = i / a.sr;
    if (pk >= thr) {
      if (start < 0) start = t;
      lastLoud = t + F / a.sr;
    } else if (start >= 0 && t - lastLoud >= o.minSilence) {
      r.push_back({start, lastLoud});
      start = -1;
    }
  }
  if (start >= 0) r.push_back({start, std::min(lastLoud, N / a.sr)});
  std::vector<std::pair<double, double>> out;
  for (auto& [s, e] : r) {
    if (e - s < o.minSound) continue;
    out.push_back({std::max(0.0, s - o.pad), std::min(N / a.sr, e + o.pad)});
  }
  return out;
}

namespace {
// the clip's used part of its recording (no devices): what Strip silence looks at
bool usedPart(ClipModel& m, const Value& c, Buf& out) {
  auto src = m.source(text(c.get("buf")));
  if (!src) return false;
  double spb = 60.0 / m.bpm(), off = c.get("off").num(), len = c.get("len").isNum() ? c.get("len").num() : 4;
  out = src->slice((size_t)std::llround(off * spb * src->sr), (size_t)std::llround(len * spb * src->sr));
  return true;
}
}  // namespace

int stripPreview(ClipModel& m, const std::string& id, const StripOpts& o) {
  Buf a;
  if (!usedPart(m, m.clip(id), a)) return 0;
  return (int)soundRegions(a, o).size();
}

bool stripSilence(ClipModel& m, const std::string& id, const StripOpts& o) {
  Value c = m.clip(id);
  Buf a;
  if (!usedPart(m, c, a)) return false;
  auto rs = soundRegions(a, o);
  if (rs.empty()) return false;
  const double spb = 60.0 / m.bpm(), st = c.get("start").num(), off = c.get("off").num();
  std::vector<Value> out;
  for (size_t i = 0; i < rs.size(); ++i) {
    double b0 = rs[i].first / spb, b1 = rs[i].second / spb;
    Value k = c;
    k = fm::objWith(k, fm::key("id"), Value::str(i == 0 ? id : fm::edits::newId()));
    k = fm::objWith(k, fm::key("start"), N(st + b0));
    k = fm::objWith(k, fm::key("off"), N(off + b0));
    k = fm::objWith(k, fm::key("len"), N(std::max(1 / 64.0, b1 - b0)));
    k = fm::objWith(k, fm::key("fi"), N(std::min(o.pad / spb, (b1 - b0) / 4)));
    k = fm::objWith(k, fm::key("fo"), N(std::min(o.pad / spb, (b1 - b0) / 4)));
    k = fm::objWithout(fm::objWithout(k, fm::key("rg")), fm::key("rgL"));
    k = fm::objWithout(k, fm::key("env"));
    out.push_back(k);
  }
  return m.replaceClips({id}, out, "Strip silence");
}

double fadeShape(double u, double curve, bool s) {
  u = std::clamp(u, 0.0, 1.0);
  double x = s ? 0.5 - 0.5 * std::cos(kPi * u) : u;
  return std::pow(x, std::pow(4.0, -curve));
}

Buf clipSound(ClipModel& m, const std::string& id, bool withLevel) {
  Value c = m.clip(id);
  ClipJob j = parseClip(c, m.bpm());
  auto src = m.source(j.buf);
  if (!src) return {};
  Buf x;
  if (needsRender(j) || j.warp.on) x = renderClip(j, *src);
  else x = src->slice((size_t)std::llround(j.off * j.spb() * src->sr), (size_t)std::llround(j.len * j.spb() * src->sr));
  if (withLevel) {
    const double g = dbToGain(j.gain), sr = x.sr, fi = j.fi * j.spb() * sr, fo = j.fo * j.spb() * sr;
    const double L = j.len * j.spb() * sr;
    x.resize((size_t)std::llround(L));  // the clip's length (a Clip FX tail past it is not heard)
    for (size_t i = 0; i < x.frames(); ++i) {
      double w = 1;
      if (fi > 0 && i < fi) w = fadeShape(i / fi, j.fic, j.fis);
      if (fo > 0 && i > L - fo) w = std::min(w, fadeShape((L - i) / fo, j.foc, j.fos));
      for (auto& ch : x.ch) ch[i] *= (float)(w * g);
    }
  }
  return x;
}

namespace {
Value bounced(const Value& c, const std::string& buf, double start, double len, double seconds, bool level) {
  Value k = c;
  k = fm::objWith(k, fm::key("buf"), Value::str(buf));
  k = fm::objWith(k, fm::key("start"), N(start));
  k = fm::objWith(k, fm::key("len"), N(len));
  k = fm::objWith(k, fm::key("off"), N(0));
  k = fm::objWith(k, fm::key("dur"), N(seconds));
  for (const char* key : {"cd", "warp", "rg", "rgL", "cdu"}) k = fm::objWithout(k, fm::key(key));
  if (level) for (const char* key : {"gain", "fi", "fo", "fic", "foc", "fis", "fos"}) k = fm::objWithout(k, fm::key(key));
  return k;
}
const char* const kBaked[] = {"buf", "dur", "off", "cd", "warp"};                               // what c.cdu always kept
const char* const kLevel[] = {"gain", "fi", "fo", "fic", "foc", "fis", "fos"};  // and since 1.803
}  // namespace

int bounce(ClipModel& m, const std::vector<std::string>& ids, const std::string& dir, const BounceOpts& o) {
  if (ids.empty()) return 0;
  if (!o.one) {
    int n = 0;
    for (const std::string& id : ids) {
      Value c = m.clip(id);
      if (!c.isObj() || c.get("notes").isArr()) continue;
      Buf x = clipSound(m, id, o.level);
      if (!x.frames()) continue;
      std::string buf = "bnc" + fm::edits::newId(), file = dir + "/" + buf + ".wav";
      if (!m.addAudio(buf, file, x)) continue;
      fm::ObjBuilder u;  // what it was, for Bring back the original
      if (o.level) u.set(fm::key("v"), N(2));
      for (const char* key : kBaked) if (c.find(key)) u.set(fm::key(key), c.get(key));
      if (o.level) for (const char* key : kLevel) if (c.find(key)) u.set(fm::key(key), c.get(key));
      Value k = bounced(c, buf, c.get("start").num(), c.get("len").num(), x.seconds(), o.level);
      k = fm::objWith(k, fm::key("cdu"), u.build());
      if (m.replaceClips({id}, {k}, "Bounce")) ++n;
    }
    return n;
  }
  // one clip: the clips of a track, laid where they play, mixed into one
  std::vector<Value> cs;
  for (const std::string& id : ids) { Value c = m.clip(id); if (c.isObj() && !c.get("notes").isArr()) cs.push_back(c); }
  if (cs.empty()) return 0;
  std::sort(cs.begin(), cs.end(), [](const Value& p, const Value& q) { return p.get("start").num() < q.get("start").num(); });
  double a = 1e18, b = -1e18;
  for (const Value& c : cs) { a = std::min(a, c.get("start").num()); b = std::max(b, c.get("start").num() + c.get("len").num()); }
  const double spb = 60.0 / m.bpm();
  Buf mix;
  std::vector<std::string> used;
  for (const Value& c : cs) {
    std::string id = text(c.get("id"));
    Buf x = clipSound(m, id, true);
    if (!x.frames()) continue;
    if (mix.ch.empty()) { mix.sr = x.sr; mix.ch.assign(2, std::vector<float>((size_t)std::llround((b - a) * spb * x.sr), 0.f)); }
    x.stereo();
    const double at = (c.get("start").num() - a) * spb * mix.sr, step = x.sr / mix.sr;  // recordings may have different rates
    const size_t at0 = (size_t)std::llround(at), n = (size_t)(x.frames() / step);
    for (int ch = 0; ch < 2; ++ch)
      for (size_t i = 0; i < n && at0 + i < mix.frames(); ++i) {
        const double q = i * step;
        const size_t k = (size_t)q;
        const float f = (float)(q - (double)k), v0 = x.ch[ch][k], v1 = k + 1 < x.frames() ? x.ch[ch][k + 1] : v0;
        mix.ch[ch][at0 + i] += v0 + (v1 - v0) * f;
      }
    used.push_back(id);
  }
  if (used.empty()) return 0;
  std::string buf = "bnc" + fm::edits::newId(), file = dir + "/" + buf + ".wav";
  if (!m.addAudio(buf, file, mix)) return 0;
  Value k = bounced(cs[0], buf, a, b - a, mix.seconds(), true);
  k = fm::objWithout(k, fm::key("env"));
  k = fm::objWith(k, fm::key("id"), Value::str(fm::edits::newId()));
  return m.replaceClips(used, {k}, "Bounce") ? 1 : 0;
}

bool commit(ClipModel& m, const std::string& id, const std::string& dir) {
  Value c = m.clip(id);
  return c.isObj() && needsRender(parseClip(c, m.bpm())) && bounce(m, {id}, dir, {false, false}) == 1;
}

bool unbounce(ClipModel& m, const std::string& id) {
  Value c = m.clip(id), u = c.get("cdu");
  if (!u.isObj()) return false;
  KeyEdits k;
  for (const char* key : kBaked) k.push_back({key, u.get(key)});
  if (u.get("v").num() >= 2) for (const char* key : kLevel) k.push_back({key, u.get(key)});
  // cut or trimmed since: the same part of the original
  for (auto& [key, v] : k) if (key == "off") v = N(u.get("off").num() + c.get("off").num());
  k.push_back({"cdu", Value()});
  return m.setClip(id, k, "Bring back the original");
}

void copyChain(ClipModel& m, const std::string& id) {
  Value fx = m.clip(id).get("cd").get("fx");
  gChain = fx.isArr() ? fx : fm::makeArr({});
}
bool hasChain() { return gChain.isArr() && gChain.size() > 0; }
bool pasteChain(ClipModel& m, const std::vector<std::string>& ids) {
  if (!hasChain()) return false;
  bool any = false;
  for (const std::string& id : ids) {
    // new ids for the pasted effects
    std::vector<Value> fx;
    for (size_t i = 0; i < gChain.size(); ++i) fx.push_back(fm::objWith(gChain.at(i), fm::key("id"), Value::str(fm::edits::newId())));
    any |= setCd(m, id, {{"fx", fm::makeArr(std::move(fx))}}, "Paste Clip FX");
  }
  return any;
}

}  // namespace fn::clipfx
