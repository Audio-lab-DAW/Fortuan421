// Fortuan Native: the playhead in the arrangement (Ilja's pick of 23 Dec 2026, 22:11Z): the ruler's marker and what it
// shows, the line over the tracks, the pointer on it, its menu. The shapes are in arrange/playhead.cpp; here is what the
// song and the mouse say. Everything is drawn in overlays: a playhead that moves paints nothing under it again, and its
// small motions (the eased look after Play and Stop, the quick actions sliding out, a jump's streak, the count-in) get
// frames from ArrRuler::tick only while one of them runs.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/lane_hand.h"
#include "arrange/sections.h"

namespace fn::ui {
namespace {

float easeIn(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }

}  // namespace

// ============================================================================================ what the song says

double ArrangeScreen::phRecFrom() const {
  double from = -1;
  return takeRunning && takeRunning(from) ? from : -1;
}

ph::Now ArrangeScreen::phNow() const {
  ph::Now n;
  n.play = phFx.play;
  n.grab = phFx.grab;
  n.held = fPhHeld;
  n.rec = phLook.recLook && phRecFrom() >= 0;
  n.loop = fSong && fSong->loopOn && fSong->loopB > fSong->loopA && fBeat >= fSong->loopA - 1e-9 && fBeat < fSong->loopB;
  return n;
}

bool ArrangeScreen::phOnBar(double beat) const {
  if (!fSong) return false;
  const song::SigMap::Pos p = fSong->sigs.pos(std::max(0.0, beat));
  return p.in < 1e-6 || p.len - p.in < 1e-6;
}

std::string ArrangeScreen::phFlagText(double beat) const {
  if (!fSong) return {};
  const song::Song& S = *fSong;
  beat = std::max(0.0, beat);
  const song::SigMap::Pos p = S.sigs.pos(beat);
  const double one = p.sig ? 4.0 / p.sig->d : 1;  // one beat of this bar, in quarter notes
  const std::string bar = ph::barText(p.bar + 1, int(p.in / one + 1e-6) + 1);
  const std::string& k = phLook.info;
  if (k == "time") return ph::timeText(S.tempo.secOf(beat));
  if (k == "both") return bar + "  " + ph::timeText(S.tempo.secOf(beat), false);
  if (k == "part") {  // the part of the song it is in; between parts the bar
    const int i = S.sectionAt(beat);
    if (i >= 0 && !S.sections[(size_t)i].name.empty()) return utf8::cut(S.sections[(size_t)i].name, 16);
    return bar;
  }
  if (k == "tempo") {
    const double bpm = S.tempo.bpmAt(beat);
    char t[32];
    std::snprintf(t, sizeof t, std::fabs(bpm - std::round(bpm)) < 0.05 ? "%.0f bpm" : "%.1f bpm", bpm);
    return t;
  }
  if (k == "left") {  // bars and beats to the loop's end or to the next part of the song
    double to = -1;
    if (S.loopOn && S.loopB > S.loopA && beat >= S.loopA && beat < S.loopB) to = S.loopB;
    else
      for (const song::Section& s : S.sections) {
        for (double e : {s.start, s.start + s.len})
          if (e > beat + 1e-6 && (to < 0 || e < to)) to = e;
      }
    if (to < 0) return bar;
    const double r = to - beat, len = std::max(one, p.len);
    char t[32];
    std::snprintf(t, sizeof t, "-%d.%d", int(r / len), int(std::fmod(r, len) / one + 1e-6));
    return t;
  }
  return bar;
}

std::string ArrangeScreen::phReadText(double beat) const {
  if (!fSong) return {};
  beat = std::max(0.0, beat);
  const song::SigMap::Pos p = fSong->sigs.pos(beat);
  const double one = p.sig ? 4.0 / p.sig->d : 1;
  const std::string bar = ph::barText(p.bar + 1, int(p.in / one + 1e-6) + 1), time = ph::timeText(fSong->tempo.secOf(beat));
  // never the same number twice (Ilja, 22 Dec 2026): what the flag says already is left out
  const bool flag = phLook.head == "flag";
  if (flag && phLook.info == "both") return {};
  if (flag && phLook.info == "bar") return time;
  if (flag && phLook.info == "time") return bar;
  return bar + "   " + time;
}

void ArrangeScreen::phAction(int i) {
  if (!fSong) return;
  song::Song* S = fSong.get();
  const double b = fBeat;
  auto loopTo = [&](double a, double z) {
    setLoopNow(true, a, z);
    loopDone();
  };
  const double bar = std::max(1.0, S->sigs.pos(std::max(0.0, b)).len);
  const LoopSpan L = loopSpan(this, 0, 1);
  switch (i) {
    case 0: {  // split here: what is selected, else the clips of the current track
      std::vector<std::string> ids = selected();
      if (ids.empty() && selTrack >= 0 && selTrack < (int)S->tracks.size())
        for (const song::Clip& c : S->tracks[(size_t)selTrack].clips) ids.push_back(c.id);
      if (S->splitClips(ids, b)) edited();
      else hNotify("Nothing to split here. Select the clips or their track first.", 0);
      break;
    }
    case 1: addSectionAt(b); break;
    case 2: loopTo(b, L.b > b + 1e-6 ? L.b : b + 4 * bar); break;  // the end stays where it is when it lies ahead
    case 3: if (b > 1e-6) loopTo(L.has && L.a < b - 1e-6 ? L.a : std::max(0.0, b - 4 * bar), b); break;
    default: break;
  }
}

void ArrangeScreen::playheadMenu(SkPoint at) {
  if (!window() || !fSong) return;
  std::vector<MenuItem> items;
  for (int i = 0; i < ph::kActs; ++i) {  // the quick actions, by name
    MenuItem m;
    m.label = ph::actionName(i);
    m.icon = [i](SkCanvas* c, SkPoint mid, SkColor ink) { ph::actionIcon(c, i, mid, ink); };
    m.run = [this, i] { phAction(i); };
    if (i == 3) m.disabled = fBeat <= 1e-6;
    items.push_back(std::move(m));
  }
  { MenuItem m; m.label = "New marker here"; m.run = [this] { addMarkerAt(fBeat); }; items.push_back(std::move(m)); }
  items.push_back({"-"});
  { MenuItem m; m.label = "Go to the song's start"; m.run = [this] { home(); }; items.push_back(std::move(m)); }
  { MenuItem m; m.label = "Show the playhead"; m.tip = "Moves the view to where the playhead is"; m.run = [this] { jumpToPlayhead(); }; items.push_back(std::move(m)); }
  items.push_back({"-"});
  { MenuItem m; m.label = "The view follows"; m.kids = followItems(); items.push_back(std::move(m)); }
  if (onPlayheadSet) {
    MenuItem mk;
    mk.label = "Marker";
    static const std::pair<const char*, const char*> kHeads[] = {{"shield", "Clear shield"}, {"outline", "Outline"}, {"tint", "Tinted"}, {"slim", "Slim"}, {"flag", "Flag"}, {"none", "None"}};
    for (auto& [id, name] : kHeads) {
      MenuItem k;
      k.label = name;
      k.check = true;
      k.checked = phLook.head == id;
      k.run = [this, v = std::string(id)] { onPlayheadSet("arrange.phHead", v); };
      mk.kids.push_back(std::move(k));
    }
    items.push_back(std::move(mk));
    if (phLook.head == "flag") {
      MenuItem fl;
      fl.label = "The flag says";
      static const std::pair<const char*, const char*> kInfo[] = {{"bar", "Bar and beat"}, {"time", "Time"}, {"both", "Bar and time"}, {"part", "Part of the song"}, {"tempo", "Tempo"}, {"left", "Bars to go"}};
      for (auto& [id, name] : kInfo) {
        MenuItem k;
        k.label = name;
        k.check = true;
        k.checked = phLook.info == id;
        k.run = [this, v = std::string(id)] { onPlayheadSet("arrange.phFlag", v); };
        fl.kids.push_back(std::move(k));
      }
      items.push_back(std::move(fl));
    }
    MenuItem col;  // its colours, as a row to click
    col.label = "Colour";
    static const std::pair<const char*, SkColor> kCols[] = {{"white", 0xffe8eaef}, {"green", 0xff3ecf8e}, {"blue", 0xff4c8dff}, {"yellow", 0xfff5c84c},
                                                             {"orange", 0xffff9f43}, {"red", 0xffff5a5a}, {"pink", 0xffff7ab8}, {"violet", 0xffa78bfa}};
    for (auto& [id, c] : kCols) col.swatches.push_back(c);
    col.swatch = phLook.color;
    col.pick = [this](SkColor c) {
      for (auto& [id, k] : kCols) if (k == c) onPlayheadSet("arrange.phColor", id);
    };
    items.push_back(std::move(col));
  }
  if (onPlayheadLook) { MenuItem look; look.label = "Playhead settings…"; look.run = [this] { onPlayheadLook(); }; items.push_back(std::move(look)); }
  openMenu(*window(), items, at);
}

// ============================================================================================ every view: the line

// the playhead's line in the views that only show a line (the note editor, the whole-song overview): the chosen look,
// red while recording
void drawPlayheadLine(SkCanvas* c, const View* v, const ArrangeScreen* A, const Theme& th, float px, float top, float bottom) {
  const ph::Now n = A->phNow();
  ph::line(c, v, A->phLook, withAlpha(ph::lineColor(th, A->phLook, n), ph::lineAlpha(A->phLook, n)), px, top, bottom);
  ph::keepSeen(c, const_cast<View*>(v), A->phLook, ph::lineColor(th, A->phLook, n), ph::seenShare(A->phLook, n), px, top, bottom);
}

// ============================================================================================ the tracks

const std::vector<ArrTimeline::PhRow>& ArrTimeline::phRows() const {
  const double b = fS->fBeat;
  if (fPhEpoch == fS->phEpoch && b >= fPhLo && b < fPhHi) return fPhRows;
  fPhEpoch = fS->phEpoch;
  fPhRows.clear();
  double lo = -1e18, hi = 1e18;
  const song::Song& S = *fS->fSong;
  const float H = area().height();
  for (size_t i = 0; i < S.tracks.size() && i + 1 < fS->fRowY.size(); ++i) {
    const song::Track& t = S.tracks[i];
    if (!fS->rowShown((int)i)) continue;
    const float y = fS->fRowY[i] - fS->fV.y0 + fS->shiftOf((int)i), rh = fS->rowHeight((int)i);
    if (y > H || y + rh < 0) continue;
    bool on = false;
    for (const song::Clip& k : t.clips) {
      const double e = k.start + k.len;
      if (b >= k.start && b < e) { on = true; lo = std::max(lo, k.start); hi = std::min(hi, e); }
      else if (k.start > b) hi = std::min(hi, k.start);
      else lo = std::max(lo, e);
    }
    fPhRows.push_back({(int)i, y + 1.5f, y + rh - 1.5f, on});
  }
  fPhLo = lo;
  fPhHi = hi;
  return fPhRows;
}

SkRect ArrTimeline::overlayArea() const {
  const SkRect a = area();
  if (!fS->fSong || fS->fSong->liveOn || fS->livePlay().anyHeld()) return a;
  const ph::Look& L = fS->phLook;
  const song::Song& S = *fS->fSong;
  // the veil over what has played, the loop's ghost, a jump's streak and the line under the pointer lie away from the playhead
  if (fS->phFx.wide() || fS->fRuler->loopGlow().ends() || fS->dropBeat >= 0 || fS->sectionRow->lit() >= 0 || (L.wash && fS->phFx.play > 0.01f) || (L.loopLook && S.loopOn && fS->phFx.play > 0.5f && fS->fBeat >= S.loopA && fS->fBeat < S.loopB && S.loopB - fS->fBeat < 2)) return a;
  const float px = xOf(fS->fBeat), w = 10 + L.width;
  SkRect r = SkRect::MakeLTRB(px - w, a.top(), px + (fS->timeline()->hand().gripShown() ? 90 : w), a.bottom());  // (the trim's grip and its number stand beside it)
  return r.intersect(a) ? r : SkRect::MakeEmpty();
}

void ArrTimeline::paintOverlay(SkCanvas* c, const Ctx& x) {
  if (!fS->fSong) return;
  song::Song* S = fS->fSong.get();
  const bool live = S->liveOn;
  if (live) paintLivePlaying(c, x);
  const ph::Look& L = fS->phLook;
  const ArrangeScreen::PhFx& F = fS->phFx;
  const ph::Now n = fS->phNow();
  const SkRect ar = area();
  const float h = ar.height(), px = LinePos::snap(this, xOf(fS->fBeat));
  const SkColor base = ph::baseColor(x.th, L);
  if (!live) {
    for (int end : {1, 2})  // the section under the pointer or in the hand
      if (const SkRect r = sectionLine(end); !r.isEmpty()) c->drawRect(r, fillP(withAlpha(S->sections[(size_t)fS->sectionRow->lit()].color, 0.75f)));
    if (const SkRect r = dropLine(this, fS, 0, h); !r.isEmpty()) c->drawRect(r, fillP(dropInk(x.th)));
    if (fS->fRuler->loopGlow().ends()) drawLoopReach(c, this, loopSpan(fS, fS->fV.x0, fS->fV.ppb), fS->fRuler->loopGlow(), 0, h);  // the end in the hand, through all tracks
    if (L.wash && n.play > 0.01f) {  // what has played since Play: from where it began, or from the loop's start after a jump back.
      // One plain rectangle in the overlay: nothing under it is painted again (on a graphics card it costs nothing to speak of)
      const double from = fS->fCursor <= fS->fBeat ? fS->fCursor : (S->loopOn && S->loopB > S->loopA && fS->fBeat >= S->loopA ? S->loopA : 0);
      ph::wash(c, x.th, std::max(ar.left(), xOf(from)), std::min(ar.right(), px), 0, h, n.play);
    }
    if (L.streak && F.jumpT >= 0) ph::streakLine(c, this, base, LinePos::snap(this, xOf(F.jumpFrom)), 0, h, 1 - float((x.now - F.jumpT) / ArrangeScreen::kPhStreak));
    if (L.skim && F.skim >= 0) ph::skimLine(c, this, x.th, LinePos::snap(this, xOf(F.skim)), 0, h, false, fS->phOnBar(F.skim));
    if (L.loopLook && n.loop && n.play > 0.5f && S->loopB - fS->fBeat < 2)
      ph::ghostLine(c, this, LinePos::snap(this, xOf(S->loopA)), 0, h, easeIn(1 - float((S->loopB - fS->fBeat) / 2)));
  }
  paintHeld(c, x);
  if (px < ar.left() - 4 || px > ar.right() + 4) return;
  const float a = ph::lineAlpha(L, n);
  const bool counting = L.countIn && F.cinT >= 0;
  ph::line(c, this, L, withAlpha(ph::lineColor(x.th, L, n), a), px, 0, h, counting);  // the chosen look (default a hairline)
  if (!counting && L.contrast) {  // where it would sink into what it crosses it turns darker or lighter, piece by piece
    const float sh = ph::seenShare(L, n);
    const SkColor own = ph::lineColor(x.th, L, n);
    float y = 0;
    if (!live && L.clipColor && !n.rec)
      for (const PhRow& r : phRows()) {
        const float a0 = std::max(y, r.top), a1 = std::min(h, r.bottom);
        if (!r.clip || a1 <= a0) continue;
        const SkColor col = x.th.clipCol(S->tracks[(size_t)r.track].color);
        ph::keepSeen(c, this, L, own, sh, px, y, a0);
        ph::clipPiece(c, this, L, col, a, px, a0, a1);
        ph::keepSeen(c, this, L, ph::clipTint(col), sh, px, a0, a1);
        y = a1;
      }
    ph::keepSeen(c, this, L, own, sh, px, y, h);
  }
  if (!live && !counting && (L.clipColor || L.levels)) {
    const auto& meters = fS->fMeters;
    for (const PhRow& r : phRows()) {
      const SkColor col = x.th.clipCol(S->tracks[(size_t)r.track].color);
      if (L.clipColor && !L.contrast && r.clip && !n.rec) ph::clipPiece(c, this, L, col, a, px, std::max(0.f, r.top), std::min(h, r.bottom));
      if (L.levels && n.play > 0.01f && (size_t)r.track < meters.size()) {
        const song::Meter& m = meters[(size_t)r.track];
        ph::levelTick(c, col, px, (r.top + r.bottom) / 2, std::sqrt(std::max(0.f, std::max(m.l, m.r))) * n.play);
      }
    }
  }
  // the live value line: each parameter lane's value where the playhead is
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    for (size_t l = 0; l < fS->lanesShown((int)i); ++l) {
      const float ly = fS->laneTop((int)i, (int)l) - fS->fV.y0 + fS->shiftOf((int)i);
      if (ly > ar.height() || ly + fS->laneHeight((int)i, (int)l) < 0) continue;
      auto it = fS->liveValues.find(S->tracks[i].id + "|" + S->tracks[i].lanes[l].key);
      if (it == fS->liveValues.end()) continue;
      const float cy = LaneHand::yOf(it->second, ly, fS->laneHeight((int)i, (int)l), S->tracks[i].lanes[l].param);
      if (fS->laneSlide && cy + 3 > fS->rowEndShown((int)i) - fS->fV.y0) continue;  // not uncovered yet
      c->drawCircle(px, cy, 3, fillP(x.th.ink));
      hand().drawGrip(c, x, (int)i, (int)l, px, cy, ly, fS->laneHeight((int)i, (int)l));
    }
  }
}

