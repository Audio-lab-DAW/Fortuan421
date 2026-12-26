// Fortuan Native: the Browser's Files tab in the whole app: the folders of the computer, sounds dragged onto tracks, and
// songs that fold open into their tracks, which are dragged into the open song. Pictures at retina size.
//   fortuan_native_places_test --out DIR     (exit 0 = every check passed)
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/ui/widgets.h"
#include "devices/dock.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "places/files_page.h"
#include "places/scan.h"
#include "samples/folder_tree.h"
#include "samples/install.h"
#include "samples/views.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using fm::Value;
using places::FilesPage;

namespace {
int gFails = 0, gChecks = 0;
std::string gTheme;
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
struct TestHost : Host {
  std::string dir;
  std::string pick;  // what the window to choose a folder answers, "" = cancelled
  int asked = 0;
  void openFolderDialog(std::function<void(std::string)> done) override { ++asked; done(pick); }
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
};

std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }

struct App {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  std::string out;
  double now = 0;
  const int W = 1500, H = 1240;
  App(const std::string& o, const std::string& file, bool wide = true) : out(o) {
    host.dir = o + "/state";
    app = std::make_unique<AppCore>(host, 0, false);
    if (!gTheme.empty()) app->frame().prefs.set("look.theme", frame::Json(gTheme));
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 2, H * 2, SkColorSpace::MakeSRGB()));
    settle(0.2);
    check(app->openSong(file), "the app opens the song");
    app->frame().session.addRecent(file);
    app->showArrangement(true);
    app->showDevices(true);
    if (wide) app->devicesDock()->setBrowserAt(dev::BrowserAt::Window);  // its own window, where the views have room; beside the song: panel(), narrow()
    settle(0.4);
  }
  void frame() {
    now += 1 / 60.0;
    if (!app->needsFrame(now)) return;
    app->draw(surf->getCanvas(), W * 2, H * 2, 2, now);
    app->frameDone({2.0, -1, 1000 / 60.0});
  }
  void settle(double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); }
  // the Browser's window is moved under the tracks by its title, so that sounds can be let go on them
  void windowDown() {
    const SkRect w = B()->winRect();
    const SkPoint p{w.left() + 24, w.top() + 14};
    app->pointer({PointerEvent::Move, p.x(), p.y()});
    app->pointer({PointerEvent::Down, p.x(), p.y(), 0, 1, 0});
    for (int i = 1; i <= 4; ++i) app->pointer({PointerEvent::Move, p.x(), p.y() + 140 * i});
    app->pointer({PointerEvent::Up, p.x(), p.y() + 560, 0, 1, 0});
    settle();
  }
  // what the reader in the background found is in the page
  void read() { for (int i = 0; i < 4; ++i) { app->placesScanner()->finish(); settle(0.1); } }
  void png(const std::string& n) {
    SkPixmap pm;
    SkFILEWStream f((out + "/" + n).c_str());
    if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  }
  song::Song* song() { return app->arrangement()->song(); }
  ui::ArrangeScreen* arr() { return app->arrangement(); }
  dev::BrowserDrawer* B() { return app->devicesDock()->browser(); }
  FilesPage* page() { return app->filesPage(); }
  void click(SkPoint p, int button = 0, int times = 1) {
    app->pointer({PointerEvent::Move, p.x(), p.y()});
    for (int k = 1; k <= times; ++k) {
      app->pointer({PointerEvent::Down, p.x(), p.y(), button, k, 0});
      app->pointer({PointerEvent::Up, p.x(), p.y(), button, k, 0});
    }
    settle(0.25);
  }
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
  bool pick(const std::string& label) {
    ui::View* v = find(label);
    if (!v) { std::printf("     no \"%s\" open\n", label.c_str()); return false; }
    click({v->winRect().centerX(), v->winRect().centerY()});
    return true;
  }
  bool press(const std::string& label) {
    ui::View* v = in(B(), label);
    if (!v) { std::printf("     no \"%s\" in the Browser\n", label.c_str()); return false; }
    click({v->winRect().centerX(), v->winRect().centerY()});
    return true;
  }
  smp::SampleBrowser* samples() { return static_cast<smp::SampleBrowser*>(in(B(), "samples")); }
  SkPoint middle(const SkRect& r) const { return {r.centerX(), r.centerY()}; }
  void pull(SkPoint from, float dx, float dy, const std::string& pic = "") {
    app->pointer({PointerEvent::Move, from.x(), from.y()});
    app->pointer({PointerEvent::Down, from.x(), from.y(), 0, 1, 0});
    for (int i = 1; i <= 5; ++i) app->pointer({PointerEvent::Move, from.x() + dx * i / 5, from.y() + dy * i / 5});
    settle(0.1);
    if (!pic.empty()) png(pic);
    app->pointer({PointerEvent::Up, from.x() + dx, from.y() + dy, 0, 1, 0});
    settle(0.2);
  }
  int row(const std::string& name, int kind = -1) { return page()->rowOf(name, kind); }
  SkPoint at(int row) { const SkRect r = page()->rowRect(row); return {r.left() + 150, r.centerY()}; }
  // folds a folder or a song open with its arrow
  void fold(const std::string& name) {
    const int r = row(name);
    if (r < 0) { std::printf("     no row \"%s\"\n", name.c_str()); return; }
    click(page()->foldAt(r));
    read();
  }
  // a row of the page dragged to a place of the window; the mark's text while it hangs there
  std::string drag(int row, SkPoint to, const std::string& pic = "", bool letGo = true) { return dragFrom(at(row), to, pic, letGo); }
  std::string dragFrom(SkPoint a, SkPoint to, const std::string& pic = "", bool letGo = true) {
    app->pointer({PointerEvent::Move, a.x(), a.y()});
    app->pointer({PointerEvent::Down, a.x(), a.y(), 0, 1, 0});
    for (int i = 1; i <= 6; ++i) app->pointer({PointerEvent::Move, a.x() + (to.x() - a.x()) * i / 6, a.y() + (to.y() - a.y()) * i / 6});
    settle(0.15);
    std::string mark;
    for (ui::View* l : app->ui().layers()) if (l->describe().rfind("device drag: ", 0) == 0) mark = l->describe().substr(13);
    if (!pic.empty()) png(pic);
    if (letGo) app->pointer({PointerEvent::Up, to.x(), to.y(), 0, 1, 0});
    settle(0.4);
    return mark;
  }
  // a place on the arrangement: the row of a track (part = 0 its top edge .. 1 its bottom edge) at a beat
  SkPoint spot(int track, float part, double beat) {
    const SkRect t = arr()->timeline()->winRect();
    const auto& V = arr()->view();
    const float y0 = arr()->rowTop(track), y1 = arr()->rowTop(track + 1);
    return {t.left() + (float)((beat - V.x0) * V.ppb), t.top() + y0 + (y1 - y0) * part - V.y0};
  }
  Value track(int i) { return song()->value().get("tracks").at((size_t)i); }
  std::string names() {
    std::string s;
    for (auto& t : song()->tracks) s += (s.empty() ? "" : ", ") + t.name;
    return s;
  }
};

