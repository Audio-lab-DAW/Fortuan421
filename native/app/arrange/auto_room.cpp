// Fortuan Native: room for the Automation editor in the arrangement (arrange/auto_editor.h). As with the note editor in a clip,
// opening it zooms in: the lane grows, the range takes the timeline's width, and under the lane the tracks make place for the
// controls. Closing it goes back to the view from before. The way there and back is picStep's (arrange.cpp).
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/audio_bar.h"
#include "arrange/auto_bend.h"
#include "arrange/auto_editor.h"
#include "pianoroll/piano_roll.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
// what stands in there takes the pointer and covers the arrangement, the holder itself does neither
class LaneHolder : public View {
 public:
  LaneHolder() {
    clips = true;
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(node(), YGEdgeAll, 0);
  }
  bool hitSelf(SkPoint) const override { return false; }
  void covers(std::vector<SkRRect>& out) const override {
    for (auto& k : children()) if (!k->hidden()) k->covers(out);
  }
};
constexpr float kLeast = 90, kMost = 460, kLow = 32;  // the lane's own height; and in a very low window (with the strip of the sections over it)
// where there is no room under the lane the box goes up over it, as far as it has to
void liftBox(AutoEditor* e, float needs, float lane) {
  if (e) e->lift = std::clamp(needs - e->space, 0.f, std::max(0.f, lane - kLow));
}
}  // namespace

float ArrangeScreen::laneHeight(int t, int l) const {
  return autoLane(t, l) ? std::round(fV.laneH + (fAutoRoom.curve - fV.laneH) * fAutoRoom.k) : fV.laneH;
}
float ArrangeScreen::laneSlot(int t, int l) const {
  return autoLane(t, l) ? laneHeight(t, l) + std::round((fAutoRoom.over + fAutoRoom.under) * fAutoRoom.k) : fV.laneH;
}
float ArrangeScreen::lanesHeight(int t) const {
  const size_t n = lanesShown(t);
  return (float)n * fV.laneH + (n && t == fAutoT ? laneSlot(t, fAutoL) - fV.laneH : 0);
}
float ArrangeScreen::laneTop(int t, int lane) const {
  const float y = fRowY[t] + rowHeight(t) + lane * fV.laneH;
  if (t != fAutoT || lane < fAutoL) return y;
  return y + (lane == fAutoL ? std::round(fAutoRoom.over * fAutoRoom.k) : laneSlot(t, fAutoL) - fV.laneH);
}
int ArrangeScreen::laneAt(int t, float in) const {  // `in` from under the track's own row
  const int n = (int)fSong->tracks[(size_t)t].lanes.size();
  if (t == fAutoT) {
    const float top = fAutoL * fV.laneH, slot = laneSlot(t, fAutoL);
    if (in >= top + slot) return std::min(n - 1, fAutoL + 1 + int((in - top - slot) / fV.laneH));
    if (in >= top) return fAutoL;
  }
  return std::min(n - 1, int(in / fV.laneH));
}
SkRect ArrangeScreen::autoSlot() const {
  if (fAutoT < 0 || fAutoRoom.k <= 0) return SkRect::MakeEmpty();
  const float y = laneTop(fAutoT, fAutoL) - std::round(fAutoRoom.over * fAutoRoom.k) - fV.y0;
  return SkRect::MakeXYWH(0, y, timelineWidth(), laneSlot(fAutoT, fAutoL));
}

void ArrangeScreen::autoFind() {
  fAutoT = fAutoL = -1;
  if (!fSong || fAutoRoom.track.empty()) return;
  for (size_t t = 0; t < fSong->tracks.size(); ++t) {
    if (fSong->tracks[t].id != fAutoRoom.track || fSong->tracks[t].hidden) continue;
    const auto& L = fSong->tracks[t].lanes;
    for (size_t l = 0; l < L.size(); ++l) if (L[l].key == fAutoRoom.key && L[l].take < 0) { fAutoT = (int)t; fAutoL = (int)l; return; }
  }
}

// how high everything is in this window
void ArrangeScreen::autoFit() {
  const float W = timelineWidth(), L = fTimeline->frame().height() > 50 ? fTimeline->frame().height() : 600;
  fAutoRoom.w = W;
  fAutoRoom.h = L;
  fAutoRoom.over = AutoEditor::kStrip;
  // under the lane only its Bend band has a place of its own; the box with the controls lies over the tracks there
  fAutoRoom.under = BendBand::kH;
  float room = L - kBand - 8 - fAutoRoom.over - fAutoRoom.under;
  if (autoEd) {
    autoEd->fit(W, room - AutoEditor::kUnder, kLeast);
    room = autoEd->space;
  }
  // the clips of the track stay in sight over the lane, where the window is high enough
  const float row = fAutoT >= 0 ? rowHeight(fAutoT) + fAutoL * fV.laneH : 0;
  fAutoRoom.peek = room - row >= 200 ? row : room - 40 >= 160 ? std::min(row, 40.f) : 0;
  // a very low window: the box lies over the Bend band, and the lane is as low as it has to be
  const float least = std::clamp(room + fAutoRoom.under, kLow, kLeast);
  fAutoRoom.curve = fAutoTall > 0 ? fAutoTall : std::clamp(room - fAutoRoom.peek, least, kMost);
  liftBox(autoEd, fAutoRoom.peek + fAutoRoom.curve, fAutoRoom.curve + fAutoRoom.under);
}

