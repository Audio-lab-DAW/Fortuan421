// ARA host in 421Thalamus (task ARA stage 2, docs/ara-plan.md). Only built with the VST 3 SDK (AL_WITH_VST3).
//
// One AraLink per ARA-bound plug-in instance: its own ARA document with one musical context (the song's tempo, 4/4), one
// region sequence (the track), an audio source + audio modification per sound file the track's clips use, and one
// playback region per clip. The plug-in is bound as playback renderer (it plays the track's clips itself; the track's
// own clip sum reaches it as input and is ignored), editor renderer and editor view.
//
// Threads: make() and setClips() run on the main thread (where plug-ins are made, vst3_nodes.cpp's plugUiSync), as ARA
// wants every document call on one thread. The plug-in reads samples from its own threads through the host's audio
// reader: the clip buffers are immutable shared vectors, so that is a plain copy. The audio thread enters through
// enter()/leave(): while the regions change (the plug-in must not render then), hold is set and process outputs silence.
#pragma once
#include <atomic>
#include <memory>
#include <string>
#include <vector>
#include "ara_clip.h"

namespace al {
class PluginInstance;


class AraLink {
public:
    // binds p (made, not yet prepared) to a new ARA document. null + err when the plug-in has no usable ARA.
    // the link keeps p alive (its document is destroyed before the plug-in is let go)
    static std::shared_ptr<AraLink> make(std::shared_ptr<PluginInstance> p, const std::string& name, std::string& err);
    ~AraLink();
    // the track's clips (main thread). Nothing happens when they are the same as last time. Answers a log line or "".
    std::string setClips(const std::vector<AraClip>& clips, double sr, double bpm);
    // the audio thread: false = do not render now (regions changing), output silence; true = render, then leave()
    bool enter() { busy_.fetch_add(1); if (hold_.load()) { busy_.fetch_sub(1); return false; } return true; }
    void leave() { busy_.fetch_sub(1); }
    // status for the page: regions given, sources, analysis progress (-1 none, 0..1, 2 done)
    int regions() const { return (int)nRegions_.load(); }
    int sources() const { return (int)nSources_.load(); }
    float progress() const { return progress_.load(); }
    std::string factoryName;
    struct Impl;
private:
    AraLink() {}
    Impl* d_ = nullptr;   // owned (deleted in ~AraLink)
    std::atomic<int> busy_{0};
    std::atomic<bool> hold_{false};
    std::atomic<int> nRegions_{0}, nSources_{0};
    std::atomic<float> progress_{-1.f};
    friend struct Impl;
};

}  // namespace al
