// Fortuan Native: what the measuring devices hear (Loudness, Meter, Spectrum, Tuner; native/engine/core/dev_tap.h).
// 421Thalamus measures the loudness of every Loudness and Meter in the song all the time, so that the integrated value is
// right also when nobody looked. Everything else, the spectrum, the pitch, the stereo picture, is worked out by a
// SoundReader from the device's own sound, only for the devices whose picture shows and only what that picture draws.
// It runs on the engine's meter thread; the UI thread gets finished numbers.
#pragma once
#include <complex>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "../../dsp/al_fft.h"

namespace fn::song {

// what the picture of one device needs now
struct MeasureAsk {
  std::string id;
  int fft = 0;                  // the length of the spectrum's transform (0 = no spectrum)
  double lo = 20, hi = 20000;   // its range in Hz
  int points = 0;               // how many levels over that range, in equal steps of pitch
  bool bands = false;           // the middle's and the sides' energy in four bands
  bool dots = false;            // the stereo picture's points
  bool pitch = false;           // the note (Tuner)
  bool operator==(const MeasureAsk& o) const {
    return id == o.id && fft == o.fft && lo == o.lo && hi == o.hi && points == o.points && bands == o.bands && dots == o.dots && pitch == o.pitch;
  }
};

// one reading of 100 ms: loudness in LUFS (-90: nothing yet, I -70), levels in dB, LRA in LU
struct LoudReading {
  float M = -90, S = -90, I = -70, lra = 0;
  float tpL = -180, tpR = -180;  // the highest true peaks since the last reset
  float pkL = -180, pkR = -180;  // the highest samples of this reading
  float corr = 0;
  float btL = -180, btR = -180;  // the true peaks of this reading
  float msL = 0, msR = 0;        // the mean power of this reading
  std::vector<float> wave;       // ten pairs: the lowest and the highest sample of each 10 ms
  std::vector<float> dots;       // points of the stereo picture, L R L R ...
};

struct Partial { double hz; float db; };  // a peak of the spectrum, found between the bins

struct DeviceMeasure {
  std::string id;
  std::vector<LoudReading> readings;  // Loudness, Meter: since the last report, oldest first
  bool sound = false;                 // the numbers below are new
  std::vector<float> db;              // MeasureAsk::points levels; a sine at full scale reads 0 dB
  double lo = 20, hi = 20000;         // of db
  std::vector<Partial> tops;          // the spectrum's strongest peaks from 30 Hz to 4 kHz, the strongest first, at most five
  float mid[4] = {0, 0, 0, 0}, side[4] = {0, 0, 0, 0};  // energy: 20 to 150, 150 to 1000, 1000 to 5000, 5000 to 20000 Hz
  std::vector<float> dots;            // L R L R ...
  double hz = 0, clear = 0;           // the pitch (0 = none) and how sure it is, 0..1
};

class SoundReader {
 public:
  static constexpr int kLongest = 32768;
  void ask(const MeasureAsk& a);
  // the device's newest sound, interleaved; true: `out` holds a new report (at most about 30 for a second of sound)
  bool feed(const float* lr, size_t frames, double rate, DeviceMeasure& out);

  // The pitch of a mono sound of `n` samples (n a power of two, at least two periods of the lowest note): McLeod and Wyvill's
  // normalised square difference, then the same period counted over many of them, so that a steady note is found to a
  // fraction of a cent. 0 = no pitch.
  static double pitch(const float* x, int n, double rate, double* clear = nullptr);

 private:
  void spectrum(double rate, DeviceMeasure& out);
  void peaks(double rate, DeviceMeasure& out);
  void bands(double rate, DeviceMeasure& out);
  MeasureAsk fAsk;
  std::vector<float> fL = std::vector<float>(kLongest), fR = std::vector<float>(kLongest);  // the last sound, a ring
  uint64_t fAt = 0, fDone = 0, fLoudAt = 0;  // fLoudAt: the last frame that was not silent
  std::unique_ptr<al::dsp::RealFft<float>> fFft;
  std::vector<float> fWin, fX;
  std::vector<std::complex<float>> fOut;
  std::vector<float> fDb;                    // the bins in dB
  al::dsp::ComplexFft<float> fPair;
  std::vector<float> fRe, fIm;
  double fE[8] = {};
};

}  // namespace fn::song
