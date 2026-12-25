// The drawings of the "+ Add effect" strip after a track's last device (Settings > Look > Sketch drawings), and which one a
// track gets. Rules (Ilja, 23 to 25 Dec 2026): one line weight, simple and quiet, always in its true shape, nothing stands on
// top of it. The drawing fits what is played on the track and the sound of the whole song, but never the same one for the same
// device: it is drawn by lot among all that fit, the ones no other track has first. Once a track has one it keeps it, so it
// helps to know the track; only another instrument brings another one. It is a key of the track in the song:
// "sk": {d: id, f: the instrument it was made for, own: true when chosen by hand (then it always stays)}.
#pragma once
#include <functional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"
#include "store.h"
#include "value.h"

namespace fn::dev {
constexpr float kSketchHalf = 11, kSketchHigh = 98;  // the box a drawing is made for: x from -11 to 11, y from 0 down to 98

struct Sketch {
  const char *id, *name, *about;
  char group;        // see sketchGroups()
  const char* tags;  // the sounds it fits, a letter each; a capital = very well
  const char *line, *fill;
  SkPath stroked() const;  // one path, stroked once: lines that cross never look thicker
  SkPath filled() const;
};
// both parts in ink of this strength, the drawing's box at the origin
void drawSketch(SkCanvas* c, const SkPath& line, const SkPath& fill, SkColor ink, float alpha);
const std::vector<Sketch>& allSketches();
const Sketch* findSketch(std::string_view id);
const std::vector<std::pair<char, const char*>>& sketchGroups();
bool sketchHas(const Sketch& s, const std::string& words);  // the picker's search: name, line, group and sounds

inline std::set<std::string> hiddenSketches;  // never given to a track again until brought back (the picker)

const Sketch* trackSketch(const fm::Value& track);  // the one the song holds, or null
fm::Value withSketch(const fm::Value& track, const std::string& id);  // chosen by hand; "" = back to a fitting one
// how well it fits this track, 0 = not at all
float sketchFit(const Sketch& s, const fm::Value& track);
// every track that has a device (or a name that says what it is) and no drawing yet gets one: calls set for each
// again: tracks that get another one although they have one
void dressTracks(const fm::Value& tracks, const std::function<void(size_t track, fm::Value sk)>& set, const std::function<bool(size_t track)>& again = {});
fm::Value dressSong(const fm::Value& song);           // a song that is being opened
void dressSong(fm::Tx& tx, const fm::Value& before);  // with every step (Song's prepare)
// what a row of devices shows: the track's own drawing, or the one it would get; the Master has a steady one. null = none
const Sketch* sketchOf(const fm::Value& tracks, size_t i);
}  // namespace fn::dev
