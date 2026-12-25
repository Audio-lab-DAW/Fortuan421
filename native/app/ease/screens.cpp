// Fortuan Native: screens on the number keys (Ilja, 24 Dec 2026, number 45). A screen is what the window shows: the view, the
// Mixer, the devices, the Browser and its tab, the Map, the note editor, the zoom and the place. Alt + 1 to 9 brings one back,
// Alt + Shift + 1 to 9 keeps what is shown now. Nine of them, with names, in the settings (view.screens) and not in the song.
#include <algorithm>
#include <cctype>
#include <memory>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/safe_text.h"
#include "devices/browser.h"
#include "devices/dock.h"
#include "ease/daw_util.h"
#include "ease/ease.h"
#include "frame/frame.h"
#include "mixer/mixer.h"
#include "pianoroll/piano_roll.h"

namespace fn::ease {
using frame::Json;
using ui::MenuItem;

namespace {
constexpr int kScreens = 9;
constexpr const char* kPref = "view.screens";

Json list(AppCore* ap) {
  Json j = ap->frame().prefs.get(kPref);
  if (j.type != Json::Arr) j = Json::array();
  j.a.resize(kScreens);
  return j;
}
bool on(const Json& s, const char* k) { const Json* j = s.find(k); return j && j->boolean(); }
bool browsing(AppCore* ap) { return ap->devicesDock() && !ap->devicesDock()->hidden() && ap->devicesDock()->browserOpen(); }

Json shown(AppCore* ap) {
  Screen* A = ap->arrangement();
  const ui::ArrView& v = A->view();
  Json s = Json::object();
  s.set("mode", (int)A->mode());
  s.set("mixer", !A->mixer()->hidden());
  s.set("devices", ap->devicesOn());
  s.set("browser", browsing(ap) ? (int)ap->devicesDock()->browser()->tab() : -1);
  s.set("map", A->mapShown());
  s.set("notes", A->pianoRoll()->isOpen());
  s.set("x", v.x0);
  s.set("ppb", v.ppb);
  s.set("y", (double)v.y0);
  s.set("tall", (double)v.scale);
  s.set("lanes", (double)v.laneH);
  return s;
}

void bring(AppCore* ap, const Json& s) {
  Screen* A = ap->arrangement();
  ap->showArrangement(true);
  if (const int m = std::clamp((int)s.getNum("mode"), 0, 2); m != (int)A->mode()) A->setMode((Screen::Mode)m);
  // the note editor first: opening it moves the view
  ui::PianoRoll* R = A->pianoRoll();
  if (!on(s, "notes")) { if (R->isOpen()) R->close(); }
  else if (!R->isOpen()) {  // of the selected clip, else of the first one with notes on the selected track
    bool open = false;
    for (const std::string& id : A->selected()) if (!open) open = A->openPianoRoll(id);
    if (const song::Song* S = A->song(); !open && S && A->selTrack >= 0 && A->selTrack < (int)S->tracks.size()) {
      std::string first;
      for (const song::Clip& c : S->tracks[A->selTrack].clips) if (c.midi) { first = c.id; break; }
      if (!first.empty()) A->openPianoRoll(first);
    }
  }
  const int tab = (int)s.getNum("browser", -1);
  if (tab < 0) { if (browsing(ap)) ap->devicesDock()->closeBrowser(); }
  if (ap->devicesOn() != on(s, "devices")) ap->showDevices(on(s, "devices"));
  if (tab >= 0 && tab <= (int)dev::BrowserDrawer::Splice && !(browsing(ap) && ap->devicesDock()->browser()->tab() == tab)) ap->showBrowserTab(tab);
  if (A->mapShown() != on(s, "map")) A->showMap(on(s, "map"));
  if (A->mixer()->hidden() == on(s, "mixer")) A->toggleMixer();
  ui::ArrView& v = A->view();
  v.ppb = std::clamp(s.getNum("ppb", v.ppb), 0.05, 2000.0);
  v.x0 = std::max(0.0, s.getNum("x"));
  v.scale = (float)std::clamp(s.getNum("tall", 1), 0.2, 8.0);
  v.laneH = (float)std::clamp(s.getNum("lanes", 40), 16.0, 400.0);
  A->rowsChanged();
  v.y0 = (float)std::max(0.0, s.getNum("y"));
  A->viewChanged();
  ap->ui().invalidateAll();
}

std::string nameOf(const Json& s) { return s.get("name"); }

void write(AppCore* ap, Json j) { ap->frame().prefs.set(kPref, std::move(j)); }

std::string keyOf(AppCore* ap, const std::string& id) { return ap->frame().cmds.keyText(id); }
void tell(AppCore* ap, const std::string& t, int kind) { ap->ui().notify("screens", t, kind, {}, 3); }

void keep(AppCore* ap, int i) {
  if (!ap->arrangement()->song()) { tell(ap, "Open a song first", 0); return; }
  Json j = list(ap);
  const std::string name = nameOf(j.a[i]);  // kept again: the name stays
  const bool was = !j.a[i].isNull();
  j.a[i] = shown(ap);
  if (!name.empty()) j.a[i].set("name", name);
  write(ap, std::move(j));
  const std::string no = std::to_string(i + 1), key = keyOf(ap, "view.screen" + no);
  tell(ap, std::string(was ? "Kept anew" : "Kept") + ": screen " + no + (name.empty() ? "" : " (" + name + ")") + (key.empty() ? "" : ". " + key + " brings it back"), 1);
}

void bringNo(AppCore* ap, int i) {
  const Json s = list(ap).a[i];
  const std::string no = std::to_string(i + 1);
  if (s.isNull()) {
    const std::string key = keyOf(ap, "view.screenKeep" + no);
    tell(ap, "Screen " + no + " is empty. " + (key.empty() ? "View > Screens keeps" : key + " keeps") + " what is shown now there", 0);
    return;
  }
  bring(ap, s);
}

// the list: every screen with what can be done with it
void openList(AppCore* ap) {
  const Json j = list(ap);
  std::vector<MenuItem> v;
  MenuItem h;
  h.label = "Screens";
  h.head = true;
  v.push_back(h);
  for (int i = 0; i < kScreens; ++i) {
    const std::string no = std::to_string(i + 1);
    const bool full = !j.a[i].isNull();
    MenuItem m;
    m.label = no + "  " + (full ? (nameOf(j.a[i]).empty() ? "Screen " + no : nameOf(j.a[i])) : "Empty: keep what is shown now");
    m.shortcut = std::string("=") + (full ? "view.screen" : "view.screenKeep") + no;
    if (!full) m.run = [ap, i] { keep(ap, i); };
    else {
      auto add = [&](const char* l, std::function<void()> f, const std::string& key = "", bool danger = false) { MenuItem k; k.label = l; k.run = std::move(f); k.shortcut = key; k.danger = danger; m.kids.push_back(std::move(k)); };
      add("Bring it back", [ap, i] { bringNo(ap, i); }, "=view.screen" + no);
      add("Keep what is shown now here", [ap, i] { keep(ap, i); }, "=view.screenKeep" + no);
      add("Name…", [ap, i, no] {
        ui::askText(ap->ui(), "Name of screen " + no, nameOf(list(ap).a[i]), [ap, i](const std::string& t) {
          Json j = list(ap);
          if (j.a[i].isNull()) return;
          j.a[i].set("name", utf8::cut(t, 40));
          write(ap, std::move(j));
        });
      });
      add("Remove", [ap, i] { Json j = list(ap); j.a[i] = Json(); write(ap, std::move(j)); }, "", true);
    }
    v.push_back(std::move(m));
  }
  const SkRect w = ap->arrangement()->winRect();
  ui::openMenu(ap->ui(), std::move(v), {w.centerX() - 130, w.top() + 60});
}

// the commands carry the names: the menu bar, the palette and the key list show them
void titles(AppCore* ap) {
  const Json j = list(ap);
  frame::Registry& R = ap->frame().cmds;
  for (int i = 0; i < kScreens; ++i) {
    const std::string no = std::to_string(i + 1), name = nameOf(j.a[i]);
    const std::string t = "Screen " + no + (name.empty() ? "" : ": " + name);
    const frame::CommandDef* d = R.find("view.screen" + no);
    if (!d || d->title == t) continue;
    frame::CommandDef c = *d;
    c.title = t;
    R.add(std::move(c));
  }
}
}  // namespace

void installScreens(AppCore& app) {
  AppCore* ap = &app;
  frame::Registry& R = app.frame().cmds;
  app.frame().prefs.define(kPref, Json::array());
  auto C = [&R](const std::string& id, const std::string& title, const char* words, std::function<void()> run, std::function<bool()> enabled = nullptr) {
    frame::CommandDef c;
    c.id = id;
    c.title = title;
    c.group = "View";
    c.keywords = words;
    c.run = std::move(run);
    c.enabled = std::move(enabled);
    R.add(std::move(c));
  };
  for (int i = 0; i < kScreens; ++i) {
    const std::string no = std::to_string(i + 1);
    C("view.screen" + no, "Screen " + no, "screenset window layout workspace bring back", [ap, i] { bringNo(ap, i); });
    C("view.screenKeep" + no, "Keep what is shown now as screen " + no, "screenset window layout workspace save store", [ap, i] { keep(ap, i); });
  }
  C("view.screens", "Screens: keep, name or remove", "screenset window layout workspace list", [ap] { openList(ap); });
  titles(ap);
  app.frame().prefs.observe([ap](const std::string& id) {
    if (id != kPref) return;
    titles(ap);
    ap->host().menusChanged();
  });
}

}  // namespace fn::ease
