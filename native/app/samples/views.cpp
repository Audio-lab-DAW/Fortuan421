// Fortuan Native (task NGP samples): the sample browser and Where it clipped screens (see views.h).
#include "samples/views.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <cstdio>
#include <map>
#include <set>
#include <string_view>

#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "core/safe_text.h"
#include "core/ui/face_button.h"
#include "core/ui/menu_icons.h"
#include "core/ui/win_tab.h"
#include "devices/browser_list.h"
#include "yoga/Yoga.h"
#include "modules/skparagraph/include/Paragraph.h"
#include "samples/folder_tree.h"

namespace fn::smp {
using namespace fn::ui;

namespace {
const uint32_t kColors[8] = {0xffe5484d, 0xfff76b15, 0xffffc53d, 0xff46a758, 0xff12a594, 0xff3e63dd, 0xff8e4ec6, 0xffd6409f};
const char* const kAllFolders = "*";  // the first step of the path
const char* kColorNames[8] = {"Red", "Orange", "Yellow", "Green", "Teal", "Blue", "Purple", "Pink"};

void drawText(SkCanvas* c, const Ctx& x, const std::string& s, float px, float cy, float w, float size, SkColor col, bool bold = false) {
  if (s.empty() || w <= 4) return;
  TextStyle st;  // one line, an ellipsis when it does not fit
  st.size = size;
  st.color = col;
  st.weight = bold ? 600 : 400;
  st.maxLines = 1;
  auto p = x.text.layout(s, st, w);
  p->paint(c, px, cy - p->getHeight() / 2);
}

void drawMiniWave(SkCanvas* c, const std::string& pk, SkRect r, SkColor col) {
  if (pk.empty()) return;
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(col);
  const float bw = r.width() / (float)pk.size(), mid = r.centerY();
  for (size_t i = 0; i < pk.size(); ++i) {
    char ch = pk[i];
    int q = ch >= 'a' ? ch - 'a' + 10 : ch - '0';
    float h = std::max(0.5f, q / 35.f * r.height() / 2);
    c->drawRect(SkRect::MakeXYWH(r.left() + i * bw, mid - h, std::max(1.f, bw - 0.6f), 2 * h), p);
  }
}

std::string fmtBpm(double b) {
  if (!(b > 0)) return "";
  char s[24];
  std::snprintf(s, sizeof s, std::fabs(b - std::round(b)) < 0.05 ? "%.0f BPM" : "%.1f BPM", b);
  return s;
}
std::string shortKey(const Info& a) {
  if (a.keyRoot < 0) return "";
  static const char* N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  return std::string(N[a.keyRoot]) + (a.keyMode == 1 ? "m" : a.keyMode == 2 ? " note" : "");
}

class PanelBox : public Box {
 public:
  explicit PanelBox(float w) : Box(Box::Panel2, 8, true) { width(w).padding(12).gap(8); outset = 14; }
  std::function<void()> onClose;
  bool key(const KeyEvent& e) override {
    if (e.down && e.key == Key::Escape) { if (onClose) onClose(); window()->closeLayer(this); return true; }
    return false;
  }
};

class Swatch : public View {  // a colour dot to click (ring = the sample's colour)
 public:
  Swatch(uint32_t col, bool on, std::function<void()> click) : fCol(col), fOn(on), fClick(std::move(click)) { cursor = Cursor::Point; width(20).height(20); }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(fCol);
    c->drawCircle(10, 10, hovered() ? 7 : 6, p);
    if (fOn) {
      p.setStyle(SkPaint::kStroke_Style);
      p.setStrokeWidth(1.5f);
      p.setColor(x.th.ink);
      c->drawCircle(10, 10, 9, p);
    }
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down && e.button == 0) { if (fClick) fClick(); return true; }
    return false;
  }

 private:
  uint32_t fCol;
  bool fOn;
  std::function<void()> fClick;
};

class MiniWave : public View {
 public:
  MiniWave() { height(34); }
  std::string peaks;
  void paint(SkCanvas* c, const Ctx& x) override {
    SkPaint p;
    p.setColor(withAlpha(x.th.ink, 0.05f));
    c->drawRRect(SkRRect::MakeRectXY(bounds(), ui::ctlCorner(4), ui::ctlCorner(4)), p);
    drawMiniWave(c, peaks, bounds().makeInset(4, 3), withAlpha(x.th.accent, 0.85f));
  }
};
// 1240 -> 1,240
std::string thousands(int n) {
  std::string s = std::to_string(n);
  for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert((size_t)i, ",");
  return s;
}

// what was typed, as the heading of what sounds like it: one line, whole characters, not too long
std::string soundsLike(const std::string& typed) {
  std::string t = utf8::fix(typed);
  for (char& ch : t) if ((unsigned char)ch < 32 || ch == 127) ch = ' ';
  const size_t a = t.find_first_not_of(' '), b = t.find_last_not_of(' ');
  t = a == std::string::npos ? "" : t.substr(a, b - a + 1);
  if (t.size() > 40) t = utf8::cut(t, 38) + "\xE2\x80\xA6";
  return "Sounds like \"" + t + "\"";
}

// the line between the samples found by name and those found by sound; it is no row: nothing picks it
class SoundHead : public View {
 public:
  explicit SoundHead(const std::string& text) : fText(text) { height(26); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const float cy = bounds().centerY() + 2, W = bounds().width();
    TextStyle st;
    st.size = x.th.fs1;
    st.color = x.th.mut;
    st.weight = 600;
    st.maxLines = 1;
    auto p = x.text.layout(fText, st, W - 28);
    p->paint(c, 8, cy - p->getHeight() / 2);
    const float from = 8 + p->getLongestLine() + 10;
    if (from >= W - 6) return;
    SkPaint l;
    l.setColor(x.th.line);
    c->drawRect(SkRect::MakeLTRB(from, std::round(cy), W - 6, std::round(cy) + 1), l);
  }
  std::string describe() const override { return fText; }

 private:
  std::string fText;
};

// says when it gets the keys
class SearchField : public TextField {
 public:
  using TextField::TextField;
  std::function<void()> onKeys;
  void focusChanged() override {
    TextField::focusChanged();
    if (focused() && onKeys) onKeys();
  }
};
}  // namespace

// ------------------------------------------------------------------------------------------------- a sound's line
SkRect sampleSignBox(const SkRect& row, float indent) { return SkRect::MakeXYWH(row.left() + indent + 34, row.centerY() - 7, signWidth(Sign::Cassette, 14), 14); }

