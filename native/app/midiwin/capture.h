// Fortuan Native (task NGP, worker midiwin): Capture, the web's retrospective MIDI capture (index.html RETRO / capGroup /
// capBuild, tools/edits/cpx_block.js takes, cpx3_block.js window). Always on: every note played (and every controller
// move) is kept in a ring for a while, per track, even when nothing records. "Capture MIDI now" turns the last phrase (the
// notes that belong together: see Phrase) into a clip, where it was played (when the song ran) or at the playhead,
// optionally quantised.
// Pure logic: no window, no song. Times are seconds of any steady clock; beats are song beats (NaN = the song was stopped).
#pragma once
#include "midiwin/pulse.h"
#include "song/tempo.h"
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace fn::midiwin {

struct PlayedNote {
  uint64_t id = 0;
  std::string track;    // the track the note played on
  int p = 60;           // MIDI note
  float v = 1;          // velocity 0..1
  double t0 = 0, t1 = 0;                       // seconds (press, release)
  double b0 = NAN, b1 = NAN;                   // song beats when the song was running
  bool used = false;                           // already placed in a clip
  double c0 = 0, c1 = 0;                       // the track's play clock (PlayClock) at press and release
  int8_t edge = 0;                             // by hand: 1 = a phrase starts with this note, -1 = it never starts one
};

struct CtlMove {
  std::string track, label;  // "Cutoff", "CC 74"
  int cc = -1;
  double t = 0, value = 0;
  double c = 0;              // the track's play clock
};

// task CPH (Ilja, 21 Dec 2026; the web's cpxClk): a track's play clock. Seconds that run only while a note is held on the
// track or within holdSec of its last note or knob move, so the Capture lane holds still during a pause.
struct PlayClock {
  double vt = 0;     // clock seconds so far
  double lr = NAN;   // steady time of the last read
  double le = -1e9;  // steady time of the last note or knob move
  double at(double now, bool held, double hold) const {
    if (std::isnan(lr)) return vt;
    double end = held ? now : std::min(now, le + hold);
    return end > lr ? vt + (end - lr) : vt;
  }
};

// Notes that belong together (Ilja, 24 Dec 2026): what a grab in the Capture window takes, what Capture now keeps and one
// row of the history. A phrase ends where the playing stops for longer than it had been going (CaptureRing::pause).
struct Phrase {
  std::string track;                   // of its first note
  std::vector<uint64_t> notes;         // note ids, oldest first
  double a = 0, b = 0;                 // seconds: first press, last release
  double c0 = 0, c1 = 0;               // the same on the track's play clock
  int unused = 0;                      // notes not placed in a clip yet
  uint64_t id() const { return notes.empty() ? 0 : notes.front(); }  // its first note: it names the phrase
};

// one row of the history list: a phrase with the knobs moved during it
struct Take {
  double a = 0, b = 0;                 // seconds
  std::vector<uint64_t> notes;         // note ids, oldest first
  std::vector<CtlMove> moves;
  std::vector<std::string> keys;       // the controller labels moved in it
  bool used = false;                   // every note already placed
};

// the captured phrase, ready to become a MIDI clip
struct CapturedNote {
  int p = 60;
  double s = 0, l = 0.25;  // beats from the clip's start
  float v = 1;
};
struct CapturedClip {
  std::vector<uint64_t> from;          // the played notes it came from
  std::vector<CapturedNote> notes;
  double len = 4;                      // beats (whole bars)
  double at = NAN;                     // song beat it belongs at ("where I played it"), NaN = place at the playhead
  bool timed = false;
  std::string track;                   // the track the last note was played on
  // task CPT: played with the song stopped and a beat was found in it: the notes stand on that beat, not on seconds
  bool onBeat = false;
  double played = NAN;                 // the tempo found in the playing, bpm
  double setBpm = NAN;                 // the song takes this tempo with the clip (an empty song only), NaN = it keeps its own
};

struct CaptureSettings {
  double lengthSec = 60;   // the Capture window's timeline width (play-clock seconds) and how long knob moves are kept: 30 s .. 5 min
  bool autoPhrases = true; // phrases are found from the playing itself (CaptureRing::pause); false = split at gapSec
  double gapSec = 10;      // with autoPhrases off: a phrase ends after a silence of (4 / 10 / 30 s)
  double lookBackMin = 5;  // look back at most (1 / 5 / 30 min)
  double quant = 0;        // 0 off, 0.25 1/16, 0.5 1/8, 1 1/4 (beats)
  bool atPlayhead = false; // Place it: false = where I played it (when the song was running), true = at the playhead
  bool findTempo = true;   // task CPT: played with the song stopped, the beat is looked for in the playing itself
};
double clampLength(double sec);  // 30 .. 300

class CaptureRing {
 public:
  CaptureSettings set;
  size_t perTrack = 1000;   // task CPH: the last 1,000 notes of each track are kept, however old
  size_t maxNotes = 64000;  // safety bound over all tracks
  double holdSec = 1.5;     // the play clock keeps running this long after the last note or knob move
  double barSec = 2;        // one bar of the song at its tempo now, seconds (the hub keeps it up to date)

  // input (the MIDI input / keyboard piano / Push note path calls these)
  void noteOn(const std::string& track, int p, float v, double t, double beat = NAN);
  void noteOff(const std::string& track, int p, double t, double beat = NAN);
  void control(const std::string& track, const std::string& label, int cc, double value, double t);
  void prune(double now);           // drops knob moves older than the ring keeps (max of the length and the look-back); notes stay
  void forget() { fNotes.clear(); fMoves.clear(); fOpen.clear(); fClk.clear(); }

  // the track's play clock now (advances it); clockPeek reads without advancing
  double clock(const std::string& track, double now);
  double clockPeek(const std::string& track, double now) const;
  // how far back (play-clock seconds) the lane of a track can scroll: to its oldest kept note, with 90 % of a window shown
  double backLimit(const std::string& track, double now, double win) const;
  // notes of a track whose start (play clock) is inside [a, b]
  std::vector<uint64_t> betweenClock(const std::string& track, double a, double b) const;

  const std::vector<PlayedNote>& notes() const { return fNotes; }
  const std::vector<CtlMove>& moves() const { return fMoves; }
  const PlayedNote* note(uint64_t id) const;
  int held(const std::string& track) const;  // notes down now
  std::vector<PlayedNote> openNotes(double now) const;  // the notes held now (t1 = now), for the window's picture
  double lastActivity(const std::string& track) const;  // seconds, -1 = none

  // the notes of a track ("" = every track as one stream) in phrases, oldest first
  std::vector<Phrase> phrases(const std::string& track) const;
  // the silence that ends a phrase, seconds. Automatic: four times the usual distance between the notes so far (`spacing`,
  // 0 = not known yet), and at least a bar and a quarter of the song; never under 1.5 s or over 8 s.
  double pause(double spacing) const;
  // by hand: a phrase starts with the first note of the track at or after this play-clock moment (false = it does already)
  bool cutAt(const std::string& track, double clock);
  bool joinBefore(uint64_t first);           // the phrase that starts with this note belongs to the one before it
  void forgetNotes(const std::vector<uint64_t>& ids);
  // the most recent phrase of a track ("" = any) with notes not placed yet: those notes, at most lookBack minutes old
  std::vector<uint64_t> phrase(const std::string& track, double now) const;
  // the history list: the phrases with the knobs moved during them, newest first
  std::vector<Take> takes(const std::string& track) const;
  // notes of a track whose start is inside [a, b] seconds (the window's drag selection)
  std::vector<uint64_t> between(const std::string& track, double a, double b) const;
  // notes -> clip (the web's capBuild): timed when every note has beats and Place it = where I played it
  // pulse (task CPT): the beat found in these notes (CaptureRing::pulse); with one, notes without song beats stand on it
  CapturedClip build(const std::vector<uint64_t>& ids, double bpm, const song::SigMap* sigs = nullptr, const Pulse* pulse = nullptr) const;
  // task CPT: were these notes played with the song stopped (any of them without a song beat)?
  bool playedFree(const std::vector<uint64_t>& ids) const;
  // the beat in them (findPulse over their presses, oldest first: Pulse::at is in that order, as build() takes the notes)
  Pulse pulse(const std::vector<uint64_t>& ids, const PulseRange& r = {}) const;
  void markUsed(const std::vector<uint64_t>& ids);
  // tracks that have notes or moves in the ring, most recent first
  std::vector<std::string> tracks() const;

 private:
  PlayedNote* find(uint64_t id);
  std::vector<PlayedNote> fNotes;
  std::vector<CtlMove> fMoves;
  struct Open { double t0, b0; float v; double c0; };
  std::map<std::string, PlayClock> fClk;
  std::map<std::pair<std::string, int>, Open> fOpen;
  uint64_t fNext = 1;
};

// quantise one value to a grid (0 = keep)
inline double quantise(double b, double q) { return q > 0 ? std::round(b / q) * q : b; }

}  // namespace fn::midiwin
