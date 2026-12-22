// Fortuan Native: the recordings an own preset needs (a Sampler's sample). Each preset that has some keeps them in one
// small .421 file in <settings>/preset-sounds, so the preset sounds the same in every song.
#pragma once
#include <string>

#include "value.h"

namespace fn::song { class Song; }
namespace fn::presetsounds {

// v = the device's song value. Its sounds go into a new file under names of their own, and v names those.
// Returns the file's name, "" = v uses none (or, with err set, they could not be kept: v stays as it was).
std::string keep(const std::string& dir, const song::Song& song, bool inst, fm::Value& v, std::string& err);
// the sounds of a preset go into the song (the ones it already has stay)
bool bring(const std::string& dir, const std::string& file, song::Song& song, std::string& err);
void drop(const std::string& dir, const std::string& file);

}  // namespace fn::presetsounds
