// Fortuan Native (task NGP, worker midiwin): Chord Match, the web's cmb* block (tools/edits/cmb_block.js, docs/chord-sets.md)
// as plain C++. Chords on the top pad rows, the notes that match the chord under them, each half on its own track.
// Everything here is data and rules: no window, no engine. The window (midiwin/windows.cpp) and the Push (controllers stage,
// through PadSink) both read the same ChordMatch object.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "include/core/SkColor.h"

namespace fn::midiwin {

// ---- chord types (the page's CMB_Q): id, shown suffix, name, semitones above the root
struct ChordType {
  const char* id;
  const char* shown;
  const char* name;
  std::vector<int> iv;
};
const std::vector<ChordType>& chordTypes();
const ChordType& chordType(const std::string& id);  // unknown = major

// ---- scales a set can be in (CMB_SC): steps, and semitones up to the major key with the same notes (flat or sharp names)
struct ScaleDef {
  std::vector<int> steps;
  int toMajor = 0;
};
const ScaleDef* scaleDef(const std::string& name);  // nullptr = unknown
std::vector<std::string> scaleNames();

struct ScaleKey {
  int r = 0;              // key note 0..11
  std::string sn = "major";
};
bool keyIsMinor(const ScaleKey& k);

struct Chord {
  int r = 0;              // root 0..11
  std::string q = "maj";  // chord type id
  int o = 4;              // octave of the root (C4 = MIDI 60)
  int inv = -1;           // -1 = automatic (voice leading), else a fixed inversion
  bool operator==(const Chord& b) const { return r == b.r && q == b.q && o == b.o && inv == b.inv; }
};
Chord makeChord(int r, const std::string& q, int o = 4);

// ---- a chord set (a preset): 32 chord pads (4 rows of 8), each with a job letter (h f s d c x) for its colour
struct SetCfg {
  int rows = 2;                  // chord rows on top (1..4); the rest are note pads
  std::string vo = "close";      // voicing: close, drop2, open, bass
  int cs = 0;                    // chord strum, ms
  std::string fit = "chord";     // note pads: chord (Melody), tones (Chord notes), scale, safe, strum
  int mo = 0;                    // note pads' octave shift
  int ms = 40;                   // note strum ms
  std::string sd = "up";         // strum direction
  int kr = 0;                    // the set's own key note
  std::string ks;                // and scale ("" = from the first chord)
};
constexpr int kChordPads = 32;
// a pad's own look, kept in the set (the page's s.pc): colour (0 = automatic), effect (index into padEffects), brightness
struct PadStyle {
  SkColor color = 0;
  int fx = 0;            // 0 none, 1 rainbow, 2..4 breathe slow / medium / fast, 5..7 flash slow / medium / fast
  int bright = 0;        // 0 full, 1 medium, 2 low
  bool plain() const { return !color && !fx && !bright; }
};
const std::vector<std::string>& padEffects();                      // the names, in the order of PadStyle::fx
const std::vector<std::pair<SkColor, std::string>>& padColours();  // the eleven named colours
struct ChordSet {
  std::string name;
  bool builtin = false;
  int group = -1;                         // library group (0..9), -1 = your own
  std::array<bool, kChordPads> has{};     // pad i holds a chord
  std::array<Chord, kChordPads> ch{};
  std::array<char, kChordPads> job{};     // 'h' 'f' 's' 'd' 'c' 'x' or 0
  SetCfg cfg;
  bool pin = false;
  std::map<int, PadStyle> pads;           // pad 0..63 (y * 8 + x, y from the bottom) -> its own look
};

// ---- the library: 80 built-in sets in 10 groups (the first 48 are the chord sets of docs/chord-sets.md, 6 families of 8)
struct LibGroup {
  const char* name;
  const char* color;
  const char* kind;  // the picker's heading: Styles, Moods, Progressions, Keys & modes, Easy start
};
int libCount();
int libGroupCount();
const LibGroup& libGroup(int g);
const ChordSet& libSet(int k);           // parsed once, on first use
ChordSet defaultSet();                   // "Pop in C" (the page's cmbDef): the first set of a fresh install
bool parseChordToken(const std::string& tok, Chord* c, char* job);  // "Ebmaj9@3^1.h"

// ---- rules
ScaleKey keyOf(const ChordSet& s);                         // the set's own key, else its first chord, else C major
void fillRows(ChordSet& s, int rows);                 // empty pads of the rows in use get chords of the key
char jobInKey(const Chord& c, const ScaleKey& K);      // what a chord does in the key
SkColor jobColor(char job);                           // h blue, f cyan, s green, d orange, c violet, x pink
SkColor chordColor(const ChordSet& s, int i);         // the pad's job colour (or its job in the key)
bool flatNames(const SetCfg& cfg);
std::string noteName(int pc, bool flats);
std::string chordName(const Chord& c, const SetCfg& cfg);
std::string keyText(const SetCfg& cfg);

// Next-chord hints (task CMH): the root pitch classes that most often follow chord c in key K, likeliest first (at most 3);
// same = a sus chord: the plain chord on its own root comes first.
struct NextSteps {
  bool same = false;
  std::vector<int> pcs;
};
NextSteps nextSteps(const Chord& c, const ScaleKey& K);
// pad index -> rank (0 = likeliest) of the chord pads to play next, among the rows in use
std::map<int, int> hints(const ChordSet& s, int cur, int rows);

// Melody fit (task CMX, cmbEasy): the notes a melody can use over chord c, as semitones above its root, sorted, 0 first
std::vector<int> easyNotes(const Chord& c, const ScaleKey& K);

// a note pad (x 0..7, y counted from the bottom row): its note, or m = -1 (dark, silent)
struct PadNote {
  int m = -1;
  bool root = false, ct = false;
  int deg = -1;               // which chord note it is (-1 = a note in between)
  std::vector<int> ns;        // Strum: the notes it plays
};
struct PadKey { int r = 0; std::vector<int> steps; };  // a key by its note and steps (the Push's own)
// push: the key of the Scale fits when the set has none of its own (null = C major)
PadNote melodyPad(const ChordSet& s, const Chord& harm, int x, int y, int pushOct = 2, const PadKey* push = nullptr);

// the chord two or more notes make (the page's cmbDetect), with its octave and inversion; false = no chord
bool detectChord(const std::vector<int>& notes, Chord* out);
// the notes held together last, from any keyboard: the chord "Use what I just played" takes (the page's cmbSeen)
class PlayedChord {
 public:
  void on(int p) { fDown.insert(p); if (fDown.size() >= 2) last.assign(fDown.begin(), fDown.end()); }
  void off(int p) { fDown.erase(p); }
  std::vector<int> last;  // rising

