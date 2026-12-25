// Fortuan Native: how the macro devices talk (decks/proto.h).
#include "decks/proto.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <utility>

#include "include/core/SkPixmap.h"
#include "include/core/SkStream.h"
#include "include/encode/SkJpegEncoder.h"

namespace fn::decks {

// ============================================================================================ pictures
Image turned(const Image& i, Turned t) {
  if (!t.swap && !t.flipX && !t.flipY) return i;
  Image o;
  o.w = t.swap ? i.h : i.w;
  o.h = t.swap ? i.w : i.h;
  o.rgba.resize(i.rgba.size());
  for (int y = 0; y < o.h; ++y)
    for (int x = 0; x < o.w; ++x) {
      int sx = t.flipX ? o.w - 1 - x : x, sy = t.flipY ? o.h - 1 - y : y;
      if (t.swap) std::swap(sx, sy);
      std::memcpy(&o.rgba[((size_t)y * (size_t)o.w + (size_t)x) * 4], &i.rgba[((size_t)sy * (size_t)i.w + (size_t)sx) * 4], 4);
    }
  return o;
}

std::vector<uint8_t> jpeg(const Image& i, int quality) {
  SkDynamicMemoryWStream out;
  SkPixmap p(SkImageInfo::Make(i.w, i.h, kRGBA_8888_SkColorType, kOpaque_SkAlphaType), i.rgba.data(), (size_t)i.w * 4);
  SkJpegEncoder::Options o;
  o.fQuality = quality;
  if (!SkJpegEncoder::Encode(&out, p, o)) return {};
  std::vector<uint8_t> v(out.bytesWritten());
  out.copyTo(v.data());
  return v;
}

static void le(std::vector<uint8_t>& v, size_t at, uint32_t n, int bytes) {
  for (int k = 0; k < bytes; ++k) v[at + (size_t)k] = (uint8_t)(n >> (8 * k));
}
static void be(std::vector<uint8_t>& v, size_t at, uint32_t n, int bytes) {
  for (int k = 0; k < bytes; ++k) v[at + (size_t)k] = (uint8_t)(n >> (8 * (bytes - 1 - k)));
}

// the rows stay as they are given: these devices read a BMP from its first row on, and the picture is turned to fit that
std::vector<uint8_t> bmp(const Image& i, int ppm) {
  const uint32_t n = (uint32_t)(i.w * i.h * 3);
  std::vector<uint8_t> v(54 + n);
  v[0] = 'B';
  v[1] = 'M';
  le(v, 2, n + 54, 4);
  le(v, 10, 54, 4);
  le(v, 14, 40, 4);
  le(v, 18, (uint32_t)i.w, 4);
  le(v, 22, (uint32_t)i.h, 4);
  le(v, 26, 1, 2);
  le(v, 28, 24, 2);
  le(v, 34, n, 4);
  le(v, 38, (uint32_t)ppm, 4);
  le(v, 42, (uint32_t)ppm, 4);
  for (size_t k = 0; k < (size_t)(i.w * i.h); ++k)
    for (size_t c = 0; c < 3; ++c) v[54 + k * 3 + c] = i.rgba[k * 4 + 2 - c];
  return v;
}

std::vector<uint8_t> rgb565(const Image& i, bool big) {
  std::vector<uint8_t> v((size_t)(i.w * i.h) * 2);
  for (size_t k = 0; k < v.size() / 2; ++k) {
    const uint8_t* p = &i.rgba[k * 4];
    const uint16_t c = (uint16_t)((p[0] >> 3) << 11 | (p[1] >> 2) << 5 | p[2] >> 3);
    v[k * 2 + (big ? 0 : 1)] = (uint8_t)(c >> 8);
    v[k * 2 + (big ? 1 : 0)] = (uint8_t)c;
  }
  return v;
}

// ============================================================================================ what they share
int Proto::withCode(Part p, int code) const {
  for (size_t i = 0; i < fM.controls.size(); ++i) if (fM.controls[i].part == p && fM.controls[i].code == code) return (int)i;
  return -1;
}

void Proto::held(const std::vector<int>& down, const std::function<bool(const Control&)>& mine, std::vector<Event>& out) {
  for (size_t k = 0; k < fDown.size();) {
    const int c = fDown[k];
    if (mine(fM.controls[(size_t)c]) && std::find(down.begin(), down.end(), c) == down.end()) {
      out.push_back({Event::Up, c, 0});
      fDown.erase(fDown.begin() + (long)k);
    } else ++k;
  }
  for (int c : down)
    if (c >= 0 && std::find(fDown.begin(), fDown.end(), c) == fDown.end()) {
      fDown.push_back(c);
      out.push_back({Event::Down, c, 0});
    }
}

namespace {
using Bytes = std::vector<uint8_t>;
Packet report(Bytes b) { return {Packet::To::Report, std::move(b), {}}; }
Packet feature(Bytes b, size_t size) {
  b.resize(size);
  return {Packet::To::Feature, std::move(b), {}};
}
bool isKey(const Control& c) { return c.part == Part::Key || c.part == Part::Button; }
bool isDial(const Control& c) { return c.part == Part::Dial; }
int u16(const uint8_t* b) { return b[0] | b[1] << 8; }
int u16b(const uint8_t* b) { return b[0] << 8 | b[1]; }

// ============================================================================================ Stream Deck
// the first ones: BMP pictures, one byte per key
class StreamDeck1 : public Proto {
 public:
  using Proto::Proto;
  Packets start() override { return {feature({0x0b, 0x63}, 17)}; }
  Packets stop() override { return start(); }
  Packets brightness(int p) override { return {feature({0x05, 0x55, 0xaa, 0xd1, 0x01, (uint8_t)std::clamp(p, 0, 100)}, 17)}; }
  Packets picture(int control, const Image& i) override {
    const Control& c = fM.controls[(size_t)control];
    const bool first = fM.kind == 1;
    const Bytes data = first ? bmp(turned(i, {false, true, false}), 3780) : bmp(turned(i, {true, false, true}), 2835);
    const size_t packet = first ? 8191 : 1024, room = packet - 16, piece = first ? data.size() / 2 : room;  // the very first one takes two equal halves
    Packets out;
    for (size_t at = 0, part = first ? 1 : 0; at < data.size(); at += piece, ++part) {
      const size_t n = std::min(piece, data.size() - at);
      Bytes b(packet);
      b[0] = 0x02;
      b[1] = 0x01;
      b[2] = (uint8_t)part;
      b[4] = at + n >= data.size();
      b[5] = (uint8_t)(number(c.code) + 1);
      std::copy_n(data.begin() + (long)at, n, b.begin() + 16);
      out.push_back(report(std::move(b)));
    }
    return out;
  }
  void read(const uint8_t* b, size_t n, std::vector<Event>& out) override {
    if (n < 2 || b[0] != 0x01) return;
    std::vector<int> down;
    for (size_t i = 0; i < fM.controls.size(); ++i) {
      const size_t at = 1 + (size_t)number(fM.controls[i].code);
      if (at < n && b[at]) down.push_back((int)i);
    }
    held(down, isKey, out);
  }

