// Fortuan Native: how the macro devices talk (decks/models.h). Pure translation, no device is opened here: what to send for a
// picture, a light or the brightness, and what a message from the device means. One Proto belongs to one open device and is used on
// that device's own thread (decks/link.h).
//
// The languages are not published by most makers. They were worked out from these open libraries, whose authors measured them on the
// real devices: node-elgato-stream-deck and node-loupedeck (Julian Waller, MIT), loupedeck (foxxyz, MIT), mirajazz and the opendeck
// plug-ins for Ajazz (4ndv), node-logitech-mx-creative-console (Julian Waller, MIT), tuxbox (Scott Bowman, MIT), ShuttleControlUSB
// (MIT), xkeys (SuperFlyTV, MIT) and mx-creative-console (shensquared).
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "decks/models.h"

namespace fn::decks {

struct Image {                 // opaque, rows from the top
  int w = 0, h = 0;
  std::vector<uint8_t> rgba;
};

struct Packet {
  enum class To : uint8_t { Report, Feature } to = To::Report;  // a serial line knows only one kind
  std::vector<uint8_t> bytes;                                   // the first is the report's number (0 = it has none)
  std::function<bool(const uint8_t*, size_t)> answer;           // wait for a message that says true to this before the next packet
  int pauseMs = 0;                                              // and at least this long
};
using Packets = std::vector<Packet>;

struct Event {
  enum What : uint8_t { Down, Up, Tap, Turn, Swipe, Ring } what = Down;
  int control = -1;  // index into Model::controls; Swipe: -1
  int value = 0;     // Turn: steps, to the right is more; Swipe: -1 or 1; Ring: how far it is turned, -7 .. 7
  bool operator==(const Event&) const = default;
};

class Proto {
 public:
  explicit Proto(const Model& m) : fM(m) {}
  virtual ~Proto() = default;
  const Model& model() const { return fM; }
  virtual bool serial() const { return false; }
  virtual int baud() const { return 0; }
  virtual Packets start() { return {}; }
  virtual Packets stop() { return {}; }                          // the device as it is when nothing uses it
  virtual Packets picture(int control, const Image& i) { return {}; }
  virtual Packets light(int control, uint32_t rgb) { return {}; }
  virtual Packets brightness(int percent) { return {}; }
  virtual Packets shown() { return {}; }                         // after a run of pictures and lights
  virtual Packets alive() { return {}; }                         // every aliveSeconds()
  virtual int aliveSeconds() const { return 0; }                 // 0 = it needs no such thing
  // a message: for HID the first byte is the report's number, 0 where there is none; from a serial line any piece of the stream
  virtual void read(const uint8_t* b, size_t n, std::vector<Event>& out) = 0;

 protected:
  int withCode(Part p, int code) const;                          // the control, -1 = none
  void held(const std::vector<int>& down, const std::function<bool(const Control&)>& mine, std::vector<Event>& out);  // which are down now
  const Model& fM;
  std::vector<int> fDown;
};

std::unique_ptr<Proto> makeProto(const Model& m);

// ---- pictures as the devices want them (also used by the tests)
struct Turned { bool swap = false, flipX = false, flipY = false; };  // flipped after x and y changed places
Image turned(const Image& i, Turned t);
std::vector<uint8_t> jpeg(const Image& i, int quality = 92);
std::vector<uint8_t> bmp(const Image& i, int pixelsPerMetre);
std::vector<uint8_t> rgb565(const Image& i, bool bigEndian);

}  // namespace fn::decks
