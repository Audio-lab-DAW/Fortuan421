// Fortuan Native (task NUI stage 6): the arrangement screen (see arrange.h).
#include "arrange/arrange.h"
#include "pianoroll/piano_roll.h"
#include "arrange/draw_util.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>

#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"
#include "include/core/SkPictureRecorder.h"
#include "include/core/SkRRect.h"
#include "mixer/mixer.h"
#include "yoga/Yoga.h"

namespace fn::ui {


// ============================================================================================ screen

ArrangeScreen::ArrangeScreen(std::unique_ptr<song::Engine> engine) : fEngine(std::move(engine)) {
  grow();
  // ---- top bar
  View* bar = add<Box>(Box::Chrome);
  bar->row().alignItems(1).padding(6, 10).gap(8);
  bar->height(44);
  bar->add<Button>("Open…", [this] { if (onOpenFile) onOpenFile(); })->tip = "Open a song (.421 or .audiolab)";
  fName = bar->add<Label>("No song open", 3, Label::Ink, 600);
  fName->width(190);
  fName->lines(1);
  bar->add<View>()->width(6);
  userBar = bar->add<View>();  // task NGP5: My toolbar (the Workshop's command buttons)
  userBar->row().alignItems(1).gap(4);
  userBar->setHidden(true);
  fPlayBtn = bar->add<Button>("▶ Play", [this] { togglePlay(); });
  fPlayBtn->tip = "Play / stop (Space)";
  bar->add<Button>("■", [this] { stop(); locate(0); })->tip = "Stop and go to the start (Home)";
  fLoopBtn = bar->add<Button>("Loop", [this] { toggleLoop(); });
  fLoopBtn->tip = "Loop the loop range (L)";
  fTempo = bar->add<NumberField>(120, 20, 999, "BPM", 2);
  fTempo->step = 0.5;
  fTempo->onChange = [this](double v) { setBpm(v); };
  fTempo->tip = "Tempo";
  fClock = bar->add<ArrClock>();
  fSnapBtn = bar->add<Button>("Snap 1/16");
  fSnapBtn->tip = "Grid for editing (used from stage 7)";
  fSnapBtn->onClick = [this] {
    std::vector<MenuItem> items;
    for (const char* s : {"Off", "1 bar", "1/2", "1/4", "1/8", "1/16", "1/32"}) {
      MenuItem m;
      m.label = s;
      m.check = true;
      m.checked = snap == s;
      std::string v = s;
      m.run = [this, v] { snap = v; fSnapBtn->setText("Snap " + v); };
      items.push_back(m);
    }
    SkRect r = fSnapBtn->winRect();
    openMenu(*window(), items, {r.left(), r.bottom() + 2});
  };
  bar->add<Button>("Time Machine", [this] { if (onTimeMachine) onTimeMachine(); })->tip = "Earlier versions of this song";
  fUndoBtn = bar->add<Button>("↶", [this] { undo(); });
  fUndoBtn->tip = "Undo (Cmd/Ctrl+Z)";
  fRedoBtn = bar->add<Button>("↷", [this] { redo(); });
  fRedoBtn->tip = "Redo (Shift+Cmd/Ctrl+Z)";
  fToolBtn = bar->add<Button>("✂", [this] { setTool(tool == Tool::Scissors ? Tool::Pointer : Tool::Scissors); });
  fToolBtn->tip = "Scissors: click a clip to cut it (C; Esc = pointer)";
  fArchBtn = bar->add<Button>("Archive", [this] { SkRect r = fArchBtn->winRect(); archiveMenu({r.left(), r.bottom() + 2}); });
  fArchBtn->tip = "Archived tracks and automation";
  fRecBtn = bar->add<Button>("Auto: Read", [this] { setAutoRec(autoRec == AutoRec::Off ? AutoRec::Touch : autoRec == AutoRec::Touch ? AutoRec::Latch : AutoRec::Off); });
  fRecBtn->tip = "Automation recording: Read, Touch (writes while you hold a knob), Latch (keeps writing until Stop)";
  fFollowBtn = bar->add<Button>("Follow", [this] { follow = !follow; fFollowBtn->setOn(follow); });
  fFollowBtn->setOn(true);
  fFollowBtn->tip = "The view follows the playhead";
  bar->add<View>()->width(4);
  const char* mn[3] = {"Arrangement", "Clips", "Live"};
  for (int i = 0; i < 3; ++i) {
    fModeBtn[i] = bar->add<Button>(mn[i], [this, i] { setMode(Mode(i)); });
    fModeBtn[i]->setOn(i == 0);
  }
  fModeBtn[1]->tip = "The clip launcher: scenes down, tracks across (Tab)";
  fModeBtn[2]->tip = "Live: one playhead loops a page of bars";
  fDockBtn = bar->add<Button>("Dock", [this] { setDock(!fDockOn); });
  fDockBtn->tip = "The loop dock left of the song start: loops that play on their own";
  fLatBtn = bar->add<Button>("Latency", [this] {
    std::vector<MenuItem> items;
    const char* nm[3] = {"Off", "Auto (clip and Live views, playing loops)", "On"};
    for (int i = 0; i < 3; ++i) {
      MenuItem m; m.label = nm[i]; m.check = true; m.checked = latency == i;
      m.run = [this, i] { setLatency(i); };
      items.push_back(m);
    }
    SkRect r = fLatBtn->winRect();
    openMenu(*window(), items, {r.left(), r.bottom() + 2});
  });
  fLatBtn->tip = "For playing live: draws the arrangement simply; meters are never slowed";
  fMixerBtn = bar->add<Button>("Mixer", [this] { toggleMixer(); });
  fMixerBtn->tip = "Show / hide the Mixer (X)";
  bar->add<View>()->grow();
  fStatus = bar->add<Label>("", 1, Label::Mut);
  fStatus->width(150);
  fStatus->lines(1);
  // ---- overview
  fOverview = add<ArrOverview>(this);
  // ---- body: headers | ruler + timeline
  View* body = add<View>();
  body->row().grow();
  View* left = body->add<View>();
  fLeftV = left;
  left->width(214);
  left->add<ArrCorner>(this);  // task WLP2: auto zoom + collapse
  fChordSpacer = left->add<Box>(Box::Panel2);  // beside the chord lane row (stage 10b)
  fChordSpacer->height(22);
  fChordSpacer->setHidden(true);
  fHeaders = left->add<ArrHeaders>(this);
  fHeaders->grow();
  left->add<Box>(Box::Line)->height(0);
  fLineV = body->add<Box>(Box::Line);
  fLineV->width(1);
  fDock = body->add<LoopDock>(this);
  fDock->width(0);
  fDock->setHidden(true);
  View* right = body->add<View>();
  fRightV = right;
  right->grow();
  fRuler = right->add<ArrRuler>(this);
  chordRow = right->add<ArrChordRow>(this);
  chordRow->setHidden(true);
  fTimeline = right->add<ArrTimeline>(this);
  fClipsV = body->add<ClipsView>(this);
  fClipsV->setHidden(true);
  fLive = body->add<LiveView>(this);
  fLive->setHidden(true);
  fPiano = add<PianoRoll>(this);
  fClipBar = add<ClipBar>(this);  // floats over the timeline's foot: showing it moves nothing
  char d[64];
  std::snprintf(d, sizeof d, "fortuan-native-%d", (int)std::chrono::steady_clock::now().time_since_epoch().count() % 100000);
  fWorkDir = (std::filesystem::temp_directory_path() / d).string();
  fStatus->setText("Sound: " + fEngine->name());
  fMixer = add<MixerPanel>(this);  // last child: floats over the body
  fMixer->setHidden(true);
}

void ArrangeScreen::toggleMixer() {
  fMixer->open(fMixer->hidden());
  fMixerBtn->setOn(!fMixer->hidden());
}

bool ArrangeScreen::undoRedo(bool r) { return r ? redo() : undo(); }

void ArrangeScreen::soundChanged(bool reload) {
  fHeaders->invalidate();
  if (reload) reloadEngine();
}

ArrangeScreen::~ArrangeScreen() {
  for (std::thread& t : fWarpThreads) if (t.joinable()) t.join();  // renders use the engine
  fEngine.reset();
  std::error_code ec;
  std::filesystem::remove_all(fWorkDir, ec);
}

float ArrangeScreen::rowHeight(int t) const {
  if (!fSong || t < 0 || t >= (int)fSong->tracks.size()) return fV.rowH;
  if (fSong->tracks[t].hidden) return 0;
  const float h = collapsed ? 24.f : fSong->tracks[t].bus ? fV.groupH : fV.rowH;  // task WLP2: collapse = thin rows
  if (autoZoom && t == selTrack) return collapsed ? fV.rowH : std::max(h, std::min(220.f, h * 2.6f));
  return h;
}
void ArrangeScreen::setCollapsed(bool on) {
  if (collapsed == on) return;
  collapsed = on;
  updateRows();
  viewChanged();
}
void ArrangeScreen::setAutoZoom(bool on) {
  if (autoZoom == on) return;
  autoZoom = on;
  updateRows();
}
float ArrangeScreen::laneTop(int t, int lane) const { return fRowY[t] + rowHeight(t) + lane * fV.laneH; }
int ArrangeScreen::trackAtY(float y, int* lane) const {
  if (lane) *lane = -1;
  if (!fSong) return -1;
  for (size_t i = 0; i < fSong->tracks.size(); ++i) {
    if (fSong->tracks[i].hidden) continue;
    if (y >= fRowY[i] && y < fRowY[i + 1]) {
      float in = y - fRowY[i] - rowHeight((int)i);
      if (lane && in >= 0) *lane = std::min((int)fSong->tracks[i].lanes.size() - 1, int(in / fV.laneH));
      return (int)i;
    }
  }
  return y < 0 ? 0 : -1;
}
float ArrangeScreen::timelineWidth() const { return std::max(1.f, fTimeline->frame().width()); }

void ArrangeScreen::updateRows() {
  fRowY.clear();
  fTrackIndex.clear();
  float y = 0;
  if (fSong)
    for (size_t i = 0; i < fSong->tracks.size(); ++i) {
      fRowY.push_back(y);
      fTrackIndex[fSong->tracks[i].id] = (int)i;
      y += rowHeight((int)i);
      if (!fSong->tracks[i].hidden) y += fSong->tracks[i].lanes.size() * fV.laneH;
    }
  fRowY.push_back(y);
  fMeters.assign(fSong ? fSong->tracks.size() : 0, {});
}

bool ArrangeScreen::open(const std::string& path, std::string& err) {
  auto s = std::make_unique<song::Song>();
  if (!s->open(path, err)) return false;
  std::string e2;
  int n = s->writeAudio(fWorkDir + "/audio", e2);  // the song's recordings as WAV files the engine reads
  if (!e2.empty() && window()) window()->notify("Some audio could not be read: " + e2, 2);
  (void)n;
  return openSong(std::move(s));
}

void ArrangeScreen::selectTrack(int t) {
  if (t == selTrack) return;
  selTrack = t;
  if (autoZoom) updateRows();
  if (onSelTrack) onSelTrack(t);
}

bool ArrangeScreen::openPianoRoll(const std::string& clipId) {
  if (!fPiano->openClip(clipId)) return false;
  int ti, ci;
  if (fSong->findClip(clipId, ti, ci)) { selectTrack(ti); if (!sel.count(clipId)) select({clipId}, false); }
  return true;
}

bool ArrangeScreen::openSong(std::unique_ptr<song::Song> s) {
  if (!s) return false;
  if (playing()) fEngine->stop();
  if (fPiano && !fPiano->clipId.empty()) fPiano->close();
  fSong = std::move(s);
  fLaunch.bind(fSong.get(), fEngine.get());
  fLaunch.needTransport = [this] { if (!playing()) play(fCursor); };
  fV.x0 = 0;
  fV.y0 = 0;
  // fit the song (or 64 bars) into the width
  float w = timelineWidth() > 50 ? timelineWidth() : 1000;
  fV.ppb = std::clamp(w / std::min(fSong->endBeat + 8, 256.0), 2.0, 60.0);
  fCursor = fBeat = 0;
  sel.clear();
  selTrack = 0;
  fTimeline->dropPictures();
  fName->setText(fSong->name);
  fTempo->setValue(fSong->bpm);
  fLoopBtn->setOn(fSong->loopOn);
  updateRows();
  songChanged(true);
  fMixer->songChanged();
  return true;
}

void ArrangeScreen::songChanged(bool reload) {
  fOverview->drop();
  if (reload) fLaunch.reset();            // a reloaded scene plays every track's song clips again
  fClipsV->refresh();
  fDock->dataChanged();
  if (fSong && fSong->ses.anyDock() && !fDockOn && fMode == Mode::Arrangement) setDock(true);
  fLive->pads()->invalidate();
  if (fPiano) fPiano->songChanged();
  updateChordRow();
  refreshButtons();
  if (reload) reloadEngine();
  viewChanged();
  fHeaders->invalidate();
  if (onSongChanged) onSongChanged();
  if (onClipsChanged) onClipsChanged();  // task NGP clipfx
}

void ArrangeScreen::reloadEngine() {
  if (!fSong) return;
  if (fEngine->loading()) { fReloadAgain = true; wake(); return; }
  std::error_code ec;
  std::filesystem::create_directories(fWorkDir, ec);
  prepareWarps();
  std::string scene = fSong->sceneJson(48000, fWorkDir + "/audio");
  fStatus->setText(fEngine->name() + ": loading…");
  ++stats.loads;
  fEngine->load(scene, fWorkDir, [this](bool ok, std::string res) {
    stats.loadOk = ok;
    stats.lastLoad = res;
    if (fSong) { fEngine->setLoop(fSong->loopOn, fSong->loopA, fSong->loopB); fEngine->setAuto(fSong->autoListJson()); if (fMode == Mode::Live) fLive->activate(); }
    fStatus->setText(ok ? fEngine->name() + (fEngine->hasSound() ? ": ready" : "") : "Sound: " + res.substr(0, 120));
    if (!ok && window()) window()->notify("421Thalamus could not load the song: " + res.substr(0, 200), 3);
    if (fReloadAgain) { fReloadAgain = false; reloadEngine(); }
  });
  wake();
}

void ArrangeScreen::wake() { animate(); }

void ArrangeScreen::viewChanged() {
  float maxY = std::max(0.f, contentHeight() - fTimeline->frame().height() + 40);
  fV.y0 = std::clamp(fV.y0, 0.f, maxY);
  fV.x0 = std::clamp(fV.x0, 0.0, std::max(0.0, (fSong ? fSong->endBeat : 64) + 64 - timelineWidth() / fV.ppb));
  fTimeline->invalidate();
  fRuler->invalidate();
  fHeaders->invalidate();
  fOverview->invalidate();
  fHeaders->placeMeters();
  if (fDockOn) fDock->invalidate();
  if (fPiano) fPiano->syncFromArrange();
  if (chordRow && !chordRow->hidden()) chordRow->invalidate();
}

void ArrangeScreen::updateChordRow() {
  const bool on = fSong && (chordRowOn || !fSong->chords().empty());
  if (on == !chordRow->hidden()) { chordRow->invalidate(); return; }
  chordRow->setHidden(!on);
  fChordSpacer->setHidden(!on);
  relayout();
}

void ArrangeScreen::scrollBy(double beats, float dy) {
  fV.x0 += beats;
  fV.y0 += dy;
  viewChanged();
}

void ArrangeScreen::zoomAt(double f, float x) {
  double b = fV.x0 + x / fV.ppb;
  fV.ppb = std::clamp(fV.ppb * f, 0.5, 400.0);
  fV.x0 = b - x / fV.ppb;
  viewChanged();
}

void ArrangeScreen::togglePlay() { playing() ? stop() : play(fCursor); }
void ArrangeScreen::play(double beat) {
  if (!fSong) return;
  const bool was = playing();
  const double cin = !was && countIn ? countIn() : 0;  // task NGP6: the count-in (ms of head start; 0 = none)
  if (cin > 0) fEngine->playIn(beat, cin); else fEngine->play(beat);
  if (!was && fMode == Mode::Clips) fLaunch.silenceOthers(beat);   // clip-only play: the song's own clips stay quiet
  fPlayBtn->setOn(true);
  fPlayBtn->setText("❚❚ Stop");
  wake();
}
void ArrangeScreen::stop() {
  fEngine->stop();
  fPlayBtn->setOn(false);
  fPlayBtn->setText("▶ Play");
  wake();
}
void ArrangeScreen::locate(double b) {
  fCursor = std::max(0.0, b);
  if (playing()) fEngine->play(fCursor);
  else { fBeat = fCursor; fTimeline->playheadTo(fBeat); fRuler->playheadTo(fBeat); fOverview->playheadTo(fBeat); fClock->set(fBeat, fSong ? fSong->bpm : 120); }
  wake();
}
void ArrangeScreen::toggleLoop() {
  if (!fSong) return;
  double a = fSong->loopA, b = fSong->loopB;
  if (!(b > a)) { a = std::floor(fCursor / 4) * 4; b = a + 16; }
  fSong->setLoop(!fSong->loopOn, a, b);
  fEngine->setLoop(fSong->loopOn, a, b);
  fLoopBtn->setOn(fSong->loopOn);
  refreshButtons();
  fTimeline->invalidate();
  fRuler->invalidate();
}
void ArrangeScreen::setBpm(double v) {
  if (!fSong || std::fabs(v - fSong->bpm) < 1e-9) return;
  fSong->setBpm(v);
  songChanged(true);  // the engine takes the tempo with the scene (seamless reload while playing)
}
void ArrangeScreen::toggleTrack(int t, const char* key) {
  if (!fSong || t < 0 || t >= (int)fSong->tracks.size()) return;
  const song::Track& k = fSong->tracks[t];
  bool on = std::string(key) == "mute" ? !k.mute : !k.solo;
  fSong->setTrackFlag(t, key, on);
  fTimeline->invalidate();
  fHeaders->invalidate();
  refreshButtons();
  if (!fMixer->hidden()) fMixer->valuesChanged();
  reloadEngine();
}

bool ArrangeScreen::tick(double now) {
  ++stats.ticks;
  fEngine->poll();
  const bool pl = fEngine->playing();
  if (fSong && (pl || fWasPlaying)) {
    double b = fEngine->beat(now);
    if (!pl) b = fBeat;  // stopped: the playhead stays where it was heard last
    fBeat = b;
    fTimeline->playheadTo(b);
    fRuler->playheadTo(b);
    fOverview->playheadTo(b);
    fPiano->playheadTo(b);
    fClock->set(b, fSong->bpm);
    fLaunch.transport = pl;
    fLaunch.update(b);
    if (fMode == Mode::Clips) fClipsV->canvas()->beatTo(b);
    if (fDockOn) fDock->beatTo(b);
    if (fMode == Mode::Live) fLive->beatTo(b, pl);
    updateLiveValues(b);
    if (fRec.active) { if (pl) recStep(b); else recFinish(b); }
    // follow, page by page: one full redraw per page instead of a scroll every frame
    float x = float((b - fV.x0) * fV.ppb), w = timelineWidth();
    if (pl && follow && (x > w * 0.92f || x < 0)) {
      fV.x0 = b - w * 0.04 / fV.ppb;
      ++stats.follows;
      viewChanged();
    }
    if (!pl && fWasPlaying) { fPlayBtn->setOn(false); fPlayBtn->setText("▶ Play"); }
  }
  if (fWarpDone->exchange(0) > 0) reloadEngine();  // a warp render finished: the clip plays from it
  // meters: what the engine measured (30 a second is enough for the eye)
  if (fSong && now - fLastMeterT >= 1 / 30.0) {
    fLastMeterT = now;
    std::vector<std::pair<std::string, song::Meter>> m;
    std::vector<song::Meter> old = fMeters;
    bool changed = false;
    if (fEngine->meters(m)) {
      for (auto& e : fMeters) e = {};
      for (auto& [id, v] : m) { auto it = fTrackIndex.find(id); if (it != fTrackIndex.end()) fMeters[it->second] = v; }
      for (auto& [id, v] : m)
        if (id == "@master") {  // task WLP2: the Master row's level and its loudness map
          masterLv = std::max(v.l, v.r);
          if (pl && fBeat >= 0 && fBeat < 1e6) {
            size_t cell = (size_t)fBeat;
            if (masterMap.size() <= cell) masterMap.resize(cell + 1, 0);
            uint8_t q = (uint8_t)std::clamp(masterLv * 255.f, 0.f, 255.f);
            if (q > masterMap[cell]) {
              masterMap[cell] = q;
              float my = masterTop() - fV.y0 + 30, mx = float((cell - fV.x0) * fV.ppb);
              fTimeline->invalidate(SkRect::MakeXYWH(mx - 1, my, float(fV.ppb) + 2, fV.masterH - 30));
            }
          }
        }
      if (!fMixer->hidden()) fMixer->metersIn(m);
      changed = true;
    } else if (!pl) {  // fall to zero after a stop
      for (auto& e : fMeters) { if (e.l > 0 || e.r > 0) changed = true; e.l *= 0.6f; e.r *= 0.6f; if (e.l < 0.002f) e.l = 0; if (e.r < 0.002f) e.r = 0; }
    }
    if (!pl && !fMixer->hidden() && fMixer->metersIdle()) fMixerTail = true; else if (!pl) fMixerTail = false;
    if (changed) { ++stats.meterUpdates; fHeaders->metersChanged(old); }
    if (onMeters) onMeters(fBeat, pl, changed && !m.empty() ? &m : nullptr);  // task NGP: clip log, idle listening
  }
  fWasPlaying = pl;
  bool meterTail = false;
  for (auto& e : fMeters) if (e.l > 0 || e.r > 0) meterTail = true;
  if (pl || fEngine->loading() || meterTail || fReloadAgain || *fWarpPending > 0 || fMixerTail) return true;
  wakeAt(now + 0.25);  // a finished load that came between frames
  return false;
}

bool ArrangeScreen::key(const KeyEvent& e) {
  if (!e.down) return false;
  if (e.mods & kPrimary) {
    const bool sh = e.mods & kShift;
    switch (e.key) {
      case Key::Z: sh ? redo() : undo(); return true;
      case Key::Y: redo(); return true;
      case Key::S: save(); return true;
      case Key::D: duplicateSelection(); return true;
      case Key::E: splitAtPlayhead(); return true;
      case Key::J: glueSelection(); return true;
      case Key::C: copySelection(false); return true;
      case Key::X: copySelection(true); return true;
      case Key::V: paste(); return true;
      case Key::A: selectAll(); return true;
      default: return false;
    }
  }
  if (e.mods & kAlt) return false;
  switch (e.key) {
    case Key::Tab: setMode(fMode == Mode::Arrangement ? Mode::Clips : Mode::Arrangement); return true;
    case Key::Delete:
    case Key::Backspace: deleteSelection(); return true;
    case Key::Escape: setTool(Tool::Pointer); select({}, false); return true;
    case Key::C: setTool(tool == Tool::Scissors ? Tool::Pointer : Tool::Scissors); return true;
    case Key::W: setTool(tool == Tool::Warp ? Tool::Pointer : Tool::Warp); return true;  // task NGP7: the warp tool
    case Key::P:  // the selected MIDI clip in the piano roll (again: close it)
      if (fPiano->isOpen() && (sel.empty() || sel.count(fPiano->clipId))) { fPiano->close(); return true; }
      for (const std::string& id : sel) if (openPianoRoll(id)) return true;
      return false;
    case Key::Space: togglePlay(); return true;
    case Key::Home: locate(0); return true;
    case Key::L: toggleLoop(); return true;
    case Key::X: toggleMixer(); return true;
    case Key::Left:
    case Key::Right:
    case Key::Up:
    case Key::Down:
      if (!sel.empty() && fSong) {  // the selected clips: a grid step in time (Shift: 4), or a track up / down
        const double st = std::max(snapStep(), 0.25) * (e.mods & kShift ? 4 : 1);
        const int dt = e.key == Key::Up ? -1 : e.key == Key::Down ? 1 : 0;
        const double db = e.key == Key::Left ? -st : e.key == Key::Right ? st : 0;
        std::vector<song::Song::ClipMove> m;
        double lo = 1e300;
        for (const std::string& id : sel) { int a, b; if (fSong->findClip(id, a, b)) lo = std::min(lo, fSong->tracks[a].clips[b].start); }
        for (const std::string& id : sel) {
          int a, b;
          if (!fSong->findClip(id, a, b)) continue;
          int to = a + dt;
          while (to >= 0 && to < (int)fSong->tracks.size() && (fSong->tracks[to].hidden || fSong->tracks[to].bus)) to += dt;
          if (to < 0 || to >= (int)fSong->tracks.size()) to = a;
          m.push_back({id, fSong->tracks[a].clips[b].start + std::max(db, -lo), to});
        }
        if (fSong->moveClips(m, false, false)) edited();
        return true;
      }
      if (e.key == Key::Left) { scrollBy(-16 * 40 / fV.ppb / 16, 0); return true; }
      if (e.key == Key::Right) { scrollBy(16 * 40 / fV.ppb / 16, 0); return true; }
      return false;
    case Key::S:
      if (e.mods & kShift) { splitAtPlayhead(); return true; }
      return false;
    default: return false;
  }
}

// ============================================================================================ clock

void ArrClock::set(double beat, double bpm) {
  beat = std::max(0.0, beat);
  int bar = int(beat / 4) + 1, bt = int(std::fmod(beat, 4)) + 1, six = int(std::fmod(beat, 1) * 4) + 1;
  char a[32], t[32];
  std::snprintf(a, sizeof a, "%3d.%d.%d", bar, bt, six);
  double s = beat * 60 / std::max(1.0, bpm);
  std::snprintf(t, sizeof t, "%d:%04.1f", int(s / 60), std::fmod(s, 60));
  if (fBars != a || fTime != t) { fBars = a; fTime = t; invalidate(); }
}
void ArrClock::paint(SkCanvas* c, const Ctx& x) {
  c->drawRRect(SkRRect::MakeRectXY(bounds(), 4, 4), fillP(x.th.display));
  if (fBars.empty()) set(0, 120);
  textAt(c, x, fBars, 8, 17.5f, 13, x.th.ink, true);
  textAt(c, x, fTime, 96, 17.5f, 12, x.th.unit, true);
}

// ============================================================================================ timeline

sk_sp<SkPicture> ArrTimeline::picture(int ti, int ci, const Theme& th) {
  const song::Track& t = fS->fSong->tracks[ti];
  const song::Clip& c = t.clips[ci];
  char kb[96];
  std::snprintf(kb, sizeof kb, "|%.6f|%.6f|%d|%u|%zu|%.3f", c.len, c.off, int(t.mute || c.mute), (unsigned)t.color, c.notes.size(), fS->fSong->bpm);
  std::string k = c.id + kb;
  auto it = fPics.find(k);
  if (it != fPics.end()) return it->second;
  if (fPics.size() > 4000) fPics.clear();
  SkPictureRecorder rec;
  SkCanvas* pc = rec.beginRecording(SkRect::MakeWH((float)c.len, 1));
  SkColor ink = t.mute || c.mute ? withAlpha(th.lab, 0.55f) : mix(t.color, 0xffffffff, 0.35f);
  if (c.midi && !c.notes.empty()) {
    int lo = c.lo, hi = c.hi;
    if (hi - lo < 11) { int m = (lo + hi) / 2; lo = m - 6; hi = m + 6; }
    float rows = float(hi - lo + 1), h = 1 / rows;
    SkPaint p = fillP(ink);
    p.setAntiAlias(false);
    for (const song::Note& n : c.notes) {
      float y = (hi - n.p) * h;
      pc->drawRect(SkRect::MakeXYWH(std::max(0.f, n.s), y + h * 0.1f, std::max(0.02f, std::min(n.l, (float)c.len - n.s)), h * 0.8f), p);
    }
  } else if (!c.midi) {
    auto pk = fS->fSong->peaks.find(c.buf);
    if (pk != fS->fSong->peaks.end() && pk->second.n() > 0) {
      const song::Peaks& P = pk->second;
      const double secs = P.frames / P.sr, bpb = (secs / P.n()) * fS->fSong->bpm / 60.0;  // beats per bin
      const double startBin = c.off / bpb;
      SkPath path;
      int n0 = std::max(0, (int)std::floor(startBin)), n1 = std::min(P.n(), (int)std::ceil((c.off + c.len) / bpb));
      std::vector<SkPoint> lo;
      for (int i = n0; i < n1; ++i) {
        float x = float(i * bpb - c.off), hi = 0.5f - 0.48f * P.mm[2 * i + 1] / 32767.f;
        if (i == n0) path.moveTo(x, hi); else path.lineTo(x, hi);
        lo.push_back({x, 0.5f - 0.48f * P.mm[2 * i] / 32767.f});
      }
      for (auto it2 = lo.rbegin(); it2 != lo.rend(); ++it2) path.lineTo(*it2);
      path.close();
      pc->drawPath(path, fillP(ink));
    } else {  // no audio data in the file: a quiet hatch so the clip still reads as audio
      SkPaint p = lineP(withAlpha(ink, 0.25f), 0.02f);
      pc->drawLine(0, 0.5f, (float)c.len, 0.5f, p);
    }
  }
  auto pic = rec.finishRecordingAsPicture();
  ++picturesBuilt;
  fPics[k] = pic;
  return pic;
}

void ArrTimeline::paint(SkCanvas* c, const Ctx& x) {
  c->clipRect(bounds());  // the view paints only inside itself (its playhead, labels and grid run past the edges)
  const Theme& th = x.th;
  const ArrView& v = fS->fV;
  SkRect b = bounds();
  c->drawRect(b, fillP(th.bg));
  song::Song* S = fS->fSong.get();
  SkRect clip = c->getLocalClipBounds();
  const double b0 = beatAt(std::max(0.f, clip.left())), b1 = beatAt(clip.right());
  // rows
  if (S)
    for (size_t i = 0; i < S->tracks.size(); ++i) {
      float y = fS->fRowY[i] - v.y0, h = fS->rowHeight((int)i);
      if (S->tracks[i].hidden || y > clip.bottom() || y + h < clip.top()) continue;
      // task WLP2: the web's lanes: track rows a little lighter than the page, group rows tinted with the group colour
      if (S->tracks[i].bus) c->drawRect(SkRect::MakeXYWH(clip.left(), y, clip.width(), h), fillP(mix(S->tracks[i].color, 0xff17191c, 0.07f)));
      else c->drawRect(SkRect::MakeXYWH(clip.left(), y, clip.width(), h), fillP(0xff1e2023));
      if ((int)i == fS->selTrack) c->drawRect(SkRect::MakeXYWH(clip.left(), y, clip.width(), h), fillP(withAlpha(th.accent, 0.04f)));
    }
  // loop range
  if (S && S->loopOn) c->drawRect(SkRect::MakeLTRB(xOf(S->loopA), clip.top(), xOf(S->loopB), clip.bottom()), fillP(withAlpha(th.accent, 0.07f)));
  // grid: bar lines strong, beat/16th lines faint
  {
    double minor = gridStep(v.ppb, 10), major = std::max(4.0, gridStep(v.ppb, 48));
    SkPaint pm = lineP(withAlpha(th.line, 0.45f)), pM = lineP(withAlpha(th.line, 1.f));
    for (double g = std::floor(b0 / minor) * minor; g <= b1; g += minor) {
      float gx = std::floor(xOf(g)) + 0.5f;
      bool bar = std::fmod(g, major) == 0;
      c->drawLine(gx, clip.top(), gx, clip.bottom(), bar ? pM : pm);
    }
  }
  if (!S) {
    textAt(c, x, "Open a song: File > Open, drop a .421 here, or Cmd/Ctrl+O", 24, 40, 14, th.mut);
    return;
  }
  // clips, then each track's lanes
  clipsDrawn = 0;
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    const song::Track& t = S->tracks[i];
    if (t.hidden) continue;
    float y = fS->fRowY[i] - v.y0, h = fS->rowHeight((int)i);
    if (t.group && !(y > clip.bottom() || y + h < clip.top())) {
      // task WLP2: a group's row shows every track inside it as thin bars in that track's colour (the web's group lane)
      std::vector<size_t> kids;
      for (size_t j = i + 1; j < S->tracks.size() && S->tracks[j].depth > t.depth; ++j) if (!S->tracks[j].bus) kids.push_back(j);
      if (!kids.empty()) {
        const float step = std::min(8.f, (h - 8) / kids.size()), bh = std::max(2.f, step - 2);
        for (size_t q = 0; q < kids.size(); ++q) {
          const song::Track& k = S->tracks[kids[q]];
          const float by = y + 4 + q * step;
          for (const song::Clip& cl : k.clips) {
            if (cl.start + cl.len < b0 || cl.start > b1) continue;
            SkRect br = SkRect::MakeLTRB(xOf(cl.start) + 0.5f, by, xOf(cl.start + cl.len) - 0.5f, by + bh);
            c->drawRect(br, fillP(withAlpha(k.mute || cl.mute ? th.dis : k.color, 0.85f)));
          }
        }
      }
    }
    if (!(y > clip.bottom() || y + h < clip.top()))
      for (size_t j = 0; j < t.clips.size(); ++j) {
        const song::Clip& k = t.clips[j];
        if (k.start + k.len < b0 || k.start > b1) continue;
        drawClip(c, x, (int)i, (int)j, y, h);
      }
    for (size_t l = 0; l < t.lanes.size(); ++l) {
      float ly = fS->laneTop((int)i, (int)l) - v.y0;
      if (ly > clip.bottom() || ly + v.laneH < clip.top()) continue;
      drawLane(c, x, (int)i, (int)l, ly, v.laneH, b0, b1);
    }
  }
  // task WLP2: the Master lane: the loudness map (one bar per beat from the master's peaks while the song played)
  {
    float my = fS->masterTop() - v.y0 + 30, mh = v.masterH - 30;  // under the add-track row
    if (my < clip.bottom() && my + mh > clip.top()) {
      c->drawRect(SkRect::MakeLTRB(clip.left(), my, clip.right(), my + mh), fillP(0xff141618));
      const auto& mm = fS->masterMap;
      bool any = false;
      for (size_t q = (size_t)std::max(0.0, std::floor(b0)); q < mm.size() && q <= (size_t)std::max(0.0, b1); ++q) {
        if (!mm[q]) continue;
        any = true;
        float lv = mm[q] / 255.f, hh = (mh - 8) * std::min(1.f, lv);
        SkColor col = lv >= 0.99f ? 0xffff5a5a : mix(0xff3fcf8e, 0xff1f6e4b, std::min(1.f, lv * 1.2f));
        c->drawRect(SkRect::MakeLTRB(xOf((double)q) + 0.5f, my + mh / 2 - hh / 2, xOf((double)q + 1) - 0.5f, my + mh / 2 + hh / 2), fillP(col));
      }
      if (!any && mm.empty()) textAt(c, x, "Play the song to draw its map", std::max(clip.left(), 0.f) + 12, my + mh / 2 + 4, 11, withAlpha(th.mut, 0.6f));
      c->drawLine(clip.left(), std::floor(my) + 0.5f, clip.right(), std::floor(my) + 0.5f, lineP(0xff0f1012));
    }
  }
  // row lines
  SkPaint rl = lineP(withAlpha(th.line, 0.7f));
  for (size_t i = 1; i <= S->tracks.size(); ++i) {
    float y = std::floor(fS->fRowY[i] - v.y0) + 0.5f;
    if (y >= clip.top() - 1 && y <= clip.bottom() + 1) c->drawLine(clip.left(), y, clip.right(), y, rl);
  }
}

