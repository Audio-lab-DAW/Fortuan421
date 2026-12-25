// Fortuan Native: Tips, the stage (see stage.h).
#include "tips/stage.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/ui/theme.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/core/SkSurface.h"
#include "mixer/mixer.h"
#include "pianoroll/piano_roll.h"
#include "song/engine.h"
#include "song/song.h"
#include "arrange/auto_editor.h"
#include "arrange/live_stage.h"
#include "tips/demo_song.h"
#include "yoga/Yoga.h"

namespace fn::tips {

using ui::Ctx;

// ============================================================================================ the steps

Act& Act::to(At p, double secs) { steps.push_back({Step::To, std::move(p), {}, secs}); return *this; }
Act& Act::hold(uint32_t mods) { steps.push_back({Step::Mods, {}, {}, 0.35, mods}); return *this; }
Act& Act::down(int clicks, int button) { steps.push_back({Step::Down, {}, {}, 0.18, 0, Key::Unknown, clicks, button}); return *this; }
Act& Act::up() { steps.push_back({Step::Up, {}, {}, 0.3}); return *this; }
Act& Act::key(Key k, uint32_t mods, Do run) { steps.push_back({Step::Press, {}, std::move(run), 0.6, mods, k}); return *this; }
Act& Act::keep(Key k, uint32_t mods, Do run) { steps.push_back({Step::Keep, {}, std::move(run), 0.4, mods, k}); return *this; }
Act& Act::let(Do run) { steps.push_back({Step::Let, {}, std::move(run), 0.35}); return *this; }
Act& Act::wait(double secs) { steps.push_back({Step::Wait, {}, {}, secs}); return *this; }
Act& Act::run(Do f) { steps.push_back({Step::Run, {}, std::move(f)}); return *this; }

const Tip* find(const std::string& id) {
  for (const Tip& t : all()) if (id == t.id) return &t;
  return nullptr;
}

// ============================================================================================ the window inside

namespace {
// The inner window's computer: it draws when the Tips window asks, and nothing in it reaches the clipboard, files or the screen
struct QuietHost : Host {
  Host* outer = nullptr;
  bool due = true;
  std::string clip;
  void requestFrame() override { due = true; }
  void setClipboardText(const std::string& t) override { clip = t; }
  std::string clipboardText() override { return clip; }
  void openFileDialog(std::function<void(std::vector<std::string>)>) override {}
  void saveFileDialog(const std::string&, std::function<void(std::string)>) override {}
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return outer->settingsDir(); }
  sk_sp<SkFontMgr> fontMgr() override { return outer->fontMgr(); }
  std::string backendName() override { return outer->backendName(); }
  double displayHz() override { return outer->displayHz(); }
};
constexpr float kTabs = 30;      // the song tabs' row is there but not shown: it has nothing to do with any tip
constexpr double kRest = 1.5;    // the result stays this long before it starts again
constexpr double kStart = 0.6;   // and the hand waits this long before it moves
float ease(double k) { k = std::clamp(k, 0.0, 1.0); return float(k * k * (3 - 2 * k)); }
}  // namespace

struct Stage::Inner {
  QuietHost host;
  ui::Window win;
  Inner(Host& h, const TextKit& t) : win((host.outer = &h, host), t) {}
};

Stage::Stage() { outset = 1; }
Stage::~Stage() = default;

void Stage::build() {
  if (fIn || !window()) return;
  fIn = std::make_unique<Inner>(window()->host(), window()->text());
  fIn->win.tipsOn = false;
  auto root = std::make_unique<ui::View>();
  fScr = root->add<Screen>(song::makeSimEngine());
  fIn->win.setRoot(std::move(root));
  fIn->win.setTheme(window()->theme().id);
  YGNodeStyleSetPosition(fScr->clipBar()->node(), YGEdgeBottom, -80);  // the clip's bar would cover the lower tracks: below the picture
  fScr->openSong(demoSong());
  fillDemo(*fScr->song());
  fScr->edited(true);
}

void Stage::themeChanged() {
  if (fIn) fIn->win.setTheme(window()->theme().id);
  invalidate();
}

void Stage::show(const Tip* t) {
  build();
  fTip = t;
  fRounds = 0;
  fProved = false;
  if (!fIn || !t) return;
  reset();
  animate();
}