 private:
  std::set<int> fDown;
};

// the notes a chord pad plays (voicing + voice leading from the chord before)
std::vector<int> chordNotes(const Chord& c, const std::string& voicing, const std::vector<int>& last);

// ---- chord lane of the song (the page's S.chords: {b start beat, l beats, r root, q type})
struct LaneChord {
  double b = 0, l = 4;
  int r = 0;
  std::string q = "maj";
};
const LaneChord* chordAt(const std::vector<LaneChord>& lane, double beat);

// ---- what the pads show and play. The Push (controllers stage) implements this; so does the window's test sink.
struct PadLook {
  SkColor color = 0;   // the base colour (0 = dark)
  int shade = 0;       // 0 full, 1 one step down (chords), 2 two steps down (notes)
  bool chord = false;  // a chord pad (else a note pad)
  bool held = false;
  int hint = -1;       // next-chord hint rank (0 likeliest), -1 none
  int level = 0;       // note pads: 0 the chord's root, 1 its other notes, 2 the notes in between
  std::string text;    // chord name or note name
  int fx = 0;          // the pad's own effect (PadStyle::fx); none while it is played or was played last
  bool own = false;    // three zones: it has a look of its own
  int tool = -1;       // three zones: one of the eight pads that change the chord (ZoneTool)
  bool on = false;     // and it is on
};
// ---- three zones (Ilja's pick of 25 Dec 2026, CM4; chord_zones.cpp): the two top rows are chords, the row under them changes the
// chord you hold, and the five rows below are the melody. A column always is the same step from the chord's root: the first, third,
// fifth and last column fit the chord, the ones between are steps, and a step that would rub plays the chord note under it.
enum class ZoneTool : int { Bass, Seventh, Ninth, Sus, InvDown, InvUp, Strum, Hold };
struct ZoneState {
  int spice = 0;                       // 0 plain, 1 with the seventh, 2 and the ninth, 3 and the eleventh or thirteenth
  int width = 0;                       // 0 close, 1 second note down, 2 open, 3 wide
  int strumMs = 0, lastMs = 40;        // between two notes of the chord
  int bass = 0;                        // 0 none, 1 the root in the bass, 2 an octave lower
  int inv = 0;                         // 0 = the one closest to the chord before
  int oct = 0;                         // the melody, -2 .. 2
  bool sus = false, hold = false;
};
class PadSink {
 public:
  virtual ~PadSink() = default;
  virtual void pads(const std::array<PadLook, 64>& p) = 0;   // index = y * 8 + x, y from the bottom (Push note 36 + index)
  // half 0 = chords (top track), 1 = notes (bottom track)
  virtual void note(int half, int pitch, float vel, bool on) = 0;
};
SkColor shadeColor(SkColor c, int shade);  // full, 60 %, 32 %

// ---- the live state: the set in use, the chord played last, held pads
class ChordMatch {
 public:
  ChordMatch();
  // sets: your own first, then the 80 built-ins
  std::vector<ChordSet> own;
  int count() const { return (int)own.size() + libCount(); }
  const ChordSet& set(int i) const;
  const ChordSet& current() const { return set(fSel); }
  int selected() const { return fSel; }
  void load(int i);
  ChordSet& editable();                    // copy-on-edit: the first edit of a built-in makes "My <name>"
  int rows() const;
  void setRows(int r);                     // fills the rows in use (task DUO)
  PadStyle padStyle(int pad) const;        // pad 0..63
  void setPadStyle(int pad, const PadStyle& s);  // makes the set your own first; a plain look is removed
  void clearPadStyles();
  bool hintsOn = true;
  std::string topTrack, bottomTrack;       // "" = the selected track
  std::vector<int> recent;                 // set indices, newest first (at most 8)
  bool pinned(int i) const;
  void setPin(int i, bool on);

