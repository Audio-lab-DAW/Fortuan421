// Fortuan Native: the set list in the whole app (docs/native-ui/set-list.md): the window, the next song made ready beside the one that
// plays, the change on the bar, songs that need a short stop, the commands. On the test clock, with pictures at retina size.
//   fortuan_native_set_list_test --out DIR [--theme NAME] [--engine 1]     (exit 0 = every check passed)
// --engine 1: only the change of songs with 421Thalamus, in real time; what was played is listened to (Linux and Mac: a null device).
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "arrange/live_row.h"
#include "core/app_core.h"
#include "core/set_list.h"
#include "core/ui/widgets.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "pianoroll/piano_roll.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
#include "song/live_play.h"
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
  void saveFileDialog(const std::string& s, std::function<void(std::string)> done) override { done(dir + "/" + fs::path(s).filename().string()); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
  std::atomic<bool> woken{false};
  void wakeFromThread() override { woken = true; }
};

struct App {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  std::string out;
  double now = 0;
  const bool real;
  const std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
  int drawn = 0;
  const int W = 1500, H = 1000;
  App(const std::string& o, const std::string& theme, bool realTime = false) : out(o), real(realTime) {
    host.dir = o + "/state";
    fs::create_directories(host.dir);
    app = std::make_unique<AppCore>(host, 0, false);
    if (!theme.empty()) app->frame().prefs.set("look.theme", frame::Json(theme));
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 2, H * 2, SkColorSpace::MakeSRGB()));
    settle(0.2);
    check(app->newSong(""), "a new song");
    app->showArrangement(true);
    app->showDevices(true);
    settle(0.4);
  }
  void frame() {
    if (real) {
      std::this_thread::sleep_for(std::chrono::milliseconds(8));
      now = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    } else now += 1 / 60.0;
    if (host.woken.exchange(false)) app->engineReady();
    if (!app->needsFrame(now)) return;
    ++drawn;
    app->draw(surf->getCanvas(), W * 2, H * 2, 2, now);
    app->frameDone({2.0, -1, 1000 / 60.0});
  }
  void settle(double s = 0.3) { until(nullptr, s); }
  void png(const std::string& n) {
    SkPixmap pm;
    SkFILEWStream f((out + "/" + n).c_str());
    if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  }
  song::Song* song() { return app->arrangement()->song(); }
  ui::ArrangeScreen* arr() { return app->arrangement(); }
  void ev(PointerEvent::Kind k, SkPoint p, int button = 0, int clicks = 1, uint32_t mods = 0) {
    app->pointer({k, p.x(), p.y(), button, clicks, mods});
    settle(0.05);
  }
  void click(SkPoint p, int button = 0, int times = 1) {
    ev(PointerEvent::Move, p);
    for (int k = 1; k <= times; ++k) { ev(PointerEvent::Down, p, button, k); ev(PointerEvent::Up, p, button, k); }
    settle(0.2);
  }
  void drag(SkPoint a, SkPoint b, uint32_t mods = 0, const std::string& pic = "", const std::function<void()>& held = nullptr) {
    ev(PointerEvent::Move, a, 0, 1, mods);
    ev(PointerEvent::Down, a, 0, 1, mods);
    for (int i = 1; i <= 12; ++i) ev(PointerEvent::Move, {a.x() + (b.x() - a.x()) * i / 12, a.y() + (b.y() - a.y()) * i / 12}, 0, 1, mods);
    ev(PointerEvent::Move, {b.x() + 1, b.y()}, 0, 1, mods);
    if (held) held();
    if (!pic.empty()) png(pic);
    ev(PointerEvent::Up, {b.x() + 1, b.y()}, 0, 1, mods);
    settle(0.3);
  }
  void key(Key k, uint32_t mods = 0) { app->key({true, false, k, mods}); app->key({false, false, k, mods}); settle(0.2); }
  ui::View* in(ui::View* v, const std::string& label) {
    if (v->hidden()) return nullptr;
    if (v->describe() == label) return v;
    for (auto& k : v->children()) if (ui::View* r = in(k.get(), label)) return r;
    return nullptr;
  }
  ui::View* find(const std::string& label) {
    auto L = app->ui().layers();
    for (size_t i = L.size(); i-- > 0;) if (ui::View* r = in(L[i], label)) return r;
    return nullptr;
  }
  void undo() { app->frame().cmds.run("edit.undo"); settle(0.2); }
  void redo() { app->frame().cmds.run("edit.redo"); settle(0.2); }
  void run(const std::string& id) { app->frame().cmds.run(id); settle(0.4); }
  song::LivePlay& live() { return arr()->livePlay(); }
  ui::LiveRow* row() { return arr()->liveRow(); }
  SetList& set() { return app->setList(); }
  // a song is read on its own thread: frames until it is there
  void ready() { for (int i = 0; i < 4000 && (i < 2 || set().busy()); ++i) { frame(); std::this_thread::sleep_for(std::chrono::milliseconds(5)); } settle(0.2); }
  // playing, until `is` or so many seconds of the song have gone by
  bool until(const std::function<bool()>& is, double most) {
    for (const double end = now + most; now < end && !(is && is());) frame();
    return is && is();
  }
  bool said(const std::string& what) { return find(what) != nullptr; }
};
SkPoint mid(const SkRect& r) { return {r.centerX(), r.centerY()}; }
}  // namespace

