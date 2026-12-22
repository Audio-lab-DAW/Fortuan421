// Fortuan Native (task NUI stage 11): the arrange screen's view modes (Arrangement / Clips / Live), the loop dock and
// the Latency switch. The views themselves are in clips/clips.cpp; this file only wires them to the screen.
#include "arrange/arrange.h"

#include <algorithm>

#include "pianoroll/piano_roll.h"

namespace fn::ui {

void ArrangeScreen::layoutMode() {
  const bool arr = fMode == Mode::Arrangement;
  fLeftV->setHidden(!arr);
  fLineV->setHidden(!arr);
  fRightV->setHidden(!arr);
  const bool dockOn = arr && fDockOn;
  fDock->setHidden(!dockOn);
  if (dockOn) fDock->width(fDock->wantedWidth());
  fClipsV->setHidden(fMode != Mode::Clips);
  fLive->setHidden(fMode != Mode::Live);
  for (int i = 0; i < 3; ++i) fModeBtn[i]->setOn((int)fMode == i);
  fDockBtn->setOn(fDockOn);
  fLatBtn->setOn(latencyActive());
  frameStateChanged();
}

void ArrangeScreen::setMode(Mode m) {
  if (m == fMode) return;
  if (fMode == Mode::Live) fLive->deactivate();
  fMode = m;
  layoutMode();
  if (m == Mode::Live) fLive->activate();
  if (m == Mode::Clips) fClipsV->refresh();
  if (m == Mode::Arrangement) { viewChanged(); }
  fTimeline->invalidate();   // Latency Auto follows the view
}

void ArrangeScreen::setDock(bool on) {
  fDockOn = on;
  layoutMode();
  if (on) { fDock->dataChanged(); viewChanged(); }
}

void ArrangeScreen::setLatency(int m) {
  latency = std::clamp(m, 0, 2);
  fLatBtn->setText(latency == 1 ? "Latency auto" : "Latency");  // task WLP: drawn in capitals, lit while it acts
  layoutMode();
  fTimeline->dropPictures();
  fTimeline->invalidate();
}

void ArrangeScreen::toSlot(const std::string& clipId) {
  int ti, ci;
  if (!fSong || !fSong->findClip(clipId, ti, ci)) return;
  const std::string track = fSong->tracks[ti].id;
  std::string scene;
  for (const song::SesScene& s : fSong->ses.scenes)
    if (!song::Session::isDock(s) && !fSong->ses.slot(track, s.id)) { scene = s.id; break; }
  if (scene.empty()) scene = fSong->addScene("");
  if (scene.empty() || !fSong->slotFromClip(clipId, scene, false)) return;
  hEdited(false);
  if (window()) window()->notify("Copied to the Clips view", 0);
}

void ArrangeScreen::toDock(const std::string& clipId) {
  if (!fSong || fSong->dockClip(clipId).empty()) return;
  setDock(true);
  hEdited(false);
  if (window()) window()->notify("Parked in the loop dock", 0);
}

bool ArrangeScreen::hEditSlot(const std::string& track, const std::string& scene) {
  const song::SlotClip* c = fSong ? fSong->ses.slot(track, scene) : nullptr;
  if (!c) return false;
  if (!c->midi) {
    if (window()) window()->notify("Audio clips are edited in the arrangement: place the clip, edit it, then capture it back.", 0);
    return false;
  }
  selectTrack(fSong->trackIndex(track));
  return fPiano->openClip(c->id);
}

}  // namespace fn::ui
