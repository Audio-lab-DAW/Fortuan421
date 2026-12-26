#include "keyboard/key_piano.h"

#include <yoga/Yoga.h>

#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/frame_bars.h"
#include "frame/json.h"
#include "include/core/SkRRect.h"
#include "keyboard/genie.h"
#include "keyboard/mini_push.h"
#include "midiwin/midiwin.h"
#include "pianoroll/piano_roll.h"
#include "song/song.h"

namespace fn::ui {
namespace kp {

const std::vector<ScaleDef>& scales() {
  static const std::vector<ScaleDef> s = {
      {"major", "Major", {0, 2, 4, 5, 7, 9, 11}}, {"minor", "Minor", {0, 2, 3, 5, 7, 8, 10}}, {"dorian", "Dorian", {0, 2, 3, 5, 7, 9, 10}},
      {"mixolydian", "Mixolydian", {0, 2, 4, 5, 7, 9, 10}}, {"lydian", "Lydian", {0, 2, 4, 6, 7, 9, 11}}, {"phrygian", "Phrygian", {0, 1, 3, 5, 7, 8, 10}},
      {"locrian", "Locrian", {0, 1, 3, 5, 6, 8, 10}}, {"dim", "Diminished", {0, 1, 3, 4, 6, 7, 9, 10}}, {"wholehalf", "Whole-half", {0, 2, 3, 5, 6, 8, 9, 11}},
      {"whole", "Whole tone", {0, 2, 4, 6, 8, 10}}, {"blues", "Minor blues", {0, 3, 5, 6, 7, 10}}, {"minpent", "Minor pentatonic", {0, 3, 5, 7, 10}},
      {"majpent", "Major pentatonic", {0, 2, 4, 7, 9}}, {"harmmin", "Harmonic minor", {0, 2, 3, 5, 7, 8, 11}}, {"melmin", "Melodic minor", {0, 2, 3, 5, 7, 9, 11}},
      {"superloc", "Super Locrian", {0, 1, 3, 4, 6, 8, 10}}, {"bhairav", "Bhairav", {0, 1, 4, 5, 7, 8, 11}}, {"hungmin", "Hungarian minor", {0, 2, 3, 6, 7, 8, 11}},
      {"mingypsy", "Minor gypsy", {0, 1, 4, 5, 7, 8, 10}}, {"hirajoshi", "Hirajoshi", {0, 2, 3, 7, 8}}, {"insen", "In-Sen", {0, 1, 5, 7, 10}},
      {"iwato", "Iwato", {0, 1, 5, 6, 10}}, {"kumoi", "Kumoi", {0, 2, 3, 7, 9}}, {"pelog", "Pelog", {0, 1, 3, 4, 7, 8}}, {"spanish", "Spanish", {0, 1, 3, 4, 5, 6, 8, 10}}};
  return s;
}

const std::vector<ChordDef>& chords() {
  static const std::vector<ChordDef> c = {
      {"triad", "Triad", {0, 2, 4}, {0, 4, 7}}, {"seventh", "7th", {0, 2, 4, 6}, {0, 4, 7, 10}}, {"ninth", "9th", {0, 2, 4, 6, 8}, {0, 4, 7, 10, 14}},
      {"sixth", "6th", {0, 2, 4, 5}, {0, 4, 7, 9}}, {"add9", "Add 9", {0, 2, 4, 8}, {0, 4, 7, 14}}, {"sus2", "Sus 2", {0, 1, 4}, {0, 2, 7}},
      {"sus4", "Sus 4", {0, 3, 4}, {0, 5, 7}}, {"major", "Major", {}, {0, 4, 7}}, {"minor", "Minor", {}, {0, 3, 7}}, {"dim", "Dim", {}, {0, 3, 6}},
      {"aug", "Aug", {}, {0, 4, 8}}, {"power", "Power", {}, {0, 7}}, {"octave", "Octave", {}, {0, 12}}};
  return c;
}

bool inScale(const Cfg& c, int p) {
  const auto& n = scales()[c.scale].notes;
  return std::find(n.begin(), n.end(), ((p - c.root) % 12 + 12) % 12) != n.end();
}

namespace {
std::vector<int> scaleNotes(const Cfg& c, int lo, int hi) {
  std::vector<int> a;
  for (int p = lo; p <= hi; ++p) if (inScale(c, p)) a.push_back(p);
  return a;
}
// places by row, from the bottom: Z row, A row, Q row, number row
constexpr int kRow0[4] = {37, 26, 14, 1}, kRowN[4] = {10, 11, 12, 13};
}  // namespace

std::vector<int> keyMap(const Cfg& c, bool piano) {
  std::vector<int> m(kKeys + 1, kNone);
  if (!(c.lock && c.inKey)) {  // the tracker layout: Z row and A row one octave, Q row and numbers the next
    static const int z[] = {0, 2, 4, 5, 7, 9, 11, 12, 14, 16}, a[] = {kNone, 1, 3, kNone, 6, 8, 10, kNone, 13, 15, kNone};
    static const int q[] = {12, 14, 16, 17, 19, 21, 23, 24, 26, 28, 29, 31}, n[] = {kNone, kNone, 13, 15, kNone, 18, 20, 22, kNone, 25, 27, kNone, 30};
    for (int i = 0; i < 10; ++i) m[37 + i] = z[i];
    for (int i = 0; i < 11; ++i) m[26 + i] = a[i];
    for (int i = 0; i < 12; ++i) m[14 + i] = q[i];
    for (int i = 0; i < 13; ++i) m[1 + i] = n[i];
    return m;
  }
  const std::vector<int> A = scaleNotes(c, -24, 120);
  int st = 0;
  while (st < (int)A.size() && A[st] < (c.fixed ? 0 : c.root)) ++st;
  const int n = (int)scales()[c.scale].notes.size(), lay = piano ? c.layPiano : c.layQwerty;
  auto put = [&](int pos, int d) { if (st + d >= 0 && st + d < (int)A.size()) m[pos] = A[st + d]; };
  if (lay == 0) {  // piano style: the two lower rows zig-zag up the scale, the two upper rows the same an octave higher
    for (int i = 0; i < 21; ++i) put(i % 2 == 0 ? 26 + i / 2 : 37 + i / 2, i - 1);
    for (int i = 0; i < 25; ++i) put(i < 2 ? 1 + i : i % 2 == 0 ? 14 + (i - 2) / 2 : 3 + (i - 3) / 2, n + i - 2);
  } else {
    const int step = lay == 1 ? 3 : lay == 2 ? 2 : n;
    for (int r = 0; r < 4; ++r) for (int i = 0; i < kRowN[r]; ++i) put(kRow0[r] + i, r * step + i);
  }
  return m;
}

std::vector<int> chordNotes(const Cfg& c, int p) {
  if (c.chord < 0) return {p};
  const ChordDef& d = chords()[c.chord];
  std::vector<int> a;
  if (!d.degrees.empty() && c.lock && inScale(c, p)) {
    const std::vector<int> A = scaleNotes(c, std::max(0, p - 24), std::min(160, p + 48));
    const int i = int(std::find(A.begin(), A.end(), p) - A.begin());
    for (int k : d.degrees) if (i + k < (int)A.size()) a.push_back(A[i + k]);
  } else {
    for (int k : d.fixed) a.push_back(p + k);
  }
  for (int k = 0; k < std::min(c.inversion, (int)a.size() - 1); ++k) { const int f = a.front(); a.erase(a.begin()); a.push_back(f + 12); std::sort(a.begin(), a.end()); }
  if (c.voicing == 1 && a.size() >= 3) { const int f = a[a.size() - 2]; a.erase(a.end() - 2); a.insert(a.begin(), f - 12); }
  else if (c.voicing == 2 && a.size() >= 3) { a[1] += 12; std::sort(a.begin(), a.end()); }
  else if (c.voicing == 3) a.insert(a.begin(), a[0] - 12);
  std::vector<int> r;
  for (int x : a) if (x >= 0 && x <= 127 && std::find(r.begin(), r.end(), x) == r.end()) r.push_back(x);
  return r;
}

static const char* const kNames[kKeys + 1] = {"", "`", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "=", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "[", "]",
                                              "A", "S", "D", "F", "G", "H", "J", "K", "L", ";", "'", "Z", "X", "C", "V", "B", "N", "M", ",", ".", "/"};
const char* posName(int pos) { return pos > 0 && pos <= kKeys ? kNames[pos] : ""; }

int posOfKey(Key k) {
  if (k == Key::Comma) return 44;
  if (k == Key::Minus) return 12;
  if (k == Key::Plus) return 13;
  for (int i = 1; i <= kKeys; ++i) if (kNames[i][0] >= '0' && kNames[i][0] <= 'Z' && kNames[i][0] != ';' && kNames[i][0] != '=' && letterKey(kNames[i][0]) == k) return i;
  return 0;
}

int placeOf(const KeyEvent& e) { return e.pos ? e.pos : e.pad != Key::Unknown ? 0 : posOfKey(e.key); }

int padOfPos(int pos) {
  static const int first[4] = {37, 26, 14, 2};
  for (int r = 0; r < 4; ++r) if (pos >= first[r] && pos < first[r] + 4) return r * 4 + pos - first[r];
  return -1;
}
}  // namespace kp

namespace {
constexpr const char* kNN[12] = {"C", "D♭", "D", "E♭", "E", "F", "G♭", "G", "A♭", "A", "B♭", "B"};
constexpr const char* kPads[16] = {"Kick", "Rim", "Snare", "Clap", "Snare 2", "Tom low", "Hat closed", "Tom", "Hat pedal", "Tom", "Hat open", "Tom", "Tom high", "Crash", "Tom", "Ride"};
constexpr float kMin[8] = {22, 300, 326, 18, 300, 256, 380, 260}, kMax[8] = {60, 1100, 620, 48, 760, 440, 1000, 800};
constexpr int kMouse = 1000;
constexpr float kBtnH = 20, kHeadTop = 5, kHeadH = kHeadTop + kBtnH + 5;  // the row with the buttons, above the keys
constexpr float kNear = 16;        // this close to the keys the row comes out
constexpr double kSlide = .14, kStay = .4, kFirst = 2;  // seconds: the slide, how long it waits before it goes, and after the window was opened
constexpr float kRestPad = 5;  // the see-through edge around the keys while the pointer is away
constexpr float kRestAlpha = 0.88f;  // see-through, but what lies behind must not disturb the letters
bool black(int off) { const int p = ((off % 12) + 12) % 12; return p == 1 || p == 3 || p == 6 || p == 8 || p == 10; }
void absAt(View* v, float l, float t, float w, float h) {
  YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(v->node(), YGEdgeLeft, l);
  YGNodeStyleSetPosition(v->node(), YGEdgeTop, t);
  v->width(w).height(h);
}

// the icons of the old web app's keyboard window
const Icon kPianoIcon{16, {{"M3.1 2.5h9.8a1.6 1.6 0 0 1 1.6 1.6v7.8a1.6 1.6 0 0 1-1.6 1.6H3.1a1.6 1.6 0 0 1-1.6-1.6V4.1a1.6 1.6 0 0 1 1.6-1.6z", 1.3f}, {"M5.8 3v10M10.2 3v10", 1.1f},
                           {"M4.5 3h2.6v5.6H4.5zM8.9 3h2.6v5.6H8.9z", 0}}};
const Icon kQwertyIcon{16, {{"M2.6 3.2h10.8a1.7 1.7 0 0 1 1.7 1.7v6.2a1.7 1.7 0 0 1-1.7 1.7H2.6a1.7 1.7 0 0 1-1.7-1.7V4.9a1.7 1.7 0 0 1 1.7-1.7z", 1.3f},
                            {"M3 5.3h1.7v1.6H3zM5.6 5.3h1.7v1.6H5.6zM8.2 5.3h1.7v1.6H8.2zM10.8 5.3h1.7v1.6h-1.7zM4.2 7.6h1.7v1.6H4.2zM6.9 7.6h1.7v1.6H6.9zM9.6 7.6h1.7v1.6H9.6zM4.8 9.9h6.4v1.4H4.8z", 0}}};
const Icon kPadsIcon{16, {{"M2.9 1.5h3a1.4 1.4 0 0 1 1.4 1.4v3a1.4 1.4 0 0 1-1.4 1.4h-3a1.4 1.4 0 0 1-1.4-1.4v-3a1.4 1.4 0 0 1 1.4-1.4zM10.1 8.7h3a1.4 1.4 0 0 1 1.4 1.4v3a1.4 1.4 0 0 1-1.4 1.4h-3a1.4 1.4 0 0 1-1.4-1.4v-3a1.4 1.4 0 0 1 1.4-1.4z", 0},
                          {"M10.1 1.5h3a1.4 1.4 0 0 1 1.4 1.4v3a1.4 1.4 0 0 1-1.4 1.4h-3a1.4 1.4 0 0 1-1.4-1.4v-3a1.4 1.4 0 0 1 1.4-1.4zM2.9 8.7h3a1.4 1.4 0 0 1 1.4 1.4v3a1.4 1.4 0 0 1-1.4 1.4h-3a1.4 1.4 0 0 1-1.4-1.4v-3a1.4 1.4 0 0 1 1.4-1.4z", 0, 0.6f}}};
const Icon kPushIcon{16, {{"M3.1 1.5h9.8a1.6 1.6 0 0 1 1.6 1.6v9.8a1.6 1.6 0 0 1-1.6 1.6H3.1a1.6 1.6 0 0 1-1.6-1.6V3.1a1.6 1.6 0 0 1 1.6-1.6z", 1.3f},
                          {"M4 4h8v1.5H4zM4 7h2v1.6H4zM7 7h2v1.6H7zM10 7h2v1.6h-2zM4 10h2v1.6H4zM7 10h2v1.6H7zM10 10h2v1.6h-2z", 0}}};
const Icon kCompactIcon{16, {{"M8 2v6M5.5 5.7 8 8.2l2.5-2.5M2.5 11.5h11v2.5h-11z", 1.4f}}};
const Icon kHideIcon{16, {{"M3.5 8h9", 1.8f}}};

// a button with an icon before its word; the word goes away where there is no room, the icon stays
class IconText : public Button {
 public:
  IconText(std::string name, const Icon* icon, std::function<void()> f) : Button(name, std::move(f)), fIcon(icon), fName(std::move(name)) { bare(false); }
  void bare(bool b) {
    fBare = b;
    fLabel->setHidden(b);
    YGNodeStyleSetPadding(node(), YGEdgeLeft, b ? 14 : 27);
    YGNodeStyleSetPadding(node(), YGEdgeRight, b ? 14 : 9);
    relayout();
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    Button::paint(c, x);
    const SkRect b = bounds();
    drawIcon(c, *fIcon, SkRect::MakeXYWH(fBare ? b.centerX() - 7 : 8, b.centerY() - 7, 14, 14), fOn ? 0xffffffff : x.th.btnInk);
  }
  void name(const std::string& n) { if (n != fName) { fName = n; setText(n); } }
  std::string describe() const override { return fName; }

