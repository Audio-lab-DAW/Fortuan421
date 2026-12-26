// Fortuan Native: the Controllers window (see ctl_panel.h).
#include "ctl/ctl_panel.h"

#include <algorithm>
#include <cmath>
#include <set>

#include <yoga/Yoga.h>

#include "ctl/controllers.h"
#include "ctl/grid.h"
#include "ctl/push1.h"
#include "ctl/push_view.h"
#include "core/ui/win_tab.h"
#include "frame/store.h"

namespace fn::ctl {

using ui::Button;
using ui::Label;
using ui::MenuItem;
using ui::NumberField;
using ui::Toggle;
using ui::View;

namespace {
const char* kTakes[] = {"Pick up", "Scale", "Jump"};
const char* kTakeIds[] = {"pickup", "scale", "jump"};
const char* kTakeTips[] = {"The control moves only once the knob has reached where it stands", "The control moves toward the knob until they meet",
                           "The control jumps to the knob at once"};
const char* kEncs[] = {"Normal knob", "Endless (1 / 127)", "Endless (1 / 65)", "Endless (65 / 63)"};
constexpr double kSpeeds[] = {0.25, 0.5, 1, 2, 4};
std::string speedName(double v) {
  char b[16];
  std::snprintf(b, sizeof b, "%gx", v);
  return b;
}
std::vector<std::pair<std::string, std::string>> kindNames() {
  std::vector<std::pair<std::string, std::string>> v = {{"generic", "Keyboard or controller"}, {"mcu", "Mackie Control"}, {"hui", "HUI"}};
  for (auto& k : Grid::kinds()) v.push_back(k);
  return v;
}
}  // namespace

CtlPanel::CtlPanel(Controllers& c) : ui::Box(ui::Box::Panel, 10, true), fC(c) {
  width(780).padding(14).gap(8);
  fC.hub().onActivity = [this] {
    if (fHeard) return;
    fHeard = true;
    wakeAt(now() + 0.05);
  };
  rebuild();
}
CtlPanel::~CtlPanel() { fC.hub().onActivity = nullptr; }

void CtlPanel::changed() {
  if (fOwn) return;
  fStale = true;
  wakeAt(now());
}
void CtlPanel::wake(double) {
  if (fHeard) { fHeard = false; showLast(); }
  if (fStale) { fStale = false; rebuild(); return; }
  if (fToEnd && fBody) { fToEnd = false; fBody->scrollTo(1e6f); }  // the chosen link's options, once laid out
}

bool CtlPanel::key(const KeyEvent& e) {
  Templates& t = fC.hub().templates();
  if (e.key != Key::Escape || !t.guiding()) return false;
  t.finish(false);
  return true;
}

Button* CtlPanel::menuButton(View* row, const std::string& text, std::function<std::vector<MenuItem>()> items) {
  Button* b = row->add<Button>(text + "  \xE2\x96\xBE");
  b->onClick = [this, b, items] {
    const SkRect r = b->winRect();
    if (window()) ui::openMenu(*window(), items(), {r.left(), r.bottom() + 2});
  };
  return b;
}

void CtlPanel::edit(const std::string& id, const std::function<void(Mapping&)>& f) {
  fOwn = true;
  fC.hub().maps().edit(id, f);
  fOwn = false;
}

bool CtlPanel::shows(const Mapping& m) const {
  return fShow.empty() || (fShow == "p" ? m.project : fShow == "g" ? !m.project : m.dev == fShow || m.dev == "*");
}

void CtlPanel::showLast() {
  if (!fLast) return;
  const Hub::Last& l = fC.hub().last;
  if (!l.type) { fLast->setText("Move something on a controller: what it sends shows here."); return; }
  Mapping m;
  m.type = l.type; m.ch = l.ch; m.num = l.num;
  const std::string what = l.type == 'a' ? "Pressure (channel " + std::to_string(l.ch + 1) + ")" : Maps::messageName(m);
  const bool used = l.type != 'a' && fC.hub().maps().uses(l.dev, l.type, l.ch, l.num);
  fLast->setText("Last: " + what + ", value " + std::to_string(l.val) + ", from " + l.dev + (used ? " (linked)" : ""));
}

void CtlPanel::rebuild() {
  if (fList) fScroll = fList->offset();
  const float at = fBody ? fBody->offset() : 0;
  clearChildren();
  fBody = nullptr;
  fList = nullptr;
  fRange = nullptr;
  fHalt.clear();
  fGuide.clear();
  Hub& h = fC.hub();
  Maps& maps = h.maps();
  frame::Prefs* prefs = h.prefs();
  View* head = add<View>();
  head->row().alignItems(1).gap(8);
  head->add<Label>(h.status(), 1, Label::Mut)->grow().shrink(1);
  ui::addWinTab(this, head, "Controllers and MIDI", {}, [this] {
    Hub& h = fC.hub();
    MenuItem learn{"MIDI learn", [this] { Maps& m = fC.hub().maps(); m.learnMode(!m.learnOn()); }};
    learn.check = true;
    learn.checked = h.maps().learnOn();
    MenuItem stop{"Stop all controllers", [this] { Hub& h = fC.hub(); h.stopAll(!h.stopped()); }};
    stop.check = true;
    stop.checked = h.stopped();
    return std::vector<MenuItem>{{"Push window", [this] { fC.openPush(); }}, {"Push editor", [this] { fC.openPushEditor(); }}, {"-"}, learn, stop};
  });

  View* bar = add<View>();
  bar->row().gap(8).alignItems(1);
  Button* learn = bar->add<Button>(maps.learnOn() ? "Stop learning" : "MIDI learn", [&maps] { maps.learnMode(!maps.learnOn()); });
  learn->setOn(maps.learnOn());
  learn->tip = "Click a knob or fader in the app, then move one on your controller";
  bar->add<Button>("Push window", [this] { if (!window()->again(pushWindow(*window()))) fC.openPush(); });
  bar->add<Button>("Push editor", [this] {
      for (View* l : window()->layers()) if (l->describe() == "Push editor" && window()->again(l)) return;
      fC.openPushEditor();
    })->tip = "Choose what each button of the Push 1 does and how it lights";
  bar->add<Button>(h.stopped() ? "Start controllers" : "Stop all controllers", [&h] { h.stopAll(!h.stopped()); })->tip =
      "Switch all MIDI controllers off (nothing is read or sent), also after a restart; press again to start them";

  // ---- how new links behave
  // everything under the buttons scrolls when the window is too low for it
  fBody = add<ui::ScrollView>();
  YGNodeStyleSetMaxHeight(fBody->node(), std::max(200.f, fC.window().size().height() - 150));
  fIn = fBody->content();
  fIn->gap(8);
  View* fresh = fIn->add<View>();
  fresh->row().gap(8).alignItems(1);
  fresh->add<Label>("New links", 1, Label::Mut);
  int take = 0;
  const std::string t0 = prefs ? prefs->text("midi.take") : "";
  for (int i = 0; i < 3; ++i)
    if (t0 == kTakeIds[i]) take = i;
  menuButton(fresh, kTakes[take], [this, prefs, take] {
    std::vector<MenuItem> v;
    for (int i = 0; i < 3; ++i) {
      MenuItem m{kTakes[i], [this, prefs, i] { if (prefs) prefs->set("midi.take", kTakeIds[i]); changed(); }};
      m.check = true;
      m.checked = i == take;
      v.push_back(m);
    }
    return v;
  })->tip = kTakeTips[take];
  const bool song = prefs && prefs->text("midi.keep") == "project";
  menuButton(fresh, song ? "Kept in this project" : "Kept for every project", [this, prefs, song] {
    std::vector<MenuItem> v;
    for (int i = 0; i < 2; ++i) {
      MenuItem m{i ? "Kept in this project" : "Kept for every project", [this, prefs, i] { if (prefs) prefs->set("midi.keep", i ? "project" : "global"); changed(); }};
      m.check = true;
      m.checked = song == (i == 1);
      v.push_back(m);
    }
    return v;
  });
  fLast = fIn->add<Label>("", 1, Label::Mut);
  showLast();
  devices();
  templates();
  links();
  if (fToEnd) wakeAt(now() + 0.001);
  else if (at > 0) fBody->scrollOff.fY = -at;
  relayout();
}

void CtlPanel::devices() {
  Hub& h = fC.hub();
  fIn->add<Label>("Devices", 2, Label::Ink, 600);
  if (h.devices().empty()) fIn->add<Label>("No MIDI device is connected. Plug one in: it turns on by itself.", 2);
  for (auto& d : h.devices()) {
    View* row = fIn->add<View>();
    row->row().gap(10).alignItems(1);
    const std::string name = d->name;
    row->add<Toggle>(d->on, [&h, name](bool on) { h.setOn(name, on); })->tip = "Use this device";
    const bool push = d->s && std::string(d->s->profile()) == "push1";
    row->add<Label>(name + (push ? "  (Ableton Push 1)" : d->isVirtual ? "  (software port)" : ""), 2);
    if (!push) {
      const std::string as = h.worksAs(name);
      const auto kinds = kindNames();
      std::string now = "Automatic: ";
      const std::string looks = h.looksLike(name);
      for (auto& [id, label] : kinds)
        if (as.empty() ? id == (looks.empty() ? "generic" : looks) : id == as) now = (as.empty() ? now : "") + label;
      menuButton(row, now, [&h, name, as, kinds] {
        std::vector<MenuItem> v;
        MenuItem a{"Automatic, by its name", [&h, name] { h.setWorksAs(name, ""); }};
        a.check = true;
        a.checked = as.empty();
        v.push_back(a);
        for (auto& [id, label] : kinds) {
          MenuItem m{label, [&h, name, id = id] { h.setWorksAs(name, id); }};
          m.check = true;
          m.checked = as == id;
          v.push_back(m);
        }
        return v;
      })->tip = "What this device is to Fortuan";
    }
    if (!push && !d->outId.empty()) {  // the Push lights up by itself
      row->add<Toggle>(h.surface(name), [&h, name](bool on) { h.setSurface(name, on); })->tip =
          "On: the values of linked knobs go back to it (motor faders, lights). Off: Fortuan sends it nothing";
      row->add<Label>("Control surface", 1, Label::Mut);
    }
    const std::string profile = d->s ? d->s->profile() : "";
    if (profile == "mcu" || profile == "hui")
      fIn->add<Label>("Faders: levels of 8 tracks and the master. Knobs: pan; Plug-in: the selected device. Rec, Solo, Mute, Select per track; Bank and "
                 "Channel move the 8 tracks; transport, the wheel (Shift: bars), Undo (Shift: redo), Save; arrows: track and device.", 1, Label::Mut)->lines(3);
    else if (profile == "grid")
      fIn->add<Label>("8 tracks across, the parts of the song down. A pad or the button on its right plays that part in Live, the arrows move the grid. "
                 "Launchpad: Keys and Drums play notes. APC: faders on the 8 levels, Shift and track buttons 5, 6, 8: volume, pan, the selected device.", 1, Label::Mut)->lines(3);
    if (!d->halt.empty()) {
      fHalt = d->halt == "loop" ? "Stopped: what Fortuan sent came straight back (a MIDI loop). Turn the device on again to retry."
                                : "Stopped: it sent far too many messages. Turn the device on again to retry.";
      fIn->add<Label>(fHalt, 1, Label::Accent);
    }
  }
}

// Ready sets of links for the plain keyboards and knob boxes (a Push or a surface needs none), and "set up by moving"
void CtlPanel::templates() {
  Hub& h = fC.hub();
  Templates& T = h.templates();
  std::vector<std::string> plain;
  for (auto& d : h.devices())
    if (d->s && std::string(d->s->profile()) == "generic") plain.push_back(d->name);
  if (plain.empty()) return;
  fIn->add<Label>("Templates", 2, Label::Ink, 600);
  if (T.guiding()) {
    const Template* t = T.find(T.guideTemplate());
    View* row = fIn->add<View>();
    row->row().gap(8).alignItems(1);
    fGuide = "Setting up " + T.guideDevice() + ": move or press " + T.steps()[T.step()].label + " now (" + std::to_string(T.step() + 1) + " of " +
             std::to_string(T.steps().size()) + ")";
    row->add<Label>(fGuide, 2, Label::Accent, 600)->tip = t ? t->name : "";
    row->add<Button>("Skip", [&T] { T.skip(); })->tip = "Your controller has no such control: go to the next one";
    row->add<Button>("Finish", [&T] { T.finish(true); })->tip = "Keep what is set up so far and stop";
    row->add<Button>("Cancel", [&T] { T.finish(false); })->tip = "Stop and keep the links as they were";
  }
  for (auto& dev : plain) {
    const Template* match = T.match(dev);
    const std::string on = T.inUse(dev);
    const std::string chosen = fTpl.count(dev) ? fTpl[dev] : !on.empty() ? on : match ? match->id : "";
    const Template* t = T.find(chosen);
    View* row = fIn->add<View>();
    row->row().wrap().gap(8).alignItems(1);
    row->add<Label>(dev, 1)->lines(1).width(130);
    menuButton(row, t ? t->name : "Choose a template", [this, &T, dev, chosen, match] {
      std::vector<MenuItem> v;
      bool mine = false;
      for (auto& x : T.all()) {
        if (x.user && !mine) { v.push_back({"-"}); mine = true; }
        MenuItem m{x.name + (match == &x ? " (matches)" : ""), [this, dev, id = x.id] { fTpl[dev] = id; changed(); }};
        m.check = true;
        m.checked = x.id == chosen;
        v.push_back(m);
      }
      return v;
    });
    if (t) {
      if (t->ready())
        row->add<Button>("Use", [&h, &T, dev, chosen] {
          const Template* x = T.find(chosen);
          const int n = x ? T.apply(dev, *x) : 0;
          if (h.say) h.say(n ? std::to_string(n) + " controls of " + dev + " now work in Fortuan." : "Nothing new to link: those messages are linked already.");
        })->tip = "Link this controller with the template now";
      row->add<Button>("Set up by moving", [&T, dev, chosen] { T.guide(dev, chosen); })->tip =
          "Move each knob, fader, pad and button of the template in turn, so Fortuan learns what your controller sends";
    }
    if (!on.empty()) row->add<Button>("Remove", [&T, dev] { T.remove(dev); })->tip = "Delete the links this template made";
    if (fSaving == dev) {
      auto* f = row->add<ui::TextField>("My " + dev, "Name of the template", 160.f);
      auto save = [this, &T, dev, f] { const std::string n = f->value(); fSaving.clear(); T.save(dev, n); changed(); };
      f->onEnter = [save](const std::string&) { save(); };
      row->add<Button>("Save", save);
      row->add<Button>("Cancel", [this] { fSaving.clear(); changed(); });
    } else {
      row->add<Button>("Save as my template", [this, dev] { fSaving = dev; changed(); })->tip = "Keep every link of this device, to use again or on another controller";
    }
    if (t && t->user) row->add<Button>("Delete template", [this, &T, chosen, dev] { fTpl.erase(dev); T.erase(chosen); })->tip = "The links it made stay";
    fIn->add<Label>(t ? t->info + (on == t->id ? " In use." : "") : "No known template for this controller: try \"Any controller\" and set it up by moving.", 1, Label::Mut)->lines(2);
  }
}

void CtlPanel::links() {
  Maps& maps = fC.hub().maps();
  const auto& all = maps.all();
  int n = 0;
  for (auto& m : all) n += shows(m);
  fShown = n;
  View* head = fIn->add<View>();
  head->row().gap(10).alignItems(1);
  head->add<Label>("Links", 2, Label::Ink, 600);
  if (all.empty()) {
    fIn->add<Label>("Nothing is linked yet. Press MIDI learn, click a knob or fader in the app, then move one on your controller.", 1, Label::Mut);
    return;
  }
  const std::string shown = fShow.empty() ? "All" : fShow == "p" ? "This project" : fShow == "g" ? "Every project" : fShow;
  menuButton(head, "Show: " + shown, [this] {
    std::vector<MenuItem> v;
    auto item = [&](const std::string& l, const std::string& key) {
      MenuItem m{l, [this, key] { fShow = key; changed(); }};
      m.check = true;
      m.checked = fShow == key;
      v.push_back(m);
    };
    item("All", "");
    item("This project", "p");
    item("Every project", "g");
    std::set<std::string> devs;
    for (auto& m : fC.hub().maps().all())
      if (m.dev != "*") devs.insert(m.dev);
    if (!devs.empty()) v.push_back({"-"});
    for (auto& d : devs) item(d, d);
    return v;
  });
  head->add<Label>(std::to_string(n) + " of " + std::to_string(all.size()), 1, Label::Mut);

  const float w[] = {130, 120, 200, 56, 84};
  auto cell = [&](View* row, const std::string& t, int i, Label::Role r) { row->add<Label>(t, 1, r)->lines(1).width(w[i]); };
  View* titles = fIn->add<View>();
  titles->row().gap(8);
  int i = 0;
  for (const char* t : {"Device", "Message", "Moves", "Takeover", "Where"}) cell(titles, t, i++, Label::Mut);
  fList = fIn->add<ui::ScrollView>();
  fList->height(std::min(168.f, 28.f * std::max(1, n)));
  fList->content()->gap(4);
  const Mapping* sel = nullptr;
  for (auto& m : all) {
    if (!shows(m)) continue;
    if (m.id == fSel) sel = &m;
    View* row = fList->content()->add<View>();
    row->row().gap(8).alignItems(1).height(24);
    const std::string id = m.id;
    const Label::Role ink = m.id == fSel ? Label::Accent : Label::Ink;
    cell(row, m.dev == "*" ? "Any device" : m.dev, 0, ink);
    cell(row, Maps::messageName(m), 1, ink);
    cell(row, maps.label(m.target), 2, ink);
    cell(row, m.type == 'n' ? "Switch" : m.enc != Enc::Abs ? "Endless" : kTakes[(int)m.take], 3, Label::Lab);
    cell(row, m.project ? "This project" : "Every project", 4, Label::Lab);
    row->add<Button>(m.id == fSel ? "Close" : "Edit", [this, id] { fToEnd = fSel != id; select(fSel == id ? "" : id); });
    row->add<Button>("Remove", [&maps, id] { maps.remove(id); });
  }
  if (fScroll > 0) fList->scrollTo(fScroll);
  if (sel) details(*sel);
}

void CtlPanel::details(const Mapping& m) {
  Maps& maps = fC.hub().maps();
  const std::string id = m.id, target = m.target;
  auto choice = [this, id](View* row, const std::string& shown, std::vector<std::string> names, int now, std::function<void(Mapping&, int)> set) {
    return menuButton(row, shown, [this, id, names, now, set] {
      std::vector<MenuItem> v;
      for (int i = 0; i < (int)names.size(); ++i) {
        MenuItem q{names[i], [this, id, set, i] { fC.hub().maps().edit(id, [&](Mapping& x) { set(x, i); }); }};
        q.check = true;
        q.checked = i == now;
        v.push_back(q);
      }
      return v;
    });
  };
  fIn->add<Label>(Maps::messageName(m) + " moves " + maps.label(m.target), 2, Label::Ink, 600);
  View* a = fIn->add<View>();
  a->row().gap(8).alignItems(1);
  a->add<Label>("Range", 1, Label::Mut);
  auto rangeText = [this, target](double lo, double hi) {
    Model& q = fC.hub().model();
    const std::string id = fC.hub().follow().resolve(target), a = q.paramText(id, lo), b = q.paramText(id, hi);
    return a.empty() && b.empty() ? std::string() : a + " to " + b;
  };
  auto field = [&](bool top) {
    auto* f = a->add<NumberField>((top ? m.hi : m.lo) * 100, 0.0, 100.0, "%", 0);
    f->step = 1;
    f->tip = top ? "Where the control stands with the knob all the way up. Lower than the start turns it round"
                 : "Where the control stands with the knob all the way down";
    f->onChange = [this, id, top, rangeText](double v) {
      edit(id, [&](Mapping& x) { (top ? x.hi : x.lo) = v / 100; });
      if (const Mapping* q = fC.hub().maps().find(id); q && fRange) fRange->setText(rangeText(q->lo, q->hi));
    };
  };
  field(false);
  a->add<Label>("to", 1, Label::Mut);
  field(true);
  fRange = a->add<Label>(rangeText(m.lo, m.hi), 1, Label::Lab);

  View* b = fIn->add<View>();
  b->row().wrap().gap(8).alignItems(1);
  if (m.type == 'c')
    choice(b, kEncs[(int)m.enc], {kEncs[0], kEncs[1], kEncs[2], kEncs[3]}, (int)m.enc, [](Mapping& x, int i) { x.enc = (Enc)i; x.find = false; })->tip =
        "What the knob sends: its place, or small steps (a knob without an end)";
  if (m.enc != Enc::Abs) {
    std::vector<std::string> names;
    int now = -1;
    for (int i = 0; i < 5; ++i) { names.push_back(speedName(kSpeeds[i])); if (std::fabs(m.sens - kSpeeds[i]) < 1e-6) now = i; }
    choice(b, "Speed " + speedName(m.sens), names, now, [](Mapping& x, int i) { x.sens = kSpeeds[i]; });
  } else if (m.type != 'n') {
    choice(b, kTakes[(int)m.take], {kTakes[0], kTakes[1], kTakes[2]}, (int)m.take, [](Mapping& x, int i) { x.take = (Take)i; })->tip = kTakeTips[(int)m.take];
  }
  choice(b, m.project ? "In this project only" : "For every project", {"For every project", "In this project only"}, m.project, [](Mapping& x, int i) { x.project = i == 1; });
  if (m.enc == Enc::Abs) {
    b->add<Toggle>(m.fb, [this, id](bool on) { edit(id, [&](Mapping& x) { x.fb = on; }); })->tip =
        "Send the value back to the controller (motor faders, lights). The device must be on as a control surface";
    b->add<Label>("Send back", 1, Label::Mut);
  }
  const bool again = maps.relearning() == id;
  b->add<Button>(again ? "Move a knob now\xE2\x80\xA6" : "Learn again", [&maps, id] { maps.relearn(id); })->setOn(again);
}

}  // namespace fn::ctl
