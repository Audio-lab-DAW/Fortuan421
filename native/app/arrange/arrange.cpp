// Fortuan Native (task NUI stage 6): the arrangement screen (see arrange.h).
#include "arrange/arrange.h"
#include "arrange/warp_bar.h"
#include "pianoroll/piano_roll.h"
#include "arrange/draw_util.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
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
  buildTopBar();  // task WLP: the page's tab bar (frame_bars.cpp)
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
  fWarpBar = add<WarpBar>(this);  // task WLP: the warp view's round bar under the clip
  char d[64];
  std::snprintf(d, sizeof d, "fortuan-native-%d", (int)std::chrono::steady_clock::now().time_since_epoch().count() % 100000);
  fWorkDir = (std::filesystem::temp_directory_path() / d).string();
  fStatus->setText("Sound: " + fEngine->name());
  fMixer = add<MixerPanel>(this);  // last child: floats over the body
  fMixer->setHidden(true);
  buildBottom();  // task WLP: the transport bar and the Map (AppCore puts them under the devices dock)
}

void ArrangeScreen::toggleMixer() {
  fMixer->open(fMixer->hidden());
  fMixerBtn->setOn(!fMixer->hidden());
}

bool ArrangeScreen::undoRedo(bool r) { return r ? redo() : undo(); }

void ArrangeScreen::soundChanged(bool reload) {
  fHeaders->invalidate();
  if (reload) reloadEngine();
  else pushAuto();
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
  float h = collapsed ? 24.f : fSong->tracks[t].bus ? fV.groupH : fV.rowH;  // task WLP2: collapse = thin rows
  if (!hdrShow[HdrButtons] && h > 60) h -= 19;  // task WLP: no button row under the volume: shorter tracks
  if (!collapsed) h = std::round(h * fTrackScale);
  if (fWarpBar && t == fWarpBar->track()) return std::max(h, 180.f);  // task WLP: the warp view's clip grows tall (the page's wzTall)
  if (autoZoom && t == selTrack) return collapsed ? fV.rowH : std::max(h, std::min(220.f, h * 2.6f));
  return h;
}
void ArrangeScreen::setCollapsed(bool on) {
  if (collapsed == on) return;
  collapsed = on;
  updateRows();
  viewChanged();
}
void ArrangeScreen::setHdr(int part, bool on) {
  if (part < 0 || part >= HdrCount || hdrShow[part] == on) return;
  hdrShow[part] = on;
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
  syncLiveTracks();
  if (onSelTrack) onSelTrack(t);
}