void ArrTimeline::paintOver(SkCanvas* c, const Ctx& x) {
  c->clipRect(bounds());  // the view paints only inside itself (its playhead, labels and grid run past the edges)
  if (!fS->fSong) return;
  if (fG == G::Marquee && !fBox.isEmpty()) {
    c->drawRect(fBox, fillP(withAlpha(x.th.accent, 0.12f)));
    c->drawRect(fBox.makeInset(0.5f, 0.5f), lineP(withAlpha(x.th.accent, 0.8f)));
  }
  if (fS->timelineOver) fS->timelineOver(c, bounds(), fS->fV.x0, fS->fV.ppb);
  float px = xOf(fS->fBeat);
  // task NPF: a paint that covers only part of the view (a meter or scrolling picture above it) draws the playhead where
  // the window last placed it; taking the new place here would make playheadTo skip the redraw of the rest of the line
  if (c->getLocalClipBounds().contains(bounds()) || fPlayX < -2) fPlayX = px; else px = fPlayX;
  if (px < -2 || px > bounds().width() + 2) return;
  c->drawRect(SkRect::MakeXYWH(std::round(px) - 0.75f, 0, 1.5f, bounds().height()), fillP(x.th.ink));
  // the live value line: each parameter lane's value where the playhead is
  song::Song* S = fS->fSong.get();
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    if (S->tracks[i].hidden) continue;
    for (size_t l = 0; l < S->tracks[i].lanes.size(); ++l) {
      auto it = fS->liveValues.find(S->tracks[i].id + "|" + S->tracks[i].lanes[l].key);
      if (it == fS->liveValues.end()) continue;
      float top = fS->laneTop((int)i, (int)l) - fS->fV.y0;
      c->drawCircle(px, laneY(it->second, top, fS->fV.laneH), 3, fillP(x.th.ink));
    }
  }
}

