// Fortuan Native: pictures and numbers for the Push's 64 pads (see push_pics.h).
#include "ctl/push_pics.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace fn::ctl::pic {

using namespace hue;

namespace {
constexpr Info kInfo[Count] = {
    {"note", "Notes", Orange}, {"drum", "Drums", Yellow}, {"chord", "Chord Match", Violet}, {"session", "Live", Green},
    {"device", "Device", White}, {"browse", "Browser", Teal}, {"clip", "Clip", Pink}, {"vol", "Mixer", Green},
    {"pan", "Pan", Blue}, {"scales", "Scales", Purple}, {"repeat", "Repeat", Cyan}, {"quantize", "Quantize", Teal},
    {"user", "MIDI learn", Pink}, {"loop", "Loop", Lime}, {"metro", "Metronome", Amber}, {"help", "Help", White},
    {"accent", "Accent", Orange}, {"mute", "Mute", Amber}, {"solo", "Solo", Blue}, {"undo", "Undo", Violet}, {"redo", "Redo", Violet},
    {"delete", "Delete", Red}, {"dup", "Duplicate", Lime}, {"double", "Double", Green}, {"new", "New", White}, {"rec", "Record", Red},
    {"play", "Play", Green}, {"stop", "Stop", White}, {"fixed", "Fixed length", Yellow}, {"auto", "Automation", Red},
    {"arp", "Arpeggiator", Cyan}, {"tap", "Tap tempo", White}, {"lock", "Hold", Yellow}, {"tick", "Done", Green}};

// eight rows of eight letters, a blank between them; '.' = nothing. k: how far from the left it is drawn
void rows(const Set& s, const char* t, char which, uint32_t rgb, float light, float k = 1) {
  for (int y = 0, x = 0; *t; t++) {
    if (*t == ' ') { y++; x = 0; continue; }
    if (*t == which && x / 8.f <= k) s(x, y, light, rgb);
    x++;
  }
}
int rnd(double v) { return (int)std::floor(v + .5); }
double frac(double v) { return v - std::floor(v); }

struct Fig { char c; const char* rows; };
constexpr Fig kFig[] = {
    {'0', "01110 10001 10011 10101 11001 10001 01110"}, {'1', "00100 01100 00100 00100 00100 00100 01110"},
    {'2', "01110 10001 00001 00110 01000 10000 11111"}, {'3', "01110 10001 00001 00110 00001 10001 01110"},
    {'4', "00010 00110 01010 10010 11111 00010 00010"}, {'5', "11111 10000 11110 00001 00001 10001 01110"},
    {'6', "01110 10000 11110 10001 10001 10001 01110"}, {'7', "11111 00001 00010 00100 01000 01000 01000"},
    {'8', "01110 10001 01110 10001 10001 10001 01110"}, {'9', "01110 10001 10001 01111 00001 00001 01110"},
    {'A', "01110 10001 10001 11111 10001 10001 10001"}, {'B', "11110 10001 11110 10001 10001 10001 11110"},
    {'C', "01110 10001 10000 10000 10000 10001 01110"}, {'D', "11110 10001 10001 10001 10001 10001 11110"},
    {'E', "11111 10000 11110 10000 10000 10000 11111"}, {'F', "11111 10000 11110 10000 10000 10000 10000"},
    {'G', "01110 10001 10000 10111 10001 10001 01110"}, {'S', "01111 10000 01110 00001 00001 10001 01110"},
    {'-', "00000 00000 00000 11111 00000 00000 00000"}};
constexpr Fig kSmall[] = {
    {'0', "111 101 101 101 111"}, {'1', "010 110 010 010 111"}, {'2', "111 001 111 100 111"}, {'3', "111 001 111 001 111"},
    {'4', "101 101 111 001 001"}, {'5', "111 100 111 001 111"}, {'6', "111 100 111 101 111"}, {'7', "111 001 010 010 010"},
    {'8', "111 101 111 101 111"}, {'9', "111 101 111 001 111"}, {'-', "000 000 111 000 000"}, {'A', "010 101 111 101 101"},
    {'B', "110 101 110 101 110"}, {'C', "011 100 100 100 011"}, {'D', "110 101 101 101 110"}, {'E', "111 100 110 100 111"},
    {'F', "111 100 110 100 100"}, {'G', "011 100 101 101 011"}, {'#', "101 111 101 111 101"}, {'>', "100 010 001 010 100"},
    {'S', "011 100 010 001 110"}, {'+', "000 010 111 010 000"}};
template <size_t N> const char* find(const Fig (&f)[N], char c) {
  for (auto& g : f) if (g.c == c) return g.rows;
  return nullptr;
}
void put(const char* t, int x0, int y0, float light, uint32_t rgb, const Set& set) {
  if (!t) return;
  for (int y = 0, x = 0; *t; t++) {
    if (*t == ' ') { y++; x = 0; continue; }
    if (*t == '1') set(x0 + x, y0 + y, light, rgb);
    x++;
  }
}
}  // namespace

