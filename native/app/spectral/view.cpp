#include "spectral/view.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkImage.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"

namespace fn::spectral {
using namespace ui;
using frame::Json;

namespace {
SpectralEditor* gEditor = nullptr;
constexpr double kF0 = 30;  // lowest frequency drawn

Json& child(Json& j, const std::string& k) {
  if (j.type != Json::Obj) j = Json::object();
  for (auto& kv : j.o) if (kv.first == k) return kv.second;
  j.o.emplace_back(k, Json::object());
  return j.o.back().second;
}
void erase(Json& j, const std::string& k) {
  j.o.erase(std::remove_if(j.o.begin(), j.o.end(), [&](auto& kv) { return kv.first == k; }), j.o.end());
}
std::string fmt(const char* f, double v) { char b[64]; std::snprintf(b, sizeof b, f, v); return b; }
std::string hz(double f) { return f >= 1000 ? fmt("%.1f kHz", f / 1000) : fmt("%.0f Hz", f); }

SkColor heat(float t) {  // 0..1: night blue, violet, orange, pale yellow
  t = std::clamp(t, 0.f, 1.f);
  const float st[5][3] = {{8, 10, 24}, {40, 30, 110}, {150, 50, 140}, {240, 130, 60}, {255, 240, 170}};
  float u = t * 4;
  int i = std::min(3, (int)u);
  float f = u - i;
  auto ch = [&](int c) { return (U8CPU)std::lround(st[i][c] + (st[i + 1][c] - st[i][c]) * f); };
  return SkColorSetARGB(255, ch(0), ch(1), ch(2));
}

const char* opName(const std::string& op) { return op == "heal" ? "Heal" : op == "erase" ? "Take out" : "Delete"; }
SkColor opColor(const std::string& op) { return op == "heal" ? 0xff6fe0a0 : op == "erase" ? 0xffff8f6b : 0xffffd35a; }

class EditorBox;

// ---- the spectrogram with the shapes and the selection
class SpecCanvas : public View {
 public:
  explicit SpecCanvas(EditorBox* ed) : fEd(ed) { clips = true; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  double xb(float x) const { return fB0 + (fB1 - fB0) * x / std::max(1.f, bounds().width()); }
  float bx(double b) const { return (float)((b - fB0) / std::max(1e-9, fB1 - fB0) * bounds().width()); }
  double yh(float y) const { return kF0 * std::pow(fNy / kF0, 1.0 - std::clamp(y / std::max(1.f, bounds().height()), 0.f, 1.f)); }
  float hy(double f) const { return (float)((1.0 - std::log(std::max(kF0, f) / kF0) / std::log(fNy / kF0)) * bounds().height()); }
  void setView(double b0, double b1) {
    double span = std::clamp(b1 - b0, std::min(0.05, fTotal), fTotal);
    b0 = std::clamp(b0, 0.0, std::max(0.0, fTotal - span));
    fB0 = b0; fB1 = b0 + span;
    invalidate();
  }
  sk_sp<SkImage> img;
  double fTotal = 4, fB0 = 0, fB1 = 4, fNy = 24000;

 private:
  EditorBox* fEd;
  SkPoint fDown{0, 0};
  bool fDrag = false;
};

class EditorBox : public Box {
 public:
  EditorBox(SpectralModel& m, std::string id) : Box(Box::Panel2, 8, true), fM(m), fId(std::move(id)) {
    width(980).padding(12).gap(8);
    outset = 14;
  }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape && !fEmbedded) { window()->closeLayer(this); return true; }
    return false;
  }
  bool fEmbedded = false;             // only the picture, over the clip
  std::function<void()> fOnState;

