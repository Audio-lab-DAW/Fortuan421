// Fortuan Native (task NGP clipfx): see tools.h.
#include "clipfx/tools.h"

#include "../../dsp/al_level.h"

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
    for (auto& c : a.ch) pk = std::max(pk, al::dsp::peak(c.data() + i, std::min(N - i, F)));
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
  if (needsRender(j)) x = renderClip(j, *src);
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
Value bounced(const Value& c, const std::string& buf, double start, double len, double seconds, bool keepLevel) {
  Value k = c;
  k = fm::objWith(k, fm::key("buf"), Value::str(buf));
  k = fm::objWith(k, fm::key("start"), N(start));
  k = fm::objWith(k, fm::key("len"), N(len));
  k = fm::objWith(k, fm::key("off"), N(0));
  k = fm::objWith(k, fm::key("dur"), N(seconds));
  for (const char* key : {"cd", "warp", "rg", "rgL", "cdu"}) k = fm::objWithout(k, fm::key(key));
  if (!keepLevel) for (const char* key : {"gain", "fi", "fo", "fic", "foc", "fis", "fos", "env"}) k = fm::objWithout(k, fm::key(key));
  return k;
}
}  // namespace

int bounce(ClipModel& m, const std::vector<std::string>& ids, const std::string& dir, const BounceOpts& o) {
  if (ids.empty()) return 0;
  if (!o.consolidate) {
    int n = 0;
    for (const std::string& id : ids) {
      Value c = m.clip(id);
      if (!c.isObj() || c.get("notes").isArr()) continue;
      Buf x = clipSound(m, id, o.withLevel);
      if (!x.frames()) continue;
      std::string buf = "bnc" + fm::edits::newId(), file = dir + "/" + buf + ".wav";
      if (!m.addAudio(buf, file, x)) continue;
      Value k = bounced(c, buf, c.get("start").num(), c.get("len").num(), x.seconds(), !o.withLevel);
      if (m.replaceClips({id}, {k}, "Bounce in place")) ++n;
    }
    return n;
  }
  // consolidate: the clips of the first clip's track, laid where they play, mixed into one
  std::vector<Value> cs;
  for (const std::string& id : ids) { Value c = m.clip(id); if (c.isObj() && !c.get("notes").isArr()) cs.push_back(c); }
  if (cs.empty()) return 0;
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
    size_t at = (size_t)std::llround((c.get("start").num() - a) * spb * mix.sr);
    for (int ch = 0; ch < 2; ++ch)
      for (size_t i = 0; i < x.frames() && at + i < mix.frames(); ++i) mix.ch[ch][at + i] += x.ch[ch][i];
    used.push_back(id);
  }
  if (used.empty()) return 0;
  std::string buf = "bnc" + fm::edits::newId(), file = dir + "/" + buf + ".wav";
  if (!m.addAudio(buf, file, mix)) return 0;
  Value k = bounced(cs[0], buf, a, b - a, mix.seconds(), false);
  k = fm::objWith(k, fm::key("id"), Value::str(fm::edits::newId()));
  k = fm::objWith(k, fm::key("name"), Value::str("Consolidated"));
  return m.replaceClips(used, {k}, "Consolidate") ? 1 : 0;
}

bool commit(ClipModel& m, const std::string& id, const std::string& dir) {
  Value c = m.clip(id);
  ClipJob j = parseClip(c, m.bpm());
  if (!c.isObj() || !needsRender(j)) return false;
  Buf x = clipSound(m, id, false);
  if (!x.frames()) return false;
  std::string buf = "cmt" + fm::edits::newId(), file = dir + "/" + buf + ".wav";
  if (!m.addAudio(buf, file, x)) return false;
  fm::ObjBuilder u;
  for (const char* key : {"buf", "dur", "off", "cd", "warp"}) if (c.find(key)) u.set(fm::key(key), c.get(key));
  return m.setClip(id, {{"cdu", u.build()}, {"buf", Value::str(buf)}, {"dur", N(x.seconds())}, {"off", N(0)}, {"cd", Value()}, {"warp", Value()}}, "Commit clip devices");
}

bool uncommit(ClipModel& m, const std::string& id) {
  Value c = m.clip(id), u = c.get("cdu");
  if (!u.isObj()) return false;
  KeyEdits k;
  for (const char* key : {"buf", "dur", "off", "cd", "warp"}) k.push_back({key, u.get(key)});
  k.push_back({"cdu", Value()});
  return m.setClip(id, k, "Uncommit clip devices");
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
