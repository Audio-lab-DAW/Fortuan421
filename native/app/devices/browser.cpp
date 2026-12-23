// Fortuan Native (task NUI stage 9): the device browser drawer (see browser.h).
#include "devices/browser.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <map>
#include <sstream>

#include "devices/family.h"
#include "devices/own_presets.h"
#include "devices/panel.h"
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
const auto& drawStar = drawBrowserStar;
constexpr float kCardW = 132, kCardH = 112;                 // Cards
constexpr float kColW = 178, kRowMin = 22, kRowMax = 36;    // the overview: columns of small pictures with names
constexpr float kHeadH = 22, kGap = 10, kChrome = 104;      // a group's heading, the space under a group, tabs + search + info line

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

SkRect DeviceCard::dot() const { return star().makeOffset(-19, 0); }

void DeviceCard::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  const bool starred = fav || hovered();
  auto star1 = [&] {
    if (tag) drawTagDot(c, dot().center(), 4.5f, kTagColors[tag - 1], true);
    else if (hovered()) drawTagDot(c, dot().center(), 4.5f, withAlpha(x.th.ink, 0.5f), false);
    if (starred) drawStar(c, star().center(), 5.5f, fav ? 0xffffd166 : withAlpha(x.th.ink, 0.6f), fav);
  };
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
    auto t = x.text.paragraph(fD.name, x.th.fs2, x.th.ink, b.width() - pw - 16 - (tag || hovered() ? 40 : starred ? 20 : 0), selected);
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
  if (const int phase = fGrab.step(e)) { if (onDrag) onDrag(this, phase, {e.x, e.y}); return true; }
  if (e.kind != PointerEvent::Down) return false;
  const SkRect w = winRect();
  const float k = winScale();
  if (e.button == 1) { if (onMenu) onMenu(this, {w.left() + q.x() * k, w.top() + q.y() * k}); return true; }
  if (e.button == 0 && star().contains(q.x(), q.y())) { if (onStar) onStar(this); return true; }
  if (e.button == 0 && dot().contains(q.x(), q.y())) { if (onDot) onDot(this, {w.left() + dot().left() * k, w.top() + dot().bottom() * k}); return true; }
  if (e.kind == PointerEvent::Down && e.button == 0) {
    if (e.clicks == 1) fGrab.down(e);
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
  // ---- the tabs: the plain ones, a line, the user's own
  View* bar = add<View>();
  fBar = bar;
  bar->row().alignItems(1).gap(6).height(26);
  fBInst = bar->add<Button>("Instruments", [this] { showTab(Instruments); });
  fBFx = bar->add<Button>("Effects", [this] { showTab(Effects); });
  fBPresets = bar->add<Button>("Presets", [this] { showTab(Presets); });
  fBPresets->tip = "Every preset of every device in one list";
  fBSamples = bar->add<Button>("Samples", [this] { showTab(Samples); });  // shown once the app gives its page
  fBSamples->tip = "Your own samples and loops";
  fBSamples->setHidden(true);
  fLine = bar->add<ui::Box>(ui::Box::Line);
  fLine->width(1).height(18);
  YGNodeStyleSetMargin(fLine->node(), YGEdgeHorizontal, 6);
  fMarkRow = bar->add<View>();
  fMarkRow->row().alignItems(1).gap(5).shrink(1);
  fFavTab = fMarkRow->add<MarkTab>("Favourites", 0xffffd166, true, [this] { showTab(Favourites); });
  fFavTab->tip = "Everything you gave a star: devices, presets and samples";
  for (int i = 0; i < kTags; ++i) {
    fTagTabs[i] = fMarkRow->add<MarkTab>(kTagColorNames[i], kTagColors[i], false, [this, i] { showTab(Tagged, i + 1); });
    fTagTabs[i]->onRight = [this, i] { tagMenu(i + 1, fTagTabs[i]); };
    fTagTabs[i]->tip = "Everything with this tag. Double-click or right-click: name it, or take the tag away";
    fTagTabs[i]->setHidden(true);
  }
  fBNew = fMarkRow->add<Button>("\xEF\xBC\x8B Tag", [this] { newTag(); });
  fBNew->tip = "Make a new tag: pick a colour and give it a name";
  fBNew->shrink(0);
  fAsk = bar->add<Label>("Choose an instrument for the new track", 2, Label::Ink, 600);
  fAsk->oneLine();
  fAsk->shrink(1);
  fAsk->setHidden(true);
  View* spacer = bar->add<View>();
  spacer->grow(1);
  fBAdd = bar->add<Button>("Add", [this] { addSelected(); });
  fBClose = bar->add<Button>("\xE2\x9C\x95", [this] { if (onClose) onClose(); });
  fBClose->tip = "Close the browser";
  // ---- the search and what belongs to the tab
  View* tools = add<View>();
  fTools = tools;
  tools->row().alignItems(1).gap(6).height(26);
  fSearch = tools->add<TextField>("", "Search devices", 260);
  YGNodeStyleSetFlexShrink(fSearch->node(), 1);  // a small window: the field gives way, not the buttons at the right end
  YGNodeStyleSetMinWidth(fSearch->node(), 120);
  fSearch->onChange = [this](const std::string& q) { setQuery(q); };
  fSearch->onEnter = [this](const std::string&) {
    if (!deviceMode()) {
      if (fList->selected() < 0 && fList->count()) fList->select(0);
      addSelected();
      return;
    }
    auto v = visibleCards();
    if (fSel) addSelected();
    else if (!v.empty() && onAdd) { const DeviceDef& d = v[0]->def(); used(d); onAdd(d); }
  };
  fBRecent = tools->add<Button>("Recent", [this] { setOnly(Recents); });
  fBRecent->tip = "Show only the devices you added last, the newest first";
  fBPlug = tools->add<Button>("Plug-ins", [this] { setOnly(Plugins); });
  fBPlug->tip = "Show only the plug-ins of this computer (VST3, CLAP, AU)";
  const char* kinds[3] = {"All devices", "Of instruments", "Of effects"};
  for (int k = 0; k < 3; ++k) fBKind[k] = tools->add<Button>(kinds[k], [this, k] { setKind(k); });
  tools->add<View>()->grow(1);
  fBListen = tools->add<Button>("Listen on click", [this] { setListen(!fListen); });
  fBListen->tip = "One click plays an instrument's preset or a sample, while the song stands still. Your song stays as it is";
  fBCards = tools->add<Button>("Cards", [this] { setCards(!fCards); });
  // ---- the pages
  View* body = add<View>();
  body->row().grow(1).gap(8).alignItems(3);
  fBody = body;
  fScroll = body->add<ScrollView>();
  fScroll->grow(1);
  fGrid = fScroll->content();
  fPage = body->add<View>();
  fPage->row().grow(1).gap(10).alignItems(3);
  YGNodeStyleSetFlexBasis(fPage->node(), 0);
  fFacets = fPage->add<View>();
  fFacets->row().gap(8).alignItems(3).shrink(0);
  auto facet = [this](const char* title, float w, ScrollView*& sc, FacetList*& f, std::string& on) {
    View* col = fFacets->add<View>();
    col->width(w).gap(3);
    col->add<Label>(title, 1, Label::Mut, 600);
    sc = col->add<ScrollView>();
    sc->grow(1);
    YGNodeStyleSetFlexBasis(sc->node(), 0);
    f = sc->content()->add<FacetList>();
    f->onPick = [this, &on](const std::string& id) { on = id; later(); };
  };
  facet("Device", 172, fDevScroll, fByDev, fDevOn);
  facet("Sound", 158, fGroupScroll, fByGroup, fGroupOn);
  fListScroll = fPage->add<ScrollView>();
  fListScroll->grow(1);
  YGNodeStyleSetFlexBasis(fListScroll->node(), 0);
  fEmpty = fListScroll->content()->add<Label>("", 2, Label::Mut);
  fList = fListScroll->content()->add<BrowseList>();
  fList->onClick = [this](int i, int clicks) {
    focus();
    if (clicks < 2) { pickItem(i); return; }
    fList->select(i);
    addSelected();
  };
  fList->onDrag = [this](const BrowseItem& it, int phase, SkPoint win) {
    if (it.kind != BrowseItem::Sound && it.def) drag(*it.def, it.kind == BrowseItem::Preset ? it.preset : "", phase, win);
  };
  fList->onStar = [this](int i) { const BrowseItem it = *fList->at(i); favItem(it, !it.fav); };
  fList->onDot = [this](int i, SkPoint at) { tagAt(*fList->at(i), at); };
  fList->onMenu = [this](int i, SkPoint at) { fList->select(i); info(); itemMenu(*fList->at(i), at); };
  fInfo = add<Label>("", 1, Label::Lab);
  fInfo->lines(1);
  setMode(false);
}

