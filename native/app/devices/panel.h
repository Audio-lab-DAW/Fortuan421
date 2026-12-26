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
#include "include/core/SkImage.h"
#include "include/core/SkPath.h"
#include "core/ui/widgets.h"
#include "devices/catalog.h"
#include "devices/corner.h"
#include "devices/eq.h"
#include "devices/grid_view.h"
#include "devices/inst_pics.h"
#include "devices/pictures.h"
#include "devices/train.h"
#include "song/measure.h"
#include "value.h"

namespace fn::song { struct PartAt; }
namespace fn::dev {

// a DeviceState::preset that names one of the user's own presets starts with this
inline const std::string kOwnPreset = "my:";

class DevicePanel;
class DuckGraph;
class DeviceMods;
class TrainBox;
class PicControls;

// the presets of a device by group, as the preset wheel shows them: names, and their places in the device's list
struct PresetGroup {
  std::string name;
  std::vector<std::string> names;
  std::vector<int> at;
};

// what the panels tell the rest of the app (all optional)
struct DeviceHost {
  std::function<void(const DeviceState&, const std::string& key)> changed;  // key: param, choice, "on" or "preset"
  std::function<void(const std::string& id)> remove;
  std::function<std::string(const std::string& id)> delay;  // "Limiter: 3.0 ms delay (144 samples)"; "" = not known. Asks for it, too
  // an effect is dragged by its name: 1 it moves (window point), 2 let go, 3 given up; copy = Alt or Shift
  std::function<void(const std::string& id, int phase, SkPoint win, bool copy)> drag;
  // devices picked in the chain (Cmd or Ctrl + click: one more or less, Shift + click: up to there), and their groups
  std::function<void(const std::string& id, uint32_t mods)> pick;
  std::function<bool(const std::string& id)> picked;
  std::function<void(const std::string& group, uint32_t mods)> pickGroup;
  std::function<void(const std::string& group, int phase, SkPoint win, bool copy)> dragGroup;
  std::function<void(const std::string& group)> foldGroup, switchGroup, saveGroup;
  std::function<void(const std::string& group, SkPoint at)> groupMenu;
  std::function<void(SkPoint at)> sketchMenu;  // a right-click on "+ Add effect": choose its drawing (sketch_picker.h)
  std::function<void(const std::string& id)> modulators;  // the Map button: open the device's modulators
  // a knob's lane and modulators: the hand takes a dial (0) or lets go (2); right click; what its dial draws
  std::function<void(const DeviceState&, const std::string& key, int phase)> touch;
  std::function<void(const DeviceState&, const std::string& key, SkPoint at)> knobMenu;
  std::function<const VoiceLive*(const DeviceState&)> voice;  // an instrument that can listen to the microphone; null = none
  std::function<void(const DeviceState&, VoiceAsk, SkPoint at)> voiceAsk;  // its buttons; at = where a menu opens
  std::function<void(int pitch, bool on)> hear;  // a click beside the grab points of a picture plays the instrument
  // similar sounds: a swap button of an instrument (what: "pad:<i>", "padmenu:<i>", "inst", "menu"; at = window point)
  std::function<void(const std::string& what, int dir, SkPoint at)> similar;
  // the Sampler: the song's own audio to choose from, and "Load a file" (done gets the new audio's id)
  std::function<std::vector<std::pair<std::string, std::string>>()> samples;
  std::function<void(std::function<void(const std::string& id)> done)> loadSample;
  std::function<void(std::function<void(const std::string& sheet)> done)> loadPicture;  // Canvas: a photo from a file, as its sheet (canvas_paper.h)
  // Cortex: its Train page, the models made there (id, name), and one of them for the choice `key` ("ma".."md")
  std::function<const TrainLive*()> train;
  std::function<void(const DeviceState&, TrainAsk, const std::string& text)> trainAsk;
  std::function<std::vector<std::pair<std::string, std::string>>()> models;
  std::function<void(const DeviceState&, const std::string& key, const std::string& id)> useModel;
  // the Sampler's Zones window; the editor of the song's own wavetables, and their names (number, name)
  std::function<void()> zones, tablesEditor;
  std::function<void(const std::string& id)> rackWindow;  // the Rack window of this Rack
  std::function<std::vector<std::pair<std::string, std::string>>()> tables;
  // Ballistic's casts (cast.h): the song's, the newest last (number, name); what the list asks for oscillator osc:
  // "own:<number>" = one of the app's own, "audio:<id>" = one from the song's audio, "file" = from a file, "blend" and "edit" = their windows; is one being made?
  std::function<std::vector<std::pair<std::string, std::string>>()> casts;
  std::function<void(const DeviceState&, int osc, const std::string& what)> castAsk;
  std::function<bool(const std::string& what)> castCan;
  std::function<bool(int osc)> castBusy;
  // the Grid: its big editor, and the part of the patch that shows (kept per track while the panels are made anew)
  bool placed = false;                      // an instrument inside another one: nothing to switch off, remove or map there
  std::function<void(int place)> openPlace;  // Electrum: the window of the instrument in A (0) or B (1) (melt_places.h)
  std::function<void()> gridEditor;
  std::function<bool()> gridOpen;
  std::function<bool(SkRect&)> gridFrame;
  std::function<GridLook*()> gridLook;
  std::function<ui::DialLook(const std::string& id, const std::string& key)> look;
  // a modulator's own dials (song/mod_dials.h ids): the same three
  std::function<ui::DialLook(const std::string& pid)> modLook;
  std::function<int(const std::string& pid, double n, int phase)> modTouch;
  std::function<void(const std::string& mod)> modNotes;                     // its drops as notes (Weather)
  std::function<void(const char* label, const std::function<fm::Value(const fm::Value& tracks, int track)>& f)> modTrack;  // the whole track in one step (Morph pad)
  std::function<bool(const std::vector<std::string>& pids)> modPull;  // several of them in one hand
  std::function<void(const std::string& pid, SkPoint at, std::vector<ui::MenuItem> more)> modMenu;
  std::function<void(const std::string& id, SkPoint at)> deviceMenu;  // right click on a device, window coordinates
  std::function<void(const std::string& id)> change;       // the rail's Change button: try other devices in this place
  std::function<std::vector<ui::MenuItem>(const std::string& id)> modeItems;  // a merged device's modes (family.h)
  std::function<void(const std::string& id)> fair;           // Alt + click on an effect's on/off: fair compare
  std::function<void(const std::string& id, std::function<void(bool ok, double db)> done)> match;  // how much louder this effect makes the sound
  std::function<void(DevicePanel& p, SkRect corner)> openCorner;  // the card of the corner's numbers
  std::function<void(const std::string& id)> cornerSync;          // that device changed: the open card follows
  std::function<void(const std::string& id)> difference;     // hear only what this effect changes, or the song again (difference.cpp)
  std::function<bool(const std::string& id)> differs;        // is it this one that is heard so?
  std::function<void(bool inst)> browse;                    // "+ Add effect" / instrument swap: open the browser
  // a "+" between two devices: choose a device for this place. note = a note effect (before the instrument); before = the
  // effect it comes in front of, "" = the end of its part of the chain; plug = only the plug-ins show
  std::function<void(bool note, const std::string& before, bool plug)> insertAt;
  std::function<bool()> plugEffects;  // this computer has effect plug-ins
  std::function<std::string(const DeviceState&)> sidechainName;  // the name of the track s.keySrc
  std::function<std::vector<ui::MenuItem>(const DeviceState&, std::function<void(std::string trackId)> pick)> sidechainMenu;
  // a choice that names the track whose notes a device follows (trackChoice): the tracks that play notes; own = its own track too
  std::function<std::vector<ui::MenuItem>(const std::string& current, bool own, std::function<void(std::string trackId)> pick)> noteTracks;
  // the Volume Shaper (vol_shape.h): the track its curve should start from, by its notes or by its hits: the one it has if
  // that works, else a likely one ("" = none); the notes a track plays, with their names; where in the song they start
  std::function<std::string(const DeviceState&, bool notes)> triggerTrack;
  std::function<std::vector<std::pair<int, std::string>>(const std::string& trackId)> trackNotes;
  std::function<const std::vector<double>&(const DeviceState&)> starts;
  // the user's own presets of this kind of device
  std::function<std::vector<std::string>(const DeviceState&)> ownNames;
  std::function<void(const std::string& id, const std::string& name)> ownApply;
  std::function<void(const DeviceState&, const std::string& name)> ownSave;
  std::function<void(const DeviceState&, const std::string& from, const std::string& to)> ownRename;
  std::function<void(const DeviceState&, const std::string& name)> ownRemove;
  std::function<void(const std::string& title, const std::string& first, std::function<void(const std::string&)> done)> askName;
  std::function<DevicePanel*(const std::string& id)> panelOf;
  // the preset wheel: the track it stands on, the device as the song holds it, and that put back
  std::function<std::string()> trackId;
  std::function<fm::Value(const std::string& id)> deviceValue;
  std::function<void(const std::string& id, const fm::Value& v, const std::string& preset)> putDevice;
  // one undo step per visit: 0 it opens, 1 before a preset is loaded, 2 after it, 3 take them back (false = not possible)
  std::function<bool(int phase)> presetStep;
  std::shared_ptr<int> life = std::make_shared<int>(0);  // gone with the host
  // Remote Controls: open or not and the page that shows (kept with the song, no undo step)
  std::function<std::pair<bool, int>(const std::string& id)> remotesView;
  std::function<void(const std::string& id, bool open, int page)> setRemotesView;
  // the device's own modulators (dev_mods.h): open or not and whose controls show (kept with the song, no undo step)
  std::function<std::pair<bool, std::string>(const std::string& id)> modsView;
  std::function<void(const std::string& id, bool open, const std::string& modId)> setModsView;
  // how the controls show while the parameters are hidden: "hover", "picture" or "" = as the device starts (kept with the song, no undo step)
  std::function<std::string(const std::string& id)> picView;
  std::function<void(const std::string& id, const std::string& mode)> setPicView;
  // which halves show and how it was before it was folded (kept with the song, no undo step); 0 = nothing was kept, -1 = not known here
  std::function<int(const std::string& id)> shownView;
  std::function<void(const std::string& id, int bits)> setShownView;
  // folds the device to its side strip or opens it; all = the whole chain with it. Without it the panel folds alone
  std::function<void(const std::string& id, bool fold, bool all)> foldDevice;
  std::function<fm::Value()> modsTrack, modsTracks;         // the device's track, all tracks
  std::function<void(const fm::Value& mods)> setMods;       // the track's whole list changed
  std::function<void(const std::string& modId, SkRect from)> mapMod;  // the next knob clicked gets it; the same one again = stop
  std::function<bool(song::PartAt& at)> partAt;             // the round of the part this track plays now (song/knobs.h)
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
  std::function<void(const DeviceState&)> openPluginWindow;  // and the plug-in's own window (a second time: it closes)
  std::function<bool(const DeviceState&)> pluginWindowOpen;  // is it open now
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
  // (Alt on empty space adds), right-click = the band's menu or the analyser's. A press on the curve or on a marked hump of the
  // spectrum makes a band and the same drag sets it; Ctrl / Cmd + drag = the width
  std::function<void(bool rebuild)> onBands;       // a band changed; rebuild: the controls beside it too
  std::function<void()> onSelect;                  // only the selection changed
  std::function<void(SkPoint at, int band, double hz, double db)> onEqMenu;
  EqGraph* eq() const { return fEq.get(); }
  DuckGraph* duck() const { return fDuck.get(); }
  void setDuck(int count, float key, float gain);  // a report of the Ducker
  // a report of the live spectrum (the EQ's picture then moves until it has fallen away)
  void setSpectrum(const std::vector<float>& post, const std::vector<float>& pre, const std::vector<float>& moves);
  void measured();  // a measuring device: its gauge has something new (gauge.h)
  bool tick(double now) override;
  int addBand(double hz, double db, std::string type = "", double q = 0);  // its number, -1 = there are 12 already
  SkPoint pressAt{0, 0};  // the last press, where a menu opens
  std::function<void(SkPoint at)> onTools;  // a right-click on a picture with tools: their names as a menu, window coordinates
  std::function<void(const std::string& key, int phase)> onHold;  // the hand takes a value (0) or lets go (2)
  std::function<void(int pitch, bool on)> onHear;
  std::function<void(int pad, bool mute, int clicks)> onPad;  // Drum kit: a press on a pad, or on its M
  // Drum kit, similar sounds: the pad's swap box was pressed (dir +1, its left arrow or with Shift -1), or the pad was right-clicked (dir 0)
  std::function<void(int pad, int dir, SkPoint at)> onPadSwap;
  std::string hintAt(SkPoint local) const override;  // the Drum kit's pads say what a press does
  // an instrument with its own picture: its grab points now, and what its buttons switched
  const InstPic* inst() const { return fInst; }
  std::vector<PicHandle> handles() const;
  PicUi& ui() { return fUi; }
  std::function<void()> onSteps;  // Arpeggiator: a step's bar (loudness) or its transpose under it was dragged
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  Cursor cursorAt(SkPoint p, uint32_t) const override { return slidesAt(p) || (fDrag && fHeld.look == PicHandle::Thumb) ? Cursor::SizeH : fUi.draw && !fDrag ? Cursor::Cross : fDrag ? Cursor::Grabbing : turnsAt(p) ? Cursor::Grab : fD.type == "eq" || fPair.x || fPair.y ? Cursor::Cross : Cursor::None; }
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void hoverChanged() override;
  ~PictureView() override;
  std::string describe() const override { return "picture " + fD.type; }
  TouchPair pair() const { return fPair; }
  std::function<const VoiceLive*()> voice;
  // instruments that move while they play: the notes since the last call (level: how loud the track is now)
  bool moves() const { return fInst && fInst->move; }
  void heard(const std::vector<NoteIn>& in, float level, bool stopped, const std::vector<float>* report);
  const Heard& playing() const { return fMove.notes; }
  bool moving() const { return fMove.on; }
  bool moveTick(double now);  // the instruments' part of tick()
  void invalidate() { fStill.stale = true; View::invalidate(); }  // the still picture too
  std::string from;                        // the name of the track the device listens to, for the picture's words
  void setClock(const PicClock& at);       // the song moved: only the strip its mark leaves and the one it reaches are drawn
  void told(const std::vector<float>& report);  // the effect's own report (InstPic::told): it moves while they come
  void runs(double beat);                  // the same for a picture that moves with the song (InstPic::song)
  double place() const { return fPlace; }  // -1 = no mark
  int movePaints = 0;                      // tests: how often each was drawn
  int stillPaints() const { return fPaints + fStill.paints; }

