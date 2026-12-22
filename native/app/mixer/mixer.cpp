// Fortuan Native (task NUI stage 8): the Mixer (see mixer.h).
#include "mixer/mixer.h"
#include "devices/catalog.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "core/ui/materials.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "yoga/Yoga.h"

namespace fn::ui {

// ============================================================================================ the effect tables

namespace {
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
  float w = f.measureText(t.data(), t.size(), SkTextEncoding::kUTF8);
  if (w > maxW) {
    while (!t.empty() && w > maxW) {
      do t.pop_back(); while (!t.empty() && ((unsigned char)t.back() & 0xC0) == 0x80);  // whole UTF-8 characters
      std::string e = t + "…";
      w = f.measureText(e.data(), e.size(), SkTextEncoding::kUTF8);
    }
    t += "…";
  }
  if (centre) px -= w / 2;
  c->drawSimpleText(t.data(), t.size(), SkTextEncoding::kUTF8, px, py, f, fillP(col));
}

void placeAt(View* v, const SkRect& r) {
  YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(v->node(), YGEdgeLeft, r.left());
  YGNodeStyleSetPosition(v->node(), YGEdgeTop, r.top());
  v->width(std::max(0.f, r.width())).height(std::max(0.f, r.height()));
}

constexpr float kStripTop = 20;  // room above the strips for the group frames' names
constexpr float kTabH = 24, kRadius = 8, kEdge = 5;  // the floating Mixer's tab height, corner radius, edge padding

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
    const SkVector rad[4] = {{0, 0}, {kRadius, kRadius}, {0, 0}, {kRadius, kRadius}};  // TL TR BR BL
    rr.setRectRadii(b, rad);
    c->drawRRect(rr, fillP(mix(th.panel2, SK_ColorBLACK, 0.55f)));
    SkPaint e = strokeP(th.line);
    c->drawLine(b.left() + 0.5f, b.top(), b.left() + 0.5f, b.bottom() - kRadius, e);
    c->drawLine(b.left() + kRadius, b.bottom() - 0.5f, b.right(), b.bottom() - 0.5f, e);
    // grip dots left of the name: the part to drag
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 2; ++j) c->drawCircle(b.left() + 8 + j * 3.5f, b.centerY() - 3.5f + i * 3.5f, 0.9f, fillP(th.mut));
  }
};

float levelPos(float v) {  // linear peak -> meter position (-60 dB .. +6 dB)
  if (v <= 1e-6f) return 0;
  return std::clamp((20 * std::log10(v) + 60) / 66, 0.f, 1.f);
}

// the strips area: a row that scrolls sideways (wheel or trackpad), the Master stays outside it. Behind the strips it
// draws the web Mixer's group frames: one rounded frame in the group's colour around a top-level group and its members,
// the group's name on its top edge.
class StripsArea : public View {
 public:
  explicit StripsArea(MixerPanel* p) : fP(p) { row(); grow(); clips = true; scrolls = 1; outset = 0; }
  bool hitSelf(SkPoint) const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint) override {
    float d = std::fabs(e.dx) > std::fabs(e.dy) ? e.dx : e.dy;
    float content = children().empty() ? 0 : children().back()->frame().right() + 8;
    float minX = std::min(0.f, frame().width() - content);
    float nx = std::clamp(scrollOff.x() + d, minX, 0.f);
    if (nx != scrollOff.x()) { scrollOff.fX = nx; invalidate(); }
    return true;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    c->drawRect(bounds(), fillP(mix(x.th.panel, SK_ColorBLACK, 0.85f)));
    song::Song* S = fP->song();
    const auto& st = fP->strips();
    if (!S || st.empty()) return;
    c->save();
    c->translate(scrollOff.x(), scrollOff.y());
    const SkRect vis = bounds().makeOffset(-scrollOff.x(), -scrollOff.y());
    for (size_t i = 0; i < st.size(); ++i) {
      int ti = st[i]->track();
      if (ti < 0 || ti >= (int)S->tracks.size()) continue;
      const song::Track& g = S->tracks[ti];
      if (g.kind != "group" || g.depth != 0) continue;
      size_t j = i;
      while (j + 1 < st.size() && st[j + 1]->track() < (int)S->tracks.size() && S->tracks[st[j + 1]->track()].depth > 0) ++j;
      SkRect r = SkRect::MakeLTRB(st[i]->frame().left() - 4, st[i]->frame().top() - 17, st[j]->frame().right() + 4, st[j]->frame().bottom() + 4);
      if (!SkRect::Intersects(r, vis)) { i = j; continue; }
      SkRRect rr = SkRRect::MakeRectXY(r, 8, 8);
      c->drawRRect(rr, fillP(withAlpha(g.color, 0.07f)));
      c->drawRRect(rr.makeOffset(0, 0), strokeP(withAlpha(g.color, 0.55f), 1.2f));
      // the name on the top edge, a thin line after it (the web's bracket)
      const float ty = r.top() + 11.5f, tx = r.left() + 10;
      drawTxt(c, x, g.name, tx, ty, 10.5f, g.color, r.width() - 24, false, false, true);
      SkFont f = x.text.ui();
      f.setSize(10.5f);
      f.setEmbolden(true);
      float w = std::min(r.width() - 24, f.measureText(g.name.data(), g.name.size(), SkTextEncoding::kUTF8));
      if (tx + w + 8 < r.right() - 10)
        c->drawLine(tx + w + 6, r.top() + 7.5f, r.right() - 10, r.top() + 7.5f, strokeP(withAlpha(g.color, 0.4f), 1));
      i = j;
    }
    c->restore();
  }

 private:
  MixerPanel* fP;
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
  fHist = add<HistoryView>(HistoryView::Wave, 60, 30);
  paintsOverMeters = true;  // task NPF: the fader cap and the pan line stay on top of the levels
}

