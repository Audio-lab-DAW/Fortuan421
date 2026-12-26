// Fortuan Native (task NUI stage 9): the device catalog (see catalog.h).
#include "devices/catalog.h"
#include "devices/design.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cctype>
#include <memory>
#include <set>

#include "core/note_name.h"
#include "core/ui/resources.h"
#include "devices/drum_pads.h"
#include "devices/mouth_kit.h"
#include "frame/json.h"
#include "json.h"

namespace fn::dev {
namespace {
void nameNote(ChoiceDef& c, std::pair<std::string, std::string>& o) {
  if (c.k == "knote") if (const auto n = readNote(o.first, kEngineMiddleC)) o.second = noteName(*n);
}
}  // namespace
using frame::Json;

static double gRate = 48000;
double soundRate() { return gRate; }
void setSoundRate(double hz) { if (hz >= 8000 && hz <= 768000) gRate = hz; }
std::string delayText(double ms, bool samples) {  // the page's sdlTxt
  char b[40];
  if (samples) std::snprintf(b, sizeof b, "%ld", std::labs(std::lround(ms * gRate / 1000)));
  else std::snprintf(b, sizeof b, "%.*f", std::fabs(ms) < 10 ? 2 : 1, std::fabs(ms));
  std::string s = b;
  if (s.find('.') != std::string::npos) { while (s.back() == '0') s.pop_back(); if (s.back() == '.') s.pop_back(); }
  return (s == "0" ? "" : ms > 0 ? "+" : "\xE2\x88\x92") + s + (samples ? " smp" : " ms");
}

double ParamDef::toNorm(double v) const {
  v = std::clamp(v, std::min(lo, hi), std::max(lo, hi));
  if (hi == lo) return 0;
  if (log && lo > 0 && hi > 0) return std::log(v / lo) / std::log(hi / lo);
  return (v - lo) / (hi - lo);
}

double ParamDef::fromNorm(double t) const {
  t = std::clamp(t, 0.0, 1.0);
  double v = (log && lo > 0 && hi > 0) ? lo * std::pow(hi / lo, t) : lo + (hi - lo) * t;
  if (unit == "sdlM") v = std::round(v * 100) / 100;
  if (count || unit == "n" || unit == "note" || unit == "st" || unit == "semi" || unit == "ph:n" || (unit == "x" && hi - lo > 8)) v = std::round(v);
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
  if (u == "sdlM") return delayText(v, false);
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
  if (u == "ms" || u == "ms1") return a >= 999.5 ? number(v / 1000, digits(v / 1000)) + " s" : number(v, a < 9.95 ? 1 : 0) + " ms";
  if (u == "vxsp") return v < 1 ? "hard" : number(v, 0) + " ms";
  if (u == "dB" || u == "LUFS" || u == "dBTP") return number(v, 1) + " " + u;
  if (u == "turn" || u == "dB a turn") return number(v, 1) + " dB";  // lost with each turn round the hole
  if (u == "oct" && (label == "Slope")) return number(v, 1) + " dB/oct";
  if (u == "st" || u == "vxst") return number(v, std::fabs(v - std::round(v)) < 0.05 ? 0 : 1) + " st";
  if (u == "ct") return number(v, 0) + " ct";
  if (u == "deg" || u == "\xC2\xB0") return number(v, 0) + "\xC2\xB0";
  if (u == ":1") return number(v, 1) + ":1";
  if (u == "/s") return number(v, 0) + " /s";
  if (u == "bit") return number(v, 0) + " bit";
  if (u == "bands") return number(v, 0);
  if (u == "stg") return number(v, 0) + " stages";
  if (u == "Suns") {
    if (a >= 1e6) return number(v / 1e6, a < 1e7 ? 1 : 0) + " million";
    if (a >= 1e3) return number(v / 1e3, 0) + " thousand";
    return number(v, 0) + (v < 1.5 ? " Sun" : " Suns");
  }
  if (u == "note") return noteName((int)std::lround(v));  // a MIDI note by its name (group Ringing and feedback)
  if (u == "season" || u == "wood") {  // Ceiba: places between names
    static const std::vector<std::string> year = {"Spring", "Summer", "Autumn", "Winter"}, stuff = {"Soft wood", "Hard wood", "Metal", "Glass"};
    const auto& n = u == "wood" ? stuff : year;
    const double x = std::clamp((v - lo) / std::max(1e-9, hi - lo), 0.0, 1.0) * 3;
    const int i = std::min(2, (int)x);
    const double f = x - i;
    if (f < .13) return n[(size_t)i];
    if (f > .87) return n[(size_t)i + 1];
    const std::string next = n[(size_t)i + 1];
    if (u == "season") return std::string("To ") + (char)std::tolower(next[0]) + next.substr(1);
    static const char* const brief[] = {"Soft ", "Hard ", "Metal "};
    return brief[i] + number(f * 100, 0) + "%";
  }
  if (u == "type") {  // one dial through every filter: the four it passes, and which two it stands between
    static const char* const n[] = {"Low", "Band", "High", "Notch"};
    const double x = std::clamp(v, 0.0, 100.0) / 100 * 3;
    const int i = (int)std::round(x);
    return std::fabs(x - i) < 0.06 ? n[i] : std::string(n[(int)x]) + "/" + (x > 2 ? "Not" : n[(int)x + 1]);
  }
  if (u == "plate") return v < 1 ? "Plate" : v > 99 ? "Skin" : number(v, 0) + " % skin";
  if (u == "tone") return a < 0.5 ? "Flat" : (v < 0 ? "Darker " : "Thinner ") + number(a, 0);
  if (u == "Cubic") {  // the lattice's shape, between four forms
    static const char* const n[] = {"Cubic", "Hex", "Quasi", "Harmonic"};
    const double x = std::clamp(v, 0.0, 100.0) / 100 * 3;
    const int i = (int)std::round(x);
    return std::fabs(x - i) < 0.08 ? n[i] : std::string(n[(int)x]) + "/" + (x > 2 ? "Har" : n[(int)x + 1]);
  }
  if (u.rfind("a = ", 0) == 0) return "a = " + number(v, v >= 0.99 ? 3 : 2);
  if (u == "x" || u == "rx" || u.rfind("\xC3\x97", 0) == 0) return number(v, digits(v)) + "\xC3\x97";
  if (u == "f1" || u == "sd" || u == "crks" || u == "/16" || u.empty()) return number(v, u == "f1" && a >= 0.95 ? 1 : digits(v));
  return number(v, digits(v)) + " " + u;
}

// the page's short names that are abbreviations, in capitals; whole-number controls that carry no unit
static std::string shownLabel(std::string l) {
  static const std::pair<const char*, const char*> kWords[] = {{"Rms", "RMS"}, {"Hpf", "HPF"}, {"Lpf", "LPF"}, {"Lfo", "LFO"}, {"Eq", "EQ"}, {"Fm", "FM"},
                                                                {"A4 reference", "A reference"}};  // the A of 440 Hz, whatever its octave is called
  for (auto& [from, to] : kWords) if (l == from) return to;
  return l;
}
// A count of things (voices, steps, octaves): it clicks from one to the next and shows notches, blocks or its number in
// the cap. The unit "n" alone does not say so: note numbers, velocities and semitones have it too, and stay smooth dials.
static bool isCount(const ParamDef& p) {
  static const std::set<std::string> kCounts = {"Voices", "Hands", "Burst", "Grains", "Balls", "Steps", "Octave", "Lowest", "Highest", "Uni",
                                                "Emissions", "Fission", "Seed", "Folds", "Loop", "Modes", "Ripples", "Hot spots", "Orbits",
                                                "Octaves", "Pattern length", "Count", "Hits", "Rotate", "Echo repeats", "Bands", "Bounces", "Harmonics",
                                                "Unison", "A unison", "B unison", "A octave", "B octave", "Sub octave", "Birds", "Flock",
                                                "Branches", "Pieces"};  // group Ringing and feedback: Ceiba, Obsidian
  auto whole = [](double x) { return x == std::floor(x); };
  static const auto counted = [](const std::string& l) { return l.rfind("Bead ", 0) == 0 || l.rfind("Bird ", 0) == 0 || l == "Loop length" || l == "Birds" || l == "Flight" || l == "Luck"; };  // creative devices, group Time: Abacus, Colibri
  return (p.unit.empty() || p.unit == "n") && whole(p.lo) && whole(p.hi) && whole(p.def) && (kCounts.count(p.label) || counted(p.label));
}

const ParamDef* DeviceDef::param(const std::string& k) const {
  for (auto& p : params) if (p.k == k) return &p;
  for (const ParamDef* p : common()) if (p->k == k) return p;
  return nullptr;
}
bool DeviceDef::blends() const {
  static const std::set<std::string> k = {"eq", "filter", "side", "ott", "limit", "gate", "shaper", "ftvs", "ftms", "ftsf", "ftrot", "ftrack",
                                          "util", "imager", "mband", "deess", "tstop", "duck", "vst3"};
  return !inst && !midi && (plug() || k.count(type));
}
bool DeviceDef::parts() const { return !inst && !midi && type != "spec" && type != "loud" && type != "tuner" && type != "measure" && type != "sdly"; }
std::vector<const ParamDef*> DeviceDef::common() const {
  static const ParamDef gain{"og", "Gain", "dB", -24, 24, 0, false, true, false, "turns this device up or down, after everything it does"};
  static const ParamDef mix{"omx", "Mix", "%", 0, 100, 100, false, true, false, "how much of the untouched sound comes back in"};
  static const ParamDef second = [] { ParamDef q = gain; q.label = "Device gain"; return q; }();  // the Limiter and others have a Gain of their own
  static const ParamDef low{"olc", "Effect low cut", "Hz", 20, 2000, 20, true, true, false, "cuts the bass of what this effect does, the untouched sound keeps its bass"};
  static const ParamDef high{"ohc", "Effect high cut", "Hz", 1000, 20000, 20000, true, true, false, "cuts the treble of what this effect does, the untouched sound keeps its treble"};
  if (midi) return {};
  const ParamDef* g = &gain;
  for (auto& p : params) if (p.k == "og") g = nullptr; else if (g && p.label == gain.label) g = &second;
  std::vector<const ParamDef*> o;
  if (blends()) o.push_back(&mix);
  if (g) o.push_back(g);
  if (parts()) { o.push_back(&low); o.push_back(&high); }
  return o;
}
const ChoiceDef* DeviceDef::choice(const std::string& k) const {
  for (auto& c : choices) if (c.k == k) return &c;
  return nullptr;
}

static SkColor css(const std::string& s, SkColor d) {
  if (s.size() == 7 && s[0] == '#') return 0xff000000u | (uint32_t)std::strtoul(s.c_str() + 1, nullptr, 16);
  return d;
}

bool silentEffect(const std::string& t) { return t == "cortex"; }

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
  if (in({"eq", "filter", "filter2", "afilt", "comb", "tide"})) return Family::Eq;
  if (in({"drive", "sat", "crush", "dbus", "clip"})) return Family::Drive;
  if (in({"reverb", "hall", "conv", "blur", "clouds", "bhole"})) return Family::Space;
  if (in({"imager", "ftrot", "ftrack", "sdly", "util"})) return Family::Stereo;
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
      if (auto* r = s.find("row"); r && r->type == Json::Num) x.perRow = std::clamp((int)r->n, 2, 8);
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
      if (auto* w = t.find("w"); w && w->type == Json::Num) tab.width = (float)w->n;
      if (auto* g = t.find("groups"))
        for (auto& col : g->a)
          for (auto& n : col.a)
            if (byName.count(n.s) && !placed.count(n.s)) {
              tab.sections.push_back(take(byName[n.s]));
              placed.insert(n.s);
            }
      const bool train = d.inst && d.type == "cortex" && tab.name == "Train";  // a page of its own (train_box.h)
      if (!tab.sections.empty() || train) d.tabs.push_back(tab);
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

// a value of the catalog as the song keeps one
static fm::Value toValue(const Json& j) {
  switch (j.type) {
    case Json::Bool: return fm::Value::boolean(j.b);
    case Json::Num: return fm::Value::num(j.n);
    case Json::Str: return fm::Value::str(j.s);
    case Json::Arr: {
      std::vector<fm::Value> xs;
      xs.reserve(j.a.size());
      for (auto& x : j.a) xs.push_back(toValue(x));
      return fm::makeArr(std::move(xs));
    }
    case Json::Obj: {
      fm::ObjBuilder b;
      for (auto& [k, x] : j.o) b.set(fm::key(k), toValue(x));
      return b.build();
    }
    default: return fm::Value::null();
  }
}

// what a preset sets, as text: two presets with the same text sound the same
static std::string settingsText(const Json& preset) {
  std::string t;
  for (const char* k : {"v", "bands"}) if (auto* s = preset.find(k)) t += fm::json::toText(toValue(*s)) + "\n";
  return t;
}

static DeviceDef readDef(const Json& j, bool inst) {
  DeviceDef d;
  d.type = j.get("type");
  d.name = j.get("name", d.type);
  d.group = j.get("group");
  d.desc = j.get("desc");
  d.inst = inst;
  d.offered = inst || !silentEffect(d.type);
  d.midi = j.find("midi") && j.find("midi")->boolean();
  d.color = css(j.get("color"), 0xff8a93a6);
  if (!inst) d.startId = j.get("start");
  d.family = familyOf(d.type, d.group, inst);
  if (auto* p = j.find("p"))
    for (auto& x : p->a) {
      ParamDef q;
      q.k = x.get("k");
      q.label = x.get("l", q.k);
      q.tip = x.get("t");
      q.dial = x.find("dial") ? x.find("dial")->boolean(true) : true;
      if (auto* s = x.find("s"); s && s->a.size() >= 5) {
        q.lo = s->a[0].num();
        q.hi = s->a[1].num();
        q.def = s->a[2].num();
        q.unit = s->a[3].str();
        q.log = s->a[4].num() != 0;
      }
      // three times the instrument itself counts in ms, though the page's list called them seconds
      if (q.unit == "s" && ((d.type == "zclap" && (q.k == "spread" || q.k == "bd")) || (d.type == "acid" && q.k == "sa"))) q.unit = "ms";
      q.count = isCount(q);
      q.label = shownLabel(q.label);
      d.params.push_back(q);
    }
  if (auto* s = j.find("sel"); s && s->type == Json::Arr)
    for (auto& x : s->a) {
      ChoiceDef c;
      c.k = x.get("k");
      c.label = x.get("l", c.k);
      c.tip = x.get("t");
      c.def = x.get("def");
      c.check = x.find("chk") && x.find("chk")->boolean();
      if (c.label.size() > 22 || c.label.empty()) {  // a long description as the name: show the key instead
        c.label = c.k;
        if (!c.label.empty()) c.label[0] = (char)std::toupper((unsigned char)c.label[0]);
      }
      if (auto* o = x.find("o"))
        for (auto& v : o->a)
          if (v.a.size() >= 2) {
            c.opts.push_back({v.a[0].str(), v.a[1].str()});
            nameNote(c, c.opts.back());
          }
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
          if (b.a.size() >= 4) {  // [type, Hz, Q, dB, {sl, pl, dyn, dr, th}]
            Band x{b.a[0].str(), b.a[1].num(), b.a[2].num(), b.a[3].num(), true};
            if (b.a.size() >= 5) {
              const Json& o = b.a[4];
              if (auto* n = o.find("sl")) x.sl = (int)n->num();
              x.pl = o.get("pl", x.pl);
              if (auto* n = o.find("dyn")) x.dyn = n->num() != 0;
              if (auto* n = o.find("dr")) x.dr = n->num();
              if (auto* n = o.find("th")) x.th = n->num();
            }
            q.bands.push_back(x);
          }
      }
      if (auto* v = x.find("v"); v && v->find("steps") && v->find("steps")->type == Json::Arr)
        for (auto& s : v->find("steps")->a)
          if (s.find("v") && q.steps.size() < 16) q.steps.push_back(Step{s.find("v")->num(), s.find("tr") ? (int)s.find("tr")->num() : 0});
      if (auto* v = x.find("v"))
        for (auto& [k, val] : v->o) {
          if (val.type == Json::Num) q.num[k] = val.n;
          else if (val.type == Json::Str) q.text[k] = val.s;
          else if (val.type == Json::Bool) q.text[k] = val.b ? "1" : "0";
          else if (!inst && (val.type == Json::Arr || val.type == Json::Obj) && !(d.type == "arp" && k == "steps")) {
            q.lists[k] = toValue(val);  // a drawn curve, steps, a second state: kept whole (the Arpeggiator's steps are q.steps)
            d.lists.insert(k);
          }
        }
      if (!inst)
        for (size_t k = 0; k < d.presets.size() && q.twin < 0; ++k)
          if (d.presets[k].name == q.name && settingsText(p->a[k]) == settingsText(x)) q.twin = (int)k;
      d.presets.push_back(q);
    }
  if (d.type == "ftrack") d.lists = {"ch", "mm", "mn"};  // its chains, what the macros move, their names: no preset has them
  makeTabs(d, j.find("tabs"), j.find("sec"));
  if (d.tabs.empty()) d.tabs.push_back(Tab{"Main", "", {}});
  applyDesign(d);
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

void Catalog::renameNotes() {
  Catalog& c = const_cast<Catalog&>(get());  // (get() keeps a plain one)
  for (auto* l : {&c.fFx, &c.fInst}) for (DeviceDef& d : *l) for (ChoiceDef& q : d.choices) for (auto& o : q.opts) nameNote(q, o);
}

const Catalog& Catalog::get() {
  static Catalog c = [] {
    Catalog k;
    if (auto* b = res::find("devices/catalog.json")) k.load(std::string((const char*)b->data, b->size));
    if (auto* b = res::find("devices/inst_presets.json")) k.loadInstPresets(std::string_view((const char*)b->data, b->size));
    return k;
  }();
  return c;
}

// {"saw":{"def":id,"new":{..},"list":[{"id","name","g","p":{..}}]}}: the instruments' presets and what a new one starts with
bool Catalog::loadInstPresets(std::string_view text) {
  fm::Value j;
  std::string err;
  if (!fm::json::read(text, j, err)) return false;
  for (auto& d : fInst) {
    fm::Value t = j.get(d.type);
    if (!t.isObj()) continue;
    if (d.type == "cortex")  // the microphone plays it beside its notes (files/voice_in.h)
      for (auto& c : d.choices) if (c.k == "src") c.opts = {{"Audio", "Microphone and notes"}, {"MIDI", "Notes only"}};
    d.start = t.get("new");
    d.startId = std::string(t.get("def").str());
    fm::Value L = t.get("list");
    d.presets.clear();
    for (size_t i = 0; i < L.size(); ++i) {
      fm::Value x = L.at(i);
      Preset p;
      p.id = std::string(x.get("id").str());
      p.name = std::string(x.get("name").str());
      p.folder = std::string(x.get("g").str());
      p.full = x.get("p");
      d.presets.push_back(std::move(p));
    }
    for (auto& c : d.choices) {  // FM6's Algorithm, the Fractal's Octave: what the presets hold as a number goes to the song as one
      size_t num = 0, other = 0;
      for (auto& p : d.presets) if (const fm::Value* x = c.check ? nullptr : p.full.find(c.k)) ++(x->isNum() ? num : other);
      c.number = num && !other;
    }
  }
  return true;
}

namespace {
struct Plugs {
  std::vector<std::unique_ptr<DeviceDef>> all;  // every list there was: a pointer to a description never goes stale
  std::vector<const DeviceDef*> now;            // by name
  std::vector<const DeviceDef*> others;         // findable, not offered
  uint64_t version = 0;
};
Plugs& plugs() { static Plugs p; return p; }
const DeviceDef* plugOf(const std::string& t, bool inst) {
  if (t.compare(0, 5, "vst3~") != 0) return nullptr;
  for (auto* l : {&plugs().now, &plugs().others})
    for (auto* d : *l) if (d->inst == inst && d->type == t) return d;
  return nullptr;
}
}  // namespace

std::string plugType(const std::string& path, const std::string& uid) {
  uint64_t h = 1469598103934665603ull;  // FNV-1a
  for (char c : uid.empty() ? path : uid) h = (h ^ (unsigned char)c) * 1099511628211ull;
  char b[24];
  std::snprintf(b, sizeof b, "vst3~%012llx", (unsigned long long)(h & 0xffffffffffffull));
  return b;
}

std::string plugGroup(const std::string& cats) {
  std::string word;
  for (size_t i = 0; i <= cats.size(); ++i) {
    if (i < cats.size() && cats[i] != '|') { word += cats[i]; continue; }
    if (!word.empty() && word != "Fx" && word != "Instrument" && word != "Stereo" && word != "Mono" && word != "OnlyRT" && word != "NoOfflineProcess") break;
    word.clear();
  }
  return "Plug-ins \xC2\xB7 " + (word.empty() ? std::string("More") : word);
}

void Catalog::setPlugins(std::vector<DeviceDef> list, std::vector<DeviceDef> others) {
  Plugs& P = plugs();
  P.now.clear();
  P.others.clear();
  ++P.version;
  std::map<std::string, int> count;
  for (auto& d : list) ++count[(d.inst ? "i" : "f") + d.group];
  for (auto& d : list) {
    if (plugOf(d.type, d.inst)) continue;  // the same class in a second folder
    if (count[(d.inst ? "i" : "f") + d.group] < 3) d.group = plugGroup("");  // a heading for one or two is no help
    P.all.push_back(std::make_unique<DeviceDef>(std::move(d)));
    P.now.push_back(P.all.back().get());
  }
  for (auto& d : others) {
    if (plugOf(d.type, d.inst)) continue;
    P.all.push_back(std::make_unique<DeviceDef>(std::move(d)));
    P.others.push_back(P.all.back().get());
  }
}
size_t Catalog::plugins(bool inst) {
  return (size_t)std::count_if(plugs().now.begin(), plugs().now.end(), [inst](const DeviceDef* d) { return d->inst == inst; });
}
uint64_t Catalog::pluginsVersion() { return plugs().version; }

const DeviceDef* Catalog::fx(const std::string& t) const {
  for (auto& d : fFx) if (d.type == t) return &d;
  return plugOf(t, false);
}
const DeviceDef* Catalog::inst(const std::string& t) const {
  for (auto& d : fInst) if (d.type == t) return &d;
  return plugOf(t, true);
}

std::vector<Catalog::Group> Catalog::groups(bool inst) const {
  std::vector<Group> g;
  for (auto& d : inst ? fInst : fFx) {
    if (!d.offered || d.type == "vst3") continue;  // (the plug-ins themselves come below)
    auto it = std::find_if(g.begin(), g.end(), [&](const Group& x) { return x.name == d.group; });
    if (it == g.end()) {
      g.push_back({d.group, d.color, {}});
      it = g.end() - 1;
    }
    it->items.push_back(&d);
  }
  std::map<std::string, Group> p;
  for (auto* d : plugs().now)
    if (d->inst == inst) {
      Group& x = p[d->group];
      x.name = d->group;
      x.color = d->color;
      x.items.push_back(d);
    }
  for (auto& [n, x] : p) if (n != plugGroup("")) g.push_back(std::move(x));
  if (auto it = p.find(plugGroup("")); it != p.end()) g.push_back(std::move(it->second));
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
  for (auto& c : d.choices) if (!c.presets() && !c.action()) s.s[c.k] = !c.def.empty() ? c.def : c.check ? "0" : (c.opts.empty() ? "" : c.opts[0].first);
  if (d.type == "eq")  // the page's new Pro EQ (index.html, type==='eq' p.bands)
    s.bands = {{"highpass", 30, .7, 0, false}, {"lowshelf", 120, .7, 0, true}, {"peaking", 400, 1, 0, true},
               {"peaking", 1500, 1, 0, true}, {"peaking", 5000, 1, 0, true}, {"highshelf", 10000, .7, 0, true},
               {"lowpass", 18000, .7, 0, false}};
  if (d.type == "eq") {
    s.bands.front().sl = s.bands.back().sl = 24;
    s.s["an"] = "post";
  }
  if (d.type == "arp") s.steps.assign(16, Step());
  // the effects that do nothing without a list start with one, so that a new one is heard
  if (d.type == "shaper" && !d.inst) setCurve(s, "pts", {{0, 0, 0}, {.5, 1, 0}, {1, 0, 0}});  // up and down once a cycle, until one is drawn
  if (d.type == "ftvs" && !d.inst) {  // a duck on every beat (its preset Short duck)
    setCurve(s, "pts", {{0, 0, -.5}, {.28, 1, 0}, {1, 1, 0}});
    s.s["cyc"] = "1/4";
  }
  if (d.type == "ftms" && !d.inst) {  // the filter closes over a bar (its preset Sweep down, 1 bar); the other three wait, flat
    setCurve(s, "pts_flt", {{0, 1, -.4}, {1, .1, 0}});
    s.s["on_flt"] = "1";
    s.s["cyc"] = "1";
  }
  if ((d.type == "tstop" || d.type == "ftsf") && !d.inst) {  // the end of the bar: the tape stops over its last beat, Step FX stutters on its last step
    std::vector<fm::Value> st;
    for (int i = 0; i < 16; ++i) {
      if (d.type == "tstop") { st.push_back(fm::Value::num(i >= 12)); continue; }
      fm::ObjBuilder b;
      b.set(fm::key("t"), fm::Value::num(i == 15));
      b.set(fm::key("a"), fm::Value::num(i == 15 ? .5 : .6));
      st.push_back(b.build());
    }
    s.nest["steps"] = fm::makeArr(std::move(st));
  }
  if (d.type == "kstone" && !d.inst) s.v["kv"] = 1;  // its key reaches the engine (model/scene.h keystoneKey)
  if (d.type == "fila" || d.type == "rmat" || d.type == "latt") {  // Filament, Resonant Matter, Lattice: the song's key and another
    s.v["kv"] = 1;               // track's notes reach them (model/scene.h bodyKey) ...
    if (!d.inst) s.v["sd"] = 1;  // ... and as effects they leave the dry sound in stereo and ring out (engine/core/dev_fila.h)
  }
  if (d.type == "nharm" && !d.inst) s.v["kv"] = 1;   // it knows every kind of chord the chord lane can hold (chordLane there)
  if ((d.type == "colny" || d.type == "nmet") && !d.inst && !d.presets.empty())  // a drawing and a map to begin with: their first preset's
    for (auto& [k, x] : d.presets[0].lists) s.nest[k] = x;
  if (d.type == "chord" && !d.inst)  // a major chord (its preset Major); without the list it plays the note alone
    s.nest["notes"] = fm::makeArr({fm::Value::num(0), fm::Value::num(4), fm::Value::num(7)});
  return s;
}

// numbers and texts of the state (bools as 0/1 numbers); an instrument keeps its other parts as they are
void DeviceState::read(const DeviceDef& d, const fm::Value& o, std::string_view skip) {
  const fm::ObjRep* r = o.obj();
  if (!r) return;
  for (uint32_t i = 0; i < r->size(); ++i) {
    const std::string& k = fm::keyText(r->keyAt(i));
    if (k == skip || k.empty() || k[0] == '_') continue;
    if (inst && (k == "rc" || k == "noteLen")) continue;  // Remote Controls and note lengths: fields of their own (song_link)
    const fm::Value& x = r->valAt(i);
    if (x.isNull() && d.choice(k)) continue;  // "its own": the default stays
    // Two boxes that older versions wrote as the text "0" when a preset said off, which their engines take for on
    // (dev_tdelay.h reads any text as on, dev_md.h anything but a real false): the box shows what such a song plays
    if (!inst && x.isStr() && type == "tdelay" && k == "ping") { s[k] = x.str().empty() ? "0" : "1"; continue; }
    if (!inst && !x.isBool() && type == "trans" && (k == "bl" || k == "bm" || k == "bh")) { s[k] = "1"; continue; }
    if (const ChoiceDef* c = d.choice(k); c && c->check) {  // an on/off box: "1" / "0" here, a bool in the song
      s[k] = (x.isBool() && x.boolean()) || (x.isNum() && x.num() != 0) || x.str() == "1" || x.str() == "true" ? "1" : "0";
      continue;
    }
    if (x.isNum() && d.choice(k) && !d.param(k)) {
      char b[40];
      std::snprintf(b, sizeof b, "%.9g", x.num());
      s[k] = b;
      nums.insert(k);
    } else if (x.isNum()) v[k] = x.num();
    else if (x.isBool()) { v[k] = x.boolean() ? 1 : 0; bools.insert(k); }
    else if (x.isStr()) s[k] = std::string(x.str());
    else if (inst && !(type == "kick" && (k == "pc" || k == "ac"))) nest[k] = x;  // the kick's curves: song_link
    else if (!inst && d.lists.count(k) && (x.arr() || x.obj())) nest[k] = x;      // an effect's curve, steps, second state
  }
  if (inst && type == "venom") {  // Ballistic's matrix: the song's three lists become one number a link, so each can be moved and sent on its own
    static const char* const kLists[3] = {"ms", "mt", "ma"};
    for (const char* q : kLists) {
      const fm::Value list = o.get(q);
      for (int n = 0; n < 16; ++n) {
        const std::string k = q + std::to_string(n);
        if (o.find(k)) continue;  // the number itself is there: it is the newer
        if (list.isArr()) v[k] = n < (int)list.size() ? list.at((size_t)n).num() : 0;
        else if (!v.count(k)) v[k] = 0;
      }
      nest.erase(q);
    }
  }
  if (type == "drums") pads::load(*this);
  if (inst && type == "vxkit") mouth::load(*this);
  if (type == "sampler" && !o.get("loop").isBool()) s["loop"] = s["mode"] == "classic" ? "1" : "0";  // unset: Classic loops
}

Curve curveOf(const DeviceState& s, const std::string& key) {
  Curve c;
  auto it = s.nest.find(key);
  if (it == s.nest.end()) return c;
  const fm::Value& P = it->second;
  for (size_t j = 0; j < P.size() && j < 512; ++j) {
    const fm::Value x = P.at(j);
    if (x.get("x").isNum() && x.get("y").isNum()) c.push_back({x.get("x").num(), x.get("y").num(), x.get("c").isNum() ? x.get("c").num() : 0});
  }
  return c;
}

void setCurve(DeviceState& s, const std::string& key, const Curve& c) {
  std::vector<fm::Value> pts;
  pts.reserve(c.size());
  for (auto& q : c) {
    fm::ObjBuilder b;
    b.set(fm::key("x"), fm::Value::num(q[0]));
    b.set(fm::key("y"), fm::Value::num(q[1]));
    b.set(fm::key("c"), fm::Value::num(q[2]));
    pts.push_back(b.build());
  }
  s.nest[key] = fm::makeArr(std::move(pts));
}

bool DeviceState::same(const DeviceState& o) const {
  if (pad != o.pad || (pad >= 0 && on != o.on) || v != o.v || s != o.s || curves != o.curves || nest.size() != o.nest.size() || nl != o.nl) return false;
  for (auto a = nest.begin(), b = o.nest.begin(); a != nest.end(); ++a, ++b)  // an effect's lists are small and made anew by every edit: by content
    if (a->first != b->first || !(inst ? a->second.sameNode(b->second) : fm::equal(a->second, b->second))) return false;
  return true;
}

// Numbers without a dial that a device's own picture sets: a preset sets them too (Vector Delay's range and emitter).
static bool onPicture(const std::string& type, const std::string& key) {
  return type == "vdelay" && (key == "x0" || key == "x1" || key == "y0" || key == "y1" || key == "ex" || key == "ey");
}

void DeviceState::apply(const DeviceDef& d, const Preset& p) {
  nl.clear();  // a preset brings numbers of its own
  if (type == "fila" || type == "rmat" || type == "latt") { v["kv"] = 1; if (!inst) v["sd"] = 1; }  // a preset is a new sound: as fresh() marks it
  if (p.full.isObj()) {
    curves.clear();
    if (type == "crk") { s["fd"].clear(); v["cd"] = 0; }
    if (inst && type == "venom") {  // a preset from before the echo, the reverb and the flight plan has them off, not as they were left
      const DeviceState f = fresh(d, id);
      for (auto& [k, x] : f.v) v[k] = x;
      for (auto& [k, x] : f.s) if (k != "ipk") s[k] = x;
      for (const char* q : {"ms", "mt", "ma"}) for (int n = 0; n < 16; ++n) v[q + std::to_string(n)] = 0;
      nest.erase("mg");
    }
    read(d, p.full, "preset");
    s[type == "kick" ? "kp" : "ipk"] = p.id;
    preset = p.id;
    return;
  }
  for (auto& [k, x] : p.num)
    if (auto* q = d.param(k)) v[k] = std::clamp(x, std::min(q->lo, q->hi), std::max(q->lo, q->hi));
    else if (!inst && onPicture(type, k)) v[k] = x;
  for (auto& [k, x] : p.text) s[k] = x;
  if (p.hasBands) bands = p.bands;
  if (!p.steps.empty()) for (size_t i = 0; i < steps.size(); ++i) steps[i] = p.steps[i % p.steps.size()];
  for (auto& k : d.lists) {  // an effect's curve, steps, second state: the preset's, and none where it has none
    auto it = p.lists.find(k);
    if (it != p.lists.end()) nest[k] = it->second; else if (type != "ftrack") nest.erase(k);  // (a Rack keeps its chains)
  }
  curves.clear();  // a preset forgets what was drawn (Kick designer, Fractal)
  if (type == "crk") {
    if (s.count("fd") && !p.text.count("fd")) s["fd"].clear();
    if (auto c = p.num.find("cd"); c != p.num.end()) v["cd"] = c->second;
    else if (v.count("cd")) v["cd"] = 0;
  }
  preset = p.id;
}

std::string presetLike(const DeviceDef& d, const DeviceState& s, bool loose) {
  if (d.presets.empty()) return "";
  const DeviceState fresh = loose ? s : DeviceState::fresh(d, s.id);
  std::string best;
  size_t most = 0;
  for (auto& q : d.presets) {
    bool fits = true;  // most presets are out at their first dial, without a copy of the settings
    for (auto& [k, x] : q.num)
      if (auto* p = d.param(k)) if (auto it = s.v.find(k); it != s.v.end() && it->second != std::clamp(x, std::min(p->lo, p->hi), std::max(p->lo, p->hi))) { fits = false; break; }
    const size_t says = q.num.size() + q.text.size() + q.lists.size() + 1;
    if (!fits || says <= most) continue;  // of two that fit, the one that says more
    DeviceState t = fresh;
    t.apply(d, q);
    for (auto& [k, x] : q.text) if (!k.empty() && k[0] == '_' && !s.s.count(k)) t.s.erase(k);  // the page's own marks, never read from a song
    for (auto& [k, x] : q.num) if (!s.v.count(k) && !d.param(k)) t.v.erase(k);  // a song from before the picture set them
    if (auto k = s.v.find("kill"); k != s.v.end()) t.v["kill"] = k->second;  // how often Echo Tape's loop was emptied
    if (t.v != s.v || t.s != s.s || t.curves != s.curves || t.bands != s.bands || t.steps != s.steps || t.nest.size() != s.nest.size()) continue;
    for (auto a = t.nest.cbegin(), b = s.nest.cbegin(); fits && a != t.nest.cend(); ++a, ++b) fits = a->first == b->first && fm::equal(a->second, b->second);
    if (fits) { best = q.id; most = says; }
  }
  return best;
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
  if (t == "tilt") {  // two shelves, half the gain each way
    Band lo = *this, hi = *this;
    lo.t = "lowshelf"; lo.g = -g / 2;
    hi.t = "highshelf"; hi.g = g / 2;
    return lo.db(hz, sr) + hi.db(hz, sr);
  }
  const double kPi = 3.14159265358979;
  const double w0 = 2 * kPi * std::clamp(f, 10.0, sr * 0.49) / sr, cw = std::cos(w0), sw = std::sin(w0);
  const double w = 2 * kPi * hz / sr, c1 = std::cos(w), s1 = std::sin(w), c2 = std::cos(2 * w), s2 = std::sin(2 * w);
  auto stage = [&](double Q) {
    const double alpha = sw / (2 * Q), A = std::pow(10.0, g / 40);
    double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
    if (t == "peaking") {
      b0 = 1 + alpha * A; b1 = -2 * cw; b2 = 1 - alpha * A; a0 = 1 + alpha / A; a1 = -2 * cw; a2 = 1 - alpha / A;
    } else if (t == "lowshelf" || t == "highshelf") {
      const double sa = 2 * std::sqrt(A) * alpha, s = t == "lowshelf" ? 1 : -1;
      b0 = A * ((A + 1) - s * (A - 1) * cw + sa);
      b1 = s * 2 * A * ((A - 1) - s * (A + 1) * cw);
      b2 = A * ((A + 1) - s * (A - 1) * cw - sa);
      a0 = (A + 1) + s * (A - 1) * cw + sa;
      a1 = -s * 2 * ((A - 1) + s * (A + 1) * cw);
      a2 = (A + 1) + s * (A - 1) * cw - sa;
    } else if (t == "highpass") {
      b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = (1 + cw) / 2; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha;
    } else if (t == "lowpass") {
      b0 = (1 - cw) / 2; b1 = 1 - cw; b2 = (1 - cw) / 2; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha;
    } else if (t == "notch") {
      b0 = 1; b1 = -2 * cw; b2 = 1; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha;
    } else if (t == "bandpass") {
      b0 = alpha; b1 = 0; b2 = -alpha; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha;
    }
    const double nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2);
    const double dr = a0 + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
    return 10 * std::log10(std::max(1e-18, (nr * nr + ni * ni) / std::max(1e-30, dr * dr + di * di)));
  };
  if (t == "lowshelf" || t == "highshelf") return stage(.70710678);  // a shelf's Q does nothing in 421Thalamus
  if (t != "highpass" && t != "lowpass") return stage(std::max(.1, q));
  // a cut: Butterworth stages of 12 dB, the last one takes the resonance (dev_eq.h)
  const int n = std::max(1, (int)std::lround(sl / 12.0));
  double d = 0;
  for (int k = 0; k < n; ++k) {
    const double bw = 1 / (2 * std::cos(kPi * (2 * k + 1) / (4 * n)));
    d += stage(k == n - 1 ? bw * std::max(.3, q) / .70710678 : bw);
  }
  return d;
}

}  // namespace fn::dev
