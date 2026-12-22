// Fortuan Native: the Controllers window, with everything the old app's Controllers page had: MIDI learn, how new links behave, the
// last message, every device with its switches, the list of links with a filter, and all options of the chosen link.
#pragma once
#include <map>
#include <string>

#include "core/ui/widgets.h"

namespace fn::ctl {

class Controllers;
struct Mapping;

class CtlPanel : public ui::Box {
 public:
  explicit CtlPanel(Controllers& c);
  ~CtlPanel() override;
  std::string describe() const override { return "Controllers"; }
  void changed();  // devices or links changed: built again on the next frame (the click that asked may be on a row about to go)
  void wake(double now) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;  // drag it by any empty place
  bool key(const KeyEvent& e) override;  // Esc stops "set up by moving"
  void select(const std::string& mappingId) { fSel = mappingId; changed(); }

  // what it shows now (tests)
  std::string lastLine() const { return fLast ? fLast->text() : ""; }
  std::string guideLine() const { return fGuide; }
  std::string haltLine() const { return fHalt; }
  int shown() const { return fShown; }
  bool detailsOpen() const { return fRange != nullptr; }

 private:
  void rebuild();
  void devices();
  void templates();
  void links();
  void details(const Mapping& m);
  void showLast();
  bool shows(const Mapping& m) const;
  ui::Button* menuButton(ui::View* row, const std::string& text, std::function<std::vector<ui::MenuItem>()> items);
  // a change made with this window's own fields: the list is not built again under the hand
  void edit(const std::string& id, const std::function<void(Mapping&)>& f);
  Controllers& fC;
  std::string fSel, fShow;  // fShow: "" all, "p" this project, "g" every project, else a device
  ui::Label *fLast = nullptr, *fRange = nullptr;
  std::string fHalt, fGuide;
  std::map<std::string, std::string> fTpl;  // the template chosen per device
  std::string fSaving;                      // the device whose links get a name now
  int fShown = 0;
  float fScroll = 0;
  ui::ScrollView *fList = nullptr, *fBody = nullptr;
  ui::View* fIn = nullptr;  // the scrolling part's content
  bool fToEnd = false;
  bool fStale = false, fHeard = false, fOwn = false, fDrag = false;
  SkPoint fDown{0, 0};
};

}  // namespace fn::ctl
