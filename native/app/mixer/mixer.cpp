// Fortuan Native (task NUI stage 8): the Mixer (see mixer.h).
#include "core/ui/type_value.h"
#include "core/ui/glass_windows.h"
#include "core/ui/win_tab.h"
#include "mixer/blind.h"
#include "mixer/mixer.h"
#include "mixer/cables.h"
#include "devices/catalog.h"
#include "mixer/fader_looks.h"
#include "mixer/focus.h"
#include "mixer/stage.h"
#include "mixer/mixer_look.h"
#include "mixer/strip_draw.h"
#include "core/safe_text.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

#include "arrange/arrange.h"
#include "arrange/frame_bars.h"
#include "core/ui/materials.h"
#include "devices/pictures.h"
#include "devices/song_link.h"
#include "edits.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkPictureRecorder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "yoga/Yoga.h"

namespace fn::ui {
using namespace strip;

// ============================================================================================ the effect tables

namespace {
constexpr int kEq = MixerOpts::kEq;  // MixerOpts::pic: the EQ curve
struct FxCat { const char* name; std::vector<const char*> types; };
struct FxDef { const char* type; const char* name; const char* shortName; std::vector<std::pair<const char*, double>> p; };
#include "mixer/fx_table.inc"

constexpr float kRedRange = 24;  // dB of gain reduction that fill the bar
constexpr float kIconMinName = 56;  // a narrower channel keeps the room for its name
constexpr float kStripTop = 15, kBoxUp = 5;  // room above the strips, and how far a group's outline stands over them
constexpr float kEdge = 5;
float kRadius() { return WinTab::corner(); }  // the floating Mixer's corner radius, edge padding
float edgeY() { return WinTab::lift(); }           // the window's upper line: the title is set into it
float tabH() { return WinTab::kH + 3; }            // the room above the channels
constexpr float kMasterGap = 6, kRowEnd = 8;  // room on both sides of the Master, and after the last strip of the scrolling row


const Icon kSpeaker{16, {{"M2 6h2.6L8.4 3v10L4.6 10H2z", 0}, {"M10.6 5.8a3.2 3.2 0 0 1 0 4.4M12.6 3.9a6 6 0 0 1 0 8.2", 1.4f}}};

// the strips area: a row that scrolls sideways (wheel or trackpad), the Master stays outside it. Behind the strips it
// draws the groups: a thin outline around a group and its channels (the group's own channel says its name). A group inside a group has a thin line of its own over its channels.
// The channels of a group have no edge of their own to drag: the outline's right edge resizes them all together.
class StripsArea : public View {
 public:
  explicit StripsArea(MixerPanel* p) : fP(p) { row(); grow(); clips = true; scrolls = 1; outset = 0; }
  void laidOut() override {  // another view: the selected channel is in sight in it
    const int t = fP->takeShown();
    if (t < 0 || t >= (int)fP->strips().size() || fP->strips()[(size_t)t]->hidden()) return;
    if (fP->focusView()) {
      fP->rowInSight(t);
      return;
    }
    auto left = [](View& v) { return YGNodeLayoutGetLeft(v.node()); };
    auto right = [](View& v) { return YGNodeLayoutGetLeft(v.node()) + YGNodeLayoutGetWidth(v.node()); };
    View& s = *fP->strips()[(size_t)t];
    float end = 0;
    for (auto& k : children()) if (!k->hidden()) end = std::max(end, right(*k) + kRowEnd);
    const float room = frame().width(), x = std::max(std::min(scrollOff.x(), room - right(s) - 8), 8 - left(s));
    scrollOff.fX = std::clamp(x, std::min(0.f, room - end), 0.f);
  }
  bool hitSelf(SkPoint) const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint) override {
    float d = std::fabs(e.dx) > std::fabs(e.dy) ? e.dx : e.dy;
    if (fP->focusView()) {
      const float was = scrollOff.y();
      scrollOff.fY += e.dy;
      fP->clampScroll();
      if (scrollOff.y() != was) invalidate();
      return true;
    }
    float content = kRowEnd;
    for (auto& k : children()) if (!k->hidden()) content = std::max(content, k->frame().right() + kRowEnd);
    float minX = std::min(0.f, frame().width() - content);
    float nx = std::clamp(scrollOff.x() + d, minX, 0.f);
    if (nx != scrollOff.x()) { scrollOff.fX = nx; invalidate(); if (fP->opts.cables) fP->cableLane()->invalidate(); }
    return true;
  }
  Cursor cursorAt(SkPoint p, uint32_t) const override { return fDrag >= 0 || edgeAt(p) >= 0 ? Cursor::SizeH : Cursor::None; }
  std::string hintAt(SkPoint p) const override { return edgeAt(p) >= 0 ? "Group width · Drag: all its channels together · Double-click: normal" : ""; }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) {
      const int g = e.button == 0 ? edgeAt(p) : -1;
      if (g < 0) return false;
      if (e.clicks >= 2) { fP->resetGroupWidth(g); return true; }
      fDrag = g;
      fX0 = p.x();
      fP->startGroupWidth(g);
      invalidate();
      return true;
    }
    if (fDrag >= 0) {
      if (e.kind == PointerEvent::Move) fP->dragGroupWidth(p.x() - fX0);
      else { fDrag = -1; fP->endGroupWidth(); invalidate(); }
      return true;
    }
    light(edgeAt(p));
    return false;
  }
  void hoverChanged() override { if (!hovered()) light(-1); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkColor ground = pageC(kSlate);
    if (!fP->glassOn()) c->drawRect(bounds(), fillP(ground));
    song::Song* S = fP->song();
    const auto& st = fP->strips();
    if (!S || st.empty()) return;
    c->save();
    c->clipRect(bounds());  // `clips` is for the strips: a group that goes on under the Master ends here too
    c->translate(scrollOff.x(), scrollOff.y());
    const SkRect vis = bounds().makeOffset(-scrollOff.x(), -scrollOff.y());
    const auto& runs = fP->groupRuns();
    for (size_t k = 0; k < runs.size(); ++k) {
      const MixerPanel::GroupRun& R = runs[k];
      const SkRect r = fP->groupBox((int)k);
      if (r.isEmpty() || R.group >= (int)S->tracks.size() || !SkRect::Intersects(r, vis)) continue;
      const song::Track& g = S->tracks[R.group];
      c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), corner(8, kBoxR), corner(8, kBoxR)), strokeP(mix(shownCol(g.color), ground, 0.48f), 1));
      for (int i = R.first; i <= R.last; ++i) {  // a group inside the group: a thin line of its own over its channels
        const song::Track& t = S->tracks[i];
        if (t.kind != "group" || st[i]->hidden() || i == R.group) continue;
        int v = i;
        for (int j = i + 1; j <= R.last && S->tracks[j].depth > t.depth; ++j) if (!st[j]->hidden()) v = j;
        const SkRect s = st[i]->frame();
        if (v > i) c->drawRect(SkRect::MakeLTRB(s.left() + 4, s.top() - 3, st[v]->frame().right() - 4, s.top() - 2), fillP(mix(shownCol(t.color), ground, 0.6f)));
      }
      if ((int)k == fLit || (int)k == fDrag)  // the edge that resizes the group
        c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(r.right() - 1.5f, r.top() + 8, r.right() + 1.5f, r.bottom() - 8), 1.5f, 1.5f),
                     fillP(withAlpha(x.th.accent, (int)k == fDrag ? 1.f : 0.7f)));
    }
    if (MixerStrip* m = fP->master(); m && m->parent() == this && !fP->focusView()) fP->paintMasterBox(c, m->frame());  // not kept in view: it scrolls with the row
    c->restore();
  }
  // A light shadow where channels go on under the Master, or under the parts' names at the left, and only while they do
  // (Ilja, 25 Dec 2026: it must be clear where the Master starts). Twelve plain steps, no blur.
  void paintOver(SkCanvas* c, const Ctx&) override {
    if (fP->focusView()) return;
    float end = 0;
    for (auto& k : children()) if (!k->hidden()) end = std::max(end, k->frame().right());
    const float w = frame().width(), h = frame().height();
    const bool right = fP->masterStands() && end + scrollOff.x() > w + 1, left = scrollOff.x() < -1;
    for (int i = 0; i < 12; ++i) {
      const SkPaint p = fillP(withAlpha(SK_ColorBLACK, 0.2f * (i + 1) / 12));
      if (right) c->drawRect(SkRect::MakeXYWH(w - 12 + i, 0, 1, h), p);
      if (left) c->drawRect(SkRect::MakeXYWH(11 - i, 0, 1, h), p);
    }
  }

 private:
  int edgeAt(SkPoint p) const {
    if (fP->opts.compact || fP->view() != MixerOpts::kConsole) return -1;  // every channel has the same width there
    const float px = p.x() - scrollOff.x();
    for (size_t k = 0; k < fP->groupRuns().size(); ++k) {
      const SkRect r = fP->groupBox((int)k);
      if (!r.isEmpty() && px >= r.right() - 4 && px <= r.right() + 5 && p.y() >= r.top() && p.y() <= r.bottom()) return (int)k;
    }
    return -1;
  }
  void light(int k) {
    if (k == fLit) return;
    fLit = k;
    invalidate();
  }
  MixerPanel* fP;
  int fLit = -1, fDrag = -1;
  float fX0 = 0;
};

// The parts' names, standing sideways at the left of the channels: Effects, To, Stereo, Volume. They stay while the
// channels scroll by.
class PartNames : public View {
 public:
  explicit PartNames(MixerPanel* p) : fP(p) { width(MixerPanel::kNamesW); YGNodeStyleSetFlexShrink(node(), 0); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const MixerStrip* s = nullptr;
    for (const MixerStrip* m : fP->strips()) if (!m->hidden() && !m->parts()[1].second.isEmpty()) { s = m; break; }
    if (!s) for (const MixerStrip* m : fP->strips()) if (!m->hidden()) { s = m; break; }
    if (!fP->glassOn()) c->drawRect(bounds(), fillP(pageC(kSlate)));  // a plain box: nothing of a channel shows under the names
    if (!s) return;
    const float top = s->frame().top();
    for (const auto& [name, r] : s->parts()) {
      const float w = txtW(x, name, 9.5f);
      if (r.isEmpty() || w > r.height()) continue;
      c->save();
      c->translate(bounds().centerX() + 2, std::round(top + r.centerY() + w / 2));
      c->rotate(-90);
      drawTxt(c, x, name, 0, 0, 9.5f, pageC(0xff8d92a0));
      c->restore();
    }
  }

 private:
  MixerPanel* fP;
};

// a drawn icon on the tab (levels, speaker): the font has none
class IconButton : public Button {
 public:
  IconButton(const Icon& i, std::string name, std::function<void()> f) : Button("", std::move(f)), fIcon(i), fName(std::move(name)) { width(26); }
  std::string describe() const override { return fName; }
  void paint(SkCanvas* c, const Ctx& x) override {
    Button::paint(c, x);
    const SkRect b = bounds();
    drawIcon(c, fIcon, SkRect::MakeXYWH(b.centerX() - 6.5f, b.centerY() - 6.5f, 13, 13), on() ? x.th.onAccent : x.th.btnInk);
  }

 private:
  const Icon& fIcon;
  std::string fName;
};

// the output's volume, floating above the Mixer: the name of what it moves, the slider and its percent
class VolumePop : public Box {
 public:
  static constexpr float kW = 290, kH = 64;
  explicit VolumePop(MixerPanel* p) : Box(Box::Panel, 8, true), fP(p) {
    movable = false;
    width(kW).height(kH);
    fSlide = add<Slider>(kW - 34 - 52);
    placeAt(fSlide, SkRect::MakeXYWH(32, 34, kW - 32 - 50, 20));
    fSlide->onChange = [this](float v) { if (fP->setOutput) fP->setOutput(v); invalidate(); };
    refresh();
  }
  ~VolumePop() override { if (View::alive(fP)) fP->popGone(this); }
  std::string describe() const override { return "Output volume"; }
  Slider* slider() const { return fSlide; }
  void refresh() {
    if (fP->output) fNow = fP->output();
    tip = fNow.name;
    if (!fSlide->dragging()) fSlide->setValue(fNow.volume);
    fSlide->defaultValue = fSlide->value();  // a double-click must never jump to another loudness
    invalidate();
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    Box::paint(c, x);
    drawTxt(c, x, fNow.name, 12, 18, 12.5f, x.th.ink, kW - 24, false, false, true);
    drawTxt(c, x, fNow.bluetooth ? "Fortuan's own level: no gaps on Bluetooth" : fNow.own ? "Fixed level: this moves Fortuan's own level" : "Output volume", 12, 31, 9.5f, x.th.lab, kW - 24);
    drawIcon(c, kSpeaker, SkRect::MakeXYWH(12, 37, 14, 14), x.th.lab);
    const std::string v = std::to_string((int)std::lround(fSlide->value() * 100)) + " %";
    drawTxt(c, x, v, kW - 12 - utf8::width([&] { SkFont f = x.text.mono(); f.setSize(11); return f; }(), v), 48, 11, x.th.lab, 60, false, true);
  }

 private:
  MixerPanel* fP;
  MixerPanel::OutputInfo fNow;
  Slider* fSlide;
};
}  // namespace

const std::vector<FxInfo>& fxCatalogue() {
  static std::vector<FxInfo> all = [] {
    std::vector<FxInfo> o;
    for (const FxDef& d : kFxDefs) {
      FxInfo f{d.type, d.name, d.shortName, {}};
      const std::string t = d.type;
      const bool waits = t == "comp" || t == "ott" || t == "mband" || t == "trans";  // a new one looks ahead only when told to (song_link.cpp)
      for (auto& [k, v] : d.p) if (!waits || std::string(k) != "look") f.defaults.push_back({k, v});
      if (waits) f.defaults.push_back({"look", 0});
      o.push_back(std::move(f));
    }
    return o;
  }();
  return all;
}
const FxInfo* fxInfo(const std::string& t) {
  for (const FxInfo& f : fxCatalogue())
    if (t == f.type) return &f;
  return nullptr;
}
std::string fxBrief(const std::string& t) {
  if (const FxInfo* f = fxInfo(t)) return f->shortName;
  for (auto& [k, v] : kInstShort)
    if (t == k && t != "vst3") return v;
  return "";
}
std::string fxShortName(const std::string& t) {
  const std::string s = fxBrief(t);
  return t == "vst3" ? "VST3" : s.empty() ? t.substr(0, 7) : s;
}
std::vector<std::pair<std::string, std::vector<std::string>>> fxCategories() {
  std::vector<std::pair<std::string, std::vector<std::string>>> o;
  for (const FxCat& c : kFxCats) {
    std::vector<std::string> ts;
    for (const char* t : c.types) if (!dev::silentEffect(t)) ts.push_back(t);
    if (!ts.empty()) o.push_back({c.name, ts});
  }
  return o;
}

float faderPos(double g) { return (float)std::clamp(std::sqrt(std::max(0.0, g) / 2), 0.0, 1.0); }
double faderGain(float p) { p = std::clamp(p, 0.f, 1.f); return 2.0 * p * p; }
std::string dbText(double g) {
  if (g < 0.001) return "-inf";
  char t[24];
  double db = 20 * std::log10(g);
  std::snprintf(t, sizeof t, "%.1f", std::fabs(db) < 0.05 ? 0.0 : db);
  return t;
}

// ============================================================================================ strip

MixerStrip::MixerStrip(MixerPanel* p, int track) : fP(p), fTrack(track) {
  outset = 0;
  fMeter = add<MeterView>(MeterView::StereoBar, 10, 100);
  // the pan screen's stereo picture: Dots and Cross are dots drawn with the levels (one pass for the whole Mixer), the
  // six other kinds a small PicView. The strip draws the ground and the lines under both.
  fPanScope = add<MeterView>(MeterView::Scope, 60, 20);
  fPanScope->ghosts = 6;
  fPanScope->folded = true;
  fPanScope->ownGround = true;
  fPanScope->fillBox = true;
  fPanPic = add<PicView>();
  fPanPic->setHidden(true);
  fRed = add<MeterView>(MeterView::Reduction, 3, 100);
  fRed->setHidden(true);
  fHist = add<HistoryView>(HistoryView::Wave, 60, 30);
  fPicView = add<PicView>();
  fMeter->mixer = fPanScope->mixer = fRed->mixer = fHist->mixer = true;  // they move at the Mixer's rate (MixerRate)
  fPicView->setHidden(true);
  paintsOverMeters = true;  // task NPF: the fader cap and the pan line stay on top of the levels
}

const song::Track* MixerStrip::trk() const {
  song::Song* s = fP->song();
  return s && fTrack >= 0 && fTrack < (int)s->tracks.size() ? &s->tracks[fTrack] : nullptr;
}

float MixerStrip::askedW() const { return fLiveW > 0 ? fLiveW : fP->stripWidth(fTrack); }

double MixerStrip::gain() const {
  if (fLiveGain >= 0) return fLiveGain;
  if (master()) { song::Song* s = fP->song(); double db = s ? fP->screen()->mixValue("ms", s->masterDb) : 0; return db <= -60 ? 0 : std::pow(10, db / 20); }
  const song::Track* t = trk();
  return t ? fP->screen()->mixValue("t:" + t->id + ":vol", t->vol) : 0.8;
}

void MixerStrip::place(float h) {
  if (slim()) h = MixerPanel::kRowH;
  fH = h;
  fW = askedW();
  width(fW).height(h);
  const MixerOpts& o = fP->opts;
  const float W = fW;
  song::Song* S = fP->song();
  const song::Track* t = trk();
  fInst.clear();
  if (t && S && t->kind != "group" && t->kind != "return") {
    fm::Value ty = S->trackValue(fTrack).get("inst").get("preset");
    if (ty.isStr()) fInst = ty.str();
  }
  fFxRows = fSendRows = fInstRow = 0;
  fThrowR = fFxArea = fSendArea = fOut = fPan = fMute = fSolo = fArm = fLoud = fPic = fPeak = fNum = fAvg = fReads = fTruePk = fTarget = fStereo = SkRect::MakeEmpty();
  fMonoR = fDimR = fSwapR = fGuardRst = fCol = fNote = fImpact = fMore = fOpenReads = fOpenInst = fOpenAdd = fOpenList = fFxBlock = fLevelBlock = SkRect::MakeEmpty();
  fOpenAll = 0;
  fChips.clear();
  fFold = SkRect::MakeEmpty();
  fMeter->across = fRed->across = false;
  fPanPlain = false;
  fOpen = !master() && !o.meters && fP->openTrack() == fTrack ? fP->openSec() : 0;  // the opened channel (mixer/open_strip.cpp)
  fOpenSends.clear();
  if (fOpen == MixerPanel::kSecFx) gatherOpen();
  else fOpenFx.clear();
  fShortMaster = master() && !o.meters && !slim() && h < 200;  // Ilja's rule: a short Mixer shows the Master as its name, level and number only
  if (slim()) placeRow();
  else if (!o.meters) placeConsole();
  else {
    const float pad = fW < 50 ? 3 : 5;
    fName = SkRect::MakeLTRB(pad, 5, W - pad, 21 + fP->levelsNameRows() * 12);
    if (!master() && o.buttons) {
      const float bw = std::min(20.f, (W - 2 * pad - 4) / 2);
      fMute = SkRect::MakeLTRB(W / 2 - 2 - bw, h - 21, W / 2 - 2, h - 5);
      fSolo = SkRect::MakeLTRB(W / 2 + 2, h - 21, W / 2 + 2 + bw, h - 5);
      if (t && t->kind != "group" && t->kind != "return" && W - pad - fSolo.right() >= 14)  // record arm, right of S
        fArm = SkRect::MakeLTRB(fSolo.right() + 2, h - 20, std::min(W - pad + 1, fSolo.right() + 2 + bw), h - 6);
    }
    placeLevels();
    fRed->bare = false;
    fMeter->setLook(0, 0, 0, MeterView::Gradient);
    fMeter->setColumn(0, 0);
  }
  const bool showScope = !fPic.isEmpty();
  const int pic = showScope ? picture() : -1;
  const SkColor tint = master() ? 0xffcfd3db : trk() ? shownCol(trk()->color) : 0xff888888;
  const MixerOpts& po = fP->opts;
  const int sk = std::clamp(po.scope, 0, PicView::kScopes - 1);
  PicView::Look l;
  l.track = tint;
  l.ground = pageC(strip::kWell);
  l.scope = sk;
  // the pan box is a small stereo screen (the dials have no room for one); under the large stereoscope it is a plain line
  const bool screen = !panScreen().isEmpty() && !fPanPlain, dotted = sk == PicView::Dots || sk == PicView::Cross;
  fPanScope->setHidden(!screen || !dotted);
  fPanPic->setHidden(!screen || dotted);
  if (fPanScope->hidden()) fPanScope->clearScope();
  else {
    if (fPanScope->folded != (sk == PicView::Dots)) fPanScope->clearScope();
    fPanScope->folded = sk == PicView::Dots;
    fPanScope->marksPhase = sk == PicView::Cross;
    placeAt(fPanScope, panScreen().makeInset(2, 2));
  }
  if (!fPanPic->hidden()) {
    PicView::Look q = l;
    q.inPan = true;
    fPanPic->set(PicView::Stereo, q);
    placeAt(fPanPic, panScreen().makeInset(2, 2));
  }
  const bool scrolls = pic == MixerOpts::kWave || pic == MixerOpts::kSgram;
  fHist->setHidden(!scrolls);
  fEqOn = pic == kEq;  // painted by the strip itself: it stands still
  fPicView->setHidden(pic < 0 || scrolls || fEqOn);
  if (scrolls) {
    // the channel's own colour unless a colour scheme is chosen (Ilja's design, 23 Dec 2026)
    const PicScheme cs = po.picCol[pic] == PicScheme::Default ? PicScheme::Track : po.picCol[pic];
    fHist->setKind(pic == MixerOpts::kWave ? HistoryView::Wave : HistoryView::Spectrum);
    fHist->setColors(cs, tint, po.waveStyle);
    fHist->setMarks(po.waveHits, po.waveClip, po.waveCentre);
    placeAt(fHist, fPic.makeInset(2, 2));
  } else if (pic >= 0 && !fEqOn) {
    l.colors = po.picCol[pic];
    l.grid = po.stGrid; l.trail = po.stTrail; l.phase = po.stPhase;
    using P = PicView;
    fPicView->set(pic == MixerOpts::kStereo ? P::Stereo : pic == MixerOpts::kSpec ? P::Spectrum : pic == MixerOpts::kTone ? P::Tone
                  : pic == MixerOpts::kClash ? P::Clash : pic == MixerOpts::kPunch ? P::Punch : P::Ride, l);
    placeAt(fPicView, fPic.makeInset(2, 2));
  }
  if (pic != MixerOpts::kClash) fPicView->setRival({});
  if (pic < 0 || (pic != MixerOpts::kClash && !po.clashMarks)) fRival = fRivalAt = -1;  // a Clash mark stays through a new layout
  if (o.meters) {  // gain reduction: a thin bar right of the level, only when an effect of the channel can turn it down
    bool red = false;
    if (S && o.reduction) for (const song::Fx& f : t ? t->fx : S->masterFx) red |= fP->screen()->signKind(f.id) == song::Sign::Down;
    const float rx = fFader.right() + 2;
    fRed->setHidden(!red || fFader.isEmpty());
    if (!fRed->hidden()) placeAt(fRed, SkRect::MakeLTRB(rx, fFader.top() + 2, rx + 3, fFader.bottom() - 2));
  }
  fPanMoves = !fPan.isEmpty() && S && t && (S->panRuled(fTrack) || (t->split && fP->screen()->knobOwned("t:" + t->id + ":pan")));
  if (!fPanMoves) { fPanWas.clear(); fPanSeen = -9; }
  placeSigns();
  relayout();
  invalidate();
}