void BrowserDrawer::paint(SkCanvas* c, const Ctx& x) {
  if (window() && (window()->size() != fFit || fPlugV != Catalog::pluginsVersion()) && !fRebuild) { fFit = window()->size(); later(); }  // another window size: other columns; or a scan found plug-ins
  SkRect b = bounds();
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(mix(x.th.chrome, x.th.bg, 0.5f));
  c->drawRRect(SkRRect::MakeRectXY(b, 8, 8), p);
  p.setColor(withAlpha(SK_ColorWHITE, x.th.light ? 0.5f : 0.06f));
  c->drawRect(SkRect::MakeXYWH(8, 0.5f, b.width() - 16, 1), p);
  if (fTab == Favourites || fTab == Tagged) {  // the user's own tabs stand on their colour, so it is plain that this is not the whole browser
    const SkColor col = fTab == Favourites ? 0xffffd166 : kTagColors[fTag - 1];
    const float y = fBar->frame().bottom() + 2;
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(b, 8, 8), true);
    p.setColor(withAlpha(col, 0.07f));
    c->drawRect(SkRect::MakeLTRB(0, y, b.width(), b.height()), p);
    p.setColor(withAlpha(col, 0.9f));
    c->drawRect(SkRect::MakeXYWH(0, y, b.width(), 2), p);
    c->restore();
  }
}

