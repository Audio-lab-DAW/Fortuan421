// Fortuan Native (task NUI stage 6): the arrangement screen (see arrange.h).
#include "core/parts_live.h"
#include "core/ui/notice_heard.h"
#include "core/ui/win_tab.h"
#include "core/ui/label_text.h"
#include "files/audio.h"
#include "arrange/auto_editor.h"
#include "arrange/arrange.h"
#include "arrange/track_look.h"
#include "keyboard/genie.h"
#include "arrange/notes_mark.h"
#include "arrange/bar_parts.h"
#include "arrange/tempo_row.h"
#include "arrange/lane_hand.h"
#include "arrange/range_box.h"
#include "arrange/song_overview.h"
#include "arrange/sections.h"
#include "arrange/audio_bar.h"
#include "arrange/bar_buttons.h"
#include "arrange/mini_mixer.h"
#include "arrange/warp_bar.h"
#include "pianoroll/piano_roll.h"
#include "arrange/draw_util.h"
#include "arrange/live_row.h"
#include "arrange/live_stage.h"
#include "arrange/measure.h"
#include "arrange/quick.h"
#include "arrange/song_grid.h"
#include "devices/catalog.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <tuple>

#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"
#include "include/core/SkPictureRecorder.h"
#include "include/core/SkVertices.h"
#include "include/core/SkRRect.h"
#include "mixer/mixer.h"
#include "mixer/blind.h"
#include "yoga/Yoga.h"
#include "core/safe_text.h"

