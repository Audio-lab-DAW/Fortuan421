// Fortuan Native (task NUI stage 9): the Browser, a drawer that slides up from behind the devices.
// Its plain tabs are Instruments, Effects, Presets (every preset of every device in one list) and Samples (Ilja, 23 Dec
// 2026; before that samples had a drawer of their own). Beside them, as round pills in their own colours, the tabs of what the
// user marked: Favourites, and one for each colour tag in use (tags.h). Those hold devices, presets and samples together.
// Instruments and Effects: a search field and an overview of every device: columns of groups, each device a small picture
// with its name (Ilja 22 Dec: everything in view, smaller pictures). Click selects and shows what it is; double-click or
// Add puts it on the selected track at once, also while playing (live add). "Cards" = big pictures over the whole window.
// setAsk(true) = "+ Instrument" asks for the new track's instrument first.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "devices/browser_list.h"
#include "devices/catalog.h"
#include "devices/tags.h"

namespace fn::dev {

class DeviceCard : public ui::View {
 public:
  DeviceCard(const DeviceDef& d, float w, float h, bool row = false);  // row = small picture + name, as wide as its column
  const DeviceDef& def() const { return fD; }
  bool selected = false;
  bool was = false;  // Change: the device that was there before
  bool fav = false;
  int tag = 0;       // its colour (tags.h)
  std::function<void(DeviceCard*, int clicks)> onClick;
  std::function<void(DeviceCard*, int phase, SkPoint win)> onDrag;  // held and moved: 1 it moves, 2 let go
  std::function<void(DeviceCard*)> onStar;  // the star at its right end: a favourite or not
  std::function<void(DeviceCard*, SkPoint at)> onDot, onMenu;  // the dot beside it: its tag; a right-click (window points)
  SkRect star() const;
  SkRect dot() const;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string describe() const override { return fD.name; }

 private:
  const DeviceDef& fD;
  DeviceState fS;
  bool fRow;
  Grab fGrab;
};

// the user's samples as the Browser's favourites and tag tabs need them (given by the app, samples/library.h)
struct BrowserSounds {
  std::function<std::vector<BrowseItem>(bool fav, int tag)> list;  // the favourites, or those with this tag
  std::function<int(bool fav, int tag)> count;
  std::function<void(const std::string& path, bool on)> setFav;
  std::function<void(const std::string& path, int tag)> setTag;
  std::function<void(int tag)> clearTag;                           // off every sample
  std::function<void()> shown;                                     // the Samples tab comes up: marks may have changed
  std::function<void(const std::string& path)> hear, add;          // add: onto the selected track, at the playhead
};

class BrowserDrawer : public ui::View {
 public:
  BrowserDrawer();
  // the tabs: the four plain ones, then the user's own
  enum Tab { Instruments, Effects, Presets, Samples, Favourites, Tagged };
  void showTab(Tab t, int tag = 0);  // tag: which one of Tagged, 1..8
  Tab tab() const { return fTab; }
  int tagShown() const { return fTab == Tagged ? fTag : 0; }
  void setMode(bool inst);
  bool instMode() const { return fInst; }  // instruments (the last ones looked at, in the other tabs)
  bool deviceMode() const { return fTab == Instruments || fTab == Effects; }
  // the Samples tab's page is given by the app (samples/views.h SampleBrowser, compact)
  void setSamplesView(std::unique_ptr<ui::View> v);
  bool hasSamples() const { return fSamples != nullptr; }
  std::pair<Tab, int> lastTab() const { return fLast; }   // the tab the user was at (not while choosing or changing a device)
  void setLastTab(const std::string& s);  // as saveTab gave it
  std::function<void(const std::string&)> saveTab;
  void dropSamplesView();  // the app's shutdown: the page goes before the library it points into
  void showSamples() { showTab(Samples); }
  bool samplesMode() const { return fTab == Samples; }
  // ---- presets and marks
  void setTags(const std::string& json);  // the prefs' browser.tags
  std::function<void(const std::string& json)> saveTags;
  const Tags& tags() const { return fTags; }
  BrowserSounds sounds;
  void marksChanged();                     // samples were marked elsewhere: the tabs' numbers, an open tab
  void ownPresetsChanged() { fAll.clear(); if (!deviceMode()) later(); }
  void presetRenamed(const DeviceDef& d, const std::string& from, const std::string& to);  // one of the user's own; to "" = removed
  // the tags as menu entries, with "New tag" and "No tag"; put(0..8) runs with the choice
  std::vector<ui::MenuItem> tagItems(int now, std::function<void(int)> put);
  std::function<std::vector<std::string>(const DeviceDef&)> ownNames;  // the user's own presets of a device
  std::function<void(const std::string& title, const std::string& first, std::function<void(const std::string&)> done)> askName;
  std::function<void(const DeviceDef&, const std::string& preset)> onAddPreset, onPickPreset;  // as onAdd and onPick
  std::function<void(const DeviceDef&, const std::string& preset)> onHear;  // one click on an instrument's preset
  std::function<void()> onHush;
  void setListen(bool on);                 // one click plays it (kept by the app)
  bool listen() const { return fListen; }
  std::function<void(bool on)> saveListen;
  BrowseList* list() const { return fList; }          // Presets, Favourites, a tag
  FacetList* deviceFilter() const { return fByDev; }
  FacetList* groupFilter() const { return fByGroup; }
  void setKind(int k);                     // Presets: 0 every device, 1 instruments, 2 effects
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
  enum Only { All, Recents, Plugins };  // Plugins: only the plug-ins of this computer
  void setOnly(Only o);  // the two buttons beside the search; the one that is on again = everything
  Only only() const { return fOnly; }
  const DeviceDef* selection() const { return fSel; }
  std::vector<DeviceCard*> visibleCards() const;  // none in the tabs that are lists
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
  // a device or preset is dragged out of the browser: 1 it moves, 2 let go (window points)
  std::function<void(const DeviceDef&, const std::string& preset, int phase, SkPoint win)> onDrag;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool key(const KeyEvent& e) override;
  void wake(double now) override;
  bool canFocus() const override { return true; }
  std::string describe() const override { return "browser"; }

