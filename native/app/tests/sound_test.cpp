// Fortuan Native: Settings > Audio in the running app, clicked with the pointer, with 421Thalamus playing on the null device
// (Linux: a pretend sound card with 4 outputs whose input is a cable from its output, 10 ms longer than it reports).
//   fortuan_native_sound_test --out DIR   (exit code 0 = every check passed; PNGs of the page go to DIR)
#include <atomic>
#include <chrono>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <thread>

#include "core/app_core.h"
#include "cmds/more_commands.h"
#include "core/sound_page.h"
#include "devices/catalog.h"
#include "devices/dock.h"
#include "devices/gauge.h"
#include "devices/song_link.h"
#include "scene.h"
#include "frame/frame.h"
#include "frame/settings.h"
#include "frame/settings_backup.h"
#include "frame/settings_look.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "rest/autofreeze.h"
#include "song/engine.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::frame;
using fn::ui::View;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  std::atomic<bool> ready{false};
  void wakeFromThread() override { ready = true; }
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  bool keys = false, allowed = true;
  int asked = 0;
  void volumeKeys(bool on) override { keys = on; }
  bool volumeKeysAllowed() override { return allowed; }
  void askVolumeKeys() override { ++asked; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(1280, 900, SkColorSpace::MakeSRGB()));
  std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
  int frames = 0;
  double now() const { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); }
  // the real clock: the engine plays in real time beside it
  bool until(double s, const std::function<bool()>& done) {
    for (const double end = now() + s; now() < end;) {
      if (host.ready.exchange(false)) app->engineReady();  // as the platforms do: a message, no frame
      if (app->needsFrame(now())) { app->draw(surf->getCanvas(), 1280, 900, 1, now()); app->frameDone({2.0, -1, 16}); ++frames; }
      if (done()) return true;
      std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }
    return done();
  }
  void run(double s) { until(s, [] { return false; }); }
  void shot(const std::string& file) {
    run(0.3);
    app->draw(surf->getCanvas(), 1280, 900, 1, now(), true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f(file.c_str());
    SkPngEncoder::Encode(&f, pm, {});
  }
  View* find(View* v, const std::function<bool(View*)>& is) {
    if (v->hidden()) return nullptr;
    if (is(v)) return v;
    for (auto& k : v->children()) if (View* f = find(k.get(), is)) return f;
    return nullptr;
  }
  View* named(const std::string& t, View* in = nullptr) {
    auto is = [&](View* v) { return v->describe() == t; };
    if (in) return find(in, is);
    auto ls = app->ui().layers();
    for (auto it = ls.rbegin(); it != ls.rend(); ++it) if (View* f = find(*it, is)) return f;
    return nullptr;
  }
  bool click(View* v) {
    if (!v) return false;
    const SkRect b = v->winRect();
    app->pointer({PointerEvent::Move, b.centerX(), b.centerY()});
    app->pointer({PointerEvent::Down, b.centerX(), b.centerY(), 0, 1, 0});
    app->pointer({PointerEvent::Up, b.centerX(), b.centerY(), 0, 1, 0});
    return true;
  }
  // the button (the k-th) of a settings row, found by the row's label (searched for, so it is in sight)
  View* rowButton(const std::string& label, size_t k = 0) {
    app->ui().closeLayer(app->ui().layers().back());
    openSettings(app->ui(), app->frame().prefs, [this](const std::string& id) { app->frame().cmds.run(id); }, "", label);
    run(0.1);
    View* row = nullptr;
    auto ls = app->ui().layers();
    find(ls.back(), [&](View* v) { if (v->describe() == label && !v->children().empty()) row = v; return row != nullptr; });
    View* name = row ? nameOfRow(row) : nullptr;  // the control is the next thing on the name's line
    if (!name) return nullptr;
    View* control = name->parent()->parent()->children()[1]->children()[0].get();
    return control->describe().rfind("choice ", 0) == 0 ? control->children()[k].get() : control;
  }
  Json ask(const std::string& line) {
    auto a = std::make_shared<std::string>();
    app->arrangement()->engine().send(line, [a](const std::string& r) { *a = r; });
    until(5, [&] { return !a->empty(); });
    return Json::parse(*a);
  }
  void page() { openSettings(app->ui(), app->frame().prefs, [this](const std::string& id) { app->frame().cmds.run(id); }, "audio"); run(1.2); }
};
void env(const char* k, const char* v) {
#ifdef _WIN32
  _putenv_s(k, v);
#else
  setenv(k, v, 1);
#endif
}
// --bluetooth 1: the first output is a Bluetooth speaker. Its volume keys and the speaker button move Fortuan's own level,
// and nothing is sent to the speaker (each volume command makes such a speaker lose about 50 ms of sound).
void bluetoothChecks(Rig& r, const std::string& out) {
  auto start = [&] {
    r.app = std::make_unique<AppCore>(r.host, 0, false);
    r.app->newSong("");
    check(r.until(20, [&] { return r.app->arrangement()->stats.loadOk; }), "Bluetooth: 421Thalamus plays an empty song");
    r.run(1.5);
  };
  auto level = [&] { return r.ask("{\"cmd\":\"outlevel\",\"peek\":true}").getNum("now", -1); };
  auto speaker = [&] { return r.ask("{\"cmd\":\"devices\"}").find("devices")->a[0].getNum("volume"); };
  auto close = [](double a, double b) { return std::fabs(a - b) < 0.01; };
  start();
  SoundPage* S = r.app->sound();
  Prefs* P = &r.app->frame().prefs;
  const double v0 = speaker();
  P->set("audio.buffer", Json("8192"));
  check(r.until(5, [&] { return r.ask("{\"cmd\":\"running\"}").getNum("buffer") == 1024; }) && settingLive()["audio.buffer"].hint().find("takes 15 to 1024 samples: it runs with 1024") != std::string::npos,
        "A size the card doesn't take: the nearest one, and the row says so: " + settingLive()["audio.buffer"].hint());
  P->set("audio.buffer", Json("auto"));
  check(S->volume().own && S->volume().bluetooth && S->volume().v == 1 && r.host.keys, "Bluetooth: the speaker button moves Fortuan's own level, and the keys are wanted");
  check(!S->volumeKey(1), "Volume up at 100 %: the computer gets the key");
  check(S->volumeKey(-1), "Volume down: used");
  r.run(0.4);
  check(close(level(), std::pow(15 / 16.0, 3)) && r.named("Fortuan's volume: 82 %"), "Volume down: one step of 16, and a note says the level");
  r.shot(out + "/volume-key.png");
  for (int i = 0; i < 7; ++i) S->volumeKey(-1);
  r.run(0.4);
  check(close(level(), 0.125), "Eight steps down: the middle");
  S->volumeKey(-1, true);
  r.run(0.4);
  check(close(level(), std::pow(31 / 64.0, 3)), "Shift and Option: a quarter of a step");
  for (int i = 0; i < 20; ++i) S->volumeKey(-1);
  r.run(0.4);
  check(level() == 0 && S->volumeKey(-1), "All the way down: silent, and the key stays Fortuan's");
  int up = 0;
  while (up < 40 && S->volumeKey(1)) ++up;
  r.run(0.4);
  check(up == 16 && level() == 1, "Sixteen steps up: the full level");
  S->setVolume(0.4);
  r.run(0.4);
  check(close(level(), 0.4) && speaker() == v0, "The slider moves Fortuan's level; the speaker was never touched");
  // the setting
  P->set("audio.volumeKeys", Json(false));
  check(!r.host.keys && !S->volumeKey(-1), "Volume keys off: the computer has them");
  r.host.allowed = false;
  P->set("audio.volumeKeys", Json(true));
  check(r.host.keys && r.host.asked == 1, "Volume keys on: the computer asks for its permission");
  // without the permission the keys move the speaker: one note offers it
  r.ask("{\"cmd\":\"null\",\"change\":\"volume\",\"value\":0.5,\"id\":1}");
  check(r.until(3, [&] { return r.named("Don't use the keys") != nullptr; }), "Without the permission: a note offers it");
  r.shot(out + "/volume-keys-note.png");
  r.click(r.named("Allow"));
  check(r.host.asked == 2, "Its button asks the computer");
  r.host.allowed = true;
  // another output, and back
  P->set("audio.output", Json("al-null-2"));
  r.run(2);
  check(!r.host.keys && !S->volume().bluetooth && level() == 1, "Another output: its own volume, the keys are the computer's");
  P->set("audio.output", Json(""));
  r.run(2);
  check(r.host.keys && close(level(), 0.4), "Back on Bluetooth: as loud as it was left");
  // a new start
  r.app.reset();
  start();
  S = r.app->sound();
  check(close(level(), 0.4) && close(S->volume().v, 0.4), "After a restart: as loud as it was left");
  S->normalLevel();
  r.run(2);
  check(level() == 1 && r.app->frame().prefs.text("state.audio.levels").empty(), "Normal level: full again, nothing kept");
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "sound-out";
  bool bt = false;
  for (int i = 1; i + 1 < argc; i += 2) {
    if (std::string(argv[i]) == "--out") out = argv[i + 1];
    if (std::string(argv[i]) == "--bluetooth") bt = true;
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  out = fs::absolute(out).string();
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  env("AL_NULL_OUT_CH", "4");
  env("AL_NULL_EXTRA_DELAY", "480");
  song::useThalamus();
  Rig r;
  r.host.dir = out + "/state";
  if (bt) {
    env("AL_NULL_BLUETOOTH", "1");
    bluetoothChecks(r, out);
    std::printf("%d failed\n", gFails);
    return gFails ? 1 : 0;
  }
  r.app = std::make_unique<AppCore>(r.host, 0, false);
  auto& P = r.app->frame().prefs;
  auto* A = r.app->arrangement();
  auto& live = settingLive();
  auto text = [&](const char* id) { return live[id].value(); };
  r.app->newSong("");
  check(r.until(20, [&] { return A->stats.loadOk; }), "421Thalamus plays an empty song");

  auto drawn = [&] { return (long long)r.app->ui().stats().framesDrawn; };
  r.run(2);
  const long long rest0 = drawn();
  r.run(2);
  const long long rest = drawn() - rest0;  // what the app draws at rest without the page
  check(!r.app->needsFrame(r.now()), "At rest the display clock stops");
  bool heard = false;
  const int asleep = r.frames;
  A->engine().send("{\"cmd\":\"running\"}", [&](const std::string&) { heard = true; });
  check(r.until(2, [&] { return heard; }) && r.frames == asleep, "The engine's answer arrives at rest without a frame");
  r.page();
  const bool known = r.until(3, [&] { return text("audio.nowRate").find("kHz") != std::string::npos; });
  check(known, "Running now: " + text("audio.nowDevice") + "; " + text("audio.nowRate") + "; delay " + text("audio.nowDelay") + "; dropouts " + text("audio.nowDrops"));
  check(r.named(text("audio.nowRate")) != nullptr, "Running now: the page shows it");
  check(settingChoices()["audio.output"].size() == 3 && settingChoices()["audio.outPair"].size() == 2, "The lists hold 2 outputs and the pairs 1 + 2 and 3 + 4");
  r.shot(out + "/audio.png");
  const long long d0 = drawn();
  r.run(2);
  check(drawn() - d0 <= rest + 8, "The page rests between its read-outs (" + std::to_string(drawn() - d0) + " drawn frames in 2 s, " + std::to_string(rest) + " without it)");

  // the test tone: a click plays it, its rows change it, closing the window ends it
  check(r.click(r.rowButton("Test tone")) && r.app->sound()->tone(), "Test tone: a click on Play plays it");
  r.run(0.4);
  Json s;
  P.set("audio.toneKind", Json("pink"));
  r.run(0.2);
  r.app->ui().closeLayer(r.app->ui().layers().back());
  r.run(0.2);
  check(!r.app->sound()->tone(), "Test tone: it ends with the window");

  // the measured delay
  r.page();
  check(r.click(r.rowButton("Measure the delay")) && r.app->sound()->measuring(), "Measure the delay: it starts");
  const bool ended = r.until(8, [&] { return !r.app->sound()->measuring(); });
  check(ended, "Measure the delay: it ends. " + live["audio.measure"].hint());
  r.run(0.8);
  check(live["audio.useMeasured"].button().rfind("Use 9.", 0) == 0 || live["audio.useMeasured"].button().rfind("Use 10", 0) == 0, "The 10 ms the card does not report are found: " + live["audio.useMeasured"].button());
  r.click(r.rowButton("Use what was measured"));
  check(std::fabs(P.number("audio.recOffset") - 10) < 1.1, "Use what was measured sets the recording delay");
  r.shot(out + "/audio-measured.png");

  // the rows reach the engine
  P.set("audio.outPair", Json("1"));
  s = r.ask("{\"cmd\":\"running\"}");
  check(s.getNum("outFirst") == 3, "Output channels 3 + 4");
  P.set("audio.balance", Json(-50.0)); P.set("audio.dcBlock", Json(true)); P.set("audio.ceiling", Json("-6"));
  s = r.ask("{\"cmd\":\"listen\",\"mode\":\"stereo\",\"bal\":-50,\"dc\":true,\"ceil\":-6}");
  const double want = s.getNum("word");
  A->engine().send("{\"cmd\":\"listen\"}", nullptr);
  P.set("audio.balance", Json(-49.0)); P.set("audio.balance", Json(-50.0));
  s = r.ask("{\"cmd\":\"listenstate\"}");
  check(s.getNum("word") == want && s.getNum("ceil") == -600, "Balance, DC and the limiter's level reach the listening stage");

  // the restart: the song is there again and plays on
  A->play(0);
  r.run(0.5);
  const int loads = A->stats.loads;
  r.app->frame().cmds.run("audio.restartEngine");
  check(r.until(10, [&] { return A->stats.loads > loads && A->playing() && A->beatNow() > 1.2; }), "Restart the audio engine: the song plays on");
  s = r.ask("{\"cmd\":\"running\"}");
  check(s.find("open") && s.find("open")->boolean() && s.getNum("rate") == s.getNum("songRate"), "Restart the audio engine: the output is open, the song has its rate");

  // the computer's default output and rate change under it
  P.reset("audio.output");
  r.ask("{\"cmd\":\"null\",\"change\":\"default\",\"id\":2}");
  check(r.until(5, [&] { return r.ask("{\"cmd\":\"running\"}").get("uid") == "al-null-2"; }), "System default: it follows the computer to another output");
  r.run(0.5);
  r.ask("{\"cmd\":\"null\",\"change\":\"rate\",\"value\":96000,\"id\":2}");
  check(r.until(8, [&] { Json j = r.ask("{\"cmd\":\"running\"}"); return j.getNum("rate") == 96000 && j.getNum("songRate") == 96000; }), "Another program sets 96 kHz: the song follows, at its own speed");
  check(A->playing(), "It plays all along");

  // the setups: each keeps its own output
  r.ask("{\"cmd\":\"null\",\"change\":\"rate\",\"value\":48000,\"id\":2}");
  P.set("audio.output", Json("al-null-1"));
  r.run(0.5);
  r.page();
  check(r.click(r.rowButton("Setup in use", 1)) && P.text("audio.setup") == "rec" && P.text("audio.output") == "al-null-1", "Recording setup: a click switches to it");
  P.set("audio.output", Json("al-null-2"));
  P.set("audio.setup", Json("listen"));
  check(P.text("audio.output") == "al-null-1", "Listening setup: its own output is back");
  P.set("audio.setup", Json("rec"));
  check(P.text("audio.output") == "al-null-2" && r.until(3, [&] { return r.ask("{\"cmd\":\"running\"}").get("uid") == "al-null-2"; }), "Recording setup: it kept the output chosen in it, and the sound goes there");
  P.set("audio.setup", Json("listen"));
  r.run(0.5);
  r.shot(out + "/audio-setups.png");
  r.app->ui().closeLayer(r.app->ui().topLayer());

  // the input: its channels, hearing it, its test, and the setup that follows the armed tracks
  auto& FS = r.app->fileServices();
  int aud = -1, ins = -1;
  for (int i = 0; i < (int)A->song()->tracks.size(); ++i) (FS.onAudioTrack(i) ? aud : ins) = i;
  check(aud >= 0 && ins >= 0, "The song has an audio and an instrument track");
  const std::string audId = A->song()->tracks[(size_t)aud].id, insId = A->song()->tracks[(size_t)ins].id;
  A->arm(insId, true);
  check(P.text("audio.setup") == "listen", "Arming an instrument track: still Listening");
  A->arm(audId, true);
  check(P.text("audio.setup") == "rec" && P.text("audio.output") == "al-null-2", "Arming an audio track: the Recording setup, its own output");
  r.run(0.4);
  r.shot(out + "/armed.png");
  P.set("audio.hearInput", Json(true));
  P.set("audio.inputChannels", Json("2"));
  check(FS.monitorLine().find(audId) != std::string::npos && FS.monitorLine().find("[1,1]") != std::string::npos, "Hear yourself: the armed audio track plays input 2: " + FS.monitorLine());
  P.set("audio.hearInput", Json(false));
  check(FS.monitorLine().empty(), "Hear yourself off: the input is no longer played");
  P.set("audio.inputChannels", Json("1+2"));
  A->arm(audId, false);
  check(P.text("audio.setup") == "listen" && P.text("audio.output") == "al-null-1", "Disarmed: back to Listening");
  P.set("audio.armSetup", Json("any"));
  A->arm(insId, false);
  A->arm(insId, true);
  check(P.text("audio.setup") == "rec", "Any track: an instrument track switches too");
  P.set("audio.setup", Json("listen"));
  P.set("audio.armSetup", Json("off"));
  A->arm(audId, true);
  check(P.text("audio.setup") == "listen", "Never: arming changes nothing");
  A->disarmAll();
  P.reset("audio.armSetup");
  P.set("audio.setup", Json("rec"));
  A->arm(audId, true);
  A->disarmAll();
  check(P.text("audio.setup") == "rec", "The Recording setup chosen by hand stays when nothing is armed");
  P.set("audio.setup", Json("listen"));
  r.run(0.5);
  r.page();
  View* testIn = r.rowButton("Test the input");
  check(r.click(testIn), "Test the input, on a card nothing plays through");
  r.run(1);
  check(live["audio.testInput"].hint().find("silence") != std::string::npos, "It shows silence");
  P.set("audio.outPair", Json("0"));        // the pretend input hears outputs 1 + 2
  P.set("audio.input", Json("al-null-1"));  // another input: the test starts again there
  check(live["audio.testInput"].button() == "Test", "Another input ends the test");
  r.run(0.3);
  testIn = r.rowButton("Test the input");
  r.app->sound()->toneOn(true);  // the pretend card's output is its input
  check(r.click(testIn), "Test the input");
  r.run(2);
  const std::string lv = live["audio.testInput"].hint();
  check(lv.find("▮") != std::string::npos && lv.find("dB") != std::string::npos, "It shows the level: " + lv);
  r.shot(out + "/input-test.png");
  r.until(9, [&] { return live["audio.testInput"].button() == "Test"; });
  check(live["audio.testInput"].hint().find("Working") == 0, live["audio.testInput"].hint());
  r.app->sound()->toneOn(false);
  r.run(0.3);
  r.app->ui().closeLayer(r.app->ui().topLayer());

  // unplugged: it stops and asks; back: it is there again; the other choices
  auto level = [&] { return r.ask("{\"cmd\":\"outlevel\",\"peek\":true}").getNum("now", -1); };
  const std::string pull = "{\"cmd\":\"null\",\"change\":\"unplug\",\"id\":1}", plug = "{\"cmd\":\"null\",\"change\":\"plug\",\"id\":1}";
  A->play(0);
  r.run(0.4);
  r.ask(pull);
  check(r.until(3, [&] { return !A->playing(); }), "Unplugged: playback stops");
  r.run(0.3);
  check(r.named("Play through AudioLab null output 2") && r.named("Wait for it"), "Unplugged: it asks");
  r.shot(out + "/unplugged.png");
  r.ask(plug);
  check(r.until(3, [&] { return !r.named("Wait for it") && r.ask("{\"cmd\":\"running\"}").get("uid") == "al-null-1"; }) && !A->playing(), "Back again: the sound is on it, still stopped");
  r.ask(pull);
  r.until(3, [&] { return r.named("Wait for it") != nullptr; });
  r.run(0.3);
  r.click(r.named("Play through AudioLab null output 2"));
  check(P.text("audio.output") == "al-null-2" && r.until(3, [&] { return r.ask("{\"cmd\":\"running\"}").get("uid") == "al-null-2"; }), "Unplugged: a click plays through the other output");
  r.ask(plug);
  r.run(0.5);
  P.set("audio.output", Json("al-null-1"));
  P.set("audio.unplug", Json("keep"));
  A->play(0);
  r.run(0.4);
  r.ask(pull);
  check(r.until(3, [&] { return r.ask("{\"cmd\":\"running\"}").get("uid") == "al-null-2"; }) && A->playing(), "Unplugged, keep playing: it goes on through the default output");
  r.ask(plug);
  check(r.until(3, [&] { return r.ask("{\"cmd\":\"running\"}").get("uid") == "al-null-1"; }), "Keep playing: back on the chosen output when it is there again");

  // a device Fortuan never played through starts at 20 %
  r.ask("{\"cmd\":\"null\",\"change\":\"reuid\",\"value\":5,\"id\":2}");
  r.run(0.6);
  P.set("audio.output", Json("al-null-2-port5"));
  r.run(2);
  check(std::fabs(level() - 0.2) < 0.01 && r.app->sound()->quietStart() && r.named("Normal level"), "A new device starts at 20 % and says so");
  r.click(r.named("Normal level"));
  r.run(2);
  check(level() == 1 && !r.app->sound()->quietStart(), "Normal level");
  P.set("audio.output", Json("al-null-1"));
  r.run(2);
  P.set("audio.output", Json("al-null-2-port5"));
  r.run(2);
  check(level() == 1, "The second time it is known: full level");

  // a headset in call mode
  P.set("audio.output", Json("al-null-2-port5"));
  r.ask("{\"cmd\":\"null\",\"change\":\"rate\",\"value\":16000,\"id\":1}");
  r.run(0.3);
  P.set("audio.output", Json("al-null-1"));
  const std::string call = "Headset in call mode: music loses its highs";
  check(r.until(3, [&] { return r.named(call) != nullptr; }) && r.named("Use AudioLab null output 2"), "Check the output device: 16 kHz is said, with a better output");
  if (View* l = r.named(call)) {
    const SkRect n = l->parent()->winRect();
    check(n.height() <= 40 && n.right() > 1260 && n.bottom() > 880, "It is one low line in the corner (" + std::to_string((int)n.width()) + " x " + std::to_string((int)n.height()) + ")");
  }
  r.shot(out + "/output-note.png");
  check(r.until(8, [&] { return !r.named(call); }), "It goes by itself, without a click");
  P.set("audio.output", Json("al-null-2-port5"));
  r.run(1);
  P.set("audio.output", Json("al-null-1"));
  r.run(1.5);
  check(!r.named(call), "The same output again: it is not said twice");
  check(live["audio.checkDevice"].hint().find("call mode") != std::string::npos, "Settings still says it: " + live["audio.checkDevice"].hint());

  // Interface and DAC: known models, the mode, the card's own rate and volume, the bit-perfect check
  {
    DeviceProfile d;
    check(deviceProfile("Speakers (Scarlett 18i20 USB)", "", d) && d.name == "Focusrite Scarlett 18i20" && d.ins == 18 && d.outs == 20 && !d.dac, "Profiles: a Scarlett 18i20 by its name");
    check(deviceProfile("Zoom AMS-24", "", d) && d.name == "Zoom AMS-24" && d.outs == 4 && d.maxRate == 96000, "Profiles: a Zoom AMS-24");
    check(deviceProfile("M-Track Solo", "", d) && d.maxRate == 48000 && d.bits == 16, "Profiles: an M-Track Solo has its own limits");
    check(deviceProfile("USB Audio", "chord", d) && d.dac && d.maxRate == 768000, "Profiles: one chosen by hand");
    check(!deviceProfile("MacBook Pro Speakers", "", d) && deviceKind("MacBook Pro Speakers", "built-in", 0, 2, nullptr) == DeviceKind::BuiltIn, "Profiles: built-in speakers are no known model");
    check(deviceKind("USB Audio Device", "USB", 2, 2, nullptr) == DeviceKind::Interface && deviceKind("SMSL DAC", "USB", 0, 2, nullptr) == DeviceKind::Dac, "Kinds: an interface, a DAC");
  }
  P.set("audio.output", Json("al-null-1"));
  P.set("audio.sampleRate", Json("48000"));
  auto rate = [&] { return r.ask("{\"cmd\":\"running\"}").getNum("rate"); };
  auto songRate = [&] { return r.ask("{\"cmd\":\"running\"}").getNum("songRate"); };
  check(r.until(5, [&] { return rate() == 48000 && songRate() == 48000; }), "Sample rate: 48 kHz sets the card to it");
  r.page();
  r.run(1);
  bool offers = false;
  for (auto& o : settingChoices()["audio.sampleRate"]) offers |= o == "192000|192 kHz";
  check(offers, "Sample rate: the rates the card offers are in the list");
  P.set("audio.profile", Json("scarlett"));
  check(text("audio.deviceIs").rfind("Focusrite Scarlett, up to 192 kHz, 24 bit", 0) == 0, "Device profile: " + text("audio.deviceIs"));
  check(live["audio.deviceMode"].hint().find("Interface mode because this is recognised as Focusrite") != std::string::npos, "Made for: " + live["audio.deviceMode"].hint());
  check(r.click(r.rowButton("Recommended settings")) && P.text("audio.buffer") == "128" && P.text("audio.sampleRate") == "48000", "Recommended settings: an interface gets 128 samples");
  check(r.until(5, [&] { return r.ask("{\"cmd\":\"running\"}").getNum("buffer") == 128; }), "Recommended settings: the card runs with them");
  for (int n : {32, 8192}) {  // the ends of the list (25 Dec 2026)
    P.set("audio.buffer", Json(std::to_string(n)));
    check(r.until(5, [&] { return r.ask("{\"cmd\":\"running\"}").getNum("buffer") == n; }) && live["audio.buffer"].hint().rfind("Samples;", 0) == 0, "Buffer: the card runs with " + std::to_string(n));
  }
  {  // 8192 samples last 170 ms: between two buffers the playhead glides on, also round a loop
    song::Engine& e = r.app->arrangement()->engine();
    e.setLoop(true, 0, 2);
    r.app->arrangement()->play(0);
    r.run(1);
    double was = e.beat(r.now()), at = r.now(), still = 0, longest = 0, over = 0;
    r.until(2.5, [&] {
      const double b = e.beat(r.now()), t = r.now();
      still = b == was ? still + t - at : 0;
      longest = std::max(longest, still);
      over = std::max(over, b);
      was = b; at = t;
      return false;
    });
    r.app->arrangement()->stop();
    e.setLoop(false, 0, 0);
    char say[120];
    std::snprintf(say, sizeof say, "Buffer of 8192: the playhead glides on (still for %.0f ms at most), inside the loop (up to beat %.2f)", longest * 1000, over);
    check(longest < 0.06 && over > 1.5 && over <= 2.001, say);
  }
  P.set("audio.buffer", Json("128"));
  // another program changes the rate: set back; when it insists, followed; with the switch off, followed at once
  r.run(2.2);
  const std::string to96 = "{\"cmd\":\"null\",\"change\":\"rate\",\"value\":96000,\"id\":1}";
  r.ask(to96);
  r.run(1.5);
  check(rate() == 48000 && songRate() == 48000, "Keep the rate: another program's 96 kHz is set back to 48");
  r.ask(to96);
  r.run(1.5);
  check(r.until(5, [&] { return rate() == 96000 && songRate() == 96000; }), "Keep the rate: a program that insists is followed");
  P.set("audio.sampleRate", Json("44100"));
  check(r.until(5, [&] { return rate() == 44100 && songRate() == 44100; }), "Sample rate: a new choice counts again");
  P.set("audio.keepRate", Json(false));
  r.run(2.2);
  r.ask(to96);
  r.run(1.5);
  check(rate() == 96000 && songRate() == 96000, "Keep the rate, off: the song follows the other program");
  P.set("audio.keepRate", Json(true));
  check(r.until(5, [&] { return rate() == 44100 && songRate() == 44100; }), "Keep the rate, on again: the chosen rate is back");
  // the card's own volume
  auto volume = [&] { const Json j = r.ask("{\"cmd\":\"devices\"}"); return j.find("devices")->a[0].getNum("volume"); };
  const double v0 = volume();
  r.until(7, [&] { r.page(); return std::fabs(P.number("audio.deviceVolume") - std::round(v0 * 100)) < 0.5; });
  check(std::fabs(P.number("audio.deviceVolume") - std::round(v0 * 100)) < 0.5, "The card's volume: the slider shows " + std::to_string(P.number("audio.deviceVolume")));
  check(ownData(P, "audio.deviceVolume"), "The card's volume is in no backup and no reset");
  P.set("audio.deviceVolume", Json(30.0));
  check(r.until(3, [&] { return std::fabs(volume() - 0.3) < 0.005; }), "The card's volume: the slider moves it");
  P.reset("audio.deviceVolume");
  r.run(0.5);
  check(std::fabs(volume() - 0.3) < 0.005 && P.number("audio.deviceVolume") == 30, "The card's volume: a reset leaves it");
  std::string why = live["audio.bitCheck"].hint();
  check(text("audio.bitCheck") == "No" && why.find("30 %") != std::string::npos && why.find("Bit-perfect is off") != std::string::npos, "Bit-perfect check: " + why);
  check(r.click(r.rowButton("Its volume at 100 %")) && r.until(3, [&] { return volume() > 0.999; }), "The card's volume: 100 % by its button");
  P.set("audio.bitPerfect", Json(true));
  r.run(0.5);
  check(r.until(3, [&] { return text("audio.bitCheck").rfind("Yes", 0) == 0; }), "Bit-perfect check: " + text("audio.bitCheck") + ". " + live["audio.bitCheck"].hint());
  P.reset("audio.bitPerfect");
  // a card with a fixed level
  P.set("audio.output", Json("al-null-2-port5"));
  r.run(1);
  check(live["audio.volumeFull"].button() == "Fixed" && live["audio.deviceVolume"].hint().find("fixed level") != std::string::npos, "A card with a fixed level says so");
  P.set("audio.deviceVolume", Json(10.0));
  check(P.number("audio.deviceVolume") == 100, "A card with a fixed level: the slider goes back");
  // the Mixer's speaker button: the card's own volume, or Fortuan's level before a card with a fixed one
  SoundPage* SP = r.app->sound();
  check(SP->volume().own && SP->volume().v == 1 && !SP->volume().name.empty(), "Speaker button, fixed level: " + SP->volume().name);
  SP->setVolume(0.5);
  r.run(0.5);
  check(std::fabs(level() - 0.5) < 0.01 && live["audio.normalLevel"].button() == "Normal level", "Speaker button, fixed level: it moves Fortuan's own level");
  SP->normalLevel();
  r.run(2);
  check(level() == 1 && SP->volume().v == 1, "Speaker button: the normal level again");
  P.set("audio.output", Json("al-null-1"));
  r.run(2);  // its sound has faded in
  SP->setVolume(0.6);
  check(!SP->volume().own && r.until(3, [&] { return std::fabs(volume() - 0.6) < 0.005; }) && level() == 1, "Speaker button: it moves the card's own volume");
  SP->setVolume(1);
  r.until(3, [&] { return volume() > 0.999; });
  P.reset("audio.profile");
  r.run(0.5);
  r.rowButton("dac");
  r.shot(out + "/audio-dac.png");

  // several cores at once: the setting reaches the engine, also after another song
  auto threads = [&] { const Json j = r.ask("{\"cmd\":\"twobuf\"}"); return (int)(j.find("twoBuf") ? j.find("twoBuf")->getNum("threads") : 0); };
  P.set("audio.threads", Json("3"));
  check(r.until(3, [&] { return threads() == 3; }), "Processing threads: 3 reach the engine");
  P.reset("audio.threads");
  check(r.until(3, [&] { return threads() >= 2 && threads() != 3; }), "Processing threads: Automatic again (" + std::to_string(threads()) + ")");
  // a gap in the sound names the track that costs the most
  A->song()->addAudioTrack(0, "Drums & Co", "", 0, "", "Add a track");
  const std::string heavy = A->song()->tracks.back().id, name = A->song()->tracks.back().name;
  A->engine().onDevice("{\"ev\":\"dropout\",\"n\":1,\"track\":\"" + heavy + "\",\"share\":84,\"all\":120,\"live\":false,\"threads\":2}");
  r.run(0.2);
  check(!r.named("The sound drops out. The heaviest track is \xE2\x80\x9C" + name + "\xE2\x80\x9D: it needs 84 % of the time of one core"), "Dropout: one gap shows no note");
  // the note comes once a minute at most: a busy machine may just have had a real dropout, then this one waits for its turn
  bool noted = false; const double noteT = r.now();
  while (!noted && r.now() - noteT < 65) {
    A->engine().onDevice("{\"ev\":\"dropout\",\"n\":4,\"track\":\"" + heavy + "\",\"share\":84,\"all\":120,\"live\":false,\"threads\":2}");
    r.run(0.4);
    noted = r.named("The sound drops out. The heaviest track is \xE2\x80\x9C" + name + "\xE2\x80\x9D: it needs 84 % of the time of one core") != nullptr;
  }
  r.shot(out + "/dropout.png");
  check(noted, "Dropout: when it keeps happening, a note names the track");
  check(text("audio.nowDrops").find(name) != std::string::npos || text("audio.nowDrops").rfind("None", 0) == 0, "Dropout: the Settings row: " + text("audio.nowDrops"));

  // Settings > Performance: freeze heavy tracks in the background. The engine's own check is tools/native-lab/nb_autofreeze_check.py;
  // here: the switch, when it is due, and that the song knows nothing of it
  {
    const char* key = "performance.freeze";
    check(!P.flag(key) && live[key].hint().find("now") == std::string::npos, "Background freeze: off by default");
    std::vector<float> L(48000 * 3);
    for (size_t i = 0; i < L.size(); ++i) L[i] = 0.2f * std::sin(float(i) * 0.05f) * std::exp(-float(i % 24000) / 9000.f);
    std::string err;
    std::vector<std::string> ids;
    song::Song& S = *A->song();
    for (int k = 0; k < 2; ++k) {
      const std::string buf = S.addAudio(L, L, 48000, err);
      int t = -1;
      S.addAudioTrack((int)S.tracks.size() - 1, "Heavy", buf, 0, "Tone", "Add a track", &t);
      S.addFx(t, "delay", {});
      S.addFx(t, "filter", {});
      ids.push_back(S.tracks[t].id);
    }
    const int other = S.trackIndex(heavy);
    A->selectTrack(other);
    A->edited(true);
    r.run(1);
    rest::AutoFreeze::share = 0.0001;  // any machine: these two are heavy enough
    auto* F = r.app->autoFreeze();
    auto state = [&](const std::string& id) { const Json j = r.ask("{\"cmd\":\"freeze\",\"state\":true}"); if (const Json* t = j.find("tracks")) for (auto& x : t->a) if (x.get("id") == id) return (int)x.getNum("state"); return -1; };
    auto files = [] { int n = 0; std::error_code ec; for (auto& e : fs::directory_iterator(rest::AutoFreeze::folder(), ec)) n += e.path().extension() == ".frz"; return n; };
    auto playFor = [&](double s) { A->play(0); r.run(s); A->stop(); };
    playFor(2);
    r.run(6);
    check(state(ids[0]) == 0 && files() == 0, "Background freeze: nothing happens while it is off");
    const int before = r.frames;
    r.run(2);
    const int still = r.frames - before;  // what the standing app draws anyway
    const auto seq = S.history().seq();
    P.set(key, Json(true));
    check(r.until(25, [&] { return F->frozen() >= 2; }) && r.until(3, [&] { return state(ids[0]) == 1 && state(ids[1]) == 1; }), "on: both tracks play from recordings a few seconds after the last thing anybody did");
    check(S.history().seq() == seq && files() >= 2, "the song has no edit from it, the recordings are in their folder");
    check(live[key].hint().find("tracks play from a recording now") != std::string::npos, "the row says how many");
    const int asleep = r.frames;
    r.run(2);
    check(r.frames - asleep <= still + 20, "nothing left to do: no frames for it (" + std::to_string(r.frames - asleep) + ", switched off " + std::to_string(still) + ")");
    r.rowButton("Freeze heavy tracks in the background");
    r.shot(out + "/freeze-setting.png");
    r.app->ui().closeLayer(r.app->ui().layers().back());
    A->play(0); r.run(0.7);
    check(state(ids[0]) == 1 && state(ids[1]) == 1, "they stay recordings while the song plays");
    A->selectTrack(S.trackIndex(ids[0]));
    r.run(0.4);
    check(state(ids[0]) != 1 && state(ids[1]) == 1, "a selected track goes back to itself, the other one does not");
    A->stop();
    A->selectTrack(other);
    check(r.until(20, [&] { return state(ids[0]) == 1; }), "left alone again: it is a recording again");
    S.addFx(S.trackIndex(ids[1]), "util", {});
    A->edited(true);
    r.run(0.8);
    check(state(ids[1]) == 0 && state(ids[0]) == 1, "an edited track is live, the other one is not touched");
    check(r.until(20, [&] { return state(ids[1]) == 1; }), "and it is recorded again as it is now");
    P.set(key, Json(false));
    r.run(0.5);
    check(state(ids[0]) == 0 && state(ids[1]) == 0 && files() == 0 && F->frozen() == 0, "off again: every track is live, the folder is empty");
  }

  // the measuring devices hear what passes through them: a steady A2 with overtones, through all four of them
  {
    std::vector<float> L(48000 * 12);
    for (size_t i = 0; i < L.size(); ++i) for (int h = 1; h < 5; ++h) L[i] += 0.1f / h * (float)std::sin(2 * M_PI * 110 * h * double(i) / 48000);
    std::string err;
    song::Song& S = *A->song();
    const std::string buf = S.addAudio(L, L, 48000, err);
    int t = -1;
    S.addAudioTrack((int)S.tracks.size() - 1, "Tone", buf, 0, "Tone", "Add a track", &t);
    std::map<std::string, std::string> id;
    for (const char* k : {"spec", "loud", "tuner", "measure"}) {
      S.addFx(t, dev::newFx(*dev::Catalog::get().fx(k), std::string("ms-") + k));
      id[k] = std::string("ms-") + k;
    }
    A->selectTrack(t);
    A->edited(true);
    r.run(1);
    r.app->devicesDock()->setFolded(false);
    A->play(0);
    auto& G = dev::gauges();
    const bool all = r.until(12, [&] {
      const dev::Gauge &l = G.of(id["loud"]), &m = G.of(id["measure"]);
      return l.history >= 32 && l.last.I > -60 && m.history >= 32 && m.loudest() >= 0 && G.of(id["spec"]).loudest() >= 0 && G.of(id["tuner"]).heldHz > 0;
    });
    r.shot(out + "/measuring.png");
    const auto& tops = G.of(id["spec"]).tops;
    check(std::any_of(tops.begin(), tops.end(), [](const dev::Gauge::Top& q) { return q.note == 45 && std::fabs(q.hz - 110) < 1; }), "the Spectrum names the A of that tone");
    const dev::Gauge &sp = G.of(id["spec"]), &lo = G.of(id["loud"]), &tu = G.of(id["tuner"]), &me = G.of(id["measure"]);
    char b[200];
    std::snprintf(b, sizeof b, "loudest %.1f Hz, integrated %.1f LUFS, peak %.1f dB, the Tuner reads %.2f Hz, %d readings", sp.loudestHz(), lo.last.I, lo.maxPeak, tu.heldHz, lo.history);
    double pk = 0;
    for (float x : L) pk = std::max(pk, (double)std::fabs(x));
    check(all && std::fabs(sp.loudestHz() - 110) < 4 && std::fabs(tu.heldHz - 110) < .1 && std::fabs(lo.maxPeak - 20 * std::log10(pk)) < .5 && lo.last.I > -30 && lo.last.I < -10,
          std::string("Spectrum, Loudness and Tuner read what the engine plays: ") + b);
    check(std::fabs(me.last.I - lo.last.I) < .3 && me.corr > .95 && me.waves > 100, "the Meter agrees, and one sound on both sides is mono");
    A->stop();
    r.run(1.5);
    const int after = G.of(id["loud"]).history;
    G.reset(id["loud"]);
    A->play(0);
    r.run(2);
    check(after >= 32 && G.of(id["loud"]).history < after && G.of(id["loud"]).history >= 10 && G.of(id["measure"]).history > after, "Reset starts one device's reading again, the others go on");
    A->stop();
    const int sel = S.trackIndex(heavy);
    A->selectTrack(sel);  // another track shows: the engine sends no samples of these any more, the loudness goes on
    r.run(.5);
    const auto sounded = G.of(id["spec"]).sounded;
    const int was = G.of(id["measure"]).history;
    A->play(0);
    r.run(2);
    check(G.of(id["spec"]).sounded == sounded && G.of(id["measure"]).history >= std::min(was + 10, (int)dev::Gauge::kHistory), "out of sight only the loudness is measured on");
    A->stop();
  }

  // the Volume Shaper starts its curve from another track's notes: a tone is heard from the first note on; without a track
  // nothing starts the curve and the sound rests at its end
  {
    std::vector<float> L(48000 * 12);
    for (size_t i = 0; i < L.size(); ++i) L[i] = .3f * (float)std::sin(2 * M_PI * 220 * double(i) / 48000);
    std::string err, from;
    song::Song& S = *A->song();
    const int kick = cmds::addInstrumentTrack(*r.app, "kick");
    from = S.tracks[kick].id;
    song::Song::ENote hit;
    hit.s = 2;
    S.setClipNotes(S.addMidiClip(kick, 0, 4), {hit}, false);
    const auto on = fm::scene::noteStarts(S.value().get("tracks").at(kick));
    const double first = on.empty() ? 1e9 : on.front();
    const std::string buf = S.addAudio(L, L, 48000, err);
    const dev::DeviceDef& vd = *dev::Catalog::get().fx("ftvs");
    int t = -1;
    for (const char* k : {"with", "none"}) {
      S.addAudioTrack((int)S.tracks.size() - 1, "Shaped", buf, 0, "Shaped", "Add a track", &t);
      dev::DeviceState vs = dev::DeviceState::fresh(vd, std::string("vs-") + k);
      dev::setCurve(vs, "pts", {{0, 1, 0}, {1, 0, 0}});  // full at the note, nothing once it has run through
      vs.s["cyc"] = "4";
      vs.s["trig"] = "note";
      if (k[0] == 'w') vs.keySrc = from;
      S.addFx(t, dev::fxValue(dev::newFx(vd, vs.id), vs));
      S.addFx(t, dev::newFx(*dev::Catalog::get().fx("loud"), std::string("vl-") + k));
    }
    A->edited(true);
    r.run(1);
    A->play(first);
    r.run(1.5);
    const double with = dev::gauges().of("vl-with").maxPeak, none = dev::gauges().of("vl-none").maxPeak;
    A->stop();
    char b[160];
    std::snprintf(b, sizeof b, "first note at beat %.2f, %.1f dB with its notes, %.1f dB without", first, with, none);
    check(first < 1e8 && with > -14 && none < -50, std::string("the Volume Shaper starts from a track's notes: ") + b);
  }

  {  // lowest latency (24 Dec 2026): what a device's name and its track say when the pointer is on them, and the small buffer
    P.set("audio.buffer", Json("512"));
    r.run(0.8);
    P.set("audio.buffer", Json("auto"));
    song::Song& S = *A->song();
    while (!r.app->ui().layers().empty()) r.app->ui().closeLayer(r.app->ui().layers().back());  // Settings
    int t = 0;
    auto with = [&](const char* fx) {  // a track with this effect behind its instrument, shown in the Devices panel
      t = cmds::addInstrumentTrack(*r.app, "acid");
      S.addFx(t, dev::newFx(*dev::Catalog::get().fx(fx), std::string("lat-") + fx));
      A->edited(true);
      A->selectTrack(t);
      r.run(1.5);
    };
    auto tip = [&](const char* name) {
      View* v = r.named(name, r.app->ui().root());
      if (!v) return std::string("not there");
      const SkRect b = v->winRect();
      r.app->pointer({PointerEvent::Move, b.centerX(), b.centerY()});
      r.run(1);
      return r.app->ui().tipText(v);
    };
    with("comp");
    const std::string comp = tip("rail Compressor");
    r.shot(out + "/latency-compressor.png");
    with("limit");
    const std::string lim = tip("rail Limiter");
    r.shot(out + "/latency-limiter.png");
    check(comp.rfind("Compressor \xC2\xB7 No delay\n", 0) == 0 || comp.rfind("No delay\n", 0) == 0, "The Compressor's name says: " + comp);
    check(lim.rfind("3.0 ms delay (", 0) == 0, "The Limiter's name says: " + lim);
    const std::string all = A->engine().delayOfAll(S.tracks[t].id);
    check(all.find("ms delay") != std::string::npos, "The whole track: " + all);

    auto buffer = [&] { return (int)r.ask("{\"cmd\":\"running\"}").getNum("buffer"); };
    const std::string id = S.tracks[t].id;
    const int usual = buffer();
    A->arm(id, true);
    check(usual == 512 && r.until(3, [&] { return buffer() == 128; }), "The track is armed: the sound card takes 128 samples");
    A->arm(id, false);
    check(r.until(4, [&] { return buffer() == 512; }), "No longer armed: its usual 512");
    P.set("audio.lowMonitor", Json(false));
    A->arm(id, true);
    r.run(1);
    check(buffer() == 512, "Reduced latency off: 512, also while it is armed");
    A->arm(id, false);
    P.set("audio.lowMonitor", Json(true));
  }

  r.app->frame().cmds.run("audio.panic");
  r.run(0.3);
  check(!A->playing() && r.ask("{\"cmd\":\"status\"}").getNum("hushes") >= 1, "Stop all sound");
  r.app.reset();
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
