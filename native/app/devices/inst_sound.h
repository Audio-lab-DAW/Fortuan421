// Fortuan Native: the sound behind an instrument's picture. The Kick designer, the drum designers, Sub and Psy Bass draw the
// very hit or note they play, so the picture asks the engine's own code for it (native/instruments/), offline, on the UI
// thread, and only when a value moved (inst_pics.cpp keeps the last one).
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace fn::dev::sound {

using Vals = std::map<std::string, double>;               // the instrument's numbers by key
using Curve = std::vector<std::pair<double, double>>;     // a drawn curve: (x, y), x rising

std::vector<float> kick(const Vals& v, const std::string& click, const Curve& pitch, const Curve& level, double sr);
std::vector<float> drum(const std::string& type, const Vals& v, double sr);  // zsnare, zclap, zhat, ztom

struct Overtones { std::vector<double> a, b; int n = 0; double f = 0; };     // wave = sum of a[h] sin(h t) + b[h] cos(h t)
Overtones sub(const Vals& v, const std::string& wave, int pitch);

struct PsyNote {  // one 16th as Psy Bass plays it
  std::vector<float> x, amp, flt;  // the sound, its level envelope, its filter envelope
  double sr = 48000, step = 0, f = 0;
  int last = 0;                    // the last frame that sounds
};
PsyNote psy(const Vals& v, const std::string& filter, int pitch, double bpm);

// a wavetable as its picture needs it: one cycle of each frame (128 points, peak 1) and the level of its first overtones
struct WaveTable { std::vector<std::vector<float>> w, a; };
const WaveTable& wavetable(const std::string& name);  // Wavetable's tables by key (basic, pwm, ...)
const WaveTable& venomTable(long long i);             // Ballistic's (type venom) 24: 0 to 15, and -1 to -8 for the newer eight
// the song's own tables, for the two above: Wavetable's "u<number>", Ballistic's 16 + number. f gives a table's frames (the sine
// and cosine part of each harmonic); an edited table has a new number, so a drawn one never goes stale
struct Parts { std::vector<std::vector<double>> a, b; };
void setOwnTables(std::function<bool(long long number, Parts& out)> f);
// a recorded sound that an oscillator of Ballistic plays in place of a table (its song number, never used twice): its cycles
// at their real places in the sound, with the curves that belong to it. f gives one; the pictures keep it by its number
struct CastShape {
  std::string name;
  std::vector<std::vector<float>> w;                    // one turn of each cycle, 128 points, peak 1
  std::vector<float> pos;                               // where each stands in the sound, 0..1, ascending
  std::vector<std::pair<float, float>> pitch, level;    // place, semitones away from the root; place, decibels under the loudest
  int root = 60;                                        // the key it was recorded at
  float attack = 0, len = 1;                            // seconds: where the body takes over from the attack, and all of it
};
const CastShape* ownCast(long long number);             // null: none with that number
void setOwnCasts(std::function<bool(long long number, CastShape& out)> f);
// the built-in tables themselves, to make an own one from: Wavetable's harmonics, Ballistic's cycles (2048 points each)
std::vector<std::vector<double>> tableHarmonics(const std::string& name);
std::vector<std::vector<float>> venomCycles(int i);
std::vector<float> builtInSample(const std::string& id, double sr);  // @choir, @glass, @rain

struct BallPath {  // Bounce: a ball's way down and up again, in seconds (sp: how fast it is played)
  double h0 = 1, g = 20, e = .8, sp = 1, end = 1;
  std::vector<double> tk, vk;  // the landings and the speed at each
  double y(double t) const;    // height 0..1
};
BallPath ball(const Vals& v, const std::string& sync, const std::string& mode, double bpm);

// the particle instruments a moment into a held C3, moved by the engine's own code, without sound. Texts: the choices by key
using Texts = std::map<std::string, std::string>;
struct Dot {
  int slot = 0;                           // Emit: which emitter
  float x = 0, y = 0, a = 1;              // Emit: 0..1 and how loud; the others: -1..1 as they drive the sound
  float vx = 0, vy = 0, mass = .5f;       // Orbit: x, y, vx, vy as the ball flies
  float start = 0, size = 0;              // Vector Grain: its piece of the sample. Vector Delay: its echo's seconds, its pan (-1..1)
  std::vector<std::pair<float, float>> trail;  // where it was, newest first
};
struct Operator { int slot = 0; bool heard = true; float hz = 0, index = 0; };
std::vector<Dot> emit(const Vals& v, const Texts& s);
std::vector<Dot> grains(const Vals& v, const Texts& s, double bpm);
struct FmField { std::vector<Dot> dots; std::vector<Operator> ops; };
FmField fmField(bool orbit, const Vals& v, const Texts& s, const std::string& balls, const std::string& masses);  // the last two: JSON, or empty

// the same, running: a held C3 whose particles go on moving. step() works out the next moment (no sound), set() takes new dials
struct Swarm {
  double beat = -1;                       // an effect's particles: the song's place; -1: they run by the clock
  virtual ~Swarm() = default;
  virtual void set(const Vals& v, const Texts& s) = 0;
  virtual void step(double seconds) = 0;
  std::vector<Dot> dots;
  std::vector<Operator> ops;
};
std::shared_ptr<Swarm> emitSwarm(const Vals& v, const Texts& s);
std::shared_ptr<Swarm> grainSwarm(const Vals& v, const Texts& s, double bpm);
std::shared_ptr<Swarm> fieldSwarm(bool orbit, const Vals& v, const Texts& s, const std::string& balls, const std::string& masses);
// Vector Delay's particles (a: how loud each one's echo is): a moment after the start, and running with the song
std::vector<Dot> echoes(const Vals& v, const Texts& s, double bpm);
std::shared_ptr<Swarm> echoSwarm(const Vals& v, const Texts& s, double bpm);
// the dots of this step, each with the way it came (newest first)
void follow(std::vector<Dot>& dots, std::map<int, Dot>& now);

// Topograph: a landscape (64 x 64 heights, -1..1, its edges meet) and one turn of the orbit over it (x, y, -1..1)
std::vector<double> landscape(const std::string& name, double detail);
std::vector<std::pair<double, double>> orbitPath(const std::string& shape, const std::string& ratio, double squash, double chaos);

// Sing: a made-up voice of three seconds, and the notes the engine's own note finder hears in it. mask: the song's key as 12 bits
// from its root, 0 = none
struct SungLine {
  static constexpr double kStep = .004;   // seconds a frame
  std::vector<float> pitch, level;        // the voice: its pitch (0 = none), its level in dB
  struct Note { double t0 = 0, t1 = 0; int p = 0; double vel = .8, voiceEnd = 0; };  // seconds; p without the Octave; where the voice left it
  std::vector<Note> notes;
  std::vector<float> bend;                // what Glide adds to the note that sounds, in semitones
};
SungLine sungLine(const Vals& v, const Texts& s, int mask, int root);

}  // namespace fn::dev::sound
