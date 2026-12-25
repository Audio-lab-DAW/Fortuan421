// Fortuan Native: several clips edited together in the note editor (Ilja's picks M1 and M2, 23 Dec 2026).
//   The window       one canvas shows the notes of all of them, each in its clip's colour; every clip has a tab (ClipTabs).
//   The arrangement  each clip is edited inside its own clip: a canvas for each, above each other (ArrangeScreen::picFollow
//                    brings their tracks together), the time lined up, with one bar at the foot of the lowest one.
// The notes of all clips stand in one list (PianoRoll::notes, Note::part), so one selection and every tool serve them all.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "include/core/SkRRect.h"
#include "pianoroll/clip_tabs.h"
#include "pianoroll/note_bars.h"
#include "pianoroll/pic_look.h"
#include "pianoroll/select_box.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
void setAbs(View* v, float l, float t, float w, float h) {
  YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(v->node(), YGEdgeLeft, l);
  YGNodeStyleSetPosition(v->node(), YGEdgeTop, t);
  v->width(w);
  v->height(h);
}
bool same(const std::vector<pr::Note>& a, const std::vector<pr::Note>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    const pr::Note &x = a[i], &y = b[i];
    if (x.p != y.p || x.m != y.m || std::fabs(x.s - y.s) > 1e-6 || std::fabs(x.l - y.l) > 1e-6 || std::fabs(x.v - y.v) > 1e-5 || std::fabs(x.qo - y.qo) > 1e-6 || std::fabs(x.ql - y.ql) > 1e-6) return false;
    for (const char* k : {"nex", "ch", "rt", "cd"}) if (!fm::equal(x.raw.get(k), y.raw.get(k))) return false;
  }
  return true;
}
}  // namespace

// =====================================================================================================================
// which clips

const PianoRoll::Part& PianoRoll::partAt(int i) const {
  static const Part none;
  return parts.empty() ? none : parts[i >= 0 && i < (int)parts.size() ? (size_t)i : 0];
}

std::vector<std::string> PianoRoll::partIds() const {
  std::vector<std::string> r;
  for (const Part& p : parts) r.push_back(p.clipId);
  return r;
}

bool PianoRoll::edits(const std::string& id) const {
  return id == clipId || std::any_of(parts.begin(), parts.end(), [&](const Part& p) { return p.clipId == id; });
}

bool PianoRoll::fits(const std::string& id) const {
  const song::Song* S = fS->song();
  int t, c;
  return S && !slotClip && !id.empty() && S->findClip(id, t, c) && S->tracks[(size_t)t].clips[(size_t)c].midi && !(inClip && S->tracks[(size_t)t].hidden) && !S->clipValue(id).get("steps").isObj();
}

bool PianoRoll::canTab(const std::string& id) const { return isOpen() && !stepClip && !edits(id) && fits(id); }

std::vector<std::string> PianoRoll::joinable(const std::vector<std::string>& ids, bool say) const {
  std::vector<std::string> r;
  const song::Song* S = fS->song();
  if (ids.empty() || !S) return r;
  r.push_back(ids[0]);
  if (!fits(ids[0])) return r;
  bool more = false;
  for (const std::string& id : ids) {
    if (!fits(id)) continue;
    const std::vector<std::string> chain = S->chainOf(id);  // repeats are one clip, linked copies share their notes
    const std::string link = S->anyClip(id)->link;
    const bool in = std::any_of(r.begin(), r.end(), [&](const std::string& k) {
      return k == id || std::find(chain.begin(), chain.end(), k) != chain.end() || (!link.empty() && S->anyClip(k)->link == link);
    });
    if (in) continue;
    if ((int)r.size() >= kMostParts) { more = true; break; }
    r.push_back(id);
  }
  if (more && say && fS->window()) fS->window()->notify("The note editor opens up to " + std::to_string(kMostParts) + " clips together. The first ones are open.", 0);
  return r;
}

