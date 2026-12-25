// Fortuan Native: your own track presets: a whole track without its clips (instrument, effects, mixer settings), a
// group with its tracks. Each one is a small .421 song in <library>/Tracks/ (core/library.h), so its samples travel with it and the
// file can be given to someone else.
#pragma once
#include <functional>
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
// <library>/Channels/. The instrument, the clips, the volume and the output stay out of it.
bool saveChannel(const song::Song& s, int track, const std::string& file, std::string& err);
// onto those tracks of the open song: their effects are replaced, the sends go to the returns of the same name; one undo
// step. How many tracks got it, 0 + err = none
int applyChannel(song::Song& into, const std::vector<int>& tracks, const std::string& file, const std::string& tempDir, std::string& err);

void applyTo(AppCore& app, int track, const std::string& name);  // the channel preset onto that track (all selected ones when it is one of them)

// ---- a chain of devices (Ilja, 24 Dec 2026): some of a track's devices with their settings, sounds and the modulators that
// move them, always as one group named like the file. track -1 = the Master; ids: the effects', "inst" = the instrument
bool saveChain(const song::Song& s, int track, const std::vector<std::string>& ids, const std::string& name, const std::string& file, std::string& err);
// onto a track, in front of the effect `before` ("" = the end); one with an instrument takes the place of the track's own.
// One undo step; ids: the devices as they are in the song now
bool addChain(song::Song& into, int track, const std::string& file, const std::string& before, const std::string& tempDir, std::vector<std::string>& ids, std::string& err);

std::string safeName(std::string s);  // as it can be a file's name on every computer, "" = nothing is left

// asks for a name, then writes a file of the library; one that is there already is only replaced after a yes
void ask(AppCore& app, const std::string& title, const std::string& first, const std::string& folder, std::function<bool(const std::string& file, std::string& err)> write);
void drop(AppCore& app, const std::string& path, std::function<void()> then = {});  // deletes one after a yes

void install(AppCore& app);
// the "Track presets" menu for a track (-1 = only the ones to add)
void trackMenu(AppCore& app, int track, float x, float y);
}  // namespace trackpresets
}  // namespace fn
