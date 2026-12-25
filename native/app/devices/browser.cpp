// Fortuan Native (task NUI stage 9): the device browser drawer (see browser.h).
#include "devices/browser.h"

#include "devices/fx_cards.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <map>
#include <memory>
#include <sstream>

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
constexpr size_t kRecents = 12;
const auto& drawStar = drawBrowserStar;
constexpr SkColor kInstCol = 0xff7a8bff, kFxCol = 0xff4cc9f0, kPresetCol = 0xfff29bd4, kSoundCol = 0xff46a758, kFileCol = 0xffe0b25a;
constexpr SkColor kSpliceCol = 0xff3d9bff, kStashCol = 0xffff9f6b;  // colour: the tabs' signs, family colours as above
constexpr float kHeadH = OverviewPlan::kHeadH, kGap = OverviewPlan::kGap;  // a group's heading, the space under a group

void floatIcon(SkCanvas* c, SkRect r, SkColor ink) { drawGlyph(c, glyphNamed("window"), r.center(), ink, 12); }
const char* const kSortNames[] = {"Usual", "Name", "Last used", "Favourites", "Colour", "Kind", "Maker"};

class GroupHead : public View {  // a group's heading: colour dot, name, how many; click = only this group / every group
 public:
  GroupHead(std::string name, SkColor col, int n, bool only, std::function<void()> click)
      : fName(std::move(name)), fCol(col), fN(n), fClick(std::move(click)) {
    cursor = Cursor::Point;
    height(kHeadH);
    if (!fClick) cursor = Cursor::None;
    else tip = only ? "Show every group" : "Show only " + fName;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(fCol);
    c->drawCircle(8, b.centerY(), 3.5f, p);
    auto t = x.text.paragraph(fName, x.th.fs1, hovered() && fClick ? x.th.ink : x.th.lab, b.width() - 46, true);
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

SkRect DeviceCard::dot() const {
  SkRect r = star().makeOffset(-19, 0);
  r.fLeft -= tagDotsWidth(tags);
  return r;
}

void DeviceCard::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  const bool starred = fav || hovered();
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
    else if (hovered()) drawTagDot(c, o, 4.5f, withAlpha(x.th.ink, 0.5f), false);
    if (starred) drawStar(c, star().center(), 5.5f, fav ? 0xffffd166 : withAlpha(x.th.ink, 0.6f), fav);
  };
  const float rad = ctlCorner(6);
  SkRRect rr = SkRRect::MakeRectXY(b, rad, rad);
  SkPaint p;
  p.setAntiAlias(true);
  if (fRow) {  // the overview: a small picture, the name beside it
    drawBrowseRow(c, x.th, b, selected, hovered());
    const float ph = b.height() - 4, pw = std::min(std::round(ph * 1.733f), b.width() * 0.31f);  // (in a slim column the name keeps its room)
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(3, 2, pw, ph), markCorner(3), markCorner(3)), true);
    // drawn at twice the size and scaled down, so lines and dots get smaller with the picture
    c->translate(3, 2);
    c->scale(0.5f, 0.5f);
    drawPicture(c, SkRect::MakeWH(pw * 2, ph * 2), PicArgs{fD, fS, fD.color, x.th, true});
    c->restore();
    const float ls = std::min(18.f, ph - 6);  // an effect's logo, before its name
    const float lg = !fD.inst && drawFxLogo(c, SkRect::MakeXYWH(pw + 9, std::round(b.centerY() - ls / 2), ls, ls), fD.type, fD.color) ? ls + 6 : 0;
    const float tw = b.width() - pw - lg - 14 - (tags || hovered() ? 40 + tagDotsWidth(tags) : starred ? 20 : 0);
    auto t = x.text.paragraph(fD.name, x.th.fs2, x.th.ink, tw, selected);
    if (t->getMaxIntrinsicWidth() > tw) t = x.text.paragraph(fD.name, x.th.fs1, x.th.ink, tw, selected);  // a long name a size smaller
    t->paint(c, pw + 11 + lg, b.centerY() - t->getHeight() / 2);
    star1();
    return;
  }
  p.setColor(x.th.flat ? x.th.strip : mix(x.th.panel, x.th.bg, hovered() ? 0.6f : 0.85f));
  c->drawRRect(rr, p);
  if (x.th.flat) drawBrowseRow(c, x.th, b, selected, hovered());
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
  fBAll = bar->add<FaceButton>(FaceButton::Tab, "all", "All", [this] { showTab(Everything); }, 0);
  fBAll->tip = "Instruments, effects, presets and samples together";
  fBInst = bar->add<FaceButton>(FaceButton::Tab, "keys", "Instruments", [this] { showTab(Instruments); }, kInstCol);
  fBFx = bar->add<FaceButton>(FaceButton::Tab, "knob", "Effects", [this] { showTab(Effects); }, kFxCol);
  gap();
  fBPresets = bar->add<FaceButton>(FaceButton::Tab, "presets", "Presets", [this] { showTab(Presets); }, kPresetCol);
  fBPresets->tip = "Every preset of every device in one list";
  fBLib = bar->add<FaceButton>(FaceButton::Tab, "save", "Library", [this] { showTab(Library); }, kPresetCol);  // shown once the app gives it
  fBLib->tip = "Your library: the device chains, presets, tracks and channels you saved";
  fBLib->setHidden(true);
  fBSamples = bar->add<FaceButton>(FaceButton::Tab, "wave", "Samples", [this] { showTab(Samples); }, kSoundCol);  // shown once the app gives its page
  fBSamples->tip = "Your own samples and loops";
  fBSamples->setHidden(true);
  fBFiles = bar->add<FaceButton>(FaceButton::Tab, "folder", "Files", [this] { showTab(Files); }, kFileCol);  // shown once the app gives its page
  fBFiles->tip = "The folders of this computer, and your songs: fold one open and drag its tracks into this song";
  fBFiles->setHidden(true);
  fBSplice = bar->add<FaceButton>(FaceButton::Tab, "loop", "Splice", [this] { showTab(Splice); }, kSpliceCol);  // shown once the app gives its page
  fBSplice->tip = "Your Splice sounds, and a search over all of Splice: drag a sound onto a track";
  fBSplice->setHidden(true);
  fBStash = bar->add<FaceButton>(FaceButton::Tab, "box", "Stash", [this] { showTab(Stash); }, kStashCol);  // shown once the app gives its page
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
  fPill = addWinTab(this, bar, "Browser", [this] { if (onClose) onClose(); }, [this] {
    std::vector<ui::MenuItem> m;
    if (onFloat) {
      ui::MenuItem w{"A window of its own", [this] { onFloat(!fFloating); }};
      w.check = true;
      w.checked = fFloating;
      m.push_back(std::move(w));
      m.push_back({"-"});
    }
    const char* views[3] = {"List", "Small pictures", "Large pictures"};
    for (int v = 0; v < 3; ++v) {
      ui::MenuItem i{views[v], [this, v] { setView((BrowseView)v); }};
      i.check = true;
      i.checked = (int)fView == v;
      m.push_back(std::move(i));
    }
    return m;
  });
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
    if (!deviceMode()) {
      if (fList->selected() < 0 && fList->count()) fList->select(0);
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
  tools->add<View>()->grow(1);
  fBListen = tools->add<FaceButton>(FaceButton::Tick, "speaker", "Listen on click", [this] { setListen(!fListen); });
  fBListen->tip = "One click plays an instrument's preset or a sample, while the song stands still. Your song stays as it is";
  fBSort = tools->add<FaceButton>(FaceButton::Drop, "sort", "Sort", [this] { sortMenu(); }, 0, "Sort");
  fBSort->tip = "The order: by name, last used, favourites, colour, kind or maker";
  fBGroups = tools->add<FaceButton>(FaceButton::Tick, "fill", "No groups", [this] { setGroups(!fGroups); });
  fBGroups->tip = "Everything in one single list";
  View* seg = tools->add<ChoiceBox>(2);
  const char* pics[3] = {"rows", "tiles", "cards"};
  const char* names[3] = {"List", "Small pictures", "Large pictures"};
  for (int v = 0; v < 3; ++v) {
    fBView[v] = seg->add<FaceButton>(FaceButton::Choice, pics[v], "", [this, v] { setView((BrowseView)v); }, 0, names[v]);
    fBView[v]->tip = names[v];
  }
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
  fList->onStar = [this](int i) { const BrowseItem it = *fList->at(i); favItem(it, !it.fav); };
  fList->onDot = [this](int i, SkPoint at) { tagAt(*fList->at(i), at); };
  fList->onMenu = [this](int i, SkPoint at) { fList->select(i); info(); itemMenu(*fList->at(i), at); };
  fInfo = add<Label>("", 1, Label::Lab);
  fInfo->lines(1);
  lightLook();
  setMode(false);
}