// ============================================================================================ the ruler

SkRect ArrRuler::actionsRect() const {
  return ph::actionsRect(kRows, LinePos::snap(this, float((fS->fBeat - fS->fV.x0) * fS->fV.ppb)), bounds().width());
}

bool ArrRuler::offscreen(bool* left, std::string* text) const {
  const song::Song* S = fS->fSong.get();
  if (!S || S->liveOn) return false;
  const ArrView& v = fS->fV;
  const float px = float((fS->fBeat - v.x0) * v.ppb), w = bounds().width();
  if (px >= -1 && px <= w + 1) return false;
  const bool l = px < 0;
  if (left) *left = l;
  if (text) {
    const double edge = l ? v.x0 : v.x0 + w / v.ppb, bar = std::max(1.0, S->sigs.pos(std::max(0.0, fS->fBeat)).len);
    const int bars = std::max(1, (int)std::lround(std::fabs(fS->fBeat - edge) / bar));
    *text = std::to_string(bars) + (bars == 1 ? " bar" : " bars");
  }
  return true;
}

void ArrRuler::paintOverlay(SkCanvas* c, const Ctx& x) {
  const song::Song* S = fS->fSong.get();
  if (!S) return;
  const ph::Look& L = fS->phLook;
  const ArrangeScreen::PhFx& F = fS->phFx;
  const ph::Rows R = kRows;
  const float W = bounds().width();
  ph::Now n = fS->phNow();
  const SkColor base = ph::baseColor(x.th, L), col = ph::lineColor(x.th, L, n), hc = ph::headColor(x.th, L, n);
  auto X = [&](double b) { return LinePos::snap(this, float((b - fS->fV.x0) * fS->fV.ppb)); };
  const float px = X(fS->fBeat);
  const bool seen = px >= area().left() - 8 && px <= area().right() + 8, live = S->liveOn;
  fOffR.setEmpty();
  if (!live) {
    drawLoopFill(c, x.th, this, roundSpan(fS, fS->fV.x0, fS->fV.ppb), fS->fBeat, 0, R.a - 1);  // how far the pass has come
    if (n.rec) ph::recStrip(c, R, std::max(0.f, X(fS->phRecFrom())), std::min(W, px));  // what is recorded so far
    if (L.streak && F.jumpT >= 0) ph::streak(c, base, R, X(F.jumpFrom), X(F.jumpTo), 1 - float((x.now - F.jumpT) / ArrangeScreen::kPhStreak));
    // where Play starts from, when the playhead is somewhere else
    if (L.startMark && !fS->fPhHeld && std::fabs((fS->fCursor - fS->fBeat) * fS->fV.ppb) > 3) ph::startMark(c, this, base, x.th.flat ? x.th.lkRuler : x.th.lk ? shade(x.th.lkRuler, -0.06f) : pageC(kBarLow), R, X(fS->fCursor));
    if (L.skim && F.skim >= 0) {
      const bool bar = fS->phOnBar(F.skim);
      const song::SigMap::Pos p = S->sigs.pos(F.skim);
      const double one = p.sig ? 4.0 / p.sig->d : 1;
      ph::skimLine(c, this, x.th, X(F.skim), R.a, R.h, true, bar);
      ph::skimText(c, x, R, X(F.skim), W, ph::barText(p.bar + 1, int(p.in / one + 1e-6) + 1), bar);
    }
    if (L.loopLook && n.loop && n.play > 0.5f && S->loopB - fS->fBeat < 2) {  // the marker shows up at the loop's start before the jump back
      const float ga = easeIn(1 - float((S->loopB - fS->fBeat) / 2)), gx = X(S->loopA);
      ph::ghostLine(c, this, gx, ph::lineTop(L, R), R.h, ga);
      ph::Now g;
      g.loop = true;
      g.alpha = ga * 0.85f;
      g.hollow = true;
      if (L.head == "flag") g.flag = fS->phFlagText(S->loopA);
      ph::head(c, x, L, g, R, gx, W);
    }
  }
  if (seen) {
    const bool counting = L.countIn && F.cinT >= 0;
    ph::line(c, this, L, withAlpha(col, ph::lineAlpha(L, n)), px, ph::lineTop(L, R), R.h, counting);
    if (L.head == "flag") n.flag = fS->phFlagText(fS->fBeat);
    ph::head(c, x, L, n, R, px, W);
    if (live) return;
    if (counting) ph::countIn(c, x, col, R, px, W, F.cinBeats, F.cinAt);
    else if (fS->fPhHeld && L.readout) ph::readout(c, x, hc, R, px, W, fS->phReadText(fS->fBeat), fS->phOnBar(fS->fBeat));
    if (L.actions && F.act > 0.01f) ph::actions(c, x.th, actionsRect(), px, F.act, F.actHot);
  } else if (L.offscreen && !live) {  // out of sight: which way, how far; a click brings the view there
    bool left = false;
    std::string t;
    if (offscreen(&left, &t)) {
      fOffR = ph::offRect(x, R, left, W, t);
      ph::offPointer(c, x, hc, fOffR, left, t, fOffHot);
    }
  }
}