bool MixerStrip::slim() const { return fP->focusView(); }
const MixerOpts& MixerStrip::opt() const { return slim() ? fP->fSlim : fP->opts; }

int MixerStrip::picture() const {
  if (slim()) return -1;  // the panel shows it, for the selected channel
  const song::Song* S = fP->song();
  if (const int own = S ? MixerPanel::picOf(master() ? S->masterMxv : trk() ? trk()->mxv : "") : -1; own >= 0) return own;
  return !master() && fP->opts.picture ? MixerOpts::picLive(fP->opts.pic) : -1;
}

const FaderLook* MixerStrip::look() const {
  const int n = opt().fader;
  if (fP->opts.meters || fShortMaster || ownFaderLook(n)) return nullptr;
  return &faderLook(n);
}

SkRect MixerStrip::fxRect(int i) const {
  if (slim()) return i >= 0 && i < (int)fChips.size() ? fChips[(size_t)i] : SkRect::MakeEmpty();
  if (fOpen == MixerPanel::kSecFx && !fMore.isEmpty()) return i >= 0 && i < (int)fOpenFx.size() ? fOpenFx[i].head : fOpenAdd;  // opened: its name row
  return wellRow(fFxArea, i + fInstRow);
}
SkRect MixerStrip::sendRect(int i) const {
  if (fOpen == MixerPanel::kSecSends && !fMore.isEmpty()) return i >= 0 && i < (int)fOpenSends.size() ? fOpenSends[i] : SkRect::MakeEmpty();
  return SkRect::MakeXYWH(fSendArea.left() + 2, fSendArea.top() + 2 + i * 14, fSendArea.width() - 4, 14);
}
// a channel of a group has no edge of its own: the group's outer edge resizes them all (StripsArea)
SkRect MixerStrip::gripRect() const { return fP->view() != MixerOpts::kConsole || master() || !trk() || trk()->depth > 0 || trk()->kind == "group" ? SkRect::MakeEmpty() : SkRect::MakeLTRB(fW - 5, 0, fW, fH); }
SkRect MixerStrip::toolRect(Part p) const { return p == Mono ? fMonoR : p == Dim ? fDimR : p == Swap ? fSwapR : p == GuardReset ? fGuardRst : SkRect::MakeEmpty(); }

SkRect MixerStrip::foldRect() const {
  const song::Track* t = trk();
  if (!t || t->kind != "group") return SkRect::MakeEmpty();
  if (slim()) return fFold;
  if (!fP->opts.meters) return SkRect::MakeLTRB(fName.right() - 16, fName.top(), fName.right(), fName.bottom());  // the arrow at the end of its key
  return SkRect::MakeXYWH(fName.left() - 1, fName.top(), 16, 16);
}

void MixerStrip::typeGain() {
  typeOver(this, fNum, dbText(gain()), [this](const std::string& s) {
    const TypedNumber n = readNumber(s);
    if (!n.ok) return;
    const double g = n.v <= -60 ? 0 : std::pow(10, std::min(n.v, 6.0) / 20);
    fP->linkStart(fTrack);  // the selected channels move with it, as with the cap
    setGain(g, true);
    fP->linkMove(fTrack, g, true);
  });
}
MixerStrip::Hit MixerStrip::hit(SkPoint p) const {
  auto in = [&](const SkRect& r) { return !r.isEmpty() && r.contains(p.x(), p.y()); };
  if (in(gripRect())) return {Grip, -1};
  if (in(fMute)) return {Mute, -1};
  if (in(fSolo)) return {Solo, -1};
  if (in(fArm)) return {Arm, -1};
  if (in(fThrowR)) return {Throw, -1};
  for (Part q : {Mono, Dim, Swap, GuardReset})
    if (in(toolRect(q))) return {q, -1};
  if (in(fImpact)) return {Impact_, -1};
  if (in(fMore)) return {More, -1};
  if (in(fNote)) return {Note, -1};
  if (slim() && in(fOpenAdd)) return {FxAdd, -1};
  for (int i = 0; i < (int)fChips.size(); ++i) if (in(fChips[(size_t)i])) return {FxSlot, i};
  if (fFxRows && in(fFxArea)) {
    int row = int((p.y() - fFxArea.top()) / kTileStep);
    if (row < fInstRow) return {Name, -1};
    int i = row - fInstRow;
    int n = master() ? (int)fP->song()->masterFx.size() : (int)trk()->fx.size();
    if (i >= std::min(n, fFxRows - fInstRow - 1) || i < 0) return {FxAdd, -1};
    return {FxSlot, i};
  }
  if (fSendRows && !fSendArea.isEmpty() && in(fSendArea)) {
    int i = std::clamp(int((p.y() - fSendArea.top() - 2) / 14), 0, fSendRows - 1);
    SkRect r = sendRect(i);
    return {p.x() > r.right() - 14 ? SendPre : Send, i};
  }
  if (in(fOut)) return {Out, -1};
  if (in(fPeak)) return {Peak, -1};
  if (in(clipRect())) return {Clip, -1};
  if (in(fTruePk)) return {TruePk, -1};
  if (in(fTarget) || in(readRow(ReadTarget))) return {Target, -1};
  if (in(fPan)) return {Pan, -1};
  SkRect fz = slim() ? fFader.makeOutset(3, 0) : fFader.makeOutset(14, 8);
  if (fP->opts.meters) fz = fNum;  // the volume is a number there
  if (in(fz) || in(fNum)) return {Fader, -1};
  // the dB numbers beside the level, and the numbers of an opened channel: a click opens the level (or closes it again)
  if (!fP->opts.meters && !slim() && !master() && !fShortMaster && !fFader.isEmpty() && p.y() >= fFader.top() && p.y() <= fFader.bottom() &&
      ((opt().scale && p.x() < fFader.left() - 14) || in(fOpenReads)))
    return {Scale, -1};
  if (in(foldRect())) return {Fold, -1};
  if (in(fName)) return {Name, -1};
  if (in(fPic)) return {Pic, -1};
  return {None, -1};
}

SkRect MixerStrip::clipRect() const {
  return master() && !fLoud.isEmpty() ? SkRect::MakeLTRB(fLoud.right() - 12, fLoud.top() - 1, fLoud.right() + 2, fLoud.top() + 13) : SkRect::MakeEmpty();
}

void MixerStrip::drawEq(SkCanvas* c, const Ctx& x) {
  const song::Track* t = trk();
  if (!t && !master()) return;
  const uint32_t tint = t ? shownCol(t->color) : 0xffcfd3db;
  const fm::Value fx = t ? fP->song()->trackValue(fTrack).get("fx") : fP->song()->value().get("mfx");
  if (!fEqPic || !fx.sameNode(fEqOf) || fEqRect != fPic || fEqTheme != x.th.id || fEqCol != tint) {
    fEqOf = fx;
    fEqRect = fPic;
    fEqTheme = x.th.id;
    fEqCol = tint;
    ++eqDrawn;
    std::vector<dev::Band> bands;  // every Pro EQ that is on, one after the other
    fm::Value T = t ? fP->song()->trackValue(fTrack) : fm::Value();
    if (!t) { const fm::Value all = dev::tracksAndMaster(fP->song()->shown()); T = all.at(all.size() - 1); }
    for (const dev::DeviceState& d : dev::devicesOfTrack(T)) {
      if (d.type != "eq" || !d.on) continue;
      const LiveEq* live = nullptr;  // its reacting bands stand where they are right now
      for (const LiveEq& q : fLiveEq) if (q.id == d.id) live = &q;
      for (size_t i = 0; i < d.bands.size(); ++i) {
        if (!d.bands[i].on) continue;
        bands.push_back(d.bands[i]);
        if (live && i < live->shown.size()) bands.back().g += live->shown[i];
      }
    }
    SkPictureRecorder rec;
    dev::drawEqCurve(rec.beginRecording(fPic), fPic.makeInset(2, 2), bands, mix(tint, pageC(SK_ColorWHITE), 0.8f), x.th);
    fEqPic = rec.finishRecordingAsPicture();
  }
  c->drawPicture(fEqPic);
}

void MixerStrip::paint(SkCanvas* c, const Ctx& x) {
  if (!fP->opts.meters) {
    Lit lit(this, c, x);
    if (slim()) paintRow(c, x, lit);
    else paintConsole(c, x, lit);
    return;
  }
  // the Level meters view (mixer/levels.cpp) keeps its cards
  const Theme& th = x.th;
  song::Song* S = fP->song();
  const song::Track* t = trk();
  const SkRect b = bounds();
  // body: a dark rounded card with the page's paper grain, the track's colour as a line along its top (the web Mixer)
  const SkRRect card = SkRRect::MakeRectXY(b, corner(6, kBoxR), corner(6, kBoxR));
  SkColor col = t ? shownCol(t->color) : th.accent;
  const SkColor ground = mix(master() ? mix(th.strip, th.panel2, 0.6f) : th.strip, deep(th), 0.55f);
  c->drawRRect(card, fillP(fP->glassOn() ? withAlpha(ground, 0.5f) : ground));  // a glass Mixer shows through its channels too
  drawTexture(c, card, Texture::Paper, 0.16f);
  Lit lit(this, c, x);
  if (t && !fMute.isEmpty()) {
    if (t->mute) lit.lamp(fMute, th.warn);
    if (t->solo) lit.lamp(fSolo, ui::kSoloBlue);
  }
  if (t && !fArm.isEmpty() && fP->screen()->armed(t->id)) lit.lamp(fArm, 0xffef4b4b);
  if (!fMonoR.isEmpty() && fP->checkOn) {  // the Master's listening buttons
    if (fP->checkOn(Mono)) lit.lamp(fMonoR, th.warn);
    if (fP->checkOn(Dim)) lit.lamp(fDimR, th.warn);
    if (fP->checkOn(Swap)) lit.lamp(fSwapR, th.warn);
  }
  lit.ready();
  lit.halo(b);
  c->drawRRect(card, strokeP(pageC(0xff0c0d10)));
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(3, 0, b.right() - 3, 2.2f), 1, 1), fillP(master() ? withAlpha(th.ink, 0.5f) : col));
  if (t && selected())  // a selected track
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.75f, 0.75f), corner(5.5f, kBoxR), corner(5.5f, kBoxR)), strokeP(withAlpha(col, 0.9f), 1.5f));
  if (t && fP->opts.groupBand && !t->grp.empty())  // the colour of its group
    if (int g = S->trackIndex(t->grp); g >= 0) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(3, 2.6f, b.right() - 3, 5), 1, 1), fillP(shownCol(S->tracks[g].color)));
  // header: group fold chip, number in the track's colour, name
  float nx = fName.left();
  const float base = fName.top() + 11.5f;
  if (t && t->kind == "group") {
    SkRect chip = SkRect::MakeXYWH(nx, fName.top() + 1, 13, 13);
    c->drawCircle(chip.centerX(), chip.centerY(), 6.5f, fillP(withAlpha(col, 0.28f)));
    tri(c, chip.centerX(), chip.centerY(), 3.2f, !t->fold, col);
    nx += 16;
  } else if (t && fName.width() >= kIconMinName) {  // the track's picture, the same as in the track list
    constexpr float k = 0.66f;  // the list draws it 18 wide
    c->save();
    c->translate(nx + 6, fName.top() + 7.5f);
    c->scale(k, k);
    drawTrackIcon(c, *t, SkRect::MakeLTRB(-9, -9, 9, 9), col, 1.2f / k);
    c->restore();
    nx += 15;
  }
  if (t && fP->opts.number) {
    std::string num = std::to_string(fTrack + 1);
    drawTxt(c, x, num, nx, base, 11, col, 99, false, false, true);
    nx += txtW(x, num, 11, true) + 4;
  }
  std::string name = master() ? "Master" : t ? t->name : "?";
  float nameMax = fName.right() - nx - (t && !t->vca.empty() ? 12 : 0);
  paintName(c, x, name, nx, nameMax, t && !fP->audible(fTrack) ? th.lab : th.ink);
  if (t && !t->vca.empty()) {  // on a VCA: a small amber V at the end of the name row
    c->drawCircle(fName.right() - 5, fName.centerY(), 5, fillP(withAlpha(th.warn, 0.85f)));
    drawTxt(c, x, "V", fName.right() - 5, fName.centerY() + 3.2f, 9, SK_ColorBLACK, 99, true, false, true);
  }
  paintLevels(c, x, lit);
  if (!fImpact.isEmpty()) paintImpact(c, x);
}

void MixerStrip::paintOver(SkCanvas* c, const Ctx& x) {
  if (slim()) paintRowOver(c, x);
  else if (!fP->opts.meters) paintConsoleOver(c, x);
  else {
    if (fP->focused(fTrack)) c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(1, 1), corner(5, kBoxR), corner(5, kBoxR)), strokeP(x.th.accent, 2));
    paintLevelsOver(c, x);
    if (fFlashT > 0) c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(1, 1), corner(5.5f, kBoxR), corner(5.5f, kBoxR)), strokeP(calmFlash ? 0x80ff3b3b : 0xffff3b3b, 2));  // it clipped
  }
  // Ref: the reference song sounds in the mix's place, so the channels step back (their levels still show the mix)
  if (fP->refShown() && !master()) c->drawRect(bounds(), fillP(withAlpha(pageC(kSlate), 0.6f)));
}

void MixerStrip::knobSpots(std::vector<KnobSpot>& out) const {
  if (master()) { if (!fFader.isEmpty()) out.push_back({"ms", fFader}); return; }
  song::Song* S = fP->song();
  if (!S || !trk()) return;
  const std::string t = "t:" + trk()->id + ":";
  if (!fFader.isEmpty()) out.push_back({t + "vol", fFader});
  if (!fPan.isEmpty()) out.push_back({t + "pan", fPan});
  const std::vector<int> rets = returnsFor(S, fTrack);
  for (int i = 0; i < fSendRows && i < (int)rets.size(); ++i) out.push_back({t + "sd-" + S->tracks[rets[i]].id, fOpen == MixerPanel::kSecSends ? sendDialRect(i) : sendRect(i)});
  for (size_t i = 0; i < fOpenFx.size(); ++i)  // an opened channel's effect dials
    for (size_t k = 0; k < fOpenFx[i].dials.size(); ++k) if (openShows(fOpenFx[i].dials[k])) out.push_back({fOpenFx[i].pids[k], fOpenFx[i].dials[k]});
}

double MixerStrip::sendShown(int i, const std::string& ret) const {
  return fLiveSend >= 0 && ((fDrag == Send && fDragIndex == i) || fSendOf == ret) ? fLiveSend : sendLevel(*trk(), ret);
}

int MixerStrip::panKind() const {
  if (slim()) return 6;  // a row: a bar as wide as the sound
  if (trk() && trk()->split && fP->opts.panKind != 5 && fP->opts.panKind != 6 && fP->opts.panKind != 4) return 1;  // two places need a slider
  const int k = fP->opts.panKind;
  return k == 0 ? (fW < 80 ? 2 : 1) : k;  // automatic: a slider, a half dial on a thin channel
}

void MixerStrip::targetMenu() {
  std::vector<MenuItem> items;
  MenuItem hd{"Loudness target"};
  hd.head = true;
  items.push_back(hd);
  for (const LoudTarget& T : loudTargets()) {
    char b[96];
    std::snprintf(b, sizeof b, "%s: %g LUFS, peaks under %g dBTP", T.name, T.lufs, T.dbtp);
    MenuItem q{b};
    q.check = true;
    q.checked = fP->opts.loudTarget == T.id;
    q.run = [P = fP, id = std::string(T.id)] { P->opts.loudTarget = id; P->optsChanged(); };
    items.push_back(q);
  }
  const SkRect w = winRect();
  fP->lastLayer = openMenu(*window(), items, {w.left() + fTarget.left(), w.top() + fTarget.bottom() + 4});
}

bool MixerStrip::touch(const char* k, double v, bool commit) {
  ArrangeScreen* A = fP->screen();
  song::Song* S = fP->song();
  if (!A || !S || master()) return false;
  const std::string pid = "t:" + trk()->id + ":" + k;
  A->noteKnob(pid);
  const bool on = A->knobOwned(pid);
  if (!on && !fTouching) return false;
  const int t = fTrack;
  MixerPanel* P = fP;
  P->holdStrips = true;  // touchParam may report the song changed: keep this strip alive
  if (!fTouching) { A->touchParam(t, k, v, 0); fTouching = true; }
  if (commit) { fTouching = false; A->touchParam(t, k, v, 2); }
  else A->touchParam(t, k, v, 1);
  P->holdStrips = false;
  if (commit) P->valuesChanged();
  return true;
}

void MixerStrip::setGain(double g, bool commit) {
  song::Song* S = fP->song();
  if (!S) return;
  g = std::clamp(g, 0.0, 2.0);
  fP->screen()->mixerFader(master() ? -1 : fTrack, faderPos(g));  // the sliders on the transport bar's Mixer button go with it
  // after every way out below: the button reads the song once the move is written
  struct Done { ArrangeScreen* a; ~Done() { if (a) a->mixerFaderDone(); } } done{commit ? fP->screen() : nullptr};
  if (master()) {
    double db = g < 0.001 ? -60 : std::clamp(20 * std::log10(g), -60.0, 6.0);
    double gdb = db + (fP->guardOn() ? fP->guardDb() : 0);
    fP->live("@master", "gain", db <= -60 ? 0 : song::masterGainAt(gdb));
    if (commit) { fLiveGain = -1; S->label("Master level"); S->setMasterDb(db); fP->commit(false); }
    else fLiveGain = g;
  } else {
    if (fP->audible(fTrack)) fP->live(trk()->id, "vol", g * S->vcaGain(*trk()));
    if (touch("vol", g, commit)) { fLiveGain = commit ? -1 : g; invalidate(); return; }
    fP->alongBegin(fTrack);
    if (commit) { fLiveGain = -1; S->label("Volume " + trk()->name); S->setTrackNum(fTrack, "vol", g); fP->along(fTrack, g, -9, 2); fP->commit(false); }
    else { fLiveGain = g; fP->along(fTrack, g, -9, 0); }
  }
  invalidate();
}

