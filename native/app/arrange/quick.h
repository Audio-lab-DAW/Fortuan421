// Fortuan Native: what the arrangement keeps for the moves that last as long as a key or the mouse is held (arrange/quick.cpp):
// hearing one clip alone, scrubbing, the zoom box, the number of a chop. The keys themselves: ease/holds.cpp.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "song/song.h"

namespace fn::ui {

// One clip alone, for as long as the mouse holds it. The song is never changed: 421Thalamus gets a scene with only that clip
// (Song::hearClip), and the song's own scene again after it.
struct HearOne {
  std::string id;          // "" = nothing is held
  double at = 0, end = 0;  // where it plays from, and the clip's end
  double back = 0;         // the playhead before
  bool was = false;        // the song played: it goes on from there
  bool sent = false;       // it was told to play
  bool settle = false;     // let go: the playhead stays at `back` until the engine has stopped
  bool resume = false;     // play on as soon as the song's scene is back
};

// The song's own sound around the playhead, rendered in the background a stretch at a time while the hand scrubs
struct ScrubSound {
  bool on = false;
  fm::Value of;                            // the song it was made from
  double a = 0, b = 0;                     // the beats it covers
  std::shared_ptr<const std::vector<float>> L, R;
  double rate = 48000;
  double beat = 0;                         // where the hand is
  bool busy = false, told = false;
  double again = 0;                        // the engine was not free: ask once more then
  int refused = 0;
  std::shared_ptr<int> job;                // answers of an earlier hand are thrown away
};

}  // namespace fn::ui