// The song, the view and every tool as the tip wants to find them
void Stage::reset() {
  if (fDown) send(PointerEvent::Up);
  fKeyNow = fKept = Key::Unknown;
  fKeptMods = 0;
  setMods(0);
  song::Song* S = fScr->song();
  if (fScr->autoEd) fScr->autoEd->finish(false);
  if (fScr->pianoRoll()->isOpen()) fScr->pianoRoll()->close();
  if (!fScr->mixer()->hidden()) fScr->toggleMixer();
  if (fScr->mapping() >= 0) fScr->mapPartHand(-1, -1);
  fScr->setFill(false);
  if (fScr->livePlay().on()) fScr->livePlay().setOn(false, 0);
  if (fScr->playing()) fScr->stop();
  if (ui::LiveStage* w = ui::stageOf(fScr)) w->close();
  for (ui::View* l : fIn->win.layers()) fIn->win.closeLayer(l);  // a window or menu the tip opened
  fScr->onSongChanged = fScr->onSelection = nullptr;  // the groove tip's window listened, it is gone now
  while (S && S->history().undoSteps().size() > demoSteps()) fScr->undo();
  fScr->pianoRoll()->setKey(0, "chromatic");
  fScr->setSectionRow(false);
  fScr->locate(0);
  fScr->zoomKey = false;
  fScr->chop = {};
  fScr->chopN = 0;
  fScr->setTool(Screen::Tool::Pointer);
  fScr->setMoreTools({});
  fScr->select({}, false);
  fScr->setRange({});
  fScr->setTrackSel({});  // several tracks from the tip before: a fader would move them all
  fScr->selectTrack(0);
  ui::ArrView& v = fScr->view();
  v.x0 = 0;
  v.y0 = 0;
  v.ppb = 16;
  fScr->setTrackScale(1);
  lay(window()->now());
  if (fTip->set) fTip->set(*fScr);
  fScr->viewChanged();
  lay(window()->now());
  fAct = Act();
  fTip->act(fAct);
  fStep = 0;
  fStepAt = window()->now() + kStart;
  fHand = {fTip->size.width() * 0.62f, fTip->size.height() * 0.8f};
  fFresh = true;
  if (onKeys) onKeys();
}

void Stage::lay(double now) {
  const float k = pixelScale() * bounds().width() / std::max(1.f, fTip->size.width());
  fIn->win.prepare(std::max(1, (int)std::lround(fTip->size.width() * k)), std::max(1, (int)std::lround((fTip->size.height() + kTabs) * k)), k, now);
}

void Stage::setMods(uint32_t m) {
  if (m == fMods) return;
  fMods = m;
  if (fIn) fIn->win.modifiers(m);
  if (onKeys) onKeys();
}

void Stage::send(PointerEvent::Kind k, int clicks) {
  PointerEvent e;
  e.kind = k;
  e.x = fHand.x();
  e.y = fHand.y();
  e.mods = fMods;
  e.clicks = clicks;
  e.button = fButton;
  if (k == PointerEvent::Down) fDown = true;
  if (k == PointerEvent::Up) fDown = false;
  fIn->win.pointer(e);
  if (k == PointerEvent::Up) fButton = 0;
}

void Stage::advance(double now) {
  while (now >= fStepAt) {
    if (fStep >= fAct.steps.size()) {  // the end: the result stands for a moment, then all over again
      if (now < fStepAt + kRest) return;
      ++fRounds;
      fProved = !fTip->proof || fTip->proof(*fScr);
      reset();
      return;
    }
    const Act::Step& s = fAct.steps[fStep];
    const bool first = std::exchange(fFresh, false);
    const double in = now - fStepAt;
    switch (s.kind) {
      case Act::Step::To: {
        if (first) { fFrom = fHand; fGoal = s.at(*fScr); }
        const float k = ease(in / std::max(0.01, s.secs));
        const SkPoint p = {fFrom.x() + (fGoal.x() - fFrom.x()) * k, fFrom.y() + (fGoal.y() - fFrom.y()) * k};
        if (p != fHand || first) { fHand = p; send(PointerEvent::Move); }
        break;
      }
      case Act::Step::Mods: if (first) setMods(s.mods); break;
      case Act::Step::Down: if (first) { fDownAt = now; fButton = s.button; send(PointerEvent::Down, s.clicks); } break;
      case Act::Step::Up: if (first) { fUpAt = now; send(PointerEvent::Up); } break;
      case Act::Step::Press:
        if (first) { fKeyNow = s.k; fKeyAt = now; setMods(s.mods); if (s.run) s.run(*fScr); if (onKeys) onKeys(); }
        if (in >= s.secs) { fKeyNow = Key::Unknown; setMods(fKeptMods); if (onKeys) onKeys(); }
        break;
      case Act::Step::Keep:
        if (first) { fKept = s.k; fKeptMods = s.mods; fKeyAt = now; setMods(s.mods); if (s.run) s.run(*fScr); if (onKeys) onKeys(); }
        break;
      case Act::Step::Let:
        if (first) { if (s.run) s.run(*fScr); fKept = Key::Unknown; fKeptMods = 0; setMods(0); if (onKeys) onKeys(); }
        break;
      case Act::Step::Run: if (first) s.run(*fScr); break;
      case Act::Step::Wait: break;
    }
    if (in < s.secs) return;
    fStepAt += s.secs;
    ++fStep;
    fFresh = true;
  }
}

