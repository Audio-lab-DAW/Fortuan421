// Fortuan Native (task NUI stage 15): the Generate engine (generate.h).
#include "ai/generate.h"

#include <algorithm>
#include <cmath>

namespace fn::ai {

namespace {
struct Rng {
  uint32_t s;
  explicit Rng(uint32_t seed) : s(seed ? seed * 2654435761u : 1) {}
  double next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s & 0xffffff) / double(0x1000000); }
};
const char* kNoteN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
EuRole R(int st, int h, int rot, double step, double len, const char* vel, int ch, int ro, bool hold = false) {
  EuRole r;
  r.steps = st; r.hits = h; r.rot = rot; r.step = step; r.len = len; r.vel = vel; r.chance = ch; r.rolls = ro; r.hold = hold;
  return r;
}
double velAt(const std::string& shape, int i, int n, Rng& rng) {
  if (shape == "beat") return i % 4 == 0 ? .9 : i % 2 == 0 ? .7 : .55;
  if (shape == "ramp") return .45 + .5 * (n > 1 ? (double)i / (n - 1) : 1);
  if (shape == "rand") return .5 + .45 * rng.next();
  if (shape == "first") return i == 0 ? 1 : .7;
  return .8;
}
}  // namespace

std::vector<int> MusicKey::pcs() const {
  static const int maj[7] = {0, 2, 4, 5, 7, 9, 11}, mn[7] = {0, 2, 3, 5, 7, 8, 10};
  std::vector<int> v;
  for (int i = 0; i < 7; ++i) v.push_back((root + (minor ? mn[i] : maj[i])) % 12);
  return v;
}
std::string MusicKey::name() const { return std::string(kNoteN[((root % 12) + 12) % 12]) + (minor ? " minor" : " major"); }

