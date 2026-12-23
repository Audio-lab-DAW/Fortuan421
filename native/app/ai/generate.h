// Fortuan Native (task NUI stage 15): the Generate engine (the page's Generate window, tasks FT-F15, GNX, GNC, GNM):
//   Euclid    even hits (Bjorklund) per kit role, swing, humanize, velocity shapes, chance, rolls, hold, full kit
//   Melody    hook forms (AABA, ABAB, AAAA), chord notes on strong beats, phrases end on the home note, roles
//   Chords    a genre's progression in the key, voiced close with voice leading
//   Transform reverse, invert, transpose, double/half speed, humanize, velocity ramp, fit to scale, swing, legato
//   Match     key + chord per bar from notes (Krumhansl key, chord templates)
// Pure functions over notes: the window previews them, Generate writes them as one undo step; the assistant calls them too.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace fn::ai {

struct GNote {
  double s = 0, l = .25;  // start and length in beats
  int p = 60;
  double v = .8;
};

struct Chord { int root = 0; std::string q = "min"; };  // root: semitones above C (0..11)

struct MusicKey {
  int root = 9;        // A
  bool minor = true;
  std::vector<int> pcs() const;  // the scale's pitch classes
  std::string name() const;
};

// [steps, hits, rotate, step beats, length x step, velocity shape, chance %, rolls %, hold]
struct EuRole { int steps = 16, hits = 4, rot = 0; double step = .25, len = .5; std::string vel = "flat"; int chance = 100, rolls = 0; bool hold = false; };

struct Genre {
  std::string name;
  int swing = 50;
  std::vector<std::pair<int, std::string>> prog;  // per bar: semitones above the minor tonic, quality
  EuRole kick, snare, hats, ohat, perc, bass;
  std::vector<std::pair<int, std::string>> alt = {};  // a second progression
  bool cowbell = false, octaves = false;             // its percussion is a cowbell; its bass jumps octaves
};
const std::vector<Genre>& genres();
const Genre* genre(const std::string& name);

std::vector<bool> euclid(int steps, int hits, int rot = 0);  // Bjorklund

struct EuOpts { EuRole r; int pitch = 36; int bars = 1; int swing = 50; double humanize = 0; uint32_t seed = 1; };
std::vector<GNote> genEuclid(const EuOpts& o);
// Full kit: kick 36, snare 38, closed hat 42, open hat 46, percussion 37 (General MIDI drum pads)
std::vector<GNote> genKit(const Genre& g, int bars, uint32_t seed = 1);

struct MelOpts {
  MusicKey key;
  std::string role = "lead";   // lead pluck arp bassl hook
  std::string form = "AABA";
  int bars = 4, density = 55;  // %
  std::vector<Chord> chords;   // per bar (empty = the key's tonic)
  uint32_t seed = 1;
};
std::vector<GNote> genMelody(const MelOpts& o);

std::vector<Chord> progression(const Genre& g, const MusicKey& k, int bars);
std::vector<GNote> genChords(const std::vector<Chord>& prog, int beatsPerChord = 4, int octave = 4, bool voiceLead = true);
std::vector<GNote> genBass(const std::vector<Chord>& prog, const EuRole& r, int bars, uint32_t seed = 1);
std::vector<int> chordTones(const Chord& c);  // semitones from the root
std::string chordName(const Chord& c);

std::vector<GNote> transform(const std::vector<GNote>& n, const std::string& what, double amount, const MusicKey& key, uint32_t seed = 1);
extern const char* kTransforms[];  // the names transform() knows, null-terminated

// Match: the key of some notes, and the best chord per bar (4 beats)
MusicKey matchKey(const std::vector<GNote>& n);
std::vector<Chord> matchChords(const std::vector<GNote>& n, int bars);

}  // namespace fn::ai
