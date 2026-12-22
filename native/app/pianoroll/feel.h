// Fortuan Native (task NTE): what the old app's Feel, Chance, Slide and controller lanes do to notes, as pure functions over
// song values so the headless test checks them directly: the groove pool (built-in and the song's own S.grooves), Humanize,
// the chords of the key, a note's chance / ratchet / condition (n.ch, n.rt, n.cd), slide and pressure shapes (n.nex), and
// controller points (clip.cc[k] = [{b, v}], v 0..1). 421Thalamus and the old app read the same keys.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "pianoroll/note_ops.h"

namespace fn::pr {

// the old app's seedRng: the same seed gives the same feel
class SeedRng {
 public:
  explicit SeedRng(const std::string& seed);
  double operator()();  // 0..1

 private:
  uint32_t a, b, c, d;
};

struct PoolGroove { std::string name, kind; std::array<double, 16> t{}, v{}; };  // per 1/16: shift in 16ths, velocity factor
std::vector<PoolGroove> groovePool(const fm::Value& mine);     // the built-in grooves, then the song's own (S.grooves)
PoolGroove grooveOf(const std::vector<Note>& ns, double base, const std::string& name);  // a clip's timing and accents
fm::Value grooveValue(const PoolGroove& g);
// base = song beat of clip beat 0; amounts: timing %, accents %, random ms. An empty `which` = every note.
void applyGroove(std::vector<Note>& ns, const std::vector<int>& which, const PoolGroove& g, int index, double base, double timing, double accents, double randomMs, double bpm);
struct Human { double t = 12, v = 15, l = 8, b = 0; bool tight = true; int seed = 1; };  // ms, %, %, push / drag ms
void humanize(std::vector<Note>& ns, const std::vector<int>& which, const Human& h, double base, double bpm);

// the seven chords of a seven-note key; empty for other scales
struct KeyChord { std::string roman, name; char role; int root; };  // role T, S, D; root = semitones above the key's root
std::vector<KeyChord> keyChords(int root, unsigned mask);
std::vector<int> keyChordPitches(int root, unsigned mask, int degree, int kind, int inversion, int octave);  // kind: triad, 7th, sus2, sus4, add9

// ---- chance, ratchet, condition
struct Cond { const char *id, *label; };
const std::vector<Cond>& conditions();
double chanceOf(const Note& n);
int ratchetOf(const Note& n);
std::string condOf(const Note& n);
void setChance(Note& n, double c);
void setRatchet(Note& n, int r);
void setCond(Note& n, const std::string& id);

// ---- slide and pressure shapes
struct Shape { const char *id, *label; };
const std::vector<Shape>& slideShapes();
const std::vector<Shape>& pressShapes();
void setSlideShape(Note& n, const std::string& id, double semis);
void setPressShape(Note& n, const std::string& id, double depth);
std::string slideShapeOf(const Note& n, double* semis);
std::string pressShapeOf(const Note& n, double* depth);

// ---- controller lanes: "vel", "pb" or a CC number
using CcPts = std::vector<std::pair<double, double>>;  // beat, value
std::string ccName(const std::string& k);
uint32_t ccColor(const std::string& k);
double ccRest(const std::string& k);                   // where the controller sits without points
const std::vector<std::string>& ccCommon();
// draws from `from` (null = the first point) to (beat, v) on a 1/32 beat raster, or erases that stretch
std::pair<double, double> ccDraw(CcPts& p, double beat, double v, bool erase, const std::pair<double, double>* from);

}  // namespace fn::pr
