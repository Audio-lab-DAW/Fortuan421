// Fortuan Native (task RST-B): the Controls page of the Workshop: every button of the bars can be hidden, renamed and moved
// (Settings > Layout > Top bar and transport bar, or right-click a button > Customise). The page (settings_tools.cpp) only draws the list;
// who owns the buttons (arrange/controls.cpp) fills this in.
#pragma once
#include <functional>
#include <string>
#include <vector>

namespace fn::frame {

struct ControlRow {
  std::string id, name, bar;  // "transport.loop", "Loop button", "Transport bar"
  std::string shown;          // its new name ("" = its own)
  bool hidden = false, moved = false;
  bool off = false;  // as built it is not on the bar
  bool keep = false;          // Fortuan always shows it
  bool rename = true;
  bool extra = false;         // added by the user: it can be taken away again
  bool group = false;         // several buttons that move together
  bool first = false, last = false;  // nothing before / after it to change places with
  int island = -1;            // a part of the transport bar: 0 left, 1 centre, 2 right island. Its buttons: -1
  bool changed() const { return hidden != off || moved || !shown.empty(); }
};
struct ControlsApi {
  std::function<std::vector<ControlRow>()> rows;  // in the order they stand on the screen
  std::function<void(const std::string& id, bool hide)> hide;
  std::function<void(const std::string& id)> rename;       // asks for the name
  std::function<void(const std::string& id, int dir)> move;  // -1 earlier, 1 later
  std::function<void(const std::string& id, int island)> island;  // to the end of that island of the transport bar
  std::function<void(const std::string& id)> reset;
  std::function<void()> resetAll;
  struct Kind { std::string id, name, hint; };
  std::vector<Kind> kinds;    // the extra parts the transport bar can get
  std::function<void(const std::string& kind)> add;
  std::function<void(const std::string& id)> remove;
  std::function<void(std::function<void(const std::string& id)>)> pick;  // click one on the screen; Escape gives ""
};
ControlsApi& controlsApi();

}  // namespace fn::frame
