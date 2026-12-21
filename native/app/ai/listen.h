// Fortuan Native (task NUI stage 15): the sample listening engine (the page's SBX, PR 496): every sample of the user's
// folders is listened to once in the background (sound words, a 34-number fingerprint, pitch colour, key, tempo), then
//   Find similar  = z-scored, weighted distance between fingerprints over the user's own library
//   Fits this song = the sample's key against the song's key (from its MIDI notes), its tempo within a few percent.
// The maths is the engine's port of the page (native/engine/jobs/aj_listen.h, task CPP stage 2), used here directly.
// Listening only happens while the song is stopped (Ilja's rule: never while playing); the screens ask runIdle().
#pragma once
#include <atomic>
#include <string>
#include <vector>

#include "ai/audio.h"
#include "frame/json.h"

namespace fn::ai {

struct SampleInfo {
  int v = 0;                       // 2 = listened (the page's SBX_V)
  double d = 0, bpm = 0;           // seconds, tempo (0 = none)
  std::string kind;                // "one-shot" | "loop" | "long" | "?"
  int keyRoot = -1, keyMode = 0;   // -1 = no key heard; mode 0 major, 1 minor
  double br = 0, pu = 0, nz = 0, lo = 0, tn = 0, ai = 0;
  std::vector<double> fp, ch;      // fingerprint (34), pitch colour (12, sums to 1)
  std::vector<std::string> words;  // up to 3 of bright, dark, punchy, soft, noisy, tonal, bassy, airy
  std::string peaks;               // 48 characters 0..z (mini waveform)
};

struct Sample {
  std::string path, name;
  SampleInfo a;
};

struct SongKey {
  int root = -1, mode = 0;  // -1 = the song has no key yet
  double bpm = 120;
};

struct Fit {
  double s = .5;
  int key = -1, tempo = -1;  // -1 unknown, 0 clashes, 1 fits
  std::string why;
};

SampleInfo analyse(const Audio& a, const std::string& name);
// Key of the song from its notes (Krumhansl profiles, needs 8 notes and a correlation of .55); pitches + lengths in beats.
SongKey songKeyFromNotes(const std::vector<std::pair<int, double>>& notes, double bpm);
std::string keyName(int root, int mode);

class SampleLibrary {
 public:
  void addFolder(const std::string& dir);  // finds .wav files (others when a decoder exists) and queues them
  void add(const std::string& path);
  std::vector<Sample>& samples() { return fS; }
  int todo() const;
  // Listens to up to `max` queued samples; returns how many were done. Call from a job while stopped.
  int runIdle(int max, const std::atomic<bool>& stop);
  std::vector<std::pair<const Sample*, double>> similar(const SampleInfo& to, int n = 60, const std::string& notPath = "",
                                                        bool sameKind = false) const;
  static Fit fits(const SampleInfo& a, const SongKey& song);
  frame::Json save() const;      // the listening results (cached in the settings folder)
  void load(const frame::Json& j);

 private:
  struct Stats { std::vector<double> m, sd; int c = 0; };
  Stats stats() const;
  std::vector<Sample> fS;
};

}  // namespace fn::ai
