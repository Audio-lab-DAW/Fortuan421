// Fortuan Native: the right-click menus of the two bars, entry by entry as in the old app (Quick actions on the logo, Play,
// Record, the tempo box), and "Hide the ..." / "Customise the ..." for every control of the bars.
// A hidden control keeps its key and command, and comes back from the logo's menu (Show again). The rules are settings
// (ui.hide.<id>, ui.name.<id>), so View › What is changed lists them and its Reset clears them.
#include <algorithm>
#include <cctype>
#include <cmath>

#include "arrange/arrange.h"
#include "mixer/mixer.h"
#include "arrange/bar_pics.h"
#include "arrange/frame_bars.h"
#include "core/ui/materials.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {

constexpr size_t kMaxName = 24;  // characters a renamed control may have

MenuItem entry(std::string label, std::function<void()> run, const char* key = "") {
  MenuItem m;
  m.label = std::move(label);
  m.run = std::move(run);
  m.shortcut = key;
  return m;
}
MenuItem head(std::string label) { MenuItem m = entry(std::move(label), {}); m.head = true; return m; }
MenuItem line() { return entry("-", {}); }

// asks for one line of text
class AskView : public Box {
 public:
  AskView(const std::string& title, const std::string& hint, const std::string& now, const std::string& holder, const std::string& ok,
          std::function<void(std::string)> done) : Box(Box::Panel2, ui::kWindowCorner, true), fTitle(title), fDone(std::move(done)) {
    question = true;
    width(340).padding(16).gap(10);
    outset = 12;
    add<Label>(title, 4, Label::Ink, 600);
    add<Label>(hint, 2, Label::Lab)->lines(2);
    field = add<TextField>(now, holder, 308.f);
    field->onEnter = [this](const std::string&) { finish(true); };
    View* r = add<View>();
    r->row().justify(2).gap(8);
    r->add<Button>("Cancel", [this] { finish(false); });
    r->add<Button>(ok, [this] { finish(true); })->setOn(true);
  }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Escape) return false;
    finish(false);
    return true;
  }
  std::string describe() const override { return fTitle; }
  TextField* field;

 private:
  std::string fTitle;
  void finish(bool ok) {
    auto done = fDone;
    std::string t = field->value();
    window()->closeLayer(this);
    if (ok) done(t);
  }
  std::function<void(std::string)> fDone;
};

std::string trimmed(std::string t) {
  const char* sp = " \t\r\n";
  size_t a = t.find_first_not_of(sp);
  if (a == std::string::npos) return "";
  t = t.substr(a, t.find_last_not_of(sp) - a + 1);
  size_t n = 0, i = 0;  // whole characters, not bytes
  while (i < t.size() && n < kMaxName) {
    ++i;
    while (i < t.size() && ((unsigned char)t[i] & 0xC0) == 0x80) ++i;
    ++n;
  }
  return t.substr(0, i);
}

}  // namespace

// ---- hide and rename

void ArrangeScreen::barControl(const std::string& id, const std::string& name, View* v, float w, bool keep, Button* b, bool grouped) {
  BarControl k;
  k.id = id;
  k.name = name;
  k.view = v;
  k.width = w;
  k.keep = keep;
  k.tip = v->tip;
  k.button = b;
  k.group = k.home = grouped ? v->parent() : nullptr;
  if (b) {
    k.text = b->label()->text();
    if (!b->onRightClick) {
      b->menuMark = false;
      b->onRightClick = [this, id, b] {
        std::vector<MenuItem> items;
        addControlItems(items, id);
        openBarMenu(b, std::move(items));
      };
    }
  }
  fBarControls.push_back(std::move(k));
}

const BarControl* ArrangeScreen::findControl(const std::string& id) const {
  for (auto& k : fBarControls) if (k.id == id) return &k;
  return nullptr;
}

