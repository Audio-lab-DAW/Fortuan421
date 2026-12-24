// Fortuan Native (task NGP clipfx): see panel.h.
#include "clipfx/panel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <tuple>

#include "arrange/draw_util.h"
#include "clipfx/effects.h"
#include "clipfx/pipeline.h"
#include "clipfx/slices.h"
#include "clipfx/tools.h"
#include "devices/panel.h"
#include "edits.h"
#include "json.h"
#include "scene.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"
#include "core/ui/win_tab.h"
#include "core/ui/label_text.h"
#include "include/core/SkRRect.h"

namespace fn::clipfx {
using fm::Value;
using namespace ui;

namespace {
Value N(double d) { return Value::num(d); }
Value B(bool b) { return Value::boolean(b); }
std::string txt(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
std::string fmt(const char* f, double v) { char b[48]; std::snprintf(b, sizeof b, f, v); return b; }
const SkColor kSlice[8] = {0xff4cc9f0, 0xfff72585, 0xff90be6d, 0xfff9c74f, 0xff9d4edd, 0xfff3722c, 0xff43aa8b, 0xff577590};

// a dial over a range; onUp ends the drag's undo step
class RangeDial : public Dial {
 public:
  RangeDial(std::string name, double lo, double hi, double step, std::function<std::string(double)> show)
      : Dial(std::move(name), 40), fLo(lo), fHi(hi), fStep(step) {
    format = [this, show](float t) { return show(val(t)); };
    bipolar = lo < 0 && hi > 0;
    if (step > 0 && (hi - lo) / step < 128) steps = (int)std::lround((hi - lo) / step) + 1;
    refresh();
  }
  double val(float t) const { double v = fLo + (fHi - fLo) * t; return fStep > 0 ? std::round(v / fStep) * fStep : v; }
  void set(double v) { setValue((float)((std::clamp(v, fLo, fHi) - fLo) / (fHi - fLo))); }
  void def(double v) { defaultValue = (float)((v - fLo) / (fHi - fLo)); }
  std::function<void()> onUp;
  bool pointer(const PointerEvent& e, SkPoint p) override {
    bool r = Dial::pointer(e, p);
    if (e.kind == PointerEvent::Up && onUp) onUp();
    if (e.kind == PointerEvent::Down && e.clicks >= 2 && onUp) onUp();
    return r;
  }
  double lo() const { return fLo; }
  double hi() const { return fHi; }

 private:
  double fLo, fHi, fStep;
};

// a row of buttons that acts as one choice
struct Choice {
  std::vector<std::pair<std::string, Button*>> b;
  void set(const std::string& v) { for (auto& [k, x] : b) x->setOn(k == v); }
};
Choice choiceRow(View* parent, const std::vector<std::pair<std::string, std::string>>& opts, std::function<void(const std::string&)> pick) {
  Choice c;
  View* row = parent->add<View>();
  row->row().gap(3).alignItems(1);
  for (auto& [k, l] : opts) {
    std::string key = k;
    c.b.push_back({k, row->add<Button>(l, [pick, key] { pick(key); })});
  }
  return c;
}

class Win : public Box {
 public:
  explicit Win(float w) : Box(Box::Panel2, 8, true) { width(w).padding(12).gap(8); outset = 14; }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape && e.down) { if (window()) window()->closeLayer(this); return true; }
    return false;
  }
  View* header(const std::string& title, Label** status = nullptr) {
    View* h = add<View>();
    h->row().alignItems(1).gap(8);
    if (status) *status = h->add<Label>("", 1, Label::Mut);
    addWinTab(this, h, title);
    return h;
  }
};

// min/max columns of a buffer's part (a picture's waveform)
std::vector<std::pair<float, float>> columns(const Buf& a, size_t from, size_t n, int w) {
  std::vector<std::pair<float, float>> c((size_t)std::max(1, w), {0.f, 0.f});
  if (a.ch.empty() || n == 0) return c;
  for (int x = 0; x < w; ++x) {
    size_t s = from + n * (size_t)x / (size_t)w, e = from + n * (size_t)(x + 1) / (size_t)w;
    float lo = 0, hi = 0;
    for (size_t i = s; i < e && i < a.frames(); i += std::max<size_t>(1, (e - s) / 64))
      for (auto& ch : a.ch) { lo = std::min(lo, ch[i]); hi = std::max(hi, ch[i]); }
    c[(size_t)x] = {lo, hi};
  }
  return c;
}
}  // namespace

// ======================================================================= the picture

class ClipPicture : public View {
 public:
  enum Mode { Wave, Slices };
  ClipPicture(ClipFx& fx, std::string id) : fFx(fx), fId(std::move(id)) { cursor = Cursor::Cross; width(300).height(176); }
  Mode mode = Wave;
  int selSlot = -1;
  std::function<void(int)> onSlot;
  void refresh() { fCols.clear(); invalidate(); }
  std::string describe() const override { return mode == Slices ? "slices picture" : "clip picture"; }

