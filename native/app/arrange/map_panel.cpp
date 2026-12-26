// Fortuan Native: the Map (map_panel.h): its five pictures, their rows of switches and menus, their order and widths.
#include "arrange/map_panel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <sstream>

#include "arrange/arrange.h"
#include "arrange/bar_parts.h"
#include "arrange/loudness.h"
#include "arrange/draw_util.h"
#include "core/ui/label_text.h"
#include "core/ui/materials.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::ui {
extern const Icon kSpectrumIcon{20, {{"M2 15c3 0 3-10 6-10s3 7 6 7 2-3 4-3", 1.7f}}};
namespace {
// one switch of a row: a small tick box and a word
class MapToggle : public View {
 public:
  MapToggle(std::string label, bool* v, std::function<void()> changed, std::string t) : fLabel(std::move(label)), fV(v), fChanged(std::move(changed)) {
    tip = std::move(t);
    cursor = Cursor::Point;
    hitPad = 4;
    height(14);
    width(16 + 5.2f * (float)fLabel.size() + 6);
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect b = bounds();
    const float s = MapChips::of(this);
    if (x.th.flat) {  // the app's own tick box, small, on the control grey
      const float q = ctlCorner(3);
      c->drawRRect(SkRRect::MakeRectXY(b, q, q), fillP(withAlpha(x.th.strip, s)));
      const SkRect box = SkRect::MakeXYWH(3, 3, 8, 8);
      if (s >= 1) drawTick(c, x.th, box, *fV ? 1 : 0, hovered());
      else if (*fV) c->drawRect(box, fillP(withAlpha(x.th.lab, s)));  // faint: a full or an empty box, no accent
      else c->drawRect(box.makeInset(0.5f, 0.5f), lineP(withAlpha(x.th.lab, s)));
      labelAt(c, x, fLabel, 14, 10.4f, 9, withAlpha(*fV ? x.th.ink : x.th.lab, s), b.right() - 16);
      return;
    }
    c->drawRRect(SkRRect::MakeRectXY(b, 3, 3), fillP(withAlpha(pageC(0xff0c0e10), (hovered() ? 0.63f : 0.45f) * s)));
    SkRect box = SkRect::MakeXYWH(3, 3, 8, 8);
    c->drawRRect(SkRRect::MakeRectXY(box, 2, 2), fillP(pageC(SkColorSetARGB((int)((*fV ? 90 : 40) * s), 255, 255, 255))));
    if (*fV) {
      SkPath p;
      p.moveTo(4.6f, 7.2f);
      p.lineTo(6.4f, 9);
      p.lineTo(9.6f, 4.8f);
      SkPaint k = lineP(pageC(SkColorSetARGB((int)(220 * s), 12, 14, 16)), 1.3f);
      k.setAntiAlias(true);
      c->drawPath(p, k);
    }
    labelAt(c, x, fLabel, 14, 10.4f, 9, pageC(SkColorSetARGB((int)((*fV ? 140 : 90) * s), 255, 255, 255)), b.right() - 16);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) return true;
    if (e.kind == PointerEvent::Up && bounds().makeOutset(hitPad, hitPad).contains(p.x(), p.y())) { *fV = !*fV; invalidate(); if (fChanged) fChanged(); }
    return true;
  }
  std::string describe() const override { return fLabel + " in the Map"; }

 private:
  std::string fLabel;
  bool* fV;
  std::function<void()> fChanged;
};

// a drop-down chip of the Map ("Double heat")
class MapChoice : public View {
 public:
  MapChoice(std::function<std::string()> text, std::function<std::vector<MenuItem>()> items, std::string t) : fText(std::move(text)), fItems(std::move(items)) {
    tip = std::move(t);
    height(14);
    fit();
  }
  void fit() { const float n = (float)fText().size(); width((n < 8 ? 5.2f : 4.8f) * n + 18); invalidate(); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const float s = MapChips::of(this);
    c->drawRRect(SkRRect::MakeRectXY(bounds(), ctlCorner(3), ctlCorner(3)),
                 fillP(x.th.flat ? withAlpha(hovered() ? mix(x.th.strip, SK_ColorWHITE, 0.94f) : x.th.strip, s) : SkColorSetARGB((int)((hovered() ? 160 : 115) * s), 0, 0, 0)));
    const SkColor col = x.th.flat ? withAlpha(hovered() ? x.th.ink : x.th.lab, s) : SkColorSetARGB((int)((hovered() ? 220 : 140) * s), 255, 255, 255);
    labelAt(c, x, fText(), 5, 10.4f, 9, col, bounds().width() - 16);
    SkPath p;
    const float ax = bounds().width() - 9;
    p.moveTo(ax, 5.5f);
    p.lineTo(ax + 5, 5.5f);
    p.lineTo(ax + 2.5f, 9);
    p.close();
    c->drawPath(p, fillP(col));
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down) { SkRect r = winRect(); openMenu(*window(), fItems(), {r.left(), r.bottom() + 4}); static_cast<MapChips*>(parent())->heldBy(window()->topLayer()); }
    return true;
  }
  std::string describe() const override { return fText(); }

 private:
  std::function<std::string()> fText;
  std::function<std::vector<MenuItem>()> fItems;
};


// the dots at the start of a row: hold them to move the picture
class MapGrip : public View {
 public:
  explicit MapGrip(MapPane* p) : fPane(p) {
    width(12);
    height(14);
    hitPad = 2;
    cursor = Cursor::Grab;
    tip = "Drag: move this picture to another place in the Map";
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkPaint p = fillP(withAlpha(hovered() || fPane->lifted() ? x.th.ink : x.th.lab, MapChips::of(this)));
    for (int i = 0; i < 3; ++i) for (float dx : {3.f, 7.f}) c->drawRect(SkRect::MakeXYWH(dx, 2.f + 4 * (float)i, 2, 2), p);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.button == 1) return false;
    fPane->hold(e, {winRect().left() + p.x() * winScale(), winRect().top() + p.y() * winScale()});
    return true;
  }
  std::string describe() const override { return std::string("move ") + fPane->name(); }

 private:
  MapPane* fPane;
};

