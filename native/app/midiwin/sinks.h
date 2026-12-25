// Fortuan Native (task NGP, worker midiwin): where Capture and Chord Match plug into the rest of the app.
//  - Note source: whoever receives played notes (MIDI input, keyboard piano, the Push's note pads; devices stage 1055 and
//    controllers stage 1053) calls midiwin::Hub::noteOn / noteOff / control (midiwin.h). Nothing else is needed.
//  - Note sink: "place these notes as a MIDI clip on track T at beat B". SongSink does it on today's song::Song (a pasted
//    clip value, one undo step); the piano roll stage (PR 1058) can wrap it to open the new clip.
//  - Pad sink: ChordMatch -> 8x8 pad colours + notes out (chordmatch.h, PadSink); the Push profile of the controllers stage
//    implements it; the window has its own.
#pragma once
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "midiwin/capture.h"
#include "midiwin/chordmatch.h"

namespace fn::song { class Song; }

namespace fn::midiwin {

class NoteSink {
 public:
  virtual ~NoteSink() = default;
  virtual int trackCount() const = 0;
  virtual std::string trackId(int i) const = 0;
  virtual std::string trackName(int i) const = 0;
  virtual uint32_t trackColor(int i) const { (void)i; return 0; }  // ARGB, 0 = none
  virtual bool canHoldNotes(int i) const = 0;  // an instrument track
  virtual int selectedTrack() const = 0;       // -1 none
  virtual double playhead() const = 0;         // beats
  virtual double bpm() const = 0;              // at the playhead
  virtual const song::SigMap* sigs() const { return nullptr; }  // the song's bars (null = 4/4)
  virtual bool songRunning() const { return false; }
  virtual bool blank() const { return false; }  // task CPT: no clip anywhere and one tempo: the song can take a played tempo
  // the song beat heard `age` seconds ago, NaN = the song stands; pass = the loop's pass by then
  virtual double heard(double age, int* pass) const { (void)age; if (pass) *pass = 0; return songRunning() ? playhead() : NAN; }
  // places the clip; returns the new clip id ("" = could not). With c.setBpm the song takes that tempo in the same step.
  virtual std::string place(int track, double beat, const CapturedClip& c) = 0;
  int indexOf(const std::string& id) const {
    for (int i = 0; i < trackCount(); ++i) if (trackId(i) == id) return i;
    return -1;
  }
  // the track a capture goes to: the one it was played on (if it holds notes), else the selected one, else the first that can
  int targetFor(const std::string& playedOn) const;
};

// over today's song model; the callbacks come from the arrangement screen (null-safe)
class SongSink : public NoteSink {
 public:
  std::function<song::Song*()> song;
  std::function<double()> beat;          // the playhead
  std::function<bool()> running;
  std::function<double(double age, int* pass)> heardAt;
  std::function<int()> selected;
  std::function<void()> edited;          // redraw + reload the engine after the change
  int trackCount() const override;
  std::string trackId(int i) const override;
  std::string trackName(int i) const override;
  uint32_t trackColor(int i) const override;
  bool canHoldNotes(int i) const override;
  int selectedTrack() const override { return selected ? selected() : -1; }
  double playhead() const override { return beat ? beat() : 0; }
  double bpm() const override;
  const song::SigMap* sigs() const override;
  bool songRunning() const override { return running && running(); }
  bool blank() const override;
  double heard(double age, int* pass) const override { return heardAt ? heardAt(age, pass) : NoteSink::heard(age, pass); }
  std::string place(int track, double beat, const CapturedClip& c) override;
};

// ---- the chord lane (the page's S.chords) in the song value: read, and write as one undo step
std::vector<LaneChord> readChordLane(const song::Song& s);
bool writeChordLane(song::Song& s, const std::vector<LaneChord>& lane, const char* label = "Edit the chord lane");

}  // namespace fn::midiwin