 private:
  const Icon* fIcon;
  std::string fName;
  bool fBare = false;
};

class Grip : public View {  // the dots in the head: they move the window
 public:
  Grip() { width(14).height(18); tip = "Drag to move the keyboard anywhere"; }
  void paint(SkCanvas* c, const Ctx& x) override {
    for (int i = 0; i < 2; ++i)
      for (int k = 0; k < 3; ++k) c->drawCircle(4 + i * 5.f, bounds().centerY() - 5 + k * 5.f, 1.2f, fillP(withAlpha(x.th.ink, hovered() ? 0.8f : 0.5f)));
  }
  void hoverChanged() override { invalidate(); }
};

// the head and the empty room around the keys move the window
class Head : public View {
 public:
  explicit Head(KeyPiano* k) : fK(k) {}
  bool pointer(const PointerEvent& e, SkPoint p) override {
    const SkPoint w = SkPoint::Make(winRect().left() + p.x(), winRect().top() + p.y());
    if (e.kind == PointerEvent::Down && e.button == 0) { fOff = SkPoint::Make(w.x() - fK->px, w.y() - fK->py); fDrag = true; return true; }
    if (e.kind == PointerEvent::Move && fDrag) { fK->moveTo(w.x() - fOff.x(), w.y() - fOff.y(), true); return true; }
    if (e.kind == PointerEvent::Up && fDrag) { fDrag = false; fK->save(); return true; }
    return false;
  }

