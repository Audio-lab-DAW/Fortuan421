// Fortuan Native (task RECB): Capture's sound buffer. The last seconds of the mix (or of the audio input) stay in
// 421Thalamus's ring (native/engine/mix/np_retro.h, its command 'retro'), always, also with the window closed; the ring
// stands still in silence. This class says what it listens to, keeps the peaks for the Capture window (asked for only while
// it is open, and only the new ones), and turns a part of it into a clip. Times are seconds of written sound.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <vector>

namespace fn::midiwin {

struct SoundPart { double a = 0, b = 0; };  // seconds of written sound

class SoundBuffer {
 public:
  enum Source { Off, Mix, Input };
  // ---- wired by the app (files/sound_keep.cpp); tests set their own
  std::function<void(const std::string& line, std::function<void(const std::string& answer)> done)> send;  // to the engine
  std::function<std::string()> inputArgs;        // which input: ,"uid":"...","c0":0,"c1":1
  std::function<int(bool ask)> microphone;       // the system's permission: 1 yes, 0 not asked yet, -1 no
  std::function<std::string()> folder;           // where a kept part is written on its way into the song
  struct Part { std::string path; double seconds = 0, ago = 0, beat = NAN; bool input = false; };  // beat = the song's, `ago` seconds after its start
  // the part becomes a clip: on `track` at `at` beats, or (track -1) on a new track where it was heard; returns the message
  std::function<std::string(const Part& p, int track, double at)> place;
  std::function<bool(const std::string& path)> play;  // Listen: this file sounds now, past the song and the buffer itself; false = it could not
  std::function<void()> stopPlay;
  std::function<void()> onHear;                  // it began to sound (the open window follows it)
  std::function<void(const std::string& msg, int kind)> notify;
  std::function<void(Source)> chosen;            // the user picked a source (saved as a setting)
  std::function<void()> onChange;                // the open window follows
  std::function<void()> onSource;                // another source, or none: the Capture button follows

  void start(Source s);                          // at the app's start: quietly, an input only when it was allowed before
  void listen(Source s);                         // the user's choice
  void setLength(double sec);                    // how long it remembers (a new length starts it over)
  void poll();                                   // the new peaks; onChange follows when there is something new
  void keep(double a, double b, int track = -1, double at = NAN);  // seconds a..b; see place

  void hear(double a, double b);                 // seconds a..b are heard once, nothing is kept
  void stopHear();
  bool hearing() const { return fHb > fHa; }     // from the moment it began until stopHear()
  double hearFrom() const { return fHa; }
  double hearTo() const { return fHb; }

  Source source() const { return fSrc; }
  double length() const { return fSec; }
  float fresh();                                 // the highest peak that came since the last call; asks for the next ones
  double now() const { return fRate > 0 ? (double)fW / fRate : 0; }                       // the ring's newest moment
  double oldest() const { return std::max(0.0, now() - fSec); }
  bool live() const { return fLive; }                                                     // sound is coming in
  double step() const { return fRate > 0 ? fPer * 128.0 / fRate : 0.1; }                  // seconds a peak stands for
  // the stretches of sound in the buffer, oldest first (Ilja, 24 Dec 2026: what belongs together comes as one): a stretch
  // ends where it stays quiet for a second, quiet = 28 dB under the loudest moment kept (and under -54 dBFS at the least)
  std::vector<SoundPart> parts() const;
  float peak(int64_t i) const { return i >= fFirst && i < fFirst + (int64_t)fPeaks.size() ? fPeaks[(size_t)(i - fFirst)] : 0; }

 private:
  // the part as a file (path, the engine's answer); false = there is nothing to write, it was said why
  bool write(double& a, double& b, std::function<void(const std::string& path, uint64_t end, const std::string& answer)> done);
  void apply(bool quiet);
  void forget();
  Source fSrc = Off;
  double fSec = 60, fRate = 48000;
  uint64_t fW = 0;
  bool fLive = false, fBusy = false;
  int fPer = 24, fGen = -1, fAsk = 0, fHear = 0;
  double fHa = 0, fHb = 0;
  int64_t fFirst = 0, fSeen = -1;                // fSeen: fresh() has told the peaks before this one
  std::deque<float> fPeaks;
};

std::string clockText(double seconds);  // 0:07, 1:30

}  // namespace fn::midiwin