void ArrangeScreen::applyControls() {
  if (!pref || fBarsHeld) return;
  orderControls();  // knows the bars as built before a part is added
  buildExtras();
  std::vector<std::pair<View*, float>> groups;  // a button group is as wide as the buttons it still shows
  for (auto& k : fBarControls) {
    const bool hide = k.gone || controlHidden(k);
    const std::string name = pref("ui.name." + k.id);
    k.view->setHidden(hide);
    float w = k.width;
    if (!name.empty() || k.named) {
      k.view->tip = name.empty() ? k.tip : name + ". " + k.tip;
      if (k.button && (!k.text.empty() || k.id == "top.samples") && k.rename) {  // the Browser's is a picture alone until the user names it
        k.button->setText(name.empty() ? k.text : name);
        if (k.group && YGNodeStyleGetFlexGrow(k.view->node()) > 0) w += std::max(0.f, ((float)name.size() - (float)k.text.size()) * 6.5f);
      }
    }
    k.named = !name.empty();
    if (k.home && std::none_of(groups.begin(), groups.end(), [&](auto& p) { return p.first == k.home; })) groups.push_back({k.home, 0.f});  // all of it may stand elsewhere
    View* g = k.group;
    if (!g) continue;
    auto it = std::find_if(groups.begin(), groups.end(), [&](auto& p) { return p.first == g; });
    if (it == groups.end()) it = groups.insert(groups.end(), std::pair<View*, float>(g, 0.f));
    if (!hide) it->second += w;
  }
  for (auto& [g, w] : groups) {
    g->setHidden(w <= 0);
    if (w > 0) g->width(w + 2);
  }
  orderControls();
  applyPictures();
  if (fMixerPair) fMixerPair();
  if (fTopBar) fTopBar->relayout();
  if (fBottom) fBottom->relayout();
  frameStateChanged();
}

bool ArrangeScreen::controlHidden(const BarControl& k) const {
  if (k.keep || !pref) return false;
  const std::string v = pref("ui.hide." + k.id);
  return v == "1" || (k.off && v != "0");
}

void ArrangeScreen::hideControl(const std::string& id, bool hide) {
  const BarControl* k = findControl(id);
  if (!k || k->keep || !setPref) return;
  setPref("ui.hide." + id, hide == k->off ? "" : hide ? "1" : "0");
  if (hide && window()) window()->notify("The " + k->name + " is hidden. Its key and command still work. To bring it back: right-click the Fortuan button, Show again");
}

void ArrangeScreen::renameControl(const std::string& id, const std::string& name) {
  if (!findControl(id) || !setPref) return;
  setPref("ui.name." + id, trimmed(name));
}

void ArrangeScreen::askLine(const std::string& title, const std::string& hint, const std::string& now, const std::string& holder, const std::string& ok, std::function<void(std::string)> done) {
  if (!window()) return;
  auto v = std::make_unique<AskView>(title, hint, now, holder, ok, [done](std::string t) { done(trimmed(std::move(t))); });
  TextField* f = v->field;
  window()->openLayer(std::move(v), {0, 0}, true);
  window()->focus(f);
}

void ArrangeScreen::askControlName(const std::string& id) {
  const BarControl* k = findControl(id);
  if (!k || !pref || !window()) return;
  auto v = std::make_unique<AskView>("New name for the " + k->name, "24 characters at most. Empty puts back its own name.", pref("ui.name." + id), "New name",
                                      "Rename", [this, id](std::string t) { renameControl(id, t); });
  TextField* f = v->field;
  window()->openLayer(std::move(v), {0, 0}, true);
  window()->focus(f);
}

void ArrangeScreen::customiseControl(const std::string& id) {
  const BarControl* k = findControl(id);
  if (!k || !pref || !window()) return;
  const bool hidden = controlHidden(*k);
  const std::string name = pref("ui.name." + id);
  std::vector<std::string> buttons{"Cancel"};
  if (hidden != k->off || !name.empty()) buttons.push_back("Put it back as it came");
  if (!k->keep) buttons.push_back(hidden ? "Show it again" : "Hide it");
  buttons.push_back("Move the buttons");
  if (k->rename) buttons.push_back("Rename…");
  std::string body = "The " + k->name + (name.empty() ? " is as it came." : " is named “" + name + "” now.") +
                     " You can give it another name" + (k->keep ? " (Fortuan always shows it, so it cannot be hidden)." : " or hide it.") +
                     " A hidden one comes back from the Fortuan button's right-click menu, Show again.";
  const std::string title = "Customise the " + k->name;
  openDialog(*window(), title, body, buttons, [this, id, buttons, hidden](int i) {
    if (i <= 0 || i >= (int)buttons.size()) return;
    if (buttons[i] == "Rename…") {
      askControlName(id);
    } else if (buttons[i] == "Put it back as it came") {
      resetControl(id);
    } else if (buttons[i] == "Move the buttons") {
      moveButtons();
    } else {
      hideControl(id, !hidden);
    }
  });
}