  void build();
  void load();       // audio + sp from the model, then rebuild
  void rebuild() { render(); lists(); }
  void render();     // processed audio -> picture
  void lists();      // the edits list and the repair panel
  // the model gets the change now; the picture (and the lists, when `lists`) follow at the next frame, so a widget is
  // never rebuilt from inside its own callback
  void writeSp(const std::string& label, bool withLists = true) {
    fM.setSp(fId, fSp, label);
    fWantRender = true;
    fWantLists = fWantLists || withLists;
    wakeAt(now());
  }
  void wake(double) override { flush(); }
  void flush() {
    bool r = fWantRender, l = fWantLists;
    fWantRender = fWantLists = false;
    if (r) render();
    if (l) lists();
  }
  void setTool(const std::string& t) {
    fTool = t;
    for (auto& [k, b] : fToolBtns) b->setOn(k == t);
    if (fOnState) fOnState();
  }
  bool apply(const std::string& op);
  bool doExtract();
  bool hear();
  void learnNoise();
  void refreshButtons() {
    for (Button* b : fSelBtns) b->setEnabled(fHasSel);
    if (fOnState) fOnState();
    if (fSelLabel) fSelLabel->setText(fHasSel ? where(fSel) : "Select a sound in the picture (drag), then Delete, Extract or Heal.");
  }
  std::string where(const Edit& e) const {
    double b0, b1, h0, h1;
    e.bounds(b0, b1, h0, h1, fSr);
    std::string kind = e.k == "harm" ? "Harmonics of " + hz(e.f) : e.k == "brush" ? "Brush" : e.k == "lasso" ? "Lasso" : "Box";
    return kind + " · " + fmt("%.2f", b0 * fSpb / fSr) + "–" + fmt("%.2f s", b1 * fSpb / fSr) + " · " + hz(std::max(0.0, h0)) + "–" + hz(h1);
  }

  SpectralModel& fM;
  std::string fId;
  Chans fAudio;
  double fSr = 48000, fSpb = 24000;
  Json fSp = Json::object();
  Edit fSel;
  bool fHasSel = false;
  std::string fTool = "box";
  double fDepth = 40, fLastMs = 0;
  SpecCanvas* fCanvas = nullptr;
  Label *fTitle = nullptr, *fSelLabel = nullptr, *fStatus = nullptr;
  std::vector<std::pair<std::string, Button*>> fToolBtns;
  std::vector<Button*> fSelBtns;
  View *fEditList = nullptr, *fRepair = nullptr;
  int fSeq = 0;
  RepairInfo fInfo;
  bool fWantRender = false, fWantLists = false;
};

void SpecCanvas::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  SkAutoCanvasRestore keep(c, true);
  c->clipRect(b);
  SkPaint p;
  p.setColor(x.th.display);
  c->drawRect(b, p);
  if (img) {
    float iw = (float)img->width();
    SkRect src = SkRect::MakeLTRB((float)(fB0 / fTotal * iw), 0, (float)(fB1 / fTotal * iw), (float)img->height());
    c->drawImageRect(img, src, b, SkSamplingOptions(SkFilterMode::kLinear), nullptr, SkCanvas::kFast_SrcRectConstraint);
  }
  SkFont f = x.text.ui();
  f.setSize(10);
  SkPaint t;
  t.setAntiAlias(true);
  t.setColor(withAlpha(x.th.ink, 0.65f));
  for (double fr : {50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0}) {
    if (fr >= fNy) break;
    float y = hy(fr);
    SkPaint l;
    l.setColor(withAlpha(x.th.ink, 0.12f));
    c->drawLine(0, y, b.width(), y, l);
    c->drawString(hz(fr).c_str(), 4, y - 2, f, t);
  }
  if (noteRuler()) {  // task NGP7: the harmonic ruler
    static const char* nm[] = {"C", "A"};
    for (int oct = 0; oct <= 9; ++oct)
      for (int k = 0; k < 2; ++k) {
        const int midi = 12 * (oct + 1) + (k ? 9 : 0);
        const double fr = 440 * std::pow(2.0, (midi - 69) / 12.0);
        if (fr < kF0 || fr >= fNy) continue;
        const float y = hy(fr);
        SkPaint l;
        l.setColor(withAlpha(x.th.accent, k ? 0.18f : 0.35f));
        c->drawLine(b.width() - 34, y, b.width(), y, l);
        const std::string s = std::string(nm[k]) + std::to_string(oct);
        c->drawString(s.c_str(), b.width() - 30, y - 2, f, t);
      }
  }
  auto lasso = [&](const Edit& e, const SkPaint& s, bool closed) {
    SkPath P;
    for (size_t i = 0; i < e.pts.size(); ++i) { const float x = bx(e.pts[i].first), y = hy(e.pts[i].second); i ? P.lineTo(x, y) : P.moveTo(x, y); }
    if (closed) P.close();
    c->drawPath(P, s);
  };
  // the edits (op colours; off = faint) and the selection (white dashed)
  auto shape = [&](const Edit& e, SkColor col, bool dashed) {
    SkPaint s;
    s.setAntiAlias(true);
    s.setStyle(SkPaint::kStroke_Style);
    s.setStrokeWidth(1.5f);
    s.setColor(col);
    if (dashed) { const SkScalar iv[] = {5, 4}; s.setPathEffect(SkDashPathEffect::Make(iv, 0)); }
    if (e.k == "harm") {
      for (int i = 1; i <= e.n && e.f * i < fNy; ++i) {
        float y0 = hy(e.f * i * std::pow(2.0, e.w / 12)), y1 = hy(e.f * i * std::pow(2.0, -e.w / 12));
        c->drawRect(SkRect::MakeLTRB(bx(e.t0), y0, bx(e.t1), std::max(y1, y0 + 2)), s);
      }
    } else if (e.k == "lasso") {
      lasso(e, s, true);
    } else if (e.k == "brush") {
      for (auto& q : e.pts) {
        float cx = bx(q.first), cy = hy(q.second), rx = bx(q.first + e.rt) - cx, ry = hy(q.second) - hy(q.second * std::pow(2.0, e.rf));
        c->drawOval(SkRect::MakeLTRB(cx - rx, cy - ry, cx + rx, cy + ry), s);
      }
    } else {
      double b0, b1, h0, h1;
      e.bounds(b0, b1, h0, h1, fNy * 2);
      c->drawRect(SkRect::MakeLTRB(bx(b0), hy(h1), bx(b1), hy(std::max(kF0, h0))), s);
    }
  };
  for (auto& e : parseEdits(fEd->fSp, false)) shape(e, e.on ? opColor(e.op) : withAlpha(0xffffffff, 0.3f), false);
  if (fEd->fHasSel || (fDrag && fEd->fSel.k == "lasso")) shape(fEd->fSel, 0xffffffff, true);
}

