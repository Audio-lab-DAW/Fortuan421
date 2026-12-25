#pragma once
// How loud the input is. The engine's number ("inPeak" in the answer to {"cmd":"status"}) starts again at 0 whenever it is read,
// and several places read it: the Record button and the recording tracks' headers, the microphone of Cortex, the test in
// Settings. Who reads it gives what came to inputPeak() and takes what is his: the loudest since his own last look, whoever
// looked in between. What nobody took for 1.5 seconds is forgotten. UI thread only.
#include <chrono>
#include <utility>

namespace fn::song {
enum class InReader { Record, Voice, Test };

inline double inputPeak(InReader who, double fresh) {
  struct Pot { double v = 0; std::chrono::steady_clock::time_point at; };
  static Pot pots[3];
  const auto t = std::chrono::steady_clock::now();
  for (Pot& p : pots) {
    if (t - p.at > std::chrono::milliseconds(1500)) p.v = 0;
    if (fresh >= p.v) p = {fresh, t};
  }
  return std::exchange(pots[(int)who].v, 0.0);
}
}  // namespace fn::song
