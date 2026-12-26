// Fortuan Native: the Mixer button's right-click window, as in the old app: the master's fader and meters, its highest
// level, "Where it clipped" and Reset. Also "Go to bar" (a click on the BAR box).
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/mini_mixer.h"
#include "arrange/draw_util.h"
#include "arrange/frame_bars.h"
#include "core/ui/materials.h"
#include "mixer/mixer.h"

namespace fn::ui {

// dB on the fader's travel and back (the old app's taper: 0 dB at 82 %)
namespace {
constexpr float kTaper[8][2] = {{0, -60}, {.05f, -52}, {.15f, -40}, {.29f, -24}, {.45f, -12}, {.63f, -6}, {.82f, 0}, {1, 6}};
}
float masterPos(double db) {
  if (db <= -60) return 0;
  for (int i = 1; i < 8; ++i)
    if (db <= kTaper[i][1]) return kTaper[i - 1][0] + float(db - kTaper[i - 1][1]) / (kTaper[i][1] - kTaper[i - 1][1]) * (kTaper[i][0] - kTaper[i - 1][0]);
  return 1;
}
double masterDbAt(float n) {
  if (n <= 0.001f) return -60;
  for (int i = 1; i < 8; ++i)
    if (n <= kTaper[i][0]) {
      const double db = kTaper[i - 1][1] + double(n - kTaper[i - 1][0]) / (kTaper[i][0] - kTaper[i - 1][0]) * (kTaper[i][1] - kTaper[i - 1][1]);
      return std::round(db * 10) / 10;
    }
  return 6;
}

namespace {
constexpr float kFadH = 180;

std::string masterText(double db) {
  if (db <= -60) return "-∞ dB";
  char t[24];
  std::snprintf(t, sizeof t, "%s%.1f dB", db > 0.04 ? "+" : "", std::fabs(db) < 0.05 ? 0.0 : db);
  return t;
}

class MasterFader : public View {
 public:
  explicit MasterFader(ArrangeScreen* s) : fS(s) { width(32).height(kFadH); outset = 6; }
  std::function<void()> moved;
  std::string describe() const override { return "Master volume"; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const float h = bounds().height(), y = h - masterPos(db()) * h;
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(wellBody(0x73000000));
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(6, 0, 20, h), ctlCorner(3), ctlCorner(3)), p);
    p.setColor(accentBody(SkColorSetA(x.th.accent, 70)));
    c->drawRect(SkRect::MakeLTRB(6, y, 26, h), p);
    p.setColor(x.th.flat ? x.th.mut : 0x80ffffff);
    for (double d : {0.0, -6.0, -12.0, -24.0, -48.0}) {
      const float ty = h - masterPos(d) * h;
      c->drawRect(SkRect::MakeXYWH(1, ty, 4, 1), p);
      c->drawRect(SkRect::MakeXYWH(27, ty, 4, 1), p);
    }
    p.setColor(x.th.flat ? x.th.ink : 0xffcfd3db);
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(2, y - 5, 28, 10), ctlCorner(3), ctlCorner(3)), p);
    p.setColor(wellBody(0xff14161a));
    c->drawRect(SkRect::MakeXYWH(4, y - 0.5f, 24, 1), p);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (!fS->song()) return true;
    if (e.kind == PointerEvent::Down && e.button == 0) {
      if (e.clicks >= 2) { set(0, true); return true; }
      fDrag = true;
      fY0 = p.y();
      fN0 = masterPos(db());
      return true;
    }
    if (!fDrag) return e.kind == PointerEvent::Down;
    if (e.kind == PointerEvent::Move || e.kind == PointerEvent::Up) {
      const bool up = e.kind == PointerEvent::Up;
      if (up) fDrag = false;
      const float n = fN0 + (fY0 - p.y()) / kFadH * ((e.mods & kShift) ? 0.2f : 1.f);
      if (up && std::fabs(p.y() - fY0) < 0.5f) return true;  // a click moves nothing
      set(masterDbAt(std::clamp(n, 0.f, 1.f)), up);
      return true;
    }
    return false;
  }
  bool scroll(const ScrollEvent& e, SkPoint) override { fS->nudgeMaster(e.dy); if (moved) moved(); return true; }

 private:
  double db() const { return fS->song() ? fS->song()->masterDb : 0; }
  void set(double d, bool commit) { fS->setMaster(d, commit); if (moved) moved(); invalidate(); }
  ArrangeScreen* fS;
  bool fDrag = false;
  float fY0 = 0, fN0 = 0;
};
}  // namespace

