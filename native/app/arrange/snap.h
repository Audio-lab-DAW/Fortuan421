// Fortuan Native (task W1-C): the arrangement's one snap setting, as in the web app: the choices, their words in the Grid
// button, in the menu and in Settings.
#pragma once
#include <string>
#include <vector>

namespace fn::ui {

struct SnapChoice {
  const char* id;      // the setting's value (Prefs "arrange.snap")
  const char* menu;
  const char* button;  // on the Grid button
  double beats;        // 0 = off, -1 = follows the zoom, -2 = one sample at the song's tempo
};
const std::vector<SnapChoice>& snapChoices();
const SnapChoice& snapChoice(const std::string& id);  // also knows "Off" and "1 bar"; anything else = the adaptive grid

struct SnapOptions {
  bool edges = false;       // clip edges and the loop pull (8 points)
  bool relative = false;    // moved clips keep their offset from the grid
  bool dots = true;         // automation dots snap too
  bool sixteenths = true;   // the finest grid lines
  std::string outside = "fade";  // the grid after the song's end: fade hatch dots bars cross none
};
const std::vector<std::pair<std::string, std::string>>& outsideStyles();

}  // namespace fn::ui