const song::Track* MixerStrip::trk() const {
  song::Song* s = fP->song();
  return s && fTrack >= 0 && fTrack < (int)s->tracks.size() ? &s->tracks[fTrack] : nullptr;
}

double MixerStrip::gain() const {
  if (fLiveGain >= 0) return fLiveGain;
  if (master()) { song::Song* s = fP->song(); double db = s ? s->masterDb : 0; return db <= -60 ? 0 : std::pow(10, db / 20); }
  const song::Track* t = trk();
  return t ? t->vol : 0.8;
}

void MixerStrip::place(float h) {
  fH = h;
  fW = fLiveW > 0 ? fLiveW : fP->stripWidth(fTrack);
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
  fFxRows = fSendRows = fInstRow = 0;
  fFxArea = fSendArea = fOut = fPan = fMute = fSolo = fLoud = fPic = fValue = SkRect::MakeEmpty();
  fGuardR = fGuardRst = fFitR = fVcaR = fSnapR = fRouteR = SkRect::MakeEmpty();
  fShortMaster = master() && !o.meters && h < 200;
  // the bottom: M / S (tracks); the Master's tool buttons when it is tall enough (they are in Settings too)
  float bottom = h - 4;
  if (!master() && o.buttons) {
    const float bw = std::min(20.f, (W - 2 * pad - 4) / 2);
    fMute = SkRect::MakeLTRB(W / 2 - 2 - bw, h - 21, W / 2 - 2, h - 5);
    fSolo = SkRect::MakeLTRB(W / 2 + 2, h - 21, W / 2 + 2 + bw, h - 5);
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
  }
  if (o.meters) {  // Level meters view: the number under the meter
    fValue = SkRect::MakeLTRB(pad, bottom - 14, W - pad, bottom);
    bottom = fValue.top() - 2;
  } else if (!master() && o.pan) {  // the pan box under the fader (the web Mixer's)
    fPan = SkRect::MakeLTRB(pad + 2, bottom - 15, W - pad - 2, bottom);
    bottom = fPan.top() - 6;
  }
  if (master() && !fShortMaster && o.loudness) {  // loudness: LUFS (short term) and the true peak
    fLoud = SkRect::MakeLTRB(pad, y, W - pad, y + 15);
    y = fLoud.bottom() + 4;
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
    bool out = o.out && !master(), pic = !master() && o.picture;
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
    if (pic) { fPic = SkRect::MakeLTRB(pad, y, W - pad, y + 46); y += 52; showScope = true; }
    // the fader: dB scale on the left, a dark well with the levels inside it (behind the cap), centred
    const float well = master() ? 20 : 14, scale = 20, gw = scale + 4 + well;
    const float x0 = std::max(pad, (W - gw) / 2 - 3);
    fFader = SkRect::MakeLTRB(x0 + scale + 4, y + 4, x0 + scale + 4 + well, faderBot);
    placeAt(fMeter, fFader.makeInset(2, 2));
  }
  const int pic = fP->opts.pic;
  fScope->setHidden(!(showScope && pic == 0));
  fHist->setHidden(!showScope || pic == 0);
  if (showScope && pic == 0) placeAt(fScope, fPic.makeInset(2, 2));
  if (showScope && pic != 0) {
    fHist->setKind(pic == 1 ? HistoryView::Wave : pic == 2 ? HistoryView::Field : HistoryView::Spectrum);
    placeAt(fHist, fPic.makeInset(2, 2));
  }
  relayout();
  invalidate();
}