void ArrTimeline::playheadTo(double beat) {
  float px = xOf(beat);
  if (std::fabs(px - fPlayX) < 0.25f) return;
  float h = bounds().height();
  if (fPlayX > -3) invalidate(SkRect::MakeXYWH(std::round(fPlayX) - 4, 0, 8, h));
  invalidate(SkRect::MakeXYWH(std::round(px) - 4, 0, 8, h));
  fPlayX = px;
  ++fS->stats.playheadMoves;
}

bool ArrTimeline::scroll(const ScrollEvent& e, SkPoint p) {
  if (e.mods & (kCtrl | kCmd)) { fS->zoomAt(std::exp(-e.dy * 0.01), p.x()); return true; }
  float dx = e.dx, dy = e.dy;
  if (e.mods & kShift && dx == 0) { dx = dy; dy = 0; }
  fS->scrollBy(-dx / fS->fV.ppb, -dy);
  return true;
}

// ============================================================================================ headers

// task WLP2: the web app's header grid (74 pt rows): picture box, name, M S record, meter on the right edge;
// volume + pan boxes in the middle row; e R automation lanes in the bottom row
float ArrHeaders::contentX(int t) const { return fS->fSong->tracks[t].depth * 14.f + 22; }
SkRect ArrHeaders::buttonRect(int t, int which) const {
  float y = fS->fRowY[t] - fS->fV.y0;
  float w = bounds().width(), cx = contentX(t);
  if (which <= 2) return SkRect::MakeXYWH(w - 70 + which * 17, y + 5, 14, 15);
  static const float bx[4] = {1, 17, 35, 53}, bw[4] = {13, 14, 14, 32};
  return SkRect::MakeXYWH(cx + bx[which - 3], y + 47, bw[which - 3], 15);
}
SkRect ArrHeaders::volRect(int t) const {
  float y = fS->fRowY[t] - fS->fV.y0;
  return SkRect::MakeLTRB(contentX(t) + 38, y + 28, bounds().width() - 76, y + 43);
}
SkRect ArrHeaders::iconRect(int t) const {
  float y = fS->fRowY[t] - fS->fV.y0;
  return SkRect::MakeXYWH(contentX(t), y + 5, 34, 38);
}
SkRect ArrHeaders::masterRect(int which) const {
  float y0 = fS->masterTop() - fS->fV.y0, w = bounds().width(), y = y0 + 30, h = fS->fV.masterH - 30;
  switch (which) {
    case 0: return SkRect::MakeXYWH(0, y, w, h);
    case 5: return SkRect::MakeXYWH(0, y0, w, 30);
    case 6: return SkRect::MakeXYWH(26, y0 + 7, 62, 17);
    case 7: return SkRect::MakeXYWH(94, y0 + 7, 86, 17);
    case 1: return SkRect::MakeLTRB(26, y + 22, w - 22, y + 36);
    default: { static const float bx[3] = {26, 78, 132}, bw[3] = {48, 50, 56}; return SkRect::MakeXYWH(bx[which - 2], y + 41, bw[which - 2], 16); }
  }
}
SkRect ArrHeaders::meterRect(int t) const {
  float y = fS->fRowY[t] - fS->fV.y0, h = fS->rowHeight(t);
  return SkRect::MakeXYWH(bounds().width() - 17, y + 5, 12, std::max(0.f, h - 12));
}