void wav(const fs::path& p, double hz, double secs) {
  const int sr = 44100, n = (int)(sr * secs);
  std::ofstream f(p, std::ios::binary);
  auto u32 = [&](uint32_t v) { f.write((const char*)&v, 4); };
  auto u16 = [&](uint16_t v) { f.write((const char*)&v, 2); };
  f.write("RIFF", 4); u32(36 + n * 2); f.write("WAVEfmt ", 8); u32(16); u16(1); u16(1); u32(sr); u32(sr * 2); u16(2); u16(16);
  f.write("data", 4); u32(n * 2);
  for (int i = 0; i < n; ++i) u16((uint16_t)(int16_t)(12000 * std::sin(i * hz * 6.283185307 / sr) * std::exp(-3.0 * i / n)));
}

// the open song: two instruments, an audio track, a return
const char* kHere = R"({"bpm":120,"master":0.8,"mfx":[],"tracks":[
 {"id":"ta","name":"Lead","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],"fx":[]},
 {"id":"tb","name":"Pad","kind":"inst","color":"#4cc9f0","vol":0.8,"pan":0,"inst":{"preset":"pad"},"sends":{},"lanes":[],"clips":[],"fx":[]},
 {"id":"tc","name":"Takes","kind":"audio","color":"#46a758","vol":0.8,"pan":0,"sends":{},"lanes":[],"clips":[],"fx":[]},
 {"id":"rh","name":"Space","kind":"return","color":"#f29bd4","vol":0.8,"pan":0,"sends":{},"lanes":[],"clips":[],"fx":[{"id":"hr","type":"reverb","on":true,"p":{"mix":100}}]}]})";

// the other song, at another tempo: a bass with notes, an effect and a send, a group with a kick and an audio track, a return
const char* kThere = R"({"bpm":100,"master":0.8,"mfx":[],"tracks":[
 {"id":"b1","name":"Bass","kind":"inst","color":"#ff9f1c","vol":0.6,"pan":-0.2,"inst":{"preset":"sub"},"sends":{"r1":0.5},"lanes":[],
  "clips":[{"id":"c1","name":"Bass line","start":0,"len":8,"off":0,"notes":[{"p":36,"s":0,"l":1,"v":1},{"p":39,"s":2,"l":1,"v":0.8},{"p":43,"s":4,"l":2,"v":0.9}]},
           {"id":"c2","name":"Bass fill","start":8,"len":4,"off":0,"notes":[{"p":36,"s":0,"l":0.5,"v":1}]}],
  "fx":[{"id":"f1","type":"comp","on":true,"p":{}},{"id":"f2","type":"reverb","on":true,"p":{"mix":25}}]},
 {"id":"g1","name":"Drums","kind":"group","color":"#ff7a7a","vol":0.8,"pan":0,"sends":{},"lanes":[],"clips":[],"fx":[]},
 {"id":"k1","name":"Kick","kind":"inst","grp":"g1","color":"#ff7a7a","vol":0.8,"pan":0,"inst":{"preset":"kick"},"sends":{},"lanes":[],
  "clips":[{"id":"c3","name":"Four","start":0,"len":4,"off":0,"notes":[{"p":36,"s":0,"l":0.25,"v":1},{"p":36,"s":1,"l":0.25,"v":1},{"p":36,"s":2,"l":0.25,"v":1},{"p":36,"s":3,"l":0.25,"v":1}]}],"fx":[]},
 {"id":"h1","name":"Hats","kind":"audio","grp":"g1","color":"#ffd166","vol":0.8,"pan":0,"sends":{},"lanes":[],"clips":[],"fx":[]},
 {"id":"v1","name":"Vox","kind":"audio","color":"#b28dff","vol":0.8,"pan":0,"sends":{"r1":0.3},"lanes":[],"clips":[],"fx":[]},
 {"id":"r1","name":"Space","kind":"return","color":"#f29bd4","vol":0.8,"pan":0,"sends":{},"lanes":[],"clips":[],"fx":[{"id":"f9","type":"reverb","on":true,"p":{"mix":100}}]}]})";

std::string makeSong(const char* json, const std::string& file, bool audio) {
  song::Song s;
  Value v;
  std::string err;
  check(fm::json::read(json, v, err), "a test song reads " + err);
  s.openValue(v, "");
  if (audio) {  // two seconds of sound on Hats, one on Vox
    s.writeAudio(fs::path(file).parent_path().parent_path().parent_path().string() + "/state/audio-there", err);  // the song's audio folder
    std::vector<float> a(88200), b(44100);
    for (size_t i = 0; i < a.size(); ++i) a[i] = 0.4f * std::sin(i * 0.31f) * (1 - (i % 11025) / 11025.f);
    for (size_t i = 0; i < b.size(); ++i) b[i] = 0.4f * std::sin(i * 0.05f);
    const std::string ha = s.addAudio(a, a, 44100, err), vo = s.addAudio(b, {}, 44100, err);
    check(!s.addAudioClip(3, ha, 4, "Hat loop").empty() && !s.addAudioClip(4, vo, 0, "Aah").empty(), "with two recordings");
  }
  check(s.save(file, err), "and saves " + err);
  return file;
}

