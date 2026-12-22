// Fortuan Native (task W1-C): sections and markers on screen (see sections.h) and their menus. The song's side is
// song/arrange_time.cpp. A block drag only moves a line and a tint; the song changes once, on release.
#include "arrange/sections.h"

#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/swatches.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

namespace {
float labelW(const std::string& s) {  // a flag's width without a font at hand: close enough to hit and to clip
  size_t n = 0;
  for (unsigned char ch : s) n += (ch & 0xC0) != 0x80;
  return 12.f + std::min<size_t>(n, 24) * 6.2f;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------- the row

float ArrSectionRow::markH() const { return fS->song() && !fS->song()->markers.empty() ? kMarkH : 0; }

void ArrSectionRow::sync() {
  const float h = kSecH + markH();
  if (std::fabs(h - bounds().height()) > 0.5f) { height(h); relayout(); }
  invalidate();
}

SkRect ArrSectionRow::sectionRect(int i) const {
  const song::Section& s = fS->song()->sections[i];
  const ArrView& v = fS->view();
  return SkRect::MakeLTRB(float((s.start - v.x0) * v.ppb), markH() + 1, float((s.start + s.len - v.x0) * v.ppb), markH() + kSecH - 2);
}
SkRect ArrSectionRow::markerRect(int i) const {
  const song::Marker& m = fS->song()->markers[i];
  const ArrView& v = fS->view();
  return SkRect::MakeXYWH(float((m.b - v.x0) * v.ppb), 1, labelW(m.name), kMarkH - 2);
}

void ArrSectionRow::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const SkRect b = bounds();
  c->clipRect(b);
  c->drawRect(b, fillP(0xff16181b));
  song::Song* S = fS->song();
  const float mh = markH();
  if (S) {
    if (S->sections.empty()) textAt(c, x, "Double-click to add a section", 8, mh + 14, 10.5f, th.mut);
    for (size_t i = 0; i < S->sections.size(); ++i) {
      SkRect r = sectionRect((int)i);
      if (r.right() < 0 || r.left() > b.width()) continue;
      r.fRight -= 1;
      const bool held = fMoved && fG == G::Block && (int)i == fIdx;
      const SkColor col = S->sections[i].color;
      c->drawRRect(SkRRect::MakeRectXY(r, 3, 3), fillP(withAlpha(col, held ? 0.55f : 0.26f)));
      c->drawRect(SkRect::MakeLTRB(r.left(), r.top(), std::min(r.right(), r.left() + 3), r.bottom()), fillP(col));
      if (r.width() < 14) continue;
      c->save();
      c->clipRect(r.makeInset(2, 0));
      textAt(c, x, S->sections[i].name, std::max(r.left(), 0.f) + 8, r.bottom() - 5, 11, th.ink);  // the name stays in sight
      c->restore();
    }
    for (size_t i = 0; i < S->markers.size(); ++i) {
      const SkRect r = markerRect((int)i);
      if (r.right() < 0 || r.left() > b.width()) continue;
      c->drawRect(SkRect::MakeXYWH(r.left(), r.top(), 1.5f, b.height()), fillP(S->markers[i].color));
      SkPath flag;
      flag.moveTo(r.left(), r.top());
      flag.lineTo(r.left() + 7, r.top() + 3.5f);
      flag.lineTo(r.left(), r.top() + 7);
      flag.close();
      c->drawPath(flag, fillP(S->markers[i].color));
      c->save();
      c->clipRect(SkRect::MakeLTRB(r.left(), 0, i + 1 < S->markers.size() ? std::max(r.left() + 8, markerRect((int)i + 1).left() - 2) : b.width(), mh));
      textAt(c, x, S->markers[i].name, r.left() + 10, r.bottom() - 2, 10, th.lab);
      c->restore();
    }
    if (fS->dropBeat >= 0) c->drawRect(SkRect::MakeXYWH(float((fS->dropBeat - fS->view().x0) * fS->view().ppb) - 1, mh, 2, kSecH), fillP(th.accent));
  }
  c->drawLine(0, b.height() - 0.5f, b.width(), b.height() - 0.5f, lineP(0xff0f1113));
}

bool ArrSectionRow::scroll(const ScrollEvent& e, SkPoint p) { return fS->ruler()->scroll(e, p); }

int ArrSectionRow::sectionHit(SkPoint p, G* zone) const {
  const auto& L = fS->song()->sections;
  if (p.y() < markH()) return -1;
  for (int i = (int)L.size() - 1; i >= 0; --i) {
    const SkRect r = sectionRect(i);
    if (p.x() < r.left() || p.x() >= r.right()) continue;
    const float e = std::min(6.f, r.width() / 4);
    if (zone) *zone = p.x() < r.left() + e ? G::EdgeL : p.x() >= r.right() - e ? G::EdgeR : G::Block;
    return i;
  }
  return -1;
}
int ArrSectionRow::markerHit(SkPoint p) const {
  if (p.y() >= markH()) return -1;
  const auto& L = fS->song()->markers;
  for (int i = (int)L.size() - 1; i >= 0; --i) {
    const SkRect r = markerRect(i);
    if (p.x() >= r.left() - 3 && p.x() < r.right()) return i;
  }
  return -1;
}

double ArrSectionRow::dropAt(float px, bool copy) const {
  const song::Song* S = fS->song();
  const ArrView& v = fS->view();
  const double a = fA, z = fA + fLen, pb = v.x0 + px / v.ppb;
  if (pb >= a && pb < z) return copy ? z : -1;  // over itself: a copy goes right behind, a move does nothing
  double to = -1;
  const int over = S->sectionAt(pb);
  if (over >= 0 && over != fIdx) {  // before or after the section under the pointer, whichever edge is nearer
    const song::Section& s = S->sections[over];
    to = pb < s.start + s.len / 2 ? s.start : s.start + s.len;
  } else {  // an empty place: whole bars
    const double g = std::max(0.0, std::round((pb - fGrab) / 4) * 4);
    to = copy || g < a ? g : g + fLen;
  }
  if (to > a && to < z) to = pb < a ? a : z;
  if (!copy && (std::fabs(to - a) < 1e-9 || std::fabs(to - z) < 1e-9)) return -1;
  return to;
}

void ArrSectionRow::preview(double drop, bool copy) {
  if (drop == fS->dropBeat && copy == fS->dropCopy) return;
  ArrTimeline* t = fS->timeline();
  auto line = [&](double b) { if (b >= 0) t->invalidate(SkRect::MakeXYWH(t->xOf(b) - 3, 0, 6, t->bounds().height())); };
  line(fS->dropBeat);
  line(drop);
  fS->dropBeat = drop;
  fS->dropCopy = copy;
  invalidate();
}

bool ArrSectionRow::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fS->song();
  if (!S) return false;
  const ArrView& v = fS->view();
  const double b = v.x0 + p.x() / v.ppb;
  const SkPoint at{winRect().left() + p.x(), winRect().top() + p.y()};
  if (e.kind == PointerEvent::Down) {
    fMoved = false;
    fX0 = p.x();
    fG = G::None;
    const int m = markerHit(p);
    if (m >= 0) {
      fId = S->markers[m].id;
      if (e.button == 1) { fS->markerMenu(fId, at); return true; }
      if (e.clicks == 2) { fS->renameMarker(fId); return true; }
      fA = S->markers[m].b;
      fG = G::Marker;
      return true;
    }
    G zone = G::None;
    const int i = sectionHit(p, &zone);
    if (e.button == 1) { fS->sectionMenu(i, b, at); return true; }
    if (e.button != 0) return true;
    if (i < 0) {
      if (e.clicks == 2) { if (p.y() < markH()) fS->addMarkerAt(fS->snapBeat(b, e.mods & kShift)); else fS->addSectionAt(b); }
      else fS->locate(std::max(0.0, b));
      return true;
    }
    if (e.clicks == 2) { fS->renameSection(i); return true; }
    fIdx = i;
    fA = S->sections[i].start;
    fLen = S->sections[i].len;
    fGrab = b - fA;
    fG = zone == G::Block && (e.mods & kCtrl) ? G::Label : zone;
    fNext = -1;
    if (fG == G::EdgeL || fG == G::EdgeR) {  // the neighbour on that edge follows
      const double edge = fG == G::EdgeL ? fA : fA + fLen;
      for (size_t k = 0; k < S->sections.size(); ++k) {
        const song::Section& s = S->sections[k];
        if ((int)k == i || std::fabs((fG == G::EdgeL ? s.start + s.len : s.start) - edge) > 1e-6) continue;
        fNext = (int)k;
        fNextA = s.start;
        fNextLen = s.len;
      }
    }
    return true;
  }
  if (e.kind == PointerEvent::Move) {
    if (fG == G::None || !window() || window()->captured() != this) return false;
    if (!fMoved && std::fabs(p.x() - fX0) < 3) return true;
    const bool first = !fMoved, free = e.mods & kShift;
    fMoved = true;
    if (fG == G::Block) {
      if (first) { fS->dropA = fA; fS->dropB = fA + fLen; fS->timeline()->invalidate(); invalidate(); }
      const bool copy = e.mods & kAlt;
      preview(dropAt(p.x(), copy), copy);
      return true;
    }
    if (fG == G::Marker) {
      S->setMarker(fId, std::max(0.0, fS->snapBeat(b, free)), "", 0, true);
    } else if (fG == G::Label) {
      const double g = std::max(0.0, free ? b - fGrab : std::round((b - fGrab) / 4) * 4);
      S->setSections({{fIdx, g}}, "Move section label", true);
    } else {
      const double q = std::max(0.0, fS->snapBeat(b, free));
      std::vector<song::Song::SectionEdit> ed;
      if (fG == G::EdgeR) {
        double z = std::max(q, fA + 1);
        if (fNext >= 0) z = std::min(z, fNextA + fNextLen - 1);
        else for (const auto& s : S->sections) if (s.start >= fA + fLen - 1e-6) z = std::min(z, s.start);
        ed.push_back({fIdx, -1, z - fA});
        if (fNext >= 0) ed.push_back({fNext, z, fNextA + fNextLen - z});
      } else {
        double a = std::min(q, fA + fLen - 1);
        if (fNext >= 0) a = std::max(a, fNextA + 1);
        else for (int k = 0; k < (int)S->sections.size(); ++k) if (k != fIdx && S->sections[k].start + S->sections[k].len <= fA + 1e-6) a = std::max(a, S->sections[k].start + S->sections[k].len);
        ed.push_back({fIdx, a, fA + fLen - a});
        if (fNext >= 0) ed.push_back({fNext, -1, a - fNextA});
      }
      S->setSections(ed, "Section length", true);
    }
    invalidate();
    fS->ruler()->invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    const G g = fG;
    fG = G::None;
    if (g == G::None) return true;
    if (!fMoved) {
      if (g == G::Marker || g == G::Block || g == G::Label) fS->locate(fA);  // a click goes to its start
      return true;
    }
    fMoved = false;
    if (g == G::Block) {
      const double to = fS->dropBeat;
      const bool copy = fS->dropCopy;
      fS->dropBeat = fS->dropA = fS->dropB = -1;
      fS->timeline()->invalidate();
      invalidate();
      if (to >= 0 && S->moveBlock(fA, fA + fLen, to, copy)) fS->edited(true);
      return true;
    }
    S->endGesture();
    fS->edited(false);
    return true;
  }
  return false;
}