void MixerStrip::setPan(double p, bool commit) {
  song::Song* S = fP->song();
  if (!S || master()) return;
  p = std::clamp(p, -1.0, 1.0);
  if (std::fabs(p) < 0.01) p = 0;
  const auto mid = [&] { const song::Track& t = *trk(); return t.split ? song::panSide((t.panL + t.panR) / 2, p) : p; };  // where the sound sits then
  fP->live(trk()->id, "pan", p);
  if (touch("pan", (p + 1) / 2, commit)) { fLivePan = commit ? -9 : p; invalidate(); return; }
  fP->alongBegin(fTrack);
  if (commit) { fLivePan = -9; S->label("Pan " + trk()->name); S->setTrackNum(fTrack, "pan", p); fP->along(fTrack, -9, mid(), 2); fP->commit(false); }
  else { fLivePan = p; fP->along(fTrack, -9, mid(), 0); }
  invalidate();
}

// the effect "Copy device" took, for every strip of every song (it carries its settings)
static fm::Value& fxClipboard() {
  static fm::Value v;
  return v;
}

// "+3 more": the effects that have no room, by name; a click goes to the device. False: all of them show
bool MixerStrip::hiddenFxMenu(SkPoint at) {
  song::Song* S = fP->song();
  const std::vector<song::Fx>& fx = master() ? S->masterFx : trk()->fx;
  const int shown = slim() ? (int)fChips.size() : std::max(0, fFxRows - fInstRow - 1), tr = fTrack;
  if ((int)fx.size() <= shown) return false;
  MixerPanel* P = fP;
  std::vector<MenuItem> items;
  for (size_t i = (size_t)shown; i < fx.size(); ++i) {
    const FxInfo* fi = fxInfo(fx[i].type);
    MenuItem m;
    m.label = (fi ? std::string(fi->name) : fxShortName(fx[i].type)) + (fx[i].on ? "" : " \xC2\xB7 off");
    m.run = [P, tr, id = fx[i].id] { if (tr < 0) P->selectOnly(-1); else if (P->goDevice) P->goDevice(tr, id); };  // (the Master: its effects show in the dock)
    items.push_back(std::move(m));
  }
  items.push_back({"-"});
  MenuItem ad;
  ad.label = "Add effect\xE2\x80\xA6";
  ad.run = [P, tr, at] { P->openAddEffect(tr, at); };
  items.push_back(std::move(ad));
  P->lastLayer = openMenu(*window(), std::move(items), at);
  return true;
}

void MixerStrip::fxMenu(int slot, SkPoint at) {
  song::Song* S = fP->song();
  const std::vector<song::Fx>& fx = master() ? S->masterFx : trk()->fx;
  if (slot < 0 || slot >= (int)fx.size()) return;
  const FxInfo* fi = fxInfo(fx[slot].type);
  int tr = fTrack, n = (int)fx.size();
  bool on = fx[slot].on;
  MixerPanel* P = fP;
  std::vector<MenuItem> items;
  // the web app's menu, in its order; the native extras follow below it
  auto add = [&](const char* label, std::function<void()> run) -> MenuItem& {
    MenuItem m;
    m.label = label;
    m.run = std::move(run);
    items.push_back(m);
    return items.back();
  };
  const std::string id = fx[slot].id;
  add(((fi ? fi->name : fx[slot].type) + std::string(" · ") + (master() ? "Master" : trk()->name)).c_str(), nullptr).head = true;
  add(on ? "Turn off" : "Turn on", [P, tr, slot, on] { P->song()->setFxOn(tr, slot, !on); P->commit(true); });
  add("Copy device", [P, tr, slot] { fxClipboard() = P->song()->fxValue(tr, slot); });
  add("Paste after this", [P, tr, slot] { P->song()->insertFx(tr, fxClipboard(), slot + 1); P->commit(true); }).disabled = !fxClipboard().isObj();
  add("Duplicate", [P, tr, slot] { P->song()->label("Duplicate effect"); P->song()->insertFx(tr, P->song()->fxValue(tr, slot), slot + 1); P->commit(true); });
  add("Delete", [P, tr, slot] { P->song()->removeFx(tr, slot); P->commit(true); }).danger = true;
  add("Hide the channel device slot", [P] {
    P->opts.fx = false;
    P->optsChanged();
    P->window()->notify("The effect slots are hidden. Mixer settings (⚙) > Effects shows them again", 0);
  });
  add("Customise the channel device slot…", [P] { if (P->runCmd) P->runCmd("mixer.customise"); });
  items.push_back({"-"});
  if (fP->modeItems)
    if (auto modes = fP->modeItems(tr, id); !modes.empty()) add("Mode", nullptr).kids = std::move(modes);
  if (tr >= 0 && fP->goDevice) add("Show the device", [P, tr, id] { P->goDevice(tr, id); });
  if (slot > 0) add("Move up", [P, tr, slot] { P->song()->moveFx(tr, slot, slot - 1); P->commit(true); });
  if (slot < n - 1) add("Move down", [P, tr, slot] { P->song()->moveFx(tr, slot, slot + 1); P->commit(true); });
  add("Add effect after…", [P, tr, at] { P->openAddEffect(tr, at); });
  fP->lastLayer = openMenu(*window(), items, at);
}

void MixerStrip::faderMenu(SkPoint at) {
  MixerPanel* P = fP;
  MenuItem head;
  head.label = "Fader and meter design (every channel)";
  head.head = true;
  std::vector<MenuItem> items{head};
  for (MenuItem& m : P->faderItems()) items.push_back(std::move(m));
  P->lastLayer = openMenu(*window(), items, at);
}

// ---- the channels' pictures (the old app's picture menu)

namespace {
struct PicInfo { const char *id, *name, *sub; };
constexpr PicInfo kPicInfo[MixerOpts::kPics] = {
    {"stereo", "Stereoscope", "Large, in the kind picked in the settings. The pan under it becomes a plain line"},
    {"wave", "Wave", "The sound sliding by"},
    {"field", "", ""},  // gone: the stereoscope stands in its place
    {"sgram", "Spectrogram", "The spectrum over time"},
    {"meter", "", ""},  // gone
    {"spec", "Spectrum", "Every pitch, from low to high"},
    {"fun", "", ""},    // gone
    {"eq", "EQ curve", "What the channel's EQ does to it"},
    {"tone", "Tone", "Where the sound sits: low, middle, high"},
    {"clash", "Clash", "Which channel fights it, and where"},
    {"punch", "Punch", "How hard it hits against how loud it is"},
    {"ride", "Ride", "Where the level drifts, so you know where to ride the fader"}};
}  // namespace

const char* MixerPanel::picId(int p) { return p >= 0 && p < MixerOpts::kPics ? kPicInfo[MixerOpts::picLive(p)].id : ""; }
const char* MixerPanel::picName(int p) { return p >= 0 && p < MixerOpts::kPics ? kPicInfo[MixerOpts::picLive(p)].name : "None"; }
const char* MixerPanel::picTip(int p) { return p >= 0 && p < MixerOpts::kPics ? kPicInfo[MixerOpts::picLive(p)].sub : "No picture, more room for the faders"; }
// a song's own picture. Songs of earlier versions: the stereo field is the stereoscope now; the level meters and the fun
// pictures are gone, such a channel follows the Mixer again
int MixerPanel::picOf(const std::string& id) {
  if (id.empty()) return -1;
  if (id == "field") return MixerOpts::kStereo;
  for (int p : MixerOpts::kPicOrder) if (id == kPicInfo[p].id) return p;
  return -1;
}

int MixerPanel::pictureOf(int track) const {
  song::Song* S = song();
  if (track == -2 || !S) return opts.picture ? MixerOpts::picLive(opts.pic) : -1;
  const int own = picOf(track < 0 ? S->masterMxv : track < (int)S->tracks.size() ? S->tracks[track].mxv : "");
  return own >= 0 ? own : track < 0 || !opts.picture ? -1 : MixerOpts::picLive(opts.pic);
}

// track -2: every channel (-1 = none). One channel or the Master (-1): its own picture, -1 = like the Mixer again
void MixerPanel::choosePicture(int track, int p) {
  if (track == -2) {
    if (p < 0) opts.picture = false;
    else { opts.pic = p; opts.picture = true; }
    optsChanged();
    return;
  }
  if (!song()) return;
  song()->setPicture(track, p < 0 ? "" : picId(p));
  commit(false);
  optsChanged();
}

// a small picture in front of a menu's entry (the theme of the window the Mixer is in)
void MixerPanel::menuLook(SkCanvas* c, SkPoint at, const std::string& look) const {
  if (!window()) return;
  const Ctx x{window()->theme(), window()->text(), window()->now()};
  drawMixerLook(c, x, look, SkRect::MakeXYWH(at.x() - 9, at.y() - 6.5f, 18, 13), true);
}

// the eight stereo pictures: each with its own small picture, a tick on the one in use
std::vector<MenuItem> MixerPanel::scopeItems() {
  std::vector<MenuItem> items;
  for (int k = 0; k < PicView::kScopes; ++k) {
    MenuItem m;
    m.label = PicView::scopeName(k);
    m.sub = PicView::scopeTip(k);
    m.check = true;
    m.checked = opts.scope == k;
    m.icon = [this, k](SkCanvas* c, SkPoint at, SkColor) { menuLook(c, at, "scope." + std::to_string(k)); };
    m.run = [this, k] { opts.scope = k; optsChanged(); };
    items.push_back(m);
  }
  return items;
}

// what stands under the pictures in a menu: the colours and the look of the picture in use, the stereo picture, and the
// channels that have a picture of their own. track -1 = the Master; all = the Mixer's own choice for every channel
std::vector<MenuItem> MixerPanel::picLookItems(int track, bool all) {
  std::vector<MenuItem> items;
  song::Song* S = song();
  if (!S) return items;
  const std::string own = all ? "" : track < 0 ? S->masterMxv : track < (int)S->tracks.size() ? S->tracks[track].mxv : "";
  const int cur = pictureOf(all ? -2 : track);
  using M = MixerOpts;
  if (cur >= 0 && cur != kEq && cur != M::kTone && cur != M::kClash) {  // (the EQ curve has the track's colour, Tone and Clash their three)
    using C = PicScheme;
    std::vector<C> cs{C::Default, C::Heat, C::Tri, C::Bass, C::Fire, C::Ice, C::Spectral, C::White, C::Track};
    if (cur == M::kStereo) cs.insert(cs.begin() + 1, C::Zones);
    if (cur == M::kSpec) cs.insert(cs.begin() + 4, C::Rainbow);
    if (cur == M::kPunch || cur == M::kRide) cs.clear();  // the channel's colour
    MenuItem col;
    col.label = "Colours";
    col.sub = std::string(kPicInfo[cur].name) + ", every channel";
    for (C c : cs) {
      MenuItem m;
      m.label = c == C::Default ? (cur == M::kStereo ? "Blue, red out of phase" : "The channel's colour") : picSchemeName(c);
      if (c == C::Track && cur != M::kStereo) continue;  // the same as the standard
      m.check = true;
      m.checked = opts.picCol[cur] == c;
      m.run = [this, cur, c] { opts.picCol[cur] = c; optsChanged(); };
      col.kids.push_back(m);
    }
    if (!col.kids.empty()) items.push_back(col);
    MenuItem lk;
    lk.label = "Look";
    auto flag = [&](const char* n, bool MixerOpts::*f) {
      MenuItem m;
      m.label = n;
      m.check = true;
      m.checked = opts.*f;
      m.run = [this, f] { opts.*f = !(opts.*f); optsChanged(); };
      lk.kids.push_back(m);
    };
    if (cur == M::kWave) {
      int i = 0;
      for (const char* n : {"Solid fill", "Hollow outline", "Outline over soft fill"}) {
        MenuItem m;
        m.label = n;
        m.check = true;
        m.checked = opts.waveStyle == i;
        m.run = [this, i] { opts.waveStyle = i; optsChanged(); };
        lk.kids.push_back(m);
        ++i;
      }
      lk.kids.push_back({"-"});
      flag("Hit lines", &MixerOpts::waveHits);
      flag("Clipping marker", &MixerOpts::waveClip);
      flag("Centre line", &MixerOpts::waveCentre);
    }
    if (cur == M::kStereo) {
      flag("More lines", &MixerOpts::stGrid);
      flag("Fading trails", &MixerOpts::stTrail);
      flag("Phase, balance and width", &MixerOpts::stPhase);
    }
    if (!lk.kids.empty()) items.push_back(lk);
  }
  {
    MenuItem st;
    st.label = "Stereo picture";
    st.sub = std::string(PicView::scopeName(opts.scope)) + ": in every pan screen, and large as the Stereoscope";
    st.icon = [this, k = opts.scope](SkCanvas* c, SkPoint at, SkColor) { menuLook(c, at, "scope." + std::to_string(k)); };
    st.kids = scopeItems();
    items.push_back(st);
  }
  items.push_back({"-"});
  const int n = S->ownPictures();
  if (all) {
    MenuItem r;
    r.label = n ? "Reset " + std::to_string(n) + (n == 1 ? " channel" : " channels") : "Reset channels";
    r.sub = "Channels with their own picture follow the Mixer again";
    r.disabled = !n;
    r.run = [this] { song()->clearPictures(); commit(false); optsChanged(); };
    items.push_back(r);
    return items;
  }
  if (cur >= 0) {
    MenuItem e;
    e.label = "All channels";
    e.sub = "This picture everywhere, own choices go away";
    e.run = [this, cur] { opts.pic = cur; opts.picture = true; song()->clearPictures(); commit(false); optsChanged(); };
    items.push_back(e);
  }
  MenuItem l;
  l.label = track < 0 ? "No picture on the Master" : "Like the Mixer";
  l.sub = track < 0 ? "" : "Follows the picture chosen for every channel";
  l.disabled = picOf(own) < 0;
  l.run = [this, track] { song()->setPicture(track, ""); commit(false); optsChanged(); };
  items.push_back(l);
  return items;
}

// the pictures as a plain list (the settings menu's "Colours and look" takes what stands after its first line)
std::vector<MenuItem> MixerPanel::picItems(int track, bool all) {
  std::vector<MenuItem> items;
  if (!song()) return items;
  const int cur = pictureOf(all ? -2 : track);
  for (int p : MixerOpts::kPicOrder) {
    MenuItem m;
    m.label = kPicInfo[p].name;
    m.sub = kPicInfo[p].sub;
    m.check = true;
    m.checked = p == cur;
    m.icon = [this, p](SkCanvas* c, SkPoint at, SkColor) { menuLook(c, at, "pic." + std::to_string(p + 1)); };
    m.run = [this, track, all, p] { choosePicture(all ? -2 : track, p); };
    items.push_back(m);
  }
  items.push_back({"-"});
  for (MenuItem& m : picLookItems(track, all)) items.push_back(std::move(m));
  return items;
}

bool MixerPanel::clashShown() const {
  for (const MixerStrip* s : fStrips) if (s && !s->fPicView->hidden() && s->fPicView->kind() == PicView::Clash) return true;
  return focusView() && fPane->picture() == MixerOpts::kClash && !fPane->picRect().isEmpty();
}

void MixerPanel::clashCheck() {
  clashLive = clashShown() || clashMarked();
  if (!clashLive) return;
  fClashT = -1;  // the channel in the panel is compared at once
  clashStep();
}

int MixerPanel::rivalOf(int track) const { return track >= 0 && track < (int)fStrips.size() && fStrips[track] ? fStrips[track]->fRival : -1; }

// Clash: for each channel that shows it, the channel that sits in the same part of the sound. Every channel keeps its low,
// middle and high level over about the last second (MixerStrip::meter, only while a Clash picture shows); four times a
// second each Clash picture gets the channel whose strongest shared band is highest. They "fight" when both are strong
// there (above about -30 dB) and close to each other (within about 12 dB). Groups, returns and the Master are not
// compared: they are sums of the channels.
void MixerPanel::clashStep() {
  song::Song* S = song();
  if (!S || !window()) return;
  const double t = now();
  if (fClashT >= 0 && t - fClashT < 0.25) return;
  fClashT = t;
  auto leaf = [&](int j) { return S->tracks[j].kind != "group" && S->tracks[j].kind != "return"; };
  const std::vector<char> heard = S->heard();
  auto inside = [&](int j, int g) {  // j is in the group g
    for (int k = j, n = 0; k >= 0 && n < 32; ++n) { k = S->trackIndex(S->tracks[k].grp); if (k == g) return true; }
    return false;
  };
  for (int i = 0; i < (int)fStrips.size() && i < (int)S->tracks.size(); ++i) {
    MixerStrip* s = fStrips[i];
    if (!s) continue;
    // the Clash picture shows who it is and where; with Clash marks on, every other picture gets the rival's number
    const bool big = focusView() && fPane->track() == i && !fPane->picRect().isEmpty();  // its picture is the one in the panel
    const bool own = big ? fPane->picture() == MixerOpts::kClash : !s->fPicView->hidden() && s->fPicView->kind() == PicView::Clash;
    const bool mark = !own && opts.clashMarks && !opts.meters && leaf(i) && (big || (!s->hidden() && !s->fPic.isEmpty()));
    if (!own && !mark) continue;
    int best = -1, at = -1;
    float top = 0.1f;  // quieter than this in every shared band: nobody is near
    for (int j = 0; j < (int)fStrips.size() && j < (int)S->tracks.size(); ++j) {
      if (j == i || !fStrips[j] || !leaf(j) || !heard[j] || inside(j, i)) continue;
      for (int b = 0; b < 3; ++b) {
        const float both = std::min(s->fToneAvg[b], fStrips[j]->fToneAvg[b]) + (j == s->fRival && b == s->fRivalAt ? 0.05f : 0);  // it stays with the one it has
        if (both > top) { top = both; best = j; at = b; }
      }
    }
    PicView::Rival r;
    bool fights = false;
    if (best >= 0) {
      const float a = s->fToneAvg[at], o = fStrips[best]->fToneAvg[at];
      const bool had = best == s->fRival && at == s->fRivalAt;
      fights = std::min(a, o) >= (had ? 0.40f : 0.45f) && std::fabs(a - o) <= (had ? 0.27f : 0.22f);
      r.name = rivalName(best);
      for (int b = 0; b < 3; ++b) r.band[b] = std::round(fStrips[best]->fToneAvg[b] * 50) / 50;  // in steps: a steady sound redraws nothing
      r.at = fights ? at : -1;
    }
    const int was = s->fRival;
    s->fRival = fights ? best : -1;
    s->fRivalAt = fights ? at : -1;
    if (big) fPane->setRival(own ? r : PicView::Rival{}, s->fRival);
    else if (own) s->fPicView->setRival(r);
    else if (was != s->fRival) s->invalidate(s->clashMarkRect());
  }
}

std::vector<MenuItem> MixerPanel::faderItems() {
  std::vector<MenuItem> items;
  for (int i = 0; i < kFaderLooks; ++i) {
    const int n = faderAt(i);
    MenuItem m;
    m.label = faderLook(n).name;
    m.check = true;
    m.checked = opts.fader == n;
    m.run = [this, n] { opts.fader = n; optsChanged(); };
    items.push_back(m);
  }
  return items;
}

// where a track goes: also the menu of the Focus view and of the channel panel beside the devices
std::vector<MenuItem> MixerPanel::outputItems(int tr) {
  song::Song* S = song();
  std::vector<MenuItem> items;
  if (!S || tr < 0 || tr >= (int)S->tracks.size()) return items;
  const song::Track* t = &S->tracks[(size_t)tr];
  MixerPanel* P = this;
  auto item = [&](const std::string& label, const std::string& v) {
    MenuItem m;
    m.label = label;
    m.check = true;
    m.checked = t->out == v;
    m.run = [P, tr, v] { P->song()->setOut(tr, v); P->commit(true); };
    items.push_back(m);
  };
  item(t->grp.empty() ? "Default (Master)" : "Default (its group)", "");
  item("Master", "master");
  // groups and returns, then the tracks in a list of their own (a track plays through its devices: for resampling)
  MenuItem tracks;
  tracks.label = "Tracks";
  for (int kind = 0; kind < 3; ++kind) {
    bool sep = false;
    for (const song::Track& o : S->tracks) {
      const int k = o.kind == "group" ? 0 : o.kind == "return" ? 1 : 2;
      if (k != kind || o.id == t->id) continue;
      if (kind < 2 && !sep) { items.push_back({"-"}); sep = true; }
      item(o.name, o.id);
      if (S->outLoops(tr, o.id)) { items.back().disabled = true; items.back().run = nullptr; }
      if (kind == 2) { tracks.checked |= items.back().checked; tracks.kids.push_back(items.back()); items.pop_back(); }
    }
  }
  if (!tracks.kids.empty()) { items.push_back({"-"}); items.push_back(tracks); }
  if (t->kind != "return") {
    items.push_back({"-"});
    MenuItem ng; ng.label = "Put in a new group";
    ng.run = [P, tr] { if (P->song()->groupTrack(tr)) P->screen()->edited(true); };
    items.push_back(ng);
    for (MenuItem& nr : P->newReturnItems(tr)) items.push_back(std::move(nr));
  }
  return items;
}