void ArrHeaders::metersChanged(const std::vector<song::Meter>& old) {
  const auto& now = fS->fMeters;
  if (fMeters.size() != now.size()) placeMeters();
  auto k = [](float v) { float db = v > 1e-5f ? 20 * std::log10(v) : -90; return std::clamp((db + 54) / 54, 0.f, 1.f); };
  // task NPF: meters the open Mixer covers are not touched (they would only redraw the Mixer over them)
  const bool mixerUp = fS->fMixer && !fS->fMixer->hidden();
  const SkRect mr = mixerUp ? fS->fMixer->winRect() : SkRect::MakeEmpty();
  for (size_t i = 0; i < now.size() && i < fMeters.size(); ++i) {
    if (mixerUp && mr.contains(fMeters[i]->winRect())) continue;
    song::Meter o = i < old.size() ? old[i] : song::Meter{};
    if (std::fabs(o.l - now[i].l) > 1e-4f || std::fabs(o.r - now[i].r) > 1e-4f) fMeters[i]->setLevel(k(now[i].l), k(now[i].r));
  }
}

void ArrHeaders::placeMeters() {
  const size_t n = fS->fSong ? fS->fSong->tracks.size() : 0;
  if (fMeters.size() != n) {
    clearChildren();
    fMeters.clear();
    for (size_t i = 0; i < n; ++i) {
      MeterView* m = add<MeterView>(MeterView::StereoBar, 12, 30);
      YGNodeStyleSetPositionType(m->node(), YGPositionTypeAbsolute);
      fMeters.push_back(m);
    }
  }
  for (size_t i = 0; i < n; ++i) {
    SkRect r = meterRect((int)i);
    YGNodeStyleSetPosition(fMeters[i]->node(), YGEdgeLeft, r.left());
    YGNodeStyleSetPosition(fMeters[i]->node(), YGEdgeTop, r.top());
    fMeters[i]->height(r.height());
  }
  relayout();
}