// ---------------------------------------------------------------------------------------------------- the screen's part

float ArrangeScreen::rowsAbove() const {
  float h = 0;
  for (View* r : {(View*)sectionRow, chordRow}) if (r && !r->hidden()) h += r->bounds().height();
  return h;
}

void ArrangeScreen::setSectionRow(bool on) {
  sectionRowOn = on;
  if (sectionRow->hidden() != on) { sectionRow->sync(); return; }
  sectionRow->setHidden(!on);
  fSectionSpacer->setHidden(!on);
  syncSectionRow();
  relayout();
  if (fCorner) fCorner->invalidate();
  if (fDockOn) fDock->dataChanged();
}

void ArrangeScreen::syncSectionRow() {
  if (!sectionRow) return;
  sectionRow->sync();
  fSectionSpacer->height(ArrSectionRow::kSecH + (fSong && !fSong->markers.empty() ? ArrSectionRow::kMarkH : 0));
}

// something was added to a row that is off: it comes on (and stays, as if the button was pressed)
void ArrangeScreen::needSectionRow() {
  if (sectionRowOn) return;
  if (onCommand) onCommand("view.sections");
  if (!sectionRowOn) setSectionRow(true);
}

void ArrangeScreen::addSectionAt(double beat) {
  if (!fSong || !window()) return;
  const double a = std::floor(std::max(0.0, beat) / 4 + 1e-6) * 4;
  const int in = fSong->sectionAt(a);
  if (in >= 0 && std::fabs(fSong->sections[in].start - a) < 1e-6) { window()->notify("A section starts here already", 0); return; }
  double z = a + 32;  // 8 bars, or up to the next section; inside a section: its rest
  if (in >= 0) z = fSong->sections[in].start + fSong->sections[in].len;
  else for (const song::Section& s : fSong->sections) if (s.start > a + 1e-6) z = std::min(z, s.start);
  askText(*window(), "New section", "Section " + std::to_string(fSong->sections.size() + 1), [this, a, z, in](const std::string& n) {
    if (!fSong || n.empty()) return;
    if (in >= 0 && in < (int)fSong->sections.size()) {  // the one it was cut from ends here; one undo step
      if (fSong->setSections({{in, -1, a - fSong->sections[in].start}}, "Add section")) fSong->amendNext();
    }
    if (fSong->addSection(n, a, z - a) < 0) return;
    needSectionRow();
    edited(false);
  });
}

