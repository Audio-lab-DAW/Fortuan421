// Fortuan Native: the macro devices in the app (Ilja, 25 Dec 2026: "if there is a Loupedeck connected, that you can add things on that
// as well. And any other similar macro devices"). Decks finds the ones that are plugged in, opens them, keeps what is on their keys
// and dials, does it when one is pressed or turned, and keeps their screens and lights as the app is. AppCore makes one; the page
// is frame/settings_decks.cpp. docs/native-ui/macro-devices.md
// Settings: "deck.on"; "deck.bright" 10..100; "deck.map.<model>" what is on it, empty = the starter set; "deck.show" the picture
// when none is connected; "deck.pad" the keys of a pad that types; "deck.seen" the models that were told of.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "decks/actions.h"
#include "decks/link.h"
#include "frame/frame.h"

namespace fn::ui { class Window; class View; }

namespace fn::decks {

constexpr int kPages = 8;

struct Slot {
  int page = 0, control = 0;
  bool press = false;  // a dial pressed; the rest of a dial is its turn
  auto operator<=>(const Slot&) const = default;
};
struct Layout {
  int pages = 1;
  std::map<Slot, std::string> on;
  std::string at(int page, int control, bool press = false) const { const auto it = on.find({page, control, press}); return it == on.end() ? "" : it->second; }
};
Layout starter(const Model& m);  // what a device can do before anyone chose anything
std::string writeLayout(const Layout& l);
Layout readLayout(const Model& m, const std::string& text);  // what it doesn't have is left out

class Decks {
 public:
  Decks(frame::AppFrame& fr, ui::Window& w, Actions::App a, std::unique_ptr<DeckSystem> sys, std::function<void()> wakeFromThread, std::function<bool(const std::string&)> programRuns, std::function<void(double)> callLater);
  ~Decks();

  enum class State : uint8_t { Open, Program, Busy, NotAllowed, Off };  // Program: its maker's own program is running and has it
  struct Device {
    const Model* model = nullptr;
    Port port;
    State state = State::Off;
    int page = 0;
    std::unique_ptr<Link> link;
    std::map<int, std::string> shown;     // what its screens and lights show
    std::map<int, uint32_t> lit;
    int ring = 0;                         // how far its spring ring is turned
    double ringDue = 0;
  };
  const std::vector<std::unique_ptr<Device>>& devices() const { return fDevs; }

  Layout layout(const Model& m) const;
  void put(const Model& m, const Slot& s, const std::string& action);  // "" = nothing any more
  void keep(const Model& m, const Layout& l);
  void starterAgain(const Model& m);
  bool changed(const Model& m) const;     // not the starter set any more
  void showPage(const Model& m, int page);  // on every connected one of this kind

  Face faceOf(const Model& m, const Layout& l, int page, int control);
  Actions& actions() { return fActs; }

  void look();        // what is plugged in now
  void pump();        // UI thread: a device said something (Host::wakeFromThread)
  void timeUp();      // UI thread: Host::callLater came back
  void front();       // the app came to the front: a program that had a device may be gone
  void soon();        // the app changed: the screens and lights follow on the next frame, once for many changes

  std::function<bool(const Model&, const Event&)> capture;  // the open page takes the presses: true = it did
  std::function<void()> onChanged;                           // the devices, their page or what their keys show
  static double (*clock)();                                  // seconds; tests set their own

 private:
  class Tick;
  void tick();
  void later(double due);
  void open(Device& d);
  void refresh();
  void event(Device& d, const Event& e);
  void act(Device& d, const std::string& id, bool down);
  void page(Device& d, int to);
  void tell(Device& d);
  void again(double after);  // looks for a device that another program has, without a frame until then
  frame::AppFrame& fFr;
  ui::Window& fWin;
  Actions fActs;
  std::unique_ptr<DeckSystem> fSys;
  std::function<void()> fWake;
  std::function<bool(const std::string&)> fRuns;
  std::function<void(double)> fLater;
  std::unique_ptr<Tick> fTick;
  std::vector<std::unique_ptr<Device>> fDevs;
  std::atomic<bool> fPlugged{false};
  double fDue = 0, fStale = 0, fSettle = 0, fRetry = 0, fWait = 1;
  std::map<std::pair<const Device*, int>, std::string> fHeld;  // what a held key does, also when the page changes meanwhile
  int fObs = 0;
  std::shared_ptr<bool> fHere = std::make_shared<bool>(true);  // a command that runs later must not find a Decks that is gone
};

Decks*& decksOf();  // for the page in Settings

}  // namespace fn::decks
