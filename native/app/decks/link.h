// Fortuan Native: the way to the macro devices (decks/models.h, decks/proto.h). DeckSystem finds what is plugged in and opens one;
// the platforms make it (platform/mac/deck_io_mac.cpp, platform/win/deck_io_win.cpp), the tests have a pretend one. A Link is one open
// device with a thread of its own, which sleeps until the device says something or there is something to send (Ilja's CPU rule:
// nothing asks around and nothing runs while nothing happens).
#pragma once
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "decks/proto.h"

namespace fn::decks {

struct Port {
  std::string path;            // how the system names it
  uint16_t vendor = 0, product = 0;
  std::string serial;          // the device's own number, "" = it says none
  int page = 0, usage = 0;     // what kind of HID channel it is
  bool line = false;           // a serial line
  bool operator==(const Port&) const = default;
};

class Wire {
 public:
  virtual ~Wire() = default;
  virtual bool write(Packet::To to, const uint8_t* b, size_t n) = 0;  // false = it is gone
  virtual int read(uint8_t* b, size_t cap, int ms) = 0;               // the bytes, 0 = nothing came or wake(), -1 = it is gone. ms < 0: no end
  virtual void wake() = 0;                                            // any thread: read() comes back
};

class DeckSystem {
 public:
  virtual ~DeckSystem() = default;
  virtual std::vector<Port> ports() = 0;                              // what is plugged in now, of the makers in decks::models()
  enum class Why : uint8_t { Ok, Busy, NotAllowed };                  // another program has it; the computer wants to be asked first
  virtual std::unique_ptr<Wire> open(const Port& p, int baud, Why& why) = 0;  // nullptr = not now. On the thread that made the system
  std::function<void()> changed;                                      // something was plugged in or out. Any thread; set before watch()
  virtual void watch() {}
};
std::unique_ptr<DeckSystem> makeDeckSystem();  // nullptr = this platform has none

// the channels of one device that can be spoken to: its own (0xff00 and up) before others, never the ones where it acts as a keyboard or a mouse
bool usable(const Model& m, const Port& p);

class Link {
 public:
  // tell: from the device's thread, there is something for take() or it is gone
  Link(const Model& m, std::unique_ptr<Wire> w, std::function<void()> tell);
  ~Link();  // sets the device back and closes it
  const Model& model() const { return fM; }
  // UI thread. Only the newest picture of a control counts, so a slow device never falls behind
  void picture(int control, Image i);
  void light(int control, uint32_t rgb);
  void brightness(int percent);
  std::vector<Event> take();
  bool gone() const { return fGone; }

 private:
  void run();
  bool send(const Packets& p);
  bool sayNew(uint8_t* b, int n);
  const Model& fM;
  std::unique_ptr<Wire> fWire;
  std::unique_ptr<Proto> fProto;
  std::function<void()> fTell;
  std::mutex fMu;
  std::map<int, Image> fPics;       // under fMu
  std::map<int, uint32_t> fLights;
  int fBright = -1;
  std::vector<Event> fEvents;
  std::atomic<bool> fStop{false}, fGone{false};
  std::thread fThread;
};

}  // namespace fn::decks