  // the clip's used audio (recording) and its cuts, cached by what they depend on
  void prepare(int w) {
    Value c = fFx.model().clip(fId);
    fJob = fFx.model().job(c);
    std::string k = fJob.buf + "|" + fm::json::toText(N(fJob.off)) + "|" + fm::json::toText(N(fJob.len)) + "|" + std::to_string(w) + "|" +
                    fm::json::toText(c.get("cd").get("sl").get("by")) + fm::json::toText(c.get("cd").get("sl").get("gr")) + fm::json::toText(c.get("cd").get("sl").get("n"));
    k += tempoKey(fJob) + "|" + fm::json::toText(N(fJob.bar));
    if (k == fKey && !fCols.empty()) return;
    fKey = k;
    fUsed = Buf();
    if (auto src = fFx.model().source(fJob.buf)) {
      Buf whole = fJob.warp.on ? *src : *src;
      fUsed = whole.slice((size_t)std::llround(fJob.offSec() * whole.sr), (size_t)std::llround(fJob.lenSec() * whole.sr));
    }
    fCols = columns(fUsed, 0, fUsed.frames(), w);
    fCuts = sliceCuts(fUsed, fJob);
  }
  SkRect area() const { return bounds().makeInset(6, 6); }
  float yDb(double db, const SkRect& r) const { return r.top() + (float)((12 - std::clamp(db, -60.0, 12.0)) / 72.0) * r.height(); }
  double dbAt(float y, const SkRect& r) const { return std::clamp(12 - (y - r.top()) / r.height() * 72.0, -60.0, 12.0); }
  float xBeat(double beat, const SkRect& r) const { return r.left() + (float)((beat - fJob.off) / fJob.len) * r.width(); }
  double beatAt(float x, const SkRect& r) const { return fJob.off + std::clamp((x - r.left()) / r.width(), 0.f, 1.f) * fJob.len; }

  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect b = bounds();
    c->drawRRect(SkRRect::MakeRectXY(b, ctlCorner(6), ctlCorner(6)), fillP(pageC(0xff0d0f15)));
    SkRect r = area();
    prepare((int)r.width());
    if (mode == Slices) { paintSlices(c, x, r); return; }
    const float g = (float)dbToGain(fJob.gain), mid = r.centerY(), h = r.height() / 2;
    SkColor col = fFx.model().trackColor(fId).empty() ? 0xff7a8bff : parseCol(fFx.model().trackColor(fId));
    // 0 dB copy (faint white), then the wave scaled by gain and fades in the clip colour
    for (size_t i = 0; i < fCols.size(); ++i) {
      float px = r.left() + i, lo = fCols[i].first, hi = fCols[i].second;
      c->drawLine(px, mid - hi * h, px, mid - lo * h, lineP(pageC(0x22ffffff)));
      double beat = fJob.len * i / std::max<size_t>(1, fCols.size()), fw = 1;
      if (fJob.fi > 0 && beat < fJob.fi) fw = fadeShape(beat / fJob.fi, fJob.fic, fJob.fis);
      if (fJob.fo > 0 && beat > fJob.len - fJob.fo) fw = std::min(fw, fadeShape((fJob.len - beat) / fJob.fo, fJob.foc, fJob.fos));
      float k = g * (float)fw * (float)dbToGain(gainLineAt(fJob.gl, fJob.off + beat));
      float top = std::max(r.top(), mid - hi * h * k), bot = std::min(r.bottom(), mid - lo * h * k);
      c->drawLine(px, top, px, std::max(top + 1, bot), lineP(withAlpha(col, 0.95f)));
    }
    if (fUsed.frames() == 0) textAt(c, x, "No audio for this clip yet", r.left() + 8, r.centerY(), 11, x.th.mut);
    // fade curves
    SkPaint fl = lineP(pageC(0xe0ffffff), 1.2f);
    fl.setAntiAlias(true);
    auto fadePath = [&](bool in) {
      SkPath p;
      double L = in ? fJob.fi : fJob.fo;
      for (int s = 0; s <= 24; ++s) {
        double u = s / 24.0, beat = in ? u * L : fJob.len - L + u * L;
        double v = in ? fadeShape(u, fJob.fic, fJob.fis) : fadeShape(1 - u, fJob.foc, fJob.fos);
        float px = r.left() + (float)(beat / fJob.len) * r.width(), py = r.bottom() - (float)v * r.height();
        if (s == 0) p.moveTo(px, py); else p.lineTo(px, py);
      }
      c->drawPath(p, fl);
    };
    if (fJob.fi > 0) fadePath(true);
    if (fJob.fo > 0) fadePath(false);
    // the gain line (yellow) with its dots; 0 dB as a dotted guide
    c->drawLine(r.left(), yDb(0, r), r.right(), yDb(0, r), lineP(pageC(0x30ffffff)));
    if (!fJob.gl.empty()) {
      SkPath p;
      for (int s = 0; s <= (int)r.width(); s += 2) {
        double beat = beatAt(r.left() + s, r);
        float py = yDb(gainLineAt(fJob.gl, beat), r);
        if (s == 0) p.moveTo(r.left() + s, py); else p.lineTo(r.left() + s, py);
      }
      SkPaint gp = lineP(pageC(0xffffd166), 1.6f);
      gp.setAntiAlias(true);
      c->drawPath(p, gp);
      for (size_t i = 0; i < fJob.gl.size(); ++i)
        c->drawCircle(xBeat(fJob.gl[i].x, r), yDb(fJob.gl[i].v, r), (int)i == fDot ? 4.5f : 3.5f, fillP(pageC(0xffffd166)));
    }
    // badges
    std::string bd;
    if (fJob.st != 0 || fJob.ct != 0) bd += fmt("%+.0f st ", fJob.st) + (fJob.ct != 0 ? fmt("%+.0f ct ", fJob.ct) : "");
    if (fJob.fm != 0) bd += fmt("formant %+.0f ", fJob.fm);
    if (fJob.rev) bd += "Reversed ";
    if (fJob.pol) bd += "Ø ";
    if (fJob.mono) bd += "Mono ";
    if (fJob.swap) bd += "L↔R ";
    if (fJob.warp.on) bd += "Warp ";
    if (fJob.fxOn()) bd += "FX ";
    if (fJob.sl.on) bd += "Sliced ";
    if (!bd.empty()) textAt(c, x, bd, r.left() + 4, r.top() + 11, 10, pageC(0xffffffff), false, true);
    textAt(c, x, fmt("%+.1f dB", fJob.gain), r.right() - 52, r.top() + 11, 10, pageC(0xffc8cbd6), true);
  }
  static SkColor parseCol(const std::string& s) {
    if (s.size() == 7 && s[0] == '#') return 0xff000000 | (SkColor)std::strtoul(s.c_str() + 1, nullptr, 16);
    return pageC(0xff7a8bff);
  }

  // the "Original" strip (the recording cut into slices, numbered) over the "Plays as" tiles (play order)
  std::vector<SkRect> tiles;
  void paintSlices(SkCanvas* c, const Ctx& x, const SkRect& r) {
    const size_t N = fUsed.frames();
    SkRect top = SkRect::MakeLTRB(r.left(), r.top() + 12, r.right(), r.centerY() - 4);
    SkRect bot = SkRect::MakeLTRB(r.left(), r.centerY() + 10, r.right(), r.bottom());
    labelAt(c, x, "Original", r.left(), r.top() + 9, 10, pageC(0xff9fa3b0));
    labelAt(c, x, "Plays as", r.left(), r.centerY() + 7, 10, pageC(0xff9fa3b0));
    if (!N) { textAt(c, x, "No audio", r.left() + 8, r.centerY(), 11, x.th.mut); return; }
    auto drawWave = [&](const SkRect& box, size_t from, size_t n, SkColor col, bool rev) {
      auto cols = columns(fUsed, from, n, std::max(1, (int)box.width()));
      float mid = box.centerY(), h = box.height() / 2;
      for (size_t i = 0; i < cols.size(); ++i) {
        size_t k = rev ? cols.size() - 1 - i : i;
        c->drawLine(box.left() + i, mid - cols[k].second * h, box.left() + i, std::max(mid - cols[k].second * h + 1, mid - cols[k].first * h), lineP(col));
      }
    };
    for (size_t i = 0; i < fCuts.size(); ++i) {
      size_t L = sliceLen(fCuts, N, (int)i);
      SkRect s = SkRect::MakeLTRB(top.left() + top.width() * fCuts[i] / N, top.top(), top.left() + top.width() * (fCuts[i] + L) / N, top.bottom());
      c->drawRect(s, fillP(withAlpha(kSlice[i % 8], 0.18f)));
      drawWave(s, fCuts[i], L, withAlpha(kSlice[i % 8], 0.9f), false);
      c->drawLine(s.left(), s.top(), s.left(), s.bottom(), lineP(pageC(0x80ffffff)));
      if (s.width() > 10) textAt(c, x, std::to_string(i + 1), s.left() + 2, s.top() + 9, 9, pageC(0xffffffff), false, true);
    }
    std::vector<SlicePad> p = playOrder(fJob.sl, (int)fCuts.size());
    tiles.clear();
    size_t at = 0;
    for (size_t k = 0; k < p.size(); ++k) {
      size_t L = sliceLen(fCuts, N, p[k].i);
      SkRect t = SkRect::MakeLTRB(bot.left() + bot.width() * at / N, bot.top(), bot.left() + bot.width() * (at + L) / N, bot.bottom());
      tiles.push_back(t);
      at += L;
      SkColor col = kSlice[p[k].i % 8];
      c->drawRRect(SkRRect::MakeRectXY(t.makeInset(0.5f, 0), markCorner(2), markCorner(2)), fillP(withAlpha(col, p[k].m ? 0.06f : 0.22f)));
      if (!p[k].m) drawWave(t.makeInset(1, 6), fCuts[p[k].i], L, withAlpha(col, 0.9f), p[k].r);
      if ((int)k == selSlot) { SkPaint e = lineP(pageC(0xffffffff), 1.5f); c->drawRRect(SkRRect::MakeRectXY(t.makeInset(1, 1), markCorner(2), markCorner(2)), e); }
      std::string tag = std::to_string(p[k].i + 1) + (p[k].r ? "◂" : "") + (p[k].m ? "×" : "") + (p[k].x > 1 ? "x" + std::to_string(p[k].x) : "") +
                        (p[k].st != 0 ? fmt("%+.0f", p[k].st) : "");
      if (t.width() > 12) textAt(c, x, tag, t.left() + 2, t.top() + 9, 9, pageC(0xffffffff), false, true);
    }
    if (fJob.sl.on) {
      std::string s = std::to_string(fCuts.size()) + " slices";
      textAt(c, x, s, r.right() - textW(x, s, 9), r.top() + 9, 9, pageC(0xff9fa3b0));
    } else {
      textAt(c, x, "Off: press Slice it", r.right() - 100, r.top() + 9, 9, pageC(0xff9fa3b0));
    }
  }

  // gain line editing: click empty = add a dot, drag = move, right-click / Alt-click / double-click = remove
  bool pointer(const PointerEvent& e, SkPoint p) override {
    SkRect r = area();
    if (mode == Slices) {
      if (e.kind == PointerEvent::Down)
        for (size_t k = 0; k < tiles.size(); ++k)
          if (tiles[k].contains(p.x(), p.y())) { selSlot = (int)k; invalidate(); if (onSlot) onSlot((int)k); return true; }
      return e.kind == PointerEvent::Down;
    }
    std::vector<GainPt> gl = fJob.gl;
    if (e.kind == PointerEvent::Down) {
      fDot = -1;
      for (size_t i = 0; i < gl.size(); ++i) {
        float dx = xBeat(gl[i].x, r) - p.x(), dy = yDb(gl[i].v, r) - p.y();
        if (dx * dx + dy * dy < 49) fDot = (int)i;
      }
      if (fDot >= 0 && (e.button == 1 || (e.mods & kAlt) || e.clicks >= 2)) {
        gl.erase(gl.begin() + fDot);
        fDot = -1;
        setCd(fFx.model(), fId, {{"gl", gl.empty() ? Value() : gainLineValue(gl)}}, "Gain line");
        return true;
      }
      if (e.button != 0) return false;
      if (fDot < 0) {
        GainPt q{beatAt(p.x(), r), dbAt(p.y(), r), 0};
        if (gl.empty()) gl.push_back({fJob.off, 0, 0});  // the line starts level, then reaches the new dot
        gl.push_back(q);
        std::sort(gl.begin(), gl.end(), [](const GainPt& a, const GainPt& b) { return a.x < b.x; });
        for (size_t i = 0; i < gl.size(); ++i) if (gl[i].x == q.x && gl[i].v == q.v) fDot = (int)i;
        setCd(fFx.model(), fId, {{"gl", gainLineValue(gl)}}, "Gain line", true);
      }
      fDrag = true;
      return true;
    }
    if (e.kind == PointerEvent::Move && fDrag && fDot >= 0 && fDot < (int)gl.size()) {
      double lo = fDot > 0 ? gl[fDot - 1].x : fJob.off, hi = fDot + 1 < (int)gl.size() ? gl[fDot + 1].x : fJob.off + fJob.len;
      gl[fDot].x = std::clamp(beatAt(p.x(), r), lo, hi);
      gl[fDot].v = dbAt(p.y(), r);
      if (!(e.mods & kShift)) gl[fDot].v = std::round(gl[fDot].v * 2) / 2;
      setCd(fFx.model(), fId, {{"gl", gainLineValue(gl)}}, "Gain line", true);
      return true;
    }
    if (e.kind == PointerEvent::Up && fDrag) {
      fDrag = false;
      fFx.model().endGesture();
      return true;
    }
    return false;
  }

 private:
  ClipFx& fFx;
  std::string fId, fKey;
  ClipJob fJob;
  Buf fUsed;
  std::vector<std::pair<float, float>> fCols;
  std::vector<size_t> fCuts;
  int fDot = -1;
  bool fDrag = false;
};