// row i of the inserts well (row 0 is the instrument chip when the track has one)
static SkRect wellRow(const SkRect& a, int i) { return SkRect::MakeXYWH(a.left() + 2, a.top() + 2 + i * 17, a.width() - 4, 16); }
SkRect MixerStrip::fxRect(int i) const { return wellRow(fFxArea, i + fInstRow); }
SkRect MixerStrip::sendRect(int i) const { return SkRect::MakeXYWH(fSendArea.left() + 2, fSendArea.top() + 2 + i * 14, fSendArea.width() - 4, 14); }
SkRect MixerStrip::gripRect() const { return master() ? SkRect::MakeEmpty() : SkRect::MakeLTRB(fW - 5, 0, fW, fH); }
SkRect MixerStrip::toolRect(Part p) const {
  switch (p) {
    case Guard: return fGuardR;
    case GuardReset: return fGuardRst;
    case Fit: return fFitR;
    case Vca: return fVcaR;
    case Snaps: return fSnapR;
    case Routing: return fRouteR;
    default: return SkRect::MakeEmpty();
  }
}

MixerStrip::Hit MixerStrip::hit(SkPoint p) const {
  auto in = [&](const SkRect& r) { return !r.isEmpty() && r.contains(p.x(), p.y()); };
  if (in(gripRect())) return {Grip, -1};
  if (in(fMute)) return {Mute, -1};
  if (in(fSolo)) return {Solo, -1};
  for (Part q : {Guard, GuardReset, Fit, Vca, Snaps, Routing})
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
  if (in(fPan)) return {Pan, -1};
  SkRect fz = fFader.makeOutset(14, 8);
  if (fP->opts.meters) fz = SkRect::MakeEmpty();
  if (in(fz)) return {Fader, -1};
  if (in(fName)) return {Name, -1};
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
  return f.measureText(s.data(), s.size(), SkTextEncoding::kUTF8);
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

void MixerStrip::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  song::Song* S = fP->song();
  const song::Track* t = trk();
  const SkRect b = bounds();
  // body: a dark rounded card with the page's paper grain, the track's colour as a line along its top (the web Mixer)
  const SkRRect card = SkRRect::MakeRectXY(b, 6, 6);
  SkColor col = t ? t->color : th.accent;
  c->drawRRect(card, fillP(mix(master() ? mix(th.strip, th.panel2, 0.6f) : th.strip, SK_ColorBLACK, 0.55f)));
  drawTexture(c, card, Texture::Paper, 0.16f);
  Lit lit(this, c, x);
  if (t && !fMute.isEmpty()) {
    if (t->mute) lit.lamp(fMute, th.warn);
    if (t->solo) lit.lamp(fSolo, th.onTop);
  }
  const bool guard = !fGuardR.isEmpty() && fP->guardOn();
  if (guard) lit.lamp(fGuardR, th.onTop);
  lit.ready();
  lit.halo(b);
  c->drawRRect(card, strokeP(0xff0c0d10));
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(3, 0, b.right() - 3, 2.2f), 1, 1), fillP(master() ? withAlpha(th.ink, 0.5f) : col));
  // header: group fold chip, number in the track's colour, name
  float nx = fName.left();
  const float base = fName.top() + 11.5f;
  if (t && t->kind == "group") {
    SkRect chip = SkRect::MakeXYWH(nx, fName.top() + 1, 13, 13);
    c->drawCircle(chip.centerX(), chip.centerY(), 6.5f, fillP(withAlpha(col, 0.28f)));
    tri(c, chip.centerX(), chip.centerY(), 3.2f, !t->fold, col);
    nx += 16;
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
    c->drawRRect(SkRRect::MakeRectXY(fFxArea, 4, 4), fillP(kWellBlack));
    c->drawRRect(SkRRect::MakeRectXY(fFxArea, 4, 4), strokeP(0xff1d1f25));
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
      c->drawRRect(SkRRect::MakeRectXY(r, 3, 3), fillP(0xff23252c));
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
    c->drawRRect(SkRRect::MakeRectXY(fSendArea, 4, 4), fillP(kWellBlack));
    std::vector<int> rets = returnsFor(S, fTrack);
    for (int i = 0; i < fSendRows && i < (int)rets.size(); ++i) {
      const song::Track& R = S->tracks[rets[i]];
      SkRect r = sendRect(i);
      double lv = (fDrag == Send && fDragIndex == i && fLiveSend >= 0) ? fLiveSend : sendLevel(*t, R.id);
      bool pre = sendPre(*t, R.id);
      float lw = std::min(26.f, r.width() * 0.32f);
      drawTxt(c, x, R.name, r.left() + 2, r.centerY() + 3.5f, 9, th.lab, lw);
      SkRect bar = SkRect::MakeLTRB(r.left() + lw + 4, r.centerY() - 2.5f, r.right() - 16, r.centerY() + 2.5f);
      c->drawRRect(SkRRect::MakeRectXY(bar, 2, 2), fillP(mix(th.line, SK_ColorBLACK, 0.5f)));
      SkRect fill = bar;
      fill.fRight = bar.left() + bar.width() * (float)std::clamp(lv, 0.0, 1.0);
      if (fill.width() > 0.5f) c->drawRRect(SkRRect::MakeRectXY(fill, 2, 2), fillP(R.color));
      SkRect pr = SkRect::MakeLTRB(r.right() - 13, r.top() + 2, r.right() - 1, r.bottom() - 2);
      c->drawRRect(SkRRect::MakeRectXY(pr, 2, 2), fillP(pre ? th.onTop : mix(th.line, SK_ColorBLACK, 0.3f)));
      drawTxt(c, x, "P", pr.centerX(), pr.centerY() + 3, 8, pre ? th.onAccent : th.mut, 99, true, false, true);
    }
  }
  // output: a drop-down with the target's colour dot
  if (!fOut.isEmpty()) {
    SkRRect rr = SkRRect::MakeRectXY(fOut, 4, 4);
    c->drawRRect(rr, fillP(0xff1e2026));
    c->drawRRect(rr, strokeP(0xff0d0e12));
    std::string to = "Master";
    SkColor dot = 0xffd8dae0;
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
    c->drawRRect(SkRRect::MakeRectXY(fPic, 3, 3), fillP(kWellBlack));
    lit.screen(fPic, 3);
  }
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
    drawTxt(c, x, tp, fLoud.right() - 1 - w, fLoud.top() + 11, fs, tdb > -1 ? th.rec : th.lab, fLoud.width() / 2, false, true);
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
  }
