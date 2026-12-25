// Fortuan Native: the user's keyboard as a picture (frame/keyboard_pic.h).
#include "frame/keyboard_pic.h"

#include <algorithm>
#include <cmath>
#include <sstream>

#include "yoga/Yoga.h"

#include "arrange/draw_util.h"
#include "core/ui/flat.h"
#include "core/safe_text.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkPathEffect.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkCornerPathEffect.h"

namespace fn::frame {

namespace {
// What each key writes without Shift, by place (KeyboardInfo::label from 1): the number row from the key left of 1, the
// Q, A and Z rows, then the \ key and the key between Shift and Z ("-" as the last one = there is none: an American shape)
struct Lay { const char *id, *name, *keys; };
constexpr Lay kLays[] = {
    {"us", "QWERTY, American", "` 1 2 3 4 5 6 7 8 9 0 - =  q w e r t y u i o p [ ]  a s d f g h j k l ; '  z x c v b n m , . /  \\ -"},
    {"uk", "QWERTY, British", "` 1 2 3 4 5 6 7 8 9 0 - =  q w e r t y u i o p [ ]  a s d f g h j k l ; '  z x c v b n m , . /  # \\"},
    {"fr", "AZERTY, French", "² & é \" ' ( - è _ ç à ) =  a z e r t y u i o p ^ $  q s d f g h j k l m ù  w x c v b n , ; : !  * <"},
    {"be", "AZERTY, Belgian", "² & é \" ' ( § è ! ç à ) -  a z e r t y u i o p ^ $  q s d f g h j k l m ù  w x c v b n , ; : =  µ <"},
    {"de", "QWERTZ, German and Austrian", "^ 1 2 3 4 5 6 7 8 9 0 ß ´  q w e r t z u i o p ü +  a s d f g h j k l ö ä  y x c v b n m , . -  # <"},
    {"ch", "QWERTZ, Swiss", "§ 1 2 3 4 5 6 7 8 9 0 ' ^  q w e r t z u i o p ü ¨  a s d f g h j k l ö ä  y x c v b n m , . -  $ <"},
    {"es", "QWERTY, Spanish", "º 1 2 3 4 5 6 7 8 9 0 ' ¡  q w e r t y u i o p ` +  a s d f g h j k l ñ ´  z x c v b n m , . -  ç <"},
    {"it", "QWERTY, Italian", "\\ 1 2 3 4 5 6 7 8 9 0 ' ì  q w e r t y u i o p è +  a s d f g h j k l ò à  z x c v b n m , . -  ù <"},
    {"pt", "QWERTY, Portuguese", "\\ 1 2 3 4 5 6 7 8 9 0 ' «  q w e r t y u i o p + ´  a s d f g h j k l ç º  z x c v b n m , . -  ~ <"},
    {"br", "QWERTY, Brazilian", "' 1 2 3 4 5 6 7 8 9 0 - =  q w e r t y u i o p ´ [  a s d f g h j k l ç ~  z x c v b n m , . ;  ] \\"},
    {"se", "QWERTY, Swedish and Finnish", "§ 1 2 3 4 5 6 7 8 9 0 + ´  q w e r t y u i o p å ¨  a s d f g h j k l ö ä  z x c v b n m , . -  ' <"},
    {"no", "QWERTY, Norwegian", "| 1 2 3 4 5 6 7 8 9 0 + \\  q w e r t y u i o p å ¨  a s d f g h j k l ø æ  z x c v b n m , . -  ' <"},
    {"dk", "QWERTY, Danish", "½ 1 2 3 4 5 6 7 8 9 0 + ´  q w e r t y u i o p å ¨  a s d f g h j k l æ ø  z x c v b n m , . -  ' <"},
    {"cz", "QWERTZ, Czech", "; + ě š č ř ž ý á í é = ´  q w e r t z u i o p ú )  a s d f g h j k l ů §  y x c v b n m , . -  ¨ \\"},
    {"hu", "QWERTZ, Hungarian", "0 1 2 3 4 5 6 7 8 9 ö ü ó  q w e r t z u i o p ő ú  a s d f g h j k l é á  y x c v b n m , . -  ű í"},
    {"tr", "QWERTY, Turkish", "\" 1 2 3 4 5 6 7 8 9 0 * -  q w e r t y u ı o p ğ ü  a s d f g h j k l ş i  z x c v b n m ö ç .  , <"},
    {"ru", "ЙЦУКЕН, Russian", "ё 1 2 3 4 5 6 7 8 9 0 - =  й ц у к е н г ш щ з х ъ  ф ы в а п р о л д ж э  я ч с м и т ь б ю .  \\ -"},
    {"dvorak", "Dvorak", "` 1 2 3 4 5 6 7 8 9 0 [ ]  ' , . p y f g c r l / =  a o e u i d h t n s -  ; q j k x b m w v z  \\ -"},
    {"colemak", "Colemak", "` 1 2 3 4 5 6 7 8 9 0 - =  q w f p g j l u y ; [ ]  a r s t d h n e i o '  z x c v b k m , . /  \\ -"},
};

// the letter as it is printed: a key says "É", never "é". Latin, Greek and Cyrillic; the rest has no capitals or stays (ß)
std::string printed(const std::string& s) {
  const auto b = [&](size_t i) { return (unsigned char)s[i]; };
  if (s.size() == 1) return b(0) >= 'a' && b(0) <= 'z' ? std::string(1, (char)(b(0) - 32)) : s;
  if (s.size() != 2 || utf8::charLen(s, 0) != 2) return s;
  int c = (b(0) & 31) << 6 | (b(1) & 63);
  if ((c >= 0xE0 && c <= 0xFE && c != 0xF7) || (c >= 0x3B1 && c <= 0x3C9 && c != 0x3C2) || (c >= 0x430 && c <= 0x44F)) c -= 32;
  else if (c >= 0x450 && c <= 0x45F) c -= 80;
  else if (c == 0x131) return "I";
  else if ((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177)) c &= ~1;
  else if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) c -= c % 2 == 0;
  return {(char)(0xC0 | c >> 6), (char)(0x80 | (c & 63))};
}

KeyboardInfo table(const Lay& l) {
  KeyboardInfo k;
  k.name = l.name;
  std::istringstream in(l.keys);
  std::string t;
  for (int i = 1; i < 49 && in >> t; ++i) k.label[i] = t;
  k.shape = k.label[48] == "-" ? KeyboardInfo::Ansi : KeyboardInfo::Iso;
  if (k.shape == KeyboardInfo::Ansi) k.label[48].clear();
  return k;
}
}  // namespace

