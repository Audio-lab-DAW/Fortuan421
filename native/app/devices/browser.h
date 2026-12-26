// Fortuan Native (task NUI stage 9): the Browser, a panel left or right of the song or a window of its own (devices/dock.h).
// Its plain tabs are Instruments, Effects, Presets (every preset of every device in one list) and Samples (Ilja, 23 Dec
// 2026; before that samples had a drawer of their own). Beside them, as round pills in their own colours, the tabs of what the
// user marked: Favourites, and one for each of the eight colour tags (tags.h). Those hold devices, presets and samples together,
// as does the first tab, All.
// Instruments and Effects: a search field and an overview of every device: columns of groups, each device a small picture
// with its name (Ilja 22 Dec: everything in view, smaller pictures). One click puts it on the selected track at once, also
// while playing, the next click puts another in its place; a double-click, Enter or Add keeps it and closes the Browser (Ilja,
// 26 Dec 2026). Every tab has the same five views (browse_look.h:
// Overview, List, Columns, Pictures, Gallery) and a preview, in the order the user picks, with or without groups. The window pill at the top right closes it or makes it a window of its own.
// setAsk(true) = "+ Instrument" asks for the new track's instrument first.
#pragma once
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "core/ui/face_button.h"
#include "core/ui/win_tab.h"
#include "core/ui/widgets.h"
#include "devices/browser_columns.h"
#include "devices/browse_part.h"
#include "devices/browser_list.h"
#include "devices/browser_preview.h"
#include "devices/catalog.h"
#include "devices/overview_plan.h"
#include "devices/tags.h"