// the line between two pictures: drag it to size them, a double-click brings the normal sizes back
class MapSplit : public View {
 public:
  // song: the song's picture when the line lies over its end. The view box's right side can be under the line there; the
  // picture says which of the two the pointer means (ArrOverview::splitTakes)
  MapSplit(ArrMapPanel* m, MapPane* p, ArrOverview* song) : fM(m), fPane(p), fSong(song) {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(node(), YGEdgeRight, 0);
    YGNodeStyleSetPosition(node(), YGEdgeBottom, 0);
    turn(false);
    outset = 0;
    coversMeters = false;
  }
  static constexpr float kW = ArrOverview::kLineZone;
  void turn(bool column) {  // right of its picture, or under it
    fCol = column;
    YGNodeStyleSetPosition(node(), YGEdgeTop, column ? YGUndefined : 0);
    YGNodeStyleSetPosition(node(), YGEdgeLeft, column ? 0 : YGUndefined);
    // beside the song the inner points are the picture's, unless Alt is held
    if (column) { YGNodeStyleSetWidthAuto(node()); height(kW); } else { YGNodeStyleSetHeightAuto(node()); width(kW + (fSong ? ArrOverview::kAltReach : 0)); }
    cursor = column ? Cursor::SizeV : Cursor::SizeH;
  }
  bool hitSelf(SkPoint p) const override { return !meets() || fDrag || !window() || fSong->splitTakes(inSong(p), window()->mods()); }
  void covers(std::vector<SkRRect>&) const override {}  // see-through: the song's playhead goes on under it
  void hoverChanged() override {
    if (fSong && !hovered() && window() && window()->hovered() != fSong) fSong->holdNone();
    invalidate();
  }
  void keysChanged(SkPoint, uint32_t) override { if (meets() && !fDrag) window()->hoverAgain(); }  // Alt: the other one
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds();
    if (hovered() || fDrag) c->drawRect(fCol ? SkRect::MakeXYWH(0, b.height() - 2, b.width(), 2) : SkRect::MakeXYWH(b.width() - 2, 0, 2, b.height()), fillP(x.th.accent));
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    const float at = fCol ? winRect().top() + p.y() * winScale() : winRect().left() + p.x() * winScale();
    if (e.kind == PointerEvent::Down) {
      if (e.button != 0) return false;
      if (e.clicks >= 2) { fM->normalSizes(); return true; }
      fDrag = true;
      fAt0 = at;
      fM->splitFrom(fPane);
    } else if (e.kind == PointerEvent::Move) {
      if (!fDrag) { if (meets()) fSong->holdAt(inSong(p)); return true; }
      fM->splitBy((at - fAt0) / winScale());
    } else if (e.kind == PointerEvent::Up && fDrag) {
      fDrag = false;
      fM->splitDone();
    }
    invalidate();
    return true;
  }
  std::string hintAt(SkPoint p) const override {
    bool shared = false;
    if (meets() && window()) fSong->splitTakes(inSong(p), window()->mods(), &shared);
    return std::string("Drag: size the two pictures") + (!shared ? "" : window()->mods() & kAlt ? " \u00b7 Alt: this line" : " \u00b7 Alt: the view box's side") + " \u00b7 Double-click: normal sizes";
  }
  std::string describe() const override { return std::string("line after ") + fPane->name(); }

 private:
  SkPoint inSong(SkPoint p) const { return {p.x() + frame().left() - fSong->frame().left(), p.y() + frame().top() - fSong->frame().top()}; }
  ArrMapPanel* fM;
  MapPane* fPane;
  bool meets() const { return fSong && !fCol; }  // the view box's right side can lie under this line; under the song it cannot
  ArrOverview* fSong;
  bool fDrag = false, fCol = false;
  float fAt0 = 0;
};

MenuItem mapSwitch(const char* label, bool on, std::function<void()> flip, const char* sub = "") {
  MenuItem m;
  m.label = label;
  m.sub = sub;
  m.check = true;
  m.checked = on;
  m.run = std::move(flip);
  return m;
}
}  // namespace

// ============================================================================================ a row of switches, the corner

MapCorner::MapCorner(const Icon* icon, std::function<void()> click) : WebButton("", icon, std::move(click)) {
  style = Plain;
  ground = Ghost;
  menuMark = false;
  coversMeters = true;
  hitPad = kIn + 2;
  width(kW);
  height(kTall);
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(node(), YGEdgeLeft, kIn);
  YGNodeStyleSetPosition(node(), YGEdgeBottom, kIn);
  tip = "Spectrum: a see-through spectrum of the master (and the selected track) that floats over everything. Right-click: what the Map can show";
}

void MapCorner::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const SkRect b = bounds();
  const bool on = onFn && onFn(), hot = hovered();
  if (on || hot) {
    const float q = ctlCorner(4);
    c->drawRRect(SkRRect::MakeRectXY(b, q, q), fillP(on ? (hot ? mix(th.accentFill, SK_ColorWHITE, 0.92f) : th.accentFill) : th.flat ? th.strip : pageC(0xff30313a)));
  }
  drawIcon(c, *icon(), SkRect::MakeXYWH(b.centerX() - 8, b.centerY() - 8, 16, 16), on ? th.onAccent : hot ? th.ink : fClear ? th.lab : withAlpha(th.lab, 0.5f));
}

void MapChips::show(bool on) {
  if (on == fOn) return;
  fOn = on;
  fAt = -1;
  animate();
}

bool MapChips::tick(double now) {
  const float d = fAt < 0 ? 0 : (float)(now - fAt);
  fAt = now;
  fClear = std::clamp(fClear + (fOn ? d / 0.12f : -d / 0.25f), fRest, 1.f);
  invalidate();
  return fClear != (fOn ? 1.f : fRest);
}

float MapChips::right() const {
  float r = 0;
  for (const auto& k : children()) if (!k->hidden() && k->frame().top() < 6) r = std::max(r, k->frame().right());
  return frame().left() + r;
}

// ============================================================================================ one picture

MapPane::MapPane(ArrMapPanel* m, char i) : id(i), fM(m) {
  screen = clips = true;
  outset = 0;
  chips = add<MapChips>();
  chips->row().gap(3);
  YGNodeStyleSetPositionType(chips->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(chips->node(), YGEdgeLeft, 3);
  YGNodeStyleSetPosition(chips->node(), YGEdgeTop, 2);
  YGNodeStyleSetMaxWidthPercent(chips->node(), 97);
  chips->add<MapGrip>(this);
}

const char* MapPane::name() const { return id == 'O' ? "Song" : id == 'W' ? "Wave" : id == 'F' ? "Spectrum" : id == 'S' ? "Stereo" : "Levels"; }

void MapPane::paint(SkCanvas* c, const Ctx& x) { c->drawRect(bounds(), fillP(mapGround(x.th))); }

void MapPane::paintOver(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  if (onOver) onOver(c, x, b);
  if (split && !split->hidden() && !split->hovered()) c->drawRect(fM->column() ? SkRect::MakeLTRB(0, b.bottom() - 1, b.width(), b.bottom()) : SkRect::MakeLTRB(b.right() - 1, 0, b.right(), b.height()), fillP(mapLine(x.th)));
  if (fLift) {
    const SkPaint p = fillP(x.th.accent);
    c->drawRect(SkRect::MakeWH(b.width(), 2), p);
    c->drawRect(SkRect::MakeXYWH(0, b.height() - 2, b.width(), 2), p);
    c->drawRect(SkRect::MakeWH(2, b.height()), p);
    c->drawRect(SkRect::MakeXYWH(b.width() - 2, 0, 2, b.height()), p);
  }
}

void MapPane::hold(const PointerEvent& e, SkPoint win) {
  if (e.kind == PointerEvent::Down) { fDown = true; fAt0 = win; return; }
  if (e.kind == PointerEvent::Move && fDown) {
    if (!fLift && std::fabs(fM->column() ? win.y() - fAt0.y() : win.x() - fAt0.x()) > 5) lift(true);
    if (fLift) fM->moveTo(this, win);
    return;
  }
  if (e.kind != PointerEvent::Up) return;
  fDown = false;
  if (!fLift) return;
  lift(false);
  fM->keep();
}

bool MapPane::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down) {
    const SkRect r = winRect();
    if (e.button == 1) { if (onMenu) onMenu({r.left() + p.x(), r.top() + p.y()}); return true; }
    if (e.button != 0) return false;
    if (e.clicks == 2 && onOpen) { onOpen(); return true; }
  } else if (!fDown) {
    return false;
  }
  hold(e, {winRect().left() + p.x() * winScale(), winRect().top() + p.y() * winScale()});
  return true;
}

