#include "pianoroll/feel.h"

#include <algorithm>
#include <cmath>

#include "pianoroll/extras.h"

namespace fn::pr {
using fm::Value;

namespace {
fm::KeyId K(const char* k) { return fm::key(k); }
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
Value obj(const Value& v) { return v.isObj() ? v : fm::emptyObj(); }
void put(Note& n, const char* k, Value v) { n.raw = v.isNull() ? fm::objWithout(obj(n.raw), K(k)) : fm::objWith(obj(n.raw), K(k), std::move(v)); }
double r3(double x) { return std::round(x * 1000) / 1000; }
std::vector<int> pickAll(const std::vector<Note>& ns, const std::vector<int>& which) {
  if (!which.empty()) return which;
  std::vector<int> r(ns.size());
  for (size_t i = 0; i < r.size(); ++i) r[i] = (int)i;
  return r;
}
Value path(const std::vector<std::pair<double, double>>& p) {
  std::vector<Value> v;
  for (auto [t, x] : p) v.push_back(fm::makeArr({Value::num(r3(t)), Value::num(r3(x))}));
  return fm::makeArr(std::move(v));
}
void setNex(Note& n, const char* pts, const char* kind, const char* amt, const std::vector<std::pair<double, double>>& p, const std::string& id, double a) {
  Value x = obj(obj(n.raw).get("nex"));
  if (p.empty()) for (const char* k : {pts, kind, amt}) x = fm::objWithout(x, K(k));
  else x = fm::objWith(fm::objWith(fm::objWith(x, K(pts), path(p)), K(kind), Value::str(id)), K(amt), Value::num(a));
  put(n, "nex", x.get("ps").isArr() || x.get("pp").isArr() || x.get("pt").isArr() ? x : Value());
}
int mod12(int x) { return (x % 12 + 12) % 12; }
}  // namespace

SeedRng::SeedRng(const std::string& s) {
  uint32_t h1 = 1779033703, h2 = 3144134277u, h3 = 1013904242, h4 = 2773480762u;
  for (unsigned char ch : s) {
    const uint32_t k = ch;
    h1 = h2 ^ ((h1 ^ k) * 597399067u);
    h2 = h3 ^ ((h2 ^ k) * 2869860233u);
    h3 = h4 ^ ((h3 ^ k) * 951274213u);
    h4 = h1 ^ ((h4 ^ k) * 2716044179u);
  }
  h1 = (h3 ^ (h1 >> 18)) * 597399067u;
  h2 = (h4 ^ (h2 >> 22)) * 2869860233u;
  h3 = (h1 ^ (h3 >> 17)) * 951274213u;
  h4 = (h2 ^ (h4 >> 19)) * 2716044179u;
  a = h1 ^ h2 ^ h3 ^ h4; b = h2 ^ h1; c = h3 ^ h1; d = h4 ^ h1;
  for (int i = 0; i < 15; ++i) (*this)();
}
double SeedRng::operator()() {
  uint32_t t = a + b;
  a = b ^ (b >> 9);
  b = c + (c << 3);
  c = (c << 21) | (c >> 11);
  d += 1;
  t += d;
  c += t;
  return t / 4294967296.0;
}

// ---- grooves
std::vector<PoolGroove> groovePool(const Value& mine) {
  std::vector<PoolGroove> r;
  for (const Groove& g : grooves()) {
    PoolGroove p;
    p.name = g.name; p.kind = g.kind;
    for (int i = 0; i < 16; ++i) { p.t[i] = g.t[i]; p.v[i] = g.v[i]; }
    r.push_back(p);
  }
  for (size_t k = 0; k < mine.size(); ++k) {
    Value g = mine.at(k), d = g.get("d");
    PoolGroove p;
    p.name = g.get("name").isStr() ? std::string(g.get("name").str()) : "Groove";
    p.kind = "Mine";
    for (int i = 0; i < 16; ++i) { p.t[i] = num(d.get("t").at(i)); p.v[i] = num(d.get("v").at(i), 1); }
    r.push_back(p);
  }
  return r;
}

PoolGroove grooveOf(const std::vector<Note>& ns, double base, const std::string& name) {
  PoolGroove g;
  g.name = name; g.kind = "Mine";
  double T[16] = {}, V[16] = {}, vm = 0;
  int n[16] = {};
  for (const Note& x : ns) {
    const double ab = base + x.s, st = std::round(ab / 0.25);
    const int i = ((int)st % 16 + 16) % 16;
    T[i] += (ab - st * 0.25) / 0.25; V[i] += x.v; ++n[i];
  }
  for (int i = 0; i < 16; ++i) if (n[i]) vm = std::max(vm, V[i] / n[i]);
  for (int i = 0; i < 16; ++i) { g.t[i] = n[i] ? T[i] / n[i] : 0; g.v[i] = n[i] ? V[i] / n[i] / (vm > 0 ? vm : 1) : 1; }
  return g;
}

Value grooveValue(const PoolGroove& g) {
  std::vector<Value> t, v;
  for (int i = 0; i < 16; ++i) { t.push_back(Value::num(g.t[i])); v.push_back(Value::num(g.v[i])); }
  fm::ObjBuilder d, o;
  d.set(K("t"), fm::makeArr(std::move(t)));
  d.set(K("v"), fm::makeArr(std::move(v)));
  o.set(K("name"), Value::str(g.name));
  o.set(K("d"), d.build());
  return o.build();
}

void applyGroove(std::vector<Note>& ns, const std::vector<int>& which, const PoolGroove& g, int index, double base, double timing, double accents, double randomMs, double bpm) {
  SeedRng R("g" + std::to_string(index));
  for (int k : pickAll(ns, which)) {
    Note& n = ns[k];
    const double ab = base + n.s, st = std::round(ab / 0.25);
    if (std::fabs(ab - st * 0.25) >= 0.09) continue;  // off the 1/16 grid: left alone
    const int i = ((int)st % 16 + 16) % 16;
    n.s = std::max(0.0, n.s + g.t[i] * 0.25 * timing / 100 + (R() - 0.5) * randomMs / 1000 * bpm / 60);
    n.v = std::clamp(n.v * (1 + (g.v[i] - 1) * accents / 100), 0.05, 1.0);
  }
}

void humanize(std::vector<Note>& ns, const std::vector<int>& which, const Human& h, double base, double bpm) {
  SeedRng R("h" + std::to_string(h.seed));
  for (int i : pickAll(ns, which)) {
    Note& n = ns[i];
    const double ab = base + n.s, k = h.tight && std::fabs(ab - std::round(ab)) < 0.02 ? 0.25 : 1;
    n.s = std::max(0.0, n.s + ((R() * 2 - 1) * h.t + h.b) / 1000 * bpm / 60 * k);
    n.v = std::clamp(n.v * (1 + (R() * 2 - 1) * h.v / 100), 0.05, 1.0);
    n.l = std::max(1 / 64.0, n.l * (1 + (R() * 2 - 1) * h.l / 100));
  }
}

// ---- chords of the key
std::vector<KeyChord> keyChords(int root, unsigned mask) {
  static const char *NN[] = {"C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"}, *UP[] = {"I", "II", "III", "IV", "V", "VI", "VII"},
                    *LO[] = {"i", "ii", "iii", "iv", "v", "vi", "vii"};
  std::vector<int> sc;
  for (int i = 0; i < 12; ++i) if (mask >> i & 1) sc.push_back(i);
  if (sc.size() != 7) return {};
  std::vector<KeyChord> r;
  for (int i = 0; i < 7; ++i) {
    const int third = mod12(sc[(i + 2) % 7] - sc[i]), fifth = mod12(sc[(i + 4) % 7] - sc[i]);
    const bool maj = third == 4, dim = fifth == 6;
    r.push_back({std::string(maj ? UP[i] : LO[i]) + (dim ? "°" : ""), std::string(NN[mod12(root + sc[i])]) + (dim ? "°" : maj ? "" : "m"),
                 i == 0 || i == 5 || i == 2 ? 'T' : i == 3 || i == 1 ? 'S' : 'D', sc[i]});
  }
  return r;
}

std::vector<int> keyChordPitches(int root, unsigned mask, int degree, int kind, int inversion, int octave) {
  static const std::vector<int> STEPS[] = {{0, 2, 4}, {0, 2, 4, 6}, {0, 1, 4}, {0, 3, 4}, {0, 2, 4, 8}};
  std::vector<int> sc, ps;
  for (int i = 0; i < 12; ++i) if (mask >> i & 1) sc.push_back(i);
  const int L = (int)sc.size();
  if (L < 7) return ps;
  for (int st : STEPS[std::clamp(kind, 0, 4)]) {
    const int d = degree + st;
    ps.push_back(root + 48 + 12 * (octave + d / L) + sc[d % L]);
  }
  for (int k = 0; k < inversion; ++k) { ps.push_back(ps.front() + 12); ps.erase(ps.begin()); }
  for (int& p : ps) p = std::clamp(p, 0, 127);
  return ps;
}

// ---- chance
const std::vector<Cond>& conditions() {
  static const std::vector<Cond> c = {{"", "Always"}, {"1:2", "1st of every 2"}, {"2:2", "2nd of every 2"}, {"1:3", "1st of every 3"}, {"2:3", "2nd of every 3"},
                                      {"3:3", "3rd of every 3"}, {"1:4", "1st of every 4"}, {"2:4", "2nd of every 4"}, {"3:4", "3rd of every 4"},
                                      {"4:4", "4th of every 4"}, {"first", "Only the first pass"}, {"!first", "Every pass but the first"}};
  return c;
}
double chanceOf(const Note& n) { return n.raw.isObj() ? std::clamp(num(n.raw.get("ch"), 1), 0.0, 1.0) : 1; }
int ratchetOf(const Note& n) { return n.raw.isObj() ? std::clamp((int)num(n.raw.get("rt"), 1), 1, 8) : 1; }
std::string condOf(const Note& n) { return n.raw.isObj() && n.raw.get("cd").isStr() ? std::string(n.raw.get("cd").str()) : ""; }
void setChance(Note& n, double c) { put(n, "ch", c >= 1 ? Value() : Value::num(std::round(std::max(0.0, c) * 100) / 100)); }
void setRatchet(Note& n, int r) { put(n, "rt", r < 2 ? Value() : Value::num(std::min(r, 8))); }
void setCond(Note& n, const std::string& id) { put(n, "cd", id.empty() ? Value() : Value::str(id)); }

// ---- slide and pressure
const std::vector<Shape>& slideShapes() {
  static const std::vector<Shape> s = {{"", "No slide"}, {"up", "Slide up"}, {"down", "Slide down"}, {"scoop", "Scoop up into the note"},
                                       {"drop", "Drop into the note"}, {"fall", "Fall off at the end"}, {"lift", "Lift at the end"}};
  return s;
}
const std::vector<Shape>& pressShapes() {
  static const std::vector<Shape> s = {{"", "Flat (no pressure)"}, {"in", "Swell in"}, {"out", "Swell out"}, {"hump", "Hump"}, {"dip", "Dip"}};
  return s;
}
void setSlideShape(Note& n, const std::string& id, double a) {
  a = std::clamp(a, 0.25, 24.0);
  std::vector<std::pair<double, double>> p;
  if (id == "up") p = {{0, 0}, {1, a}};
  else if (id == "down") p = {{0, 0}, {1, -a}};
  else if (id == "scoop") p = {{0, -a}, {.25, 0}, {1, 0}};
  else if (id == "drop") p = {{0, a}, {.25, 0}, {1, 0}};
  else if (id == "fall") p = {{0, 0}, {.6, 0}, {1, -a}};
  else if (id == "lift") p = {{0, 0}, {.6, 0}, {1, a}};
  setNex(n, "ps", "sk", "sa", p, id, a);
}
void setPressShape(Note& n, const std::string& id, double d) {
  d = std::clamp(d, 0.0, 1.0);
  const double lo = 1 - d;
  std::vector<std::pair<double, double>> p;
  if (id == "in") p = {{0, lo}, {1, 1}};
  else if (id == "out") p = {{0, 1}, {1, lo}};
  else if (id == "hump") p = {{0, lo}, {.5, 1}, {1, lo}};
  else if (id == "dip") p = {{0, 1}, {.5, lo}, {1, 1}};
  setNex(n, "pp", "pk", "pd", p, id, d);
}
std::string slideShapeOf(const Note& n, double* a) {
  Value x = obj(obj(n.raw).get("nex"));
  if (a) *a = num(x.get("sa"), 2);
  return x.get("sk").isStr() ? std::string(x.get("sk").str()) : "";
}
std::string pressShapeOf(const Note& n, double* d) {
  Value x = obj(obj(n.raw).get("nex"));
  if (d) *d = num(x.get("pd"), 0.7);
  return x.get("pk").isStr() ? std::string(x.get("pk").str()) : "";
}

// ---- controllers
std::string ccName(const std::string& k) {
  if (k.empty() || k == "vel") return "Velocity";
  if (k == "ch") return "Chance";
  if (k == "ps") return "Slide";
  if (k == "pp") return "Pressure";
  if (k == "pt") return "Pad slide";
  if (k == "pb") return "Pitch bend";
  static const std::pair<int, const char*> N[] = {
      {0, "Bank select"}, {1, "Mod wheel"}, {2, "Breath"}, {4, "Foot pedal"}, {5, "Glide time"}, {6, "Data entry"}, {7, "Volume"}, {8, "Balance"}, {10, "Pan"},
      {11, "Expression"}, {12, "Effect 1"}, {13, "Effect 2"}, {16, "General 1"}, {17, "General 2"}, {18, "General 3"}, {19, "General 4"}, {64, "Sustain pedal"},
      {65, "Glide on/off"}, {66, "Sostenuto"}, {67, "Soft pedal"}, {68, "Legato"}, {69, "Hold 2"}, {70, "Sound variation"}, {71, "Resonance"}, {72, "Release"},
      {73, "Attack"}, {74, "Brightness"}, {75, "Decay"}, {76, "Vibrato rate"}, {77, "Vibrato depth"}, {78, "Vibrato delay"}, {80, "General 5"}, {81, "General 6"},
      {82, "General 7"}, {83, "General 8"}, {84, "Glide control"}, {88, "Velocity prefix"}, {91, "Reverb send"}, {92, "Tremolo"}, {93, "Chorus send"},
      {94, "Detune"}, {95, "Phaser"}, {120, "All sound off"}, {121, "Reset controllers"}, {123, "All notes off"}};
  const int c = std::atoi(k.c_str());
  for (auto [n, l] : N) if (n == c) return std::string(l) + " · CC" + k;
  return "Controller " + k + " · CC" + k;
}
uint32_t ccColor(const std::string& k) {
  static const uint32_t C[] = {0xff4cc9f0, 0xff3ecf8e, 0xfff5c84c, 0xffff9a3c, 0xffb583ff, 0xffff7ac8, 0xff6fa8ff, 0xffff6b6b};
  if (k == "pb") return 0xffff7ac8;
  if (k == "1") return C[0];
  if (k == "11") return C[1];
  if (k == "7") return C[2];
  if (k == "10") return C[3];
  if (k == "74") return C[4];
  return C[std::atoi(k.c_str()) % 8];
}
double ccRest(const std::string& k) {
  for (const char* m : {"pb", "10", "8", "71", "72", "73", "75", "76"}) if (k == m) return 0.5;
  return k == "7" || k == "11" || k == "74" ? 1 : 0;
}
const std::vector<std::string>& ccCommon() {
  static const std::vector<std::string> c = {"vel", "ch", "ps", "pp", "pt", "pb", "1", "11", "7", "10", "64", "74", "71", "73", "72", "5", "65", "2", "91", "93", "76", "77"};
  return c;
}
std::pair<double, double> ccDraw(CcPts& p, double beat, double v, bool erase, const std::pair<double, double>* from) {
  constexpr double st = 1 / 32.0;
  const double b = std::round(beat / st) * st, a0 = from ? std::min(from->first, b) : b, a1 = from ? std::max(from->first, b) : b;
  v = std::clamp(v, 0.0, 1.0);
  p.erase(std::remove_if(p.begin(), p.end(), [&](auto& q) { return q.first >= a0 - 1e-6 && q.first <= a1 + 1e-6; }), p.end());
  if (!erase) {
    if (from && a1 > a0)
      for (double q = a0; q <= a1 + 1e-6; q += st) p.push_back({q, from->second + (v - from->second) * std::clamp((q - from->first) / (b - from->first), 0.0, 1.0)});
    else p.push_back({b, v});
    std::sort(p.begin(), p.end());
  }
  return {b, v};
}

}  // namespace fn::pr
