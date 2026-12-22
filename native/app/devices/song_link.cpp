// Fortuan Native (task NUI stage 9): devices <-> the song value and the engine (song_link.h).
#include "devices/song_link.h"

#include <cmath>
#include <cstdio>

#include "devices/track_pick.h"
#include "edits.h"
#include "scene.h"

namespace fn::dev {
namespace {

using fm::Value;

std::string num(double v) {
  if (!std::isfinite(v)) v = 0;
  char b[40];
  std::snprintf(b, sizeof b, "%.9g", v);
  return b;
}
std::string jstr(std::string_view s) {
  std::string o = "\"";
  for (char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((unsigned char)c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
    else o += c;
  }
  return o + "\"";
}

// flat object -> numbers and texts of the state (bools as 0/1 numbers)
void readFlat(const DeviceDef& d, const Value& o, DeviceState& s, std::string_view skip) {
  const fm::ObjRep* r = o.obj();
  if (!r) return;
  for (uint32_t i = 0; i < r->size(); ++i) {
    const std::string& k = fm::keyText(r->keyAt(i));
    if (k == skip || k.empty() || k[0] == '_') continue;
    const Value& v = r->valAt(i);
    if (const ChoiceDef* c = d.choice(k); c && c->check) {  // an on/off box: "1" / "0" here, a bool in the song
      s.s[k] = (v.isBool() && v.boolean()) || (v.isNum() && v.num() != 0) || v.str() == "1" || v.str() == "true" ? "1" : "0";
      continue;
    }
    if (v.isNum()) s.v[k] = v.num();
    else if (v.isBool()) s.v[k] = v.boolean() ? 1 : 0;
    else if (v.isStr()) s.s[k] = std::string(v.str());
  }
}
// numbers and texts back into an object; a key that was a bool stays a bool
Value writeFlat(Value o, const DeviceState& s) {
  if (!o.isObj()) o = fm::ObjBuilder().build();
  for (auto& [k, x] : s.v) {
    const Value* old = o.find(k);
    o = fm::objWith(o, fm::key(k), old && old->isBool() ? Value::boolean(x >= .5) : Value::num(x));
  }
  const DeviceDef* d = Catalog::get().find(s.type, s.inst);
  for (auto& [k, x] : s.s) {
    const ChoiceDef* c = d ? d->choice(k) : nullptr;
    o = fm::objWith(o, fm::key(k), c && c->check ? Value::boolean(x == "1" || x == "true") : Value::str(x));
  }
  return o;
}

// Remote Controls: {pages: [{n, s: [parameter or null, 8 of them]}]} beside the device's values
std::vector<RemotePage> remotesOf(const Value& rc) {
  std::vector<RemotePage> out;
  const Value P = rc.get("pages");
  for (size_t i = 0; i < P.size(); ++i) {
    RemotePage g;
    g.name = std::string(P.at(i).get("n").str());
    const Value S = P.at(i).get("s");
    for (size_t k = 0; k < g.s.size() && k < S.size(); ++k) if (S.at(k).isStr()) g.s[k] = std::string(S.at(k).str());
    out.push_back(std::move(g));
  }
  return out;
}

Value withRemotes(const Value& o, const DeviceState& s) {
  if (s.rc.empty()) return o;
  std::vector<Value> pages;
  for (auto& g : s.rc) {
    std::vector<Value> S;
    for (auto& k : g.s) S.push_back(k.empty() ? Value() : Value::str(k));
    fm::ObjBuilder b;
    b.set(fm::key("n"), Value::str(g.name));
    b.set(fm::key("s"), fm::makeArr(std::move(S)));
    pages.push_back(b.build());
  }
  fm::ObjBuilder rc;
  rc.set(fm::key("pages"), fm::makeArr(std::move(pages)));
  return fm::objWith(o, fm::key("rc"), rc.build());
}

Value bandsValue(const std::vector<Band>& bs) {
  std::vector<Value> out;
  for (auto& b : bs) {
    fm::ObjBuilder o;
    o.set(fm::key("t"), Value::str(b.t));
    o.set(fm::key("f"), Value::num(b.f));
    o.set(fm::key("g"), Value::num(b.g));
    o.set(fm::key("q"), Value::num(b.q));
    o.set(fm::key("on"), Value::boolean(b.on));
    o.set(fm::key("sl"), Value::num(b.sl));
    o.set(fm::key("pl"), Value::str(b.pl));
    if (b.solo) o.set(fm::key("solo"), Value::boolean(true));
    if (b.dyn || b.dr != Band().dr || b.th != Band().th) {
      o.set(fm::key("dyn"), Value::boolean(b.dyn));
      o.set(fm::key("dr"), Value::num(b.dr));
      o.set(fm::key("th"), Value::num(b.th));
    }
    out.push_back(o.build());
  }
  return fm::makeArr(std::move(out));
}

Value stepsValue(const std::vector<Step>& st) {
  std::vector<Value> out;
  for (auto& x : st) {
    fm::ObjBuilder o;
    o.set(fm::key("v"), Value::num(x.v));
    o.set(fm::key("tr"), Value::num(x.tr));
    out.push_back(o.build());
  }
  return fm::makeArr(std::move(out));
}

}  // namespace

Value tracksAndMaster(const Value& song) {
  const Value T = song.get("tracks"), fx = song.get("mfx"), bm = song.get("bmono");
  std::vector<Value> xs;
  for (size_t i = 0; i < T.size(); ++i) xs.push_back(T.at(i));
  const double db = song.get("master").isNum() ? song.get("master").num() : 0;
  fm::ObjBuilder m;
  m.set(fm::key("id"), Value::str(kMasterId));
  m.set(fm::key("kind"), Value::str("master"));
  m.set(fm::key("name"), Value::str("Master"));
  m.set(fm::key("color"), Value::str("#cfd3db"));
  m.set(fm::key("vol"), Value::num(db <= -60 ? 0 : std::pow(10, db / 20)));
  m.set(fm::key("fx"), fx.isArr() ? fx : fm::makeArr({}));
  if (bm.isObj()) m.set(fm::key("bmono"), bm);
  xs.push_back(m.build());
  return fm::makeArr(std::move(xs));
}

std::vector<DeviceState> devicesOfTrack(const Value& t) {
  std::vector<DeviceState> out;
  const Catalog& cat = Catalog::get();
  Value I = t.get("inst");
  if (I.isObj()) {
    std::string type(I.get("preset").str());
    if (const DeviceDef* d = cat.inst(type)) {
      DeviceState s = DeviceState::fresh(*d, "inst");
      readFlat(*d, I, s, "preset");
      s.rc = remotesOf(I.get("rc"));
      out.push_back(std::move(s));
    }
  }
  Value F = t.get("fx");
  for (size_t i = 0; i < F.size(); ++i) {
    Value f = F.at(i);
    std::string type(f.get("type").str());
    if (type == "vst3") {  // a plug-in slot: name and key for its own panel
      DeviceState s;
      s.type = "vst3";
      s.id = f.get("id").isStr() ? std::string(f.get("id").str()) : "fx" + std::to_string(i);
      Value on = f.get("on");
      s.on = !(on.isBool() && !on.boolean());
      Value p = f.get("p");
      for (const char* k : {"name", "key", "path", "uid"})
        if (p.get(k).isStr()) s.s[k] = std::string(p.get(k).str());
      out.push_back(std::move(s));
      continue;
    }
    const DeviceDef* d = cat.fx(type);
    if (!d) continue;
    std::string id(f.get("id").isStr() ? std::string(f.get("id").str()) : "fx" + std::to_string(i));
    DeviceState s = DeviceState::fresh(*d, id);
    Value on = f.get("on");
    s.on = !(on.isBool() && !on.boolean());
    Value p = f.get("p");
    readFlat(*d, p, s, "bands");
    s.rc = remotesOf(f.get("rc"));
    if (Value S = p.get("steps"); s.type == "arp" && S.size())
      for (size_t j = 0; j < s.steps.size(); ++j) {
        Value x = S.at(j % S.size());
        s.steps[j] = Step{x.get("v").isNum() ? x.get("v").num() : .8, (int)x.get("tr").num()};
      }
    if (hasSidechain(s.type)) {
      s.s.erase("src");
      s.keySrc = sidechainOf(f);
      Value sc = p.get("sc");
      s.keyPre = s.keySrc.empty() || sc.get("tap").str() == "fx";
    }
    Value B = p.get("bands");
    if (B.isArr()) {
      s.bands.clear();
      for (size_t j = 0; j < B.size(); ++j) {
        Value b = B.at(j);
        Band x;
        if (b.get("t").isStr()) x.t = std::string(b.get("t").str());
        x.f = b.get("f").isNum() ? b.get("f").num() : 1000;
        x.g = b.get("g").num();
        x.q = b.get("q").isNum() ? b.get("q").num() : 1;
        auto yes = [&](const char* k) { Value v = b.get(k); return (v.isBool() && v.boolean()) || (v.isNum() && v.num() != 0); };
        x.on = !b.get("on").isBool() || yes("on");
        x.solo = yes("solo");
        x.dyn = yes("dyn");
        if (b.get("sl").num() > 0) x.sl = (int)b.get("sl").num();
        if (b.get("pl").str() == "m" || b.get("pl").str() == "s") x.pl = std::string(b.get("pl").str());
        if (b.get("dr").isNum()) x.dr = b.get("dr").num();
        if (b.get("th").isNum()) x.th = b.get("th").num();
        s.bands.push_back(x);
      }
    }
    if (Value E = p.get("eqs"); s.type == "eq" && E.isObj())
      for (const char* k : {"sp", "res", "tilt", "rng", "pk"})
        if (Value v = E.get(k); v.isStr()) s.eqs[k] = std::string(v.str());
        else if (v.isNum()) s.eqs[k] = num(v.num());
    out.push_back(std::move(s));
  }
  return out;
}

Value instValue(const Value& old, const DeviceState& s) {
  Value o = withRemotes(writeFlat(old, s), s);
  return fm::objWith(o, fm::key("preset"), Value::str(s.type));
}

Value fxValue(const Value& old, const DeviceState& s) {
  Value o = old.isObj() ? old : fm::ObjBuilder().build();
  o = fm::objWith(o, fm::key("id"), Value::str(s.id));
  o = fm::objWith(o, fm::key("type"), Value::str(s.type));
  o = fm::objWith(o, fm::key("on"), Value::boolean(s.on));
  Value p = writeFlat(o.get("p"), s);
  if (s.type == "eq") {
    p = fm::objWith(p, fm::key("bands"), bandsValue(s.bands));
    if (!s.eqs.empty()) {
      fm::ObjBuilder e;
      for (auto& [k, v] : s.eqs) e.set(fm::key(k), k == "tilt" || k == "rng" ? Value::num(std::atof(v.c_str())) : Value::str(v));
      p = fm::objWith(p, fm::key("eqs"), e.build());
    }
  }
  if (s.type == "arp") p = fm::objWith(p, fm::key("steps"), stepsValue(s.steps));
  if (hasSidechain(s.type)) {
    const bool own = s.keySrc.empty(), inSrc = s.type == "duck" || s.type == "ftvs";
    if (own) p = fm::objWithout(fm::objWithout(p, fm::key("sc")), fm::key("src"));
    else {
      fm::ObjBuilder sc;
      sc.set(fm::key("src"), Value::str(s.keySrc));
      sc.set(fm::key("tap"), Value::str(s.keyPre ? "fx" : "fader"));
      p = fm::objWith(p, fm::key("sc"), sc.build());
      p = inSrc ? fm::objWith(p, fm::key("src"), Value::str(s.keySrc)) : fm::objWithout(p, fm::key("src"));
    }
  }
  return fm::objWith(withRemotes(o, s), fm::key("p"), p);
}

Value newFx(const DeviceDef& d, const std::string& id) { return fxValue(Value(), DeviceState::fresh(d, id)); }
Value newInst(const DeviceDef& d) { return instValue(Value(), DeviceState::fresh(d, "inst")); }

Value& deviceClip() {
  static Value v;
  return v;
}

Value cloneFx(const Value& fx) { return fx.isObj() ? fm::objWith(fx, fm::key("id"), Value::str("fx" + fm::edits::newId())) : fx; }

std::string fxTitle(const Value& fx) {
  const std::string type(fx.get("type").str());
  if (type == "vst3" && fx.get("p").get("name").isStr()) return std::string(fx.get("p").get("name").str());
  const DeviceDef* d = Catalog::get().fx(type);
  return d ? d->name : type;
}

int sceneFxIndex(const Value& F, int slot, bool byp) {
  int n = 0;
  for (size_t i = 0; i < F.size(); ++i) {
    const bool in = fm::scene::fxInScene(F.at(i), byp);
    if ((int)i == slot) return in ? n : -1;
    if (in) ++n;
  }
  return -1;
}

std::string paramsEntry(const std::string& trackId, int sceneFx, const DeviceState& s, const std::string& key) {
  std::string p;
  if (s.type == "eq" && key.rfind("band", 0) == 0) {
    // the bands go as one list value (the engine takes p.bands whole)
    p = "\"bands\":[";
    for (size_t i = 0; i < s.bands.size(); ++i) {
      auto& b = s.bands[i];
      p += (i ? "," : "") + std::string("{\"t\":") + jstr(b.t) + ",\"f\":" + num(b.f) + ",\"g\":" + num(b.g) + ",\"q\":" + num(b.q) +
           ",\"on\":" + (b.on ? "true" : "false") + ",\"sl\":" + std::to_string(b.sl) + ",\"pl\":" + jstr(b.pl) + ",\"solo\":" +
           (b.solo ? "true" : "false") + ",\"dyn\":" + (b.dyn ? "true" : "false") + ",\"dr\":" + num(b.dr) + ",\"th\":" + num(b.th) + "}";
    }
    p += "]";
  } else if (key == "steps") {
    p = "\"steps\":[";
    for (size_t i = 0; i < s.steps.size(); ++i)
      p += (i ? "," : "") + std::string("{\"v\":") + num(s.steps[i].v) + ",\"tr\":" + num(s.steps[i].tr) + "}";
    p += "]";
  } else {
    auto it = s.v.find(key);
    if (it == s.v.end()) return "";
    p = jstr(key) + ":" + num(it->second);
  }
  if (s.inst) return "{\"n\":" + jstr(trackId) + ",\"k\":\"inst\",\"p\":{" + p + "}}";
  if (sceneFx < 0) return "";
  return "{\"n\":" + jstr(trackId) + ",\"k\":\"fx\",\"i\":" + std::to_string(sceneFx) + ",\"p\":{" + p + "}}";
}

}  // namespace fn::dev