std::string MapPane::hintAt(SkPoint) const {
  return std::string(name()) + " \u00b7 Drag: move this picture" + (onOpen ? " \u00b7 Double-click: open it large" : "") + " \u00b7 Right-click: its settings";
}

// ============================================================================================ the Map

ArrMapPanel::ArrMapPanel(ArrangeScreen* s) : fS(s) {
  screen = true;
  row();
  fit(1);
  height(panelHeight);
  YGNodeStyleSetPadding(node(), YGEdgeTop, kEdge);  // its edge: drag it to size the Map
  clips = true;
  outset = 0;
  for (const char* k = kOrder; *k; ++k) {
    fPanes.push_back(add<MapPane>(this, *k));
    fChips.push_back(fPanes.back()->chips);
  }
  auto inv = [this] { sync(true); };
  auto fill = [this](View* v) {  // the picture lies under its row of switches
    YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(v->node(), YGEdgeLeft, 0);
    YGNodeStyleSetPosition(v->node(), YGEdgeRight, 1);
    YGNodeStyleSetPosition(v->node(), YGEdgeTop, 0);
    YGNodeStyleSetPosition(v->node(), YGEdgeBottom, 0);
    fPics.push_back(v);
  };
  auto choice = [this](MapChips* to, std::function<std::string()> word, std::function<std::vector<MenuItem>()> items, const char* t) {
    fPicks.push_back(to->add<MapChoice>(std::move(word), std::move(items), t));
  };

  {  // the song
    MapPane* p = pane('O');
    fSong = p->add<ArrOverview>(fS);
    fill(fSong);
    fSong->map = this;
    // one of the two always stays
    auto both = [this](bool* other) { return [this, other] { if (!fSong->clipsOn && !fSong->soundOn) *other = true; sync(true); }; };
    p->chips->add<MapToggle>("Clips", &fSong->clipsOn, both(&fSong->soundOn), "The clips of every track");
    p->chips->add<MapToggle>("Sound", &fSong->soundOn, both(&fSong->clipsOn), "How loud the song is, under the clips. With the clips off the sound takes their place");
    p->chips->add<MapToggle>("Auto", &fSong->autoOn, inv, "The automation, in its own strip at the foot (it shows once the song has some)");
    p->onMenu = [this](SkPoint at) { songMenu(at); };
  }
  {  // the song's wave: scrolls with the playhead (task MWV)
    MapPane* p = pane('W');
    fWaveV = p->add<MapWave>(fS);
    fill(fWaveV);
    fWaveV->switches = p->chips;
    fWaveV->onMenu = [this](SkPoint at) { waveMenu(at); };
    p->onMenu = fWaveV->onMenu;
    fWaveV->onKeep = [this] { keep(); };
    choice(p->chips, [this] { return std::string(MapWave::styleName(fWaveV->style)); },
           [this] { return pick("", fWaveV->style, MapWave::kStyles, MapWave::styleName, [this](int i) { fWaveV->style = (MapWave::Style)i; sync(true); }).kids; }, "How the wave is drawn");
    p->chips->add<MapToggle>("Bars", &fWaveV->barLines, inv, "The bar lines and their numbers");
    p->chips->add<MapToggle>("Loud", &fWaveV->clipMarks, inv, "A red mark where the sound is too loud and clips");
    p->chips->add<MapToggle>("Follow", &fWaveV->follow, [this] { fWaveV->setFollow(fWaveV->follow); sync(true); },
                             "Follow the playhead: the wave scrolls with it, also when you move it or jump back (off: the view stays put; drag to move it)");
  }
  {  // the spectrum: the curve, or the scrolling picture
    MapPane* p = pane('F');
    fSpecV = p->add<MapSpectrum>();
    fill(fSpecV);
    fSpecH = p->add<HistoryView>(HistoryView::Spectrum, 60, 30);
    fill(fSpecH);
    YGNodeStyleSetWidthAuto(fSpecH->node());
    YGNodeStyleSetHeightAuto(fSpecH->node());
    YGNodeStyleSetPosition(fSpecH->node(), YGEdgeTop, 19);
    fSpecH->setHidden(true);
    p->grabs = true;
    p->onMenu = [this](SkPoint at) { specMenu(at); };
    p->onOpen = [this] { fS->toggleSpectrum(); };
    choice(p->chips, [this] { return std::string(MapSpectrum::styleName(fSpecV->style)); },
           [this] { return pick("", fSpecV->style, MapSpectrum::kStyles, MapSpectrum::styleName, [this](int i) { fSpecV->style = (MapSpectrum::Style)i; sync(true); }).kids; }, "How the spectrum is drawn");
    p->chips->add<MapToggle>("Grid", &fSpecV->grid, inv, "The frequency lines: 100 Hz, 1 kHz, 10 kHz");
    p->chips->add<MapToggle>("Track", &trackSpec, inv, "The spectrum of the selected track, and of the tracks of selected clips, in its own colour");
    p->chips->add<MapToggle>("Keys", &fSpecV->keys, inv, "A piano at the foot that names the strongest notes");
    p->onOver = [this](SkCanvas* c, const Ctx& x, const SkRect& b) {
      if (!fSpecV->grid || fSpecH->hidden()) return;
      static constexpr const char* hz[3] = {"10k", "1k", "100"};
      const float top = 19, bot = b.height();
      for (int i = 1; i < 4; ++i) {
        const float y = std::round(top + (bot - top) * (float)i / 4);
        c->drawRect(SkRect::MakeXYWH(0, y, b.width() - 1, 1), fillP(withAlpha(x.th.ink, 0.1f)));
        const float tw = textW(x, hz[i - 1], 9, true);
        c->drawRect(SkRect::MakeXYWH(b.width() - 8 - tw, y - 11, tw + 6, 11), fillP(withAlpha(mapGround(x.th), 0.72f)));
        textAt(c, x, hz[i - 1], b.width() - 5 - textW(x, hz[i - 1], 9, true), y - 2, 9, x.th.lab, true);
      }
    };
    fCorner = p->add<MapCorner>(&kSpectrumIcon, [this] { fS->toggleSpectrum(); });
    fCorner->onFn = [this] { return fS->analysers.isOpen(); };
    fCorner->onRightClick = [this] { const SkRect r = fCorner->winRect(); fS->mapMenu({r.left(), r.top() - 4}, this); };
  }
  {
    MapPane* p = pane('S');
    fStereo = p->add<MapStereo>();
    fill(fStereo);
    p->grabs = true;
    p->onMenu = [this](SkPoint at) { stereoMenu(at); };
    p->onOpen = [this] { fS->analysers.show(); };
    choice(p->chips, [this] { return std::string(MapStereo::styleName(fStereo->style)); },
           [this] { return pick("", fStereo->style, MapStereo::kStyles, MapStereo::styleName, [this](int i) { fStereo->style = (MapStereo::Style)i; sync(true); }).kids; }, "How the stereo picture is drawn");
  }
  {
    MapPane* p = pane('L');
    fLevels = p->add<MapLevels>(fS->loud);
    fill(fLevels);
    p->grabs = true;
    p->onMenu = [this](SkPoint at) { levelMenu(at); };
    p->onOpen = [this] { fS->toggleLoudness(); };
    choice(p->chips, [this] { return std::string(MapLevels::styleName(fLevels->style)); },
           [this] { return pick("", fLevels->style, MapLevels::kStyles, MapLevels::styleName, [this](int i) { fLevels->style = (MapLevels::Style)i; sync(true); }).kids; }, "How the levels are drawn");
  }
  for (MapPane* p : fPanes) {  // the switches and the line lie over the picture
    std::vector<View*> o;
    for (auto& k : p->children()) if (k.get() != p->chips) o.push_back(k.get());
    o.push_back(p->chips);
    p->orderChildren(o);
    p->split = p->add<MapSplit>(this, p, p->id == 'O' ? fSong : nullptr);
  }
  fGrow.w.jump(songWidth());
  fGrow.to = songWidth();
  place();
  sync(false);
}

