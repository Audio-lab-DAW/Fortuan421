// Fortuan Native (task NUI stage 9): the one panel engine every device and instrument is built by.
// Ilja's standard (9 Dec): picture left, parameters right; tabs on top for complex devices; presets always visible at the
// top left of the parameter side, next to the tabs. The frame (colour line, name, power, modulators with the Map icon,
// fold, remove) is the same for all. Values go out through DeviceHost; the song / engine side decides what they do.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/ui/materials.h"
#include "include/core/SkImage.h"
#include "core/ui/widgets.h"
#include "devices/catalog.h"
#include "devices/grid_view.h"
#include "devices/inst_pics.h"
#include "devices/pictures.h"

namespace fn::dev {

// a DeviceState::preset that names one of the user's own presets starts with this
inline const std::string kOwnPreset = "my:";

class DevicePanel;

// what the panels tell the rest of the app (all optional)
struct DeviceHost {
  std::function<void(const DeviceState&, const std::string& key)> changed;  // key: param, choice, "on" or "preset"
  std::function<void(const std::string& id)> remove;
  std::function<void(const std::string& id)> modulators;  // the Map button: open the device's modulators
  // a knob's lane and modulators: the hand takes a dial (0) or lets go (2); right click; what its dial draws
  std::function<void(const DeviceState&, const std::string& key, int phase)> touch;
  std::function<void(const DeviceState&, const std::string& key, SkPoint at)> knobMenu;
  std::function<void(int pitch, bool on)> hear;  // a click beside the grab points of a picture plays the instrument
  // the Sampler: the song's own audio to choose from, and "Load a file" (done gets the new audio's id)
  std::function<std::vector<std::pair<std::string, std::string>>()> samples;
  std::function<void(std::function<void(const std::string& id)> done)> loadSample;
  // the Sampler's Zones window; the editor of the song's own wavetables, and their names (number, name)
  std::function<void()> zones, tablesEditor;
  std::function<std::vector<std::pair<std::string, std::string>>()> tables;
  // the Grid: its big editor, and the part of the patch that shows (kept per track while the panels are made anew)
  std::function<void()> gridEditor;
  std::function<bool()> gridOpen;
  std::function<bool(SkRect&)> gridFrame;
  std::function<GridLook*()> gridLook;
  std::function<ui::DialLook(const std::string& id, const std::string& key)> look;
  std::function<void(const std::string& id, SkPoint at)> deviceMenu;  // right click on a device, window coordinates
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
  std::function<void(const DeviceState&)> openPlugin;       // a VST3 slot (s["key"], s["name"]): its own panel (stage 13)
};

// the picture on the left: draws the family picture; dragging moves the touch pair (x and y), numbers while dragging
class PictureView : public ui::View {
 public:
  PictureView(const DeviceDef& d, DeviceState& s, float w, float h);
  std::function<void(const std::string& key)> onTouch;
  SkPoint pressAt{0, 0};  // the last press, where a menu opens
  std::function<void(const std::string& key, int phase)> onHold;  // the hand takes a value (0) or lets go (2)
  std::function<void(int pitch, bool on)> onHear;
  std::function<void(int pad, bool mute, int clicks)> onPad;  // Drum kit: a press on a pad, or on its M
  // an instrument with its own picture: its grab points now, and what its buttons switched
  const InstPic* inst() const { return fInst; }
  std::vector<PicHandle> handles() const;
  PicUi& ui() { return fUi; }
  // Pro EQ: drag a band's dot (frequency, gain), wheel = its width, double-click empty space adds a bell, Alt-click removes
  int selBand = -1;
  std::function<void(int band, bool rebuild)> onBand;
  std::function<void()> onSteps;  // Arpeggiator: a step's bar (loudness) or its transpose under it was dragged
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  Cursor cursorAt(SkPoint, uint32_t) const override { return fDrag ? Cursor::Grabbing : fD.type == "eq" || fPair.x || fPair.y ? Cursor::Cross : Cursor::None; }
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void hoverChanged() override { if (!hovered() && !fDrag) { fHot.clear(); fUi.hover = -1; } invalidate(); }
  std::string describe() const override { return "picture " + fD.type; }
  TouchPair pair() const { return fPair; }
  const LiveLevels* live = nullptr;  // analysis devices: the track's live levels (owned by the panel)
  // instruments that move while they play: the notes since the last call (level: how loud the track is now)
  bool moves() const { return fInst && fInst->move; }
  void heard(const std::vector<NoteIn>& in, float level, bool stopped, const std::vector<float>* report);
  const Heard& playing() const { return fMove.notes; }
  bool moving() const { return fMove.on; }
  bool tick(double now) override;
  void invalidate() { fStill.stale = true; View::invalidate(); }  // the still picture too
  int movePaints = 0;                      // tests: how often each was drawn
  int stillPaints() const { return fPaints + fStill.paints; }