namespace fn::ui {


// ============================================================================================ screen

namespace {
// the track headers' column, and a place with something floating in it: only what stands in there takes the pointer and covers
// the arrangement behind it
class SeeThrough : public Box {
 public:
  void covers(std::vector<SkRRect>& out) const override {
    for (auto& k : children()) if (!k->hidden()) k->covers(out);
  }
};
// the level meters in the track headers, cut off at the headers' edges
class MeterBox : public View {
 public:
  MeterBox() { clips = true; }
  bool hitSelf(SkPoint) const override { return false; }
  void covers(std::vector<SkRRect>&) const override {}
};
// where the Browser stands beside the song: under the panel nothing of the song goes on
class SideRoom : public View {
 public:
  void paint(SkCanvas* c, const Ctx& x) override {
    SkPaint p;
    p.setColor(x.th.flat ? x.th.panel : mix(x.th.chrome, x.th.bg, 0.5f));
    c->drawRect(area(), p);
  }
};
class Spacer : public Box {
  void covers(std::vector<SkRRect>&) const override {}
};
}  // namespace

ArrangeScreen::ArrangeScreen(std::unique_ptr<song::Engine> engine) : fHear(std::make_unique<HearOne>()), fScrub(std::make_unique<ScrubSound>()), fEngine(std::move(engine)) {
  noteMarks = std::make_shared<NoteMarks>(this);
  fEngine->onSound = [this] { fSoundAsked = true; wake(); };
  grow();
  buildTopBar();  // task WLP: the page's tab bar (frame_bars.cpp)
  buildTopSlot();
  noteTap = [this](const std::string& t, int p, float v, bool on, double beat, int) { return fSlotRec.note(t, p, v, on, beat); };
  // ---- body: headers | ruler + timeline
  analysers.top = add<View>();  // docked analysers: nothing there until one is
  View* body = add<View>();
  // The tracks float over the arrangement, which goes on behind them (Ilja, 23 Dec 2026): their column is painted after it,
  // so the children stand from right to left
  body->row().grow();
  YGNodeStyleSetFlexDirection(body->node(), YGFlexDirectionRowReverse);
  fMapSlot[1] = body->add<View>();  // a Map right of the tracks, outermost
  analysers.right = body->add<View>();
  View* docked = body;  // the docked analysers stand beside all of it
  View* col = docked->add<View>();
  col->grow();
  body = col->add<View>();
  body->row().grow();
  YGNodeStyleSetFlexDirection(body->node(), YGFlexDirectionRowReverse);
  fClipsV = body->add<ClipsView>(this);
  fClipsV->setHidden(true);
  View* right = body->add<View>();
  fRightV = right;
  right->grow();
  fLiveRow = right->add<LiveRow>(this);  // Live: the parts of the song, over the ruler (live_row.h)
  fLiveRow->height(0).setHidden(true);
  fRuler = right->add<ArrRuler>(this);
  fTempoRow = right->add<ArrTempoRow>(this);
  fTempoRow->setHidden(true);
  sectionRow = right->add<ArrSectionRow>(this);
  sectionRow->setHidden(true);
  chordRow = right->add<ArrChordRow>(this);
  chordRow->setHidden(true);
  arcRow = right->add<View>();
  arcRow->height(40);
  arcRow->setHidden(true);
  fLive = right->add<LiveView>(this);  // the Live page's bar, over the timeline while Live is shown
  fLive->setHidden(true);
  fLive->onLook = [this] { fTimeline->invalidate(); if (onPref) onPref("live.pads", fLive->pads ? "on" : "off"); };
  auto layered = [](View* in) {  // a place with something floating in it
    View* v = in->add<SeeThrough>();
    v->grow();
    return v;
  };
  View* tracksV = layered(right);
  fTimeline = tracksV->add<ArrTimeline>(this);
  fRangeBox = tracksV->add<RangeBox>(this);
  YGNodeStyleSetPositionType(fRangeBox->node(), YGPositionTypeAbsolute);
  for (YGEdge e : {YGEdgeLeft, YGEdgeTop, YGEdgeRight, YGEdgeBottom}) YGNodeStyleSetPosition(fRangeBox->node(), e, 0);
  fLineV = fHoldCol = body->add<HoldCol>(this);  // the gap beside the headers; in Live it holds their Hold buttons
  fLineV->width(kHeadGap);
  View* left = body->add<SeeThrough>();
  fLeftV = left;
  left->width(kHeadW + kHeadEdge);
  YGNodeStyleSetPadding(left->node(), YGEdgeLeft, kHeadEdge);
  fLiveCell = left->add<LiveCell>(this);  // beside the row of parts
  fLiveCell->height(0).setHidden(true);
  left->add<Spacer>()->height(ArrRuler::kH);  // beside the ruler
  fTempoHead = left->add<ArrTempoHead>(this);  // task RST-A: beside the tempo lane
  fTempoHead->setHidden(true);
  fSectionSpacer = left->add<Spacer>();  // beside the sections row (task W1-C)
  fSectionSpacer->setHidden(true);
  fChordSpacer = left->add<Spacer>();  // beside the chord lane row (stage 10b)
  fChordSpacer->height(22);
  fChordSpacer->setHidden(true);
  arcHead = left->add<SeeThrough>();
  arcHead->height(40);
  arcHead->setHidden(true);
  fLiveSpacer = left->add<Spacer>();  // beside the Live bar, which goes on behind it
  fLiveSpacer->height(LiveView::kH);
  fLiveSpacer->setHidden(true);
  fHeaders = layered(left)->add<ArrHeaders>(this);
  fHeaders->grow();
  fHeaders->setGlass("tracks", true);
  analysers.left = docked->add<View>();
  fMapSlot[0] = docked->add<View>();  // a Map left of the tracks, right of the Browser
  for (View* v : fMapSlot) { v->shrink(0); YGNodeStyleSetMaxWidthPercent(v->node(), 60); }
  fSideV = docked->add<SideRoom>();  // the Browser, left of all of it (sideRoom)
  fSideV->shrink(0).width(0).setHidden(true);
  buildFloats();  // what floats over the arrangement above the first track (frame_bars.cpp)
  fSongOv = body->add<SongOverview>(this);  // over the headers and the timeline while it is open
  fClipBar = add<ClipBar>(this);  // floats over the timeline's foot: showing it moves nothing
  fAudioBar = add<AudioBar>(this);
  fWarpBar = add<WarpBar>(this);  // task WLP: the warp view's round bar under the clip
  fWarpBar->setPill(add<WinTab>("Warp", [this] { setTool(Tool::Pointer); }, nullptr, true));
  fPiano = add<PianoRoll>(this);  // after the round bars: as a floating window it stands over them (under the Mixer)
  char d[64];
  std::snprintf(d, sizeof d, "fortuan-native-%d", (int)std::chrono::steady_clock::now().time_since_epoch().count() % 100000);
  fWorkDir = (std::filesystem::temp_directory_path() / d).string();
  fStatus->setText("Sound: " + fEngine->name());
  fOrbit = add<TempoOrbit>();  // under the Mixer
  fOrbit->ask = [this] { fOrbit->beat(fBeat, fSong.get()); };
  fOrbit->area = [this]() -> View* {
    if (fMode == Mode::Clips) return fClipsV;
    if (fMode == Mode::Live) return fLive;
    return fTimeline;
  };
  fMixer = add<MixerPanel>(this);  // last child: floats over the body
  fMixer->setHidden(true);
  buildBottom();  // task WLP: the transport bar and the Map (AppCore puts them under the devices dock)
}

void ArrangeScreen::toggleMixer() {
  // out of its button and back into it, as the keyboard window does, only much faster (Ilja, 26 Dec 2026)
  if (fMini) fMini->drop();
  Window* w = window();
  const bool was = !fMixer->hidden(), flows = w && !Tween::instant;
  if (fMixerGenie) fMixerGenie->stop();
  sk_sp<SkPicture> pic = flows && was ? w->picture(fMixer) : nullptr;
  const SkRect from = fMixer->winRect();
  fMixer->open(!was);
  fMixerBtn->setOn(!fMixer->hidden());
  if (flows) {
    if (!fMixerGenie) fMixerGenie = add<Genie>(Genie::Times{0.085, 0.09, 0.06});
    if (!was) pic = w->picture(fMixer);
    fMixerGenie->start(fMixer, pic, was ? from : fMixer->winRect(), fMixerBtn->winRect(), was);
  }
  static_cast<MixerButton*>(fMixerBtn)->windowMoved(!fMixer->hidden());
  if (onState) onState();
  if (fHeaders->metersBehind) wake();  // the levels it covered
}

bool ArrangeScreen::undoRedo(bool r) { return r ? redo() : undo(); }

void ArrangeScreen::soundChanged(bool reload) {
  if (fMixHeld == "ms") fMixHeld.clear();  // the Master's fader was let go
  fMixPush = false;  // the list goes below
  fHeaders->invalidate();
  if (reload) reloadEngine();
  else {
    pushAuto();
    if (onSound) onSound();
    if (onSettle) onSettle();
  }
  mixFollows();
  mixerFadersSync();
  if (onMix) onMix();
}

ArrangeScreen::~ArrangeScreen() {
  fTone.reset();
  for (std::thread& t : fWarpThreads) if (t.joinable()) t.join();  // renders use the engine
  fEngine.reset();
  std::error_code ec;
  std::filesystem::remove_all(fWorkDir, ec);
}

float ArrangeScreen::rowHeight(int t) const {
  if (!fSong || t < 0 || t >= (int)fSong->tracks.size()) return fV.rowH;
  if (fSong->tracks[t].hidden) return 0;
  if (fPicMove.on && fPicMove.hs1.size() == fSong->tracks.size()) return std::round(fPicMove.hs0[(size_t)t] + (fPicMove.hs1[(size_t)t] - fPicMove.hs0[(size_t)t]) * fPicMove.k);
  if (!fPicMove.on && rowGone(t)) return 0;
  float h = collapsed ? 24.f : fSong->tracks[t].bus ? fV.groupH : fV.rowH;  // task WLP2: collapse = thin rows
  if (!hdrShow[HdrButtons] && h > 60 && hdr.norm.classic()) h -= 19;  // task WLP: no button row under the volume: shorter tracks
  if (!collapsed) h = std::round(h * fV.scale);
  if (fPicMove.on && t == fPicMove.row) return std::round(fPicMove.h0 + (fPicMove.h1 - fPicMove.h0) * fPicMove.k);
  if (fPicMove.on && t == fPicMove.row2) return std::round(fPicMove.h20 + (fPicMove.h21 - fPicMove.h20) * fPicMove.k);
  if (inClip && t == inClip->track()) return std::max(h, inClip->rowH());
  if (fAudioBar && t == fAudioBar->track()) return std::max(h, fAudioBar->rowH());
  if (fWarpBar && t == fWarpBar->track()) return std::max(h, wzH > 0 ? std::round(wzH * fV.scale / fWzView.scale) : 180.f);
  if (fWarpBar && wzHo > 0 && fWarpBar->hasTrack(t)) return std::round(wzHo * fV.scale / fWzView.scale);
  if (t == pianoRow || (!fPicMove.on && picRow(t))) return std::max(h, picH > 0 ? std::max(120.f, std::round(picH * fV.scale / fPicView.scale)) : 260.f);  // task WLP5b: the note editor inside this track's clip  // task WLP: the warp view's clip grows tall (the page's wzTall)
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
  HdrLayout L = hdr.norm;
  if (part == HdrButtons) for (int k : {HpEdit, HpRead, HpWrite, HpLanes, HpMon}) L.show(k, on);
  else L.show(part == HdrPicture ? HpIcon : part == HdrVolume ? HpVol : HpPan, on);
  const bool own = std::exchange(hdrPerTrack, false);  // these switches are for every track
  hdrChange(L, false);
  hdrPerTrack = own;
}
void ArrangeScreen::setAutoZoom(bool on) {
  if (autoZoom == on) return;
  autoZoom = on;
  updateRows();
}
int ArrangeScreen::trackAtY(float y, int* lane) const {
  if (lane) *lane = -1;
  if (!fSong) return -1;
  for (size_t i = 0; i < fSong->tracks.size(); ++i) {
    if (fSong->tracks[i].hidden) continue;
    if (y >= fRowY[i] && y < fRowY[i + 1]) {
      float in = y - fRowY[i] - rowHeight((int)i);
      if (lane && in >= 0) *lane = laneAt((int)i, in);
      return (int)i;
    }
  }
  return y < fRowY[0] ? 0 : -1;  // above the first track, too
}
int ArrangeScreen::trackUnder(SkPoint win, SkRect& shown) const {
  shown = SkRect::MakeEmpty();
  const SkRect h = fHeaders->winRect(), t = fTimeline->winRect();
  if (!fSong || hidden() || !fMixer->hidden() || !(h.contains(win.x(), win.y()) || t.contains(win.x(), win.y()))) return -2;
  const SkRect m = fHeaders->masterRect(0).makeOffset(h.left(), h.top());
  if (win.y() >= m.top() && win.y() < m.bottom()) { shown = m; return -1; }
  if (win.y() >= m.top()) return -2;
  const int i = trackAtY(win.y() - h.top() + fV.y0);
  if (i < 0 || win.y() < h.top()) return -2;
  shown = SkRect::MakeXYWH(h.left(), h.top() + rowTop(i) - fV.y0, h.width(), rowHeight(i));
  if (!shown.intersect(h)) return -2;
  return i;
}
float ArrangeScreen::timelineWidth() const { return std::max(1.f, fTimeline->frame().width()); }

void ArrangeScreen::updateRows() {
  ++phEpoch;
  autoFind();
  fV.masterH = kAddH + std::clamp(std::round(fV.rowH * fV.scale * 0.5f * fMasterScale), 64.f, 260.f);
  std::vector<float> was;
  for (size_t i = 0; i < fRowY.size(); ++i) was.push_back(i + 1 < fRowY.size() ? fRowY[i] + shiftOf((int)i) : masterTop());
  fRowY.clear();
  fTrackIndex.clear();
  float y = kBand;
  if (fSong)
    for (size_t i = 0; i < fSong->tracks.size(); ++i) {
      fRowY.push_back(y);
      fTrackIndex[fSong->tracks[i].id] = (int)i;
      y += rowHeight((int)i);
      y += lanesHeight((int)i);
    }
  fRowY.push_back(y);
  const size_t n = fSong ? fSong->tracks.size() : 0;
  if (fMeters.size() != n) fMeters.assign(n, {});  // a height drag keeps the levels
  if (fHeaders) fHeaders->rowsLaid(was);
}

float ArrangeScreen::rowEndShown(int i) const {
  if (!laneSlide) return fRowY[i + 1];
  size_t n = (size_t)i + 1;
  while (n < fSong->tracks.size() && fSong->tracks[n].hidden) ++n;
  return fRowY[i + 1] + (n < fSong->tracks.size() ? shiftOf((int)n) : masterShift);
}

std::unique_ptr<song::Song> ArrangeScreen::read(const std::string& path, std::string& err, std::string& audioErr) const {
  auto s = std::make_unique<song::Song>();
  if (!s->open(path, err)) return nullptr;
  s->writeAudio(fWorkDir + "/audio", audioErr);  // the song's recordings as WAV files the engine reads
  return s;
}

bool ArrangeScreen::openRead(std::unique_ptr<song::Song> s, const std::string& audioErr, const std::function<void(song::Song&)>& before) {
  if (!s) return false;
  if (!audioErr.empty() && window()) window()->notify("Some audio could not be read: " + audioErr, 2);
  if (before) before(*s);
  return openSong(std::move(s));
}

bool ArrangeScreen::open(const std::string& path, std::string& err, const std::function<void(song::Song&)>& before) {
  std::string e2;
  return openRead(read(path, err, e2), e2, before);
}

void ArrangeScreen::selectTrack(int t) {
  if (t == selTrack && !masterSelected() && !fSelNone) return;
  const bool rows = t != selTrack || fSelMaster;
  selTrack = t;
  if (View* w = hdrWindow()) w->invalidate();
  fSelMaster = fSelNone = false;
  if (autoZoom && rows) updateRows();
  syncLiveTracks();
  fHeaders->invalidate();
  if (rows) fHeaders->swell();
  for (ArrOverview* o : fOverviews) o->invalidate();  // the selected track stands out in it
  if (!fMixer->hidden()) fMixer->valuesChanged();  // the selected channel's frame
  if (onSelTrack) onSelTrack(t);
  captureChanged();
  if (onPlace) onPlace();
  viewChanged();
}

void ArrangeScreen::selectNoTrack() {
  if (fSelNone && trackSel.empty()) return;
  fSelNone = true;
  setTrackSel({});
  if (View* w = hdrWindow()) w->invalidate();
  fHeaders->invalidate();
  fTimeline->invalidate();
  if (!fMixer->hidden()) fMixer->valuesChanged();
}

void ArrangeScreen::selectMaster(bool on) {
  if (!fSong || on == masterSelected()) return;
  if (!on) { selectTrack(selTrack); return; }
  fSelNone = false;
  fSelMaster = true;
  fSelMasterOver = selTrack;
  if (onSelMaster) onSelMaster();
  viewChanged();
  if (onPlace) onPlace();
}

void ArrangeScreen::syncLiveTracks() {
  if (!fSong) return;
  std::vector<std::string> ids, armed;
  if (selTrack >= 0 && selTrack < (int)fSong->tracks.size()) ids.push_back(fSong->tracks[selTrack].id);
  for (const std::string& id : fArmed) if (fTrackIndex.count(id)) { ids.push_back(id); armed.push_back(id); }
  int ti, ci;
  if (fPiano && fPiano->isOpen() && fSong->findClip(fPiano->clipId, ti, ci)) ids.push_back(fSong->tracks[ti].id);
  const int sent = fEngine->liveSent;
  fEngine->liveTracks(std::move(ids), std::move(armed));
  if (sent != fEngine->liveSent && onSettle) onSettle();
}

void ArrangeScreen::toggleArm(int t) {
  if (!fSong || t < 0 || t >= (int)fSong->tracks.size()) return;
  const std::string id = fSong->tracks[t].id;
  selectTrack(t);
  arm(id, !armed(id));
  if (!fMixer->hidden()) fMixer->valuesChanged();
}
void ArrangeScreen::arm(const std::string& id, bool on) {
  if (id.empty() || !(on ? fArmed.insert(id).second : fArmed.erase(id) > 0)) return;
  if (fHeaders) fHeaders->invalidate();
  if (fMode == Mode::Clips) fClipsV->canvas()->invalidate();  // red dots in its empty slots
  syncLiveTracks();
  if (onArmed) onArmed();
  if (onState) onState();
}
void ArrangeScreen::disarmAll() {
  if (fArmed.empty()) return;
  fArmed.clear();
  if (fHeaders) fHeaders->invalidate();
  syncLiveTracks();
  if (onArmed) onArmed();
  if (onState) onState();
}
void ArrangeScreen::played(const std::string& track, int p, float v, bool on, double age) {
  if (onPlayed) onPlayed(track, p, v, on, age);
  // the open piano roll's own Capture list (its Capture button counts them)
  if (fPiano && fPiano->isOpen() && fPiano->trackId == track) fPiano->notePlayed(p, v, on);
}
bool ArrangeScreen::editingAudio() const { return fAudioBar && !fAudioBar->clipId().empty(); }

bool ArrangeScreen::openPianoRoll(const std::string& clipId) {
  if (autoEd) autoEd->finish(true);
  fAudioBar->close();
  if (inClip) inClip->close();
  if (tool == Tool::Warp) setTool(Tool::Pointer);  // task WLP5b: the warp view and the note editor are never open together
  // several clips picked, this one among them: all of them, each one inside its own clip
  std::vector<std::string> ids{clipId};
  if (sel.count(clipId))
    for (const std::string& id : selected()) if (id != clipId) ids.push_back(id);
  if (!fPiano->openClips(ids)) return false;
  int ti, ci;
  if (fSong->findClip(clipId, ti, ci)) { selectTrack(ti); if (!sel.count(clipId)) select({clipId}, false); }
  return true;
}

bool ArrangeScreen::picHas(const std::string& id) const {
  return picOn() && (id == picClip || std::find(picAll.begin(), picAll.end(), id) != picAll.end());
}
bool ArrangeScreen::picRow(int t) const {
  auto in = [t](const std::vector<int>& r) { return std::find(r.begin(), r.end(), t) != r.end(); };
  return t >= 0 && (t == pianoRow || in(picRows) || (fPicMove.on && (t == fPicMove.row || in(fPicMove.rows))));
}
bool ArrangeScreen::rowGone(int t) const {
  if (fPicMove.on && !fPicMove.fold.empty()) return t >= 0 && t < (int)fPicMove.fold.size() && fPicMove.fold[(size_t)t];
  return picRows.size() > 1 && t > picRows.front() && t < picRows.back() && !std::binary_search(picRows.begin(), picRows.end(), t);
}
bool ArrangeScreen::picSpan(int& row, double& start, double& len) const {
  int k = -1;
  if (!fSong || !fSong->findClip(picClip, row, k)) return false;
  double a = fSong->tracks[row].clips[k].start, z = a + fSong->tracks[row].clips[k].len;
  for (const std::string& id : picAll)
    if (int t, i; fSong->findClip(id, t, i)) {
      const song::Clip& c = fSong->tracks[t].clips[i];
      a = std::min(a, c.start);
      z = std::max(z, c.start + c.len);
    }
  start = a;
  len = z - a;
  return true;
}

void ArrangeScreen::picFollow(int ti, const std::string& clipId, std::vector<std::string> all) {
  int t = -1, ci = -1;
  if (fSong && !clipId.empty() && fSong->findClip(clipId, t, ci) && t != ti) t = -1;
  if (fPiano && !fPicMove.on) fPiano->alpha = 1;
  if (t < 0) {  // leave: the view, the loop and the row as they were (picLeave)
    const bool was = fPicSaved || pianoRow >= 0;
    int row = -1;
    double start = 0, len = 1;
    if (!fPicSaved || !picSpan(row, start, len) || row != pianoRow) row = -1;
    const PicMove from = picWas(row, start, len);
    fPicMove.on = false;
    if (fPiano) fPiano->alpha = 1;
    if (fPicSaved) { fV = fPicView; roam(); fPicSaved = false; closeClipLoop(); }
    pianoRow = -1; picH = 0; picFp = 0; picClip.clear(); picAll.clear(); picRows.clear();
    if (was) refreshRows();
    if (row >= 0) picGo(row, start, len, from, false);
    return;
  }
  if (all.size() < 2) all.clear();
  std::vector<int> rows;
  for (const std::string& id : all)
    if (int a, b; fSong->findClip(id, a, b) && std::find(rows.begin(), rows.end(), a) == rows.end()) rows.push_back(a);
  std::sort(rows.begin(), rows.end());
  if (t == pianoRow && clipId == picClip && all == picAll && rows == picRows) return;
  struct { double start, len; std::vector<song::Note> notes; } c;  // the open clips together
  {
    const song::Clip& one = fSong->tracks[t].clips[ci];
    c = {one.start, one.len, one.notes};
  }
  for (const std::string& id : all)
    if (int a, b; fSong->findClip(id, a, b)) {
      const song::Clip& o = fSong->tracks[a].clips[b];
      const double z = std::max(c.start + c.len, o.start + o.len);
      c.start = std::min(c.start, o.start);
      c.len = z - c.start;
      if (id != clipId) c.notes.insert(c.notes.end(), o.notes.begin(), o.notes.end());
    }
  const PicMove from = picWas(t, c.start, c.len);
  if (fPicMove.on && !fPicMove.open) picLand();  // closed a moment ago: the view to come back to is where that zoom ends
  fPicMove.on = false;
  if (!fPicSaved) { fPicView = fV; fPicSaved = true; }
  const double seen0 = std::max(c.start, fV.x0), seen1 = std::min(c.start + c.len, fV.x0 + timelineWidth() / fV.ppb);
  fV.scale = fPicView.scale;  // every fit starts from the heights from before
  fV.laneH = fPicView.laneH;
  // Ilja, 23 Dec 2026 ("it should zoom in much more, so it fills the screen more"): the clip takes the timeline's width beside
  // the keys, and the height under the buttons that float at the top (kBand)
  const float KEYW = fPiano ? fPiano->canvas()->KEYW : PrCanvas::KEYS, EDGE = 10, BAR = 6;  // BAR: air under it; the editor's bar is the clip's own foot
  const float W = timelineWidth() > 50 ? timelineWidth() : 1000;
  const float L = fTimeline->frame().height() > 50 ? fTimeline->frame().height() : 600;
  const float w = std::max(80.f, W - KEYW - 2 * EDGE);
  double ppb = w / std::max(0.25, c.len);
  // a long clip: its notes stay wide enough to work on (a usual note 12 pt), so only a part of it fits
  std::vector<float> ls;
  for (const song::Note& n : c.notes) ls.push_back(n.l);
  if (!ls.empty()) {
    std::nth_element(ls.begin(), ls.begin() + ls.size() / 2, ls.end());
    const double least = std::clamp(12.0 / std::max(0.05f, ls[ls.size() / 2]), 16.0, 48.0);
    if (ppb < least * 0.7) ppb = least;
  }
  fV.ppb = std::clamp(ppb, 0.5, 400.0);
  const double cw = c.len * fV.ppb;
  if (cw <= w + 1) fV.x0 = c.start - (KEYW + EDGE + (w - cw) / 2) / fV.ppb;
  else {  // the part that was in view stays in the middle; all of it in view: from its start
    const double room = w / fV.ppb, mid = seen1 - seen0 > c.len * 0.98 || seen1 <= seen0 ? c.start : (seen0 + seen1) / 2;
    fV.x0 = std::clamp(mid - room / 2, c.start, c.start + c.len - room) - (KEYW + EDGE) / fV.ppb;
  }
  picFp = fV.ppb;
  pianoRow = t;
  picClip = clipId;
  picAll = std::move(all);
  picRows = std::move(rows);
  const int many = std::max(1, (int)picRows.size());
  picH = std::max(160.f, std::round((L - kBand - BAR - 4) / (float)many));
  updateRows();
  fV.y0 = rowTop(many > 1 ? picRows.front() : t) - kBand;
  // picLoop: the loop follows the clip while it is open (the engine's loop only; the song's own loop comes back on close)
  openClipLoop(c.start, c.start + c.len);
  roam();  // a clip at the song's start: room for the keys beside it
  viewChanged();
  picGo(t, c.start, c.len, from, true);
}

ArrangeScreen::PicMove ArrangeScreen::picWas(int row, double start, double len) const {
  PicMove m;
  m.from = fV;
  m.aut0 = fAutoRoom.k;
  if (row < 0) return m;
  m.row = row;
  m.h0 = rowHeight(row);
  m.l0 = float((start - fV.x0) * fV.ppb);
  m.w0 = float(len * fV.ppb);
  m.y0 = rowTop(row) - fV.y0;
  if (pianoRow >= 0 && pianoRow != row) { m.row2 = pianoRow; m.h20 = rowHeight(pianoRow); }
  for (int i = 0; i < (int)fSong->tracks.size(); ++i) {
    m.hs0.push_back(rowHeight(i));
    m.fold.push_back(rowGone(i));
  }
  m.rows = picRows;
  m.clips = picAll;
  return m;
}

// The view is at its end already (the editor is laid out there); the frames in between show the way from `was`.
void ArrangeScreen::picGo(int row, double start, double len, const PicMove& was, bool open) {
  if (Tween::instant || fMode != Mode::Arrangement || hidden() || len <= 0 || was.w0 <= 0) return;
  PicMove m = was;
  m.open = open;
  m.start = start;
  m.len = len;
  m.h1 = rowHeight(row);
  if (m.row2 >= 0) m.h21 = rowHeight(m.row2);
  m.l1 = float((start - fV.x0) * fV.ppb);
  m.w1 = float(len * fV.ppb);
  m.y1 = rowTop(row) - fV.y0;
  m.end = fV;
  m.aut1 = fAutoRoom.k;
  m.aut = m.aut0 > 0 || m.aut1 > 0;
  if (picRows.size() > 1 || m.rows.size() > 1) {  // several: every track on its own way; one that folds away takes its lanes with it
    const std::vector<char> was0 = m.fold;
    for (int i = 0; i < (int)fSong->tracks.size(); ++i) {
      m.hs1.push_back(rowHeight(i));
      const bool g0 = was0[(size_t)i], g1 = rowGone(i);
      const float lanes = fSong->tracks[(size_t)i].hidden ? 0.f : float(fSong->tracks[(size_t)i].lanes.size());
      if (g1 && !g0) m.hs0[(size_t)i] += lanes * was.from.laneH;
      if (g0 && !g1) m.hs1.back() += lanes * m.end.laneH;
      m.fold[(size_t)i] = g0 || g1;
    }
    m.rows.insert(m.rows.end(), picRows.begin(), picRows.end());
    if (open) m.clips = picAll.empty() ? std::vector<std::string>{picClip} : picAll;
  } else {
    m.hs0.clear();
    m.fold.clear();
    m.rows.clear();
    m.clips.clear();
  }
  if (std::fabs(m.l1 - m.l0) < 1 && std::fabs(m.w1 - m.w0) < 1 && std::fabs(m.y1 - m.y0) < 1 && std::fabs(m.h1 - m.h0) < 1 && m.aut0 == m.aut1 && m.hs1.empty()) return;
  m.on = true;
  fPicMove = m;
  if (m.aut) {
    fAutoRoom.k = m.aut0;
    if (autoEd && m.aut0 < m.aut1) autoEd->alpha = 0;
  } else if (open && fPiano) fPiano->alpha = 0;
  fTimeline->animate();
}

bool ArrangeScreen::picStep(double t) {
  if (!fPicMove.on) return false;
  PicMove& m = fPicMove;
  if (m.t0 < 0) m.t0 = t;
  constexpr double kTime = 0.26;
  const double u = (t - m.t0) / kTime;
  if (u >= 1 || !fSong || m.row >= (int)fSong->tracks.size() || (!m.hs1.empty() && m.hs1.size() != fSong->tracks.size())) { picLand(); return false; }
  m.k = float(1 - std::pow(1 - std::clamp(u, 0.0, 1.0), 4));
  const float k = m.k;
  fV.scale = m.from.scale + (m.end.scale - m.from.scale) * k;
  fV.laneH = m.from.laneH + (m.end.laneH - m.from.laneH) * k;
  fV.ppb = (m.w0 + (m.w1 - m.w0) * k) / m.len;
  fAutoRoom.k = m.aut0 + (m.aut1 - m.aut0) * k;
  fV.x0 = m.start - (m.l0 + (m.l1 - m.l0) * k) / fV.ppb;
  updateRows();
  fV.y0 = rowTop(m.row) - (m.y0 + (m.y1 - m.y0) * k);
  // the editor comes in over the last part, when the clip is all but there
  if (m.aut) { if (autoEd && m.aut0 < m.aut1) autoEd->alpha = float(std::clamp((u - 0.4) / 0.6, 0.0, 1.0)); }
  else if (m.open && fPiano) fPiano->alpha = float(std::clamp((u - 0.55) / 0.45, 0.0, 1.0));
  roam();
  viewChanged();
  return true;
}

void ArrangeScreen::picLand() {
  if (!fPicMove.on) return;
  fPicMove.on = false;
  fV = fPicMove.end;
  if (fPicMove.aut) {
    fAutoRoom.k = fPicMove.aut1;
    if (fAutoRoom.k <= 0) fAutoRoom = {};
    if (autoEd) autoEd->alpha = 1;
  } else if (fPiano) fPiano->alpha = 1;
  updateRows();
  roam();
  viewChanged();
}

float ArrangeScreen::picShade() const {
  if (fPicMove.on && !fPicMove.aut) return fPicMove.row2 >= 0 ? 1.f : fPicMove.open ? fPicMove.k : 1 - fPicMove.k;
  return picOn() ? 1.f : 0.f;
}

double ArrangeScreen::wzSnapBeat(double b, bool free, const std::string& clipId) const {
  if (free || wzSnap == "free" || !fSong) return b;
  if (wzSnap == "hits" || wzSnapHits) {  // the page's wzOtherHits: note starts and warp markers on the other tracks, within 8 pt
    int ti = -1, ci = -1;
    fSong->findClip(clipId, ti, ci);
    double best = 1e18, bd = 8 / fV.ppb;
    for (int t = 0; t < (int)fSong->tracks.size(); ++t) {
      if (t == ti) continue;
      for (const song::Clip& k : fSong->tracks[t].clips) {
        if (b < k.start - bd || b > k.start + k.len + bd) continue;
        if (k.midi)
          for (const song::Note& n : k.notes) {
            const double h = k.start + n.s - k.off;
            if (h >= k.start - 1e-9 && std::fabs(h - b) < bd) { bd = std::fabs(h - b); best = h; }
          }
        else if (k.warpOn)
          for (const song::WarpPt& w : k.warp) {
            const double h = k.start - k.off + w.b;
            if (std::fabs(h - b) < bd) { bd = std::fabs(h - b); best = h; }
          }
      }
    }
    if (best < 1e17) return best;
    if (wzSnap == "hits") return b;
  }
  if (wzSnap == "song") return snapBeat(b, false);
  const double st = wzSnapStep();
  return st > 0 ? fSong->gridLine(b, st) : b;
}

double ArrangeScreen::wzSnapStep() const {
  if (wzSnap == "hits" || wzSnap == "free") return 0;
  if (wzSnap == "song") return snapStep();
  return wzSnap == "t16" ? 1 / 6.0 : wzSnap == "t8" ? 1 / 3.0 : wzSnap == "t4" ? 2 / 3.0 : std::atof(wzSnap.c_str());
}

void ArrangeScreen::wzFollow(const std::string& clipId) {
  int t = -1, ci = -1;
  if (clipId.empty() || !fSong || !fSong->findClip(clipId, t, ci)) {  // wzLeave: the view and the loop as they were
    if (!fWzSaved) return;
    fV = fWzView; fWzSaved = false; wzH = wzHo = 0;
    closeClipLoop();
    updateRows();
    viewChanged();
    return;
  }
  if (!fWzSaved) { fWzView = fV; fWzSaved = true; }
  fV.scale = fWzView.scale;  // every fit starts from the heights from before
  fV.laneH = fWzView.laneH;
  const song::Clip& c = fSong->tracks[t].clips[ci];
  // the page's last word (Ilja 15 Dec 20:53, task WFX): the clip fills 92% of the width, 4% room on its left
  // clips warped together: all of them in view (Ilja 15 Dec: the open one taller, the others 2/3 of it, from three on 1/3)
  double c0 = c.start, c1 = c.start + c.len;
  int top0 = t, low = t, n = 0;
  for (const std::string& id : fWarpBar->clips())
    if (int a, b; fSong->findClip(id, a, b)) {
      const song::Clip& k = fSong->tracks[a].clips[b];
      c0 = std::min(c0, k.start); c1 = std::max(c1, k.start + k.len);
      top0 = std::min(top0, a); low = std::max(low, a);
      ++n;
    }
  const double len = c1 - c0;
  const float W = timelineWidth() > 100 ? timelineWidth() : 1000;
  const float lane = fTimeline->frame().height() > 50 ? fTimeline->frame().height() : 600;
  if (len > 0) {
    fV.ppb = std::clamp(W * 0.92 / len, 0.5, 400.0);
    fV.x0 = std::max(0.0, c0 - W * 0.04 / fV.ppb);
  }
  // wfxTallH: the track grows to about 55% of the lane height (240..440 pt)
  wzH = std::round(std::min(std::max(fV.rowH * 2.2f, 240.f), std::max(fV.rowH, lane * 0.55f)));
  wzH = std::min(wzH, 440.f);
  wzHo = 0;
  if (n > 1) {
    const float k = n == 2 ? 2 / 3.f : 1 / 3.f;
    wzH = std::round(std::clamp((lane - 86) / (1 + (n - 1) * k), 96.f, 440.f));
    wzHo = std::round(std::max(40.f, wzH * k));
  }
  updateRows();
  // wzTall: the grown track and the round bar under it in view
  const float top = rowTop(top0) - fV.y0, h = rowTop(low) + rowHeight(low) - rowTop(top0), BAR = 78;
  if (top + h + BAR > lane - 8) fV.y0 += top + h + BAR - lane + 8;
  if (rowTop(top0) < fV.y0) fV.y0 = rowTop(top0);
  // wzLoop: the loop follows the clip; the playhead goes to its start when stopped
  openClipLoop(c0, c1);
  if (!playing()) locate(c0);
  viewChanged();
}

std::vector<std::string> ArrangeScreen::warpRun(const std::string& lead, int* left) const {
  int t = -1, ci = -1;
  if (left) *left = 0;
  if (!fSong || !fSong->findClip(lead, t, ci) || fSong->tracks[t].clips[ci].midi) return {};
  const song::Clip& L = fSong->tracks[t].clips[ci];
  auto at = [&](int k) -> const song::Clip* {  // the picked audio clip of a track that plays together with the lead
    for (const song::Clip& c : fSong->tracks[k].clips)
      if (!c.midi && !c.buf.empty() && sel.count(c.id) && c.start < L.start + L.len - 1e-6 && c.start + c.len > L.start + 1e-6) return &c;
    return nullptr;
  };
  std::vector<std::string> run{lead};
  int found = 0;
  for (int k = 0; k < (int)fSong->tracks.size(); ++k) if (k != t && !fSong->tracks[k].hidden && at(k)) ++found;
  for (int dir : {1, -1})  // no track between them
    for (int k = t + dir; k >= 0 && k < (int)fSong->tracks.size() && run.size() < 5; k += dir) {
      if (fSong->tracks[k].hidden) continue;
      const song::Clip* c = at(k);
      if (!c) break;
      run.insert(dir > 0 ? run.end() : run.begin(), c->id);
    }
  if (left) *left = found + 1 - (int)run.size();
  return run;
}

bool ArrangeScreen::linkPicked(const std::string& lead) {
  int left = 0;
  const std::vector<std::string> run = warpRun(lead, &left);
  if (left > 0 && window()) window()->notify("Up to five clips right above each other warp together; " + std::to_string(left) + (left == 1 ? " picked clip is" : " picked clips are") + " not among them", 1);
  if (run.size() < 2) return false;
  if (fWarpBar) fWarpBar->keep(run);  // Reset goes back to before
  if (!fSong->linkWarps(lead, run)) return false;
  edited();
  return true;
}

bool ArrangeScreen::openSong(std::unique_ptr<song::Song> s, const Adopted* now) {
  if (!s) return false;
  if (fSong && onSongLeaves) onSongLeaves();
  fSongOv->drop();
  if (scrubbing().on) scrubEnd();
  if (fSong) fSong->hearClip.clear();
  *fHear = HearOne();
  *fScrub = ScrubSound();
  boxBack.on = false;
  chop = {};
  chopN = 0;
  if (autoEd) autoEd->finish(true);
  if (fAudioBar) fAudioBar->close();
  if (inClip) inClip->close();
  if (playing() && !now) fEngine->stop();
  fSlotRec.drop();
  if (fPiano && !fPiano->clipId.empty()) fPiano->close();
  picLand();
  if (s->audioDir().empty()) { std::string e; s->writeAudio(fWorkDir + "/audio", e); }  // a new song: where its recordings go
  if (fSong && onPark) onPark(std::move(fSong));
  fTurns.clear();
  fHands.clear();
  fMasterLive = false;
  fTone.reset();
  fToneTried.clear();
  fSong = std::move(s);
  fOtherSong = !now;
  ++fSongsOpened;
  fOvers.clear();
  fSoloed.clear();
  fSoloWas.clear();
  fSwipe = Swipe{};
  fWith = With{};
  if (partsLive) fSong->partsFromOld();
  fLaunch.bind(fSong.get(), fEngine.get());
  fPartTurns.clear();
  fPartsAuto.hand.clear();
  fPartsAuto.fill = false;
  fPartsAuto.span = [this](int t, double& a, double& b) { return liveSpanOf(t, a, b); };
  fFillPart = fHandsOf = fPartSent = "";
  if (mapping() >= 0) mapPartHand(-1, -1);
  liveLog.clear();
  if (now) {
    fPartPlay.adopt(fSong.get(), now->part, now->number);
    liveLog.started(fPartPlay.partStart());
  } else fPartPlay.bind(fSong.get(), fEngine.get());
  fPartPlay.start = [this](double b) { play(b); };
  fPartPlay.stop = [this] { stop(); };
  fPartPlay.reload = [this] { reloadEngine(); };
  fPartPlay.locate = [this](double b) { locate(b); };
  fPartPlay.songDue = [this] { if (onSongDue) onSongDue(); else stop(); };
  fPartPlay.onState = [this] {
    hRestoreLoop();  // the song's loop rests while Live is on
    livePartsChanged();
    if (onState) onState();  // the controllers' lights and displays
    if (stageWin) stageWin->sync();
    for (auto& w : liveWatch) w.second();
    if (onParts) onParts();
  };
  fLiveView = {};  // the view Live keeps was the other song's
  fLaunch.needTransport = [this] { if (!playing()) play(fCursor); };
  fLaunch.allStopped = [this] { if (!fSlotRec.sound()) stop(); };  // a sound take has cleared its track and goes on
  fLaunch.onState = [this] {
    fTimeline->invalidate();  // a launched track's song clips are drawn faded
    fClipsV->canvas()->invalidate();
    wake();
  };
  fV.x0 = 0;
  fV.y0 = 0;
  // fit the song (or 64 bars) into the width
  float w = timelineWidth() > 50 ? timelineWidth() : 1000;
  fV.ppb = std::clamp(w / std::min(fSong->endBeat + 8, 256.0), 2.0, 60.0);
  fCursor = fBeat = now ? fPartPlay.partStart() : 0;
  liveValues.clear();
  fHdrDrawn.clear();
  sel.clear();
  fArmed.clear();
  fRecLevels.clear();
  fInLive = false;
  syncLive();
  selTrack = 0;
  master.reset();
  fMapJob.reset();
  mapRendering = false;
  fSelMaster = false;
  fTimeline->dropPictures();
  fName->setText(fSong->name);
  fTempo->setValue(fSong->bpm);
  { bool on = false; double a, b; loopNow(on, a, b); fLoopBtn->setOn(on); }
  updateRows();
  if (now) {  // the engine has it, with its automation
    fLaunch.transport = fPartPlay.transport = playing();
    { auto l = fSong->sendLinks(); fLinks = {l.begin(), l.end()}; }
    fAutoText = now->autoText;
    fAutoPids = now->autoPids;
    fSentAtLoad = fLaunch.sent;
    fReloadAt = 0;
    fReloadAgain = false;
    syncLiveTracks();
    if (onBeforeLoad) onBeforeLoad(true);
  }
  songChanged(!now);
  fMixer->songChanged();
  for (ArrOverview* o : fOverviews) o->songOpened();
  for (ArrMapPanel* m : fMaps) m->songChanged();
  loud.reset();
  fOrbit->beat(0, fSong.get());
  analysers.songChanged();
  viz.songChanged();
  return true;
}

void ArrangeScreen::measureTones() {
  if (!fSong || fTone || !measureLook.tone) return;
  auto j = std::make_unique<ToneJob>();
  for (auto& [id, P] : fSong->peaks) {
    if (P.n() == 0 || (int)P.tone.size() == P.n() || fToneTried.count(id)) continue;
    const std::string wav = fSong->wavPath(id);
    if (wav.empty()) continue;
    fToneTried.insert(id);
    j->items.push_back({id, wav, P.n(), {}});
  }
  if (j->items.empty()) return;
  j->song = fSong.get();
  j->th = std::thread([j = j.get()] {
    for (auto& it : j->items) {
      files::Pcm p;
      std::string err;
      if (j->stop) break;
      if (files::readAudio(it.wav, p, err)) it.tone = song::toneOf(p.L, p.R, p.sr, it.n, &j->stop);
    }
    j->done = true;
  });
  fTone = std::move(j);
  wake();
}

void ArrangeScreen::tonesChanged() {
  if (fTonesOn == measureLook.tone) return;
  fTonesOn = measureLook.tone;
  fTimeline->dropPictures();
  fTimeline->invalidate();
  measureTones();
}

void ArrangeScreen::takeTones() {
  std::unique_ptr<ToneJob> j = std::move(fTone);
  bool any = false;
  if (fSong && j->song == fSong.get())
    for (auto& it : j->items) {
      auto p = fSong->peaks.find(it.buf);
      if (p != fSong->peaks.end() && !it.tone.empty() && p->second.n() == (int)it.tone.size()) { p->second.tone = std::move(it.tone); any = true; }
    }
  if (any) { fTimeline->dropPictures(); fTimeline->invalidate(); }
  measureTones();  // audio that came in meanwhile
}

void ArrangeScreen::songChanged(bool reload) {
  if (fMixHeld == "ms") fMixHeld.clear();
  fMixPush = false;
  measureTones();
  for (ArrOverview* o : fOverviews) o->drop();
  for (ArrMapPanel* m : fMaps) m->songEdited();
  fPartPlay.refresh();
  fLaunch.refresh(!reload);               // launched tracks go on with their clips, edited or not
  fClipsV->refresh();
  fLive->refresh();
  if (fPiano) fPiano->songChanged();
  updateChordRow();
  fTempoHead->beatTo(fBeat);
  mixFollows();
  updateLiveValues(fBeat);
  syncSectionRow();
  if (fPartPlay.on() || fLiveH > 0) livePartsChanged();
  if (stageWin) stageWin->sync();
  for (auto& w : liveWatch) w.second();
  refreshButtons();
  if (reload) reloadEngine();
  else pushAuto();
  if (onSettle) onSettle();
  viewChanged();
  fHeaders->invalidate();
  if (View* w = hdrWindow()) w->invalidate();
  if (onSongChanged) onSongChanged();
  if (onClipsChanged) onClipsChanged();  // task NGP clipfx
}

void ArrangeScreen::reloadEngine() {
  if (!fSong) return;
  if (onSound) onSound();
  if (fEngine->loading()) { fReloadAgain = true; wake(); return; }
  fReloadAt = 0;
  std::error_code ec;
  std::filesystem::create_directories(fWorkDir, ec);
  prepareWarps();
  syncLiveTracks();  // before the scene, so the first load already knows them
  const fm::Value scene = fSong->sceneLive(48000, fWorkDir + "/audio");
  { auto l = fSong->sendLinks(); fLinks = {l.begin(), l.end()}; }
  fEngine->setTempo(fSong->tempo);
  fSentAtLoad = fLaunch.sent;
  fStatus->setText(fEngine->name() + ": loading…");
  ++stats.loads;
  // task W2-C: 421Thalamus takes what differs from the scene it plays, everything else goes on (parts/edit.inc)
  const bool other = fOtherSong;
  fOtherSong = false;
  if (onBeforeLoad) onBeforeLoad(other);
  fEngine->loadScene(scene, fWorkDir, other, [this, other](bool ok, std::string res) {
    stats.loadOk = ok;
    if (!ok && other) fOtherSong = true;
    stats.lastLoad = res;
    if (!ok && res.find("\"exporting\":true") != std::string::npos) {  // an export or the assistant's listening runs: load after it
      fStatus->setText(fEngine->name() + ": rendering…");
      fReloadAt = -1;  // tick() sets the time
      ++stats.loadsLater;
      fReloadAgain = false;
      wake();
      return;
    }
    if (fSong) { hRestoreLoop(); fPartPlay.refresh(true); if (fLaunch.sent != fSentAtLoad) fLaunch.resend(); pushAuto(true); sendSectionMix(true); }
    hearLoaded();
    if (size_t p = res.find("\"rate\":"); ok && p != std::string::npos) dev::setSoundRate(std::atof(res.c_str() + p + 7));
    fStatus->setText(ok ? fEngine->name() + (fEngine->hasSound() ? ": ready" : "") : "Sound: " + utf8::cut(res, 120));
    if (!ok && window()) window()->notify("421Thalamus could not load the song: " + utf8::cut(res, 200), kMustSee);
    if (fReloadAgain) { fReloadAgain = false; reloadEngine(); }
  });
  wake();
}

void ArrangeScreen::wake() { animate(); }

void ArrangeScreen::markTrack(const std::string& id) {
  if (id == fMarkTrack) return;
  fMarkTrack = id;
  fHeaders->invalidate();
}

void ArrangeScreen::showRow(int t) {
  if (!fSong || t < 0 || t >= (int)fSong->tracks.size() || fSong->tracks[t].hidden) return;
  const float top = rowTop(t), h = rowHeight(t), room = fTimeline->frame().height();
  if (room <= 0 || (top >= fV.y0 && top + h <= fV.y0 + room)) return;
  fV.y0 = std::max(0.f, top - std::max(0.f, (room - h) / 2));
  viewChanged();
}

// how far a hand moves the first track down: most of the view while there are few tracks, less as they fill it, and
// nothing once they are well taller than it (Ilja, 26 Dec 2026)
float ArrangeScreen::roomAbove() const {
  const float viewH = fTimeline->frame().height();
  if (viewH <= 0) return 0;
  const float tracks = fRowY.empty() ? 0 : fRowY.back() - kBand;  // without the Master row, which is always there
  return kAbove * viewH * std::clamp(1 - tracks / (kAboveEnd * viewH), 0.f, 1.f);
}

void ArrangeScreen::viewChanged() {
  ++phEpoch;
  float maxY = std::max(0.f, contentHeight() - fTimeline->frame().height() + 40);
  // to the right the view goes on freely, at every zoom: the song's end is no wall (Ilja, 22 Dec 2026)
  // before bar 1 there is empty space (Ilja, 23 Dec 2026): a hand moves the view there until the song's
  // start is near the right edge; what places the view by itself stops at bar 1, as before.
  double lo = 0;
  if (fSong && !fSong->liveOn) {
    const double farLeft = -0.9 * timelineWidth() / fV.ppb;
    lo = std::max(farLeft, fRoam ? farLeft : std::min(0.0, fRoamX0));
  }
  // up and down a zoom leaves the tracks where they are, also with empty space around them (Ilja, 23 Dec 2026). A hand
  // moves them down into empty space too, as far as roomAbove() allows (Ilja, 26 Dec 2026); what places the view by itself
  // adds none
  const float viewH = fTimeline->frame().height(), top = 0;
  float loY = std::min(top, fRoamLo), hiY = std::max(maxY, fRoamHi);
  if (fRoamY && !(fSong && fSong->liveOn)) {
    loY = std::min(top, -0.9f * viewH);
    hiY = std::max(maxY, contentHeight() - 0.1f * viewH);
  }
  if (fRoamTop && !(fSong && fSong->liveOn)) loY = std::min(loY, -roomAbove());
  fRoam = fRoamY = fRoamTop = false;
  fV.x0 = std::clamp(fV.x0, lo, (fSong ? fSong->allEnd : 64) + kPastEnd);
  fV.y0 = std::clamp(fV.y0, loY, hiY);
  fRoamLo = std::min(top, fV.y0);
  fRoamHi = std::max(maxY, fV.y0);
  if (fSong && fSong->liveOn) clampLive();
  fHeaders->viewMoved();
  fHeadTools->scrollOff.fY = -fV.y0;
  if (fAutoHold) fAutoHold->scrollOff.fY = -fV.y0;
  modesScroll();
  // no layout: the timeline and the headers under them are drawn again below
  fRoamX0 = std::min(0.0, fV.x0);
  fTimeline->invalidate();
  fRuler->invalidate();
  fHeaders->invalidate();
  for (ArrOverview* o : fOverviews) o->invalidate();
  fHeaders->placeMeters();
  if (fPiano) fPiano->syncFromArrange();
  if (fAudioBar) fAudioBar->place();
  if (fRangeBox) fRangeBox->changed();
  if (inClip) inClip->place();
  if (autoEd) autoEd->place();
  if (fWarpBar) fWarpBar->place();
  if (chordRow && !chordRow->hidden()) chordRow->invalidate();
  if (fTempoRow && !fTempoRow->hidden()) fTempoRow->invalidate();
  if (sectionRow && !sectionRow->hidden()) sectionRow->invalidate();
  if (arcRow && !arcRow->hidden()) arcRow->invalidate();
  if (onInClip) onInClip();
}

void ArrangeScreen::showArcRow(bool on) {
  if (on == !arcRow->hidden()) { arcRow->invalidate(); return; }
  arcRow->setHidden(!on);
  arcHead->setHidden(!on);
  relayout();
}

double ArrangeScreen::tempoShown(double beat) const { return playing() ? fSong->tempo.bpmAt(beat) : fSong->bpm; }

void ArrangeScreen::updateChordRow() {
  const bool on = fSong && !chordRowOff && (chordRowOn || !fSong->chords().empty());
  if (on == !chordRow->hidden()) { chordRow->invalidate(); return; }
  chordRow->setHidden(!on);
  fChordSpacer->setHidden(!on);
  relayout();
}

void ArrangeScreen::scrollBy(double beats, float dy) {
  if (fSongOv->isOpen()) { fSongOv->panBy(float(beats * fV.ppb), dy); return; }
  fSongOv->land();
  if (beats != 0 && playing() && follow) { fUserScrollT = now(); if (!followResume) fFollowHeld = true; }
  if (dy != 0) endNameEdit();
  fV.x0 += beats;
  if (beats != 0) roam();
  if (dy != 0) roamTop();
  fV.y0 += dy;
  viewChanged();
}

void ArrangeScreen::zoomAt(double f, float x) { zoomTo(f, fV.x0 + x / fV.ppb, fV.y0, false); }
void ArrangeScreen::zoomView(double f, float x, float y, bool tall) {
  if (fSongOv->isOpen()) fSongOv->zoomBy(f, x, y);
  else zoomTo(f, fV.x0 + x / fV.ppb, fV.y0 + y, tall);
}
ArrangeScreen::ZoomBy ArrangeScreen::zoomBy(const ScrollEvent& e) const {
  uint32_t m = e.mods;
  // the Mac's Control key alone; in a pinch the app says kCtrl for the pinch itself, and kCmd too when Control is held
  if (wheel.otherControl && m == (e.pinch ? kCtrl | kCmd : kCtrl)) return ZoomBy::Other;
  if (m & kCmd) m = (m & ~(uint32_t)kCmd) | kCtrl;
  if (e.pinch) {  // a pinch stands for the zoom key: only what is held besides it counts
    const uint32_t k = m & ~(uint32_t)kCtrl;
    if (wheel.otherControl && k == kShift) return ZoomBy::Other;
    if (k && (k == wheel.other || m == wheel.other)) return ZoomBy::Other;
    return k && (k == wheel.height || m == wheel.height) ? ZoomBy::Height : ZoomBy::Style;
  }
  if (!m) return ZoomBy::None;
  if (m == wheel.zoom) return ZoomBy::Style;
  if (m == wheel.height) return ZoomBy::Height;
  if (m == wheel.side) return ZoomBy::None;
  if (m == wheel.other) return ZoomBy::Other;
  // a Windows touchpad sends a pinch as Ctrl + wheel, so with the height key held both are down
  return wheel.zoom && wheel.height && m == (wheel.zoom | wheel.height) ? ZoomBy::Height : ZoomBy::None;
}
bool ArrangeScreen::zooming() const {
  for (const ArrOverview* o : fOverviews) if (o->gliding()) return true;
  return fTimeline->wheelZooms() || fPicMove.on;
}

void ArrangeScreen::zoomTo(double f, double beat, float y, bool tall) {
  if (!(f > 0)) return;
  if (fSongOv->isOpen()) { fSongOv->zoomAround(f, beat); return; }
  fSongOv->land();
  if (playing() && follow) { fUserScrollT = now(); if (!followResume) fFollowHeld = true; }
  if (editingAudio()) f = fAudioBar->zoom(f);
  const double p0 = fV.ppb;
  const bool over = canOverview();  // zooming out ends where the song overview begins
  if (tall && !collapsed) tallFrom(p0);
  double p = std::clamp(p0 * f, std::min(over ? fSongOv->farEnd(tall) : kPpbMin, p0), std::max(kPpbMax, p0));
  const double past = over && f < 1 && p > p0 * f ? p0 * f / p : 1;  // the rest of this zoom goes into the overview
  if (picOn() && picFp > 0) {  // task WLP5c: the page's picZoomF: 0.45x..8x of the fit while the note editor is in the clip
    const double lo = picFp * 0.45, hi = picFp * 8;
    if (f < 1 && p < lo) p = std::min(p0, lo);
    if (f > 1 && p > hi) p = std::max(p0, hi);
  }
  const double r = p / p0;
  const bool inSong = fV.x0 >= 0;
  const float inX = float((beat - fV.x0) * p0), inY = y - fV.y0;
  if (std::fabs(std::log(r)) < (past < 1 ? 1e-5 : 1e-9)) { if (past < 1) fSongOv->pushed(past, inX, inY, tall && !collapsed, false); return; }
  const float w = timelineWidth(), h = std::max(1.f, fTimeline->frame().height());
  const double fx = std::clamp((beat - fV.x0) * p0 / w, 0.0, 1.0);
  const float fy = std::clamp((y - fV.y0) / h, 0.f, 1.f);
  fV.ppb = p;
  fLiveFit = false;
  fV.x0 = beat - fx * w / p;
  // the point under the pointer stays there, whatever is around it: nothing slides to the song's start or the first track
  // (Ilja, 23 Dec 2026). Only an editor open in a clip keeps to the song
  if (!over && inSong) fV.x0 = std::max(0.0, fV.x0);
  else roam();
  if (tall && !collapsed) growRows(r, y, fy * h);
  viewChanged();
  if (past < 1) fSongOv->pushed(past, inX, inY, tall && !collapsed, true);
}

void ArrangeScreen::tallFrom(double ppb) {
  if (fTallPpb != ppb || fTallRow.shown != fV.scale) fTallRow = {fV.scale, fV.scale};
  if (fTallPpb != ppb || fTallLane.shown != fV.laneH) fTallLane = {fV.laneH, fV.laneH};
}
void ArrangeScreen::growRows(double f, float y, float inView) {
  const RowPos at = rowAt(y);
  const bool inTracks = fV.y0 >= 0;
  fTallRow.raw *= f;
  fTallLane.raw *= f;
  fTallRow.shown = fV.scale = std::clamp((float)fTallRow.raw, minTrackScale(), maxTrackScale());
  fTallLane.shown = fV.laneH = std::clamp((float)fTallLane.raw, 14.f, std::max(180.f, fTimeline->frame().height()));
  fTallPpb = fV.ppb;
  updateRows();
  fV.y0 = yAt(at) - inView;
  if (canOverview()) fRoamY = true;
  else if (inTracks) fV.y0 = std::max(0.f, fV.y0);  // an editor is open in a clip
}
void ArrangeScreen::tallerAt(double f, float y) {
  if (!(f > 0) || collapsed) return;
  // at the tracks' limit nothing goes on, so turning back works at once
  const float to = std::clamp(fV.scale * (float)f, minTrackScale(), maxTrackScale());
  if (to == fV.scale) return;
  endNameEdit();
  tallFrom(fV.ppb);
  growRows(to / fTallRow.raw, y, y - fV.y0);
  viewChanged();
}

double ArrangeScreen::wheelZoom(float dy) const { 
  // up = closer, as in the old app (dy > 0: the wheel turned up); a hard turn counts for 60 points at most
  return std::exp((wheel.invert ? -1 : 1) * std::clamp(dy, -60.f, 60.f) * 0.0085 * wheel.speed);
}
// where the zoom stands still: under the mouse, or at the playhead while that is in view (Settings > Arrange > Zoom around)
float ArrangeScreen::zoomX(float mouse) const {
  if (!wheel.atPlayhead) return mouse;
  const float x = float((beatNow() - fV.x0) * fV.ppb);
  return x >= 0 && x <= fTimeline->frame().width() ? x : mouse;
}
void ArrangeScreen::setDensity(const std::string& id) {
  const float h = id == "roomy" ? 117.f : id == "today" ? 96.f : 74.f, was = fV.rowH;
  if (h == was) return;
  fV.rowH = fV.groupH = h;
  // tracks somebody made taller or lower keep their height; a height that comes from zooming like a picture goes along
  if (std::fabs(fV.scale - 1) > 0.01f && fV.scale != fTallRow.shown) fV.scale = std::clamp(fV.scale * was / h, minTrackScale(), maxTrackScale());
  updateRows();
  viewChanged();
}
float ArrangeScreen::maxTrackScale() const { return std::max(240.f, fTimeline->frame().height()) / fV.rowH; }
void ArrangeScreen::setTrackScale(float k) {
  k = std::clamp(k, minTrackScale(), maxTrackScale());
  if (k == fV.scale) return;
  fV.scale = k;
  updateRows();
  viewChanged();
}

void ArrangeScreen::togglePlay() { playing() ? pressStop() : play(fCursor); }
void ArrangeScreen::pressStop() {
  const bool song = playing() && !fLaunch.only();  // where only clips play, the song's playhead did not move
  const double at = fBeat;
  stop();
  if (stopStays && song) locate(at);
}
void ArrangeScreen::play(double beat) {
  if (!fSong) return;
  if (std::exchange(fPlayEnd, -1) >= 0) restLoop(false);
  const bool was = playing();
  if (fSong->liveOn && beat >= fSong->liveBeats()) beat = 0;
  beat = fPartPlay.playFrom(beat);
  if (fPartPlay.on()) { if (was) liveLog.jumped(beat); else liveLog.started(beat); }
  syncLiveTracks();
  if (!was && fMode == Mode::Clips) clipOnly();   // the song's own clips stay quiet
  const double cin = !was && countIn ? countIn() : 0;  // task NGP6: the count-in (ms of head start; 0 = none)
  if (cin > 0) fEngine->playIn(beat, cin); else fEngine->play(beat);
  if (cin > 0 && fRuler && window()) {  // the count-in's beats show over the playhead (arrange/playhead.h)
    const double at = std::max(0.0, beat);
    const song::SigMap::Pos p = fSong->sigs.pos(at);
    phFx.cinBeat = 60.0 / std::max(20.0, fSong->tempo.bpmAt(at)) * (p.sig ? 4.0 / p.sig->d : 1);
    phFx.cinBeats = p.sig ? p.sig->n : 4;
    phFx.cinLen = cin / 1000;
    phFx.cinT = window()->now();
    phFx.cinAt = -1;
  }
  fStarting = fFresh = !was;
  fFreshAt = -1;
  fFreshBeat = beat;
  fStartingAt = -1;
  fLaunch.transport = fPartPlay.transport = true;
  fPlayBtn->setOn(true);
  fPlayBtn->setText("❚❚ Stop");
  frameStateChanged();
  phKick();
  wake();
  if (onPlace) onPlace();
}
void ArrangeScreen::clipOnly() {
  if (!fSong || playing() || fLaunch.only()) return;
  fLaunch.enterOnly();
  hRestoreLoop();
  if (fOnlyTold || !window()) return;
  fOnlyTold = true;
  window()->notify(fMode == Mode::Clips ? "Only the clips you launch play here. The song stays silent until you go back to the arrangement."
                                        : "Only the loop plays. Play goes back to the song, Space stops.", 0);
}
bool ArrangeScreen::hPress(const std::string& track, const std::string& scene) {
  const bool was = playing();
  if (!was) clipOnly();
  if (fLaunch.press(track, scene, was ? fBeat : fCursor)) return true;
  if (!was && !playing() && fLaunch.only()) { fLaunch.leaveOnly(); hRestoreLoop(); }
  return false;
}
int ArrangeScreen::hScene(const std::string& scene) {
  const bool was = playing();
  if (!was) clipOnly();
  const int n = fLaunch.launchScene(scene, was ? fBeat : fCursor);
  if (!n && !was && fLaunch.only()) { fLaunch.leaveOnly(); hRestoreLoop(); }
  return n;
}
void ArrangeScreen::pressPlay() {
  const bool song = playing() && fLaunch.only() && fMode != Mode::Clips;
  togglePlay();
  if (song) play(fCursor);
}
void ArrangeScreen::stop() {
  if (!playing()) fEngine->send("{\"cmd\":\"stop\",\"hush\":true}", nullptr);  // Stop again ends every tail and held note (Ilja 14 Dec 2026)
  fEngine->stop();
  fStarting = false;
  phFx.cinT = -1;
  phKick();
  fSlotRec.stopped();
  if (fPartPlay.transport) { fPartPlay.transport = false; fPartPlay.stopped(); }
  if (fLaunch.transport) {
    const bool only = fLaunch.only();
    fLaunch.stopped(fBeat);
    if (only) { hRestoreLoop(); fBeat = fCursor; fClock->set(fBeat, fSong.get()); }  // the song's playhead never moved
  }
  if (std::exchange(fPlayEnd, -1) >= 0) { restLoop(false); locate(fCursor); }  // only the marquee was played: back to where it was
  fPlayBtn->setOn(false);
  fPlayBtn->setText("▶ Play");
  if (fSong && fSong->liveOn) fLive->beatTo(fBeat, false);  // a waiting page length goes in now
  frameStateChanged();
  wake();
  if (onPlace) onPlace();
  if (onSettle) onSettle();
}
void ArrangeScreen::home() {
  locate(0);
  if (fV.x0 != 0) { fV.x0 = 0; viewChanged(); }
}
void ArrangeScreen::stopPress() {
  const auto t = std::chrono::steady_clock::now();
  const bool fast = t - fStopAt < std::chrono::milliseconds(320);
  fStopAt = t;
  if (playing()) { pressStop(); return; }
  fEngine->stop();  // pressed while stopped: ends every sound that still rings
  if (fast) home();
}
void ArrangeScreen::locate(double b) {
  fTimeline->stopGlide();
  const double from = fBeat;
  fCursor = std::max(0.0, b);
  if (fRuler && phLook.streak && !fPhHeld && !Tween::instant && window() && fSong && !fSong->liveOn && std::fabs((fCursor - from) * fV.ppb) >= 36) {
    phFx.jumpFrom = from;  // a jump leaves a short streak from the old place (not while it is dragged)
    phFx.jumpTo = fCursor;
    phFx.jumpT = window()->now();
    phKick();
  }
  if (playing()) { fCursor = fPartPlay.playFrom(fCursor); if (fPartPlay.on()) liveLog.jumped(fCursor); fEngine->play(fCursor); fLaunch.jumped(fCursor); }
  else { fBeat = fCursor; fTimeline->playheadTo(fBeat); fRuler->playheadTo(fBeat); overviewsTo(fBeat); fSongOv->playheadTo(fBeat); fClock->set(fBeat, fSong.get()); fTempoHead->beatTo(fBeat); fOrbit->beat(fBeat, fSong.get()); updateLiveValues(fBeat); fMixer->playheadMoved(); }
  if (autoEd) autoEd->playheadTo(fBeat);
  if (!playing()) { mixFollows(); sendSectionMix(); }
  wake();
  if (onPlace) onPlace();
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
  if (fSongOv->isOpen()) fSongOv->overlayMoved();
  wake();
}
void ArrangeScreen::jumpToPlayhead() {
  fV.x0 = std::max(0.0, fBeat - timelineWidth() * (followMode == "center" ? 0.5 : 0.1) / fV.ppb);
  fUserScrollT = -1e9;
  fFollowHeld = false;
  viewChanged();
}
std::vector<MenuItem> ArrangeScreen::followItems() {
  std::vector<MenuItem> items;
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
  return items;
}
void ArrangeScreen::followMenu(SkPoint at) {  // the Follow button's menu
  if (!window()) return;
  std::vector<MenuItem> items;
  MenuItem head; head.label = "Follow the playhead"; head.disabled = true; items.push_back(head);
  for (MenuItem& m : followItems()) items.push_back(std::move(m));
  MenuItem jump; jump.label = "Jump to playhead"; jump.run = [this] { jumpToPlayhead(); }; items.push_back(jump);
  if (onPlayheadLook) { MenuItem look; look.label = "Playhead settings…"; look.run = [this] { onPlayheadLook(); }; items.push_back(look); }
  openMenu(*window(), items, at);
}
void ArrangeScreen::phKick() { if (fRuler) fRuler->animate(); }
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
  if (fSong->liveOn) { hNotify("The Live page always loops. Choose its length in the bar above the tracks.", 0); return; }
  if (clipLoop()) { setLoopNow(!picLoopOn, picLoopA, picLoopB); loopDone(); return; }
  double a = fSong->loopA, b = fSong->loopB;
  if (!(b > a)) { a = fSong->sigs.pos(fCursor).start; b = a + 16; }
  fSong->setLoop(!fSong->loopOn, a, b);
  hRestoreLoop();
  fLoopBtn->setOn(fSong->loopOn);
  if (onSound) onSound();
  if (onSettle) onSettle();
  refreshButtons();
  fTimeline->invalidate();
  fRuler->invalidate();
  for (ArrOverview* o : fOverviews) o->invalidate();
}
void ArrangeScreen::loopTo(bool on, double a, double b) {
  if (!fSong || !(b > a) || fSong->liveOn) return;
  if (clipLoop()) { setLoopNow(on, a, b); loopDone(); return; }
  fSong->setLoop(on, a, b);
  loopShown();
  if (onSound) onSound();
  if (onSettle) onSettle();
  refreshButtons();
  fTimeline->invalidate();
  fRuler->invalidate();
  for (ArrOverview* o : fOverviews) o->invalidate();
}
void ArrangeScreen::loopShown() {
  hRestoreLoop();
  bool on = false;
  double a, b;
  if (loopNow(on, a, b)) fLoopBtn->setOn(on);
  fRuler->invalidate();
  for (ArrOverview* o : fOverviews) o->invalidate();
  fTimeline->invalidate();
  if (fPiano) fPiano->loopChanged();
}
void ArrangeScreen::setLoopNow(bool on, double a, double b) {
  if (!fSong) return;
  if (!clipLoop()) fSong->setLoop(on, a, b, true);
  else if (b > a) { picLoopOn = on; picLoopA = a; picLoopB = b; picLoopDrawn = true; }
  else picLoop = picLoopOn = false;  // taken away: the song's own again
  loopShown();
}
void ArrangeScreen::loopDone() {
  if (!clipLoop()) { fSong->endGesture(); edited(false); }
  refreshButtons();
}
void ArrangeScreen::openClipLoop(double a, double b) {
  picLoop = picLoopOn = true;
  picLoopDrawn = false;
  picLoopA = a;
  picLoopB = b;
  hEngineLoop(true, a, b);
  loopShown();
}
void ArrangeScreen::closeClipLoop() {
  picLoop = picLoopOn = picLoopDrawn = false;
  loopShown();
}
bool ArrangeScreen::followClip(double a, double b) {
  if (!clipLoop() || picLoopDrawn || !(b > a) || (picLoopA == a && picLoopB == b)) return false;
  picLoopA = a;
  picLoopB = b;
  if (picLoopOn) hEngineLoop(true, a, b);
  loopShown();
  return true;
}
void ArrangeScreen::setBpm(double v) {
  if (!fSong) return;
  const bool live = fTempoGrab >= 0;  // a drag on the number: one undo step, and the tempo change it began on
  if (playing() && fSong->tempo.on()) {  // the number shows the tempo at the playhead: change that one
    auto L = fSong->tempo.pts;
    size_t i = L.size() - 1;
    while (i > 0 && L[i].b > (live ? fTempoGrab : fBeat)) --i;
    if (std::fabs(L[i].bpm - v) < 1e-9) return;
    L[i].bpm = v;
    if (fSong->setTempoMap(L, live)) songChanged(true);
    return;
  }
  if (std::fabs(v - fSong->bpm) < 1e-9) return;
  fSong->setBpm(v, live);
  fOrbit->beat(fBeat, fSong.get());
  songChanged(true);  // the engine takes the tempo with the scene (seamless reload while playing)
  // set from elsewhere (tap tempo, a controller): the number in the bar shows it at once
  if (!live && !fTempo->editing() && std::fabs(fTempo->value() - tempoShown(fBeat)) > 1e-9) fTempo->setValue(tempoShown(fBeat));
}
void ArrangeScreen::toggleTrack(int t, const char* key) {
  if (!fSong || t < 0 || t >= (int)fSong->tracks.size()) return;
  const song::Track& k = fSong->tracks[t];
  bool on = std::string(key) == "mute" ? !k.mute : !k.solo;
  const std::vector<double> was = fSong->liveVols();
  const std::vector<char> wasHeard = fSong->heard();
  const bool mute = std::string(key) == "mute";
  fSong->setTrackFlag(t, key, on);
  flagsChanged(was, wasHeard, {t}, mute);
}

