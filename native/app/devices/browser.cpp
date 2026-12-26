// Fortuan Native (task NUI stage 9): the device browser drawer (see browser.h).
#include "devices/browser.h"

#include "devices/fx_cards.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <map>
#include <memory>
#include <sstream>
#include <utility>

#include "core/ui/face_button.h"
#include "core/ui/live_sign.h"
#include "core/ui/menu_icons.h"
#include "devices/family.h"
#include "devices/own_presets.h"
#include "devices/panel.h"
#include "devices/pictures.h"
#include "devices/plug_pics.h"
#include "devices/plug_presets.h"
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
int presetsIn(const DeviceDef& d) { return (int)presetCount(d); }
constexpr size_t kRecents = 12;
const auto& drawStar = drawBrowserStar;
constexpr const char* kSay = " \xC2\xB7 ";
constexpr SkColor kInstCol = 0xff7a8bff, kFxCol = 0xff4cc9f0, kPresetCol = 0xfff29bd4, kSoundCol = 0xff46a758, kFileCol = 0xffe0b25a;
constexpr SkColor kLibCol = 0xffc9a2ff, kStashCol = 0xffff9f6b;  // colour: the tabs' signs, family colours as above
constexpr float kHeadH = OverviewPlan::kHeadH, kGap = OverviewPlan::kGap;  // a group's heading, the space under a group

void dockIcon(SkCanvas* c, SkRect r, SkColor ink, bool right) {  // a window with a panel at one side
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(ink);
  const SkRect b = SkRect::MakeXYWH(std::round(r.centerX() - 5.5f) + 0.5f, std::round(r.centerY() - 4.5f) + 0.5f, 10, 8);
  c->drawRect(SkRect::MakeXYWH(right ? b.right() - 3.5f : b.left(), b.top(), 3.5f, b.height()), p);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(1.1f);
  c->drawRect(b, p);
}
void leftIcon(SkCanvas* c, SkRect r, SkColor ink) { dockIcon(c, r, ink, false); }
void rightIcon(SkCanvas* c, SkRect r, SkColor ink) { dockIcon(c, r, ink, true); }
void floatIcon(SkCanvas* c, SkRect r, SkColor ink) { drawGlyph(c, glyphNamed("window"), r.center(), ink, 12); }
const char* const kSortNames[] = {"Usual", "Name", "Last used", "Favourites", "Colour", "Kind", "Maker", "Presets"};

class GroupHead : public View {  // a group's heading in the overview: its arrow folds it, its name = only this group / every group
 public:
  GroupHead(std::string name, SkColor col, int n, bool only, bool open, std::function<void(bool all)> fold, std::function<void()> click)
      : fName(std::move(name)), fCol(col), fN(n), fOpen(open), fFold(std::move(fold)), fClick(std::move(click)) {
    cursor = Cursor::Point;
    height(kHeadH);
    tip = !fClick ? "Click folds it" : only ? "Show every group" : "Show only " + fName;
  }
  void paint(SkCanvas* c, const Ctx& x) override { drawGroupHead(c, x, bounds(), fName, fN, fOpen, hovered(), fCol); }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind != PointerEvent::Down || e.button != 0) return false;
    if (!fClick || p.x() < PartHead::kArrow) {
      fOpen = !fOpen;
      invalidate();
      fFold(e.mods & kAlt);
    } else fClick();
    return true;
  }
  std::string helpAt(SkPoint p, SkRect*) const override { return p.x() < PartHead::kArrow || !fClick ? "Click folds this group. Alt-click folds or opens all of them" : tip; }
  std::string describe() const override { return "group " + fName; }

 private:
  std::string fName;
  SkColor fCol;
  int fN;
  bool fOpen;
  std::function<void(bool)> fFold;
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
  return fRow ? SkRect::MakeXYWH(b.right() - 26, b.centerY() - 10, 20, 20) : SkRect::MakeXYWH(b.right() - 25, 6, 20, 20);
}

SkRect DeviceCard::dot() const {
  SkRect r = star().makeOffset(-19, 0);
  r.fLeft -= tagDotsWidth(tags);
  return r;
}

void DeviceCard::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  const bool starred = fav || hovered();
  const SkColor quiet = fRow ? browseInk(x.th, selected, x.th.ink) : x.th.ink;
  auto star1 = [&] {
    const SkPoint o{dot().right() - 10, dot().centerY()};
    if (!fRow && (starred || tags)) {  // on the picture: a dark plate, so the marks show on any
      SkPaint q;
      q.setAntiAlias(true);
      q.setColor(withAlpha(SK_ColorBLACK, x.th.light ? 0.4f : 0.55f));
      const float left = tags || hovered() ? dot().left() + 2 : star().left() + 2;
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(left, star().top() + 2, star().right() - 1, star().bottom() - 2), markCorner(8), markCorner(8)), q);
    }
    if (tags) drawTagDots(c, o, 4.5f, tags);
    else if (hovered()) drawTagDot(c, o, 4.5f, withAlpha(quiet, 0.5f), false);
    if (starred) drawStar(c, star().center(), 5.5f, fav ? 0xffffd166 : withAlpha(quiet, 0.6f), fav);
  };
  const float rad = ctlCorner(6);
  SkRRect rr = SkRRect::MakeRectXY(b, rad, rad);
  SkPaint p;
  p.setAntiAlias(true);
  if (fRow) {  // the overview: a small picture, the name beside it
    drawBrowseRow(c, x.th, b, selected, hovered());
    const SkColor ink = browseInk(x.th, selected, x.th.ink);
    const float ph = b.height() - 4, pw = std::min(std::round(ph * 1.733f), b.width() * 0.31f);  // (in a slim column the name keeps its room)
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(8, 2, pw, ph), markCorner(3), markCorner(3)), true);
    // drawn at twice the size and scaled down, so lines and dots get smaller with the picture
    c->translate(8, 2);
    c->scale(0.5f, 0.5f);
    drawPicture(c, SkRect::MakeWH(pw * 2, ph * 2), PicArgs{fD, fS, fD.color, x.th, true});
    c->restore();
    const float ls = std::min(18.f, ph - 6);  // an effect's logo, before its name
    const float lg = !fD.inst && drawFxLogo(c, SkRect::MakeXYWH(pw + 14, std::round(b.centerY() - ls / 2), ls, ls), fD.type, fD.color) ? ls + 6 : 0;
    const float tw = b.width() - pw - lg - 19 - (tags || hovered() ? 40 + tagDotsWidth(tags) : starred ? 20 : 0);
    auto t = x.text.paragraph(fD.name, x.th.fs2, ink, tw, selected);
    if (t->getMaxIntrinsicWidth() > tw) t = x.text.paragraph(fD.name, x.th.fs1, ink, tw, selected);  // a long name a size smaller
    t->paint(c, pw + 16 + lg, b.centerY() - t->getHeight() / 2);
    star1();
    return;
  }
  p.setColor(x.th.flat ? x.th.strip : mix(x.th.panel, x.th.bg, hovered() ? 0.6f : 0.85f));
  c->drawRRect(rr, p);
  if (x.th.flat) drawBrowseCard(c, x.th, b, selected, hovered());
  drawPicture(c, SkRect::MakeXYWH(5, 5, b.width() - 10, b.height() - 30), PicArgs{fD, fS, fD.color, x.th, true});
  TextStyle one;  // one line, up to the colour mark
  one.size = x.th.fs1;
  one.color = x.th.ink;
  one.weight = 600;
  one.maxLines = 1;
  const float lg = !fD.inst && drawFxLogo(c, SkRect::MakeXYWH(5, b.height() - 21, 16, 16), fD.type, fD.color) ? 20 : 0;
  auto t = x.text.layout(fD.name, one, b.width() - 23 - lg);
  t->paint(c, 6 + lg, b.height() - 21);
  if (!x.th.flat || (was && !selected)) {
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(selected ? 2 : 1);
    p.setColor(selected ? x.th.accent : was ? 0xffffd166 : withAlpha(SK_ColorBLACK, 0.5f));
    c->drawRRect(x.th.flat ? SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), rad, rad) : rr, p);
  }
  p.setStyle(SkPaint::kFill_Style);
  p.setColor(fD.color);
  c->drawRect(SkRect::MakeXYWH(b.width() - 14, b.height() - 15, 8, 3), p);
  star1();
}

