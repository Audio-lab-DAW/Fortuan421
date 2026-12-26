#include "rest/spectrum_overlay.h"
#include "core/ui/materials.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/text.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "rest/rest_util.h"
#include "yoga/Yoga.h"
#include "core/safe_text.h"

namespace fn::rest {
namespace {
constexpr float kBar = 28, kRange = 60;
constexpr int kPts = 200;
constexpr double kF0 = 10, kF1 = 22000, kShow0 = 20, kShow1 = 20000;
std::vector<SpectrumOverlay*>& list() { static std::vector<SpectrumOverlay*> l; return l; }
double steadyNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
double ptHz(int i) { return kF0 * std::pow(kF1 / kF0, i / double(kPts - 1)); }
double gAsked = -1e9;
std::vector<std::string> gIds;
// what the open windows show; asked again every 2 s (the engine drops a list it has not heard for 6 s)
void ask(AppCore& app, bool force) {
  ui::ArrangeScreen* A = app.arrangement();
  if (!A) return;
  std::vector<std::string> ids;
  for (SpectrumOverlay* o : list()) for (auto& s : o->src) if (!std::count(ids.begin(), ids.end(), s)) ids.push_back(s);
  const double now = steadyNow();
  if (!force && ids == gIds && (ids.empty() || now - gAsked < 2)) return;
  gIds = ids;
  gAsked = now;
  A->engine().showSpectra(ids);
}
SkPaint fillOf(SkColor c, bool aa = true) { SkPaint p; p.setColor(c); p.setAntiAlias(aa); return p; }
}  // namespace

// the pinned windows, kept as a setting (the page's UI.spov)
void saveSpectra(AppCore& app) {
  frame::Json a = frame::Json::array();
  for (SpectrumOverlay* o : list()) {
    if (!o->pinned) continue;
    frame::Json j = frame::Json::object(), s = frame::Json::array();
    for (auto& id : o->src) s.push(frame::Json(id));
    j.set("src", s).set("x", frame::Json((double)o->at.x())).set("y", frame::Json((double)o->at.y())).set("w", frame::Json((double)o->fW)).set("h", frame::Json((double)o->fH)).set("hold", frame::Json(o->hold));
    a.push(j);
  }
  app.frame().prefs.set("spectrum.pinned", a);
}

SpectrumOverlay::SpectrumOverlay(AppCore& app, std::vector<std::string> s) : src(std::move(s)), fApp(app) {
  width(fW).height(fH);
  fC.resize(src.size());
  list().push_back(this);
}

SpectrumOverlay::~SpectrumOverlay() { auto& l = list(); l.erase(std::remove(l.begin(), l.end(), this), l.end()); }

std::string SpectrumOverlay::nameOf(const std::string& id) const {
  if (id == "@master") return "Master";
  song::Song* S = songOf(fApp);
  const int t = S ? S->trackIndex(id) : -1;
  return t < 0 ? "Track" : S->tracks[t].name;
}
SkColor SpectrumOverlay::colorOf(const std::string& id) const {
  if (id == "@master") return 0xffe8ecf4;
  song::Song* S = songOf(fApp);
  const int t = S ? S->trackIndex(id) : -1;
  return t < 0 ? 0xff4cc9f0 : S->tracks[t].color;
}

bool SpectrumOverlay::bare() const {
  float need = 4 * 30 + 20;
  for (float w : fNameW) need += w + 20;
  return pinned || fW < need || fH < 110;
}

SkRect SpectrumOverlay::part(Part p, int i) const {
  const float w = fW, h = fH;
  switch (p) {
    case Close: return SkRect::MakeXYWH(w - 28, 3, 24, 22);
    case Pin: return SkRect::MakeXYWH(w - 54, 3, 24, 22);
    case Peak: return bare() ? SkRect::MakeEmpty() : SkRect::MakeXYWH(w - 98, 3, 42, 22);
    case Add: return bare() ? SkRect::MakeEmpty() : SkRect::MakeXYWH(w - 124, 3, 24, 22);
    case Size: return SkRect::MakeXYWH(w - 16, h - 16, 16, 16);
    case Name: {
      if (bare() || i >= (int)fNameW.size()) return SkRect::MakeEmpty();
      float x = 8;
      for (int k = 0; k < i; ++k) x += fNameW[k] + 20;
      return SkRect::MakeXYWH(x, 3, fNameW[i] + 16, 22);
    }
    default: return SkRect::MakeEmpty();
  }
}

void SpectrumOverlay::songChanged() {
  song::Song* S = songOf(fApp);
  if (!S) return;
  bool gone = false;
  for (size_t i = src.size(); i-- > 0;)
    if (src[i] != "@master" && S->trackIndex(src[i]) < 0) { src.erase(src.begin() + i); fC.erase(fC.begin() + i); gone = true; }
  if (src.empty()) { close(); return; }
  if (gone) ask(fApp, true);
  invalidate();
}

float SpectrumOverlay::level(size_t s, double hz) const {
  if (s >= fC.size() || fC[s].db.empty()) return -200;
  const double x = std::clamp(std::log(hz / kF0) / std::log(kF1 / kF0) * (kPts - 1), 0.0, kPts - 1.001);
  const int i = (int)x;
  return fC[s].db[i] + (fC[s].db[i + 1] - fC[s].db[i]) * float(x - i);
}

void SpectrumOverlay::feed() {
  bool any = false;
  for (size_t s = 0; s < src.size(); ++s) {
    song::Engine::Spectrum q = fApp.arrangement()->engine().spectrum(src[s]);
    if ((int)q.pts.size() != kPts || q.seq == fC[s].seq) continue;
    Curve& c = fC[s];
    const bool first = c.db.empty();
    c.seq = q.seq;
    if (first) c.db.assign(kPts, -140);
    for (int i = 0; i < kPts; ++i) {
      // the engine's bands are equally wide on the screen; tilted 4.5 dB an octave around 1 kHz, as music reads level
      const float v = 12 - q.pts[i] / 2.f + 4.5f * (float)std::log2(ptHz(i) / 1000);
      const float a = std::pow(10.f, c.db[i] / 20), b = std::pow(10.f, v / 20);
      c.db[i] = first ? v : 20 * std::log10(a * 0.67f + b * 0.33f + 1e-9f);
    }
    if (c.peak.empty()) c.peak = c.db;
    any = true;
  }
  if (!any) return;
  fFed = steadyNow();
  animate();
}

bool SpectrumOverlay::tick(double now) {
  const float dt = fLast > 0 ? std::clamp(float(now - fLast), 0.f, 0.1f) : 1 / 60.f;
  fLast = now;
  const bool fed = steadyNow() - fFed < 0.25;
  float loud = -200;
  bool moving = false;
  for (Curve& c : fC) {
    if (c.db.empty()) continue;
    for (int i = 0; i < kPts; ++i) {
      if (!fed && c.db[i] > -140) c.db[i] -= 90 * dt;  // the sound stopped: the curve sinks away
      if (ptHz(i) >= kShow0 && ptHz(i) <= kShow1) loud = std::max(loud, c.db[i]);
      c.peak[i] = std::max(c.db[i], c.peak[i] - 6 * dt);
      if (c.db[i] > fTop - kRange || (hold && c.peak[i] > fTop - kRange)) moving = true;
    }
  }
  if (fed && loud > -100) {  // the loudest band sits a little under the top: up fast, down slowly
    const float want = loud + 4, k = want > fTop ? 1 - std::pow(0.65f, dt * 60) : 1 - std::pow(0.99f, dt * 60);
    fTop += (want - fTop) * k;
  }
  invalidate();
  if (moving || fed) return true;
  fLast = 0;
  return false;
}

void SpectrumOverlay::paint(SkCanvas* c, const ui::Ctx& x) {
  const SkRect b = bounds();
  const SkFont f = x.text.inter(500, 12), num = x.text.inter(400, 9);
  auto tx = [&](const std::string& s, float px, float py, const SkFont& q, SkColor col) { utf8::draw(c, s, px, py, q, fillOf(col)); };
  std::vector<float> w;
  for (auto& s : src) { const std::string n = nameOf(s); w.push_back(utf8::width(f, n)); }
  fNameW = w;
  ui::Lit lit(this, c, x);
  if (hold) lit.lamp(part(Peak), x.th.accent);
  if (pinned) lit.lamp(part(Pin), x.th.accent);
  lit.ready();
  c->save();
  c->clipRRect(SkRRect::MakeRectXY(b, ui::winCorner(12), ui::winCorner(12)), true);
  c->drawRect(b, fillOf(x.th.flat ? ui::withAlpha(x.th.well, 0.72f) : 0x8c0a0b10));
  const bool small = bare();
  const float y0 = small ? 0 : kBar, h = fH - y0, W = fW;
  auto X = [&](double hz) { return float(std::log(hz / kShow0) / std::log(kShow1 / kShow0) * W); };
  auto Y = [&](float db) { return y0 + (1 - std::clamp((db - (fTop - kRange)) / kRange, 0.f, 1.f)) * h; };
  for (double hz : {50., 100., 200., 500., 1e3, 2e3, 5e3, 1e4}) {
    const float px = X(hz);
    c->drawRect(SkRect::MakeXYWH(px, y0, 1, h), fillOf(0x0fffffff, false));
    tx(hz >= 1e3 ? std::to_string(int(hz / 1e3)) + "k" : std::to_string(int(hz)), px + 2, fH - 3, num, 0x59ffffff);
  }
  for (size_t s = 0; s < fC.size(); ++s) {
    if (fC[s].db.empty()) continue;
    const SkColor col = colorOf(src[s]);
    auto line = [&](const std::vector<float>& v) {
      SkPathBuilder p;
      bool on = false;
      for (int i = 0; i < kPts; ++i) {
        const float px = X(ptHz(i)), py = Y(v[i]);
        if (on) p.lineTo(px, py); else { p.moveTo(px, py); on = true; }
      }
      return p.detach();
    };
    const SkPath l = line(fC[s].db);
    SkPathBuilder a(l);
    a.lineTo(X(kF1), fH);
    a.lineTo(X(kF0), fH);
    a.close();
    c->drawPath(a.detach(), fillOf(ui::withAlpha(col, s ? 0.10f : 0.22f)));
    SkPaint st = fillOf(col);
    st.setStyle(SkPaint::kStroke_Style);
    st.setStrokeWidth(1.5f);
    c->drawPath(l, st);
    if (hold) {
      st.setColor(ui::withAlpha(col, 0.45f));
      const SkScalar d[] = {2, 3};
      st.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(d, 2), 0));
      c->drawPath(line(fC[s].peak), st);
    }
  }
  for (float db = std::ceil((fTop - kRange) / 12) * 12; db < fTop; db += 12) tx(std::to_string((int)db) + " dB", 3, Y(db) - 2, num, 0x47ffffff);
  if (!small) {
    c->drawRect(SkRect::MakeWH(W, kBar), fillOf(0x14ffffff));
    for (size_t s = 0; s < src.size(); ++s) {
      const SkRect r = part(Name, (int)s);
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(r.left(), r.centerY() - 4, 8, 8), ui::markCorner(2), ui::markCorner(2)), fillOf(colorOf(src[s])));
      tx(nameOf(src[s]), r.left() + 13, r.centerY() + 4, f, 0xffdfe2ec);
    }
  }
  auto button = [&](Part p, bool on) {
    const SkRect r = part(p);
    if (r.isEmpty()) return r;
    if (on) c->drawRRect(SkRRect::MakeRectXY(r, ui::ctlCorner(5), ui::ctlCorner(5)), fillOf(ui::accentBody(ui::withAlpha(x.th.accent, 0.35f))));
    if (on) lit.edge(r, ui::ctlCorner(5), true);
    return r;
  };
  SkPaint ln = fillOf(0xffdfe2ec);
  ln.setStyle(SkPaint::kStroke_Style);
  ln.setStrokeWidth(1.5f);
  SkRect r = button(Add, false);
  if (!r.isEmpty()) { c->drawLine(r.centerX() - 4.5f, r.centerY(), r.centerX() + 4.5f, r.centerY(), ln); c->drawLine(r.centerX(), r.centerY() - 4.5f, r.centerX(), r.centerY() + 4.5f, ln); }
  r = button(Peak, hold);
  if (!r.isEmpty()) tx("Peak", r.centerX() - f.measureText("Peak", 4, SkTextEncoding::kUTF8) / 2, r.centerY() + 4, f, 0xffdfe2ec);
  r = button(Pin, pinned);
  c->drawCircle(r.centerX() + 2, r.centerY() - 2.5f, 3.5f, ln);
  c->drawLine(r.centerX() - 0.5f, r.centerY(), r.centerX() - 5, r.centerY() + 5, ln);
  r = button(Close, false);
  c->drawLine(r.centerX() - 4, r.centerY() - 4, r.centerX() + 4, r.centerY() + 4, ln);
  c->drawLine(r.centerX() + 4, r.centerY() - 4, r.centerX() - 4, r.centerY() + 4, ln);
  SkPaint gr = fillOf(0x59ffffff);
  gr.setStrokeWidth(1);
  for (int i = 1; i < 4; ++i) c->drawLine(W - 3 - i * 3.5f, fH - 3, W - 3, fH - 3 - i * 3.5f, gr);
  c->restore();
  SkPaint rim = fillOf(pinned ? ui::accentInk(0x8c4cc9f0) : ui::winEdge(0x24ffffff));
  rim.setStyle(SkPaint::kStroke_Style);
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), ui::winCorner(12), ui::winCorner(12)), rim);
}