MapPane* ArrMapPanel::pane(char id) const {
  for (MapPane* p : fPanes) if (p->id == id) return p;
  return nullptr;
}

// ---- order and widths

// What the song's length asks for: 3 points a bar on top of a start that has room for the switches, in steps of four bars.
// Past the limit (place(): a share of the Map) the song is drawn finer instead.
float ArrMapPanel::songWidth() const {
  const song::Song* S = fS->song();
  const double beats = S ? std::max(S->allEnd, 16.0) : 16;
  return 150 + 12 * (float)std::ceil(beats / 16);
}

void ArrMapPanel::place() {
  std::vector<View*> kids;
  std::vector<MapPane*> seen;
  for (char k : fOrder) kids.push_back(pane(k));
  orderChildren(kids);
  for (View* v : kids) {
    auto* p = static_cast<MapPane*>(v);
    p->setHidden(fOff[at(p->id)]);
    if (!p->hidden()) seen.push_back(p);
  }
  for (MapPane* p : seen) p->split->setHidden(p == seen.back());
  widths(fGrow.w.to);
}

void ArrMapPanel::widths(float song) {
  fSongW = song;
  const bool flex = !fOff[1] || !fOff[2];  // the wave and the spectrum take what the others leave
  const float* size = sizes();
  if (column()) {  // one under the other: the song keeps its height however long it is, and nothing has a limit but its room
    for (int i = 0; i < 5; ++i) {
      YGNodeRef n = fPanes[(size_t)i]->node();
      const bool fixed = i == 0 || i > 2;
      YGNodeStyleSetFlexBasis(n, fixed ? std::round(stacked(i) * size[i]) : 0);
      YGNodeStyleSetFlexGrow(n, fixed ? (flex ? 0 : 1) : size[i]);
      YGNodeStyleSetFlexShrink(n, 1);
      YGNodeStyleSetMinWidth(n, YGUndefined);
      YGNodeStyleSetMaxWidth(n, YGUndefined);
      YGNodeStyleSetMinHeight(n, least(i));
    }
    relayout();
    return;
  }
  const float small = bounds().width() > 0 ? std::min(1.f, bounds().width() / 560) : 1;  // a very narrow window: everything a little narrower
  const float most = bounds().width() * (size[0] > 1 ? 0.75f : 0.46f);  // its basis too: only then the others shrink as they should
  if (flex && most > 0) song = std::min(song, most / std::max(0.05f, size[0]));
  for (int i = 0; i < 5; ++i) {
    YGNodeRef n = fPanes[(size_t)i]->node();
    const bool fixed = i == 0 || i > 2;
    const float base = i == 0 ? song : i == 3 ? 104.f : i == 4 ? 132.f : 0.f;
    YGNodeStyleSetFlexBasis(n, fixed ? std::round(base * size[i]) : 0);
    YGNodeStyleSetFlexGrow(n, fixed ? (flex ? 0 : i == 0 ? 1000 : fOff[0] ? 1 : 0) : size[i]);
    YGNodeStyleSetFlexShrink(n, 1);
    YGNodeStyleSetMinHeight(n, YGUndefined);
    YGNodeStyleSetMinWidth(n, small * least(i));
    // the limit: the other pictures keep room; made wider by hand it may take more
    if (i == 0) YGNodeStyleSetMaxWidthPercent(n, !flex ? 100 : size[0] > 1 ? 75 : 46);
  }
  relayout();
}

// the height of the song, the stereo picture and the levels in a column: in a low one they leave the other two their part
float ArrMapPanel::stacked(int i) const {
  return (i == 0 ? 96.f : i == 3 ? 110.f : 104.f) * (bounds().height() > 0 ? std::clamp(bounds().height() / 600, 0.5f, 1.f) : 1);
}

float ArrMapPanel::least(int i) const {
  static constexpr float wide[5] = {170, 120, 90, 70, 100}, tall[5] = {64, 52, 60, 64, 60};
  if (!column()) return wide[i];
  return tall[i] * (bounds().height() > 0 ? std::min(1.f, bounds().height() / 320) : 1);  // a low column: everything a little lower
}

void ArrMapPanel::songEdited() {
  const float w = songWidth();
  if (w == fGrow.to) return;
  if (!window() || hidden() || column()) { fGrow.w.jump(w); fGrow.to = w; widths(w); return; }
  fGrow.aim(w, 0.25);
  animate();
}

bool ArrMapPanel::tick(double t) {
  const bool more = fGrow.step(t);
  widths(more ? std::round(fGrow.at(t)) : fGrow.to);
  return more;
}

void ArrMapPanel::normalSizes() {
  static constexpr float n[2][5] = {{1, 1, 0.8f, 1, 1}, {1, 1, 1, 1, 1}};
  std::copy(n[column()], n[column()] + 5, sizes());
  place();
  keep();
}

void ArrMapPanel::setOrder(const std::string& o) {
  if (o.size() != 5 || o == fOrder) return;
  for (const char* k = kOrder; *k; ++k) if (o.find(*k) == std::string::npos) return;
  fOrder = o;
  place();
}

void ArrMapPanel::moveTo(MapPane* p, SkPoint win) {
  std::string seen;
  for (char k : fOrder) if (shows(k)) seen += k;
  const size_t i = seen.find(p->id);
  if (i == std::string::npos) return;
  const float at = column() ? win.y() : win.x();
  auto mid = [&](size_t q) { const SkRect r = pane(seen[q])->winRect(); return column() ? r.centerY() : r.centerX(); };
  char with = 0;
  if (i > 0 && at < mid(i - 1)) with = seen[i - 1];
  else if (i + 1 < seen.size() && at > mid(i + 1)) with = seen[i + 1];
  if (!with || (window() && window()->layoutPending())) return;  // they still stand where they were
  std::string o = fOrder;
  std::swap(o[o.find(p->id)], o[o.find(with)]);
  setOrder(o);
}

bool ArrMapPanel::shows(char id) const { return !fOff[at(id)]; }

void ArrMapPanel::show(char id, bool on) {
  if (!on && std::count(fOff, fOff + 5, false) < 2) return;
  fOff[at(id)] = !on;
  place();
  sync(true);
}

void ArrMapPanel::splitFrom(MapPane* left) {
  fSplitL = left;
  fSplitR = nullptr;
  for (size_t i = fOrder.find(left->id) + 1; i < fOrder.size() && !fSplitR; ++i) if (shows(fOrder[i])) fSplitR = pane(fOrder[i]);
  if (!fSplitR) { fSplitL = nullptr; return; }
  // from here on everything counts from the sizes on screen, so only the two beside the line change
  for (int i = 0; i < 5; ++i) { const SkRect f = fPanes[(size_t)i]->frame(); fFrom[i] = column() ? f.height() : f.width(); }
}