void whole(const std::string& out) {
  // ---- a little disk
  const fs::path disk = fs::absolute(fs::path(out) / "disk");
  fs::remove_all(disk);
  fs::create_directories(disk / "Drums" / "Loops");
  fs::create_directories(disk / "Vocals");
  fs::create_directories(disk / "Songs");
  fs::create_directories(disk / ".hidden");
  wav(disk / "Drums" / "kick.wav", 60, 0.5);
  wav(disk / "Drums" / "snare 2.wav", 190, 0.4);
  wav(disk / "Drums" / "snare 10.wav", 200, 0.4);
  wav(disk / "Drums" / "Loops" / "top loop.wav", 900, 2);
  wav(disk / "Vocals" / "aah.wav", 330, 1);
  std::ofstream(disk / "notes.txt") << "not a sound";
  const std::string there = makeSong(kThere, (disk / "Songs" / "Night Drive.421").string(), true);
  const std::string here = makeSong(kHere, out + "/here.421", false);

  App a(out, here);
  FilesPage* P = a.page();
  check(P != nullptr, "the app has the Files page");
  if (!P) return;
  a.app->devicesDock()->openBrowser(true);
  a.settle();
  a.windowDown();
  check(a.B()->winRect().top() > a.spot(3, 1, 0).y(), "the window stands under the tracks: " + std::to_string((int)a.B()->winRect().top()) + ", " + std::to_string((int)a.spot(3, 1, 0).y()));
  check(a.press("Files") && a.B()->tab() == dev::BrowserDrawer::Files && !P->hidden(), "the Browser has a Files tab");
  a.read();
  check(P->place() == "recent" && a.row("here", FilesPage::Song) >= 0, "it opens on the recent songs: " + std::to_string(P->rows().size()) + " row(s)");
  bool computer = false, songs = false;
  for (auto& p : P->places()) { computer = computer || p.group == 1; songs = songs || p.id == "recent"; }
  check(computer && songs, "the places: the songs and this computer's folders");
  a.png("01-recent-songs.png");

  // ---- a folder of the computer
  P->showPlace(disk.string());
  a.read();
  {
    std::string s;
    for (auto& r : P->rows()) s += r.name + " ";
    check(s == "Drums Songs Vocals ", "the folder shows its folders, nothing hidden and no other files: " + s);
  }
  a.fold("Drums");
  {
    const auto R = P->rows();
    const int d = a.row("Drums");
    check(R[(size_t)d].open && R.size() == 7 && R[(size_t)d + 1].name == "Loops" && R[(size_t)d + 2].name == "kick" && R[(size_t)d + 3].name == "snare 2" && R[(size_t)d + 4].name == "snare 10" &&
          R[(size_t)d + 2].depth == 1 && R[(size_t)d + 2].kind == FilesPage::Audio, "Drums folds open: its folder first, then its sounds, 2 before 10");
    check(R[(size_t)d + 2].info.find("WAV") != std::string::npos, "a sound says what it is: " + R[(size_t)d + 2].info);
  }
  const int played = a.arr()->engine().previewsPlayed;
  a.click(a.at(a.row("kick")));
  check(P->selected() == a.row("kick") && a.arr()->engine().previewsPlayed == played + 1, "one click on a sound plays it");
  {  // the sound that is heard shows a turning cassette (Ilja, 25 Dec 2026)
    song::Engine& e = a.arr()->engine();
    check(P->heardPath().empty(), "no sound is heard: no cassette");
    e.testSounds = true;
    a.click(a.at(a.row("snare 2")));
    a.settle(0.2);
    const double t0 = P->heardTurned();
    a.png("02-heard-a.png");
    a.settle(0.5);
    check(P->heardPath().find("snare 2") != std::string::npos && P->heardTurned() > t0 + 0.3, "a sound that is heard: its cassette turns");
    a.png("02-heard-b.png");
    ui::Tween::instant = true;
    const double t1 = P->heardTurned();
    a.settle(0.3);
    check(!P->heardPath().empty() && P->heardTurned() == t1, "Fewer animations: the cassette stands");
    ui::Tween::instant = false;
    e.testSounds = false;
    a.settle(0.3);
    check(P->heardPath().empty(), "the sound is over: its picture is back");
    a.click(a.at(a.row("kick")));
  }
  a.png("02-folder-open.png");

  // ---- a sound onto a track
  const int n0 = (int)a.song()->tracks.size();
  std::string mark = a.drag(a.row("kick"), a.spot(2, 0.5f, 8), "03-drag-sound.png");
  check(mark.find("kick") != std::string::npos && mark.find("on Takes") != std::string::npos, "dragged over the audio track, the mark says where: " + mark);
  check((int)a.song()->tracks.size() == n0 && a.song()->tracks[2].clips.size() == 1 && std::fabs(a.song()->tracks[2].clips[0].start - 8) < 1e-6 && !a.song()->tracks[2].clips[0].buf.empty(),
        "let go: the sound is a clip on Takes at bar 3");
  mark = a.drag(a.row("snare 2"), a.spot(0, 0.5f, 4));
  check((int)a.song()->tracks.size() == n0 + 1 && a.song()->tracks[1].name == "snare 2" && a.song()->tracks[1].kind == "audio" && a.song()->tracks[1].clips.size() == 1 &&
        std::fabs(a.song()->tracks[1].clips[0].start - 4) < 1e-6, "on an instrument track it gets an audio track of its own right under it: " + a.names() + " (" + mark + ")");
  check(a.song()->undo() && (int)a.song()->tracks.size() == n0, "one undo takes it away again");
  a.arr()->edited(true);
  a.settle();
  {  // dropped on the Browser itself: nothing
    const SkRect b = a.B()->winRect();
    mark = a.drag(a.row("kick"), {b.right() - 60, b.bottom() - 30});
    check((int)a.song()->tracks.size() == n0 && a.song()->tracks[2].clips.size() == 1 && mark == "kick", "let go over the Browser: nothing happens");
  }
  a.arr()->selectTrack(2);
  a.click(a.at(a.row("snare 10")), 0, 2);
  check(a.song()->tracks[2].clips.size() == 2, "a double-click adds the sound to the selected track at the playhead");

  // ---- a song folds open into its tracks
  a.fold("Drums");
  a.fold("Songs");
  check(a.row("Night Drive", FilesPage::Song) >= 0, "the folder with songs shows the song");
  a.fold("Night Drive");
  {
    const auto R = P->rows();
    const int s = a.row("Night Drive");
    std::string t;
    for (size_t i = (size_t)s + 1; i < R.size() && R[i].kind == FilesPage::Track; ++i) t += R[i].name + "/" + std::to_string(R[i].depth - R[(size_t)s].depth) + " ";
    if (t != "Bass/1 Drums/1 Kick/2 Hats/2 Vox/1 Space/1 ") for (auto& r : R) std::printf("     %d %d %s | %s\n", r.kind, r.depth, r.name.c_str(), r.info.c_str());
    check(t == "Bass/1 Drums/1 Kick/2 Hats/2 Vox/1 Space/1 ", "the song folds open into its tracks, the group's tracks under the group: " + t);
    check(R[(size_t)s].info.find("100 BPM") != std::string::npos && R[(size_t)s].info.find("6 tracks") != std::string::npos, "the song says its tempo and tracks: " + R[(size_t)s].info);
    const auto& b = R[(size_t)a.row("Bass")];
    check(b.info.find("2 clips") != std::string::npos && b.info.find("2 effects") != std::string::npos, "a track says its instrument, clips and effects: " + b.info);
  }
  a.png("04-song-open.png");

  // ---- a track into the open song
  const std::string before = a.names();
  mark = a.drag(a.row("Bass", FilesPage::Track), a.spot(1, 0.1f, 6), "05-drag-track.png");
  check(mark.find("Bass") != std::string::npos && mark.find("from Night Drive") != std::string::npos, "dragged over the tracks, the mark says what comes: " + mark);
  check(a.names() == "Lead, Bass, Pad, Takes, Space", "let go between Lead and Pad: Bass stands there: " + a.names());
  {
    const song::Track& t = a.song()->tracks[1];
    const Value v = a.track(1);
    check(t.clips.size() == 2 && t.clips[0].notes.size() == 3 && t.fx.size() == 2 && std::fabs(t.vol - 0.6) < 1e-6 && text(v.get("inst").get("preset")) == "sub",
          "with its instrument, both effects, its level and its clips with their notes");
    check(text(v.get("id")) != "b1" && text(v.get("clips").at(0).get("id")) != "c1", "under new ids");
    check(v.get("sends").get("rh").tag() == Value::Num && std::fabs(v.get("sends").get("rh").num() - 0.5) < 1e-6 && v.get("sends").size() == 1, "its send goes to this song's return of the same name");
    check(a.arr()->selTrack == 1, "and it is the selected track");
  }
  a.png("06-track-came.png");
  check(a.song()->undo() && a.names() == before, "one undo takes the track away again");
  a.arr()->edited(true);
  a.settle();

  // ---- a group with its tracks, with audio, at another tempo
  mark = a.drag(a.row("Drums", FilesPage::Track), a.spot(2, 0.9f, 6));
  check(mark.find("Drums + 2 tracks") != std::string::npos, "a group says how many come with it: " + mark);
  check(a.names() == "Lead, Pad, Takes, Drums, Kick, Hats, Space", "the group comes with its tracks, in front of the returns: " + a.names());
  {
    const auto& T = a.song()->tracks;
    check(T[3].kind == "group" && T[4].grp == T[3].id && T[5].grp == T[3].id && T[3].grp.empty(), "the tracks are in the group that came");
    check(T[5].clips.size() == 1 && !T[5].clips[0].buf.empty() && !a.song()->wavPath(T[5].clips[0].buf).empty(), "the recording came into this song");
    check(std::fabs(T[5].clips[0].len - 4) < 0.01 && std::fabs(T[5].clips[0].start - 4) < 1e-6, "its two seconds were 3.33 beats at 100 BPM and are 4 beats at 120: " + std::to_string(T[5].clips[0].len) + " beats");
    check(T[4].clips.size() == 1 && T[4].clips[0].notes.size() == 4 && std::fabs(T[4].clips[0].len - 4) < 1e-6, "notes keep their beats");
  }
  a.png("07-group-came.png");
  // into a group: between its tracks
  mark = a.drag(a.row("Vox", FilesPage::Track), a.spot(4, 0.9f, 6));
  check(mark.find("into Drums") != std::string::npos && a.song()->tracks[5].name == "Vox" && a.song()->tracks[5].grp == a.song()->tracks[3].id, "between the tracks of a group a track joins it: " + a.names() + " (" + mark + ")");
  check(a.track(5).get("sends").get("rh").tag() == Value::Num, "and Vox sends to Space here too");
  a.song()->undo();
  a.arr()->edited(true);
  a.settle();

  // ---- the whole song, by its menu and by a double-click on a track
  a.click(a.at(a.row("Night Drive")), 1);
  check(a.find("Add all its tracks to this song") != nullptr && a.find("Open this song") != nullptr, "a song's menu: add all its tracks, open it");
  a.png("08-song-menu.png");
  a.pick("Add all its tracks to this song");
  {
    const auto& T = a.song()->tracks;
    int returns = 0;
    for (auto& t : T) returns += t.kind == "return";
    check(T.size() == 13 && returns == 2 && T.back().kind == "return" && T[T.size() - 2].kind == "return", "all six tracks came, its return stands with the returns: " + a.names());
  }
  a.song()->undo();
  a.arr()->edited(true);
  a.settle();
  a.arr()->selectTrack(0);
  a.click(a.at(a.row("Kick", FilesPage::Track)), 0, 2);
  check(a.song()->tracks[1].name == "Kick" && a.song()->tracks[1].grp.empty(), "a double-click on a track adds it under the selected track, without its group: " + a.names());

  // ---- the samples of the library are dragged the same way, out of the Samples tab
  a.app->samples()->lib.addFolder((disk / "Vocals").string());
  a.press("Samples");
  a.settle(0.5);
  if (smp::FolderTree* t = a.samples() ? a.samples()->tree() : nullptr; t && t->rowOf("aah") >= 0) {
    const SkRect r = t->rowRect(t->rowOf("aah"));
    const size_t was = a.song()->tracks.size();
    mark = a.dragFrom({r.left() + 120, r.centerY()}, a.spot(0, 0.5f, 12), "11-drag-sample.png");
    check(mark.find("under Lead") != std::string::npos && a.song()->tracks.size() == was + 1 && a.song()->tracks[1].name == "aah" && a.song()->tracks[1].clips.size() == 1,
          "a sample out of the Samples tab lands where it is dragged to: " + mark);
    a.song()->undo();
    a.arr()->edited(true);
    a.settle();
  } else check(false, "the Samples tab shows the sample");
  a.press("Files");
  a.read();

  // ---- search, the way up, pins, what is kept
  P->setQuery("loop");
  a.read();
  {
    const int r = a.row("top loop");
    check(r >= 0 && P->rows()[(size_t)r].info.find("Loops") != std::string::npos, "search finds a sound deep inside the place and says its folder");
    bool hat = false;
    for (auto& x : P->rows()) hat = hat || x.name == "kick";
    check(!hat, "and nothing else");
  }
  a.png("09-search.png");
  P->setQuery("");
  a.read();
  P->showPlace((disk / "Drums" / "Loops").string());
  a.read();
  check(a.row("top loop") >= 0, "a folder deeper down as the place");
  check(a.press("Up") && P->place() == (disk / "Drums").string(), "Up goes to the folder it lies in");
  a.read();
  // ---- Search in the browser (Cmd/Ctrl+F) goes to the box that is in view
  a.app->frame().cmds.run("browser.search");
  a.settle();
  check(a.app->ui().focused() == P->searchField() && a.B()->searchField() == P->searchField(), "Search in the browser types into the Files tab's own search box");
  a.press("Samples");
  a.settle();
  a.app->frame().cmds.run("browser.search");
  a.settle();
  check(a.app->ui().focused() == a.B()->searchField() && a.B()->searchField() != P->searchField() && !a.B()->searchField()->hidden() && a.B()->searchField()->window(),
        "and under Samples into that tab's search box");
  a.press("Instruments");
  a.settle();
  a.app->frame().cmds.run("browser.search");
  a.settle();
  check(a.app->ui().focused() == a.B()->searchField() && a.in(a.B(), a.B()->searchField()->describe()) == a.B()->searchField(), "under Instruments into the Browser's own");
  a.press("Files");
  a.read();
  {  // ---- one folder written in two ways (a link, /tmp and /private/tmp on a Mac) is one place
    std::error_code ec;
    fs::create_directory_symlink(disk / "Songs", disk / "Link", ec);
    if (!ec) {
      a.app->frame().session.addRecent((disk / "Link" / "Night Drive.421").string());
      a.app->frame().session.addRecent((disk / "Songs" / "Night Drive.421").string());
      a.press("Samples");
      a.press("Files");
      a.read();
      int n = 0;
      for (auto& p : P->places()) n += p.group == 0 && (p.name == "Songs" || p.name == "Link");
      check(n == 1, "the same songs folder under two names stands once in the places (" + std::to_string(n) + ")");
      fs::remove(disk / "Link", ec);
    }
  }
  P->pin((disk / "Vocals").string());
  a.settle();
  bool pinned = false;
  for (auto& p : P->places()) pinned = pinned || (p.group == 2 && p.name == "Vocals");
  check(pinned && a.app->frame().prefs.text("browser.files").find("Vocals") != std::string::npos, "a pinned folder is in the places and is kept");
  a.png("10-pinned.png");
  a.app->frame().prefs.save();
}
}  // namespace