bool DeviceCard::pointer(const PointerEvent& e, SkPoint q) {
  if (const int phase = fGrab.step(e)) { if (onDrag) onDrag(this, phase, {e.x, e.y}); return true; }
  if (std::exchange(fGrab.let, false) && onLet) onLet();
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
  auto gap = [bar] {  // what stands together, set apart by a line
    View* l = bar->add<ui::Box>(ui::Box::Line);
    l->width(1).height(18).shrink(0);
    YGNodeStyleSetMargin(l->node(), YGEdgeHorizontal, 5);
    return l;
  };
  fBAll = bar->add<FaceButton>(FaceButton::Tab, "tab.all", "All", [this] { showTab(Everything); }, 0);
  fBAll->tip = "Instruments, effects, presets and samples together";
  fBInst = bar->add<FaceButton>(FaceButton::Tab, "tab.instruments", "Instruments", [this] { showTab(Instruments); }, kInstCol);
  fBFx = bar->add<FaceButton>(FaceButton::Tab, "tab.effects", "Effects", [this] { showTab(Effects); }, kFxCol);
  fGap = gap();
  fBPresets = bar->add<FaceButton>(FaceButton::Tab, "tab.presets", "Presets", [this] { showTab(Presets); }, kPresetCol);
  fBPresets->tip = "Every preset of every device in one list";
  fBLib = bar->add<FaceButton>(FaceButton::Tab, "tab.library", "Library", [this] { showTab(Library); }, kLibCol);  // shown once the app gives it
  fBLib->tip = "Your library: the device chains, presets, tracks and channels you saved";
  fBLib->setHidden(true);
  fBSamples = bar->add<FaceButton>(FaceButton::Tab, "tab.samples", "Samples", [this] { showTab(Samples); }, kSoundCol);  // shown once the app gives its page
  fBSamples->tip = "Your own samples and loops";
  fBSamples->setHidden(true);
  fBFiles = bar->add<FaceButton>(FaceButton::Tab, "tab.files", "Files", [this] { showTab(Files); }, kFileCol);  // shown once the app gives its page
  fBFiles->tip = "The folders of this computer, and your songs: fold one open and drag its tracks into this song";
  fBFiles->setHidden(true);
  fBSplice = bar->add<FaceButton>(FaceButton::Tab, "splice", "Splice", [this] { showTab(Splice); });  // shown once the app gives its page
  fBSplice->tip = "Your Splice sounds, and a search over all of Splice: drag a sound onto a track";
  fBSplice->setHidden(true);
  fBStash = bar->add<FaceButton>(FaceButton::Tab, "tab.stash", "Stash", [this] { showTab(Stash); }, kStashCol);  // shown once the app gives its page
  fBStash->tip = "Clips you keep out of the song, saved with it: drag one in here, or drag it back onto a track";
  fBStash->setHidden(true);
  fLine = gap();
  fMarkRow = bar->add<View>();
  fMarkRow->row().alignItems(1).gap(5).shrink(1);
  fFavTab = fMarkRow->add<MarkTab>("Favourites", 0xffffd166, true, [this] { showTab(Favourites); });
  fFavTab->tip = "Everything you gave a star: devices, presets and samples";
  for (int i = 0; i < kTags; ++i) {
    fTagTabs[i] = fMarkRow->add<MarkTab>(kTagColorNames[i], kTagColors[i], false, [this, i] { showTab(Tagged, i + 1); });
    fTagTabs[i]->onRight = [this, i] { tagMenu(i + 1, fTagTabs[i]); };
    fTagTabs[i]->onName = [this, i](const std::string& n) {
      fTags.rename(i + 1, n);
      if (saveTags) saveTags(fTags.toText());
      marksChanged();
    };
  }
  fAsk = bar->add<Label>("Choose an instrument", 2, Label::Ink, 600);
  fAsk->oneLine();
  fAsk->shrink(1);
  fAsk->setHidden(true);
  View* spacer = bar->add<View>();
  spacer->grow(1);
  fBAdd = bar->add<FaceButton>(FaceButton::Main, "", "Add", [this] { addSelected(); });
  fBClose = bar->add<Button>("Cancel", [this] { if (onClose) onClose(); });
  fBClose->tip = "Close without adding a track";
  fBClose->setHidden(true);
  fPill = addWinTab(this, bar, "Browser", [this] { if (onClose) onClose(); }, [this] { return ownItems(); });
  for (const bool right : {false, true}) {
    TabTool side;
    side.name = right ? "Right" : "Left";
    side.icon = right ? rightIcon : leftIcon;
    side.run = [this, right] { if (onPlace) onPlace(right ? BrowserAt::Right : BrowserAt::Left); };
    side.tip = right ? "Dock right of the song" : "Dock left of the song";
    View* b = fPill->addTool(std::move(side));
    (right ? fBRight : fBLeft) = b;
    b->setHidden(true);
  }
  TabTool fl;
  fl.name = "Own window";
  fl.icon = floatIcon;
  fl.run = [this] { if (onFloat) onFloat(!fFloating); };
  fl.tip = "Make the Browser a window of its own (or drag it up by its pill)";
  fBFloat = fPill->addTool(std::move(fl));
  // ---- the search and what belongs to the tab
  View* tools = add<View>();
  fTools = tools;
  tools->row().alignItems(1).gap(6).height(26);
  fSearch = tools->add<TextField>("", "Search devices", 260);
  YGNodeStyleSetFlexShrink(fSearch->node(), 1);  // a small window: the field gives way, not the buttons at the right end
  YGNodeStyleSetMinWidth(fSearch->node(), 120);
  fSearch->onChange = [this](const std::string& q) { setQuery(q); };
  fSearch->onEnter = [this](const std::string&) {
    if (!cardsMode()) {
      if (fLook.view == BrowseView::Columns) { if (!current()) step(0, 1); }
      else if (fList->selected() < 0 && fList->count()) fList->select(0);
      addSelected();
      return;
    }
    auto v = visibleCards();
    if (fSel) addSelected();
    else if (!v.empty() && onAdd) { const DeviceDef& d = v[0]->def(); used(d); onAdd(d); }
  };
  fBRecent = tools->add<FaceButton>(FaceButton::Key, "clock", "Recent", [this] { setOnly(Recents); });
  fBRecent->tip = "Show only the devices you added last, the newest first";
  fBPlug = tools->add<FaceButton>(FaceButton::Key, "plug", "Plug-ins", [this] { setOnly(Plugins); });
  fBPlug->tip = "Show only the plug-ins of this computer (VST3, CLAP, AU)";
  const char* kinds[3] = {"All devices", "Of instruments", "Of effects"};
  const char* kindPics[3] = {"all", "keys", "knob"};
  fKinds = tools->add<ChoiceBox>(6);
  for (int k = 0; k < 3; ++k) fBKind[k] = fKinds->add<FaceButton>(FaceButton::Choice, kindPics[k], kinds[k], [this, k] { setKind(k); });
  fToolGap = tools->add<View>();
  fToolGap->grow(1);
  fBListen = tools->add<FaceButton>(FaceButton::Tick, "speaker", "Listen on click", [this] { setListen(!fListen); });
  fBListen->tip = "One click plays an instrument's preset or a sample, while the song stands still. Your song stays as it is";
  fBSort = tools->add<FaceButton>(FaceButton::Drop, "sort", "Sort", [this] { sortMenu(); }, 0, "Sort");
  fBSort->tip = "The order: by name, last used, favourites, colour, kind or maker";
  fBGroups = tools->add<FaceButton>(FaceButton::Tick, "fill", "No groups", [this] { setGroups(!fGroups); });
  fBGroups->tip = "Everything in one single list";
  fSwitch = tools->add<ViewSwitch>();
  drive(fSwitch);
  // ---- the pages
  View* body = add<View>();
  body->row().grow(1).alignItems(3);
  fBody = body;
  fPage = body->add<View>();
  fPage->row().grow(1).alignItems(3);
  YGNodeStyleSetFlexBasis(fPage->node(), 0);
  fFacets = fPage->add<View>();
  fFacets->row().alignItems(3).shrink(0);
  auto facet = [this](const char* title, float w, ScrollView*& sc, FacetList*& f, std::string& on) {
    struct Column : BrowsePart {  // a line at its right end, where the next part begins
      void paint(SkCanvas* c, const Ctx& x) override { SkPaint p; p.setColor(x.th.line); c->drawRect(SkRect::MakeXYWH(bounds().right() - 1, 0, 1, bounds().height()), p); }
    };
    View* col = fFacets->add<Column>();
    col->width(w);
    YGNodeStyleSetPadding(col->node(), YGEdgeRight, 1);
    const bool snd = &on == &fGroupOn;
    PartHead* h = fFacetHead[snd] = col->add<PartHead>([this, snd, title, &sc] {
      PartHead* h = fFacetHead[snd];
      sc->setHidden(h->open());
      h->set(title, h->count(), !h->open());
    });
    h->set(title, -1, true);
    sc = col->add<ScrollView>();
    sc->grow(1);
    YGNodeStyleSetFlexBasis(sc->node(), 0);
    f = sc->content()->add<FacetList>();
    f->onPick = [this, &on](const std::string& id) { on = id; later(); };
  };
  facet("Device", 172, fDevScroll, fByDev, fDevOn);
  facet("Sound", 158, fGroupScroll, fByGroup, fGroupOn);
  fListPart = fPage->add<BrowsePart>();
  fListPart->grow(1);
  YGNodeStyleSetFlexBasis(fListPart->node(), 0);
  auto list = std::make_unique<BrowseList>(&fPics);  // (the heading shows the names of its columns)
  fList = list.get();
  fPartHead = fListPart->add<ListHead>(&fList->cols, [this] { fShut = !fShut; showPages(); });
  fHead = fPartHead->table();
  fPath = fListPart->add<PathLine>();
  fPath->onPick = [this](const std::string&) {  // everything in this tab again
    fDevOn.clear();
    fGroupOn.clear();
    if (fGroup.empty()) later(); else setGroup("");
  };
  fScroll = fListPart->add<ScrollView>();
  fScroll->grow(1);
  YGNodeStyleSetFlexBasis(fScroll->node(), 0);
  fGrid = fScroll->content();
  fListCol = fListPart->add<View>();
  fListCol->grow(1).alignItems(3);
  YGNodeStyleSetFlexBasis(fListCol->node(), 0);
  fUpper = fListCol->add<View>();  // the Gallery's large picture stands here
  fUpper->row().alignItems(3).grow(1);
  YGNodeStyleSetFlexBasis(fUpper->node(), 0);
  fHint = fListCol->add<View>();
  fHint->gap(4).shrink(0);
  fListScroll = fListCol->add<ScrollView>();
  fListScroll->grow(1);
  YGNodeStyleSetFlexBasis(fListScroll->node(), 0);
  fEmpty = fListScroll->content()->add<Label>("", 2, Label::Mut);
  YGNodeStyleSetMargin(fEmpty->node(), YGEdgeAll, 12);
  fListScroll->content()->addChild(std::move(list));
  fList->cell = [this](const BrowseItem& it, int col) { return cellText(it, col); };
  fHead->onSort = [this](int col) {
    const Sort by = col == TableHead::kStar ? Starred : col == 1 ? Kind : col == 2 ? Maker : col == 3 ? Count : Name;
    setSort(by, fSort == by ? !fBack : false);
  };
  fHead->onWidth = [this](int col, float w, bool done) { BrowseLook l = fLook; l.wide[col] = w; change(l, done); };
  fHead->onMenu = [this](SkPoint at) {
    if (!window()) return;
    std::vector<ui::MenuItem> m;
    for (int k = 1; k < (int)fList->cols.all.size(); ++k) {
      ui::MenuItem i{fList->cols.all[(size_t)k].name, [this, k] { BrowseLook l = fLook; l.off ^= 1u << k; change(l); }};
      i.check = i.keep = true;
      i.checked = !(fLook.off & (1u << k));
      m.push_back(std::move(i));
    }
    m.push_back({"-"});
    m.push_back({"All columns as they were", [this] { BrowseLook l = fLook; l.off = 0; std::fill(std::begin(l.wide), std::end(l.wide), 0.f); change(l); }});
    openMenu(*window(), std::move(m), at);
  };
  fList->onClick = [this](int i, int clicks) {
    focus();
    if (clicks < 2) { pickItem(i); return; }
    fList->select(i);
    addSelected();
  };
  auto away = [this](const BrowseItem& it, int phase, SkPoint win) {
    if (it.kind == BrowseItem::Sound) {  // a sample goes onto a track
      if (sounds.drag && !fAskOn && !changing()) sounds.drag(it.path, it.name, phase, win);
    } else if (it.kind == BrowseItem::Saved) {
      if (!fLib.drag || fAskOn || changing()) return;
      if (phase == 1 && !fHeld && onHush) onHush();
      fHeld = phase == 1;
      fLib.drag(it, phase, win);
      if (!fHeld && fRebuild) later();
    } else if (it.def) drag(*it.def, it.kind == BrowseItem::Preset ? it.preset : "", phase, win);
  };
  fList->onLet = [this] { letGo(); };
  fList->onDrag = away;
  fList->onStar = [this](int i) { const BrowseItem it = *fList->at(i); favItem(it, !it.fav); };
  fList->onDot = [this](int i, SkPoint at) { tagAt(*fList->at(i), at); };
  fList->onMenu = [this](int i, SkPoint at) { fList->select(i); info(); itemMenu(*fList->at(i), at); };
  fColumns = fListPart->add<ColumnsView>(&fPics);
  fColumns->grow(1);
  YGNodeStyleSetFlexBasis(fColumns->node(), 0);
  fColumns->ask = [this](const std::vector<const ColNode*>& path) { return columnNodes(path); };
  fColumns->onPick = [this](const ColNode& n, int clicks) {
    focus();
    info();
    if (n.item) useItem(BrowseItem(n.it), clicks > 1);
  };
  fColumns->onBack = [this] { info(); };
  fColumns->onLet = [this] { letGo(); };
  fColumns->onDrag = [away](const ColNode& n, int phase, SkPoint win) { away(n.it, phase, win); };
  fColumns->onStar = [this](const ColNode& n) { favItem(n.it, !n.it.fav); };
  fColumns->onDot = [this](const ColNode& n, SkPoint at) { tagAt(n.it, at); };
  fColumns->onMenu = [this](const ColNode& n, SkPoint at) { info(); if (n.item) itemMenu(n.it, at); };
  fColumns->onColumn = [this](float w, bool done) { BrowseLook l = fLook; l.column = w; change(l, done); };
  fPane = body->add<PreviewPane>(&fPics);
  fPane->onHide = [this] { fSwitch->onPane(fLook.view); };
  fPane->onUse = [this] { addSelected(); };
  fPane->onHear = [this] { if (fPane->shown().has) hearItem(BrowseItem(fPane->shown().it)); };
  fPane->onStar = [this] { const BrowseItem it = fPane->shown().it; favItem(it, !it.fav); info(); };
  fFoot = add<View>();
  fFoot->row().alignItems(1).gap(8).shrink(0);
  fInfo = fFoot->add<Label>("", 1, Label::Lab);
  fInfo->lines(1).grow(1).shrink(1);
  YGNodeStyleSetFlexBasis(fInfo->node(), 0);
  // the panel's own buttons, at the right end of the star and the colours: it has no room for the pill
  fSideBtns = fMarkRow->add<View>();
  fSideBtns->row().alignItems(1).justify(2).gap(1).grow(1);
  fSideBtns->setHidden(true);
  fSideView = fSideBtns->add<ViewSwitch>();
  fSideView->setBrief(true);
  drive(fSideView);
  fBGear = fSideBtns->add<FaceButton>(FaceButton::Tab, "sliders", "", [this] {
    const SkRect r = fBGear->winRect();
    if (window()) openMenu(*window(), ownItems(), {r.left(), r.bottom() + 2});
  }, 0, "Browser menu");
  fBGear->tip = "Left, right or own window, the views, one list without groups";
  fBShut = fSideBtns->add<FaceButton>(FaceButton::Tab, "cross", "", [this] { if (onClose) onClose(); }, 0, "Close the Browser");
  fBShut->tip = "Close the Browser";
  for (FaceButton* b : {fBGear, fBShut}) b->width(24);
  edges();
  lightLook();
  setMode(false);
}

// the parts run from edge to edge, the rows of buttons keep off them
void BrowserDrawer::edges() {
  for (View* v : {fBody, (View*)fPane}) YGNodeStyleSetMargin(v->node(), YGEdgeHorizontal, v == fPane && fPane->parent() != this ? 0 : fSlim ? -8 : -7);  // (a window keeps its own thin line)
}

// ------------------------------------------------------------------------------------------------- the panel beside the song
void BrowserDrawer::offerViews() {  // a page of the app's has the views its own switch has
  const auto j = fJoined.find(fTab);
  if (!pageMode()) fSideView->offer(~0u, true);
  else if (j != fJoined.end()) fSideView->offer(j->second.sw->views(), j->second.sw->hasPane());
  else fSideView->offer(BrowseLook::bit(BrowseView::List), false);
  fSideView->show(fLook);
}

