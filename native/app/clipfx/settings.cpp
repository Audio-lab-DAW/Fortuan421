// Fortuan Native (task NGP clipfx): see settings.h.
#include "clipfx/settings.h"

#include <algorithm>
#include <cmath>

#include "clipfx/audio.h"
#include "edits.h"
#include "json.h"

namespace fn::clipfx {
using fm::Value;

namespace {
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
bool on(const Value& v) { return v.isBool() ? v.boolean() : num(v) != 0; }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
Value N(double d) { return Value::num(d); }
}  // namespace

ClipJob parseClip(const Value& c, double bpm, const song::TempoMap* tempo, const song::SigMap* sigs) {
  ClipJob j;
  j.start = num(c.get("start"));
  if (tempo) j.tempo = *tempo;
  if (sigs) j.bar = sigs->at(j.start).barLen();
  j.clip = c;
  j.bpm = bpm > 0 ? bpm : 120;
  j.clipId = text(c.get("id"));
  j.buf = text(c.get("buf"));
  j.name = text(c.get("name"));
  j.off = std::max(0.0, num(c.get("off")));
  j.len = std::max(1 / 16.0, num(c.get("len"), 4));
  j.dur = num(c.get("dur"));
  j.gain = num(c.get("gain"));
  j.fi = num(c.get("fi")); j.fo = num(c.get("fo"));
  j.fic = num(c.get("fic")); j.foc = num(c.get("foc"));
  j.fis = on(c.get("fis")); j.fos = on(c.get("fos"));
  Value cd = c.get("cd");
  j.st = num(cd.get("st")); j.ct = num(cd.get("ct")); j.fm = num(cd.get("fm"));
  j.rev = on(cd.get("rev")); j.pol = on(cd.get("pol")); j.mono = on(cd.get("mono")); j.swap = on(cd.get("swap"));
  Value gl = cd.get("gl");
  for (size_t i = 0; i < gl.size(); ++i) j.gl.push_back({num(gl.at(i).get("x")), num(gl.at(i).get("v")), num(gl.at(i).get("c"))});
  std::sort(j.gl.begin(), j.gl.end(), [](const GainPt& a, const GainPt& b) { return a.x < b.x; });
  Value fx = cd.get("fx");
  for (size_t i = 0; i < fx.size(); ++i) {
    Value f = fx.at(i);
    FxSpec s;
    s.id = text(f.get("id"));
    s.type = text(f.get("type"));
    s.on = !f.get("on").isBool() || on(f.get("on"));
    if (const fm::ObjRep* o = f.get("p").obj())
      for (uint32_t k = 0; k < o->size(); ++k) s.p.push_back({fm::Keys::get().text(o->keyAt(k)), num(o->valAt(k))});
    j.fx.push_back(std::move(s));
  }
  j.tail = std::clamp(num(cd.get("tail")), 0.0, 32.0);
  j.ring = std::clamp(num(cd.get("ring")), 0.0, j.len);
  Value sl = cd.get("sl");
  if (sl.isObj()) {
    j.sl.on = on(sl.get("on"));
    std::string by = text(sl.get("by"));
    if (by == "grid" || by == "bars" || by == "equal" || by == "hits") j.sl.by = by;
    j.sl.gr = std::clamp(num(sl.get("gr"), 1), 1 / 16.0, 16.0);
    j.sl.n = std::clamp((int)num(sl.get("n"), j.sl.by == "equal" ? 8 : 1), 1, 32);
    j.sl.seed = (int)num(sl.get("seed"), 1);
    j.sl.amt = std::clamp(num(sl.get("amt")), 0.0, 1.0);
    Value P = sl.get("p");
    for (size_t i = 0; i < P.size(); ++i) {
      Value q = P.at(i);
      SlicePad d;
      d.i = (int)num(q.get("i"), (double)i);
      d.r = on(q.get("r")); d.m = on(q.get("m"));
      d.x = std::clamp((int)num(q.get("x"), 1), 1, 4);
      d.st = std::clamp(num(q.get("st")), -24.0, 24.0);
      d.g = std::clamp(num(q.get("g")), -60.0, 12.0);
      j.sl.p.push_back(d);
    }
  }
  Value W = c.get("warp");
  if (W.isObj()) {
    j.warp.on = on(W.get("on"));
    j.warp.mode = W.get("mode").isStr() ? text(W.get("mode")) : "beats";
    Value P = W.get("pts");
    for (size_t i = 0; i < P.size(); ++i) j.warp.pts.push_back({num(P.at(i).get("s")), num(P.at(i).get("b"))});
    std::sort(j.warp.pts.begin(), j.warp.pts.end());
    if (j.warp.pts.size() < 2) j.warp.on = false;
  }
  return j;
}

bool builtinActive(const ClipJob& j) {
  // warp alone is rendered by the arrangement (stage 7b, Song::warpWav); with any device on, the render warps too
  return j.st != 0 || j.ct != 0 || j.fm != 0 || j.rev || j.pol || j.mono || j.swap || !j.gl.empty() || j.fxOn() || j.sl.on;
}

std::string tempoKey(const ClipJob& j) {
  if (!j.tempo.on()) return "";
  const double a = j.warp.on ? j.start - j.off : j.start, z = j.start + j.len + j.tail;  // what the render's length and place depend on
  const std::vector<song::TempoPt>& P = j.tempo.pts;
  std::string k = "|t" + fm::json::toText(N(j.tempo.bpmAt(a)));
  if (j.warp.on) k += fm::json::toText(N(j.off));
  for (size_t i = 0; i < P.size(); ++i) {
    const bool glide = P[i].ramp && i + 1 < P.size();
    if (P[i].b > a && P[i].b < z) k += "," + fm::json::toText(N(P[i].b - a)) + ":" + fm::json::toText(N(P[i].bpm));
    if (glide && P[i].b < z && P[i + 1].b > a) k += "r" + fm::json::toText(N(P[i + 1].b - a)) + ":" + fm::json::toText(N(P[i + 1].bpm));
  }
  return k;
}
std::string renderKey(const ClipJob& j) {
  std::string k = j.buf + "|" + fm::json::toText(N(j.off)) + "|" + fm::json::toText(N(j.len)) + "|" + fm::json::toText(j.clip.get("cd"));
  if (j.warp.on) k += "|w" + fm::json::toText(j.clip.get("warp")) + "|" + fm::json::toText(N(j.bpm));
  else if (!j.gl.empty() || j.sl.on || j.tail > 0 || j.fxOn()) k += "|" + fm::json::toText(N(j.bpm));  // beats -> seconds
  k += tempoKey(j);
  if (j.sl.on && j.sl.by == "bars" && j.bar != 4) k += "|b" + fm::json::toText(N(j.bar));
  return hashHex(k);
}

Value gainLineValue(const std::vector<GainPt>& pts) {
  std::vector<Value> a;
  for (const GainPt& p : pts) {
    fm::ObjBuilder o;
    o.set(fm::key("x"), N(std::round(p.x * 1e5) / 1e5));
    o.set(fm::key("v"), N(std::round(std::clamp(p.v, -60.0, 12.0) * 100) / 100));
    if (p.c != 0) o.set(fm::key("c"), N(p.c));
    a.push_back(o.build());
  }
  return fm::makeArr(std::move(a));
}

Value fxValue(const std::vector<FxSpec>& fx) {
  std::vector<Value> a;
  for (const FxSpec& f : fx) {
    fm::ObjBuilder o, p;
    o.set(fm::key("id"), Value::str(f.id.empty() ? fm::edits::newId() : f.id));
    o.set(fm::key("type"), Value::str(f.type));
    o.set(fm::key("on"), Value::boolean(f.on));
    for (auto& q : f.p) p.set(fm::key(q.first), N(q.second));
    o.set(fm::key("p"), p.build());
    a.push_back(o.build());
  }
  return fm::makeArr(std::move(a));
}

Value sliceValue(const SliceSet& s) {
  fm::ObjBuilder o;
  o.set(fm::key("on"), Value::boolean(s.on));
  o.set(fm::key("by"), Value::str(s.by));
  o.set(fm::key("gr"), N(s.gr));
  o.set(fm::key("n"), N(s.n));
  std::vector<Value> P;
  for (const SlicePad& d : s.p) {
    fm::ObjBuilder q;
    q.set(fm::key("i"), N(d.i));
    if (d.r) q.set(fm::key("r"), Value::boolean(true));
    if (d.m) q.set(fm::key("m"), Value::boolean(true));
    if (d.x > 1) q.set(fm::key("x"), N(d.x));
    if (d.st != 0) q.set(fm::key("st"), N(d.st));
    if (d.g != 0) q.set(fm::key("g"), N(d.g));
    P.push_back(q.build());
  }
  o.set(fm::key("p"), fm::makeArr(std::move(P)));
  o.set(fm::key("seed"), N(s.seed));
  o.set(fm::key("amt"), N(s.amt));
  return o.build();
}

const std::vector<std::pair<std::string, std::string>>& fxTypes() {
  static const std::vector<std::pair<std::string, std::string>> t = {{"eq", "EQ"}, {"comp", "Compressor"}, {"reverb", "Reverb"}, {"delay", "Delay"},
                                                                       {"drive", "Drive"}, {"filter", "Filter"}, {"tdelay", "Timeless delay"}, {"blur", "Blur"}};
  return t;
}

FxSpec makeFx(const std::string& type) {
  FxSpec f;
  f.id = fm::edits::newId();
  f.type = type;
  if (type == "eq") f.p = {{"lo", 0}, {"mid", 0}, {"mf", 1000}, {"hi", 0}};
  else if (type == "comp") f.p = {{"thr", -18}, {"ratio", 4}, {"att", 10}, {"rel", 120}, {"mk", 0}};
  else if (type == "reverb") f.p = {{"size", 0.6}, {"damp", 0.4}, {"mix", 0.3}};
  else if (type == "delay") f.p = {{"time", 0.75}, {"fb", 0.35}, {"mix", 0.3}};
  else if (type == "drive") f.p = {{"drive", 30}, {"mix", 100}};
  else if (type == "filter") f.p = {{"freq", 2500}, {"q", 1}};
  else if (type == "tdelay") f.p = {{"time", 1.5}, {"fb", 45}, {"mix", 28}, {"lowcut", 180}, {"highcut", 4500}, {"drive", 35}, {"wow", 30}, {"rate", 0.6}, {"width", 60}, {"ping", 0}};
  else if (type == "blur") f.p = {{"size", 0.35}, {"blur", 70}, {"hold", 40}, {"tone", 5000}, {"mix", 40}};
  return f;
}

}  // namespace fn::clipfx
