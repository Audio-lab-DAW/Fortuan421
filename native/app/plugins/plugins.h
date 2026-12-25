// Fortuan Native (task NUI stage 13): plug-ins (VST3, CLAP, and AU on the Mac) in the native app.
// 421Thalamus hosts the plug-ins (native/engine/plug/, linked in-process); this module is the app's side of it:
//   - PluginHost: the engine's plug-in commands (plugins, pluglist, plugparams, plugset, plugvals, plugpreset, editor)
//     as calls with answers on the UI thread, the scan list (kept in <settings>/plugins.json), safe mode, ARA switch.
//   - pluginDef(): a plug-in's parameters as a device description, so the one panel engine (devices/panel.h) draws it.
//   - PluginDevice: the device panel of one loaded plug-in (parameters by group as tabs, presets top left, the plug-in's
//     own texts on the dials), its Remote Controls (Bitwig-style pages of 8 mappable dials) and the editor window button.
//   - EditorFrame: the in-app window for the plug-in's own editor (tab with name, zoom menu, close; corner grip). The
//     plug-in's view is a borderless panel the engine places over the frame's hole (screen points from Host::screenPoint).
//   - PluginsWindow: the scan list (found plug-ins, the ones that failed and why), the plug-ins of the open song.
// Values flow by events: a plug-in's own edits ({"ev":"plug"} begin/end/restart/preset) ask for the changed values;
// nothing polls while nothing happens (Ilja's CPU rules).
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "core/ui/live_sign.h"
#include "core/ui/widgets.h"
#include "devices/catalog.h"
#include "devices/panel.h"
#include "devices/plug_presets.h"
#include "frame/json.h"
#include "song/engine.h"

namespace fn::plug {
using frame::Json;

// ---- the scan list --------------------------------------------------------------------------------------------------
struct Found {
  std::string name, vendor, version, path, uid, cats;
  bool inst = false, fx = false, ara = false;
};
std::string formatOf(const std::string& path);         // "vst3", "clap" or "au" (its path is "au:" and a code)
const char* formatName(const std::string& format);     // "VST3", "CLAP", "AU"
std::vector<std::string> formatsHere();                // those this system has, the one to prefer first
struct Failed {
  enum Kind { Intel, Slow, Crash, Other };
  std::string path, why;
  Kind kind = Other;
};
struct ScanList {
  std::vector<Found> plugins;  // instruments and effects, sorted by name
  std::vector<Failed> bad;
  std::vector<std::string> folders;
  std::map<std::string, std::string> files;  // every file looked at and when it last changed: unchanged ones need no second look
  std::string hostArch;
  double seconds = 0;
  int64_t when = 0;            // of the last look (Unix time)
  int looked = 0;              // how many files it opened
  bool empty() const { return plugins.empty() && bad.empty(); }
};
ScanList parseScan(const Json& answer, const ScanList* before = nullptr);  // the 'plugins' command's answer; before: what is known of files that did not change
Json scanToJson(const ScanList& l);
ScanList scanFromJson(const Json& j);
const char* failKindName(Failed::Kind k);

// ---- one loaded plug-in's parameters -----------------------------------------------------------------------------------
struct Param {
  uint32_t id = 0;
  std::string name, unit, text;
  double def = 0, v = 0;  // 0..1 (VST3 normalised)
  int steps = 0;          // 0 = continuous, 1 = on/off
  bool ro = false, bypass = false, automatable = true;
};
struct PresetRef {
  int i = 0;
  std::string name;
  bool file = false;  // a preset file (else the plug-in's program list)
  std::string ref;    // its name from start to start (host/plugin_api.h presetRefs); a device's preset id
};
struct Value { uint32_t id; double v; std::string text; };
struct Loaded {  // pluglist entry: an instance of the open song
  std::string key, name, vendor;
  bool inst = false;
};

// ---- the engine side --------------------------------------------------------------------------------------------------
class PluginHost {
 public:
  explicit PluginHost(song::Engine& e, std::string settingsDir = "");
  ~PluginHost();
  song::Engine& engine() { return fE; }

