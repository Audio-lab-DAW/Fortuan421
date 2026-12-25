// Fortuan Native: the metronome's menu and tap tempo (Ilja, 24 Dec 2026), headless in the whole app. A right-click on the
// metronome opens the menu over the bar; "Advanced" opens the rest beside it and the everyday part does not move; the
// count-in, the accents, the levels, silent bars and tap tempo reach the settings and the engine's click line; the
// right-click on the tempo has a tap row that stays open. Pictures of the menu at twice the size.
//   fortuan_native_metro_test --out DIR [--theme ID]
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>

#include "arrange/bar_parts.h"
#include "cmds/metronome.h"
#include "core/app_core.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "song/engine.h"

namespace fs = std::filesystem;
using namespace fn;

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
constexpr float kScale = 2;
struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  int W = 0, H = 0;
  double now = 0;
  void size(int w, int h) { W = int(w * kScale); H = int(h * kScale); surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB())); }
  int frames(int n) {
    int drawn = 0;
    for (int i = 0; i < n; ++i) {
      now += 1 / 60.0;
      if (!app->needsFrame(now)) continue;
      app->draw(surf->getCanvas(), W, H, kScale, now);
      app->frameDone({2.0, -1, 16.7});
      ++drawn;
    }
    return drawn;
  }
  void png(const std::string& p, SkRect r = SkRect::MakeEmpty()) {  // r in points; empty = everything
    SkFILEWStream f(p.c_str());
    SkPixmap m, part;
    if (!surf->peekPixels(&m)) return;
    SkIRect px = SkRect::MakeLTRB(r.left() * kScale, r.top() * kScale, r.right() * kScale, r.bottom() * kScale).roundOut();
    if (r.isEmpty() || !px.intersect(SkIRect::MakeWH(W, H)) || !m.extractSubset(&part, px)) part = m;
    SkPngEncoder::Encode(&f, part, {});
  }
  void press(SkPoint p, int button = 0) {
    PointerEvent e;
    e.x = p.x(); e.y = p.y(); e.button = button; e.clicks = 1;
    e.kind = PointerEvent::Move; app->pointer(e);
    e.kind = PointerEvent::Down; app->pointer(e);
    e.kind = PointerEvent::Up; app->pointer(e);
    frames(6);
  }
  void away() { PointerEvent e; e.kind = PointerEvent::Move; e.x = 700; e.y = 300; app->pointer(e); frames(20); }
  void rest(SkPoint p, int n = 30) { PointerEvent e; e.kind = PointerEvent::Move; e.x = p.x(); e.y = p.y(); app->pointer(e); frames(n); }  // the pointer lies there
};
SkPoint mid(const ui::View* v) { SkRect r = v->winRect(); return {r.centerX(), r.centerY()}; }
}  // namespace


namespace {
int count(const std::string& s, const std::string& what) {
  int n = 0;
  for (size_t at = s.find(what); at != std::string::npos; at = s.find(what, at + what.size())) ++n;
  return n;
}
// the clicks of a line: "at":"..." alone
std::string ats(const std::string& line) {
  const size_t a = line.find("\"at\":\"");
  if (a == std::string::npos) return {};
  const size_t e = line.find('"', a + 6);
  return line.substr(a + 6, e - a - 6);
}
}  // namespace

