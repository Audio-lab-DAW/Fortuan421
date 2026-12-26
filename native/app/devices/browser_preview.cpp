// Fortuan Native: the preview in the Browser (see browser_preview.h).
#include "devices/browser_preview.h"

#include <algorithm>
#include <cmath>

#include "core/ui/face_button.h"
#include "devices/tags.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::dev {
using namespace fn::ui;

PreviewPane::PreviewPane(ItemPics* pics) : fPics(pics) {
  width(kWidth).shrink(0);
  clips = true;
  fHead = add<PartHead>([this] { setFolded(!fShut); });
  fHead->keep = 28;  // the cross
  add<View>()->grow(1);
  View* b = fRow = add<View>();
  b->row().gap(6).justify(2).height(32).padding(0, 8).shrink(0);
  YGNodeStyleSetPadding(b->node(), YGEdgeBottom, 8);
  fHear = b->add<FaceButton>(FaceButton::Key, "speaker", "Listen", [this] { if (onHear) onHear(); });
  fUse = b->add<FaceButton>(FaceButton::Key, "plus", "Add", [this] { if (onUse) onUse(); });
  show({});
}

void PreviewPane::setShape(Shape s) {
  if (s == fShape) return;
  fShape = s;
  size();
  const bool fills = s == Wide || s == Tall;
  grow(fills ? 1 : 0);
  if (!fills) YGNodeStyleSetFlexBasisAuto(node());  // (grow() sets it to nothing: its own size counts)
  shrink(fills ? 1 : 0);
  invalidate();
  relayout();
}

void PreviewPane::size() {
  if (fShape == Beside) width(kWidth); else YGNodeStyleSetWidthAuto(node());
  if (fShape == Under) height(fShut ? PartHead::kH : kUnder); else YGNodeStyleSetHeightAuto(node());
  fHead->setHidden(!headed());
  fHead->set("Preview", -1, !fShut);
  fRow->setHidden(folded());
}
void PreviewPane::setFolded(bool on) {
  if (on == fShut) return;
  fShut = on;
  size();
  invalidate();
  relayout();
}

void PreviewPane::show(PreviewInfo p) {
  fP = std::move(p);
  fUse->setHidden(!fP.has || fP.use.empty());
  if (!fP.use.empty()) fUse->setText(fP.use);
  fHear->setHidden(!fP.has || !fP.hear);
  invalidate();
  relayout();
}