const std::vector<std::pair<std::string, std::string>>& keyboardLayouts() {
  static const auto v = [] {
    std::vector<std::pair<std::string, std::string>> o{{"", "The computer's own"}};
    for (const Lay& l : kLays) o.push_back({l.id, l.name});
    return o;
  }();
  return v;
}

KeyboardInfo keyboardInUse(Host& host, const Prefs& p) {
  const std::string id = p.text("keys.layout");
  for (const Lay& l : kLays) if (id == l.id) return table(l);
  KeyboardInfo k = host.keyboard();
  int known = 0;
  for (int i = 1; i < 49; ++i) known += !k.label[i].empty();
  if (known < 30) return table(kLays[0]);
  if (k.shape == KeyboardInfo::Unknown) k.shape = k.label[48].empty() || k.label[48] == k.label[47] ? KeyboardInfo::Ansi : KeyboardInfo::Iso;
  return k;
}

// As the Mac and Windows hosts do it (keyOf in main_mac.mm): the character says which key it is, and one that is no key of
// its own is named after its place on an American keyboard.
Key keyAtPlace(const KeyboardInfo& k, int i) {
  if (i < 1 || i > 48) return Key::Unknown;
  const std::string& t = k.label[i];
  if (t.size() == 1) {
    static const std::pair<char, Key> signs[] = {{'+', Key::Plus}, {'=', Key::Plus}, {'-', Key::Minus}, {',', Key::Comma}, {'.', Key::Period}, {'`', Key::Grave}, {'/', Key::Slash},
                                                 {';', Key::Semicolon}, {'\'', Key::Quote}, {'[', Key::LeftBracket}, {']', Key::RightBracket}, {'\\', Key::Backslash}};
    for (auto [c, key] : signs) if (t[0] == c) return key;
    if (const Key l = letterKey(t[0]); l != Key::Unknown) return l;
  }
#if defined(__APPLE__)
  if (k.shape == KeyboardInfo::Iso && (i == 1 || i == 48)) return i == 48 ? Key::Grave : Key::Unknown;  // the Mac has the two changed over
#endif
  return i == 47 ? Key::Backslash : i == 48 ? Key::Iso : keyAtPos((uint8_t)i);
}

