// Fortuan Native (task NGP clipfx): the Clip FX effects, rendered offline into a clip (stage 80).
// 421Thalamus's effect processors live in the engine process and are not driven offline from the app yet, so Clip FX has
// its own small set: EQ (low shelf, bell, high shelf), Compressor, Reverb (Freeverb-style) and Delay (beats, feedback).
#pragma once
#include "clipfx/audio.h"
#include "clipfx/settings.h"

namespace fn::clipfx {

void runFx(const FxSpec& f, Buf& b, double secondsPerBeat);
// a parameter's range and how it is shown, for the panel's dials
struct FxParam { const char* key; const char* name; double lo, hi; const char* unit; };
const std::vector<FxParam>& fxParams(const std::string& type);

}  // namespace fn::clipfx
