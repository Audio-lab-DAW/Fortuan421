// Fortuan Native: moving around the arrangement by hand, the way the old app worked. Empty space is dragged like paper and
// glides on when it is let go; double-clicks make things; the edges of a header make the tracks taller; the handles on
// an audio clip set its gain and the curve of its fades. The glide runs on the window's frame clock, only while it moves.
#include <algorithm>
#include <chrono>
#include <cmath>

#include "arrange/range_box.h"
#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "clipfx/tools.h"
#include "core/ui/anim.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "mixer/mixer.h"

namespace fn::ui {

// ---- the glide
double (*ArrTimeline::handClock)() = [] { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); };

void ArrTimeline::handDown(SkPoint p) {
  fVel = {0, 0};
  fTrail.clear();
  handTrail(p);
}
void ArrTimeline::handTrail(SkPoint p) {  // where the pointer was in the last tenth of a second
  const double t = handClock();
  fTrail.push_back({t, p});
  while (fTrail.size() > 2 && t - fTrail.front().first > 0.1) fTrail.erase(fTrail.begin());
}
void ArrTimeline::handDrag(SkPoint p) {
  handTrail(p);
  if (!(fS->playing() && fS->follow)) fS->fV.x0 = fView0.x0 - (p.x() - fP0.x()) / fS->fV.ppb;  // Follow holds the view in time
  fS->fV.y0 = fView0.y0 - (p.y() - fP0.y());
  fS->roam();
  fS->roamTop();
  fS->viewChanged();
}
void ArrTimeline::handUp() {
  if (fTrail.size() < 2) return;
  const auto [t0, a] = fTrail.front();
  const auto [t1, b] = fTrail.back();
  fTrail.clear();
  if (handClock() - t1 > 0.06 || t1 - t0 < 0.008) return;  // held still before letting go
  const float dt = float((t1 - t0) * 1000);
  fVel = {-(b.x() - a.x()) / dt, -(b.y() - a.y()) / dt};  // points per millisecond of the view
  if (fS->playing() && fS->follow) fVel.fX = 0;
  if (std::hypot(fVel.x(), fVel.y()) < 0.25f || Tween::instant) { fVel = {0, 0}; return; }
  fGlideT = now();
  animate();
}
// ---- the wheel: every notch adds to what is left to do, and that eases out
void ArrTimeline::wheelStart() {
  fVel = {0, 0};
  if (fWheel.on()) return;
  fWheelT = now();
  animate();
}
void ArrTimeline::wheelPan(float dx, float dy, bool precise) {
  if (precise || Tween::instant) {  // a trackpad is smooth by itself
    fVel = {0, 0};
    fS->scrollBy(-dx / fS->fV.ppb, -dy);
    return;
  }
  wheelStart();
  fWheel.x += dx;
  fWheel.y += dy;
}
void ArrTimeline::wheelZoomBy(double f, float x, float y, bool tall) {
  if (Tween::instant) { fS->zoomView(f, x, y, tall); return; }
  wheelStart();
  fWheel.zoom += std::log(f);
  fWheelX = x;
  fWheelTall = tall;
  fWheelZy = y;
}
void ArrTimeline::wheelHeightBy(double f, float y) {
  if (Tween::instant) { fS->tallerAt(f, fS->fV.y0 + y); return; }
  wheelStart();
  fWheel.tall += std::log(f);
  fWheelY = y;
}
bool ArrTimeline::wheelStep(double t) {
  if (!fWheel.on()) return false;
  const double k = 1 - std::exp(-std::clamp(t - fWheelT, 1 / 240.0, 0.064) / 0.04);
  fWheelT = t;
  auto part = [k](double& left, double end) {
    const double d = std::fabs(left) < end ? left : left * k;
    left -= d;
    return d;
  };
  const double dx = part(fWheel.x, 0.4), dy = part(fWheel.y, 0.4), z = part(fWheel.zoom, 0.003), h = part(fWheel.tall, 0.003);
  if (dx != 0 || dy != 0) fS->scrollBy(-dx / fS->fV.ppb, (float)-dy);
  if (z != 0) fS->zoomView(std::exp(z), fWheelX, fWheelZy, fWheelTall);
  if (h != 0) fS->tallerAt(std::exp(h), fS->fV.y0 + fWheelY);
  return fWheel.on();
}

