// Fortuan Native: MIDI clips split into one track per voice (number 41 of the shortcuts list, 24 Dec 2026): chords by voice,
// from the highest note to the lowest, a drum clip by drum. The new tracks lie below with a copy of the instrument.
#pragma once
#include <string>
#include <vector>

#include "song/song.h"

namespace fn::song {

struct VoiceSplit {
  bool drums = false;   // one track per drum (per key) instead of per voice
  int voices = 0;       // how many voices; 0 = as many as sound at once
  bool remove = false;  // the clips go; else they stay, muted
};

constexpr int kMostVoices = 6, kMostDrums = 32;

// How many of these notes sound at once at most (1..kMostVoices). Notes that only just overlap, as in legato, do not count.
int voicesIn(const std::vector<Song::ENote>& ns);
// The voice of each note: 0 the highest .. n - 1 the lowest. The top note of what sounds is in the first voice, the lowest in the
// last, those between move as little as they can; a note that rings on keeps its voice.
std::vector<int> voicesOf(const std::vector<Song::ENote>& ns, int n);
std::string voiceName(int i, int n);  // High, Middle, Low

// What a split of these clips makes, track by track: the source track and the names of the new ones, from the top
struct VoicePlan {
  struct One {
    int track = -1;
    std::vector<std::string> clips, names;
    std::vector<int> pitch;  // by drum: the key of each new track
  };
  std::vector<One> of;
  int clips = 0, tracks = 0;
  int most = 1;         // the most voices any of them has
  bool frozen = false;  // some lie on a frozen track and were left out
  bool many = false;    // more keys than a split makes tracks of
};
VoicePlan voicePlan(const Song& s, const std::vector<std::string>& ids, const VoiceSplit& how);
bool drumClips(const Song& s, const std::vector<std::string>& ids);  // all of them lie on drum tracks

}  // namespace fn::song
