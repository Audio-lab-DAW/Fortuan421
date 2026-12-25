// Fortuan Native: a device's Remote Controls (the rail's button with the four small dials). They take the picture's place:
// pages of 8 dials, each turns one dial of this device, so its automation, modulators and undo are that dial's own.
#include <algorithm>

#include "devices/plug_face.h"
#include "devices/note_lengths.h"
#include "core/ui/flat.h"
#include "core/text.h"
#include "devices/panel.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "yoga/Yoga.h"

namespace fn::dev {
using namespace fn::ui;

namespace {
constexpr float kCell = 58;
constexpr size_t kMaxPages = 8;
const char* kPlus = "\xEF\xBC\x8B";

SkPaint dashes(SkColor col, float w) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  p.setColor(col);
  const SkScalar on[] = {4, 3};
  p.setPathEffect(SkDashPathEffect::Make(on, 0));
  return p;
}

// a dial nobody mapped yet
class FreeSlot : public View {
 public:
  FreeSlot(bool waiting) : fWaiting(waiting) {
    width(kCell).height(66);
    cursor = Cursor::Point;
    tip = "Free dial: click it, then click any dial of this device to map it";
  }
  std::function<void()> onClick;
  std::function<void(SkPoint)> onMenu;
  std::string describe() const override { return "free remote"; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkColor col = fWaiting ? x.th.accent : hovered() ? x.th.ink : x.th.mut;
    c->drawRRect(cornered(bounds().makeInset(2, 2), 6), dashes(withAlpha(col, fWaiting ? 1.f : 0.6f), 1));
    auto t = x.text.paragraph(fWaiting ? "Click a dial" : kPlus, fWaiting ? x.th.fs1 : x.th.fs3, col, bounds().width() - 10);
    t->paint(c, bounds().centerX() - t->getLongestLine() / 2, bounds().centerY() - t->getHeight() / 2);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down && e.button == 1) { if (onMenu) onMenu({e.x, e.y}); return true; }
    if (e.kind == PointerEvent::Up && e.button == 0 && bounds().contains(p.x(), p.y()) && onClick) onClick();
    return e.button == 0;
  }

 private:
  bool fWaiting;
};
}  // namespace

// lies over the device while a dial waits to be mapped: it takes the next click, so nothing turns by it
class DevicePanel::RemoteMap : public View {
 public:
  explicit RemoteMap(DevicePanel* p) : fP(p) {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(node(), YGEdgeLeft, 0);
    YGNodeStyleSetPosition(node(), YGEdgeTop, 0);
    YGNodeStyleSetPosition(node(), YGEdgeRight, 0);
    YGNodeStyleSetPosition(node(), YGEdgeBottom, 0);
    cursor = Cursor::Cross;
  }
  std::string describe() const override { return "map a remote"; }
  bool canFocus() const override { return true; }
  // the tabs and the remotes themselves stay usable
  bool hitSelf(SkPoint p) const override {
    const SkRect me = winRect();
    const SkPoint w{me.left() + p.x(), me.top() + p.y()};
    for (const View* v : {fP->fTabsBar, fP->fRc}) if (!v->hidden() && v->winRect().contains(w.x(), w.y())) return false;
    return true;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect me = winRect();
    each([&](const std::string&, SkRect r) {
      c->drawRRect(cornered(r.makeOffset(-me.left(), -me.top()).makeInset(1, 1), 5), dashes(x.th.accent, 1.5f));
    });
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind != PointerEvent::Down) return true;
    std::string got;
    if (e.button == 0) each([&](const std::string& k, SkRect r) { if (r.contains(e.x, e.y)) got = k; });
    DevicePanel* p = fP;
    const int slot = p->fRcMap;
    p->mapRemote(-1);
    if (!got.empty()) p->editRemotes([&](std::vector<RemotePage>& P) { P[(size_t)p->fRcPage].s[(size_t)slot] = got; });
    return true;
  }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Escape) return false;
    fP->mapRemote(-1);
    return true;
  }

 private:
  // the device's own dials and one-line sliders that show (window coordinates)
  void each(const std::function<void(const std::string&, SkRect)>& f) const {
    if (fP->fSide->hidden()) return;
    auto one = [&](const std::string& k, const View* d) {
      bool shown = true;
      for (const View* v = d; v && v != fP; v = v->parent()) shown = shown && !v->hidden();
      if (shown) f(k, d->winRect());
    };
    for (auto& [k, d] : fP->fDials) one(k, d);
    for (auto& [k, s] : fP->fSliders) one(k, s);
  }
  DevicePanel* fP;
};

Dial* DevicePanel::remoteDial(int slot) const { return slot >= 0 && slot < 8 && fRcOpen ? fRcDials[(size_t)slot] : nullptr; }

