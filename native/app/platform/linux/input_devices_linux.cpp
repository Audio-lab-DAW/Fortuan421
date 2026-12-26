// Fortuan Native: the mice and the keyboard on Linux (input_devices.h), as the kernel lists them. What the keys write comes from
// the layout in use. A Logitech receiver is shown as itself: asking it which mouse it has needs rights a program does not have here.
#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <fstream>

#include "platform/input_devices.h"

namespace fn::platform {
namespace {
std::vector<MouseDevice> connected(bool mice) {
  std::vector<MouseDevice> out;
  std::ifstream f("/proc/bus/input/devices");
  MouseDevice m;
  bool right = false;
  auto done = [&] {
    if (right && m.vendor && std::find(out.begin(), out.end(), m) == out.end()) out.push_back(m);
    m = {};
    right = false;
  };
  for (std::string l; std::getline(f, l);) {  // one paragraph for each device
    unsigned bus = 0, v = 0, p = 0;
    if (l.empty()) done();
    else if (std::sscanf(l.c_str(), "I: Bus=%x Vendor=%x Product=%x", &bus, &v, &p) == 3) {
      if (bus == 3 || bus == 5) { m.vendor = (uint16_t)v; m.product = (uint16_t)p; }  // USB and Bluetooth
    } else if (l.rfind("N: Name=\"", 0) == 0) m.name = l.substr(9, l.size() - 10);
    else if (l.rfind("H: Handlers=", 0) == 0) right = l.find(mice ? "mouse" : "kbd") != std::string::npos;
  }
  done();
  return out;
}
}  // namespace

std::vector<MouseDevice> connectedMice() { return connected(true); }

KeyboardInfo connectedKeyboard() {
  KeyboardInfo k;
  const std::vector<MouseDevice> mice = connected(true);
  for (const MouseDevice& d : connected(false))  // a mouse that sends keys is a keyboard too: that one is not meant
    if (!d.name.empty() && std::none_of(mice.begin(), mice.end(), [&](auto& m) { return m.vendor == d.vendor && m.product == d.product; })) { k.device = d.name; break; }
  static constexpr SDL_Scancode K[49] = {SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_GRAVE, SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5, SDL_SCANCODE_6,
      SDL_SCANCODE_7, SDL_SCANCODE_8, SDL_SCANCODE_9, SDL_SCANCODE_0, SDL_SCANCODE_MINUS, SDL_SCANCODE_EQUALS, SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_E, SDL_SCANCODE_R,
      SDL_SCANCODE_T, SDL_SCANCODE_Y, SDL_SCANCODE_U, SDL_SCANCODE_I, SDL_SCANCODE_O, SDL_SCANCODE_P, SDL_SCANCODE_LEFTBRACKET, SDL_SCANCODE_RIGHTBRACKET, SDL_SCANCODE_A,
      SDL_SCANCODE_S, SDL_SCANCODE_D, SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H, SDL_SCANCODE_J, SDL_SCANCODE_K, SDL_SCANCODE_L, SDL_SCANCODE_SEMICOLON,
      SDL_SCANCODE_APOSTROPHE, SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_V, SDL_SCANCODE_B, SDL_SCANCODE_N, SDL_SCANCODE_M, SDL_SCANCODE_COMMA,
      SDL_SCANCODE_PERIOD, SDL_SCANCODE_SLASH, SDL_SCANCODE_BACKSLASH, SDL_SCANCODE_NONUSBACKSLASH};
  for (int i = 1; i < 49; ++i)
    if (const SDL_Keycode c = SDL_GetKeyFromScancode(K[i], SDL_KMOD_NONE, false); c > 32 && c < SDLK_SCANCODE_MASK) k.label[i] = SDL_GetKeyName(c);
  return k;
}
}  // namespace fn::platform