void MixerStrip::outMenu() {
  std::vector<MenuItem> items = fP->outputItems(fTrack);
  if (items.empty()) return;
  const SkRect r = winRect();
  fP->lastLayer = openMenu(*window(), std::move(items), SkPoint{r.left() + fOut.left(), r.top() + fOut.bottom() + 2});
}

bool MixerStrip::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fP->song();
  if (!S) return true;
  const bool fine = e.mods & kShift;
  if (e.kind == PointerEvent::Move && fDrag == None) {  // the edge that sets the width lights up under the pointer, and only there
    const SkRect g = gripRect();
    if (const bool on = !g.isEmpty() && g.contains(p.x(), p.y()); on != fOnGrip) { fOnGrip = on; invalidate(g); }
  }
  if (e.kind == PointerEvent::Down) {
    Hit h = hit(p);
    fDrag = None;
    SkRect wr = winRect();
    SkPoint at{wr.left() + p.x(), wr.top() + p.y()};
    fDownPart = h.part;
    fSendDial = false;
    if (e.clicks >= 2 && e.button == 0 && fP->openedJustNow() && fP->openSec() == MixerPanel::kSecFx && fP->openTrack() >= 0) {
      // the second click of a double-click on an effect: the first one opened its channel, which moved the channels under
      // the pointer, so wherever this one lands it means that effect: to its device
      MixerPanel* P = fP;
      const int tr = P->openTrack(), fx = P->openFx();
      const auto& T = S->tracks[(size_t)tr];
      const std::string fid = fx >= 0 && fx < (int)T.fx.size() ? T.fx[(size_t)fx].id : std::string();
      P->openLater(tr, MixerPanel::kSecNone);
      if (P->goDevice) P->goDevice(tr, fid);
      return true;
    }
    if (h.part == More) return moreDown(e, p);
    if (h.part == Impact_) {
      fP->impactMenu(fTrack, {wr.left() + fImpact.left(), wr.top() + fImpact.top()});
      return true;
    }
    if (e.button == 1) {  // right-click
      if (h.part == FxSlot) fxMenu(h.index, at);
      else if (h.part == Pan && !master() && fP->screen()) fP->screen()->panMenu(fTrack, at);
      else if (h.part == FxAdd && hiddenFxMenu(at)) {}
      else if (h.part == FxAdd) {
        if (fxClipboard().isObj()) {
          MixerPanel* P = fP;
          const int tr = fTrack;
          MenuItem ps; ps.label = "Paste device"; ps.run = [P, tr] { P->song()->insertFx(tr, fxClipboard()); P->commit(true); };
          MenuItem ad; ad.label = "Add effect…"; ad.run = [P, tr, at] { P->openAddEffect(tr, at); };
          fP->lastLayer = openMenu(*window(), {ps, ad}, at);
        } else fP->openAddEffect(fTrack, at);
      }
      else if (h.part == Send || h.part == SendPre) {
        std::vector<int> rets = returnsFor(S, fTrack);
        if (h.index < (int)rets.size()) {
          std::string rid = S->tracks[rets[h.index]].id;
          bool pre = sendPre(*trk(), rid);
          MixerPanel* P = fP;
          int tr = fTrack;
          MenuItem a; a.label = "Before the fader (pre)"; a.check = true; a.checked = pre;
          a.run = [P, tr, rid] { P->song()->setSendPre(tr, rid, true); P->commit(true); };
          MenuItem b; b.label = "After the fader (post)"; b.check = true; b.checked = !pre;
          b.run = [P, tr, rid] { P->song()->setSendPre(tr, rid, false); P->commit(true); };
          MenuItem x; x.label = "Remove send"; x.danger = true; x.disabled = sendLevel(*trk(), rid) <= 0;
          x.run = [P, tr, rid] { P->song()->removeSend(tr, rid); P->commit(true); };
          fP->lastLayer = openMenu(*window(), {a, b, {"-"}, x}, at);
        }
      } else if (h.part == Fader && !fP->opts.meters) faderMenu(at);
      else if (h.part == Pic) fP->picMenu(fTrack, at);
      else if (h.part == Throw) fP->lastLayer = openMenu(*window(), fP->screen()->throwMenu(), at);
      else if (!master() && h.part != Pic) {  // a channel: the same menu as its track in the arrangement
        if (!fP->isSelected(fTrack)) fP->selectOnly(fTrack);  // one of several selected ones keeps them: the menu is for all
        fP->screen()->trackMenu(fTrack, at);
      } else fP->openSettings(at);
      return true;
    }
    if (master() && (h.part == None || h.part == Name || h.part == FxSlot || h.part == Pic)) fP->selectOnly(-1);
    switch (h.part) {
      case GuardReset: fP->resetGuard(); return true;
      case Peak:
        if (master()) fTpMax = 0;
        fP->resetPeak(e.mods & kShift ? "" : master() ? "@master" : trk()->id);
        return true;
      case Clip: fP->resetPeak("@master"); return true;
      case TruePk: fTpMax = 0; invalidate(fTruePk); return true;
      case Target: targetMenu(); return true;
      case Mono: case Dim: case Swap:
        if (fP->toggleCheck) fP->toggleCheck(h.part);
        invalidate();
        return true;
      case Throw: if (fP->screen()->throwDown(trk()->id)) fDrag = Throw; invalidate(fThrowR); return true;
      case Fold: fP->foldLater(fTrack); return true;
      case Note: fP->editNote(fTrack); return true;
      case Scale: fP->openLater(fTrack, MixerPanel::kSecLevel); return true;
      case Arm: case Mute: case Solo: {  // held and moved on, the other channels follow (arrange/many_tracks.cpp)
        using Flag = ArrangeScreen::Flag;
        ArrangeScreen* A = fP->screen();
        const Flag what = h.part == Mute ? Flag::Mute : h.part == Solo ? Flag::Solo : Flag::Arm;
        fDrag = h.part;
        if (what == Flag::Arm) A->selectTrack(fTrack);
        if (what == Flag::Solo && (e.mods & kAlt)) {  // Alt: only this one (or the selected ones, when it is one of them)
          const std::vector<int> several = A->severalTracks(fTrack), ts = several.empty() ? std::vector<int>{fTrack} : several;
          if (A->soloOnly(ts, true)) A->swipeStart(what, ts, true);
        } else A->pressFlag(what, {fTrack}, e.mods & kPrimary, true);
        return true;
      }
      case FxSlot: {
        SkRect r = fxRect(h.index);
        if (p.x() < r.left() + 10) {  // the power dot
          if ((e.mods & kAlt) && !master() && fP->screen()->onFair) { fP->screen()->onFair(fTrack, trk()->fx[h.index].id); return true; }
          bool on = master() ? S->masterFx[h.index].on : trk()->fx[h.index].on;
          S->setFxOn(fTrack, h.index, !on);
          fP->commit(true);
          return true;
        }
        // a click selects the track, a double-click goes to the device, a drag moves it (right-click: its menu)
        if (!master() && !fP->isSelected(fTrack)) fP->selectOnly(fTrack);
        if (e.clicks >= 2 && !master() && fP->goDevice) { fP->goDevice(fTrack, trk()->fx[h.index].id); return true; }
        fDrag = FxSlot;
        fDragIndex = h.index;
        fDownAt = p;
        fCabling = false;
        return true;
      }
      case FxAdd: if (!hiddenFxMenu(at)) fP->openAddEffect(fTrack, at); return true;
      case Out: fDrag = Out; fDownAt = p; fCabling = false; return true;
      case SendPre: {
        std::vector<int> rets = returnsFor(S, fTrack);
        if (h.index < (int)rets.size()) {
          std::string rid = S->tracks[rets[h.index]].id;
          S->setSendPre(fTrack, rid, !sendPre(*trk(), rid));
          fP->commit(true);
        }
        return true;
      }
      case Send: {
        // its name stands inside the bar: a click on it opens the sends with a dial each, a drag from it sets the amount
        // like everywhere on the bar
        const SkRect r = sendRect(h.index);
        fSendName = p.x() < r.left() + std::min(26.f, r.width() * 0.32f) + 2;
        fGrab = p.x();
        fDrag = Send;
        fDragIndex = h.index;
        fStartV = (float)sendLevel(*trk(), S->tracks[returnsFor(S, fTrack)[h.index]].id);
        fP->linkStart(e.mods & kPrimary ? -1 : fTrack, S->tracks[returnsFor(S, fTrack)[h.index]].id);
        break;
      }
      case Name: case Pic: case None: {  // the channel itself: select it, double-click = its devices, drag = scroll the row
        fWasOnly = false;
        if (master() && slim()) fP->selectOnly(-1);  // the panel shows the Master
        if (!master()) {
          // Ilja, 23 Dec 2026: a click moves the selection to this channel, only Shift selects several (it adds or takes
          // away one), and a click on the name of the only selected channel deselects it (when the button comes up, so a
          // drag or a double-click still means what it did)
          if (e.clicks >= 2 && h.part != Pic) {
            fP->selectOnly(fTrack);
            if (fP->goDevice) fP->goDevice(fTrack, "");
            return true;
          }
          if (h.part == Name && (e.mods & kShift)) fP->selectToggle(fTrack);
          else if (h.part == Name && fP->isSelected(fTrack) && fP->linked() == 0 && !slim()) fWasOnly = true;  // (in the Focus view one channel is always shown)
          else fP->selectOnly(fTrack);
        }
        fDrag = None;
        fScrolling = !master();
        fCabling = false;
        SkRect w = winRect();
        fDownAt = {w.left() + p.x(), w.top() + p.y()};
        return true;
      }
      default: break;
    }
    if (h.part == Grip) {
      if (e.clicks >= 2) { S->setMixerWidth(fTrack, 0); fP->commit(false); fP->optsChanged(); return true; }
      fDrag = Grip; fGrab = p.x(); fStartV = fW; return true;
    }
    if (h.part == Fader) {
      fP->linkStart(e.mods & kPrimary ? -1 : fTrack);  // the other selected channels move with it, by the same dB (Cmd: only this one)
      fSoft = fSoftNum = false;
      if (e.clicks < 2 && !fNum.isEmpty() && fNum.contains(p.x(), p.y())) {  // on its number: a click types it, a drag moves the cap
        fSoft = fSoftNum = true;
        fDrag = Fader;
        fGrab = along(p);
        fStartV = faderPos(gain());
        return true;
      }
      if (slim() && std::fabs(p.x() - capRect().centerX()) > 8 && e.clicks < 2) {  // a row, not on the cap: a click selects it, a drag moves the cap from where it is
        fSoft = true;
        fDrag = Fader;
        fGrab = along(p);
        fStartV = faderPos(gain());
        return true;
      }
      if (e.clicks >= 2) { setGain(1.0, true); fP->linkMove(fTrack, 1.0, true); return true; }
      fDrag = Fader;
      float pos = faderPos(gain()), capY = fFader.bottom() - pos * fFader.height();
      if (!fP->opts.meters && !slim() && std::fabs(p.y() - capY) > 8) {  // not on the cap: the cap jumps here
        pos = std::clamp((fFader.bottom() - p.y()) / fFader.height(), 0.f, 1.f);
        setGain(faderGain(pos), false);
        fP->linkMove(fTrack, faderGain(pos), false);
      }
      fGrab = along(p); fStartV = pos;
      return true;
    }
    if (h.part == Pan) {  // sideways the pan, up and down how wide the sound is: the first points of the drag say which
      fDownAt = p;
      fPanAxis = panKind() == 2 || panKind() == 3 ? 1 : 0;
    }
    if (h.part == Pan && trk()->split && fP->screen()) {
      MixerPanel* P = fP;
      P->holdStrips = true;  // a double-click changes the song: keep this strip alive
      fSplit.down(P->screen(), fTrack, fPan, p, e);
      P->holdStrips = false;
      invalidate();
      return true;
    }
    if (h.part == Pan) {
      fP->linkStart(e.mods & kPrimary ? -1 : fTrack, "pan");
      if (e.clicks >= 2) { setPan(0, true); fP->linkMove(fTrack, 0, true, true); return true; }  // all of them to the centre
      fDrag = Pan; fGrab = panKind() == 3 ? p.y() : p.x(); fStartV = (float)trk()->pan;
      return true;
    }
    if (fDrag == Send) { pointer({PointerEvent::Move, e.x, e.y, 0, 1, e.mods}, p); return true; }
    return true;
  }
  if (fScrolling && e.kind != PointerEvent::Down) {
    SkRect w = winRect();
    const float x = w.left() + p.x(), y = w.top() + p.y(), by = slim() ? y - fDownAt.y() : x - fDownAt.x();
    if (!fCabling && std::fabs(by) > 4) fCabling = true;
    if (fCabling) { fP->scrollStrips(by); fDownAt = {x, y}; }
    if (e.kind == PointerEvent::Up) {
      fScrolling = false;
      if (std::exchange(fWasOnly, false) && !fCabling) fP->selectNone();
      else if (!fCabling && fDownPart == Pic && !master() && e.button == 0) fP->openLater(fTrack, MixerPanel::kSecPic);  // a click on the picture opens it
    }
    return true;
  }
  if (e.kind == PointerEvent::Move && fPanAxis == 0 && (fDrag == Pan || fSplit.held())) {
    const float dx = std::fabs(p.x() - fDownAt.x()), dy = std::fabs(p.y() - fDownAt.y());
    if (dx >= dy && dx > 0) fPanAxis = 1;
    else if (dy < 4) return true;  // not told apart yet
    else { fPanAxis = 2; fSplit.drop(); fDrag = Pan; wideDown(p.y()); }
  }
  if (fPanAxis == 2 && fDrag == Pan && e.kind != PointerEvent::Down) {
    if (e.kind == PointerEvent::Move) setWide(fWide0 + (fDownY - p.y()) / 60 * (fine ? 0.1f : 1.f), false);
    else { fDrag = None; setWide(fLiveWide, true); fPanAxis = 0; }
    invalidate();
    return true;
  }
  if (fSplit.held() && e.kind != PointerEvent::Down) {  // a split pan in the hand
    MixerPanel* P = fP;
    P->holdStrips = true;
    fSplit.drag(e, p);
    P->holdStrips = false;
    invalidate();
    if (e.kind == PointerEvent::Up) P->valuesChanged();
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag != None) {
    switch (fDrag) {
      case FxSlot: {
        if (slim()) break;  // the panel's list moves them
        if (!fCabling && std::hypot(p.x() - fDownAt.x(), p.y() - fDownAt.y()) > 5) fCabling = true;
        if (fCabling) { SkRect w = winRect(); fP->fxDragMove(fTrack, fDragIndex, {w.left() + p.x(), w.top() + p.y()}, (e.mods & (kAlt | kShift)) != 0); }
        break;
      }
      case Fader: {
        if (fSoft && std::fabs(along(p) - fGrab) <= 3) break;
        if (std::exchange(fSoft, false)) fGrab = along(p);
        float pos = fStartV - (along(p) - fGrab) / faderLong() * (fine ? 0.1f : 1.f);
        setGain(faderGain(pos), false);
        fP->linkMove(fTrack, faderGain(pos), false);
        break;
      }
      case Pan: {  // a full dial turns up and down
        const float by = panKind() == 3 ? (fGrab - p.y()) / 60 : (p.x() - fGrab) / std::max(1.f, fPan.width() / 2);
        setPan(fStartV + by * (fine ? 0.1f : 1.f), false);
        fP->linkMove(fTrack, fLivePan, false);
        break;
      }
      case More: dialMove(e, p); break;
      case Arm: case Mute: case Solo: fP->screen()->swipeOver(fP->passed(fTrack, fDrag, {winRect().left() + p.x(), winRect().top() + p.y()})); break;
      case Send: {
        std::vector<int> rets = returnsFor(S, fTrack);
        if (fDragIndex < (int)rets.size()) {
          SkRect r = sendRect(fDragIndex);
          if (fSendName && std::fabs(p.x() - fGrab) <= 3) break;  // so far a click on the name
          fSendName = false;
          const SkRect bar = sendBar(r);
          const float x0 = bar.left(), x1 = bar.right();
          if (fSendDial) fLiveSend = std::clamp(fStartV + (fGrab - p.y()) / 120.0 * (fine ? 0.1 : 1.0), 0.0, 1.0);  // an opened send's dial turns up and down
          else fLiveSend = std::clamp((p.x() - x0) / std::max(1.f, x1 - x0), 0.f, 1.f);
          const std::string rid = S->tracks[rets[fDragIndex]].id;
          fP->holdStrips = true;  // a lane may start or go off: keep this strip alive
          const auto t = fP->screen()->touchKnob("t:" + trk()->id + ":sd-" + rid, fLiveSend, fTouching ? 1 : 0);
          fP->holdStrips = false;
          fTouching = true;
          if (t == ArrangeScreen::Touched::Free) fP->live(rid, "send", fLiveSend, trk()->id);
          fP->linkMove(fTrack, fLiveSend, false);
          invalidate();
        }
        break;
      }
      case Out: {
        if (slim()) break;
        if (!fCabling && std::hypot(p.x() - fDownAt.x(), p.y() - fDownAt.y()) > 5) fCabling = true;
        if (fCabling) { SkRect w = winRect(); fP->cableMove(fTrack, {w.left() + p.x(), w.top() + p.y()}); }
        break;
      }
      case Grip: {
        fLiveW = std::clamp(fStartV + (p.x() - fGrab), 56.f, 260.f);
        place(fH);  // smooth: the strip follows every move, the row lays out again
        fP->fitWidth();  // and the window with it
        break;
      }
      default: break;
    }
    return true;
  }
  if (e.kind == PointerEvent::Up && fDrag != None) {
    Part d = fDrag;
    fDrag = None;
    if (d == Throw) { invalidate(fThrowR); fP->screen()->throwUp(); return true; }
    if (d == More) { dialUp(); invalidate(); return true; }
    if (d == Arm || d == Mute || d == Solo) {
      MixerPanel* P = fP;
      P->screen()->swipeOver(P->passed(fTrack, d, {winRect().left() + p.x(), winRect().top() + p.y()}));
      P->screen()->swipeEnd();
      if (d != Arm) P->noteStep();
      return true;
    }
    if (d == Send && std::exchange(fSendName, false)) { invalidate(); fP->openLater(fTrack, MixerPanel::kSecSends); return true; }  // it stayed a click on the name
    if (d == FxSlot) {
      if (fCabling) { SkRect w = winRect(); fCabling = false; fP->fxDragEnd(fTrack, fDragIndex, {w.left() + p.x(), w.top() + p.y()}, (e.mods & (kAlt | kShift)) != 0); }
      else if (slim()) fP->focusPane()->openFx(fDragIndex);  // the panel shows its dials
      else if (!master()) fP->openLater(fTrack, MixerPanel::kSecFx, fDragIndex);  // a click on an effect opens the channel's effects, this one first
      return true;
    }
    if (d == Out) {
      if (fCabling) { SkRect w = winRect(); fCabling = false; fP->cableEnd(fTrack, {w.left() + p.x(), w.top() + p.y()}, (e.mods & kAlt) != 0); }
      else outMenu();
      return true;
    }
    if (d == Fader && fSoft) {  // it stayed a click
      fSoft = false;
      if (std::exchange(fSoftNum, false)) typeGain();
      else if (e.mods & kShift) fP->selectToggle(fTrack);
      else fP->selectOnly(fTrack);
    } else if (d == Fader && fLiveGain >= 0) { const double g = fLiveGain; setGain(g, true); fP->linkMove(fTrack, g, true); }
    else if (d == Pan && fLivePan > -2) { const double v = fLivePan; setPan(v, true); fP->linkMove(fTrack, v, true); }
    else if (d == Send && fSendDial && !fTouching) fLiveSend = -1;  // a dial that was pressed and not turned
    else if (d == Send && fLiveSend >= 0) {
      std::vector<int> rets = returnsFor(S, fTrack);
      std::string rid = S->tracks[rets[fDragIndex]].id;
      fTouching = false;
      fP->holdStrips = true;
      const auto t = fP->screen()->touchKnob("t:" + trk()->id + ":sd-" + rid, fLiveSend, 2);
      fP->holdStrips = false;
      const double v = std::exchange(fLiveSend, -1);
      if (t == ArrangeScreen::Touched::Written) { fP->linkMove(fTrack, v, true); fP->valuesChanged(); invalidate(); return true; }
      bool had = sendLevel(*trk(), rid) > 0;
      S->setSend(fTrack, rid, v);
      if (!had && fP->opts.sendPre) { S->amendNext(); S->setSendPre(fTrack, rid, true); }
      fP->commit(!had);  // a send that did not exist yet needs the scene again
      fP->linkMove(fTrack, v, true);
    } else if (d == Grip && fLiveW > 0) {
      float w = fLiveW;
      fLiveW = 0;
      S->setMixerWidth(fTrack, w);
      fP->commit(false);
      place(fH);
    }
    invalidate();
    return true;
  }
  return e.kind == PointerEvent::Up;
}