 private:
  KeyPiano* fK;
  bool fDrag = false;
  SkPoint fOff{0, 0};
};

class Corner : public View {  // drag = bigger or smaller, the shape stays
 public:
  explicit Corner(KeyPiano* k) : fK(k) { tip = "Drag to make the keyboard bigger or smaller"; }
  void hoverChanged() override { invalidate(); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds();
    for (int i = 0; i < 3; ++i) c->drawLine(b.right() - 3 - i * 4, b.bottom() - 2, b.right() - 2, b.bottom() - 3 - i * 4, lineP(withAlpha(x.th.ink, hovered() ? 0.8f : 0.35f)));
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    const float x = winRect().left() + p.x(), y = winRect().top() + p.y();
    if (e.kind == PointerEvent::Down && e.button == 0) { fDrag = true; fX = x; fY = y; fU = fK->curUnit(); fS = fK->bodySize(); return true; }
    if (e.kind == PointerEvent::Move && fDrag) {
      const float a = (fS.width() + x - fX) / fS.width(), b = (fS.height() + y - fY) / fS.height();
      fK->setUnit(fU * (std::fabs(a - 1) > std::fabs(b - 1) ? a : b));
      return true;
    }
    if (e.kind == PointerEvent::Up && fDrag) { fDrag = false; fK->save(); return true; }
    return false;
  }

 private:
  KeyPiano* fK;
  bool fDrag = false;
  float fX = 0, fY = 0, fU = 0;
  SkSize fS{1, 1};
};

class Body : public View {
 public:
  explicit Body(KeyPiano* k) : fK(k) {}
  struct Hit { SkRect r; int off; bool blk; };

  std::vector<Hit> hits() const {
    std::vector<Hit> h;
    const float W = bounds().width(), H = bounds().height();
    if (fK->mode == 2) {
      const float g = 5, w = (W - 3 * g) / 4, k = (H - 3 * g) / 4;
      for (int i = 0; i < 16; ++i) h.push_back({SkRect::MakeXYWH((i % 4) * (w + g), (3 - i / 4) * (k + g), w, k), i, false});
      return h;
    }
    const std::vector<int> map = kp::keyMap(fK->cfg, fK->mode == 0);
    if (fK->mode == 1) {
      static const float in[4] = {0, 1.5f, 1.8f, 2.3f};
      static const int first[4] = {1, 14, 26, 37}, n[4] = {13, 12, 11, 10};
      const float g = 4, w = (W - 12 * g) / 13.05f, k = (H - 3 * g) / 4;
      for (int r = 0; r < 4; ++r) for (int i = 0; i < n[r]; ++i) h.push_back({SkRect::MakeXYWH(in[r] * w * 0.33f + i * (w + g), r * (k + g), w, k), first[r] + i, false});
      return h;  // off = the place here
    }
    const int R = fK->rows;
    const float g = 6, rh = (H - (R - 1) * g) / R;
    int e = std::min((R - 1) / 2, fK->octave);
    for (int row = 0; row < R; ++row) {
      int lo, hi;
      if (R == 1) {
        lo = 0; hi = 31;
        if (fK->act() && fK->cfg.inKey) { for (int o : map) if (o != kp::kNone) { lo = std::min(lo, o); hi = std::max(hi, o); } hi = std::min(hi, lo + 47); }
      } else if (R == 2) { lo = row == 0 ? 12 : 0; hi = lo + (row == 0 ? 19 : 16); }
      else { lo = 12 * (R - 1 - row - e); hi = lo + 16; }
      while (black(lo + fK->octave * 12)) --lo;
      int wh = 0;
      for (int o = lo; o <= hi; ++o) if (!black(o)) ++wh;
      const float w = W / wh, y = row * (rh + g);
      int wi = 0;
      for (int o = lo; o <= hi; ++o) {
        if (black(o)) h.push_back({SkRect::MakeXYWH((wi - 0.3f) * w, y, w * 0.6f, rh * 0.62f), o, true});
        else h.push_back({SkRect::MakeXYWH(wi++ * w, y, w - 2, rh), o, false});
      }
    }
    return h;
  }

  int offAt(SkPoint p) const {  // black keys lie on top
    const std::vector<Hit> h = hits();
    for (int b = 1; b >= 0; --b) for (const Hit& k : h) if (k.blk == (b == 1) && k.r.contains(p.x(), p.y())) return k.off;
    return kp::kNone;
  }

  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down && e.button == 0) {
      fNow = kp::kNone;
      play(p);
      fDown = true;
      return true;
    }
    if (e.kind == PointerEvent::Move && fDown) { play(p); return true; }  // sliding over the keys plays them
    if (e.kind == PointerEvent::Up && fDown) { fDown = false; fNow = kp::kNone; fK->release(kMouse); return true; }
    return e.kind == PointerEvent::Down;  // nothing under the window gets the press
  }

