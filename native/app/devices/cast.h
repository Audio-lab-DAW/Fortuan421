// Fortuan Native: casts for Ballistic (song key "casts"). A cast is a recorded sound as a wavetable that keeps how it moves:
// single cycles at their own places in the sound, a pitch curve, a level curve and the attack as samples. Two casts blend
// part by part into a new one. docs/native-ui/devices.md, "Casts".
// Older published methods only: cycles cut in step with the pitch, YIN pitch tracking, an attack sample in front of a
// synthesized body, harmonics interpolated between two sounds.
// Every edit gives a cast a new number, so nothing that keeps one by its number (the engine, the pictures) holds an old one.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "devices/inst_sound.h"
#include "devices/wave_table.h"
#include "value.h"

namespace fn::dev::cast {

inline constexpr const char* kShownName = "Cast";  // the word people see; ids in songs stay "cast" whatever it is

constexpr int kMostCycles = 64, kMostPoints = 64;
constexpr double kLongest = 12;  // seconds; longer sounds are cut there

struct Point { double at = 0, v = 0; };  // place in the sound (0 to 1), value
using Curve = std::vector<Point>;

struct Cast {
  long long number = 0;              // under 0: it comes with the app
  std::string name;
  int root = 60;                     // MIDI note
  double cents = 0;                  // how far the recording was from it
  double len = 1;                    // seconds
  std::vector<double> pos;           // where each cycle stands, ascending
  std::vector<wave::Frame> cycles;   // each one's wave peaks at 1
  Curve pitch;                       // semitones away from the root
  Curve level;                       // decibels, 0 = the loudest cycle
  std::vector<float> attack;         // 1 = the peak of the loudest cycle; faded out at its end; may be empty
  double attackRate = 44100;
  double attackEnd = 0, attackFade = 0;  // seconds: where the body takes over, and how long that takes
  std::string audio;                 // the song's audio it was made from, "" = not known
  fm::Value set, mix;                // the settings it was made with; a blend's sources (Mix::write)
};

enum class Pick { Adaptive, Even, Loudest };
struct Settings {
  int root = -1;                     // -1: found by listening
  int maxCycles = 32;
  Pick pick = Pick::Adaptive;
  bool attack = true;
  double attackMatch = .90;          // the attack ends when three cycles in a row are this much like their neighbour
  fm::Value write() const;
  static Settings read(const fm::Value& v);
};
struct Listened {
  Cast cast;
  std::string error;                 // for the user; "" = it worked
  bool cut = false;                  // the sound was longer than kLongest
  int heard = 0;                     // cycles in the body, before the pick
  bool loops = false;                // it does not die away: a loop back and forth fits
  double loopStart = .45, loopSize = .3;
  bool ok() const { return error.empty(); }
};
Listened analyse(const std::vector<float>& mono, double sampleRate, const Settings& s = {});

enum class From { Mix, A, B, None };  // None: no attack, a flat curve (attack, pitch and level only)
struct Mix {
  double m = .5;                     // 0 = A, 1 = B
  From attack = From::Mix, tone = From::Mix, timing = From::Mix, pitch = From::Mix, level = From::Mix;
  Curve time;                        // place -> mix, instead of m for every part that is mixed; empty: m all along
  bool deep = false;                 // overtones mixed in decibels: what only one sound has goes away sooner
  fm::Value write(long long a, long long b) const;
  static Mix read(const fm::Value& v, long long* a = nullptr, long long* b = nullptr);
};
Cast blend(const Cast& a, const Cast& b, const Mix& how);

// --- cycles: `which` are their indices, in any order; every tool leaves the wave's peak at 1 and the places ascending
void normalise(Cast& c, const std::vector<int>& which);
void lineUp(Cast& c, const std::vector<int>& which);            // the fundamental starts at zero
void oddOnly(Cast& c, const std::vector<int>& which);           // the last three leave a cycle that would fall silent
void evenOnly(Cast& c, const std::vector<int>& which);
void noFundamental(Cast& c, const std::vector<int>& which);
void halve(Cast& c, const std::vector<int>& which);             // every second one goes; one stays at least
void spreadEvenly(Cast& c, const std::vector<int>& which);      // between the first and the last of them
void reverse(Cast& c, const std::vector<int>& which);
void shuffle(Cast& c, const std::vector<int>& which, unsigned seed);

// --- reading one at a place in the sound (0 to 1)
double at(const Curve& c, double place, double none = 0);
wave::Frame cycleAt(const Cast& c, double place);
wave::Cycle waveOf(const Cast& c, double place, int points);

// --- the song
Cast read(const fm::Value& record);
fm::Value write(const Cast& c);
std::vector<Cast> readAll(const fm::Value& casts);
fm::Value find(const fm::Value& casts, long long number);       // the song's record or the app's own; null: there is none
bool shape(const fm::Value& casts, long long number, sound::CastShape& out);  // for Ballistic's picture; false: there is none with it
long long newNumber(const fm::Value& casts);                    // higher than any the song has
// which cast a Ballistic plays (osc 1: oscillator B); 0: none, it plays its table; under 0: one of the app's own
long long playing(const fm::Value& inst, int osc = 0);
fm::Value play(const fm::Value& inst, long long number, int osc = 0);
fm::Value repoint(const fm::Value& inst, long long from, long long to);  // null: it does not play `from`

// --- the app's own (cast_sounds.cpp): the same records with numbers under 0. A song only holds their number, so none is ever
// changed or taken out once it was released, and an edit makes the song's own copy
const fm::Value& builtIns();                                    // the recorded ones, then the blends of them (with "mix")
fm::Value builtIn(long long number);                            // null: there is none
struct Shelf { std::string name; std::vector<std::pair<long long, std::string>> sounds; };  // number and name
const std::vector<Shelf>& shelves();                            // the same by kind (their "group"), as the menus list them

}  // namespace fn::dev::cast
