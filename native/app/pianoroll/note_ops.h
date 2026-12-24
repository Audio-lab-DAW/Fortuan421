// Fortuan Native (task NUI stage 10): what the piano roll does to notes, without any drawing. Pure functions over
// song::Song::ENote lists so the headless tests check them directly: quantize (the page's PQZ: grid, triplet/dotted/5/7,
// strength, swing, starts/ends/lengths, non-quantize range, looser off-beats, keep feel, strums kept together, Back to
// played timing), velocity and length commands of the notes menu, transpose, nudge, slice, legato, scales.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "song/song.h"

namespace fn::pr {

using Note = song::Song::ENote;

// several clips open at once: an edit where notes work on each other (legato, glue, strums, trimming) sees one clip at a time.
// f gets one clip's notes and which of them are selected; a clip without a selected note, while another has one, stays as it is
void eachPart(std::vector<Note>& ns, std::vector<char>& sel, const std::function<void(std::vector<Note>&, std::vector<char>&)>& f);

// ---- quantize (the Quantize window's settings; kept in Prefs by the piano roll)
struct QOpts {
  int g = 0;          // grid as a note value: 4 = 1/4 ... 64 = 1/64; 0 = follow the piano roll's Snap
  char mod = 's';     // s straight, t triplet, d dotted, '5' quintuplet, '7' septuplet, 'a' straight or triplet, beat by beat
  int str = 100;      // strength %
  int sw = 50;        // swing % (50 straight, 67 triplet shuffle, 75 max)
  bool st = true, en = false, ln = false;  // move starts, ends, round lengths
  int rg = 0;         // non-quantize range %: notes this close (share of half a step) stay
  int ob = 0;         // looser off-beats %
  int kf = 0;         // keep feel %: keeps this share of the average early/late
  bool ch = true;     // keep strums and chords together
  // stage 10b: what starts go to (the page's PQZ 3 "Quantize to"): 0 the grid, 1 a groove of the pool, 2 another track's hits
  int src = 0;
  int gv = 1;           // groove index in pr::grooves()
  std::string tk;       // the track whose hits (src 2)
  double base = 0;      // song beat of clip beat 0 (grooves line up with the song's bars); set by the piano roll
  std::vector<double> hits;  // src 2: the hits in clip beats, sorted; set by the piano roll
  // the Quantize panel's: both grow with the strength, so 0 % is always the played timing
  int push = 0;         // every start this many ms earlier (-) or later (+) than its grid point
  int hum = 0;          // random timing, up to this many ms either way
  int seed = 1;         // which random
  double bpm = 120;     // set by the piano roll (ms to beats)
};
double gridStep(const QOpts& o, double snapStep);   // beats
std::string gridName(const QOpts& o, double snapStep);
int nearestGrid(double snapStep);  // the note value (4..64) next to a step in beats
// The quantized copy of `ns` (only indexes in `which`, all when empty). strums = how many strums were kept together.
std::vector<Note> quantize(const std::vector<Note>& ns, const std::vector<int>& which, const QOpts& o, double snapStep, int* strums = nullptr);
// the grid points quantize() would use between two clip beats (the picture of the Quantize panel): for a groove its shifted
// 16ths, for a track its hits, for 'a' the grid each beat of `ns` takes
std::vector<double> gridPoints(const std::vector<Note>& ns, const std::vector<int>& which, const QOpts& o, double snapStep, double from, double to);
// ---- the Quantize panel: timing from where the notes were played, and what happens to their lengths, in one go
struct QLen {
  enum Mode { Keep, Ends, Steps, Legato, One };  // as they are; ends on the grid; whole grid steps; up to the next note; one step
  int mode = Keep;
  int pull = 100;        // how far the length goes there, %
  int scale = 100;       // then this much of it, %
  int gap = 0;           // Legato: ms left free before the next note; below 0 = they overlap
  bool glue = false;     // first: touching notes of one pitch become one
  bool chop = false;     // last: cut into grid steps
  bool trim = false;     // a note ends where the next one of its pitch begins
  int loud = 0;          // random loudness %
  int accents = 0;       // the groove's accents % (src 1)
  bool changes() const { return mode != Keep || scale != 100 || glue || chop || trim || loud || accents; }
};
// `timing` = the starts are worked out again from the played ones with o (false: they stay as they are). `sel` marks the
// chosen notes (none = all) and is kept beside the result, which may hold more notes (chop) or fewer (glue).
std::vector<Note> quantizePanel(const std::vector<Note>& base, std::vector<char>& sel, const QOpts& o, const QLen& l, bool timing, double snapStep, int* strums = nullptr);
std::vector<Note> played(const std::vector<Note>& ns, const std::vector<int>& which);  // Back to played timing
struct QStat { int off = 0, remembered = 0; double furthestMs = 0, avgMs = 0, scatterMs = 0; };
QStat quantizeStat(const std::vector<Note>& ns, const std::vector<int>& which, const QOpts& o, double snapStep, double bpm);

// ---- the notes menu
enum class Vel { Louder, Softer, Set, Even, FadeIn, FadeOut, Random };
void velocity(std::vector<Note>& ns, const std::vector<int>& which, Vel how, double value = 0.8);
enum class Len { Grid, Half, Double, Legato };
void length(std::vector<Note>& ns, const std::vector<int>& which, Len how, double grid);
void transpose(std::vector<Note>& ns, const std::vector<int>& which, int semis);
void nudge(std::vector<Note>& ns, const std::vector<int>& which, double beats);
// cuts every chosen note that crosses `at` (clip beats) into two; returns how many were cut
int slice(std::vector<Note>& ns, const std::vector<int>& which, double at);
void erase(std::vector<Note>& ns, std::vector<int> which);
// the Slice tool's cuts (each note at its own beat) and which pieces are selected afterwards; `sel` runs parallel to ns
struct Cut { int i; double at; };
enum class CutSel { Keep, Right, Both };
int cutNotes(std::vector<Note>& ns, std::vector<char>& sel, const std::vector<Cut>& cuts, CutSel how);
// Nudge: by a fixed step, to the next / previous grid line (the group moves by its first note), or longer / shorter
enum class Nudge { Move, Line, Length };
void nudgeBy(std::vector<Note>& ns, const std::vector<int>& which, Nudge how, int dir, double step, double grid);
// the Timing, Length and Shape menus (the page's prTool); works on the selected notes, all when none
enum class Fx { Half50, Ends, Humanize, HumanizeMore, Legato, Chop, Glue, Half, Double, Strum, Flip, Reverse, OctaveUp, OctaveDown };
void noteFx(std::vector<Note>& ns, std::vector<char>& sel, Fx how, double grid);
// chords the Draw and Paint tools stamp (the page's CHORDS): none, major, minor, 7th, maj7, min7, sus4, power.
// With `lock` and a seven-note scale the chord is stacked from the key's own notes.
const std::vector<const char*>& stampNames();
int lockPitch(int pitch, int root, unsigned mask);  // Scale lock while drawing and moving: the nearest key note, up on a tie
std::vector<int> stampPitches(int pitch, int chord, bool lock, int root, unsigned mask);

// ---- scales
struct Scale {
  const char* name;
  unsigned mask;  // bit i = semitone i above the root
};
const std::vector<Scale>& scales();
bool inScale(int pitch, int root, unsigned mask);
int snapToScale(int pitch, int root, unsigned mask);  // nearest pitch in the scale (down on a tie)
std::vector<int> chordOf(int pitch, int root, unsigned mask, int size);  // stacked thirds of the scale (size 3 or 4)
std::string noteName(int pitch);

// ---- the chord lane and Chord Match
using LaneChord = song::Song::LaneChord;
struct ChordQ { const char* id; const char* suffix; std::vector<int> iv; };
const std::vector<ChordQ>& chordQualities();       // the page's FTC.Q (maj min dim aug sus2 sus4 maj7 min7 dom7), then the other kinds of Chord Match
const ChordQ& chordQ(const std::string& id);        // maj when unknown
std::string chordName(int root, const std::string& q);  // "Am7"
std::vector<int> chordPitches(int root, const std::string& q, int low);  // voiced upwards from the first root >= low
// Chords heard in a clip: one per `every` song beats (merged when the same follows), songOff = song beat of clip beat 0.
std::vector<LaneChord> detectChords(const std::vector<Note>& ns, double songOff, double from, double to, double every = 4);
const LaneChord* chordAt(const std::vector<LaneChord>& lane, double songBeat);
// moves each chosen note to the nearest tone of the lane chord under its start; returns how many moved
int fitToChords(std::vector<Note>& ns, const std::vector<int>& which, const std::vector<LaneChord>& lane, double songOff);
// Chord Match (the page's cmb): named chord sets, chords given as semitones above the set's key + quality
struct ChordSet { const char* name; std::vector<std::pair<int, const char*>> ch; };
const std::vector<ChordSet>& chordSets();
// the easy melody notes over a chord (the page's cmbEasy 'Melody' fit): chord tones plus key notes a whole step above
// one, never a tritone from the root; returned as pitch classes, ascending from the chord's root
std::vector<int> easyNotes(int root, const std::string& q, int keyRoot, unsigned keyMask);  // "C4" (middle C = 60 = C3 in the page's naming: C-2..G8)

}  // namespace fn::pr