void ArrangeScreen::addControlItems(std::vector<MenuItem>& items, const std::string& id) {
  const BarControl* k = findControl(id);
  if (!k || !pref) return;
  if (items.empty()) {
    std::string t = k->name;
    t[0] = (char)std::toupper((unsigned char)t[0]);
    items.push_back(head(t));
  } else {
    items.push_back(line());
  }
  if (!barPictures(id).empty()) items.push_back(entry("Change the picture…", [this, id] { if (const BarControl* b = findControl(id); b && b->view) choosePicture(id, b->view->winRect()); }));
  if (homeBar(id) != 2) items.push_back(entry("Move the buttons", [this] { moveButtons(); }));
  if (const auto saved = savedBars(); !saved.empty() && homeBar(id) != 2) {
    MenuItem b = entry("Saved bars", {});
    const std::string now = barState();
    auto add = [&](const std::string& name, const std::string& state) {
      MenuItem m = entry(name, [this, state] { setBarState(state); });
      m.check = true;
      m.checked = state == now;
      b.kids.push_back(std::move(m));
    };
    add("As it came", "");
    for (auto& [name, state] : saved) add(name, state == "-" ? "" : state);
    items.push_back(std::move(b));
  }
  MenuItem h = entry("Hide the " + k->name, [this, id] { hideControl(id, true); });
  h.disabled = k->keep;
  items.push_back(h);
  // a part of the transport bar: the island it stands on
  std::string part = id;
  if (k->group) part = orderKey(k->group);
  if (const int at = islandOf(part); at >= 0) {
    MenuItem to;
    to.label = "Put it";
    static const char* const names[3] = {"On the left of the bar", "In the centre", "On the right of the bar"};
    for (int i = 0; i < 3; ++i) {
      MenuItem m = entry(names[i], [this, part, i] { setIsland(part, i); });
      m.check = true;
      m.checked = i == at;
      to.kids.push_back(std::move(m));
    }
    items.push_back(std::move(to));
  }
  items.push_back(entry("Customise the " + k->name + "…", [this, id] { customiseControl(id); }));
}

// below its button in the top bar, above it in the bottom bar (moved up by the menu's own height once that is known)
void ArrangeScreen::openBarMenu(View* at, std::vector<MenuItem> items) {
  Window* w = window();
  if (!w) return;
  const SkRect r = at->winRect();
  float h = 12;
  for (auto& m : items) h += m.label == "-" ? 9 : m.chips ? 28 : m.head ? 26 : m.sub.empty() ? 24 : 36;
  const bool top = r.centerY() < w->size().height() / 2;
  openMenu(*w, std::move(items), {r.left(), top ? r.bottom() + 2 : std::max(4.f, r.top() - h - 4)});
}

// ---- the menus

// an entry for a command of the app; left out while no part of the app has registered it
void ArrangeScreen::addCmd(std::vector<MenuItem>& items, const char* label, const char* id, const char* key) {
  if (hasCmd && !hasCmd(id)) return;
  items.push_back(entry(label, [this, id = std::string(id)] { if (runCmd) runCmd(id); }, key));
}

