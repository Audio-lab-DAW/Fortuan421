#include "frame/settings_look.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/utils/SkParsePath.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;
namespace {

SkPaint fillOf(SkColor c) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(c);
  return p;
}

void box(SkCanvas* c, float x, float y, float w, float h, SkColor col, float r = 1.5f) {
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x, y, w, h), r, r), fillOf(col));
}

const SkPath* iconOf(const std::string& tab) {  // 16 x 16
  static const std::map<std::string, SkPath> m = [] {
    std::map<std::string, SkPath> r;
    auto add = [&r](const char* id, const char* d) { r[id] = SkParsePath::FromSVGString(d).value_or(SkPath()); };
    add("general", "M2.5 4.5H9M13 4.5H13.5M2.5 11.5H3M7 11.5H13.5M9 4.5a2 2 0 1 0 4 0a2 2 0 1 0 -4 0M3 11.5a2 2 0 1 0 4 0a2 2 0 1 0 -4 0");
    add("look", "M8 2a6 6 0 1 0 0 12a1.6 1.6 0 0 0 1.2 -2.7a1.5 1.5 0 0 1 1.1 -2.5H12a2 2 0 0 0 2 -2C14 4 11.3 2 8 2M5 7.5h.01M7 4.8h.01M10.3 5.2h.01");
    add("layout", "M2.5 2.5H13.5V13.5H2.5ZM2.5 9.5H13.5M6 2.5V9.5");
    add("keys", "M1.8 4H14.2V12H1.8ZM4 6.4h.01M6.6 6.4h.01M9.2 6.4h.01M11.9 6.4h.01M4 9.6h.01M6.4 9.6H9.8M11.9 9.6h.01");
    add("audio", "M2.5 6V10H5L8.5 13V3L5 6ZM11 5.8a3 3 0 0 1 0 4.4M12.8 4a5.6 5.6 0 0 1 0 8");
    add("plugins", "M5.5 2V5M10.5 2V5M3.5 5H12.5V8a4.5 4 0 0 1 -9 0ZM8 12V14.5");
    add("midi", "M2.5 3H13.5V13H2.5ZM6.2 3V9M9.8 3V9M5.2 3V8.5H7.2V3M8.8 3V8.5H10.8V3");
    add("mixer", "M4 2.5V13.5M8 2.5V13.5M12 2.5V13.5M2.6 9.5H5.4M6.6 5H9.4M10.6 11H13.4");
    add("arrange", "M2.5 3H8V5.6H2.5ZM6 6.8H13.5V9.4H6ZM3.5 10.6H10V13.2H3.5Z");
    add("project", "M2.5 12.5V4H6.5L8 5.8H13.5V12.5Z");
    add("export", "M8 9.5V2.5M5 5.2L8 2.3L11 5.2M3 9V13.5H13V9");
    add("performance", "M2.5 12a6 6 0 1 1 11 0M8 10.5L11 6.2M7 11.2a1 1 0 1 0 2 0a1 1 0 1 0 -2 0");
    add("plugins", "M6 2.5V5.5M10 2.5V5.5M4 5.5H12V8.5a4 4 0 0 1 -8 0ZM8 12.5V14");
    add("chords", "M2.5 4H13.5V12H2.5ZM5.2 4V8.5M8 4V8.5M10.8 4V8.5M4 12V8.5H6.4V12M9.6 12V8.5H12V12");
    add("developer", "M5.5 4.5L2 8L5.5 11.5M10.5 4.5L14 8L10.5 11.5M9 3L7 13");
    return r;
  }();
  auto it = m.find(tab);
  return it == m.end() ? nullptr : &it->second;
}

// ---- a small arrangement in the colours of the chosen theme

