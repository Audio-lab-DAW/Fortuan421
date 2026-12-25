// Fortuan Native (task NGP8): MIDI clock and time code (the page's midi.sync, FT-F39).
// Send: 421Thalamus makes the clock (24 a beat), Start / Continue / Stop, Song Position and MIDI Time Code at the samples they
// belong to (native/engine/mix/np_sync.h); a small thread here hands them to the chosen MIDI outputs every millisecond, with
// the time they are due (the engine's time plus the offset in the window, for the output's own delay).
// Follow: what a MIDI input sends (clock, Start, Continue, Stop, Song Position, time code) moves the song's tempo and transport.
// MIDI ports: the controllers' MIDI system (ctl/midi.h, Core MIDI / WinMM) gives the outputs and inputs; its onSync hands
// incoming clock and time code to syncInput(). syncPorts() holds extra outputs (tests: a virtual port). Messages wait in
// the send thread until their time comes, then go out. Prefs: midi.sync.out, .clock, .mtc, .fps, .port, .offsetMs,
// .follow, .inPort.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "ctl/controllers.h"
#include "ctl/hub.h"
#include "ctl/midi.h"
#include "frame/frame.h"
#include "frame/json.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "song/engine.h"
#include "../../engine/mix/np_sync.h"

namespace fn::rest {

using frame::Json;

std::vector<SyncPort>& syncPorts() { static std::vector<SyncPort> p; return p; }

namespace {
std::mutex gFollowM;
al::sync::SyncFollow gFollow;
std::atomic<bool> gFollowOn{false};
std::string gFollowPort;   // "" = any input

int64_t nowNs() { return (int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

using Ports = std::vector<SyncPort>;

// the send thread: engine -> ports. The engine stamps each message with the time its sample leaves the speakers (a
// little in the future); the message waits here until then (plus the offset), so the other device hears it in time.
struct Sender {
  std::atomic<bool> run{false};
  std::thread th;
  song::Engine* eng = nullptr;
  std::atomic<int64_t> offsetNs{0};
  std::mutex pm;
  std::shared_ptr<const Ports> ports = std::make_shared<Ports>();  // the outputs in use (set on the UI thread)
  std::atomic<uint64_t> sent{0};
  void setPorts(Ports p) { std::lock_guard<std::mutex> g(pm); ports = std::make_shared<const Ports>(std::move(p)); }
  void start(song::Engine* e) {
    if (run) return;
    eng = e; run = true;
    th = std::thread([this] {
      std::vector<song::Engine::SyncMsg> ev, wait;
      while (run) {
        ev.clear();
        if (eng) eng->syncDrain(ev);
        const int64_t off = offsetNs.load();
        for (auto& m : ev) { m.ns += off; if (wait.size() < 8192) wait.push_back(std::move(m)); }
        if (!wait.empty()) {
          std::shared_ptr<const Ports> ps; { std::lock_guard<std::mutex> g(pm); ps = ports; }
          const int64_t now = nowNs();
          size_t k = 0;
          for (; k < wait.size(); ++k) {  // in order; a time more than 2 s away is a broken stamp: send it now
            const auto& m = wait[k];
            if (m.ns > now + 300000 && m.ns < now + 2000000000LL) break;
            for (auto& sp : *ps) if (sp.send) sp.send(m.bytes.data(), (int)m.bytes.size(), m.ns);
            if (!ps->empty()) sent++;
          }
          wait.erase(wait.begin(), wait.begin() + (long)k);
        }
        std::this_thread::sleep_for(std::chrono::microseconds(500));
      }
    });
  }
  void stop() { if (!run) return; run = false; if (th.joinable()) th.join(); }
  ~Sender() { stop(); }
};
Sender& sender() { static Sender s; return s; }

// applies what the followed device did (UI thread, from the pump)
class FollowPump : public View {
 public:
  explicit FollowPump(AppCore& app) : fApp(app) { width(0).height(0); setHidden(true); }
  ~FollowPump() override;   // the window closes: the send thread stops (it reads the engine)
  void wake(double now) override {
    if (!gFollowOn) return;
    syncFollowApply(fApp);
    wakeAt(now + 0.02);
  }
  bool hitSelf(SkPoint) const override { return false; }
 private:
  AppCore& fApp;
};
FollowPump* gPump = nullptr;
FollowPump::~FollowPump() { if (gPump == this) gPump = nullptr; sender().stop(); }

ctl::MidiSystem* midiOf(AppCore& app) {
  auto* c = app.controllers();
  return c ? c->hub().midi() : nullptr;
}

// a controller (Push 1) never gets the clock unless picked by name: it has no use for it
bool controllerPort(const ctl::MidiPort& p) { return ctl::isPush1(p.name) || p.name.find("Push") != std::string::npos; }

// the outputs and inputs the window offers: the MIDI system's (not virtual ones of our own) plus syncPorts()
std::vector<std::string> outNames(AppCore& app) {
  std::vector<std::string> r;
  if (auto* m = midiOf(app))
    for (auto& p : m->ports())
      if (!p.input && std::find(r.begin(), r.end(), p.name) == r.end()) r.push_back(p.name);
  for (auto& sp : syncPorts())
    if (sp.send && std::find(r.begin(), r.end(), sp.name) == r.end()) r.push_back(sp.name);
  return r;
}
std::vector<std::string> inNames(AppCore& app) {
  std::vector<std::string> r;
  if (auto* m = midiOf(app))
    for (auto& p : m->ports())
      if (p.input && std::find(r.begin(), r.end(), p.name) == r.end()) r.push_back(p.name);
  return r;
}

void apply(AppCore& app) {
  frame::Prefs& P = app.frame().prefs;
  ui::ArrangeScreen* A = app.arrangement();
  if (!A) return;
  const bool out = P.flag("midi.sync.out");
  A->engine().syncOut(out, P.flag("midi.sync.clock"), P.flag("midi.sync.mtc"), P.number("midi.sync.fps"));
  sender().offsetNs = (int64_t)(P.number("midi.sync.offsetMs") * 1e6);
  // outputs: the picked one, or every one but the controllers ("All")
  const std::string pick = P.text("midi.sync.port");
  Ports use;
  ctl::MidiSystem* M = midiOf(app);
  if (M && out) {
    for (auto& p : M->ports()) {
      if (p.input || (pick.empty() ? controllerPort(p) : p.name != pick)) continue;
      if (!M->open(p.id)) continue;
      const std::string id = p.id;
      use.push_back({p.name, [M, id](const unsigned char* b, int n, int64_t) { M->send(id, b, (size_t)n); }});
    }
  }
  for (auto& sp : syncPorts())
    if (sp.send && (pick.empty() || sp.name == pick)) use.push_back(sp);
  sender().setPorts(std::move(use));
  // inputs: clock and time code from the MIDI system go to syncInput (by port name)
  if (M) {
    const bool follow = P.flag("midi.sync.follow");
    const std::string inPick = P.text("midi.sync.inPort");
    if (follow) {
      std::vector<std::pair<std::string, std::string>> names;  // id -> name
      for (auto& p : M->ports())
        if (p.input && (inPick.empty() ? !p.isVirtual || p.name == inPick : p.name == inPick)) {
          M->open(p.id);
          names.push_back({p.id, p.name});
        }
      M->onSync = [names](const std::string& id, const uint8_t* b, size_t n) {
        std::string name = id;
        for (auto& [i, nm] : names) if (i == id) name = nm;
        syncInput(name, b, (int)n, (double)nowNs() * 1e-9);
      };
    } else {
      M->onSync = nullptr;
    }
  }
  if (!gPump || gPump->window() != &app.ui()) gPump = app.ui().root()->add<FollowPump>(app);   // owns the send thread's life
  if (out) sender().start(&A->engine()); else sender().stop();
  gFollowOn = P.flag("midi.sync.follow");
  { std::lock_guard<std::mutex> g(gFollowM); gFollowPort = P.text("midi.sync.inPort"); gFollow = al::sync::SyncFollow(); }
  if (gFollowOn) gPump->wakeAt(0);
}

void fillSync(AppCore& app, Sheet* sh) {
  AppCore* ap = &app;
  frame::Prefs& P = app.frame().prefs;
  sh->body->clearChildren();
  auto toggle = [&](const char* key, const char* label) {
    View* r = sh->body->add<View>();
    r->row().alignItems(1).gap(8);
    r->add<ui::Label>(label, 2, ui::Label::Ink)->grow();
    std::string k = key;
    r->add<ui::Toggle>(P.flag(key), [ap, k](bool on) { ap->frame().prefs.set(k, Json(on)); apply(*ap); });
  };
  toggle("midi.sync.out", "Send MIDI clock and time code");
  toggle("midi.sync.clock", "Clock, Start / Stop and Song Position");
  toggle("midi.sync.mtc", "MIDI Time Code");
  {
    View* r = sh->body->add<View>();
    r->row().alignItems(1).gap(6);
    r->add<ui::Label>("Time code frames a second", 2, ui::Label::Ink)->grow();
    const double cur = P.number("midi.sync.fps");
    for (double f : {24.0, 25.0, 29.97, 30.0}) {
      char t[16]; snprintf(t, sizeof t, f == 29.97 ? "%.2f drop" : "%.0f", f);
      auto* b = r->add<ui::Button>(t, [ap, f, sh] { ap->frame().prefs.set("midi.sync.fps", Json(f)); apply(*ap); fillSync(*ap, sh); });
      b->toggles().setOn(std::fabs(cur - f) < 0.01);
    }
  }
  {
    View* r = sh->body->add<View>();
    r->row().alignItems(1).gap(6);
    r->add<ui::Label>("Send this much later (the output's delay)", 2, ui::Label::Ink)->grow();
    auto* f = r->add<ui::NumberField>(P.number("midi.sync.offsetMs"), -50, 200, "ms", 1);
    f->width(80);
    f->onChange = [ap](double v) { ap->frame().prefs.set("midi.sync.offsetMs", Json(v)); apply(*ap); };
  }
  {
    View* r = sh->body->add<View>();
    r->row().alignItems(1).gap(6);
    r->add<ui::Label>("Outputs", 2, ui::Label::Ink)->grow();
    const std::string cur = P.text("midi.sync.port");
    auto* all = r->add<ui::Button>("All", [ap, sh] { ap->frame().prefs.set("midi.sync.port", Json(std::string())); apply(*ap); fillSync(*ap, sh); });
    all->toggles().setOn(cur.empty());
    for (const std::string& n : outNames(app)) {
      auto* b = r->add<ui::Button>(n, [ap, n, sh] { ap->frame().prefs.set("midi.sync.port", Json(n)); apply(*ap); fillSync(*ap, sh); });
      b->toggles().setOn(cur == n);
    }
  }
  toggle("midi.sync.follow", "Follow another device (its clock, Start / Stop, Song Position, time code)");
  {
    View* r = sh->body->add<View>();
    r->row().alignItems(1).gap(6);
    r->add<ui::Label>("Follow from", 2, ui::Label::Ink)->grow();
    const std::string cur = P.text("midi.sync.inPort");
    auto* any = r->add<ui::Button>("Any", [ap, sh] { ap->frame().prefs.set("midi.sync.inPort", Json(std::string())); apply(*ap); fillSync(*ap, sh); });
    any->toggles().setOn(cur.empty());
    for (const std::string& n : inNames(app)) {
      auto* b = r->add<ui::Button>(n, [ap, n, sh] { ap->frame().prefs.set("midi.sync.inPort", Json(n)); apply(*ap); fillSync(*ap, sh); });
      b->toggles().setOn(cur == n);
    }
  }
  const int outs = (int)outNames(app).size();
  sh->note->setText(outs ? std::to_string(outs) + " MIDI output" + (outs == 1 ? "" : "s") + ". The clock follows the song's tempo and its tempo changes; the time code the song's time."
                         : "No MIDI outputs yet: connect a MIDI interface (the clock is ready and goes out as soon as one is there).");
}
}  // namespace

void syncInput(const std::string& port, const unsigned char* b, int n, double tSec) {
  if (!gFollowOn) return;
  std::lock_guard<std::mutex> g(gFollowM);
  if (!gFollowPort.empty() && port != gFollowPort) return;
  gFollow.bytes(b, n, tSec);
}

int syncFollowApply(AppCore& app) {
  int c = 0; double bpm = 0, pos = 0, tsec = -1;
  {
    std::lock_guard<std::mutex> g(gFollowM);
    c = gFollow.take(); bpm = gFollow.bpm; pos = gFollow.posBeats; tsec = gFollow.timeSec;
  }
  if (!c) return 0;
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = songOf(app);
  if (!A || !S) return c;
  // a song with its own tempo changes keeps them: the other device's tempo would overwrite the first one at every change
  if ((c & al::sync::SyncFollow::kTempo) && !S->tempo.on() && bpm >= 20 && bpm <= 999 && std::fabs(bpm - S->bpm) >= 0.05) { S->setBpm(bpm); A->edited(true); }
  if (c & al::sync::SyncFollow::kStop) { if (A->playing()) A->stop(); }
  if (c & al::sync::SyncFollow::kPos) A->locate(pos);
  if ((c & al::sync::SyncFollow::kTime) && !(c & (al::sync::SyncFollow::kStart | al::sync::SyncFollow::kContinue)) && !A->playing() && tsec >= 0)
    A->locate(S->tempo.beatOf(tsec));
  if (c & al::sync::SyncFollow::kStart) A->play(0);
  else if (c & al::sync::SyncFollow::kContinue) A->play(pos);
  return c;
}

void installSync(AppCore& app, Reg& C) {
  AppCore* ap = &app;
  frame::Prefs& P = app.frame().prefs;
  P.define("midi.sync.out", Json(false));
  P.define("midi.sync.clock", Json(true));
  P.define("midi.sync.mtc", Json(false));
  P.define("midi.sync.fps", Json(25.0));
  P.define("midi.sync.offsetMs", Json(0.0));
  P.define("midi.sync.port", Json(std::string()));
  P.define("midi.sync.inPort", Json(std::string()));
  P.define("midi.sync.follow", Json(false));
  if (P.flag("midi.sync.out") || P.flag("midi.sync.follow")) apply(app);
  C("midi.sync", "MIDI clock and time code\u2026", "Transport", "midi clock sync time code mtc follow send external", [ap] {
    apply(*ap);
    fillSync(*ap, openSheet(*ap, "midisync", std::make_unique<Sheet>("MIDI clock and time code", 520)));
  }, [ap] { return ap->frame().prefs.flag("midi.sync.out") || ap->frame().prefs.flag("midi.sync.follow"); });
}

uint64_t syncSent() { return sender().sent; }

void syncShutdown() {
  sender().stop();
  sender().setPorts({});
}

}  // namespace fn::rest
