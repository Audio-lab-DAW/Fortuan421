// Fortuan Native (task NUI stage 9): the one panel engine every device and instrument is built by.
// Ilja's standard (9 Dec): picture left, parameters right; tabs on top for complex devices; presets always visible at the
// top left of the parameter side, next to the tabs. The frame (colour line, name, power, modulators with the Map icon,
// fold, remove) is the same for all. Values go out through DeviceHost; the song / engine side decides what they do.
#pragma once
#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/ui/materials.h"
#include "core/ui/widgets.h"
#include "devices/catalog.h"
#include "devices/eq.h"
#include "devices/pictures.h"
#include "value.h"

namespace fn::dev {

// a DeviceState::preset that names one of the user's own presets starts with this
inline const std::string kOwnPreset = "my:";

class DevicePanel;
class DuckGraph;
class DeviceMods;
class PicControls;

// what the panels tell the rest of the app (all optional)
struct DeviceHost {
  std::function<void(const DeviceState&, const std::string& key)> changed;  // key: param, choice, "on" or "preset"
  std::function<void(const std::string& id)> remove;
  std::function<void(const std::string& id)> modulators;  // the Map button: open the device's modulators
  // a knob's lane and modulators: the hand takes a dial (0) or lets go (2); right click; what its dial draws
  std::function<void(const DeviceState&, const std::string& key, int phase)> touch;
  std::function<void(const DeviceState&, const std::string& key, SkPoint at)> knobMenu;
  std::function<ui::DialLook(const std::string& id, const std::string& key)> look;
  std::function<void(const std::string& id, SkPoint at)> deviceMenu;  // right click on a device, window coordinates
  std::function<void(const std::string& id)> change;       // the rail's Change button: try other devices in this place
  std::function<void(bool inst)> browse;                    // "+ Add effect" / instrument swap: open the browser
  std::function<std::string(const DeviceState&)> sidechainName;  // the name of the track s.keySrc
  std::function<std::vector<ui::MenuItem>(const DeviceState&, std::function<void(std::string trackId)> pick)> sidechainMenu;
  // the user's own presets of this kind of device
  std::function<std::vector<std::string>(const DeviceState&)> ownNames;
  std::function<void(const std::string& id, const std::string& name)> ownApply;
  std::function<void(const DeviceState&, const std::string& name)> ownSave;
  std::function<void(const DeviceState&, const std::string& from, const std::string& to)> ownRename;
  std::function<void(const DeviceState&, const std::string& name)> ownRemove;
  std::function<void(const std::string& title, const std::string& first, std::function<void(const std::string&)> done)> askName;
  std::function<DevicePanel*(const std::string& id)> panelOf;
  // Remote Controls: open or not and the page that shows (kept with the song, no undo step)
  std::function<std::pair<bool, int>(const std::string& id)> remotesView;
  std::function<void(const std::string& id, bool open, int page)> setRemotesView;
  // the device's own modulators (dev_mods.h): open or not and whose controls show (kept with the song, no undo step)
  std::function<std::pair<bool, std::string>(const std::string& id)> modsView;
  std::function<void(const std::string& id, bool open, const std::string& modId)> setModsView;
  // how the controls show while the parameters are hidden: "hover", "picture" or "" = as the device starts (kept with the song, no undo step)
  std::function<std::string(const std::string& id)> picView;
  std::function<void(const std::string& id, const std::string& mode)> setPicView;
  std::function<fm::Value()> modsTrack, modsTracks;         // the device's track, all tracks
  std::function<void(const fm::Value& mods)> setMods;       // the track's whole list changed
  std::function<void(const std::string& modId, SkRect from)> mapMod;  // the next knob clicked gets it; the same one again = stop
  std::function<double(double beat)> seconds;               // the song's seconds at a beat (a Vector Map runs by them)
  std::function<void()> addMacros;
  // a device in its own window over the arrangement: out of the panel, back, its window to the front
  std::function<void(const std::string& id)> floatDevice;
  std::function<void(const std::string& id)> unfloat;
  std::function<void(const std::string& id)> raiseFloat;
  std::function<bool(const std::string& id)> floating;
  std::function<void(const std::string& id)> openDuck;     // the Ducker's sidechain window
  std::function<std::pair<std::string, SkColor>(const std::string& trackId)> trackLook;  // name and colour ("" = the device's own track)
  std::function<void(const DeviceState&)> openPlugin;       // a VST3 slot (s["key"], s["name"]): its own panel (stage 13)
};

// the selected Pro EQ band's dials: "band.f", "band.g", "band.q", "band.dr", "band.th"
const ParamDef& eqBandParam(const std::string& key);
double eqBandValue(const Band& b, const std::string& key);

// the picture on the left: draws the family picture; dragging moves the touch pair (x and y), numbers while dragging
class PictureView : public ui::View {
 public:
  PictureView(const DeviceDef& d, DeviceState& s, float w, float h);
  std::function<void(const std::string& key)> onTouch;
  // Pro EQ (eq_panel.cpp): drag a dot (frequency, gain; every selected one moves along), Shift = add to the selection, a box
  // over empty space selects, wheel = width or slope, double-click = a new band or this one on / off, Alt-click removes
  // (Alt on empty space adds), right-click = the band's menu or the analyser's
  std::function<void(bool rebuild)> onBands;       // a band changed; rebuild: the controls beside it too
  std::function<void()> onSelect;                  // only the selection changed
  std::function<void(SkPoint at, int band, double hz, double db)> onEqMenu;
  EqGraph* eq() const { return fEq.get(); }
  DuckGraph* duck() const { return fDuck.get(); }
  void setDuck(int count, float key, float gain);  // a report of the Ducker
  // a report of the live spectrum (the EQ's picture then moves until it has fallen away)
  void setSpectrum(const std::vector<float>& post, const std::vector<float>& pre, const std::vector<float>& moves);
  bool tick(double now) override;
  int addBand(double hz, double db, std::string type = "");  // its number, -1 = there are 12 already
  std::function<void()> onSteps;  // Arpeggiator: a step's bar (loudness) or its transpose under it was dragged
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  Cursor cursorAt(SkPoint, uint32_t) const override { return fDrag ? Cursor::Grabbing : fD.type == "eq" || fPair.x || fPair.y ? Cursor::Cross : Cursor::None; }
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void hoverChanged() override;
  ~PictureView() override;
  std::string describe() const override { return "picture " + fD.type; }
  TouchPair pair() const { return fPair; }
  const LiveLevels* live = nullptr;  // analysis devices: the track's live levels (owned by the panel)