bool SpecCanvas::pointer(const PointerEvent& e, SkPoint p) {
  EditorBox& E = *fEd;
  if (e.kind == PointerEvent::Down && e.button == 0) {
    fDown = p;
    fDrag = true;
    E.fSel = Edit();
    E.fSel.k = E.fTool == "harm" ? "harm" : E.fTool == "brush" ? "brush" : E.fTool == "lasso" ? "lasso" : "box";
    if (E.fTool == "lasso") E.fSel.pts.emplace_back(xb(p.x()), yh(p.y()));
    if (E.fTool == "brush") {
      E.fSel.rt = (xb(10) - xb(0));
      E.fSel.rf = std::log2(yh(0) / yh(10)) * 1.0;
      E.fSel.pts.emplace_back(xb(p.x()), yh(p.y()));
    }
    E.fHasSel = false;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag) {
    double ba = xb(std::min(fDown.x(), p.x())), bb = xb(std::max(fDown.x(), p.x()));
    double fa = yh(std::max(fDown.y(), p.y())), fb = yh(std::min(fDown.y(), p.y()));
    Edit& s = E.fSel;
    if (E.fTool == "time") { s.t0 = ba; s.t1 = bb; s.f0 = 0; s.f1 = fNy; }
    else if (E.fTool == "freq") { s.t0 = 0; s.t1 = fTotal; s.f0 = fa; s.f1 = fb; }
    else if (E.fTool == "harm") { s.t0 = ba; s.t1 = bb; s.f = yh(fDown.y()); s.n = 8; s.w = 0.6; }
    else if (E.fTool == "brush") s.pts.emplace_back(xb(p.x()), yh(p.y()));
    else if (E.fTool == "lasso") {
      if (std::hypot(p.x() - bx(s.pts.back().first), p.y() - hy(s.pts.back().second)) >= 3) s.pts.emplace_back(xb(p.x()), yh(p.y()));
    }
    else { s.t0 = ba; s.t1 = bb; s.f0 = fa; s.f1 = fb; }
    E.fHasSel = E.fTool == "lasso" ? s.pts.size() >= 3 : E.fTool == "brush" || (bb - ba > 1e-4);
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Up && fDrag) {
    fDrag = false;
    E.refreshButtons();
    return true;
  }
  return e.kind == PointerEvent::Down;
}

