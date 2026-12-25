// Fortuan Native: the user's own keyboard as a picture (Ilja, 25 Dec 2026: "the right keyboard that the user has. So if it's a
// QWERTY or an AZERTY, it needs to get the buttons right of every type of keyboard"). The shape (American, European, Japanese)
// and what is printed on each key come from the computer (Host::keyboard()); a choice in the settings goes before it
// ("keys.layout"). The picture knows nothing about shortcuts or tools: whoever shows it says what stands on a key.
#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "core/ui/widgets.h"
#include "frame/store.h"
#include "platform/platform.h"

namespace fn::frame {

// the layouts to choose from, id and name; "" first = what the computer says
const std::vector<std::pair<std::string, std::string>>& keyboardLayouts();
// the keyboard to draw: the setting's, else the computer's, else an American one. Its name says where it comes from
KeyboardInfo keyboardInUse(Host& host, const Prefs& p);
// the key at a place (KeyboardInfo::label) as KeyEvent::key names it when it is pressed there; Unknown = the app never hears of it
Key keyAtPlace(const KeyboardInfo& k, int place);
// the text on the cap of a key, with this keyboard's letters: "Q", "²", "F5", "←"; "" = it is not on the picture
std::string capText(const KeyboardInfo& k, Key key);
std::string capText(const KeyboardInfo& k, int place);
std::string keyboardName(const KeyboardInfo& k);  // "Logitech MX Mechanical Mini", from what it calls itself; "" = it says nothing of use

}  // namespace fn::frame

namespace fn::ui {

// what stands on a key besides its own letter
struct KeyMark {
  std::string text;                                                     // short, cut where the key ends
  std::function<void(SkCanvas*, const SkRect&, SkColor ink)> icon;      // drawn in this square instead
  SkColor color = 0;                                                    // the key is tinted with it (0 = not)
  std::string tip;                                                      // the whole story, as a tooltip
  bool dim = false;                                                     // it is taken, but by something that is of no interest here
  bool empty() const { return text.empty() && !icon && !color && tip.empty(); }
};

class KeyboardPic : public View {
 public:
  explicit KeyboardPic(KeyboardInfo k);
  // what stands on a key while these modifiers are held or clicked; on a modifier itself (its bit: kShift ...)
  std::function<KeyMark(Key key, uint32_t mods)> mark;
  std::function<KeyMark(uint32_t bit)> modMark;
  std::function<void(Key key, uint32_t mods, SkRect cap)> onKey;       // a click; the key's place in the window (for a menu)
  std::function<void(Key key, uint32_t mods, SkRect cap)> onKeyMenu;   // a right-click
  std::function<void(uint32_t mods)> onMods;                           // a modifier was clicked, or is held over the picture
  uint32_t mods() const { return fClicked | fHeldMods; }
  void setMods(uint32_t clicked);                                      // as if they had been clicked; tells nobody
  bool pressed = false;                                                // a key pressed with the pointer over the picture is a click on that key
  bool target(SkPoint p, Key& key, uint32_t& bit);                     // something is dragged over it: the key or modifier there lights up; false = none
  void setSelected(Key k) { if (k != fSel) { fSel = k; invalidate(); } }
  void setKeyboard(KeyboardInfo k);
  const KeyboardInfo& keyboard() const { return fK; }

  SkRect capOf(Key key) const;        // local points, empty = not there
  SkRect capOfMod(uint32_t bit) const;  // the left one
  static float heightFor(float width);  // it keeps its shape: the height at this width

  std::string describe() const override { return "Keyboard: " + fK.name; }
  SkSize measure(float maxW, bool wExact, float maxH, bool hExact) override;
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void keysChanged(SkPoint p, uint32_t mods) override;
  void hoverChanged() override;
  bool keyIsButton(Key k, uint32_t, SkPoint) const override { return pressed && k != Key::Escape && k != Key::Space && k != Key::Unknown; }
  bool sideButtons() const override { return pressed; }  // what a pressed key arrives as
  bool canFocus() const override { return pressed; }

 private:
  struct Cap {
    SkRect r;            // in key widths
    Key key = Key::Unknown;
    uint32_t mod = 0;    // a modifier
    std::string text;
    bool tall = false;   // the Enter key of a European keyboard
    bool plain = false;  // Caps Lock, fn: nothing can be put on it
  };
  void build();
  int at(SkPoint p) const;
  float unit() const;
  SkRect rectOf(const Cap& c) const;
  void hover(int i);
  void modsMoved(uint32_t was);

  KeyboardInfo fK;
  std::vector<Cap> fCaps;
  uint32_t fClicked = 0, fHeldMods = 0;
  Key fSel = Key::Unknown;
  int fHot = -1;
};

}  // namespace fn::ui