int main(int argc, char** argv) {
  std::string theme, out = "metro-out", song = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i + 1 < argc; i += 2) {
    const std::string a = argv[i];
    if (a == "--out") out = argv[i + 1]; else if (a == "--song") song = argv[i + 1]; else if (a == "--theme") theme = argv[i + 1];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");

  // ---- the click itself (cmds/metronome.h), without the app
  {
    using cmds::Metro;
    Metro m;
    const std::string plain = cmds::clickLine(8, 0.5);
    check(ats(plain) == "0:2,1:1,2:1,3:1,4:2,5:1,6:1,7:1" && plain.find("\"s3\"") == std::string::npos && plain.find("\"s4\"") == std::string::npos,
          "as it comes: an accent on the first beat, a click on the others, two sounds as before");
    check(cmds::clickLine(8, 0.5, nullptr, nullptr, &m) == plain, "the default settings give the same line");
    m.rhythm = "8";
    std::string l = cmds::clickLine(4, 0.5, nullptr, nullptr, &m);
    check(count(ats(l), ":4") == 4 && l.find("\"s4\"") != std::string::npos && ats(l).find("0.500000:4") != std::string::npos, "eighths: a softer click between the beats, with its own sound (" + ats(l) + ")");
    m.rhythm = "16";
    check(count(ats(cmds::clickLine(4, 0.5, nullptr, nullptr, &m)), ":4") == 12, "sixteenths: three between every two beats");
    m.rhythm = "8t";
    check(count(ats(cmds::clickLine(4, 0.5, nullptr, nullptr, &m)), ":4") == 8, "triplets: two between every two beats");
    m.rhythm = "beat";
    check(Metro::usual(4, 4) == "2111" && Metro::usual(3, 4) == "211" && Metro::usual(6, 8) == "233133" && Metro::usual(12, 8) == "233133133133", "the usual accents: 4/4, 3/4, and 6/8 and 12/8 in threes");
    m.pattern = m.withLevels(4, 4, "2031");
    check(m.levels(4, 4) == "2031" && m.levels(3, 4) == "211", "accents set by hand belong to their time signature");
    l = cmds::clickLine(4, 0.5, nullptr, nullptr, &m);
    check(ats(l) == "0:2,2:3,3:1" && l.find("\"s3\"") != std::string::npos, "a silent beat is left out, a soft one has its own sound (" + ats(l) + ")");
    m.pattern = m.withLevels(4, 4, "");
    check(m.pattern.empty() && m.levels(4, 4) == "2111", "and the usual ones come back");
    m.mute = 1;
    m.every = 2;
    l = ats(cmds::clickLine(16, 0.5, nullptr, nullptr, &m));
    check(l == "0:2,1:1,2:1,3:1,4:2,5:1,6:1,7:1,12:2,13:1,14:1,15:1", "practice: two bars of clicks, one silent bar, and again (" + l + ")");
    m = Metro();
    for (const char* s : {"click", "wood", "beep", "sticks", "bell"}) {
      m.sound = s;
      const std::vector<float> a = m.click(2), b = m.click(1);
      float pa = 0, pb = 0;
      for (float v : a) pa = std::max(pa, std::fabs(v));
      for (float v : b) pb = std::max(pb, std::fabs(v));
      check(!a.empty() && a.size() <= 48000 / 4 && pa > 0.5f && pa <= 0.91f && pb < pa && pb > 0.3f, std::string("sound ") + s + ": short, the accent the loudest (" + std::to_string(pa) + ", " + std::to_string(pb) + ")");
    }
    m.accent = 0;
    float p0 = 0;
    for (float v : m.click(2)) p0 = std::max(p0, std::fabs(v));
    check(p0 == 0, "a level of 0 is silent");
    m = Metro();
    const cmds::CountIn c = cmds::countInLine(m, 2, 3, 4, 120, true);
    check(std::fabs(c.ms - 3000) < 1 && count(c.line, ":2") == 2, "count-in: two bars of 3/4 at 120 are three seconds, each bar with its accent");
    check(cmds::countInLine(m, 1, 4, 4, 120, false).line.find("\"at\":\"\"") != std::string::npos || cmds::countInLine(m, 1, 4, 4, 120, false).line.empty() || count(cmds::countInLine(m, 1, 4, 4, 120, false).line, ":1") == 0,
          "count-in without clicks counts in silence");
    cmds::TapTempo t;
    check(t.tap(10.0, true) == 0, "tap tempo: the first tap sets nothing");
    check(t.tap(10.5, true) == 120 && t.tap(11.01, true) == 119 && t.tap(11.5, true) == 120, "taps half a second apart: 120 BPM, whole numbers");
    check(t.count(11.6) == 4 && t.count(15.0) == 0, "after a pause the taps start anew");
    cmds::TapTempo u;
    u.tap(0, false); u.tap(0.47, false);
    const double d = u.tap(0.94, false);
    check(std::fabs(d - 127.7) < 0.05, "with decimals: one decimal (" + std::to_string(d) + ")");
    check(u.tap(5, false) == 0 && std::fabs(u.tap(7.9, false) - 20.7) < 0.05, "a long break starts anew; slow taps count (20 BPM and up)");
    for (double gap : {0.8, 1.0, 1.17, 1.3, 2.0, 2.9}) {
      cmds::TapTempo w;
      for (int i = 0; i < 4; ++i) w.tap(i * 0.4, true);
      double got[4];
      for (int i = 0; i < 4; ++i) got[i] = w.tap(1.2 + gap + i * 0.5, true);
      check(got[0] == 0 && got[1] == 120 && got[2] == 120 && got[3] == 120, "a short break (" + std::to_string(gap) + " s) between two tempos is no beat: 150, then 120 at once (" + std::to_string(got[1]) + ")");
    }
  }

  // ---- the app
  song::setSimMeters(true);
  Rig r;
  r.host.dir = out + "/state";
  r.size(1440, 860);
  r.app = std::make_unique<AppCore>(r.host, 0, false);
  if (!theme.empty()) r.app->frame().prefs.set("look.theme", frame::Json(theme));
  r.frames(10);
  check(r.app->openSong(song), "the song opens");
  r.frames(20);
  ui::ArrangeScreen* A = r.app->arrangement();
  song::Song* S = A->song();
  frame::Prefs& P = r.app->frame().prefs;
  ui::MetroButton* K = A->metronomeButton();
  auto part = [&](const char* w) { ui::View* v = A->metroPart(w); check(v != nullptr, std::string("the menu has: ") + w); return v; };
  auto shot = [&](const std::string& name) {
    if (!A->metroPop()) return;
    r.frames(30);
    SkRect q = A->metroPop()->winRect();
    q.join(A->transportRow()->winRect());
    q.outset(10, 10);
    q.fLeft = std::max(0.f, A->metroPop()->winRect().left() - 240);
    q.fRight = std::min(1440.f, A->metroPop()->winRect().right() + 240);
    r.png(out + "/" + name + ".png", q);
  };
  // taps on a spot, `ms` apart by the wall clock (drawing between them takes its own time). A machine too busy to keep that
  // pace taps later: the tempo the taps really had comes back
  auto taps = [&](SkPoint at, int n, int ms) {
    auto t = std::chrono::steady_clock::now(), first = t, last = t;
    for (int i = 0; i < n; ++i) {
      std::this_thread::sleep_until(t);
      last = std::chrono::steady_clock::now();
      if (!i) first = last;
      PointerEvent e;
      e.x = at.x(); e.y = at.y(); e.button = 0; e.clicks = 1;
      e.kind = PointerEvent::Move; r.app->pointer(e);
      e.kind = PointerEvent::Down; r.app->pointer(e);
      e.kind = PointerEvent::Up; r.app->pointer(e);
      t += std::chrono::milliseconds(ms);
    }
    r.frames(6);
    return 60.0 * (n - 1) / std::chrono::duration<double>(last - first).count();
  };
  const bool was = A->cmdOn("transport.metronome");
  P.set("midi.clickAdvanced", frame::Json(false));

  // the menu opens over the button, simple
  r.press(mid(K), 1);
  ui::View* pop = A->metroPop();
  check(pop != nullptr && !A->metroAdvanced(), "a right-click on the metronome opens its menu, simple first");
  if (!pop) { std::printf("%d failed\n", gFails + 1); return 1; }
  check(A->cmdOn("transport.metronome") == was, "and does not switch the metronome");
  const SkRect p0 = pop->winRect(), kb = K->winRect();
  check(p0.bottom() <= kb.top() && p0.bottom() > kb.top() - 12 && p0.left() >= 0 && p0.left() <= kb.left() && p0.right() >= kb.right() && p0.top() >= 0, "it stands right over the button, inside the window");
  check(p0.width() < 300 && p0.height() < 260, "the simple menu is small (" + std::to_string((int)p0.width()) + " x " + std::to_string((int)p0.height()) + ")");
  check(part("more")->hidden(), "the advanced part is not there yet");
  shot("1-simple");
  {  // nothing here runs a clock
    r.away();
    r.frames(120);
    check(r.frames(60) == 0 || A->playing(), "open and at rest it asks for no frame");
  }

  // on / off, volume, sound
  r.press(mid(part("on")));
  check(A->cmdOn("transport.metronome") != was, "its first row switches the metronome");
  if (!A->cmdOn("transport.metronome")) r.press(mid(part("on")));
  const int heard0 = A->engine().previewsPlayed;
  {
    ui::View* v = part("Volume");
    const SkRect b = v->winRect();
    r.press({b.right() - 40, b.centerY()});
    check(P.number("midi.clickVolume") > 70 && P.number("midi.clickVolume") <= 100, "Volume: a press on its bar sets it (" + std::to_string(P.number("midi.clickVolume")) + ")");
    check(A->engine().previewsPlayed > heard0, "and the click is heard once at that level");
    check(A->engine().lastClick.find("\"gain\"") != std::string::npos && A->engine().lastClick.size() < 80, "the engine gets the level alone, no new set of clicks");
    P.set("midi.clickVolume", frame::Json(40.0));
    r.frames(4);
    check(std::fabs(static_cast<ui::Slider*>(v)->value() - 0.4f) < 0.01f, "a change made elsewhere (Settings) shows in the open menu");
    P.reset("midi.clickVolume");
  }
  {
    ui::View* v = part("Sound");
    const SkRect b = v->winRect();
    r.press({b.right() - 12, b.centerY()});
    check(P.text("midi.clickSound") == "bell", "Sound: the last block is the bell (" + P.text("midi.clickSound") + ")");
    check(A->engine().lastClick.find("\"hi\"") != std::string::npos, "the engine gets the new sounds");
    P.reset("midi.clickSound");
  }
  {  // the count-in: off or its bars
    ui::View* v = part("count");
    const SkRect b = static_cast<ui::Slider*>(v)->bar().makeOffset(v->winRect().left(), v->winRect().top());
    P.set("midi.countIn", frame::Json(false));
    r.press({b.left() + b.width() * 0.5f, b.centerY()});
    check(P.flag("midi.countIn") && P.text("midi.countBars") == "2", "Count-in bars: a press on 2 switches the count-in on with two bars (" + P.text("midi.countBars") + ")");
    r.press({b.right() - 6, b.centerY()});
    check(P.flag("midi.countIn") && P.text("midi.countBars") == "4", "on 4: four bars");
    r.press({b.left() + 6, b.centerY()});
    check(!P.flag("midi.countIn") && P.text("midi.countBars") == "4", "on Off: no count-in, the length is kept");
    r.app->frame().cmds.run("transport.countIn");
    r.frames(4);
    check(std::fabs(static_cast<ui::Slider*>(v)->value() - 1.f) < 0.01f, "the count-in switched by its command shows in the menu");
    r.app->frame().cmds.run("transport.countIn");
    P.reset("midi.countBars");
  }

  // tap tempo on the pad
  {
    ui::View* v = part("tap");
    const double bpm0 = S->bpm;
    const size_t layers0 = r.app->ui().layers().size();
    const double tapped = taps(mid(v), 4, 400);
    check(std::fabs(S->bpm - tapped) < 12 && S->bpm == std::round(S->bpm), "the tap pad: four taps 0.4 s apart set about 150 BPM, a whole number (" + std::to_string(S->bpm) + ", tapped " + std::to_string(tapped) + ")");
    check(r.app->ui().layers().size() == layers0 && A->metroPop(), "the menu stays open and no notice comes while tapping there");
    shot("2-tapped");
    A->setBpm(bpm0);
  }

  // Advanced: the menu grows to the right, the everyday part stays where it is
  const SkRect e0 = part("easy")->winRect(), t0 = part("tap")->winRect();
  r.press(mid(part("advanced")));
  r.frames(30);
  check(A->metroAdvanced() && !part("more")->hidden() && P.flag("midi.clickAdvanced"), "Advanced opens the second part, and that is remembered");
  const SkRect p1 = A->metroPop()->winRect(), e1 = part("easy")->winRect(), t1 = part("tap")->winRect();
  check(std::fabs(e1.left() - e0.left()) < 0.5f && std::fabs(e1.bottom() - e0.bottom()) < 0.5f && std::fabs(t1.top() - t0.top()) < 0.5f,
        "the everyday part does not move (" + std::to_string(e1.left() - e0.left()) + ", " + std::to_string(e1.bottom() - e0.bottom()) + ")");
  check(p1.width() > p0.width() + 250 && p1.bottom() == p0.bottom() && p1.left() == p0.left() && p1.top() == p0.top() && p1.right() <= 1440, "the menu grew to the right only, still on its button (" + std::to_string(p0.left()) + " " + std::to_string(p0.width()) + " -> " + std::to_string(p1.left()) + " " + std::to_string(p1.width()) + ")");
  const SkRect m1 = part("more")->winRect();
  check(m1.left() > e1.right() && m1.right() <= p1.right() && m1.top() >= p1.top() && m1.bottom() <= p1.bottom(), "the advanced part stands beside it, inside the menu");
  shot("3-advanced");

  // the accents of the bar
  {
    ui::View* v = part("beats");
    const SkRect b = v->winRect();
    auto beat = [&](int i, int n) { const float l = b.left() + 80, e = b.right() - 34; return SkPoint{l + (e - l) * (i + 0.5f) / n, b.centerY()}; };
    P.reset("midi.clickPattern");
    r.press(beat(2, 4));
    check(P.text("midi.clickPattern") == "4/4=2131", "Accents: a click on beat 3 makes it soft (" + P.text("midi.clickPattern") + ")");
    r.press(beat(2, 4));
    check(P.text("midi.clickPattern") == "4/4=2101", "again: silent");
    check(ats(A->engine().lastClick).rfind("0:2,1:1,3:1,4:2", 0) == 0, "the engine's clicks leave that beat out (" + ats(A->engine().lastClick).substr(0, 24) + ")");
    r.press(beat(2, 4));
    check(P.text("midi.clickPattern") == "4/4=2121", "again: an accent");
    shot("4-accents");
    r.press(beat(2, 4), 1);
    check(P.text("midi.clickPattern").empty(), "a right-click brings the usual accents back");
  }
  {  // between the beats, levels, practice
    ui::View* v = part("Rhythm");
    const SkRect b = static_cast<ui::Slider*>(v)->bar().makeOffset(v->winRect().left(), v->winRect().top());
    r.press({b.left() + b.width() * 0.375f, b.centerY()});
    check(P.text("midi.clickRhythm") == "8", "Between: 1/8 (" + P.text("midi.clickRhythm") + ")");
    check(ats(A->engine().lastClick).rfind("0:2,0.500000:4,1:1", 0) == 0 || ats(A->engine().lastClick).rfind("0.000000:2,0.500000:4", 0) == 0, "the engine clicks between the beats (" + ats(A->engine().lastClick).substr(0, 30) + ")");
    P.reset("midi.clickRhythm");
    ui::View* mute = part("Mute");
    ui::View* every = part("Every");
    check(!every->enabled(), "After every: grey while there are no silent bars");
    const SkRect mb = static_cast<ui::Slider*>(mute)->bar().makeOffset(mute->winRect().left(), mute->winRect().top());
    r.press({mb.left() + mb.width() * 0.375f, mb.centerY()});
    check(P.text("midi.clickMute") == "1" && every->enabled(), "Silent bars: 1, and After every wakes up");
    ui::View* acc = part("Accent");
    const SkRect ab = acc->winRect();
    r.press({ab.left() + ab.width() * 0.7f, ab.centerY()});
    check(P.number("midi.clickAccent") < 100 && P.number("midi.clickAccent") > 20, "Accent level: set by its bar (" + std::to_string(P.number("midi.clickAccent")) + ")");
  }
  {  // Reset
    P.set("midi.clickPitch", frame::Json(5.0));
    P.set("midi.tapWhole", frame::Json(false));
    A->metro.reset();
    r.frames(4);
    check(P.number("midi.clickAccent") == 100 && P.text("midi.clickMute") == "0" && P.number("midi.clickPitch") == 0 && P.flag("midi.tapWhole") && P.flag("midi.clickAdvanced"),
          "Reset: every setting of the click as it came; the menu stays open as it is");
    check(!part("Every")->enabled(), "and the menu shows it");
  }

  // it closes and comes back as it was left
  r.app->key({true, false, Key::Escape, 0});
  r.frames(10);
  check(!A->metroPop(), "Escape closes the menu");
  r.press(mid(K), 1);
  check(A->metroPop() && A->metroAdvanced(), "it opens again with the advanced part, as it was left");
  if (A->metroPop()) check(std::fabs(A->metroPop()->winRect().bottom() - p0.bottom()) < 0.5f && A->metroPop()->winRect().top() >= 0, "and stands over the button again");
  r.press(mid(K), 1);
  check(!A->metroPop(), "a second right-click closes it");
  r.press(mid(K), 1);
  r.press({400, 300});
  check(!A->metroPop(), "a click beside it closes it");
  r.app->frame().cmds.run("transport.metronomeMenu");
  r.frames(6);
  check(A->metroPop() != nullptr, "the command Metronome settings opens it too");
  r.app->frame().cmds.run("transport.metronomeMenu");
  r.frames(6);

  // the count-in only before a recording
  {
    P.set("midi.countIn", frame::Json(true));
    P.set("midi.countBars", frame::Json(std::string("1")));
    P.set("midi.countWhen", frame::Json(std::string("rec")));
    check(A->countIn && A->countIn() == 0, "Count-in before recording only: a plain play starts at once");
    P.set("midi.countWhen", frame::Json(std::string("both")));
    check(A->countIn() > 0, "before playing and recording: it counts in");
    P.set("midi.countIn", frame::Json(false));
  }

  // the tempo's right-click: tap tempo as a row that stays open
  {
    const double bpm0 = S->bpm;
    ui::View* T = A->tempoField();
    const size_t layers0 = r.app->ui().layers().size();
    r.press(mid(T), 1);
    check(r.app->ui().layers().size() == layers0 + 1, "a right-click on the tempo opens its menu");
    if (r.app->ui().layers().size() == layers0 + 1) {
      ui::View* menu = r.app->ui().layers().back();
      const SkRect mr = menu->winRect();
      const SkPoint row{mr.left() + 60, mr.top() + 4 + 18};
      check(!mr.intersects(T->winRect()), "the menu does not cover the tempo: the taps show there");
      r.frames(20);
      r.png(out + "/5-tempo-menu.png", SkRect::MakeLTRB(mr.left() - 200, mr.top() - 10, mr.right() + 200, A->transportRow()->winRect().bottom()));
      const double tapped = taps(row, 4, 500);
      check(std::fabs(S->bpm - tapped) < 8 && S->bpm == std::round(S->bpm), "its first row is Tap tempo: four clicks half a second apart set about 120 BPM (" + std::to_string(S->bpm) + ", tapped " + std::to_string(tapped) + ")");
      check(std::fabs(A->tempoField()->value() - S->bpm) < 1e-6, "the number in the bar shows the tapped tempo at once (" + std::to_string(A->tempoField()->value()) + ")");
      { const auto ls = r.app->ui().layers(); check(std::find(ls.begin(), ls.end(), menu) != ls.end(), "and the menu stays open for the next tap"); }
      r.png(out + "/6-tempo-menu-tapped.png", SkRect::MakeLTRB(mr.left() - 200, mr.top() - 60, mr.right() + 200, A->transportRow()->winRect().bottom() + 4));
      r.app->key({true, false, Key::Escape, 0});
      r.frames(10);
    }
    A->setBpm(bpm0);
  }

  // another time signature: its own beats
  {
    S->sigs.set(7, 8, {});
    r.press(mid(K), 1);
    r.frames(10);
    check(A->metroPop() && A->metroAdvanced(), "the menu in a song in 7/8");
    shot("7-seven-eight");
    r.app->key({true, false, Key::Escape, 0});
    r.frames(10);
  }
  P.set("midi.metronome", frame::Json(was));
  std::printf("%s (%d failed)\n", gFails ? "FAILED" : "all passed", gFails);
  return gFails ? 1 : 0;
}