const std::vector<Genre>& genres() {
  static const std::vector<Genre> G = {
      {"House", 56, {{0, "min7"}, {8, "maj7"}, {3, "maj"}, {10, "maj"}}, R(16, 4, 0, .25, .5, "flat", 100, 0), R(16, 2, 4, .25, .6, "flat", 100, 0),
       R(16, 12, 0, .25, .3, "beat", 95, 0), R(16, 4, 2, .25, .6, "flat", 100, 0), R(16, 5, 1, .25, .3, "rand", 85, 0), R(16, 4, 2, .25, .9, "flat", 100, 0), {{0, "min"}, {5, "min7"}, {8, "maj7"}, {7, "min7"}}},
      {"Techno", 50, {{0, "min"}, {0, "min"}, {8, "maj"}, {10, "maj"}}, R(16, 4, 0, .25, .4, "flat", 100, 0), R(16, 2, 4, .25, .5, "flat", 100, 0),
       R(16, 12, 0, .25, .3, "beat", 100, 0), R(16, 4, 2, .25, .5, "flat", 100, 0), R(16, 7, 3, .25, .25, "ramp", 80, 0), R(16, 3, 2, .25, .8, "flat", 100, 0), {{0, "min"}, {1, "maj"}, {0, "min"}, {10, "maj"}}},
      {"Eurotechno", 50, {{0, "min"}, {8, "maj"}, {3, "maj"}, {10, "maj"}}, R(16, 4, 0, .25, .45, "flat", 100, 0), R(16, 2, 4, .25, .6, "flat", 100, 0),
       R(16, 16, 0, .25, .2, "beat", 100, 0), R(16, 4, 2, .25, .5, "flat", 100, 0), R(16, 5, 2, .25, .3, "rand", 80, 0), R(16, 8, 1, .25, .7, "beat", 100, 0), {{0, "min"}, {10, "maj"}, {8, "maj"}, {10, "maj"}}, false, true},
      {"Trap", 50, {{0, "min"}, {8, "maj"}, {5, "min"}, {7, "maj"}}, R(8, 3, 0, .5, .6, "flat", 100, 0), R(8, 1, 4, .5, .6, "flat", 100, 0),
       R(16, 16, 0, .25, .3, "beat", 100, 30), R(16, 1, 14, .25, .6, "flat", 60, 0), R(16, 3, 5, .25, .3, "rand", 70, 0), R(8, 3, 0, .5, 4, "flat", 100, 0, true), {{0, "min"}, {1, "maj"}, {8, "maj"}, {7, "maj"}}},
      {"Phonk", 52, {{0, "min"}, {0, "min"}, {8, "maj"}, {7, "maj"}}, R(8, 3, 0, .5, .6, "flat", 100, 0), R(8, 1, 4, .5, .6, "flat", 100, 0),
       R(16, 8, 0, .25, .3, "beat", 100, 15), R(16, 2, 6, .25, .5, "flat", 80, 0), R(16, 5, 0, .25, .4, "beat", 100, 0), R(8, 3, 0, .5, 3, "flat", 100, 0, true), {{0, "min"}, {1, "maj"}, {0, "min"}, {7, "maj"}}, true},
      {"Drum & bass", 50, {{0, "min"}, {8, "maj"}, {3, "maj"}, {10, "maj"}}, R(16, 3, 0, .25, .5, "flat", 100, 0), R(16, 2, 4, .25, .6, "flat", 100, 0),
       R(16, 8, 0, .25, .3, "beat", 100, 10), R(16, 2, 6, .25, .5, "flat", 80, 0), R(16, 5, 2, .25, .3, "rand", 80, 0), R(16, 3, 0, .25, 2.5, "flat", 100, 0, true), {{0, "min7"}, {5, "min7"}, {8, "maj7"}, {10, "dom7"}}},
      {"Afrobeats", 54, {{3, "maj"}, {8, "maj"}, {0, "min"}, {10, "maj"}}, R(8, 3, 0, .25, .5, "flat", 100, 0), R(16, 5, 0, .25, .4, "beat", 100, 0),
       R(16, 12, 0, .25, .3, "rand", 90, 0), R(16, 2, 6, .25, .5, "flat", 90, 0), R(16, 16, 0, .25, .2, "ramp", 90, 0), R(8, 3, 0, .25, 1.2, "flat", 100, 0), {{3, "maj"}, {10, "maj"}, {0, "min"}, {8, "maj"}}},
      {"Lo-fi hip-hop", 62, {{5, "min7"}, {10, "dom7"}, {3, "maj7"}, {0, "min7"}}, R(16, 3, 0, .25, .6, "flat", 100, 0), R(16, 2, 4, .25, .6, "flat", 100, 0),
       R(16, 8, 0, .25, .4, "rand", 100, 0), R(16, 1, 14, .25, .6, "flat", 70, 0), R(16, 3, 6, .25, .4, "flat", 80, 0), R(16, 3, 0, .25, 1.5, "flat", 100, 0, true), {{8, "maj7"}, {7, "min7"}, {5, "min7"}, {3, "maj7"}}},
      {"Pop", 50, {{0, "min"}, {8, "maj"}, {3, "maj"}, {10, "maj"}}, R(16, 4, 0, .25, .5, "flat", 100, 0), R(16, 2, 4, .25, .6, "flat", 100, 0),
       R(16, 8, 0, .25, .4, "beat", 100, 0), R(16, 1, 14, .25, .6, "flat", 80, 0), R(16, 5, 0, .25, .3, "rand", 80, 0), R(8, 8, 0, .5, .9, "beat", 100, 0), {{3, "maj"}, {10, "maj"}, {0, "min"}, {8, "maj"}}},
      {"Psytrance", 50, {{0, "min"}, {0, "min"}, {8, "maj"}, {10, "maj"}}, R(16, 4, 0, .25, .35, "flat", 100, 0), R(16, 2, 4, .25, .5, "flat", 100, 0),
       R(16, 16, 0, .25, .2, "beat", 100, 0), R(16, 4, 2, .25, .5, "flat", 100, 0), R(16, 9, 0, .25, .25, "ramp", 90, 0), R(16, 12, 1, .25, .7, "flat", 100, 0), {{0, "min"}, {1, "maj"}, {0, "min"}, {0, "min"}}},
      {"Hardcore / hardstyle", 50, {{0, "min"}, {8, "maj"}, {10, "maj"}, {7, "maj"}}, R(16, 4, 0, .25, .9, "flat", 100, 0), R(16, 2, 4, .25, .6, "flat", 100, 0),
       R(16, 4, 2, .25, .4, "flat", 100, 0), R(16, 4, 2, .25, .6, "flat", 100, 0), R(16, 6, 1, .25, .3, "rand", 85, 0), R(16, 8, 1, .25, .7, "flat", 100, 0), {{0, "min"}, {10, "maj"}, {8, "maj"}, {7, "maj"}}},
      {"Trance", 50, {{0, "min"}, {8, "maj"}, {3, "maj"}, {10, "maj"}}, R(16, 4, 0, .25, .4, "flat", 100, 0), R(16, 2, 4, .25, .5, "flat", 100, 0),
       R(16, 12, 0, .25, .25, "beat", 100, 0), R(16, 4, 2, .25, .5, "flat", 100, 0), R(16, 5, 2, .25, .3, "rand", 80, 0), R(16, 12, 1, .25, .6, "flat", 100, 0),
       {{0, "min"}, {10, "maj"}, {8, "maj"}, {7, "maj"}}, false, false},
      {"Dubstep", 50, {{0, "min"}, {1, "maj"}, {0, "min"}, {8, "maj"}}, R(16, 3, 0, .25, .6, "flat", 100, 0), R(8, 1, 4, .5, .6, "flat", 100, 0),
       R(16, 8, 0, .25, .3, "beat", 100, 10), R(16, 1, 14, .25, .6, "flat", 60, 0), R(16, 3, 5, .25, .3, "rand", 70, 0), R(8, 3, 0, .5, 1.5, "flat", 100, 0, true),
       {{0, "min"}, {5, "min"}, {8, "maj"}, {7, "maj"}}, false, false},
      {"UK garage", 62, {{0, "min7"}, {5, "min7"}, {10, "dom7"}, {3, "maj7"}}, R(16, 3, 0, .25, .5, "flat", 100, 0), R(16, 2, 4, .25, .6, "flat", 100, 0),
       R(16, 8, 1, .25, .3, "beat", 100, 10), R(16, 4, 2, .25, .5, "flat", 90, 0), R(16, 5, 3, .25, .3, "rand", 80, 0), R(16, 3, 0, .25, 1.2, "flat", 100, 0),
       {{8, "maj7"}, {7, "min7"}, {0, "min7"}, {0, "min7"}}, false, false},
      {"Hip-hop (boom bap)", 58, {{0, "min7"}, {5, "min7"}, {0, "min7"}, {8, "maj7"}}, R(16, 3, 0, .25, .6, "flat", 100, 0), R(16, 2, 4, .25, .6, "flat", 100, 0),
       R(16, 8, 0, .25, .4, "beat", 100, 0), R(16, 1, 14, .25, .6, "flat", 60, 0), R(16, 2, 7, .25, .4, "flat", 70, 0), R(16, 3, 0, .25, 1.5, "flat", 100, 0, true),
       {{0, "min"}, {10, "maj"}, {8, "maj"}, {7, "maj"}}, false, false},
      {"R&B / neo-soul", 60, {{5, "min7"}, {10, "dom7"}, {3, "maj7"}, {8, "maj7"}}, R(16, 3, 0, .25, .6, "flat", 100, 0), R(16, 2, 4, .25, .7, "flat", 100, 0),
       R(16, 8, 0, .25, .4, "rand", 95, 0), R(16, 1, 14, .25, .6, "flat", 60, 0), R(16, 5, 1, .25, .3, "rand", 60, 0), R(16, 4, 0, .25, 1.2, "flat", 100, 0),
       {{8, "maj7"}, {7, "min7"}, {0, "min7"}, {5, "min7"}}, false, false},
      {"Amapiano", 56, {{3, "maj7"}, {5, "min7"}, {0, "min7"}, {10, "maj"}}, R(16, 4, 0, .25, .5, "flat", 100, 0), R(16, 2, 4, .25, .5, "flat", 100, 0),
       R(16, 12, 0, .25, .25, "rand", 90, 0), R(16, 4, 2, .25, .5, "flat", 90, 0), R(16, 16, 0, .25, .2, "ramp", 90, 0), R(16, 5, 3, .25, .8, "beat", 100, 0),
       {{0, "min7"}, {8, "maj7"}, {5, "min7"}, {10, "dom7"}}, false, false},
      {"Reggaeton", 50, {{0, "min"}, {8, "maj"}, {3, "maj"}, {10, "maj"}}, R(16, 4, 0, .25, .5, "flat", 100, 0), R(8, 3, 0, .25, .4, "beat", 100, 0),
       R(16, 8, 0, .25, .3, "beat", 100, 0), R(16, 2, 6, .25, .5, "flat", 80, 0), R(16, 5, 0, .25, .3, "rand", 80, 0), R(8, 3, 0, .25, .9, "flat", 100, 0),
       {{0, "min"}, {5, "min"}, {10, "maj"}, {3, "maj"}}, false, false},
      {"Synthwave", 50, {{0, "min"}, {8, "maj"}, {3, "maj"}, {10, "maj"}}, R(16, 4, 0, .25, .5, "flat", 100, 0), R(16, 2, 4, .25, .7, "flat", 100, 0),
       R(16, 8, 0, .25, .4, "beat", 100, 0), R(16, 4, 2, .25, .5, "flat", 70, 0), R(16, 4, 2, .25, .3, "flat", 80, 0), R(8, 8, 0, .5, .8, "beat", 100, 0),
       {{8, "maj"}, {10, "maj"}, {0, "min"}, {0, "min"}}, false, true},
      {"Ambient / cinematic", 50, {{0, "min"}, {8, "maj7"}, {5, "min"}, {3, "maj7"}}, R(16, 1, 0, .25, 1, "flat", 100, 0), R(16, 1, 8, .25, 1, "flat", 60, 0),
       R(16, 4, 2, .25, .5, "rand", 70, 0), R(16, 1, 14, .25, 1, "flat", 40, 0), R(16, 3, 5, .25, .5, "rand", 50, 0), R(16, 1, 0, .25, 16, "flat", 100, 0, true),
       {{0, "min7"}, {10, "maj"}, {8, "maj7"}, {8, "maj7"}}, false, false},
  };
  return G;
}
const Genre* genre(const std::string& n) {
  for (auto& g : genres()) if (g.name == n) return &g;
  return nullptr;
}

