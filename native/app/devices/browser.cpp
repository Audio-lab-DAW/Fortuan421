// Fortuan Native (task NUI stage 9): the device browser drawer (see browser.h).
#include "devices/browser.h"

#include <algorithm>
#include <cctype>

#include "devices/pictures.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::dev {
using namespace fn::ui;

namespace {
std::string lower(std::string s) {
  for (auto& ch : s) ch = (char)std::tolower((unsigned char)ch);
  return s;
}
constexpr float kCardW = 132, kCardH = 112;

class GroupRow : public View {  // a group in the left list: colour dot, name, count
 public:
  GroupRow(std::string name, SkColor col, int n, std::function<void()> click)
      : fName(std::move(name)), fCol(col), fN(n), fClick(std::move(click)) {
    height(24).padding(0, 8);
  }
  bool on = false;
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    if (on || hovered()) {
      p.setColor(on ? withAlpha(x.th.accent, 0.22f) : withAlpha(x.th.ink, 0.06f));
      c->drawRRect(SkRRect::MakeRectXY(b, 4, 4), p);
    }
    p.setColor(fCol);
    c->drawCircle(12, b.centerY(), 4, p);
    auto t = x.text.paragraph(fName, x.th.fs2, on ? x.th.ink : x.th.lab, b.width() - 52, on);
    t->paint(c, 22, b.centerY() - t->getHeight() / 2);
    auto n = x.text.paragraph(std::to_string(fN), x.th.fs1, x.th.mut, 30);
    n->paint(c, b.width() - 8 - n->getLongestLine(), b.centerY() - n->getHeight() / 2);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down && e.button == 0) { if (fClick) fClick(); return true; }
    return false;
  }
  std::string describe() const override { return "group " + fName; }

 private:
  std::string fName;
  SkColor fCol;
  int fN;
  std::function<void()> fClick;
};
}  // namespace

// ------------------------------------------------------------------------------------------------- DeviceCard
DeviceCard::DeviceCard(const DeviceDef& d, float w, float h) : fD(d), fS(DeviceState::fresh(d, "card")) {
  width(w).height(h);
  if (!d.presets.empty()) fS.apply(d, d.presets[0]);
  tip = d.desc;
}

void DeviceCard::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  SkRRect rr = SkRRect::MakeRectXY(b, 6, 6);
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(mix(x.th.panel, x.th.bg, hovered() ? 0.6f : 0.85f));
  c->drawRRect(rr, p);
  drawPicture(c, SkRect::MakeXYWH(5, 5, b.width() - 10, b.height() - 30), PicArgs{fD, fS, fD.color, x.th, true});
  auto t = x.text.paragraph(fD.name, x.th.fs1, x.th.ink, b.width() - 10, true);
  t->paint(c, 6, b.height() - 21);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(selected ? 2 : 1);
  p.setColor(selected ? x.th.accent : was ? 0xffffd166 : withAlpha(SK_ColorBLACK, 0.5f));
  c->drawRRect(rr, p);
  p.setStyle(SkPaint::kFill_Style);
  p.setColor(fD.color);
  c->drawRect(SkRect::MakeXYWH(b.width() - 14, b.height() - 15, 8, 3), p);
}

bool DeviceCard::pointer(const PointerEvent& e, SkPoint) {
  if (e.kind == PointerEvent::Down && e.button == 0) {
    if (onClick) onClick(this, e.clicks);
    return true;
  }
  return false;
}

