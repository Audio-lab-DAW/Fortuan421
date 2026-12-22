// Fortuan Native: the "Add automation" list (the web app's task AAP). The + at the top right of a track's lanes opens it: every
// control of the track that can have a lane, searchable, the most likely ones first. Nothing runs until it is opened.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "arrange/arrange.h"

namespace fn::ui {

struct LaneChoice {
  std::string key, pid;        // the lane's key; the knob id ("" = a clip envelope)
  std::string dev, name, why;  // its device, its name, why it is suggested
  double score = 0;
  int points = 0;
  bool on = false;             // its lane is open
};
// every control of the track, in chain order, scored
std::vector<LaneChoice> laneChoices(ArrangeScreen* s, int track);
// what the list shows for a search ("" = Suggested, then every control by device). A row without a choice is a heading
struct LaneRow { int choice = -1; std::string head, sub; };
std::vector<LaneRow> laneRows(const std::vector<LaneChoice>& c, const std::string& search);

// "you often automate this": generic knob names with a count, kept in the settings as text ("name=count;...", newest last)
class LaneHistory {
 public:
  void read(const std::string& s);
  std::string text() const;
  int count(const std::string& name) const;
  void add(const std::string& name);

 private:
  std::vector<std::pair<std::string, int>> fAll;
};

View* openLaneList(ArrangeScreen* s, int track, SkPoint topRight);  // topRight: where its top right corner goes

}  // namespace fn::ui
