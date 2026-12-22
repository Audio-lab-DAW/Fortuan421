// Fortuan Native: what the microphone does for one instrument. Sing Synth and Mouth Kit play what they hear, Cortex can.
// files/voice_in.cpp fills it; the pictures draw it and the panel's buttons show it. Not in the song.
#pragma once
#include <deque>
#include <string>
#include <vector>

namespace fn::dev {

struct VoiceLive {
  bool on = false;        // it listens
  double now = 0;         // seconds; the clock of every time below
  double level = -120;    // dB

  // Sing Synth: the last 4 seconds, 0 = no pitch
  struct Sung { double t = 0; float raw = 0, out = 0; };
  std::deque<Sung> sung;
  int note = 0;           // the note it plays now, 0 = silent

  // Mouth Kit
  struct Hit { double t = 0; int id = 0, pad = 0; float sure = 0; };
  std::deque<Hit> hits;   // the last ones
  int teach = -1;         // the pad being taught
  int taught = 0;         // hits it learned this time, of kTeach
  int known[7] = {};      // the user's own hits each pad knows
  std::string plays;      // the other track the hits play, "" = this kit
  static constexpr int kTeach = 8;

  // Cortex's microphone box
  bool testing = false;
  enum Tone { Plain, Good, Warn, Bad } tone = Plain;
  std::string line;       // how it goes, in words
  std::string input, channel;  // what it listens to, as the buttons say it
};

// what its buttons ask for
enum class VoiceAsk { Listen, Teach, Forget, ForgetAll, Target, Test, Input, Channel };

inline bool hearsVoice(const std::string& instrument) { return instrument == "vxsyn" || instrument == "vxkit" || instrument == "cortex"; }

}  // namespace fn::dev