  // safe mode (the app started after a crash, AppFrame::safeMode): nothing loads, scans or opens
  void setSafeMode(bool on);
  bool safeMode() const { return fSafe; }
  bool windows() const { return fE.pluginWindows(); }

  // the scan (each file in a child process, a few side by side); folders empty = the system's plug-in folders and `more`
  using Done = std::function<void(const std::string& err)>;
  void scan(Done done, const std::vector<std::string>& folders = {});  // opens every file
  void look(Done done, const std::string& again = "");                 // only the new and changed ones (and the file `again`)
  bool scanning() const { return fScanning; }
  struct Progress { int done = 0, all = 0; std::string name; };
  const Progress& progress() const { return fProg; }
  const std::vector<std::string>& news() const { return fNews; }       // the names the last look added to a list that was there
  const ScanList& list() const { return fList; }
  void watch(void* owner, std::function<void()> moved) { fWatch[owner] = std::move(moved); }  // progress, or another list
  void unwatch(void* owner) { fWatch.erase(owner); }
  // what the user chose in Settings > Plug-ins
  void choose(std::set<std::string> formats, std::vector<std::string> more, bool everyFormat);
  const std::set<std::string>& formats() const { return fFormats; }    // the ones in use
  const std::vector<std::string>& more() const { return fMore; }       // folders besides the system's
  std::function<void(std::function<void(const std::string&)>)> pickFolder;  // the system's window to choose a folder
  std::function<void(std::vector<std::string>)> onMore;                // the user changed the folders
  static PluginHost* current();                                        // the app's one (the Settings page asks it)
  void setList(ScanList l);  // tests; saved to plugins.json
  std::function<void(const ScanList& was)> onList;                     // a look ended: list() is the new one
  const Found* find(const std::string& path, const std::string& uid) const;

  // ARA (Melodyne...): the first ARA plug-in on an audio track plays its clips (the song's scene marks it)
  void setAraClips(bool on);
  bool araClips() const { return fAra; }

  void loaded(std::function<void(std::vector<Loaded>, std::string err)> done);
  void params(const std::string& key, std::function<void(std::vector<Param>, std::vector<PresetRef>, std::string err, std::string cameWith)> done);  // cameWith: the preset its device was made with, "" = none
  void set(const std::string& key, uint32_t id, double v, std::function<void(std::vector<Value>)> done = {});
  void values(const std::string& key, std::function<void(std::vector<Value>, bool all)> done);
  void preset(const std::string& key, const std::string& ref, std::function<void(std::vector<Value>, std::string err)> done);
  std::function<double(const std::string& key)> zoomOf;             // the size its window had last (the song keeps it), 0 = its own
  std::function<void(const std::string& key, double z)> keepZoom;
  // how the user wants a plug-in's window, by its name, in every song: {z: zoom, drag: "zoom", w, h: its size at 100 %}
  // A window the app opened by itself (it follows its track) is no hand on the plug-in: what the plug-in reports while it
  // loads stays no edit of the song, and so does the window going away with its track.
  void quietWindow(const std::string& key) { if (fWindows.count(key)) fQuiet.insert(key); }
  std::function<int(const std::string& key)> onOf;                  // its device in the song: 1 on, 0 off, -1 none
  std::function<void(const std::string& key, bool on)> setOn;
  std::function<Json(const std::string& name)> lookOf;
  std::function<void(const std::string& name, const Json& look)> keepLook;
  void state(const std::string& key, std::function<void(std::string)> done);  // "" = could not be read
  void load(const std::string& key, const std::string& state, std::function<void(std::string err)> done);  // all its settings at once
  static constexpr const char* kListenKey = "listen";  // the instance a click in the Browser is heard through: it is in no song
  // editor: action open|close|frame|size|zoom|behind|front|app (the engine's "editor" command); args add x,y,w,h,show,zoom,...
  void editor(const std::string& key, const std::string& action, Json args, std::function<void(const Json&)> done = {});

