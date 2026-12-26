// Fortuan Native: the Map (Ilja's picks of 25 Dec 2026, "Song first"). Five pictures in one strip: the song, its scrolling
// wave, the spectrum, the stereo picture and the levels.
//   - The song's picture is as wide as the song is long, up to a limit that keeps room for the others; it grows with the song.
//   - Every picture has its own small row of switches, faint until the pointer is near. What is used less, and black and
//     white, is in its right-click menu. A double-click opens the large view.
//   - At the foot or over the tracks the pictures stand in a row, left or right of them one under the other: the same
//     pictures, switches and menus on every side (arrange/map_side.h, map_docks.cpp).
//   - A picture moves by the dots at the start of its row, or by itself where a press has no other use. The line between two
//     pictures sizes them.
// Drawing rules (docs/perf/cpu-rules.md): no timers; the pictures take the engine's meter lines (30 a second, only while they
// change), the song is one kept picture.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "arrange/frame_bars.h"
#include "arrange/map_looks.h"
#include "arrange/map_side.h"
#include "arrange/map_wave.h"
#include "core/ui/anim.h"
#include "core/ui/materials.h"
#include "core/ui/widgets.h"
#include "song/engine.h"

namespace fn::ui {

class ArrangeScreen;
class ArrMapPanel;
class ArrOverview;
extern const Icon kSpectrumIcon;  // a hump: the spectrum

// One row of the Map's switches (Ilja, 23 Dec 2026): not to be seen until the pointer is on it or near it. It keeps its room
// and the switches keep their state; only the look fades.
class MapChips : public View {
 public:
  void show(bool on);
  bool shown() const { return fOn; }
  // How clear its switches are drawn: kRest while the pointer is elsewhere (Ilja, 25 Dec 2026: "faint as to know that there
  // are buttons there"), 1 near them. They mix it into their own colours: no see-through layer over a picture that moves.
  static constexpr float kRest = 0.38f;
  float strength() const { return fClear; }
  void setRest(float v) { if (v != fRest) { fRest = v; if (!fOn) fClear = v; invalidate(); } }  // a Map too low for a row of its own: 0, the switches come over the picture when the pointer is near
  static float of(const View* chip) { return static_cast<const MapChips*>(chip->parent())->fClear; }
  float right() const;  // where its last switch on the first line ends, this view's points
  void heldBy(View* menu) { fMenu = menu; }  // a drop-down of the row is open: the row stays until it closes
  bool held() const { return fMenu && window() && window()->hasLayer(fMenu); }
  bool tick(double now) override;
  bool hitSelf(SkPoint) const override { return false; }

 private:
  bool fOn = false;
  float fClear = kRest, fRest = kRest;
  double fAt = -1;
  const View* fMenu = nullptr;
};

// The Spectrum's button in the Map's lower left corner (Ilja, 24 Dec 2026: "a small icon in the corner of the map ... easy to
// find and click"): quiet until the pointer is over the Map, blue while the spectrum is open. The whole corner takes the click.
class MapCorner : public WebButton {
 public:
  static constexpr float kW = 26, kTall = 20, kIn = 4;
  MapCorner(const Icon* icon, std::function<void()> click);
  void setClear(bool on) { if (on != fClear) { fClear = on; invalidate(); } }
  void paint(SkCanvas* c, const Ctx& x) override;
  std::string describe() const override { return "Spectrum in the Map"; }

