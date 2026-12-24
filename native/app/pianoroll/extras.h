// Fortuan Native (task NUI stage 10b): the rest of the page's MIDI tools, as pure functions over song values so the
// headless test checks them on their own:
//   step sequencer clips (the page's FT-F9 c.steps: rows x steps with level, accent, slide, chance, ratchet; the pattern
//   writes the clip's notes, so playback, export and the engine only ever see ordinary notes),
//   the groove pool for Quantize "to a groove" (the page's GROOVES: per 1/16 a timing shift in 16ths and a velocity),
//   follow tracks (the page's CLN t.chf: a track whose clip is written from the chord lane: chords, bass or arpeggio),
//   takes (the page's t.tk, tasks LT H22 / FT-F7a / FT-F7b: what was recorded over one place, the comp made of ordinary clips).
#pragma once
#include <string>
#include <vector>

#include "pianoroll/note_ops.h"

namespace fn::pr {

// ---- step sequencer clips
struct Step { double lv = 0.75, ch = 1; bool ac = false, sl = false; int rt = 1; };
struct StepRow { int p = 60; std::string nm; };
struct Steps {
  int n = 16;                 // 16, 32 or 64 steps
  double res = 0.25;          // beats a step: 1/8 0.5, 1/16 0.25, 1/32 0.125
  std::string mode = "key";   // "key" (8 notes of the key) or "drums" (16 pads from 36)
  int oct = 3;
  double gate = 0.85;
  std::vector<StepRow> rows;  // top row first (highest pitch first in key mode)
  std::vector<std::vector<int>> on;  // [row][step]: index into cells + 1, 0 = empty
  std::vector<Step> cells;
  const Step* at(int r, int i) const { return r >= 0 && r < (int)on.size() && i >= 0 && i < (int)on[r].size() && on[r][i] ? &cells[on[r][i] - 1] : nullptr; }
  void set(int r, int i, const Step* s);  // null clears
  void fit();                             // rows x n (a longer pattern repeats what is there)
};
Steps newSteps(bool drums, int root, unsigned mask);
Steps stepsFrom(const fm::Value& v);       // c.steps as read
fm::Value stepsValue(const Steps& s);      // c.steps as written (the page's shape: g[row][step] = {lv,ac,sl,ch,rt} | null)
// the notes the pattern writes over `cover` beats (at least one pass), the page's ftSqGen
std::vector<Note> stepsNotes(const Steps& s, double cover);
// the notes of a normal clip as a pattern (one pass from 0, rows = the pitches used, highest first)
Steps stepsFromNotes(const std::vector<Note>& ns, int n, double res);

// ---- the groove pool
struct Groove { const char* name; const char* kind; double t[16]; double v[16]; };
const std::vector<Groove>& grooves();
// where a start (clip beats) goes for Quantize to a groove: base = song beat of clip beat 0
double grooveTarget(const Groove& g, double x, double base);
// Quantize to the hits of another track: hits in clip beats, sorted; falls back to the grid beyond half a step
double hitTarget(const std::vector<double>& hits, double x, double step, double sw);

// ---- follow tracks (t.chf)
struct Follow {
  std::string m = "chords";  // chords, bass, arp, fit (the track's own notes move onto the chords)
  int o = 3;
  double r = 0;              // the quick menu's rhythm: 0 = held, else beats a hit
  std::string cid;
  bool p = false;            // paused: its clip was edited by hand
  // the Follow window (the page's clnCfg): its patterns; `rh` empty = the quick menu's plain rhythm above
  std::string rh, b = "hold", ad = "up", fs = "key";
  int st = 0, ao = 1;
  double ar = 0.25;
  bool vl = true;
};
int followC(const Follow& f, int octave);  // the C an octave of these patterns starts at (its note)
struct Choice { const char* id; const char* name; };
const std::vector<Choice>& followRhythms();   // chords
const std::vector<Choice>& followPatterns();  // bass
// the Follow window's modes keep the notes a clip had; `first` = the lane's first chord (Move with the root)
int fitNote(int pitch, double songBeat, double len, const std::string& how, const std::vector<LaneChord>& lane, int keyRoot, unsigned keyMask);
Follow followFrom(const fm::Value& chf);
fm::Value followValue(const Follow& f);
std::vector<Note> followNotes(const std::vector<LaneChord>& lane, const Follow& f, double from);  // clip beats from `from`
std::string notesHash(const std::vector<Note>& ns);

// ---- takes (t.tk; the song edits are in arrange/takes.h)
// One take holds clip copies (`cl`, starts in beats from the set's start `a`), so audio and notes, loop passes and
// recordings made over older clips are the same thing. The page wrote three shapes (audio of one buffer, notes, clips):
// all are read, the clips one is written.
struct TakePass { int k = 0; double x0 = 0, x1 = 0; std::vector<fm::Value> cl; };
struct TakeSeg { double x0 = 0, x1 = 0; int k = 0; };
struct Takes {
  std::string id, name;
  double a = 0, L = 4;
  std::vector<TakePass> P;    // oldest first; k = the take's id, also in its lane's key "tk:<k>"
  std::vector<TakeSeg> comp;  // what plays: beats from a, sorted, no overlaps
  bool ok() const { return !P.empty() && L > 0; }
  const TakePass* pass(int k) const { for (auto& p : P) if (p.k == k) return &p; return nullptr; }
  int number(int k) const { for (size_t i = 0; i < P.size(); ++i) if (P[i].k == k) return (int)i + 1; return 0; }
};
Takes takesFrom(const fm::Value& tk);
fm::Value takesValue(const Takes& t);
// one recording of `tot` beats that ran round a loop of L beats, `o` = its beat at the loop's second start: the passes
// (x0..x1 only; a pass shorter than a beat or a quarter of the loop is left out)
std::vector<TakePass> loopPasses(double tot, double L, double o);
bool takesUse(Takes& t, int k, double x0, double x1);  // the comp plays pass k over x0..x1 (loop beats); false = nothing changed

}  // namespace fn::pr