void ArrangeScreen::autoFollow(const std::string& track, const std::string& key, double a, double b) {
  if (fPicMove.on) picLand();  // still on its way somewhere: that is where it is now
  if (track.empty()) {         // back out to the view from before
    if (!fAutoSaved) return;
    const PicMove from = picWas(fAutoT, fAutoA, fAutoB - fAutoA);
    const int row = fAutoT;
    fAutoSaved = false;
    fAutoRoom.k = 0;
    fV = fAutoView;
    updateRows();
    roam();
    viewChanged();
    if (row >= 0) picGo(row, fAutoA, fAutoB - fAutoA, from, false);
    if (!fPicMove.on) { fAutoRoom = {}; updateRows(); }
    return;
  }
  if (!fSong || !(b > a)) return;
  const bool fresh = !fAutoSaved;
  if (fresh) {
    fAutoRoom = {};
    fAutoTall = 0;
    fAutoView = fV;
    fAutoSaved = true;
  }
  fAutoRoom.track = track;
  fAutoRoom.key = key;
  updateRows();
  if (fAutoT < 0) { fAutoSaved = false; fAutoRoom = {}; return; }
  const PicMove from = picWas(fAutoT, a, b - a);
  fAutoA = a;
  fAutoB = b;
  autoFit();
  fAutoRoom.k = 1;
  const float W = timelineWidth() > 100 ? timelineWidth() : 1000;
  fV.ppb = std::clamp(W * 0.84 / (b - a), 0.5, 400.0);
  fV.x0 = a - (W - (b - a) * fV.ppb) / 2 / fV.ppb;
  updateRows();
  fV.y0 = laneTop(fAutoT, fAutoL) - fAutoRoom.over - fAutoRoom.peek - kBand;
  roam();
  viewChanged();
  picGo(fAutoT, a, b - a, from, true);
}

// the range was set in numbers: it stays in sight, and wide enough to work on
void ArrangeScreen::autoSeen(double a, double b) {
  if (!autoEd || !fAutoSaved) return;
  const double w = (b - a) * fV.ppb, l = (a - fV.x0) * fV.ppb, W = timelineWidth();
  if (l < 0 || l + w > W || w < W * 0.2) autoFollow(fAutoRoom.track, fAutoRoom.key, a, b);
}

// the timeline has another size: the lane and the controls take what there is
void ArrangeScreen::autoPlace() {
  if (!autoEd || !fAutoSaved || fPicMove.on || fAutoT < 0) return;
  if (timelineWidth() == fAutoRoom.w && fTimeline->frame().height() == fAutoRoom.h && autoEd->fitted == autoEd->boxH(timelineWidth())) return;
  autoFit();
  updateRows();
  fV.y0 = laneTop(fAutoT, fAutoL) - fAutoRoom.over - fAutoRoom.peek - kBand;
  roam();
  viewChanged();
}

void ArrangeScreen::setAutoTall(float h) {
  fAutoTall = fAutoRoom.curve = std::clamp(h, kLeast, 700.f);
  liftBox(autoEd, fAutoRoom.peek + fAutoRoom.curve, fAutoRoom.curve + fAutoRoom.under);
  updateRows();
  viewChanged();
}

void ArrangeScreen::openAutoEditor(int track, int lane, const std::string& clipId) {
  if (!fSong || !window() || track < 0 || track >= (int)fSong->tracks.size() || lane < 0 || lane >= (int)fSong->tracks[track].lanes.size()) return;
  if (!fSong->tracks[track].lanes[lane].param && clipId.empty()) { window()->notify("Select a clip with this envelope first", 1); return; }
  const std::string id = fSong->tracks[track].id, key = fSong->tracks[track].lanes[lane].key;
  if (autoEd) autoEd->finish(true);
  // one thing at a time is zoomed in on
  if (fPiano && fPiano->isOpen()) fPiano->close();
  if (inClip) inClip->close();
  if (editingAudio()) fAudioBar->close();
  if (tool == Tool::Warp) setTool(Tool::Pointer);
  picLand();
  setMode(Mode::Arrangement);
  if (!fAutoHold) {
    fAutoHold = fTimeline->parent()->add<LaneHolder>();
    placeFloats();
  }
  fAutoGone.reset();
  fAutoHold->setHidden(false);
  autoEd = fAutoHold->add<AutoEditor>(this, track, lane, clipId);
  window()->focus(autoEd);
  autoFollow(id, key, autoEd->r0, autoEd->r1);
}

void ArrangeScreen::closeAutoEditor(AutoEditor* e) {
  if (autoEd != e) return;
  autoEd = nullptr;
  if (window() && window()->focused()) window()->focus(nullptr);
  if (fAutoHold) {
    fAutoGone = fAutoHold->takeChild(e);  // the press that closed it may still be running in there
    fAutoHold->setHidden(true);
  }
  autoFollow("", "", 0, 0);
  fTimeline->invalidate();
}

}  // namespace fn::ui