std::string capText(const KeyboardInfo& k, Key key) {
  if (key == Key::Unknown) return {};
  for (int i = 1; i < 49; ++i) if (keyAtPlace(k, i) == key && !k.label[i].empty()) return printed(k.label[i]);
  return {};
}
std::string capText(const KeyboardInfo& k, int place) { return place >= 1 && place <= 48 ? printed(k.label[place]) : std::string(); }

std::string keyboardName(const KeyboardInfo& k) {
  std::string d = k.device;
  for (char& c : d) if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
  static const std::pair<const char*, const char*> known[] = {  // the first that fits: the longer names come first
      {"mx mchncl m", "Logitech MX Mechanical Mini"}, {"mx mechanical mini", "Logitech MX Mechanical Mini"}, {"mx mchncl", "Logitech MX Mechanical"}, {"mx mechanical", "Logitech MX Mechanical"},
      {"mx keys m", "Logitech MX Keys Mini"}, {"mx keys s", "Logitech MX Keys S"}, {"mx keys", "Logitech MX Keys"}, {"wave keys", "Logitech Wave Keys"}, {"ergo k860", "Logitech Ergo K860"},
      {"pop keys", "Logitech POP Keys"}, {"pop icon", "Logitech POP Icon Keys"}, {"k380", "Logitech K380"}, {"k480", "Logitech K480"}, {"k780", "Logitech K780"}, {"craft", "Logitech Craft"},
      {"apple internal", "MacBook's own keyboard"}, {"magic keyboard", "Apple Magic Keyboard"}, {"apple keyboard", "Apple Keyboard"}, {"keychron", ""}, {"nuphy", ""}, {"razer", ""}, {"corsair", ""},
      {"steelseries", ""}, {"hyperx", ""}, {"ducky", ""}, {"logitech", ""}, {"microsoft", ""}, {"cherry", ""}, {"das keyboard", ""}, {"lofree", ""}, {"akko", ""}, {"wooting", ""}, {"asus", ""}};
  for (auto& [part, name] : known) if (d.find(part) != std::string::npos) return *name ? name : k.device;
  return {};
}

}  // namespace fn::frame

namespace fn::ui {
using frame::keyAtPlace;

namespace {
constexpr float kWide = 15, kRowsH = 5.72f, kGap = 0.07f;  // key widths: a keyboard without the number pad
constexpr bool kMac = kPrimary == kCmd;
constexpr uint32_t kSystem = kMac ? kCtrl : kCmd;  // the Mac's Control key, the Windows key elsewhere

SkPaint line(SkColor c, float w) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStroke(true);
  p.setStrokeWidth(w);
  p.setColor(c);
  return p;
}
}  // namespace

KeyboardPic::KeyboardPic(KeyboardInfo k) : fK(std::move(k)) {
  setMeasured();
  YGNodeStyleSetMaxWidth(node(), 760);
  build();
}

void KeyboardPic::setKeyboard(KeyboardInfo k) {
  if (k == fK) return;
  fK = std::move(k);
  build();
  invalidate();
}