void DevicePanel::showRemotes(bool on) {
  if (!fRc || on == fRcOpen) return;
  fRcOpen = on;
  if (on) { fShowVis = true; buildRemotes(); }  // they stand where the picture is
  applyShown();
  updateLooks(false);
  fHost->setRemotesView(fS.id, fRcOpen, fRcPage);
}

void DevicePanel::setRemotePage(int i) {
  mapRemote(-1);
  fRcPage = i;
  fHost->setRemotesView(fS.id, fRcOpen, fRcPage);
  remotesLater();
}

// one undo step; the values of the device stay as they are
void DevicePanel::editRemotes(const std::function<void(std::vector<RemotePage>&)>& f) {
  auto P = remotes();
  f(P);
  fS.rc = std::move(P);
  remotesLater();
  emit("rc");
}

void DevicePanel::mapRemote(int slot) {
  const int was = fRcMap;
  fRcMap = slot == fRcMap ? -1 : slot;
  if (fRcMap == was) return;
  if (fRcMap >= 0) {
    if (!fShowPar) showParams(true);  // the dials to pick from
    if (!fRcOver) fRcOver = fBody->add<RemoteMap>(this);
    fRcOver->setHidden(false);
    fRcOver->focus();
  } else if (fRcOver) {
    fRcOver->setHidden(true);
  }
  fBody->invalidate();
  remotesLater();
}

void DevicePanel::buildRemotes() {
  fRcDials.fill(nullptr);
  fRc->clearChildren();
  fRc->width(kRemotesW).padding(5, 8).gap(5).alignItems(0);
  const auto pages = remotes();
  fRcPage = std::clamp(fRcPage, 0, (int)pages.size() - 1);
  const RemotePage& P = pages[(size_t)fRcPage];
  View* head = fRc->add<View>();
  head->row().alignItems(1).gap(2).width(222).height(22);  // the twin button stands to its right
  auto* name = head->add<Label>(P.name, 1, Label::Ink, 600);
  name->oneLine();
  name->grow(1).shrink(1);
  for (int i = 0; i < (int)pages.size(); ++i) {
    auto* b = head->add<Button>(std::to_string(i + 1), [this, i] { setRemotePage(i); });
    b->padding(1, 5).shrink(0);
    b->setOn(i == fRcPage);
    b->tip = pages[(size_t)i].name + ". Right-click to rename or remove it";
    b->onRightClick = [this, b, i] { const SkRect r = b->winRect(); remotePageMenu(i, {r.left(), r.bottom() + 2}); };
  }
  if (pages.size() < kMaxPages) {
    auto* plus = head->add<Button>(kPlus, [this] {
      mapRemote(-1);
      fRcPage = (int)remotes().size();
      fHost->setRemotesView(fS.id, fRcOpen, fRcPage);
      editRemotes([](std::vector<RemotePage>& g) { g.push_back({"Page " + std::to_string(g.size() + 1), {}}); });
    });
    plus->padding(1, 5).shrink(0);
    plus->tip = "Add a page of 8 dials";
  }
  for (int row = 0; row < 2; ++row) {
    auto* r = fRc->add<DialRow>();
    r->row().padding(3, 4).gap(2);
    for (int i = row * 4; i < row * 4 + 4; ++i) {
      const std::string& key = P.s[(size_t)i];
      const Dial* own = key.empty() ? nullptr : dial(key);
      const ParamDef* q = key.empty() ? nullptr : key.rfind("band.", 0) == 0 ? &eqBandParam(key) : fD.param(key);
      if (!q || fRcMap == i) {
        auto* f = r->add<FreeSlot>(fRcMap == i);
        f->onClick = [this, i] { mapRemote(i); };
        f->onMenu = [this, i](SkPoint at) { remoteMenu(i, at); };
        continue;
      }
      Dial* d = r->addDial(q->label, own && own->color ? own->color : fD.color, 32);
      d->width(kCell);
      d->defaultValue = (float)q->toNorm(q->def);
      d->bipolar = q->lo < 0 && q->hi > 0;
      d->format = [this, q, key, plug = fD.type == "vst3" && fS.s.count("key") ? fS.s.at("key") : ""](float t) {
        return plug.empty() ? key.rfind("band.", 0) == 0 ? q->format(q->fromNorm(t)) : valueText(*q, t) : plugText(plug, q->k, t);  // the plug-in's own words
      };
      d->refresh();
      d->tip = q->label + ". Right-click to map it to another dial";
      // everything goes through the device's own dial, or the one-line slider the layout has in its place
      d->onPress = [this, d, key] {
        if (Dial* o = dial(key)) { o->setValue(d->value()); if (o->onPress) o->onPress(); }
        else if (Slider* s = slider(key)) { s->setValue(d->value()); if (s->onPress) s->onPress(); }
      };
      d->onRelease = [this, key] {
        if (Dial* o = dial(key)) { if (o->onRelease) o->onRelease(); }
        else if (Slider* s = slider(key); s && s->onLetGo) s->onLetGo();
      };
      d->onChange = [this, key](float t) {
        if (fSyncing) return;
        if (Dial* o = dial(key)) { o->setValue(t); o->refresh(); if (o->onChange) o->onChange(o->value()); }
        else if (Slider* s = slider(key)) { s->setValue(t); if (s->onChange) s->onChange(s->value()); }
      };
      d->onMenu = [this, i](SkPoint at) { remoteMenu(i, at); };
      fRcDials[(size_t)i] = d;
    }
  }
  syncRemotes();
  updateLooks(false);
  fRc->relayout();
}