void ArrangeScreen::renameSection(int i) {
  if (!fSong || i < 0 || i >= (int)fSong->sections.size()) return;
  askText(*window(), "Rename section", fSong->sections[i].name, [this, i](const std::string& n) {
    if (!n.empty() && fSong && fSong->setSections({{i, -1, 0, n}}, "Rename section")) edited(false);
  });
}

void ArrangeScreen::addMarkerAt(double beat) {
  if (!fSong || fSong->addMarker("", beat).empty()) return;
  needSectionRow();
  edited(false);
}

void ArrangeScreen::renameMarker(const std::string& id) {
  std::string cur;
  if (fSong) for (const song::Marker& m : fSong->markers) if (m.id == id) cur = m.name;
  if (cur.empty()) return;
  askText(*window(), "Rename marker", cur, [this, id](const std::string& n) {
    if (!n.empty() && fSong && fSong->setMarker(id, -1, n, 0)) edited(false);
  });
}

void ArrangeScreen::askInsertBars(double beat) {
  if (!fSong) return;
  const double at = std::round(std::max(0.0, beat) / 4) * 4;
  askText(*window(), "Insert how many bars at bar " + std::to_string((int)(at / 4) + 1) + "?", "4", [this, at](const std::string& t) {
    const int n = std::clamp(std::atoi(t.c_str()), 0, 999);
    if (n && fSong && fSong->editTime(0, at, at + n * 4)) edited(true);
  });
}