  // events from the engine (UI thread): a plug-in edited itself (k = begin|end|restart|preset|state) or its window closed
  struct Listener {
    std::function<void(const std::string& k, uint32_t id)> plug;
    std::function<void(bool open, int w, int h)> editor;
  };
  void listen(const std::string& key, void* owner, Listener l);
  void unlisten(void* owner);

  // ---- a plug-in's own settings (one text only it can read; the song keeps it, song/plugs.cpp). A plug-in that was touched
  // (a parameter, a preset, its window) is asked for them once it rests; nothing asks while nothing changes.
  // byItself: it reported a change while it was still loading, without a window and without the user: no edit of the song
  std::function<void(const std::string& key, const std::string& state, bool byItself)> onState;
  std::function<void(const std::string& key)> onWindow;  // a plug-in's window opened
  std::function<void()> onTouched;       // something is waiting to be asked: call readTouched() in a moment
  std::function<void(const Json& event)> onAra;  // task ARA: an ARA plug-in reports ({"ev":"ara",...}; plugins/ara_host.h)
  void touched(const std::string& key);
  bool anyTouched() const { return !fTouched.empty(); }
  void readTouched();                    // asks now, the answers come to onState
  bool settle(double seconds = 3);       // asks also the plug-ins with an open window and waits for the answers (before a save)

  // what stands between the plug-in panels and the user: a covering layer (a menu, Settings...) or the app in the back
  void setAppShown(bool shown);
  int linesSent() const { return fSent; }  // tests
  std::string lastLine() const { return fLast; }

 private:
  friend class AraHost;  // task ARA: sends the "ara" command (plugins/ara_host.h)
  void send(Json cmd, std::function<void(const Json&)> done);
  void event(const std::string& line);
  void save();
  void offer();            // the list to the browser and the menus
  void start(Json cmd, const std::map<std::string, std::string>& known, Done done);
  void moved() { auto w = fWatch; for (auto& x : w) if (fWatch.count(x.first)) x.second(); }
  std::set<std::string> fFormats;
  std::vector<std::string> fMore, fNews;
  bool fEvery = false;
  Done fNext;              // a look that was asked for while one runs: it starts after it
  Progress fProg;
  std::map<void*, std::function<void()>> fWatch;
  song::Engine& fE;
  std::string fDir;
  ScanList fList;
  bool fSafe = false, fScanning = false, fAra = false, fShown = true;
  int fSent = 0;
  std::string fLast;
  std::set<std::string> fTouched, fWindows;  // changed since the last read; windows open now
  std::set<std::string> fItself;             // of fTouched: only by the plug-in itself, while it was loading
  std::set<std::string> fQuiet;              // of fWindows: opened by the app itself with its track, not by a hand
  bool handOn(const std::string& key) const { return fWindows.count(key) && !fQuiet.count(key); }
  void windowGone(const std::string& key);
  bool byItself(const std::string& key) const { return !handOn(key) && (!fTouched.count(key) || fItself.count(key)); }
  int fReading = 0;
  void readState(const std::string& key);
  struct L { std::string key; void* owner; Listener l; };
  std::vector<L> fListen;
};

// a plug-in's parameters as a device description (type "vst3", family Plugin): groups by name prefix become tabs,
// on/off parameters a switch, the rest dials (0..1, the plug-in's own texts are put on the dials by PluginDevice)
// the found plug-ins as the browser and the menus offer them; one that is there in several formats once (every = each of them)
std::vector<dev::DeviceDef> browserDefs(const ScanList& l, const std::set<std::string>& formats = {}, bool every = false);
dev::DeviceDef pluginDef(const std::string& name, const std::string& vendor, bool inst, const std::vector<Param>& ps,
                         const std::vector<PresetRef>& presets);
void takePresets(dev::DeviceDef& d, const std::vector<dev::PlugPreset>& v);  // those it does not have yet
std::string groupOf(const std::string& paramName, const std::vector<std::string>& names);

// ---- Remote Controls: pages of 8 dials, each mapped to a parameter id (-1 = empty) ----------------------------------------
struct RcPage {
  std::string name;
  int ids[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
};
struct RcState {
  int pg = 0;
  std::vector<RcPage> pages;
  Json toJson() const;            // the page's rc = {pg, pages:[{n, s:[id x8]}]}
  static RcState fromJson(const Json& j);
  static RcState defaults(const std::vector<Param>& ps);  // one page per group, its first 8 parameters
};

class EditorFrame;

// the device panel of one loaded plug-in
class PluginDevice : public ui::View {
 public:
  PluginDevice(PluginHost& host, Loaded who);
  ~PluginDevice() override;
  const std::string& key() const { return fWho.key; }
  bool ready() const { return fPanel != nullptr; }
  dev::DevicePanel* panel() const { return fPanel; }
  const std::vector<Param>& params() const { return fParams; }
  RcState& rc() { return fRc; }
  void showRc(bool on);
  bool rcShown() const { return fRcOn; }
  void setMapping(bool on);   // Map: the next parameter touched goes into the selected Remote Controls slot
  bool mapping() const { return fMapping; }
  void selectSlot(int s);
  void setRcPage(int p);
  void openEditor();
  void applyValues(const std::vector<Value>& vals);  // from the plug-in (no echo back)
  std::string describe() const override { return "plug-in " + fWho.name; }
  std::function<void(const RcState&)> onRcChanged;   // the song keeps rc (t.inst.rc / fx.rc)
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool tick(double now) override;

