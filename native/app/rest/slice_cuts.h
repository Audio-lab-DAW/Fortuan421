// Fortuan Native: cutting an audio clip into slices: the cut points (hits, the beat grid, equal parts, or set by hand), a slice to
// hear, and the slices on a Drum kit or a Sampler. Used by the Slice window and by the Slices mode inside the clip.
#pragma once
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "clipfx/panel.h"
#include "rest/audio_notes.h"
#include "song/song.h"

namespace fn { class AppCore; }

namespace fn::rest {

struct SliceCuts {
  static constexpr size_t kMost = 1024;  // cuts in a clip
  static constexpr size_t kKeys = 128;   // slices on a Sampler, one per key
  bool take(AppCore& app, const std::string& clipId, std::shared_ptr<const clipfx::Buf> b);  // the clip as it is now; the cuts stay for find()
  bool needsHits() const { return mode == "hits" && !heard; }
  static std::vector<double> listen(const clipfx::Buf& b);  // the hits, in seconds of the recording (slow: a worker's job)
  void find();                                             // the cuts from the mode (your edits are replaced)
  double sec(double beat) const;                           // a beat of the clip's own time in seconds of the recording
  double beat(double sec) const;                           // and back, from the clip's start
  std::vector<std::pair<double, double>> slices(size_t most = kMost) const;  // start and end, seconds of the recording; more than most: the shortest are joined
  bool add(double s);
  void hear(AppCore& app, int slice) const;
  std::string make(AppCore& app, bool pads, bool clipToo);  // a new track; says what was made

  std::string id, track, mode = "hits";  // hits | grid | equal
  double grid = .5;                      // beats
  int parts = 8;
  song::Clip clip;
  std::shared_ptr<const clipfx::Buf> buf;
  double spb = .5, f0 = 0, f1 = 1;       // seconds per beat; the used part of the recording
  bool heard = false;
  std::vector<double> cuts, hits;        // cuts: the first is the clip's start
};

fm::Value notesOf(const std::vector<HeardNote>& notes);  // as a clip keeps them

}  // namespace fn::rest