void ArrangeScreen::rowLookChanged(int t, bool clipsToo) {
  const int n = (int)fRowY.size() - 1;  // rows; fRowY[n] = where the Master row starts
  if (t < 0 || t >= n || heldRow >= 0 || laneSlide || shiftOf(t) != 0) {  // rows on the move: all of it
    fHeaders->invalidate();
    if (clipsToo) fTimeline->invalidate();
    return;
  }
  // Whole rows, never a part of one: an area that cuts through a button or a letter draws its edge pixels a shade
  // differently from a full redraw. The header takes the rows next to it along, as far as a lit button's light reaches.
  const float reach = 48;
  int a = t, b = t;
  while (a > 0 && fRowY[t] - fRowY[a] < reach) --a;
  while (b < n - 1 && fRowY[b + 1] - fRowY[t + 1] < reach) ++b;
  const float top = fRowY[a] - fV.y0, bottom = b == n - 1 ? std::max(fHeaders->area().bottom(), fRowY[n] - fV.y0) : fRowY[b + 1] - fV.y0;
  fHeaders->invalidate(SkRect::MakeLTRB(0, top, fHeaders->bounds().width(), bottom));
  if (clipsToo) fTimeline->invalidate(SkRect::MakeLTRB(0, fRowY[t] - fV.y0, fTimeline->bounds().width(), fRowY[t + 1] - fV.y0));
}