// ======================================================================= the Audio Clip device panel

std::vector<ui::MenuItem> clipFxMenu(std::function<void(const std::string& type)> add) {
  std::vector<ui::MenuItem> items;
  for (auto& [t, n] : fxTypes()) items.push_back({n, [add, t = t] { add(t); }});
  items.push_back({"-"});
  for (auto& g : dev::Catalog::get().groups(false)) {
    ui::MenuItem sub{g.name, nullptr};
    for (const dev::DeviceDef* d : g.items)
      if (clipFxDevice(*d)) sub.kids.push_back({d->name, [add, t = d->type] { add(t); }});
    if (!sub.kids.empty()) items.push_back(std::move(sub));
  }
  return items;
}

class ClipPanel : public Win {
 public:
  ClipPanel(ClipFx& fx, std::string id) : Win(820), fKeep(fx.shared_from_this()), fFx(fx), fId(std::move(id)) {
    header("Audio Clip", &fStatus);
    View* body = add<View>();
    body->row().gap(12);
    fPic = body->add<ClipPicture>(fFx, fId);
    fPic->onSlot = [this](int k) { fSlot = k; syncSlot(); };
    fTabs = body->add<Tabs>();
    fTabs->grow();
    buildClip(fTabs->addTab("Clip"));
    buildFades(fTabs->addTab("Fades"));
    buildWarp(fTabs->addTab("Warp"));
    buildSlices(fTabs->addTab("Slices"));
    fFxPage = fTabs->addTab("Clip FX");
    buildFx();
    fTabs->onSelect = [this](int i) {
      fPic->mode = i == 3 ? ClipPicture::Slices : ClipPicture::Wave;
      width(i == 4 ? 1160 : 820);  // the devices need the room
      relayout();
      fPic->invalidate();
    };
    sync();
  }
  ~ClipPanel() override { if (fGestureEnd >= 0) M().endGesture(); fFx.panelClosed(this); }
  const std::string& clipId() const { return fId; }
  Tabs* tabs() const { return fTabs; }
  ClipPicture* picture() const { return fPic; }
  std::string describe() const override { return "Audio Clip device"; }