void ArrMapPanel::splitBy(float d) {
  if (!fSplitL) return;
  const int a = at(fSplitL->id), b = at(fSplitR->id);
  const float lo = least(a) - fFrom[a], hi = fFrom[b] - least(b);
  if (lo > hi) return;
  d = std::clamp(d, lo, hi);
  float w[5];
  for (int i = 0; i < 5; ++i) w[i] = std::max(1.f, fFrom[i] + (i == a ? d : i == b ? -d : 0));
  const float base[5] = {column() ? stacked(0) : fGrow.to, 0, 0, column() ? stacked(3) : 104, column() ? stacked(4) : 132};
  for (int i = 0; i < 5; ++i) {
    if (fOff[i]) continue;
    if (i == 1 || i == 2) sizes()[i] = std::max(0.06f, (w[i] - least(i)) / 100);  // their shares of what the smallest sizes leave
    else if (i == a || i == b) sizes()[i] = w[i] / base[i];
  }
  widths(fGrow.to);
}

void ArrMapPanel::splitDone() {
  fSplitL = fSplitR = nullptr;
  keep();
}

void ArrMapPanel::laidOut() {
  const float along = column() ? bounds().height() : bounds().width();
  if (along != fForW) {
    fForW = along;
    widths(fSongW);
  }
  rowsClearOfTab();
}

void ArrMapPanel::clearOfTab(float under) {
  if (under == fUnderTab) return;
  fUnderTab = under;
  rowsClearOfTab();
  relayout();
}

// The Map's tab stands in the middle and hangs a little into the Map: only the row it would cover stands lower. In a column
// it comes in from the side, half way down: a row beside it begins after it.
void ArrMapPanel::rowsClearOfTab() {
  const bool col = column();
  const float w = col ? bounds().height() : bounds().width(), a = w / 2 - MapHandle::kW / 2 - 4, z = w / 2 + MapHandle::kW / 2 + 4, low = fUnderTab > 0 ? std::max(2.f, fUnderTab - kEdge + 2) : 2;
  bool other = false;
  for (MapPane* p : fPanes) {
    if (p->hidden()) continue;
    // a narrow picture keeps the switches that fit; the others are in its right-click menu
    float used = 3;
    bool full = false;
    for (size_t i = 0; i < p->chips->children().size(); ++i) {
      View* k = p->chips->children()[i].get();
      used += YGNodeStyleGetWidth(k->node()).value + 3;
      full = full || (i > 0 && used > YGNodeLayoutGetWidth(p->node()) - 3);
      if (k->hidden() != full) { k->setHidden(full); other = true; }
    }
    // a row that would lie under the tab begins right of it, or stands lower where that leaves too little room
    const float x0 = YGNodeLayoutGetLeft(p->node()), W = YGNodeLayoutGetWidth(p->node()), rowW = YGNodeLayoutGetWidth(p->chips->node());
    const float y0 = YGNodeLayoutGetTop(p->node()), H = col ? YGNodeLayoutGetHeight(p->node()) : panelHeight - kEdge;
    const bool under = fUnderTab > 0 && (col ? fSide == MapSide::Right && y0 + 18 > a && y0 < z : x0 + 3 + rowW > a && x0 < z);
    const bool beside = under && !col && z - x0 + rowW + 6 < W;
    const float left = beside ? std::max(3.f, z - x0) : under && col ? std::max(3.f, fUnderTab - kEdge + 3) : 3, y = under && !col && !beside ? low : 2;
    if (p->id == 'O' && fSong->rowRight != left + rowW) { fSong->rowRight = left + rowW; fSong->invalidate(); }
    const float room = H >= 74 ? y + 16 : 0;  // the wave stands under its row
    auto put = [&other](View* v, YGEdge e, float to) {
      const YGValue was = YGNodeStyleGetPosition(v->node(), e);
      if (was.unit == YGUnitPoint && was.value == to) return;
      YGNodeStyleSetPosition(v->node(), e, to);
      other = true;
    };
    put(p->chips, YGEdgeTop, y);
    put(p->chips, YGEdgeLeft, left);
    if (p->id == 'W') put(fWaveV, YGEdgeTop, room);
    p->chips->setRest(room > 0 ? MapChips::kRest : 0);
  }
  if (other) relayout();
}

// ---- what the pictures show

void ArrMapPanel::look() {
  const bool scroll = fSpecV->style == MapSpectrum::Scroll;
  if (fSpecH->hidden() == scroll) { fSpecH->setHidden(!scroll); fSpecV->setHidden(scroll); }
  fSpecH->setColors(fSpecV->mono ? PicScheme::White : PicScheme::Default, 0xff888888);  // colour: not used by these two schemes
}

// the views take the switches; `keep`: changed by hand, so the settings remember it
void ArrMapPanel::sync(bool byHand) {
  look();
  if (!trackSpec) { fSpecV->sources({}); fWatch.clear(); }
  fWaveV->changed();
  fWaveV->playheadMoved();
  fStereo->changed();
  fLevels->changed();
  fSong->drop();
  for (View* v : fPicks) static_cast<MapChoice*>(v)->fit();
  relayout();
  invalidate();
  if (byHand) keep();
}

bool ArrMapPanel::grey(char id) const {
  return id == 'O' ? fSong->mono : id == 'W' ? fWaveV->mono : id == 'F' ? fSpecV->mono : id == 'S' ? fStereo->mono : fLevels->mono;
}

void ArrMapPanel::setGrey(char id, bool on) {
  (id == 'O' ? fSong->mono : id == 'W' ? fWaveV->mono : id == 'F' ? fSpecV->mono : id == 'S' ? fStereo->mono : fLevels->mono) = on;
  sync(true);
}

void ArrMapPanel::setRefLine(bool on) {
  refLine = on;
  refChanged();
  keep();
}

void ArrMapPanel::refChanged() {
  MapSpectrum::Ref r;
  if (!refLine || !refAsk || !refAsk(r)) r = {};
  fSpecV->setRef(r);
}

MenuItem ArrMapPanel::pick(const char* label, int now, int n, std::function<const char*(int)> name, std::function<void(int)> set) {
  MenuItem m;
  m.label = label;
  for (int i = 0; i < n; ++i) {
    MenuItem k;
    k.label = name(i);
    k.check = true;
    k.checked = i == now;
    k.run = [set, i] { set(i); };
    m.kids.push_back(std::move(k));
  }
  return m;
}

void ArrMapPanel::common(std::vector<MenuItem>& v, char id) {
  v.push_back({"-"});
  fS->mapPlaceItems(v, this);
  v.push_back({"-"});
  v.push_back(mapSwitch("Black and white", grey(id), [this, id] { setGrey(id, !grey(id)); }));
  MenuItem p;
  p.label = "The Map's pictures";
  for (char k : fOrder) {
    MenuItem m = mapSwitch(pane(k)->name(), shows(k), [this, k] { show(k, !shows(k)); });
    m.keep = true;
    p.kids.push_back(std::move(m));
  }
  p.kids.push_back({"-"});
  bool all = true;
  for (const char* k = kOrder; *k; ++k) all = all && grey(*k);
  p.kids.push_back(mapSwitch("All in black and white", all, [this, all] { for (const char* k = kOrder; *k; ++k) setGrey(*k, !all); }));
  p.kids.push_back({"Normal sizes", [this] { normalSizes(); }});
  p.kids.push_back({"Normal order", [this] { setOrder(kNormal); keep(); }});
  v.push_back(std::move(p));
}

