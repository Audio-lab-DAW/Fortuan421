// Fortuan Native (task NGP clipfx): Slice & Rearrange (the page's task CSL, c.cd.sl): cut points, play order, shuffle,
// the render (stage 30) and "To drum pads".
#pragma once
#include <string>
#include <vector>

#include "clipfx/audio.h"
#include "clipfx/settings.h"
#include "value.h"

namespace fn::clipfx {

constexpr int kMaxSlices = 32;

// the slices of a clip's audio: start frames (first = 0), at most 32. hits = loud starts; grid = every gr beats; bars = every n bars
std::vector<size_t> sliceCuts(const Buf& a, const SliceSet& s, double secondsPerBeat);
std::vector<size_t> sliceCuts(const Buf& a, const ClipJob& j);  // the clip's own set, on the song's beats and bars
// frames of slice i ([cuts[i], next or end))
inline size_t sliceLen(const std::vector<size_t>& cuts, size_t total, int i) {
  if (i < 0 || i >= (int)cuts.size()) return 0;
  return (i + 1 < (int)cuts.size() ? cuts[i + 1] : total) - cuts[i];
}
// the play order made whole for n slices: missing slots play their own slice, extra ones are dropped
std::vector<SlicePad> playOrder(const SliceSet& s, int n);
// a shuffle: each slot swaps with a random other with probability amt (seeded, so the same seed gives the same order)
std::vector<SlicePad> shuffled(const std::vector<SlicePad>& p, int seed, double amt);
// true when the order changes nothing (stage not active)
bool plainOrder(const std::vector<SlicePad>& p);
// the stage: pieces laid end to end in play order (1 ms fade in, 4 ms fade out), cut to the input's length
void renderSlices(Buf& a, const SliceSet& s, double secondsPerBeat);
void renderSlices(Buf& a, const ClipJob& j);

// "To drum pads": a new drum track (the page's ftSlMake 'pads'): one pad per slice (first 16, type 'smp' on the clip's
// buffer, s/e in seconds of the recording) and a MIDI clip that plays them in the play order (note 36 + pad).
fm::Value drumPadsTrack(const ClipJob& j, const std::vector<size_t>& cuts, size_t total, double sr, const std::string& color);

}  // namespace fn::clipfx
