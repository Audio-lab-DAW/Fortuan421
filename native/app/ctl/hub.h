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
#include <unordered_map>
#include <vector>

#include "ctl/maps.h"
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
  std::string halt;            // why it was stopped by itself: "loop" (what we sent came straight back), "flood"
  // the guard's count of the last second
  double t0 = -10;
  int count = 0, echoes = 0;
};

class Hub {
 public:
  // clock: seconds, monotonic (the frame clock's base is fine). prefs may be null (tests).
  Hub(std::unique_ptr<MidiSystem> midi, Model& model, frame::Prefs* prefs, std::function<double()> clock);
  ~Hub();

  MidiSystem* midi() { return fMidi.get(); }
  void setMidi(std::unique_ptr<MidiSystem> m);  // another MIDI system (tests: a VirtualMidi in the whole app)
  Model& model() { return fModel; }
  frame::Prefs* prefs() { return fPrefs; }
  double now() const { return fClock(); }

  void scan();  // read the port list again (start, hot-plug)
  const std::vector<std::unique_ptr<Device>>& devices() const { return fDevs; }
  Device* find(const std::string& name);
  void setOn(const std::string& name, bool on);  // the user's switch (remembered in prefs)
  void stopAll(bool stop = true);                // nothing is read or sent, also after a restart (command ctl.stopAll)
  bool stopped() const { return fStopped; }
  // a control surface gets the values of what it moves back (motor faders, LED rings). Off until the user says so
  bool surface(const std::string& name) const;
  void setSurface(const std::string& name, bool on);
  class Push1* push();                           // the first Push 1 that is on, or null

  // timed work: the AppCore calls tick() when the wake it asked for comes due
  void tick();
  double nextDue() const;
  std::function<void(double due)> wakeAt;  // ask for one tick at hub time `due`
  void rewake();                            // a surface's next due time may have moved

  void appChanged();  // the song or a selection changed: controllers repaint (only what differs is sent)

  void appChangedSoon();  // the same on the next frame, once for many changes (safe while a controller's message is handled)

  Maps& maps() { return fMaps; }  // what each control moves, MIDI learn
  bool learnInput(const std::string& dev, const uint8_t* b, size_t n);  // learn / mapped controls (every message goes here first)

  // the last message of any device, for the Controllers window (onActivity is set only while it is open)
  struct Last { std::string dev; char type = 0; int ch = 0, num = 0, val = 0; } last;
  std::function<void()> onActivity;
  std::function<void(const std::string&)> say;  // a line for the user (linked, a device was stopped)

  std::function<void()> onChanged;   // device list, on/off or a mapping changed (Controllers window repaints)
  std::string status() const;        // one line: "Core MIDI: 2 devices, Push 1 on"

 private:
  void message(const std::string& inId, const uint8_t* b, size_t n);
  void startSurface(Device& d);
  void stopSurface(Device& d);
  bool guard(Device& d, const uint8_t* b, size_t n);  // true = drop it: an echo of what we sent, or the device was stopped
  void send(const std::string& outId, const uint8_t* b, size_t n);
  void feedback(double t);
  bool autoOn(const Device& d) const;

  std::unique_ptr<MidiSystem> fMidi;
  Model& fModel;
  frame::Prefs* fPrefs;
  std::function<double()> fClock;
  std::vector<std::unique_ptr<Device>> fDevs;
  Maps fMaps;
  std::unordered_map<uint32_t, double> fEcho;  // short messages sent, and when
  bool fStopped = false;
  double fFbAt = -1, fFbDue = -1;  // mapping feedback: the last time, the next time
  double fAsked = -1;
  double fStale = -1;  // appChangedSoon(): when it was asked
};

// The Push 1 Live Port (not the User Port, not Push 2/3); a virtual port never counts as one.
bool isPush1(const std::string& portName);
// Ports that are software, not hardware: IAC, Network Session, loopMIDI, "to Cubase", our own.
bool isVirtualPort(const MidiPort& p);

}  // namespace fn::ctl