 private:
  const DeviceDef& fD;
  DeviceState& fS;
  TouchPair fPair;
  bool eqPointer(const PointerEvent& e, SkPoint p);
  std::unique_ptr<EqGraph> fEq;
  std::unique_ptr<DuckGraph> fDuck;
  std::vector<std::pair<double, double>> fEqFrom;  // the bands' frequency and gain when the drag began
  std::set<int> fEqBase;
  double fEqDrawn = -1, fSlope = 0;
  bool fBoxing = false, fMoved = false;
  bool stepPointer(const PointerEvent& e, SkPoint p);
  int fStep = -1, fStepTr = 0;  // the step under the drag, its transpose when it began
  bool fTrans = false;
  bool fDrag = false;
  SkPoint fLast{0, 0};
};

// a small icon button (power, Map, fold, remove, preset arrows)
class IconButton : public ui::View {
 public:
  enum Icon { Power, Map, Fold, Close, Prev, Next, Plus, Picture, Sliders, Trash, Pin, Mods, Change, Remotes };
  IconButton(Icon i, std::function<void()> click, std::string tip);
  bool on = false;
  bool disc = false;  // task WLP: the side rail's round button face
  int count = 0;      // a small number at its corner
  SkColor lit = 0;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string describe() const override { return tip; }
  std::function<void()> onClick;

 private:
  Icon fIcon;
  bool fDown = false;
};

// One button in two halves: left = show / hide the picture, right = show / hide the parameters. A dimmed half is hidden.
class TwinButton : public ui::View {
 public:
  static constexpr float kHalf = 23, kH = 22;
  TwinButton(bool stacked, std::function<void()> visual, std::function<void()> params);
  void setShown(bool visual, bool params);
  std::function<void(SkPoint at)> onMenu;  // right click on either half, window coordinates
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  std::string describe() const override { return "twin button"; }

