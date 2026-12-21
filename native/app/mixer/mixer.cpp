// Fortuan Native (task NUI stage 8): the Mixer (see mixer.h).
#include "mixer/mixer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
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

float levelPos(float v) {  // linear peak -> meter position (-60 dB .. +6 dB)
  if (v <= 1e-6f) return 0;
  return std::clamp((20 * std::log10(v) + 60) / 66, 0.f, 1.f);
}

// the strips area: a row that scrolls sideways (wheel or trackpad), the Master stays outside it
class StripsArea : public View {
 public:
  StripsArea() { row(); grow(); clips = true; outset = 0; }
  bool hitSelf(SkPoint) const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint) override {
    float d = std::fabs(e.dx) > std::fabs(e.dy) ? e.dx : e.dy;
    float content = 0;
    for (auto& k : children()) content += k->frame().width();
    float minX = std::min(0.f, frame().width() - content);
    float nx = std::clamp(scrollOff.x() + d, minX, 0.f);
    if (nx != scrollOff.x()) { scrollOff.fX = nx; invalidate(); }
    return true;
  }
  void paint(SkCanvas* c, const Ctx& x) override { c->drawRect(bounds(), fillP(mix(x.th.panel, SK_ColorBLACK, 0.85f))); }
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
    std::vector<std::string> ts(c.types.begin(), c.types.end());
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
  const float W = fW, pad = 4;
  song::Song* S = fP->song();
  fName = SkRect::MakeLTRB(pad, 5, W - pad, 22);
  float y = 26;
  fFxRows = fSendRows = 0;
  fFxArea = fSendArea = fOut = fPan = fMute = fSolo = fLoud = SkRect::MakeEmpty();
  fShortMaster = master() && !o.meters && h < 200;
  const float bottom = master() ? 0 : 22;  // M / S row
  fValue = SkRect::MakeLTRB(pad, h - bottom - 16, W - pad, h - bottom - 2);
  if (!master()) {
    fMute = SkRect::MakeLTRB(pad, h - 20, W / 2 - 1, h - 4);
    fSolo = SkRect::MakeLTRB(W / 2 + 1, h - 20, W - pad, h - 4);
  }
  float faderTop = y, faderBot = fValue.top() - 4;
  bool showScope = false;
  if (fShortMaster) {
    // Ilja's rule: a short Mixer shows the Master as one fader with its levels inside the fader's track
    float cx = W / 2;
    fFader = SkRect::MakeLTRB(cx - 8, faderTop + 2, cx + 8, faderBot);
    placeAt(fMeter, fFader.makeInset(2, 2));
  } else if (o.meters) {
    fFader = SkRect::MakeLTRB(pad + 2, faderTop + 2, W - pad - 2, faderBot);
    placeAt(fMeter, fFader.makeInset(3, 3));
  } else {
    int nfx = master() ? (S ? (int)S->masterFx.size() : 0) : (trk() ? (int)trk()->fx.size() : 0);
    int nret = 0;
    if (!master() && S && trk() && trk()->kind != "return")
      for (const song::Track& t : S->tracks) if (t.kind == "return" && &t != trk()) ++nret;
    int fxRows = o.fx ? std::min(nfx + 1, 8) : 0, sendRows = o.sends ? nret : 0;
    bool out = o.out && !master(), pan = true;
    auto need = [&] { return (fxRows ? fxRows * 15 + 8 : 0) + (sendRows ? sendRows * 14 + 8 : 0) + (out ? 22 : 0) + (pan ? 40 : 0); };
    const float avail = faderBot - faderTop, minFader = 84;
    while (need() > avail - minFader) {  // short: sends go first, then effects, the output, the pan screen
      if (sendRows) --sendRows;
      else if (fxRows > 1) --fxRows;
      else if (fxRows) fxRows = 0;
      else if (out) out = false;
      else if (pan) pan = false;
      else break;
    }
    fFxRows = fxRows;
    fSendRows = sendRows;
    if (fxRows) { fFxArea = SkRect::MakeLTRB(pad, y, W - pad, y + fxRows * 15 + 4); y = fFxArea.bottom() + 4; }
    if (sendRows) { fSendArea = SkRect::MakeLTRB(pad, y, W - pad, y + sendRows * 14 + 4); y = fSendArea.bottom() + 4; }
    if (out) { fOut = SkRect::MakeLTRB(pad, y, W - pad, y + 18); y += 22; }
    if (pan && master()) { fLoud = SkRect::MakeLTRB(pad, y, W - pad, y + 36); y += 40; }  // loudness and true peak
    else if (pan) { fPan = SkRect::MakeLTRB(pad, y, W - pad, y + 36); y += 40; showScope = true; }
    // fader and meter side by side, centred
    float gw = 26 + 6 + 12, x0 = std::max(pad, (W - gw) / 2);
    fFader = SkRect::MakeLTRB(x0 + 10, y + 6, x0 + 16, faderBot - 6);
    placeAt(fMeter, SkRect::MakeLTRB(x0 + 32, y + 2, x0 + 44, faderBot - 2));
  }
  const int pic = fP->opts.pic;
  fScope->setHidden(!(showScope && pic == 0));
  fHist->setHidden(!showScope || pic == 0);
  if (showScope && pic == 0) placeAt(fScope, fPan.makeInset(2, 2));
  if (showScope && pic != 0) {
    fHist->setKind(pic == 1 ? HistoryView::Wave : pic == 2 ? HistoryView::Field : HistoryView::Spectrum);
    placeAt(fHist, fPan.makeInset(2, 2));
  }
  relayout();
  invalidate();
}

