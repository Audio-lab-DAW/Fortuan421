// Fortuan Native: the user's library (Ilja, 24 Dec 2026): everything they saved to use again, in one folder a person can find,
// copy to another computer or give away, and in one tab of the Browser.
//   <library>/Device chains/   some devices of a track, saved with the floppy disk of a group
//   <library>/Tracks/          whole tracks without their clips
//   <library>/Channels/        a channel's effects, sends and pan
// The folder is Music/Fortuan/User Library (Host::libraryDir). Each thing is a small .421 song with its sounds inside, so a
// file put there by hand is in the library too. The user's presets of single devices stay in the app's settings
// (devices/own_presets.h); the Browser's Library tab shows them with the rest.
#pragma once
#include <string>

namespace fn {
class AppCore;
namespace library {

enum Kind { Chains, Tracks, Channels };
std::string folder(AppCore& app, Kind k);
std::string keyOf(Kind k, const std::string& name);  // what its star and tags are kept under (devices/tags.h)
void saved(AppCore& app, const std::string& file);   // it is new or replaced: a note with the way there, the open tab shows it
void moved(AppCore& app, const std::string& from, const std::string& to);  // "" = deleted
void install(AppCore& app);

}  // namespace library
}  // namespace fn
