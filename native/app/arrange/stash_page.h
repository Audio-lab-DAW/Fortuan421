// Fortuan Native: the Browser's Stash tab: clips kept out of the song, saved with it (song::Song::shelf). Each is drawn as the
// arrangement draws it, with its length, its track and the bar it stood at under it. A click plays it, a double-click puts it at
// the playhead, a drag puts it on a track. How clips come in, and where a dragged one lands: core/app_stash.cpp.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "devices/browse_part.h"
#include "core/ui/view.h"
#include "core/ui/widgets.h"
#include "devices/browser_list.h"
#include "song/song.h"

namespace fn::ui {

class ArrangeScreen;
class StashGrid;

class StashPage : public View {
 public:
  explicit StashPage(ArrangeScreen* s);
  ~StashPage() override;
  std::function<void(const std::string& id, int phase, SkPoint win, bool keep)> onDrag;  // 1 it moves, 2 let go, 3 given up; keep = a copy stays

  void shown();                                    // the tab comes up
  void songChanged();                              // another song, or an edit: read again when the Stash is not the same
  TextField* searchField() const { return fSearch; }
  void setQuery(const std::string& q);
  void setLook(const dev::BrowseLook& l);          // the Browser's view (devices/browse_look.h): tiles, larger ones, or a List
  void setSlim(bool on);                           // the Browser is the narrow panel beside the song
  dev::ViewSwitch* viewSwitch() const { return fSwitch; }

  // ---- what the menu and the keys do
  void listen(const std::string& id);              // the same one again = stop
  void stopListening();
  const std::string& listening() const;
  void toPlayhead(const std::string& id);
  void putBack(const std::string& id);
  void rename(const std::string& id);
  void remove(const std::string& id);              // "" = all of them
  void select(const std::string& id);
  const std::string& selected() const;

  // ---- for tests
  std::vector<std::string> ids() const;            // as shown, with the search
  SkRect tileRect(const std::string& id) const;    // window points
  std::string line(const std::string& id) const;   // the words under it

  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  std::string describe() const override { return "stash"; }

 private:
  void status();
  ArrangeScreen* fS;
  View* fBar = nullptr;
  dev::BrowseLook fLook;
  bool fSlim = false;
  TextField* fSearch;
  Label* fStatus;
  Button* fEmpty;
  dev::ViewSwitch* fSwitch;
  dev::TableHead* fHead;
  dev::ListHead* fPartHead;
  bool fShut = false;  // folded to its heading
  ScrollView* fScroll;
  StashGrid* fGrid;
};

}  // namespace fn::ui