namespace fn::dev {

class DeviceCard : public ui::View {
 public:
  DeviceCard(const DeviceDef& d, float w, float h, bool row = false);  // row = small picture + name, as wide as its column
  const DeviceDef& def() const { return fD; }
  bool selected = false;
  bool was = false;  // Change: the device that was there before
  bool fav = false;
  unsigned tags = 0;  // its colours (tags.h)
  std::function<void(DeviceCard*, int clicks)> onClick;
  std::function<void()> onLet;  // as in BrowseList
  std::function<void(DeviceCard*, int phase, SkPoint win)> onDrag;  // held and moved: 1 it moves, 2 let go
  std::function<void(DeviceCard*)> onStar;  // the star at its right end: a favourite or not
  std::function<void(DeviceCard*, SkPoint at)> onDot, onMenu;  // the dots beside it: its tags; a right-click (window points)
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
  std::function<std::vector<BrowseItem>(bool fav, int tag)> list;  // the favourites, or those with this tag; neither = all of them
  std::function<int(bool fav, int tag)> count;
  std::function<void(const std::string& path, bool on)> setFav;
  std::function<void(const std::string& path, unsigned tags)> setTags;  // tagBit()s
  std::function<void(int tag)> clearTag;                           // off every sample
  std::function<void()> shown;                                     // the Samples tab comes up: marks may have changed
  std::function<void(const std::string& path)> hear, add;          // add: onto the selected track, at the playhead
  std::function<void(const std::string& path, const std::string& name, int phase, SkPoint win)> drag;  // dragged out of a list: 1 it moves, 2 let go, 3 given up
};

// the user's library (given by the app, core/library.h): chains of devices, tracks and channels that were saved
struct BrowserLibrary {
  std::function<std::vector<BrowseItem>()> list;       // all of it, group = what kind it is; read again when the tab opens
  std::function<void(const BrowseItem&)> add;          // onto the selected track, or as new tracks
  std::function<void(const BrowseItem&, int phase, SkPoint win)> drag;
  std::function<std::vector<ui::MenuItem>(const BrowseItem&)> menu;  // rename, delete ...
};

enum class BrowserAt { Left, Right, Window };  // where the Browser stands (devices/dock.h)

class BrowserDrawer : public ui::View {
 public:
  BrowserDrawer();
  // the tabs: the four plain ones, then the user's own
  enum Tab { Instruments, Effects, Presets, Samples, Favourites, Tagged, Everything, Files, Splice, Library, Stash };  // (kept by number)
  void showTab(Tab t, int tag = 0);  // tag: which one of Tagged, 1..8
  Tab tab() const { return fTab; }
  int tagShown() const { return fTab == Tagged ? fTag : 0; }
  void setMode(bool inst);
  bool instMode() const { return fInst; }  // instruments (the last ones looked at, in the other tabs)
  bool deviceMode() const { return fTab == Instruments || fTab == Effects; }
  bool cardsMode() const { return deviceMode() && (fLook.view == BrowseView::Overview || fLook.view == BrowseView::Pictures); }  // a card for each device; else a list
  // the Samples tab's page is given by the app (samples/views.h SampleBrowser, compact)
  void setSamplesView(std::unique_ptr<ui::View> v);
  bool hasSamples() const { return fSamples != nullptr; }
  // what the quick add window shows for these words: the best first, then presets; without words the ones used last, then all
  std::vector<BrowseList::Section> quickFind(const std::string& words, bool inst, bool note, bool plug, bool master);
  std::pair<Tab, int> lastTab() const { return fLast; }   // the tab the user was at (not while choosing or changing a device)
  void setLastTab(const std::string& s);  // as saveTab gave it
  std::function<void(const std::string&)> saveTab;
  void dropSamplesView();  // the app's shutdown: the page goes before the library it points into
  void showSamples() { showTab(Samples); }
  bool samplesMode() const { return fTab == Samples; }
  // the Files tab's page is the app's too (places/files_page.h): the computer's folders, songs that fold open into tracks
  void setFilesView(std::unique_ptr<ui::View> v, std::function<void()> shown);
  void dropFilesView();
  bool hasFiles() const { return fFiles != nullptr; }
  ui::View* filesView() const { return fFiles; }
  // so is the Splice tab's (splice/page.h)
  void setSpliceView(std::unique_ptr<ui::View> v, std::function<void()> shown);
  void dropSpliceView();
  // and the Stash's (arrange/stash_page.h): clips kept out of the song
  void setStashView(std::unique_ptr<ui::View> v, std::function<void()> shown);
  void dropStashView();
  ui::View* stashTab() const { return fBStash; }  // its button: clips can be dropped there too
  bool pageMode() const { return fTab == Samples || fTab == Files || fTab == Splice || fTab == Stash; }  // a page of the app's fills the drawer
  // ---- presets and marks
  void setTags(const std::string& json);  // the prefs' browser.tags
  std::function<void(const std::string& json)> saveTags;
  const Tags& tags() const { return fTags; }
  BrowserSounds sounds;
  void setLibrary(BrowserLibrary l);
  bool hasLibrary() const { return (bool)fLib.list; }
  void libraryChanged() { if (!deviceMode() && !pageMode()) later(); }
  void showSaved(const std::string& key);  // the Library tab, with this one chosen (as BrowseItem::key)
  void savedRenamed(const std::string& from, const std::string& to);  // its star and tags go along; to "" = it is gone
  std::function<std::vector<ui::MenuItem>(const DeviceDef&, const std::string& name)> ownMenu;  // rename and delete one of the user's own presets
  void marksChanged();                     // samples were marked elsewhere: the tabs' numbers, an open tab
  void ownPresetsChanged() { fAll.clear(); if (!deviceMode()) later(); }
  void plugPresetsMoved() { if (!cardsMode() && !pageMode()) later(); }  // plug-ins have other presets now (plug_presets.h)
  void presetRenamed(const DeviceDef& d, const std::string& from, const std::string& to);  // one of the user's own; to "" = removed
  // the tags as menu entries that switch on and off while the menu stays open; put(bits) runs after each change
  std::vector<ui::MenuItem> tagItems(unsigned now, std::function<void(unsigned)> put);
  MarkTab* tagTab(int tag) const { return fTagTabs[tag - 1]; }
  std::function<std::vector<std::string>(const DeviceDef&)> ownNames;  // the user's own presets of a device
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
  std::string searchText() const { return fSearch->value(); }
  void clearSearch();                    // a freshly opened browser shows everything (setMode draws it)
  ui::TextField* searchField() const {  // (a page of the app's has its own search box; the Browser's is hidden then)
    if (fTab == Files && filesSearch) return filesSearch();
    if (fTab == Splice && spliceSearch) return spliceSearch();
    if (fTab == Samples && samplesSearch) return samplesSearch();
    if (fTab == Stash && stashSearch) return stashSearch();
    return fSearch;
  }
  std::function<ui::TextField*()> filesSearch, samplesSearch, spliceSearch, stashSearch;  // Search in the browser (Cmd/Ctrl+F) types here
  void setGroup(const std::string& g);  // "" = all
  // ---- how it looks (browse_look.h); the order; with or without groups
  enum Sort { Usual, Name, Recently, Starred, Colour, Kind, Maker, Count };
  void setView(BrowseView v);
  BrowseView view() const { return fLook.view; }
  const BrowseLook& look() const { return fLook; }
  void change(const BrowseLook& l, bool done = true);  // done false: a slider or a column is still in the hand
  void join(Tab t, ViewSwitch* s, std::function<void(const BrowseLook&)> look);  // a page of the app's with a switch of its own follows (until it is dropped)
  void setCards(bool full);                       // large pictures, or the overview
  ViewSwitch* viewSwitch() const { return fSwitch; }
  ColumnsView* columns() const { return fColumns; }
  PreviewPane* preview() const { return fPane; }
  TableHead* tableHead() const { return fHead; }
  BrowsePart* listPart() const { return fListPart; }
  PartHead* partHead() const { return fPartHead->fold(); }  // folds the list to its heading
  PathLine* pathLine() const { return fPath; }
  PartHead* facetHead(bool sound) const { return fFacetHead[sound]; }
  FacetList* facets(bool sound) const { return sound ? fByGroup : fByDev; }
  void setSort(Sort s, bool back = false);
  Sort sort() const { return fSort; }
  void setGroups(bool on);
  bool groups() const { return fGroups; }
  void setLook(const std::string& s);    // as saveLook gave it
  std::function<void(const std::string&)> saveLook;
  void setPicsVersion(std::function<uint64_t()> f) { fPics.version = std::move(f); }  // see ItemPics
  // ---- in the dock, or a window of its own (devices/dock.h)
  void setFloating(bool on);
  bool floating() const { return fFloating; }
  // the panel beside the song (devices/dock.h): one column. The tabs are their pictures with the open one named, the user's
  // tabs their star and dots. It has a view of its own, apart from the window's; one button changes it
  void setSlim(bool on);
  bool slim() const { return fSlim; }
  std::function<void(BrowserAt)> onPlace;          // Left, Right or Own window was chosen
  std::function<BrowserAt()> place;                // where it stands
  void setSlimWidth(float w);                      // how wide that panel is: as it grows, Instruments and Effects get their names, then every tab
  static constexpr float kSlimPad = 6;             // left and right of it
  std::function<bool()> canSide;                   // there is such a panel here
  void onSlim(Tab t, std::function<void(bool)> f) { f(fSlim); fSlimPages[t] = std::move(f); }  // a page of the app's arranges itself too
  ViewSwitch* viewButton() const { return fSideView; }  // the panel's
  ui::Button* sideCloseButton() const { return fBShut; }
  std::function<void(bool on)> onFloat;            // the pill's button, its menu
  std::function<void(SkPoint win, SkPoint grab, bool done)> onPull;  // dragged out of the dock: the pointer, where it holds the window
  std::function<SkSize()> onSize;                  // the width and height it can fill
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
  std::function<void(const DeviceDef&)> onAdd;   // it is chosen: on the selected track, the Browser closes
  // one click or an arrow key: tried on the selected track, the Browser stays; and "Add to the selected track" in the menu
  std::function<void(const DeviceDef&, const std::string& preset)> onTry, onAlso;
  void setBefore(const std::string& mark);  // "inst:saw": what stood there before anything was tried, its card says so; "" = nothing
  std::function<void(float h)> onHeight;           // in the drawer of a dock alone: the height the overview wants (0 = all there is: large pictures; -1 = the tracks keep room: Files, Splice, Stash)
  std::function<float()> onRoom;                   // the most the overview can get
  std::function<void()> onClose, onEscape;         // Escape: closes too, and takes back what was only tried
  std::function<void()> onScan;                    // looks for plug-ins (nothing found yet)
  std::function<std::string()> scanText;           // what the running look is at; empty = none runs
  void scanMoved();
  // Change (the devices' rail button): one click or an arrow key hands the device to onPick at once, a double-click, Enter or
  // Keep to onAdd; `was` is the type that was there. "" = the plain browser again
  void setChanging(const std::string& was);
  bool changing() const { return !fWas.empty(); }
  std::function<void(const DeviceDef&)> onPick;
  // a device or preset is dragged out of the browser: 1 it moves, 2 let go (window points)
  std::function<void(const DeviceDef&, const std::string& preset, int phase, SkPoint win)> onDrag;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool key(const KeyEvent& e) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void wake(double now) override;
  bool canFocus() const override { return true; }
  std::string describe() const override { return "browser"; }

