// Plug-ins in the engine (task NB, N4: VST3 in the app). The scene loader stays free of any plug-in SDK: it asks these
// hooks for a plug-in instrument or effect, and alengine fills them in when it is built with the VST 3 SDK
// (engine/plug/vst3_nodes.cpp). Without the SDK the hooks are empty and a lenient load names the plug-in as left out.
//
// In the scene (what the page sends):
//   instrument  "inst":{"preset":"vst3","vst3":{SPEC}}
//   effect      {"type":"vst3","p":{SPEC}}
//   SPEC = {"path":"/Library/Audio/Plug-Ins/VST3/X.vst3","uid":"<class id>","name":"X","key":"<the page's id of this
//           instance>","state":"<base64 of the plug-in's own state, optional>"}
// The engine keeps each instance by its key across project loads, so re-sending the project does not reload a plug-in
// (Kontakt takes 1.5 s) or lose what was set in its window; the state is applied only when it changed.
// Fortuan Native adds "open" (the number of the opened song): the state then goes in once per opened song, so an older copy
// of it in a later scene never takes back what was set since; and "from" (a duplicated device's first key): the new
// instance starts as that one is now.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include "../core/device.h"
#include "../core/json_value.h"
#include "../../instruments/instrument.h"
#include "ara_clip.h"   // task ARA stage 2 (plain data)

namespace al {

struct PlugHooks {
    std::function<std::unique_ptr<inst::Instrument>(const JValue& spec, double sr, std::string& err)> makeInst;
    std::function<std::unique_ptr<Processor>(const JValue& spec, RenderContext& ctx, std::string& err)> makeFx;   // ctx: the song's tempo and beat while it plays
    // task ARA stage 2: hands a track's clips to a plug-in effect made by makeFx; true when it is ARA-bound (it then plays
    // them itself). line: what changed, for the log. Called while a scene loads (off the audio thread).
    std::function<bool(Processor* fx, const std::vector<AraClip>& clips, double sr, double bpm, std::string& line)> araClips;
    // task ARA: the song's tempo map (seconds of playback against quarter notes) and bar signature, as the scene being
    // loaded has them; called before any araClips of that scene
    std::function<void(const std::vector<AraTempo>& tempo, int sigNum, int sigDen)> araContext;
};
inline PlugHooks& plugHooks() { static PlugHooks h; return h; }

inline std::string plugLabel(const JValue& spec) {
    std::string n = spec["name"].str();
    if (n.empty()) { n = spec["path"].str(); size_t k = n.find_last_of('/'); if (k != std::string::npos) n = n.substr(k + 1); }
    return n.empty() ? std::string("a VST3 plug-in") : n;
}

}  // namespace al
