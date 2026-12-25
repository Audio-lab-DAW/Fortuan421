// Fortuan Native (task NUI stage 12): MIDI in and out. One small contract the platform fills (Core MIDI on Mac, Windows
// MIDI (WinMM) on Windows) and a virtual one for the headless tests. The backend hands every incoming message to the app
// on the UI thread (it posts from its own MIDI thread), so the controller code never takes a lock and reacts the moment
// a message arrives, without waiting for a display frame. Ports come and go (hot-plug): changed() is called, the hub
// rescans. Nothing polls.
#pragma once
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace fn::ctl {

// When the message being handled came in (steady clock, ns), 0 = now. The backends set it around onMessage / onSync, so a
// note is recorded where it was played even when the UI thread was busy for a moment.
inline int64_t& midiEventNs() { static int64_t t = 0; return t; }
inline int64_t midiNowNs() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
inline double midiEventAge() { return midiEventNs() ? std::clamp((double)(midiNowNs() - midiEventNs()) * 1e-9, 0.0, 1.0) : 0; }  // seconds
struct MidiEventTime {  // for one message
  explicit MidiEventTime(int64_t ns) { midiEventNs() = ns; }
  ~MidiEventTime() { midiEventNs() = 0; }
};

struct MidiPort {
  std::string id;        // stable while plugged in ("in:<uid>" / "out:<uid>")
  std::string name;      // "Ableton Push Live Port"
  std::string maker;     // "Ableton" (empty when the system does not say)
  bool input = true;
  bool isVirtual = false;  // IAC, Network Session, loopMIDI, another app's port: never turned on by itself
};

class MidiSystem {
 public:
  virtual ~MidiSystem() = default;
  virtual std::string name() const = 0;  // "Core MIDI", "Windows MIDI", "virtual"
  virtual std::string error() const { return {}; }  // why MIDI could not start ("" = running)
  virtual std::vector<MidiPort> ports() = 0;
  virtual bool open(const std::string& portId) = 0;  // input: messages start arriving; output: send() works
  virtual void close(const std::string& portId) = 0;
  virtual bool send(const std::string& outId, const uint8_t* bytes, size_t n) = 0;  // one complete message (or SysEx)
  // UI thread: one complete message from an open input (SysEx whole, running status already expanded)
  std::function<void(const std::string& inId, const uint8_t* bytes, size_t n)> onMessage;
  std::function<void()> onPortsChanged;  // UI thread: a device was plugged in or out
  // UI thread (task NGP8): MIDI clock and time code from an open input, kept away from onMessage (controllers and MIDI
  // learn never see them): F8 clock, FA start, FB continue, FC stop (one byte each), F2 song position (3), F1 time code
  // quarter frame (2) and the time code full frame SysEx (F0 7F xx 01 01 hh mm ss ff F7).
  std::function<void(const std::string& inId, const uint8_t* bytes, size_t n)> onSync;
};

// The messages that go to onSync instead of onMessage.
inline bool isSyncMessage(const uint8_t* b, size_t n) {
  if (!n) return false;
  if (b[0] == 0xF8 || b[0] == 0xFA || b[0] == 0xFB || b[0] == 0xFC || b[0] == 0xF1 || b[0] == 0xF2) return true;
  return n == 10 && b[0] == 0xF0 && b[1] == 0x7F && b[3] == 0x01 && b[4] == 0x01;
}
// send() may be called from another thread than the UI thread (the clock sender): the platform backends lock their
// port tables for that.

// Core MIDI / WinMM when the program was built for that platform; nullptr elsewhere (Linux: no MIDI yet).
std::unique_ptr<MidiSystem> makePlatformMidi();

// For tests (and the browser build): ports made up by the test; sent messages are kept, incoming ones injected.
class VirtualMidi : public MidiSystem {
 public:
  std::string name() const override { return "virtual"; }
  std::vector<MidiPort> ports() override { return fPorts; }
  bool open(const std::string& id) override;
  void close(const std::string& id) override;
  bool send(const std::string& outId, const uint8_t* b, size_t n) override;

  void plug(MidiPort in, MidiPort out);   // a device with one input and one output (out.id may be empty)
  void setPorts(std::vector<MidiPort> p) { fPorts = std::move(p); if (onPortsChanged) onPortsChanged(); }  // the whole list
  void unplug(const std::string& name);
  void inject(const std::string& inId, std::vector<uint8_t> msg);  // as if it came from the device (sync goes to onSync)
  bool isOpen(const std::string& id) const;
  struct Sent { std::string port; std::vector<uint8_t> b; int64_t at = 0; };  // at = when it was sent (midiNowNs)
  std::vector<Sent> sent;  // everything sent, in order (tests clear it)

 private:
  std::vector<MidiPort> fPorts;
  std::vector<std::string> fOpen;
};

}  // namespace fn::ctl
