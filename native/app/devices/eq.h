// Fortuan Native: the Pro EQ's graph (the web app's vizEQ2 and its analyser, tasks EQS S2 and S3): the live spectrum before
// and after the EQ, every band's own curve, the sum, the dots, and what the pointer does with them.
//   - The spectrum comes from 421Thalamus (its 'eqspec' reports, about 30 a second) only while a panel shows it.
//   - Drawing rules (docs/perf/cpu-rules.md): no timer. The picture is redrawn when a report came, at most 30 times a second,
//     and rests once the spectrum has fallen away. The band curves are worked out again only when a band changed.
#pragma once
#include <array>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "devices/catalog.h"
#include "include/core/SkPoint.h"
#include "include/core/SkRect.h"

class SkCanvas;

namespace fn::dev {
struct PicArgs;

// The analyser's settings, kept in the song with the EQ (p.eqs = {sp, res, tilt, rng, pk}, the web app's keys)
struct EqDisplay {
  std::string speed = "m", res = "m", peak = "off";  // s m f v, l m h x, off hold freeze
  double tilt = 4.5;
  int range = 90;
  static EqDisplay of(const DeviceState& s);
};

inline bool eqHasGain(const Band& b) { return b.t == "peaking" || b.t == "lowshelf" || b.t == "highshelf" || b.t == "tilt"; }
inline bool eqIsPass(const Band& b) { return b.t == "highpass" || b.t == "lowpass"; }

class EqGraph {
 public:
  static constexpr int P = 200;                 // points of a spectrum, 10 Hz to 22 kHz
  static constexpr float kFloor = -200;
  std::set<int> sel;                            // the selected bands
  int hover = -1;                               // the band under the pointer
  float hoverX = -1;                            // the pointer over the empty graph, -1 = away
  std::optional<SkRect> box;                    // the box that selects

  // a report: dB per point; moves = how far the reacting bands move now (dB by band; empty = as before)
  void put(const std::vector<float>& post, const std::vector<float>& pre, const std::vector<float>& moves, double now);
  bool step(const DeviceState& s, double now);  // the motion up to now; true while something still moves
  bool shows() const { return fShows; }         // some of the spectrum is still over the bottom
  bool fed(double now) const { return now - fAt < 0.35; }
  void resetPeak() { fPeak.fill(kFloor); }
  float levelAt(double hz) const;               // the drawn level (tests)
  float peakAt(double hz) const;
  float moveOf(int band) const { return band >= 0 && band < (int)fMoves.size() ? fMoves[band] : 0; }

  void draw(SkCanvas* c, const SkRect& in, const PicArgs& a);
  SkPoint dot(const SkRect& in, const DeviceState& s, int band) const;
  int hit(const SkRect& in, const DeviceState& s, SkPoint p) const;  // the band whose dot is there, -1 = none

 private:
  using Curve = std::array<float, P>;
  struct Trace { Curve from, to, now; double at = -1e9, gap = 0.033; bool has = false; };
  void target(Trace& t, const std::vector<float>& db, const std::string& res, double now);
  bool move(Trace& t, double dt, const EqDisplay& d, bool stale, double now, bool peak);
  void curves(const SkRect& in, const DeviceState& s);
  Trace fPost, fPre;
  std::vector<float> fMoves;
  Curve fPeak;
  double fAt = -1e9, fLast = -1;
  std::string fRes = "m";
  bool fShows = false, fPeakOn = false, fInit = false;
  std::string fKey;                             // what the curves below were made for
  std::vector<std::vector<float>> fBand;        // dB per band and point (empty = off)
  std::vector<float> fSum;
};

double eqScale(const DeviceState& s);           // the Scale dial, 1 = 100 %
double eqAutoGain(const DeviceState& s);        // what Auto adds, dB (as 421Thalamus works it out)
std::string eqBandText(const Band& b);          // "Bell · 1.00 kHz B5 · +3.0 dB · Q 1.00"
std::string eqHzText(double hz);
std::string eqNoteName(double hz);

}  // namespace fn::dev