void drawSampleLine(SkCanvas* c, const Ctx& x, const SkRect& b, const SampleLine& l) {
  const Sample& s = l.s;
  const SkColor ink = dev::browseInk(x.th, l.selected, x.th.ink), quiet = dev::browseQuiet(x.th, l.selected, x.th.lab);
  const bool lit = l.selected && x.th.flat;
  SkPaint p;
  p.setAntiAlias(true);
  if (x.th.flat) dev::drawBrowseRow(c, x.th, b, l.selected, l.hot);
  else if (l.selected || l.hot) {
    p.setColor(l.selected ? withAlpha(x.th.accentFill, 0.8f) : withAlpha(x.th.ink, 0.06f));
    c->drawRRect(SkRRect::MakeRectXY(b, ui::ctlCorner(4), ui::ctlCorner(4)), p);
  }
  const float x0 = b.left() + l.indent;
  if (s.color) {  // its colours one under the other
    const float h = (b.height() - 6) / (float)(1 + s.more.size());
    for (size_t i = 0; i <= s.more.size(); ++i) { p.setColor(i ? s.more[i - 1] : s.color); c->drawRect(SkRect::MakeXYWH(x0, b.top() + 3 + i * h, 3, h), p); }
  }
  const float cy = b.centerY();
  if (x.th.flat) dev::drawBrowserStar(c, {x0 + 14, cy}, 5.5f, s.fav ? 0xffffd166 : lit ? quiet : x.th.dis, s.fav);  // colour: the gold star of the other tabs
  else drawText(c, x, s.fav ? "\xE2\x98\x85" : "\xE2\x98\x86", x0 + 8, cy, 16, x.th.fs2, s.fav ? x.th.unit : x.th.dis);
  // columns from the right: wave, key, tempo, kind; the name takes the rest
  const float W0 = b.width() - l.indent;  // in the narrow Browser the tempo goes first, then the key: the name stays readable
  const float waveW = W0 < 420 ? 48 : l.compact ? 70 : 96, keyW = W0 < 300 ? 0 : 52, bpmW = W0 < 420 ? 0 : 64, kindW = l.compact ? 0 : 62;
  float r = b.right() - 6 - waveW;
  if (s.a.v == 1) drawMiniWave(c, s.a.peaks, SkRect::MakeXYWH(r, b.top() + 4, waveW, b.height() - 8), lit ? quiet : withAlpha(s.color ? s.color : x.th.accent, 0.8f));
  else drawText(c, x, s.a.v == 0 ? "listening\xE2\x80\xA6" : "can't read", r, cy, waveW, x.th.fs1, lit ? quiet : x.th.dis);
  r -= keyW + 6;
  if (keyW > 0) drawText(c, x, shortKey(s.a), r, cy, keyW, x.th.fs1, lit ? quiet : l.fit.key == 1 ? x.th.ok : l.fit.key == 0 ? x.th.warn : x.th.lab);
  r -= bpmW + 4;
  if (bpmW > 0) drawText(c, x, fmtBpm(s.a.bpm), r, cy, bpmW, x.th.fs1, lit ? quiet : l.fit.tempo == 1 ? x.th.ok : l.fit.tempo == 0 ? x.th.warn : x.th.lab);
  if (kindW > 0) { r -= kindW + 4; drawText(c, x, s.a.kind, r, cy, kindW, x.th.fs1, lit ? quiet : x.th.mut); }
  float nx = x0 + 34, nameW = r + 4 - nx;
  if (l.heard.on(s.path)) {
    const SkRect g = sampleSignBox(b, l.indent);
    drawSign(c, Sign::Cassette, {g.left(), g.top()}, g.height(), ink, l.heard.turned());
    nx += g.width() + 5;
    nameW -= g.width() + 5;
  } else if (l.bySound) {  // while it is heard the cassette stands there
    static const Glyph wave = glyphNamed("wave");
    drawGlyph(c, wave, {nx + 6, cy}, quiet, 12);
    nx += 17;
    nameW -= 17;
  }
  if (l.score >= 0) {
    char t[16];
    std::snprintf(t, sizeof t, "%d%%", (int)std::lround(l.score * 100));
    drawText(c, x, t, r - 40, cy, 38, x.th.fs1, lit ? ink : x.th.accent);
    nameW -= 42;
  }
  drawText(c, x, s.name, nx, cy, nameW - 8, x.th.fs2, l.selected || x.th.flat ? ink : x.th.lab);
  if (l.fit.ok) { p.setColor(lit ? ink : x.th.ok); c->drawCircle(x0 + 27, cy, 2.5f, p); }
}

// ------------------------------------------------------------------------------------------------- SampleRow
class SampleRow : public View {
 public:
  SampleRow(const Sample& s, SampleBrowser* b, double score, Fit fit, bool compact, bool bySound = false)
      : fS(s), fB(b), fScore(score), fFit(std::move(fit)), fCompact(compact), fBySound(bySound) {
    cursor = Cursor::Point;
    height(compact ? dev::kBrowseRow : 26);
    tip = (bySound ? "Found by its sound  \xC2\xB7  " : "") + s.path;
  }
  bool bySound() const { return fBySound; }
  bool held() const { return fHeld; }
  const Sample& sample() const { return fS; }
  bool selected = false;
  SkRect signBox() const { return sampleSignBox(bounds(), 0); }
  void paint(SkCanvas* c, const Ctx& x) override { drawSampleLine(c, x, bounds(), {fS, fFit, fB->heard(), fCompact, selected, hovered(), fScore, 0, fBySound}); }
  bool pointer(const PointerEvent& e, SkPoint at) override {
    if (fHeld && e.kind != PointerEvent::Down) {  // held and moved: it is dragged onto a track
      if (e.kind == PointerEvent::Move) fMoving = fMoving || std::hypot(e.x - fDown.x(), e.y - fDown.y()) > 6;
      const bool up = e.kind == PointerEvent::Up;
      if (up) fHeld = false;
      if (fMoving && fB->onDrag) fB->onDrag(fS, up ? 2 : 1, {e.x, e.y});
      if (up) fMoving = false;
      return true;
    }
    if (e.kind != PointerEvent::Down) return false;
    fHeld = fMoving = false;
    if (e.button == 1) { fB->select(fS.path); fB->rowMenu(fS.path, SkPoint{winRect().left() + at.x(), winRect().top() + at.y()}); return true; }
    if (e.button != 0) return false;
    if (at.x() < 24) { fB->select(fS.path); fB->toggleFav(fS.path); return true; }
    if (e.clicks == 1) { fHeld = true; fDown = {e.x, e.y}; }
    fB->select(fS.path);
    if (e.clicks >= 2) fB->previewSelected();
    return true;
  }
  std::string describe() const override { return "sample " + fS.name; }

 private:
  bool fHeld = false, fMoving = false;
  SkPoint fDown{0, 0};
  Sample fS;
  SampleBrowser* fB;
  double fScore;
  Fit fFit;
  bool fCompact, fBySound;
};

