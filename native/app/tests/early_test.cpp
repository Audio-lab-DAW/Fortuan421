// Fortuan Native: recordings that start before Record, and hearing only what an effect changes (Ilja, 24 Dec 2026).
//   fortuan_native_early_test --out DIR        (exit 0 = every check passed; PNGs in DIR)
// The app over the test clock: what it asks 421Thalamus for, where the clip starts, pulling its edge, saving, undo, the
// Difference button and everything that ends it. The sound itself: tools/native-lab/nb_early_check.py, nb_difference_check.py.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "arrange/bar_parts.h"
#include "arrange/takes.h"
#include "core/app_core.h"
#include "devices/catalog.h"
#include "devices/dock.h"
#include "devices/panel.h"
#include "devices/song_link.h"
#include "files/files.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
#include "song/fx_groups.h"
#include "song/input_peak.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
struct TestHost : Host {
  std::string dir, nextSave;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void saveFileDialog(const std::string&, std::function<void(std::string)> done) override { done(nextSave); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
std::string num(double v) { char b[32]; std::snprintf(b, sizeof b, "%.3f", v); return b; }
bool same(double a, double b, double by = 0.02) { return std::fabs(a - b) < by; }
}  // namespace

int main(int argc, char** argv) {
  std::string out = "early-out";
  for (int i = 1; i < argc; ++i) if (std::string(argv[i]) == "--out" && i + 1 < argc) out = argv[++i];
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();
  std::string sent;  // the last line about early sound or the difference
  int lines = 0;
  song::setSimEarly(0, [&](const std::string& l) { sent = l; ++lines; });

  TestHost host;
  host.dir = out + "/state";
  const int W = 1280, H = 800;
  auto app = std::make_unique<AppCore>(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  auto frame = [&] {
    now += 1 / 60.0;
    if (!app->needsFrame(now)) return;
    app->draw(surf->getCanvas(), W, H, 1, now);
    app->frameDone({2.0, -1, 1000 / 60.0});
  };
  auto settle = [&](double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
  auto until = [&](const std::function<bool()>& f, double secs) {
    for (double t = 0; t < secs && !f(); t += 1 / 60.0) { frame(); std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
    return f();
  };
  auto shot = [&](const std::string& name) {
    settle(0.3);
    app->draw(surf->getCanvas(), W, H, 1, now, true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  };
  settle(0.2);
  check(app->openSong(std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab"), "the song opens");
  settle(0.5);
  ui::ArrangeScreen* A = app->arrangement();
  song::Song* S = A->song();
  auto& fr = app->frame();
  files::FileServices& FS = app->fileServices();
  auto clips = [&](const std::string& id) -> const std::vector<song::Clip>& { return A->song()->tracks[(size_t)A->song()->trackIndex(id)].clips; };
  auto audioTrack = [&] { fr.cmds.run("track.newAudio"); settle(0.1); S = A->song(); return S->tracks[(size_t)A->selTrack].id; };
  auto record = [&](double secs) {
    fr.cmds.run("transport.record");
    until([&] { return FS.recording() && A->playing(); }, 2);
    settle(secs);
    fr.cmds.run("transport.record");
    until([&] { return !FS.recording(); }, 2);
    settle(0.2);
    A->stop();
    settle(0.1);
    S = A->song();
  };
  auto steps = [&] { return S->history().undoSteps().size(); };
  auto swipe = [&](SkPoint p, SkPoint q) {  // window points
    const float z = app->ui().zoom();
    p.scale(z);
    q.scale(z);
    app->pointer({PointerEvent::Move, p.x(), p.y()});
    app->pointer({PointerEvent::Down, p.x(), p.y(), 0, 1, 0});
    if (p != q) for (int i = 1; i <= 8; ++i) { app->pointer({PointerEvent::Move, p.x() + (q.x() - p.x()) * i / 8, p.y() + (q.y() - p.y()) * i / 8, 0, 1, 0}); frame(); }
    app->pointer({PointerEvent::Up, q.x(), q.y(), 0, 1, 0});
    settle(0.1);
    S = A->song();
  };
  S->setBpm(120);
  S->setLoop(false, 0, 4);
  A->edited(true);
  app->showDevices(false);

  // ---- 32: what the app asks the engine to keep
  check(FS.earlySeconds() == 30, "30 seconds are kept unless the setting says otherwise");
  check(FS.earlyLine().empty(), "no armed track: nothing is kept");
  const std::string mic = audioTrack();
  A->arm(mic, true);
  settle(0.1);
  check(sent == FS.earlyLine() && sent.find("\"cmd\":\"early\",\"sec\":30") != std::string::npos && sent.find(mic) != std::string::npos, "arming an audio track starts it: " + sent);
  int n0 = lines;
  A->edited(true);
  settle(0.5);
  check(lines == n0, "an edit of the song does not start it again");
  FS.setTrackInput(S->trackIndex(mic), "2");
  settle(0.1);
  check(sent.find("[1,1]") != std::string::npos, "another input: that one is kept: " + sent);
  {  // the input's level under Record before anything records (Ilja, 25 Dec 2026)
    auto* R = A->recordLit();
    auto look = [&](double secs = 0.35) {
      for (double t = 0; t < secs; t += 0.03) { std::this_thread::sleep_for(std::chrono::milliseconds(30)); app->timeUp(); frame(); }
    };
    auto pic = [&](const std::string& name) {
      settle(0.3);
      const SkRect b = R->winRect();
      auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 3, H * 3, SkColorSpace::MakeSRGB()));
      app->draw(s->getCanvas(), W * 3, H * 3, 3, now, true);
      auto img = s->makeImageSnapshot(SkIRect::MakeLTRB((int)(b.left() - 150) * 3, (int)(b.top() - 12) * 3, (int)(b.right() + 60) * 3, (int)(b.bottom() + 12) * 3));
      SkPixmap pm;
      if (img && img->peekPixels(&pm)) { SkFILEWStream f((out + "/" + name + ".png").c_str()); SkPngEncoder::Encode(&f, pm, {}); }
    };
    FS.testInput = 0;
    look();
    check(R->heard() == 0 && R->lit() == 0, "an armed track, silence: an empty strip under Record");
    pic("input-silent");
    FS.testInput = 0.25f;
    look();
    check(same(R->heard(), 0.8, 0.06), "sound comes in: the strip shows it (" + num(R->heard()) + ")");
    pic("input-loud");
    app->appShown(false);
    check(R->heard() < 0 && FS.inputWanted(), "in the background nobody looks");
    look();
    check(R->heard() < 0, "and it stays so");
    app->appShown(true);
    look();
    check(R->heard() > 0.7f, "back in front: it goes on");
    A->arm(mic, false);
    look();
    check(R->heard() < 0 && !FS.inputWanted(), "disarmed, the input is closed: no strip");
    pic("input-closed");
    A->arm(mic, true);
    FS.testInput = -1;
    look();
    check(R->heard() < 0, "an input that did not open: no strip");
    song::inputPeak(song::InReader::Voice, 0.5);
    song::inputPeak(song::InReader::Voice, 0.1);
    check(same(song::inputPeak(song::InReader::Record, 0.2), 0.5, 1e-9) && same(song::inputPeak(song::InReader::Record, 0), 0, 1e-9), "two readers: each gets the loudest since its own last look");
  }
  A->arm(mic, false);
  settle(0.1);
  check(sent == "{\"cmd\":\"early\",\"sec\":0}" && FS.earlyLine().empty(), "disarmed: its memory is given back");

  // ---- a recording with three seconds before it
  A->arm(mic, true);
  song::setSimTakeSeconds(2);
  song::setSimEarly(3, [&](const std::string& l) { sent = l; ++lines; });
  A->locate(100);
  const size_t u0 = steps();
  record(0.4);
  check(clips(mic).size() == 1, "one clip");
  const std::string id = clips(mic).empty() ? "" : clips(mic)[0].id;
  {
    const auto& c = clips(mic)[0];
    check(same(c.start, 100, 0.06) && same(c.len, 4), "it starts where Record was pressed and is as long as what was recorded after it (" + num(c.start) + ", " + num(c.len) + ")");
    check(same(c.off, 6) && same(c.early, 3) && same(c.dur, 5), "three seconds wait before its start (off " + num(c.off) + ", early " + num(c.early) + ", file " + num(c.dur) + " s)");
  }
  check(steps() == u0 + 1, "one undo step");
  check(A->sel.count(id) == 1, "the new clip is selected, so its early sound shows");
  const double at = clips(mic)[0].start;
  A->view().ppb = 40;
  A->view().x0 = 88;
  A->scrollBy(0, A->rowTop(S->trackIndex(mic)) - A->view().y0 - 60);
  settle(0.3);
  shot("early-hidden");
  auto edge = [&](double beat) {
    const SkRect w = A->timeline()->winRect();
    const int t = A->song()->trackIndex(mic);
    return SkPoint{w.left() + A->timeline()->xOf(beat) + 2, w.top() + A->rowTop(t) - A->view().y0 + A->rowHeight(t) - 8};
  };
  const size_t u1 = steps();
  swipe(edge(at), edge(at - 4));
  {
    const auto& c = clips(mic)[0];
    check(clips(mic).size() == 1 && same(c.start, at - 4, 0.15) && same(c.start + c.len, at + 4, 0.05) && same(c.off, 6 - (at - c.start)), "pulling the left edge brings in the sound from before (" + num(c.start) + " to " + num(c.start + c.len) + ", off " + num(c.off) + ")");
    check(steps() == u1 + 1, "in one undo step");
  }
  app->pointer({PointerEvent::Move, 700, 560});
  shot("early-pulled");
  swipe(edge(clips(mic)[0].start), edge(at - 11));
  check(clips(mic)[0].off >= -1e-6 && same(clips(mic)[0].start, at - 6, 0.05), "it stops where the kept sound begins (" + num(clips(mic)[0].start) + ")");
  A->undo();
  A->undo();
  settle(0.1);
  S = A->song();
  check(same(clips(mic)[0].off, 6) && same(clips(mic)[0].start, at), "undo hides it again");

  // ---- saved and opened again
  host.nextSave = out + "/Early.421";
  fr.cmds.run("file.saveAs");
  settle(0.2);
  check(app->openSong(host.nextSave), "the saved song opens");
  settle(0.5);
  A = app->arrangement();
  S = A->song();
  {
    const bool there = S->trackIndex(mic) >= 0 && clips(mic).size() == 1;
    check(there && same(clips(mic)[0].off, 6) && same(clips(mic)[0].early, 3) && same(clips(mic)[0].dur, 5), "a saved song still has the sound from before Record");
  }

  // ---- Record from the song's first beat: there is no place before it, but the sound is kept
  const std::string first = audioTrack();
  A->disarmAll();
  A->arm(first, true);
  A->locate(0);
  record(0.3);
  check(clips(first).size() == 1 && clips(first)[0].start < 0.06 && same(clips(first)[0].early, 3), "recording from the song's start keeps it too");

  // ---- round a loop only the first pass has it
  const std::string loopT = audioTrack();
  A->disarmAll();
  A->arm(loopT, true);
  S->setLoop(true, 200, 204);
  A->edited(true);
  A->locate(200);
  song::setSimTakeSeconds(4);  // two passes of two seconds
  record(0.5);
  {
    const int t = S->trackIndex(loopT);
    const auto sets = takes::of(*S, t);
    check(sets.size() == 1 && sets[0].P.size() == 2 && clips(loopT).size() == 1, "a loop recording still has a take per pass (" + std::to_string(sets.empty() ? 0 : sets[0].P.size()) + ")");
    check(!clips(loopT).empty() && same(clips(loopT)[0].start, 200) && same(clips(loopT)[0].len, 4) && same(clips(loopT)[0].off, 10, 0.1), "and the passes lie where they were played (off " + num(clips(loopT).empty() ? -1 : clips(loopT)[0].off) + ")");
  }
  S->setLoop(false, 0, 4);
  A->edited(true);

  // ---- Keep what was just played
  const std::string kept = audioTrack();
  A->disarmAll();
  A->locate(300);
  check(fr.cmds.run("rec.keepPlayed") && clips(kept).empty(), "nothing armed: it only says so");
  A->arm(kept, true);
  settle(0.1);
  const size_t u2 = steps();
  fr.cmds.run("rec.keepPlayed");
  settle(0.3);
  S = A->song();
  check(clips(kept).size() == 1 && same(clips(kept)[0].start, 300) && same(clips(kept)[0].len, 6) && steps() == u2 + 1, "it becomes a clip at the cursor, in one undo step (" + std::to_string(clips(kept).size()) + " clips, " + std::to_string(steps() - u2) + " steps)");
  A->undo();
  settle(0.1);
  S = A->song();
  check(clips(kept).empty(), "undo takes it away");

  // ---- the setting
  fr.prefs.set("rec.early", frame::Json("10"));
  FS.syncEarly();
  settle(0.1);
  check(sent.find("\"sec\":10") != std::string::npos, "ten seconds: " + sent);
  fr.prefs.set("rec.early", frame::Json("0"));
  FS.syncEarly();
  settle(0.1);
  check(sent == "{\"cmd\":\"early\",\"sec\":0}", "off: nothing is kept");
  A->locate(320);
  song::setSimTakeSeconds(2);
  record(0.3);
  check(clips(kept).size() == 1 && clips(kept)[0].early == 0 && clips(kept)[0].off == 0, "and a recording has only what came after Record");
  A->disarmAll();
  fr.prefs.set("rec.early", frame::Json("30"));

  // ---- 34: Difference
  dev::DevicesDock* D = app->devicesDock();
  app->showDevices(true);
  const int ti = S->trackIndex(kept);
  S->editTrack(ti, "Effects", [&](fm::Value& t) {
    const auto& C = dev::Catalog::get();
    t = fm::objWith(t, fm::key("fx"), fm::makeArr({dev::newFx(*C.fx("eq"), "d1"), dev::newFx(*C.fx("comp"), "d2")}));
    return true;
  });
  A->edited(true);
  A->select({}, false);  // a selected clip shows its own page
  A->selectTrack(ti);
  D->showClip(false);
  settle(0.5);
  std::function<dev::IconButton*(ui::View*)> delta = [&](ui::View* v) -> dev::IconButton* {
    if (v->hidden()) return nullptr;
    if (v->tip.rfind("Difference:", 0) == 0) return static_cast<dev::IconButton*>(v);
    for (auto& k : v->children()) if (auto* b = delta(k.get())) return b;
    return nullptr;
  };
  auto button = [&](const char* fx) { auto* p = D->chain()->panel(fx); return p ? delta(p) : nullptr; };
  auto press = [&](const char* fx) {
    auto* b = button(fx);
    if (!b) { check(false, std::string("the Difference button of ") + fx); return; }
    const SkRect r = b->winRect();
    swipe({r.centerX(), r.centerY()}, {r.centerX(), r.centerY()});
  };
  auto lit = [&](const char* fx) { auto* b = button(fx); return b && b->on; };
  auto isOff = [&] { return !D->differs() && sent.find("\"on\":false") != std::string::npos; };
  check(button("d1") && button("d2") && !lit("d1") && !lit("d2"), "every effect has the button, none is lit");
  const std::string scene = S->sceneJson(48000, ""), live = S->sceneJsonLive(48000, "");
  const size_t u3 = steps();
  press("d1");
  check(lit("d1") && !lit("d2") && D->differs(kept, "d1") && sent.find("\"cmd\":\"difference\"") != std::string::npos && sent.find("\"i\":0,\"fx\":\"d1\",\"on\":true") != std::string::npos, "a click lights it and tells the engine: " + sent);
  shot("difference-on");
  D->listenDifference("d2");  // its button lies outside the window
  settle(0.1);
  check(!lit("d1") && lit("d2") && sent.find("\"i\":1,\"fx\":\"d2\",\"on\":true") != std::string::npos, "another effect: only that one, one at a time");
  check(steps() == u3 && S->sceneJson(48000, "") == scene && S->sceneJsonLive(48000, "") == live, "it is no edit: the song and an export know nothing of it");
  D->listenDifference("d2");
  settle(0.1);
  check(!lit("d2") && isOff(), "a second click brings the song back");
  auto ends = [&](const std::string& what, const std::function<void()>& f, const std::function<void()>& back) {
    D->listenDifference("d2");
    settle(0.1);
    const bool was = D->differs();
    f();
    settle(0.2);
    S = A->song();
    check(was && isOff(), what + " ends it");
    back();
    settle(0.3);
    S = A->song();
  };
  auto effect = [&](const char* k, bool v) {
    S->editTrack(S->trackIndex(kept), "On", [&](fm::Value& t) {
      const fm::Value F = t.get("fx");
      t = fm::objWith(t, fm::key("fx"), fm::makeArr({F.at(0), fm::objWith(F.at(1), fm::key(k), fm::Value::boolean(v))}));
      return true;
    });
    A->edited(true);
  };
  ends("another track", [&] { A->selectTrack(0); }, [&] { A->selectTrack(S->trackIndex(kept)); });
  ends("folding the devices away", [&] { D->setFolded(true); }, [&] { D->setFolded(false); });
  ends("switching the effect off", [&] { effect("on", false); }, [&] { effect("on", true); });
  S->editTrack(S->trackIndex(kept), "Group", [&](fm::Value& t) {
    const fm::Value F = t.get("fx");
    song::FxTag g;
    g.id = "g1";
    g.name = "Group";
    t = fm::objWith(t, fm::key("fx"), fm::makeArr({song::fxTagged(F.at(0), g), song::fxTagged(F.at(1), g)}));
    return true;
  });
  A->edited(true);
  settle(0.2);
  ends("folding the group it is in", [&] { D->foldGroup("g1"); }, [] {});
  D->listenDifference("d2");
  settle(0.2);
  check(D->differs(kept, "d2") && button("d2"), "in a folded group: the group opens, so the button that ends it shows");
  D->endDifference();
  ends("saving the song", [&] { check(fr.cmds.run("project.save"), "Save runs"); }, [] {});
  D->listenDifference("d1");
  settle(0.1);
  effect("on", false);  // the effect after it
  settle(0.2);
  check(D->differs(kept, "d1"), "a change of another effect leaves it on");
  D->endDifference();
  D->listenDifference("d2");
  settle(0.1);
  check(!D->differs(), "an effect that is off has no difference to hear");
  effect("on", true);
  settle(0.2);
  ends("deleting the effect", [&] {
    S->editTrack(S->trackIndex(kept), "Delete", [&](fm::Value& t) { t = fm::objWith(t, fm::key("fx"), fm::makeArr({t.get("fx").at(0)})); return true; });
    A->edited(true);
  }, [] {});
  A->selectTrack(S->trackIndex(kept));
  fr.cmds.run("fx.difference");
  settle(0.1);
  check(D->differs(kept, "d1") && lit("d1"), "the command: the selected track's last effect");
  fr.cmds.run("fx.difference");
  settle(0.1);
  check(isOff(), "and again: the song");
  D->listenDifference("d1");
  settle(0.1);
  app->openSong(std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab");
  settle(0.5);
  check(!D->differs(), "another song: off");

  song::setSimEarly(0);
  std::printf("%s\n", gFails ? (std::to_string(gFails) + " checks failed").c_str() : "all checks passed");
  return gFails ? 1 : 0;
}
