// Fortuan Native (task NUI stage 15): plain audio buffers for the analysis features (stems, listening, mix checks):
// WAV read/write, resampling, mono. Not real-time code: these run on job threads. The FFT is dsp/al_fft.h (RealFft).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace fn::ai {

constexpr double kPi = 3.14159265358979323846;

struct Audio {
  double sr = 44100;
  std::vector<std::vector<float>> ch;  // 1 or 2 channels, equal length
  size_t frames() const { return ch.empty() ? 0 : ch[0].size(); }
  double seconds() const { return sr > 0 ? frames() / sr : 0; }
  const float* L() const { return ch[0].data(); }
  const float* R() const { return ch.size() > 1 ? ch[1].data() : ch[0].data(); }
};

bool readWav(const std::string& path, Audio& out, std::string& err);  // PCM 16/24/32, float 32/64, any channels (keeps 2)
bool writeWav(const std::string& path, const Audio& a, std::string& err);  // float 32
Audio resample(const Audio& a, double sr);          // dsp/al_resample.h; same rate = copy
Audio stereo(const Audio& a);                       // mono -> two equal channels
std::vector<float> mono(const Audio& a);
double peakOf(const Audio& a);
double rmsDb(const float* x, size_t n);

inline size_t pow2At(size_t n) { size_t p = 1; while (p < n) p <<= 1; return p; }

}  // namespace fn::ai
