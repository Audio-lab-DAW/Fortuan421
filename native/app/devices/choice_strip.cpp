// Fortuan Native: ChoiceStrip (choice_strip.h).
#include "devices/choice_strip.h"
#include "core/ui/flat.h"

#include <algorithm>
#include <cmath>

#include "core/text.h"
#include "core/ui/materials.h"
#include "core/ui/theme.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "modules/skparagraph/include/Paragraph.h"

namespace fn::dev {
using ui::cornered;
using ui::withAlpha;

namespace {
constexpr float kTitle = 13, kH = 24, kPad = 2;

// 0 none, else which wave to draw
int waveOf(const std::string& v) {
  if (v == "sine" || v == "sin") return 1;
  if (v == "triangle" || v == "tri") return 2;
  if (v == "sawtooth" || v == "saw") return 3;
  if (v == "square" || v == "pulse") return 4;
  return 0;
}

void drawWave(SkCanvas* c, int wave, const SkRect& r, const SkPaint& p) {
  const float x0 = r.left(), w = r.width(), mid = r.centerY(), a = r.height() / 2;
  SkPathBuilder b;
  if (wave == 1) {
    for (int i = 0; i <= 24; ++i) {
      const float t = i / 24.f, y = mid - a * std::sin(t * 6.2831853f);
      if (i) b.lineTo(x0 + w * t, y); else b.moveTo(x0, y);
    }
  } else if (wave == 2) {
    b.moveTo(x0, mid).lineTo(x0 + w * .25f, mid - a).lineTo(x0 + w * .75f, mid + a).lineTo(x0 + w, mid);
  } else if (wave == 3) {
    b.moveTo(x0, mid + a).lineTo(x0 + w * .5f, mid - a).lineTo(x0 + w * .5f, mid + a).lineTo(x0 + w, mid - a).lineTo(x0 + w, mid + a);
  } else {
    b.moveTo(x0, mid + a).lineTo(x0, mid - a).lineTo(x0 + w * .5f, mid - a).lineTo(x0 + w * .5f, mid + a).lineTo(x0 + w, mid + a).lineTo(x0 + w, mid - a);
  }
  c->drawPath(b.detach(), p);
}
}  // namespace

bool ChoiceStrip::fits(const std::vector<std::pair<std::string, std::string>>& opts) {
  if (opts.size() < 2 || opts.size() > 5) return false;
  bool waves = true;
  size_t chars = 0;
  for (auto& [v, l] : opts) {
    waves = waves && waveOf(v);
    chars += l.size();
    if (l.size() > 9) return waves && opts.size() <= 5;
  }
  return waves || chars <= 26;
}

ChoiceStrip::ChoiceStrip(std::string name, std::vector<std::pair<std::string, std::string>> opts, SkColor color)
    : fName(std::move(name)), fOpts(std::move(opts)), fColor(color) {
  cursor = Cursor::Point;
  fWaves = true;
  for (auto& [v, l] : fOpts) fWaves = fWaves && waveOf(v);
  float w = 2 * kPad;
  for (auto& [v, l] : fOpts) {
    fW.push_back(fWaves ? 30 : std::max(26.f, 6.4f * (float)l.size() + 12));
    w += fW.back();
  }
  width(std::max(w, 6.2f * (float)fName.size())).height(kTitle + kH).shrink(0);
  tip = fName;
}

void ChoiceStrip::setValue(const std::string& v) {
  if (v == fValue) return;
  fValue = v;
  invalidate();
}

void ChoiceStrip::bare() {
  fBare = true;
  height(kH);
}

float ChoiceStrip::title() const { return fBare ? 0 : kTitle; }

SkRect ChoiceStrip::cell(int i) const {
  float x = kPad;
  for (int k = 0; k < i; ++k) x += fW[(size_t)k];
  return SkRect::MakeXYWH(x, title() + kPad, fW[(size_t)i], kH - 2 * kPad);
}

int ChoiceStrip::at(SkPoint p) const {
  if (p.y() < title()) return -1;
  for (int i = 0; i < (int)fOpts.size(); ++i) if (p.x() >= cell(i).left() && p.x() < cell(i).right()) return i;
  return -1;
}

std::string ChoiceStrip::hintAt(SkPoint p) const {
  const int i = at(p);
  return i < 0 ? fName : fName + ": " + fOpts[(size_t)i].second;
}

void ChoiceStrip::paint(SkCanvas* c, const ui::Ctx& x) {
  if (!fBare) x.text.paragraph(fName, 10, x.th.lab, 400)->paint(c, 1, -1);
  float w = 2 * kPad;
  for (float v : fW) w += v;
  // flat blocks on one well, the chosen one filled in the device's colour: the look of a slider's blocks (ui::Slider)
  const SkColor wellC = x.th.light ? ui::shade(x.th.line, -0.06f) : x.th.display;
  SkPaint f;
  f.setAntiAlias(true);
  f.setColor(wellC);
  c->drawRRect(cornered(SkRect::MakeXYWH(0, title(), w, kH), 2), f);
  const SkColor col = fColor ? fColor : x.th.accent;
  for (int i = 0; i < (int)fOpts.size(); ++i) {
    const SkRect r = cell(i);
    const bool on = fOpts[(size_t)i].first == fValue, hot = i == fHot && hovered();
    if (on) {
      f.setColor(ui::mix(col, wellC, hot ? 0.5f : 0.42f));
      c->drawRRect(cornered(r, 1.5f), f);
    } else if (hot) {
      f.setColor(withAlpha(x.th.ink, 0.07f));
      c->drawRRect(cornered(r, 1.5f), f);
    }
    const SkColor ink = on || hot ? x.th.ink : x.th.lab;
    if (fWaves) {
      SkPaint p;
      p.setAntiAlias(true);
      p.setStyle(SkPaint::kStroke_Style);
      p.setStrokeWidth(on ? 1.7f : 1.3f);
      p.setStrokeJoin(SkPaint::kRound_Join);
      p.setStrokeCap(SkPaint::kRound_Cap);
      p.setColor(on ? ui::mix(col, SK_ColorWHITE, 0.45f) : ink);
      drawWave(c, waveOf(fOpts[(size_t)i].first), SkRect::MakeXYWH(r.centerX() - 8, r.centerY() - 5, 16, 10), p);
    } else {
      auto t = x.text.paragraph(fOpts[(size_t)i].second, 10.5f, ink, 400, on);
      t->paint(c, r.centerX() - t->getMaxIntrinsicWidth() / 2, r.centerY() - t->getHeight() / 2);
    }
  }
}

bool ChoiceStrip::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Move) {
    const int i = at(p);
    if (i != fHot) { fHot = i; invalidate(); }
    return false;
  }
  if (e.kind != PointerEvent::Down) return false;
  if (e.button == 1) { if (onMenu) onMenu({e.x, e.y}); return onMenu != nullptr; }
  if (e.button != 0) return false;
  const int i = at(p);
  if (i < 0) return false;
  if (fOpts[(size_t)i].first != fValue) {
    fValue = fOpts[(size_t)i].first;
    invalidate();
    if (onPick) onPick(fValue);
  }
  return true;
}

bool ChoiceStrip::scroll(const ScrollEvent& e, SkPoint) {
  if (e.dy == 0 || std::abs(e.dx) > std::abs(e.dy)) return false;  // sideways moves the chain
  fAcc += e.dy;
  if (std::abs(fAcc) < (e.precise ? 30.f : 1.f)) return true;
  int i = 0;
  for (int k = 0; k < (int)fOpts.size(); ++k) if (fOpts[(size_t)k].first == fValue) i = k;
  const int to = std::clamp(i + (fAcc > 0 ? -1 : 1), 0, (int)fOpts.size() - 1);
  fAcc = 0;
  if (to != i) {
    fValue = fOpts[(size_t)to].first;
    invalidate();
    if (onPick) onPick(fValue);
  }
  return true;
}

SkPoint ChoiceStrip::placeOf(const std::string& v) const {
  const SkRect w = winRect();
  for (size_t i = 0; i < fOpts.size(); ++i) if (fOpts[i].first == v) { const SkRect r = cell((int)i); return {w.left() + r.centerX(), w.top() + r.centerY()}; }
  return w.center();
}

}  // namespace fn::dev
