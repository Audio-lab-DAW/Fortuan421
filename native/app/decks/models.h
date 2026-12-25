// Fortuan Native: macro devices (Ilja, 25 Dec 2026: "if there is a Loupedeck connected, that you can add things on that as well.
// And any other similar macro devices"): Stream Deck, Loupedeck, Razer Stream Controller, Mirabox and Ajazz, Logitech MX Creative
// Console, TourBox, Contour Shuttle, X-keys, PowerMate. This file holds what each one looks like: its parts with their place and
// size, in the pixels of its own screen where it has one, and the numbers it is found by. How they talk is in proto.h.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "include/core/SkColor.h"
#include "include/core/SkRect.h"

namespace fn::decks {

enum class Talk : uint8_t { None, StreamDeck1, StreamDeck2, Loupedeck, Mirabox, MxKeypad, MxDialpad, Shuttle, TourBox, XKeys, PowerMate, Typing };

enum class Part : uint8_t {
  Key,     // a key with a small screen
  Button,  // a plain button, or one with a coloured light
  Dial,    // turns, and most can be pressed
  Ring,    // a spring ring: how far it is turned is how fast it goes
  Read,    // a piece of a screen that only shows: what a dial does, or the page. A touch on it is a press of its dial
};

struct Control {
  Part part = Part::Button;
  std::string name;           // "Key 1", "Top left dial"
  SkRect r;                   // where it is, in the model's units
  int code = 0;               // its number in the device's own language
  int px = 0, py = 0;         // its screen, 0 = none
  bool light = false;         // it has a light of its own that takes any colour
  bool round = false;
  bool presses = true;        // a dial that can be pressed
  int dial = -1;              // Read: the control it tells about; -1 = the page
  std::string print;          // what is printed on it by its maker
  bool acts() const { return part != Part::Read; }
};

struct Model {
  std::string id, brand, name;
  Talk talk = Talk::None;
  float w = 0, h = 0;                    // the box of the whole device
  std::vector<Control> controls;
  SkRect glass = SkRect::MakeEmpty();    // the black plate around the screens
  float corner = 30;
  SkColor body = 0xff1b1c1f, plate = 0xff08090a, cap = 0xff2b2d31;  // colour: the real device's own
  std::vector<uint32_t> ids;             // vendor << 16 | product
  int kind = 0;                          // what the protocol has to know: its version, or which of its devices this is
  std::string program;                   // the maker's own program that also wants it: "Elgato Stream Deck"
  std::string process;                   // what of it runs, where that has another name
  std::string full() const { return brand + " " + name; }
  bool screens() const { for (auto& c : controls) if (c.px) return true; return false; }
  bool lights() const { for (auto& c : controls) if (c.light) return true; return false; }
};

const std::vector<Model>& models();
const Model* model(const std::string& id);                    // nullptr = none
const Model* modelOf(uint16_t vendor, uint16_t product);      // nullptr = not one of these
// a small pad that types keys of the keyboard: a plain drawing with this many keys
Model typingPad(int keys);

}  // namespace fn::decks
