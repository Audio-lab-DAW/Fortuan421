// Fortuan Native (task RECB): takes in the song (the old app's take lanes, tasks LT H22, FT-F7a and FT-F7b). A track keeps
// what was recorded over the same place in t.tk (pianoroll/extras.h Takes; one set, or a list of sets for several places)
// and shows a lane per take ("tk:<k>" in t.lanes). It plays the comp: ordinary clips tagged with c.ltTk (the set),
// c.ltPass (the take) and c.ltD (start minus offset as made: tells a moved comp). Export, freeze and the engine see clips.
// Edits made to comp clips go back into their take before the comp changes, so comping loses nothing.
#pragma once
#include <string>
#include <vector>

#include "pianoroll/extras.h"
#include "song/song.h"

namespace fn::takes {

struct NewTake {
  double a = 0, b = 0;            // song beats it covers
  std::vector<fm::Value> clips;   // as in the song (starts in song beats)
};

std::vector<pr::Takes> of(const song::Song& s, int track);  // the track's sets, where their comps are now
// the audio or note clips recorded over older ones become takes of one set; the newest full one plays. Returns how many
// takes the set has, 0 when nothing was there and the single recording stayed (or was placed as) an ordinary clip
int add(song::Song& s, int track, const std::vector<NewTake>& in, const char* label, const std::string& dropClip = "");
// an audio recording just placed as a clip: its loop passes, or itself over older audio, become takes
int recorded(song::Song& s, int track, const std::string& clipId, bool loop, double loopA, double loopB, const char* label);
bool stacks(const song::Song& s, int track, double a, double b, bool notes);  // there is something under a..b to keep as a take
// the comp plays take k over song beats a..b
bool use(song::Song& s, int track, const std::string& set, int k, double a = -1e9, double b = 1e9);
// over song beats a..b the comp plays the take in the lane below (d 1) or above (-1) the one it plays there now, round and
// round. 0 = no takes there, else the new take's number (its place in the names); of = how many takes the set has
int step(song::Song& s, int track, double a, double b, int d, int* of = nullptr);
bool flatten(song::Song& s, int track);                                       // keep the comp, drop the takes
bool drop(song::Song& s, int track, const std::string& set, int k);           // delete one take (another fills its parts)
bool shown(const song::Song& s, int track);
bool show(song::Song& s, int track, bool on);                                 // the lanes only

}  // namespace fn::takes