  // the song changed: values in place now, lists rebuilt on the next frame (never inside a click on them)
  void changed() {
    if (!fFx.model().clip(fId).isObj()) { if (window()) window()->closeLayer(this); return; }
    sync();
    if (fxSig() != fFxSig) { fRebuild = true; animate(); }
  }
  bool tick(double) override {
    if (fRebuild) { fRebuild = false; syncChain(); }
    return false;
  }
  void wake(double t) override {  // a dial of a Clip FX device rests: the moves were one undo step
    if (fGestureEnd < 0) return;
    if (t < fGestureEnd - 1e-6) { wakeAt(fGestureEnd); return; }
    fGestureEnd = -1;
    M().endGesture();
  }
  dev::DeviceChain* fxChain() const { return fChain; }

 private:
  Value clip() const { return fFx.model().clip(fId); }
  Value cd() const { return clip().get("cd"); }
  ClipModel& M() { return fFx.model(); }
  void cdSet(const char* k, Value v, const char* label, bool live = false) { setCd(M(), fId, {{k, v}}, label, live); }
  RangeDial* dial(View* row, const std::string& name, double lo, double hi, double step, double def, std::function<std::string(double)> show,
                  std::function<void(double)> set) {
    auto* d = row->add<RangeDial>(name, lo, hi, step, std::move(show));
    d->def(def);
    d->onChange = [this, d, set](float t) { set(d->val(t)); };
    d->onUp = [this] { M().endGesture(); };
    return d;
  }
  Button* toggle(View* row, const std::string& label, const char* key, const char* undo) {
    std::string k = key, u = undo;
    Button* b = row->add<Button>(label, nullptr);
    b->onClick = [this, k, u] { bool on = !fm::scene::truthy(cd().get(k)); cdSet(k.c_str(), on ? B(true) : Value(), u.c_str()); };
    fToggles.push_back({k, b});
    return b;
  }

  void buildClip(View* p) {
    p->gap(10);
    View* r = p->add<View>();
    r->row().gap(10);
    fSt = dial(r, "Transpose", -24, 24, 1, 0, [](double v) { return fmt("%+.0f st", v); }, [this](double v) { cdSet("st", v ? N(v) : Value(), "Transpose", true); });
    fCt = dial(r, "Fine", -50, 50, 1, 0, [](double v) { return fmt("%+.0f ct", v); }, [this](double v) { cdSet("ct", v ? N(v) : Value(), "Fine tune", true); });
    fFm = dial(r, "Formant", -12, 12, 1, 0, [](double v) { return fmt("%+.0f st", v); }, [this](double v) { cdSet("fm", v ? N(v) : Value(), "Formant", true); });
    fGain = dial(r, "Gain", -60, 12, 0.1, 0, [](double v) { return fmt("%+.1f dB", v); }, [this](double v) { M().setClip(fId, {{"gain", N(v)}}, "Clip gain", true); });
    View* t = p->add<View>();
    t->row().gap(4);
    toggle(t, "Reverse", "rev", "Reverse");
    toggle(t, "Polarity", "pol", "Polarity");
    toggle(t, "Mono", "mono", "Mono");
    toggle(t, "Swap L/R", "swap", "Swap channels");
    View* g = p->add<View>();
    g->row().gap(6).alignItems(1);
    g->add<Label>("Gain line: click the picture to add a dot, drag to move, right-click to remove", 1, Label::Mut)->grow();
    g->add<Button>("Clear", [this] { cdSet("gl", Value(), "Clear gain line"); });
  }

  void buildFades(View* p) {
    p->gap(10);
    View* r = p->add<View>();
    r->row().gap(10);
    double len = std::max(0.25, clip().get("len").num());
    fFi = dial(r, "Fade in", 0, len, 1 / 64.0, 0, [](double v) { return fmt("%.2f beats", v); }, [this](double v) { M().setClip(fId, {{"fi", N(v)}}, "Fade", true); });
    fFo = dial(r, "Fade out", 0, len, 1 / 64.0, 0, [](double v) { return fmt("%.2f beats", v); }, [this](double v) { M().setClip(fId, {{"fo", N(v)}}, "Fade", true); });
    const std::vector<std::pair<std::string, std::string>> shapes = {{"lin", "Straight"}, {"slow", "Slow start"}, {"fast", "Fast start"}, {"s", "S"}};
    auto apply = [this](bool in, const std::string& k) {
      double c = k == "slow" ? -0.5 : k == "fast" ? 0.5 : 0;
      M().setClip(fId, {{in ? "fic" : "foc", c ? N(c) : Value()}, {in ? "fis" : "fos", k == "s" ? B(true) : Value()}}, "Fade shape");
    };
    p->add<Label>("Fade in shape", 1, Label::Lab);
    fInShape = choiceRow(p, shapes, [apply](const std::string& k) { apply(true, k); });
    p->add<Label>("Fade out shape", 1, Label::Lab);
    fOutShape = choiceRow(p, shapes, [apply](const std::string& k) { apply(false, k); });
  }

  void buildWarp(View* p) {
    p->gap(10);
    View* r = p->add<View>();
    r->row().gap(6).alignItems(1);
    fWarpBtn = r->add<Button>("Warp", [this] {
      Value w = clip().get("warp");
      bool on = !fm::scene::truthy(w.get("on"));
      Value W = w.isObj() ? w : fm::emptyObj();
      W = fm::objWith(W, fm::key("on"), B(on));
      if (!W.get("mode").isStr()) W = fm::objWith(W, fm::key("mode"), Value::str("beats"));
      if (!W.get("pts").isArr() || W.get("pts").size() < 2) {  // the whole recording at the song tempo
        const double dur = clip().get("dur").num(), bpm = M().bpm();
        if (std::vector<fm::Value> P = M().plainWarp(fId); !P.empty()) W = fm::objWith(W, fm::key("pts"), fm::makeArr(std::move(P)));
        else {
        fm::ObjBuilder a, b;
        a.set(fm::key("s"), N(0)); a.set(fm::key("b"), N(0));
        b.set(fm::key("s"), N(dur)); b.set(fm::key("b"), N(dur * bpm / 60));
        W = fm::objWith(W, fm::key("pts"), fm::makeArr({a.build(), b.build()}));
        }
      }
      M().setClip(fId, {{"warp", W}}, on ? "Warp" : "Warp off");
    });
    fWarpInfo = r->add<Label>("", 1, Label::Mut);
    p->add<Label>("Mode", 1, Label::Lab);
    fWarpMode = choiceRow(p, {{"smooth", "Smooth"}, {"beats", "Beats"}, {"pitch", "Re-Pitch"}, {"cx", "Complex"}}, [this](const std::string& k) {
      Value w = clip().get("warp");
      M().setClip(fId, {{"warp", fm::objWith(w.isObj() ? w : fm::emptyObj(), fm::key("mode"), Value::str(k == "smooth" ? "" : k))}}, "Warp mode");
    });
    p->add<Label>("Warp markers are moved on the clip in the arrangement. Warp alone is rendered by the arrangement; with clip devices on, their render warps too.", 1, Label::Mut)->lines(2);
  }

