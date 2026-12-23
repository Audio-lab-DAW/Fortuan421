// Fortuan Native: Cortex's Train page in the whole app, with 421Thalamus on the null device and real clicks.
//   fortuan_native_train_test --out DIR      (exit 0 = every check passed)
// The training helper is this program itself (--fake-helper): it talks like tools/cortex-lab/cortex_train.py, obeys pause,
// resume and stop, and hands out models of the repository. A real one: FN_REAL_HELPER="python cortex_train.py" FN_REAL_WAV=dir.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>

#include "ai/ai.h"
#include "ai/audio.h"
#include "arrange/arrange.h"
#include "core/app_core.h"
#include "devices/catalog.h"
#include "devices/dock.h"
#include "devices/song_link.h"
#include "devices/train_box.h"
#include "files/audio.h"
#include "files/files.h"
#include "files/voice_in.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using fm::Value;
using fn::ui::View;

namespace {
const std::string kModels = std::string(FN_REPO_DIR) + "/tools/cortex-lab/models/v2/";
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

// ---- the pretend helper. A model called "quick" is done by itself, "crash" ends with an error, any other trains until stop
int fakeHelper(int argc, char** argv) {
  auto arg = [&](const std::string& k) { for (int i = 2; i + 1 < argc; ++i) if (k == argv[i]) return std::string(argv[i + 1]); return std::string(); };
  auto say = [](const std::string& l) { std::cout << l << std::endl; };
  const std::string out = arg("--out"), name = arg("--name");
  int pieces = 0;
  for (auto& e : fs::directory_iterator(arg("--input"))) pieces += e.path().extension() == ".wav";
  say("{\"t\": \"start\", \"files\": " + std::to_string(pieces) + "}");
  if (name == "crash") { std::cerr << "a line before\nout of memory" << std::endl; return 3; }
  if (name == "short") { say("{\"t\": \"error\", \"msg\": \"the recordings are too short\"}"); return 1; }
  std::mutex m;
  bool paused = false, stop = false;
  std::thread([&] {
    for (std::string l; std::getline(std::cin, l);) {
      std::lock_guard<std::mutex> g(m);
      if (l == "pause") { paused = true; say("{\"t\": \"paused\"}"); }
      if (l == "resume") { paused = false; say("{\"t\": \"resumed\"}"); }
      if (l == "stop") stop = true;
    }
    std::lock_guard<std::mutex> g(m);
    stop = true;
  }).detach();
  for (int i = 1; i <= pieces; ++i) say("{\"t\": \"label\", \"i\": " + std::to_string(i) + ", \"n\": " + std::to_string(pieces) + ", \"seconds\": 10}");
  int steps = 0;
  for (;;) {
    nap(20);
    std::lock_guard<std::mutex> g(m);
    if (stop || (name == "quick" && steps > 20)) break;
    if (paused) continue;
    ++steps;
    say("{\"t\": \"progress\", \"step\": " + std::to_string(steps) + ", \"loss\": 5.1, \"eta_s\": " + std::to_string(std::max(0, 300 - steps)) + "}");
    std::ofstream(out + "/../../steps.txt") << steps;
    if (steps == 10) {
      fs::copy_file(kModels + "brass.cortex", out + "/snapshot.cortex", fs::copy_options::overwrite_existing);
      say("{\"t\": \"snapshot\", \"path\": \"" + out + "/snapshot.cortex\", \"step\": 10}");
    }
  }
  fs::copy_file(kModels + "flute.cortex", out + "/model.cortex", fs::copy_options::overwrite_existing);
  fs::copy_file(kModels + "flute.perf.cortex", out + "/model.perf.cortex", fs::copy_options::overwrite_existing);
  say("{\"t\": \"done\", \"path\": \"" + out + "/model.cortex\", \"performer\": \"" + out + "/model.perf.cortex\", \"steps\": 9, \"seconds\": 1, \"stopped\": true}");
  std::cout.flush();
  std::_Exit(0);
}

struct TestHost : Host {
  std::string dir;
  std::vector<std::string> pick;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  std::atomic<bool> ready{false};
  void requestFrame() override {}
  void wakeFromThread() override { ready = true; }
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done(pick); }
  void saveFileDialog(const std::string&, std::function<void(std::string)> done) override { done(""); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
Value parse(const std::string& t) { Value v; std::string e; if (!fm::json::read(t, v, e)) std::printf("json: %s\n", e.c_str()); return v; }

// a tone with overtones that changes its note every second, `gap` seconds of silence at the end
void recording(const std::string& path, double secs, double gap = 0) {
  files::Pcm p;
  p.sr = 44100;
  p.L.assign((size_t)((secs + gap) * p.sr), 0.f);
  double ph = 0;
  for (size_t i = 0; i < (size_t)(secs * p.sr); ++i) {
    const double t = i / p.sr, in = t - std::floor(t);
    ph += 220 * std::pow(2, ((int)t * 5 % 12) / 12.0) / p.sr;
    for (int k = 1; k < 8; ++k) p.L[i] += (float)(.2 / k * std::sin(6.283185307 * k * ph) * std::min(1.0, in * 20) * std::min(1.0, (1 - in) * 10));
  }
  std::string err;
  files::WriteOpts o;
  o.bits = 16;
  if (!files::writeAudio(path, p, o, err)) std::printf("%s\n", err.c_str());
}

// a zip with one program in it, stored as it is
std::string zipOf(const std::string& name, const std::string& d) {
  uint32_t crc = ~0u;
  for (unsigned char c : d) { crc ^= c; for (int k = 0; k < 8; ++k) crc = crc >> 1 ^ (crc & 1 ? 0xedb88320u : 0); }
  crc = ~crc;
  auto n = [](uint32_t v, int b) { std::string s; for (int i = 0; i < b; ++i) s += (char)(v >> (8 * i)); return s; };
  const std::string part = n(0, 2) + n(0, 2) + n(0, 2) + n(0x5a21, 2) + n(crc, 4) + n((uint32_t)d.size(), 4) + n((uint32_t)d.size(), 4) + n((uint32_t)name.size(), 2) + n(0, 2);
  const std::string local = "PK\x03\x04" + n(20, 2) + part + name + d;
  const std::string cen = std::string("PK\x01\x02") + n(3 << 8 | 20, 2) + n(20, 2) + part + n(0, 2) + n(0, 2) + n(0, 2) + n(0100755u << 16, 4) + n(0, 4) + name;
  return local + cen + "PK\x05\x06" + n(0, 4) + n(1, 2) + n(1, 2) + n((uint32_t)cen.size(), 4) + n((uint32_t)local.size(), 4) + n(0, 2);
}

struct FakeHttp : ai::Http {
  std::string zip, sum, plat;
  bool offline = false;
  int downloads = 0;
  ai::HttpResponse send(const ai::HttpRequest& r) override {
    ai::HttpResponse a;
    if (offline) { a.err = "offline"; return a; }
    a.status = 200;
    const std::string z = "cortex-train-" + plat + ".zip";
    if (has(r.url, "/releases/tags/")) a.body = "{\"assets\":[{\"name\":\"" + z + "\",\"browser_download_url\":\"http://x/zip\"},{\"name\":\"" + z + ".sha256\",\"browser_download_url\":\"http://x/sum\"}]}";
    else if (r.url == "http://x/sum") a.body = sum + "  " + z + "\n";
    else { ++downloads; a.body = zip; }
    return a;
  }
};
}  // namespace

int main(int argc, char** argv) {
  if (argc > 1 && std::string(argv[1]) == "--fake-helper") return fakeHelper(argc, argv);
  std::string out = "train-out";
  for (int i = 1; i + 1 < argc; i += 2) if (std::string(argv[i]) == "--out") out = argv[i + 1];
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  auto text = [](const fs::path& p) { auto u = p.generic_u8string(); return std::string(u.begin(), u.end()); };
  out = text(fs::absolute(out));
  const std::string self = text(fs::absolute(argv[0]));
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  recording(out + "/state/Cello.wav", 25, 12);
  recording(out + "/state/Second take.wav", 8);
  recording(out + "/state/Tiny.wav", 1);

  {  // ---- base64, and what a model's name may be
    std::string b;
    for (int i = 0; i < 1000; ++i) b += (char)(i * 7);
    bool same = true;
    for (size_t n : {0, 1, 2, 3, 4, 999, 1000}) same = same && ai::fromBase64(ai::toBase64(b.substr(0, n))) == b.substr(0, n);
    check(same && ai::toBase64("Cortex!") == "Q29ydGV4IQ==", "base64 there and back");
    check(ai::CortexTrainer::ownId("mine-my-cello-18f") && !ai::CortexTrainer::ownId("mine-../x") && !ai::CortexTrainer::ownId("strings"), "only plain names are models of your own");
  }

  {  // ---- the helper: downloaded, checked, unpacked, kept, replaced when a newer one is there
    ai::Jobs jobs(2);
    FakeHttp http;
#if defined(_WIN32)
    http.plat = "win-x64";
    http.zip = zipOf("cortex-train/cortex-train.exe", "not a program");
#else
    http.plat = "linux-x64";
#if defined(__APPLE__)
    http.plat = "mac-arm64";
#endif
    http.zip = zipOf("cortex-train/cortex-train", "#!/bin/sh\nexec \"" + self + "\" --fake-helper \"$@\"\n");
#endif
    http.sum = ai::sha256(http.zip.data(), http.zip.size());
    const std::string dir = out + "/state/helper";
    ai::CortexTrainer t(jobs, &http, dir, http.plat);
    int made = 0;
    std::string name;
    t.made = [&](const std::string&, const ai::OwnModel& m, bool final) { made += final; name = m.name; };
    auto until = [&](const std::function<bool()>& f) { for (int i = 0; i < 1500 && !f(); ++i) { jobs.pump(); nap(10); } return f(); };
    auto train = [&](const std::string& n) { t.ask(dev::TrainAsk::Name, n); t.ask(dev::TrainAsk::Start, "", "t1"); return until([&] { return !t.live().busy; }); };
    train("quick");
    check(t.live().bad && has(t.live().line, "Add recordings"), "without recordings: " + t.live().line);
    t.add(out + "/state/Tiny.wav");
    http.offline = true;
    train("quick");
    check(t.live().bad && has(t.live().line, "offline"), "offline: " + t.live().line);
    http.offline = false;
    http.sum[0] = http.sum[0] == 'a' ? 'b' : 'a';
    train("quick");
    check(t.live().bad && has(t.live().line, "damaged") && !fs::exists(dir + "/cortex-train/current.json"), "another checksum: " + t.live().line);
    http.sum = ai::sha256(http.zip.data(), http.zip.size());
    train("quick");
    check(t.live().bad && has(t.live().line, "too short") && http.downloads == 2, "one second of playing: " + t.live().line);
    t.add(out + "/state/Second take.wav");
#if defined(_WIN32)
    train("quick");
    check(t.live().bad && has(t.live().line, "did not start"), "a helper that is no program: " + t.live().line);
#else
    train("quick");
    check(made == 1 && name == "quick" && !t.live().bad && http.downloads == 2, "the unpacked helper trains, without another download: " + t.live().line);
    train("crash");
    check(t.live().bad && has(t.live().line, "out of memory"), "a helper that crashes: " + t.live().line);
    train("short");
    check(t.live().bad && has(t.live().line, "The recordings are too short"), "an error of the helper: " + t.live().line);
    http.zip = zipOf("cortex-train/cortex-train", "#!/bin/sh\n# newer\nexec \"" + self + "\" --fake-helper \"$@\"\n");
    http.sum = ai::sha256(http.zip.data(), http.zip.size());
    train("quick");
    int folders = 0;
    for (auto& e : fs::directory_iterator(dir + "/cortex-train")) folders += e.is_directory() && e.path().filename() != "jobs";
    check(made == 2 && http.downloads == 3 && folders == 1, "a newer helper takes the old one's place");
    http.offline = true;
    train("quick");
    check(made == 3 && http.downloads == 3, "offline the helper that is there works");
    check(t.library().size() == 3 && fs::is_empty(dir + "/cortex-train/jobs"), "three models kept, nothing else left behind");
    t.ask(dev::TrainAsk::Name, "My viola (closing)");
    t.ask(dev::TrainAsk::Start, "", "t1");
    until([&] { return t.live().canHear; });
#endif
    jobs.pump();
  }
#if !defined(_WIN32)
  {
    ai::Jobs jobs(1);
    ai::CortexTrainer t(jobs, nullptr, out + "/state/helper", "linux-x64");
    ai::OwnModel m;
    check(t.library().size() == 4 && has(t.library()[0].second, "(unfinished)") && has(t.library()[0].first, "mine-my-viola-closing-") && t.fromLibrary(t.library()[0].first, m) && m.b64.size() > 1000,
          "closing the app in the middle keeps the newest version");
  }
#endif

  // ---- the page in the app
  song::useThalamus(argv[0]);
  TestHost host;
  host.dir = out + "/state";
  auto app = std::make_unique<AppCore>(host, 0, false);
  const int W = 1440, H = 900;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  const auto t0 = std::chrono::steady_clock::now();
  auto now = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
  auto until = [&](const std::function<bool()>& done, double s = 15) {
    for (const double end = now() + s; now() < end;) {
      if (host.ready.exchange(false)) app->engineReady();
      app->arrangement()->engine().poll();
      if (app->needsFrame(now())) app->draw(surf->getCanvas(), W, H, 1, now());
      app->frameDone({2.0, -1, 16});
      if (done()) return true;
      nap(6);
    }
    return done();
  };
  auto settle = [&](double s) { until([] { return false; }, s); };
  auto png = [&](const std::string& n) {
    settle(0.3);
    app->draw(surf->getCanvas(), W, H, 1, now(), true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + n + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  };
  settle(0.2);
  const std::string file = out + "/state/cortex.421";
  {
    Value t = parse("{\"id\":\"t1\",\"name\":\"Lead\",\"kind\":\"inst\",\"color\":\"#ff7ab6\",\"vol\":0.8,\"pan\":0,\"fx\":[],\"sends\":{},\"lanes\":[],"
                    "\"clips\":[{\"id\":\"c1\",\"name\":\"C\",\"start\":0,\"len\":16,\"off\":0,\"notes\":[{\"s\":0,\"l\":3,\"p\":60,\"v\":0.9}]}]}");
    t = fm::objWith(t, fm::key("inst"), dev::newInst(*dev::Catalog::get().inst("cortex")));
    song::Song s;
    s.openValue(fm::objWith(parse("{\"bpm\":120,\"master\":0}"), fm::key("tracks"), fm::makeArr({t})), "One");
    std::string err;
    check(s.save(file, err) && app->openSong(file), "a song with a Cortex opens " + err);
  }
  app->showArrangement(true);
  app->showDevices(true);
  app->arrangement()->selectTrack(0);
  settle(0.5);
  dev::DevicesDock* dock = app->devicesDock();
  if (!dock) { std::printf("FAIL no devices dock\n"); return 1; }
  auto song = [&] { return app->arrangement()->song(); };
  auto panel = [&] { return dock->chain()->panel("inst"); };
  auto box = [&]() -> dev::TrainBox* { return panel() ? panel()->trainBox() : nullptr; };
  auto click = [&](View* v) {
    if (!v) { check(false, "a button to click"); return; }
    const SkRect b = v->winRect();
    app->pointer({PointerEvent::Move, b.centerX(), b.centerY()});
    app->pointer({PointerEvent::Down, b.centerX(), b.centerY(), 0, 1, 0});
    app->pointer({PointerEvent::Up, b.centerX(), b.centerY(), 0, 1, 0});
    settle(0.15);
  };
  std::function<View*(View*, const std::string&)> named = [&](View* v, const std::string& t) -> View* {
    if (v->hidden()) return nullptr;
    if (v->describe() == t) return v;
    for (auto& k : v->children()) if (View* f = named(k.get(), t)) return f;
    return nullptr;
  };
  auto ma = [&] { return std::string(song()->value().get("tracks").at(0).get("inst").get("ma").str()); };
  auto playsFile = [&] { return std::string(parse(song()->sceneJson(48000, song()->audioDir())).get("nodes").at(0).get("inst").get("mafile").str()); };
  auto hear = [&](std::vector<float>& x) {
    song::Engine::BounceJob j;
    j.scene = song()->sceneJson(48000, song()->audioDir());
    j.out = out + "/state/r.wav";
    j.to = 3;
    bool done = false, ok = false;
    app->arrangement()->engine().bounce(j, out + "/state", [&](bool o, std::string) { done = true; ok = o; });
    until([&] { return done; });
    ai::Audio a;
    std::string err;
    if (!ok || !ai::readWav(j.out, a, err) || a.ch.empty()) return 0.0;
    x = a.ch[0];
    double q = 0;
    for (float v : x) q += v * v;
    return std::sqrt(q / std::max<size_t>(1, x.size()));
  };
  double off = 0;  // the last answer of apart()
  auto apart = [&off](const std::vector<float>& a, const std::vector<float>& b) {  // how different two renders are, 0 = the same
    double d = 0, q = 1e-12;
    for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) { d += (a[i] - b[i]) * (a[i] - b[i]); q += a[i] * a[i]; }
    return off = std::sqrt(d / q);
  };
  std::vector<float> before, during, after, again;
  check(hear(before) > 1e-4, "Cortex sounds with its own model");

  click(named(panel(), "Train"));
  check(box() && box()->winRect().height() > 60 && !box()->hidden(), "the Train tab shows its page");
  png("train-empty");
  if (!box()) return 1;
  ai::CortexTrainer& T = app->ai()->trainer;
  T.helper = {self, "--fake-helper"};
  T.helperModels = kModels;
  const SkRect b = box()->winRect();
  app->filesDropped({out + "/state/Cello.wav"}, b.centerX(), b.centerY());
  settle(0.2);
  check(box()->rows() == 1 && song()->tracks.size() == 1, "a file dropped on the page is a recording, not a new track");
  host.pick = {out + "/state/Second take.wav", out + "/state/Tiny.wav"};
  click(box()->addButton());
  check(box()->rows() == 3, "Add recordings takes files");
  std::vector<View*> crosses;
  std::function<void(View*)> xs = [&](View* v) { if (v->describe() == "\xE2\x9C\x95") crosses.push_back(v); else for (auto& k : v->children()) xs(k.get()); };
  xs(box());
  check(crosses.size() == 3, "each has its cross");
  if (crosses.size() == 3) click(crosses[2]);
  check(box()->rows() == 2 && T.live().takes[1].name == "Second take", "the cross leaves one out");
  click(box()->name());
  for (char c : std::string("My cello")) app->text({std::string(1, c)});
  settle(0.2);
  check(T.live().name == "My cello", "the name is typed: " + T.live().name);
  T.ask(dev::TrainAsk::Minutes, "5");
  T.ask(dev::TrainAsk::Like, "swell");
  png("train-ready");

  // ---- training waits for the song, and pauses for it
  app->arrangement()->play(0);
  check(until([&] { return app->arrangement()->playing(); }), "the song plays");
  click(box()->go());
  const bool waits = until([&] { return has(T.live().line, "Waits until the song stops"); });
  check(waits, "Train while the song plays: " + T.live().line);
  settle(0.4);
  auto steps = [&] { int n = 0; std::ifstream(out + "/state/cortex-train/steps.txt") >> n; return n; };
  check(steps() == 0, "nothing runs meanwhile");
  app->arrangement()->stop();
  const bool started = until([&] { return T.live().canHear; });
  check(started, "it starts when the song stops, and has a first version: " + T.live().line);
  png("train-running");
  check(box()->part() >= 0 && has(box()->line(), "minutes left"), "the page tells how long: " + box()->line());
  app->arrangement()->play(0);
  check(until([&] { return has(T.live().line, "Paused"); }), "it pauses while the song plays");
  settle(0.3);
  const int at = steps();
  settle(0.8);
  check(steps() == at && at > 0, "and does nothing at all then (" + std::to_string(at) + " steps)");
  png("train-paused");
  app->arrangement()->stop();
  check(until([&] { return steps() > at + 5; }), "it goes on by itself");

  // ---- it pauses while someone sings through Cortex, also with the song stopped; the room's own noise does not count
  auto* mic = app->fileServices().voice();
  check(mic && mic->listens(song()->tracks[0].id), "Cortex's microphone is on");
  if (mic) {
    files::RoomNoise fan, starts, held;
    int voices = 0;
    for (int i = 0; i < 300; ++i) voices += fan.voice(-40 + i % 5, 1);
    check(voices == 0, "a noisy room is not singing");
    starts.voice(-70, 1);
    for (int i = 0; i < 300; ++i) voices += starts.voice(-42, 1);
    check(voices > 0 && voices < 120 && !starts.voice(-42, 1) && starts.voice(-20, 1), "a fan that starts later counts for a while only (" + std::to_string(voices) + " s), singing over it still does");
    held.voice(-60, 1);
    voices = 0;
    for (int i = 0; i < 300; ++i) voices += held.voice(-15, 1);
    check(voices == 300, "a long loud sound counts all the time");
    mic->heard(-18);
    check(until([&] { return has(T.live().line, "Paused while you sing"); }), "it pauses while you sing: " + T.live().line);
    settle(0.3);
    const int sung = steps();
    settle(0.8);
    check(steps() == sung, "and does nothing at all then");
    app->arrangement()->play(0);
    check(until([&] { return has(T.live().line, "Paused while the song"); }), "the song takes over: " + T.live().line);
    app->arrangement()->stop();
    check(until([&] { return steps() > sung + 5; }), "some seconds after the last note it goes on by itself");
    mic->listen(song()->tracks[0].id, false);  // the null device's input is its own output: Cortex would hear itself below
  }

  // ---- Listen now, Stop
  const std::string first = ma();
  click(box()->hear());
  const bool listens = until([&] { return ma().rfind("mine-my-cello-", 0) == 0; });
  check(listens, "Listen now puts the newest version on this Cortex: " + ma());
  const std::string snap = playsFile();
  check(fs::exists(snap), "the engine gets its file: " + snap);
  const bool snapSounds = hear(during) > 1e-4 && apart(before, during) > .1;
  check(snapSounds, "it sounds, and different (" + std::to_string(off) + ")");
  check(T.live().busy, "the training goes on");
  click(box()->go());
  const bool stopped = until([&] { return !T.live().busy; });
  check(stopped, "Stop keeps what it has learned: " + T.live().line);
  settle(0.3);
  const std::string last = playsFile();
  check(ma().rfind("mine-my-cello-", 0) == 0 && last != snap && fs::exists(last) && fs::exists(last.substr(0, last.size() - 7) + ".perf.cortex"), "the finished model takes its place, with its performer");
  const bool lastSounds = hear(after) > 1e-4 && apart(during, after) > .1;
  check(lastSounds, "and is heard (" + std::to_string(off) + ")");
  check(song()->value().get("crxModels").get(ma()).get("name").str() == "My cello", "the song keeps it");
  png("train-done");
  click(named(panel(), "Sound"));
  settle(0.3);
  check(named(panel(), "Model A: My cello") != nullptr, "Model A shows its name");
  png("train-model-a");

  // ---- saved and opened again, also on a computer that never trained it
  std::string err;
  const std::string saved = out + "/state/trained.421", id = ma();
  check(song()->save(saved, err), "the song is saved " + err);
  fs::remove_all(out + "/state/models/cortex/mine");
  check(app->openSong(saved), "and opened");
  settle(0.5);
  const bool same = ma() == id && fs::exists(playsFile()) && hear(again) > 1e-4 && apart(after, again) < .05;
  check(same, "it plays the same model from the song alone (" + std::to_string(off) + ")");

  // ---- a model of another song: taken from this computer into this one, one undo step
  check(app->openSong(file), "the first song again");
  settle(0.5);
  T.ask(dev::TrainAsk::Name, "quick");
  app->arrangement()->selectTrack(0);
  settle(0.3);
  T.ask(dev::TrainAsk::Start, "", "t1");
  check(until([&] { return T.live().busy && T.live().canHear; }) && app->openSong(saved), "another song is opened while it trains");
  check(until([&] { return !T.live().busy; }), "it finishes");
  settle(0.2);
  check(ma() == id, "and leaves that song's track alone");
  std::string quick;
  for (auto& [k, n] : dock->models()) if (n == "quick") quick = k;
  check(!quick.empty() && dock->models().size() == 2, "the list offers the song's model and the new one");
  dock->useModel("t1", "mb", quick);
  settle(0.3);
  check(song()->value().get("tracks").at(0).get("inst").get("mb").str() == quick && song()->value().get("crxModels").get(quick).isObj(), "picked for Model B, it is in the song");
  app->arrangement()->undoRedo(false);
  settle(0.2);
  check(song()->value().get("tracks").at(0).get("inst").get("mb").str() != quick && !song()->value().get("crxModels").get(quick).isObj(), "one undo takes it back");

  // ---- a finished model waits for the song to stop
  {
    T.ask(dev::TrainAsk::Name, "late");
    app->ai();
    dock->trainAsk("t1", dev::TrainAsk::Start, "");
    until([&] { return T.live().canHear; });
    app->arrangement()->play(0);
    until([&] { return T.held(); });
    dock->trainAsk("t1", dev::TrainAsk::Stop, "");
    until([&] { return !T.live().busy; });
    settle(0.3);
    check(ma() == id && has(T.live().line, "when the song stops"), "a model that is ready while the song plays waits: " + T.live().line);
    app->arrangement()->stop();
    check(until([&] { return ma().rfind("mine-late-", 0) == 0; }), "and goes onto the track after it");
  }

  // ---- the downloaded real instruments play too
  {
    Value inst = fm::objWith(song()->value().get("tracks").at(0).get("inst"), fm::key("ma"), Value::str("strings"));
    fs::create_directories(out + "/state/models/cortex/strings");
    fs::copy_file(kModels + "strings.cortex", out + "/state/models/cortex/strings/strings.cortex", fs::copy_options::overwrite_existing);
    song()->setTrackDevices(0, "inst", inst, false);
    std::vector<float> s;
    check(has(playsFile(), "strings.cortex") && hear(s) > 1e-4 && apart(after, s) > .1, "a downloaded model of the store reaches the engine");
  }

  if (const char* real = std::getenv("FN_REAL_HELPER")) {  // by hand: recordings through the real trainer to a sound
    T.helper.clear();
    std::istringstream in(real);
    for (std::string w; in >> w;) T.helper.push_back(w);
    while (!T.live().takes.empty()) T.ask(dev::TrainAsk::Remove, "0");
    if (const char* wavs = std::getenv("FN_REAL_WAV")) for (auto& f : fs::directory_iterator(wavs)) T.add(text(f.path()));
    T.ask(dev::TrainAsk::Name, "Real");
    T.ask(dev::TrainAsk::Minutes, "2");
    dock->trainAsk("t1", dev::TrainAsk::Start, "");
    std::string was;
    until([&] { if (T.live().line != was) std::printf("     %s\n", (was = T.live().line).c_str()); return T.live().canHear || !T.live().busy; }, 200);
    dock->trainAsk("t1", dev::TrainAsk::Hear, "");
    std::vector<float> s;
    until([&] { return ma().rfind("mine-real-", 0) == 0; });
    check(ma().rfind("mine-real-", 0) == 0 && hear(s) > 1e-4, "the real trainer's first version sounds");
    dock->trainAsk("t1", dev::TrainAsk::Stop, "");
    until([&] { return !T.live().busy; }, 120);
    settle(0.3);
    check(!T.live().bad && hear(s) > 1e-4, "and its finished model: " + T.live().line);
  }
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  app.reset();
  return gFails ? 1 : 0;
}
