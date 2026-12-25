// Fortuan Native (task NUI stage 14): notifications. One gate in front of Window::notify (the page's NTQ rules, Ilja 15 Dec:
// "too many notifications"): errors and results show; tips show once; quiet ones go only to the bell list. A list of the
// last 100 notices (the bell), and every shown notice is also announced to the screen reader hook.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "frame/store.h"

namespace fn::frame {

class Notices {
 public:
  enum Mode { Auto, Loud, Quiet, Once };
  struct Entry { std::string text; int kind; bool shown; double time; };
  Notices(ui::Window& w, Prefs& p) : fWin(w), fPrefs(p) {}
  // true = a card was shown
  bool post(const std::string& text, int kind = 0, Mode m = Auto);
  const std::vector<Entry>& history() const { return fHist; }
  int unread() const { return fUnread; }
  void clear() { fHist.clear(); fUnread = 0; }
  void heard(const std::string& text, int kind);  // a card was shown: a warning or an error joins the list
  bool urgent() const { return fUrgent; }         // one that must not be missed came, and the list was not opened since
  std::function<void(const std::string&)> announce;  // screen reader (platform layer)
  ui::View* openList(SkPoint at = {0, 0});  // 0, 0 = under its button; the bell: every notice, newest first, filter by kind

 private:
  ui::Window& fWin;
  Prefs& fPrefs;
  std::vector<Entry> fHist;
  std::vector<std::string> fSeen;
  int fUnread = 0;
  bool fUrgent = false;
};

// Accessibility basics: the tree a platform bridge (NSAccessibility, UI Automation) walks, built from the view tree's
// describe() strings and focusability; nothing is stored, it is read when asked.
struct AccessNode {
  std::string label;
  bool focusable = false, focused = false, modal = false;
  SkRect rect;  // window points
};
std::vector<AccessNode> accessTree(ui::Window& w);
// Keyboard order check: how many focusable views exist and whether each one can be reached with Tab.
int focusableCount(ui::Window& w);

}  // namespace fn::frame
