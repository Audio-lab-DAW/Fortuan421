// Fortuan Native (task NGP, worker midiwin): Chord Match rules and data, ported from tools/edits/cmb_block.js (see chordmatch.h).
#include "midiwin/chordmatch.h"
#include "core/safe_text.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <set>

namespace fn::midiwin {

namespace {
struct LibLine {
  const char *name, *key, *cfg, *chords;  // name, key and scale, settings, chord rows (the page's CMB_LIB line)
};
#include "midiwin/cmb_lib.inc"

int pcOf(int v) { return ((v % 12) + 12) % 12; }

SkColor hexColor(const char* h) {
  if (*h == '#') ++h;
  unsigned v = (unsigned)std::strtoul(h, nullptr, 16);
  return 0xff000000u | v;
}

int noteIndex(const std::string& n) {
  static const char* names[] = {"C", "C#", "Db", "D", "D#", "Eb", "E", "F", "F#", "Gb", "G", "G#", "Ab", "A", "A#", "Bb", "B"};
  static const int pcs[] = {0, 1, 1, 2, 3, 3, 4, 5, 6, 6, 7, 8, 8, 9, 10, 10, 11};
  for (int i = 0; i < 17; ++i) if (n == names[i]) return pcs[i];
  return -1;
}

std::set<int> pcsOf(const Chord& c) {
  std::set<int> s;
  for (int v : chordType(c.q).iv) s.insert(pcOf(v));
  return s;
}

bool minorScale(const std::string& sn) {
  if (const ScaleDef* d = scaleDef(sn)) return d->steps.size() > 2 && d->steps[2] == 3;
  std::string l = sn;
  for (char& ch : l) ch = (char)std::tolower((unsigned char)ch);
  return l.find("minor") != std::string::npos || l.find("dorian") != std::string::npos || l.find("phrygian") != std::string::npos ||
         l.find("blues") != std::string::npos;
}

}  // namespace
char jobInKey(const Chord& c, const ScaleKey& K) {
  int iv = pcOf(c.r - K.r);
  bool mn = minorScale(K.sn);
  static const int majIv[] = {0, 4, 9, 2, 5, 7, 11};
  static const char majJ[] = {'h', 'f', 'f', 's', 's', 'd', 'd'};
  static const int minIv[] = {0, 3, 8, 10, 5, 2, 7, 11};
  static const char minJ[] = {'h', 'f', 'f', 'f', 's', 's', 'd', 'd'};
  if (mn) { for (int i = 0; i < 8; ++i) if (minIv[i] == iv) return minJ[i]; }
  else { for (int i = 0; i < 7; ++i) if (majIv[i] == iv) return majJ[i]; }
  return 'c';
}
namespace {
}  // namespace

// ---- tables

const std::vector<ChordType>& chordTypes() {
  static const std::vector<ChordType> q = {
      {"maj", "", "Major", {0, 4, 7}}, {"min", "m", "Minor", {0, 3, 7}}, {"7", "7", "7th", {0, 4, 7, 10}},
      {"maj7", "maj7", "Major 7th", {0, 4, 7, 11}}, {"m7", "m7", "Minor 7th", {0, 3, 7, 10}}, {"dim", "dim", "Diminished", {0, 3, 6}},
      {"m7b5", "m7b5", "Half-diminished", {0, 3, 6, 10}}, {"dim7", "dim7", "Diminished 7th", {0, 3, 6, 9}},
      {"aug", "aug", "Augmented", {0, 4, 8}}, {"sus2", "sus2", "Sus 2", {0, 2, 7}}, {"sus4", "sus4", "Sus 4", {0, 5, 7}},
      {"7sus4", "7sus4", "7th sus 4", {0, 5, 7, 10}}, {"6", "6", "6th", {0, 4, 7, 9}}, {"m6", "m6", "Minor 6th", {0, 3, 7, 9}},
      {"add9", "add9", "Add 9", {0, 4, 7, 14}}, {"madd9", "madd9", "Minor add 9", {0, 3, 7, 14}}, {"9", "9", "9th", {0, 4, 7, 10, 14}},
      {"maj9", "maj9", "Major 9th", {0, 4, 7, 11, 14}}, {"m9", "m9", "Minor 9th", {0, 3, 7, 10, 14}}, {"5", "5", "Power", {0, 7}},
      {"69", "69", "6/9", {0, 4, 7, 9, 14}}, {"mmaj7", "mMaj7", "Minor major 7th", {0, 3, 7, 11}},
      {"7b9", "7b9", "7th flat 9", {0, 4, 7, 10, 13}}, {"7#9", "7#9", "7th sharp 9", {0, 4, 7, 10, 15}},
      {"7#5", "7#5", "7th sharp 5", {0, 4, 8, 10}}, {"9sus4", "9sus4", "9th sus 4", {0, 5, 7, 10, 14}},
      {"13", "13", "13th", {0, 4, 10, 14, 21}}, {"m11", "m11", "Minor 11th", {0, 3, 10, 14, 17}},
      {"maj7#11", "maj7#11", "Major 7th sharp 11", {0, 4, 7, 11, 18}}};
  return q;
}
const ChordType& chordType(const std::string& id) {
  for (const ChordType& t : chordTypes()) if (id == t.id) return t;
  return chordTypes()[0];
}

namespace {
const std::vector<std::pair<std::string, ScaleDef>>& scales() {
  static const std::vector<std::pair<std::string, ScaleDef>> s = {
      {"major", {{0, 2, 4, 5, 7, 9, 11}, 0}}, {"minor", {{0, 2, 3, 5, 7, 8, 10}, 3}}, {"dorian", {{0, 2, 3, 5, 7, 9, 10}, 10}},
      {"mixolydian", {{0, 2, 4, 5, 7, 9, 10}, 5}}, {"lydian", {{0, 2, 4, 6, 7, 9, 11}, 7}}, {"phrygian", {{0, 1, 3, 5, 7, 8, 10}, 8}},
      {"harmonic minor", {{0, 2, 3, 5, 7, 8, 11}, 3}}, {"phrygian dominant", {{0, 1, 4, 5, 7, 8, 10}, 8}},
      {"major pentatonic", {{0, 2, 4, 7, 9}, 0}}, {"minor pentatonic", {{0, 3, 5, 7, 10}, 3}}, {"blues", {{0, 3, 5, 6, 7, 10}, 3}}};
  return s;
}
}  // namespace
const ScaleDef* scaleDef(const std::string& name) {
  for (auto& s : scales()) if (s.first == name) return &s.second;
  return nullptr;
}
std::vector<std::string> scaleNames() {
  std::vector<std::string> r;
  for (auto& s : scales()) r.push_back(s.first);
  return r;
}
bool keyIsMinor(const ScaleKey& k) { return minorScale(k.sn); }

Chord makeChord(int r, const std::string& q, int o) {
  Chord c;
  c.r = pcOf(r);
  c.q = q.empty() ? "maj" : q;
  c.o = o;
  c.inv = -1;
  return c;
}

// ---- the library

int libCount() { return (int)(sizeof(kLib) / sizeof(kLib[0])); }
int libGroupCount() { return (int)(sizeof(kLibGroups) / sizeof(kLibGroups[0])); }
const LibGroup& libGroup(int g) { return kLibGroups[std::clamp(g, 0, libGroupCount() - 1)]; }

bool parseChordToken(const std::string& t, Chord* c, char* job) {
  // ^([A-G][#b]?)([^@^.]*)(?:@(\d))?(?:\^(\d))?(?:\.(\w))?$
  size_t i = 0;
  if (t.empty() || t[0] < 'A' || t[0] > 'G') return false;
  std::string root(1, t[0]);
  i = 1;
  if (i < t.size() && (t[i] == '#' || t[i] == 'b')) root += t[i++];
  size_t j = i;
  while (j < t.size() && t[j] != '@' && t[j] != '^' && t[j] != '.') ++j;
  std::string type = t.substr(i, j - i);
  int oct = -100, inv = -2;
  char jb = 0;
  if (j < t.size() && t[j] == '@') {
    if (j + 1 >= t.size() || !std::isdigit((unsigned char)t[j + 1])) return false;
    oct = t[j + 1] - '0';
    j += 2;
  }
  if (j < t.size() && t[j] == '^') {
    if (j + 1 >= t.size() || !std::isdigit((unsigned char)t[j + 1])) return false;
    inv = t[j + 1] - '0';
    j += 2;
  }
  if (j < t.size() && t[j] == '.') {
    if (j + 1 >= t.size()) return false;
    jb = t[j + 1];
    j += 2;
  }
  if (j != t.size()) return false;
  int r = noteIndex(root);
  if (r < 0) return false;
  const ChordType* Q = nullptr;
  for (const ChordType& q : chordTypes()) if (type == q.shown) { Q = &q; break; }
  if (!Q) for (const ChordType& q : chordTypes()) if (type == q.id) { Q = &q; break; }
  if (!Q) return false;
  c->r = r;
  c->q = Q->id;
  c->o = oct != -100 ? oct : (r >= 7 ? 3 : 4);
  c->inv = inv != -2 ? inv : -1;
  if (job) *job = jb;
  return true;
}

namespace {
std::vector<std::string> split(const std::string& s, char d) {
  std::vector<std::string> r;
  std::string cur;
  for (char ch : s) {
    if (ch == d) { r.push_back(cur); cur.clear(); } else cur += ch;
  }
  r.push_back(cur);
  return r;
}
std::vector<std::string> words(const std::string& s) {
  std::vector<std::string> r;
  std::string cur;
  for (char ch : s) {
    if (std::isspace((unsigned char)ch)) { if (!cur.empty()) r.push_back(cur); cur.clear(); } else cur += ch;
  }
  if (!cur.empty()) r.push_back(cur);
  return r;
}

ChordSet parseLib(int k) {
  const LibLine& L = kLib[k];
  ChordSet s;
  s.name = L.name;
  s.builtin = true;
  s.group = k >> 3;
  std::string ks = L.key;
  size_t sp = ks.find(' ');
  int kr = noteIndex(ks.substr(0, sp));
  ks = sp == std::string::npos ? "major" : ks.substr(sp + 1);
  auto f = split(L.cfg, ',');
  int inv = f.size() > 7 && f[7] == "0" ? 0 : -1;
  auto rows = split(L.chords, '/');
  for (size_t y = 0; y < rows.size() && y < 4; ++y) {
    auto w = words(rows[y]);
    for (size_t x = 0; x < w.size() && x < 8; ++x) {
      if (w[x] == "-") continue;
      Chord c;
      char jb = 0;
      if (!parseChordToken(w[x], &c, &jb)) continue;
      if (c.inv == -1 && inv == 0) c.inv = 0;
      int i = (int)(y * 8 + x);
      s.has[i] = true;
      s.ch[i] = c;
      s.job[i] = jb;
    }
  }
  const ScaleDef* sd = scaleDef(ks);
  bool minor = sd && std::count(sd->steps.begin(), sd->steps.end(), 3) && !std::count(sd->steps.begin(), sd->steps.end(), 4);
  auto put = [&](int i, int st, const char* q, char j) {
    int r = pcOf(kr + st);
    s.has[i] = true;
    s.ch[i] = makeChord(r, q, r >= 7 ? 3 : 4);
    s.job[i] = j;
  };
  struct R3 { int st; const char* q; char j; };
  static const R3 mi[] = {{1, "maj7", 'c'}, {5, "maj", 'c'}, {7, "7", 'd'}, {0, "maj", 'c'}, {5, "m6", 's'}, {0, "mmaj7", 'h'}, {9, "m7b5", 'x'}, {11, "dim7", 'x'}};
  static const R3 ma[] = {{5, "m6", 'c'}, {8, "maj7", 'c'}, {10, "maj", 'c'}, {3, "maj7", 'c'}, {2, "7", 'x'}, {4, "7", 'x'}, {9, "7", 'x'}, {6, "m7b5", 'x'}};
  if (rows.size() < 3) for (int x = 0; x < 8; ++x) { const R3& e = minor ? mi[x] : ma[x]; put(16 + x, e.st, e.q, e.j); }
  for (int x = 0; x < 8; ++x)
    if (s.has[x]) {
      Chord c = s.ch[x];
      s.has[24 + x] = true;
      s.ch[24 + x] = Chord{c.r, "5", std::max(2, c.o - 1), 0};
      s.job[24 + x] = s.job[x];
    }
  s.cfg.rows = std::atoi(f[0].c_str());
  s.cfg.vo = f.size() > 1 ? f[1] : "close";
  s.cfg.cs = f.size() > 2 ? std::atoi(f[2].c_str()) : 0;
  s.cfg.fit = f.size() > 3 ? f[3] : "chord";
  s.cfg.mo = f.size() > 4 ? std::atoi(f[4].c_str()) : 0;
  s.cfg.ms = f.size() > 5 ? std::atoi(f[5].c_str()) : 40;
  s.cfg.sd = f.size() > 6 ? f[6] : "up";
  s.cfg.kr = kr < 0 ? 0 : kr;
  s.cfg.ks = ks;
  return s;
}
}  // namespace

const ChordSet& libSet(int k) {
  static std::vector<std::unique_ptr<ChordSet>> cache(libCount());
  k = std::clamp(k, 0, libCount() - 1);
  if (!cache[k]) cache[k] = std::make_unique<ChordSet>(parseLib(k));
  return *cache[k];
}

ChordSet defaultSet() {
  ChordSet s;
  s.name = "Pop in C";
  s.pin = true;
  const std::pair<int, const char*> r1[] = {{0, "maj"}, {7, "maj"}, {9, "min"}, {5, "maj"}, {2, "min"}, {4, "min"}, {7, "sus4"}, {11, "dim"}};
  const std::pair<int, const char*> r2[] = {{0, "maj7"}, {7, "7"}, {9, "m7"}, {5, "maj7"}, {2, "m7"}, {4, "m7"}, {7, "7sus4"}, {11, "m7b5"}};
  for (int i = 0; i < 8; ++i) {
    s.has[i] = s.has[8 + i] = true;
    s.ch[i] = makeChord(r1[i].first, r1[i].second);
    s.ch[8 + i] = makeChord(r2[i].first, r2[i].second);
  }
  // fill rows 3 and 4 from C major (the page's cmbFillRows(s, 4, 0, 'major'))
  SetCfg keep = s.cfg;
  s.cfg.kr = 0;
  s.cfg.ks = "major";
  fillRows(s, 4);
  s.cfg = keep;
  return s;
}

ScaleKey keyOf(const ChordSet& s) {
  if (!s.cfg.ks.empty() && scaleDef(s.cfg.ks)) return {s.cfg.kr, s.cfg.ks};
  if (s.has[0]) return {s.ch[0].r, chordType(s.ch[0].q).iv[1] == 3 ? "minor" : "major"};
  return {0, "major"};
}

void fillRows(ChordSet& s, int R) {
  ScaleKey K = keyOf(s);
  int r = K.r;
  std::vector<int> sc;
  if (const ScaleDef* d = scaleDef(K.sn)) if (d->steps.size() == 7) sc = d->steps;
  if (sc.empty()) sc = minorScale(K.sn) ? scaleDef("minor")->steps : scaleDef("major")->steps;
  bool minor = sc[2] == 3;
  auto ivs = [&](int k, int n) {
    std::string o;
    const int js[] = {0, 2, 4, 6};
    for (int q = 0; q < n; ++q) {
      int j = js[q];
      int v = sc[(k + j) % 7] + (k + j >= 7 ? 12 : 0) - sc[k];
      if (q) o += ",";
      o += std::to_string(v);
    }
    return o;
  };
  auto tri = [](const std::string& k) -> const char* {
    if (k == "0,4,7") return "maj";
    if (k == "0,3,7") return "min";
    if (k == "0,3,6") return "dim";
    if (k == "0,4,8") return "aug";
    return "maj";
  };
  auto sev = [](const std::string& k) -> const char* {
    if (k == "0,4,7,11") return "maj7";
    if (k == "0,3,7,10") return "m7";
    if (k == "0,4,7,10") return "7";
    if (k == "0,3,6,10") return "m7b5";
    if (k == "0,3,6,9") return "dim7";
    if (k == "0,3,7,11") return "mmaj7";
    if (k == "0,4,8,11") return "maj7";
    return "maj7";
  };
  auto mk = [&](int st, const char* q) { int x = pcOf(r + st); return makeChord(x, q, x >= 7 ? 3 : 4); };
  auto put = [&](int i, Chord c) { if (!s.has[i]) { s.has[i] = true; s.ch[i] = c; s.job[i] = 0; } };
  int n = std::clamp(R, 1, 4);
  for (int k = 0; k < 7; ++k) {
    put(k, mk(sc[k], tri(ivs(k, 3))));
    if (n > 1) put(8 + k, mk(sc[k], sev(ivs(k, 4))));
  }
  put(7, mk(7, "7"));
  if (n > 1) put(15, mk(7, "7sus4"));
  if (n > 2) {
    struct R3 { int st; const char* q; };
    static const R3 mi[] = {{1, "maj7"}, {5, "maj"}, {7, "7"}, {0, "maj"}, {5, "m6"}, {0, "mmaj7"}, {9, "m7b5"}, {11, "dim7"}};
    static const R3 ma[] = {{5, "m6"}, {8, "maj7"}, {10, "maj"}, {3, "maj7"}, {2, "7"}, {4, "7"}, {9, "7"}, {6, "m7b5"}};
    for (int x = 0; x < 8; ++x) { const R3& e = minor ? mi[x] : ma[x]; put(16 + x, mk(e.st, e.q)); }
  }
  if (n > 3)
    for (int x = 0; x < 8; ++x)
      if (s.has[x]) put(24 + x, Chord{s.ch[x].r, "5", std::max(2, s.ch[x].o - 1), 0});
}

SkColor jobColor(char j) {
  switch (j) {
    case 'h': return hexColor("#4c8dff");
    case 'f': return hexColor("#2fd6d0");
    case 's': return hexColor("#3ecf8e");
    case 'd': return hexColor("#ff9a3c");
    case 'c': return hexColor("#b583ff");
    case 'x': return hexColor("#ff5cc8");
    default: return 0;
  }
}

SkColor chordColor(const ChordSet& s, int i) {
  if (i < 0 || i >= kChordPads || !s.has[i]) return hexColor("#4a4e5a");
  if (SkColor c = jobColor(s.job[i])) return c;
  return jobColor(jobInKey(s.ch[i], keyOf(s)));
}

bool flatNames(const SetCfg& cfg) {
  const ScaleDef* d = cfg.ks.empty() ? nullptr : scaleDef(cfg.ks);
  if (!d) return false;
  int v = pcOf(cfg.kr + d->toMajor);
  return v == 5 || v == 10 || v == 3 || v == 8 || v == 1;
}
std::string noteName(int pc, bool flats) {
  static const char* sh[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  static const char* fl[] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
  return (flats ? fl : sh)[pcOf(pc)];
}
std::string chordName(const Chord& c, const SetCfg& cfg) { return noteName(c.r, flatNames(cfg)) + chordType(c.q).shown; }
std::string keyText(const SetCfg& cfg) {
  if (cfg.ks.empty() || !scaleDef(cfg.ks)) return "";
  return noteName(cfg.kr, flatNames(cfg)) + " " + cfg.ks;
}

// ---- next-chord hints (cmbNextSteps, CMB_NEXT)

NextSteps nextSteps(const Chord& c, const ScaleKey& K) {
  static const std::map<int, std::vector<int>> maj = {{0, {5, 7, 9}}, {2, {7, 5}}, {4, {9, 5}}, {5, {0, 7}}, {7, {0, 9}}, {9, {5, 2, 7}},
                                                      {11, {0}}, {10, {5, 0}}, {8, {10, 0}}, {3, {8, 5}}, {1, {0}}, {6, {7}}};
  static const std::map<int, std::vector<int>> mi = {{0, {8, 10, 5}}, {2, {7}}, {3, {8, 10}}, {5, {7, 0}}, {7, {0, 8}},
                                                     {8, {10, 3}}, {10, {3, 0}}, {11, {0}}, {1, {0}}, {6, {7}}};
  std::set<int> I = pcsOf(c);
  int r = pcOf(c.r), k = pcOf(K.r), iv = pcOf(r - k);
  bool mn = minorScale(K.sn);
  NextSteps out;
  auto add = [&](int v) { v = pcOf(v); if (v != r && std::find(out.pcs.begin(), out.pcs.end(), v) == out.pcs.end()) out.pcs.push_back(v); };
  auto has = [&](int v) { return I.count(v) > 0; };
  if (has(4) && has(10) && iv != 7) { add(r + 5); return out; }  // a dominant seventh that is not the key's V: down a fifth
  bool sus = !has(3) && !has(4) && (has(5) || has(2)) && has(7);
  if (has(3) && has(6) && !(mn ? (iv == 2 || iv == 11) : iv == 11)) { add(r + 1); return out; }  // outside diminished: up a semitone
  if (!mn && iv == 5 && has(3)) add(k);  // the borrowed minor fourth goes home
  else {
    const auto& T = mn ? mi : maj;
    auto it = T.find(iv);
    if (it != T.end()) for (int v : it->second) add(k + v);
  }
  out.same = sus;
  if (out.pcs.size() > 3) out.pcs.resize(3);
  return out;
}

std::map<int, int> hints(const ChordSet& s, int i, int rows) {
  std::map<int, int> M;
  int N = std::clamp(rows, 1, 4) * 8;
  if (i < 0 || i >= N || !s.has[i]) return M;
  const Chord& c = s.ch[i];
  NextSteps X = nextSteps(c, keyOf(s));
  int row = i >> 3;
  auto find = [&](auto ok) {
    int b = -1;
    for (int j = 0; j < N; ++j) {
      if (j == i || !s.has[j] || M.count(j) || !ok(s.ch[j])) continue;
      if ((j >> 3) == row) return j;
      if (b < 0) b = j;
    }
    return b;
  };
  int rk = 0;
  if (X.same) {
    int j = find([&](const Chord& q) { auto P = pcsOf(q); return pcOf(q.r) == pcOf(c.r) && (P.count(4) || P.count(3)); });
    if (j >= 0) M[j] = rk++;
  }
  for (int pc : X.pcs) {
    if (rk >= 3) break;
    int j = find([&](const Chord& q) { return pcOf(q.r) == pc; });
    if (j >= 0) M[j] = rk++;
  }
  return M;
}

// ---- Melody fit (cmbEasy)

std::vector<int> easyNotes(const Chord& c, const ScaleKey& K) {
  std::set<int> C = pcsOf(c);
  const ScaleDef* d = scaleDef(K.sn);
  const std::vector<int>& sc = d ? d->steps : scaleDef("major")->steps;
  std::set<int> pool;
  for (int v : sc) pool.insert(pcOf(K.r + v - c.r));
  int th = C.count(4) ? 4 : C.count(3) ? 3 : -1;
  auto ok = [&](int t) { return !C.count(t) && !C.count((t + 11) % 12) && t != 6 && (th < 0 || pcOf(t - th) != 6); };
  std::vector<int> out(C.begin(), C.end());
  auto add = [&](int t) { if (std::find(out.begin(), out.end(), t) == out.end()) out.push_back(t); };
  for (int t : pool) if (ok(t) && C.count((t + 10) % 12)) add(t);
  if (!C.count(10) && !C.count(11) && !C.count(9)) {
    int v = th == 4 ? (pool.count(11) ? 11 : pool.count(10) ? 10 : -1) : (pool.count(10) ? 10 : -1);
    if (v >= 0 && ok(v)) add(v);
  }
  if (out.size() < 5) {
    std::vector<int> fill = th == 4 ? std::vector<int>{2, 9, 7} : th == 3 ? std::vector<int>{10, 5, 7} : std::vector<int>{2, 10, 7, 5};
    for (int t : fill) if (out.size() < 5 && (C.count(t) || ok(t))) add(t);
  }
  std::sort(out.begin(), out.end());
  return out;
}

PadNote melodyPad(const ChordSet& s, const Chord& c, int x, int y, int oct, const PadKey* push) {
  PadNote p;
  const SetCfg& cf = s.cfg;
  std::map<int, int> rl;
  const auto& iv = chordType(c.q).iv;
  for (size_t k = 0; k < iv.size(); ++k) { int q = pcOf(c.r + iv[k]); if (!rl.count(q)) rl[q] = (int)k; }
  auto fin = [&](int m) {
    p.m = m;
    p.root = pcOf(m) == pcOf(c.r);
    p.ct = rl.count(pcOf(m)) > 0;
    p.deg = p.ct ? rl[pcOf(m)] : -1;
  };
  if (cf.fit == "scale" || cf.fit == "safe") {
    const ScaleDef* d = cf.ks.empty() ? nullptr : scaleDef(cf.ks);
    if (push && push->steps.empty()) push = nullptr;
    const std::vector<int>& st = d ? d->steps : push ? push->steps : scaleDef("major")->steps;
    int kr = d ? cf.kr : push ? push->r : 0, L = (int)st.size(), k = y * (L > 5 ? 3 : 2) + x;
    int m = 12 * (oct + 2 + cf.mo) + kr + 12 * (k / L) + st[k % L];
    if (cf.fit == "safe" && !rl.count(pcOf(m)) && rl.count(pcOf(m + 11))) m--;  // the avoid note plays the chord note under it
    if (m < 0 || m > 127) return p;
    fin(m);
    return p;
  }
  ScaleKey K = keyOf(s);
  int r0 = 12 * (oct + 2 + cf.mo) + K.r + (pcOf(c.r - K.r + 5) - 5);  // the root within a fourth of the key note
  bool ez = cf.fit != "tones" && cf.fit != "strum";
  std::vector<int> P;
  if (ez) P = easyNotes(c, K);
  else { auto S = pcsOf(c); P.assign(S.begin(), S.end()); }
  int n = (int)P.size();
  if (!n) return p;
  int k = y * (ez ? 2 : std::max(1, (n + 1) / 2)) + x;
  auto at = [&](int j) { return r0 + 12 * (j / n) + P[j % n]; };
  int m = at(k);
  if (m < 0 || m > 127) return p;
  fin(m);
  if (cf.fit == "strum") {
    for (int j = 0; j < n; ++j) { int q = at(k + j); if (q <= 127) p.ns.push_back(q); }
    if (cf.sd == "down") std::reverse(p.ns.begin(), p.ns.end());
  }
  return p;
}

std::vector<int> chordNotes(const Chord& c, const std::string& vo, const std::vector<int>& L) {
  const auto& I = chordType(c.q).iv;
  int base = 12 * (c.o + 1) + c.r, n = (int)I.size();
  auto at = [&](int k) {
    std::vector<int> a;
    for (int i : I) a.push_back(base + i);
    for (int j = 0; j < k && j < n; ++j) a[j] += 12;
    std::sort(a.begin(), a.end());
    return a;
  };
  std::vector<int> a;
  if (c.inv != -1 || L.empty()) a = at(c.inv == -1 ? 0 : std::min(c.inv, n - 1));
  else {
    double bc = 1e9;
    for (int k = 0; k < n; ++k)
      for (int sh : {-12, 0}) {
        auto b = at(k);
        for (int& x : b) x += sh;
        double cost = std::abs(b[0] - base) * 0.05;
        for (int x : b) { int mn = 1 << 30; for (int y : L) mn = std::min(mn, std::abs(x - y)); cost += mn; }
        if (cost < bc) { bc = cost; a = b; }
      }
  }
  if (vo == "drop2" && a.size() >= 3) {
    int x = a[a.size() - 2];
    a.erase(a.end() - 2);
    a.insert(a.begin(), x - 12);
  } else if (vo == "open" && a.size() >= 3) {
    a[1] += 12;
    std::sort(a.begin(), a.end());
  } else if (vo == "bass" && !a.empty()) {
    a.insert(a.begin(), a[0] - 12);
  }
  return a;
}

const LaneChord* chordAt(const std::vector<LaneChord>& lane, double beat) {
  for (const LaneChord& c : lane) if (beat >= c.b - 1e-9 && beat < c.b + c.l - 1e-9) return &c;
  return nullptr;
}

SkColor shadeColor(SkColor c, int shade) {
  if (!c) return 0;
  float f = shade <= 0 ? 1.f : shade == 1 ? 0.6f : 0.32f;
  auto ch = [&](int sh) { return (unsigned)std::lround(((c >> sh) & 255) * f) << sh; };
  return 0xff000000u | ch(16) | ch(8) | ch(0);
}

// ---- the live state

ChordMatch::ChordMatch() { own.push_back(defaultSet()); }

const ChordSet& ChordMatch::set(int i) const {
  int n = (int)own.size();
  if (i >= 0 && i < n) return own[i];
  return libSet(std::clamp(i - n, 0, libCount() - 1));
}

void ChordMatch::load(int i) {
  if (i < 0 || i >= count()) return;
  fSel = i;
  fCur = fHeld = -1;
  fLastV.clear();
  recent.erase(std::remove(recent.begin(), recent.end(), i), recent.end());
  recent.insert(recent.begin(), i);
  if (recent.size() > 8) recent.resize(8);
}

bool detectChord(const std::vector<int>& notes, Chord* out) {
  if (notes.size() < 2) return false;
  std::vector<int> ms = notes;
  std::sort(ms.begin(), ms.end());
  std::set<int> pc;
  for (int m : ms) pc.insert(m % 12);
  int best = -1000000;
  for (int m : ms)  // the roots in playing order, lowest first: the first of equals wins
    for (const ChordType& t : chordTypes()) {
      std::set<int> q;
      for (int i : t.iv) q.insert((m + i) % 12);
      int hit = 0;
      for (int p : pc) hit += (int)q.count(p);
      const int sc = hit * 3 - ((int)pc.size() - hit) * 4 - ((int)q.size() - hit) * 2 + (m % 12 == ms[0] % 12 ? 1 : 0);
      if (sc > best) { best = sc; out->r = m % 12; out->q = t.id; }
    }
  const auto root = std::find_if(ms.begin(), ms.end(), [&](int m) { return m % 12 == out->r; });
  out->o = std::clamp(*root / 12 - 1, 0, 8);
  out->inv = std::min((int)(root - ms.begin()), (int)chordType(out->q).iv.size() - 1);
  return true;
}

ChordSet& ChordMatch::editable() {
  int n = (int)own.size();
  if (fSel < n) return own[fSel];
  ChordSet c = current();
  c.name = utf8::cut("My " + c.name, 24);
  c.builtin = false;
  c.group = -1;
  c.pin = false;
  own.push_back(c);
  for (int& r : recent) if (r >= n) ++r;
  fSel = n;
  return own.back();
}

PadStyle ChordMatch::padStyle(int pad) const {
  const auto& P = current().pads;
  auto it = P.find(pad);
  return it == P.end() ? PadStyle{} : it->second;
}

void ChordMatch::setPadStyle(int pad, const PadStyle& st) {
  if (pad < 0 || pad > 63) return;
  ChordSet& s = editable();
  if (st.plain()) s.pads.erase(pad);
  else s.pads[pad] = st;
}

void ChordMatch::clearPadStyles() {
  if (!current().pads.empty()) editable().pads.clear();
}

int ChordMatch::rows() const { return zones ? 2 : std::clamp(current().cfg.rows, 1, 4); }

void ChordMatch::setRows(int r) {
  r = std::clamp(r, 1, 4);
  if (current().cfg.rows == r) return;
  ChordSet& s = editable();
  s.cfg.rows = r;
  fillRows(s, r);
  fCur = -1;
}

bool ChordMatch::pinned(int i) const {
  int n = (int)own.size();
  if (i < n) return i >= 0 && own[i].pin;
  return fLibPins.count(set(i).name) > 0;
}
void ChordMatch::setPin(int i, bool on) {
  int n = (int)own.size();
  if (i < 0 || i >= count()) return;
  if (i < n) { own[i].pin = on; return; }
  if (on) fLibPins.insert(set(i).name); else fLibPins.erase(set(i).name);
}

const Chord* ChordMatch::harm() const {
  const ChordSet& s = current();
  int n = rows() * 8;
  if (fLaneOn && fCur < 0) return &fLane;
  if (zones) return zoneChord(std::max(0, fCur), &fHarm) ? &fHarm : nullptr;
  if (fCur >= 0 && fCur < n && s.has[fCur]) return &s.ch[fCur];
  for (int i = 0; i < n; ++i) if (s.has[i]) return &s.ch[i];
  return nullptr;
}

std::map<int, int> ChordMatch::hintMap() const {
  if (!hintsOn) return {};
  if (zones) { Chord c; zoneChord(0, &c); return hints(fZ, fCur, 2); }
  return hints(current(), fCur, rows());
}

PadNote ChordMatch::note(int x, int y, const Chord& c) const {
  const SetCfg& cf = current().cfg;
  PadKey K;
  if (pushKey && cf.ks.empty() && (cf.fit == "scale" || cf.fit == "safe")) K = pushKey();
  return melodyPad(current(), c, x, y, 2, &K);
}

void ChordMatch::step(int d) {
  ChordSet& s = editable();
  for (int i = 0; i < kChordPads; ++i) {
    if (!s.has[i]) continue;
    const int p = std::clamp(s.ch[i].o * 12 + s.ch[i].r + d, 0, 107);
    s.ch[i].o = p / 12;
    s.ch[i].r = p % 12;
  }
  if (!s.cfg.ks.empty()) s.cfg.kr = pcOf(s.cfg.kr + d);
}

void ChordMatch::spread(int key, const std::vector<int>& ns, float vel, int ms, PadSink* out, double now) {
  auto& down = fDown[key];
  for (size_t j = 0; j < ns.size(); ++j) {
    if (j && ms > 0) { fDue.push_back({now + (double)j * ms / 1000, key, ns[j], vel}); continue; }
    down.push_back(ns[j]);
    if (out) out->note(key >= 64 ? 0 : 1, ns[j], vel, true);
  }
  std::stable_sort(fDue.begin(), fDue.end(), [](const Due& a, const Due& b) { return a.t < b.t; });
}

void ChordMatch::tick(double now, PadSink* out) {
  while (!fDue.empty() && fDue.front().t <= now) {
    const Due d = fDue.front();
    fDue.erase(fDue.begin());
    fDown[d.key].push_back(d.m);
    if (out) out->note(d.key >= 64 ? 0 : 1, d.m, d.vel, true);
  }
}

void ChordMatch::stop(int key, PadSink* out) {
  fDue.erase(std::remove_if(fDue.begin(), fDue.end(), [key](const Due& d) { return d.key == key; }), fDue.end());
  auto it = fDown.find(key);
  if (it == fDown.end()) return;
  const std::vector<int> ns = std::move(it->second);
  fDown.erase(it);
  if (out) for (int m : ns) out->note(key >= 64 ? 0 : 1, m, 0, false);
}

void ChordMatch::press(int x, int y, float vel, PadSink* out, double now) {
  if (x < 0 || x > 7 || y < 0 || y > 7) return;
  if (zones) { zonePress(x, y, vel, out, now); return; }
  const ChordSet& s = current();
  int pad = y * 8 + x;
  if (isChordPad(x, y)) {
    int i = chordIndex(x, y);
    if (!s.has[i]) return;
    // one chord sounds at a time: the one before stops
    for (int k = 64; k < 128; ++k) stop(k, out);
    std::vector<int> ns;
    for (int m : chordNotes(s.ch[i], s.cfg.vo, fLastV)) if (m >= 0 && m <= 127) ns.push_back(m);
    fLastV = ns;
    fCur = fHeld = i;
    spread(64 + pad, ns, vel, std::clamp(s.cfg.cs, 0, 250), out, now);
    return;
  }
  const Chord* c = harm();
  if (!c) return;
  PadNote p = note(x, y, *c);
  if (p.m < 0) return;
  stop(pad, out);
  if (p.ns.empty()) spread(pad, {p.m}, vel, 0, out, now);
  else spread(pad, p.ns, vel, std::clamp(s.cfg.ms, 5, 250), out, now);
}

void ChordMatch::release(int x, int y, PadSink* out) {
  int pad = y * 8 + x;
  if (zones && toolAt(x, y) >= 0) {
    if (toolAt(x, y) != (int)ZoneTool::Hold) return;
    fToolDown = false;
    if (fToolUsed) { fProgAt = fProgBar = -1; return; }  // chords were tapped meanwhile: they play now
    if (!prog.empty() || fHeld >= 0) silence(out);        // a tap stops what goes on by itself
    zone.hold = !zone.hold;
    return;
  }
  if (zones && isChordPad(x, y) && (zone.hold || !prog.empty())) return;  // it stays
  if (fDown.count(64 + pad)) fHeld = -1;
  stop(pad, out);
  stop(64 + pad, out);
}

std::array<PadLook, 64> ChordMatch::look() const {
  std::array<PadLook, 64> L{};
  if (zones) { zoneLook(L); return L; }
  const ChordSet& s = current();
  int R = rows();
  auto H = hintMap();
  for (int r = 0; r < R; ++r)
    for (int x = 0; x < 8; ++x) {
      int i = r * 8 + x, y = 7 - r;
      PadLook& p = L[y * 8 + x];
      p.chord = true;
      if (!s.has[i]) continue;
      p.color = chordColor(s, i);
      p.held = fHeld == i;
      p.shade = p.held || i == fCur ? 0 : 1;  // the chord played last at full brightness, the others one step down
      auto h = H.find(i);
      if (h != H.end() && !p.held) p.hint = h->second;
      if (auto st = s.pads.find(y * 8 + x); st != s.pads.end()) {
        if (st->second.color) p.color = st->second.color;
        if (p.shade) {
          p.fx = st->second.fx;
          p.shade = p.fx ? st->second.bright : std::min(2, 1 + st->second.bright);
        }
      }
      p.text = chordName(s.ch[i], s.cfg);
    }
  const Chord* c = harm();
  if (!c) return L;
  SkColor hc;
  {
    int i = -1;
    if (fCur >= 0 && s.has[fCur] && &s.ch[fCur] == c) i = fCur;
    else for (int j = 0; j < kChordPads; ++j) if (s.has[j] && &s.ch[j] == c) { i = j; break; }
    hc = i >= 0 ? chordColor(s, i) : jobColor(jobInKey(*c, keyOf(s)));
  }
  std::set<int> held;
  for (auto& d : fDown) if (d.first < 64) for (int m : d.second) held.insert(m);
  bool fl = flatNames(s.cfg);
  for (int y = 0; y < 8 - R; ++y)
    for (int x = 0; x < 8; ++x) {
      PadNote n = note(x, y, *c);
      PadLook& p = L[y * 8 + x];
      if (n.m < 0) continue;
      p.color = hc;
      p.held = held.count(n.m) > 0;
      p.shade = p.held ? 0 : 2;  // note pads two steps under full
      p.level = n.root ? 0 : n.ct ? 1 : 2;
      p.text = noteName(n.m, fl);
      if (auto st = s.pads.find(y * 8 + x); st != s.pads.end() && !p.held) {
        if (st->second.color) p.color = st->second.color;
        p.fx = st->second.fx;
        p.shade = st->second.bright;  // a note pad with its own look stands out: from full brightness down
      }
    }
  return L;
}

// ---- pad looks and the presets page

const std::vector<std::string>& padEffects() {
  static const std::vector<std::string> v = {"None", "Rainbow", "Breathe slow", "Breathe medium", "Breathe fast", "Flash slow", "Flash medium", "Flash fast"};
  return v;
}

const std::vector<std::pair<SkColor, std::string>>& padColours() {
  static const std::vector<std::pair<SkColor, std::string>> v = {
      {hexColor("#ff4d4d"), "Red"},  {hexColor("#ff9a3c"), "Orange"}, {hexColor("#ffd23c"), "Yellow"}, {hexColor("#9be84a"), "Lime"},
      {hexColor("#3ecf8e"), "Green"}, {hexColor("#2fd6d0"), "Cyan"},   {hexColor("#4c8dff"), "Blue"},   {hexColor("#7d5cff"), "Indigo"},
      {hexColor("#b583ff"), "Violet"}, {hexColor("#ff5cc8"), "Pink"},  {hexColor("#ffffff"), "White"}};
  return v;
}

int padGroupCount() { return 2 + libGroupCount(); }

const char* padGroupName(int g) {
  static const char* kShort[] = {"Favs", "My sets", "Pop", "Soul/Jz", "Hip-hop", "House", "Techno", "Score", "Moods", "Progs", "Keys", "Easy"};
  return g >= 0 && g < (int)std::size(kShort) ? kShort[g] : g >= 2 && g < padGroupCount() ? libGroup(g - 2).name : "";
}

SkColor padGroupColor(int g) {
  return g == 0 ? hexColor("#ffd23c") : g == 1 ? hexColor("#e8ebf2") : g < padGroupCount() ? hexColor(libGroup(g - 2).color) : 0;
}

int padGroupOf(const ChordMatch& m, int set) {
  const int n = (int)m.own.size();
  return set < n ? 1 : 2 + (set - n) / 8;
}

std::vector<int> padGroupItems(const ChordMatch& m, int g) {
  const int n = (int)m.own.size();
  std::vector<int> a;
  if (g == 0) {
    for (int i = 0; i < m.count(); ++i) if (m.pinned(i)) a.push_back(i);
    std::vector<int> r;
    for (int i : m.recent) if (!m.pinned(i)) r.push_back(i);
    if (r.empty()) return a;
    while (a.size() % 8) a.push_back(-1);
    a.insert(a.end(), r.begin(), r.end());
  } else if (g == 1) {
    for (int i = 0; i < n; ++i) a.push_back(i);
  } else {
    for (int i = n + (g - 2) * 8; i < n + (g - 1) * 8 && i < m.count(); ++i) a.push_back(i);
  }
  return a;
}

std::vector<int> padOrder(const ChordMatch& m) {
  std::vector<int> a, b;
  for (int i = 0; i < m.count(); ++i) (m.pinned(i) ? a : b).push_back(i);
  a.insert(a.end(), b.begin(), b.end());
  return a;
}

std::vector<PickGroup> pickGroups(const ChordMatch& m, const std::string& search) {
  std::string q = search;
  for (char& ch : q) ch = (char)std::tolower((unsigned char)ch);
  auto match = [&](int i) {
    if (q.empty()) return true;
    std::string n = m.set(i).name;
    for (char& ch : n) ch = (char)std::tolower((unsigned char)ch);
    return n.find(q) != std::string::npos;
  };
  std::vector<PickGroup> G;
  auto push = [&](const std::string& h, const std::string& n, SkColor c, std::vector<int> items) {
    std::vector<int> f;
    for (int i : items) if (match(i)) f.push_back(i);
    if (!q.empty() && f.empty()) return;
    G.push_back({h, n, c, f});
  };
  std::vector<int> fav, mine;
  for (int i = 0; i < m.count(); ++i) if (m.pinned(i)) fav.push_back(i);
  for (int i = 0; i < (int)m.own.size(); ++i) mine.push_back(i);
  push("Yours", "Favourites", hexColor("#ffd23c"), fav);
  push("Yours", "Recent", hexColor("#a4a9b3"), m.recent);
  push("Yours", "My presets", hexColor("#e8ebf2"), mine);
  int n = (int)m.own.size();
  for (int g = 0; g < libGroupCount(); ++g) {
    std::vector<int> items;
    for (int k = g * 8; k < libCount() && k < g * 8 + 8; ++k) items.push_back(n + k);
    push(libGroup(g).kind, libGroup(g).name, hexColor(libGroup(g).color), items);
  }
  return G;
}

}  // namespace fn::midiwin