void DevicePanel::syncRemotes() {
  if (!fRcOpen) return;
  const auto pages = remotes();
  if (fRcPage >= (int)pages.size()) return;  // (built again in a moment)
  const bool renamed = fRcNl != fS.nl;  // the same number can read "250 ms" or "1/8"
  fRcNl = fS.nl;
  for (size_t i = 0; i < 8; ++i)
    if (Dial* d = fRcDials[i]) {
      const std::string& key = pages[(size_t)fRcPage].s[i];
      const ValueView* o = dial(key);
      if (!o) o = slider(key);
      if (o && (renamed || o->value() != d->value())) { d->setValue(o->value()); d->refresh(); }
    }
}

// menus and the name box can stay open while the song changes under them: the panel is looked up again
void DevicePanel::remoteMenu(int slot, SkPoint at) {
  const std::string key = remotes()[(size_t)fRcPage].s[(size_t)slot];
  const ParamDef* q = key.empty() ? nullptr : key.rfind("band.", 0) == 0 ? &eqBandParam(key) : fD.param(key);
  auto on = [h = fHost, id = fS.id, pg = fRcPage](std::function<void(DevicePanel&)> f) {
    return [h, id, pg, f = std::move(f)] {
      DevicePanel* p = h->panelOf ? h->panelOf(id) : nullptr;
      if (p && p->fRcOpen && p->fRcPage == pg) f(*p);
    };
  };
  std::vector<ui::MenuItem> items;
  ui::MenuItem head{"Dial " + std::to_string(slot + 1) + (q ? " \xC2\xB7 " + q->label : "")};
  head.head = true;
  items.push_back(std::move(head));
  items.push_back({q ? "Map to another dial\xE2\x80\xA6" : "Map to a dial\xE2\x80\xA6", on([slot](DevicePanel& p) { if (p.fRcMap != slot) p.mapRemote(slot); })});
  if (q && fD.type != "vst3") {
    const bool band = key.rfind("band.", 0) == 0;
    std::function<void()> stop;
    if (!band) stop = on([key](DevicePanel& p) { p.freeNote(key); });
    ui::MenuItem note = noteMenu(*q, band ? 0 : noteHeld(key), [h = fHost, id = fS.id, key](double beats) {
      if (DevicePanel* p = h->panelOf ? h->panelOf(id) : nullptr) p->setNote(key, beats);
    }, stop);
    if (!note.label.empty()) items.push_back(std::move(note));
  }
  if (q) items.push_back({"Clear", on([slot](DevicePanel& p) {
    p.editRemotes([&](std::vector<RemotePage>& P) { P[(size_t)p.fRcPage].s[(size_t)slot].clear(); });
  })});
  openMenu(*window(), std::move(items), at);
}

void DevicePanel::remotePageMenu(int page, SkPoint at) {
  const auto pages = remotes();
  const std::string name = pages[(size_t)page].name;
  auto edit = [h = fHost, id = fS.id](const std::function<void(DevicePanel&)>& f) { if (DevicePanel* p = h->panelOf ? h->panelOf(id) : nullptr) f(*p); };
  std::vector<ui::MenuItem> items;
  ui::MenuItem head{name};
  head.head = true;
  items.push_back(std::move(head));
  if (fHost->askName) items.push_back({"Rename page\xE2\x80\xA6", [h = fHost, edit, page, name] {
    h->askName("Name of this page", name, [edit, page, name](const std::string& to) {
      if (to.empty() || to == name) return;
      edit([&](DevicePanel& p) { p.editRemotes([&](std::vector<RemotePage>& P) { if (page < (int)P.size()) P[(size_t)page].name = to; }); });
    });
  }});
  if (pages.size() > 1) items.push_back({"Remove page", [edit, page] {
    edit([&](DevicePanel& p) {
      p.mapRemote(-1);
      p.editRemotes([&](std::vector<RemotePage>& P) { if (page < (int)P.size() && P.size() > 1) P.erase(P.begin() + page); });
      p.fRcPage = std::min(p.fRcPage > page ? p.fRcPage - 1 : p.fRcPage, (int)p.remotes().size() - 1);
      p.fHost->setRemotesView(p.fS.id, p.fRcOpen, p.fRcPage);
    });
  }});
  openMenu(*window(), std::move(items), at);
}

}  // namespace fn::dev
