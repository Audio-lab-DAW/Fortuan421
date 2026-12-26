// Fortuan Native: a time range made longer or shorter with everything in it, over all its tracks, by
// command and from the menu (by hand: the marquee's handles, range_box.h). The clips are cut at the range, then clips, notes and
// automation stretch together. A longer range covers what comes behind it, a shorter one leaves the rest empty. The song's side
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