faderPart:
  {
    if (fP->opts.meters) {
      c->drawRRect(SkRRect::MakeRectXY(fFader, 3, 3), fillP(kWellBlack));
    } else {
      // the fader's well (levels inside, behind the cap) and its dB scale
      const SkRect rail = fFader;
      c->drawRRect(SkRRect::MakeRectXY(rail, 2, 2), fillP(kWellBlack));
      c->drawRRect(SkRRect::MakeRectXY(rail, 2, 2), strokeP(0xff1d1f25));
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
    // pan box
    if (!fPan.isEmpty()) {
      c->drawRRect(SkRRect::MakeRectXY(fPan, 3, 3), fillP(kWellBlack));
      lit.screen(fPan, 3);
    }
    // M / S
    if (t && !fMute.isEmpty()) {
      flatBtn(lit, c, x, fMute, "M", t->mute, th.warn, SK_ColorBLACK);
      flatBtn(lit, c, x, fSolo, "S", t->solo, th.onTop, SK_ColorWHITE);
    }
  }
}

SkRect MixerStrip::capRect() const {
  if (fP->opts.meters) return SkRect::MakeEmpty();
  float yy = fFader.bottom() - faderPos(gain()) * fFader.height();
  return SkRect::MakeLTRB(fFader.left() - 4, yy - 2.5f, fFader.right() + 3, yy + 2.5f);
}

void MixerStrip::paintOver(SkCanvas* c, const Ctx& x) {
  if (fP->focused(fTrack)) c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(1, 1), 6, 6), strokeP(x.th.accent, 2));
  const Theme& th = x.th;
  // fader cap: the web Mixer's white bar across the well with a pointer on its right (over the levels)
  if (!fP->opts.meters) {
    SkRect cap = capRect();
    float yy = cap.centerY();
    SkColor ink = fDrag == Fader ? th.accent : 0xfff1f2f5;
    c->drawRRect(SkRRect::MakeRectXY(cap, 1, 1), fillP(ink));
    SkPath tri;
    tri.moveTo(cap.right() - 1, yy);
    tri.lineTo(cap.right() + 7, yy - 5);
    tri.lineTo(cap.right() + 7, yy + 5);
    tri.close();
    c->drawPath(tri, fillP(ink));
    if (fDrag == Fader) {  // the value while dragging, beside the cap
      std::string v = dbText(gain());
      drawTxt(c, x, v, std::min(cap.right() + 9, fW - 4 - txtW(x, v, 9, false, true)), yy - 7, 9, th.accent, 99, false, true);
    }
  }
  // pan: a white line in the pan box; the number while it moves
  if (!fPan.isEmpty()) {
    const song::Track* t = trk();
    double pan = fLivePan > -2 ? fLivePan : t ? t->pan : 0;
    float cx = fPan.centerX() + (float)pan * (fPan.width() / 2 - 4);
    c->drawLine(cx, fPan.top() + 3, cx, fPan.bottom() - 3, strokeP(fDrag == Pan ? th.accent : 0xffeef0f4, 2));
    if (fDrag == Pan) {
      char b[16];
      int pv = (int)std::lround(pan * 50);
      if (pv == 0) std::snprintf(b, sizeof b, "C");
      else std::snprintf(b, sizeof b, "%s%d", pv < 0 ? "L" : "R", std::abs(pv));
      drawTxt(c, x, b, cx < fPan.centerX() ? fPan.right() - 4 - txtW(x, b, 9, false, true) : fPan.left() + 4, fPan.centerY() + 3, 9, th.accent, 40, false, true);
    }
  }
  // width grip: shows on hover
  if (hovered() && !master()) c->drawRect(gripRect().makeInset(1, 0), fillP(withAlpha(th.accent, fDrag == Grip ? 0.7f : 0.25f)));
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
    fP->live("@master", "gain", db <= -60 ? 0 : std::pow(10, -6.0 / 20) * std::pow(10, gdb / 20));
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

