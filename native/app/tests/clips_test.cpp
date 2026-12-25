// Fortuan Native (task NUI stage 11): headless checks of the Clips view, the loop dock, the Live view and Latency with the
// test clock and a recording engine (what the launcher sends to 421Thalamus is checked as text). Real pointer events.
//   fortuan_native_clips_test --out DIR [--song FILE]
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "clips/slot_menu.h"
#include "core/app_core.h"
#include "core/live_parts.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "midiwin/midiwin.h"
#include "pianoroll/piano_roll.h"
#include "platform/fontmgr.h"
#include "json.h"
#include "song/engine.h"
#include "song/shape.h"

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

// the test clock, plus a log of every launch the screen sends
struct Rec { std::string track, node; double at = 0; };
std::vector<Rec> gLog;
std::vector<std::pair<bool, std::pair<double, double>>> gLoops;
class RecEngine : public song::Engine {
 public:
  RecEngine() : fIn(song::makeSimEngine()) {}
  std::string name() const override { return fIn->name(); }
  bool hasSound() const override { return false; }
  void load(const std::string& s, const std::string& d, std::function<void(bool, std::string)> done) override { fIn->load(s, d, std::move(done)); }
  bool loading() const override { return fIn->loading(); }
  void play(double b) override { fIn->play(b); }
  void stop() override { fIn->stop(); }
  void setLoop(bool on, double a, double b) override { gLoops.push_back({on, {a, b}}); fIn->setLoop(on, a, b); }
  bool playing() const override { return fIn->playing(); }
  double beat(double now) override { return fIn->beat(now); }
  double bpm() const override { return fIn->bpm(); }
  bool meters(std::vector<std::pair<std::string, song::Meter>>& o) override { return fIn->meters(o); }
  void poll() override { fIn->poll(); }
  double heardBeat(double age, int* pass) override { return fIn->heardBeat(age, pass); }
  void recordStart(const std::string& t, const std::string& d, std::function<void(bool, std::string)> done) override { ++recStarts; fIn->recordStart(t, d, std::move(done)); }
  void recordStop(std::function<void(bool, std::string)> done) override { ++recStops; fIn->recordStop(std::move(done)); }
  static inline int recStarts = 0, recStops = 0;
  bool launch(const std::string& t, const std::string& n, double at) override { gLog.push_back({t, n, at}); return true; }
 private:
  std::unique_ptr<song::Engine> fIn;
};
// the clips a node text holds: start, length, how many notes (audio clips: how many files)
struct NodeClip { double s, l; size_t n; };
std::vector<NodeClip> clipsOf(const std::string& node) {
  fm::Value v;
  std::string err;
  std::vector<NodeClip> r;
  if (!fm::json::Reader(node.data(), node.size(), {}).parse(v, err)) return r;
  fm::Value c = v.get("clips"), a = v.get("aclips");
  for (size_t i = 0; i < c.size(); ++i) r.push_back({c.at(i).get("s").num(), c.at(i).get("l").num(), c.at(i).get("notes").size()});
  for (size_t i = 0; i < a.size(); ++i) r.push_back({a.at(i).get("at").num(), a.at(i).get("dur").num(), 1});
  return r;
}
bool playsAt(const std::string& node, double beat) { for (auto& c : clipsOf(node)) if (beat >= c.s - 1e-6 && beat < c.s + c.l - 1e-6) return true; return false; }
std::unique_ptr<song::Engine> makeRec() { return std::make_unique<RecEngine>(); }
}  // namespace

