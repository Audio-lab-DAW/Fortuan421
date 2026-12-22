// Fortuan Native (task NGP clipfx): Clip FX, the effects chain rendered into a clip (stage 80). The effects are 421Thalamus's
// own devices, the same as on a track: the engine library renders the chain over the clip's audio (thal::renderFx), handed
// in through setFxRenderer by the program that links the engine (song::useThalamus). Without an engine (toolkit tests, the
// browser check build) the chain passes the sound through.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "clipfx/audio.h"
#include "clipfx/settings.h"
#include "devices/catalog.h"

namespace fn::clipfx {

// renders chainJson ([{type,on,p}]) over L / R in place, on the calling thread; returns the devices it left out ("" = none)
using FxRenderer = std::function<std::string(const std::string& chainJson, std::vector<float>& L, std::vector<float>& R, double rate, double bpm)>;
void setFxRenderer(FxRenderer r);  // before the first render
bool hasFxRenderer();

void runFxChain(const std::vector<FxSpec>& fx, Buf& b, double bpm);

// can this device sit on a clip? Not the ones that only work on a live track: MIDI devices, meters, plug-ins, the Ducker (it
// listens to another track), the Rack, and those 421Thalamus has no offline device for (Resonant Matter, Filament, Sample Delay).
bool clipFxDevice(const dev::DeviceDef& d);
// the chain as device panels' states, and one panel's state back into the chain
std::vector<dev::DeviceState> fxStates(const std::vector<FxSpec>& fx);
bool putFxState(std::vector<FxSpec>& fx, const dev::DeviceState& s);

}  // namespace fn::clipfx
