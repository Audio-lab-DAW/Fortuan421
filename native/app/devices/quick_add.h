// Fortuan Native: the quick add window (Ilja's pick BR7, 25 Dec 2026): a small search right where a device is wanted. It opens
// at the pointer from "+ Add effect", from a "+" between two devices, from a double-click on the devices' empty room, under the
// tracks and on an instrument track without an instrument. Typing narrows the list, the first one is marked, Enter adds it and
// the window is gone; Escape or a press beside it drops it. The whole Browser stays one click away, with the words typed so far.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "devices/browser_list.h"

namespace fn::dev {

class QuickAdd : public ui::View {
 public:
  using Find = std::function<std::vector<BrowseList::Section>(const std::string& words)>;
  // hint: what the empty search field says ("Add an effect to Bass")
  QuickAdd(const std::string& hint, Find find, std::function<uint64_t()> picsVersion);
  ~QuickAdd() override;
  std::function<void(const DeviceDef& d, const std::string& preset)> onPick;  // the window is closing already
  std::function<void(const std::string& words)> onWhole;                     // "Open the whole Browser"
  const std::shared_ptr<int> here = std::make_shared<int>(0);  // lives as long as this window
  std::function<void()> onGone;                                              // closed, whatever the way
  ui::TextField* searchField() const { return fSearch; }
  BrowseList* list() const { return fList; }
  void setQuery(const std::string& words);
  void step(int d);   // the arrows: another one is marked
  void use(int row);  // adds it; -1 = the marked one
  void close();
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool key(const KeyEvent& e) override;
  float cornerRadius() const override { return ui::windowCorner(); }
  std::string describe() const override { return "quick add"; }
  static constexpr float kW = 304, kH = 316;

 private:
  void fill();
  void gone();
  Find fFind;
  ItemPics fPics;
  ui::TextField* fSearch;
  ui::ScrollView* fScroll;
  BrowseList* fList;
  ui::Label* fNone;
};

}  // namespace fn::dev
