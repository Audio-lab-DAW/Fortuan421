// Fortuan Native (task NUI stage 12): the live arpeggiator behind the Push's Repeat button (task PRP). Held notes are
// played in a style at a rate; while the song plays the steps follow the song's beat, when stopped a free clock at the
// song tempo. Stepped from the frame clock: due() says when the next note starts or ends, step(now) plays what is due.
// Notes go to Model::note on the track they were held on, so they sound and record like played notes.
#pragma once
#include <functional>
#include <string>
#include <vector>

namespace fn::ctl {

class Model;

class Arp {
 public:
  enum Style { Up, Down, UpDown, Random, Played, Chord, kStyles };
  enum Mode { Notes, NotesStrum, Strum, kModes };  // Strum = a held pad's chord once (played by the Push), the arpeggiator rests
  static const char* styleName(int s);
  static const char* modeName(int m);
  static const char* rateName(int r);  // 0 1/4 ... 7 1/32t
  static double rateBeats(int r);

  struct Set {
    int style = Up, rate = 4, octaves = 1;  // rate 4 = 1/16
    float gate = 0.5f, swing = 0;           // gate share of a step; swing 0..0.5 delays every 2nd step
    bool hold = false;                      // notes keep going after the pads are let go (until a new chord)
    int vel = 0;                            // 0 as played, else fixed velocity 1..127
    int strum = 0;                          // ms between the notes of a strum, 5..250
    int mode = Notes, lastStrum = NotesStrum;  // lastStrum = what the Strum knob brings back
  };
  Set set;
  bool on = false;

  explicit Arp(Model& m) : fM(m) {}
  void setOn(bool o, double now);
  void press(int track, int pitch, float vel, double now);
  void release(int track, int pitch);
  void allOff();
  void step(double now);
  double due() const;  // -1 nothing to do
  int sounding() const { return fNow; }  // pitch playing now (-1)
  bool active() const { return on && !fHeld.empty(); }
  void setHold(bool h);                  // off: notes kept without a pad end now
  void setMode(int m);
  void turnStrum(int dir);               // Off, 5 ... 250 ms; from Off the last strum mode comes back
  // what sounded last, for the pad lights: a new `count` = new notes, lit for `flashSec`
  const std::vector<int>& last() const { return fLast; }
  unsigned count() const { return fCount; }
  double flashSec() const { return fFlashSec; }

 private:
  struct Held { int track, pitch; float vel; int pads; };  // pads = how many of them hold it (chords share notes)
  struct Event { double at; int pitch; bool on; };         // a strum's notes, each with its own start and end
  double beatAt(double now) const;
  double stepStart(long n) const;
  bool strums() const { return set.mode == NotesStrum && set.strum > 0; }
  void strumStep(double now, bool newStep, double gateSec);
  void heard(std::vector<int> notes, double sec);
  std::vector<int> order() const;
  Model& fM;
  std::vector<Held> fHeld;
  bool fLatched = false;  // hold: the held list is kept after release
  int fPressed = 0;       // pads down now
  long fStep = -1;        // last step played
  double fT0 = 0, fB0 = 0;  // free clock: time and beat at start
  int fNow = -1, fNowTrack = -1;
  double fOffAt = -1, fNextAt = -1;
  unsigned fRand = 12345;
  std::vector<int> fChord;  // Chord style and strums: notes sounding together
  std::vector<Event> fStrum;
  double fStrumEnd = -1;    // a strum plays all its notes before the next one starts
  long fStrums = 0;         // strums since the first pad: up and down take turns
  bool fStrumming = false;
  std::vector<int> fLast;
  unsigned fCount = 0;
  double fFlashSec = 0;
};

}  // namespace fn::ctl
