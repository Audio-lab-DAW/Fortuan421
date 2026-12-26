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
    fPane->hold(e, winRect().left() + p.x() * winScale());
    return true;
  }
  std::string describe() const override { return std::string("move ") + fPane->name(); }

 private:
  MapPane* fPane;
};

// the line between two pictures: drag it to size them, a double-click brings the normal widths back
class MapSplit : public View {
 public:
  // song: the song's picture when the line lies over its end. The view box's right side can be under the line there; the
  // picture says which of the two the pointer means (ArrOverview::splitTakes)
  MapSplit(ArrMapPanel* m, MapPane* p, ArrOverview* song) : fM(m), fPane(p), fSong(song) {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(node(), YGEdgeRight, 0);
    YGNodeStyleSetPosition(node(), YGEdgeTop, 0);
    YGNodeStyleSetPosition(node(), YGEdgeBottom, 0);
    width(kW + (fSong ? ArrOverview::kAltReach : 0));  // the inner points are the picture's, unless Alt is held
    cursor = Cursor::SizeH;
    outset = 0;
    coversMeters = false;
  }
  static constexpr float kW = ArrOverview::kLineZone;
  bool hitSelf(SkPoint p) const override { return !fSong || fDrag || !window() || fSong->splitTakes(inSong(p), window()->mods()); }
  void covers(std::vector<SkRRect>&) const override {}  // see-through: the song's playhead goes on under it
  void hoverChanged() override {
    if (fSong && !hovered() && window() && window()->hovered() != fSong) fSong->holdNone();
    invalidate();
  }
  void keysChanged(SkPoint, uint32_t) override { if (fSong && !fDrag) window()->hoverAgain(); }  // Alt: the other one
  void paint(SkCanvas* c, const Ctx& x) override {
    if (hovered() || fDrag) c->drawRect(SkRect::MakeXYWH(bounds().width() - 2, 0, 2, bounds().height()), fillP(x.th.accent));
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    const float wx = winRect().left() + p.x() * winScale();
    if (e.kind == PointerEvent::Down) {
      if (e.button != 0) return false;
      if (e.clicks >= 2) { fM->normalSizes(); return true; }
      fDrag = true;
      fX0 = wx;
      fM->splitFrom(fPane);
    } else if (e.kind == PointerEvent::Move) {
      if (!fDrag) { if (fSong) fSong->holdAt(inSong(p)); return true; }
      fM->splitBy((wx - fX0) / winScale());
    } else if (e.kind == PointerEvent::Up && fDrag) {
      fDrag = false;
      fM->splitDone();
    }
    invalidate();
    return true;
  }
  std::string hintAt(SkPoint p) const override {
    bool shared = false;
    if (fSong && window()) fSong->splitTakes(inSong(p), window()->mods(), &shared);
    return std::string("Drag: size the two pictures") + (!shared ? "" : window()->mods() & kAlt ? " \u00b7 Alt: this line" : " \u00b7 Alt: the view box's side") + " \u00b7 Double-click: normal widths";
  }
  std::string describe() const override { return std::string("line after ") + fPane->name(); }

 private:
  SkPoint inSong(SkPoint p) const { return {p.x() + frame().left() - fSong->frame().left(), p.y() + frame().top() - fSong->frame().top()}; }
  ArrMapPanel* fM;
  MapPane* fPane;
  ArrOverview* fSong;
  bool fDrag = false;
  float fX0 = 0;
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
  if (split && !split->hidden() && !split->hovered()) c->drawRect(SkRect::MakeLTRB(b.right() - 1, 0, b.right(), b.height()), fillP(mapLine(x.th)));
  if (fLift) {
    const SkPaint p = fillP(x.th.accent);
    c->drawRect(SkRect::MakeWH(b.width(), 2), p);
    c->drawRect(SkRect::MakeXYWH(0, b.height() - 2, b.width(), 2), p);
    c->drawRect(SkRect::MakeWH(2, b.height()), p);
    c->drawRect(SkRect::MakeXYWH(b.width() - 2, 0, 2, b.height()), p);
  }
}