 private:
  const DeviceDef& fD;
  DeviceState& fS;
  TouchPair fPair;
  bool eqPointer(const PointerEvent& e, SkPoint p);
  std::unique_ptr<EqGraph> fEq;
  std::unique_ptr<DuckGraph> fDuck;
  std::vector<std::pair<double, double>> fEqFrom;  // the bands' frequency and gain when the drag began
  std::vector<double> fEqQ;                        // and their width
  bool fEqNew = false;                             // a press on the curve or a hump: the band is made when the pointer moves
  double fEqNewHz = 0, fEqNewQ = 0;
  std::set<int> fEqBase;
  double fEqDrawn = -1, fSlope = 0;
  bool fBoxing = false, fMoved = false;
  bool stepPointer(const PointerEvent& e, SkPoint p);
  bool gaugeTick(double now);
  uint64_t fSeen = 0;  // the gauge's reading that is drawn
  void moveHeld(SkPoint p, float k);
  bool fPart = false;  // the held point changed a part of the instrument
  bool handlePointer(const PointerEvent& e, SkPoint p);
  void sent(const std::vector<std::string>& keys);
  const InstPic* fInst = nullptr;
  double tail() const;
  const char* slidesAt(SkPoint p) const;  // a drag there slides a value
  const char* turnsAt(SkPoint p) const;  // a drag there turns the picture itself
  Moving fMove;
  StillCopy fStill;
  int fPaints = 0;
  double fToldAt = -1;  // when a report last had something to show
  double fPlace = -1, fRan = -1, fRanAt = -1;  // fRan: the song's place at the last runs(), and when that was
  PicUi fUi;
  std::string fHot;   // the grab point under the mouse
  PicHandle fHeld;    // the one in the hand, as it was at the press
  bool fPen = false, fPaper = false, fHeard = false;  // fPaper: a stroke on Canvas's sheet
  int fHeardPitch = 36;
  int fStep = -1, fStepTr = 0;  // the step under the drag, its transpose when it began
  bool fTrans = false;
  bool fDrag = false;
  SkPoint fLast{0, 0};
};

// a small icon button (power, Map, fold, remove, preset arrows)
class IconButton : public ui::View {
 public:
  enum Icon { Power, Map, Fold, Close, Prev, Next, Plus, Picture, Sliders, Trash, Pin, Mods, Change, Remotes, Similar, Save, Difference };
  IconButton(Icon i, std::function<void()> click, std::string tip);
  bool on = false;
  bool shift = false;  // Shift was down at the click
  bool steps = false;  // a small arrow on either side of the sign (Similar): the left one goes back. See dir
  int dir = 1;         // with steps: -1 = the left arrow, or a click with Shift
  bool disc = false;  // task WLP: the side rail's round button face
  int count = 0;      // a small number at its corner
  const char* word = nullptr;  // a small word under the icon ("Map")
  SkColor lit = 0;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string describe() const override { return tip; }
  std::function<void()> onClick;
  std::function<void()> onAlt;  // Alt + click (none: the same as a click)
  std::function<void()> onRight;  // right click (none: nothing)