bool ArrRuler::tick(double now) {
  ArrangeScreen::PhFx& F = fS->phFx;
  const float dt = fTickT >= 0 ? float(std::clamp(now - fTickT, 0.0, 0.05)) : 0.016f;
  fTickT = now;
  bool busy = false, changed = false, glows = false;
  auto ease = [&](float& v, float to, float rate) {
    if (v == to) return;
    v = Tween::instant ? to : to > v ? std::min(to, v + dt * rate) : std::max(to, v - dt * rate);
    changed = true;
    busy = busy || v != to;
  };
  ease(F.play, fS->playing() || fS->fStarting ? 1.f : 0.f, 7);
  ease(F.grab, F.grabOn ? 1.f : 0.f, 9);
  ease(F.act, F.actOpen ? 1.f : 0.f, 8);
  busy = fGlow.step(dt, glows) || busy;
  if (glows) { invalidate(SkRect::MakeLTRB(area().left(), 0, area().right(), kRowA)); changed = true; }
  if (F.jumpT >= 0) {
    if (now - F.jumpT >= ArrangeScreen::kPhStreak) F.jumpT = -1; else busy = true;
    changed = true;
  }
  if (F.cinT >= 0) {  // the count-in: a frame only when the next beat sounds
    const double t = now - F.cinT;
    if (t >= F.cinLen || F.cinLen <= 0) { F.cinT = -1; changed = true; }
    else {
      const int at = int(t / std::max(0.05, F.cinBeat)) % std::max(1, F.cinBeats);
      if (at != F.cinAt) { F.cinAt = at; changed = true; }
      busy = true;
    }
  }
  if (fS->fStarting) busy = true;  // Play was pressed and the engine has not answered yet
  if (changed) fS->playheadLookChanged();
  if (!busy) fTickT = -1;
  return busy;
}