 private:
  void build(std::vector<Param> ps, std::vector<PresetRef> pr, const std::string& err);
  void buildRc();
  void refreshRc();
  std::string dialText(uint32_t id, double v) const;
  PluginHost& fH;
  Loaded fWho;
  std::vector<Param> fParams;
  std::map<uint32_t, size_t> fIdx;
  std::unique_ptr<dev::DeviceDef> fDef;
  dev::DeviceHost fDH;
  dev::DevicePanel* fPanel = nullptr;
  ui::Label* fStatus = nullptr;
  View *fRcView = nullptr, *fRcDials = nullptr, *fRcPages = nullptr;
  ui::Button *fRcBtn = nullptr, *fMapBtn = nullptr;
  std::vector<ui::Dial*> fRcD;
  RcState fRc;
  bool fRcOn = true, fMapping = false, fEditing = false;
  int fSlot = 0;
};

// the plug-in's own editor inside the app: a tab (name, zoom %, close) over a hole the engine fills with the plug-in's view
class EditorFrame : public ui::View {
 public:
  EditorFrame(PluginHost& host, std::string key, std::string name, int w, int h, bool room);
  ~EditorFrame() override;
  const std::string& key() const { return fKey; }
  SkSize hole() const { return {(float)fPW, (float)fPH}; }  // the plug-in's view in the screen's points
  SkRect holeRect() const;                                  // the same in this view, at any Interface size
  void fitTo(SkSize space) override;
  double zoom() const { return fZoom; }
  void setZoom(double z, bool keep = true);  // keep = false: in the middle of a drag
  void begin(double songZoom);        // just opened: as the user left it, and not bigger than the app
  bool dragZooms() const { return !fRoom || fDragZooms; }  // the corner: the whole picture, or more room in the plug-in
  void setDragZooms(bool on);
  std::vector<ui::MenuItem> sizes();          // what the gear shows
  void setHoleSize(int w, int h);    // the plug-in resized itself, or answered a size
  void place();                       // tell the engine where the hole is now (after a move / layout)
  void setOver(std::vector<SkRect> over);  // what lies over it (menus, windows): there the plug-in's own window lets the app show
  void close();                       // by hand (the X, its picture in the device): onShut, then it goes
  void hideAway();                    // it goes without a word: its track is not shown now
  std::function<void()> onClosed;
  std::function<void()> onShut;
  bool follows = false;               // opened from its device: it comes and goes with its track
  void fly(bool on);                  // while the opening animation runs the plug-in's own view waits
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  void paintOver(SkCanvas* c, const ui::Ctx& x) override;
  void wake(double now) override;
  Cursor cursorAt(SkPoint p, uint32_t) const override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string describe() const override { return "editor " + fName; }
  Json lastFrame() const { return fSentFrame; }  // tests