bool SpecCanvas::scroll(const ScrollEvent& e, SkPoint p) {
  if (fEd->fEmbedded) return false;  // over the clip: the arrangement scrolls and zooms, the picture follows
  double at = xb(p.x()), span = fB1 - fB0;
  if (std::fabs(e.dx) > std::fabs(e.dy)) {
    double d = -e.dx / std::max(1.f, bounds().width()) * span;
    setView(fB0 + d, fB1 + d);
  } else {
    double z = std::exp(e.dy * 0.01), ns = span * z, u = (at - fB0) / span;
    setView(at - u * ns, at - u * ns + ns);
  }
  return true;
}

// ---- the window

void EditorBox::build() {
  if (fEmbedded) {
    fCanvas = add<SpecCanvas>(this);
    fCanvas->grow();
    fTool = "box";
    return;
  }
  View* top = add<View>();
  top->row().alignItems(1).gap(8);
  fTitle = top->add<Label>("Spectrum", 3, Label::Ink, 600);
  top->add<View>()->grow();
  fStatus = top->add<Label>("", 1, Label::Mut);
  top->add<Button>("−", [this] { double s = fCanvas->fB1 - fCanvas->fB0, m = (fCanvas->fB0 + fCanvas->fB1) / 2; fCanvas->setView(m - s, m + s); });
  top->add<Button>("+", [this] { double s = fCanvas->fB1 - fCanvas->fB0, m = (fCanvas->fB0 + fCanvas->fB1) / 2; fCanvas->setView(m - s / 4, m + s / 4); });
  top->add<Button>("Fit", [this] { fCanvas->setView(0, fCanvas->fTotal); });
  top->add<Button>("Close", [this] { window()->closeLayer(this); });

  View* tools = add<View>();
  tools->row().alignItems(1).gap(6);
  tools->add<Label>("SELECT", 1, Label::Mut, 600);
  for (auto [k, n] : {std::pair{"time", "Time"}, {"freq", "Frequency"}, {"box", "Box"}, {"harm", "Harmonics"}, {"brush", "Brush"}, {"lasso", "Lasso"}}) {
    std::string key = k;
    Button* b = tools->add<Button>(n, [this, key] { setTool(key); });
    fToolBtns.emplace_back(key, b);
  }
  tools->add<View>()->grow();
  fSelBtns.push_back(tools->add<Button>("Hear", [this] { hear(); }));
  fSelBtns.push_back(tools->add<Button>("Delete", [this] { apply(fDepth >= 60 ? "erase" : "att"); }));
  fSelBtns.push_back(tools->add<Button>("Extract", [this] { doExtract(); }));
  fSelBtns.push_back(tools->add<Button>("Heal", [this] { apply("heal"); }));
  tools->add<Label>("Depth", 1, Label::Lab);
  NumberField* depth = tools->add<NumberField>(fDepth, 6, 60, "dB", 0);
  depth->step = 1;
  depth->onChange = [this](double v) { fDepth = v; };

  fCanvas = add<SpecCanvas>(this);
  fCanvas->width(956).height(300);
  fSelLabel = add<Label>("", 1, Label::Lab);

  View* low = add<View>();
  low->row().gap(12);
  View* left = low->add<View>();
  left->width(330).gap(4);
  left->add<Label>("EDITS · KEPT AS SHAPES", 1, Label::Mut, 600);
  ScrollView* sv = left->add<ScrollView>();
  sv->height(190);
  fEditList = sv->content();
  fEditList->gap(2);
  View* right = low->add<View>();
  right->width(610).gap(4);
  right->add<Label>("REPAIR", 1, Label::Mut, 600);
  fRepair = right->add<View>();
  fRepair->gap(3);
  setTool("box");
}

void EditorBox::load() {
  fAudio.clear();
  if (!fM.clipAudio(fId, fAudio, fSr, fSpb) || fAudio.empty()) { fAudio = Chans(1, std::vector<float>(4096, 0.f)); }
  fSp = fM.sp(fId);
  if (fSp.type != Json::Obj) fSp = Json::object();
  if (fTitle) fTitle->setText("Spectrum · " + fM.clipName(fId));
  fCanvas->fNy = fSr / 2;
  fCanvas->fTotal = std::max(1e-3, fAudio[0].size() / fSpb);
  fCanvas->setView(0, fCanvas->fTotal);
  rebuild();
}