 private:
  int number(int key) const { return fM.kind == 1 ? key / 5 * 5 + 4 - key % 5 : key; }  // the very first one counts its rows from the right
};

// all since: JPEG pictures, dials and touch strips. kind 2 = Stream Deck +, 3 = + XL, 4 = Studio
class StreamDeck2 : public Proto {
 public:
  using Proto::Proto;
  Packets start() override { return fM.screens() ? Packets{feature({0x03, 0x02}, 32)} : Packets(); }
  Packets stop() override { return start(); }
  Packets brightness(int p) override { return fM.screens() ? Packets{feature({0x03, 0x08, (uint8_t)std::clamp(p, 0, 100)}, 32)} : Packets(); }
  Packets light(int control, uint32_t c) override {
    const Control& k = fM.controls[(size_t)control];
    const uint8_t r = (uint8_t)(c >> 16), g = (uint8_t)(c >> 8), b = (uint8_t)c;
    if (k.part == Part::Dial) {  // the Studio: a lamp in the dial and a ring of 24 around it
      Bytes ring(1024);
      ring[0] = 0x02;
      ring[1] = 0x0f;
      ring[2] = (uint8_t)k.code;
      for (size_t i = 0; i < 24; ++i) ring[3 + i * 3] = r, ring[4 + i * 3] = g, ring[5 + i * 3] = b;
      Bytes lamp(1024);
      const uint8_t head[6] = {0x02, 0x10, (uint8_t)k.code, r, g, b};
      std::copy_n(head, 6, lamp.begin());
      return {report(std::move(lamp)), report(std::move(ring))};
    }
    return {feature({0x03, 0x06, (uint8_t)k.code, r, g, b}, 32)};
  }
  Packets picture(int control, const Image& i) override {
    const Control& c = fM.controls[(size_t)control];
    const bool xl = fM.kind == 3, straight = fM.kind == 2 || fM.kind == 4;
    const Bytes data = jpeg(turned(i, xl ? Turned{true, false, true} : straight ? Turned{} : Turned{false, true, true}));
    const bool strip = c.part == Part::Read && c.dial >= 0;
    const size_t head = strip ? 16 : 8, room = 1024 - head;
    Packets out;
    for (size_t at = 0, part = 0; at < data.size(); at += room, ++part) {
      const size_t n = std::min(room, data.size() - at);
      const uint8_t last = at + n >= data.size();
      Bytes b(1024);
      b[0] = 0x02;
      if (strip) {
        b[1] = 0x0c;
        le(b, 2, (uint32_t)(c.code * c.px), 2);
        le(b, 6, (uint32_t)i.w, 2);  // as it is seen, also where the picture itself lies on its side (+ XL)
        le(b, 8, (uint32_t)i.h, 2);
        b[10] = last;
        le(b, 11, (uint32_t)part, 2);
        le(b, 13, (uint32_t)n, 2);
      } else {
        b[1] = c.part == Part::Read ? 0x0b : 0x07;
        b[2] = c.part == Part::Read ? 0 : (uint8_t)c.code;
        b[3] = last;
        le(b, 4, (uint32_t)n, 2);
        le(b, 6, (uint32_t)part, 2);
      }
      std::copy_n(data.begin() + (long)at, n, b.begin() + (long)head);
      out.push_back(report(std::move(b)));
    }
    return out;
  }
  void read(const uint8_t* b, size_t n, std::vector<Event>& out) override {
    if (n < 5 || b[0] != 0x01) return;
    const uint8_t* d = b + 1;  // without the report's number
    --n;
    if (d[0] == 0x00) {
      std::vector<int> down;
      for (size_t i = 0; i < fM.controls.size(); ++i) {
        const Control& c = fM.controls[i];
        if (isKey(c) && 3 + (size_t)c.code < n && d[3 + c.code]) down.push_back((int)i);
      }
      held(down, isKey, out);
    } else if (d[0] == 0x02 && n >= 9) {
      if (d[3] == 3 && n >= 13) {
        const int by = u16(d + 9) - u16(d + 5);
        if (std::abs(by) > 40) out.push_back({Event::Swipe, -1, by < 0 ? 1 : -1});  // pulled to the left: the next page
      } else if (d[3] == 1 || d[3] == 2) {
        const int c = withCode(Part::Read, u16(d + 5) / 200);
        if (c >= 0) out.push_back({Event::Tap, c, 0});
      }
    } else if (d[0] == 0x03) {
      std::vector<int> down;
      for (size_t i = 0; i < fM.controls.size(); ++i) {
        const Control& c = fM.controls[i];
        if (!isDial(c) || 4 + (size_t)c.code >= n) continue;
        const uint8_t v = d[4 + c.code];
        if (d[3] == 1 && v) out.push_back({Event::Turn, (int)i, (int8_t)v});
        if (d[3] == 0 && v) down.push_back((int)i);
      }
      if (d[3] == 0) held(down, isDial, out);
    }
  }
};

// ============================================================================================ Loupedeck
// a web socket over a serial line. kind 0 = Live, 1 = Live S, 2 = CT, 3 = the first CT, 4 = Razer Stream Controller X
class Loupedeck : public Proto {
 public:
  using Proto::Proto;
  bool serial() const override { return true; }
  int baud() const override { return 256000; }
  Packets start() override {
    static const char hello[] = "GET /index.html\nHTTP/1.1\nConnection: Upgrade\nUpgrade: websocket\nSec-WebSocket-Key: 123abc\n\n";
    Packet p = report(Bytes(hello, hello + sizeof hello - 1));
    p.answer = [](const uint8_t* b, size_t n) { return n >= 4 && std::memcmp(b, "HTTP", 4) == 0; };
    fIn.clear();
    return {p};
  }
  Packets stop() override {
    Packets v = brightness(50);
    v.push_back(message(0x06, {}));  // its own look again
    v.push_back(report({0x88, 0x80, 0, 0, 0, 0}));
    return v;
  }
  Packets brightness(int p) override { return {message(0x09, {(uint8_t)std::clamp((p + 5) / 10, 0, 10)})}; }
  Packets light(int control, uint32_t c) override {
    return {message(0x02, {(uint8_t)fM.controls[(size_t)control].code, (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c})};
  }
  Packets picture(int control, const Image& i) override {
    const Control& c = fM.controls[(size_t)control];
    char screen = 'M';
    int x = 0, y = 0;
    place(c, screen, x, y);
    Bytes b(10);
    b[1] = (uint8_t)screen;
    be(b, 2, (uint32_t)x, 2);
    be(b, 4, (uint32_t)y, 2);
    be(b, 6, (uint32_t)i.w, 2);
    be(b, 8, (uint32_t)i.h, 2);
    const Bytes px = rgb565(i, screen == 'W');
    b.insert(b.end(), px.begin(), px.end());
    if (fDrawn.find(screen) == std::string::npos) fDrawn += screen;
    return {message(0x10, b)};
  }
  Packets shown() override {
    Packets v;
    for (char s : std::exchange(fDrawn, {})) v.push_back(message(0x0f, {0, (uint8_t)s}));
    return v;
  }
  void read(const uint8_t* b, size_t n, std::vector<Event>& out) override {
    fIn.insert(fIn.end(), b, b + n);
    size_t at = 0;
    while (at + 2 <= fIn.size()) {
      if (fIn[at] != 0x82) { ++at; continue; }  // the handshake's text, or a piece that was cut
      const size_t len = fIn[at + 1];
      if (at + 2 + len > fIn.size()) break;
      if (len >= 3) one(&fIn[at + 2], len, out);
      at += 2 + len;
    }
    fIn.erase(fIn.begin(), fIn.begin() + (long)std::min(at, fIn.size()));
  }

 private:
  Packet message(uint8_t what, const Bytes& body) {
    fNumber = fNumber % 255 + 1;
    const size_t n = body.size() + 3;
    Bytes b;
    if (n > 0xff) {
      b.resize(14);
      b[0] = 0x82;
      b[1] = 0xff;
      be(b, 6, (uint32_t)n, 4);
    } else b = {0x82, (uint8_t)(0x80 + n), 0, 0, 0, 0};
    b.insert(b.end(), {(uint8_t)std::min<size_t>(n, 0xff), what, fNumber});
    b.insert(b.end(), body.begin(), body.end());
    Packet p = report(std::move(b));
    // it says when it is done with a picture; more than it can take meanwhile gets lost
    if (what == 0x10 || what == 0x0f)
      p.answer = [id = fNumber, what](const uint8_t* m, size_t k) {
        for (size_t i = 0; i + 4 < k; ++i) if (m[i] == 0x82 && m[i + 3] == what && m[i + 4] == id) return true;
        return false;
      };
    return p;
  }
  // where a control's picture lies on which screen
  void place(const Control& c, char& screen, int& x, int& y) const {
    if (c.part == Part::Dial) { screen = 'W'; return; }
    const int col = fM.kind == 1 || fM.kind == 4 ? 5 : 4, k = fM.kind;
    if (c.part == Part::Read) {
      const bool right = c.code >= 3;
      if (k == 3) screen = right ? 'R' : 'L';
      else x = right ? 420 : 0;
      y = c.code % 3 * 90;
      return;
    }
    if (k == 4) { x = c.code % col * 96; y = c.code / col * 96; return; }
    x = (k == 1 ? 18 : 60) + 90 * (c.code % col) + (k == 1 ? 0 : 5);
    y = 90 * (c.code / col) + 5;
    if (k == 3) { screen = 'A'; x -= 60; }
  }
  int touched(int x, int y) const {
    if (fM.kind == 1) {
      const int col = (x - 13) / 90;
      return x < 13 || col > 4 || y >= 270 ? -1 : withCode(Part::Key, y / 90 * 5 + col);
    }
    if (x < 60) return withCode(Part::Read, std::min(2, y / 90));
    if (x >= 420) return withCode(Part::Read, 3 + std::min(2, y / 90));
    return withCode(Part::Key, std::min(2, y / 90) * 4 + (x - 60) / 90);
  }
  void one(const uint8_t* m, size_t n, std::vector<Event>& out) {
    const uint8_t what = m[1];
    const uint8_t* d = m + 3;
    n -= 3;
    if (what == 0x00 && n >= 2) {
      int c = -1;
      if (fM.kind == 4 && d[0] >= 0x1b) c = withCode(Part::Key, d[0] - 0x1b);
      else if (c = withCode(Part::Button, d[0]); c < 0 && d[0]) c = withCode(Part::Dial, d[0]);
      if (c >= 0) press(c, d[1] == 0, out);
    } else if (what == 0x01 && n >= 2) {
      if (const int c = withCode(Part::Dial, d[0]); c >= 0 && d[1]) out.push_back({Event::Turn, c, (int8_t)d[1]});
    } else if ((what == 0x4d || what == 0x6d) && n >= 6 && fM.kind != 4) {
      const int x = u16b(d + 1), y = u16b(d + 3), id = d[5];
      Touch* t = nullptr;
      for (Touch& k : fTouch) if (k.id == id) t = &k;
      if (what == 0x4d) {
        if (t) { t->x = x; t->y = y; return; }
        const int c = touched(x, y);
        fTouch.push_back({id, c, x, x, y, y});
        if (c >= 0 && fM.controls[(size_t)c].part == Part::Key) press(c, true, out);
      } else if (t) {
        const Touch k = *t;
        fTouch.erase(fTouch.begin() + (t - fTouch.data()));
        if (k.c < 0) return;
        if (fM.controls[(size_t)k.c].part == Part::Key) press(k.c, false, out);
        else if (std::abs(y - k.y0) > 60) out.push_back({Event::Swipe, -1, y < k.y0 ? 1 : -1});
        else out.push_back({Event::Tap, k.c, 0});
      }
    }
  }
  void press(int c, bool down, std::vector<Event>& out) {
    const auto it = std::find(fDown.begin(), fDown.end(), c);
    if (down == (it != fDown.end())) return;
    if (down) fDown.push_back(c); else fDown.erase(it);
    out.push_back({down ? Event::Down : Event::Up, c, 0});
  }
  struct Touch { int id, c, x0, x, y0, y; };
  std::vector<Touch> fTouch;
  Bytes fIn;
  uint8_t fNumber = 0;
  std::string fDrawn;
};

// ============================================================================================ Mirabox, Ajazz and the like
class Mirabox : public Proto {
 public:
  using Proto::Proto;
  Packets start() override {
    Packets v{say("DIS"), say("LIG")};
    v.push_back(say("CLE", {0, 0, 0, 0xff}));
    if (fM.kind >= 2) v.push_back(say("STP"));
    return v;
  }
  Packets stop() override { return {say("CLE", {0, 0, 'D', 'C'}), say("HAN")}; }
  Packets brightness(int p) override { return {say("LIG", {0, 0, (uint8_t)std::clamp(p, 0, 100)})}; }
  Packets picture(int control, const Image& i) override {
    const Control& c = fM.controls[(size_t)control];
    const Bytes data = jpeg(turned(i, !hasDials() ? Turned{true, false, true} : fM.kind == 3 ? Turned{true, true, false} : Turned{}), 90);
    Packets v{say("BAT", {0, 0, (uint8_t)(data.size() >> 8), (uint8_t)data.size(), (uint8_t)(c.code + 1)})};
    for (size_t at = 0; at < data.size(); at += size()) {
      Bytes b(1 + size());
      std::copy_n(data.begin() + (long)at, std::min(size(), data.size() - at), b.begin() + 1);
      v.push_back(report(std::move(b)));
    }
    return v;
  }
  Packets shown() override { return {say("STP")}; }
  Packets alive() override { return {say("CONNECT")}; }
  int aliveSeconds() const override { return 10; }
  void read(const uint8_t* b, size_t n, std::vector<Event>& out) override {
    size_t at = 0;
    while (at < 2 && !(at + 3 <= n && std::memcmp(b + at, "ACK", 3) == 0)) ++at;
    if (at == 2 || at + 11 > n) return;
    const int code = b[at + 9];
    const bool down = fM.kind < 3 || b[at + 10] != 0;  // the older ones say nothing when a key comes up
    if (!code) {
      held({}, [](const Control&) { return true; }, out);
      return;
    }
    if (hasDials()) {
      static const uint8_t left[3] = {0x90, 0x50, 0x60}, push[3] = {0x33, 0x35, 0x34};
      for (int k = 0; k < 3; ++k) {
        const int c = withCode(Part::Dial, k);
        if (code == left[k] || code == left[k] + 1) { out.push_back({Event::Turn, c, code == left[k] ? -1 : 1}); return; }
        if (code == push[k]) { press(c, down, out); return; }
      }
      const int c = code <= 6 ? withCode(Part::Key, code - 1) : withCode(Part::Button, code);
      if (c >= 0) press(c, down, out);
      return;
    }
    static const int visual[18] = {4, 10, 16, 3, 9, 15, 2, 8, 14, 1, 7, 13, 0, 6, 12, 5, 11, 17};
    if (code > 18) return;
    const int k = visual[code - 1];  // six in a row, the sixth is no key
    if (k % 6 < 5) press(k / 6 * 5 + k % 6, down, out);
  }