void ArrangeScreen::loopRange(double a, double b) {
  if (!fSong || b <= a) return;
  fSong->setLoop(true, a, b);
  fEngine->setLoop(true, a, b);
  edited(false);
}

void ArrangeScreen::sectionMenu(int i, double beat, SkPoint at) {
  if (!fSong) return;
  std::vector<MenuItem> items;
  auto add = [&](const char* l, std::function<void()> f, bool danger = false) { MenuItem m; m.label = l; m.run = std::move(f); m.danger = danger; items.push_back(std::move(m)); };
  if (i >= 0 && i < (int)fSong->sections.size()) {
    const song::Section s = fSong->sections[i];
    const double a = s.start, z = s.start + s.len;
    add("Rename…", [this, i] { renameSection(i); });
    add("Colour…", [this, i, at, c = s.color] {
      openSwatches(*window(), at, c, song::sectionColors(), [this, i](SkColor n) { if (fSong->setSections({{i, -1, 0, "", n}}, "Section colour")) edited(false); });
    });
    items.push_back({"-"});
    add("Play from here", [this, a] { play(a); });
    add("Loop this section", [this, a, z] { loopRange(a, z); });
    add("Select its clips", [this, a, z] {
      std::vector<std::string> ids;
      for (const song::Track& t : fSong->tracks) for (const song::Clip& c : t.clips) if (!t.hidden && c.start >= a - 1e-6 && c.start < z - 1e-6) ids.push_back(c.id);
      select(ids, false);
    });
    items.push_back({"-"});
    add("Duplicate with its music", [this, a, z] { if (fSong->editTime(2, a, z)) edited(true); });
    add("Remove the label (keep the music)", [this, i] { if (fSong->removeSection(i)) edited(false); });
    add("Delete with its music", [this, a, z] { if (fSong->editTime(1, a, z)) edited(true); }, true);
    items.push_back({"-"});
  }
  add("Add a section here…", [this, beat] { addSectionAt(beat); });
  add("Add a marker here", [this, beat] { addMarkerAt(snapBeat(beat, false)); });
  add("Insert bars here…", [this, beat] { askInsertBars(beat); });
  items.push_back({"-"});
  MenuItem sh;
  sh.label = "Show sections and markers";
  sh.check = true;
  sh.checked = sectionRowOn;
  sh.run = [this] { if (onCommand) onCommand("view.sections"); };
  items.push_back(std::move(sh));
  openMenu(*window(), std::move(items), at);
}