// ------------------------------------------------------------------------------------------------- BrowserDrawer
BrowserDrawer::BrowserDrawer() {
  padding(8).gap(6).alignItems(3);
  clips = true;
  View* bar = add<View>();
  fBar = bar;
  bar->row().alignItems(1).gap(6);
  fBInst = bar->add<Button>("Instruments", [this] { setMode(true); });
  fBFx = bar->add<Button>("Effects", [this] { setMode(false); });
  fBSamples = bar->add<Button>("Samples", [this] { showSamples(); });  // task NGP: shown once the app gives a page
  fBSamples->setHidden(true);
  fSearch = bar->add<TextField>("", "Search devices", 220);
  fSearch->onChange = [this](const std::string& q) { setQuery(q); };
  fSearch->onEnter = [this](const std::string&) {
    auto v = visibleCards();
    if (!v.empty() && onAdd) onAdd(v[0]->def());
  };
  View* spacer = bar->add<View>();
  spacer->grow(1);
  fBCards = bar->add<Button>("Cards", [this] { setCards(!fCards); });
  fBAdd = bar->add<Button>("Add", [this] { if (fSel && onAdd) onAdd(*fSel); });
  bar->add<Button>("\xE2\x9C\x95", [this] { if (onClose) onClose(); })->tip = "Close the browser";
  View* body = add<View>();
  body->row().grow(1).gap(8).alignItems(3);
  fBody = body;
  fGroups = body->add<View>();
  fGroups->width(190).gap(1);
  fScroll = body->add<ScrollView>();
  fScroll->grow(1);
  fGrid = fScroll->content();
  fGrid->row().wrap().gap(8).padding(2);
  fInfo = add<Label>("", 1, Label::Lab);
  fInfo->lines(2);
  setMode(false);
}

void BrowserDrawer::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(mix(x.th.chrome, x.th.bg, 0.5f));
  c->drawRRect(SkRRect::MakeRectXY(b, 8, 8), p);
  p.setColor(withAlpha(SK_ColorWHITE, x.th.light ? 0.5f : 0.06f));
  c->drawRect(SkRect::MakeXYWH(8, 0.5f, b.width() - 16, 1), p);
}

void BrowserDrawer::setSamplesView(std::unique_ptr<View> v) {
  if (fSamples) return;
  fBSamples->setHidden(false);
  fSamples = fBody->addChild(std::move(v));
  fSamples->grow(1);
  fSamples->setHidden(true);
}

void BrowserDrawer::showSamples() {
  if (!fSamples) return;
  fSamplesOn = true;
  fBInst->setOn(false);
  fBFx->setOn(false);
  fBSamples->setOn(true);
  for (View* v : {(View*)fGroups, (View*)fScroll, (View*)fSearch, (View*)fInfo}) v->setHidden(true);
  fSamples->setHidden(false);
  relayout();
}

void BrowserDrawer::setMode(bool inst) {
  if (fSamples) {  // task NGP: leave the Samples tab
    fSamplesOn = false;
    fBSamples->setOn(false);
    for (View* v : {(View*)fGroups, (View*)fScroll, (View*)fSearch, (View*)fInfo}) v->setHidden(false);
    fSamples->setHidden(true);
  }
  fInst = inst;
  fBInst->setOn(inst);
  fBFx->setOn(!inst);
  fGroup.clear();
  fSel = nullptr;
  rebuild();
}

void BrowserDrawer::setChanging(const std::string& was) {
  fWas = was;
  fBAdd->setText(was.empty() ? "Add" : "Keep");
  fBInst->setHidden(!was.empty() && !fInst);  // it is this kind of device that is being changed
  fBFx->setHidden(!was.empty() && fInst);
  if (fSamples) fBSamples->setHidden(!was.empty());
  for (auto* c : fCardsV) {
    c->was = !was.empty() && c->def().type == was;
    c->invalidate();
    if (c->was) select(c);
  }
  info();
  relayout();
}

void BrowserDrawer::step(int dx, int dy) {
  auto v = visibleCards();
  if (v.empty()) return;
  DeviceCard *cur = nullptr, *best = nullptr;
  for (auto* c : v) if (c->selected) cur = c;
  if (!cur) best = v[0];
  else {
    const SkRect a = cur->winRect();
    float score = 1e18f;
    for (auto* c : v) {
      if (c == cur) continue;
      const SkRect r = c->winRect();
      const float along = dx ? (r.centerX() - a.centerX()) * dx : (r.centerY() - a.centerY()) * dy;
      const float off = std::abs(dx ? r.centerY() - a.centerY() : r.centerX() - a.centerX());
      if (along < 4 || (dx && off > a.height() / 2)) continue;
      if (along + off * 4 < score) { score = along + off * 4; best = c; }
    }
    if (!best && dx) {  // the end of a row: on to the next or the last one of the row before
      const int i = (int)(std::find(v.begin(), v.end(), cur) - v.begin()) + dx;
      if (i >= 0 && i < (int)v.size()) best = v[i];
    }
  }
  if (!best) return;
  select(best);
  const SkRect r = best->winRect(), s = fScroll->winRect();
  const float top = r.top() - fScroll->content()->winRect().top();
  if (r.top() < s.top() || r.bottom() > s.bottom()) fScroll->scrollTo(std::max(0.f, top - 8));
  if (changing() && onPick) onPick(best->def());
}