void ArrangeScreen::clearSolos() {
  if (!fSong) return;
  const std::vector<double> was = fSong->liveVols();
  const std::vector<char> wasHeard = fSong->heard();
  if (!fSong->clearSolos()) return;
  fTimeline->invalidate();
  fHeaders->invalidate();
  refreshButtons();
  if (!fMixer->hidden()) fMixer->valuesChanged();
  sendLevels(was, wasHeard);
  if (onMix) onMix();
}

void ArrangeScreen::levelsNow(const std::vector<double>& was) {
  sendLevels(was, fSong->heard());
  pushAuto();  // a volume lane has the match in its map
}

// Mute and Solo change only how loud tracks are, so the engine gets those levels as live values, like a fader in the hand.
// Before, every click built the whole song for the engine again: 17 to 29 ms of the frame with 64 tracks (benchmark B1,
// 23 Dec 2026). Levels that come this way are marked in the engine, so the next scene sets them again (parts/edit.inc).
void ArrangeScreen::sendLevels(const std::vector<double>& was, const std::vector<char>& wasHeard) {
  // not while the engine has no scene of this song yet or another one is on its way, and not in clip-only play (there the
  // scene decides which tracks sound): then the scene goes as before
  if (!stats.loads || !stats.loadOk || fEngine->loading() || fReloadAgain || fReloadAt != 0 || fOtherSong || fSong->playOnly ||
      !fSong->playClips.empty() || was.size() != fSong->tracks.size()) {
    reloadEngine();
    return;
  }
  if (const std::string l = fSong->levelParams(was); !l.empty()) { fEngine->params(l); ++stats.levelsSent; }
  // a volume lane (or a modulator on a volume) must not open a muted track, and an unmuted one gets it back: the list of
  // lanes goes again, but only when a track that changed has one (making the list is the costly part of a click)
  const std::vector<char> heard = fSong->heard();
  bool lanes = heard.size() != wasHeard.size();
  for (size_t i = 0; i < heard.size() && !lanes; ++i) {
    if (heard[i] == wasHeard[i]) continue;
    const std::string pid = "t:" + fSong->tracks[i].id + ":vol";
    lanes = std::count(fAutoPids.begin(), fAutoPids.end(), pid) || std::count(fAutoSilent.begin(), fAutoSilent.end(), pid);
  }
  if (lanes || fSong->mixesOn()) pushAuto();
  mixFollows();
  if (onSound) onSound();
  if (onSettle) onSettle();
}

void ArrangeScreen::setOvers(std::map<std::string, std::vector<double>> o) {
  if (o == fOvers) return;
  // only the new ticks redraw, so a clipping song does not redraw the tracks while it plays
  bool all = !fSong;
  for (auto& [id, was] : fOvers) { auto it = o.find(id); all = all || it == o.end() || it->second.size() < was.size(); }
  if (!all)
    for (auto& [id, now] : o) {
      const int ti = fSong->trackIndex(id);
      auto it = fOvers.find(id);
      if (ti < 0) continue;
      for (double b : now)
        if (it == fOvers.end() || !std::binary_search(it->second.begin(), it->second.end(), b))
          fTimeline->invalidate(SkRect::MakeXYWH(fTimeline->xOf(b) - 3, fRowY[(size_t)ti] - fV.y0, 7, 9));
    }
  fOvers = std::move(o);
  if (all) fTimeline->invalidate();
}

