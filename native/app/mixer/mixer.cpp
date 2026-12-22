// Fortuan Native (task NUI stage 8): the Mixer (see mixer.h).
#include "mixer/mixer.h"
#include "mixer/cables.h"
#include "devices/catalog.h"
#include "mixer/fader_looks.h"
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
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkPictureRecorder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "yoga/Yoga.h"

namespace fn::ui {

// ============================================================================================ the effect tables

namespace {
constexpr int kEq = 7;  // MixerOpts::pic: the EQ curve
struct FxCat { const char* name; std::vector<const char*> types; };
struct FxDef { const char* type; const char* name; const char* shortName; std::vector<std::pair<const char*, double>> p; };
#include "mixer/fx_table.inc"

SkPaint fillP(SkColor c) { SkPaint p; p.setColor(c); p.setAntiAlias(true); return p; }
SkPaint strokeP(SkColor c, float w = 1) { SkPaint p; p.setColor(c); p.setStroke(true); p.setStrokeWidth(w); p.setAntiAlias(true); return p; }

// text without paragraphs (strips repaint often): left / centre, clipped to maxW with an ellipsis
void drawTxt(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, float size, SkColor col, float maxW = 1e9f,
          bool centre = false, bool mono = false, bool bold = false) {
  SkFont f = mono ? x.text.mono() : x.text.ui();
  f.setSize(size);
  if (bold) f.setEmbolden(true);
  std::string t = s;
  float w = utf8::width(f, t);
  if (w > maxW) {
    while (!t.empty() && w > maxW) {
      utf8::pop(t);
      std::string e = t + "…";
      w = utf8::width(f, e);
    }
    t += "…";
  }
  if (centre) px -= w / 2;
  utf8::draw(c, t, px, py, f, fillP(col));
}

void placeAt(View* v, const SkRect& r) {
  YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(v->node(), YGEdgeLeft, r.left());
  YGNodeStyleSetPosition(v->node(), YGEdgeTop, r.top());
  v->width(std::max(0.f, r.width())).height(std::max(0.f, r.height()));
}

constexpr float kRedRange = 24;  // dB of gain reduction that fill the bar
constexpr float kIconMinName = 56;  // a narrower channel keeps the room for its name
constexpr float kStripTop = 22;  // room above the strips for the groups' bridges and folder tabs
constexpr float kTabH = 24, kRadius = 8, kEdge = 5;  // the floating Mixer's tab height, corner radius, edge padding
constexpr float kMasterGap = 6, kRowEnd = 8;  // room on both sides of the Master, and after the last strip of the scrolling row

// the floating Mixer's tab (top right, as in the web Mixer): name + buttons on a dark rounded plate. Dragging its
// empty part moves the window (MixerPanel::pointer gets those clicks: the tab and its label take none themselves).
class MixerTab : public View {
 public:
  MixerTab() {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    YGNodeStyleSetPosition(node(), YGEdgeTop, 0);
    YGNodeStyleSetPosition(node(), YGEdgeRight, 0);
    row().alignItems(1).padding(2, 6).gap(4).height(kTabH);
    outset = 0;
  }
  bool hitSelf(SkPoint) const override { return false; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& th = x.th;
    const SkRect b = bounds();
    SkRRect rr;
    const SkVector rad[4] = {{kRadius, kRadius}, {kRadius, kRadius}, {0, 0}, {0, 0}};  // TL TR BR BL
    rr.setRectRadii(b, rad);
    c->drawRRect(rr, fillP(th.light ? th.panel2 : mix(th.panel2, SK_ColorBLACK, 0.55f)));
    // grip dots left of the name: the part to drag
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 2; ++j) c->drawCircle(b.left() + 8 + j * 3.5f, b.centerY() - 3.5f + i * 3.5f, 0.9f, fillP(th.mut));
  }
};

float levelPos(float v) {  // linear peak -> meter position (-60 dB .. +6 dB)
  if (v <= 1e-6f) return 0;
  return std::clamp((20 * std::log10(v) + 60) / 66, 0.f, 1.f);
}

const Icon kFolder{16, {{"M1.8 12.8V4.2a1 1 0 0 1 1-1h3.4l1.6 2h5.4a1 1 0 0 1 1 1v6.6a1 1 0 0 1-1 1H2.8a1 1 0 0 1-1-1z", 1.6f}}};
const Icon kFolderFull{16, {{"M1 13V3.6a1 1 0 0 1 1-1h4.2l1.8 2.2H14a1 1 0 0 1 1 1V13a1 1 0 0 1-1 1H2a1 1 0 0 1-1-1z", 0}}};
const Icon kSpeaker{16, {{"M2 6h2.6L8.4 3v10L4.6 10H2z", 0}, {"M10.6 5.8a3.2 3.2 0 0 1 0 4.4M12.6 3.9a6 6 0 0 1 0 8.2", 1.4f}}};

// the strips area: a row that scrolls sideways (wheel or trackpad), the Master stays outside it. Behind the strips it
// draws the groups, as Ilja picked them on 16 Dec 2026 (folder tab + bridge): one box behind a group and its channels, a
// bridge over them with the group's folder and name in its line, and a folder tab that grows out of the group's own strip.
// The channels of a group have no edge of their own to drag: the box's right edge resizes them all together.
class StripsArea : public View {
 public:
  explicit StripsArea(MixerPanel* p) : fP(p) { row(); grow(); clips = true; scrolls = 1; outset = 0; }
  bool hitSelf(SkPoint) const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint) override {
    float d = std::fabs(e.dx) > std::fabs(e.dy) ? e.dx : e.dy;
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
    c->drawRect(bounds(), fillP(mix(x.th.panel, deep(x.th), 0.85f)));
    song::Song* S = fP->song();
    const auto& st = fP->strips();
    if (!S || st.empty()) return;
    c->save();
    c->clipRect(bounds());  // `clips` is for the strips: a group that goes on under the Master ends here too
    c->translate(scrollOff.x(), scrollOff.y());
    const SkRect vis = bounds().makeOffset(-scrollOff.x(), -scrollOff.y());
    SkFont f = x.text.ui();
    f.setSize(10.5f);
    f.setEmbolden(true);
    const auto& runs = fP->groupRuns();
    for (size_t k = 0; k < runs.size(); ++k) {
      const MixerPanel::GroupRun& R = runs[k];
      const SkRect r = fP->groupBox((int)k);
      if (r.isEmpty() || R.group >= (int)S->tracks.size() || !SkRect::Intersects(r, vis)) continue;
      const song::Track& g = S->tracks[R.group];
      const SkRRect rr = SkRRect::MakeRectXY(r, 8, 8);
      c->drawRRect(rr, fillP(withAlpha(g.color, 0.09f)));
      c->drawRRect(rr, strokeP(withAlpha(g.color, 0.32f), 1));
      // the bridge: one line over all channels with a short tail at each end, the folder and the name in it. The name
      // stays in view while a long group scrolls by.
      const float l = r.left() + 7, e = r.right() - 7, y = r.top() + 7, tail = y + 5, q = 4;
      // beside the folder tab, or over it when the group is folded
      const float x0 = l + (R.from == R.group && r.width() > 150 ? 30 : 8);
      const float room = std::max(0.f, e - x0 - 8 - 14), w = std::min(room, utf8::width(f, g.name));
      const float nx = std::clamp(vis.left() + 10, x0, std::max(x0, e - 8 - 14 - w));
      SkPathBuilder b;
      b.moveTo(l, tail).lineTo(l, y + q).quadTo(l, y, l + q, y).lineTo(nx - 3, y);
      if (nx + 14 + w + 4 < e - q) b.moveTo(nx + 14 + w + 4, y).lineTo(e - q, y).quadTo(e, y, e, y + q).lineTo(e, tail);
      SkPaint bp = strokeP(g.color, 1.8f);
      bp.setStrokeCap(SkPaint::kRound_Cap);
      c->drawPath(b.detach(), bp);
      drawIcon(c, kFolder, SkRect::MakeXYWH(nx, y - 5.5f, 11, 11), g.color);
      drawTxt(c, x, g.name, nx + 14, y + 3.8f, 10.5f, g.color, room, false, false, true);
      for (int i = R.first; i <= R.last; ++i) {
        const song::Track& t = S->tracks[i];
        if (t.kind != "group" || st[i]->hidden()) continue;
        const SkRect s = st[i]->frame();
        if (i != R.group) {  // a group inside the group: a thinner line of its own over its channels
          int v = i;
          for (int j = i + 1; j <= R.last && S->tracks[j].depth > t.depth; ++j) if (!st[j]->hidden()) v = j;
          if (v > i) c->drawLine(s.left() + 24, s.top() - 3, st[v]->frame().right() - 2, s.top() - 3, strokeP(t.color, 1.4f));
        }
        // the folder tab: it goes on behind the strip, so the strip's corner under it is filled
        const float top = s.top() - 9, x1 = s.left() + 22;
        SkPathBuilder p;
        p.moveTo(s.left(), s.top() + 6).lineTo(s.left(), top + 3).quadTo(s.left(), top, s.left() + 3, top);
        p.lineTo(x1 - 3, top).quadTo(x1, top, x1 + 1.5f, top + 3).lineTo(x1 + 5, s.top() + 2).lineTo(x1 + 5, s.top() + 6).close();
        c->drawPath(p.detach(), fillP(t.color));
        drawIcon(c, kFolderFull, SkRect::MakeXYWH(s.left() + 7, top + 0.8f, 8, 8), mix(t.color, SK_ColorBLACK, 0.2f));
      }
      if ((int)k == fLit || (int)k == fDrag)  // the edge that resizes the group
        c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(r.right() - 1.5f, r.top() + 8, r.right() + 1.5f, r.bottom() - 8), 1.5f, 1.5f),
                     fillP(withAlpha(x.th.accent, (int)k == fDrag ? 1.f : 0.7f)));
    }
    c->restore();
  }

 private:
  int edgeAt(SkPoint p) const {
    if (fP->opts.compact) return -1;  // every channel has the same width there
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

// the tab's speaker button: a drawn icon, the font has none
class SpeakerButton : public Button {
 public:
  explicit SpeakerButton(std::function<void()> f) : Button("", std::move(f)) { width(26); }
  std::string describe() const override { return "Output volume"; }
  void paint(SkCanvas* c, const Ctx& x) override {
    Button::paint(c, x);
    const SkRect b = bounds();
    drawIcon(c, kSpeaker, SkRect::MakeXYWH(b.centerX() - 6.5f, b.centerY() - 6.5f, 13, 13), on() ? x.th.onAccent : x.th.btnInk);
  }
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
    drawTxt(c, x, fNow.own ? "Fixed level: this moves Fortuan's own level" : "Output volume", 12, 31, 9.5f, x.th.mut, kW - 24);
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
      for (auto& [k, v] : d.p) f.defaults.push_back({k, v});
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
std::string fxShortName(const std::string& t) {
  if (const FxInfo* f = fxInfo(t)) return f->shortName;
  for (auto& [k, v] : kInstShort)
    if (t == k) return v;
  return t.substr(0, 7);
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
  fScope = add<MeterView>(MeterView::Scope, 60, 30);
  fScope->ghosts = 6;
  fPanScope = add<MeterView>(MeterView::Scope, 60, 20);
  fPanScope->ghosts = 6;
  fPanScope->folded = true;
  fRed = add<MeterView>(MeterView::Reduction, 3, 100);
  fRed->setHidden(true);
  fHist = add<HistoryView>(HistoryView::Wave, 60, 30);
  fPicView = add<PicView>();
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
  if (master()) { song::Song* s = fP->song(); double db = s ? s->masterDb : 0; return db <= -60 ? 0 : std::pow(10, db / 20); }
  const song::Track* t = trk();
  return t ? t->vol : 0.8;
}

void MixerStrip::place(float h) {
  fH = h;
  fW = askedW();
  width(fW).height(h);
  const MixerOpts& o = fP->opts;
  const float W = fW, pad = 5;
  song::Song* S = fP->song();
  const song::Track* t = trk();
  fInst.clear();
  if (t && S && t->kind != "group" && t->kind != "return") {
    fm::Value ty = S->trackValue(fTrack).get("inst").get("preset");
    if (ty.isStr()) fInst = ty.str();
  }
  fName = SkRect::MakeLTRB(pad, 5, W - pad, 21);
  float y = 25;
  fThrowR = SkRect::MakeEmpty();
  if (t && t->kind == "return") {  // hold it: the selected track is thrown into this return
    fThrowR = SkRect::MakeLTRB(pad, y, W - pad, y + 20);
    y = fThrowR.bottom() + 4;
  }
  fFxRows = fSendRows = fInstRow = 0;
  fFxArea = fSendArea = fOut = fPan = fMute = fSolo = fArm = fLoud = fPic = fValue = fPeak = fNum = fTruePk = fTarget = fStereo = SkRect::MakeEmpty();
  fGuardR = fGuardRst = fFitR = fVcaR = fSnapR = fRouteR = fMonoR = fDimR = fSwapR = fAR = fBR = fCopyR = fLossR = SkRect::MakeEmpty();
  fShortMaster = master() && !o.meters && h < 200;
  // the bottom: M / S (tracks); the Master's tool buttons when it is tall enough (they are in Settings too)
  float bottom = h - 4;
  if (!master() && o.buttons) {
    const float bw = std::min(20.f, (W - 2 * pad - 4) / 2);
    fMute = SkRect::MakeLTRB(W / 2 - 2 - bw, h - 21, W / 2 - 2, h - 5);
    fSolo = SkRect::MakeLTRB(W / 2 + 2, h - 21, W / 2 + 2 + bw, h - 5);
    if (t && t->kind != "group" && t->kind != "return" && W - pad - fSolo.right() >= 14)  // record arm, right of S
      fArm = SkRect::MakeLTRB(fSolo.right() + 2, h - 20, std::min(W - pad + 1, fSolo.right() + 2 + bw), h - 6);
    bottom = fMute.top() - 4;
  } else if (master() && !fShortMaster && !o.meters && h >= 330 && W >= 96) {
    const float rh = 17, g = 3;
    float yy = h - 4 - (fP->runCmd ? 4 : 3) * (rh + g) - rh;
    fGuardR = SkRect::MakeLTRB(pad, yy, pad + std::min(48.f, W * 0.42f), yy + rh);
    fGuardRst = SkRect::MakeLTRB(W - pad - rh, yy, W - pad, yy + rh);
    yy += rh + g;
    if (fP->runCmd) { fFitR = SkRect::MakeLTRB(pad, yy, W - pad, yy + rh); yy += rh + g; }
    const float split = pad + (W - 2 * pad) * 0.36f;
    fVcaR = SkRect::MakeLTRB(pad, yy, split - 1.5f, yy + rh);
    fSnapR = SkRect::MakeLTRB(split + 1.5f, yy, W - pad, yy + rh);
    yy += rh + g;
    fRouteR = SkRect::MakeLTRB(pad, yy, W - pad, yy + rh);
    bottom = fGuardR.top() - 6;
    if (fP->toggleCheck) {  // Mono, Dim and L/R over the Guard
      const float w3 = (W - 2 * pad - 6) / 3, y3 = fGuardR.top() - rh - g;
      fMonoR = SkRect::MakeXYWH(pad, y3, w3, rh);
      fDimR = SkRect::MakeXYWH(pad + w3 + 3, y3, w3, rh);
      fSwapR = SkRect::MakeXYWH(pad + 2 * (w3 + 3), y3, w3, rh);
      bottom = y3 - 6;
      if (h >= 336) {  // A, B, copy and the mono loss map over them (a shorter Mixer has them in its settings menu)
        const float y4 = y3 - rh - g, ab = 18;
        fAR = SkRect::MakeXYWH(pad, y4, ab, rh);
        fBR = SkRect::MakeXYWH(pad + ab + 2, y4, ab, rh);
        fCopyR = SkRect::MakeXYWH(fBR.right() + 3, y4, 28, rh);
        fLossR = SkRect::MakeLTRB(fCopyR.right() + 3, y4, W - pad, y4 + rh);
        bottom = y4 - 6;
      }
    }
  }
  if (o.meters) {  // Level meters view: the number under the meter
    fValue = SkRect::MakeLTRB(pad, bottom - 14, W - pad, bottom);
    bottom = fValue.top() - 2;
  } else if (!master() && o.pan) {  // the pan box under the fader (the web Mixer's)
    const int k = panKind();
    const float ph = k == 2 ? 24 : k == 3 ? 28 : 15;
    fPan = SkRect::MakeLTRB(pad + 2, bottom - ph, W - pad - 2, bottom);
    bottom = fPan.top() - 6;
  }
  if (o.value && !o.meters && h >= 150) {  // the fader's setting under it
    fNum = SkRect::MakeLTRB(pad, bottom - 11, W - pad, bottom);
    bottom = fNum.top() - 4;
  }
  if (!master() && o.peak && h >= 150) {  // the highest peak under the fader
    fPeak = SkRect::MakeLTRB(pad, bottom - 11, W - pad, bottom);
    bottom = fPeak.top() - 4;
  }
  if (master() && !fShortMaster && o.loudness) {  // loudness: LUFS (short term) and the true peak
    fLoud = SkRect::MakeLTRB(pad, y, W - pad, y + 15);
    y = fLoud.bottom() + 4;
  }
  if (master() && !fShortMaster && !o.meters) {  // more read-outs, while the fader keeps its room
    auto more = [&](bool on, SkRect& r, float rh) {
      if (!on || bottom - (y + rh + 4) < 88) return;
      r = SkRect::MakeLTRB(pad, y, W - pad, y + rh);
      y = r.bottom() + 4;
    };
    more(o.truePeak, fTruePk, 14);
    more(o.target, fTarget, 23);
    more(o.stereo, fStereo, 23);
  }
  const float faderTop = y, faderBot = bottom;
  bool showScope = false;
  if (fShortMaster) {
    // Ilja's rule: a short Mixer shows the Master as one fader with its levels inside the fader's track
    float cx = W / 2 + 6;
    fFader = SkRect::MakeLTRB(cx - 9, faderTop + 2, cx + 9, faderBot);
    placeAt(fMeter, fFader.makeInset(2, 2));
  } else if (o.meters) {
    fFader = SkRect::MakeLTRB(pad + 2, faderTop + 2, W - pad - 2, faderBot);
    placeAt(fMeter, fFader.makeInset(3, 3));
  } else {
    const int nfx = master() ? (S ? (int)S->masterFx.size() : 0) : (t ? (int)t->fx.size() : 0);
    int nret = 0;
    if (!master() && S && t && t->kind != "return")
      for (const song::Track& r : S->tracks) if (r.kind == "return" && &r != t) ++nret;
    const int inst = fInst.empty() ? 0 : 1;
    int fxRows = o.fx ? std::min(inst + nfx + 1, 8) : 0, sendRows = o.sends ? nret : 0;
    int wellRows = master() ? fxRows : std::max(fxRows, o.fx ? fP->wellRows() : 0);
    bool out = o.out && !master(), pic = picture() >= 0;
    const float RH = 17;
    auto need = [&] {
      return (wellRows ? wellRows * RH + 8 : 0) + (sendRows ? sendRows * 14 + 8 : 0) + (out ? 22 : 0) + (pic ? 52 : 0);
    };
    const float avail = faderBot - faderTop, minFader = 84;
    while (need() > avail - minFader) {  // short: sends go first, the empty well rows, effects, the output, the picture
      if (sendRows) --sendRows;
      else if (wellRows > fxRows) --wellRows;
      else if (fxRows > 1) wellRows = --fxRows;
      else if (fxRows) wellRows = fxRows = 0;
      else if (out) out = false;
      else if (pic) pic = false;
      else break;
    }
    fFxRows = fxRows;
    fInstRow = fxRows > 1 ? inst : 0;
    fSendRows = sendRows;
    if (wellRows) { fFxArea = SkRect::MakeLTRB(pad, y, W - pad, y + wellRows * RH + 4); y = fFxArea.bottom() + 6; }
    if (sendRows) { fSendArea = SkRect::MakeLTRB(pad, y, W - pad, y + sendRows * 14 + 4); y = fSendArea.bottom() + 4; }
    if (out) { fOut = SkRect::MakeLTRB(pad, y, W - pad, y + 17); y += 23; }
    if (pic) {
      const float spare = o.faderH > 0 ? std::max(0.f, faderBot - (y + 52) - std::max(o.faderH, minFader)) : 0;  // a fader height by hand: the picture grows
      fPic = SkRect::MakeLTRB(pad, y, W - pad, y + 46 + spare);
      y += 52 + spare;
      showScope = true;
    } else if (o.faderH > 0) y = std::max(y, faderBot - std::max(o.faderH, minFader));
    // the fader: dB scale on the left, a dark well with the levels inside it (behind the cap), centred
    const float well = master() ? 20 : 14, scale = 20, gw = scale + 4 + well;
    const float x0 = std::max(pad, (W - gw) / 2 - 3);
    fFader = SkRect::MakeLTRB(x0 + scale + 4, y + 4, x0 + scale + 4 + well, faderBot);
    const FaderLook* l = look();
    if (!l) placeAt(fMeter, fFader.makeInset(2, 2));
    else {
      const float lane = l->side ? l->capW : std::max(l->bars, l->capW), all = lane + (l->side ? 4 + l->bars : 0);
      const float left = std::max(pad + std::min(scale + 4, std::max(6.f, W - 2 * pad - all)), (W - all - scale - 4) / 2 + scale + 1);
      fFader = SkRect::MakeLTRB(left, y + 4, left + lane, faderBot);
      const float mx = l->side ? fFader.right() + 4 : fFader.centerX() - l->bars / 2;
      fLevels = SkRect::MakeLTRB(mx, fFader.top(), mx + l->bars, fFader.bottom());
      placeAt(fMeter, fLevels);
    }
  }
  if (const FaderLook* l = look()) fMeter->setLook(l->bar, l->segOn, l->segGap, l->tint);
  else fMeter->setLook(0, 0, 0, MeterView::Gradient);
  const int pic = showScope ? picture() : -1;
  const SkColor tint = master() ? 0xffcfd3db : trk() ? trk()->color : 0xff888888;
  const MixerOpts& po = fP->opts;
  // the stereo dots with colours or one of their extras are drawn by the PicView, the plain ones by the shared meter pass
  const bool dotsPlus = pic == 0 && (po.stGrid || po.stTrail || po.stPhase || po.stPolar || po.picCol[0] != PicScheme::Default);
  fScope->setHidden(pic != 0 || dotsPlus);
  fPanScope->setHidden(fPan.isEmpty() || panKind() != 1);  // the pan box is a small stereo screen; the dials have no room for one
  if (fScope->hidden()) fScope->clearScope();
  if (fPanScope->hidden()) fPanScope->clearScope();
  else placeAt(fPanScope, fPan.makeInset(2, 1));
  fHist->setHidden(pic < 1 || pic > 3);
  fEqOn = pic == kEq;  // painted by the strip itself: it stands still
  fPicView->setHidden((pic < 4 && !dotsPlus) || fEqOn);
  if (pic == 0 && !dotsPlus) placeAt(fScope, fPic.makeInset(2, 2));
  else if (pic >= 1 && pic <= 3) {
    fHist->setKind(pic == 1 ? HistoryView::Wave : pic == 2 ? HistoryView::Field : HistoryView::Spectrum);
    fHist->setColors(fP->opts.picCol[pic], tint, fP->opts.waveStyle);
    fHist->setMarks(po.waveHits, po.waveClip, po.waveCentre);
    placeAt(fHist, fPic.makeInset(2, 2));
  } else if (pic >= 0 && !fEqOn) {
    const MixerOpts& o = po;
    PicView::Look l;
    l.colors = o.picCol[pic];
    l.track = tint;
    l.hold = o.picHold; l.ticks = o.picTicks; l.caps = o.picCaps; l.mirror = o.picMirror;
    l.grid = o.stGrid; l.trail = o.stTrail; l.phase = o.stPhase; l.polar = o.stPolar;
    fPicView->set(pic == 0 ? PicView::Stereo : pic == 4 ? PicView::Levels : pic == 5 ? PicView::Bars : PicView::Fun, (PicView::Anim)o.anim, l);
    placeAt(fPicView, fPic.makeInset(2, 2));
  }
  // gain reduction: a thin bar right of the fader and its levels, only when an effect of the channel can turn it down
  bool red = false;
  if (S && o.reduction) for (const song::Fx& f : t ? t->fx : S->masterFx) red |= f.on && song::reducesGain(f.type);
  const float clear = o.meters ? 0 : std::max({fFader.right() + (look() ? 3.f : 12.f), look() ? fLevels.right() + 2 : 0, capRect().right() + 2});
  const float rx = o.meters ? W - 4 : std::min(W - 5, std::max(clear, fFader.right() + (look() ? 3.f : 16.f)));
  fRed->setHidden(!red || fFader.isEmpty() || rx < clear);
  if (!fRed->hidden()) placeAt(fRed, SkRect::MakeLTRB(rx, fFader.top() + 2, rx + 3, fFader.bottom() - 2));
  relayout();
  invalidate();
}

int MixerStrip::picture() const {
  const song::Song* S = fP->song();
  if (const int own = S ? MixerPanel::picOf(master() ? S->masterMxv : trk() ? trk()->mxv : "") : -1; own >= 0) return own;
  return !master() && fP->opts.picture ? fP->opts.pic : -1;
}

const FaderLook* MixerStrip::look() const {
  const int n = fP->opts.fader;
  if (fP->opts.meters || fShortMaster || n == kFlatBars || n < 1 || n > kFaderLooks) return nullptr;
  return &faderLook(n);
}

// row i of the inserts well (row 0 is the instrument chip when the track has one)
static SkRect wellRow(const SkRect& a, int i) { return SkRect::MakeXYWH(a.left() + 2, a.top() + 2 + i * 17, a.width() - 4, 16); }
SkRect MixerStrip::fxRect(int i) const { return wellRow(fFxArea, i + fInstRow); }
SkRect MixerStrip::sendRect(int i) const { return SkRect::MakeXYWH(fSendArea.left() + 2, fSendArea.top() + 2 + i * 14, fSendArea.width() - 4, 14); }
// a channel of a group has no edge of its own: the group's outer edge resizes them all (StripsArea)
SkRect MixerStrip::gripRect() const { return master() || !trk() || trk()->depth > 0 || trk()->kind == "group" ? SkRect::MakeEmpty() : SkRect::MakeLTRB(fW - 5, 0, fW, fH); }
SkRect MixerStrip::toolRect(Part p) const {
  switch (p) {
    case Guard: return fGuardR;
    case GuardReset: return fGuardRst;
    case Fit: return fFitR;
    case Vca: return fVcaR;
    case Snaps: return fSnapR;
    case Routing: return fRouteR;
    case Mono: return fMonoR;
    case Dim: return fDimR;
    case Swap: return fSwapR;
    case MixA: return fAR;
    case MixB: return fBR;
    case MixCopy: return fCopyR;
    case Loss: return fLossR;
    default: return SkRect::MakeEmpty();
  }
}

SkRect MixerStrip::foldRect() const {
  const song::Track* t = trk();
  return t && t->kind == "group" ? SkRect::MakeXYWH(fName.left() - 1, fName.top(), 16, 16) : SkRect::MakeEmpty();
}

MixerStrip::Hit MixerStrip::hit(SkPoint p) const {
  auto in = [&](const SkRect& r) { return !r.isEmpty() && r.contains(p.x(), p.y()); };
  if (in(gripRect())) return {Grip, -1};
  if (in(fMute)) return {Mute, -1};
  if (in(fSolo)) return {Solo, -1};
  if (in(fArm)) return {Arm, -1};
  if (in(fThrowR)) return {Throw, -1};
  for (Part q : {Guard, GuardReset, Fit, Vca, Snaps, Routing, Mono, Dim, Swap, MixA, MixB, MixCopy, Loss})
    if (in(toolRect(q))) return {q, -1};
  if (fFxRows && in(fFxArea)) {
    int row = int((p.y() - fFxArea.top() - 2) / 17);
    if (row < fInstRow) return {Name, -1};
    int i = row - fInstRow;
    int n = master() ? (int)fP->song()->masterFx.size() : (int)trk()->fx.size();
    if (i >= std::min(n, fFxRows - fInstRow - 1) || i < 0) return {FxAdd, -1};
    return {FxSlot, i};
  }
  if (fSendRows && in(fSendArea)) {
    int i = std::clamp(int((p.y() - fSendArea.top() - 2) / 14), 0, fSendRows - 1);
    SkRect r = sendRect(i);
    return {p.x() > r.right() - 14 ? SendPre : Send, i};
  }
  if (in(fOut)) return {Out, -1};
  if (in(fPeak)) return {Peak, -1};
  if (in(clipRect())) return {Clip, -1};
  if (in(fTruePk)) return {TruePk, -1};
  if (in(fTarget)) return {Target, -1};
  if (in(fPan)) return {Pan, -1};
  SkRect fz = fFader.makeOutset(14, 8);
  if (fP->opts.meters) fz = SkRect::MakeEmpty();
  if (in(fz)) return {Fader, -1};
  if (in(foldRect())) return {Fold, -1};
  if (in(fName)) return {Name, -1};
  if (in(fPic)) return {Pic, -1};
  return {None, -1};
}

namespace {
// the return tracks a strip sends to, in song order
std::vector<int> returnsFor(song::Song* S, int track) {
  std::vector<int> o;
  if (!S) return o;
  for (size_t i = 0; i < S->tracks.size(); ++i)
    if (S->tracks[i].kind == "return" && (int)i != track) o.push_back((int)i);
  return o;
}
double sendLevel(const song::Track& t, const std::string& ret) {
  for (auto& [k, v] : t.sends) if (k == ret) return v;
  return 0;
}
bool sendPre(const song::Track& t, const std::string& ret) {
  return std::find(t.sendPre.begin(), t.sendPre.end(), ret) != t.sendPre.end();
}
float txtW(const Ctx& x, const std::string& s, float size, bool bold = false, bool mono = false) {
  SkFont f = mono ? x.text.mono() : x.text.ui();
  f.setSize(size);
  if (bold) f.setEmbolden(true);
  return utf8::width(f, s);
}
// the web Mixer's dark rounded buttons (M / S, the Master's tools); on = lit
void flatBtn(Lit& lit, SkCanvas* c, const Ctx& x, const SkRect& r, const std::string& label, bool on, SkColor onCol, SkColor onInk) {
  const Theme& th = x.th;
  lit.button(r, {.on = on, .onColor = onCol, .radius = 3});
  drawTxt(c, x, label, r.centerX(), r.centerY() + 3.6f, 10, on ? onInk : th.btnInk, r.width() - 2, true, false, true);
}
constexpr SkColor kWellBlack = 0xff0a0b0e;
// a small filled triangle (drop-down / fold marks; the UI font has no ▾)
void tri(SkCanvas* c, float cx, float cy, float s, bool down, SkColor col) {
  SkPath p;
  if (down) { p.moveTo(cx - s, cy - s * 0.55f); p.lineTo(cx + s, cy - s * 0.55f); p.lineTo(cx, cy + s * 0.65f); }
  else { p.moveTo(cx - s * 0.55f, cy - s); p.lineTo(cx + s * 0.65f, cy); p.lineTo(cx - s * 0.55f, cy + s); }
  p.close();
  c->drawPath(p, fillP(col));
}
}  // namespace


namespace {
const LoudTarget& targetOf(const MixerOpts& o) {
  for (const LoudTarget& t : loudTargets()) if (o.loudTarget == t.id) return t;
  return loudTargets()[0];
}
std::string signedText(float v, bool on, int decimals = 1) {
  if (!on) return "–";
  char b[16];
  std::snprintf(b, sizeof b, "%+.*f", decimals, v);
  return b;
}
std::string peakText(float v) {  // "+1.2", "-6.0", or a dash before anything was heard
  if (v <= 3.2e-5f) return "–";
  char b[16];
  std::snprintf(b, sizeof b, "%+.1f", 20 * std::log10(v));
  return b[0] == '+' && v <= 1 ? b + 1 : b;
}
}  // namespace

SkRect MixerStrip::clipRect() const {
  return master() && !fLoud.isEmpty() ? SkRect::MakeLTRB(fLoud.right() - 11, fLoud.top() - 1, fLoud.right() + 3, fLoud.bottom()) : SkRect::MakeEmpty();
}

void MixerStrip::drawEq(SkCanvas* c, const Ctx& x) {
  const song::Track* t = trk();
  if (!t && !master()) return;
  const uint32_t tint = t ? t->color : 0xffcfd3db;
  const fm::Value fx = t ? fP->song()->trackValue(fTrack).get("fx") : fP->song()->value().get("mfx");
  if (!fEqPic || !fx.sameNode(fEqOf) || fEqRect != fPic || fEqTheme != x.th.id || fEqCol != tint) {
    fEqOf = fx;
    fEqRect = fPic;
    fEqTheme = x.th.id;
    fEqCol = tint;
    ++eqDrawn;
    std::vector<dev::Band> bands;  // every Pro EQ that is on, one after the other
    fm::Value T = t ? fP->song()->trackValue(fTrack) : fm::Value();
    if (!t) { const fm::Value all = dev::tracksAndMaster(fP->song()->value()); T = all.at(all.size() - 1); }
    for (const dev::DeviceState& d : dev::devicesOfTrack(T))
      if (d.type == "eq" && d.on) for (const dev::Band& b : d.bands) if (b.on) bands.push_back(b);
    SkPictureRecorder rec;
    dev::drawEqCurve(rec.beginRecording(fPic), fPic.makeInset(2, 2), bands, mix(tint, pageC(SK_ColorWHITE), 0.8f), x.th);
    fEqPic = rec.finishRecordingAsPicture();
  }
  c->drawPicture(fEqPic);
}

void MixerStrip::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  song::Song* S = fP->song();
  const song::Track* t = trk();
  const SkRect b = bounds();
  // body: a dark rounded card with the page's paper grain, the track's colour as a line along its top (the web Mixer)
  const SkRRect card = SkRRect::MakeRectXY(b, 6, 6);
  SkColor col = t ? t->color : th.accent;
  c->drawRRect(card, fillP(mix(master() ? mix(th.strip, th.panel2, 0.6f) : th.strip, deep(th), 0.55f)));
  drawTexture(c, card, Texture::Paper, 0.16f);
  Lit lit(this, c, x);
  if (t && !fMute.isEmpty()) {
    if (t->mute) lit.lamp(fMute, th.warn);
    if (t->solo) lit.lamp(fSolo, th.onTop);
  }
  if (t && !fArm.isEmpty() && fP->screen()->armed(t->id)) lit.lamp(fArm, 0xffef4b4b);
  const bool guard = !fGuardR.isEmpty() && fP->guardOn();
  if (guard) lit.lamp(fGuardR, th.onTop);
  if (!fMonoR.isEmpty() && fP->checkOn) {  // the Master's listening buttons and the mix that is on
    if (fP->checkOn(Mono)) lit.lamp(fMonoR, th.warn);
    if (fP->checkOn(Dim)) lit.lamp(fDimR, th.warn);
    if (fP->checkOn(Swap)) lit.lamp(fSwapR, th.warn);
    if (!fAR.isEmpty() && fP->mixAB() >= 0) lit.lamp(fP->mixAB() ? fBR : fAR, th.onTop);
  }
  lit.ready();
  lit.halo(b);
  c->drawRRect(card, strokeP(pageC(0xff0c0d10)));
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(3, 0, b.right() - 3, 2.2f), 1, 1), fillP(master() ? withAlpha(th.ink, 0.5f) : col));
  if (t && fP->screen()->selTrack == fTrack)  // the selected track
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.75f, 0.75f), 5.5f, 5.5f), strokeP(withAlpha(col, 0.9f), 1.5f));
  if (t && fP->opts.groupBand && !t->grp.empty())  // the colour of its group
    if (int g = S->trackIndex(t->grp); g >= 0) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(3, 2.6f, b.right() - 3, 5), 1, 1), fillP(S->tracks[g].color));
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
  drawTxt(c, x, name, nx, base, 11, th.ink, nameMax, false, false, true);
  if (t && !t->vca.empty()) {  // on a VCA: a small amber V at the end of the name row
    c->drawCircle(fName.right() - 5, fName.centerY(), 5, fillP(withAlpha(th.warn, 0.85f)));
    drawTxt(c, x, "V", fName.right() - 5, fName.centerY() + 3, 8, SK_ColorBLACK, 99, true, false, true);
  }
  if (fShortMaster || fP->opts.meters) goto faderPart;
  // inserts: a black well; the instrument as a chip in the track's colour, effects as small dark rows with a power dot,
  // "+ Add effect" in a dashed row
  if (!fFxArea.isEmpty()) {
    c->drawRRect(SkRRect::MakeRectXY(fFxArea, 4, 4), fillP(pageC(kWellBlack)));
    c->drawRRect(SkRRect::MakeRectXY(fFxArea, 4, 4), strokeP(pageC(0xff1d1f25)));
    lit.screen(fFxArea, 4);
    if (fInstRow) {
      SkRect r = wellRow(fFxArea, 0);
      c->drawRRect(SkRRect::MakeRectXY(r, 3, 3), fillP(mix(col, SK_ColorBLACK, 0.72f)));
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(r.left() + 3, r.centerY() - 3.5f, 7, 7), 1.5f, 1.5f), fillP(withAlpha(SK_ColorWHITE, 0.7f)));
      drawTxt(c, x, fxShortName(fInst), r.left() + 12, r.centerY() + 3.6f, 10, SK_ColorWHITE, r.width() - 14, false, false, true);
    }
    const std::vector<song::Fx>& fx = master() ? S->masterFx : t->fx;
    int slots = fFxRows - fInstRow - 1;
    int shown = std::min((int)fx.size(), slots);
    for (int i = 0; i < shown; ++i) {
      SkRect r = fxRect(i);
      bool on = fx[i].on;
      c->drawRRect(SkRRect::MakeRectXY(r, 3, 3), fillP(pageC(0xff23252c)));
      c->drawCircle(r.left() + 6, r.centerY(), 2.6f, fillP(on ? th.ok : th.dis));
      drawTxt(c, x, fxShortName(fx[i].type), r.left() + 12, r.centerY() + 3.6f, 10, on ? th.ink : th.mut, r.width() - 13);
    }
    if (shown <= slots && slots >= 0) {
      SkRect r = fxRect(shown);
      if ((int)fx.size() > shown) {
        drawTxt(c, x, "+" + std::to_string(fx.size() - shown) + " more", r.left() + 4, r.centerY() + 3.5f, 9.5f, th.mut, r.width() - 4);
      } else {
        SkPaint d = strokeP(withAlpha(th.mut, 0.45f));
        const SkScalar iv[] = {2, 2};
        d.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(iv, 2), 0));
        c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), 3, 3), d);
        drawTxt(c, x, r.width() >= 66 ? "+ Add effect" : "+ Add", r.centerX(), r.centerY() + 3.5f, 9.5f, th.mut, r.width() - 4, true);
      }
    }
  }
  // sends: return name, level bar, pre/post switch
  if (fSendRows) {
    c->drawRRect(SkRRect::MakeRectXY(fSendArea, 4, 4), fillP(pageC(kWellBlack)));
    std::vector<int> rets = returnsFor(S, fTrack);
    for (int i = 0; i < fSendRows && i < (int)rets.size(); ++i) {
      const song::Track& R = S->tracks[rets[i]];
      SkRect r = sendRect(i);
      double lv = (fDrag == Send && fDragIndex == i && fLiveSend >= 0) ? fLiveSend : sendLevel(*t, R.id);
      bool pre = sendPre(*t, R.id);
      float lw = std::min(26.f, r.width() * 0.32f);
      if (fDrag == Send && fDragIndex == i) drawTxt(c, x, std::to_string((int)std::lround(lv * 100)) + "%", r.left() + 2, r.centerY() + 3.5f, 9, th.ink, lw + 2, false, true);  // the amount, in the name's place
      else drawTxt(c, x, R.name, r.left() + 2, r.centerY() + 3.5f, 9, th.lab, lw);
      SkRect bar = SkRect::MakeLTRB(r.left() + lw + 4, r.centerY() - 2.5f, r.right() - 16, r.centerY() + 2.5f);
      c->drawRRect(SkRRect::MakeRectXY(bar, 2, 2), fillP(mix(th.line, deep(th), 0.5f)));
      SkRect fill = bar;
      fill.fRight = bar.left() + bar.width() * (float)std::clamp(lv, 0.0, 1.0);
      if (fill.width() > 0.5f) c->drawRRect(SkRRect::MakeRectXY(fill, 2, 2), fillP(R.color));
      SkRect pr = SkRect::MakeLTRB(r.right() - 13, r.top() + 2, r.right() - 1, r.bottom() - 2);
      c->drawRRect(SkRRect::MakeRectXY(pr, 2, 2), fillP(pre ? th.onTop : mix(th.line, deep(th), 0.3f)));
      drawTxt(c, x, "P", pr.centerX(), pr.centerY() + 3, 8, pre ? th.onAccent : th.mut, 99, true, false, true);
    }
  }
  // output: a drop-down with the target's colour dot
  if (!fOut.isEmpty()) {
    SkRRect rr = SkRRect::MakeRectXY(fOut, 4, 4);
    c->drawRRect(rr, fillP(pageC(0xff1e2026)));
    c->drawRRect(rr, strokeP(pageC(0xff0d0e12)));
    std::string to = "Master";
    SkColor dot = pageC(0xffd8dae0);
    int ti = -1;
    if (t && !t->out.empty() && t->out != "master") ti = S->trackIndex(t->out);
    else if (t && t->out.empty() && !t->grp.empty()) ti = S->trackIndex(t->grp);
    if (ti >= 0) { to = S->tracks[ti].name; dot = S->tracks[ti].color; }
    c->drawCircle(fOut.left() + 6, fOut.centerY(), 2.4f, fillP(dot));
    drawTxt(c, x, to, fOut.left() + 11, fOut.centerY() + 3.5f, 10, th.btnInk, fOut.width() - 22);
    tri(c, fOut.right() - 7, fOut.centerY(), 3, true, th.mut);
  }
  // the picture (stereo dots or a scrolling wave / field / spectrogram, child views)
  if (!fPic.isEmpty()) {
    c->drawRRect(SkRRect::MakeRectXY(fPic, 3, 3), fillP(pageC(kWellBlack)));
    lit.screen(fPic, 3);
  }
  if (!fPic.isEmpty() && fEqOn) drawEq(c, x);
  if (!fLoud.isEmpty()) {  // the Master: LUFS (short term) left, true peak right; red near 0 dBTP
    char a[32], tp[32];
    if (fLufsS <= -69) std::snprintf(a, sizeof a, "- LUFS");
    else std::snprintf(a, sizeof a, "%.1f LUFS", fLufsS);
    float tdb = fTp > 1e-6f ? 20 * std::log10(fTp) : -99;
    if (tdb < -90) std::snprintf(tp, sizeof tp, "- Peak");
    else std::snprintf(tp, sizeof tp, "%.1f Peak", tdb);
    const float fs = fLoud.width() < 100 ? 7.5f : 8.5f;
    drawTxt(c, x, a, fLoud.left() + 1, fLoud.top() + 11, fs, th.lab, fLoud.width() / 2 + 4, false, true);
    float w = txtW(x, tp, fs, false, true);
    const float lamp = 9;  // the clip light: red once the Master went over 0 dB, until it is clicked
    const bool over = fP->peakOf("@master") > 1;
    const SkPoint lp{fLoud.right() - 4, fLoud.centerY()};
    if (over) c->drawCircle(lp, 5, fillP(withAlpha(0xffff3b3b, 0.35f)));
    c->drawCircle(lp, 3, fillP(over ? 0xffff3b3b : pageC(0xff2c2e36)));
    drawTxt(c, x, tp, fLoud.right() - 1 - lamp - w, fLoud.top() + 11, fs, tdb > -1 ? th.rec : th.lab, fLoud.width() / 2, false, true);
  }
  {
  auto readout = [&](const SkRect& r, const std::string& name, const std::string& val, SkColor col) {
    c->drawRRect(SkRRect::MakeRectXY(r, 4, 4), fillP(pageC(kWellBlack)));
    drawTxt(c, x, name, r.left() + 4, r.top() + 10, 8.5f, th.mut, r.width() - 40);
    drawTxt(c, x, val, r.right() - 4 - txtW(x, val, 8.5f, false, true), r.top() + 10, 8.5f, col, r.width(), false, true);
  };
  if (!fTruePk.isEmpty()) {  // red over the limit of the loudness target, amber within 1 dB of it
    const float d = fTpMax > 1e-5f ? 20 * std::log10(fTpMax) : -99, lim = targetOf(fP->opts).dbtp;
    readout(fTruePk, "True peak", signedText(d, d > -90), d > lim ? 0xffff6b6b : d > lim - 1 ? th.warn : th.ink);
  }
  if (!fTarget.isEmpty()) {
    const LoudTarget& T = targetOf(fP->opts);
    const bool on = fLufsS > -69;
    const float d = fLufsS - T.lufs;
    char n[24];
    std::snprintf(n, sizeof n, "Target %g", T.lufs);
    readout(fTarget, n, signedText(d, on) + (on ? " LU" : ""), !on ? th.mut : std::fabs(d) <= 1 ? th.ok : d > 3 ? 0xffff6b6b : d > 1 ? th.warn : th.ink);
    const SkRect g = SkRect::MakeLTRB(fTarget.left() + 4, fTarget.bottom() - 8, fTarget.right() - 4, fTarget.bottom() - 4);
    auto at = [&](float v) { return g.left() + std::clamp((v + 12) / 18, 0.f, 1.f) * g.width(); };
    c->drawRRect(SkRRect::MakeRectXY(g, 2, 2), fillP(pageC(0xff181a21)));
    c->drawRect(SkRect::MakeLTRB(at(-1), g.top(), at(1), g.bottom()), fillP(0x733ecf8e));
    c->drawRect(SkRect::MakeLTRB(at(0) - 0.5f, g.top() - 1, at(0) + 0.5f, g.bottom() + 1), fillP(th.lab));
    if (on) c->drawRect(SkRect::MakeLTRB(at(d) - 1, g.top() - 1.5f, at(d) + 1, g.bottom() + 1.5f), fillP(SK_ColorWHITE));
  }
  if (!fStereo.isEmpty()) {  // +1 = left and right are the same, 0 = very wide, below 0 cancels in mono
    const bool on = std::max(fL, fR) > 1e-3f;
    readout(fStereo, "Stereo", on ? signedText(fCorr, true, 2) : "–", on && fCorr < 0 ? 0xffff6b6b : on ? th.ink : th.mut);
    const SkRect g = SkRect::MakeLTRB(fStereo.left() + 4, fStereo.bottom() - 8, fStereo.right() - 4, fStereo.bottom() - 4);
    const float px = g.centerX() + std::clamp(fCorr, -1.f, 1.f) * g.width() / 2;
    c->drawRRect(SkRRect::MakeRectXY(g, 2, 2), fillP(pageC(0xff181a21)));
    c->drawRect(SkRect::MakeLTRB(g.centerX() - 0.5f, g.top() - 1, g.centerX() + 0.5f, g.bottom() + 1), fillP(th.lab));
    if (on) c->drawRect(SkRect::MakeLTRB(std::min(px, g.centerX()), g.top(), std::max(px, g.centerX()), g.bottom()), fillP(fCorr < 0 ? 0xffff6b6b : th.ok));
  }
  }
  // the Master's tools: Guard (+ its turn-down and reset), Fit to headroom, VCA, Snapshots, Routing
  if (!fGuardR.isEmpty()) {
    const bool g = guard;
    flatBtn(lit, c, x, fGuardR, "Guard", g, th.onTop, SK_ColorWHITE);
    char gv[24];
    if (!g) std::snprintf(gv, sizeof gv, "off");
    else std::snprintf(gv, sizeof gv, "%+.1f dB", fP->guardDb());
    const float room = fGuardRst.left() - fGuardR.right() - 2;
    if (g && txtW(x, gv, 9.5f, true, true) > room) std::snprintf(gv, sizeof gv, "%+.1f", fP->guardDb());  // no room for "dB"
    float mid = (fGuardR.right() + fGuardRst.left()) / 2;
    drawTxt(c, x, gv, mid, fGuardR.centerY() + 3.5f, 9.5f, g ? th.accent : th.mut, room, true, true);
    drawTxt(c, x, "↺", fGuardRst.centerX(), fGuardRst.centerY() + 4, 11, g ? th.lab : th.dis, 99, true);
    if (!fFitR.isEmpty()) flatBtn(lit, c, x, fFitR, "Fit to headroom", false, 0, 0);
    flatBtn(lit, c, x, fVcaR, "VCA", false, 0, 0);
    flatBtn(lit, c, x, fSnapR, "Snapshots", false, 0, 0);
    flatBtn(lit, c, x, fRouteR, "Routing", false, 0, 0);
    if (!fMonoR.isEmpty() && fP->checkOn) {
      flatBtn(lit, c, x, fMonoR, "Mono", fP->checkOn(Mono), th.warn, SK_ColorBLACK);
      flatBtn(lit, c, x, fDimR, "Dim", fP->checkOn(Dim), th.warn, SK_ColorBLACK);
      flatBtn(lit, c, x, fSwapR, "L/R", fP->checkOn(Swap), th.warn, SK_ColorBLACK);
      if (!fAR.isEmpty()) {
        const int ab = fP->mixAB();
        flatBtn(lit, c, x, fAR, "A", ab == 0, th.onTop, SK_ColorWHITE);
        flatBtn(lit, c, x, fBR, "B", ab == 1, th.onTop, SK_ColorWHITE);
        flatBtn(lit, c, x, fCopyR, ab == 0 ? "A→B" : "B→A", false, 0, 0);
        flatBtn(lit, c, x, fLossR, "Loss", false, 0, 0);
      }
    }
  }
