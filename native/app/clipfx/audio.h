// Fortuan Native (task NGP clipfx): audio buffers and WAV files for the clip devices' renders.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace fn::clipfx {

constexpr double kPi = 3.14159265358979323846;

// float channels at one rate (1 or 2 channels)
struct Buf {
  double sr = 48000;
  std::vector<std::vector<float>> ch;
  size_t frames() const { return ch.empty() ? 0 : ch[0].size(); }
  int channels() const { return (int)ch.size(); }
  double seconds() const { return sr > 0 ? frames() / sr : 0; }
  void resize(size_t n) { for (auto& c : ch) c.resize(n, 0.f); }
  void stereo() { if (ch.size() == 1) ch.push_back(ch[0]); }
  Buf slice(size_t a, size_t n) const;  // frames [a, a+n), zero past the end
  float peak() const;
  double rms() const;
};

bool readWav(const std::string& path, Buf& out, std::string* err = nullptr);
bool writeWav(const std::string& path, const Buf& b);  // 32-bit float
double dbToGain(double db);

// a 64-bit FNV-1a of text, as 16 hex digits (render cache keys and file names)
std::string hashHex(const std::string& s);

}  // namespace fn::clipfx