// ------------------------------------------------------------------------------------------------- view, order, groups
void BrowserDrawer::setView(BrowseView v) {
  if (v == fView) return;
  fView = v;
  fList->setView(v);
  lookChanged();
}
void BrowserDrawer::setSort(Sort s, bool back) { if (s != fSort || back != fBack) { fSort = s; fBack = back; lookChanged(); } }
void BrowserDrawer::setGroups(bool on) { if (on != fGroups) { fGroups = on; fGroup.clear(); lookChanged(); } }

void BrowserDrawer::lookChanged() {
  lightLook();
  if (saveLook) saveLook(std::to_string((int)fView) + " " + std::to_string((int)fSort) + " " + std::to_string((int)fBack) + " " + std::to_string((int)fGroups));
  fListOf.clear();  // from the top again
  later();          // (a heading or a menu may have asked for it)
}

void BrowserDrawer::setLook(const std::string& s) {
  int v = 0, o = 0, back = 0, g = 1;
  std::istringstream(s) >> v >> o >> back >> g;
  if (v < 0 || v > 2 || o < Usual || o > Maker) return;
  fView = (BrowseView)v;
  fList->setView(fView);
  fSort = (Sort)o;
  fBack = back != 0;
  fGroups = g != 0;
  lightLook();
  later();
}

