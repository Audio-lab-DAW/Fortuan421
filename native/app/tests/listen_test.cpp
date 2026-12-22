// Fortuan Native: the assistant's listening skills with the real 421Thalamus, on a song made of known sounds: a bass that works
// against its kick, a pad that cancels in mono, a voice with loud and quiet phrases, a mix that is too hot. Checks what the
// skills say, and measures the changed song again on its own.
//   fortuan_native_listen_test --out DIR [--song F.421 [--ask "Master it"]]
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <thread>

#include "ai/ai.h"
#include "ai/measure.h"
#include "ai/moves.h"
#include "ai/studio.h"
#include "arrange/arrange.h"
#include "core/app_core.h"
#include "files/audio.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
#include "song/song.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"

using namespace fn;
using namespace fn::ai;
namespace fs = std::filesystem;

namespace {
int gChecks = 0, gFails = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  if (!ok) ++gFails;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  std::fflush(stdout);
}
struct TestHost : Host {
  std::string dir, pick;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done(pick.empty() ? std::vector<std::string>{} : std::vector<std::string>{pick}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  double now = 0;
  explicit Rig(const std::string& dir) {
    fs::create_directories(dir);
    host.dir = dir;
    app = std::make_unique<AppCore>(host, 50, false);
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(1280, 820, SkColorSpace::MakeSRGB()));
  }
  void frame(double dt = 1 / 60.0) {
    now += dt;
    if (app->needsFrame(now)) app->draw(surf->getCanvas(), 1280, 820, 1, now);
  }
  void settle(double s = .3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); }
  song::Song* song() { return app->arrangement()->song(); }
  std::string text() { return fm::json::toText(song()->value()); }
  std::string ask(const std::string& q, double most = 240) {
    const auto t0 = std::chrono::steady_clock::now();
    auto secs = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
    app->ai()->assistant.send(q);
    while (app->ai()->assistant.waiting() && secs() < most) { frame(.02); std::this_thread::sleep_for(std::chrono::milliseconds(3)); }
    settle();
    const auto& m = app->ai()->assistant.messages();
    const std::string said = m.empty() ? "" : m.back().text;
    std::printf("---- %s (%.1f s)\n%s\n", q.c_str(), secs(), said.c_str());
    return said;
  }
  // the song as it is now, rendered past the assistant
  Audio hearSong(std::vector<std::string> ids, bool master, double to = 32) {
    Audio a;
    bool done = false;
    const fm::Value v = song()->value();
    app->ai()->bridge.listen(master ? v : fm::objWith(v, fm::key("mfx"), fm::emptyArr()), ids, 0, to, 0, [&](const std::string& wav) { std::string err; readWav(wav, a, err); done = true; });
    for (int i = 0; i < 20000 && !done; ++i) { frame(.02); std::this_thread::sleep_for(std::chrono::milliseconds(3)); }
    return a;
  }
  std::string idOf(const std::string& name) { for (auto& t : song()->tracks) if (t.name == name) return t.id; return ""; }
  fm::Value track(const std::string& name) { const Edit e(song()->value()); return e.tracks[(size_t)e.track(idOf(name))]; }
  void shot(const std::string& file) {
    settle();
    app->draw(surf->getCanvas(), 1280, 820, 1, now, true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f(file.c_str());
    SkPngEncoder::Encode(&f, pm, {});
  }
};
bool has(const std::string& s, const char* x) { return s.find(x) != std::string::npos; }

// sixteen seconds: eight bars at 120
const double kSr = 48000;
Audio sound(const std::function<void(double t, float& l, float& r)>& f) {
  Audio a;
  a.sr = kSr;
  a.ch.assign(2, std::vector<float>((size_t)(16 * kSr)));
  for (size_t i = 0; i < a.frames(); ++i) f((double)i / kSr, a.ch[0][i], a.ch[1][i]);
  return a;
}
double sine(double hz, double t) { return std::sin(2 * kPi * hz * t); }
}  // namespace

