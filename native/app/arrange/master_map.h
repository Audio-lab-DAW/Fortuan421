// Fortuan Native (task RST-A): the Master row's picture, as in the web app: a loudness map (K-weighted momentary loudness on a
// fixed scale, -48 to 0 LUFS), a waveform, a colour waveform (low, mid, high) or an outline.
// One cell per quarter beat. A cell shows an instant estimate from the clips (dim), what was heard while the song played, or
// the measurement of an offline render ("Re-analyse now"). A measured cell follows an edit by how much its estimate moved.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/ui/view.h"
#include "song/engine.h"
#include "song/song.h"

namespace fn::ui {

class MasterMap {
 public:
  enum View { Loud, Wave, Color, Outline, ViewCount };
  static constexpr int kPerBeat = 4;
  static const char* key(int view);      // "loud", "wave", "color", "outline" (the web's UI.mapView)
  static const char* label(int view);
  static int fromKey(const std::string& k);

  struct Cell { float mn = 0, mx = 0, lo = 0, mid = 0, hi = 0, ms = 0, pk = 0; };  // before the master's gain
  enum State : uint8_t { Estimated, Heard, Measured };

  int view = Loud;
  bool beats = true;                     // the beat and bar lines

  void reset();                          // another song
  void clearHeard();                     // forgets what playing drew ("Clear live loudness")
  bool update(const song::Song& s);      // follows the song; true when the picture changed
  // while playing: the master's meter at this beat; returns the first and last cell that changed (last < first: none)
  std::pair<int, int> heard(double beat, const song::Meter& m, double masterGain);
  void stopped() { fLast = -1; }
  void measured(std::vector<Cell> cells);
  // reads a render of the whole song (runs on its own thread: it touches nothing but its arguments)
  static std::vector<Cell> analyse(const std::string& wav, const song::TempoMap& tempo, double bpm, int cells, double masterGain);

  int cells() const { return (int)fShow.size(); }
  float lufs(int cell) const { return cell >= 0 && cell < (int)fLu.size() ? fLu[cell] : -120; }  // before the master's gain
  const Cell& cell(int i) const { return fShow[i]; }
  State state(int i) const { return (State)fSt[i]; }
  int count(State s) const;

  // the lane: `row` in the timeline's points, beat x0 at the left edge, clip = what is being redrawn
  void paint(SkCanvas* c, const Ctx& x, const SkRect& row, const SkRect& clip, const song::Song& s, double x0, double ppb, double masterGain, bool rendering) const;

  // the loudness alone, for the song overview: bars on a plain row; x0 = where beat 0 is, points
  void paintSimple(SkCanvas* c, const SkRect& row, const SkRect& clip, float x0, double ppb, double masterGain) const;

 private:
  void estimate(const song::Song& s, std::vector<Cell>& e, std::vector<float>& amp) const;
  void refresh(int a, int b);            // fShow and fLu from the estimate and the measurements
  std::vector<Cell> fEst, fGot, fShow;
  std::vector<float> fAmp, fAmpGot, fLu;  // the estimate's level now, and when the cell was measured
  std::vector<uint8_t> fSt;
  uint64_t fSig = 0;
  double fBpm = 0;
  int fLast = -1;                        // the cell heard last
};

double masterGainOf(const song::Song& s);  // the master fader with the engine's headroom (0 = off)

}  // namespace fn::ui