  SliceSet slices() const { return fFx.model().job(clip()).sl; }
  void setSlices(const SliceSet& s, const char* label) { cdSet("sl", sliceValue(s), label); }
  void buildSlices(View* p) {
    p->gap(8);
    View* r = p->add<View>();
    r->row().gap(6).alignItems(1);
    fSliceOn = r->add<Button>("Slice it", [this] { SliceSet s = slices(); s.on = !s.on; setSlices(s, s.on ? "Slice" : "Slices off"); });
    r->add<Label>("Cut at", 1, Label::Lab);
    fBy = choiceRow(r, {{"hits", "Hits"}, {"grid", "Grid"}, {"bars", "Bars"}}, [this](const std::string& k) { SliceSet s = slices(); s.by = k; s.on = true; setSlices(s, "Slice by"); });
    View* g = p->add<View>();
    g->row().gap(6).alignItems(1);
    g->add<Label>("Grid", 1, Label::Lab);
    fGrid = choiceRow(g, {{"0.25", "1/16"}, {"0.5", "1/8"}, {"1", "1/4"}, {"2", "1/2"}, {"4", "1 bar"}}, [this](const std::string& k) { SliceSet s = slices(); s.gr = std::atof(k.c_str()); setSlices(s, "Slice grid"); });
    g->add<Label>("Bars", 1, Label::Lab);
    fBars = choiceRow(g, {{"1", "1"}, {"2", "2"}, {"4", "4"}}, [this](const std::string& k) { SliceSet s = slices(); s.n = std::atoi(k.c_str()); setSlices(s, "Slice bars"); });
    View* sh = p->add<View>();
    sh->row().gap(8).alignItems(1);
    fAmt = dial(sh, "Amount", 0, 1, 0.01, 0.5, [](double v) { return fmt("%.0f %%", v * 100); }, [this](double v) {
      SliceSet s = slices(); s.amt = v; cdSet("sl", sliceValue(s), "Shuffle amount", true);
    });
    sh->add<Button>("Shuffle", [this] { shuffle(); });
    sh->add<Button>("Reset order", [this] { SliceSet s = slices(); s.p.clear(); setSlices(s, "Reset slice order"); });
    sh->add<Button>("To drum pads", [this] { fFx.toDrumPads(fId); });
    fSlotLabel = p->add<Label>("Click a \"Plays as\" tile to change that slot", 1, Label::Mut);
    View* e = p->add<View>();
    e->row().gap(3).wrap();
    auto pad = [this](const char* label, std::function<void(SlicePad&)> f) {
      return [this, f] {
        SliceSet s = slices();
        auto cuts = sliceCount();
        s.p = playOrder(s, cuts);
        if (fSlot < 0 || fSlot >= (int)s.p.size()) return;
        f(s.p[fSlot]);
        s.on = true;
        setSlices(s, "Edit slice");
      };
    };
    e->add<Button>("Reverse", pad("r", [](SlicePad& d) { d.r = !d.r; }));
    e->add<Button>("Mute", pad("m", [](SlicePad& d) { d.m = !d.m; }));
    e->add<Button>("Stutter", pad("x", [](SlicePad& d) { d.x = d.x >= 4 ? 1 : d.x * 2; }));
    e->add<Button>("−1 st", pad("st", [](SlicePad& d) { d.st = std::max(-24.0, d.st - 1); }));
    e->add<Button>("+1 st", pad("st", [](SlicePad& d) { d.st = std::min(24.0, d.st + 1); }));
    e->add<Button>("−3 dB", pad("g", [](SlicePad& d) { d.g = std::max(-60.0, d.g - 3); }));
    e->add<Button>("+3 dB", pad("g", [](SlicePad& d) { d.g = std::min(12.0, d.g + 3); }));
    e->add<Button>("Next slice", pad("i", [this](SlicePad& d) { d.i = (d.i + 1) % std::max(1, sliceCount()); }));
  }
  int sliceCount() {
    auto src = M().source(txt(clip().get("buf")));
    if (!src) return 0;
    ClipJob j = M().job(clip());
    Buf u = src->slice((size_t)std::llround(j.offSec() * src->sr), (size_t)std::llround(j.lenSec() * src->sr));
    return (int)sliceCuts(u, j).size();
  }
  void shuffle() {
    SliceSet s = slices();
    int n = sliceCount();
    s.seed = s.seed * 1103515245 + 12345;
    if (s.amt <= 0) s.amt = 0.5;
    std::vector<SlicePad> base = playOrder(SliceSet{}, n);  // shuffle the plain order, keep each slot's edits
    std::vector<SlicePad> cur = playOrder(s, n), sh = shuffled(base, s.seed, s.amt);
    for (size_t k = 0; k < cur.size() && k < sh.size(); ++k) cur[k].i = sh[k].i;
    s.p = cur;
    s.on = true;
    setSlices(s, "Shuffle slices");
  }
  void syncSlot() {
    if (fSlot < 0) { fSlotLabel->setText("Click a \"Plays as\" tile to change that slot"); return; }
    SliceSet s = slices();
    std::vector<SlicePad> p = playOrder(s, sliceCount());
    if (fSlot >= (int)p.size()) { fSlot = -1; syncSlot(); return; }
    const SlicePad& d = p[fSlot];
    fSlotLabel->setText("Slot " + std::to_string(fSlot + 1) + " plays slice " + std::to_string(d.i + 1) + (d.r ? ", reversed" : "") + (d.m ? ", muted" : "") +
                        (d.x > 1 ? ", stutter x" + std::to_string(d.x) : "") + (d.st != 0 ? fmt(", %+.0f st", d.st) : "") + (d.g != 0 ? fmt(", %+.0f dB", d.g) : ""));
  }