 private:
  bool fStacked;
  IconButton *fVis, *fPar;
};

// the device's Gain at its right edge: -24 to +24 dB after the device; double-click = 0 dB, wheel = half a dB
class GainFader : public ui::ValueView {
 public:
  GainFader();
  double db() const { return fV * 48 - 24; }
  void setDb(double db) { setValue((float)((db + 24) / 48)); }
  bool held() const { return fDragging; }
  std::string describe() const override { return "device gain"; }
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void hoverChanged() override { invalidate(); }
  void valueChanged() override { invalidate(); }
};

constexpr float kRemotesW = 262;  // the Remote Controls, in the picture's place

// the preset name: click = the preset menu, scroll = step through the presets
class PresetButton : public ui::Button {
 public:
  using ui::Button::Button;
  std::function<void(int)> onStep;
  std::function<void(int)> onGroup;  // task WLP: left / right = previous / next preset group
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
 private:
  float fAcc = 0;
};

class DevicePanel : public ui::View {
 public:
  DevicePanel(const DeviceDef& d, DeviceState s, DeviceHost* host);
  const DeviceDef& def() const { return fD; }
  const DeviceState& state() const { return fS; }
  void setState(const DeviceState& s);  // from outside (undo, automation): refreshes every control
  void setValue(const std::string& k, double v);
  void applyPreset(int i);  // the device's own list first, then the user's own presets
  int presetCount() const { return (int)(fD.presets.size() + ownNames().size()); }
  std::vector<ui::MenuItem> presetMenu();
  void stepPreset(int d);  // the preset wheel / arrows: next (+1) or previous (-1), wrapping
  void stepGroup(int d);   // task WLP: the first preset of the next (+1) or previous (-1) group
  void selectTab(int i);
  int tab() const { return fTab; }
  int band() const { return fBand; }
  int tabCount() const { return (int)fPages.size(); }
  // Hover reveal or On the picture (pic_controls.h), picked with a right click on the twin button
  PicControls* picControls() const { return fCtl; }
  std::vector<ui::MenuItem> pictureMenu();
  void setPicMode(const std::string& mode);
  void hoverWithin(bool in) override;
  void setFolded(bool f);  // both halves hidden: only the side rail with the title shows
  bool folded() const { return fFolded; }
  // the twin button (left of the presets, split in half over the border between picture and parameters) hides the
  // picture or the parameters; both hidden = folded, with the twin button in the side rail
  void showVisual(bool on);
  void showParams(bool on);
  bool visualShown() const { return fShowVis; }
  bool paramsShown() const { return fShowPar; }
  ui::Dial* dial(const std::string& k) const;
  void eachDial(const std::function<void(const std::string& key, const ui::Dial*)>& f) const;  // the ones that show
  GainFader* gain() const { return fGain; }  // null: a MIDI device, it has no sound of its own
  // the dials' lane dots and modulation ranges. moving: only the ones that move, on the page that shows (while the song plays)
  void updateLooks(bool moving);
  uint64_t looksAsked = 0;
  PictureView* picture() const { return fPic; }
  // Remote Controls (remotes.cpp): 8 dials in the picture's place, each turns a parameter of this device that you pick
  void showRemotes(bool on);
  bool remotesOpen() const { return fRcOpen; }
  int remotePage() const { return fRcPage; }
  void setRemotePage(int i);
  std::vector<RemotePage> remotes() const { return fS.rc.empty() ? fRcFirst : fS.rc; }
  ui::Dial* remoteDial(int slot) const;  // null = a free one
  void mapRemote(int slot);              // the next dial clicked in this device goes there; the same slot again or -1 = stop
  int mappingRemote() const { return fRcMap; }
  View* remotesView() const { return fRc; }
  const View* tabsBar() const { return fTabsBar; }
  // the modulators inside the device, between the rail and the picture (null: nobody to keep them)
  void showMods(bool on);
  bool modsOpen() const { return fModsOpen; }
  DeviceMods* modsColumn() const { return fMods; }
  void syncMods();
  void setBeat(double beat);  // the song's place: the waves move with it
  // stage 9b: the track's levels for analysis pictures (a meter in the picture + the picture drawn from them);
  // other families ignore it. Redraws the picture at most 30 times a second.
  bool wantsLive() const { return fD.family == Family::Analysis; }
  void setLive(float l, float r, float corr, const std::vector<int8_t>* scope);
  const LiveLevels& live() const { return fLive; }
  // the Pro EQ's live spectrum: what to ask 421Thalamus for ("" = nothing, "post", "prepost")
  std::string wantsSpectrum() const;
  ui::MeterView* meter() const { return fMeter; }
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string describe() const override { return "device " + fD.type; }

 public:
  std::string presetText() const;