// ------------------------------------------------------------------------------------------------- SampleBrowser
SampleBrowser::SampleBrowser(Library& lib, SampleHost& host, bool compact, SoundSearch* sound) : fLib(lib), fHost(host), fCompact(compact), fSound(sound) {
  gap(6).alignItems(3);
  clips = true;
  View* bar = fBar = add<View>();
  bar->row().alignItems(1).gap(6);
  auto* search = bar->add<SearchField>("", "", compact ? 200 : 260);
  search->onKeys = [this] { if (fSound) fSound->warm(); };
  fSearch = search;
  fSearch->onChange = [this](const std::string& q) { setQuery(q); };
  fBFav = bar->add<Button>("\xE2\x98\x85", [this] { setFavOnly(!fFav); });
  fBFav->tip = "Favourites only";
  fBFits = bar->add<Button>("Fits this song", [this] { setFitsOnly(!fFits); });
  fBFits->tip = "Key fits the song's key, tempo within 3 %";
  View* kinds = bar->add<ChoiceBox>(6);
  for (auto [k, t] : std::vector<std::pair<std::string, std::string>>{{"", "All"}, {"one-shot", "One-shots"}, {"loop", "Loops"}, {"long", "Long"}}) {
    if (compact && k == "long") continue;
    auto* b = kinds->add<FaceButton>(FaceButton::Choice, "", t, [this, k = k] { setKind(k); });
    fKinds.push_back({k, b});
  }
  View* sp = fRoom = bar->add<View>();
  sp->grow(1);
  fBTempo = bar->add<FaceButton>(FaceButton::Tick, "", "At song tempo", [this] { songTempo = !songTempo; fBTempo->setOn(songTempo); });
  fBTempo->setOn(songTempo);
  fBTempo->tip = "Preview loops at the song's tempo";
  bar->add<Button>("+ Folder", [this] { addFolder(); })->tip = "Add a folder and all sounds in it";
  if (compact) {
    using dev::BrowseView;
    constexpr auto bit = dev::BrowseLook::bit;
    fSwitch = bar->add<dev::ViewSwitch>(bit(BrowseView::List) | bit(BrowseView::Columns) | bit(BrowseView::Pictures), false);
  }

  View* body = add<View>();
  body->row().grow(1).gap(8).alignItems(3);
  if (compact) {  // a part of the Browser: its heading, where you are, the list
    for (View* v : {fBar}) YGNodeStyleSetMargin(v->node(), YGEdgeHorizontal, dev::kPagePad);
    fPart = body->add<dev::BrowsePart>();
    fPart->grow(1);
    YGNodeStyleSetFlexBasis(fPart->node(), 0);
    fPartHead = fPart->add<dev::PartHead>([this] { fShut = !fShut; showViews(); });
    fPath = fPart->add<dev::PathLine>();
    fPath->onPick = [this](const std::string& id) {
      if (id == kAllFolders) { select(""); fTree->select(""); fTreeScroll->scrollTo(0); return; }
      select("");
      fTree->show(id);
    };
    body = fPart;
  }
  fTreeScroll = body->add<dev::ListScroll>();
  fTreeScroll->grow(1);
  fTree = fTreeScroll->content()->add<FolderTree>(fLib, fHeard, compact);
  fTree->onPick = [this](const std::string& path, bool sound) { focus(); select(sound ? path : ""); };
  fTree->onHear = [this](const std::string&) { previewSelected(); };
  fTree->onUse = [this](const std::string&) { insertSelected(); };
  fTree->onStar = [this](const std::string& path) { toggleFav(path); };
  fTree->onMenu = [this](const std::string& path, SkPoint at) { rowMenu(path, at); };
  fTree->onDrag = [this](const Sample& s, int phase, SkPoint win) { if (onDrag) onDrag(s, phase, win); };
  fTree->onWhere = [this] { showPath(); };
  fTree->onLookAgain = [this] { fLib.rescan(); refresh(); };
  fTree->onReveal = [this](SkRect r, bool toTop) {
    const float top = fTreeScroll->offset(), h = fTreeScroll->bounds().height();
    if (toTop || r.top() < top) fTreeScroll->scrollTo(r.top());
    else if (r.bottom() > top + h) fTreeScroll->scrollTo(r.bottom() - h);
  };
  fScroll = body->add<ScrollView>();
  fScroll->grow(1);
  fList = fScroll->content();
  if (!compact) fList->gap(1).padding(2);
  if (compact) {  // the other views of the Browser: the same samples as cards, or by their folders
    fCardScroll = body->add<ScrollView>();
    fCardScroll->grow(1);
    fCards = fCardScroll->content()->add<dev::BrowseList>(&fPics);
    fColumns = body->add<dev::ColumnsView>(&fPics);
    fColumns->grow(1);
    fCards->help = fColumns->help = "Click to pick it, double-click to hear it, or drag it onto a track. The star makes it a favourite";
    auto pick = [this](const std::string& path, int clicks) { focus(); select(path); if (clicks > 1) previewSelected(); };
    auto drag = [this](const dev::BrowseItem& it, int phase, SkPoint win) { if (Sample s; onDrag && fLib.get(it.path, &s)) onDrag(s, phase, win); };
    auto tags = [this](const dev::BrowseItem& it, SkPoint at) { if (Sample s; tagMenu && window() && fLib.get(it.path, &s)) openMenu(*window(), tagMenu(s), at); };
    auto menu = [this](const std::string& path, SkPoint at) { select(path); rowMenu(path, at); };
    fCards->onClick = [this, pick](int i, int clicks) { pick(std::string(fCards->at(i)->path), clicks); };
    fCards->onDrag = drag;
    fCards->onStar = [this](int i) { toggleFav(std::string(fCards->at(i)->path)); };
    fCards->onDot = [this, tags](int i, SkPoint at) { tags(*fCards->at(i), at); };
    fCards->onMenu = [this, menu](int i, SkPoint at) { menu(std::string(fCards->at(i)->path), at); };
    fColumns->ask = [this](const std::vector<const dev::ColNode*>& path) { return folderNodes(path.empty() ? nullptr : &path.back()->it.key); };
    fColumns->onPick = [pick](const dev::ColNode& n, int clicks) { if (n.item) pick(n.it.path, clicks); };
    fColumns->onDrag = [drag](const dev::ColNode& n, int phase, SkPoint win) { drag(n.it, phase, win); };
    fColumns->onStar = [this](const dev::ColNode& n) { toggleFav(n.it.path); };
    fColumns->onDot = [tags](const dev::ColNode& n, SkPoint at) { tags(n.it, at); };
    fColumns->onMenu = [menu](const dev::ColNode& n, SkPoint at) { if (n.item) menu(n.it.path, at); };
  }
  fDetail = compact ? add<View>() : body->add<View>();
  if (compact) {
    fDetail->row().alignItems(1).gap(6);
    YGNodeStyleSetMinHeight(fDetail->node(), 28);  // more in the narrow panel, where its buttons need two lines
  }
  else fDetail->width(230).gap(6);
  fInfo = fDetail->add<Label>("", 1, Label::Lab);
  fInfo->lines(compact ? 1 : 8);
  if (compact) fInfo->grow(1);
  View* foot = add<View>();
  foot->row().alignItems(1).justify(3).gap(6).wrap();
  fStatus = foot->add<Label>("", 1, Label::Mut);
  fStatus->oneLine().shrink(1);
  fSoundBox = foot->add<View>();
  fSoundBox->row().alignItems(1).gap(8).shrink(0);
  fSoundText = fSoundBox->add<Label>("", 1, Label::Mut);
  fSoundText->oneLine();
  fSoundBtn = fSoundBox->add<Button>("", [this] { askForSound(); });
  fSoundBox->setHidden(true);
  // the library's version has grown by then too: paint() sees that when the view comes into sight
  if (fSound) fSoundTok = fSound->observe([this] { if (inSight()) wakeAt(now()); });
  if (compact) for (View* v : {(View*)fDetail, foot}) YGNodeStyleSetMargin(v->node(), YGEdgeHorizontal, dev::kPagePad);
  for (auto& [k, b] : fKinds) b->setOn(k == fKind);
  if (compact) setLook(dev::BrowseLook());
  refresh();
}

void SampleBrowser::setSlim(bool on) {
  dev::slimBar(fBar, fSearch, 200, 0, on);
  fRoom->setHidden(on);
  if (fSwitch) fSwitch->setHidden(on);
  if (fColumns) fColumns->setSlim(on);
}

void SampleBrowser::setLook(const dev::BrowseLook& look) {
  if (!fSwitch) return;
  const dev::BrowseLook l = fSwitch->shown(look);
  const bool other = l.view != fView;
  fView = l.view;
  fCards->setView(dev::BrowseView::Pictures, l.size);
  fColumns->setColumn(l.column);
  if (other) rebuildList(); else otherViews();
  showViews();
  relayout();
}

bool SampleBrowser::treeMode() const { return !similarMode() && fQuery.empty() && !fFav && !fFits && fKind.empty() && !fLib.folders().empty(); }

void SampleBrowser::showViews() {
  const bool list = fView == dev::BrowseView::List, tree = treeMode();
  fScroll->setHidden(!list || tree || fShut);
  fTreeScroll->setHidden(!list || !tree || fShut);
  if (fCardScroll) fCardScroll->setHidden(fView != dev::BrowseView::Pictures || fShut);
  if (fColumns) fColumns->setHidden(fView != dev::BrowseView::Columns || fShut);
  if (!fPart) return;
  fPartHead->set(similarMode() ? "Similar" : "Samples", tree ? (int)fLib.size() : (int)fRows.size(), !fShut);
  showPath();
  relayout();
}

// Samples > a folder > a folder in it, as far as something is chosen in the tree
void SampleBrowser::showPath() {
  if (!fPath) return;
  std::vector<dev::PathLine::Step> s{{"Samples", kAllFolders}};
  if (treeMode()) for (auto& r : fTree->where()) s.push_back({r.name, r.path});
  fPath->set(std::move(s));
  fPath->setHidden(fShut || !treeMode() || fView != dev::BrowseView::List);
}

dev::BrowseItem SampleBrowser::itemOf(const Sample& s) const {
  dev::BrowseItem it;
  it.kind = dev::BrowseItem::Sound;
  it.path = it.key = s.path;
  it.name = s.name;
  it.sub = s.a.kind + (s.a.bpm > 0 ? " \xC2\xB7 " + fmtBpm(s.a.bpm) : "") + (s.a.keyRoot >= 0 ? " \xC2\xB7 " + shortKey(s.a) : "");
  it.peaks = s.a.peaks;
  it.fav = s.fav;
  if (tagBits) it.tags = tagBits(s);
  return it;
}

namespace {
std::string folderOf(const std::string& path) { const size_t e = path.find_last_of("/\\"); return e == std::string::npos ? "" : path.substr(0, e); }
std::string lastOf(const std::string& dir) { const size_t e = dir.find_last_of("/\\"); return e == std::string::npos || e + 1 >= dir.size() ? dir : dir.substr(e + 1); }
}  // namespace