void MixerStrip::fxMenu(int slot, SkPoint at) {
  song::Song* S = fP->song();
  const std::vector<song::Fx>& fx = master() ? S->masterFx : trk()->fx;
  if (slot < 0 || slot >= (int)fx.size()) return;
  const FxInfo* fi = fxInfo(fx[slot].type);
  int tr = fTrack, n = (int)fx.size();
  bool on = fx[slot].on;
  MixerPanel* P = fP;
  std::vector<MenuItem> items;
  MenuItem head;
  head.label = fi ? fi->name : fx[slot].type;
  head.disabled = true;
  items.push_back(head);
  items.push_back({"-"});
  MenuItem pw;
  pw.label = on ? "Turn off" : "Turn on";
  pw.run = [P, tr, slot, on] { P->song()->setFxOn(tr, slot, !on); P->commit(true); };
  items.push_back(pw);
  if (slot > 0) { MenuItem m; m.label = "Move up"; m.run = [P, tr, slot] { P->song()->moveFx(tr, slot, slot - 1); P->commit(true); }; items.push_back(m); }
  if (slot < n - 1) { MenuItem m; m.label = "Move down"; m.run = [P, tr, slot] { P->song()->moveFx(tr, slot, slot + 1); P->commit(true); }; items.push_back(m); }
  MenuItem add;
  add.label = "Add effect after…";
  add.run = [P, tr, at] { P->openAddEffect(tr, at); };
  items.push_back(add);
  items.push_back({"-"});
  MenuItem rm;
  rm.label = "Remove";
  rm.danger = true;
  rm.run = [P, tr, slot] { P->song()->removeFx(tr, slot); P->commit(true); };
  items.push_back(rm);
  fP->lastLayer = openMenu(*window(), items, at);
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
  bool sep = false;
  for (const song::Track& o : S->tracks) {
    if (o.id == t->id || (o.kind != "group" && o.kind != "return")) continue;
    if (!sep) { items.push_back({"-"}); sep = true; }
    item(o.name, o.id);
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
      else if (h.part == FxAdd) fP->openAddEffect(fTrack, at);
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
          fP->lastLayer = openMenu(*window(), {a, b}, at);
        }
      } else fP->openSettings(at);
      return true;
    }
    switch (h.part) {
      case Guard: fP->setGuard(!fP->guardOn()); return true;
      case GuardReset: fP->resetGuard(); return true;
      case Fit: if (fP->runCmd) fP->runCmd("mix.mfit"); return true;
      case Vca: fP->openVca(); return true;
      case Snaps: fP->openSnapshots(); return true;
      case Routing: fP->openRouting(); return true;
      case Mute: case Solo:
        fP->screen()->toggleTrack(fTrack, h.part == Mute ? "mute" : "solo");
        fP->valuesChanged();
        return true;
      case FxSlot: {
        SkRect r = fxRect(h.index);
        if (p.x() < r.left() + 10) {  // the power dot
          bool on = master() ? S->masterFx[h.index].on : trk()->fx[h.index].on;
          S->setFxOn(fTrack, h.index, !on);
          fP->commit(true);
        } else fxMenu(h.index, at);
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
        [[fallthrough]];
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
      fDrag = Pan; fGrab = p.x(); fStartV = (float)trk()->pan;
      return true;
    }
    if (fDrag == Send) { pointer({PointerEvent::Move, e.x, e.y, 0, 1, e.mods}, p); return true; }
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag != None) {
    switch (fDrag) {
      case Fader: {
        float pos = fStartV - (p.y() - fGrab) / std::max(1.f, fFader.height()) * (fine ? 0.1f : 1.f);
        setGain(faderGain(pos), false);
        break;
      }
      case Pan: setPan(fStartV + (p.x() - fGrab) / std::max(1.f, fPan.width() / 2) * (fine ? 0.1f : 1.f), false); break;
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
        break;
      }
      default: break;
    }
    return true;
  }
  if (e.kind == PointerEvent::Up && fDrag != None) {
    Part d = fDrag;
    fDrag = None;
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
  // over the fader or the pan screen with Alt: fine moves; otherwise the strips area scrolls
  if (!(e.mods & kAlt)) return false;
  Hit h = hit(p);
  if (h.part == Fader) { setGain(faderGain(faderPos(gain()) - e.dy * 0.002f), true); return true; }
  if (h.part == Pan && !master()) { setPan(trk()->pan + e.dy * 0.004, true); return true; }
  return false;
}

