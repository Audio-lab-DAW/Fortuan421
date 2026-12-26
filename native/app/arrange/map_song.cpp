// Fortuan Native: the song in the Map (Ilja's pick "Song first", 25 Dec 2026). From top to bottom: the row of switches with
// what comes next at its right, the names of the parts, the clips, the sound under them, the automation in its own strip.
// The whole song is one kept picture per song, size and selected track; the sound is a second one, so a level heard while the
// song plays does not draw the clips again. Its mouse is in map_box.cpp.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/loop_hand.h"
#include "arrange/polyline.h"
#include "core/ui/materials.h"
#include "include/core/SkPictureRecorder.h"
#include "mixer/blind.h"

namespace fn::ui {
namespace {
constexpr SkColor kGrey = 0xffb9bcc4;  // colour: the Map is a dark screen in every theme
constexpr float kNumberGround = 0.72f;  // the ground behind a minute's number, so that no line of the view box strikes it through
std::string clock(double sec) {
  char t[24];
  std::snprintf(t, sizeof t, "%d:%02d", (int)(sec / 60), (int)std::fmod(sec, 60));
  return t;
}
}  // namespace

float ArrOverview::xOf(double b) const {
  const double total = fS->fSong ? fS->fSong->allEnd + 4 : 64;
  return float(b / total * (bounds().width() - 2 * kFootPad) + kFootPad);
}
double ArrOverview::beatAt(float x) const {
  const double total = fS->fSong ? fS->fSong->allEnd + 4 : 64;
  return (x - kFootPad) / (bounds().width() - 2 * kFootPad) * total;
}

ArrOverview::Geo ArrOverview::geo() const {
  const song::Song* S = fS->fSong.get();
  const float H = bounds().height();
  Geo g;
  g.row = H >= 74 ? 17.f : 0.f;
  g.names = partsOn && S && !S->sections.empty() ? (H >= 62 ? 13.f : 3.f) : 0.f;
  g.clipsA = g.row + g.names + 2;
  bool any = false;
  if (autoOn && S)
    for (const auto& [id, pts] : S->pauto) if (pts.size() > 1 && !song::isLiveLane(id)) { any = true; break; }
  g.end = H - (any && H >= 50 ? std::round(std::clamp(H * 0.2f, 13.f, 44.f)) : 0.f);
  g.clipsB = g.soundB = g.end - 2;
  g.soundA = g.clipsA;
  if (clipsOn && soundOn && g.end - g.clipsA >= 18) {
    g.clipsB = std::round(g.clipsA + (g.end - g.clipsA) * 0.62f);
    g.soundA = g.clipsB + 2;
  } else if (clipsOn) {
    g.soundA = g.soundB;  // too low for both
  }
  return g;
}

float ArrOverview::rowStep() const {
  int rows = 0;
  if (fS->fSong) for (const song::Track& t : fS->fSong->tracks) if (!t.bus) ++rows;
  const Geo g = geo();
  return std::max(0.6f, (g.clipsB - g.clipsA) / (float)std::max(1, rows));
}

void ArrOverview::drawSong(SkCanvas* c, const Ctx& x, const Geo& g) const {
  const Theme& th = x.th;
  const song::Song* S = fS->fSong.get();
  const float W = bounds().width(), H = bounds().height();
  for (const song::Section& s : S->sections) {
    if (g.names <= 0) break;
    const float a = xOf(s.start), z = xOf(s.start + s.len), foot = g.row + g.names;
    c->drawRect(SkRect::MakeLTRB(a + 0.5f, foot - 2, std::max(a + 1.5f, z - 0.5f), foot), fillP(mono ? withAlpha(kGrey, 0.8f) : s.color));
    if (g.names > 8 && textW(x, s.name, 10) < z - a - 3) textAt(c, x, s.name, a + 1, foot - 4, 10, th.lab);
  }
  const int sel = fPicSel < (int)S->tracks.size() ? fPicSel : -1;
  if (clipsOn) {
    const float rh = rowStep();
    float y = g.clipsA;
    for (size_t i = 0; i < S->tracks.size(); ++i) {
      const song::Track& t = S->tracks[i];
      if (t.bus) continue;
      const bool own = sel < 0 || (int)i == sel;
      const SkColor col = t.mute && !mixHidden() ? th.dis : mono ? (own && sel >= 0 ? th.ink : kGrey) : t.color;
      const SkPaint p = fillP(withAlpha(col, own ? 1.f : 0.6f));
      for (const song::Clip& k : t.clips) {
        const float a = xOf(k.start), z = std::max(a + 1, xOf(k.start + k.len) - 0.6f);
        c->drawRect(SkRect::MakeLTRB(a, y + rh * 0.12f, z, y + std::max(0.8f, rh * 0.86f)), p);
      }
      y += rh;
    }
  }
  if (g.end >= H) return;
  // the automation strip: every lane as a thin line in its track's colour
  c->drawRect(SkRect::MakeLTRB(0, g.end, W, g.end + 1), fillP(mapLine(th)));
  std::vector<SkPoint> line;
  for (const auto& [id, pts] : S->pauto) {
    if (pts.size() < 2 || song::isLiveLane(id)) continue;
    SkColor col = pageC(0xffb583ff);
    bool own = sel < 0;
    if (id.rfind("t:", 0) == 0)
      if (const int ti = S->trackIndex(id.substr(2, id.find(':', 2) - 2)); ti >= 0) { col = S->tracks[(size_t)ti].color; own = own || ti == sel; }
    line.clear();
    for (const auto& q : pts) line.push_back({xOf(q.b), H - 3 - (float)std::clamp((double)q.v, 0.0, 1.0) * (H - g.end - 7)});
    polyline(c, line, 1.1f, withAlpha(mono ? kGrey : col, own ? 0.95f : 0.55f));
  }
}

// The song's loudness as half a double wave: the peaks faint, the average solid over them, coloured by how loud it is. What was
// not heard yet is worked out from the clips.
void ArrOverview::drawSound(SkCanvas* c, const Geo& g) const {
  const song::Song& S = *fS->fSong;
  MasterMap& M = fS->master;
  M.update(S);
  const float h = g.soundB - g.soundA, W = bounds().width();
  if (h < 4 || !M.cells()) return;
  const float gain = (float)masterGainOf(S);
  const int n = M.cells();
  // What is only worked out from the clips has no true loudness: its loudest place stands at two thirds, and paler
  float est = 0;
  for (int i = 0; i < n; ++i) if (M.state(i) == MasterMap::Estimated) est = std::max(est, M.cell(i).ms);
  const float lift = est > 0 ? 0.52f / (std::sqrt(est) * std::max(0.001f, gain)) : 1;
  SkPaint p;
  for (float px = kFootPad; px < W - kFootPad; px += 1) {
    const int a = (int)std::floor(beatAt(px) * MasterMap::kPerBeat), z = std::max(a + 1, (int)std::floor(beatAt(px + 1) * MasterMap::kPerBeat));
    if (a >= n) break;
    float pk = 0, ms = 0;
    int k = 0;
    const bool guess = M.state(std::clamp(a, 0, n - 1)) == MasterMap::Estimated;
    const float by = guess ? gain * lift : gain;
    for (int i = std::max(0, a); i < std::min(n, z); ++i, ++k) {
      const MasterMap::Cell& q = M.cell(i);
      pk = std::max({pk, q.mx, -q.mn});
      ms += q.ms;
    }
    if (!k) continue;
    const float peak = std::min(1.f, pk * by), body = std::min(peak > 0 ? 1.f : 0.f, std::sqrt(ms / (float)k) * by);
    if (peak < 0.004f) continue;
    p.setColor(withAlpha(kGrey, 0.24f));
    c->drawRect(SkRect::MakeLTRB(px, g.soundB - peak * h, px + 1, g.soundB), p);
    p.setColor(withAlpha(mono ? kGrey : HistoryView::heatColor(std::pow(std::min(1.f, body * 1.5f), 0.7f)), guess ? 0.5f : 1.f));
    c->drawRect(SkRect::MakeLTRB(px, g.soundB - std::min(1.f, body * 1.25f) * h, px + 1, g.soundB), p);
  }
}

void ArrOverview::heard(int a, int b) {
  if (b < a || !soundOn || hidden() || !window()) return;
  const double t = now();
  if (t - fHeardAt < 1 && t >= fHeardAt) return;  // once a second
  fHeardAt = t;
  fSoundPic.reset();
  const Geo g = geo();
  invalidate(SkRect::MakeLTRB(0, g.soundA, bounds().width(), g.end));
}

void ArrOverview::paint(SkCanvas* c, const Ctx& x) {
  useOverlay();
  const Theme& th = x.th;
  const SkRect b = bounds();
  c->clipRect(b);
  const song::Song* S = fS->fSong.get();
  if (!S) return;
  const Geo g = geo();
  const int sel = selOn && fS->trackShown(fS->selTrack) ? fS->selTrack : -1;
  if (fPicW != b.width() || fPicH != b.height()) drop();
  if (fPicSel != sel) fPic.reset();
  fPicW = b.width();
  fPicH = b.height();
  fPicSel = sel;
  if (fNextBar < 0) { fNextBar = S->sigs.pos(std::max(0.0, fS->fBeat)).bar; fNext = nextText(fS->fBeat); }
  if (!fPic) {
    SkPictureRecorder rec;
    drawSong(rec.beginRecording(b), x, g);
    fPic = rec.finishRecordingAsPicture();
  }
  if (soundOn && !fSoundPic) {
    SkPictureRecorder rec;
    drawSound(rec.beginRecording(b), g);
    fSoundPic = rec.finishRecordingAsPicture();
  }
  c->drawPicture(fPic);
  if (soundOn && fSoundPic) c->drawPicture(fSoundPic);
  drawMinutes(c, x, g, false);
  if (loopOn) {
    bool on = false;
    double la = 0, lb = 0;
    if (fS->loopNow(on, la, lb) && on && lb > la) {
      const float y = g.names > 0 ? g.row + g.names - 3 : g.clipsA - 3;
      c->drawRect(SkRect::MakeLTRB(xOf(la), y, std::max(xOf(la) + 2, xOf(lb)), y + 3), fillP(mono ? th.ink : loopCol()));
    }
  }
  drawBox(c, x);  // the visible part
  drawMinutes(c, x, g, true);
  if (loudOn)
    if (const auto it = fS->fOvers.find("@master"); it != fS->fOvers.end())
      for (double q : it->second) c->drawRect(SkRect::MakeXYWH(std::round(xOf(q)) - 1, g.end - 4, 4, 4), fillP(th.rec));
  if (recentOn)
    for (size_t i = 0; i < fRecent.size(); ++i) {
      const float px = xOf(fRecent[i]), y = g.clipsA - 1;
      const SkPoint t[3] = {{px - 4, y}, {px + 4, y}, {px, y + 6}};
      c->drawPath(SkPath::Polygon({t, 3}, true), fillP(withAlpha(th.ink, 0.45f + 0.25f * (float)(i + 3 - fRecent.size()))));
    }
  if (nextOn && g.row > 0 && !fNext.empty()) {
    const float w = textW(x, fNext, 10.5f);
    if (b.width() - w - 14 > rowRight + 8) {
      const float px = std::round(b.width() - w - 6);
      SkColor col = th.lab;
      for (const song::Section& s : S->sections) if (!s.side && fNext.rfind(s.name + " in ", 0) == 0 && s.start > fS->fBeat) { col = s.color; break; }
      if (!mono) c->drawRect(SkRect::MakeXYWH(px - 7, 4, 3, 10), fillP(col));
      textAt(c, x, fNext, px, 12.5f, 10.5f, th.ink);
    }
  }
}

void ArrOverview::drawMinutes(SkCanvas* c, const Ctx& x, const Geo& g, bool numbers) const {
  const float W = bounds().width();
  const song::Song* S = fS->fSong.get();
  if (!minutesOn || (numbers && bounds().height() < 62)) return;
  // as many as stand well apart: every 10 seconds in a short loop, every few minutes in a long set
  const double perSec = (W - 2 * kFootPad) / std::max(1.0, S->tempo.secOf(S->allEnd + 4));
  double step = 0;
  for (double s : {10.0, 30.0, 60.0, 120.0, 300.0, 600.0, 1200.0, 3600.0}) if (s * perSec >= 48) { step = s; break; }
  for (double t = step; step > 0 && t < 86400; t += step) {
    const float px = std::round(xOf(S->tempo.beatOf(t)));
    if (px > W - kFootPad) break;
    if (!numbers) { c->drawRect(SkRect::MakeLTRB(px, g.clipsA, px + 1, g.end), fillP(withAlpha(x.th.ink, 0.12f))); continue; }
    const std::string s = clock(t);
    const float tw = textW(x, s, 9, true);
    if (px + 4 + tw >= W) continue;
    c->drawRect(SkRect::MakeLTRB(px + 1, g.end - 12, px + 5 + tw, g.end - 2), fillP(withAlpha(mapGround(x.th), kNumberGround)));
    textAt(c, x, s, px + 3, g.end - 3, 9, x.th.ink, true);
  }
}

std::string ArrOverview::nextText(double beat) const {
  const song::Song* S = fS->fSong.get();
  if (!S || S->sections.empty()) return {};
  const song::Section *q = nullptr;
  double end = 0;
  for (const song::Section& s : S->sections) {
    if (s.side) continue;
    end = std::max(end, s.start + s.len);
    if (s.start > beat + 1e-6 && (!q || s.start < q->start)) q = &s;
  }
  const double at = q ? q->start : end;
  if (at <= beat) return {};
  const int bars = std::max(1, S->sigs.pos(at - 1e-6).bar - S->sigs.pos(std::max(0.0, beat)).bar + 1);
  return (q ? q->name + " in " : std::string("Ends in ")) + std::to_string(bars) + (bars == 1 ? " bar" : " bars");
}

void ArrOverview::editedAt(double beat) {
  if (!fRecent.empty() && std::fabs(fRecent.back() - beat) < 16) { fRecent.back() = beat; return; }  // still the same place
  std::erase_if(fRecent, [beat](double b) { return std::fabs(b - beat) < 16; });
  fRecent.push_back(beat);
  if (fRecent.size() > 3) fRecent.erase(fRecent.begin());
}

int ArrOverview::partAt(SkPoint p) const {
  const Geo g = geo();
  if (!partsOn || g.names < 8 || p.y() < g.row || p.y() >= g.row + g.names || !fS->fSong) return -1;
  const double b = beatAt(p.x());
  const auto& v = fS->fSong->sections;
  for (size_t i = 0; i < v.size(); ++i) if (b >= v[i].start && b < v[i].start + v[i].len) return (int)i;
  return -1;
}

int ArrOverview::recentAt(SkPoint p) const {
  const float y = geo().clipsA;
  if (!recentOn || p.y() < y - 2 || p.y() > y + 6) return -1;
  for (size_t i = fRecent.size(); i-- > 0;) if (std::fabs(p.x() - xOf(fRecent[i])) <= 5) return (int)i;
  return -1;
}

std::string ArrOverview::hintAt(SkPoint p) const {
  if (!fS->fSong) return {};
  if (const int i = partAt(p); i >= 0) return fS->fSong->sections[(size_t)i].name + " \u00b7 Click: show this part \u00b7 Double-click: play from it";
  if (recentAt(p) >= 0) return "You worked here \u00b7 Click: go back there";
  if (p.y() < geo().row) return "Drag: move this picture";
  const double b = std::clamp(beatAt(p.x()), 0.0, fS->fSong->allEnd);
  std::string s;
  for (const song::Section& q : fS->fSong->sections) if (b >= q.start && b < q.start + q.len) s = q.name + ", ";
  s += "bar " + std::to_string(fS->fSong->sigs.pos(b).bar + 1) + ", " + clock(fS->fSong->tempo.secOf(b));
  bool line = false, play = false;
  const uint32_t mods = window() ? window()->mods() : 0;
  splitTakes(p, mods, &line);
  const Grab g = pick(p, mods, &play);
  const bool alt = mods & kAlt;  // the part says what Alt takes there, and lights up while it is held
  if (line) s += alt ? " \u00b7 Alt: the box's side" : " \u00b7 Alt: the line between the pictures";
  else if (play) s += (g == Grab::Play) == alt ? " \u00b7 Alt: the playhead" : " \u00b7 Alt: the box's side";
  if (g == Grab::Play) return "Playhead, " + s + " \u00b7 Drag: move it \u00b7 Double-click: play from it";
  return s + (g == Grab::Out ? " \u00b7 Click: go there" : g == Grab::Move ? " \u00b7 Drag: move the view" : " \u00b7 Drag: zoom") + " \u00b7 Double-click: the whole song, and back";
}

void ArrOverview::playheadTo(double beat) {
  if (fS->mapPanel()) fS->mapPanel()->playheadMoved();
  if (fPlay.moved(this, xOf(beat), 0, bounds().width())) {
    overlayMoved();
    if (hovered() && fGrab == Grab::None && !fPhDrag) {  // it comes to a pointer that rests, or leaves it
      const Grab was = fHoverG;
      hoverAt(toLocal(window()->pointerPos()), window()->mods());
      if (fHoverG != was) window()->pointerShape();
    }
  }
  if (!nextOn || !fS->fSong || hidden()) return;
  const int bar = fS->fSong->sigs.pos(std::max(0.0, beat)).bar;  // the words change once a bar
  if (bar == fNextBar) return;
  fNextBar = bar;
  std::string t = nextText(beat);
  if (t == fNext) return;
  fNext = std::move(t);
  invalidate(SkRect::MakeLTRB(rowRight, 0, bounds().width(), geo().row));
}

}  // namespace fn::ui
