// Fortuan Native (task EASE, 22 Dec 2026): what makes the app easier to use and belongs to no single screen.
//   keys.cpp   the one key table of a fresh install (Ilja: one key per job) and the commands that only existed as keys;
//              the palette's finders: tracks, sections, clips, devices, samples, settings; docs/commands.md from the registry
// Everything runs through the one command registry (frame/commands.h); no second list of keys or commands.
#pragma once
#include <string>

namespace fn {
class AppCore;
namespace frame { class Registry; }
namespace ease {

// call after every other part registered its commands and before workshop::install (own keys win over this table)
void installKeys(AppCore& app);
// docs/commands.md: every command by group with its key and where the key works
std::string commandsMarkdown(const frame::Registry& r);

}  // namespace ease
}  // namespace fn
