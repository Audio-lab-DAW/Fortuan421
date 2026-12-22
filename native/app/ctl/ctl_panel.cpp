// Fortuan Native: the Controllers window (see ctl_panel.h).
#include "ctl/ctl_panel.h"

#include <algorithm>
#include <cmath>
#include <set>

#include "ctl/controllers.h"
#include "ctl/push1.h"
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
  if (fStale) { fStale = false; rebuild(); }
}

bool CtlPanel::pointer(const PointerEvent& e, SkPoint) {
  if (e.kind == PointerEvent::Down) {
    fDrag = e.button == 0;
    fDown = {e.x, e.y};
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag && window()) {
    const SkRect r = winRect();
    window()->placeLayer(this, {r.left() + e.x - fDown.x(), r.top() + e.y - fDown.y()});
    fDown = {e.x, e.y};
    return true;
  }
  if (e.kind == PointerEvent::Up) fDrag = false;
  return e.kind == PointerEvent::Up;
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
  clearChildren();
  fList = nullptr;
  fRange = nullptr;
  fHalt.clear();
  Hub& h = fC.hub();
  Maps& maps = h.maps();
  frame::Prefs* prefs = h.prefs();
  View* head = add<View>();
  head->row().alignItems(1).justify(3);
  head->add<Label>("Controllers and MIDI", 3, Label::Ink, 600);
  head->add<Button>("Close", [this] { if (window()) window()->closeLayer(this); });
  add<Label>(h.status(), 1, Label::Mut);

  View* bar = add<View>();
  bar->row().gap(8).alignItems(1);
  Button* learn = bar->add<Button>(maps.learnOn() ? "Stop learning" : "MIDI learn", [&maps] { maps.learnMode(!maps.learnOn()); });
  learn->setOn(maps.learnOn());
  learn->tip = "Click a knob or fader in the app, then move one on your controller";
  bar->add<Button>("Push window", [this] { fC.openPush(); });
  bar->add<Button>(h.stopped() ? "Start controllers" : "Stop all controllers", [&h] { h.stopAll(!h.stopped()); })->tip =
      "Switch all MIDI controllers off (nothing is read or sent), also after a restart; press again to start them";

  // ---- how new links behave
  View* fresh = add<View>();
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
  fLast = add<Label>("", 1, Label::Mut);
  showLast();
  devices();
  links();
  relayout();
}

void CtlPanel::devices() {
  Hub& h = fC.hub();
  add<Label>("Devices", 2, Label::Ink, 600);
  if (h.devices().empty()) add<Label>("No MIDI device is connected. Plug one in: it turns on by itself.", 2);
  for (auto& d : h.devices()) {
    View* row = add<View>();
    row->row().gap(10).alignItems(1);
    const std::string name = d->name;
    row->add<Toggle>(d->on, [&h, name](bool on) { h.setOn(name, on); })->tip = "Use this device";
    const bool push = d->s && std::string(d->s->profile()) == "push1";
    std::string what = push ? "Ableton Push 1" : d->on ? "MIDI keys and knobs" : "off";
    if (d->isVirtual) what += ", software port";
    row->add<Label>(name + "  (" + what + ")", 2);
    if (!push && !d->outId.empty()) {  // the Push lights up by itself
      row->add<Toggle>(h.surface(name), [&h, name](bool on) { h.setSurface(name, on); })->tip =
          "On: the values of linked knobs go back to it (motor faders, lights). Off: Fortuan sends it nothing";
      row->add<Label>("Control surface", 1, Label::Mut);
    }
    if (!d->halt.empty()) {
      fHalt = d->halt == "loop" ? "Stopped: what Fortuan sent came straight back (a MIDI loop). Turn the device on again to retry."
                                : "Stopped: it sent far too many messages. Turn the device on again to retry.";
      add<Label>(fHalt, 1, Label::Accent);
    }
  }
}

void CtlPanel::links() {
  Maps& maps = fC.hub().maps();
  const auto& all = maps.all();
  int n = 0;
  for (auto& m : all) n += shows(m);
  fShown = n;
  View* head = add<View>();
  head->row().gap(10).alignItems(1);
  head->add<Label>("Links", 2, Label::Ink, 600);
  if (all.empty()) {
    add<Label>("Nothing is linked yet. Press MIDI learn, click a knob or fader in the app, then move one on your controller.", 1, Label::Mut);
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
  View* titles = add<View>();
  titles->row().gap(8);
  int i = 0;
  for (const char* t : {"Device", "Message", "Moves", "Takeover", "Where"}) cell(titles, t, i++, Label::Mut);
  fList = add<ui::ScrollView>();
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
    row->add<Button>(m.id == fSel ? "Close" : "Edit", [this, id] { select(fSel == id ? "" : id); });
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
  add<Label>(Maps::messageName(m) + " moves " + maps.label(m.target), 2, Label::Ink, 600);
  View* a = add<View>();
  a->row().gap(8).alignItems(1);
  a->add<Label>("Range", 1, Label::Mut);
  auto rangeText = [this, target](double lo, double hi) {
    Model& q = fC.hub().model();
    return q.paramText(target, lo) + " to " + q.paramText(target, hi);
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

  View* b = add<View>();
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
