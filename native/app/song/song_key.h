// Fortuan Native: the whole song to another key (number 36 of the shortcuts list, 24 Dec 2026). Every note of the tracks that
// take part moves by the same number of half steps, wherever it is kept (clips, their versions and takes, step clips, the
// Clips view, the Live pages, the clip dock, archived tracks), and with them the chord lane, the song's key, and the devices of
// those tracks that hold a key of their own. Drums, casts and slices stay: there a note is a sound, not a pitch.
#pragma once
#include <map>
#include <set>
#include <string>

#include "value.h"

namespace fn::song {
class Song;

// Why a track does not take part unless it is ticked: "" = it moves. offer = it can be ticked.
struct KeyStay {
  std::string why;
  bool offer = true;
};
KeyStay keyStay(const fm::Value& track);
// Groups, returns and buses have no notes; an audio track without a clip has nothing to move.
bool keyTrack(const fm::Value& track);

// How far everything was moved so far: the song and each track count their half steps ("kmv"), so a drag, a tick and Undo
// always know where they are, and a note is never rounded or cut off on the way.
int keyMoved(const fm::Value& songOrTrack);

// The room these tracks have from where they are now: no note leaves 0..127, no audio clip its 24 half steps.
struct KeyRoom {
  int lo = -127, hi = 127;
  std::string low, high;  // the track that ends the room there
};
KeyRoom keyRoom(const Song& s, const std::set<std::string>& tracks);
}  // namespace fn::song
