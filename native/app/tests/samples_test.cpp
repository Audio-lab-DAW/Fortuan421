// Fortuan Native (task NGP samples): headless checks of the sample library, the listening maths on generated sounds,
// Find similar, Fits this song, the idle-only listener, the clip log, and PNGs of the Sample browser window, the drawer's
// Samples tab and the Where it clipped window.
//   fortuan_native_samples_test --out DIR
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>
#include <thread>

#include "core/text.h"
#include "core/ui/view.h"
#include "core/ui/widgets.h"
#include "devices/browser.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "samples/cliplog.h"
#include "samples/folder_tree.h"
#include "samples/library.h"
#include "samples/views.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::smp;
using fn::ui::View;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
constexpr double kPi = 3.141592653589793;
double secsSince(std::chrono::steady_clock::time_point t) { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(); }

struct TestHost : Host {
  std::string clip;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string& s) override { clip = s; }
  std::string clipboardText() override { return clip; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return "/tmp"; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

struct Rig {
  TestHost host;
  TextKit text{host.fm};
  ui::Window win{host, text};
  sk_sp<SkSurface> surf;
  int W, H;
  double now = 0;
  View* root;
  Rig(int w, int h) : W(w), H(h) {
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
    auto r = std::make_unique<View>();
    r->padding(10).alignItems(3);
    root = r.get();
    win.setRoot(std::move(r));
  }
  void frame(bool full = false) { now += 1 / 60.0; win.draw(surf->getCanvas(), W, H, 1, now, full); }
  void settle() { for (int i = 0; i < 6; ++i) frame(); }
  double msPerFrame(int n = 30) {  // full redraws: the worst case of the window
    auto t = std::chrono::steady_clock::now();
    for (int i = 0; i < n; ++i) frame(true);
    return secsSince(t) * 1000 / n;
  }
  void png(const std::string& path) {
    frame(true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f(path.c_str());
    SkPngEncoder::Encode(&f, pm, {});
  }
  void click(SkPoint p, int clicks = 1, int button = 0) {
    PointerEvent e;
    e.x = p.x(); e.y = p.y(); e.clicks = clicks; e.button = button;
    e.kind = PointerEvent::Move; win.pointer(e);
    e.kind = PointerEvent::Down; win.pointer(e);
    e.kind = PointerEvent::Up; win.pointer(e);
    frame();
  }
};
SkPoint mid(View* v) { SkRect r = v->winRect(); return {r.centerX(), r.centerY()}; }
SkPoint mid2(const SkRect& r) { return {r.centerX(), r.centerY()}; }
View* findDesc(View* v, const std::string& prefix) {
  if (v->describe().rfind(prefix, 0) == 0) return v;
  for (auto& k : v->children()) if (View* f = findDesc(k.get(), prefix)) return f;
  return nullptr;
}

// ---- generated test sounds
const int SR = 44100;
std::vector<float> sine(double f, double secs, double amp = 0.5) {
  std::vector<float> v((size_t)(secs * SR));
  for (size_t i = 0; i < v.size(); ++i) {
    double env = std::min(1.0, std::min(i / 400.0, (v.size() - i) / 2000.0));
    v[i] = (float)(amp * env * std::sin(2 * kPi * f * i / SR));
  }
  return v;
}
std::vector<float> chord(std::vector<double> fs, double secs) {
  std::vector<float> v((size_t)(secs * SR), 0.f);
  for (double f : fs) { auto s = sine(f, secs, 0.25); for (size_t i = 0; i < v.size(); ++i) v[i] += s[i]; }
  return v;
}
std::vector<float> noise(double secs, unsigned seed, double amp = 0.3) {
  std::mt19937 g(seed);
  std::uniform_real_distribution<float> d(-1, 1);
  std::vector<float> v((size_t)(secs * SR));
  for (auto& x : v) x = (float)(d(g) * amp);
  return v;
}
void addKick(std::vector<float>& v, size_t at) {
  for (size_t i = 0; i < (size_t)(0.25 * SR) && at + i < v.size(); ++i) {
    double t = (double)i / SR, f = 50 + 120 * std::exp(-t * 30);
    v[at + i] += (float)(0.8 * std::exp(-t * 14) * std::sin(2 * kPi * f * t));
  }
}
void addHat(std::vector<float>& v, size_t at, std::mt19937& g) {
  std::uniform_real_distribution<float> d(-1, 1);
  float prev = 0;
  for (size_t i = 0; i < (size_t)(0.05 * SR) && at + i < v.size(); ++i) {
    float n = d(g), hp = n - prev;
    prev = n;
    v[at + i] += (float)(0.25 * std::exp(-(double)i / SR * 80) * hp);
  }
}
// kick on every beat, hats on the offbeats; `bars` bars of 4/4
std::vector<float> drums(double bpm, int bars, unsigned seed) {
  const double spb = 60 / bpm;
  std::vector<float> v((size_t)(bars * 4 * spb * SR), 0.f);
  std::mt19937 g(seed);
  for (int b = 0; b < bars * 4; ++b) {
    addKick(v, (size_t)(b * spb * SR));
    addHat(v, (size_t)((b + 0.5) * spb * SR), g);
  }
  return v;
}

bool writeAiff16(const std::string& path, const std::vector<float>& L) {  // a mono 16-bit AIFF (the reader's other format)
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return false;
  auto b32 = [&](uint32_t v) { uint8_t b[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v}; std::fwrite(b, 1, 4, f); };
  auto b16 = [&](uint16_t v) { uint8_t b[2] = {(uint8_t)(v >> 8), (uint8_t)v}; std::fwrite(b, 1, 2, f); };
  const uint32_t n = (uint32_t)L.size();
  std::fwrite("FORM", 1, 4, f); b32(4 + 26 + 16 + n * 2); std::fwrite("AIFF", 1, 4, f);
  std::fwrite("COMM", 1, 4, f); b32(18); b16(1); b32(n); b16(16);
  const uint8_t rate44100[10] = {0x40, 0x0E, 0xAC, 0x44, 0, 0, 0, 0, 0, 0};
  std::fwrite(rate44100, 1, 10, f);
  std::fwrite("SSND", 1, 4, f); b32(8 + n * 2); b32(0); b32(0);
  for (float x : L) b16((uint16_t)(int16_t)std::lrint(std::max(-1.f, std::min(1.f, x)) * 32767));
  return std::fclose(f) == 0;
}

struct FakeSampleHost : SampleHost {
  SongInfo s;
  std::string previewed, inserted, folder;
  double rate = 0;
  SongInfo song() override { return s; }
  bool preview(const Sample& x, double r, std::string*) override { previewed = x.name; rate = r; return true; }
  bool insert(const Sample& x, std::string*) override { inserted = x.name; return true; }
  void pickFolder(std::function<void(const std::string&)> done) override { done(folder); }
};
struct FakeClipHost : ClipLogHost {
  std::string track, asked;
  double beat = -1;
  std::vector<ClipTrackInfo> tracks() override {
    return {{"g1", "All drums", 0xffaaaaaa, {}}, {"g2", "Quiet group", 0xffaaaaaa, {}}, {"t1", "Drums", 0xffe5484d, {{0, 16}, {16, 16}}}, {"t2", "Bass", 0xff3e63dd, {{0, 32}}},
            {"t3", "Lead", 0xff46a758, {{8, 8}, {24, 8}}}, {"t4", "Pad", 0xff8e4ec6, {{0, 32}}}};
  }
  double songBeats() override { return 32; }
  std::vector<ClipWaveCell> wave() override {
    std::vector<ClipWaveCell> v(128);
    for (int i = 0; i < 128; ++i) v[i] = {i >= 80 && i < 88 ? 1.1f : 0.35f + 0.25f * (float)std::sin(i * 0.4), i < 96};
    return v;
  }
  std::string clock(double b) override { return "0:0" + std::to_string((int)(b / 2) % 10) + ".0"; }
  void locate(double b) override { track.clear(); beat = b; }
  void go(const ClipPlace& p) override { track = p.track; beat = p.beat; }
  SkRect shown(const ClipPlace&) override { return SkRect::MakeEmpty(); }
  void why(const ClipPlace& p) override { asked = p.track; }
};
}  // namespace

int main(int argc, char** argv) {
  std::string out = "samples-out";
  for (int i = 1; i + 1 < argc; ++i) if (std::string(argv[i]) == "--out") out = argv[i + 1];
  fs::remove_all(out);
  const std::string dir = out + "/lib";
  fs::create_directories(dir + "/drums");
  fs::create_directories(dir + "/tones");
  auto t0 = std::chrono::steady_clock::now();

  // ---- the generated library
  auto W = [&](const std::string& n, const std::vector<float>& v) { writeWav(dir + "/" + n, v, v, SR); };
  W("tones/sine 440.wav", sine(440, 2));
  W("tones/sine 660.wav", sine(660, 2));
  W("tones/sine 520.wav", sine(520, 2.2));
  W("tones/pad A minor.wav", chord({220, 261.63, 329.63, 440}, 4));
  W("noise white a.wav", noise(1.2, 1));
  W("noise white b.wav", noise(1.4, 2));
  W("drums/beat one.wav", drums(120, 4, 3));
  W("drums/beat two.wav", drums(90, 4, 4));
  W("drums/beat three.wav", drums(122, 4, 5));
  W("drums/beat four 128bpm.wav", drums(128, 2, 6));
  std::vector<float> kick(SR / 2, 0.f);
  addKick(kick, 0);
  W("drums/kick.wav", kick);
  check(writeAiff16(dir + "/tones/sine 330.aiff", sine(330, 1.6)), "AIFF written");
  std::FILE* junk = std::fopen((dir + "/notes.txt").c_str(), "w");
  if (junk) { std::fputs("not audio", junk); std::fclose(junk); }

  Pcm a;
  bool aiffOk = decodeFile(dir + "/tones/sine 330.aiff", a, 30);
  check(aiffOk && a.ch == 1 && std::fabs(a.sr - 44100) < 1 && a.frames == (int64_t)(1.6 * SR),
        "AIFF decodes (" + std::to_string(a.frames) + " frames, " + std::to_string((int)a.sr) + " Hz)");
  check(decodeFile(dir + "/drums/kick.wav", a, 30) && a.ch == 2 && a.frames == SR / 2, "WAV decodes");
  check(tempoFromName("Loop_128_Am.wav") == 128 && tempoFromName("hat 92bpm") == 92 && tempoFromName("sine 440") == 0, "tempo from the name");

  // ---- index + listening
  Library lib(out + "/samples.json");
  auto tScan = std::chrono::steady_clock::now();
  int n = lib.addFolder(dir);
  check(n == 12 && lib.size() == 12, "folder scan finds the 12 audio files, not the text file (" + std::to_string(n) + ")");
  check(lib.todo() == 12, "all wait to be listened to");
  // idle only: while the transport plays the listener waits
  std::atomic<bool> busy{true};
  lib.startIdle([&] { return busy.load(); });
  std::this_thread::sleep_for(std::chrono::milliseconds(900));
  check(lib.todo() == 12 && lib.idleWaits() >= 1, "listener waits while the transport plays (" + std::to_string(lib.idleWaits()) + " waits)");
  busy = false;
  auto tl = std::chrono::steady_clock::now();
  while (lib.todo() > 0 && secsSince(tl) < 20) std::this_thread::sleep_for(std::chrono::milliseconds(20));
  double listenS = secsSince(tl);
  check(lib.todo() == 0, "listener finished once stopped (" + std::to_string((int)(listenS * 1000)) + " ms for 12 files)");
  lib.stopIdle();
  check(!lib.idleRunning(), "listener stops");
  (void)tScan;

  auto S = [&](const std::string& name) {
    for (auto& s : lib.all()) if (s.name == name) return s;
    return Sample();
  };
  for (auto& s : lib.all())
    std::printf("     %-22s %-8s %6.1f BPM key %-9s hits %2d  %s\n", s.name.c_str(), s.a.kind.c_str(), s.a.bpm, keyName(s.a.keyRoot, s.a.keyMode).c_str(),
                s.a.hits, [&] { std::string w; for (auto& x : s.a.words) w += x + " "; return w; }().c_str());
  auto isNear = [](double a, double b, double tol) { return std::fabs(a - b) <= tol; };
  check(isNear(S("beat one").a.bpm, 120, 1), "drums at 120 heard as " + std::to_string(S("beat one").a.bpm));
  check(isNear(S("beat two").a.bpm, 90, 1), "drums at 90 heard as " + std::to_string(S("beat two").a.bpm));
  check(isNear(S("beat three").a.bpm, 122, 1), "drums at 122 heard as " + std::to_string(S("beat three").a.bpm));
  check(S("beat four 128bpm").a.bpm == 128, "tempo in the name wins");
  check(S("beat one").a.kind == "loop" && S("kick").a.kind == "one-shot" && S("noise white a").a.kind == "one-shot", "kinds: loop / one-shot");
  check(S("kick").a.bpm == 0, "a one-shot has no tempo");
  Sample pad = S("pad A minor");
  check(pad.a.keyRoot >= 0 && fits(pad.a, {120, 9, 1}).key == 1, "pad key " + keyName(pad.a.keyRoot, pad.a.keyMode) + " fits A minor");
  Sample s440 = S("sine 440");
  check(s440.a.keyRoot == 9 && s440.a.keyMode == 2, "sine 440 = one clear note A (" + keyName(s440.a.keyRoot, s440.a.keyMode) + ")");
  check(s440.a.fp.size() == 34 && s440.a.peaks.size() == 48, "fingerprint 34 numbers, 48 peaks");
  bool noisy = false;
  for (auto& w : S("noise white a").a.words) noisy |= w == "noisy";
  check(noisy, "white noise sounds noisy");

  // ---- Find similar (z-scored over this library)
  auto top = [&](const std::string& name, size_t k = 1) {
    std::vector<std::string> v;
    for (auto& [s, sc] : lib.similar(S(name).path, k)) v.push_back(s.name);
    return v;
  };
  auto sim440 = top("sine 440", 2);
  check(sim440.size() == 2 && sim440[0].rfind("sine", 0) == 0 && sim440[1].rfind("noise", 0) && sim440[1].rfind("beat", 0), "similar to sine 440: " + sim440[0] + ", " + sim440[1]);
  check(top("noise white a")[0] == "noise white b", "similar to noise a: " + top("noise white a")[0]);
  auto simB = top("beat one", 3);
  bool allBeats = true;
  for (auto& x : simB) allBeats &= x.rfind("beat", 0) == 0;
  check(allBeats, "similar to drums 120: " + simB[0] + ", " + simB[1] + ", " + simB[2]);
  auto simSame = lib.similar(S("beat one").path, 20, true);
  bool same = !simSame.empty();
  for (auto& [s, sc] : simSame) same &= s.a.kind == "loop";
  check(same, "same kind only keeps loops");
  check(lib.similar(S("sine 440").path, 20).front().second > lib.similar(S("sine 440").path, 20).back().second, "scores fall down the list");

  // ---- Fits this song
  std::vector<std::pair<int, double>> notes;
  for (int r = 0; r < 4; ++r) for (int p : {57, 60, 64, 69, 72, 62, 65, 67}) notes.push_back({p, p == 57 || p == 69 ? 2.0 : 0.5});
  SongInfo song = songKeyFromNotes(notes, 120);
  check(song.keyRoot == 9 && song.keyMode == 1, "song key from notes: " + keyName(song.keyRoot, song.keyMode));
  Fit f1 = fits(S("beat one").a, song), f3 = fits(S("beat three").a, song), f2 = fits(S("beat two").a, song), f4 = fits(S("beat four 128bpm").a, song);
  check(f1.ok && f1.tempo == 1 && isNear(f1.rate, 1, 0.01), "120 fits 120 (" + f1.why + ")");
  check(f3.tempo == 1 && isNear(f3.rate, 120 / S("beat three").a.bpm, 1e-9), "122 within 3 % fits, rate " + std::to_string(f3.rate));
  check(f2.tempo == 0 && !f2.ok, "90 does not fit 120 (" + f2.why + ")");
  check(f4.tempo == 0, "128 (6.7 %) does not fit 120");
  check(fits(S("beat one").a, {60, 9, 1}).tempo == 1, "half tempo fits (120 loop in a 60 song)");
  check(fits(s440.a, song).key == 1 && fits(S("sine 660").a, song).key == 1, "A and E notes fit A minor");
  Query q;
  q.fitsOnly = true;
  q.song = song;
  int fitN = (int)lib.search(q).size();
  check(fitN >= 3 && fitN < 12, "Fits this song filter: " + std::to_string(fitN) + " of 12");

  // ---- search, tags, favourites, colours, save / load
  q = Query();
  q.text = "beat";
  check(lib.search(q).size() == 4, "search 'beat' = 4");
  q.text = "drums loop";
  check(lib.search(q).size() == 4, "search folder + kind 'drums loop' = 4");
  lib.addTag(S("kick").path, "Punchy Kick ");
  lib.setFav(S("kick").path, true);
  lib.setColor(S("pad A minor").path, 0xff3e63dd);
  q.text = "punchy kick";
  check(lib.search(q).size() == 1, "tag search");
  q = Query();
  q.favOnly = true;
  check(lib.search(q).size() == 1 && lib.search(q)[0].name == "kick", "favourites only");
  q = Query();
  q.color = 0xff3e63dd;
  check(lib.search(q).size() == 1, "colour filter");
  q = Query();
  q.kind = "loop";
  check(lib.search(q).size() == 4, "kind filter: loops = " + std::to_string(lib.search(q).size()));
  check(lib.save(), "index saved");
  {
    Library lib2(out + "/samples.json");
    check(lib2.load() && lib2.size() == 12 && lib2.todo() == 0, "index loads (no listening again)");
    Sample k;
    lib2.get(S("kick").path, &k);
    check(k.fav && k.tags.size() == 1 && k.tags[0] == "punchy kick", "favourite + tag kept");
    check(lib2.similar(S("noise white a").path, 1)[0].first.name == "noise white b", "similar works from the saved index");
    lib2.rescan();
    check(lib2.size() == 12 && lib2.todo() == 0, "rescan keeps unchanged files listened");
  }

  // ---- clip log
  ClipLog log;
  for (int i = 0; i < 3; ++i) log.feed("t1", 1.2f, 8.5 + i * 0.1);   // bar 3, 3 hits
  log.feed("t1", 0.9f, 9.0);                                          // not over
  log.feed("t1", 1.05f, 13.0);                                        // bar 4
  log.feed("t3", 1.5f, 26.0);                                         // bar 7
  for (double b = 0; b < 32; b += 0.25) log.feedMaster(b > 20 && b < 22 ? 1.1f : 0.5f + 0.3f * (float)std::sin(b), b);
  check(log.places().size() == 4, "clip log groups by track and bar (" + std::to_string(log.places().size()) + " places)");
  check(log.hits("t1") == 4 && log.places()[0].bar == 3 && log.places()[0].hits == 3, "hits per place");
  check(log.places()[0].beat == 8.5 && log.places()[0].firstBeat == 8.5, "a place keeps where it was loudest");
  check(log.hits("@master") == 7 && log.places()[3].bar == 6, "master overs logged (" + std::to_string(log.hits("@master")) + ")");
  check(log.newestFirst()[0].track == "@master", "list newest first");
  {
    ClipLog big;
    for (int i = 0; i < 260; ++i) big.feed("t" + std::to_string(i % 7), 1.1f, i * 4.0);
    check(big.places().size() == ClipLog::kMax && big.places().front().bar == 61, "at most 200 places, oldest dropped");
    big.clear();
    check(big.places().empty(), "Clear");
  }

  // ---- the Sample browser window
  std::printf("     logic checks done in %.0f ms\n", secsSince(t0) * 1000);
  {
    Rig r(940, 620);
    FakeSampleHost h;
    h.s = song;
    View* layer = openSampleBrowser(r.win, lib, h);
    r.settle();
    auto* sb = static_cast<SampleBrowser*>(findDesc(layer, "samples"));
    check(sb && sb->shownPaths().size() == 12, "browser window lists the library");
    sb->select(S("beat three").path);
    r.settle();
    r.png(out + "/sample-browser.png");
    double ms = r.msPerFrame();
    std::printf("     Sample browser window: %.2f ms per full frame (CPU raster, 940x620)\n", ms);
    FolderTree* tree = sb->tree();
    check(tree->count() == 5 && tree->row(0).name == "lib" && tree->row(0).open && tree->row(1).name == "drums" && tree->row(2).name == "tones" && !tree->row(3).folder,
          "the only folder there is stands open: its folders, then its sounds");
    tree->show(S("beat three").path);
    r.settle();
    check(tree->rowOf("beat three") > 0, "a sound is shown where it lies");
    r.png(out + "/sample-browser.png");
    r.click(mid2(tree->rowRect(tree->rowOf("beat three"))), 2);
    check(h.previewed == "beat three" && isNear(h.rate, 120 / S("beat three").a.bpm, 1e-6), "double-click previews at song tempo (rate " + std::to_string(h.rate) + ")");
    sb->insertSelected();
    check(h.inserted == "beat three", "To a track goes through the host");
    sb->setFitsOnly(true);
    r.settle();
    check((int)sb->shownPaths().size() == fitN, "Fits this song button");
    sb->setFitsOnly(false);
    sb->showSimilar(S("sine 440").path);
    r.settle();
    check(sb->similarMode() && sb->shownPaths().size() == 11, "Find similar lists the rest by score");
    r.png(out + "/sample-browser-similar.png");
    sb->clearSimilar();
    sb->setQuery("noise");
    r.settle();
    check(sb->shownPaths().size() == 2, "search field filter");
    View* nrow = findDesc(layer, "sample noise");
    r.click(mid(nrow), 1, 1);
    check(r.win.layers().size() >= 2, "right-click opens the row menu");
    r.png(out + "/sample-browser-menu.png");
  }
  // ---- the drawer's Samples tab
  {
    Rig r(1280, 420);
    FakeSampleHost h;
    h.s = song;
    auto* b = r.root->add<dev::BrowserDrawer>();
    b->height(380);
    b->setSamplesView(std::make_unique<SampleBrowser>(lib, h, true));
    b->showSamples();
    r.settle();
    check(b->samplesMode(), "drawer: Samples tab");
    auto* sb = static_cast<SampleBrowser*>(findDesc(r.root, "samples"));
    check(sb && sb->winRect().height() > 200, "drawer: the samples page fills the drawer");
    sb->select(S("pad A minor").path);
    r.settle();
    r.png(out + "/drawer-samples.png");
    std::printf("     drawer Samples tab: %.2f ms per full frame (1280x420)\n", r.msPerFrame());
    b->setMode(false);
    r.settle();
    check(!b->samplesMode() && !b->visibleCards().empty(), "drawer: back to Effects");
    // ---- + Folder: a folder inside one that is there, one with nothing in it, one with a stroke at its end
    fs::create_directories(out + "/none");
    b->showSamples();
    r.settle();
    FolderTree* tree = sb->tree();
    const size_t had = lib.size();
    sb->setFavOnly(true);
    h.folder = "";
    sb->addFolder();
    check(lib.folders().size() == 1 && !sb->treeMode(), "+ Folder, cancelled: nothing changes");
    h.folder = dir + "/drums/";
    sb->addFolder();
    r.settle();
    check(lib.folders().size() == 2 && lib.size() == had && sb->treeMode() && tree->count() >= 6 && tree->row(0).name == "drums" && tree->row(0).open && tree->row(0).depth == 0 && tree->selected() == dir + "/drums",
          "a folder inside another one stands at the top too, no sound is twice in the library");
    h.folder = out + "/none";
    sb->addFolder();
    r.settle();
    const int none = tree->rowOf("none");
    check(none >= 0 && tree->row(none).open && none + 1 < tree->count() && tree->row(none + 1).note, "an empty folder says that no sounds are in it");
    lib.addFolder(out + "/none/");
    check(lib.folders().size() == 3, "the same folder twice is one");
    check(lib.rescan() == 12 && lib.size() == had && lib.todo() == 0, "looked through again: every sound once, none listened to anew");
    // ---- a large library: the tree is made once and only the rows in sight are painted
    {
      Library big;
      const std::string root = out + "/big";
      for (int d = 0; d < 40; ++d) {
        fs::create_directories(root + "/pack " + std::to_string(d));
        for (int i = 0; i < 100; ++i) std::fclose(std::fopen((root + "/pack " + std::to_string(d) + "/s" + std::to_string(i) + ".wav").c_str(), "w"));
      }
      auto t1 = std::chrono::steady_clock::now();
      check(big.addFolder(root) == 4000, "a folder of 4000 sounds");
      ui::HeardSound none2;
      FolderTree tr(big, none2, true);
      tr.refresh(SongInfo());
      for (int d = 0; d < 40; ++d) tr.toggle(tr.rowOf("pack " + std::to_string(d)));
      std::printf("     4000 sounds: added and all folded open in %.0f ms\n", secsSince(t1) * 1000);
      check(tr.count() == 4041 && tr.rowOf("pack 2") < tr.rowOf("pack 10"), "every folder folds open, 2 before 10");
    }
  }
  // ---- Where it clipped
  {
    Rig r(760, 480);
    FakeClipHost h;
    log.feed("t3", 1.3f, 9.0);
    log.feed("t4", 1.01f, 30.0);
    log.feed("g1", 1.4f, 17.0);  // a group: named, and in the picture although it has no clips
    View* layer = openClipLog(r.win, log, h);
    r.settle();
    r.png(out + "/where-it-clipped.png");
    std::printf("     Where it clipped: %.2f ms per full frame (760x480)\n", r.msPerFrame());
    View* map = findDesc(layer, "clip map");
    check(map != nullptr, "map shown");
    // rows of 20 from y 18: All drums (it clipped; the quiet group has no row), Drums, Bass, Lead, Pad; then the wave
    SkRect mr = map->winRect();
    auto X = [&](double beat) { return mr.left() + 96 + (float)(beat / 32) * (mr.width() - 96 - 6); };
    const float wave = mr.top() + 18 + 5 * 20 + 8;
    check(std::fabs(mr.height() - (18 + 5 * 20 + 8 + 60 + 4)) < 1, "a row for each track with clips or a place that clipped");
    r.click({X(26), wave + 8});
    check(h.track == "t3" && h.beat == 26, "click a red dot on the wave: go to Lead (" + h.track + " " + std::to_string(h.beat) + ")");
    r.click({X(8.5), mr.top() + 18 + 20 + 10});
    check(h.track == "t1" && h.beat == 8.5, "click the red mark on a clip: go to Drums");
    check(log.chosen() && log.chosen()->track == "t1" && log.chosen()->bar == 3, "the place clicked is the picked one");
    r.click({X(17), wave + 40});
    check(h.track == "g1", "the wave takes the nearest place, a group too");
    r.click({X(5.5), wave + 40});
    check(h.track.empty() && h.beat == 4, "a click beside the dots only moves the playhead to that bar");
    r.win.pointer({PointerEvent::Move, X(26), wave + 8});
    r.settle();
    r.png(out + "/where-it-clipped-hover.png");
    View* why = findDesc(layer, "Why?");
    if (why) r.click(mid(why));
    check(h.asked == "g1", "Why? asks about the picked place");
    View* item = findDesc(layer, "clip Lead bar 3");
    check(item != nullptr, "list row for Lead bar 3");
    if (item) { r.click(mid(item)); check(h.track == "t3" && h.beat == 9 && log.chosen()->track == "t3", "click a list row goes there"); }
    View* clr = findDesc(layer, "Clear");
    r.click(mid(clr));
    r.settle();
    check(log.places().empty() && !log.chosen(), "Clear button");
    r.png(out + "/where-it-clipped-empty.png");
  }

  std::printf("%d checks, %d failed, %.1f s\n", gChecks, gFails, secsSince(t0));
  return gFails ? 1 : 0;
}