void MixerStrip::meter(const song::Meter& m) {
  fL = m.l;
  fR = m.r;
  if (std::fabs(m.corr - fCorr) > 0.01f && !fPan.isEmpty()) invalidate(fPan);
  fCorr = m.corr;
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
  if (!fHist->hidden()) {  // every meter line since the last look becomes one column: nothing skipped, no stepping
    if (m.cols.empty()) fHist->push(m.l, m.r, m.scope);
    else for (const song::Meter::Col& c : m.cols) fHist->push(c.l, c.r, c.scope);
  }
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
  height(fHeight);
  padding(0, kEdge);
  fBody = add<View>();
  fBody->row().grow();
  fArea = fBody->add<StripsArea>(this);
  add<View>()->height(8);  // the bottom border: drag it to resize
  // the tab last: it draws over the strips (task WLP4: VCA, Snapshots, Routing, Guard sit in the Master strip)
  fHeader = add<MixerTab>();
  fHeader->add<View>()->width(12);  // the grip dots
  fHeader->add<Label>("MIXER", 1, Label::Lab, 700);
  fMetersBtn = fHeader->add<Button>("Level meters", [this] { opts.meters = !opts.meters; optsChanged(); });
  fMetersBtn->tip = "Level meters view: big meters instead of faders";
  fSetBtn = fHeader->add<Button>("⚙", [this] { SkRect r = fSetBtn->winRect(); openSettings({r.left(), r.bottom() + 2}); });
  fSetBtn->tip = "Mixer settings: what the strips show, strip width, VCA, snapshots, routing, guard";
  fHeader->add<Button>("✕", [this] { open(false); })->tip = "Close the Mixer (Shift+M)";
  fHeader->tip = "Drag the tab to move the Mixer";
}

song::Song* MixerPanel::song() const { return fS->song(); }
song::Engine& MixerPanel::engine() { return fS->engine(); }

void MixerPanel::open(bool on) {
  setHidden(!on);
  engine().scopes(on);
  if (on) { rebuild(); fitArea(); }
  if (window()) window()->invalidateAll();
}

void MixerPanel::focusStrip(int track) {
  float x = 0, at = 0, w = 0;  // from the widths, because a Mixer that has just opened is not laid out yet
  for (MixerStrip* s : fStrips) {
    x += YGNodeStyleGetMargin(s->node(), YGEdgeLeft).value;
    if (s->track() == track) { at = x; w = s->stripW(); }
    x += s->stripW() + YGNodeStyleGetMargin(s->node(), YGEdgeRight).value;
  }
  if (w > 0) {
    const float room = std::max(50.f, fS->frame().width() - (fMaster ? fMaster->stripW() + 12 : 0));
    fArea->scrollOff.fX = std::clamp(room / 2 - at - w / 2, std::min(0.f, room - x - 8), 0.f);
  }
  fFocus = track;
  fFocusOn = true;
  fFocusEnd = now() + 1.6;
  wakeAt(fFocusEnd);
  invalidate();
}
void MixerPanel::wake(double t) {
  if (!fFocusOn) return;
  if (t < fFocusEnd - 0.01) { wakeAt(fFocusEnd); return; }
  fFocusOn = false;
  invalidate();
}