void ArrangeScreen::syncLiveTracks() {
  if (!fSong) return;
  std::vector<std::string> ids;
  if (selTrack >= 0 && selTrack < (int)fSong->tracks.size()) ids.push_back(fSong->tracks[selTrack].id);
  if (fTrackIndex.count(armTrack)) ids.push_back(armTrack);
  int ti, ci;
  if (fPiano && fPiano->isOpen() && fSong->findClip(fPiano->clipId, ti, ci)) ids.push_back(fSong->tracks[ti].id);
  if (moreLive) moreLive(ids);
  fEngine->liveTracks(std::move(ids));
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
  if (fMap) fMap->songChanged();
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
  else pushAuto();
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
  syncLiveTracks();  // before the scene, so the first load already knows them
  std::string scene = fSong->sceneJson(48000, fWorkDir + "/audio");
  { auto l = fSong->sendLinks(); fLinks = {l.begin(), l.end()}; }
  fStatus->setText(fEngine->name() + ": loading…");
  ++stats.loads;
  fEngine->load(scene, fWorkDir, [this](bool ok, std::string res) {
    stats.loadOk = ok;
    stats.lastLoad = res;
    if (fSong) { fEngine->setLoop(fSong->loopOn, fSong->loopA, fSong->loopB); pushAuto(true); if (fMode == Mode::Live) fLive->activate(); }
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
  if (fWarpBar) fWarpBar->place();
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
  if (beats != 0 && playing() && follow) { fUserScrollT = now(); if (!followResume) fFollowHeld = true; }
  fV.x0 += beats;
  fV.y0 += dy;
  viewChanged();
}

void ArrangeScreen::zoomAt(double f, float x) {
  if (playing() && follow) { fUserScrollT = now(); if (!followResume) fFollowHeld = true; }
  double b = fV.x0 + x / fV.ppb;
  fV.ppb = std::clamp(fV.ppb * f, 0.5, 400.0);
  fV.x0 = b - x / fV.ppb;
  viewChanged();
}

double ArrangeScreen::wheelZoom(float dy) const { return std::exp((wheel.invert ? dy : -dy) * 0.01 * wheel.speed); }
void ArrangeScreen::setTrackScale(float k) {
  k = std::clamp(k, 1.f, 3.f);
  if (k == fTrackScale) return;
  fTrackScale = k;
  updateRows();
  fTimeline->dropPictures();
  viewChanged();
}

void ArrangeScreen::togglePlay() { playing() ? stop() : play(fCursor); }
void ArrangeScreen::play(double beat) {
  if (!fSong) return;
  const bool was = playing();
  syncLiveTracks();
  const double cin = !was && countIn ? countIn() : 0;  // task NGP6: the count-in (ms of head start; 0 = none)
  if (cin > 0) fEngine->playIn(beat, cin); else fEngine->play(beat);
  if (!was && fMode == Mode::Clips) fLaunch.silenceOthers(beat);   // clip-only play: the song's own clips stay quiet
  fPlayBtn->setOn(true);
  fPlayBtn->setText("❚❚ Stop");
  frameStateChanged();
  wake();
}
void ArrangeScreen::stop() {
  fEngine->stop();
  fPlayBtn->setOn(false);
  fPlayBtn->setText("▶ Play");
  frameStateChanged();
  wake();
}
void ArrangeScreen::locate(double b) {
  fCursor = std::max(0.0, b);
  if (playing()) fEngine->play(fCursor);
  else { fBeat = fCursor; fTimeline->playheadTo(fBeat); fRuler->playheadTo(fBeat); fOverview->playheadTo(fBeat); fClock->set(fBeat, fSong ? fSong->bpm : 120); }
  wake();
}
void ArrangeScreen::setFollow(bool on, const std::string& mode) {
  follow = on;
  if (!mode.empty()) followMode = mode;
  fUserScrollT = -1e9;
  fFollowHeld = false;
  fStayX = float((fBeat - fV.x0) * fV.ppb);
  frameStateChanged();
  if (onFollowChanged) onFollowChanged();
  wake();
}
void ArrangeScreen::playheadLookChanged() {
  fTimeline->overlayMoved();
  fRuler->overlayMoved();
  wake();
}
void ArrangeScreen::jumpToPlayhead() {
  fV.x0 = std::max(0.0, fBeat - timelineWidth() * (followMode == "center" ? 0.5 : 0.1) / fV.ppb);
  fUserScrollT = -1e9;
  fFollowHeld = false;
  viewChanged();
}
void ArrangeScreen::followMenu(SkPoint at) {
  if (!window()) return;
  std::vector<MenuItem> items;
  MenuItem head; head.label = "Follow the playhead"; head.disabled = true; items.push_back(head);
  auto mode = [&](const char* label, const char* m) {
    MenuItem i; i.label = label; i.check = true; i.checked = follow && followMode == m;
    std::string mm = m;
    i.run = [this, mm] { setFollow(true, mm); };
    items.push_back(i);
  };
  mode("Keep centred", "center");
  mode("Stay in place", "stay");
  mode("Look ahead", "lead");
  mode("Page by page", "page");
  mode("Push at the edge", "edge");
  MenuItem off; off.label = "Don't follow"; off.check = true; off.checked = !follow; off.run = [this] { setFollow(false); }; items.push_back(off);
  MenuItem sep; sep.label = "-"; items.push_back(sep);
  MenuItem res; res.label = "Follow again after 3 s"; res.check = true; res.checked = followResume;
  res.run = [this] { followResume = !followResume; fFollowHeld = false; if (onFollowChanged) onFollowChanged(); };
  items.push_back(res);
  MenuItem jump; jump.label = "Jump to playhead"; jump.run = [this] { jumpToPlayhead(); }; items.push_back(jump);
  if (onPlayheadLook) { MenuItem look; look.label = "Playhead look…"; look.run = [this] { onPlayheadLook(); }; items.push_back(look); }
  openMenu(*window(), items, at);
}
void ArrangeScreen::grabPlayhead(double b, bool free) {
  fPhWas = playing();
  if (fPhWas) stop();
  fPhHeld = true;
  dragPlayhead(b, free);
}
void ArrangeScreen::dragPlayhead(double b, bool free) { locate(std::max(0.0, snapBeat(b, free))); }
void ArrangeScreen::dropPlayhead() {
  if (!fPhHeld) return;
  fPhHeld = false;
  if (fPhWas) play(fCursor);
  fPhWas = false;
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
    // task SPB: the numbers (clock, the lanes' values in the headers) go with the meters, 30 a second: the frames between
    // only move the playhead
    const bool numbers = !pl || now - fLastMeterT >= 1 / 30.0;
    if (numbers) fClock->set(b, fSong->bpm);
    fLaunch.transport = pl;
    fLaunch.update(b);
    if (fMode == Mode::Clips) fClipsV->canvas()->beatTo(b);
    if (fDockOn) fDock->beatTo(b);
    if (fMode == Mode::Live) fLive->beatTo(b, pl);
    updateLiveValues(b, numbers);
    if (fRec.active && fRec.letGo > 0 && now >= fRec.letGo) {  // a wheel step over a knob: let go
      fRec.letGo = 0;
      fRec.held = false;
      if (autoRec == AutoRec::Touch) recFinish(b);
    }
    if (fRec.active) { if (pl) recStep(b); else recFinish(b); }
    // follow (the web app's five ways). "page" is one full redraw per page; the others scroll every frame while playing
    float x = float((b - fV.x0) * fV.ppb), w = timelineWidth();
    if (pl && !fWasPlaying) { fStayX = std::clamp(x, w * 0.1f, w * 0.9f); fFollowHeld = false; }
    const bool waiting = fFollowHeld || (now - fUserScrollT < 3.0) || fPhHeld;
    if (pl && follow && !waiting && w > 0) {
      double want = fV.x0;
      if (followMode == "center") want = b - w * 0.5 / fV.ppb;
      else if (followMode == "lead") want = b - w * 0.25 / fV.ppb;
      else if (followMode == "stay") want = b - (fStayX < 0 ? w * 0.25f : fStayX) / fV.ppb;
      else if (followMode == "edge") { if (x > w * 0.85f) want = b - w * 0.85 / fV.ppb; else if (x < 0) want = b - w * 0.1 / fV.ppb; }
      else if (x > w * 0.92f || x < 0) want = b - w * 0.04 / fV.ppb;  // page
      want = std::max(0.0, want);
      if (std::fabs((want - fV.x0) * fV.ppb) >= 0.5) {
        fV.x0 = want;
        ++stats.follows;
        viewChanged();
      }
    }
    if (!pl && fWasPlaying) { fPlayBtn->setOn(false); fPlayBtn->setText("▶ Play"); frameStateChanged(); }
  }
  if (fWarpDone->exchange(0) > 0) reloadEngine();  // a warp render finished: the clip plays from it
  // meters: what the engine measured (30 a second is enough for the eye)
  if (fSong && now - fLastMeterT >= 1 / 30.0) {
    fLastMeterT = now;
    syncLiveTracks();
    std::vector<std::pair<std::string, song::Meter>> m;
    std::vector<song::Meter> old = fMeters;
    bool changed = false;
    if (fEngine->meters(m)) {
      for (auto& e : fMeters) e = {};
      for (auto& [id, v] : m) { auto it = fTrackIndex.find(id); if (it != fTrackIndex.end()) fMeters[it->second] = v; }
      for (auto& [id, v] : m)
        if (id == "@master") {  // task WLP2: the Master row's level and its loudness map
          if (fMap) fMap->master(v);  // task WLP: the Map's pictures and levels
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
    // task WLP: the meter lines carry frames (scopes) while the Mixer or the Map's pictures show them
    const bool wantScopes = !fMixer->hidden() || (pl && fMap && fMap->wantsScopes());
    if (fEngine->scopesOn != wantScopes) fEngine->scopes(wantScopes);
    if (!pl && !fMixer->hidden() && fMixer->metersIdle()) fMixerTail = true; else if (!pl) fMixerTail = false;
    if (changed) { ++stats.meterUpdates; fHeaders->metersChanged(old); }
    if (onMeters) onMeters(fBeat, pl, changed && !m.empty() ? &m : nullptr);  // task NGP: clip log, idle listening
  }
  fWasPlaying = pl;
  bool meterTail = false;
  for (auto& e : fMeters) if (e.l > 0 || e.r > 0) meterTail = true;
  if (pl || fEngine->loading() || meterTail || fReloadAgain || *fWarpPending > 0 || fMixerTail) return true;
  if (mapRendering) return true;  // task WLP: the map's offline render answers through poll()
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
  useOverlay();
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
}

void ArrTimeline::paintOverlay(SkCanvas* c, const Ctx& x) {
  if (!fS->fSong) return;
  const float px = LinePos::snap(this, xOf(fS->fBeat));
  if (px < -4 || px > bounds().width() + 4) return;
  drawPlayheadLine(c, this, fS, px, 0, bounds().height());  // task PHL: the chosen look (default a hairline)
  // the live value line: each parameter lane's value where the playhead is
  song::Song* S = fS->fSong.get();
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    if (S->tracks[i].hidden) continue;
    for (size_t l = 0; l < S->tracks[i].lanes.size(); ++l) {
      const float ly = fS->laneTop((int)i, (int)l) - fS->fV.y0;
      if (ly > bounds().height() || ly + fS->fV.laneH < 0) continue;
      auto it = fS->liveValues.find(S->tracks[i].id + "|" + S->tracks[i].lanes[l].key);
      if (it == fS->liveValues.end()) continue;
      float top = fS->laneTop((int)i, (int)l) - fS->fV.y0;
      c->drawCircle(px, laneY(it->second, top, fS->fV.laneH), 3, fillP(x.th.ink));
    }
  }
}

void ArrTimeline::playheadTo(double beat) {
  if (!fPlay.moved(this, (beat - fS->fV.x0) * fS->fV.ppb, -4, bounds().width() + 4)) return;
  overlayMoved();
  ++fS->stats.playheadMoves;
}

bool ArrTimeline::scroll(const ScrollEvent& e, SkPoint p) {
  const ArrangeScreen::WheelKeys& w = fS->wheel;
  if (e.pinch) { if (w.pinch) fS->zoomAt(std::exp(-e.dy * 0.01 * w.speed), p.x()); return true; }
  uint32_t m = e.mods;
  if (m & kCmd) m = (m & ~(uint32_t)kCmd) | kCtrl;
  float dx = e.dx, dy = e.dy;
  if (dy == 0 && (m & kShift)) dy = dx;  // the Mac turns a wheel sideways by itself while Shift is held
  if (m && m == w.zoom) { fS->zoomAt(fS->wheelZoom(dy), p.x()); return true; }
  if (m && m == w.height) {  // the track under the pointer stays there
    const float y = fS->fV.y0 + p.y(), was = fS->trackScale();
    fS->setTrackScale(was * (float)fS->wheelZoom(dy));
    if (fS->trackScale() != was) fS->scrollBy(0, y * (fS->trackScale() / was - 1));
    return true;
  }
  dy = e.dy;
  if (m && m == w.side && dx == 0) { dx = dy; dy = 0; }
  fS->scrollBy(-dx / fS->fV.ppb, -dy);
  return true;
}

// ============================================================================================ headers

// task WLP2: the web app's header grid (74 pt rows): picture box, name, M S record, meter on the right edge;
// volume + pan boxes in the middle row; e R automation lanes in the bottom row
float ArrHeaders::contentX(int t) const { return fS->fSong->tracks[t].depth * 14.f + 22; }
// a part the Controls menu hides sits far outside the headers: it is neither seen nor hit
static constexpr float kHdrAway = -4000;
SkRect ArrHeaders::buttonRect(int t, int which) const {
  float y = fS->fRowY[t] - fS->fV.y0;
  float w = bounds().width(), cx = contentX(t);
  if (which <= 2) return SkRect::MakeXYWH(w - 70 + which * 17, y + 5, 14, 15);
  static const float bx[4] = {1, 17, 35, 53}, bw[4] = {13, 14, 14, 32};
  if (!fS->hdrShow[ArrangeScreen::HdrButtons]) cx = kHdrAway;
  return SkRect::MakeXYWH(cx + bx[which - 3], y + 47, bw[which - 3], 15);
}
SkRect ArrHeaders::volRect(int t) const {
  float y = fS->fRowY[t] - fS->fV.y0;
  if (!fS->hdrShow[ArrangeScreen::HdrVolume]) return SkRect::MakeXYWH(kHdrAway, y + 28, 80, 15);
  return SkRect::MakeLTRB(contentX(t) + (fS->hdrShow[ArrangeScreen::HdrPicture] ? 38 : 2), y + 28,
                          bounds().width() - (fS->hdrShow[ArrangeScreen::HdrPan] ? 76 : 21), y + 43);
}
SkRect ArrHeaders::iconRect(int t) const {
  float y = fS->fRowY[t] - fS->fV.y0;
  return SkRect::MakeXYWH(fS->hdrShow[ArrangeScreen::HdrPicture] ? contentX(t) : kHdrAway, y + 5, 34, 38);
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
  useOverlay();
  // the web app's Logic-style ruler (task LGL / LGF): the top half is the loop bar (bar numbers on it; the loop is one
  // solid band over it, blue with a light outline, faint diagonal lines over the rest while looping is on); the lower
  // half is the time (m:ss, ticks from its bottom edge, the playhead's marker sits here); under it each section as a line
  c->clipRect(bounds());  // the view paints only inside itself (its playhead, labels and grid run past the edges)
  const ArrView& v = fS->fV;
  SkRect b = bounds();
  c->drawRect(SkRect::MakeLTRB(0, 0, b.width(), kRowA), fillP(0xff1e2024));
  c->drawRect(SkRect::MakeLTRB(0, kRowA, b.width(), b.height()), fillP(0xff17191c));
  // a subtle dark line between the loop bar and the time bar, as in Logic
  c->drawLine(0, kRowA - 0.5f, b.width(), kRowA - 0.5f, lineP(SkColorSetARGB(97, 0, 0, 0)));
  c->drawLine(0, kRowA + 0.5f, b.width(), kRowA + 0.5f, lineP(SkColorSetARGB(9, 255, 255, 255)));
  song::Song* S = fS->fSong.get();
  auto xOf = [&](double beat) { return float((beat - v.x0) * v.ppb); };
  SkRect clip = c->getLocalClipBounds();
  const double b0 = v.x0 + clip.left() / v.ppb - 1, b1 = v.x0 + clip.right() / v.ppb + 1;
  const float songX = xOf(0);
  // the loop band
  float lx1 = 0, lx2 = 0;
  const bool hasLoop = S && S->loopB > S->loopA;
  if (hasLoop) { lx1 = xOf(S->loopA); lx2 = xOf(S->loopB); }
  const bool on = hasLoop && S->loopOn;
  auto hatch = [&](float xa, float xb) {  // faded diagonal lines (only while looping is on)
    xa = std::max(xa, songX);
    if (xb <= xa) return;
    double st = 1;
    while (st * v.ppb > 20 && st > 1 / 16.0) st /= 2;
    while (st * v.ppb < 10) st *= 2;
    const float pp = float(st * v.ppb), hw = pp * 0.19f, bh = kRowA - 1;
    c->save();
    c->clipRect(SkRect::MakeLTRB(xa, 0, xb, bh));
    SkPath path;
    const double g0 = std::floor((v.x0 + xa / v.ppb) / st) * st, g1 = v.x0 + (xb + bh) / v.ppb;
    int n = 0;
    for (double g = g0; g <= g1 && n < 4000; g += st, ++n) {
      const float gx = xOf(g);
      path.moveTo(gx - hw, 0);
      path.lineTo(gx + hw, 0);
      path.lineTo(gx + hw - bh, bh);
      path.lineTo(gx - hw - bh, bh);
      path.close();
    }
    SkPaint hp = fillP(SkColorSetARGB(13, 255, 255, 255));
    hp.setAntiAlias(true);
    c->drawPath(path, hp);
    c->restore();
  };
  if (on) { hatch(0, std::min(b.width(), lx1)); hatch(std::max(0.f, lx2), b.width()); }
  if (hasLoop && lx2 > 0 && lx1 < b.width()) {
    SkRect band = SkRect::MakeLTRB(lx1, 0, lx2, kRowA - 1);
    if (on) {
      c->drawRect(band, fillP(SkColorSetARGB(235, 31, 64, 112)));
      SkPaint e = lineP(SkColorSetARGB(210, 130, 190, 255));
      c->drawRect(band.makeInset(0.5f, 0.5f), e);
    } else {
      c->drawRect(band, fillP(SkColorSetARGB(87, 150, 153, 162)));
    }
    // handles: a slightly darker strip inside each end, stronger under the mouse
    for (int k = 0; k < 2; ++k) {
      const bool big = fHover == (k == 0 ? 1 : 2);
      const float hw = big ? 5 : 3, ex = k == 0 ? lx1 : lx2;
      c->drawRect(k == 0 ? SkRect::MakeXYWH(ex, 0, hw, kRowA - 1) : SkRect::MakeXYWH(ex - hw, 0, hw, kRowA - 1), fillP(SkColorSetARGB(big ? 82 : 41, 0, 0, 0)));
      c->drawRect(SkRect::MakeXYWH(k == 0 ? ex + hw : ex - hw - 1, 3, 1, kRowA - 7), fillP(SkColorSetARGB(big ? 140 : 56, 255, 255, 255)));
    }
  }
  // bar numbers: a 9-point tick and the number beside it; the in-between numbers fade in as there is room
  SkFont nf = x.text.inter(500, 10.5f);
  double lb = 1;
  while (lb * 4 * v.ppb < 44) lb *= 2;
  const double hs = lb > 1 ? lb / 2 : 1;
  for (double bar = std::max(0.0, std::floor(b0 / 4 / hs) * hs); bar * 4 <= b1; bar += hs) {
    const float gx = std::floor(xOf(bar * 4)) + 0.5f;
    const bool full = std::fmod(bar, lb) == 0;
    const float a = full ? 1.f : std::clamp(float((hs * 4 * v.ppb - 28) / 16), 0.f, 1.f);
    if (a < 0.02f) continue;
    const U8CPU al = U8CPU(255 * a);
    c->drawLine(gx, 0, gx, 9, lineP(SkColorSetA(0xff6a6e78, al)));
    std::string t = std::to_string(int(bar) + 1);
    c->drawSimpleText(t.data(), t.size(), SkTextEncoding::kUTF8, gx + 4, 10, nf, fillP(SkColorSetA(0xffd5d8df, al)));
  }
  if (v.ppb >= 46) {  // zoomed in: the beats as bar.beat
    SkFont bf = x.text.inter(400, 10.5f);
    for (double bt = std::max(0.0, std::floor(b0)); bt <= b1; bt += 1) {
      if (std::fmod(bt, 4) == 0) continue;
      const float gx = xOf(bt);
      std::string t = std::to_string(int(bt / 4) + 1) + "." + std::to_string(int(std::fmod(bt, 4)) + 1);
      c->drawSimpleText(t.data(), t.size(), SkTextEncoding::kUTF8, gx + 3, 10, bf, fillP(SkColorSetARGB(140, 213, 216, 223)));
    }
  }
  // the time row: m:ss (at least 56 points apart), small ticks from its bottom edge between
  const double bpm = S ? std::max(1.0, S->bpm) : 120, bps = bpm / 60, pps = bps * v.ppb;
  static const double L[][2] = {{0.1, 0.02}, {0.2, 0.05}, {0.5, 0.1}, {1, 0.2}, {2, 0.5}, {5, 1}, {10, 2}, {15, 5}, {30, 5}, {60, 10}, {120, 30}, {300, 60}, {600, 120}, {1200, 300}, {1800, 300}, {3600, 600}};
  double T = 3600, mn = 600;
  for (auto& e : L) if (e[0] * pps >= 56) { T = e[0]; mn = e[1]; break; }
  const int ratio = std::max(1, (int)std::lround(T / mn));
  SkFont tf = x.text.inter(500, 10.5f);
  const float by = kRowB;
  const double s0 = std::max(0.0, b0 / bps), s1 = b1 / bps;
  for (long m = std::max(0L, (long)std::ceil(s0 / mn - 1e-9)), n = 0; n < 1200; ++m, ++n) {
    const double t = m * mn;
    if (t > s1) break;
    const float gx = std::floor(xOf(t * bps)) + 0.5f;
    const bool major = m % ratio == 0;
    c->drawLine(gx, by - (major ? 5.f : 3.f), gx, by, lineP(major ? 0xff6a6e78 : 0xff3f434a));
    if (major) {
      char tx[24];
      const double sec = std::round(t * 10) / 10;
      const int mi = int(sec / 60), sc = int(std::fmod(sec, 60));
      if (T < 1) std::snprintf(tx, sizeof tx, "%d:%04.1f", mi, std::fmod(sec, 60));
      else std::snprintf(tx, sizeof tx, "%d:%02d", mi, sc);
      c->drawSimpleText(tx, std::strlen(tx), SkTextEncoding::kUTF8, gx + 3, by - 3, tf, fillP(SkColorSetARGB(107, 213, 216, 223)));
    }
  }
  // sections
  if (S)
    for (const song::Section& sec : S->sections) {
      if (sec.start + sec.len < b0 || sec.start > b1) continue;
      const float sx = xOf(sec.start), ex = xOf(sec.start + sec.len);
      c->drawRect(SkRect::MakeLTRB(sx + 1, b.height() - 3, ex - 2, b.height() - 1.5f), fillP(sec.color));
      c->drawRect(SkRect::MakeXYWH(sx, b.height() - 6.5f, 3.5f, 5), fillP(sec.color));
      c->drawRect(SkRect::MakeXYWH(sx + 1.2f, b.height() - 5.5f, 1.1f, 1.6f), fillP(SkColorSetARGB(150, 0, 0, 0)));
    }
  c->drawLine(0, b.height() - 0.5f, b.width(), b.height() - 0.5f, lineP(0xff0f1113));
}

// the playhead in every view (task PHL, the web app's phDraw): its line in the chosen look; "logic" also draws the
// marker in the ruler's time row (a small shield with the follow mode's mark inside)
void drawPlayheadLine(SkCanvas* c, const View* v, const ArrangeScreen* A, float px, float top, float bottom) {
  const float k = v->pixelScale(), lw = 1 / k + (A->phWidth - 1);
  if (A->phStyle == "glow") {
    c->drawRect(SkRect::MakeLTRB(px - 6 - lw / 2, top, px + 6 + lw / 2, bottom), fillP(SkColorSetA(A->phColor, 26)));
    c->drawRect(SkRect::MakeLTRB(px - 2.5f - lw / 2, top, px + 2.5f + lw / 2, bottom), fillP(SkColorSetA(A->phColor, 51)));
  }
  const float w = A->phStyle == "hair" && A->phWidth <= 1 ? (k >= 1.5f ? 3 : 2) / k : lw;  // the web app's crisp 2-3 device pixels
  c->drawRect(LinePos::line(v, px, w, top, bottom), fillP(A->phColor));
}

void ArrRuler::paintOverlay(SkCanvas* c, const Ctx& x) {
  if (!fS->fSong) return;
  const float px = LinePos::snap(this, float((fS->fBeat - fS->fV.x0) * fS->fV.ppb));
  if (px < -8 || px > bounds().width() + 8) return;
  if (fS->phStyle != "logic") { drawPlayheadLine(c, this, fS, px, kRowA, bounds().height()); return; }
  // Logic's marker fills the time bar under the loop bar; the hairline starts in the middle of it
  const float y = kRowA, mh = kRowB - kRowA, hw = 5.5f, sh = std::round(mh * 0.55f), pt = mh - sh;
  drawPlayheadLine(c, this, fS, px, y + std::round(mh / 2), bounds().height());
  SkPath m;
  m.moveTo(px - hw + 1.5f, y);
  m.lineTo(px + hw - 1.5f, y);
  m.quadTo(px + hw, y, px + hw, y + 1.5f);
  m.lineTo(px + hw, y + sh);
  m.lineTo(px, y + sh + pt);
  m.lineTo(px - hw, y + sh);
  m.lineTo(px - hw, y + 1.5f);
  m.quadTo(px - hw, y, px - hw + 1.5f, y);
  m.close();
  SkPaint f = fillP(SkColorSetARGB(97, 225, 228, 236));
  f.setAntiAlias(true);
  c->drawPath(m, f);
  SkPaint st = lineP(SkColorSetARGB(128, 255, 255, 255), 1);
  st.setAntiAlias(true);
  c->drawPath(m, st);
  // the follow mode's mark (nothing when the view does not follow)
  if (fS->follow) {
    SkPaint g = fillP(SkColorSetARGB(217, 10, 12, 16));
    g.setAntiAlias(true);
    const std::string& md = fS->followMode;
    if (md == "center") c->drawCircle(px, y + 4.2f, 1.7f, g);
    else if (md == "stay") c->drawRect(SkRect::MakeXYWH(px - 0.6f, y + 2, 1.2f, 4.6f), g);
    else if (md == "page") {
      SkPaint s2 = lineP(SkColorSetARGB(217, 10, 12, 16), 1.2f);
      s2.setAntiAlias(true);
      s2.setStrokeCap(SkPaint::kRound_Cap);
      SkPath a;
      a.moveTo(px - 2.2f, y + 2.2f);
      a.lineTo(px + 0.4f, y + 4.3f);
      a.lineTo(px - 2.2f, y + 6.4f);
      c->drawPath(a, s2);
      c->drawRect(SkRect::MakeXYWH(px + 1.6f, y + 2, 1.1f, 4.6f), g);
    } else {
      SkPath a;
      a.moveTo(px - 1.6f, y + 2);
      a.lineTo(px + 1.6f, y + 4.3f);
      a.lineTo(px - 1.6f, y + 6.6f);
      a.close();
      c->drawPath(a, g);
    }
  }
}

void ArrRuler::playheadTo(double beat) {
  if (fPlay.moved(this, (beat - fS->fV.x0) * fS->fV.ppb, -8, bounds().width() + 8)) overlayMoved();
}

bool ArrRuler::scroll(const ScrollEvent& e, SkPoint p) {
  // over the ruler the wheel zooms (as in the page)
  float d = std::fabs(e.dy) > std::fabs(e.dx) ? e.dy : 0;
  if (d == 0) { fS->scrollBy(-e.dx / fS->fV.ppb, 0); return true; }
  if (e.pinch && !fS->wheel.pinch) return true;
  fS->zoomAt(e.pinch ? std::exp(-d * 0.01 * fS->wheel.speed) : fS->wheelZoom(d), p.x());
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
  useOverlay();
  // task WLP: the page's Map overview: sections on top, every clip as a thin bar, the automation strip under it, the
  // visible part as a rounded box, Hide in the corner
  c->clipRect(bounds());  // the view paints only inside itself (its playhead, labels and grid run past the edges)
  const Theme& th = x.th;
  SkRect b = bounds();
  c->drawRect(b, fillP(0xff0c0e10));
  song::Song* S = fS->fSong.get();
  const float autoH = 26, clipsB = b.height() - autoH;
  if (S) {
    if (!fPic || fPicW != b.width() || fPicH != b.height()) {  // the whole song, drawn once per song / size
      SkPictureRecorder rec;
      SkCanvas* pc = rec.beginRecording(b);
      for (const song::Section& s : S->sections)
        pc->drawRect(SkRect::MakeLTRB(xOf(s.start) + 0.5f, 2, xOf(s.start + s.len) - 0.5f, 6), fillP(withAlpha(s.color, 0.9f)));
      int rows = 0;
      for (const song::Track& t : S->tracks) if (!t.bus) ++rows;
      float rh = std::max(0.6f, (clipsB - 12) / std::max(1, rows)), y = 9;
      for (const song::Track& t : S->tracks) {
        if (t.bus) continue;
        for (const song::Clip& k : t.clips)
          pc->drawRect(SkRect::MakeLTRB(xOf(k.start), y + rh * 0.25f, std::max(xOf(k.start) + 1, xOf(k.start + k.len) - 0.5f), y + std::max(0.8f, rh * 0.6f)),
                       fillP(withAlpha(t.mute ? th.dis : t.color, 0.7f)));
        y += rh;
      }
      // the automation strip: every parameter lane as a thin line in its track's colour
      pc->drawRect(SkRect::MakeLTRB(0, clipsB, b.width(), b.height()), fillP(SkColorSetARGB(72, 0, 0, 0)));
      pc->drawLine(0, clipsB + 0.5f, b.width(), clipsB + 0.5f, lineP(0xff1d2024));
      SkFont f = x.text.mono();
      f.setSize(7.5f);
      pc->drawSimpleText("AUTOMATION", 10, SkTextEncoding::kUTF8, 4, clipsB + 10, f, fillP(SkColorSetARGB(110, 255, 255, 255)));
      for (const auto& [id, pts] : S->pauto) {
        if (pts.size() < 2) continue;
        SkColor col = 0xffb583ff;
        if (id.rfind("t:", 0) == 0) {
          std::string tid = id.substr(2, id.find(':', 2) - 2);
          int ti = S->trackIndex(tid);
          if (ti >= 0) col = S->tracks[ti].color;
        }
        SkPath path;
        for (size_t k = 0; k < pts.size(); ++k) {
          float px = xOf(pts[k].b), py = b.height() - 2 - float(pts[k].v) * (autoH - 6);
          if (k == 0) path.moveTo(px, py); else path.lineTo(px, py);
        }
        SkPaint lp = lineP(withAlpha(col, 0.85f), 1.2f);
        lp.setAntiAlias(true);
        pc->drawPath(path, lp);
      }
      fPic = rec.finishRecordingAsPicture();
      fPicW = b.width();
      fPicH = b.height();
    }
    c->drawPicture(fPic);
    // the visible part
    double vb0 = fS->fV.x0, vb1 = vb0 + fS->timelineWidth() / fS->fV.ppb;
    SkRect vr = SkRect::MakeLTRB(xOf(vb0), 1, std::max(xOf(vb0) + 6, xOf(vb1)), clipsB - 1);
    vr.intersect(SkRect::MakeLTRB(1, 1, b.width() - 1, clipsB - 1));
    c->drawRRect(SkRRect::MakeRectXY(vr, 6, 6), fillP(SkColorSetARGB(20, 255, 255, 255)));
    SkPaint st = lineP(SkColorSetARGB(140, 220, 222, 230), 1.5f);
    st.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(vr.makeInset(0.75f, 0.75f), 6, 6), st);
  }
  // Hide (the page's #cfMapHide)
  SkRect hr = hideRect();
  c->drawRRect(SkRRect::MakeRectXY(hr, 8, 8), fillP(SkColorSetARGB(235, 19, 21, 24)));
  SkFont hf = x.text.inter(600, 10);
  float hw = hf.measureText("Hide", 4, SkTextEncoding::kUTF8);
  c->drawSimpleText("Hide", 4, SkTextEncoding::kUTF8, hr.centerX() - hw / 2, hr.centerY() + 3.5f, hf, fillP(0xff9f9fab));
}

void ArrOverview::paintOverlay(SkCanvas* c, const Ctx& x) {
  if (!fS->fSong) return;
  c->clipRect(hideRect(), SkClipOp::kDifference);  // the Hide button stays on top
  c->drawRect(LinePos::line(this, xOf(fS->fBeat), 1.2f, 0, bounds().height()), fillP(0xff3ecf8e));
}

void ArrOverview::playheadTo(double beat) {
  if (fPlay.moved(this, xOf(beat), 0, bounds().width())) overlayMoved();
}

bool ArrOverview::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && hideRect().contains(p.x(), p.y())) { fHide = true; return true; }
  if (fHide) { if (e.kind == PointerEvent::Up) { fHide = false; if (hideRect().contains(p.x(), p.y())) fS->toggleMap(); } return true; }
  if (!fS->fSong) return false;
  const bool free = e.mods & (kAlt | kShift);
  // the playhead (task MPH in the web app): grab it within 6 points and drag it; a double-click on it plays from there
  if (e.kind == PointerEvent::Down && e.button == 0 && std::fabs(p.x() - xOf(fS->fBeat)) < 6) {
    if (e.clicks >= 2) { fS->play(fS->snapBeat(beatAt(p.x()), free)); return true; }
    fPhDrag = true;
    fS->grabPlayhead(beatAt(p.x()), free);
    return true;
  }
  if (fPhDrag) {
    if (e.kind == PointerEvent::Move) fS->dragPlayhead(beatAt(p.x()), free);
    if (e.kind == PointerEvent::Up) { fPhDrag = false; fS->dropPlayhead(); }
    return true;
  }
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