void BrowserDrawer::lightLook() {
  for (int v = 0; v < 3; ++v) fBView[v]->setOn((int)fView == v);
  fBGroups->setOn(!fGroups);
  fBSort->setText(fSort == Usual ? "Sort" : std::string(kSortNames[fSort]) + (fBack ? " \xE2\x86\x91" : ""));
  fBSort->setOn(fSort != Usual);
  relayout();
}

void BrowserDrawer::sortMenu() {
  if (!window()) return;
  const char* long_[] = {"Usual order", "Name", "Last used first", "Favourites first", "Colour tag", "Kind", "Maker or device"};
  std::vector<ui::MenuItem> items;
  for (int k = Usual; k <= Maker; ++k) {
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
    }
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
  const bool two = need > space().width();
  if (fAskOn) {  // a narrow window asks in the search field, and the pill's X is the way out
    fAsk->setHidden(two);
    fBClose->setHidden(two);
    if (two && fTab == Instruments) fSearch->setPlaceholder("Choose an instrument");
  }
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
  fBFloat->tip = on ? "Put the Browser back above the devices" : "Make the Browser a window of its own (or drag it up by its pill)";
  fBFloat->setOn(on);
  later();
}

// in the dock an empty place or the pill, dragged, pulls it out; a window of its own is moved by Window
bool BrowserDrawer::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.button == 0 && !fFloating && onPull) { fPull = 1; fGrab = p; return true; }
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
  if (x.th.flat) {  // a panel: one grey, one thin line around it (a window of its own draws its line itself), one under the tabs
    p.setColor(x.th.panel);
    c->drawRRect(SkRRect::MakeRectXY(b, windowCorner(), windowCorner()), p);
    p.setColor(x.th.line);
    c->drawRect(SkRect::MakeXYWH(b.left() + 1, fBar->frame().bottom() + kTabLine - 0.5f, b.width() - 2, 1), p);
    if (!fFloating) {
      p.setStyle(SkPaint::kStroke_Style);
      p.setStrokeWidth(1);
      c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), windowCorner(), windowCorner()), p);
      p.setStyle(SkPaint::kFill_Style);
    }
  } else {
    p.setColor(mix(x.th.chrome, x.th.bg, 0.5f));
    c->drawRRect(SkRRect::MakeRectXY(b, windowCorner(), windowCorner()), p);
    p.setColor(withAlpha(SK_ColorWHITE, x.th.light ? 0.5f : 0.06f));
    c->drawRect(SkRect::MakeXYWH(windowCorner(), 0.5f, b.width() - 2 * windowCorner(), 1), p);
  }
  if (fTab == Favourites || fTab == Tagged) {  // the user's own tabs stand on their colour, so it is plain that this is not the whole browser
    const SkColor col = fTab == Favourites ? 0xffffd166 : kTagColors[fTag - 1];
    const float y = (fTwoRows ? fMarkRow : fBar)->frame().bottom() + 2;
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(b, windowCorner(), windowCorner()), true);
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
  if (!fAskOn && !changing() && fLast != std::pair<Tab, int>(fTab, fTag)) {
    fLast = {fTab, fTag};
    if (saveTab) saveTab(std::to_string((int)fTab) + " " + std::to_string(fTag));
  }
  if (t == Instruments || t == Effects) fInst = t == Instruments;
  const bool dev = deviceMode();
  fScroll->setHidden(!dev);
  const bool page = pageMode();
  fPage->setHidden(dev || page);
  if (fSamples) fSamples->setHidden(t != Samples);
  if (fFiles) fFiles->setHidden(t != Files);
  if (fSplice) fSplice->setHidden(t != Splice);
  if (fStash) fStash->setHidden(t != Stash);
  fFacets->setHidden(t != Presets);
  fTools->setHidden(page);  // that page has its own search
  fInfo->setHidden(page);
  fBAdd->setHidden(page);
  fBRecent->setHidden(!dev);
  fBPlug->setHidden(!dev);
  fBListen->setHidden(dev);
  kinds();
  fSearch->setPlaceholder(dev ? "Search devices" : t == Presets ? "Search presets" : t == Everything ? "Search everything" : t == Library ? "Search your library" : "Search in here");
  fGroup.clear();
  fSel = nullptr;
  if (t == Samples) { if (sounds.shown) sounds.shown(); fSamples->focus(); }
  if (t == Files) { if (fFilesShown) fFilesShown(); fFiles->focus(); }
  if (t == Splice) { if (fSpliceShown) fSpliceShown(); fSplice->focus(); }
  if (t == Stash) { if (fStashShown) fStashShown(); fStash->focus(); }
  lightTabs();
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
  fBAll->setHidden(!was.empty());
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
    if (it) t = it->name + (it->sub.empty() ? "" : " \xC2\xB7 " + it->sub) + (it->group.empty() ? "" : " \xC2\xB7 " + it->group) + " \xC2\xB7 " +
                (it->raw.empty() ? "" : "its own name: " + it->raw + " \xC2\xB7 ");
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

