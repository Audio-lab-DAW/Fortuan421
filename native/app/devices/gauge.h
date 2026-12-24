// Fortuan Native: what a measuring device has measured (Loudness, Meter, Spectrum, Tuner), kept by the device's id, so that
// the integrated loudness, the history and the highest values are still there after another track was looked at. The numbers
// come from the sound engine (song/measure.h); the pictures that draw them are in fx_pics4.cpp.
//   - Nothing here runs by itself (docs/perf/cpu-rules.md): put() takes a report, step() moves the shown values towards the
//     newest ones when a picture is drawn, at most 30 times a second, and says when they have come to rest.
//   - Silence is not written down: the history stands still while nothing sounds, as the integrated loudness does.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "devices/catalog.h"
#include "song/measure.h"

namespace fn::dev {

// what the Meter aims for: a ready-made target or its own dials
struct GaugeTarget {
  std::string key, name;
  double lufs = -14, peak = -1, within = 1;  // LUFS, dBTP, LU
  bool stream = false;                       // the service turns louder songs down itself
};
GaugeTarget gaugeTarget(const DeviceDef& d, const DeviceState& s);

// how the spectrum moves, from the device's own dials
struct GaugeMotion {
  double smooth = .55;  // 0 .. .95: what stays of the last value after 1/60 s
  double fall = 21;     // dB a second the held peak falls
};
GaugeMotion gaugeMotion(const DeviceDef& d, const DeviceState& s);

class Gauge {
 public:
  static constexpr int kHistory = 6000;  // ten minutes, ten readings a second
  static constexpr int kWave = 800;      // eight seconds, a pair for every 10 ms
  static constexpr int kCols = 300, kRows = 96;  // the spectrogram: 30 columns a second
  static constexpr int kNotes = 180;     // the pitches of the last six seconds
  static constexpr float kNone = -200;

  void put(const song::DeviceMeasure& m, double now);
  bool step(const GaugeMotion& how, double now);  // false: nothing moves any more
  bool live = false;                              // sound came in when it last moved
  bool measured() const { return last.I > -69 || last.M > -69; }  // something was loud enough to have a loudness
  void reset();                                   // Reset: loudness, history and maxima start again
  void keep();                                    // the spectrum as it is now, as a line to compare with
  void letGo() { kept.clear(); }

  // the loudness of the last reading, and what follows from the readings before it
  song::LoudReading last;
  int history = 0;                                // how many readings there are
  float momentary(int back) const { return at(fM, back); }  // back: 0 = the newest
  float shortTerm(int back) const { return at(fS, back); }
  float maxM = -90, maxS = -90, maxPeak = -180;
  float truePeak() const { return std::max(last.tpL, last.tpR); }
  float crest = 0, psr = 0;                       // of the last 3 s, dB
  float plr() const { return last.I > -69 && truePeak() > -89 ? truePeak() - last.I : 0; }
  bool settling() const { return history < 600; } // the range needs a minute (EBU Tech 3342)
  float corrLow = 1;                              // the lowest correlation of the last 3 s
  float peak[2] = {-90, -90}, rms[2] = {-90, -90}, hold[2] = {-90, -90};  // dB, as shown now
  float corr = 0;

  // the spectrum: levels in equal steps of pitch from lo to hi, a full sine = 0 dB, without the slope
  std::vector<float> db, held, kept;
  double lo = 20, hi = 20000, keptLo = 20, keptHi = 20000;
  double hzAt(int i) const;
  int loudest() const;                            // its index, -1 = nothing sounds
  double loudestHz() const;                       // between the points too, 0 = nothing sounds
  // the strongest peaks (song::Partial), each with a name that stays with it while it moves a little
  struct Top { int note; double hz; float db, age, gone; };  // age: seconds it is there, gone: seconds it is missing
  std::vector<Top> tops;
  float mid[4] = {}, side[4] = {};                // energy in four bands
  float bandCorr(int band, float* sidePart = nullptr) const;  // 2 = nothing there

  // the stereo picture: the last few sets of points, the newest first
  static constexpr int kTrail = 3;
  const std::vector<float>& dots(int back) const { return fDots[(size_t)((fDotAt + kTrail - back) % kTrail)]; }
  // the wave: a pair of the lowest and the highest sample for every 10 ms, 0 = the newest
  int waves = 0;
  std::pair<float, float> wave(int back) const;
  float waveSlid = 10;                            // how many of the newest ten are to be seen yet: the wave moves evenly
  // the spectrogram: levels 0..255 of -100..-20 dB with 3 dB more for every octave, a column for every report
  uint64_t cols = 0;
  const uint8_t* col(uint64_t n) const { return &fGram[size_t(n % kCols) * kRows]; }
  void wantGram(bool on) { if (on && fGram.empty()) fGram.assign(size_t(kCols) * kRows, 0); fGramOn = on; }

  // the pitch: 0 = none
  double hz = 0;                                  // now
  double heldHz = 0;                              // the last one that was clear, moving there like a needle
  int notes = 0;
  double noteHz(int back) const { return fHz[(size_t)((fHzAt + kNotes - 1 - back) % kNotes)]; }

  uint64_t readings = 0, sounded = 0;             // counters: a picture sees by them what is new

 private:
  void follow(double dt, bool heard);
  float at(const std::vector<float>& r, int back) const { return r.empty() ? -90 : r[(size_t)((fAtH + kHistory - 1 - back) % kHistory)]; }
  void loud(const song::LoudReading& r, double now);
  void points(const std::vector<float>& lr, double now);
  std::vector<float> fM, fS;
  int fAtH = 0;
  std::vector<float> fTo;                         // the newest spectrum
  std::vector<song::Partial> fTops;               // and its strongest peaks
  std::vector<float> fDots[kTrail];
  int fDotAt = 0;
  double fDotT = -1e9, fDotFine = -1e9;
  float fMidTo[4] = {}, fSideTo[4] = {};
  std::vector<float> fWave;
  int fWaveAt = 0;
  std::vector<uint8_t> fGram;
  bool fGramOn = false;
  std::vector<double> fHz = std::vector<double>(kNotes, 0.);
  int fHzAt = 0, fClear = 0;
  double fHzTo = 0;
  float fPeakTo[2] = {-90, -90}, fRmsTo[2] = {-90, -90};
  double fHoldT[2] = {0, 0}, fLowT = 0;
  float fTp3[30], fPk3[30], fMs3[30];
  int fAt3 = 0, fN3 = 0, fQuiet = 0;
  double fAt = -1e9, fSoundAt = -1e9, fStepAt = -1;
};

// the gauges of the open song
class Gauges {
 public:
  Gauge* find(const std::string& id);
  Gauge& of(const std::string& id) { return fAll[id]; }
  void clear() { fAll.clear(); }
  std::function<void(const std::string& id)> onReset;  // tells the engine that a device starts again
  void reset(const std::string& id);

 private:
  std::map<std::string, Gauge> fAll;
};
Gauges& gauges();

// what the engine has to measure for the picture of this device; id empty: it does not measure
song::MeasureAsk gaugeAsk(const DeviceDef& d, const DeviceState& s);
inline bool measures(const std::string& type) { return type == "spec" || type == "loud" || type == "measure" || type == "tuner"; }

// the note a pitch is nearest to in the device's tuning, and how far away
struct TunedNote {
  int note = -1;       // -1 = none
  int string = -1;     // which string of the chosen instrument
  double cents = 0;
};
const std::vector<int>& tuningStrings(const std::string& mode);  // empty: chromatic
TunedNote tuned(double hz, double ref, int transpose, const std::string& mode);

}  // namespace fn::dev
