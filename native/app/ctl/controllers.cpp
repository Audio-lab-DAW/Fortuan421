// Fortuan Native (task NUI stage 12): the controllers in the app (see controllers.h).
#include "ctl/controllers.h"

#include <chrono>

#include "core/ui/widgets.h"
#include "ctl/push1.h"
#include "ctl/push_view.h"
#include "frame/frame.h"

namespace fn::ctl {

// The hub's link to the frame clock: one view (not in the tree) that the window wakes when the hub's next due time comes.
class Controllers::Clock : public ui::View {
 public:
  Hub* hub = nullptr;
  void wake(double) override {
    if (hub) hub->tick();
  }
};

namespace {
double steadyNow() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// The Controllers window: every MIDI device with its switch, what MIDI learn bound, MIDI learn and the Push window.
class CtlPanel : public ui::Box {
 public:
  CtlPanel(Controllers& c) : ui::Box(ui::Box::Panel, 10, true), fC(c) {
    width(460).padding(14).gap(8);
    rebuild();
  }
  std::string describe() const override { return "Controllers"; }
  void later() { wakeAt(now()); }  // rebuilt on the next frame: the click that asked may be on a row about to go
  void wake(double) override { rebuild(); }
  void rebuild() {
    clearChildren();
    Hub& h = fC.hub();
    add<ui::Label>("Controllers and MIDI", 3, ui::Label::Ink, 600);
    add<ui::Label>(h.status(), 1, ui::Label::Mut);
    if (h.devices().empty()) add<ui::Label>("No MIDI device is connected. Plug one in: it turns on by itself.", 2);
    for (auto& d : h.devices()) {
      ui::View* row = add<ui::View>();
      row->row().gap(10).alignItems(1);
      const std::string name = d->name;
      row->add<ui::Toggle>(d->on, [&h, name](bool on) { h.setOn(name, on); });
      std::string what = d->s ? (std::string(d->s->profile()) == "push1" ? "Ableton Push 1" : "MIDI keys and knobs") : "off";
      if (d->isVirtual) what += ", software port";
      row->add<ui::Label>(name + "  (" + what + ")", 2);
    }
    add<ui::Label>("MIDI learn", 2, ui::Label::Ink, 600);
    if (h.maps().empty()) add<ui::Label>("Nothing learned yet. Touch a knob in the app, choose MIDI learn, move a control.", 1, ui::Label::Mut);
    for (auto& m : h.maps()) {
      ui::View* row = add<ui::View>();
      row->row().gap(10).alignItems(1);
      const char* kind = m.type == 'c' ? "CC" : m.type == 'n' ? "Note" : "Pitch bend";
      const std::string tgt = m.target;
      row->add<ui::Label>(std::string(kind) + " " + std::to_string(m.num) + " ch " + std::to_string(m.ch + 1) + " on " + m.dev + "  ->  " + tgt, 1);
      row->add<ui::Button>("Remove", [&h, tgt] { h.unmap(tgt); });
    }
    ui::View* row = add<ui::View>();
    row->row().gap(8);
    row->add<ui::Button>(h.learning().empty() ? "MIDI learn" : "Cancel learn", [this] {
      Hub& hh = fC.hub();
      hh.learn(hh.learning().empty() ? fC.learnTarget : "");
    });
    row->add<ui::Button>("Push window", [this] { fC.openPush(); });
    row->add<ui::Button>("Stop all controllers", [this] { fC.hub().stopAll(); });
    relayout();
  }

 private:
  Controllers& fC;
};
}  // namespace

Controllers::Controllers(frame::AppFrame& fr, ui::Window& w, Model& model, std::unique_ptr<MidiSystem> midi)
    : fFr(fr), fWin(w), fClock(std::make_unique<Clock>()) {
  fHub = std::make_unique<Hub>(std::move(midi), model, &fr.prefs, steadyNow);
  fClock->hub = fHub.get();
  fHub->wakeAt = [this](double due) { fWin.wakeAt(fClock.get(), fWin.now() + std::max(0.0, due - fHub->now())); };
  fHub->onChanged = [this] {
    for (ui::View* l : fWin.layers()) {
      if (l->describe() == "Controllers") static_cast<CtlPanel*>(l)->later();
      if (l->describe() == "Push 1") static_cast<PushView*>(l)->hubChanged();
    }
  };
  fHub->rewake();
  fObs = fr.prefs.observe([this](const std::string& id) {
    if (id == "midi.padBrightness" || id == "midi.pushHold")
      if (Push1* p = fHub->push()) p->reloadOpts();
    if (id == "midi.push1") fHub->scan();
  });

  auto& R = fr.cmds;
  R.add({"ctl.learn", "MIDI learn", "Edit", "midi map controller knob", Key::L, kPrimary, [this] {
           if (learnTarget.empty()) { fWin.notify("Touch a knob in the app first, then MIDI learn binds the next control you move."); return; }
           fHub->learn(learnTarget);
           fWin.notify("Move a control on your MIDI device.");
         }});
  R.add({"ctl.stopAll", "Stop all controllers (MIDI control off)", "Edit", "midi off", Key::Unknown, 0, [this] { fHub->stopAll(); }});
  R.add({"ctl.mappings", "Controllers and MIDI mappings", "Help", "midi devices push keyboard", Key::Unknown, 0, [this] { openWindow(); }});
  R.add({"view.push", "Push window", "View", "ableton push 1 pads screen", Key::Unknown, 0, [this] { openPush(); }});
  R.add({"midi.pressure", "Pad and key pressure on or off", "Edit", "aftertouch", Key::Unknown, 0, [this] {
           if (Push1* p = fHub->push()) {
             auto o = p->opts();
             o.pressure = o.pressure ? 0 : 1;
             p->setOpts(o);
             fWin.notify(o.pressure ? "Pad pressure on" : "Pad pressure off");
           }
         }});
  R.add({"ctl.chordMatchPush", "Chord Match on the Push pads (Shift + Note)", "View", "chord match push pads chords", Key::Unknown, 0, [this] {
           if (Push1* p = fHub->push()) {
             const bool on = p->mode() != Push1::Mode::Chord;
             p->setChordMatch(on);
             fWin.notify(on ? "Chord Match on the Push" : "Push back to Note mode");
           } else {
             fWin.notify("No Push 1 is on");
           }
         }});
  R.install(w);
}

Controllers::~Controllers() {
  fFr.prefs.unobserve(fObs);
  for (ui::View* l : fWin.layers())
    if (l->describe() == "Push 1" || l->describe() == "Controllers") fWin.closeLayer(l);
  fHub.reset();  // goodbye to every controller while the window still exists
}

ui::View* Controllers::openWindow() {
  for (ui::View* l : fWin.layers())
    if (l->describe() == "Controllers") return l;
  return fWin.openLayer(std::make_unique<CtlPanel>(*this), {80, 80});
}

ui::View* Controllers::openPush() { return openPushWindow(fWin, *fHub); }

}  // namespace fn::ctl
