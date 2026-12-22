// Fortuan Native: new songs. The five built-in templates (Ilja's layouts of 10 Dec 2026: named and coloured tracks, groups,
// returns with their sends, a master chain), your own ones (Save as template…), the one New starts with, and "Start me a
// loop" (drums, bass and chords from the Generate code, one undo step).
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "ai/generate.h"
#include "value.h"

namespace fn {
class AppCore;
namespace song { class Song; }
namespace tpl {

extern const char* const kMine;  // a template key that starts with this is one of your own: the rest is its file

// a new song's value for a built-in template: beat band song voice mix, "" = the plain start song
fm::Value builtin(const std::string& key, double bpm);

// a new song with only plain tracks, coloured one after the other
fm::Value empty(double bpm, int audio, int inst, const std::function<std::string(int)>& colour);

// every text in `v` that is the id of one of `from`'s sounds (a Sampler's sample): that sound goes into `to`
bool copySounds(const song::Song& from, song::Song& to, const fm::Value& v, std::string& err);

// what the New project window asks for
struct NewSong {
  std::string key, name;  // template ("" = Empty)
  double bpm = 120;
  int audio = 1, inst = 1, colour = 0;  // Empty only
};

struct LoopOpts {
  std::string genre;  // "" = by the tempo
  ai::MusicKey key;
  int bars = 4;
  uint32_t seed = 1;
};
std::string genreFor(double bpm);
// "Start me a loop": drums, bass and chords as new tracks from the bar the playhead is in, looped; one undo step. What
// happened, in words.
std::string startLoop(AppCore& app, LoopOpts o);

void install(AppCore& app);  // the commands and the start screen's list

}  // namespace tpl
}  // namespace fn
