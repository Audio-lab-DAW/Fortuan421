// Fortuan Native: a text field right on the thing that gets a name (a track's header, a loop in the ruler). Enter or a click
// elsewhere keeps what it says, Escape does not.
#pragma once
#include <functional>
#include <string>

#include "core/ui/widgets.h"

namespace fn::ui {

class NameField : public TextField {
 public:
  NameField(const std::string& t, const std::string& what, float w, std::function<void(bool)> end) : TextField(t, what, w), fEnd(std::move(end)) {
    onEnter = [this](const std::string&) { finish(true); };
  }
  bool key(const KeyEvent& e) override {
    if (e.down && e.key == Key::Escape) { finish(false); return true; }
    return TextField::key(e);
  }
  void focusChanged() override {
    TextField::focusChanged();
    if (focused()) fHad = true;
    else if (fHad) finish(true);
  }

 private:
  void finish(bool keep) {
    if (fDone) return;
    fDone = true;
    auto f = fEnd;
    f(keep);
  }
  std::function<void(bool)> fEnd;
  bool fHad = false, fDone = false;
};

}  // namespace fn::ui