// the other views of the Browser show the same folders, songs and sounds
void views(App& a) {
  using dev::BrowseView;
  auto* P = a.page();
  auto* B = a.B();
  a.press("Files");
  P->showPlace((fs::path(a.out) / "disk" / "Drums").string());
  a.read();
  a.press("List");
  a.settle();
  check(!P->head()->hidden() && P->head()->columns().slots(900).size() == 4, "List: name, kind, size and when it was changed");
  a.click(a.at(a.row("kick")));
  a.read();
  a.settle();
  const auto& F = P->pane()->shown();
  bool length = false;
  for (auto& f : F.facts) length |= f.first == "Length" && !f.second.empty();
  check(F.has && F.it.name == "kick" && F.hear && length, "the preview shows the sound, and how long it is");
  a.png("20-list.png");
  auto head = [&](int col) { const SkRect w = P->head()->winRect(), r = P->head()->name(col); a.click({w.left() + r.centerX(), w.top() + r.centerY()}); };
  auto order = [&] { std::string s; for (auto& r : P->rows()) if (!r.depth) s += r.name + " "; return s; };
  const std::string usual = order();
  head(0);
  check(order() != usual && P->rows()[0].kind == FilesPage::Folder, "a click on Name turns it round, folders stay first: " + order());
  head(0);
  check(order() == usual, "and back again");
  a.press("Columns");
  P->showPlace(fs::path(a.out).string());
  a.read();
  a.settle();
  auto* C = P->columns();
  check(!C->hidden() && C->openPath({"disk"}), "Columns: the folder");
  a.read();
  a.settle();
  check(C->levels() == 2 && C->openPath({"disk", "Songs"}), "what is in it stands beside it");
  a.read();
  a.settle();
  check(C->openPath({"disk", "Songs", "Night Drive"}), "and a song in that");
  a.read();
  a.settle();
  check(C->levels() == 4 && C->nodes(3).size() == 3 + 1, "the song shows its tracks: " + std::to_string(C->levels() == 4 ? C->nodes(3).size() : 0));
  a.png("21-columns.png");
  { const SkRect w = C->winRect(), r = C->row(3, 0); a.click({w.left() + r.left() + 60, w.top() + r.centerY()}); }
  check(P->pane()->shown().it.name == C->nodes(3)[0].name, "a click on a track shows it in the preview: " + P->pane()->shown().it.name);
  const int n0 = (int)a.song()->tracks.size();
  { const SkRect w = C->winRect(), r = C->row(3, 0); const SkPoint p{w.left() + r.left() + 60, w.top() + r.centerY()}; a.click(p, 0, 2); }
  a.read();
  check((int)a.song()->tracks.size() == n0 + 1, "a double-click brings the track into the song");
  a.press("Pictures");
  P->showPlace((fs::path(a.out) / "disk" / "Drums").string());
  a.read();
  a.settle();
  auto* L = P->cards();
  check(L->sections().size() == 2 && L->sections()[0].name == "Folders" && L->sections()[1].name == "Sounds", "Pictures: folders and sounds as cards");
  a.settle();
  a.read();
  a.settle();
  a.png("22-pictures.png");
  auto card = [&](int i) { const SkRect w = L->winRect(), r = L->row(i); return SkPoint{w.left() + r.centerX(), w.top() + r.centerY()}; };
  a.click(card(0), 0, 2);
  a.read();
  check(P->place().find("Loops") != std::string::npos, "a double-click goes into the folder: " + P->place());
  { KeyEvent k; k.key = Key::Up; k.mods = kPrimary; k.down = true; a.app->key(k); }
  a.read();
  check(P->place().find("Loops") == std::string::npos, "Cmd/Ctrl and up goes out of it");
  a.press("Gallery");
  P->showPlace((fs::path(a.out) / "disk" / "Songs").string());
  a.read();
  a.settle();
  a.read();
  a.settle();
  check(P->pane()->shown().has && L->selected() == 0, "Gallery: the first one large: " + P->pane()->shown().it.name);
  a.png("23-gallery.png");
  B->setView(BrowseView::Overview);
  a.settle();
  check(!P->head()->hidden(), "the Overview is the List here");
  {  // the places at the left: the line beside them is dragged too
    check(P->pane()->winRect().width() > 200, "the preview is as wide as ever after the Gallery: " + std::to_string((int)P->pane()->winRect().width()));
    const float was = P->placesSize();
    a.pull(a.middle(P->splitGrip()->winRect()), 60, 0);
    check(std::fabs(P->placesSize() - was - 60) < 2, "the places get wider: " + std::to_string((int)P->placesSize()));
    a.png("24-places-wider.png");
    a.click(a.middle(P->splitGrip()->winRect()), 0, 2);
    check(std::fabs(P->placesSize() - was) < 1, "a double-click: as wide as they were");
  }
  P->showPlace((fs::path(a.out) / "disk" / "Drums").string());  // where the next start finds it
  a.read();
}

