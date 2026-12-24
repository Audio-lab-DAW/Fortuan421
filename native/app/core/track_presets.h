// Fortuan Native: your own track presets: a whole track without its clips (instrument, effects, mixer settings), a
// group with its tracks. Each one is a small .421 song in <settings>/presets/tracks/, so its samples travel with it and the
// file can be given to someone else.
#pragma once
#include <string>
#include <vector>

#include "value.h"

namespace fn {
class AppCore;
namespace song { class Song; }
namespace trackpresets {

// the text values of `v` (at any depth) that are ids in `map` (old, new), also inside keys like "p:t:<id>:vol"; names stay
fm::Value reId(const fm::Value& v, const std::vector<std::pair<std::string, std::string>>& map);
// tracks[track] (a group: with its tracks) without clips into a preset file; its samples go in too
bool saveTrack(const song::Song& s, int track, const std::string& file, std::string& err);
// the preset's tracks with new ids, their samples added to `into`; sends go to the returns of the same name
std::vector<fm::Value> loadTracks(song::Song& into, const std::string& file, const std::string& tempDir, std::string& err);

// tracks of another song with their clips, devices and automation, new ids, their samples added to `into`.
// only = their ids (a group brings its tracks), none = every track. Audio that is not warped keeps its length in seconds
// when the two songs differ in tempo.
std::vector<fm::Value> loadSongTracks(song::Song& into, const std::string& file, const std::vector<std::string>& only, const std::string& tempDir, std::string& err);
// those tracks into the open song before track `at` (-1 = under the selected track; returns go to the other returns);
// one undo step. How many tracks came, 0 + err = none
int addFromSong(AppCore& app, const std::string& file, const std::vector<std::string>& only, int at, std::string& err);

// the preset's tracks into the open song, under the selected track; one undo step
void add(AppCore& app, const std::string& file);

// your own channel presets (the Mixer's ⚙ menu > Channel presets; the menu of a channel): a channel's effects, sends and pan, in
// <settings>/presets/channels/. The instrument, the clips, the volume and the output stay out of it.
bool saveChannel(const song::Song& s, int track, const std::string& file, std::string& err);
// onto those tracks of the open song: their effects are replaced, the sends go to the returns of the same name; one undo
// step. How many tracks got it, 0 + err = none
int applyChannel(song::Song& into, const std::vector<int>& tracks, const std::string& file, const std::string& tempDir, std::string& err);

void install(AppCore& app);
// the "Track presets" menu for a track (-1 = only the ones to add)
void trackMenu(AppCore& app, int track, float x, float y);
}  // namespace trackpresets
}  // namespace fn