 private:
  bool fClear = false;
};

// One picture of the Map: its ground, the line to the next one, its row of switches.
class MapPane : public View {
 public:
  MapPane(ArrMapPanel* m, char id);
  const char id;                // O song, W wave, F spectrum, S stereo, L levels
  bool grabs = false;           // a press anywhere on it moves it (its picture has no use of its own for one)
  const char* name() const;
  std::function<void(SkPoint)> onMenu;
  std::function<void()> onOpen;  // a double-click
  std::function<void(SkCanvas*, const Ctx&, const SkRect&)> onOver;
  MapChips* chips = nullptr;
  View* split = nullptr;        // the line to the next picture: drag it to size the two
  void lift(bool on) { if (on != fLift) { fLift = on; invalidate(); } }
  bool lifted() const { return fLift; }
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOver(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hold(const PointerEvent& e, SkPoint win);  // a drag of its dots, or of itself
  Cursor cursorAt(SkPoint, uint32_t) const override { return fLift ? Cursor::Grabbing : grabs ? Cursor::Grab : Cursor::None; }
  std::string hintAt(SkPoint) const override;
  std::string describe() const override { return std::string(name()) + " in the Map"; }

 private:
  ArrMapPanel* fM;
  bool fLift = false, fDown = false;
  SkPoint fAt0{0, 0};
};

// the Map
class ArrMapPanel : public View {
 public:
  explicit ArrMapPanel(ArrangeScreen* s);
  void master(const song::Meter& m);  // the master's meter lines (from the screen's meter step)
  bool wantsScopes() const { return !hidden(); }  // the pictures need the meter lines' frames
  void songChanged();   // another song
  void songEdited();    // its length may be another one: the song's picture grows or shrinks
  void paint(SkCanvas* c, const Ctx& x) override;
  bool tick(double now) override;
  // Ilja's pick MR1 (24 Dec 2026): the Map's whole edge towards the tracks sizes it. The edge lights up under the pointer,
  // a drag far past the smallest height hides the Map, a double-click brings the normal height back. Its tab only clicks.
  static constexpr float kEdge = 5;     // points of the edge that take the drag
  static constexpr float kMinH = 60, kMaxH = 320, kNormalH = 110;
  static constexpr float kMinW = 180, kMaxW = 640, kNormalW = 300;  // left and right of the tracks: its width
  static constexpr float kLetGo = 40;   // this far past the smallest size: letting go hides it
  MapSide side() const { return fSide; }
  bool column() const { return upright(fSide); }  // beside the tracks: the pictures stand one under the other
  void setSide(MapSide s);
  bool onEdge(SkPoint p) const { return edgeStrip(bounds(), kEdge).contains(p.x(), p.y()); }
  bool edgeLit() const { return fEdgeHot || fResize; }
  bool hidesOnUp() const { return fResize && fWillHide; }
  std::function<void()> onHideDrag;     // let go far past the smallest size
  Cursor cursorAt(SkPoint p, uint32_t) const override { return onEdge(p) || fResize ? column() ? Cursor::SizeH : Cursor::SizeV : Cursor::None; }
  std::string hintAt(SkPoint p) const override;
  bool pointer(const PointerEvent& e, SkPoint p) override;  // its edge towards the tracks

  // ---- the pictures
  static constexpr const char* kOrder = "OWFSL";   // how they are counted
  static constexpr const char* kNormal = "OFWSL";  // how they stand (Ilja, 26 Dec 2026: "this orientation for the map as standard")
  MapPane* pane(char id) const;
  ArrOverview* song() const { return fSong; }
  MapWave* wave() const { return fWaveV; }
  MapSpectrum* spectrum() const { return fSpecV; }
  MapStereo* stereo() const { return fStereo; }
  MapLevels* levels() const { return fLevels; }
  MapCorner* specButton() const { return fCorner; }
  const std::vector<MapChips*>& chipRows() const { return fChips; }  // song, wave, spectrum, stereo, levels
  const std::string& order() const { return fOrder; }
  void setOrder(const std::string& o);
  bool shows(char id) const;
  void show(char id, bool on);      // the last one stays
  bool grey(char id) const;         // drawn in black and white
  void setGrey(char id, bool on);
  float songWidth() const;          // what the song's length asks for, points
  void normalSizes();
  void moveTo(MapPane* p, SkPoint win);       // a picture is dragged: it changes places with the one under the pointer
  void splitFrom(MapPane* left);              // a drag of the line after this picture
  void splitBy(float d);
  void splitDone();
  bool splits() const { return fSplitL != nullptr; }

