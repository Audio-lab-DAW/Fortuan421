// Fortuan Native (task NGP clipfx): the render-once pipeline of an audio clip (the page's task CDV, CDV_HOOKS.stage).
// A clip with active clip devices plays a cached render of its used audio instead of its recording. Stages run in order:
//   10 pitch / stretch (warp, then transpose + formant)   30 Slice & Rearrange   50 repair*   55 spectral*
//   80 Clip FX (+ tail)   85 gain line   90 post (swap, mono, polarity, reverse of the used part)
// (* empty slots filled through registerStage: native/app/spectral's stages, registerSpectralStages()). Gain and fades stay
// live in the engine.
// A stage gets the audio of the clip's used part (frames from the clip's offset, length = the clip's length; Clip FX adds
// its tail at the end) and changes it in place. Its settings come from the clip value (StageCtx::clip, e.g. c.cd.sp); the
// render key already holds the whole c.cd, so a stage whose settings live in c.cd needs no key of its own.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "clipfx/audio.h"
#include "clipfx/settings.h"
#include "value.h"

namespace fn::clipfx {

struct StageCtx {
  double sr = 48000, bpm = 120;
  double off = 0, len = 4;     // the clip's offset and length, beats of the clip's audio at `bpm` (the audio starts at off)
  const fm::Value& clip;       // the clip as it was when the render was asked for (read-only, any thread)
  const Buf& base;             // the used part before any stage (the recording, warped when warp is on)
  double spb() const { return 60.0 / bpm; }
};
using StageFn = std::function<void(Buf& audio, const StageCtx& ctx)>;
using ActiveFn = std::function<bool(const fm::Value& clip)>;  // true = this clip needs the stage (so the clip renders)

// Registers (or replaces, by order) a stage. Call at start-up, before the first render. Built-in orders: 10, 30, 80, 85, 90.
void registerStage(int order, StageFn run);
void registerStage(int order, const std::string& name, StageFn run, ActiveFn active);
struct StageInfo { int order; std::string name; bool builtin; };
// registers native/app/spectral's repair (50) and spectral (55) stages (install() calls it)
void registerSpectralStages();
std::vector<StageInfo> stages();

// does this clip play a render (any built-in or registered stage active)?
bool needsRender(const ClipJob& j);
// the whole render, from the clip's recording (UI-free, runs on the render worker)
Buf renderClip(const ClipJob& j, const Buf& recording);
// the gain line's level (dB) at a beat of the clip's audio
double gainLineAt(const std::vector<GainPt>& pts, double beat);

}  // namespace fn::clipfx