bool ArrTimeline::tick(double t) {
  const bool pic = fS->picStep(t), wheel = wheelStep(t), names = nameStep(t), waves = waveStep(t) || wheel || pic || names;
  if (fVel.x() == 0 && fVel.y() == 0) return waves;
  const double dt = std::clamp((t - fGlideT) * 1000, 0.0, 50.0), k = std::pow(0.998, dt), way = (1 - k) / -std::log(0.998);
  fGlideT = t;
  ArrView& v = fS->fV;
  const double x = v.x0;
  const float y = v.y0, dx = fVel.x() * (float)way, dy = fVel.y() * (float)way;
  v.x0 += dx / v.ppb;
  v.y0 += dy;
  fS->roam();
  fS->roamTop();
  fS->viewChanged();
  // at the start or the end of the song that direction stops
  fVel.fX = std::fabs(dx) > 0.01f && std::fabs(v.x0 - x) * v.ppb <= 0.01 ? 0 : fVel.x() * (float)k;
  fVel.fY = std::fabs(dy) > 0.01f && std::fabs(v.y0 - y) <= 0.01f ? 0 : fVel.y() * (float)k;
  if (std::hypot(fVel.x(), fVel.y()) < 0.02f) fVel = {0, 0};
  return waves || fVel.x() != 0 || fVel.y() != 0;
}

// ---- quiet waves grow under the pointer

float ArrTimeline::quietZoom(const song::Clip& k) const {
  const song::Song* S = fS->fSong.get();
  if (!waveHover || k.midi || fHeld) return 1;
  auto it = S->peaks.find(k.buf);
  if (it == S->peaks.end() || it->second.n() <= 0) return 1;
  const song::Peaks& P = it->second;
  const double bin = P.frames / P.sr / P.n() * S->bpm / 60;  // beats
  int m = 0;
  for (int i = std::max(0, (int)(k.off / bin)), n = std::min(P.n(), (int)std::ceil((k.off + k.len) / bin)); i < n; ++i)
    m = std::max({m, std::abs((int)P.mm[2 * i]), std::abs((int)P.mm[2 * i + 1])});
  const float p = m / 32767.f;
  return p <= 0.0005f || p >= 0.8f ? 1 : std::min(16.f, 0.836f / p);
}

void ArrTimeline::waveTargets() {
  const song::Song* S = fS->fSong.get();
  if (!S || !window()) return;
  int a, b;
  const bool on = !fHover.clipId.empty() && S->findClip(fHover.clipId, a, b);
  const float z = on ? quietZoom(S->tracks[a].clips[b]) : 1;
  bool known = false, move = false;
  const double now = window()->now();
  for (auto& w : fWaves) {
    const float to = on && w.id == fHover.clipId ? z : 1;
    known |= on && w.id == fHover.clipId;
    if (to != w.to) { w.from = w.z; w.to = to; w.t0 = now; move = true; }
  }
  if (on && !known && z > 1.01f) { fWaves.push_back({fHover.clipId, 1, 1, z, now}); move = true; }
  if (move) animate();
}

bool ArrTimeline::waveStep(double now) {
  bool more = false;
  for (size_t i = fWaves.size(); i-- > 0;) {
    WaveZoom& w = fWaves[i];
    if (w.z == w.to && w.to != 1) continue;  // stands
    const double u = Tween::instant ? 1 : std::clamp((now - w.t0) / 0.12, 0.0, 1.0);
    w.z = u >= 1 ? w.to : w.from + (w.to - w.from) * float(1 - std::pow(1 - u, 3));
    int a, b;
    if (fS->fSong && fS->fSong->findClip(w.id, a, b)) invalidate(clipRect(a, b));
    if (u < 1) more = true;
    else if (w.to == 1) fWaves.erase(fWaves.begin() + (long)i);
  }
  return more;
}

