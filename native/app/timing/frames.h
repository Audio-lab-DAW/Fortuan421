// Fortuan Native: a sound as short frames of band levels (dB), what beats.cpp and lineup.cpp listen to.
#pragma once
#include <cstddef>
#include <vector>

namespace fn::timing {

struct Frames {
  static constexpr int kBands = 20;  // from 80 Hz to 8 kHz
  double hop = 0.005;                // seconds from one frame to the next; frame i is centred on i * hop
  std::vector<float> band;           // kBands a frame, dB
  std::vector<float> level;          // the whole frame, dB
  int n() const { return (int)level.size(); }
  const float* at(int i) const { return band.data() + (size_t)i * kBands; }
};
Frames framesOf(const float* L, const float* R, size_t n, double sr, double hop = 0.005);

}  // namespace fn::timing
