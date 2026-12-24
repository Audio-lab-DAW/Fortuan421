// Fortuan Native (task W1-C): a track's name and colour from its header. Alt + double click the name (or the track menu, or the
// command) = a text field right on it: Enter or a click elsewhere keeps the name, Escape leaves the old one.
#include <algorithm>

#include "arrange/arrange.h"
#include "arrange/swatches.h"

namespace fn::ui {

namespace {
class NameField : public TextField {
 public:
  NameField(const std::string& t, float w, std::function<void(bool)> end) : TextField(t, "Track name", w), fEnd(std::move(end)) {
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
}  // namespace

const std::vector<SkColor>& trackColors() {
  static const std::vector<SkColor> c = {0xffff6b6b, 0xffff9a3c, 0xfff5c84c, 0xff3ecf8e, 0xff4cc9f0, 0xff4c8dff,
                                         0xffff7ac8, 0xffffb36b, 0xffffd76b, 0xff9be38a, 0xff7fd0ff, 0xff6fa8ff,
                                         0xffff8fb1, 0xffd6b48c, 0xff9aa3b5, 0xff2dd4bf, 0xffc49bff, 0xffb583ff};
  return c;
}

void ArrangeScreen::renameTrack(int ti) {
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size() || !window()) return;
  endNameEdit();
  if (fSong->tracks[ti].hidden) return;
  // a track scrolled out of sight comes into view first
  const float y = rowTop(ti), h = rowHeight(ti), H = fHeaders->bounds().height();
  if (y < fV.y0 || y + std::min(h, 40.f) > fV.y0 + H) { fV.y0 = std::max(0.f, y - H / 3); viewChanged(); }
  const SkRect w = fHeaders->winRect(), n = fHeaders->nameRect(ti);
  const std::string id = fSong->tracks[ti].id;
  auto field = std::make_unique<NameField>(fSong->tracks[ti].name, std::max(90.f, n.width()), [this, id](bool keep) {
    NameField* f = static_cast<NameField*>(fNameField);
    fNameField = nullptr;
    if (!f) return;
    const std::string v = f->value();
    if (f->window()) f->window()->closeLayer(f);
    if (keep && fSong && fSong->renameTrack(fSong->trackIndex(id), v)) edited(false);
  });
  fNameField = window()->openLayer(std::move(field), {w.left() + n.left() - 4, w.top() + n.top()}, false, false);
  fNameField->focus();
  KeyEvent all;  // the whole name is selected: typing replaces it
  all.down = true;
  all.key = Key::A;
  all.mods = kPrimary;
  fNameField->key(all);
}

void ArrangeScreen::endNameEdit() {
  if (!View::alive(fNameField) || !fNameField->window()) { fNameField = nullptr; return; }  // "Close all floating windows" took it
  fNameField->window()->focus(this);  // the field sees the focus go and keeps the name
}

void ArrangeScreen::trackColor(int ti, SkPoint at, bool members) {
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size() || !window()) return;
  const std::string id = fSong->tracks[ti].id;
  openSwatches(*window(), at, fSong->tracks[ti].color, trackColors(), [this, id, members](SkColor c) {
    if (!fSong || !fSong->setTrackColor(fSong->trackIndex(id), c, members)) return;
    fTimeline->dropPictures();
    edited(false);
  });
}

}  // namespace fn::ui
