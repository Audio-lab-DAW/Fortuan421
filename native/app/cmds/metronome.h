// Fortuan Native: the metronome (Ilja, 24 Dec 2026: a simple menu on its button that opens into every advanced setting,
// "just like Cubase has", with the best of the other programs). What was looked at: Cubase (click while playing, while
// recording, in the count-in; a click pattern with accent levels for each time signature; pitch and level of each kind of
// click; a choice of sounds), Logic (only in the count-in; bar, group, beat and division; tone), Ableton Live (count-in
// length, sound, rhythm), Studio One and Reaper (a level for the accent, the beat and the clicks between), practice
// metronomes (bars that stay silent, to test one's own time).
//
// This file is the part without a window: the settings as one struct, the sounds, the clicks of a song and of a count-in
// as the engine's 'click' and 'cin' lines (native/engine/mix/pw_click.h, np_cin.h), and tap tempo. The menu is
// arrange/metro_pop.cpp; the settings' rows are in frame/settings_more.cpp; more_commands.cpp joins them.
#pragma once
#include <string>
#include <vector>

#include "song/tempo.h"

namespace fn {
namespace frame { class Prefs; }
namespace cmds {

// Every setting of the click. The ids of the settings are "midi." + the names in the comments.
struct Metro {
  std::string sound = "click";  // clickSound: click, wood, beep, sticks, bell
  double volume = 70;           // clickVolume, 0 to 100
  double accent = 100;          // clickAccent: how loud a bar's first beat is, 0 to 100
  double beat = 80;             // clickBeat: the other beats
  double between = 50;          // clickBetween: the clicks between the beats
  double pitch = 0;             // clickPitch: semitones, -12 to 12
  std::string rhythm = "beat";  // clickRhythm: beat (none between), 8, 8t, 16
  std::string pattern;          // clickPattern: "4/4=2111,7/8=2101011", a level for each beat of a bar of that kind
  int every = 4, mute = 0;      // clickEvery, clickMute: after every `every` bars, `mute` bars stay silent (0 = never)

  // the level of each beat of a bar of n beats of 4/d: '2' accent, '1' beat, '3' soft, '0' silent. The pattern set for
  // that kind of bar, else the usual one
  std::string levels(int n, int d) const;
  // the usual one: the accent on the first beat; in 6/8, 9/8 and 12/8 a beat on every third and soft ones between
  static std::string usual(int n, int d);
  // `pattern` with these levels for bars of n/d (the usual levels take the entry out again)
  std::string withLevels(int n, int d, const std::string& lv) const;
  double perQuarter() const;    // clicks in a quarter note for the ones between the beats: 0 = none, 2, 3 or 4
  bool silent(int bar) const { return mute > 0 && every > 0 && bar % (every + mute) >= every; }
  double gain() const;          // the engine's "gain" for `volume`
  // the click of one level (2 accent, 1 beat, 3 soft, 4 between), mono, at `rate`
  std::vector<float> click(int level, double rate = 48000) const;
};

Metro metroFrom(const frame::Prefs& p);

// one sound of `kind` at `hz`, its peak at `amp` (mono, at `rate`). "click" is the click the app always had.
std::vector<float> metroSound(const std::string& kind, double hz, double amp, double rate = 48000);

// the engine's 'click' line: every click from beat 0 to endBeat (whole bars). Without `m` the usual metronome.
std::string clickLine(double endBeat, double gain, const song::TempoMap* tempo = nullptr, const song::SigMap* sigs = nullptr, const Metro* m = nullptr);

// A count-in of `bars` bars of n/d at bpm: how long it is, and the engine's 'cin' line for its clicks ("" with
// clicks off: a silent count-in)
struct CountIn { double ms = 0; std::string line; };
CountIn countInLine(const Metro& m, int bars, int n, int d, double bpm, bool clicks);

// Tap tempo: the tempo of the last taps (up to eight, so one late tap moves it little). A pause of three seconds, or
// a tap far off the others, starts anew.
struct TapTempo {
  std::vector<double> at;
  // a tap at time t (seconds): the tempo so far, 0 after the first tap
  double tap(double t, bool whole);
  int count(double t) const { return !at.empty() && t - at.back() <= kPause ? (int)at.size() : 0; }
  static constexpr double kPause = 3.0;  // 20 BPM is a tap every three seconds
};

std::string b64(const std::vector<float>& x);  // float32, little endian, as the engine reads its sounds

}  // namespace cmds
}  // namespace fn