void MixerPanel::rebuild() {
  ++rebuilds;
  fArea->clearChildren();
  fStrips.clear();
  if (fMaster) { fBody->removeChild(fMaster); fMaster = nullptr; }
  song::Song* S = song();
  if (S)
    for (size_t i = 0; i < S->tracks.size(); ++i) {
      MixerStrip* m = fArea->add<MixerStrip>(this, (int)i);
      // room for the group frames: their name row on top, a gap at each end of a top-level group
      const song::Track& t = S->tracks[i];
      bool first = t.kind == "group" && t.depth == 0;
      bool last = t.depth > 0 && (i + 1 == S->tracks.size() || S->tracks[i + 1].depth == 0);
      if (t.kind == "group" && t.depth == 0 && (i + 1 == S->tracks.size() || S->tracks[i + 1].depth == 0)) last = true;
      YGNodeStyleSetMargin(m->node(), YGEdgeLeft, first ? 9 : 2);
      YGNodeStyleSetMargin(m->node(), YGEdgeRight, last ? 9 : 2);
      YGNodeStyleSetMargin(m->node(), YGEdgeTop, kStripTop);
      fStrips.push_back(m);
    }
  fMaster = fBody->add<MixerStrip>(this, -1);
  YGNodeStyleSetMargin(fMaster->node(), YGEdgeTop, kTabH + 4);  // under the tab
  YGNodeStyleSetMargin(fMaster->node(), YGEdgeLeft, 6);
  YGNodeStyleSetMargin(fMaster->node(), YGEdgeRight, 6);
  if (S) {  // the guard's turn-down as saved
    fm::Value g = S->value().get("hg").get("g");
    fGuardG = fGuardSaved = g.isNum() ? (float)std::min(0.0, g.num()) : 0.f;
  }
  placeAll();
}

void MixerPanel::songChanged() {
  if (hidden()) return;
  if (holdStrips) { valuesChanged(); return; }
  rebuild();
}

void MixerPanel::valuesChanged() {
  for (MixerStrip* s : fStrips) s->invalidate();
  if (fMaster) fMaster->invalidate();
}

void MixerPanel::placeAll() {
  float bodyH = std::max(40.f, fHeight - 8 - kStripTop - 6);
  // every strip shows the same number of inserts rows (at most 6), so the outputs, pictures and faders line up
  fWellRows = 2;
  if (song::Song* S = song())
    for (size_t i = 0; i < S->tracks.size(); ++i) {
      const song::Track& t = S->tracks[i];
      bool inst = t.kind != "group" && t.kind != "return" && S->trackValue((int)i).get("inst").get("preset").isStr();
      fWellRows = std::max(fWellRows, std::min(6, (int)t.fx.size() + (inst ? 1 : 0) + 1));
    }
  for (MixerStrip* s : fStrips) s->place(bodyH);
  if (fMaster) fMaster->place(std::max(40.f, bodyH - (kTabH + 4 - kStripTop)));
  fMetersBtn->setOn(opts.meters);
  if (fGuardBtn) fGuardBtn->setOn(guardOn());
  relayout();
  invalidate();
}

void MixerPanel::optsChanged() {
  if (opts.meters != fMetersBtn->on()) fMetersBtn->setOn(opts.meters);
  placeAll();
  if (onOpts) onOpts(opts);
}

void MixerPanel::setPanelHeight(float h) {
  float maxH = std::max(120.f, fS->frame().height() - fY - 6);
  fHeight = std::clamp(h, 110.f, maxH);
  height(fHeight);
  ++resizes;
  placeAll();
}

float MixerPanel::panelWidth() const {
  const float maxW = std::max(240.f, fS->frame().width() - fX - 10);
  return fW > 0 ? std::min(fW, maxW) : maxW;
}

void MixerPanel::setPanelWidth(float w) {
  const float maxW = std::max(240.f, fS->frame().width() - fX - 4);
  fW = std::clamp(w, 240.f, maxW);
  width(fW);
  ++resizes;
  relayout();
  invalidate();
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
  YGNodeStyleSetPosition(node(), YGEdgeLeft, fX);
  YGNodeStyleSetPosition(node(), YGEdgeTop, fY);
  height(fHeight);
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
  if (fW > 0) fX = std::min(fX, std::max(10.f, a.width() - fW - 10));
  clampPlace();
  setPanelHeight(fHeight);
}