faderPart:
  {
    if (fP->opts.meters) {
      c->drawRRect(SkRRect::MakeRectXY(fFader, 3, 3), fillP(th.light ? th.display : pageC(kWellBlack)));
    } else {
      // the fader's well (levels inside, behind the cap) and its dB scale
      const SkRect rail = fFader;
      if (const FaderLook* l = look()) {
        const float bw = l->bar;
        for (float x0 : {fLevels.left(), fLevels.right() - bw})
          c->drawRect(SkRect::MakeLTRB(x0, fLevels.top(), x0 + bw, fLevels.bottom()), fillP(0xff101217));
        paintFaderGroove(c, *l, rail, capRect().centerY(), t ? t->color : 0xffd8dae0);
      } else {
        c->drawRRect(SkRRect::MakeRectXY(rail, 2, 2), fillP(th.light ? th.display : pageC(kWellBlack)));
        c->drawRRect(SkRRect::MakeRectXY(rail, 2, 2), strokeP(pageC(0xff1d1f25)));
      }
      lit.screen(rail, 2);
      float y0 = rail.bottom() - faderPos(1.0) * rail.height();
      c->drawLine(rail.left() + 1, y0, rail.right() - 1, y0, strokeP(withAlpha(th.ink, 0.35f), 1));
      struct Tick { double db; const char* t; };
      const bool small = rail.height() < 120, tiny = rail.height() < 64;
      for (Tick k : {Tick{6, "+6"}, Tick{0, "0"}, Tick{-6, "-6"}, Tick{-12, "-12"}, Tick{-24, "-24"}, Tick{-40, "-40"}, Tick{-200, "-∞"}}) {
        if ((small && (k.db == -6 || k.db == -40)) || (tiny && k.db != 0)) continue;
        float p = k.db < -100 ? 0 : faderPos(std::pow(10, k.db / 20));
        float yy = rail.bottom() - p * rail.height();
        c->drawLine(rail.left() - 5, yy, rail.left() - 2, yy, strokeP(th.mut, 1));
        if (!fP->opts.scale || fShortMaster || tiny || (rail.left() - 7 < 18)) continue;
        float w = txtW(x, k.t, 8, false, true);
        drawTxt(c, x, k.t, rail.left() - 7 - w, yy + 3, 8, k.db == 0 ? th.lab : th.mut, 99, false, true);
      }
    }
    if (!fValue.isEmpty())  // Level meters view: the level
      drawTxt(c, x, dbText(std::max(fL, fR)), fValue.centerX(), fValue.top() + 11, 10, th.lab, fValue.width(), true, true);
    if (!fNum.isEmpty()) drawTxt(c, x, dbText(gain()), fNum.centerX(), fNum.top() + 9, 9, th.lab, fNum.width(), true, true);
    if (t && !fPeak.isEmpty()) {
      const float pk = fP->peakOf(t->id);
      drawTxt(c, x, peakText(pk), fPeak.centerX(), fPeak.top() + 9, 9, pk > 1 ? 0xffff6b6b : pageC(0xff9aa0ad), fPeak.width(), true, true);
    }
    // pan box
    if (!fPan.isEmpty() && panKind() == 1) {
      c->drawRRect(SkRRect::MakeRectXY(fPan, 3, 3), fillP(pageC(kWellBlack)));
      lit.screen(fPan, 3);
    }
    if (t && !fThrowR.isEmpty()) flatBtn(lit, c, x, fThrowR, "Throw", fP->screen()->throwing() == t->id, t->color, SK_ColorWHITE);
    // M / S
    if (t && !fMute.isEmpty()) {
      flatBtn(lit, c, x, fMute, "M", t->mute, th.warn, SK_ColorBLACK);
      flatBtn(lit, c, x, fSolo, "S", t->solo, th.onTop, SK_ColorWHITE);
      if (!fArm.isEmpty()) {
        const bool on = fP->screen()->armed(t->id);
        flatBtn(lit, c, x, fArm, "", on, 0xffef4b4b, SK_ColorWHITE);
        c->drawCircle(fArm.centerX(), fArm.centerY(), 3.2f, fillP(on ? SK_ColorWHITE : 0xffc2484c));
      }
    }
  }
}

