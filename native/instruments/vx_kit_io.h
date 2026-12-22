// task NP 13b (lane V, alengine 0.61): the Mouth Kit's beatbox detector and classifier in 421Brain.
// The engine hands a monitored Mouth Kit track's input to the native Mouth Kit (vx_kit.cpp, wantsInput), which finds each hit,
// measures it, picks the pad from the examples the page sends and plays it at once. Two small doors to the engine:
//   vxkSetCfg(track, cfg)  the page's {"cmd":"vxk","track":"<id>","cfg":"<json>"}: gate, listening window, teach, velocity range,
//                          whether the kit plays its own pads, and the examples (class index and 21 features each). Off the audio thread.
//                          "def": the classes that get the built-in examples (kick, snare and the hats have some), for pads nobody taught.
//   vxkDrain(out)          every hit, ring-out and input level as one {"ev":"vxk",...} line each (called by the engine's meter thread).
// Written for Fortuan 4:2:1; no third-party code.
#pragma once
#include <functional>
#include <string>
#include "../engine/core/json_value.h"

namespace al {
namespace inst {
bool vxkSetCfg(const std::string& track, const JValue& cfg, std::string& err);
void vxkDrain(const std::function<void(const std::string&)>& out);
// The Sing Synth (vx_synth.cpp) tells what it hears the same way, when the scene names its track ("npvk"): about 50 lines a
// second and one at every new note: {"ev":"vxs","n":"<id>","r":sung pitch (0 = none),"o":the synth's pitch,"c":the note it
// is on (0 = silent),"m":level in dB,"ago":ms since that moment}.
void vxsDrain(const std::function<void(const std::string&)>& out);
}  // namespace inst
}  // namespace al