void BrowserDrawer::setSamplesView(std::unique_ptr<View> v) {
  if (fSamples) return;
  fBSamples->setHidden(false);
  fSamples = fBody->addChild(std::move(v));
  fSamples->grow(1);
  YGNodeStyleSetFlexBasis(fSamples->node(), 0);
  fSamples->setHidden(fTab != Samples);
}

void BrowserDrawer::dropSamplesView() {
  sounds = BrowserSounds();
  if (!fSamples) return;
  if (fTab == Samples) showTab(Instruments);
  fBSamples->setHidden(true);
  fBody->removeChild(fSamples);
  fSamples = nullptr;
}

void BrowserDrawer::showTab(Tab t, int tag) {
  if (t == Samples && !fSamples) return;
  if (t == Tagged && (tag < 1 || tag > kTags)) return;
  if (onHush && !deviceMode()) onHush();
  const bool same = t == fTab && tag == fTag;
  fTab = t;
  fTag = t == Tagged ? tag : 0;
  if (!fAskOn && !changing() && fLast != std::pair<Tab, int>(fTab, fTag)) {
    fLast = {fTab, fTag};
    if (saveTab) saveTab(std::to_string((int)fTab) + " " + std::to_string(fTag));
  }
  if (t == Instruments || t == Effects) fInst = t == Instruments;
  const bool dev = deviceMode();
  fScroll->setHidden(!dev);
  fPage->setHidden(dev || t == Samples);
  if (fSamples) fSamples->setHidden(t != Samples);
  fFacets->setHidden(t != Presets);
  fTools->setHidden(t == Samples);  // that page has its own search
  fInfo->setHidden(t == Samples);
  fBAdd->setHidden(t == Samples);
  fBRecent->setHidden(!dev);
  fBPlug->setHidden(!dev);
  fBCards->setHidden(!dev);
  fBListen->setHidden(dev);
  kinds();
  fSearch->setPlaceholder(dev ? "Search devices" : t == Presets ? "Search presets" : "Search in here");
  if (!dev && fCards) { fCards = false; fBCards->setOn(false); if (onCards) onCards(false); }
  fGroup.clear();
  fSel = nullptr;
  if (t == Samples) { if (sounds.shown) sounds.shown(); fSamples->focus(); }
  lightTabs();
  rebuild();
  if (t == Samples && onHeight) onHeight(std::max(fListH, 340.f));
  invalidate();
  relayout();
}

void BrowserDrawer::setLastTab(const std::string& s) {
  int t = 0, tag = 0;
  std::istringstream(s) >> t >> tag;
  if (t < Instruments || t > Tagged || (t == Tagged && (tag < 1 || tag > kTags))) return;
  fLast = {(Tab)t, t == Tagged ? tag : 0};
}

void BrowserDrawer::setMode(bool inst) { showTab(inst ? Instruments : Effects); }

// a new track wants an instrument, a device in exchange its own kind: then only that kind is offered
void BrowserDrawer::kinds() {
  const bool bound = fAskOn || changing();
  for (auto* b : fBKind) b->setHidden(fTab != Presets || bound);
  if (!bound) return;
  const int k = fInst ? 1 : 2;
  if (fKind != k) { fKind = k; fDevOn.clear(); fGroupOn.clear(); }
}

void BrowserDrawer::setChanging(const std::string& was) {
  fWas = was;
  if (was.compare(0, 5, "vst3~") == 0 && fOnly != Plugins) setOnly(Plugins);
  fBAdd->setText(was.empty() ? "Add" : "Keep");
  fBInst->setHidden(!was.empty() && !fInst);  // it is this kind of device that is being changed
  fBFx->setHidden(!was.empty() && fInst);
  fBSamples->setHidden(!fSamples || !was.empty());
  for (auto* c : fCardsV) {
    c->was = !was.empty() && c->def().type == was;
    c->invalidate();
    if (c->was) select(c);
  }
  if (was.empty()) fKind = 0;
  kinds();
  lightTabs();
  if (!deviceMode()) rebuild();
  info();
  relayout();
}

void BrowserDrawer::step(int dx, int dy) {
  if (!deviceMode()) {
    const int i = fList->next(dx, dy);
    if (i >= 0) pickItem(i);
    return;
  }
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
  if (fTab != Samples) rebuild();
}