std::vector<ui::MenuItem> BrowserDrawer::ownItems() {  // the pill's gear, the panel's own button
  std::vector<ui::MenuItem> m;
  auto tick = [&m](const std::string& name, bool on, std::function<void()> run) {
    ui::MenuItem i{name, std::move(run)};
    i.check = true;
    i.checked = on;
    m.push_back(std::move(i));
  };
  if (canSide && canSide() && onPlace && place) {
    for (const auto& [name, at] : {std::pair<const char*, BrowserAt>{"Left", BrowserAt::Left}, {"Right", BrowserAt::Right}, {"Own window", BrowserAt::Window}})
      tick(name, place() == at, [this, at] { onPlace(at); });
  } else if (onFloat) tick("Own window", fFloating, [this] { onFloat(!fFloating); });
  if (!m.empty()) m.push_back({"-"});
  for (auto& i : fSideView->items()) m.push_back(std::move(i));  // (it knows what this tab can show)
  if (!pageMode()) {
    m.push_back({"-"});
    tick("No groups", !fGroups, [this] { setGroups(!fGroups); });
  }
  return m;
}

void BrowserDrawer::setSlim(bool on) {
  const bool side = canSide && canSide();  // a dock alone has no place beside the song
  for (View* b : {fBLeft, fBRight}) b->setHidden(!side);
  fBFloat->setHidden(side);
  if (on == fSlim) return;
  fSlim = on;
  (on ? fWide : fNarrow) = fLook;
  const BrowseLook l = on ? fNarrow : fWide;
  fPill->setHidden(on);
  if (fPill->rowRoom) fPill->rowRoom->setHidden(on);
  if (ui::View::alive(fPill->lead)) fPill->lead->setHidden(on);  // beside the song the tabs need the whole row
  fSideBtns->setHidden(!on);
  fGap->setHidden(on);
  fBar->gap(on ? 0 : 6);
  fMarkRow->gap(on ? 1 : 5);
  padding(on ? kSlimPad : 8, 8);
  edges();
  fInfo->lines(on ? 2 : 1);
  YGNodeStyleSetMinWidth(fSearch->node(), on ? 90 : 120);
  if (on) fSearch->grow(1); else fSearch->grow(0);
  fTools->gap(on ? 2 : 6);
  for (FaceButton* b : {fBRecent, fBPlug, fBKind[0], fBKind[1], fBKind[2], fBListen, fBSort}) b->setBrief(on);
  fKinds->gap(on ? 0 : 6);
  fToolGap->setHidden(on);
  // Add stands under the list
  View* to = on ? fFoot : fBar;
  std::unique_ptr<View> add = fBAdd->parent()->takeChild(fBAdd);
  to->addChild(std::move(add));
  if (!on) {
    std::vector<View*> o;
    for (auto& k : fBar->children()) {
      if (k.get() == fBAdd) continue;
      if (k.get() == fBClose) o.push_back(fBAdd);
      o.push_back(k.get());
    }
    fBar->orderChildren(o);
  }
  fBGroups->setHidden(on);
  fBriefTabs = on;
  for (auto* t : fTagTabs) t->setBrief(on);
  fFavTab->setBrief(on);
  slimTabs();
  for (auto& [tab, f] : fSlimPages) f(on);
  fColumns->setSlim(on);
  const BrowseLook was = fLook;
  fLook = l;
  if (l != was) {
    fList->setView(l.view, l.size);
    fColumns->setColumn(l.column);
    setHead();
    for (auto& [tab, j] : fJoined) { j.sw->show(l); if (j.look) j.look(l); }
  }
  fListOf.clear();
  if (!on) fList->foldAll(false);
  lightLook();
  later();
  invalidate();
}

void BrowserDrawer::setSlimWidth(float w) {
  if (w == fSlimW) return;
  fSlimW = w;
  if (fSlim) slimTabs();
}

// the tabs' names. In the panel beside the song as many as it has room for (Ilja, 26 Dec 2026): the open tab's always,
// then Instruments and Effects, then every tab's; what is left over goes between them. Everywhere else all of them
void BrowserDrawer::slimTabs() {
  constexpr float kPic = 23, kMost = 12;  // a picture alone; the most room a name gets on top of its least
  std::vector<FaceButton*> tabs;
  for (FaceButton* b : {fBAll, fBInst, fBFx, fBPresets, fBLib, fBSamples, fBFiles, fBSplice, fBStash}) {
    if (!b->hidden()) tabs.push_back(b);
    else { b->setTight(0); b->setBrief(fBriefTabs, kPic); }
  }
  if (!fSlim) {
    for (auto* b : tabs) { b->setTight(0); b->setBrief(fBriefTabs && !b->on(), 26); }  // (a narrow window: the open one's)
    return;
  }
  const float room = fSlimW - 2 * kSlimPad;
  int names = 0;  // 0 the open one's, 1 Instruments and Effects too, 2 all
  auto named = [&](FaceButton* b, int n) { return n == 2 || b->on() || (n == 1 && (b == fBInst || b == fBFx)); };
  auto need = [&](int n) { float w = 0; for (auto* b : tabs) w += named(b, n) ? b->tightWidth() : kPic; return w; };
  for (int n : {1, 2}) if (need(n) <= room) names = n;
  int shown = 0;
  for (auto* b : tabs) shown += named(b, names);
  const float more = shown ? std::clamp(std::floor((room - need(names)) / shown), 0.f, kMost) : 0;
  for (auto* b : tabs) {
    const bool on = named(b, names);
    b->setTight(on ? b->tightWidth() + more : 0);
    b->setBrief(!on, kPic);
  }
}

// ------------------------------------------------------------------------------------------------- view, order, groups
void BrowserDrawer::setView(BrowseView v) {
  BrowseLook l = fLook;
  l.view = v;
  change(l);
}
void BrowserDrawer::setCards(bool full) {
  BrowseLook l = fLook;
  l.view = full ? BrowseView::Pictures : BrowseView::Overview;
  if (full) l.size = std::max(l.size, 124.f);
  change(l);
}

void BrowserDrawer::drive(ViewSwitch* s) {
  s->onView = [this](BrowseView v) { setView(v); };
  s->onSize = [this](float z, bool done) { BrowseLook l = fLook; l.size = z; change(l, done); };
  s->onPane = [this](BrowseView v) { BrowseLook l = fLook; l.panes ^= BrowseLook::bit(v); change(l); };
}

void BrowserDrawer::join(Tab t, ViewSwitch* s, std::function<void(const BrowseLook&)> look) {
  drive(s);
  s->show(fLook);
  if (look) look(fLook);
  fJoined[t] = {s, std::move(look)};
  offerViews();
}

void BrowserDrawer::change(const BrowseLook& l, bool done) {
  const BrowseLook was = fLook;
  fLook = l;
  fSizing = !done;
  if (l != was) {
    fList->setView(l.view, l.size);
    fColumns->setColumn(l.column);
    setHead();
    fSwitch->show(l);
    fSideView->show(l);
    for (auto& [tab, j] : fJoined) { j.sw->show(l); if (j.look) j.look(l); }
    if (l.view != was.view || l.pane() != was.pane()) lightLook();
  }
  if (done) keepLook();
  // a hidden column or a width is only drawn anew; another view, size or preview needs other rows
  if (l.view != was.view) { fListOf.clear(); later(); }
  else if (l.size != was.size || l.pane() != was.pane() || (done && l.view == BrowseView::Pictures)) later();
}
void BrowserDrawer::setSort(Sort s, bool back) { if (s != fSort || back != fBack) { fSort = s; fBack = back; lookChanged(); } }
void BrowserDrawer::setGroups(bool on) { if (on != fGroups) { fGroups = on; fGroup.clear(); lookChanged(); } }

void BrowserDrawer::lookChanged() {
  lightLook();
  keepLook();
  fListOf.clear();  // from the top again
  later();          // (a heading or a menu may have asked for it)
}

void BrowserDrawer::keepLook() {
  const BrowseLook &own = fSlim ? fWide : fLook, &panel = fSlim ? fLook : fNarrow;
  if (saveLook) saveLook(std::to_string((int)own.view) + " " + std::to_string((int)fSort) + " " + std::to_string((int)fBack) + " " + std::to_string((int)fGroups) + " " + own.text() + " | " + std::to_string((int)panel.view) + " " + panel.text());
}

void BrowserDrawer::setLook(const std::string& s) {
  if (fSlim) return;  // (read at the start, before anything is open)
  if (const size_t bar = s.find('|'); bar != std::string::npos) {  // the panel's own
    std::istringstream in(s.substr(bar + 1));
    int v = 0;
    std::string more;
    if (in >> v && v >= 0 && v <= (int)BrowseView::Gallery && v != 2 && std::getline(in, more)) {
      fNarrow = panelLook();
      fNarrow.view = (BrowseView)v;
      fNarrow.read(more);
    }
  }
  int v = 0, o = 0, back = 0, g = 1;
  std::istringstream in(s.substr(0, s.find('|')));
  in >> v >> o >> back >> g;
  if (v < 0 || v > (int)BrowseView::Gallery || o < Usual || o > Count) return;
  std::string more;
  std::getline(in, more);
  if (v == 2) { v = (int)BrowseView::Pictures; fLook.size = 124; }  // (the large pictures of before)
  fLook.view = (BrowseView)v;
  fLook.read(more);
  fList->setView(fLook.view, fLook.size);
  fColumns->setColumn(fLook.column);
  setHead();
  for (auto& [tab, j] : fJoined) { j.sw->show(fLook); if (j.look) j.look(fLook); }
  fSort = (Sort)o;
  fBack = back != 0;
  fGroups = g != 0;
  lightLook();
  later();
}

void BrowserDrawer::lightLook() {
  fSwitch->show(fLook);
  fSideView->show(fLook);
  fHead->setSort(fSort == Name ? 0 : fSort == Kind ? 1 : fSort == Maker ? 2 : fSort == Count ? 3 : fSort == Starred ? TableHead::kStar : -1, fBack);
  fBGroups->setOn(!fGroups);
  fBSort->tip = fSlim && fSort != Usual ? std::string("Sorted by: ") + kSortNames[fSort] : "The order: by name, last used, favourites, colour, kind or maker";
  fBSort->setText(fSort == Usual ? "Sort" : std::string(kSortNames[fSort]) + (fBack ? " \xE2\x86\x91" : ""));
  fBSort->setOn(fSort != Usual);
  relayout();
}

void BrowserDrawer::sortMenu() {
  if (!window()) return;
  const char* long_[] = {"Usual order", "Name", "Last used first", "Favourites first", "Colour tag", "Kind", "Maker or device", "Most presets first"};
  std::vector<ui::MenuItem> items;
  for (int k = Usual; k <= Count; ++k) {
    ui::MenuItem m{long_[k], [this, k] { setSort((Sort)k, k == Usual ? false : fBack); }};
    m.check = true;
    m.checked = fSort == k;
    items.push_back(std::move(m));
  }
  items.push_back({"-"});
  ui::MenuItem b{"The other way round", [this] { setSort(fSort == Usual ? Name : fSort, !fBack); }};
  b.check = true;
  b.checked = fBack;
  items.push_back(std::move(b));
  const SkRect r = fBSort->winRect();
  openMenu(*window(), std::move(items), {r.left(), r.bottom() + 2});
}

// in the order the user picked, equal ones by name. Without groups the usual order would jump between kinds: by name then
void BrowserDrawer::order(std::vector<BrowseItem>& v) const {
  if (!ordered()) return;
  struct Key { int n; std::string a, name; size_t i; };
  std::map<const DeviceDef*, int> used;
  if (fSort == Recently)
    for (auto& it : v) if (it.def && !used.count(it.def)) used[it.def] = (int)(std::find(fRecent.begin(), fRecent.end(), markOf(*it.def)) - fRecent.begin());
  std::vector<Key> k;
  k.reserve(v.size());
  for (size_t i = 0; i < v.size(); ++i) {
    const BrowseItem& it = v[i];
    Key q{0, "", lower(it.name), i};
    if (fSort == Recently) q.n = it.def ? used[it.def] : 1 << 20;
    else if (fSort == Starred) q.n = !it.fav;
    else if (fSort == Colour) q.n = it.tags ? firstTag(it.tags) : kTags + 1;
    else if (fSort == Kind) q.a = lower(it.kind == BrowseItem::Preset ? it.group : it.sub);
    else if (fSort == Maker) {
      if (it.kind == BrowseItem::Preset) q.a = lower(it.sub);
      else if (it.def && it.def->plug()) q.a = lower(plugMaker(*it.def));
      else q.a = "fortuan";
    } else if (fSort == Count) q.n = it.kind == BrowseItem::Device ? -presetsIn(*it.def) : 1;
    k.push_back(std::move(q));
  }
  std::sort(k.begin(), k.end(), [this](const Key& x, const Key& y) {
    if (x.n != y.n) return (x.n < y.n) != fBack;
    if (x.a != y.a) return (x.a < y.a) != fBack;
    if (x.name != y.name) return (x.name < y.name) != (fBack && fSort <= Name);
    return x.i < y.i;
  });
  std::vector<BrowseItem> o;
  o.reserve(v.size());
  for (auto& q : k) o.push_back(std::move(v[q.i]));
  v = std::move(o);
}