std::vector<bool> euclid(int steps, int hits, int rot) {
  std::vector<bool> out(std::max(0, steps), false);
  if (steps <= 0) return out;
  hits = std::clamp(hits, 0, steps);
  // Bjorklund via the bucket method (same pattern family; starts on a hit)
  for (int i = 0; i < steps; ++i) out[i] = ((i * hits) % steps) < hits;
  if (rot) {
    std::vector<bool> r(steps);
    for (int i = 0; i < steps; ++i) r[((i + rot) % steps + steps) % steps] = out[i];
    out = r;
  }
  return out;
}

std::vector<GNote> genEuclid(const EuOpts& o) {
  std::vector<GNote> n;
  Rng rng(o.seed);
  const auto pat = euclid(o.r.steps, o.r.hits, o.r.rot);
  const double barBeats = o.r.steps * o.r.step;
  const int perBar = std::max(1, (int)std::lround(4 / std::max(1e-6, barBeats)));
  int hitIdx = 0;
  const int total = o.bars * perBar;
  for (int b = 0; b < total; ++b)
    for (int i = 0; i < o.r.steps; ++i) {
      if (!pat[i]) continue;
      if (rng.next() * 100 >= o.r.chance) { ++hitIdx; continue; }
      double s = b * barBeats + i * o.r.step;
      if (i % 2 == 1) s += o.r.step * (o.swing - 50) / 50.0;  // swing pushes the off steps
      if (o.humanize > 0) s += (rng.next() - .5) * o.humanize * o.r.step * .5;
      double len = o.r.len * o.r.step;
      if (o.r.hold) {  // hold until the next hit
        int j = 1;
        while (j < o.r.steps && !pat[(i + j) % o.r.steps]) ++j;
        len = j * o.r.step * .95;
      }
      const double v = velAt(o.r.vel, hitIdx++, o.r.hits, rng);
      if (o.r.rolls && rng.next() * 100 < o.r.rolls) {  // a roll: 2-3 quick notes in the step
        const int k = rng.next() < .5 ? 2 : 3;
        for (int q = 0; q < k; ++q) n.push_back({std::max(0.0, s + q * o.r.step / k), o.r.step / k * .8, o.pitch, v * (.7 + .3 * q / k)});
      } else {
        n.push_back({std::max(0.0, s), len, o.pitch, v});
      }
    }
  return n;
}

