// Fortuan Native (task NUI stage 10): what the piano roll does to notes, without any drawing. Pure functions over
// song::Song::ENote lists so the headless tests check them directly: quantize (the page's PQZ: grid, triplet/dotted/5/7,
// strength, swing, starts/ends/lengths, non-quantize range, looser off-beats, keep feel, strums kept together, Back to
// played timing), velocity and length commands of the notes menu, transpose, nudge, slice, legato, scales.
#pragma once
#include <string>
#include <vector>

#include "song/song.h"

namespace fn::pr {

using Note = song::Song::ENote;

// ---- quantize (the Quantize window's settings; kept in Prefs by the piano roll)
struct QOpts {
  int g = 0;          // grid as a note value: 4 = 1/4 ... 64 = 1/64; 0 = follow the piano roll's Snap
  char mod = 's';     // s straight, t triplet, d dotted, '5' quintuplet, '7' septuplet
  int str = 100;      // strength %
  int sw = 50;        // swing % (50 straight, 67 triplet shuffle, 75 max)
  bool st = true, en = false, ln = false;  // move starts, ends, round lengths
  int rg = 0;         // non-quantize range %: notes this close (share of half a step) stay
  int ob = 0;         // looser off-beats %
  int kf = 0;         // keep feel %: keeps this share of the average early/late
  bool ch = true;     // keep strums and chords together
};
double gridStep(const QOpts& o, double snapStep);   // beats
std::string gridName(const QOpts& o, double snapStep);
// The quantized copy of `ns` (only indexes in `which`, all when empty). strums = how many strums were kept together.
std::vector<Note> quantize(const std::vector<Note>& ns, const std::vector<int>& which, const QOpts& o, double snapStep, int* strums = nullptr);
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

// ---- scales
struct Scale {
  const char* name;
  unsigned mask;  // bit i = semitone i above the root
};
const std::vector<Scale>& scales();
bool inScale(int pitch, int root, unsigned mask);
int snapToScale(int pitch, int root, unsigned mask);  // nearest pitch in the scale (down on a tie)
std::vector<int> chordOf(int pitch, int root, unsigned mask, int size);  // stacked thirds of the scale (size 3 or 4)
std::string noteName(int pitch);  // "C4" (middle C = 60 = C3 in the page's naming: C-2..G8)

}  // namespace fn::pr