// Columns: the tree of the folders; while something is searched, the folders the shown samples lie in and what is in one
std::vector<dev::ColNode> SampleBrowser::folderNodes(const std::string* folder) {
  std::vector<dev::ColNode> v;
  if (treeMode()) {
    for (auto& r : fTree->inside(folder)) {
      dev::ColNode n;
      n.name = r.name;
      if (r.folder) {
        n.icon = "tab.files";
        n.color = dev::kFolderCol;
        n.it.key = r.path;
        n.n = r.count;
        n.more = true;
      } else {
        Sample s;
        if (!fLib.get(r.path, &s)) continue;
        n.item = true;
        n.it = itemOf(s);
      }
      v.push_back(std::move(n));
    }
    if (v.empty()) {
      dev::ColNode n;
      n.note = true;
      n.name = "No sounds in here";
      v.push_back(std::move(n));
    }
    return v;
  }
  std::map<std::string, size_t> at;
  for (auto* r : fRows) {
    const Sample& s = r->sample();
    const std::string dir = folderOf(s.path);
    if (folder) {
      if (dir != *folder) continue;
      dev::ColNode n;
      n.name = s.name;
      n.item = true;
      n.it = itemOf(s);
      if (r->bySound()) n.sub = "by sound";
      v.push_back(std::move(n));
      continue;
    }
    const auto [k, isNew] = at.emplace(dir, v.size());
    if (isNew) {
      dev::ColNode n;
      n.name = lastOf(dir);
      n.icon = "tab.files";
      n.color = dev::kFolderCol;
      n.it.key = dir;
      n.n = 0;
      n.more = true;
      v.push_back(std::move(n));
    }
    ++v[k->second].n;
  }
  if (!folder) std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.name < b.name; });
  return v;
}

// the cards or the columns show the list's samples; the same ones again keep their place
void SampleBrowser::otherViews() {
  if (!fCards || fView == dev::BrowseView::List) return;
  if (fView == dev::BrowseView::Columns) { fColumns->reset(); return; }
  dev::BrowseList::Section S{similarMode() ? "Similar" : "Samples", 0xff46a758, {}};  // colour: the Samples tab's own green
  dev::BrowseList::Section heard{soundsLike(fWords), S.color, {}};
  for (auto* r : fRows) (r->bySound() ? heard : S).items.push_back(itemOf(r->sample()));
  std::vector<dev::BrowseList::Section> v;
  if (!S.items.empty()) v.push_back(std::move(S));
  if (!heard.items.empty()) v.push_back(std::move(heard));
  fCards->set(std::move(v));
  fCards->select(fCards->find(fSel));
}

SampleBrowser::~SampleBrowser() {
  if (fSound) fSound->unobserve(fSoundTok);
  fHost.stopPreview();
}

void SampleBrowser::say(const std::string& s) {
  lastMessage = s;
  if (window()) window()->notify(s, 0);
}

void SampleBrowser::setQuery(const std::string& q) {
  if (q != fQuery) fScroll->scrollTo(0);  // the names are at the top
  fQuery = q;
  if (!q.empty()) fShut = false;
  fSimTo.clear();
  fSimSong = false;
  rebuildList();
}
// after the click: the row that was clicked is made anew
void SampleBrowser::marked() {
  if (onMarks) onMarks();
  wakeAt(now());
}
void SampleBrowser::toggleFav(const std::string& path) {
  Sample s;
  if (!fLib.get(path, &s)) return;
  fLib.setFav(path, !s.fav);
  marked();
}

void SampleBrowser::setFavOnly(bool on) { fFav = on; fSounds.clear(); fBFav->setOn(on); rebuildList(); }
void SampleBrowser::setFitsOnly(bool on) { fFits = on; fSounds.clear(); fBFits->setOn(on); rebuildList(); }
void SampleBrowser::setKind(const std::string& k) {
  fKind = k;
  fSounds.clear();
  for (auto& [kk, b] : fKinds) b->setOn(kk == k);
  rebuildList();
}
void SampleBrowser::showSimilar(const std::string& path, bool sameKind) { fSimTo = path; fSimSame = sameKind; fSimSong = false; rebuildList(); }
void SampleBrowser::showSimilarTo(const Info& a, const std::string& name) {
  fSimInfo = a;
  fSimName = name;
  fSimTo.clear();
  fSimSame = false;
  fSimSong = true;
  rebuildList();
}
void SampleBrowser::clearSimilar() { fSimTo.clear(); fSimSong = false; rebuildList(); }

std::vector<std::string> SampleBrowser::shownPaths() const {
  std::vector<std::string> v;
  if (treeMode()) for (auto& f : fLib.files()) v.push_back(f.path);
  else for (auto* r : fRows) v.push_back(r->sample().path);
  return v;
}

void SampleBrowser::refresh() {
  fSeen = fLib.version();
  fSeenHeard = fLib.soundVersion();
  rebuildList();
}

void SampleBrowser::addFolder() {
  fHost.pickFolder([this](const std::string& d) {
    if (d.empty()) return;
    const int n = fLib.addFolder(d);
    say(n ? "Added \xE2\x80\x9C" + lastOf(d) + "\xE2\x80\x9D: " + std::to_string(n) + (n == 1 ? " sound" : " sounds") : "There is no sound in this folder");
    showFolder(d);
  });
}

void SampleBrowser::showFolder(const std::string& dir) {
  fQuery.clear();
  fShut = false;
  if (!fSearch->value().empty()) fSearch->setValue("");
  fSimTo.clear();
  fSimSong = fFav = fFits = false;
  fKind.clear();
  fBFav->setOn(false);
  fBFits->setOn(false);
  for (auto& [k, b] : fKinds) b->setOn(k.empty());
  fSel.clear();
  refresh();
  fTree->show(dir);
  if (fColumns && fView == dev::BrowseView::Columns) fColumns->openPath({lastOf(dir)});
}

void SampleBrowser::rebuildList() {
  fList->clearChildren();
  fRows.clear();
  fByName = 0;
  bool waiting = false;
  SongInfo song = fHost.song();
  const bool tree = treeMode();
  if (tree) {
    fTree->refresh(song);
    fTree->select(fSel.empty() && fTree->folder(fTree->selected()) ? fTree->selected() : fSel);
  }
  if (similarMode()) {
    Sample to;
    if (fSimSong) to.name = fSimName; else fLib.get(fSimTo, &to);
    auto* back = fList->add<Button>("\xE2\x86\x90 Back   \xC2\xB7   Similar to " + to.name + (fSimSame ? " (same kind)" : ""), [this] { clearSimilar(); });
    back->alignSelf(0);
    for (auto& [s, score] : fSimSong ? fLib.similarTo(fSimInfo, 60) : fLib.similar(fSimTo, 60, fSimSame)) {
      auto* r = fList->add<SampleRow>(s, this, score, fits(s.a, song), fCompact);
      fRows.push_back(r);
    }
  } else if (!tree || fView == dev::BrowseView::Pictures) {
    Query q;
    q.text = fQuery;
    q.favOnly = fFav;
    q.fitsOnly = fFits;
    q.kind = fKind;
    q.song = song;
    q.limit = 400;
    SoundResults found;
    if (fSound) found = fSound->search(q);
    else for (auto& s : fLib.search(q)) found.list.push_back({std::move(s), false, 0});
    if (!fSound) found.byName = found.list.size();
    waiting = found.waiting;
    fByName = found.byName;
    if (!waiting) {
      fWords = fQuery;
      fSounds.assign(found.list.begin() + (long)found.byName, found.list.end());
    } else {  // the words are being read, a moment: what sounded like the ones before stays, so nothing flickers while one types
      std::set<std::string_view> named;
      for (auto& m : found.list) named.insert(m.s.path);
      fSounds.erase(std::remove_if(fSounds.begin(), fSounds.end(), [&](auto& m) { return named.count(m.s.path) > 0; }), fSounds.end());
    }
    auto put = [&](const Sample& s, bool bySound) { fRows.push_back(fList->add<SampleRow>(s, this, -1, fits(s.a, song), fCompact, bySound)); };
    for (size_t i = 0; i < fByName; ++i) put(found.list[i].s, false);
    if (!fSounds.empty()) fList->add<SoundHead>(soundsLike(fWords));
    for (auto& m : fSounds) put(m.s, true);
  }
  for (auto* r : fRows) r->selected = r->sample().path == fSel;
  footer();
  if (tree) {}
  else if (fRows.empty() && fLib.size() == 0) fList->add<Label>("Add a folder of samples with + Folder.", 2, Label::Mut);
  else if (fRows.empty() && !waiting) fList->add<Label>("Nothing matches.", 2, Label::Mut);
  showViews();
  otherViews();
  showDetail();
  relayout();
  watch(now());
}