  std::string fxSig() const {
    std::string s;
    for (auto& f : chain()) s += f.id + "/" + f.type + ";";
    return s;
  }
  std::vector<FxSpec> chain() const { return fFx.model().job(clip()).fx; }
  void setChain(const std::vector<FxSpec>& c, const char* label, bool live = false) { cdSet("fx", c.empty() ? Value() : fxValue(c), label, live); }
  // the panels hold what the song says: new ones when the devices changed, otherwise their values in place
  void syncChain() {
    std::vector<dev::DeviceState> st = fxStates(chain());
    std::string sig = fxSig();
    if (sig != fFxSig) { fFxSig = sig; fChain->setDevices(st); return; }
    for (auto& s : st) if (dev::DevicePanel* p = fChain->panel(s.id); p && !fOwnEdit) p->setState(s);
  }
  void addFxMenu() {
    SkRect r = fChain->winRect();
    openMenu(*window(), clipFxMenu([this](const std::string& t) { auto c = chain(); c.push_back(makeFx(t)); setChain(c, "Add Clip FX"); }), {std::min(r.right() - 160, r.left() + 40), r.top() + 40});
  }
  void buildFx() {
    View* p = fFxPage;
    p->gap(8);
    View* add = p->add<View>();
    add->row().gap(4).alignItems(1);
    add->add<Label>("Add", 1, Label::Lab);
    for (auto [t, name] : {std::pair{"eq", "EQ"}, {"comp", "Compressor"}, {"reverb", "Reverb"}, {"delay", "Delay"}})
      add->add<Button>(name, [this, t = std::string(t)] { auto c = chain(); c.push_back(makeFx(t)); setChain(c, "Add Clip FX"); });
    add->add<Button>("Clear", [this] { setChain({}, "Clear Clip FX"); });
    add->add<Button>("More…", [this] { addFxMenu(); })->tip = "Every other effect";
    fHost.browse = [this](bool) { addFxMenu(); };
    fHost.remove = [this](const std::string& id) {
      auto c = chain();
      c.erase(std::remove_if(c.begin(), c.end(), [&](const FxSpec& f) { return f.id == id; }), c.end());
      setChain(c, "Remove Clip FX");
    };
    fHost.changed = [this](const dev::DeviceState& s, const std::string& key) {
      auto c = chain();
      if (!putFxState(c, s)) return;
      const bool live = key != "on" && key != "preset" && key.rfind("c:", 0) != 0;
      if (!live && fGestureEnd >= 0) { fGestureEnd = -1; M().endGesture(); }
      fOwnEdit = true;  // the panel that asked already shows it
      setChain(c, key == "on" ? "Clip FX on/off" : "Clip FX", live);
      fOwnEdit = false;
      if (live) { fGestureEnd = now() + 0.4; wakeAt(fGestureEnd); }
    };
    fChain = p->add<dev::DeviceChain>(&fHost);
    fChain->height(228);
    syncChain();
    // the Clip out tile: Tail, Ring out, Commit, Copy chain, Paste
    View* out = p->add<View>();
    out->row().gap(6).alignItems(1);
    fTail = dial(out, "Tail", 0, 8, 0.25, 0, [](double v) { return fmt("%.2f beats", v); }, [this](double v) { cdSet("tail", v ? N(v) : Value(), "Clip FX tail", true); });
    out->add<Button>("Ring out", [this] {
      Value c = clip();
      double tail = cd().get("tail").num(), ring = cd().get("ring").num();
      if (tail <= 0) { fFx.model().notify("Set a Tail first: Ring out makes the clip that much longer", 1); return; }
      Value d = fm::objWith(c.get("cd"), fm::key("ring"), N(tail));
      M().setClip(fId, {{"len", N(c.get("len").num() - ring + tail)}, {"cd", d}}, "Ring out");
    });
    fCommit = out->add<Button>("Commit", [this] {
      if (clip().get("cdu").isObj()) uncommit(M(), fId);
      else if (!commit(M(), fId, fFx.dir())) fFx.model().notify("Nothing to commit: the clip plays its recording", 1);
    });
    out->add<Button>("Copy chain", [this] { copyChain(M(), fId); });
    out->add<Button>("Paste", [this] {
      std::vector<std::string> ids = M().selection();
      if (std::find(ids.begin(), ids.end(), fId) == ids.end()) ids.push_back(fId);
      if (!pasteChain(M(), ids)) fFx.model().notify("Copy a Clip FX chain first", 1);
    });
  }

  void sync() {
    Value c = clip();
    if (!c.isObj()) return;
    ClipJob j = M().job(c);
    fSt->set(j.st); fCt->set(j.ct); fFm->set(j.fm); fGain->set(j.gain);
    fFi->set(j.fi); fFo->set(j.fo);
    for (auto& [k, b] : fToggles) b->setOn(fm::scene::truthy(c.get("cd").get(k)));
    auto shape = [](double cv, bool s) { return s ? "s" : cv < 0 ? "slow" : cv > 0 ? "fast" : "lin"; };
    fInShape.set(shape(j.fic, j.fis));
    fOutShape.set(shape(j.foc, j.fos));
    fWarpBtn->setOn(j.warp.on);
    fWarpMode.set(j.warp.mode.empty() || j.warp.mode == "smooth" ? "smooth" : j.warp.mode == "repitch" ? "pitch" : j.warp.mode);
    fWarpInfo->setText(j.warp.on ? std::to_string(j.warp.pts.size()) + " warp markers" : "Off: the clip plays at its recorded speed");
    fSliceOn->setOn(j.sl.on);
    fBy.set(j.sl.by);
    fGrid.set(fmt("%g", j.sl.gr));
    fBars.set(std::to_string(j.sl.n));
    fAmt->set(j.sl.amt);
    if (fTail) fTail->set(j.tail);
    if (fChain && fxSig() == fFxSig) syncChain();
    if (fCommit) fCommit->setText(c.get("cdu").isObj() ? "Uncommit" : "Commit");
    syncSlot();
    // render state
    const RenderCache::State* s = fFx.cache().state(fId);
    bool need = needsRender(j);
    fStatus->setText(!need ? "plays the recording" : fFx.cache().rendering(fId) ? "rendering…" : s && !s->playing.empty() ? "● rendered" : "waiting");
    fPic->refresh();
  }

  std::shared_ptr<ClipFx> fKeep;  // a closed panel is freed a frame later: the controller stays until then
  ClipFx& fFx;
  std::string fId;
  Label* fStatus = nullptr;
  ClipPicture* fPic = nullptr;
  Tabs* fTabs = nullptr;
  View* fFxPage = nullptr;
  RangeDial *fSt = nullptr, *fCt = nullptr, *fFm = nullptr, *fGain = nullptr, *fFi = nullptr, *fFo = nullptr, *fAmt = nullptr, *fTail = nullptr;
  std::vector<std::pair<std::string, Button*>> fToggles;
  Choice fInShape, fOutShape, fWarpMode, fBy, fGrid, fBars;
  Button *fWarpBtn = nullptr, *fSliceOn = nullptr, *fCommit = nullptr;
  Label *fWarpInfo = nullptr, *fSlotLabel = nullptr;
  dev::DeviceHost fHost;
  dev::DeviceChain* fChain = nullptr;
  double fGestureEnd = -1;
  bool fOwnEdit = false;
  std::string fFxSig = "?";
  int fSlot = -1;
  bool fRebuild = false;
};

// ======================================================================= Strip silence (#cdmWin)

namespace {
// the first clip's wave: bright what stays, red what goes, the threshold as two yellow lines
class StripPic : public View {
 public:
  StripPic(const StripClip& c, const StripOpts& o) : fC(c), fO(o) { height(110); clips = true; }
  void paint(SkCanvas* c, const Ctx&) override {
    const float W = bounds().width(), H = bounds().height(), mid = H / 2;
    const auto keep = stripKeep(fC, fO);
    const double sec = std::max(1e-6, fC.seconds);
    c->drawRect(bounds(), fillP(pageC(0xff0a0c13)));
    c->drawRect(bounds(), fillP(0x38ff5a5a));
    auto x = [&](double s) { return (float)(s / sec) * W; };
    for (auto& [a, b] : keep) {
      const SkRect r = SkRect::MakeLTRB(x(a), 0, x(b), H);
      c->drawRect(r, fillP(pageC(0xff0f1118)));
      c->drawRect(r, fillP(0x12ffffff));
    }
    const size_t n = fC.peak.size();
    size_t k = 0;
    for (int i = 0; i < (int)W; ++i) {
      const size_t a = (size_t)(i / W * n), b = std::max(a + 1, (size_t)((i + 1) / W * n));
      float m = 0;
      for (size_t q = a; q < b && q < n; ++q) m = std::max(m, fC.peak[q]);
      const double s = (i + .5) / W * sec;
      while (k < keep.size() && keep[k].second < s) ++k;
      const float h = std::max(.5f, std::min(1.f, m) * mid * .95f);
      c->drawRect(SkRect::MakeXYWH((float)i, mid - h, 1, 2 * h), fillP(k < keep.size() && s >= keep[k].first ? 0xe6ffffff : 0x4dffffff));
    }
    const float t = (float)dbToGain(fO.thrDb) * mid * .95f;
    c->drawRect(SkRect::MakeXYWH(0, mid - t, W, 1), fillP(0xccffc850));
    c->drawRect(SkRect::MakeXYWH(0, mid + t, W, 1), fillP(0xccffc850));
    for (auto& [a, b] : keep) {
      c->drawRect(SkRect::MakeXYWH(x(a), 0, 1.5f, H), fillP(0xff7fe0a0));
      c->drawRect(SkRect::MakeXYWH(x(b) - 1.5f, 0, 1.5f, H), fillP(0xff7fe0a0));
    }
  }
  std::string describe() const override { return "strip silence picture"; }

