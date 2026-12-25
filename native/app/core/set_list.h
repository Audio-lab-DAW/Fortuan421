// Fortuan Native: the set list (Ilja, 25 Dec 2026, LX7; docs/native-ui/set-list.md): songs in a row for a show, each with its parts.
// While Live is on, the song after the one that plays is read and made ready beside it (song::NextSong), so it takes over where a
// part would, without a gap. This class holds the list, gets the next song ready and changes over; the window that shows it is
// core/set_window.cpp, the seam is the engine's (thalamus/parts/setlist.inc), what waits is song::LivePlay's.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "include/core/SkColor.h"

namespace fn {
class AppCore;
namespace song { class Song; }

struct SetPart { std::string id, name; SkColor color = 0; double bars = 0; };
struct SetSong {
  std::string path, name;
  double bpm = 0;
  std::vector<SetPart> parts;    // as they were when the song was last looked at
  std::string from;              // the part it starts with, "" = the first
  bool onward = false;           // it plays through and the next song follows by itself; else its parts wait for you
  bool missing = false;          // the file is not there, or it can't be read
};

class SetList {
 public:
  explicit SetList(AppCore& app);
  ~SetList();
  std::function<void()> onChanged;                // the list, or what one of its songs does: the Set list window
  std::map<const void*, std::function<void()>> watch;  // the same for others who show it (the Push window's Live setup)

  // ---- the list. Kept in the settings folder at every change; several sets, each with a name
  const std::vector<SetSong>& songs() const { return fSets[fSet].songs; }
  void add(const std::vector<std::string>& files, int at = -1);  // -1 = at the end
  bool addShown();                                // the song on screen; false = it has no file yet (said in a notification)
  void remove(int i);
  void move(int from, int to);
  void startWith(int i, const std::string& part);
  void setOnward(int i, bool on);
  std::vector<std::string> names() const;
  int set() const { return (int)fSet; }
  void pickSet(int i);
  void newSet(const std::string& name);
  void renameSet(const std::string& name);
  void removeSet();

  // ---- the show
  int now() const { return fNow; }                // the song on screen, -1 = it is not in the set
  int next() const;                               // the one that comes: the one you chose, else the one after; -1 = none
  std::string nextPart() const;                   // the part it starts with
  // A click on a part ("" = the one it starts with). While Live plays: that song waits for its moment like a part, the same click
  // again calls it off. While the song stands it is opened and starts
  void play(int i, const std::string& part = "");
  void step(int dir);                             // the next (1) or the last (-1) song
  enum class Look { Rest, Now, Loading, Ready, Waits, Break, Missing };  // Break: the change needs a short stop (why)
  Look look(int i) const;
  std::string words(int i) const;                 // the same in words, "" = nothing to say

  void frame();                                   // UI thread: before a frame, and when a thread has news
  void screenChanged();                           // another song is on screen, or it was edited
  bool busy() const;                              // tests: something is being read or made ready

 private:
  struct Set { std::string name; std::vector<SetSong> songs; };
  struct Prep;
  struct Reader;
  void load();
  void save();
  void changed();
  void prepare(int i, const std::string& part);
  void drop();
  void retire(std::unique_ptr<Prep> p);
  void sent();
  void takeOver();
  void breakTo(int i, const std::string& part);
  void due();
  bool recording() const;
  bool stillOpen(const song::Song* s) const;
  void facts(SetSong& s, const void* song) const;
  void readFacts();
  AppCore& fA;
  std::vector<Set> fSets;
  size_t fSet = 0;
  int fNow = -1, fWant = -1;                      // fWant: a song you chose
  std::string fWantPart;
  bool fGo = false, fAsked = false;               // it takes over as soon as it can; Live was told so
  bool fLive = false;                             // Live was on in the last frame
  bool fDue = false;                              // Live came to rest for it
  double fDueAt = 0, fSince = 0;
  std::unique_ptr<Prep> fPrep;
  std::unique_ptr<Reader> fReader;
  std::vector<std::unique_ptr<Prep>> fOld;
  std::vector<std::unique_ptr<Reader>> fOldReaders;
  std::vector<int> fLooks;
};

void openSetList(AppCore& app);                   // the window; open = it closes
bool setListTakes(AppCore& app, const std::vector<std::string>& files, float x, float y);  // files dropped on it (window points)

}  // namespace fn
