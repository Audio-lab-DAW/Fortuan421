// Fortuan Native (task NGP clipfx): see tools.h.
#include "clipfx/tools.h"

#include "../../dsp/al_level.h"

#include <algorithm>
#include <cmath>

#include "clipfx/pipeline.h"
#include "clipfx/pitch.h"
#include "clipfx/settings.h"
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

namespace {
StripClip peaksOf(const Buf& a) {
  StripClip c;
  const size_t F = std::max<size_t>(1, (size_t)std::lround(a.sr * .001));
  c.block = F / a.sr;
  c.seconds = a.frames() / a.sr;
  c.peak.assign((a.frames() + F - 1) / F, 0.f);
  for (auto& ch : a.ch) for (size_t i = 0; i < ch.size(); ++i) c.peak[i / F] = std::max(c.peak[i / F], std::fabs(ch[i]));
  return c;
}
// the clip's used part of its recording, warped when it is (no devices): what Strip silence looks at
bool usedPart(ClipModel& m, const Value& c, Buf& out) {
  auto src = m.source(text(c.get("buf")));
  if (!src) return false;
  const ClipJob j = m.job(c);
  Buf w;
  if (j.warp.on) w = warpRender(*src, j);
  const Buf& b = j.warp.on ? w : *src;
  out = b.slice((size_t)std::llround(j.offSec() * b.sr), (size_t)std::llround(j.lenSec() * b.sr));
  return true;
}
}  // namespace

// as the page's cdmKeep: a silence of at least minSilence ends a part; the pads widen the parts, parts that meet are one
std::vector<std::pair<double, double>> stripKeep(const StripClip& c, const StripOpts& o) {
  const float thr = (float)dbToGain(o.thrDb);
  const int n = (int)c.peak.size(), gap = std::max(1, (int)std::lround(o.minSilence / c.block));
  std::vector<std::pair<double, double>> r;
  auto close = [&](int from, int to) {
    if ((to - from) * c.block < o.minSound) return;
    const double s = std::max(0.0, from * c.block - o.pad), e = std::min(c.seconds, to * c.block + o.padAfter);
    if (!r.empty() && s <= r.back().second) r.back().second = std::max(r.back().second, e);
    else r.push_back({s, e});
  };
  int from = -1, last = 0;
  for (int i = 0; i < n; ++i) {
    if (c.peak[(size_t)i] < thr) continue;
    if (from >= 0 && i - last > gap) { close(from, last); from = i; }
    if (from < 0) from = i;
    last = i + 1;
  }
  if (from >= 0) close(from, n - last >= gap ? last : n);
  return r;
}

std::vector<std::pair<double, double>> soundRegions(const Buf& a, const StripOpts& o) {
  if (!a.frames()) return {};
  return stripKeep(peaksOf(a), o);
}

std::vector<StripClip> stripRead(ClipModel& m, const std::vector<std::string>& ids) {
  std::vector<StripClip> r;
  for (const std::string& id : ids) {
    const Value v = m.clip(id);
    Buf a;
    if (!v.isObj() || v.get("notes").isArr() || !usedPart(m, v, a) || !a.frames()) continue;
    r.push_back(peaksOf(a));
    r.back().id = id;
  }
  return r;
}

StripResult stripApply(ClipModel& m, const std::vector<StripClip>& clips, const StripOpts& o) {
  StripResult R;
  std::vector<std::pair<std::string, std::vector<std::pair<double, double>>>> parts;
  for (const StripClip& c : clips) {
    const Value v = m.clip(c.id);
    const ClipJob j = m.job(v);
    const double len = v.get("len").isNum() ? v.get("len").num() : 4;
    const auto k = stripKeep(c, o);
    if (k.empty()) { R.allSilent = true; continue; }  // nothing over the threshold: the clip stays as it is
    std::vector<std::pair<double, double>> p;
    double at = 0;
    for (auto& [s, e] : k) {
      double a = j.beatsAt(s), b = j.beatsAt(e);
      if (a < .01) a = 0;
      if (b > len - .01) b = len;
      if (a > at) { ++R.cut; R.seconds += j.secAt(a) - j.secAt(at); }
      p.push_back({a, at = b});
    }
    if (at < len) { ++R.cut; R.seconds += j.secAt(len) - j.secAt(at); }
    if (p.size() > 1 || p[0].first > 0 || at < len) parts.push_back({c.id, p});
  }
  if (parts.empty()) return R;
  if (!m.keepParts(parts, "Strip silence")) R.cut = 0;
  return R;
}

int stripPreview(ClipModel& m, const std::string& id, const StripOpts& o) {
  const auto c = stripRead(m, {id});
  return c.empty() ? 0 : (int)stripKeep(c[0], o).size();
}
bool stripSilence(ClipModel& m, const std::string& id, const StripOpts& o) { return stripApply(m, stripRead(m, {id}), o).cut > 0; }

double fadeShape(double u, double curve, bool s) {
  u = std::clamp(u, 0.0, 1.0);
  double x = s ? 0.5 - 0.5 * std::cos(kPi * u) : u;
  return std::pow(x, std::pow(4.0, -curve));
}

Buf clipSound(ClipModel& m, const std::string& id, bool withLevel) {
  Value c = m.clip(id);
  ClipJob j = m.job(c);
  auto src = m.source(j.buf);
  if (!src) return {};
  Buf x;
  if (needsRender(j)) x = renderClip(j, *src);
  else x = src->slice((size_t)std::llround(j.offSec() * src->sr), (size_t)std::llround(j.lenSec() * src->sr));
  if (withLevel) {
    const double g = dbToGain(j.gain), sr = x.sr, fi = j.secAt(j.fi) * sr, fo = (j.lenSec() - j.secAt(j.len - j.fo)) * sr;
    const double L = j.lenSec() * sr;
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
  auto secs = [&, T = m.tempo()](double x, double y) { return T ? T->span(x, y) : (y - x) * 60.0 / m.bpm(); };
  Buf mix;
  std::vector<std::string> used;
  for (const Value& c : cs) {
    std::string id = text(c.get("id"));
    Buf x = clipSound(m, id, true);
    if (!x.frames()) continue;
    if (mix.ch.empty()) { mix.sr = x.sr; mix.ch.assign(2, std::vector<float>((size_t)std::llround(secs(a, b) * x.sr), 0.f)); }
    x.stereo();
    size_t at = (size_t)std::llround(secs(a, c.get("start").num()) * mix.sr);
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
  ClipJob j = m.job(c);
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
