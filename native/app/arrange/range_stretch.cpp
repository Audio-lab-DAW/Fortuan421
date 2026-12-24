// Fortuan Native: a time range made longer or shorter with everything in it, over all its tracks. Shift and drag its left or
// right edge: the clips are cut at the range, then clips, notes and automation stretch together (Cmd / Ctrl with it: off the
// grid, as on a clip's edge). A longer range covers what comes behind it, a shorter one leaves the rest empty. The song's side
// is Song::stretchRange (song/arrange_range.cpp).
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "clips/clips.h"
#include "song/arrange_range.h"

namespace fn::ui {

namespace {
// audio that had no warp until now: the way it is warped is chosen for it, inside the same undo step
void settle(ArrangeScreen& a, const song::RangeStretch& s, size_t steps) {
  song::Song* S = a.song();
  std::vector<std::string> fresh;
  for (const std::string& id : s.clips.fresh) if (int t, c; S->findClip(id, t, c) && S->tracks[(size_t)t].clips[(size_t)c].warpOn) fresh.push_back(id);
  if (!fresh.empty() && a.onStretched) a.onStretched(fresh);
  S->squashSince(steps, "Stretch range");
}
void back(song::Song& s, size_t steps) { while (s.history().undoSteps().size() > steps && s.canUndo()) s.undo(); }
}  // namespace

bool ArrTimeline::rangeStretchDrag(const PointerEvent& e, SkPoint p) {
  song::Song* S = fS->fSong.get();
  song::RangeStretch& s = *fRangeStr;
  const bool left = fRangeG & 2;
  if (e.kind == PointerEvent::Move) {
    if (!fMoved && std::hypot(p.x() - fP0.x(), p.y() - fP0.y()) < 3) return true;
    if (!fMoved) {
      fMoved = true;
      const song::RangeSel r = fS->rangeSel();
      S->splitRange(r);
      if (!S->openRangeStretch(r, s)) {  // nothing in it: no cuts either, the frame alone cannot be stretched
        back(*S, fSteps0);
        if (window()) window()->notify("There is nothing to stretch in this range.", 0);
      }
    }
    if (!s.ok()) return true;
    const double a = s.r.a, b = s.r.b, stay = left ? b : a, edge = left ? a : b;
    const double to = fS->snapBeat(edge + beatAt(p.x()) - fB0, e.mods & (kAlt | kPrimary));
    const double k = S->stretchBy(s.clips, (to - stay) / (edge - stay), left);
    ArrangeScreen::Range r = fS->range;
    r.a = left ? b - (b - a) * k : a;
    r.b = left ? b : a + (b - a) * k;
    if (std::fabs(r.a - fS->range.a) < 1e-9 && std::fabs(r.b - fS->range.b) < 1e-9) return true;
    S->stretchRange(s, k, left, true);
    fS->setRange(r, true);
    fS->liveEdited();
    return true;
  }
  if (e.kind != PointerEvent::Up) return false;
  const std::unique_ptr<song::RangeStretch> held = std::move(fRangeStr);
  fRangeG = 0;
  if (!fMoved || !held->ok()) return true;
  S->endGesture();
  const double len = fS->range.b - fS->range.a;
  if (std::fabs(len - (held->r.b - held->r.a)) < 1e-6) back(*S, fSteps0);  // back where it was
  else settle(*fS, *held, fSteps0);
  fS->setRange(fS->range, true);
  fS->edited(true);
  return true;
}

void ArrTimeline::paintRangeStretch(SkCanvas* c, const Ctx& x, const SkRect& r) {
  if (!fMoved || !fRangeStr->ok()) return;
  const double k = (fS->range.b - fS->range.a) / (fRangeStr->r.b - fRangeStr->r.a);
  const std::string t = std::to_string((int)std::lround(k * 100)) + " %";
  const float w = textW(x, t, 12) + 14, top = std::max(r.top(), 0.f), bottom = std::min(r.bottom(), area().height());
  const SkRect tag = SkRect::MakeXYWH(r.centerX() - w / 2, (top + bottom) / 2 - 10, w, 20);
  if (r.width() < w + 4) return;  // no room: the frame's redraw does not reach further
  SkPaint bg = fillP(0xd0101216);  // colour: dark on any clip, as the cutting line's label
  bg.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(tag, x.th.radius, x.th.radius), bg);
  textAt(c, x, t, tag.left() + 7, tag.centerY() + 4.2f, 12, SK_ColorWHITE);
}

bool ArrangeScreen::rangeStretch(double k) {
  double a, b;
  if (!fSong || !timeRange(a, b) || !(k > 0) || std::fabs(k - 1) < 1e-6) return false;
  const size_t steps = fSong->history().undoSteps().size();
  const song::RangeSel r = rangeSel();
  song::RangeStretch s;
  fSong->splitRange(r);
  if (!fSong->openRangeStretch(r, s)) {
    back(*fSong, steps);
    if (window()) window()->notify("There is nothing to stretch in this range.", 0);
    return false;
  }
  const double can = fSong->stretchBy(s.clips, k, false);
  fSong->stretchRange(s, can, false, false);
  settle(*this, s, steps);
  Range q = range;
  q.b = a + (b - a) * can;
  setRange(q, true);
  sel.clear();
  edited(true);
  if (std::fabs(can - k) > 1e-6 && window()) window()->notify("Sound can be stretched from an eighth to eight times its length: " + std::to_string((int)std::lround(can * 100)) + " % is as far as it goes", 0);
  return true;
}

void ArrangeScreen::askRangeStretch() {
  double a, b;
  if (!timeRange(a, b) || !window()) return;
  askText(*window(), "Stretch the range to how many percent of its length?", "150", [this](const std::string& t) {
    const double v = std::atof(t.c_str());
    if (v > 0) rangeStretch(v / 100);
  });
}

void ArrangeScreen::stretchMenu(std::vector<MenuItem>& out) {
  MenuItem m;
  m.label = "Stretch what is inside";
  auto kid = [&](const char* l, std::function<void()> f, const char* sc) { MenuItem q; q.label = l; q.run = std::move(f); q.shortcut = sc; m.kids.push_back(std::move(q)); };
  kid("Half as long", [this] { rangeStretch(0.5); }, "=range.stretchHalf");
  kid("Twice as long", [this] { rangeStretch(2); }, "=range.stretchTwice");
  kid("Percent…", [this] { askRangeStretch(); }, "=range.stretch");
  out.push_back(std::move(m));
}

}  // namespace fn::ui