void PianoRoll::setParts(const std::vector<std::string>& ids) {
  if (ids.empty()) { close(); return; }
  closeSing();
  struct Was { std::string clip; double s; int p; };
  std::vector<Was> picked;
  for (int i : selected()) { const pr::Note& n = notes[(size_t)i]; picked.push_back({partAt(n.part).clipId, n.s - partAt(n.part).shift, n.p}); }
  const std::string target = partAt(into).clipId;
  const double seen = fCanvas->x0 + songOff();
  const bool first = ids[0] != clipId;
  const std::vector<std::string> had = partIds();
  clipId = ids[0];
  ghost.clear();
  for (const std::string& id : ids) behind.erase(id);
  loadParts(ids);
  into = 0;
  for (size_t i = 0; i < parts.size(); ++i) if (parts[i].clipId == target) into = (int)i;
  for (size_t i = 0; i < notes.size(); ++i)
    for (const Was& w : picked)
      if (notes[i].p == w.p && partAt(notes[i].part).clipId == w.clip && std::fabs(notes[i].s - partAt(notes[i].part).shift - w.s) < 1e-6) { sel[i] = 1; break; }
  fCanvas->x0 = seen - songOff();
  useCanvases();
  refreshBar();
  if (first) fS->selectTrack(track);
  if (inClip) {
    fS->select(partIds(), false);
    if (window()) window()->layoutNow();
    rowFollow();
    for (PrCanvas* c : canvases()) c->needFit = true;
  }
  place();
  fCanvas->foldCalc();
  if (!inClip) {  // the notes that came along are in view
    if (window()) window()->layoutNow();
    const SkRect in = SkRect::MakeLTRB(fCanvas->KEYW, PrCanvas::RUL, fCanvas->bounds().width(), fCanvas->gridBottom());
    const auto isNew = [&](const pr::Note& n) { return std::find(had.begin(), had.end(), partAt(n.part).clipId) == had.end(); };
    if (std::any_of(notes.begin(), notes.end(), [&](const pr::Note& n) { return isNew(n) && !in.contains(fCanvas->noteBox(n)); })) fCanvas->fit();
  }
  fCanvas->invalidate();
  drawAll();
  fS->timeline()->invalidate();
  notesChanged();
}

void PianoRoll::joinClip(const std::string& id) {
  if (!isOpen()) return;
  std::vector<std::string> ids = partIds();
  if (const auto at = std::find(ids.begin(), ids.end(), id); at != ids.end()) {
    if (ids.size() < 2) return;  // the last one stays
    ids.erase(at);
    setParts(ids);
    if (!inClip) { behind.insert(id); refreshBar(); place(); fCanvas->invalidate(); }
    return;
  }
  if (!canTab(id)) return;
  const size_t had = ids.size();
  ids.push_back(id);
  ids = joinable(ids, had >= (size_t)kMostParts);
  if (ids.size() > had) setParts(ids);
  else if (had < (size_t)kMostParts && window()) window()->notify("That clip has the same notes as one that is open: a change there changes both.", 0);
}

void PianoRoll::onlyClip(const std::string& id) {
  const std::vector<std::string> was = partIds();
  if (was.size() == 1 && was[0] == id) return;
  if (!fits(id)) return;
  setParts({id});
  if (!inClip) for (const std::string& k : was) if (k != id) behind.insert(k);
  refreshBar();
  place();
  fCanvas->invalidate();
}

void PianoRoll::addTab(const std::string& id) {
  if (inClip || !canTab(id)) return;
  if (!behind.erase(id)) behind.insert(id);
  refreshBar();
  fCanvas->foldCalc();
  fCanvas->invalidate();
}

void PianoRoll::dropTab(const std::string& id) {
  if (edits(id)) joinClip(id);
  if (edits(id)) return;
  behind.erase(id);
  if (song::Song* S = fS->song()) if (int t, c; S->findClip(id, t, c)) ghostTracks.erase(S->tracks[(size_t)t].id);  // it came with the Ghosts menu
  refreshBar();
  place();
  fCanvas->invalidate();
}

std::vector<PianoRoll::Tab> PianoRoll::tabs() const {
  std::vector<Tab> r;
  const song::Song* S = fS->song();
  if (!S || clipId.empty() || slotClip) return r;
  for (const song::Track& t : S->tracks)
    for (const song::Clip& c : t.clips)
      if (const bool on = edits(c.id); on || ghosted(t.id, c)) r.push_back({c.id, c.name.empty() ? t.name : c.name, t.color, on});
  return r;
}

// =====================================================================================================================
// their notes

bool PianoRoll::writeParts(const char* label, bool live) {
  song::Song* S = fS->song();
  if (!live) S->endGesture();
  bool any = false;
  for (size_t i = 0; i < parts.size(); ++i) {
    std::vector<pr::Note> ns;
    for (const pr::Note& n : notes)
      if (n.part == (int)i) { ns.push_back(n); ns.back().s = std::max(0.0, n.s - parts[i].shift); }
    if (same(ns, S->clipNotes(parts[i].clipId))) continue;
    any |= S->setClipNotes(parts[i].clipId, std::move(ns), true, label);
  }
  if (!live) S->endGesture();
  return any;
}

