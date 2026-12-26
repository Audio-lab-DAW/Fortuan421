// See places.h.
#include "arrange/places.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/live_row.h"
#include "arrange/loop_hand.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

namespace {
std::string barAt(const song::Song& s, double beat) {  // "5", inside a bar "5.2"
  const song::SigMap::Pos p = s.sigs.pos(beat + 1e-6);
  return p.in > 0.01 && p.len - p.in > 0.01 ? s.sigs.barBeat(beat + 1e-6) : std::to_string(p.bar + 1);
}
std::string count(const song::Song& s, double a, double b) {
  const double n = s.sigs.barsIn(a, b), whole = std::round(n);
  char t[32];
  if (std::fabs(n - whole) < 0.01 && whole >= 1) std::snprintf(t, sizeof t, "%d %s", (int)whole, whole == 1 ? "bar" : "bars");
  else std::snprintf(t, sizeof t, "%.1f bars", n);
  return t;
}
std::string clock(double sec) {
  const long v = std::lround(sec);
  char t[24];
  std::snprintf(t, sizeof t, "%ld:%02ld", v / 60, v % 60);
  return t;
}
double secs(const song::Song& s, double a, double b) { return s.tempo.on() ? s.tempo.span(a, b) : (b - a) * 60 / std::max(1.0, s.bpm); }
size_t letters(const std::string& s) { size_t n = 0; for (unsigned char ch : s) n += (ch & 0xC0) != 0x80; return n; }
}  // namespace

std::vector<Place> placesOf(const song::Song& s) {
  std::vector<Place> r;
  for (size_t i = 0; i < s.sections.size(); ++i) {
    const song::Section& q = s.sections[i];
    const double b = q.start + q.len;
    r.push_back({Place::Section, q.start, b, q.id, q.name, (int)i, q.color, barAt(s, q.start) + " to " + barAt(s, b), count(s, q.start, b), clock(secs(s, q.start, b))});
  }
  for (size_t i = 0; i < s.markers.size(); ++i) {
    const song::Marker& m = s.markers[i];
    r.push_back({Place::Marker, m.b, m.b, m.id, m.name, (int)i, m.color, barAt(s, m.b), "marker", clock(secs(s, 0, m.b))});
  }
  for (size_t i = 0; i < s.loops.size(); ++i) {
    const song::KeptLoop& k = s.loops[i];
    r.push_back({Place::Loop, k.a, k.b, k.id, k.name, (int)i, 0, barAt(s, k.a) + " to " + barAt(s, k.b), "loop", clock(secs(s, k.a, k.b))});
  }
  std::stable_sort(r.begin(), r.end(), [](const Place& x, const Place& y) { return x.a < y.a - 1e-9; });
  return r;
}

// ---- the rows, one view in the scroll box

class PlacesList::Rows : public View {
 public:
  explicit Rows(PlacesList* l) : fL(l) { cursor = Cursor::Point; height(std::max<size_t>(1, l->fRows.size()) * kRow); outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& th = x.th;
    const float W = bounds().width() - fL->barRoom();
    if (fL->fRows.empty()) { textAt(c, x, "No sections, markers or kept loops yet", 9, 16, 12, th.mut); return; }
    const SkRect in = c->getLocalClipBounds();
    SkFont nf = x.text.inter(400, 11);
    for (size_t i = 0; i < fL->fRows.size(); ++i) {
      const Place& p = fL->fRows[i];
      const SkRect r = SkRect::MakeXYWH(0, i * kRow, W, kRow);
      if (r.bottom() < in.top() || r.top() > in.bottom()) continue;
      const bool hot = (int)i == fL->fHot;
      if (hot) c->drawRRect(SkRRect::MakeRectXY(r, ctlCorner(5), ctlCorner(5)), fillP(th.accentFill));
      const float cy = r.centerY(), lx = 9;
      if (p.kind == Place::Section) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(lx, cy - 4, 8, 8), 1, 1), fillP(p.color));
      else if (p.kind == Place::Marker) {
        const SkPoint f[3] = {{lx, cy - 4}, {lx + 7, cy}, {lx, cy + 4}};
        c->drawPath(SkPath::Polygon({f, 3}, true), fillP(p.color));
      } else {
        SkPaint q = fillP(hot ? th.onAccent : loopCol());
        q.setAntiAlias(false);
        c->drawRect(SkRect::MakeXYWH(lx, cy - 3, 9, 1), q);
        c->drawRect(SkRect::MakeXYWH(lx, cy - 3, 1, 6), q);
        c->drawRect(SkRect::MakeXYWH(lx + 8, cy - 3, 1, 6), q);
      }
      const SkColor quiet = hot ? withAlpha(th.onAccent, 0.85f) : th.mut;
      float right = W - 9;
      auto col = [&](const std::string& s, float w) {
        utf8::draw(c, s, right - utf8::width(nf, s), cy + 4, nf, fillP(quiet));
        right -= w + kGap;
      };
      col(p.time, fL->fTimeW);
      col(p.what, fL->fWhatW);
      col(p.bars, fL->fBarsW);
      textAt(c, x, cutTo(x, p.name, 12, right - 26), 26, cy + 4, 12, hot ? th.onAccent : th.ink);
    }
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    const int i = fL->fRows.empty() || p.y() < 0 ? -1 : (int)(p.y() / kRow);
    const int at = i < (int)fL->fRows.size() ? i : -1;
    if (e.kind == PointerEvent::Move) { fL->setHot(at, false); return false; }
    if (e.kind == PointerEvent::Leave) { fL->setHot(-1, false); return false; }
    if (e.kind == PointerEvent::Down && e.button == 1 && at >= 0) fL->menu(at, {winRect().left() + p.x(), winRect().top() + p.y()});
    if (e.kind == PointerEvent::Up && e.button == 0 && at >= 0) fL->go(at);
    return true;
  }
  static constexpr float kGap = 14;

 private:
  PlacesList* fL;
};

