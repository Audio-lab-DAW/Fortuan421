// Fortuan Native (task NUI stage 3/4): the platform-independent app. The platform layer feeds it input and asks it to draw
// one frame into the window's single surface when needsFrame() says something changed.
// Stage 4: the content is the retained view tree (core/ui/), here the widget gallery; the contract with the platform stays.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "core/hud.h"
#include "core/text.h"
#include "core/ui/gallery.h"
#include "core/ui/view.h"
#include "arrange/arrange.h"
#include "devices/dock.h"
#include "ctl/controllers.h"
#include "ctl/song_model.h"
#include "frame/frame.h"
#include "ai/ai.h"
#include "files/files.h"
#include "platform/platform.h"
#include "plugins/plugins.h"

namespace fn {
namespace bench { class B1Runner; }

class AppCore {
 public:
  // startup = true: the first frame also runs the app frame's start-up (crash offer, session restore, start screen);
  // tests pass false.
  explicit AppCore(Host& host, int shapes = 2000, bool startup = true);
  // the toolkit test screens (widget gallery, shapes test): set only by the test programs (core/ui/test_screens.cpp,
  // CMake fn_testscreens); the app itself is built without them (Ilja 21 Dec 2026)
  static ui::Gallery (*testScreens)(ui::Window& w, int shapes);
  ~AppCore();

  static std::vector<Menu> menus();  // the native menu bar, same on every platform

  // Frame contract: draw only when needsFrame(now) is true. Everything is in points; scale = pixels per point.
  bool needsFrame(double now) const;
  // full = redraw everything (tests compare it with the dirty-area result)
  // task SPB: the first half of a frame, before the platform takes a drawable: animation ticks and layout. false = nothing
  // on the screen changed, so skip the frame (no drawable, no copy, no present).
  bool prepare(int widthPx, int heightPx, float scale, double now);
  void draw(SkCanvas* c, int widthPx, int heightPx, float scale, double now, bool full = false);
  void frameDone(const FrameTiming& t);
  // Settings > Performance > Frame limit: false = this display refresh is skipped (the platform asks after needsFrame)
  bool frameDue(double now) const { return fFrameLimit <= 0 || now - fDrawnAt >= 1.0 / fFrameLimit - 0.002; }
  const FrameStats& stats() const { return fStats; }

  // Input (all in points, UI thread).
  void pointer(const PointerEvent& e);
  void scroll(const ScrollEvent& e);
  void pinch(const PinchEvent& e);
  void key(const KeyEvent& e);
  void text(const TextEvent& e);
  void filesDropped(const std::vector<std::string>& paths, float x, float y);
  void command(Command c);
  void resized() { fUi.invalidateAll(); }
  // task NUI13: the window moved / the app went to the back: the plug-in panels follow / hide
  void windowMoved();
  void appShown(bool shown);
  void systemLookChanged();  // the computer went light or dark: the themes with two halves follow

  // the platform's quit button or menu: true = close now
  bool closeAsked() { return mayQuit(); }
  // what the listening stage does: the reference window's mode with the Settings' mono, swap and safety limiter
  void setListenMode(const std::string& mode) { fListenMode = mode; sendListen(); }
  void sendListen();