void PianoRoll::followGroove() {  // notes just drawn or pasted in a clip with a groove (song/groove.h)
  song::Song* S = fS->song();
  if (!several()) { S->grooveNew(clipId, notes); return; }
  for (size_t i = 0; i < parts.size(); ++i) {
    std::vector<pr::Note> ns;
    std::vector<size_t> at;
    for (size_t k = 0; k < notes.size(); ++k) if (notes[k].part == (int)i) { ns.push_back(notes[k]); ns.back().s -= parts[i].shift; at.push_back(k); }
    S->grooveNew(parts[i].clipId, ns);
    for (size_t k = 0; k < at.size(); ++k) { notes[at[k]] = ns[k]; notes[at[k]].s += parts[i].shift; }
  }
}

std::pair<double, double> PianoRoll::span() const {
  if (parts.empty()) return {clipOff, clipOff + clipLen};
  double a = parts[0].from(), z = a + parts[0].len;
  for (const Part& p : parts) { a = std::min(a, p.from()); z = std::max(z, p.from() + p.len); }
  return {a, z};
}

const PianoRoll::Part& PianoRoll::selPart() const {
  int at = -1;
  for (size_t i = 0; i < notes.size() && i < sel.size(); ++i) {
    if (!sel[i]) continue;
    if (at >= 0 && at != notes[i].part) return partAt(0);
    at = notes[i].part;
  }
  return partAt(at);
}

std::string PianoRoll::partsText() const {
  const int n = selCount();
  return std::to_string(parts.size()) + " clips · " + (n ? std::to_string(n) + (n == 1 ? " note selected" : " notes selected") : "no notes selected");
}

// =====================================================================================================================
// in the arrangement: a canvas for each

std::pair<double, double> PrCanvas::shown() const {
  if (part < 0) return fR->span();
  return {own().from(), own().from() + own().len};
}

std::vector<PrCanvas*> PianoRoll::canvases() const {
  std::vector<PrCanvas*> r{fCanvas};
  if (inClip) for (size_t i = 0; i < fMore.size() && i + 1 < parts.size(); ++i) r.push_back(fMore[i]);
  return r;
}

PrCanvas* PianoRoll::canvasOf(const std::string& id) const {
  if (!inClip || !several()) return edits(id) ? fCanvas : nullptr;
  const std::vector<PrCanvas*> all = canvases();
  for (size_t i = 0; i < parts.size() && i < all.size(); ++i) if (parts[i].clipId == id) return all[i];
  return nullptr;
}

bool PianoRoll::dragging() const {
  for (const PrCanvas* c : canvases()) if (c->busy()) return true;
  return false;
}

void PianoRoll::drawAll() {
  const std::vector<PrCanvas*> all = canvases();
  if (all.size() < 2) return;
  for (PrCanvas* c : all) c->invalidate();
  fBar->invalidate();
}

void PianoRoll::shareRows(const PrCanvas* from) {
  if (!inClip || !several()) return;
  for (PrCanvas* c : canvases()) {
    if (c == from || c->own().track != from->own().track || (c->rowH == from->rowH && c->y0 == from->y0 && c->velH == from->velH)) continue;
    c->rowH = from->rowH;
    c->y0 = from->y0;
    c->velH = from->velH;
    c->invalidate();
  }
}

void PianoRoll::useCanvases() {
  const size_t n = inClip && several() ? parts.size() - 1 : 0;
  while (fMore.size() < n) {
    PrCanvas* c = add<PrCanvas>(this);
    c->setHidden(true);
    c->velH = fCanvas->velH;
    c->KEYW = fCanvas->KEYW;
    fMore.push_back(c);
  }
  fCanvas->part = n ? 0 : -1;
  if (!n && fCanvas->hidden() && !stepClip) fCanvas->setHidden(false);
  for (size_t i = 0; i < fMore.size(); ++i) {
    PrCanvas* c = fMore[i];
    const int part = i < n ? (int)i + 1 : -1;
    if (c->part != part) c->placedH = 0;
    c->part = part;
    if (part < 0) c->setHidden(true);
  }
  if (!n) { fCanvas->placedH = 0; return; }
  restack();
}

// Of two clips on one track the earlier one lies on top: it covers the keys of the later one, which are its own too
void PianoRoll::restack() {
  std::vector<PrCanvas*> c = canvases();
  std::stable_sort(c.begin(), c.end(), [](const PrCanvas* a, const PrCanvas* b) { return a->own().start > b->own().start; });
  std::vector<View*> order(c.begin(), c.end());
  for (const auto& k : children()) if (std::find(order.begin(), order.end(), k.get()) == order.end()) order.push_back(k.get());
  orderChildren(order);
}

