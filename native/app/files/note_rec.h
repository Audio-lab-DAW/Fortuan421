// Fortuan Native (task RECB): notes played while recording, and how they land in the song. Fed by the same path as the
// Capture ring (midiwin::Hub::onNote): MIDI keyboards, the Push, the keyboard piano and Chord Match.
//  - a note goes into the MIDI clip under its start; where there is none a clip is made (whole bars, or the loop), and one
//    recording goes on in one clip;
//  - with the loop on, the notes of a pass are written before the next one starts (overdub: every pass is added);
//  - everything one recording writes is one undo step.
// No window, no engine: beats come in, the song changes.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "pianoroll/note_ops.h"
#include "song/song.h"

namespace fn::files {

struct RecNote {
  std::string track;
  int p = 60;
  double v = 0.8;
  double s = 0, e = 0;  // song beats
  int pass = 0;         // the loop's pass it started in
  bool open = true;     // still held
  std::vector<std::pair<double, float>> bend, press, slide;  // of an MPE finger: song beat, semitones or 0..1
};

class NoteRec {
 public:
  bool lanes = false;          // passes and recordings over older notes become takes (arrange/takes.h), not overdub
  bool quantize = false;       // new notes snap by the Quantize window's settings (Back to played timing undoes it)
  pr::QOpts q;
  double snap = 0.25;

  void begin(double from, bool loop, double a, double b);
  void punch(double a, double b);  // after begin(): only what is played in a..b counts
  void noteOn(const std::string& track, int p, double v, double beat, int pass);
  void noteOff(const std::string& track, int p, double beat, int pass);
  void expr(const std::string& track, int p, char kind, double v, double beat, int pass);  // the held note was bent ('b'), pressed ('p') or slid along its pad ('s')
  bool pending() const;        // finished notes that are not in the song yet
  // writes the finished notes (final: the held ones too, ended at beat/pass); returns the ids of the tracks that changed
  std::vector<std::string> write(song::Song& s, bool final = false, double beat = 0, int pass = 0);
  // the undo step of this recording: call before other changes that belong to it (the audio takes), then finish()
  void joinUndo(song::Song& s);
  void wrote(song::Song& s);   // after such a change
  void finish(song::Song& s, const std::string& label);
  const std::vector<RecNote>& notes() const { return fNotes; }  // not in the song yet (drawn over the timeline)
  double from() const { return fFrom; }
  // clips this recording made are as long as a..b when nothing is in the way (a recording with a fixed length)
  void fitClips(song::Song& s, double a, double b);
  int written() const { return fWritten; }
  int takes() const { return fTakes; }                          // the most takes a track has after this recording (0 = none made)

 private:
  bool writeTakes(song::Song& s, int track, std::vector<RecNote>& list, double end, int pass);
  std::string clipFor(song::Song& s, int track, double beat);
  std::vector<RecNote> fNotes;
  std::map<std::string, std::string> fClip;  // track id -> the clip this recording made
  double fFrom = 0, fA = 0, fB = 0;
  bool fLoop = false, fPunch = false;
  double fIn = 0, fOut = 0;
  int fWritten = 0, fTakes = 0;
  bool fMine = false;          // the newest undo step is this recording's
  uint64_t fSeq = 0;
  size_t fUndo0 = 0;
};

}  // namespace fn::files
