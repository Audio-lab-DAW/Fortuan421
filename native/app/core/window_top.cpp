// Fortuan Native: the window has no title bar (Ilja, 23 Dec 2026: "integrated, like Ableton and Bitwig"). The window's own
// buttons stand in the song tabs' row: on the Mac the system's real ones at the left (platform/mac), on Windows three drawn
// here at the right, which the platform reports to Windows as its own, so snap layouts and the rest go on working. The
// empty places of that row move the window. In full screen the row has no buttons and the tabs begin at the edge.
#include <algorithm>
#include <cmath>

#include "core/app_core.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "yoga/Yoga.h"

namespace fn {
namespace {
constexpr float kButtonW = 46;  // Windows' own width

SkPaint line(SkColor c, float w) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  p.setColor(c);
  return p;
}

class TopPart : public ui::View {  // over the main view, at one end of the row
 public:
  explicit TopPart(bool right) {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(node(), YGEdgeTop, 0);
    YGNodeStyleSetPosition(node(), right ? YGEdgeRight : YGEdgeLeft, 0);
    outset = 0;
    setHidden(true);
  }
};

// minimize, maximize / restore, close. The platform takes their presses (WindowPart); the light follows it
class WindowButtons : public TopPart {
 public:
  WindowButtons() : TopPart(true) {}
  WindowPart hot = WindowPart::None;
  bool down = false, maximized = false;
  WindowPart at(float x) const {
    const float w = bounds().width() / 3;
    return x < w ? WindowPart::Minimize : x < 2 * w ? WindowPart::Maximize : WindowPart::Close;
  }
  void paint(SkCanvas* c, const ui::Ctx&) override {
    const SkRect b = bounds();
    const float w = b.width() / 3;
    for (int i = 0; i < 3; ++i) {
      const WindowPart part = i == 0 ? WindowPart::Minimize : i == 1 ? WindowPart::Maximize : WindowPart::Close;
      const SkRect r = SkRect::MakeXYWH(b.left() + w * i, b.top(), w, b.height());
      const bool on = hot == part;
      if (on) {
        SkPaint f;
        f.setColor(part == WindowPart::Close ? (down ? 0xffb3271e : 0xffc42b1c) : ui::pageC(SkColorSetARGB(down ? 18 : 30, 255, 255, 255)));
        c->drawRect(r, f);
      }
      const SkPaint p = line(on && part == WindowPart::Close ? SK_ColorWHITE : ui::pageC(0xffdcdee6), 1);
      const float x = std::floor(r.centerX()) + 0.5f, y = std::floor(r.centerY()) + 0.5f;
      if (part == WindowPart::Minimize) {
        c->drawLine(x - 5, y, x + 5, y, p);
      } else if (part == WindowPart::Close) {
        c->drawLine(x - 4.5f, y - 4.5f, x + 4.5f, y + 4.5f, p);
        c->drawLine(x + 4.5f, y - 4.5f, x - 4.5f, y + 4.5f, p);
      } else if (maximized) {
        c->drawRect(SkRect::MakeLTRB(x - 5, y - 3, x + 3, y + 5), p);
        c->drawLine(x - 3, y - 5, x + 5, y - 5, p);
        c->drawLine(x + 5, y - 5, x + 5, y + 3, p);
      } else {
        c->drawRect(SkRect::MakeLTRB(x - 5, y - 5, x + 5, y + 5), p);
      }
    }
  }
  std::string describe() const override { return "Window buttons"; }
};

class MenuButton : public TopPart {  // the menu bar, which has no row of its own any more
 public:
  MenuButton() : TopPart(false) { tip = "Menu: File, Edit, Track and all the others (Alt or F10)"; cursor = Cursor::Point; }
  std::function<void(SkPoint)> open;
  void hoverChanged() override { invalidate(); }
  void paint(SkCanvas* c, const ui::Ctx&) override {
    const SkRect b = bounds();
    if (hovered()) {
      SkPaint f;
      f.setColor(ui::pageC(SkColorSetARGB(30, 255, 255, 255)));
      c->drawRect(b, f);
    }
    const SkPaint p = line(ui::pageC(0xffdcdee6), 1.2f);
    for (float d : {-4.f, 0.f, 4.f}) c->drawLine(b.centerX() - 6, b.centerY() + d, b.centerX() + 6, b.centerY() + d, p);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Up && e.button == 0 && bounds().contains(p.x(), p.y()) && open) open({winRect().left(), winRect().bottom()});
    return e.kind != PointerEvent::Leave;
  }
  std::string describe() const override { return "Menu"; }
};
}  // namespace

void AppCore::wireWindowTop(ui::View* root) {
  auto* m = root->add<MenuButton>();
  m->open = [this](SkPoint p) { fHost.popMenuBar(p.x() * fUi.zoom(), p.y() * fUi.zoom()); };
  fTopMenu = m;
  fTopButtons = root->add<WindowButtons>();
  windowTopChanged();
}

void AppCore::windowTopChanged() {
  fTop = fHost.windowTop();
  placeWindowTop();
}

// The buttons keep the system's size whatever the interface size is; the row is never lower than they need.
void AppCore::placeWindowTop() {
  const float z = fTopZoom = fUi.zoom();
  const bool any = fTop.left > 0 || fTop.right > 0;
  const float h = std::max(27.f, any ? 22 / z : 0);  // in the interface's own points
  fArr->setWindowRoom(fTop.left / z, (fTop.buttons ? kButtonW * 3 : fTop.right) / z, h);
  auto* b = static_cast<WindowButtons*>(fTopButtons);
  b->maximized = fTop.maximized;
  if (!fTop.buttons) b->hot = WindowPart::None;
  b->width(kButtonW * 3 / z);
  b->height(h);
  b->setHidden(!fTop.buttons);
  fTopMenu->width(fTop.left / z);
  fTopMenu->height(h);
  fTopMenu->setHidden(!fTop.menu);
  b->invalidate();
  b->relayout();
  fTopH = h * z;
  fHost.windowTopHeight(fTopH);
}

WindowPart AppCore::windowPart(float x, float y) const {
  if (y < 0 || y >= fTopH || x < 0 || (fTop.left <= 0 && fTop.right <= 0 && !fTop.buttons)) return WindowPart::None;
  const SkPoint p = SkPoint::Make(x / fUi.zoom(), y / fUi.zoom());
  if (hudVisible() && hudBox().contains(x, y)) return WindowPart::None;
  const ui::View* v = fUi.viewAt(p);
  if (!v && fUi.dialogOpen()) v = fUi.rootAt(p);  // beside a dialog the window can still be moved and closed
  if (!v) return WindowPart::None;
  if (v == fTopButtons) return static_cast<const WindowButtons*>(v)->at(v->toLocal(p).x());
  return v->movesWindow ? WindowPart::Drag : WindowPart::None;
}

void AppCore::windowButton(WindowPart hot, bool down) {
  auto* b = static_cast<WindowButtons*>(fTopButtons);
  if (hot == WindowPart::Drag) hot = WindowPart::None;
  if (b->hot == hot && b->down == down) return;
  b->hot = hot;
  b->down = down;
  b->invalidate();
}

}  // namespace fn