// The arrow beside CPU, as in Ableton (Ilja, 24 Dec 2026): what makes the load, and what can be done about it
void ArrangeScreen::cpuMenu() {
  if (!fCpu || !window()) return;
  std::vector<MenuItem> v;
  const int all = fCpu->value();
  v.push_back(head(all < 0 ? "CPU: nothing measured yet" : "CPU: " + std::to_string(all) + "% busy making the sound"));
  if (fSong && fMixer) {
    fMixer->impact.step(window()->now(), true);
    std::vector<MenuItem> h = fMixer->heaviestItems(3);
    if (!h.empty()) v.push_back(head("Heaviest tracks"));
    for (MenuItem& m : h) v.push_back(std::move(m));
    if (!h.empty()) v.push_back(line());
  }
  const auto ticked = [&](const char* label, const char* id) {
    const size_t n = v.size();
    addCmd(v, label, id);
    if (v.size() == n) return;
    v.back().check = true;
    v.back().checked = cmdOn && cmdOn(id);
  };
  const auto setting = [&](const char* label, const char* id) { if (prefItem) v.push_back(prefItem(id, label)); };
  ticked("Performance impact in the Mixer", "mixer.impact");
  v.push_back(line());
  setting("Buffer", "audio.buffer");
  setting("Processing threads", "audio.threads");
  MenuItem l = entry("Low latency mode", {});
  l.kids = latencyItems();
  for (const MenuItem& k : l.kids) if (k.checked) l.value = k.label;
  v.push_back(std::move(l));
  setting("Freeze heavy tracks in the background", "performance.freeze");
  v.push_back(line());
  setting("Frame limit", "performance.frameLimit");
  setting("Mixer levels and pictures", "performance.mixerRate");
  setting("Lightest look", "performance.lightest");
  v.push_back(line());
  addCmd(v, "CPU and frame box", "view.cpu");
  addCmd(v, "CPU per track and device", "view.cpuPer");
  addCmd(v, "Performance settings…", "settings.performance");
  openBarMenu(fCpu, std::move(v));
}

// Right-click on the Low latency button (Ilja, 25 Dec 2026): everything that decides the delay, in one place. The buffer sizes
// and the switch are the rows of Settings > Audio; they leave the menu open, so both can be set in one go.
std::vector<MenuItem> ArrangeScreen::latencyMenu() {
  std::vector<MenuItem> v{head("Low latency mode")};
  for (MenuItem& m : latencyItems()) v.push_back(std::move(m));
  if (!prefItem) return v;
  MenuItem sizes = prefItem("audio.buffer", "Buffer size, in samples");
  if (!sizes.kids.empty()) {
    v.push_back(head(sizes.label));
    sizes.chips = true;
    for (MenuItem& k : sizes.kids) k.keep = true;
    v.push_back(std::move(sizes));
  }
  MenuItem low = prefItem("audio.lowMonitor", "Reduced latency when monitoring");
  low.sub = "the track you play or sing on answers at once";
  low.onOff = low.keep = true;
  v.push_back(line());
  v.push_back(std::move(low));
  addCmd(v, "Audio settings…", "settings.audio");
  return v;
}

