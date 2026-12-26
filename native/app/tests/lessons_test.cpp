// Fortuan Native: Tutorials and the ? menu (lessons/). Parts, so that they can run side by side (--only a,b; none = all):
//   words    the texts, the commands, the ? menu, the Tutorials window, pointing
//   course   the first four by hand and with "Do it for me", Next, the list of steps, progress, keep or take away at the end
//   alone0 .. alone5   "Show me" then "Do it for me" on every step of every tutorial in one of six songs: shown and put back,
//            done, as one undo step
//   mouse    real presses where the ring and the green places are: they do the step
//   look     the hand as the user sees it, with pictures of every step
//   fortuan_native_lessons_test --out DIR [--only look]      (exit 0 = every check passed)
//   --engine (FN_ENGINE builds): "Do it for me" on every step in real time, with the levels 421Thalamus measures
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <set>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/ui/widgets.h"
#include "files/files.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "lessons/guide.h"
#include "lessons/lessons.h"
#include "lessons/runner.h"
#include "mixer/mixer.h"
#include "pianoroll/piano_roll.h"
#include "pf421.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  void saveFileDialog(const std::string& suggested, std::function<void(std::string)> done) override { done(dir + "/" + fs::path(suggested).filename().string()); }
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

std::unique_ptr<song::Song> songOf(const std::string& j) {
  fm::Value v;
  std::string err;
  fm::json::read(j, v, err, fm::pf::fileJson());
  auto s = std::make_unique<song::Song>();
  s->openValue(v, "Lesson test");
  return s;
}
std::unique_ptr<song::Song> lessonSong() {
  std::string notes;
  for (int b = 0; b < 4; ++b) notes += std::string(notes.empty() ? "" : ",") + "{\"p\":33,\"s\":" + std::to_string(b) + ",\"l\":0.5,\"v\":1}";
  const std::string j = R"({"bpm":128,"tracks":[
    {"id":"tk","name":"Kick","kind":"inst","vol":0.8,"inst":{"preset":"drums","cutoff":8000,"d":0.3},"fx":[],
     "clips":[{"id":"ck","name":"Kick","start":0,"len":4,"notes":[{"p":36,"s":0,"l":0.25,"v":1},{"p":36,"s":1,"l":0.25,"v":1}]}]},
    {"id":"tb","name":"Bass","kind":"inst","vol":0.8,"inst":{"preset":"bass","cutoff":800,"d":0.4},"fx":[],
     "clips":[{"id":"cb","name":"Bass","start":0,"len":4,"notes":[)" + notes + R"(]}]}],
    "sections":[{"name":"Intro","start":0,"len":16},{"name":"Build","start":16,"len":16},{"name":"Drop","start":32,"len":32}]})";
  return songOf(j);
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "lessons-out", only, tut, theme;
  int W = 1440, H = 900;
  bool real = false;
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--out" && i + 1 < argc) out = argv[++i];
    else if (std::string(argv[i]) == "--only" && i + 1 < argc) only = std::string(",") + argv[++i] + ",";
    else if (std::string(argv[i]) == "--theme" && i + 1 < argc) theme = argv[++i];
    else if (std::string(argv[i]) == "--size" && i + 2 < argc) { W = std::atoi(argv[++i]); H = std::atoi(argv[++i]); }
    else if (std::string(argv[i]) == "--tut" && i + 1 < argc) tut = std::string(",") + argv[++i] + ",";  // mouse and look: only these
    else if (std::string(argv[i]) == "--engine") real = true;
  }
  auto part = [&](const std::string& n) { return only.empty() || only.find("," + n + ",") != std::string::npos; };
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();
  const auto t0 = std::chrono::steady_clock::now();

#ifdef FN_ENGINE
  if (real) song::useThalamus(argv[0]);
#else
  real = false;
