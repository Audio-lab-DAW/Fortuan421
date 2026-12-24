// Fortuan Native: what a plug-in does, and the mark that says so (plug_marks.h).
#include "devices/plug_marks.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <memory>
#include <unordered_map>

#include "core/ui/resources.h"
#include "core/ui/theme.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPath.h"
#include "include/effects/SkGradientShader.h"
#include "include/utils/SkParsePath.h"

namespace fn::dev {
namespace {
constexpr float kW = 68, kH = 40;  // the field the marks are drawn on

// ---------------------------------------------------------------------------------------------------------- the marks
struct Layer {
  float w;    // stroke width, 0 = filled
  int col;    // 0 the light ink, 1 the accent, 2 the tile's dark (a cut-out)
  float alpha;
  SkPath path;
};
struct Mark {
  bool inst = false;
  const char* name = "";
  std::vector<Layer> layers;
};
struct Marks {
  std::unordered_map<std::string, Mark> by;
  std::vector<std::string> order;
};
const Marks& marks() {
  static const Marks m = [] {
    Marks out;
    Mark* cur = nullptr;
#define MARK(kind, forInst, what) out.order.push_back(kind); cur = &out.by[kind]; cur->inst = forInst; cur->name = what;
#define LAYER(width, colour, a, d) cur->layers.push_back({width, colour, a, SkParsePath::FromSVGString(d).value_or(SkPath())});
#include "devices/plug_marks.inc"
#undef MARK
#undef LAYER
    return out;
  }();
  return m;
}

// ---------------------------------------------------------------------------------------------------------- the words
std::string plain(const std::string& s) {  // small letters and digits only
  std::string o;
  for (unsigned char c : s) if (std::isalnum(c)) o += (char)std::tolower(c);
  return o;
}
// "ValhallaVintageVerb" -> valhalla vintage verb; "Pro-Q 4" -> pro q 4; "EQ8" -> eq 8; "TAL-U-NO-LX" -> tal u no lx
std::vector<std::string> words(const std::string& s) {
  std::vector<std::string> out;
  std::string w;
  auto end = [&] { if (!w.empty()) out.push_back(w); w.clear(); };
  for (size_t i = 0; i < s.size(); ++i) {
    const unsigned char c = s[i], b = i ? (unsigned char)s[i - 1] : ' ', n = i + 1 < s.size() ? (unsigned char)s[i + 1] : ' ';
    if (!std::isalnum(c)) { end(); continue; }
    if (!w.empty()) {
      const bool camel = std::isupper(c) && (std::islower(b) || (std::isupper(b) && std::islower(n)));
      if (camel || (std::isdigit(c) != 0) != (std::isdigit(b) != 0)) end();
    }
    w += (char)std::tolower(c);
  }
  end();
  return out;
}
// the simple ones: split at everything that is no letter or digit ("ValhallaDSP" stays one word)
std::vector<std::string> tokens(const std::string& s) {
  std::vector<std::string> out;
  std::string w;
  for (unsigned char c : s) {
    if (std::isalnum(c)) w += (char)std::tolower(c);
    else if (!w.empty()) { out.push_back(w); w.clear(); }
  }
  if (!w.empty()) out.push_back(w);
  return out;
}
bool starts(const std::string& s, const std::string& with) { return s.size() >= with.size() && s.compare(0, with.size(), with) == 0; }
bool ends(const std::string& s, const std::string& with) { return s.size() >= with.size() && s.compare(s.size() - with.size(), with.size(), with) == 0; }

// ------------------------------------------------------------------------------------------------------- the list
struct Entry {
  std::string head, tail;  // "Ozone* Maximizer": head ozone, tail maximizer
  bool wild = false;
  std::string kind;
};
struct Maker {
  std::string name, site;
  SkColor color = 0;
  std::vector<std::vector<std::string>> names;  // each spelling as its words
  std::vector<Entry> entries;
  std::string rest;  // "* = kind"
};
struct List {
  int number = 0;
  std::vector<Maker> makers;
};

std::string trim(std::string s) {
  const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
  return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
int numberOf(const std::string& text) {
  static const std::string head = "# Fortuan plug-in catalogue ";
  if (!starts(text, head)) return 0;
  return std::atoi(text.c_str() + head.size());
}
List parse(const std::string& text) {
  List l;
  l.number = numberOf(text);
  size_t at = 0;
  while (at < text.size()) {
    size_t e = text.find('\n', at);
    if (e == std::string::npos) e = text.size();
    std::string line = trim(text.substr(at, e - at));
    at = e + 1;
    if (line.empty() || line[0] == '#') continue;
    if (line[0] == '@') {
      Maker m;
      std::vector<std::string> part;
      for (size_t a = 1;;) {
        const size_t b = line.find('|', a);
        part.push_back(trim(line.substr(a, b == std::string::npos ? b : b - a)));
        if (b == std::string::npos) break;
        a = b + 1;
      }
      for (size_t a = 0; !part.empty();) {
        const size_t b = part[0].find(',', a);
        const std::string n = trim(part[0].substr(a, b == std::string::npos ? b : b - a));
        if (m.name.empty()) m.name = n;
        if (auto t = tokens(n); !t.empty()) m.names.push_back(std::move(t));
        if (b == std::string::npos) break;
        a = b + 1;
      }
      if (part.size() > 1) m.site = part[1];
      if (part.size() > 2 && part[2].size() == 6) m.color = 0xff000000u | (SkColor)std::strtoul(part[2].c_str(), nullptr, 16);
      if (!m.names.empty()) l.makers.push_back(std::move(m));
      continue;
    }
    const size_t eq = line.rfind('=');
    if (eq == std::string::npos || l.makers.empty()) continue;
    const std::string pat = trim(line.substr(0, eq)), kind = trim(line.substr(eq + 1));
    if (kind.empty()) continue;
    if (pat == "*") { l.makers.back().rest = kind; continue; }
    Entry x;
    x.kind = kind;
    const size_t star = pat.find('*');
    x.wild = star != std::string::npos;
    x.head = plain(pat.substr(0, star));
    if (x.wild) x.tail = plain(pat.substr(star + 1));
    if (!x.head.empty() || !x.tail.empty()) l.makers.back().entries.push_back(std::move(x));
  }
  return l;
}

struct Lists {
  List list;
  uint64_t version = 1;
  std::unordered_map<std::string, std::string> kinds;  // what was worked out, by name, maker, category
};
Lists& lists() {
  static Lists L = [] {
    Lists x;
    if (const res::Blob* b = res::find("plugins/plug_catalog.txt")) x.list = parse(std::string((const char*)b->data, b->size));
    return x;
  }();
  return L;
}

bool has(const std::vector<std::string>& in, const std::vector<std::string>& part, bool atStart) {
  if (part.empty() || in.size() < part.size()) return false;
  for (size_t i = 0; i + part.size() <= in.size(); ++i) {
    if (std::equal(part.begin(), part.end(), in.begin() + (long)i)) return true;
    if (atStart) break;
  }
  return false;
}
std::string joined(const std::vector<std::string>& v) { std::string s; for (auto& x : v) s += x; return s; }
// is this maker the plug-in's? by: 2 = its vendor says so, 1 = its name starts with the maker's
int makerFits(const Maker& m, const std::vector<std::string>& vendor, const std::string& vendorPlain, const std::vector<std::string>& name) {
  for (auto& n : m.names) {
    if (has(vendor, n, false)) return 2;
    if (n.size() > 1 && starts(vendorPlain, joined(n))) return 2;  // "ValhallaDSP" for "Valhalla DSP"
  }
  for (auto& n : m.names) if (name.size() > n.size() && has(name, n, true)) return 1;
  return 0;
}
// how well an entry fits a name: 0 = not; the higher the closer (an exact name beats a pattern, a long pattern a short one)
int fits(const Entry& e, const std::string& name) {
  if (!e.wild) {
    if (name == e.head) return 1000 + (int)e.head.size();
    std::string n = name;  // "Sylenth1" is listed; "Keyscape 2" is not, and still Keyscape
    while (!n.empty() && std::isdigit((unsigned char)n.back())) n.pop_back();
    return n == e.head && n.size() >= 3 ? 500 + (int)e.head.size() : 0;
  }
  if (name.size() < e.head.size() + e.tail.size() || !starts(name, e.head) || !ends(name, e.tail)) return 0;
  return (int)(e.head.size() + e.tail.size());
}

struct Hit { const Maker* maker = nullptr; const Entry* entry = nullptr; };
Hit lookUp(const std::string& name, const std::string& vendor) {
  const List& l = lists().list;
  const auto vt = tokens(vendor), nt = tokens(name);
  const std::string vp = plain(vendor), np = plain(name);
  Hit hit;
  int best = 0;
  for (auto& m : l.makers) {
    const int by = makerFits(m, vt, vp, nt);
    if (by && !hit.maker) hit.maker = &m;
    std::string rest = np;  // "FabFilter Pro-Q 4" is listed as "Pro-Q*"
    for (auto& n : m.names) if (const std::string j = joined(n); np.size() > j.size() && starts(np, j)) { rest = np.substr(j.size()); break; }
    for (auto& e : m.entries) {
      int f = std::max(fits(e, np), rest == np ? 0 : fits(e, rest));
      if (!f) continue;
      // another maker's name on it (a bundle's, a distributor's, none at all): only a name that is long enough to be no accident
      if (!by && (e.wild ? e.head.size() + e.tail.size() < 5 : e.head.size() < 4)) continue;
      f += by ? 10000 : 0;
      if (f > best) { best = f; hit.entry = &e; if (!by || !hit.maker || best >= 10000) hit.maker = &m; }
    }
  }
  return hit;
}

// ------------------------------------------------------------------------------------------------ the name's words
// "=word": a whole word of the name; "^start": a word starts so; else anywhere in the name's letters and digits
struct Rule { const char* kind; int inst; const char* tell; };  // inst: 0 effects, 1 instruments, -1 both
const Rule kRules[] = {
    // effects: the narrow ones first
    {"vocal", 0, "deess desser sibil vocod =vox vocal voice talkbox formant =vocals"},
    {"limiter", 0, "limit maxim clipper =clip =l1 =l2 =l3 brickwall loudnessmax"},
    {"multiband", 0, "multiband =mb =ott multipress multicomp"},
    {"duck", 0, "sidechain kickstart duck pumper volumeshap =lfotool trackspacer"},
    {"transient", 0, "transient attack punch envelopeshap"},
    {"gate", 0, "gate expander"},
    {"reverb", 0, "verb =room =rooms =hall =plate =plates spring convol ambien shimmer cathedral chamber =space =spaces blackhole"},
    {"delay", 0, "delay echo repeater =tap =dub ^dly"},
    {"restore", 0, "denois noise declick declip dehum decrackle debuzz dereverb restor repair =rx unveil"},
    {"eq", 0, "=eq =eqs equal ^eq eq= pultec =tilt =shelf dynamiceq graphic"},
    {"comp", 0, "comp press 1176 =la2a =2a =3a =76 =glue =bus leveler levell =vca =opto =fet fairchild =mu distressor"},
    {"tape", 0, "tape reel cassette =vhs studer ampex"},
    {"lofi", 0, "lofi crush bitcr vinyl degrad decimat =lo =rc20 lossy"},
    {"amp", 0, "^amp ^cab guitar =rig amplif tonex"},
    {"dist", 0, "dist satur drive fuzz =dirt crunch =heat warm excit decapit trash fatten harmonic waveshap =tube inflat"},
    {"filter", 0, "filter =lpf =hpf =wah cutoff lowpass highpass bandpass resonat"},
    {"chorus", 0, "chorus ensemble dimension doubler unison =adt"},
    {"phaser", 0, "phas flang"},
    {"trem", 0, "trem autopan vibrato rotary leslie ringmod =pan =panner"},
    {"pitch", 0, "pitch tune =tuning shift harmoniz octav whammy autotune"},
    {"stereo", 0, "stereo width widen =wide wider imager =ms midside =haas =mono"},
    {"spatial", 0, "spatial binaural surround atmos ambison =3d =360 immers"},
    {"meter", 0, "meter loud lufs =vu correl =level"},
    {"analyzer", 0, "analy spectr scope =span tuner"},
    {"strip", 0, "channel strip console master =ssl neve =api suite =mix"},
    {"glitch", 0, "glitch stutter slice grain granul =loop looper freeze reverse halftime =beat random"},
    {"util", 0, "gain util =trim =tool =tools volume =mute polarity dither generator =test"},
    // instruments
    {"kick", 1, "kick"},
    {"drums", 1, "drum perc snare =clap =hat =hats cymbal batter =beat =beats =tr =808 =909"},
    {"organ", 1, "organ =b3 hammond farfisa"},
    {"piano", 1, "piano =keys grand upright rhodes wurl clav =ep epiano =88"},
    {"strings", 1, "string violin cello orchestr symphon viola"},
    {"brass", 1, "brass horn trumpet =sax flute wind clarinet trombone"},
    {"guitar", 1, "guitar strum =strat ukulele banjo"},
    {"bass", 1, "bass =sub =303"},
    {"vocal", 1, "choir vocal voice =vox"},
    {"fm", 1, "=fm =dx dx7 =op operator"},
    {"wavetable", 1, "wavetable =wave =waves"},
    {"modular", 1, "modular =rack voltage eurorack =patch"},
    {"sampler", 1, "sampl =player rompl"},
    {"library", 1, "library collection station =lab"},
    {"seq", 1, "sequenc =arp arpeg chord =midi =scale =scales"},
    {"atmos", 1, "=pad =pads atmos ambient cinema texture drone scape"},
    {"synth", 1, "synth analog =lead =poly =mono juno moog jupiter prophet =ob =saw"},
};

bool tells(const char* tell, const std::string& all, const std::vector<std::string>& ws) {
  for (const char* p = tell; *p;) {
    const char* e = p;
    while (*e && *e != ' ') ++e;
    std::string t(p, e);
    p = *e ? e + 1 : e;
    if (t[0] == '=') { if (std::find(ws.begin(), ws.end(), t.substr(1)) != ws.end()) return true; }
    else if (t[0] == '^') { for (auto& w : ws) if (starts(w, t.substr(1))) return true; }
    else if (t.back() == '=') { for (auto& w : ws) if (w.size() <= t.size() + 3 && ends(w, t.substr(0, t.size() - 1))) return true; }  // "ProEQ" as one word
    else if (all.find(t) != std::string::npos) return true;
  }
  return false;
}

const char* family(const std::string& k) {
  static const std::pair<const char*, const char*> f[] = {
      {"comp", "dyn"}, {"limiter", "dyn"}, {"gate", "dyn"}, {"transient", "dyn"}, {"multiband", "dyn"}, {"duck", "dyn"}, {"vocal", "dyn"},
      {"chorus", "mod"}, {"phaser", "mod"}, {"trem", "mod"},
      {"dist", "drv"}, {"amp", "drv"}, {"tape", "drv"}, {"lofi", "drv"},
      {"analyzer", "see"}, {"meter", "see"}, {"spatial", "room"}, {"stereo", "room"}};
  for (auto& x : f) if (k == x.first) return x.second;
  return "";
}
}  // namespace

std::string plugKindListed(const std::string& name, const std::string& maker) {
  const Hit h = lookUp(name, maker);
  return h.entry ? h.entry->kind : "";
}

std::string plugKindByName(const std::string& name, bool inst) {
  const auto ws = words(name);
  const std::string all = plain(name);
  for (auto& r : kRules) if (r.inst < 0 || (r.inst == 1) == inst) if (tells(r.tell, all, ws)) return r.kind;
  return "";
}

std::string plugKindByCats(const std::string& cats) {
  static const std::pair<const char*, const char*> m[] = {
      // VST3 sub-categories
      {"analyzer", "analyzer"}, {"delay", "delay"}, {"distortion", "dist"}, {"dynamics", "comp"}, {"eq", "eq"}, {"filter", "filter"},
      {"mastering", "strip"}, {"modulation", "chorus"}, {"pitch shift", "pitch"}, {"restoration", "restore"}, {"reverb", "reverb"},
      {"spatial", "spatial"}, {"surround", "spatial"}, {"tools", "util"}, {"vocals", "vocal"}, {"network", "util"},
      {"synth", "synth"}, {"sampler", "sampler"}, {"drum", "drums"}, {"piano", "piano"},
      // CLAP features
      {"synthesizer", "synth"}, {"drum-machine", "drums"}, {"equalizer", "eq"}, {"de-esser", "vocal"}, {"phase-vocoder", "vocal"},
      {"granular", "glitch"}, {"frequency-shifter", "pitch"}, {"pitch-shifter", "pitch"}, {"pitch-correction", "pitch"},
      {"transient-shaper", "transient"}, {"compressor", "comp"}, {"expander", "gate"}, {"gate", "gate"}, {"limiter", "limiter"},
      {"flanger", "phaser"}, {"phaser", "phaser"}, {"chorus", "chorus"}, {"tremolo", "trem"}, {"glitch", "glitch"}, {"utility", "util"},
      {"multi-effects", "glitch"}, {"mixing", "strip"}, {"note-effect", "seq"}, {"note-detector", "analyzer"},
      // Audio Unit types, as the scan names them
      {"panner", "spatial"}, {"mixer", "util"}, {"generator", "util"}};
  std::string word;
  for (size_t i = 0; i <= cats.size(); ++i) {
    if (i < cats.size() && cats[i] != '|' && cats[i] != ',' && cats[i] != ';') { word += (char)std::tolower((unsigned char)cats[i]); continue; }
    word = trim(word);
    for (auto& x : m) if (word == x.first) return x.second;
    word.clear();
  }
  return "";
}

std::string plugKind(const std::string& name, const std::string& maker, const std::string& cats, bool inst) {
  Lists& L = lists();
  const std::string key = name + '\n' + maker + '\n' + cats + (inst ? "\ni" : "\nf");
  if (auto it = L.kinds.find(key); it != L.kinds.end()) return it->second;
  const Hit h = lookUp(name, maker);
  std::string k = h.entry ? h.entry->kind : "";
  if (k.empty()) {
    const std::string n = plugKindByName(name, inst), c = plugKindByCats(cats);
    // the maker's own category is the firmer word. The name wins where it only says it more exactly (a limiter among the
    // dynamics), for instruments (a piano among the samplers), and where the category says little
    if (c.empty() || n.empty()) k = n.empty() ? c : n;
    else if (inst || c == "util" || c == "strip") k = n;
    else if (*family(c) && std::string(family(c)) == family(n)) k = n;
    else k = c;
    if (!k.empty() && !inst && marks().by.count(k) && marks().by.at(k).inst) k.clear();  // an effect is no piano
  }
  if (k.empty() && h.maker && !h.maker->rest.empty()) {
    const auto it = marks().by.find(h.maker->rest);
    if (it != marks().by.end() && (it->second.inst == inst || (inst && h.maker->rest == "vocal"))) k = h.maker->rest;
  }
  if (k.empty() || !marks().by.count(k)) k = inst ? "inst" : "fx";
  L.kinds[key] = k;
  return k;
}

PlugMaker plugMakerOf(const std::string& maker, const std::string& plugName) {
  const Hit h = lookUp(plugName, maker);
  PlugMaker m;
  if (!h.maker) return m;
  m.name = h.maker->name;
  m.site = h.maker->site;
  m.color = h.maker->color;
  m.key = joined(h.maker->names[0]);
  return m;
}

int plugCatalogueNumberOf(const std::string& text) { return numberOf(text); }
int plugCatalogueNumber() { return lists().list.number; }
uint64_t plugCatalogueVersion() { return lists().version; }
bool setPlugCatalogue(const std::string& text) {
  Lists& L = lists();
  if (numberOf(text) <= L.list.number) return false;
  List l = parse(text);
  if (l.makers.empty()) return false;
  L.list = std::move(l);
  L.kinds.clear();
  ++L.version;
  return true;
}

bool hasPlugMark(const std::string& kind) { return marks().by.count(kind) > 0; }
std::vector<std::string> plugMarkKinds(bool inst) {
  std::vector<std::string> v;
  for (auto& k : marks().order) if (marks().by.at(k).inst == inst) v.push_back(k);
  return v;
}
const char* plugKindName(const std::string& kind) {
  auto it = marks().by.find(kind);
  return it == marks().by.end() ? "" : it->second.name;
}

bool drawPlugMark(SkCanvas* c, const SkRect& box, const std::string& kind, const MarkInk& ink) {
  auto it = marks().by.find(kind);
  if (it == marks().by.end()) return false;
  const float k = std::min(box.width() / kW, box.height() / kH);
  c->save();
  c->translate(box.centerX() - kW * k / 2, box.centerY() - kH * k / 2);
  c->scale(k, k);
  SkPoint ip[2] = {{0, 4}, {0, 36}};
  SkColor ic[2] = {ink.top, ink.bottom};
  const bool flat = ui::flatLook();  // one colour
  const sk_sp<SkShader> light = SkGradientShader::MakeLinear(ip, ic, nullptr, 2, SkTileMode::kClamp);
  for (const Layer& l : it->second.layers) {
    SkPaint p;
    p.setAntiAlias(true);
    p.setStrokeCap(SkPaint::kRound_Cap);
    p.setStrokeJoin(SkPaint::kRound_Join);
    p.setStyle(l.w > 0 ? SkPaint::kStroke_Style : SkPaint::kFill_Style);
    p.setStrokeWidth(l.w);
    if (l.col == 0) {
      if (flat) p.setColor(ui::flatRun(ink.top, ink.bottom)); else p.setShader(light);
      p.setAlphaf(l.alpha);
    } else {
      p.setColor(ui::withAlpha(l.col == 1 ? ink.accent : ink.cut, l.alpha));
    }
    c->drawPath(l.path, p);
  }
  c->restore();
  return true;
}

}  // namespace fn::dev