 private:
  bool hasDials() const { return std::any_of(fM.controls.begin(), fM.controls.end(), isDial); }
  size_t size() const { return fM.kind >= 2 ? 1024 : 512; }
  Packet say(const char* word, const Bytes& more = {}) const {
    Bytes b{0, 'C', 'R', 'T', 0, 0};
    b.insert(b.end(), word, word + std::strlen(word));
    b.insert(b.end(), more.begin(), more.end());
    b.resize(1 + size());
    return report(std::move(b));
  }
  void press(int c, bool down, std::vector<Event>& out) {
    if (fM.kind < 3) {
      out.push_back({Event::Down, c, 0});
      out.push_back({Event::Up, c, 0});
      return;
    }
    const auto it = std::find(fDown.begin(), fDown.end(), c);
    if (down == (it != fDown.end())) return;
    if (down) fDown.push_back(c); else fDown.erase(it);
    out.push_back({down ? Event::Down : Event::Up, c, 0});
  }
};

// ============================================================================================ Logitech MX Creative Console
Packet hidpp(uint8_t feat, uint8_t function, const Bytes& p) {
  Bytes b{0x11, 0xff, feat, (uint8_t)(function << 4 | 0x0b)};
  b.insert(b.end(), p.begin(), p.end());
  b.resize(20);
  Packet k = report(b);
  k.answer = [feat, f = b[3]](const uint8_t* m, size_t n) {
    return n >= 5 && m[1] == 0xff && ((m[2] == feat && m[3] == f) || (m[2] == 0xff && m[3] == feat && m[4] == f));
  };
  return k;
}

class MxConsole : public Proto {
 public:
  using Proto::Proto;
  bool pad() const { return fM.talk == Talk::MxKeypad; }
  // the keypad says nothing and shows its own picture unless it is asked to stay awake; at the 3 seconds it names it lets go now and then
  Packets alive() override { return pad() ? Packets{hidpp(0x04, 1, {0x0b, 0xb8})} : Packets(); }
  int aliveSeconds() const override { return pad() ? 1 : 0; }
  Packets start() override {
    Packets v = alive();
    for (const Control& c : fM.controls) {
      if (c.part == Part::Button) v.push_back(hidpp(pad() ? 0x0b : 0x0a, 3, {(uint8_t)(c.code >> 8), (uint8_t)c.code, 0x03}));  // tell it to us instead of acting as a mouse or a key
      if (c.part == Part::Dial) v.push_back(hidpp(0x0d, 3, {(uint8_t)c.code, 0x01}));
    }
    return v;
  }
  Packets stop() override { return pad() ? Packets{feature({0x03, 0x02}, 32)} : Packets(); }
  Packets brightness(int p) override { return pad() ? Packets{hidpp(0x0f, 2, {0x00, (uint8_t)std::clamp(p, 1, 100)})} : Packets(); }
  Packets picture(int control, const Image& i) override {
    const int k = fM.controls[(size_t)control].code - 1;
    const Bytes data = jpeg(i);
    Packets v;
    for (size_t at = 0, part = 1; at < data.size(); ++part) {
      const size_t head = part == 1 ? 20 : 5, n = std::min<size_t>(4095 - head, data.size() - at);
      Bytes b(4095);
      b[0] = 0x14;
      b[1] = 0xff;
      b[2] = 0x02;
      b[3] = 0x2b;
      b[4] = (uint8_t)(part | 0x20 | (part == 1 ? 0x80 : 0) | (at + n >= data.size() ? 0x40 : 0));
      if (part == 1) {
        be(b, 5, 0x0100, 2);
        be(b, 7, 0x0100, 2);
        be(b, 9, (uint32_t)(23 + 158 * (k % 3)), 2);
        be(b, 11, (uint32_t)(6 + 158 * (k / 3)), 2);
        be(b, 13, (uint32_t)i.w, 2);
        be(b, 15, (uint32_t)i.h, 2);
        be(b, 18, (uint32_t)data.size(), 2);
      }
      std::copy_n(data.begin() + (long)at, n, b.begin() + (long)head);
      Packet p = report(std::move(b));
      p.answer = [](const uint8_t* m, size_t s) { return s >= 4 && m[1] == 0xff && m[2] == 0x02 && m[3] == 0x2b; };
      p.pauseMs = at + n < data.size() ? 5 : 0;  // pieces without a pause between them get lost
      v.push_back(std::move(p));
      at += n;
    }
    return v;
  }
  void read(const uint8_t* b, size_t n, std::vector<Event>& out) override {
    if (n < 5 || b[1] != 0xff) return;
    std::vector<int> down;
    if (b[0] == 0x13 && b[2] == 0x02 && b[3] == 0x00 && n >= 7 && b[5] == 0x01) {
      for (size_t i = 6; i < n && b[i]; ++i) if (const int c = withCode(Part::Key, b[i]); c >= 0) down.push_back(c);
      held(down, [](const Control& c) { return c.part == Part::Key; }, out);
    } else if (b[0] == 0x11 && b[2] == (pad() ? 0x0b : 0x0a) && b[3] == 0x00) {
      for (size_t i = 4; i + 1 < n; i += 2) {
        const int cid = u16b(b + i);
        if (!cid) break;
        if (const int c = withCode(Part::Button, cid); c >= 0) down.push_back(c);
      }
      held(down, [](const Control& c) { return c.part == Part::Button; }, out);
    } else if (!pad() && b[0] == 0x11 && b[2] == 0x0d && b[3] == 0x00 && n >= 6) {
      const int c = withCode(Part::Dial, b[4]), by = (int8_t)b[5];
      if (c >= 0 && by) out.push_back({Event::Turn, c, b[4] == 0 ? -by : by});  // the roller counts the other way round
    }
  }
};

// ============================================================================================ wheels and pedals without a screen
// a freely turning wheel that says where it stands (0 .. 255), and a ring that says how far it is turned
class Wheels : public Proto {
 public:
  using Proto::Proto;