std::vector<GNote> genKit(const Genre& g, int bars, uint32_t seed) {
  std::vector<GNote> all;
  const std::pair<const EuRole*, int> parts[] = {{&g.kick, 36}, {&g.snare, 38}, {&g.hats, 42}, {&g.ohat, 46}, {&g.perc, 37}};
  uint32_t s = seed;
  for (auto& [r, p] : parts) {
    EuOpts o;
    o.r = *r;
    o.pitch = p;
    o.bars = bars;
    o.swing = g.swing;
    o.seed = s++;
    auto v = genEuclid(o);
    all.insert(all.end(), v.begin(), v.end());
  }
  std::sort(all.begin(), all.end(), [](auto& a, auto& b) { return a.s < b.s || (a.s == b.s && a.p < b.p); });
  return all;
}

std::vector<int> chordTones(const Chord& c) {
  if (c.q == "maj") return {0, 4, 7};
  if (c.q == "maj7") return {0, 4, 7, 11};
  if (c.q == "min7") return {0, 3, 7, 10};
  if (c.q == "dom7") return {0, 4, 7, 10};
  if (c.q == "dim") return {0, 3, 6};
  if (c.q == "aug") return {0, 4, 8};
  if (c.q == "sus2") return {0, 2, 7};
  if (c.q == "sus4") return {0, 5, 7};
  return {0, 3, 7};
}
std::string chordName(const Chord& c) {
  std::string q = c.q == "maj" ? "" : c.q == "min" ? "m" : c.q == "min7" ? "m7" : c.q == "dom7" ? "7" : c.q;
  return std::string(kNoteN[((c.root % 12) + 12) % 12]) + q;
}