 private:
  Icon fIcon;
  bool fDown = false;
  int fPart = 0;       // with steps: the arrow under the pointer, -1 or 1; 0 = the sign
};

// One button in two halves: left = show / hide the picture, right = show / hide the parameters. A dimmed half is hidden.
class TwinButton : public ui::View {
 public:
  static constexpr float kHalf = 23, kH = 28, kRailH = 22;  // kH: as high as the preset box with its arrows beside it, on the same lines (Ilja, 24 Dec 2026)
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

constexpr float kRemotesW = 262;  // the Remote Controls, in the picture's place

// the preset name: click = the preset wheel, right click = the list, scroll = step through the presets
class PresetButton : public ui::Button {
 public:
  using ui::Button::Button;
  std::function<void(int)> onStep;
  std::function<void(Key)> onArrow;  // the arrow keys open the wheel and turn it
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
 private:
  float fAcc = 0;
};

// A device held by its name: a click picks it, held and moved it is dragged. A press on one that is picked already keeps the
// others until it is let go in its place, so that they can be dragged together.
struct RailGrab {
  bool held = false, moving = false, late = false;
  SkPoint at{0, 0};
  bool pointer(const PointerEvent& e, bool on, bool picked, const std::function<void(uint32_t mods)>& pick,
               const std::function<void(int phase, SkPoint win, bool copy)>& drag);
};

class DevicePanel : public ui::View {
 public:
  static inline SkSize bigEq{900, 380};  // the Pro EQ's graph in its own window; the dock fits it to the app window before it opens one
  static SkSize bigEqWindow();          // that window's size, about
  DevicePanel(const DeviceDef& d, DeviceState s, DeviceHost* host);
  const DeviceDef& def() const { return fD; }
  const DeviceState& state() const { return fS; }
  DeviceHost* host() const { return fHost; }
  void setState(const DeviceState& s);  // from outside (undo, automation): refreshes every control
  void setValue(const std::string& k, double v);
  // note lengths on ms and Hz dials (note_lengths.h), in beats; from the dial's right-click menu
  void setNote(const std::string& k, double beats);
  void freeNote(const std::string& k);            // stop following the tempo, the number stays
  double noteHeld(const std::string& k) const;    // 0 = none
  std::string valueText(const ParamDef& q, float t) const;  // "1/8D" while held, else the number
  void setBand(const std::string& k, double v);   // a dial of the Pro EQ's picked band ("band.f")
  void applyPreset(int i);  // the device's own list first, then the user's own presets
  void showPad(int pad);    // Drum kit: the dials show this pad (the song has it as the selected one already)
  int presetCount() const { return (int)(fD.presets.size() + ownNames().size()); }
  std::vector<ui::MenuItem> presetMenu();
  std::vector<ui::MenuItem> ownMenu();  // its lower part: save, rename and delete own presets
  std::vector<PresetGroup> presetGroups() const;
  int presetIndex() const;  // which preset shows, -1 = own settings
  std::vector<std::string> ownNames() const;
  bool fromOwn() const;     // it came from one of the user's own presets
  void askSave();           // "Save as my preset..."
  void openPresets(SkRect box);  // the preset wheel over `box` (window points)
  void putBack(const DeviceState& s) { setState(s); emit("preset"); }
  void stepPreset(int d);  // the preset wheel / arrows: next (+1) or previous (-1), wrapping
  void selectTab(int i);
  int tab() const { return fTab; }
  int band() const { return fBand; }
  int tabCount() const { return (int)fPages.size(); }
  // Hover reveal or On the picture (pic_controls.h), picked with a right click on the twin button
  PicControls* picControls() const { return fCtl; }
  std::vector<ui::MenuItem> pictureMenu();
  void setPicMode(const std::string& mode);
  void hoverWithin(bool in) override;
  void setFolded(bool f);  // both halves hidden: only the side rail with the title shows. Opened again, it shows what it showed before
  bool folded() const { return !fShowVis && !fShowPar; }
  bool sliding() const { return fMotion != Still; }  // on its way to another width
  void setPicked(bool on);  // its side rail stands on a tint of the accent
  bool picked() const;
  // the twin button (left of the presets, split in half over the border between picture and parameters) hides the
  // picture or the parameters; both hidden = folded, with the twin button in the side rail
  void showVisual(bool on);
  void showParams(bool on);
  bool visualShown() const { return fShowVis; }
  bool paramsShown() const { return fShowPar; }
  ui::Dial* dial(const std::string& k) const;
  ui::Slider* slider(const std::string& k) const;  // the parameter's one-line slider, where the layout chose one
  void eachDial(const std::function<void(const std::string& key, const ui::View*)>& f) const;  // the ones that show
  // the Gain and the Mix in its corner (corner.h); null: a MIDI device, it has no sound of its own
  DeviceCorner* corner() const { return fCorner; }
  CornerValue* gain() const;
  void openCorner();                                // the card of their right click
  void setCommon(const std::string& k, double v);   // Gain, Mix, the cuts, Works on: the app's own, so the preset keeps its name
  void cornerBack();                                // all of them as they were, one undo step
  void matchLevel();
  void matched(bool ok, double db, double was);     // it made the sound db louder with its Gain at `was`
  bool matching() const { return fMatching; }
  void setLevel(const LevelNow& l);                 // what the engine measures at it now
  const LevelNow& levelNow() const { return fLevelNow; }
  // the dials' lane dots and modulation ranges. moving: only the ones that move, on the page that shows (while the song plays)
  void setDifference(bool on);  // its Difference button is lit
  void updateLooks(bool moving);
  bool modsMove() const { return fModsMove; }  // after updateLooks: a shown dial has a modulator whose place can be drawn
  uint64_t looksAsked = 0;
  PictureView* picture() const { return fPic; }
  void canvasPut(const char* key, const std::string& text);  // Canvas: another sheet ("pic") or the sound in it ("buf"), one undo step
  void runTool(const std::string& id);  // the picture's tools (InstPic::tools): the buttons beside it and its right-click menu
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
  GridView* grid() const { return fGrid; }                       // the Grid's patch in the picture (null: another device)
  void editGrid(const fm::Value& g, const std::string& key);     // from the patch here or in the big editor
  void editPlace(int place, const DeviceState& in, const std::string& key);  // Electrum: the instrument in A or B, from its window ("cut", "preset")
  void placeMenu(int place, bool presets, SkPoint at);           // Electrum: the instruments that can stand there, or their presets
  const View* tabsBar() const { return fTabsBar; }
  // the modulators inside the device, between the rail and the picture (null: nobody to keep them)
  void showMods(bool on);
  bool modsOpen() const { return fModsOpen; }
  DeviceMods* modsColumn() const { return fMods; }
  void syncMods();
  void setBeat(double beat);  // the song's place: the waves move with it
  // stage 9b: the track's levels for analysis pictures (a meter in the picture + the picture drawn from them);
  // other families ignore it. Redraws the picture at most 30 times a second.
  void texts() { for (auto& d : fDials) d.second->refresh(); }  // the read-outs again
  bool wantsLive() const { return fD.family == Family::Analysis; }
  void setLive(float l, float r);
  bool wantsNotes() const { return fPic && ((fPic->moves() && !fPic->inst()->song && !fPic->inst()->told) || fGrid) && !fFolded && !fPic->hidden(); }
  void heard(const std::vector<NoteIn>& in, float level, bool stopped, const std::vector<float>* report = nullptr);
  song::MeasureAsk wantsMeasure() const;  // what the picture of a measuring device needs now; id empty: nothing
  // the Pro EQ's live spectrum: what to ask 421Thalamus for ("" = nothing, "post", "prepost")
  std::string wantsSpectrum() const;
  ui::MeterView* meter() const { return fMeter; }
  TrainBox* trainBox() const { return fTrain; }  // Cortex: its Train page (null: no such page)
  void voiceChanged(bool shows = true);  // what the instrument hears, or its buttons; shows = false: the dock is closed
  ui::Button* voiceButton(VoiceAsk what) const;  // null: it has none
  // how far the device turns the sound down (dB): a bar on the rail while the device is folded
  bool wantsReduction() const { return fRed && !fRed->hidden(); }
  void setReduction(float dB) { if (wantsReduction()) fRed->setLevel(dB / 24); }
  ui::MeterView* reductionView() const { return fRed; }
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string describe() const override { return "device " + fD.type; }

