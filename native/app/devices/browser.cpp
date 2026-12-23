// Fortuan Native (task NUI stage 9): the device browser drawer (see browser.h).
#include "devices/browser.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <sstream>

#include "devices/family.h"
#include "devices/pictures.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::dev {
using namespace fn::ui;

namespace {
std::string lower(std::string s) {
  for (auto& ch : s) ch = (char)std::tolower((unsigned char)ch);
  return s;
}
std::string markOf(const DeviceDef& d) { return (d.inst ? "inst:" : "fx:") + d.type; }
std::vector<std::string> words(const std::string& s) {
  std::istringstream in(s);
  std::vector<std::string> v;
  for (std::string w; in >> w;) if (std::find(v.begin(), v.end(), w) == v.end()) v.push_back(w);
  return v;
}
std::string joined(const std::vector<std::string>& v) {
  std::string s;
  for (auto& w : v) s += (s.empty() ? "" : " ") + w;
  return s;
}
constexpr size_t kRecents = 12;
void drawStar(SkCanvas* c, SkPoint o, float r, SkColor col, bool full) {
  SkPathBuilder b;
  for (int i = 0; i < 10; ++i) {
    const float a = -1.5708f + i * 0.62832f, k = i % 2 ? r * 0.45f : r;
    const SkPoint p{o.x() + k * std::cos(a), o.y() + k * std::sin(a)};
    if (i) b.lineTo(p); else b.moveTo(p);
  }
  b.close();
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(col);
  if (!full) { p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(1.1f); }
  c->drawPath(b.detach(), p);
}
constexpr float kCardW = 132, kCardH = 112;                 // Cards
constexpr float kColW = 178, kRowMin = 26, kRowMax = 36;    // the overview: columns of small pictures with names
constexpr float kHeadH = 22, kGap = 10, kChrome = 72;       // a group's heading, the space under a group, bar + info line

class GroupHead : public View {  // a group's heading: colour dot, name, how many; click = only this group / every group
 public:
  GroupHead(std::string name, SkColor col, int n, bool only, std::function<void()> click)
      : fName(std::move(name)), fCol(col), fN(n), fClick(std::move(click)) {
    cursor = Cursor::Point;
    height(kHeadH);
    tip = only ? "Show every group" : "Show only " + fName;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(fCol);
    c->drawCircle(8, b.centerY(), 3.5f, p);
    auto t = x.text.paragraph(fName, x.th.fs1, hovered() ? x.th.ink : x.th.lab, b.width() - 46, true);
    t->paint(c, 17, b.centerY() - t->getHeight() / 2);
    auto n = x.text.paragraph(std::to_string(fN), x.th.fs1, x.th.mut, 30);
    n->paint(c, 17 + t->getLongestLine() + 7, b.centerY() - n->getHeight() / 2);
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
DeviceCard::DeviceCard(const DeviceDef& d, float w, float h, bool row) : fD(d), fS(DeviceState::fresh(d, "card")), fRow(row) {
  height(h);
  if (!row) width(w);  // a row fills its column
  if (!d.inst && !d.presets.empty()) fS.apply(d, d.presets[0]);
  tip = d.desc;
  cursor = Cursor::Point;
}

SkRect DeviceCard::star() const {
  const SkRect b = bounds();
  return fRow ? SkRect::MakeXYWH(b.right() - 22, b.centerY() - 10, 20, 20) : SkRect::MakeXYWH(b.right() - 25, 6, 20, 20);
}

void DeviceCard::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  const bool starred = fav || hovered();
  auto star1 = [&] { if (starred) drawStar(c, star().center(), 5.5f, fav ? 0xffffd166 : withAlpha(x.th.ink, 0.6f), fav); };
  SkRRect rr = SkRRect::MakeRectXY(b, 6, 6);
  SkPaint p;
  p.setAntiAlias(true);
  if (fRow) {  // the overview: a small picture, the name beside it
    if (selected || hovered()) {
      p.setColor(selected ? withAlpha(x.th.accent, 0.24f) : withAlpha(x.th.ink, 0.07f));
      c->drawRRect(SkRRect::MakeRectXY(b, 5, 5), p);
    }
    const float ph = b.height() - 4, pw = ph * 1.7f;
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(3, 2, pw, ph), 3, 3), true);
    // drawn at twice the size and scaled down, so lines and dots get smaller with the picture
    c->translate(3, 2);
    c->scale(0.5f, 0.5f);
    drawPicture(c, SkRect::MakeWH(pw * 2, ph * 2), PicArgs{fD, fS, fD.color, x.th, true});
    c->restore();
    auto t = x.text.paragraph(fD.name, x.th.fs2, x.th.ink, b.width() - pw - 16 - (starred ? 20 : 0), selected);
    t->paint(c, pw + 11, b.centerY() - t->getHeight() / 2);
    star1();
    return;
  }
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
  star1();
}