 private:
  const StripClip& fC;
  const StripOpts& fO;
};

class StripWin : public Win {
 public:
  StripWin(ClipFx& fx, std::vector<StripClip> clips) : Win(500), fKeep(fx.shared_from_this()), fFx(fx), fClips(std::move(clips)) {
    header(fClips.size() > 1 ? "Strip silence \u00b7 " + std::to_string(fClips.size()) + " clips" : "Strip silence");
    fPic = add<StripPic>(fClips[0], fO);
    fInfo = add<Label>("", 2, Label::Lab);
    View* r = add<View>();
    r->row().gap(12);
    auto mk = [&](const char* n, double lo, double hi, double step, double* dst, std::function<std::string(double)> show) {
      auto* d = r->add<RangeDial>(n, lo, hi, step, std::move(show));
      d->def(*dst);
      d->set(*dst);
      d->onChange = [this, d, dst](float t) { *dst = d->val(t); update(); };
    };
    auto ms = [](double v) { return fmt("%.0f ms", v * 1000); };
    mk("Threshold", -80, -10, 1, &fO.thrDb, [](double v) { return fmt("%.0f dB", v); });
    mk("Min silence", .02, 2, .01, &fO.minSilence, ms);
    mk("Pad before", 0, .2, .005, &fO.pad, ms);
    mk("Pad after", 0, .5, .005, &fO.padAfter, ms);
    mk("Min sound", .002, 1, 0, &fO.minSound, ms);
    View* b = add<View>();
    b->row().gap(6).justify(2);
    b->add<Button>("Cancel", [this] { window()->closeLayer(this); });
    b->add<Button>("Strip", [this] {
      const StripResult R = stripApply(fFx.model(), fClips, fO);
      fFx.model().notify(R.cut ? "Removed " + std::to_string(R.cut) + (R.cut == 1 ? " silent part (" : " silent parts (") + fmt("%.1f s).", R.seconds)
                         : R.allSilent ? "That clip is all silence at this threshold, so nothing was removed." : "No silence found at these settings.", 1);
      window()->closeLayer(this);
    })->setOn(true);
    update();
  }
  void update() {
    const auto k = stripKeep(fClips[0], fO);
    double kept = 0;
    for (auto& [a, b] : k) kept += b - a;
    fInfo->setText(k.empty() ? "Everything is quieter than the threshold."
                             : std::to_string(k.size()) + (k.size() == 1 ? " part kept, " : " parts kept, ") + fmt("%.1f s removed", fClips[0].seconds - kept) + (fClips.size() > 1 ? " (first clip shown)" : ""));
    fPic->invalidate();
  }
  std::string describe() const override { return "Strip silence"; }
  std::shared_ptr<ClipFx> fKeep;
  ClipFx& fFx;
  std::vector<StripClip> fClips;
  StripOpts fO;
  StripPic* fPic = nullptr;
  Label* fInfo = nullptr;
};

class BounceWin : public Win {
 public:
  BounceWin(ClipFx& fx, std::vector<std::string> ids, bool consolidate) : Win(420), fKeep(fx.shared_from_this()), fFx(fx), fIds(std::move(ids)) {
    fO.consolidate = consolidate;
    header("Bounce");
    add<Label>(std::to_string(fIds.size()) + (fIds.size() == 1 ? " audio clip selected" : " audio clips selected"), 2, Label::Lab);
    fMode = choiceRow(this, {{"place", "Bounce in place"}, {"cons", "Consolidate"}}, [this](const std::string& k) { fO.consolidate = k == "cons"; sync(); });
    View* r = add<View>();
    r->row().gap(8).alignItems(1);
    fLevel = r->add<Button>("Include gain and fades", [this] { fO.withLevel = !fO.withLevel; sync(); });
    fInfo = add<Label>("", 1, Label::Mut);
    fInfo->lines(2);
    View* b = add<View>();
    b->row().gap(6).justify(2);
    b->add<Button>("Cancel", [this] { window()->closeLayer(this); });
    b->add<Button>("Bounce", [this] {
      int n = bounce(fFx.model(), fIds, fFx.dir(), fO);
      fFx.model().notify(n ? (fO.consolidate ? "Consolidated into one clip" : "Bounced " + std::to_string(n) + (n == 1 ? " clip" : " clips")) : "Nothing was bounced", n ? 1 : 2);
      window()->closeLayer(this);
    })->setOn(true);
    sync();
  }
  void sync() {
    fMode.set(fO.consolidate ? "cons" : "place");
    fLevel->setOn(fO.withLevel || fO.consolidate);
    fInfo->setText(fO.consolidate ? "The clips of the track become one clip from the first start to the last end, with their devices, gain and fades."
                                  : "Each clip becomes new audio with its clip devices baked in; the old settings go with Undo.");
  }
  std::string describe() const override { return "Bounce"; }
  std::shared_ptr<ClipFx> fKeep;
  ClipFx& fFx;
  std::vector<std::string> fIds;
  BounceOpts fO;
  Choice fMode;
  Button* fLevel = nullptr;
  Label* fInfo = nullptr;
};
}  // namespace

// ======================================================================= ClipFx

ClipFx::ClipFx(Window& w, std::unique_ptr<ClipModel> m, std::string dir) : fW(w), fM(std::move(m)), fDir(std::move(dir)) {
  fCache = std::make_unique<RenderCache>(*fM, fDir);
}
ClipFx::~ClipFx() = default;

void ClipFx::selectTab(int i) { if (fPanel) fPanel->tabs()->select(i); }

void ClipFx::newSong() {
  fCache->forget();
  if (fPanel) { fW.closeLayer(fPanel); fPanel = nullptr; }
}

void ClipFx::songChanged() {
  fCache->changed(fW.now());
  if (fPanel) fPanel->changed();
  if (onChanged) onChanged();
  if (wake && (fCache->nextDue() >= 0)) wake();
}

bool ClipFx::tick(double now) {
  const int had = fCache->renders;
  bool busy = fCache->poll(now);
  if (onChanged && fCache->renders != had) onChanged();
  return busy;
}