  void paint(SkCanvas* c, const Ctx& x) override {
    const std::vector<int> lit = fK->lit(), map = kp::keyMap(fK->cfg, fK->mode == 0);
    auto isLit = [&](int p) { return std::find(lit.begin(), lit.end(), p) != lit.end(); };
    const float letters = fK->active() ? 1 : 0.3f;  // the keys are shortcuts now: only the mouse plays here
    const float al = kRestAlpha + (1 - kRestAlpha) * fK->eased();
    if (al < 1) c->saveLayerAlphaf(nullptr, al);
    // the flat look: the theme's greys and its accent for a held key and the root; the drum pads keep a colour a kind
    const bool flat = x.th.flat;
    auto g = [flat](SkColor col) { return flat ? pageC(col) : col; };
    const SkColor on = flat ? x.th.accent : 0xff4cc9f0;
    const SkColor rootB = flat ? mix(on, x.th.bg, 0.45f) : 0xff1f6485, rootW = flat ? mix(on, x.th.ink, 0.35f) : 0xffb5e4f8;
    const SkColor held = flat ? inkOn(on) : 0xff1d2027;  // writing on a held key
    const float q3 = markCorner(3), q5 = ctlCorner(5), q7 = ctlCorner(7);
    const std::vector<Hit> hs = hits();
    if (fK->mode == 0) {
      std::vector<std::string> labels(200);
      for (int i = 1; i <= kp::kKeys; ++i) if (map[i] != kp::kNone && map[i] > -60 && map[i] < 130) { std::string& s = labels[map[i] + 60]; s += (s.empty() ? "" : " ") + fK->keyName(i); }
      for (int pass = 0; pass < 2; ++pass)
        for (const Hit& k : hs) {
          if (k.blk != (pass == 1)) continue;
          const int p = fK->pitchOf(k.off);
          const bool L = isLit(p), out = fK->act() && !kp::inScale(fK->cfg, p), root = fK->act() && ((p - fK->cfg.root) % 12 + 12) % 12 == 0;
          SkColor col = L ? on : k.blk ? (root ? rootB : g(0xff17181c)) : (root ? rootW : g(0xffe6e8ee));
          if (out && !L) col = mix(col, 0xff000000, 0.42f);
          c->drawRoundRect(k.r, q3, q3, fillP(col));
          if (k.blk) c->drawRoundRect(k.r.makeInset(0.5f, 0.5f), q3, q3, lineP(0xff000000));
          const std::string& s = labels[k.off + 60];
          const float fs = std::clamp(k.r.width() * 0.42f, 8.f, 13.f);
          if (!s.empty() && !(R1() && k.r.width() < 9)) {
            // two keys for one note: under each other, so they stay readable
            const size_t sp = s.find(' ');
            const std::string a = s.substr(0, sp), b = sp == std::string::npos ? "" : s.substr(sp + 1);
            const SkColor ink = withAlpha(k.blk && !L ? g(0xffc6cbd6) : L ? held : g(0xff2a2d35), letters);
            const float by = k.r.bottom() - (k.blk ? 6 : fK->compact ? 4 : 16);
            if (!b.empty() && !fK->compact) textAt(c, x, b, k.r.centerX() - textW(x, b, fs) / 2, by - fs - 2.5f, fs, ink, false, true);
            textAt(c, x, a, k.r.centerX() - textW(x, a, fs) / 2, by, fs, ink, false, true);
          }
          if (!k.blk && p % 12 == 0 && !fK->compact) { const std::string n = fK->noteLabel(p); textAt(c, x, n, k.r.centerX() - textW(x, n, 8.5f) / 2, k.r.bottom() - 4, 8.5f, L ? held : g(0xff6a6f7c)); }
        }
    } else if (fK->mode == 1) {
      for (const Hit& k : hs) {
        const int o = map[k.off], p = o == kp::kNone ? -1 : fK->pitchOf(o);
        const bool L = p >= 0 && isLit(p), bl = p >= 0 && black(p), root = p >= 0 && fK->act() && ((p - fK->cfg.root) % 12 + 12) % 12 == 0;
        SkColor col = L ? on : p < 0 ? g(0xff202229) : bl ? g(0xff30333d) : g(0xffdfe2e9);
        if (p >= 0 && !L && fK->act() && !kp::inScale(fK->cfg, p)) col = mix(col, 0xff000000, 0.45f);
        c->drawRoundRect(k.r, q5, q5, fillP(col));
        if (root) c->drawRoundRect(k.r.makeInset(1, 1), ctlCorner(4), ctlCorner(4), lineP(withAlpha(on, 0.85f), 2));
        const SkColor ink = p < 0 ? g(0xff555a66) : L ? held : bl ? g(0xffe6e8ee) : g(0xff1d2027);
        const float fs = std::clamp(k.r.width() * 0.34f, 8.f, 20.f), n = std::clamp(k.r.width() * 0.22f, 7.f, 12.f);
        const std::string s = fK->keyName(k.off);
        textAt(c, x, s, k.r.left() + k.r.width() * 0.14f, k.r.top() + fs + 2, fs, withAlpha(ink, letters), false, true);
        if (p >= 0) { const std::string t = fK->noteLabel(p); textAt(c, x, t, k.r.right() - textW(x, t, n) - 4, k.r.bottom() - 4, n, withAlpha(ink, 0.7f)); }
      }
    } else {
      for (const Hit& k : hs) {
        const bool L = isLit(36 + k.off);
        const SkColor kind = k.off == 0 ? 0xffff7a5c : k.off == 2 || k.off == 4 ? 0xfff5c84c : k.off == 6 || k.off == 8 || k.off == 10 ? 0xff4cc9f0 : 0xff8b8fd6;
        c->drawRoundRect(k.r, q7, q7, fillP(L ? kind : mix(kind, g(0xff17181c), 0.28f)));
        c->drawRoundRect(k.r.makeInset(0.5f, 0.5f), q7, q7, lineP(withAlpha(kind, 0.55f)));
        const float fs = std::clamp(k.r.width() * 0.22f, 12.f, 26.f), n = std::clamp(k.r.width() * 0.12f, 9.f, 14.f);
        static const int first[4] = {37, 26, 14, 2};
        const std::string s = fK->keyName(first[k.off / 4] + k.off % 4);
        const SkColor ink = L ? g(0xff16181d) : g(0xffeef0f5);
        textAt(c, x, s, k.r.left() + 8, k.r.top() + fs + 4, fs, withAlpha(ink, letters), false, true);
        textAt(c, x, kPads[k.off], k.r.left() + 8, k.r.bottom() - 8, n, withAlpha(ink, 0.8f));
      }
    }
    if (al < 1) c->restore();
  }

 private:
  bool R1() const { return fK->rows == 1; }
  void play(SkPoint p) {
    const int o = offAt(p);
    if (o == fNow) return;
    fK->release(kMouse);
    fNow = o;
    if (o == kp::kNone) return;
    if (fK->mode == 2) { fK->press(kMouse, 36 + o, 0.9f, false); return; }
    int off = o;
    if (fK->mode == 1) off = kp::keyMap(fK->cfg, false)[o];
    if (off == kp::kNone) return;
    fK->press(kMouse, fK->pitchOf(fK->mode == 0 ? fK->snapIn(off) : off), 0.85f);
  }
  KeyPiano* fK;
  bool fDown = false;
  int fNow = kp::kNone;
};

MenuItem item(const std::string& l, std::function<void()> f) { MenuItem m; m.label = l; m.run = std::move(f); return m; }
MenuItem tickd(const std::string& l, bool on, std::function<void()> f) { MenuItem m = item(l, std::move(f)); m.check = true; m.checked = on; return m; }
MenuItem sep() { MenuItem m; m.label = "-"; return m; }
void below(Button* b, std::vector<MenuItem> items) { openMenu(*b->window(), std::move(items), {b->winRect().left(), b->winRect().bottom() + 4}); }
}  // namespace

