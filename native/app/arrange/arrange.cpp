// Fortuan Native (task NUI stage 6): the arrangement screen (see arrange.h).
#include "arrange/arrange.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>

#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"
#include "include/core/SkPictureRecorder.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
SkPaint fillP(SkColor c) { SkPaint p; p.setColor(c); p.setAntiAlias(true); return p; }
SkPaint lineP(SkColor c, float w = 1) { SkPaint p; p.setColor(c); p.setStroke(true); p.setStrokeWidth(w); p.setAntiAlias(false); return p; }

void textAt(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, float size, SkColor col, bool mono = false, bool bold = false) {
  SkFont f = mono ? x.text.mono() : x.text.ui();
  f.setSize(size);
  if (bold) f.setEmbolden(true);
  c->drawSimpleText(s.data(), s.size(), SkTextEncoding::kUTF8, px, py, f, fillP(col));
}
float textW(const Ctx& x, const std::string& s, float size, bool mono = false) {
  SkFont f = mono ? x.text.mono() : x.text.ui();
  f.setSize(size);
  return f.measureText(s.data(), s.size(), SkTextEncoding::kUTF8);
}
// the beat step between drawn lines so they stay at least minPx apart (16ths, beats, bars, 2/4/8/16... bars)
double gridStep(double ppb, double minPx) {
  for (double s : {0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0, 64.0, 128.0, 256.0})
    if (s * ppb >= minPx) return s;
  return 512;
}
std::string fmtBpm(double b) { char t[32]; std::snprintf(t, sizeof t, "%.2f", b); return t; }
}  // namespace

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
  fFollowBtn = bar->add<Button>("Follow", [this] { follow = !follow; fFollowBtn->setOn(follow); });
  fFollowBtn->setOn(true);
  fFollowBtn->tip = "The view follows the playhead";
  bar->add<View>()->grow();
  fStatus = bar->add<Label>("", 1, Label::Mut);
  fStatus->width(220);
  fStatus->lines(1);
  // ---- overview
  fOverview = add<ArrOverview>(this);
  // ---- body: headers | ruler + timeline
  View* body = add<View>();
  body->row().grow();
  View* left = body->add<View>();
  left->width(214);
  View* corner = left->add<Box>(Box::Panel2);
  corner->height(38);
  fHeaders = left->add<ArrHeaders>(this);
  fHeaders->grow();
  left->add<Box>(Box::Line)->height(0);
  body->add<Box>(Box::Line)->width(1);
  View* right = body->add<View>();
  right->grow();
  fRuler = right->add<ArrRuler>(this);
  fTimeline = right->add<ArrTimeline>(this);
  char d[64];
  std::snprintf(d, sizeof d, "fortuan-native-%d", (int)std::chrono::steady_clock::now().time_since_epoch().count() % 100000);
  fWorkDir = (std::filesystem::temp_directory_path() / d).string();
  fStatus->setText("Sound: " + fEngine->name());
}

ArrangeScreen::~ArrangeScreen() {
  fEngine.reset();
  std::error_code ec;
  std::filesystem::remove_all(fWorkDir, ec);
}

