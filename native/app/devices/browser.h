// Fortuan Native (task NUI stage 9): the device browser drawer (instruments | effects).
// It slides up from behind the devices: modes Instruments and Effects (Samples and Chord sets are their own drawers,
// Ilja 17 Dec, task BTS), a search field and an overview of every device: columns of groups, each device a small picture
// with its name (Ilja 22 Dec: everything in view, smaller pictures). Click selects and shows what it is; double-click or
// Add puts it on the selected track at once, also while playing (live add). "Cards" = big pictures over the whole window.
// setAsk(true) = "+ Instrument" asks for the new track's instrument first.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "devices/catalog.h"

namespace fn::dev {

class DeviceCard : public ui::View {
 public:
  DeviceCard(const DeviceDef& d, float w, float h, bool row = false);  // row = small picture + name, as wide as its column
  const DeviceDef& def() const { return fD; }
  bool selected = false;
  bool was = false;  // Change: the device that was there before
  bool fav = false;
  std::function<void(DeviceCard*, int clicks)> onClick;
  std::function<void(DeviceCard*)> onStar;  // the star at its right end: a favourite or not
  SkRect star() const;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string describe() const override { return fD.name; }

 private:
  const DeviceDef& fD;
  DeviceState fS;
  bool fRow;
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
  void clearSearch();                    // a freshly opened browser shows everything (setMode draws it)
  void setGroup(const std::string& g);  // "" = all
  void setCards(bool full);              // Cards: the whole window
  bool cards() const { return fCards; }
  void setAsk(bool newTrack);            // choosing the instrument of a new track: only instruments, Add track, Cancel
  bool asking() const { return fAskOn; }
  // favourites and the devices added last: "fx:duck inst:saw ..." (recents newest first), kept by the app
  void setMarks(const std::string& favourites, const std::string& recents);
  std::function<void(const std::string& favourites, const std::string& recents)> saveMarks;
  void used(const DeviceDef& d);
  void setFavourite(const DeviceDef& d, bool on);
  bool favourite(const DeviceDef& d) const;
  enum Only { All, Favourites, Recents, Plugins };  // Plugins: only the plug-ins of this computer
  void setOnly(Only o);  // the three buttons beside the search; the one that is on again = everything
  Only only() const { return fOnly; }
  const DeviceDef* selection() const { return fSel; }
  std::vector<DeviceCard*> visibleCards() const;
  std::function<void(const DeviceDef&)> onAdd;   // live add onto the selected track
  std::function<void(bool full)> onCards;          // the screen grows / shrinks the drawer
  std::function<void(float h)> onHeight;           // the height the overview wants (0 = Cards)
  std::function<float()> onRoom;                   // the most the overview can get
  std::function<void()> onClose;
  std::function<void()> onScan;                    // looks for plug-ins (nothing found yet)
  std::function<std::string()> scanText;           // what the running look is at; empty = none runs
  void scanMoved() { if (fOnly == Plugins && fCardsV.empty()) { fRebuild = true; wakeAt(now()); } }
  // Change (the devices' rail button): one click or an arrow key hands the device to onPick at once, a double-click, Enter or
  // Keep to onAdd; `was` is the type that was there. "" = the plain browser again
  void setChanging(const std::string& was);
  bool changing() const { return !fWas.empty(); }
  std::function<void(const DeviceDef&)> onPick;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool key(const KeyEvent& e) override;
  void wake(double now) override;
  bool canFocus() const override { return true; }
  std::string describe() const override { return "browser"; }

 private:
  void rebuild();
  void select(DeviceCard* c);
  void addSelected();
  void lightOnly();
  void otherKind(bool found);  // a search in Instruments that names effects says so (and the other way round), with the way there
  std::vector<std::string> fFav, fRecent;
  Only fOnly = All;
  ui::Button *fBFav = nullptr, *fBRecent = nullptr, *fBPlug = nullptr;
  uint64_t fPlugV = 0;                  // the plug-in list the cards were made from
  bool fGoOther = false;
  bool fInst = false, fCards = false, fAskOn = false, fRebuild = false;
  std::string fQuery, fGroup, fGroupNext;
  SkSize fFit{0, 0};                    // the window size the columns were made for
  float fRowH = 30, fListH = 270;
  void step(int dx, int dy);  // the nearest card that way
  std::string fWas;
  void info();
  const DeviceDef* fSel = nullptr;
  ui::Button *fBInst, *fBFx, *fBCards, *fBSamples = nullptr, *fBAdd, *fBClose;
  ui::Label* fAsk;
  View *fBar = nullptr, *fBody = nullptr, *fSamples = nullptr;
  bool fSamplesOn = false;
  ui::TextField* fSearch;
  View* fGrid;
  ui::ScrollView* fScroll;
  ui::Label* fInfo;
  std::vector<DeviceCard*> fCardsV;
};

}  // namespace fn::dev