// what shows only while the pointer is here: "+ effect", and the dB numbers in full
void MixerStrip::hoverChanged() {
  if (!hovered()) fOnGrip = false;
  if (fP->opts.meters) return;
  invalidate();
}

bool MixerStrip::scroll(const ScrollEvent& e, SkPoint p) {
  if (slim()) return false;  // rows: the wheel goes up and down through them
  // the wheel over a fader, the pan box or a send changes it (Alt = fine); sideways, and everywhere else, it scrolls the row
  if (std::fabs(e.dx) > std::fabs(e.dy) || e.dy == 0) return false;
  const Hit h = hit(p);
  if (h.part == More && scrollOpen(e.dy)) return true;  // the opened effects, when they are more than fit
  if (h.part != Fader && h.part != Send && (h.part != Pan || master())) return false;
  if (!e.momentum && fDrag == None) wheel(h, e.dy * (e.mods & kAlt ? 0.0004f : 0.002f));  // the finger left the pad: no drifting on
  return true;
}

void MixerStrip::wheel(Hit h, float by) {
  song::Song* S = fP->song();
  if (!S) return;
  const std::vector<int> rets = h.part == Send ? returnsFor(S, fTrack) : std::vector<int>{};
  if (h.part == Send && h.index >= (int)rets.size()) return;
  const std::string rid = h.part == Send ? S->tracks[rets[h.index]].id : "";
  const double was = h.part == Fader ? faderPos(gain()) : h.part == Pan ? (trk()->pan + 1) / 2 : sendLevel(*trk(), rid);
  const bool on = h.part == fWheelOn.part && h.index == fWheelOn.index && now() - fWheelT < 0.6 && std::fabs(was - fWheelV) < 0.02;
  const double v = std::clamp((on ? fWheelV : was) + by, 0., 1.);
  if (!on && v == was) return;
  const char* key = h.part == Fader ? "vol" : "pan";
  const std::string pid = "t:" + (master() ? std::string() : trk()->id) + ":" + (h.part == Send ? "sd-" + rid : key);
  if (on && (master() || !fP->screen()->knobOwned(pid))) S->amendNext();
  fWheelOn = h;
  fWheelT = now();
  fWheelV = v;
  if (h.part == Fader) { fP->linkStart(fTrack); setGain(faderGain((float)v), true); fP->linkMove(fTrack, faderGain((float)v), true); }
  else if (h.part == Pan) { fP->linkStart(fTrack, "pan"); setPan(v * 2 - 1, true); fP->linkMove(fTrack, v * 2 - 1, true); }
  else {
    using T = ArrangeScreen::Touched;
    fP->linkStart(fTrack, rid);
    fP->holdStrips = true;
    const T t = fP->screen()->touchKnob(pid, v, 0);
    if (t != T::Free) fP->screen()->touchKnob(pid, v, 2);
    fP->holdStrips = false;
    if (t == T::Free) {
      const bool had = was > 0;
      fP->live(rid, "send", v, trk()->id);
      S->label("Send to " + S->tracks[rets[h.index]].name);
      S->setSend(fTrack, rid, v);
      fP->commit(!had);
    }
    fP->linkMove(fTrack, v, true);
  }
  invalidate();
}

void MixerStrip::meter(const song::Meter& m) {
  fL = m.l;
  fR = m.r;
  if (fP->notePeak(master() ? "@master" : trk() ? trk()->id : "", std::max(m.l, m.r))) {
    invalidate(fPeak);
    if (master() && !fP->opts.meters) invalidate(clipRect());
  }
  panStep();
  if (!fPan.isEmpty() && (panKind() == 2 || panKind() == 3)) {  // the dials' marker moves half a point at a time at most, so a steady sound redraws nothing
    const float e = m.l * m.l + m.r * m.r;
    float b = -9;
    if (e > 1e-6f) {
      b = std::asin(std::clamp((m.r * m.r - m.l * m.l) / e, -1.f, 1.f)) * 2 / 3.14159265f;
      if (fBal > -2) b = fBal * 0.6f + b * 0.4f;
    }
    if ((b > -2) != (fBal > -2) || std::fabs(b - fBal) * fPan.width() / 2 > 0.7f) { fBal = b; invalidate(fPan.makeOutset(0, 5)); }
  }
  if (std::fabs(m.corr - fCorr) > 0.01f) { fCorr = m.corr; if (!fStereo.isEmpty()) invalidate(fStereo); }
  if (master() && m.tp > fTpMax) { fTpMax = m.tp; if (!fTruePk.isEmpty()) invalidate(fTruePk); }
  if (master() && !fTarget.isEmpty() && std::fabs(m.lufsS - fLufsS) >= 0.05f) invalidate(fTarget);
  if (fP->opts.clipFlash && std::max(m.l, m.r) > 1) { if (fFlashT <= 0) invalidate(); fFlashT = now(); }
  else if (fFlashT > 0 && now() - fFlashT > 0.6) { fFlashT = 0; invalidate(); }
  if (master() && !fLoud.isEmpty()) {  // the big number and the peak show one decimal: drawn again only when that changes
    auto tenth = [](float v) { return std::lround(std::clamp(v, -99.f, 99.f) * 10); };
    auto db = [](float v) { return v > 1e-6f ? 20 * std::log10(v) : -99.f; };
    if (tenth(m.lufsS) != tenth(fLufsS) || tenth(db(m.tp)) != tenth(db(fTp))) invalidate(fLoud);
  }
  if (master()) { fTp = m.tp; fLufsM = m.lufsM; fLufsS = m.lufsS; }
  if (!fCol.isEmpty()) {  // the column shows the average, solid, under the peak: each side its share of the engine's one value
    // (the engine measures it over one short meter period: here it is calmed to about a third of a second, so it reads as
    // the body of the sound under the peaks)
    const double tn = now(), dt = fColT < 0 ? 0.3 : std::clamp(tn - fColT, 0.0, 0.3);
    fColT = tn;
    if (m.rms < 0) fColPow *= 0.5;  // not measured: it only falls
    else fColPow += (double(m.rms) * m.rms - fColPow) * (1 - std::exp(-dt / (fP->opts.shows == MixerOpts::kK14 ? 0.6 : 0.3)));
    const float pk = std::max(m.l, m.r);
    const int shows = fP->opts.shows;
    float v = (float)std::sqrt(fColPow);
    if (shows == MixerOpts::kVu) v = fNeedle += (std::max(0.f, m.rms) - fNeedle) * (float)(1 - std::exp(-dt / 0.065));  // 99 % after 300 ms
    else if (shows == MixerOpts::kPpm) v = fNeedle = std::max(pk, fNeedle * (float)std::pow(10, -11.8 * dt / 20));       // up at once, 20 dB down in 1.7 s
    if (pk <= 1e-6f && m.rms <= 0) fNeedle = shows == MixerOpts::kPpm && m.rms == 0 ? fNeedle : 0;
    // each side's share of the one value; a slow needle keeps the last share while the sound is gone
    if (pk > 1e-6f) { fShare[0] = m.l / pk; fShare[1] = m.r / pk; }
    const bool slow = shows == MixerOpts::kPpm && fNeedle > 1e-4f;
    const float al = pk > 1e-6f || slow ? faderPos(v * fShare[0]) : 0, ar = pk > 1e-6f || slow ? faderPos(v * fShare[1]) : 0;
    const bool both = shows == MixerOpts::kPeakRms || shows == MixerOpts::kK14, peak = shows == MixerOpts::kPeakOnly;
    const float pl = faderPos(m.l), pr = faderPos(m.r);
    fMeter->setAverage(peak ? pl : al, peak ? pr : ar);
    fMeter->setLevel(both || peak ? pl : al, both || peak ? pr : ar);  // on the fader's scale, so a level reads against the cap and the dB numbers
  } else fMeter->setLevel(levelPos(m.l), levelPos(m.r));
  if (!fPanScope->hidden() && !fPanScope->folded) {  // Cross: across = the difference, up = what both sides share
    std::vector<SkPoint> pts;
    const float pk = std::max(m.l, m.r);
    if (m.scope.size() >= 2 && pk > 0) {
      // (the frames come scaled to their own peak, so the cloud keeps its size and stays inside the diamond; a quiet sound
      // draws a little smaller)
      const float k = (0.6f + 0.4f * std::sqrt(std::min(pk, 1.f))) / 254.f;
      for (size_t f = 0; f + 1 < m.scope.size(); f += 8)  // 32 of the 256 frames
        pts.push_back({(m.scope[f + 1] - m.scope[f]) * k, (m.scope[f] + m.scope[f + 1]) * k});
    }
    fPanScope->setScope(pts);
  } else if (!fPanScope->hidden()) {  // Dots: up = middle, across = side, both against the recent peak
    std::vector<SkPoint> pts;
    const float lv = std::max(m.l, m.r) / 127.f * 0.7071f;
    if (m.scope.size() >= 2 && lv > 0) {
      float pk = 0;
      for (size_t f = 0; f + 1 < m.scope.size(); f += 2) pk = std::max(pk, float(std::abs(m.scope[f]) + std::abs(m.scope[f + 1])));
      fPanPk = std::max(pk * lv, fPanPk * 0.92f);
      const float gain = lv / std::max(0.02f, fPanPk);
      for (size_t f = 0; f + 1 < m.scope.size(); f += 8) {  // 64 of the 256 frames
        float mid = (m.scope[f] + m.scope[f + 1]) * gain, side = (m.scope[f + 1] - m.scope[f]) * gain;
        if (mid < 0) { mid = -mid; side = -side; }
        const float as = std::fabs(side);
        if (mid + as < 1e-4f) continue;
        // a log curve across: a narrow sound shows some width, a very wide one stays on the screen
        const float across = std::copysign(std::log(1 + 6 * std::min(1.f, as)) / std::log(7.f), side), up = std::min(1.f, mid);
        pts.push_back({across, as > mid * 1.8f ? -up : up});
      }
    }
    fPanScope->setScope(pts);
  }
  if (!fHist->hidden()) {  // every meter line since the last look becomes one column: nothing skipped, no stepping
    auto mark = [this](float l, float r) -> uint8_t {  // an onset, and the sides that reached 0 dB
      const float p = std::max(l, r);
      uint8_t k = (l >= .995f ? HistoryView::kClipL : 0) | (r >= .995f ? HistoryView::kClipR : 0);
      fHitAvg = fHitAvg * .88f + p * .12f;
      if (++fHitGap >= 3 && p > .04f && p > fHitAvg * 1.55f + .01f) { k |= HistoryView::kHit; fHitGap = 0; }
      return k;
    };
    if (m.cols.empty()) fHist->push(m.l, m.r, m.scope, mark(m.l, m.r));
    else for (const song::Meter::Col& c : m.cols) fHist->push(c.l, c.r, c.scope, mark(c.l, c.r));
  }
  if (!fPicView->hidden()) fPicView->push(m.l, m.r, m.rms, m.scope);
  if (!fPanPic->hidden()) fPanPic->push(m.l, m.r, m.rms, m.scope);
  if (fP->clashLive) {  // a Clash picture shows somewhere: where this channel sits, calmed to about a second
    const double tn = now(), dt = fToneT < 0 ? 0.05 : std::clamp(tn - fToneT, 0.0, 0.25);
    fToneT = tn;
    float in[3] = {0, 0, 0};
    if (const float pk = std::max(m.l, m.r); pk > 0 && m.scope.size() >= 2) picTone(m.scope, pk, in);
    const float k = 1 - (float)std::exp(-dt / 0.6);
    for (int i = 0; i < 3; ++i) fToneAvg[i] += (in[i] - fToneAvg[i]) * k;
  }
  if (fP->opts.meters) levelNumbers(m);
  if (fOpen && !fOpenReads.isEmpty()) openReads(m);
  if (fP->focusView()) fP->fPane->meter(fTrack, m);  // the large picture, when it is this channel's
}

// ============================================================================================ panel

bool MixerPanel::glassOn() const { return texturesOn && fullGlass("mixer"); }
MixerPanel::MixerPanel(ArrangeScreen* s) : fS(s) {
  mixHiddenFlag() = false;  // mixer/blind.h: no Blind test runs in a new Mixer
  clips = true;
  lightRoom = true;
  coversMeters = true;  // task NPF: the track header meters under the Mixer stay under it
  outset = 9;           // the drawn shadow around the floating window
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(node(), YGEdgeLeft, fX);
  YGNodeStyleSetPosition(node(), YGEdgeTop, fY);
  height(fHeight + tabH());
  padding(0, kEdge);
  YGNodeStyleSetPadding(node(), YGEdgeTop, tabH());  // the title has its own room over the channels: it covers nothing
  fCmpBar = addChild(makeCompareBar(this));  // under the pill, opened by the square arrow (mixer/compare.cpp)
  fCmpBar->setHidden(true);
  fBody = add<View>();
  fBody->row().grow();
  fStage = fBody->add<StagePane>(this);  // the room, before the picked channel (mixer/stage.cpp)
  fStage->setHidden(true);
  fNames = fBody->add<PartNames>(this);
  fArea = fBody->add<StripsArea>(this);
  fPane = fBody->add<FocusPane>(this);  // between the channels and the Master (mixer/focus.cpp)
  fPane->setHidden(true);
  fSide = fBody->add<StagePanel>(this, fStage);
  fSide->setHidden(true);
  fBlindView = addChild(makeBlindCover(this));  // in the channels' place during a blind test
  fBlindView->setHidden(true);
  fLane = add<CableLane>(this);
  fLane->setHidden(true);
  add<View>()->height(8);  // the bottom border: drag it to resize
  // the tab last: it draws over the strips (task WLP4: VCA, Snapshots, Routing, Guard sit in the Master strip)
  // (the one tab every window has, standing on the window here; dragging its empty part moves the Mixer: MixerPanel::pointer)
  // the x on the pill goes the Mixer button's way, so that the button at the bottom goes out with it (hands-on test of 1.845)
  WinTab* tab = add<WinTab>("Mixer", [this] { if (!hidden()) fS->toggleMixer(); }, nullptr, false);
  fHeader = tab;
  tab->stand();
  tab->ground = [] { return pageC(kSlate); };
  setGlass("mixer");
  tab->stays = true;  // it shows which mix is on, how many channels are linked and the picture in use: it does not hide
  hitPad = 6;  // the few points around it are a place to take it by
  tab->onGear = [this](SkPoint at) { if (settingsOpen()) closeSettings(); else openSettings(at); };
  // beside the name: the views, the one that shows is filled
  for (int v = 0; v < MixerOpts::kViews; ++v) {
    static constexpr float kWide[3] = {52, 42, 42};
    static const char* const kTip[3] = {"Console: every channel with its picture, effects, output, pan and level", "Focus: thin channels, and the selected one large, with its picture, effects, sends and note",
                                         "Stage: every channel in a room, where you hear it from. Drag them, choose the room, let them move"};
    TabTool t{MixerOpts::viewName(v)};
    t.wide = kWide[v];
    t.goes = 2;  // in a narrow Mixer one button that says which view is on, and opens the three
    t.folds = true;
    t.lit = [this, v] { return view() == v; };
    t.run = [this, v] { setView(v); };
    t.tip = kTip[v];
    fViewBtn[v] = tab->addSideTool(std::move(t));
  }
  {
    TabTool one{"View"};
    one.live = [this] { return std::string(MixerOpts::viewName(view())); };
    one.wide = 56;
    one.arrow = true;
    one.comes = 2;
    one.tip = "The Mixer's view: Console, Focus or Stage";
    one.run = [this] {
      if (!window() || !fOneView) return;
      std::vector<MenuItem> m;
      for (int v = 0; v < MixerOpts::kViews; ++v) {
        MenuItem i{MixerOpts::viewName(v), [this, v] { setView(v); }};
        i.check = true;
        i.checked = view() == v;
        i.tip = fViewBtn[v]->tip;
        m.push_back(std::move(i));
      }
      const SkRect r = fOneView->winRect();
      openMenu(*window(), std::move(m), {r.left(), r.bottom() + 6});
    };
    fOneView = tab->addSideTool(std::move(one));
  }
  // then how many channels move together, only while two or more are selected
  {
    TabTool link{"Linked"};
    link.live = [this] { return std::to_string(linked()) + " linked"; };
    link.wide = 58;
    link.there = [this] { return linked() > 0; };
    link.goes = 8;
    link.say = "Unlink the selected channels";
    link.run = [this] { selectOnly(fS->selTrack); };
    link.tip = "Linked faders: the selected channels move together, by the same dB. Click: only the first stays selected.";
    fLinkBtn = tab->addSideTool(std::move(link));
  }
  // What the Mixer shows, behind one button: the picture, the level meters, the cables, the output's volume, the history.
  // The steps in which the title lets go of buttons in a narrow Mixer (WinTab::fit): 2 the three views become one button,
  // 3 Show, 6 the name, 7 Ref, 8 "2 linked", 9 the compare arrow. They stand in the "…" menu then. A, B, the gear and
  // the X never go.
  {
    TabTool show{"Show"};
    show.wide = 54;
    show.live = [] { return std::string("Show"); };
    show.arrow = true;
    show.goes = 3;
    show.say = "Show\xE2\x80\xA6";
    show.lit = [this] { return opts.meters || (opts.cables && !wideView()); };
    show.tip = "Show: the picture on every channel, level meters, cables, the output volume and the Mixer's history";
    show.run = [this] {
      if (!window() || !fShowBtn) return;
      const SkRect r = toolRect(fShowBtn);
      openMenu(*window(), showItems(), {r.left(), r.bottom() + 4});
    };
    fShowBtn = tab->addTool(std::move(show));
  }
  tab->nameGoes = 6;
  // At the pill's end, between the gear and the X: A and B, the square arrow that opens the compare bar, and Ref.
  // A and B are lit buttons of the light engine, the same size on and off. In a blind test they are 1 and 2.
  for (int k : {0, 1}) {
    TabTool ab{k ? "B" : "A"};
    ab.wide = 20;
    ab.lamp = 0xff4f8ef7;  // both in the accent's blue: one colour says what is chosen
    ab.live = [this, k] { return std::string(fBlind ? (k ? "2" : "1") : (k ? "B" : "A")); };
    ab.lit = [this, k] { return (fBlind ? blindMix(k) : k) == mixAB(); };
    ab.run = [this, k] { pickMix(k); };
    ab.tip = k ? "Mix B: a second mix of the same song (volume, pan, mute, solo). The mix you leave keeps its settings."
               : "Mix A: the first of two mixes to compare (volume, pan, mute, solo). The mix you leave keeps its settings.";
    fMixBtn[k] = tab->addEndTool(std::move(ab));
  }
  {
    TabTool cmp{"Compare"};
    cmp.square = [this] { return fCmpOpen; };
    cmp.run = [this] { setCompare(!fCmpOpen); };
    cmp.goes = 9;
    cmp.say = "Compare A and B";
    cmp.tip = "Compare: the two mixes side by side, with their loudness, Match loudness, Blind test and Switch on the bar";
    fCmpBtn = tab->addEndTool(std::move(cmp));
    TabTool ref{"Ref"};
    ref.wide = 30;
    ref.lit = [this] { return fRefShown; };
    ref.run = [this] { if (runCmd) runCmd("ref.flip"); refChanged(); };
    ref.goes = 7;
    ref.say = "Hear the reference song";
    ref.also = [this] {
      MenuItem line;
      line.label = "Thin line in the Map";
      line.sub = "the reference's spectrum behind yours";
      line.check = true;
      line.checked = fS->mapPanel() && fS->mapPanel()->refLine;
      line.run = [this] { if (runCmd) runCmd("ref.line"); };
      return std::vector<MenuItem>{{"Reference songs\xE2\x80\xA6", [this] { if (runCmd) runCmd("ref.panel"); }}, line};
    };
    ref.tip = "Ref: hear your reference song in place of the mix, at the same loudness. Right-click: the reference songs.";
    auto also = ref.also;
    fRefBtn = tab->addEndTool(std::move(ref));
    fRefBtn->menuMark = false;
    fRefBtn->onRightClick = [this, items = std::move(also)] { const SkRect r = fRefBtn->winRect(); openMenu(*window(), items(), {r.left(), r.bottom() + 4}); };
  }
  fSetBtn = tab->gear;
  fSetBtn->tip = "Mixer settings: what the strips show, strip width, VCA, snapshots, routing, guard";
  tab->shut->tip = "Close the Mixer";
  tab->shut->cmd = "view.mixer";
  fHeader->tip = "Drag the tab to move the Mixer";
}