void BrowserDrawer::setMarks(const std::string& favourites, const std::string& recents) {
  fFav = words(favourites);
  fRecent = words(recents);
  if (fRecent.size() > 2 * kRecents) fRecent.resize(2 * kRecents);
  lightTabs();
  rebuild();
}
bool BrowserDrawer::favourite(const DeviceDef& d) const { return std::find(fFav.begin(), fFav.end(), markOf(d)) != fFav.end(); }
void BrowserDrawer::setFavourite(const DeviceDef& d, bool on) {
  if (favourite(d) == on) return;
  if (on) fFav.push_back(markOf(d));
  else fFav.erase(std::find(fFav.begin(), fFav.end(), markOf(d)));
  for (auto* c : fCardsV) if (&c->def() == &d) { c->fav = on; c->invalidate(); }
  if (saveMarks) saveMarks(joined(fFav), joined(fRecent));
  fList->mark(markOf(d), on, fTags.of(markOf(d)));
  lightTabs();
  if (fTab == Favourites) later();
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
  fBFx->setHidden(newTrack);
  fBSamples->setHidden(!fSamples || newTrack);
  if (!newTrack) fKind = 0;
  kinds();
  lightTabs();
  fBAdd->setText(newTrack ? "Add track" : "Add");
  fBClose->setText(newTrack ? "Cancel" : "\xE2\x9C\x95");
  fBClose->tip = newTrack ? "Close without adding a track" : "Close the browser";
  rebuild();
}

