// Fortuan Native (task NTE): Sing to notes without any drawing (the page's FTVC / SNG): microphone samples in, notes out.
// The pitch tracker and the live note finder are the engine's (instruments/sing_front.h, al::sng). Here: chords on the sung
// note, beatbox hits told apart by three features (with Teach), the noise gate's Measure, writing into the open clip while
// the song runs, and after Record stops the whole take decoded again with look-ahead, which is what the clip keeps.
#pragma once
#include <cmath>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "pianoroll/note_ops.h"

namespace fn::pr {

struct SingFeat { double zc = 0, hf = 0, lf = 0; };  // zero crossings, high-frequency share, low-pass share

struct SingOpts {
  int mode = 0;             // 0 notes, 1 chords, 2 drums
  int key = 0;              // 0 free, 1 the project's key, 2 root + scale below
  int root = 9;
  std::string scale = "Minor";
  int voice = 1;            // 0 low, 1 middle, 2 high
  int resp = 1;             // 0 fast, 1 balanced, 2 steady
  int gate = -48;           // dB
  int minMs = 60, relMs = 80;
  double quant = 0.25;      // beats, 0 = off
  int oct = 0;
  bool vel = true;          // loudness sets the velocity
  int chord = 0;            // singChords()
  bool bass = false;        // the root an octave lower as well
  bool replace = false;     // a take clears the clip's notes
  bool taught[3] = {};      // kick, snare, hat
  SingFeat drum[3];
};
const std::vector<const char*>& singChords();       // Auto (in the key), Major, Minor ...
const char* singDrumName(int k);                    // kick, snare, hat
// the drum a hit sounds like: the nearest of the three (taught or standard) sounds
int singDrum(const SingFeat& f, const SingOpts& o);

// 4 ms of voice as the tracker heard it
struct SingFrame { double t = 0, m = 0, db = -100, dl = 0, beat = 0; bool v = false; };
struct SungNote { int p = 60; double t0 = 0, t1 = 0, db = -60; };
// a whole take with look-ahead: a path over silence and the notes, the singer's own tuning taken out, split at new attacks
std::vector<SungNote> singTake(const std::vector<SingFrame>& f, double gate, double minS, const std::function<int(double)>& snap);

class Sing {
 public:
  Sing();
  ~Sing();
  SingOpts o;
  // set by the owner before feeding: the clip, the song's key (mask 0 = none), tempo, the pads for kick, snare, hat
  double clipStart = 0, clipLen = 4, clipOff = 0, bpm = 120;
  int keyRoot = 0;
  unsigned keyMask = 0;
  int pads[3] = {36, 38, 42};
  std::function<void(int pitch, float vel, bool on)> onSound;  // the track's instrument, live

  void start(double rate);  // the microphone opened (or its rate changed)
  void stop();              // everything sounding ends
  // n mono samples; beat = the song beat heard when the first one came in, NAN while the song stands still
  void feed(const float* x, int n, double beat);
  // recording into the clip: `notes` grows while the song runs; endTake returns what the clip should get
  void beginTake();
  std::vector<Note> endTake();
  bool taking() const { return fTake; }
  bool wrapped() { const bool w = fWrap; fWrap = false; return w; }  // the song looped back since the last call
  std::vector<Note> notes;     // written live, clip beats
  // Measure: the gate goes 14 dB above the room's noise after 1.2 s of quiet
  void measure() { fCal.clear(); fMeasuring = true; }
  bool measuring() const { return fMeasuring; }
  std::function<void(int gate)> onMeasured;
  // Teach: the next four hits are drum k (-1 = stop teaching)
  void teach(int k) { fTeach = k; fTaught.clear(); }
  int teaching() const { return fTeach; }
  int teachCount() const { return (int)fTaught.size(); }
  std::function<void(int k)> onTaught;
  // what the window draws
  double now() const { return fT; }
  double db = -100;
  int sounding() const { return fCur ? fRoot : -1; }  // the sung note, -1 none
  std::deque<SingFrame> trace;                        // the last 4 s (m = 0: no pitch)
  int lastDrum = -1;
  double lastDrumT = -1e9;
  void keyOf(int& root, unsigned& mask) const;        // the key notes snap to; mask 0 = free

 private:
  struct Held { int p; int idx; };                    // idx in notes, -1 not written
  void frame(const SingFrame& f, const SingFeat& ft);
  void drumFrame(const SingFrame& f, const SingFeat& ft);
  void noteOn(int p, double db, double t0);
  void noteOff(double t, bool drop = false);
  int write(int p, double v, double t);
  double beatAt(double t) const { return fBeat - (fT - t) * bpm / 60; }
  double local(double b) const { return b - clipStart + clipOff; }
  std::vector<int> pitches(int p) const;
  void settings();
  bool canWrite() const { return fTake && fBeat == fBeat; }
  struct Ears;                                        // the engine's resampler, pitch tracker and note finder
  std::unique_ptr<Ears> fE;
  double fRate = 48000, fT = 0, fBeat = NAN, fPrevBeat = NAN, fLastV = 0;
  int fSig[6] = {-1};                                 // the settings the note finder runs with
  // beatbox features and their low-pass (4th order at 4 kHz)
  double fA[5] = {}, fB[5] = {}, fS[8] = {}, fPx = 0, fSs = 0, fSdf = 0, fSl = 0;
  int fZc = 0, fN = 0;
  std::vector<double> fHist;
  std::vector<SingFeat> fHit;
  double fHitDb = -100, fHitT = 0, fLastHit = -1e9;
  std::vector<std::pair<int, double>> fDrumOff;       // pitch, when it ends
  bool fCur = false, fTake = false, fWrap = false, fMeasuring = false;
  int fRoot = 60;
  std::vector<Held> fHeld;
  std::vector<double> fCal;
  int fTeach = -1;
  std::vector<SingFeat> fTaught;
  std::vector<std::vector<SingFrame>> fParts;         // the take, a new part each time the song loops back
};

}  // namespace fn::pr