// the search by sound in a few words, "" when there is nothing to say: it is ready and has heard everything
std::string SampleBrowser::soundLine() const {
  using State = SoundSearch::State;
  if (!fSound) return "";
  switch (fSound->state()) {
    case State::Unavailable: case State::Off: return "";
    case State::Downloading: return "Getting sound search " + std::to_string((int)(fSound->downloadFrac() * 100)) + " %";
    case State::Preparing: return "Listening\xE2\x80\xA6";  // how many it knows is only read then
    case State::Failed: return "Sound search failed";
    case State::Ready: break;
  }
  const auto p = fSound->progress();
  if (p.done >= p.total || fLib.todo() > 0) return "";  // first every sample gets its fingerprint; the foot says that already
  return "Listening " + thousands(p.done) + " of " + thousands(p.total);
}

void SampleBrowser::footer() {
  using State = SoundSearch::State;
  const int todo = fLib.todo();
  std::string st = (treeMode() && fRows.empty() ? "" : std::to_string(fRows.size()) + " shown \xC2\xB7 ") + std::to_string(fLib.size()) + " samples";
  if (todo) st += " \xC2\xB7 listening to " + std::to_string(todo) + " (only while stopped)";
  if (st != fStatus->text()) fStatus->setText(st);
  const State s = fSound ? fSound->state() : State::Unavailable;
  const bool ready = s == State::Ready;
  fSearch->setPlaceholder(ready ? "Search name or sound\xE2\x80\xA6" : "Search name, tag, key, bright\xE2\x80\xA6");
  fSearch->tip = ready ? "Search by name, tag, kind or key, or say what it sounds like (dog, car alarm, rain)"
                       : "Search samples by name, tag, kind, key or sound (bright, dark, short\xE2\x80\xA6)";
  const std::string line = soundLine();
  fMoves = todo > 0 || s == State::Downloading || s == State::Preparing || (ready && !line.empty());
  const bool button = s == State::Off || s == State::Failed;
  if (line != fSoundText->text()) fSoundText->setText(line);
  fSoundText->setHidden(line.empty());
  fSoundBtn->setHidden(!button);
  const std::string word = s == State::Failed ? "Try again" : "Search by sound";
  if (word != fSoundBtn->describe()) fSoundBtn->setText(word);
  fSoundBtn->tip = s == State::Off ? "Type car and find what sounds like one, whatever its name" : "";
  fSoundBox->tip = s == State::Failed ? fSound->error()
                   : ready || s == State::Preparing ? "Samples not heard yet are found by name. It listens only while stopped" : "";
  fSoundBox->setHidden(!button && line.empty());
}

void SampleBrowser::askForSound() {
  if (!fSound || !window()) return;
  const int mb = (int)std::lround(fSound->downloadMb());
  if (fSound->state() != SoundSearch::State::Off || mb < 1) { fSound->enable(); return; }
  openAsk(*window(), fSoundBtn->winRect(), "Search samples by sound?",
          "Type car and find what sounds like one, whatever its name. Downloads " + std::to_string(mb) + " MB once, then works on this computer.",
          {"Not now", "Get"}, [s = fSound](int b) { if (b == 1) s->enable(); }, window()->theme().accentFill);
}

bool SampleBrowser::inSight() const {
  if (!window()) return false;
  for (const View* v = this; v; v = v->parent()) if (v->hidden()) return false;
  return true;
}

void SampleBrowser::watch(double t) {
  if (!inSight()) return;  // paint() starts it again
  if (fLib.version() != fSeen) wakeAt(t);
  else if (fMoves) wakeAt(t + 0.5);
}

void SampleBrowser::paint(SkCanvas*, const Ctx&) { watch(now()); }

void SampleBrowser::wake(double t) {
  if (!inSight()) return;
  const uint64_t v = fLib.version(), h = fLib.soundVersion();
  if (v == fSeen) {
    footer();
  } else if (std::any_of(fRows.begin(), fRows.end(), [](auto* r) { return r->held(); })) {
    wakeAt(t + 0.2);  // a row is held, perhaps on its way to a track: the list waits
    return;
  } else if (v - fSeen == h - fSeenHeard && (similarMode() || soundQuery(fQuery).empty())) {
    fSeen = v;  // more samples were heard and nothing is typed: the list stays what it is
    fSeenHeard = h;
    footer();
  } else {
    const float off = fScroll->offset();
    refresh();
    fScroll->scrollTo(off);
    if (fSound && fSearch->focused()) fSound->warm();  // it got ready while the field had the keys
  }
  watch(t);
}

void SampleBrowser::select(const std::string& path) {
  fSel = path;
  for (auto* r : fRows) {
    bool s = r->sample().path == path;
    if (s != r->selected) { r->selected = s; r->invalidate(); }
  }
  if (!path.empty()) fTree->select(path);
  if (fCards && fView == dev::BrowseView::Pictures) fCards->select(fCards->find(path));
  showDetail();
}

void SampleBrowser::showDetail() {
  // rebuild the detail side for the selection
  while (fDetail->children().size() > 1) fDetail->removeChild(fDetail->children().back().get());
  Sample s;
  if (fSel.empty() || !fLib.get(fSel, &s)) {
    fInfo->setText(fCompact ? "" : "Pick a sample: double-click previews, right-click for more.");
    return;
  }
  SongInfo song = fHost.song();
  Fit f = fits(s.a, song);
  std::string info = s.name;
  if (fCompact) {
    info += "  \xC2\xB7 " + s.a.kind + (s.a.bpm > 0 ? " \xC2\xB7 " + fmtBpm(s.a.bpm) : "") + (s.a.keyRoot >= 0 ? " \xC2\xB7 " + keyName(s.a.keyRoot, s.a.keyMode) : "");
  } else {
    char d[64];
    std::snprintf(d, sizeof d, "%.2f s", s.a.d);
    info += "\n" + s.a.kind + " \xC2\xB7 " + d + (s.a.bpm > 0 ? " \xC2\xB7 " + fmtBpm(s.a.bpm) : "");
    if (s.a.keyRoot >= 0) info += "\nKey " + keyName(s.a.keyRoot, s.a.keyMode);
    if (!s.a.words.empty()) { info += "\nSounds"; for (auto& w : s.a.words) info += " " + w; }
    info += "\n" + std::string(f.ok ? "Fits this song: " : "This song: ") + f.why;
    if (!s.tags.empty()) { info += "\nTags:"; for (auto& t : s.tags) info += " #" + t; }
  }
  fInfo->setText(info);
  if (!fCompact) {
    auto* w = fDetail->add<MiniWave>();
    w->peaks = s.a.peaks;
  }
  View* b1 = fDetail->add<View>();
  b1->row().gap(4).wrap();
  b1->add<Button>("\xE2\x96\xB6 Preview", [this] { previewSelected(); });
  b1->add<Button>("Similar", [this] { showSimilar(fSel); });
  b1->add<Button>("To a track", [this] { insertSelected(); });
  b1->add<Button>(s.fav ? "\xE2\x98\x85" : "\xE2\x98\x86", [this] { toggleFav(fSel); })->tip = "Favourite";
  b1->add<Button>("To Sampler", [this] { samplerSelected(); })->tip = "On every key of a new Sampler track";
  if (!fCompact) {
    View* cs = fDetail->add<View>();
    cs->row().gap(4).wrap();
    for (int i = 0; i < 8; ++i) {
      auto* b = cs->add<Swatch>(kColors[i], s.has(kColors[i]), [this, i, on = s.has(kColors[i])] { fLib.putColor(fSel, kColors[i], !on); marked(); });
      b->tip = kColorNames[i];
    }
    fTag = fDetail->add<TextField>("", "Add a tag + Enter", 210);
    fTag->onEnter = [this](const std::string& t) { fLib.addTag(fSel, t); refresh(); };
  }
  relayout();
}

void SampleBrowser::heardRow(bool all) {
  for (SampleRow* r : fRows)
    if (r->sample().path == fHeard.key()) { if (all) r->invalidate(); else r->invalidate(r->signBox()); }
  fTree->heardMoved(all);
}