bool ArrangeScreen::tick(double now) {
  ++stats.ticks;
  const bool onBeat = !window() || window()->beat(now);  // levels and numbers change with everything else that moves
  for (auto& d : fDocks) { stepMapPeek(*d, now); stepMapSlide(*d, now); }
  stepShelf(now);
  const bool sliding = stepLiveScreen(now);
  const bool wasLoading = fEngine->loading();  // before poll(): a load that finishes right after it is answered next frame
  fEngine->poll();
  analysers.settle();
  if (fReloadAt < 0) fReloadAt = now + 1;
  else if (fReloadAt > 0 && now >= fReloadAt) reloadEngine();
  viz.settle();
  const bool pl = fEngine->playing();
  if (fStarting) {  // the engine starts on its own thread, often after this frame (at most 5 s, then it did not start)
    if (fStartingAt < 0) fStartingAt = now;
    if (pl || now - fStartingAt > 5) fStarting = false;
  }
  if (fMixPush) mixFollows();
  if (fSong && (pl || fWasPlaying)) {
    double b = fEngine->beat(now);
    if (pl) { fPartPlay.update(); roundsMoved(); liveLog.follow(*fSong, fPartPlay, fSong->dragging()); } else if (fPartPlay.transport && !fStarting) { fPartPlay.transport = false; fPartPlay.stopped(); }
    if (!pl) b = fBeat;  // stopped: the playhead stays where it was heard last
    else if (fFresh) {   // the engine's first answers after Play can still be the place where it stopped before
      if (fFreshAt < 0) fFreshAt = now;
      if (std::fabs(b - fFreshBeat) < 2 || now - fFreshAt > 0.5) fFresh = false; else b = fFreshBeat;
    }
    b = hearBeat(b, pl);
    if (pl && !fFresh && fPlayEnd >= 0 && b >= fPlayEnd) { stop(); return true; }  // Option+Space: the marquee is over
    const bool alone = !fHear->id.empty();  // one clip is listened to: the song itself stands
    fBeat = b;
    const bool only = pl && fLaunch.only();  // only launched clips play: the song's playhead stays where it was
    if (!only) {
      fTimeline->playheadTo(b);
      fRuler->playheadTo(b);
      overviewsTo(b);
      fSongOv->playheadTo(b);
      if (fPartPlay.on()) { fLiveRow->beatTo(b); fTimeline->heldTo(); }
      if (stageWin) stageWin->beatTo(b);
    }
    fPiano->playheadTo(b);
    // task SPB: the numbers (clock, the lanes' values in the headers) go with the meters, 30 a second: the frames between
    // only move the playhead
    const bool numbers = !pl || (now - fLastMeterT >= MeterView::gapNow() && onBeat);
    if (numbers) {
      fClock->playing(pl);
      fClock->set(b, fSong.get());
      curveStep(b, now);
      if (fMetro) fMetro->beatAt(b, pl && cmdOn && cmdOn("transport.metronome"));
      loopSignTo(b, pl && !only);
      playBeatTo(b, pl);
      tabSignTo(b, now, pl);
      fTempoHead->beatTo(b);
      if (fSong->tempo.on() && !fTempo->editing() && fTempoGrab < 0) fTempo->setValue(tempoShown(b));
    }
    mixFollows();
    if (numbers) mixGlide();
    if (!pl) sendSectionMix(true);
    if (pl && !only && !alone && !fSong->liveOn && !fPartPlay.on()) skipStep(b); else fSkipArm = false;
    if (fFlash) flashStep(b, fSong->tempo.bpmAt(b), pl);
    if (pl && !alone) { fLaunch.update(b); fSlotRec.update(b); } else fSlotRec.stopped();
    if (!pl && fLaunch.transport) fLaunch.stopped(b);
    fOrbit->beat(b, fSong.get());
    if (fMode == Mode::Clips) fClipsV->canvas()->beatTo(b);
    if (fMode == Mode::Live) fLive->beatTo(b, pl);
    updateLiveValues(b, numbers);
    if (fRec.active && fRec.letGo > 0 && now >= fRec.letGo) {  // a wheel step over a knob: let go
      fRec.letGo = 0;
      fRec.held = false;
      if (autoMode != AutoRec::Latch) recEnd(autoMode == AutoRec::Write ? fRecMoved : b);
    }
    if (fRec.active) {
      if (pl) {
        for (size_t i = 0; i < fRecAlong.size(); ++i) { std::swap(fRec, fRecAlong[i]); recStep(b); if (fRecAlong.empty()) break; std::swap(fRec, fRecAlong[i]); }
        if (fRec.active) recStep(b);
      } else recEnd(b);
    }
    if (!pl && !fClipW.key.empty()) clipWriteEnd();
    // follow (the web app's five ways). "page" is one full redraw per page; the others scroll every frame while playing
    float x = float((b - fV.x0) * fV.ppb), w = timelineWidth();
    if (pl && !fWasPlaying) { fStayX = std::clamp(x, w * 0.1f, w * 0.9f); fFollowHeld = false; }
    bool waiting = false;  // for a hand in a Map, or one of these
    for (const ArrOverview* o : fOverviews) waiting = waiting || o->holding();
    waiting = waiting || alone || fFollowHeld || !fSongOv->hidden() || fTimeline->holding() || (now - fUserScrollT < 3.0) || fPhHeld;
    if (pl && follow && !only && !fSong->liveOn && !waiting && w > 0) {
      double want = fV.x0;
      if (followMode == "center") want = b - w * 0.5 / fV.ppb;
      else if (followMode == "lead") want = b - w * 0.25 / fV.ppb;
      else if (followMode == "stay") want = b - (fStayX < 0 ? w * 0.25f : fStayX) / fV.ppb;
      else if (followMode == "edge") { if (x > w * 0.85f) want = b - w * 0.85 / fV.ppb; else if (x < 0) want = b - w * 0.1 / fV.ppb; }
      else if (x > w * 0.92f || x < 0) want = b - w * 0.04 / fV.ppb;  // page
      if (fPartPlay.on()) want = liveFollow(b, w);  // the song stays while a part goes round
      want = std::max(0.0, want);
      if (std::fabs((want - fV.x0) * fV.ppb) >= 0.5) {
        fV.x0 = want;
        ++stats.follows;
        viewChanged();
      }
    }
    if (const bool rests = pl && followRests(); rests != fFollowRests) { fFollowRests = rests; fFollowBtn->invalidate(); }
    if (pl && !fWasPlaying) fHeaders->peaksAnew();
    if (!pl && fWasPlaying) { fPlayBtn->setOn(false); fPlayBtn->setText("▶ Play"); frameStateChanged(); }
  }
  if (fEngine->takeReload()) { fLaunch.refresh(false); reloadEngine(); }  // a launch the engine cannot swap in while it plays
  if (fTone && fTone->done) takeTones();
  if (fWarpDone->exchange(0) > 0) reloadEngine();  // a warp render finished: the clip plays from it
  // meters: what the engine measured (30 a second is enough for the eye)
  // (After Stop 60 times a second: the fall of the levels is then all that moves. Everything that falls here goes by the
  // time that passed, not by the number of looks. gapNow is a little under the 30th or 60th of a second: with exactly that,
  // the second frame of a 60 Hz display often came a hair too early and the levels moved 20 times a second, not 30.)
  MeterView::settling = !pl && now >= fHeardT && now - fHeardT < 2.5;  // only while a sound ends: what stands keeps its own rate
  if (fSong && now - fLastMeterT >= MeterView::gapNow() && onBeat) {
    const float k = (float)std::pow(0.6, 30 * std::clamp(now - fLastMeterT, 0.0, 0.1));
    fLastMeterT = now;
    syncLiveTracks();
    std::vector<std::pair<std::string, song::Meter>> m;
    bool changed = false;
    const bool lines = fEngine->meters(m);
    if (pl) fHeardT = now;
    for (auto& [id, v] : m) if (v.l > 1e-4f || v.r > 1e-4f) fHeardT = now;
    // A standing song that has been silent for two seconds: its lines come four times a second and say nothing. They used
    // to push the scrolling pictures on by a column each time, a crawl that never ended.
    const bool rests = !pl && (now - fHeardT > 2 || now < fHeardT);
    if (lines) fLinesT = now;
    if (lines && !rests) {
      if (!pl) {  // the sound was cut or rings out: a level sinks to what is heard, it does not drop there
        auto sink = [k](song::Meter& v, const song::Meter& was) {
          v.l = std::max(v.l, was.l * k < 0.002f ? 0 : was.l * k);
          v.r = std::max(v.r, was.r * k < 0.002f ? 0 : was.r * k);
        };
        for (auto& [id, v] : m) {
          if (id == "@master") sink(v, fMasterNow);
          else if (auto it = fTrackIndex.find(id); it != fTrackIndex.end() && it->second < fMeters.size()) sink(v, fMeters[it->second]);
        }
      }
      for (auto& e : fMeters) e = {};
      for (auto& [id, v] : m) { auto it = fTrackIndex.find(id); if (it != fTrackIndex.end()) fMeters[it->second] = v; }
      for (auto& [id, v] : m)
        if (id == "@master") {  // task WLP2: the Master row's level and its loudness map
          std::vector<std::string> watched;  // the tracks the Maps' spectra draw: the engine sends the sound of three
          for (ArrMapPanel* k : fMaps) {     // task WLP: the Maps' pictures and levels
            k->master(v);
            for (auto& t : k->watching()) if (watched.size() < 3 && std::find(watched.begin(), watched.end(), t) == watched.end()) watched.push_back(t);
          }
          if (fEngine->watching != watched) fEngine->watch(watched);
          fMasterNow = v;
          masterLv = std::max(v.l, v.r);
          masterMeter(v.l, v.r);
          fCapture->mixLevel(masterLv);
          if (pl) {
            const auto [a, b] = master.heard(fBeat, v, masterGainOf(*fSong));
            if (fSongOv->isOpen()) fSongOv->heard(a, b);
            if (b >= a) for (ArrOverview* o : fOverviews) o->heard(a, b);
            if (b >= a) {
              const float k = float(fV.ppb / MasterMap::kPerBeat), my = masterTop() - fV.y0 + kAddH;
              fTimeline->invalidate(SkRect::MakeLTRB(float(a * k - fV.x0 * fV.ppb) - 2, my, float((b + 1) * k - fV.x0 * fV.ppb) + 2, my + fV.masterH - kAddH));
            }
          } else {
            master.stopped();
          }
        }
      if (!fMixer->hidden()) fMixer->metersIn(m);
      changed = true;
    } else if (!pl && (rests || now - fLinesT > 0.1)) {  // no lines (a frame between two of them is no silence): fall to zero
      masterMeter(0, 0);
      fMasterNow.l = fMasterNow.l < 0.003f ? 0 : fMasterNow.l * k;
      fMasterNow.r = fMasterNow.r < 0.003f ? 0 : fMasterNow.r * k;
      for (auto& e : fMeters) { if (e.l > 0 || e.r > 0) changed = true; e.l *= k; e.r *= k; if (e.l < 0.002f) e.l = 0; if (e.r < 0.002f) e.r = 0; }
    }
    const bool redTail = takeReductions(now, pl, k);
    // task WLP: the meter lines carry frames (scopes) while the Mixer or the Map's pictures show them
    // (task MWV: also while keys, a device or a preview sound in a standing song: the Map draws that too; never when silent)
    bool sounds = pl || fSoundAsked || now < fListenUntil;
    for (auto& e : fMeters) if (e.l > 0.001f || e.r > 0.001f) sounds = true;
    bool wantScopes = !fMixer->hidden();
    for (const ArrMapPanel* k : fMaps) wantScopes = wantScopes || (sounds && k->wantsScopes());
    if (fEngine->scopesOn != wantScopes) fEngine->scopes(wantScopes);
    if (!pl && !fMixer->hidden() && fMixer->metersIdle(changed && lines && !rests ? 1 : k)) fMixerTail = true; else if (!pl) fMixerTail = false;
    {
      const song::Meter* mm = nullptr;
      if (lines) for (auto& [id, v] : m) if (id == "@master") mm = &v;
      loud.step(now, mm, pl);
      // a frame that brings no levels leaves them where they are; only a stop lets them end
      if (changed || !pl) static_cast<MixerButton*>(fMixerBtn)->levels(fMeters, fMasterNow.l, fMasterNow.r);
      if (fMini && (changed || !pl)) fMini->levels();
      if (pl) mixerFadersSync();  // automation moves the faders while the song plays
      fSpecTail = analysers.step(now, fBeat, pl);
      viz.step(now);
    }
    if (redTail && !pl) fMixerTail = true;
    if (changed) { ++stats.meterUpdates; fHeaders->peaksIn(); }
    if (fSongOv->isOpen()) fHeaders->metersBehind |= changed;
    else if (changed || fHeaders->metersBehind) fHeaders->metersChanged();
    if (onMeters) onMeters(fBeat, pl, lines && !m.empty() ? &m : nullptr);  // task NGP: clip log, idle listening
  }
  const bool hands = (!fPartTurns.empty() || !fKnobTurns.empty()) && stepPartTurns(now), turning = (!fTurns.empty() && stepTurns(now)) || hands;
  if (pl != fWasPlaying) phKick();  // the song started or ended by itself: the playhead's look follows
  fWasPlaying = pl;
  const bool quick = quickTick(now);
  bool meterTail = false;
  for (auto& e : fMeters) if (e.l > 0 || e.r > 0) meterTail = true;
  if (fSoundAsked) { fSoundAsked = false; fListenUntil = now + 0.6; }  // task MWV: a key was played: wait for its first level
  // the scrolling pictures get every line until the engine has been silent for two seconds, not a handful at each wake
  const bool endsNow = !pl && now - fHeardT < 2 && now - fLinesT < 0.1;
  if (sliding || pl || endsNow || now < fListenUntil || fStarting || quick || wasLoading || turning || fEngine->loading() || meterTail || fReloadAgain || fReloadAt || *fWarpPending > 0 || fMixerTail || fSpecTail || fTone) return true;
  if (fMapJob && fMapJob->done) {
    if (!fMapJob->cells.empty() && fSong) { master.update(*fSong); master.measured(std::move(fMapJob->cells)); redrawOverviews(); }
    else if (window()) window()->notify("The song could not be measured: " + (fMapJob->error.empty() ? std::string("the recording could not be read") : fMapJob->error), 2);
    fMapJob.reset();
    mapRendering = false;
    fTimeline->invalidate();
  }
  if (mapRendering) return true;  // task WLP: the map's offline render answers through poll()
  for (auto& d : fDocks) if (d->slide) return true;   // a Map slides in: a sixth of a second
  wakeAt(now + 0.25);  // a finished load that came between frames
  return false;
}

bool ArrangeScreen::keyUp(const KeyEvent& e) {
  if (e.key == Key::Space && fTimeline->sweeps()) { fTimeline->hold(false); return true; }
  if (e.key != Key::Grave || !crosses) return false;
  crosses = false;
  fTimeline->invalidate();
  return true;
}

// Gain reduction of the song's effects, on the meters' clock. True while a bar still falls after a stop.
void ArrangeScreen::signWatch() {
  const fm::Value root = fSong->store().root();
  if (root.sameNode(fRedOf)) return;
  fRedOf = root;  // the song changed: which effects to read
  std::unordered_map<std::string, std::string> w;
  auto take = [&](const std::vector<song::Fx>& l, const fm::Value& fx) {
    for (size_t i = 0; i < l.size(); ++i) {
      const song::Fx& f = l[i];
      if (!f.on || song::signOf(f.type) == song::Sign::None) continue;
      if (std::string ty = song::signType(fx.at(i)); !ty.empty()) w[f.id] = std::move(ty);  // a Pro EQ that stands still has no sign
    }
  };
  for (size_t i = 0; i < fSong->tracks.size(); ++i) take(fSong->tracks[i].fx, fSong->trackValue((int)i).get("fx"));
  take(fSong->masterFx, fSong->value().get("mfx"));
  for (auto it = fRed.begin(); it != fRed.end();) it = w.count(it->first) ? std::next(it) : fRed.erase(it);
  for (auto it = fSign.begin(); it != fSign.end();) it = w.count(it->first) ? std::next(it) : fSign.erase(it);
  for (auto it = fEqMoves.begin(); it != fEqMoves.end();) it = w.count(it->first) ? std::next(it) : fEqMoves.erase(it);
  fSigned = w;
  fEngine->watchReductions(std::move(w));
}

bool ArrangeScreen::takeReductions(double now, bool pl, float k) {
  signWatch();
  std::unordered_map<std::string, float> in;
  fEngine->reductions(in);
  for (auto& [id, d] : in) { fRed[id] = d; fRedAt[id] = now; }
  bool tail = false;
  for (auto& [id, d] : fRed) {
    if (d <= 0 || (pl && now - fRedAt[id] < 0.25)) continue;  // no report for a while (stopped, asleep): it falls back
    d = d * k < 0.1f ? 0 : d * k;
    tail = true;
  }
  std::unordered_map<std::string, song::Engine::Live> live;
  fEngine->signs(live);
  for (auto& [id, l] : live) {
    fSign[id] = l.amount;
    fSignAt[id] = now;
    if (!l.moves.empty()) fEqMoves[id] = std::move(l.moves);
  }
  for (auto& [id, a] : fSign) {
    if (a <= 0 || (pl && now - fSignAt[id] < 0.25)) continue;  // the same fall as the bars beside the levels
    a = a * k < 0.02f ? 0 : a * k;
    if (auto m = fEqMoves.find(id); m != fEqMoves.end()) {  // a Pro EQ's bands go back to where they stand
      bool any = false;
      for (float& v : m->second) { v = std::fabs(v * k) < 0.1f ? 0 : v * k; any |= v != 0; }
      if (!any) fEqMoves.erase(m);
    }
    tail = true;
  }
  if (!fMixer->hidden()) fMixer->reductionsIn();
  return tail;
}

