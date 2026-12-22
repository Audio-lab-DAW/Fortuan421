// Fortuan Native (task NGP clipfx): see settings.h.
#include "clipfx/settings.h"

#include <algorithm>
#include <cmath>

#include "clipfx/audio.h"
#include "devices/song_link.h"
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
    s.p = f.get("p");
    if (s.id.empty()) s.id = "fx" + std::to_string(i);  // as the panels name an effect without an id
    upgradeOldFx(s, j.bpm);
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
  if (j.fxOn()) k += "|thal1";  // Clip FX rendered by the engine's devices (a cached render of the older effects is not reused)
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
    fm::ObjBuilder o;
    o.set(fm::key("id"), Value::str(f.id.empty() ? fm::edits::newId() : f.id));
    o.set(fm::key("type"), Value::str(f.type));
    o.set(fm::key("on"), Value::boolean(f.on));
    o.set(fm::key("p"), f.p.isObj() ? f.p : fm::ObjBuilder().build());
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
  if (const dev::DeviceDef* d = dev::Catalog::get().fx(type)) {
    dev::DeviceState s = dev::DeviceState::fresh(*d, f.id);
    // the choices start where the device's first preset has them (that is its default sound)
    if (!d->presets.empty())
      for (auto& [k, v] : d->presets[0].text) if (d->choice(k)) s.s[k] = v;
    f.p = dev::fxValue(Value(), s).get("p");
  }
  return f;
}

namespace {
// a delay time in beats: the note value's name when it is one (it follows the tempo), and the seconds
std::pair<const char*, double> syncOf(double beats, double bpm) {
  const char* sync = "free";
  for (auto& [n, b] : std::initializer_list<std::pair<const char*, double>>{{"1/2", 2}, {"1/4", 1}, {"1/4 dotted", 1.5}, {"1/8", 0.5}, {"1/8 dotted", 0.75}, {"1/16", 0.25}})
    if (std::fabs(beats - b) < 0.004) sync = n;
  return {sync, beats * 60 / (bpm > 0 ? bpm : 120)};
}
}  // namespace

bool upgradeOldFx(FxSpec& f, double bpm) {
  const Value p = f.p;
  auto has = [&](const char* k) { return p.get(k).isNum(); };
  auto set = [](fm::ObjBuilder& o, const char* k, double v) { o.set(fm::key(k), N(v)); };
  fm::ObjBuilder o;
  if (f.type == "eq" && !p.get("bands").isArr() && (has("lo") || has("mid") || has("mf") || has("hi"))) {
    auto band = [&](const char* t, double hz, double q, double g) {
      fm::ObjBuilder b;
      b.set(fm::key("t"), Value::str(t));
      set(b, "f", hz); set(b, "g", g); set(b, "q", q);
      b.set(fm::key("on"), Value::boolean(true));
      set(b, "sl", 12);
      b.set(fm::key("pl"), Value::str("st"));
      return b.build();
    };
    o.set(fm::key("bands"), fm::makeArr({band("lowshelf", 120, 0.7, num(p.get("lo"))), band("peaking", num(p.get("mf"), 1000), 1, num(p.get("mid"))),
                                         band("highshelf", 8000, 0.7, num(p.get("hi")))}));
    set(o, "out", 0);
  } else if (f.type == "comp" && has("thr")) {
    const double thr = num(p.get("thr"), -18), ratio = std::max(1.0, num(p.get("ratio"), 4));
    set(o, "threshold", thr); set(o, "ratio", ratio);
    set(o, "attack", std::max(1.0, num(p.get("att"), 10)));
    set(o, "release", std::max(20.0, num(p.get("rel"), 120)));
    // the engine's compressor lifts by 0.6 of the reduction at full scale on its own; the old one did not
    set(o, "makeup", num(p.get("mk")) + 0.6 * thr * (1 - 1 / ratio));
    set(o, "knee", 0); set(o, "rms", 0); set(o, "hpf", 20); set(o, "mix", 100);
  } else if (f.type == "reverb" && has("size")) {
    const double fb = 0.7 + 0.28 * std::clamp(num(p.get("size"), 0.6), 0.0, 1.0), loop = 0.0307;  // the old comb filters' mean loop, s
    set(o, "decay", std::clamp(-3 * loop / std::log10(fb), 0.3, 8.0));
    set(o, "damp", std::clamp(20000 * std::pow(0.12, std::clamp(num(p.get("damp"), 0.4), 0.0, 1.0)), 1000.0, 20000.0));
    set(o, "predelay", 0); set(o, "lowcut", 20); set(o, "duck", 0);
    set(o, "mix", 100 * std::clamp(num(p.get("mix"), 0.3), 0.0, 1.0));
  } else if (f.type == "delay" && has("fb")) {
    const double beats = std::clamp(num(p.get("time"), 0.75), 1 / 16.0, 8.0);
    const auto [sync, sec] = syncOf(beats, bpm);
    set(o, "time", std::clamp(sec, 0.02, 4.0));
    o.set(fm::key("sync"), Value::str(sync));
    set(o, "feedback", 100 * std::clamp(num(p.get("fb"), 0.35), 0.0, 0.95));
    set(o, "mix", 100 * std::clamp(num(p.get("mix"), 0.3), 0.0, 1.0));
    set(o, "lowcut", 20); set(o, "highcut", 20000); set(o, "diff", 0); set(o, "duck", 0);
  } else if (f.type == "tdelay" && has("fb")) {  // 1.815: time in beats
    const auto [sync, sec] = syncOf(std::clamp(num(p.get("time"), 1.5), 1 / 16.0, 8.0), bpm);
    set(o, "time", std::clamp(sec, 0.02, 4.0));
    o.set(fm::key("sync"), Value::str(sync));
    set(o, "feedback", std::clamp(num(p.get("fb"), 45), 0.0, 98.0));
    for (auto& [k, d] : std::initializer_list<std::pair<const char*, double>>{{"mix", 28}, {"lowcut", 180}, {"highcut", 4500}, {"drive", 35}, {"wow", 30}, {"rate", .6}, {"width", 60}}) set(o, k, num(p.get(k), d));
    set(o, "tape", 0); set(o, "diff", 0); set(o, "duck", 0);
    o.set(fm::key("ping"), Value::boolean(num(p.get("ping")) >= .5));
  } else {
    return false;
  }
  f.p = o.build();
  return true;
}

}  // namespace fn::clipfx