void ArrangeScreen::logoMenu(View* at) {
  std::vector<MenuItem> v{head("Quick actions")};
  addCmd(v, "Save", "project.save", "=project.save");
  addCmd(v, "Save as…", "project.saveAs", "=file.saveAs");
  addCmd(v, "Save a copy as…", "project.saveCopy");
  addCmd(v, "Open a backup…", "project.openBackup");
  addCmd(v, "Song info…", "project.songInfo");
  addCmd(v, "Check file…", "project.checkFile");
  addCmd(v, "Collect all samples", "project.collectSamples");
  addCmd(v, "Find missing samples…", "project.missingSamples");
  addCmd(v, "Open project…", "project.open", "=file.open");
  v.push_back(line());
  addCmd(v, "Quick export: mixdown", "file.quickMix");
  addCmd(v, "Quick export: stems", "file.quickStems");
  addCmd(v, "Export settings…", "settings.export");
  v.push_back(line());
  addCmd(v, "MIDI learn", "ctl.learn", "=ctl.learn");
  addCmd(v, "Controllers…", "ctl.mappings");
  addCmd(v, "Kick and bass lab…", "ni.kickBass");
  addCmd(v, "Level journey…", "ni.levelJourney");
  addCmd(v, "Mono loss…", "ni.monoLoss");
  addCmd(v, "High-pass hints…", "ni.hpHints");
  addCmd(v, "Gain staging…", "ni.gainStaging");
  auto state = [&](const char* label, const char* id) {
    const bool on = cmdOn && cmdOn(id);
    const size_t n = v.size();
    addCmd(v, (std::string(label) + (on ? ": on" : ": off")).c_str(), id);
    if (v.size() == n) return;
    v.back().check = true;
    v.back().checked = on;
  };
  state("Harmonic ruler", "ni.harmonicRuler");
  addCmd(v, "Undo", "edit.undo", "=edit.undo");
  if (!v.empty() && v.back().label == "Undo") v.back().disabled = !fSong || !fSong->canUndo();
  addCmd(v, "Stop all sound (panic)", "transport.panic");
  MenuItem r = entry("Restart", {});
  addCmd(r.kids, "Restart audio engine", "audio.restart");
  addCmd(r.kids, "Restart Fortuan", "app.restart");
  addCmd(r.kids, "Restart in safe mode…", "help.safeMode");
  v.push_back(r);
  addCmd(v, "Song overview", "view.overview", "=view.overview");
  state("Performance mode", "xlt.toggle");
  {  // Low latency mode lives here; the pill shows a blue dot while it is on (Ilja, 23 Dec 2026)
    MenuItem l = entry(latency == 0 ? "Low latency mode: off" : latency == 1 ? "Low latency mode: auto" : "Low latency mode: on", [this] { setLatency(latency == 0 ? 2 : 0); });
    l.sub = "for playing live: the arrangement is drawn simply";
    l.check = true;
    l.checked = latency != 0;
    v.push_back(l);
    MenuItem when = entry("Low latency mode acts", {});
    when.kids = latencyItems();
    v.push_back(when);
  }
  v.push_back(line());
  addCmd(v, "Interface and DAC…", "settings.audio");
  addCmd(v, "Workshop…", "view.commandsTab");
  addCmd(v, "Settings…", "app.settings");
  addControlItems(v, "transport.logo");
  MenuItem back = entry("Show again", {});
  for (auto& k : fBarControls)
    if (!k.gone && controlHidden(k)) back.kids.push_back(entry("The " + k.name, [this, id = k.id] { hideControl(id, false); }));
  if (!back.kids.empty()) v.push_back(back);
  addCmd(v, "Customise the buttons…", "view.controls");
  openBarMenu(at, std::move(v));
}

void ArrangeScreen::playMenu(View* at) {
  std::vector<MenuItem> v{head("Play button flash")};
  const std::string now = pref ? pref("transport.flash") : "";
  auto pick = [&](const char* label, const char* id) {
    MenuItem m = entry(label, [this, id = std::string(id)] { if (setPref) setPref("transport.flash", id); setFlash(id); });
    m.check = true;
    m.checked = now == id;
    v.push_back(m);
  };
  pick("Every beat", "beat");
  pick("Kick drum only", "kick");
  pick("No flash", "");
  addControlItems(v, "transport.play");
  openBarMenu(at, std::move(v));
}

void ArrangeScreen::recordMenu(View* at) {
  std::vector<MenuItem> v{head("Record")};
  addCmd(v, "Record computer audio", "rec.computer");
  addCmd(v, "Song plays while recording computer audio", "rec.computerSong");
  if (v.back().run) {
    v.back().check = true;
    v.back().checked = cmdOn && cmdOn("rec.computerSong");
  }
  v.push_back({"-"});
  for (auto [name, id] : {std::pair{"Punch in and out: only between the locators", "rec.punch"}, std::pair{"Fixed length: stop recording by itself", "rec.fixed"}, std::pair{"Quantize notes while recording", "rec.quantize"},
                          std::pair{"Loop recording of notes: one take lane per pass", "rec.midiTakes"}}) {
    const size_t n = v.size();
    addCmd(v, name, id);
    if (v.size() > n) { v.back().check = true; v.back().checked = cmdOn && cmdOn(id); }
    if (std::string(id) == "rec.fixed" && setPref) {
      MenuItem len = entry("Fixed length", {});
      const std::string now = pref ? pref("rec.fixedBars") : "";
      for (int b : {1, 2, 4, 8, 16, 32}) {
        MenuItem m = entry(std::to_string(b) + (b == 1 ? " bar" : " bars"), [this, b] {
          setPref("rec.fixedBars", std::to_string(b));
          if (onCommand && !(cmdOn && cmdOn("rec.fixed"))) onCommand("rec.fixed");  // a length picked: it is wanted
        });
        m.check = true;
        m.checked = now.empty() ? b == 4 : std::atoi(now.c_str()) == b;
        len.kids.push_back(std::move(m));
      }
      v.push_back(std::move(len));
    }
  }
  MenuItem d;
  d.label = "Disarm all tracks";
  d.disabled = armedTracks().empty();
  d.run = [this] { disarmAll(); };
  v.push_back(d);
  addControlItems(v, "transport.record");
  openBarMenu(at, std::move(v));
}

