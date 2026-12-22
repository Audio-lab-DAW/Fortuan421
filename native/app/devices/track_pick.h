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

// effects that can listen to another track: p.sc = {src, tap} (tap "fx": after the source's effects, before its fader)
bool hasSidechain(const std::string& type);
// the track an effect entry of t.fx listens to ("" = its own sound, or it is no such device)
std::string sidechainOf(const fm::Value& fx);
// the tracks a track's switched-on effects listen to, each once
std::vector<std::string> sidechainsOf(const fm::Value& track);

}  // namespace fn::dev
