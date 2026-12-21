// Fortuan Native (task NUI stage 12): the controller hub. Owns the MIDI system, finds devices, puts a profile on each
// (Push 1, or generic MIDI with MIDI learn), turns recognised controllers on by themselves (never virtual ports), and
// gives each one the app through ctl::Model. Event driven: a message is handled the moment the backend delivers it on
// the UI thread; timed work (Push light pulses, the arpeggiator, hold menus, meters) asks the window's frame clock for
// one wake at the next due time (wakeAt). Controllers never sleep (Ilja's rule): nothing goes dark while the app runs.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "ctl/midi.h"
#include "ctl/model.h"

namespace fn::frame { class Prefs; }

namespace fn::ctl {

class Hub;

// A profile working one device (the Push 1 Live Port, a keyboard...)
class Surface {
 public:
  virtual ~Surface() = default;
  virtual const char* profile() const = 0;          // "push1", "generic"
  virtual void attach() = 0;                         // hello: modes, screen, lights
  virtual void detach() = 0;                         // goodbye: screen cleared, lights dark, held notes released
  virtual bool message(const uint8_t* b, size_t n) = 0;  // true = used
  virtual void tick(double now) {}                   // a wake came due (hub clock, seconds)
  virtual double nextDue() const { return -1; }      // when it needs the next tick (-1 = nothing pending)
  virtual void refresh() {}                          // the app changed: repaint what differs
};

struct Device {
  std::string name, inId, outId;
  bool isVirtual = false;
  bool on = false;
  std::unique_ptr<Surface> s;  // set while on
};

// MIDI learn: one control of one device moves one parameter.
struct Mapping {
  std::string dev;     // device name, "*" = any
  char type = 'c';     // 'c' CC, 'n' note, 'p' pitch bend
  int ch = 0, num = 0;
  std::string target;  // parameter id (ctl::Model::param)
  bool relative = false;  // endless encoder (two's complement)
};

class Hub {
 public:
  // clock: seconds, monotonic (the frame clock's base is fine). prefs may be null (tests).
  Hub(std::unique_ptr<MidiSystem> midi, Model& model, frame::Prefs* prefs, std::function<double()> clock);
  ~Hub();

  MidiSystem* midi() { return fMidi.get(); }
  Model& model() { return fModel; }
  frame::Prefs* prefs() { return fPrefs; }
  double now() const { return fClock(); }

  void scan();  // read the port list again (start, hot-plug)
  const std::vector<std::unique_ptr<Device>>& devices() const { return fDevs; }
  Device* find(const std::string& name);
  void setOn(const std::string& name, bool on);  // the user's switch (remembered in prefs)
  void stopAll();                                // every controller off (command ctl.stopAll)
  class Push1* push();                           // the first Push 1 that is on, or null

  // timed work: the AppCore calls tick() when the wake it asked for comes due
  void tick();
  double nextDue() const;
  std::function<void(double due)> wakeAt;  // ask for one tick at hub time `due`
  void rewake();                            // a surface's next due time may have moved

  void appChanged();  // the song or a selection changed: controllers repaint (only what differs is sent)

  // ---- MIDI learn
  void learn(const std::string& target);  // the next control moved on any device is bound to target ("" = cancel)
  const std::string& learning() const { return fLearn; }
  const std::vector<Mapping>& maps() const { return fMaps; }
  void unmap(const std::string& target);
  bool learnInput(const std::string& dev, const uint8_t* b, size_t n);  // learn / mapped controls (profiles call it first)

  std::function<void()> onChanged;   // device list, on/off or a mapping changed (Controllers window repaints)
  std::string status() const;        // one line: "Core MIDI: 2 devices, Push 1 on"

 private:
  void message(const std::string& inId, const uint8_t* b, size_t n);
  void startSurface(Device& d);
  void saveMaps();
  void loadMaps();
  bool autoOn(const Device& d) const;

  std::unique_ptr<MidiSystem> fMidi;
  Model& fModel;
  frame::Prefs* fPrefs;
  std::function<double()> fClock;
  std::vector<std::unique_ptr<Device>> fDevs;
  std::vector<Mapping> fMaps;
  std::string fLearn;
  double fAsked = -1;
};

// The Push 1 Live Port (not the User Port, not Push 2/3); a virtual port never counts as one.
bool isPush1(const std::string& portName);
// Ports that are software, not hardware: IAC, Network Session, loopMIDI, "to Cubase", our own.
bool isVirtualPort(const MidiPort& p);

}  // namespace fn::ctl
