// Fortuan Native (task NUI stage 9): the device browser drawer (instruments | effects).
// It slides up from behind the devices: modes Instruments and Effects (Samples and Chord sets are their own drawers,
// Ilja 17 Dec, task BTS), a search field, the groups in their colours on the left and cards on the right. Each card is the
// device's own picture as a thumbnail. Click selects and shows what it is; double-click or Add puts it on the selected
// track at once, also while playing (live add). "Cards" grows the drawer to the full window.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "devices/catalog.h"

namespace fn::dev {

class DeviceCard : public ui::View {
 public:
  DeviceCard(const DeviceDef& d, float w, float h);
  const DeviceDef& def() const { return fD; }
  bool selected = false;
  bool was = false;  // Change: the device that was there before
  std::function<void(DeviceCard*, int clicks)> onClick;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string describe() const override { return fD.name; }

 private:
  const DeviceDef& fD;
  DeviceState fS;
};

class BrowserDrawer : public ui::View {
 public:
  BrowserDrawer();
  void setMode(bool inst);
  bool instMode() const { return fInst; }
  // task NGP samples: a Samples tab whose page is given by the app (samples/views.h SampleBrowser, compact)
  void setSamplesView(std::unique_ptr<ui::View> v);
  void showSamples();
  bool samplesMode() const { return fSamplesOn; }
  void setQuery(const std::string& q);
  void setGroup(const std::string& g);  // "" = all
  void setCards(bool full);              // Cards: the whole window
  bool cards() const { return fCards; }
  const DeviceDef* selection() const { return fSel; }
  std::vector<DeviceCard*> visibleCards() const;
  std::function<void(const DeviceDef&)> onAdd;   // live add onto the selected track
  std::function<void(bool full)> onCards;          // the screen grows / shrinks the drawer
  std::function<void()> onClose;
  // Change (the devices' rail button): one click or an arrow key hands the device to onPick at once, a double-click, Enter or
  // Keep to onAdd; `was` is the type that was there. "" = the plain browser again
  void setChanging(const std::string& was);
  bool changing() const { return !fWas.empty(); }
  std::function<void(const DeviceDef&)> onPick;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  std::string describe() const override { return "browser"; }

 private:
  void rebuild();
  void select(DeviceCard* c);
  void step(int dx, int dy);  // the nearest card that way
  std::string fWas;
  ui::Button* fBAdd = nullptr;
  void info();
  bool fInst = false, fCards = false;
  std::string fQuery, fGroup;
  const DeviceDef* fSel = nullptr;
  ui::Button *fBInst, *fBFx, *fBCards, *fBSamples = nullptr;
  View *fBar = nullptr, *fBody = nullptr, *fSamples = nullptr;
  bool fSamplesOn = false;
  ui::TextField* fSearch;
  View *fGroups, *fGrid;
  ui::ScrollView* fScroll;
  ui::Label* fInfo;
  std::vector<DeviceCard*> fCardsV;
};

}  // namespace fn::dev