bool ArrHeaders::scroll(const ScrollEvent& e, SkPoint) { fS->scrollBy(0, -e.dy); return true; }

// ============================================================================================ ruler

void ArrRuler::paint(SkCanvas* c, const Ctx& x) {
  c->clipRect(bounds());  // the view paints only inside itself (its playhead, labels and grid run past the edges)
  const Theme& th = x.th;
  const ArrView& v = fS->fV;
  SkRect b = bounds();
  c->drawRect(b, fillP(th.panel2));
  song::Song* S = fS->fSong.get();
  auto xOf = [&](double beat) { return float((beat - v.x0) * v.ppb); };
  SkRect clip = c->getLocalClipBounds();
  const double b0 = v.x0 + clip.left() / v.ppb, b1 = v.x0 + clip.right() / v.ppb;
  // sections (top half)
  if (S)
    for (const song::Section& s : S->sections) {
      if (s.start + s.len < b0 || s.start > b1) continue;
      SkRect r = SkRect::MakeLTRB(xOf(s.start) + 0.5f, 2, xOf(s.start + s.len) - 0.5f, 17);
      c->drawRRect(SkRRect::MakeRectXY(r, 3, 3), fillP(withAlpha(s.color, 0.32f)));
      c->drawRect(SkRect::MakeLTRB(r.left(), r.top(), r.left() + 2, r.bottom()), fillP(s.color));
      if (r.width() > 20) {
        c->save();
        c->clipRect(r.makeInset(3, 0));
        textAt(c, x, s.name, r.left() + 6, 13.5f, 10.5f, th.ink, false, true);
        c->restore();
      }
    }
  // loop range
  if (S && S->loopOn) c->drawRect(SkRect::MakeLTRB(xOf(S->loopA), 20, xOf(S->loopB), 24), fillP(th.accent));
  // bar numbers
  double step = std::max(4.0, gridStep(v.ppb, 44));
  if (std::fmod(step, 4) != 0) step = 4;
  for (double g = std::floor(b0 / step) * step; g <= b1; g += step) {
    float gx = std::floor(xOf(g)) + 0.5f;
    c->drawLine(gx, 24, gx, b.height(), lineP(th.lab));
    textAt(c, x, std::to_string(int(g / 4) + 1), gx + 3, 34, 10.5f, th.lab, true);
  }
  double minor = gridStep(v.ppb, 8);
  if (minor < step)
    for (double g = std::floor(b0 / minor) * minor; g <= b1; g += minor) {
      float gx = std::floor(xOf(g)) + 0.5f;
      c->drawLine(gx, b.height() - 4, gx, b.height(), lineP(th.mut));
    }
  c->drawLine(0, b.height() - 0.5f, b.width(), b.height() - 0.5f, lineP(th.line));
}

