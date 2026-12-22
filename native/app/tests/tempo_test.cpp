// Fortuan Native (task RST-A): tempo changes, time signatures, the skipped part and the clock's formats.
//   fortuan_native_tempo_test --out DIR [--song FILE]      (exit 0 = every check passed)
// With the engine linked (FN_ENGINE) it also renders and plays two clicks across a tempo change in 421Thalamus.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "arrange/frame_bars.h"
#include "arrange/tempo_row.h"
#include "cmds/more_commands.h"
#include "core/app_core.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
bool about(double a, double b, double e = 1e-6) { return std::fabs(a - b) <= e; }
std::string n2(double v) { char t[32]; std::snprintf(t, sizeof t, "%.3f", v); return t; }
struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void saveFileDialog(const std::string&, std::function<void(std::string)> done) override { done({}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
song::TempoPt pt(double b, double bpm, bool ramp = false) { song::TempoPt p; p.b = b; p.bpm = bpm; p.ramp = ramp; return p; }
song::SigPt sg(double b, int n, int d) { song::SigPt g; g.b = b; g.n = n; g.d = d; return g; }

void maps() {
  song::TempoMap m;
  m.set(120, false, {pt(8, 60), pt(4, 240)});
  check(about(m.secOf(4), 2) && about(m.secOf(8), 3) && about(m.secOf(10), 5), "jumps: 4 beats at 120, 4 at 240, then 60");
  check(about(m.line(8), 6) && about(m.unline(6), 8), "beat 8 is beat 6 on the engine's line, and back");
  song::TempoMap r;
  r.set(120, true, {pt(8, 240)});
  bool back = true;
  for (double b = -2; b < 20; b += 0.37) back = back && about(r.beatOf(r.secOf(b)), b, 1e-7);
  double sum = 0;  // the glide's seconds, added up in small steps
  for (int i = 0; i < 80000; ++i) sum += 8.0 / 80000 * 60 / (120 + 120 * (i + 0.5) / 80000);
  check(back && about(r.secOf(8), sum, 1e-6) && about(r.bpmAt(4), 180), "a glide: seconds and beats go both ways");

  song::SigMap g;
  g.set(4, 4, {sg(8, 7, 8), sg(15, 3, 4)});
  check(g.list.size() == 3 && about(g.list[2].b, 15) && g.list[2].bar == 4, "7/8 from bar 3, 3/4 from bar 5");
  const auto p = g.pos(12);
  check(p.bar == 3 && about(p.start, 11.5) && about(p.in, 0.5), "beat 12 is in bar 4, which starts at 11.5");
  check(about(g.barStart(5), 18) && about(g.nearestBar(11), 11.5), "bar starts and the nearest bar line");
  check(about(cmds::clickLine(4, 1).find("0:2,1:1,2:1,3:1") != std::string::npos, 1), "4/4 clicks as before");
  song::SigMap s78;
  s78.set(7, 8, {});
  const std::string cl = cmds::clickLine(4, 1, nullptr, &s78);
  check(cl.find("0.000000:2,0.500000:1,1.000000:1,1.500000:1,2.000000:1,2.500000:1,3.000000:1,3.500000:2") != std::string::npos, "7/8 clicks every eighth, the accent every 3.5 beats");

  const std::string sc = song::lineScene("{\"bpm\":120,\"nodes\":[{\"id\":\"a\",\"clips\":[{\"s\":4,\"l\":8,\"off\":2,\"notes\":[{\"p\":60,\"s\":2,\"l\":4},{\"p\":62,\"s\":1,\"l\":1},{\"p\":64,\"s\":6,\"l\":1}]}],"
                                        "\"aclips\":[{\"at\":4,\"dur\":4}]}]}", m);
  // line: w(4)=4, w(8)=6, w(12)=14; dur 4 s at 120 = 8 beats: 4..12 = 1 s + 4 s
  check(sc.find("\"tmap\":[[0,0,120]") != std::string::npos && sc.find("\"dur\":5") != std::string::npos, "the scene carries the tempo map, audio lengths are its seconds");
  check(sc.find("62") == std::string::npos && sc.find("{\"p\":64,\"s\":2,\"l\":2}") != std::string::npos, "notes sit on the engine's line, the ones before the clip's start are left out");
  check(song::lineScene("{\"x\":1}", song::TempoMap{}) == "{\"x\":1}", "a song without changes: the scene goes out untouched");
  check(song::unlineTakes("\"takes\":[{\"beat\":6.0,\"frames\":1}]", m).find("\"beat\":8,") != std::string::npos, "a recording's place comes back in song beats");
}

#ifdef FN_WITH_ENGINE
// two clicks at beats 0 and 8; 120 BPM, 240 from beat 4: the second one is heard after 3 seconds
void engine(const std::string& dir) {
  std::string wav = dir + "/click.wav";
  {
    const uint32_t n = 4800, dl = n * 8;
    std::string b = "RIFF";
    auto p32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) b += (char)(v >> (8 * i)); };
    auto p16 = [&](uint16_t v) { b += (char)v; b += (char)(v >> 8); };
    p32(36 + dl); b += "WAVEfmt "; p32(16); p16(3); p16(2); p32(48000); p32(48000 * 8); p16(8); p16(32); b += "data"; p32(dl);
    for (uint32_t i = 0; i < n; ++i) { const float v = i < 200 ? 0.6f : 0.f; b.append((const char*)&v, 4); b.append((const char*)&v, 4); }
    std::ofstream(wav, std::ios::binary) << b;
  }
  std::string f;
  for (char c : wav) { if (c == '\\') f += '\\'; f += c; }
  auto clip = [&](const char* id, int at) { return std::string("{\"id\":\"") + id + "\",\"file\":\"" + f + "\",\"at\":" + std::to_string(at) + ",\"off\":0,\"dur\":0.1,\"gain\":1}"; };
  const std::string scene = "{\"sr\":48000,\"quantum\":128,\"bpm\":120,\"master\":1,\"masterFx\":[],\"nodes\":[{\"id\":\"t1\",\"kind\":\"audio\",\"vol\":1,\"pan\":0,\"fx\":[],\"aclips\":[" +
                            clip("a", 0) + "," + clip("b", 8) + "]}],\"inputs\":{\"@master\":[{\"from\":\"t1\"}]}}";
  song::useThalamus();
  auto e = song::makeEngine();
  auto wait = [&](bool& d, double s) { for (int i = 0; i < s * 50 && !d; ++i) { e->poll(); std::this_thread::sleep_for(std::chrono::milliseconds(20)); } };
  song::TempoMap m;
  m.set(120, false, {pt(4, 240)});
  e->setTempo(m);
  bool done = false, ok = false;
  std::string res;
  e->load(scene, dir, [&](bool o, std::string r) { done = true; ok = o; res = r; });
  wait(done, 30);
  if (done && !ok && res.find("did not open") != std::string::npos) { std::printf("note no sound card here: the engine part needs one\n"); return; }
  check(done && ok, "421Thalamus loads the song with a tempo change " + (ok ? "" : res.substr(0, 200)));
  song::Engine::BounceJob j;
  j.scene = scene; j.out = dir + "/bounce.wav"; j.from = 0; j.to = 10; j.rate = 48000;
  done = false;
  e->bounce(j, dir, [&](bool o, std::string r) { done = true; ok = o; res = r; });
  wait(done, 60);
  std::ifstream in(j.out, std::ios::binary);
  std::string b((std::istreambuf_iterator<char>(in)), {});
  const size_t d = b.find("data");
  std::vector<double> hits;
  double secs = 0;
  if (ok && d != std::string::npos) {
    const float* v = nullptr;
    std::vector<float> a((b.size() - d - 8) / 4);
    std::memcpy(a.data(), b.data() + d + 8, a.size() * 4);
    v = a.data();
    secs = a.size() / 2 / 48000.0;
    for (size_t i = 0; i < a.size() / 2; ++i) if (std::fabs(v[2 * i]) > 0.05f && (hits.empty() || i / 48000.0 - hits.back() > 0.2)) hits.push_back(i / 48000.0);
  }
  check(hits.size() == 2 && about(hits[1] - hits[0], 3, 0.01), "the export has the second click 3 s after the first (" + (hits.size() == 2 ? n2(hits[1] - hits[0]) : std::to_string(hits.size()) + " hits, " + res.substr(0, 120)) + ")");
  check(about(secs, 3.5, 0.05), "10 beats last 3.5 s (" + n2(secs) + ")");
  e->play(3);
  const auto t0 = std::chrono::steady_clock::now();
  auto since = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
  double beat = 0, t = 0;
  while ((t = since()) < 1.5) { e->poll(); beat = e->beat(t); std::this_thread::sleep_for(std::chrono::milliseconds(8)); }
  check(about(beat, m.beatOf(m.secOf(3) + t), 0.8), "playing: the playhead goes twice as fast after the change (beat " + n2(beat) + ", expected " + n2(m.beatOf(m.secOf(3) + t)) + ")");
  // the change moves while it plays: the playhead stays at its beat
  song::TempoMap m2;
  m2.set(120, false, {pt(4, 60)});
  e->setTempo(m2);
  done = false;
  e->load(scene, dir, [&](bool, std::string) { done = true; });
  while (!done && since() < 20) { e->poll(); beat = e->beat(since()); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  const double after = e->beat(since());
  check(std::fabs(after - beat) < 1.2, "another tempo while playing: it goes on from the same beat (" + n2(beat) + " -> " + n2(after) + ")");
  e->stop();
}
#endif
}  // namespace