 private:
  const DeviceDef& fD;
  DeviceState& fS;
  TouchPair fPair;
  bool stepPointer(const PointerEvent& e, SkPoint p);
  void moveHeld(SkPoint p, float k);
  bool fPart = false;  // the held point changed a part of the instrument
  bool handlePointer(const PointerEvent& e, SkPoint p);
  void sent(const std::vector<std::string>& keys);
  const InstPic* fInst = nullptr;
  double tail() const;
  Moving fMove;
  StillCopy fStill;
  int fPaints = 0;
  PicUi fUi;
  std::string fHot;   // the grab point under the mouse
  PicHandle fHeld;    // the one in the hand, as it was at the press
  bool fPen = false, fHeard = false;
  int fHeardPitch = 36;
  int fStep = -1, fStepTr = 0;  // the step under the drag, its transpose when it began
  bool fTrans = false;
  bool fDrag = false;
  SkPoint fLast{0, 0};
};

// a small icon button (power, Map, fold, remove, preset arrows)
class IconButton : public ui::View {
 public:
  enum Icon { Power, Map, Fold, Close, Prev, Next, Plus, Picture, Sliders, Trash };
  IconButton(Icon i, std::function<void()> click, std::string tip);
  bool on = false;
  bool disc = false;  // task WLP: the side rail's round button face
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
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  std::string describe() const override { return "twin button"; }

 private:
  bool fStacked;
  IconButton *fVis, *fPar;
};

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
  // the dials' lane dots and modulation ranges. moving: only the ones that move, on the page that shows (while the song plays)
  void updateLooks(bool moving);
  uint64_t looksAsked = 0;
  PictureView* picture() const { return fPic; }
  GridView* grid() const { return fGrid; }                       // the Grid's patch in the picture (null: another device)
  void editGrid(const fm::Value& g, const std::string& key);     // from the patch here or in the big editor
  // stage 9b: the track's levels for analysis pictures (a meter in the picture + the picture drawn from them);
  // other families ignore it. Redraws the picture at most 30 times a second.
  bool wantsLive() const { return fD.family == Family::Analysis; }
  void setLive(float l, float r, float corr, const std::vector<int8_t>* scope);
  bool wantsNotes() const { return fPic && (fPic->moves() || fGrid) && !fFolded && !fPic->hidden(); }
  void heard(const std::vector<NoteIn>& in, float level, bool stopped, const std::vector<float>* report = nullptr);
  const LiveLevels& live() const { return fLive; }
  ui::MeterView* meter() const { return fMeter; }
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string describe() const override { return "device " + fD.type; }

 public:
  std::string presetText() const;

 private:
  void build();
  void buildGrid();
  void buildPen(View* row);  // Kick designer, Fractal: Pitch / Amp, Draw, Reset
  void buildPads(View* top);  // Drum kit: + Kick designer, Default kit; the selected pad's name
  void padsChanged(const std::string& key);
  void choiceMenu(const ChoiceDef* ch, SkPoint at);
  bool tableChoice(const std::string& k) const;        // a choice that also offers the song's own wavetables
  std::string tableId(const std::string& n) const;     // and what it is set to for table n
  void act(const ChoiceDef& ch);
  ui::Button *fPadName = nullptr, *fPadStack = nullptr;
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
  std::shared_ptr<int> fAlive = std::make_shared<int>(0);  // a file dialog can come back after the panel is gone
  void applyShown();
  float picWidth() const;
  GridView* fGrid = nullptr;
  ui::Label *fName = nullptr, *fPresetLabel = nullptr;
  IconButton* fPower = nullptr;
  PictureView* fPic = nullptr;
  ui::MeterView* fMeter = nullptr;
  LiveLevels fLive;
  double fLiveT = -1;
  std::vector<View*> fPages;
  std::vector<ui::Button*> fTabBtns;
  std::vector<std::pair<std::string, ui::Dial*>> fDials;
  std::vector<std::pair<std::string, ui::Button*>> fChoices;
  ui::Button *fKeyBtn = nullptr, *fPenReset = nullptr;
  void sidechainMenu();
  void buildEq(View* side);
  void eqBands();  // the band chips + the selected band's controls again
  void selectBand(int i);
  void eqLater();
  void wake(double now) override;
  bool fEqDirty = false;
  View* fEqBox = nullptr;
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

// a track's device chain: instrument first, then the effects, then "+ Add effect", in one scrolling row.
// Track tabs above the devices are off by default (Ilja).
class DeviceChain : public ui::View {
 public:
  explicit DeviceChain(DeviceHost* host);
  void setDevices(const std::vector<DeviceState>& list);
  std::vector<DevicePanel*> panels() const { return fPanels; }
  DevicePanel* panel(const std::string& id) const;
  bool showTrackTabs = false;

 private:
  DeviceHost* fHost;
  ui::ScrollView* fScroll;
  View* fRow;
  std::vector<DevicePanel*> fPanels;
};

// the Map icon (folded map) used by the modulator buttons, drawn in r
void drawMapIcon(SkCanvas* c, const SkRect& r, SkColor col, float stroke = 1.4f);

}  // namespace fn::dev
