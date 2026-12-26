// Fortuan Native: no song is open (Ilja, 23 Dec 2026). After ✕ on the last tab the window is plain grey, as in other DAWs:
// no tracks, devices, transport or tab, until a project is made or opened (start screen, menu bar, keys, a dropped .421).
// The arrangement is hidden and holds a song without tracks, so nothing in the app has to do without one. Commands that
// work on a song are off meanwhile: keys, palette and menu bar all ask Registry::allowed.
#include <set>

#include "core/app_core.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "json.h"

namespace fn {
namespace {
class EmptyWindow : public ui::View {
 public:
  std::function<void()> start;
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    SkPaint p;
    p.setColor(x.th.flat ? x.th.strip : x.th.light ? 0xffb6b6b8 : 0xff3d3d3f);
    c->drawRect(bounds(), p);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down && e.button == 0 && e.clicks == 2 && start) start();
    return e.kind == PointerEvent::Down;
  }
  std::string describe() const override { return "No song"; }
};

// what still works with no song open: the app itself, its settings, and every way to get a song
bool worksWithout(const std::string& id) {
  static const std::set<std::string> yes = {
      "file.start", "file.open", "file.importDawproject", "file.importElectron", "project.new", "project.newDefault", "project.open",
      "project.openAutosave", "view.themeNext", "view.themePick", "view.zoomIn", "view.zoomOut", "view.zoomReset", "view.fullScreen",
      "view.hud", "view.performance", "view.settings", "view.notifications", "view.workshop", "view.whatIsChanged", "view.commandsTab",
      "view.controls", "view.moveButtons", "view.controlsReset", "view.night", "view.lightMode", "view.closeWindows", "view.push", "mixer.customise",
      "export.savePreset", "export.deletePreset", "hdr.window", "hdr.reset", "smp.addFolder", "smp.rescan", "edit.settingsSearch"};
  static const std::set<std::string> no = {"help.tour", "help.tutorial", "help.lessons", "help.assistant", "audio.splitStems", "audio.voiceAi", "plugins.add"};
  if (yes.count(id)) return true;
  if (no.count(id)) return false;
  for (const char* p : {"app.", "help.", "settings.", "audio.", "customise.", "theme.", "comfort.", "look.", "general.", "performance.",
                        "plugins.", "ctl.", "osc.", "workshop.", "bma.", "xlt."})
    if (id.rfind(p, 0) == 0) return true;
  return false;
}
}  // namespace

void AppCore::wireNoSong() {
  auto v = std::make_unique<EmptyWindow>();
  v->start = [this] { fFrame->cmds.run("file.start"); };
  fEmpty = fUi.root()->addChild(std::move(v));
  fEmpty->grow();
  fEmpty->setHidden(true);
  fEmpty->movesWindow = true;
  fFrame->noSong = [this] { return fNoSong; };
  fFrame->cmds.allowed = [this](const frame::CommandDef& c) { return !fNoSong || worksWithout(c.id); };
  // something was made all the same (a new track from the Push): that is a new song, and it shows
  auto before = fArr->onSongChanged;
  fArr->onSongChanged = [this, before] {
    if (fNoSong && !fTabBusy && fArr->song() && fArr->song()->dirty()) {
      leaveNoSong();
      fSessionLive = true;
      noteTab();
      showTabs();
    }
    if (before) before();
  };
}

bool AppCore::showNoSong() {
  auto none = std::make_unique<song::Song>();
  if (!none->openValue(fm::objWith(fm::objWith(fm::emptyObj(), fm::key("bpm"), fm::Value::num(120)), fm::key("tracks"), fm::emptyArr()), "Untitled")) return false;
  if (fDevices->browserWindow()) {  // the Browser itself stays: only its window goes
    fDevices->closeBrowser();
    fDevices->browserHome();
  }
  for (ui::View* l : fUi.layers()) if (!fUi.isNotice(l)) fUi.closeLayer(l);  // windows about the song that goes
  if (fKeys) {
    fKeys->capsLock(false);
    fKeys->setAway(true);
  }
  fTabBusy = true;
  const bool ok = fArr->openSong(std::move(none));
  fTabBusy = false;
  if (!ok) return false;
  fNoSong = true;
  fTabs.clear();
  fTab = 0;
  fSessionLive = true;
  fUi.focus(nullptr);
  showArrangement(false);
  fEmpty->setHidden(false);
  if (fCtl) fCtl->hub().appChanged();
  songOpened(true);
  noteSession();
  return true;
}

void AppCore::leaveNoSong() {
  if (!fNoSong) return;
  fNoSong = false;
  fEmpty->setHidden(true);
  showArrangement(true);
  if (fKeys) fKeys->setAway(false);
}

bool AppCore::menuEnabled(Command c) const {
  if (!fNoSong) return true;
  if (const char* id = menuCommand(c)) {
    const ui::View* f = fUi.focused();
    if ((c == Command::Undo || c == Command::Redo) && f && f->typing()) return true;  // a text field has its own
    return worksWithout(id);
  }
  switch (c) {
    case Command::SaveTemplate: case Command::Delete: return false;
    default: return true;  // cut, copy, paste and select all are for text fields; the rest is the app's own
  }
}

}  // namespace fn
