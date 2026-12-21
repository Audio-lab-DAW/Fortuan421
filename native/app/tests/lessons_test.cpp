// Fortuan Native (task NGP4): Lessons. Runs all four lessons on a small song (Kick, Bass, Build and Drop sections):
// each step is first not done, then done by "Do it for me" (or by hand where the lesson wants a hand), and the runner
// moves on by itself; progress is kept in the settings.
//   fortuan_native_lessons_test --out DIR      (exit 0 = every check passed)
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "lessons/lessons.h"
#include "pf421.h"
#include "platform/fontmgr.h"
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
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

std::unique_ptr<song::Song> lessonSong() {
  std::string notes;
  for (int b = 0; b < 4; ++b) notes += std::string(notes.empty() ? "" : ",") + "{\"p\":33,\"s\":" + std::to_string(b) + ",\"l\":0.5,\"v\":1}";
  const std::string j = R"({"bpm":128,"tracks":[
    {"id":"tk","name":"Kick","kind":"inst","vol":0.8,"inst":{"preset":"drums","cutoff":8000,"d":0.3},"fx":[],
     "clips":[{"id":"ck","name":"Kick","start":0,"len":4,"notes":[{"p":36,"s":0,"l":0.25,"v":1},{"p":36,"s":1,"l":0.25,"v":1}]}]},
    {"id":"tb","name":"Bass","kind":"inst","vol":0.8,"inst":{"preset":"bass","cutoff":800,"d":0.4},"fx":[],
     "clips":[{"id":"cb","name":"Bass","start":0,"len":4,"notes":[)" + notes + R"(]}]}],
    "sections":[{"name":"Intro","start":0,"len":16},{"name":"Build","start":16,"len":16},{"name":"Drop","start":32,"len":32}]})";
  fm::Value v;
  std::string err;
  fm::json::read(j, v, err, fm::pf::fileJson());
  auto s = std::make_unique<song::Song>();
  s->openValue(v, "Lesson test");
  return s;
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "lessons-out";
  for (int i = 1; i < argc; ++i) if (std::string(argv[i]) == "--out" && i + 1 < argc) out = argv[++i];
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();
  const auto t0 = std::chrono::steady_clock::now();

  TestHost host;
  host.dir = out + "/state";
  const int W = 1280, H = 800;
  auto app = std::make_unique<AppCore>(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  auto frame = [&](double dt = 1 / 60.0) {
    now += dt;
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
  auto& R = app->frame().cmds;

  check(R.find("help.lessons") && R.find("lm.rollingBass") && R.find("lm.sidechain") && R.find("lm.filterBuild") && R.find("lm.mixDrop"),
        "help.lessons and the four lm.* commands are registered");
  check(!lessons::start("lm.rollingBass"), "no song: a lesson does not start");
  settle(0.2);
  ui::ArrangeScreen* A = app->arrangement();
  A->openSong(lessonSong());
  app->showArrangement(true);
  settle(0.4);
  song::Song* S = A->song();
  if (!S) return 1;

  R.run("help.lessons");
  settle(0.3);
  shot("lessons-list");
  check(app->ui().topLayer() != nullptr, "the Lessons list opens");
  app->ui().closeLayersAbove(nullptr);
  settle(0.1);

  // run one step: not done at first (unless already), then Do it for me, then the runner moves on by itself
  auto doStep = [&](const std::string& what, std::function<void()> byHand = nullptr) {
    const std::string les = lessons::current();
    const int i = lessons::stepIndex();
    if (byHand) byHand(); else lessons::doIt();
    settle(0.2);
    lessons::tick();
    const bool ok = lessons::stepOk() || lessons::current() != les || lessons::stepIndex() != i;
    check(ok, les + " step " + std::to_string(i + 1) + ": " + what + " (" + lessons::liveLine() + ")");
    settle(1.6);  // 1.3 s after the check passes the card goes on
  };

  // ---- a rolling bass
  check(lessons::start("lm.rollingBass"), "Lesson: A rolling bass starts");
  settle(0.3);
  shot("lesson-card");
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
  check(!lessons::running() && lessons::progress("lm.rollingBass") == 5, "the lesson ends done and is saved as done");

  // ---- sidechain
  check(lessons::start("lm.sidechain"), "Lesson: Sidechain kick and bass starts");
  settle(0.3);
  check(lessons::stepIndex() == 0 && lessons::stepOk(), "Press Play is already done (it plays)");
  settle(1.6);
  check(lessons::stepIndex() == 1, "the card went on by itself");
  doStep("a Sidechain device on the Bass");
  check(!S->tracks[1].fx.empty() && S->tracks[1].fx.back().type == "side", "the Bass has a Sidechain device");
  doStep("Depth 70 %");
  doStep("release near a 16th");
  auto flip = [&] { S->setFxOn(1, (int)S->tracks[1].fx.size() - 1, !S->tracks[1].fx.back().on); A->edited(true); settle(0.2); lessons::tick(); };
  doStep("pump off and on again", [&] { flip(); flip(); });
  check(lessons::progress("lm.sidechain") == 5, "Sidechain lesson saved as done");

  // ---- filter build
  A->stop();
  settle(0.2);
  check(lessons::start("lm.filterBuild"), "Lesson: A build with a filter sweep starts");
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
  check(lessons::progress("lm.filterBuild") == 6, "Filter build lesson saved as done");

  // ---- mixing a drop
  check(lessons::start("lm.mixDrop"), "Lesson: Mixing a drop starts");
  settle(0.2);
  doStep("loop the Drop and play");
  check(S->loopA == 32 && A->playing(), "the Drop loops and plays");
  doStep("solo the kick");
  check(S->tracks[0].solo && !S->tracks[1].solo, "only the kick is soloed");
  doStep("kick peak near -6 dBFS", [&] { for (int k = 0; k < 5; ++k) lessons::notePeak(-6.2); });
  doStep("unsolo");
  settle(3.2);  // the peak readings of the soloed kick age out
  doStep("bass 2 dB under the kick, master under -1", [&] {
    S->setTrackNum(1, "vol", 0.5);
    A->edited(false);
    for (int k = 0; k < 5; ++k) lessons::notePeak(-3);
  });
  doStep("the pump is on with Depth over 30 %");
  check(lessons::progress("lm.mixDrop") == 6 && lessons::doneCount() == 4, "all four lessons done (" + std::to_string(lessons::doneCount()) + ")");

  // progress survives: the settings hold it
  check(app->frame().prefs.text("lessons.progress").find("\"lm.mixDrop\":\"done\"") != std::string::npos, "progress is in the settings (lessons.progress)");
  // Close and Back
  lessons::start("lm.rollingBass", 2);
  settle(0.2);
  lessons::back();
  check(lessons::stepIndex() == 1, "Back goes one step back");
  lessons::end();
  settle(0.2);
  check(!lessons::running() && app->ui().topLayer() == nullptr, "Close removes the card");

  const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  std::printf("%d checks, %d failed, %.1f s\n", gChecks, gFails, secs);
  return gFails ? 1 : 0;
}
