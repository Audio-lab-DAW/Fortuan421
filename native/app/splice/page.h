// Fortuan Native: the Browser's Splice tab (Ilja, 24 Dec 2026: "any user that uses Splice can just drag in samples").
//   On Splice: a search over all of Splice, sounds like one, sounds that fit one. A sound is dragged onto a track; when it
//   is not on this computer yet that buys it (one credit), and the page asks before it does.
//   On this computer: the sounds the Splice app and Fortuan have fetched. They are heard on a click and need no sign-in.
// Splice sends nothing to listen to before a sound is bought, so those rows open the sound's page on splice.com instead.
// The page never buys on a click or a double-click, only on a drop or on "Get it" in the menu. It draws only the rows in sight.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "devices/browse_part.h"
#include "core/ui/widgets.h"
#include "places/files_page.h"
#include "splice/client.h"

namespace fn::splice {

// what the page asks of the app
struct PageHost {
  std::function<void(const std::string& path)> hear;
  std::function<void()> hush;
  std::function<int()> sounding;                          // the number of the sound heard now, -1 = none
  std::function<bool()> listen;                           // one click plays a sound that is here
  std::function<void(bool)> setListen;
  std::function<void(const std::string& path)> addAudio;  // on the selected track, at the playhead
  std::function<void(const places::Drag&, int phase, SkPoint win)> drag;
  std::function<void(std::function<void(const std::string&)>)> pickFolder;
  std::function<bool(const std::string& url)> openUrl;
  std::function<double()> songBpm;                        // 0 = no song
  std::function<std::string()> state;                     // what saveState got
  std::function<void(const std::string&)> saveState;
};

class SoundList;

class SplicePage : public ui::View {
 public:
  SplicePage(Client& c, PageHost host);
  ~SplicePage() override;
  void shown();                       // the tab comes up
  void setSlim(bool on);              // the Browser is the narrow panel beside the song
  enum Where { Shop, Here };
  void show(Where w);
  Where where() const { return fWhere; }
  void setQuery(const std::string& q);
  void searchNow();
  ui::TextField* searchField() const { return fSearch; }
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  void wake(double now) override;
  std::string describe() const override { return "splice"; }
  // ---- the rows as they stand (tests)
  const std::vector<Sound>& sounds() const;
  int rowOf(const std::string& name) const;  // -1 = not in the list
  SkRect rowRect(int row) const;             // window points
  std::string note() const;                  // the line of text in or under the list
  std::string status() const { return fStatus->text(); }

 private:
  void light();
  void refill();                             // Here: what the search leaves of the sounds on this computer
  void ask(int page);                        // Shop: the search as it stands
  void took(Found f, bool more);
  void one(const Sound& s, bool goes);       // sounds like it, or that go with it
  void buy(const Sound& s, SkPoint at, std::function<void(const std::string& path)> got);
  void fetch(const Sound& s, std::function<void(const std::string& path)> got);
  void menu(int row, SkPoint at);
  void more();
  void options();
  void web(const Sound& s);
  void use(int row);
  void hear(const std::string& path);
  void picked();
  void load();
  void save();
  Client& fC;
  PageHost fHost;
  Where fWhere = Shop;
  bool fFirst = true, fAskFirst = true, fScanned = false, fSearching = false;
  std::string fFolder, fKind, fHead, fErr, fBusy;  // fHead: "Sounds like ..." in place of a search
  std::vector<Sound> fFound;
  int fPage = 0, fTotal = 0, fNo = 0;
  bool fMore = false;
  double fDue = 0;                           // the search starts then, unless more is typed
  SoundList* fList = nullptr;
  ui::ScrollView* fScroll = nullptr;
  dev::BrowsePart* fPart = nullptr;
  dev::PartHead* fPartHead = nullptr;
  bool fShut = false;  // folded to its heading
  void heading();
  ui::TextField* fSearch = nullptr;
  ui::Button *fBShop = nullptr, *fBHere = nullptr, *fBAny = nullptr, *fBLoop = nullptr, *fBShot = nullptr, *fBTempo = nullptr, *fBListen = nullptr, *fBMenu = nullptr;
  ui::View *fGate = nullptr, *fBar = nullptr;
  ui::Label *fGateText = nullptr, *fStatus = nullptr;
  ui::Button *fBSign = nullptr;
};

}  // namespace fn::splice