 protected:
  void wheel(int now, std::vector<Event>& out) {
    if (fAt >= 0) if (const int by = (int8_t)(uint8_t)(now - fAt); by) out.push_back({Event::Turn, withCode(Part::Dial, 0), by});
    fAt = now;
  }
  void ringAt(int now, std::vector<Event>& out) {
    if (now != fRing) out.push_back({Event::Ring, withCode(Part::Ring, 0), now});
    fRing = now;
  }

 private:
  int fAt = -1, fRing = 0;
};

class Shuttle : public Wheels {
 public:
  using Wheels::Wheels;
  void read(const uint8_t* b, size_t n, std::vector<Event>& out) override {
    if (n < 6) return;
    ringAt(std::clamp((int)(int8_t)b[1], -7, 7), out);
    wheel(b[2], out);
    const int bits = u16(b + 4);
    std::vector<int> down;
    for (size_t i = 0; i < fM.controls.size(); ++i) if (isKey(fM.controls[i]) && bits >> fM.controls[i].code & 1) down.push_back((int)i);
    held(down, isKey, out);
  }
};

// kind: the lights' second bank, and from bit 8 on the byte of the wheel; the ring's is the next one
class XKeys : public Wheels {
 public:
  using Wheels::Wheels;
  Packets start() override {
    Packets v;
    if (lit()) v = {send({182, 0, 0}), send({182, 1, 0})};
    v.push_back(send({177}));  // say how everything stands
    return v;
  }
  Packets stop() override { return lit() ? Packets{send({182, 0, 255}), send({182, 1, 0})} : Packets(); }
  Packets brightness(int p) override {
    const uint8_t b = (uint8_t)(std::clamp(p, 0, 100) * 255 / 100);
    return lit() ? Packets{send({187, b, b})} : Packets();
  }
  Packets light(int control, uint32_t c) override {  // blue for what is there, red for what is on
    if (!lit()) return {};
    const uint8_t at = (uint8_t)fM.controls[(size_t)control].code, bank = (uint8_t)(fM.kind & 0xff);
    const bool on = (c >> 24) != 0;
    return {send({181, at, (uint8_t)(c && !on), 0}), send({181, (uint8_t)(at + bank), (uint8_t)on, 0})};
  }
  void read(const uint8_t* b, size_t n, std::vector<Event>& out) override {
    if (n < 4 || b[2] > 3) return;  // another kind of answer
    const uint8_t* d = b + 1;
    --n;
    std::vector<int> down;
    for (size_t i = 0; i < fM.controls.size(); ++i) {
      const Control& c = fM.controls[i];
      const size_t at = 2 + (size_t)(c.code / 8);
      if (isKey(c) && at < n && d[at] >> (c.code % 8) & 1) down.push_back((int)i);
    }
    held(down, isKey, out);
    if (const size_t at = (size_t)(fM.kind >> 8); at && at + 1 < n) {
      if (d[at]) out.push_back({Event::Turn, withCode(Part::Dial, 0), (int8_t)d[at]});
      ringAt(std::clamp((int)(int8_t)d[at + 1], -7, 7), out);
    }
  }