void EditorBox::render() {
  auto t0 = std::chrono::steady_clock::now();
  // the clip as it sounds: repair (stage 50), then the spectral edits (stage 55)
  Chans a = fAudio;
  fInfo = repairStage(a, fSr, fSp);
  RepairInfo& info = fInfo;
  (void)info;
  spectralStage(a, fSr, fSp, fSpb);
  // the picture: 256 log-frequency rows, at most 2400 columns
  const int n = 2048, rows = 256;
  int64_t L = (int64_t)a[0].size();
  int hop = (int)std::max<int64_t>(n / 4, L / 2400 + 1);
  Spectrogram S = spectrogram(a, fSr, n, hop);
  if (S.frames > 0) {
    SkBitmap bm;
    bm.allocN32Pixels(S.frames, rows, true);
    std::vector<std::pair<int, int>> rb(rows);
    for (int r = 0; r < rows; ++r) {
      double fhi = kF0 * std::pow(fSr / 2 / kF0, 1.0 - (double)r / rows), flo = kF0 * std::pow(fSr / 2 / kF0, 1.0 - (double)(r + 1) / rows);
      int k0 = std::clamp((int)std::floor(flo * n / fSr), 0, S.bins - 1), k1 = std::clamp((int)std::ceil(fhi * n / fSr), k0, S.bins - 1);
      rb[r] = {k0, k1};
    }
    for (int f = 0; f < S.frames; ++f)
      for (int r = 0; r < rows; ++r) {
        float m = 0;
        for (int k = rb[r].first; k <= rb[r].second; ++k) m = std::max(m, S.at(f, k));
        float db = 10 * std::log10(std::max(1e-12f, m));
        *bm.getAddr32(f, r) = SkPreMultiplyColor(heat((db + 100) / 100));
      }
    bm.setImmutable();
    fCanvas->img = bm.asImage();
  }
  fLastMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  if (fStatus) fStatus->setText(fmt("%.0f ms", fLastMs) + " · " + fmt("%.0f Hz", fSr) + " · " + std::to_string(fAudio.size()) + " ch");
  fCanvas->invalidate();
}

void EditorBox::lists() {
  const RepairInfo& info = fInfo;
  if (fEmbedded) { refreshButtons(); return; }
  // the edits list
  fEditList->clearChildren();
  auto E = parseEdits(fSp, false);
  if (E.empty()) fEditList->add<Label>("No edits yet. Select a sound in the picture, then Delete or Heal.", 1, Label::Mut)->lines(2);
  for (size_t i = 0; i < E.size(); ++i) {
    View* r = fEditList->add<View>();
    r->row().alignItems(1).gap(6);
    r->add<Toggle>(E[i].on, [this, i](bool on) {
      Json& ed = child(fSp, "edits");
      if (i < ed.a.size()) { ed.a[i].set("on", on); writeSp(on ? "Spectral edit on" : "Spectral edit off"); }
    });
    Label* nm = r->add<Label>(std::string(opName(E[i].op)) + (E[i].op == "att" ? fmt(" −%.0f dB", E[i].db) : ""), 1, Label::Ink, 600);
    nm->setColor(opColor(E[i].op));
    r->add<Label>(where(E[i]), 1, Label::Lab)->grow();
    r->add<Button>("✕", [this, i] {
      Json& ed = child(fSp, "edits");
      if (i < ed.a.size()) { ed.a.erase(ed.a.begin() + (long)i); writeSp("Delete spectral edit"); }
    });
  }
  // the repair panel
  fRepair->clearChildren();
  const Json* rp = fSp.find("rp");
  for (auto& md : repairModules()) {
    std::string key = md.key;
    const Json* mj = rp ? rp->find(key) : nullptr;
    bool on = mj && !(mj->find("on") && mj->find("on")->type == Json::Bool && !mj->find("on")->b);
    View* r = fRepair->add<View>();
    r->row().wrap().alignItems(1).gap(6);
    r->add<Toggle>(on, [this, key](bool v) {
      Json& rpj = child(fSp, "rp");
      Json& m = child(rpj, key);
      if (m.o.empty()) m = defaultModuleJson(key);
      m.set("on", v);
      writeSp(v ? "Repair on" : "Repair off");
    });
    Label* t = r->add<Label>(md.title, 1, on ? Label::Ink : Label::Mut, 600);
    t->width(62);
    Slider* amt = r->add<Slider>(60.f);
    amt->tip = "Amount";
    amt->setValue(mj ? (float)mj->getNum("amt", 1) : 1.f);
    amt->defaultValue = 1;
    amt->onChange = [this, key](float v) { Json& m = child(child(fSp, "rp"), key); if (m.o.empty()) m = defaultModuleJson(key); m.set("amt", (double)v); writeSp("Repair amount", false); };
    const Json* pj = mj ? mj->find("p") : nullptr;
    for (auto& pd : md.params) {
      View* pair = r->add<View>();
      pair->row().alignItems(1).gap(4);
      pair->add<Label>(pd.name, 1, Label::Mut);
      double v = pj ? pj->getNum(pd.key, pd.def) : pd.def;
      NumberField* nf = pair->add<NumberField>(v, pd.lo, pd.hi, pd.unit, pd.hi - pd.lo <= 10 ? 1 : 0);
      nf->step = pd.hi - pd.lo <= 10 ? 0.1 : 1;
      std::string pk = pd.key;
      nf->onChange = [this, key, pk](double x) {
        Json& m = child(child(fSp, "rp"), key);
        if (m.o.empty()) m = defaultModuleJson(key);
        child(m, "p").set(pk, x);
        writeSp("Repair setting", false);
      };
    }
    if (key == "noise") r->add<Button>("Learn noise", [this] { learnNoise(); });
    if (key == "click" && on) r->add<Label>(std::to_string(info.clicks) + " found", 1, Label::Unit);
    if (key == "hum" && on) r->add<Label>(fmt("%.0f Hz", info.humHz), 1, Label::Unit);
  }
  refreshButtons();
  relayout();
}

