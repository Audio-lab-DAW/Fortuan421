// Fortuan Native: Settings > Layout. A small picture of the window: drag the tracks, the devices, the transport bar and the
// Map up or down, click or drag the track headers to the other side; six presets under it. It writes layout.order and
// layout.headersRight; AppCore::applyLayout moves the real rows.
#include <algorithm>
#include <cmath>
#include <map>

#include "frame/settings.h"
#include "frame/settings_look.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"

namespace fn::frame {
using namespace ui;

std::vector<std::string> layoutOrder(const std::string& text) {
  std::vector<std::string> r;
  for (size_t a = 0; a <= text.size();) {
    const size_t e = std::min(text.find(',', a), text.size());
    r.push_back(text.substr(a, e - a));
    a = e + 1;
  }
  std::vector<std::string> all = r;
  std::sort(all.begin(), all.end());
  if (all != std::vector<std::string>{"arr", "fx", "map", "tr"}) return {"arr", "fx", "tr", "map"};
  return r;
}

namespace {

struct Preset { const char *name, *order; bool right; };
constexpr Preset kPresets[] = {{"Classic", "arr,fx,tr,map", false},      {"Map on top", "map,arr,fx,tr", false},
                               {"Ableton-style", "tr,map,arr,fx", false}, {"Cubase-style", "tr,arr,fx,map", false},
                               {"Focus", "arr,tr,map,fx", false},         {"Headers right", "arr,fx,tr,map", true}};

SkPaint fillOf(SkColor c) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(c);
  return p;
}
void box(SkCanvas* c, const SkRect& r, SkColor col, float rad = 1.5f) { c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fillOf(col)); }

class LayoutMini : public View {
 public:
  explicit LayoutMini(Prefs& p) : fP(p) {
    height(250);
    clips = true;
    fObs = fP.observe([this](const std::string& id) { if (id.rfind("layout.", 0) == 0) invalidate(); });
  }
  ~LayoutMini() override { fP.unobserve(fObs); }
  std::string describe() const override { return "Miniature layout"; }

