// Fortuan Native (task VMN): Settings > Chord sets. Ilja, 14 Dec 2026: the chord sets get a place in Settings, where you see
// them all, load one and pick your favourites. The same sets, pins and groups as the Chord Match window and the Push's
// hold-Note page (ChordMatch); nothing is kept twice.
#include "core/ui/menu_icons.h"
#include "frame/settings.h"
#include "frame/settings_look.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "midiwin/midiwin.h"
#include "yoga/Yoga.h"

namespace fn::midiwin {
using namespace ui;
namespace {

SkPaint fillOf(SkColor c) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(c);
  return p;
}

// one set: its group's colour, its name, the star of Favourites at the right end
class SetTile : public View {
 public:
  SetTile(Hub* h, int set, SkColor col) : fH(h), fSet(set), fCol(col) {
    row().alignItems(1).height(30).width(186).padding(0, 8);
    YGNodeStyleSetPadding(node(), YGEdgeLeft, 16);
    YGNodeStyleSetPadding(node(), YGEdgeRight, 28);
    cursor = Cursor::Point;
    add<Label>(h->cm.set(set).name, 2, Label::Ink)->lines(1).grow().shrink(1);
    tip = "Click: load this set. The star keeps it in Favourites";
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const bool cur = fH->cm.selected() == fSet, pin = fH->cm.pinned(fSet);
    const SkRRect r = SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), ui::ctlCorner(6), ui::ctlCorner(6));
    c->drawRRect(r, fillOf(cur ? withAlpha(fCol, 0.22f) : withAlpha(t.ink, hovered() ? 0.09f : 0.04f)));
    SkPaint s = fillOf(cur ? withAlpha(fCol, 0.8f) : withAlpha(t.ink, 0.08f));
    s.setStyle(SkPaint::kStroke_Style);
    c->drawRRect(r, s);
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(6, 8, 3, bounds().height() - 16), ui::markCorner(1.5f), ui::markCorner(1.5f)), fillOf(fCol));
    const Glyph star = glyphNamed("star");
    const SkPoint at{bounds().right() - 15, bounds().centerY()};
    if (pin && star.path) {
      c->save();
      c->translate(at.x() - 8, at.y() - 8);
      c->drawPath(*star.path, fillOf(t.warn));
      c->restore();
    }
    drawGlyph(c, star, at, pin ? t.warn : withAlpha(t.mut, hovered() ? 0.9f : 0.45f));
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) return true;
    if (e.kind != PointerEvent::Up || e.button != 0) return false;
    Hub* h = fH;
    if (p.x() > bounds().right() - 28) h->cm.setPin(fSet, !h->cm.pinned(fSet));
    else h->cm.load(fSet);
    h->saveCmb();
    h->cmbChanged();  // (the page builds itself anew at the next frame: this tile is gone then)
    h->repaintPush();
    return true;
  }
  std::string describe() const override { return "Chord set " + fH->cm.set(fSet).name; }

 private:
  Hub* fH;
  int fSet;
  SkColor fCol;
};

class SetsPage : public View {
 public:
  explicit SetsPage(Hub* h) : fH(h) {
    gap(6);
    static int next = 1;
    fId = next++;
    h->cmbWatch[fId] = [this] { if (window()) wakeAt(window()->now()); };  // never inside a tile's own click
    build();
  }
  ~SetsPage() override { fH->cmbWatch.erase(fId); }
  void wake(double) override { build(); relayout(); }
  std::string describe() const override { return "Chord sets"; }

 private:
  void build() {
    clearChildren();
    std::string heading;
    for (const PickGroup& g : pickGroups(fH->cm)) {
      if (g.items.empty()) continue;
      if (g.heading != heading) { heading = g.heading; frame::addSectionHead(this, "chords", heading); }
      View* line = add<View>();
      line->row().alignItems(1).gap(8).padding(2, 4);
      line->add<Label>(g.name, 2, Label::Lab, 600)->lines(1);
      line->add<Label>(std::to_string(g.items.size()), 1, Label::Mut)->lines(1);
      View* tiles = add<View>();
      tiles->row().gap(6).padding(0, 4);
      YGNodeStyleSetFlexWrap(tiles->node(), YGWrapWrap);
      for (int i : g.items) tiles->add<SetTile>(fH, i, g.color ? g.color : 0xff8fa3c8);
    }
  }
  Hub* fH;
  int fId = 0;
};

}  // namespace

void addChordSetsPage(Hub* h) {
  frame::settingsExtra()["chords"] = [h](View* page) { page->add<SetsPage>(h); };
}

}  // namespace fn::midiwin