KeyPiano::KeyPiano(ArrangeScreen* a) : fA(a) {
  for (int i = 1; i <= kp::kKeys; ++i) fNames[i] = kp::posName(i);
  setGlass("keys");
  Head* h = add<Head>(this);
  fHead = h;
  h->row().alignItems(1).gap(5);
  fPower = h->add<Toggle>(true, [this](bool v) { setPlay(v); });
  fPower->tip = "Keyboard piano: on = your keys play notes, off = they are shortcuts again and the window hides";
  fGrip = h->add<Grip>();
  fScale = h->add<Button>("Scale", [this] { cfg.lock = !cfg.lock; changed(); });
  fScale->tip = "Scale lock on / off: every key plays a note of the scale. The arrow and a right-click open its settings";
  fScale->onRightClick = [this] { below(fScale, scaleMenu()); };
  fScaleMore = h->add<Button>("▾", [this] { below(fScale, scaleMenu()); });
  fScaleMore->tip = "Scale settings";
  fChord = h->add<Button>("Chord", [this] { cfg.chord = cfg.chord < 0 ? cfg.chordLast : -1; changed(); });
  fChord->tip = "Chords on / off: one key plays a whole chord. The arrow and a right-click open its settings";
  fChord->onRightClick = [this] { below(fChord, chordMenu()); };
  fChordMore = h->add<Button>("▾", [this] { below(fChord, chordMenu()); });
  fChordMore->tip = "Chord settings";
  fInfo = h->add<Label>("", 1, Label::Mut);
  fInfo->grow();
  fDown = h->add<Button>("↓", [this] { octave = std::max(0, octave - 1); changed(); });
  fDown->tip = "One octave down (arrow down)";
  fOct = h->add<Label>(noteLabel(60), 1, Label::Lab, 600);
  fUp = h->add<Button>("↑", [this] { octave = std::min(7, octave + 1); changed(); });
  fUp->tip = "One octave up (arrow up)";
  fMode[3] = h->add<IconText>("Push", &kPushIcon, [this] { mode = 3; fPadsPick = true; changed(); });
  fMode[3]->tip = "Your pads as they are lit, the notes you play, and the clips in Session mode";
  static const char* mn[3] = {"Piano", "QWERTY", "Pads"};
  static const Icon* mi[3] = {&kPianoIcon, &kQwertyIcon, &kPadsIcon};
  static const char* mt[3] = {"Piano keys with the letters that play them", "Your computer keyboard: which key plays which note", "Sixteen drum pads: Z X C V, A S D F, Q W E R, 1 2 3 4"};
  for (int i = 0; i < 3; ++i) {
    fMode[i] = h->add<IconText>(mn[i], mi[i], [this, i] { mode = i; fPadsPick = false; changed(); });
    fMode[i]->tip = mt[i];
    if (i == 0) {
      auto rowsMenu = [this] {
        std::vector<MenuItem> m;
        for (int n = 1; n <= 5; ++n) m.push_back(tickd(std::to_string(n) + (n == 1 ? " row" : " rows"), rows == n, [this, n] { rows = n; mode = 0; fPadsPick = false; changed(); }));
        below(fMode[0], std::move(m));
      };
      fMode[0]->onRightClick = rowsMenu;
      fRows = h->add<Button>("▾", rowsMenu);
      fRows->tip = "How many rows the piano has";
    }
  }
  fCompact = h->add<IconText>("Compact", &kCompactIcon, [this] { compact = !compact; changed(); });
  fHide = h->add<IconText>("Hide", &kHideIcon, [this] { hide(); });
  fHide->tip = "Hide the window. Your keys keep playing; the window button beside the keyboard button brings it back";
  for (Button* b : {fScaleMore, fChordMore, fDown, fUp, fRows}) b->padding(0, 6);
  for (Button* b : {fScale, fScaleMore, fChord, fChordMore, fDown, fUp, fMode[0], fMode[1], fMode[2], fMode[3], fRows, fCompact, fHide}) {
    YGNodeStyleSetMinHeight(b->node(), kBtnH);
    b->height(kBtnH);
  }
  static_cast<IconText*>(fHide)->bare(true);
  fBody = add<Body>(this);
  fEdge = add<Corner>(this);
  setShow(0);
  setHidden(true);
}

std::string KeyPiano::noteLabel(int p) const { return pr::noteName(std::clamp(p, 0, 127)); }

std::vector<std::string> KeyPiano::targets() const {
  std::vector<std::string> r;
  song::Song* S = fA->song();
  if (!S) return r;
  auto inst = [](const song::Track& t) { return !t.bus && !t.group && t.kind != "audio"; };
  for (auto& t : S->tracks) if (fA->armed(t.id) && inst(t)) r.push_back(t.id);
  if (r.empty() && fA->selTrack >= 0 && fA->selTrack < (int)S->tracks.size() && inst(S->tracks[fA->selTrack])) r.push_back(S->tracks[fA->selTrack].id);
  return r;
}

void KeyPiano::press(int id, int pitch, float vel, bool chord) {
  release(id);
  Held h{id, {}, chord && keys() != 2 ? kp::chordNotes(cfg, std::clamp(pitch, 0, 127)) : std::vector<int>{std::clamp(pitch, 0, 127)}};
  PianoRoll* R = fA->pianoRoll();
  for (const std::string& t : targets())
    for (int p : R && R->isOpen() && R->trackId == t && keys() != 2 ? R->shaped(h.pitches) : h.pitches) {
      fA->engine().note(t, true, p, vel);
      midiwin::hub().noteOn(t, p, vel);
      if (R && R->isOpen() && R->trackId == t) R->notePlayed(p, vel, true);
      h.notes.push_back({t, p});
    }
  if (h.notes.empty() && window()) window()->notify("Select an instrument track to play it with the keyboard.", 0);
  fHeld.push_back(std::move(h));
  fBody->invalidate();
}

void KeyPiano::release(int id) {
  for (size_t i = 0; i < fHeld.size(); ++i) {
    if (fHeld[i].id != id) continue;
    const Held h = std::move(fHeld[i]);
    fHeld.erase(fHeld.begin() + i);
    PianoRoll* R = fA->pianoRoll();
    for (auto& [t, p] : h.notes) {
      bool still = false;  // another key still holds the same note
      for (auto& o : fHeld) for (auto& n : o.notes) still |= n.first == t && n.second == p;
      if (still) continue;
      fA->engine().note(t, false, p, 0);
      midiwin::hub().noteOff(t, p);
      if (R && R->isOpen() && R->trackId == t) R->notePlayed(p, 0, false);
    }
    fBody->invalidate();
    return;
  }
}

void KeyPiano::releaseAll() { while (!fHeld.empty()) release(fHeld.back().id); }

std::vector<int> KeyPiano::lit() const {
  std::vector<int> r;
  for (auto& h : fHeld) r.insert(r.end(), h.pitches.begin(), h.pitches.end());
  return r;
}

int KeyPiano::snapIn(int off) const {
  if (!(act() && cfg.inKey)) return off;
  for (int q = off; q > off - 12; --q) if (kp::inScale(cfg, pitchOf(q))) return q;
  return off;
}

static bool keeps(const std::string& list, const KeyEvent& e, int pos) {
  char k = keyChar(e.key);
  if (!k) k = kp::posName(pos)[0];
  for (char c : list) {
    c = c >= 'a' && c <= 'z' ? char(c - 32) : c == '=' ? '+' : c;
    if (c == (k == '=' ? '+' : k >= 'a' && k <= 'z' ? char(k - 32) : k)) return true;
  }
  return false;
}

bool KeyPiano::owns(const KeyEvent& e) const {
  if (!e.down || !active() || !fA->song() || (e.mods & (kPrimary | kAlt | kCtrl | kCmd))) return false;
  const int pos = kp::placeOf(e);
  return pos && !(shiftKeys && (e.mods & kShift)) && !keeps(keepKeys, e, pos);
}

bool KeyPiano::shiftRuns(const KeyEvent& e) const {
  return shiftKeys && e.down && active() && fA->song() && (e.mods & (kShift | kPrimary | kAlt | kCtrl | kCmd)) == kShift && kp::placeOf(e);
}

