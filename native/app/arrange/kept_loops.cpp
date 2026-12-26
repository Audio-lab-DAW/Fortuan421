// See kept_loops.h.
#include "arrange/kept_loops.h"

#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/live_row.h"
#include "arrange/loop_hand.h"
#include "arrange/name_field.h"

namespace fn::ui {

namespace {
constexpr float kReachDown = 9, kOverLoop = 6;  // the pointer's reach below the edge; over the loop's band less, most of it is the band's
bool shownHere(const ArrangeScreen* A) {        // in Live the parts are what goes round
  double a, b;
  return A->song() && !A->song()->liveOn && !A->liveSpan(a, b);
}
}  // namespace

SkRect keptRect(const ArrangeScreen* A, int i) {
  const song::KeptLoop& k = A->song()->loops[(size_t)i];
  const ArrView& v = A->view();
  return SkRect::MakeLTRB(float((k.a - v.x0) * v.ppb), 0, float((k.b - v.x0) * v.ppb), kKeptH);
}

bool keptIsLoop(const ArrangeScreen* A, int i) {
  bool on = false;
  double a = 0, b = 0;
  return i >= 0 && A->loopNow(on, a, b) && A->song()->loopKept(a, b) >= 0 && std::fabs(A->song()->loops[(size_t)i].a - a) < 1e-6 && std::fabs(A->song()->loops[(size_t)i].b - b) < 1e-6;
}

int keptAt(const ArrangeScreen* A, SkPoint p) {
  if (!shownHere(A) || p.y() < 0 || p.y() >= kReachDown) return -1;
  const LoopSpan L = loopSpan(A, A->view().x0, A->view().ppb);
  if (LoopHand::edgeAt(L, p.x()) || (LoopHand::inBand(L, p.x()) && p.y() >= kOverLoop)) return -1;
  int at = -1;
  for (int i = 0; i < (int)A->song()->loops.size(); ++i) {
    const SkRect r = keptRect(A, i);
    if (p.x() >= r.left() - 2 && p.x() <= r.right() + 2 && (at < 0 || r.width() < keptRect(A, at).width())) at = i;  // the shortest: a long one shows beside it
  }
  return at;
}

void drawKept(SkCanvas* c, const ArrRuler* v, const ArrangeScreen* A, const std::string& hot) {
  if (!shownHere(A)) return;
  const SkRect in = c->getLocalClipBounds();
  const float px = 1 / v->pixelScale();
  for (int i = 0; i < (int)A->song()->loops.size(); ++i) {
    SkRect r = keptRect(A, i);
    if (r.right() < in.left() - 1 || r.left() > in.right() + 1) continue;
    r.fLeft = LinePos::snap(v, r.left());
    r.fRight = std::max(r.left() + 2, LinePos::snap(v, r.right()));
    const float w = std::max(px, std::round(v->pixelScale()) / v->pixelScale());
    SkPaint p = fillP(withAlpha(loopCol(), A->song()->loops[(size_t)i].id == hot ? 1.f : 0.62f));
    p.setAntiAlias(false);
    c->drawRect(SkRect::MakeLTRB(r.left(), 0, r.right(), w), p);
    c->drawRect(SkRect::MakeLTRB(r.left(), w, r.left() + w, r.bottom()), p);
    c->drawRect(SkRect::MakeLTRB(r.right() - w, w, r.right(), r.bottom()), p);
  }
}

void drawKeptName(SkCanvas* c, const Ctx& x, const ArrangeScreen* A, const std::string& hot) {
  const int i = hot.empty() || !shownHere(A) ? -1 : A->song()->loopById(hot);
  if (i < 0) return;
  const SkFont f = x.text.inter(500, 10.5f);
  std::string s = A->song()->loops[(size_t)i].name;
  if (utf8::width(f, s) > 180) { while (!s.empty() && utf8::width(f, s + "…") > 180) utf8::pop(s); s += "…"; }
  const float left = std::max(0.f, keptRect(A, i).left()), h = ArrRuler::kRowA - 1;
  const SkRect q = SkRect::MakeXYWH(left, 0, utf8::width(f, s) + 12, h);
  c->drawRect(q, fillP(mix(loopCol(), SK_ColorBLACK, 0.26f)));  // dark in every theme, as its writing is light
  utf8::draw(c, s, q.left() + 6, 11.2f, f, fillP(mix(loopHi(true), SK_ColorWHITE, 0.6f)));
}

// ---- the hand

void KeptHand::hover(ArrRuler* r, const ArrangeScreen* A, int i) {
  const std::string to = i < 0 ? "" : A->song()->loops[(size_t)i].id;
  if (to == hot) return;
  hot = to;
  r->invalidate(SkRect::MakeLTRB(r->area().left(), 0, r->area().right(), ArrRuler::kRowA));
}

void KeptHand::down(const ArrangeScreen* A, SkPoint p, bool names) {
  const int i = names ? -1 : keptAt(A, p);
  fDown = i < 0 || keptIsLoop(A, i) ? "" : A->song()->loops[(size_t)i].id;
  fNames = names;
}

bool KeptHand::up(ArrangeScreen* A, bool moved) {
  const std::string id = std::move(fDown);
  const bool names = fNames;
  fDown.clear();
  fNames = false;
  if (moved || (id.empty() && !names)) return false;
  if (names) A->nameLoop(); else A->loopKept(id);
  return true;
}

// ---- what is done to them

void ArrangeScreen::loopKept(const std::string& id) {
  const int i = fSong ? fSong->loopById(id) : -1;
  if (i < 0) return;
  loopTo(true, fSong->loops[(size_t)i].a, fSong->loops[(size_t)i].b);
}

void ArrangeScreen::nameLoop() {
  bool on = false;
  double a = 0, b = 0;
  if (!fSong || !loopNow(on, a, b) || b <= a || fSong->liveOn) { if (window()) window()->notify("Set the loop first", 0); return; }
  const int i = fSong->loopKept(a, b);
  nameKept(i < 0 ? "" : fSong->loops[(size_t)i].id, a, b);
}

void ArrangeScreen::renameKept(const std::string& id) {
  if (const int i = fSong ? fSong->loopById(id) : -1; i >= 0) nameKept(id, fSong->loops[(size_t)i].a, fSong->loops[(size_t)i].b);
}

// the field at the loop's start; no id = a new one is kept
void ArrangeScreen::nameKept(const std::string& id, double a, double b) {
  if (!fSong || !window()) return;
  endNameEdit();
  constexpr float kWide = 130;
  const int i = fSong->loopById(id);
  const std::string own = i < 0 ? fSong->nextLoopName() : fSong->loops[(size_t)i].name;
  auto field = std::make_unique<NameField>(own, "Loop name", kWide, [this, id, a, b, own](bool keep) {
    NameField* f = static_cast<NameField*>(fNameField);
    fNameField = nullptr;
    if (!f) return;
    const std::string v = f->value().empty() ? own : f->value();
    if (f->window()) f->window()->closeLayer(f);
    if (!keep || !fSong) return;
    if (id.empty() ? !fSong->addLoop(v, a, b).empty() : fSong->setKeptLoop(id, v)) edited(false);
  });
  field->height(20);
  const SkRect w = fRuler->winRect();
  const float x = std::clamp(float((a - fV.x0) * fV.ppb), 0.f, std::max(0.f, w.width() - kWide - 4));
  fNameField = window()->openLayer(std::move(field), {w.left() + x, w.top()}, false, false);
  fNameField->focus();
  static_cast<NameField*>(fNameField)->selectAll();
}

void ArrangeScreen::keptMenu(const std::string& id, SkPoint at) {
  const int i = fSong ? fSong->loopById(id) : -1;
  if (i < 0 || !window()) return;
  std::vector<MenuItem> v;
  v.push_back({fSong->loops[(size_t)i].name});
  v.back().head = true;
  v.push_back({"Loop it", [this, id] { loopKept(id); }});
  v.push_back({"Rename…", [this, id] { renameKept(id); }});
  v.push_back({"Make section", [this, id] {
    if (!fSong || fSong->sectionFromLoop(id) < 0) return;
    needSectionRow();
    edited(false);
  }});
  v.push_back({"-"});
  v.push_back({"Remove", [this, id] { if (fSong && fSong->removeLoop(id)) edited(false); }});
  v.back().danger = true;
  openMenu(*window(), std::move(v), at);
}

}  // namespace fn::ui