bool SampleBrowser::tick(double now) {
  const auto did = fHeard.tick(now);
  if (did != HeardSound::Wait) heardRow(did == HeardSound::End);
  return did != HeardSound::End;
}

void SampleBrowser::previewSelected() {
  Sample s;
  if (fSel.empty() || !fLib.get(fSel, &s)) return;
  double rate = 1;
  if (songTempo && s.a.bpm > 0) {
    Fit f = fits(s.a, fHost.song());
    rate = f.tempo == 1 ? f.rate : fHost.song().bpm / s.a.bpm;
    // a far-off tempo plays as recorded rather than at a silly speed
    if (rate < 0.5 || rate > 2) rate = 1;
  }
  std::string why;
  bool ok = false;
  heardRow(true);
  if (fHeard.begin(s.path, [&] { ok = fHost.preview(s, rate, &why); })) animate();
  heardRow(true);
  if (ok) {
    char m[96];
    std::snprintf(m, sizeof m, "Preview %s%s", s.name.c_str(), rate != 1 ? (" at " + std::to_string((int)std::lround(rate * 100)) + " %").c_str() : "");
    lastMessage = m;
  } else {
    say(why.empty() ? "No preview" : why);
  }
}

void SampleBrowser::insertSelected() {
  Sample s;
  if (fSel.empty() || !fLib.get(fSel, &s)) return;
  std::string why;
  if (fHost.insert(s, &why)) say("Added " + s.name + " to the track");
  else say(why.empty() ? "Could not add it" : why);
}

void SampleBrowser::samplerSelected() {
  Sample s;
  if (fSel.empty() || !fLib.get(fSel, &s)) return;
  std::string why;
  if (fHost.toSampler(s, &why)) say(s.name + " is on a new Sampler track");
  else say(why.empty() ? "Could not add it" : why);
}

void SampleBrowser::rowMenu(const std::string& path, SkPoint at) {
  if (!window()) return;
  Sample s;
  if (!fLib.get(path, &s)) return;
  std::vector<ui::MenuItem> colours;
  for (int i = 0; i < 8; ++i) {
    ui::MenuItem m{kColorNames[i], [this, path, i, on = s.has(kColors[i])] { fLib.putColor(path, kColors[i], !on); marked(); }};
    m.check = true;
    m.checked = s.has(kColors[i]);
    colours.push_back(m);
  }
  ui::MenuItem col{"Colour", nullptr};
  col.kids = colours;
  if (tagMenu) {
    col.label = "Colour tags";
    col.kids = tagMenu(s);
  }
  ui::MenuItem fav{s.fav ? "Remove from favourites" : "Add to favourites", [this, path, f = s.fav] { fLib.setFav(path, !f); marked(); }};
  std::vector<ui::MenuItem> items = {
      {"Find similar", [this, path] { showSimilar(path); }},
      {"Find similar, same kind only", [this, path] { showSimilar(path, true); }},
      {"-"},
      {"Preview", [this] { previewSelected(); }},
      {"To a track", [this] { insertSelected(); }},
      {"-"},
      fav, col,
      {"No colour", [this, path] { fLib.setColor(path, 0); marked(); }},
      {"Show only its folder", [this, s] {
         std::string n = s.path;
         size_t e = n.find_last_of("/\\");
         n = e == std::string::npos ? "" : n.substr(0, e);
         size_t b = n.find_last_of("/\\");
         if (b != std::string::npos) n = n.substr(b + 1);
         fSearch->setValue(n);
         setQuery(n);
       }},
      {"-"},
      {"To Sampler", [this] { samplerSelected(); }},
  };
  openMenu(*window(), items, at);
}

void SampleBrowser::reveal(const SampleRow* r) {
  const SkRect f = r->frame();
  const float top = fScroll->offset(), h = fScroll->bounds().height();
  if (r == fRows.front()) fScroll->scrollTo(0);
  else if (f.top() < top) fScroll->scrollTo(f.top() - 2);
  else if (f.bottom() > top + h) fScroll->scrollTo(f.bottom() + 2 - h);
}

bool SampleBrowser::key(const KeyEvent& e) {
  if (!e.down) return false;
  if (fView == dev::BrowseView::List && treeMode()) return fTree->keyDown(e);
  if (fRows.empty() && fView != dev::BrowseView::Columns) return false;
  const int dx = e.key == Key::Left ? -1 : e.key == Key::Right ? 1 : 0, dy = e.key == Key::Up ? -1 : e.key == Key::Down ? 1 : 0;
  if (fView == dev::BrowseView::Columns && (dx || dy)) {
    if (fColumns->step(dx, dy)) if (const auto* n = fColumns->current(); n && n->item) previewSelected();
    return true;
  }
  if (fView == dev::BrowseView::Pictures && (dx || dy)) {
    if (const int i = fCards->next(dx, dy); i >= 0) {
      select(std::string(fCards->at(i)->path));
      const SkRect r = fCards->row(i);
      const float top = fCardScroll->offset(), h = fCardScroll->bounds().height();
      if (r.top() < top) fCardScroll->scrollTo(std::max(0.f, r.top() - dev::BrowseList::kHead));
      else if (r.bottom() > top + h) fCardScroll->scrollTo(r.bottom() + 6 - h);
      previewSelected();
    }
    return true;
  }
  if (e.key == Key::Down || e.key == Key::Up) {
    int i = 0;
    for (size_t k = 0; k < fRows.size(); ++k) if (fRows[k]->sample().path == fSel) i = (int)k + (e.key == Key::Down ? 1 : -1);
    i = std::max(0, std::min((int)fRows.size() - 1, i));
    select(fRows[i]->sample().path);
    reveal(fRows[i]);
    previewSelected();  // the page's arrow-key audition
    return true;
  }
  if (e.key == Key::Enter) { insertSelected(); return true; }
  return false;
}

View* openSampleBrowser(Window& w, Library& lib, SampleHost& host, SampleBrowser** out, SoundSearch* sound) {
  auto box = std::make_unique<PanelBox>(900);
  PanelBox* b = box.get();
  b->height(560);
  addFloatPill(b, "Sample browser");
  auto* sb = b->add<SampleBrowser>(lib, host, false, sound);
  sb->grow(1);
  if (out) *out = sb;
  return w.openLayer(std::move(box), {60, 50}, false, false);
}