bool KeyPiano::keyEvent(const KeyEvent& e) {
  const int pos = kp::placeOf(e);
  if (!e.down) {
    for (auto& h : fHeld) if (pos && h.id == pos) { release(pos); return true; }
    return false;
  }
  if (e.mods & (kPrimary | kCtrl | kCmd)) releaseAll();  // the Mac does not tell when a letter goes up while Cmd is down
  if (!fA->song() || (e.mods & (kPrimary | kAlt | kCtrl | kCmd))) return false;
  if (!active()) return false;
  if (e.key == Key::Up || e.key == Key::Down) {
    if (window() && window()->topLayer()) return false;  // an open menu or window uses the arrows itself
    octave = std::clamp(octave + (e.key == Key::Up ? 1 : -1), 0, 7);
    changed();
    return true;
  }
  if (!owns(e)) return false;
  auto silent = [&] {
    if (!e.repeat && !fTold && onSilent) fTold = onSilent(e);
    return true;
  };
  if (e.key >= Key::A && e.key <= Key::Z) {  // the letter this layout has there (AZERTY, QWERTZ)
    const std::string l(1, char('A' + int(e.key) - int(Key::A)));
    if (fNames[pos] != l) { fNames[pos] = l; fBody->invalidate(); }
  }
  if (keys() == 2) {
    const int pad = kp::padOfPos(pos);
    if (pad < 0) return silent();
    if (!e.repeat) press(pos, 36 + pad, 0.9f, false);
    return true;
  }
  const int off = kp::keyMap(cfg, keys() == 0)[pos];
  if (off == kp::kNone) return silent();
  if (!e.repeat) press(pos, pitchOf(off), 0.85f);
  return true;
}

void KeyPiano::flow(const std::function<void()>& change) {
  Window* w = window();
  const bool was = !hidden();
  if (!fHeld.empty()) releaseAll();
  sk_sp<SkPicture> pic = w && was ? w->picture(this) : nullptr;
  const SkRect r = winRect();
  change();
  changed();
  if (onState) onState();
  if (!w || was == !hidden()) return;
  if (!was) {  // opened by hand: the row shows itself first, and goes when the pointer does not come
    fWant = 1;
    setShow(1);
    fAwayAt = now() + kFirst;
    wakeAt(fAwayAt);
  }
  const SkRect to = buttonRect ? buttonRect() : SkRect::MakeEmpty();
  if (Tween::instant || to.isEmpty()) { if (fGenie) fGenie->stop(); return; }
  if (!fGenie) fGenie = parent()->add<Genie>();
  if (was) fGenie->start(this, pic, r, to, true);
  else { pic = w->picture(this); fGenie->start(this, pic, winRect(), to, false); }
}

void KeyPiano::toggleWindow() {
  const bool starts = !visible() && !active();
  flow([this, starts] {
    shown = !visible();
    if (!shown) fCapsWin = false;
    if (starts) play = true;  // no window without the keys playing
  });
  if (starts) sayOn();
}

void KeyPiano::hide() {
  if (!visible()) return;
  toggleWindow();
  if (active() && window()) window()->notify("Your keys still play. The window button in the transport bar shows the window again.", 0);
}

void KeyPiano::togglePlay() { setPlay(!active()); }

void KeyPiano::setPlay(bool v) {
  // the one place where playing goes off (the button, the key, the menu, the switch in the window): the window goes with it
  flow([this, v] {
    play = v;
    fTold = false;
    if (!v) fCapsPlay = fCapsWin = shown = false;
  });
  fBody->invalidate();
  if (!window()) return;
  if (!v) { window()->notify("Keyboard piano off: your keys are shortcuts again.", 0); return; }
  sayOn();
}

void KeyPiano::sayOn() {
  if (!window()) return;
  song::Song* S = fA->song();
  const std::vector<std::string> t = targets();
  std::string name;
  if (S && !t.empty()) for (auto& k : S->tracks) if (k.id == t[0]) name = k.name;
  std::string k = window()->keyOf ? window()->keyOf("keyboard.play") : "";
  if (k.size() == 1) k = "Shift + " + k;  // the letter alone is a note now (AppCore::key)
  window()->notify(name.empty() ? "Keyboard piano on: select an instrument track to play it." : "Keyboard piano on: playing " + name + "." + (k.empty() ? "" : " " + k + " turns it off."), 0);
}

void KeyPiano::setAway(bool v) {
  if (v == fAway) return;
  releaseAll();
  if (fGenie) fGenie->stop();
  fAway = v;
  refresh();
  if (onState) onState();
}

void KeyPiano::capsLock(bool lit) {
  if (lit == fCaps) return;
  fCaps = fCapsPlay = fCapsWin = lit;
  if (!play) shown = false;  // brought back by hand while Caps Lock held the keys: it goes with them
  if (!active()) releaseAll();
  refresh();  // not saved: the key itself holds this state
  if (onState) onState();
}

void KeyPiano::setHub(ctl::Hub* hub) {
  if (fPads) { removeChild(fPads); fPads = nullptr; }
  if (fHub) fHub->appPaint.erase(this);
  fHub = hub;
  if (!hub) return;
  fPads = add<MiniPush>(fA, *hub);
  fPads->setOut(eased(), kRestAlpha + (1 - kRestAlpha) * eased());
  fPads->onPanel = [this] { fA->hCommand("view.push"); };
  hub->appPaint[this] = [this] { padsChanged(false); };
  padsChanged(true);
}

void KeyPiano::padsChanged(bool start) {
  const std::string name = MiniPush::shortName(*fHub);
  if (name == fPadsName && !start) return;
  const bool came = fPadsName.empty() && !name.empty();
  fPadsName = name;
  if (came && !start) fPadsPick = true;  // just plugged in: it comes up by itself
  releaseAll();
  mode = !name.empty() && (mode == 3 || (came && fPadsPick)) ? 3 : keys();
  refresh();
}

void KeyPiano::changed() {
  if (!fHeld.empty()) releaseAll();
  refresh();
  save();
}

SkSize KeyPiano::bodySize() const {
  const float u = curUnit();
  if (mode == 1) return {u, u / 3.3f};
  if (mode == 2) return {u, u};
  if (mode == 3) return {u, (u - 26) * 0.73f + (compact ? 0 : 32)};  // the pads keep the shape they have on a Push
  const float kh = u * (compact ? (rows > 1 ? 1.45f : 1.7f) : (rows > 1 ? 2.6f : 4.f));
  if (rows == 1) return {19 * u, kh};
  return {(rows == 2 ? 12 : 10) * u, rows * kh + (rows - 1) * 6};
}

void KeyPiano::setUnit(float u) {
  const int i = sizeAt();
  unit[i] = std::clamp(u, mode == 0 && rows >= 2 && !compact ? (rows > 2 ? 34.f : 28.f) : kMin[i], kMax[i]);
  refresh();
}

void KeyPiano::moveTo(float x, float y, bool snap) {
  if (!window()) return;
  const SkSize v = window()->size();
  const float w = frame().width(), h = frame().height(), G = 14;
  float L = std::clamp(x, 0.f, std::max(0.f, v.width() - w)), T = std::clamp(y, 0.f, std::max(0.f, v.height() - h));
  if (snap) {
    if (L < G) L = 0; else if (std::fabs(L + w - v.width()) < G) L = v.width() - w;
    if (T < G) T = 0; else if (std::fabs(T + h - v.height()) < G) T = v.height() - h;
  }
  px = L; py = T;
  YGNodeStyleSetPosition(node(), YGEdgeLeft, px);
  YGNodeStyleSetPosition(node(), YGEdgeTop, py);
  relayout();
}

