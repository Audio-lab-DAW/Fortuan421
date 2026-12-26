// Fortuan Native: a modulator's own dials as knobs (mod_dials.h).
#include "song/mod_dials.h"

#include <algorithm>
#include <cmath>

#include "song/morph.h"
#include "song/sigil.h"
#include "song/tide_mod.h"
#include "song/vector_map.h"
#include "song/weather.h"
#include "song/web.h"

namespace fn::song {
using fm::Value;

namespace {
dev::ParamDef def(const char* k, const char* label, const char* unit, double lo, double hi, double d, bool log = false, bool count = false) {
  dev::ParamDef p;
  p.k = k; p.label = label; p.unit = unit; p.lo = lo; p.hi = hi; p.def = d; p.log = log; p.count = count;
  return p;
}
double num(const Value& o, const std::string& k, double d) { Value v = o.get(k); return v.isNum() && std::isfinite(v.num()) ? v.num() : v.isBool() ? (v.boolean() ? 1 : 0) : d; }
bool routeKey(const std::string& k) { return k.size() > 2 && k[1] == '@' && (k[0] == 'd' || k[0] == 'c' || k[0] == 's'); }
}  // namespace

const std::vector<NoteLen>& modNotes(const std::string& type) {
  static const std::vector<NoteLen> up = {{"1/32", .125}, {"1/16T", 1 / 6.0}, {"1/16", .25}, {"1/8T", 1 / 3.0}, {"1/8", .5}, {"1/4T", 2 / 3.0}, {"1/4", 1},
                                          {"1/2", 2}, {"1 bar", 4}, {"2 bars", 8}, {"4 bars", 16}, {"8 bars", 32}, {"16 bars", 64}};
  static const std::vector<NoteLen> down(up.rbegin(), up.rend());
  static const std::vector<NoteLen> sky = {{"32 bars", 128}, {"16 bars", 64}, {"8 bars", 32}, {"4 bars", 16}, {"2 bars", 8}, {"1 bar", 4}, {"1/2", 2}, {"1/4", 1}};
  static const std::vector<NoteLen> web = {{"16 bars", 64}, {"8 bars", 32}, {"4 bars", 16}, {"2 bars", 8}, {"1 bar", 4}, {"1/2", 2}, {"1/2T", 4 / 3.0}, {"1/4", 1}, {"1/4T", 2 / 3.0}, {"1/8", .5}, {"1/8T", 1 / 3.0}, {"1/16", .25}};
  if (type == "weather") return sky;
  if (type == "web") return web;
  return type == "sigil" || type == "tide" ? down : up;  // these four: faster to the right
}
int noteAt(const std::string& type, double n) { const int c = (int)modNotes(type).size() - 1; return std::clamp((int)std::lround(n * c), 0, c); }
double noteNorm(const std::string& type, double beats) {
  const auto& N = modNotes(type);
  size_t best = 0;
  auto off = [&](size_t i) { return std::fabs(std::log(std::max(1e-3, beats) / N[i].beats)); };
  for (size_t i = 1; i < N.size(); ++i) if (off(i) < off(best)) best = i;
  return (double)best / (double)(N.size() - 1);
}

const std::vector<ModDial>& modDials(const std::string& t) {
  static const ModDial one{def("a1", "Tool 1", "x%", 0, 1, .5), "v1"}, two{def("a2", "Tool 2", "x%", 0, 1, .5), "v2"}, by{def("by", "Later", "x%", 0, 1, .25), "la"};
  static const std::vector<ModDial> lfo = {{def("sync", "Rate", "", 0, 1, 4), "per", true}, {def("hz", "Rate (Hz)", "Hz", .02, 20, 1, true), "hz"},
                                           {def("ph", "Phase", "x%", 0, 1, 0), "ph"}, {def("sa", "Shape", "x%", 0, 1, al::shop::kShape), "sa"},
                                           {def("amt", "Amount", "x%", 0, 1, 1), "amt"}, one, two, by};
  static const std::vector<ModDial> rnd = {{def("sync", "Rate", "", 0, 1, 1), "per", true}, {def("amt", "Amount", "x%", 0, 1, 1), "amt"}, one, two, by};
  static const std::vector<ModDial> steps = {{def("sync", "Rate", "", 0, 1, 1), "per", true}, {def("n", "Steps", "n", 4, 16, 16, false, true), "n"},
                                             {def("gl", "Glide", "x%", 0, 1, .2), "gl"}, {def("amt", "Amount", "x%", 0, 1, 1), "amt"}, one, two, by};
  static const std::vector<ModDial> env = {{def("a", "Attack", "ms", 1, 4000, 10, true), "a"}, {def("d", "Decay", "ms", 1, 4000, 200, true), "dc"},
                                           {def("s", "Sustain", "x%", 0, 1, .6), "su"}, {def("r", "Release", "ms", 1, 8000, 300, true), "rl"},
                                           {def("amt", "Amount", "x%", 0, 1, 1), "amt"}, by};
  static const std::vector<ModDial> side = {{def("th", "Threshold", "dB", -60, 0, -40), "th"}, {def("at", "Attack", "ms", .1, 200, 5, true), "at"},
                                            {def("rl", "Release", "ms", 5, 2000, 120, true), "rl"}, {def("amt", "Amount", "x%", 0, 1, 1), "amt"}, by};
  static const std::vector<ModDial> sigil = {
      {def("sync", "Speed", "", 0, 1, 4), "per", true}, {def("hz", "Speed (Hz)", "Hz", .02, 20, .5, true), "hz"}, {def("turn", "Turn", "times", -8, 8, 0), "tu"},
      {def("ang", "Angle", "turns", 0, 1, 0), "ang"}, {def("size", "Size", "x%", 0, 2, 1), "size"}, {def("str", "Stretch", "x%", -1, 1, 0), "str"},
      {def("ro", "Round", "x%", 0, 1, 0), "ro"}, {def("re", "Wait", "x%", 0, 1, 0), "re"}, {def("mo", "Morph", "x%", 0, 1, 0), "mo"},
      {def("sk", "Shake", "x%", 0, 1, 0), "sk"}, {def("ph", "Start", "x%", 0, 1, 0), "ph"}, {def("pu", "Push", "x%", 0, 1, 0), "pu"},
      {def("amt", "Amount", "x%", 0, 1, 1), "amt"}};
  static const std::vector<ModDial> tide = {
      {def("sync", "Speed", "", 0, 1, 4), "per", true}, {def("hz", "Speed (Hz)", "Hz", .02, 20, .25, true), "hz"}, {def("wa", "Waves", "times", .25, 8, 1.5, true), "wa"},
      {def("ri", "Ripples", "x%", 0, 1, .3), "wr"}, {def("de", "Deep water", "x%", 0, 1, .5), "wd"}, {def("re", "Bounce back", "x%", 0, 1, 0), "wb"},
      {def("lv", "Water level", "x%", -1, 1, 0), "wl"}, {def("q", "Steps", "n", 0, 16, 0, false, true), "wq"}, {def("ph", "Start", "x%", 0, 1, 0), "ph"},
      {def("st", "Stones", "x%", 0, 1, 0), "ws"}, {def("wh", "Fall at", "x%", 0, 1, .5), "wp"}, {def("sp", "Ring speed", "times", .05, 4, .8, true), "wv"},
      {def("ca", "Calm after", "s", .1, 10, 1.2, true), "wc"}, {def("amt", "Amount", "x%", 0, 1, 1), "amt"}};
  static const std::vector<ModDial> weather = {
      {def("sync", "Pace", "", 0, 1, 16), "per", true}, {def("hz", "Pace (Hz)", "Hz", .005, 4, .1, true), "hz"}, {def("storm", "Storm", "x%", 0, 1, .45), "sto"},
      {def("rain", "Rain", "x%", 0, 1, .5), "rn"}, {def("gust", "Gusts", "x%", 0, 1, .2), "gu"}, {def("dlen", "Drop length", "beats", .05, 4, .4, true), "dl"},
      {def("px", "Place", "x%", 0, 1, .5), "px"}, {def("py", "North", "x%", 0, 1, .4), "py"}, {def("ph", "Shift", "lows", -8, 8, 0), "ph"},
      {def("amt", "Amount", "x%", 0, 1, 1), "amt"}};
  static const std::vector<ModDial> web = {
      {def("sync", "Swing", "", 0, 1, 1), "per", true}, {def("hz", "Swing (Hz)", "Hz", .02, 8, 2, true), "hz"}, {def("sw", "Swings", "times", .5, 16, 4, true), "sw"},
      {def("ho", "Together", "x%", 0, 1, .5), "ho"}, {def("pl", "Pluck", "x%", 0, 1, .6), "pl"}, {def("wi", "Wind", "x%", 0, 1, 0), "wi"},
      {def("amt", "Amount", "x%", 0, 1, 1), "amt"}, {def("gk", "Hand on knot", "n", 0, 16, 0, false, true), "gk"},
      {def("gx", "Pull left and right", "x%", -1, 1, 0), "gx"}, {def("gy", "Pull up and down", "x%", -1, 1, 0), "gy"}};
  static const std::vector<ModDial> pass = {{def("n", "Up to", "n", 2, 32, 4, false, true), "n"}, {def("amt", "Amount", "x%", 0, 1, 1), "amt"}};
  static const std::vector<ModDial> morph = {{def("px", "Left and right", "x%", 0, 1, .5), "px"}, {def("py", "Up and down", "x%", 0, 1, .5), "py"},
                                             {def("amt", "Amount", "x%", 0, 1, 1), "amt"}};
  static const std::vector<ModDial> prs = {{def("sm", "Smooth", "ms", 1, 500, 30, true), "rl"}, {def("amt", "Amount", "x%", 0, 1, 1), "amt"}, by};
  static const std::vector<ModDial> none;
  return t == "lfo" ? lfo : t == "rnd" ? rnd : t == "steps" ? steps : t == "env" ? env : t == "side" ? side : t == "sigil" ? sigil : t == "tide" ? tide : t == "weather" ? weather : t == "web" ? web : t == "morph" ? morph : t == "pass" ? pass : t == "prs" ? prs : none;
}
const ModDial* modDial(const std::string& type, const std::string& key) {
  static const ModDial d{def("d", "Depth", "x%", -1, 1, .35), "od"}, c{def("c", "Centre", "x%", -1, 1, 0), "oc"}, s{def("s", "Ahead", "x%", 0, 1, 0), "ah"}, u{def("s", "Place", "x%", 0, 1, .5), "ah"};
  if (type == "morph" && routeKey(key)) return nullptr;
  if (routeKey(key)) return key[0] == 'd' ? &d : type != "sigil" && type != "tide" && type != "weather" && type != "web" ? nullptr : key[0] == 'c' ? &c : type == "web" ? nullptr : type == "tide" ? &u : &s;
  for (const ModDial& q : modDials(type)) if (q.def.k == key) return &q;
  return nullptr;
}
bool modDialShows(const Value& m, const ModDial& d) {
  const std::string_view t = m.get("type").str();
  const Value p = m.get("p");
  if (d.def.k == "by") return p.get("how").str() == "later";
  if (m.get("of").isStr()) return false;  // a copy: the dials are the first one's
  if (d.def.k == "a1" || d.def.k == "a2") return modShop(m).f[d.def.k == "a2"] != al::shop::NONE;
  if (d.def.k == "sa" && t == "lfo") return num(p, "sh", 0) >= 7;
  if (t != "lfo" && t != "sigil" && t != "tide" && t != "weather" && t != "web") return true;
  const bool syn = num(p, "syn", 1) != 0;
  return d.notes ? syn : d.def.k == "hz" ? !syn : true;
}
std::string modTypeName(const std::string& t) {
  return t == "rnd" ? "Random" : t == "steps" ? "Steps" : t == "env" ? "Envelope" : t == "side" ? "Sidechain" : t == "vmap" ? "Vector Map" : t == "sigil" ? "Sigil" : t == "tide" ? "Tide" : t == "weather" ? "Weather" : t == "web" ? "Web" : t == "morph" ? "Morph pad" : t == "pass" ? "Pass count" : t == "prs" ? "Pressure" : "LFO";
}

int modIndex(const Value& M, const std::string& id) {
  for (size_t i = 0; i < M.size(); ++i) if (M.at(i).get("id").str() == id) return (int)i;
  return -1;
}
int modSeed(const Value& m) {  // two Randoms do not move together
  const Value s = m.get("p").get("sd");
  if (s.isNum()) return (int)s.num();
  unsigned h = 7;
  for (char ch : std::string(m.get("id").str())) h = h * 31 + (unsigned char)ch;
  return (int)(h % 97);
}
bool modCopies(const std::string& t) { return t == "lfo" || t == "rnd" || t == "steps" || t == "env" || t == "side" || t == "prs"; }
double modLater(const std::string& t) { return t == "rnd" || t == "steps" ? 4 : 1; }
int modSourceOf(const Value& M, const Value& m) {
  if (!m.get("of").isStr()) return -1;
  const int i = modIndex(M, std::string(m.get("of").str()));
  return i >= 0 && M.at((size_t)i).get("type").str() == m.get("type").str() && !M.at((size_t)i).get("of").isStr() ? i : -1;
}
Value modReal(const Value& M, const Value& m) {
  if (!m.get("of").isStr()) return m;
  const int i = modSourceOf(M, m);
  Value p = i < 0 ? m.get("p") : M.at((size_t)i).get("p");
  if (!p.isObj()) p = fm::emptyObj();
  if (i >= 0) {
    p = fm::objWith(p, fm::key("sd"), Value::num(modSeed(M.at((size_t)i))));  // the same chance
    for (const char* k : {"how", "by"}) p = m.get("p").find(k) ? fm::objWith(p, fm::key(k), m.get("p").get(k)) : fm::objWithout(p, fm::key(k));
  }
  Value o = fm::objWithout(fm::objWith(m, fm::key("p"), p), fm::key("of"));
  return i < 0 ? o : fm::objWith(o, fm::key("from"), M.at((size_t)i).get("id"));
}
Value modsReal(const Value& M) {
  bool any = false;
  for (size_t i = 0; i < M.size() && !any; ++i) any = M.at(i).get("of").isStr();
  if (!any) return M;
  std::vector<Value> xs;
  for (size_t i = 0; i < M.size(); ++i) xs.push_back(modReal(M, M.at(i)));
  return fm::makeArr(std::move(xs));
}
void modsAlone(const Value& M, std::vector<Value>& kept) {
  for (Value& m : kept) {
    if (!m.get("of").isStr()) continue;
    const std::string_view of = m.get("of").str();
    if (std::none_of(kept.begin(), kept.end(), [&](const Value& k) { return k.get("id").str() == of; })) m = fm::objWithout(modReal(M, m), fm::key("from"));
  }
}
Value modsWithout(const Value& M, size_t at) {
  std::vector<Value> xs;
  for (size_t i = 0; i < M.size(); ++i) if (i != at) xs.push_back(M.at(i));
  modsAlone(M, xs);
  return fm::makeArr(std::move(xs));
}
al::shop::Par modShop(const Value& m) {
  al::shop::Par o;
  const std::string_view t = m.get("type").str();
  if (t != "lfo" && t != "rnd" && t != "steps") return o;
  const Value p = m.get("p");
  for (int i = 0; i < 2; ++i) {
    o.f[i] = al::shop::toolOf(std::string(p.get(i ? "f2" : "f1").str()).c_str());
    o.a[i] = num(p, i ? "a2" : "a1", .5);
  }
  o.round = t == "lfo" ? 1 : 4;
  o.seed = (unsigned)modSeed(m) + 11;
  return o;
}
namespace {
int routeOf(const Value& R, const std::string& pid) {
  for (size_t i = 0; i < R.size(); ++i) if (R.at(i).get("pid").str() == pid) return (int)i;
  return -1;
}
}  // namespace
double modDialValue(const Value& m, const std::string& key) {
  const ModDial* q = modDial(std::string(m.get("type").str()), key);
  if (!q) return 0;
  if (!routeKey(key)) return num(m.get("p"), key, q->def.def);
  const int r = routeOf(m.get("routes"), key.substr(2));
  return r < 0 ? q->def.def : num(m.get("routes").at((size_t)r), key.substr(0, 1), q->def.def);
}
Value modDialSet(const Value& m, const std::string& key, double v) {
  if (!routeKey(key)) return fm::objWith(m, fm::key("p"), fm::objWith(m.get("p").isObj() ? m.get("p") : fm::emptyObj(), fm::key(key), Value::num(v)));
  const Value R = m.get("routes");
  const int at = routeOf(R, key.substr(2));
  if (at < 0) return m;
  std::vector<Value> xs;
  for (size_t i = 0; i < R.size(); ++i) xs.push_back((int)i == at ? fm::objWith(R.at(i), fm::key(key.substr(0, 1)), Value::num(v)) : R.at(i));
  return fm::objWith(m, fm::key("routes"), fm::makeArr(std::move(xs)));
}
std::string modPid(const std::string& t, const std::string& m, const std::string& key) { return "m:" + t + ":" + m + ":" + key; }
bool modPidParts(const std::string& pid, std::string& track, std::string& mod, std::string& key) {
  if (pid.rfind("m:", 0) != 0) return false;
  const size_t a = pid.find(':', 2), b = a == std::string::npos ? a : pid.find(':', a + 1);
  if (b == std::string::npos) return false;
  track = pid.substr(2, a - 2); mod = pid.substr(a + 1, b - a - 1); key = pid.substr(b + 1);
  return true;
}
size_t modMost(const Value& m) { return isMp(m) ? 0 : isWb(m) ? kWbOutputs : isVm(m) || isSg(m) || isTm(m) || isWt(m) ? kVmOutputs : 100000; }
bool modFull(const Value& m) { return m.get("routes").size() >= modMost(m); }

bool modLoops(const Value& M, const std::string& mod, const std::string& pid) {
  std::vector<std::string> todo{pid}, seen;
  std::string t, m, k;
  while (!todo.empty()) {
    const std::string p = todo.back();
    todo.pop_back();
    if (!modPidParts(p, t, m, k)) continue;
    if (m == mod) return true;
    if (!routeKey(k))  // its copies move with its dials (one of their depths is only their own)
      for (size_t c = 0; c < M.size(); ++c) if (M.at(c).get("of").str() == m && !m.empty()) todo.push_back(modPid(t, std::string(M.at(c).get("id").str()), "by"));
    if (std::count(seen.begin(), seen.end(), m)) continue;
    seen.push_back(m);
    const int i = modIndex(M, m);
    const Value R = i < 0 ? Value() : M.at((size_t)i).get("routes");
    for (size_t r = 0; r < R.size(); ++r) todo.push_back(std::string(R.at(r).get("pid").str()));
  }
  return false;
}

}  // namespace fn::song
