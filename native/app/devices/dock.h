// Fortuan Native (task NUI stage 9): the devices dock under the arrangement. One track's device chain (instrument, then
// effects, then "+ Add effect"), and the browser drawer that slides up from behind the devices for live add.
// The dock reads the song value and writes whole track keys ("inst", "fx") through write(); small value moves go to the
// engine through params() as 'params' entries, so turning a dial never loads a new scene.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <vector>
#include <string>

#include "arrange/float_glass.h"
#include "devices/browser.h"
#include "devices/drag.h"
#include "devices/duck.h"
#include "devices/family.h"
#include "devices/macros.h"
#include "devices/mods.h"
#include "devices/own_presets.h"
#include "devices/panel.h"
#include "devices/song_link.h"
#include "devices/track_strip.h"
#include "value.h"

namespace fn::dev {

class BrowserWindow;
class BrowserSide;
class QuickAdd;
class DiceWindow;
class PlaceWindow;
class SketchPicker;
class DevicesDock : public ui::View {
 public:
  DevicesDock();
  // the song's tracks array (the song value's "tracks"); call again after any change made elsewhere
  void setTracks(const fm::Value& tracks);
  void namesChanged() { rebuild(); }  // notes are called something else now (Settings > Look > Note editor)
  void setTrack(int i);  // which track's devices show
  int track() const { return fTrack; }
  std::string helpAt(SkPoint, SkRect*) const override;  // arrange/tutorial.cpp
  std::string trackId() const;
  void openBrowser(bool inst);
  void plugMoved(const std::string& key, bool other);  // a plug-in's values changed; other = its description, too
  void toggleBrowser();      // the Browser button: closes it, or opens it at the tab it was left at
  void openSamples();        // its Samples tab
  // a new device for the song; preset "" = as it starts, a preset's id, or kOwnPreset + name. Null: its sample is missing.
  // sounds = false: only to listen to it, nothing comes into the song
  fm::Value freshDevice(const DeviceDef& d, const std::string& preset, bool sounds = true);
  void openPluginBrowser(bool inst);  // with only the VST3 plug-ins
  // Change (a device's rail): the browser swaps that device on the track at once; keep = false brings the old one back.
  // The whole visit is one undo step.
  void beginChange(const std::string& id);
  void endChange(bool keep);
  bool changing() const { return fChg.on; }
  std::function<bool(int phase)> presetStep;  // the preset wheel, see DeviceHost
  // similar sounds (native/app/similar): the shown track's instrument for a swap. instNow = as the song has it, after a
  // waiting dial value went in; putInst = it changed, one undo step, its panel shows the preset's name.
  // onSimilar: a swap button was pressed (what: "pad:<i>", "padmenu:<i>", "inst", "menu"; dir +1 next, -1 previous)
  DevicePanel* instPanel() const { return cur() >= 0 ? panelOf("inst") : nullptr; }
  fm::Value instNow();
  void putInst(const fm::Value& v, const std::string& preset);
  std::function<void(const std::string& what, int dir, SkPoint at)> onSimilar;
  std::function<bool(int phase)> tryStep;     // as presetStep: the devices tried one after the other are one undo step
  std::function<void(int phase)> changeStep;  // 0 it begins, 1 kept (join the steps), 2 back (take them away again)
  void closeBrowser(bool back = false);  // back: Escape, what was only tried or changed goes; else it stays
  void songOpened(long no);  // another number = another song: what fSeen holds belongs to the old one
  // "+ Instrument": the browser opens to choose one; `made` runs with the choice, closing it without one adds nothing.
  // `done` runs first in both cases (the app hides the dock again if it was hidden).
  void chooseInstrument(std::function<void(const DeviceDef&, const fm::Value& inst)> made, std::function<void()> done = {});
  bool choosing() const { return (bool)fChosen; }
  // the Modulators tab (a device's Map button): the track's modulators, mapping offered for that device's knobs
  void openModulators(const std::string& deviceId);
  void closeModulators();
  bool modulatorsOpen() const { return !fMods->hidden(); }
  ModulatorsView* modulatorsView() const { return fMods; }
  bool browserOpen() const { return !fBrowser->hidden(); }
  bool browserFloats() const { return fBrowserWin != nullptr; }
  void setBrowserFloat(const std::string& s);  // as saveBrowserFloat gave it: "1 900 520"
  std::function<void(const std::string&)> saveBrowserFloat;
  void browserHome();  // the app's shutdown: back into the dock before the windows go
  ui::View* browserWindow() const;
  // The Browser's three places (Ilja, 26 Dec 2026): a tall panel left or right of the song, or a window of its own. The song and
  // the devices move over for the panel (AppCore::placeSide), nothing is covered. Without sideHost (the devices alone, as in
  // the tests of them) it opens as a drawer above the devices.
  static constexpr float kSideW = 312, kSideMost = 760;
  std::function<ui::View*()> sideHost;       // where the panel stands
  std::function<void()> onSide;              // it came, went or has another width
  bool browserAside() const { return fBrowserSide != nullptr; }
  bool browserStandsAside() const { return wanted() != Place::Drawer; }  // it takes nothing from the devices, also while it is closed
  bool browserShows() const;                 // it is open and on the screen, wherever it stands
  float sideWidth() const { return fBrowserSide && browserOpen() ? fSideW : 0; }
  void setSideHeight(float h);
  void setBrowserAt(BrowserAt at);           // moves it there, open or closed, and keeps that
  BrowserAt browserAt() const { return fFloat ? BrowserAt::Window : fRight ? BrowserAt::Right : BrowserAt::Left; }
  bool browserRight() const { return fRight; }  // the panel's side, also while it is a window
  void browserMoved(ui::View* layer, SkPoint at, bool done);  // a window follows the hand (Window::onLayerMove): at an edge the Browser docks
  void setBrowserPlace(const std::string& s);  // as saveBrowserPlace gave it: "left 312", "right 312"
  std::function<SkRect()> sideArea;          // what it stands beside or over: the song with its Maps, window points
  void sideMoved();                         // sideHost gives another place than before
  std::function<void(const std::string&)> saveBrowserPlace;
  // The quick add window (his pick BR7; devices/quick_add.h): a small search at the pointer. note, before, plug: as insertAt
  // the drawing of "+ Add effect": the window to choose one (sketch_picker.h), the hidden ones as the settings keep them
  void pickSketch(SkPoint at);
  SketchPicker* sketchWindow() const;
  void setHiddenSketches(const std::string& ids);
  std::function<void(const std::string& ids)> saveHiddenSketches;
  std::function<void(fm::Value sk)> setMasterSketch;
  void quickAdd(SkPoint at, bool note = false, const std::string& before = "", bool plug = false);
  // an instrument for this track, or for a new one (`made` as in chooseInstrument)
  void quickInstrument(SkPoint at, std::function<void(const DeviceDef&, const fm::Value& inst)> made);
  QuickAdd* quickWindow() const;
  // stage 9b: drawers of their own beside the device browser (Ilja 17 Dec, task BTS: Chord sets is no
  // browser tab; Samples is one again since 23 Dec 2026). The app gives each page; a button in the dock's bar opens it. One drawer shows at a time.
  void addDrawer(const std::string& name, std::unique_ptr<ui::View> page, const std::string& tip = "");
  void openDrawer(const std::string& name);  // "" or an unknown name closes them
  void closeDrawers() { openDrawer(""); }
  std::string drawerOpen() const { return fDrawerOn; }
  ui::View* drawer(const std::string& name) const;
  // the selected audio clip's own devices (clipfx/dock.h) in place of the track's; Clip | Track in the bar switches
  ui::View* setClipRow(std::unique_ptr<ui::View> row);        // null takes it away (the app's shutdown)
  void setClip(const std::string& clip, const std::string& track);  // their names; "" "" = no clip: the track's devices, no switch
  void showClip(bool on);
  bool clipShown() const { return fClipOn; }
  void clearDrawers();  // the app's shutdown: pages go before the features they point into (Sample library)
  // stage 9b: the shown track's levels from the engine's meters (every frame is fine: unchanged values cost nothing);
  // analysis devices draw them
  void setLive(float l, float r, float average = -1, float alike = 1);  // (average, alike: see TrackStrip::heard)
  bool wantsLive() const;
  void showDevice(const std::string& id);  // scrolls the chain until this device is in the middle ("" = its start)
  bool wantsNotes() const;  // an instrument's picture is on the screen that moves while it plays
  void heard(const std::vector<NoteIn>& in, float level, bool stopped, const std::vector<float>* report = nullptr);  // once a frame while it does
  void setReductions(const std::function<float(const std::string& fxId)>& dB);  // the folded devices' gain reduction bars
  uint64_t liveSets = 0;
  DeviceChain* chain() const { return fChain; }
  void remove(const std::string& id);  // a device's bin button
  BrowserDrawer* browser() const { return fBrowser; }
  PlaceWindow* placeWindow(int place) const { return fMeltWins[place & 1]; }
  void gridEditor();  // opens the Grid's big editor for this track, or closes it
  void closeGrid();
  GridWindow* gridWindow() const { return fGridWin; }