void KeyPiano::refresh() {
  if (window()) fSizedFor = window()->size();
  setHidden(!visible());
  if (!visible() || !window()) return;
  window()->watchPointer(this);
  fPower->setOn(active(), false);
  const char* sn = kp::scales()[cfg.scale].name;
  fScale->setText(cfg.lock ? std::string(kNN[cfg.root]) + " " + sn + (cfg.inKey ? "" : " · chromatic") : "Scale");
  fScale->setOn(cfg.lock);
  fChord->setText(cfg.chord >= 0 ? kp::chords()[cfg.chord].name : "Chord");
  fChord->setOn(cfg.chord >= 0);
  song::Song* S = fA->song();
  std::string name = "select an instrument track";
  const std::vector<std::string> t = targets();
  if (S && !t.empty()) for (auto& k : S->tracks) if (k.id == t[0]) name = k.name;
  fInfo->setText(!active() ? "off: your keys are shortcuts" : name + " · " + noteLabel(octave * 12) + " to " + noteLabel(octave * 12 + 31) + (fCapsPlay ? " · Caps Lock" : ""));
  fOct->setText(noteLabel(octave * 12));
  if (mode < 3) fKeysAs = mode;
  for (int i = 0; i < 4; ++i) fMode[i]->setOn(mode == i);
  if (!fPadsName.empty()) static_cast<IconText*>(fMode[3])->name(fPadsName);
  // the size: the keys give it, a wide head may ask for more; never more than the window has. The head always has its room
  // above the keys, also while it is away: so the keys stand still when it comes
  const SkSize v = window()->size();
  const float pad = compact ? 5 : 10, headH = kHeadH;
  SkSize b = bodySize();
  const float k = std::min({1.f, (v.width() - 12 - 2 * pad) / b.width(), (v.height() - 12 - pad - headH) / b.height()});
  b = {b.width() * k, b.height() * k};
  const bool scaleBtns = mode < 2;
  for (View* w : {(View*)fScale, (View*)fScaleMore, (View*)fChord, (View*)fChordMore}) w->setHidden(!scaleBtns);
  fMode[3]->setHidden(fPadsName.empty());
  for (View* w : {(View*)fDown, (View*)fOct, (View*)fUp}) w->setHidden(mode >= 2);  // the pads have no octave
  static_cast<IconText*>(fCompact)->name(compact ? "Full size" : "Compact");
  // small keys: the words of the buttons go, their icons stay
  auto textW = [](Button* t) { return t->label()->measure(1e4f, false, 0, false).width(); };
  const float names = mode >= 2 ? 0 : textW(fScale) + textW(fChord), push = fPadsName.empty() ? 0 : 33;
  // the arrows come from another font on every system: how much wider they are than 7, 11 and 11 points
  const float arrows = std::max(0.f, textW(fRows) - 7) + (mode >= 2 ? 0 : textW(fScaleMore) + textW(fChordMore) - 14 + textW(fDown) + textW(fUp) - 22);
  const float words = (mode >= 2 ? 380 : 580) + textW(fCompact) + arrows + names + (push > 0 ? push + 34 + textW(fMode[3]) : 0), icons = (mode >= 2 ? 287 : 431) + arrows + names + (push > 0 ? push + 10 : 0);
  fIconsOnly = b.width() + 2 * pad < words;
  for (Button* w : fMode) static_cast<IconText*>(w)->bare(fIconsOnly);
  fCompact->tip = compact ? "Full size: back to the big keyboard" : "Compact: smaller keys, without the names of the notes";
  static_cast<IconText*>(fCompact)->bare(fIconsOnly);
  const float need = fIconsOnly ? icons : words;
  const float W = std::max(b.width() + 2 * pad, std::min(need, v.width() - 12));
  fInfo->setHidden(W < need + 120);
  absAt(this, std::max(0.f, px), std::max(0.f, py), W, b.height() + pad + headH);
  absAt(fHead, 10, kHeadTop, W - 20, kBtnH);
  absAt(fBody, (W - b.width()) / 2, headH, b.width(), b.height());
  fRest = SkRect::MakeXYWH((W - b.width()) / 2, headH, b.width(), b.height());
  if (!compact) fRest.outset(kRestPad, kRestPad);
  fBody->setHidden(mode == 3);
  if (fPads) {
    absAt(fPads, (W - b.width()) / 2, headH, b.width(), b.height());
    fPads->setHidden(mode != 3);
    fPads->setLook(compact);
  }
  absAt(fEdge, W - 16, b.height() + pad + headH - 16, 16, 16);
  if (px < 0) { px = (v.width() - W) / 2; py = std::max(0.f, v.height() - (b.height() + pad + headH) - 170); }
  px = std::clamp(px, 0.f, std::max(0.f, v.width() - W));
  py = std::clamp(py, 0.f, std::max(0.f, v.height() - (b.height() + pad + headH)));
  YGNodeStyleSetPosition(node(), YGEdgeLeft, px);
  YGNodeStyleSetPosition(node(), YGEdgeTop, py);
  relayout();
  invalidate();
}

SkRect KeyPiano::panel() const {
  const SkRect b = bounds();
  const float e = eased();
  auto mid = [e](float rest, float out) { return rest + (out - rest) * e; };
  return SkRect::MakeLTRB(mid(fRest.left(), b.left()), mid(fRest.top(), b.top()), mid(fRest.right(), b.right()), mid(fRest.bottom(), b.bottom()));
}

void KeyPiano::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = panel();
  const float e = eased();
  const float q = winCorner(10);
  const SkColor edge = winEdge(x.th.line);
  if (!glassBody) c->drawRoundRect(b, q, q, fillP(withAlpha(x.th.panel, 0.32f + 0.68f * e)));
  if (e > 0) c->drawRoundRect(b.makeInset(0.5f, 0.5f), q, q, lineP(e < 1 ? withAlpha(edge, e * SkColorGetA(edge) / 255.f) : edge));
}

// where the row is away there is nothing: a press there belongs to what is behind it
bool KeyPiano::hitSelf(SkPoint p) const { return panel().contains(p.x(), p.y()); }

void KeyPiano::covers(std::vector<SkRRect>& out) const {
  const SkRect w = winRect(), p = panel();
  const float k = winScale(), q = winCorner(10) * k;
  out.push_back(SkRRect::MakeRectXY(SkRect::MakeXYWH(w.left() + p.left() * k, w.top() + p.top() * k, p.width() * k, p.height() * k), q, q));
}

// ---- the row comes out when the pointer is near, and goes a moment after it has left (as the window pill, core/ui/win_tab.h)
bool KeyPiano::nearIt(SkPoint p) const {
  const SkRect w = winRect();
  const float k = winScale();
  // away: around the keys. Coming or out: around all of it, so the way up to the buttons never leaves it
  SkRect r = fWant > 0 ? bounds() : fRest;
  r = SkRect::MakeXYWH(w.left() + r.left() * k, w.top() + r.top() * k, r.width() * k, r.height() * k).makeOutset(kNear, kNear);
  if (!r.contains(p.x(), p.y())) return false;
  const View* at = window()->viewAt(p);  // a menu, a dialog or another window lies over it here: the pointer is on that
  while (at && at->parent()) at = at->parent();
  return !at || at == window()->root();
}

bool KeyPiano::inUse() const {
  const View* v = window()->captured();
  while (v && v != this) v = v->parent();
  return v != nullptr;
}

void KeyPiano::pointerAt(SkPoint p) {
  if (hidden() || (fGenie && fGenie->running())) return;
  const bool other = window()->captured() && !inUse();  // something else is being dragged past it
  if (inUse() || (nearIt(p) && !(other && fWant <= 0))) { fAwayAt = -1; open(true); return; }
  if (fWant > 0 && fAwayAt < 0) { fAwayAt = now() + kStay; wakeAt(fAwayAt); }
}

void KeyPiano::wake(double t) {
  if (fAwayAt < 0 || t < fAwayAt - .01 || !window()) return;
  if (nearIt(window()->pointerPos())) { fAwayAt = -1; return; }
  if (inUse() || window()->menuOpen(this)) { fAwayAt = t + kStay; wakeAt(fAwayAt); return; }
  fAwayAt = -1;
  open(false);
}

