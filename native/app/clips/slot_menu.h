// Fortuan Native: the rules of a slot (what a click does, when it starts, what comes after, its length) as menu rows. The Clips
// view and the loop dock show the same slots, so both build their menus from here.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "song/song.h"

namespace fn::ui {

struct ClipsHost;

const char* quantLabel(double q);                          // the launch quantise in words
std::string barsLabel(const song::Song& s, double beats);  // "2 bars", or beats when it is no whole bar

// submenus: A click on it, When it starts, Launch quantise, After it has played, Otherwise, Loop length
std::vector<MenuItem> slotRules(ClipsHost* h, const std::string& track, const std::string& scene, std::function<void()> changed);

// the slot copied onto the Live page (track "" = the whole scene), with a notice
void slotToLive(ClipsHost* h, const std::string& track, const std::string& scene);

}  // namespace fn::ui