SkRect MixerStrip::capRect() const {
  if (fP->opts.meters) return SkRect::MakeEmpty();
  float yy = fFader.bottom() - faderPos(gain()) * fFader.height();
  if (const FaderLook* l = look())
    return SkRect::MakeXYWH(fFader.centerX() - l->capW / 2, yy - l->capH / 2, l->capW, l->capH);
  return SkRect::MakeLTRB(fFader.left() - 4, yy - 2.5f, fFader.right() + 3, yy + 2.5f);
}

void MixerStrip::paintOver(SkCanvas* c, const Ctx& x) {
  if (fP->focused(fTrack)) c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(1, 1), 5, 5), strokeP(x.th.accent, 2));
  const Theme& th = x.th;
  // fader cap: the web Mixer's white bar across the well with a pointer on its right (over the levels)
  if (!fP->opts.meters) {
    SkRect cap = capRect();
    float yy = cap.centerY();
    SkColor ink = fDrag == Fader || th.light ? th.accent : pageC(0xfff1f2f5);
    if (const FaderLook* l = look()) {
      const song::Track* t = trk();
      paintFaderCap(c, *l, cap, t ? t->color : 0xffd8dae0, fDrag == Fader);
    } else {
    c->drawRRect(SkRRect::MakeRectXY(cap, 1, 1), fillP(ink));
    SkPath tri;
    tri.moveTo(cap.right() - 1, yy);
    tri.lineTo(cap.right() + 7, yy - 5);
    tri.lineTo(cap.right() + 7, yy + 5);
    tri.close();
    c->drawPath(tri, fillP(ink));
    }
    if (fDrag == Fader && fNum.isEmpty()) {  // the value while dragging, beside the cap, unless it stands under the fader
      std::string v = dbText(gain());
      drawTxt(c, x, v, std::min(cap.right() + 9, fW - 4 - txtW(x, v, 9, false, true)), yy - 7, 9, th.lab, 99, false, true);
    }
  }
  if (!fPan.isEmpty()) paintPan(c, x);
  if (fFlashT > 0) c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(1, 1), 5.5f, 5.5f), strokeP(calmFlash ? 0x80ff3b3b : 0xffff3b3b, 2));  // it clipped
  // width grip: shows on hover
  if (hovered() && !gripRect().isEmpty()) c->drawRect(gripRect().makeInset(1, 0), fillP(withAlpha(th.accent, fDrag == Grip ? 0.7f : 0.25f)));
}

