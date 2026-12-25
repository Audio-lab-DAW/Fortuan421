// Fortuan Native: PicTools (pic_tools.h).
#include "devices/pic_tools.h"
#include "core/ui/flat.h"

#include <algorithm>
#include <cmath>
#include <random>

#include "core/ui/materials.h"
#include "core/ui/theme.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"

namespace fn::dev {
using ui::cornered;
using ui::withAlpha;

double toolChance() {
  static std::mt19937 r{std::random_device{}()};
  return (double)r() / 4294967296.;
}

// Flat, thin line signs in a square of 14 points
void drawToolSign(SkCanvas* c, const std::string& id, SkPoint m, SkColor ink) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(ink);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(1.3f);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  const float x = m.x(), y = m.y();
  SkPathBuilder b;
  auto arrow = [&](float x0, float y0, float x1, float y1) {  // a line with its head at the end
    b.moveTo(x0, y0).lineTo(x1, y1);
    const float dx = x1 - x0, dy = y1 - y0, l = std::max(1.f, std::hypot(dx, dy)), ux = dx / l * 3, uy = dy / l * 3;
    b.moveTo(x1 - ux - uy, y1 - uy + ux).lineTo(x1, y1).lineTo(x1 - ux + uy, y1 - uy - ux);
  };
  if (id == "inv") {
    arrow(x - 3.5f, y + 5.5f, x - 3.5f, y - 5.5f);
    arrow(x + 3.5f, y - 5.5f, x + 3.5f, y + 5.5f);
  } else if (id == "rev") {
    arrow(x - 5.5f, y - 3.5f, x + 5.5f, y - 3.5f);
    arrow(x + 5.5f, y + 3.5f, x - 5.5f, y + 3.5f);
  } else if (id == "dbl") {  // one hill, twice
    b.moveTo(x - 7, y + 4.5f).lineTo(x - 3.5f, y - 4.5f).lineTo(x, y + 4.5f).lineTo(x + 3.5f, y - 4.5f).lineTo(x + 7, y + 4.5f);
  } else if (id == "flat") {
    b.moveTo(x - 6.5f, y).lineTo(x + 6.5f, y);
  } else if (id == "shl" || id == "shr") {  // the steps go round: an arrow and the edge they come back over
    const float d = id == "shl" ? -1 : 1;
    arrow(x - 5.5f * d, y, x + 4 * d, y);
    b.moveTo(x + 6.5f * d, y - 4.5f).lineTo(x + 6.5f * d, y + 4.5f);
  } else if (id == "photo") {  // a frame with a hill and the sun
    c->drawRRect(cornered(SkRect::MakeXYWH(x - 7, y - 5.5f, 14, 11), 2), p);
    b.moveTo(x - 5, y + 3.5f).lineTo(x - 1.5f, y - 1).lineTo(x + 1.5f, y + 2).lineTo(x + 3, y + .5f).lineTo(x + 5, y + 3.5f);
    c->drawCircle(x + 3, y - 2.5f, .9f, p);
  } else if (id == "sound") {
    static const float kBars[5] = {2, 5, 3.2f, 6, 2.4f};
    for (int i = 0; i < 5; ++i) { const float k = kBars[i]; b.moveTo(x - 6 + 3 * (float)i, y - k).lineTo(x - 6 + 3 * (float)i, y + k); }
  } else if (id == "clr") {
    b.moveTo(x - 4.5f, y - 4.5f).lineTo(x + 4.5f, y + 4.5f).moveTo(x + 4.5f, y - 4.5f).lineTo(x - 4.5f, y + 4.5f);
  } else if (id == "copy" || id == "paste") {  // two sheets; an arrow onto a sheet
    if (id == "copy") b.addRect(SkRect::MakeXYWH(x - 2, y - 2.5f, 7, 8.5f)).moveTo(x - 4.5f, y + 2.5f).lineTo(x - 5.5f, y + 2.5f).lineTo(x - 5.5f, y - 6).lineTo(x + 1.5f, y - 6).lineTo(x + 1.5f, y - 5);
    else { b.moveTo(x - 2.5f, y - 2).lineTo(x - 5, y - 2).lineTo(x - 5, y + 6).lineTo(x + 5, y + 6).lineTo(x + 5, y - 2).lineTo(x + 2.5f, y - 2); arrow(x, y - 6.5f, x, y + 2.5f); }
  } else {  // a die
    c->drawRRect(cornered(SkRect::MakeXYWH(x - 6, y - 6, 12, 12), 2.5f), p);
    p.setStyle(SkPaint::kFill_Style);
    for (float d : {-3.f, 0.f, 3.f}) c->drawCircle(x + d, y + d, 1.2f, p);
    return;
  }
  c->drawPath(b.detach(), p);
}

PicTools::PicTools(const std::vector<PicTool>* tools) : fTools(tools) {
  cursor = Cursor::Point;
  width(kCell * (float)tools->size() - 2).height(kH).shrink(0);
}

SkRect PicTools::cell(int i) const { return SkRect::MakeXYWH(kCell * (float)i, 0, kCell - 2, kH); }

int PicTools::at(SkPoint p) const {
  for (int i = 0; i < (int)fTools->size(); ++i) if (cell(i).contains(p.x(), p.y())) return i;
  return -1;
}

std::string PicTools::hintAt(SkPoint p) const {
  const int i = at(p);
  return i < 0 ? "" : std::string((*fTools)[(size_t)i].name) + ": " + (*fTools)[(size_t)i].tip;
}

void PicTools::paint(SkCanvas* c, const ui::Ctx& x) {
  SkPaint f;
  f.setAntiAlias(true);
  const SkColor block = x.th.light ? ui::shade(x.th.line, -0.06f) : x.th.display;
  for (int i = 0; i < (int)fTools->size(); ++i) {
    const bool hot = i == fHot && hovered(), held = i == fDown && hot;
    f.setColor(hot ? ui::mix(x.th.ink, block, held ? 0.2f : 0.1f) : block);
    c->drawRRect(cornered(cell(i), 2), f);
    drawToolSign(c, (*fTools)[(size_t)i].id, {cell(i).centerX(), cell(i).centerY()}, hot ? x.th.ink : x.th.lab);
  }
}

bool PicTools::pointer(const PointerEvent& e, SkPoint p) {
  const int i = at(p);
  if (i != fHot) { fHot = i; invalidate(); }
  if (e.button != 0) return false;
  if (e.kind == PointerEvent::Down) { fDown = i; invalidate(); return i >= 0; }
  if (e.kind == PointerEvent::Up && fDown >= 0) {
    const bool on = i == fDown;
    fDown = -1;
    invalidate();
    if (on && onPick) onPick((*fTools)[(size_t)i].id);
    return true;
  }
  return fDown >= 0;
}

}  // namespace fn::dev