PlacesList::PlacesList(ArrangeScreen* s) : fS(s) {
  if (s->song()) fRows = placesOf(*s->song());
  size_t name = 8, bars = 1, what = 1, time = 1;
  for (const Place& p : fRows) {
    name = std::max(name, letters(p.name));
    bars = std::max(bars, letters(p.bars));
    what = std::max(what, letters(p.what));
    time = std::max(time, letters(p.time));
  }
  fBarsW = bars * 6.2f;
  fWhatW = what * 6.2f;
  fTimeW = time * 6.2f;
  outset = 12;
  movable = false;
  width(fRows.empty() ? 260 : 2 * kPad + 35 + std::min<size_t>(name, 28) * 6.8f + fBarsW + fWhatW + fTimeW + 3 * Rows::kGap + barRoom());
  height(2 * kPad + std::clamp<size_t>(fRows.size(), 1, kMost) * kRow);
  padding(kPad);
  fScroll = add<ScrollView>();
  fScroll->grow();
  fList = fScroll->content()->add<Rows>(this);
}

void PlacesList::paint(SkCanvas* c, const Ctx& x) {  // the face of the app's menus
  const Theme& t = x.th;
  const SkRect r = bounds();
  const float rad = t.flat ? t.radiusL : t.radiusL + 2;
  for (int i = 3; i >= 1; --i)
    c->drawRRect(SkRRect::MakeRectXY(r.makeOffset(0, 2.f + i).makeOutset(i * 1.5f, i * 1.5f), rad + i * 1.5f, rad + i * 1.5f), fillP(withAlpha(SK_ColorBLACK, t.light ? 0.055f : 0.12f)));
  c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fillP(t.flat ? t.strip : mix(t.panel2, t.glass, 0.5f)));
  SkPaint e = lineP(t.flat ? t.tipEdge : withAlpha(t.ink, t.light ? 0.18f : 0.12f));
  e.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), rad, rad), e);
}

SkRect PlacesList::rowRect(int i) const {
  const SkRect w = fList->winRect();
  return SkRect::MakeXYWH(w.left(), w.top() + i * kRow, w.width(), kRow);
}

void PlacesList::setHot(int i, bool show) {
  if (show && i >= 0) {  // the arrow keys take the list along
    const float y = i * kRow, h = fScroll->bounds().height();
    if (y < fScroll->offset()) fScroll->scrollTo(y);
    else if (y + kRow > fScroll->offset() + h) fScroll->scrollTo(y + kRow - h);
  }
  if (i == fHot) return;
  fHot = i;
  fList->invalidate();
}

bool PlacesList::key(const KeyEvent& e) {
  if (!e.down) return true;
  const int n = (int)fRows.size();
  if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
  if (n && e.key == Key::Down) setHot(fHot < 0 ? 0 : (fHot + 1) % n, true);
  if (n && e.key == Key::Up) setHot(fHot < 0 ? n - 1 : (fHot + n - 1) % n, true);
  if (e.key == Key::Enter && fHot >= 0) go(fHot);
  return true;
}

void PlacesList::go(int i) {
  const Place p = fRows[(size_t)i];
  ArrangeScreen* A = fS;
  window()->closeLayer(this);
  A->goPlace(p);
}

void PlacesList::menu(int i, SkPoint at) {
  const Place p = fRows[(size_t)i];
  ArrangeScreen* A = fS;
  window()->closeLayer(this);
  if (p.kind == Place::Section) A->sectionMenu(p.i, p.a, at);
  else if (p.kind == Place::Marker) A->markerMenu(p.id, at);
  else A->keptMenu(p.id, at);
}

// ---- the screen's part

void ArrangeScreen::goPlace(const Place& p) {
  if (!fSong) return;
  if (p.kind == Place::Loop) loopKept(p.id);
  locate(p.a);
  const double x = (p.a - fV.x0) * fV.ppb;
  if (x < 0 || x > timelineWidth() - 8) jumpToPlayhead();
}

void ArrangeScreen::openPlaces() {
  if (!fSong || !window()) return;
  const SkRect w = fCorner->winRect(), r = fRuler->winRect();
  const SkRect b = fCorner->button(3).makeOffset(w.left(), w.top());
  auto list = std::make_unique<PlacesList>(this);
  View* v = window()->openLayer(std::move(list), {b.left(), std::max(b.bottom() + 2, r.bottom())});  // scrolled up, the button is out of sight
  v->focus();
}

}  // namespace fn::ui