  // where a block lies; the Map block stays (dimmed) while the Map is hidden
  SkRect blockRect(const std::string& k) const {
    const SkRect in = bounds().makeInset(6, 6);
    float y = in.top();
    for (auto& o : layoutOrder(fP.text("layout.order"))) {
      const float h = tall(o);
      if (o == k) return SkRect::MakeXYWH(in.left(), y, in.width(), h);
      y += h + 4;
    }
    return SkRect::MakeEmpty();
  }
  SkRect headRect() const {
    const SkRect a = blockRect("arr");
    const float w = a.width() * 0.22f;
    return SkRect::MakeXYWH(fP.flag("layout.headersRight") ? a.right() - w : a.left(), a.top(), w, a.height());
  }

  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) {
      if (e.button != 0) return false;
      fDown = p;
      fMoved = false;
      fHead = headRect().contains(p.x(), p.y());
      fDrag.clear();
      if (!fHead)
        for (const char* k : {"arr", "fx", "tr", "map"})
          if (blockRect(k).contains(p.x(), p.y())) { fDrag = k; fOff = p.y() - blockRect(k).centerY(); fY = p.y(); }
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Move && (fHead || !fDrag.empty())) {
      if (std::hypot(p.x() - fDown.x(), p.y() - fDown.y()) > 3) fMoved = true;
      if (!fMoved) return true;
      if (fHead) fP.set("layout.headersRight", Json(p.x() > blockRect("arr").centerX()));
      else { fY = p.y(); reorder(); }
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Up && (fHead || !fDrag.empty())) {
      if (fHead && !fMoved) fP.set("layout.headersRight", Json(!fP.flag("layout.headersRight")));
      fHead = false;
      fDrag.clear();
      invalidate();
      return true;
    }
    return false;
  }

  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    box(c, bounds(), t.bg, t.radiusL);
    for (auto& k : layoutOrder(fP.text("layout.order"))) if (k != fDrag) block(c, x, k, blockRect(k));
    if (fDrag.empty()) return;
    SkRect r = blockRect(fDrag);
    if (fMoved) r.offsetTo(r.left(), std::clamp(fY - fOff - r.height() / 2, 0.f, bounds().height() - r.height()));
    block(c, x, fDrag, r);
    SkPaint s = fillOf(t.accent);
    s.setStyle(SkPaint::kStroke_Style);
    s.setStrokeWidth(1.5f);
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.75f, 0.75f), 4, 4), s);
  }

 private:
  float tall(const std::string& k) const {
    if (k == "fx") return 58;
    if (k == "tr") return 20;
    if (k == "map") return 30;
    return std::max(60.f, bounds().height() - 12 - 58 - 20 - 30 - 12);
  }
  // the dragged block goes before the first other block whose middle lies under the mouse
  void reorder() {
    std::vector<std::string> now = layoutOrder(fP.text("layout.order")), next;
    bool in = false;
    for (auto& k : now) {
      if (k == fDrag) continue;
      if (!in && fY < blockRect(k).centerY()) { next.push_back(fDrag); in = true; }
      next.push_back(k);
    }
    if (!in) next.push_back(fDrag);
    if (next != now) fP.set("layout.order", Json(next[0] + "," + next[1] + "," + next[2] + "," + next[3]));
  }
  void block(SkCanvas* c, const Ctx& x, const std::string& k, const SkRect& r) const {
    static const SkColor cols[5] = {0xffff6b6b, 0xff4c8dff, 0xffb583ff, 0xfff5c84c, 0xff3ecf8e};
    const Theme& t = x.th;
    const SkColor btn = mix(t.btnTop, t.btnBot, 0.6f);
    const bool off = k == "map" && !fP.flag("layout.map");
    box(c, r, k == "arr" ? t.panel2 : k == "map" ? t.display : t.panel, 4);
    c->save();
    c->clipRect(r);
    float textX = r.right() - 6;
    if (k == "arr") {
      const SkRect h = headRect().makeOffset(r.left() - blockRect("arr").left(), r.top() - blockRect("arr").top());
      const bool right = h.left() > r.centerX();
      const float rowH = (r.height() - 14) / 5, x0 = right ? r.left() + 4 : h.right() + 4, w = r.width() - h.width() - 8;
      static const float at[5][4] = {{0, .4f, .45f, .4f}, {.1f, .3f, .45f, .5f}, {.26f, .4f, 0, 0}, {0, .2f, .63f, .35f}, {.45f, .5f, 0, 0}};
      box(c, h, t.panel, 4);
      for (int i = 0; i < 5; ++i) {
        const float y = r.top() + 11 + i * rowH, hh = rowH - 3;
        box(c, SkRect::MakeXYWH(h.left() + 3, y, 3, hh), cols[i]);
        box(c, SkRect::MakeXYWH(h.left() + 10, y + hh / 2 - 1.5f, h.width() * 0.4f, 3), t.mut);
        box(c, SkRect::MakeXYWH(h.right() - 23, y + hh / 2 - 4, 8, 8), btn, 2);
        box(c, SkRect::MakeXYWH(h.right() - 13, y + hh / 2 - 4, 8, 8), btn, 2);
        for (int q = 0; q < 4; q += 2)
          if (at[i][q + 1] > 0) box(c, SkRect::MakeXYWH(x0 + w * at[i][q], y, w * at[i][q + 1], hh), withAlpha(cols[i], 0.6f), 2);
      }
      if (right) textX = h.left() - 6;
    } else if (k == "fx") {
      for (int i = 0; i < 3; ++i) {
        const SkRect d = SkRect::MakeXYWH(r.left() + 6 + i * r.width() * 0.24f, r.top() + 6, r.width() * 0.22f, r.height() - 12);
        box(c, d, t.panel2, 3);
        for (int q = 0; q < 3; ++q) c->drawCircle(d.left() + d.width() * (0.22f + 0.28f * q), d.centerY(), 6, fillOf(q == 0 ? t.accent : btn));
      }
    } else if (k == "tr") {
      for (int i = 0; i < 4; ++i) c->drawCircle(r.left() + 14 + i * 14, r.centerY(), 4, fillOf(i == 2 ? 0xffe5484d : btn));
      box(c, SkRect::MakeXYWH(r.centerX() - 40, r.top() + 4, 80, r.height() - 8), t.display, 2);
    } else {
      for (int i = 0; i < 4; ++i) box(c, SkRect::MakeXYWH(r.left() + r.width() * (0.04f + 0.06f * i), r.top() + 4 + 5 * i, r.width() * (0.5f - 0.08f * i), 3), withAlpha(cols[i], off ? 0.25f : 0.9f));
      SkPaint s = fillOf(withAlpha(t.ink, off ? 0.2f : 0.7f));
      s.setStyle(SkPaint::kStroke_Style);
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(r.left() + r.width() * 0.1f, r.top() + 2.5f, r.width() * 0.25f, r.height() - 5), 2, 2), s);
    }
    c->restore();
    static const std::map<std::string, const char*> names = {{"arr", "Tracks"}, {"fx", "Devices"}, {"tr", "Transport"}, {"map", "Map"}};
    const std::string name = std::string(names.at(k)) + (off ? " (hidden)" : "");
    SkFont f = x.text.ui();
    f.setSize(10);
    const float w = f.measureText(name.data(), name.size(), SkTextEncoding::kUTF8), y = k == "arr" ? r.bottom() - 12 : r.centerY();
    box(c, SkRect::MakeLTRB(textX - w - 10, y - 7.5f, textX, y + 7.5f), withAlpha(t.bg, 0.8f), 4);
    c->drawSimpleText(name.data(), name.size(), SkTextEncoding::kUTF8, textX - w - 5, y + 3.5f, f, fillOf(t.ink));
  }

  Prefs& fP;
  int fObs = 0;
  std::string fDrag;
  bool fHead = false, fMoved = false;
  SkPoint fDown{0, 0};
  float fOff = 0, fY = 0;
};

class PresetRow : public View {
 public:
  explicit PresetRow(Prefs& p) : fP(p) {
    row().wrap().gap(6);
    for (auto& q : kPresets)
      fB.push_back(add<Button>(q.name, [this, &q] {
        fP.set("layout.order", Json(std::string(q.order)));
        fP.set("layout.headersRight", Json(q.right));
      }));
    fObs = fP.observe([this](const std::string& id) { if (id.rfind("layout.", 0) == 0) sync(); });
    sync();
  }
  ~PresetRow() override { fP.unobserve(fObs); }

 private:
  void sync() {
    for (size_t i = 0; i < fB.size(); ++i) fB[i]->setOn(fP.text("layout.order") == kPresets[i].order && fP.flag("layout.headersRight") == kPresets[i].right);
  }
  Prefs& fP;
  int fObs = 0;
  std::vector<Button*> fB;
};

}  // namespace

void addLayoutPreview(View* page, Prefs& p) {
  page->add<LayoutMini>(p);
  page->add<PresetRow>(p);
}

}  // namespace fn::frame