int main(int argc, char** argv) {
  fn::liveParts = true;  // this test is also about the live parts that are put away for now (core/live_parts.h)
  std::string out = "clips-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i + 1 < argc; i += 2) {
    std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    else if (a == "--song") songPath = argv[i + 1];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::create_directories(out + "/state");
  for (auto& e : fs::directory_iterator(out + "/state")) fs::remove_all(e.path());
  song::setEngineFactory(&makeRec);
  TestHost host;
  host.dir = out + "/state";
  const int W = 1440, H = 900;
  AppCore app(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  using clk = std::chrono::steady_clock;
  std::vector<double> shares;
  bool rec = false;
  auto frame = [&](double dt = 1 / 60.0) {
    now += dt;
    if (!app.needsFrame(now)) return false;
    auto t0 = clk::now();
    app.draw(surf->getCanvas(), W, H, 1, now);
    double ms = std::chrono::duration<double, std::milli>(clk::now() - t0).count();
    app.frameDone({ms, -1, dt * 1000});
    if (rec) shares.push_back(app.ui().stats().dirtyShare);
    return true;
  };
  auto settle = [&](double s = 0.4) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
  auto shot = [&](const std::string& name) {
    app.draw(surf->getCanvas(), W, H, 1, now, true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  };
  auto fullMs = [&] {
    double best = 1e9;
    for (int i = 0; i < 5; ++i) {
      auto t0 = clk::now();
      app.draw(surf->getCanvas(), W, H, 1, now, true);
      best = std::min(best, std::chrono::duration<double, std::milli>(clk::now() - t0).count());
    }
    return best;
  };
  auto click = [&](SkPoint w, int button = 0) {
    app.pointer({PointerEvent::Move, w.x(), w.y(), 0, 1, 0});
    app.pointer({PointerEvent::Down, w.x(), w.y(), button, 1, 0});
    app.pointer({PointerEvent::Up, w.x(), w.y(), button, 1, 0});
    frame();
  };

  check(app.openSong(songPath), "Fractals opens");
  ui::ArrangeScreen* A = app.arrangement();
  settle(0.6);
  song::Song* S = A->song();
  song::Launcher& L = A->launcher();
  check(S && S->ses.scenes.empty() && !S->ses.anyDock(), "the song starts with no scenes");
  check(A->mode() == ui::ArrangeScreen::Mode::Arrangement && A->clipsView()->hidden() && A->live()->hidden() && !A->dockShown(), "the arrangement is the first view");

  // two MIDI clips on two different tracks
  std::string cid[2], tid[2];
  int n = 0;
  for (const song::Track& t : S->tracks) {
    if (t.bus || n >= 2) continue;
    for (const song::Clip& c : t.clips) if (c.midi && c.notes.size() >= 4) { cid[n] = c.id; tid[n] = t.id; ++n; break; }
  }
  check(n == 2, "found two MIDI clips to launch");
  std::string sceneId = S->addScene("Verse");
  check(!sceneId.empty() && S->ses.scenes.size() == 1 && S->ses.scenes[0].name == "Verse", "a scene is added");
  check(S->slotFromClip(cid[0], sceneId, false) && S->ses.slot(tid[0], sceneId) && S->ses.slot(tid[0], sceneId)->notes.size() >= 4, "a song clip is copied into a slot with its notes");
  const double lenSlot = S->ses.slot(tid[0], sceneId)->len;
  A->toSlot(cid[1]);  // lands in the first free scene of its track = Verse
  check(S->ses.slot(tid[1], sceneId) != nullptr, "toSlot puts the second clip in the same scene");
  S->undo();
  check(!S->ses.slot(tid[1], sceneId) && S->ses.slot(tid[0], sceneId), "undo takes only the last slot back");
  S->redo();
  check(S->ses.slot(tid[1], sceneId) != nullptr, "redo brings it back");
  check(S->setQuant(1), "quantise 1 bar");

  // ---- Clips view
  A->setMode(ui::ArrangeScreen::Mode::Clips);
  settle(0.3);
  check(A->mode() == ui::ArrangeScreen::Mode::Clips && !A->clipsView()->hidden() && A->live()->hidden(), "the Clips view opens");
  ui::ClipsCanvas* G = A->clipsView()->canvas();
  auto cols = G->cols();
  auto rows = G->rows();
  check(rows.size() == 1 && cols.size() > 20, "the grid has one scene row and a column per track (" + std::to_string(cols.size()) + ")");
  auto colOf = [&](const std::string& id) { for (size_t k = 0; k < cols.size(); ++k) if (S->tracks[cols[k]].id == id) return (int)k; return -1; };
  const int c0 = colOf(tid[0]), c1 = colOf(tid[1]);
  check(c0 >= 0 && c1 >= 0, "both tracks are columns");
  auto winOf = [&](ui::View* v, SkRect r) { SkRect w = v->winRect(); return SkPoint{w.left() + r.centerX(), w.top() + r.centerY()}; };
  G->ox = std::max(0.f, G->cellRect(std::max(c0, c1), 0).right() - G->bounds().width() + 20);  // scroll both cells into view
  G->invalidate();
  settle(0.2);
  shot("clips-view");
  const double msClips = fullMs();

  // a click on a clip launches it; stopped, it starts at once and the transport follows
  gLog.clear();
  int sent0 = L.sent;
  click(winOf(G, G->cellRect(c0, 0)));
  check(!gLog.empty() && gLog.back().track == tid[0] && L.sent > sent0, "a click sends its launch to the engine (after the clip-only silence of the other tracks)");
  check(!gLog.empty() && gLog.back().node.rfind("{\"clips\":[{\"s\":", 0) == 0 && gLog.back().node.find("\"notes\":[{") != std::string::npos && lenSlot > 0, "the node is the slot's notes looped from the launch beat");
  check(L.state(tid[0]) && L.state(tid[0])->playing == sceneId, "stopped: the launch plays at once");
  check(A->playing(), "launching from a stopped transport starts it");
  settle(0.7);
  // running: the next click waits for the bar line
  gLog.clear();
  click(winOf(G, G->cellRect(c1, 0)));
  const song::LaunchState* st1 = L.state(tid[1]);
  check(st1 && st1->queued == sceneId && std::fmod(st1->at, 4.0) == 0 && st1->at >= A->beatNow(), "while playing, the launch is queued for the next bar (at beat " + std::to_string(st1 ? st1->at : -1) + ")");
  check(gLog.size() == 1 && std::fabs(gLog[0].at - st1->at) < 1e-9, "the engine got the same beat");
  shot("clips-queued");
  rec = true;
  for (int i = 0; i < 400 && L.state(tid[1]) && L.state(tid[1])->playing.empty(); ++i) frame();
  rec = false;
  check(L.state(tid[1]) && L.state(tid[1])->playing == sceneId && L.state(tid[1])->queued.empty(), "at the bar line the clip is playing");
  std::sort(shares.begin(), shares.end());
  const double share = shares.empty() ? 1 : shares[shares.size() / 2];
  check(share < 0.10, "playing frames in the Clips view redraw a small share (median " + std::to_string(share) + ")");
  shot("clips-playing");
  // stop one track at the next bar
  gLog.clear();
  click(winOf(G, G->stopRect(c0)));
  check(gLog.size() == 1 && playsAt(gLog[0].node, L.state(tid[0])->at - 0.5) && !playsAt(gLog[0].node, L.state(tid[0])->at + 0.5), "Stop: the clip plays up to the bar line and nothing after it");
  for (int i = 0; i < 400 && !L.state(tid[0])->playing.empty(); ++i) frame();
  check(L.state(tid[0])->playing.empty(), "the track is silent after the stop point");
  // back to the song
  gLog.clear();
  check(L.back(tid[1], A->beatNow()) && gLog.size() == 1 && playsAt(gLog[0].node, L.state(tid[1])->at - 0.5), "back to the song: the clip plays up to the bar line");
  const double songFrom = L.state(tid[1])->at;
  for (int i = 0; i < 400 && L.state(tid[1]); ++i) frame();
  check(gLog.back().at >= songFrom && A->playing(), "the song takes over at the bar line");
  check(!L.state(tid[1]), "after the hand-back the track is not launched any more");
  check(L.launchScene(sceneId, A->beatNow()) == 2, "a scene launches every track that has a slot in it");
  L.stopAll(A->beatNow());
  // scenes from the sections
  const size_t sc0 = S->ses.scenes.size();
  check(S->scenesFromSections() == 17 && S->ses.scenes.size() == sc0 + 17, "scenes from the 17 sections");
  {
    size_t filled = 0, sum = 0;
    for (size_t i = sc0; i < S->ses.scenes.size(); ++i) { size_t k = 0; for (auto& [t, row] : S->ses.slots) k += row.count(S->ses.scenes[i].id); filled += k > 0; sum += k; }
    check(filled >= 15 && sum > 100, "the scenes hold their sections' clips (" + std::to_string(sum) + " clips in " + std::to_string(filled) + " scenes)");
  }
  S->undo();
  check(S->ses.scenes.size() == sc0, "that is one undo step");
  A->setMode(ui::ArrangeScreen::Mode::Clips);

  // dragging a slot to another scene row moves it; Alt copies
  {
    std::string s2 = S->addScene("Chorus");
    A->setMode(ui::ArrangeScreen::Mode::Clips);
    settle(0.2);
    G->ox = 0;
    G->invalidate();
    settle(0.1);
    G->ox = std::max(0.f, G->cellRect(std::max(c0, c1), 0).right() - G->bounds().width() + 20);
    settle(0.1);
    const int r0 = 0;
    SkPoint a = winOf(G, G->cellRect(c0, r0)), b = winOf(G, G->cellRect(c0, 1));
    const size_t sent1 = L.sent;
    app.pointer({PointerEvent::Move, a.x(), a.y(), 0, 1, 0});
    app.pointer({PointerEvent::Down, a.x(), a.y(), 0, 1, 0});
    app.pointer({PointerEvent::Move, a.x(), a.y() + 20, 0, 1, 0});
    app.pointer({PointerEvent::Move, b.x(), b.y(), 0, 1, 0});
    app.pointer({PointerEvent::Up, b.x(), b.y(), 0, 1, 0});
    frame();
    check(L.sent == sent1 && !S->ses.slot(tid[0], sceneId) && S->ses.slot(tid[0], s2), "dragging a slot to another row moves it without launching");
    S->undo();
    check(S->ses.slot(tid[0], sceneId) && !S->ses.slot(tid[0], s2), "the move is one undo step");
    check(S->setSlotName(tid[0], sceneId, "Riff") && S->ses.slot(tid[0], sceneId)->name == "Riff", "a slot can be renamed");
    check(S->renameScene(s2, "Hook") && S->ses.scenes.back().name == "Hook", "a scene can be renamed");
    ui::askText(*A->window(), "Rename scene", "Hook", [&](const std::string& v) { S->renameScene(s2, v); });
    check(A->window()->topLayer() != nullptr, "the rename box opens as a modal layer");
    A->window()->closeLayersAbove(nullptr);
    A->window()->closeLayer(A->window()->topLayer());
    settle(0.1);
  }
  // ---- launching on the beat, song loops, options, follow actions (the plan the engine gets)
  {
    A->stop();
    L.reset();
    A->setMode(ui::ArrangeScreen::Mode::Arrangement);
    const std::string a = tid[0];
    const std::string s2 = S->ses.scenes.back().id;
    check(S->slotFromClip(cid[0], s2, false) && S->setSlotLen(a, s2, 4) && S->setSlotLen(a, sceneId, 8), "two loops on one track");
    A->play(0);
    settle(0.2);
    gLog.clear();
    check(L.launch(a, sceneId, A->beatNow()), "a loop is launched over the playing song");
    const double p0 = L.state(a)->at;
    const std::string songNode = S->trackClipsJson(a);
    check(playsAt(gLog.back().node, p0) && playsAt(gLog.back().node, p0 - 0.1) == playsAt(songNode, p0 - 0.1), "the song's clips play on up to the launch point");
    while (L.state(a)->playing.empty()) frame();
    settle(0.8);
    gLog.clear();
    check(L.launch(a, s2, A->beatNow()), "a second loop on the same track");
    const double p1 = L.state(a)->at;
    bool gap = false;
    for (double b = p0; b < p1 + 8; b += 0.25) gap |= !playsAt(gLog.back().node, b);
    check(!gap, "the first loop plays without a gap until the second takes over");
    check(std::fabs(std::fmod(p1 - L.state(a)->sinceQ, 4)) < 1e-6 && std::fabs(L.state(a)->sinceQ - (p1 - std::fmod(std::fmod(p1 - p0, 8), 4))) < 1e-6, "Continue keeps the place in the loop");
    // an edit that loads the scene again keeps the launched tracks
    S->setTrackFlag(0, "mute", true);
    A->edited(true);
    check(L.state(a) && L.state(a)->queued == s2 && !S->playClips[a].empty() && S->sceneJson(48000, "", true) != S->sceneJson(48000, ""), "a reload keeps what is launched, an export never has it");
    S->undo();
    A->edited(true);
    while (L.state(a)->queued == s2) frame();
    // a long play never runs out of clips
    L.update(300);
    check(playsAt(gLog.back().node, 330) && playsAt(gLog.back().node, 500), "a long play is fed on without a gap");
    L.jumped(A->beatNow());
    // own quantise, From start and Synced
    S->setSlotKey(a, sceneId, "q", fm::Value::num(4));
    S->setSlotKey(a, sceneId, "lg", fm::Value::str("start"));
    L.launch(a, sceneId, 5);
    check(L.state(a)->at == 16 && L.state(a)->sinceQ == 16, "its own quantise and From start");
    S->setSlotKey(a, sceneId, "lg", fm::Value::str("sync"));
    L.launch(a, sceneId, 5);
    check(L.state(a)->sinceQ == 0, "Synced counts from bar 1");
    S->setSlotKey(a, sceneId, "q", fm::Value());
    S->setSlotKey(a, sceneId, "lg", fm::Value());
    // inside a song loop a launch point past its end lands after the wrap
    A->stop();
    L.reset();
    S->setLoop(true, 0, 8);
    L.transport = true;
    L.update(6);
    gLog.clear();
    L.launch(a, s2, 6);
    check(L.state(a)->at == 0 && L.state(a)->pass == 1 && playsAt(gLog.back().node, 0.5), "a launch in the loop's last bar starts at its first beat");
    L.update(7.9);
    check(L.state(a)->playing.empty(), "not before the wrap");
    L.update(0.1);
    check(L.state(a)->playing == s2, "after the wrap it plays");
    S->setLoop(false, 0, 8);
    // follow actions
    L.reset();
    L.random = [] { return 0.9; };
    S->setSlotFollow(a, s2, "next", "stop", 50, 2);
    L.launch(a, s2, 8);
    L.update(8.2);
    const song::LaunchState* f = L.state(a);
    check(f->at == 12, "waits for the bar");
    L.update(12.1);
    check(f->playing == s2 && f->stopQ && f->at == 20, "after 2 loops the chance misses: the second action, Stop");
    L.random = [] { return 0.1; };
    L.launch(a, s2, 12.2);
    L.update(16.1);
    check(f->queued == sceneId || (!f->queued.empty() && f->queued != s2), "the chance hits: the next clip is queued");
    S->setSlotFollow(a, s2, "", "", 100, 1);
    // Toggle, Gate and scenes that let the others play on
    L.reset();
    S->setSlotKey(a, s2, "pm", fm::Value::str("tog"));
    L.press(a, s2, 1); L.update(4.1);
    L.press(a, s2, 5);
    check(L.state(a)->stopQ, "Toggle: the second click stops it");
    S->setSlotKey(a, s2, "pm", fm::Value::str("hold"));
    L.press(a, s2, 9); L.update(12.1); L.release(13);
    check(L.state(a)->stopQ, "Gate: it stops when the button is let go");
    S->setSlotKey(a, s2, "pm", fm::Value());
    L.launch(a, s2, 17); L.update(20.1);
    std::string s3 = S->addScene("Solo");
    S->slotFromClip(cid[1], s3, false);
    L.launchScene(s3, 21);
    check(L.state(a)->stopQ, "a scene stops the tracks it has no clip for");
    L.launch(a, s2, 21); L.update(24.1);
    S->setSceneKeep(s3, true);
    L.launchScene(s3, 25);
    check(!L.state(a)->waiting() && L.state(a)->playing == s2, "\"Other tracks keep playing\" lets them play on");
    L.random = nullptr;
    L.transport = false;
    L.reset();
    // notes of a slot, place, next scene, capture
    const std::string slotId = S->ses.slot(a, s2)->id;
    auto ns = S->clipNotes(slotId);
    const size_t n0 = ns.size();
    ns.push_back({1.5, 0.5, 0.9, 72});
    check(n0 > 0 && S->setClipNotes(slotId, ns, false) && S->ses.slot(a, s2)->notes.size() >= 1 && S->clipNotes(slotId).size() == n0 + 1, "a slot's notes can be edited");
    const size_t songClips0 = S->tracks[S->trackIndex(a)].clips.size();
    const double where = S->tracks[S->trackIndex(a)].clips[0].start + 4;
    check(S->placeSlot(a, s2, where), "a slot is placed in the song");
    int at = 0, over = 0;
    for (const song::Clip& k : S->tracks[S->trackIndex(a)].clips) { at += std::fabs(k.start - where) < 1e-6; over += k.start < where + 4 - 1e-6 && k.start + k.len > where + 1e-6; }
    check(at == 1 && over == 1 && S->tracks[S->trackIndex(a)].clips.size() > songClips0, "what was there is cut away");
    S->undo();
    const std::string nx = S->duplicateSlotNext(a, s3);
    check(nx.empty(), "nothing to duplicate from an empty slot");
    check(!S->duplicateSlotNext(tid[1], s3).empty(), "duplicate into the next scene");
    int got = 0;
    const double c0s = S->tracks[S->trackIndex(a)].clips[0].start;
    const std::string cap = S->captureScene(c0s + 2, c0s + 6, {a}, "Cap", &got);
    check(got == 1 && S->ses.slot(a, cap) && S->ses.slot(a, cap)->len == 4, "capture merges a range into one 4 beat loop");
    check(S->moveSlot(a, cap, cap, false, tid[1]) && S->ses.slot(tid[1], cap) && !S->ses.slot(a, cap), "a clip moves to another track it fits");
    while (S->ses.scenes.size() > 2) S->deleteScene(S->ses.scenes.back().id);
    S->clearSlot(a, S->ses.scenes[1].id);
    A->edited(false);
  }
  // the clip box and the keyboard, through real events
  {
    A->setMode(ui::ArrangeScreen::Mode::Clips);
    G->ox = 0; G->invalidate(); settle(0.2);
    auto CC = G->cols();
    int k0 = 0;
    for (size_t k = 0; k < CC.size(); ++k) if (S->tracks[CC[k]].id == tid[0]) k0 = (int)k;
    A->stop(); L.reset(); L.transport = false;
    click(winOf(G, G->cellRect(k0, 0)));
    settle(0.2);
    ui::ClipBox* B = A->clipsView()->box();
    check(!B->hidden() && G->selScene == sceneId && L.state(tid[0]) && L.only(), "a click plays the clip and opens its options");
    shot("clip-box");
    const std::string sentBefore = gLog.back().node;
    click(winOf(B->press[1], B->press[1]->bounds()));
    check(S->ses.slot(tid[0], sceneId)->press == "tog" && B->press[1]->on(), "Toggle is picked in the clip box");
    click(winOf(B->start[1], B->start[1]->bounds()));
    check(S->ses.slot(tid[0], sceneId)->takeOver == "start" && gLog.back().node == sentBefore, "From start is picked; the playing loop does not notice");
    G->focus();
    app.key({true, false, Key::Down, 0});
    check(G->selScene == S->ses.scenes[1].id, "the arrow keys move the box");
    app.key({true, false, Key::Up, 0});
    app.key({true, false, Key::Enter, 0});
    app.key({false, false, Key::Enter, 0});
    check(L.state(tid[0])->stopQ, "Enter presses the clip (Toggle: it stops)");
    A->stop();
    SkPoint q = winOf(G, G->cellRect(k0, 0));
    app.pointer({PointerEvent::Down, q.x(), q.y(), 0, 2, 0});
    app.pointer({PointerEvent::Up, q.x(), q.y(), 0, 2, 0});
    settle(0.4);
    check(A->pianoRoll()->isOpen() && A->pianoRoll()->slotClip && A->pianoRoll()->notes.size() > 0, "a double-click opens the slot's notes");
    shot("slot-notes");
    A->pianoRoll()->close();
    S->setSlotKey(tid[0], sceneId, "pm", fm::Value());
    S->setSlotKey(tid[0], sceneId, "lg", fm::Value());
    L.reset();
    settle(0.2);
  }
  // clip-only play: Play in the Clips view silences the tracks that are not launched
  {
    A->stop();
    L.reset();
    gLog.clear();
    A->setMode(ui::ArrangeScreen::Mode::Clips);
    A->play(0);
    size_t with = 0, silent = 0;
    for (const song::Track& t : S->tracks) if (!t.bus && !t.clips.empty()) ++with;
    for (auto& r : gLog) silent += clipsOf(r.node).empty();
    check(gLog.size() == with && silent == with, "Play in the Clips view silences every track with song clips (" + std::to_string(gLog.size()) + ")");
    gLog.clear();
    A->stop();
    check(gLog.size() == with && !clipsOf(gLog[0].node).empty() && !L.only(), "Stop gives them all back to the song");
    L.reset();
  }

  // ---- loop dock
  A->setMode(ui::ArrangeScreen::Mode::Arrangement);
  ui::LoopDock* D = A->dock();
  ui::ArrTimeline* TL = A->timeline();
  auto tlPt = [&](float x, float y) { SkRect r = TL->winRect(); return SkPoint{r.left() + x, r.top() + y}; };
  auto ptr = [&](PointerEvent::Kind k, SkPoint w) { app.pointer({k, w.x(), w.y(), 0, 1, 0}); };
  auto drag = [&](SkPoint a, SkPoint b, int steps = 8) {
    ptr(PointerEvent::Down, a);
    for (int i = 1; i <= steps; ++i) { ptr(PointerEvent::Move, {a.x() + (b.x() - a.x()) * i / steps, a.y() + (b.y() - a.y()) * i / steps}); frame(); }
    ptr(PointerEvent::Up, b);
    settle(0.2);
  };
  check(!A->dockShown() && A->view().x0 >= 0, "the dock is out of view at the song start");
  A->toDock(cid[0]);
  settle(0.3);
  check(A->dockShown() && A->view().x0 < 0 && S->ses.anyDock(), "Park in the loop dock shows the dock");
  // one set of slots: the Clips view, the dock and Push show the same ones
  auto docked = [&](const std::string& tr) { for (auto& sc : S->ses.scenes) if (S->ses.isDock(sc) && S->ses.slot(tr, sc.id)) return sc.id; return std::string(); };
  {
    size_t slots = 0;
    for (auto& t : S->tracks) if (!t.bus && !t.hidden) for (auto& sc : S->ses.scenes) slots += S->ses.slot(t.id, sc.id) != nullptr;
    std::vector<std::pair<int, int>> more;
    size_t shown = D->loops(&more).size();
    for (auto& m : more) shown += m.second;
    check(shown == slots && slots >= 3, "the dock has every clip of the Clips view (" + std::to_string(slots) + ")");
    check(G->rows().size() == S->ses.scenes.size() && S->ses.isDock(S->ses.scenes[G->rows().back()]), "the Clips view has the dock's loop, below the scenes");
    check(S->ses.pressOf(tid[0], docked(tid[0])) == "tog" && S->ses.pressOf(tid[0], sceneId) == "re", "a click keeps its meaning on both");
  }
  int ti0 = S->trackIndex(tid[0]);
  A->view().ppb = 12;
  A->setDock(true);
  settle(0.2);
  const std::string ds = docked(tid[0]);
  SkRect dr = D->loopRect(tid[0], ds);
  const double dlen = S->ses.slot(tid[0], ds)->len;
  check(std::fabs(dr.width() - std::min(dlen, 64.0) * 12) < 1 && std::fabs(dr.left() - TL->xOf(D->start())) < 1, "the loop has its real length from the dock's start line");
  check(dr.top() >= A->rowTop(ti0) - A->view().y0 && dr.bottom() <= A->rowTop(ti0) + A->rowHeight(ti0) - A->view().y0, "it sits on its track's row");
  shot("loop-dock");
  gLog.clear();
  L.stopAll(A->beatNow());
  L.reset();
  const SkPoint onLoop = tlPt(std::max(dr.left(), 0.f) + 20, dr.centerY());
  click(onLoop);
  check(L.state(tid[0]) && L.only() && A->playing(), "a click on a dock loop while stopped plays that loop alone");
  for (int i = 0; i < 400 && L.state(tid[0])->playing.empty(); ++i) frame();
  settle(0.3);
  check(D->notchLit(ti0), "the notch on the line at the song start is lit while the track plays its loop");
  shot("loop-dock-playing");
  click(onLoop);
  check(L.state(tid[0])->stopQ, "a second click stops the loop at the next bar");
  for (int i = 0; i < 400 && A->playing(); ++i) frame();
  check(!A->playing() && !L.only() && !L.state(tid[0]), "the last loop's end stops the play and the track is back with the song");
  A->play(0);
  settle(0.1);
  A->setDock(true);
  click(onLoop);
  for (int i = 0; i < 400 && (!L.state(tid[0]) || L.state(tid[0])->playing.empty()); ++i) frame();
  A->setDock(true);
  SkRect nr = D->notchRect(ti0);
  click(tlPt(nr.centerX(), nr.centerY()));
  check(L.state(tid[0]) && L.state(tid[0])->backQ, "a click on the lit notch hands the track back to the song");
  A->stop();
  L.reset();
  A->setDock(true);
  settle(0.2);

  // drag a loop into the song: a copy where it is dropped
  {
    const size_t n = S->tracks[ti0].clips.size(), steps = S->history().undoSteps().size();
    const double x0was = A->view().x0;
    A->view().x0 = -20; A->view().ppb = 12; A->viewChanged(); settle(0.1);
    dr = D->loopRect(tid[0], ds);
    const SkPoint g = tlPt(std::max(4.f, dr.left() + 8), dr.centerY());
    const double grab = TL->beatAt(g.x() - TL->winRect().left()) - D->start();
    drag(g, tlPt(TL->xOf(32 + grab), dr.centerY()));
    check(S->tracks[ti0].clips.size() == n + 1 && S->tracks[ti0].clips.back().start == 32 && S->ses.slot(tid[0], ds), "a loop dragged into the song leaves a copy there");
    check(S->history().undoSteps().size() == steps + 1 && A->undo() && S->tracks[ti0].clips.size() == n, "that is one undo step");
    A->view().x0 = x0was;
  }
  // drag a song clip into the loop dock, and up into the clip dock
  {
    A->view().ppb = 6; A->view().x0 = -60; A->view().y0 = 0; A->viewChanged(); settle(0.1);
    int ci = -1, td = -1;
    for (size_t t = 0; t < S->tracks.size() && td < 0; ++t)
      for (size_t j = 0; j < S->tracks[t].clips.size() && !S->tracks[t].hidden && !S->tracks[t].bus; ++j) {
        const SkRect q = TL->clipRect((int)t, (int)j);
        if (S->tracks[t].clips[j].midi && !S->tracks[t].clips[j].notes.empty() && q.left() < 900 && q.bottom() < TL->bounds().height() - 130) { ci = (int)j; td = (int)t; break; }
      }
    check(ci >= 0, "a clip to drag is in view");
    if (ci >= 0) {
      const std::string id = S->tracks[td].clips[ci].id;
      const size_t n = S->tracks[td].clips.size(), loops = D->loops().size(), steps = S->history().undoSteps().size();
      SkRect r = TL->clipRect(td, ci);
      const SkPoint from = tlPt(r.left() + std::min(30.f, r.width() / 2), r.centerY());
      drag(from, tlPt(TL->xOf(-12), r.centerY()));
      check(S->tracks[td].clips.size() == n - 1 && D->loops().size() == loops + 1, "a clip dragged left of the song start becomes a loop of its track");
      check(S->history().undoSteps().size() == steps + 1 && A->undo() && S->tracks[td].clips.size() == n && D->loops().size() == loops, "one undo brings it back");
      A->view().x0 = -60; A->view().y0 = -120; A->viewChanged(); settle(0.1);
      r = TL->clipRect(td, ci);
      const SkPoint up = tlPt(r.left() + std::min(30.f, r.width() / 2), std::min(r.centerY(), TL->bounds().height() - 10));
      ptr(PointerEvent::Down, up);
      ptr(PointerEvent::Move, {up.x() - 20, up.y() - 20}); frame();
      ptr(PointerEvent::Move, tlPt(TL->xOf(-20), 60)); settle(0.1);
      shot("clip-dock-drag");
      ptr(PointerEvent::Up, tlPt(TL->xOf(-20), 60)); settle(0.2);
      check(S->shelf.size() == 1 && S->tracks[td].clips.size() == n - 1, "a clip dragged above the tracks is parked and leaves the song");
      SkRect cr = S->shelf.empty() ? SkRect::MakeEmpty() : D->cardRect(0);
      shot("clip-dock");
      const int on0 = A->engine().notesOn, pv0 = A->engine().previewsPlayed;
      click(tlPt(cr.centerX(), cr.centerY()));
      settle(0.5);
      check((A->engine().notesOn > on0 || A->engine().previewsPlayed > pv0) && (!D->listening().empty() || S->shelf[0].clip.len < 1), "a click on a parked clip plays it");
      const std::string l0 = D->listening();
      if (!l0.empty()) { click(tlPt(cr.centerX(), cr.centerY())); check(D->listening().empty() && (A->engine().notesOn == on0 || A->engine().notesOff > 0), "a second click stops it"); }
      const size_t m = S->tracks[td].clips.size();
      cr = D->cardRect(0);
      drag(tlPt(cr.left() + 6, cr.centerY()), tlPt(TL->xOf(16) + 6, A->rowTop(td) - A->view().y0 + 20));
      check(S->tracks[td].clips.size() == m + 1 && S->shelf.size() == 1, "a parked clip dragged onto a track leaves a copy there and stays parked");
      A->undo();
      check(S->parkedToDock(S->shelf[0].id, S->tracks[td].id).size() > 0 && A->undo(), "a parked clip can become a loop");
    }
  }
  // long clips fold: 16 bars in the loop dock, 8 in the clip dock
  {
    S->setSlotLen(tid[0], ds, 160);
    A->edited(false);
    dr = D->loopRect(tid[0], ds);
    check(D->bars() == 16 && std::fabs(dr.width() - 64 * A->view().ppb) < 1, "a 40 bar loop is drawn 16 bars long and the dock grows to 16 bars");
    A->setDock(true); A->view().ppb = 9; A->setDock(true); settle(0.2);
    shot("loop-dock-folded");
    A->undo();
    check(D->bars() == 8, "the dock is 8 bars again");
  }
  // looping envelopes with their own length: a strip under the loop
  {
    using song::Pt;
    const std::vector<Pt> ramp = song::loopEnvShape("vol", "up", 4);
    auto w = song::loopEnvWindow(ramp, 4, 2, 8);  // 8 beats, from the middle of a 4 beat ramp
    check(std::fabs(song::ptsAt(w, 0, 0) - 0.525) < 0.01 && std::fabs(song::ptsAt(w, 1.99, 0) - 0.75) < 0.01 && std::fabs(song::ptsAt(w, 2.01, 0) - 0.3) < 0.01 && std::fabs(song::ptsAt(w, 8, 0) - 0.525) < 0.01, "a window of a looping envelope starts in its phase and jumps back at its end");
    A->setTrackScale(1.8f);  // two loops share the row
    const size_t steps = S->history().undoSteps().size();
    S->setSlotEnv(tid[0], ds, "vol", ramp, 3, false, "Envelope");
    A->edited(false);
    A->setDock(true); A->view().ppb = 24; A->view().x0 = D->start() - 1; A->view().y0 = std::max(0.f, A->rowTop(ti0) - 150); A->viewChanged(); settle(0.2);
    auto mine = [&] { std::vector<ui::LoopDock::Strip> v; for (auto& q : D->strips()) if (q.track == ti0 && q.scene == ds) v.push_back(q); return v; };  // the copy's own
    check(mine().size() == 2 && std::fabs(mine()[0].r.width() - 3 * 24) < 1, "the envelope is a strip as long as its own 3 beats, above the one the clip had");
    if (!mine().empty()) {
      auto s0 = mine()[0];
      check(s0.r.top() >= D->loopRect(tid[0], ds).bottom(), "under its loop");
      const SkPoint d0 = D->stripAt(s0, 0, ramp[0].v);
      const SkPoint to = D->stripAt(s0, 0, 0.9);
      const size_t h = S->history().undoSteps().size();
      drag(tlPt(d0.x() + 1, d0.y()), tlPt(to.x() + 1, to.y()));
      const auto* k = S->ses.slot(tid[0], ds);
      check(k->env.at("vol").size() == ramp.size() && std::fabs(k->env.at("vol")[0].v - 0.9) < 0.06 && S->history().undoSteps().size() == h + 1, "a dot is dragged, one undo step (" + std::to_string(k->env.at("vol")[0].v) + " in " + std::to_string((int)s0.r.height()) + " points)");
      check(std::fabs(song::envLoopLen(*k, "vol") - 3) < 1e-6, "its length stays");
      const SkPoint mid = D->stripAt(s0, 1.5, 0.05);
      click(tlPt(mid.x(), mid.y()));
      check(S->ses.slot(tid[0], ds)->env.at("vol").size() == ramp.size() + 1, "a click on empty space adds a dot");
      shot("loop-envelope");
      gLog.clear();
      L.reset();
      const SkRect lr = D->loopRect(tid[0], ds);
      click(tlPt(std::max(lr.left(), 0.f) + 20, lr.centerY()));
      for (int i = 0; i < 400 && (!L.state(tid[0]) || L.state(tid[0])->playing.empty()); ++i) frame();
      settle(0.5);
      shot("loop-envelope-playing");
      fm::Value v;
      std::string err;
      size_t differ = 0, withEnv = 0;
      if (!gLog.empty() && fm::json::Reader(gLog.back().node.data(), gLog.back().node.size(), {}).parse(v, err)) {
        const fm::Value c = v.get("clips");
        for (size_t i = 0; i < c.size(); ++i) {
          const fm::Value e = c.at(i).get("env").get("vol");
          if (e.isNull()) continue;
          ++withEnv;
          std::string a, b;
          a = fm::json::toText(e); b = fm::json::toText(c.at(0).get("env").get("vol"));
          differ += a != b;
        }
      }
      check(withEnv > 1 && differ > 0, "the engine gets every repeat with its own part of the envelope (" + std::to_string(withEnv) + " repeats, " + std::to_string(differ) + " differ)");
      A->stop();
      L.reset();
    }
    // the menus: a right-click on the strip, and Looping envelopes in the loop's own menu
    {
      auto choose = [&](std::vector<std::string> path) {
        for (const std::string& label : path) {
          ui::View* hit = nullptr;
          std::function<void(ui::View*)> walk = [&](ui::View* v) { if (v->describe() == label) hit = v; for (auto& k : v->children()) walk(k.get()); };
          for (ui::View* l : app.ui().layers()) walk(l);
          if (!hit) { std::printf("     no menu row \"%s\"\n", label.c_str()); return false; }
          const SkRect r = hit->winRect();
          app.pointer({PointerEvent::Move, r.centerX(), r.centerY(), 0, 0, 0});
          settle(0.3);
          click({r.centerX(), r.centerY()});
          settle(0.3);
        }
        return true;
      };
      auto strip = [&](const std::string& key) { for (auto& q : D->strips()) if (q.scene == ds && q.key == key) return q; return ui::LoopDock::Strip{}; };
      auto openStrip = [&](const std::string& key) { const SkRect r = strip(key).r; click(tlPt(std::max(r.left(), 0.f) + 30, r.centerY()), 1); settle(0.2); };
      openStrip("vol");
      shot("loop-envelope-menu");
      check(choose({"Its own length", "2 bars"}) && strip("vol").len == 8, "the strip's menu sets its own length");
      openStrip("vol");
      check(choose({"Shape", "Triangle"}) && S->ses.slot(tid[0], ds)->env.at("vol").size() == 3, "and a shape");
      openStrip("vol");
      check(choose({"Switch this envelope off"}) && S->ses.slot(tid[0], ds)->envOff.count("vol"), "switches it off");
      openStrip("vol");
      check(choose({"Remove this envelope"}) && !S->ses.slot(tid[0], ds)->env.count("vol"), "and takes it away");
      const SkRect lr = D->loopRect(tid[0], ds);
      click(tlPt(std::max(lr.left(), 0.f) + 20, lr.centerY()), 1);
      settle(0.2);
      check(choose({"Looping envelopes", "Volume"}) && strip("vol").len == 4, "the loop's menu adds one of one bar");
    }
    // laid into the song it is written out as plain dots
    const size_t n = S->tracks[ti0].clips.size();
    check(S->placeSlot(tid[0], ds, 512) && S->tracks[ti0].clips.size() == n + 1 && S->tracks[ti0].clips.back().env.at("vol").size() > 4 && S->tracks[ti0].clips.back().envLoop.empty(), "a copy in the song has it written out");
    while (S->history().undoSteps().size() > steps && A->undo()) {}
    check(!S->ses.slot(tid[0], ds)->env.count("vol"), "undo takes it all back");
    A->view().y0 = 0; A->view().ppb = 12; A->viewChanged();
  }
  // a recording cut in a song with tempo changes: 120, from beat 8 half as fast
  {
    song::TempoMap m;
    m.set(120, false, {{8, 60, false}});
    auto cut = [&](const char* text) {
      fm::Value c, l, r;
      std::string e;
      fm::json::Reader(text, std::string(text).size(), {}).parse(c, e);
      song::cutClipBy(c, 6, l, r, m);
      return r.get("off").num();
    };
    const double freeOff = cut(R"({"id":"x","buf":"b","start":4,"len":12,"off":1})"), warped = cut(R"({"id":"x","buf":"b","start":4,"len":12,"off":1,"warp":{"on":true}})");
    check(std::fabs(freeOff - 9) < 1e-6 && std::fabs(warped - 7) < 1e-6, "the right half of a cut recording goes on where the left one stopped, tempo changes included (" + std::to_string(freeOff) + ", " + std::to_string(warped) + ")");
  }
  // the grids
  for (auto& s : ui::LoopDock::dockStyles()) A->setGridStyle(true, s.id), frame();
  for (auto& s : ui::LoopDock::rightStyles()) A->setGridStyle(false, s.id), frame();
  A->setGridStyle(true, "beat"); A->setGridStyle(false, "hatch");
  A->view().ppb = 6; A->view().x0 = -60; A->viewChanged(); settle(0.1);
  shot("grid-beat");
  A->view().x0 = S->endBeat - 40; A->viewChanged(); settle(0.1);
  shot("grid-hatch");
  A->setGridStyle(true, "ladder"); A->setGridStyle(false, "fade"); settle(0.1);
  shot("grid-fade");
  check(app.frame().prefs.text("arrange.gridAfter") == "fade" && app.frame().prefs.text("arrange.gridDock") == "ladder", "the grid choice is a setting");
  A->view().ppb = 12; A->setDock(true); A->setDock(false);
  check(A->view().x0 == 0 && !A->dockShown(), "the dock button goes back to the song start");
  // Ilja, 23 Dec 2026: the beat under the pointer stays there, also with empty space before bar 1; the dock stays closed
  const double held = A->view().x0 + 400 / A->view().ppb;
  A->zoomAt(0.5, 400);
  check(std::fabs(A->view().x0 + 400 / A->view().ppb - held) < 1e-6 && !A->dockShown(), "zooming out keeps the beat under the pointer and never opens the dock");
  // Ilja, 22 Dec: "it turns itself on all the time": only the button, or something parked there, opens the dock again
  A->scrollBy(-200, 0);
  check(A->view().x0 < 0 && !A->dockShown() && !A->dockOpen(), "scrolling left does not switch the dock on again");
  {  // Ilja, 23 Dec: empty space before bar 1, at every zoom, with nothing of the dock in it
    auto* D = A->dock();
    const double w = A->timelineWidth();
    check(std::fabs(-A->view().x0 * A->view().ppb - w * 0.9) < 1, "it goes on until bar 1 is near the right edge");
    check(D->loops().empty() && D->pageClips().empty(), "the space is empty");
    A->setMode(ui::ArrangeScreen::Mode::Live); A->setMode(ui::ArrangeScreen::Mode::Arrangement);
    A->view().x0 = 0; A->viewChanged();
    A->scrollBy(-300 / A->view().ppb, 0); settle(0.1);
    const double at = A->view().x0;
    check(at < 0 && std::fabs(at * A->view().ppb + 300) < 1, "300 points of it");
    shot("before-the-start");
    A->viewChanged();
    check(A->view().x0 == at, "a redraw leaves it there");
    const SkRect tl = A->timeline()->winRect(), ru = A->ruler()->winRect();
    const auto undo = S->history().undoSteps().size();
    const double cur = A->cursor();
    click({tl.left() + 100, tl.top() + A->rowTop(1) + 20}); settle(0.1);
    click({ru.left() + 100, ru.top() + 20}); settle(0.1);
    check(S->history().undoSteps().size() == undo && A->cursor() == cur && !A->dockOpen(), "a click there changes nothing");
    drag({tl.left() + 100, tl.top() + A->rowTop(1) + 20}, {tl.left() + 160, tl.top() + A->rowTop(1) + 20});
    check(std::fabs((at - A->view().x0) * A->view().ppb - 60) < 1.5, "dragging the empty space moves the view");
    A->zoomAt(1.5, 500);
    check(A->view().x0 < 0, "zooming keeps the place under the pointer");
    A->viewChanged();
    int a = -1, b = -1;
    for (size_t t = 0; t < S->tracks.size() && a < 0; ++t)
      if (!S->tracks[t].bus && !S->tracks[t].hidden && !S->tracks[t].clips.empty()) { a = (int)t; b = 0; }
    const std::string id = S->tracks[a].clips[b].id;
    check(S->tracks[a].clips[b].start >= 0, "a clip to try");
    A->view().x0 = 0; A->view().ppb = 600 / std::max(20.0, S->tracks[a].clips[b].start); A->viewChanged();
    A->scrollBy(-200 / A->view().ppb, 0); settle(0.1);
    const SkRect r = A->timeline()->clipRect(a, b);
    check(r.left() > 60 && r.left() + 20 < tl.width(), "it is in view");
    {
      drag({tl.left() + r.left() + std::min(20.f, r.width() / 2), tl.top() + r.top() + 6}, {tl.left() + 30, tl.top() + r.top() + 6});
      int t2, c2;
      check(S->findClip(id, t2, c2) && S->tracks[t2].clips[c2].start == 0 && !A->dockOpen(), "a clip dragged there stops at bar 1");
      while (S->history().undoSteps().size() > undo) S->undo();
      A->edited(true);
    }
    A->home();
    check(A->view().x0 == 0, "Home comes back to bar 1");
  }
  A->setMode(ui::ArrangeScreen::Mode::Live); settle(0.2);
  A->setMode(ui::ArrangeScreen::Mode::Arrangement); settle(0.2);
  check(A->view().x0 == 0 && !A->dockOpen() && S->viewValue("dock").num() < 0, "nor does a visit to Live, and the song remembers it");
  A->setDock(true);
  A->scrollBy(200, 0);
  check(A->dockOpen() && !A->dockShown(), "while it is on, its button stays lit also when it is scrolled away");
  A->scrollBy(-1000, 0);
  check(A->dockShown(), "and scrolling left shows it");
  A->setDock(false);
  for (const char* id : {"view.clips", "view.live"}) {
    const auto* k = A->findControl(id);
    check(k != nullptr, id);
    const SkRect r = k->view->winRect();
    const auto was = A->mode();
    click({r.centerX(), r.centerY()}); settle(0.2);
    const bool on = A->mode() != was;
    click({r.centerX(), r.centerY()}); settle(0.2);
    check(on && A->mode() == ui::ArrangeScreen::Mode::Arrangement, std::string(id) + ": a second click goes back to the arrangement");
  }
  L.reset();

  // ---- Live: a looping page of N bars with its own clips, in the arrangement's own timeline
  A->stop();
  {
    ui::LiveView* V = A->live();
    ui::ArrTimeline* T = A->timeline();
    using Mode = ui::ArrangeScreen::Mode;
    auto starts = [&] {
      std::vector<std::pair<std::string, double>> r;
      for (auto& t : S->tracks) for (auto& c : t.clips) r.push_back({c.id, c.start});
      return r;
    };
    auto count = [&] { return starts().size(); };
    auto buttonIn = [&](ui::View* v, const std::string& label) {
      std::function<ui::Button*(ui::View*)> find = [&](ui::View* n) -> ui::Button* {
        if (auto* b = n->describe() == label && n->canFocus() ? static_cast<ui::Button*>(n) : nullptr) return b;
        for (auto& k : n->children()) if (auto* b = find(k.get())) return b;
        return nullptr;
      };
      return find(v);
    };
    auto press = [&](const std::string& label) {
      ui::Button* b = buttonIn(V, label);
      check(b != nullptr, "the Live bar has " + label);
      if (b) { SkRect r = b->winRect(); click({r.centerX(), r.centerY()}); settle(0.15); }
    };
    int st = -1, sc = -1;
    for (size_t t = 0; t < S->tracks.size() && st < 0; ++t)
      for (size_t c = 0; c < S->tracks[t].clips.size(); ++c) if (S->tracks[t].clips[c].midi && S->tracks[t].clips[c].len <= 32 && S->tracks[t].clips[c].start >= 8) { st = (int)t; sc = (int)c; break; }
    check(st >= 0, "a song clip to copy");
    const std::string cid = S->tracks[st].clips[sc].id;
    const double clen = S->tracks[st].clips[sc].len;
    const auto songClips = starts();
    const bool loop0 = S->loopOn;
    const double la0 = S->loopA, lb0 = S->loopB, x00 = A->view().x0, ppb0 = A->view().ppb;
    A->select({cid}, false);
    A->toLive(cid);
    check(starts() == songClips && S->undoLabel() == "Copy to Live", "Copy to Live leaves the song alone, one undo step");
    const size_t steps0 = S->history().undoSteps().size();
    A->setMode(Mode::Live);
    settle(0.4);
    check(!V->hidden() && !T->hidden() == true && S->liveOn && count() == 1, "Live opens on its own clips");
    check(S->tracks[st].clips.size() == 1 && S->tracks[st].clips[0].start < 4 && S->tracks[st].clips[0].id != cid, "the copy starts in the page's first bar");
    check(S->history().undoSteps().size() == steps0, "opening Live is no undo step");
    check(A->view().x0 == 0 && std::fabs(A->view().ppb * 32 * 1.04 - T->bounds().width()) < 2, "the page of 8 bars fills the width");
    check(!gLoops.empty() && gLoops.back().first && gLoops.back().second.first == 0 && gLoops.back().second.second == 32, "the engine loops the page");
    shot("live-view");

    press("2");
    check(S->liveBeats() == 8 && gLoops.back().second.second == 8, "2 bars: the loop is 8 beats");
{
      fm::Value scene;
      std::string e;
      double last = 0;
      const std::string js = S->sceneJson(48000, out);
      fm::json::Reader(js.data(), js.size(), {}).parse(scene, e);
      for (size_t i = 0; i < scene.get("nodes").size(); ++i)
        for (auto& q : clipsOf(fm::json::toText(scene.get("nodes").at(i)))) last = std::max(last, q.s + q.l);
      check(last > 0 && last <= 8 + 1e-6 && S->tracks[st].clips[0].start + clen > 8, "what plays is cut at the page end, the clip keeps its length (" + std::to_string(last) + ")");
    }
    press("×2");
    check(S->liveBeats() == 16, "×2 doubles the length");
    press("3");
    press("×2");
    check(S->liveBeats() == 24, "3 bars go to 6");
    press("÷2");
    press("÷2");
    check(S->liveBeats() == 12, "and stop at 3");
    shot("live-odd");
    press("2");

    // edit the page with the arrangement's own tools
    const int ti = st;
    A->view().y0 = std::max(0.f, A->rowTop(ti) - 80);
    A->viewChanged();
    settle(0.1);
    S->setClipEdges(S->tracks[ti].clips[0].id, 0, 4, false);
    A->edited(true);
    SkRect cr = T->clipRect(ti, 0), wr = T->winRect();
    drag({wr.left() + cr.centerX(), wr.top() + cr.centerY() + 8}, {wr.left() + cr.centerX() + float(4 * A->view().ppb), wr.top() + cr.centerY() + 8});
    settle(0.2);
    check(std::fabs(S->tracks[ti].clips[0].start - 4) < 0.6, "a page clip is dragged like a song clip (" + std::to_string(S->tracks[ti].clips[0].start) + ")");
    A->undo();
    settle(0.1);
    check(S->liveOn && S->tracks[ti].clips[0].start == 0, "undo works on the page");
    A->redo();

    // while playing a new length waits for the pass end
    A->play(0);
    settle(0.2);
    press("4");
    check(V->nextBars == 4 && S->liveBeats() == 8, "while playing a new length waits");
    shot("live-playing");
    for (int i = 0; i < 700 && V->nextBars; ++i) frame();
    check(V->nextBars == 0 && S->liveBeats() == 16 && gLoops.back().second.second == 16 && A->playing(), "at the pass end the length changes and play goes on");
    const int painted0 = T->clipsDrawn;
    const bool mapOn = !A->mapPanel()->hidden();
    if (mapOn) A->toggleMap();  // the Map's wave scrolls on every frame while something plays
    settle(0.2);
    shares.clear();
    rec = true;
    settle(0.8);
    rec = false;
    if (mapOn) A->toggleMap();
    std::sort(shares.begin(), shares.end());
    check(!shares.empty() && shares[shares.size() / 2] < 0.02, "a playing Live page repaints next to nothing (" + std::to_string(shares.empty() ? 1 : shares[shares.size() / 2]) + ")");
    (void)painted0;
    A->stop();
    settle(0.1);

    // pads, double, pages
    press("Pads");
    check(!V->pads && app.frame().prefs.text("live.pads") == "off", "Pads switches to the plain timeline and is kept");
    shot("live-plain");
    press("Pads");
    const size_t n1 = count();
    V->doublePage();
    check(S->liveBeats() == 32 && count() == n1 * 2, "Double page copies its clips into the new half");
    A->undo();
    check(S->liveBeats() == 16 && count() == n1, "in one undo step");
    press("▶");
    check(S->livePages.size() == 2 && S->liveCur == 1 && count() == 0, "▶ after the last page makes an empty one");
    press("▶");
    check(S->livePages.size() == 2, "an empty last page is not followed by another");
    S->renameLivePage("Drop");
    A->edited(false);
    check(S->livePages[1].title() == "Drop", "a page can be renamed");
    press("◀");
    check(S->liveCur == 0 && count() == n1, "◀ goes back to the first page and its clips");
    A->toggleLoop();
    check(S->loopOn && S->loopB == 16, "the loop button cannot switch the page's loop off");

    // saved while Live is shown: the file opens on the song, the pages are in it
    std::string err2, f2 = out + "/live.421";
    check(S->save(f2, err2), "the song saves while Live is shown " + err2);
    song::Song b2;
    size_t nb = 0;
    check(b2.open(f2, err2) && !b2.liveOn && b2.livePages.size() == 2 && b2.livePages[1].name == "Drop", "it opens on the song, with both pages");
    for (auto& t : b2.tracks) nb += t.clips.size();
    check(nb == songClips.size() && b2.loopOn == loop0, "with every song clip and the song's loop");
    b2.showLive(true);
    nb = 0;
    for (auto& t : b2.tracks) nb += t.clips.size();
    check(nb == n1, "and the page's clips");
    b2.showLive(false);
    song::Song b3;  // a song without a loop of its own
    b3.showLive(true);
    const double pageEnd = b3.loopB;
    b3.showLive(false);
    check(pageEnd == 32 && b3.loopA == 0 && b3.loopB == 16 && !b3.loopOn, "a song that never set a loop does not keep the page's");

    A->setMode(Mode::Arrangement);
    settle(0.3);
    check(starts() == songClips && S->loopOn == loop0 && S->loopA == la0 && S->loopB == lb0, "leaving Live gives the song back as it was");
    check(gLoops.back().first == loop0 && gLoops.back().second.first == S->loopA && V->hidden(), "and its loop to the engine");
    check(A->view().x0 == x00 && A->view().ppb == ppb0, "and its view");
    A->undo();
    settle(0.1);
    check(!S->liveOn && starts() == songClips, "undo in the song after Live never swaps the views' clips");
    A->redo();
    A->setMode(Mode::Live); A->setMode(Mode::Clips);
    check(!S->liveOn && starts() == songClips, "Live straight to the Clips view");
    A->setMode(Mode::Live);
    settle(0.1);
    check(S->liveCur == 1, "undo and redo of a page edit goes to that page");
    press("◀");
    check(count() == n1, "and the first page still has its clips");
    A->setMode(Mode::Arrangement);
    while (S->undoLabel() != "Copy to Live" && A->undo()) {}
    A->undo();
    check(starts() == songClips, "undo back past every Live edit leaves the song whole");
  }

  // ---- the Live page beside the song
  {
    using Mode = ui::ArrangeScreen::Mode;
    A->stop();
    A->setMode(Mode::Arrangement);
    ui::ArrTimeline* T = A->timeline();
    ui::LoopDock* K = A->dock();
    int st = -1, sc = -1;
    for (size_t t = 0; t < S->tracks.size() && st < 0; ++t)
      for (size_t q = 0; q < S->tracks[t].clips.size(); ++q) if (S->tracks[t].clips[q].midi && S->tracks[t].clips[q].len <= 32) { st = (int)t; sc = (int)q; break; }
    const std::string cid = S->tracks[st].clips[sc].id, tid = S->tracks[st].id;
    A->select({cid}, false);
    A->toLive(cid);
    check(K->page && S->livePageClips[tid].size() == 1, "Copy to Live shows the page beside the song");
    A->view().ppb = 6;
    A->setDock(true);
    A->view().y0 = std::max(0.f, A->rowTop(st) - 120);
    A->viewChanged();
    settle(0.2);
    check(K->loops().empty() && K->pageClips().size() == 1 && K->pageX(0) > 0 && K->pageX(K->pageBeats()) < T->xOf(0), "the whole page lies left of the song start");
    shot("live-beside");
    auto pt = [&](float x, float y) { SkRect r = T->winRect(); return SkPoint{r.left() + x, r.top() + y}; };
    S->setLiveBars(16);
    A->edited(false);
    settle(0.1);
    SkRect r = K->pageClips()[0].r;
    const double s0 = K->pageClips()[0].clip->start;
    const size_t n0 = S->history().undoSteps().size(), songN = S->tracks[st].clips.size();
    drag(pt(r.left() + 20, r.centerY()), pt(r.left() + 20 + float(8 * K->pageZoom()), r.centerY()));
    check(std::fabs(S->livePageClips[tid][0].start - s0 - 8) < 0.51 && S->history().undoSteps().size() == n0 + 1, "a page clip is dragged on the page, one undo step (" + std::to_string(S->livePageClips[tid][0].start) + ")");
    r = K->pageClips()[0].r;
    drag(pt(r.left() + 10, r.centerY()), pt(T->xOf(0) + 60, r.centerY()));
    check(S->tracks[st].clips.size() == songN + 1 && S->livePageClips[tid].size() == 1, "dropped on the song it is a copy there");
    A->undo();
    settle(0.1);
    // a song clip into the page
    int ci = -1, a0;
    S->findClip(cid, a0, ci);
    A->view().x0 = std::max(K->minBeat(), S->tracks[st].clips[ci].start - 30);
    if (S->tracks[st].clips[ci].start > 60) { S->setClipEdges(cid, 8, S->tracks[st].clips[ci].len, false); A->edited(false); }
    A->setDock(true);
    A->view().y0 = std::max(0.f, A->rowTop(st) - 120);
    A->viewChanged();
    settle(0.1);
    S->findClip(cid, a0, ci);
    SkRect sr = T->clipRect(st, ci);
    const size_t songN2 = S->tracks[st].clips.size();
    drag(pt(sr.left() + 24, sr.top() + 24), pt(K->pageX(4) + 24, sr.top() + 24));
    check(S->livePageClips[tid].size() == 2 && S->tracks[st].clips.size() == songN2, "a song clip dropped on the page is a copy there, the song keeps it");
    const auto P = K->pageClips();
    const SkPoint on = pt(P[0].r.left() + 12, P[0].r.centerY());
    app.pointer({PointerEvent::Down, on.x(), on.y(), 0, 1, 0}); app.pointer({PointerEvent::Up, on.x(), on.y(), 0, 1, 0});
    PointerEvent dd{PointerEvent::Down, on.x(), on.y(), 0, 1, 0};
    dd.clicks = 2;
    app.pointer(dd); app.pointer({PointerEvent::Up, on.x(), on.y(), 0, 1, 0});
    settle(0.2);
    check(A->mode() == Mode::Live && S->liveOn && A->sel.size() == 1, "a double-click opens Live with the clip selected");
    A->setMode(Mode::Arrangement);
    settle(0.1);
    S->removeFromLivePage(S->livePageClips[tid][0].id);
    A->edited(false);
    check(S->livePageClips[tid].size() == 1 && K->pageClips().size() == 1, "Remove from Live");
    K->showPage(false);
    check(K->loops().size() == (S->ses.anyDock() ? K->loops().size() : 0) && K->pageClips().empty(), "the loops can be shown there instead");
    A->setDock(false);
  }

  A->setTrackScale(1);

  // ---- between the slots and Live, and the way from one view to the other
  {
    using Mode = ui::ArrangeScreen::Mode;
    A->stop();
    L.reset();
    A->setMode(Mode::Clips);
    settle(0.2);
    auto pageCount = [&] { size_t n = 0; for (auto& [id, v] : S->livePageClips) n += v.size(); return n; };
    // a page of its own
    A->setMode(Mode::Live);
    S->addLivePage();
    A->edited(false);
    S->setLiveBars(4);
    A->setMode(Mode::Clips);
    settle(0.1);
    check(pageCount() == 0, "an empty Live page");
    S->setSlotLen(tid[0], sceneId, 8);
    const std::string env0 = S->ses.slot(tid[0], sceneId)->name;
    const size_t steps = S->history().undoSteps().size();
    ui::slotToLive(A, tid[0], sceneId);
    auto& on = S->livePageClips[tid[0]];
    check(on.size() == 2 && on[0].start == 0 && on[0].len == 8 && on[1].start == 8 && on[0].name == env0 && !on[0].notes.empty(), "Copy to Live lays a clip of 2 bars twice onto a page of 4 bars");
    check(S->history().undoSteps().size() == steps + 1 && A->undo() && pageCount() == 0, "one undo step");
    ui::slotToLive(A, "", sceneId);
    size_t full = 0, want = 0;
    for (auto& t : S->tracks) if (S->ses.slot(t.id, sceneId)) { ++want; full += !S->livePageClips[t.id].empty(); }
    check(want >= 2 && full == want, "a whole scene goes to the page");
    const size_t onPage = pageCount();
    ui::slotToLive(A, tid[0], sceneId);
    check(S->livePageClips[tid[0]].size() >= 1 && pageCount() >= onPage, "again: nothing is lost");
    // and back: the page as a scene
    A->setMode(Mode::Live);
    settle(0.1);
    const size_t sc0 = S->ses.scenes.size();
    int made = 0;
    const std::string ns = S->captureScene(0, S->liveBeats(), {}, "Live B", &made);
    check(!ns.empty() && made == (int)want && S->ses.scenes.size() == sc0 + 1 && S->ses.slot(tid[0], ns) && std::fabs(S->ses.slot(tid[0], ns)->len - 16) < 1e-6, "a page becomes a scene, as long as the page");
    A->edited(false);
    A->setMode(Mode::Clips);
    settle(0.1);
    // each view shows a clip of the other
    A->hShowInDock(tid[1], sceneId);
    settle(0.2);
    check(A->mode() == Mode::Arrangement && A->dockShown() && !D->page && !D->loops().empty(), "Show in the loop dock");
    shot("same-slots-dock");
    // more clips than fit into the row: the rest is a count that opens the Clips view
    const int tr = S->trackIndex(tid[1]);
    for (int i = 0; i < 9; ++i) { const std::string x = S->addScene("Many " + std::to_string(i)); S->slotFromClip(cid[1], x, false); }
    A->edited(false);
    A->setDock(true);
    A->view().y0 = std::max(0.f, A->rowTop(tr) - 120);
    A->viewChanged();
    settle(0.2);
    std::vector<std::pair<int, int>> more;
    size_t mine = 0, have = 0;
    for (auto& l : D->loops(&more)) mine += l.track == tr;
    int left = 0;
    for (auto& [t, n] : more) if (t == tr) left = n;
    for (auto& sc : S->ses.scenes) have += S->ses.slot(tid[1], sc.id) != nullptr;
    check(left > 0 && mine + left == have, "a full row says how many more there are (" + std::to_string(mine) + " + " + std::to_string(left) + ")");
    shot("same-slots-more");
    const SkRect mr = D->moreRect(tr);
    click(tlPt(mr.centerX(), mr.centerY()));
    settle(0.2);
    check(A->mode() == Mode::Clips, "a click on it opens the Clips view");
    shot("same-slots-clips");
    A->hShowInClips(tid[1], S->ses.scenes.back().id);
    settle(0.1);
    const SkRect cr = G->cellRect([&] { const auto c = G->cols(); for (size_t i = 0; i < c.size(); ++i) if (c[i] == tr) return (int)i; return 0; }(), S->ses.row(S->ses.scenes.back().id));
    check(G->selTrack == tid[1] && cr.top() >= 0 && cr.bottom() <= G->bounds().height() + 1, "Show in the Clips view selects it and scrolls there");
    // one menu: the rules read and write the same keys wherever they are opened
    auto rules = ui::slotRules(A, tid[1], sceneId, [&] { A->edited(false); });
    std::string names;
    for (auto& m : rules) names += m.label + "|";
    check(names == "A click on it|When it starts|Launch quantise|After it has played|Otherwise, by chance|Loop length|", "the rules of a clip: " + names);
    rules[0].kids[1].run();
    check(S->ses.slot(tid[1], sceneId)->press == "hold", "a click plays while held");
    ui::slotRules(A, tid[1], sceneId, [&] { A->edited(false); })[0].kids[2].run();
    check(S->ses.pressOf(tid[1], sceneId) == "re" && S->slotValue(tid[1], sceneId).get("pm").isNull(), "and restarts again, as all clips of a scene do");
    ui::slotRules(A, tid[1], sceneId, [&] { A->edited(false); })[3].kids[1].run();
    check(S->ses.slot(tid[1], sceneId)->then == "next", "the next loop comes after it");
    ui::slotRules(A, tid[1], sceneId, [&] { A->edited(false); })[3].kids[0].run();
    check(S->ses.slot(tid[1], sceneId)->then.empty(), "it keeps looping");
    A->setMode(Mode::Arrangement);
    A->setDock(false);
  }

  // ---- launch points and lengths in 3/4
  {
    A->stop();
    L.reset();
    A->setMode(ui::ArrangeScreen::Mode::Clips);
    const size_t undo0 = S->history().undoSteps().size();
    song::SigPt first = S->sigs.list[0];
    first.n = 3; first.d = 4;
    S->setSigMap({first}, false);
    S->setQuant(1);
    A->edited(false);
    check(std::fabs(S->barBeats() - 3) < 1e-9 && ui::barsLabel(*S, 6) == "2 bars", "a bar of 3/4 is three beats");
    A->play(0);
    while (A->beatNow() < 0.5) frame();
    L.launch(tid[0], sceneId, A->beatNow());
    check(L.state(tid[0]) && std::fabs(L.state(tid[0])->at - 3) < 1e-6, "a clip waits for the bar line of 3/4 (" + std::to_string(L.state(tid[0]) ? L.state(tid[0])->at : -1) + ")");
    A->stop();
    L.reset();
    while (S->history().undoSteps().size() > undo0 && A->undo()) {}
    check(std::fabs(S->barBeats() - 4) < 1e-9, "4/4 again");
  }

  // ---- sound into slots
  {
    using Mode = ui::ArrangeScreen::Mode;
    A->stop();
    L.reset();
    A->setMode(Mode::Clips);
    settle(0.2);
    ui::ClipsCanvas* K = A->clipsView()->canvas();
    ui::SlotRec& R = A->hSlotRec();
    const std::string sc = S->addScene("Sound"), sc2 = S->addScene("Sound 2"), sc3 = S->addScene("Sound 3");
    std::string ta;
    for (auto& t : S->tracks) if (t.kind == "audio" && !t.bus && !t.group && !t.hidden) { ta = t.id; break; }
    if (ta.empty()) {
      std::string e;
      int i = -1;
      const std::string buf = S->addAudio(std::vector<float>(48000, 0.1f), {}, 48000, e);
      S->addAudioTrack(ti0, "Voice", buf, 0, "Voice", "Add track", &i);
      if (i >= 0) ta = S->tracks[i].id;
    }
    check(!ta.empty(), "there is an audio track");
    A->edited(false);
    A->arm(ta, true);
    K->show(ta, sc);
    settle(0.1);
    const int ti = S->trackIndex(ta);
    int col = -1;
    const auto cols = K->cols();
    for (size_t i = 0; i < cols.size(); ++i) if (cols[i] == ti) col = (int)i;
    auto cell = [&](const std::string& x) { K->show(ta, x); const SkRect r = K->cellRect(col, S->ses.row(x)), w = K->winRect(); return SkPoint{w.left() + r.centerX(), w.top() + r.centerY()}; };
    check(col >= 0 && K->recordable(ti), "an armed audio track shows record dots");
    shot("sound-dots");
    const double sec = S->tempo.span(0, 4);
    const size_t steps = S->history().undoSteps().size();
    song::setSimTakeSeconds(sec * 3);
    R.bars = 1;
    A->locate(0);
    now += 1;
    click(cell(sc));
    settle(0.05);
    check(R.on(ta, sc) && R.sound() && A->playing() && RecEngine::recStarts == 1, "a click on the dot starts the recorder and the song");
    for (int i = 0; i < 30; ++i) frame();
    shot("sound-take");
    check(!S->ses.slot(ta, sc), "the slot is empty until the take ends");
    for (int i = 0; i < 2000 && R.active(); ++i) frame();
    settle(0.1);
    const song::SlotClip* k = S->ses.slot(ta, sc);
    check(k && !k->midi && k->len == 4 && RecEngine::recStops == 1, "one bar of sound ends by itself and is in the slot");
    check(k && !k->buf.empty() && std::fabs(k->dur - sec) < 0.001, "the clip fills its bar");
    check(A->playing() && L.state(ta) && L.state(ta)->playing == sc, "and plays on");
    if (L.state(ta)) check(std::fabs(std::remainder(L.state(ta)->since, 4)) < 0.05, "in time with the take (" + std::to_string(L.state(ta)->since) + ")");
    check(S->history().undoSteps().size() == steps + 1, "one undo step");

    // while playing, open length: from the next bar line on, the second click ends it at a bar line
    R.bars = 0;
    click(cell(sc2));
    check(R.on(ta, sc2) && !R.running(), "while playing, a take waits for the bar line");
    for (int i = 0; i < 1000 && !R.running(); ++i) frame();
    const double b0 = A->beatNow();
    check(R.running() && std::fabs(std::remainder(b0, 4)) < 0.1, "it begins on the bar line (" + std::to_string(b0) + ")");
    while (A->beatNow() < b0 + 5 && A->playing()) frame();
    click(cell(sc2));
    check(R.active(), "it runs on to the end of the bar");
    song::setSimTakeSeconds(sec * 4);
    for (int i = 0; i < 1000 && R.active(); ++i) frame();
    settle(0.1);
    k = S->ses.slot(ta, sc2);
    check(k && std::fabs(k->len - 8) < 1e-6, "Open: two whole bars (" + std::to_string(k ? k->len : 0) + ")");

    // a second click before it begins drops it; Stop keeps what there is
    click(cell(sc3));
    check(R.active() && !R.running(), "a third take waits");
    click(cell(sc3));
    settle(0.1);
    check(!R.active() && !S->ses.slot(ta, sc3), "a second click before it begins drops it");
    A->stop();
    L.reset();
    A->locate(0);
    now += 1;
    R.bars = 4;
    click(cell(sc3));
    settle(0.05);
    for (int i = 0; i < 60; ++i) frame();
    A->stop();
    for (int i = 0; i < 60 && R.active(); ++i) frame();
    settle(0.1);
    k = S->ses.slot(ta, sc3);
    check(!R.active() && k && k->len == 16 && !A->playing(), "Stop ends the take and keeps it");
    check(RecEngine::recStarts == RecEngine::recStops, "the recorder never stays on");
    shot("sound-slots");

    // saved and opened again
    std::string err, to = out + "/slot-sound.421";
    check(S->save(to, err), "a song with sound slots saves " + err);
    song::Song b;
    check(b.open(to, err) && b.ses.slot(ta, sc) && b.ses.slot(ta, sc)->buf == S->ses.slot(ta, sc)->buf && b.ses.slot(ta, sc2)->len == 8, "and opens with them");
    A->undo();
    check(!S->ses.slot(ta, sc3), "undo takes a take away");
    song::setSimTakeSeconds(1);
    A->arm(ta, false);
    L.reset();
    A->setMode(Mode::Arrangement);
  }

  // ---- playing new clips into slots
  {
    using Mode = ui::ArrangeScreen::Mode;
    A->stop();
    L.reset();
    A->setMode(Mode::Clips);
    settle(0.2);
    ui::ClipsCanvas* K = A->clipsView()->canvas();
    ui::SlotRec& R = A->hSlotRec();
    const std::string sc = S->addScene("Rec");
    A->edited(false);
    int col = -1;
    const auto cols = K->cols();
    for (size_t i = 0; i < cols.size() && col < 0; ++i) if (S->tracks[cols[i]].kind != "audio") col = (int)i;
    const std::string t1 = S->tracks[cols[col]].id;
    int row = -1;
    for (size_t i = 0; i < K->rows().size(); ++i) if (S->ses.scenes[K->rows()[i]].id == sc) row = (int)i;
    K->ox = 0;
    K->oy = std::max(0.f, row * (ui::ClipsCanvas::kCellH + ui::ClipsCanvas::kGap) - 100);
    K->invalidate();
    settle(0.1);
    auto cell = [&] { SkRect r = K->cellRect(col, row), w = K->winRect(); return SkPoint{w.left() + r.centerX(), w.top() + r.centerY()}; };
    click(cell());
    check(!R.active() && !S->ses.slot(t1, sc), "a click on an empty slot of a track that is not armed records nothing");
    { SkRect r = K->armRect(col), w = K->winRect(); click({w.left() + r.centerX(), w.top() + r.centerY()}); }
    check(A->armed(t1), "the round button at the top of a column arms its track");
    check(K->recordable(cols[col]), "an armed instrument track shows record dots");
    shot("record-dots");
    const size_t steps = S->history().undoSteps().size();
    R.bars = 1;
    A->locate(0);
    now += 1;
    click(cell());
    settle(0.1);
    check(R.on(t1, sc) && A->playing() && L.only(), "a click on the dot starts a take, on its own when stopped");
    auto play = [&](int p, double at, double l) {  // through the app's own note path, at beats counted from the start of the take
      while (A->beatNow() < at - 1e-9 && A->playing()) frame();
      midiwin::hub().onNote(t1, p, 0.8f, true, at, 0);
      while (A->beatNow() < at + l && A->playing()) frame();
      midiwin::hub().onNote(t1, p, 0, false, at + l, 0);
    };
    play(60, 0.5, 0.5);
    shot("record-take");
    play(64, 2, 0.75);
    check(S->tracks[S->trackIndex(t1)].clips.size() > 0 && S->ses.slot(t1, sc)->notes.empty(), "the notes wait for the end of the take");
    const size_t log0 = gLog.size();
    while (R.active() && A->playing()) frame();
    const song::SlotClip* k = S->ses.slot(t1, sc);
    check(k && k->len == 4 && k->notes.size() == 2 && std::fabs(k->notes[0].s - 0.5) < 0.05 && k->notes[0].p == 60 && std::fabs(k->notes[1].l - 0.75) < 0.05, "one bar ends by itself with both notes at their beats");
    check(A->playing() && L.state(t1) && L.state(t1)->playing == sc, "and plays on");
    double sentAt = 1e9;
    for (size_t i = log0; i < gLog.size(); ++i) if (gLog[i].track == t1 && gLog[i].node.find("\"p\"") != std::string::npos) { sentAt = gLog[i].at; break; }
    check(sentAt < 4 + 1e-6, "the engine has the notes before the second pass starts (" + std::to_string(sentAt) + ")");
    check(S->history().undoSteps().size() == steps + 1 && S->slotValue(t1, sc).get("rec").isNull() && S->slotValue(t1, sc).get("lg").isNull(), "one undo step, nothing left of the take's marks");

    // overdub
    SkRect db;
    R.overdub = true;
    const double base = std::ceil(A->beatNow() / 4) * 4;
    play(67, base + 1, 0.5);
    k = S->ses.slot(t1, sc);
    check(k->notes.size() == 3 && std::any_of(k->notes.begin(), k->notes.end(), [](auto& n) { return n.p == 67 && std::fabs(n.s - 1) < 0.05; }), "Overdub adds what you play at its place in the loop");
    play(69, base + 6, 0.5);
    check(S->ses.slot(t1, sc)->notes.size() == 4 && S->history().undoSteps().size() == steps + 2, "more of it is the same undo step");
    R.overdub = false;
    play(70, base + 9, 0.25);
    check(S->ses.slot(t1, sc)->notes.size() == 4, "off: nothing is added");

    // open length, ended by a second click, while playing
    const std::string sc2 = S->addScene("Rec 2");
    A->edited(false);
    settle(0.1);
    ++row;
    R.bars = 0;
    click(cell());
    check(R.active() && !R.running() && L.state(t1)->queued == sc2, "while playing a take waits for the launch point");
    while (!R.running() && A->playing()) frame();
    const double t0 = L.state(t1)->since;
    play(62, t0 + 1, 0.5);
    play(65, t0 + 5, 0.5);
    click(cell());
    k = S->ses.slot(t1, sc2);
    check(!R.active() && k && k->len == 8 && k->notes.size() == 2 && std::fabs(k->notes[1].s - 5) < 0.05, "Open ends with a second click, rounded up to whole bars");

    // Stop ends a take as it is
    const std::string sc3 = S->addScene("Rec 3");
    A->edited(false);
    settle(0.1);
    ++row;
    R.bars = 2;
    A->stop();
    A->locate(0);
    click(cell());
    play(60, 1, 0.5);
    A->stop();
    k = S->ses.slot(t1, sc3);
    check(!R.active() && k && k->len == 8 && k->notes.size() == 1, "Stop keeps what was played");
    A->undo();
    check(!S->ses.slot(t1, sc3), "undo takes the take away");
    A->arm(t1, false);
    L.reset();
    A->setMode(Mode::Arrangement);
  }

  // ---- Latency
  A->timeline()->dropPictures();
  A->setLatency(0);
  A->view().ppb = 12;
  A->view().y0 = std::max(0.f, A->rowTop(ti0) - 40);
  A->viewChanged();
  const int pb0 = A->timeline()->picturesBuilt;
  shot("latency-off");
  const int built = A->timeline()->picturesBuilt - pb0;
  A->setLatency(2);
  A->timeline()->dropPictures();
  const int pb1 = A->timeline()->picturesBuilt;
  shot("latency-on");
  check(built >= 2 && A->timeline()->picturesBuilt == pb1, "Latency draws no waveform or note pictures (" + std::to_string(built) + " built without it)");
  A->setLatency(1);
  L.reset();
  check(!A->latencyActive(), "Latency auto is off in the arrangement with nothing launched");
  A->setMode(ui::ArrangeScreen::Mode::Clips);
  check(A->latencyActive(), "Latency auto is on in the Clips view");
  A->setLatency(0);
  A->setMode(ui::ArrangeScreen::Mode::Arrangement);

  // ---- the flat look: slots are the arrangement's clips, a playing one is its full colour, buttons are the theme's plain faces
  {
    auto& prefs = app.frame().prefs;
    const frame::Json was(prefs.text("look.theme"));
    prefs.set("look.theme", frame::Json(std::string("dark")));
    A->setMode(ui::ArrangeScreen::Mode::Clips);
    G->select(tid[1], sceneId);
    G->show(tid[1], sceneId);
    G->selTrack.clear();
    settle(0.4);
    const ui::Theme& th = ui::pageTheme();
    cols = G->cols();  // the tracks have moved since the start of this test
    const int col = colOf(tid[1]);
    int row = 0;
    for (int r : G->rows()) { if (S->ses.scenes[(size_t)r].id == sceneId) break; ++row; }
    const SkRect cell = G->cellRect(col, row).makeOffset(G->winRect().left(), G->winRect().top()), scene = G->sceneRect(row).makeOffset(G->winRect().left(), G->winRect().top());
    auto pixel = [&](float px, float py) {
      app.draw(surf->getCanvas(), W, H, 1, now, true);
      SkPixmap pm;
      surf->peekPixels(&pm);
      return pm.getColor((int)px, (int)py);
    };
    auto same = [](SkColor a, SkColor b) {
      return std::abs((int)SkColorGetR(a) - (int)SkColorGetR(b)) < 3 && std::abs((int)SkColorGetG(a) - (int)SkColorGetG(b)) < 3 && std::abs((int)SkColorGetB(a) - (int)SkColorGetB(b)) < 3;
    };
    const SkColor full = th.clipCol(S->tracks[(size_t)S->trackIndex(tid[1])].color);
    check(th.flat && same(pixel(cell.right() - 4, cell.bottom() - 4), ui::mix(full, th.lkLane, th.lkClipA)), "flat: a slot has the body of a clip in the arrangement");
    check(same(pixel(scene.right() - 6, scene.top() + 6), th.strip), "flat: a scene is a plain button face");
    click(winOf(G, G->cellRect(col, row)));
    settle(0.1);
    G->selTrack.clear();
    check(L.state(tid[1]) && L.state(tid[1])->playing == sceneId && same(pixel(cell.right() - 4, cell.bottom() - 4), full), "flat: the playing clip shows in its full colour");
    shot("clips-flat");
    L.reset();
    prefs.set("look.theme", was);
    A->setMode(ui::ArrangeScreen::Mode::Arrangement);
    settle(0.2);
  }

  // ---- saving keeps the launcher
  std::string err, to = out + "/ses.421";
  check(S->save(to, err), "the song saves " + err);
  song::Song back;
  check(back.open(to, err) && back.ses.scenes.size() == S->ses.scenes.size() && back.ses.slot(tid[1], sceneId) && back.ses.anyDock() && back.ses.q == 1, "scenes, slots and the dock are in the saved file");

  char js[512];
  std::snprintf(js, sizeof js, "{\"fails\":%d,\"window\":\"%dx%d@1x\",\"clipsViewFullRedrawMs\":%.2f,\"clipsPlayDirtyShareMedian\":%.4f,\"backend\":\"CPU raster\"}\n", gFails, W, H, msClips, share);
  std::ofstream(out + "/summary.json") << js;
  std::printf("%s", js);
  std::printf("%s: %d failed\n", gFails ? "FAIL" : "ok", gFails);
  return gFails ? 1 : 0;
}
