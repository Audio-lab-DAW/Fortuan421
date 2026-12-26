// Fortuan Native: the Automation editor on its lane (arrange/auto_editor.h), driven with real pointer and key events, no sound.
//   fortuan_native_autoed_test --out DIR [--song FILE]   (exit code 0 = every check passed; PNGs in DIR)
// The zoom into the lane and back, the range by hand, the shapes with their own controls, the tiles, the Bend band, undo.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>

#include "arrange/auto_bend.h"
#include "arrange/auto_editor.h"
#include "arrange/auto_tile.h"
#include "arrange/lane_hand.h"
#include "arrange/shapes_window.h"
#include "core/app_core.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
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
  std::string out = "autoed-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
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
  int W = 1440, H = 900;
  AppCore app(host, 0, false);
  sk_sp<SkSurface> surf;
  auto size = [&](int w, int h) { W = w; H = h; surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB())); };
  size(1440, 900);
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
  const std::string pv = "t:" + S->tracks[pad].id + ":vol", key = "p:" + pv;
  A->snap = "1/4";
  S->showLane(pad, key, true);
  A->edited(false);
  settle(0.6);
  auto laneOf = [&](const std::string& k) { for (size_t i = 0; i < S->tracks[pad].lanes.size(); ++i) if (S->tracks[pad].lanes[i].key == k) return (int)i; return -1; };
  const int li = laneOf(key);
  check(li >= 0, "the Pad's volume has a lane");
  if (li < 0) return 1;
  using R = ui::AutoEditor::Range;
  auto pt = [](double b, double v, double c = 0) { Pt p; p.b = b; p.v = v; p.c = c; return p; };
  auto lane = [&](std::vector<Pt> p) { S->setPoints(pad, key, "", std::move(p), false, "test"); A->autoChanged(); frame(); };
  auto at = [&](double b) { return song::ptsAt(S->pauto.at(pv), b, 0); };
  auto close = [](double a, double b, double t = 0.015) { return std::fabs(a - b) < t; };
  auto num = [](double v) { char t[24]; std::snprintf(t, sizeof t, "%.3f", v); return std::string(t); };
  auto steps = [&] { return S->history().undoSteps().size() + (size_t)S->history().droppedSteps(); };  // the oldest go when there are many
  auto open = [&] { A->openAutoEditor(pad, laneOf(key), ""); settle(0.5); return A->autoEd; };
  auto shut = [&](bool keep) { if (A->autoEd) A->autoEd->finish(keep); settle(0.5); };
  auto down = [&](float x, float y, int button = 0, uint32_t mods = 0, int clicks = 1) { app.pointer({PointerEvent::Move, x, y, 0, 0, mods}); app.pointer({PointerEvent::Down, x, y, button, clicks, mods}); frame(); };
  auto move = [&](float x, float y, uint32_t mods = 0) { app.pointer({PointerEvent::Move, x, y, 0, 1, mods}); frame(); };
  auto up = [&](float x, float y, int button = 0, uint32_t mods = 0) { app.pointer({PointerEvent::Up, x, y, button, 1, mods}); frame(); };
  auto drag = [&](float x, float y, float x1, float y1, uint32_t mods = 0) { down(x, y, 0, mods); for (int i = 1; i <= 8; ++i) move(x + (x1 - x) * i / 8, y + (y1 - y) * i / 8, mods); up(x1, y1, 0, mods); };
  auto X = [&](double b) { return A->timeline()->winRect().left() + A->autoEd->laneX(b); };
  auto top = [&] { return A->autoEd->winRect().top(); };           // the strip's top
  auto stripY = [&] { return top() + ui::AutoEditor::kStrip / 2; };
  const std::vector<Pt> P0 = {pt(0, 0.4), pt(16, 0.7, 0.4), pt(24, 0.3), pt(32, 0.6), pt(64, 0.6)};
  A->select({}, false);
  lane(P0);
  A->locate(8);
  ui::AutoEditor* E = nullptr;

  {  // it zooms in on the lane like the note editor on a clip, and back out
    A->view().ppb = 9; A->view().x0 = 3; A->rowsChanged();
    settle(0.2);
    const ui::ArrView v0 = A->view();
    const float h0 = A->laneHeight(pad, li);
    shot("0-before");
    A->openAutoEditor(pad, li, "");
    settle(0.08);
    check(A->picMoving(), "it zooms in, it does not jump");
    shot("1-opening");
    settle(0.5);
    E = A->autoEd;
    check(E && E->range() == R::Lane && close(E->r0, 0) && close(E->r1, 64), "nothing selected: it starts with the whole lane");
    if (!E) return 1;
    shot("2-open");
    const double part = (X(E->r1) - X(E->r0)) / A->timelineWidth();
    check(close(part, 0.84, 0.01), "the range takes the width (" + num(part) + ")");
    check(A->laneHeight(pad, li) > h0 * 1.5 && E->box()->winRect().top() >= A->timeline()->winRect().top() + A->laneTop(pad, li) - A->view().y0 + A->laneHeight(pad, li) + ui::BendBand::kH && E->box()->winRect().height() > 100, "the lane has grown and the box with the controls stands under it");
    const SkRect t = A->timeline()->winRect(), e = E->winRect();
    check(e.top() >= t.top() - 1 && e.bottom() <= t.bottom() + 1 && close(e.width(), t.width(), 1.5), "all of it is in view");
    check(close(E->winRect().top() + ui::AutoEditor::kStrip, t.top() + A->laneTop(pad, li) - A->view().y0, 1.01), "the controls sit on the lane");
    A->scrollBy(0, 30);
    frame();
    check(close(E->winRect().top() + ui::AutoEditor::kStrip, t.top() + A->laneTop(pad, li) - A->view().y0, 1.01), "and move with it when the tracks are scrolled");
    app.key({true, false, Key::Escape, 0});
    settle(0.6);
    const ui::ArrView v1 = A->view();
    check(!A->autoEd && close(v0.ppb, v1.ppb, 1e-6) && close(v0.x0, v1.x0, 1e-6) && close(v0.y0, v1.y0, 0.6) && close(A->laneHeight(pad, li), h0, 0.01) && A->autoSlot().isEmpty(), "Escape: back out to the view from before");
    shot("3-closed");
  }

  {  // the range by hand
    const size_t s0 = steps();
    E = open();
    E->setRange(R::Bars);
    E->lookAt();
    settle(0.5);
    check(E->range() == R::Bars && close(E->r0, 8) && close(E->r1, 24), "From the playhead: four bars (" + num(E->r0) + " to " + num(E->r1) + ")");
    E->setBars(2);
    settle(0.4);
    check(close(E->r1, 16) && E->range() == R::Bars, "two bars");
    A->locate(12);
    check(close(E->r0, 12) && close(E->r1, 20), "it goes along when the playhead is placed");
    A->play(12);
    for (int i = 0; i < 20; ++i) frame();
    A->stop();
    frame();
    check(close(E->r0, 12) || close(E->r0, A->beatNow(), 0.02), "it does not run along while the song plays");
    A->locate(8);
    E->setRange(R::Lane);
    E->lookAt();
    settle(0.5);
    // a new one beside... inside: the ends first
    drag(X(64) - 3, stripY(), X(48), stripY());
    check(close(E->r1, 48) && close(E->r0, 0) && E->range() == R::Free, "its end is pulled (" + num(E->r1) + ")");
    drag(X(0) + 3, stripY(), X(32), stripY());
    check(close(E->r0, 32) && close(E->r1, 48), "its start is pulled (" + num(E->r0) + ")");
    drag(X(40), stripY(), X(20), stripY());
    check(close(E->r0, 12) && close(E->r1, 28), "it is dragged along, as long as it was (" + num(E->r0) + ", " + num(E->r1) + ")");
    drag(X(20), stripY(), X(16) + 4, stripY());
    check(close(E->r0, 8) && close(E->r1, 24) && E->range() == R::Bars && E->rangeName() == "From the playhead", "put on the playhead: From the playhead, by itself");
    A->locate(40);
    check(close(E->r0, 40) && close(E->r1, 56), "and from then on it stays with it");
    drag(X(4), stripY(), X(20), stripY());
    check(close(E->r0, 4) && close(E->r1, 20) && E->range() == R::Free, "a new one is drawn beside it");
    const float ly = top() + ui::AutoEditor::kStrip + A->laneHeight(pad, li) * 0.15f;
    drag(X(20), ly, X(24), ly);
    check(close(E->r1, 24) && S->pauto.at(pv).size() == P0.size(), "its edge is pulled on the lane too (" + num(E->r1) + ")");
    check(steps() == s0, "choosing a range writes nothing");
    E->offset = 0.3;
    E->apply();
    const size_t s1 = steps();
    drag(X(14), stripY(), X(46), stripY());
    check(close(E->r0, 36) && close(at(40), 0.9) && close(at(8), song::ptsAt(P0, 8, 0)) && steps() == s1 + 1, "with controls set the change moves along: one undo step (" + num(at(40)) + ", " + num(at(8)) + ")");
    check(A->undo() && close(E->r0, 4) && close(at(40), 0.6), "undo: the range is back where it was");
    shut(false);
    check(steps() == s0 && S->pauto.at(pv).size() == P0.size(), "left without keeping: no undo step");
  }

  {  // what changes the line
    lane({pt(0, 0.4), pt(16, 0.4), pt(32, 0.6), pt(64, 0.6)});
    S->setLoop(true, 16, 32);
    A->edited(false);
    A->locate(8);
    const size_t s0 = steps();
    E = open();
    E->setRange(R::Loop);
    E->offset = 0.3;
    E->apply();
    check(close(at(24), 0.8) && close(at(8), 0.4) && close(at(15.9), 0.4) && close(at(33), 0.6) && close(at(60), 0.6), "Level moves the loop only (" + num(at(24)) + ", " + num(at(15.9)) + ", " + num(at(33)) + ")");
    E->setRange(R::Lane);
    E->apply();
    check(close(at(8), 0.7) && close(at(48), 0.9), "the same controls on the whole lane");
    E->setRange(R::Loop);
    E->apply();
    check(close(at(8), 0.4) && close(at(24), 0.8) && close(at(48), 0.6), "back to the loop: outside it the lane is as it was");
    check(A->undo() && close(at(8), 0.7) && close(E->offset, 0.3) && E->range() == R::Lane, "undo steps back inside the editor, controls too");
    E->reset();
    frame();
    check(E->idle() && close(at(24), 0.5) && S->pauto.at(pv).size() == 4, "Reset: the lane as it was, controls at rest");
    E->setRange(R::Lane);
    E->ramp = 0.3;
    E->apply();
    check(close(at(0), 0.1) && close(at(64), 0.9), "Tilt (" + num(at(0)) + ", " + num(at(64)) + ")");
    E->reset();
    E->bends = {{ui::AutoBend::Hill, 0.5, 0.5, 0.35}};
    E->apply();
    check(close(at(32), 0.8, 0.02) && close(at(0), 0.4) && close(at(64), 0.6) && close(at(5), 0.4), "Bend: half way up in the middle, the ends stay (" + num(at(32)) + ")");
    E->bends[0].width = 0.1;
    E->apply();
    check(close(at(32), 0.8, 0.03) && close(at(24), 0.5) && close(at(40), 0.6), "narrower (" + num(at(32)) + ", " + num(at(24)) + ")");
    E->bends.push_back({ui::AutoBend::Hill, 0.1, 0.5, 0.1});
    E->apply();
    check(at(6.4) > 0.68 && close(at(32), 0.8, 0.03), "a second dot, the first one stays (" + num(at(6.4)) + ")");
    E->bends = {{ui::AutoBend::Start, 0.5, -1, 0.2}};
    E->apply();
    check(close(at(4), 0) && close(at(60), 0.6), "all before it down (" + num(at(4)) + ", " + num(at(60)) + ")");
    shut(false);
    check(S->pauto.at(pv).size() == 4 && close(at(6.4), 0.4) && steps() == s0, "left without keeping: no undo step");
  }
  {  // the edge of a range on a bent line: it keeps its course in a few dots, also after many rounds
    const size_t back = steps();
    song::Pt bent = pt(0, 0.2), down = pt(20, 0.8);
    bent.c = 0.45;
    down.c = -0.6;
    const std::vector<song::Pt> P = {bent, down, pt(40, 0.3)};
    lane(P);
    double off = 0;
    const double cut[3][2] = {{9, 27}, {5, 33}, {13, 22}};
    for (auto& c : cut) {
      E = open();
      E->setRange(R::Loop);
      E->r0 = c[0]; E->r1 = c[1];
      E->offset = 0.1;
      E->apply();
      for (double b = 0; b <= 40; b += 0.25) if (b < c[0] - 0.01 || b > c[1] + 0.01) off = std::max(off, std::fabs(at(b) - song::ptsAt(P, b, 0)));
      for (double b = c[0] + 0.25; b < c[1]; b += 0.25) off = std::max(off, std::fabs(at(b) - song::ptsAt(P, b, 0) - 0.1));
      E->finish(true);
      const size_t n = S->pauto.at(pv).size();
      check(n <= 13 && off < 0.005, "a range that cuts bent lines leaves no rows of dots: " + std::to_string(n) + " dots, off by " + num(off));
      lane(P);
    }
    for (auto& c : cut) { E = open(); E->setRange(R::Loop); E->r0 = c[0]; E->r1 = c[1]; E->offset = 0.05; E->apply(); E->finish(true); }
    check(S->pauto.at(pv).size() <= 30, "nor do three ranges one after another (" + std::to_string(S->pauto.at(pv).size()) + " dots)");
    // rows that an older version left: Simplify in the lane's menu
    std::vector<song::Pt> row;
    for (int k = 0; k < 16; ++k) { const double b = k * 20 / 16.0; row.push_back(pt(b, song::ptsAt(P, b, 0))); }
    row.push_back(down);
    row.push_back(pt(40, 0.3));
    lane(row);
    for (auto& m : A->laneMenuItems(pad, li)) if (m.label == "Simplify" && m.run) { m.run(); break; }
    frame();
    off = 0;
    for (double b = 0; b <= 40; b += 0.25) off = std::max(off, std::fabs(at(b) - song::ptsAt(P, b, 0)));
    check(S->pauto.at(pv).size() <= 5 && off < 0.02, "Simplify clears such a row: 18 to " + std::to_string(S->pauto.at(pv).size()) + " dots, off by " + num(off));
    while (steps() > back) A->undo();
  }
  {  // sliding and timing, on a triangle
    lane({pt(0, 0), pt(8, 1), pt(16, 0)});
    E = open();
    E->slide = 2;
    E->apply();
    check(close(at(10), 1) && close(at(2), 0) && close(at(0), 0.25), "Slide: two beats later, what leaves comes back in (" + num(at(10)) + ", " + num(at(0)) + ")");
    E->reset();
    E->shift = 0.4;
    E->apply();
    check(S->pauto.at(pv).size() == 3 && close(S->pauto.at(pv)[1].b, 16 * std::sqrt(0.5), 0.01) && close(S->pauto.at(pv)[0].b, 0) && close(S->pauto.at(pv)[2].b, 16), "Timing: later, the ends stay (" + num(S->pauto.at(pv)[1].b) + ")");
    E->shift = -0.4;
    E->apply();
    check(close(S->pauto.at(pv)[1].b, 4, 0.01), "and earlier (" + num(S->pauto.at(pv)[1].b) + ")");
    shut(true);
    check(close(S->pauto.at(pv)[1].b, 4, 0.01) && S->undoLabel() == "Automation editor", "Apply keeps it");
    A->undo();
    check(close(S->pauto.at(pv)[1].b, 8, 0.01), "all of it is one undo step");
  }
  {  // every shape stays in the range and between Low and High; Length, Cycles per bar and Hz, Speed ramp; saved shapes
    const std::vector<song::Pt> was = S->pauto.at(pv);
    E = open();
    E->r0 = 0; E->r1 = 16;
    for (const ui::AutoShape& sh : ui::autoShapes()) {
      bool ok = true;
      for (double n : {1.0, 2.5, 7.0}) for (double sp : {0.0, 0.8, -0.8}) for (double cv : {0.0, 0.9, -0.9}) {
        ui::AutoControls c;
        c.gen = sh.id; c.lo = 0.2; c.hi = 0.7; c.speed = sp; c.curve = cv;
        const std::vector<song::Pt> p = ui::autoGenerate(c, 4, 20, n);
        ok = ok && p.size() >= 2 && close(p.front().b, 4) && close(p.back().b, 20);
        for (size_t i = 0; i < p.size(); ++i) ok = ok && p[i].v > 0.199 && p[i].v < 0.701 && (!i || p[i].b >= p[i - 1].b - 1e-9);
        for (int i = 0; i <= 200; ++i) { const double v = song::ptsAt(p, 4 + 16 * i / 200.0, -1); ok = ok && v > 0.19 && v < 0.71; }
      }
      check(ok, std::string("shape ") + sh.name + ": in the range, between Low and High, in order");
    }
    E->cycles = 4;
    E->pickShape("pump");
    check(close(at(0), 0.05) && close(at(1.8), 0.95) && close(at(4.01), 0.05, 0.03), "Pump: down on each beat of the cycle, then up (" + num(at(0)) + ", " + num(at(1.8)) + ")");
    E->pickShape("square");
    E->setUnit(ui::AutoControls::PerBar);
    check(close(E->cycles, 1) && close(at(1), 1) && close(at(3), 0) && close(at(5), 1), "Per bar: the same shape, said another way (" + num(E->cycles) + ")");
    E->cycles = 2;
    E->apply();
    check(close(at(0.5), 1) && close(at(1.5), 0) && close(at(2.5), 1), "2 per bar");
    E->setUnit(ui::AutoControls::Hz);
    check(close(E->cycles, 8 / S->tempo.span(0, 16), 0.02), "Hz follows the tempo (" + num(E->cycles) + ")");
    E->setUnit(ui::AutoControls::InRange);
    check(close(E->cycles, 8), "and back to 8 in the range");
    E->speed = 0.8;
    E->pickShape("sine");
    {
      auto tops = [&](double a, double b) { int n = 0; for (const song::Pt& p : S->pauto.at(pv)) n += p.b >= a && p.b < b && p.v > 0.99; return n; };
      const int l = tops(0, 8), r = tops(8, 16);
      E->speed = -0.8;
      E->apply();
      check(l > r + 2 && tops(8, 16) > tops(0, 8) + 2, "Speed ramp: right = fast first, left = fast at the end (" + std::to_string(l) + ", " + std::to_string(r) + ")");
    }
    E->speed = 0;
    E->pickShape("random");
    const double r1 = at(0.1), r2 = at(2.1);
    ++E->seed;
    E->apply();
    check(!close(r1, at(0.1), 1e-6) || !close(r2, at(2.1), 1e-6), "New random: another pattern");
    // save the range, take it away, load it into another range
    std::string kept;
    const auto p0 = A->pref;
    const auto p1 = A->setPref;
    A->pref = [&](const std::string&) { return kept; };
    A->setPref = [&](const std::string&, const std::string& v) { kept = v; };
    E->pickShape("sawup");
    const double mid = at(1);
    E->openShapes();
    frame();
    auto* sw = static_cast<ui::ShapesWindow*>(E->shapesWindow());
    check(sw && sw->shown() == 1 + ui::autoShapes().size(), "the list: No shape and all of them");
    if (sw) { sw->field->setValue("My saw"); sw->save(); }
    const auto rd = ui::readShapes(kept);
    check(rd.size() == 1 && rd[0].name == "My saw" && ui::writeShapes(rd) == kept, "the shape is kept and reads back");
    E->openShapes();  // the button again
    frame();
    check(!E->shapesWindow(), "the button closes the list again");
    E->reset();
    E->r0 = 0; E->r1 = 32;
    E->openShapes();
    frame();
    sw = static_cast<ui::ShapesWindow*>(E->shapesWindow());
    check(sw && sw->shown() == 2 + ui::autoShapes().size(), "one's own stands in it too");
    shot("auto-editor-shapes");
    if (rd.size() == 1) E->pickShape("mine", rd[0].pts);
    check(close(at(2), mid) && close(at(1), mid / 2), "a saved shape fills the new range (" + num(at(2)) + " = " + num(mid) + ")");
    for (int i = 0; i < 13 && sw; ++i) sw->save();
    check(ui::readShapes(kept).size() == 12, "twelve are kept");
    if (sw) sw->remove(0);
    check(ui::readShapes(kept).size() == 11, "and one can be removed");
    A->pref = p0;
    A->setPref = p1;
    E->finish(false);
    frame();
    bool back = S->pauto.at(pv).size() == was.size();
    for (size_t i = 0; back && i < was.size(); ++i) back = close(S->pauto.at(pv)[i].v, was[i].v, 1e-9);
    check(back && !A->autoEd, "left without keeping it: the list goes too, the lane is as it was");
  }
  {  // the controls by hand
    lane({pt(0, 0.4), pt(16, 0.4), pt(32, 0.6), pt(64, 0.6)});
    E = open();
    auto names = [&] { std::string n; for (const char* k : {"Cycles", "Steps", "Points", "Peak", "Width", "Edges", "Curve", "Recover", "Bounces", "Speed", "New", "Height", "Between"}) if (E->tile(k)) n += std::string(n.empty() ? "" : " ") + k; return n; };
    check(names().empty(), "no shape: no controls of a shape");
    for (auto& [id, want] : std::vector<std::pair<std::string, std::string>>{{"sine", "Cycles Peak Speed Between"}, {"square", "Cycles Width Edges Speed Between"}, {"rampup", "Curve Between"}, {"flat", "Height"},
                                                                          {"random", "Steps Edges Speed New Between"}, {"smooth", "Points Speed New Between"}, {"bounce", "Cycles Bounces Speed Between"}}) {
      E->pickShape(id);
      frame();
      check(names() == want, id + " has its own controls: " + names());
      if (id == "square" || id == "random" || id == "flat") shot("shape-" + id);
      for (ui::View* v = E->tile("Between") ? E->tile("Between") : E->tile("Height"); v; v = nullptr) check(v->winRect().right() <= E->winRect().right(), id + ": they fit");
    }
    check(close(E->cycles, 1) && close(E->form, ui::autoShape("bounce")->param(ui::ShapeParam::Form)->rest), "a shape comes with its usual number");
    E->pickShape("");
    frame();
    check(names().empty() && close(at(8), 0.4) && close(at(60), 0.6), "No shape: the line from before is back");
    // Ilja's pick of 26 Dec 2026: Slide is a track with a handle, the two-way controls are dials, Simplify is a bar that fills,
    // Flip and Reverse are buttons in the first row
    {
      ui::AutoTile *sl = E->tile("Slide"), *ti = E->tile("Tilt"), *lv = E->tile("Level"), *sm = E->tile("Simplify");
      check(sl && ti && lv && sm && sl->shown() == ui::AutoTile::Handle && ti->shown() == ui::AutoTile::Turn && lv->shown() == ui::AutoTile::Turn && sm->shown() == ui::AutoTile::Bar && !E->tile("Flip") && !E->tile("Reverse"),
            "a handle, dials and a bar; Flip and Reverse are no tiles");
      if (ti && lv) {
        for (ui::AutoTile* t : {ti, lv}) {
          const SkRect w = t->winRect();
          down(w.left() + 12, w.top() + 65);
          for (int i = 1; i <= 40; ++i) move(w.left() + 12 + i, w.top() + 65);
          up(w.left() + 52, w.top() + 65);
        }
        check(E->ramp < -0.02 && E->offset > 0.02, "Tilt's dial is the other way round: to the right it goes down at the end (" + num(E->ramp) + "), Level goes up (" + num(E->offset) + ")");
        shot("tile-looks");
        const double r0 = E->ramp, o0 = E->offset;
        for (ui::AutoTile* t : {ti, lv}) {
          const SkRect w = t->winRect();
          down(w.left() + 12, w.top() + 65);
          for (int i = 1; i <= 30; ++i) move(w.left() + 12, w.top() + 65 + i);
          up(w.left() + 12, w.top() + 95);
        }
        check(E->ramp > r0 + 0.02 && E->offset < o0 - 0.02, "a dial is turned by going up or down as well: " + num(E->ramp) + ", " + num(E->offset));
        for (ui::AutoTile* t : {ti, lv}) {
          const SkRect w = t->winRect();
          down(w.centerX(), w.top() + 20, 0, 0, 1);
          up(w.centerX(), w.top() + 20);
          down(w.centerX(), w.top() + 20, 0, 0, 2);
          up(w.centerX(), w.top() + 20);
        }
        check(ti->off() && lv->off(), "a double-click puts each back");
      }
      if (ui::Button* fb = E->flipButton()) {
        const SkRect b = fb->winRect();
        down(b.centerX(), b.centerY());
        up(b.centerX(), b.centerY());
        frame();
        const bool lit = E->flip && fb->on();
        shot("flip-on");
        down(b.centerX(), b.centerY());
        up(b.centerX(), b.centerY());
        frame();
        check(lit && !E->flip && !fb->on(), "Flip is a button that stays lit while it is on");
      }
    }
    // a tile is dragged from where it is, holds at round values and goes back with a double-click
    ui::AutoTile* size = E->tile("Size");
    check(size && size->off(), "at rest a control is off");
    if (size) {
      const size_t s1 = steps();
      const SkRect w = size->winRect();
      down(w.left() + 5, w.top() + 20);
      check(E->scale == 0, "a press alone changes nothing");
      for (int i = 1; i <= 30; ++i) move(w.left() + 5 + i, w.top() + 20);
      const double v30 = E->scale;
      for (int i = 31; i <= 60; ++i) move(w.left() + 5 + i, w.top() + 20);
      const double v60 = E->scale;
      up(w.left() + 65, w.top() + 20);
      check(v30 > 0.02 && v60 - v30 > v30 && !size->off() && steps() == s1 + 1, "finer near its rest, faster further out: " + num(v30) + ", then " + num(v60) + "; one undo step");
      shot("tile-size");
      down(w.centerX(), w.top() + 20, 0, 0, 1);
      up(w.centerX(), w.top() + 20);
      down(w.centerX(), w.top() + 20, 0, 0, 2);
      up(w.centerX(), w.top() + 20);
      check(size->off() && E->scale == 0, "a double-click turns it off");
      app.key({true, false, Key::Z, kPrimary});
      frame();
      check(A->autoEd == E && E->scale > 0.02, "Cmd+Z works while it is open");
      auto typed = [&](const std::string& t) {
        down(w.right() - 8, w.bottom() - 10);
        up(w.right() - 8, w.bottom() - 10);
        TextEvent q;
        q.utf8 = t;
        app.text(q);
        app.key({true, false, Key::Enter, 0});
        frame();
      };
      const std::string full = size->say(0.5);
      typed(full);
      check(size->say(size->value()) == full, "a click on its value: " + full + " typed (" + size->say(size->value()) + ")");
      E->reset();
      frame();
    }
    // the Bend band, like an equalizer
    ui::BendBand* B = E->band();
    const SkRect b = B->winRect();
    const size_t s2 = steps();
    drag(X(16), b.centerY(), X(16), b.top() + 8);
    check(E->bends.size() == 1 && close(E->bends[0].at, 0.25, 0.02) && E->bends[0].amt > 0.4 && at(16) > 0.6 && steps() == s2 + 1, "pressed and pulled up: a dot, one undo step (" + std::to_string(steps() - s2) + ", " + num(E->bends.empty() ? 0 : E->bends[0].amt) + ", the line " + num(at(16)) + ")");
    drag(X(48), b.centerY(), X(48), b.bottom() - 10);
    check(E->bends.size() == 2 && E->bends[1].amt < -0.3 && at(48) < 0.45 && at(16) > 0.6, "a second one, pulled down (" + num(at(48)) + ")");
    const double w0 = E->bends[1].width;
    const float dy = B->spot(1).y() + b.top();
    app.pointer({PointerEvent::Move, X(48), dy});
    for (int i = 0; i < 4; ++i) { app.scroll({X(48), dy, 0, 30}); frame(); }
    settle(0.6);
    check(E->bends.size() == 2 && !close(E->bends[1].width, w0, 0.01), "the wheel makes it wider or narrower (" + num(w0) + " to " + num(E->bends[1].width) + ")");
    shot("bend-two");
    drag(X(48), B->spot(1).y() + b.top(), X(40), B->spot(1).y() + b.top());
    check(close(E->bends[1].at, 40 / 64.0, 0.02), "it is dragged along (" + num(E->bends[1].at) + ")");
    down(X(40), B->spot(1).y() + b.top(), 1);
    up(X(40), B->spot(1).y() + b.top(), 1);
    settle(0.3);
    check(!app.ui().layers().empty(), "a right-click offers its other kinds");
    shot("bend-menu");
    app.key({true, false, Key::Escape, 0});
    settle(0.2);
    check(A->autoEd == E, "Escape closes the menu, not the editor");
    const float by = B->spot(1).y() + b.top();
    down(X(40), by); up(X(40), by);
    down(X(40), by, 0, 0, 2); up(X(40), by);
    check(E->bends.size() == 1, "a double-click takes it away");
    // the line is worked on by hand while it is open: that is the new start, Reset still goes to the old one
    E->reset();
    frame();
    const float ly = top() + ui::AutoEditor::kStrip, lh = A->laneHeight(pad, li);
    const float y0 = ui::LaneHand::yOf(0.4, ly, lh, true);
    drag(X(16), y0, X(16), y0 - lh * 0.3f, kAlt);
    settle(0.2);
    check(A->autoEd == E && at(16) > 0.6, "a dot on the lane is moved by hand (" + num(at(16)) + ")");
    const double hand = at(16);
    E->offset = -0.1;
    E->apply();
    check(close(at(16), hand - 0.1), "the controls go on from there (" + num(at(16)) + ")");
    E->reset();
    check(close(at(16), 0.4), "Reset: as it was when the editor opened (" + num(at(16)) + ")");
    // the lane's height is dragged at its header
    const SkRect hw = A->headers()->winRect();
    drag(hw.left() + 60, ly + lh - 2, hw.left() + 60, ly + lh + 20);
    check(A->laneHeight(pad, li) > lh + 15 && close(E->winRect().top() + ui::AutoEditor::kStrip, A->timeline()->winRect().top() + A->laneTop(pad, li) - A->view().y0, 1.01), "the lane is made higher at its header, the controls go along (" + num(lh) + " to " + num(A->laneHeight(pad, li)) + ")");
    shut(true);
  }
  {  // a clip's envelope
    const std::vector<Pt> before = S->pauto.at(pv);
  // clip envelopes: the editor follows the clip that is clicked, and can go back
  std::vector<std::string> ids;
  for (const song::Clip& c : S->tracks[pad].clips) if (c.link.empty() && c.chain < 0) ids.push_back(c.id);
  S->showLane(pad, "vol", true);
  A->edited(false);
  frame();
  int vl = -1;
  for (size_t i = 0; i < S->tracks[pad].lanes.size(); ++i) if (S->tracks[pad].lanes[i].key == "vol") vl = (int)i;
  check(ids.size() >= 2 && vl >= 0, "the Pad has two clips of their own (" + std::to_string(ids.size()) + ")");
  if (ids.size() >= 2 && vl >= 0) {
    for (int i : {0, 1}) S->setPoints(pad, "vol", ids[(size_t)i], {pt(0, 0.5), pt(4, 0.5)}, false, "test");
    A->envelopesChanged();
    auto ev = [&](int i, double b) { const auto* p = S->lanePoints(pad, "vol", ids[(size_t)i]); return p ? song::ptsAt(*p, b, -1) : -1; };
    auto clip = [&](int i) { int t, c; S->findClip(ids[(size_t)i], t, c); return S->tracks[t].clips[c]; };
    const size_t s2 = steps();
    A->select({ids[0]}, false);
    A->openAutoEditor(pad, vl, ids[0]);
    frame();
    E = A->autoEd;
    check(E && E->range() == R::Clip && close(E->r0, clip(0).start) && close(E->r1, clip(0).start + clip(0).len), "a clip's envelope: the range is the clip");
    E->offset = 0.2;
    E->apply();
    check(close(ev(0, 2), 0.7) && close(ev(1, 2), 0.5), "it changes this clip only");
    A->select({ids[1]}, false);
    frame();
    check(A->autoEd == E && E->clipId() == ids[1] && close(E->r0, clip(1).start) && E->idle() && close(ev(0, 2), 0.5), "another clip is clicked: the editor follows, the first one is as it was");
    check(E->canGoBack(), "its changes are kept aside");
    shot("auto-editor-follow");
    E->goBack();
    frame();
    check(E->clipId() == ids[0] && close(E->offset, 0.2) && close(ev(0, 2), 0.7), "Back to the clip brings them back");
    check(E->setRange(R::Lane), "Whole lane");
    E->apply();
    frame();
    check(close(ev(0, 2), 0.7) && close(ev(1, 2), 0.7), "Whole lane: every clip (" + num(ev(1, 2)) + ")");
    E->setRange(R::Clip);
    E->apply();
    check(close(ev(0, 2), 0.7) && close(ev(1, 2), 0.5), "back to the clip: the other one is as it was");
    E->finish(true);
    frame();
    check(steps() == s2 + 1, "one undo step (" + std::to_string(steps() - s2) + ")");
    A->undo();
    check(close(ev(0, 2), 0.5), "and it goes back");
    // the song changes under the open window
    A->openAutoEditor(pad, vl, ids[0]);
    frame();
    S->deleteClips({ids[0]});
    A->edited(true);
    frame();
    check(A->autoEd == nullptr, "the clip is deleted: the editor closes");
    A->undo();
  }
  }
  {  // other windows: wide enough for one row, and a small one
    E = open();
    E->pickShape("sine");
    E->setBars(4);
    for (auto [w, h] : {std::pair{1920, 1200}, std::pair{1100, 720}}) {
      size(w, h);
      app.draw(surf->getCanvas(), W, H, 1, now, true);
      settle(0.6);
      const SkRect t = A->timeline()->winRect(), e = E->winRect();
      const SkRect b = E->box()->winRect(), rs = E->resetButton()->winRect(), ap = E->applyButton()->winRect();
      const bool one = close(E->tile("Size")->winRect().top(), E->tile("Cycles")->winRect().top(), 0.6);
      bool in = true;
      for (const char* k : {"Slide", "Timing", "Size", "Level", "Tilt", "Simplify", "Cycles", "Peak", "Speed", "Between"}) in = in && b.contains(E->tile(k)->winRect());
      check(!one && in && b.contains(E->reverseButton()->winRect()) && b.contains(rs) && b.contains(ap) && close(b.right() - ap.right(), 12, 1) && b.bottom() - ap.bottom() < 16 && (ap.top() > rs.bottom() || ap.left() > rs.right()) && !SkRect::Intersects(rs, E->tile("Between")->winRect()) && !SkRect::Intersects(rs, E->tile("Simplify")->winRect()) && b.width() < 780 && b.bottom() <= t.bottom() + 1,
            std::to_string(w) + " wide: " + (one ? "one row" : "two rows") + "  (" + num(e.top()) + " to " + num(e.bottom()) + " of " + num(t.top()) + " to " + num(t.bottom()) + ")");
      shot("size-" + std::to_string(w));
    }
    shut(false);
  }
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
