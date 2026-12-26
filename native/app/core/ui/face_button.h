// Buttons with a job of their own in the flat design language (docs/native-ui/design-language.md): a tab, one of several
// choices, a setting that is on or off, the main action. Every other theme shows them all as the plain ui::Button; the size
// and the place of the word are the same in both, except for the room of a tick box or an arrow.
//   Key    = the plain button
//   Tab    = no face: its word, and a line in the accent under the one that is open
//   Choice = one block of a ChoiceBox: solid accent when chosen
//   Tick   = a tick box and its word (a setting that is on or off)
//   Drop   = opens a menu: a small arrow at its right end
//   Main   = what the window is for: solid accent
#pragma once
#include <functional>
#include <string>

#include "core/ui/menu_icons.h"
#include "core/ui/widgets.h"

namespace fn::ui {

inline constexpr float kTabLine = 3;  // from a row of tabs down to the line it stands on (its owner draws that line)

class FaceButton : public Button {
 public:
  enum Face { Key, Tab, Choice, Tick, Drop, Main };
  // pic: a small picture in front of the word (menu_icons.h), or alone when there is no word; "" = none. col: its colour, 0 = the word's
  FaceButton(Face f, const std::string& pic, const std::string& text, std::function<void()> click, SkColor col = 0, const std::string& name = "");
  std::string describe() const override { return fSaid.empty() ? Button::describe() : fSaid; }
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOver(SkCanvas* c, const Ctx& x) override;
  void themeChanged() override { Button::themeChanged(); room(); }
  // where there is little room: its picture alone, `w` points wide; describe() and the tip still say its name
  void setBrief(bool on, float w = 26);
  bool brief() const { return fBrief; }
  // with its name in a row where every point counts: less room around it, `w` points wide (0 = its own room again)
  void setTight(float w);
  float tightWidth();  // the least it takes with its name

 protected:
  SkColor ink(const Theme& t) const;  // of the word and a picture without a colour
  virtual void picture(SkCanvas* c, SkPoint centre, SkColor col) { drawGlyph(c, fG, centre, col, 14); }
  bool flatNow() const { return flatLook() && fFace != Key; }

 private:
  void room();
  Face fFace;
  bool fPic, fBare, fBrief = false;
  float fBriefW = 26, fTight = 0;
  Glyph fG;
  SkColor fCol;
  std::string fSaid;
};

// the sunk-in ground a row of Choice buttons stands on (flat look); nothing in the other themes
class ChoiceBox : public View {
 public:
  explicit ChoiceBox(float gap) { row().alignItems(1).gap(gap).shrink(0); }
  void paint(SkCanvas* c, const Ctx& x) override;
};

}  // namespace fn::ui