bool DeviceCard::pointer(const PointerEvent& e, SkPoint q) {
  if (e.kind == PointerEvent::Down && ((e.button == 0 && star().contains(q.x(), q.y())) || e.button == 1)) {  // the star; or a right-click anywhere
    if (onStar) onStar(this);
    return true;
  }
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
  lightRoom = true;
  View* bar = add<View>();
  fBar = bar;
  bar->row().alignItems(1).gap(6);
  fBInst = bar->add<Button>("Instruments", [this] { setMode(true); });
  fBFx = bar->add<Button>("Effects", [this] { setMode(false); });
  fBSamples = bar->add<Button>("Samples", [this] { showSamples(); });  // task NGP: shown once the app gives a page
  fBSamples->setHidden(true);
  fSearch = bar->add<TextField>("", "Search devices", 220);
  YGNodeStyleSetFlexShrink(fSearch->node(), 1);  // a small window: the field gives way, not the buttons at the right end
  YGNodeStyleSetMinWidth(fSearch->node(), 120);
  fSearch->onChange = [this](const std::string& q) { setQuery(q); };
  fSearch->onEnter = [this](const std::string&) {
    auto v = visibleCards();
    if (fSel) addSelected();
    else if (!v.empty() && onAdd) { const DeviceDef& d = v[0]->def(); used(d); onAdd(d); }
  };
  fBFav = bar->add<Button>("\xE2\x98\x85 Favourites", [this] { setOnly(Favourites); });
  fBFav->tip = "Show only your favourites. Click the star at a device's right end, or right-click it, to make it one";
  fBRecent = bar->add<Button>("Recent", [this] { setOnly(Recents); });
  fBRecent->tip = "Show only the devices you added last, the newest first";
  fBPlug = bar->add<Button>("Plug-ins", [this] { setOnly(Plugins); });
  fBPlug->tip = "Show only the plug-ins of this computer (VST3, CLAP, AU)";
  fAsk = bar->add<Label>("Choose an instrument for the new track", 2, Label::Ink, 600);
  fAsk->setHidden(true);
  View* spacer = bar->add<View>();
  spacer->grow(1);
  fBCards = bar->add<Button>("Cards", [this] { setCards(!fCards); });
  fBAdd = bar->add<Button>("Add", [this] { addSelected(); });
  fBClose = bar->add<Button>("\xE2\x9C\x95", [this] { if (onClose) onClose(); });
  fBClose->tip = "Close the browser";
  View* body = add<View>();
  body->row().grow(1).gap(8).alignItems(3);
  fBody = body;
  fScroll = body->add<ScrollView>();
  fScroll->grow(1);
  fGrid = fScroll->content();
  fInfo = add<Label>("", 1, Label::Lab);
  fInfo->lines(1);
  setMode(false);
}

void BrowserDrawer::paint(SkCanvas* c, const Ctx& x) {
  if (window() && (window()->size() != fFit || fPlugV != Catalog::pluginsVersion()) && !fRebuild) { fRebuild = true; wakeAt(now()); }  // another window size: other columns; or a scan found plug-ins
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
  for (View* v : {(View*)fScroll, (View*)fSearch, (View*)fInfo, (View*)fBFav, (View*)fBRecent, (View*)fBPlug}) v->setHidden(true);
  fSamples->setHidden(false);
  relayout();
}