 private:
  void rebuild();
  void drag(const DeviceDef& d, const std::string& preset, int phase, SkPoint win);
  bool fHeld = false;  // while something is dragged out of it the cards stay
  void later() { fRebuild = true; wakeAt(now()); }  // after this click: what was clicked is about to go
  void rebuildList();
  void makePresets();
  void lightTabs();
  void kinds();
  void tagMenu(int tag, ui::View* near_);
  void newTag();
  void itemMenu(BrowseItem it, SkPoint at);
  void tagAt(const BrowseItem& it, SkPoint at);
  void favItem(const BrowseItem& it, bool on);
  void tagItem(const BrowseItem& it, int tag);
  void useItem(const BrowseItem& it, bool sure);  // sure: a double-click, Enter or Add; else one click or an arrow key
  void pickItem(int i);
  bool kindFits(bool inst) const { return !(fAskOn || changing()) || inst == fInst; }
  BrowseItem itemOf(const DeviceDef& d) const;
  Tab fTab = Instruments;
  std::pair<Tab, int> fLast{Instruments, 0};
  int fTag = 0, fKind = 0;
  bool fListen = true;
  Tags fTags;
  std::vector<BrowseItem> fAll;          // every preset, made once per plug-in list
  uint64_t fAllV = 0;
  std::string fDevOn, fGroupOn;          // Presets: the filters
  View *fPage = nullptr, *fFacets = nullptr, *fMarkRow = nullptr, *fTools = nullptr, *fLine = nullptr;
  ui::ScrollView *fListScroll = nullptr, *fDevScroll = nullptr, *fGroupScroll = nullptr;
  BrowseList* fList = nullptr;
  FacetList *fByDev = nullptr, *fByGroup = nullptr;
  MarkTab *fFavTab = nullptr, *fTagTabs[kTags] = {};
  ui::Button *fBPresets = nullptr, *fBKind[3] = {}, *fBListen = nullptr, *fBNew = nullptr;
  ui::Label* fEmpty = nullptr;
  std::string fListOf;                   // what the list shows (tab, search, filters): the same again keeps its place
  int fNext = -1, fNextTag = 0;          // after this click: the tab to go to
  void select(DeviceCard* c);
  void addSelected();
  void lightOnly();
  void otherKind(bool found);  // a search in Instruments that names effects says so (and the other way round), with the way there
  std::vector<std::string> fFav, fRecent;
  Only fOnly = All;
  ui::Button *fBRecent = nullptr, *fBPlug = nullptr;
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
  ui::TextField* fSearch;
  View* fGrid;
  ui::ScrollView* fScroll;
  ui::Label* fInfo;
  std::vector<DeviceCard*> fCardsV;
};

}  // namespace fn::dev
