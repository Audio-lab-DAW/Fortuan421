// Fortuan Native: Tips, the small song every tip is shown on (see stage.h): eight bars with two recordings, two instruments and
// a group, made here from nothing.
#pragma once
#include <cstddef>
#include <memory>

namespace fn::song { class Song; }

namespace fn::tips {
enum DemoTrack { kDrums = 0, kVocal, kGuitar, kBass, kChords };
std::unique_ptr<song::Song> demoSong();  // its tracks
void fillDemo(song::Song& s);            // its clips: once the song is open, for recordings need its folder
size_t demoSteps();  // its undo steps when it is ready: a tip goes back to there
}  // namespace fn::tips