float ArrangeScreen::rowHeight(int t) const {
  if (!fSong || t < 0 || t >= (int)fSong->tracks.size()) return fV.rowH;
  return fSong->tracks[t].bus ? fV.groupH : fV.rowH;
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

bool ArrangeScreen::openSong(std::unique_ptr<song::Song> s) {
  if (!s) return false;
  if (playing()) fEngine->stop();
  fSong = std::move(s);
  fV.x0 = 0;
  fV.y0 = 0;
  // fit the song (or 64 bars) into the width
  float w = timelineWidth() > 50 ? timelineWidth() : 1000;
  fV.ppb = std::clamp(w / std::min(fSong->endBeat + 8, 256.0), 2.0, 60.0);
  fCursor = fBeat = 0;
  fName->setText(fSong->name);
  fTempo->setValue(fSong->bpm);
  fLoopBtn->setOn(fSong->loopOn);
  updateRows();
  songChanged(true);
  return true;
}

void ArrangeScreen::songChanged(bool reload) {
  fTimeline->dropPictures();
  fOverview->drop();
  if (reload) reloadEngine();
  viewChanged();
  fHeaders->invalidate();
}

void ArrangeScreen::reloadEngine() {
  if (!fSong) return;
  if (fEngine->loading()) { fReloadAgain = true; wake(); return; }
  std::error_code ec;
  std::filesystem::create_directories(fWorkDir, ec);
  std::string scene = fSong->sceneJson(48000, fWorkDir + "/audio");
  fStatus->setText(fEngine->name() + ": loading…");
  ++stats.loads;
  fEngine->load(scene, fWorkDir, [this](bool ok, std::string res) {
    stats.loadOk = ok;
    stats.lastLoad = res;
    if (fSong) fEngine->setLoop(fSong->loopOn, fSong->loopA, fSong->loopB);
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
  fEngine->play(beat);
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
  fTimeline->dropPictures();  // muted tracks draw grey
  fTimeline->invalidate();
  fHeaders->invalidate();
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
    fClock->set(b, fSong->bpm);
    // follow, page by page: one full redraw per page instead of a scroll every frame
    float x = float((b - fV.x0) * fV.ppb), w = timelineWidth();
    if (pl && follow && (x > w * 0.92f || x < 0)) {
      fV.x0 = b - w * 0.04 / fV.ppb;
      ++stats.follows;
      viewChanged();
    }
    if (!pl && fWasPlaying) { fPlayBtn->setOn(false); fPlayBtn->setText("▶ Play"); }
  }
  // meters: what the engine measured (30 a second is enough for the eye)
  if (fSong && now - fLastMeterT >= 1 / 30.0) {
    fLastMeterT = now;
    std::vector<std::pair<std::string, song::Meter>> m;
    std::vector<song::Meter> old = fMeters;
    bool changed = false;
    if (fEngine->meters(m)) {
      for (auto& e : fMeters) e = {};
      for (auto& [id, v] : m) { auto it = fTrackIndex.find(id); if (it != fTrackIndex.end()) fMeters[it->second] = v; }
      changed = true;
    } else if (!pl) {  // fall to zero after a stop
      for (auto& e : fMeters) { if (e.l > 0 || e.r > 0) changed = true; e.l *= 0.6f; e.r *= 0.6f; if (e.l < 0.002f) e.l = 0; if (e.r < 0.002f) e.r = 0; }
    }
    if (changed) { ++stats.meterUpdates; fHeaders->metersChanged(old); }
  }
  fWasPlaying = pl;
  bool meterTail = false;
  for (auto& e : fMeters) if (e.l > 0 || e.r > 0) meterTail = true;
  if (pl || fEngine->loading() || meterTail || fReloadAgain) return true;
  wakeAt(now + 0.25);  // a finished load that came between frames
  return false;
}

bool ArrangeScreen::key(const KeyEvent& e) {
  if (!e.down || e.mods & (kPrimary | kAlt)) return false;
  switch (e.key) {
    case Key::Space: togglePlay(); return true;
    case Key::Home: locate(0); return true;
    case Key::L: toggleLoop(); return true;
    case Key::Left: scrollBy(-16 * 40 / fV.ppb / 16, 0); return true;
    case Key::Right: scrollBy(16 * 40 / fV.ppb / 16, 0); return true;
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
  uint64_t k = (uint64_t)ti << 32 | (uint32_t)ci;
  auto it = fPics.find(k);
  if (it != fPics.end()) return it->second;
  const song::Track& t = fS->fSong->tracks[ti];
  const song::Clip& c = t.clips[ci];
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
      if (y > clip.bottom() || y + h < clip.top()) continue;
      if (S->tracks[i].bus) c->drawRect(SkRect::MakeXYWH(clip.left(), y, clip.width(), h), fillP(withAlpha(th.panel, 0.55f)));
      else if (i % 2) c->drawRect(SkRect::MakeXYWH(clip.left(), y, clip.width(), h), fillP(withAlpha(th.panel, 0.18f)));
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
  // clips
  clipsDrawn = 0;
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    const song::Track& t = S->tracks[i];
    float y = fS->fRowY[i] - v.y0, h = fS->rowHeight((int)i);
    if (y > clip.bottom() || y + h < clip.top() || t.clips.empty()) continue;
    for (size_t j = 0; j < t.clips.size(); ++j) {
      const song::Clip& k = t.clips[j];
      if (k.start + k.len < b0 || k.start > b1) continue;
      ++clipsDrawn;
      SkRect r = SkRect::MakeLTRB(xOf(k.start) + 0.5f, y + 1.5f, xOf(k.start + k.len) - 0.5f, y + h - 1.5f);
      bool dim = t.mute || k.mute;
      SkColor base = dim ? th.panel2 : t.color;
      c->drawRRect(SkRRect::MakeRectXY(r, 3, 3), fillP(withAlpha(base, dim ? 0.8f : 0.28f)));
      SkRect top = SkRect::MakeLTRB(r.left(), r.top(), r.right(), r.top() + 13);
      c->save();
      c->clipRRect(SkRRect::MakeRectXY(r, 3, 3), true);
      c->drawRect(top, fillP(withAlpha(base, dim ? 0.9f : 0.7f)));
      if (r.width() > 24) {
        c->save();
        c->clipRect(top.makeInset(3, 0));
        textAt(c, x, k.name, r.left() + 4, r.top() + 10, 10, dim ? th.mut : 0xff0b0c10, false, true);
        c->restore();
      }
      // the notes / waveform, recorded once in beat units
      SkRect body = SkRect::MakeLTRB(r.left(), r.top() + 14, r.right(), r.bottom() - 2);
      if (body.height() > 3 && r.width() > 2) {
        sk_sp<SkPicture> pic = picture((int)i, (int)j, th);
        SkMatrix m = SkMatrix::Translate(xOf(k.start), body.top());
        m.preScale((float)v.ppb, body.height());
        c->clipRect(body);
        c->drawPicture(pic, &m, nullptr);
      }
      c->restore();
      c->drawRRect(SkRRect::MakeRectXY(r, 3, 3), [&] { SkPaint p = lineP(withAlpha(base, dim ? 0.6f : 0.95f)); p.setAntiAlias(true); return p; }());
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
  float px = xOf(fS->fBeat);
  fPlayX = px;
  if (px < -2 || px > bounds().width() + 2) return;
  c->drawRect(SkRect::MakeXYWH(std::round(px) - 0.75f, 0, 1.5f, bounds().height()), fillP(x.th.ink));
}

void ArrTimeline::playheadTo(double beat) {
  float px = xOf(beat);
  if (std::fabs(px - fPlayX) < 0.25f) return;
  float h = bounds().height();
  if (fPlayX > -3) invalidate(SkRect::MakeXYWH(std::round(fPlayX) - 2, 0, 4, h));
  invalidate(SkRect::MakeXYWH(std::round(px) - 2, 0, 4, h));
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

bool ArrTimeline::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.button == 0) {
    fS->focus();
    fS->locate(beatAt(p.x()));
    return true;
  }
  if (e.kind == PointerEvent::Down && e.button == 2) { fDrag = true; fLast = p; return true; }  // middle drag pans
  if (e.kind == PointerEvent::Move && fDrag) { fS->scrollBy(-(p.x() - fLast.x()) / fS->fV.ppb, -(p.y() - fLast.y())); fLast = p; return true; }
  if (e.kind == PointerEvent::Up) fDrag = false;
  return false;
}

// ============================================================================================ headers

SkRect ArrHeaders::buttonRect(int t, int which) const {
  float y = fS->fRowY[t] - fS->fV.y0, h = fS->rowHeight(t);
  float w = bounds().width();
  return SkRect::MakeXYWH(w - 74 + which * 22, y + (h - 18) / 2, 19, 18);
}
SkRect ArrHeaders::meterRect(int t) const {
  float y = fS->fRowY[t] - fS->fV.y0, h = fS->rowHeight(t);
  return SkRect::MakeXYWH(bounds().width() - 26, y + 4, 9, h - 8);
}

void ArrHeaders::paint(SkCanvas* c, const Ctx& x) {
  c->clipRect(bounds());  // the view paints only inside itself (its playhead, labels and grid run past the edges)
  const Theme& th = x.th;
  c->drawRect(bounds(), fillP(th.panel));
  song::Song* S = fS->fSong.get();
  if (!S) return;
  SkRect clip = c->getLocalClipBounds();
  const float w = bounds().width();
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    const song::Track& t = S->tracks[i];
    float y = fS->fRowY[i] - fS->fV.y0, h = fS->rowHeight((int)i);
    if (y > clip.bottom() || y + h < clip.top()) continue;
    SkRect row = SkRect::MakeXYWH(0, y, w, h);
    c->drawRect(row, fillP(t.bus ? th.panel2 : (i % 2 ? mix(th.panel, th.panel2, 0.6f) : th.panel)));
    float ind = 6 + t.depth * 10;
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(ind, y + 4, 4, h - 8), 2, 2), fillP(t.mute ? th.dis : t.color));
    // name (clipped before the buttons)
    c->save();
    c->clipRect(SkRect::MakeLTRB(ind + 8, y, w - 104, y + h));
    textAt(c, x, t.name, ind + 10, y + (t.bus ? h / 2 + 4.5f : 18), t.bus ? 12 : 12.5f, t.mute ? th.dis : th.ink, false, t.bus);
    if (!t.bus) {
      std::string sub = t.kind == "inst" ? "Instrument" : t.kind == "audio" ? "Audio" : t.kind;
      textAt(c, x, sub, ind + 10, y + 33, 10, th.mut);
    }
    c->restore();
    // pan: a small arc with the position dot (the stereoscope comes with the stage 5 materials)
    if (!t.bus) {
      float cx = w - 90, cy = y + h / 2 + 3, r = 7;
      SkPaint arc = lineP(th.line, 2);
      arc.setAntiAlias(true);
      c->drawArc(SkRect::MakeLTRB(cx - r, cy - r, cx + r, cy + r), 180, 180, false, arc);
      float a = float(3.14159265358979 * (1 - (t.pan + 1) / 2));
      c->drawCircle(cx + r * std::cos(a), cy - r * std::sin(a), 2.2f, fillP(std::fabs(t.pan) > 0.01 ? th.accent : th.lab));
    }
    // mute / solo
    for (int b = 0; b < 2; ++b) {
      SkRect br = buttonRect((int)i, b);
      bool on = b == 0 ? t.mute : t.solo;
      SkColor face = on ? (b == 0 ? 0xffe0a03b : 0xff3b78e0) : th.panel2;
      c->drawRRect(SkRRect::MakeRectXY(br, 3, 3), fillP(face));
      c->drawRRect(SkRRect::MakeRectXY(br.makeInset(0.5f, 0.5f), 3, 3), [&] { SkPaint p = lineP(th.line); p.setAntiAlias(true); return p; }());
      const char* l = b == 0 ? "M" : "S";
      textAt(c, x, l, br.centerX() - textW(x, l, 10.5f) / 2, br.centerY() + 4, 10.5f, on ? 0xff101114 : th.lab, false, true);
    }
    c->drawLine(0, std::floor(y + h) - 0.5f, w, std::floor(y + h) - 0.5f, lineP(th.line));
  }
}