void ArrRuler::glowAt(int at) {
  if (at == fGlow.at) return;
  fGlow.at = at;
  fS->phKick();
}

void ArrRuler::wake(double now) {
  ArrangeScreen::PhFx& F = fS->phFx;
  if (fRestT < 0 || now + 1e-3 < fRestT) return;
  fRestT = -1;
  if (!fS->phLook.actions || !F.grabOn || fPhDrag || fHand.d != LoopHand::D::None || fZoom || fS->fPhHeld || F.actOpen) return;
  F.actOpen = true;
  fS->phKick();
}

void ArrRuler::phLeave() {
  ArrangeScreen::PhFx& F = fS->phFx;
  const bool any = F.grabOn || F.actOpen || F.skim >= 0 || fOffHot || F.actHot >= 0;
  F.grabOn = F.actOpen = false;
  F.actHot = -1;
  F.skim = -1;
  fOffHot = false;
  fRestT = -1;
  if (any) { fS->phKick(); fS->playheadLookChanged(); }
}

bool ArrRuler::phPointer(const PointerEvent& e, SkPoint p) {
  const song::Song* S = fS->fSong.get();
  if (!S || S->liveOn) return false;
  ArrangeScreen::PhFx& F = fS->phFx;
  const ph::Look& L = fS->phLook;
  if (e.kind == PointerEvent::Leave) { phLeave(); return false; }
  if (fPhDrag || fHand.d != LoopHand::D::None || fZoom) {  // a drag is on: nothing hovers
    if (F.skim >= 0 || F.actOpen) { F.skim = -1; F.actOpen = false; F.actHot = -1; fS->phKick(); fS->playheadLookChanged(); }
    return false;
  }
  const ArrView& v = fS->fV;
  const float phx = float((fS->fBeat - v.x0) * v.ppb);
  const SkRect pill = actionsRect();
  const bool onPill = L.actions && F.actOpen && F.act > 0.5f && pill.makeOutset(1, 2).contains(p.x(), p.y());
  const bool onPh = !onPill && std::fabs(p.x() - phx) < 6;
  const bool onOff = !fOffR.isEmpty() && fOffR.contains(p.x(), p.y());
  if (e.kind == PointerEvent::Move) {
    bool changed = false;
    if (F.grabOn != onPh) { F.grabOn = onPh; fS->phKick(); }
    if (onPh && L.actions && !F.actOpen && window()) { fRestT = window()->now() + 0.3; wakeAt(fRestT); }  // it rests there: the quick actions
    if (!onPh && !onPill) {
      fRestT = -1;
      if (F.actOpen) { F.actOpen = false; fS->phKick(); }
    }
    const int hot = onPill ? ph::actionAt(pill, p) : -1;
    if (hot != F.actHot) { F.actHot = hot; changed = true; }
    if (onOff != fOffHot) { fOffHot = onOff; changed = true; }
    double sk = -1;
    if (L.skim && !onPh && !onPill && !onOff) {
      const bool hasLoop = S->loopB > S->loopA;
      const float lx1 = float((S->loopA - v.x0) * v.ppb), lx2 = float((S->loopB - v.x0) * v.ppb);
      const bool onLoop = hasLoop && (std::fabs(p.x() - lx1) <= 8 || std::fabs(p.x() - lx2) <= 8 || (p.y() < kRowA + 2 && p.x() > lx1 && p.x() < lx2));
      // only where a click moves the playhead: not on the loop
      if (!onLoop && keptAt(fS, p) < 0 && p.y() < kRowB && p.x() >= 0) sk = std::max(0.0, fS->snapBeat(v.x0 + p.x() / v.ppb, e.mods & (kShift | kAlt)));
    }
    if (sk != F.skim) { F.skim = sk; changed = true; }
    if (changed) fS->playheadLookChanged();
    return onPill;
  }
  if (e.kind == PointerEvent::Down) {
    fRestT = -1;
    if (onPill) {
      const int i = ph::actionAt(pill, p);
      F.actOpen = false;
      F.actHot = -1;
      fS->phKick();
      if (e.button == 0) fS->phAction(i);
      return true;
    }
    if (onOff && e.button == 0) { fOffHot = false; fS->jumpToPlayhead(); return true; }
    if (F.skim >= 0 || F.actOpen) { F.skim = -1; F.actOpen = false; fS->phKick(); fS->playheadLookChanged(); }
  }
  return false;
}

}  // namespace fn::ui