 private:
  friend class PicControls;
  PicControls* fCtl = nullptr;
  void build();
  void sync();
  void emit(const std::string& k);
  std::vector<std::string> ownNames() const;
  int presetIndex() const;  // which preset shows, -1 = own settings
  std::string presetFolder(int i) const;
  void ownSave(const std::string& name);
  void ownRename(const std::string& name);
  std::string fOwnLast;     // the own preset this device came from, also after a dial was turned ("Save changes to")
  const DeviceDef& fD;
  DeviceState fS;
  DeviceHost* fHost;
  View *fBody = nullptr, *fTabsBar = nullptr, *fSide = nullptr;
  TwinButton *fTwin = nullptr, *fRailTwin = nullptr;  // on the border; in the rail while folded
  View* fTopRow = nullptr;
  bool fShowVis = true, fShowPar = true;
  void applyShown();
  ui::Label *fName = nullptr, *fPresetLabel = nullptr;
  IconButton* fPower = nullptr;
  GainFader* fGain = nullptr;
  PictureView* fPic = nullptr;
  ui::MeterView* fMeter = nullptr;
  LiveLevels fLive;
  double fLiveT = -1;
  std::vector<View*> fPages;
  std::vector<ui::Button*> fTabBtns;
  std::vector<std::pair<std::string, ui::Dial*>> fDials;
  std::vector<std::pair<std::string, ui::Button*>> fChoices;
  ui::Button* fKeyBtn = nullptr;
  void sidechainMenu(const SkPoint* at = nullptr);  // null = under its button
  // Pro EQ (eq_panel.cpp)
  void buildEq(View* side);
  void eqBands();  // the band chips + the controls of what is selected again
  void eqLater();
  void eqEdit(const std::function<void(Band&)>& f);  // every selected band
  void eqRemove();
  void eqBandMenu(int band, SkPoint at);
  void eqGraphMenu(SkPoint at, double hz, double db);
  void eqDisplayMenu();
  std::vector<ui::MenuItem> eqDisplayItems();
  ui::Button *fEqDisplay = nullptr, *fEqOn = nullptr;
  void wake(double now) override;
  bool fEqDirty = false;
  // Remote Controls
  class RemoteMap;
  void buildRemotes();
  void remotesLater() { fRcDirty = true; wakeAt(now()); }
  void syncRemotes();
  void editRemotes(const std::function<void(std::vector<RemotePage>&)>& f);
  void remoteMenu(int slot, SkPoint at);
  void remotePageMenu(int page, SkPoint at);
  View* fRc = nullptr;
  IconButton* fRcBtn = nullptr;
  RemoteMap* fRcOver = nullptr;
  std::vector<RemotePage> fRcFirst;             // what it starts with: the device's first dials
  std::array<ui::Dial*, 8> fRcDials{};
  int fRcPage = 0, fRcMap = -1;
  bool fRcOpen = false, fRcDirty = false;
  View* fEqBox = nullptr;
  DeviceMods* fMods = nullptr;
  IconButton* fModsBtn = nullptr;
  bool fModsOpen = false;
  int fBand = 0;
  int fTab = 0;
  bool fFolded = false, fSyncing = false;
};

// task WLP: the arrow between two devices, and the "+ Add effect" slot that ends the chain (web look)
class ChainArrow : public ui::View {
 public:
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool hitSelf(SkPoint) const override { return false; }
};
class AddSlot : public ui::View {
 public:
  explicit AddSlot(std::function<void()> click);
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  ui::Button* button() const { return fBtn; }
 private:
  ui::Button* fBtn;
};

// stands in the chain for a device that shows in its own window
class PinnedCard : public ui::View {
 public:
  PinnedCard(const DeviceDef& d, DeviceState s, DeviceHost* host);
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string describe() const override { return "pinned " + fD.type; }
 private:
  const DeviceDef& fD;
  std::string fId;
  DeviceHost* fHost;
};

// the window of a pinned device: a title row to move it by, the device under it
class FloatWindow : public ui::View {
 public:
  FloatWindow(const DeviceDef& d, DeviceState s, DeviceHost* host, std::string key);
  void setTrack(const std::string& name, SkColor col);
  DevicePanel* panel() const { return fPanel; }
  void flash();
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  void paintOver(SkCanvas* c, const ui::Ctx& x) override;
  void wake(double now) override;
  std::string describe() const override { return winId; }
 private:
  std::string fTrackName;
  ui::Label* fTrack = nullptr;
  SkColor fCol = 0xff888888;
  bool fFlash = false;
  double fFlashEnd = -1;
  DevicePanel* fPanel;
};

// a track's device chain: instrument first, then the effects, then "+ Add effect", in one scrolling row.
// Track tabs above the devices are off by default (Ilja).
class DeviceChain : public ui::View {
 public:
  explicit DeviceChain(DeviceHost* host);
  void setDevices(const std::vector<DeviceState>& list);
  std::vector<DevicePanel*> panels() const { return fPanels; }
  DevicePanel* panel(const std::string& id) const;
  bool showTrackTabs = false;
  View* front() const { return fFront; }  // before the first device, scrolls along (hidden while empty)

 private:
  DeviceHost* fHost;
  ui::ScrollView* fScroll;
  View *fRow, *fFront;
  std::vector<DevicePanel*> fPanels;
};

// the Map icon (folded map) used by the modulator buttons, drawn in r
void drawMapIcon(SkCanvas* c, const SkRect& r, SkColor col, float stroke = 1.4f);

}  // namespace fn::dev
