// Fortuan Native: the sound behind an instrument's picture. The Kick designer, the drum designers, Sub and Psy Bass draw the
// very hit or note they play, so the picture asks the engine's own code for it (native/instruments/), offline, on the UI
// thread, and only when a value moved (inst_pics.cpp keeps the last one).
#pragma once
#include <map>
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
const WaveTable& venomTable(int i);                   // Venom's sixteen
std::vector<float> builtInSample(const std::string& id, double sr);  // @choir, @glass, @rain

struct BallPath {  // Bounce: a ball's way down and up again, in seconds (sp: how fast it is played)
  double h0 = 1, g = 20, e = .8, sp = 1, end = 1;
  std::vector<double> tk, vk;  // the landings and the speed at each
  double y(double t) const;    // height 0..1
};
BallPath ball(const Vals& v, const std::string& sync, const std::string& mode, double bpm);

}  // namespace fn::dev::sound