// Files in the panel beside the song: every view in 312 points
void panel(App& a) {
  using dev::BrowseView;
  a.app->devicesDock()->setBrowserAt(dev::BrowserAt::Left);
  a.settle();
  auto* P = a.page();
  auto* B = a.B();
  a.press("Files");
  auto show = [&](const char* folder) { P->showPlace((fs::path(a.out) / "disk" / folder).string()); a.read(); a.settle(); };
  auto fits = [&](ui::View* v) { const SkRect p = B->winRect(), r = v->winRect(); return !v->hidden() && r.left() >= p.left() - 1 && r.right() <= p.right() + 1 && r.height() > 100; };
  B->setView(BrowseView::List);
  show("Drums");
  check(B->slim() && P->head()->columns().slots(P->head()->bounds().width()).size() < 4 && a.row("kick") >= 0, "panel, List: fewer columns");
  a.png("30-panel-list.png");
  B->setView(BrowseView::Columns);
  show("");
  auto* C = P->columns();
  check(fits(C) && C->openPath({"Songs"}), "panel, Columns: into a folder");
  a.read();
  a.settle();
  a.png("31-panel-columns.png");
  C->goBack();
  a.settle();
  check(fits(C) && C->levels() >= 1, "and back");
  B->setView(BrowseView::Pictures);
  show("Drums");
  check(fits(P->cards()) && P->cards()->sections().size() == 2, "panel, Pictures: folders and sounds");
  a.png("32-panel-pictures.png");
  B->setView(BrowseView::Gallery);
  show("Songs");
  a.read();
  a.settle();
  check(P->pane()->shown().has && !P->pane()->hidden() && P->pane()->winRect().right() <= B->winRect().right() + 1, "panel, Gallery: the first one large");
  a.png("33-panel-gallery.png");
  B->setView(BrowseView::Overview);
  a.app->devicesDock()->setBrowserAt(dev::BrowserAt::Window);
  a.settle();
  show("Drums");  // where the next start finds it
}