// ---- double-clicks on empty space
void ArrTimeline::emptyDouble(SkPoint p) {
  song::Song* S = fS->fSong.get();
  const float yc = p.y() + fS->fV.y0;
  const int ti = fS->trackAtY(yc);
  const SkRect wr = winRect();
  const SkPoint at{wr.left() + p.x() * winScale(), wr.top() + p.y() * winScale()};
  // under the tracks: a small search for the instrument of a new one (Ilja, 25 Dec 2026, BR7); a right-click has the menu
  if (ti < 0) {
    if (fS->quickInstrument) fS->quickInstrument(-1, at); else fS->emptyMenu(at);
    return;
  }
  const song::Track& t = S->tracks[ti];
  if (t.group || t.bus) return;
  const double b = std::max(0.0, beatAt(p.x()));
  if (t.kind == "audio") {
    if (fS->importAudioAt) fS->importAudioAt(ti, fS->snapBeat(b, false));
    return;
  }
  if (t.kind == "inst" && fS->quickInstrument && !S->shown().get("tracks").at((size_t)ti).get("inst").isObj()) { fS->quickInstrument(ti, at); return; }
  const std::string id = S->addMidiClip(ti, S->sigs.barAt(b), 4 * S->sigs.at(b).barLen());
  if (id.empty()) return;
  fS->edited();
  fS->select({id}, false);
  fS->selectTrack(ti);
  fS->openPianoRoll(id);
}

// ---- a clip dropped where it has no track: a new one appears for it
int ArrTimeline::ghostRow(SkPoint p) const {
  const song::Song* S = fS->fSong.get();
  int ti, ci;
  if (!S || fOrig.empty() || !S->findClip(fClipId, ti, ci)) return -1;
  const bool midi = S->tracks[ti].clips[ci].midi;
  for (const Orig& o : fOrig) {  // a mixed block or one from several tracks keeps its shape instead
    int a, b;
    if (!S->findClip(o.id, a, b) || a != ti || S->tracks[a].clips[b].midi != midi) return -1;
  }
  const float yc = p.y() + fS->fV.y0;
  if (yc >= fS->masterTop()) return (int)S->tracks.size();
  const int row = fS->trackAtY(yc);
  if (row < 0) return -1;
  const std::string& kind = S->tracks[row].kind;
  const bool fits = midi ? kind == "inst" || (kind == "audio" && fS->onMidiOnAudio) : kind == "audio";
  return fits ? -1 : row + 1;
}
void ArrTimeline::drawGhost(SkCanvas* c, const Ctx& x) {
  int ti, ci;
  if (!fS->fSong->findClip(fClipId, ti, ci)) return;
  const song::Track& t = fS->fSong->tracks[ti];
  const song::Clip& k = t.clips[ci];
  const float y = (fGhost < (int)fS->fSong->tracks.size() ? fS->rowTop(fGhost) : fS->masterTop()) - fS->fV.y0, w = bounds().width();
  const float h = std::max(44.f, float(fS->fV.rowH));
  c->drawRect(SkRect::MakeXYWH(0, y, w, h), fillP(withAlpha(x.th.bg, 0.92f)));
  c->drawRect(SkRect::MakeXYWH(0, y, w, h), fillP(withAlpha(t.color, 0.08f)));
  SkPaint dash = lineP(t.color, 1.5f);
  const float on[] = {6, 5};
  dash.setPathEffect(SkDashPathEffect::Make(on, 0));
  c->drawRect(SkRect::MakeXYWH(1.5f, y + 1.5f, w - 3, h - 3), dash);
  c->drawRect(SkRect::MakeXYWH(0, y, 3, h), fillP(t.color));
  textAt(c, x, k.midi ? "New MIDI track: let go to create it" : "New audio track: let go to create it", 12, y + 16, 12, pageC(0xffe8f6ff), false, true);
  for (const Orig& o : fOrig) {
    int a, b;
    if (!fS->fSong->findClip(o.id, a, b)) continue;
    const song::Clip& q = fS->fSong->tracks[a].clips[b];
    const SkRect r = SkRect::MakeXYWH(xOf(q.start), y + 22, float(q.len * fS->fV.ppb), h - 26);
    c->drawRoundRect(r, 3, 3, fillP(withAlpha(t.color, 0.55f)));
    c->drawRoundRect(r.makeInset(0.5f, 0.5f), 3, 3, lineP(SK_ColorWHITE, 1));
    c->save();
    c->clipRect(r);
    textAt(c, x, q.name, r.left() + 6, r.top() + 13, 11, SK_ColorWHITE, false);
    c->restore();
  }
}
void ArrTimeline::dropGhost() {
  song::Song* S = fS->fSong.get();
  const int row = fGhost;
  fGhost = -1;
  std::vector<std::string> ids{fClipId};
  for (const Orig& o : fOrig) if (o.id != fClipId) ids.push_back(o.id);
  const std::string name = S->clipsToNewTrack(ids, row, true);
  landed();
  S->endGesture();
  if (fCopied && fLink && fCopySrc.size() == fCopyIds.size() && S->linkClips(fCopySrc, fCopyIds)) S->squashSince(fSteps0, "Linked copy");
  fS->edited(true);
  if (name.empty()) return;
  fS->selectTrack(std::min(row, (int)S->tracks.size() - 1));
  if (window()) window()->notify("New track \u201c" + name + "\u201d", 1);
}