class LookPreview : public View {
 public:
  LookPreview() { height(112); clips = true; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const SkRect b = bounds();
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(b, t.radiusL, t.radiusL), true);
    c->drawRect(b, fillOf(t.bg));
    box(c, 0, 0, b.width(), 18, t.chrome, 0);
    box(c, 8, 5, 34, 8, mix(t.btnTop, t.btnBot, 0.6f), 2);
    box(c, 46, 5, 34, 8, t.accentFill, 2);
    box(c, 84, 5, 34, 8, mix(t.btnTop, t.btnBot, 0.6f), 2);
    const float head = std::min(110.f, b.width() * 0.26f), rowH = 24;
    static const SkColor cols[3] = {0xff4f8dff, 0xffff9d3c, 0xff35c48d};
    static const float clipAt[3][4] = {{0.02f, 0.40f, 0.44f, 0.96f}, {0.12f, 0.52f, 0.62f, 0.80f}, {0.02f, 0.25f, 0.30f, 0.74f}};
    const float w = b.width() - head - 8;
    for (int i = 0; i < 3; ++i) {
      const float y = 22 + i * (rowH + 3);
      box(c, 0, y, head, rowH, t.panel, 0);
      box(c, 0, y, 4, rowH, cols[i], 0);
      box(c, 12, y + 6, head * 0.42f, 4, t.ink, 2);
      box(c, 12, y + 14, head * 0.28f, 3, t.mut, 1.5f);
      box(c, head - 26, y + 7, 9, 9, mix(t.btnTop, t.btnBot, 0.6f), 2);
      box(c, head - 14, y + 7, 9, 9, i == 1 ? t.accentFill : mix(t.btnTop, t.btnBot, 0.6f), 2);
      for (int k = 0; k < 4; k += 2) {
        const float l = head + 4 + w * clipAt[i][k], r = head + 4 + w * clipAt[i][k + 1];
        box(c, l, y, r - l, rowH, mix(cols[i], t.bg, 0.55f), 3);
        box(c, l, y, r - l, 6, cols[i], 2);
        for (float q = l + 6; q < r - 8; q += 9) {
          const float hh = 3 + 9 * std::fabs(std::sin(q * 0.31f + i));
          box(c, q, y + 15 - hh / 2, 2, hh, mix(0xffffffff, cols[i], 0.6f), 1);
        }
      }
    }
    c->drawRect(SkRect::MakeXYWH(head + 4 + w * 0.36f, 18, 1.5f, b.height()), fillOf(t.ink));
    c->restore();
  }
  std::string describe() const override { return "Look preview"; }
};

}  // namespace

void drawTabIcon(SkCanvas* c, const std::string& tab, const SkRect& r, SkColor col) {
  const SkPath* p = iconOf(tab);
  if (!p) return;
  SkPaint s = fillOf(col);
  s.setStyle(SkPaint::kStroke_Style);
  s.setStrokeWidth(1.4f);
  s.setStrokeCap(SkPaint::kRound_Cap);
  s.setStrokeJoin(SkPaint::kRound_Join);
  c->save();
  c->translate(r.x(), r.y());
  c->scale(r.width() / 16, r.height() / 16);
  c->drawPath(*p, s);
  c->restore();
}

SkColor tabColor(const std::string& tab, const Theme& t) {
  static const std::map<std::string, SkColor> m = {
      {"general", 0xff8fa3c8}, {"look", 0xffb79bff}, {"layout", 0xff4fd1c5}, {"audio", 0xff5b9dff}, {"midi", 0xff4ecb83},
      {"mixer", 0xfff2b84b}, {"arrange", 0xffff9d5c}, {"project", 0xffe8d25a}, {"export", 0xff5fd0ee},
      {"performance", 0xffff7a9c},
      {"keys", 0xff9fd356},  // colour: the mark of its page, darker on a light page like the others
      {"developer", 0xffa0a6b4}, {"plugins", 0xff7ad6a0}, {"chords", 0xffc98bff},
  };
  auto it = m.find(tab);
  const SkColor c = it == m.end() ? t.lab : it->second;
  return t.light ? mix(c, SK_ColorBLACK, 0.62f) : c;  // on a light page the same hue, darker
}

namespace {
class PageHead : public View {
 public:
  PageHead(std::string tab, const std::string& title, const std::string& about) : fTab(std::move(tab)) {
    row().alignItems(1).gap(8).padding(2, 4);
    YGNodeStyleSetPadding(node(), YGEdgeLeft, 50);
    View* words = add<View>();
    words->grow().shrink(1).gap(1);
    words->add<Label>(title, 4, Label::Ink, 600)->lines(1);
    if (!about.empty()) words->add<Label>(about, 1, Label::Mut)->lines(2);
    YGNodeStyleSetMinHeight(node(), 40);
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkColor col = tabColor(fTab, x.th);
    const SkRect tile = SkRect::MakeXYWH(4, bounds().centerY() - 18, 36, 36);
    c->drawRRect(SkRRect::MakeRectXY(tile, ui::cardCorner(9), ui::cardCorner(9)), fillOf(withAlpha(col, x.th.light ? 0.16f : 0.14f)));
    SkPaint s = fillOf(withAlpha(col, 0.35f));
    s.setStyle(SkPaint::kStroke_Style);
    c->drawRRect(SkRRect::MakeRectXY(tile.makeInset(0.5f, 0.5f), ui::cardCorner(9), ui::cardCorner(9)), s);
    drawTabIcon(c, fTab, tile.makeInset(8, 8), col);
  }
  std::string describe() const override { return "Page title"; }