// ---- the narrow panel beside the song: a folder is chosen, its tree shows, and the two parts of the Files tab are resized and folded
void narrow(const std::string& out, const std::string& theirs) {
  const fs::path disk = fs::absolute(fs::path(out) / "disk");
  const std::string own = out + "/narrow";  // settings of its own: the other parts left the wide Browser open
  fs::remove_all(own);
  fs::create_directories(own + "/state");
  for (const char* d : {"Pack/Drums/Kicks", "Pack/Drums/Snares", "Pack/Loops", "Pack/Empty", "Pack 2"}) fs::create_directories(disk / d);
  for (int i = 1; i <= 12; ++i) wav(disk / "Pack" / "Drums" / "Kicks" / ("kick " + std::to_string(i) + ".wav"), 50 + i, 0.2);
  for (int i = 1; i <= 3; ++i) wav(disk / "Pack" / "Drums" / "Snares" / ("snare " + std::to_string(i) + ".wav"), 180 + i, 0.2);
  wav(disk / "Pack" / "Loops" / "groove.wav", 400, 1);
  wav(disk / "Pack" / "one shot.wav", 700, 0.2);
  wav(disk / "Pack 2" / "other.wav", 500, 0.2);
  const std::string pack = (disk / "Pack").string();
  auto shot = [&](App& a, const std::string& n) {  // the panel alone
    const SkRect r = a.B()->winRect();
    SkPixmap pm, part;
    if (a.surf->peekPixels(&pm) && pm.extractSubset(&part, SkIRect::MakeLTRB((int)r.left() * 2, (int)r.top() * 2, (int)(r.right() + 60) * 2, (int)r.bottom() * 2))) {
      SkFILEWStream f((out + "/" + n).c_str());
      SkPngEncoder::Encode(&f, part, {});
    }
  };
  {
    App a(own, theirs, false);
    a.app->devicesDock()->openBrowser(true);
    a.settle();
    // ---- Samples: + Folder
    a.B()->showTab(dev::BrowserDrawer::Samples);
    a.settle();
    smp::SampleBrowser* S = a.samples();
    check(S && a.B()->winRect().width() < 330, "the Browser is the narrow panel: " + std::to_string((int)a.B()->winRect().width()));
    if (!S) return;
    auto& lib = a.app->samples()->lib;
    lib.addFolder((disk / "Vocals").string());
    S->refresh();
    a.settle();
    const size_t had = lib.folders().size();
    a.press("+ Folder");
    check(a.host.asked == 1 && lib.folders().size() == had, "+ Folder asks for a folder; cancelled, nothing is added");
    S->setQuery("aah");
    a.settle();
    check(!S->treeMode() && S->shownPaths().size() == 1, "a search shows what it found, as a list");
    a.host.pick = pack;
    a.press("+ Folder");
    a.settle(0.5);
    smp::FolderTree* T = S->tree();
    auto names = [&] { std::string s; for (int i = 0; i < T->count(); ++i) { const auto r = T->row(i); s += std::string((size_t)r.depth, '>') + r.name + (r.folder ? (r.open ? "- " : "+ ") : " "); } return s; };
    check(S->treeMode() && a.host.asked == 2 && lib.folders().size() == had + 1, "the picked folder is in the library, and the search is out of the way");
    check(names().find("Pack- >Drums+ >Loops+ >one shot ") != std::string::npos, "it stands open: its folders, then its sounds: " + names());
    const SkRect view = T->parent()->parent()->winRect();
    int at = T->rowOf("Pack");
    check(at >= 0 && view.contains(T->rowRect(at)) && T->selected() == pack, "and is in sight");
    check(T->row(at).count == 17 && !T->hidden(), "it says how many sounds are in it: " + std::to_string(T->row(at).count));
    shot(a, "31-samples-tree.png");
    a.click(T->foldAt(T->rowOf("Drums")));
    a.click(T->foldAt(T->rowOf("Kicks")));
    {
      std::string s;
      for (int i = T->rowOf("Kicks"); i < T->count() && i < T->rowOf("Kicks") + 4; ++i) s += T->row(i).name + "/" + std::to_string(T->row(i).depth) + " ";
      check(s == "Kicks/2 kick 1/3 kick 2/3 kick 3/3 ", "folders fold open down to the sounds: " + s);
    }
    lib.listenNow();
    a.settle(1);
    shot(a, "32-samples-tree-open.png");
    const int played = a.arr()->engine().previewsPlayed;
    a.click(a.middle(T->rowRect(T->rowOf("kick 2"))), 0, 2);
    check(S->selection().find("kick 2") != std::string::npos && a.arr()->engine().previewsPlayed == played + 1, "a double-click on a sound plays it");
    { const SkRect r = T->rowRect(T->rowOf("kick 3")); a.click({r.left() + 3 * 16 + 14, r.centerY()}); }
    smp::Sample s3;
    check(lib.get((disk / "Pack" / "Drums" / "Kicks" / "kick 3.wav").string(), &s3) && s3.fav, "its star makes it a favourite");
    a.settle(1);
    check(T->rowOf("kick 3") >= 0 && T->row(T->rowOf("Kicks")).open, "and the tree stays as it was");
    { KeyEvent k; k.down = true; k.key = Key::Left; a.app->key(k); a.settle(); check(T->selected().size() > 5 && T->selected().substr(T->selected().size() - 5) == "Kicks", "the left arrow goes to the folder it lies in: " + T->selected()); a.app->key(k); a.settle(); }
    check(!T->row(T->rowOf("Kicks")).open, "and folds it");
    // a folder with a name that begins like another one
    a.host.pick = (disk / "Pack 2").string();
    a.app->frame().cmds.run("smp.addFolder");
    a.settle(0.5);
    check(T->rowOf("Pack 2") >= 0 && T->row(T->rowOf("Pack 2")).count == 1 && T->row(T->rowOf("Pack")).count == 17 && T->selected() == a.host.pick, "Add a sample folder in the menu shows it here too: " + names());
    lib.removeFolder(a.host.pick);
    a.settle(1);
    S->refresh();
    a.settle();
    check(T->rowOf("Pack 2") < 0 && T->rowOf("Pack") >= 0, "a folder that leaves the library leaves the tree");
    // ---- the same tree as Columns
    dev::BrowseLook l;
    l.view = dev::BrowseView::Columns;
    S->setLook(l);
    a.settle();
    check(S->columns()->openPath({"Pack", "Drums", "Snares"}) && S->columns()->levels() == 4 && S->columns()->nodes(3).size() == 3, "Columns shows the same folders, one in the other");
    S->setLook(dev::BrowseLook());
    a.settle();

    // ---- Files: the two parts
    a.B()->showTab(dev::BrowserDrawer::Files);
    a.settle();
    a.read();
    FilesPage* P = a.page();
    P->showPlace("recent");
    a.settle();
    const float usual = P->placesSize();
    shot(a, "33-files-usual.png");
    a.host.pick = pack;
    const int asked = a.host.asked;
    const SkRect add = P->placeRect("Add a folder\xE2\x80\xA6");
    ui::ScrollView* scroller = P->placesScroll();
    scroller->scrollTo(add.centerY() - scroller->winRect().top() - 60);
    a.settle();
    a.click(a.middle(P->placeRect("Add a folder\xE2\x80\xA6")));
    a.read();
    check(a.host.asked == asked + 1 && P->place() == pack && a.row("Drums", FilesPage::Folder) >= 0 && a.row("one shot") >= 0, "Add a folder in the places: chosen, pinned and open, with its folders");
    check(scroller->winRect().contains(P->placeRect("Pack")), "and its line among the places is in sight");
    a.fold("Drums");
    shot(a, "34-files-added.png");
    auto grip = [&] { return a.middle(P->splitGrip()->winRect()); };
    a.pull(grip(), 0, 140);
    check(std::fabs(P->placesSize() - usual - 140) < 2, "the line between them is dragged down: " + std::to_string((int)usual) + " to " + std::to_string((int)P->placesSize()));
    check(P->placeRect("Pack").top() > scroller->winRect().top() && P->placeRect("Vocals").bottom() + 40 > scroller->winRect().bottom(), "and are never scrolled past their end");
    shot(a, "35-files-taller.png");
    a.pull(grip(), 0, -900);
    const float least = P->placesSize();
    check(least > 40 + dev::PartHead::kH && least < 70 + dev::PartHead::kH, "the places keep a row or two: " + std::to_string((int)least));
    a.pull(grip(), 0, 1500);
    check(P->rowRect(0).top() + 60 < P->winRect().bottom(), "and so does the list");
    a.click(grip(), 0, 2);
    check(std::fabs(P->placesSize() - usual) < 1, "a double-click gives the usual back");
    a.pull(grip(), 0, 60);
    const float mine = P->placesSize();
    // ---- folding
    const SkRect all = P->winRect();
    a.click(a.middle(P->foldHead(true)->winRect()));
    check(P->folded() == FilesPage::NoPlaces && P->rowRect(0).top() < all.top() + 170, "Places folds to its heading, the list gets the room");
    shot(a, "36-files-places-folded.png");
    a.click(a.middle(P->foldHead(false)->winRect()));
    check(P->folded() == FilesPage::NoList && P->placesSize() > usual + 200 && P->foldHead(false)->winRect().bottom() < all.bottom(), "Name folds the list, the places come back and get the room: " + std::to_string((int)P->placesSize()));
    shot(a, "37-files-list-folded.png");
    a.click(a.middle(P->foldHead(false)->winRect()));
    check(P->folded() == FilesPage::Both && std::fabs(P->placesSize() - mine) < 1, "a click again opens it, as high as it was");
    a.click(a.middle(P->foldHead(false)->winRect()));
    scroller->scrollTo(0);
    a.settle();
    a.click(a.middle(P->placeRect("Recent songs")));
    check(P->folded() == FilesPage::Both && P->place() == "recent", "a click on a place opens the list again");
    P->showPlace(pack);
    a.click(a.middle(P->foldHead(true)->winRect()));
    a.app->frame().prefs.save();
    check(a.app->frame().prefs.text("browser.files").find("\"fold\"") != std::string::npos, "both are kept: " + a.app->frame().prefs.text("browser.files"));
    a.settle(0.3);
    const int painted = a.app->needsFrame(a.now + 0.001);
    check(!painted, "nothing moves while nothing is done");
  }
  App b(own, theirs, false);  // the next start
  b.app->devicesDock()->openBrowser(true);
  b.settle();
  b.B()->showTab(dev::BrowserDrawer::Files);
  b.settle();
  b.read();
  FilesPage* P = b.page();
  check(P->folded() == FilesPage::NoPlaces && P->place() == pack, "after a restart the places are still folded");
  b.click(b.middle(P->foldHead(true)->winRect()));
  check(std::fabs(P->placesSize() - 210 - dev::PartHead::kH) < 2, "and as high as they were made: " + std::to_string((int)P->placesSize()));
  P->unpin(pack);
}