void ArrMapPanel::songMenu(SkPoint at) {
  struct Sw { const char *name, *sub; bool ArrOverview::*v; };
  static const Sw k[] = {{"Clips", "", &ArrOverview::clipsOn},
                         {"Sound", "how loud the song is", &ArrOverview::soundOn},
                         {"Automation", "in its own strip at the foot", &ArrOverview::autoOn},
                         {"Names of the parts", "click one to show it, double-click to play from it", &ArrOverview::partsOn},
                         {"What comes next", "such as: Final in 8 bars", &ArrOverview::nextOn},
                         {"Loop", "", &ArrOverview::loopOn},
                         {"Red marks where it was too loud", "", &ArrOverview::loudOn},
                         {"Selected track stands out", "", &ArrOverview::selOn},
                         {"Minutes", "", &ArrOverview::minutesOn},
                         {"Where you last worked", "three small arrows, click one to go back", &ArrOverview::recentOn}};
  std::vector<MenuItem> v;
  for (const Sw& s : k) v.push_back(mapSwitch(s.name, fSong->*s.v, [this, f = s.v] {
      fSong->*f = !(fSong->*f);
      if (!fSong->clipsOn && !fSong->soundOn) (f == &ArrOverview::clipsOn ? fSong->soundOn : fSong->clipsOn) = true;  // one of the two stays
      sync(true);
    }, s.sub));
  v.push_back({"-"});
  v.push_back({"Whole song in the view, and back", [this] { fS->fitSongToggle(); }});
  v.push_back({"Where it clipped\u2026", [this] { if (fS->runCmd) fS->runCmd("mix.whereClipped"); }});
  common(v, 'O');
  v.push_back({"-"});
  for (MenuItem& m : fS->viz.menu()) v.push_back(std::move(m));  // the Visualizer, Spectrum over everything
  openMenu(*window(), std::move(v), at);
}

namespace {
void withSubs(MenuItem& m, const char* (*sub)(int)) { for (size_t i = 0; i < m.kids.size(); ++i) m.kids[i].sub = sub((int)i); }
}  // namespace

void ArrMapPanel::waveMenu(SkPoint at) {
  MapWave* w = fWaveV;
  std::vector<MenuItem> v;
  v.push_back(pick("Look", w->style, MapWave::kStyles, MapWave::styleName, [this](int i) { fWaveV->style = (MapWave::Style)i; sync(true); }));
  withSubs(v.back(), MapWave::styleSub);
  static const char* places[4] = {"Near the end: most of it is what just played", "In the middle", "Near the beginning", "Hidden"};
  v.push_back(pick("Playhead", w->place, 4, [](int i) { return places[i]; }, [this](int i) { fWaveV->place = (MapWave::Place)i; sync(true); }));
  v.push_back({"-"});
  auto flip = [this](bool MapWave::*f) { return [this, f] { fWaveV->*f = !(fWaveV->*f); sync(true); }; };
  v.push_back(mapSwitch("Bar lines and numbers", w->barLines, flip(&MapWave::barLines)));
  v.push_back(mapSwitch("Beat lines", w->beatLines, flip(&MapWave::beatLines)));
  v.push_back(mapSwitch("Red marks where it clips", w->clipMarks, flip(&MapWave::clipMarks)));
  v.push_back(mapSwitch("Follow the playhead", w->follow, [this] { fWaveV->setFollow(!fWaveV->follow); sync(true); }));
  v.push_back({"-"});
  v.push_back({"Normal zoom", [this] { fWaveV->zoom = 1; sync(true); }});
  common(v, 'W');
  openMenu(*window(), std::move(v), at);
}

void ArrMapPanel::specMenu(SkPoint at) {
  std::vector<MenuItem> v;
  v.push_back(pick("Look", fSpecV->style, MapSpectrum::kStyles, MapSpectrum::styleName, [this](int i) { fSpecV->style = (MapSpectrum::Style)i; sync(true); }));
  withSubs(v.back(), MapSpectrum::styleSub);
  v.push_back({"-"});
  auto flip = [this](bool MapSpectrum::*f) { return [this, f] { fSpecV->*f = !(fSpecV->*f); sync(true); }; };
  v.push_back(mapSwitch("Frequency lines", fSpecV->grid, flip(&MapSpectrum::grid)));
  v.push_back(mapSwitch("Highest level of the last moment", fSpecV->hold, flip(&MapSpectrum::hold), "a dotted line; not in the Range look"));
  v.push_back(mapSwitch("Piano and note names", fSpecV->keys, flip(&MapSpectrum::keys)));
  v.push_back(mapSwitch("Selected tracks in their colours", trackSpec, [this] { trackSpec = !trackSpec; sync(true); }));
  v.push_back(mapSwitch("Reference song as a thin line", refLine, [this] { if (this == fS->mapPanel() && fS->runCmd) fS->runCmd("ref.line"); else setRefLine(!refLine); }));
  v.push_back({"-"});
  if (fS->viz.panelItems) fS->viz.panelItems(v);  // the big see-through spectrum, which had a button on the bar
  common(v, 'F');
  openMenu(*window(), std::move(v), at);
}

void ArrMapPanel::stereoMenu(SkPoint at) {
  std::vector<MenuItem> v;
  v.push_back(pick("Look", fStereo->style, MapStereo::kStyles, MapStereo::styleName, [this](int i) { fStereo->style = (MapStereo::Style)i; sync(true); }));
  withSubs(v.back(), MapStereo::styleSub);
  v.push_back({"-"});
  v.push_back(mapSwitch("Lines behind it", fStereo->grid, [this] { fStereo->grid = !fStereo->grid; sync(true); }));
  v.push_back(mapSwitch("Do left and right agree", fStereo->agree, [this] { fStereo->agree = !fStereo->agree; sync(true); }, "+1 the same, 0 not related, \u22121 they cancel each other in mono"));
  common(v, 'S');
  openMenu(*window(), std::move(v), at);
}

void ArrMapPanel::levelMenu(SkPoint at) {
  std::vector<MenuItem> v;
  v.push_back(pick("Look", fLevels->style, MapLevels::kStyles, MapLevels::styleName, [this](int i) { fLevels->style = (MapLevels::Style)i; sync(true); }));
  withSubs(v.back(), MapLevels::styleSub);
  MenuItem t;
  t.label = "Target loudness";
  t.kids = fS->loud.targetMenu();
  v.push_back(std::move(t));
  v.push_back({"Start measuring again", [this] { fS->loud.reset(); fLevels->clear(); }});
  common(v, 'L');
  openMenu(*window(), std::move(v), at);
}

// ---- kept with the app's settings: "2" and words with their values. Before 25 Dec 2026 it was "1" and a row of digits.

