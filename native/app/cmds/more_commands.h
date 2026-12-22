// Fortuan Native (task NGP3, 21 Dec 2026): the commands of the parity list that had no entry in the native command
// registry (/mnt/project-files/cpp-ui/parity-command-gaps.md). Each one runs a feature the native app already has
// (arrangement, song layer, devices dock, piano roll, launcher, Mixer, files, frame) or a small one written here
// (time edits, groups, metronome click, tap tempo, MIDI import, settings and theme files). Ids stay the page's.
// A command whose feature is not in the native app yet is NOT registered (no empty entries): see docs/native-ui/last-gaps.md.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "edits.h"
#include "song/tempo.h"
#include "value.h"

namespace fn {
class AppCore;
namespace cmds {

// Registers every command below that the registry does not have yet (an id another part registered is left alone),
// then puts their shortcuts on the window. Call once, at the end of AppCore's constructor.
void installMoreCommands(AppCore& app);

// the ids this file can register (tests compare them with the parity list)
const std::vector<std::string>& moreCommandIds();

// helpers the tests call directly
// a new track with instrument `type` (catalog id) after the selected track; returns its index (-1 = unknown type)
// `more` completes the track before it goes into the song (name, clips), so it stays one undo step
int addInstrumentTrack(AppCore& app, const std::string& type, const char* label = "Add an instrument track", const std::function<void(fm::Value&)>& more = {});
int addInstrumentTrack(AppCore& app, const std::string& type, const fm::Value& inst);  // with these settings (a preset)
// new tracks under all others, outside any group (the menu under the last track)
int addAudioTrackAtEnd(AppCore& app);
int addInstrumentTrackAtEnd(AppCore& app, const std::string& type);
// effect `type` at the end of track t's chain; false = unknown type or not a track that takes effects
bool addEffect(AppCore& app, int track, const std::string& type);
// the metronome click list for the engine's 'click' command: beats 0..end, accent on each bar (4/4)
std::string clickLine(double endBeat, double gain, const song::TempoMap* tempo = nullptr, const song::SigMap* sigs = nullptr);

}  // namespace cmds
}  // namespace fn