void MixerStrip::knobSpots(std::vector<KnobSpot>& out) const {
  if (master()) { if (!fFader.isEmpty()) out.push_back({"ms", fFader}); return; }
  song::Song* S = fP->song();
  if (!S || !trk()) return;
  const std::string t = "t:" + trk()->id + ":";
  if (!fFader.isEmpty()) out.push_back({t + "vol", fFader});
  if (!fPan.isEmpty()) out.push_back({t + "pan", fPan});
  const std::vector<int> rets = returnsFor(S, fTrack);
  for (int i = 0; i < fSendRows && i < (int)rets.size(); ++i) out.push_back({t + "sd-" + S->tracks[rets[i]].id, sendRect(i)});
}

int MixerStrip::panKind() const {
  const int k = fP->opts.panKind;
  return k == 0 ? (fW < 80 ? 2 : 1) : k;  // automatic: a slider, a half dial on a thin channel
}

// the pan control: a line over the box's stereoscope (a child view), or a dial with a small marker where the sound
// really sits (green = in the centre)
void MixerStrip::paintPan(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const song::Track* t = trk();
  const double pan = fLivePan > -2 ? fLivePan : t ? t->pan : 0;
  const SkColor ink = fDrag == Pan ? th.accent : pageC(0xffeef0f4);
  const SkColor mark = std::fabs(fBal) < 0.05f ? th.ok : th.warn;
  const int kind = panKind();
  float textX = fPan.left() + 4;
  if (kind == 1) {  // a white line in the pan box
    const float half = fPan.width() / 2 - 4, cx = fPan.centerX() + (float)pan * half;
    c->drawLine(cx, fPan.top() + 3, cx, fPan.bottom() - 3, strokeP(ink, 2));
    if (cx < fPan.centerX()) textX = -1;
  } else {
    const bool full = kind == 3;
    const float r = full ? 11 : 17, turn = full ? 135 : 90;
    const SkPoint o{fPan.centerX(), full ? fPan.centerY() + 1 : fPan.bottom() - 2};
    const SkRect ring = SkRect::MakeLTRB(o.x() - r, o.y() - r, o.x() + r, o.y() + r);
    SkPaint tr = strokeP(pageC(0xff2a2d35), 3);
    c->drawArc(ring, -90 - turn, 2 * turn, false, tr);
    tr.setColor(t ? t->color : th.accent);
    c->drawArc(ring, -90, (float)pan * turn, false, tr);
    auto on = [&](double v, float q) { const double a = v * turn * 3.14159265 / 180; return SkPoint{o.x() + q * (float)std::sin(a), o.y() - q * (float)std::cos(a)}; };
    const SkPoint a = on(pan, r * 0.35f), b = on(pan, r + 1);
    c->drawLine(a.x(), a.y(), b.x(), b.y(), strokeP(ink, 2));
    if (fBal > -2) c->drawCircle(on(fBal, r + 4), 1.8f, fillP(mark));
  }
  if (fDrag == Pan) {
    char b[16];
    const int pv = (int)std::lround(pan * 50);
    if (pv == 0) std::snprintf(b, sizeof b, "C");
    else std::snprintf(b, sizeof b, "%s%d", pv < 0 ? "L" : "R", std::abs(pv));
    drawTxt(c, x, b, textX < 0 ? fPan.right() - 4 - txtW(x, b, 9, false, true) : textX, kind == 1 ? fPan.centerY() + 3 : fPan.bottom() - 2, 9, th.accent, 40, false, true);
  }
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
  if (master()) {
    double db = g < 0.001 ? -60 : std::clamp(20 * std::log10(g), -60.0, 6.0);
    double gdb = db + (fP->guardOn() ? fP->guardDb() : 0);
    fP->live("@master", "gain", db <= -60 ? 0 : song::masterGainAt(gdb));
    if (commit) { fLiveGain = -1; S->label("Master level"); S->setMasterDb(db); fP->commit(false); }
    else fLiveGain = g;
  } else {
    if (fP->audible(fTrack)) fP->live(trk()->id, "vol", g * S->vcaGain(*trk()));
    if (touch("vol", g, commit)) { fLiveGain = commit ? -1 : g; invalidate(); return; }
    if (commit) { fLiveGain = -1; S->label("Volume " + trk()->name); S->setTrackNum(fTrack, "vol", g); fP->commit(false); }
    else fLiveGain = g;
  }
  invalidate();
}