// The overview shows every device at once, in columns of groups (overview_plan.h). The drawer takes the height the longest
// column needs, up to about half the window; when that is too little for a long list, one more column and then the Map's
// place are used before anything has to scroll.
void BrowserDrawer::rebuild() {
  placeTags();
  if (!deviceMode()) { fRebuild = false; fPlugV = Catalog::pluginsVersion(); if (!pageMode()) rebuildList(); return; }
  const SkSize win = space();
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
  fScanLine = nullptr;
  if (gs.empty() && fOnly == Plugins) {
    const std::string busy = scanText && fQuery.empty() ? scanText() : "";
    if (!busy.empty()) {
      View* row = fGrid->add<View>();
      row->row().alignItems(1).gap(8);
      row->add<ui::SignView>(ui::Sign::Radar, 24)->run(true);
      fScanLine = row->add<Label>(busy, 1, Label::Lab);
    }
    else fGrid->add<Label>(!fQuery.empty() ? "No plug-in with that name" : Catalog::plugins(true) + Catalog::plugins(false) ? (fInst ? "No plug-in instrument on this computer" : "No plug-in effect on this computer")
                      : "No plug-ins found on this computer yet", 1, Label::Lab);
    if (busy.empty() && fQuery.empty() && onScan) fGrid->add<Button>("Look for plug-ins", [this] { if (onScan) onScan(); })->alignSelf(0);
  } else if (gs.empty() && fOnly != All)
    fGrid->add<Label>(!fQuery.empty() ? "Nothing with that name was added lately" : "Nothing added yet", 1, Label::Lab);
  otherKind(!gs.empty());
  auto head = [this](View* to, const G& g) {
    to->add<GroupHead>(g.name, g.col, (int)g.items.size(), g.name == fGroup, !fGroups && fGroup.empty() ? std::function<void()>() : [this, n = g.name] {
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
      card->tags = fTags.of(markOf(card->def()));
      card->onStar = [this](DeviceCard* c) { setFavourite(c->def(), !favourite(c->def())); };
      card->onDot = [this](DeviceCard* c, SkPoint at) { tagAt(itemOf(c->def()), at); };
      card->onMenu = [this](DeviceCard* c, SkPoint at) { select(c); itemMenu(itemOf(c->def()), at); };
      card->was = !fWas.empty() && card->def().type == fWas;
      fCardsV.push_back(card);
    }
  };
  std::vector<G>& own = gs;
  if (fView != BrowseView::List) {  // pictures, group under group
    View* list = fGrid->add<View>();
    list->gap(6).padding(2);
    const bool all = fQuery.empty() && fGroup.empty() && fOnly == All;
    const SkSize card = BrowseList::card(fView);
    const int per = std::max(1, (int)((win.width() - 52 + 8) / (card.width() + 8)));
    gs.insert(gs.end(), plugs.begin(), plugs.end());
    for (auto& g : gs) {
      head(list, g);
      View* wrap = list->add<View>();
      wrap->row().wrap().gap(8);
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
    const bool mixed = !fGroups && Catalog::plugins(fInst);  // the plug-ins are in the same list: it scrolls anyway
    std::vector<int> sizes;
    for (auto& g : gs) sizes.push_back((int)g.items.size());
    const float half = std::floor(win.height() * 0.55f), extraRow = chrome() - OverviewPlan::kChrome, room = std::min(onRoom ? onRoom() : win.height(), half) - extraRow;
    const OverviewPlan plan = planOverview(sizes, win.width(), room, whole && onMapRoom && !mixed ? onMapRoom(false) : 0, whole ? 0 : fCols, block > 0);
    for (size_t i = 0; i < gs.size(); ++i) gs[i].parts = plan.parts[i];
    // the drawer keeps the height and the columns of the whole list while a search or a group narrows it: nothing jumps under the pointer
    if (whole) {
      fCols = plan.cols;
      fRowH = plan.row;
      fListH = plan.height + extraRow;
      if (plan.more) onMapRoom(true);
    }
    const int n = plan.cols;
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
  if (onHeight) onHeight(fView == BrowseView::Large ? 0 : fListH);
  select(nullptr);
  fScroll->scrollTo(0);
  relayout();
}

void BrowserDrawer::drag(const DeviceDef& d, const std::string& preset, int phase, SkPoint win) {
  if (fAskOn || changing() || !onDrag) return;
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
  fBAll->setOn(fTab == Everything);
  fBInst->setOn(fTab == Instruments);
  fBFx->setOn(fTab == Effects);
  fBPresets->setOn(fTab == Presets);
  fBSamples->setOn(fTab == Samples);
  fBFiles->setOn(fTab == Files);
  fBLib->setOn(fTab == Library);
  fBSplice->setOn(fTab == Splice);
  fBStash->setOn(fTab == Stash);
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

void BrowserDrawer::rebuildList() {
  const std::string kept = [&] { const BrowseItem* it = fList->at(fList->selected()); return it ? it->key : std::string(); }();
  const std::vector<std::string> q = words(fQuery);
  auto found = [&](const BrowseItem& it) {
    for (auto& w : q) if (it.find.find(w) == std::string::npos) return false;
    return true;
  };
  auto marked = [&](BrowseItem it) { it.fav = fTags.fav(it.key); it.tags = fTags.of(it.key); return it; };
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
  if (!fGroups && !S.empty()) {
    BrowseList::Section one{fTab == Presets ? "All presets" : fTab == Everything ? "Everything" : fTab == Library ? "Your library" : fTab == Favourites ? "All favourites" : fTags.name(fTag),
                            fTab == Tagged ? (SkColor)kTagColors[fTag - 1] : fTab == Favourites ? (SkColor)0xffffd166 : (SkColor)0xff8a93a6, {}};
    for (auto& g : S) for (auto& it : g.items) one.items.push_back(std::move(it));
    S.assign(1, std::move(one));
  }
  for (auto& g : S) order(g.items);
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
  if (onHeight) onHeight(cards() ? 0 : std::max(fListH, 340.f));
  relayout();
}

void BrowserDrawer::pickItem(int i) {
  const BrowseItem* it = fList->at(i);
  if (!it) return;
  fList->select(i);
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
    else if (fListen && sounds.hear) sounds.hear(it.path);
    return;
  }
  if (it.kind == BrowseItem::Saved) {
    if (sure && fLib.add) fLib.add(it);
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
  fList->mark(it.key, on, it.tags);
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
  const BrowseItem* now = nullptr;
  for (int i = 0; i < (int)fList->count() && !now; ++i) if (fList->at(i)->key == it.key) now = fList->at(i);
  fList->mark(it.key, now ? now->fav : it.fav, tags);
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
  items.push_back({fAskOn ? "Add a track with it" : changing() ? "Keep this one" : it.kind == BrowseItem::Sound ? "Put on the selected track" : it.group == "Tracks" ? "Add to the song" : "Add to the selected track", [this, it] { useItem(it, true); }});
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
