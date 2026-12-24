// Fortuan Native (task NGP7 part B): renders through 421Thalamus and the measurements behind the listening windows
// (reference tracks, albums, phrases). What the tracks of the song sound like is measured by the store (mixstore.h), not here. Renders go one after the other through the engine's offline bounce; the maths run on the AI
// job threads and come back on the UI thread.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "ai/audio.h"

namespace fn {
class AppCore;
}
namespace fn::song {
class Song;
}

namespace fn::rest {

// ---- renders
struct RenderReq {
  std::string scene, out;  // scene JSON, the WAV to write
  double from = 0, to = 0, tail = 0, rate = 48000;
  std::string track = "";  // trackScene's track: its own automation only ("" = the whole song's)
};
std::string renderDir();  // a temp folder for renders (made on demand)
// the requests one after the other; done(paths) gets "" for a render that failed. Engine without sound (tests): a tone.
void renderAll(AppCore& app, std::vector<RenderReq> reqs, std::function<void(std::vector<std::string>)> done);
std::string mixScene(song::Song& s);  // the scene of the whole song
std::string trackScene(song::Song& s, const std::string& trackId, int upTo = -1);  // one track alone, only its first `upTo` effects (-1 = all)
double songEndBeat(const song::Song& s);  // the last clip's end (at least one bar)
// what the listening tools measure: the loop when it is on, else the whole song; `what` names it
void analysisRange(const song::Song& s, double& a, double& b, std::string* what = nullptr);
// the non-bus tracks that have clips (the stems the views render one by one)
std::vector<std::string> playingTracks(const song::Song& s);
bool loadWav(const std::string& path, ai::Audio& out);
// heavy maths off the UI thread (the AI job threads): w runs there and returns what to do back on the UI thread
void background(AppCore& app, std::function<std::function<void()>()> w);  // "" or unreadable = false

// ---- measurements (pure)
// start (seconds) of the loudest `win` seconds (0.1 s blocks)
double loudestStart(const ai::Audio& a, double win);
std::string hzNoteName(double hz, double* cents = nullptr);  // "A1" and how many cents off
// phrase lines every `len` bars from bar `off`; the DJ checks of intro and outro (true = mixable) as text lines
struct PhraseCheck { bool ok; std::string what, why; };
std::vector<PhraseCheck> phraseChecks(const song::Song& s, int len, int off);

}  // namespace fn::rest