void PreviewPane::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const float top = headed() ? PartHead::kH : 0;
  SkPaint p;
  p.setAntiAlias(true);
  if (!headed()) {
    p.setColor(x.th.flat ? x.th.strip : withAlpha(x.th.ink, 0.045f));
    c->drawRRect(SkRRect::MakeRectXY(b, ctlCorner(6), ctlCorner(6)), p);
  }
  if (fShape == Beside) {  // it stands beside the list: a line between them
    p.setColor(x.th.line);
    c->drawRect(SkRect::MakeXYWH(0, 0, 1, b.height()), p);
  }
  fStar.setEmpty();
  if (folded()) return;
  if (!fP.has) {
    TextStyle st;
    st.size = x.th.fs1;
    st.color = x.th.mut;
    st.align = 1;
    auto t = x.text.layout(empty, st, b.width() - 40);
    t->paint(c, 20, (top + b.bottom()) / 2 - t->getHeight() / 2);
    return;
  }
  const bool wide = fShape == Wide, under = fShape == Under;
  const float foot = b.bottom() - (fUse->hidden() && fHear->hidden() ? 8 : 38);
  constexpr float kShape = 0.577f;  // a device's picture is this high for its width
  float px = 8, w, h, tx, y, tw;
  if (wide) {  // the picture as large as the height gives, the words at its right
    h = std::max(30.f, b.height() - 16);
    w = std::min({h / kShape, b.width() * 0.62f, 440.f});  // (larger, and a device's drawing is only thick lines)
    h = std::min(h, w * kShape);
    px = std::max(8.f, (b.width() - w - 24 - std::min(360.f, b.width() - w - 32)) / 2);  // both together stand in the middle
    tx = px + w + 24;
    tw = std::min(360.f, b.width() - tx - 8);
    y = (b.height() - h) / 2 + 4;
  } else if (under) {  // the picture small, its name beside it, what it does below both
    w = std::min(b.width() * 0.4f, 170.f);
    h = std::round(w * kShape);
    tx = px + w + 10;
    tw = b.width() - tx - 8;
    y = top + 8;
  } else {
    w = b.width() - 16;
    h = std::min(w * kShape, (b.height() - top) * 0.44f);
    tx = 10;
    tw = b.width() - 20;
    y = top + 8 + h + 8;
  }
  fPics->draw(c, x, fP.it, SkRect::MakeXYWH(std::round(px), std::round(wide ? (b.height() - h) / 2 : top + 8), std::round(w), std::round(h)), false);
  if (tw < 40) return;
  auto text = [&](const std::string& s, float size, SkColor col, int weight, int lines, float room, float at) {
    if (s.empty() || y > foot - 8) return 0.f;
    TextStyle st;
    st.size = size;
    st.color = col;
    st.weight = weight;
    st.maxLines = lines;
    auto t = x.text.layout(s, st, room);
    while (lines > 1 && y + t->getHeight() > foot) { st.maxLines = --lines; t = x.text.layout(s, st, room); }
    if (y + t->getHeight() > foot + 2) return 0.f;
    t->paint(c, at, y);
    return (float)t->getHeight();
  };
  const float th = text(fP.it.name, wide ? x.th.fs4 : under ? x.th.fs2 : x.th.fs3, x.th.ink, 600, 2, tw - (fP.marks ? 26 : 0), tx);
  if (fP.marks) {
    fStar = SkRect::MakeXYWH(tx + tw - 22, y - 1, 22, 22);
    drawBrowserStar(c, fStar.center(), 6.5f, fP.it.fav ? kStarCol : x.th.mut, fP.it.fav);
  }
  y += th + 2;
  y += text(fP.kind, x.th.fs1, x.th.lab, 500, 1, tw, tx) + 6;
  if (under) { tx = 10; tw = b.width() - 20; y = std::max(y, top + 8 + h + 6); }
  if (const float a = text(fP.about, x.th.fs1, x.th.ink, 400, 5, tw, tx)) y += a + 8;
  for (auto& [k, v] : fP.facts) {
    if (v.empty()) continue;
    const float a = text(k, x.th.fs1, x.th.mut, 400, 1, 70, tx);
    if (!a) break;
    text(v, x.th.fs1, x.th.ink, 400, 1, tw - 76, tx + 76);
    y += a + 3;
  }
  if (!fP.tags.empty() && y + 14 < foot) {
    y += 5;
    float ax = tx;
    for (auto& [n, col] : fP.tags) {
      if (ax > tx + tw - 30) break;
      drawTagDot(c, {ax + 5, y + 7}, 4.5f, col, true);
      ax += 15 + browseWords(c, x, n, ax + 14, y + 7, tx + tw - ax - 14, x.th.fs1, x.th.lab) + 10;
    }
  }
}

void PreviewPane::paintOver(SkCanvas* c, const Ctx& x) {
  if (const SkRect r = cross(); !r.isEmpty()) drawGlyph(c, glyphNamed("cross"), r.center(), x.th.lab, 11);
  if (headed()) BrowsePart::paintOver(c, x);
}

bool PreviewPane::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.button == 0 && cross().contains(p.x(), p.y())) { onHide(); return true; }
  if (e.kind != PointerEvent::Down || e.button != 0 || !fP.has || !fP.marks || !fStar.contains(p.x(), p.y())) return false;
  if (onStar) onStar();
  return true;
}

std::string PreviewPane::helpAt(SkPoint p, SkRect* area) const {
  if (fP.has && fP.marks && fStar.contains(p.x(), p.y())) { if (area) *area = fStar; return "The star makes it a favourite"; }
  if (cross().contains(p.x(), p.y())) { if (area) *area = cross(); return "Hide the preview. The view button brings it back"; }
  return "What you clicked, large, and what it is";
}

}  // namespace fn::dev