SkRect PianoRoll::partBox(const Part& p) const {  // in the arrangement screen's space
  const SkRect ar = fS->winRect(), tl = fS->timeline()->winRect();
  const ArrView& v = fS->view();
  const float x = tl.left() - ar.left(), y = tl.top() - ar.top() + fS->rowTop(p.track) - v.y0;
  return SkRect::MakeLTRB(x + float((p.start - v.x0) * v.ppb), y, x + float((p.start + p.len - v.x0) * v.ppb), y + fS->rowHeight(p.track));
}

void PianoRoll::placeSeveral() {
  const SkRect ar = fS->winRect(), tl = fS->timeline()->winRect();
  const float tlL = tl.left() - ar.left(), tlR = tl.right() - ar.left(), tlT = tl.top() - ar.top(), bottom = tl.bottom() - ar.top(), KW = fCanvas->KEYW;
  const ArrView& v = fS->view();
  // the editor is the whole timeline with the keys' room at its left; empty places let the arrangement through (hitSelf)
  const float L = tlL - KW, T = std::max(0.f, tlT);
  YGNodeStyleSetPosition(node(), YGEdgeLeft, L);
  YGNodeStyleSetPosition(node(), YGEdgeTop, T);
  width(tlR - L);
  height(bottom - T);
  clips = true;
  setUnder(0);
  int low = 0;  // the lowest track holds the bar
  for (const Part& p : parts) low = std::max(low, p.track);
  const std::vector<PrCanvas*> all = canvases();
  const float zoom = fS->trackScale();
  float a = 1e9f, z = -1e9f, foot = bottom, keysLeft = L;
  for (size_t i = 0; i < all.size() && i < parts.size(); ++i) {
    PrCanvas* c = all[i];
    const SkRect b = partBox(parts[i]);
    // its keys stay in view as long as some of the clip does
    const float l = std::max(L, b.left() - KW), r = std::min(tlR, b.right());
    const float h = b.height() - (parts[i].track == low ? kClipBar : 0);
    const bool seen = r - l > KW + 24 && l < tlR - 24 && b.bottom() > T + 24 && b.top() < bottom - 24 && h > 60;
    if (c->hidden() == seen) c->setHidden(!seen);
    if (parts[i].track == low) { a = std::min(a, l + KW); z = std::max(z, r); foot = b.bottom(); }
    if (i == 0 && seen) keysLeft = l;
    if (!seen) continue;
    if (c->placedH > 0 && c->placedZoom > 0 && zoom != c->placedZoom) {  // the zoom changed the tracks: the keys by as much
      const float row = std::clamp(c->rowH * zoom / c->placedZoom, 4.f, c->maxRow());
      c->y0 = std::max(0.f, c->y0 * row / c->rowH);
      c->rowH = row;
    } else if (c->placedH > 0 && std::fabs(h - c->placedH) > 0.5f) c->y0 = std::max(0.f, c->y0 + (c->placedH - h) / 2);
    c->placedH = h;
    c->placedZoom = zoom;
    c->foot = 0;
    setAbs(c, l - L, b.top() - T, r - l, h);
    c->ppb = v.ppb;
    c->x0 = v.x0 - songOff() - (tlL - l - KW) / v.ppb;
    c->invalidate();
  }
  if (a >= z) { a = tlL; z = tlR; }  // its clips are out of view: the bar stays
  const float w = fBar->layClip(std::max(0.f, z - a), tlR - L), x = std::max(std::min(a, tlR - w), std::min(L, tlR - w));
  setAbs(fBar, x - L, std::clamp(foot, T + kClipBar, bottom) - kClipBar - T, w, kClipBar);
  setAbs(fSteps, 0, 0, 1, 1);
  setAbs(fSelBar, 0, 0, tlR - L, bottom - T);  // it follows the box of whichever clip was clicked last
  placeTrackBoxes(keysLeft + ar.left());
  relayout();
  invalidate();
}

// =====================================================================================================================
// the window's tabs

bool ClipTabs::sync() {
  std::vector<PianoRoll::Tab> now = fR->tabs();
  const bool differs = now.size() != fTabs.size() || !std::equal(now.begin(), now.end(), fTabs.begin(), [](const PianoRoll::Tab& a, const PianoRoll::Tab& b) {
    return a.clipId == b.clipId && a.name == b.name && a.color == b.color && a.edited == b.edited;
  });
  if (differs) { fTabs = std::move(now); fRects.clear(); invalidate(); }
  return fTabs.size() > 1;
}

int ClipTabs::at(SkPoint p) const {
  for (size_t i = 0; i < fRects.size(); ++i) if (fRects[i].contains(p.x(), p.y())) return (int)i;
  return -1;
}