void MixerStrip::setPan(double p, bool commit) {
  song::Song* S = fP->song();
  if (!S || master()) return;
  p = std::clamp(p, -1.0, 1.0);
  if (std::fabs(p) < 0.01) p = 0;
  fP->live(trk()->id, "pan", p);
  if (touch("pan", (p + 1) / 2, commit)) { fLivePan = commit ? -9 : p; invalidate(); return; }
  if (commit) { fLivePan = -9; S->label("Pan " + trk()->name); S->setTrackNum(fTrack, "pan", p); fP->commit(false); }
  else fLivePan = p;
  invalidate();
}

// the effect "Copy device" took, for every strip of every song (it carries its settings)
static fm::Value& fxClipboard() {
  static fm::Value v;
  return v;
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
    {"stereo", "Stereo dots", "How wide: centre, sides and phase"},
    {"wave", "Wave (scrolling)", "The sound itself, scrolling by"},
    {"field", "Stereo field (scrolling)", "Where the sound sits, over time"},
    {"sgram", "Spectrogram (scrolling)", "Frequencies over time"},
    {"meter", "Level meters", "How loud, left and right"},
    {"spec", "Spectrum", "Bass at the bottom, treble at the top"},
    {"fun", "Fun", "Moves with the sound"},
    {"eq", "EQ curve", "What the channel's EQs do; it stands still"}};
constexpr int kPicOrder[] = {1, 4, 5, 3, 7, 0, 2, 6};
}  // namespace

const char* MixerPanel::picId(int p) { return p >= 0 && p < MixerOpts::kPics ? kPicInfo[p].id : ""; }
const char* MixerPanel::picName(int p) { return p >= 0 && p < MixerOpts::kPics ? kPicInfo[p].name : "None"; }
int MixerPanel::picOf(const std::string& id) {
  for (int i = 0; i < MixerOpts::kPics; ++i) if (id == kPicInfo[i].id) return i;
  return -1;
}