void MapPane::hold(const PointerEvent& e, float winX) {
  if (e.kind == PointerEvent::Down) { fDown = true; fX0 = winX; return; }
  if (e.kind == PointerEvent::Move && fDown) {
    if (!fLift && std::fabs(winX - fX0) > 5) lift(true);
    if (fLift) fM->moveTo(this, winX);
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
  hold(e, winRect().left() + p.x() * winScale());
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
  YGNodeStyleSetPadding(node(), YGEdgeTop, kEdge);  // its edge: drag to make the Map taller or lower
  clips = true;
  outset = 0;
  for (const char* k = kOrder; *k; ++k) {
    fPanes.push_back(add<MapPane>(this, *k));
    fChips.push_back(fPanes.back()->chips);
  }
  auto inv = [this] { sync(true); };
  auto fill = [](View* v) {  // the picture lies under its row of switches
    YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(v->node(), YGEdgeLeft, 0);
    YGNodeStyleSetPosition(v->node(), YGEdgeRight, 1);
    YGNodeStyleSetPosition(v->node(), YGEdgeTop, 0);
    YGNodeStyleSetPosition(v->node(), YGEdgeBottom, 0);
  };
  auto choice = [this](MapChips* to, std::function<std::string()> word, std::function<std::vector<MenuItem>()> items, const char* t) {
    fPicks.push_back(to->add<MapChoice>(std::move(word), std::move(items), t));
  };

  {  // the song
    MapPane* p = pane('O');
    fSong = p->add<ArrOverview>(fS);
    fill(fSong);
    fS->fOverview = fSong;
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
    fCorner->onRightClick = [this] { const SkRect r = fCorner->winRect(); fS->mapMenu({r.left(), r.top() - 4}); };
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
  const float small = bounds().width() > 0 ? std::min(1.f, bounds().width() / 560) : 1;  // a very narrow window: everything a little narrower
  const float most = bounds().width() * (fSize[0] > 1 ? 0.75f : 0.46f);  // its basis too: only then the others shrink as they should
  if (flex && most > 0) song = std::min(song, most / std::max(0.05f, fSize[0]));
  for (int i = 0; i < 5; ++i) {
    YGNodeRef n = fPanes[(size_t)i]->node();
    const bool fixed = i == 0 || i > 2;
    const float base = i == 0 ? song : i == 3 ? 104.f : i == 4 ? 132.f : 0.f;
    YGNodeStyleSetFlexBasis(n, fixed ? std::round(base * fSize[i]) : 0);
    YGNodeStyleSetFlexGrow(n, fixed ? (flex ? 0 : i == 0 ? 1000 : fOff[0] ? 1 : 0) : fSize[i]);
    YGNodeStyleSetFlexShrink(n, 1);
    YGNodeStyleSetMinWidth(n, small * (i == 0 ? 170 : i == 1 ? 120 : i == 2 ? 90 : i == 3 ? 70 : 100));
    // the limit: the other pictures keep room; made wider by hand it may take more
    if (i == 0) YGNodeStyleSetMaxWidthPercent(n, !flex ? 100 : fSize[0] > 1 ? 75 : 46);
  }
  relayout();
}

void ArrMapPanel::songEdited() {
  const float w = songWidth();
  if (w == fGrow.to) return;
  if (!window() || hidden()) { fGrow.w.jump(w); fGrow.to = w; widths(w); return; }
  fGrow.aim(w, 0.25);
  animate();
}

bool ArrMapPanel::tick(double t) {
  const bool more = fGrow.step(t);
  widths(more ? std::round(fGrow.at(t)) : fGrow.to);
  return more;
}

void ArrMapPanel::normalSizes() {
  const float n[5] = {1, 1, 0.8f, 1, 1};
  std::copy(n, n + 5, fSize);
  place();
  keep();
}

void ArrMapPanel::setOrder(const std::string& o) {
  if (o.size() != 5 || o == fOrder) return;
  for (const char* k = kOrder; *k; ++k) if (o.find(*k) == std::string::npos) return;
  fOrder = o;
  place();
}

void ArrMapPanel::moveTo(MapPane* p, float winX) {
  std::string seen;
  for (char k : fOrder) if (shows(k)) seen += k;
  const size_t i = seen.find(p->id);
  if (i == std::string::npos) return;
  auto mid = [&](size_t q) { return pane(seen[q])->winRect().centerX(); };
  char with = 0;
  if (i > 0 && winX < mid(i - 1)) with = seen[i - 1];
  else if (i + 1 < seen.size() && winX > mid(i + 1)) with = seen[i + 1];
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
  // from here on everything counts from the widths on screen, so only the two beside the line change
  for (int i = 0; i < 5; ++i) fFrom[i] = fPanes[(size_t)i]->frame().width();
}

void ArrMapPanel::splitBy(float dx) {
  if (!fSplitL) return;
  auto least = [](char k) { return k == 'O' ? 170.f : k == 'W' ? 120.f : k == 'F' ? 90.f : k == 'S' ? 70.f : 100.f; };
  const int a = at(fSplitL->id), b = at(fSplitR->id);
  const float lo = least(fSplitL->id) - fFrom[a], hi = fFrom[b] - least(fSplitR->id);
  if (lo > hi) return;
  dx = std::clamp(dx, lo, hi);
  float w[5];
  for (int i = 0; i < 5; ++i) w[i] = std::max(1.f, fFrom[i] + (i == a ? dx : i == b ? -dx : 0));
  const float base[5] = {fGrow.to, 0, 0, 104, 132};
  for (int i = 0; i < 5; ++i) {
    if (fOff[i]) continue;
    if (i == 1 || i == 2) fSize[i] = std::max(0.06f, (w[i] - least(kOrder[i])) / 100);  // their shares of what the smallest widths leave
    else if (i == a || i == b) fSize[i] = w[i] / base[i];
  }
  widths(fGrow.to);
}

void ArrMapPanel::splitDone() {
  fSplitL = fSplitR = nullptr;
  keep();
}

void ArrMapPanel::laidOut() {
  if (bounds().width() != fForW) {
    fForW = bounds().width();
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

// The Map's tab stands in the middle and hangs a little into the Map: only the row it would cover stands lower.
void ArrMapPanel::rowsClearOfTab() {
  const float w = bounds().width(), a = w / 2 - MapHandle::kW / 2 - 4, z = w / 2 + MapHandle::kW / 2 + 4, low = fUnderTab > 0 ? std::max(2.f, fUnderTab - kEdge + 2) : 2;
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
    const bool under = fUnderTab > 0 && x0 + 3 + rowW > a && x0 < z, beside = under && z - x0 + rowW + 6 < W;
    const float left = beside ? std::max(3.f, z - x0) : 3, y = under && !beside ? low : 2;
    if (p->id == 'O' && fSong->rowRight != left + rowW) { fSong->rowRight = left + rowW; fSong->invalidate(); }
    const float room = panelHeight - kEdge >= 74 ? y + 16 : 0;  // the wave stands under its row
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
  if (!trackSpec) { fSpecV->sources({}); fS->engine().watch({}); }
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
  p.kids.push_back({"Normal widths", [this] { normalSizes(); }});
  p.kids.push_back({"Normal order", [this] { setOrder(kOrder); keep(); }});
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
  for (MenuItem& m : fS->viz.menu()) v.push_back(std::move(m));  // the Map, the Visualizer, Spectrum over everything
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
  v.push_back(mapSwitch("Reference song as a thin line", refLine, [this] { if (fS->runCmd) fS->runCmd("ref.line"); }));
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
  std::snprintf(z, sizeof z, "%.3f,%.3f,%.3f,%.3f,%.3f", fSize[0], fSize[1], fSize[2], fSize[3], fSize[4]);
  o << "2 order:" << fOrder << " off:" << off << " bw:" << bw << " size:" << z << " song:"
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
    if (k == "order") setOrder(v);
    else if (k == "off") { if (v.size() < 5) for (const char* q = kOrder; *q; ++q) fOff[at(*q)] = v.find(*q) != std::string::npos; }
    else if (k == "bw") {
      auto has = [&v](char q) { return v.find(q) != std::string::npos; };
      fSong->mono = has('O'); w.mono = has('W'); f.mono = has('F'); fStereo->mono = has('S'); fLevels->mono = has('L');
    } else if (k == "size") {
      for (size_t i = 0; i < 5; ++i) if (const double z = std::atof(num(i).c_str()); z > 0.05 && z < 100) fSize[i] = (float)z;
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
        std::vector<std::string> ids;
        for (auto& o : src) ids.push_back(o.id);
        fSpecV->sources(src);
        fS->engine().watch(ids);
        for (auto& [id, v] : m.watched) fSpecV->feed(id, v, 1, m.rate, t);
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
    const SkRect r = winRect();
    const float z = kEdge * winScale();
    bool hot = inside && !hidden() && p.x() >= r.left() && p.x() <= r.right() && (fAtTop ? p.y() <= r.bottom() && p.y() > r.bottom() - z : p.y() >= r.top() && p.y() < r.top() + z);
    if (hot) hot = window()->viewAt(p) == this;
    if (hot != fEdgeHot) { fEdgeHot = hot; invalidate(); }
  }
  fCorner->setClear(inside && winRect().contains(p.x(), p.y()));
  for (MapPane* q : fPanes) {
    MapChips* r = q->chips;
    bool on = inside && !q->hidden() && r->winRect().makeOutset(kNear, kNear).contains(p.x(), p.y());
    if (on) {  // not through a window, a menu or the Mixer that lies over the Map
      const View* v = window()->viewAt(p);
      if (v == (const View*)fS->mapHandle()) v = this;  // its tab lies on it
      while (v && v != this) v = v->parent();
      on = v != nullptr;
    }
    r->show(on || r->held() || q->lifted());
  }
}

void ArrMapPanel::paint(SkCanvas* c, const Ctx& x) {
  c->drawRect(area(), fillP(mapGround(x.th)));  // while it slides in, area() is the part that is out of its edge
  const float w = bounds().width();
  const float top = fAtTop ? bounds().height() - 3 : area().top();
  c->drawRect(SkRect::MakeXYWH(0, top, w, 3), fillP(x.th.flat ? x.th.panel : pageC(0xff15171a)));
  // the edge that sizes it: a line along all of it while the pointer is there or drags it; red when letting go hides the Map
  if (edgeLit()) c->drawRect(SkRect::MakeXYWH(0, fAtTop ? bounds().height() - 2 : area().top(), w, 2), fillP(fWillHide ? x.th.rec : x.th.accent));
}

void ArrMapPanel::setAtTop(bool on) {
  if (on == fAtTop) return;
  fAtTop = on;
  YGNodeStyleSetPadding(node(), YGEdgeTop, on ? 0 : kEdge);
  YGNodeStyleSetPadding(node(), YGEdgeBottom, on ? kEdge : 0);
  relayout();
}

void ArrMapPanel::setPanelHeight(float h) {
  h = std::clamp(h, kMinH, kMaxH);
  if (h == panelHeight) return;
  panelHeight = h;
  height(h);
}

bool ArrMapPanel::pointer(const PointerEvent& e, SkPoint p) {
  const bool grip = onEdge(p);  // the edge towards the tracks
  if (e.kind == PointerEvent::Down && e.button != 0) return false;
  if (e.kind == PointerEvent::Down && e.clicks == 2 && grip) { setPanelHeight(kNormalH); if (onHeight) onHeight(panelHeight); return true; }
  if (e.kind == PointerEvent::Down && grip) {
    fResize = true;
    fWillHide = false;
    fY0 = winRect().top() + p.y() * winScale();
    fH0 = panelHeight;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fResize) {
    const float wy = winRect().top() + p.y() * winScale();
    const float want = fH0 - (fAtTop ? fY0 - wy : wy - fY0);
    const bool hide = want < kMinH - kLetGo;
    if (hide != fWillHide) { fWillHide = hide; invalidate(); }
    setPanelHeight(want);
    return true;
  }
  if (e.kind == PointerEvent::Up && fResize) {
    const bool hide = fWillHide;
    fResize = fWillHide = false;
    invalidate();
    if (hide) {  // it goes, and comes back as tall as it was
      setPanelHeight(fH0);
      if (onHeight) onHeight(panelHeight);
      if (onHideDrag) onHideDrag();
    } else if (onHeight) onHeight(panelHeight);
    return true;
  }
  return false;
}

}  // namespace fn::ui