 private:
  void rebuild();
  std::vector<BrowseList::Section> deviceSections();
  bool offers(const DeviceDef& d) const;
  void showPages();                                 // which part of the drawer this tab and this view need
  const BrowseItem* current() const;                // what is chosen in a tab that is no page of the app's
  std::string cellText(const BrowseItem& it, int col) const;
  void setHead();
  std::vector<ColNode> columnNodes(const std::vector<const ColNode*>& path);
  PreviewInfo previewOf(const BrowseItem* it) const;
  void drag(const DeviceDef& d, const std::string& preset, int phase, SkPoint win);
  void tryIt(const DeviceDef& d, const std::string& preset, bool pressed);
  void letGo() { if (auto f = std::exchange(fTry, nullptr)) f(); }
  std::function<void()> fTry;  // waits until the button is let go: the press may become a drag
  std::string fBefore;
  bool wasThere(const DeviceDef& d) const;
  bool fHeld = false;  // while something is dragged out of it the cards stay
  void later() { fRebuild = true; wakeAt(now()); }  // after this click: what was clicked is about to go
  void rebuildList();
  void makePresets();
  void lightTabs();
  void kinds();
  void tagMenu(int tag, ui::View* near_);
  void itemMenu(BrowseItem it, SkPoint at);
  void tagAt(const BrowseItem& it, SkPoint at);
  void favItem(const BrowseItem& it, bool on);
  void tagItem(const BrowseItem& it, unsigned tags);
  unsigned tagsOf(const BrowseItem& it) const;
  void hearItem(const BrowseItem& it);
  void useItem(const BrowseItem& it, bool sure);  // sure: a double-click, Enter or Add; else one click or an arrow key
  void pickItem(int i);
  bool kindFits(bool inst) const { return !(fAskOn || changing()) || inst == fInst; }
  BrowseItem itemOf(const DeviceDef& d) const;
  BrowserLibrary fLib;
  ui::FaceButton* fBLib = nullptr;
  Tab fTab = Instruments;
  std::pair<Tab, int> fLast{Instruments, 0};
  int fTag = 0, fKind = 0;
  bool fListen = true;
  Tags fTags;
  std::vector<BrowseItem> fAll;          // every preset, made once per plug-in list
  uint64_t fAllV = 0, fAllP = 0;
  std::string fDevOn, fGroupOn;          // Presets: the filters
  View *fPage = nullptr, *fFacets = nullptr, *fMarkRow = nullptr, *fTools = nullptr, *fLine = nullptr, *fKinds = nullptr;
  ui::ScrollView *fListScroll = nullptr, *fDevScroll = nullptr, *fGroupScroll = nullptr;
  BrowseList* fList = nullptr;
  FacetList *fByDev = nullptr, *fByGroup = nullptr;
  MarkTab *fFavTab = nullptr, *fTagTabs[kTags] = {};
  ui::FaceButton *fBPresets = nullptr, *fBKind[3] = {}, *fBListen = nullptr;
  ui::Label* fEmpty = nullptr;
  std::string fListOf;                   // what the list shows (tab, search, filters): the same again keeps its place
  void select(DeviceCard* c);
  void addSelected();
  void lightOnly();
  void nothing(ui::View* to);   // why there is nothing here
  void otherKind(ui::View* to, bool found);  // a search in Instruments that names effects says so (and the other way round), with the way there
  std::vector<std::string> fFav, fRecent;
  Only fOnly = All;
  ui::FaceButton *fBRecent = nullptr, *fBPlug = nullptr;
  uint64_t fPlugV = 0;                  // the plug-in list the cards were made from
  bool fGoOther = false;
  bool fInst = false, fAskOn = false, fRebuild = false;
  std::string fQuery, fGroup, fGroupNext;
  SkSize fFit{0, 0};                    // the window size the columns were made for
  float fRowH = 30, fListH = 270;
  int fCols = 0;  // of the whole list
  void step(int dx, int dy);  // the nearest card that way
  std::string fWas;
  void info();
  const DeviceDef* fSel = nullptr;
  ui::FaceButton *fBInst, *fBFx, *fBAll = nullptr, *fBSamples = nullptr, *fBFiles = nullptr, *fBSplice = nullptr, *fBStash = nullptr, *fBAdd;
  ui::Button* fBClose;
  ui::FaceButton *fBSort = nullptr, *fBGroups = nullptr;
  ui::Button* fBFloat = nullptr;
  ui::Label* fAsk;
  View *fBar = nullptr, *fBody = nullptr, *fSamples = nullptr, *fFiles = nullptr, *fSplice = nullptr, *fStash = nullptr;
  std::function<void()> fFilesShown, fSpliceShown, fStashShown;
  ui::TextField* fSearch;
  View* fGrid;
  ui::ScrollView* fScroll;
  ui::Label* fInfo;
  std::vector<DeviceCard*> fCardsV;
  ItemPics fPics;
  BrowseLook fLook;
  bool fSizing = false;                  // the pictures' slider is in the hand: the drawer keeps its height
  ViewSwitch* fSwitch = nullptr;
  struct Joined { ViewSwitch* sw; std::function<void(const BrowseLook&)> look; };
  std::map<int, Joined> fJoined;
  void drive(ViewSwitch* s);
  BrowsePart* fListPart = nullptr;       // the tab's own list, in whatever view: its heading, where you are, the rows
  ListHead* fPartHead = nullptr;
  PathLine* fPath = nullptr;
  PartHead* fFacetHead[2] = {};
  bool fShut = false;                    // folded to its heading; another tab or a search opens it
  std::set<std::string> fShutGroups;     // the overview's groups that are folded
  std::map<std::string, std::vector<View*>> fGroupRows;  // what stands under each of its headings
  void foldGroup(const std::string& name, bool all);
  void edges();
  std::string title() const;             // the open tab, as its part's heading says it
  void heading();                        // the part's name, number and path as they are now
  View *fListCol = nullptr, *fUpper = nullptr, *fHint = nullptr;
  TableHead* fHead = nullptr;
  ColumnsView* fColumns = nullptr;
  PreviewPane* fPane = nullptr;
  std::vector<BrowseList::Section> fParts;  // what Columns shows, as the lists have it
  ui::Label* fScanLine = nullptr;  // how far the look for plug-ins is, beside its radar
  Sort fSort = Usual;
  bool fBack = false, fGroups = true, fFloating = false;
  ui::WinTab* fPill = nullptr;
  SkPoint fGrab{0, 0};
  int fPull = 0;                         // 1 = pressed on an empty place, 2 = on its way out of the dock
  void lookChanged();
  void keepLook();
  void lightLook();
  void sortMenu();
  bool ordered() const { return fSort != Usual || !fGroups; }
  void order(std::vector<BrowseItem>& v) const;
  SkSize space() const;
  bool fTwoRows = false;                 // the tags in a row of their own: with their names they don't fit beside the other tabs
  void placeTags();
  bool fSlim = false;
  float fSlimW = 0;
  BrowseLook fWide, fNarrow = panelLook();  // the look of the window while it is the panel, and the other way round
  static BrowseLook panelLook() { BrowseLook l; l.panes = 0; l.size = 136; return l; }  // the list has the whole panel until the preview is asked for
  bool tight() const { return fSlim || space().width() < 720; }  // no room beside the list: no filters, the preview under it
  bool paneUnder() const { return tight() && fLook.pane(); }
  void offerViews();
  View *fSideBtns = nullptr, *fFoot = nullptr, *fGap = nullptr, *fToolGap = nullptr, *fBLeft = nullptr, *fBRight = nullptr;
  ViewSwitch* fSideView = nullptr;
  ui::FaceButton *fBGear = nullptr, *fBShut = nullptr;
  std::map<int, std::function<void(bool)>> fSlimPages;
  void slimTabs();
  bool fBriefTabs = false;               // the tabs are pictures, only the open one has its name
  std::vector<ui::MenuItem> ownItems();
  float chrome() const { return OverviewPlan::kChrome + PartHead::kH + (fTwoRows ? 32 : 0); }
};

}  // namespace fn::dev
