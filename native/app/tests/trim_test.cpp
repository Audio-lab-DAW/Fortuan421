// Fortuan Native: a whole automation line up or down, and typing a value (Ilja, 25 Dec 2026), on the real arrangement with pointer
// events: the fader in the lane's header, the trim line and its dots, the grip at the playhead, the number that can be typed;
// saving, undo, edits in between, time that moves; then the same way of typing on dials, sliders and number fields.
//   fortuan_native_trim_test --out DIR      (exit 0 = every check passed)
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>

#include "arrange/arrange.h"
#include "arrange/lane_hand.h"
#include "core/app_core.h"
#include "core/ui/type_value.h"
#include "core/ui/widgets.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "song/auto_trim.h"
#include "song/shape.h"
#include "song/song.h"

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
  std::string out = "trim-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i + 1 < argc; i += 2) {
    const std::string a = argv[i];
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
  auto frame = [&] {
    now += 1 / 60.0;
    if (!app.needsFrame(now)) return;
    app.draw(surf->getCanvas(), W, H, 1, now);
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
  auto about = [](double a, double b, double t = 0.02) { return std::fabs(a - b) <= t; };

  // ================================================================ what was typed is found again
  {
    auto find = [&](const std::string& t, std::function<std::string(float)> f, float at = 0.5f, int steps = 0) { float v = -1; return ui::valueFromText(t, f, at, steps, &v) ? v : -1.f; };
    auto hz = [](float v) { const double f = 20 * std::pow(1000, v); char t[24]; if (f >= 1000) std::snprintf(t, sizeof t, "%.2f kHz", f / 1000); else std::snprintf(t, sizeof t, "%.0f Hz", f); return std::string(t); };
    auto of = [](double f) { return std::log(f / 20) / std::log(1000); };
    check(about(find("800", hz), of(800), 0.002) && about(find("1.2k", hz), of(1200), 0.002) && about(find("1.2 kHz", hz), of(1200), 0.002), "Hz: 800, 1.2k, 1.2 kHz");
    check(about(find("2,5", hz, 0.8f), of(2500), 0.002), "a bare 2,5 over 5.02 kHz means kHz " + n2(find("2,5", hz, 0.8f)));
    auto db = [](float v) { char t[24]; std::snprintf(t, sizeof t, "%.1f dB", -24 + 48 * v); return std::string(t); };
    check(about(find("-6", db), 0.375, 0.002) && about(find("\xE2\x88\x92" "6 dB", db), 0.375, 0.002) && about(find("90", db), 1, 0.002), "dB: -6, a real minus, too much = the end");
    check(about(find("50%", db), 0.5, 0.002), "50% = half of its travel");
    auto pan = [](float v) { const int p = (int)std::lround((v - 0.5) * 100); return p ? std::to_string(std::abs(p)) + (p < 0 ? " L" : " R") : std::string("C"); };
    check(about(find("20 L", pan), 0.3, 0.006) && about(find("c", pan), 0.5, 0.006) && about(find("50r", pan), 1, 0.006), "a pan: 20 L, C, 50r");
    const std::vector<std::string> names = {"Off", "1/4", "1/8", "1/16", "Triplet"};
    auto nm = [&](float v) { return names[(size_t)std::lround(v * 4)]; };
    check(about(find("1/8", nm, 0, 5), 0.5) && about(find("tri", nm, 0, 5), 1) && find("nothing", nm, 0, 5) < 0, "names: 1/8, tri = Triplet, nothing = no");
  }

  settle(0.2);
  check(app.openSong(songPath), "the song opens");
  ui::ArrangeScreen* A = app.arrangement();
  settle(0.5);
  song::Song* S = A->song();
  int pad = S->trackIndex("ubtuq6r6");
  check(pad >= 0, "the Pad is there");
  if (pad < 0) return 1;
  const std::string tid = S->tracks[pad].id, pid = "t:" + tid + ":vol", key = "p:" + pid, pan = "t:" + tid + ":pan";
  A->snap = "1/4";
  auto view = [&](float laneH) {
    A->view().ppb = 16; A->view().x0 = 0; A->view().laneH = laneH;
    A->view().y0 = A->rowTop(pad) - 60;
    A->edited(false);
    settle(0.2);
  };
  S->showLane(pad, key, true);
  S->showLane(pad, "p:" + pan, true);
  view(80);
  ui::LaneHand& hand = A->timeline()->hand();
  ui::ArrHeaders* HD = A->headers();
  auto lane = [&](const std::string& k) { for (size_t i = 0; i < S->tracks[pad].lanes.size(); ++i) if (S->tracks[pad].lanes[i].key == k) return (int)i; return -1; };
  auto X = [&](double b) { return A->timeline()->winRect().left() + float((b - A->view().x0) * A->view().ppb); };
  auto top = [&](const std::string& k) { return A->laneTop(pad, lane(k)) - A->view().y0; };
  auto Y = [&](double v) { return A->timeline()->winRect().top() + ui::LaneHand::yOf(v, top(key), A->laneHeight(pad, lane(key)), true); };
  auto T = [&](double by) { return A->timeline()->winRect().top() + hand.trimY(by, pid, top(key), A->laneHeight(pad, lane(key))); };
  auto move = [&](float x, float y, uint32_t m = 0) { app.pointer({PointerEvent::Move, x, y, 0, 1, m}); frame(); };
  auto press = [&](float x, float y, uint32_t m = 0, int clicks = 1, int b = 0) { app.pointer({PointerEvent::Move, x, y, 0, 1, m}); app.pointer({PointerEvent::Down, x, y, b, clicks, m}); };
  auto release = [&](float x, float y, uint32_t m = 0, int b = 0) { app.pointer({PointerEvent::Up, x, y, b, 1, m}); frame(); };
  auto pull = [&](float x0, float y0, float x1, float y1, uint32_t m = 0) { press(x0, y0, m); for (int i = 1; i <= 8; ++i) move(x0 + (x1 - x0) * i / 8, y0 + (y1 - y0) * i / 8, m); };
  auto drag = [&](float x0, float y0, float x1, float y1, uint32_t m = 0) { pull(x0, y0, x1, y1, m); release(x1, y1, m); };
  auto click = [&](float x, float y, uint32_t m = 0, int clicks = 1, int b = 0) { press(x, y, m, clicks, b); release(x, y, m, b); };
  auto type = [&](const std::string& s, Key end = Key::Enter) { TextEvent t; t.utf8 = s; app.text(t); app.key({true, false, end, 0}); frame(); };
  auto pts = [&]() -> std::vector<Pt> { auto it = S->pauto.find(pid); return it == S->pauto.end() ? std::vector<Pt>{} : it->second; };
  auto at = [&](double b) { return song::ptsAt(pts(), b, -1); };
  auto level = [&] { return hand.trimAt(pid).level; };
  auto steps = [&] { return S->history().undoSteps().size(); };
  auto dbAt = [&](double b, double was) { return song::trimFor(was, at(b), true); };
  auto set = [&](std::vector<std::pair<double, double>> v) {
    std::vector<Pt> p;
    for (auto& q : v) { Pt d; d.b = q.first; d.v = q.second; p.push_back(d); }
    S->setPoints(pad, key, "", p, false, "test");
    A->autoChanged();
    frame();
  };
  auto spot = [&](const SkRect& r, float f = 0.5f) { const SkRect w = HD->winRect(); return SkPoint{w.left() + r.left() + r.width() * f, w.top() + r.centerY()}; };

  // ================================================================ the fader in the header
  {
    check(HD->trimRect(pad, lane("p:" + pan)).isEmpty(), "a lane without automation has no fader");
    set({{4, 0.4}, {10, 0.6}, {20, 0.5}});
    const SkRect r = HD->trimRect(pad, lane(key));
    check(r.width() > 60 && HD->trimNumber(pad, lane(key)).width() > 30, "a lane with automation has one, " + n2(r.width()) + " wide");
    shot("rest");
    size_t s0 = steps();
    SkPoint f = spot(r, 0.25f);
    pull(f.x(), f.y(), f.x() + 48, f.y());
    check(level() > 5 && steps() == s0 && about(dbAt(10, 0.6), level(), 0.1), "dragged: " + n2(level()) + " dB, heard at once, no undo step yet");
    const auto lv = A->liveValues.find(tid + "|" + key);
    check(lv != A->liveValues.end() && about(lv->second, song::ptsAt(pts(), A->playBeat(), -1), 0.005), "the value at the playhead goes with it");
    shot("fader-held");
    release(f.x() + 48, f.y());
    const double up = level();
    check(steps() == s0 + 1 && about(dbAt(4, 0.4), up, 0.1) && about(dbAt(20, 0.5), up, 0.1), "let go: one undo step, every dot by the same dB");
    move(700, 20);
    settle(0.3);
    shot("trimmed");
    A->undo();
    check(level() == 0 && about(at(10), 0.6, 0.001), "undo: the line and the fader are back");
    A->redo();
    check(about(level(), up, 0.001) && about(dbAt(10, 0.6), up, 0.1), "redo");
    click(f.x(), f.y(), 0, 1);
    app.pointer({PointerEvent::Down, f.x(), f.y(), 0, 2, 0});
    release(f.x(), f.y());
    check(level() == 0 && about(at(4), 0.4, 0.002) && about(at(10), 0.6, 0.002), "a double-click: back to 0");
    pull(f.x(), f.y(), f.x() + 3, f.y());
    release(f.x() + 3, f.y());
    drag(f.x(), f.y(), f.x() + 40, f.y(), kShift);
    check(level() > 0.1 && level() < 2, "Shift: fine (" + n2(level()) + ")");
    hand.trimSet(pad, lane(key), 0);
    frame();
  }
  // ================================================================ typed
  {
    const SkPoint n = spot(HD->trimNumber(pad, lane(key)));
    size_t s0 = steps();
    click(n.x(), n.y());
    check(ui::typingOver(HD), "a click on the number opens it");
    shot("typing");
    type("-3");
    check(!ui::typingOver(HD) && about(level(), -3, 0.001) && about(dbAt(10, 0.6), -3, 0.05) && steps() == s0 + 1, "-3 and Enter: 3 dB down, one undo step (" + n2(level()) + ")");
    click(n.x(), n.y());
    type("12", Key::Escape);
    check(about(level(), -3, 0.001), "Escape leaves it as it was");
    click(n.x(), n.y());
    type("+20 dB");
    check(about(level(), 20, 0.001) && about(at(10), 1, 0.001), "typing goes on past the fader's travel (20 dB): flat against the top");
    hand.trimSet(pad, lane(key), 0);
    frame();
    check(about(at(4), 0.4, 0.002) && about(at(10), 0.6, 0.002) && about(at(20), 0.5, 0.002), "back to 0: its form is back");
  }
  // ================================================================ the trim line
  {
    move(X(30), T(0));
    check(hand.trimHit(pad, lane(key), {X(30) - A->timeline()->winRect().left(), T(0) - A->timeline()->winRect().top()}).what == ui::LaneHand::TrimHit::Trail, "the trim line lies in the middle of the lane");
    shot("line-hover");
    size_t s0 = steps();
    set({{0, 0.4}, {60, 0.4}});
    s0 = steps();
    drag(X(30), T(0), X(30), T(-6));
    check(steps() == s0 + 1 && hand.trimAt(pid).dots.size() == 3 && level() == 0, "pulled down: a dot, one on each side, one undo step (" + std::to_string(hand.trimAt(pid).dots.size()) + ")");
    check(about(dbAt(30, 0.4), -6, 0.4) && about(at(1), 0.4, 0.002) && about(at(59), 0.4, 0.002), "6 dB down there, the ends stay (" + n2(dbAt(30, 0.4)) + ")");
    move(700, 20);
    settle(0.3);
    shot("bent");
    const SkPoint f = spot(HD->trimRect(pad, lane(key)), 0.25f);
    drag(f.x(), f.y(), f.x() + 30, f.y());
    check(level() > 1 && about(dbAt(59, 0.4), level(), 0.1) && about(dbAt(30, 0.4), level() - 6, 0.5), "the fader moves the bent line as a whole");
    shot("bent-trimmed");
    // edited by hand in between: the trim goes on from there
    const double was = level(), low = song::trimmed(0.4, was - 6, true);
    auto p = pts();
    p.back().v = 0.9;
    S->setPoints(pad, key, "", p, false, "test");
    A->autoChanged();
    hand.trimSet(pad, lane(key), was - 1);
    check(about(song::trimFor(0.9, pts().back().v, true), -1, 0.05) && about(at(30), song::trimmed(low, -1, true), 0.02), "a dot moved by hand stays where it was put, less 1 dB");
    // saved and opened again
    const auto line = pts();
    const auto tr = hand.trimAt(pid);
    std::string err;
    const std::string file = out + "/state/trim.421";
    check(S->saveCopy(file, err, false), "it saves " + err);
    song::Song R;
    check(R.open(file, err) && R.trims.count(pid) && about(R.trims[pid].level, tr.level, 0.001) && R.trims[pid].dots.size() == tr.dots.size() && about(R.trims[pid].dots[1].v, tr.dots[1].v, 0.001) && song::sameLine(R.pauto[pid], line),
          "opened again: the fader, the dots of the trim line and the automation " + err);
    // time put in before it
    const double d1 = tr.dots[1].b;
    S->editTime(0, 0, 8);
    A->edited(true);
    check(about(hand.trimAt(pid).dots[1].b, d1 + 8, 0.01) && about(S->trimOf(pid).level, tr.level, 0.001), "8 beats put in: the trim line moves along");
    hand.trimSet(pad, lane(key), 0);
    hand.trimStraight(pad, lane(key));
    check(hand.trimAt(pid).none(), "a straight line at 0: no trim left");
    A->undo(); A->undo(); A->undo();
    settle(0.1);
    // a dot goes with a right-click (away from the automation's own dot: that one comes first)
    hand.trimSet(pad, lane(key), 8);
    frame();
    move(X(d1), T(level() + hand.trimAt(pid).dots[1].v));
    click(X(d1), T(level() + hand.trimAt(pid).dots[1].v), 0, 1, 1);
    settle(0.1);
    check(hand.trimAt(pid).dots.empty(), "a right-click on the bent dot: the line is straight again (" + std::to_string(hand.trimAt(pid).dots.size()) + ")");
    // archived with its lane and back
    hand.trimSet(pad, lane(key), 4);
    check(S->keepTrim(pid) && S->trims.count(pid) == 0, "keep the trim: the line stays, the fader is at 0");
    A->edited(false);
    A->undo();
    check(about(level(), 4, 0.001), "undo brings the fader back");
    S->removeLane(pad, key, false);
    A->edited(false);
    check(S->trims.count(pid) == 0 && !S->value().get("pautoT").find(pid), "the lane deleted: its trim too");
    A->undo();
    settle(0.1);
    check(about(level(), 4, 0.001), "and back with it");
    hand.trimSet(pad, lane(key), 0);
  }
  // ================================================================ it does not get in the way
  {
    set({{8, 0.2}, {60, 0.2}});
    size_t s0 = steps();
    drag(X(20), T(0), X(30), T(0) - 2);
    check(hand.trimAt(pid).none() && at(25) > 0.45 && steps() == s0 + 1, "drawn sideways from the trim line: the pencil draws, no trim (" + n2(at(25)) + ")");
    set({{8, 0.2}, {60, 0.2}});
    click(X(30), T(0));
    check(hand.trimAt(pid).dots.size() == 3 && about(at(30), 0.2, 0.001), "a click on it: a dot, nothing sounds different yet");
    const double b = hand.trimAt(pid).dots[1].b;
    drag(X(b), T(0), X(b), T(4));
    check(hand.trimAt(pid).dots.size() == 3 && about(dbAt(30, 0.2), 4, 0.3), "and the dot can be pulled up later (" + n2(dbAt(30, 0.2)) + ")");
    hand.trimSet(pad, lane(key), 0);
    hand.trimStraight(pad, lane(key));
    frame();
  }
  // ================================================================ at the playhead
  {
    set({{0, 0.4}, {20, 0.6}, {60, 0.5}});
    A->locate(20);
    settle(0.2);
    A->view().x0 = 0;
    A->viewChanged();
    settle(0.2);
    move(X(20) + 12, Y(0.6));
    shot("playhead-hover");
    size_t s0 = steps();
    pull(X(20) + 12, Y(0.6), X(20) + 12, Y(0.75));
    check(about(at(20), 0.75, 0.02) && level() > 0.5 && about(dbAt(0, 0.4), level(), 0.1), "the grip beside the playhead: the line follows the hand, the fader too (" + n2(level()) + " dB)");
    shot("playhead-held");
    release(X(20) + 12, Y(0.75));
    check(steps() == s0 + 1, "one undo step");
    hand.trimSet(pad, lane(key), 0);
    set({{0, 0.3}, {60, 0.3}});
    drag(X(40), T(0), X(40), T(0) - 12, kAlt);
    check(level() != 0 && hand.trimAt(pid).dots.empty(), "Alt on the trim line: the whole line, no dot (" + n2(level()) + ")");
    hand.trimSet(pad, lane(key), 0);
  }
  // ================================================================ another knob: percent of its travel
  {
    const std::string pk = "p:" + pan;
    std::vector<Pt> p(2);
    p[0].b = 0; p[0].v = 0.3; p[1].b = 40; p[1].v = 0.7;
    S->setPoints(pad, pk, "", p, false, "test");
    A->autoChanged();
    settle(0.1);
    const SkPoint n = spot(HD->trimNumber(pad, lane(pk)));
    click(n.x(), n.y());
    type("-10");
    check(about(hand.trimAt(pan).level, -0.1, 1e-6) && about(S->pauto[pan][0].v, 0.2, 0.001) && about(S->pauto[pan][1].v, 0.6, 0.001), "a pan lane: -10 % typed");
    settle(0.2);
    shot("both");
  }
  // ================================================================ low lanes, a flat top, silence
  {
    for (float h : {36.f, 26.f}) {
      view(h);
      const SkRect r = HD->trimRect(pad, lane(key));
      check(h < 30 ? r.isEmpty() : r.bottom() <= A->laneTop(pad, lane(key)) - A->view().y0 + h + 0.5f, "a lane " + std::to_string((int)h) + " high: " + (r.isEmpty() ? "no fader" : "the fader fits"));
      shot("low-" + std::to_string((int)h));
    }
    view(80);
  }
  // ================================================================ dials, sliders, number fields
  {
    auto box = std::make_unique<ui::Box>();
    box->width(420).height(200);
    ui::Box* B = box.get();
    auto dial = std::make_unique<ui::Dial>("Cutoff", 30);
    ui::Dial* D = dial.get();
    D->format = [](float v) { char t[24]; std::snprintf(t, sizeof t, "%.0f Hz", 20 * std::pow(1000, v)); return std::string(t); };
    D->defaultValue = 0.5f;
    D->setValue(0.5f);
    D->refresh();
    auto sl = std::make_unique<ui::Slider>(160);
    ui::Slider* L = sl.get();
    L->setLook(ui::Slider::Text, "Amount");
    L->setValue(0.2f);
    auto nf = std::make_unique<ui::NumberField>(4, 0, 100, "ms");
    ui::NumberField* N = nf.get();
    int changed = 0;
    D->onChange = [&](float) { ++changed; };
    B->addChild(std::move(dial));
    B->addChild(std::move(sl));
    B->addChild(std::move(nf));
    ui::Window* win = A->window();
    win->openLayer(std::move(box), {500, 300}, false, false);
    settle(0.3);
    shot("controls");
    auto mid = [](ui::View* v, const SkRect& r) { const SkRect w = v->winRect(); return SkPoint{w.left() + r.centerX(), w.top() + r.centerY()}; };
    SkPoint p = mid(D, D->numberRect());
    click(p.x(), p.y());
    check(ui::typingOver(D), "a dial: a click on its number opens it");
    shot("dial-typing");
    type("1k");
    check(about(D->value(), std::log(50) / std::log(1000), 0.003) && changed > 0, "1k typed: " + D->read());
    drag(p.x(), p.y(), p.x(), p.y() - 30);
    check(!ui::typingOver(D) && D->value() > 0.62f, "a drag that begins on the number turns it");
    const SkRect dw = D->winRect();
    click(dw.centerX(), dw.top() + 14, kPrimary);
    check(ui::typingOver(D), "Cmd- or Ctrl-click on the dial itself opens it too");
    type("", Key::Escape);
    press(dw.centerX(), dw.top() + 14);
    release(dw.centerX(), dw.top() + 14);
    press(dw.centerX(), dw.top() + 14, 0, 2);
    release(dw.centerX(), dw.top() + 14);
    check(about(D->value(), 0.5, 0.001), "a double-click on the dial: its default");
    p = mid(L, L->numberRect());
    click(p.x(), p.y());
    check(ui::typingOver(L), "a slider: a click on its number opens it");
    type("65");
    check(about(L->value(), 0.65, 0.003), "65 typed: " + n2(L->value()));
    const SkRect lw = L->winRect();
    drag(lw.left() + 60, lw.centerY(), lw.left() + 30, lw.centerY());
    check(!ui::typingOver(L) && L->value() < 0.3f, "elsewhere the slider moves as before");
    const SkRect nw = N->winRect();
    click(nw.centerX(), nw.centerY());
    check(N->editing(), "a number field: a click opens it");
    type("37.5");
    check(about(N->value(), 37.5, 0.001), "37.5 typed");
    drag(nw.centerX(), nw.centerY(), nw.centerX(), nw.centerY() - 20);
    check(!N->editing() && N->value() > 37.5, "a drag turns it");
    win->closeLayer(B);
  }
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
