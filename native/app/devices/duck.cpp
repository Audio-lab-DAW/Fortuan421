// Fortuan Native: the Ducker's live picture and its sidechain window (see duck.h).
#include "devices/duck.h"
#include "devices/note_lengths.h"
#include "core/ui/flat.h"

#include <algorithm>
#include <cmath>

#include "core/text.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "core/ui/win_tab.h"
#include "modules/skparagraph/include/Paragraph.h"

namespace fn::dev {
using namespace fn::ui;

namespace {
constexpr float kFloorDb = -60;
float toDb(float v) { return v > 1e-6f ? 20 * std::log10(v) : -120.f; }
SkPaint fill(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint pen(SkColor c, float w) { SkPaint p = fill(c); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(w); p.setStrokeJoin(SkPaint::kRound_Join); return p; }
std::string dbText(float v) { char b[24]; std::snprintf(b, sizeof b, "%s%.1f dB", v < -0.05f ? "\xE2\x88\x92" : "", std::fabs(v)); return b; }
std::string choice(const DeviceState& s, const char* k, const char* def) { auto it = s.s.find(k); return it == s.s.end() || it->second.empty() ? def : it->second; }
bool isOn(const DeviceState& s, const char* k) { const std::string v = choice(s, k, ""); return v == "1" || v == "true"; }
}  // namespace

// ------------------------------------------------------------------------------------------------- the picture
void DuckGraph::put(int count, float k, float g, double now) {
  for (int i = 0; i < std::clamp(count, 1, 16); ++i) {
    fK[fAtI] = toDb(k);
    fG[fAtI] = std::max(kFloorDb, toDb(g));
    fAtI = (fAtI + 1) % N;
    fHave = std::min(N, fHave + 1);
  }
  fAt = now;
  fLive = true;
}

bool DuckGraph::step(double now) {
  if (fLive && !live(now)) { fLive = false; fHave = 0; }
  return fLive;
}

float DuckGraph::duckDb() const { return fLive && fHave ? fG[(fAtI + N - 1) % N] : 0; }
float DuckGraph::mostDb() const {
  float m = 0;
  for (int i = 1; i <= fHave; ++i) m = std::min(m, fG[(fAtI + N - i) % N]);
  return fLive ? m : 0;
}

double DuckGraph::gainAfter(const DeviceState& s, const DeviceDef& d, double ms) {
  // the envelope of native/engine/core/dev_nb.h (Duck) for one short, loud hit
  const double at = s.get(d, "at"), hd = s.get(d, "hd"), rl = std::max(1.0, s.get(d, "rl")), amt = std::clamp(s.get(d, "amt") / 100, 0.0, 1.0);
  const double t = ms + s.get(d, "la");
  double e = 0;
  if (t >= 0) e = t < at ? t / std::max(1e-6, at) : t < at + hd ? 1 : std::max(0.0, 1 - (t - at - hd) / rl);
  return 1 - amt * std::pow(e, std::exp2(s.get(d, "cv") / 100 * 1.5));
}

void DuckGraph::lines(SkCanvas* c, const SkRect& r) const {
  if (!fLive || !fHave) return;
  auto y = [&](float db) { return r.top() + r.height() * std::clamp(db / kFloorDb, 0.f, 1.f); };
  auto X = [&](int i) { return r.right() - r.width() * (fHave - 1 - i) / float(N - 1); };
  auto at = [&](const float* v, int i) { return v[(fAtI + N - fHave + i) % N]; };
  SkPathBuilder k, g;
  k.moveTo(X(0), r.bottom());
  for (int i = 0; i < fHave; ++i) {
    k.lineTo(X(i), y(at(fK, i)));
    i ? g.lineTo(X(i), y(at(fG, i))) : g.moveTo(X(i), y(at(fG, i)));
  }
  k.lineTo(X(fHave - 1), r.bottom()).close();
  c->drawPath(k.detach(), fill(withAlpha(src.color, 0.45f)));
  SkPath line = g.detach();
  SkPathBuilder f(line);
  f.lineTo(X(fHave - 1), r.top()).lineTo(X(0), r.top()).close();
  c->drawPath(f.detach(), fill(withAlpha(own.color, 0.14f)));
  c->drawPath(line, pen(own.color, 1.8f));
}

void DuckGraph::draw(SkCanvas* c, const SkRect& r, const PicArgs& a, float rightInset) {
  const float T = r.top() + 20, B = r.bottom() - 4, H = B - T, W = r.width();
  const SkColor ink = a.th.ink;
  auto y = [&](float db) { return T + H * std::clamp(db / kFloorDb, 0.f, 1.f); };
  auto label = [&](const std::string& t, SkColor col, float x, float top, float w, bool right) {
    if (!a.text || w < 10) return;
    fn::TextStyle st;
    st.size = a.th.fs1;
    st.color = col;
    st.weight = 600;
    st.align = right ? 2 : 0;
    st.maxLines = 1;
    a.text->layout(t, st, w)->paint(c, x, top);
  };
  c->save();
  c->clipRect(r);
  if (!fLive) {  // one duck after a hit
    const double before = std::max(20.0, a.s.get(a.d, "la") * 2), len = before + (a.s.get(a.d, "at") + a.s.get(a.d, "hd") + a.s.get(a.d, "rl")) * 1.12;
    auto X = [&](double ms) { return r.left() + W * float((ms + before) / len); };
    auto Y = [&](double g) { return T + 4 + (H - 20) * float(1 - g); };
    SkPathBuilder p;
    const int n = std::max(40, (int)(W / 2));
    for (int i = 0; i <= n; ++i) {
      const double ms = len * i / n - before;
      const float px = X(ms), py = Y(gainAfter(a.s, a.d, ms));
      i ? p.lineTo(px, py) : p.moveTo(px, py);
    }
    SkPath line = p.detach();
    SkPathBuilder f(line);
    f.lineTo(r.right(), T + 4).lineTo(r.left(), T + 4).close();
    c->drawPath(f.detach(), fill(withAlpha(own.color, 0.14f)));
    c->drawPath(line, pen(own.color, 2));
    const float hx = X(0);
    c->drawLine(hx, T, hx, B, pen(withAlpha(src.color, 0.8f), 1.5f));
    const double end = a.s.get(a.d, "at") + a.s.get(a.d, "hd");
    for (double m : {end, end + a.s.get(a.d, "rl")}) {
      const float mx = X(m - a.s.get(a.d, "la"));
      c->drawLine(mx, B - 14, mx, B, pen(withAlpha(ink, 0.3f), 1));
    }
    char ms[32];
    std::snprintf(ms, sizeof ms, "%.0f ms", end + a.s.get(a.d, "rl"));
    label(src.name.empty() ? "No trigger yet: choose a track" : src.name + " hits", src.name.empty() ? withAlpha(ink, 0.7f) : src.color, r.left() + 6, r.top() + 3, W - rightInset - 10, false);
    label(ms, withAlpha(ink, 0.5f), r.left(), B - 13, X(end + a.s.get(a.d, "rl")) - r.left() - 4, true);
    c->restore();
    return;
  }
  for (float db : {-12.f, -24.f, -36.f, -48.f}) c->drawLine(r.left(), y(db), r.right(), y(db), pen(withAlpha(ink, 0.07f), 1));
  lines(c, SkRect::MakeLTRB(r.left(), T, r.right(), B));
  SkPaint dash = pen(withAlpha(ink, 0.55f), 1);
  const SkScalar on[] = {4, 3};
  dash.setPathEffect(SkDashPathEffect::Make(on, 0));
  const float th = y((float)a.s.get(a.d, "th"));
  c->drawLine(r.left(), th, r.right(), th, dash);
  const float half = (W - rightInset) / 2;
  label(src.name.empty() ? "No trigger" : src.name, src.color, r.left() + 6, r.top() + 3, half - 8, false);
  label(own.name + " " + dbText(duckDb()), own.color, r.left() + half, r.top() + 3, half - 6, true);
  label("most " + dbText(mostDb()) + " in 4 s", withAlpha(ink, 0.5f), r.left(), B - 14, W - 6, true);
  c->restore();
}

// ------------------------------------------------------------------------------------------------- the window
class DuckWindow::Picture : public View {
 public:
  explicit Picture(DuckWindow* w) : fW(w) { screen = true; height(132); tip = "Stopped: the shape of one duck after a hit. Playing: the trigger filled, how far the track ducks as a line, the trigger level dashed"; }
  bool tick(double t) override {
    if (t - fDrawn < 1 / 31.0 || !window()->beat(t)) return true;  // at most 30 pictures a second, on the window's beat
    fDrawn = t;
    invalidate();
    return fW->fGraph.step(t);
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    c->drawRRect(cornered(bounds(), 8), fill(wellGround(0xff07080c)));
    fW->fGraph.draw(c, bounds(), PicArgs{fW->fD, fW->fS, fW->fD.color, x.th, false, nullptr, &x.text}, 0);
  }
  std::string describe() const override { return "ducker picture"; }
 private:
  DuckWindow* fW;
  double fDrawn = -1;
};

DuckWindow::DuckWindow(const DeviceDef& d, DeviceState s, DeviceHost* host) : fD(d), fS(std::move(s)), fHost(host) {
  outset = 10;
  width(372).padding(10).gap(8);
  ui::addFloatPill(this, "Sidechain", [this] { if (onClose) onClose(); }, [this] {
    return std::vector<ui::MenuItem>{{"Swap: the other way round", [this] { if (onSwap) onSwap(); }}, {"Show the track", [this] { if (onShow) onShow(); }}};
  });
  // who ducks for whom
  View* head = add<View>();
  head->row().alignItems(1).gap(6);
  fSrc = head->add<Button>("", [this] { const SkRect r = fSrc->winRect(); if (onPick) onPick({r.left(), r.bottom() + 2}); });
  fSrc->tip = "The trigger: every time this track plays, the other one ducks. Click to choose another track";
  auto* swap = head->add<Button>("\xE2\x87\x84", [this] { if (onSwap) onSwap(); });
  swap->tip = "Swap: the other way round, with the same settings";
  fOwn = head->add<Label>("", 2, Label::Ink, 700);
  fOwn->oneLine();
  head->add<View>()->grow(1);
  fPower = head->add<IconButton>(IconButton::Power, [this] {
    fS.on = !fS.on;
    sync();
    if (fHost->changed) fHost->changed(fS, "on");
  }, "Pause the ducking or turn it back on");
  fPower->width(22).height(22);
  fPower->lit = d.color;
  fSays = add<Label>("", 1, Label::Lab);
  fPic = add<Picture>(this);

  auto section = [this](const char* name, const char* sub) {
    View* r = add<View>();
    r->row().alignItems(1).gap(6);
    r->add<Label>(name, 2, Label::Ink, 600);
    if (*sub) r->add<Label>(sub, 1, Label::Mut);
    r->add<View>()->grow(1);
    return r;
  };
  View* much = section("How much", "");
  fPreset = much->add<Button>("Presets", [this] {
    std::vector<ui::MenuItem> items;
    std::string folder;
    for (auto& p : fD.presets) {
      if (p.twin >= 0) continue;
      if (p.folder != folder) {
        folder = p.folder;
        ui::MenuItem h{folder};
        h.head = true;
        items.push_back(std::move(h));
      }
      ui::MenuItem m{p.name, [this, &p] {
        fS.apply(fD, p);
        sync();
        if (fHost->changed) fHost->changed(fS, "preset");
      }};
      m.preview = m.run;  // the arrow keys play each preset at once
      m.check = true;
      m.checked = p.id == fS.preset;
      items.push_back(std::move(m));
    }
    const SkRect r = fPreset->winRect();
    openMenu(*window(), std::move(items), {r.left(), r.bottom() + 2});
  })->drop();
  fPreset->tip = "Ready-made settings for the ducking";
  addDials(this, {"amt", "cv", "th", "gain"});
  section("Timing", "after each hit");
  addDials(this, {"at", "hd", "rl", "la"});
  View* li = section("Listen to", "");
  fListen = static_cast<Label*>(li->add<Label>("", 1, Label::Mut));
  fHear = li->add<Button>("Hear it", [this] { set("ls", isOn(fS, "ls") ? "0" : "1"); });
  fHear->tip = "Hear only what triggers the ducking, to set Listen to and Focus. Click again to stop";
  View* parts = add<View>();
  parts->row().gap(4);
  struct Part { const char *k, *name, *tip; };
  for (const Part& p : {Part{"all", "All", "Listen to all of the trigger"}, Part{"low", "Lows", "Only its low end (kick, bass). Best for a kick"},
                        Part{"band", "Band", "Only one band around the Focus frequency, for a voice or a snare"}, Part{"high", "Highs", "Only its top (hats, snare)"},
                        Part{"spec", "Spectral", "32 bands: this track goes down only in the frequencies where the trigger plays, so a kick takes the bass out under itself and leaves the rest alone. Adds about 20 ms, which the other tracks wait for"}}) {
    const DeviceDef& D = fD;
    const ChoiceDef* ch = D.choice("fo");
    const bool have = ch && std::any_of(ch->opts.begin(), ch->opts.end(), [&](auto& o) { return o.first == p.k; });
    if (!have) continue;
    auto* b = parts->add<Button>(p.name, [this, k = std::string(p.k)] { set("fo", k); });
    b->tip = p.tip;
    fParts.push_back({p.k, b});
  }
  fFocus = add<View>();
  fFocus->row().alignItems(1).gap(10);
  addDials(fFocus, {"ff"});
  if (d.choice("bd")) {
    fBand = fFocus->add<Button>("Only this band", [this] { set("bd", isOn(fS, "bd") ? "0" : "1"); });
    fBand->tip = "On: only the band around the Focus frequency ducks, the rest of the track stays. Off: all of it ducks";
  }
  View* foot = add<View>();
  foot->row().gap(6);
  auto* rm = foot->add<Button>("Remove", [this] {
    auto gone = fHost->remove;
    const std::string id = fS.id;
    if (gone) gone(id);
  });
  rm->tip = "Remove the sidechain: takes the Ducker off this track. You can undo it";
  foot->add<View>()->grow(1);
  foot->add<Button>("Show device", [this] { if (onShow) onShow(); })->tip = "Show this Ducker among the devices of its track";
  sync();
}

void DuckWindow::addDials(View* to, std::initializer_list<const char*> keys) {
  DialRow* row = to->add<DialRow>();
  row->row().padding(4, 4).gap(2);
  if (keys.size() > 1) row->justify(3);
  for (const char* k : keys) {
    const ParamDef* q = fD.param(k);
    if (!q) continue;
    Dial* d = row->addDial(q->label, fD.color, 34);
    d->defaultValue = (float)q->toNorm(q->def);
    d->bipolar = q->lo < 0 && q->hi > 0;
    d->format = [this, q](float t) { const std::string n = noteText(fS, *q, t); return n.empty() ? q->format(q->fromNorm(t)) : n; };
    d->tip = q->label;
    d->onChange = [this, q](float t) {
      if (fSyncing) return;
      fS.v[q->k] = q->fromNorm(t);
      fS.nl.erase(q->k);
      fS.preset.clear();
      fPic->invalidate();
      if (fHost->changed) fHost->changed(fS, q->k);
    };
    d->onPress = [this, q] { if (fHost->touch) fHost->touch(fS, q->k, 0); };
    d->onRelease = [this, q] { if (fHost->touch) fHost->touch(fS, q->k, 2); };
    d->onMenu = [this, q](SkPoint at) { if (fHost->knobMenu) fHost->knobMenu(fS, q->k, at); };
    fDials.push_back({q->k, d});
  }
}

Dial* DuckWindow::dial(const std::string& k) const {
  for (auto& [n, d] : fDials) if (n == k) return d;
  return nullptr;
}

void DuckWindow::set(const std::string& k, const std::string& v) {
  fS.s[k] = v;
  if (k != "ls") fS.preset.clear();
  sync();
  if (fHost->changed) fHost->changed(fS, "c:" + k);
}

void DuckWindow::setState(const DeviceState& s) {
  std::string preset = s.preset.empty() && s.v == fS.v && s.s == fS.s ? fS.preset : s.preset;
  fS = s;
  fS.preset = std::move(preset);
  sync();
}

void DuckWindow::setTracks(const TrackLook& src, const TrackLook& own) {
  fGraph.src = src;
  fGraph.own = own;
  sync();
}

void DuckWindow::sync() {
  fSyncing = true;
  for (auto& [k, d] : fDials) {
    const ParamDef* q = fD.param(k);
    if (!d->held()) d->setValue((float)q->toNorm(fS.get(fD, k)));
    d->refresh();
  }
  const std::string src = fGraph.src.name, own = fGraph.own.name, fo = choice(fS, "fo", "all");
  fSrc->setText(src.empty() ? "Choose a trigger" : src);
  fSrc->label()->setColor(src.empty() ? flatPage(0xffcfd3db) : fGraph.src.color);
  fOwn->setText(own);
  fOwn->setColor(fGraph.own.color);
  fSays->setText(src.empty() ? "Choose the track that makes " + own + " duck" : fS.on ? own + " ducks every time " + src + " plays" : "Paused: " + own + " plays at full level");
  fListen->setText(src.empty() ? "" : "what part of " + src + " makes it duck");
  for (auto& [k, b] : fParts) b->setOn(k == fo);
  fHear->setOn(isOn(fS, "ls"));
  fHear->setText(isOn(fS, "ls") ? "Hearing it" : "Hear it");
  fFocus->setHidden(fo == "all" || fo == "spec");
  if (fBand) { fBand->setHidden(fo != "band" && !isOn(fS, "bd")); fBand->setOn(isOn(fS, "bd")); }
  fPower->on = fS.on;
  fPower->invalidate();
  fPic->invalidate();
  invalidate();
  fSyncing = false;
}

void DuckWindow::put(int count, float k, float g) {
  fGraph.put(count, k, g, now());
  fPic->animate();
}

void DuckWindow::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const float rad = winCorner(12);
  if (!x.th.flat) c->drawRRect(SkRRect::MakeRectXY(b.makeOffset(0, 3).makeOutset(2, 2), 13, 13), fill(SkColorSetARGB(80, 0, 0, 0)));
  c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), fill(winBody(0xff1b1d24)));
}

void DuckWindow::paintOver(SkCanvas* c, const Ctx& x) {
  const float rad = winCorner(12);
  c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), rad, rad),
               pen(x.th.flat ? x.th.tipEdge : withAlpha(fS.on ? fGraph.src.color : SK_ColorWHITE, fS.on ? 0.5f : 0.16f), 1));
}

}  // namespace fn::dev