const Info& info(Id p) { return kInfo[p < 0 || p >= Count ? Note : p]; }
Id byId(const std::string& id) {
  for (int i = 0; i < Count; i++) if (id == kInfo[i].id) return (Id)i;
  return None;
}

bool hasFigure(char c) { return find(kFig, c) != nullptr; }
void figure(char c, int x, int y, float light, uint32_t rgb, const Set& set) { put(find(kFig, c), x, y, light, rgb, set); }
void small(char c, int x, int y, float light, uint32_t rgb, const Set& set) { put(find(kSmall, c), x, y, light, rgb, set); }

void draw(Id p, float k, double t, const Set& out) {
  if (p < 0 || p >= Count) return;
  const Set s = [&out](int x, int y, float l, uint32_t rgb) { if (x >= 0 && y >= 0 && x < 8 && y < 8 && l > 0) out(x, y, std::min(1.f, l), rgb); };
  const uint32_t c = kInfo[p].rgb;
  auto block = [&](int x0, int y0, float l, uint32_t rgb) { for (int y = 0; y < 2; y++) for (int x = 0; x < 2; x++) s(x0 + x, y0 + y, l, rgb); };
  switch (p) {
    case Note:
      rows(s, "..XXXXXX ..XXXXXX ..X....X ..X....X ..X....X XXX..XXX XXX..XXX ........", 'X', c, 1, k);
      break;
    case Drum: {
      static constexpr uint32_t col[4] = {Red, Yellow, Cyan, Violet};
      for (int i = 0; i < 16; i++) {
        if (i >= k * 16.5f) break;
        const int x = (i & 3) * 2, y = 6 - (i >> 2) * 2;
        const uint32_t q = col[((i & 3) + (i >> 2)) & 3];
        s(x, y, .9f, q);
        s(x + 1, y, .45f, q);
        s(x, y + 1, .45f, q);
      }
      break;
    }
    case Chord: {
      static constexpr uint32_t col[3] = {Blue, Orange, Green};
      for (int i = 0; i < 3; i++) {
        const int x = i * 3;
        s(x, 0, 1, col[i]);
        s(x + 1, 0, 1, col[i]);
        if (k > .3f)
          for (int y = 2; y < 2 + k * 6; y++)
            if ((y + i) % 2) { s(x, y, .8f, col[i]); s(x + 1, y, .4f, col[i]); }
      }
      break;
    }
    case Session: {
      static constexpr uint32_t col[9] = {Orange, Pink, Blue, Yellow, Violet, Green, Teal, Orange, Pink};
      for (int i = 0; i < 9 && i < k * 9.5f; i++) block(i % 3 * 3, i / 3 * 3, i == 4 ? 1 : .55f, col[i]);
      break;
    }
    case Device: {
      const double e = -2.3 + 4 * k;
      for (int i = 0; i < 24; i++) {
        const double a = -2.4 + i * .209;
        s(rnd(3.5 + std::sin(a) * 3.4), rnd(3.7 - std::cos(a) * 3.4), a <= e ? 1 : .22f, a <= e ? Cyan : White);
      }
      for (int r = 0; r < 3; r++) s(rnd(3.5 + std::sin(e) * r), rnd(3.7 - std::cos(e) * r), 1, White);
      break;
    }
    case Browse: {
      const int d = k < 1 ? rnd((1 - ease(k)) * 2) : 0;
      rows([&](int x, int y, float l, uint32_t q) { s(x + d, y, l, q); }, ".XXXX... X....X.. X....X.. X....X.. .XXXX... .....XX. ......XX .......X", 'X', c, 1);
      break;
    }
    case Clip: {
      static constexpr int n[4][3] = {{0, 5, 2}, {2, 3, 2}, {4, 4, 1}, {5, 1, 3}};
      for (auto& q : n) for (int i = 0; i < q[2]; i++) if (q[0] + i < k * 8) s(q[0] + i, q[1], 1, c);
      break;
    }
    case Vol: {
      static constexpr int h[4] = {5, 3, 6, 4};
      for (int i = 0; i < 4; i++) {
        const int q = rnd(h[i] * ease(k));
        for (int j = 0; j < 8; j++) s(i * 2, 7 - j, j < q ? .55f : .12f, Green);
        s(i * 2, 7 - q, 1, White);
      }
      break;
    }
    case Pan: {
      for (int x = 0; x < 8; x++) { s(x, 3, .25f, c); s(x, 4, .25f, c); }
      const int q = rnd(6 * ease(k));
      for (int y = 2; y < 6; y++) { s(q, y, 1, c); s(q + 1, y, 1, c); }
      break;
    }
    case Scales:
      for (int x = 0; x < 8 && x < k * 8; x++) for (int y = 7 - x; y < 8; y++) s(x, y, y == 7 - x ? 1 : .3f, c);
      break;
    case Repeat:
      for (int i = 0; i < 4 && k * 4 > i; i++) for (int y = 2; y < 6; y++) s(i * 2, y, (1 - i * .2f) * ((int)std::floor(t * 8) % 4 == i ? 1 : .6f), c);
      break;
    case Quantize: {
      for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x += 2) s(x, y, .22f, White);
      static constexpr int n[6][3] = {{1, 1, 0}, {3, 2, 2}, {1, 4, 2}, {5, 5, 4}, {7, 3, 6}, {7, 6, 6}};
      for (auto& q : n) s(rnd(q[0] + (q[2] - q[0]) * ease(k)), q[1], 1, c);
      break;
    }
    case User:
      rows(s, ".XX..XX. XXXXXXXX XXXXXXXX XXXXXXXX .XXXXXX. ..XXXX.. ...XX...", 'X', c, .55f + .45f * k);
      break;
    case Loop:
      for (int i = 0; i < 20; i++) {
        const double a = i / 20. * 6.2832;
        s(rnd(3.5 + std::cos(a) * 3.3), rnd(3.5 + std::sin(a) * 3.3), frac(i / 20. - t * .8) > .55 ? 1 : .35f * k, c);
      }
      break;
    case Metro: {
      rows(s, "...XX... ...XX... ..X..X.. ..X..X.. .X....X. .X....X. XXXXXXXX XXXXXXXX", 'X', Amber, .4f);
      const double a = std::cos(t * 6.2832) * .62 * k;
      for (int i = 1; i < 6; i++) s(rnd(3.5 + std::sin(a) * (6.2 - i)), i, 1, White);
      break;
    }
    case Help:
      rows(s, "..XXXX.. .X....X. ......X. .....X.. ....X... ....X... ........ ....X...", 'X', c, 1, k * 1.1f);
      break;
    case Accent: {
      static constexpr int n[13][2] = {{0, 1}, {1, 1}, {2, 2}, {3, 2}, {4, 3}, {5, 3}, {6, 4}, {5, 5}, {4, 5}, {3, 6}, {2, 6}, {1, 7}, {0, 7}};
      for (int i = 0; i < 13; i++) if ((i < 7 ? i : 12 - i) / 6.f <= k * 1.2f) s(n[i][0], n[i][1], .5f + .5f * k, c);
      break;
    }
    case Mute:
      rows(s, "...X.... ..XX.... XXXX.... XXXX.... XXXX.... XXXX.... ..XX.... ...X....", 'X', Amber, .75f);
      if (k > .35f) rows(s, "........ ........ .....R.R ......R. .....R.R ........ ........ ........", 'R', Red, 1);
      else rows(s, "........ ......W. .......W .....W.W .....W.W .......W ......W. ........", 'W', Amber, .9f);
      break;
    case Solo:
      rows(s, "..XXXX.. .X....X. X......X X......X XX....XX XX....XX XX....XX .X....X.", 'X', c, 1, k);
      break;
    case Undo:
    case Redo: {
      static constexpr int n[16][2] = {{2, 6}, {3, 6}, {4, 6}, {5, 6}, {6, 5}, {7, 4}, {6, 3}, {5, 2}, {4, 2}, {3, 2}, {2, 2}, {1, 2}, {2, 1}, {2, 3}, {3, 0}, {3, 4}};
      for (int i = 0; i < 16; i++) if (i / 15.f <= k * 1.05f) s(p == Undo ? n[i][0] : 7 - n[i][0], n[i][1], i > 10 ? 1 : .7f, c);
      break;
    }
    case Delete: {
      const int up = k < .7f ? 1 : 0;
      for (int x = 0; x < 8; x++) s(x, 2 - up * 2, 1, c);
      rows(s, "........ ........ ........ .X....X. .X....X. .X....X. .X....X. .XXXXXX.", 'X', c, .75f);
      if (k < .75f) { s(3, rnd(1 + k * 7), 1, White); s(4, rnd(1 + k * 7), 1, White); }
      break;
    }
    case Dup: {
      const int d = rnd(ease(k) * 4);
      for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) s(x, y, .5f, c);
      for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) s(x + d, y + d, 1, c);
      break;
    }
    case Double: {
      const int w = 4 + rnd(ease(k) * 4);
      for (int x = 0; x < w; x++) for (int y = 2; y < 6; y++) s(x, y, x < 4 ? .5f : 1, c);
      break;
    }
    case New: {
      const int r = rnd(ease(k) * 3);
      for (int i = -r; i <= r + 1; i++) for (int j : {3, 4}) { s(3 + i, j, 1, c); s(j, 3 + i, 1, c); }
      break;
    }
    case Rec:
      for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) if (std::hypot(x - 3.5, y - 3.5) < 3.9 * ease(k)) s(x, y, 1, c);
      break;
    case Play:
      for (int x = 1; x < 7; x++) for (int y = 0; y < 8; y++) if (std::fabs(y - 3.5) <= (6.6 - x) * .68 && x <= 1 + k * 6) s(x, y, 1, c);
      break;
    case Stop: {
      const float r = 1 + ease(k) * 2;
      for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) if (std::max(std::fabs(x - 3.5f), std::fabs(y - 3.5f)) < r) s(x, y, .9f, c);
      break;
    }
    case Fixed: {
      const int d = rnd(ease(k) * 3);
      for (int x = 3 - d; x <= 4 + d; x++) s(x, 4, .55f, c);
      for (int y = 2; y < 7; y++) { s(3 - d, y, 1, c); s(4 + d, y, 1, c); }
      break;
    }
    case Auto: {
      static constexpr int q[8] = {6, 6, 5, 3, 1, 1, 3, 4};
      for (int x = 0; x < 8 && x <= k * 8; x++) {
        const int a = x ? q[x - 1] : q[0];
        for (int y = std::min(a, q[x]); y <= std::max(a, q[x]); y++) s(x, y, .5f, c);
        if (x % 2 == 0) s(x, q[x], 1, White);
      }
      break;
    }
    case Arp: {
      static constexpr int u[8] = {0, 2, 4, 6, 7, 6, 4, 2};
      for (int x = 0; x < 8; x++) s(x, 7 - u[x], (int)std::floor(t * 8) % 8 == x ? 1 : .45f * k, c);
      break;
    }
    case Tap:
      for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
          const float d = std::hypot(x - 3.5f, y - 3.5f);
          if (d < 1 || std::fabs(d - k * 5) < .75f) s(x, y, d < 1 ? 1 : 1 - k * .5f, c);
        }
      break;
    case Tick:
      rows(s, "........ .......X ......XX X....XX. XX..XX.. .XXXX... ..XX.... ........", 'X', c, 1, k);
      break;
    case Lock:
      if (k >= .6f) rows(s, "..XXXX.. .X....X. .X....X. ........", 'X', c, .8f);
      else rows(s, "..XXXX.. .X...... .X...... ........", 'X', c, .8f);
      rows(s, "........ ........ ........ XXXXXXXX XXX..XXX XXX..XXX XXXXXXXX", 'X', c, 1);
      break;
    default: break;
  }
}

}  // namespace fn::ctl::pic
