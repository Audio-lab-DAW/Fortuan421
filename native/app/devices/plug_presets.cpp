// Fortuan Native: the presets of plug-ins, and how their names are tidied (plug_presets.h).
#include "devices/plug_presets.h"

#include <algorithm>
#include <map>
#include <set>
#include <unordered_map>

namespace fn::dev {
namespace {

bool up(char c) { return c >= 'A' && c <= 'Z'; }
bool low(char c) { return c >= 'a' && c <= 'z'; }
bool dig(char c) { return c >= '0' && c <= '9'; }
bool abc(char c) { return up(c) || low(c); }
char down(char c) { return up(c) ? (char)(c + 32) : c; }
char upper(char c) { return low(c) ? (char)(c - 32) : c; }
std::string lower(std::string s) { for (char& c : s) c = down(c); return s; }
bool all(const std::string& s, bool (*f)(char)) { return !s.empty() && std::all_of(s.begin(), s.end(), f); }

std::vector<std::string> split(const std::string& s) {
  std::vector<std::string> v;
  std::string w;
  for (char c : s) {
    if (c != ' ') { w += c; continue; }
    if (!w.empty()) v.push_back(std::move(w));
    w.clear();
  }
  if (!w.empty()) v.push_back(std::move(w));
  return v;
}
std::string join(const std::vector<std::string>& v) {
  std::string s;
  for (auto& w : v) s += (s.empty() ? "" : " ") + w;
  return s;
}

// only whole characters; control characters are spaces
std::string readable(const std::string& s) {
  std::string o;
  for (size_t i = 0; i < s.size();) {
    const unsigned char c = (unsigned char)s[i];
    size_t n = c < 0x80 ? 1 : c >= 0xf0 && c < 0xf5 ? 4 : c >= 0xe0 && c < 0xf0 ? 3 : c >= 0xc2 && c < 0xe0 ? 2 : 0;
    bool ok = n > 0 && i + n <= s.size();
    for (size_t k = 1; ok && k < n; ++k) ok = ((unsigned char)s[i + k] & 0xc0) == 0x80;
    if (!ok) { ++i; continue; }
    if (n == 1 && (c < 32 || c == 127)) o += ' ';
    else if (n == 2 && c == 0xc2 && (unsigned char)s[i + 1] == 0xa0) o += ' ';  // a space that does not break
    else o.append(s, i, n);
    i += n;
  }
  return o;
}

std::string trimmed(const std::string& s) {
  size_t a = 0, b = s.size();
  auto edge = [](char c) { return c == ' ' || c == '-' || c == '_' || c == ',' || c == ';' || c == ':' || c == '|' || c == '/' || c == '\\'; };
  while (a < b && edge(s[a])) ++a;
  while (b > a && (edge(s[b - 1]) || (s[b - 1] == '.' && !(b - a > 1 && s[b - 2] == '.')))) --b;
  return s.substr(a, b - a);
}

// the endings of preset files
std::string noEnding(const std::string& s) {
  const size_t dot = s.rfind('.');
  if (dot == std::string::npos || dot == 0) return s;
  static const std::set<std::string> k{"vstpreset", "aupreset", "fxp", "fxb", "h2p", "nksf", "nksfx", "preset", "prst", "patch", "syx", "ksd", "nmsv", "vital", "serumpreset", "pgtx", "xpf"};
  return k.count(lower(s.substr(dot + 1))) ? s.substr(0, dot) : s;
}

const std::set<std::string>& short_() {  // written in capitals wherever they stand
  static const std::set<std::string> k{"FM", "AM", "PM", "RM", "LFO", "EQ", "TB", "TR", "MS", "DX", "FX", "SFX", "VHS", "DJ", "UK", "USA", "NYC", "LA", "EDM", "DNB", "IDM", "EBM", "BPM", "HP", "LP", "BP", "HPF", "LPF", "BPF",
                                       "PWM", "MPE", "CV", "EP", "BD", "SD", "HH", "CH", "OH", "OB", "SH", "CS", "PPG", "VCF", "VCO", "VCA", "TV", "CD", "ID", "XL", "XY", "VCS", "ARP", "MG", "SID", "NES", "FFT", "MW", "AT", "ADSR",
                                       "ASMR", "UFO", "DIY", "ESP", "LSD", "DMT", "GM", "MIDI", "SSL", "API", "OK", "UV", "AI", "II", "III", "IV", "VI", "VII", "VIII", "IX", "XI", "XII"};
  return k;
}
bool little(const std::string& w) {  // words that stay small inside a title
  static const std::set<std::string> k{"a", "an", "and", "at", "by", "for", "from", "in", "of", "on", "or", "the", "to", "with", "vs"};
  return k.count(w) > 0;
}
bool vowel(const std::string& w) { return w.find_first_of("aeiouyAEIOUY") != std::string::npos; }

bool letter(char c) { return abc(c) || (unsigned char)c >= 0x80; }
// "ÜBER" -> "Über": the letters of Western Europe too (in UTF-8 they are 0xc3 and one more, 0x20 apart)
std::string headed(const std::string& w) {
  std::string s = lower(w);
  auto latin = [&](size_t i, bool big) {
    if ((unsigned char)s[i] != 0xc3 || i + 1 >= s.size()) return;
    const unsigned char c = (unsigned char)s[i + 1], k = c & 0x9f;
    if (k != 0x97 && k != 0x9f) s[i + 1] = (char)(big ? k : k | 0x20);
  };
  for (size_t i = 0; i < s.size(); ++i) latin(i, i == 0);
  s[0] = upper(s[0]);
  return s;
}

// one word that shouts or whispers -> as in a title
std::string titleWord(const std::string& w, bool first, bool shouts) {
  std::string out;
  for (size_t i = 0; i < w.size();) {  // "(SOFT)", "LO-FI", "BASS/LEAD": each part by itself
    if (!letter(w[i])) { out += w[i++]; continue; }
    size_t e = i;
    while (e < w.size() && (letter(w[e]) || (w[e] == '\'' && e + 1 < w.size() && letter(w[e + 1])))) ++e;
    std::string p = w.substr(i, e - i), big = p;
    for (char& c : big) c = upper(c);
    const bool digits = (i > 0 && dig(w[i - 1])) || (e < w.size() && dig(w[e]));
    const bool ordinal = i > 0 && dig(w[i - 1]) && (big == "TH" || big == "ST" || big == "ND" || big == "RD" || big == "S");
    const bool arp = big == "ARP" || big == "CS" || big == "AT";  // a word here as well as a short form
    if (ordinal) out += lower(p);
    else if (little(lower(p)) && !first && i == 0 && e == w.size()) out += lower(p);
    else if (short_().count(big) && !(arp && !digits)) out += big;
    else if (shouts && (digits || !vowel(p)) && p.size() <= 4) out += p;               // DX7, MS20, BRKN
    else out += headed(p);
    i = e;
  }
  return out;
}

// "FatBassLead01" -> "Fat Bass Lead 01": only when every part is a word of three letters or more ("McFly", "LoFi" stay)
std::string camel(const std::string& s) {
  std::vector<std::string> v;
  std::string w;
  for (size_t i = 0; i < s.size(); ++i) {
    const char c = s[i];
    if (!abc(c) && !dig(c)) return s;
    const char b = i ? s[i - 1] : 0;
    if (i && ((up(c) && low(b)) || (dig(c) && low(b)) || (dig(b) && up(c) && i + 1 < s.size() && low(s[i + 1])))) { v.push_back(w); w.clear(); }
    w += c;
  }
  v.push_back(w);
  if (v.size() < 2) return s;
  size_t words = 0;
  for (auto& p : v) {
    if (all(p, dig)) continue;
    if (p.size() < 3 || !up(p[0]) || !std::all_of(p.begin() + 1, p.end(), low)) return s;
    ++words;
  }
  return words ? join(v) : s;
}

struct Look { int up = 0, low = 0; };
Look lookOf(const std::string& s) {
  Look l;
  for (char c : s) { l.up += up(c); l.low += low(c); }
  return l;
}
bool shouts(const std::string& s) {
  const Look l = lookOf(s);
  if (l.low * 6 > l.up || (l.up < 4 && s.find(' ') == std::string::npos)) return false;
  std::string run;  // at least one word that is one: "TB 303 MS" does not shout
  for (size_t i = 0; i <= s.size(); ++i) {
    if (i < s.size() && abc(s[i])) { run += s[i]; continue; }
    if (run.size() >= 3 && vowel(run) && !short_().count(run)) return true;
    run.clear();
  }
  return false;
}

// separators that stand for spaces
std::string spaced(const std::string& in) {
  std::string s;
  for (size_t i = 0; i < in.size(); ++i) {
    if (in[i] == '%' && in.compare(i, 3, "%20") == 0) { s += ' '; i += 2; }
    else s += in[i] == '_' ? ' ' : in[i];
  }
  s = trimmed(s);
  if (s.find(' ') == std::string::npos) {
    int dash = 0, dot = 0;
    for (size_t i = 1; i + 1 < s.size(); ++i) {
      dash += s[i] == '-' && s[i - 1] != '-' && s[i + 1] != '-';
      dot += s[i] == '.' && s[i - 1] != '.' && s[i + 1] != '.' && (abc(s[i - 1]) || abc(s[i + 1]));
    }
    if (dash >= 2) for (char& c : s) if (c == '-') c = ' ';
    if (dot >= 2 || (dot == 1 && !dash)) for (size_t i = 1; i + 1 < s.size(); ++i) if (s[i] == '.' && (abc(s[i - 1]) || abc(s[i + 1]))) s[i] = ' ';
  }
  return join(split(s));
}

std::string cased(const std::string& s, bool sureUp, bool sureLow) {
  const Look l = lookOf(s);
  const bool loud = shouts(s) || (sureUp && l.up && !l.low), soft = !l.up && l.low && (sureLow || l.low > 1);
  if (!loud && !soft) return s;
  std::vector<std::string> v = split(s);
  for (size_t i = 0; i < v.size(); ++i) {
    if (loud && lookOf(v[i]).low) continue;  // it has its own way of writing
    v[i] = titleWord(v[i], i == 0, loud);
  }
  return join(v);
}

std::string words(const std::string& raw) {  // without its case
  const std::string r = trimmed(noEnding(trimmed(readable(raw))));
  std::string s = spaced(r);
  if (s.find(' ') == std::string::npos && s.size() == r.size()) s = camel(s);
  return s;
}

// what a preset's name starts or ends with when a maker sorts by it
const std::map<std::string, const char*>& codes() {
  static const std::map<std::string, const char*> k{
      {"BA", "Bass"}, {"BS", "Bass"}, {"BSS", "Bass"}, {"BASS", "Bass"}, {"RS", "Bass"}, {"SUB", "Bass"}, {"LD", "Leads"}, {"LE", "Leads"}, {"LEAD", "Leads"}, {"PD", "Pads"}, {"PA", "Pads"}, {"PAD", "Pads"},
      {"PL", "Plucks"}, {"PLK", "Plucks"}, {"PLUCK", "Plucks"}, {"SY", "Synths"}, {"SYN", "Synths"}, {"SYNTH", "Synths"}, {"PS", "Synths"}, {"KY", "Keys"}, {"KB", "Keys"}, {"KEY", "Keys"}, {"KEYS", "Keys"}, {"PN", "Keys"}, {"PNO", "Keys"},
      {"OR", "Keys"}, {"ORG", "Keys"}, {"FX", "FX"}, {"SFX", "FX"}, {"SE", "FX"}, {"AR", "Arps"}, {"ARP", "Arps"}, {"SQ", "Arps"}, {"SEQ", "Arps"}, {"DR", "Drums"}, {"DRM", "Drums"}, {"DRUM", "Drums"}, {"PC", "Drums"}, {"PRC", "Drums"},
      {"PERC", "Drums"}, {"KICK", "Drums"}, {"BR", "Brass"}, {"BRS", "Brass"}, {"BRASS", "Brass"}, {"ST", "Strings"}, {"STR", "Strings"}, {"BL", "Bells"}, {"BE", "Bells"}, {"BELL", "Bells"}, {"ML", "Bells"}, {"CH", "Chords"}, {"CHD", "Chords"},
      {"CHORD", "Chords"}, {"STAB", "Chords"}, {"VO", "Vocals"}, {"VOX", "Vocals"}, {"AT", "Textures"}, {"ATM", "Textures"}, {"ATMO", "Textures"}, {"TX", "Textures"}, {"TEX", "Textures"}, {"DN", "Textures"}, {"DRN", "Textures"},
      {"DRONE", "Textures"}, {"AM", "Textures"}, {"AMB", "Textures"}, {"GT", "Guitars"}, {"GTR", "Guitars"}};
  return k;
}
std::string bare(const std::string& w) {  // "[BA]", "BA:", "BA." -> "BA"
  size_t a = 0, b = w.size();
  while (a < b && !abc(w[a]) && !dig(w[a])) ++a;
  while (b > a && !abc(w[b - 1]) && !dig(w[b - 1])) --b;
  return w.substr(a, b - a);
}
const char* codeOf(const std::string& w) {
  const std::string b = bare(w);
  if (!all(b, up)) return nullptr;
  auto it = codes().find(b);
  return it == codes().end() ? nullptr : it->second;
}

// "Program 12", "Default", "-": the plug-in only counts
bool nothing(const std::string& name) {
  std::string s;
  for (char c : lower(name)) if (abc(c) || (unsigned char)c >= 0x80) s += c;
  static const std::set<std::string> k{"", "program", "prog", "prg", "preset", "patch", "default", "empty", "untitled", "unnamed", "none", "bank", "user", "slot", "factory", "factorydefault", "defaultpreset", "factorypreset", "emptypreset", "emptyslot",
                                       "userpreset", "defaultsetting", "defaultprogram", "na", "notused", "unused"};
  return k.count(s) > 0;
}

struct One {
  std::vector<std::string> w;
  std::string group;
};

// the numbers a list is counted with: "001 Fat Bass", "12. Warm Pad"
void dropCount(std::vector<One>& L, const std::vector<size_t>& at) {
  if (at.size() < 4) return;
  std::set<int> had;
  size_t n = 0;
  auto number = [](const std::string& w) {
    const std::string b = bare(w);
    return b.size() <= 4 && all(b, dig) ? std::atoi(b.c_str()) : -1;
  };
  for (size_t i : at) {
    if (L[i].w.size() < 2) continue;
    const int k = number(L[i].w[0]);
    if (k < 0) continue;
    ++n;
    had.insert(k);
  }
  if (n * 10 < at.size() * 8 || had.size() * 10 < n * 7) return;
  for (size_t i : at) if (L[i].w.size() > 1 && number(L[i].w[0]) >= 0) {
    L[i].w.erase(L[i].w.begin());
    if (L[i].w.size() > 1 && bare(L[i].w[0]).empty()) L[i].w.erase(L[i].w.begin());
  }
}

// what a whole list starts with and that says nothing: the plug-in's own name, the maker's, a maker's short sign ("KSHMR", "VPS")
void dropStart(std::vector<One>& L, const std::vector<size_t>& at, const std::set<std::string>& own) {
  if (at.size() < 4) return;
  for (int round = 0; round < 3; ++round) {
    std::map<std::string, size_t> n;
    for (size_t i : at) if (L[i].w.size() > 1) ++n[L[i].w[0]];
    auto top = std::max_element(n.begin(), n.end(), [](auto& a, auto& b) { return a.second < b.second; });
    if (top == n.end() || top->second * 10 < at.size() * 8) return;
    const std::string b = bare(top->first);
    const bool sign = b.size() >= 2 && b.size() <= 8 && std::all_of(b.begin(), b.end(), [](char c) { return up(c) || dig(c); }) && !all(b, dig) && !codes().count(b) &&
                      (!vowel(b) || std::any_of(b.begin(), b.end(), dig) || !shouts(join(L[at[0]].w)));
    if (!b.empty() && !sign && !own.count(lower(b))) return;
    size_t good = 0;
    for (size_t i : at) if (L[i].w.size() > 1 && L[i].w[0] == top->first) {
      const Look l = lookOf(join({L[i].w.begin() + 1, L[i].w.end()}));
      good += l.up + l.low >= 2;
    }
    if (good < top->second) return;  // "Bass 1", "Bass 2": then it is the name
    const std::string t = top->first;
    for (size_t i : at) if (L[i].w.size() > 1 && L[i].w[0] == t) L[i].w.erase(L[i].w.begin());
  }
}

void takeCodes(std::vector<One>& L, const std::vector<size_t>& at) {
  if (at.size() < 6) return;
  for (bool front : {true, false}) {
    size_t n = 0;
    std::set<std::string> kinds;
    auto spot = [&](One& o) -> std::string& { return front ? o.w.front() : o.w.back(); };
    for (size_t i : at) {
      if (L[i].w.size() < 2) continue;
      if (const char* g = codeOf(spot(L[i]))) { ++n; kinds.insert(g); }
    }
    if (n * 10 < at.size() * 6 || kinds.size() < 2) continue;
    for (size_t i : at) {
      if (L[i].w.size() < 2) continue;
      std::string& w = spot(L[i]);
      const char* g = codeOf(w);
      if (!g) continue;
      L[i].group = g;
      if (bare(w).size() > 3) { w = headed(bare(w)); continue; }  // "BASS": a word, it stays
      if (front) L[i].w.erase(L[i].w.begin());
      else L[i].w.pop_back();
      while (L[i].w.size() > 1 && bare(front ? L[i].w.front() : L[i].w.back()).empty()) front ? (void)L[i].w.erase(L[i].w.begin()) : L[i].w.pop_back();
    }
    return;
  }
}

struct Store {
  std::unordered_map<std::string, std::vector<PlugPreset>> v;
  uint64_t version = 1;
  size_t n = 0;
  bool tidy = true;
};
Store& store() { static Store s; return s; }

}  // namespace

std::string tidyName(const std::string& raw) {
  const std::string s = cased(words(raw), false, false);
  return s.empty() ? readable(raw) : s;
}

std::string presetGroup(const std::string& text, bool inst) {
  std::string t = " ";
  char b = ' ';
  for (char c : text) {  // "FatBass01" -> " fat bass 01 "
    if (up(c) && low(b)) t += ' ';
    t += abc(c) || (unsigned char)c >= 0x80 ? down(c) : dig(c) ? c : ' ';
    b = c;
  }
  t += ' ';
  struct G { const char* to; std::initializer_list<const char*> w; };  // a word starts like this; "x " = the whole word
  static const std::initializer_list<G> kInst{
      {"Bass", {"bass", "sub ", "subs ", "reese", "808", "wobble", "growl"}},
      {"Drums", {"drum", "kick", "snare", "hihat", "hi hat", "hat ", "hats ", "clap", "perc", "tom ", "toms ", "cymbal", "kit ", "kits "}},
      {"Leads", {"lead", "solo "}},
      {"Pads", {"pad ", "pads "}},
      {"Plucks", {"pluck"}},
      {"Arps", {"arp ", "arps ", "arpeg", "seq ", "seqs ", "sequence", "sequencer"}},
      {"Bells", {"bell", "mallet", "chime", "glock", "vibraphone", "marimba", "kalimba"}},
      {"Keys", {"key ", "keys ", "keyboard", "piano", "organ", "rhodes", "wurli", "clav", "epiano", "e piano", "harpsi"}},
      {"Strings", {"string", "pizz", "violin", "cello", "viola", "orchestra"}},
      {"Brass", {"brass", "horn", "trumpet", "trombone", "sax"}},
      {"Winds", {"flute", "wind", "clarinet", "oboe", "reed"}},
      {"Vocals", {"vocal", "vox", "voice", "choir", "vocoder", "talk"}},
      {"Guitars", {"guitar", "gtr", "sitar", "harp "}},
      {"Chords", {"chord", "stab"}},
      {"Textures", {"atmo", "ambien", "drone", "texture", "soundscape", "scape", "cinematic", "evolving"}},
      {"FX", {"fx ", "sfx ", "effect", "riser", "rise ", "impact", "sweep", "noise", "downlifter", "uplifter", "transition", "hit ", "hits "}},
      {"Synths", {"synth", "poly", "saw ", "saws ", "supersaw"}},
      {"Init", {"init "}}};
  static const std::initializer_list<G> kFx{
      {"Drums", {"drum", "kick", "snare", "hat ", "hats ", "clap", "perc", "tom ", "toms ", "overhead"}},
      {"Bass", {"bass", "sub ", "808"}},
      {"Vocals", {"vocal", "vox", "voice", "deess", "de ess"}},
      {"Guitars", {"guitar", "gtr", "amp "}},
      {"Keys", {"key ", "keys ", "piano", "organ"}},
      {"Synths", {"synth", "lead", "pad ", "pads "}},
      {"Mastering", {"master"}},
      {"Bus", {"bus ", "buss ", "mix ", "glue"}},
      {"Halls", {"hall", "church", "cathedral"}},
      {"Rooms", {"room", "chamber", "ambience", "studio"}},
      {"Plates", {"plate", "spring"}},
      {"Echo", {"echo", "delay", "slap", "ping pong", "dub "}},
      {"Chorus", {"chorus", "ensemble", "flang", "phas"}},
      {"Drive", {"drive", "dist", "satur", "fuzz", "crush", "tape", "lo fi", "lofi"}},
      {"Creative", {"creative", "special", "fx ", "effect", "weird", "glitch", "experimental"}},
      {"Init", {"init ", "default "}}};
  // the last word says what it is ("Bass Pad" is a pad), so the group that is named last wins
  std::string best;
  size_t bestAt = 0;
  for (const G& g : inst ? kInst : kFx)
    for (const char* w : g.w)
      if (const size_t at = t.rfind(" " + std::string(w)); at != std::string::npos && (best.empty() || at > bestAt)) { best = g.to; bestAt = at; }
  return best;
}

RawPreset rawPreset(const std::string& id, const std::string& name) {
  RawPreset r{id, name, "", ""};
  if (id.compare(0, 5, "file:") != 0) return r;
  const size_t e = id.find_last_of("/\\");
  if (e == std::string::npos || e < 6) return r;
  const size_t b = id.find_last_of("/\\", e - 1);
  r.folder = id.substr(b == std::string::npos ? 5 : b + 1, e - (b == std::string::npos ? 5 : b + 1));
  return r;
}

std::vector<PlugPreset> showPresets(const std::vector<RawPreset>& in, const std::string& plugin, const std::string& maker, bool inst, bool tidy) {
  std::vector<const RawPreset*> all;
  std::set<std::string> had;
  for (auto& p : in) if (!nothing(p.name) && had.insert(p.id).second) all.push_back(&p);
  std::vector<PlugPreset> out;
  if (all.empty()) return out;
  std::vector<One> L(all.size());
  std::map<std::string, std::vector<size_t>> folders;
  int loud = 0, soft = 0;
  std::vector<std::string> plain(all.size());
  for (size_t i = 0; i < all.size(); ++i) {
    plain[i] = words(all[i]->name);
    const Look l = lookOf(plain[i]);
    loud += l.up > 1 && !l.low;
    soft += l.low && !l.up;
    L[i].w = split(plain[i]);
    folders[all[i]->folder].push_back(i);
  }
  const bool sureUp = loud * 10 >= (int)all.size() * 6 && all.size() >= 4, sureLow = soft * 10 >= (int)all.size() * 6;
  std::set<std::string> own;
  for (const std::string& s : {plugin, maker}) for (auto& w : split(spaced(s))) if (const std::string b = lower(bare(w)); b.size() > 1) own.insert(b);
  for (auto& [f, at] : folders) {
    dropCount(L, at);
    dropStart(L, at, own);
    takeCodes(L, at);
    dropCount(L, at);
  }
  std::map<std::string, std::vector<size_t>> same;
  for (size_t i = 0; i < all.size(); ++i) {
    const RawPreset& r = *all[i];
    PlugPreset p;
    p.id = r.id;
    const std::string own_ = trimmed(readable(noEnding(r.name)));
    p.name = tidy ? cased(trimmed(join(L[i].w)), sureUp, sureLow) : own_;
    if (p.name.empty()) p.name = own_.empty() ? readable(r.name) : own_;
    if (p.name != r.name) p.raw = r.name;
    // what the file says, where it lies, how its maker sorts it, else what its name speaks of
    for (const std::string* from : {&r.kind, &r.folder})
      if (p.folder.empty() && lower(*from) != lower(plugin)) p.folder = presetGroup(*from, inst);
    if (p.folder.empty()) p.folder = L[i].group;
    if (p.folder.empty()) p.folder = presetGroup(plain[i], inst);
    if (p.folder.empty()) p.folder = "Other";
    if (tidy) same[lower(p.name) + "\n" + p.folder].push_back(i);
    out.push_back(std::move(p));
  }
  // two that came out alike keep more of their own names
  for (auto& [k, at] : same) {
    if (at.size() < 2) continue;
    std::set<std::string> n;
    for (size_t i : at) n.insert(lower(cased(plain[i], sureUp, sureLow)));
    for (size_t i : at) {
      out[i].name = n.size() == at.size() ? cased(plain[i], sureUp, sureLow) : trimmed(readable(all[i]->name));
      out[i].raw = out[i].name == all[i]->name ? "" : all[i]->name;
    }
  }
  return out;
}

void setPlugPresets(const std::string& type, std::vector<PlugPreset> v) {
  Store& s = store();
  auto it = s.v.find(type);
  if (it == s.v.end() && v.empty()) return;
  ++s.version;
  if (it != s.v.end()) { s.n -= it->second.size(); s.v.erase(it); }
  s.n += v.size();
  if (!v.empty()) s.v.emplace(type, std::move(v));
}
const std::vector<PlugPreset>& plugPresets(const std::string& type) {
  static const std::vector<PlugPreset> none;
  auto it = store().v.find(type);
  return it == store().v.end() ? none : it->second;
}
void clearPlugPresets() { Store& s = store(); if (s.v.empty()) return; s.v.clear(); s.n = 0; ++s.version; }
uint64_t plugPresetsVersion() { return store().version; }
size_t plugPresetCount() { return store().n; }
bool presetsTidied() { return store().tidy; }
void tidyPresets(bool on) { store().tidy = on; }

size_t presetCount(const DeviceDef& d) { return d.plug() ? plugPresets(d.type).size() : d.presets.size(); }

}  // namespace fn::dev