void ArrHeaders::metersChanged(const std::vector<song::Meter>& old) {
  const auto& now = fS->fMeters;
  if (fMeters.size() != now.size()) placeMeters();
  auto k = [](float v) { float db = v > 1e-5f ? 20 * std::log10(v) : -90; return std::clamp((db + 54) / 54, 0.f, 1.f); };
  for (size_t i = 0; i < now.size() && i < fMeters.size(); ++i) {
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
      MeterView* m = add<MeterView>(MeterView::StereoBar, 9, 30);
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

bool ArrHeaders::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind != PointerEvent::Down || !fS->fSong) return e.kind == PointerEvent::Up;
  for (size_t i = 0; i < fS->fSong->tracks.size(); ++i)
    for (int b = 0; b < 2; ++b)
      if (buttonRect((int)i, b).makeOutset(2, 2).contains(p.x(), p.y())) { fS->toggleTrack((int)i, b == 0 ? "mute" : "solo"); return true; }
  return true;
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
  fPlayX = px;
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

bool ArrRuler::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down || (e.kind == PointerEvent::Move && window() && window()->captured() == this)) {
    fS->locate(fS->fV.x0 + p.x() / fS->fV.ppb);
    return true;
  }
  return e.kind == PointerEvent::Up;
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
  fPlayX = px;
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