#if defined(FN_ENGINE)
std::vector<float> readWav(const std::string& f) {  // stereo, 32 bit
  std::ifstream in(f, std::ios::binary);
  const std::string b((std::istreambuf_iterator<char>(in)), {});
  std::vector<float> r;
  const size_t d = b.find("data");
  if (d == std::string::npos) return r;
  r.resize((b.size() - d - 8) / 4);
  std::memcpy(r.data(), b.data() + d + 8, r.size() * 4);
  return r;
}
// Two songs of short notes, one on every beat: 120 and 96 beats a minute. After the change the notes come on, without one missing,
// late or double, and the app has the new song without loading it
int sound(const std::string& out) {
  song::useThalamus();
  const std::string rec = out + "/played.wav";
  fs::remove(rec);
#ifndef _WIN32
  setenv("AL_NULL_RECORD", rec.c_str(), 1);
#endif
  const double bpm[2] = {120, 96};
  std::string files[2];
  for (int k = 0; k < 2; ++k) {
    std::string clips;
    for (int c = 0; c < 2; ++c) {
      std::string notes;
      for (int i = 0; i < 8; ++i) notes += (i ? "," : "") + std::string("{\"p\":") + std::to_string(48 + 12 * k + i % 4) + ",\"s\":" + std::to_string(i) + ",\"l\":0.12,\"v\":0.9}";
      const std::string n = std::to_string(c), at = std::to_string(c * 8);
      clips += (c ? "," : "") + std::string("{\"id\":\"c") + n + "\",\"name\":\"c\",\"start\":" + at + ",\"len\":8,\"off\":0,\"notes\":[" + notes + "]}";
    }
    fm::Value v;
    std::string err;
    fm::json::read("{\"bpm\":" + std::to_string(bpm[k]) + ",\"tracks\":[{\"id\":\"t" + std::to_string(k) + "\",\"name\":\"Tick\",\"kind\":\"inst\",\"color\":\"#4cc9f0\",\"vol\":0.7,\"pan\":0,\"inst\":{\"preset\":\"acid\"},\"clips\":[" + clips + "]}]"
                   ",\"sections\":[{\"id\":\"a\",\"name\":\"A\",\"start\":0,\"len\":8,\"color\":\"#4cc9f0\"},{\"id\":\"b\",\"name\":\"B\",\"start\":8,\"len\":8,\"color\":\"#7a8bff\"}]}", v, err);
    song::Song S;
    S.openValue(v, k ? "Second" : "First");
    files[k] = out + "/songs/" + (k ? "Second" : "First") + ".421";
    check(S.save(files[k], err), "saved " + files[k] + " " + err);
  }
  size_t seams = 0;
  {
    App a(out, "", true);
    auto* A = a.arr();
    SetList& set = a.set();
    set.add({files[0], files[1]});
    check(a.app->openSong(files[0]), "the first song opens with 421Thalamus");
    check(a.until([&] { return !A->engine().loading() && A->stats.loadOk; }, 20), "and it is loaded");
    a.run("live.on");
    a.live().launch(set.songs()[0].parts[0].id, 0);
    const uint64_t loads = A->stats.loads;
    check(a.until([&] { return set.look(1) == SetList::Look::Ready; }, 12), "the second is made ready while it plays: " + set.words(1));
    auto go = [&](int to) {
      a.run(to ? "set.next" : "set.prev");
      check(a.until([&] { return a.song()->path == files[to]; }, 8) && A->playing() && a.live().on(), to ? "on to the second song" : "back to the first");
      const double b0 = A->beatNow();
      check(b0 >= 0 && b0 < 2.5, "the playhead is at its start (" + std::to_string(b0) + ")");
      a.settle(0.4);
      check(A->beatNow() > b0, "and it moves on");
      ++seams;
    };
    go(1);
    a.settle(2.2);
    go(0);
    a.settle(2.2);
    check(A->stats.loads == loads, "nothing was loaded again (" + std::to_string(A->stats.loads - loads) + ")");
    // the song on the screen is the one the engine plays: muting its track there is heard
    A->toggleTrack(0, "mute");
    a.settle(1.6);
    A->stop();
    a.settle(0.3);
  }
#ifndef _WIN32
  unsetenv("AL_NULL_RECORD");
#endif
  const std::vector<float> w = readWav(rec);
  std::vector<double> at;  // where the notes start, in seconds of what was recorded
  float env = 0;
  bool quiet = true;
  for (size_t i = 0; i + 1 < w.size(); i += 2) {
    const float x = std::max(std::fabs(w[i]), std::fabs(w[i + 1]));
    env = std::max(x, env * 0.9985f);
    if (quiet && x > 0.02f) { at.push_back((double)(i / 2) / 48000); quiet = false; }
    else if (!quiet && env < 0.004f) quiet = true;
  }
  int one = 0, two = 0, wrong = 0;
  size_t turns = 0;
  bool second = false;
  std::string odd;
  for (size_t i = 1; i < at.size(); ++i) {
    const double d = at[i] - at[i - 1];
    const bool a = std::fabs(d - 0.5) < 0.012, b = std::fabs(d - 0.625) < 0.012;
    if (!a && !b) { ++wrong; odd += " " + std::to_string(d) + " at " + std::to_string(at[i]); continue; }
    ++(a ? one : two);
    if (b != second) { second = b; ++turns; }
  }
  check(at.size() > 10 && one >= 6 && two >= 3 && !wrong, "a note on every beat, through both changes: " + std::to_string(one) + " at 120, " + std::to_string(two) + " at 96," + (odd.empty() ? " none out of place" : " out of place:" + odd));
  check(turns == seams, "the tempo changed with the song, " + std::to_string(turns) + " times");
  const double end = (double)w.size() / 2 / 48000;
  check(!at.empty() && end - at.back() > 1.2, "muted after the change, the song is silent (" + std::to_string(at.empty() ? 0 : end - at.back()) + " s)");
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
#endif

int main(int argc, char** argv) {
  std::string out = "set-list-out", theme, engine;
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string(argv[i]) == "--out") out = argv[++i];
    else if (std::string(argv[i]) == "--theme") theme = argv[++i];
    else if (std::string(argv[i]) == "--engine") engine = argv[++i];
  }
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/songs");
  if (engine == "1") {
#if defined(FN_ENGINE)
    return sound(fs::absolute(out).string());
#else
    std::printf("built without 421Thalamus\n");
    return 1;
#endif
  }
  App a(out, theme);
  auto* A = a.arr();
  auto& L = a.live();
  SetList& set = a.set();

  // ---- three songs with parts, as files
  struct Make { const char* name; double bpm; std::vector<const char*> parts; };
  const Make songs[] = {{"Night Drive", 124, {"Intro", "Verse", "Drop", "Outro"}},
                        {"Paper Moon", 96, {"Start", "Chorus"}},
                        {"Third Rail", 140, {"Build", "Peak", "Break", "Peak 2", "Way out", "End", "Encore"}}};
  std::vector<std::string> files;
  for (const Make& m : songs) {
    if (!files.empty()) check(a.app->newSong(""), "another new song");
    a.settle(0.3);
    song::Song* S = a.song();
    int t = -1;
    for (int i = 0; i < (int)S->tracks.size(); ++i) if (S->tracks[(size_t)i].kind == "midi" || S->tracks[(size_t)i].kind == "inst") { t = i; break; }
    if (t < 0) { check(false, "an instrument track"); return 1; }
    for (int k = 0; k < (int)m.parts.size(); ++k) {
      const std::string id = S->addMidiClip(t, k * 16, 16);
      std::vector<pr::Note> line(8);
      for (int i = 0; i < 8; ++i) { line[(size_t)i].s = i * 2; line[(size_t)i].l = 1.5f; line[(size_t)i].p = 40 + (i * 3 + k * 2) % 12; }
      S->setClipNotes(id, line, false);
      S->addSection(m.parts[(size_t)k], k * 16, 16);
    }
    S->setBpm(m.bpm);
    S->name = m.name;
    S->nameParts();
    if (files.size() == 1)  // the second song's first part has a mix of its own: the track at 0.3, another one muted
      check(S->setPartSnap(0, {{"t:" + S->tracks[(size_t)t].id + ":vol", 0.3}, {song::Song::partMutePid(S->tracks[t ? 0 : 1].id), 1}}, {}, "Store"), "its first part gets its own mix");
    A->edited(true);
    std::string err;
    files.push_back(out + "/songs/" + m.name + ".421");
    check(S->save(files.back(), err), std::string("saved: ") + m.name + " " + err);
  }
  auto idOf = [&](int i, int p) -> std::string {
    const auto& L = set.songs();
    return i < (int)L.size() && p < (int)L[(size_t)i].parts.size() ? L[(size_t)i].parts[(size_t)p].id : "?";
  };
  auto seen = [&] {
    std::string t;
    for (const SetSong& x : set.songs()) t += " [" + x.name + ", " + std::to_string(x.bpm) + ", " + std::to_string(x.parts.size()) + " parts" + (x.missing ? ", missing]" : "]");
    return t;
  };

  // ---- the window
  check(a.app->openSong(files[0]), "the first song is open");
  a.settle(0.3);
  a.run("set.list");
  check(a.find("set list") != nullptr, "the command opens the window");
  a.png("empty.png");
  a.run("set.addSong");
  check(set.songs().size() == 1 && set.now() == 0, "Add this song: it is in the set, and it is the one on screen");
  set.add({files[1], files[2]});
  a.ready();
  check(set.songs().size() == 3 && set.songs()[1].name == "Paper Moon" && set.songs()[1].parts.size() == 2 && set.songs()[2].parts.size() == 7, "two more: their names and parts are read:" + seen());
  check(std::fabs(set.songs()[1].bpm - 96) < 0.01, "and their tempo");
  check(set.next() == 1 && a.row()->nextRect().isEmpty(), "Live is off: the row shows no next song");
  a.png("three.png");
  const int still = a.drawn;
  a.settle(1);
  check(a.drawn - still <= 2, "standing still it draws nothing (" + std::to_string(a.drawn - still) + " frames in a second)");
  check(fs::exists(out + "/state/set-list.json"), "the set is kept in the settings folder");

  // ---- Live: the next one is made ready beside the one that plays
  const int tabs = a.app->tabCount();
  a.run("live.on");
  L.launch(idOf(0, 0), 0);
  a.until([&] { return set.look(1) == SetList::Look::Loading; }, 3);
  a.ready();
  check(A->playing() && set.look(1) == SetList::Look::Ready, "while the first song plays, the next is ready: " + set.words(1));
  check(a.song()->path == files[0], "the screen stays with the one that plays");
  check(A->liveNext.name == "Paper Moon" && !a.row()->nextRect().isEmpty(), "the row of parts has a button for it");
  a.png("ready.png");
  const SkRect w = a.row()->winRect(), nr = a.row()->nextRect();
  a.click({w.left() + nr.centerX(), w.top() + nr.centerY()});
  check(L.songWaits() && set.look(1) == SetList::Look::Waits, "a click on it: it waits: " + set.words(1));
  a.png("waits.png");
  a.click({w.left() + nr.centerX(), w.top() + nr.centerY()});
  check(!L.songWaits() && set.look(1) != SetList::Look::Waits, "again: it does not");
  a.settle(2.4);
  check(a.song()->path == files[0] && A->playing(), "the first song goes on");
  a.ready();
  a.run("set.next");
  check(L.songWaits(), "Next song: it waits");
  bool stood = false;
  int lists = 0;
  const bool over = a.until([&] { stood |= !A->playing(); if (a.song()->path == files[1]) return true; lists = (int)A->engine().autosSent; return false; }, 5);
  check(over && !stood, "on the bar the screen has the second song, and the song never stood");
  check(L.on() && L.part() == idOf(1, 0) && set.now() == 1 && std::fabs(a.song()->bpm - 96) < 0.01, "Live goes on in its first part, at its tempo");
  a.settle(0.5);
  int muted = 0;
  for (const song::Track& t : a.song()->tracks) muted += t.mute;
  check(muted == 1 && !a.song()->partMix(0).snap.empty(), "its first part's own mix is on: " + std::to_string(muted) + " track muted");
  check((int)A->engine().autosSent == lists, "and the engine had it with the song, nothing was sent after (" + std::to_string((int)A->engine().autosSent - lists) + ")");
  check(A->playing() && A->beatNow() >= 0 && A->beatNow() < 16, "the playhead is in that part: beat " + std::to_string(A->beatNow()));
  a.png("second.png");
  a.run("edit.undo");
  check(a.song()->path == files[1], "undo stays in this song");

  // ---- a part of a coming song, and back
  set.play(2, idOf(2, 1));
  a.until([&] { return a.song()->path == files[2]; }, 6);
  a.ready();
  a.until([&] { return a.song()->path == files[2]; }, 6);
  check(a.song()->path == files[2] && L.part() == idOf(2, 1) && A->playing(), "a click on a part of the third song: it starts with that one");
  a.settle(2.2);
  a.run("set.prev");
  a.ready();
  a.until([&] { return a.song()->path == files[1]; }, 6);
  check(a.song()->path == files[1] && A->playing(), "Song before: back in the second");
  check(a.app->tabCount() <= tabs + 1, "songs the set opened do not pile up in tabs (" + std::to_string(a.app->tabCount()) + ")");

  // ---- a part of the playing song, chosen while the song waits
  a.settle(2.2);
  a.ready();
  a.run("set.next");
  check(L.songWaits(), "the third song waits");
  L.launch(idOf(1, 1), A->beatNow());
  a.settle(0.1);
  check(!L.songWaits() && L.waiting() == idOf(1, 1), "a part of this song instead: the song does not change");
  a.settle(3);
  check(a.song()->path == files[1] && L.part() == idOf(1, 1), "that part has taken over");

  // ---- the song goes on by itself
  set.setOnward(1, true);
  a.settle(0.1);
  a.ready();
  a.png("onward.png");
  stood = false;
  check(a.until([&] { stood |= !A->playing(); return a.song()->path == files[2]; }, 24) && !stood, "Goes on by itself: at the end of its last part the next song follows");
  check(L.part() == idOf(2, 0), "from its first part");

  // ---- songs that can't stand side by side: a short stop
  A->stop();
  a.settle(0.2);
  song::setSimNext("shares");
  set.play(0);
  a.settle(2);
  a.until([&] { return set.look(1) == SetList::Look::Break; }, 3);
  a.ready();
  check(a.song()->path == files[0] && set.look(1) == SetList::Look::Break, "the same plug-ins in both: " + set.words(1));
  a.png("break.png");
  a.run("set.next");
  check(a.until([&] { return a.song()->path == files[1]; }, 6), "the next song comes all the same");
  a.settle(0.3);
  check(A->playing() && L.on() && L.part() == idOf(1, 0), "and plays, Live is on");
  song::setSimNext("");

  // ---- the list itself
  A->stop();
  a.settle(0.3);
  set.move(2, 0);
  check(set.songs()[0].name == "Third Rail" && set.now() == 2, "dragged to the front; the song on screen is still the one that is marked");
  set.startWith(0, idOf(0, 3));
  check(set.songs()[0].from == idOf(0, 3), "a song can start with another part");
  a.settle(0.2);
  a.png("moved.png");
  set.newSet("Encore night");
  check(set.names().size() == 2 && set.songs().empty(), "a second set, empty");
  set.pickSet(0);
  check(set.songs().size() == 3, "the first is as it was");
  a.ready();
  const std::string lost = out + "/songs/Lost.421";
  fs::copy_file(files[2], lost, fs::copy_options::overwrite_existing);
  set.add({lost}, 0);
  a.ready();
  fs::remove(lost);
  const std::string was = a.song()->path;
  set.play(0);
  a.settle(0.3);
  a.ready();
  check(set.look(0) == SetList::Look::Missing && a.song()->path == was, "a file that is gone: said, nothing else happens: " + set.words(0));
  a.png("missing.png");
  set.remove(0);
  set.remove(0);
  check(set.songs().size() == 2 && fs::exists(files[2]), "taken out of the set: the song's file stays");
  a.run("set.list");
  check(a.find("set list") == nullptr, "the command shuts the window");

  // ---- the next start of the app
  {
    App b(out, theme);
    check(b.set().songs().size() == 2 && b.set().names().size() == 2 && b.set().songs()[0].name == "Night Drive", "after a new start the sets are there");
    b.ready();
  }
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
