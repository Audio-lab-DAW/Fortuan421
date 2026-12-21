// Fortuan Native (task NUI stage 9): device changes into the song (one undo step per change; a dial drag is one step).
#include "edits.h"
#include "song/song.h"

namespace fn::song {

bool Song::setTrackDevices(int track, const char* key, fm::Value v, bool live) {
  if (track < 0 || track >= (int)tracks.size()) return false;
  std::string k(key);
  const char* label = k == "inst" ? "Change instrument" : k == "mods" ? "Change modulators" : "Change effects";
  fm::Tx t = tx(label, live);
  t.set({fm::Seg::key(fm::key("tracks")), fm::Seg::idx((uint32_t)track), fm::Seg::key(fm::key(key))}, std::move(v));
  return done(t, live);
}

}  // namespace fn::song