// ---- track and lane height, dragged at the edges of a header: the row under the hand keeps its middle in place
void ArrangeScreen::setLaneHeight(float h) {
  h = std::clamp(h, 20.f, 180.f);
  if (h == fV.laneH) return;
  fV.laneH = h;
  updateRows();
  viewChanged();
}

int ArrHeaders::edgeAt(SkPoint p, int* track, int* lane) const {
  int l = -1;
  const float yc = p.y() + fS->fV.y0;
  const int ti = fS->fSong ? fS->trackAtY(yc, &l) : -1;
  if (ti < 0 || yc >= fS->masterTop()) return 0;
  const float top = l < 0 ? fS->fRowY[ti] : fS->laneTop(ti, l), h = l < 0 ? fS->rowHeight(ti) : fS->laneHeight(ti, l);
  if (l >= 0 && fS->autoLane(ti, l) && (yc < top || yc > top + h)) return 0;  // the Automation editor's part of it
  if (track) *track = ti;
  if (lane) *lane = l;
  constexpr float kGrab = 4;
  if (yc > top + h - kGrab) return 1;
  if (yc < top + kGrab && (l < 0 ? ti > 0 : true)) return -1;
  return 0;
}
bool ArrHeaders::sizeDown(SkPoint p) {
  fSizeSide = edgeAt(p, &fSizeTrack, &fSizeLane);
  if (!fSizeSide) return false;
  const bool lane = fSizeLane >= 0;
  if (!lane && fS->collapsed) {  // dragging a thin row opens the rows again, from the height they have now
    fS->collapsed = false;
    fS->fV.scale = fS->minTrackScale();
    fS->updateRows();
  }
  fSizeH0 = lane ? fS->laneHeight(fSizeTrack, fSizeLane) : fS->fV.rowH * fS->fV.scale;
  fSizeMid = (lane ? fS->laneTop(fSizeTrack, fSizeLane) + fS->laneHeight(fSizeTrack, fSizeLane) / 2 : fS->fRowY[fSizeTrack] + fS->rowHeight(fSizeTrack) / 2) - fS->fV.y0;
  return true;
}
void ArrHeaders::sizeDrag(SkPoint p) {
  const float h = fSizeH0 + 2 * fSizeSide * (p.y() - fP0.y());
  if (fSizeLane >= 0 && fS->autoLane(fSizeTrack, fSizeLane)) fS->setAutoTall(h);
  else if (fSizeLane >= 0) fS->setLaneHeight(h);
  else fS->setTrackScale(std::clamp(h, 24.f, 240.f) / fS->fV.rowH);
  fS->fV.y0 = (fSizeLane >= 0 ? fS->laneTop(fSizeTrack, fSizeLane) + fS->laneHeight(fSizeTrack, fSizeLane) / 2 : fS->fRowY[fSizeTrack] + fS->rowHeight(fSizeTrack) / 2) - fSizeMid;
  fS->viewChanged();
}