#endif
  TestHost host;
  host.dir = out + "/state";
  auto app = std::make_unique<AppCore>(host, 0, false);
  if (!theme.empty()) app->frame().prefs.set("look.theme", frame::Json(theme));
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  auto frame = [&](double dt = 1 / 60.0) {
    now += dt;
    if (real) std::this_thread::sleep_until(t0 + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(now)));
    if (auto* a = app->arrangement()) a->engine().poll();  // as the window does when the engine answers (engineReady)
    if (!app->needsFrame(now)) return;
    app->draw(surf->getCanvas(), W, H, 1, now);
    app->frameDone({2.0, -1, dt * 1000});
  };
  auto settle = [&](double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
  auto shot = [&](const std::string& name) {
    app->draw(surf->getCanvas(), W, H, 1, now, true);
    SkPixmap pm;
    if (!surf->peekPixels(&pm)) return;
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  };
  auto press = [&](SkPoint p, int clicks = 1, int button = 0, unsigned mods = 0) {
    app->pointer({PointerEvent::Move, p.x(), p.y()});
    for (int k = 1; k <= clicks; ++k) {
      PointerEvent e{PointerEvent::Down, p.x(), p.y()};
      e.button = button;
      e.clicks = k;
      e.mods = mods;
      app->pointer(e);
      frame();
      e.kind = PointerEvent::Up;
      app->pointer(e);
      frame();
    }
  };
  auto drag = [&](SkPoint a, SkPoint by, int button = 0) {
    app->pointer({PointerEvent::Move, a.x(), a.y()});
    PointerEvent e{PointerEvent::Down, a.x(), a.y()};
    e.clicks = 1;
    e.button = button;
    app->pointer(e);
    frame();
    for (int k = 1; k <= 10; ++k) { app->pointer({PointerEvent::Move, a.x() + by.x() * k / 10, a.y() + by.y() * k / 10}); frame(); }
    e.kind = PointerEvent::Up;
    e.x = a.x() + by.x();
    e.y = a.y() + by.y();
    app->pointer(e);
    frame();
  };
  auto type = [&](const std::string& t) { for (char c : t) { TextEvent e; e.utf8 = std::string(1, c); app->text(e); } };
  std::function<ui::View*(ui::View*, const std::string&)> find = [&](ui::View* v, const std::string& n) -> ui::View* {
    if (!v || v->hidden()) return nullptr;
    if (v->describe() == n && !v->asLabel()) return v;
    for (auto& k : v->children()) if (ui::View* g = find(k.get(), n)) return g;
    return nullptr;
  };
  auto layer = [&](const char* id) -> ui::View* { for (ui::View* l : app->ui().layers()) if (l->winId == id) return l; return nullptr; };
  auto centre = [](const SkRect& r) { return SkPoint{r.centerX(), r.centerY()}; };
  auto button = [&](const std::string& n) { ui::View* v = find(layer("tutorial"), n); if (!v) return false; press(centre(v->winRect())); settle(.1); return true; };
  // what the master would show: every heard track, 3 dB hot
  auto hear = [&] {
    ui::ArrangeScreen* A = app->arrangement();
    double sum = 0;
    bool solo = false;
    for (auto& T : A->song()->tracks) solo = solo || T.solo;
    for (auto& T : A->song()->tracks) if (!T.mute && (!solo || T.solo) && !T.clips.empty()) sum += T.vol;
    if (!real && A->playing()) lessons::notePeak(20 * std::log10(std::max(1e-5, sum * 1.4)));
  };
  auto text = [&] { return fm::json::toText(app->arrangement()->song()->store().root()); };
  auto clean = [&](std::unique_ptr<song::Song> s) {  // the next song, with nothing left open or on from the one before
    ui::ArrangeScreen* A = app->arrangement();
    lessons::end();
    if (app->fileServices().recording()) app->fileServices().toggleRecord();
    A->stop();
    A->pianoRoll()->close();
    if (!A->mixer()->hidden()) A->toggleMixer();
    A->setAutoRec(ui::ArrangeScreen::AutoRec::Off);
    app->frame().prefs.set("midi.countIn", frame::Json(false));
    app->frame().prefs.set("export.stems", frame::Json(false));
    app->frame().prefs.set("export.preset", frame::Json("custom"));
    if (app->noSong()) app->frame().cmds.run("project.new");
    A->openSong(std::move(s));
    app->showArrangement(true);
    settle(.3);
  };
  lessons::Runner* R = lessons::runner();

  // "Show me" then "Do it for me" on every step, whatever the song holds: it adds the track, notes, pump or loop a step needs
  const std::string piano = R"({"id":"tp","name":"Grand","kind":"inst","vol":0.8,"inst":{"preset":"pno"},"fx":[],
     "clips":[{"id":"cp","name":"Grand","start":0,"len":16,"notes":[{"p":60,"s":0,"l":1,"v":1}]}]})";
  const std::string vst = R"({"id":"tv","name":"Bass","kind":"inst","vol":1,"inst":{"preset":"pno"},"fx":[],"clips":[]})";
  const std::string audio = R"({"id":"ta","name":"Bass take","kind":"audio","vol":0.5,"fx":[],"clips":[]})";
  const std::string muted = R"({"id":"tk","name":"Kick","kind":"inst","vol":0.1,"mute":true,"inst":{"preset":"kick"},"fx":[],"clips":[]})";
  const std::string acid = R"({"id":"tb","name":"Bass","kind":"inst","vol":0.9,"inst":{"preset":"acid"},"fx":[{"id":"f1","type":"side","on":false,"p":{"depth":10,"shape":90,"sync":"1/8"}}],
     "clips":[{"id":"cb","name":"Bass","start":4,"len":2,"off":0.5,"notes":[{"p":40,"s":1,"l":0.5,"v":1}]}]})";
  struct Case { const char* name; std::string json; };
  const std::vector<Case> cases = {
      {"no tracks", R"({"bpm":120,"tracks":[]})"},
      {"only a piano", R"({"bpm":120,"tracks":[)" + piano + "]}"},
      {"a Bass without Cutoff", R"({"bpm":90,"tracks":[)" + vst + "," + piano + "]}"},
      {"a recorded bass, a muted kick", R"({"bpm":174,"tracks":[)" + audio + "," + muted + "]}"},
      {"a short acid clip, a loop on", R"({"bpm":145,"loop":true,"loopRange":{"a":4,"b":12},"tracks":[)" + muted + "," + acid + "]}"},
      {"the lesson song", ""}};
  auto alone = [&](const Case& k, bool heard) {
    ui::ArrangeScreen* A = app->arrangement();
    for (const auto& les : lessons::all()) {
      clean(k.json.empty() ? lessonSong() : songOf(k.json));
      const std::string who = std::string(k.name) + " · " + les.id;
      if (!lessons::start(les.id)) { check(false, who + " starts"); continue; }
      settle(0.1);
      for (int i = 0; i < (int)les.steps.size(); ++i) {
        const std::string what = who + " step " + std::to_string(i + 1) + " (" + les.steps[i].check + ")";
        if (lessons::stepIndex() != i) { check(false, what + " is reached"); break; }
        auto steps = [&] { return A->song()->history().undoSteps().size(); };
        const bool was = lessons::stepOk();
        const lessons::Work* w = lessons::workOf(les.steps[i].check);
        if (!was && !heard) {
          const size_t n0 = steps();
          const bool shown = lessons::showMe();
          const size_t n1 = steps();
          const std::string s1 = text();
          settle(.35);
          if (!shown || lessons::stepOk() || n1 > n0 + 1) check(false, what + " is shown and put back" + (shown ? "" : ": not shown") + (lessons::stepOk() ? ": still done" : "") + (n1 > n0 + 1 ? ": " + std::to_string(n1 - n0) + " undo steps" : ""));
          if (s1 != text()) check(false, what + ": Show me leaves the song alone afterwards");
        }
        const size_t before = steps();
        const bool did = was || lessons::doIt();
        const std::string told = lessons::liveLine();
        for (double t = 0; t < (heard ? 25 : 14) && !lessons::stepOk(); t += 1 / 60.0) { frame(); hear(); }
        if (heard) settle(.3);
        const bool on = lessons::stepOk();
        if (heard && !on && did && les.steps[i].check == std::string("rv.take") && !app->fileServices().recording()) std::printf("     %s: this computer has no input to record\n", what.c_str());
        else check(did && on, what + (was ? " was done already" : " shown, then done for you") + (on ? "" : ": " + lessons::liveLine() + " | " + told));
        const size_t after = steps();
        if (after > before + (w && w->points ? 2 : 1)) check(false, what + " is one undo step (" + std::to_string(after - before) + ")");
        lessons::next();
        settle(.05);
      }
      check(lessons::atEnd(), who + " comes to its end");
      const size_t more = R->added().size();
      if (more) { lessons::keep(false); settle(.1); check(R->added().empty(), who + ": the " + std::to_string(more) + " added are taken away"); }
      lessons::end();
      settle(.05);
    }
  };

  if (real) {
    lessons::quick = true;
    settle(0.2);
    clean(lessonSong());
    settle(2);  // 421Thalamus starts
    alone(cases[0], true);
    alone(cases[1], true);
    std::printf("%d checks, %d failed\n", gChecks, gFails);
    return gFails ? 1 : 0;
  }
  auto& C = app->frame().cmds;
  settle(.2);
  ui::ArrangeScreen* A = app->arrangement();

  if (part("words")) {
    std::set<std::string> ids, checks;
    for (auto& l : lessons::all()) {
      bool ok = ids.insert(l.id).second && C.find(l.id) && std::string(l.title).size() <= 40 && l.minutes > 0;
      for (auto& st : l.steps) {
        const lessons::Work* w = lessons::workOf(st.check);
        ok = ok && w && w->place && std::string(st.title).size() <= 44 && std::string(st.body).size() <= 92;
        if (!(w && w->place) || std::string(st.body).size() > 92 || std::string(st.title).size() > 44) std::printf("     %s: %zu %zu\n", st.check, std::string(st.title).size(), std::string(st.body).size());
      }
      check(ok, std::string(l.title) + ": its own id, short words, a place for every step");
    }
    check(lessons::all().size() == 14 && lessons::ordered().size() == 14, "fourteen tutorials, each under a goal");
    clean(lessonSong());
    // ---- the ? menu
    press(centre(A->helpButton()->winRect()));
    settle(.4);
    ui::View* m = layer("help.menu");
    check(m && find(m, "Point at things") && find(m, "Tutorials") && find(m, "Keys") && find(m, "What is new"), "the ? button opens its menu: search, two ways, Keys, What is new");
    shot("menu");
    type("reverb");
    settle(.3);
    shot("menu-search");
    check(m && find(m, "Effects: delay, reverb, EQ") && !find(m, "Point at things"), "typing finds a tutorial by its name");
    app->key({true, false, Key::Enter});
    settle(.3);
    check(!layer("help.menu") && lessons::current() == "lm.effects", "Enter starts the first one found");
    lessons::end();
    press(centre(A->helpButton()->winRect()));
    settle(.3);
    app->key({true, false, Key::Escape});
    settle(.2);
    check(!layer("help.menu"), "Escape closes the menu");
    press(centre(A->helpButton()->winRect()));
    settle(.3);
    if (ui::View* v = find(layer("help.menu"), "Tutorials")) press(centre(v->winRect()));
    settle(.4);
    ui::View* L = layer("help.lessons");
    check(L && find(L, "Your first beat") && find(L, "Mixing a drop"), "Tutorials opens the list");
    shot("list");
    if (ui::View* v = find(L, "Your first beat")) press(centre(v->winRect()));
    settle(.3);
    check(lessons::current() == "lm.firstBeat" && !layer("help.lessons"), "a click starts one");
    lessons::end();
    // ---- pointing: the app works, a card at the pointer
    press(centre(A->helpButton()->winRect()));
    settle(.3);
    if (ui::View* v = find(layer("help.menu"), "Point at things")) press(centre(v->winRect()));
    settle(.3);
    check(A->tutorial() != nullptr, "Point at things is on");
    const SkPoint tp = centre(A->findControl("transport.tempo")->view->winRect());
    app->pointer({PointerEvent::Move, tp.x(), tp.y()});
    settle(.3);
    shot("point-tempo");
    const bool loop0 = A->song()->loopOn;
    press(centre(A->findControl("transport.loop")->view->winRect()));
    settle(.3);
    shot("point-loop");
    check(A->song()->loopOn != loop0 && A->tutorial(), "the app works while pointing: a click on Loop changes it");
    const SkRect mu = A->headers()->buttonRect(0, 0), hw = A->headers()->winRect();
    app->pointer({PointerEvent::Move, hw.left() + mu.centerX(), hw.top() + mu.centerY()});
    settle(.3);
    check(find(A->tutorial(), "Mute"), "the card says Mute on a track's button");
    shot("point-mute");
    app->key({true, false, Key::Escape});
    settle(.2);
    check(!A->tutorial(), "Escape ends it");
  }

  if (part("course")) {
    lessons::quick = true;
    clean(lessonSong());
    song::Song* S = A->song();
    auto doStep = [&](const std::string& what, std::function<void()> byHand = nullptr) {
      const int i = lessons::stepIndex();
      if (byHand) byHand(); else lessons::doIt();
      settle(0.25);
      check(lessons::stepOk() && lessons::stepIndex() == i, lessons::current() + " step " + std::to_string(i + 1) + ": " + what + " (" + lessons::liveLine() + ")");
      if (i + 1 == (int)lessons::find(lessons::current())->steps.size()) check(button("Finish") && lessons::atEnd(), "Finish ends it");
      else check(button("Next") && lessons::stepIndex() == i + 1, "it waits, and Next goes on");
    };
    // ---- a rolling bass
    check(lessons::start("lm.rollingBass"), "A rolling bass starts");
    settle(0.3);
    check(!lessons::stepOk() && lessons::liveLine().find("128") != std::string::npos, "tempo step waits (" + lessons::liveLine() + ")");
    doStep("tempo set to 145 for you");
    check(std::fabs(S->bpm - 145) < 1e-6, "the song plays at 145 bpm");
    doStep("Play");
    check(A->playing(), "the transport plays");
    doStep("the three 16ths after each kick");
    {
      int off = 0, on = 0;
      for (auto& n : S->clipNotes("cb")) { const double x = n.s * 4; const long k = std::lround(x); if (std::fabs(x - k) < .12) (k % 4 ? off : on)++; }
      check(off == 12 && on == 0, "the Bass clip rolls: 12 offbeat 16ths, none on the kick (" + std::to_string(off) + "/" + std::to_string(on) + ")");
    }
    doStep("Decay under a 16th");
    doStep("Cutoff moved by hand", [&] {
      S->editTrack(1, "Cutoff", [](fm::Value& t) { t = fm::objWith(t, fm::key("inst"), fm::objWith(t.get("inst"), fm::key("cutoff"), fm::Value::num(1800))); return true; });
      A->edited(true);
    });
    check(lessons::progress("lm.rollingBass") == 5, "it is saved as done");
    check(!find(layer("tutorial"), "Keep"), "nothing was added: no question");
    check(button("Next: Sidechain kick and bass") && lessons::current() == "lm.sidechain", "the end offers the next one");
    // ---- sidechain
    settle(0.3);
    check(lessons::stepIndex() == 0 && lessons::stepOk(), "Press Play is already done (it plays)");
    button("Next");
    check(lessons::stepIndex() == 1, "Next goes on");
    doStep("a Sidechain device on the Bass");
    check(!S->tracks[1].fx.empty() && S->tracks[1].fx.back().type == "side", "the Bass has a Sidechain device");
    doStep("Depth 70 %");
    doStep("release near a 16th");
    auto flip = [&] { S->setFxOn(1, (int)S->tracks[1].fx.size() - 1, !S->tracks[1].fx.back().on); A->edited(true); settle(0.2); lessons::tick(); };
    doStep("pump off and on again", [&] { flip(); flip(); });
    // ---- filter build
    A->stop();
    settle(0.2);
    lessons::start("lm.filterBuild");
    settle(0.2);
    doStep("loop the Build");
    check(S->loopOn && S->loopA == 16 && S->loopB == 32, "the loop is the Build (bar 5 to 8)");
    doStep("Cutoff under 200 Hz");
    doStep("automation write on");
    doStep("Play");
    doStep("sweep written across the Build", [&] {
      std::vector<song::Pt> pts;
      for (int q = 0; q <= 4; ++q) { song::Pt p; p.b = 16 + q * 4; p.v = 0.1 + q * 0.2; pts.push_back(p); }
      S->setPoints(1, "p:t:tb:cutoff", "", pts, false);
      A->autoChanged();
    });
    doStep("write off, the line plays");
    // ---- mixing a drop
    lessons::start("lm.mixDrop");
    settle(0.2);
    doStep("loop the Drop and play");
    check(S->loopA == 32 && A->playing(), "the Drop loops and plays");
    doStep("solo the kick");
    check(S->tracks[0].solo && !S->tracks[1].solo, "only the kick is soloed");
    doStep("kick peak near -6 dBFS", [&] { for (int k = 0; k < 5; ++k) { lessons::notePeak(-6.2); settle(.3); } });
    doStep("unsolo");
    settle(3.2);  // the peak readings of the soloed kick age out
    doStep("bass 2 dB under the kick, master under -1", [&] {
      S->setTrackNum(1, "vol", 0.5);
      A->edited(false);
      for (int k = 0; k < 5; ++k) lessons::notePeak(-3);
    });
    doStep("the pump is on with Depth over 30 %");
    check(lessons::doneCount() == 4, "all four done (" + std::to_string(lessons::doneCount()) + ")");
    check(app->frame().prefs.text("lessons.progress").find("\"lm.mixDrop\":\"done\"") != std::string::npos, "progress is in the settings (lessons.progress)");
    // ---- the list of steps, Skip, the X
    lessons::start("lm.rollingBass");
    settle(0.2);
    if (ui::View* v = find(layer("tutorial"), "Make each note shorter than a 16th")) press(centre(v->winRect()));
    settle(.2);
    check(lessons::stepIndex() == 3, "a click on a step in the list goes there");
    lessons::back();
    check(lessons::stepIndex() == 2, "Back goes one step back");
    settle(.2);
    button("Close tutorial");
    settle(0.2);
    check(!lessons::running() && app->ui().topLayer() == nullptr, "X closes the box" + std::string(lessons::running() ? " (it runs)" : app->ui().topLayer() ? " (" + app->ui().topLayer()->describe() + ")" : ""));
    // ---- added tracks: the question at the end, also after the X
    clean(songOf(cases[0].json));
    lessons::start("lm.firstBeat");
    settle(.2);
    lessons::doIt();
    settle(.2);
    check(A->song()->tracks.size() == 1, "a drum track is added");
    button("Close tutorial");
    check(lessons::atEnd() && find(layer("tutorial"), "Keep") && find(layer("tutorial"), "Take away"), "it asks what to do with the added track");
    settle(.2);
    shot("end-ask");
    button("Take away");
    check(A->song()->tracks.empty(), "Take away removes it");
    A->undo();
    check(A->song()->tracks.size() == 1, "undo brings it back");
    lessons::end();
    // ---- a clip drawn by hand during the step counts, and a pump left off by a closed tutorial comes back on
    clean(songOf(R"({"bpm":145,"tracks":[{"id":"tb","name":"Bass","kind":"inst","vol":0.8,"inst":{"preset":"bass"},"fx":[],"clips":[]}]})"));
    lessons::start("lm.rollingBass", 2);
    settle(0.3);
    const std::string id = A->song()->addMidiClip(0, 0, 4);
    std::vector<song::Song::ENote> ns;
    for (int q = 0; q < 16; ++q) if (q % 4) { song::Song::ENote n; n.p = 33; n.s = q * .25; n.l = .2; n.v = 1; ns.push_back(n); }
    A->song()->setClipNotes(id, ns, false);
    A->edited(true);
    settle(0.3);
    check(lessons::stepOk(), "a Bass clip drawn by hand during the step is seen (" + lessons::liveLine() + ")");
    lessons::end();
    lessons::start("lm.sidechain", 4);
    settle(0.2);
    lessons::doIt();
    settle(0.3);
    check(!A->song()->tracks[0].fx.empty() && !A->song()->tracks[0].fx.back().on, "Compare: the pump goes off first");
    lessons::end();
    settle(0.1);
    check(A->song()->tracks[0].fx.back().on, "closing the tutorial leaves the pump on");
    A->stop();
    lessons::quick = false;
  }

  for (size_t k = 0; k < cases.size(); ++k)
    if (part("alone" + std::to_string(k))) { lessons::quick = true; alone(cases[k], false); lessons::quick = false; }

  auto mine = [&](const lessons::LessonDef& l) { return tut.empty() || tut.find("," + std::string(l.id).substr(3) + ",") != std::string::npos; };
  // what the marks promise: a press there does it. In the lesson song, in an empty one and in one with only a piano
  for (const auto& [name, at] : {std::pair<const char*, int>{"mouse", 5}, {"mouseEmpty", 0}, {"mousePiano", 1}}) {
    if (!part(name)) continue;
    auto fresh = [&, at = at] { return cases[(size_t)at].json.empty() ? lessonSong() : songOf(cases[(size_t)at].json); };
    clean(fresh());
    for (const auto& les : lessons::all()) {
      if (!mine(les)) continue;
      clean(fresh());
      lessons::start(les.id);
      for (int i = 0; i < (int)les.steps.size(); ++i) {
        settle(.5);
        const std::string what = std::string(name) + " " + les.id + " step " + std::to_string(i + 1) + " (" + les.steps[i].check + ")";
        lessons::Place p;
        std::string way;
        for (int hop = 0; hop < 12 && !lessons::stepOk(); ++hop) {
          p = R->place();
          if (p.act == lessons::Place::Keys) {
            for (auto& id : p.keys) {
              way += " " + id;
              if (id == "edit.delete") app->key({true, false, Key::Delete}); else app->frame().cmds.run(id);
              settle(.2);
            }
            settle(.3);
            continue;
          }
          if (p.r.isEmpty()) { way += " no place"; break; }
          const SkPoint at = p.hold.x() >= 0 ? p.hold : p.act != lessons::Place::Drag ? SkPoint{p.r.left() + std::min(p.r.width() / 2, 60.f), p.r.centerY()} : centre(p.r);
          way += p.first.empty() ? (p.act == lessons::Place::Draw ? " draw" : p.act == lessons::Place::Drag ? " drag" : p.act == lessons::Place::Twice ? " twice" : p.act == lessons::Place::Right ? " right" : p.act == lessons::Place::Sweep ? " sweep" : !p.type.empty() ? " type" : " click") : " (" + p.first + ")";
          if (p.act == lessons::Place::Draw) for (auto& g : p.ghost) press({g.left() + std::min(3.f, g.width() / 2), g.centerY()}, p.way.empty() ? 2 : 1);
          else if (p.act == lessons::Place::Drag) drag(p.hold.x() < 0 && std::fabs(p.by.x()) > 1 ? SkPoint{at.x() - p.by.x() / 2, at.y()} : at, p.by);
          else if (p.act == lessons::Place::Sweep) drag({p.r.left() + 4, p.r.top() + 6}, {p.r.width() - 8, p.r.height() - 12}, 1);
          else if (p.way == "Shift-click") for (size_t k = 0; k < p.ghost.size(); ++k) press(centre(p.ghost[k]), 1, 0, k ? kShift : 0);
          else press(at, p.act == lessons::Place::Twice ? 2 : 1, p.act == lessons::Place::Right ? 1 : 0);
          if (!p.type.empty()) {
            type(p.type);
            settle(.3);
            app->key({true, false, Key::Enter});
          }
          settle(p.act == lessons::Place::Drag ? 1.5 : .4);
          for (int k = 0; k < 200 && app->fileServices().exporter() && app->fileServices().exporter()->busy(); ++k) { std::this_thread::sleep_for(std::chrono::milliseconds(10)); settle(.05); }
          hear();
          settle(.3);
        }
        if (app->ui().dialogOpen() && lessons::stepOk()) { bool asks = false; for (ui::View* l : app->ui().layers()) asks = asks || (l->winId != "tutorial" && lessons::findView(l, [](ui::View* v) { return v->describe() == "OK"; })); if (asks) { app->key({true, false, Key::Enter}); settle(.3); } }
        if (!lessons::stepOk()) shot("mouse-" + std::string(les.id).substr(3) + "-" + std::to_string(i + 1));
        // a song that has nothing for this step says so, and what adds it
        const bool says = lessons::liveLine().find("Do it for me adds") != std::string::npos && std::string(name) != "mouse";
        check(lessons::stepOk() || says, what + " by hand:" + way + " | " + lessons::liveLine());
        while (A->window()->menuOpen(nullptr) || (app->ui().topLayer() && app->ui().topLayer()->winId != "tutorial" && !app->ui().dialogOpen())) app->ui().closeLayer(app->ui().topLayer());
        if (!lessons::stepOk()) { lessons::quick = true; lessons::doIt(); for (double t = 0; t < 14 && !lessons::stepOk(); t += 1 / 60.0) { frame(); hear(); } lessons::quick = false; }
        lessons::next();
      }
      lessons::end();
      settle(.1);
    }
  }

  if (part("look")) {
    for (const auto& les : lessons::all()) {
      if (!mine(les)) continue;
      clean(lessonSong());
      lessons::start(les.id);
      for (int i = 0; i < (int)les.steps.size(); ++i) {
        const std::string n = std::string(les.id).substr(3) + "-" + std::to_string(i + 1), what = std::string(les.id) + " step " + std::to_string(i + 1);
        settle(.5);
        lessons::Guide* g = R->guide;
        const SkRect b = g->boxRect();
        SkRect m = g->marks().r;
        for (auto& q : g->marks().ghost) m.join(q);
        check(!g->marks().r.isEmpty() || lessons::stepOk() || (g->marks().act == lessons::Place::Keys && !app->frame().cmds.keyText(g->marks().keys[0]).empty()), what + ": the thing it is about is marked");
        check(SkRect::MakeWH(W, H).contains(b) && (g->side() == 0 || !b.intersects(m)), what + ": the box is on the screen and does not cover it");
        shot(n);
        if (!lessons::stepOk()) {
          const size_t n0 = A->song()->history().undoSteps().size();
          check(button("Show me") && lessons::handBusy(), what + ": the hand shows it");
          bool pic = false;
          double t = 0;
          for (; t < 20 && lessons::handBusy(); t += 1 / 60.0) { frame(); hear(); if (!pic && R->hand.ph == lessons::Runner::Hand::Act && now - R->hand.t0 > .5 * R->hand.secs) { shot(n + "-hand"); pic = true; } }
          settle(.3);
          check(!lessons::handBusy() && !lessons::stepOk() && R->turn && A->song()->history().undoSteps().size() <= n0 + 1, what + ": shown in " + std::to_string((int)(t * 10) / 10.0).substr(0, 4) + " s and put back (" + lessons::liveLine() + ")");
          button("Do it for me");
          for (t = 0; t < 20 && !lessons::stepOk(); t += 1 / 60.0) { frame(); hear(); }
          settle(.4);
          check(lessons::stepOk(), what + ": done by the hand (" + lessons::liveLine() + ")");
          shot(n + "-ok");
        }
        lessons::next();
      }
      settle(.3);
      shot(std::string(les.id).substr(3) + "-end");
      lessons::end();
      settle(.1);
    }
  }

  const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  std::printf("%d checks, %d failed, %.1f s\n", gChecks, gFails, secs);
  return gFails ? 1 : 0;
}