void KeyboardPic::build() {
  fCaps.clear();
  fHot = -1;
  const bool ansi = fK.shape == KeyboardInfo::Ansi, iso = fK.shape == KeyboardInfo::Iso;
  float x = 0, y = 0, h = 0.72f;
  auto put = [&](float w, Cap c) { c.r = SkRect::MakeXYWH(x, y, w, h); x += w; fCaps.push_back(std::move(c)); };
  auto key = [&](float w, Key k, const char* t) { put(w, {{}, k, 0, t}); };
  auto plain = [&](float w, const char* t) { put(w, {{}, Key::Unknown, 0, t, false, true}); };
  auto mod = [&](float w, uint32_t bit, const char* mac, const char* win) { put(w, {{}, Key::Unknown, bit, kMac ? mac : win}); };
  auto places = [&](int from, int to) {
    for (int i = from; i <= to; ++i) {
      const Key k = keyAtPlace(fK, i);
      put(1, {{}, k, 0, frame::capText(fK, i), false, k == Key::Unknown});
    }
  };
  auto next = [&](float height) { x = 0; y += h; h = height; };
  static constexpr Key kF[12] = {Key::F1, Key::F2, Key::F3, Key::F4, Key::F5, Key::F6, Key::F7, Key::F8, Key::F9, Key::F10, Key::F11, Key::F12};
  key(1.2f, Key::Escape, "esc");
  for (int i = 0; i < 12; ++i) key(1.05f, kF[i], ("F" + std::to_string(i + 1)).c_str());
  key(1.2f, Key::Delete, kMac ? "⌦" : "Del");
  next(1);
  places(1, 13);
  key(2, Key::Backspace, "⌫");
  next(1);
  key(1.5f, Key::Tab, "⇥");
  places(14, 25);
  if (ansi) places(47, 47), fCaps.back().r.fRight = kWide;
  else {
    key(1.5f, Key::Enter, "↩");
    fCaps.back().tall = true;
  }
  next(1);
  plain(1.75f, "⇪");
  places(26, 36);
  if (ansi) key(2.25f, Key::Enter, "↩");
  else places(47, 47);
  next(1);
  mod(iso ? 1.25f : 2.25f, kShift, "⇧", "Shift");
  if (iso) places(48, 48);
  places(37, 46);
  mod(kWide - x, kShift, "⇧", "Shift");
  next(1);
  if (kMac) {
    plain(1, "fn");
    mod(1, kCtrl, "⌃", "");
    mod(1, kAlt, "⌥", "");
    mod(1.3f, kCmd, "⌘", "");
    key(5.4f, Key::Space, "");
    mod(1.3f, kCmd, "⌘", "");
    mod(1, kAlt, "⌥", "");
  } else {
    mod(1.25f, kCtrl, "", "Ctrl");
    mod(1.25f, kSystem, "", "Win");
    mod(1.25f, kAlt, "", "Alt");
    key(5.75f, Key::Space, "");
    plain(1.25f, "AltGr");
    mod(1.25f, kCtrl, "", "Ctrl");
  }
  const float left = x;
  h = 0.5f;
  y += 0.5f;
  key(1, Key::Left, "←");
  key(1, Key::Down, "↓");
  key(1, Key::Right, "→");
  x = left + 1;
  y -= 0.5f;
  key(1, Key::Up, "↑");
}

float KeyboardPic::heightFor(float w) { return std::round(w / (kWide + 0.5f) * (kRowsH + 0.5f)); }
float KeyboardPic::unit() const { return bounds().width() / (kWide + 0.5f); }

SkSize KeyboardPic::measure(float maxW, bool wExact, float, bool) {
  const float w = wExact ? maxW : std::min(maxW, 760.f);
  return {w, heightFor(w)};
}

SkRect KeyboardPic::rectOf(const Cap& c) const {
  const float u = unit(), g = kGap * u / 2, o = 0.25f * u;
  SkRect r = SkRect::MakeLTRB(o + c.r.left() * u + g, o + c.r.top() * u + g, o + c.r.right() * u - g, o + c.r.bottom() * u - g);
  if (c.tall) r.fBottom += u;
  return r;
}

SkRect KeyboardPic::capOf(Key k) const {
  for (const Cap& c : fCaps) if (c.key == k && k != Key::Unknown) return rectOf(c);
  return SkRect::MakeEmpty();
}
SkRect KeyboardPic::capOfMod(uint32_t bit) const {
  for (const Cap& c : fCaps) if (c.mod == bit && bit) return rectOf(c);
  return SkRect::MakeEmpty();
}

