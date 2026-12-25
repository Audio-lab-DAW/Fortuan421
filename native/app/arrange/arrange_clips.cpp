// Fortuan Native (task NUI stage 11): the arrange screen's view modes (Arrangement / Clips / Live), the loop dock and
// the Latency switch. The views themselves are in clips/clips.cpp; this file only wires them to the screen.
#include "arrange/arrange.h"
#include "arrange/audio_bar.h"
#include "arrange/bar_parts.h"
#include "arrange/settings_mark.h"
#include "arrange/song_overview.h"
#include "core/live_parts.h"

#include <algorithm>

#include "pianoroll/piano_roll.h"

namespace fn::ui {

void ArrangeScreen::layoutMode() {
  const bool grid = fMode == Mode::Clips;
  fLeftV->setHidden(grid);
  fLineV->setHidden(grid);
  fRightV->setHidden(grid);
  fClipsV->setHidden(!grid);
  fLive->setHidden(fMode != Mode::Live);
  fLiveSpacer->setHidden(fMode != Mode::Live);
  modesScroll();
  fModeTools->invalidate();
  for (int i = 0; i < 3; ++i) fModeBtn[i]->setOn((int)fMode == i);
  fDockBtn->setOn(fDockOn && !grid);
  fLatBtn->setOn(latencyActive());
  if (fMark) fMark->overlayMoved();  // its blue dot: Low latency mode
  frameStateChanged();
}

void ArrangeScreen::setMode(Mode m) {
  if (!liveParts) m = Mode::Arrangement;  // the Clips and Live views are put away (core/live_parts.h)
  if (m == fMode) return;
  fSongOv->drop();
  const bool live = m == Mode::Live || fMode == Mode::Live;
  if (fAudioBar) fAudioBar->close();
  if (inClip) inClip->close();
  fMode = m;
  layoutMode();
  if (live && fSong) edited(true);  // the page's clips take the place of the song's, or the other way round
  if (m == Mode::Clips) fClipsV->refresh();
  if (m != Mode::Clips) viewChanged();
  fTimeline->invalidate();   // Latency Auto follows the view
  if (onMode) onMode();
}

void ArrangeScreen::setDock(bool on) {
  if (!fSong) return;
  if (!liveParts) { openDock(false); return; }  // put away: the dock stays shut and what the song says about it stays as it is
  openDock(on);
  if (fSong->viewValue("dock").num() != (on ? 1 : -1)) fSong->setViewValue("dock", fm::Value::num(on ? 1 : -1));
}

void ArrangeScreen::openDock(bool on) {
  on = on && liveParts;
  if (on && fMode != Mode::Arrangement) setMode(Mode::Arrangement);
  fDockOpen = on;
  fV.x0 = on ? dock()->openBeat() : std::max(0.0, fV.x0);
  if (!on) { fV.y0 = std::max(0.f, fV.y0); fSongView.x0 = std::max(0.0, fSongView.x0); }
  viewChanged();
}

void ArrangeScreen::setGridStyle(bool left, const std::string& id) {
  const auto& all = left ? LoopDock::dockStyles() : LoopDock::rightStyles();
  if (std::none_of(all.begin(), all.end(), [&](const LoopDock::Style& s) { return id == s.id; })) return;
  std::string& now = left ? dock()->gridL : dock()->gridR;
  if (now == id) return;
  now = id;
  if (!left) snapOpt.outside = id;
  fTimeline->invalidate();
  fRuler->invalidate();
  if (onPref) onPref(left ? "arrange.gridDock" : "arrange.gridAfter", id);
}

// Low latency mode (Ilja, 23 Dec 2026: off by default, and that is its name). Whether it acts now is the button's lit face
// and the blue dot on the Settings pill.
void ArrangeScreen::latencyText() {
  if (fLatBtn) fLatBtn->setText(latency == 1 ? "Low lat. auto" : "Low latency");  // the very small name under its icon
}

std::vector<MenuItem> ArrangeScreen::latencyItems() {
  std::vector<MenuItem> items;
  const char* nm[3] = {"Off", "Auto", "On"};
  const char* sub[3] = {"", liveParts ? "in the clip and Live views, and while loops play" : "while clips started from a controller play", "always"};
  for (int i = 0; i < 3; ++i) {
    MenuItem m;
    m.label = nm[i];
    m.sub = sub[i];
    m.check = true;
    m.checked = latency == i;
    m.run = [this, i] { setLatency(i); };
    items.push_back(std::move(m));
  }
  return items;
}

void ArrangeScreen::setLatency(int m) {
  latency = std::clamp(m, 0, 2);
  latencyText();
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
  dock()->showPage(false);
  setDock(true);
  hEdited(false);
  if (window()) window()->notify("Parked in the loop dock", 0);
}

void ArrangeScreen::hShowInDock(const std::string& track, const std::string& scene) {
  if (!fSong || !fSong->ses.slot(track, scene)) return;
  const int t = fSong->trackIndex(track);
  setMode(Mode::Arrangement);
  dock()->showPage(false);
  setDock(true);
  selectTrack(t);
  const float y = rowTop(t), h = fTimeline->bounds().height();  // its row in view
  if (y < fV.y0 || y + rowHeight(t) > fV.y0 + h) { fV.y0 = std::max(0.f, y - h / 3); viewChanged(); }
}

void ArrangeScreen::hShowInClips(const std::string& track, const std::string& scene) {
  setMode(Mode::Clips);
  fClipsV->canvas()->show(track, scene);
}

bool ArrangeScreen::hSoundStart(const std::string& track, std::function<void(bool)> started) {
  if (!soundStart) { hNotify("Sound can't be recorded here.", 1); return false; }
  soundStart(track, std::move(started));
  return true;
}
void ArrangeScreen::hSoundStop(std::function<void(SlotSound&&)> done) { if (soundStop) soundStop(std::move(done)); }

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
