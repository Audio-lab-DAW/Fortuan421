// Fortuan Native: text that is drawn or measured straight with an SkFont (no paragraph), and cutting names.
//
// Skia on the Mac ends the app when it is given text that is not whole UTF-8 (1.821: a track called "Riff 169
// (bounced) · Other", cut one byte at a time to fit its row, left half of the "·"). Linux and Windows do not. So:
//   - cut a name with cut() or pop(), never with substr() or pop_back(): they keep characters whole;
//   - draw and measure with draw() and width(), never with SkCanvas/SkFont directly: they repair broken text first and
//     count it, and the tests check that count is 0.
#pragma once
#include <algorithm>
#include <atomic>
#include <string>
#include <string_view>

#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"

namespace fn::utf8 {
// how long the character at i is, 0 when the bytes there are not a whole one
inline size_t charLen(std::string_view s, size_t i) {
  const auto b = [&](size_t k) { return k < s.size() ? (unsigned char)s[k] : 0u; };
  const unsigned a = b(i), n = b(i + 1);
  const size_t len = a < 0x80 ? 1 : a >= 0xC2 && a <= 0xDF ? 2 : (a & 0xF0) == 0xE0 ? 3 : a >= 0xF0 && a <= 0xF4 ? 4 : 0;
  for (size_t k = 1; k < len; ++k)
    if ((b(i + k) & 0xC0) != 0x80) return 0;
  // too long a spelling, half of a UTF-16 pair, above the last character
  if ((a == 0xE0 && n < 0xA0) || (a == 0xED && n > 0x9F) || (a == 0xF0 && n < 0x90) || (a == 0xF4 && n > 0x8F)) return 0;
  return len;
}
inline bool valid(std::string_view s) {
  for (size_t i = 0; i < s.size();) {
    const size_t n = charLen(s, i);
    if (!n) return false;
    i += n;
  }
  return true;
}
// every broken byte becomes the replacement sign
inline std::string fix(std::string_view s) {
  std::string o;
  for (size_t i = 0; i < s.size();) {
    const size_t n = charLen(s, i);
    if (n) o.append(s.substr(i, n)); else o += "\xEF\xBF\xBD";
    i += n ? n : 1;
  }
  return o;
}
// broken texts that reached draw() or width() so far
inline std::atomic<int>& broken() { static std::atomic<int> n{0}; return n; }

// the first maxBytes bytes at most, in whole characters
inline std::string cut(const std::string& s, size_t maxBytes) {
  if (s.size() <= maxBytes) return s;
  size_t k = maxBytes;
  while (k > 0 && ((unsigned char)s[k] & 0xC0) == 0x80) --k;
  return s.substr(0, k);
}
// takes the last character off
inline void pop(std::string& s) {
  while (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0x80) s.pop_back();
  if (!s.empty()) s.pop_back();
}

inline float width(const SkFont& f, std::string_view s) {
  if (valid(s)) return f.measureText(s.data(), s.size(), SkTextEncoding::kUTF8);
  ++broken();
  const std::string t = fix(s);
  return f.measureText(t.data(), t.size(), SkTextEncoding::kUTF8);
}
inline void draw(SkCanvas* c, std::string_view s, float x, float y, const SkFont& f, const SkPaint& p) {
  if (valid(s)) { c->drawSimpleText(s.data(), s.size(), SkTextEncoding::kUTF8, x, y, f, p); return; }
  ++broken();
  const std::string t = fix(s);
  c->drawSimpleText(t.data(), t.size(), SkTextEncoding::kUTF8, x, y, f, p);
}

// Numbers that count (a clock, a tempo, a position) in the text typeface: every digit and every space stands in a cell
// of one width, the widest digit's, so a number that runs does not shake. Other signs keep their own width.
inline float digitCell(const SkFont& f) {
  float w = 0;
  for (char d = '0'; d <= '9'; ++d) w = std::max(w, f.measureText(&d, 1, SkTextEncoding::kUTF8));
  return w;
}
inline float digitsWidth(const SkFont& f, std::string_view s) {
  const float cell = digitCell(f);
  float w = 0;
  for (char ch : s) w += (ch >= '0' && ch <= '9') || ch == ' ' ? cell : f.measureText(&ch, 1, SkTextEncoding::kUTF8);
  return w;
}
inline void drawDigits(SkCanvas* c, std::string_view s, float x, float y, const SkFont& f, const SkPaint& p) {
  const float cell = digitCell(f);
  for (char ch : s) {
    if (ch == ' ') { x += cell; continue; }
    const float w = f.measureText(&ch, 1, SkTextEncoding::kUTF8);
    const bool digit = ch >= '0' && ch <= '9';
    c->drawSimpleText(&ch, 1, SkTextEncoding::kUTF8, digit ? x + (cell - w) / 2 : x, y, f, p);
    x += digit ? cell : w;
  }
}
}  // namespace fn::utf8