  // Test and HUD state.
  bool animating() const { return fG.shapes && fG.shapes->playing; }
  bool hudVisible() const { return fFrame->prefs.flag("performance.hud"); }
  frame::AppFrame& frame() { return *fFrame; }
  const std::string& typed() const { static const std::string none; return fG.name ? fG.name->value() : none; }  // the gallery's Name field
  const std::vector<std::string>& files() const { return fFiles; }
  int shapeCount() const { return fG.shapes ? fG.shapes->scene().count() : 0; }
  ui::Window& ui() { return fUi; }
  ui::Gallery& gallery() { return fG; }
  // stage 6: the arrangement (shown once a song is open, or View > Arrangement)
  ui::ArrangeScreen* arrangement() const { return fArr; }
  dev::DevicesDock* devicesDock() const { return fDevices; }
  void showDevices(bool on);  // the devices dock under the arrangement (Shift+D)
  void showArrangement(bool on);
  bool openSong(const std::string& path);   // false: not a song, or it could not be read (said in a notification)
  // a new, unsaved song from a start-screen template ("" = the plain one the app opens with); shows the arrangement
  bool newSong(const std::string& templateKey, double bpm = 120);
  plug::PluginHost& plugins() { return *fPlug; }  // stage 13: VST3 plug-ins
  // task NBM: the one-press benchmark B1 (sizes "light" | "normal" | "heavy" | "all")
  bench::B1Runner& bench() { return *fB1; }
  Host& host() { return fHost; }
  float lastScale() const { return fScale; }
  // stage 15: analysis and AI (assistant, Generate, stems, sample listening, Cortex models, mix checks)
  ai::AiServices* ai() const { return fAi.get(); }
  // stage 16: export, Save As, import audio, recording, the hand-over from the Electron app
  files::FileServices& fileServices() { return *fFiles2; }
  ctl::Controllers* controllers() { return fCtl.get(); }

  void endNow();                // the system or a script ends the app: unsaved changes into the autosave, then a clean end (no question)
 private:
  ai::SongBridge songBridge();
  // core/app_settings.cpp: the Settings rows reach the parts of the app they are about
  void wireSettings();
  void applyRates();
  void openAudioDevice(bool say);
  void songTick(bool leaving);  // autosave and the Time Machine's own snapshots; runs on edits and when the app goes back
  void keepUnsaved();           // another song opens: the unsaved changes go into the autosave
  bool mayQuit();               // false: it asks about unsaved changes first and quits after the answer
  double fFrameLimit = 0, fDrawnAt = -1;
  bool fInBack = false, fQuitOk = false;
  double fAutosaveT = -1, fSnapT = -1;
  uint64_t fAutosaveSeq = 0, fSnapSeq = ~0ull;
  // the Time Machine (core/app_settings.cpp): fSnapT = when the changes since the last version began, fSeenT = the last one
  bool keepVersion(const std::string& kind, const std::string& label);
  void versionTick();
  void songOpened();
  std::string versionsKey() const;
  void goBack(const frame::Snapshot& v, const std::string& data);
  void openVersion(const frame::Snapshot& v, const std::string& data);
  double fVersionDue = -1;  // when versionTick wants to look again: at a frame or a mouse move after that, no timer (an idle app draws nothing)
  double fSeenT = 0;
  uint64_t fSeenSeq = ~0ull;
  std::string fVersionsOf;  // the key the open song's last version was kept under
  bool fHadFile = false;    // the song had a file then
  std::string fListenMode = "stereo";
  bool fDim = false;  // the Mixer's Dim: speakers 15 dB down, until the app closes
  ui::View* fQuitAsk = nullptr;
  Host& fHost;
  TextKit fText;
  ui::Window fUi;
  ui::Gallery fG;
  ui::View* fGalleryRoot = nullptr;
  ui::ArrangeScreen* fArr = nullptr;
  std::unique_ptr<frame::HistoryModel> fHist;  // stage 8: the song's undo history for the history window
  dev::DevicesDock* fDevices = nullptr;
  bool fDevicesOn = true;
  ui::View* fArrBottom = nullptr;  // task WLP: the arrangement's transport bar + Map (under the dock)
  int fDevTrack = -1;
  bench::B1Runner* fB1 = nullptr;
  float fScale = 1;
  std::unique_ptr<frame::AppFrame> fFrame;  // after fUi: destroyed first
  std::unique_ptr<plug::PluginHost> fPlug;  // after fArr's engine is made; destroyed before the views
  void plugCovered();
  void feedDock();
  std::unique_ptr<ai::AiServices> fAi;      // after fFrame: destroyed before it
  std::unique_ptr<files::FileServices> fFiles2;  // after fFrame: destroyed before it
  std::unique_ptr<ctl::SongModel> fCtlModel;  // the controllers' view of the open song
  std::unique_ptr<ctl::Controllers> fCtl;  // after fFrame: destroyed first (goodbye to the Push)
  bool fStartup = false;
  FrameStats fStats;
  std::vector<std::string> fFiles;
};

}  // namespace fn