void BrowserDrawer::setQuery(const std::string& q) {
  fQuery = lower(q);
  rebuild();
}

void BrowserDrawer::setGroup(const std::string& g) {
  fGroup = g == fGroup ? "" : g;
  rebuild();
}

void BrowserDrawer::setCards(bool full) {
  fCards = full;
  fBCards->setOn(full);
  if (onCards) onCards(full);
}

void BrowserDrawer::select(DeviceCard* c) {
  for (auto* k : fCardsV) {
    bool s = k == c;
    if (k->selected != s) { k->selected = s; k->invalidate(); }
  }
  fSel = c ? &c->def() : nullptr;
  info();
}

void BrowserDrawer::info() {
  if (changing()) {
    fInfo->setText((fSel ? fSel->name + " \xC2\xB7 " : std::string()) +
                   "One click puts it on the track. Double-click or Enter keeps it. Escape brings the old one back.");
    return;
  }
  fInfo->setText(fSel ? fSel->name + " \xC2\xB7 " + fSel->group + (fSel->desc.empty() ? "" : " \xC2\xB7 " + fSel->desc) : "");
}

std::vector<DeviceCard*> BrowserDrawer::visibleCards() const {
  std::vector<DeviceCard*> v;
  for (auto* c : fCardsV) if (!c->hidden()) v.push_back(c);
  return v;
}

void BrowserDrawer::rebuild() {
  const Catalog& cat = Catalog::get();
  auto groups = cat.groups(fInst);
  fGroups->clearChildren();
  fGrid->clearChildren();
  fCardsV.clear();
  int all = 0;
  for (auto& g : groups) all += (int)g.items.size();
  auto* a = fGroups->add<GroupRow>(fInst ? "All instruments" : "All effects", 0xff8a93a6, all, [this] { setGroup(""); });
  a->on = fGroup.empty();
  for (auto& g : groups) {
    auto* r = fGroups->add<GroupRow>(g.name, g.color, (int)g.items.size(), [this, n = g.name] { setGroup(n); });
    r->on = g.name == fGroup;
  }
  for (auto& g : groups) {
    if (!fGroup.empty() && g.name != fGroup) continue;
    for (const DeviceDef* d : g.items) {
      if (d->type == "vst3") continue;  // plug-ins come from their own list (stage 13)
      if (!fQuery.empty() && lower(d->name + " " + d->group + " " + d->desc).find(fQuery) == std::string::npos) continue;
      auto* card = fGrid->add<DeviceCard>(*d, kCardW, kCardH);
      card->onClick = [this](DeviceCard* c, int clicks) {
        select(c);
        const DeviceDef& d = c->def();
        if (clicks >= 2) { if (onAdd) onAdd(d); }
        else if (changing() && onPick) { focus(); onPick(d); }
      };
      card->was = !fWas.empty() && d->type == fWas;
      fCardsV.push_back(card);
    }
  }
  select(nullptr);
  fScroll->scrollTo(0);
  relayout();
}

bool BrowserDrawer::key(const KeyEvent& e) {
  if (!e.down) return false;
  if (e.key == Key::Escape) { if (onClose) onClose(); return true; }
  if (e.key == Key::Enter && fSel) { if (onAdd) onAdd(*fSel); return true; }
  if (e.key == Key::Left) { step(-1, 0); return true; }
  if (e.key == Key::Right) { step(1, 0); return true; }
  if (e.key == Key::Up) { step(0, -1); return true; }
  if (e.key == Key::Down) { step(0, 1); return true; }
  return false;
}

}  // namespace fn::dev