void ArrangeScreen::bellMenu(View* at) {
  std::vector<MenuItem> v{head("Notifications")};
  const std::string now = pref ? pref("general.notifications") : "all";
  auto pick = [&](const char* label, const char* sub, const char* id) {
    MenuItem m = entry(label, [this, id = std::string(id)] { if (setPref) setPref("general.notifications", id); });
    m.sub = sub;
    m.check = true;
    m.checked = now == id;
    v.push_back(m);
  };
  pick("Off", "no cards at all", "off");
  pick("Important only", "warnings and errors", "important");
  pick("All", "every notice, also small confirmations", "all");
  openBarMenu(at, std::move(v));
}

void ArrangeScreen::askBar() {
  if (!window()) return;
  auto v = std::make_unique<AskView>("Go to bar", "A bar, or a bar and a beat: 33 or 33.2", std::to_string((fSong ? fSong->sigs.pos(std::max(0.0, beatNow())).bar : 0) + 1), "Bar", "Go",
                                     [this](std::string t) { if (!goToBar(t) && window()) window()->notify("Type a bar number, such as 33 or 33.2"); });
  TextField* f = v->field;
  window()->openLayer(std::move(v), {0, 0}, true);
  window()->focus(f);
  KeyEvent all;  // typing replaces the bar that stands there
  all.key = Key::A;
  all.mods = kPrimary;
  f->key(all);
}

// ---- the Play button's flash (off unless picked: Ilja wants no light on the transport buttons)

void ArrangeScreen::setFlash(const std::string& how) {
  fFlash = how == "beat" ? 1 : how == "kick" ? 2 : 0;
  if (fPlayFlash > 0) { fPlayFlash = 0; fPlayBtn->invalidate(); }
}

// once per frame while the song plays; the button draws again only when its light changed
void ArrangeScreen::flashStep(double beat, double bpm, bool playing) {
  float f = 0;
  if (playing && fFlash == 1) {
    const double part = beat - std::floor(beat);
    f = (float)std::exp(-part * 60 / bpm / 0.045 * 0.5) * (!fSong || fSong->sigs.pos(std::max(0.0, beat)).in < 1 ? 1.f : 0.7f);
  } else if (playing && fFlash == 2) {
    if (const long long now = (long long)std::floor(beat); now != fKickLook) {  // which track is the kick: looked up once a beat
      fKickLook = now;
      fKickTrack = -1;
      for (size_t i = 0; fSong && i < fSong->tracks.size() && fKickTrack < 0; ++i) {
        std::string n = fSong->tracks[i].name;
        for (char& c : n) c = (char)std::tolower((unsigned char)c);
        if (n.find("kick") != std::string::npos && !fSong->tracks[i].clips.empty()) fKickTrack = (int)i;
      }
    }
    if (fKickTrack >= 0 && fKickTrack < (int)fMeters.size()) {
      const float lv = std::max(fMeters[fKickTrack].l, fMeters[fKickTrack].r);
      if (lv > 0.02f && lv > fKickAvg * 1.6f && beat - fKickBeat > 0.2) fKickBeat = beat;
      if (beat < fKickBeat) fKickBeat = beat - 1;  // the loop went back
      fKickAvg += (lv - fKickAvg) * 0.08f;
    }
    f = (float)std::exp(-(beat - fKickBeat) * 60 / bpm / 0.045 * 0.5);
  }
  if (f < 0.03f) f = 0;
  if (std::fabs(f - fPlayFlash) < 0.02f && (f > 0) == (fPlayFlash > 0)) return;
  fPlayFlash = f;
  fPlayBtn->invalidate();
}

}  // namespace fn::ui