void BrowserDrawer::setMode(bool inst) {
  if (fSamples) {  // task NGP: leave the Samples tab
    fSamplesOn = false;
    fBSamples->setOn(false);
    for (View* v : {(View*)fScroll, (View*)fSearch, (View*)fInfo, (View*)fBFav, (View*)fBRecent, (View*)fBPlug}) v->setHidden(false);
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
  if (was.compare(0, 5, "vst3~") == 0 && fOnly != Plugins) setOnly(Plugins);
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

void BrowserDrawer::setMarks(const std::string& favourites, const std::string& recents) {
  fFav = words(favourites);
  fRecent = words(recents);
  if (fRecent.size() > 2 * kRecents) fRecent.resize(2 * kRecents);
  rebuild();
}
bool BrowserDrawer::favourite(const DeviceDef& d) const { return std::find(fFav.begin(), fFav.end(), markOf(d)) != fFav.end(); }
void BrowserDrawer::setFavourite(const DeviceDef& d, bool on) {
  if (favourite(d) == on) return;
  if (on) fFav.push_back(markOf(d));
  else fFav.erase(std::find(fFav.begin(), fFav.end(), markOf(d)));
  for (auto* c : fCardsV) if (&c->def() == &d) { c->fav = on; c->invalidate(); }
  if (saveMarks) saveMarks(joined(fFav), joined(fRecent));
  if (fOnly == Favourites) { fRebuild = true; wakeAt(now()); }  // after this click: its card is about to go
}
void BrowserDrawer::used(const DeviceDef& d) {
  const std::string m = markOf(d);
  fRecent.erase(std::remove(fRecent.begin(), fRecent.end(), m), fRecent.end());
  fRecent.insert(fRecent.begin(), m);
  size_t n = 0;  // the last twelve of each kind
  fRecent.erase(std::remove_if(fRecent.begin(), fRecent.end(), [&](const std::string& w) { return (w[0] == 'i') == d.inst && ++n > kRecents; }), fRecent.end());
  if (saveMarks) saveMarks(joined(fFav), joined(fRecent));
  if (fOnly == Recents) { fRebuild = true; wakeAt(now()); }
}
void BrowserDrawer::lightOnly() {
  fBFav->setOn(fOnly == Favourites);
  fBRecent->setOn(fOnly == Recents);
  fBPlug->setOn(fOnly == Plugins);
}
void BrowserDrawer::setOnly(Only o) {
  fOnly = o == fOnly ? All : o;
  fGroup.clear();
  lightOnly();
  rebuild();
}

void BrowserDrawer::clearSearch() {
  fOnly = All;
  lightOnly();
  fQuery.clear();
  fSearch->setValue("");
}

void BrowserDrawer::setGroup(const std::string& g) {
  fGroup = g == fGroup ? "" : g;
  rebuild();
}

void BrowserDrawer::setCards(bool full) {
  fCards = full;
  fBCards->setOn(full);
  if (onCards) onCards(full);
  rebuild();
}

void BrowserDrawer::setAsk(bool newTrack) {
  if (fAskOn == newTrack) return;
  fAskOn = newTrack;
  fAsk->setHidden(!newTrack);
  fSearch->width(newTrack ? 110 : 220);  // the question needs the room
  fBInst->setHidden(newTrack);
  fBFx->setHidden(newTrack);
  if (fSamples) fBSamples->setHidden(newTrack);
  fBAdd->setText(newTrack ? "Add track" : "Add");
  fBClose->setText(newTrack ? "Cancel" : "\xE2\x9C\x95");
  fBClose->tip = newTrack ? "Close without adding a track" : "Close the browser";
  rebuild();
}

void BrowserDrawer::addSelected() {
  if (fSel && onAdd) { const DeviceDef& d = *fSel; used(d); onAdd(d); }
  else if (window()) window()->notify(fInst ? "Click an instrument first" : "Click an effect first", 0);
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
  fInfo->setText(fSel ? fSel->name + " \xC2\xB7 " + fSel->group + (fSel->desc.empty() ? "" : " \xC2\xB7 " + fSel->desc)
                 : fAskOn ? "Double-click an instrument to add its track. Esc closes this without adding one."
                          : "Double-click to add to the selected track");
}

std::vector<DeviceCard*> BrowserDrawer::visibleCards() const {
  std::vector<DeviceCard*> v;
  for (auto* c : fCardsV) if (!c->hidden()) v.push_back(c);
  return v;
}

void BrowserDrawer::otherKind(bool found) {
  if (fQuery.empty()) return;
  std::vector<std::string> names;
  for (auto& g : Catalog::get().groups(!fInst))
    for (const DeviceDef* d : g.items) {
      if (d->type == "vst3") continue;
      const DeviceFamily* fam = familyOfType(d->type, d->inst);
      std::string in = d->name + (fam ? " " + fam->name : "");
      if (!found) in += " " + d->group + " " + d->desc;  // nothing here: whatever has to do with it over there
      if (lower(in).find(fQuery) != std::string::npos) names.push_back(d->name);
    }
  if (names.empty()) {
    if (!found && fOnly == All) fGrid->add<Label>("Nothing with that name", 1, Label::Lab);
    return;
  }
  const std::string one = fInst ? "an effect" : "an instrument", many = fInst ? "effects" : "instruments";
  std::string text;
  if (names.size() == 1) text = names[0] + " is " + one + ".";
  else {
    text = std::to_string(names.size()) + " " + many + " match: ";
    for (size_t i = 0; i < std::min<size_t>(names.size(), 4); ++i) text += (i ? ", " : "") + names[i];
    text += names.size() > 4 ? " and more." : ".";
  }
  View* row = fGrid->add<View>();
  row->row().gap(8).alignItems(1).height(28).padding(0, 4);
  row->add<Label>(text, 1, Label::Ink);
  if (fAskOn || changing()) return;  // only this kind can be chosen now
  auto* b = row->add<Button>(fInst ? "Show in Effects" : "Show in Instruments", [this] {
    fGoOther = fRebuild = true;  // after this click: the button itself is about to go
    wakeAt(now());
  });
  b->tip = fInst ? "Open the effects with this search" : "Open the instruments with this search";
}

// The overview shows every device at once, in columns of groups. The drawer takes the height the longest column needs, up
// to about half the window; long groups split over columns and the rows shrink a little before anything has to scroll.
void BrowserDrawer::rebuild() {
  const SkSize win = window() ? window()->size() : SkSize{1280, 800};
  fFit = win;
  fRebuild = false;
  fPlugV = Catalog::pluginsVersion();
  struct G { std::string name; SkColor col; std::vector<const DeviceDef*> items; std::vector<std::pair<int, int>> parts; };  // parts: column, how many
  std::vector<G> gs, plugs;  // the app's own devices; the VST3 plug-ins under them
  for (auto& g : Catalog::get().groups(fInst)) {
    if (!fGroup.empty() && g.name != fGroup) continue;
    G o{g.name, g.color, {}};
    for (const DeviceDef* d : g.items) {
      if (fOnly == Plugins && !d->plug()) continue;
      const DeviceFamily* fam = fQuery.empty() ? nullptr : familyOfType(d->type, d->inst);  // "analog" finds its nine sounds
      if (!fQuery.empty() && lower(d->name + " " + d->group + " " + d->desc + (fam ? " " + fam->name : "")).find(fQuery) == std::string::npos) continue;
      if (fOnly == Favourites && !favourite(*d)) continue;
      if (fOnly == Recents && std::find(fRecent.begin(), fRecent.end(), markOf(*d)) == fRecent.end()) continue;
      o.items.push_back(d);
    }
    if (!o.items.empty()) (o.items[0]->plug() && fOnly != Recents ? plugs : gs).push_back(std::move(o));
  }
  if (gs.empty()) gs.swap(plugs);
  if (fOnly == Recents && !gs.empty()) {  // one list, the newest first
    G o{"Recent", 0xff8a93a6, {}};
    for (auto& g : gs) o.items.insert(o.items.end(), g.items.begin(), g.items.end());
    auto at = [this](const DeviceDef* d) { return std::find(fRecent.begin(), fRecent.end(), markOf(*d)) - fRecent.begin(); };
    std::sort(o.items.begin(), o.items.end(), [&](const DeviceDef* a, const DeviceDef* b) { return at(a) < at(b); });
    gs.assign(1, std::move(o));
  }
  fGrid->clearChildren();
  fCardsV.clear();
  if (gs.empty() && fOnly == Plugins) {
    const std::string busy = scanText && fQuery.empty() ? scanText() : "";
    if (!busy.empty()) fGrid->add<Label>(busy, 1, Label::Lab);
    else fGrid->add<Label>(!fQuery.empty() ? "No plug-in with that name" : Catalog::plugins(true) + Catalog::plugins(false) ? (fInst ? "No plug-in instrument on this computer" : "No plug-in effect on this computer")
                      : "No plug-ins found on this computer yet", 1, Label::Lab);
    if (busy.empty() && fQuery.empty() && onScan) fGrid->add<Button>("Look for plug-ins", [this] { if (onScan) onScan(); })->alignSelf(0);
  } else if (gs.empty() && fOnly != All)
    fGrid->add<Label>(fOnly == Recents ? "Nothing added yet" : !fQuery.empty() ? "No favourite with that name" : "No favourites yet: click the star at a device's right end", 1, Label::Lab);
  otherKind(!gs.empty());
  auto head = [this](View* to, const G& g) {
    to->add<GroupHead>(g.name, g.col, (int)g.items.size(), g.name == fGroup, [this, n = g.name] {
      fGroupNext = n;  // after this click: the heading itself is about to go
      fRebuild = true;
      wakeAt(now());
    });
  };
  auto cards = [this](View* to, const G& g, size_t from, size_t end, float w, float h, bool row) {
    for (size_t i = from; i < end; ++i) {
      auto* card = to->add<DeviceCard>(*g.items[i], w, h, row);
      card->onClick = [this](DeviceCard* c, int clicks) {
        select(c);
        const DeviceDef& d = c->def();
        if (clicks >= 2) { used(d); if (onAdd) onAdd(d); }
        else if (changing() && onPick) { focus(); onPick(d); }
      };
      card->fav = favourite(card->def());
      card->onStar = [this](DeviceCard* c) { setFavourite(c->def(), !favourite(c->def())); };
      card->was = !fWas.empty() && card->def().type == fWas;
      fCardsV.push_back(card);
    }
  };
  std::vector<G>& own = gs;
  if (fCards) {  // the big pictures, group under group
    View* list = fGrid->add<View>();
    list->gap(6).padding(2);
    gs.insert(gs.end(), plugs.begin(), plugs.end());
    for (auto& g : gs) {
      head(list, g);
      View* wrap = list->add<View>();
      wrap->row().wrap().gap(8);
      cards(wrap, g, 0, g.items.size(), kCardW, kCardH, false);
    }
  } else for (int block = 0; block < (plugs.empty() ? 1 : 2); ++block) {
    std::vector<G>& gs = block ? plugs : own;
    const int n = std::max(1, (int)((win.width() - 24 + kGap) / (kColW + kGap)));
    std::vector<int> rows, heads;
    // a group longer than `most` rows goes side by side over the next columns, the others (longest first) fill the shortest
    auto pack = [&](int most) {
      rows.assign(n, 0);
      heads.assign(n, 0);
      auto put1 = [&](G& g, int k, int cnt) { g.parts.push_back({k, cnt}); rows[k] += cnt; ++heads[k]; };
      auto shortest = [&] {
        int at = 0;
        for (int k = 1; k < n; ++k) if (rows[k] + heads[k] < rows[at] + heads[at]) at = k;
        return at;
      };
      std::vector<G*> one;
      int next = 0;
      for (auto& g : gs) {
        g.parts.clear();
        const int len = (int)g.items.size(), split = (len + most - 1) / most;
        if (split < 2 || next + split > n) { one.push_back(&g); continue; }
        for (int i = 0, left = len; i < split; ++i) {
          const int cnt = (left + split - i - 1) / (split - i);
          put1(g, next++, cnt);
          left -= cnt;
        }
      }
      std::stable_sort(one.begin(), one.end(), [](G* x, G* y) { return x->items.size() > y->items.size(); });
      for (G* g : one) put1(*g, shortest(), (int)g->items.size());
    };
    auto tall = [&](float rh) {
      float t = 0;
      for (int k = 0; k < n; ++k) t = std::max(t, rows[k] * rh + heads[k] * (kHeadH + kGap));
      return t + kChrome;
    };
    const float room = std::min(onRoom ? onRoom() : win.height(), std::floor(win.height() * 0.55f));
    const float want = room - 74;  // with a track of the arrangement still in view, when that is possible
    int longest = 1, best = 1;
    for (auto& g : gs) longest = std::max(longest, (int)g.items.size());
    float bestT = 1e9f;
    for (int m = longest; m >= 4; --m) {
      pack(m);
      const float t = tall(kRowMax);
      if (t < bestT - 0.5f) { bestT = t; best = m; }
      if (!block && t <= want) break;  // (what is under the app's own devices is scrolled to: as short as it can be)
    }
    pack(std::max(best, 1));
    // the drawer keeps the height of the whole list while a search or a group narrows it: nothing jumps under the pointer
    if (!block && fQuery.empty() && fGroup.empty() && fOnly == All) {
      fRowH = kRowMax;
      while (fRowH > kRowMin && tall(fRowH) > want) --fRowH;
      fListH = std::min(room, tall(fRowH));
    }
    View* cols = fGrid->add<View>();
    cols->row().gap(kGap).alignItems(0);
    for (int k = 0; k < n; ++k) {
      View* col = cols->add<View>();
      col->width(std::floor((win.width() - 24 - (n - 1) * kGap) / n)).shrink(1);
      for (auto& g : gs) {
        size_t from = 0;
        for (size_t i = 0; i < g.parts.size(); from += g.parts[i++].second) {
          if (g.parts[i].first != k) continue;
          View* box = col->add<View>();
          if (i == 0) head(box, g);
          else box->add<View>()->height(kHeadH);  // the group goes on beside its first column
          cards(box, g, from, from + g.parts[i].second, 0, fRowH, true);
          box->add<View>()->height(kGap);
        }
      }
    }
  }
  if (onHeight) onHeight(fCards ? 0 : fListH);
  select(nullptr);
  fScroll->scrollTo(0);
  relayout();
}

void BrowserDrawer::wake(double) {
  if (!fRebuild) return;
  if (fGoOther) {
    fGoOther = false;
    fOnly = All;
    lightOnly();
    setMode(!fInst);
  } else if (!fGroupNext.empty()) {
    std::string g = fGroupNext;
    fGroupNext.clear();
    setGroup(g);
  } else {
    rebuild();
  }
}

bool BrowserDrawer::key(const KeyEvent& e) {
  if (!e.down) return false;
  if (e.key == Key::Enter && fSel) { addSelected(); return true; }
  if (e.key == Key::Escape) { if (onClose) onClose(); return true; }
  if (e.key == Key::Left) { step(-1, 0); return true; }
  if (e.key == Key::Right) { step(1, 0); return true; }
  if (e.key == Key::Up) { step(0, -1); return true; }
  if (e.key == Key::Down) { step(0, 1); return true; }
  return false;
}

}  // namespace fn::dev