bool SpectrumOverlay::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down) {
    if (e.button != 0) return true;
    if (part(Close).contains(p.x(), p.y())) { close(); return true; }
    if (part(Pin).contains(p.x(), p.y())) {
      pinned = !pinned;
      invalidate();
      saveSpectra(fApp);
      fApp.ui().notify(pinned ? "Pinned: this spectrum stays on top and opens again next time." : "Unpinned.", 0);
      return true;
    }
    if (part(Peak).contains(p.x(), p.y())) {
      hold = !hold;
      for (Curve& c : fC) c.peak = c.db;
      invalidate();
      saveSpectra(fApp);
      return true;
    }
    if (part(Add).contains(p.x(), p.y())) {
      std::vector<ui::MenuItem> m;
      ui::MenuItem h;
      h.label = "Compare with";
      h.head = true;
      m.push_back(h);
      std::vector<std::string> ids = {"@master"};
      if (song::Song* S = songOf(fApp)) for (auto& t : S->tracks) ids.push_back(t.id);
      for (auto& id : ids) {
        if (std::count(src.begin(), src.end(), id)) continue;
        m.push_back({nameOf(id), [this, id] {
          if (!std::count(list().begin(), list().end(), this)) return;
          src.push_back(id);
          fC.push_back({});
          ask(fApp, true);
          invalidate();
          saveSpectra(fApp);
        }});
      }
      const SkRect w = winRect(), r = part(Add);
      ui::openMenu(*window(), std::move(m), {w.left() + r.left(), w.top() + r.bottom() + 3});
      return true;
    }
    for (int i = 0; i < (int)src.size() && src.size() > 1; ++i)
      if (part(Name, i).contains(p.x(), p.y())) {  // a click on a name takes it out
        src.erase(src.begin() + i);
        fC.erase(fC.begin() + i);
        fNameW.clear();
        ask(fApp, true);
        invalidate();
        saveSpectra(fApp);
        return true;
      }
    fDrag = part(Size).contains(p.x(), p.y()) ? Size : Move;
    const SkRect w = winRect();
    fP0 = {w.left() + p.x(), w.top() + p.y()};
    fAt0 = {w.left(), w.top()};
    fSize0 = {fW, fH};
    return true;
  }
  if (fDrag != None && (e.kind == PointerEvent::Move || e.kind == PointerEvent::Up)) {
    const SkRect w = winRect();
    const SkPoint d{w.left() + p.x() - fP0.x(), w.top() + p.y() - fP0.y()};
    if (fDrag == Move) {
      at = {fAt0.x() + d.x(), std::max(0.f, fAt0.y() + d.y())};
      window()->placeLayer(this, at);
    } else {
      fW = std::max(240.f, fSize0.width() + d.x());
      fH = std::max(120.f, fSize0.height() + d.y());
      width(fW).height(fH);
      relayout();
    }
    invalidate();
    if (e.kind == PointerEvent::Up) { fDrag = None; saveSpectra(fApp); }
    return true;
  }
  return e.kind != PointerEvent::Move;
}