// ------------------------------------------------------------------------------------------------- Where it clipped
// A small picture of the song: the tracks' clips, the master's wave under them, and a red dot on the wave for every place
// that clipped, with a line up to the clip it came from. It is drawn when the log, the wave or the place under the pointer
// changes, never per frame.
class ClipMapView : public View {
 public:
  ClipMapView(ClipLog& log, ClipLogHost& host) : fLog(log), fHost(host) { cursor = Cursor::Point; reload(); }
  static constexpr float kName = 96, kTop = 18, kRows = 200, kWave = 60, kFull = 11;
  void reload() {
    fTracks = fHost.tracks();
    fWave = fHost.wave();
    if (fHot >= (int)fLog.places().size()) fHot = -1;
    // a row for each track with clips or a place that clipped
    fRows.clear();
    for (auto& t : fTracks) if (!t.clips.empty() || fLog.hits(t.id)) fRows.push_back(&t);
    fRowH = fRows.empty() ? 0 : std::clamp(std::floor(kRows / (float)fRows.size()), 3.f, 20.f);
    height(waveY() + kWave + 4);
    double end = std::max(16.0, fHost.songBeats());
    for (auto& p : fLog.places()) end = std::max(end, fLog.bars.barStart(p.bar));
    fSpan = std::max(end, fLog.bars.barStart(fLog.bars.pos(end - 1e-6).bar + 1));  // whole bars
    invalidate();
  }
  void look() {  // the song played on or was edited: drawn again only when its wave changed
    const auto w = fHost.wave();
    if (w.size() == fWave.size() && std::equal(w.begin(), w.end(), fWave.begin(), [](auto& a, auto& b) { return a.peak == b.peak && a.heard == b.heard; })) return;
    reload();
  }
  float waveY() const { return kTop + fRowH * (float)fRows.size() + 8; }
  float xOf(double beat) const { return kName + (float)(beat / fSpan) * (bounds().width() - kName - 6); }
  int rowOf(const std::string& id) const {
    for (size_t i = 0; i < fRows.size(); ++i) if (fRows[i]->id == id) return (int)i;
    return -1;
  }
  SkPoint dotAt(const ClipPlace& p) const { return {xOf(p.beat), waveY() + 8}; }  // on the wave's top edge (tests click it)
  const std::vector<ClipTrackInfo>& tracks() const { return fTracks; }
  std::string nameOf(const std::string& id) const {
    for (auto& t : fTracks) if (t.id == id) return t.name;
    return id == "@master" ? "Master" : "Removed track";
  }
  uint32_t colorOf(const std::string& id) const {
    for (auto& t : fTracks) if (t.id == id) return t.color;
    return 0xffcfd3db;
  }

  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds();
    const auto& P = fLog.places();
    const song::SigMap& G = fLog.bars;
    const float wy = waveY(), right = b.width() - 6;
    SkPaint p;
    auto box = [&](const SkRect& r, SkColor col) { p.setColor(col); c->drawRect(r, p); };
    p.setAntiAlias(true);
    p.setColor(x.th.display);
    c->drawRRect(SkRRect::MakeRectXY(b, ui::ctlCorner(6), ui::ctlCorner(6)), p);
    // bar lines with their numbers, as many as fit
    const float barW = xOf(G.barStart(1)) - xOf(0);
    int step = 1;
    while (barW * (float)step < 34) step *= 2;
    for (int k = 0; G.barStart(k) < fSpan - 1e-6; k += step) {
      const float X = std::round(xOf(G.barStart(k)));
      box(SkRect::MakeXYWH(X, kTop, 1, wy - kTop), withAlpha(x.th.ink, 0.07f));
      drawText(c, x, std::to_string(k + 1), X + 2, 9, 40, 9, x.th.mut);
    }
    // the tracks; when the rows are too low for their names, those that clipped still get one
    float nameY = 0;
    for (size_t i = 0; i < fRows.size(); ++i) {
      const auto& t = *fRows[i];
      const float y = kTop + fRowH * (float)i, h = std::max(1.f, fRowH - 1);
      const bool over = fLog.hits(t.id) > 0;
      box(SkRect::MakeLTRB(kName, y, right, y + h), withAlpha(x.th.ink, i % 2 ? 0.02f : 0.04f));
      if (fRowH >= kFull || over) {
        const float cy = std::max(y + fRowH / 2, nameY);
        if (fRowH >= kFull || cy < y + fRowH / 2 + 24) { drawText(c, x, t.name, 8, cy, kName - 14, 10, over ? x.th.ink : x.th.lab); nameY = cy + 12; }
      }
      for (auto& [s, l] : t.clips) {
        const SkRect r = SkRect::MakeLTRB(xOf(s), y, std::max(xOf(s) + 1.5f, xOf(s + l) - 0.5f), y + h);
        box(r, withAlpha(t.color, 0.6f));
        if (over && std::any_of(P.begin(), P.end(), [&, s = s, l = l](const ClipPlace& q) { return q.track == t.id && q.beat >= s && q.beat < s + l; })) {
          p.setStyle(SkPaint::kStroke_Style);  // the clip that clipped
          p.setColor(x.th.rec);
          c->drawRect(r.makeInset(0.5f, 0.5f), p);
          p.setStyle(SkPaint::kFill_Style);
        }
      }
    }
    // the master's wave: bright where it was heard, faint where it is worked out from the clips, red where it clipped
    drawText(c, x, "Master", 8, wy + kWave / 2, kName - 14, 10, x.th.ink, true);
    box(SkRect::MakeLTRB(kName, wy, right, wy + kWave), withAlpha(SK_ColorBLACK, 0.3f));
    const float mid = wy + kWave / 2 + 5, amp = kWave / 2 - 9;
    const int cols = std::max(1, (int)(right - kName));
    std::vector<uint8_t> red((size_t)cols, 0);
    for (auto& q : P) for (int k = -1; k <= 1; ++k) if (const int at = (int)(xOf(q.beat) - kName) + k; at >= 0 && at < cols) red[(size_t)at] = 1;
    p.setAntiAlias(false);
    for (int k = 0; k < cols; ++k) {
      const double q0 = k * fSpan / cols * 4, q1 = (k + 1) * fSpan / cols * 4;
      float heard = 0, est = 0;
      for (size_t q = (size_t)q0; q < fWave.size() && (double)q < std::max(q1, std::floor(q0) + 1); ++q) (fWave[q].heard ? heard : est) = std::max(fWave[q].heard ? heard : est, fWave[q].peak);
      const float v = std::max(heard, est);
      if (v <= 0.001f) continue;
      const float h = std::max(0.5f, std::clamp((20 * std::log10(v) + 48) / 54, 0.f, 1.f) * amp);
      box(SkRect::MakeXYWH(kName + (float)k, mid - h, 1, 2 * h), red[(size_t)k] ? x.th.rec : heard > 0 ? withAlpha(x.th.accent, 0.9f) : withAlpha(x.th.ink, 0.2f));
    }
    p.setAntiAlias(true);
    // the dots, the picked one and the one under the pointer last
    const ClipPlace* sel = fLog.chosen();
    for (int pass = 0; pass < 2; ++pass)
      for (size_t i = 0; i < P.size(); ++i) {
        const ClipPlace& q = P[i];
        const bool on = (int)i == fHot || &q == sel;
        if (on != (pass == 1)) continue;
        const SkPoint d = dotAt(q);
        const int r = rowOf(q.track);
        const float top = r < 0 ? wy : kTop + fRowH * (float)r, R = std::min(5.5f, 2.8f + 0.7f * std::log2(1.f + (float)q.hits)) + (on ? 1.5f : 0);
        box(SkRect::MakeLTRB(d.x() - 0.5f, top, d.x() + 0.5f, d.y()), withAlpha(x.th.rec, on ? 0.9f : 0.3f));
        if (r >= 0) box(SkRect::MakeXYWH(d.x() - 1, top, 2, std::max(2.f, fRowH - 1)), x.th.rec);
        p.setColor(x.th.rec);
        c->drawCircle(d, R, p);
        if (on) { p.setStyle(SkPaint::kStroke_Style); p.setColor(x.th.ink); c->drawCircle(d, R, p); p.setStyle(SkPaint::kFill_Style); }
      }
    if (P.empty()) drawText(c, x, "Nothing clipped yet. Places that go over 0 dB show here while the song plays.", kName + 8, wy + kWave - 8, right - kName - 12, 10, x.th.mut);
    if (fHot >= 0 && fHot < (int)P.size()) {  // what the place under the pointer is
      const ClipPlace& q = P[(size_t)fHot];
      const SkRect r = SkRect::MakeXYWH(std::clamp(dotAt(q).x() - 95, 4.f, std::max(4.f, b.width() - 194)), wy - 42, 190, 38);
      p.setColor(x.th.panel2);
      c->drawRRect(SkRRect::MakeRectXY(r, ui::ctlCorner(5), ui::ctlCorner(5)), p);
      p.setStyle(SkPaint::kStroke_Style);
      p.setColor(withAlpha(x.th.rec, 0.6f));
      c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), ui::ctlCorner(5), ui::ctlCorner(5)), p);
      p.setStyle(SkPaint::kFill_Style);
      char s[64];
      std::snprintf(s, sizeof s, "%+.1f dB, %d time%s", 20 * std::log10(std::max(1e-6f, q.peak)), q.hits, q.hits == 1 ? "" : "s");
      drawText(c, x, nameOf(q.track), r.left() + 8, r.top() + 11, 84, 11, x.th.ink, true);
      drawText(c, x, s, r.left() + 96, r.top() + 11, 90, 10, x.th.lab);
      drawText(c, x, "Bar " + G.barBeat(q.beat) + " · " + fHost.clock(q.beat) + " · click to go there", r.left() + 8, r.top() + 27, 176, 10, x.th.mut);
    }
  }
  bool pointer(const PointerEvent& e, SkPoint at) override {
    if (e.kind == PointerEvent::Move) {
      if (const int i = pick(at); i != fHot) { fHot = i; invalidate(); }
      return false;
    }
    if (e.kind != PointerEvent::Down || e.button != 0) return false;
    if (const int i = pick(at); i >= 0) {
      const ClipPlace p = fLog.places()[(size_t)i];
      fLog.choose(p.track, p.bar);
      if (onPick) onPick();
      fHost.go(p);
      return true;
    }
    if (at.x() < kName) return false;
    fHost.locate(fLog.bars.barAt((at.x() - kName) / std::max(1.f, bounds().width() - kName - 6) * fSpan));  // elsewhere: that bar
    return true;
  }
  void hoverChanged() override { if (!hovered() && fHot >= 0) { fHot = -1; invalidate(); } }
  std::string describe() const override { return "clip map"; }
  std::function<void()> onPick;

 private:
  int pick(SkPoint at) const {  // the nearest place in this row, or in any row when on the wave or the bar numbers
    int best = -1;
    float bd = 8;
    const bool any = at.y() >= waveY() - 2 || at.y() < kTop;
    const int row = any || fRowH <= 0 ? -1 : (int)((at.y() - kTop) / fRowH);
    for (size_t i = 0; i < fLog.places().size(); ++i) {
      const ClipPlace& p = fLog.places()[i];
      if (!any && rowOf(p.track) != row) continue;
      if (const float d = std::fabs(at.x() - xOf(p.beat)); d < bd) { bd = d; best = (int)i; }
    }
    return best;
  }
  ClipLog& fLog;
  ClipLogHost& fHost;
  std::vector<ClipTrackInfo> fTracks;
  std::vector<const ClipTrackInfo*> fRows;
  std::vector<ClipWaveCell> fWave;
  double fSpan = 16;
  float fRowH = 0;
  int fHot = -1;  // the place under the pointer (index in the log)
};

