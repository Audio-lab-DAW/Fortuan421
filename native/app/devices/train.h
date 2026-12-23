// Fortuan Native: Cortex's Train page, what it shows and what its controls ask for. ai/train.cpp fills it, devices/train_box.cpp
// draws it. One training at a time for the whole app, so every Cortex shows the same page. Not in the song.
#pragma once
#include <string>
#include <utility>
#include <vector>

namespace fn::dev {

struct TrainLive {
  struct Take { std::string name, tip; };
  std::vector<Take> takes;   // the recordings it learns from
  std::string name;          // of the new model
  int minutes = 10;
  std::string like = "talk";
  bool busy = false;         // downloading, getting ready, waiting or training: only Stop and Listen now work
  bool ending = false;       // Stop was pressed
  bool canHear = false;      // there is a first version to listen to
  float part = 0;            // 0..1
  bool bad = false;          // the line says what went wrong
  std::string line;
};

// what a take is most like: which starter sound the training starts from (the helper's --like)
inline const std::vector<std::pair<std::string, std::string>>& trainLikes() {
  static const std::vector<std::pair<std::string, std::string>> k = {
      {"talk", "A voice"}, {"drone", "Held notes"}, {"swell", "Slow swells, pads"}, {"beam", "Bright leads"}, {"saw", "Brass, reeds"}, {"psyb", "A bass"}};
  return k;
}
inline const std::vector<int>& trainMinutes() { static const std::vector<int> k = {5, 10, 20, 30, 60}; return k; }

// AddFiles opens the file dialog; AddSong's text is the id of the song's own audio; Remove's is the take's number
enum class TrainAsk { AddFiles, AddSong, Remove, Name, Minutes, Like, Start, Stop, Hear };

}  // namespace fn::dev