song::Song* MixerPanel::song() const { return fS->song(); }
song::Engine& MixerPanel::engine() { return fS->engine(); }

std::vector<MenuItem> MixerPanel::showItems() {
  std::vector<MenuItem> m;
  const auto under = [this] { const SkRect r = toolRect(fShowBtn); return SkPoint{r.left(), r.bottom() + 4}; };
  MenuItem pic{std::string("Picture: ") + (opts.picture ? picName(opts.pic) : "None"), [this, under] { openPictures(-2, under()); }};
  pic.tip = "What every channel shows over its effects. A right-click on one channel's picture gives it its own.";
  m.push_back(std::move(pic));
  MenuItem lev{"Level meters", [this] { opts.meters = !opts.meters; optsChanged(); }};
  lev.check = true;
  lev.checked = opts.meters;
  lev.tip = "Every channel's level, peak and average, and the loudness of the mix";
  m.push_back(std::move(lev));
  MenuItem cab{"Cables", [this] { if (wideView()) { setView(MixerOpts::kConsole); setCables(true); } else setCables(!opts.cables); }};
  cab.check = true;
  cab.checked = opts.cables && !wideView();
  cab.tip = "The sends, group outputs and sidechains as cables under the channels. Drag from the dot under a channel to make a new one.";
  m.push_back(std::move(cab));
  MenuItem vol{"Output volume\xE2\x80\xA6", [this] { openVolume(); }};
  vol.tip = "How loud your speakers or headphones are";
  m.push_back(std::move(vol));
  MenuItem his{"History\xE2\x80\xA6", [this, under] { openHistory(under()); }};
  his.tip = "Every move made on the Mixer, newest first. Click a line to go back to it.";
  m.push_back(std::move(his));
  return m;
}

void MixerPanel::open(bool on) {
  if (!on) fStage->close();
  setHidden(!on);
  if (!on) {
    closeSettings();
    if (fBlind) setBlind(false);
    fWaitMix = -1;
    if (fMatchDb != 0) { fMatchDb = 0; if (sendListen) sendListen(); }  // nothing is turned down behind a closed Mixer
  }
  engine().scopes(on);
  if (on) { rebuild(); fitArea(); }
  if (on) noteStep(nullptr, true);  // the history starts from the mixer as it is opened: a first switch to B is a line of its own
  if (on && opts.sendsOnOpen && !opts.sends) { opts.sends = true; optsChanged(); }
  if (window()) window()->invalidateAll();
}

std::vector<MenuItem> MixerPanel::newReturnItems(int tr) {
  std::vector<MenuItem> items;
  MixerPanel* P = this;
  for (const char* ty : {"reverb", "delay"}) {
    MenuItem nr; nr.label = std::string("New ") + ty + " return, send this track";
    nr.run = [P, tr, ty] {
      const FxInfo* f = fxInfo(ty);
      if (!f) return;
      const int n = P->song()->addReturn(f->type, f->defaults, tr);
      if (n < 0) return;
      P->opts.sends = true;  // the strips show the sends from now on
      if (P->onOpts) P->onOpts(P->opts);
      const std::string say = P->song()->tracks[n].name + " added with " + f->name + ". " + P->song()->tracks[tr].name + " sends to it at 50%.";
      P->screen()->edited(true);
      if (P->window()) P->window()->notify(say, 1);
    };
    items.push_back(nr);
  }
  return items;
}

// ---- selecting (Ilja, 23 Dec 2026): the Mixer's selection is the arrangement's track selection
bool MixerPanel::isSelected(int track) const {
  if (track < 0) return fS->masterSelected();
  song::Song* S = song();
  return S && track < (int)S->tracks.size() && (fS->trackShown(track) || fS->trackSel.count(S->tracks[track].id) > 0);
}

// Selecting a track first writes a device's dial that is still waiting, which reports a changed song: the pressed strip stays.
void MixerPanel::selectOnly(int track) {
  holdStrips = true;
  fS->setTrackSel({});
  if (track < 0) fS->selectMaster();
  else fS->selectTrack(track);
  holdStrips = false;
  valuesChanged();
}

void MixerPanel::selectToggle(int track) {
  song::Song* S = song();
  if (!S || track < 0 || track >= (int)S->tracks.size()) return;
  std::set<std::string> ids = fS->trackSel;
  const int from = fS->selTrack;
  const bool shown = from >= 0 && from < (int)S->tracks.size() && fS->trackShown(from);
  if (ids.empty() && shown) ids.insert(S->tracks[from].id);  // the selected track is the first of them
  const std::string id = S->tracks[track].id;
  int main = shown ? from : -1;  // the one the arrangement shows as selected
  if (ids.erase(id)) {
    if (ids.empty()) { selectNone(); return; }
    if (track == main) main = -1;
  } else ids.insert(id);
  if (main < 0)
    for (size_t i = 0; i < S->tracks.size() && main < 0; ++i) if (ids.count(S->tracks[i].id)) main = (int)i;
  holdStrips = true;
  fS->selectTrack(main);
  fS->setTrackSel(ids.size() > 1 ? ids : std::set<std::string>{});  // one alone is simply the selected track
  holdStrips = false;
  valuesChanged();
}

void MixerPanel::selectNone() {
  holdStrips = true;
  fS->selectNoTrack();
  holdStrips = false;
  valuesChanged();
}

int MixerPanel::linked() const {
  song::Song* S = song();
  if (!S || fS->trackSel.size() < 2) return 0;
  int n = 0;
  for (const song::Track& t : S->tracks) n += fS->trackSel.count(t.id) ? 1 : 0;
  return n > 1 ? n : 0;
}

std::vector<int> MixerPanel::linkedTo(int track) const {
  std::vector<int> v = track < 0 ? std::vector<int>{} : fS->severalTracks(track);
  v.erase(std::remove(v.begin(), v.end(), track), v.end());
  return v;
}

// ---- linked channels: two or more selected ones move together. A fader takes the others along by the same dB, a pan and a
// send by the same way (key: "vol", "pan", or the return a send goes to)
void MixerPanel::linkStart(int track, const std::string& key) {
  fLink.clear();
  fLinkOf = track;
  fLinkKey = key;
  fLinkWait = fLinkLanes = false;
  song::Song* S = song();
  if (!S || track < 0 || track >= (int)fStrips.size()) return;
  fLinkSteps = S->history().undoSteps().size();
  auto value = [&](int i) { const song::Track& t = S->tracks[(size_t)i]; return key == "vol" ? t.vol : key == "pan" ? t.pan : sendLevel(t, key); };
  fLinkFrom = key == "vol" ? fStrips[(size_t)track]->gain() : value(track);
  for (int i : linkedTo(track)) {
    if (i >= (int)fStrips.size()) continue;
    if (key != "vol" && key != "pan") {  // not every channel can send there (a return into itself)
      const std::vector<int> r = returnsFor(S, i);
      if (std::none_of(r.begin(), r.end(), [&](int k) { return S->tracks[(size_t)k].id == key; })) continue;
    }
    fLink.push_back({i, value(i)});
  }
}

void MixerPanel::linkMove(int track, double to, bool done, bool all) {
  song::Song* S = song();
  if (!S || fLink.empty() || track != fLinkOf || track >= (int)S->tracks.size()) return;
  const bool vol = fLinkKey == "vol", pan = fLinkKey == "pan";
  auto pid = [&](int i) { return "t:" + S->tracks[(size_t)i].id + ":" + (vol || pan ? fLinkKey : "sd-" + fLinkKey); };
  fLinkWait |= fS->writing(pid(track));  // the held one is written as automation, one knob at a time: the others stay where they are
  if (!fLinkWait && !std::exchange(fLinkLanes, true)) {  // as for the held one: their automation goes off
    bool off = false;
    for (const auto& [i, was] : fLink)
      if (i < (int)S->tracks.size() && fS->laneRuns(pid(i))) off |= S->setLaneOff(i, "p:" + pid(i), true);
    if (off) {
      const bool held = std::exchange(holdStrips, true);  // the strip in the hand stays alive
      fS->edited(false);
      fS->autoChanged();
      holdStrips = held;
    }
  }
  // the held one's own change is the undo step the others join, unless a lane wrote it (then they make one of their own)
  bool join = done && !fS->knobOwned(pid(track)), reload = false;
  for (const auto& [i, was] : fLink) {
    if (i >= (int)S->tracks.size() || i >= (int)fStrips.size()) continue;
    MixerStrip* s = fStrips[(size_t)i];
    const song::Track& t = S->tracks[(size_t)i];
    const double v = fLinkWait ? was : all ? to : vol ? ArrangeScreen::moveWith(true, was, fLinkFrom, to) : std::clamp(was + to - fLinkFrom, pan ? -1.0 : 0.0, 1.0);
    const double mid = t.split ? song::panSide((t.panL + t.panR) / 2, v) : v;  // where the sound sits then
    if (vol) { if (audible(i)) live(t.id, "vol", v * S->vcaGain(t)); }
    else if (pan) live(t.id, "pan", v);
    else live(fLinkKey, "send", v, t.id);
    double& shown = vol ? s->fLiveGain : pan ? s->fLivePan : s->fLiveSend;
    s->fSendOf = vol || pan || done ? "" : fLinkKey;
    shown = done ? (pan ? -9 : -1) : v;
    if (vol || pan) alongBegin(i);
    if (!done || fLinkWait) {
      if (vol || pan) along(i, vol ? v : -9, pan ? mid : -9, 0);
      if (done) alongEnd(i);
      s->invalidate();
      continue;
    }
    if (!vol && !pan && was <= 0 && v <= 0) continue;  // no send there, and none comes
    if (join) S->amendNext();
    else S->label(vol ? "Volume of the linked channels" : pan ? "Pan of the linked channels" : "Send of the linked channels");
    join = true;
    if (vol || pan) {
      S->setTrackNum(i, fLinkKey.c_str(), v);
      along(i, vol ? v : -9, pan ? mid : -9, 2);
      continue;
    }
    if (was <= 0 && v > 0) reload = true;  // a send that did not exist yet needs the scene again
    S->setSend(i, fLinkKey, v);
    if (was <= 0 && opts.sendPre) { S->amendNext(); S->setSendPre(i, fLinkKey, true); }
  }
  if (!done) return;
  if (!fLinkWait) S->squashSince(fLinkSteps, vol ? "Volume of the linked channels" : pan ? "Pan of the linked channels" : "Send of the linked channels");
  fLink.clear();
  fLinkOf = -1;
  commit(reload);
}

// the channels whose button (Mute, Solo, record) the pointer has reached, counted from the one it was pressed on
std::vector<int> MixerPanel::passed(int track, int part, SkPoint at) const {
  std::vector<int> v;
  if (track < 0 || track >= (int)fStrips.size()) return v;
  const SkRect a = fArea->winRect(), from = fStrips[(size_t)track]->winRect();
  if (focusView()) {  // rows: up and down
    const float y = std::clamp(at.y(), a.top(), a.bottom());
    for (int i = 0; i < (int)fStrips.size(); ++i) {
      const MixerStrip* s = fStrips[(size_t)i];
      if (i == track || s->hidden()) continue;
      const SkRect w = s->winRect();
      if (w.top() > from.top() ? y >= w.top() + 3 : y <= w.bottom() - 3) v.push_back(s->track());
    }
    return v;
  }
  const float x = std::clamp(at.x(), a.left(), a.right());
  for (int i = 0; i < (int)fStrips.size(); ++i) {
    const MixerStrip* s = fStrips[(size_t)i];
    if (i == track || s->hidden()) continue;
    const SkRect w = s->winRect(), r = part == MixerStrip::Mute ? s->fMute : part == MixerStrip::Solo ? s->fSolo : s->fArm;
    const float l = r.isEmpty() ? w.centerX() : w.left() + r.left(), e = r.isEmpty() ? w.centerX() : w.left() + r.right();
    if (w.left() > from.left() ? x >= l : x <= e) v.push_back(s->track());
  }
  return v;
}

SkRect MixerPanel::stripRect(int track) const {
  for (const MixerStrip* s : fStrips) if (s->track() == track) return s->winRect();
  return SkRect::MakeEmpty();
}

void MixerPanel::focusStrip(int track) {
  if (focusView()) rowInSight(track);
  float x = 0, at = 0, w = 0;  // from the widths, because a Mixer that has just opened is not laid out yet
  for (MixerStrip* s : fStrips) {
    x += YGNodeStyleGetMargin(s->node(), YGEdgeLeft).value;
    if (s->track() == track) { at = x; w = s->stripW(); }
    x += s->stripW() + YGNodeStyleGetMargin(s->node(), YGEdgeRight).value;
  }
  if (w > 0 && !focusView()) {
    const float room = std::max(50.f, rowRoom());
    fArea->scrollOff.fX = std::clamp(room / 2 - at - w / 2, std::min(0.f, room - x - 8), 0.f);
  }
  fFocus = track;
  fFocusOn = true;
  fFocusEnd = now() + 1.6;
  wakeAt(fFocusEnd);
  invalidate();
}
void MixerPanel::wake(double t) {
  const int fold = std::exchange(fFoldTrack, -1);
  song::Song* S = song();
  if (S && fold >= 0 && fold < (int)S->tracks.size() && S->setFold(fold, !S->tracks[fold].fold)) fS->edited(false);
  if (S && fWaitMix >= 0 && fS->playing()) {  // Switch on the bar: the frame nearest to the bar line
    if (const double s = (fWaitBeat - fS->playBeat()) * 60 / std::max(20.0, S->bpm); s <= 0.009) doSwitch(fWaitMix);
    else if (s < 0.25) wakeAt(now() + s - 0.008);
  }
  if (fOpenWant.track != -2) {  // a click asked to open or close a channel's section
    const auto w = fOpenWant;
    fOpenWant.track = -2;
    openSection(w.track, w.sec, w.fx);
  }
  if (!fFocusOn) return;
  if (t < fFocusEnd - 0.01) { wakeAt(fFocusEnd); return; }
  fFocusOn = false;
  invalidate();
}

void MixerPanel::rebuild() {
  ++rebuilds;
  slimOpts();
  fArea->clearChildren();
  fStrips.clear();
  if (fMaster && fPinned) fBody->removeChild(fMaster);  // not pinned: it went with the strips
  fMaster = nullptr;
  song::Song* S = song();
  fRuns.clear();
  fSizing = -1;
  fOpenAt = S && !fOpenId.empty() ? S->trackIndex(fOpenId) : -1;  // the opened channel may have moved, or gone
  if (fOpenAt < 0) { fOpenId.clear(); fOpenSec = 0; fOpenFxAt = -1; }
  if (S) {
    // each stretch of channels that belong to one top-level group (a loose channel in between splits it)
    for (size_t i = 0; i < S->tracks.size(); ++i) {
      int g = (int)i;
      for (int k = 0; k < 12 && g >= 0 && !S->tracks[g].grp.empty(); ++k) if (const int up = S->trackIndex(S->tracks[g].grp); up >= 0) g = up; else break;
      if (S->tracks[g].kind != "group") continue;
      if (fRuns.empty() || fRuns.back().group != g || fRuns.back().last != (int)i - 1) fRuns.push_back({g, (int)i, (int)i, -1, -1});
      GroupRun& r = fRuns.back();
      r.last = (int)i;
      if (!S->tracks[i].hidden) { r.seen = (int)i; if (r.from < 0) r.from = (int)i; }
    }
    for (size_t i = 0; i < S->tracks.size(); ++i) {
      MixerStrip* m = fArea->add<MixerStrip>(this, (int)i);
      if (S->tracks[i].hidden) m->setHidden(true);  // inside a folded group
      fStrips.push_back(m);
    }
  }
  setGaps();  // before the widths are asked for: the row's width has the gaps in it
  fPinned = masterPinned();
  fMaster = (fPinned ? fBody : fArea)->add<MixerStrip>(this, -1);
  setGaps();
  if (S) {  // the guard's turn-down as saved
    fm::Value g = S->value().get("hg").get("g");
    fGuardG = fGuardSaved = g.isNum() ? (float)std::min(0.0, g.num()) : 0.f;
    S->guardLive = fGuardG;
  }
  placeAll();
}

// The room between the channels. Console: the channels of a group stand side by side with a hairline between them, the
// group's outline two points around them; loose channels stand six points apart. Level meters view: every channel is a
// card with a little room around it.
void MixerPanel::setGaps() {
  // the Focus view: the channels are rows, the Master the last one, and the panel stands under them
  const bool rows = focusView();
  YGNodeStyleSetFlexDirection(fBody->node(), rows ? YGFlexDirectionColumn : YGFlexDirectionRow);
  YGNodeStyleSetFlexDirection(fArea->node(), rows ? YGFlexDirectionColumn : YGFlexDirectionRow);
  YGNodeStyleSetMargin(fArea->node(), YGEdgeTop, rows ? kRowHead : 0);
  (rows ? fArea->scrollOff.fX : fArea->scrollOff.fY) = 0;
  if (fMaster) {
    YGNodeStyleSetMargin(fMaster->node(), YGEdgeTop, rows ? 0 : kStripTop);
    YGNodeStyleSetMargin(fMaster->node(), YGEdgeLeft, rows ? 0 : kMasterGap);
    YGNodeStyleSetMargin(fMaster->node(), YGEdgeRight, rows ? 0 : kMasterGap);
    fMaster->shrink(0);
  }
  for (MixerStrip* m : fStrips) {
    YGNodeStyleSetMargin(m->node(), YGEdgeTop, rows ? 0 : kStripTop);
    m->shrink(0);
    if (!rows) continue;
    YGNodeStyleSetMargin(m->node(), YGEdgeLeft, 0);
    YGNodeStyleSetMargin(m->node(), YGEdgeRight, 0);
    m->fHair = false;
  }
  if (rows) return;
  const bool cards = opts.meters;
  std::vector<int> in(fStrips.size(), -1);  // the run a channel is in (beside the Stage's room one stands alone)
  for (size_t k = 0; k < fRuns.size() && !stageView(); ++k)
    for (int i = fRuns[k].first; i <= fRuns[k].last && i < (int)in.size(); ++i) in[i] = fRuns[k].seen >= 0 ? (int)k : -1;
  for (size_t i = 0; i < fStrips.size(); ++i) {
    MixerStrip* m = fStrips[i];
    const bool first = in[i] >= 0 && fRuns[in[i]].from == (int)i, last = in[i] >= 0 && fRuns[in[i]].seen == (int)i;
    const float l = cards ? (first ? 9 : 2) : in[i] < 0 ? 3 : first ? 5 : 0, r = cards ? (last ? 9 : 2) : in[i] < 0 ? 3 : last ? 5 : 0;
    YGNodeStyleSetMargin(m->node(), YGEdgeLeft, l);
    YGNodeStyleSetMargin(m->node(), YGEdgeRight, r);
    m->fHair = !cards && !stageView() && !last;  // a faint line between the channels, not at a group's outline
  }
}

// the Master lets go in a narrow Mixer, where it would cover the channels, and comes back in a wider one
// (when every channel fits there is nothing to cover)
bool MixerPanel::masterPinned() const {
  if (focusView()) return false;  // the last row
  const float w = panelWidth();
  if (opts.meters) return opts.pinMaster;  // the channels get thinner instead
  return opts.pinMaster && (w >= (opts.compact && !wideView() ? 360 : 600) || w >= fullWidth() - 0.5f);
}

SkRect MixerPanel::groupBox(int run) const {
  if (run < 0 || run >= (int)fRuns.size() || fRuns[run].seen < 0 || wideView()) return SkRect::MakeEmpty();
  const SkRect a = fStrips[fRuns[run].from]->frame(), b = fStrips[fRuns[run].seen]->frame();
  const float side = opts.meters ? 5 : 2;
  return SkRect::MakeLTRB(a.left() - side, a.top() - kBoxUp, b.right() + side, a.bottom() + 4);
}

void MixerPanel::startGroupWidth(int run) {
  fSizing = run;
  fSizeW.clear();
  for (int i = fRuns[run].first; i <= fRuns[run].last; ++i) fSizeW.push_back(fStrips[i]->askedW());
}

