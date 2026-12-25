// Fortuan Native (task W1-C): snap (see snap.h; the sums of Smart are in smart_snap.h). Nothing runs until something is dragged; the
// list of places that pull is made once per drag.
#include "arrange/snap.h"
#include "arrange/live_icons.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/song_grid.h"
#include "core/safe_text.h"

namespace fn::ui {

const std::vector<SnapChoice>& snapChoices() {
  static const std::vector<SnapChoice> L = {
      {"auto", "Smart (follows the zoom and what is there)", "Smart", -1},
      {"8bar", "8 bars", "8 bars", 32}, {"4bar", "4 bars", "4 bars", 16}, {"2bar", "2 bars", "2 bars", 8},
      {"bar", "1 bar", "1 bar", 4}, {"1/2", "1/2 bar", "1/2 bar", 2},
      {"1/4", "Beat (1/4)", "1/4", 1}, {"1/8", "1/8", "1/8", 0.5}, {"1/16", "1/16", "1/16", 0.25}, {"1/32", "1/32", "1/32", 0.125},
      {"1/4T", "1/4 triplet", "1/4T", 2 / 3.0}, {"1/8T", "1/8 triplet", "1/8T", 1 / 3.0}, {"1/16T", "1/16 triplet", "1/16T", 1 / 6.0},
      {"tick", "Ticks (1/960 beat)", "Ticks", 1 / 960.0}, {"smp", "Samples (finest)", "Smp", -2},
      {"off", "Off: place freely", "Off", 0}};
  return L;
}

const SnapChoice& snapChoice(const std::string& id) {
  const std::string k = id == "Off" ? "off" : id == "1 bar" ? "bar" : id;
  for (const SnapChoice& s : snapChoices()) if (k == s.id) return s;
  return snapChoices()[0];
}

const std::vector<std::pair<std::string, std::string>>& outsideStyles() {
  static const std::vector<std::pair<std::string, std::string>> L = {{"fade", "Fade out"}, {"hatch", "Fine hatch"}, {"dots", "Dots"}, {"bars", "Dashed bar lines"}, {"cross", "Crosses"}, {"none", "Nothing"}};
  return L;
}

double ArrangeScreen::snapStep() const {
  const double s = snapChoice(snap).beats;
  if (s >= 0) return s;
  if (s < -1.5) return (fSong ? fSong->bpm : 120) / 60 / 48000;
  return smart::step(fV.ppb, snapOpt.sixteenths, 20);  // the finest lines that are clearly there: you snap to what you see
}

void ArrangeScreen::snapHold(bool on, bool loop) {
  fSnapHeld = on;
  fSnapLoop = loop;
  fMagnet->letGo();
  fSpots.clear();
  if (on) fSpots = snapSpots();
  else { fSnapRow = -1; fSnapHit = -1; guideTo({}); }
}

// what pulls: the starts and ends of the clips that are not in the hand, and the loop's. Smart takes only the clips you see,
// and the markers, the sections and (while something is dragged) the resting playhead with them
std::vector<SnapSpot> ArrangeScreen::snapSpots() const {
  std::vector<SnapSpot> L;
  if (!fSong) return L;
  const bool clever = snapSmart();
  if (clever ? snapOpt.clips : snapOpt.edges) {
    const float h = fTimeline ? fTimeline->frame().height() : 0;
    for (int i = 0; i < (int)fSong->tracks.size(); ++i) {
      if (clever && (!rowShown(i) || rowTop(i) - fV.y0 > h || rowTop(i) + rowHeight(i) < fV.y0)) continue;
      for (const song::Clip& c : fSong->tracks[(size_t)i].clips) if (!sel.count(c.id)) { L.push_back({c.start, i, {}}); L.push_back({c.start + c.len, i, {}}); }
    }
  }
  if (clever ? !snapOpt.places : !snapOpt.edges) return L;
  if (fSnapLoop && fSong->loopB > fSong->loopA) { L.push_back({fSong->loopA, -1, "Loop start"}); L.push_back({fSong->loopB, -1, "Loop end"}); }
  if (!clever || !fSnapHeld || fSong->liveOn) return L;
  if (!playing()) L.push_back({fCursor, -1, "Playhead"});
  for (const song::Marker& m : fSong->markers) L.push_back({m.b, -1, m.name.empty() ? "Marker" : m.name});
  for (const song::Section& s : fSong->sections) L.push_back({s.start, -1, s.name.empty() ? "Section" : s.name});
  return L;
}

const SnapSpot* ArrangeScreen::snapMagnet(double b, double most) const {
  if (!fSnapHeld) fSpots = snapSpots();
  const SnapSpot* hit = nullptr;
  double best = most;
  auto rows = [&](const SnapSpot& s) { return s.track < 0 ? 1 << 20 : std::abs(s.track - std::max(0, fSnapRow)); };
  for (const SnapSpot& s : fSpots) {
    const double d = std::fabs(s.at - b);
    if (d < best - 1e-9 || (hit && d < best + 1e-9 && rows(s) < rows(*hit))) { best = d; hit = &s; }  // several at one beat: the closest row
  }
  return hit;
}

double ArrangeScreen::gridBeat(double b) const {
  const double s = snapStep();
  if (s <= 0) return b;
  if (snapSmart()) return smartLine(b);
  if (s >= 4 && fSong && !fSong->sigs.flat()) {  // whole bars of the song (task RST-A)
    const int n = std::max(1, (int)std::lround(s / 4)), i = fSong->sigs.pos(std::max(0.0, b)).bar / n * n;
    const double lo = fSong->sigs.barStart(i), hi = fSong->sigs.barStart(i + n);
    return b - lo > hi - b ? hi : lo;
  }
  return std::round(b / s) * s;
}

// the nearest line of the drawn grid. Every bar has its own beats (7/8), and from very far only every fourth bar has a line
double ArrangeScreen::smartLine(double b) const {
  const double s = snapStep();
  if (!fSong || s <= 0 || fSong->liveOn) return s > 0 ? std::round(b / s) * s : b;
  if (s < 4) return fSong->gridLine(b, s);
  const int n = 4 * fV.ppb < smart::kLine / 2 ? 4 : 1, i = fSong->sigs.pos(std::max(0.0, b)).bar / n * n;
  const double lo = fSong->sigs.barStart(i), hi = fSong->sigs.barStart(i + n);
  return b - lo > hi - b ? hi : lo;
}

double ArrangeScreen::snapBeat(double b, bool free) const {
  const double s = snapStep();
  if (free || s <= 0) { guideTo({}); return b; }
  if (!snapSmart()) {
    const SnapSpot* m = snapMagnet(b, 8 / std::max(1e-6, (double)fV.ppb));
    return snapFound(m ? m->at : gridBeat(b), m, m ? m->at : 0);
  }
  const double px = s * fV.ppb, line = smartLine(b);
  const SnapSpot* m = snapMagnet(b, smart::reach(px) / fV.ppb);
  const double at = smart::pick(b, line, m ? std::vector<double>{m->at} : std::vector<double>{}, fV.ppb, px).at;
  if (!m || at != m->at) m = snapMagnet(at, 1e-3);  // on a line where a clip begins or ends as well
  return snapFound(at, m, at);
}

// where something dragged in from outside (a sample, a file, a MIDI clip) would land
double ArrangeScreen::landBeat(double b) {
  snapHold(true);
  b = std::max(0.0, snapBeat(b, false));
  snapHold(false);
  return b;
}

// a clip that starts at `start` and is moved by d: the grid (or whole steps from where it was), then a clip edge near its start or end
double ArrangeScreen::snapMove(double start, double d, double len, bool free) const {
  const double raw = start + d, s = snapStep();
  if (free || s <= 0) { guideTo({}); return raw; }
  if (snapSmart()) return smartMove(start, d, len);
  const double at = snapOpt.relative ? start + std::round(d / s) * s : gridBeat(raw), most = 8 / std::max(1e-6, (double)fV.ppb);
  const SnapSpot *a = snapMagnet(raw, most), *b = snapMagnet(raw + len, most);
  if (a && (!b || std::fabs(a->at - raw) <= std::fabs(b->at - raw - len))) return snapFound(a->at, a, a->at);
  return b ? snapFound(b->at - len, b, b->at) : snapFound(at, nullptr, 0);
}

double ArrangeScreen::smartMove(double start, double d, double len) const {
  const double raw = start + d, ppb = fV.ppb, px = snapStep() * ppb, most = smart::reach(px) / ppb;
  const double ms = 60000 / (fSong ? std::max(1.0, fSong->tempo.bpmAt(std::max(0.0, start))) : 120.0);
  if (std::fabs(d) * ppb < 3) return snapFound(start, nullptr, 0);  // straight up or down to another track: it keeps its place
  const double line = smartLine(raw), off = start - smartLine(start), kept = smartLine(raw - off) + off;
  const double base = snapOpt.keep ? smart::keepOrLine(raw, line, kept, off, ppb, ms) : line;
  std::vector<double> to;
  const SnapSpot *a = snapMagnet(raw, most), *b = snapMagnet(raw + len, most);
  const int iA = a ? (int)to.size() : -2;
  if (a) to.push_back(a->at);
  const int iB = b ? (int)to.size() : -2;
  if (b) to.push_back(b->at - len);
  if (snapOpt.clips) { to.push_back(start + len); to.push_back(start - len); }  // right behind or before its old place, where a copy goes
  int iHit = -2, iEnd = -2;
  double hitLine = 0, endLine = 0;
  if (px >= 32 && fSong && !fSong->liveOn) {  // room between the lines: the moment that matters may lie on one instead of the start
    if (snapOpt.hit && fSnapHit > 0) { iHit = (int)to.size(); hitLine = smartLine(raw + fSnapHit); to.push_back(hitLine - fSnapHit); }
    iEnd = (int)to.size();
    endLine = fSong->sigs.nearestBar(raw + len);  // a riser that ends with the bar
    to.push_back(endLine - len);
  }
  const smart::Pick p = smart::pick(raw, base, to, ppb, px);
  if (p.which == iA) return snapFound(p.at, a, a->at);
  if (p.which == iB) return snapFound(p.at, b, b->at);
  if (p.which == iHit) return snapFound(p.at, nullptr, hitLine, "First hit");
  if (p.which == iEnd) return snapFound(p.at, nullptr, endLine, "End");
  if (p.which < 0 && std::fabs(base - line) > 1e-6) {  // beside the line: say why
    const int n = (int)std::lround((base - smartLine(base)) * ms);
    return snapFound(p.at, nullptr, p.at, n ? "Keeps its timing, " + std::to_string(std::abs(n)) + (n > 0 ? " ms late" : " ms early") : "Keeps its timing");
  }
  if (const SnapSpot* m = snapMagnet(p.at, 1e-3)) return snapFound(p.at, m, p.at);
  if (const SnapSpot* m = snapMagnet(p.at + len, 1e-3)) return snapFound(p.at, m, p.at + len);
  return snapFound(p.at, nullptr, 0);
}

// when a recording first sounds after silence, in beats after the clip's start
double ArrangeScreen::firstHitOf(const song::Clip& c) const {
  if (!fSong || c.midi || c.rev || c.buf.empty()) return -1;
  const auto pk = fSong->peaks.find(c.buf);
  if (pk == fSong->peaks.end() || !pk->second.levels || pk->second.levels->levels.empty() || pk->second.sr <= 0) return -1;
  const auto& L = pk->second.levels->levels.front();
  const double secs = L.frames / pk->second.sr, s0 = fSong->secondOfBeat(c, c.start), s1 = fSong->secondOfBeat(c, c.start + c.len);
  const int i = smart::firstHit(L.mm, (int)std::ceil(s0 / secs), (int)std::floor(s1 / secs), secs);
  if (i < 0) return -1;
  const double b = fSong->beatOfSecond(c, i * secs) - c.start;
  return b > 1e-3 && b < c.len ? b : -1;
}

// ---------------------------------------------------------------------------------------------------- the line to it

double ArrangeScreen::snapFound(double at, const SnapSpot* to, double line, const std::string& word) const {
  if (!fSnapHeld) return at;
  fMagnet->snapped(at);
  if (!to && word.empty()) { guideTo({}); return at; }
  SnapGuide g{line, 0, 0, word.empty() && to ? to->word : word, true};
  auto top = [&](int t) { return rowTop(t) - fV.y0; };
  auto end = [&](int t) { return top(t) + rowHeight(t); };
  const float h = fTimeline ? fTimeline->frame().height() : 0;
  const int n = fSong ? (int)fSong->tracks.size() : 0, hand = fSnapRow >= 0 && fSnapRow < n ? fSnapRow : -1;
  if (to && to->track >= 0 && to->track < n) {  // from the clip in the hand to the clip it lines up with
    g.y0 = hand < 0 ? 0 : std::min(top(hand), top(to->track));
    g.y1 = hand < 0 ? end(to->track) : std::max(end(hand), end(to->track));
  } else if (to) { g.y0 = 0; g.y1 = hand < 0 ? h : end(hand); }  // a place of the song: from the ruler down
  else { g.y0 = hand < 0 ? 0 : top(hand); g.y1 = hand < 0 ? h : end(hand); }
  g.y0 = std::clamp(g.y0, 0.f, h);
  g.y1 = std::clamp(g.y1, 0.f, h);
  guideTo(std::move(g));
  return at;
}

void ArrangeScreen::guideTo(SnapGuide g) const {
  if (!snapOpt.guides) g = {};
  if (g.on == fGuide.on && g.at == fGuide.at && g.y0 == fGuide.y0 && g.y1 == fGuide.y1 && g.word == fGuide.word) return;
  auto place = [this](const SnapGuide& s) {
    const float x = float((s.at - fV.x0) * fV.ppb);
    const float w = s.word.empty() ? 3.f : 190.f;  // the word stands right of the line, at the edge of the window left of it
    return SkRect::MakeLTRB(x - w, s.y0, x + w, std::max(s.y1, s.y0 + 20));
  };
  if (fTimeline && fGuide.on) fTimeline->invalidate(place(fGuide));
  fGuide = std::move(g);
  if (fTimeline && fGuide.on) fTimeline->invalidate(place(fGuide));
}

int ArrTimeline::handTrack(SkPoint p) const {
  int a, b;
  if (fG == G::Move) return fS->trackAtY(p.y() + fS->fV.y0);
  if (fG == G::Cut || fG == G::Range || fG == G::Marquee || fG == G::Lasso) return -1;
  return fS->fSong && fS->fSong->findClip(fClipId, a, b) ? a : -1;
}

void ArrTimeline::paintSnapGuide(SkCanvas* c, const Ctx& x) {
  const ArrangeScreen::SnapGuide& g = fS->fGuide;
  if (!g.on || g.y1 <= g.y0) return;
  const float at = std::floor(xOf(g.at));
  c->drawRect(SkRect::MakeLTRB(at - 1, g.y0, at + 1, g.y1), fillP(x.th.accent));
  if (g.word.empty()) return;
  const std::string say = utf8::cut(g.word, 32);
  const float w = textW(x, say, 10) + 10, left = at + 1 + w > bounds().width() ? at - w : at + 1;
  c->drawRect(SkRect::MakeXYWH(left, g.y0, w, 15), fillP(x.th.accent));
  textAt(c, x, say, left + 5, g.y0 + 11, 10, x.th.light ? SK_ColorWHITE : SK_ColorBLACK);
}

void ArrangeScreen::snapMenu(SkPoint at) {
  if (!window()) return;
  std::vector<MenuItem> items;
  auto add = [&](const std::string& l, std::function<void()> f) -> MenuItem& { MenuItem m; m.label = l; m.run = std::move(f); items.push_back(std::move(m)); return items.back(); };
  auto save = [this](const std::string& id, const std::string& v) { if (savePref) savePref(id, v); };
  auto flag = [&](const char* l, const char* id, bool on) {
    MenuItem& m = add(l, [save, id, now = std::make_shared<bool>(on)] { *now = !*now; save(id, *now ? "1" : "0"); });
    m.check = m.keep = true;
    m.checked = on;
  };
  const SnapChoice& cur = snapChoice(snap);
  add("Snap in the arrangement", {}).head = true;
  MenuItem& on = add("Snap on", [this] { if (runCmd) runCmd("snap.toggle"); });
  on.check = true;
  on.checked = cur.beats != 0;
  for (const SnapChoice& s : snapChoices()) {
    const std::string id = s.id;
    for (auto [first, head] : {std::pair{"auto", "Grid"}, {"8bar", "Bars"}, {"1/4", "Notes"}, {"1/4T", "Triplets"}, {"tick", "Fine"}}) if (id == first) add(head, {}).head = true;
    if (id == "off") continue;  // "Snap on" is its switch
    MenuItem& m = add(s.menu, [save, id] { save("arrange.snap", id); });
    m.check = true;
    m.checked = &s == &cur;
  }
  if (snapSmart()) {
    add("Smart also holds to", {}).head = true;
    flag("Clips on the tracks you see", "arrange.snapSmartClips", snapOpt.clips);
    flag("Playhead, loop, markers and sections", "arrange.snapSmartPlaces", snapOpt.places);
    flag("The first hit of a recording", "arrange.snapSmartHit", snapOpt.hit);
    flag("The timing of a clip played a little early or late", "arrange.snapSmartKeep", snapOpt.keep);
  }
  add("Also", {}).head = true;
  if (!snapSmart()) {
    flag("Snap to clip edges and the loop (magnetic)", "arrange.snapEdges", snapOpt.edges);
    flag("Relative: moved clips keep their offset from the grid", "arrange.snapRelative", snapOpt.relative);
  }
  flag("Snap automation dots", "arrange.snapDots", snapOpt.dots);
  flag("Show a line to what it holds to", "arrange.snapGuides", snapOpt.guides);
  flag("Show sixteenth lines", "look.gridTicks", snapOpt.sixteenths);
  add("Outside the song", {}).head = true;
  std::string now = "Fade out";
  std::vector<MenuItem> kids;
  for (const auto& [id, name] : outsideStyles()) {
    MenuItem m;
    m.label = name;
    m.check = true;
    m.checked = id == snapOpt.outside;
    if (m.checked) now = name;
    m.run = [save, id = id] { save("arrange.gridAfter", id); };
    kids.push_back(std::move(m));
  }
  add("Grid after the song end: " + now, {}).kids = std::move(kids);
  openMenu(*window(), std::move(items), at);
}

void ArrangeScreen::setSnapOptions(const SnapOptions& o) {
  snapOpt = o;
  edge()->gridR = o.outside;
  if (fTimeline) fTimeline->invalidate();
  snapChanged();
}

void ArrangeScreen::snapChanged() {
  if (std::exchange(songGridLook.fine, snapSmart()) != snapSmart() && fTimeline) fTimeline->invalidate();  // Smart: finer lines close up
  if (!fSnapBtn) return;
  fSnapBtn->setText(snapChoice(snap).button);
  fSnapBtn->invalidate();
}

// ---------------------------------------------------------------------------------------------------- the grid

// the song's lines up to its end; behind it the chosen style, drawn with the arrangement and only what is asked for

}  // namespace fn::ui
