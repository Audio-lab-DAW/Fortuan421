// Fortuan Native (task NGP samples): the screens of the sample library and the clip log.
//   SampleBrowser  - one view for both the Sample browser window (command smp.panel) and the browser drawer's Samples tab
//                    (compact): the folders as a tree (folder_tree.h), or what a search or a filter found; search, favourites, colours, tags, kinds, Fits this song, Find similar, preview,
//                    To a track. It reads the Library and asks the app through SampleHost.
//                    With the search by sound on, a line with the words, then what sounds like them, under the names.
//   Where it clipped - a window over the ClipLog: one row per track with its clips and red dots where it clipped (bigger
//                    = more hits), the master's waveform (1 byte per beat) with its own dots, the list below; a click
//                    locates to the bar and selects the track; Clear empties the log.
// Neither owns a timer: the browser takes a wake twice a second only while it is in sight and samples wait to be listened
// to or the model of the search by sound comes in.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/live_sign.h"
#include "core/ui/widgets.h"
#include "devices/browse_part.h"
#include "devices/browser_columns.h"
#include "devices/browser_list.h"
#include "samples/cliplog.h"
#include "samples/library.h"
#include "samples/sound_search.h"

namespace fn::smp {

// what the sample screens need from the app (the arrangement, the engine)
class SampleHost {
 public:
  virtual ~SampleHost() = default;
  virtual SongInfo song() = 0;
  // Preview: rate = playback rate for the song's tempo (1 = as recorded). false = no preview voice (why says so).
  virtual bool preview(const Sample& s, double rate, std::string* why) = 0;
  virtual void stopPreview() {}
  virtual int sounding() { return -1; }  // the number of the sound heard now, -1 = none
  // To a track: the sample as an audio clip on the selected track at the playhead. false + why when it cannot.
  virtual bool insert(const Sample& s, std::string* why) = 0;
  // To Sampler: the sample on every key of a new Sampler track. false + why when it cannot.
  virtual bool toSampler(const Sample&, std::string* why) { if (why) *why = "There is no Sampler here"; return false; }
  virtual void pickFolder(std::function<void(const std::string&)> done) = 0;
};

class SampleRow;
class FolderTree;

class SampleBrowser : public ui::View {
 public:
  // sound: typed search also finds by sound (docs/native-ui/sound-search.md); null = names only
  SampleBrowser(Library& lib, SampleHost& host, bool compact, SoundSearch* sound = nullptr);
  ~SampleBrowser() override;
  void setQuery(const std::string& q);
  ui::TextField* searchField() const { return fSearch; }  // Search in the browser (Cmd/Ctrl+F) types here
  void setFavOnly(bool on);
  void setFitsOnly(bool on);
  void setKind(const std::string& k);
  void showSimilar(const std::string& path, bool sameKind = false);  // the list becomes the closest samples
  void showSimilarTo(const Info& a, const std::string& name);  // to a sound of the song (a clip)
  void clearSimilar();
  void select(const std::string& path);
  void addFolder();                          // + Folder: the system's window to choose one
  void showFolder(const std::string& dir);   // a folder of the library, opened and in sight; no filter stands in its way
  bool treeMode() const;                     // nothing is searched or filtered: the folders as a tree
  FolderTree* tree() const { return fTree; }
  const std::string& selection() const { return fSel; }
  std::vector<std::string> shownPaths() const;
  bool similarMode() const { return !fSimTo.empty() || fSimSong; }
  void previewSelected();
  const ui::HeardSound& heard() const { return fHeard; }  // its row shows a turning cassette before the name
  bool tick(double now) override;
  void stilled() override { fHeard.stop(); }
  void insertSelected();
  void samplerSelected();
  bool songTempo = true;  // preview at the song's tempo
  void refresh();         // rebuild the rows from the library (also on wake when it changed)
  size_t byName() const { return fByName; }  // so many of shownPaths() match by name, the others by sound
  std::string soundLine() const;             // what is said about the search by sound now, "" = nothing (tests)
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  void wake(double now) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  std::string describe() const override { return "samples"; }
  void toggleFav(const std::string& path);
  // the Browser's colour tags: their menu for a sample; onMarks: a star or a colour changed here
  std::function<std::vector<ui::MenuItem>(const Sample& s)> tagMenu;
  std::function<unsigned(const Sample& s)> tagBits;  // the colours it has, as the Browser counts them
  // in the drawer: the Browser's view (devices/browse_look.h): the List, the samples by their folders, or as pictures
  void setLook(const dev::BrowseLook& l);
  void setSlim(bool on);  // the Browser is the narrow panel beside the song
  dev::ViewSwitch* viewSwitch() const { return fSwitch; }
  dev::BrowseList* cards() const { return fCards; }
  dev::ColumnsView* columns() const { return fColumns; }
  dev::PartHead* partHead() const { return fPartHead; }
  dev::PathLine* pathLine() const { return fPath; }
  std::function<void()> onMarks;
  // a sample held and dragged out of the list (onto a track): 1 it moves, 2 let go; window points
  std::function<void(const Sample& s, int phase, SkPoint win)> onDrag;
  void marked();  // a star or a colour changed
  void rowMenu(const std::string& path, SkPoint at);
  std::string lastMessage;  // the last preview / insert answer (tests)