View* ClipFx::openPanel(const std::string& id, SkPoint at) {
  Value c = fM->clip(id);
  if (!c.isObj() || c.get("notes").isArr()) { fM->notify("Select an audio clip first", 1); return nullptr; }
  if (fPanel) fW.closeLayer(fPanel);
  auto p = std::make_unique<ClipPanel>(*this, id);
  fPanel = p.get();
  return fW.openLayer(std::move(p), at, false, false);
}

View* ClipFx::openStrip(const std::string& id) {
  // the selected audio clips when this one is among them, else this one
  std::vector<std::string> ids = fM->selection();
  if (ids.size() < 2 || std::find(ids.begin(), ids.end(), id) == ids.end()) ids = {id};
  else std::stable_partition(ids.begin(), ids.end(), [&](const std::string& q) { return q == id; });
  std::vector<StripClip> c = stripRead(*fM, ids);
  if (c.empty()) { fM->notify("Select an audio clip first", 1); return nullptr; }
  return fW.openLayer(std::make_unique<StripWin>(*this, std::move(c)), {120, 120}, true, true);
}

View* ClipFx::openBounce(std::vector<std::string> ids, bool consolidate) {
  std::vector<std::string> audio;
  for (auto& id : ids) { Value c = fM->clip(id); if (c.isObj() && !c.get("notes").isArr()) audio.push_back(id); }
  if (audio.empty()) { fM->notify("Select audio clips to bounce", 1); return nullptr; }
  return fW.openLayer(std::make_unique<BounceWin>(*this, audio, consolidate), {140, 140}, true, true);
}

std::string ClipFx::firstAudioSelected() const {
  for (auto& id : fM->selection()) { Value c = fM->clip(id); if (c.isObj() && !c.get("notes").isArr()) return id; }
  return "";
}

bool ClipFx::toDrumPads(const std::string& id) {
  Value c = fM->clip(id);
  ClipJob j = fM->job(c);
  auto src = fM->source(j.buf);
  if (!src) { fM->notify("This clip's audio is not ready yet", 2); return false; }
  Buf u = src->slice((size_t)std::llround(j.offSec() * src->sr), (size_t)std::llround(j.lenSec() * src->sr));
  std::vector<size_t> cuts = sliceCuts(u, j);
  Value t = drumPadsTrack(j, cuts, u.frames(), u.sr, fM->trackColor(id));
  bool ok = fM->addTrack(t, "To drum pads");
  if (ok) fM->notify("Drum kit made with " + std::to_string(std::min<size_t>(16, cuts.size())) + " slices and a clip that plays them. Undo takes it back.", 1);
  return ok;
}

void ClipFx::menuItems(const std::string& id, std::vector<ui::MenuItem>& items) {
  Value c = fM->clip(id);
  if (!c.isObj() || c.get("notes").isArr()) return;
  items.push_back({"-"});
  ui::MenuItem dev; dev.label = "Audio Clip device…"; dev.run = [this, id] { openPanel(id); }; items.push_back(dev);
  ui::MenuItem ed; ed.label = "Edit audio";
  auto kid = [&](const std::string& l, std::function<void()> f) { ui::MenuItem m; m.label = l; m.run = std::move(f); ed.kids.push_back(m); };
  kid("Strip silence…", [this, id] { openStrip(id); });
  kid("Bounce in place…", [this, id] { auto s = fM->selection(); if (s.empty()) s = {id}; openBounce(s, false); });
  kid("Consolidate…", [this, id] { auto s = fM->selection(); if (s.empty()) s = {id}; openBounce(s, true); });
  kid("Slice to drum pads", [this, id] { toDrumPads(id); });
  if (c.get("cdu").isObj()) kid("Uncommit clip devices", [this, id] { uncommit(*fM, id); });
  if (hasChain()) kid("Paste Clip FX", [this, id] { auto s = fM->selection(); if (s.empty()) s = {id}; pasteChain(*fM, s); });
  items.push_back(ed);
}

namespace {
GainGeo lineGeo(const Value& clip, const SkRect& body, double x0, double ppb) {
  const double off = clip.get("off").num();
  return {x0, ppb, off, off + clip.get("len").num(), body.top(), body.height()};
}
std::vector<GainPt> lineOf(const Value& clip) {  // only the line: this runs for every clip that is painted
  const Value gl = clip.get("cd").get("gl");
  std::vector<GainPt> g;
  if (gl.isArr()) for (size_t i = 0; i < gl.size(); ++i) g.push_back({gl.at(i).get("x").num(), gl.at(i).get("v").num(), gl.at(i).get("c").num()});
  std::stable_sort(g.begin(), g.end(), [](const GainPt& a, const GainPt& b) { return a.x < b.x; });
  return g;
}
}  // namespace

void ClipFx::drawOnClip(SkCanvas* c, const Ctx& x, const std::string& id, const SkRect& body, float x0, float ppb) {
  const Value v = fM->clip(id), gl = v.get("cd").get("gl");
  const bool has = gl.isArr() && gl.size() > 0, hot = fDrawing && isHot && isHot(id);
  if ((!has && !hot) || body.height() < 12 || body.width() < 6 || v.get("notes").isArr()) return;
  const SkRect clip = c->getLocalClipBounds();
  drawGainLine(c, x, lineOf(v), lineGeo(v, body, x0, ppb), std::max(body.left(), clip.left()), std::min(body.right(), clip.right()), hot, fGainClip == id ? fGain.dot() : -1);
}

void ClipFx::setDrawing(bool on) {
  if (fDrawing == on) return;
  if (fGain.held()) { fGain.release(); fM->endGesture(); }
  fDrawing = on;
  if (on) fM->notify("Gain line: click a clip\u2019s line to add a dot, drag dots, draw with a drag. Double-click or Alt-click removes a dot, Shift-drag the line bends it. Esc ends.", 0);
  if (onChanged) onChanged();
  if (repaintClip) repaintClip("");
}

bool ClipFx::gainGesture(int phase, const std::string& id, SkPoint p, const SkRect& body, uint32_t mods, int clicks) {
  if (phase == 0 && (!fDrawing || !body.contains(p.x(), p.y()) || p.x() < body.left() + 5 || p.x() > body.right() - 5)) return false;
  const Value v = fM->clip(id);
  if (!v.isObj() || v.get("notes").isArr()) return false;
  if (phase == 0) fGainClip = id;
  if (phase == 2) { fGain.release(); fM->endGesture(); if (repaintClip) repaintClip(id); return true; }
  const GainGeo G = lineGeo(v, body, body.left(), body.width() / std::max(1e-9, v.get("len").num()));
  auto put = [&](const std::vector<GainPt>& g, bool live) { setCd(*fM, id, {{"gl", g.empty() ? Value() : gainLineValue(g)}}, "Gain line", live); };
  if (phase == 0) fGain.press(lineOf(v), G, p, mods, clicks, put); else fGain.drag(lineOf(v), G, p, mods, put);
  if (repaintClip) repaintClip(id);
  return true;
}

}  // namespace fn::clipfx