void ArrRuler::paintOver(SkCanvas* c, const Ctx& x) {
  c->clipRect(bounds());  // the view paints only inside itself (its playhead, labels and grid run past the edges)
  if (!fS->fSong) return;
  float px = float((fS->fBeat - fS->fV.x0) * fS->fV.ppb);
  // task NPF (as the timeline): a paint that covers only part of the view (a meter or scrolling picture above it) draws the playhead where
  // the window last placed it; taking the new place here would make playheadTo skip the redraw of the rest of the line
  if (c->getLocalClipBounds().contains(bounds()) || fPlayX < -2) fPlayX = px; else px = fPlayX;
  SkPath tri;
  tri.moveTo(px - 5, 24);
  tri.lineTo(px + 5, 24);
  tri.lineTo(px, 31);
  tri.close();
  c->drawPath(tri, fillP(x.th.ink));
  c->drawRect(SkRect::MakeXYWH(std::round(px) - 0.75f, 31, 1.5f, bounds().height() - 31), fillP(x.th.ink));
}

void ArrRuler::playheadTo(double beat) {
  float px = float((beat - fS->fV.x0) * fS->fV.ppb);
  if (std::fabs(px - fPlayX) < 0.25f) return;
  if (fPlayX > -8) invalidate(SkRect::MakeLTRB(fPlayX - 7, 22, fPlayX + 7, bounds().height()));
  invalidate(SkRect::MakeLTRB(px - 7, 22, px + 7, bounds().height()));
  fPlayX = px;
}