// every channel of the group grows or shrinks by the same share, until the box's edge is under the pointer
void MixerPanel::dragGroupWidth(float dx) {
  if (fSizing < 0) return;  // the strips were made again meanwhile
  const GroupRun& r = fRuns[fSizing];
  auto width = [&](int i, float k) { return std::clamp(fSizeW[i - r.first] * k, 56.f, 260.f); };
  auto total = [&](float k) { float s = 0; for (int i = r.first; i <= r.last; ++i) if (!fStrips[i]->hidden()) s += width(i, k); return s; };
  float now = 0, lo = 0.1f, hi = 5;
  for (int i = r.first; i <= r.last; ++i) if (!fStrips[i]->hidden()) now += fSizeW[i - r.first];
  for (int n = 0; n < 22; ++n) { const float m = (lo + hi) / 2; (total(m) < now + dx ? lo : hi) = m; }
  for (int i = r.first; i <= r.last; ++i) {
    fStrips[i]->fLiveW = width(i, hi);
    fStrips[i]->place(fStrips[i]->fH);
  }
  fitWidth();
  if (opts.cables) fLane->invalidate();
}

void MixerPanel::endGroupWidth() {
  if (fSizing < 0) return;
  const GroupRun r = fRuns[std::exchange(fSizing, -1)];
  std::vector<float> w;
  for (int i = r.first; i <= r.last; ++i) w.push_back(std::exchange(fStrips[i]->fLiveW, 0.f));
  setWidths(r.first, w);
}

void MixerPanel::resetGroupWidth(int run) { setWidths(fRuns[run].first, std::vector<float>(fRuns[run].last - fRuns[run].first + 1, 0.f)); }

void MixerPanel::setWidths(int first, const std::vector<float>& w) {  // one undo step
  song::Song* S = song();
  bool any = false;
  for (size_t k = 0; S && k < w.size(); ++k) {
    const int i = first + (int)k;
    if (i >= (int)S->tracks.size() || (w[k] <= 0 && S->tracks[i].mxw <= 0)) continue;
    if (w[k] > 0 && std::round(w[k]) == S->tracks[i].mxw) continue;
    if (any) S->amendNext();
    S->setMixerWidth(i, w[k]);
    any = true;
  }
  if (any) commit(false);
}

// ---- the output's volume, from the tab's speaker button (a press beside it, or on the button again, closes it)
void MixerPanel::openVolume() {
  if (!window()) return;
  if (askOutput) askOutput();  // as the computer has it now
  const SkRect w = winRect(), b = toolRect(fShowBtn);
  const float x = std::max(4.f, b.centerX() - VolumePop::kW / 2), above = w.top() - VolumePop::kH - 6;
  fVol = window()->openLayer(std::make_unique<VolumePop>(this), {x, above >= 4 ? above : w.top() + tabH() + 4}, false, true);
}

void MixerPanel::outputChanged() {
  if (fVol && window() && window()->hasLayer(fVol)) static_cast<VolumePop*>(fVol)->refresh();
}
View* MixerPanel::volumeSlider() const { return fVol && window() && window()->hasLayer(fVol) ? static_cast<VolumePop*>(fVol)->slider() : nullptr; }

void MixerPanel::scrollStrips(float dx) {
  ScrollEvent e{};
  (focusView() ? e.dy : e.dx) = dx;
  fArea->scroll(e, {0, 0});
}

// a fold rebuilds the strips, so it waits until the click that asked for it is over
void MixerPanel::foldLater(int track) {
  fFoldTrack = track;
  wakeAt(now());
}
void MixerPanel::songChanged() {
  mixHeardLook();  // an undo of Copy takes the copied loudness back too
  if (hidden()) return;
  if (holdStrips) { valuesChanged(); return; }
  rebuild();
  noteStep(nullptr, true);  // an undo, or a move made somewhere else: the history follows what the mixer does
  if (fMixSeen != mixAB() || (fCmpOpen && fDifferSeen != mixDiffer())) compareChanged();
}

void MixerPanel::stripMoved(int track) {
  if (MixerStrip* s = track < 0 ? fMaster : track < (int)fStrips.size() ? fStrips[(size_t)track] : nullptr) s->invalidate();
  if (stageView()) fStage->invalidate();
}

void MixerPanel::valuesChanged() {
  for (MixerStrip* s : fStrips) s->invalidate();
  if (fMaster) fMaster->invalidate();
  if (opts.cables) fLane->refresh();
  if (fMixSeen != mixAB() || (fCmpOpen && fDifferSeen != mixDiffer())) compareChanged();  // an undo took a switch back; a fader moved
  if (fLinkBtn) {  // "2 linked" beside the name, only while it is true
    fHeader->asWinTab()->refit();
    fLinkBtn->invalidate();
  }
  if (focusView()) fPane->sync();  // another channel is selected, or a value moved
  if (stageView()) {
    if (const int t = pickedSound(); t >= 0 && t < (int)fStrips.size() && fStripThere && fStrips[t]->hidden()) placeAll();  // another one stands beside the room
    else { fStage->sync(); fSide->sync(); }
  }
}

void MixerPanel::placeAll() {
  slimOpts();
  showChannels();
  setGaps();
  if (fMaster && masterPinned() != fPinned) { rebuild(); return; }
  float bodyH = std::max(40.f, fHeight - 8 - kStripTop - 6);
  fCmpTook = compareTakes();
  bodyH = std::max(40.f, bodyH - fCmpTook);  // the compare bar takes its room from the channels
  const bool cables = opts.cables && !wideView();  // no channels stand there for them
  fLane->setHidden(!cables || fBlind);
  if (cables) {
    const float lane = std::min(fLane->wantedHeight(bodyH), std::max(0.f, bodyH - 60));
    fLane->height(lane);
    bodyH -= lane;
    fLane->refresh();
  }
  // every strip shows the same number of inserts rows (at most 6), so the outputs, pictures and faders line up
  fWellRows = 2;
  if (song::Song* S = song())
    for (size_t i = 0; i < S->tracks.size(); ++i) {
      const song::Track& t = S->tracks[i];
      bool inst = t.kind != "group" && t.kind != "return" && S->trackValue((int)i).get("inst").get("preset").isStr();
      fWellRows = std::max(fWellRows, std::min(6, (int)t.fx.size() + (inst ? 1 : 0) + 1));
    }
  fBodyH = bodyH;
  for (MixerStrip* s : fStrips) s->place(bodyH);
  if (fMaster) fMaster->place(bodyH);
  if (parent()->frame().width() > 0) clampPlace();  // the width follows the channels, the tab stays in reach
  fNames->setHidden(namesW() <= 0);
  fPane->setHidden(!focusView());
  if (focusView()) {
    YGNodeStyleSetMargin(fPane->node(), YGEdgeTop, kRowGap);
    fPane->place(focusWidth(), focusHeight(bodyH));
  }
  placeStage(bodyH);
  clashLive = clashShown() || clashMarked();
  clampScroll();
  for (Button* b : fViewBtn) if (b) b->invalidate();
  fShowBtn->invalidate();
  if (fGuardBtn) fGuardBtn->setOn(guardOn());
  relayout();
  invalidate();
  settingsFollow();
}

void MixerPanel::setCables(bool on) {
  opts.cables = on;
  optsChanged();
}

bool MixerPanel::notePeak(const std::string& id, float v) {
  float& p = fPeaks[id];
  if (v <= p) return false;
  const bool say = p <= 0 || (v > 1) != (p > 1) || std::lround(200 * std::log10(v)) != std::lround(200 * std::log10(p));
  p = v;
  return say;
}

void MixerPanel::resetPeak(const std::string& id) {
  if (id.empty()) fPeaks.clear();
  else fPeaks.erase(id);
  valuesChanged();
}

void MixerPanel::optsChanged() {
  if (opts.cables != fCablesShown) {  // the Mixer grows by the lane, and gives the room back
    fCablesShown = opts.cables;
    if (opts.cables) {
      const float was = fHeight;
      setPanelHeight(fHeight + fLane->wantedHeight(fHeight));
      fCableGrew = fHeight - was;
    } else {
      setPanelHeight(fHeight - (fCableGrew >= 0 ? fCableGrew : fLane->bounds().height()));
      fCableGrew = -1;
    }
    if (onPlace) onPlace(fX, fY, fW, fHeight);
  }
  // switched on in a very low Mixer: it grows until the channels have room for it
  if (std::exchange(fImpactOn, opts.impact) != opts.impact && opts.impact && !hidden() && fMaster && fMaster->bounds().height() < 205) {
    setPanelHeight(fHeight + 205 - fMaster->bounds().height());
    if (onPlace) onPlace(fX, fY, fW, fHeight);
  }
  strip::tileLook = opts.tileLook;
  placeAll();
  if (onOpts) onOpts(opts);
  impactStep(true);
}

void MixerPanel::setPanelHeight(float h) {
  float maxH = std::max(120.f, room().height() - fY - tabH() - 6);
  fHeight = std::clamp(h, 110.f, maxH);
  height(fHeight + tabH());
  ++resizes;
  placeAll();
}

// The window is never wider than its channels and the Master, so no empty space can show between them.
template <class W>
float MixerPanel::rowOf(W width) const {
  float x = 0, last = 0;
  for (const MixerStrip* m : fStrips) {
    if (m->hidden()) continue;  // inside a folded group
    x += YGNodeStyleGetMargin(m->node(), YGEdgeLeft).value + width(*m);
    last = YGNodeStyleGetMargin(m->node(), YGEdgeRight).value;
    x += last;
  }
  return x + std::max(0.f, kRowEnd - last);
}
float MixerPanel::rowWidth() const { return rowOf([](const MixerStrip& m) { return m.askedW(); }); }
// the room rowWidth() keeps after the last channel. A Master that scrolls with the row stands right after that channel.
float MixerPanel::rowTail() const {
  float last = kRowEnd;
  for (const MixerStrip* m : fStrips) if (!m->hidden()) last = YGNodeStyleGetMargin(m->node(), YGEdgeRight).value;
  return std::max(0.f, kRowEnd - last);
}

// ---- Level meters view: the window keeps its size and the channels share it, so all of them are in view (down to
// kLevelMin wide, then the row scrolls). It may be made wider than the channels: they grow with it, no room stays empty.
constexpr float kLevelMin = 36, kLevelMaster = 178;
float MixerPanel::levelsMaster() const { return panelWidth() >= 380 ? kLevelMaster : 104; }
int MixerPanel::levelsNameRows() const {
  for (const MixerStrip* m : fStrips)
    if (!m->hidden()) { const float w = levelWidth(m->track()); return w < 64 ? 2 : w < 110 ? 1 : 0; }
  return 0;
}
float MixerPanel::levelWidth(int track) const {
  int n = 0, at = 0;
  for (const MixerStrip* m : fStrips) {
    if (m->hidden()) continue;
    if (m->track() == track) at = n;
    ++n;
  }
  const float room = panelWidth() - sides() - levelsMaster() - 2 * kMasterGap - (opts.pinMaster ? 0 : kRowEnd - kMasterGap) - rowOf([](const MixerStrip&) { return 0.f; });
  if (n == 0 || room < n * kLevelMin) return kLevelMin;
  const float w = std::floor(room / n);
  return w + (at < int(room - w * n) ? 1 : 0);  // whole points, so every bar is as sharp as the next
}

// The window follows its channels, and the pills above it follow the window: what they have no room for goes into their "…"
// menu. (Until 1.851 the Master stretched to hold the whole row of pills, five times as wide as a channel in a song with
// two; Ilja, 24 Dec 2026: "why is the master channel so wide? That's unnecessary.") kLeastW holds the pills at their
// shortest; only a song with one channel, or with none, is narrower than that, and the Master takes those few points.
float MixerPanel::masterWidth() const {
  if (opts.meters) return levelsMaster();
  const float w = opts.compact ? 64 : opts.masterW;
  if (focusView()) return focusWidth();
  if (stageView()) return w;  // the panel fills the window
  if (!opts.pinMaster) return std::max(w, kLeastW - sides() - kMasterGap - kRowEnd - (rowWidth() - rowTail()));
  return std::max(w, kLeastW - sides() - 2 * kMasterGap - rowWidth());
}

SkRect MixerPanel::toolRect(const View* b) const {
  const WinTab* t = fHeader ? fHeader->asWinTab() : nullptr;
  return (t ? t->standIn(b) : b)->winRect();
}

float MixerPanel::fullWidth() const {
  if (opts.meters)  // as in the normal view, with room for the Master's read-outs
    return std::max(kLeastW, sides() + rowOf([this](const MixerStrip& m) { return handWidth(m.track()); }) + 2 * kMasterGap + kLevelMaster);
  if (focusView()) {  // about as wide as in the Console view, so that switching keeps the window
    float all = 0;
    if (song::Song* S = song()) for (size_t i = 0; i < S->tracks.size(); ++i) if (!S->tracks[i].hidden) all += handWidth((int)i) + 2;
    return std::max({kLeastW, sides() + kNamesW + all + 2 * kMasterGap + (opts.compact ? 64 : opts.masterW), sides() + FocusPane::kLeast});
  }
  if (stageView()) {  // the same: the Console's width, at least the room with the channel and the panel beside it
    const float ends = sides() + 2 * kMasterGap + masterWidth();
    float all = 0;
    if (song::Song* S = song()) for (size_t i = 0; i < S->tracks.size(); ++i) if (!S->tracks[i].hidden) all += handWidth((int)i) + 6;
    return std::max({kLeastW, ends + all, ends + 900.f});
  }
  // not kept in view, the Master ends the scrolling row, which keeps a little more room at its end
  return sides() + rowWidth() + 2 * kMasterGap + masterWidth() + (opts.pinMaster ? 0 : kRowEnd - kMasterGap - rowTail());
}

float MixerPanel::namesW() const { return opts.meters || opts.compact || wideView() || strips().empty() ? 0 : kNamesW; }
float MixerPanel::sides() const { return 2 * kEdge + namesW(); }

float MixerPanel::rowRoom() const { return focusView() ? focusWidth() : panelWidth() - sides() - (stageView() ? fStageW + sideWidth() : 0) - (fMaster && fPinned ? fMaster->askedW() + 2 * kMasterGap : 0); }

void MixerPanel::clampScroll() {
  if (focusView()) {
    int n = 1;  // the Master
    for (const MixerStrip* s : fStrips) n += !s->hidden();
    const float room = fBodyH + kRowRest - focusHeight(fBodyH), y = std::clamp(fArea->scrollOff.y(), std::min(0.f, room - n * kRowH), 0.f);
    if (y != fArea->scrollOff.y()) { fArea->scrollOff.fY = y; fArea->invalidate(); }
    return;
  }
  const float row = rowWidth() + (fMaster && !fPinned ? fMaster->askedW() + kMasterGap + kRowEnd : 0);
  const float x = std::clamp(fArea->scrollOff.x(), std::min(0.f, rowRoom() - row), 0.f);
  if (x == fArea->scrollOff.x()) return;
  fArea->scrollOff.fX = x;
  fArea->invalidate();
}

float MixerPanel::panelWidth() const {
  const float room = std::max(kLeastW, parent()->frame().width() - fX - 10);
  if ((opts.meters || wideView()) && fW > 0) return std::min(fW, room);  // these fill any width: the channels or the panel grow
  const float maxW = std::min(fullWidth(), room);
  return fW > 0 ? std::min(fW, maxW) : maxW;
}

SkRect MixerPanel::floatRect() const {
  const SkRect a = parent()->winRect();  // beside the Browser while that stands left of the song
  const float k = parent()->winScale();
  return SkRect::MakeXYWH(a.left() + fX * k, a.top() + fY * k, panelWidth() * k, (fHeight + tabH()) * k);
}

void MixerPanel::fitWidth() {
  if (window()) window()->invalidateWin(winRect().makeOutset(outset, outset));  // where it was
  setWidth();
  relayout();
  invalidate();
  settingsFollow();
}

void MixerPanel::setWidth() {
  const float w = panelWidth();
  width(w);
  if (fHeader) fHeader->asWinTab()->fit(w - 2 * WinTab::kEnds);  // the title's pieces in the same layout as the window
  if (compareTakes() != fCmpTook) { fCmpTook = compareTakes(); placeAll(); }  // the compare bar needs a second row now, or no longer
}

void MixerPanel::setPanelWidth(float w) {
  const float full = fullWidth(), maxW = std::max(kLeastW, parent()->frame().width() - fX - 4);
  fW = (opts.meters || wideView() ? std::fabs(w - full) < 3 : w >= full - 0.5f) && full <= maxW ? 0 : std::clamp(w, kLeastW, maxW);  // as wide as it goes = it follows the channels
  ++resizes;
  if (fMaster && masterPinned() != fPinned) rebuild();
  else if (opts.meters || wideView()) placeAll();  // the channels share the new width, the panel takes it
  clampScroll();
  fitWidth();
}

// The Mixer's room: the arrangement screen and, below it, what the devices cover. The Mixer stands over the devices
// (Ilja, 24 Dec 2026: "the mixer goes over everything"), so opening them neither moves it nor makes it shorter. Its room
// ends at the transport bar: it is drawn over the bar too, but it is not sized or placed over it by itself.
SkSize MixerPanel::room() const {
  const SkRect f = fS->winRect(), a = fS->winArea();
  float bottom = a.bottom();
  if (const View* r = fS->transportRow(); r && r->window() && r->winRect().top() >= f.bottom() - 1) {
    bool seen = true;
    for (const View* v = r; v; v = v->parent()) seen = seen && !v->hidden();
    if (seen) bottom = std::min(bottom, r->winRect().top());
  }
  const float k = std::max(0.01f, fS->winScale());
  return {parent()->frame().width(), std::max(f.height(), bottom - f.top()) / k};
}

void MixerPanel::clampPlace() {
  const SkSize a = room();
  // The X stays in view: to the left the window may leave the screen as far as its right end still holds the pills, to
  // the right it gets narrower down to its least width and goes no further.
  const WinTab* t = fHeader ? fHeader->asWinTab() : nullptr;
  const float w = panelWidth(), pills = std::max(kLeastW, t ? t->fullWidth() + 2 * WinTab::kEnds : 0.f);
  fX = std::clamp(fX, std::min(0.f, pills - w), std::max(0.f, a.width() - kLeastW - 10));
  fY = std::clamp(fY, 0.f, std::max(0.f, a.height() - tabH() - 8));
  YGNodeStyleSetPosition(node(), YGEdgeLeft, fX);
  YGNodeStyleSetPosition(node(), YGEdgeTop, fY);
  setWidth();
}

void MixerPanel::setPlace(float x, float y, float w, float h) {
  fX = x;
  fY = y;
  fW = w > 0 ? std::max(kLeastW, w) : 0;
  fHeight = std::max(110.f, h);
  fCablesShown = opts.cables;  // the saved height has the lane in it
  YGNodeStyleSetPosition(node(), YGEdgeLeft, fX);
  YGNodeStyleSetPosition(node(), YGEdgeTop, fY);
  height(fHeight + tabH());
  if (fW > 0) width(fW);
  wish();
  if (!hidden()) fitArea();
}

void MixerPanel::fitArea() {
  const SkSize a = room();
  fFitFor = a;
  fX = fWish.x; fY = fWish.y; fW = fWish.w; fHeight = fWish.h;
  // too low: it moves up first, then it gets shorter (the strips leave out parts); too narrow: it moves left, then narrower
  fY = std::min(fY, std::max(0.f, a.height() - fHeight - 6));
  if (const float full = fullWidth(), want = fW > 0 ? (opts.meters || wideView() ? fW : std::min(fW, full)) : full; fW > 0 || want <= a.width() - 20)
    fX = std::min(fX, std::max(10.f, a.width() - want - 10));
  clampPlace();
  setPanelHeight(fHeight);
}

bool MixerPanel::tick(double) {  // asked for by paint
  if (!fMoving && !fResizing && !fResizingW && fFitFor != room()) fitArea();
  return false;
}

void MixerPanel::moveTo(float x, float y) {
  if (window()) window()->invalidateWin(winRect().makeOutset(outset, outset));  // where it was
  const float was = panelWidth();
  fX = x;
  fY = y;
  clampPlace();
  if ((opts.meters || wideView()) && panelWidth() != was) placeAll();
  ++moves;
  relayout();
  invalidate();
  settingsFollow();
}

SkRect MixerPanel::resizeGrip() const { SkRect b = bounds(); return SkRect::MakeLTRB(kRadius(), b.bottom() - 8, b.right() - kRadius(), b.bottom()); }
SkRect MixerPanel::rightGrip() const { SkRect b = bounds(); return SkRect::MakeLTRB(b.right() - kEdge - 1, edgeY(), b.right(), b.bottom()); }
SkRect MixerPanel::tabRect() const { return fHeader ? fHeader->frame() : SkRect::MakeEmpty(); }