bool MixerPanel::tick(double) {  // asked for by paint
  const SkRect a = fS->frame();
  if (!fMoving && !fResizing && !fResizingW && fFitFor != SkSize{a.width(), a.height()}) fitArea();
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

float MixerPanel::stripWidth(int track) const {
  if (track < 0) return opts.compact ? 64 : opts.masterW;  // the Master panel (its tools fit)
  if (opts.compact) return 56;
  song::Song* S = song();
  if (S && track < (int)S->tracks.size() && S->tracks[track].mxw > 0) return std::clamp(S->tracks[track].mxw, 56.f, 260.f);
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

bool MixerPanel::metersIdle() {
  guardStopped();
  bool any = false;
  auto fall = [&](MixerStrip* s) {
    if (!s || (s->fL <= 0 && s->fR <= 0)) return;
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

void MixerPanel::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  SkRect b = bounds();
  if (fFitFor != SkSize{fS->frame().width(), fS->frame().height()}) animate();  // placed on the next frame, never while drawing
  const SkRRect win = SkRRect::MakeRectXY(b, kRadius, kRadius);
  // a soft shadow (three flat rings, no blur: cheap on every partial frame) and the floating window's body
  for (int i = 1; i <= 3; ++i) {  // rings only: nothing is drawn twice under the body
    const float o = i * 2.5f - 1.25f;
    c->drawRRect(SkRRect::MakeRectXY(b.makeOutset(o, o), kRadius + o, kRadius + o), strokeP(withAlpha(SK_ColorBLACK, 0.34f - i * 0.09f), 2.5f));
  }
  c->drawRRect(win, fillP(mix(th.panel, SK_ColorBLACK, 0.85f)));
  // the bottom border: a handle in the middle (drag = height), the corner (drag = both)
  SkRect g = resizeGrip();
  const bool rs = fResizing || fResizingW;
  SkRect h = SkRect::MakeXYWH(b.centerX() - 22, g.centerY() - 1.5f, 44, 3);
  c->drawRRect(SkRRect::MakeRectXY(h, 1.5f, 1.5f), fillP(rs ? th.accent : th.mut));
  for (int i = 0; i < 3; ++i)  // corner grip: three short diagonals
    c->drawLine(b.right() - 4 - i * 4, b.bottom() - 2, b.right() - 2, b.bottom() - 4 - i * 4, strokeP(rs ? th.accent : th.mut, 1));
}

void MixerPanel::paintOver(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  // the window's edge over everything inside it (the strips area is square, the window round)
  const SkRRect win = SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), kRadius, kRadius);
  c->drawRRect(win, strokeP(fMoving ? th.accent : th.line, 1));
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

void MixerPanel::openSettings(SkPoint at) {
  auto chk = [this](const char* label, bool* v) {
    MenuItem m;
    m.label = label;
    m.check = true;
    m.checked = *v;
    m.run = [this, v] { *v = !*v; optsChanged(); };
    return m;
  };
  std::vector<MenuItem> items = {chk("Effects", &opts.fx), chk("Sends", &opts.sends), chk("Output", &opts.out), {"-"},
                                 chk("Level meters view", &opts.meters), chk("Compact", &opts.compact)};
  MenuItem w;
  w.label = "Strip width";
  for (auto [n, v] : std::vector<std::pair<const char*, float>>{{"Narrow", 64}, {"Normal", 84}, {"Wide", 120}}) {
    MenuItem m;
    m.label = n;
    m.check = true;
    m.checked = std::fabs(opts.stripW - v) < 0.5f;
    float vv = v;
    m.run = [this, vv] { opts.stripW = vv; optsChanged(); };
    w.kids.push_back(m);
  }
  items.push_back(w);
  MenuItem pc;
  pc.label = "Picture in the pan screen";
  int k = 0;
  for (const char* n : {"Stereo dots", "Wave (scrolling)", "Stereo field (scrolling)", "Spectrogram (scrolling)"}) {
    MenuItem m;
    m.label = n;
    m.check = true;
    m.checked = opts.pic == k;
    m.run = [this, k] { opts.pic = k; optsChanged(); };
    pc.kids.push_back(m);
    ++k;
  }
  items.push_back(pc);
  items.push_back({"-"});
  MenuItem vca; vca.label = "VCA faders…"; vca.run = [this] { openVca(); }; items.push_back(vca);
  MenuItem sn; sn.label = "Snapshots…"; sn.run = [this] { openSnapshots(); }; items.push_back(sn);
  MenuItem ro; ro.label = "Routing map…"; ro.run = [this] { openRouting(); }; items.push_back(ro);
  MenuItem gd; gd.label = "Headroom guard"; gd.check = true; gd.checked = guardOn(); gd.run = [this] { setGuard(!guardOn()); };
  items.push_back(gd);
  if (runCmd) { MenuItem ft; ft.label = "Fit to headroom…"; ft.run = [this] { runCmd("mix.mfit"); }; items.push_back(ft); }
  items.push_back({"-"});
  MenuItem rs;
  rs.label = "Reset strip widths";
  rs.run = [this] {
    song::Song* S = song();
    if (!S) return;
    for (size_t i = 0; i < S->tracks.size(); ++i)
      if (S->tracks[i].mxw > 0) S->setMixerWidth((int)i, 0);
    commit(false);
  };
  items.push_back(rs);
  lastLayer = openMenu(*window(), items, at);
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
      if (!f) continue;
      row->add<FxTile>(f, [this, track, f] {
        song()->addFx(track, f->type, f->defaults);
        commit(true);
        if (window() && lastLayer) window()->closeLayer(lastLayer);
        lastLayer = nullptr;
      });
    }
  }
  lastLayer = window()->openLayer(std::move(panel), at, false, true);
}

}  // namespace fn::ui