bool EditorBox::apply(const std::string& op) {
  if (!fHasSel) return false;
  Edit e = fSel;
  e.op = op;
  e.db = fDepth;
  e.id = "e" + std::to_string(++fSeq) + "n" + std::to_string(child(fSp, "edits").a.size());
  Json& ed = child(fSp, "edits");
  if (ed.type != Json::Arr) ed = Json::array();
  ed.push(editJson(e));
  erase(fSp, "eab");
  fHasSel = false;
  writeSp(std::string("Spectral ") + opName(op));
  return true;
}

bool EditorBox::doExtract() {
  if (!fHasSel) return false;
  int64_t st = 0;
  Chans x = extract(fAudio, fSr, fSpb, fSel, fftSizeOf(fSp), true, &st);
  fM.extracted(fId, x, fSr, st);
  window()->notify("Extracted to a new audio track", 1);
  return true;
}

bool EditorBox::hear() {
  if (!fHasSel) return false;
  fM.preview(renderSelection(fAudio, fSr, fSpb, fSel, fftSizeOf(fSp)), fSr);
  return true;
}

void EditorBox::learnNoise() {
  std::vector<float> pr;
  std::string src = "the quietest part of the clip";
  if (fHasSel) {
    auto [s0, s1] = sampleSpan(fSel, fSpb, fSr);
    int64_t a = std::clamp<int64_t>((int64_t)s0, 0, (int64_t)fAudio[0].size()), b = std::clamp<int64_t>((int64_t)s1, a, (int64_t)fAudio[0].size());
    if (b - a > 2048) {
      Chans part;
      for (auto& c : fAudio) part.emplace_back(c.begin() + a, c.begin() + b);
      pr = spectral::learnNoise(part, fSr);
      src = "your selection";
    }
  }
  if (pr.empty()) pr = autoNoise(fAudio, fSr);
  Json& m = child(child(fSp, "rp"), "noise");
  if (m.o.empty()) m = defaultModuleJson("noise");
  Json arr = Json::array();
  for (float v : pr) arr.push((double)std::round(v * 10) / 10);
  child(m, "p").set("np", arr).set("nps", src);
  window()->notify("Noise print learned from " + src, 1);
  writeSp("Learn noise");
}

}  // namespace

class SpectralEditor : public EditorBox {
 public:
  using EditorBox::EditorBox;
  ~SpectralEditor() override { if (gEditor == this) gEditor = nullptr; }
};

namespace {
void dropEditor() {
  if (!gEditor) return;
  if (gEditor->fEmbedded) { gEditor->setHidden(true); gEditor = nullptr; }  // its owner takes it out
  else if (gEditor->window()) gEditor->window()->closeLayer(gEditor);
}
}  // namespace