std::vector<Chord> progression(const Genre& g, const MusicKey& k, int bars) {
  const int tonic = k.minor ? k.root : (k.root + 9) % 12;  // the genre tables are written from the minor tonic
  std::vector<Chord> v;
  for (int b = 0; b < bars; ++b) {
    auto& p = g.prog[b % g.prog.size()];
    v.push_back({(tonic + p.first) % 12, p.second});
  }
  return v;
}

std::vector<GNote> genChords(const std::vector<Chord>& prog, int bpc, int octave, bool lead) {
  std::vector<GNote> n;
  std::vector<int> prev;
  for (size_t i = 0; i < prog.size(); ++i) {
    std::vector<int> v;
    const int base = 12 * (octave + 1) + prog[i].root;
    for (int t : chordTones(prog[i])) v.push_back(base + t);
    if (lead && !prev.empty()) {  // each voice moves to the nearest octave of its tone
      for (size_t k = 0; k < v.size(); ++k) {
        const int ref = prev[std::min(k, prev.size() - 1)];
        int best = v[k];
        for (int o = -24; o <= 24; o += 12) if (std::abs(v[k] + o - ref) < std::abs(best - ref)) best = v[k] + o;
        v[k] = best;
      }
      std::sort(v.begin(), v.end());
    }
    for (int p : v) n.push_back({(double)i * bpc, bpc * .98, p, .75});
    prev = v;
  }
  return n;
}

std::vector<GNote> genBass(const std::vector<Chord>& prog, const EuRole& r, int bars, uint32_t seed) {
  std::vector<GNote> out;
  for (int b = 0; b < bars; ++b) {
    EuOpts o;
    o.r = r;
    o.bars = 1;
    o.seed = seed + b;
    const Chord& c = prog.empty() ? Chord{} : prog[b % prog.size()];
    o.pitch = 36 + c.root;
    auto v = genEuclid(o);
    for (auto& x : v) { x.s += b * 4; out.push_back(x); }
  }
  return out;
}

