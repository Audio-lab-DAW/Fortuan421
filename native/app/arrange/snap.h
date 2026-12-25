// Fortuan Native (task W1-C): the arrangement's one snap setting, as in the web app: the choices, their words in the Grid
// button, in the menu and in Settings.
#pragma once
#include <string>
#include <vector>

#include "arrange/smart_snap.h"

namespace fn::ui {

struct SnapChoice {
  const char* id;      // the setting's value (Prefs "arrange.snap")
  const char* menu;
  const char* button;  // on the Grid button
  double beats;        // 0 = off, -1 = Smart, -2 = one sample at the song's tempo
};
const std::vector<SnapChoice>& snapChoices();
const SnapChoice& snapChoice(const std::string& id);  // also knows "Off" and "1 bar"; anything else = Smart

struct SnapOptions {
  // with a chosen step (1/4, 1 bar, ...)
  bool edges = false;       // clip edges and the loop pull (8 points)
  bool relative = false;    // moved clips keep their offset from the grid
  bool dots = true;         // automation dots snap too
  bool sixteenths = true;   // the finest grid lines
  std::string outside = "fade";  // the grid after the song's end: fade hatch dots bars cross none
  // Smart: what holds beside the grid
  bool clips = true;        // the edges of the clips in view
  bool places = true;       // the playhead, the loop, markers and sections
  bool hit = true;          // a recording's first hit after silence goes onto the lines
  bool keep = true;         // a clip a little off the grid keeps its timing
  bool guides = true;       // a thin line to what it holds to
};
const std::vector<std::pair<std::string, std::string>>& outsideStyles();

}  // namespace fn::ui
