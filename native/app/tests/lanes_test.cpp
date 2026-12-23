// Fortuan Native: automation by hand (arrange/lane_hand.h), driven with real pointer and key events, no sound.
//   fortuan_native_lanes_test --out DIR [--song FILE]   (exit code 0 = every check passed; PNGs in DIR)
// The pencil, dots, bends, the trim handle, the shape menu's preview, the selection box, clip envelopes as blocks.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <tuple>

#include "arrange/lane_hand.h"
#include "arrange/lane_list.h"
#include "core/app_core.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "song/env_layers.h"
#include "song/shape.h"

namespace fs = std::filesystem;
using namespace fn;
using song::Pt;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
std::string n2(double v) { char t[32]; std::snprintf(t, sizeof t, "%.3f", v); return t; }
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
}  // namespace

int main(int argc, char** argv) {
  std::string out = "lanes-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i + 1 < argc; i += 2) {
    std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    else if (a == "--song") songPath = argv[i + 1];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::create_directories(out + "/state");
  for (auto& e : fs::directory_iterator(out + "/state")) fs::remove_all(e.path());
  TestHost host;
  host.dir = out + "/state";
  const int W = 1440, H = 900;
  AppCore app(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  std::vector<double> ms, share;
  bool rec = false;
  auto frame = [&] {
    now += 1 / 60.0;
    if (!app.needsFrame(now)) return;
    auto t0 = std::chrono::steady_clock::now();
    app.draw(surf->getCanvas(), W, H, 1, now);
    if (rec) { ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()); share.push_back(app.ui().stats().dirtyShare); }
    app.frameDone({1, -1, 16});
  };
  auto settle = [&](double s) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
  auto shot = [&](const std::string& name) {
    app.draw(surf->getCanvas(), W, H, 1, now, true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  };
  settle(0.2);
  check(app.openSong(songPath), "the song opens");
  ui::ArrangeScreen* A = app.arrangement();
  settle(0.5);
  song::Song* S = A->song();
  int pad = S->trackIndex("ubtuq6r6");
  check(pad >= 0 && S->tracks[pad].clips.size() >= 3, "the Pad has its clips");
  if (pad < 0) return 1;
  const std::string tid = S->tracks[pad].id, pid = "t:" + tid + ":vol", key = "p:" + pid;
  A->snap = "1/4";
  A->view().ppb = 8; A->view().x0 = 0; A->view().laneH = 60;
  A->view().y0 = A->rowTop(pad) - 60;
  S->showLane(pad, key, true);
  S->showLane(pad, "vol", true);
  A->edited(false);
  settle(0.2);
  const SkRect tw = A->timeline()->winRect();
  ui::LaneHand& hand = A->timeline()->hand();
  auto lane = [&](const std::string& k) { for (size_t i = 0; i < S->tracks[pad].lanes.size(); ++i) if (S->tracks[pad].lanes[i].key == k) return (int)i; return -1; };
  auto X = [&](double b) { return tw.left() + float((b - A->view().x0) * A->view().ppb); };
  auto Yk = [&](double v, const std::string& k) { return tw.top() + ui::LaneHand::yOf(v, A->laneTop(pad, lane(k)) - A->view().y0, A->view().laneH, k[0] == 'p' && k[1] == ':'); };
  auto Y = [&](double v) { return Yk(v, key); };
  auto E = [&](double v) { return Yk(v, "vol"); };
  auto bar = [&] { return tw.top() + A->laneTop(pad, lane("vol")) - A->view().y0 + 5; };
  auto move = [&](float x, float y, int b = 0, uint32_t m = 0) { app.pointer({PointerEvent::Move, x, y, b, 1, m}); frame(); };
  auto press = [&](float x, float y, int b = 0, uint32_t m = 0, int clicks = 1) { app.pointer({PointerEvent::Move, x, y, 0, 1, m}); app.pointer({PointerEvent::Down, x, y, b, clicks, m}); };
  auto release = [&](float x, float y, int b = 0, uint32_t m = 0) { app.pointer({PointerEvent::Up, x, y, b, 1, m}); frame(); };
  auto drag = [&](float x0, float y0, float x1, float y1, int b = 0, uint32_t m = 0) {
    press(x0, y0, b, m);
    for (int i = 1; i <= 8; ++i) move(x0 + (x1 - x0) * i / 8, y0 + (y1 - y0) * i / 8, b, m);
    release(x1, y1, b, m);
  };
  auto click = [&](float x, float y, int b = 0, uint32_t m = 0, int clicks = 1) { press(x, y, b, m, clicks); release(x, y, b, m); };
  auto pts = [&]() -> std::vector<Pt> { auto it = S->pauto.find(pid); return it == S->pauto.end() ? std::vector<Pt>{} : it->second; };
  auto steps = [&] { return S->history().undoSteps().size(); };
  auto set = [&](std::vector<std::pair<double, double>> v) {
    std::vector<Pt> p;
    for (auto& q : v) { Pt d; d.b = q.first; d.v = q.second; p.push_back(d); }
    S->setPoints(pad, key, "", p, false, "test");
    A->autoChanged();
    frame();
  };
  auto key1 = [&](Key k, uint32_t m = 0) { KeyEvent e; e.key = k; e.mods = m; e.down = true; app.key(e); e.down = false; app.key(e); frame(); };
  auto about = [](double a, double b, double t = 0.02) { return std::fabs(a - b) <= t; };
  auto say = [&](const std::vector<Pt>& p) { std::string s; for (const Pt& q : p) s += "(" + n2(q.b) + "," + n2(q.v) + (q.c ? " c" + n2(q.c) : "") + q.s + ") "; return s; };
  // the open menus' rows
  std::function<ui::View*(ui::View*, const std::string&)> find = [&](ui::View* v, const std::string& t) -> ui::View* {
    if (v->describe().rfind(t, 0) == 0 && !v->children().empty()) return v;
    for (auto& c : v->children()) if (ui::View* r = find(c.get(), t)) return r;
    return nullptr;
  };
  auto row = [&](const std::string& t) -> ui::View* {
    auto ls = app.ui().layers();
    for (size_t i = ls.size(); i-- > 0;) if (ui::View* r = find(ls[i], t)) return r;
    return nullptr;
  };
  auto pick = [&](const std::string& t) {
    settle(0.05);
    ui::View* r = row(t);
    if (!r) { check(false, "menu row: " + t); return; }
    const SkRect w = r->winRect();
    click(w.centerX(), w.centerY());
    settle(0.05);
  };
  auto shut = [&] { for (ui::View* l : app.ui().layers()) app.ui().closeLayer(l); frame(); };

  // ================================================================ one colour for each automation, open or folded, and lines one pixel thin
  {
    const std::vector<std::string> open0 = {key, "vol"};
    const std::string panKey = "p:t:" + tid + ":pan";
    const double o = S->tracks[pad].clips[0].start, x0 = A->view().x0;
    A->view().x0 = std::max(0.0, o - 4);
    auto put = [&](const std::string& k, std::vector<std::pair<double, double>> v) {
      std::vector<Pt> p;
      for (auto& q : v) { Pt d; d.b = o + q.first; d.v = q.second; p.push_back(d); }
      S->setPoints(pad, k, "", p, false, "test");
    };
    put(key, {{0, 0.9}, {6, 0.9}, {6, 0.2}, {9, 0.3}, {9, 0.9}, {60, 0.9}});  // steps: two dots on one beat
    put(panKey, {{0, 0.45}, {8, 0.45}, {16, 0.7}, {60, 0.7}});
    auto surf2 = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 2, H * 2, SkColorSpace::MakeSRGB()));
    SkPixmap pm;
    auto shot2 = [&](const std::string& name) {
      A->autoChanged();
      settle(0.4);
      app.draw(surf2->getCanvas(), W * 2, H * 2, 2, now, true);
      surf2->peekPixels(&pm);
      SkFILEWStream f((out + "/" + name + ".png").c_str());
      SkPngEncoder::Encode(&f, pm, {});
    };
    auto rows = [&](double b, float y0, float y1, SkColor c) {  // the pixel rows of that colour at a beat
      std::vector<int> r;
      for (int y = int(y0 * 2); y < int(y1 * 2); ++y) if (pm.getColor(int(X(o + b) * 2), y) == c) r.push_back(y);
      return r;
    };
    S->setLanes(pad, {key, panKey});
    A->edited(false);
    shot2("own-colours-open");
    const SkColor cv = hand.colour(tid, key), cp = hand.colour(tid, panKey);
    check(cv != cp, "two automations, two colours");
    for (auto& [k, c, v] : std::vector<std::tuple<std::string, SkColor, double>>{{key, cv, 0.9}, {panKey, cp, 0.45}}) {
      const float top = tw.top() + A->laneTop(pad, lane(k)) - A->view().y0;
      const auto r = rows(3, top, top + 60, c);
      check(r.size() == 1 && std::fabs(r[0] / 2.f - Yk(v, k)) <= 1, "an open lane's line has the automation's colour, one pixel thin (" + std::to_string(r.size()) + " rows)");
      if (r.empty()) continue;
      const int x = int(X(o + 3) * 2);
      check(pm.getColor(x, r[0] - 1) == pm.getColor(x, r[0] - 3) && pm.getColor(x, r[0] + 1) == pm.getColor(x, r[0] + 3), "nothing soft beside it");
    }
    S->setLanes(pad, {});
    A->edited(false);
    shot2("own-colours-folded");
    const float t0 = tw.top() + A->rowTop(pad) - A->view().y0, t1 = t0 + A->rowHeight(pad);
    const auto a = rows(3, t0, t1, cv), low = rows(7.5, t0, t1, cv), up = rows(14, t0, t1, cv), p = rows(3, t0, t1, cp);
    check(a.size() == 1 && p.size() == 1, "folded: the same colours, one pixel thin (" + std::to_string(a.size()) + ", " + std::to_string(p.size()) + ")");
    check(!a.empty() && up == a, "folded: after a step the line is where it plays, not on a slope");
    check(!a.empty() && (low.empty() || low[0] > a[0] + 10), "folded: and low between the steps");
    {  // under the pointer the lines stay, behind the clip's notes
      auto count = [&](std::vector<std::pair<int, int>>* at) {
        int n = 0;
        for (int x = int(X(o) * 2) + 4; x < int(X(o + 16) * 2); ++x)
          for (int y = int(t0 * 2); y < int(t1 * 2); ++y) if (pm.getColor(x, y) == cv) { ++n; if (at) at->push_back({x, y}); }
        return n;
      };
      std::vector<std::pair<int, int>> away;
      const int n0 = count(&away);
      move(X(o + 3), t1 - 12);  // on the clip, away from its lines
      shot2("own-colours-folded-pointer");
      std::vector<std::pair<int, int>> over;
      const int n1 = count(&over);
      bool same = true;
      for (auto& q : over) same &= std::find(away.begin(), away.end(), q) != away.end();
      check(n1 > n0 / 2 && n1 <= n0 && same, "folded: the lines stay on the clip under the pointer, behind its notes (" + std::to_string(n1) + " of " + std::to_string(n0) + " pixels)");
      // the line under the pointer goes bright (lighter, two pixels, in front of the notes), the track's others faint
      const SkColor lit = fn::ui::mix(cv, 0xffffffff, 0.7f);
      move(X(o + 3), a[0] / 2.f + 1);
      shot2("own-colours-folded-bright");
      check(hand.nearKey() == key, "folded: the pointer on a line picks it (" + hand.nearKey() + ")");
      const auto b3 = rows(3, t0, t1, lit);
      check(b3.size() == 2 && !a.empty() && std::abs(b3[0] - a[0]) <= 1, "folded: the line under the pointer is lighter and two pixels (" + std::to_string(b3.size()) + " rows)");
      check(rows(3, t0, t1, cp).empty() && rows(3, t0, t1, cv).empty(), "folded: the other line is faint");
      int plain = 0, farLit = 0;  // the same on the track's next clip
      for (int x = int(X(o + 40) * 2); x < int(X(o + 56) * 2); ++x)
        for (int y = int(t0 * 2); y < int(t1 * 2); ++y) { plain += pm.getColor(x, y) == cp; farLit += pm.getColor(x, y) == lit; }
      check(plain == 0 && farLit > 0, "folded: bright and faint along the whole track (" + std::to_string(farLit) + " bright pixels further on)");
      move(X(o + 3), t1 - 12);
      shot2("own-colours-folded-between");
      check(hand.nearKey().empty() && rows(3, t0, t1, lit).empty() && rows(44, t0, t1, cp).size() == 1, "folded: away from the lines they are all as before (" + hand.nearKey() + ")");
      move(X(o + 3), tw.top() - 4);
      shot2("own-colours-folded");
    }
    // the colours stay when another automation comes, goes or is switched off, and after saving and opening
    const std::string third = "p:s:" + tid + ":aaa";  // sorts before both
    const fm::Value two = S->value();
    put(third, {{0, 0.1}, {8, 0.2}});
    const SkColor ct = hand.colour(tid, third);
    check(hand.colour(tid, key) == cv && hand.colour(tid, panKey) == cp && ct != cv && ct != cp, "a third automation gets a colour of its own, the others keep theirs");
    std::string err;
    song::Song again;
    check(S->saveCopy(out + "/colours.421", err) && again.open(out + "/colours.421", err), "saved and opened " + err);
    auto cols = song::autoColours(again.value());
    check(cols[key.substr(2)] == cv && cols[panKey.substr(2)] == cp && cols[third.substr(2)] == ct, "the same colours after opening it again");
    fm::Value old = fm::objWithout(two, fm::key("acol"));
    song::Song before;
    before.openValue(old, "");
    auto c0 = song::autoColours(before.value());
    const int bt = before.trackIndex(tid);
    std::vector<Pt> some(2);
    some[1].b = 8; some[1].v = 0.5;
    before.setPoints(bt, third, "", some, false, "test");
    auto c1 = song::autoColours(before.value());
    bool kept = c0.size() >= 2 && c1.size() == c0.size() + 1;
    for (auto& [id, c] : c0) kept = kept && c1[id] == c;
    check(kept, "a song without saved colours keeps the ones it showed when an automation is added");
    const int at = before.trackIndex(tid);
    auto made = before.duplicateTracks({at});
    auto c2 = song::autoColours(before.value());
    check(made.size() == 1 && c2["t:" + (made.empty() ? "" : made[0]) + ":vol"] == c1[pid] && c2[pid] == c1[pid], "a copied track has the same colours");
    A->undo();
    check(hand.colour(tid, key) == cv && hand.colour(tid, panKey) == cp && fm::equal(S->value(), two), "undo takes the third away, one step");
    A->undo(); A->undo(); A->undo(); A->undo();
    S->setLanes(pad, open0);
    A->view().x0 = x0;
    A->edited(false);
    settle(0.4);
    check(pts().empty() && lane(key) >= 0 && lane("vol") >= 0, "back to where it was");
  }
  // ================================================================ the pencil
  {
    size_t s0 = steps();
    press(X(4), Y(0.5));
    rec = true;
    for (int i = 1; i <= 160; ++i) { const double b = 4 + i * 0.4; move(X(b), Y(0.5 + 0.4 * std::sin((b - 4) / 64 * 2 * 3.14159265))); }
    rec = false;
    const size_t raw = pts().size();
    release(X(68), Y(0.5));
    const auto p = pts();
    double worst = 0;
    for (double b = 6; b < 67; b += 0.5) worst = std::max(worst, std::fabs(song::ptsAt(p, b, 0) - (0.5 + 0.4 * std::sin((b - 4) / 64 * 2 * 3.14159265))));
    check(worst < 0.05, "the pencil follows the hand along a wave (off by " + n2(worst) + " at most)");
    check(p.size() >= 4 && p.size() < raw / 3, "the drawn line is thinned on release: " + std::to_string(raw) + " to " + std::to_string(p.size()) + " dots");
    check(steps() == s0 + 1, "a stroke is one undo step (" + std::to_string(steps() - s0) + ")");
    std::sort(ms.begin(), ms.end());
    std::sort(share.begin(), share.end());
    std::printf("while drawing: frame median %.2f ms, redraws %.1f %% of the window\n", ms[ms.size() / 2], share[share.size() / 2] * 100);
    check(share[share.size() / 2] < 0.12, "a stroke redraws only its lane");
    shot("pencil");
    press(X(20), Y(0.1));
    for (int i = 1; i <= 10; ++i) move(X(20 + i), Y(0.1));
    release(X(30), Y(0.1));
    check(about(song::ptsAt(pts(), 25, 0), 0.1) && about(song::ptsAt(pts(), 40, 0), 0.5 + 0.4 * std::sin(36 / 64.0 * 2 * 3.14159265), 0.05), "drawing over a part replaces that part only");
    A->undo(); A->undo();
    check(pts().empty(), "undo takes the strokes back");
  }
  // ================================================================ dots
  {
    set({{8, 0.5}, {16, 0.8}, {24, 0.2}, {40, 0.6}});
    click(X(30.1), Y(0.9));
    check(pts().size() == 5 && about(pts()[3].b, 30) && about(pts()[3].v, 0.9), "a click adds one dot, on the grid " + say(pts()));
    click(X(30), Y(0.9), 0, 0, 2);
    check(pts().size() == 4, "a double-click on a dot takes it away");
    drag(X(16), Y(0.8), X(19.2), Y(0.4));
    check(about(pts()[1].b, 19) && about(pts()[1].v, 0.4), "a dot follows the pointer on the grid " + say(pts()));
    drag(X(19), Y(0.4), X(21.4), Y(0.4), 0, kPrimary);
    check(about(pts()[1].b, 21.4, 0.05), "Cmd while dragging: no snap (" + n2(pts()[1].b) + ")");
    drag(X(21.4), Y(0.4), X(28), Y(0.4));
    check(pts().size() == 4 && about(pts()[1].b, 24) && about(pts()[2].b, 28), "a dot can be dragged past its neighbour " + say(pts()));
    set({{8, 0.5}, {16, 0.8}, {24, 0.2}, {40, 0.6}});
    click(X(16), Y(0.8));
    click(X(24), Y(0.2), 0, kShift);
    check(hand.dots().size() == 2, "Shift-click adds a dot to the selection");
    size_t s0 = steps();
    drag(X(16), Y(0.8), X(20), Y(0.7));
    auto p = pts();
    check(about(p[1].b, 20) && about(p[2].b, 28) && about(p[1].v, 0.7) && about(p[2].v, 0.1), "selected dots move together " + say(p));
    check(hand.dots().size() == 2 && steps() == s0 + 1, "they stay selected; one undo step");
    drag(X(20), Y(0.7), X(48), Y(0.7), 0, kShift);
    p = pts();
    check(p.size() == 6 && about(p[4].b, 48) && about(p[5].b, 56), "Shift-drag copies them " + say(p));
    key1(Key::Left);
    check(about(pts()[4].b, 47), "the arrow keys nudge by a grid step (" + n2(pts()[4].b) + ")");
    key1(Key::Delete);
    check(pts().size() == 4 && hand.dots().empty(), "Delete takes the selected dots away");
    drag(X(17), Y(0.95), X(30), Y(0.02), 1);
    check(hand.dots().size() == 2, "a right-drag box selects the dots inside it (" + std::to_string(hand.dots().size()) + ")");
    shot("dots");
    key1(Key::C, kPrimary);
    A->locate(60);
    key1(Key::V, kPrimary);
    p = pts();
    check(p.size() == 6 && about(p[4].b, 60) && about(p[5].b, 68), "copy and paste put dots at the play position " + say(p));
    key1(Key::Escape);
    check(!hand.any(), "Escape lets go of the selection");
    {
      const auto was = pts();
      const size_t s1 = steps();
      click(X(40), Y(0.6), 1, kShift);
      check(hand.dots().size() == 1 && pts().size() == was.size() && steps() == s1, "Shift-right-click on a dot selects it (" + std::to_string(hand.dots().size()) + ", " + std::to_string(app.ui().layers().size()) + " layers, " + n2(X(40)) + ", " + n2(Y(0.6)) + ")");
      click(X(40), Y(0.6), 1);
      const auto rest = pts();
      check(rest.size() == was.size() - 1 && std::none_of(rest.begin(), rest.end(), [&](const Pt& q) { return about(q.b, 40); }) && !hand.any() && !app.ui().topLayer(),
            "a right-click on a dot takes it away at once " + say(pts()) + (hand.any() ? "something is selected " : "") + (app.ui().topLayer() ? app.ui().topLayer()->describe() : "") + " (" + std::to_string(app.ui().layers().size()) + " layers)");
      check(steps() == s1 + 1, "that is one undo step");
      A->undo();
      check(pts().size() == was.size(), "undo brings the dot back");
      // a dot of a clip's envelope too
      const std::string cid = S->tracks[pad].clips[0].id;
      const double at = S->tracks[pad].clips[0].start;
      std::vector<Pt> ep;
      for (double b : {1.0, 6.0, 12.0}) { Pt q; q.b = b; q.v = 0.6; ep.push_back(q); }
      S->setPoints(pad, "vol", cid, ep, false, "test");
      A->edited(false);
      settle(0.05);
      const size_t s2 = steps();
      click(X(at + 6), E(0.6), 1);
      const auto* left = S->lanePoints(pad, "vol", cid);
      check(left && left->size() == 2 && steps() == s2 + 1, "the same on a clip envelope");
      A->undo();
      A->undo();
      settle(0.05);
    }
    const double x0 = A->view().x0;
    set({{40, 0.5}, {60, 0.5}});
    drag(X(20), Y(0.5), X(14), Y(0.5));
    check(pts().size() == 2 && A->view().x0 > x0 + 4, "left of the first dot the lane is background: the view moves (" + n2(A->view().x0) + ")");
    A->timeline()->stopGlide();  // on a slow machine the view still glides from that throw
    A->view().x0 = 0;
    A->viewChanged();
    frame();
  }
  // ================================================================ lines: bend, move, shapes, trim
  {
    A->view().ppb = 24;
    A->viewChanged();
    set({{2, 0.2}, {10, 0.8}, {20, 0.4}});
    click(X(2), Y(0.2));
    drag(X(6), Y(0.5), X(6), Y(0.3));
    auto p = pts();
    check(p.size() == 3 && about(song::ptsAt(p, 6, 0), 0.3), "the diamond in the middle bends the line to the pointer (" + n2(song::ptsAt(p, 6, 0)) + ")");
    shot("bend");
    set({{2, 0.2}, {10, 0.8}, {20, 0.4}});
    drag(X(8), Y(0.65), X(8), Y(0.75), 0, kAlt);
    p = pts();
    check(about(p[0].v, 0.3) && about(p[1].v, 0.9) && about(p[2].v, 0.4), "Alt-drag moves a line with both its dots " + say(p));
    const auto before = pts();
    const size_t s0 = steps();
    click(X(6), Y(0.6), 1);
    settle(0.05);
    ui::View* r = row("Stairs");
    check(r != nullptr, "a right-click on a line opens its shapes");
    if (r) {
      const SkRect w = r->winRect();
      move(w.centerX(), w.centerY());
      check(pts()[0].s == "st", "resting on Stairs shows it on the lane");
      shot("shape-preview");
      if (ui::View* h = row("Hold")) { const SkRect q = h->winRect(); move(q.centerX(), q.centerY()); }
      check(pts()[0].s == "h", "the next row shows the next shape");
    }
    shut();
    check(pts()[0].s.empty() && pts()[0].c == before[0].c && steps() == s0, "closing the menu puts the line back, no undo step");
    click(X(6), Y(0.6), 1);
    pick("S-curve");
    check(pts()[0].s == "sc" && steps() == s0 + 1, "a click keeps the shape: one undo step (" + pts()[0].s + ")");
    set({{4, 0.4}, {10, 0.8}, {20, 0.5}});
    move(X(6), Y(0.2));
    SkPoint at;
    const bool shown = hand.handleAt(pad, lane(key), &at);
    check(shown, "the trim handle shows on the line under the pointer");
    shot("trim");
    if (shown) {
      const float hx = tw.left() + at.x(), hy = tw.top() + at.y();
      drag(hx, hy, hx, hy - 0.1f * (A->view().laneH - 8));
      p = pts();
      check(about(p[0].v, 0.5) && about(p[1].v, 0.9) && about(p[2].v, 0.6), "the handle moves the whole line " + say(p));
      move(X(6), Y(0.2));
      hand.handleAt(pad, lane(key), &at);  // it went along with the line
      drag(tw.left() + at.x(), tw.top() + at.y(), tw.left() + at.x(), tw.top() + at.y() - 300);
      check(about(pts()[0].v, 1) && about(pts()[2].v, 1), "pushed against the top it is flat " + say(pts()));
      move(X(6), Y(0.2));
      if (hand.handleAt(pad, lane(key), &at)) drag(tw.left() + at.x(), tw.top() + at.y(), tw.left() + at.x(), tw.top() + at.y() + 0.7f * (A->view().laneH - 8));
      p = pts();
      check(p[1].v > p[0].v + 0.2, "pulled back, its form returns " + say(p));
    }
    set({{4, 0.4}, {10, 0.8}, {20, 0.5}});
    move(X(6), Y(0.2));
    if (hand.handleAt(pad, lane(key), &at)) {
      const float hx = tw.left() + at.x(), hy = tw.top() + at.y();
      drag(hx, hy, hx, hy + 0.25f * (A->view().laneH - 8), 0, kShift);
      p = pts();
      check(about(p[1].v - p[0].v, 0.2, 0.03) && about((p[0].v + p[1].v) / 2, 0.6, 0.03), "with Shift it stretches around the middle " + say(p));
    }
    A->undo();
    check(about(pts()[1].v, 0.8), "undo gives the line back");
  }
  // ================================================================ clip envelopes
  {
    A->view().ppb = 8;
    A->view().x0 = 0;  // the hand moved it further up
    A->viewChanged();
    frame();
    const std::string c1 = S->tracks[pad].clips[0].id, c2 = S->tracks[pad].clips[1].id;
    auto cl = [&](const std::string& id) -> const song::Clip& { int a, b; S->findClip(id, a, b); return S->tracks[a].clips[b]; };
    auto pieces = [&] { return S->tracks[pad].envP["vol"]; };
    auto play = [&](const std::string& id, double b) { int a, k; S->findClip(id, a, k); return song::ptsAt(song::envPlay(S->tracks[a], k, "vol"), b, -1); };
    press(X(2), E(0.2));
    for (int i = 1; i <= 40; ++i) move(X(2 + i * 0.5), E(0.2 + 0.6 * i / 40));
    release(X(22), E(0.8));
    check(cl(c1).envL.count("vol") && cl(c1).envL.at("vol").size() == 1 && about(play(c1, 12), 0.5, 0.04), "the pencil makes an envelope in the clip (" + n2(play(c1, 12)) + ")");
    check(cl(c1).env.count("vol") > 0, "the clip's own dots are there for the engine");
    click(X(10), bar());
    check(hand.envs().size() == 1, "a click on the name bar selects the envelope");
    shot("envelope");
    size_t s0 = steps();
    drag(X(32) - 3, bar(), X(20) - 3, bar());
    auto P = pieces();
    check(P.size() == 1 && about(P[0].as, 0) && about(P[0].ae, 20) && steps() == s0 + 1, "the tab at its end makes it shorter (to " + n2(P.empty() ? -1 : P[0].ae) + ")");
    check(cl(c1).envL.at("vol")[0].pts.back().b > 21, "no dot is lost by that");
    drag(X(8), bar(), X(40), bar());
    P = pieces();
    check(!cl(c1).envL.count("vol") && cl(c2).envL.count("vol") && P.size() == 1 && about(P[0].as, 32) && about(P[0].ae, 52), "the bar drags it into the next clip (" + (P.empty() ? std::string("gone") : n2(P[0].as) + " to " + n2(P[0].ae)) + ")");
    check(about(play(c2, 12), 0.5, 0.04), "it plays the same line there (" + n2(play(c2, 12)) + ")");
    drag(X(36), bar(), X(4), bar(), 0, kAlt);
    P = pieces();
    check(P.size() == 2 && cl(c1).envL.count("vol") && cl(c2).envL.count("vol"), "Alt-drag copies it");
    check(hand.envs().size() == 1 && hand.envs().begin()->clip == c1, "the copy is selected");
    drag(X(8), bar(), X(8), bar());
    click(X(40), bar(), 0, kShift);
    check(hand.envs().size() == 2, "Shift-click adds an envelope to the selection");
    s0 = steps();
    drag(X(8), bar(), X(12), bar());
    P = pieces();
    check(P.size() == 2 && about(P[0].as, 4) && about(P[1].as, 36) && steps() == s0 + 1, "selected envelopes move together (" + n2(P[0].as) + ", " + n2(P.size() > 1 ? P[1].as : -1) + ")");
    shot("envelopes-two");
    std::vector<double> was;
    for (double b = 0.25; b < 32; b += 0.5) was.push_back(play(c1, b));
    for (double b = 0.25; b < 32; b += 0.5) was.push_back(play(c2, b));
    click(X(12), bar(), 1);
    pick("Merge into one envelope");
    P = pieces();
    check(P.size() == 1 && about(P[0].as, 4) && about(P[0].ae, 56), "Merge makes one envelope from the first to the last (" + std::to_string(P.size()) + ")");
    double worst = 0;
    size_t i = 0;
    for (double b = 0.25; b < 32; b += 0.5) worst = std::max(worst, std::fabs(was[i++] - play(c1, b)));
    for (double b = 0.25; b < 32; b += 0.5) worst = std::max(worst, std::fabs(was[i++] - play(c2, b)));
    check(worst < 0.01, "and the sound stays the same (off by " + n2(worst) + " at most)");
    shot("envelope-merged");
    A->undo();
    check(pieces().size() == 2, "one undo gives both back");
    // the menu of one envelope: away from its line
    auto menu = [&](const char* what) { click(X(14), E(0.98), 1); pick(what); };
    click(X(14), bar());
    double v0 = play(c1, 10);
    menu("Flip upside down");
    check(about(play(c1, 10), 1 - v0), "Flip turns it upside down (" + n2(v0) + " to " + n2(play(c1, 10)) + ")");
    A->undo();
    const double a1 = play(c1, 8), a2 = play(c1, 20);
    menu("Reverse");
    check(about(play(c1, 8), a2, 0.04) && about(play(c1, 20), a1, 0.04), "Reverse plays it backwards");
    A->undo();
    menu("Bypass");
    check(cl(c1).envOff.count("vol") == 1, "Bypass keeps it but turns it off");
    A->undo();
    menu("Reset to flat");
    check(about(play(c1, 10), 0.75), "Reset makes it flat");
    A->undo();
    // a box from outside every envelope takes whole envelopes
    click(X(80), bar());
    drag(X(66), E(0.5), X(10), E(0.4), 1);
    check(hand.envs().size() == 2, "a right-drag box from outside selects whole envelopes (" + std::to_string(hand.envs().size()) + ")");
    key1(Key::Delete);
    check(pieces().empty(), "Delete takes the selected envelopes away");
    A->undo();
    check(pieces().size() == 2, "undo brings them back");
    // saved and opened again
    std::string err;
    const std::string to = out + "/lanes.421";
    check(S->save(to, err), "the song saves " + err);
    song::Song back;
    check(back.open(to, err) && back.tracks[back.trackIndex(tid)].envP["vol"].size() == 2, "the envelopes are in the file with their windows");
    // to another track, whose lane opens with it
    int other = -1;
    for (size_t t = pad; t-- > 0;) if (!S->tracks[t].hidden && !S->tracks[t].group && !S->tracks[t].clips.empty()) { other = (int)t; break; }
    if (other >= 0) {
      const std::string oid = S->tracks[other].id;
      A->view().y0 = A->rowTop(other) - 40;
      A->viewChanged();
      frame();
      const float oy = tw.top() + A->rowTop(other) - A->view().y0 + 30;
      s0 = steps();
      const double at = S->tracks[other].clips[0].start;
      drag(X(8), bar(), X(std::min(at, 150.0) + 4), oy);
      const int oi = S->trackIndex(oid);
      bool open = false;
      for (const song::Lane& l : S->tracks[oi].lanes) open = open || l.key == "vol";
      check(!S->tracks[oi].envP["vol"].empty() && open && steps() == s0 + 1, "an envelope dropped on another track lands in its clip and opens the lane (one undo step)");
      shot("envelope-other-track");
      A->undo();
      check(S->tracks[S->trackIndex(oid)].envP["vol"].empty() && pieces().size() == 2, "one undo takes it back");
    }
  }
  // ================================================================ the Add automation list
  {
    A->view().y0 = A->rowTop(pad) - 60;
    A->viewChanged();
    settle(0.1);
    const SkRect hw = A->headers()->winRect(), pb = A->headers()->laneButton(pad, 0, -1);
    {  // a lane's name has its own line over the buttons
      const float ly = A->laneTop(pad, 0) - A->view().y0;
      const ui::ArrHeaders* hd = A->headers();
      check(pb.top() >= ly + 18 && pb.bottom() <= ly + A->view().laneH, "a lane's buttons sit under its name");
      SkRect area;
      check(hd->helpAt({hw.width() / 2, ly + 8}, &area).rfind(hd->laneName(pad, 0) + "|", 0) == 0, "the hint has the lane's whole name");
      const float was = A->view().laneH;
      std::string label = "Low-pass filter \xC2\xB7 Cutoff";
      std::swap(S->tracks[pad].lanes[0].label, label);
      for (float h : {40.f, 30.f, 20.f}) {
        A->view().laneH = h;
        A->edited(false);
        S->tracks[pad].lanes[0].label = "Low-pass filter \xC2\xB7 Cutoff";
        A->viewChanged();
        settle(0.05);
        const float y = A->laneTop(pad, 0) - A->view().y0;
        const SkRect b = hd->laneButton(pad, 0, 0);
        check(b.top() >= y && b.bottom() <= y + h, "the buttons stay inside a lane of " + n2(h));
        shot("lane-name-" + std::to_string((int)h));
      }
      A->view().laneH = was;
      std::swap(S->tracks[pad].lanes[0].label, label);
      A->edited(false);
      A->viewChanged();
      settle(0.1);
    }
    auto open = [&] { click(hw.left() + pb.centerX(), hw.top() + pb.centerY()); settle(0.05); return app.ui().topLayer(); };
    auto type = [&](const char* t) { app.text({t, false}); frame(); };
    A->noteKnob("t:" + tid + ":pan");
    ui::View* p = open();
    check(p && p->describe() == "Add automation", "the + on a track's first lane opens the list");
    shot("add-lane");
    const auto c = ui::laneChoices(A, pad);
    const auto r = ui::laneRows(c, "");
    std::string sug;
    for (size_t i = 1; i < r.size() && r[i].choice >= 0; ++i) sug += c[r[i].choice].name + ": " + r[i].sub + "; ";
    check(r[0].head == "Suggested" && sug.find("Pan: You moved it just now") != std::string::npos, "a knob that just moved is under Suggested (" + sug + ")");
    const size_t n0 = S->tracks[pad].lanes.size();
    auto listOpen = [&] { for (auto& l : app.ui().layers()) if (l->describe() == "Add automation") return true; return false; };
    type("pan");
    key1(Key::Enter);
    check(S->tracks[pad].lanes.size() == n0 + 1 && lane("p:t:" + tid + ":pan") >= 0 && !listOpen(), "typing and Enter adds that lane and closes the list");
    check(A->laneHistory.find("pan=1;") != std::string::npos, "the choice is remembered (" + A->laneHistory + ")");
    open();
    type("morph");
    key1(Key::Enter, kShift);
    key1(Key::Escape);
    type("bloom");
    key1(Key::Enter, kShift);
    key1(Key::Escape);
    check(S->tracks[pad].lanes.size() == n0 + 3 && listOpen(), "Shift adds more than one and the list stays (" + std::to_string(S->tracks[pad].lanes.size() - n0) + ")");
    type("zzz");
    shot("add-lane-none");
    key1(Key::Escape);
    check(listOpen(), "Escape clears the search first");
    type("pan");
    key1(Key::Enter);
    check(lane("p:t:" + tid + ":pan") < 0, "picking an open lane hides it");
    open();
    key1(Key::Escape);
    check(!listOpen(), "Escape closes the list");
  }
  // ================================================================ the automation buttons' menus, and the lines over the clips
  {
    app.ui().closeLayersAbove(nullptr);
    auto track = [&]() -> const song::Track& { return S->tracks[S->trackIndex(tid)]; };
    auto labels = [](const std::vector<ui::MenuItem>& v) { std::string o; for (auto& m : v) if (!m.chips) o += (m.head ? "#" : "") + m.label + "|"; return o; };
    auto menu = [&] { return A->lanesMenuItems(S->trackIndex(tid), {260, 200}); };
    auto pick = [&](const std::string& head, const std::string& name) {  // "" = the entry itself
      for (ui::MenuItem& m : menu()) {
        if (name.empty() && !m.chips && m.label.rfind(head, 0) == 0) { if (!m.disabled) m.run(); settle(0.05); return !m.disabled; }
        if (m.chips && m.label == head) for (ui::MenuItem& k : m.kids) if (k.label == name) { if (!k.disabled) k.run(); settle(0.05); return !k.disabled; }
      }
      return false;
    };
    const std::string want = "#Automation \xC2\xB7 " + track().name + "|Add automation lane\xE2\x80\xA6|#Show lanes|#This track|Turn all open lanes off|Automation editor\xE2\x80\xA6|-|#Record mode (all tracks)|#Glide back after Touch|Simplify recorded moves|-|Clear automation on this track\xE2\x80\xA6|";
    check(labels(menu()) == want, "the lanes button's menu has the old entries in the old order " + labels(menu()));
    const SkRect hw = A->headers()->winRect(), lb = A->headers()->buttonRect(pad, 6);
    click(hw.left() + lb.centerX(), hw.top() + lb.centerY(), 1);
    settle(0.2);
    check(app.ui().topLayer() && app.ui().layers().size() >= 1, "a right-click on the lanes button opens it");
    shot("lanes-menu");
    key1(Key::Escape);
    check(pick("Show lanes", "None") && track().lanes.empty(), "None hides the lanes");
    settle(0.2);
    shot("folded");
    A->timeline()->hand().foldTrack(S->trackIndex(tid));
    check(pick("Show lanes", "Last open") && !track().lanes.empty(), "Last open brings them back");
    check(pick("Show lanes", "No empty"), "No empty hides the lanes without points");
    const auto used = S->drawnLanes(S->trackIndex(tid));
    for (const song::Lane& l : track().lanes) check(std::find(used.begin(), used.end(), l.key) != used.end(), "  " + l.key + " has points");
    check(pick("Show lanes", "In use") && track().lanes.size() == used.size(), "In use shows every lane with points");
    const std::string on = S->autoListJson();
    check(on.find("\"pts\":[") != std::string::npos && pick("This track", "Read") && !track().read && S->autoListJson().size() < on.size(), "Read off: the engine gets no lanes of this track");
    check(pick("This track", "Read") && track().read && S->autoListJson() == on, "Read on: they are back");
    check(pick("Turn all open lanes off", "") && track().lanes[0].off && pick("Turn all open lanes on", "") && !track().lanes[0].off, "all open lanes go off and on");
    check(pick("This track", "Record") && track().autoArm && pick("This track", "Record") && !track().autoArm, "Record is the track's pencil");
    check(pick("Automation editor", "") && A->autoEd, "the Automation editor opens");
    key1(Key::Escape);
    check(!A->autoEd, "Escape closes it");
    app.ui().closeLayersAbove(nullptr);
    settle(0.1);
    // the record modes
    using R = ui::ArrangeScreen::AutoRec;
    auto lineAt = [&](double b) { return song::ptsAt(S->pauto[pid], b, -1); };
    auto take = [&] {  // the fader is dragged to 0.9 and then held still for a second, then let go
      set({{0, 0.2}, {200, 0.2}});
      A->locate(4);
      A->play(4);
      settle(0.2);
      A->touchKnob(pid, 0.8, 0);
      for (int i = 1; i <= 20; ++i) { A->touchKnob(pid, 0.8 + i * 0.005, 1); frame(); }
      const double moved = A->beatNow();
      settle(1);
      A->touchKnob(pid, 0.9, 2);
      const double let = A->beatNow();
      settle(1);
      A->stop();
      settle(0.2);
      return std::pair<double, double>(moved, let);
    };
    check(pick("Record mode (all tracks)", "Write") && A->autoMode == R::Write, "Write is a mode of its own");
    A->setAutoRec(A->autoMode);
    auto w = take();
    check(about(lineAt(w.first - 0.06), 0.9, 0.02) && about(lineAt(w.first + 0.3), 0.2, 0.02), "Write: the old line plays again when the knob rests " + say(S->pauto[pid]));
    check(pick("Record mode (all tracks)", "Touch") && A->autoRec == R::Touch && pick("Glide back after Touch", "1 s"), "Touch, 1 s");
    w = take();
    const double g = S->bpm / 60;
    check(about(lineAt(w.second - 0.05), 0.9, 0.02) && about(lineAt(w.second + g / 2), 0.55, 0.05) && about(lineAt(w.second + g + 0.1), 0.2, 0.02), "Touch: held, then back over 1 s " + say(S->pauto[pid]));
    check(pick("Glide back after Touch", "Off") && A->autoGlideMs == 0, "the glide can be off");
    w = take();
    check(about(lineAt(w.second + 0.1), 0.2, 0.02), "then it jumps back");
    check(pick("Record mode (all tracks)", "Latch"), "Latch");
    w = take();
    check(about(lineAt(w.second + g / 2), 0.9, 0.02), "Latch: writes on until Stop");
    A->setAutoRec(R::Off);
    const bool simp = A->autoSimplify;
    check(pick("Simplify recorded moves", "") && A->autoSimplify != simp && pick("Simplify recorded moves", "") && A->autoSimplify == simp, "Simplify turns off and on");
    // Clip write: a pan move goes into the clip's envelope, the knob has its own value back
    const double pan = track().pan;
    check(pick("This track", "Clip write") && track().clipWrite, "Clip write on");
    A->play(2);
    settle(0.1);
    A->touchParam(pad, "pan", 0.5, 0);
    for (int i = 1; i <= 30; ++i) { A->touchParam(pad, "pan", 0.5 + i * 0.01, 1); frame(); }
    const double end = A->beatNow();
    A->touchParam(pad, "pan", 0.8, 2);
    A->stop();
    settle(0.2);
    const auto pe = S->tracks[pad].clips[0].env.count("pan") ? S->tracks[pad].clips[0].env.at("pan") : std::vector<song::Pt>{};
    check(pe.size() > 1 && about(pe[0].v, 0.5, 0.03) && about(song::ptsAt(pe, end - S->tracks[pad].clips[0].start - 0.02, -1), 0.8, 0.03) && track().pan == pan, "a pan move is in the clip, the knob is back at its own value " + say(pe));
    check(lane("pan") >= 0, "and its lane is open");
    pick("This track", "Clip write");
    // Clear asks first
    check(pick("Clear automation on this track", "") && !S->drawnLanes(pad).empty() && app.ui().topLayer(), "Clear asks first");
    settle(0.1);
    shot("clear-ask");
    key1(Key::Enter);
    settle(0.1);
    check(S->drawnLanes(pad).empty(), "Remove all takes everything");
    A->undo();
    check(!S->drawnLanes(pad).empty(), "one undo brings it back");
    // the Record automation button
    const std::string top = labels(A->autoMenuItems());
    check(top == "#Automation record mode|Write|Touch|Latch|#Glide back after Touch|Off (jump back)|100 ms|250 ms|500 ms|1 second|", "the Record automation button's menu " + top);
  }
  std::printf("%s: %d failed\n", gFails ? "FAILED" : "ok", gFails);
  return gFails ? 1 : 0;
}
