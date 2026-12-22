// Fortuan Native (task NGP7 part B): renders through 421Thalamus and the measurements behind the listening windows
// (reference tracks, the mastering page, Fit to headroom, the energy arc, the frequency map, the kick and bass lab, the
// level journey, phrases). Renders go one after the other through the engine's offline bounce; the maths run on the AI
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
// the scene of the whole song / of one track alone (every other track muted, buses stay), or with only the first `upTo`
// effects of that track on (the level journey; -1 = all)
std::string mixScene(song::Song& s);
std::string trackScene(song::Song& s, const std::string& trackId, int upTo = -1);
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
struct Moment { double t = 0, peakDb = -120; };
std::vector<Moment> loudestMoments(const ai::Audio& a, int n, double minGap = 2);  // peaks, at least minGap apart
// over the song in segments of `seg` seconds: loudness (dB RMS), how many stems play (> -50 dB), brightness (centroid Hz)
struct Energy { double seg = 1; std::vector<double> db, count, bright; };
Energy energyCurve(const ai::Audio& mix, const std::vector<ai::Audio>& stems, double seg);
// time x frequency: per cell the stem with the most energy (-1 none) and the level (dB); bands log-spaced 30 Hz..16 kHz
struct FreqMap { int nt = 0, nb = 0; double seg = 0.5; std::vector<int> own; std::vector<float> lvl; std::vector<double> edges; };
FreqMap freqMap(const std::vector<ai::Audio>& stems, double seg, int bands);
// the strongest frequency between lo and hi Hz (parabolic peak of a 16k-point spectrum over the loudest 0.4 s)
double fundamentalHz(const ai::Audio& a, double lo, double hi);
std::string noteName(double hz, double* cents = nullptr);  // "A1" and how many cents off
// phrase lines every `len` bars from bar `off`; the DJ checks of intro and outro (true = mixable) as text lines
struct PhraseCheck { bool ok; std::string what, why; };
std::vector<PhraseCheck> phraseChecks(const song::Song& s, int len, int off);

}  // namespace fn::rest
