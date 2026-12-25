// Fortuan Native: what the Push's 64 pads can show like a small screen: a picture for every function, and numbers (Ilja's picks of
// 25 Dec 2026, "PI all" and NU5; docs/native-ui/push.md). A picture is drawn by a function of k: 0 to 1 while the function comes on,
// 1 to 0 while it goes off. Rows count from the top here.
#pragma once
#include <cstdint>
#include <functional>
#include <string>

namespace fn::ctl::pic {

enum Id : int8_t {
  None = -1,
  // the sixteen pages, in the order of the map of pages (4 x 4)
  Note, Drum, Chord, Session, Device, Browse, Clip, Vol, Pan, Scales, Repeat, Quantize, User, Loop, Metro, Help,
  // what else can be switched or done
  Accent, Mute, Solo, Undo, Redo, Delete, Dup, Double, New, Rec, Play, Stop, Fixed, Auto, Arp, Tap, Lock, Tick,
  Count
};
constexpr int kPages = 16;

namespace hue {
constexpr uint32_t White = 0xffffff, Red = 0xff2419, Orange = 0xff7314, Amber = 0xffad33, Yellow = 0xffe633, Lime = 0x99ff33, Green = 0x26f24d,
                   Teal = 0x1ae6b3, Cyan = 0x26ccff, Blue = 0x3373ff, Violet = 0x8c59ff, Purple = 0xcc59ff, Pink = 0xff59a6;
}
struct Info {
  const char* id;
  const char* name;
  uint32_t rgb;
};
const Info& info(Id p);
Id byId(const std::string& id);

using Set = std::function<void(int x, int y, float light, uint32_t rgb)>;  // light 0..1; places outside the pads are dropped by draw()
void draw(Id p, float k, double t, const Set& set);

// a figure five wide and seven high (0-9, A-G, S, -) with its left top corner at x, y
void figure(char c, int x, int y, float light, uint32_t rgb, const Set& set);
bool hasFigure(char c);
// the small ones, three wide and five high
void small(char c, int x, int y, float light, uint32_t rgb, const Set& set);
inline float ease(float k) { return k <= 0 ? 0 : k >= 1 ? 1 : 1 - (1 - k) * (1 - k) * (1 - k); }

}  // namespace fn::ctl::pic
