// ARA host in 421Thalamus (task ARA, docs/ara-plan.md). Only built with the VST 3 SDK (AL_WITH_VST3).
//
// ONE ARA DOCUMENT PER PLUG-IN (per ARA factory) for the whole song, shared by every track that carries that plug-in, as
// Melodyne expects it (it then shows all its tracks together). The document holds one musical context (the song's tempo
// map and bar signature), one region sequence per track, an audio source + audio modification per sound file, and one
// playback region per clip. One AraLink per bound plug-in instance: its track's region sequence and regions. The instance
// is bound as playback renderer (it plays the track's clips itself; the track's own clip sum reaches it as input and is
// ignored), editor renderer and editor view.
//
// Threads: every document call runs on the main thread (where plug-ins are made, vst3_nodes.cpp's plugUiSync), as ARA
// wants. The plug-in reads samples from its own threads through the host's audio reader: the clip buffers are immutable
// shared vectors, so that is a plain copy. The audio thread enters through enter()/leave(): only while the SET of regions
// of this instance changes (the plug-in must not render then) hold is set and process outputs silence. A clip that only
// moves, is trimmed or changes its level keeps playing: the region's properties change inside an edit cycle.
#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "ara_clip.h"

namespace al {
class PluginInstance;

class AraLink {
public:
    // binds p (made, not yet prepared) to the plug-in's ARA document (made when this is its first instance). null + err
    // when the plug-in has no usable ARA. The link keeps p alive (its regions leave the document before the plug-in goes)
    static std::shared_ptr<AraLink> make(std::shared_ptr<PluginInstance> p, const std::string& name, std::string& err);
    ~AraLink();
    // the track's clips (main thread). Nothing happens when they are the same as last time. Answers a log line or "".
    std::string setClips(const std::vector<AraClip>& clips, double sr, double bpm);
    // the audio thread: false = do not render now (regions changing), output silence; true = render, then leave()
    bool enter() { busy_.fetch_add(1); if (hold_.load()) { busy_.fetch_sub(1); return false; } return true; }
    void leave() { busy_.fetch_sub(1); }
    // the audio thread, between enter() and leave(): the clips' own gain and fades over what the plug-in played for
    // the n frames from song frame 'frame' on
    void levels(float* L, float* R, int n, long long frame);
    // status: regions given, sources, analysis progress (-1 none, 0..1, 2 done)
    int regions() const { return (int)nRegions_.load(); }
    int sources() const { return (int)nSources_.load(); }
    float progress() const { return progress_.load(); }
    void progressIs(float v) { progress_.store(v); }   // araPump
    int holds() const { return holds_.load(); }   // how often the audio thread was kept out (the set of regions changed)
    // main thread. select: the clips (by their id in the song, AraClip::id) the user selected: the plug-in's editor shows
    // them. notesJson: the notes the plug-in found in that clip, as {"ok":true,"notes":[[start s, length s, pitch, volume, Hz],..]}
    // in seconds of the song; "pending":true while the plug-in still analyses (an "ara" event follows when it is done)
    bool select(const std::vector<std::string>& clips);
    std::string notesJson(const std::string& clip);
    std::string factoryName, factoryId;
    struct Impl;
private:
    AraLink() {}
    Impl* d_ = nullptr;   // owned (deleted in ~AraLink)
    std::atomic<int> busy_{0};
    std::atomic<bool> hold_{false};
    std::atomic<int> nRegions_{0}, nSources_{0}, holds_{0};
    std::atomic<float> progress_{-1.f};
    struct Lv; std::atomic<const Lv*> lv_{nullptr}; Lv* lvCur_ = nullptr; Lv* lvOld_ = nullptr;
    friend struct Impl;
};

// ---- the whole engine's ARA side. All on the main thread (through plugUiSync), except araAny ----
// the song's tempo map and bar signature, for every document (two tempo entries or more; none: the documents keep theirs)
void araSetContext(const std::vector<AraTempo>& tempo, int sigNum, int sigDen);
// a song was opened: its saved edits (empty: none). Sources of the song before that no clip uses any more are let go.
void araSetArchives(std::vector<AraArchive> a);
// every document's edits, to save with the song (also of a plug-in that was removed since the song was opened: undo
// brings its edits back)
std::vector<AraArchive> araStoreArchives();
// lets every plug-in report (analysis progress, changed content) and answers what happened since the last call, as the
// engine's event lines ({"ev":"ara",...}); cheap with nothing to say. Call a few times a second while araAny().
std::vector<std::string> araPump();
// the documents: "docs":[{"factory","name","tracks","sources","regions","changed","tempo"}] (the fields, for a JSON answer)
std::string araStatusJson();
bool araAny();   // any thread: an ARA document is alive
bool araHome();       // this thread is the one the ARA documents were made on (or there are none)
void araShutdown();   // the engine ends: idle documents close, uninitializeARA in every plug-in without a document
}  // namespace al