bool Stage::tick(double now) {
  if (!fIn || !fTip || bounds().width() < 2) return fTip != nullptr;
  if (!window()->beat(now)) return true;
  const SkPoint was = fHand;
  const size_t step = fStep;
  advance(now);
  lay(now);
  // the hand and its ring are drawn over the picture: they move without anything of the app being painted again
  if (fIn->host.due || was != fHand || step != fStep || now - fDownAt < 0.5 || now - fUpAt < 0.5) invalidate();
  return true;
}

// ============================================================================================ the picture

namespace {
SkPaint filled(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint lined(SkColor c, float w) {
  SkPaint p = filled(c);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  p.setStrokeJoin(SkPaint::kRound_Join);
  p.setStrokeCap(SkPaint::kRound_Cap);
  return p;
}

// the pointer as the computer shows it: the app's own shapes, else the usual ones
void drawPointer(SkCanvas* c, Cursor shape, SkPoint at, float k, float pixels) {
  c->save();
  c->translate(at.x(), at.y());
  c->scale(k, k);
  std::vector<uint32_t> px;
  int side = 0;
  float hx = 0, hy = 0;
  if (cursorPicture(shape, k * pixels, px, side, hx, hy)) {
    SkPixmap pm(SkImageInfo::Make(side, side, kRGBA_8888_SkColorType, kPremul_SkAlphaType), px.data(), (size_t)side * 4);
    c->drawImageRect(SkImages::RasterFromPixmapCopy(pm), SkRect::MakeXYWH(-hx, -hy, 24, 24), SkSamplingOptions(SkFilterMode::kLinear));
    c->restore();
    return;
  }
  auto both = [&](const SkPath& p, float w) { c->drawPath(p, lined(SK_ColorWHITE, w + 2.4f)); c->drawPath(p, lined(SK_ColorBLACK, w)); };
  if (shape == Cursor::SizeH || shape == Cursor::SizeV) {
    if (shape == Cursor::SizeV) c->rotate(90);
    SkPathBuilder b;
    b.moveTo(-9, 0).lineTo(9, 0).moveTo(-5.5f, -3.5f).lineTo(-9, 0).lineTo(-5.5f, 3.5f).moveTo(5.5f, -3.5f).lineTo(9, 0).lineTo(5.5f, 3.5f);
    both(b.detach(), 1.8f);
  } else if (shape == Cursor::Text) {
    SkPathBuilder b;
    b.moveTo(0, -8).lineTo(0, 8).moveTo(-3, -9).lineTo(0, -8).lineTo(3, -9).moveTo(-3, 9).lineTo(0, 8).lineTo(3, 9);
    both(b.detach(), 1.4f);
  } else if (shape == Cursor::Cross) {
    SkPathBuilder b;
    b.moveTo(-8, 0).lineTo(8, 0).moveTo(0, -8).lineTo(0, 8);
    both(b.detach(), 1.4f);
  } else {
    SkPathBuilder b;
    b.moveTo(0, 0).lineTo(0, 16.5f).lineTo(3.9f, 12.8f).lineTo(6.6f, 18.8f).lineTo(9.3f, 17.6f).lineTo(6.7f, 11.8f).lineTo(12, 11.6f).close();
    const SkPath p = b.detach();
    c->drawPath(p, lined(SK_ColorWHITE, 2.2f));
    c->drawPath(p, filled(SK_ColorBLACK));
  }
  c->restore();
}
}  // namespace

void Stage::paint(SkCanvas* c, const Ctx& x) {
  const SkRect r = bounds();
  if (!fIn || !fTip) { c->drawRect(r, filled(x.th.bg)); return; }
  const float in = pixelScale(), k = r.width() / fTip->size.width(), px = in * k;
  c->save();
  c->clipRRect(SkRRect::MakeRectXY(r, ui::ctlCorner(6), ui::ctlCorner(6)), true);
  c->save();
  c->translate(0, -std::round(kTabs * px) / in);
  c->scale(1 / in, 1 / in);  // the inner window draws in device pixels
  fIn->host.due = false;
  fIn->win.draw(c, std::max(1, (int)std::lround(fTip->size.width() * px)), std::max(1, (int)std::lround((fTip->size.height() + kTabs) * px)), px, fIn->win.now());
  c->restore();
  // the press: a ring that opens once, and stays small while the button is held
  const SkPoint h{fHand.x() * k, (fHand.y() - kTabs) * k};
  const SkColor ring = x.th.accent;
  if (fDown) c->drawCircle(h, 11, lined(SkColorSetA(ring, 230), 2.5f));
  const float since = float(x.now - fUpAt);
  if (!fDown && since >= 0 && since < 0.35f) c->drawCircle(h, 11 + 16 * since / 0.35f, lined(SkColorSetA(ring, U8CPU(230 * (1 - since / 0.35f))), 2));
  drawPointer(c, fIn->win.cursorNow(), h, 1.15f, in);
  c->restore();
}

}  // namespace fn::tips