 private:
  std::string fTab;
};

class SectionHead : public View {
 public:
  SectionHead(std::string tab, const std::string& title) : fTab(std::move(tab)) {
    padding(0, 4);
    YGNodeStyleSetPadding(node(), YGEdgeTop, 8);
    YGNodeStyleSetPadding(node(), YGEdgeLeft, 14);
    add<Label>(title, 2, Label::Ink, 600);
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const float y = bounds().bottom() - 14;
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(4, y, 3, 12), ui::markCorner(1.5f), ui::markCorner(1.5f)), fillOf(tabColor(fTab, x.th)));
  }

 private:
  std::string fTab;
};
}  // namespace

PageTitle::PageTitle() {
  row().alignItems(1);
  YGNodeStyleSetPadding(node(), YGEdgeLeft, 34);
  YGNodeStyleSetMinHeight(node(), 28);
  shrink(0);
  fName = add<Label>("", 4, Label::Ink, 600);
  fName->lines(1);
}
void PageTitle::setTab(const std::string& tab, const std::string& title) {
  fTab = tab;
  if (fName->text() != title) fName->setText(title);
  invalidate();
}
void PageTitle::paint(SkCanvas* c, const Ctx& x) {
  if (fTab.empty()) return;
  const SkColor col = tabColor(fTab, x.th);
  const SkRect tile = SkRect::MakeXYWH(0, bounds().centerY() - 13, 26, 26);
  c->drawRRect(SkRRect::MakeRectXY(tile, ui::cardCorner(7), ui::cardCorner(7)), fillOf(withAlpha(col, x.th.light ? 0.16f : 0.14f)));
  SkPaint s = fillOf(withAlpha(col, 0.35f));
  s.setStyle(SkPaint::kStroke_Style);
  c->drawRRect(SkRRect::MakeRectXY(tile.makeInset(0.5f, 0.5f), ui::cardCorner(7), ui::cardCorner(7)), s);
  drawTabIcon(c, fTab, tile.makeInset(5.5f, 5.5f), col);
}

View* addPageHead(View* page, const std::string& tab, const std::string& title, const std::string& about) {
  return page->add<PageHead>(tab, title, about);
}
void addSectionHead(View* page, const std::string& tab, const std::string& title) { page->add<SectionHead>(tab, title); }

std::string tabAbout(const std::string& tab) {
  static const std::map<std::string, std::string> m = {
      {"general", "The size of everything, what happens when Fortuan starts, help, updates and your settings"},
      {"look", "Colours of the whole app and what is drawn on it"},
      {"layout", "Where the parts of the window sit, which of them show, and the buttons of the bars and tracks"},
      {"keys", "Every command and its keys. Click a line, then press the new keys"},
      {"audio", "Sound card, recording input, setups and listening"},
      {"plugins", "Which plug-ins Fortuan finds, and where it looks"},
      {"midi", "Count-in and metronome, how recording works, capture, controllers"},
      {"mixer", "Click a picture to choose it, a part of the channel to show or hide it. Right-click: back to the default"},
      {"arrange", "Snap, zoom and scroll, the playhead, the mouse tools"},
      {"project", "What a new song starts from, and copies that keep your songs safe"},
      {"export", "The file you get when you export a song"},
      {"performance", "How much drawing and sound may cost"},
      {"developer", "Advanced tools and repair"},
      {"chords", "The chord sets for the Push pads and the keyboard: click one to load it, the star keeps it in Favourites"},
      {"plugins", "Where Fortuan looks for plug-ins, and what it found"},
  };
  auto it = m.find(tab);
  return it == m.end() ? "" : it->second;
}

Card::Card() { gap(0).padding(2, 8); }

void Card::paint(SkCanvas* c, const Ctx& x) {
  const SkRRect r = SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), x.th.radiusL, x.th.radiusL);
  if (!x.th.flat) c->drawRRect(r, fillOf(mix(x.th.ink, x.th.panel2, 0.035f)));  // the flat look: a group is its outline, so its buttons stand on the window's grey
  SkPaint s = fillOf(withAlpha(x.th.ink, 0.11f));  // as the sections of rows beside it
  s.setStyle(SkPaint::kStroke_Style);
  c->drawRRect(r, s);
}

void addPreview(View* page, const std::string& tab, Prefs& p) {
  if (tab == "look") page->add<LookPreview>();
  (void)p;  // Layout's picture sits in the page's first card (settings_visual.cpp)
}

}  // namespace fn::frame
