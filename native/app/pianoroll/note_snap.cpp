// Fortuan Native: Smart snap in the note editor. The step follows the zoom (1/4 to 1/64, straight or in triplets): notes go to
// the lines you see. A dragged note also holds to the starts and ends of the notes that stay, and one that was played beside
// the grid is offered both the line and its own timing. A thin line shows which note it holds to. The sums: arrange/smart_snap.h
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/smart_snap.h"
#include "pianoroll/piano_roll.h"

namespace fn::ui {

void PianoRoll::setSmart(bool on) {
  if (on && snap <= 0) snap = 0.25;
  smart = on;
  refreshBar();
  drawAll();
}

double PianoRoll::gridNow() const { return fCanvas ? fCanvas->step() : snap; }

double PrCanvas::step() const {
  if (!fR->smart || fR->snap <= 0) return fR->snap;
  return smart::step(ppb, true, 28, fR->isTriplet(), 1, fR->inClip ? 6 : 9);  // 6 and 9: drawGrid
}

double PrCanvas::smartDrag(double from, double by, double other) {
  const double st = step(), raw = from + by, px = st * ppb, most = smart::reach(px) / ppb;
  if (st <= 0) return by;
  if (std::fabs(by) * ppb < 3) return 0;  // straight up or down: it keeps its place
  auto line = [st](double b) { return std::round(b / st) * st; };
  const double off = from - line(from), kept = line(raw - off) + off, on = line(raw);
  const double base = std::fabs(off) * ppb < 6 || std::fabs(kept - raw) <= std::fabs(on - raw) ? kept : on;  // played timing stays
  // the closest edge of a note in sight that stays where it is, for the held edge and for the note's other end
  struct Hold { double to = 0, at = 0, d = 1e300; int p = -1; } best;
  const float bottom = gridBottom();
  for (size_t i = 0; i < fBase.size(); ++i) {
    const pr::Note& n = fBase[i];
    if ((i < fSel0.size() && fSel0[i]) || !rowMine(n) || std::min(std::fabs(n.s - raw), std::fabs(n.s + n.l - raw)) > n.l + std::fabs(other - from) + most) continue;
    if (const float y = yOf(n.p); y + rowH < RUL || y > bottom) continue;
    for (const double e : {n.s, n.s + n.l})
      for (const double shift : {0.0, other - from}) {
        const double d = std::fabs(e - shift - raw);
        if (d <= most && d < best.d - 1e-9) best = {e - shift, e, d, n.p};
      }
  }
  const smart::Pick p = smart::pick(raw, base, best.p >= 0 ? std::vector<double>{best.to} : std::vector<double>{}, ppb, px);
  if (p.which == 0) guide = {best.at, best.p, fIdx >= 0 && fIdx < (int)fBase.size() ? fBase[(size_t)fIdx].p : best.p, true};
  return p.at - from;
}

void PrCanvas::drawSnapGuide(SkCanvas* c, const Ctx& x) {
  if (!guide.on || !fR->screen()->snapOpt.guides) return;
  const float at = std::floor(xOf(guide.at)), a = std::min(yOf(guide.a), yOf(guide.b)), b = std::max(yOf(guide.a), yOf(guide.b)) + rowH;
  if (at < KEYW) return;
  c->drawRect(SkRect::MakeLTRB(at - 1, std::max(RUL, a - 3), at + 1, std::min(gridBottom(), b + 3)), fillP(x.th.accent));
}

}  // namespace fn::ui
