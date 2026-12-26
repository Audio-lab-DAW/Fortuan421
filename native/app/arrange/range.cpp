// Fortuan Native (task W1-C): the time range on screen, as in the web app. Drawn with the right button while Ctrl (Cmd), Alt
// or Shift is held (the key is read live: with it a range, without it a box around clips), or with the Marquee tool. A track in
// it stands for its clips and its automation; a range inside one automation lane is that lane alone. Dragged straight down it
// is a cutting line that cuts on release. Dragging inside moves what it holds (Shift: the rows close up behind it, Cmd: a copy,
// Alt: no snap), its four edges only resize it; Shift on the left or right one stretches what is inside (range_stretch.cpp).
// With Shift held at the press the next range is drawn beside the ones there are; every edit then works on all of them. The keys and commands that work on selected clips work on the range
// while there is one. The song's side is song/arrange_range.cpp.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/lane_hand.h"
#include "arrange/measure.h"
#include "arrange/range_box.h"

namespace fn::ui {

// ---------------------------------------------------------------------------------------------------- rows

std::vector<ArrangeScreen::RowRef> ArrangeScreen::rangeRows(const Range& range) const {
  std::vector<RowRef> all;
  if (!fSong || !range.on()) return all;
  int i0 = -1, i1 = -1;
  for (size_t t = 0; t < fSong->tracks.size(); ++t) {
    const song::Track& k = fSong->tracks[t];
    if (k.hidden) continue;
    for (int l = -1; l < (int)k.lanes.size(); ++l) {
      const std::string key = k.id + "|" + (l < 0 ? "" : k.lanes[l].key);
      if (key == range.top) i0 = (int)all.size();
      if (key == range.bottom) i1 = (int)all.size();
      all.push_back({(int)t, l});
    }
  }
  if (i0 < 0 || i1 < 0) return {};
  if (i1 < i0) std::swap(i0, i1);
  return {all.begin() + i0, all.begin() + i1 + 1};
}

song::RangeSel ArrangeScreen::rangeSel(const Range& range) const {
  song::RangeSel r;
  r.a = range.a;
  r.b = range.b;
  std::set<int> in;
  for (const RowRef& w : rangeRows(range)) {
    const song::Track& t = fSong->tracks[w.track];
    if (w.lane >= 0) { if (t.lanes[w.lane].param && !t.lanes[w.lane].liveOnly) r.pids.push_back(t.lanes[w.lane].key.substr(2)); continue; }
    in.insert(w.track);
    if (t.group && t.fold)  // a folded group stands for everything in it
      for (size_t k = w.track + 1; k < fSong->tracks.size() && fSong->tracks[k].depth > t.depth; ++k) in.insert((int)k);
  }
  for (int t : in) {
    if (!fSong->tracks[t].bus) r.tracks.push_back(t);
    const std::string id = ":" + fSong->tracks[t].id + ":";  // every parameter of the track goes along, shown or not
    for (const auto& [pid, pts] : fSong->pauto)
      if (!pts.empty() && !song::isLiveLane(pid) && (":" + pid + ":").find(id) != std::string::npos && std::find(r.pids.begin(), r.pids.end(), pid) == r.pids.end()) r.pids.push_back(pid);
  }
  return r;
}

SkRect ArrangeScreen::rangeRect(const Range& range) const {
  const auto rows = rangeRows(range);
  if (rows.empty()) return SkRect::MakeEmpty();
  auto top = [&](const RowRef& r) { return r.lane < 0 ? rowTop(r.track) : laneTop(r.track, r.lane); };
  const RowRef& e = rows.back();
  return SkRect::MakeLTRB(fTimeline->xOf(range.a), top(rows.front()) - fV.y0, fTimeline->xOf(range.b),
                          top(e) + (e.lane < 0 ? rowHeight(e.track) : laneHeight(e.track, e.lane)) - fV.y0);
}

std::vector<ArrangeScreen::Range> ArrangeScreen::ranges() const {
  std::vector<Range> r = more;
  if (range.on()) r.push_back(range);
  return r;
}

std::vector<song::RangeSel> ArrangeScreen::rangeSels() const {
  std::vector<song::RangeSel> r;
  for (const Range& q : ranges()) r.push_back(rangeSel(q));
  return r;
}

bool ArrangeScreen::rangeSpan(double& a, double& b) const {
  a = 1e300;
  b = -1e300;
  for (const Range& q : ranges()) if (!rangeRows(q).empty()) { a = std::min(a, q.a); b = std::max(b, q.b); }
  return b > a;
}

void ArrangeScreen::rangeRedraw() {
  for (const Range& r : ranges()) {
    SkRect q = rangeRect(r);
    if (q.isEmpty()) continue;
    q.outset(9, 9);  // the handles stand on its sides
    if (rangeNarrow()) q.fRight += 80;  // its label
    fTimeline->invalidate(q);
  }
}

void ArrangeScreen::setRange(const Range& r, bool keep) {
  rangeRedraw();
  if (!keep) more.clear();
  range = r;
  rangeRedraw();
  if (fRangeBox) fRangeBox->changed();
}

bool ArrangeScreen::addRange() {
  if (!range.on() || rangeRows().empty() || rangeNarrow()) return false;
  more.push_back(range);
  range = {};
  return true;
}

void ArrangeScreen::dropRange() {
  rangeRedraw();
  range = {};
  if (!more.empty()) { range = more.back(); more.pop_back(); }
  rangeRedraw();
}

bool ArrangeScreen::timeRange(double& a, double& b) const {
  if (!range.on() || rangeRows().empty()) return false;
  a = range.a;
  b = range.b;
  return true;
}

// ---------------------------------------------------------------------------------------------------- what it does

void ArrangeScreen::rangeShift(int dTracks) {  // the frame follows its content to other tracks
  if (!dTracks) return;
  std::vector<int> open;
  for (size_t i = 0; i < fSong->tracks.size(); ++i) if (!fSong->tracks[i].hidden && !fSong->tracks[i].bus) open.push_back((int)i);
  auto shift = [&](Range& range) {
  Range r = range;
  for (std::string* k : {&r.top, &r.bottom}) {
    const size_t bar = k->find('|');
    const std::string id = k->substr(0, bar), lane = k->substr(bar + 1);
    auto it = std::find(open.begin(), open.end(), fSong->trackIndex(id));
    if (it == open.end()) continue;
    const std::string to = fSong->tracks[open[std::clamp(int(it - open.begin()) + dTracks, 0, (int)open.size() - 1)]].id;
    std::string l = lane;
    if (l == "p:t:" + id + ":vol") l = "p:t:" + to + ":vol";
    for (const char* k : {":pan", ":panl", ":panr"}) if (l == "p:t:" + id + k) { l = "p:t:" + to + k; break; }
    *k = to + "|" + l;
  }
  range = r;
  if (rangeRows(range).empty()) {  // that lane is not shown there: the track's row
    for (std::string* k : {&range.top, &range.bottom}) *k = k->substr(0, k->find('|')) + "|";
  }
  };
  shift(range);
  for (Range& q : more) shift(q);
}

bool ArrangeScreen::rangeNarrow() const { return range.b - range.a <= 0.0626 || (range.b - range.a) * fV.ppb < 6; }

bool ArrangeScreen::rangeCut() {
  const double at = range.a;
  const std::vector<int> on = rangeSel().tracks;
  if (!fSong->cutAcross(on, at)) return false;
  setRange({});
  edited(true);
  return true;
}

bool ArrangeScreen::rangeRipple(double at) {
  double a, b;
  if (!timeRange(a, b) || !fSong->rippleRange(rangeSel(), at)) return false;
  more.clear();  // the time around it has moved
  range.a = at > a ? at - (b - a) : at;
  range.b = range.a + (b - a);
  sel.clear();
  edited(true);
  return true;
}

bool ArrangeScreen::rangeMove(double at, int dTracks, bool copy) {
  if (fRangeBox->noPick("moved to other tracks or copied")) return false;
  double a, b;
  double lo, hi;
  if (!timeRange(a, b) || !rangeSpan(lo, hi)) return false;
  const double by = std::max(at - a, -lo);
  if (!fSong->moveRanges(rangeSels(), by, dTracks, copy)) return false;
  range.a += by;
  range.b += by;
  for (Range& q : more) { q.a += by; q.b += by; }
  rangeShift(dTracks);
  sel.clear();
  edited(true);
  return true;
}

bool ArrangeScreen::rangeCopy(bool cut) {
  if (fRangeBox->noPick("copied")) return false;
  double a, b;
  if (!timeRange(a, b)) return false;
  rangeSpan(a, b);
  fRangeClip = fSong->copyRanges(rangeSels());
  fRangeClipTop = 1 << 30;
  for (const Range& q : ranges()) if (const auto rows = rangeRows(q); !rows.empty()) fRangeClipTop = std::min(fRangeClipTop, rows.front().track);
  fRangeClipAt = a;
  fTimeMarks = {};
  if (cut && fSong->clearRanges(rangeSels(), "Cut range")) edited(true);
  return true;
}

void ArrangeScreen::keepTimeMarks(double a, double b) { if (fSong) fTimeMarks = fSong->copyMarks(a, b); }
bool ArrangeScreen::pasteTimeMarks(double at) { return fSong && fSong->pasteMarks(fTimeMarks, at); }

double ArrangeScreen::rangeClipLen() const {
  double len = 0;
  for (const song::RangeData& d : fRangeClip) len = std::max(len, d.at + d.len);
  return len;
}

bool ArrangeScreen::rangePaste() {
  if (fRangeClip.empty() || !fSong) return false;
  double a, b;
  const bool on = rangeSpan(a, b);
  const double at = on ? a : snapBeat(fCursor, false);
  int to = on ? 1 << 30 : selTrack;
  if (on) for (const Range& q : ranges()) if (const auto rows = rangeRows(q); !rows.empty()) to = std::min(to, rows.front().track);
  std::vector<int> open;
  for (size_t i = 0; i < fSong->tracks.size(); ++i) if (!fSong->tracks[i].hidden && !fSong->tracks[i].bus) open.push_back((int)i);
  auto pos = [&](int t) { return int(std::lower_bound(open.begin(), open.end(), t) - open.begin()); };
  int d = pos(to) - pos(fRangeClipTop);
  auto fits = [&](int by) { return std::all_of(fRangeClip.begin(), fRangeClip.end(), [&](const song::RangeData& q) { return fSong->rangeFits(q, by); }); };
  if (!fits(d)) {  // the tracks there are of another kind: back where it came from
    if (!fits(0)) return false;
    if (window() && d) window()->notify("Those tracks do not fit: pasted on the tracks it was copied from", 0);
    d = 0;
  }
  const double len = rangeClipLen();
  if (!fSong->pasteRanges(fRangeClip, at, d)) return false;
  if (on && more.empty() && fRangeClip.size() == 1) { range.a = at; range.b = at + len; }
  sel.clear();
  edited(true);
  return true;
}

bool ArrangeScreen::pasteOrigin() {
  if (!fSong) return false;
  if (!fRangeClip.empty()) {
    if (!fSong->pasteRanges(fRangeClip, fRangeClipAt, 0)) return false;
    sel.clear();
    edited(true);
    return true;
  }
  if (fClipboard.empty()) return false;
  double first = 1e300;
  int top = 1 << 30;
  for (const fm::Value& v : fClipboard) {
    first = std::min(first, v.get("start").num());
    top = std::min(top, (int)v.get("_t").num());
  }
  select(fSong->pasteClips(fClipboard, fClipboardRows, first, top), false);
  edited();
  return true;
}

bool ArrangeScreen::rangeDelete() {
  if (fRangeBox->dropPicked()) return true;
  double a, b;
  if (!timeRange(a, b)) return false;
  if (fSong->clearRanges(rangeSels())) edited(true);
  return true;
}

bool ArrangeScreen::rangeDuplicate() {
  double a, b, lo, hi;
  if (!timeRange(a, b) || !rangeSpan(lo, hi)) return false;
  rangeMove(a + hi - lo, 0, true);  // several: behind the last of them, as they lie
  return true;
}

bool ArrangeScreen::rangeMute() {
  if (fRangeBox->noPick("muted")) return true;
  if (!fSong || !fSong->muteRanges(rangeSels())) return false;
  edited(true);
  return true;
}

bool ArrangeScreen::rangeSplit() {
  if (!fSong || !fSong->splitRanges(rangeSels())) return false;
  edited(true);
  return true;
}

bool ArrangeScreen::rangeNext() {
  Range r = range;
  if (!addRange()) return false;
  const double len = r.b - r.a;
  r.a += len;
  r.b += len;
  setRange(r, true);
  return true;
}

std::vector<MenuItem> ArrangeScreen::curveItems() {
  static const char* const k[][2] = {{"stronger", "Stronger"}, {"weaker", "Weaker"}, {"tiltUp", "Tilt up"}, {"tiltDown", "Tilt down"}, {"longer", "Twice as long"}, {"shorter", "Half as long"}};
  std::vector<MenuItem> r;
  for (const auto& o : k) { MenuItem m; m.label = o[1]; m.run = [this, op = std::string(o[0])] { fRangeBox->doOp(op); }; r.push_back(std::move(m)); }
  return r;
}

void ArrangeScreen::rangeMenu(SkPoint at) {
  double a, b;
  if (!timeRange(a, b) || !window()) return;
  std::vector<MenuItem> items;
  auto add = [&](const char* l, std::function<void()> f, const char* sc = "", bool danger = false) { MenuItem m; m.label = l; m.run = std::move(f); m.shortcut = sc; m.danger = danger; items.push_back(std::move(m)); };
  add("Cut", [this] { rangeCopy(true); }, "=edit.cut");
  add("Copy", [this] { rangeCopy(false); }, "=edit.copy");
  if (!fRangeClip.empty()) add("Paste here", [this] { rangePaste(); }, "=edit.paste");
  add("Duplicate behind itself", [this] { rangeDuplicate(); }, "=clip.duplicate");
  add("Delete", [this] { rangeDelete(); }, "", true);
  items.push_back({"-"});
  add("Another range after this one", [this] { rangeNext(); }, "=range.addNext");
  if (more.empty()) stretchMenu(items);
  items.push_back({"-"});
  add("Loop this range", [this, a, b] { loopRange(a, b); });
  add("Play from here", [this, a] { play(a); });
  if (!rangeSel().tracks.empty()) {
    add("Mute what is inside", [this] { rangeMute(); });
    add("Split clips at its edges", [this] { rangeSplit(); });
    add("Select the clips it touches", [this] {
      std::vector<std::string> ids;
      for (const song::RangeSel& r : rangeSels())
        for (int t : r.tracks)
          for (const song::Clip& c : fSong->tracks[t].clips)
            if (c.start < r.b - 1e-6 && c.start + c.len > r.a + 1e-6 && std::find(ids.begin(), ids.end(), c.id) == ids.end()) ids.push_back(c.id);
      setRange({});
      select(ids, false);
    });
  }
  if (more.empty()) {
    items.push_back({"-"});
    MenuItem h;
    h.label = "Transform (handles)";
    h.shortcut = "=range.transform|⌘T";
    h.check = true;
    h.checked = fRangeBox->on();
    h.run = [this] { fRangeBox->toggle(); };
    items.push_back(std::move(h));
    MenuItem side;
    side.label = "A pulled side";
    side.kids = fRangeBox->sideItems();
    items.push_back(std::move(side));
    MenuItem m;
    m.label = fRangeBox->curvesOnly() ? "Scale, tilt or stretch the curve" : "Stronger, weaker, tilt";
    m.kids = curveItems();
    items.push_back(std::move(m));
    add("Backwards", [this] { fRangeBox->turnTime(); }, "=range.backwards");
    add("Upside down", [this] { fRangeBox->turnOver(); }, "=range.upsideDown");
    add("Copy and change again", [this] { fRangeBox->again(); }, "=range.again");
  }
  if (takesInRanges()) {
    items.push_back({"-"});
    add("Next take here", [this] { stepTake(1); }, "=take.next");
    add("Previous take here", [this] { stepTake(-1); }, "=take.prev");
  }
  items.push_back({"-"});
  MenuItem all;
  all.label = "On every track";
  auto kid = [&](const char* l, std::function<void()> f, bool danger = false) { MenuItem m; m.label = l; m.run = std::move(f); m.danger = danger; all.kids.push_back(std::move(m)); };
  kid("Cut this time", [this] { if (runCmd) runCmd("time.cut"); });
  kid("Copy this time", [this] { if (runCmd) runCmd("time.copy"); });
  kid("Insert silence here", [this, a, b] { if (fSong->editTime(0, a, b)) edited(true); });
  kid("Duplicate this time", [this, a, b] { if (fSong->editTime(2, a, b)) edited(true); });
  kid("Make it a section…", [this, a, b] {
    askText(*window(), "New section", "Section " + std::to_string(fSong->sections.size() + 1), [this, a, b](const std::string& n) {
      if (n.empty() || !fSong || fSong->addSection(n, a, b - a) < 0) return;
      needSectionRow();
      edited(false);
    });
  });
  kid("Delete this time (closes the gap)", [this, a, b] { if (fSong->editTime(1, a, b)) { setRange({}); edited(true); } }, true);
  items.push_back(std::move(all));
  openMenu(*window(), std::move(items), at);
}

// ---------------------------------------------------------------------------------------------------- the timeline's gestures

std::string ArrTimeline::rowKey(float y, bool top) const {
  int lane = -1;
  const auto& T = fS->fSong->tracks;
  int t = fS->trackAtY(y + fS->fV.y0, &lane);
  if (t < 0 && y + fS->fV.y0 < 0) t = 0;
  if (t < 0) { t = (int)T.size() - 1; while (t > 0 && T[t].hidden) --t; }
  if (top) return T[t].id + "|";
  return T[t].id + "|" + (T[t].lanes.empty() ? "" : T[t].lanes.back().key);
}

// a range from the press to the pointer: whole tracks with their lanes, or one lane; the Snap grid (Alt: free)
void ArrTimeline::drawRange(SkPoint p, uint32_t mods) {
  if (fS->fSong->tracks.empty()) return;
  const bool free = mods & kAlt;
  ArrangeScreen::Range r;
  double a = beatAt(fP0.x()), b = beatAt(p.x());
  if (b < a) std::swap(a, b);
  int l0 = -1, l1 = -1;
  const int t0 = fS->trackAtY(fP0.y() + fS->fV.y0, &l0), t1 = fS->trackAtY(p.y() + fS->fV.y0, &l1);
  if (t0 >= 0 && t0 == t1 && l0 >= 0 && l0 == l1) {
    r.top = r.bottom = fS->fSong->tracks[t0].id + "|" + fS->fSong->tracks[t0].lanes[l0].key;
  } else {
    r.top = rowKey(std::min(fP0.y(), p.y()), true);
    r.bottom = rowKey(std::max(fP0.y(), p.y()), false);
  }
  if (fAllRows) { r.top = rowKey(-1e6f, true); r.bottom = rowKey(1e6f, false); }
  r.a = std::max(0.0, edgeBeat(a, free, r.top, r.bottom));
  r.b = std::max(r.a + 1 / 16.0, edgeBeat(b, free, r.top, r.bottom));
  fS->setRange(r, true);
}

int ArrTimeline::rangeZone(SkPoint p) const {
  const SkRect r = fS->rangeRect();
  if (r.isEmpty()) return 0;
  if (fS->rangeNarrow()) return p.y() >= r.top() && p.y() < r.bottom() && std::fabs(p.x() - r.left()) <= 6 ? 1 : 0;
  if (!r.makeOutset(6, 6).contains(p.x(), p.y())) return 0;
  const float ex = std::min(6.f, r.width() / 4), ey = std::min(6.f, r.height() / 4);
  int z = 0;
  if (std::fabs(p.x() - r.left()) <= ex || p.x() < r.left()) z |= 2;
  else if (std::fabs(p.x() - r.right()) <= ex || p.x() > r.right()) z |= 4;
  if (std::fabs(p.y() - r.top()) <= ey || p.y() < r.top()) z |= 8;
  else if (std::fabs(p.y() - r.bottom()) <= ey || p.y() > r.bottom()) z |= 16;
  return z ? z : 1;
}

void ArrTimeline::rangeLine(double b) { invalidate(SkRect::MakeXYWH(xOf(b) - 2, 0, 4, area().height())); }

// a press while there is a range. false = the press is for the clips (the range goes)
bool ArrTimeline::rangeDown(const PointerEvent& e, SkPoint p) {
  int z = fOwnHand ? 0 : rangeZone(p);  // a tool by its own key or button does its work here too, the range goes as with a press beside it
  if (const int g = fOwnHand ? 0 : fS->box()->part(p); g == RangeBox::FrameL || g == RangeBox::FrameR) z = g == RangeBox::FrameL ? 2 : 4;  // an end of the blue band
  if (!z && !fOwnHand && !fS->more.empty()) z = rangeOthers(p);
  const bool next = (e.mods & kShift) && !(e.mods & kAlt);  // one more range is drawn beside the ones there are
  if (e.button == 1) {
    if (z != 1 || fS->rangeNarrow() || (e.mods & (kCtrl | kPrimary | kShift | kAlt))) return false;
    fS->rangeMenu({winRect().left() + p.x(), winRect().top() + p.y()});
    return true;
  }
  if (e.button != 0) return false;
  if (!z) {
    if (!next || fS->toolNow() != ArrangeScreen::Tool::Marquee) fS->setRange({});
    return false;
  }
  if (z == 1 && !fS->rangeNarrow() && slipKey(e.mods)) {  // what is in the clips moves, within the range only
    fG = turnKey(e.mods) ? G::Turn : G::Slip;
    fB0 = beatAt(p.x());
    fClipId.clear();
    fShiftOff.clear();
    fSteps0 = fS->fSong->history().undoSteps().size();
    fSlipRange = true;
    fSlipOpen = false;
    return true;
  }
  if (z == 1 && fS->box()->picked().on() && fS->box()->grab(e, p)) return true;  // what the Lasso took moves alone
  if (z == 1 && e.clicks >= 2 && !fS->rangeNarrow() && !(e.mods & (kShift | kPrimary | kAlt))) {  // a double-click inside: the handles come or go
    if (fS->box()->toggle()) return true;
  }
  if (z == 1) {  // a clip's own edges and handles come first
    const ArrHit h = hitAt(p);
    if (h.clip >= 0 && h.zone != ArrHit::Body && h.zone != ArrHit::Lane) return false;
  }
  fRangeG = z;
  fB0 = beatAt(p.x());
  fRow0 = fS->trackAtY(p.y() + fS->fV.y0);
  fRangeAt = fS->range.a;
  fRange0 = fS->range;
  fRangeDt = 0;
  fRangeCopy = fRangeRip = false;
  return true;
}

int ArrTimeline::rangeOthers(SkPoint p) {
  for (size_t i = fS->more.size(); i-- > 0;) {
    std::swap(fS->range, fS->more[i]);
    if (const int z = rangeZone(p)) return z;
    std::swap(fS->range, fS->more[i]);
  }
  return 0;
}

SkRect ArrTimeline::ghostRect(const ArrangeScreen::Range& q) const {
  SkRect r = fS->rangeRect(q);
  if (r.isEmpty()) return r;
  r.offset(float((fRangeAt - fS->range.a) * fS->fV.ppb), 0);
  if (!fRangeDt) return r;
  std::vector<int> open;
  const auto& T = fS->fSong->tracks;
  for (size_t i = 0; i < T.size(); ++i) if (!T[i].hidden && !T[i].bus) open.push_back((int)i);
  const int first = fS->rangeRows(q).front().track;
  auto it = std::lower_bound(open.begin(), open.end(), first);
  const int k = std::clamp(int(it - open.begin()) + fRangeDt, 0, (int)open.size() - 1);
  if (it != open.end()) r.offset(0, fS->rowTop(open[(size_t)k]) - fS->rowTop(*it));
  return r;
}

void ArrTimeline::ghostRedraw() {
  for (const ArrangeScreen::Range& r : fS->ranges()) if (const SkRect g = ghostRect(r); !g.isEmpty()) invalidate(g.makeOutset(3, 3));
}

// Shift+Alt-drag: the clips are taken when the drag begins; a range is cut out of them first
bool ArrTimeline::slipOpen() {
  song::Song* S = fS->fSong.get();
  fSlipOpen = true;
  if (!fSlipRange) return S->openSlip(fStretchSel ? fS->selected() : std::vector<std::string>{fClipId}, fSlip);
  const song::RangeSel r = fS->rangeSel();
  S->splitRange(r);
  return S->openSlip(inRange(r), fSlip, false);
}
std::vector<std::string> ArrTimeline::inRange(const song::RangeSel& r) const {
  std::vector<std::string> ids;
  for (int t : r.tracks)
    for (const song::Clip& c : fS->song()->tracks[(size_t)t].clips) if (c.start >= r.a - 1e-3 && c.start + c.len <= r.b + 1e-3) ids.push_back(c.id);
  return ids;
}

void ArrTimeline::slipDrop() {
  song::Song* S = fS->fSong.get();
  S->endGesture();
  const song::Song::Slip s = std::exchange(fSlip, {});
  bool moved = false;
  for (const auto& [id, v] : s.was) if (int a, b; S->findClip(id, a, b)) moved = moved || S->tracks[(size_t)a].clips[(size_t)b].off != v.get("off").num();
  if (moved) S->squashSince(fSteps0, "Slip clips");
  else while (S->history().undoSteps().size() > fSteps0 && S->canUndo()) S->undo();  // nothing moved: no cuts either
  if (!fSlipRange && !fStretchSel) fS->select(S->chainOf(fClipId), false);
  fS->edited(true);
  if (s.from.empty() && window())
    window()->notify(fSlipRange ? "There is nothing to slip in this range." : "This clip plays its whole recording. Make it shorter, or select a part of it, and there is room to slip.", 0);
}

bool ArrTimeline::rangeDrag(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Move) {
    if (!fMoved && std::hypot(p.x() - fP0.x(), p.y() - fP0.y()) < 3) return true;
    const bool first = !fMoved, free = e.mods & kAlt;
    fMoved = true;
    const double b = beatAt(p.x());
    if (fRangeG != 1) {  // an edge or a corner: only the frame changes. Shift = off the grid, Alt = both sides, as on the handles
      ArrangeScreen::Range r = fS->range;
      const double q = std::max(0.0, edgeBeat((fRangeG & 2 ? fRange0.a : fRange0.b) + b - fB0, e.mods & kShift, r.top, r.bottom)), least = 1 / 16.0;
      if (fRangeG & 2) { r.a = std::min(q, fRange0.b - least); r.b = free ? std::max(r.a + least, fRange0.b + fRange0.a - r.a) : fRange0.b; }
      if (fRangeG & 4) { r.b = std::max(q, fRange0.a + least); r.a = free ? std::clamp(fRange0.a + fRange0.b - r.b, 0.0, r.b - least) : fRange0.a; }
      if (fRangeG & 8 && p.y() < fS->rangeRect().bottom() - 4) r.top = rowKey(p.y(), true);
      if (fRangeG & 16 && p.y() > fS->rangeRect().top() + 4) r.bottom = rowKey(p.y(), false);
      fS->setRange(r, true);
      return true;
    }
    if (fS->rangeNarrow()) {  // the cutting line
      ArrangeScreen::Range r = fS->range;
      r.a = std::max(0.0, fS->snapBeat(fRangeAt + (b - fB0), free));
      r.b = r.a + 1 / 16.0;
      fS->setRange(r, true);
      return true;
    }
    // curves alone, up or down: they move as they are (sideways, or with Cmd or Shift, the piece goes somewhere else)
    if (first && fS->more.empty() && !(e.mods & (kShift | kPrimary)) && std::fabs(p.y() - fP0.y()) > std::fabs(p.x() - fP0.x()) && fS->box()->curvesOnly()) {
      fRangeG = 0;
      fS->box()->lift(e, fP0, p);
      return true;
    }
    if (first) fRangeData = fS->fSong->copyRanges(fS->rangeSels());
    const double was = fRangeAt;
    const int wasDt = fRangeDt;
    const bool wasCopy = fRangeCopy;
    const double lo = [&] { double a = 0, z = 0; return fS->rangeSpan(a, z) ? a : 0; }();
    if (fRangeRip) rangeLine(fRangeAt);
    double to = std::max(fS->range.a - lo, fS->snapBeat(fS->range.a + (b - fB0), free));  // the first of them stays in the song
    int d = 0;
    fRangeCopy = (e.mods & kPrimary) && !(e.mods & kShift);
    fRangeRip = e.mods & kShift;
    if (fRangeRip) rangeLine(to);
    // tracks down or up, as far as every clip lands on a track of its kind
    const int row = fS->trackAtY(p.y() + fS->fV.y0);
    if (row >= 0 && fRow0 >= 0 && row != fRow0)
      for (int t = std::min(row, fRow0) + (row > fRow0 ? 1 : 0); t < std::max(row, fRow0) + (row > fRow0 ? 1 : 0); ++t)
        if (!fS->fSong->tracks[t].hidden && !fS->fSong->tracks[t].bus) d += row > fRow0 ? 1 : -1;
    if (fRangeRip || !std::all_of(fRangeData.begin(), fRangeData.end(), [&](const song::RangeData& q) { return fS->fSong->rangeFits(q, d); })) d = 0;
    if (first || to != was || d != wasDt || fRangeCopy != wasCopy) {
      ghostRedraw();
      fRangeAt = to;
      fRangeDt = d;
      ghostRedraw();
    }
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    const int g = fRangeG;
    if (g == 1 && fMoved) ghostRedraw();
    const double at = fRangeAt;
    const int dt = fRangeDt;
    fRangeG = 0;
    fRangeDt = 0;
    fRangeData.clear();
    if (!fMoved) return true;  // a click inside changes nothing
    if (g != 1) return true;
    if (fS->rangeNarrow()) { fS->rangeCut(); return true; }
    if (!fRangeRip) { fS->rangeMove(at, dt, fRangeCopy); return true; }
    rangeLine(at);
    // it goes in front of what starts at the place it was dropped on
    fS->rangeRipple(at > fS->range.a ? at + (fS->range.b - fS->range.a) : at);
    return true;
  }
  return false;
}

