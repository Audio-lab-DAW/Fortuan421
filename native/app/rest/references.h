// Fortuan Native: reference tracks (ref.panel, ref.flip, ref.mode, ref.loopLoud), as in the old app.
#pragma once
#include <array>
#include <string>
#include <vector>

#include "files/audio.h"
#include "song/engine.h"

namespace fn {
class AppCore;
}
namespace fn::rest {

// ---- pure
constexpr int kThirds = 28;                       // third octaves, 31.25 Hz to 16 kHz
using Thirds = std::array<double, kThirds>;       // power per band
double thirdHz(int k);
Thirds thirdsOf(const std::vector<float>& mag, double rate);  // from the analyser's magnitudes (8192 points)
Thirds thirdsOf(const song::LiveSpectrum& s);                     // from its report: the same scale
bool magsAt(const files::Pcm& p, double sec, std::vector<float>& mag);  // the analyser's window ending at `sec`; false = outside
struct BandLight { const char* name; const char* range; bool ok = false; double db = 0; std::string text; int state = 0; };  // state 0 no data, 1 equal, 2 a little off, 3 off
std::vector<BandLight> bandLights(const Thirds& mix, const Thirds& ref);
double parseTime(const std::string& t);           // "1:32", "92.5" -> seconds, below 0 = not a time
// what brings a reference to the target: dB, with the trim on top
double refGainDb(double target, double lufs, double trim);

// ---- the app
double refPosition(AppCore& app);                 // where in the sounding reference it is now (s), below 0 = none sounds
void refFlip(AppCore& app);
void refSelect(AppCore& app, int i);              // -1 = the mix

bool refName(AppCore& app, std::string& name);    // the reference compared to: the one that sounds, else the last, else the first
// its energy over its length, 0..1 (loudness and brightness); empty + a name = being measured
std::vector<double> refArc(AppCore& app, std::string& name);

}  // namespace fn::rest