 public:
  void ownSave(const std::string& name);  // all it is set to, as a preset of the user's own
  std::string presetText() const;

 private:
  friend class PicControls;
  PicControls* fCtl = nullptr;
  void build();
  void wireDial(ui::Dial* d, const ParamDef* q);
  void wireSlider(ui::Slider* s, const ParamDef* q);  // a parameter as a one-line slider: all a dial does
  void addChoice(View* to, const ChoiceDef* ch);
  View* buildGroup(View* page, const Section& s, bool title);  // a designed group (design.h)
  void packGroups(View* page, const Tab& t, View* header);     // the groups in columns as high as the card
  std::vector<std::pair<std::string, class ChoiceStrip*>> fStrips;
  std::vector<std::function<void()>> fPairChecks;  // the small pictures between two dials look whether their dials moved
  void buildGrid();
  void buildPen();  // Kick designer, Fractal: Pitch / Amp, Draw, Reset as small buttons on the picture's top left (rules MT1 to MT3)
  void buildPads(View* top);  // Drum kit: + Kick designer, Default kit; the selected pad's name
  void padsChanged(const std::string& key);
  const VoiceLive* voiceNow() const { return fHost && fHost->voice ? fHost->voice(fS) : nullptr; }
  ui::Button* addVoice(View* to, VoiceAsk what, const char* text, const char* tip);
  void buildVoice(View* row);  // Sing Synth, Mouth Kit, Sing
  void buildMic(View* page);   // Cortex's Microphone box
  void choiceMenu(const ChoiceDef* ch, SkPoint at);
  bool modelChoice(const std::string& k) const { return fD.inst && fD.type == "cortex" && k.size() == 2 && k[0] == 'm' && k[1] >= 'a' && k[1] <= 'd'; }
  TrainBox* fTrain = nullptr;
  void linkMenu(const std::string& key, SkPoint at);
  bool tableChoice(const std::string& k) const;        // a choice that also offers the song's own wavetables
  // a choice that names the track whose notes the device follows: Keystone's Track, Notes from on the Comb and on Resonant
  // Matter, Filament and Lattice. Its list is the song's tracks (DeviceHost::noteTracks), its value a track's id
  static bool trackChoice(const std::string& k) { return k == "srcT" || k == "srcM" || k == "ksrcT" || k == "ptrk"; }
  std::string tableId(const std::string& n) const;     // and what it is set to for table n
  // a choice whose list or whose words come from the song or from the other settings: a track, the notes of the Volume
  // Shaper's track, the bands it has. Its words now ("" = the plain ones), and whether its list is one of these
  std::string choiceSays(const ChoiceDef* ch) const;
  bool ownList(const std::string& k) const { return trackChoice(k) || soundsChoice(k) || (fD.type == "ftvs" && !fD.inst && (k == "nf" || k == "bs")); }
  // Talavera's My sounds: any number of the song's sounds, their ids with commas between
  bool soundsChoice(const std::string& k) const { return fD.type == "tala" && !fD.inst && k == "own"; }
  void soundsMenu(const ChoiceDef* ch, SkPoint at);
  void tilesPicked(const std::string& key);            // Talavera: Another track asks for the track, My sounds for the sounds
  void volShaped(const std::string& key);              // the Volume Shaper: what a new Start, Bands or Follow brings with it
  // Ballistic's Source: a table or one of the song's casts
  bool castChoice(const std::string& k) const { return fD.inst && fD.type == "venom" && (k == "acn" || k == "bcn"); }
  std::string castName(const std::string& k) const;    // "" = it plays its table
  void addCast(View* to, const ChoiceDef* ch);
  void castMenu(const ChoiceDef* ch, SkPoint at);
  void pickCast(const ChoiceDef* ch, const std::string& number);
  void syncCasts();
  std::vector<std::pair<std::string, class ChoiceStrip*>> fCastStrips;
  // the groups that show only while a setting is on or off (Section::when), and the columns that hold several groups
  struct When { View* group; std::string when; };
  std::vector<When> fWhen;
  std::vector<View*> fStacks;
  bool holds(const std::string& when) const;           // does the setting say so now?
  bool parted(const View* v) const;                    // it stands in a group that does not show now
  void act(const ChoiceDef& ch);
  void canvasFile(bool photo);
  void toolsMenu(SkPoint at);
  ui::Button *fPadName = nullptr, *fPadStack = nullptr;
  std::vector<std::pair<VoiceAsk, ui::Button*>> fVoice;
  std::string fVoiceShown;
  bool fPicHears = false;  // the picture was told that the microphone is on
  class MicLevel;
  MicLevel* fMicLevel = nullptr;
  ui::Label* fMicLine = nullptr;
  void sync();
  // the device listens to the track it names (a Volume Shaper on the song's bar lines only remembers it)
  bool keyed() const;
  void emit(const std::string& k);
  std::string presetFolder(int i) const;
  void ownRename(const std::string& name);
  std::string fOwnLast;     // the own preset this device came from, also after a dial was turned ("Save changes to")
  void buildDelay(View* side);  // Sample Delay's row of buttons
  void setDelay(double ms);
  double delaySnap(double ms) const;
  ui::NumberField *fDelayMs = nullptr, *fDelaySmp = nullptr;
  const DeviceDef& fD;
  DeviceState fS;
  DeviceHost* fHost;
  View *fBody = nullptr, *fTabsBar = nullptr, *fSide = nullptr;
  TwinButton *fTwin = nullptr, *fRailTwin = nullptr;  // on the border; in the rail while folded
  View* fTopRow = nullptr;
  bool fShowVis = true, fShowPar = true;
  ui::View* fPresetBtn = nullptr;
  bool fHeadPacked = false;  // the presets row stands in the first column of a packed page: it keeps one width in both picture states
  View* fHeadExtra = nullptr;  // a second line of buttons that belongs under the presets (Mouth Kit): a packed page takes it along
  float fHeadMore = 0;  // what else stands in the presets row, in points (the Drum kit's pad buttons): the first column is that much wider
  std::shared_ptr<int> fAlive = std::make_shared<int>(0);  // a file dialog can come back after the panel is gone
  void applyShown();
  // hiding or showing a half (as in the old app): what goes fades out, then the device changes its width over 200 ms and
  // everything right of the change slides by that one distance; what comes only fades in
  void show(bool vis, bool par);
  void slideTo(double now);  // the widths and places at this moment of the slide
  void endSlide();
  bool tick(double now) override;
  float twinX() const;
  float topPad() const;
  int fBefore = 3;  // what showed before it was folded: 1 the picture, 2 the parameters
  void keepShown();
  void stripButtons();
  IconButton* fChangeBtn = nullptr;
  enum { Still, Fading, Moving } fMotion = Still;
  ui::Tween fMove;
  bool fComeVis = false, fComePar = false, fGoVis = false, fGoPar = false;
  float fW0 = 0, fW1 = 0, fTwin0 = 0, fPad0 = 0;
  float picWidth() const;
  float picHeight() const;
  bool fBig = false;  // the Pro EQ in its own window: a large graph, the controls under it
  GridView* fGrid = nullptr;
  ui::Label *fName = nullptr, *fPresetLabel = nullptr;
  IconButton* fPower = nullptr;
  DeviceCorner* fCorner = nullptr;
  void buildCorner(View* to);
  LevelNow fLevelNow;
  bool fMatching = false;
  PictureView* fPic = nullptr;
  ui::MeterView *fMeter = nullptr, *fRed = nullptr;
  std::vector<View*> fPages;
  std::vector<ui::Button*> fTabBtns;
  std::vector<std::pair<std::string, ui::Dial*>> fDials;
  std::vector<std::pair<std::string, ui::Slider*>> fSliders;  // parameters a designed layout shows as one-line sliders
  std::vector<std::pair<std::string, ui::Button*>> fChoices;
  ui::Button *fKeyBtn = nullptr, *fModeBtn = nullptr;
  View* fPenReset = nullptr;
  class DeviceRail* fRail = nullptr;
  RailGrab fRailGrab;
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
  ui::Button* fEqDisplay = nullptr;
  IconButton* fEqOn = nullptr;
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
  IconButton *fRcBtn = nullptr, *fDiffBtn = nullptr;
  RemoteMap* fRcOver = nullptr;
  std::vector<RemotePage> fRcFirst;             // what it starts with: the device's first dials
  std::array<ui::Dial*, 8> fRcDials{};
  std::map<std::string, double> fRcNl;  // the note lengths the Remote Controls read out
  int fRcPage = 0, fRcMap = -1;
  bool fRcOpen = false, fRcDirty = false;
  View* fEqBox = nullptr;
  DeviceMods* fMods = nullptr;
  IconButton* fModsBtn = nullptr;
  bool fModsOpen = false;
  int fBand = 0;
  int fTab = 0;
  bool fFolded = false, fSyncing = false, fModsMove = false;
};

// Between two devices: a small gap that shows the arrangement (Ilja, 23 Dec 2026: the floating devices stand close together)
class ChainGap : public ui::View {
 public:
  static constexpr float kGap = 8;
  explicit ChainGap(float h) { width(kGap).height(h).shrink(0); }
  bool hitSelf(SkPoint) const override { return false; }
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool joined = false;  // inside a group: the devices beside it hang together
};
// The gap as a place to add a device (Ilja, 23 Dec 2026): at rest a small "+" floats in it. When the pointer rests near the
// seam the devices glide apart, to both sides, and a slim card "+ Add effect" grows out of it; a click opens the
// browser for this place. A device in the hand opens it further: the slot it lands in.
class ChainPlus : public ui::View {
 public:
  static constexpr float kOpen = 30, kSlot = 64, kLeft = 11;  // how wide it opens; how much of that goes to the left, at most
  ChainPlus(DeviceHost* host, bool note, std::string before);
  void set(bool note, std::string before, bool on = true);  // on = false: no "+" (beside "+ Add effect"), but a device can land here
  void slot(bool on, SkColor col = 0);  // a device in the hand lands here if it is let go now
  // the browser is open for this place: it stays expanded, lit; plug = its lower button; atOnce = without the slide (made anew)
  void hold(bool on, bool plug = false, bool atOnce = false);
  void close();  // at once
  bool note() const { return fNote; }
  bool both() const { return fBoth; }
  const std::string& before() const { return fBefore; }
  float left() const { return std::min(kLeft, fExtra / 2); }  // the row goes this far to the left while it is open
  std::function<void()> onSlide;
  bool joined = false;  // as ChainGap's
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool hitSelf(SkPoint p) const override;
  void shows(const std::function<void(const SkRect& r)>& f) const;  // what of it hides the song behind it, in own points: its card or cards, at rest the "+"
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override;
  void wake(double now) override;
  bool tick(double now) override;
  void stilled() override;
  std::string describe() const override { return !fOn ? "gap" : fNote ? "add note effect" : "add effect here"; }