// ------------------------------------------------------------------------------------------------- the dock's drawer, or a window
void BrowserDrawer::placeTags() {
  auto wide = [](const std::string& s, int n) { return 38 + 6.9f * std::min<size_t>(s.size(), 18) + (n ? 5 + 7.5f * std::to_string(n).size() : 0); };
  const int stars = (int)(fFav.size() + fTags.favs().size()) + (sounds.count ? sounds.count(true, 0) : 0);
  float need = fAskOn ? 200 + 30 + 150 + 330 : 478 + 8 * 5 + 218 + (fFiles ? 72 : 0) + (fSplice ? 76 : 0) + (fStash ? 74 : 0) + (fBLib && !fBLib->hidden() ? 86 : 0);  // measured: the tabs before them, the gaps, Add and the pill
  need += wide("Favourites", stars);
  for (int i = 1; i <= kTags && !fAskOn; ++i) need += wide(fTags.name(i), fTags.count(i) + (sounds.count ? sounds.count(false, i) : 0));
  const bool two = fSlim || need > space().width();
  if (fAskOn) {  // a narrow window asks in the search field, and the pill's X is the way out
    fAsk->setHidden(two);
    fBClose->setHidden(two);
    if (two && fTab == Instruments) fSearch->setPlaceholder("Choose an instrument");
  }
  // a window too narrow for all the names keeps the pictures, as the panel does
  const float w = space().width();
  const bool briefTools = fSlim || w < 1000;
  fBriefTabs = fSlim || (!fAskOn && w < 580 + (fFiles ? 72 : 0) + (fSplice ? 76 : 0) + (fStash ? 74 : 0) + (fBLib->hidden() ? 0 : 86));
  slimTabs();
  for (FaceButton* b : {fBRecent, fBPlug, fBKind[0], fBKind[1], fBKind[2], fBListen, fBSort}) b->setBrief(briefTools);
  fBGroups->setBrief(briefTools && !fSlim);
  for (auto* t : fTagTabs) t->setBrief(tight());
  fFavTab->setBrief(tight());
  fSwitch->setHidden(fSlim);  // the panel's stands beside the gear, for every tab
  fSwitch->setBrief(space().width() < 720);  // no room beside the search field: one button
  if (two == fTwoRows) return;
  fTwoRows = two;
  View* from = fMarkRow->parent();
  std::unique_ptr<View> v = from->takeChild(fMarkRow);
  View* to = two ? (View*)this : fBar;
  to->addChild(std::move(v));
  std::vector<View*> o;
  for (auto& k : to->children()) {
    if (k.get() == fMarkRow) continue;
    if (two && k.get() == fTools) o.push_back(fMarkRow);
    o.push_back(k.get());
    if (!two && k.get() == fLine) o.push_back(fMarkRow);
  }
  to->orderChildren(o);
  fLine->setHidden(two);
  fMarkRow->shrink(two ? 0 : 1);
}

SkSize BrowserDrawer::space() const { return onSize ? onSize() : window() ? window()->size() : SkSize{1280, 800}; }

void BrowserDrawer::setFloating(bool on) {
  if (on == fFloating) return;
  fFloating = on;
  fPull = 0;
  fBFloat->tip = on ? "Dock the Browser again" : "Own window (or drag it up by its name)";
  fBFloat->setOn(on);
  later();
}

// in the dock an empty place or the pill, dragged, pulls it out (of the panel: an empty place in its two rows of tabs); a
// window of its own is moved by Window, which docks it again at the edge of the app (DevicesDock::edgeAt)
bool BrowserDrawer::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.button == 0 && !fFloating && (!fSlim || p.y() < fMarkRow->frame().bottom()) && onPull) { fPull = 1; fGrab = p; return true; }
  if (!fPull) return false;
  const SkRect w = winRect();
  const float k = winScale();
  if (e.kind == PointerEvent::Move) {
    if (fPull == 1 && std::hypot(p.x() - fGrab.x(), p.y() - fGrab.y()) < 10) return true;
    const bool first = fPull == 1;
    onPull({w.left() + p.x() * k, w.top() + p.y() * k}, fGrab, false);
    if (first) fPull = 2;
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    if (fPull == 2) onPull({w.left() + p.x() * k, w.top() + p.y() * k}, fGrab, true);
    fPull = 0;
  }
  return true;
}

void BrowserDrawer::paint(SkCanvas* c, const Ctx& x) {
  if (window() && (space() != fFit || fPlugV != Catalog::pluginsVersion()) && !fRebuild) { fFit = window()->size(); later(); }  // another window size: other columns; or a scan found plug-ins
  SkRect b = bounds();
  SkPaint p;
  p.setAntiAlias(true);
  const float round = fSlim ? 0 : windowCorner();
  if (fSlim) {  // on the panel's ground
  } else if (x.th.flat) {  // a panel: one grey (or glass), one thin line around it (a window of its own draws its line itself)
    p.setColor(winBody(x.th.panel));
    c->drawRRect(SkRRect::MakeRectXY(b, windowCorner(), windowCorner()), p);
    if (!fFloating) {
      p.setColor(x.th.line);
      p.setStyle(SkPaint::kStroke_Style);
      p.setStrokeWidth(1);
      c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), windowCorner(), windowCorner()), p);
      p.setStyle(SkPaint::kFill_Style);
    }
  } else {
    p.setColor(winBody(mix(x.th.chrome, x.th.bg, 0.5f)));
    c->drawRRect(SkRRect::MakeRectXY(b, windowCorner(), windowCorner()), p);
    p.setColor(withAlpha(SK_ColorWHITE, x.th.light ? 0.5f : 0.06f));
    c->drawRect(SkRect::MakeXYWH(windowCorner(), 0.5f, b.width() - 2 * windowCorner(), 1), p);
  }
  if (fTab == Favourites || fTab == Tagged) {  // the user's own tabs stand on their colour, so it is plain that this is not the whole browser
    const SkColor col = fTab == Favourites ? 0xffffd166 : kTagColors[fTag - 1];
    const float y = (fTwoRows ? fMarkRow : fBar)->frame().bottom() + 2;
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(b, round, round), true);
    if (!x.th.flat) {  // (the flat look keeps the panel's grey: the line and the filled tab carry the colour)
      p.setColor(withAlpha(col, 0.07f));
      c->drawRect(SkRect::MakeLTRB(0, y, b.width(), b.height()), p);
    }
    p.setColor(withAlpha(col, 0.9f));
    c->drawRect(SkRect::MakeXYWH(0, y, b.width(), 2), p);
    c->restore();
  }
}

void BrowserDrawer::setLibrary(BrowserLibrary l) {
  fLib = std::move(l);
  fBLib->setHidden(!fLib.list);
}

void BrowserDrawer::showSaved(const std::string& key) {
  fSearch->setValue("");
  fQuery.clear();
  showTab(Library);
  for (int i = 0; i < (int)fList->count(); ++i) {
    if (fList->at(i)->key != key) continue;
    fList->select(i);
    const SkRect r = fList->row(i);
    fListScroll->scrollTo(std::max(0.f, r.top() + fList->frame().top() - BrowseList::kHead));
    info();
    return;
  }
}

void BrowserDrawer::savedRenamed(const std::string& from, const std::string& to) {
  fTags.moved(from, to);
  if (saveTags) saveTags(fTags.toText());
  lightTabs();
  libraryChanged();
}

void BrowserDrawer::setSamplesView(std::unique_ptr<View> v) {
  if (fSamples) return;
  fBSamples->setHidden(false);
  fSamples = fBody->addChild(std::move(v));
  fSamples->grow(1);
  YGNodeStyleSetFlexBasis(fSamples->node(), 0);
  fSamples->setHidden(fTab != Samples);
}

void BrowserDrawer::setFilesView(std::unique_ptr<View> v, std::function<void()> shown) {
  if (fFiles) return;
  fFilesShown = std::move(shown);
  fBFiles->setHidden(false);
  fFiles = fBody->addChild(std::move(v));
  fFiles->grow(1);
  YGNodeStyleSetFlexBasis(fFiles->node(), 0);
  fFiles->setHidden(fTab != Files);
}

void BrowserDrawer::dropFilesView() {
  if (!fFiles) return;
  if (fTab == Files) showTab(Instruments);
  fBFiles->setHidden(true);
  fJoined.erase(Files);
  fSlimPages.erase(Files);
  fBody->removeChild(fFiles);
  fFiles = nullptr;
  fFilesShown = nullptr;
  filesSearch = nullptr;
}

void BrowserDrawer::setSpliceView(std::unique_ptr<View> v, std::function<void()> shown) {
  if (fSplice) return;
  fSpliceShown = std::move(shown);
  fBSplice->setHidden(false);
  fSplice = fBody->addChild(std::move(v));
  fSplice->grow(1);
  YGNodeStyleSetFlexBasis(fSplice->node(), 0);
  fSplice->setHidden(fTab != Splice);
}

void BrowserDrawer::dropSpliceView() {
  if (!fSplice) return;
  if (fTab == Splice) showTab(Instruments);
  fBSplice->setHidden(true);
  fSlimPages.erase(Splice);
  fBody->removeChild(fSplice);
  fSplice = nullptr;
  fSpliceShown = nullptr;
  spliceSearch = nullptr;
}

void BrowserDrawer::setStashView(std::unique_ptr<View> v, std::function<void()> shown) {
  if (fStash) return;
  fStashShown = std::move(shown);
  fBStash->setHidden(false);
  fStash = fBody->addChild(std::move(v));
  fStash->grow(1);
  YGNodeStyleSetFlexBasis(fStash->node(), 0);
  fStash->setHidden(fTab != Stash);
}

void BrowserDrawer::dropStashView() {
  if (!fStash) return;
  if (fTab == Stash) showTab(Instruments);
  fBStash->setHidden(true);
  fJoined.erase(Stash);
  fSlimPages.erase(Stash);
  fBody->removeChild(fStash);
  fStash = nullptr;
  fStashShown = nullptr;
  stashSearch = nullptr;
}

void BrowserDrawer::dropSamplesView() {
  sounds = BrowserSounds();
  samplesSearch = nullptr;
  if (!fSamples) return;
  if (fTab == Samples) showTab(Instruments);
  fBSamples->setHidden(true);
  fJoined.erase(Samples);
  fSlimPages.erase(Samples);
  fBody->removeChild(fSamples);
  fSamples = nullptr;
}

void BrowserDrawer::showTab(Tab t, int tag) {
  if ((t == Samples && !fSamples) || (t == Files && !fFiles) || (t == Splice && !fSplice) || (t == Stash && !fStash) || (t == Library && !fLib.list)) return;
  if (t == Tagged && (tag < 1 || tag > kTags)) return;
  if (onHush && !deviceMode()) onHush();
  const bool same = t == fTab && tag == fTag;
  fTab = t;
  fTag = t == Tagged ? tag : 0;
  if (!same) fShut = false;
  if (!fAskOn && !changing() && fLast != std::pair<Tab, int>(fTab, fTag)) {
    fLast = {fTab, fTag};
    if (saveTab) saveTab(std::to_string((int)fTab) + " " + std::to_string(fTag));
  }
  if (t == Instruments || t == Effects) fInst = t == Instruments;
  const bool dev = deviceMode(), page = pageMode();
  if (fSamples) fSamples->setHidden(t != Samples);
  if (fFiles) fFiles->setHidden(t != Files);
  if (fSplice) fSplice->setHidden(t != Splice);
  if (fStash) fStash->setHidden(t != Stash);
  fTools->setHidden(page);  // that page has its own search
  fFoot->setHidden(page);
  fBAdd->setHidden(page);
  fBRecent->setHidden(!dev);
  fBPlug->setHidden(!dev);
  kinds();
  fSearch->setPlaceholder(dev ? "Search devices" : t == Presets ? "Search presets" : t == Everything ? "Search everything" : t == Library ? "Search your library" : "Search in here");
  fGroup.clear();
  fSel = nullptr;
  if (t == Samples) { if (sounds.shown) sounds.shown(); fSamples->focus(); }
  if (t == Files) { if (fFilesShown) fFilesShown(); fFiles->focus(); }
  if (t == Splice) { if (fSpliceShown) fSpliceShown(); fSplice->focus(); }
  if (t == Stash) { if (fStashShown) fStashShown(); fStash->focus(); }
  lightTabs();
  offerViews();
  rebuild();
  if (page && onHeight) onHeight(t != Samples ? -1 : std::max(fListH, 340.f));  // Files: the tracks stay in view, things are dragged onto them
  invalidate();
  relayout();
}