SkRect MixerStrip::fxRect(int i) const { return SkRect::MakeXYWH(fFxArea.left() + 2, fFxArea.top() + 2 + i * 15, fFxArea.width() - 4, 15); }
SkRect MixerStrip::sendRect(int i) const { return SkRect::MakeXYWH(fSendArea.left() + 2, fSendArea.top() + 2 + i * 14, fSendArea.width() - 4, 14); }
SkRect MixerStrip::gripRect() const { return master() ? SkRect::MakeEmpty() : SkRect::MakeLTRB(fW - 5, 0, fW, fH); }

MixerStrip::Hit MixerStrip::hit(SkPoint p) const {
  auto in = [&](const SkRect& r) { return r.contains(p.x(), p.y()); };
  if (in(gripRect())) return {Grip, -1};
  if (in(fMute)) return {Mute, -1};
  if (in(fSolo)) return {Solo, -1};
  if (fFxRows && in(fFxArea)) {
    int i = int((p.y() - fFxArea.top() - 2) / 15);
    int n = master() ? (int)fP->song()->masterFx.size() : (int)trk()->fx.size();
    if (i >= std::min(n, fFxRows - 1) || i < 0) return {FxAdd, -1};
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
}  // namespace

void MixerStrip::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  song::Song* S = fP->song();
  const song::Track* t = trk();
  const SkRect b = bounds();
  // body: the lit, textured channel (the page's paper at .16)
  SkColor base = master() ? mix(th.strip, th.panel2, 0.6f) : th.strip;
  c->drawRect(b, fillP(base));
  drawTexture(c, SkRRect::MakeRect(b), Texture::Paper, 0.16f);
  c->drawRect(SkRect::MakeLTRB(b.right() - 1, 0, b.right(), b.bottom()), fillP(th.line));
  // top: track colour; a group's members carry the group's colour under it (the bridge), a group has a folder tab
  SkColor col = t ? t->color : th.accent;
  c->drawRect(SkRect::MakeLTRB(0, 0, b.right() - 1, 3), fillP(col));
  if (t && S && !t->grp.empty()) {
    int g = S->trackIndex(t->grp);
    if (g >= 0) c->drawRect(SkRect::MakeLTRB(0, 3, b.right(), 5), fillP(withAlpha(S->tracks[g].color, 0.8f)));
  }
  if (t && t->kind == "group") {
    SkRRect tab = SkRRect::MakeRectXY(SkRect::MakeLTRB(fName.left(), 6, fName.left() + 10, 13), 1.5f, 1.5f);
    c->drawRRect(tab, fillP(col));
  }
  // name
  std::string name = master() ? "Master" : t ? t->name : "?";
  float nx = fName.left() + (t && t->kind == "group" ? 13 : 0);
  drawTxt(c, x, name, nx, fName.top() + 12, 11, th.ink, fName.right() - nx, false, false, true);
  if (t && !t->vca.empty()) {  // on a VCA: a small amber V at the end of the name row
    c->drawCircle(fName.right() - 5, fName.centerY() - 1, 5, fillP(withAlpha(th.warn, 0.85f)));
    drawTxt(c, x, "V", fName.right() - 5, fName.centerY() + 2.5f, 8, SK_ColorBLACK, 99, true, false, true);
  }
  if (fShortMaster || fP->opts.meters) goto faderPart;
  // effects: a small lit screen with one row per slot (power dot + short name), "+" to add
  if (fFxRows) {
    drawWell(c, th, SkRRect::MakeRectXY(fFxArea, 3, 3), mix(th.display, SK_ColorBLACK, 0.5f));
    const std::vector<song::Fx>& fx = master() ? S->masterFx : t->fx;
    int shown = std::min((int)fx.size(), fFxRows - 1);
    for (int i = 0; i < shown; ++i) {
      SkRect r = fxRect(i);
      bool on = fx[i].on;
      c->drawCircle(r.left() + 5, r.centerY(), 2.6f, fillP(on ? th.ok : th.dis));
      drawTxt(c, x, fxShortName(fx[i].type), r.left() + 11, r.centerY() + 3.5f, 10, on ? th.ink : th.mut, r.width() - 12);
    }
    if (shown < fFxRows) {
      SkRect r = fxRect(shown);
      drawTxt(c, x, (int)fx.size() > shown ? "+" + std::to_string(fx.size() - shown) + " more" : "+ Add", r.left() + 3, r.centerY() + 3.5f, 10, th.mut, r.width() - 4);
    }
  }
  // sends: return name, level bar, pre/post switch
  if (fSendRows) {
    drawWell(c, th, SkRRect::MakeRectXY(fSendArea, 3, 3), mix(th.display, SK_ColorBLACK, 0.5f));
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
  // output
  if (!fOut.isEmpty()) {
    c->drawRRect(SkRRect::MakeRectXY(fOut, 3, 3), fillP(mix(th.btnTop, th.btnBot, 0.5f)));
    c->drawRRect(SkRRect::MakeRectXY(fOut, 3, 3), strokeP(th.btnEdge));
    std::string to = "Master";
    if (t && !t->out.empty() && t->out != "master") { int i = S->trackIndex(t->out); if (i >= 0) to = S->tracks[i].name; }
    else if (t && t->out.empty() && !t->grp.empty()) { int i = S->trackIndex(t->grp); if (i >= 0) to = S->tracks[i].name; }
    drawTxt(c, x, "→ " + to, fOut.left() + 4, fOut.centerY() + 3.5f, 10, th.btnInk, fOut.width() - 8);
  }
  // pan screen (the stereo picture is the child scope; the pan line is drawn over it)
  if (!fPan.isEmpty()) drawWell(c, th, SkRRect::MakeRectXY(fPan, 3, 3), mix(th.display, SK_ColorBLACK, 0.6f));
  if (!fLoud.isEmpty()) {  // the Master's loudness screen: momentary, short-term, true peak; the guard's turn-down
    drawWell(c, th, SkRRect::MakeRectXY(fLoud, 3, 3), mix(th.display, SK_ColorBLACK, 0.6f));
    char a[32], b2[32], tp[32];
    auto lu = [](float v, char* o, const char* k) { if (v <= -69) std::snprintf(o, 32, "%s  --", k); else std::snprintf(o, 32, "%s %5.1f", k, v); };
    lu(fLufsM, a, "M");
    lu(fLufsS, b2, "S");
    float tdb = fTp > 1e-6f ? 20 * std::log10(fTp) : -99;
    std::snprintf(tp, sizeof tp, tdb < -90 ? "TP  --" : "TP %4.1f", tdb);
    drawTxt(c, x, a, fLoud.left() + 4, fLoud.top() + 11, 9, th.lab, fLoud.width() / 2, false, true);
    drawTxt(c, x, b2, fLoud.left() + 4, fLoud.top() + 22, 9, th.lab, fLoud.width() / 2, false, true);
    drawTxt(c, x, tp, fLoud.left() + 4, fLoud.top() + 33, 9, tdb > -1 ? th.rec : th.lab, fLoud.width(), false, true);
    if (fP->guardOn()) {
      char g[24];
      std::snprintf(g, sizeof g, "G%+.1f", fP->guardDb());
      drawTxt(c, x, g, fLoud.right() - 4 - 30, fLoud.top() + 11, 9, th.accent, 34, false, true);
    }
  }
faderPart:
  {
    // fader track with dB ticks; meter well beside it (or around it: short Master, Level meters view)
    if (fP->opts.meters) {
      drawWell(c, th, SkRRect::MakeRectXY(fFader, 3, 3), mix(th.display, SK_ColorBLACK, 0.6f));
    } else {
      SkRect rail = fFader;
      drawWell(c, th, SkRRect::MakeRectXY(rail.makeOutset(fShortMaster ? 1 : 0, 0), 3, 3), mix(th.display, SK_ColorBLACK, 0.55f));
      if (!fShortMaster) {
        SkRect mw = fMeter->frame().makeOutset(2, 2);
        drawWell(c, th, SkRRect::MakeRectXY(mw, 2, 2), mix(th.display, SK_ColorBLACK, 0.6f));
      }
      for (double db : {6.0, 0.0, -6.0, -12.0, -24.0, -48.0}) {
        float p = faderPos(std::pow(10, db / 20));
        float yy = rail.bottom() - p * rail.height();
        float x0 = rail.left() - (db == 0 ? 7 : 4);
        c->drawLine(x0, yy, rail.left() - 1, yy, strokeP(db == 0 ? th.lab : th.mut, 1));
      }
    }
    // value
    double g = gain();
    std::string v = fP->opts.meters ? dbText(std::max(fL, fR)) : dbText(g);
    drawTxt(c, x, v, fValue.centerX(), fValue.top() + 11, 10, fDrag == Fader ? th.accent : th.lab, fValue.width(), true, true);
    // M / S
    if (t) {
      bool m = t->mute, so = t->solo;
      c->drawRRect(SkRRect::MakeRectXY(fMute, 3, 3), fillP(m ? th.warn : mix(th.btnTop, th.btnBot, 0.5f)));
      c->drawRRect(SkRRect::MakeRectXY(fSolo, 3, 3), fillP(so ? th.onTop : mix(th.btnTop, th.btnBot, 0.5f)));
      drawTxt(c, x, "M", fMute.centerX(), fMute.centerY() + 4, 10, m ? SK_ColorBLACK : th.btnInk, 99, true, false, true);
      drawTxt(c, x, "S", fSolo.centerX(), fSolo.centerY() + 4, 10, so ? SK_ColorWHITE : th.btnInk, 99, true, false, true);
    }
  }
}

SkRect MixerStrip::capRect() const {
  if (fP->opts.meters) return SkRect::MakeEmpty();
  float yy = fFader.bottom() - faderPos(gain()) * fFader.height();
  float hw = fShortMaster ? 14 : 11;
  return SkRect::MakeLTRB(fFader.centerX() - hw, yy - 5, fFader.centerX() + hw, yy + 5);
}

void MixerStrip::paintOver(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  // fader cap (over the meters' wells; in the short Master it is wider than the track so the levels show around it)
  if (!fP->opts.meters) {
    SkRect cap = capRect();
    float yy = cap.centerY();
    c->drawRRect(SkRRect::MakeRectXY(cap, 2.5f, 2.5f), fillP(fDrag == Fader ? th.btnTopHi : th.btnTop));
    c->drawRRect(SkRRect::MakeRectXY(cap, 2.5f, 2.5f), strokeP(th.btnEdge));
    c->drawLine(cap.left() + 3, yy, cap.right() - 3, yy, strokeP(th.ink, 1.2f));
  }
  // pan line and number
  if (!fPan.isEmpty()) {
    const song::Track* t = trk();
    double pan = fLivePan > -2 ? fLivePan : t ? t->pan : 0;
    float cx = fPan.centerX() + (float)pan * (fPan.width() / 2 - 4);
    c->drawLine(cx, fPan.top() + 3, cx, fPan.bottom() - 3, strokeP(withAlpha(th.accent, 0.9f), 1.5f));
    char b[16];
    int pv = (int)std::lround(pan * 50);
    if (pv == 0) std::snprintf(b, sizeof b, "C");
    else std::snprintf(b, sizeof b, "%s%d", pv < 0 ? "L" : "R", std::abs(pv));
    drawTxt(c, x, b, fPan.left() + 4, fPan.top() + 11, 9, th.lab, 40, false, true);
  }
  // width grip: shows on hover
  if (hovered() && !master()) c->drawRect(gripRect().makeInset(1, 0), fillP(withAlpha(th.accent, fDrag == Grip ? 0.7f : 0.25f)));
}

bool MixerStrip::touch(const char* k, double v, bool commit) {
  ArrangeScreen* A = fP->screen();
  song::Song* S = fP->song();
  if (!A || !S || master()) return false;
  const bool on = (A->playing() && A->autoRec != ArrangeScreen::AutoRec::Off) || S->pauto.count("t:" + trk()->id + ":" + k);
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
    if (touch("vol", std::min(g, 1.0), commit)) { fLiveGain = commit ? -1 : g; invalidate(); return; }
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
          fP->live(S->tracks[rets[fDragIndex]].id, "send", fLiveSend, trk()->id);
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
      bool had = sendLevel(*trk(), rid) > 0;
      S->setSend(fTrack, rid, fLiveSend);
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
  coversMeters = true;  // task NPF: the track header meters under the Mixer stay under it
  outset = 0;
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(node(), YGEdgeLeft, 0);
  YGNodeStyleSetPosition(node(), YGEdgeRight, 0);
  YGNodeStyleSetPosition(node(), YGEdgeTop, 74);  // under the top bar and the overview
  height(fHeight);
  fHeader = add<View>();
  fHeader->row().alignItems(1).padding(3, 8).gap(6).height(28);
  fHeader->add<Label>("Mixer", 2, Label::Ink, 700);
  fHeader->add<View>()->grow();
  fMetersBtn = fHeader->add<Button>("Level meters", [this] { opts.meters = !opts.meters; optsChanged(); });
  fMetersBtn->tip = "Level meters view: big meters instead of faders";
  fHeader->add<Button>("VCA", [this] { openVca(); })->tip = "VCA faders: move several tracks together";
  fHeader->add<Button>("Snapshots", [this] { openSnapshots(); })->tip = "Keep the mix under a name and flip back";
  fHeader->add<Button>("Routing", [this] { openRouting(); })->tip = "Every output and send at once";
  fGuardBtn = fHeader->add<Button>("Guard", [this] { setGuard(!guardOn()); });
  fGuardBtn->tip = "Headroom guard: turns the master down slowly when the mix gets close to the red";
  fSetBtn = fHeader->add<Button>("Settings", [this] { SkRect r = fSetBtn->winRect(); openSettings({r.left(), r.bottom() + 2}); });
  fSetBtn->tip = "What the strips show, strip width";
  fHeader->add<Button>("✕", [this] { open(false); })->tip = "Close the Mixer (X)";
  fBody = add<View>();
  fBody->row().grow();
  fArea = fBody->add<StripsArea>();
  fBody->add<Box>(Box::Line)->width(2);
  add<View>()->height(8);  // the bottom border: drag it to resize
}

song::Song* MixerPanel::song() const { return fS->song(); }
song::Engine& MixerPanel::engine() { return fS->engine(); }

void MixerPanel::open(bool on) {
  setHidden(!on);
  engine().scopes(on);
  if (on) { rebuild(); setPanelHeight(fHeight); }
  if (window()) window()->invalidateAll();
}

void MixerPanel::rebuild() {
  ++rebuilds;
  fArea->clearChildren();
  fStrips.clear();
  if (fMaster) { fBody->removeChild(fMaster); fMaster = nullptr; }
  song::Song* S = song();
  if (S)
    for (size_t i = 0; i < S->tracks.size(); ++i) fStrips.push_back(fArea->add<MixerStrip>(this, (int)i));
  fMaster = fBody->add<MixerStrip>(this, -1);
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
  float bodyH = std::max(40.f, fHeight - 28 - 8);
  for (MixerStrip* s : fStrips) s->place(bodyH);
  if (fMaster) fMaster->place(bodyH);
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
  float maxH = std::max(120.f, fS->frame().height() - 74 - 6);
  fHeight = std::clamp(h, 110.f, maxH);
  height(fHeight);
  ++resizes;
  placeAll();
}

SkRect MixerPanel::resizeGrip() const { SkRect b = bounds(); return SkRect::MakeLTRB(0, b.bottom() - 8, b.right(), b.bottom()); }

float MixerPanel::stripWidth(int track) const {
  if (track < 0) return opts.compact ? 64 : std::max(72.f, opts.stripW);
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
  c->drawRect(b, fillP(th.panel));
  c->drawRect(SkRect::MakeLTRB(0, 0, b.right(), 1), fillP(th.line));
  // the bottom border: a lit edge with a handle in the middle
  SkRect g = resizeGrip();
  c->drawRect(g, fillP(mix(th.panel2, SK_ColorBLACK, 0.8f)));
  c->drawRect(SkRect::MakeLTRB(0, g.bottom() - 1, b.right(), g.bottom()), fillP(fResizing ? th.accent : th.line));
  SkRect h = SkRect::MakeXYWH(b.centerX() - 22, g.centerY() - 1.5f, 44, 3);
  c->drawRRect(SkRRect::MakeRectXY(h, 1.5f, 1.5f), fillP(fResizing ? th.accent : th.mut));
}

bool MixerPanel::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && resizeGrip().makeOutset(0, 2).contains(p.x(), p.y())) {
    fResizing = true;
    fDragH0 = fHeight;
    fDragY0 = p.y() - bounds().height() + fHeight;  // in panel space the bottom moves with the drag: use the window y
    fDragY0 = winRect().top() + p.y();
    invalidate(resizeGrip());
    return true;
  }
  if (e.kind == PointerEvent::Move && fResizing) {
    float y = winRect().top() + p.y();
    setPanelHeight(fDragH0 + (y - fDragY0));  // smooth: every move lays out again (strips only, no rebuild)
    return true;
  }
  if (e.kind == PointerEvent::Up && fResizing) {
    fResizing = false;
    invalidate();
    if (onOpts) onOpts(opts);
    return true;
  }
  return true;  // the panel takes the clicks on its background (the arrangement under it gets none)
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
  FxTile(const FxInfo* f, std::function<void()> run) : fF(f), fRun(std::move(run)) { width(104).height(38); tip = f->name; }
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
