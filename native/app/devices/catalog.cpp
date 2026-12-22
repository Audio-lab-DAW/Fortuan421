// Fortuan Native (task NUI stage 9): the device catalog (see catalog.h).
#include "devices/catalog.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cctype>
#include <set>

#include "core/ui/resources.h"
#include "frame/json.h"

namespace fn::dev {
using frame::Json;

double ParamDef::toNorm(double v) const {
  v = std::clamp(v, std::min(lo, hi), std::max(lo, hi));
  if (hi == lo) return 0;
  if (log && lo > 0 && hi > 0) return std::log(v / lo) / std::log(hi / lo);
  return (v - lo) / (hi - lo);
}

double ParamDef::fromNorm(double t) const {
  t = std::clamp(t, 0.0, 1.0);
  double v = (log && lo > 0 && hi > 0) ? lo * std::pow(hi / lo, t) : lo + (hi - lo) * t;
  if (count || unit == "n" || unit == "st" || unit == "semi" || unit == "ph:n" || (unit == "x" && hi - lo > 8)) v = std::round(v);
  return v;
}

// One number style on every dial (task W1-F): a space before the unit, at most 3 significant digits, no decimals on
// counts and percents, "off" at the bottom of a level that can be off. `unit` is the page's name for a kind of number,
// often a code ("ms1", "ph:off"): this is the one place that turns it into what is shown.
static std::string number(double v, int dec) {
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", dec, v);
  std::string s = b;
  if (!s.empty() && s[0] == '-' && s.find_first_not_of("-0.") == std::string::npos) s = s.substr(1);  // "-0.0"
  if (!s.empty() && s[0] == '-') s = "\xE2\x88\x92" + s.substr(1);  // the page's minus sign
  return s;
}

std::string ParamDef::format(double v) const {
  std::string u = unit;
  if (const size_t c = u.find(':'); c != std::string::npos && c > 0) u = u.substr(c + 1);
  const double a = std::fabs(v), span = hi - lo;
  auto digits = [&](double x) { x = std::fabs(x); return x >= 99.95 ? 0 : x >= 9.995 ? 1 : 2; };  // 3 significant digits
  // kinds of numbers
  if (count || u == "n") return number(std::round(v), 0);
  if (u == "off") return v <= lo + 0.05 ? "off" : number(v, 1) + " dB";
  if (u == "inf") return v >= hi - 0.5 ? "infinite" : number(v, 0) + " %";
  if (u == "pan" || u == "C") return std::fabs(v) < 0.005 ? "C" : number(a * 100, 0) + (v < 0 ? " L" : " R");
  if (u == "x%" || (u == "%" && span <= 4)) return number(v * 100, 0) + " %";  // kept as a share of 1
  if (u == "%") return number(v, 0) + " %";
  if (u == "Hz" || u == "Hz1" || u == "hz2" || u == "hz") {
    if (a >= 999.5) return number(v / 1000, digits(v / 1000)) + " kHz";
    return number(v, a >= 19.95 ? 0 : digits(v)) + " Hz";
  }
  if (u == "s" || u == "s1") return a < 0.9995 ? number(v * 1000, a < 0.00995 ? 1 : 0) + " ms" : number(v, digits(v)) + " s";
  if (u == "ms" || u == "ms1" || u == "sdlM") return a >= 999.5 ? number(v / 1000, digits(v / 1000)) + " s" : number(v, a < 9.95 ? 1 : 0) + " ms";
  if (u == "vxsp") return v < 1 ? "hard" : number(v, 0) + " ms";
  if (u == "dB" || u == "LUFS" || u == "dBTP" || u == "dB a turn") return number(v, 1) + " " + u;
  if (u == "turn") return number(v, 1) + " dB a turn";
  if (u == "oct" && (label == "Slope")) return number(v, 1) + " dB/oct";
  if (u == "st" || u == "vxst") return number(v, std::fabs(v - std::round(v)) < 0.05 ? 0 : 1) + " st";
  if (u == "ct") return number(v, 0) + " ct";
  if (u == "deg" || u == "\xC2\xB0") return number(v, 0) + "\xC2\xB0";
  if (u == ":1") return number(v, 1) + ":1";
  if (u == "/s") return number(v, 0) + " /s";
  if (u == "bit" || u == "bands") return number(v, 0) + " " + u;
  if (u == "stg") return number(v, 0) + " stages";
  if (u == "Suns") {
    if (a >= 1e6) return number(v / 1e6, a < 1e7 ? 1 : 0) + " million Suns";
    if (a >= 1e3) return number(v / 1e3, 0) + " thousand Suns";
    return number(v, 0) + (v < 1.5 ? " Sun" : " Suns");
  }
  if (u == "Cubic") {  // the lattice's shape, between four forms
    static const char* const n[] = {"Cubic", "Hex", "Quasi", "Harmonic"};
    const double x = std::clamp(v, 0.0, 100.0) / 100 * 3;
    const int i = (int)std::round(x);
    return std::fabs(x - i) < 0.08 ? n[i] : std::string(n[(int)x]) + " to " + n[std::min(3, (int)x + 1)];
  }
  if (u.rfind("a = ", 0) == 0) return "a = " + number(v, v >= 0.99 ? 3 : 2);
  if (u == "x" || u == "rx" || u.rfind("\xC3\x97", 0) == 0) return number(v, digits(v)) + "\xC3\x97";
  if (u == "f1" || u == "sd" || u == "crks" || u == "/16" || u.empty()) return number(v, u == "f1" && a >= 0.95 ? 1 : digits(v));
  return number(v, digits(v)) + " " + u;
}

// the page's short names that are abbreviations, in capitals; whole-number controls that carry no unit
static std::string shownLabel(std::string l) {
  static const std::pair<const char*, const char*> kWords[] = {{"Rms", "RMS"}, {"Hpf", "HPF"}, {"Lpf", "LPF"}, {"Lfo", "LFO"}, {"Eq", "EQ"}, {"Fm", "FM"}};
  for (auto& [from, to] : kWords) if (l == from) return to;
  return l;
}
static bool isCount(const ParamDef& p) {
  static const std::set<std::string> kCounts = {"Voices", "Hands", "Burst", "Grains", "Balls", "Steps", "Octave", "Lowest", "Highest", "Uni",
                                                "Emissions", "Fission", "Seed", "Folds", "Loop", "Modes", "Ripples", "Hot spots", "Orbits"};
  auto whole = [](double x) { return x == std::floor(x); };
  return p.unit.empty() && whole(p.lo) && whole(p.hi) && whole(p.def) && kCounts.count(p.label);
}

const ParamDef* DeviceDef::param(const std::string& k) const {
  for (auto& p : params) if (p.k == k) return &p;
  return nullptr;
}
const ChoiceDef* DeviceDef::choice(const std::string& k) const {
  for (auto& c : choices) if (c.k == k) return &c;
  return nullptr;
}

static SkColor css(const std::string& s, SkColor d) {
  if (s.size() == 7 && s[0] == '#') return 0xff000000u | (uint32_t)std::strtoul(s.c_str() + 1, nullptr, 16);
  return d;
}

Family familyOf(const std::string& t, const std::string& g, bool inst) {
  auto in = [&](std::initializer_list<const char*> l) { for (auto* x : l) if (t == x) return true; return false; };
  if (t == "vst3") return Family::Plugin;
  if (in({"rmat", "fila", "latt", "mlth", "topo", "prism", "pno"})) return Family::Physical;
  if (inst) {
    if (in({"cortex", "vxsyn", "vxkit"})) return Family::Pitch;
    if (g.rfind("Drums", 0) == 0) return Family::Drums;
    if (g.rfind("Bass", 0) == 0) return Family::Bass;
    if (g.rfind("Sampl", 0) == 0) return Family::Sampler;
    return Family::Synth;
  }
  if (in({"eq", "filter", "filter2", "afilt", "comb"})) return Family::Eq;
  if (in({"drive", "sat", "crush", "dbus", "clip"})) return Family::Drive;
  if (in({"reverb", "hall", "conv", "blur", "clouds", "bhole"})) return Family::Space;
  if (in({"imager", "ftrot", "ftrack", "sdly"})) return Family::Stereo;
  if (in({"pshift", "pcorr", "voice", "cortex", "snps", "vocoder"})) return Family::Pitch;
  if (g == "Dynamics") return Family::Dynamics;
  if (g.rfind("Delay", 0) == 0) return Family::Delay;
  if (g == "Analysis") return Family::Analysis;
  if (g == "MIDI") return Family::Midi;
  if (g.rfind("Stereo", 0) == 0) return Family::Stereo;
  if (g.rfind("Tone", 0) == 0 || g.rfind("EQ", 0) == 0) return Family::Eq;
  if (g.rfind("Colour", 0) == 0) return Family::Drive;
  return Family::Modulation;
}

const char* familyName(Family f) {
  static const char* n[] = {"dynamics", "eq", "delay", "space", "modulation", "drive", "analysis", "stereo", "midi",
                            "pitch", "physical", "synth", "bass", "drums", "sampler", "plugin"};
  return n[(int)f];
}

// The layout rule for devices whose page panel has no declared tabs: sections when the page has them, else the
// dials first, then the sliders; more than 10 controls go onto tabs of at most 8 (Ilja's standard: tabs on top).
static void makeTabs(DeviceDef& d, const Json* tabs, const Json* sec) {
  std::map<std::string, Section> byName;
  std::vector<std::string> order;
  std::set<std::string> placed;
  if (sec && sec->type == Json::Arr)
    for (auto& s : sec->a) {
      Section x;
      x.name = s.get("name");
      if (auto* p = s.find("p")) for (auto& k : p->a) if (d.param(k.s)) x.params.push_back(k.s);
      if (auto* p = s.find("sel")) for (auto& k : p->a) if (d.choice(k.s)) x.choices.push_back(k.s);
      if (x.params.empty() && x.choices.empty()) continue;
      order.push_back(x.name);
      byName[x.name] = x;
    }
  auto take = [&](Section s) {
    for (auto& k : s.params) placed.insert(k);
    for (auto& k : s.choices) placed.insert("c:" + k);
    return s;
  };
  if (tabs && tabs->type == Json::Arr && !byName.empty()) {
    for (auto& t : tabs->a) {
      Tab tab;
      tab.name = t.get("name");
      tab.tip = t.get("tip");
      if (auto* g = t.find("groups"))
        for (auto& col : g->a)
          for (auto& n : col.a)
            if (byName.count(n.s) && !placed.count(n.s)) {
              tab.sections.push_back(take(byName[n.s]));
              placed.insert(n.s);
            }
      if (!tab.sections.empty()) d.tabs.push_back(tab);
    }
  } else if (!byName.empty()) {
    int count = 0;
    Tab cur;
    for (auto& n : order) {
      auto& s = byName[n];
      int c = (int)(s.params.size() + s.choices.size());
      if (!cur.sections.empty() && count + c > 12) {
        cur.name = cur.sections[0].name;
        d.tabs.push_back(cur);
        cur = Tab();
        count = 0;
      }
      cur.sections.push_back(take(s));
      count += c;
    }
    if (!cur.sections.empty()) {
      cur.name = d.tabs.empty() ? "Main" : cur.sections[0].name;
      d.tabs.push_back(cur);
    }
  }
  // what no section holds: dials, then sliders, then choices
  std::vector<std::string> rest, restC;
  for (auto& p : d.params) if (p.dial && !placed.count(p.k)) rest.push_back(p.k);
  for (auto& p : d.params) if (!p.dial && !placed.count(p.k)) rest.push_back(p.k);
  for (auto& c : d.choices) if (!placed.count("c:" + c.k)) restC.push_back(c.k);
  if (rest.empty() && restC.empty()) return;
  static const char* names[] = {"Main", "More", "Shape", "Detail", "Extra", "Fine", "Deep", "Last"};
  const size_t per = (rest.size() + restC.size() > 10) ? 8 : 64;
  size_t i = 0;
  int n = d.tabs.empty() ? 0 : 1;
  if (!d.tabs.empty() && rest.size() + restC.size() <= 6) {  // a few left over: onto the last tab
    Section s{"Other", rest, restC};
    d.tabs.back().sections.push_back(s);
    return;
  }
  while (i < rest.size() || (i == rest.size() && !restC.empty())) {
    Tab t;
    t.name = names[std::min(n++, 7)];
    Section s;
    s.name = t.name;
    for (size_t j = 0; j < per && i < rest.size(); ++j) s.params.push_back(rest[i++]);
    if (i >= rest.size() && s.params.size() + restC.size() <= per + 4) {
      s.choices = restC;
      restC.clear();
    }
    t.sections.push_back(s);
    d.tabs.push_back(t);
    if (i >= rest.size() && !restC.empty()) {
      Tab c;
      c.name = names[std::min(n++, 7)];
      c.sections.push_back(Section{"Options", {}, restC});
      d.tabs.push_back(c);
      restC.clear();
    }
    if (i >= rest.size() && restC.empty()) break;
  }
}

static DeviceDef readDef(const Json& j, bool inst) {
  DeviceDef d;
  d.type = j.get("type");
  d.name = j.get("name", d.type);
  d.group = j.get("group");
  d.desc = j.get("desc");
  d.inst = inst;
  d.midi = j.find("midi") && j.find("midi")->boolean();
  d.color = css(j.get("color"), 0xff8a93a6);
  d.family = familyOf(d.type, d.group, inst);
  if (auto* p = j.find("p"))
    for (auto& x : p->a) {
      ParamDef q;
      q.k = x.get("k");
      q.label = x.get("l", q.k);
      q.dial = x.find("dial") ? x.find("dial")->boolean(true) : true;
      if (auto* s = x.find("s"); s && s->a.size() >= 5) {
        q.lo = s->a[0].num();
        q.hi = s->a[1].num();
        q.def = s->a[2].num();
        q.unit = s->a[3].str();
        q.log = s->a[4].num() != 0;
      }
      q.count = isCount(q);
      q.label = shownLabel(q.label);
      d.params.push_back(q);
    }
  if (auto* s = j.find("sel"); s && s->type == Json::Arr)
    for (auto& x : s->a) {
      ChoiceDef c;
      c.k = x.get("k");
      c.label = x.get("l", c.k);
      c.check = x.find("chk") && x.find("chk")->boolean();
      if (c.label.size() > 22 || c.label.empty()) {  // a long description as the name: show the key instead
        c.label = c.k;
        if (!c.label.empty()) c.label[0] = (char)std::toupper((unsigned char)c.label[0]);
      }
      if (auto* o = x.find("o"))
        for (auto& v : o->a)
          if (v.a.size() >= 2) c.opts.push_back({v.a[0].str(), v.a[1].str()});
      if (c.check || !c.opts.empty()) d.choices.push_back(c);
    }
  if (auto* p = j.find("presets"))
    for (auto& x : p->a) {
      Preset q;
      q.id = x.get("id");
      q.name = x.get("name", q.id);
      if (auto bar = q.name.find('|'); bar != std::string::npos) {
        q.folder = q.name.substr(0, bar);
        q.name = q.name.substr(bar + 1);
      }
      if (auto* bs = x.find("bands"); bs && bs->type == Json::Arr) {
        q.hasBands = true;
        for (auto& b : bs->a)
          if (b.a.size() >= 4) q.bands.push_back(Band{b.a[0].str(), b.a[1].num(), b.a[2].num(), b.a[3].num(), true});
      }
      if (auto* v = x.find("v"))
        for (auto& [k, val] : v->o) {
          if (val.type == Json::Num) q.num[k] = val.n;
          else if (val.type == Json::Str) q.text[k] = val.s;
          else if (val.type == Json::Bool) q.text[k] = val.b ? "1" : "0";
        }
      d.presets.push_back(q);
    }
  makeTabs(d, j.find("tabs"), j.find("sec"));
  if (d.tabs.empty()) d.tabs.push_back(Tab{"Main", "", {}});
  return d;
}

bool Catalog::load(const std::string& text) {
  bool ok = false;
  Json j = Json::parse(text, &ok);
  if (!ok) return false;
  fFx.clear();
  fInst.clear();
  pageVersion = j.get("version");
  if (auto* a = j.find("fx")) for (auto& x : a->a) fFx.push_back(readDef(x, false));
  if (auto* a = j.find("inst")) for (auto& x : a->a) fInst.push_back(readDef(x, true));
  return !fFx.empty();
}

const Catalog& Catalog::get() {
  static Catalog c = [] {
    Catalog k;
    if (auto* b = res::find("devices/catalog.json")) k.load(std::string((const char*)b->data, b->size));
    return k;
  }();
  return c;
}

const DeviceDef* Catalog::fx(const std::string& t) const {
  for (auto& d : fFx) if (d.type == t) return &d;
  return nullptr;
}
const DeviceDef* Catalog::inst(const std::string& t) const {
  for (auto& d : fInst) if (d.type == t) return &d;
  return nullptr;
}

std::vector<Catalog::Group> Catalog::groups(bool inst) const {
  std::vector<Group> g;
  for (auto& d : inst ? fInst : fFx) {
    auto it = std::find_if(g.begin(), g.end(), [&](const Group& x) { return x.name == d.group; });
    if (it == g.end()) {
      g.push_back({d.group, d.color, {}});
      it = g.end() - 1;
    }
    it->items.push_back(&d);
  }
  return g;
}

double DeviceState::get(const DeviceDef& d, const std::string& k) const {
  auto it = v.find(k);
  if (it != v.end()) return it->second;
  auto* p = d.param(k);
  return p ? p->def : 0;
}

DeviceState DeviceState::fresh(const DeviceDef& d, const std::string& id) {
  DeviceState s;
  s.id = id;
  s.type = d.type;
  s.inst = d.inst;
  for (auto& p : d.params) s.v[p.k] = p.def;
  for (auto& c : d.choices) s.s[c.k] = c.check ? "0" : (c.opts.empty() ? "" : c.opts[0].first);
  if (d.type == "eq")  // the page's new Pro EQ (index.html, type==='eq' p.bands)
    s.bands = {{"highpass", 30, .7, 0, false}, {"lowshelf", 120, .7, 0, true}, {"peaking", 400, 1, 0, true},
               {"peaking", 1500, 1, 0, true}, {"peaking", 5000, 1, 0, true}, {"highshelf", 10000, .7, 0, true},
               {"lowpass", 18000, .7, 0, false}};
  return s;
}

void DeviceState::apply(const DeviceDef& d, const Preset& p) {
  for (auto& [k, x] : p.num)
    if (auto* q = d.param(k)) v[k] = std::clamp(x, std::min(q->lo, q->hi), std::max(q->lo, q->hi));
  for (auto& [k, x] : p.text) s[k] = x;
  if (p.hasBands) bands = p.bands;
  preset = p.id;
}

const std::vector<std::string> kBandTypes = {"peaking", "lowshelf", "highshelf", "highpass", "lowpass", "notch", "bandpass", "tilt"};

const char* bandTypeName(const std::string& t) {
  if (t == "peaking") return "Bell";
  if (t == "lowshelf") return "Low shelf";
  if (t == "highshelf") return "High shelf";
  if (t == "highpass") return "Low cut";
  if (t == "lowpass") return "High cut";
  if (t == "notch") return "Notch";
  if (t == "bandpass") return "Band pass";
  if (t == "tilt") return "Tilt shelf";
  return "Band";
}

double Band::db(double hz, double sr) const {
  if (!on) return 0;
  const double kPi = 3.14159265358979;
  double w0 = 2 * kPi * std::clamp(f, 10.0, sr * 0.49) / sr, cw = std::cos(w0), sw = std::sin(w0);
  double Q = std::max(0.1, q), alpha = sw / (2 * Q);
  double gain = g;
  std::string type = t;
  if (type == "tilt") { type = "highshelf"; }
  double A = std::pow(10.0, gain / 40);
  double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
  if (type == "peaking") {
    b0 = 1 + alpha * A; b1 = -2 * cw; b2 = 1 - alpha * A; a0 = 1 + alpha / A; a1 = -2 * cw; a2 = 1 - alpha / A;
  } else if (type == "lowshelf" || type == "highshelf") {
    double sa = 2 * std::sqrt(A) * alpha, s = type == "lowshelf" ? 1 : -1;
    b0 = A * ((A + 1) - s * (A - 1) * cw + sa);
    b1 = s * 2 * A * ((A - 1) - s * (A + 1) * cw);
    b2 = A * ((A + 1) - s * (A - 1) * cw - sa);
    a0 = (A + 1) + s * (A - 1) * cw + sa;
    a1 = -s * 2 * ((A - 1) + s * (A + 1) * cw);
    a2 = (A + 1) + s * (A - 1) * cw - sa;
  } else if (type == "highpass") {
    b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = (1 + cw) / 2; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha;
  } else if (type == "lowpass") {
    b0 = (1 - cw) / 2; b1 = 1 - cw; b2 = (1 - cw) / 2; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha;
  } else if (type == "notch") {
    b0 = 1; b1 = -2 * cw; b2 = 1; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha;
  } else if (type == "bandpass") {
    b0 = alpha; b1 = 0; b2 = -alpha; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha;
  }
  double w = 2 * kPi * hz / sr, c1 = std::cos(w), s1 = std::sin(w), c2 = std::cos(2 * w), s2 = std::sin(2 * w);
  double nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2);
  double dr = a0 + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
  double m = std::sqrt((nr * nr + ni * ni) / std::max(1e-30, dr * dr + di * di));
  double db = 20 * std::log10(std::max(1e-9, m));
  if (type == "highpass" || type == "lowpass") db *= 2;  // the page's default 24 dB/oct slope for the cuts
  return db;
}

}  // namespace fn::dev