 private:
  bool lit() const { return (fM.kind & 0xff) != 0; }
  static Packet send(Bytes b) {
    b.insert(b.begin(), 0);
    b.resize(36);
    return report(std::move(b));
  }
};

class PowerMate : public Proto {
 public:
  using Proto::Proto;
  void read(const uint8_t* b, size_t n, std::vector<Event>& out) override {
    if (n < 3) return;
    held(b[1] & 1 ? std::vector<int>{0} : std::vector<int>{}, isDial, out);
    if (b[2]) out.push_back({Event::Turn, 0, (int8_t)b[2]});
  }
};

class TourBox : public Proto {
 public:
  using Proto::Proto;
  bool serial() const override { return true; }
  int baud() const override { return 115200; }
  Packets start() override { return {report({0x55, 0x00, 0x07, 0x88, 0x94, 0x00, 0x1a, 0xfe})}; }
  void read(const uint8_t* b, size_t n, std::vector<Event>& out) override {
    if (n >= 20) return;  // its answer to the greeting
    for (size_t i = 0; i < n; ++i) {
      const int code = b[i] & 0x7f;
      const bool up = b[i] & 0x80;
      static const struct { int code, dial, by; } turns[] = {{0x49, 0x0a, 1}, {0x09, 0x0a, -1}, {0x44, 0x37, 1}, {0x04, 0x37, -1}, {0x4f, 0x38, 1}, {0x0f, 0x38, -1}};
      bool turn = false;
      for (auto& t : turns)
        if (t.code == code) {
          if (!up) out.push_back({Event::Turn, withCode(Part::Dial, t.dial), t.by});  // with the high bit: it stopped turning
          turn = true;
        }
      if (turn) continue;
      int c = withCode(Part::Button, code);
      if (c < 0) c = withCode(Part::Dial, code);
      if (c < 0) continue;
      const auto it = std::find(fDown.begin(), fDown.end(), c);
      if (up != (it != fDown.end())) continue;
      if (up) fDown.erase(it); else fDown.push_back(c);
      out.push_back({up ? Event::Up : Event::Down, c, 0});
    }
  }
};
}  // namespace

std::unique_ptr<Proto> makeProto(const Model& m) {
  switch (m.talk) {
    case Talk::StreamDeck1: return std::make_unique<StreamDeck1>(m);
    case Talk::StreamDeck2: return std::make_unique<StreamDeck2>(m);
    case Talk::Loupedeck: return std::make_unique<Loupedeck>(m);
    case Talk::Mirabox: return std::make_unique<Mirabox>(m);
    case Talk::MxKeypad:
    case Talk::MxDialpad: return std::make_unique<MxConsole>(m);
    case Talk::Shuttle: return std::make_unique<Shuttle>(m);
    case Talk::XKeys: return std::make_unique<XKeys>(m);
    case Talk::PowerMate: return std::make_unique<PowerMate>(m);
    case Talk::TourBox: return std::make_unique<TourBox>(m);
    default: return nullptr;
  }
}

}  // namespace fn::decks
