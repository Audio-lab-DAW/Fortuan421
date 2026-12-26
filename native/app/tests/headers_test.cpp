// Fortuan Native (task RST-A): the Track controls window and the grid layout of the track headers, pressed like a person would:
// drags, corners, the tray, ready-made layouts, Compact, Per track, and that all of it is kept.
//   fortuan_native_headers_test --out DIR [--song FILE]      (exit 0 = every check passed)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>

#include "core/ui/win_tab.h"
#include "arrange/track_look.h"
#include "arrange/arrange.h"
#include "arrange/hdr_window.h"
#include "core/app_core.h"
#include "core/ui/anim.h"
#include "core/ui/materials.h"
#include "core/ui/theme.h"
#include "files/audio.h"
#include "frame/frame.h"
#include "frame/settings.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::ui;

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
  void saveFileDialog(const std::string&, std::function<void(std::string)> done) override { done(""); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
bool overlaps(const HdrLayout& L) {  // two parts on one square, or one outside the grid
  int u[HdrLayout::kRows][HdrLayout::kCols] = {};
  for (int k = 1; k < HpCount; ++k)
    if (L.on[k])
      for (int j = 0; j < L.h(k); ++j) for (int i = 0; i < L.w(k); ++i) {
        const int x = L.pos[k].x + i, y = L.pos[k].y + j;
        if (x < 0 || y < 0 || x >= HdrLayout::kCols || y >= HdrLayout::kRows || u[y][x]++) return true;
      }
  return false;
}
SkPoint mid(SkRect r) { return {r.centerX(), r.centerY()}; }
}  // namespace