// ---- the handles on an audio clip
float ArrTimeline::gainY(const SkRect& r, double db) { return r.top() + 20 + float((6 - std::clamp(db, -24.0, 6.0)) / 30) * (r.height() - 25); }
double ArrTimeline::gainAt(const SkRect& r, float y) {
  const double db = std::clamp(6 - (y - r.top() - 20) / std::max(1.f, r.height() - 25) * 30.0, -24.0, 6.0);
  return std::fabs(db) < 0.3 ? 0 : std::round(db * 10) / 10;
}
bool ArrTimeline::handleAt(const song::Clip& c, const SkRect& r, SkPoint p, ArrHit::Zone* z) const {
  if (c.midi) return false;
  const float base = r.bottom(), h = r.bottom() - bodyTop(r);
  auto dot = [&](double beats, double curve, bool s, bool in) {
    const float w = float(beats * fS->fV.ppb);
    if (w <= 14 || h < 12) return false;
    const float x = in ? r.left() + w / 2 : r.right() - w / 2;
    return std::hypot(p.x() - x, p.y() - (base - float(clipfx::fadeShape(0.5, curve, s)) * h)) < 7;
  };
  if (dot(c.fi, c.fic, c.fis, true)) { *z = ArrHit::FadeInCurve; return true; }
  if (dot(c.fo, c.foc, c.fos, false)) { *z = ArrHit::FadeOutCurve; return true; }
  if (r.height() < 40 || r.width() < 40) return false;
  const float mx = r.centerX();
  if (std::fabs(p.y() - gainY(r, c.gain)) < 7 && (std::fabs(p.x() - mx) < 9 || (c.gain != 0 && p.x() > mx && p.x() < mx + 54))) { *z = ArrHit::Gain; return true; }
  return false;
}
void ArrTimeline::drawHandles(SkCanvas* c, const Ctx& x, const song::Clip& k, const SkRect& r, bool hover) const {
  const float base = r.bottom(), h = r.bottom() - bodyTop(r);
  auto fade = [&](double beats, double curve, bool s, bool in, ArrHit::Zone z) {
    const float w = float(beats * fS->fV.ppb);
    if (w < 1 || h < 4) return;
    SkPath line;
    const int n = std::clamp((int)(w / 3), 2, 48);
    for (int i = 0; i <= n; ++i) {
      const float u = (float)i / n, px = in ? r.left() + u * w : r.right() - u * w, py = base - float(clipfx::fadeShape(u, curve, s)) * h;
      if (i) line.lineTo(px, py); else line.moveTo(px, py);
    }
    SkPath shade = line;
    shade.lineTo(in ? r.left() : r.right(), base - h);
    shade.close();
    c->drawPath(shade, fillP(withAlpha(0xff000000, 0.35f)));
    SkPaint p = lineP(withAlpha(pageC(0xffffffff), 0.7f), 1);
    p.setAntiAlias(true);
    c->drawPath(line, p);
    if (hover && w > 14 && h >= 12) c->drawCircle(in ? r.left() + w / 2 : r.right() - w / 2, base - float(clipfx::fadeShape(0.5, curve, s)) * h, fHover.zone == z ? 4 : 3, fillP(fHover.zone == z ? x.th.ink : withAlpha(x.th.ink, 0.6f)));
  };
  fade(k.fi, k.fic, k.fis, true, ArrHit::FadeInCurve);
  fade(k.fo, k.foc, k.fos, false, ArrHit::FadeOutCurve);
  // the gain: a line across the clip once it is set, a handle in the middle while the pointer is on the clip
  if (r.height() < 40 || r.width() < 40 || (k.gain == 0 && !hover)) return;
  const float gy = gainY(r, k.gain), mx = r.centerX();
  const bool on = hover && fHover.zone == ArrHit::Gain;
  if (k.gain != 0) c->drawLine(r.left(), gy, r.right(), gy, lineP(withAlpha(0xffffd166, 0.8f), 1));
  if (hover) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(mx - 8, gy - 2, mx + 8, gy + 2), 2, 2), fillP(on ? pageC(0xffffd166) : withAlpha(pageC(0xffffffff), 0.7f)));
  if (k.gain != 0 || on) {
    char t[24];
    std::snprintf(t, sizeof t, "%+.1f dB", k.gain);
    textAt(c, x, k.gain == 0 ? "0 dB" : t, mx + 12, gy < r.top() + 32 ? gy + 11 : gy - 3, 10, 0xffffe3a3, true);
  }
}
// a double-click on a handle puts it back
bool ArrTimeline::resetHandle(const ArrHit& h) {
  song::Song* S = fS->fSong.get();
  const song::Clip c = S->tracks[h.track].clips[h.clip];
  bool ok = false;
  switch (h.zone) {
    case ArrHit::Blend: case ArrHit::BlendL: case ArrHit::BlendR: case ArrHit::BlendMid: case ArrHit::BlendCurve: return blendReset(h);
    case ArrHit::Gain: ok = S->setClipGain(c.id, 0); break;
    case ArrHit::FadeIn: ok = S->setFades(c.id, 0, c.fo, false); break;
    case ArrHit::FadeOut: ok = S->setFades(c.id, c.fi, 0, false); break;
    case ArrHit::FadeInCurve: ok = S->setFadeCurve(c.id, true, 0, false); break;
    case ArrHit::FadeOutCurve: ok = S->setFadeCurve(c.id, false, 0, false); break;
    default: return false;
  }
  if (ok) fS->edited();
  return true;
}