int main(int argc, char** argv) {
  std::string out = "tempo-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--out" && i + 1 < argc) out = argv[++i];
    else if (a == "--song" && i + 1 < argc) songPath = argv[++i];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();
  maps();

  {
    TestHost host;
    host.dir = out + "/state";
    const int W = 1440, H = 900;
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
      settle(0.1);
      SkFILEWStream f((out + "/" + name + ".png").c_str());
      SkPixmap pm;
      if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
    };
    settle(0.2);
    check(app->openSong(songPath), "the song opens");
    settle(0.4);
    ui::ArrangeScreen* A = app->arrangement();
    song::Song* S = A->song();
    if (!S) return 1;
    auto& R = app->frame().cmds;
    auto& P = app->frame().prefs;
    ui::ArrTempoRow* row = A->tempoRow();
    auto at = [&](SkPoint p) { const SkRect w = row->winRect(); return SkPoint{w.left() + p.x(), w.top() + p.y()}; };
    auto press = [&](SkPoint p, int clicks = 1, int button = 0) { const SkPoint q = at(p); app->pointer({PointerEvent::Move, q.x(), q.y()}); app->pointer({PointerEvent::Down, q.x(), q.y(), button, clicks, 0}); };
    auto move = [&](SkPoint p, uint32_t mods = 0) { const SkPoint q = at(p); app->pointer({PointerEvent::Move, q.x(), q.y(), 0, 1, mods}); frame(); };
    auto up = [&](SkPoint p) { const SkPoint q = at(p); app->pointer({PointerEvent::Up, q.x(), q.y(), 0, 1, 0}); settle(0.1); };
    auto xOf = [&](double b) { return float((b - A->view().x0) * A->view().ppb); };

    const float before = A->timeline()->winRect().top();
    check(row->hidden(), "the tempo lane starts hidden");
    R.run("view.tempoLane");
    settle();
    check(!row->hidden() && P.flag("arrange.tempoLane") && about(A->timeline()->winRect().top() - before, 44, 1), "the command shows it, 44 points under the ruler");
    check(about(A->headers()->winRect().top(), A->timeline()->winRect().top(), 1), "headers and tracks stay side by side");

    // double-click: a tempo change; drag it
    const double b0 = A->snapBeat(24, false);
    press({xOf(b0), 38}, 2);
    up({xOf(b0), 38});
    check(S->tempo.pts.size() == 2 && about(S->tempo.pts[1].b, b0) && about(S->tempo.pts[1].bpm, S->bpm), "double-click adds a tempo change with the tempo there");
    if (S->tempo.pts.size() == 2) {
      const size_t steps = S->history().undoSteps().size();
      SkPoint d = row->dotAt(1);
      press(d);
      for (int i = 1; i <= 6; ++i) move({d.x() + i * 2, d.y() - i});
      up({d.x() + 12, d.y() - 6});
      check(S->tempo.pts[1].bpm > S->bpm + 2 && about(S->tempo.pts[1].bpm, std::round(S->tempo.pts[1].bpm)) && S->tempo.pts[1].b >= b0, "dragging the dot up: faster, whole numbers (" + n2(S->tempo.pts[1].bpm) + ")");
      check(S->history().undoSteps().size() == steps + 1, "one drag is one undo step");
      A->undo();
      settle(0.1);
      check(about(S->tempo.pts[1].bpm, S->bpm), "undo brings the old tempo back");
    }
    S->setTempoMap({pt(0, 145), pt(16, 200, true), pt(32, 90)}, false);
    S->addSig(48, 7, 8);
    A->edited(true);
    settle();
    check(about(A->engine().tempoMap().bpmAt(16), 200), "the engine gets the tempo changes");
    shot("tempo-lane");
    // the clock and the tempo number
    A->locate(20);
    settle(0.1);
    const double sec = S->tempo.secOf(20);
    check(A->clock()->timeText() == ui::clockText(sec, "hms"), "the clock counts the seconds of the tempo changes (" + A->clock()->timeText() + ")");
    P.set("arrange.clock", frame::Json("tc"));
    settle(0.1);
    check(A->clock()->timeText() == ui::clockText(sec, "tc") && ui::clockText(62.5, "tc") == "00:01:02:15", "clock: timecode");
    P.set("arrange.clock", frame::Json("ms"));
    settle(0.1);
    check(ui::clockText(62.5, "ms") == "1:02.500" && A->clock()->timeText() == ui::clockText(sec, "ms"), "clock: minutes and seconds");
    P.set("arrange.clock", frame::Json("hms"));
    A->play(15);
    settle(1.0);
    const double want = S->tempo.beatOf(S->tempo.secOf(15) + 1.0);
    check(about(A->beatNow(), want, 0.3), "the test clock plays through the change (" + n2(A->beatNow()) + ", expected " + n2(want) + ")");
    check(about(A->tempoField()->value(), S->tempo.bpmAt(A->beatNow()), 6), "the BPM number follows while it plays (" + n2(A->tempoField()->value()) + ")");
    A->stop();
    settle(0.2);
    // time signature
    A->locate(48 + 3.5 + 0.6);
    settle(0.1);
    check(A->clock()->barText().find(" 14. 2. ") != std::string::npos, "BAR counts 7/8 bars (" + A->clock()->barText() + ")");
    P.set("arrange.snap", frame::Json("bar"));
    check(about(A->snapBeat(54, false), 55), "Snap 1 bar goes to the 7/8 bar lines");
    // skipped part
    S->setLoop(false, 4, 8);
    R.run("arrange.skip");
    check(about(S->skipA, 4) && about(S->skipB, 8), "skip the loop range");
    A->play(3);
    settle(1.0);
    check(A->stats.skips == 1 && A->beatNow() > 8, "playback jumps over it (" + n2(A->beatNow()) + ")");
    A->stop();
    settle(0.1);
    A->play(5);
    settle(0.2);
    check(A->stats.skips == 1 && A->beatNow() < 8, "a play from inside the part is heard");
    A->stop();
    A->view().x0 = 0;
    A->viewChanged();
    shot("skip");
    // saved and opened again
    std::string err;
    const std::string file = out + "/t.421";
    check(S->save(file, err), "saves " + err);
    song::Song Q;
    check(Q.open(file, err) && Q.tempo == S->tempo && Q.sigs.list.size() == S->sigs.list.size() && about(Q.skipB, 8), "tempo changes, signatures and the skipped part are in the file");
    R.run("arrange.skip");
    check(!(S->skipB > S->skipA), "the same command plays it again");
    R.run("view.tempoLane");
    settle(0.1);
    check(row->hidden(), "the lane hides again");
  }
#ifdef FN_WITH_ENGINE
  engine(out);
#endif
  std::printf("%s: %d failed\n", gFails ? "FAILED" : "ok", gFails);
  return gFails ? 1 : 0;
}