 private:
  PluginHost& fH;
  std::string fKey, fName;
  int fPW, fPH;
  bool fRoom, fDragZooms = false, fFly = false;
  void keepLook();
  bool addPresets();   // the preset arrows in the pill, once the plug-in is read and has presets
  void stepPreset(int d);
  int fPresetTries = 0;
  bool fPresets = false;
  void keepSize();
  void opened();                      // the next step of begin(), after each answer
  SkSize mostInApp() const;           // the biggest view a window of the app can hold, in the screen's points
  void refit();
  void tuckIn();
  std::pair<SkSize, SkSize> fRefitted{{0, 0}, {0, 0}};  // the view and the app's window it was last fitted for
  SkSize fAppSize{0, 0};
  SkSize roomInApp() const;           // the biggest view that fits in the app from where the window stands, in the screen's points
  double fLookZ = 0, fKeptW = 0, fKeptH = 0;
  int fOpening = 0;
  bool fChosen = false, fKeepSize = false;
  void ask(const std::string& action, Json a, bool keep);  // one at a time; the newest waits for the answer
  bool fAsked = false, fWaits = false, fNextKeep = false;
  std::string fNext;
  Json fNextArgs;
  std::shared_ptr<bool> fAlive = std::make_shared<bool>(true);
  double fZoom = 1;
  Json fSentFrame;
  bool fGrip = false, fMove = false;
  SkPoint fDown{0, 0};
  SkSize fGripStart{0, 0};
  double fGripZoom = 1, fGripAt = 1;
  float fBarW = 0;  // what the row on top needs
  ui::WinTab* fPill = nullptr;
  float fPillAt = 0;  // where the window stood when its pill was placed
  std::vector<SkRect> fOver;
  SkSize fSized{0, 0};
};

// the plug-ins window: the open song's plug-ins, everything the scan found, what failed and why, Scan again
class PluginsWindow : public ui::View {
 public:
  explicit PluginsWindow(PluginHost& host);
  void refresh();  // rebuild from the host's list (and ask the engine what is loaded)
  std::function<void(const Found&)> onAdd;    // a found one goes onto the selected track, an instrument onto a new track
  std::function<void(const Loaded&)> onOpen;  // a plug-in of the song: show its device panel
  std::function<void()> onClose;
  std::string describe() const override { return "plug-ins window"; }
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }

 private:
  void rebuild(const std::vector<Loaded>& loaded, const std::string& err);
  PluginHost& fH;
  ui::Button* fScanBtn;
  ui::SignView* fRadar;
  ui::Label* fInfo;
  ui::ScrollView* fScroll;
};

// opens the windows above as layers of the app window
ui::View* openPluginsWindow(ui::Window& w, PluginHost& h, std::function<void(const Found&)> add = {});
void openPluginEditor(ui::Window& w, PluginHost& h, const Loaded& who, std::function<void(EditorFrame*)> opened = {}, std::function<void()> failed = {});
// The window grows out of `from` (its device's picture) to where it stands; pic draws the plug-in into a rectangle.
void flyOpen(ui::Window& w, SkRect from, EditorFrame* to, std::function<void(SkCanvas*, const SkRect&)> pic);  // the plug-in's own window in the app
ui::View* openPluginDevice(ui::Window& w, PluginHost& h, const Loaded& who);

}  // namespace fn::plug
