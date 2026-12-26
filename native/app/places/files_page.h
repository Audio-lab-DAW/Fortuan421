// Fortuan Native: the Browser's Files tab (Ilja, 24 Dec 2026: browse the computer in the Browser, and fold your own songs
// open to drag their tracks into the song you work on, as in Ableton Live and Bitwig).
//   At the left the places: recent songs and the folders they lie in, the computer's folders and drives, folders the user
//   pinned, the sample folders. At the right what is in the place, as a tree: folders fold open, sounds are heard on a
//   click and dragged onto a track, and a song (.421) folds open into its tracks, groups with their members. A track or
//   a whole song is dragged between the tracks of the open song and comes with its devices, clips and automation.
// The page reads nothing itself: folders, track lists and song pictures come from the Scanner's thread (scan.h). One view
// draws only the rows in sight. The tree is the List; Columns, Pictures and Gallery (devices/browse_look.h) show the same
// folders, songs and sounds, and the preview what was clicked, a sound with its wave. It has no timer; it takes a frame when an answer came.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "devices/browse_part.h"
#include "devices/browser_columns.h"
#include "devices/browser_list.h"
#include "devices/browser_preview.h"
#include "places/scan.h"

namespace fn::places {

// what is in the hand while something is dragged out of the page
struct Drag {
  enum Kind { Audio, Tracks } kind = Audio;
  std::string path;                 // the sound, or the song
  std::vector<std::string> tracks;  // Tracks: their ids; none = every track of the song
  std::string name;                 // "kick.wav", "Bass", "Night Drive"
  std::string from;                 // Tracks: the song's name
  int count = 1;                    // Tracks: how many come (a group with its members; 0 = not known yet)
  SkColor color = 0xff7a8bff;
  // Audio that is not on this computer yet (path empty): called where it was let go; got = its file is here now
  std::function<void(SkPoint at, std::function<void(const std::string& path)> got)> fetch;
};

// what the page asks of the app
struct FilesHost {
  std::function<std::vector<std::string>()> recentSongs;    // newest first
  std::function<std::string()> songsFolder;                 // where new songs are saved, "" = no choice made
  std::function<std::vector<std::string>()> sampleFolders;  // the sample library's
  std::function<void(const std::string& path)> hear;
  std::function<void()> hush;
  std::function<int()> sounding;                            // the number of the sound heard now, -1 = none
  std::function<bool()> listen;                             // one click plays a sound
  std::function<void(bool)> setListen;
  std::function<void(const std::string& path)> addAudio;    // on the selected track, at the playhead
  std::function<void(const std::string& song, const std::vector<std::string>& tracks)> addTracks;  // under the selected track
  std::function<void(const Drag&, int phase, SkPoint win)> drag;  // 1 it moves, 2 let go, 3 given up
  std::function<void(const std::string& path)> openSong;
  std::function<void(const std::string& dir)> toSamples;    // the folder joins the sample library
  std::function<void(std::function<void(const std::string&)>)> pickFolder;
  std::function<std::string(const std::string& type)> instName;  // an instrument's name by its type
  std::function<std::string()> state;                       // what saveState got
  std::function<void(const std::string&)> saveState;
};

class FileTree;
class PlaceList;
class SplitGrip;

class FilesPage : public ui::View {
 public:
  FilesPage(Scanner& scan, FilesHost host);
  ~FilesPage() override;
  void shown();                             // the tab comes up: the places and what is open are read again
  void showPlace(const std::string& id);    // "recent", or a folder
  const std::string& place() const { return fPlace; }
  ui::TextField* searchField() const { return fSearch; }  // Search in the browser (Cmd/Ctrl+F) types here
  void setQuery(const std::string& q);
  void setLook(const dev::BrowseLook& l);   // the Browser's view; the closest one there is here
  void setSlim(bool on);                    // the Browser is the narrow panel beside the song
  // the two parts: the places, and what is in the one that is open. Each folds to its heading
  enum Fold { Both = 0, NoPlaces = 1, NoList = 2 };
  void setFold(Fold f);
  Fold folded() const { return fFold; }
  float placesSize() const;                 // the places' height (narrow) or width as it stands
  ui::View* splitGrip() const;              // the line between them (tests)
  ui::View* foldHead(bool places) const;    // the headings (tests)
  ui::ScrollView* placesScroll() const { return fPlaceScroll; }
  dev::PathLine* pathLine() const { return fPath; }
  dev::BrowsePart* part(bool places) const { return places ? fPlacesPart : fListPart; }
  dev::ViewSwitch* viewSwitch() const { return fSwitch; }
  dev::BrowseList* cards() const { return fCards; }        // Pictures, Gallery (tests)
  dev::ColumnsView* columns() const { return fColumns; }
  dev::PreviewPane* pane() const { return fPane; }
  dev::TableHead* head() const { return fHead; }
  void wake(double now) override;
  void pin(const std::string& dir);
  void unpin(const std::string& dir);
  const std::vector<std::string>& pins() const { return fPins; }
  std::vector<Place> places() const { return fPlaces; }
  // ---- the rows as they stand (tests, and the keys)
  struct Row { int kind = 0; std::string name, info, path, id; int depth = 0; bool open = false, folds = false; };
  enum { Folder, Audio, Song, Track, Note };
  std::vector<Row> rows() const;
  std::string heardPath() const;  // the sound that shows the cassette now (tests)
  double heardTurned() const;
  int rowOf(const std::string& name, int kind = -1) const;  // -1 = not in sight
  SkRect rowRect(int row) const;            // window points
  SkRect placeRect(const std::string& line) const;  // a line of the places by its words, window points; empty = not there
  SkPoint foldAt(int row) const;            // its arrow, window points
  void toggle(int row);
  void select(int row);
  int selected() const;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  std::string describe() const override { return "files"; }

