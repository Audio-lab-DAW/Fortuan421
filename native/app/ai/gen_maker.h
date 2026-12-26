// Fortuan Native: what the Generate window makes, without any window (the old app's tasks GNX, GNC and GNM):
//   Euclid  one instrument, or a full kit of five layers: steps, hits, turn, length (5 % of a step to 4 bars), hold, swing,
//           humanize, velocity shapes, chance, rolls; basses follow the chords
//   Melody  bars that repeat like a hook, chord notes on the beats, phrases that end on a home note
//   Chords  progressions by genre, classics, the song's chord lane or the Chord Match set; voicings and rhythms
//   Match   listens to another clip (audio or MIDI): the key bar by bar and a chord per bar, then pads, keys, stabs, a bass
//           or a counter melody that follow them
// Everything is in clip beats of the clip it is made for (Target). The same settings always give the same notes.
#pragma once
#include <array>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "ai/audio.h"
#include "ai/generate.h"
#include "frame/json.h"
#include "pianoroll/note_ops.h"

namespace fn::ai::gen {

using pr::LaneChord;

struct Key {
  int root = 9;
  int scale = 2;           // index in pr::scales() (2 = minor)
  unsigned mask() const;   // chromatic counts as minor
  bool minor() const;      // it has a minor third
  int tonic() const { return minor() ? root : (root + 9) % 12; }  // of its relative minor: the genre tables start there
  bool operator==(const Key&) const = default;
};

struct Target {
  double start = 0, off = 0, len = 16;  // song beat, clip beats
  Key key;                              // the piano roll's
  std::vector<LaneChord> lane;          // the song's chords
  std::vector<LaneChord> set;           // the Chord Match set in use
};

struct Eu {
  int steps = 16, hits = 5, rot = 0;
  double res = .25, len = .6;           // beats per step; note length in steps
  std::string vel = "first";            // first beat ramp rand flat
  int prob = 100, rat = 0;              // %
  bool tie = false;                     // hold until the next hit
  int swing = 50, hum = 0, acc = 35;    // %
  uint32_t seed = 1;
  bool fol = false;                     // the root of the chord that plays
  std::string bmove = "root";           // root oct fifth
  bool on = true;                       // a kit's layer
  int pitch = 36;
  bool hand = false;                    // steps set by hand: `own`, bit by bit; else spread evenly from hits and rot
  uint32_t own = 0;
};
std::vector<bool> pattern(const Eu& e);  // one round of its steps
void setStep(Eu& e, int i, bool on);     // by hand
void setSteps(Eu& e, int n);             // these three keep a hand-made pattern where they can: more steps are empty ones,
void setTurn(Eu& e, int rot);            // a turn moves it,
void setHits(Eu& e, int n);              // another number of hits spreads them evenly again
struct Me {
  uint32_t seed = 1;
  Key key;
  int lo = 60, hi = 79, dens = 55, leap = 3, swing = 50;
  double res = .25, len = .9;
  std::string form = "AABA", role = "lead";  // form "free" = a random walk
  bool fol = true;
  int hum = 0;                          // % loose timing
};
struct Ch {
  std::string prog = "g0";              // g0 g1 (the genre's), c:<id> (a classic), track, set
  double bars = 1;                      // per chord
  std::string ext = "7", voi = "lead", rh = "whole";
  int oct = 60;
  double len = 2;                       // in sixteenths: stabs, strums, arpeggios
  bool song = true;                     // writes the song's chord lane too
  int hum = 0;
};
struct Ma {
  std::string src;                      // clip id
  double bars = 1;
  bool q7 = false, song = true;
  std::string make = "pad";             // pad keys stab bass ctr
  uint32_t seed = 1;
  int dens = -1;                        // % busy; -1 = as this part is usually played
  int hum = 0;
};

enum Tab { Euclid, Melody, Chords, Match, Change };
struct Role { const char *id, *name; Tab tab; };
const std::vector<Role>& roles();
extern const char* const kLayers[5];    // kick snare hats ohat perc
const char* layerName(int i);
struct Classic { const char *id, *name; std::vector<std::pair<int, std::string>> prog; };
const std::vector<Classic>& classics();

struct State {
  Tab tab = Euclid;
  std::string genre = "House", role = "kit", mine;  // mine = the name of the own preset in use
  Eu eu;
  std::array<Eu, 5> kit;
  int layer = 0;
  Me me;
  Ch ch;
  Ma ma;
  bool add = false;                     // keep the clip's notes and add to them
  bool isKit() const { return role == "kit"; }
  bool isBass() const { return role == "sub" || role == "b808" || role == "offb"; }
  Eu& cur() { return isKit() ? kit[(size_t)layer] : eu; }
  const Eu& cur() const { return isKit() ? kit[(size_t)layer] : eu; }
};
State fresh(const Key& k);
void preset(State& s, const Key& k);    // fills the settings from genre and role, and opens the role's tab
void vary(State& s, uint32_t seed);     // another take
// ---- what the window calls the kinds of things it makes. Each has its own part of the State
enum Kind { Drums, Bass, Tune, Harmony, Follow, Edit, kKinds };  // shown: Drums, Bass, Melody, Chords, Follow, Edit
Kind kindOf(const State& s);
void copyKind(State& to, const State& from);  // takes over the kind of `from`: its own part, genre and instrument; the other kinds stay
// Busy (0 calm .. 1) and loose (0 on the grid .. 1): one hand for the settings that belong together. Setting busy leaves the
// drums whose steps were set by hand, and the beat of kick and snare, alone
double busy(const State& s);
void setBusy(State& s, double x);
double loose(const State& s);
void setLoose(State& s, double y);
frame::Json toJson(const State& s);
State fromJson(const frame::Json& j, const State& base);

// ---- Match: what was heard, per song beat
struct Beat { std::array<double, 12> ch{}; double e = 0, v = 0; int n = 0; };
struct Heard {
  std::map<int, Beat> beats;
  double a = 0, b = 0;                  // song beats
  bool audio = false;
  int mid = -1;                         // the middle pitch, -1 = none
};
struct BarKey { int bar = 0; double b = 0; int r = 0; bool minor = true; };
struct Found { std::vector<BarKey> keys; std::vector<LaneChord> chords; double b0 = 0; };
Heard hearNotes(const std::vector<pr::Note>& notes, double start, double off, double len);
// beatAt: seconds of `a` -> song beat
Heard hearAudio(const Audio& a, double start, double len, const std::function<double(double)>& beatAt);
Found find(const Heard& h, double barsPerChord, bool sevenths);
std::string keyText(const Found& f);    // "Bars 1–4: A minor · Bars 5–8: D major"

// ---- making
std::vector<GNote> make(const State& s, const Target& t, const Heard* heard = nullptr);
std::vector<LaneChord> chordsOf(const State& s, const Target& t);                       // the Chords tab's, song beats
std::vector<LaneChord> laneFor(const State& s, const Target& t, const Heard* heard);    // what goes on the song's lane, empty = nothing
// `lane` with [a, b) taken over by `put`
std::vector<LaneChord> laneWith(const std::vector<LaneChord>& lane, double a, double b, const std::vector<LaneChord>& put);

// ---- the Change tab: the chosen notes (all when none) of a clip; returns how many it worked on
struct ChangeKind { const char *id, *name, *tip; };
const std::vector<ChangeKind>& changes();
int change(std::vector<pr::Note>& ns, const std::vector<int>& which, const std::string& id, double off, double len, double snap, int swing, const Key& k, uint32_t seed);

// ---- the length slider: 0..1 is 5 % of a step up to 4 bars, on a log scale so the short end stays fine
double lenFrom(double f, double res);
double lenTo(double len, double res);
std::string lenText(double len, double res);

}  // namespace fn::ai::gen