void MixerPanel::showStrips(int first, int last) {
  if (focusView()) { rowInSight(last); rowInSight(first); return; }
  const View *a = nullptr, *b = nullptr;
  for (const MixerStrip* m : fStrips) {
    if (m->track() < first || m->track() > last) continue;
    if (!a) a = m;
    b = m;
  }
  if (!a || fArea->frame().width() <= 0) return;
  const float room = fArea->frame().width(), content = fArea->children().back()->frame().right() + 8;
  float x = fArea->scrollOff.x();
  if (b->frame().right() + 8 + x > room) x = room - b->frame().right() - 8;
  if (a->frame().left() - 8 + x < 0) x = 8 - a->frame().left();
  x = std::clamp(x, std::min(0.f, room - content), 0.f);
  if (x == fArea->scrollOff.x()) return;
  fArea->scrollOff.fX = x;
  fArea->invalidate();
}

float MixerPanel::stripWidth(int track) const {
  if (track < 0) return masterWidth();  // the Master panel (its tools fit)
  return opts.meters ? levelWidth(track) : focusView() ? focusWidth() : handWidth(track);
}

float MixerPanel::handWidth(int track) const {
  if (track >= 0 && track == fOpenAt) {  // the opened channel stands wider (mixer/open_strip.cpp)
    song::Song* S = song();
    const float own = opts.compact || !S || track >= (int)S->tracks.size() ? 56 : S->tracks[track].mxw > 0 ? std::clamp(S->tracks[track].mxw, 56.f, 260.f) : opts.stripW;
    return std::max(134.f, own);
  }
  if (opts.compact) return 56;
  song::Song* S = song();
  if (S && track < (int)S->tracks.size() && S->tracks[track].mxw > 0) return std::clamp(S->tracks[track].mxw, 56.f, 260.f);
  if (S && track < (int)S->tracks.size() && S->tracks[track].kind == "group") return std::max(56.f, std::round(opts.stripW * 0.84f));  // Ilja: the group's own channel is thinner
  return opts.stripW;
}

bool MixerPanel::audible(int track) const {
  song::Song* S = song();
  if (!S || track < 0 || track >= (int)S->tracks.size()) return false;
  bool solo = false;
  for (auto& t : S->tracks) solo |= t.solo;
  return S->audible(track, solo);  // the song's law: a soloed or muted group counts for the channels in it
}

void MixerPanel::live(const std::string& node, const char* k, double v, const std::string& from) {
  char num[40];
  std::snprintf(num, sizeof num, "%.6g", v);
  if (node == "@master") fS->holdMaster(v);
  std::string l = "[{\"n\":\"" + node + "\",\"k\":\"" + k + "\",\"v\":" + num;
  if (!from.empty()) l += ",\"from\":\"" + from + "\"";
  l += "}]";
  engine().params(l);
}

void MixerPanel::commit(bool reload) {
  {  // the Mixer's own move: its line comes below, not from what the arrangement tells back meanwhile
    const bool was = fHistBusy;
    fHistBusy = true;
    fS->soundChanged(reload);
    fHistBusy = was;
  }
  // the track list is the same; strip parts may change (an effect added or removed)
  placeAll();
  noteStep();
  if (fCmpOpen && fDifferSeen != mixDiffer()) compareChanged();
}

void MixerPanel::metersIn(const std::vector<std::pair<std::string, song::Meter>>& m) {
  song::Song* S = song();
  if (!S) return;
  float loud = -99;
  for (auto& [id, v] : m) {
    if (id == "@master") { if (fMaster) fMaster->meter(v); guardStep(v); loud = v.lufsS; continue; }
    int i = S->trackIndex(id);
    if (i >= 0 && i < (int)fStrips.size()) fStrips[i]->meter(v);
  }
  if (stageView()) { fStage->step(); fSide->step(); }
  if (clashLive) clashStep();
  refChanged();
  mixLoudnessIn(loud, fS->playing());
  if (fWaitMix >= 0) {  // Switch on the bar: the bar line is here, or the song stopped or jumped back
    const double b = fS->playBeat();
    if (!fS->playing() || b >= fWaitBeat || b < fWaitLast - 0.01) doSwitch(fWaitMix);
    else {  // close to the line: the next frames look again, so the switch lands on it and not a meter later
      fWaitLast = b;
      if (const double s = (fWaitBeat - b) * 60 / std::max(20.0, S->bpm); s < 0.25) wakeAt(now() + std::max(0.0, s - 0.008));
    }
  }
}

void MixerPanel::reductionsIn() {
  song::Song* S = song();
  if (!S) return;
  auto take = [&](MixerStrip* s, const std::vector<song::Fx>& fx) {
    if (!s || s->fRed->hidden()) return;
    float d = 0;  // the whole chain: one after another, so their dB add up
    for (const song::Fx& f : fx) if (f.on) d += fS->reduction(f.id);
    s->fRed->setLevel(d / kRedRange);
  };
  for (size_t i = 0; i < fStrips.size() && i < S->tracks.size(); ++i) take(fStrips[i], S->tracks[i].fx);
  take(fMaster, S->masterFx);
  for (MixerStrip* s : fStrips) if (s && !s->hidden()) s->signsIn();
  if (fMaster) fMaster->signsIn();
  if (focusView()) fPane->signsIn();
}

bool MixerPanel::metersIdle(float k) {
  guardStopped();
  if (focusView() && !fS->playing()) fPane->stopped();
  if (stageView() && !fS->playing()) fStage->stopped();
  refChanged();
  if (fWaitMix >= 0 && !fS->playing()) doSwitch(fWaitMix);
  if (fMixSince >= 0 || fMatchDb != 0) mixLoudnessIn(-99, fS->playing());
  bool any = false;
  auto fall = [&](MixerStrip* s) {
    if (!s || (s->fL <= 0 && s->fR <= 0 && s->fFlashT <= 0)) return;
    any = true;
    if (k >= 1) return;  // the sound still rings: its levels are what the engine says
    song::Meter m;
    m.rms = -1;
    m.l = s->fL * k < 0.002f ? 0 : s->fL * k;
    m.r = s->fR * k < 0.002f ? 0 : s->fR * k;
    s->meter(m);
  };
  for (MixerStrip* s : fStrips) fall(s);
  fall(fMaster);
  if (stageView()) any |= fStage->step();
  return any;
}

SkPath MixerPanel::outline(float in) const {
  const SkRect b = bounds().makeInset(in, in);
  return SkPath::RRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(b.left(), edgeY() + in, b.right(), b.bottom()), kRadius(), kRadius()));
}

// what of it hides a line painted before it: the window under its pills, with its round corners (0.85 of the radius fits
// inside the drawn curve)
void MixerPanel::covers(std::vector<SkRRect>& out) const {
  const SkRect w = winRect();
  const float s = winScale(), r = kRadius() * 0.85f * s;
  out.push_back(SkRRect::MakeRectXY(SkRect::MakeLTRB(w.left(), w.top() + edgeY() * s, w.right(), w.bottom()), r, r));
  if (fHeader) fHeader->covers(out);  // and its pills while they are out
}

bool MixerPanel::hitSelf(SkPoint p) const { return p.y() >= edgeY(); }

void MixerPanel::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  SkRect b = bounds();
  if (fFitFor != room()) animate();  // placed on the next frame, never while drawing
  const SkPath win = outline(0);
  // a soft shadow (three flat outlines, no blur: cheap on every partial frame; none in the flat look) and the floating window's body with its tab
  for (int i = th.flat ? 0 : 3; i >= 1; --i) c->drawPath(win, strokeP(withAlpha(SK_ColorBLACK, i == 3 ? 0.07f : 0.1f), i * 5.f));
  if (!glassBody) c->drawPath(win, fillP(pageC(kSlate)));
  if (fMaster && fPinned && !fMaster->hidden()) {
    const SkRect m = fMaster->frame().makeOffset(fBody->frame().left(), fBody->frame().top());
    // the Master's ground as a plain box too, as the row paints its own: the window's shape above is a path (round
    // corners), and the layout check takes only a box as hiding the arrangement's texts under the Mixer
    if (!glassBody) c->drawRect(m, fillP(opts.meters ? pageC(kSlate) : masterGround()));
    paintMasterPanel(c, m.left() - kMasterGap, win);
  }
  if (focusView()) paintRowHead(c, x);
  // the bottom border: a handle in the middle (drag = height), the corner (drag = both)
  SkRect g = resizeGrip();
  const bool rs = fResizing || fResizingW;
  SkRect h = SkRect::MakeXYWH(b.centerX() - 22, g.centerY() - 1.5f, 44, 3);
  c->drawRRect(SkRRect::MakeRectXY(h, 1.5f, 1.5f), fillP(rs ? th.accent : th.mut));
  for (int i = 0; i < 3; ++i)  // corner grip: three short diagonals
    c->drawLine(b.right() - 4 - i * 4, b.bottom() - 2, b.right() - 2, b.bottom() - 4 - i * 4, strokeP(rs ? th.accent : th.mut, 1));
}

// The Master stands on a lighter panel over the whole height of the window, with a bright line where it begins, so that
// the channels clearly go on under it
void MixerPanel::paintMasterPanel(SkCanvas* c, float left, const SkPath& win) const {
  if (opts.meters) return;  // a card there
  const SkRect b = bounds();
  c->save();
  c->clipRect(SkRect::MakeLTRB(std::round(left), edgeY(), b.right(), b.bottom()));
  c->drawPath(win, fillP(glassOn() ? withAlpha(masterGround(), 0.5f) : masterGround()));
  c->restore();
  c->drawRect(SkRect::MakeLTRB(std::round(left), edgeY(), std::round(left) + 1, b.bottom()), fillP(masterLine()));
}

// not kept in view, it scrolls with the row: the same panel around it
void MixerPanel::paintMasterBox(SkCanvas* c, const SkRect& r) const {
  if (opts.meters) return;
  const float l = std::round(r.left() - kMasterGap);
  c->drawRect(SkRect::MakeLTRB(l, 0, r.right() + kMasterGap, fArea->frame().height()), fillP(glassOn() ? withAlpha(masterGround(), 0.5f) : masterGround()));
  c->drawRect(SkRect::MakeLTRB(l, 0, l + 1, fArea->frame().height()), fillP(masterLine()));
}

SkRect MixerPanel::markRect(int t) const {
  const MixerStrip* s = t == -1 ? fMaster : t >= 0 && t < (int)fStrips.size() ? fStrips[t] : nullptr;
  if (!s || s->hidden()) return SkRect::MakeEmpty();
  SkRect r = s->winRect();
  if ((t >= 0 || !fPinned) && !r.intersect(fArea->winRect())) return SkRect::MakeEmpty();
  return r.makeOffset(-winRect().left(), -winRect().top());
}

void MixerPanel::markStrips(int a, int b, SkColor col) {
  if (a == fMarkA && b == fMarkB && col == fMarkCol) return;
  auto dirty = [this] { for (int t : {fMarkA, fMarkB}) if (SkRect r = markRect(t); !r.isEmpty()) invalidate(r.makeOutset(3, 3)); };
  dirty();
  fMarkA = a;
  fMarkB = b;
  fMarkCol = col;
  dirty();
}

void MixerPanel::paintOver(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  // the window's edge over everything inside it (the strips area is square, the window round)
  c->save();
  if (fHeader) fHeader->asWinTab()->cutLine(c);
  c->drawPath(outline(0.5f), strokeP(fMoving ? th.accent : th.line, 1));
  c->restore();
  if (fCmpOpen && fCmpBtn && !fCmpBtn->hidden() && fCmpBar && !fCmpBar->hidden()) {  // the open bar is joined to the square arrow that opened it
    const SkRect w = winRect(), a = fCmpBtn->winRect().makeOffset(-w.left(), -w.top()), bar = fCmpBar->frame();
    const SkRect neck = SkRect::MakeLTRB(a.left() + 1, a.bottom() - 2, a.right() - 1, bar.top() + 6);
    c->drawRect(neck, fillP(pageC(0xff191c21)));
    c->drawRect(SkRect::MakeLTRB(neck.left(), neck.top(), neck.left() + 1, bar.top() + .5f), fillP(pageC(kSlateLine)));
    c->drawRect(SkRect::MakeLTRB(neck.right() - 1, neck.top(), neck.right(), bar.top() + .5f), fillP(pageC(kSlateLine)));
  }
  for (int t : {fMarkA, fMarkB})
    if (SkRect r = markRect(t); !r.isEmpty()) c->drawRRect(SkRRect::MakeRectXY(r, corner(6, kBoxR), corner(6, kBoxR)), strokeP(fMarkCol, 2));
  paintCable(c, x);
}

bool MixerPanel::pointer(const PointerEvent& e, SkPoint p) {
  const SkRect wr = winRect();
  if (e.kind == PointerEvent::Down) {
    const SkRect b = bounds();
    const bool corner = p.x() > b.right() - 14 && p.y() > b.bottom() - 14;
    if (corner || rightGrip().contains(p.x(), p.y())) {
      fResizingW = true;
      fResizing = corner;
      fDragW0 = panelWidth();
      fDragX0 = wr.left() + p.x();
      fDragH0 = fHeight;
      fDragY0 = wr.top() + p.y();
      invalidate();
      return true;
    }
    if (resizeGrip().makeOutset(0, 2).contains(p.x(), p.y())) {
      fResizing = true;
      fDragH0 = fHeight;
      fDragY0 = wr.top() + p.y();
      invalidate(resizeGrip());
      return true;
    }
    if (e.button == 0) {  // its pill, its edge and every empty place move the window (Ilja, 22 Dec 2026)
      fMoving = true;
      fGrabX = wr.left() + p.x() - fX;
      fGrabY = wr.top() + p.y() - fY;
      invalidate();
    }
    return true;  // the window takes the clicks on its background (the arrangement under it gets none)
  }
  if (e.kind == PointerEvent::Move && (fMoving || fResizing || fResizingW)) {
    const float wx = wr.left() + p.x(), wy = wr.top() + p.y();
    if (fMoving) { moveTo(wx - fGrabX, wy - fGrabY); return true; }
    if (fResizingW) setPanelWidth(fDragW0 + (wx - fDragX0));
    if (fResizing) setPanelHeight(fDragH0 + (wy - fDragY0));  // smooth: every move lays out again (strips only, no rebuild)
    return true;
  }
  if (e.kind == PointerEvent::Up && (fMoving || fResizing || fResizingW)) {
    fMoving = fResizing = fResizingW = false;
    invalidate();
    if (onOpts) onOpts(opts);
    wish();
    if (onPlace) onPlace(fX, fY, fW, fHeight);  // AppCore keeps it for the next start
    return true;
  }
  return true;
}

namespace {
// The Add effect window: the effects by kind, each as the tile it is on a channel (strip::fxTile: same size, same drawing),
// on the Console's slate. The kind stands left of its tiles, the full name is the tile's tip. (Ilja, 24 Dec 2026: "they
// should look exactly like how they would look on the mixer, at the same size and the same visuals", which also saves room:
// it was 560 x 880 with the full name under each short one.)
class FxTile : public View {
 public:
  FxTile(const FxInfo* f, std::function<void()> run) : fF(f), fRun(std::move(run)) {
    cursor = Cursor::Point;
    width(strip::kTileW).height(strip::kTileH);
    tip = f->name;
  }
  const FxInfo* info() const { return fF; }
  void find(bool fits, bool first) {  // what the search says of it
    if (fits == fFits && first == fFirst) return;
    fFits = fits;
    fFirst = first;
    alpha = fits ? 1.f : 0.22f;
    invalidate();
  }
  bool first() const { return fFirst; }
  void add() { if (auto r = fRun) r(); }
  void paint(SkCanvas* c, const Ctx& x) override {
    strip::fxTile(c, x, bounds(), fF->type, true, hovered());
    if (fFirst) c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(.75f, .75f), strip::corner(6, strip::kBoxR), strip::corner(6, strip::kBoxR)), strokeP(x.th.accent, 1.5f));
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Up && fRun) { auto r = fRun; r(); }
    return true;
  }
  void hoverChanged() override { invalidate(); }

 private:
  const FxInfo* fF;
  std::function<void()> fRun;
  bool fFits = true, fFirst = false;
};
// its ground: the Console's slate with the thin line around it
class FxGround : public View {
 public:
  void paint(SkCanvas* c, const Ctx&) override {
    const float rad = strip::corner(8, strip::kBoxR);
    c->drawRRect(SkRRect::MakeRectXY(bounds(), rad, rad), fillP(pageC(strip::kSlate)));
    c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), rad, rad), strokeP(pageC(strip::kSlateLine)));
  }
};
constexpr int kAddCols = 6;       // tiles in a row
constexpr float kAddKindW = 112;  // the column of the kinds' names
}  // namespace

void MixerPanel::openAddEffect(int track, SkPoint at) {
  if (!window() || !song()) return;
  auto panel = std::make_unique<FxGround>();
  View* P = panel.get();
  const float gap = strip::kTileStep - strip::kTileH;
  P->padding(10).gap(6).width(20 + kAddKindW + kAddCols * strip::kTileW + (kAddCols - 1) * gap);
  std::string who = track < 0 ? "Master" : song()->tracks[track].name;
  View* top = P->add<View>();
  top->row().alignItems(1).gap(8);
  top->add<Label>("Add effect to " + who, 2, Label::Ink, 700)->oneLine().grow(1).shrink(1);
  // typing finds one (Ilja, 25 Dec 2026, BR7): the tiles that do not fit go pale, the first that does has a line around it
  auto* find = top->add<TextField>("", "Type, Enter adds it", 170);
  find->height(20);  // no taller than the words beside it: the grid stays small
  auto tiles = std::make_shared<std::vector<FxTile*>>();
  for (auto& [cat, types] : fxCategories()) {
    View* line = P->add<View>();
    line->row().alignItems(0);
    View* kind = line->add<View>();  // the kind's name beside its first row of tiles
    kind->width(kAddKindW).height(strip::kTileH).justify(1);
    kind->add<Label>(cat, 1, Label::Lab, 600)->oneLine();
    View* row = line->add<View>();
    row->row().wrap().gap(gap).grow();
    for (const std::string& t : types) {
      const FxInfo* f = fxInfo(t);
      if (!f || (track < 0 && t == "sdly")) continue;  // the Master has no other tracks to be early or late against
      tiles->push_back(row->add<FxTile>(f, [this, track, f] {
        // as the devices dock makes it: with its choices, its curve, steps or chord, else it would do nothing or the wrong thing
        if (const dev::DeviceDef* d = dev::Catalog::get().fx(f->type)) song()->addFx(track, dev::newFx(*d, "fx" + fm::edits::newId()));
        else song()->addFx(track, f->type, f->defaults);
        commit(true);
        if (window() && lastLayer) window()->closeLayer(lastLayer);
        lastLayer = nullptr;
      }));
    }
  }
  if (browsePlugins && dev::Catalog::plugins(false)) {
    View* line = P->add<View>();
    line->row().alignItems(1);
    line->add<Label>("Plug-ins", 1, Label::Lab, 600)->oneLine().width(kAddKindW);
    line->add<Button>("Choose one of " + std::to_string(dev::Catalog::plugins(false)) + "\xE2\x80\xA6", [this, track] {
      if (window() && lastLayer) window()->closeLayer(lastLayer);
      lastLayer = nullptr;
      browsePlugins(track);
    });
  }
  find->onChange = [tiles](const std::string& typed) {
    auto low = [](std::string s) { for (char& ch : s) ch = (char)std::tolower((unsigned char)ch); return s; };
    const std::string q = low(typed);
    FxTile* best = nullptr;
    int rank = 9;
    std::vector<bool> fits;
    for (FxTile* t : *tiles) {
      const FxInfo* f = t->info();
      const std::string name = low(f->name);
      const dev::DeviceDef* d = dev::Catalog::get().fx(f->type);
      const size_t in = name.find(q);
      const int r = in == 0 ? 0 : in != std::string::npos ? (name[in - 1] == ' ' ? 1 : 2) : low(std::string(f->shortName) + " " + (d ? d->desc : "")).find(q) != std::string::npos ? 3 : 9;
      fits.push_back(q.empty() || r < 9);
      if (!q.empty() && r < rank) { rank = r; best = t; }
    }
    for (size_t i = 0; i < tiles->size(); ++i) (*tiles)[i]->find(fits[i], (*tiles)[i] == best);
  };
  find->onEnter = [tiles](const std::string&) {
    for (FxTile* t : *tiles) if (t->first()) { t->add(); return; }
  };
  lastLayer = window()->openLayer(std::move(panel), at, false, true);
  window()->focus(find);
}

}  // namespace fn::ui
