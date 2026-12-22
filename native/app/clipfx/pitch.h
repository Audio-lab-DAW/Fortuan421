// Fortuan Native (task NGP clipfx): pitch and stretch for the render's first stage (order 10), with the engine's own C++:
// Signalsmith Stretch (native/third_party/signalsmith, the library the page's worker runs as WebAssembly) for transpose and
// formant, and the warp renders of native/engine/jobs/aj_warp.h (Smooth, Beats, Re-Pitch) for a clip with warp on.
#pragma once
#include "clipfx/audio.h"
#include "clipfx/settings.h"

namespace fn::clipfx {

// same length out; semitones (cents included) and formant semitones (formants kept when 0)
void pitchShift(Buf& b, double semitones, double formant);
// the whole recording laid on the clip's beats (seconds out = beats x secondsPerBeat)
Buf warpRender(const Buf& src, const WarpSet& w, double secondsPerBeat, const song::TempoMap* tempo = nullptr, double songBeat0 = 0);
Buf warpRender(const Buf& src, const ClipJob& j);  // with the song's tempo changes

}  // namespace fn::clipfx