 private:
  void rowsChanged();
  std::vector<dev::ColNode> nodes(int in);
  dev::BrowseItem itemOf(int node) const;
  bool drawThing(SkCanvas* c, const ui::Ctx& x, int node, const SkRect& r);
  const SoundPeek* sound(const std::string& path, uint64_t size, bool sure);
  void pickCard(int i, int clicks);
  void preview();
  dev::ItemPics fPics;
  dev::BrowseLook fLook;
  dev::ViewSwitch* fSwitch = nullptr;
  dev::TableHead* fHead = nullptr;
  dev::BrowseList* fCards = nullptr;
  dev::ColumnsView* fColumns = nullptr;
  dev::PreviewPane* fPane = nullptr;
  ui::View *fMid = nullptr, *fUpper = nullptr, *fBar = nullptr, *fBody = nullptr, *fRoom = nullptr;
  bool fSlim = false;
  SplitGrip* fGrip = nullptr;
  dev::BrowsePart *fPlacesPart = nullptr, *fListPart = nullptr;
  dev::PartHead* fPlacesHead = nullptr;
  dev::ListHead* fListHead = nullptr;       // the List's column names stand in it
  Fold fFold = Both;
  float fTall = 0, fWide = 0;               // what the user made of the places' height and width, 0 = the usual
  void split();                             // puts the two parts where they belong
  float splitRoom(float want) const;
  int howMany() const;                      // how many things the place holds, -1 = none (yet)
  float fPullFrom = 0;
  bool fShowPlace = false;
  void addFolder();
  void openList() { if (fFold == NoList) setFold(Both); }
  ui::ScrollView* fCardScroll = nullptr;
  std::string fCardsOf;                     // what the cards show
  int fSortBy = 0, fToRead = -1;
  bool fSortBack = false;
  std::map<std::string, SoundPeek> fSounds;
  std::vector<std::string> fWantSounds;
  Scanner::Alive fAlive = std::make_shared<std::atomic<bool>>(true);
  void makePlaces();
  void status();
  void saveState();
  void lightListen();
  Scanner& fScan;
  FilesHost fHost;
  std::vector<Place> fPlaces;
  std::vector<std::string> fPins;
  std::string fPlace;
  PlaceList* fList = nullptr;
  FileTree* fTree = nullptr;
  dev::PathLine* fPath = nullptr;           // where it is, over the list
  ui::ScrollView *fPlaceScroll = nullptr, *fTreeScroll = nullptr;
  ui::TextField* fSearch = nullptr;
  ui::Button *fUp = nullptr, *fListen = nullptr;
  ui::Label* fStatus = nullptr;
  bool fFirst = true;
};

}  // namespace fn::places