std::string ArrMapPanel::state() const {
  std::ostringstream o;
  auto bits = [](std::initializer_list<bool> v) { std::string s; for (bool b : v) s += b ? '1' : '0'; return s; };
  const ArrOverview& a = *fSong;
  const MapWave& w = *fWaveV;
  const MapSpectrum& f = *fSpecV;
  std::string off, bw;
  for (const char* k = kOrder; *k; ++k) { if (!shows(*k)) off += *k; if (grey(*k)) bw += *k; }
  char z[96];
  auto five = [&z](const float* s) { std::snprintf(z, sizeof z, "%.3f,%.3f,%.3f,%.3f,%.3f", s[0], s[1], s[2], s[3], s[4]); return z; };
  o << "2 order:" << fOrder << " off:" << off << " bw:" << bw << " size:" << five(fSize[0]) << " tall:";
  o << five(fSize[1]) << " song:"
    << bits({a.clipsOn, a.soundOn, a.autoOn, a.partsOn, a.nextOn, a.loopOn, a.loudOn, a.selOn, a.minutesOn, a.recentOn}) << " wave:" << (int)w.style << ',' << (int)w.place << ','
    << bits({w.barLines, w.beatLines, w.clipMarks, w.follow});
  std::snprintf(z, sizeof z, " zoom:%.4f", w.zoom);
  o << z << " spec:" << (int)f.style << ',' << bits({f.grid, f.hold, f.keys, trackSpec}) << " stereo:" << (int)fStereo->style << ',' << bits({fStereo->grid, fStereo->agree}) << " levels:" << (int)fLevels->style
    << " ref:" << (refLine ? 1 : 0);
  return o.str();
}

void ArrMapPanel::applyState(const std::string& s) {
  MapWave& w = *fWaveV;
  MapSpectrum& f = *fSpecV;
  auto zoomed = [&w](double z) { if (std::isfinite(z)) w.zoom = std::clamp(z, 0.08, 60.0); };
  if (s.rfind("1 ", 0) == 0) {  // from an earlier version: what still exists
    int a[12], where = 0, style = 0;
    double z = 1;
    if (std::sscanf(s.c_str(), "1 %1d%1d%1d %1d%1d%1d%1d %1d%1d%1d%1d%1d %d %d %lf", a, a + 1, a + 2, a + 3, a + 4, a + 5, a + 6, a + 7, a + 8, a + 9, a + 10, a + 11, &where, &style, &z) != 15) return;
    f.grid = a[3];
    f.hold = a[4];
    trackSpec = a[5];
    if (a[6]) f.style = MapSpectrum::Scroll;
    w.clipMarks = a[10];
    w.follow = a[11];
    w.place = (MapWave::Place)std::clamp(where, 0, 3);
    zoomed(z);
    sync(false);
    return;
  }
  if (s.rfind("2 ", 0) != 0) return;
  // the order that was the normal one until 26 Dec 2026, kept before a Map could stand beside the tracks: the new normal one
  const bool before = s.find(" tall:") == std::string::npos;
  std::istringstream in(s.substr(2));
  for (std::string t; in >> t;) {
    const size_t c = t.find(':');
    if (c == std::string::npos) continue;
    const std::string k = t.substr(0, c), v = t.substr(c + 1);
    auto num = [&v](size_t i) {  // the i-th number between commas
      size_t p = 0;
      while (i-- && p != std::string::npos) { p = v.find(',', p); if (p != std::string::npos) ++p; }
      return p == std::string::npos ? std::string() : v.substr(p, v.find(',', p) - p);
    };
    auto whole = [&](size_t i, int n) { return std::clamp(std::atoi(num(i).c_str()), 0, n - 1); };
    auto bits = [](const std::string& b, std::initializer_list<bool*> to) { size_t i = 0; for (bool* q : to) { if (i < b.size()) *q = b[i] == '1'; ++i; } };
    if (k == "order") setOrder(before && v == "OWFSL" ? kNormal : v);
    else if (k == "off") { if (v.size() < 5) for (const char* q = kOrder; *q; ++q) fOff[at(*q)] = v.find(*q) != std::string::npos; }
    else if (k == "bw") {
      auto has = [&v](char q) { return v.find(q) != std::string::npos; };
      fSong->mono = has('O'); w.mono = has('W'); f.mono = has('F'); fStereo->mono = has('S'); fLevels->mono = has('L');
    } else if (k == "size" || k == "tall") {
      for (size_t i = 0; i < 5; ++i) if (const double z = std::atof(num(i).c_str()); z > 0.05 && z < 100) fSize[k == "tall"][i] = (float)z;
    } else if (k == "song") {
      ArrOverview& a = *fSong;
      bits(v, {&a.clipsOn, &a.soundOn, &a.autoOn, &a.partsOn, &a.nextOn, &a.loopOn, &a.loudOn, &a.selOn, &a.minutesOn, &a.recentOn});
      if (!a.clipsOn && !a.soundOn) a.clipsOn = true;
    } else if (k == "wave") {
      w.style = (MapWave::Style)whole(0, MapWave::kStyles);
      w.place = (MapWave::Place)whole(1, 4);
      bits(num(2), {&w.barLines, &w.beatLines, &w.clipMarks, &w.follow});
    } else if (k == "zoom") zoomed(std::atof(v.c_str()));
    else if (k == "spec") { f.style = (MapSpectrum::Style)whole(0, MapSpectrum::kStyles); bits(num(1), {&f.grid, &f.hold, &f.keys, &trackSpec}); }
    else if (k == "stereo") { fStereo->style = (MapStereo::Style)whole(0, MapStereo::kStyles); bits(num(1), {&fStereo->grid, &fStereo->agree}); }
    else if (k == "levels") fLevels->style = (MapLevels::Style)whole(0, MapLevels::kStyles);
    else if (k == "ref") { refLine = v == "1"; refChanged(); }
  }
  place();
  sync(false);
}

// ---- the sound

void ArrMapPanel::master(const song::Meter& m) {
  fWatch.clear();
  if (hidden()) return;
  // task MWV: the wave, the spectrum and the stereo picture are drawn from the master's own samples
  const double t = window() ? now() : 0;
  if (!fOff[1]) fWaveV->record(m.pcm, m.rate, fS->playing(), t);
  if (!fOff[2]) {
    if (fSpecV->style == MapSpectrum::Scroll) {
      std::vector<int8_t> sc;
      if (m.pcm.size() >= 512) {
        sc.resize(512);
        const float k = 127.f / (32767 * std::max(1e-4f, std::max(m.l, m.r)));
        for (size_t i = 0; i < 512; ++i) sc[i] = (int8_t)std::clamp((int)std::lround(m.pcm[m.pcm.size() - 512 + i] * k), -127, 127);
      }
      fSpecH->push(m.l, m.r, sc);
    } else {
      fSpecV->feed("@master", m.pcm, 2, m.rate, t);
      if (song::Song* s = fS->song(); s && trackSpec) {
        std::vector<MapSpectrum::Source> src;
        auto addTrack = [&](const song::Track& q) {
          for (auto& o : src) if (o.id == q.id) return;
          if (src.size() < 3) src.push_back({q.id, q.color});
        };
        if (fS->selTrack >= 0 && fS->selTrack < (int)s->tracks.size()) addTrack(s->tracks[(size_t)fS->selTrack]);
        for (auto& id : fS->sel) { int a, b; if (s->findClip(id, a, b)) addTrack(s->tracks[(size_t)a]); }
        for (auto& o : src) fWatch.push_back(o.id);
        fSpecV->sources(src);
        for (auto& [id, v] : m.watched) if (std::find(fWatch.begin(), fWatch.end(), id) != fWatch.end()) fSpecV->feed(id, v, 1, m.rate, t);
      }
    }
  }
  if (!fOff[3]) fStereo->push(m);
  if (!fOff[4]) fLevels->push(m, t);
}