void KeyPiano::open(bool out) {
  if (fWant == (out ? 1 : 0)) return;
  fWant = out ? 1 : 0;
  if (Tween::instant) { setShow(fWant); return; }
  fLast = now();
  animate();  // only while it slides (docs/perf/cpu-rules.md)
}

bool KeyPiano::tick(double t) {
  const float step = float(std::clamp(t - fLast, 0., .05) / kSlide);
  fLast = t;
  setShow(fWant > fShow ? std::min(fWant, fShow + step) : std::max(fWant, fShow - step));
  return fShow != fWant;
}

void KeyPiano::setShow(float s) {
  fShow = s;
  const float e = eased();
  fHead->setHidden(s <= 0);
  fEdge->setHidden(s <= 0);
  fHead->clips = s < 1;  // on its way it comes up from behind the keys
  fHead->alpha = fEdge->alpha = e;
  fHead->scrollOff = {0, (1 - e) * kHeadH};
  if (fPads) fPads->setOut(e, kRestAlpha + (1 - kRestAlpha) * e);
  invalidate();
}

void KeyPiano::stilled() {  // hidden: it comes back with the row away
  fWant = 0;
  fAwayAt = -1;
  setShow(0);
}

std::vector<MenuItem> KeyPiano::scaleMenu() {
  std::vector<MenuItem> m;
  m.push_back(tickd("Scale lock", cfg.lock, [this] { cfg.lock = !cfg.lock; changed(); }));
  m.push_back(tickd("In key: every key plays a note of the scale", cfg.inKey, [this] { cfg.inKey = true; cfg.lock = true; changed(); }));
  m.push_back(tickd("Chromatic: keys stay, notes outside are dimmed", !cfg.inKey, [this] { cfg.inKey = false; cfg.lock = true; changed(); }));
  m.push_back(tickd("Fixed: the lowest key stays on C", cfg.fixed, [this] { cfg.fixed = !cfg.fixed; changed(); }));
  m.push_back(sep());
  MenuItem r = item("Root", nullptr), s = item("Scale", nullptr), k = item(mode == 0 ? "Key rows in Piano" : "Key rows in QWERTY", nullptr);
  static const int fifths[] = {0, 7, 2, 9, 4, 11, 5, 10, 3, 8, 1, 6};
  for (int n : fifths) r.kids.push_back(tickd(kNN[n], cfg.root == n, [this, n] { cfg.root = n; cfg.lock = true; changed(); }));
  for (int i = 0; i < (int)kp::scales().size(); ++i) s.kids.push_back(tickd(kp::scales()[i].name, cfg.scale == i, [this, i] { cfg.scale = i; cfg.lock = true; changed(); }));
  static const char* lay[] = {"Piano style", "4ths", "3rds", "Octaves"};
  for (int i = 0; i < 4; ++i) k.kids.push_back(tickd(lay[i], (mode == 0 ? cfg.layPiano : cfg.layQwerty) == i, [this, i] { (mode == 0 ? cfg.layPiano : cfg.layQwerty) = i; cfg.lock = true; changed(); }));
  m.push_back(r); m.push_back(s); m.push_back(k);
  return m;
}

std::vector<MenuItem> KeyPiano::chordMenu() {
  std::vector<MenuItem> m;
  m.push_back(tickd("Chords", cfg.chord >= 0, [this] { cfg.chord = cfg.chord < 0 ? cfg.chordLast : -1; changed(); }));
  m.push_back(sep());
  for (int i = 0; i < (int)kp::chords().size(); ++i) m.push_back(tickd(kp::chords()[i].name, cfg.chord == i, [this, i] { cfg.chord = cfg.chord == i ? -1 : i; cfg.chordLast = i; changed(); }));
  m.push_back(sep());
  MenuItem v = item("Voicing", nullptr), n = item("Inversion", nullptr);
  static const char *vo[] = {"Close", "Drop 2", "Open", "+ Bass"}, *in[] = {"Root", "1st", "2nd", "3rd"};
  auto wake = [this] { if (cfg.chord < 0) cfg.chord = cfg.chordLast; changed(); };
  for (int i = 0; i < 4; ++i) {
    v.kids.push_back(tickd(vo[i], cfg.voicing == i, [this, i, wake] { cfg.voicing = i; wake(); }));
    n.kids.push_back(tickd(in[i], cfg.inversion == i, [this, i, wake] { cfg.inversion = i; wake(); }));
  }
  m.push_back(v); m.push_back(n);
  return m;
}

std::string KeyPiano::settings() const {
  frame::Json j = frame::Json::object();
  j.set("play", play); j.set("window", shown);
  j.set("mode", keys()); j.set("pads", fPadsPick); j.set("rows", rows); j.set("octave", octave); j.set("compact", compact);
  j.set("x", px); j.set("y", py);
  for (int i = 0; i < 8; ++i) j.set("unit" + std::to_string(i), unit[i]);
  j.set("lock", cfg.lock); j.set("inKey", cfg.inKey); j.set("fixed", cfg.fixed); j.set("root", cfg.root); j.set("scale", std::string(kp::scales()[cfg.scale].id));
  j.set("layPiano", cfg.layPiano); j.set("layQwerty", cfg.layQwerty); j.set("chord", cfg.chord); j.set("chordLast", cfg.chordLast);
  j.set("voicing", cfg.voicing); j.set("inversion", cfg.inversion);
  return j.dump();
}

void KeyPiano::apply(const std::string& text) {
  bool ok = false;
  const frame::Json j = text.empty() ? frame::Json() : frame::Json::parse(text, &ok);
  if (ok && j.type == frame::Json::Obj) {
    auto b = [&](const char* k, bool d) { const frame::Json* v = j.find(k); return v && v->type == frame::Json::Bool ? v->b : d; };
    auto n = [&](const char* k, int d, int lo, int hi) { return std::clamp((int)j.getNum(k, d), lo, hi); };
    if (j.find("window")) { play = b("play", play); shown = b("window", shown); }
    else { play = b("on", false) && b("power", true); shown = b("on", false) && b("shown", true); }  // before 1.837: one button for both
    if (!play) shown = false;  // 1.837 to 1.861 had a window that did not play
    compact = b("compact", compact); fPadsPick = b("pads", fPadsPick);
    mode = n("mode", mode, 0, 2); rows = n("rows", rows, 1, 5); octave = n("octave", octave, 0, 7);
    px = (float)j.getNum("x", px); py = (float)j.getNum("y", py);
    for (int i = 0; i < 8; ++i) unit[i] = std::clamp((float)j.getNum("unit" + std::to_string(i), unit[i]), kMin[i], kMax[i]);
    cfg.lock = b("lock", cfg.lock); cfg.inKey = b("inKey", cfg.inKey); cfg.fixed = b("fixed", cfg.fixed); cfg.root = n("root", 0, 0, 11);
    const std::string sc = j.get("scale", "major");
    for (int i = 0; i < (int)kp::scales().size(); ++i) if (sc == kp::scales()[i].id) cfg.scale = i;
    cfg.layPiano = n("layPiano", 0, 0, 3); cfg.layQwerty = n("layQwerty", 1, 0, 3);
    const int last = (int)kp::chords().size() - 1;
    cfg.chord = n("chord", -1, -1, last); cfg.chordLast = n("chordLast", 0, 0, last); cfg.voicing = n("voicing", 0, 0, 3); cfg.inversion = n("inversion", 0, 0, 3);
  }
  refresh();
}

}  // namespace fn::ui