int KeyboardPic::at(SkPoint p) const {
  for (size_t i = 0; i < fCaps.size(); ++i)
    if (!fCaps[i].plain && rectOf(fCaps[i]).contains(p.x(), p.y())) return (int)i;
  return -1;
}

void KeyboardPic::modsMoved(uint32_t was) {
  if (mods() == was) return;
  invalidate();
  if (onMods) onMods(mods());
}
void KeyboardPic::setMods(uint32_t clicked) {
  if (clicked == fClicked) return;
  fClicked = clicked;
  invalidate();
}
void KeyboardPic::keysChanged(SkPoint, uint32_t m) {
  const uint32_t was = mods();
  fHeldMods = m & (kShift | kAlt | kCtrl | kCmd);
  modsMoved(was);
}
void KeyboardPic::hoverChanged() {
  if (hovered()) {  // a text field that still has the focus would get the keys
    if (pressed && window()->focused() && window()->focused()->typing()) window()->focus(this);
    return;
  }
  hover(-1);
  const uint32_t was = mods();
  fHeldMods = 0;
  modsMoved(was);
}

void KeyboardPic::hover(int i) {
  if (i == fHot) return;
  fHot = i;
  std::string t;
  if (i >= 0) {
    const Cap& c = fCaps[(size_t)i];
    if (c.mod && modMark) t = modMark(c.mod).tip;
    if (!c.mod && mark) t = mark(c.key, mods()).tip;
  }
  tip = t;
  cursor = i >= 0 ? Cursor::Point : Cursor::None;
  invalidate();
}

bool KeyboardPic::target(SkPoint p, Key& key, uint32_t& bit) {
  const int i = at(p);
  hover(i);
  if (i < 0) return false;
  key = fCaps[(size_t)i].key;
  bit = fCaps[(size_t)i].mod;
  return true;
}

bool KeyboardPic::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Move) { hover(at(p)); return false; }
  if (e.kind != PointerEvent::Down) return false;
  if (e.button >= kKeyButton) {  // pressed on the real keyboard
    const Key k = (Key)(e.button - kKeyButton);
    SkRect r = capOf(k);
    if (r.isEmpty()) r = SkRect::MakeXYWH(p.x(), p.y(), 1, 1);
    for (size_t i = 0; i < fCaps.size(); ++i) if (fCaps[i].key == k) hover((int)i);
    r.offset(winRect().left(), winRect().top());
    if (onKey) onKey(k, mods(), r);
    return true;
  }
  const int i = at(p);
  if (i < 0) return false;
  const Cap& c = fCaps[(size_t)i];
  if (c.mod) {  // a click on it holds it, the next one lets go
    const uint32_t was = mods();
    if (e.button == 0) fClicked ^= c.mod;
    modsMoved(was);
    return true;
  }
  const auto& f = e.button == 1 ? onKeyMenu : onKey;
  SkRect r = rectOf(c);
  r.offset(winRect().left(), winRect().top());
  if (f && (e.button == 0 || e.button == 1)) f(c.key, mods(), r);
  return true;
}