void ClipTabs::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  constexpr float kGap = 4, kRest = 46;  // a tab without its name: the dot, the picture and the air around them
  const SkRect b = bounds();
  const SkFont f = x.text.inter(600, 11);
  const float n = (float)std::max<size_t>(1, fTabs.size());
  std::vector<float> w;
  float need = 0;
  for (const PianoRoll::Tab& t : fTabs) { w.push_back(std::min(170.f, std::ceil(utf8::width(f, t.name)) + kRest)); need += w.back() + kGap; }
  if (need > b.width() + kGap) {  // too many: the wide ones give way
    float most = 170;
    while (most > 30) {
      need = 0;
      for (float q : w) need += std::min(q, most) + kGap;
      if (need <= b.width() + kGap) break;
      most -= 1;
    }
    for (float& q : w) q = std::min(q, std::min(most, (b.width() + kGap) / n - kGap));
  }
  const SkColor ink = th.light ? th.ink : pageC(0xffe8ebf3), quiet = th.light ? th.lab : pageC(0xff98a0b0);
  fRects.clear();
  float l = 0;
  for (size_t i = 0; i < fTabs.size(); ++i) {
    const PianoRoll::Tab& t = fTabs[i];
    const SkRect r = SkRect::MakeXYWH(l, 0, w[i], b.height());
    fRects.push_back(r);
    l = r.right() + kGap;
    const SkColor line = th.light ? SK_ColorBLACK : SK_ColorWHITE;
    c->drawRoundRect(r.makeInset(0.5f, 0.5f), 6, 6, fillP(t.edited ? mix(t.color, th.panel, 0.34f) : withAlpha(line, 0.05f)));
    c->drawRoundRect(r.makeInset(0.5f, 0.5f), 6, 6, picStroke(t.edited ? withAlpha(t.color, 0.9f) : withAlpha(line, 0.12f), 1));
    c->drawCircle(r.left() + 11, r.centerY(), 3.5f, fillP(withAlpha(t.color, t.edited ? 1 : 0.6f)));
    picIcon(c, t.edited ? Ic::Pencil : Ic::Ghost, r.right() - 13, r.centerY(), t.edited ? ink : quiet);
    std::string s = t.name;
    const float room = r.width() - kRest + 1;
    if (utf8::width(f, s) > room) {
      while (!s.empty() && utf8::width(f, s + "…") > room) utf8::pop(s);
      s = s.empty() ? "" : s + "…";
    }
    utf8::draw(c, s, r.left() + 20, r.centerY() + 4, f, fillP(t.edited ? ink : quiet));
  }
  const std::string say = "Shift-click a tab to edit it too";
  const SkFont fs = x.text.inter(500, 10.5f);
  if (const float sw = utf8::width(fs, say); l + 14 + sw <= b.width()) utf8::draw(c, say, b.width() - sw - 4, b.centerY() + 4, fs, fillP(quiet));
}

bool ClipTabs::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind != PointerEvent::Down) return true;
  const int i = at(p);
  if (i < 0 || i >= (int)fTabs.size()) return true;
  const PianoRoll::Tab t = fTabs[(size_t)i];
  if (e.button == 1) {
    std::vector<MenuItem> m;
    MenuItem too{t.edited ? "Show it as a ghost" : "Edit it too", [this, t] { fR->joinClip(t.clipId); }}, only{"Edit only this clip", [this, t] { fR->onlyClip(t.clipId); }},
        away{"Take this tab away", [this, t] { fR->dropTab(t.clipId); }};
    too.disabled = t.edited && fR->parts.size() < 2;
    away.disabled = too.disabled;
    m.push_back(std::move(too));
    m.push_back(std::move(only));
    m.push_back({"-"});
    m.push_back(std::move(away));
    const SkRect w = winRect(), r = fRects[(size_t)i];
    openMenu(*window(), m, {w.left() + r.left(), w.top() + r.bottom() + 2});
    return true;
  }
  if (e.button != 0) return true;
  PianoRoll* R = fR;
  if (e.mods & kShift) R->joinClip(t.clipId);
  else R->onlyClip(t.clipId);
  R->canvas()->focus();
  return true;
}

std::string ClipTabs::hintAt(SkPoint p) const {
  const int i = at(p);
  if (i < 0 || i >= (int)fTabs.size()) return {};
  return fTabs[(size_t)i].name + " · Click: edit only this clip · Shift-click: " + (fTabs[(size_t)i].edited ? "show it as a ghost" : "edit it too") + " · Right-click: menu";
}

}  // namespace fn::ui