  // out: a track key changes in the song (reload = the engine needs a new scene: devices added, removed, switched
  // on or off, a choice changed); params: live values for the engine ('params' list JSON)
  std::function<void(int track, const char* key, fm::Value v, bool reload)> write;
  std::function<void(const std::string& listJson)> params;
  std::function<void(const std::string& deviceId)> modulators;
  std::function<void(const std::string& pid, std::vector<ui::MenuItem>& items)> knobItems;  // MIDI learn's rows of a knob's menu
  // a knob by its id (song/knobs.h), n = 0..1: 0 press, 1 move, 2 release, 3 one step without a press. 0 = the dock sets the
  // engine and the song, 1 = the engine has it already (a modulated knob), 2 = its lane is being written, the song's value stays
  std::function<int(const std::string& pid, double n, int phase)> touch;
  std::function<void(int track, const std::string& mod)> rainNotes;       // a Weather's drops as a clip
  std::function<void(int track, const char* label, const std::function<fm::Value(const fm::Value& tracks, int track)>& f)> editTrack;  // the track as f gives it back, one step to undo
  std::function<bool(const std::vector<std::string>& pids)> pullKnobs;  // the hand moves these together from now on; true: they are recorded
  std::function<ui::DialLook(const std::string& pid)> look;
  std::function<bool(int track, song::PartAt& at)> partAt;  // the round of the part a track plays now, for the modulators that go by it
  std::function<double(double beat)> seconds;  // the song's seconds at a beat
  std::function<void(const std::string& pid)> showLane;
  std::function<void(const std::string& pid, bool off)> laneOff;
  std::function<void(int track, fm::Value mods, bool done)> mods;  // a modulator changed: heard at once, done = one undo step ends
  void followSong(double beat, double bpm) { if (!hidden() && !fMods->hidden()) fMods->picture()->follow(beat, bpm); }  // the LFO's orbit
  void lanesChanged();            // a lane came, went or was drawn: every dial looks at its own again
  void updateLooks(double beat);  // every frame is fine: asks at most 30 times a second, only for dials that move
  std::function<void(int track, const std::string& fx)> freezeUpTo;  // the effect menu's "Freeze up to here"; not set = no such row
  // how late a device is, as words: fx = its place in the track, -1 = the instrument, -2 = the whole track; "" = not known
  std::function<std::string(const std::string& track, int fx)> delay;
  std::function<void(int track, const std::string& fx)> fair;  // Alt + click on an effect's on/off
  // how much louder an effect makes the sound (rest/fair.cpp): ok = false: nothing sounded
  std::function<void(int track, const std::string& fx, std::function<void(bool ok, double db)> done)> added;
  std::string levelsOf() const;  // the track whose devices are in sight: the engine measures the level at each of them ("" = none)
  void setLevel(const std::string& track, const std::string& id, const LevelNow& l);
  CornerCard* cornerCard() const;  // the open card of a corner's numbers, or null
  // hear only what an effect changes (difference.cpp): the engine's side; at = the effect's place in the scene
  std::function<void(const std::string& track, int at, const std::string& fx, bool on, std::function<void(bool ok)> done)> difference;
  void listenDifference(const std::string& id);  // of the shown track: on, or off when it is this one
  void endDifference();                          // the song plays again
  bool differs(const std::string& track, const std::string& fx) const { return !fDiffFx.empty() && fDiffFx == fx && fDiffTrack == track; }
  bool differs() const { return !fDiffFx.empty(); }
  std::function<void(const DeviceState& plugin)> openPlugin;  // a VST3 slot's Open button
  std::function<void(const DeviceState& plugin)> openPluginWindow;  // and its picture, the door to its window
  std::function<bool(const DeviceState& plugin)> pluginWindowOpen;
  SkRect plugPicRect(const std::string& deviceId) const;            // where that picture is now (empty: not in sight)
  // task WLP: the track strip at the left: vol / pan live while dragging (commit = one undo step), other track keys
  // (trim, width, phase) as one step with a new scene, mute / solo, the record button
  std::function<void(int track, const char* key, double v, bool commit)> trackNum;
  std::function<std::pair<double, double>(int track, double vol, double pan)> trackNow;  // its volume and pan at the playhead (automation)
  std::function<void(int track, const char* key, fm::Value v)> trackKey;
  std::function<void(int track, char act)> trackAB;                      // the strip's A / B (Song::fxAB)
  std::function<void(int track, const char* key)> toggleTrack;
  std::function<void(bool other)> record;   // the strip's record button: arms the track (other: Cmd / Ctrl held)
  std::function<bool(const std::string& fxId)> turnsDown;               // this effect is on and turns the sound down (a compressor)
  std::function<bool()> armed;
  // the user's own presets: the text the prefs keep (own_presets.h), and asking for a name
  void setOwnPresets(const std::string& json);
  const OwnPresets& ownPresets() const { return fOwn; }
  std::function<void(const std::string& json)> saveOwn;
  // the sounds of a preset (a Sampler's sample): keep them (v then names the kept ones; returns their file, "" = none),
  // put them into the song, throw them away
  std::function<std::string(bool inst, fm::Value& v)> keepSounds;
  std::function<bool(const std::string& file)> bringSounds;
  std::function<void(const std::string& file)> dropSounds;
  std::function<void(const std::string& title, const std::string& first, std::function<void(const std::string&)> done)> askName;
  // the track's macro device, before its devices
  MacroPanel* macros() const { return fMacros; }
  void addMacros();
  std::function<void(int track, const std::string& item, double v, double v2, int phase)> turnMacro;
  std::function<void(int track, fm::Value macro, bool live)> setMacro;
  std::function<void(int track, const std::string& item)> learnMacro;
  std::function<fm::Value(const char* key)> viewValue;               // what the song keeps without an undo step
  std::function<void(const char* key, fm::Value v)> setViewValue;
  // a device in its own window over the arrangement (the pin button). The windows stay when another track is picked
  void fitBigEq();
  void floatDevice(const std::string& id);              // of the shown track
  bool floating(const std::string& id) const { return floatOf(trackId(), id) != nullptr; }
  void setPins(const fm::Value& pins);                  // the song's: [{tid, fid, x, y}]
  std::function<void(const fm::Value& pins)> savePins;  // a window opened, moved or closed
  bool placed();                                        // after a window was moved: takes the devices' places out of the window's list
  std::function<void(int track)> selectTrack;           // a window asks for its track in the dock (modulators)
  size_t floats() const;                                // windows open now
  FloatWindow* floatWindow(const std::string& tid, const std::string& id) const;
  void eachFloat(const std::function<void(int track, DevicePanel& p)>& f) const;
  // the Ducker's sidechain window (from its Window button, its menu, a cable in the Mixer)
  void openDuck(const std::string& tid, const std::string& id);
  void closeDuck(const std::string& id);
  DuckWindow* duckWindow(const std::string& id) const;
  // the devices that show what their engine tells of them (a Ducker, InstPic::told), each with what takes a report
  using TakeReport = std::function<void(int count, const std::vector<float>& v)>;
  void eachTelling(const std::function<void(const std::string& id, const TakeReport& take)>& f);
  // an effect dragged by its name (drag.h): the track under a window point (-2 none, -1 the Master) and where that one shows
  std::function<int(SkPoint win, SkRect& shown)> trackAt;
  std::function<void(int to, bool copy)> onMoved;  // devices went to another track
  // the instrument and the effects of a track in one undo step
  std::function<void(int track, fm::Value inst, fm::Value fx, const char* label)> writeDevices;
  // ---- devices picked in the chain and their groups (devices/dock_groups.cpp, song/fx_groups.h)
  const std::vector<std::string>& picked() const { return fPicks; }  // in the order they show; "inst" = the instrument
  void pick(std::vector<std::string> ids);                           // these and no others
  void pickDevice(const std::string& id, uint32_t mods);             // as a click on its name does
  bool groupPicked();                                                // Cmd+G; false = it can't be, a line says why
  bool ungroupPicked();
  void ungroup(const std::string& group);
  const std::vector<ChainGroup>& groups() const { return fGroups; }  // of the shown track
  void foldGroup(const std::string& group);
  void foldPicked();  // the picked devices to their side strips, or open again
  void foldAll();     // the whole row
  void renameGroup(const std::string& group);
  std::vector<ui::MenuItem> groupMenu(const std::string& group);
  // the editing commands go to the picked devices while the keyboard is with them: true = done here
  bool runCommand(const std::string& id);
  bool takesCommand(const std::string& id) const;
  std::function<bool(const KeyEvent&)> areaKey;                      // the registry's keys of the arrangement
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return !fPicks.empty(); }
  // ---- the user's library (core/library.h): the app keeps the chains
  // ids of a track's devices into the library under a name the user is asked for
  std::function<void(int track, const std::vector<std::string>& ids, const std::string& name)> saveChain;
  // a chain of the library is dragged over the devices, let go, or added: before = the device it comes in front of ("" = the end)
  struct ChainInfo { std::string path, name; bool inst = false, note = false, fx = true; };
  void dragChain(const ChainInfo& c, int phase, SkPoint win);
  std::function<void(int track, const std::string& path, const std::string& before)> addChain;
  SkRect libraryDrop() const { return fDrag && fLibOn ? fLibAt : SkRect::MakeEmpty(); }  // where a dragged device can be let go to keep it
  // a merged device's mode switch (family.h): another type in the same place, its lanes and links go along
  void switchMode(const std::string& id, int mode);
  std::vector<ui::MenuItem> modeItems(const std::string& id);  // the modes as menu entries ({} = a device of its own)
  std::vector<ui::MenuItem> modeItemsOn(int track, const std::string& id);  // of any track (the Mixer's slots), -1 = the Master
  std::function<void(int track, const std::string& id, fm::Value v, const std::vector<KnobMove>& moves, const std::string& device, const std::string& label)> swapMode;
  std::function<void(const std::vector<std::pair<int, fm::Value>>& perTrack, const char* label)> writeEffects;  // several tracks, one step
  // a list of an effect (the effects inside Serpent's loop): what it is now, a dial move of it included; and a new one, heard at
  // once and one undo step when the hand rests. false: the effect is not on show here
  fm::Value fxList(const std::string& trackId, const std::string& id, const char* key) const;
  bool setFxList(const std::string& trackId, const std::string& id, const char* key, fm::Value v);
  const decltype(DeviceHost::noteTracks)& noteTracks() const { return fHost.noteTracks; }
  bool fxOff() const;  // the track's "FX off" (t.fxByp)
  std::function<std::vector<std::pair<std::string, std::string>>()> samples;   // the Sampler: the song's own audio (id, name)
  std::function<void(std::function<void(const std::string& id)>)> loadSample;  // and a file for it
  std::function<void(std::function<void(const std::string& sheet)>)> loadPicture;  // Canvas: a photo from a file, as its sheet
  std::function<void(const std::string& path, std::function<void(const std::string&)> done)> soundFile;  // a sound file into the song: its id
  std::function<void(const std::string& trackId)> zones, tablesEditor;         // the Sampler's Zones, Wavetable's and Ballistic's Tables
  std::function<void(const std::string& trackId, const std::string& fxId)> rackWindow;  // a Rack's chains, devices and macros (rest/racks.cpp)
  std::function<std::vector<std::pair<std::string, std::string>>()> tables;    // the song's own wavetables (number, name)
  void tablesChanged();  // a table has another name or shape, or a cast is being made: the instrument on show says so
  // Ballistic's casts (rest/casts.cpp): the song's (number, name), what their list asks for (DeviceHost::castAsk), one from a file
  std::function<std::vector<std::pair<std::string, std::string>>()> casts;
  std::function<void(const std::string& trackId, int osc, const std::string& what)> castAsk;
  std::function<bool(const std::string& what)> castCan;
  std::function<bool(const std::string& trackId, int osc)> castBusy;
  std::function<void(const std::string& trackId, int osc, const std::string& path)> castFile;
  bool canvasDrop(SkPoint win, const std::string& path);  // a photo or a sound file dropped on Canvas's picture
  bool castDrop(SkPoint win, const std::string& path);  // a sound file dropped on Ballistic's picture: the oscillator it shows plays it
  std::function<void(const std::string& trackId, int pitch, bool on)> hear;  // a click in an instrument's picture plays it
  std::function<const VoiceLive*(const std::string& trackId)> voice;  // Sing Synth, Mouth Kit, Cortex: what the microphone does
  std::function<void(const std::string& trackId, VoiceAsk, SkPoint at)> voiceAsk;
  void voiceChanged(const std::string& trackId);
  // Cortex: the Train page, which is the same for every Cortex; the models made there; one of them for a track's Cortex
  std::function<const TrainLive*()> train;
  std::function<void(const std::string& trackId, TrainAsk, const std::string& text)> trainAsk;
  std::function<std::vector<std::pair<std::string, std::string>>()> models;
  std::function<void(const std::string& trackId, const std::string& key, const std::string& id)> useModel;
  void trainChanged();
  void modelsChanged();  // one of the models made there has another name: the Cortex on show says so
  bool trainAt(SkPoint win) const;  // a Train page shows there: sound files dropped on it are recordings to learn from
  TrackStrip* strip() const { return fStrip; }
  void devicesMenu();  // the "Devices" button's right-click menu: browsers, drawers, which track
  // folded: only the "Devices" button stays (a click on it, Shift+D). Anything that opens a part of the panel unfolds it
  void setFolded(bool on);
  bool folded() const { return fFolded; }
  ui::Button* foldButton() const { return fTrackBtn; }
  bool shows() const { return !hidden() && !fFolded; }  // the devices are on screen
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  // the devices float over the arrangement, each by itself (Ilja, 23 Dec 2026): the strip, every device, Add effect, and an
  // open browser or drawer. f gets each one that shows, in own points
  void eachCard(const std::function<void(const SkRect& r, float radius, bool paintsItself)>& f) const;
  void glassPanes(std::vector<SkRRect>& out) const override;
  void floatPanels(std::vector<ui::FloatHolder::Panel>& panels, std::vector<SkRect>& extras) const;
  bool hitSelf(SkPoint p) const override;  // between the devices: the arrangement
  // right click: on an effect (Turn off, Copy, Paste after this, Duplicate, Delete), on the empty area (Add effect, Paste)
  std::vector<ui::MenuItem> effectMenu(const std::string& id);
  std::vector<ui::MenuItem> areaMenu(const std::string& id = "");
  void openDice();  // the shown instrument's dice (dice_window.h)
  void setPadSlide(const fm::Value& v);  // the instrument's dial that a finger moves on its pad (song/pad_slide.h)
  void knobSpots(std::vector<KnobSpot>& out) const override;
  uint64_t paramsSent = 0, writes = 0;