class MasterPop : public Box {
 public:
  MasterPop(ArrangeScreen* s, std::shared_ptr<MasterPop*> cell) : Box(Box::Panel2, 8, true), fS(s), fCell(std::move(cell)) {
    padding(10).gap(6).alignItems(1);
    width(132);
    outset = 12;
    fPeak = add<Label>("–", 2, Label::Ink, 600);
    View* r = add<View>();
    r->row().gap(6);
    fL = r->add<MeterView>(MeterView::Bar, 10.f, kFadH);
    fFader = r->add<MasterFader>(s);
    fFader->tip = "Master volume (drag, scroll, double-click for 0 dB)";
    fFader->moved = [this] { refresh(); };
    fR = r->add<MeterView>(MeterView::Bar, 10.f, kFadH);
    fValue = add<Label>("", 2, Label::Ink, 600);
    auto* w = add<Button>("Where it clipped", [this] {
      auto run = fS->runCmd;
      window()->closeLayer(this);
      if (run) run("mix.whereClipped");
    });
    w->tip = "Show where the mix clipped while it played";
    add<Button>("Reset", [this] { fS->masterPeak = 0; refresh(); })->tip = "Reset the highest level";
    fBar = add<Button>("Button on the bar", [this] {  // as in the metronome's window: this one took the button's right-click
      std::vector<MenuItem> m;
      fS->addControlItems(m, "transport.mixer");
      const SkRect at = fBar->winRect();
      openMenu(*window(), std::move(m), {at.left(), at.bottom() + 2});
    })->drop();
    fBar->tip = "Change the Mixer button's picture, move it, hide it or customise it";
    refresh();
  }
  ~MasterPop() override { *fCell = nullptr; }
  std::string describe() const override { return "Master volume window"; }
  void level(float l, float r) {
    auto pos = [](float v) { return v <= 0.001f ? 0.f : masterPos(20 * std::log10(v)); };
    fL->setLevel(pos(l));
    fR->setLevel(pos(r));
    refresh();
  }
  void refresh() {
    const float pk = fS->masterPeak;
    const std::string p = pk <= 0.001f ? "–" : masterText(20 * std::log10(pk));
    if (p != fPeak->text()) { fPeak->setText(p); fPeak->setColor(flatLook() ? (pk > 1 ? pageTheme().rec : pageTheme().lab) : pk > 1 ? 0xffff6b6b : 0xffcfd3db); }
    const std::string v = masterText(fS->song() ? fS->song()->masterDb : 0);
    if (v != fValue->text()) { fValue->setText(v); fFader->invalidate(); }
  }

 private:
  ArrangeScreen* fS;
  std::shared_ptr<MasterPop*> fCell;
  Label *fPeak, *fValue;
  MeterView *fL, *fR;
  MasterFader* fFader;
  Button* fBar;
};

void ArrangeScreen::toggleMasterPop() {
  Window* w = window();
  if (!w || !fSong) return;
  if (*fMasterPop) { w->closeLayer(*fMasterPop); return; }
  if (fMini) fMini->drop();
  auto v = std::make_unique<MasterPop>(this, fMasterPop);
  *fMasterPop = v.get();
  const SkRect r = fMixerBtn->winRect();
  w->openLayer(std::move(v), {r.right() - 132, r.top() - 350});
}

void ArrangeScreen::masterMeter(float l, float r) {
  masterPeak = std::max({masterPeak, l, r});
  const bool over = std::max(l, r) > 0.9943f;  // -0.05 dB
  if (over && !extraState.over) ++extraState.clips;
  extraState.over = over;
  if (*fMasterPop) (*fMasterPop)->level(l, r);
}

void ArrangeScreen::refreshMaster() { if (*fMasterPop) (*fMasterPop)->refresh(); }

// the master's level: heard at once; `commit` writes one step into the history
void ArrangeScreen::setMaster(double db, bool commit) {
  if (!fSong) return;
  db = std::clamp(db, -60.0, 6.0);
  if (!fMasterMoving) { fMasterFrom = fSong->masterDb; fMasterMoving = true; }
  mixerFader(-1, faderPos(db <= -60 ? 0 : song::masterGainAt(db)));
  const double heard = db + (fMixer && fMixer->guardOn() ? fMixer->guardDb() : 0);
  if (fMixer) fMixer->live("@master", "gain", db <= -60 ? 0 : song::masterGainAt(heard));
  fSong->masterDb = db;
  if (commit) {
    fMasterMoving = false;
    fSong->masterDb = fMasterFrom;  // the moves changed the typed copy only; the step starts from where they began
    if (db != fMasterFrom) {
      fSong->label("Master level");
      fSong->setMasterDb(db);
      if (fMixer) fMixer->commit(false);
      edited(false);
    }
    mixerFaderDone();
  }
  fHeaders->invalidate();
  if (*fMasterPop) (*fMasterPop)->refresh();
}

// the wheel on the Mixer button or the fader: one undo step per turn, written a moment after the last notch
void ArrangeScreen::nudgeMaster(float dy) {
  if (!fSong) return;
  const float n = std::clamp(masterPos(fSong->masterDb) + dy * 0.002f, 0.f, 1.f);
  double db = masterDbAt(n);
  if (std::fabs(db - fSong->masterDb) < 0.05 && dy != 0) db = fSong->masterDb + (dy > 0 ? 0.1 : -0.1);
  setMaster(db, false);
  if (fMixerBtn) fMixerBtn->wakeAt(window()->now() + 0.35);
  fMasterAt = window()->now() + 0.35;
}

void ArrangeScreen::settleMaster() {
  if (!fMasterMoving || !fSong || !window()) return;
  if (window()->now() < fMasterAt - 0.01) { fMixerBtn->wakeAt(fMasterAt); return; }  // more notches came: wait for the last
  setMaster(fSong->masterDb, true);
}

// "33" or "33.2" (also "33 2" and "33:2"): a bar and a beat of it
bool ArrangeScreen::goToBar(const std::string& text) {
  double v[2] = {0, 1};
  int n = 0;
  size_t i = 0;
  while (i < text.size() && n < 2) {
    if (text[i] < '0' || text[i] > '9') { ++i; continue; }
    double d = 0;
    while (i < text.size() && text[i] >= '0' && text[i] <= '9') d = d * 10 + (text[i++] - '0');
    v[n++] = d;
  }
  if (n == 0 || v[0] < 1 || v[0] > 99999) return false;
  if (fSong && !fSong->sigs.flat()) {  // the bar and the beat of its own time signature
    const double b0 = fSong->sigs.barStart((int)v[0] - 1);
    const song::SigMap::Pos q = fSong->sigs.pos(b0 + 1e-6);
    locate(b0 + std::clamp(v[1] - 1, 0.0, double(q.sig->n - 1)) * 4.0 / q.sig->d);
    return true;
  }
  locate((v[0] - 1) * 4 + std::clamp(v[1] - 1, 0.0, 3.0));
  return true;
}

}  // namespace fn::ui
