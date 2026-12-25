// Fortuan Native: when the buttons of the top row and the transport bar move (live_icons.h draws them). Ilja, 25 Dec 2026.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/bar_parts.h"
#include "arrange/live_icons.h"
#include "arrange/settings_mark.h"
#include "song/auto_random.h"
#include "song/shape.h"

namespace fn::ui {

void ArrangeScreen::lowLatencyShows() {
  const bool acts = latencyActive(), was = fLatBtn->on();
  fLatBtn->setOn(acts);
  MovingButton::calm = acts;
  if (fMark) fMark->overlayMoved();  // its blue dot
  if (acts && !was && onNowAndThen) { fBoltDue = 0; onNowAndThen(); }
}

// every change of the song has its number in the history: another number in the same song turns the hands back
void ArrangeScreen::historySeen() {
  const uint64_t seq = fSong->store().seq();
  if (fSeqOf == fSong.get() && seq != fSeqSeen) fHistB->turn();
  if (fSeqOf != fSong.get()) { fCurve->rest(); fCurvePid.clear(); }
  fSeqOf = fSong.get();
  fSeqSeen = seq;
}

// ---- the line on the Record automation button

// the automation that moves most around the playhead, those of the selected track first; "" = none plays
std::string ArrangeScreen::curvePick(double beat) const {
  const std::string mine = selTrack >= 0 && selTrack < (int)fSong->tracks.size() ? "t:" + fSong->tracks[(size_t)selTrack].id + ":" : "";
  std::string best;
  double most = 0;
  for (const auto& [pid, pts] : fSong->pauto) {
    if (pts.empty() || fSong->laneOff(pid)) continue;
    const double now = song::ptsAt(pts, beat, 0);
    double moves = 0.02;
    for (double d : {0.5, 1.0, 2.0, 4.0}) moves += std::fabs(song::ptsAt(pts, beat + d, 0) - now) + std::fabs(song::ptsAt(pts, std::max(0.0, beat - d), 0) - now);
    if (!mine.empty() && pid.compare(0, mine.size(), mine) == 0) moves *= 4;
    if (pid == fCurvePid) moves *= 2;  // it stays with one line and does not jump between two
    if (moves > most) { most = moves; best = pid; }
  }
  return best;
}

void ArrangeScreen::curveStep(double beat, double now) {
  if (fRec.active) { fCurvePid = fRec.id; fCurve->heard(now, fRec.last, true); return; }
  if (!playing()) { fCurve->heard(now, -1, false); return; }
  if (fCurveLook < 0 || now < fCurveLook || now - fCurveLook >= 1) { fCurveLook = now; fCurvePid = curvePick(beat); }  // looked for once a second
  const auto it = fSong->pauto.find(fCurvePid);
  const bool there = it != fSong->pauto.end() && !it->second.empty() && !fSong->laneOff(fCurvePid);
  fCurve->heard(now, there ? song::ptsAtPass(it->second, beat, 0, fSong->pass, it->first) : -1, false);
}

// ---- now and then

double ArrangeScreen::nowAndThen(double clock, bool may) {
  auto between = [this](double a, double b) {
    fChance = fChance * 1664525u + 1013904223u;
    return a + (b - a) * ((fChance >> 8) & 0xffff) / 65535.0;
  };
  auto due = [&](double& at, double a, double b, bool first) {  // first = at once when it was not waiting yet
    if (at <= 0 && !first) { at = clock + between(a, b); return false; }
    if (clock < at - 0.02) return false;
    at = clock + between(a, b);
    return true;
  };
  const bool calm = latencyActive();
  if (due(fAxolotlDue, 14, 22, false) && may && !calm) fAsk->stir();
  if (due(fMarkDue, 27, 43, false) && may && !calm) fMark->stir();
  double next = std::min(fAxolotlDue, fMarkDue);
  if (calm) {
    if (due(fBoltDue, 2.6, 3.4, true) && may) fBolt->pass();
    next = std::min(next, fBoltDue);
  } else fBoltDue = 0;
  if (fBell->urgent && fBell->urgent()) {  // a pause between two rings: nothing is drawn meanwhile
    if (due(fBellDue, 4.5, 4.5, false) && may) fBell->ring();
    next = std::min(next, fBellDue);
  } else fBellDue = 0;
  return std::max(0.05, next - clock);
}

}  // namespace fn::ui