void ArrangeScreen::markerMenu(const std::string& id, SkPoint at) {
  const song::Marker* m = nullptr;
  if (fSong) for (const song::Marker& k : fSong->markers) if (k.id == id) m = &k;
  if (!m) return;
  std::vector<MenuItem> items;
  auto add = [&](const char* l, std::function<void()> f, bool danger = false) { MenuItem q; q.label = l; q.run = std::move(f); q.danger = danger; items.push_back(std::move(q)); };
  add("Rename…", [this, id] { renameMarker(id); });
  add("Colour…", [this, id, at, c = m->color] {
    openSwatches(*window(), at, c, song::sectionColors(), [this, id](SkColor n) { if (fSong->setMarker(id, -1, "", n)) edited(false); });
  });
  add("Play from here", [this, b = m->b] { play(b); });
  add("Delete marker", [this, id] { if (fSong->removeMarker(id)) edited(false); }, true);
  openMenu(*window(), std::move(items), at);
}

void ArrangeScreen::layOutScenes(double bars) {
  if (!fSong) return;
  double from = 0;
  const int n = fSong->layOutScenes(bars, &from);
  if (!n) { if (window()) window()->notify("No scene has a loop in it yet", 0); return; }
  fLaunch.backAll(fBeat);  // every track plays the song again
  needSectionRow();
  setMode(Mode::Arrangement);
  edited(true);
  if (!playing()) locate(from);
  fV.x0 = std::max(0.0, from - 4);
  viewChanged();
  if (window()) window()->notify(std::to_string(n) + (n == 1 ? " scene" : " scenes") + " laid out from bar " + std::to_string((int)(from / 4) + 1), 1);
}

}  // namespace fn::ui