// ---- the Scissors: press and pull a line over the tracks; letting go cuts every clip it crosses
void ArrTimeline::cutLine(SkPoint p, bool free) {
  const SkRect old = cutRect();
  fCutBeat = std::max(0.0, fS->snapBeat(beatAt(p.x()), free));
  fCutY1 = p.y();
  invalidate(old.makeOutset(4, 4));
  invalidate(cutRect().makeOutset(4, 4));
}
SkRect ArrTimeline::cutRect() const {  // whole rows, from the first track touched to the last
  song::Song* S = fS->fSong.get();
  const float a = std::min(fP0.y(), fCutY1) + fS->fV.y0, b = std::max(fP0.y(), fCutY1) + fS->fV.y0;
  int t0 = fS->trackAtY(a), t1 = fS->trackAtY(b);
  if (t0 < 0 || !S) return SkRect::MakeEmpty();
  if (t1 < 0) t1 = (int)S->tracks.size() - 1;
  const float x = xOf(fCutBeat);
  return SkRect::MakeLTRB(x - 0.75f, fS->fRowY[t0] - fS->fV.y0, x + 0.75f, fS->fRowY[t1] + fS->rowHeight(t1) - fS->fV.y0);
}
void ArrTimeline::cutNow() {
  song::Song* S = fS->fSong.get();
  const SkRect r = cutRect();
  std::vector<std::string> ids;
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    if (S->tracks[i].hidden) continue;
    const float y = fS->fRowY[i] - fS->fV.y0 + 1;
    if (y < r.top() || y > r.bottom()) continue;
    for (const song::Clip& c : S->tracks[i].clips) if (fCutBeat > c.start + 1e-6 && fCutBeat < c.start + c.len - 1e-6) ids.push_back(c.id);
  }
  // a cut through a selected clip cuts the whole selection there
  for (const std::string& id : ids)
    if (fS->sel.count(id)) { for (const std::string& o : fS->sel) if (std::find(ids.begin(), ids.end(), o) == ids.end()) ids.push_back(o); break; }
  if (!ids.empty() && S->splitClips(ids, fCutBeat)) fS->edited();
}

bool ArrTimeline::cancelHand() {  // Esc while the scissors' line is out: nothing is cut
  if (fS->box()->cancel()) return true;
  if (quickCancel()) return true;
  if (fG == G::Lasso) { fG = G::None; fLasso.clear(); invalidate(); fS->box()->walk(); return true; }
  if (fG != G::Cut) return false;
  invalidate(cutRect().makeOutset(4, 4));
  fG = G::None;
  fS->snapHold(false);
  return true;
}

// ---- a track's channel in the Mixer (double right-click on its header)
void ArrangeScreen::showInMixer(int track) {
  if (!fMixer) return;
  if (track >= 0) selectTrack(track);
  if (fMixer->hidden()) toggleMixer();
  fMixer->focusStrip(track);
}

}  // namespace fn::ui