  bool trackSpec = true;            // the selected tracks over the master
  bool refLine = false;             // the reference song as a thin line (its switch is with the reference songs)
  void setRefLine(bool on);
  std::function<bool(MapSpectrum::Ref&)> refAsk;  // references.cpp: the reference's average, false = none loaded
  void refChanged();

  void playheadMoved() { if (!hidden()) fWaveV->playheadMoved(); }
  void pointerAt(SkPoint p, bool inside);  // window points: shows the rows of switches the pointer is near, hides the others
  void clearOfTab(float under);  // the Map's tab hangs this far into the Map: the row under it stands lower, or further in
  // the Map's switches and choices as text, kept with the app's settings
  std::string state() const;
  void applyState(const std::string& s);
  std::function<void(const std::string&)> onState;
  void keep() { if (onState) onState(state()); }
  float panelHeight = kNormalH, panelWidth = kNormalW;  // each kept for itself: a column is as wide as it was the last time
  void setPanelHeight(float h);
  void setPanelWidth(float w);
  float panelSize() const { return column() ? panelWidth : panelHeight; }
  std::function<void()> onSize;  // after a drag of its edge
  const std::vector<std::string>& watching() const { return fWatch; }  // the tracks whose sound its spectrum draws now
  void sync(bool keep);

 private:
  static int at(char id) { return (int)(std::string(kOrder).find(id)); }
  void place();            // the pictures' order, widths and lines
  void widths(float song);
  void setPanelSize(float v) { if (column()) setPanelWidth(v); else setPanelHeight(v); }
  SkRect edgeStrip(const SkRect& r, float w) const;  // along the edge towards the tracks, w points of it
  float stacked(int i) const;
  float least(int i) const;     // the smallest a picture gets along the Map
  void rowsClearOfTab();
  void laidOut() override;
  MenuItem pick(const char* label, int now, int n, std::function<const char*(int)> name, std::function<void(int)> set);
  void common(std::vector<MenuItem>& v, char id);  // the end of every picture's menu
  void songMenu(SkPoint at);
  void waveMenu(SkPoint at);
  void specMenu(SkPoint at);
  void stereoMenu(SkPoint at);
  void levelMenu(SkPoint at);
  void look();             // the spectrum's line or its scrolling picture
  ArrangeScreen* fS;
  std::vector<MapPane*> fPanes;     // as kOrder
  std::vector<MapChips*> fChips;
  ArrOverview* fSong = nullptr;
  MapWave* fWaveV = nullptr;
  MapSpectrum* fSpecV = nullptr;
  HistoryView* fSpecH = nullptr;
  MapStereo* fStereo = nullptr;
  MapLevels* fLevels = nullptr;
  MapCorner* fCorner = nullptr;
  std::vector<View*> fPics;         // the pictures themselves, which leave a point for the line after them
  std::vector<View*> fPicks;        // the drop-downs: their width follows their word
  std::vector<std::string> fWatch;
  std::string fOrder = kNormal;
  bool fOff[5] = {};
  // O, S, L: how many times their normal width; W, F: their shares of what is left
  // the first row beside each other, the second one under the other
  float fSize[2][5] = {{1, 1, 0.8f, 1, 1}, {1, 1, 1, 1, 1}};
  const float* sizes() const { return fSize[column() ? 1 : 0]; }
  float* sizes() { return fSize[column() ? 1 : 0]; }
  Glide fGrow;
  MapPane *fSplitL = nullptr, *fSplitR = nullptr;
  float fFrom[5] = {};
  float fUnderTab = 0;
  float fForW = 0, fSongW = 170;  // the Map's length the pictures were measured for, and what the song asked for then
  MapSide fSide = MapSide::Bottom;
  bool fResize = false, fEdgeHot = false, fWillHide = false;
  float fGrab0 = 0, fSize0 = 0;
};

}  // namespace fn::ui