std::vector<GNote> genMelody(const MelOpts& o) {
  struct Role { int lo, hi, dens, leap; double len; const char* rh; };
  const Role R = o.role == "pluck" ? Role{60, 76, 60, 2, .5, "..x.o.x..x.o.x.o"}
                 : o.role == "arp" ? Role{57, 79, 100, 2, .8, "xoxoxoxoxoxoxoxo"}
                 : o.role == "bassl" ? Role{33, 52, 55, 2, .9, "x..o..x...o.x..o"}
                 : o.role == "hook" ? Role{64, 79, 45, 2, 1.6, "x.o.x...o.x.x..."}
                                    : Role{60, 79, 55, 3, .9, "x..o..x.o.x...o."};
  const auto pcs = o.key.pcs();
  std::vector<int> scale;
  for (int p = R.lo; p <= R.hi; ++p)
    if (std::find(pcs.begin(), pcs.end(), p % 12) != pcs.end()) scale.push_back(p);
  if (scale.empty()) return {};
  Rng rng(o.seed);
  // one bar per form letter, made once and reused (A A B A)
  std::vector<std::vector<GNote>> made(4);
  std::vector<bool> have(4, false);
  int idx = (int)scale.size() / 2;
  std::vector<GNote> out;
  const double dens = o.density / 100.0;
  for (int b = 0; b < o.bars; ++b) {
    const char letter = o.form.empty() ? 'A' : o.form[b % o.form.size()];
    const int li = std::clamp(letter - 'A', 0, 3);
    const Chord ch = o.chords.empty() ? Chord{o.key.root, o.key.minor ? "min" : "maj"} : o.chords[b % o.chords.size()];
    std::vector<int> tones;
    for (int t : chordTones(ch)) tones.push_back((ch.root + t) % 12);
    if (!have[li]) {
      std::vector<GNote> bar;
      for (int s = 0; s < 16; ++s) {
        const char r = R.rh[s];
        const double pr = r == 'x' ? .9 : r == 'o' ? .5 : .1;
        if (rng.next() > std::min(1.0, pr * (0.3 + dens))) continue;
        idx = std::clamp(idx + (int)std::lround((rng.next() * 2 - 1) * R.leap), 0, (int)scale.size() - 1);
        int p = scale[idx];
        if (s % 4 == 0) {  // strong beats land on a chord tone
          int best = -1;
          for (int q = p - 4; q <= p + 4; ++q)
            if (q >= R.lo && q <= R.hi && std::find(tones.begin(), tones.end(), q % 12) != tones.end() && (best < 0 || std::abs(q - p) < std::abs(best - p)))
              best = q;
          if (best < 0) best = p;
          p = best;
        }
        bar.push_back({s * .25, R.len * .25 * (r == 'x' ? 2 : 1), p, s % 4 == 0 ? .9 : .7});
      }
      made[li] = bar;
      have[li] = true;
    }
    for (auto n : made[li]) { n.s += b * 4; out.push_back(n); }
    if (b % 4 == 3 || b == o.bars - 1) {  // the phrase ends on the home note
      int home = o.key.root;
      if (!out.empty()) {
        GNote& last = out.back();
        int best = last.p;
        for (int q = last.p - 6; q <= last.p + 6; ++q) if (((q % 12) + 12) % 12 == home) { best = q; break; }
        last.p = best;
      }
    }
  }
  for (auto& n : out) n.l = std::min(n.l, 4.0);
  return out;
}

const char* kTransforms[] = {"reverse", "invert", "transpose", "double", "half", "humanize", "ramp", "fit", "swing", "legato", "octave", nullptr};