// the pictures, their colours and looks. track -1 = the Master; all = the Mixer's own choice for every channel
std::vector<MenuItem> MixerPanel::picItems(int track, bool all) {
  std::vector<MenuItem> items;
  song::Song* S = song();
  if (!S) return items;
  const std::string own = all ? "" : track < 0 ? S->masterMxv : track < (int)S->tracks.size() ? S->tracks[track].mxv : "";
  const int cur = all ? (opts.picture ? opts.pic : -1) : picOf(own) >= 0 ? picOf(own) : track < 0 || !opts.picture ? -1 : opts.pic;
  auto choose = [this, track, all](int p) {
    if (all) { opts.pic = p; opts.picture = true; optsChanged(); return; }
    song()->setPicture(track, picId(p));
    commit(false);
    optsChanged();
  };
  for (int p : kPicOrder) {
    MenuItem m;
    m.label = kPicInfo[p].name;
    m.sub = kPicInfo[p].sub;
    m.check = true;
    m.checked = p == cur;
    if (p == 6)
      for (int a = 0; a < PicView::kAnims; ++a) {
        MenuItem k;
        k.label = PicView::animName(a);
        k.check = true;
        k.checked = p == cur && opts.anim == a;
        k.run = [this, choose, a] { opts.anim = a; choose(6); };
        m.kids.push_back(k);
      }
    else m.run = [choose, p] { choose(p); };
    items.push_back(m);
  }
  if (cur >= 0 && cur != kEq) {  // (the EQ curve has the track's colour)
    using C = PicScheme;
    std::vector<C> cs{C::Default, C::Heat, C::Tri, C::Bass, C::Fire, C::Ice, C::Spectral, C::White, C::Track};
    if (cur == 0) cs.insert(cs.begin() + 1, C::Zones);
    if (cur == 2) cs = {C::Default, C::Heat, C::Fire, C::Ice, C::Spectral, C::White, C::Track};
    if (cur == 4) cs.insert(cs.begin() + 1, C::Zones);
    if (cur == 5) cs.insert(cs.begin() + 4, C::Rainbow);
    if (cur == 6) cs.insert(cs.begin() + 1, C::Logo);
    MenuItem col;
    col.label = "Colours";
    col.sub = std::string(kPicInfo[cur].name) + ", every channel";
    for (C c : cs) {
      MenuItem m;
      m.label = picSchemeName(c);
      m.check = true;
      m.checked = opts.picCol[cur] == c;
      m.run = [this, cur, c] { opts.picCol[cur] = c; optsChanged(); };
      col.kids.push_back(m);
    }
    items.push_back({"-"});
    items.push_back(col);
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
    if (cur == 1) {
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
    }
    if (cur == 1) { lk.kids.push_back({"-"}); flag("Hit lines", &MixerOpts::waveHits); flag("Clipping marker", &MixerOpts::waveClip); flag("Centre line", &MixerOpts::waveCentre); }
    if (cur == 0) {
      for (const bool polar : {false, true}) {
        MenuItem m;
        m.label = polar ? "Polar view" : "Stereo field";
        m.sub = polar ? "Up is mono, 45 degrees is one side only, flatter is out of phase" : "Mono is an upright line, left and right on the diagonals";
        m.check = true;
        m.checked = opts.stPolar == polar;
        m.run = [this, polar] { opts.stPolar = polar; optsChanged(); };
        lk.kids.push_back(m);
      }
      lk.kids.push_back({"-"});
      flag("Grid lines", &MixerOpts::stGrid);
      flag("Fading trails", &MixerOpts::stTrail);
      flag("Phase, balance and width", &MixerOpts::stPhase);
    }
    if (cur == 4) { flag("Peak hold line", &MixerOpts::picHold); flag("dB ticks", &MixerOpts::picTicks); }
    if (cur == 5) { flag("Peak caps", &MixerOpts::picCaps); flag("Mirror around the centre", &MixerOpts::picMirror); }
    if (!lk.kids.empty()) items.push_back(lk);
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

void MixerPanel::picMenu(int track, SkPoint at) {
  song::Song* S = song();
  if (!S || !window()) return;
  const bool own = picOf(track < 0 ? S->masterMxv : S->tracks[track].mxv) >= 0;
  MenuItem head;
  head.head = true;
  head.label = "Picture of " + (track < 0 ? std::string("the Master") : S->tracks[track].name) + (own ? " (its own)" : "");
  std::vector<MenuItem> items{head};
  for (MenuItem& m : picItems(track, false)) items.push_back(std::move(m));
  items.push_back({"-"});
  MenuItem st;
  st.label = "Mixer settings…";
  st.run = [this, at] { openSettings(at); };
  items.push_back(st);
  lastLayer = openMenu(*window(), std::move(items), at);
}

std::vector<MenuItem> MixerPanel::faderItems() {
  std::vector<MenuItem> items;
  for (int n = 1; n <= kFaderLooks; ++n) {
    MenuItem m;
    m.label = faderLook(n).name;
    m.check = true;
    m.checked = opts.fader == n;
    m.run = [this, n] { opts.fader = n; optsChanged(); };
    items.push_back(m);
  }
  return items;
}

void MixerStrip::outMenu() {
  song::Song* S = fP->song();
  const song::Track* t = trk();
  if (!S || !t) return;
  MixerPanel* P = fP;
  int tr = fTrack;
  std::vector<MenuItem> items;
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
  }
  SkRect r = winRect();
  fP->lastLayer = openMenu(*window(), items, {r.left() + fOut.left(), r.top() + fOut.bottom() + 2});
}

bool MixerStrip::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fP->song();
  if (!S) return true;
  const bool fine = e.mods & kShift;
  if (e.kind == PointerEvent::Down) {
    Hit h = hit(p);
    fDrag = None;
    SkRect wr = winRect();
    SkPoint at{wr.left() + p.x(), wr.top() + p.y()};
    if (e.button == 1) {  // right-click
      if (h.part == FxSlot) fxMenu(h.index, at);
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
      } else if (h.part == Fader) faderMenu(at);
      else if (h.part == Pic) fP->picMenu(fTrack, at);
      else if (h.part == Throw) fP->lastLayer = openMenu(*window(), fP->screen()->throwMenu(), at);
      else if (!master() && h.part != Pic) {  // a channel: the same menu as its track in the arrangement
        fP->screen()->selectTrack(fTrack);
        fP->screen()->trackMenu(fTrack, at);
      } else fP->openSettings(at);
      return true;
    }
    if (master() && (h.part == None || h.part == Name || h.part == FxSlot || h.part == Pic)) fP->screen()->selectMaster();
    switch (h.part) {
      case Guard: fP->setGuard(!fP->guardOn()); return true;
      case GuardReset: fP->resetGuard(); return true;
      case Fit: if (fP->runCmd) fP->runCmd("mix.mfit"); return true;
      case Vca: fP->openVca(); return true;
      case Snaps: fP->openSnapshots(); return true;
      case Routing: fP->openRouting(); return true;
      case Peak: fP->resetPeak(e.mods & kShift ? "" : trk()->id); return true;
      case Clip: fP->resetPeak("@master"); return true;
      case TruePk: fTpMax = 0; invalidate(fTruePk); return true;
      case Target: targetMenu(); return true;
      case MixA: case MixB: fP->switchMix(h.part == MixB); return true;
      case MixCopy: fP->copyMix(); return true;
      case Loss: if (fP->runCmd) fP->runCmd("ni.monoLoss"); return true;
      case Mono: case Dim: case Swap:
        if (fP->toggleCheck) fP->toggleCheck(h.part);
        invalidate();
        return true;
      case Throw: if (fP->screen()->throwDown(trk()->id)) fDrag = Throw; invalidate(fThrowR); return true;
      case Fold: fP->foldLater(fTrack); return true;
      case Arm: fP->screen()->toggleArm(fTrack); return true;
      case Mute: case Solo:
        fP->screen()->toggleTrack(fTrack, h.part == Mute ? "mute" : "solo");
        fP->valuesChanged();
        return true;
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
        if (!master()) fP->screen()->selectTrack(fTrack);
        if (e.clicks >= 2 && !master() && fP->goDevice) { fP->goDevice(fTrack, trk()->fx[h.index].id); return true; }
        fDrag = FxSlot;
        fDragIndex = h.index;
        fDownAt = p;
        fCabling = false;
        return true;
      }
      case FxAdd: fP->openAddEffect(fTrack, at); return true;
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
        fDrag = Send;
        fDragIndex = h.index;
        fStartV = (float)sendLevel(*trk(), S->tracks[returnsFor(S, fTrack)[h.index]].id);
        break;
      }
      case Name: case Pic: case None: {  // the channel itself: select it, double-click = its devices, drag = scroll the row
        if (!master()) {
          fP->screen()->selectTrack(fTrack);
          if (e.clicks >= 2 && h.part != Pic) { if (fP->goDevice) fP->goDevice(fTrack, ""); return true; }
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
      if (e.clicks >= 2) { setGain(1.0, true); return true; }
      fDrag = Fader;
      float pos = faderPos(gain()), capY = fFader.bottom() - pos * fFader.height();
      if (std::fabs(p.y() - capY) > 8) {  // not on the cap: the cap jumps here
        pos = std::clamp((fFader.bottom() - p.y()) / fFader.height(), 0.f, 1.f);
        setGain(faderGain(pos), false);
      }
      fGrab = p.y(); fStartV = pos;
      return true;
    }
    if (h.part == Pan) {
      if (e.clicks >= 2) { setPan(0, true); return true; }
      fDrag = Pan; fGrab = panKind() == 3 ? p.y() : p.x(); fStartV = (float)trk()->pan;
      return true;
    }
    if (fDrag == Send) { pointer({PointerEvent::Move, e.x, e.y, 0, 1, e.mods}, p); return true; }
    return true;
  }
  if (fScrolling && e.kind != PointerEvent::Down) {
    SkRect w = winRect();
    const float x = w.left() + p.x();
    if (!fCabling && std::fabs(x - fDownAt.x()) > 4) fCabling = true;
    if (fCabling) { fP->scrollStrips(x - fDownAt.x()); fDownAt.fX = x; }
    if (e.kind == PointerEvent::Up) fScrolling = false;
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag != None) {
    switch (fDrag) {
      case FxSlot: {
        if (!fCabling && std::hypot(p.x() - fDownAt.x(), p.y() - fDownAt.y()) > 5) fCabling = true;
        if (fCabling) { SkRect w = winRect(); fP->fxDragMove(fTrack, fDragIndex, {w.left() + p.x(), w.top() + p.y()}, (e.mods & (kAlt | kShift)) != 0); }
        break;
      }
      case Fader: {
        float pos = fStartV - (p.y() - fGrab) / std::max(1.f, fFader.height()) * (fine ? 0.1f : 1.f);
        setGain(faderGain(pos), false);
        break;
      }
      case Pan: {  // a full dial turns up and down
        const float by = panKind() == 3 ? (fGrab - p.y()) / 60 : (p.x() - fGrab) / std::max(1.f, fPan.width() / 2);
        setPan(fStartV + by * (fine ? 0.1f : 1.f), false);
        break;
      }
      case Send: {
        std::vector<int> rets = returnsFor(S, fTrack);
        if (fDragIndex < (int)rets.size()) {
          SkRect r = sendRect(fDragIndex);
          float lw = std::min(26.f, r.width() * 0.32f);
          float x0 = r.left() + lw + 4, x1 = r.right() - 16;
          fLiveSend = std::clamp((p.x() - x0) / std::max(1.f, x1 - x0), 0.f, 1.f);
          const std::string rid = S->tracks[rets[fDragIndex]].id;
          fP->holdStrips = true;  // a lane may start or go off: keep this strip alive
          const auto t = fP->screen()->touchKnob("t:" + trk()->id + ":sd-" + rid, fLiveSend, fTouching ? 1 : 0);
          fP->holdStrips = false;
          fTouching = true;
          if (t == ArrangeScreen::Touched::Free) fP->live(rid, "send", fLiveSend, trk()->id);
          invalidate();
        }
        break;
      }
      case Out: {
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
    if (d == FxSlot) {
      if (fCabling) { SkRect w = winRect(); fCabling = false; fP->fxDragEnd(fTrack, fDragIndex, {w.left() + p.x(), w.top() + p.y()}, (e.mods & (kAlt | kShift)) != 0); }
      return true;
    }
    if (d == Out) {
      if (fCabling) { SkRect w = winRect(); fCabling = false; fP->cableEnd(fTrack, {w.left() + p.x(), w.top() + p.y()}, (e.mods & kAlt) != 0); }
      else outMenu();
      return true;
    }
    if (d == Fader && fLiveGain >= 0) setGain(fLiveGain, true);
    else if (d == Pan && fLivePan > -2) setPan(fLivePan, true);
    else if (d == Send && fLiveSend >= 0) {
      std::vector<int> rets = returnsFor(S, fTrack);
      std::string rid = S->tracks[rets[fDragIndex]].id;
      fTouching = false;
      fP->holdStrips = true;
      const auto t = fP->screen()->touchKnob("t:" + trk()->id + ":sd-" + rid, fLiveSend, 2);
      fP->holdStrips = false;
      if (t == ArrangeScreen::Touched::Written) { fLiveSend = -1; fP->valuesChanged(); invalidate(); return true; }
      bool had = sendLevel(*trk(), rid) > 0;
      S->setSend(fTrack, rid, fLiveSend);
      if (!had && fP->opts.sendPre) { S->amendNext(); S->setSendPre(fTrack, rid, true); }
      fLiveSend = -1;
      fP->commit(!had);  // a send that did not exist yet needs the scene again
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

bool MixerStrip::scroll(const ScrollEvent& e, SkPoint p) {
  // the wheel over a fader, the pan box or a send changes it (Alt = fine); sideways, and everywhere else, it scrolls the row
  if (std::fabs(e.dx) > std::fabs(e.dy) || e.dy == 0) return false;
  const Hit h = hit(p);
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
  if (h.part == Fader) setGain(faderGain((float)v), true);
  else if (h.part == Pan) setPan(v * 2 - 1, true);
  else {
    using T = ArrangeScreen::Touched;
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
  }
  invalidate();
}

void MixerStrip::meter(const song::Meter& m) {
  fL = m.l;
  fR = m.r;
  if (fP->notePeak(master() ? "@master" : trk() ? trk()->id : "", std::max(m.l, m.r))) invalidate(master() ? clipRect() : fPeak);
  if (!fPan.isEmpty() && panKind() != 1) {  // the dials' marker moves half a point at a time at most, so a steady sound redraws nothing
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
  if (master() && !fLoud.isEmpty() && (m.lufsM != fLufsM || m.lufsS != fLufsS || m.tp != fTp)) invalidate(fLoud);
  if (master()) { fTp = m.tp; fLufsM = m.lufsM; fLufsS = m.lufsS; }
  fMeter->setLevel(levelPos(m.l), levelPos(m.r));
  if (!fScope->hidden()) {
    std::vector<SkPoint> pts;
    if (m.scope.size() >= 2) {
      float k = 0.75f * std::sqrt(std::clamp(std::max(m.l, m.r), 0.f, 1.f));
      for (size_t f = 0; f + 1 < m.scope.size(); f += 8) {  // 64 of the 256 frames
        float L = m.scope[f] / 127.f, R = m.scope[f + 1] / 127.f;
        pts.push_back({(R - L) * k * 0.7f, (L + R) * k * 0.5f});
      }
    }
    fScope->setScope(pts);
  }
  if (!fPanScope->hidden()) {  // the old app's pan screen: up = middle, across = side, both against the recent peak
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
  if (!fPicView->hidden()) fPicView->push(m.l, m.r, m.scope);
  if (fP->opts.meters) invalidate(fValue);
}

// ============================================================================================ panel

MixerPanel::MixerPanel(ArrangeScreen* s) : fS(s) {
  clips = true;
  lightRoom = true;
  coversMeters = true;  // task NPF: the track header meters under the Mixer stay under it
  outset = 9;           // the drawn shadow around the floating window
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(node(), YGEdgeLeft, fX);
  YGNodeStyleSetPosition(node(), YGEdgeTop, fY);
  height(fHeight + kTabH);
  padding(0, kEdge);
  YGNodeStyleSetPadding(node(), YGEdgeTop, kTabH);  // the tab stands on the window, as in the old app: it covers nothing
  fBody = add<View>();
  fBody->row().grow();
  fArea = fBody->add<StripsArea>(this);
  fLane = add<CableLane>(this);
  fLane->setHidden(true);
  add<View>()->height(8);  // the bottom border: drag it to resize
  // the tab last: it draws over the strips (task WLP4: VCA, Snapshots, Routing, Guard sit in the Master strip)
  fHeader = add<MixerTab>();
  fHeader->add<View>()->width(12);  // the grip dots
  fHeader->add<Label>("MIXER", 1, Label::Lab, 700);
  fMetersBtn = fHeader->add<Button>("Level meters", [this] { opts.meters = !opts.meters; optsChanged(); });
  fMetersBtn->tip = "Level meters view: big meters instead of faders";
  fCableBtn = fHeader->add<Button>("Cables", [this] { setCables(!opts.cables); });
  fCableBtn->tip = "Cables: show the sends, group outputs and sidechains as cables under the channels. Drag from the dot under a channel to make a new one.";
  fVolBtn = fHeader->add<SpeakerButton>([this] { openVolume(); });
  fVolBtn->tip = "Output volume: how loud your speakers or headphones are";
  fSetBtn = fHeader->add<Button>("⚙", [this] { SkRect r = fSetBtn->winRect(); openSettings({r.left(), r.bottom() + 2}); });
  fSetBtn->tip = "Mixer settings: what the strips show, strip width, VCA, snapshots, routing, guard";
  Button* shut = fHeader->add<Button>("✕", [this] { open(false); });
  shut->tip = "Close the Mixer";
  shut->cmd = "view.mixer";
  fHeader->tip = "Drag the tab to move the Mixer";
}

song::Song* MixerPanel::song() const { return fS->song(); }
song::Engine& MixerPanel::engine() { return fS->engine(); }

void MixerPanel::open(bool on) {
  setHidden(!on);
  engine().scopes(on);
  if (on) { rebuild(); fitArea(); }
  if (on && opts.sendsOnOpen && !opts.sends) { opts.sends = true; optsChanged(); }
  if (window()) window()->invalidateAll();
}

SkRect MixerPanel::stripRect(int track) const {
  for (const MixerStrip* s : fStrips) if (s->track() == track) return s->winRect();
  return SkRect::MakeEmpty();
}

void MixerPanel::focusStrip(int track) {
  float x = 0, at = 0, w = 0;  // from the widths, because a Mixer that has just opened is not laid out yet
  for (MixerStrip* s : fStrips) {
    x += YGNodeStyleGetMargin(s->node(), YGEdgeLeft).value;
    if (s->track() == track) { at = x; w = s->stripW(); }
    x += s->stripW() + YGNodeStyleGetMargin(s->node(), YGEdgeRight).value;
  }
  if (w > 0) {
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
  if (!fFocusOn) return;
  if (t < fFocusEnd - 0.01) { wakeAt(fFocusEnd); return; }
  fFocusOn = false;
  invalidate();
}

void MixerPanel::rebuild() {
  ++rebuilds;
  fArea->clearChildren();
  fStrips.clear();
  if (fMaster && fPinned) fBody->removeChild(fMaster);  // not pinned: it went with the strips
  fMaster = nullptr;
  song::Song* S = song();
  fRuns.clear();
  fSizing = -1;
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
      YGNodeStyleSetMargin(m->node(), YGEdgeLeft, 2);
      YGNodeStyleSetMargin(m->node(), YGEdgeRight, 2);
      YGNodeStyleSetMargin(m->node(), YGEdgeTop, kStripTop);
      if (S->tracks[i].hidden) m->setHidden(true);  // inside a folded group
      fStrips.push_back(m);
    }
    for (const GroupRun& r : fRuns)  // room for the box around it
      if (r.seen >= 0) {
        YGNodeStyleSetMargin(fStrips[r.from]->node(), YGEdgeLeft, 9);
        YGNodeStyleSetMargin(fStrips[r.seen]->node(), YGEdgeRight, 9);
      }
  }
  fPinned = masterPinned();
  fMaster = (fPinned ? fBody : fArea)->add<MixerStrip>(this, -1);
  YGNodeStyleSetMargin(fMaster->node(), YGEdgeTop, kStripTop);
  YGNodeStyleSetMargin(fMaster->node(), YGEdgeLeft, kMasterGap);
  YGNodeStyleSetMargin(fMaster->node(), YGEdgeRight, kMasterGap);
  if (S) {  // the guard's turn-down as saved
    fm::Value g = S->value().get("hg").get("g");
    fGuardG = fGuardSaved = g.isNum() ? (float)std::min(0.0, g.num()) : 0.f;
  }
  placeAll();
}

// the Master lets go in a narrow Mixer, where it would cover the channels, and comes back in a wider one
// (when every channel fits there is nothing to cover)
bool MixerPanel::masterPinned() const {
  const float w = panelWidth();
  return opts.pinMaster && (w >= (opts.compact ? 360 : 600) || w >= fullWidth() - 0.5f);
}

SkRect MixerPanel::groupBox(int run) const {
  if (run < 0 || run >= (int)fRuns.size() || fRuns[run].seen < 0) return SkRect::MakeEmpty();
  const SkRect a = fStrips[fRuns[run].from]->frame(), b = fStrips[fRuns[run].seen]->frame();
  return SkRect::MakeLTRB(a.left() - 5, a.top() - kStripTop + 1.5f, b.right() + 5, a.bottom() + 4);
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
  const SkRect w = winRect(), b = fVolBtn->winRect();
  const float x = std::max(4.f, b.centerX() - VolumePop::kW / 2), above = w.top() - VolumePop::kH - 6;
  fVol = window()->openLayer(std::make_unique<VolumePop>(this), {x, above >= 4 ? above : w.top() + kTabH + 4}, false, true);
}

void MixerPanel::outputChanged() {
  if (fVol && window() && window()->hasLayer(fVol)) static_cast<VolumePop*>(fVol)->refresh();
}
View* MixerPanel::volumeSlider() const { return fVol && window() && window()->hasLayer(fVol) ? static_cast<VolumePop*>(fVol)->slider() : nullptr; }

void MixerPanel::scrollStrips(float dx) {
  ScrollEvent e{};
  e.dx = dx;
  fArea->scroll(e, {0, 0});
}

// a fold rebuilds the strips, so it waits until the click that asked for it is over
void MixerPanel::foldLater(int track) {
  fFoldTrack = track;
  wakeAt(now());
}
void MixerPanel::songChanged() {
  if (hidden()) return;
  if (holdStrips) { valuesChanged(); return; }
  rebuild();
}

void MixerPanel::valuesChanged() {
  for (MixerStrip* s : fStrips) s->invalidate();
  if (fMaster) fMaster->invalidate();
  if (opts.cables) fLane->refresh();
}

void MixerPanel::placeAll() {
  if (fMaster && masterPinned() != fPinned) { rebuild(); return; }
  float bodyH = std::max(40.f, fHeight - 8 - kStripTop - 6);
  fLane->setHidden(!opts.cables);
  fCableBtn->setOn(opts.cables);
  if (opts.cables) {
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
  for (MixerStrip* s : fStrips) s->place(bodyH);
  if (fMaster) fMaster->place(bodyH);
  if (fS->frame().width() > 0) clampPlace();  // the width follows the channels, the tab stays in reach
  clampScroll();
  fMetersBtn->setOn(opts.meters);
  if (fGuardBtn) fGuardBtn->setOn(guardOn());
  relayout();
  invalidate();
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
  if (opts.meters != fMetersBtn->on()) fMetersBtn->setOn(opts.meters);
  placeAll();
  if (onOpts) onOpts(opts);
}

void MixerPanel::setPanelHeight(float h) {
  float maxH = std::max(120.f, fS->frame().height() - fY - kTabH - 6);
  fHeight = std::clamp(h, 110.f, maxH);
  height(fHeight + kTabH);
  ++resizes;
  placeAll();
}

// The window is never wider than its channels and the Master, so no empty space can show between them.
float MixerPanel::rowWidth() const {
  float x = 0, last = 0;
  for (const MixerStrip* m : fStrips) {
    if (m->hidden()) continue;  // inside a folded group
    x += YGNodeStyleGetMargin(m->node(), YGEdgeLeft).value + m->askedW();
    last = YGNodeStyleGetMargin(m->node(), YGEdgeRight).value;
    x += last;
  }
  return x + std::max(0.f, kRowEnd - last);
}

float MixerPanel::tabNeed() const { return std::max(240.f, fHeader ? fHeader->frame().width() : 0.f); }

// the few channels of a small song are narrower than the tab: the Master fills the rest
float MixerPanel::masterWidth() const {
  const float w = opts.compact ? 64 : opts.masterW;
  return std::max(w, tabNeed() - 2 * kEdge - 2 * kMasterGap - rowWidth());
}

float MixerPanel::fullWidth() const {
  // not kept in view, the Master ends the scrolling row, which keeps a little more room at its end
  return 2 * kEdge + rowWidth() + 2 * kMasterGap + masterWidth() + (opts.pinMaster ? 0 : kRowEnd - kMasterGap);
}

float MixerPanel::rowRoom() const { return panelWidth() - 2 * kEdge - (fMaster && fPinned ? fMaster->askedW() + 2 * kMasterGap : 0); }

void MixerPanel::clampScroll() {
  const float row = rowWidth() + (fMaster && !fPinned ? fMaster->askedW() + kMasterGap + kRowEnd : 0);
  const float x = std::clamp(fArea->scrollOff.x(), std::min(0.f, rowRoom() - row), 0.f);
  if (x == fArea->scrollOff.x()) return;
  fArea->scrollOff.fX = x;
  fArea->invalidate();
}

float MixerPanel::panelWidth() const {
  const float maxW = std::min(fullWidth(), std::max(240.f, fS->frame().width() - fX - 10));
  return fW > 0 ? std::min(fW, maxW) : maxW;
}

void MixerPanel::fitWidth() {
  if (window()) window()->invalidateWin(winRect().makeOutset(outset, outset));  // where it was
  width(panelWidth());
  relayout();
  invalidate();
}

void MixerPanel::setPanelWidth(float w) {
  const float full = fullWidth(), maxW = std::max(240.f, fS->frame().width() - fX - 4);
  fW = w >= full - 0.5f && full <= maxW ? 0 : std::clamp(w, 240.f, maxW);  // as wide as it goes = it follows the channels
  ++resizes;
  if (fMaster && masterPinned() != fPinned) rebuild();
  clampScroll();
  fitWidth();
}

void MixerPanel::clampPlace() {
  const SkRect a = fS->frame();
  // keep the tab reachable: the whole tab and at least 160 points of the window inside the arrangement screen
  const float tabW = fHeader ? std::max(160.f, fHeader->frame().width() + 8) : 160.f;  // the whole tab stays on screen
  fX = std::clamp(fX, tabW - panelWidth(), std::max(0.f, a.width() - 160));
  fY = std::clamp(fY, 0.f, std::max(0.f, a.height() - kTabH - 8));
  YGNodeStyleSetPosition(node(), YGEdgeLeft, fX);
  YGNodeStyleSetPosition(node(), YGEdgeTop, fY);
  width(panelWidth());
}

void MixerPanel::setPlace(float x, float y, float w, float h) {
  fX = x;
  fY = y;
  fW = w > 0 ? std::max(240.f, w) : 0;
  fHeight = std::max(110.f, h);
  fCablesShown = opts.cables;  // the saved height has the lane in it
  YGNodeStyleSetPosition(node(), YGEdgeLeft, fX);
  YGNodeStyleSetPosition(node(), YGEdgeTop, fY);
  height(fHeight + kTabH);
  if (fW > 0) width(fW);
  wish();
  if (!hidden()) fitArea();
}

void MixerPanel::fitArea() {
  const SkRect a = fS->frame();
  fFitFor = {a.width(), a.height()};
  fX = fWish.x; fY = fWish.y; fW = fWish.w; fHeight = fWish.h;
  // too low: it moves up first, then it gets shorter (the strips leave out parts); too narrow: it moves left, then narrower
  fY = std::min(fY, std::max(0.f, a.height() - fHeight - 6));
  fFitTab = tabNeed();
  if (const float full = fullWidth(), want = fW > 0 ? std::min(fW, full) : full; fW > 0 || want <= a.width() - 20)
    fX = std::min(fX, std::max(10.f, a.width() - want - 10));
  clampPlace();
  setPanelHeight(fHeight);
}

bool MixerPanel::tick(double) {  // asked for by paint
  const SkRect a = fS->frame();
  if (!fMoving && !fResizing && !fResizingW && (fFitFor != SkSize{a.width(), a.height()} || fFitTab != tabNeed())) fitArea();
  return false;
}

void MixerPanel::moveTo(float x, float y) {
  if (window()) window()->invalidateWin(winRect().makeOutset(outset, outset));  // where it was
  fX = x;
  fY = y;
  clampPlace();
  ++moves;
  relayout();
  invalidate();
}

SkRect MixerPanel::resizeGrip() const { SkRect b = bounds(); return SkRect::MakeLTRB(kRadius, b.bottom() - 8, b.right() - kRadius, b.bottom()); }
SkRect MixerPanel::rightGrip() const { SkRect b = bounds(); return SkRect::MakeLTRB(b.right() - kEdge - 1, kTabH, b.right(), b.bottom()); }
SkRect MixerPanel::tabRect() const { return fHeader ? fHeader->frame() : SkRect::MakeEmpty(); }

void MixerPanel::showStrips(int first, int last) {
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
  const song::Track& t = S->tracks[track];
  return !t.mute && (!solo || t.solo || t.bus);
}

void MixerPanel::live(const std::string& node, const char* k, double v, const std::string& from) {
  char num[40];
  std::snprintf(num, sizeof num, "%.6g", v);
  std::string l = "[{\"n\":\"" + node + "\",\"k\":\"" + k + "\",\"v\":" + num;
  if (!from.empty()) l += ",\"from\":\"" + from + "\"";
  l += "}]";
  engine().params(l);
}

void MixerPanel::commit(bool reload) {
  fS->soundChanged(reload);
  // the track list is the same; strip parts may change (an effect added or removed)
  placeAll();
}

void MixerPanel::metersIn(const std::vector<std::pair<std::string, song::Meter>>& m) {
  song::Song* S = song();
  if (!S) return;
  for (auto& [id, v] : m) {
    if (id == "@master") { if (fMaster) fMaster->meter(v); guardStep(v); continue; }
    int i = S->trackIndex(id);
    if (i >= 0 && i < (int)fStrips.size()) fStrips[i]->meter(v);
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
}

bool MixerPanel::metersIdle() {
  guardStopped();
  bool any = false;
  auto fall = [&](MixerStrip* s) {
    if (!s || (s->fL <= 0 && s->fR <= 0 && s->fFlashT <= 0)) return;
    song::Meter m;
    m.l = s->fL * 0.6f < 0.002f ? 0 : s->fL * 0.6f;
    m.r = s->fR * 0.6f < 0.002f ? 0 : s->fR * 0.6f;
    s->meter(m);
    any = true;
  };
  for (MixerStrip* s : fStrips) fall(s);
  fall(fMaster);
  return any;
}

SkPath MixerPanel::outline(float in) const {
  const SkRect b = bounds().makeInset(in, in);
  const float r = kRadius, top = kTabH + in, tl = std::max(b.left(), tabRect().left() + in);
  SkPathBuilder p;
  p.moveTo(tl, top).lineTo(tl, b.top() + r).quadTo(tl, b.top(), tl + r, b.top());
  p.lineTo(b.right() - r, b.top()).quadTo(b.right(), b.top(), b.right(), b.top() + r);
  p.lineTo(b.right(), b.bottom() - r).quadTo(b.right(), b.bottom(), b.right() - r, b.bottom());
  p.lineTo(b.left() + r, b.bottom()).quadTo(b.left(), b.bottom(), b.left(), b.bottom() - r);
  if (tl > b.left() + r) p.lineTo(b.left(), top + r).quadTo(b.left(), top, b.left() + r, top);
  return p.close().detach();
}

// outline() as two rounded rectangles, the window and its tab. Its corners are flatter than a circle: 0.85 of the radius fits
void MixerPanel::covers(std::vector<SkRRect>& out) const {
  const SkRect w = winRect();
  const float s = winScale(), r = kRadius * 0.85f * s, top = w.top() + kTabH * s;
  const SkRect tab = SkRect::MakeLTRB(std::max(w.left(), w.left() + tabRect().left() * s), w.top(), w.right(), top + kRadius * s);
  const bool wide = tab.left() <= w.left() + kRadius * s;  // the tab starts at the window's edge: no corner under it
  SkRRect a, b;
  const SkVector body[4] = {{wide ? 0 : r, wide ? 0 : r}, {0, 0}, {r, r}, {r, r}}, up[4] = {{r, r}, {r, r}, {0, 0}, {0, 0}};  // TL TR BR BL
  a.setRectRadii(SkRect::MakeLTRB(w.left(), top, w.right(), w.bottom()), body);
  b.setRectRadii(tab, up);
  out.push_back(a);
  out.push_back(b);
}

bool MixerPanel::hitSelf(SkPoint p) const { return p.y() >= kTabH || p.x() >= tabRect().left(); }

void MixerPanel::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  SkRect b = bounds();
  if (fFitFor != SkSize{fS->frame().width(), fS->frame().height()} || fFitTab != tabNeed()) animate();  // placed on the next frame, never while drawing
  const SkPath win = outline(0);
  // a soft shadow (three flat outlines, no blur: cheap on every partial frame) and the floating window's body with its tab
  for (int i = 3; i >= 1; --i) c->drawPath(win, strokeP(withAlpha(SK_ColorBLACK, i == 3 ? 0.07f : 0.1f), i * 5.f));
  c->drawPath(win, fillP(mix(th.panel, deep(th), 0.85f)));
  // the bottom border: a handle in the middle (drag = height), the corner (drag = both)
  SkRect g = resizeGrip();
  const bool rs = fResizing || fResizingW;
  SkRect h = SkRect::MakeXYWH(b.centerX() - 22, g.centerY() - 1.5f, 44, 3);
  c->drawRRect(SkRRect::MakeRectXY(h, 1.5f, 1.5f), fillP(rs ? th.accent : th.mut));
  for (int i = 0; i < 3; ++i)  // corner grip: three short diagonals
    c->drawLine(b.right() - 4 - i * 4, b.bottom() - 2, b.right() - 2, b.bottom() - 4 - i * 4, strokeP(rs ? th.accent : th.mut, 1));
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
  c->drawPath(outline(0.5f), strokeP(fMoving ? th.accent : th.line, 1));
  for (int t : {fMarkA, fMarkB})
    if (SkRect r = markRect(t); !r.isEmpty()) c->drawRRect(SkRRect::MakeRectXY(r, 6, 6), strokeP(fMarkCol, 2));
  paintCable(c, x);
}

bool MixerPanel::pointer(const PointerEvent& e, SkPoint p) {
  const SkRect wr = winRect();
  if (e.kind == PointerEvent::Down) {
    const SkRect b = bounds();
    const bool corner = p.x() > b.right() - 14 && p.y() > b.bottom() - 14;
    if (tabRect().contains(p.x(), p.y())) {  // the tab's empty part: move the window
      fMoving = true;
      fGrabX = wr.left() + p.x() - fX;
      fGrabY = wr.top() + p.y() - fY;
      invalidate();
      return true;
    }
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
// the add-effect grid: effects by category as tiles (short name over the full name)
class FxTile : public View {
 public:
  FxTile(const FxInfo* f, std::function<void()> run) : fF(f), fRun(std::move(run)) { cursor = Cursor::Point; width(104).height(38); tip = f->name; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& th = x.th;
    SkRRect rr = SkRRect::MakeRectXY(bounds().makeInset(1, 1), 4, 4);
    c->drawRRect(rr, fillP(hovered() ? th.btnTopHi : mix(th.btnTop, th.btnBot, 0.5f)));
    c->drawRRect(rr, strokeP(th.btnEdge));
    drawTxt(c, x, fF->shortName, 8, 16, 11, th.ink, 90, false, false, true);
    drawTxt(c, x, fF->name, 8, 30, 9, th.mut, 90);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Up && fRun) { auto r = fRun; r(); }
    return true;
  }
  void hoverChanged() override { invalidate(); }

 private:
  const FxInfo* fF;
  std::function<void()> fRun;
};
}  // namespace

void MixerPanel::openAddEffect(int track, SkPoint at) {
  if (!window() || !song()) return;
  auto panel = std::make_unique<Box>(Box::Panel, 6, true);
  View* P = panel.get();
  P->padding(10).gap(4).width(560);
  std::string who = track < 0 ? "Master" : song()->tracks[track].name;
  P->add<Label>("Add effect to " + who, 2, Label::Ink, 700);
  for (auto& [cat, types] : fxCategories()) {
    P->add<Label>(cat, 1, Label::Mut, 600);
    View* row = P->add<View>();
    row->row().wrap().gap(4);
    for (const std::string& t : types) {
      const FxInfo* f = fxInfo(t);
      if (!f || (track < 0 && t == "sdly")) continue;  // the Master has no other tracks to be early or late against
      row->add<FxTile>(f, [this, track, f] {
        song()->addFx(track, f->type, f->defaults);
        commit(true);
        if (window() && lastLayer) window()->closeLayer(lastLayer);
        lastLayer = nullptr;
      });
    }
  }
  if (browsePlugins && dev::Catalog::plugins(false)) {
    P->add<Label>("VST3 plug-ins", 1, Label::Mut, 600);
    P->add<Button>("Choose one of " + std::to_string(dev::Catalog::plugins(false)) + "\xE2\x80\xA6", [this, track] {
      if (window() && lastLayer) window()->closeLayer(lastLayer);
      lastLayer = nullptr;
      browsePlugins(track);
    })->alignSelf(0);
  }
  lastLayer = window()->openLayer(std::move(panel), at, false, true);
}

}  // namespace fn::ui