bool ArrangeScreen::key(const KeyEvent& e) {
  if (!e.down) return false;
  if (e.key == Key::Space && ownsSpace()) { fTimeline->hold(true); return true; }
  if (e.key == Key::Grave && !(e.mods & (kPrimary | kAlt | kCtrl)) && measureLook.grid && !(keyTaken && keyTaken(e))) {
    if (!crosses) { crosses = true; fTimeline->invalidate(); }
    return true;
  }
  fTimeline->stopGlide();
  if (fTimeline->hand().key(e)) return true;  // selected automation dots or envelopes
  // the keys that run a command (copy, split, the tools ...) are in the registry: one table, own keys work here too
  if (areaKey && areaKey(e)) return true;
  if (e.mods & kPrimary) return false;
  const bool alt = e.mods & kAlt;
  if (alt && e.key != Key::Left && e.key != Key::Right) return false;
  switch (e.key) {
    case Key::Delete:
    case Key::Backspace: deletePress(); return true;
    case Key::Escape:
      for (auto& d : fDocks) if (d->home) { dockMap(*d, false); d->armed = false; return true; }
      if (fTimeline->cancelHand() || fHeaders->cancelDrag()) return true;
      if (fSongOv->isOpen()) { fSongOv->leave(); return true; }
      if (autoEd) { autoEd->finish(true); return true; }
      if (clipWork) { clipWork->escape(); return true; }
      if (clipDrawEnd && clipDrawEnd()) return true;
      if (inClip && inClip->escape()) return true;
      if (editingAudio()) { fAudioBar->close(); return true; }
      if (tool == Tool::Warp && warpPicks.size() > 1) { warpPicks.clear(); fTimeline->invalidate(); return true; }  // the picked markers first
      setTool(Tool::Pointer); setRange({}); select({}, false); return true;
    case Key::Left:
    case Key::Right:
    case Key::Up:
    case Key::Down:
      if (double ra, rb; timeRange(ra, rb)) {  // the range's content: a grid step (Shift: 4), or a track up / down
        const double st = std::max(snapStep(), 0.25) * (e.mods & kShift ? 4 : 1);
        if (e.key == Key::Left || e.key == Key::Right) rangeMove(std::max(0.0, ra + (e.key == Key::Left ? -st : st)), 0, false);
        else rangeMove(ra, e.key == Key::Up ? -1 : 1, false);
        return true;
      }
      if (!sel.empty() && fSong) {  // the selected clips: a step in time (Shift: 4 of them; snap off or Alt: 1/64 note), or a track up / down
                                    // (Up, Down and the Alt arrows have commands of their own in the key table: here only when those keys were taken away)
        double st = 1 / 16.0;
        if (!alt && snapChoice(snap).beats != 0) {  // snap off (Cmd/Ctrl+4): the finest step, as in Live
          while (st * fV.ppb < 12 && st < 32) st *= 2;  // the smallest musical step that is 12 points wide or more
          if (e.mods & kShift) st *= 4;
        }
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
    default: return false;
  }
}

// ============================================================================================ timeline

// notes and waves in a clip (task WLP5d: the page's ink, shade(col, .42))
SkColor ArrTimeline::clipInk(SkColor color, const Theme& th, bool mute) {
  if (mute) return withAlpha(th.lab, 0.55f);
  if (clipFull && th.flat && !th.lkDarkInk) return shade(th.clipCol(color), 0.85f);  // on the full colour
  return th.lk ? shade(th.clipCol(color), th.lkDarkInk ? -0.74f : 0.42f) : mix(color, pageC(0xffffffff), 0.58f);
}

SkColor ArrTimeline::waveBright(SkColor ink, const Theme& th) {
  return withAlpha(!th.lk ? pageC(0xffffffff) : th.lkDarkInk ? SK_ColorBLACK : SK_ColorWHITE, SkColorGetA(ink) / 255.f);
}

SkColor ArrTimeline::rowColor(const Theme& th, bool selected) {
  return !th.lk ? shaded(pageC(0xff1e2023)) : selected ? th.lkSel : th.lkLane;
}

ArrTimeline::NoteRows ArrTimeline::noteRows(int lo, int hi, float height, float noteH) {
  const int span = hi - lo + 1;
  const float rows = span == 1 ? 1.f : (float)std::max(8, span);
  const float nh = std::max(1.f, std::min(noteH, height / rows));
  if (span == 1) return {hi + (height - nh) / 2, 1, nh};
  return {hi + (rows - span) / 2, (height - nh) / (rows - 1), nh};
}

void ArrTimeline::drawNotes(SkCanvas* c, const song::Clip& k, SkColor color, const Theme& th, bool mute, float x, float y, double ppb, float h,
                            const std::function<float(float)>& noteH, const char* place) {
  if (k.notes.empty()) return;
  // a height close to the one the mesh was made for stretches it (while a zoom glides: up to a quarter), so zooming like a
  // picture does not go through every note again in every frame; the same for the time, in steps too small to see
  const float want = std::max(2.f, std::round(h)), room = fS->zooming() ? 1.25f : 1.04f;
  const double px = ppb * std::max(0.1f, c->getTotalMatrix().getScaleX());
  const SkColor ink = clipInk(color, th, mute || k.mute);
  NotePic& n = fNotePics[k.id + place];
  if (n.h <= 0 || want * room < n.h || want > n.h * room) { n.h = want; n.px = 0; }
  const float nh = noteH ? noteH(n.h) : 5;
  char kb[96];
  std::snprintf(kb, sizeof kb, "%.6f|%.6f|%u|%zu|%.1f", k.len, k.off, (unsigned)ink, k.notes.size(), nh);
  if (!noteZoomFits(n.px, px) || n.key != kb) {
    const NoteRows rows = noteRows(k.lo, k.hi, n.h, nh);  // the notes spread over the whole body; one pitch sits in the middle
    n.mesh = noteMesh(k, [&](int p) { return rows.top(p); }, rows.noteH, ink, px);
    n.px = px;
    n.key = kb;
    ++picturesBuilt;
  }
  c->save();
  c->translate(x, y);
  c->scale((float)ppb, want / n.h);
  drawNoteMesh(c, n.mesh);
  c->restore();
}

sk_sp<SkPicture> ArrTimeline::clipPicture(const song::Clip& c, SkColor color, const Theme& th, bool mute) {
  char kb[128];
  std::snprintf(kb, sizeof kb, "|%.6f|%.6f|%d|%u|%.3f", c.len, c.off, int(mute || c.mute), (unsigned)color, fS->fSong->bpm);
  std::string k = c.id + kb + (c.rev ? "|back" : "");
  const song::TempoMap& tm = fS->fSong->tempo;
  const bool map = tm.on();  // task RST-A: a recording's wave follows the tempo changes under it
  if (map) {
    std::snprintf(kb, sizeof kb, "|%.6f", c.start);
    k += kb;
    for (const song::TempoPt& q : tm.pts) { std::snprintf(kb, sizeof kb, "|%.4f,%.3f%s", q.b, q.bpm, q.ramp ? "r" : ""); k += kb; }
  }
  auto it = fPics.find(k);
  if (it != fPics.end()) return it->second;
  if (fPics.size() > 4000) fPics.clear();
  SkPictureRecorder rec;
  SkCanvas* pc = rec.beginRecording(SkRect::MakeWH((float)c.len, 1));
  const SkColor ink = clipInk(color, th, mute || c.mute);
  if (!c.midi) {
    if (c.rev) { pc->translate((float)c.len, 0); pc->scale(-1, 1); }  // reversed: the wave turned round
    auto pk = fS->fSong->peaks.find(c.buf);
    if (pk != fS->fSong->peaks.end() && pk->second.n() > 0) {
      const song::Peaks& P = pk->second;
      const double secs = P.frames / P.sr, bpb = (secs / P.n()) * fS->fSong->bpm / 60.0;  // beats per bin
      const double startBin = c.off / bpb;
      SkPath path;
      int n0 = std::max(0, (int)std::floor(startBin)), n1 = std::min(P.n(), (int)std::ceil((map ? c.off * 60 / tm.first() + tm.span(c.start, c.start + c.len) : (c.off + c.len) * 60 / tm.first()) / (secs / P.n())));
      const double s0 = map ? tm.secOf(c.start) - c.off * 60 / tm.first() : 0;  // where the recording's own start is, in the song's seconds
      if (measureLook.tone && !th.lk && (int)P.tone.size() == P.n()) {  // the wave in five tones of the track colour: deep = low, light = high
        constexpr int kTones = 5;
        auto toneAt = [&](int i) { return std::min(kTones - 1, P.tone[(size_t)i] * kTones / 256); };
        SkPath part[kTones];
        auto X = [&](int i) { return map ? float(tm.beatOf(s0 + i * secs / P.n()) - c.start) : float(i * bpb - c.off); };
        auto Y = [&](int i, int s) { return 0.5f - 0.48f * P.mm[(size_t)(2 * i + s)] / 32767.f; };
        for (int i = n0; i < n1;) {
          int e = i + 1;
          while (e < n1 && toneAt(e) == toneAt(i)) ++e;
          const int last = std::min(e, n1 - 1);  // up to the next part's first bin: no gap between two tones
          SkPath& q = part[toneAt(i)];
          q.moveTo(X(i), Y(i, 1));
          for (int j = i + 1; j <= last; ++j) q.lineTo(X(j), Y(j, 1));
          for (int j = last; j >= i; --j) q.lineTo(X(j), Y(j, 0));
          q.close();
          i = e;
        }
        const bool dimmed = mute || c.mute;
        const SkColor deepC = mix(color, pageC(0xff1e2023), 0.72f), lightC = mix(color, pageC(0xffffffff), 0.12f);
        for (int s = 0; s < kTones; ++s) {
          const float f = s / float(kTones - 1);
          const SkColor col = dimmed ? ink : f < 0.5f ? mix(ink, deepC, f * 2) : mix(lightC, ink, f * 2 - 1);
          if (!part[s].isEmpty()) pc->drawPath(part[s], fillP(col));
        }
        auto pic = rec.finishRecordingAsPicture();
        ++picturesBuilt;
        fPics[k] = pic;
        return pic;
      }
      std::vector<SkPoint> lo;
      for (int i = n0; i < n1; ++i) {
        float x = map ? float(tm.beatOf(s0 + i * secs / P.n()) - c.start) : float(i * bpb - c.off), hi = 0.5f - 0.48f * P.mm[2 * i + 1] / 32767.f;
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

// An audio clip's waveform, from the level with about one pair per screen pixel. The picture covers the stretch on screen
// rounded out to 1024 pairs, so scrolling and small zooms reuse it.
static constexpr float kPeakAlpha = 0.45f;
WaveLook waveLook;
sk_sp<SkPicture> ArrTimeline::wavePicture(int ti, int ci, const Theme& th, float pxPerPoint) {
  const song::Track& t = fS->fSong->tracks[ti];
  const song::Clip& c = t.clips[ci];
  // task RST-A: the wave follows the tempo changes under it. Pairs lie evenly on the tempo map's straight line (beats at the
  // first tempo; without changes the song's own beats); lineAt and x go from a beat in the clip to it and back.
  const song::TempoMap& tm = fS->fSong->tempo;
  const double bps = fS->fSong->bpm / 60.0, l0 = tm.line(c.start) - c.off;
  auto lineAt = [&](double beat) { return tm.on() ? tm.line(c.start + beat) - l0 : c.off + beat; };
  // a warped clip: the wave lies on its markers (seconds of the recording to beats), so it moves with them
  const std::vector<song::WarpPt>* W = c.warpOn && c.warp.size() > 1 ? &c.warp : nullptr;
  auto along = [W](double v, double song::WarpPt::*from, double song::WarpPt::*to) {
    size_t i = 1;
    while (i + 1 < W->size() && (*W)[i].*from < v) ++i;
    const song::WarpPt &a = (*W)[i - 1], &b = (*W)[i];
    return a.*to + (b.*to - a.*to) * (v - a.*from) / std::max(1e-9, b.*from - a.*from);
  };
  // a reversed clip: the same wave, turned round. Not in the warp view, whose markers are set on the recording as it was made
  const bool back = c.rev && !warpView(c);
  const int16_t* mm = nullptr;
  const uint16_t* loud = nullptr;
  const al::dsp::PeakLevels* hits = nullptr;
  int n = 0, i0 = 0, i1 = 0;
  double bpb = 1, spp = 1, fpp = 1;  // beats, seconds and frames per pair
  auto pk = fS->fSong->peaks.find(c.buf);
  if (pk != fS->fSong->peaks.end() && pk->second.n() > 0) {
    const song::Peaks& P = pk->second;
    const double beatsPerFrame = bps / P.sr;
    double fastest = fS->fSong->bpm;
    for (const song::TempoPt& q : tm.pts) if (tm.on()) fastest = std::max(fastest, q.bpm);
    const al::dsp::PeakLevels::Level* l = P.levels ? P.levels->pick(1 / (fastest / 60 / P.sr * fS->fV.ppb * std::max(0.1f, pxPerPoint))) : nullptr;
    mm = l ? l->mm.data() : P.mm.data();  // audio that could not be read: the file's overview, peaks only
    loud = l ? l->loud.data() : nullptr;
    hits = l ? P.levels.get() : nullptr;
    n = l ? l->n() : P.n();
    bpb = (l ? l->frames : P.frames / P.n()) * beatsPerFrame;
    spp = bpb / bps;
    fpp = l ? l->frames : 1;
    // the pair at a beat of the clip
    auto pairAt = [&](double beat) { return W ? along(c.off + beat, &song::WarpPt::b, &song::WarpPt::s) / spp : lineAt(beat) / bpb; };
    double v0 = std::max(0.0, beatAt(area().left()) - c.start), v1 = std::min(c.len, beatAt(area().right()) - c.start);
    if (turning(c)) { v0 = 0; v1 = c.len; }  // rotated in the hand: any part of it may be in view
    if (back) std::tie(v0, v1) = std::pair{c.len - v1, c.len - v0};
    constexpr double kBlock = 1024;
    const double q0 = std::floor(pairAt(v0) / kBlock) * kBlock, q1 = std::ceil(pairAt(v1) / kBlock) * kBlock;
    i0 = (int)std::clamp(std::max(q0, std::floor(pairAt(0))), 0.0, (double)n);
    i1 = (int)std::clamp(std::min(q1, std::ceil(pairAt(c.len))), (double)i0, (double)n);
  }
  const SkColor ink = clipInk(t.color, th, (t.mute && !mixHidden()) || c.mute);
  char kb[160];
  const bool thin = bpb * fS->fV.ppb * std::max(0.1f, pxPerPoint) < 0.5;  // pairs under half a pixel wide
  std::snprintf(kb, sizeof kb, "|%.6f|%.6f|%u|%.9g|%d|%d|%d", c.len, c.off, (unsigned)ink, bpb, i0, i1, thin);
  WavePic& w = fWavePics[c.id];
  std::string key = c.buf + kb;
  if (back) key += "|back";
  std::snprintf(kb, sizeof kb, "|%g|%g", waveLook.white, waveLook.solid);
  key += kb;
  if (tm.on()) {
    std::snprintf(kb, sizeof kb, "|%.6f", c.start);
    key += kb;
    for (const song::TempoPt& q : tm.pts) { std::snprintf(kb, sizeof kb, "|%.4f,%.3f%s", q.b, q.bpm, q.ramp ? "r" : ""); key += kb; }
  }
  if (W) for (const song::WarpPt& q : *W) key.append((const char*)&q.s, sizeof q.s).append((const char*)&q.b, sizeof q.b);
  if (w.pic && w.key == key) return w.pic;
  SkPictureRecorder rec;
  SkCanvas* pc = rec.beginRecording(SkRect::MakeWH((float)c.len, 1));
  if (back) { pc->translate((float)c.len, 0); pc->scale(-1, 1); }
  if (!mm) {  // no audio data in the file: a quiet line so the clip still reads as audio
    pc->drawLine(0, 0.5f, (float)c.len, 0.5f, lineP(withAlpha(ink, 0.25f), 0.02f));
  } else if (i1 > i0) {
    size_t seg = 1;  // the pairs come in order: one walk along the markers
    auto warped = [&](double sec) {
      while (seg + 1 < W->size() && (*W)[seg].s < sec) ++seg;
      while (seg > 1 && (*W)[seg - 1].s > sec) --seg;
      const song::WarpPt &a = (*W)[seg - 1], &b = (*W)[seg];
      return a.b + (b.b - a.b) * (sec - a.s) / std::max(1e-9, b.s - a.s) - c.off;
    };
    auto x = [&](int i) { return float(W ? warped(i * spp) : tm.on() ? tm.unline(l0 + i * bpb) - c.start : i * bpb - c.off); };
    std::vector<float> xs((size_t)(i1 - i0) + 1);
    for (int i = i0; i <= i1; ++i) xs[(size_t)(i - i0)] = x(i);
    auto y = [&](int i, int s) { return 0.5f - 0.48f * mm[2 * std::min(i, i1 - 1) + s] / 32767.f; };
    // the peaks behind: a point between two pairs takes the higher one, and pairs under half a pixel wide reach one further, so
    // that every pixel meets the hits beside it and none blinks while the song scrolls or zooms
    const int wide = thin ? 2 : 1;
    auto peak = [&](int i, int s) {
      int m = 0;
      for (int k = std::max(i0, i - wide); k < std::min(i1, i + wide); ++k) m = s ? std::max<int>(m, mm[2 * k + 1]) : std::min<int>(m, mm[2 * k]);
      return 0.5f - 0.48f * m / 32767.f;
    };
    std::vector<SkPoint> p;
    p.reserve(2 * xs.size());
    // Ilja's pick (13 and 16 Dec): the solid wave is the loudness, the peaks stand faintly behind it, so every hit still shows.
    // The peaks are a strip of triangles, which costs the graphics chip next to nothing beside a second path. Where a hit lands they
    // are a little brighter and more solid (24 Dec, his WV4 "a little bit more subtle"): a colour per point in the same one draw
    if (loud) {
      const float a = SkColorGetA(ink) / 255.f;
      const SkColor bright = waveBright(ink, th), plain = withAlpha(ink, a * kPeakAlpha);
      std::vector<SkColor> col;
      col.reserve(2 * xs.size());
      bool any = false;
      for (int i = i0; i <= i1; ++i) {
        const float t = hits->impact((i - wide) * fpp, (i + wide) * fpp);
        const SkColor q = t > 0 ? withAlpha(mix(bright, ink, waveLook.white * t), a * (kPeakAlpha + (waveLook.solid - kPeakAlpha) * t)) : plain;
        any |= q != plain;
        for (int s : {1, 0}) { p.push_back({xs[(size_t)(i - i0)], peak(i, s)}); col.push_back(q); }
      }
      pc->drawVertices(SkVertices::MakeCopy(SkVertices::kTriangleStrip_VertexMode, (int)p.size(), p.data(), nullptr, any ? col.data() : nullptr), SkBlendMode::kDst, fillP(any ? SK_ColorBLACK : plain));
      p.clear();
    }
    auto cut = [&](int i, int s) {  // the wave, cut at how loud it is there
      if (!loud) return y(i, s);
      const float m = 0.48f * loud[std::min(i, i1 - 1)] / 32767.f;
      return std::clamp(y(i, s), 0.5f - m, 0.5f + m);
    };
    for (int i = i0; i <= i1; ++i) p.push_back({xs[(size_t)(i - i0)], cut(i, 1)});
    for (int i = i1; i >= i0; --i) p.push_back({xs[(size_t)(i - i0)], cut(i, 0)});
    SkPath path;
    path.moveTo(p[0]);
    for (size_t i = 1; i < p.size(); ++i) path.lineTo(p[i]);
    path.close();
    pc->drawPath(path, fillP(ink));
  }
  w.key = std::move(key);
  w.pic = rec.finishRecordingAsPicture();
  ++picturesBuilt;
  return w.pic;
}

void ArrTimeline::rowGround(SkCanvas* c, const Theme& th, int i, float y, float h, const SkRect& clip) {
  const song::Song* S = fS->fSong.get();
  // task WLP2: the web's lanes: track rows a little lighter than the page, group rows tinted with the group colour
  if (S->tracks[i].bus) c->drawRect(SkRect::MakeXYWH(clip.left(), y, clip.width(), h), fillP(th.flat ? mix(th.clipCol(S->tracks[i].color), th.lkLane, 0.10f) : mix(S->tracks[i].color, th.lk ? shade(th.lkLane, -0.08f) : shaded(pageC(0xff17191c)), 0.07f)));
  else c->drawRect(SkRect::MakeXYWH(clip.left(), y, clip.width(), h), fillP(rowColor(th, fS->trackShown(i))));
  if (!th.lk && fS->trackShown(i)) c->drawRect(SkRect::MakeXYWH(clip.left(), y, clip.width(), h), fillP(withAlpha(th.accent, 0.04f)));
  if (th.lk && (th.flat ? fS->trackPicked(i) : fS->trackShown(i))) c->drawRect(SkRect::MakeXYWH(clip.left(), y, clip.width(), h), fillP(withAlpha(pageC(0xffffffff), 0.035f)));  // a light band behind the selected track's clips
}
void ArrTimeline::groupBars(SkCanvas* c, const Theme& th, int i, float y, float h, double b0, double b1) {
  const song::Song* S = fS->fSong.get();
  const song::Track& t = S->tracks[(size_t)i];
  // task WLP2: a group's row shows every track inside it as thin bars in that track's colour (the web's group lane)
  std::vector<size_t> kids;
  for (size_t j = (size_t)i + 1; j < S->tracks.size() && S->tracks[j].depth > t.depth; ++j) if (!S->tracks[j].bus) kids.push_back(j);
  if (!kids.empty()) {
    const float step = std::min(8.f, (h - 8) / kids.size()), bh = std::max(2.f, step - 2);
    for (size_t q = 0; q < kids.size(); ++q) {
      const song::Track& k = S->tracks[kids[q]];
      const float by = y + 4 + q * step;
      for (const song::Clip& cl : k.clips) {
        if (cl.start + cl.len < b0 || cl.start > b1) continue;
        SkRect br = SkRect::MakeLTRB(xOf(cl.start) + 0.5f, by, xOf(cl.start + cl.len) - 0.5f, by + bh);
        c->drawRect(br, fillP(withAlpha((k.mute && !mixHidden()) || cl.mute ? th.dis : th.clipCol(k.color), th.flat ? 1.f : 0.85f)));
      }
    }
  }
}

void ArrTimeline::paint(SkCanvas* c, const Ctx& x) {
  fS->liveFit();  // the window got another width
  useOverlay();
  c->clipRect(area());  // the view paints only inside itself (its playhead, labels and grid run past the edges)
  const Theme& th = x.th;
  const ArrView& v = fS->fV;
  SkRect b = area();
  if (const SkRect q = c->getLocalClipBounds(); !window()->paintingAside() && (q.left() < 0 || q.right() > bounds().width())) {  // a level or a button of a track changed: nothing to paint under it
    const SkRect w = winRect();
    const float s = winScale();
    if (fS->fHeaders->hides(SkRect::MakeXYWH(w.left() + q.left() * s, w.top() + q.top() * s, q.width() * s, q.height() * s))) return;
  }
  c->drawRect(b, fillP(th.lk ? th.lkPage : th.bg));
  song::Song* S = fS->fSong.get();
  SkRect clip = c->getLocalClipBounds();
  const double b0 = beatAt(clip.left()), b1 = beatAt(clip.right());
  // rows
  auto rowBack = [&](int i, float y) { rowGround(c, th, i, y, fS->rowHeight(i), clip); };
  if (S)
    for (size_t i = 0; i < S->tracks.size(); ++i) {
      const float y = fS->fRowY[i] - v.y0 + fS->shiftOf((int)i);
      if (!fS->rowShown((int)i) || fS->isHeld((int)i) || y > clip.bottom() || y + fS->rowHeight((int)i) < clip.top()) continue;
      rowBack((int)i, y);
    }
  const LoopSpan loop = roundSpan(fS, v.x0, v.ppb);
  auto overRows = [&](const SkRect& clip) {
    // the loop: a hairline at each end, behind the clips. No shade: the bars in it and beside it look as they are (Ilja, 25 Dec 2026)
    paintRound(c, loop, clip);
    // the part playback jumps over (task RST-A)
    if (S && !S->liveOn && S->skipB > S->skipA) {
      const float sa = xOf(S->skipA), sb = xOf(S->skipB);
      c->drawRect(SkRect::MakeLTRB(sa, clip.top(), sb, clip.bottom()), fillP(pageC(SkColorSetARGB(28, 217, 83, 79))));
      for (float e : {sa, sb - 1}) c->drawRect(SkRect::MakeXYWH(e, clip.top(), 1, clip.height()), fillP(pageC(SkColorSetARGB(115, 217, 83, 79))));
    }
    edge.paintGrid(c, x);  // the song's grid and what lies outside the song
  };
  overRows(clip);
  if (!S) {
    textAt(c, x, "Open a song: File > Open, drop a .421 here, or Cmd/Ctrl+O", 24, 40, 14, th.lk ? th.lkRulerTxt : th.mut);
    return;
  }
  if (S->liveOn) paintLiveUnder(c, x);
  // clips, then each track's lanes
  clipsDrawn = 0;
  int &tabTrack = fTabTrack, &tabClip = fTabClip;
  tabTrack = tabClip = -1;
  tabsFor(tabTrack, tabClip);
  const SkRect area = clip;
  for (size_t q = 0; q < S->tracks.size(); ++q) {
    const size_t i = (size_t)fS->drawRow((int)q);
    const song::Track& t = S->tracks[i];
    if (!fS->rowShown((int)i)) continue;
    SkAutoCanvasRestore moved(c, true);
    c->translate(0, fS->shiftOf((int)i));
    const SkRect clip = area.makeOffset(0, -fS->shiftOf((int)i));
    float y = fS->fRowY[i] - v.y0, h = fS->rowHeight((int)i);
    if (fS->isHeld((int)i) || fS->shiftOf((int)i) != 0) {  // rows in the hand or on their way cover what they pass over
      const SkRect row = SkRect::MakeLTRB(clip.left(), y, clip.right(), fS->fRowY[i + 1] - v.y0);
      if (row.top() > clip.bottom() || fS->rowEndShown((int)i) - v.y0 - fS->shiftOf((int)i) < clip.top()) continue;
      if (fS->isHeld((int)i)) c->drawRect(row, fillP(mix(t.color, pageC(0xff24272b), t.bus ? 0.12f : 0.05f)));
      else {  // the page under its lanes, then the row, as it looks at rest
        c->drawRect(row, fillP(th.lk ? th.lkPage : th.bg));
        rowBack((int)i, y);
      }
      { SkAutoCanvasRestore r(c, true); c->clipRect(row); overRows(row); }
    }
    if (t.group && !(y > clip.bottom() || y + h < clip.top())) groupBars(c, th, (int)i, y, h, b0, b1);
    if (!(y > clip.bottom() || y + h < clip.top())) {
      fHand->foldTrack((int)i);
      for (size_t j = 0; j < t.clips.size(); ++j) {
        const song::Clip& k = t.clips[j];
        if (k.start + k.len < b0 || k.start > b1) continue;
        drawClip(c, x, (int)i, (int)j, y, h);
      }
      if (!fS->sel.empty()) for (size_t j = 0; j < t.clips.size(); ++j) if (t.clips[j].early > 0) drawEarly(c, x, (int)i, (int)j, y, h);
      if ((int)i == tabTrack && !fS->isHeld((int)i)) drawTabs(c, x, tabTrack, tabClip);  // over the clips beside it
      if (!fS->isHeld((int)i)) drawBlends(c, x, (int)i);
    }
    auto leaving = fS->lanesLeaving.find(t.id);  // just closed: they show until the rows below cover them
    const bool gone = leaving != fS->lanesLeaving.end();
    if (gone) S->tracks[i].lanes.swap(leaving->second);
    if (fS->laneSlide && !t.lanes.empty()) c->clipRect(SkRect::MakeLTRB(clip.left(), y + h, clip.right(), std::max(y + h, fS->rowEndShown((int)i) - v.y0 - fS->shiftOf((int)i))));
    for (size_t l = 0; l < fS->lanesShown((int)i); ++l) {
      float ly = fS->laneTop((int)i, (int)l) - v.y0;
      const float lh = fS->laneHeight((int)i, (int)l);
      if (ly > clip.bottom() || ly + lh < clip.top()) continue;
      if (t.lanes[l].take >= 0) drawTakeLane(c, x, (int)i, (int)l, ly, lh);
      else fHand->draw(c, x, (int)i, (int)l, ly, lh, b0, b1);
    }
    if (gone) S->tracks[i].lanes.swap(leaving->second);
  }
  if (S->liveOn) paintLiveEnd(c, x); else edge.paint(c, x);
  // the Master lane, under the add-track row
  {
    const float my = fS->masterTop() - v.y0 + ArrangeScreen::kAddH, mh = v.masterH - ArrangeScreen::kAddH;
    if (my < clip.bottom() && my + mh > clip.top()) {
      fS->master.update(*S);
      c->save();
      c->clipRect(SkRect::MakeLTRB(clip.left(), my, clip.right(), my + mh));
      fS->master.paint(c, x, SkRect::MakeLTRB(b.left(), my, b.right(), my + mh), clip, *S, v.x0, v.ppb, masterGainOf(*S), fS->mapRendering);
      c->restore();
    }
  }
  // row lines
  SkPaint rl = lineP(th.lk ? th.lkSep : withAlpha(th.line, 0.7f));
  for (size_t i = 1; i <= S->tracks.size(); ++i) {
    float y = std::floor((fS->laneSlide ? fS->rowEndShown((int)i - 1) : fS->fRowY[i] + fS->shiftOf((int)i - 1)) - v.y0) + 0.5f;
    if (fS->heldRow >= 0 && !fS->isHeld((int)i - 1)) {  // not across the rows in the hand
      const float off = fS->shiftOf(fS->heldRow) - v.y0;
      if (y > fS->fRowY[fS->heldRow] + off && y < fS->fRowY[fS->heldRow + fS->heldRows] + off) continue;
    }
    if (y >= clip.top() - 1 && y <= clip.bottom() + 1) c->drawLine(clip.left(), y, clip.right(), y, rl);
  }
  // an empty song: what to do first (task EASE), under the last track, else in the middle of the rows
  emptyHint.clear();
  if (!S->liveOn && !fS->recording() && !fS->recordingAudio && std::none_of(S->tracks.begin(), S->tracks.end(), [](const song::Track& t) { return !t.clips.empty(); })) {
    const SkRect room = SkRect::MakeLTRB(std::max(0.f, xOf(0)), 0, bounds().width(), std::min(bounds().height(), fS->masterTop() - v.y0));
    const float end = fS->fRowY[S->tracks.size()] - v.y0;
    const std::string say = S->tracks.empty() ? "Right-click here to add a track" : "Double-click an instrument track to make a clip, or drop a sound on a track";
    if (emptyLine(c, x, say, room, end + 40) || emptyLine(c, x, say, room, room.centerY())) emptyHint = say;
  }
  // the Automation editor on a lane: what is above and under it a little darker, in the same way
  if (const SkRect slot = fS->autoSlot(); !slot.isEmpty()) {
    const SkPaint p = fillP(withAlpha(SK_ColorBLACK, (th.light ? 0.12f : 0.26f) * fS->autoShade()));
    if (slot.top() > area.top()) c->drawRect(SkRect::MakeLTRB(area.left(), area.top(), area.right(), std::min(slot.top(), area.bottom())), p);
    if (slot.bottom() < area.bottom()) c->drawRect(SkRect::MakeLTRB(area.left(), std::max(slot.bottom(), area.top()), area.right(), area.bottom()), p);
  }
  // notes open in a clip: everything around it is a little darker (Ilja, 23 Dec 2026). Part of this painting, no layer of its own.
  if (const float sh = fS->picShade(); sh > 0) {
    const auto& m = fS->fPicMove;
    int ti = -1, ci = -1;
    SkRect open = SkRect::MakeEmpty();
    if (m.on) open = SkRect::MakeXYWH(xOf(m.start), fS->fRowY[m.row] - v.y0, float(m.len * v.ppb), fS->rowHeight(m.row));
    else if (S->findClip(fS->picClip, ti, ci)) open = clipRect(ti, ci);
    const SkPaint p = fillP(withAlpha(SK_ColorBLACK, (th.light ? 0.12f : 0.26f) * sh));
    if (const auto& many = m.on ? m.clips : fS->picAll; many.size() > 1) {  // several: around each of them
      SkAutoCanvasRestore r(c, true);
      for (const std::string& id : many) if (S->findClip(id, ti, ci)) c->clipRect(clipRect(ti, ci), SkClipOp::kDifference);
      c->drawRect(area, p);
    } else if (!open.intersect(area)) c->drawRect(area, p);
    else
      for (const SkRect& q : {SkRect::MakeLTRB(area.left(), area.top(), area.right(), open.top()), SkRect::MakeLTRB(area.left(), open.bottom(), area.right(), area.bottom()),
                              SkRect::MakeLTRB(area.left(), open.top(), open.left(), open.bottom()), SkRect::MakeLTRB(open.right(), open.top(), area.right(), open.bottom())})
        if (!q.isEmpty()) c->drawRect(q, p);
  }
}

void ArrTimeline::paintOver(SkCanvas* c, const Ctx& x) {
  c->clipRect(area());  // the view paints only inside itself (its playhead, labels and grid run past the edges)
  if (!fS->fSong) return;
  if (fG == G::Cut) c->drawRect(cutRect(), fillP(x.th.accent));
  if (x.th.flat && fS->trackSel.size() > 1)  // several tracks: how many, on the first of them in view
    for (size_t i = 0; i < fS->fSong->tracks.size(); ++i) {
      const float top = fS->fRowY[i] - fS->fV.y0 + fS->shiftOf((int)i), h = fS->rowHeight((int)i);
      if (!fS->trackPicked((int)i) || !fS->rowShown((int)i) || top + h - 22 < area().top()) continue;
      const std::string n = std::to_string(fS->trackSel.size()) + " selected";
      const SkRect r = SkRect::MakeXYWH(std::max(area().left(), fS->fHeaders->winRect().right() - winRect().left()) + 4, top + h - 22, textW(x, n, 11) + 14, 18);
      c->drawRRect(SkRRect::MakeRectXY(r, markCorner(2), markCorner(2)), fillP(SK_ColorWHITE));
      textAt(c, x, n, r.left() + 7, r.top() + 13, 11, 0xff101114, false, true);  // colour: dark on the white plate, in every theme
      break;
    }
  paintQuick(c, x);
  if (fG == G::Move && fGhost >= 0) drawGhost(c, x);
  if (!fSlide.empty()) paintSlide(c, x);
  if (fG == G::RightPress && fWarpBox && !fBox.isEmpty()) {
    c->drawRect(fBox, fillP(pageC(0x1fffd35a)));
    c->drawRect(fBox.makeInset(0.5f, 0.5f), lineP(pageC(0xb3ffd35a)));
  }
  if (fG == G::Lasso) RangeBox::lasso(c, x, fLasso);
  if (fG == G::Marquee && !fBox.isEmpty()) {
    // what it touches lights up whole, the box itself is a walking line (range_box.cpp)
    for (size_t i = 0; i < fS->fSong->tracks.size(); ++i) {
      if (fS->fSong->tracks[i].hidden) continue;
      for (size_t j = 0; j < fS->fSong->tracks[i].clips.size(); ++j)
        if (const SkRect r = clipRect((int)i, (int)j); SkRect::Intersects(r, fBox)) {
          c->drawRect(r, fillP(withAlpha(SK_ColorWHITE, 0.16f)));
          c->drawRect(r.makeInset(0.75f, 0.75f), lineP(SK_ColorWHITE, 1.5f));
        }
    }
    RangeBox::pickBox(c, x, fBox);
  }
  if (fS->inClip && fS->inClip->track() >= 0) fS->inClip->paintClip(c, x);
  if (fS->clipWork) fS->clipWork->drawOver(c, x);
  fHand->drawOver(c, x);
  edge.paintOver(c, x);
  paintStrip(c, x);
  if (fS->range.on() || !fS->more.empty()) paintRange(c, x);
  if (fS->dropB > fS->dropA) {  // a section block in the hand (task W1-C): what comes along, and where it would go
    c->drawRect(SkRect::MakeLTRB(xOf(fS->dropA), 0, xOf(fS->dropB), area().height()), fillP(withAlpha(x.th.accent, 0.10f)));
    if (fS->dropBeat >= 0) c->drawRect(SkRect::MakeXYWH(xOf(fS->dropBeat) - 1, 0, 2, area().height()), fillP(x.th.accent));
  }
  paintCrosses(c, x);
  paintSnapGuide(c, x);
  int ct, ck;
  if ((fG == G::ResizeR || fG == G::ResizeL || fG == G::StretchR || fG == G::StretchL) && measureLook.caliper && fS->fSong->findClip(fClipId, ct, ck)) {
    const song::Clip& k = fS->fSong->tracks[ct].clips[ck];
    const float y = fS->fRowY[ct] - fS->fV.y0;
    paintCaliper(c, x, *fS->fSong, k.start, k.start + k.len, fS->fV.x0, fS->fV.ppb, y, y + fS->rowHeight(ct), bounds().width());
  }
  if (!fS->fSong->liveOn) paintGridScale(c, x, *fS->fSong, fS->fV.x0, fS->fV.ppb, bounds());
  if (fS->timelineOver) fS->timelineOver(c, area(), fS->fV.x0, fS->fV.ppb);
  if (fS->recordOver) fS->recordOver(c, area());
}

void ArrTimeline::playheadTo(double beat) {
  if (!fPlay.moved(this, (beat - fS->fV.x0) * fS->fV.ppb, area().left() - 4, area().right() + 4)) return;
  overlayMoved();
  ++fS->stats.playheadMoves;
}

bool ArrTimeline::scroll(const ScrollEvent& e, SkPoint p) {
  const ArrangeScreen::WheelKeys& w = fS->wheel;
  if (e.pinch && !w.pinch) return true;
  uint32_t m = e.mods;
  if (m & kCmd) m = (m & ~(uint32_t)kCmd) | kCtrl;
  float dx = e.dx, dy = e.dy;
  if (dy == 0 && (m & kShift)) dy = dx;  // the Mac turns a wheel sideways by itself while Shift is held
  if (const auto z = fS->zoomBy(e); z != ArrangeScreen::ZoomBy::None) {
    const double f = e.pinch ? std::exp(-dy * 0.01 * w.speed) : fS->wheelZoom(dy);
    if (z == ArrangeScreen::ZoomBy::Height) wheelHeightBy(f, p.y());  // the track under the pointer stays there
    else wheelZoomBy(f, fS->zoomX(p.x()), p.y(), fS->zoomTall(z));
    return true;
  }
  dy = e.dy;
  if (!m && fS->inClip && std::fabs(dy) > std::fabs(dx) && fS->inClip->wheel(p, dy)) return true;
  if (m && m == w.side && dx == 0) { dx = dy; dy = 0; }
  wheelPan(dx, dy, e.precise);
  return true;
}

// ============================================================================================ headers

// task WLP2: the web app's header grid (74 pt rows): picture box, name, M S record, meter on the right edge;
// volume + pan boxes in the middle row; e R automation lanes in the bottom row
void ArrangeScreen::recLevels(std::map<std::string, float> now) {
  if (!fSong) return;
  std::swap(fRecLevels, now);  // now = what was
  float loud = 0;
  for (const auto& [id, v] : fRecLevels) loud = std::max(loud, v);
  if (fRecLit) fRecLit->levelAt(loud);
  for (int i = 0; i < (int)fSong->tracks.size() && i < (int)fRowY.size(); ++i) {
    const std::string& id = fSong->tracks[(size_t)i].id;
    const auto was = now.find(id), is = fRecLevels.find(id);
    if (was == now.end() && is == fRecLevels.end()) continue;
    if (was == now.end() || is == fRecLevels.end() || was->second != is->second) fHeaders->signChanged(id);
  }
}

void ArrangeScreen::making(const std::string& id, Sign sign) {
  const std::string was = std::exchange(fMaking.id, id);
  fMaking.sign = sign;
  if (was == id) return;
  fMaking.part = 0;
  fMaking.run = {};
  fHeaders->signChanged(was);
  fHeaders->signChanged(id);
  if (!id.empty()) fHeaders->animate();
}

TrackSign ArrangeScreen::trackSign(const std::string& id) const {
  if (const float rec = recLevel(id); rec >= 0) return {Sign::Mic, rec, 0, true};
  if (!id.empty() && id == fMaking.id) return {fMaking.sign, fMaking.part, fMaking.run.turned(), true};
  return {};
}

void ArrHeaders::signChanged(const std::string& id) {
  if (id.empty() || !fS->fSong) return;
  const int t = fS->fSong->trackIndex(id);
  if (t >= 0 && t < (int)fS->fRowY.size()) invalidate((signInPicture(t) ? iconRect(t) : nameRect(t)).makeOutset(2, 1));
}

SkRect ArrHeaders::nameRect(int t) const {
  if (fS->hdrGrid(t)) {  // the name's place in the layout of the Track controls window
    const SkRect r = gridRect(t, HpTitle);
    if (!r.isEmpty()) return r;
  }
  if (isThin(t)) return thin(t).name;
  const float y = fS->fRowY[t] - fS->fV.y0, nx = fS->hdrShow[ArrangeScreen::HdrPicture] ? iconRect(t).right() + 6 : contentX(t) + 4;
  return SkRect::MakeLTRB(nx - 2, y + 3, buttonRect(t, 0).left() - 3, y + std::min(fS->rowHeight(t), 25.f));
}
float ArrHeaders::controlsFoot(int t) const {
  float y = fS->fRowY[t] - fS->fV.y0;
  const float top = y, foot = y + fS->rowHeight(t);
  auto see = [&](const SkRect& r) { if (!r.isEmpty() && r.left() >= 0 && r.top() >= top - 1 && r.bottom() <= foot + 1) y = std::max(y, r.bottom()); };
  if (const HdrLayout* L = fS->hdrGrid(t)) {
    for (int p = 0; p < HpCount; ++p) if (p != HpStrip && p != HpLevel && L->on[p]) see(gridRect(t, p));
  } else {
    for (int b = 0; b < 8; ++b) see(buttonRect(t, b));
    see(volRect(t)); see(panRect(t)); see(iconRect(t));
  }
  return y;
}
float ArrHeaders::contentX(int t) const { return fS->fSong->tracks[t].depth * 14.f + 22; }
// a part the commands hdr.* hide sits far outside the headers: it is neither seen nor hit
static constexpr float kHdrAway = -4000;
SkRect ArrHeaders::gridRect(int t, int part) const {
  const HdrLayout* L = fS->hdrGrid(t);
  if (!L) return SkRect::MakeEmpty();
  const SkRect r = SkRect::MakeXYWH(0, fS->fRowY[t] - fS->fV.y0, bounds().width(), fS->rowHeight(t));
  return HdrGrid::of(*L, r, fS->fSong->tracks[t].depth * 14.f).rect(*L, part);
}
static SkRect orAway(SkRect r) { return r.isEmpty() ? SkRect::MakeXYWH(kHdrAway, 0, 14, 15) : r; }
ArrHeaders::Thin ArrHeaders::thin(int t) const {
  Thin T{};
  const song::Track& tr = fS->fSong->tracks[t];
  const bool* show = fS->hdrShow;
  const bool grp = tr.group || tr.bus, two = fS->rowHeight(t) >= kTwoLines;
  const float y = fS->fRowY[t] - fS->fV.y0, h = fS->rowHeight(t), gap = 2, bw = h < 46 ? 13 : 14;
  const float bh = two ? std::clamp((h - 9) / 2, 11.f, 15.f) : std::min(13.f, h - 8);
  const float y1 = std::round(two ? y + (h - 2 * bh - 4) / 2 : y + (h - bh) / 2 - 0.5f), y2 = y1 + bh + 4;
  float l = contentX(t), r = bounds().width() - 21;
  if (h >= 46 && show[ArrangeScreen::HdrPicture]) {
    T.icon = SkRect::MakeXYWH(l, y + 4, 34, std::min(38.f, h - 9));
    l += 38;
  }
  // Mute, Solo and record stand in the same columns on every track
  for (int b = 0; b < 3; ++b) if (b < 2 || !grp) T.btn[b] = SkRect::MakeXYWH(r - (3 - b) * bw - (2 - b) * gap, y1, bw, bh);
  float nameR = T.btn[0].left() - 3;
  const bool vol = show[ArrangeScreen::HdrVolume] && !grp, pan = show[ArrangeScreen::HdrPan] && !tr.bus;  // as in a tall row a group's volume is not dragged here
  if (!two) {  // one line: a short fader where the name leaves room for it
    const float fw = std::min(46.f, nameR - 1 - l - 56);
    if ((vol || pan) && fw >= 26) {
      (vol ? T.vol : T.pan) = SkRect::MakeXYWH(nameR - 1 - fw, y1, fw, bh);
      nameR -= fw + 4;
    }
  } else {  // the second line, from the right: lanes, devices, input monitor, pan; the volume takes the rest
    float x = r;
    auto put = [&](SkRect& q, float w, float keep) {  // `keep` = what has to stay for the volume
      if (x - w - gap - l < keep) return;
      q = SkRect::MakeXYWH(x - w, y2, w, bh);
      x -= w + gap;
    };
    const float fader = vol ? 34 : 0, panW = 34;
    if (show[ArrangeScreen::HdrButtons]) {
      const float left = fader + (pan ? panW + gap : 0);
      // the lanes button is wider, for its arrow, where everything still fits
      const float all = left + 2 * (bw + gap) + (tr.kind == "audio" ? bw + gap : 0);
      put(T.btn[6], x - l - all >= 7 ? bw + 7 : bw, left);
      const bool mon = tr.kind == "audio" && fS->monitorOf && fS->monitorOf(t) >= 0;
      put(T.btn[3], bw, left + (mon ? bw + gap : 0));
      if (mon) put(T.btn[7], bw, left);
    }
    if (pan) put(T.pan, panW, fader);
    if (vol && x - l >= 20) T.vol = SkRect::MakeLTRB(l + 1, y2, x, y2 + bh);
  }
  T.name = SkRect::MakeLTRB(l - 1, y1, std::max(l, nameR), y1 + bh);
  return T;
}
SkRect ArrHeaders::buttonRect(int t, int which) const {
  static constexpr int kParts[] = {HpMute, HpSolo, HpArm, HpEdit, HpRead, HpWrite, HpLanes, HpMon};
  if (which == 7 && !(fS->monitorOf && fS->monitorOf(t) >= 0)) return SkRect::MakeXYWH(kHdrAway, 0, 14, 15);  // audio tracks have it
  if (fS->hdrGrid(t)) return orAway(gridRect(t, kParts[which]));
  if (isThin(t)) return orAway(thin(t).btn[which]);
  float y = fS->fRowY[t] - fS->fV.y0;
  float w = bounds().width(), cx = contentX(t);
  if (which <= 2) return flatLook() ? SkRect::MakeXYWH(w - 72 + which * 18, y + 5, 15, 15)  // together as wide as the pan box under them
                                    : SkRect::MakeXYWH(w - 70 + which * 17, y + 5, 14, 15);
  const float low = y + signsTop(t);
  if (which == 7) return SkRect::MakeXYWH(fS->hdrShow[ArrangeScreen::HdrButtons] ? w - 36 : kHdrAway, low, 14, 15);  // under the record button
  static const float bx[4] = {1, 17, 35, 53}, bw[4] = {13, 14, 14, 34};
  if (!fS->hdrShow[ArrangeScreen::HdrButtons]) cx = kHdrAway;
  return SkRect::MakeXYWH(cx + bx[which - 3], low, bw[which - 3], 15);
}

// ---- the flat look: tracks in full colour (track_look.h)
SkRect ArrHeaders::faceRect(int t) const {
  const float y = fS->fRowY[t] - fS->fV.y0;
  return SkRect::MakeLTRB(fS->fSong->tracks[t].depth * 14.f, y + TrackLook::kGap, bounds().width(), y + fS->rowHeight(t) - TrackLook::kGap);
}
float ArrHeaders::signsTop(int t) const {  // in the middle of the band, where the row has the room
  return !flatLook() ? 47 : 47 + std::clamp(std::floor((fS->rowHeight(t) - 65) / 2), 0.f, 4.f);
}
float ArrHeaders::bandTop(int t) const {
  const bool has = !fS->hdrGrid(t) && !isThin(t) && fS->hdrShow[ArrangeScreen::HdrButtons];
  return has ? fS->fRowY[t] - fS->fV.y0 + 45.5f : 1e9f;
}
SkRect ArrHeaders::stripRect(int t) const {
  if (!flatLook()) return SkRect::MakeEmpty();
  if (const HdrLayout* L = fS->hdrGrid(t)) return L->on[HpStrip] ? gridRect(t, HpStrip) : SkRect::MakeEmpty();
  const SkRect f = faceRect(t);
  return SkRect::MakeLTRB(f.left(), f.top(), f.left() + TrackLook::kStrip, std::min(f.bottom(), bandTop(t)));
}
SkRect ArrHeaders::levelBox(int t) const {
  SkRect r = meterRect(t).makeOutset(1.5f, 1.5f);
  if (const SkRect n = numberRect(t); !n.isEmpty()) r.fTop = n.top();
  return r;
}
SkRect ArrHeaders::numberRect(int t) const {
  if (!flatLook() || fS->hdrGrid(t) || isThin(t)) return SkRect::MakeEmpty();
  const SkRect m = meterRect(t);
  return SkRect::MakeLTRB(m.left() - 1.5f, m.top() - 12, m.right() + 1.5f, m.top() - 1.5f);
}
SkRect ArrHeaders::outRect(int t) const {
  if (!flatLook() || fS->hdrGrid(t) || isThin(t) || !fS->hdrShow[ArrangeScreen::HdrButtons]) return SkRect::MakeEmpty();
  const SkRect lanes = buttonRect(t, 6), mon = buttonRect(t, 7);
  float l = lanes.right() + 6;
  if (const Versions v = versionRects(t); !v.chip.empty()) l = v.chip.back().right() + 6;
  const float r = mon.left() > 0 ? mon.left() - 5 : bounds().width() - 22;
  return r - l < 30 ? SkRect::MakeEmpty() : SkRect::MakeLTRB(l, lanes.top(), r, lanes.bottom());
}
SkRect ArrHeaders::volRect(int t) const {
  if (fS->hdrGrid(t)) return orAway(gridRect(t, HpVol));
  if (isThin(t)) return orAway(thin(t).vol);
  float y = fS->fRowY[t] - fS->fV.y0;
  if (!fS->hdrShow[ArrangeScreen::HdrVolume]) return SkRect::MakeXYWH(kHdrAway, y + 28, 80, 15);
  return SkRect::MakeLTRB(contentX(t) + (fS->hdrShow[ArrangeScreen::HdrPicture] ? 38 : 2), y + 28,
                          bounds().width() - (fS->hdrShow[ArrangeScreen::HdrPan] ? 76 : 21), y + 43);
}
void ArrHeaders::knobSpots(std::vector<KnobSpot>& out) const {
  song::Song* s = fS->song();
  if (!s || mixHidden()) return;
  for (int t = 0; t < (int)s->tracks.size() && t < (int)fS->fRowY.size(); ++t) {
    const SkRect v = volRect(t), p = panRect(t);
    if (v.bottom() < area().top() || v.top() > area().bottom()) continue;
    out.push_back({"t:" + s->tracks[t].id + ":vol", v});
    out.push_back({"t:" + s->tracks[t].id + ":pan", p});
  }
  out.push_back({"ms", masterRect(1)});
}
bool ArrHeaders::signInPicture(int t) const {
  const SkRect r = iconRect(t);
  return r.left() >= 0 && std::min(r.width(), r.height()) >= 18;
}
SkRect ArrHeaders::iconRect(int t) const {
  if (fS->hdrGrid(t)) return orAway(gridRect(t, HpIcon));
  if (isThin(t)) return orAway(thin(t).icon);
  float y = fS->fRowY[t] - fS->fV.y0;
  return SkRect::MakeXYWH(fS->hdrShow[ArrangeScreen::HdrPicture] ? contentX(t) : kHdrAway, y + 5, 34, 38);
}
SkRect ArrHeaders::addZone() const {
  const SkRect r = masterRect(5);
  return SkRect::MakeLTRB(0, r.top() - 14, masterRect(8).left() - 4, r.bottom() + 12);
}
SkRect ArrHeaders::masterRect(int which) const {
  float y0 = fS->masterTop() - fS->fV.y0, w = bounds().width(), kA = ArrangeScreen::kAddH, y = y0 + kA, h = fS->fV.masterH - kA;
  switch (which) {
    case 0: return SkRect::MakeXYWH(0, y, w, h);
    case 5: return SkRect::MakeXYWH(0, y0, w, kA);
    // "+ Add track" is one faint box (10); 6 and 7 are its halves, Audio and Instrument, which share an edge
    case 10: return SkRect::MakeLTRB(18, y0 + 8, w - 58, y0 + 36);
    case 6: { const SkRect b = masterRect(10); return SkRect::MakeLTRB(b.left(), b.top(), b.left() + std::round(b.width() * 0.4f), b.bottom()); }
    case 7: { const SkRect b = masterRect(10); return SkRect::MakeLTRB(b.left() + std::round(b.width() * 0.4f), b.top(), b.right(), b.bottom()); }
    case 8: return SkRect::MakeXYWH(w - 54, y0 + 10, 26, 24);
    case 9: return SkRect::MakeXYWH(w - 28, y0 + 10, 26, 24);
    case 1: return SkRect::MakeLTRB(26, y + 22, w - 22, y + 36);
    default: { static const float bx[3] = {26, 78, 132}, bw[3] = {48, 50, 56}; return SkRect::MakeXYWH(bx[which - 2], y + 41, bw[which - 2], 16); }
  }
}
SkRect ArrHeaders::meterRect(int t) const {
  if (fS->hdrGrid(t)) {
    const SkRect r = gridRect(t, HpLevel);
    return orAway(r.isEmpty() ? r : r.makeInset(std::max(1.5f, (r.width() - 14) / 2), 1.5f));
  }
  float y = fS->fRowY[t] - fS->fV.y0, h = fS->rowHeight(t);
  if (flatLook()) {  // wider, and under the peak's number where the row has one
    const float top = isThin(t) ? 4.5f : 16.5f;
    return SkRect::MakeXYWH(bounds().width() - 17.5f, y + top, 13, std::max(0.f, h - top - 5));
  }
  return SkRect::MakeXYWH(bounds().width() - 17, y + 5, 12, std::max(0.f, h - 12));
}

void ArrHeaders::metersChanged() {
  const auto& now = fS->fMeters;
  if (fMeters.size() != now.size()) placeMeters();
  auto k = [](float v) { float db = v > 1e-5f ? 20 * std::log10(v) : -90; return std::clamp((db + 54) / 54, 0.f, 1.f); };
  // task NPF: meters the open Mixer covers are not touched (they would only redraw the Mixer over them)
  const bool mixerUp = fS->fMixer && !fS->fMixer->hidden();
  const SkRect mr = mixerUp ? fS->fMixer->winRect() : SkRect::MakeEmpty();
  metersBehind = false;
  for (size_t i = 0; i < now.size() && i < fMeters.size(); ++i) {
    // against what the meter was last given, not against the levels before: one that was left out here catches up later
    // (else it would keep an old level for good once the sound has stopped)
    const float l = k(now[i].l), r = k(now[i].r), a = fMeters[i]->given(0), b = fMeters[i]->given(1);
    if (std::fabs(l - a) <= 1e-4f && std::fabs(r - b) <= 1e-4f && (l > 0 || a <= 0) && (r > 0 || b <= 0)) continue;
    if (mixerUp && mr.contains(fMeters[i]->winRect())) { metersBehind = true; continue; }
    fMeters[i]->setLevel(l, r);
  }
}

void ArrHeaders::placeMeters() {
  const size_t n = fS->fSong ? fS->fSong->tracks.size() : 0;
  if (fMeters.size() != n) {
    if (fMeterBox) removeChild(fMeterBox);  // only its own: the note editor's boxes stand here too
    fMeters.clear();
    fMeterBox = add<MeterBox>();
    YGNodeStyleSetPositionType(fMeterBox->node(), YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(fMeterBox->node(), YGEdgeLeft, 0);
    YGNodeStyleSetPosition(fMeterBox->node(), YGEdgeTop, 0);
    for (size_t i = 0; i < n; ++i) {
      MeterView* m = fMeterBox->add<MeterView>(MeterView::StereoBar, 12, 30);
      m->arrow = true;
      m->outset = MeterView::kArrowW + MeterView::kArrowGap + 1;
      YGNodeStyleSetPositionType(m->node(), YGPositionTypeAbsolute);
      fMeters.push_back(m);
    }
    fMeterAt.assign(n, SkRect::MakeLTRB(-1, -1, -2, -2));
    relayout();
  }
  if (fMeterBox && fMeterBox->hidden() != mixHidden()) fMeterBox->setHidden(mixHidden());  // the Blind test covers the headers
  if (fMeterBox && fMeterBox->bounds().width() != bounds().width()) fMeterBox->width(bounds().width()).height(20000);
  for (size_t i = 0; i < n; ++i) {
    SkRect r = meterRect((int)i).makeOffset(0, fS->shiftOf((int)i));
    if (fS->heldRow >= 0 && !fS->isHeld((int)i)) {  // under the rows in the hand its level is out of sight
      const float off = fS->shiftOf(fS->heldRow) - fS->fV.y0;
      if (r.bottom() > fS->fRowY[fS->heldRow] + off && r.top() < fS->fRowY[fS->heldRow + fS->heldRows] + off) r.offset(0, -4000);
    }
    // placed at once: a scrolled or zoomed frame must not lay out the whole window (benchmark B1, 23 Dec 2026)
    if (i < fMeterAt.size() && fMeterAt[i] == r) continue;
    fMeters[i]->placeNow(r);
    fMeterAt[i] = r;
  }
  showOver();
}

// ---- the peak since Play, and the red mark (Ilja's picks of 26 Dec 2026: LK5 ST3 HT2 CL2 NR2)

void ArrHeaders::showOver() {
  if (!fS->fSong) return;
  for (size_t i = 0; i < fMeters.size() && i < fS->fSong->tracks.size(); ++i) fMeters[i]->setOver(!fOver.empty() && fOver.count(fS->fSong->tracks[i].id));
}

void ArrHeaders::peaksIn() {
  if (!fS->fSong) return;
  const auto& T = fS->fSong->tracks;
  bool more = false;
  for (size_t i = 0; i < fS->fMeters.size() && i < T.size(); ++i) {
    const float v = std::max(fS->fMeters[i].l, fS->fMeters[i].r);
    if (v <= 0) continue;
    float& top = fTop[T[i].id];
    if (v <= top) continue;
    const std::string was = peakShort((int)i);
    top = v;
    const bool over = v > 1.001f && fOver.insert(T[i].id).second;
    more |= over;
    if (over || peakShort((int)i) != was) numberChanged((int)i);
  }
  if (more) showOver();
  if (fPeakAt >= 0 && peakText(fPeakAt) != fPeakShown) invalidate(peakBox(fPeakAt).makeOutset(1, 1));
}

void ArrHeaders::peaksAnew() {
  fTop.clear();
  fOver.clear();
  showOver();
  if (fS->fSong) for (int i = 0; i < (int)fS->fSong->tracks.size(); ++i) numberChanged(i);
  if (fPeakAt >= 0) invalidate(peakBox(fPeakAt).makeOutset(1, 1));
}

void ArrHeaders::clearOver(int t) {
  if (t < 0) fOver.clear();
  else if (fS->fSong && t < (int)fS->fSong->tracks.size()) fOver.erase(fS->fSong->tracks[(size_t)t].id);
  showOver();
  if (fS->fSong) for (int i = 0; i < (int)fS->fSong->tracks.size(); ++i) if (t < 0 || i == t) numberChanged(i);
}

int ArrHeaders::levelAt(SkPoint p) const {
  if (!fS->fSong) return -1;
  for (size_t i = 0; i < fS->fSong->tracks.size(); ++i)
    if (fS->rowShown((int)i)) if (const SkRect r = meterRect((int)i); r.height() > 4 && r.makeOutset(3, 1.5f).contains(p.x(), p.y())) return (int)i;
  return -1;
}

std::string ArrHeaders::peakText(int t) const {
  if (!fS->fSong || t < 0 || t >= (int)fS->fSong->tracks.size()) return {};
  const auto it = fTop.find(fS->fSong->tracks[(size_t)t].id);
  if (it == fTop.end() || it->second < 0.001f) return {};
  char b[24];
  const double db = std::round(200 * std::log10(it->second)) / 10;
  std::snprintf(b, sizeof b, "%s%.1f dB", db > 0 ? "+" : "", db == 0 ? 0.0 : db);
  return b;
}

void ArrHeaders::numberChanged(int t) {
  if (t < (int)fS->fRowY.size() && fS->rowShown(t)) if (const SkRect r = numberRect(t); !r.isEmpty()) invalidate(r.makeOffset(0, fS->shiftOf(t)));
}

std::string ArrHeaders::peakShort(int t) const {
  if (!fS->fSong || t < 0 || t >= (int)fS->fSong->tracks.size()) return {};
  const auto it = fTop.find(fS->fSong->tracks[(size_t)t].id);
  if (it == fTop.end() || it->second < 0.001f) return {};
  const int db = (int)std::lround(20 * std::log10(it->second));
  return (db > 0 ? "+" : "") + std::to_string(db);
}

SkRect ArrHeaders::peakBox(int t) const {
  const SkRect r = meterRect(t);
  return SkRect::MakeXYWH(r.left() - MeterView::kArrowGap - MeterView::kArrowW - 62, std::round(r.centerY() - 9), 60, 18);
}

void ArrHeaders::hoverLevel(int t) {
  if (t == fPeakAt) return;
  for (int k : {fPeakAt, t}) if (k >= 0) invalidate(peakBox(k).makeOutset(1, 1));
  fPeakAt = t;
}

void ArrHeaders::hoverWithin(bool in) { if (!in) { hoverLevel(-1); hoverRow(-1); } }

void ArrHeaders::paintPeak(SkCanvas* c, const Ctx& x) {
  fPeakShown = peakText(fPeakAt);
  if (fPeakShown.empty() || !fS->rowShown(fPeakAt)) return;
  const SkRect r = peakBox(fPeakAt);
  c->drawRRect(SkRRect::MakeRectXY(r, markCorner(3), markCorner(3)), fillP(x.th.flat ? x.th.well : pageC(0xff0b0c0e)));
  c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.25f, 0.25f), markCorner(3), markCorner(3)), lineP(withAlpha(x.th.ink, 0.35f), 0.5f));  // apart from the box it stands over
  textAt(c, x, fPeakShown, r.centerX() - textW(x, fPeakShown, 11.5f) / 2, r.centerY() + 4, 11.5f, fPeakShown[0] == '+' ? x.th.meter[3] : x.th.ink);
}

bool ArrHeaders::scroll(const ScrollEvent& e, SkPoint) { fS->fTimeline->wheelPan(0, e.dy, e.precise); return true; }

// ============================================================================================ ruler

void ArrRuler::paint(SkCanvas* c, const Ctx& x) {
  useOverlay();
  // the top half is the loop bar (bar lines and numbers; the loop's look is in loop_hand.cpp: a soft band with a flag at each
  // end, faint stripes and dimmer numbers beside it, grey while looping is off; what has been played of it fills up in the
  // overlay); the lower half is the time (m:ss, ticks from its bottom edge, the
  // playhead's marker sits here); under it each section as a line
  c->clipRect(area());  // the view paints only inside itself (its playhead, labels and grid run past the edges)
  const ArrView& v = fS->fV;
  SkRect b = area();
  const Theme& th = x.th;  // a look of another DAW brings its own ruler
  auto ln = [&](SkColor page, float a) { return th.lk ? withAlpha(th.lkRulerLine, a) : pageC(page); };
  auto tx = [&](SkColor page, float a) { return th.lk ? withAlpha(th.lkRulerTxt, a) : pageC(page); };
  c->drawRect(SkRect::MakeLTRB(b.left(), 0, b.right(), kRowA), fillP(th.lk ? th.lkRuler : shaded(pageC(kBarTop))));
  c->drawRect(SkRect::MakeLTRB(b.left(), kRowA, b.right(), b.height()), fillP(th.flat ? th.lkRuler : th.lk ? shade(th.lkRuler, -0.06f) : shaded(pageC(kBarLow))));
  // a thin dark line between the loop bar and the time bar (the flat look: one even grey)
  c->save();
  auto label = [&](const std::string& t, float gx, float y, const SkFont& f, const SkPaint& p) { utf8::draw(c, t, gx, y, f, p); };
  if (!th.flat) c->drawLine(b.left(), kRowA - 0.5f, b.right(), kRowA - 0.5f, lineP(SkColorSetARGB(th.light ? 46 : 110, 0, 0, 0)));
  song::Song* S = fS->fSong.get();
  auto xOf = [&](double beat) { return float((beat - v.x0) * v.ppb); };
  SkRect clip = c->getLocalClipBounds();
  const double b0 = v.x0 + clip.left() / v.ppb - 1, b1 = v.x0 + clip.right() / v.ppb + 1;
  // the loop band
  const LoopSpan loop = roundSpan(fS, v.x0, v.ppb);  // the clip's own loop while its notes or warp are open; in Live the part that goes round
  const float lx1 = loop.x1, lx2 = loop.x2;
  const bool hasLoop = loop.has, on = loop.on;
  auto hatch = [&](float xa, float xb) {
    drawLoopHatch(c, th, xa, xb, 0, kRowA - 1, v.x0, v.ppb);
  };
  if (on) {  // only while looping is on; over the whole ruler, also over the track headers and before bar 1 (Ilja, 23 Dec)
    hatch(std::max(b.left(), clip.left()), std::min(clip.right(), lx1));
    hatch(std::max(clip.left(), lx2), std::min(b.right(), clip.right()));
  }
  if (hasLoop && lx2 > b.left() - 8 && lx1 < b.right() + 8) drawLoopBand(c, th, this, loop, 0, kRowA - 1, fGlow);
  // bar numbers: a line over the loop bar's whole height and the number beside it; the in-between numbers fade in as
  // there is room
  SkFont nf = x.text.inter(th.flat ? 400 : 600, 11);
  double lb = 1;
  while (lb * 4 * v.ppb < 44) lb *= 2;
  const int hs = lb > 1 ? int(lb / 2) : 1;
  if (S && S->skipB > S->skipA) {  // task RST-A: the skipped part, a red band with "Skip" at its end
    const SkRect r = SkRect::MakeLTRB(xOf(S->skipA), kRowA + 1.5f, xOf(S->skipB), kRowB - 1.5f);
    c->drawRRect(SkRRect::MakeRectXY(r, ctlCorner(3), ctlCorner(3)), fillP(withAlpha(pageC(0xffc9473f), 0.6f)));
    if (r.width() > 40) { const SkFont lf = labelFont(x.text, "Skip", 9.5f); utf8::draw(c, "Skip", r.right() - 4 - utf8::width(lf, "Skip"), r.centerY() + 3.4f, lf, fillP(pageC(0xffffe3e0))); }
  }
  const bool flat = !S || S->sigs.flat();  // else other time signatures: a number on each bar's own start
  auto barStart = [&](int bar) { return flat ? bar * 4.0 : S->sigs.barStart(bar); };
  const int firstBar = flat ? int(std::max(0.0, b0) / 4) : S->sigs.pos(std::max(0.0, b0)).bar;
  auto faded = [](SkColor col, float share) { return SkColorSetA(col, (U8CPU)std::lround(SkColorGetA(col) * share)); };
  auto ink = [&](double beat, SkColor col) { return loopNumber(loop, beat, col, 0, kRowA - 1, v.x0, v.ppb); };
  auto loopStarts = [&](double beat) { return hasLoop && std::fabs(beat - loop.a) < 1e-6; };  // the loop's own line stands there
  const SkColor num = tx(0xffd5d8df, 1), chosen = th.flat ? th.ink : num;  // the numbers inside a loop that is on
  auto bars = [&](SkColor num, SkColor between, SkColor line, float soft) {
    for (int bar = firstBar / hs * hs; barStart(bar) <= b1; bar += hs) {
      const float gx = std::floor(xOf(barStart(bar))) + 0.5f;
      const bool full = bar % int(lb) == 0;
      const float room = float(hs * 4 * v.ppb);  // the numbers between come as the room grows; the flat look's are narrow
      const float a = full ? 1.f : std::clamp(th.flat ? (room - 24) / 6 : (room - 28) / 16, 0.f, 1.f);
      const double at = barStart(bar);
      const float share = loopShare(loop, at);
      if (!loopStarts(at)) c->drawLine(gx, full ? 0 : kRowA - 6, gx, kRowA - 1, lineP(faded(line, share)));
      if (a >= 0.02f) label(std::to_string(bar + 1), gx + loopLabelAt(loop, fGlow, at, 4), 11.5f, nf, ink(at, withAlpha(on && share == 1 ? chosen : full ? num : between, a * share)));
    }
    if (v.ppb < 7) return;  // the beats: short ticks, zoomed in with bar.beat beside them
    const SkFont bf = x.text.inter(400, 10.5f);
    for (int bar = firstBar; barStart(bar) <= b1; ++bar) {
      const double s0 = barStart(bar), len = barStart(bar + 1) - s0, one = flat ? 1.0 : 4.0 / S->sigs.pos(s0).sig->d;
      for (int k = 1; k * one < len - 1e-6; ++k) {
        const double at = s0 + k * one;
        const float gx = std::floor(xOf(at)) + 0.5f, share = loopShare(loop, at);
        if (!loopStarts(at)) c->drawLine(gx, kRowA - 5, gx, kRowA - 1, lineP(faded(line, share)));
        if (v.ppb >= 46 && one * v.ppb >= 34) label(std::to_string(bar + 1) + "." + std::to_string(k + 1), gx + loopLabelAt(loop, fGlow, at, 3), 11.5f, bf, ink(at, withAlpha(num, soft * share)));
      }
    }
  };
  bars(num, th.flat ? th.dis : num, ln(0xff6a6e78, 0.8f), 0.55f);
  // the time row: m:ss (at least 56 points apart), small ticks from its bottom edge between
  const bool map = S && S->tempo.on();  // task RST-A: seconds follow the tempo changes
  const double from = std::max(0.0, b0), bps = map ? (b1 - from) / std::max(1e-6, S->tempo.span(from, b1)) : (S ? std::max(1.0, S->bpm) : 120) / 60, pps = bps * v.ppb;
  static const double L[][2] = {{0.1, 0.02}, {0.2, 0.05}, {0.5, 0.1}, {1, 0.2}, {2, 0.5}, {5, 1}, {10, 2}, {15, 5}, {30, 5}, {60, 10}, {120, 30}, {300, 60}, {600, 120}, {1200, 300}, {1800, 300}, {3600, 600}};
  double T = 3600, mn = 600;
  for (auto& e : L) if (e[0] * pps >= 56) { T = e[0]; mn = e[1]; break; }
  const int ratio = std::max(1, (int)std::lround(T / mn));
  SkFont tf = x.text.inter(500, 10.5f);
  const float by = kRowB;
  const double s0 = map ? S->tempo.secOf(from) : from / bps, s1 = map ? S->tempo.secOf(b1) : b1 / bps;
  for (long m = std::max(0L, (long)std::ceil(s0 / mn - 1e-9)), n = 0; n < 1200; ++m, ++n) {
    const double t = m * mn;
    if (t > s1) break;
    const float gx = std::floor(xOf(map ? S->tempo.beatOf(t) : t * bps)) + 0.5f;
    const bool major = m % ratio == 0;
    c->drawLine(gx, by - (major ? 5.f : 3.f), gx, by, lineP(major ? ln(0xff6a6e78, 1) : ln(0xff3f434a, 0.6f)));
    if (major) {
      char lt[24];
      const double sec = std::round(t * 10) / 10;
      const int mi = int(sec / 60), sc = int(std::fmod(sec, 60));
      if (T < 1) std::snprintf(lt, sizeof lt, "%d:%04.1f", mi, std::fmod(sec, 60));
      else std::snprintf(lt, sizeof lt, "%d:%02d", mi, sc);
      label(lt, gx + 3, by - 3, tf, fillP(th.flat ? th.mut : withAlpha(num, th.lk ? 0.8f : 0.42f)));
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
  if (fS->fSong) fS->edge()->paintRuler(c, x);
  if (const SkRect q = partTag(fPart); !q.isEmpty()) drawPartTag(c, x, q, S->sections[(size_t)fPart]);
  c->restore();
  c->drawLine(b.left(), b.height() - 0.5f, b.right(), b.height() - 0.5f, lineP(th.lk ? th.lkSep : pageC(0xff0f1113)));
}

// The playhead's overlays (the line, the marker, what they show) are in arrange/playhead_live.cpp.
void ArrRuler::playheadTo(double beat) {
  bool show = fPlay.moved(this, (beat - fS->fV.x0) * fS->fV.ppb, area().left() - 8, area().right() + 8);
  if (fS->phLook.head == "flag" && fS->fSong && !fS->fSong->liveOn) {  // the flag's text counts on between two pixels
    std::string t = fS->phFlagText(beat);
    if (t != fFlagShown) { fFlagShown = std::move(t); show = true; }
  }
  if (show) overlayMoved();
}

bool ArrRuler::scroll(const ScrollEvent& e, SkPoint p) {
  // over the ruler the wheel zooms by itself (as in the page); the keys for the other style and the height work here too
  const auto z = fS->zoomBy(e);
  float d = std::fabs(e.dy) > std::fabs(e.dx) ? e.dy : 0;
  if (d == 0 && z != ArrangeScreen::ZoomBy::None && (e.mods & kShift)) d = e.dx;  // the Mac turns the wheel sideways with Shift
  if (d == 0) { fS->fTimeline->wheelPan(e.dx, 0, e.precise); return true; }
  if (e.pinch && !fS->wheel.pinch) return true;
  const double f = e.pinch ? std::exp(-d * 0.01 * fS->wheel.speed) : fS->wheelZoom(d);
  if (z == ArrangeScreen::ZoomBy::Height) fS->fTimeline->wheelHeightBy(f, 0);
  else fS->fTimeline->wheelZoomBy(f, fS->zoomX(p.x()), 0, fS->zoomTall(z));  // the topmost track stays
  return true;
}

}  // namespace fn::ui