SpectralEditor* embedSpectral(View* parent, SpectralModel& m, const std::string& clipId, std::function<void()> onState) {
  dropEditor();
  SpectralEditor* e = parent->add<SpectralEditor>(m, clipId);
  e->fEmbedded = true;
  e->padding(0).gap(0);
  e->outset = 0;
  e->build();
  gEditor = e;
  e->load();
  e->fOnState = std::move(onState);
  return e;
}
void editorSync(SpectralEditor* e) {
  if (!e) return;
  Json now = e->fM.sp(e->fId);
  if (now.dump() == (e->fSp.type == Json::Obj ? e->fSp : Json::object()).dump()) return;
  e->fSp = now;
  e->rebuild();
}
ui::View* editorView(SpectralEditor* e) { return e; }
std::string editorTool(SpectralEditor* e) { return e ? e->fTool : ""; }
double& editorDepth(SpectralEditor* e) { return e->fDepth; }

SpectralEditor* openSpectral(Window& w, SpectralModel& m, const std::string& clipId) {
  dropEditor();
  auto box = std::make_unique<SpectralEditor>(m, clipId);
  SpectralEditor* e = box.get();
  e->build();
  w.openLayer(std::move(box), {20, 40}, false, false);
  gEditor = e;
  e->load();
  return e;
}
SpectralEditor* currentEditor() { return gEditor; }
bool editorHasSelection(SpectralEditor* e) { return e && e->fHasSel; }
void editorSelect(SpectralEditor* e, const Edit& sel) { if (e) { e->fSel = sel; e->fHasSel = true; e->refreshButtons(); e->fCanvas->invalidate(); } }
bool editorApply(SpectralEditor* e, const std::string& op) { return e && e->apply(op); }
bool editorExtract(SpectralEditor* e) { return e && e->doExtract(); }
bool editorHear(SpectralEditor* e) { return e && e->hear(); }
void editorSetTool(SpectralEditor* e, const std::string& t) { if (e) e->setTool(t); }
void editorZoom(SpectralEditor* e, double b0, double b1) { if (e) e->fCanvas->setView(b0, b1); }
double editorLastMs(SpectralEditor* e) { return e ? e->fLastMs : 0; }
ui::View* editorCanvas(SpectralEditor* e) { return e ? e->fCanvas : nullptr; }
void editorFlush(SpectralEditor* e) { if (e) e->flush(); }
frame::Json editorSp(SpectralEditor* e) { return e ? e->fSp : Json::object(); }

void registerCommands(frame::Registry& r, Window& w, std::function<SpectralModel*()> model) {
  Window* win = &w;
  auto sel = [] { return gEditor && gEditor->window() && gEditor->window()->hasLayer(gEditor) && gEditor->fHasSel; };
  frame::CommandDef c;
  c.id = "audio.spectral"; c.title = "Spectrum view of the clip"; c.group = "Audio"; c.keywords = "spectral editor spectrogram repair de-noise de-hum";
  c.run = [win, model] {
    SpectralModel* m = model ? model() : nullptr;
    std::string id = m ? m->selectedAudioClip() : "";
    if (id.empty()) { win->notify("Select an audio clip first", 2); return; }
    openSpectral(*win, *m, id);
  };
  c.enabled = [model] { SpectralModel* m = model ? model() : nullptr; return m && !m->selectedAudioClip().empty(); };
  r.add(c);
  frame::CommandDef d;
  d.id = "audio.spectralDelete"; d.title = "Spectral: delete the selection"; d.group = "Audio"; d.keywords = "attenuate remove erase";
  d.run = [] { if (gEditor) gEditor->apply(gEditor->fDepth >= 60 ? "erase" : "att"); };
  d.enabled = sel;
  r.add(d);
  frame::CommandDef x;
  x.id = "audio.spectralExtract"; x.title = "Spectral: extract the selection to a new track"; x.group = "Audio"; x.keywords = "copy isolate";
  x.run = [] { if (gEditor) gEditor->doExtract(); };
  x.enabled = sel;
  r.add(x);
  frame::CommandDef h;
  h.id = "audio.spectralHeal"; h.title = "Spectral: heal the selection"; h.group = "Audio"; h.keywords = "fill repair cough";
  h.run = [] { if (gEditor) gEditor->apply("heal"); };
  h.enabled = sel;
  r.add(h);
}

bool& noteRuler() { static bool on = false; return on; }

}  // namespace fn::spectral
