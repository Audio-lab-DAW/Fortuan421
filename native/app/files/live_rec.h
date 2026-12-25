// Fortuan Native: recording while Live plays (Ilja, 25 Dec 2026, extras LX2 and LX3; docs/native-ui/live-engine.md, "Recording").
// Two things, which can run at the same time:
//  - a take: what you hear, the parts as you play them, becomes a new song (song/live_log.h, song/live_take.h);
//  - layers: what you play on the armed tracks goes into the part that plays. Every round is a layer: notes are added to the clip,
//    a sound becomes a take on top of the older ones. Each layer is one undo step.
// Record (record.cpp) comes here while Live is on. No timer of its own: the same wake of the window's frame clock, 20 times a second.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "files/note_rec.h"
#include "include/core/SkRect.h"
#include "song/live_take.h"
#include "value.h"

class SkCanvas;
namespace fn::ui { class ArrangeScreen; class Window; }
namespace fn::frame { struct Json; class AppFrame; }

namespace fn::files {

class FileServices;

class LiveRecorder {
 public:
  LiveRecorder(FileServices& f, ui::Window& win, frame::AppFrame& frame, ui::ArrangeScreen& arr);
  ~LiveRecorder();
  bool on() const { return fTake || fLayers || fStarting || fEnding; }
  bool takes() const { return fTake; }
  bool layers() const { return fLayers; }
  void toggle();         // Record while Live is on: the setting live.recordTo says what it does; it ends whatever runs
  void toggleTake();     // what you hear becomes a new song
  void toggleLayers();   // what you play goes into the part
  void keep();           // a song of what was played since Play, without having pressed Record
  void stop();           // everything ends; the takes are placed
  void discard();        // the same without the new song; layers stay, Undo takes them away
  bool note(const std::string& track, int p, double v, bool on, double beat);  // true = it was for this
  void tick();           // 20 times a second while on()
  bool from(double& beat) const;                 // where the red part of the playhead's line begins
  void draw(SkCanvas* c, const SkRect& area) const;
  std::function<std::string(fm::Value song)> onTake;  // a finished take: it gets a tab of its own; returns its name, "" = it could not be kept

 private:
  struct Note { std::string track; int p = 60; double v = 0.8, t0 = 0, t1 = -1; };  // ticks; t1 < 0: still held
  struct Round {                                 // one round of a part, or of the part a track is held in
    std::string held;                            // that track, "" = the part that plays
    double t0 = 0, t1 = 0;                       // ticks; t1 = its end, known when it is over
    double a = 0, b = 0, la = 0, lb = 0;         // the part in song beats and on the engine's line
    std::string part;
    bool early = false, counted = false;         // its layer was written before it ended, so that the next round has it from the first beat
    uint64_t seq = 0;                            // the song's state after that
    std::vector<std::string> bufs;               // its sounds then
    double due = 0;                              // over: written at this time (the last sound is still on its way in)
    int tries = 0;
  };
  struct Slice { std::string track, flac, err; std::vector<float> L, R; double sr = 48000, t0 = 0; bool heard = false, late = false; };
  struct Job;                                    // sound read and packed on another thread
  void begin(bool take, bool layers);
  void go();
  void ended();
  void pump();                                   // the next round that waits; when it ends and none does: the end
  void repaint();
  void finishTake(const std::vector<Slice>& own);
  void rounds();
  Round now(const std::string& held) const;
  void write(Round r, bool last);
  void place(Round r, bool last, std::vector<Slice>& in);
  void read(const frame::Json& takes, double t0, double t1, std::function<void(std::vector<Slice>&)> done);
  double tickNow() const;
  double fileStart(const std::string& path, double beat, double frames, double rate);  // the tick of a file's first frame
  double perTick(double rate) const;             // frames a tick
  bool song() const;                             // the song it began in is still the one on screen
  void changed();                                // a take or a layer began or ended: the screen hears of it
  double seconds() const;                        // how long the take is
  std::vector<std::string> tracksOf(const std::vector<std::string>& in, const std::string& held) const;
  FileServices& fF;
  ui::Window& fWin;
  frame::AppFrame& fFrame;
  ui::ArrangeScreen& fArr;
  bool fTake = false, fLayers = false, fStarting = false, fEnding = false, fSound = false, fOwn = false;  // fSound: the input records; fOwn: what you play goes into the take
  bool fHeard = false;                           // it played since
  double fT0 = -1, fFrom = -1, fT1 = -1;         // the take's and the layers' first tick (-1 = where Live's log begins), the end
  std::vector<std::string> fAudio, fNotes;       // the tracks
  std::vector<Note> fPlayed;
  std::set<std::string> fFill;                   // the knobs the Fill holds
  std::map<std::string, Round> fRound;           // what goes round now, by held track
  std::map<std::string, double> fDrawn;          // how far each track's picture reaches
  std::vector<Round> fOver;                      // rounds that wait to be written
  std::map<std::string, double> fStart;          // files
  std::shared_ptr<Job> fJob;
  void* fSong = nullptr;
  int fCount = 0;
  std::set<std::string> fParts;                  // names of the parts that got a layer
  std::string fErr, fFinal;                      // fFinal: the recording's answer once it has ended
  bool fStopInput = false, fDrop = false;        // the input still has to end; the new song is thrown away
  bool fBusy = false;                            // a round is on its way into the song
  std::vector<Slice> fOwnSound;
};

}  // namespace fn::files
