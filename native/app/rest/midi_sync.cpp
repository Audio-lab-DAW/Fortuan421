// Fortuan Native (task NGP8): MIDI clock and time code (the page's midi.sync, FT-F39).
// Send: 421Thalamus makes the clock (24 a beat), Start / Continue / Stop, Song Position and MIDI Time Code at the samples they
// belong to (native/engine/mix/np_sync.h); a small thread here hands them to the chosen MIDI outputs every millisecond, with
// the time they are due (the engine's time plus the offset in the window, for the output's own delay).
// Follow: what a MIDI input sends (clock, Start, Continue, Stop, Song Position, time code) moves the song's tempo and transport.
// MIDI ports: the platform's MIDI layer (the controllers' ctl/ layer) lists them in syncPorts() and passes incoming bytes to
// syncInput(); tests add a virtual port. Prefs: midi.sync.out, .clock, .mtc, .fps, .port, .offsetMs, .follow.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "arrange/arrange.h"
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

// the send thread: engine -> ports
struct Sender {
  std::atomic<bool> run{false};
  std::thread th;
  song::Engine* eng = nullptr;
  std::atomic<int64_t> offsetNs{0};
  std::mutex pm;
  std::string port;   // "" = every output
  std::atomic<uint64_t> sent{0};
  void start(song::Engine* e) {
    if (run) return;
    eng = e; run = true;
    th = std::thread([this] {
      std::vector<song::Engine::SyncMsg> ev;
      while (run) {
        ev.clear();
        if (eng) eng->syncDrain(ev);
        if (!ev.empty()) {
          std::string p; { std::lock_guard<std::mutex> g(pm); p = port; }
          for (auto& m : ev) {
            const int64_t at = m.ns + offsetNs.load();
            for (auto& sp : syncPorts()) if (sp.send && (p.empty() || sp.name == p)) sp.send(m.bytes.data(), (int)m.bytes.size(), at);
            sent++;
          }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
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

void apply(AppCore& app) {
  frame::Prefs& P = app.frame().prefs;
  ui::ArrangeScreen* A = app.arrangement();
  if (!A) return;
  const bool out = P.flag("midi.sync.out");
  A->engine().syncOut(out, P.flag("midi.sync.clock"), P.flag("midi.sync.mtc"), P.number("midi.sync.fps"));
  sender().offsetNs = (int64_t)(P.number("midi.sync.offsetMs") * 1e6);
  { std::lock_guard<std::mutex> g(sender().pm); sender().port = P.text("midi.sync.port"); }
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
    for (auto& sp : syncPorts()) {
      if (!sp.send) continue;
      const std::string n = sp.name;
      auto* b = r->add<ui::Button>(n, [ap, n, sh] { ap->frame().prefs.set("midi.sync.port", Json(n)); apply(*ap); fillSync(*ap, sh); });
      b->toggles().setOn(cur == n);
    }
  }
  toggle("midi.sync.follow", "Follow another device (its clock, Start / Stop, Song Position, time code)");
  int outs = 0;
  for (auto& sp : syncPorts()) if (sp.send) ++outs;
  sh->note->setText(outs ? std::to_string(outs) + " MIDI output" + (outs == 1 ? "" : "s") + ". The clock follows the song's tempo; the time code the song's time."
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
  if ((c & al::sync::SyncFollow::kTempo) && bpm >= 20 && bpm <= 999 && std::fabs(bpm - S->bpm) >= 0.05) { S->setBpm(bpm); A->edited(true); }
  if (c & al::sync::SyncFollow::kStop) { if (A->playing()) A->stop(); }
  if (c & al::sync::SyncFollow::kPos) A->locate(pos);
  if ((c & al::sync::SyncFollow::kTime) && !(c & (al::sync::SyncFollow::kStart | al::sync::SyncFollow::kContinue)) && !A->playing() && tsec >= 0)
    A->locate(tsec * S->bpm / 60.0);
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

void syncShutdown() { sender().stop(); }

}  // namespace fn::rest