int main(int argc, char** argv) {
  std::string out = "headers-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--out" && i + 1 < argc) out = argv[++i];
    else if (a == "--song" && i + 1 < argc) songPath = argv[++i];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();

  // ---- the layout alone
  for (const char* n : {"min", "std", "mix", "all"}) {
    const HdrLayout L = HdrLayout::preset(n);
    check(!overlaps(L) && HdrLayout::from(L.json()).same(L), std::string("layout ") + n + ": no two parts on one square, the same after saving");
  }
  {
    HdrLayout S = HdrLayout::preset("std");
    check(S.classic() && !HdrLayout::preset("min").classic(), "only the starting layout is drawn by the headers' own code");
    HdrLayout L = S;
    check(L.place(HpMute, {0, 2}) && L.pos[HpMute] == HdrLayout::Cell{0, 2} && L.pos[HpEdit] == HdrLayout::Cell{6, 0} && !overlaps(L), "a part dropped on another one: they change places");
    check(L.with(S.diff(L)).same(S) && S.with(L.diff(S)).same(L) && L.diff(L).isNull(), "a track's own moves: only the difference, and back");
    unsigned r = 7;
    auto rnd = [&](int n) { r = r * 1103515245u + 12345u; return int((r >> 16) % n); };
    bool ok = true;
    HdrLayout R = HdrLayout::preset("all");
    for (int i = 0; i < 20000 && ok; ++i) {
      const int k = rnd(HpCount);
      switch (rnd(5)) {
        case 0: R.show(k, rnd(2)); break;
        case 1: R.resize(k, rnd(9), rnd(6)); break;
        case 2: R.setPan(rnd(3)); break;
        default: R.place(k, {rnd(12) - 1, rnd(7) - 1}); break;
      }
      ok = !overlaps(R) && HdrLayout::from(R.json()).same(R) && S.with(R.diff(S)).same(R);
    }
    check(ok, "20000 random moves: never two parts on one square, always the same after saving");
  }

  TestHost host;
  host.dir = out + "/state";
  const int W = 1440, H = 900;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 2, H * 2, SkColorSpace::MakeSRGB()));
  std::unique_ptr<AppCore> app;
  double now = 0;
  auto settle = [&](double s = 0.1) {
    for (double t = 0; t < s; t += 1 / 60.0) {
      now += 1 / 60.0;
      if (!app->needsFrame(now)) continue;
      app->draw(surf->getCanvas(), W * 2, H * 2, 2, now);
      app->frameDone({2.0, -1, 1000 / 60.0});
    }
  };
  auto shot = [&](const std::string& name, SkRect r = SkRect::MakeWH(760, 640)) {
    settle();
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    auto img = surf->makeImageSnapshot(SkIRect::MakeLTRB(int(r.left() * 2), int(r.top() * 2), int(r.right() * 2), int(r.bottom() * 2)));
    SkPixmap pm;
    if (img && img->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  };
  auto start = [&] { app = std::make_unique<AppCore>(host, 0, false); settle(0.2); return app->openSong(songPath); };
  check(start(), "the song opens");
  ArrangeScreen* A = app->arrangement();
  song::Song* S = A->song();
  if (!S) return 1;
  auto ev = [&](PointerEvent::Kind k, SkPoint p, int button = 0) { PointerEvent e; e.kind = k; e.x = p.x(); e.y = p.y(); e.button = button; app->pointer(e); };
  auto click = [&](SkPoint p, int button = 0) { ev(PointerEvent::Move, p); ev(PointerEvent::Down, p, button); ev(PointerEvent::Up, p, button); settle(); };
  auto drag = [&](SkPoint a, SkPoint b, bool drop = true) {
    ev(PointerEvent::Move, a); ev(PointerEvent::Down, a);
    for (int i = 1; i <= 6; ++i) ev(PointerEvent::Move, {a.x() + (b.x() - a.x()) * i / 6, a.y() + (b.y() - a.y()) * i / 6});
    if (drop) ev(PointerEvent::Up, b);
    settle();
  };
  auto in = [](View* v, SkPoint p) { const SkRect w = v->winRect(); return SkPoint{w.left() + p.x(), w.top() + p.y()}; };
  auto key = [&](Key k) { KeyEvent e; e.key = k; app->key(e); settle(); };
  int ti = -1;
  for (size_t i = 0; i < S->tracks.size() && ti < 0; ++i) if (!S->tracks[i].bus && !S->tracks[i].group && !S->tracks[i].hidden) ti = (int)i;
  const int other = ti + 1;
  A->selectTrack(ti);
  settle();

  // ---- the starting look
  ArrHeaders* hd = A->headers();
  const SkRect m0 = hd->buttonRect(ti, 0), v0 = hd->volRect(ti);
  check(!A->hdrGrid(ti), "nothing moved: the headers look as before");

  // ---- open
  {
    ArrCorner* corner = A->corner();
    check(corner->button(0).left() == 0 && A->archiveButton()->winRect().left() - corner->winRect().left() < 100, "no Controls button over the tracks: the small buttons start at the left");
    const ArrangeScreen::TrackMenu m = A->trackMenuFill(ti, 0, false, {300, 300});
    const std::string l = "Customise track controls…";
    check(m.end.size() > 2 && m.end[0].label == l && m.end[1].label == "-" && std::none_of(m.top.begin(), m.top.end(), [&](const auto& i) { return i.label == l; }), "the track menu has " + l + " low down, over Archive and Delete");
    if (!m.end.empty() && m.end[0].run) { auto f = m.end[0].run; f(); }
    settle();
  }
  auto* w = static_cast<HdrWindow*>(A->hdrWindow());
  check(w != nullptr, "Customise track controls… in the track menu opens the window");
  if (!w) return 1;
  check(hd->buttonRect(ti, 0) == m0 && !A->hdrGrid(ti), "opening it moves nothing");
  shot("1-standard");
  auto press = [&](HdrWindow::Act a) { click(in(w, mid(w->button(a)))); };
  auto at = [&](int part) { return in(w, mid(w->partRect(part))); };
  auto sq = [&](int x, int y) { return in(w, mid(w->square(x, y))); };

  // ---- drag Mute to the first button of the third row
  drag(at(HpMute), sq(0, 2), false);
  shot("2-dragging");
  ev(PointerEvent::Up, sq(0, 2));
  settle();
  check(A->hdr.norm.pos[HpMute] == HdrLayout::Cell{0, 2} && A->hdr.norm.pos[HpEdit] == HdrLayout::Cell{6, 0}, "Mute dragged onto e: they change places");
  const SkRect m1 = hd->buttonRect(ti, 0);
  check(m1.top() > m0.top() + 30 && m1.left() < 60 && hd->buttonRect(other, 0).left() == m1.left(), "... on every track");
  const bool was = S->tracks[ti].mute;
  click(in(hd, mid(m1)));
  check(S->tracks[ti].mute != was, "Mute works at its new place");
  click(in(hd, mid(hd->buttonRect(ti, 0))));
  {
    const double vol = S->tracks[ti].vol;
    const SkRect v = hd->volRect(ti);
    drag(in(hd, mid(v)), in(hd, {v.centerX() - 20, v.centerY()}));
    check(S->tracks[ti].vol < vol - 0.05 && !(v == v0), "the volume slider still drags");
    const double pan = S->tracks[ti].pan;
    const SkRect q = hd->panRect(ti);
    drag(in(hd, mid(q)), in(hd, {q.centerX() + 30, q.centerY()}));
    check(S->tracks[ti].pan > pan + 0.1, "the pan still drags");
  }
  A->selectTrack(ti);

  // ---- out of the track and back in
  drag(at(HpRead), in(w, mid(w->trayRect())));
  check(!A->hdr.norm.on[HpRead] && hd->buttonRect(ti, 4).right() < 0 && w->trayRect().contains(w->partRect(HpRead)), "R dragged out of the track: in the tray, gone from the tracks");
  ev(PointerEvent::Move, at(HpSolo));
  settle();
  click(in(w, mid(w->removeRect(HpSolo))));
  check(!A->hdr.norm.on[HpSolo], "the red x takes Solo off");
  click(at(HpSolo));
  check(A->hdr.norm.on[HpSolo] && A->hdr.norm.pos[HpSolo] == HdrLayout::Cell{7, 0}, "a click in the tray puts it back on its old square");
  drag(at(HpFreeze), sq(8, 3));
  check(A->hdr.norm.on[HpFreeze] && A->hdr.norm.pos[HpFreeze] == HdrLayout::Cell{8, 3}, "Freeze dragged in from the tray stays on its square");

  // ---- corner, keys, strip, pan style
  {
    const SkRect c = w->cornerRect(HpVol);
    drag(in(w, mid(c)), in(w, {w->square(4, 1).centerX() + 6, c.centerY()}));
    check(A->hdr.norm.w(HpVol) < 4 && A->hdr.norm.w(HpVol) >= 2, "the corner makes the volume slider shorter");
    click(at(HpFreeze));
    key(Key::Up);
    check(A->hdr.norm.pos[HpFreeze] == HdrLayout::Cell{8, 2}, "the arrow keys move a part one square");
    key(Key::Delete);
    check(!A->hdr.norm.on[HpFreeze], "Delete takes it off");
    drag(at(HpStrip), sq(9, 3));
    check(A->hdr.norm.side == 'R' && hd->gridRect(ti, HpStrip).left() > 100, "the colour strip snaps to the right side");
    press(HdrWindow::PanStyle);
    key(Key::Escape);
    HdrLayout L = A->hdr.norm;
    L.setPan(1);
    A->hdrChange(L, false);
    shot("3-custom");
  }
  {  // by its name
    const SkRect t = ui::winTabOf(w)->lead->winRect();
    const SkPoint g{t.left() + 12, t.centerY()};
    drag(g, {g.x() + 40, g.y() + 24});
  }
  check(w->winRect().left() > hd->winRect().right() + 30, "its name moves the window");

  // ---- ready-made layouts, and the own one comes back
  const HdrLayout mine = A->hdr.norm;
  press(HdrWindow::Minimal);
  check(A->hdr.norm.same(HdrLayout::preset("min")) && !A->hdrShow[ArrangeScreen::HdrPicture], "Minimal: name, M, S, volume");
  shot("4-minimal");
  press(HdrWindow::Mixing);
  shot("5-mixing");
  press(HdrWindow::Everything);
  shot("6-everything");
  check(A->hdr.norm.on[HpMono] && !hd->gridRect(ti, HpByp).isEmpty(), "Everything: every control");
  {  // the buttons only this layout has
    auto part = [&](int k) { click(in(hd, mid(hd->gridRect(ti, k)))); };
    auto raw = [&](const char* k) { return S->value().get("tracks").at(ti).get(k); };
    part(HpByp);
    check(raw("fxByp").isBool() && raw("fxByp").boolean() && A->hdrState(ti, HpByp).on, "FX: the track's effects are off");
    part(HpByp);
    part(HpOut);
    check(app->ui().topLayer() != A->hdrWindow(), "Output opens its menu");
    key(Key::Escape);
    part(HpSends);
    check(app->ui().topLayer() != A->hdrWindow(), "Sends opens its menu");
    key(Key::Escape);
    const float rows = A->view().scale;
    A->view().scale = 1.4f;
    A->edited(false);
    settle();
    part(HpPhase);
    part(HpMono);
    check(raw("phase").boolean() && raw("width").num() == 0, "taller tracks show the last row: phase and mono work");
    shot("7-everything-tall");
    part(HpPhase);
    part(HpMono);
    check(raw("width").num() == 100, "... and back");
    A->view().scale = rows;
    A->edited(false);
  }
  press(HdrWindow::Custom);
  check(A->hdr.norm.same(mine), "Custom: the own layout as it was left");

  // ---- Compact: small tracks only
  press(HdrWindow::Compact);
  check(w->compact() && !A->hdr.hasCompact, "looking at Compact changes nothing");
  drag(at(HpSolo), in(w, mid(w->trayRect())));
  check(A->hdr.hasCompact && !A->hdr.compact.on[HpSolo] && A->hdr.norm.on[HpSolo], "a change in Compact stays in Compact");
  A->setCollapsed(true);
  settle();
  check(hd->buttonRect(ti, 1).right() < 0, "small tracks use it");
  shot("8-compact-collapsed");
  A->setCollapsed(false);
  A->view().scale = 0.75f;
  A->edited(false);
  shot("9-compact-low");
  A->view().scale = 1;
  A->edited(false);
  settle();
  check(hd->buttonRect(ti, 1).left() > 0, "normal tracks keep theirs");
  press(HdrWindow::Normal);

  // ---- Per track
  press(HdrWindow::Standard);
  press(HdrWindow::Per);
  const size_t steps = S->history().undoSteps().size();
  drag(at(HpMute), sq(6, 3));
  check(S->tracks[ti].hczd.isObj() && A->hdr.norm.classic() && !A->hdrGrid(other) && A->hdrGrid(ti), "Per track: only the selected track changes");
  check(S->history().undoSteps().size() == steps + 1, "... as one undo step");
  shot("10-per-track");
  A->selectTrack(other);
  settle();
  check(A->hdrEdited(false).classic(), "the window follows the selected track");
  A->selectTrack(ti);
  settle();
  const std::string saved = out + "/own.421";
  std::string err;
  check(S->save(saved, err), "the song saves");
  press(HdrWindow::SameAsAll);
  check(!S->tracks[ti].hczd.isObj() && !A->hdrGrid(ti), "Same as all tracks");
  press(HdrWindow::Per);
  press(HdrWindow::Custom);
  key(Key::Escape);
  check(!A->hdrWindow(), "Escape closes the window");

  // ---- the old switches
  app->frame().cmds.run("hdr.volume");
  settle();
  check(!A->hdr.norm.on[HpVol] && hd->volRect(ti).right() < 0, "Show header volume: off in the layout too");
  app->frame().cmds.run("hdr.volume");
  settle();
  check(A->hdr.norm.on[HpVol], "... and on");
  const HdrLayout last = A->hdr.norm, lastC = A->hdr.compact;

  // ---- kept: the setting and the song
  app->frame().prefs.save();
  app.reset();
  songPath = saved;
  check(start(), "started again with the saved song");
  A = app->arrangement();
  S = A->song();
  if (!S) return 1;
  check(A->hdr.norm.same(last) && A->hdr.hasCompact && A->hdr.compact.same(lastC), "both layouts are kept");
  check(S->tracks[ti].hczd.isObj() && A->hdrGrid(ti) && A->hdrGrid(ti)->pos[HpMute] == HdrLayout::Cell{6, 3}, "a track's own moves are in the song");
  app->frame().cmds.run("hdr.window");
  settle();
  if ((w = static_cast<HdrWindow*>(A->hdrWindow()))) press(HdrWindow::Reset);
  check(w && A->hdr.norm.classic(), "Reset to default");
  if (A->hdrWindow()) key(Key::Escape);

  // ---- the rows in Settings, Layout
  {
    std::function<View*(View*, const std::string&)> labelled = [&](View* v, const std::string& t) -> View* {
      if (!v || v->hidden()) return nullptr;
      if (v->canFocus() && v->describe() == t) return v;
      for (auto& k : v->children()) if (View* f = labelled(k.get(), t)) return f;
      return nullptr;
    };
    // the row by its name first: the Layout page has the top bar's Customise… and Reset too (since 24 Dec 2026)
    std::function<View*(View*, const std::string&)> rowOf = [&](View* v, const std::string& t) -> View* {
      if (!v || v->hidden()) return nullptr;
      if (!v->children().empty() && v->describe() == t) return v;
      for (auto& k : v->children()) if (View* f = rowOf(k.get(), t)) return f;
      return nullptr;
    };
    auto settings = [&](const char* row, const char* button) {
      View* set = frame::openSettings(app->ui(), app->frame().prefs, [&](const std::string& id) { app->frame().cmds.run(id); }, "layout");
      settle();
      View* b = labelled(rowOf(set, row), button);
      check(b != nullptr, std::string("Settings, Layout has ") + row + ": " + button);
      if (b) { ScrollEvent e; e.x = 720; e.y = 450; e.dy = -2000; app->scroll(e); settle(0.6); }  // down to the end of the page
      return std::pair{set, b};
    };
    auto s1 = settings("Track controls", "Customise…");
    shot("4-settings", SkRect::MakeWH(1440, 900));
    if (s1.second) click(mid(s1.second->winRect()));
    check(!app->ui().hasLayer(s1.first) && A->hdrWindow(), "Customise… closes Settings and opens the Track controls window");
    A->hdrPerTrack = false;
    HdrLayout L = A->hdr.norm;
    L.show(HpSolo, false);
    A->hdrChange(L, false);
    A->hdrChange(L, true);
    check(!A->hdr.norm.classic() && A->hdr.hasCompact, "an own layout, for small tracks too");
    s1 = settings("Track controls", "Customise…");
    if (s1.second) click(mid(s1.second->winRect()));
    check(A->hdrWindow() != nullptr, "with the window open already it stays open");
    if (View* v = A->hdrWindow()) { app->ui().focus(v); key(Key::Escape); }
    s1 = settings("Put the track controls back", "Reset");
    if (s1.second) click(mid(s1.second->winRect()));
    check(A->hdr.norm.classic() && !A->hdr.hasCompact && !A->hdrGrid(other) && A->hdrGrid(ti), "Reset: the layout they came with; a track's own moves stay");
    app->ui().closeLayer(s1.first);
    settle();
  }

  // ---- the input monitor button
  {
    app->frame().cmds.run("track.newAudio");
    settle(0.3);
    S = A->song();
    hd = A->headers();
    const int aud = A->selTrack;
    auto mode = [&](int t) { const fm::Value v = S->trackValue(t).get("mon"); return v.isStr() ? std::string(v.str()) : std::string(); };
    auto show = [&](int t) { A->view().y0 = std::max(0.f, A->rowTop(t) - 200); A->viewChanged(); settle(); };
    show(aud);
    check(S->tracks[aud].kind == "audio" && hd->buttonRect(aud, 7).left() > 0, "an audio track has the input monitor button");
    check(hd->buttonRect(ti, 7).right() < 0, "an instrument track has none");
    bool free = true;
    for (int k = 0; k < 7; ++k) free &= !SkRect::Intersects(hd->buttonRect(aud, 7), hd->buttonRect(aud, k));
    check(free && !SkRect::Intersects(hd->buttonRect(aud, 7), hd->volRect(aud)) && !SkRect::Intersects(hd->buttonRect(aud, 7), hd->panRect(aud)), "it covers no other control");
    auto monitor = [&] { click(in(hd, mid(hd->buttonRect(aud, 7)))); return mode(aud); };
    const std::string m0 = mode(aud);
    if (A->monitorOf(aud) != 0) while (A->monitorOf(aud) != 0) monitor();
    shot("4-monitor-off");
    check(monitor() == "auto" && A->monitorOf(aud) == 1, "a click on Off: Auto (it was \"" + m0 + "\")");
    shot("5-monitor-auto");
    check(monitor() == "in" && A->monitorOf(aud) == 2, "again: In");
    shot("6-monitor-in");
    monitor();
    check(A->monitorOf(aud) == 0, "again: Off");
    const size_t before = app->ui().layers().size();
    click(in(hd, mid(hd->buttonRect(aud, 7))), 1);
    check(app->ui().layers().size() == before + 1, "a right-click opens its menu");
    shot("7-monitor-menu");
    app->ui().closeLayersAbove(nullptr);
    app->frame().cmds.run("hdr.volume");  // a layout of one's own: drawn on the grid
    settle();
    check(hd->buttonRect(aud, 7).left() > 0 && hd->buttonRect(ti, 7).right() < 0 && monitor() == "auto", "it works in a layout of one's own too");
    shot("8-monitor-grid");
    app->frame().cmds.run("hdr.volume");
    settle();
  }

  // ---- thin tracks keep the controls used most
  {
    S = A->song();
    hd = A->headers();
    const int aud = A->selTrack;
    int midi = -1;
    for (int i = 0; i < (int)S->tracks.size() && midi < 0; ++i)
      if (!S->tracks[i].bus && !S->tracks[i].group && !S->tracks[i].hidden && S->tracks[i].kind != "audio" && !A->hdrGrid(i)) midi = i;
    if (midi >= 0) {  // one track in a group: its header is narrower
      A->selectTrack(midi);
      app->frame().cmds.run("track.group");
      settle(0.3);
      S = A->song();
      hd = A->headers();
      ++midi;
    }
    check(midi >= 0 && !A->hdrGrid(midi) && !A->hdrGrid(aud + 1), "tracks in the starting look");
    const int au = aud + 1;
    A->selectTrack(midi);
    auto size = [&](float h) {
      A->setCollapsed(h <= 24);
      A->view().scale = h <= 24 ? 1 : h / A->view().rowH;
      A->edited(false);
      A->view().y0 = 0;
      A->viewChanged();
      settle(0.2);
    };
    auto there = [](SkRect r) { return r.left() >= 0; };
    for (float h : {24.f, 28.f, 32.f, 36.f, 40.f, 45.f, 50.f, 61.f, 74.f}) {
      size(h);
      bool apart = true, inside = true;
      for (int t = 0; t < (int)S->tracks.size(); ++t) {
        if (S->tracks[t].hidden || A->hdrGrid(t)) continue;
        const float top = A->rowTop(t) - A->view().y0;
        std::vector<SkRect> R;
        for (int b = 0; b < 8; ++b) R.push_back(hd->buttonRect(t, b));
        for (SkRect r : {hd->volRect(t), hd->panRect(t), hd->iconRect(t), hd->meterRect(t)}) R.push_back(r);
        if (h < 62) R.push_back(hd->nameRect(t));
        for (size_t i = 0; i < R.size(); ++i) {
          if (!there(R[i])) continue;
          inside &= R[i].top() >= top + 1 && R[i].bottom() <= top + A->rowHeight(t) - 1 && R[i].right() <= hd->bounds().width();
          for (size_t j = i + 1; j < R.size(); ++j) apart &= !there(R[j]) || !SkRect::Intersects(R[i], R[j]);
        }
      }
      const std::string at = std::to_string((int)h) + " points: ";
      check(apart && inside, at + "every control inside its row, none over another");
      check(there(hd->buttonRect(midi, 0)) && there(hd->buttonRect(midi, 1)) && there(hd->buttonRect(midi, 2)) && there(hd->volRect(midi)), at + "Mute, Solo, record and volume");
      if (h >= 32) check(there(hd->panRect(midi)) && there(hd->buttonRect(midi, 6)) && there(hd->buttonRect(au, 7)), at + "pan, lanes, and the input monitor of an audio track");
      check(hd->nameRect(midi).width() >= 40, at + "room for the name");
      shot("thin-" + std::to_string((int)h), SkRect::MakeWH(420, 640));
    }
    for (float h : {24.f, 40.f}) {
      size(h);
      const std::string at = std::to_string((int)h) + " points: ";
      const std::string id = S->tracks[midi].id;
      const bool solo = S->tracks[midi].solo, arm = A->armed(id);
      click(in(hd, mid(hd->buttonRect(midi, 1))));
      check(S->tracks[midi].solo != solo, at + "Solo works");
      click(in(hd, mid(hd->buttonRect(midi, 1))));
      click(in(hd, mid(hd->buttonRect(midi, 2))));
      check(A->armed(id) != arm, at + "record works");
      click(in(hd, mid(hd->buttonRect(midi, 2))));
      const double vol = S->tracks[midi].vol, pan = S->tracks[midi].pan;
      const SkRect v = hd->volRect(midi), q = hd->panRect(midi);
      {  // its number shows while it is dragged, in the row or in the name's place
        const SkPoint a = in(hd, mid(v));
        app->pointer({PointerEvent::Move, a.x(), a.y()});
        app->pointer({PointerEvent::Down, a.x(), a.y(), 0, 1, 0});
        app->pointer({PointerEvent::Move, a.x() - 5, a.y(), 0, 1, 0});
        settle(0.1);
        const std::string n = hd->dragNumber(midi, false);
        check(!n.empty() && std::fabs(std::atof(n.c_str()) - 20 * std::log10(S->tracks[midi].vol)) < 0.06, at + "the volume's number while it is dragged (" + n + ")");
        shot("thin-drag-" + std::to_string((int)h), SkRect::MakeWH(420, 640));
        app->pointer({PointerEvent::Move, a.x(), a.y(), 0, 1, 0});
        app->pointer({PointerEvent::Up, a.x(), a.y(), 0, 1, 0});
        check(hd->dragNumber(midi, false).empty(), at + "and the name is back");
      }
      drag(in(hd, mid(v)), in(hd, {v.centerX() - 15, v.centerY()}));
      check(S->tracks[midi].vol < vol - 0.05, at + "the volume drags");
      if (h < 32) continue;
      drag(in(hd, mid(q)), in(hd, {q.centerX() + 20, q.centerY()}));
      check(S->tracks[midi].pan > pan + 0.1, at + "the pan drags");
      const size_t lanes = S->tracks[midi].lanes.size();
      click(in(hd, mid(hd->buttonRect(midi, 6))));
      check(S->tracks[midi].lanes.size() != lanes, at + "the lanes button opens the lanes");
      shot("thin-lanes", SkRect::MakeWH(420, 640));
      click(in(hd, mid(hd->buttonRect(midi, 6))));
    }
    {  // the longest numbers beside their sliders, for the picture
      size(40);
      int t = -1;
      for (int i = 0; i < (int)S->tracks.size() && t < 0; ++i)
        if (!S->tracks[i].hidden && !A->hdrGrid(i) && there(hd->volRect(i)) && hd->volRect(i).width() >= 64) t = i;
      check(t >= 0, "a thin track with its volume number");
      if (t >= 0) {
        S->setTrackNum(t, "vol", std::pow(10, -14.1 / 20));
        if (t + 1 < (int)S->tracks.size()) S->setTrackNum(t + 1, "vol", std::pow(10, -28.8 / 20));
        A->edited(false);
        settle(0.2);
        shot("thin-long-number", SkRect::MakeWH(420, 640));
      }
    }
    A->setHdr(ArrangeScreen::HdrVolume, false);
    A->setHdr(ArrangeScreen::HdrButtons, false);
    settle();
    check(!there(hd->volRect(midi)) && !there(hd->buttonRect(midi, 6)) && there(hd->buttonRect(midi, 0)), "what the layout hides stays hidden on thin tracks");
    A->setHdr(ArrangeScreen::HdrVolume, true);
    A->setHdr(ArrangeScreen::HdrButtons, true);
    size(74);
    check(there(hd->buttonRect(midi, 4)) && !hd->isThin(midi), "tall tracks have every button again");
    A->selectTrack(au);
  }

  // ---- the lanes button: its arrow turns down, the rows below slide off the lanes and over them again
  {
    S = A->song();
    hd = A->headers();
    int a = -1;
    for (int i = 0; i + 1 < (int)S->tracks.size() && a < 0; ++i)
      if (!S->tracks[i].bus && !S->tracks[i].group && !S->tracks[i].hidden && !S->tracks[i + 1].hidden && S->tracks[i].lanes.empty() && !A->hdrGrid(i)) a = i;
    check(a >= 0, "a track without lanes");
    const int b = a + 1;
    A->view().y0 = std::max(0.f, A->rowTop(a) - 60);
    A->viewChanged();
    settle(0.3);
    auto frame = [&] {
      now += 1 / 60.0;
      app->needsFrame(now);
      app->draw(surf->getCanvas(), W * 2, H * 2, 2, now);
      app->frameDone({2.0, -1, 1000 / 60.0});
    };
    auto pic = [&](const std::string& name, SkRect r = SkRect::MakeWH(760, 640)) {  // as it is now, in the middle of a move
      SkFILEWStream f((out + "/" + name + ".png").c_str());
      auto img = surf->makeImageSnapshot(SkRect::MakeLTRB(r.left() * 2, r.top() * 2, r.right() * 2, r.bottom() * 2).round());
      SkPixmap pm;
      if (img && img->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
    };
    auto tap = [&](int t) { const SkPoint p = in(hd, mid(hd->buttonRect(t, 6))); ev(PointerEvent::Move, p); ev(PointerEvent::Down, p); ev(PointerEvent::Up, p); };
    auto drawn = [&](int t) { return A->rowTop(t) - A->view().y0 + A->shiftOf(t); };
    const float y0 = drawn(b), m = A->masterTop();
    check(hd->laneArrow(a) == 0, "closed: the arrow points right");
    now += 5;  // the app stood still for a while: the move must not start in the past
    tap(a);
    check(!S->tracks[a].lanes.empty() && std::fabs(drawn(b) - y0) < 1 && std::fabs(A->masterTop() - m) < 1, "a click opens the lanes; the row below and the Master start from where they were");
    frame();
    check(std::fabs(drawn(b) - y0) < 1, "also when nothing moved for seconds before");
    float last = drawn(b);
    bool down = true;
    std::vector<double> ms;
    for (int i = 1; i <= 14; ++i) {
      const auto t0 = std::chrono::steady_clock::now();
      frame();
      ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
      down &= drawn(b) >= last;
      last = drawn(b);
      if (i == 2) check(drawn(b) > y0 + 4 && A->shiftOf(b) < -4 && hd->laneArrow(a) > 0.1f && hd->laneArrow(a) < 1, "it slides, and the arrow turns");
      if (i == 2 || i == 5) pic("lanes-opening-" + std::to_string(i));
    }
    check(down && A->shiftOf(b) == 0 && !A->laneSlide && hd->laneArrow(a) == 1 && A->masterTop() > m + 10, "then it stands, the arrow points down");
    settle(0.3);
    pic("lanes-open");
    const float open = drawn(b);
    tap(a);
    frame();
    check(S->tracks[a].lanes.empty() && A->lanesLeaving.size() == 1 && std::fabs(drawn(b) - open) < 1, "closing: the lanes show until they are covered");
    frame(); frame();
    pic("lanes-closing");
    check(drawn(b) < open - 4 && drawn(b) > y0, "the row below slides up over them");
    const float half = drawn(b);
    tap(a);  // again before it ended
    check(std::fabs(drawn(b) - half) < 1 && A->lanesLeaving.empty(), "opened again on the way: it turns round where it is");
    settle(0.4);
    S->undo();
    A->edited(false);
    frame();
    check(S->tracks[a].lanes.empty() && A->laneSlide, "undo slides too");
    settle(0.4);
    check(!A->laneSlide && A->rowShift.empty() && A->lanesLeaving.empty() && std::fabs(drawn(b) - y0) < 1 && std::fabs(A->masterTop() - m) < 1, "and everything is back");

    // the end of the song in view: closing makes the list shorter, so the view has to move
    int z = (int)S->tracks.size() - 1;
    while (z > 0 && (S->tracks[z].hidden || S->tracks[z].bus || S->tracks[z].group || A->hdrGrid(z))) --z;
    tap(z);
    settle(0.4);
    if (!S->tracks[z].lanes.empty()) tap(z);
    settle(0.4);
    S->toggleLanes(z);
    A->edited(false);
    A->view().y0 = 1e6f;
    A->viewChanged();
    settle(0.4);
    const float zy = drawn(z), my = A->masterTop() - A->view().y0;
    tap(z);
    frame();
    check(S->tracks[z].lanes.empty() && std::fabs(drawn(z) - zy) < 1 && std::fabs(A->masterTop() - A->view().y0 - my) < 1, "at the end of the song nothing jumps when the lanes close");
    frame(); frame();
    pic("lanes-closing-end", SkRect::MakeWH(760, 900));
    settle(0.4);
    check(A->shiftOf(z) == 0 && A->masterShift == 0, "and it settles");

    // every track at once
    A->view().y0 = 0;
    A->viewChanged();
    settle(0.3);
    A->allLanes(false);
    std::vector<double> all;
    for (int i = 0; i < 14; ++i) {
      const auto t0 = std::chrono::steady_clock::now();
      frame();
      all.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
      if (i == 3) pic("lanes-all-opening");
    }
    check(!A->laneSlide, "Lanes for all tracks slides as well");
    A->allLanes(false);
    settle(0.4);
    std::vector<double> scroll;  // to compare: the same window while the view scrolls
    for (int i = 0; i < 14; ++i) {
      A->view().y0 += 3;
      A->viewChanged();
      const auto t0 = std::chrono::steady_clock::now();
      frame();
      scroll.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }
    std::sort(scroll.begin(), scroll.end());
    std::sort(ms.begin(), ms.end());
    std::sort(all.begin(), all.end());
    std::printf("lanes: %.1f ms a frame while one track opens, %.1f ms while all %d do, %.1f ms while scrolling (retina, on the processor alone)\n", ms[ms.size() / 2], all[all.size() / 2], (int)S->tracks.size(), scroll[scroll.size() / 2]);

    Tween::instant = true;  // Reduce motion
    tap(a);
    check(!A->laneSlide && A->shiftOf(b) == 0 && hd->laneArrow(a) == 1, "Reduce motion: open at once");
    tap(a);
    check(!A->laneSlide && A->lanesLeaving.empty() && hd->laneArrow(a) == 0, "and closed at once");
    Tween::instant = false;
    settle(0.3);

    // a layout moved by hand, tall and small, and thin rows: the same arrow
    A->selectTrack(a);
    A->view().y0 = std::max(0.f, A->rowTop(a) - 60);
    A->setAutoZoom(false);
    for (const char* n : {"all", "std"}) {
      HdrLayout L = HdrLayout::preset(n);
      L.place(HpMute, {7, 0});
      for (float h : {74.f, 50.f}) {
        A->hdrChange(L, false);
        A->view().scale = h / A->view().rowH;
        A->edited(false);
        A->view().y0 = std::max(0.f, A->rowTop(a) - 60);
        A->viewChanged();
        settle(0.2);
        if (hd->buttonRect(a, 6).left() < 0) continue;
        tap(a);
        settle(0.4);
        check(hd->laneArrow(a) == 1 && A->hdrState(a, HpLanes).arrow == 1, std::string("own layout ") + n + ", " + std::to_string((int)h) + " points: the arrow points down");
        pic(std::string("lanes-grid-") + n + "-" + std::to_string((int)h));
        tap(a);
        settle(0.4);
      }
    }
    A->hdrChange(HdrLayout::preset("std"), false);
    A->view().scale = 40 / A->view().rowH;
    A->edited(false);
    A->view().y0 = std::max(0.f, A->rowTop(a) - 60);
    A->viewChanged();
    settle(0.2);
    tap(a);
    settle(0.4);
    check(hd->isThin(a) && hd->laneArrow(a) == 1, "a thin track: the arrow points down");
    pic("lanes-thin");
    tap(a);
    A->view().scale = 1;
    A->edited(false);
    settle(0.4);
  }

  // ---- the flat theme (docs/native-ui/design-language.md): one tinted surface with a thin bar, signs without boxes, one blue
  {
    const std::string was = app->frame().prefs.text("look.theme");
    app->frame().prefs.set("look.theme", frame::Json(std::string("dark")));
    S = A->song();
    hd = A->headers();
    int t = -1;
    for (int i = 0; i < (int)S->tracks.size() && t < 0; ++i)
      if (!S->tracks[i].bus && !S->tracks[i].group && !S->tracks[i].hidden && !A->hdrGrid(i) && S->tracks[i].lanes.empty() && !S->tracks[i].mute && !S->tracks[i].solo) t = i;
    A->selectTrack(t + 1 < (int)S->tracks.size() ? t + 1 : t - 1);
    A->view().y0 = std::max(0.f, A->rowTop(t) - 60);
    A->viewChanged();
    settle(0.6);
    const Theme th = Theme::load("dark");
    auto px = [&](View* v, SkPoint p) {
      const SkPoint w = in(v, p);
      SkBitmap b;
      b.allocN32Pixels(1, 1);
      surf->readPixels(b, int(w.x() * 2), int(w.y() * 2));
      return b.getColor(0, 0);
    };
    auto like = [](SkColor a, SkColor b, int d = 3) { return std::abs((int)SkColorGetR(a) - (int)SkColorGetR(b)) <= d && std::abs((int)SkColorGetG(a) - (int)SkColorGetG(b)) <= d && std::abs((int)SkColorGetB(a) - (int)SkColorGetB(b)) <= d; };
    const float ind = S->tracks[t].depth * 14.f, y = A->rowTop(t) - A->view().y0;
    const Theme& rt = trackTheme(th, S->tracks[t].color, false);
    check(like(px(hd, {ind + 2, y + 30}), rt.strip) && like(px(hd, {ind + 21, y + 40}), rt.panel) && like(px(hd, {ind + 21, y + 60}), rt.panel2) && rt.panel == th.clipCol(S->tracks[t].color),
          "flat: the header has the track's full colour, its number strip and the row of small signs are darker steps of it");
    auto corner1 = [&](int b) { const SkRect r = hd->buttonRect(t, b); return px(hd, {r.left() + 2.5f, r.top() + 2.5f}); };
    check(like(corner1(0), rt.strip, 6) && like(corner1(1), rt.strip, 6) && like(corner1(3), rt.panel2) && like(corner1(4), rt.panel2) && like(corner1(6), rt.panel2), "flat: M and S have a box, e, R and the lanes button have none");
    click(in(hd, mid(hd->buttonRect(t, 1))));
    ev(PointerEvent::Move, {W - 5.f, H - 5.f});
    settle(0.3);
    check(like(corner1(1), th.accentFill, 14), "flat: a lit Solo has the theme's one blue");
    {
      const SkRect r = hd->buttonRect(t, 1);
      check(like(px(hd, {r.centerX(), r.top() + 0.75f}), rt.ink, 24), "... and a white edge, so that it is seen on a blue track, too");
    }
    click(in(hd, mid(hd->buttonRect(t, 1))));
    const Theme orbit = Theme::load("classic");
    check(litColor(th, 0xff3b6fd8) == th.accentFill && litColor(th, 0xff4c6fd8) == th.accentFill && litColor(th, 0xff4c7fe0) == th.accentFill && litColor(th, 0) == th.accentFill, "flat: the old blues are the one blue");
    check(litColor(th, 0xffe0a03b) == 0xffe0a03b && litColor(th, 0xffd8404a) == 0xffd8404a && litColor(th, 0xff2f9e57) == 0xff2f9e57 && litColor(th, 0xff8b5cf6) == 0xff8b5cf6 && litColor(orbit, 0xff3b6fd8) == 0xff3b6fd8, "... mute, record, read and violet keep their colours, and so does every other theme");
    check(hdrBare(th, HpRead, true) && !hdrBare(th, HpWrite, true) && hdrBare(th, HpWrite, false) && !hdrBare(th, HpMute, false) && !hdrBare(orbit, HpRead, false), "flat: writing automation is a solid button, reading it a green sign");
    check(Lit::stale == 0, "flat: no button is drawn off while its lamp is on");
    shot("flat-headers");
    {  // Ilja, 26 Dec 2026: M S record line up with the pan box; the selected tracks have one frame where they are neighbours
      const SkRect m = hd->buttonRect(t, 0), r = hd->buttonRect(t, 2), p = hd->panRect(t);
      check(m.left() == p.left() && r.right() == p.right(), "flat: M, S and record are together as wide as the pan box");
      std::vector<int> row;
      for (int i = 0; i < (int)S->tracks.size() && row.size() < 5; ++i) if (A->rowShown(i) && !S->tracks[i].group && !S->tracks[i].bus) row.push_back(i); else row.clear();
      check(row.size() == 5, "five tracks in a row");
      if (row.size() == 5) {
        A->selectTrack(row[0]);
        A->setTrackSel({S->tracks[row[0]].id, S->tracks[row[1]].id, S->tracks[row[3]].id});
        A->view().y0 = std::max(0.f, A->rowTop(row[0]) - 60);
        A->viewChanged();
        settle(0.05);
        shot("flat-several-swell");
        settle(0.6);
        const auto runs = hd->selectedRuns();
        check(runs.size() == 2 && runs[0].first == row[0] && runs[0].last == row[1] && runs[1].first == row[3] && runs[1].last == row[3], "neighbours share one frame, a track that stands apart has its own");
        const float sx = S->tracks[row[3]].depth * 14.f + 2.5f, sy = A->rowTop(row[3]) - A->view().y0 + 36;
        check(like(px(hd, {sx, sy}), SK_ColorWHITE) && !like(px(hd, {sx, A->rowTop(row[2]) - A->view().y0 + 36}), SK_ColorWHITE), "a selected track has a white number strip, the others have not");
        check(!hd->swelling(), "the light on the selection has settled: nothing moves any more");
        shot("flat-several");
        A->setTrackSel({});
        check(hd->selectedRuns().size() == 1, "one selected track, one frame");
        check(A->outputOf(row[0]) == (S->tracks[row[0]].grp.empty() ? "Master" : S->tracks[S->trackIndex(S->tracks[row[0]].grp)].name), "a track says where it goes");
        settle(0.4);
        const SkRect s = hd->stripRect(row[1]);
        click(in(hd, {s.left() + 4, s.bottom() - 4}));
        settle(0.2);
        check(app->ui().topLayer() != nullptr, "a click on the number strip opens the colours");
        shot("flat-strip-colours");
        ev(PointerEvent::Down, {W - 40.f, 300});
        ev(PointerEvent::Up, {W - 40.f, 300});
        settle(0.2);
        for (const char* id : {"bright-dark", "light"}) {
          app->frame().prefs.set("look.theme", frame::Json(std::string(id)));
          settle(0.6);
          shot(std::string("flat-headers-") + id);
        }
        app->frame().prefs.set("look.theme", frame::Json(std::string("dark")));
        app->frame().prefs.set("look.clipFill", frame::Json(std::string("full")));
        settle(0.6);
        check(clipFull, "Settings: clips in full colour");
        shot("flat-clips-full");
        app->frame().prefs.set("look.clipFill", frame::Json(std::string("head")));
      }
    }
    app->frame().prefs.set("look.theme", frame::Json(was));
    settle(0.6);
  }

  // ---- one hand, many tracks (many_tracks.cpp): Mute, Solo and record held and moved on, Alt-click on Solo, and the volume and
  // pan of several selected tracks
  {
    int f = -1;  // four plain tracks in a row
    for (int i = 0; f < 0 && i + 3 < (int)S->tracks.size(); ++i) {
      f = i;
      for (int k = i; k < i + 4; ++k) if (S->tracks[k].group || S->tracks[k].bus || S->tracks[k].hidden) f = -1;
    }
    check(f >= 0, "four tracks in a row");
    if (f < 0) return 1;
    for (int i = 0; i < (int)S->tracks.size(); ++i) { S->setTrackFlag(i, "mute", false); S->setTrackFlag(i, "solo", false); }
    A->disarmAll();
    A->setTrackSel({});
    A->selectTrack(f);
    A->edited(false);
    A->view().y0 = A->rowTop(f);
    A->viewChanged();
    settle();
    auto pe = [&](PointerEvent::Kind k, SkPoint p, uint32_t mods = 0, int clicks = 1) { PointerEvent e; e.kind = k; e.x = p.x(); e.y = p.y(); e.mods = mods; e.clicks = clicks; app->pointer(e); };
    auto btn = [&](int t, int b) { return in(hd, mid(hd->buttonRect(t, b))); };
    auto steps = [&] { return S->history().undoSteps().size(); };
    auto row = [&](const char* k) {  // the four tracks and everything else: "x.x." + how many of the others
      std::string o;
      int rest = 0;
      for (int i = 0; i < (int)S->tracks.size(); ++i) {
        const bool on = k[0] == 'm' ? S->tracks[i].mute : k[0] == 's' ? S->tracks[i].solo : A->armed(S->tracks[i].id);
        if (i >= f && i < f + 4) o += on ? 'x' : '.';
        else rest += on;
      }
      return o + std::to_string(rest);
    };
    auto undo = [&] { A->undo(); settle(); S = A->song(); };
    size_t st = steps();
    pe(PointerEvent::Move, btn(f, 0));
    pe(PointerEvent::Down, btn(f, 0));
    check(row("mute") == "x...0", "Mute works at the press: " + row("mute"));
    pe(PointerEvent::Move, {btn(f, 0).x(), btn(f, 0).y() + 9});
    check(row("mute") == "x...0", "a hand that shakes takes no other track along: " + row("mute"));
    pe(PointerEvent::Move, btn(f + 1, 0));
    pe(PointerEvent::Move, btn(f + 3, 0));
    check(row("mute") == "xxxx0", "moved on over three tracks: they are muted too: " + row("mute"));
    shot("swipe-mute");
    pe(PointerEvent::Move, btn(f + 1, 0));
    check(row("mute") == "xx..0", "moved back: the tracks it left are as they were: " + row("mute"));
    pe(PointerEvent::Move, {btn(f + 2, 0).x() + 90, btn(f + 2, 0).y()});
    pe(PointerEvent::Up, {btn(f + 2, 0).x() + 90, btn(f + 2, 0).y()});
    settle();
    check(row("mute") == "xxx.0" && steps() == st + 1, "beside the buttons it counts too; one undo step: " + row("mute"));
    pe(PointerEvent::Move, btn(f + 3, 0));
    check(row("mute") == "xxx.0", "let go: the pointer moves over the others and nothing happens");
    st = steps();
    pe(PointerEvent::Down, btn(f + 1, 0));  // off, and a track that is off already stays off
    pe(PointerEvent::Move, btn(f + 3, 0));
    pe(PointerEvent::Up, btn(f + 3, 0));
    check(row("mute") == "x...0" && steps() == st + 1, "from a muted one: they all come back: " + row("mute"));
    undo();
    check(row("mute") == "xxx.0", "one undo");
    undo();
    check(row("mute") == "....0", "and the first one");

    pe(PointerEvent::Down, btn(f + 2, 1));  // upwards, Solo
    pe(PointerEvent::Move, btn(f, 1));
    pe(PointerEvent::Up, btn(f, 1));
    settle();
    check(row("solo") == "xxx.0", "Solo, upwards: " + row("solo"));
    undo();
    st = steps();
    pe(PointerEvent::Down, btn(f, 2));
    pe(PointerEvent::Move, btn(f + 1, 2));
    pe(PointerEvent::Up, btn(f + 1, 2));
    settle();
    check(row("arm") == "xx..0" && steps() == st, "record: " + row("arm"));
    A->disarmAll();

    // Alt on Solo: only this one, and back
    auto alt = [&](int t) { pe(PointerEvent::Move, btn(t, 1)); pe(PointerEvent::Down, btn(t, 1), kAlt); pe(PointerEvent::Up, btn(t, 1), kAlt); settle(); };
    auto with = [&](int t, int b, uint32_t mods) { pe(PointerEvent::Move, btn(t, b)); pe(PointerEvent::Down, btn(t, b), mods); pe(PointerEvent::Up, btn(t, b), mods); settle(); };
    // one track at a time (Settings, Arrange), and the key for the opposite
    click(btn(f, 1));
    st = steps();
    click(btn(f + 1, 1));
    check(row("solo") == ".x..0" && steps() == st + 1, "a click on Solo takes the other solo off, in one step: " + row("solo"));
    with(f + 2, 1, kPrimary);
    with(f + 3, 1, kPrimary);
    check(row("solo") == ".xxx0", "with the key it is added: " + row("solo"));
    with(f + 3, 1, kPrimary);
    check(row("solo") == ".xx.0", "and taken off alone: " + row("solo"));
    click(btn(f + 2, 1));
    check(row("solo") == "..x.0", "a click on one of several: only this one is left: " + row("solo"));
    click(btn(f + 2, 1));
    check(row("solo") == "....0", "a click on the only one: off");
    with(f, 1, kPrimary);
    pe(PointerEvent::Down, btn(f + 1, 1));
    pe(PointerEvent::Move, btn(f + 3, 1));
    pe(PointerEvent::Up, btn(f + 3, 1));
    check(row("solo") == ".xxx0", "held and moved on: the ones passed are added: " + row("solo"));
    A->clearSolos();
    click(btn(f, 2));
    click(btn(f + 1, 2));
    check(row("arm") == ".x..0", "record: one at a time: " + row("arm"));
    with(f + 3, 2, kPrimary);
    check(row("arm") == ".x.x0", "with the key: " + row("arm"));
    A->selectTrack(f);
    app->frame().cmds.run("rec.arm");
    check(row("arm") == "x...0", "the command: " + row("arm"));
    A->selectTrack(f + 1);
    app->frame().cmds.run("rec.armOther");
    check(row("arm") == "xx..0", "the other command: " + row("arm"));
    A->disarmAll();
    app->frame().prefs.set("arrange.soloOne", frame::Json(false));
    app->frame().prefs.set("arrange.armOne", frame::Json(false));
    for (int b : {1, 2}) {
      const char* k = b == 1 ? "solo" : "arm";
      click(btn(f, b));
      click(btn(f + 1, b));
      check(row(k) == "xx..0", std::string("switched off: a click adds: ") + row(k));
      with(f + 2, b, kPrimary);
      check(row(k) == "..x.0", std::string("and the key takes the others off: ") + row(k));
    }
    A->clearSolos();
    A->disarmAll();
    app->frame().prefs.set("arrange.soloOne", frame::Json(true));
    app->frame().prefs.set("arrange.armOne", frame::Json(true));
    A->setTrackSel({S->tracks[f].id, S->tracks[f + 1].id});
    with(f + 3, 1, kPrimary);
    click(btn(f, 1));
    check(row("solo") == "xx..0", "on one of several selected tracks: all of them, the others off: " + row("solo"));
    A->clearSolos();
    A->setTrackSel({});
    A->selectTrack(f);

    click(btn(f, 1));
    with(f + 1, 1, kPrimary);
    check(row("solo") == "xx..0", "two tracks soloed");
    st = steps();
    alt(f + 3);
    check(row("solo") == "...x0" && steps() == st + 1, "Alt and a click on Solo: only this one: " + row("solo"));
    alt(f + 2);
    check(row("solo") == "..x.0", "and on to another one: " + row("solo"));
    alt(f + 2);
    check(row("solo") == "xx..0", "the same again: the two from before: " + row("solo"));
    with(f + 1, 1, kPrimary);
    alt(f);
    check(row("solo") == "....0", "on the only one: nothing is soloed: " + row("solo"));
    pe(PointerEvent::Down, btn(f, 1), kAlt);
    pe(PointerEvent::Move, btn(f + 1, 1), kAlt);
    pe(PointerEvent::Up, btn(f + 1, 1), kAlt);
    check(row("solo") == "xx..0", "held and moved on: these two only: " + row("solo"));
    app->frame().cmds.run("track.soloOnly");
    settle();
    check(row("solo") == "x...0", "the command: only the selected track");
    app->frame().cmds.run("track.soloOnly");
    settle();
    check(row("solo") == "xx..0", "... and back");
    app->frame().cmds.run("track.clearSolos");

    // the volume and pan of several selected tracks
    auto set = [&](std::vector<double> vol, std::vector<double> pan) {
      for (int i = 0; i < 4; ++i) { S->setTrackNum(f + i, "vol", vol[i]); S->setTrackNum(f + i, "pan", pan[i]); }
      A->edited(false);
      settle();
    };
    set({0.8, 0.4, 0, 0.5}, {0, 0.5, -0.9, 0.2});
    A->setTrackSel({S->tracks[f].id, S->tracks[f + 1].id, S->tracks[f + 2].id});
    settle();
    auto vol = [&](int i) { return S->tracks[f + i].vol; };
    auto pan = [&](int i) { return S->tracks[f + i].pan; };
    const SkPoint v = in(hd, mid(hd->volRect(f)));
    st = steps();
    pe(PointerEvent::Move, v);
    pe(PointerEvent::Down, v);
    pe(PointerEvent::Up, v);
    check(vol(0) == 0.8 && vol(1) == 0.4 && vol(2) == 0, "a press on the volume moves nothing");
    st = steps();
    pe(PointerEvent::Down, v);
    for (int i = 1; i <= 5; ++i) pe(PointerEvent::Move, {v.x() - 4 * i, v.y()});
    check(vol(1) < 0.39 && std::fabs(vol(1) / 0.4 - vol(0) / 0.8) < 1e-3, "one volume dragged: the other selected ones follow in the hand, by the same dB");
    shot("several-volume");
    pe(PointerEvent::Up, {v.x() - 20, v.y()});
    settle();
    check(vol(0) < 0.79 && std::fabs(vol(1) / 0.4 - vol(0) / 0.8) < 1e-3 && vol(2) == 0 && vol(3) == 0.5, "... and stay there; the track that is not selected stands still");
    check(steps() == st + 1, "one undo step (" + std::to_string(steps() - st) + ")");
    undo();
    check(vol(0) == 0.8 && vol(1) == 0.4, "one undo brings them back");
    pe(PointerEvent::Down, v, kPrimary);
    pe(PointerEvent::Move, {v.x() - 20, v.y()}, kPrimary);
    pe(PointerEvent::Up, {v.x() - 20, v.y()}, kPrimary);
    check(vol(0) < 0.79 && vol(1) == 0.4, "with Cmd or Ctrl only the one in the hand");
    undo();
    const SkPoint q = in(hd, mid(hd->panRect(f)));
    st = steps();
    pe(PointerEvent::Move, q);
    pe(PointerEvent::Down, q);
    pe(PointerEvent::Move, {q.x() - 12, q.y()});
    check(std::fabs(pan(0) + 0.2) < 1e-3 && std::fabs(pan(1) - 0.3) < 1e-3 && pan(2) == -1, "pan: by the same way, as far as each one can go");
    pe(PointerEvent::Move, {q.x() + 6, q.y()});
    pe(PointerEvent::Up, {q.x() + 6, q.y()});
    settle();
    check(std::fabs(pan(0) - 0.1) < 1e-3 && std::fabs(pan(1) - 0.6) < 1e-3 && std::fabs(pan(2) + 0.8) < 1e-3 && pan(3) == 0.2 && steps() == st + 1, "back again: the distance between them is kept; one undo step");
    st = steps();
    pe(PointerEvent::Down, q, 0, 2);
    pe(PointerEvent::Up, q, 0, 2);
    settle();
    check(pan(0) == 0 && pan(1) == 0 && pan(2) == 0 && pan(3) == 0.2 && steps() == st + 1, "a double-click puts all of them in the centre");

    // split stereo pans: one side takes the same side of the other split ones along, the band between them every pan
    {
      set({0.8, 0.4, 0, 0.5}, {0, 0.5, 0.2, 0.2});
      S->setSplit({{f, true, -0.8, 0.8, 0}, {f + 1, true, -0.6, 0.2, 0.5}}, "test");
      A->edited(false);
      settle();
      auto l = [&](int i) { return A->sidesNow(S->tracks[f + i]).l; };
      auto rr = [&](int i) { return A->sidesNow(S->tracks[f + i]).r; };
      const double l1 = l(1), r1 = rr(1);
      const SkRect box = hd->panRect(f);
      const SkPoint a = in(hd, {SplitPan::spot(box, -0.8), box.centerY()});
      st = steps();
      pe(PointerEvent::Move, a);
      pe(PointerEvent::Down, a);
      for (int i = 1; i <= 5; ++i) pe(PointerEvent::Move, {a.x() + 2 * i, a.y()});
      pe(PointerEvent::Up, {a.x() + 10, a.y()});
      settle();
      const double d = l(0) + 0.8;
      check(d > 0.05 && std::fabs(l(1) - l1 - d) < 2e-3 && std::fabs(rr(1) - r1) < 2e-3 && std::fabs(rr(0) - 0.8) < 2e-3 && pan(2) == 0.2,
            "split pans: the left side takes the left side of the other split one along (" + std::to_string(d) + " and " + std::to_string(l(1) - l1) + ")");
      check(steps() == st + 1, "... in one undo step (" + std::to_string(steps() - st) + ")");
      shot("several-split");
      undo();
      check(std::fabs(l(0) + 0.8) < 1e-3 && std::fabs(l(1) - l1) < 1e-3, "one undo brings both back");
      const SkPoint b = in(hd, {SplitPan::spot(box, 0.2), box.centerY()});
      st = steps();
      pe(PointerEvent::Move, b);
      pe(PointerEvent::Down, b);
      for (int i = 1; i <= 5; ++i) pe(PointerEvent::Move, {b.x() + 2 * i, b.y()});
      pe(PointerEvent::Up, {b.x() + 10, b.y()});
      settle();
      check(pan(0) > 0.05 && std::fabs(pan(1) - 0.5 - pan(0)) < 2e-3 && std::fabs(pan(2) - 0.2 - pan(0)) < 2e-3 && steps() == st + 1, "the band between them: every pan by the same way, one undo step");
      undo();
      pe(PointerEvent::Down, a, 0, 2);
      pe(PointerEvent::Up, a, 0, 2);
      settle();
      check(std::fabs(S->tracks[f].panL + 1) < 1e-3 && std::fabs(S->tracks[f + 1].panL + 1) < 1e-3 && std::fabs(S->tracks[f + 1].panR - 0.2) < 1e-3, "a double-click on a side: that side of both");
      undo();
      S->setSplit({{f, false, -1, 1, 0}, {f + 1, false, -1, 1, 0.5}}, "test");
      A->edited(false);
      settle();
    }

    // a volume lane of one that goes along: it is turned off, as when its own knob is moved
    std::vector<song::Pt> pts(2);
    pts[0].b = 0; pts[0].v = 0.3; pts[1].b = 16; pts[1].v = 0.6;
    const std::string pid = "t:" + S->tracks[f + 1].id + ":vol";
    S->setPoints(f + 1, "p:" + pid, "", pts, false, "test");
    A->edited(false);
    A->autoChanged();
    settle();
    check(A->laneRuns(pid), "a volume lane on the second one");
    st = steps();
    const SkPoint v2 = in(hd, mid(hd->volRect(f)));
    pe(PointerEvent::Move, v2);
    pe(PointerEvent::Down, v2);
    check(A->laneRuns(pid), "... plays on while nothing has moved");
    pe(PointerEvent::Move, {v2.x() - 10, v2.y()});
    pe(PointerEvent::Move, {v2.x() - 20, v2.y()});
    pe(PointerEvent::Up, {v2.x() - 20, v2.y()});
    settle();
    check(!A->laneRuns(pid) && S->laneOff(pid) && steps() == st + 1, "... and goes off when its volume is moved along, in the same undo step");
    undo();
    check(A->laneRuns(pid), "one undo: it plays again");
    A->setTrackSel({});
  }

  // ---- a sound file dropped on the Master row becomes a reference song
  {
    files::Pcm p;
    p.sr = 48000;
    for (int i = 0; i < 48000 * 4; ++i) p.L.push_back(0.3f * (float)std::sin(2 * 3.14159265358979 * 220 * i / 48000));
    p.R = p.L;
    std::string e2;
    const std::string wav = out + "/My reference.wav";
    check(files::writeAudio(wav, p, files::WriteOpts(), e2), "a sound file");
    const float z = app->ui().zoom();
    auto refs = [&] { return A->song()->value().get("refs").size(); };
    auto drop = [&](SkPoint q, size_t want) {
      app->filesDropped({wav}, q.x() * z, q.y() * z);
      for (int i = 0; i < 1000 && refs() < want; ++i) { settle(1 / 60.0); std::this_thread::sleep_for(std::chrono::milliseconds(4)); }
      settle(0.2);
      if (want == 0) {  // on a track or under them: the Add audio window asks first, Enter = add it as it is
        KeyEvent k;
        k.down = true;
        k.key = Key::Enter;
        app->key(k);
        settle(0.2);
      }
      S = A->song();
    };
    A->view().y0 = 1e6f;
    A->viewChanged();
    settle();
    const size_t n = S->tracks.size();
    const float my = A->masterTop() - A->view().y0 + ArrangeScreen::kAddH + 20;
    drop(in(A->timeline(), {300, my}), 1);
    check(refs() == 1 && S->tracks.size() == n, "dropped on the Master lane: a reference song, no new track");
    check(S->value().get("refs").at(0).get("name").str() == "My reference" && S->value().get("refs").at(0).get("lufs").num() < -5, "with its name and loudness");
    shot("9-reference", SkRect::MakeWH(1440, 900));
    drop(in(A->headers(), {60, my}), 2);
    check(refs() == 2 && S->tracks.size() == n, "on the Master header too");
    drop(in(A->timeline(), {300, A->masterTop() - A->view().y0 + 10}), 0);
    check(refs() == 2 && S->tracks.size() == n + 1 && S->tracks.back().clips.size() == 1, "under the last track, above the Master: a new audio track with the sound");
    A->view().y0 = std::max(0.f, A->rowTop((int)n) - 200);
    A->viewChanged();
    settle();
    const size_t clips = S->tracks[n].clips.size();
    drop(in(A->timeline(), {500, A->rowTop((int)n) - A->view().y0 + 30}), 0);
    check(refs() == 2 && S->tracks.size() == n + 1 && S->tracks[n].clips.size() == clips + 1, "on an audio track: a clip there, as before");
  }
  {  // the peak lines (Ilja, 26 Dec 2026: "2 white lines stuck on this track level, even though nothing is playing")
    ArrangeScreen* A = app->arrangement();
    A->view().y0 = 0;
    A->viewChanged();
    settle(0.5);
    ArrHeaders* hd = A->headers();
    check(hd->meterViews().size() > 1, "every track has a level");
    MeterView* m = hd->meterViews()[0];
    m->setLevel(0.6f, 0.62f);
    settle(0.2);
    m->setLevel(0, 0);  // the sound ends at once, and no more levels come
    settle(0.5);
    check(m->shownLevel(0) == 0 && m->peak(0) > 0.55f && m->peak(1) > 0.55f, "the peak lines stand for a moment");
    settle(2.5);
    check(m->peak(0) == 0 && m->peak(1) == 0, "then they come down by themselves, with no more sound");
    m->setLevel(0.7f, 0.7f);
    settle(0.1);
    m->setLevel(0.3f, 0.3f);
    settle(0.1);
    m->setLevel(0.5f, 0.5f);  // while the lines stand a new level shows at once
    settle(0.1);
    check(std::fabs(m->shownLevel(0) - 0.5f) < 1e-3f && m->peak(0) > 0.65f, "a line that stands keeps no level waiting");
    m->setLevel(0, 0);
    settle(3);

    // the arrow, the red mark and the number of the tracks (Ilja's line of 26 Dec 2026: LK5 ST3 HT2 CL2 NR2)
    check(m->own() && !m->arrow && !m->over(), "a track's level has the track's colour, no mark yet");
    auto put = [&](float l, float r) { for (auto& q : A->metersForTest()) q = {}; A->metersForTest()[0].l = l; A->metersForTest()[0].r = r; hd->peaksIn(); hd->metersChanged(); };
    const SkRect mr = hd->meterRect(0), hw = hd->winRect();
    const SkPoint on{hw.left() + mr.centerX(), hw.top() + mr.centerY()};
    put(0.5f, 0.4f);
    settle(0.2);
    check(hd->peakText(0) == "-6.0 dB" && hd->peakText(1).empty(), "the peak number: " + hd->peakText(0));
    check(hd->levelAt({mr.centerX(), mr.centerY()}) == 0, "the pointer finds the level");
    app->pointer({PointerEvent::Move, on.x(), on.y()});
    shot("10-level-number");
    put(1.2f, 0.4f);
    settle(0.2);
    check(m->over() && hd->peakText(0) == "+1.6 dB" && !hd->meterViews()[1]->over(), "over 0 dB: a red mark on that track only");
    shot("11-level-over");
    put(0, 0);
    settle(3);
    check(m->over() && m->peak(0) == 0, "the sound is gone: the arrow leaves, the mark stays");
    shot("12-level-after");
    app->pointer({PointerEvent::Down, on.x(), on.y(), 0, 1});
    app->pointer({PointerEvent::Up, on.x(), on.y(), 0, 1});
    check(!m->over() && hd->peakText(0) == "+1.6 dB", "a click takes the mark away, the number stays until Play");
    put(1.3f, 1.3f);
    hd->peaksAnew();
    check(!m->over() && hd->peakText(0).empty(), "Play begins anew");
    put(0, 0);
    settle(3);
    m->setLook(0, 0, 0, MeterView::Gradient);  // two lines from here on

    // every line as thick as the other and both sides as wide, wherever they stand and at every size of the screen
    for (float k : {1.f, 1.25f, 1.5f, 1.75f, 2.f, 3.f}) {
      int bad = 0, thick = -1, wide = -1;
      for (int i = 0; i < 40; ++i) {
        m->setPeaksForTest(0.31f + 0.0137f * i, 0.52f + 0.0091f * i);
        auto sf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(64, 1000));
        SkCanvas* c = sf->getCanvas();
        c->clear(SK_ColorBLACK);
        c->scale(k, k);
        c->translate(3 + 0.13f * i, 2 + 0.17f * i);
        MeterPass pass;
        pass.submit(m, c);
        pass.flush(c, app->ui().theme());
        SkBitmap b;
        b.allocPixels(sf->imageInfo());
        sf->readPixels(b, 0, 0);
        std::vector<SkIRect> boxes;  // each run of lit rows in a column of its own
        for (int y = 0; y < b.height(); ++y) {
          int x0 = -1;
          for (int x = 0; x <= b.width(); ++x) {
            const bool lit = x < b.width() && b.getColor(x, y) != SK_ColorBLACK;
            if (lit && x0 < 0) x0 = x;
            if (!lit && x0 >= 0) {
              bool grown = false;
              for (SkIRect& q : boxes) if (q.left() == x0 && q.right() == x && q.bottom() == y) { q.fBottom = y + 1; grown = true; }
              if (!grown) boxes.push_back(SkIRect::MakeLTRB(x0, y, x, y + 1));
              x0 = -1;
            }
          }
        }
        if (boxes.size() != 2) { ++bad; continue; }
        for (const SkIRect& q : boxes) {
          if (thick < 0) { thick = q.height(); wide = q.width(); }
          bad += q.height() != thick || q.width() != wide;
        }
      }
      check(!bad, "peak lines at " + std::to_string(k).substr(0, 4) + "x: all " + std::to_string(thick) + " pixels thick, " + std::to_string(wide) + " wide");
    }
  }
  app.reset();
  std::printf(gFails ? "%d checks failed\n" : "all checks passed\n", gFails);
  return gFails ? 1 : 0;
}