bool ArrRuler::scroll(const ScrollEvent& e, SkPoint p) {
  // over the ruler the wheel zooms (as in the page)
  float d = std::fabs(e.dy) > std::fabs(e.dx) ? e.dy : 0;
  if (d == 0) { fS->scrollBy(-e.dx / fS->fV.ppb, 0); return true; }
  fS->zoomAt(std::exp(-d * 0.01), p.x());
  return true;
}

// ============================================================================================ overview

float ArrOverview::xOf(double b) const {
  double total = fS->fSong ? fS->fSong->endBeat + 4 : 64;
  return float(b / total * (bounds().width() - 8) + 4);
}
double ArrOverview::beatAt(float x) const {
  double total = fS->fSong ? fS->fSong->endBeat + 4 : 64;
  return (x - 4) / (bounds().width() - 8) * total;
}

void ArrOverview::paint(SkCanvas* c, const Ctx& x) {
  c->clipRect(bounds());  // the view paints only inside itself (its playhead, labels and grid run past the edges)
  const Theme& th = x.th;
  SkRect b = bounds();
  c->drawRect(b, fillP(th.chrome));
  song::Song* S = fS->fSong.get();
  if (!S) return;
  if (!fPic || fPicW != b.width()) {  // the whole song, drawn once per song / width
    SkPictureRecorder rec;
    SkCanvas* pc = rec.beginRecording(b);
    for (const song::Section& s : S->sections)
      pc->drawRect(SkRect::MakeLTRB(xOf(s.start), 2, xOf(s.start + s.len) - 1, 7), fillP(withAlpha(s.color, 0.8f)));
    int rows = 0;
    for (const song::Track& t : S->tracks) if (!t.bus) ++rows;
    float rh = std::max(0.6f, (b.height() - 11) / std::max(1, rows)), y = 9;
    for (const song::Track& t : S->tracks) {
      if (t.bus) continue;
      for (const song::Clip& k : t.clips)
        pc->drawRect(SkRect::MakeLTRB(xOf(k.start), y, std::max(xOf(k.start) + 1, xOf(k.start + k.len) - 0.5f), y + std::max(0.6f, rh - 0.3f)),
                     fillP(withAlpha(t.mute ? th.dis : t.color, 0.85f)));
      y += rh;
    }
    fPic = rec.finishRecordingAsPicture();
    fPicW = b.width();
  }
  c->drawPicture(fPic);
  // the visible part
  double vb0 = fS->fV.x0, vb1 = vb0 + fS->timelineWidth() / fS->fV.ppb;
  SkRect vr = SkRect::MakeLTRB(xOf(vb0), 1, std::max(xOf(vb0) + 3, xOf(vb1)), b.height() - 1);
  c->drawRect(vr, fillP(withAlpha(th.ink, 0.08f)));
  SkPaint st = lineP(withAlpha(th.ink, 0.55f));
  c->drawRect(vr.makeInset(0.5f, 0.5f), st);
  float px = xOf(fS->fBeat);
  // task NPF (as the timeline): a paint that covers only part of the view (a meter or scrolling picture above it) draws the playhead where
  // the window last placed it; taking the new place here would make playheadTo skip the redraw of the rest of the line
  if (c->getLocalClipBounds().contains(bounds()) || fPlayX < -2) fPlayX = px; else px = fPlayX;
  c->drawRect(SkRect::MakeXYWH(px - 0.5f, 0, 1, b.height()), fillP(th.ink));
}

void ArrOverview::playheadTo(double beat) {
  float px = xOf(beat);
  if (std::fabs(px - fPlayX) < 0.5f) return;
  invalidate(SkRect::MakeXYWH(fPlayX - 2, 0, 4, bounds().height()));
  invalidate(SkRect::MakeXYWH(px - 2, 0, 4, bounds().height()));
  fPlayX = px;
}

bool ArrOverview::pointer(const PointerEvent& e, SkPoint p) {
  if (!fS->fSong) return false;
  if (e.kind == PointerEvent::Down) fDrag = true;
  if (e.kind == PointerEvent::Up) { fDrag = false; return true; }
  if (fDrag && (e.kind == PointerEvent::Down || e.kind == PointerEvent::Move)) {
    double w = fS->timelineWidth() / fS->fV.ppb;
    fS->fV.x0 = beatAt(p.x()) - w / 2;
    fS->viewChanged();
    return true;
  }
  return false;
}

}  // namespace fn::ui