  // pads (x 0..7, y from the bottom)
  bool isChordPad(int x, int y) const { return y >= 8 - rows(); }
  int toolAt(int x, int y) const { return zones && y == 5 ? x : -1; }
  int chordIndex(int x, int y) const { return (7 - y) * 8 + x; }
  void press(int x, int y, float vel, PadSink* out, double now = 0);
  // strum: the notes of a pad that are still to come. tick() plays those that are due, a release or the next chord drops them
  void tick(double now, PadSink* out);
  double nextDue() const { return fDue.empty() ? -1 : fDue.front().t; }  // -1 = nothing pending
  std::function<PadKey()> pushKey;         // the key set on the Push (Scales), for sets without a key of their own
  void step(int d);                        // every chord and the key d half steps up
  void release(int x, int y, PadSink* out);
  int cur() const { return fCur; }         // the chord played last (-1 none)
  const Chord* harm() const;               // the chord the note pads follow (held, last played, else the first)
  std::array<PadLook, 64> look() const;
  void paint(PadSink& out) const { out.pads(look()); }
  std::map<int, int> hintMap() const;
  // the chord lane: a chord from the song's lane can drive the note pads (follow), without a pad
  void follow(const Chord* c) { fLane = c ? *c : Chord{}; fLaneOn = c != nullptr; }

  // ---- the three zones
  bool zones = false;
  ZoneState zone;
  static const char* toolName(int tool);
  void turnZone(int dial, int d, PadSink* out, double now);  // 0 spice, 1 width, 2 strum, 3 bass
  double zoneValue(int dial) const;                          // 0..1
  std::string zoneText(int dial) const;
  bool latched() const { return zones && zone.hold && fHeld >= 0; }
  // chords that play by themselves, one a bar: tapped while Hold is down
  std::vector<int> prog;
  bool progOn() const { return !prog.empty() && !fToolDown; }
  void playBar(int64_t bar, PadSink* out, double now);       // the bar that runs now
  int progNext() const { return progOn() ? prog[(size_t)(fProgAt + 1) % prog.size()] : -1; }
  void suggest();                                            // four chords that follow each other well, from the last one
  bool holdDown() const { return fToolDown; }
  // the chord as twelve strings (the touch strip)
  std::vector<int> strings() const;
  void pluck(int string, float vel, PadSink* out);
  void letRing(PadSink* out);                                // the finger left
  void silence(PadSink* out);                                // every chord note stops, no progression

 private:
  bool zoneChord(int i, Chord* c) const;                     // the set's chord on pad i, its second row filled from the key
  std::vector<int> zoneNotes(const Chord& c) const;
  PadNote zonePad(int x, int y, const Chord& c, bool* safe = nullptr) const;
  void zonePress(int x, int y, float vel, PadSink* out, double now);
  void sound(int i, float vel, PadSink* out, double now);
  void again(PadSink* out, double now);                      // the chord that sounds, changed
  void zoneLook(std::array<PadLook, 64>& L) const;
  bool fToolDown = false, fToolUsed = false;
  float fVel = .8f;
  int fProgAt = -1;
  int64_t fProgBar = -1;
  mutable ChordSet fZ;
  std::vector<int> fPlucked;
  mutable Chord fHarm;

  int fSel = 0, fCur = -1, fHeld = -1;
  std::vector<int> fLastV;
  struct Due { double t; int key, m; float vel; };
  std::map<int, std::vector<int>> fDown;   // pad index -> notes it sounds (to release them)
  std::vector<Due> fDue;                   // in time order
  void spread(int key, const std::vector<int>& ns, float vel, int ms, PadSink* out, double now);
  void stop(int key, PadSink* out);
  PadNote note(int x, int y, const Chord& c) const;
  Chord fLane;
  bool fLaneOn = false;
  std::set<std::string> fLibPins;  // built-in sets pinned (by name: the built-ins are never saved)
};

// the picker's groups: Yours (Favourites, Recent, My presets), then the library groups under their headings
struct PickGroup {
  std::string heading, name;
  SkColor color = 0;
  std::vector<int> items;  // set indices into ChordMatch::set()
};
std::vector<PickGroup> pickGroups(const ChordMatch& m, const std::string& search = "");

// the presets page on the Push's pads (hold Note; the page's cmbBr*): 0 Favourites (then the recent ones from the next pad
// row), 1 My sets, 2.. the library groups
int padGroupCount();
const char* padGroupName(int g);           // short, for a cell of the display
SkColor padGroupColor(int g);
int padGroupOf(const ChordMatch& m, int set);
std::vector<int> padGroupItems(const ChordMatch& m, int g);  // set indices, -1 = an empty pad
std::vector<int> padOrder(const ChordMatch& m);              // everything at once: pinned, your own, the library

}  // namespace fn::midiwin