void KeyboardPic::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const float u = unit(), round = std::min(u * 0.13f, 6.f);
  const SkRect all = SkRect::MakeWH(bounds().width(), bounds().height());
  const SkRRect plate = SkRRect::MakeRectXY(all.makeInset(0.5f, 0.5f), u * 0.2f, u * 0.2f);
  c->drawRRect(plate, fillP(th.well));
  c->drawRRect(plate, line(withAlpha(th.ink, 0.12f), 1));
  for (size_t i = 0; i < fCaps.size(); ++i) {
    const Cap& k = fCaps[i];
    const SkRect r = rectOf(k);
    const bool on = k.mod && (mods() & k.mod), sel = !k.mod && k.key != Key::Unknown && k.key == fSel, hot = (int)i == fHot;
    const KeyMark m = k.plain ? KeyMark{} : k.mod ? (modMark ? modMark(k.mod) : KeyMark{}) : mark ? mark(k.key, mods()) : KeyMark{};
    SkPathBuilder b;  // the cap; the European Enter is wider above than below
    if (k.tall) {
      const float in = r.left() + 0.25f * u, mid = r.top() + u;
      b.moveTo(r.left(), r.top()).lineTo(r.right(), r.top()).lineTo(r.right(), r.bottom()).lineTo(in, r.bottom()).lineTo(in, mid - kGap * u).lineTo(r.left(), mid - kGap * u).close();
    } else b.addRRect(SkRRect::MakeRectXY(r, round, round));
    const SkPath cap = b.detach();
    SkColor face = mix(th.ink, th.panel, k.plain ? 0.03f : 0.09f);
    if (m.color) face = mix(m.color, face, m.dim ? 0.14f : 0.34f);
    if (on) face = th.accentFill;
    if (hot) face = shade(face, th.light ? -0.05f : 0.08f);
    SkPaint fill = fillP(face);
    if (k.tall) fill.setPathEffect(SkCornerPathEffect::Make(round));
    c->drawPath(cap, fill);
    SkPaint rim = line(sel ? th.accent : withAlpha(th.ink, 0.1f), sel ? 2 : 1);
    if (k.tall) rim.setPathEffect(SkCornerPathEffect::Make(round));
    c->drawPath(cap, rim);
    const SkColor ink = on ? th.onAccent : k.plain ? th.dis : th.ink;
    const bool marked = !m.text.empty() || m.icon, low = r.height() < u * 0.8f, half = r.height() < u * 0.5f;
    const float fs = std::clamp(u * (k.mod || k.text.size() > 3 ? 0.27f : 0.33f), 8.f, 15.f) * (low ? 0.82f : 1);
    if (!marked || (half && !m.icon)) {  // no room for words on half a key: the colour and the tip say it
      textAt(c, x, k.text, r.centerX() + (k.tall ? 0.12f * u : 0) - textW(x, k.text, fs) / 2, r.centerY() + fs * 0.36f, fs, ink);
      continue;
    }
    const float small = std::max(8.f, fs * 0.78f);
    if (m.icon) {
      const float s = std::min(u * 0.44f, r.height() * 0.6f);
      const SkColor q = on ? th.onAccent : m.dim ? th.mut : th.ink;
      if (low) m.icon(c, SkRect::MakeXYWH(r.right() - s - 3, r.centerY() - s / 2, s, s), q);
      else m.icon(c, SkRect::MakeXYWH(r.centerX() - s / 2, r.bottom() - s - u * 0.1f, s, s), q);
      textAt(c, x, k.text, r.left() + u * 0.12f, low ? r.centerY() + small * 0.36f : r.top() + small + u * 0.03f, small, on ? th.onAccent : th.lab);
      continue;
    }
    textAt(c, x, k.text, r.left() + u * 0.12f, low ? r.top() + small : r.top() + small + u * 0.04f, small, ink);
    c->save();
    c->clipRect(r.makeInset(2, 1));
    const float ts = std::clamp(u * 0.2f, 7.f, 10.f), room = r.width() - 6;
    auto cut = [&](std::string t) {
      if (textW(x, t, ts) <= room) return t;
      while (!t.empty() && textW(x, t + "…", ts) > room) {
        while (!t.empty() && ((unsigned char)t.back() & 0xC0) == 0x80) t.pop_back();
        if (!t.empty()) t.pop_back();
      }
      return t + "…";
    };
    // a high key has room for two lines of whole words
    std::string one, two = m.text;
    if (!low && textW(x, two, ts) > room)
      for (size_t at = two.rfind(' '); at != std::string::npos && at; at = two.rfind(' ', at - 1))
        if (textW(x, two.substr(0, at), ts) <= room) { one = two.substr(0, at); two = two.substr(at + 1); break; }
    const SkColor say = m.dim ? th.mut : th.lab;
    const float base = r.bottom() - (low ? 2.5f : one.empty() ? 5 : 3.5f);
    if (!one.empty()) textAt(c, x, one, r.left() + 3, base - ts - 0.5f, ts, say);
    textAt(c, x, cut(two), r.left() + 3, base, ts, say);
    c->restore();
  }
}

}  // namespace fn::ui