namespace {
class ClipListRow : public View {
 public:
  ClipListRow(ClipPlace p, std::string name, uint32_t col, ClipLog& log, ClipLogHost& h, std::function<void()> picked)
      : fP(std::move(p)), fName(std::move(name)), fClock(h.clock(fP.beat)), fCol(col), fLog(log), fH(h), fPicked(std::move(picked)) {
    cursor = Cursor::Point;
    height(22);
    tip = "Go there: the arrangement shows the bar, the Mixer opens on this channel";
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    const ClipPlace* sel = fLog.chosen();
    const bool on = sel && sel->track == fP.track && sel->bar == fP.bar;
    if (on || hovered()) { p.setColor(on ? withAlpha(x.th.rec, 0.18f) : withAlpha(x.th.ink, 0.06f)); c->drawRRect(SkRRect::MakeRectXY(b, ui::ctlCorner(4), ui::ctlCorner(4)), p); }
    p.setColor(x.th.rec);
    c->drawCircle(10, b.centerY(), 3.5f, p);
    drawText(c, x, "Bar " + std::to_string(fP.bar), 22, b.centerY(), 66, x.th.fs2, x.th.ink, true);
    drawText(c, x, fClock, 90, b.centerY(), 60, x.th.fs2, x.th.lab);
    p.setColor(fCol);
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(156, b.centerY() - 4, 8, 8), ui::markCorner(2), ui::markCorner(2)), p);
    drawText(c, x, fName, 170, b.centerY(), b.width() - 350, x.th.fs2, x.th.ink);
    char s[64];
    std::snprintf(s, sizeof s, "peak %+.1f dB", 20 * std::log10(std::max(1e-6f, fP.peak)));
    drawText(c, x, s, b.width() - 170, b.centerY(), 100, x.th.fs1, x.th.lab);
    drawText(c, x, std::to_string(fP.hits) + (fP.hits == 1 ? " time" : " times"), b.width() - 66, b.centerY(), 62, x.th.fs1, x.th.mut);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind != PointerEvent::Down || e.button != 0) return false;
    fLog.choose(fP.track, fP.bar);
    fPicked();
    fH.go(fP);
    return true;
  }
  std::string describe() const override { return "clip " + fName + " bar " + std::to_string(fP.bar); }

 private:
  ClipPlace fP;
  std::string fName, fClock;
  uint32_t fCol;
  ClipLog& fLog;
  ClipLogHost& fH;
  std::function<void()> fPicked;
};

class ClipLogPane : public View {
 public:
  ClipLogPane(View* into, ClipLog& log, ClipLogHost& host, std::function<void()> close) : fLog(log), fHost(host) {
    gap(8).alignItems(3);
    View* top = add<View>();
    top->row().alignItems(1).gap(6);
    if (!close) top->add<Label>("Where it clipped", 3, Label::Ink, 600)->grow(1);
    fSum = top->add<Label>("", 1, Label::Mut);
    fWhy = top->add<Button>("Why?", [this] {
      const ClipPlace* p = fLog.chosen();
      if (p) fHost.why(*p);
      else if (auto L = fLog.newestFirst(); !L.empty()) fHost.why(L[0]);
    });
    fWhy->tip = "What adds up at the place you clicked, or else at the newest one";
    fClear = top->add<Button>("Clear", [this] { fLog.clear(); rebuild(); });
    fClear->tip = "Forget every place that clipped";
    fTop = top;
    fMap = add<ClipMapView>(log, host);
    fMap->onPick = [this] { picked(); };
    fScroll = add<ScrollView>();
    rebuild();
  }
  View* top() const { return fTop; }
  void forget() { fLog.clear(); rebuild(); }
  void rebuild() {
    fSeen = fLog.version();
    fMap->reload();
    View* c = fScroll->content();
    c->clearChildren();
    c->gap(1);
    for (auto& pl : fLog.newestFirst()) c->add<ClipListRow>(pl, fMap->nameOf(pl.track), fMap->colorOf(pl.track), fLog, fHost, [this] { picked(); });
    const int n = (int)fLog.places().size(), hits = fLog.total();
    fScroll->setHidden(!n);
    fScroll->height(std::min(150.f, 23.f * (float)n));
    fWhy->setEnabled(n > 0);
    fClear->setEnabled(n > 0);
    fSum->setText(n ? std::to_string(n) + (n == 1 ? " place, " : " places, ") + std::to_string(hits) + (hits == 1 ? " time" : " times") : "");
    relayout();
    invalidate();
  }
  // the log grows while playing: the window looks again twice a second, and draws only what changed
  void paint(SkCanvas*, const Ctx& x) override {
    if (!fWake) { fWake = true; wakeAt(x.now + 0.5); }
  }
  void picked() {
    invalidate();
    fPicked = true;
    wakeAt(now() + 0.1);  // once the Mixer that go() opens is laid out
  }
  void stepAside() {  // the window goes to the other side when it lies over the channel it just opened
    const ClipPlace* p = fLog.chosen();
    View* top = this;
    while (top->parent()) top = top->parent();
    if (!p || !window()->hasLayer(top)) return;
    const SkRect s = fHost.shown(*p), w = top->winRect();
    if (s.isEmpty() || !SkRect::Intersects(s, w)) return;
    window()->placeLayer(top, {s.centerX() < window()->size().width() / 2 ? window()->size().width() - w.width() - 12 : 12, w.top()});
  }
  void wake(double t) override {
    if (fLog.version() != fSeen) rebuild();
    else fMap->look();
    if (std::exchange(fPicked, false)) stepAside();
    wakeAt(t + 0.5);
  }

 private:
  ClipLog& fLog;
  ClipLogHost& fHost;
  ClipMapView* fMap;
  ScrollView* fScroll;
  Label* fSum;
  View* fTop = nullptr;
  Button *fWhy, *fClear;
  uint64_t fSeen = 0;
  bool fWake = false, fPicked = false;
};
}  // namespace

View* buildClipLog(View* into, ClipLog& log, ClipLogHost& host, std::function<void()> close) {
  const bool tab = (bool)close;
  auto* p = into->add<ClipLogPane>(into, log, host, close);
  if (tab) addWinTab(into, p->top(), "Where it clipped", close, [p] {  // after the pane: the pill lies over it
    return std::vector<ui::MenuItem>{{"Forget every clip", [p] { p->forget(); }}};
  });
  return p;
}

View* openClipLog(Window& w, ClipLog& log, ClipLogHost& host) {
  auto box = std::make_unique<PanelBox>(640);
  PanelBox* b = box.get();
  Window* win = &w;
  b->winId = "Where it clipped";
  buildClipLog(b, log, host, [win, b] { win->closeLayer(b); });
  box->onTop = true;  // its rows open the Mixer and it steps aside from the channel: it is not to go behind it
  return w.openLayer(std::move(box), {80, 70}, false, false);
}

}  // namespace fn::smp
