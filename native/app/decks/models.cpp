// Fortuan Native: the macro devices, their parts and measures (decks/models.h). The places of the Stream Deck's keys are those of
// Elgato's own drawings (docs.elgato.com/streamdeck/hid) as node-elgato-stream-deck has them; the others are measured from pictures.
#include "decks/models.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

namespace fn::decks {
namespace {

SkRect box(float x, float y, float w, float h) { return SkRect::MakeXYWH(x, y, w, h); }
SkRect disc(float cx, float cy, float r) { return SkRect::MakeLTRB(cx - r, cy - r, cx + r, cy + r); }

Control key(const std::string& name, SkRect r, int code, int px, int py) {
  Control c;
  c.part = Part::Key;
  c.name = name;
  c.r = r;
  c.code = code;
  c.px = px;
  c.py = py;
  return c;
}
Control button(const std::string& name, SkRect r, int code, bool light = false, bool round = false, const std::string& print = "") {
  Control c;
  c.name = name;
  c.r = r;
  c.code = code;
  c.light = light;
  c.round = round;
  c.print = print;
  return c;
}
Control dial(const std::string& name, SkRect r, int code, bool presses = true) {
  Control c;
  c.part = Part::Dial;
  c.name = name;
  c.r = r;
  c.code = code;
  c.round = true;
  c.presses = presses;
  return c;
}
Control read(SkRect r, int code, int px, int py, int of) {
  Control c;
  c.part = Part::Read;
  c.name = of < 0 ? "The page" : "What the dial does";
  c.r = r;
  c.code = code;
  c.px = px;
  c.py = py;
  c.dial = of;
  return c;
}
Control ring(const std::string& name, SkRect r, int code) {
  Control c;
  c.part = Part::Ring;
  c.name = name;
  c.r = r;
  c.code = code;
  c.round = true;
  c.presses = false;
  return c;
}

// keys in rows and columns, the first at x, y with this step from one to the next
void grid(Model& m, int cols, int rows, float x, float y, float dx, float dy, int px, int py, float w = 0, float h = 0) {
  if (!w) w = (float)px;
  if (!h) h = (float)py;
  for (int r = 0; r < rows; ++r)
    for (int c = 0; c < cols; ++c) {
      const int n = (int)m.controls.size();
      m.controls.push_back(key("Key " + std::to_string(n + 1), box(x + (float)c * dx, y + (float)r * dy, w, h), n, px, py));
    }
}

Model make(const char* id, const char* brand, const char* name, Talk talk, float w, float h, std::vector<uint32_t> ids, int kind = 0) {
  Model m;
  m.id = id;
  m.brand = brand;
  m.name = name;
  m.talk = talk;
  m.w = w;
  m.h = h;
  m.ids = std::move(ids);
  m.kind = kind;
  return m;
}
Model also(Model m, const char* id, const char* name, std::vector<uint32_t> ids) {
  m.id = id;
  m.name = name;
  m.ids = std::move(ids);
  return m;
}
Model also(Model m, const char* id, const char* brand, const char* name, std::vector<uint32_t> ids, int kind) {
  m = also(std::move(m), id, name, std::move(ids));
  m.brand = brand;
  m.kind = kind;
  return m;
}

// ---- Stream Deck
void elgato(std::vector<Model>& v) {
  constexpr uint32_t E = 0x0fd90000;  // colour: none, USB numbers
  const size_t from = v.size();
  Model m = make("sd-mk2", "Elgato", "Stream Deck MK.2", Talk::StreamDeck2, 572, 408, {E | 0x0080, E | 0x00a5});
  m.glass = box(34, 56, 504, 296);
  grid(m, 5, 3, 57, 73, 97, 97, 72, 72);
  v.push_back(m);
  v.push_back(also(m, "sd-v2", "Stream Deck", {E | 0x006d}));
  v.push_back(also(m, "sd-module-15", "Stream Deck Module 15", {E | 0x00b9, E | 0x00e4}));
  Model one = also(m, "sd-original", "Stream Deck (first one)", {E | 0x0060});
  one.talk = Talk::StreamDeck1;
  one.kind = 1;
  v.push_back(one);

  m = make("sd-xl", "Elgato", "Stream Deck XL", Talk::StreamDeck2, 1110, 684, {E | 0x006c, E | 0x008f});
  m.glass = box(38, 60, 1034, 564);
  grid(m, 8, 4, 57, 89, 128.29f, 135, 96, 96);
  v.push_back(m);
  v.push_back(also(m, "sd-module-32", "Stream Deck Module 32", {E | 0x00ba}));

  m = make("sd-mini", "Elgato", "Stream Deck Mini", Talk::StreamDeck1, 412, 296, {E | 0x0063, E | 0x0090, E | 0x00b3});
  m.glass = box(38, 32, 336, 232);
  grid(m, 3, 2, 60, 54, 107.5f, 108, 80, 80);
  v.push_back(m);
  v.push_back(also(m, "sd-module-6", "Stream Deck Module 6", {E | 0x00b8}));

  m = make("sd-plus", "Elgato", "Stream Deck +", Talk::StreamDeck2, 900, 880, {E | 0x0084});
  m.kind = 2;
  m.glass = box(36, 36, 828, 530);
  grid(m, 4, 2, 63, 62, 219, 160, 120, 120);
  for (int i = 0; i < 4; ++i) m.controls.push_back(dial("Dial " + std::to_string(i + 1), disc(123 + 219.f * (float)i, 752, 66), i));
  for (int i = 0; i < 4; ++i) m.controls.push_back(read(box(50 + 200.f * (float)i, 430, 200, 100), i, 200, 100, 8 + i));
  v.push_back(m);

  m = make("sd-plus-xl", "Elgato", "Stream Deck + XL", Talk::StreamDeck2, 1380, 1180, {E | 0x00c6});
  m.kind = 3;
  m.glass = box(34, 30, 1312, 830);
  grid(m, 9, 4, 61, 76, 143.5f, 143.4f, 112, 112);
  for (int i = 0; i < 6; ++i) m.controls.push_back(dial("Dial " + std::to_string(i + 1), disc(150 + 216.f * (float)i, 1040, 64), i));
  for (int i = 0; i < 6; ++i) m.controls.push_back(read(box(90 + 200.f * (float)i, 718, 200, 100), i, 200, 100, 36 + i));
  v.push_back(m);

  m = make("sd-neo", "Elgato", "Stream Deck Neo", Talk::StreamDeck2, 572, 416, {E | 0x009a});
  m.body = 0xffd9dadd;  // colour: the real device's own
  m.glass = box(32, 34, 508, 348);
  grid(m, 4, 2, 49, 57, 126, 126, 96, 96);
  m.controls.push_back(button("Left touch point", box(49, 331, 96, 16), 8, true));
  m.controls.push_back(button("Right touch point", box(427, 331, 96, 16), 9, true));
  m.controls.push_back(read(box(162, 310, 248, 58), 0, 248, 58, -1));
  v.push_back(m);

  m = make("sd-pedal", "Elgato", "Stream Deck Pedal", Talk::StreamDeck2, 500, 355, {E | 0x0086});
  m.corner = 46;
  m.cap = 0xff3a3c41;  // colour: the real device's own
  m.controls = {button("Left pedal", box(19, 54, 83, 272), 0), button("Middle pedal", box(110, 34, 280, 292), 1), button("Right pedal", box(398, 54, 83, 272), 2)};
  v.push_back(m);

  m = make("sd-studio", "Elgato", "Stream Deck Studio", Talk::StreamDeck2, 3040, 280, {E | 0x00aa});
  m.kind = 4;
  m.corner = 14;
  grid(m, 16, 2, 248, 20, 160, 128, 144, 112);
  m.controls.push_back(dial("Left dial", disc(88, 140, 56), 0));
  m.controls.push_back(dial("Right dial", disc(2952, 140, 56), 1));
  m.controls[32].light = m.controls[33].light = true;
  v.push_back(m);
  for (size_t i = from; i < v.size(); ++i) v[i].program = "Elgato Stream Deck";
}

// ---- Loupedeck and the Razer ones that Loupedeck makes
void loupedeck(std::vector<Model>& v) {
  const size_t from = v.size();
  // the screen is 480 x 270: a strip of 60 at each side, 4 x 3 keys of 90 between them
  auto top = [](Model& m, float x, float y) {
    m.glass = box(x - 14, y - 14, 508, 298);
    grid(m, 4, 3, x + 65, y + 5, 90, 90, 80, 80);
    static const char* where[6] = {"Top left dial", "Middle left dial", "Bottom left dial", "Top right dial", "Middle right dial", "Bottom right dial"};
    for (int i = 0; i < 6; ++i) m.controls.push_back(dial(where[i], disc(i < 3 ? x - 70 : x + 550, y + 45 + 90.f * (float)(i % 3), 32), 1 + i));
    for (int i = 0; i < 6; ++i) m.controls.push_back(read(box(i < 3 ? x : x + 420, y + 90.f * (float)(i % 3), 60, 90), i, 60, 90, 12 + i));
    for (int i = 0; i < 8; ++i) m.controls.push_back(button("Round button " + std::to_string(i + 1), disc(x - 70 + 88.6f * (float)i, y + 346, 20), 7 + i, true, true, i ? std::to_string(i) : ""));
  };
  Model m = make("ld-live", "Loupedeck", "Live", Talk::Loupedeck, 760, 476, {0x2ec20004});  // colour: none, USB numbers
  top(m, 140, 48);
  v.push_back(m);
  Model r = also(m, "razer-stream", "Razer", "Stream Controller", {0x15320d06}, 0);  // colour: none, USB numbers
  r.body = 0xff101113;  // colour: the real device's own
  v.push_back(r);

  m = make("ld-live-s", "Loupedeck", "Live S", Talk::Loupedeck, 760, 366, {0x2ec20006}, 1);  // colour: none, USB numbers
  m.glass = box(126, 34, 508, 298);
  grid(m, 5, 3, 158, 53, 90, 90, 80, 80);
  m.controls.push_back(dial("Top dial", disc(68, 93, 33), 1));
  m.controls.push_back(dial("Bottom dial", disc(68, 183, 33), 2));
  m.controls.push_back(button("Round button 1", disc(68, 273, 22), 7, true, true));
  for (int i = 0; i < 3; ++i) m.controls.push_back(button("Round button " + std::to_string(i + 2), disc(692, 93 + 90.f * (float)i, 22), 8 + i, true, true));
  v.push_back(m);

  m = make("ld-ct", "Loupedeck", "CT", Talk::Loupedeck, 808, 880, {0x2ec20007}, 2);  // colour: none, USB numbers
  top(m, 164, 48);
  Control wheel = dial("Big wheel", disc(404, 654, 172), 0, false);
  wheel.px = wheel.py = 240;
  m.controls.push_back(wheel);
  static const std::pair<const char*, const char*> side[12] = {{"Home button", "⌂"}, {"Undo button", "↶"}, {"Keyboard button", "⌨"}, {"Enter button", "↵"}, {"Save button", "Save"}, {"Left Fn button", "Fn"},
                                                               {"A button", "A"}, {"C button", "C"}, {"Right Fn button", "Fn"}, {"B button", "B"}, {"D button", "D"}, {"E button", "E"}};
  static const float col[4] = {52, 134, 614, 696};
  for (int i = 0; i < 12; ++i) m.controls.push_back(button(side[i].first, box(col[i / 3], 540 + 82.f * (float)(i % 3), 62, 62), 0x0f + i, true, false, side[i].second));
  v.push_back(m);
  v.push_back(also(m, "ld-ct-1", "Loupedeck", "CT (first one)", {0x2ec20003}, 3));  // colour: none, USB numbers
  for (size_t i = from; i < v.size(); ++i) v[i].program = v[i].brand == "Razer" ? "Razer Stream Controller" : "Loupedeck";

  m = make("razer-stream-x", "Razer", "Stream Controller X", Talk::Loupedeck, 600, 408, {0x15320d09}, 4);  // colour: none, USB numbers
  m.body = 0xff101113;  // colour: the real device's own
  m.glass = box(44, 46, 512, 316);
  grid(m, 5, 3, 60, 60, 96, 96, 96, 96, 86, 86);
  for (Control& c : m.controls) c.r.offset(5, 5);
  m.program = "Razer Stream Controller";
  v.push_back(m);
}

// ---- Mirabox, Ajazz and the many names they are sold under. kind = the version of their language (1, 2 or 3)
void mirabox(std::vector<Model>& v) {
  // five columns of keys and a column of small pictures at the right, which cannot be pressed
  static const int device[18] = {12, 9, 6, 3, 0, 15, 13, 10, 7, 4, 1, 16, 14, 11, 8, 5, 2, 17};
  auto wide = [&](const char* id, const char* brand, const char* name, std::vector<uint32_t> ids, int kind) {
    Model m = make(id, brand, name, Talk::Mirabox, 720, 420, std::move(ids), kind);
    const int px = kind == 1 ? 85 : 95, small = kind == 1 ? 85 : 82;
    m.glass = box(38, 40, 644, 340);
    grid(m, 5, 3, 54, 58, 106, 106, px, px, 90, 90);
    for (int i = 0; i < 15; ++i) m.controls[(size_t)i].code = device[i / 5 * 6 + i % 5];
    for (int i = 0; i < 3; ++i) m.controls.push_back(read(box(592, 66 + 106.f * (float)i, 74, 74), device[i * 6 + 5], small, small, -1 - i));
    m.program = "Stream Dock";
    v.push_back(m);
  };
  wide("mb-293s", "Mirabox", "Stream Dock 293S", {0x55486670}, 1);  // colour: none, USB numbers
  wide("mb-293s-3", "Mirabox", "Stream Dock 293S V3", {0x66031014, 0x66031005}, 3);  // colour: none, USB numbers
  wide("aj-153", "Ajazz", "AKP153", {0x55486674, 0x03001010, 0x03001020}, 1);  // colour: none, USB numbers
  wide("aj-153-3", "Ajazz", "AKP153 (rev. 2)", {0x03003010, 0x03003011}, 3);  // colour: none, USB numbers
  wide("mb-one-1", "Mars Gaming", "MSD-ONE", {0x0b001000}, 1);  // colour: none, USB numbers
  wide("mb-one-3", "Mars Gaming", "MSD-ONE (new)", {0x0b001005}, 3);  // colour: none, USB numbers
  wide("mb-gk150k", "Mad Dog", "GK150K", {0x0c001000}, 1);  // colour: none, USB numbers
  wide("mb-gk150k-3", "Mad Dog", "GK150K (v3)", {0x12002014}, 3);  // colour: none, USB numbers
  wide("mb-vision", "Risemode", "Vision 01", {0x0a001001}, 1);  // colour: none, USB numbers
  wide("mb-tmice", "TMICE", "Stream Controller", {0x05001001}, 1);  // colour: none, USB numbers
  wide("mb-d15", "Womier", "D15", {0x06001000}, 1);  // colour: none, USB numbers
  wide("mb-ts115", "Monstargear", "MonstarDeck TS115", {0x04001000}, 1);  // colour: none, USB numbers
  wide("mb-soomfon", "Soomfon", "Stream Controller", {0x15003003}, 3);  // colour: none, USB numbers
  wide("mb-exibel", "Exibel", "XF-A3503A", {0x15003004}, 3);  // colour: none, USB numbers
  wide("mb-s15", "Streonor", "S15", {0x15003005}, 3);  // colour: none, USB numbers
  wide("mb-anko", "Anko", "Shortcut Dock", {0x01001008}, 3);  // colour: none, USB numbers

  // six keys, three plain buttons, a big dial and two small ones
  auto small = [&](const char* id, const char* brand, const char* name, std::vector<uint32_t> ids, int kind) {
    Model m = make(id, brand, name, Talk::Mirabox, 420, 560, std::move(ids), kind);
    const int px = kind == 2 ? 60 : 64;
    m.glass = box(36, 36, 348, 236);
    grid(m, 3, 2, 54, 52, 110, 106, px, px, 92, 92);
    static const int code[3] = {0x25, 0x30, 0x31};
    for (int i = 0; i < 3; ++i) m.controls.push_back(button("Button " + std::to_string(i + 1), box(54 + 110.f * (float)i, 296, 92, 34), code[i]));
    m.controls.push_back(dial("Left dial", disc(82, 468, 40), 0));
    m.controls.push_back(dial("Big dial", disc(210, 440, 64), 1));
    m.controls.push_back(dial("Right dial", disc(338, 468, 40), 2));
    m.program = "Stream Dock";
    v.push_back(m);
  };
  small("mb-n3", "Mirabox", "Stream Dock N3", {0x66021000, 0x66021002}, 2);  // colour: none, USB numbers
  small("mb-n3-3", "Mirabox", "Stream Dock N3 (new)", {0x66031002, 0x66031003}, 3);  // colour: none, USB numbers
  small("aj-03", "Ajazz", "AKP03", {0x03001001, 0x03001002, 0x03001003}, 2);  // colour: none, USB numbers
  small("aj-03-3", "Ajazz", "AKP03 (rev. 2)", {0x03003002, 0x03003003}, 3);  // colour: none, USB numbers
  small("mb-soomfon-se", "Soomfon", "Stream Controller SE", {0x15003001}, 3);  // colour: none, USB numbers
  small("mb-two", "Mars Gaming", "MSD-TWO", {0x0b001001}, 2);  // colour: none, USB numbers
  small("mb-treaslin", "TreasLin", "N3", {0x55481001}, 3);  // colour: none, USB numbers
  small("mb-redragon", "Redragon", "Skyrider SS-551", {0x02002000}, 3);  // colour: none, USB numbers
}

void others(std::vector<Model>& v) {
  Model m = make("mx-keypad", "Logitech", "MX Creative Keypad", Talk::MxKeypad, 590, 700, {0x046dc354});  // colour: none, USB numbers
  m.corner = 60;
  m.body = 0xff3a3b3e;  // colour: the real device's own
  m.glass = box(44, 40, 502, 502);
  grid(m, 3, 3, 78, 58, 158, 158, 118, 118);
  for (int i = 0; i < 9; ++i) m.controls[(size_t)i].code = i + 1;
  m.controls.push_back(button("Page back", box(78, 576, 118, 66), 0x01a1, false, false, "‹"));
  m.controls.push_back(button("Page on", box(236, 576, 118, 66), 0x01a2, false, false, "›"));
  m.cap = 0xff55575b;  // colour: the real device's own
  m.program = "Logi Options+";
  m.process = "logioptionsplus_agent";
  v.push_back(m);
  m = make("mx-dialpad", "Logitech", "MX Creative Dialpad", Talk::MxDialpad, 744, 734, {0x046dbc00});  // colour: none, USB numbers
  m.corner = 74;
  m.body = 0xff3a3b3e;  // colour: the real device's own
  m.cap = 0xff55575b;  // colour: the real device's own
  m.controls = {button("Top left button", disc(106, 108, 56), 0x0053, false, true), button("Top right button", disc(240, 108, 56), 0x0056, false, true),
                button("Bottom left button", disc(106, 614, 56), 0x0059, false, true), button("Bottom right button", disc(629, 614, 56), 0x005a, false, true),
                dial("Big dial", disc(364, 420, 198), 1, false), dial("Roller", box(468, 59, 185, 100), 0, false)};
  m.controls.back().round = false;
  m.program = "Logi Options+";
  m.process = "logioptionsplus_agent";
  v.push_back(m);

  // Contour: the wheel turns freely, the ring around it springs back
  auto wheel = [](Model& k, float cx, float cy, float r) {
    k.controls.push_back(ring("Ring", disc(cx, cy, r), 0));
    k.controls.push_back(dial("Wheel", disc(cx, cy, r * 0.62f), 0, false));
  };
  m = make("cs-pro2", "Contour", "ShuttlePRO v2", Talk::Shuttle, 560, 780, {0x0b330030});  // colour: none, USB numbers
  m.corner = 120;
  m.body = 0xff2a2c33;  // colour: the real device's own
  m.cap = 0xffc9ccd2;  // colour: the real device's own
  for (int i = 0; i < 4; ++i) m.controls.push_back(button("Button " + std::to_string(i + 1), box(108 + 90.f * (float)i, i == 0 || i == 3 ? 72.f : 52.f, 74, 54), i));
  for (int i = 0; i < 5; ++i) m.controls.push_back(button("Button " + std::to_string(i + 5), box(56 + 92.f * (float)i, i == 0 || i == 4 ? 170.f : i == 2 ? 136.f : 146.f, 78, 60), 4 + i));
  m.controls.push_back(button("Button 10", box(70, 582, 130, 66), 9));
  m.controls.push_back(button("Button 11", box(360, 582, 130, 66), 10));
  m.controls.push_back(button("Button 12", box(150, 668, 120, 60), 11));
  m.controls.push_back(button("Button 13", box(290, 668, 120, 60), 12));
  Model first = m;
  m.controls.push_back(button("Button 14", box(38, 340, 48, 120), 13));
  m.controls.push_back(button("Button 15", box(474, 340, 48, 120), 14));
  wheel(m, 280, 400, 160);
  v.push_back(m);
  wheel(first, 280, 400, 160);
  v.push_back(also(first, "cs-pro", "ShuttlePRO", {0x0b330010}));  // colour: none, USB numbers
  m = make("cs-xpress", "Contour", "ShuttleXpress", Talk::Shuttle, 520, 520, {0x0b330020});  // colour: none, USB numbers
  m.corner = 240;
  m.body = 0xff2a2c33;  // colour: the real device's own
  m.cap = 0xffc9ccd2;  // colour: the real device's own
  static const SkPoint arc[5] = {{62, 262}, {118, 136}, {260, 82}, {402, 136}, {458, 262}};
  for (int i = 0; i < 5; ++i) m.controls.push_back(button("Button " + std::to_string(i + 1), disc(arc[i].x(), arc[i].y(), 38), 4 + i, false, true));
  wheel(m, 260, 312, 142);
  v.push_back(m);

  // TourBox: code = the number it sends for a press; a turn sends another one (proto.cpp)
  m = make("tb-elite", "TourBox", "Elite", Talk::TourBox, 520, 456, {0xc2512005, 0x04835741});  // colour: none, USB numbers
  m.corner = 74;
  m.body = 0xff1d1e21;  // colour: the real device's own
  m.cap = 0xff34363b;  // colour: the real device's own
  m.controls = {button("Side button", box(12, 104, 24, 90), 0x01),    button("Top button", box(184, 70, 126, 50), 0x02),   button("C1", disc(379, 158, 18), 0x22, false, true, "C1"),
                button("C2", disc(433, 158, 18), 0x23, false, true, "C2"), button("Tour button", disc(217, 259, 22), 0x2a, false, true), button("Tall button", box(352, 262, 62, 114), 0x00),
                button("Short button", box(428, 292, 58, 84), 0x03),    button("Up", box(255, 288, 34, 35), 0x10, false, false, "↑"), button("Down", box(255, 357, 34, 35), 0x11, false, false, "↓"),
                button("Left", box(217, 323, 38, 34), 0x12, false, false, "←"), button("Right", box(289, 323, 38, 34), 0x13, false, false, "→"),
                dial("Scroll wheel", box(110, 102, 36, 94), 0x0a),        dial("Knob", disc(272, 215, 47), 0x37), dial("Dial", disc(132, 322, 65), 0x38)};
  m.controls[11].round = false;
  m.program = "TourBox Console";
  v.push_back(m);
  v.push_back(also(m, "tb-neo", "Neo", {0x2e3c5740, 0x04835740}));  // colour: none, USB numbers

  // X-keys: code = column * 8 + row
  auto xk = [&](const char* id, const char* name, int cols, int rows, std::vector<uint32_t> ids, const std::function<bool(int, int)>& gone, int kind) {
    Model k = make(id, "X-keys", name, Talk::XKeys, 44 + 74.f * (float)cols, 44 + 74.f * (float)rows, std::move(ids), kind);
    k.corner = 14;
    k.body = 0xff2b2c30;  // colour: the real device's own
    k.cap = 0xffd5d3cb;  // colour: the real device's own
    for (int r = 0; r < rows; ++r)
      for (int c = 0; c < cols; ++c)
        if (!gone || !gone(c, r)) k.controls.push_back(button("Key " + std::to_string(k.controls.size() + 1), box(27 + 74.f * (float)c, 27 + 74.f * (float)r, 64, 64), c * 8 + r));
    return k;
  };
  constexpr uint32_t X = 0x05f30000;  // colour: none, USB numbers
  v.push_back(xk("xk-24", "XK-24", 4, 6, {X | 1029, X | 1027}, {}, 32));
  v.push_back(xk("xk-60", "XK-60", 10, 8, {X | 1121, X | 1123, X | 1231, X | 1234}, [](int c, int r) { return r == 1 || ((c == 2 || c == 7) && r > 1 && r < 7); }, 80));
  v.push_back(xk("xk-80", "XK-80", 10, 8, {X | 1089, X | 1091, X | 1217, X | 1220}, {}, 80));
  m = xk("xk-68", "XK-68 Jog and Shuttle", 10, 8, {X | 1114, X | 1116}, [](int c, int r) { return c >= 3 && c <= 6 && r >= 5; }, 80 | 0x1000);
  wheel(m, 27 + 74 * 5 - 5, 27 + 74 * 6.5f - 5, 104);
  v.push_back(m);
  m = xk("xk-12", "XK-12 Jog and Shuttle", 4, 3, {X | 1062, X | 1064}, {}, 32 | 0x600);
  m.h += 300;
  wheel(m, m.w / 2, 27 + 74 * 3 + 140, 124);
  v.push_back(m);
  auto stick = [&](const char* id, const char* name, int n, std::vector<uint32_t> ids) {
    Model k = xk(id, name, n, 1, std::move(ids), {}, 0);
    for (int i = 0; i < n; ++i) k.controls[(size_t)i].code = i % 4 * 8 + i / 4;  // four bytes, a bit of each in turn
    return k;
  };
  v.push_back(stick("xk-4", "XK-4 Stick", 4, {X | 1127, X | 1129}));
  v.push_back(stick("xk-8", "XK-8 Stick", 8, {X | 1130, X | 1132}));
  v.push_back(stick("xk-16", "XK-16 Stick", 16, {X | 1049, X | 1051, X | 1213, X | 1216}));
  m = make("xk-3", "X-keys", "Foot Pedal", Talk::XKeys, 560, 300, {X | 1080, X | 1082});
  m.cap = 0xff3a3c41;  // colour: the real device's own
  static const char* foot[3] = {"Left pedal", "Middle pedal", "Right pedal"};
  for (int i = 0; i < 3; ++i) m.controls.push_back(button(foot[i], box(30 + 172.f * (float)i, 40, 156, 220), 1 + i));
  v.push_back(m);

  m = make("gr-powermate", "Griffin", "PowerMate", Talk::PowerMate, 320, 320, {0x077d0410});  // colour: none, USB numbers
  m.corner = 150;
  m.body = 0xffb9bbbf;  // colour: the real device's own
  m.cap = 0xffd8dadd;  // colour: the real device's own
  m.controls = {dial("Knob", disc(160, 160, 132), 0)};
  v.push_back(m);
}
}  // namespace

const std::vector<Model>& models() {
  static const std::vector<Model> v = [] {
    std::vector<Model> all;
    elgato(all);
    loupedeck(all);
    mirabox(all);
    others(all);
    return all;
  }();
  return v;
}

const Model* model(const std::string& id) {
  for (const Model& m : models()) if (m.id == id) return &m;
  return nullptr;
}

const Model* modelOf(uint16_t vendor, uint16_t product) {
  const uint32_t id = (uint32_t)vendor << 16 | product;
  for (const Model& m : models()) if (std::find(m.ids.begin(), m.ids.end(), id) != m.ids.end()) return &m;
  return nullptr;
}

Model typingPad(int keys) {
  keys = std::clamp(keys, 1, 48);
  const int cols = keys <= 4 ? keys : keys <= 6 ? 3 : keys <= 12 ? 4 : keys <= 20 ? 5 : 8, rows = (keys + cols - 1) / cols;
  Model m = make("pad", "Your", "macro pad", Talk::Typing, 40 + 92.f * (float)cols, 40 + 92.f * (float)rows, {});
  m.corner = 18;
  m.cap = 0xff34363b;  // colour: the real device's own
  for (int i = 0; i < keys; ++i) m.controls.push_back(button("Key " + std::to_string(i + 1), box(26 + 92.f * (float)(i % cols), 26 + 92.f * (float)(i / cols), 80, 80), i));
  return m;
}

}  // namespace fn::decks