// the look of the Browser (docs/native-ui/design-language.md) on Files and Samples: heads, path, badges, the solid row
void look(const std::string& out, const std::string& theirs) {
  const std::string own = out + "/look", pics = gTheme.empty() ? "" : gTheme + "-";
  fs::remove_all(own);
  fs::create_directories(own + "/state");
  const fs::path disk = fs::absolute(fs::path(out) / "disk");
  const std::string pack = (disk / "Pack").string();
  App a(own, theirs, false);
  auto shot = [&](const std::string& n) {
    a.settle();
    const bool wide = a.app->devicesDock()->browserFloats();
    const SkRect r = a.B()->winRect();
    const float more = wide ? 10 : 60, up = wide ? 10 : 0;
    SkPixmap pm, part;
    SkIRect i = SkIRect::MakeLTRB((int)(r.left() - more) * 2, (int)(r.top() - up) * 2, (int)(r.right() + more) * 2, (int)(r.bottom() + up) * 2);
    if (!i.intersect(SkIRect::MakeWH(a.W * 2, a.H * 2)) || !a.surf->peekPixels(&pm) || !pm.extractSubset(&part, i)) return;
    SkFILEWStream f((out + "/look-" + pics + n + ".png").c_str());
    SkPngEncoder::Encode(&f, part, {});
  };
  auto px = [&](float x, float y) { SkPixmap pm; a.surf->peekPixels(&pm); return pm.getColor((int)(x * 2), (int)(y * 2)); };
  auto like = [](SkColor p, SkColor q) { return std::abs((int)SkColorGetR(p) - (int)SkColorGetR(q)) + std::abs((int)SkColorGetG(p) - (int)SkColorGetG(q)) + std::abs((int)SkColorGetB(p) - (int)SkColorGetB(q)) < 8; };
  auto away = [&] { a.app->pointer({PointerEvent::Move, 1200, 300}); a.settle(); };
  using dev::BrowseView;
  a.app->devicesDock()->setBrowserPlace("left 340");
  a.app->devicesDock()->openBrowser(true);
  a.B()->showTab(dev::BrowserDrawer::Files);
  a.B()->setView(BrowseView::List);
  a.settle();
  a.read();
  FilesPage* P = a.page();
  P->pin(pack);
  P->showPlace(pack);
  a.read();
  a.fold("Drums");
  a.fold("Snares");
  const ui::Theme t = ui::pageTheme();
  const float left = a.B()->winRect().left();
  auto head = [&](bool places) { return P->foldHead(places)->parent()->winRect(); };
  a.click(a.at(a.row("snare 2")));
  away();
  const SkRect places = P->foldHead(true)->winRect(), list = head(false);
  check(like(px(places.centerX(), places.top() + 2), t.strip) && like(px(list.left() + 60, list.top() + 2), t.strip), "Files: Places and Name stand on a band");
  const SkRect r = P->rowRect(a.row("snare 2"));
  check(std::fabs(r.height() - 21) < 0.01f && like(px(left + 3, r.centerY()), t.accentFill) && like(px(r.right() - 3, r.centerY()), t.accentFill), "the chosen file is solid from edge to edge, 21 high");
  { const SkRect p = P->placeRect("Pack"); P->placesScroll()->scrollTo(400); away(); const SkRect q = P->placeRect("Pack");
    check(std::fabs(p.height() - 21) < 0.01f && like(px(left + 3, q.centerY()), t.accentFill), "so is the open place"); }
  check(P->head()->count() == 4, "Name says how many things are here: " + std::to_string(P->head()->count()));
  check(!P->pathLine()->hidden() && P->pathLine()->winRect().top() >= list.bottom() - 1 && P->pathLine()->winRect().bottom() <= P->rowRect(0).top() + 1, "the path stands between the heading and the rows");
  check(P->pathLine()->steps().back().name == "Pack" && P->pathLine()->steps()[0].name == "Computer", "from the computer down to Pack");
  shot("left-files-list");
  { const int n = (int)P->pathLine()->steps().size(); const SkRect w = P->pathLine()->winRect(), s = P->pathLine()->box(n - 2); a.click({w.left() + s.centerX(), w.top() + s.centerY()}); a.read(); }
  check(P->place() == disk.string(), "a click on a step goes there");
  P->showPlace(pack);
  a.read();
  P->placesScroll()->scrollTo(0);
  a.settle();
  check(!P->placeRect("Recent songs").isEmpty(), "the places have their groups");
  a.click({P->placeRect("Songs").left() + 60, P->placeRect("Songs").centerY()});
  check(P->placeRect("Recent songs").isEmpty() && !P->placeRect("This computer").isEmpty(), "a click on a group folds it");
  shot("left-files-group-folded");
  a.click({P->placeRect("Songs").left() + 60, P->placeRect("Songs").centerY()});
  check(!P->placeRect("Recent songs").isEmpty(), "and opens it");
  a.app->pointer({PointerEvent::Move, places.centerX(), places.bottom() + 40});
  a.settle();
  check(P->part(true)->lit() && !P->part(false)->lit(), "under the pointer: the places alone have the outline");
  a.app->pointer({PointerEvent::Move, places.centerX(), P->rowRect(0).centerY()});
  a.settle();
  check(!P->part(true)->lit() && P->part(false)->lit(), "then the list alone");
  { dev::BrowseLook l = a.B()->look(); l.panes |= dev::BrowseLook::bit(l.view); a.B()->change(l); a.settle(); a.fold("Drums"); a.fold("Drums"); a.click(a.at(a.row("one shot"))); a.read(); away(); shot("left-files-preview"); l.panes = 0; a.B()->change(l); }
  a.B()->setView(BrowseView::Columns);
  a.settle();
  a.read();
  shot("left-files-columns");
  P->columns()->openPath({"Drums"});
  a.read();
  a.read();
  shot("left-files-columns-in");
  // ---- Samples
  a.B()->showTab(dev::BrowserDrawer::Samples);
  a.B()->setView(BrowseView::List);
  a.settle();
  smp::SampleBrowser* S = a.samples();
  a.app->samples()->lib.addFolder((disk / "Vocals").string());
  a.app->samples()->lib.addFolder(pack);
  a.app->samples()->lib.listenNow();
  S->showFolder((disk / "Pack" / "Drums" / "Snares").string());
  a.settle(1);
  auto* T = S->tree();
  a.click(a.middle(T->rowRect(T->rowOf("Snares"))));
  away();
  { std::string s; for (auto& k : S->pathLine()->steps()) s += "/" + k.name; check(s == "/Samples/Pack/Drums/Snares" && !S->pathLine()->hidden(), "Samples: the path is " + s); }
  { const SkRect q = T->rowRect(T->rowOf("Snares")); check(std::fabs(q.height() - 21) < 0.01f && like(px(left + 3, q.centerY()), t.accentFill), "its chosen folder is solid, 21 high"); }
  check(S->partHead()->count() == (int)a.app->samples()->lib.size() && like(px(S->partHead()->winRect().centerX(), S->partHead()->winRect().top() + 2), t.strip), "its heading stands on a band and says " + std::to_string(S->partHead()->count()));
  shot("left-samples-tree");
  a.click(a.middle(T->rowRect(T->rowOf("snare 2"))));
  away();
  shot("left-samples-tree-sound");
  { const SkRect w = S->pathLine()->winRect(), s = S->pathLine()->box(1); a.click({w.left() + s.centerX(), w.top() + s.centerY()}); }
  check(T->selected() == pack, "a click on Pack in the path chooses it");
  a.click(a.middle(S->partHead()->winRect()));
  check(!S->partHead()->open() && T->parent()->parent()->hidden(), "its heading folds it");
  a.click(a.middle(S->partHead()->winRect()));
  a.B()->setView(BrowseView::Columns);
  a.settle();
  shot("left-samples-columns");
  a.app->devicesDock()->setBrowserAt(dev::BrowserAt::Right);
  a.B()->setView(BrowseView::List);
  a.settle();
  shot("right-samples-tree");
  a.B()->showTab(dev::BrowserDrawer::Files);
  a.settle();
  a.read();
  shot("right-files-list");
  a.app->devicesDock()->setBrowserAt(dev::BrowserAt::Window);
  a.settle();
  a.read();
  a.click(a.at(a.row("one shot")));
  away();
  shot("window-files-list");
  check(!P->foldHead(true)->winRect().isEmpty() && std::fabs(P->part(true)->winRect().top() - P->part(false)->winRect().top()) < 1, "the window: the places and the list stand beside each other, each with its heading");
  a.click(a.middle(P->foldHead(true)->winRect()));
  check(P->folded() == FilesPage::NoPlaces && P->part(true)->winRect().width() < 110, "the places fold there too");
  shot("window-files-places-folded");
  a.click(a.middle(P->foldHead(true)->winRect()));
  a.B()->setView(BrowseView::Columns);
  a.settle();
  a.read();
  shot("window-files-columns");
  a.B()->showTab(dev::BrowserDrawer::Samples);
  a.B()->setView(BrowseView::List);
  a.settle();
  shot("window-samples-tree");
}

int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  std::string out = "places-out";
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--out" && i + 1 < argc) out = argv[++i];
    else if (std::string(argv[i]) == "--theme" && i + 1 < argc) gTheme = argv[++i];  // the same checks and pictures in another theme
  }
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  whole(out);
  {
    App v(out, out + "/here.421");
    v.app->devicesDock()->openBrowser(true);
    v.settle();
    views(v);
    panel(v);
  }
  {  // the next start: the place and the pin are there again
    App b(out, out + "/here.421");
    b.app->devicesDock()->openBrowser(true);
    b.settle();
    b.press("Files");
    b.read();
    bool pinned = false;
    for (auto& p : b.page()->places()) pinned = pinned || (p.group == 2 && p.name == "Vocals");
    check(pinned && b.page()->place().find("Drums") != std::string::npos && b.row("kick") >= 0, "after a restart the Files tab is where it was, with its pin");
  }
  narrow(out, out + "/here.421");
  look(out, out + "/here.421");
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