void BrowserDrawer::addSelected() {
  if (!deviceMode()) {
    if (const BrowseItem* it = fList->at(fList->selected())) { const BrowseItem k = *it; useItem(k, true); }
    else if (window()) window()->notify("Click something in the list first", 0);
    return;
  }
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
  if (!deviceMode()) {
    const BrowseItem* it = fList->at(fList->selected());
    std::string t;
    if (it) t = it->name + (it->sub.empty() ? "" : " \xC2\xB7 " + it->sub) + (it->group.empty() ? "" : " \xC2\xB7 " + it->group) + " \xC2\xB7 ";
    if (changing()) t += "One click puts it on the track. Double-click or Enter keeps it. Escape brings the old one back.";
    else if (fAskOn) t += "Double-click to add a track with it. Esc closes this without adding one.";
    else t += "Double-click to use it on the selected track. Right-click for favourite and colour tags.";
    fInfo->setText(t);
    return;
  }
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
  if (!deviceMode()) { fRebuild = false; fPlugV = Catalog::pluginsVersion(); if (fTab != Samples) rebuildList(); return; }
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
    fGrid->add<Label>(!fQuery.empty() ? "Nothing with that name was added lately" : "Nothing added yet", 1, Label::Lab);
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
      card->onDrag = [this](DeviceCard* c, int phase, SkPoint win) { drag(c->def(), "", phase, win); };
      card->fav = favourite(card->def());
      card->tag = fTags.of(markOf(card->def()));
      card->onStar = [this](DeviceCard* c) { setFavourite(c->def(), !favourite(c->def())); };
      card->onDot = [this](DeviceCard* c, SkPoint at) { tagAt(itemOf(c->def()), at); };
      card->onMenu = [this](DeviceCard* c, SkPoint at) { select(c); itemMenu(itemOf(c->def()), at); };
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

void BrowserDrawer::drag(const DeviceDef& d, const std::string& preset, int phase, SkPoint win) {
  if (fAskOn || changing() || fCards || !onDrag) return;
  if (phase == 1 && !fHeld && onHush) onHush();
  fHeld = phase == 1;
  onDrag(d, preset, phase, win);
  if (!fHeld && fRebuild) later();
}

void BrowserDrawer::wake(double) {
  if (!fRebuild || fHeld) return;
  if (fNext >= 0) {
    const Tab t = (Tab)fNext;
    fNext = -1;
    showTab(t, fNextTag);
  } else if (fGoOther) {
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
  if (e.key == Key::Enter && (deviceMode() ? fSel != nullptr : fList->selected() >= 0)) { addSelected(); return true; }
  if (e.key == Key::Escape) { if (onClose) onClose(); return true; }
  if (e.key == Key::Left) { step(-1, 0); return true; }
  if (e.key == Key::Right) { step(1, 0); return true; }
  if (e.key == Key::Up) { step(0, -1); return true; }
  if (e.key == Key::Down) { step(0, 1); return true; }
  return false;
}

// ------------------------------------------------------------------------------------------------- the lists: presets, favourites, tags
void BrowserDrawer::lightTabs() {
  fBInst->setOn(fTab == Instruments);
  fBFx->setOn(fTab == Effects);
  fBPresets->setOn(fTab == Presets);
  fBSamples->setOn(fTab == Samples);
  fFavTab->setOn(fTab == Favourites);
  fFavTab->set("Favourites", (int)(fFav.size() + fTags.favs().size()) + (sounds.count ? sounds.count(true, 0) : 0));
  for (int i = 0; i < kTags; ++i) {
    const int n = fTags.count(i + 1) + (sounds.count ? sounds.count(false, i + 1) : 0);
    const bool on = fTab == Tagged && fTag == i + 1;
    fTagTabs[i]->set(fTags.name(i + 1), n);
    fTagTabs[i]->setOn(on);
    fTagTabs[i]->setHidden(!n && !fTags.named(i + 1) && !on);
  }
  fBListen->setOn(fListen);
  for (int k = 0; k < 3; ++k) fBKind[k]->setOn(fKind == k);
}

void BrowserDrawer::setTags(const std::string& json) {
  fTags.fromText(json);
  lightTabs();
  rebuild();
}

void BrowserDrawer::marksChanged() {
  lightTabs();
  if (fTab == Favourites || fTab == Tagged) later();
}

void BrowserDrawer::setListen(bool on) {
  fListen = on;
  fBListen->setOn(on);
  if (!on && onHush) onHush();
  if (saveListen) saveListen(on);
}

void BrowserDrawer::setKind(int k) {
  if (k == fKind) return;
  fKind = k;
  fDevOn.clear();
  fGroupOn.clear();
  lightTabs();
  if (fTab == Presets) rebuild();
}

void BrowserDrawer::presetRenamed(const DeviceDef& d, const std::string& from, const std::string& to) {
  const std::string k = markOf(d) + "/" + kOwnPreset;
  fTags.moved(k + from, to.empty() ? "" : k + to);
  if (saveTags) saveTags(fTags.toText());
  lightTabs();
  ownPresetsChanged();
}

BrowseItem BrowserDrawer::itemOf(const DeviceDef& d) const {
  BrowseItem it;
  it.kind = BrowseItem::Device;
  it.def = &d;
  it.key = markOf(d);
  it.name = d.name;
  it.sub = d.group;
  it.find = lower(d.name + " " + d.group + " " + d.desc);
  it.fav = favourite(d);
  it.tag = fTags.of(it.key);
  return it;
}

// every preset of every device the Browser offers, in the catalog's order. Groups that differ only by an s ("Pad", "Pads")
// are one here
void BrowserDrawer::makePresets() {
  if (!fAll.empty() && fAllV == Catalog::pluginsVersion()) return;
  fAll.clear();
  fAllV = Catalog::pluginsVersion();
  std::map<std::string, std::string> same;
  auto group = [&](const std::string& g) -> std::string {
    if (g.empty()) return "Other";
    std::string k = lower(g);
    if (k.size() > 5 && k.compare(k.size() - 4, 4, "sses") == 0) k.resize(k.size() - 2);
    else if (k.size() > 3 && k.back() == 's' && k[k.size() - 2] != 's') k.pop_back();
    return same.emplace(k, g).first->second;
  };
  for (bool inst : {true, false})
    for (auto& g : Catalog::get().groups(inst))
      for (const DeviceDef* d : g.items) {
        auto put = [&](const std::string& id, const std::string& name, const std::string& folder) {
          BrowseItem it;
          it.kind = BrowseItem::Preset;
          it.def = d;
          it.preset = id;
          it.key = markOf(*d) + "/" + id;
          it.name = name;
          it.sub = d->name;
          it.group = folder;
          it.find = lower(name + " " + d->name + " " + folder + " " + g.name);
          fAll.push_back(std::move(it));
        };
        if (ownNames) for (auto& n : ownNames(*d)) put(kOwnPreset + n, n, "My presets");
        for (auto& p : d->presets) put(p.id, p.name, group(p.folder));
      }
}

void BrowserDrawer::rebuildList() {
  const std::string kept = [&] { const BrowseItem* it = fList->at(fList->selected()); return it ? it->key : std::string(); }();
  const std::vector<std::string> q = words(fQuery);
  auto found = [&](const BrowseItem& it) {
    for (auto& w : q) if (it.find.find(w) == std::string::npos) return false;
    return true;
  };
  auto marked = [&](BrowseItem it) { it.fav = fTags.fav(it.key); it.tag = fTags.of(it.key); return it; };
  makePresets();
  std::vector<BrowseList::Section> S;
  std::string none;
  if (fTab == Presets) {
    // the filters count what the search and the other filter leave
    std::vector<FacetList::Row> devs, groups;
    std::map<std::string, size_t> dAt, gAt;
    int nd = 0, ng = 0;
    std::vector<const BrowseItem*> hits;
    for (auto& it : fAll) {
      if ((fKind == 1 && !it.def->inst) || (fKind == 2 && it.def->inst) || !found(it)) continue;
      const std::string dk = markOf(*it.def);
      const bool inDev = fDevOn.empty() || fDevOn == dk, inGroup = fGroupOn.empty() || fGroupOn == it.group;
      if (inGroup) {
        auto [k, isNew] = dAt.emplace(dk, devs.size());
        if (isNew) devs.push_back({dk, it.def->name, 0, it.def->color});
        ++devs[k->second].n;
        ++nd;
      }
      if (inDev) {
        auto [k, isNew] = gAt.emplace(it.group, groups.size());
        if (isNew) groups.push_back({it.group, it.group, 0, 0});
        ++groups[k->second].n;
        ++ng;
      }
      if (inDev && inGroup) hits.push_back(&it);
    }
    auto last = [](const std::string& g) { return g == "My presets" ? 0 : g == "Init" || g == "Starting points" || g == "Other" ? 2 : 1; };
    std::stable_sort(groups.begin(), groups.end(), [&](auto& a, auto& b) { return last(a.id) != last(b.id) ? last(a.id) < last(b.id) : a.name < b.name; });
    if (!fDevOn.empty() && !dAt.count(fDevOn)) {  // the chosen one stays in sight with nothing in it
      const size_t c = fDevOn.find(':');
      const DeviceDef* d = Catalog::get().find(fDevOn.substr(c + 1), fDevOn[0] == 'i');
      devs.insert(devs.begin(), {fDevOn, d ? d->name : fDevOn, 0, d ? d->color : 0xff8a93a6});
    }
    if (!fGroupOn.empty() && !gAt.count(fGroupOn)) groups.insert(groups.begin(), {fGroupOn, fGroupOn, 0, 0});
    // one group chosen: under its devices; else under the groups
    const bool byDev = !fGroupOn.empty() && fDevOn.empty();
    std::map<std::string, size_t> at;
    for (auto& g : byDev ? devs : groups) if (g.n) { at[g.id] = S.size(); S.push_back({g.name, g.color ? g.color : (SkColor)0xff8a93a6, {}}); }
    for (auto* it : hits) {
      auto k = at.find(byDev ? markOf(*it->def) : it->group);
      if (k != at.end()) S[k->second].items.push_back(marked(*it));
    }
    S.erase(std::remove_if(S.begin(), S.end(), [](auto& s) { return s.items.empty(); }), S.end());
    devs.insert(devs.begin(), {"", "All", nd, 0});
    groups.insert(groups.begin(), {"", "All", ng, 0});
    fByDev->set(std::move(devs), fDevOn);
    fByGroup->set(std::move(groups), fGroupOn);
    none = "No preset fits. Try another word, or All on the left";
  } else {
    const bool favs = fTab == Favourites;
    BrowseList::Section inst{"Instruments", 0xff7a8bff, {}}, fx{"Effects", 0xff4cc9f0, {}}, ip{"Instrument presets", 0xff7a8bff, {}}, fp{"Effect presets", 0xff4cc9f0, {}},
        snd{"Samples", 0xff46a758, {}};
    for (bool in : {true, false}) {
      if (!kindFits(in)) continue;
      for (auto& g : Catalog::get().groups(in))
        for (const DeviceDef* d : g.items)
          if (favs ? favourite(*d) : fTags.of(markOf(*d)) == fTag)
            if (BrowseItem it = itemOf(*d); found(it)) (in ? inst : fx).items.push_back(std::move(it));
    }
    for (auto& p : fAll)
      if (kindFits(p.def->inst) && (favs ? fTags.fav(p.key) : fTags.of(p.key) == fTag) && found(p)) (p.def->inst ? ip : fp).items.push_back(marked(p));
    if (sounds.list && !fAskOn && !changing())
      for (auto& it : sounds.list(favs, fTag)) if (found(it)) snd.items.push_back(std::move(it));
    for (auto* s : {&inst, &ip, &fx, &fp, &snd}) if (!s->items.empty()) S.push_back(std::move(*s));
    none = !fQuery.empty() ? "Nothing in here with that name"
           : favs ? "No favourites yet. Click the star at the right end of a device, a preset or a sample"
                  : "Nothing has the tag " + fTags.name(fTag) + " yet. Click the dot beside a star, or right-click a device, a preset or a sample";
  }
  fEmpty->setText(S.empty() ? none : "");
  fEmpty->setHidden(!S.empty());
  fList->setHidden(S.empty());
  // the same place in the list when only a mark changed
  std::string look = std::to_string((int)fTab) + "/" + std::to_string(fTag) + "/" + fQuery + "/" + fDevOn + "/" + fGroupOn + "/" + std::to_string(fKind);
  const bool stay = look == fListOf;
  fListOf = look;
  fList->set(std::move(S));
  if (stay && !kept.empty())
    for (int i = 0; i < (int)fList->count(); ++i) if (fList->at(i)->key == kept) { fList->select(i); break; }
  if (!stay) {
    fListScroll->scrollTo(0);
    for (size_t i = 0; i < fByDev->rows().size(); ++i)  // the chosen device in sight (it may have come from its card's menu)
      if (!fDevOn.empty() && fByDev->rows()[i].id == fDevOn) {
        const float y = i * FacetList::kRow, h = fDevScroll->bounds().height();
        if (y < fDevScroll->offset() || y + FacetList::kRow > fDevScroll->offset() + h) fDevScroll->scrollTo(std::max(0.f, y - 44));
      }
  }
  lightTabs();
  info();
  if (onHeight) onHeight(std::max(fListH, 340.f));
  relayout();
}

void BrowserDrawer::pickItem(int i) {
  const BrowseItem* it = fList->at(i);
  if (!it) return;
  fList->select(i);
  const SkRect r = fList->row(i);
  const float y = r.top() + fList->frame().top(), h = fListScroll->bounds().height();
  if (y < fListScroll->offset() || y + r.height() > fListScroll->offset() + h) fListScroll->scrollTo(y < fListScroll->offset() ? y - BrowseList::kHead : y + r.height() + 8 - h);
  info();
  const BrowseItem k = *it;
  useItem(k, false);
}

void BrowserDrawer::useItem(const BrowseItem& it, bool sure) {
  if (it.kind == BrowseItem::Sound) {
    if (sure) { if (sounds.add) sounds.add(it.path); }
    else if (fListen && sounds.hear) sounds.hear(it.path);
    return;
  }
  const DeviceDef& d = *it.def;
  if (sure) {
    if (onHush) onHush();
    used(d);
    if (it.kind == BrowseItem::Preset) { if (onAddPreset) onAddPreset(d, it.preset); }
    else if (onAdd) onAdd(d);
  } else if (changing()) {
    if (it.kind == BrowseItem::Preset) { if (onPickPreset) onPickPreset(d, it.preset); }
    else if (onPick) onPick(d);
  } else if (fListen && d.inst && onHear) onHear(d, it.kind == BrowseItem::Preset ? it.preset : "");
}

void BrowserDrawer::favItem(const BrowseItem& it, bool on) {
  if (it.kind == BrowseItem::Device) { setFavourite(*it.def, on); return; }
  if (it.kind == BrowseItem::Sound) { if (sounds.setFav) sounds.setFav(it.path, on); }
  else {
    fTags.setFav(it.key, on);
    if (saveTags) saveTags(fTags.toText());
  }
  fList->mark(it.key, on, it.tag);
  lightTabs();
  if (fTab == Favourites) later();
}

void BrowserDrawer::tagItem(const BrowseItem& it, int tag) {
  if (it.kind == BrowseItem::Sound) { if (sounds.setTag) sounds.setTag(it.path, tag); }
  else {
    fTags.set(it.key, tag);
    if (saveTags) saveTags(fTags.toText());
    if (it.kind == BrowseItem::Device) for (auto* c : fCardsV) if (&c->def() == it.def) { c->tag = tag; c->invalidate(); }
  }
  const BrowseItem* now = nullptr;
  for (int i = 0; i < (int)fList->count() && !now; ++i) if (fList->at(i)->key == it.key) now = fList->at(i);
  fList->mark(it.key, now ? now->fav : it.fav, tag);
  lightTabs();
  if (fTab == Tagged) later();
}

std::vector<ui::MenuItem> BrowserDrawer::tagItems(int now, std::function<void(int)> put) {
  std::vector<ui::MenuItem> items;
  for (int i = 1; i <= kTags; ++i) {
    // a colour used for the first time is asked for its name; closing that question leaves the colour's own name
    const bool fresh = !fTags.named(i) && !fTags.count(i) && !(sounds.count && sounds.count(false, i));
    ui::MenuItem m{fTags.name(i), [this, i, put, fresh, now] {
      put(now == i ? 0 : i);
      if (fresh && now != i && askName)
        askName("Name of the " + std::string(kTagColorNames[i - 1]) + " tag", kTagColorNames[i - 1], [this, i](const std::string& n) {
          fTags.rename(i, n);
          if (saveTags) saveTags(fTags.toText());
          marksChanged();
        });
    }};
    m.check = true;
    m.checked = i == now;
    m.icon = [i](SkCanvas* c, SkPoint o, SkColor) { drawTagDot(c, o, 5, kTagColors[i - 1], true); };
    items.push_back(std::move(m));
  }
  if (now) { items.push_back({"-"}); items.push_back({"No tag", [put] { put(0); }}); }
  return items;
}

void BrowserDrawer::tagAt(const BrowseItem& it, SkPoint at) {
  if (window()) openMenu(*window(), tagItems(it.tag, [this, it](int t) { tagItem(it, t); }), at);
}

void BrowserDrawer::itemMenu(BrowseItem it, SkPoint at) {
  if (!window()) return;
  std::vector<ui::MenuItem> items;
  items.push_back({fAskOn ? "Add a track with it" : changing() ? "Keep this one" : it.kind == BrowseItem::Sound ? "Put on the selected track" : "Add to the selected track", [this, it] { useItem(it, true); }});
  if (it.kind == BrowseItem::Sound ? (bool)sounds.hear : it.def->inst && onHear && !it.def->plug())
    items.push_back({"Listen", [this, it] { if (it.kind == BrowseItem::Sound) sounds.hear(it.path); else onHear(*it.def, it.preset); }});
  items.push_back({"-"});
  ui::MenuItem f{it.fav ? "Take out of Favourites" : "Add to Favourites", [this, it] { favItem(it, !it.fav); }};
  f.icon = [on = it.fav](SkCanvas* c, SkPoint o, SkColor) { drawBrowserStar(c, o, 6, 0xffffd166, on); };
  items.push_back(std::move(f));
  ui::MenuItem head{"Colour tag"};
  head.head = true;
  items.push_back(head);
  for (auto& m : tagItems(it.tag, [this, it](int t) { tagItem(it, t); })) items.push_back(std::move(m));
  if (it.kind == BrowseItem::Preset && fTab != Presets) {
    items.push_back({"-"});
    items.push_back({"Show all presets of " + it.def->name, [this, d = it.def] {
      fKind = d->inst ? 1 : 2;
      fDevOn = markOf(*d);
      fGroupOn.clear();
      clearSearch();
      showTab(Presets);
    }});
  } else if (it.kind == BrowseItem::Device && !it.def->presets.empty()) {
    items.push_back({"-"});
    items.push_back({"Show its presets", [this, d = it.def] {
      fKind = d->inst ? 1 : 2;
      fDevOn = markOf(*d);
      fGroupOn.clear();
      clearSearch();
      showTab(Presets);
    }});
  }
  openMenu(*window(), std::move(items), at);
}

// a tag's own tab: its name, or away with it
void BrowserDrawer::tagMenu(int tag, View* near_) {
  if (!window()) return;
  std::vector<ui::MenuItem> items;
  items.push_back({"Rename\xE2\x80\xA6", [this, tag] {
    if (askName) askName("Name of the " + std::string(kTagColorNames[tag - 1]) + " tag", fTags.name(tag), [this, tag](const std::string& n) {
      fTags.rename(tag, n);
      if (saveTags) saveTags(fTags.toText());
      marksChanged();
    });
  }});
  const int n = fTags.count(tag) + (sounds.count ? sounds.count(false, tag) : 0);
  auto away = [this, tag] {
    if (sounds.clearTag) sounds.clearTag(tag);
    fTags.clear(tag);
    if (saveTags) saveTags(fTags.toText());
    for (auto* c : fCardsV) if (c->tag == tag) { c->tag = 0; c->invalidate(); }
    fListOf.clear();
    if (fTab == Tagged && fTag == tag) { fNext = Favourites; later(); }
    else marksChanged();
    if (fTab == Presets) later();
  };
  ui::MenuItem del{n ? "Take this tag off " + std::to_string(n) + (n == 1 ? " thing\xE2\x80\xA6" : " things\xE2\x80\xA6") : "Remove this tag", [this, tag, n, away, r = near_->winRect()] {
    if (!n) { away(); return; }
    openAsk(*window(), r, "Remove the tag " + fTags.name(tag) + "?", "What has it stays in the Browser, only its colour goes.", {"Cancel", "Remove"}, [away](int b) { if (b == 1) away(); });
  }};
  del.danger = true;
  items.push_back(std::move(del));
  const SkRect r = near_->winRect();
  openMenu(*window(), std::move(items), {r.left(), r.bottom() + 2});
}

void BrowserDrawer::newTag() {
  if (!window()) return;
  std::vector<ui::MenuItem> items;
  for (int i = 1; i <= kTags; ++i) {
    if (fTags.named(i) || fTags.count(i) || (sounds.count && sounds.count(false, i))) continue;
    ui::MenuItem m{kTagColorNames[i - 1], [this, i] {
      if (askName) askName("Name of the " + std::string(kTagColorNames[i - 1]) + " tag", "", [this, i](const std::string& n) {
        if (OwnPresets::clean(n).empty()) return;
        fTags.rename(i, n);
        if (saveTags) saveTags(fTags.toText());
        fNext = Tagged;
        fNextTag = i;
        later();
      });
    }};
    m.icon = [i](SkCanvas* c, SkPoint o, SkColor) { drawTagDot(c, o, 5, kTagColors[i - 1], true); };
    items.push_back(std::move(m));
  }
  if (items.empty()) { window()->notify("All eight colours are in use. Right-click a tag to rename or remove it", 0); return; }
  ui::MenuItem head{"Colour of the new tag"};
  head.head = true;
  items.insert(items.begin(), head);
  const SkRect r = fBNew->winRect();
  openMenu(*window(), std::move(items), {r.left(), r.bottom() + 2});
}

}  // namespace fn::dev