 private:
  void rebuildList();
  void showDetail();
  void footer();          // the line at the foot: how many, and how the search by sound stands
  void askForSound();
  void watch(double t);   // looks again in a moment, while something moves by itself and the view is in sight
  bool inSight() const;
  void reveal(const SampleRow* r);
  void say(const std::string& s);
  Library& fLib;
  SampleHost& fHost;
  bool fCompact;
  std::string fQuery, fKind, fSel, fSimTo;
  bool fFav = false, fFits = false, fSimSame = false, fSimSong = false;
  Info fSimInfo;  // fSimSong: the clip's sound, named fSimName
  std::string fSimName;
  uint64_t fSeen = 0, fSeenHeard = 0;
  SoundSearch* fSound = nullptr;
  int fSoundTok = 0;
  bool fMoves = false;                 // samples are listened to or the model comes in: the foot changes by itself
  size_t fByName = 0;
  std::string fWords;                  // what the sounds shown now were found by
  std::vector<SoundMatch> fSounds;     // they stay while the next words are read
  ui::TextField *fSearch, *fTag = nullptr;
  ui::Button *fBFav, *fBFits, *fBTempo;
  std::vector<std::pair<std::string, ui::Button*>> fKinds;
  ui::ScrollView* fScroll;
  ui::ScrollView* fTreeScroll = nullptr;
  FolderTree* fTree = nullptr;
  ui::View *fList, *fDetail, *fBar = nullptr, *fRoom = nullptr;
  ui::Label *fStatus, *fInfo, *fSoundText = nullptr;
  ui::View* fSoundBox = nullptr;       // at the right end of the foot; hidden when there is nothing to say
  ui::Button* fSoundBtn = nullptr;
  std::vector<SampleRow*> fRows;
  void otherViews();
  void showViews();
  void showPath();
  dev::BrowsePart* fPart = nullptr;  // in the Browser: the one part it has
  dev::PartHead* fPartHead = nullptr;
  dev::PathLine* fPath = nullptr;
  bool fShut = false;                // folded to its heading
  dev::BrowseItem itemOf(const Sample& s) const;
  std::vector<dev::ColNode> folderNodes(const std::string* folder);
  dev::ItemPics fPics;
  dev::BrowseView fView = dev::BrowseView::List;
  dev::ViewSwitch* fSwitch = nullptr;
  ui::ScrollView* fCardScroll = nullptr;
  dev::BrowseList* fCards = nullptr;
  dev::ColumnsView* fColumns = nullptr;
  ui::HeardSound fHeard;
  void heardRow(bool all);  // draws its row again, or only the cassette in it
};

// opens the Sample browser window (a layer)
ui::View* openSampleBrowser(ui::Window& w, Library& lib, SampleHost& host, SampleBrowser** out = nullptr, SoundSearch* sound = nullptr);

// ---- Where it clipped
struct ClipTrackInfo {
  std::string id, name;
  uint32_t color = 0xff7a8bff;
  std::vector<std::pair<double, double>> clips;  // start, length (beats)
};
struct ClipWaveCell { float peak = 0; bool heard = false; };  // the master's level (linear); heard = played, else an estimate
class ClipLogHost {
 public:
  virtual ~ClipLogHost() = default;
  virtual std::vector<ClipTrackInfo> tracks() = 0;  // groups too
  virtual double songBeats() = 0;
  virtual std::vector<ClipWaveCell> wave() = 0;     // one cell per quarter beat
  virtual std::string clock(double beat) = 0;       // the song's time there, "1:17.3"
  virtual void locate(double beat) = 0;             // only the playhead
  virtual void go(const ClipPlace& p) = 0;          // the arrangement and the Mixer show what clipped
  virtual SkRect shown(const ClipPlace& p) = 0;     // the Mixer channel that go() opened, window points (empty = none)
  virtual void why(const ClipPlace& p) = 0;         // "Why is this clipping?" about this place
};
class ClipMapView;
ui::View* openClipLog(ui::Window& w, ClipLog& log, ClipLogHost& host);
// the window's map and list without the layer (tests, embedding)
ui::View* buildClipLog(ui::View* into, ClipLog& log, ClipLogHost& host, std::function<void()> close);

}  // namespace fn::smp