int main(int argc, char** argv) {
  std::string out = "listen-out", file, only;
  for (int i = 1; i + 1 < argc; ++i) { if (std::string(argv[i]) == "--out") out = argv[++i]; else if (std::string(argv[i]) == "--song") file = argv[++i]; else if (std::string(argv[i]) == "--ask") only = argv[++i]; }
  fs::create_directories(out);
  out = fs::absolute(out).string();
  fs::remove_all(out + "/app");
  song::useThalamus(argv[0]);
  Rig r(out + "/app");
  Assistant& a = r.app->ai()->assistant;
  if (!file.empty()) {  // any song: what the skills say about it, and how long they take
    check(r.app->openSong(file), "opens " + file);
    r.settle();
    for (const char* q : {"Check my mix", "Check my mix in mono", "Check the kick and bass phase", "Stereo width check", "Fix-it list for my mix", "Energy map of my song", "Make room with EQ", "Balance the mix", "Master it", "Export check"}) {
      if (!only.empty() && only != q) continue;
      const std::string was = r.text(), said = r.ask(q);
      check(!a.waiting() && said.size() > 40, q);
      if (a.canUndo()) { a.undoLast(); check(r.text() == was, std::string(q) + ": undo brings the song back"); }
    }
    std::printf("%d checks, %d failed\n", gChecks, gFails);
    return gFails ? 1 : 0;
  }

  // ---- the song
  uint32_t seed = 1;
  auto noise = [&] { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (double)(seed % 20001) / 10000 - 1; };
  double hp = 0, last = 0;
  auto hiss = [&] { const double n = noise(); hp = .6 * (hp + n - last); last = n; return hp; };
  std::vector<std::string> wavs;
  auto put = [&](const char* name, const Audio& s) {
    std::string err;
    fs::create_directories(out + "/in");
    wavs.push_back(out + "/in/" + name + ".wav");
    check(writeWav(wavs.back(), s, err), std::string(name) + " written " + err);
  };
  put("Kick", sound([](double t, float& l, float& o) { const double b = std::fmod(t, .5); l = o = (float)(.8 * sine(55, b) * std::exp(-b * 9)); }));
  put("Bass", sound([](double t, float& l, float& o) { const double b = std::fmod(t, .5); l = o = (float)(-.45 * sine(55, b) * std::min(1., (.5 - b) * 60)); }));  // against the kick
  put("Hats", sound([&](double t, float& l, float& o) { const double b = std::fmod(t + .25, .5); l = o = (float)(.25 * hiss() * std::exp(-b * 40)); }));
  put("Pad", sound([](double t, float& l, float& o) {
    const double m = .10 * (sine(220, t) + sine(277.2, t) + sine(329.6, t)) + .16 * sine(42, t), s = .30 * (sine(441, t) + sine(554, t));
    l = (float)(m + s); o = (float)(m - s); }));
  put("Vocal", sound([&](double t, float& l, float& o) {
    const double phrase = std::fmod(t, 4), loud = phrase < 1.8 ? .5 : phrase < 2 ? 0 : phrase < 3.7 ? .12 : 0;
    double v = 0;
    for (int h = 1; h <= 12; ++h) v += sine(200 * h, t) / h;
    if (std::fmod(t, .6) < .08) v += 1.5 * hiss();
    l = o = (float)(loud * v * .5); }));
  check(r.app->newSong("empty"), "a new song");
  r.settle();
  { std::string err; r.song()->writeAudio(out + "/app/audio", err); }  // where the song keeps its audio
  std::vector<std::string> added = {r.app->ai()->bridge.addAudio(wavs, "Test")};
  r.settle();
  check(r.song()->tracks.size() >= 5 && !r.idOf("Vocal").empty(), "five tracks (" + added[0] + ")");
  const std::string start = r.text();
  auto back = [&](const char* what) {
    int n = 0;
    while (r.text() != start && a.undoLast() && ++n < 20) {}
    check(r.text() == start, std::string(what) + ": undo brings the song back");
    a.clear();
  };
  auto unchanged = [&](const char* q) { check(r.text() == start, std::string("only listens: ") + q); a.clear(); };

  // ---- checks change nothing
  std::string s = r.ask("Check my mix");
  check(has(s, "peaks at") && has(s, "Pad") && has(s, "in mono") && has(s, "Say “"), "the mix check names the pad that cancels");
  unchanged("mix check");
  s = r.ask("Check the kick and bass phase");
  check(has(s, "Bass flipped") && has(s, "more low end on the hits"), "the phase check hears the bass work against the kick");
  unchanged("phase");
  s = r.ask("Check my mix in mono");
  check(has(s, "Pad loses") && has(s, "Bass loses"), "the mono check names the pad, and the bass on a phone");
  unchanged("mono");
  s = r.ask("Export check");
  check(has(s, "Export check (0:1") && has(s, "Spotify") && has(s, "true peak"), "the export check");
  unchanged("export");

  // ---- kick and bass
  auto low = [&] { const Audio x = r.hearSong({r.idOf("Kick"), r.idOf("Bass")}, false); return dbPow(hear(x).lowPow); };
  const double lowWas = low();
  s = r.ask("Line up the kick and bass phase");
  check(has(s, "Lined up") && r.track("Bass").get("phase").boolean(), "the bass is flipped");
  const double lowNow = low();
  check(lowNow > lowWas + 3, "kick and bass together have more low end: " + fmtDb(lowWas) + " to " + fmtDb(lowNow) + " dB");
  back("line up");

  // ---- levels
  s = r.ask("Fix gain staging");
  double pk = hear(r.hearSong({}, false)).peak;
  check(std::fabs(pk + 6) < .6, "the mix peaks near -6 dBFS now: " + fmtDb(pk));
  back("gain staging");
  s = r.ask("Balance the mix");
  pk = hear(r.hearSong({}, false)).peak;
  check(has(s, "around Vocal") && std::fabs(pk + 6) < 1, "a balance around the voice, peak " + fmtDb(pk));
  back("balance");
  s = r.ask("Make room with EQ");
  check(has(s, "Pad: low cut"), "the pad loses its rumble");
  {
    const Heard p = hear(r.hearSong({r.idOf("Pad")}, false));
    check(p.lowShare < .02, "under 60 Hz the pad has " + fmtNum(p.lowShare * 100) + " % left");
  }
  back("EQ");

  // ---- mastering, to three targets
  for (auto [q, to] : {std::pair<const char*, double>{"Master it for streaming", -14}, {"Master it for the club", -8}}) {
    s = r.ask(q);
    files::Pcm p;
    Audio x = r.hearSong({}, true);
    p.sr = x.sr;
    p.L = x.ch[0];
    p.R = x.ch.back();
    const files::Loudness L = files::measure(p);
    check(std::fabs(L.integrated - to) < 1 && L.truePeak < (to == -14 ? -.9 : -.2), std::string(q) + ": " + fmtNum(L.integrated) + " LUFS, true peak " + fmtDb(L.truePeak));
    if (to == -14) {
      const double dry = hear(r.hearSong({}, false)).lufs;
      s = r.ask("Level match the master");
      const double m = hear(r.hearSong({}, true)).lufs;
      check(std::fabs(m - dry) < 1.2, "level-matched: " + fmtNum(m) + " against " + fmtNum(dry) + " LUFS");
      r.ask("Master at full loudness");
      const double full = hear(r.hearSong({}, true)).lufs;
      check(std::fabs(full - to) < 1, "and back at " + fmtNum(full) + " LUFS");
      const size_t n = listOf(r.song()->value().get("mfx")).size();
      r.ask("Master it for streaming");
      check(listOf(r.song()->value().get("mfx")).size() <= n + 1, "a second time replaces the chain");
    }
    back(q);
  }

  // ---- mono, width
  s = r.ask("Make the lows mono");
  check(hear(r.hearSong({}, true)).sideLow < -30, "the lows are mono");
  back("lows");
  {
    const Heard was = hear(r.hearSong({r.idOf("Bass")}, false));
    s = r.ask("Add harmonics to the bass");
    const Heard now = hear(r.hearSong({r.idOf("Bass")}, false));
    check(dbPow(now.highPow) > dbPow(was.highPow) + 6 && std::fabs(dbPow(now.lowPow) - dbPow(was.lowPow)) < .6, "overtones " + fmtDb(dbPow(now.highPow) - dbPow(was.highPow)) + " dB, low end " + fmtDb(dbPow(now.lowPow) - dbPow(was.lowPow)) + " dB");
    back("harmonics");
  }
  {
    const double was = hear(r.hearSong({r.idOf("Pad")}, false)).drop;
    s = r.ask("Set up the stereo width");
    const double now = hear(r.hearSong({r.idOf("Pad")}, false)).drop;
    check(now > was + 1, "the pad loses less in mono: " + fmtDb(was) + " to " + fmtDb(now) + " dB");
    back("width");
  }

  // ---- the voice
  {
    const Audio before = r.hearSong({r.idOf("Vocal")}, false);
    const Heard was = hear(before);
    s = r.ask("Build a vocal chain");
    r.ask("Vocal chain off");
    r.ask("Vocal chain on");
    const Edit e(r.song()->value());
    int own = 0;
    for (auto& f : listOf(r.track("Vocal").get("fx"))) own += textOf(f.get("ax")).rfind("vocal", 0) == 0;
    check(own == 5 && e.tracks.size() >= 7, "five effects and two returns");
    std::string t;
    {  // without the sends: as loud as before
      Edit d(r.song()->value());
      d.set(d.track(r.idOf("Vocal")), "sends", fm::Value());
      r.song()->restore(d.build(), "dry");
      const Audio after = r.hearSong({r.idOf("Vocal")}, false);
      const Heard now = hear(after);
      check(std::fabs(now.lufs - was.lufs) < .6 && spreadOf(after) < spreadOf(before) - 1, "as loud as before: " + fmtNum(was.lufs) + " and " + fmtNum(now.lufs) + " LUFS, phrases closer: " + fmtNum(spreadOf(before)) + " to " + fmtNum(spreadOf(after)) + " LU");
      r.app->arrangement()->undo();
    }
    back("vocal chain");
  }
  {
    const double was = spreadOf(r.hearSong({r.idOf("Vocal")}, false));
    s = r.ask("Ride the vocal");
    const double now = spreadOf(r.hearSong({r.idOf("Vocal")}, false));
    check(has(s, "Rode Vocal") && now < was - 3, "the phrases are closer: " + fmtNum(was) + " to " + fmtNum(now) + " LU");
    back("ride");
  }

  // ---- the list
  s = r.ask("Fix-it list for my mix");
  check(has(s, "1. ") && has(s, "2. ") && r.app->ai()->studio->fixes, "a numbered list");
  check(r.text() == start, "the list changes nothing");
  if (!r.app->ai()->studio->fixes) { std::printf("%d checks, %d failed\n", gChecks, gFails); return 1; }
  r.ask("Fix 1");
  const std::string one = r.text();
  check(one != start && r.app->ai()->studio->isDone(r.app->ai()->studio->fixes->items[0]), "item 1 is done");
  r.ask("Fix next");
  check(r.app->ai()->studio->isDone(r.app->ai()->studio->fixes->items[1]), "item 2 is done");
  r.app->ai()->openAssistant();
  r.shot(out + "/fix-it-list.png");
  r.ask("Undo 1");
  check(!r.app->ai()->studio->isDone(r.app->ai()->studio->fixes->items[0]) && r.app->ai()->studio->isDone(r.app->ai()->studio->fixes->items[1]), "item 1 is back, item 2 stays");
  while (r.text() != start && r.app->arrangement()->undo()) {}
  check(!r.app->ai()->studio->isDone(r.app->ai()->studio->fixes->items[1]), "undo takes the ticks away");
  a.clear();

  // ---- against a reference: the same mix, brighter and louder
  {
    Audio x = r.hearSong({}, true);
    for (auto& c : x.ch) { float p = 0; for (auto& v : c) { const float h = v - p; p = v; v = .5f * v + 1.2f * h; } }
    std::string err;
    writeWav(out + "/in/ref.wav", x, err);
    fm::ObjBuilder o;
    o.set(fm::key("path"), vStr(out + "/in/ref.wav"));
    o.set(fm::key("name"), vStr("Bright one"));
    o.set(fm::key("lufs"), vNum(-9));
    r.song()->setSongKey("refs", fm::makeArr({o.build()}));
    s = r.ask("Match my mix to a reference");
    check(has(s, "Bright one") && has(s, "under the reference"), "the reference is brighter: " + err);
    while (r.text() != start && r.app->arrangement()->undo()) {}
    a.clear();
  }

  // ---- the energy of a longer song: a loop that never changes
  {
    Edit e(r.song()->value());
    for (size_t t = 0; t < e.tracks.size(); ++t)
      e.editClips((int)t, [](std::vector<fm::Value>& c) {
        if (c.empty()) return;
        for (int k = 1; k < 5; ++k) c.push_back(fm::objWith(fm::objWith(c[0], fm::key("start"), vNum(32 * k)), fm::key("id"), vStr(textOf(c[0].get("id")) + "x" + std::to_string(k))));
      });
    r.song()->restore(e.build(), "Longer");
    s = r.ask("Energy map of my song");
    check(has(s, "Energy map (40 bars") && has(s, "never changes"), "the map hears that nothing changes");
    r.ask("Fix 1");
    const Audio x = r.hearSong({r.idOf("Kick")}, false, 160);
    double most = 0, least = 99;
    for (int b = 0; b < 40; ++b) {
      double p = 0;
      for (size_t i = (size_t)((b * 2 + .2) * kSr); i < (size_t)((b * 2 + 1.8) * kSr) && i < x.frames(); ++i) p = std::max(p, (double)std::fabs(x.L()[i]));
      most = std::max(most, p);
      least = std::min(least, p);
    }
    check(least < .01 && most > .1, "the kick rests in the break (quietest bar " + fmtNum(least, 3) + ", loudest " + fmtNum(most, 3) + ")");
    r.shot(out + "/energy-map.png");
  }

  // ---- stop: nothing is changed
  {
    const std::string was = r.text();
    a.send("Master it");
    for (int i = 0; i < 20; ++i) { r.frame(.02); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
    a.stop();
    for (int i = 0; i < 200; ++i) { r.frame(.02); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
    check(!a.waiting() && r.text() == was && has(a.messages().back().text, "Stopped"), "Stop ends it and changes nothing");
  }
  // automation is heard: of the song that is asked for, and only the lanes of the tracks that sound
  {
    Edit e(r.song()->value());
    const std::string hats = r.idOf("Hats"), kick = r.idOf("Kick");
    e.line("t:" + hats + ":vol", "Hats: Volume", 0, 32, {{0, 0}, {32, 0}}, 0);
    const fm::Value v = e.build();
    auto hear = [&](const fm::Value& song, const std::string& id) {
      Audio x;
      bool done = false;
      r.app->ai()->bridge.listen(song, {id}, 0, 16, 0, [&](const std::string& wav) { std::string err; readWav(wav, x, err); done = true; });
      for (int i = 0; i < 20000 && !done; ++i) { r.frame(.02); std::this_thread::sleep_for(std::chrono::milliseconds(3)); }
      double peak = -1;  // -1 = nothing was rendered
      for (auto& c : x.ch) for (float f : c) peak = std::max(peak, (double)std::fabs(f));
      return peak;
    };
    const double open = hear(r.song()->value(), hats), shut = hear(v, hats);
    check(open > .01 && shut >= 0 && shut < 1e-4, "a volume line at zero is heard as silence (" + std::to_string(open) + " to " + std::to_string(shut) + ")");
    Edit up(r.song()->value());
    up.line("t:" + kick + ":vol", "Kick: Volume", 0, 32, {{0, .82}, {32, .82}}, .82);
    const double alone = hear(up.build(), hats);
    check(std::fabs(alone - open) < .01, "the kick's volume line does not open the kick while the hats are heard alone");
  }
  // the song changes while a file is being rendered: the engine takes the song when it is free again, and says nothing wrong
  {
    bool done = false;
    r.app->ai()->bridge.listen(r.song()->value(), {}, 0, 160, 0, [&](const std::string&) { done = true; });
    r.frame();
    const auto loads = r.app->arrangement()->stats.loads, later = r.app->arrangement()->stats.loadsLater;
    r.ask("sidechain the bass to the kick");
    for (int i = 0; i < 20000 && !done; ++i) {
      r.frame(.02);
      std::this_thread::sleep_for(std::chrono::milliseconds(3));
    }
    for (int i = 0; i < 600 && !(r.app->arrangement()->stats.loadOk && r.app->arrangement()->stats.loads > loads + 1); ++i) { r.frame(.02); std::this_thread::sleep_for(std::chrono::milliseconds(3)); }
    check(done && r.app->arrangement()->stats.loadsLater > later, "a song change during a render waits");
    if (!r.app->arrangement()->stats.loadOk) std::printf("last load: %s (%d loads, %d before)\n", r.app->arrangement()->stats.lastLoad.c_str(), (int)r.app->arrangement()->stats.loads, (int)loads);
    check(r.app->arrangement()->stats.loadOk, "the changed song loads once the render is over");
  }
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
