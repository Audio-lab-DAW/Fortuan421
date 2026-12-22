// The sound buffer's silence gate is the engine's (native/engine/mix/np_gate.h); its names here for the Capture window.
#pragma once
#include "../../engine/mix/np_gate.h"

namespace fn::midiwin {
using al::np::SilenceGate;
using al::np::gatedPush;
}  // namespace fn::midiwin
