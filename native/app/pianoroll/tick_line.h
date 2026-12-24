// A setting that is on or off, in the note editor's windows (Ilja's pick SW1, 24 Dec 2026): a tick box with its name. The
// whole line takes the press. A pressed button is for one of several values, or for a key of the bars.
#pragma once
#include <functional>
#include <string>

#include "core/ui/widgets.h"

namespace fn::ui {

class TickLine : public View {
 public:
  explicit TickLine(const std::string& name, std::function<void()> click = {}) : onClick(std::move(click)), fName(name) {
    row().alignItems(1).gap(6).height(22).shrink(0);
    cursor = Cursor::Point;
    fBox = add<Mark>(false);
    fText = add<Label>(name, 2, Label::Lab);
    fText->oneLine();
  }
  bool on() const { return fBox->on(); }
  void setOn(bool on) { fBox->setOn(on); }
  std::function<void()> onClick;  // the owner changes its setting and says setOn
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.button != 0) return false;
    if (e.kind == PointerEvent::Up && bounds().contains(p.x(), p.y()) && enabled() && onClick) onClick();
    return e.kind == PointerEvent::Down || e.kind == PointerEvent::Up;
  }
  bool key(const KeyEvent& e) override {
    if (!e.down || e.key != Key::Enter || !enabled()) return false;
    if (onClick) onClick();
    return true;
  }
  bool canFocus() const override { return true; }
  std::string describe() const override { return fName; }

 private:
  struct Mark : Toggle {  // the line has the pointer and the keyboard
    using Toggle::Toggle;
    bool hitSelf(SkPoint) const override { return false; }
    bool canFocus() const override { return false; }
  };
  std::string fName;
  Mark* fBox;
  Label* fText;
};

}  // namespace fn::ui