void ArrMapPanel::songChanged() {
  fWaveV->clear();
  fSpecV->clear();
  fSpecH->clear();
  fStereo->clear();
  fLevels->clear();
  fGrow.w.jump(songWidth());  // another song: at once
  fGrow.to = songWidth();
  fGrow.pend = false;
  widths(fGrow.to);
  refChanged();
  invalidate();
}

// ---- the panel

void ArrMapPanel::pointerAt(SkPoint p, bool inside) {
  constexpr float kNear = 24;  // points around the row
  {  // the edge that sizes the Map lights up under the pointer: not through its tab, a window or a menu over it
    bool hot = inside && !hidden() && edgeStrip(winRect(), kEdge * winScale()).contains(p.x(), p.y());
    if (hot) hot = window()->viewAt(p) == this;
    if (hot != fEdgeHot) { fEdgeHot = hot; invalidate(); }
  }
  fCorner->setClear(inside && winRect().contains(p.x(), p.y()));
  for (MapPane* q : fPanes) {
    MapChips* r = q->chips;
    bool on = inside && !q->hidden() && r->winRect().makeOutset(kNear, kNear).contains(p.x(), p.y());
    if (on) {  // not through a window, a menu or the Mixer that lies over the Map
      const View* v = window()->viewAt(p);
      if (fS->tabOf(this) && v == (const View*)fS->tabOf(this)) v = this;  // its tab lies on it
      while (v && v != this) v = v->parent();
      on = v != nullptr;
    }
    r->show(on || r->held() || q->lifted());
  }
}

void ArrMapPanel::paint(SkCanvas* c, const Ctx& x) {
  c->drawRect(area(), fillP(mapGround(x.th)));  // while it slides in, area() is the part that is out of its edge
  c->drawRect(edgeStrip(area(), 3), fillP(x.th.flat ? x.th.panel : pageC(0xff15171a)));
  // the edge that sizes it: a line along all of it while the pointer is there or drags it; red when letting go hides the Map
  if (edgeLit()) c->drawRect(edgeStrip(area(), 2), fillP(fWillHide ? x.th.rec : x.th.accent));
}

SkRect ArrMapPanel::edgeStrip(const SkRect& r, float w) const {
  switch (fSide) {
    case MapSide::Top: return SkRect::MakeLTRB(r.left(), r.bottom() - w, r.right(), r.bottom());
    case MapSide::Left: return SkRect::MakeLTRB(r.right() - w, r.top(), r.right(), r.bottom());
    case MapSide::Right: return SkRect::MakeLTRB(r.left(), r.top(), r.left() + w, r.bottom());
    default: return SkRect::MakeLTRB(r.left(), r.top(), r.right(), r.top() + w);
  }
}

std::string ArrMapPanel::hintAt(SkPoint p) const {
  if (fWillHide) return "Let go: hide the Map";
  if (!onEdge(p) && !fResize) return "";
  return std::string("Drag: make the Map ") + (column() ? "wider or narrower" : "taller or lower") + " \u00b7 Far past the smallest: hide it \u00b7 Double-click: normal " + (column() ? "width" : "height");
}

// Another side of the tracks: the edge to drag is the one towards them, and a column stacks its pictures.
void ArrMapPanel::setSide(MapSide s) {
  if (s == fSide) return;
  const bool col = upright(s);
  fSide = s;
  YGNodeRef n = node();
  YGNodeStyleSetPadding(n, YGEdgeTop, s == MapSide::Bottom ? kEdge : 0);
  YGNodeStyleSetPadding(n, YGEdgeBottom, s == MapSide::Top ? kEdge : 0);
  YGNodeStyleSetPadding(n, YGEdgeLeft, s == MapSide::Right ? kEdge : 0);
  YGNodeStyleSetPadding(n, YGEdgeRight, s == MapSide::Left ? kEdge : 0);
  YGNodeStyleSetFlexDirection(n, col ? YGFlexDirectionColumn : YGFlexDirectionRow);
  YGNodeStyleSetFlexGrow(n, col ? 1 : 0);
  if (col) YGNodeStyleSetFlexBasis(n, 0); else YGNodeStyleSetFlexBasisAuto(n);
  if (col) { YGNodeStyleSetHeightAuto(n); width(panelWidth); } else { YGNodeStyleSetWidthAuto(n); height(panelHeight); }
  for (View* v : fPics) {  // a point is left for the line after the picture
    YGNodeStyleSetPosition(v->node(), YGEdgeRight, col ? 0 : 1);
    YGNodeStyleSetPosition(v->node(), YGEdgeBottom, col ? 1 : 0);
  }
  for (MapPane* p : fPanes) static_cast<MapSplit*>(p->split)->turn(col);
  fForW = 0;
  if (col) { fGrow.w.jump(fGrow.to); fGrow.pend = false; }
  widths(fGrow.to);
  invalidate();
}

void ArrMapPanel::setPanelHeight(float h) {
  h = std::clamp(h, kMinH, kMaxH);
  if (h == panelHeight) return;
  panelHeight = h;
  if (!column()) height(h);
}

void ArrMapPanel::setPanelWidth(float w) {
  w = std::clamp(w, kMinW, kMaxW);
  if (w == panelWidth) return;
  panelWidth = w;
  if (column()) width(w);
}

bool ArrMapPanel::pointer(const PointerEvent& e, SkPoint p) {
  const bool grip = onEdge(p), col = column();  // the edge towards the tracks
  const float at = col ? winRect().left() + p.x() * winScale() : winRect().top() + p.y() * winScale();
  if (e.kind == PointerEvent::Down && e.button == 1) {  // on its edge: where it sits
    std::vector<MenuItem> v;
    fS->mapPlaceItems(v, this);
    openMenu(*window(), std::move(v), {winRect().left() + p.x() * winScale(), winRect().top() + p.y() * winScale()});
    return true;
  }
  if (e.kind == PointerEvent::Down && e.button != 0) return false;
  if (e.kind == PointerEvent::Down && e.clicks == 2 && grip) { setPanelSize(col ? kNormalW : kNormalH); if (onSize) onSize(); return true; }
  if (e.kind == PointerEvent::Down && grip) {
    fResize = true;
    fWillHide = false;
    fGrab0 = at;
    fSize0 = col && bounds().width() > 0 ? std::min(panelWidth, bounds().width()) : panelHeight;  // a small window shows less of a wide one
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fResize) {
    const float want = fSize0 + (leading(fSide) ? at - fGrab0 : fGrab0 - at);
    const bool hide = want < (col ? kMinW : kMinH) - kLetGo;
    if (hide != fWillHide) { fWillHide = hide; invalidate(); }
    setPanelSize(want);
    return true;
  }
  if (e.kind == PointerEvent::Up && fResize) {
    const bool hide = fWillHide;
    fResize = fWillHide = false;
    invalidate();
    if (hide) setPanelSize(fSize0);  // it goes, and comes back as large as it was
    if (onSize) onSize();
    if (hide && onHideDrag) onHideDrag();
    return true;
  }
  return false;
}

}  // namespace fn::ui
