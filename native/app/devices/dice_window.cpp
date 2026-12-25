// Fortuan Native: the small window of an instrument's dice (see dice_window.h).
#include "devices/dice_window.h"

#include <cmath>
#include <map>

#include "core/ui/flat.h"
#include "core/ui/win_tab.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"

namespace fn::dev {
using namespace fn::ui;

namespace {
// kept while the app runs: how far, and what is locked in each kind of instrument
float& howFar() { static float f = 0.35f; return f; }
std::map<std::string, std::set<std::string>>& allLocks() { static std::map<std::string, std::set<std::string>> m; return m; }
const char* farSays(float f) { return f < 0.25f ? "A close cousin" : f < 0.55f ? "A relative" : f < 0.85f ? "Hardly the same family" : "A stranger"; }
}  // namespace

std::set<std::string>& DiceWindow::locks() { return allLocks()[fD ? fD->type : std::string()]; }

DiceWindow::DiceWindow() {
  outset = 10;
  width(320).padding(10).gap(8);
  addFloatPill(this, "Dice", [this] { if (onClose) onClose(); }, [this] {
    std::vector<ui::MenuItem> m = {{"Lock all groups", [this] { for (auto& g : fGroups) locks().insert(g.first); sync(); }}, {"Unlock all groups", [this] { locks().clear(); sync(); }}};
    for (ui::MenuItem& i : m) i.disabled = fGroups.empty();
    return m;
  });
  fName = add<Label>("", 2, Label::Ink, 700);
  fName->oneLine();
  fFar = add<Slider>(150);
  fFar->setLook(Slider::Text, "How far");
  fFar->tip = "How far a roll goes: on the left a few dials move a little and the sound stays a cousin, on the right it becomes a stranger";
  fFar->onChange = [this](float v) { howFar() = v; sync(); };
  fSays = add<Label>("", 1, Label::Mut);
  fLocks = add<View>();
  fLocks->row().wrap().gap(4);
  fRoll = add<Button>("Roll", [this] { if (onRoll) onRoll(howFar(), locks()); });
  fRoll->height(30);
  fRoll->tip = "Throw the dice. One undo brings the sound back";
  sync();
}

void DiceWindow::setInstrument(const DeviceDef* d) {
  if (d == fD && (d || fName->text() != "")) return;
  fD = d;
  fLocks->clearChildren();
  fGroups.clear();
  if (d)
    for (const DiceGroup& g : diceGroups(*d)) {
      Button* b = fLocks->add<Button>(g.name, [this, n = g.name] { if (!locks().erase(n)) locks().insert(n); sync(); });
      fGroups.push_back({g.name, b});
    }
  fName->setText(!d ? "No instrument here" : d->name);
  sync();
}

void DiceWindow::sync() {
  const float f = howFar();
  fFar->setValue(f);
  fFar->setRead(std::to_string((int)std::lround(f * 100)) + "%");
  size_t held = 0;
  for (auto& [n, b] : fGroups) {
    const bool on = locks().count(n) > 0;
    held += on;
    b->setOn(on);
    b->tip = on ? n + " is locked: a roll leaves it as it is. Click to unlock it" : "Lock " + n + ": a roll leaves it as it is";
  }
  fSays->setText(fGroups.empty() ? (fD ? "This instrument has no dice." : "Pick a track with an instrument.")
                 : held == fGroups.size() ? "Everything is locked."
                 : std::string(farSays(f)) + ". Click a group to lock it:");
  fFar->setEnabled(!fGroups.empty());
  fRoll->setEnabled(held < fGroups.size());
  invalidate();
}

void DiceWindow::paint(SkCanvas* c, const Ctx& x) {
  const float rad = winCorner(12);
  SkPaint p;
  p.setAntiAlias(true);
  if (!x.th.flat) { p.setColor(SkColorSetARGB(80, 0, 0, 0)); c->drawRRect(SkRRect::MakeRectXY(bounds().makeOffset(0, 3).makeOutset(2, 2), 13, 13), p); }
  p.setColor(winBody(x.th.panel));
  c->drawRRect(SkRRect::MakeRectXY(bounds(), rad, rad), p);
}

void DiceWindow::paintOver(SkCanvas* c, const Ctx& x) {
  const float rad = winCorner(12);
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(1);
  p.setColor(x.th.flat ? x.th.tipEdge : withAlpha(x.th.ink, 0.16f));
  c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), rad, rad), p);
}

}  // namespace fn::dev
