// The frame the note editor's small windows share (Feel, Chance, Slide, and the moves of moves_window.cpp): title, what it
// works on, close, and its sliders with name and number inside.
#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>

#include "core/ui/widgets.h"
#include "core/ui/win_tab.h"
#include "pianoroll/piano_roll.h"

namespace fn::ui {

class NoteWindow : public Box {
 public:
  NoteWindow(PianoRoll* r, PianoRoll::Win kind, const char* title, float w) : Box(Box::Panel, 6, true), fR(r), fKind(kind) {
    width(w).padding(10).gap(8);
    fHead = add<View>();
    fHead->row().alignItems(1).gap(6);
    fCount = fHead->add<Label>("", 1, Label::Mut);
    addWinTab(this, fHead, title, [this] { closeMe(); });
    setGlass("notetools");
  }
  bool key(const KeyEvent& e) override {
    if (e.down && e.key == Key::Escape) { closeMe(); return true; }
    return false;
  }
  void closeMe() {
    PianoRoll* r = fR;
    const PianoRoll::Win k = fKind;
    if (window()) window()->closeLayer(this);
    r->toolWindowClosed(k);
  }

 protected:
  // label, slider, read-out; `set` gets the value on every move, onDone runs `done`
  struct Row { Slider* s; Label* out; double lo, hi, step; std::string unit; };
  Row slider(View* to, const char* name, double lo, double hi, double step, const char* unit, const char* tip, std::function<void(double)> set, std::function<void()> done, float labelW = 90) {
    View* r = to->add<View>();
    r->row().alignItems(1).gap(6);
    (void)labelW;
    // little room: the slider of the universal controls with its name and number inside
    Slider* s = r->add<Slider>(150);
    s->setLook(Slider::Text, name);
    s->grow();
    s->tip = tip;
    Row w{s, nullptr, lo, hi, step, unit};
    s->onChange = [w, set](float f) { const double v = std::round((w.lo + f * (w.hi - w.lo)) / w.step) * w.step; show(w, v, false); set(v); };
    s->onDone = std::move(done);
    return w;
  }
  static void show(const Row& w, double v, bool move = true) {
    if (move) w.s->setValue(float((v - w.lo) / (w.hi - w.lo)));
    w.s->setRead(std::to_string((int)std::lround(v)) + w.unit);
  }
  std::string countText(const char* none) const {
    const int n = fR->selCount();
    return n ? std::to_string(n) + " note" + (n == 1 ? "" : "s") + " selected" : none;
  }
  PianoRoll* fR;
  PianoRoll::Win fKind;
  View* fHead;
  Label* fCount;
};

}  // namespace fn::ui