 private:
  void slide(double t);
  void put(float extra);
  void kinds();
  float tall() const;  // how high its card stands now
  // where an effect can stand and there are plug-ins too, the card has two buttons, one over the other: Effect, Plug-in
  int part(float y) const { return fBoth && fOpen && y > bounds().centerY() ? 1 : 0; }
  int fPart = 0, fHeldPart = 0;
  bool fBoth = false;
  DeviceHost* fHost;
  bool fNote = false, fOn = true, fDown = false, fOpen = false, fSlot = false, fHeld = false, fGo = false, fAsked = false, fStill = false;
  double fDue = -1;    // when it opens or closes: a pointer that only passes moves nothing
  float fExtra = 0;    // points more than the gap
  ui::Tween fMove;     // the same, on its way
  SkColor fCol = 0;    // of the device in the hand; 0 = the "+"
  std::string fBefore;
};
inline bool sketches = true;  // Settings > Look > Sketch drawings
// The strip after the last device: "+ Add effect", as slim as a device's side, with a drawing over the words (Ilja, 25 Dec
// 2026). Always one button; the places between devices have two when there are plug-ins, and never a drawing.
class AddSlot : public ui::View {
 public:
  static constexpr float kWide = 36;
  explicit AddSlot(DeviceHost* host);
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override;
  void wake(double now) override;
  bool tick(double now) override;
  void stilled() override;
  std::string describe() const override { return "\xEF\xBC\x8B Add effect"; }
  void setSketch(const struct Sketch* s);  // null = no drawing
  const struct Sketch* sketch() const { return fSketch; }
  SkRect drawing() const;  // where the drawing stands, local points; empty while the drawings are off
 private:
  DeviceHost* fHost;
  bool fDown = false, fGo = false;
  ui::Tween fMove;    // the drawing lights up from the words outwards while the pointer is on the strip
  float fGlow = 0;
  const struct Sketch* fSketch = nullptr;
  SkPath fLine, fFill;  // in the drawing's own box
  mutable float fScaleTo = 1;  // less than 1 only where the room is too low for it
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
  float cornerRadius() const override { return 12; }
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
// Devices in a group (song/fx_groups.h): the group's name on a rail before the first of them, with its switch, the floppy disk
// that keeps the whole chain in the user's library, and folding. Folded, the names of the devices stand in their place.
struct ChainGroup {
  std::string id, name;
  std::vector<std::string> ids, names;  // its devices in the order they show, next to each other
  bool folded = false, on = true, inst = false, note = false;  // note: only note effects
};
class ChainHead : public ui::View {
 public:
  ChainHead(ChainGroup g, DeviceHost* host);
  const ChainGroup& group() const { return fG; }
  void setOn(bool on);
  void setPicked(bool on);
  bool picked() const;
  IconButton* saveButton() const { return fSave; }
  IconButton* foldButton() const { return fFold; }
  IconButton* powerButton() const { return fPower; }
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string describe() const override { return "device group " + fG.name; }

