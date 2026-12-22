// Fortuan Native: the Presets window that follows the Push (see push_list.h).
#include "ctl/push_list.h"

#include <algorithm>

#include "ctl/hub.h"
#include "ctl/push1.h"
#include "core/safe_text.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkRRect.h"

namespace fn::ctl {

using ui::Label;
using ui::View;

// ================================================================ one list
PushListColumn::PushListColumn(Hub& hub, int level) : fHub(hub), fLevel(level) {
  clips = true;
  grow().height(kTop + 14 * kRow);
}

void PushListColumn::sync() {
  Push1* p = fHub.push();
  if (!p || p->listKind() < 0) return;
  const auto& at = p->listAt();
  CList l = fHub.model().browse(p->listKind(), fLevel, {at[0], at[1], at[2]});
  const bool moved = at[fLevel] != fSel || l.items != fItems;
  fTitle = l.title;
  fItems = std::move(l.items);
  fColors = std::move(l.colors);
  fSel = at[fLevel];
  fActive = p->listLevel() == fLevel;
  if (moved) {  // the picked row stays in view
    const float room = 14 * kRow, y = fSel * kRow;
    if (y < fOff) fOff = y;
    if (y + kRow > fOff + room) fOff = y + kRow - room;
  }
  clamp();
  invalidate();
}

void PushListColumn::clamp() { fOff = std::clamp(fOff, 0.f, std::max(0.f, (rows() - 14) * kRow)); }

void PushListColumn::paint(SkCanvas* c, const ui::Ctx& x) {
  SkFont f = x.text.ui();
  f.setSize(12);
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(x.th.mut);
  utf8::draw(c, fTitle, 8, 14, f, p);
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, kTop, bounds().width(), bounds().height()));
  for (int i = std::max(0, (int)(fOff / kRow)); i < rows(); i++) {
    const SkRect r = rowRect(i);
    if (r.top() >= bounds().height()) break;
    const bool on = i == fSel;
    if (on) {
      p.setColor(fActive ? x.th.accentFill : ui::withAlpha(x.th.accent, .3f));
      c->drawRRect(SkRRect::MakeRectXY(r.makeInset(2, 1), 4, 4), p);
    }
    float tx = 10;
    if (i < (int)fColors.size()) {
      p.setColor(SK_ColorBLACK | fColors[(size_t)i]);
      c->drawCircle(12, r.centerY(), 3.5f, p);
      tx = 22;
    }
    p.setColor(on && fActive ? x.th.onAccent : x.th.ink);
    c->save();
    c->clipRect(SkRect::MakeLTRB(0, r.top(), r.right() - 6, r.bottom()));
    utf8::draw(c, fItems[(size_t)i], tx, r.centerY() + 4, f, p);
    c->restore();
  }
  c->restore();
}

bool PushListColumn::pointer(const PointerEvent& e, SkPoint q) {
  if (e.kind != PointerEvent::Down) return e.kind == PointerEvent::Up;
  if (q.y() < kTop || e.button != 0) return false;
  const int i = (int)((q.y() - kTop + fOff) / kRow);
  Push1* p = fHub.push();
  if (i >= rows() || !p) return true;
  p->listPick(fLevel, i);
  if (e.clicks == 2) p->listUse();
  return true;
}

bool PushListColumn::scroll(const ScrollEvent& e, SkPoint) {
  fOff -= e.dy;
  clamp();
  invalidate();
  return true;
}

// ================================================================ the window
PushList::PushList(Hub& hub) : ui::Box(ui::Box::Panel, 10, true), fHub(hub) {
  width(kW).padding(12).gap(8);
  View* head = add<View>();
  head->row().alignItems(1).justify(3);
  fTitle = head->add<Label>("", 3, Label::Ink, 600);
  View* b = head->add<View>();
  b->row().gap(8);
  fUse = b->add<ui::Button>("Use", [this] { if (Push1* p = fHub.push()) p->listUse(); });
  fUse->tip = "The same as Select on the Push";
  b->add<ui::Button>("Cancel", [this] { if (Push1* p = fHub.push()) p->listLeave(); })->tip = "Back as it was (the same button again on the Push)";
  View* cols = add<View>();
  cols->row().gap(6);
  for (int i = 0; i < 3; i++) fCol[i] = cols->add<PushListColumn>(hub, i);
  sync();
}

void PushList::sync() {
  Push1* p = fHub.push();
  if (!p || p->listKind() < 0) return;
  static const char* titles[4] = {"Add a device", "Add an effect", "Presets", "Add a track"};
  fTitle->setText(titles[p->listKind()]);
  fUse->setText(p->listKind() == 2 ? "Use" : "Add");
  for (auto* c : fCol) c->sync();
}

bool PushList::key(const KeyEvent& e) {
  Push1* p = fHub.push();
  if (!p || (e.key != Key::Escape && e.key != Key::Enter)) return false;
  if (e.key == Key::Enter) p->listUse(); else p->listLeave();
  return true;
}

bool PushList::pointer(const PointerEvent& e, SkPoint) {
  if (e.kind == PointerEvent::Down) {
    fDrag = e.button == 0;
    fDown = {e.x, e.y};
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag && window()) {
    const SkRect r = winRect();
    window()->placeLayer(this, {r.left() + e.x - fDown.x(), r.top() + e.y - fDown.y()});
    fDown = {e.x, e.y};
    return true;
  }
  if (e.kind == PointerEvent::Up) fDrag = false;
  return e.kind == PointerEvent::Up;
}

}  // namespace fn::ctl