 private:
  int gridTrack() const;     // the track the big editor works on, -1 = its Grid is gone
  GridView* gridView() const;
  GridWindow* fGridWin = nullptr;
  std::string fGridOn;       // that track's id
  bool fAside = false;       // an edit of a track the dock does not show
  std::map<std::string, GridLook> fGridLooks;
  std::shared_ptr<int> fAlive = std::make_shared<int>(0);
  void rebuild();
  // the track a change belongs to: the shown one, or the track of the window it comes from while its handler runs
  int fCur = -1;
  int cur() const { return fCur >= 0 ? fCur : fTrack; }
  struct Scope {
    DevicesDock* d;
    int was;
    Scope(DevicesDock* k, int t) : d(k), was(k->fCur) { d->fCur = t; }
    ~Scope() { d->fCur = was; }
  };
  struct Float {
    std::string tid, fid;
    float x = 0, y = 0;
    int at = -1, count = 0;  // its place in the chain when it was last seen
    FloatWindow* win = nullptr;
    std::string type;
  };
  std::vector<std::unique_ptr<Float>> fFloats;
  std::string fDiffTrack, fDiffFx;  // the effect whose difference is heard, "" = none
  int diffSlot() const;             // its place in the scene, -1 = it does not play
  bool diffFolded(const std::string& track, const std::string& fx) const;  // its group is folded: the button does not show
  void syncDifference();            // ends it when its button is out of sight or the effect off
  void differenceLooks();
  struct Duck { std::string tid, fid; DuckWindow* win = nullptr; };
  std::vector<Duck> fDucks;
  DiceWindow* fDice = nullptr;
  void syncDice();
  // Electrum: the windows of the instruments in its two places; each stays on its track while the dock shows another one
  PlaceWindow* fMeltWins[2] = {nullptr, nullptr};
  std::string fPlaceOn[2];
  void openPlace(int place);
  void closePlaces();
  void syncPlaces();
  void syncDucks();
  void swapDuck(const std::string& id);
  std::pair<std::string, SkColor> trackLook(const std::string& tid) const;
  std::map<std::string, std::unique_ptr<DeviceHost>> fHosts;  // per track; kept, a closing window's button may still run
  std::vector<DeviceState> fBack;  // devices on their way back into the chain keep their preset's name
  fm::Value fPins;                 // the song's list as last read or written
  Float* floatOf(const std::string& tid, const std::string& id) const;
  int trackIndex(const std::string& tid) const;
  DeviceHost* floatHost(const std::string& tid);
  template <class R, class... A>
  std::function<R(A...)> within(const std::string& tid, std::function<R(A...)> fn) {  // fn with that track as the current one
    return [this, tid, fn](A... a) -> R {
      const int t = trackIndex(tid);
      if (t < 0) return R();
      Scope at(this, t);
      return fn(std::forward<A>(a)...);
    };
  }
  void open(Float& f, const DeviceState& s, const DeviceDef& d);
  void close(Float& f);
  void unfloat(const std::string& tid, const std::string& id);
  void raise(const std::string& tid, const std::string& id);
  void pinsChanged();
  void syncFloats();
  DevicePanel* panelOf(const std::string& id) const;  // in the chain or in its window
  CornerCard* fCornerCard = nullptr;
  std::string fCornerTrack;
  std::vector<ui::MenuItem> scoped(std::vector<ui::MenuItem> items);  // the entries run for the track the menu was opened for
  void changed(const DeviceState& s, const std::string& key);
  void delayChanged(DeviceState s, const std::string& key);
  std::string pidOf(const std::string& id, const std::string& key) const;
  void looks();
  void syncMods();                                       // the modulators inside the devices and the tab show the song's list
  void mapMod(const std::string& modId, SkRect from);
  std::string fMapMod;
  ui::View* fMapper = nullptr;
  void knobMenu(const DeviceState& s, const std::string& key, SkPoint at);
  void modMenu(const std::string& pid, SkPoint at, std::vector<ui::MenuItem> more);  // of a modulator's own dial
  void knobMenuMoving(std::vector<ui::MenuItem>& items, const DeviceState& s, const std::string& pid);
  std::vector<std::string> fHeldKnobs;
  double fLookBeat = -1, fLookT = -1, fBeatT = -1, fIdleT = -1;
  bool fModsMove = false;  // a shown dial has a modulator that moves: its picture goes on while the song stands
  void modsMoving();
  void addDevice(const DeviceDef& d, const std::string& preset = "");
  struct Chg { bool on = false, inst = false; std::string track, id, type, now, preset; fm::Value was; int swaps = 0; } fChg;
  void swapDevice(const DeviceDef& d, const std::string& preset = "");
  // One click in the Browser (Ilja, 26 Dec 2026): the instrument is swapped at once; an effect is added, and the next click puts
  // another in its place. A double-click keeps it and closes the Browser. False = that kind can't go on this track.
  struct Try { bool on = false; std::string track, id, type, preset; } fTry;
  std::string fAdded;  // the effect addDevice() made last
  bool tryDevice(const DeviceDef& d, const std::string& preset);
  void endTry();
  bool exchange(const std::string& id, const DeviceDef& d, const std::string& preset, std::string& now);  // now: its id from here on
  // what stood in a place, as it was left: a click on that device again brings its settings back
  struct Seen { fm::Value v; std::string preset; bool own = false; };  // own: the user turned something
  std::map<std::string, std::map<std::string, Seen>> fSeen;  // place, type
  std::map<std::string, std::string> fPlaces;                // an effect that came by a swap: the first one's id
  struct Gave { std::string at; fm::Value v; std::string preset; bool own = false; } fGave;  // the last one a click put there
  long fSongNo = -1;
  std::string placeOf(const std::string& id) const;
  bool plugTakes(const std::string& id, const DeviceDef& d, const std::string& preset);  // a plug-in already there only gets another of its presets
  bool untouched(const std::string& id) const;  // it is still what the last click gave
  void keepSettings(const std::string& id, const std::string& next);
  void pickDevice(const DeviceDef& d, const std::string& preset);  // a double-click, Enter or Add in the browser
  void showPreset(const std::string& id, const std::string& preset);  // the device just put into the song has it
  void dragDevice(const std::string& id, int phase, SkPoint win, bool copy);
  void dragSome(const std::vector<std::string>& ids, const std::string& what, int phase, SkPoint win, bool copy);
  void moveSome(int from, const std::vector<std::string>& ids, int to, const std::string& before, bool note, bool copy);
  bool overLibrary(SkPoint win);
  void keepInLibrary(const std::vector<std::string>& ids);
  std::vector<std::string> fPicks;
  std::string fPickFrom;  // where a range begins
  std::vector<ChainGroup> fGroups;
  std::vector<ChainGroup> groupsNow() const;
  const ChainGroup* groupOf(const std::string& group) const;
  bool folded(const std::string& group) const;
  std::vector<std::string> order() const;  // the shown devices' ids
  void showPicks();
  bool hasKeys() const;  // the keyboard is with the devices, not in the browser
  void copyDevices(const std::vector<std::string>& ids);
  void pasteDevices(const std::string& after);
  void duplicateDevices(const std::vector<std::string>& ids);
  void deleteDevices(const std::vector<std::string>& ids);
  void switchDevices(const std::vector<std::string>& ids, int on = -1);
  void foldDevices(const std::vector<std::string>& ids, bool fold, const std::string& at = "");
  bool anyOpen(const std::vector<std::string>& ids) const;
  void foldItems(std::vector<ui::MenuItem>& items, const std::vector<std::string>& ids);
  std::vector<ui::MenuItem> pickedMenu();
  std::vector<ui::MenuItem> withGroup(std::vector<ui::MenuItem> items, const std::string& id);
  bool fLibOn = false, fLibIn = false;
  SkRect fLibAt = SkRect::MakeEmpty();
  void dragNew(const DeviceDef& d, const std::string& preset, int phase, SkPoint win);  // out of the browser: 1 it moves, 2 let go, 3 given up
  bool overRow(SkPoint win) const;
  int landing(SkPoint win, bool note);  // the gap of the row it would land in, -1 = none here
  void dragMark(SkPoint win, SkRect mark, bool line, SkColor col, const std::string& text);
  void dragEnd();
  std::function<void()> fDragOn;  // the last step again: the row scrolled under the hand
  DragMark* fDrag = nullptr;
  std::map<std::string, fm::Value> fModeWas;  // "track/device/type": how a mode was left
  void pickTrack();
  bool fFolded = false;
  void browserHeight(float h);
  float browserRoom(bool withDevices) const;
  // the browser in a window of its own: the same view, moved over; closed, it is back in the dock (hidden)
  BrowserWindow* fBrowserWin = nullptr;
  bool fFloat = false;             // where it opens
  SkSize fFloatSize{0, 0};         // 0 = made to fit
  void showBrowser(bool on);
  void floatBrowser(bool on);
  enum class Place { Drawer, Side, Window };
  Place place() const { return fBrowserWin ? Place::Window : fBrowserSide ? Place::Side : Place::Drawer; }
  Place wanted() const { return fFloat ? Place::Window : sideHost && sideHost() ? Place::Side : Place::Drawer; }
  void placeBrowser(Place to);
  BrowserSide* fBrowserSide = nullptr;
  bool fRight = false;
  int edgeAt(SkPoint win) const;           // a window let go there becomes the panel: -1 left, 1 right, 0 no
  void showEdge(int edge);                 // the place it would take, while it is in the hand
  DragMark* fEdge = nullptr;
  float fSideW = kSideW, fSideH = 600;
  void sideSaved();
  ui::View* fQuick = nullptr;
  ui::View* fSketchPick = nullptr;
  void syncSketch();
  void setSketch(const std::string& id);  // on the shown track; "" = one that fits is chosen for it
  int fQuickNo = 0;
  void openQuick(std::unique_ptr<QuickAdd> q, SkPoint at);
  std::string beforeAt(float x) const;
  void floatSaved();
  void pullBrowser(SkPoint at, SkPoint grab, bool done);
  SkSize browserSpace() const;
  std::function<void(const DeviceDef&, const fm::Value&)> fChosen;
  // a "+" in the chain was pressed: where the next device from the browser goes (until the browser closes)
  struct Insert { bool on = false, note = false; std::string before; bool used = false, plug = false; } fInsert;
  void insertAt(bool note, const std::string& before, bool plug);  // the whole browser for that place
  std::function<void()> fAskDone;
  void fxOnOff();
  // the effects list changed: one step, a new scene; label = what Undo calls it
  void editFx(const std::function<void(std::vector<fm::Value>&)>& f, const char* label = nullptr);
  void writeFx(std::vector<std::pair<int, fm::Value>> perTrack, const char* label);
  OwnPresets fOwn;
  MacroPanel* fMacros = nullptr;
  void syncMacros();
  fm::Value deviceValue(const std::string& id) const;  // the device as the song holds it
  void ownSave(const DeviceState& s, const std::string& name);
  void ownApply(const std::string& id, const std::string& name);
  void putDevice(const std::string& id, const fm::Value& v, const std::string& preset);
  TrackStrip* fStrip = nullptr;
  std::vector<std::string> fDowns;  // the shown track's effects that turn it down
  void stripTrack();
  View* fMain = nullptr;
  void put(const char* key, const fm::Value& v, bool reload);
  std::string shape() const;
  static std::vector<DeviceState> shownDevices(const fm::Value& t);  // ids and types of the shown devices
  void later();
 public:
  void flush();  // a waiting dial value goes into the song now
 private:
  struct Pending { bool on = false; int track = -1; std::string key; fm::Value v; bool scene = false; } fPending;
  double fFlushAt = 0;
  void wake(double now) override;
  bool tick(double now) override;
  std::string fShape;
  bool fDirty = false;
  bool onMaster() const { return cur() >= 0 && (size_t)cur() < fTracks.size() && isMaster(trackValue()); }  // the Master's effects show
  fm::Value trackValue() const { return fTracks.at((size_t)cur()); }
  DeviceHost fHost;
  fm::Value fTracks;
  struct Starts { fm::Value clips; std::string src, only; std::vector<double> at; };
  std::map<std::string, Starts> fStarts;  // a Volume Shaper's id: where the notes start its curve, read again when they change
  int fTrack = -1;
  ui::Button* fTrackBtn = nullptr;
  ui::Label* fInfo = nullptr;
  BrowserDrawer* fBrowser = nullptr;
  DeviceChain* fChain = nullptr;
  ModulatorsView* fMods = nullptr;
  std::string fModsFor;
  struct Drawer { std::string name; ui::View* page; ui::Button* btn; };
  std::vector<Drawer> fDrawers;
  std::string fDrawerOn;
  ChainPlus* fArrow = nullptr;
  View *fClipBtns = nullptr, *fClipRow = nullptr;
  ui::Button *fClipB = nullptr, *fTrackB = nullptr;
  ui::Label* fClipName = nullptr;
  bool fHasClip = false, fClipOn = false;
  void sideRoom();
  bool browserCard(const SkRect& r) const;  // this card is the open Browser
  View *fBar = nullptr, *fDrawerBtns = nullptr, *fDrawerBox = nullptr;
  float fLastL = -1, fLastR = -1;
};

}  // namespace fn::dev
