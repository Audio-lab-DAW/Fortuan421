// Fortuan Native: keeps the plug-ins' pictures (pics.h finds them, devices/plug_pics.h draws them) up to date in the app:
// after the start and after each look for plug-ins, when a plug-in's window opened, and for all of them when the user asks
// (Settings > Plug-ins > Pictures). Nothing runs while nothing changes, and no window is pictured while the song plays.
#pragma once
#include <atomic>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>

#include "core/ui/view.h"
#include "plugins/logo_net.h"
#include "plugins/pics.h"
#include "plugins/plugins.h"

namespace fn::plug {

class PicKeeper : public ui::View {
 public:
  PicKeeper(PluginHost& h, const std::string& dir, std::function<void()> wakeApp, LogoNet::MakeHttp http = {});  // dir: <settings>/plug-pics; http: tests
  ~PicKeeper() override;
  void begin() { wakeAt(now()); }                   // once it is in the window: a view outside one is never woken
  static PicKeeper* current();
  bool hitSelf(SkPoint) const override { return false; }
  void pump();                                      // UI thread: the worker has something (Host::wakeFromThread)
  std::function<bool()> playing;
  std::function<std::string(const std::string& key)> typeOf;  // which plug-in a window of the song belongs to
  std::function<void()> onMoved;                    // the Browser draws again
  std::function<bool()> online;                     // may the makers' logos be looked for on the web (Settings > Plug-ins)
  void lookOnline() { fList = true; wakeAt(now()); }  // the user just allowed it
  int makerLogos() const { return fLogos.kept(); }
  LogoNet& logos() { return fLogos; }

  // every plug-in that has no picture yet: loaded one after the other, each in a process of its own
  bool canTakeAll() const { return (bool)fTaker; }
  static bool leftOut(const std::string& path);  // never opened just for a picture
  void takeAll();
  void stopTaking();
  bool taking() const { return fAll > 0; }
  int taken() const { return fDone; }
  int toTake() const { return fAll; }
  const std::string& takingName() const { return fName; }
  int with() const;                                 // plug-ins with a picture
  int without() const;                              // those a picture of the window would help
  std::function<void()> onProgress;
  void wake(double t) override;
  PicWork& work() { return fWork; }

 private:
  void list();
  void next();
  PluginHost& fH;
  std::string fDir;
  song::Engine::WindowPicture fTaker;
  std::map<std::string, PicWant> fWant;
  struct Has { bool pic = false, wantsShot = true; int shots = 0; };
  std::map<std::string, Has> fHas;
  std::map<std::string, double> fOpen;              // windows to picture: key -> when (-1: two seconds from now)
  std::map<std::string, int> fTries;                // per plug-in in this run of the app
  bool fList = true;
  double fListAt = -1;
  std::deque<std::string> fQueue;                   // takeAll: types
  int fAll = 0, fDone = 0;
  bool fBusy = false;
  std::shared_ptr<std::atomic<bool>> fStop;         // ends the process that is open now
  std::string fName;
  LogoNet fLogos;
  PicWork fWork;                                    // last: its thread ends first
};

// Settings > Plug-ins: the "Pictures" card
void addPicturesCard(ui::View* to);

}  // namespace fn::plug
