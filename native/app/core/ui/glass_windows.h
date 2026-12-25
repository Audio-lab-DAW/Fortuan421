// Full glass windows (Ilja, 25 Dec 2026): Settings > Look > Theme > Glass has one tick for every window of the app, a tick for
// each group of them, and three big ones: Everything glass, A reasonable amount, All off (the standard). This file is the
// list of the windows; glass_windows.cpp holds the list and how a window (class Window) keeps the picture its glass shows.
//   - A window gets its id from the name on its pill (addWinTab), or names it itself: View::setGlass("mixer").
//   - Its setting is "glass.<id>". ui::fullGlass(id) says whether it is on.
//   - A window that is glass paints everything but its body: winBody() and Box leave it out by themselves (glassBody); a
//     window that fills its body in another colour asks glassBody first.
//   - All glass windows show one shared picture: the app without any of them, a third of the size and soft. A change behind
//     them renews it at most about 30 times a second (small changes 8 times), and nothing runs while nothing changes.
// The note editor has its own finer glass (Window::Sheet, pianoroll/window_host.cpp): "notes" only says how much of it.
#pragma once
#include <string>
#include <vector>

namespace fn::ui {

struct GlassWindow {
  const char* id;
  const char* name;
  const char* pills;   // how the names on its pill begin, with | between; "" = it names itself
  bool some;           // in "A reasonable amount"
};
struct GlassGroup {
  const char* name;
  std::vector<GlassWindow> windows;
};
const std::vector<GlassGroup>& glassGroups();
std::string glassIdOf(const std::string& pill);  // "" = no window of the list

bool fullGlass(const std::string& id);
void setFullGlass(const std::string& id, bool on);
bool anyFullGlass();  // besides the note editor's

}  // namespace fn::ui
