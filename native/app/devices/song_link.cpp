// Fortuan Native (task NUI stage 9): devices <-> the song value and the engine (song_link.h).
#include "devices/song_link.h"
#include "devices/melt_places.h"
#include "devices/plug_face.h"

#include "devices/grid_patch.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "devices/drum_pads.h"
#include "devices/mouth_kit.h"
#include "devices/track_pick.h"
#include "edits.h"
#include "scene.h"

namespace fn::dev {
static DeviceState plugDevice(const fm::Value& v, const std::string& id);
std::function<fm::Value(const fm::Value&)> plugLeaves;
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

bool isNumber(const std::string& s) {  // a list can hold both (the Filament's length: Real, 0.5, 1 ...)
  char* end = nullptr;
  std::strtod(s.c_str(), &end);
  return !s.empty() && end == s.c_str() + s.size();
}

// numbers and texts back into an object; a key that was a bool stays a bool
Value writeFlat(Value o, const DeviceState& s) {
  if (!o.isObj()) o = fm::ObjBuilder().build();
  for (auto& [k, x] : s.v) {
    if (pads::own(k) || mouth::padKey(s, k)) continue;  // in the pads
    const Value* old = o.find(k);
    o = fm::objWith(o, fm::key(k), (old && old->isBool()) || s.bools.count(k) ? Value::boolean(x >= .5) : Value::num(x));
  }
  const DeviceDef* d = Catalog::get().find(s.type, s.inst);
  for (auto& [k, x] : s.s) {
    if (pads::own(k)) continue;
    const ChoiceDef* c = d ? d->choice(k) : nullptr;
    // the Sampler's Loop stays unset while it is what the mode does by itself
    if (s.type == "sampler" && k == "loop" && !o.get("loop").isBool() && (x == "1") == (s.s.count("mode") && s.s.at("mode") == "classic")) continue;
    o = fm::objWith(o, fm::key(k), c && c->check ? Value::boolean(x == "1" || x == "true") : (s.nums.count(k) || (c && c->number) || s.type == "venom") && k != "ipk" && isNumber(x) ? Value::num(std::atof(x.c_str())) : Value::str(x));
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

// the dials held to a note length (note_lengths.h): {"time": 0.5}, in beats
std::map<std::string, double> lengthsOf(const Value& nl) {
  std::map<std::string, double> out;
  if (const fm::ObjRep* r = nl.obj())
    for (uint32_t i = 0; i < r->size(); ++i) if (r->valAt(i).isNum() && r->valAt(i).num() > 0) out[fm::keyText(r->keyAt(i))] = r->valAt(i).num();
  return out;
}
Value withLengths(const Value& o, const DeviceState& s) {
  if (s.nl.empty()) return o.isObj() && o.find("noteLen") ? fm::objWithout(o, fm::key("noteLen")) : o;
  fm::ObjBuilder b;
  for (auto& [k, v] : s.nl) b.set(fm::key(k), Value::num(v));
  return fm::objWith(o, fm::key("noteLen"), b.build());
}

Value withRemotes(const Value& from, const DeviceState& s) {
  const Value o = withLengths(from, s);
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

Value songPlug(const Value& d) {
  if (!d.isObj()) return Value();
  if (d.get("preset").str() == "vst3" && d.get("vst3").isObj()) return d.get("vst3");
  if (d.get("type").str() == "vst3" && d.get("p").isObj()) return d.get("p");
  return Value();
}

std::string deviceType(const Value& d) {
  if (const Value p = songPlug(d); p.get("path").isStr()) return plugType(std::string(p.get("path").str()), std::string(p.get("uid").str()));
  return std::string(d.get(d.get("type").isStr() ? "type" : "preset").str());
}

static DeviceState plugDevice(const Value& v, const std::string& id) {
  DeviceState s;
  s.type = "vst3";
  s.id = id;
  Value on = v.get("on");
  s.on = !(on.isBool() && !on.boolean());
  Value p = songPlug(v);
  for (const char* k : {"name", "key", "path", "uid"})
    if (p.get(k).isStr()) s.s[k] = std::string(p.get(k).str());
  s.rc = remotesOf(v.get("rc"));
  for (auto [k, rest] : kCommonRest)  // the device's Gain, Mix, cuts and Works on
    if (const Value x = (v.get("preset").isStr() ? v : p).get(k); x.isNum()) s.v[k] = x.num();
  if (auto k = s.s.find("key"); k != s.s.end())
    if (const PlugFace* f = plugFace(k->second)) {
      for (auto& x : f->v) s.v.insert(x);
      for (auto& x : f->s) s.s.insert(x);
      s.preset = f->preset;
    }
  return s;
}

// what the song keeps of a plug-in device besides the plug-in's own settings
static Value withGain(const Value& o, const DeviceState& s) {
  Value r = o;
  for (auto [k, rest] : kCommonRest)
    if (auto x = s.v.find(k); x != s.v.end()) r = x->second == rest ? fm::objWithout(r, fm::key(k)) : fm::objWith(r, fm::key(k), Value::num(x->second));
  return r;
}

static Value newPlug(const DeviceDef& d) {
  fm::ObjBuilder o;
  o.set(fm::key("path"), Value::str(d.path));
  o.set(fm::key("uid"), Value::str(d.uid));
  o.set(fm::key("name"), Value::str(d.name));
  o.set(fm::key("key"), Value::str("pl" + fm::edits::newId()));
  return o.build();
}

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
  if (const Value sk = song.get("msk"); sk.isObj()) m.set(fm::key("sk"), sk);  // its drawing, when chosen by hand (add_sketch.h)
  xs.push_back(m.build());
  return fm::makeArr(std::move(xs));
}

std::vector<DeviceState> devicesOfTrack(const Value& t) {
  std::vector<DeviceState> out;
  const Catalog& cat = Catalog::get();
  Value I = t.get("inst");
  if (I.isObj()) {
    std::string type(I.get("preset").str());
    if (type == "vst3") {
      DeviceState s = plugDevice(I, "inst");
      s.inst = true;
      out.push_back(std::move(s));
    } else if (const DeviceDef* d = cat.inst(type)) {
      DeviceState s = DeviceState::fresh(*d, "inst");
      s.read(*d, I, "preset");
      if (type == "fila" && !I.get("kv").isNum() && s.s["syset"] == "Song key") s.v.erase("kv");  // an older song: its strings stay on the played note's chord
      if (auto id = s.s.find(type == "kick" ? "kp" : "ipk"); id != s.s.end()) s.preset = id->second;
      if (s.type == "kick")
        for (const char* k : {"pc", "ac"}) {
          Value c = I.get(k);
          std::vector<std::pair<double, double>> q;
          for (size_t i = 0; i < c.size(); ++i) q.push_back({c.at(i).at(0).num(), c.at(i).at(1).num()});
          if (q.size() >= 2) s.curves[k] = std::move(q);
        }
      s.rc = remotesOf(I.get("rc"));
      s.nl = lengthsOf(I.get("noteLen"));
      out.push_back(std::move(s));
    }
  }
  Value F = t.get("fx");
  for (size_t i = 0; i < F.size(); ++i) {
    Value f = F.at(i);
    std::string type(f.get("type").str());
    if (type == "vst3") {  // a plug-in slot: name and key for its own panel
      out.push_back(plugDevice(f, f.get("id").isStr() ? std::string(f.get("id").str()) : "fx" + std::to_string(i)));
      continue;
    }
    const DeviceDef* d = cat.fx(type);
    if (!d) continue;
    std::string id(f.get("id").isStr() ? std::string(f.get("id").str()) : "fx" + std::to_string(i));
    DeviceState s = DeviceState::fresh(*d, id);
    Value on = f.get("on");
    s.on = !(on.isBool() && !on.boolean());
    Value p = f.get("p");
    s.nest.clear();  // only the song's own curve and steps: a song saved without them keeps none, so that it sounds as it was saved
    // From before 24 Dec 2026, when these always looked ahead: the engine keeps that wait (core/look_ahead.h), and the dial shows it
    if (!p.get("look").isNum()) {
      if (s.type == "comp" || s.type == "ott") s.v["look"] = 6;
      if (s.type == "mband") s.v["look"] = 6.2;
      if (s.type == "trans") s.v["look"] = 2;
    }
    s.read(*d, p, p.get("bands").isArr() ? "bands" : "");  // a list of EQ bands is read below; Vocoder and Transient Shaper have a number and a switch of that name
    if (s.type == "nharm" && !p.get("kv").isNum()) s.v.erase("kv");  // an older Harmonize keeps the nine kinds of chord it knew
    // Filament, Resonant Matter and Lattice from before the song's key and another track's notes reached them (no "kv": 1) stayed at
    // their Note, a Resonant Matter let its track's sound through (model/scene.h bodyKey): the panel shows what such a song plays
    if (const bool fila = s.type == "fila", rmat = s.type == "rmat"; (fila || rmat || s.type == "latt") && !p.get("kv").isNum()) {
      if (s.s["ksrc"] == "Song key" || (fila && s.s["ksrc"] == "MIDI track")) s.s["ksrc"] = "Fixed";
      if (fila && s.s["syset"] == "Song key") s.v.erase("kv");
      if (rmat) s.v["mix"] = 0;
    }
    if ((s.type == "fila" || s.type == "latt") && !p.get("sd").isNum()) s.v.erase("sd");  // its dry sound stays in mono, as it was saved
    // a Keystone from before its key reached the engine (no "kv": 1) kept the notes of C major whatever it said, and still
    // does (model/scene.h keystoneKey): the panel shows what such a song plays. Listen never needed the key.
    if (s.type == "kstone" && !(p.get("kv").isNum() && p.get("kv").num() == 1)) {
      if (auto it = s.s.find("src"); it == s.s.end() || it->second != "learn") { s.s["src"] = "scale"; s.s["root"] = "0"; s.s["scale"] = "major"; }
      s.v["kv"] = 1;
    }
    s.rc = remotesOf(f.get("rc"));
    s.nl = lengthsOf(f.get("noteLen"));
    if (Value S = p.get("steps"); s.type == "arp" && S.size())
      for (size_t j = 0; j < s.steps.size(); ++j) {
        Value x = S.at(j % S.size());
        s.steps[j] = Step{x.get("v").isNum() ? x.get("v").num() : .8, (int)x.get("tr").num()};
      }
    if (hasSidechain(s.type)) {
      if (!fm::scene::songNotesFx(s.type)) s.s.erase("src");  // theirs says where the notes come from
      s.s.erase("src0");
      s.keySrc = triggerOf(f);
      Value sc = p.get("sc");
      s.keyPre = s.keySrc.empty() || (s.type == "ftvs" && !sc.isObj()) || sc.get("tap").str() == "fx";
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
      for (const char* k : {"sp", "res", "tilt", "rng", "pk", "gr"})
        if (Value v = E.get(k); v.isStr()) s.eqs[k] = std::string(v.str());
        else if (v.isNum()) s.eqs[k] = num(v.num());
    out.push_back(std::move(s));
  }
  return out;
}

Value instValue(const Value& old, const DeviceState& st) {
  if (st.type == "vst3") return withGain(withRemotes(old, st), st);  // its settings are the plug-in's own (Song::plugState)
  DeviceState kit;
  if (st.inst && st.type == "vxkit") { kit = st; mouth::store(kit); }
  if (st.type == "drums") { kit = st; pads::store(kit); if (!kit.nest.count("pads")) kit.nest["pads"] = pads::list(kit); }
  const DeviceState& s = kit.type.empty() ? st : kit;
  Value o = withRemotes(writeFlat(old, s), s);
  for (auto& [k, x] : s.nest) o = fm::objWith(o, fm::key(k), x);
  if (s.inst && s.type == "venom")  // Ballistic's matrix also as the three lists older versions read
    for (const char* q : {"ms", "mt", "ma"}) {
      std::vector<Value> xs;
      for (int n = 0; n < 16; ++n) {
        auto it = s.v.find(q + std::to_string(n));
        xs.push_back(Value::num(it == s.v.end() ? 0 : it->second));
      }
      o = fm::objWith(o, fm::key(q), fm::makeArr(std::move(xs)));
    }
  if (s.type == "kick")
    for (const char* k : {"pc", "ac"}) {
      auto it = s.curves.find(k);
      if (it == s.curves.end() || it->second.size() < 2) { o = fm::objWithout(o, fm::key(k)); continue; }
      std::vector<Value> q;
      for (auto& [x, y] : it->second) q.push_back(fm::makeArr({Value::num(x), Value::num(y)}));
      o = fm::objWith(o, fm::key(k), fm::makeArr(std::move(q)));
    }
  return fm::objWith(o, fm::key("preset"), Value::str(s.type));
}

// what "Set B" keeps: every setting of the sound, without Morph itself, the loudness beside it and the sample
Value stateB(const DeviceState& st) {
  Value o = instValue(Value(), st);
  for (const char* k : {"preset", "ipk", "b", "morph", "gain", "buf", "sname", "abd", "noteLen"}) o = fm::objWithout(o, fm::key(k));
  return o;
}

Value fxValue(const Value& old, const DeviceState& s) {
  Value o = old.isObj() ? old : fm::ObjBuilder().build();
  o = fm::objWith(o, fm::key("id"), Value::str(s.id));
  o = fm::objWith(o, fm::key("type"), Value::str(s.type));
  o = fm::objWith(o, fm::key("on"), Value::boolean(s.on));
  if (s.type == "vst3") return withRemotes(fm::objWith(o, fm::key("p"), withGain(o.get("p"), s)), s);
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
  if (const DeviceDef* d = Catalog::get().fx(s.type))  // a drawn curve, steps, a second state, as the engine reads them; none in the state: none in the song
    for (auto& k : d->lists) {
      auto it = s.nest.find(k);
      p = it != s.nest.end() ? fm::objWith(p, fm::key(k), it->second) : fm::objWithout(p, fm::key(k));
    }
  if (hasSidechain(s.type)) {
    // a Volume Shaper hears its track only when it starts on hits: on notes the scene gives it their beats (scene.h, p.tb),
    // on the bar lines the track is only remembered
    const std::string trig = s.type == "ftvs" && s.s.count("trig") ? s.s.at("trig") : "";
    const bool hears = s.type != "ftvs" || trig == "audio";
    const bool own = s.keySrc.empty() || !hears, inSrc = s.type == "duck" || s.type == "ftvs";
    if (s.type == "ftvs") p = fm::objWithout(p, fm::key("src0"));
    const bool notesSrc = fm::scene::songNotesFx(s.type);  // its "src" says where the notes come from
    if (own) { p = fm::objWithout(p, fm::key("sc")); if (!notesSrc) p = fm::objWithout(p, fm::key("src")); }
    else {
      fm::ObjBuilder sc;
      sc.set(fm::key("src"), Value::str(s.keySrc));
      sc.set(fm::key("tap"), Value::str(s.keyPre ? "fx" : "fader"));
      p = fm::objWith(p, fm::key("sc"), sc.build());
      if (!notesSrc) p = inSrc ? fm::objWith(p, fm::key("src"), Value::str(s.keySrc)) : fm::objWithout(p, fm::key("src"));
    }
    if (!hears && !s.keySrc.empty()) p = fm::objWith(p, fm::key(trig == "note" ? "src" : "src0"), Value::str(s.keySrc));
  }
  return fm::objWith(withRemotes(o, s), fm::key("p"), p);
}

Value newFx(const DeviceDef& d, const std::string& id) {
  if (d.plug()) {
    fm::ObjBuilder o;
    o.set(fm::key("id"), Value::str(id));
    o.set(fm::key("type"), Value::str("vst3"));
    o.set(fm::key("on"), Value::boolean(true));
    o.set(fm::key("p"), newPlug(d));
    return o.build();
  }
  DeviceState s = DeviceState::fresh(d, id);
  for (auto& p : d.presets) if (!d.startId.empty() && p.id == d.startId) { s.apply(d, p); break; }
  return fxValue(Value(), s);
}
Value newInst(const DeviceDef& d) {
  if (d.plug()) {
    fm::ObjBuilder o;
    o.set(fm::key("preset"), Value::str("vst3"));
    o.set(fm::key("vst3"), newPlug(d));
    return o.build();
  }
  DeviceState s = DeviceState::fresh(d, "inst");
  s.read(d, d.start, "preset");
  if (d.type != "kick" && !d.startId.empty()) s.s["ipk"] = d.startId;
  return instValue(Value(), s);
}

Value newDevice(const DeviceDef& d, const std::string& id, const Preset& p) {
  if (d.plug()) {  // "prs": the engine loads it into the new plug-in once; from then on the song has the plug-in's settings
    const Value v = d.inst ? newInst(d) : newFx(d, id);
    const auto k = fm::key(d.inst ? "vst3" : "p");
    return fm::objWith(v, k, fm::objWith(v.get(d.inst ? "vst3" : "p"), fm::key("prs"), Value::str(p.id)));
  }
  DeviceState s = DeviceState::fresh(d, d.inst ? "inst" : id);
  if (d.inst) s.read(d, d.start, "preset");
  s.apply(d, p);
  return d.inst ? instValue(Value(), s) : fxValue(Value(), s);
}

Value& deviceClip() {
  static Value v;
  return v;
}

static std::vector<Value> gClip;
void setDevicesClip(std::vector<Value> v) {
  gClip = std::move(v);
  deviceClip() = gClip.empty() ? Value() : gClip[0];
}
const std::vector<Value>& devicesClip() {  // one put into deviceClip() alone (the Mixer's Copy) counts as newer
  const Value& one = deviceClip();
  if (!one.isObj()) gClip.clear();
  else if (gClip.empty() || !gClip[0].sameNode(one)) gClip = {one};
  return gClip;
}

Value cloneFx(const Value& v) {
  const Value fx = plugLeaves && songPlug(v).isObj() && !songPlug(v).get("state").isStr() ? plugLeaves(v) : v;
  return fx.isObj() ? fm::objWith(fx, fm::key("id"), Value::str("fx" + fm::edits::newId())) : fx;
}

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

// a knob of a Grid module: its value lies in the patch
static bool gridNumber(const DeviceState& s, const std::string& key, std::string& name, double& v) {
  auto it = s.nest.find("g");
  return s.inst && s.type == "grid" && it != s.nest.end() && grid::liveNumber(it->second, key, name, v);
}

bool liveText(const DeviceState& s, const std::string& key) {
  std::string name;
  double v;
  if (gridNumber(s, key, name, v) || melts::liveNumber(s, key, name, v)) return true;
  if ((s.type == "ftrack" || s.type == "serp") && key == "ch" && s.nest.count(key)) return true;  // the knobs inside Serpent's loop, a Rack's levels, places, M and S (dev_rack.h takes the chains whole)
  if (s.inst && s.type == "etrum" && key == "way") return true;  // Melt's four ways fade over
  if (s.inst && s.type == "canvs" && key == "pic") return true;  // the sheet is heard while it is painted
  return s.inst && ((s.type == "crk" && key == "fd") || (s.type == "acen" && key == "c:abd"));  // Abduct: the note goes on while it pulls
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
  } else if (key == "ch" && liveText(s, key)) {
    p = "\"ch\":" + fm::json::toText(s.nest.at(key));
  } else if (key == "steps") {
    p = "\"steps\":[";
    for (size_t i = 0; i < s.steps.size(); ++i)
      p += (i ? "," : "") + std::string("{\"v\":") + num(s.steps[i].v) + ",\"tr\":" + num(s.steps[i].tr) + "}";
    p += "]";
  } else {
    auto it = s.v.find(key);
    auto t = s.s.find(key);
    // a drum pad's dials and its Kick designer's: the kit's "p3.tune", "p3.k.start"
    std::string knob;
    double value;
    if (gridNumber(s, key, knob, value) || melts::liveNumber(s, key, knob, value)) return "{\"n\":" + jstr(trackId) + ",\"k\":\"inst\",\"p\":{" + jstr(knob) + ":" + num(value) + "}}";
    if (key == "c:abd" && liveText(s, key)) return "{\"n\":" + jstr(trackId) + ",\"k\":\"inst\",\"p\":{\"abd\":" + (s.s.count("abd") && s.s.at("abd") == "1" ? "1" : "0") + "}}";
    std::string to = mouth::padKey(s, key) ? mouth::liveKey(s, key) : s.type == "drums" && pads::own(key) ? "p" + std::to_string(pads::selected(s)) + "." + key.substr(4)
                     : s.id == "kd" ? "p" + std::to_string(s.pad) + ".k." + key : key;
    if (it != s.v.end()) p = jstr(to) + ":" + num(it->second);
    else if (liveText(s, key) && t != s.s.end()) p = jstr(key) + ":" + jstr(t->second);
    else return "";
  }
  if (s.inst) return "{\"n\":" + jstr(trackId) + ",\"k\":\"inst\",\"p\":{" + p + "}}";
  if (sceneFx < 0) return "";
  return "{\"n\":" + jstr(trackId) + ",\"k\":\"fx\",\"i\":" + std::to_string(sceneFx) + ",\"p\":{" + p + "}}";
}

}  // namespace fn::dev