std::vector<GNote> transform(const std::vector<GNote>& in, const std::string& w, double a, const MusicKey& key, uint32_t seed) {
  std::vector<GNote> n = in;
  if (n.empty()) return n;
  Rng rng(seed);
  double end = 0;
  int lo = 127, hi = 0;
  for (auto& x : n) { end = std::max(end, x.s + x.l); lo = std::min(lo, x.p); hi = std::max(hi, x.p); }
  end = std::ceil(end / 4) * 4;
  if (w == "reverse") for (auto& x : n) x.s = std::max(0.0, end - x.s - x.l);
  else if (w == "invert") for (auto& x : n) x.p = std::clamp(lo + hi - x.p, 0, 127);
  else if (w == "transpose") for (auto& x : n) x.p = std::clamp(x.p + (int)a, 0, 127);
  else if (w == "octave") for (auto& x : n) x.p = std::clamp(x.p + 12 * (a < 0 ? -1 : 1), 0, 127);
  else if (w == "double") for (auto& x : n) { x.s /= 2; x.l /= 2; }
  else if (w == "half") for (auto& x : n) { x.s *= 2; x.l *= 2; }
  else if (w == "humanize") for (auto& x : n) { x.s = std::max(0.0, x.s + (rng.next() - .5) * .05 * (a ? a : 1)); x.v = std::clamp(x.v + (rng.next() - .5) * .2, .05, 1.0); }
  else if (w == "ramp") for (auto& x : n) x.v = std::clamp(.4 + .6 * (end > 0 ? x.s / end : 0), .05, 1.0);
  else if (w == "fit") {
    const auto pcs = key.pcs();
    for (auto& x : n)
      for (int d = 0; d < 6; ++d) {
        if (std::find(pcs.begin(), pcs.end(), ((x.p - d) % 12 + 12) % 12) != pcs.end()) { x.p -= d; break; }
        if (std::find(pcs.begin(), pcs.end(), (x.p + d) % 12) != pcs.end()) { x.p += d; break; }
      }
  } else if (w == "swing") {
    const double amt = (a ? a : 60) - 50;
    for (auto& x : n) {
      const double q = x.s / .25;
      if (std::fabs(q - std::round(q)) < 1e-6 && ((long)std::lround(q)) % 2 == 1) x.s += .25 * amt / 50;
    }
  } else if (w == "legato") {
    std::sort(n.begin(), n.end(), [](auto& p, auto& q) { return p.s < q.s; });
    for (size_t i = 0; i + 1 < n.size(); ++i) {
      size_t j = i + 1;
      while (j < n.size() && n[j].s <= n[i].s + 1e-9) ++j;
      if (j < n.size()) n[i].l = n[j].s - n[i].s;
    }
  }
  std::sort(n.begin(), n.end(), [](auto& p, auto& q) { return p.s < q.s || (p.s == q.s && p.p < q.p); });
  return n;
}

MusicKey matchKey(const std::vector<GNote>& n) {
  static const double MAJ[12] = {6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88},
                      MIN[12] = {6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17};
  double h[12] = {};
  for (auto& x : n) h[((x.p % 12) + 12) % 12] += std::min(4.0, x.l);
  MusicKey best;
  double bc = -2;
  for (int r = 0; r < 12; ++r)
    for (int m = 0; m < 2; ++m) {
      const double* P = m ? MIN : MAJ;
      double mp = 0, mc = 0, A = 0, B = 0, D = 0;
      for (int i = 0; i < 12; ++i) { mp += P[i]; mc += h[(i + r) % 12]; }
      mp /= 12; mc /= 12;
      for (int i = 0; i < 12; ++i) { const double u = P[i] - mp, v = h[(i + r) % 12] - mc; A += u * v; B += u * u; D += v * v; }
      const double c = A / std::sqrt(B * D > 0 ? B * D : 1);
      if (c > bc) { bc = c; best.root = r; best.minor = m == 1; }
    }
  return best;
}

std::vector<Chord> matchChords(const std::vector<GNote>& n, int bars) {
  std::vector<Chord> out;
  const char* qs[] = {"maj", "min", "dom7", "min7", "maj7"};
  for (int b = 0; b < bars; ++b) {
    double h[12] = {};
    for (auto& x : n) {
      const double a = std::max(x.s, b * 4.0), e = std::min(x.s + x.l, b * 4.0 + 4);
      if (e > a) h[((x.p % 12) + 12) % 12] += e - a;
    }
    Chord best{0, "maj"};
    double bs = -1;
    for (int r = 0; r < 12; ++r)
      for (const char* q : qs) {
        Chord c{r, q};
        const auto t = chordTones(c);
        double s = 0;
        for (int i = 0; i < 12; ++i) {
          const bool in = std::find(t.begin(), t.end(), ((i - r) % 12 + 12) % 12) != t.end();
          s += in ? h[i] : -h[i] * .6;
        }
        s -= t.size() > 3 ? .1 : 0;  // plain triads win ties
        if (h[r] > 0) s += .3;
        if (s > bs) { bs = s; best = c; }
      }
    out.push_back(best);
  }
  return out;
}

}  // namespace fn::ai