void BrowserDrawer::setLastTab(const std::string& s) {
  int t = 0, tag = 0;
  std::istringstream(s) >> t >> tag;
  if (t < Instruments || t > Stash || (t == Tagged && (tag < 1 || tag > kTags))) return;
  fLast = {(Tab)t, t == Tagged ? tag : 0};
}

void BrowserDrawer::setMode(bool inst) { showTab(inst ? Instruments : Effects); }

// a new track wants an instrument, a device in exchange its own kind: then only that kind is offered
void BrowserDrawer::kinds() {
  const bool bound = fAskOn || changing();
  fKinds->setHidden(fTab != Presets || bound);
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
  fBFiles->setHidden(!fFiles || !was.empty());
  fBLib->setHidden(!fLib.list || !was.empty());
  fBSplice->setHidden(!fSplice || !was.empty());
  fBStash->setHidden(!fStash || !was.empty());
  slimTabs();
  fBAll->setHidden(!was.empty());
  for (auto* c : fCardsV) {
    c->was = wasThere(c->def());
    c->invalidate();
    if (c->was) select(c);
  }
  if (was.empty()) fKind = 0;
  kinds();
  lightTabs();
  if (!cardsMode()) rebuild();
  info();
  relayout();
}

void BrowserDrawer::step(int dx, int dy) {
  if (!cardsMode()) {
    if (fLook.view == BrowseView::Columns) { fColumns->step(dx, dy); return; }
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
  else tryIt(best->def(), "", false);
}

void BrowserDrawer::setQuery(const std::string& q) {
  if (fSearch->value() != q) fSearch->setValue(q);  // words that came from elsewhere (the quick add window) stand in the field
  fQuery = lower(q);
  if (!q.empty()) fShut = false;
  if (!pageMode()) rebuild();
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
  fColumns->mark(markOf(d), on, fTags.of(markOf(d)));
  info();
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

void BrowserDrawer::setAsk(bool newTrack) {
  if (fAskOn == newTrack) return;
  fAskOn = newTrack;
  fAsk->setHidden(!newTrack);
  fBFx->setHidden(newTrack);
  fBSamples->setHidden(!fSamples || newTrack);
  fBFiles->setHidden(!fFiles || newTrack);
  fBLib->setHidden(!fLib.list || newTrack);
  fBSplice->setHidden(!fSplice || newTrack);
  fBStash->setHidden(!fStash || newTrack);
  slimTabs();
  fBAll->setHidden(newTrack);
  for (auto* t : fTagTabs) t->setHidden(newTrack);  // (the question needs its room in a small window)
  if (!newTrack) fKind = 0;
  kinds();
  lightTabs();
  fBAdd->setText(newTrack ? "Add track" : "Add");
  fBClose->setHidden(!newTrack);
  rebuild();
}

void BrowserDrawer::addSelected() {
  if (!cardsMode()) {
    if (const BrowseItem* it = current()) { const BrowseItem k = *it; useItem(k, true); }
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

const BrowseItem* BrowserDrawer::current() const {
  if (fLook.view != BrowseView::Columns) return fList->at(fList->selected());
  // in a device's sound group it is still the device
  const auto path = fColumns->path();
  for (int l = std::min(fColumns->level(), (int)path.size() - 1); l >= 0; --l)
    if (path[(size_t)l]->item) return &path[(size_t)l]->it;
  return nullptr;
}

static constexpr const char* kTryIt = "Click tries it on the track, double-click keeps it";
void BrowserDrawer::info() {
  if (!cardsMode()) {
    const BrowseItem* it = pageMode() ? nullptr : current();
    fPane->show(previewOf(it));
    std::string t;
    if (it) t = it->name + (it->sub.empty() ? "" : kSay + it->sub) + (it->group.empty() ? "" : kSay + it->group) + kSay +
                (it->raw.empty() ? "" : "its own name: " + it->raw + kSay);
    if (changing()) t += "One click puts it on the track. Double-click or Enter keeps it. Escape brings the old one back.";
    else if (fAskOn) t += "Double-click to add a track with it. Esc closes this without adding one.";
    else if (!it || it->def) t += kTryIt;
    else if (!fSlim) t += "Double-click to use it on the selected track. Right-click for favourite and colour tags.";
    if (paneUnder() && !changing() && !fAskOn) t.clear();  // the preview says it
    if (fSlim && it && t.size() > 4 && t.compare(t.size() - 4, 4, kSay) == 0) t.resize(t.size() - 4);
    fInfo->setText(t);
    return;
  }
  if (fSel) { const BrowseItem it = itemOf(*fSel); fPane->show(previewOf(&it)); } else fPane->show({});
  if (changing()) {
    fInfo->setText((fSel ? fSel->name + " \xC2\xB7 " : std::string()) +
                   "One click puts it on the track. Double-click or Enter keeps it. Escape brings the old one back.");
    return;
  }
  if (paneUnder() && !fAskOn) { fInfo->setText(""); return; }
  fInfo->setText(fSel ? fSel->name + " \xC2\xB7 " + fSel->group + (fSel->desc.empty() ? "" : " \xC2\xB7 " + fSel->desc)
                 : fAskOn ? "Double-click an instrument to add its track. Esc closes this without adding one."
                          : kTryIt);
}

std::vector<DeviceCard*> BrowserDrawer::visibleCards() const {
  std::vector<DeviceCard*> v;
  if (!cardsMode()) return v;
  for (auto* c : fCardsV) if (!c->hidden()) v.push_back(c);
  return v;
}

void BrowserDrawer::otherKind(View* to, bool found) {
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
    if (!found && fOnly == All) to->add<Label>("Nothing with that name", 1, Label::Lab);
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
  View* row = to->add<View>();
  row->row().gap(8).alignItems(1).height(28).padding(0, 4);
  row->add<Label>(text, 1, Label::Ink);
  if (fAskOn || changing()) return;  // only this kind can be chosen now
  auto* b = row->add<Button>(fInst ? "Show in Effects" : "Show in Instruments", [this] {
    fGoOther = fRebuild = true;  // after this click: the button itself is about to go
    wakeAt(now());
  });
  b->tip = fInst ? "Open the effects with this search" : "Open the instruments with this search";
}

void BrowserDrawer::nothing(View* to) {
  if (fOnly == Plugins) {
    const std::string busy = scanText && fQuery.empty() ? scanText() : "";
    if (!busy.empty()) {
      View* row = to->add<View>();
      row->row().alignItems(1).gap(8);
      row->add<ui::SignView>(ui::Sign::Radar, 24)->run(true);
      fScanLine = row->add<Label>(busy, 1, Label::Lab);
    }
    else to->add<Label>(!fQuery.empty() ? "No plug-in with that name" : Catalog::plugins(true) + Catalog::plugins(false) ? (fInst ? "No plug-in instrument on this computer" : "No plug-in effect on this computer")
                      : "No plug-ins found on this computer yet", 1, Label::Lab);
    if (busy.empty() && fQuery.empty() && onScan) to->add<Button>("Look for plug-ins", [this] { if (onScan) onScan(); })->alignSelf(0);
  } else if (fOnly != All)
    to->add<Label>(!fQuery.empty() ? "Nothing with that name was added lately" : "Nothing added yet", 1, Label::Lab);
}

// The overview shows every device at once, in columns of groups (overview_plan.h). The drawer takes the height the longest
// column needs, up to about half the window; when that is too little for a long list, one more column and then the Map's
// place are used before anything has to scroll.
void BrowserDrawer::rebuild() {
  placeTags();
  showPages();
  if (!cardsMode()) { fRebuild = false; fFit = space(); fPlugV = Catalog::pluginsVersion(); if (!pageMode()) rebuildList(); heading(); return; }
  SkSize win = space();
  fFit = win;
  if (fLook.pane() && !tight()) win.fWidth = std::max(300.f, win.width() - PreviewPane::kWidth - 8);
  fRebuild = false;
  fPlugV = Catalog::pluginsVersion();
  struct G { std::string name; SkColor col; std::vector<const DeviceDef*> items; std::vector<std::pair<int, int>> parts; };  // parts: column, how many
  std::vector<G> gs, plugs;  // the app's own devices; the VST3 plug-ins under them
  for (auto& g : Catalog::get().groups(fInst)) {
    if (!fGroup.empty() && g.name != fGroup) continue;
    G o{g.name, g.color, {}};
    for (const DeviceDef* d : g.items) {
      if (!offers(*d)) continue;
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
  if (ordered() && fOnly != Recents) {  // the user's order, in each group or in one list of all
    if (!fGroups && fGroup.empty() && !gs.empty()) {
      G o{fOnly == Plugins ? "All plug-ins" : fInst ? "All instruments" : "All effects", fInst ? kInstCol : kFxCol, {}};
      for (auto* set : {&gs, &plugs}) for (auto& g : *set) o.items.insert(o.items.end(), g.items.begin(), g.items.end());
      gs.assign(1, std::move(o));
      plugs.clear();
    }
    for (auto* set : {&gs, &plugs})
      for (auto& g : *set) {
        std::vector<BrowseItem> v;
        for (auto* d : g.items) v.push_back(itemOf(*d));
        order(v);
        for (size_t i = 0; i < v.size(); ++i) g.items[i] = v[i].def;
      }
  }
  fGrid->clearChildren();
  fCardsV.clear();
  fGroupRows.clear();
  fScanLine = nullptr;
  if (gs.empty()) nothing(fGrid);
  otherKind(fGrid, !gs.empty());
  auto head = [this](View* to, const G& g) {
    to->add<GroupHead>(g.name, g.col, (int)g.items.size(), g.name == fGroup, !fShutGroups.count(g.name), [this, n = g.name](bool all) { foldGroup(n, all); }, !fGroups && fGroup.empty() ? std::function<void()>() : [this, n = g.name] {
      fGroupNext = n;  // after this click: the heading itself is about to go
      fRebuild = true;
      wakeAt(now());
    });
  };
  auto cards = [this](View* to, const G& g, size_t from, size_t end, float w, float h, bool row) {
    for (size_t i = from; i < end; ++i) {
      auto* card = to->add<DeviceCard>(*g.items[i], w, h, row);
      fGroupRows[g.name].push_back(card);
      card->setHidden(fShutGroups.count(g.name) > 0);
      card->onClick = [this](DeviceCard* c, int clicks) {
        select(c);
        const DeviceDef& d = c->def();
        if (clicks >= 2) { fTry = nullptr; used(d); if (onAdd) onAdd(d); }
        else if (changing() && onPick) { focus(); onPick(d); }
        else if (!fAskOn) { focus(); tryIt(d, "", true); }
      };
      card->onLet = [this] { letGo(); };
      card->onDrag = [this](DeviceCard* c, int phase, SkPoint win) { drag(c->def(), "", phase, win); };
      card->fav = favourite(card->def());
      card->tags = fTags.of(markOf(card->def()));
      card->onStar = [this](DeviceCard* c) { setFavourite(c->def(), !favourite(c->def())); };
      card->onDot = [this](DeviceCard* c, SkPoint at) { tagAt(itemOf(c->def()), at); };
      card->onMenu = [this](DeviceCard* c, SkPoint at) { select(c); itemMenu(itemOf(c->def()), at); };
      card->was = wasThere(card->def());
      fCardsV.push_back(card);
    }
  };
  std::vector<G>& own = gs;
  if (fLook.view == BrowseView::Pictures) {  // group under group
    View* list = fGrid->add<View>();
    list->gap(6);
    const bool all = fQuery.empty() && fGroup.empty() && fOnly == All;
    const SkSize card = BrowseList::card(fLook.size);
    const int per = std::max(1, (int)((win.width() - 32 + 8) / (card.width() + 8)));
    gs.insert(gs.end(), plugs.begin(), plugs.end());
    for (auto& g : gs) {
      head(list, g);
      View* wrap = list->add<View>();
      wrap->row().wrap().gap(8).padding(0, 8);
      cards(wrap, g, 0, g.items.size(), card.width(), card.height(), false);
    }
    if (all) {  // small ones: as high as they need, the devices stay in view
      float h = chrome();
      for (auto& g : gs) h += kHeadH + 12 + std::ceil(g.items.size() / (float)per) * (card.height() + 8);
      const float half = std::floor(win.height() * 0.55f), room = std::min(onRoom ? onRoom() : win.height(), half);
      fListH = std::max(270.f, std::min(h, room - 74));
    }
  } else for (int block = 0; block < (plugs.empty() ? 1 : 2); ++block) {
    std::vector<G>& gs = block ? plugs : own;
    const bool whole = !block && fQuery.empty() && fGroup.empty() && fOnly == All;
    std::vector<int> sizes;
    for (auto& g : gs) sizes.push_back((int)g.items.size());
    const float half = std::floor(win.height() * 0.55f), extraRow = chrome() - OverviewPlan::kChrome, room = std::min(onRoom ? onRoom() : win.height(), half) - extraRow;
    const OverviewPlan plan = planOverview(sizes, win.width(), room, 0, fSlim && win.width() < 480 ? 1 : whole ? 0 : fCols, block > 0);
    for (size_t i = 0; i < gs.size(); ++i) gs[i].parts = plan.parts[i];
    // the drawer keeps the height and the columns of the whole list while a search or a group narrows it: nothing jumps under the pointer
    if (whole) {
      fCols = plan.cols;
      fRowH = plan.row;
      fListH = plan.height + extraRow;
    }
    const int n = plan.cols;
    View* cols = fGrid->add<View>();
    cols->row().gap(n > 1 ? kGap : 0).alignItems(0);
    for (int k = 0; k < n; ++k) {
      View* col = cols->add<View>();
      if (n > 1) col->width(std::floor((win.width() - 16 - (n - 1) * kGap) / n)).shrink(1); else col->grow(1);  // one column: its rows run from edge to edge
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
  if (onHeight && !fSizing) onHeight(fLook.big() ? 0 : fListH);
  DeviceCard* again = nullptr;  // only the pictures' size is another: the same one stays picked, in the same place
  for (auto* c : fCardsV) if (fSizing && &c->def() == fSel) again = c;
  if (!fSizing) fScroll->scrollTo(0);
  select(again);
  heading();
  relayout();
}

void BrowserDrawer::foldGroup(const std::string& name, bool all) {
  const bool shut = !fShutGroups.count(name);
  for (auto& [n, rows] : fGroupRows) {
    if (n != name && !all) continue;
    if (shut) fShutGroups.insert(n); else fShutGroups.erase(n);
    for (View* v : rows) v->setHidden(shut);
  }
  if (all) later();  // the other headings' arrows
  relayout();
}

// Instruments 38; and, when only a part of the tab is shown, Instruments > Synths
std::string BrowserDrawer::title() const {
  return fTab == Everything ? "All" : fTab == Instruments ? "Instruments" : fTab == Effects ? "Effects" : fTab == Presets ? "Presets" : fTab == Library ? "Library" : fTab == Favourites ? "Favourites" : fTab == Tagged ? fTags.name(fTag) : "Name";
}

void BrowserDrawer::heading() {
  if (pageMode()) return;
  const std::string name = title();
  size_t n = 0;
  if (cardsMode()) n = fCardsV.size();
  else for (auto& s : fLook.view == BrowseView::Columns ? fParts : fList->sections()) n += s.items.size();
  fPartHead->set(name, n ? (int)n : -1, !fShut, !cardsMode() && fLook.view == BrowseView::List && fList->count() + fList->sections().size() > 0);
  std::vector<PathLine::Step> s{{name, "all"}};
  if (deviceMode()) { if (!fGroup.empty()) s.push_back({fGroup, ""}); }
  else if (fTab == Presets) {
    if (const size_t c = fDevOn.find(':'); c != std::string::npos)
      if (const DeviceDef* d = Catalog::get().find(fDevOn.substr(c + 1), fDevOn[0] == 'i')) s.push_back({d->name, ""});
    if (!fGroupOn.empty()) s.push_back({fGroupOn, ""});
  }
  fPath->setHidden(fShut || s.size() < 2);
  fPath->set(std::move(s));
  fColumns->root = name;
}

void BrowserDrawer::drag(const DeviceDef& d, const std::string& preset, int phase, SkPoint win) {
  if (fAskOn || changing() || !onDrag) return;
  fTry = nullptr;
  if (phase == 1 && !fHeld && onHush) onHush();
  fHeld = phase == 1;
  onDrag(d, preset, phase, win);
  if (!fHeld && fRebuild) later();
}

void BrowserDrawer::scanMoved() {
  if (fOnly != Plugins || !fCardsV.empty()) return;
  const std::string now = fScanLine && scanText && fPlugV == Catalog::pluginsVersion() ? scanText() : "";
  if (now.empty()) later();
  else fScanLine->setText(now);  // the row stays, so its radar turns on
}

void BrowserDrawer::wake(double) {
  if (!fRebuild || fHeld) return;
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
  if ((e.mods & kPrimary) && !(e.mods & (kShift | kAlt)) && (!pageMode() || fJoined.count(fTab))) {  // as in the Finder: Cmd/Ctrl and a number, while the Browser has the keys
    for (int v = 0; v < 5; ++v) if ((int)e.key == (int)Key::Num1 + v) { setView(kBrowseViews[v]); return true; }
  }
  if (e.key == Key::Enter && (cardsMode() ? fSel != nullptr : current() != nullptr)) { addSelected(); return true; }
  if (e.key == Key::Escape) { if (onEscape) onEscape(); else if (onClose) onClose(); return true; }
  if (e.key == Key::Left) { step(-1, 0); return true; }
  if (e.key == Key::Right) { step(1, 0); return true; }
  if (e.key == Key::Up) { step(0, -1); return true; }
  if (e.key == Key::Down) { step(0, 1); return true; }
  return false;
}

// ------------------------------------------------------------------------------------------------- the lists: presets, favourites, tags
void BrowserDrawer::lightTabs() {
  fBAll->setOn(fTab == Everything);
  fBInst->setOn(fTab == Instruments);
  fBFx->setOn(fTab == Effects);
  fBPresets->setOn(fTab == Presets);
  fBSamples->setOn(fTab == Samples);
  fBFiles->setOn(fTab == Files);
  fBLib->setOn(fTab == Library);
  fBSplice->setOn(fTab == Splice);
  fBStash->setOn(fTab == Stash);
  slimTabs();
  fFavTab->setOn(fTab == Favourites);
  fFavTab->set("Favourites", (int)(fFav.size() + fTags.favs().size()) + (sounds.count ? sounds.count(true, 0) : 0));
  for (int i = 0; i < kTags; ++i) {
    const int n = fTags.count(i + 1) + (sounds.count ? sounds.count(false, i + 1) : 0);
    const bool on = fTab == Tagged && fTag == i + 1;
    fTagTabs[i]->set(fTags.name(i + 1), n);
    fTagTabs[i]->setOn(on);
    fTagTabs[i]->tip = fTags.name(i + 1) + ": everything with this tag. Double-click to rename it";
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
  it.tags = fTags.of(it.key);
  return it;
}

// every preset of every device the Browser offers, in the catalog's order. Groups that differ only by an s ("Pad", "Pads")
// are one here
void BrowserDrawer::makePresets() {
  if (!fAll.empty() && fAllV == Catalog::pluginsVersion() && fAllP == plugPresetsVersion()) return;
  fAll.clear();
  fAllV = Catalog::pluginsVersion();
  fAllP = plugPresetsVersion();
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
        auto put = [&](const std::string& id, const std::string& name, const std::string& folder, const std::string& raw = "") {
          BrowseItem it;
          it.kind = BrowseItem::Preset;
          it.def = d;
          it.preset = id;
          it.key = markOf(*d) + "/" + id;
          it.name = name;
          it.sub = d->name;
          it.group = folder;
          it.find = lower(name + " " + d->name + " " + folder + " " + g.name + (raw.empty() ? "" : " " + raw));
          it.raw = raw;
          fAll.push_back(std::move(it));
        };
        if (ownNames) for (auto& n : ownNames(*d)) put(kOwnPreset + n, n, "My presets");
        for (auto& p : d->presets) if (p.twin < 0) put(p.id, p.name, group(p.folder));
        if (d->plug()) for (auto& p : plugPresets(d->type)) put(p.id, p.name, group(p.folder), p.raw);
      }
}

std::vector<BrowseList::Section> BrowserDrawer::quickFind(const std::string& typed, bool inst, bool note, bool plug, bool master) {
  const std::string q = lower(typed);
  const std::vector<std::string> w = words(q);
  auto fits = [&](const DeviceDef& d) { return d.inst == inst && (!plug || d.plug()) && (!note || d.midi) && !(master && d.midi); };
  // 0 the name begins so, 1 a word of it does, 2 it has the words, 3 only the kind or the description has them, -1 nothing
  auto rank = [&](const std::string& name, const std::string& all) {
    for (auto& s : w) if (all.find(s) == std::string::npos) return -1;
    const std::string n = lower(name);
    if (n.compare(0, q.size(), q) == 0) return 0;
    if (n.find(" " + q) != std::string::npos) return 1;
    for (auto& s : w) if (n.find(s) == std::string::npos) return 3;
    return 2;
  };
  std::vector<BrowseList::Section> S;
  if (w.empty()) {
    BrowseList::Section r{"Used last", 0xff8a93a6, {}};  // colour: a heading without a colour of its own, as BrowseList::Section
    for (auto& m : fRecent) {
      const size_t c = m.find(':');
      const DeviceDef* d = c == std::string::npos ? nullptr : Catalog::get().find(m.substr(c + 1), m[0] == 'i');
      if (d && fits(*d) && r.items.size() < 5) r.items.push_back(itemOf(*d));
    }
    if (!r.items.empty()) S.push_back(std::move(r));
    for (auto& g : Catalog::get().groups(inst)) {
      BrowseList::Section o{g.name, g.color, {}};
      for (const DeviceDef* d : g.items) if (fits(*d)) { o.items.push_back(itemOf(*d)); o.items.back().sub.clear(); }  // the heading says it
      if (!o.items.empty()) S.push_back(std::move(o));
    }
    return S;
  }
  struct Hit { int rank; BrowseItem it; };
  auto best = [](std::vector<Hit>& v, size_t most) {
    std::stable_sort(v.begin(), v.end(), [](const Hit& a, const Hit& b) { return a.rank < b.rank; });
    if (v.size() > most) v.resize(most);
  };
  std::vector<Hit> devs, pres;
  for (auto& g : Catalog::get().groups(inst))
    for (const DeviceDef* d : g.items) {
      if (!fits(*d)) continue;
      BrowseItem it = itemOf(*d);
      const DeviceFamily* fam = familyOfType(d->type, d->inst);
      if (int r = rank(d->name, it.find + (fam ? " " + lower(fam->name) : "")); r >= 0) devs.push_back({r, std::move(it)});
    }
  makePresets();
  for (auto& p : fAll)
    if (fits(*p.def)) if (int r = rank(p.name, p.find); r >= 0) pres.push_back({r, p});
  best(devs, 60);
  best(pres, 60);
  // a preset that is called so goes before devices that only have the words somewhere
  const bool turn = !pres.empty() && pres[0].rank < 2 && (devs.empty() || devs[0].rank > 2);
  BrowseList::Section D{inst ? "Instruments" : "Effects", inst ? kInstCol : kFxCol, {}}, P{"Presets", kPresetCol, {}};
  for (auto& h : devs) D.items.push_back(std::move(h.it));
  for (auto& h : pres) P.items.push_back(std::move(h.it));
  if (turn) std::swap(D, P);
  for (auto* s : {&D, &P}) if (!s->items.empty()) S.push_back(std::move(*s));
  return S;
}

// ------------------------------------------------------------------------------------------------- the views that are no cards
void BrowserDrawer::showPages() {
  const bool page = pageMode(), cards = cardsMode(), gallery = fLook.view == BrowseView::Gallery, cols = fLook.view == BrowseView::Columns;
  fScroll->setHidden(!cards || fShut);
  fPage->setHidden(page);
  fFacets->setHidden(fTab != Presets || cols || tight());
  fListCol->setHidden(cards || cols || fShut);
  fColumns->setHidden(cards || !cols || fShut);
  fBListen->setHidden(cards);
  fUpper->setHidden(!gallery);
  const PreviewPane::Shape shape = PreviewPane::shapeFor(gallery, tight());
  View* home = gallery ? fUpper : shape == PreviewPane::Under ? (View*)this : fBody;
  if (fPane->parent() != home) {
    std::unique_ptr<View> v = fPane->parent()->takeChild(fPane);
    home->addChild(std::move(v));
    if (home == this) {  // over the foot
      std::vector<View*> o;
      for (auto& k : children()) if (k.get() != fPane) { if (k.get() == fFoot) o.push_back(fPane); o.push_back(k.get()); }
      orderChildren(o);
    }
  }
  fPane->setShape(shape);
  fPane->setHidden(page || !(gallery || fLook.pane()));
  fListScroll->grow(gallery ? 0 : 1);
  if (gallery) { YGNodeStyleSetFlexBasisAuto(fListScroll->node()); fListScroll->height(BrowseList::stripHeight()); }
  else { YGNodeStyleSetHeightAuto(fListScroll->node()); YGNodeStyleSetFlexBasis(fListScroll->node(), 0); }
  edges();
  heading();
  relayout();
}

void BrowserDrawer::setHead() {
  std::vector<TableColumns::Column> c;
  const bool pre = fTab == Presets;
  c.push_back({title()});
  c.push_back({pre ? "Sound" : "Kind", 120});
  c.push_back({pre ? "Device" : deviceMode() ? "Maker" : "From", 130});
  c.push_back({"Presets", 62, true});
  c.push_back({"What it does", 0, false, false});
  if (pre) c.resize(3);
  for (size_t i = 0; i < c.size(); ++i) {
    c[i].off = i && (fLook.off & (1u << i));
    if (fLook.wide[i] > 0) c[i].w = fLook.wide[i];
  }
  fList->setColumns(std::move(c));
  fHead->invalidate();
}

std::string BrowserDrawer::cellText(const BrowseItem& it, int col) const {
  const bool dev = it.kind == BrowseItem::Device, pre = it.kind == BrowseItem::Preset;
  switch (col) {
    case 1: return dev ? it.def->group : pre ? it.group : it.kind == BrowseItem::Saved ? it.group : it.sub;
    case 2: {
      if (dev) { const std::string m = it.def->plug() ? plugMaker(*it.def) : "Fortuan"; return m; }
      if (it.kind != BrowseItem::Sound) return it.sub;
      const size_t e = it.path.find_last_of("/\\"), b = e == std::string::npos || !e ? e : it.path.find_last_of("/\\", e - 1);  // the folder it is in
      return e == std::string::npos ? "" : it.path.substr(b == std::string::npos ? 0 : b + 1, e - (b == std::string::npos ? 0 : b + 1));
    }
    case 3: return dev && presetsIn(*it.def) ? std::to_string(presetsIn(*it.def)) : "";
    case 4: return dev || pre ? it.def->desc : "";
  }
  return "";
}

PreviewInfo BrowserDrawer::previewOf(const BrowseItem* it) const {
  PreviewInfo p;
  if (!it) return p;
  p.has = true;
  p.it = *it;
  const bool dev = it->kind == BrowseItem::Device, pre = it->kind == BrowseItem::Preset;
  if (dev || pre) {
    p.kind = pre ? it->sub + (it->group.empty() ? "" : kSay + it->group) : it->def->group;
    p.about = it->def->desc;
    p.facts.push_back({"Maker", it->def->plug() ? plugMaker(*it->def) : "Fortuan"});
    if (const int n = presetsIn(*it->def)) p.facts.push_back({"Presets", std::to_string(n)});
    p.hear = it->def->inst && onHear && !it->def->plug();
  } else if (it->kind == BrowseItem::Sound) {
    p.kind = it->sub;
    p.facts.push_back({"Folder", cellText(*it, 2)});
    p.hear = (bool)sounds.hear;
  } else {
    p.kind = it->group;
    std::string in;
    for (auto* d : it->defs) in += (in.empty() ? "" : ", ") + d->name;
    p.about = in;
  }
  p.use = fSlim ? "" : fAskOn ? "Add track" : changing() ? "Keep" : "Add";
  for (int t = 1; t <= kTags; ++t) if (it->tags & tagBit(t)) p.tags.push_back({fTags.name(t), kTagColors[t - 1]});
  return p;
}

// the instruments or effects as the lists have them: the groups, narrowed by the search and the buttons beside it
std::vector<BrowseList::Section> BrowserDrawer::deviceSections() {
  std::vector<BrowseList::Section> S;
  for (auto& g : Catalog::get().groups(fInst)) {
    if (!fGroup.empty() && g.name != fGroup) continue;
    BrowseList::Section o{g.name, g.color, {}};
    for (const DeviceDef* d : g.items) if (offers(*d)) o.items.push_back(itemOf(*d));
    if (!o.items.empty()) S.push_back(std::move(o));
  }
  if (fOnly == Recents && !S.empty()) {  // one list, the newest first
    BrowseList::Section o{"Recent", 0xff8a93a6, {}};  // colour: a heading without a colour of its own, as BrowseList::Section
    for (auto& g : S) for (auto& it : g.items) o.items.push_back(std::move(it));
    auto at = [this](const BrowseItem& it) { return std::find(fRecent.begin(), fRecent.end(), it.key) - fRecent.begin(); };
    std::stable_sort(o.items.begin(), o.items.end(), [&](const BrowseItem& a, const BrowseItem& b) { return at(a) < at(b); });
    S.assign(1, std::move(o));
  }
  return S;
}

// whether the search and the two buttons beside it leave this device in
bool BrowserDrawer::offers(const DeviceDef& d) const {
  if (fOnly == Plugins && !d.plug()) return false;
  const DeviceFamily* fam = fQuery.empty() ? nullptr : familyOfType(d.type, d.inst);  // "analog" finds its nine sounds
  if (!fQuery.empty() && lower(d.name + " " + d.group + " " + d.desc + (fam ? " " + fam->name : "")).find(fQuery) == std::string::npos) return false;
  return fOnly != Recents || std::find(fRecent.begin(), fRecent.end(), markOf(d)) != fRecent.end();
}

// Columns: the lists' sections, what is in one, and a device's presets (more than twelve: by their sound first)
std::vector<ColNode> BrowserDrawer::columnNodes(const std::vector<const ColNode*>& path) {
  std::vector<ColNode> v;
  auto things = [&](const std::vector<BrowseItem>& items) {
    for (auto& it : items) {
      ColNode n;
      n.name = it.name;
      n.item = true;
      n.it = it;
      n.more = n.stay = it.kind == BrowseItem::Device && fTab != Presets && presetsIn(*it.def);
      v.push_back(std::move(n));
    }
  };
  auto bySound = [&](const std::vector<BrowseItem>& items) {
    std::vector<std::pair<std::string, int>> g;
    for (auto& it : items) {
      auto k = std::find_if(g.begin(), g.end(), [&](auto& e) { return e.first == it.group; });
      if (k == g.end()) g.push_back({it.group, 1}); else ++k->second;
    }
    if (g.size() < 2 || items.size() <= 12) return false;
    std::stable_sort(g.begin(), g.end(), [](auto& a, auto& b) { return (a.first == "My presets") > (b.first == "My presets"); });
    for (auto& [name, count] : g) {
      ColNode n;
      n.name = name;
      n.n = count;
      n.more = true;
      v.push_back(std::move(n));
    }
    return true;
  };
  auto presetsOf = [&](const DeviceDef* d) {
    std::vector<BrowseItem> p;
    for (auto& it : fAll) if (it.def == d) { p.push_back(it); p.back().fav = fTags.fav(it.key); p.back().tags = fTags.of(it.key); }
    return p;
  };
  const bool one = fParts.size() == 1 && (!fGroups || fOnly == Recents);  // no groups: the things stand in the first column
  if (path.empty() && !one) {
    for (auto& s : fParts) {
      ColNode n;
      n.name = s.name;
      n.color = s.color;
      n.n = (int)s.items.size();
      n.more = true;
      if (fTab == Presets && !s.items.empty() && fGroupOn.empty()) {  // a device: with its picture
        n.item = true;
        n.it = itemOf(*s.items[0].def);
      }
      v.push_back(std::move(n));
    }
    return v;
  }
  if (path.empty()) { things(fParts[0].items); return v; }
  const ColNode& last = *path.back();
  if (last.item && last.it.kind == BrowseItem::Device && fTab != Presets) {
    const auto p = presetsOf(last.it.def);
    if (!bySound(p)) things(p);
    return v;
  }
  const ColNode* dev = nullptr;
  for (auto* n : path) if (n->item && n->it.kind == BrowseItem::Device) dev = n;
  if (dev && fTab != Presets) {  // one sound of a device
    auto p = presetsOf(dev->it.def);
    p.erase(std::remove_if(p.begin(), p.end(), [&](auto& it) { return it.group != last.name; }), p.end());
    things(p);
    return v;
  }
  for (auto& s : fParts) {
    if (s.name != path[0]->name || s.color != path[0]->color) continue;
    if (path.size() == 1 && fTab == Presets && bySound(s.items)) return v;
    std::vector<BrowseItem> in;
    for (auto& it : s.items) if (path.size() == 1 || it.group == last.name) in.push_back(it);
    things(in);
    break;
  }
  return v;
}

void BrowserDrawer::rebuildList() {
  const std::string kept = [&] { const BrowseItem* it = fList->at(fList->selected()); return it ? it->key : std::string(); }();
  const std::vector<std::string> q = words(fQuery);
  auto found = [&](const BrowseItem& it) {
    for (auto& w : q) if (it.find.find(w) == std::string::npos) return false;
    return true;
  };
  auto marked = [&](BrowseItem it) { it.fav = fTags.fav(it.key); it.tags = fTags.of(it.key); return it; };
  const bool cols = fLook.view == BrowseView::Columns;
  std::string asked;  // Columns has no filters beside it: the device that was asked for is opened instead
  if (cols && fTab == Presets) { asked = std::exchange(fDevOn, ""); fGroupOn.clear(); }
  std::vector<BrowseList::Section> S;
  std::string none;
  setHead();
  if (!deviceMode() || cols) makePresets();
  if (deviceMode()) S = deviceSections();
  else if (fTab == Presets) {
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
    const bool byDev = fDevOn.empty() && (!fGroupOn.empty() || cols || tight());  // (Columns: a device, its sounds)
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
    fFacetHead[0]->set("Device", (int)fByDev->rows().size() - 1, fFacetHead[0]->open());
    fFacetHead[1]->set("Sound", (int)fByGroup->rows().size() - 1, fFacetHead[1]->open());
    none = "No preset fits. Try another word, or All on the left";
  } else if (fTab == Library) {
    // what the user made, by what it is: chains first, then presets, tracks and channels
    std::vector<BrowseItem> own = fLib.list ? fLib.list() : std::vector<BrowseItem>();
    const size_t saved = own.size();
    for (auto& p : fAll) if (p.preset.compare(0, kOwnPreset.size(), kOwnPreset) == 0) { own.push_back(p); own.back().group = "Device presets"; }
    for (const auto& [name, col] : {std::pair<const char*, SkColor>{"Device chains", kPresetCol}, {"Device presets", kFxCol}, {"Tracks", kInstCol}, {"Channels", kSoundCol}}) {
      BrowseList::Section k{name, col, {}};
      for (auto& it : own) if (it.group == name && found(it)) k.items.push_back(marked(it));
      if (!k.items.empty()) S.push_back(std::move(k));
    }
    none = saved || own.size() ? "Nothing in your library with that name"
                               : "Your library is empty. Press the floppy disk on a group of devices, or drag devices here by their name to save them";
  } else {
    const bool favs = fTab == Favourites, every = fTab == Everything;
    BrowseList::Section inst{"Instruments", 0xff7a8bff, {}}, fx{"Effects", 0xff4cc9f0, {}}, ip{"Instrument presets", 0xff7a8bff, {}}, fp{"Effect presets", 0xff4cc9f0, {}},
        snd{"Samples", 0xff46a758, {}}, lib{"Your library", kPresetCol, {}};
    if (fLib.list && !fAskOn && !changing())
      for (auto& it : fLib.list()) if ((every || (favs ? fTags.fav(it.key) : fTags.has(it.key, fTag))) && found(it)) lib.items.push_back(marked(it));
    for (bool in : {true, false}) {
      if (!kindFits(in)) continue;
      for (auto& g : Catalog::get().groups(in))
        for (const DeviceDef* d : g.items)
          if (every || (favs ? favourite(*d) : fTags.has(markOf(*d), fTag)))
            if (BrowseItem it = itemOf(*d); found(it)) (in ? inst : fx).items.push_back(std::move(it));
    }
    for (auto& p : fAll)
      if (kindFits(p.def->inst) && (every || (favs ? fTags.fav(p.key) : fTags.has(p.key, fTag))) && found(p)) (p.def->inst ? ip : fp).items.push_back(marked(p));
    if (sounds.list && !fAskOn && !changing())
      for (auto& it : sounds.list(favs, fTag)) if (found(it)) snd.items.push_back(std::move(it));
    for (auto* s : every ? std::vector<BrowseList::Section*>{&inst, &fx, &lib, &ip, &fp, &snd} : std::vector<BrowseList::Section*>{&lib, &inst, &ip, &fx, &fp, &snd}) if (!s->items.empty()) S.push_back(std::move(*s));
    none = !fQuery.empty() ? "Nothing in here with that name"
           : favs ? "No favourites yet. Click the star at the right end of a device, a preset or a sample"
                  : "Nothing has the tag " + fTags.name(fTag) + " yet. Click the dot beside a star, or right-click a device, a preset or a sample";
  }
  if (!fGroups && !S.empty() && !(deviceMode() && (!fGroup.empty() || fOnly == Recents))) {
    BrowseList::Section one{deviceMode() ? (fOnly == Plugins ? "All plug-ins" : fInst ? "All instruments" : "All effects") : fTab == Presets ? "All presets" : fTab == Everything ? "Everything" : fTab == Library ? "Your library" : fTab == Favourites ? "All favourites" : fTags.name(fTag),
                            fTab == Tagged ? (SkColor)kTagColors[fTag - 1] : fTab == Favourites ? (SkColor)0xffffd166 : (SkColor)0xff8a93a6, {}};
    for (auto& g : S) for (auto& it : g.items) one.items.push_back(std::move(it));
    S.assign(1, std::move(one));
  }
  if (!(deviceMode() && fOnly == Recents)) for (auto& g : S) order(g.items);
  fHint->clearChildren();
  fScanLine = nullptr;
  if (deviceMode()) {
    if (S.empty()) nothing(fHint);
    otherKind(fHint, !S.empty());
  }
  fEmpty->setText(S.empty() ? none : "");
  fEmpty->setHidden(!S.empty() || deviceMode());
  fList->setHidden(S.empty());
  // the same place in the list when only a mark changed
  std::string look = std::to_string((int)fTab) + "/" + std::to_string(fTag) + "/" + fQuery + "/" + fDevOn + "/" + fGroupOn + "/" + std::to_string(fKind) + "/" + fGroup + "/" + std::to_string((int)fOnly);
  const bool stay = look == fListOf;
  fListOf = look;
  if (cols) {
    fListCol->setHidden(!S.empty() || fShut);  // (it says why there is nothing)
    fColumns->setHidden(S.empty() || fShut);
    fParts = std::move(S);
    fList->set({});
    if (!stay) fColumns->clear();
    fColumns->reset();
    if (const size_t c = asked.find(':'); c != std::string::npos)
      if (const DeviceDef* d = Catalog::get().find(asked.substr(c + 1), asked[0] == 'i')) fColumns->openPath({d->name});
  } else {
    fParts.clear();
    fList->set(std::move(S));
    // the panel shows the presets as a list of devices, folded: a click on one opens it, a search opens all
    if (!stay && tight()) fList->foldAll(fTab == Presets && fDevOn.empty() && fQuery.empty() && fGroups);
  }
  if (stay && !kept.empty()) fList->select(fList->find(kept));
  if (changing() && fList->selected() < 0 && deviceMode())
    for (int i = 0; i < (int)fList->count(); ++i) if (fList->at(i)->def->type == fWas) { fList->select(i); break; }
  if (fLook.view == BrowseView::Gallery && fList->selected() < 0 && fList->count()) fList->select(0);  // there is always one large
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
  if (onHeight && !fSizing) onHeight(fLook.big() ? 0 : std::max(fListH, 340.f));
  relayout();
}

void BrowserDrawer::pickItem(int i) {
  const BrowseItem* it = fList->at(i);
  if (!it) return;
  fList->select(i);
  fList->reveal(i);
  const SkRect r = fList->row(i);
  const float y = r.top() + fList->frame().top(), h = fListScroll->bounds().height();
  if (y < fListScroll->offset() || y + r.height() > fListScroll->offset() + h) fListScroll->scrollTo(y < fListScroll->offset() ? std::max(0.f, y - BrowseList::kHead) : y + r.height() + 8 - h);
  info();
  const BrowseItem k = *it;
  useItem(k, false);
}

void BrowserDrawer::useItem(const BrowseItem& it, bool sure) {
  if (it.kind == BrowseItem::Sound) {
    if (sure) { if (sounds.add) sounds.add(it.path); }
    else if (fListen) hearItem(it);
    return;
  }
  if (it.kind == BrowseItem::Saved) {
    if (sure && fLib.add) fLib.add(it);
    return;
  }
  const DeviceDef& d = *it.def;
  if (sure) {
    fTry = nullptr;
    if (onHush) onHush();
    used(d);
    if (it.kind == BrowseItem::Preset) { if (onAddPreset) onAddPreset(d, it.preset); }
    else if (onAdd) onAdd(d);
  } else if (changing()) {
    if (it.kind == BrowseItem::Preset) { if (onPickPreset) onPickPreset(d, it.preset); }
    else if (onPick) onPick(d);
  } else {
    if (fListen) hearItem(it);
    if (!fAskOn) tryIt(d, it.kind == BrowseItem::Preset ? it.preset : "", fList->pressed() || fColumns->pressed());
  }
}

void BrowserDrawer::tryIt(const DeviceDef& d, const std::string& preset, bool pressed) {
  if (!onTry) return;
  fTry = [this, &d, preset] { onTry(d, preset); };
  if (!pressed) letGo();
}

bool BrowserDrawer::wasThere(const DeviceDef& d) const { return changing() ? d.type == fWas : !fBefore.empty() && fBefore == (d.inst ? "inst:" : "fx:") + d.type; }

void BrowserDrawer::setBefore(const std::string& mark) {
  if (mark == fBefore) return;
  fBefore = mark;
  for (auto* c : fCardsV)
    if (const bool w = wasThere(c->def()); w != c->was) { c->was = w; c->invalidate(); }
}

void BrowserDrawer::hearItem(const BrowseItem& it) {
  if (it.kind == BrowseItem::Sound) { if (sounds.hear) sounds.hear(it.path); }
  else if (it.kind != BrowseItem::Saved && it.def && it.def->inst && onHear) onHear(*it.def, it.kind == BrowseItem::Preset ? it.preset : "");
}

void BrowserDrawer::favItem(const BrowseItem& it, bool on) {
  if (it.kind == BrowseItem::Device) { setFavourite(*it.def, on); return; }
  if (it.kind == BrowseItem::Sound) { if (sounds.setFav) sounds.setFav(it.path, on); }
  else {
    fTags.setFav(it.key, on);
    if (saveTags) saveTags(fTags.toText());
  }
  fList->mark(it.key, on, it.tags);
  fColumns->mark(it.key, on, it.tags);
  info();
  lightTabs();
  if (fTab == Favourites) later();
}

unsigned BrowserDrawer::tagsOf(const BrowseItem& it) const {
  if (it.kind != BrowseItem::Sound) return fTags.of(it.key);
  return it.tags;
}

void BrowserDrawer::tagItem(const BrowseItem& it, unsigned tags) {
  if (it.kind == BrowseItem::Sound) { if (sounds.setTags) sounds.setTags(it.path, tags); }
  else {
    fTags.set(it.key, tags);
    if (saveTags) saveTags(fTags.toText());
    if (it.kind == BrowseItem::Device) for (auto* c : fCardsV) if (&c->def() == it.def) { c->tags = tags; c->invalidate(); }
  }
  const BrowseItem* now = fList->at(fList->find(it.key));
  const bool fav = now ? now->fav : it.fav;
  fList->mark(it.key, fav, tags);
  fColumns->mark(it.key, fav, tags);
  info();
  lightTabs();
  if (fTab == Tagged) later();
}

std::vector<ui::MenuItem> BrowserDrawer::tagItems(unsigned now, std::function<void(unsigned)> put) {
  std::vector<ui::MenuItem> items;
  auto bits = std::make_shared<unsigned>(now);  // the menu stays open: several can be switched in one go
  for (int i = 1; i <= kTags; ++i) {
    ui::MenuItem m{fTags.name(i), [bits, i, put] { *bits ^= tagBit(i); put(*bits); }};
    m.check = m.keep = true;
    m.checked = now & tagBit(i);
    m.icon = [i](SkCanvas* c, SkPoint o, SkColor) { drawTagDot(c, o, 5, kTagColors[i - 1], true); };
    items.push_back(std::move(m));
  }
  if (now) { items.push_back({"-"}); items.push_back({"No tags", [put] { put(0); }}); }
  return items;
}

void BrowserDrawer::tagAt(const BrowseItem& it, SkPoint at) {
  if (window()) openMenu(*window(), tagItems(tagsOf(it), [this, it](unsigned t) { tagItem(it, t); }), at);
}

void BrowserDrawer::itemMenu(BrowseItem it, SkPoint at) {
  if (!window()) return;
  std::vector<ui::MenuItem> items;
  const bool also = !fAskOn && !changing() && it.def && it.kind != BrowseItem::Sound && it.kind != BrowseItem::Saved;
  items.push_back({fAskOn ? "Add a track with it" : changing() ? "Keep this one" : it.kind == BrowseItem::Sound ? "Put on the selected track" : it.group == "Tracks" ? "Add to the song" : "Add to the selected track", [this, it, also] {
    if (!also || !onAlso) { useItem(it, true); return; }
    used(*it.def);  // one more beside what was tried, the Browser stays
    onAlso(*it.def, it.kind == BrowseItem::Preset ? it.preset : "");
  }});
  if (it.kind == BrowseItem::Sound ? (bool)sounds.hear : it.kind != BrowseItem::Saved && it.def->inst && onHear && (!it.def->plug() || !it.preset.empty()))
    items.push_back({"Listen", [this, it] { if (it.kind == BrowseItem::Sound) sounds.hear(it.path); else onHear(*it.def, it.preset); }});
  items.push_back({"-"});
  ui::MenuItem f{it.fav ? "Take out of Favourites" : "Add to Favourites", [this, it] { favItem(it, !it.fav); }};
  f.icon = [on = it.fav](SkCanvas* c, SkPoint o, SkColor) { drawBrowserStar(c, o, 6, 0xffffd166, on); };
  items.push_back(std::move(f));
  ui::MenuItem head{"Colour tags"};
  head.head = true;
  items.push_back(head);
  for (auto& m : tagItems(tagsOf(it), [this, it](unsigned t) { tagItem(it, t); })) items.push_back(std::move(m));
  std::vector<ui::MenuItem> more;  // what is the user's own can get another name, or go
  if (it.kind == BrowseItem::Saved && fLib.menu) more = fLib.menu(it);
  else if (it.kind == BrowseItem::Preset && ownMenu && it.preset.compare(0, kOwnPreset.size(), kOwnPreset) == 0) more = ownMenu(*it.def, it.name);
  if (!more.empty()) items.push_back({"-"});
  for (auto& m : more) items.push_back(std::move(m));
  if (it.kind == BrowseItem::Preset && fTab != Presets) {
    items.push_back({"-"});
    items.push_back({"Show all presets of " + it.def->name, [this, d = it.def] {
      fKind = d->inst ? 1 : 2;
      fDevOn = markOf(*d);
      fGroupOn.clear();
      clearSearch();
      showTab(Presets);
    }});
  } else if (it.kind == BrowseItem::Device && presetCount(*it.def)) {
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

// a tag's own tab: its name, or off everything
void BrowserDrawer::tagMenu(int tag, View* near_) {
  if (!window()) return;
  std::vector<ui::MenuItem> items;
  items.push_back({"Rename", [this, tag] { fTagTabs[tag - 1]->rename(); }});
  if (fTags.named(tag)) items.push_back({"Call it " + std::string(kTagColorNames[tag - 1]) + " again", [this, tag] { fTagTabs[tag - 1]->onName(""); }});
  if (const int n = fTags.count(tag) + (sounds.count ? sounds.count(false, tag) : 0)) {
    ui::MenuItem del{"Take this tag off " + std::to_string(n) + (n == 1 ? " thing\xE2\x80\xA6" : " things\xE2\x80\xA6"), [this, tag, r = near_->winRect()] {
      openAsk(*window(), r, "Take " + fTags.name(tag) + " off everything?", "What has it stays in the Browser, only this colour goes.", {"Cancel", "Take off"}, [this, tag](int b) {
        if (b != 1) return;
        if (sounds.clearTag) sounds.clearTag(tag);
        fTags.clear(tag);
        if (saveTags) saveTags(fTags.toText());
        for (auto* c : fCardsV) if (c->tags & tagBit(tag)) { c->tags &= ~tagBit(tag); c->invalidate(); }
        fListOf.clear();
        lightTabs();
        if (!deviceMode()) later();
      });
    }};
    del.danger = true;
    items.push_back({"-"});
    items.push_back(std::move(del));
  }
  const SkRect r = near_->winRect();
  openMenu(*window(), std::move(items), {r.left(), r.bottom() + 2});
}

}  // namespace fn::dev