void ArrTimeline::paintRange(SkCanvas* c, const Ctx& x) {
  const SkColor a = x.th.accent;
  const std::vector<ArrangeScreen::Range> all = fS->ranges();
  for (const ArrangeScreen::Range& q : all) {
    const SkRect r = fS->rangeRect(q);
    if (r.isEmpty()) continue;
    const bool active = &q == &all.back();
    if (active && fS->rangeNarrow()) {
      c->drawRect(SkRect::MakeXYWH(r.left() - 1, r.top(), 2, r.height()), fillP(a));
      c->drawRect(SkRect::MakeXYWH(r.left() + 3, std::max(r.top(), 0.f) + 2, 64, 14), fillP(0xd0101216));  // readable on any clip
      textAt(c, x, "Cutting line", r.left() + 7, std::max(r.top(), 0.f) + 12.5f, 10, SK_ColorWHITE);
      return;
    }
    RangeBox::block(c, x, r, measureText(*fS->fSong, q.a, q.b), active, active && (fS->box()->held() || fS->box()->shown()));
  }
  if (fRangeG != 1 || !fMoved) {
    fS->box()->draw(c, x);
    return;
  }
  // in the hand: its clips where they would land
  for (const ArrangeScreen::Range& q : all) {
    if (fRangeRip && &q != &all.back()) continue;  // only the one in the hand closes up
    const SkRect r = fS->rangeRect(q), g = ghostRect(q);
    if (r.isEmpty()) continue;
    c->save();
    c->clipRect(g);
    c->drawRect(g, fillP(withAlpha(pageC(0xff101216), 0.55f)));
    c->translate(g.left() - r.left(), g.top() - r.top());
    for (const ArrangeScreen::RowRef& w : fS->rangeRows(q)) {
      if (w.lane >= 0) continue;
      const auto& cl = fS->fSong->tracks[(size_t)w.track].clips;
      for (size_t i = 0; i < cl.size(); ++i)
        if (cl[i].start < q.b && cl[i].start + cl[i].len > q.a) drawClip(c, x, w.track, (int)i, fS->rowTop(w.track) - fS->fV.y0, fS->rowHeight(w.track));
    }
    c->restore();
    c->drawRect(g.makeInset(0.5f, 0.5f), lineP(fRangeCopy ? x.th.ok : a));
  }
}

}  // namespace fn::ui