 private:
  ChainGroup fG;
  DeviceHost* fHost;
  IconButton *fPower = nullptr, *fFold = nullptr, *fSave = nullptr;
  class DeviceRail* fRail = nullptr;
  RailGrab fGrab;
};

class DeviceChain : public ui::View {
 public:
  static constexpr float kSide = 10;  // free before the first card and after the last; between them the row reaches the window's edges
  explicit DeviceChain(DeviceHost* host);
  bool hitSelf(SkPoint) const override { return false; }
  // track: another one opens at the start of its chain; on the same one a device that is new comes into view
  void setDevices(const std::vector<DeviceState>& list, const std::string& track = "", const std::vector<ChainGroup>& groups = {});
  const struct Sketch* sketch() const { return fSketch; }
  void setSketch(const struct Sketch* s);  // the drawing of "+ Add effect"; it stays while devices come and go
  const std::vector<ChainHead*>& heads() const { return fHeads; }
  ChainHead* head(const std::string& group) const;
  void showPicked(const std::vector<std::string>& ids);  // these devices are picked
  std::vector<DevicePanel*> panels() const { return fPanels; }
  DevicePanel* panel(const std::string& id) const;
  void toEnd() { scrollTo(-1e6f); }    // + Add effect in sight
  void reveal(const std::string& id);  // scrolls until the device is in the middle; "" = the start of the chain
  void showPanel(const std::string& id);  // scrolls until this device is in view, once per device
  void follow(const std::string& id) { fFollow = id; }  // it is about to open: the row scrolls along, so that it opens as a whole
  void wake(double now) override;
  bool showTrackTabs = false;
  struct Spot { std::string id; bool inst; const View* v; bool note = false; };
  const std::vector<Spot>& spots() const { return fSpots; }  // every device in the chain, in order (plug-ins and pinned ones too)
  View* addSlot() const { return fRow->children().empty() ? nullptr : fRow->children().back().get(); }  // "+ Add effect", after the last device
  View* lead() const { return fLead; }    // the start of the row: the track's strip, scrolls along
  // a device in the hand: the gap it is over (-1 = none), whether this kind may land there, the gap that opens for it
  void setFirst(ChainPlus* p);  // the gap before the first device (it stands in lead())
  int gapAt(float winX) const;
  ChainPlus* gap(int i) const { return i >= 0 && i < (int)fGaps.size() ? fGaps[(size_t)i] : nullptr; }
  bool takes(int gap, bool note) const;
  void slot(int gap, SkColor col = 0);
  void hold(bool on, bool note = false, const std::string& before = "", bool plug = false);  // the browser is open for this gap: it stays expanded
  void edge(int dir);  // held at the window's edge: the row scrolls on; onEdge after each step
  std::function<void()> onEdge;
  bool tick(double now) override;
  // what stands in the gaps between the devices and hides the song behind it (window points): the places to add one, a group's band
  void between(const std::function<void(const SkRect& win)>& f) const;
  View* front() const { return fFront; }  // before the first device, scrolls along (hidden while empty)

