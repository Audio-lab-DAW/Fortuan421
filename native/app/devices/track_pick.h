// Fortuan Native: choosing another track as a source (a device's sidechain, a modulator), and reading who listens to whom.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "value.h"

namespace fn::dev {

// The menu rows of a track picker: "Its own sound" (pick("")), then every other track with a tick on the current one.
// A source that is no longer in the song shows as a missing track. noLoops leaves out the tracks that `self` plays into
// (its group, its returns, tracks that already listen to it): listening to them would close a circle.
std::vector<ui::MenuItem> trackPickItems(const fm::Value& tracks, const std::string& self, const std::string& current,
                                         std::function<void(std::string trackId)> pick, bool noLoops = false);
std::string trackName(const fm::Value& tracks, const std::string& id);  // "" = not in the song
// The rows of a "notes from" picker (Keystone's Track, Notes from on the Comb and the physical instruments): "No track"
// (pick("")), then every track that plays notes, with a tick on the current one. `self` is left out ("" leaves none out).
std::vector<ui::MenuItem> noteTrackItems(const fm::Value& tracks, const std::string& self, const std::string& current,
                                         std::function<void(std::string trackId)> pick);

// effects that can listen to another track: p.sc = {src, tap} (tap "fx": after the source's effects, before its fader)
bool hasSidechain(const std::string& type);
// the track an effect entry of t.fx listens to ("" = its own sound, or it is no such device)
std::string sidechainOf(const fm::Value& fx);
// the track that is picked for a device, also while it plays no part: a Volume Shaper that starts on the bar lines remembers
// it (p.src0), and one that starts on a track's notes does not listen to its sound (sidechainOf is "" then)
std::string triggerOf(const fm::Value& fx);
// the track that most likely should start a curve: a "ghost" track, else the kick; "" = none. notes: it must play notes
std::string likelyTrigger(const fm::Value& tracks, const std::string& self, bool notes);
// the track a curve starts from when the start is set to notes or to hits: `now` if it can be that, else the likely one;
// by notes a track may start on its own, and does when there is no likely one
std::string triggerFor(const fm::Value& tracks, const std::string& self, const std::string& now, bool notes);
// the pitches a track's clips hold, lowest first, each with its name (a Drum kit's pad, else the note)
std::vector<std::pair<int, std::string>> notesOf(const fm::Value& tracks, const std::string& id);
// the tracks a track's switched-on effects listen to, each once
std::vector<std::string> sidechainsOf(const fm::Value& track);

// the sound of `from` reaches `to` already (output, sends, sidechains): `from` listening to `to` would close a circle
bool feeds(const fm::Value& tracks, const std::string& from, const std::string& to);
// the effect entry with this track as its source ("" = its own sound); also the mark on the Sidechain pump effect
fm::Value withSidechain(const fm::Value& fx, const std::string& src);

}  // namespace fn::dev