bool SpectrumOverlay::key(const KeyEvent& e) {
  if (e.key == Key::Escape) { close(); return true; }
  return false;
}

void SpectrumOverlay::close() {
  auto& l = list();
  l.erase(std::remove(l.begin(), l.end(), this), l.end());
  ask(fApp, true);
  saveSpectra(fApp);
  if (window()) window()->closeLayer(this);
}

std::vector<SpectrumOverlay*> openSpectra() { return list(); }

SpectrumOverlay* openSpectrum(AppCore& app, const std::string& track) {
  auto o = std::make_unique<SpectrumOverlay>(app, std::vector<std::string>{track});
  SpectrumOverlay* p = o.get();
  ui::Window& w = app.ui();
  const float n = float(list().size() - 1) * 24;  // the next one a little further down
  p->at = {std::max(20.f, w.size().width() - 520 - n), 90 + n};
  w.openLayer(std::move(o), p->at, false, false);
  ask(app, true);
  return p;
}

void installSpectrum(AppCore& app) {
  list().clear();
  gIds.clear();
  ui::ArrangeScreen* A = app.arrangement();
  app.frame().prefs.define("spectrum.pinned", frame::Json::array());
  AppCore* ap = &app;
  auto meters = A->onMeters;
  A->onMeters = [ap, meters](double beat, bool on, const std::vector<std::pair<std::string, song::Meter>>* m) {
    if (meters) meters(beat, on, m);
    if (list().empty()) return;
    ask(*ap, false);
    for (SpectrumOverlay* o : std::vector<SpectrumOverlay*>(list())) o->feed();
  };
  auto changed = A->onSongChanged;
  A->onSongChanged = [ap, changed, restored = false]() mutable {
    if (changed) changed();
    song::Song* S = songOf(*ap);
    if (!S) return;
    if (!restored) {
      restored = true;
      const frame::Json pins = ap->frame().prefs.get("spectrum.pinned");
      for (const frame::Json& j : pins.a) {
        std::vector<std::string> ids;
        if (const frame::Json* s = j.find("src")) for (auto& q : s->a) if (q.str() == "@master" || S->trackIndex(q.str()) >= 0) ids.push_back(q.str());
        if (ids.empty()) continue;
        SpectrumOverlay* o = openSpectrum(*ap, ids[0]);
        o->src = ids;
        o->fC.resize(ids.size());
        o->pinned = true;
        o->hold = !j.find("hold") || j.find("hold")->boolean(true);
        o->fW = std::max(240.0, j.getNum("w", 460));
        o->fH = std::max(120.0, j.getNum("h", 210));
        o->width(o->fW).height(o->fH);
        o->at = {(float)j.getNum("x", 20), (float)j.getNum("y", 90)};
        ap->ui().placeLayer(o, o->at);
        ask(*ap, true);
      }
    }
    for (SpectrumOverlay* o : std::vector<SpectrumOverlay*>(list())) o->songChanged();
  };
}

}  // namespace fn::rest