 private:
  DeviceHost* fHost;
  View *fScroll, *fLead, *fRow, *fFront;
  const ui::View* spot(const std::string& id) const;
  float into(const std::string& id, float x, bool middle) const;  // the scroll position that shows this device as a whole
  void keepInRange();  // in every layout: never scrolled past the end of the chain
  void scrollTo(float x);
  std::vector<std::string> fKinds;  // id/type of the devices on show
  std::string fTrack, fNew, fReveal, fFollow;  // fNew, fReveal wait for the layout; fFollow until that device stands still
  bool fRevealOn = false, fShowOn = false;
  std::vector<DevicePanel*> fPanels;
  std::vector<Spot> fSpots;
  std::vector<ChainHead*> fHeads;
  std::vector<std::pair<std::string, View*>> fPlugCards;  // the slim cards of plug-ins that are not read yet
  std::vector<ChainPlus*> fGaps;  // the one before each spot (null = nothing goes there), then the one after the last
  std::vector<ChainGap*> fSeams;  // the gaps where nothing can be added
  ChainPlus* fFirst = nullptr;
  AddSlot* fAdd = nullptr;
  const struct Sketch* fSketch = nullptr;
  struct Hold { bool on = false, note = false, plug = false; std::string before; } fHold;
  void holdOn(bool atOnce);
  void slid();
  int fEdge = 0;
  double fEdgeT = -1;
  std::string fToShow;
};

// the Map icon (folded map) used by the modulator buttons, drawn in r
void drawMapIcon(SkCanvas* c, const SkRect& r, SkColor col, float stroke = 1.4f);

}  // namespace fn::dev
