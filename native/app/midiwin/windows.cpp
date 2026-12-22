// Fortuan Native (task NGP, worker midiwin): the Capture window, the Capture history, the Chord Match window, its grouped
// preset picker and the two menus (the web's ck() and cmbMenu()). Layers over the window, like frame/panels.cpp.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkRRect.h"
#include "frame/commands.h"
#include "frame/store.h"
#include "midiwin/midiwin.h"
#include "core/ui/win_tab.h"
#include "core/safe_text.h"

namespace fn::midiwin {
using namespace ui;

namespace {

class Panel : public Box {
 public:
  explicit Panel(float w) : Box(Box::Panel2, 8, true) { width(w).padding(14).gap(8); outset = 14; }
  std::function<void()> onClose;
  ~Panel() override { if (onClose) onClose(); }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    return false;
  }
};

void drawText(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, float size, SkColor col, bool center = false) {
  SkFont f = x.text.ui();
  f.setSize(size);
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(col);
  float w = center ? utf8::width(f, s) : 0;
  utf8::draw(c, s, px - w / 2, py, f, p);
}

std::string ago(double s) {
  s = std::max(0.0, s);
  char b[32];
  if (s < 60) std::snprintf(b, sizeof b, "%d s ago", (int)std::lround(s));
  else if (s < 3600) std::snprintf(b, sizeof b, "%d min ago", (int)std::lround(s / 60));
  else std::snprintf(b, sizeof b, "%d h ago", (int)std::lround(s / 3600));
  return b;
}

std::string noteCount(size_t n) { return std::to_string(n) + (n == 1 ? " note" : " notes"); }

std::string trackLabel(Hub& h, const std::string& id) {
  if (h.sink) { int i = h.sink->indexOf(id); if (i >= 0) return h.sink->trackName(i); }
  return id.empty() ? "Played notes" : id;
}

const SkColor kKeyCols[] = {0xffffb36b, 0xff7fd0ff, 0xffc49bff, 0xffff8fb1, 0xff9be38a, 0xffffd76b};

// ---------------------------------------------------------------- Capture window: one lane per track on its play clock
// task CPH (Ilja, 21 Dec 2026): each lane runs on its track's play clock (moves only while you play), keeps the last 1,000
// notes, the wheel / trackpad scrolls back through them, a double-click goes back to live, and a chosen part drags straight
// onto the arrangement (a ghost follows the pointer; the drop lands on the track and snapped beat under it).

// the ghost of the dragged notes: a clip-shaped box over everything, transparent to the pointer
class CapGhost : public View {
 public:
  CapGhost(const CapturedClip& c) : fC(c), fText(noteCount(c.notes.size())) { width(120).height(40); }
  CapGhost(std::vector<float> peaks, const std::string& text) : fPeaks(std::move(peaks)), fText(text) { width(120).height(40); }
  bool hitSelf(SkPoint) const override { return false; }
  void setLook(float w, float h, bool over) {
    if (std::fabs(w - fW) > 0.5f || std::fabs(h - fHt) > 0.5f) { fW = w; fHt = h; width(w).height(h); relayout(); }
    if (over != fOver) { fOver = over; invalidate(); }
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(withAlpha(x.th.accent, fOver ? 0.35f : 0.18f));
    c->drawRRect(SkRRect::MakeRectXY(b, 4, 4), p);
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1.5f);
    p.setColor(withAlpha(x.th.accent, fOver ? 1.f : 0.6f));
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.75f, 0.75f), 4, 4), p);
    p.setStyle(SkPaint::kFill_Style);
    if (!fPeaks.empty()) {
      p.setColor(x.th.accent);
      const float w = (b.width() - 4) / (float)fPeaks.size(), mid = b.height() / 2;
      for (size_t i = 0; i < fPeaks.size(); ++i) {
        const float h = std::max(0.5f, std::min(1.f, fPeaks[i]) * (mid - 4));
        c->drawRect(SkRect::MakeXYWH(2 + (float)i * w, mid - h, std::max(1.f, w), 2 * h), p);
      }
      drawText(c, x, fText, 6, b.height() - 4, 9, x.th.ink);
      return;
    }
    int lo = 127, hi = 0;
    for (auto& n : fC.notes) { lo = std::min(lo, n.p); hi = std::max(hi, n.p); }
    if (hi < lo || fC.len <= 0) return;
    float nh = std::max(1.5f, std::min(4.f, (b.height() - 8) / (hi - lo + 1)));
    p.setColor(x.th.accent);
    for (auto& n : fC.notes) {
      float xa = 2 + (float)(n.s / fC.len) * (b.width() - 4), xb = 2 + (float)((n.s + n.l) / fC.len) * (b.width() - 4);
      float yy = 4 + (hi - n.p) / float(hi - lo + 1) * (b.height() - 8);
      c->drawRect(SkRect::MakeLTRB(xa, yy, std::max(xa + 1.5f, xb), yy + nh), p);
    }
    drawText(c, x, fText, 6, b.height() - 4, 9, x.th.ink);
  }

 private:
  CapturedClip fC;
  std::vector<float> fPeaks;
  std::string fText;
  float fW = 120, fHt = 40;
  bool fOver = false;
};

// a part on its way out of a Capture window (notes or sound): past 6 px a ghost follows the pointer over the arrangement
// and the window fades; let go, it says where. Used by the lanes and by the history's takes.
class OutDrag {
 public:
  OutDrag(Hub& h, View* own) : fH(h), fOwn(own) {}
  ~OutDrag() { drop(); }
  std::function<std::unique_ptr<CapGhost>(double& beats)> make;  // the ghost and its length; null = nothing to drag
  void press(SkPoint w) { fOn = true; fShown = false; fDown = w; }
  bool on() const { return fOn; }
  bool shown() const { return fShown; }
  void move(SkPoint w) {
    if (!fOn) return;
    if (!fShown) {
      if (std::hypot(w.x() - fDown.x(), w.y() - fDown.y()) <= 6) return;
      auto g = make(fBeats);
      if (!g) { fOn = false; return; }
      fShown = true;
      fGhost = fOwn->window()->openLayer(std::move(g), w, false, false);
      fade(0.12f);  // see the arrangement under it while dragging (the web hides the window)
    }
    const Hub::DropSpot d = fH.dropAt ? fH.dropAt(w) : Hub::DropSpot{};
    auto* g = static_cast<CapGhost*>(fGhost);
    if (d.ok) {
      g->setLook(std::clamp((float)(fBeats * d.ppb), 24.f, std::max(24.f, d.row.width())), std::max(16.f, d.row.height() - 4), true);
      fOwn->window()->placeLayer(fGhost, {d.row.left(), d.row.top() + 2});
    } else {
      g->setLook(120, 40, false);
      fOwn->window()->placeLayer(fGhost, {w.x() + 8, w.y() + 8});
    }
  }
  // true = it was dropped where a clip can go: d says where (no arrangement to aim at: the playhead's bar, selected track)
  bool release(SkPoint w, Hub::DropSpot& d) {
    const bool was = fShown;
    fOn = fShown = false;
    drop();
    if (!was) return false;
    fade(1);
    if (fH.dropAt) { d = fH.dropAt(w); return d.ok; }
    d.track = fH.sink ? fH.sink->selectedTrack() : -1;
    d.beat = fH.sink ? (fH.sink->sigs() ? *fH.sink->sigs() : song::SigMap()).barAt(fH.sink->playhead()) : 0;
    return true;
  }

 private:
  void fade(float a) {
    View* v = fOwn;
    while (v->parent()) v = v->parent();
    v->alpha = a;
    v->invalidate();
  }
  void drop() {
    if (fGhost && fOwn->window() && fOwn->window()->hasLayer(fGhost)) fOwn->window()->closeLayer(fGhost);
    fGhost = nullptr;
  }
  Hub& fH;
  View* fOwn;
  bool fOn = false, fShown = false;
  SkPoint fDown{0, 0};
  double fBeats = 4;
  View* fGhost = nullptr;
};

// the notes as they will lie in the clip: timing from the first one, the drop says where
CapturedClip dragClip(Hub& h, const std::vector<uint64_t>& ids) {
  const bool keep = h.ring.set.atPlayhead;
  h.ring.set.atPlayhead = true;
  CapturedClip C = h.ring.build(ids, h.sink ? h.sink->bpm() : 120);
  h.ring.set.atPlayhead = keep;
  return C;
}

class CapLanes : public View {
 public:
  explicit CapLanes(Hub& h) : fH(h), fOut(h, this) {
    height(4 * kLane);
    fOut.make = [this](double& beats) -> std::unique_ptr<CapGhost> {
      CapturedClip C = dragClip(fH, fH.ring.betweenClock(selTrack, selA, selB));
      if (C.notes.empty()) return nullptr;
      beats = C.len;
      return std::make_unique<CapGhost>(C);
    };
  }
  static constexpr float kLane = 58, kHead = 96;
  std::function<void()> onSel;
  std::function<void(const std::string&)> onDropped;  // a drag-out placed notes (the message)
  std::string selTrack;
  double selA = NAN, selB = NAN;  // play-clock seconds of selTrack
  double mo = 0;                  // how far back the lanes look (play-clock seconds; 0 = live)
  std::vector<std::string> lanes() const {
    auto t = fH.ring.tracks();
    std::string cur = fH.currentTrack();
    if (!cur.empty()) { t.erase(std::remove(t.begin(), t.end(), cur), t.end()); t.insert(t.begin(), cur); }
    if (t.empty()) t.push_back("");
    if (t.size() > 4) t.resize(4);
    return t;
  }
  double len() const { return clampLength(fH.ring.set.lengthSec); }
  float laneW() const { return std::max(10.f, bounds().width() - kHead); }
  double backMax(double now) const {
    double m = 0;
    for (auto& t : lanes()) m = std::max(m, fH.ring.backLimit(t, now, len()));
    return m;
  }
  // the right edge of a lane, in its track's play clock
  double rightOf(const std::string& track, double now) const {
    return fH.ring.clockPeek(track, now) - std::min(mo, fH.ring.backLimit(track, now, len()));
  }
  double timeAt(float x, double R) const { return R - (laneW() - (x - kHead)) / laneW() * len(); }
  float xAt(double c, double R) const { return kHead + laneW() - (float)((R - c) / len()) * laneW(); }

  void paint(SkCanvas* c, const Ctx& x) override {
    double now = fH.now();
    SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(x.th.display);
    c->drawRRect(SkRRect::MakeRectXY(b, 6, 6), p);
    auto L = lanes();
    auto open = fH.ring.openNotes(now);
    double sec = len(), step = sec <= 60 ? 10 : sec <= 180 ? 30 : 60;
    for (size_t li = 0; li < L.size(); ++li) {
      float y0 = li * kLane, y1 = y0 + kLane;
      double R = rightOf(L[li], now);
      p.setColor(withAlpha(x.th.line, 0.6f));
      c->drawLine(0, y1 - 0.5f, b.width(), y1 - 0.5f, p);
      drawText(c, x, trackLabel(fH, L[li]), 8, y0 + 18, 11, x.th.lab);
      int n = 0, all = 0;
      for (auto& q : fH.ring.notes()) if (q.track == L[li]) { ++all; if (q.c1 >= R - sec && q.c0 <= R) ++n; }
      drawText(c, x, std::to_string(n) + " of " + std::to_string(all) + " notes", 8, y0 + 34, 10, x.th.mut);
      c->save();
      c->clipRect(SkRect::MakeLTRB(kHead, y0, b.width(), y1));
      p.setColor(withAlpha(x.th.ink, 0.06f));
      for (double s = step; s < sec; s += step) { float gx = xAt(R - s, R); c->drawLine(gx, y0, gx, y1, p); }
      int lo = 127, hi = 0;
      auto each = [&](auto f) {
        for (auto& q : fH.ring.notes()) if (q.track == L[li] && q.c1 >= R - sec && q.c0 <= R) f(q, false);
        for (auto& q : open) if (q.track == L[li] && q.c0 <= R) f(q, true);
      };
      each([&](const PlayedNote& q, bool) { lo = std::min(lo, q.p); hi = std::max(hi, q.p); });
      if (hi >= lo) {
        lo -= 1; hi += 1;
        float nh = std::max(2.f, std::min(6.f, (kLane - 14) / (hi - lo + 1)));
        each([&](const PlayedNote& q, bool held) {
          float yy = y0 + 6 + (1 - float(q.p - lo) / float(hi - lo)) * (kLane - 12 - nh);
          float xa = xAt(q.c0, R), xb = std::max(xa + 2, xAt(std::min(q.c1, R), R));
          p.setColor(held ? pageC(0xffffd76b) : q.used ? withAlpha(x.th.accent, 0.4f) : x.th.accent);
          c->drawRoundRect(SkRect::MakeLTRB(xa, yy, xb, yy + nh), 1.5f, 1.5f, p);
        });
      } else if (all) {
        drawText(c, x, "Scroll to see your notes", kHead + laneW() / 2, y0 + kLane / 2 + 4, 10, x.th.mut, true);
      }
      std::vector<std::string> keys;
      for (auto& m : fH.ring.moves()) {
        if (m.track != L[li] || m.c < R - sec || m.c > R) continue;
        auto it = std::find(keys.begin(), keys.end(), m.label);
        if (it == keys.end()) { keys.push_back(m.label); it = keys.end() - 1; }
        p.setColor(kKeyCols[(it - keys.begin()) % 6]);
        c->drawCircle(xAt(m.c, R), y1 - 5 - (float)std::clamp(m.value, 0.0, 1.0) * 10, 1.8f, p);
      }
      if (L[li] == selTrack && !std::isnan(selA)) {
        float xa = xAt(std::min(selA, selB), R), xb = xAt(std::max(selA, selB), R);
        p.setColor(0x73000000);
        c->drawRect(SkRect::MakeLTRB(kHead, y0, xa, y1), p);
        c->drawRect(SkRect::MakeLTRB(xb, y0, b.width(), y1), p);
        p.setColor(x.th.accent);
        c->drawRect(SkRect::MakeLTRB(xa, y0, xa + 1.5f, y1), p);
        c->drawRect(SkRect::MakeLTRB(xb - 1.5f, y0, xb, y1), p);
      }
      c->restore();
    }
    char t[32];
    if (mo > 0.5) std::snprintf(t, sizeof t, "-%.0f s", mo); else std::snprintf(t, sizeof t, "now");
    drawText(c, x, t, b.width() - 4 - 22, 11, 9, x.th.mut);
  }
  bool scroll(const ScrollEvent& e, SkPoint p) override {
    if (p.x() < kHead) return false;
    float d = std::fabs(e.dx) > std::fabs(e.dy) ? e.dx : -e.dy;  // wheel down / swipe right = further back
    double now = fH.now();
    mo = std::clamp(mo + d / laneW() * len(), 0.0, backMax(now));
    invalidate();
    return true;
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    double now = fH.now();
    if (e.kind == PointerEvent::Down && e.button == 0) {
      if (p.x() < kHead) return false;
      if (e.clicks >= 2) {  // double-click: back to live, nothing chosen
        selA = selB = NAN;
        mo = 0;
        fDrag = false;
        invalidate();
        if (onSel) onSel();
        return true;
      }
      auto L = lanes();
      int li = std::clamp((int)(p.y() / kLane), 0, (int)L.size() - 1);
      double v = timeAt(p.x(), rightOf(L[li], now));
      if (L[li] == selTrack && !std::isnan(selA) && v >= std::min(selA, selB) && v <= std::max(selA, selB) &&
          !fH.ring.betweenClock(selTrack, selA, selB).empty()) {
        fOut.press({e.x, e.y});  // drag the chosen notes out
        return true;
      }
      selTrack = L[li];
      selA = selB = v;
      fDrag = true;
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Move && fOut.on()) { fOut.move({e.x, e.y}); return true; }
    if (e.kind == PointerEvent::Up && fOut.on()) {
      Hub::DropSpot d;
      if (!fOut.release({e.x, e.y}, d)) return true;  // dropped outside the arrangement: nothing changes
      const std::string msg = fH.placeAt(fH.ring.betweenClock(selTrack, selA, selB), d.track, d.beat, selTrack);
      selA = selB = NAN;
      if (onDropped) onDropped(msg);
      return true;
    }
    if (e.kind == PointerEvent::Move && fDrag) { selB = timeAt(std::clamp(p.x(), kHead, bounds().width()), rightOf(selTrack, now)); invalidate(); return true; }
    if (e.kind == PointerEvent::Up && fDrag) {
      fDrag = false;
      if (std::fabs(selB - selA) < 0.05) selA = selB = NAN;
      invalidate();
      if (onSel) onSel();
      return true;
    }
    return false;
  }
  bool tick(double t) override {  // redraw about 30 times a second while the window is open (the lanes hold still in a pause)
    if (t - fLast >= 1 / 30.0) { fLast = t; invalidate(); }
    return true;
  }
  std::string describe() const override {
    char t[48];
    std::snprintf(t, sizeof t, "capture lanes back %.3f", mo);
    return t;
  }

 private:
  Hub& fH;
  OutDrag fOut;
  bool fDrag = false;
  double fLast = -1;
};

// the sound lane (task RECB): the last seconds of the mix or the input, in written time: it holds still in silence. Asks
// for new peaks about seven times a second while it is open and listening, and repaints only when some came.
class SoundLane : public View {
 public:
  explicit SoundLane(Hub& h) : fH(h), fOut(h, this) {
    height(CapLanes::kLane);
    fOut.make = [this](double& beats) -> std::unique_ptr<CapGhost> {
      const double a = std::min(selA, selB), b = std::max(selA, selB);
      if (!(b > a)) return nullptr;
      beats = (b - a) * (fH.sink ? fH.sink->bpm() : 120) / 60;
      std::vector<float> p(60);
      for (size_t i = 0; i < p.size(); ++i) p[i] = top(a + (b - a) * (double)i / 60, a + (b - a) * (double)(i + 1) / 60);
      return std::make_unique<CapGhost>(std::move(p), clockText(b - a));
    };
    fH.sound.onChange = [this] { changed(); };
  }
  ~SoundLane() override { fH.sound.onChange = nullptr; }
  std::function<void()> onState;    // the buttons under it
  std::function<void()> onDropped;
  double selA = NAN, selB = NAN;    // seconds of written sound
  bool chosen() const { return !std::isnan(selA) && std::fabs(selB - selA) >= 0.05; }
  void clear() { selA = selB = NAN; changed(); }
  void wake(double now) override {
    if (fH.sound.source() == SoundBuffer::Off) { fAwake = false; return; }
    fH.sound.poll();
    wakeAt(now + 0.14);
  }
  void changed() {
    if (!fAwake && window() && fH.sound.source() != SoundBuffer::Off) { fAwake = true; wakeAt(window()->now()); }
    if (!std::isnan(selA) && std::max(selA, selB) < fH.sound.oldest()) selA = selB = NAN;  // it left the buffer
    invalidate();
    if (onState) onState();
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SoundBuffer& S = fH.sound;
    const SkRect b = bounds();
    const float x0 = CapLanes::kHead, w = laneW(), mid = b.height() / 2;
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(x.th.display);
    c->drawRRect(SkRRect::MakeRectXY(b, 6, 6), p);
    drawText(c, x, "Sound", 8, 18, 11, x.th.lab);
    const bool off = S.source() == SoundBuffer::Off;
    drawText(c, x, off ? "Off" : (S.source() == SoundBuffer::Input ? "Input · " : "Mix · ") + clockText(S.now() - S.oldest()), 8, 34, 10, x.th.mut);
    if (off || S.now() <= 0) {
      drawText(c, x, off ? "Choose Mix or Input to remember what you hear" : "Waiting for sound", x0 + w / 2, mid + 4, 10, x.th.mut, true);
      return;
    }
    c->save();
    c->clipRect(SkRect::MakeLTRB(x0, 0, b.width(), b.height()));
    const double sec = S.length(), gap = sec <= 60 ? 10 : sec <= 180 ? 30 : 60;
    p.setAntiAlias(false);
    p.setColor(withAlpha(x.th.ink, 0.06f));
    for (double s = gap; s < sec; s += gap) c->drawRect(SkRect::MakeXYWH(xAt(S.now() - s), 0, 1, b.height()), p);
    p.setColor(withAlpha(x.th.accent, S.live() ? 1.f : 0.6f));
    for (float px = 0; px < w; px += 1) {
      const double t = timeAt(x0 + px), t1 = timeAt(x0 + px + 1);
      if (t1 < S.oldest()) continue;
      const float h = std::min(1.f, top(t, t1)) * (mid - 5);
      if (h > 0.25f) c->drawRect(SkRect::MakeXYWH(x0 + px, mid - std::max(0.5f, h), 1, 2 * std::max(0.5f, h)), p);
    }
    if (!std::isnan(selA)) {
      const float xa = xAt(std::min(selA, selB)), xb = xAt(std::max(selA, selB));
      p.setColor(0x73000000);
      c->drawRect(SkRect::MakeLTRB(x0, 0, xa, b.height()), p);
      c->drawRect(SkRect::MakeLTRB(xb, 0, b.width(), b.height()), p);
      p.setColor(x.th.accent);
      c->drawRect(SkRect::MakeLTRB(xa, 0, xa + 1.5f, b.height()), p);
      c->drawRect(SkRect::MakeLTRB(xb - 1.5f, 0, xb, b.height()), p);
    }
    c->restore();
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down && e.button == 0) {
      if (p.x() < CapLanes::kHead || fH.sound.source() == SoundBuffer::Off) return false;
      if (e.clicks >= 2) { fDrag = false; clear(); return true; }
      const double t = timeAt(p.x());
      if (chosen() && t >= std::min(selA, selB) && t <= std::max(selA, selB)) { fOut.press({e.x, e.y}); return true; }
      selA = selB = std::max(t, fH.sound.oldest());
      fDrag = true;
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Move && fOut.on()) { fOut.move({e.x, e.y}); return true; }
    if (e.kind == PointerEvent::Up && fOut.on()) {
      Hub::DropSpot d;
      if (!fOut.release({e.x, e.y}, d)) return true;
      fH.sound.keep(selA, selB, d.track, d.beat);
      clear();
      if (onDropped) onDropped();
      return true;
    }
    if (e.kind == PointerEvent::Move && fDrag) {
      selB = std::clamp(timeAt(std::clamp(p.x(), CapLanes::kHead, bounds().width())), fH.sound.oldest(), fH.sound.now());
      changed();
      return true;
    }
    if (e.kind == PointerEvent::Up && fDrag) {
      fDrag = false;
      if (!chosen()) selA = selB = NAN;
      changed();
      return true;
    }
    return false;
  }
  std::string describe() const override { return "sound lane " + clockText(fH.sound.now()); }

 private:
  float laneW() const { return std::max(10.f, bounds().width() - CapLanes::kHead); }
  double timeAt(float x) const { return fH.sound.now() - (laneW() - (x - CapLanes::kHead)) / laneW() * fH.sound.length(); }
  float xAt(double t) const { return CapLanes::kHead + laneW() - (float)((fH.sound.now() - t) / fH.sound.length()) * laneW(); }
  float top(double a, double b) const {
    const double st = fH.sound.step();
    float m = 0;
    for (int64_t i = (int64_t)std::floor(a / st), e = std::max(i, (int64_t)std::ceil(b / st) - 1); i <= e; ++i) m = std::max(m, fH.sound.peak(i));
    return m;
  }
  Hub& fH;
  OutDrag fOut;
  bool fDrag = false, fAwake = false;
};

// a take of the history: a click chooses it, a drag takes it (with the other chosen ones) onto the arrangement
class TakeRow : public Button {
 public:
  TakeRow(Hub& h, const std::string& text, CapturedClip pic) : Button(text), fOut(h, this), fPic(std::move(pic)) {
    toggles();
    justify(0);
    height(30);
  }
  OutDrag& out() { return fOut; }
  std::function<void(const Hub::DropSpot&)> onDrop;
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.button == 0) {
      if (e.kind == PointerEvent::Down) fOut.press({e.x, e.y});
      if (e.kind == PointerEvent::Move && fOut.on()) {
        fOut.move({e.x, e.y});
        if (fOut.shown()) { if (fPressed) { fPressed = false; invalidate(); } return true; }
      }
      if (e.kind == PointerEvent::Up && fOut.on()) {
        const bool was = fOut.shown();
        Hub::DropSpot d;
        const bool ok = fOut.release({e.x, e.y}, d);
        if (was) { if (ok && onDrop) onDrop(d); return true; }
      }
    }
    return Button::pointer(e, p);
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    Button::paint(c, x);
    if (fPic.notes.empty() || fPic.len <= 0) return;
    const SkRect r = SkRect::MakeLTRB(bounds().right() - 84, 5, bounds().right() - 8, bounds().bottom() - 5);  // its notes
    int lo = 127, hi = 0;
    for (auto& n : fPic.notes) { lo = std::min(lo, n.p); hi = std::max(hi, n.p); }
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(on() ? 0xffffffff : x.th.accent);
    for (auto& n : fPic.notes) {
      const float xa = r.left() + (float)(n.s / fPic.len) * r.width(), xb = r.left() + (float)((n.s + n.l) / fPic.len) * r.width();
      const float y = hi == lo ? r.centerY() - 1 : r.top() + (float)(hi - n.p) / (float)(hi - lo) * (r.height() - 2);
      c->drawRect(SkRect::MakeLTRB(xa, y, std::max(xa + 1.5f, std::min(xb, r.right())), y + 2), p);
    }
  }

 private:
  OutDrag fOut;
  CapturedClip fPic;
};

std::vector<uint64_t> selNotes(Hub& h, CapLanes* L) {
  if (std::isnan(L->selA)) return {};
  return h.ring.betweenClock(L->selTrack, L->selA, L->selB);
}

std::string lenText(double s) {
  return s < 60 ? std::to_string((int)s) + " seconds" : std::to_string((int)(s / 60)) + (s > 60 ? " minutes" : " minute");
}

// ---------------------------------------------------------------- Chord Match pads (8 x 8)

class CmbPads : public View {
 public:
  explicit CmbPads(Hub& h) : fH(h) { cursor = Cursor::Point; width(8 * kPad + 7 * kGap).height(8 * kPad + 7 * kGap); }
  static constexpr float kPad = 54, kGap = 6;
  SkRect padRect(int x, int y) const {
    float l = x * (kPad + kGap), t = (7 - y) * (kPad + kGap);
    return SkRect::MakeXYWH(l, t, kPad, kPad);
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    auto L = fH.cm.look();
    SkPaint p;
    p.setAntiAlias(true);
    for (int y = 0; y < 8; ++y)
      for (int xx = 0; xx < 8; ++xx) {
        const PadLook& k = L[y * 8 + xx];
        SkRect r = padRect(xx, y);
        SkRRect rr = SkRRect::MakeRectXY(r, 5, 5);
        p.setStyle(SkPaint::kFill_Style);
        if (k.chord) {
          p.setColor(k.color ? shadeColor(k.color, k.shade) : pageC(0xff16171c));
          c->drawRRect(rr, p);
          if (k.color && k.fx) fxMark(c, r, k);
          if (k.held) { p.setColor(pageC(0x55ffffff)); c->drawRRect(rr, p); }
          if (!k.text.empty()) drawText(c, x, k.text, r.centerX(), r.centerY() + 4, 11, k.shade == 0 ? pageC(0xff0d0e12) : pageC(0xfff2f4f8), true);
        } else {
          // a note pad: a dark tile with a lit strip (tall = the chord's root), the note's letter
          p.setColor(pageC(0xff111216));
          c->drawRRect(rr, p);
          if (k.color) {
            float sh = k.level == 0 ? 14 : k.level == 1 ? 8 : 4;
            p.setColor(k.held ? k.color : shadeColor(k.color, k.level == 0 ? 0 : k.level == 1 ? 1 : 2));
            c->drawRoundRect(SkRect::MakeLTRB(r.left() + 4, r.bottom() - 4 - sh, r.right() - 4, r.bottom() - 4), 2, 2, p);
            if (k.fx) fxMark(c, r, k);
            if (k.held) { p.setColor(withAlpha(k.color, 0.35f)); c->drawRRect(rr, p); }
            drawText(c, x, k.text, r.centerX(), r.top() + 20, 11, k.level == 2 ? pageC(0xff8b909c) : pageC(0xffe8ebf2), true);
          }
        }
        if (k.hint >= 0) {  // next-chord hint: a white ring, thick = likeliest
          p.setStyle(SkPaint::kStroke_Style);
          p.setStrokeWidth(k.hint == 0 ? 3 : 1.5f);
          p.setColor(pageC(0xffffffff));
          c->drawRRect(rr.makeOffset(0, 0), p);
          p.setStyle(SkPaint::kFill_Style);
        }
      }
  }
  // a pad's own effect is a still mark on the screen (the Push itself moves): stripes = rainbow, one to three dots =
  // breathe slow to fast, bars = flash
  void fxMark(SkCanvas* c, const SkRect& r, const PadLook& k) {
    SkPaint p;
    p.setAntiAlias(true);
    if (k.fx == 1) {
      const auto& col = padColours();
      const int pick[6] = {0, 2, 4, 6, 8, 9};
      const float w = (r.width() - 12) / 6;
      for (int i = 0; i < 6; ++i) {
        p.setColor(col[pick[i]].first);
        c->drawRect(SkRect::MakeXYWH(r.left() + 6 + i * w, r.top() + 5, w, 4), p);
      }
      return;
    }
    p.setColor(0xe6ffffff);
    const bool flash = k.fx >= 5;
    const int n = flash ? k.fx - 4 : k.fx - 1;
    for (int i = 0; i < n; ++i) {
      if (flash) c->drawRect(SkRect::MakeXYWH(r.left() + 6 + i * 6, r.top() + 5, 3, 8), p);
      else c->drawCircle(r.left() + 8 + i * 7, r.top() + 8, 2.2f, p);
    }
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) {
      int x = (int)(p.x() / (kPad + kGap)), y = 7 - (int)(p.y() / (kPad + kGap));
      if (x < 0 || x > 7 || y < 0 || y > 7) return false;
      if (e.button == 1) { chordPadMenu(*window(), fH, y * 8 + x, {winRect().left() + p.x(), winRect().top() + p.y()}); return true; }
      if (e.button != 0) return false;
      fX = x; fY = y;
      fH.padDown(x, y, 0.8f);
      return true;
    }
    if (e.kind == PointerEvent::Up && fX >= 0) {
      fH.padUp(fX, fY);
      fX = fY = -1;
      return true;
    }
    return e.kind == PointerEvent::Move && fX >= 0;
  }
  void press(int x, int y) { fH.padDown(x, y, 0.8f); }
  void release(int x, int y) { fH.padUp(x, y); }

 private:
  Hub& fH;
  int fX = -1, fY = -1;
};

// a button that opens a menu of choices
Button* choice(View* parent, const std::string& textNow, std::function<std::vector<ui::MenuItem>()> items) {
  Button* b = parent->add<Button>(textNow);
  b->onClick = [b, items] { openMenu(*b->window(), items(), {b->winRect().left(), b->winRect().bottom() + 2}); };
  return b;
}

const char* kFits[][2] = {{"chord", "Melody"}, {"tones", "Chord notes"}, {"scale", "Scale"}, {"safe", "Safe scale"}, {"strum", "Strum"}};
const char* fitName(const std::string& f) {
  for (auto& k : kFits) if (f == k[0]) return k[1];
  return "Melody";
}

std::vector<ui::MenuItem> trackItems(Hub& h, std::string* slot, std::function<void()> after) {
  std::vector<ui::MenuItem> m;
  ui::MenuItem sel;
  sel.label = "Selected track";
  sel.check = true;
  sel.checked = slot->empty();
  sel.run = [slot, after] { slot->clear(); after(); };
  m.push_back(sel);
  if (h.sink)
    for (int i = 0; i < h.sink->trackCount(); ++i) {
      if (!h.sink->canHoldNotes(i)) continue;
      ui::MenuItem it;
      it.label = h.sink->trackName(i);
      it.check = true;
      std::string id = h.sink->trackId(i);
      it.checked = *slot == id;
      it.run = [slot, id, after] { *slot = id; after(); };
      m.push_back(it);
    }
  return m;
}

class CmbBox : public Panel {
 public:
  CmbBox(Hub& h) : Panel(8 * CmbPads::kPad + 7 * CmbPads::kGap + 28 + 14 + kCard), fH(h) {}
  static constexpr float kCard = 262;
  void build() {
    Hub& h = fH;
    View* top = add<View>();
    top->row().alignItems(1).gap(8);
    fKey = top->add<Label>("", 1, Label::Mut);
    fKey->grow();
    fHint = top->add<Button>("Hints");
    fHint->toggles();
    fHint->onClick = [this] { fH.cm.hintsOn = !fH.cm.hintsOn; fH.saveCmb(); fH.cmbChanged(); fH.repaintPush(); };
    top->add<Button>("⋯")->onClick = [this] { chordMatchMenu(*window(), fH, {winRect().right() - 200, winRect().top() + 40}); };
    ui::addWinTab(this, top, "Chord Match", {}, [this] { return chordMatchItems(*window(), fH); });
    View* bar = add<View>();
    bar->row().alignItems(1).gap(6).wrap();
    fSet = bar->add<Button>("");
    fSet->onClick = [this] { openChordPicker(*window(), fH, {fSet->winRect().left(), fSet->winRect().bottom() + 4}); };
    fName = bar->add<TextField>("", "Preset name", 150);
    fName->tip = "Rename the preset";
    fName->onChange = [this](const std::string& t) {
      size_t n = std::min<size_t>(t.size(), 24);
      while (n > 0 && n < t.size() && ((unsigned char)t[n] & 0xc0) == 0x80) --n;  // never half a letter
      fH.cm.editable().name = n ? t.substr(0, n) : "Chord set";
      changed();
    };
    fName->onEnter = [this](const std::string&) { window()->focus(nullptr); refresh(); };
    fStar = bar->add<Button>("★", [this] { const int i = fH.cm.selected(); fH.cm.setPin(i, !fH.cm.pinned(i)); changed(); });
    fStar->toggles();
    fStar->tip = "Favourite: first in the preset list";
    fRows = choice(bar, "", [this] {
      std::vector<ui::MenuItem> m;
      for (int r = 1; r <= 4; ++r) {
        ui::MenuItem it;
        it.label = std::to_string(r) + " + " + std::to_string(8 - r) + (r == 1 ? " (1 chord row)" : " chord rows");
        it.check = true;
        it.checked = fH.cm.rows() == r;
        it.run = [this, r] { fH.cm.setRows(r); fH.saveCmb(); fH.cmbChanged(); fH.repaintPush(); };
        m.push_back(it);
      }
      return m;
    });
    fFit = choice(bar, "", [this] {
      std::vector<ui::MenuItem> m;
      for (auto& k : kFits) {
        ui::MenuItem it;
        it.label = k[1];
        it.check = true;
        std::string id = k[0];
        it.checked = fH.cm.current().cfg.fit == id;
        it.run = [this, id] { fH.cm.editable().cfg.fit = id; fH.saveCmb(); fH.cmbChanged(); fH.repaintPush(); };
        m.push_back(it);
      }
      return m;
    });
    fTop = choice(bar, "", [this] { return trackItems(fH, &fH.cm.topTrack, [this] { fH.cmbChanged(); }); });
    fBot = choice(bar, "", [this] { return trackItems(fH, &fH.cm.bottomTrack, [this] { fH.cmbChanged(); }); });
    View* mid = add<View>();
    mid->row().gap(14);
    fPads = mid->add<CmbPads>(h);
    View* side = mid->add<View>();  // the pad's own settings, or those of the whole preset, in the same place
    side->width(kCard).gap(6);
    padCard(side);
    moreCard(side);
    fMore = side->add<Button>("More settings", [this] { fH.cmbMore = !fH.cmbMore; refresh(); relayout(); });
    fMore->toggles();
    fMore->tip = "How the whole preset plays: spread, strum, octave of the note pads, key";
    fFoot = add<Label>("", 1, Label::Mut);
    h.onCmbChange = [this] { refresh(); };
    onClose = [&h] { h.onCmbChange = nullptr; };
    refresh();
  }
  void refresh() {
    const ChordSet& s = fH.cm.current();
    fSet->setText("Preset: " + s.name + " ▾");
    std::string k = keyText(s.cfg);
    fKey->setText(k.empty() ? "" : "in " + k);
    fRows->setText(std::to_string(fH.cm.rows()) + " + " + std::to_string(8 - fH.cm.rows()) + " ▾");
    fFit->setText(std::string("Notes: ") + fitName(s.cfg.fit) + " ▾");
    fTop->setText("Chords → " + (fH.cm.topTrack.empty() ? std::string("selected track") : trackLabel(fH, fH.cm.topTrack)) + " ▾");
    fBot->setText("Notes → " + (fH.cm.bottomTrack.empty() ? std::string("selected track") : trackLabel(fH, fH.cm.bottomTrack)) + " ▾");
    fHint->setOn(fH.cm.hintsOn);
    const Chord* c = fH.cm.harm();
    std::string f = c ? "The notes follow " + chordName(*c, s.cfg) : "No chord yet";
    auto H = fH.cm.hintMap();
    if (!H.empty()) {
      std::vector<std::pair<int, int>> v;
      for (auto& kv : H) v.push_back({kv.second, kv.first});
      std::sort(v.begin(), v.end());
      f += " · next: ";
      for (size_t i = 0; i < v.size(); ++i) f += (i ? ", " : "") + chordName(s.ch[v[i].second], s.cfg);
    }
    fFoot->setText(f);
    if (window() && window()->focused() != fName && fName->value() != s.name) fName->setValue(s.name);
    fStar->setOn(fH.cm.pinned(fH.cm.selected()));
    fPads->invalidate();
    refreshCard();
    refreshMore();
  }
  CmbPads* pads() const { return fPads; }

 private:
  // ---- the pad pressed last: its chord by hand (the old window's right side)
  void padCard(View* to) {
    static const std::pair<const char*, const char*> kMood[] = {{"maj", "Happy"}, {"min", "Sad"}, {"maj7", "Dreamy"}, {"m7", "Mellow"}, {"7", "Bluesy"}, {"sus4", "Floating"}, {"dim", "Tense"}, {"5", "Strong"}};
    View* c = fPadCard = to->add<View>();
    c->width(kCard).gap(6);
    fPadName = c->add<Label>("", 2, Label::Ink, 600);
    c->add<Label>("Note", 1, Label::Mut);
    for (int r = 0; r < 12; r += 6) {
      View* v = c->add<View>();
      v->row().gap(4);
      for (int k = r; k < r + 6; ++k) { fRoot[k] = v->add<Button>("", [this, k] { edit([k](Chord& c) { c.r = k; }, true); }); fRoot[k]->grow().padding(0, 2); }
    }
    c->add<Label>("Mood", 1, Label::Mut);
    for (int r = 0; r < 8; r += 4) {
      View* v = c->add<View>();
      v->row().gap(4);
      for (int k = r; k < r + 4; ++k) {
        const std::string q = kMood[k].first;
        fMood[k] = v->add<Button>(kMood[k].second, [this, q] { edit([q](Chord& c) { c.q = q; c.inv = -1; }, true); });
        fMood[k]->grow().padding(0, 2);
        fMood[k]->tip = chordType(q).name;
        fMoodId[k] = q;
      }
    }
    fUse = c->add<Button>("Use what I just played", [this] {
      Chord n;
      if (!detectChord(fH.played.last, &n)) { window()->notify("Play a chord first (two notes or more), then store it.", 0); return; }
      edit([n](Chord& c) { c = n; }, true);
      window()->notify("Chord " + std::to_string(fH.padSel + 1) + ": " + chordName(n, fH.cm.current().cfg), 1);
    });
    fUse->tip = "Play a chord on any keyboard or the Push, then press this";
    auto line = [c](const char* n) { View* v = c->add<View>(); v->row().alignItems(1).gap(6); v->add<Label>(n, 1, Label::Lab)->width(84); return v; };
    fType = choice(line("Chord type"), "", [this] {
      std::vector<ui::MenuItem> m;
      const Chord* k = cur();
      for (const auto& t : chordTypes()) {
        ui::MenuItem it;
        it.label = t.name;
        it.check = true;
        const std::string q = t.id;
        it.checked = k && k->q == q;
        it.run = [this, q] { edit([q](Chord& c) { c.q = q; c.inv = -1; }, true); };
        m.push_back(it);
      }
      return m;
    });
    fType->grow();
    fInv = choice(line("Lowest note"), "", [this] {
      std::vector<ui::MenuItem> m;
      const Chord* k = cur();
      for (int i = -1; k && i < std::min(5, (int)chordType(k->q).iv.size()); ++i) {
        ui::MenuItem it;
        it.label = invName(i);
        it.check = true;
        it.checked = k->inv == i;
        it.run = [this, i] { edit([i](Chord& c) { c.inv = i; }, false); };
        m.push_back(it);
      }
      return m;
    });
    fInv->grow();
    View* o = line("Octave");
    fLow = o->add<Button>("Lower", [this] { edit([](Chord& c) { c.o = std::max(0, c.o - 1); }, false); });
    fOct = o->add<Label>("", 1, Label::Ink);
    fOct->center().grow();
    fHigh = o->add<Button>("Higher", [this] { edit([](Chord& c) { c.o = std::min(8, c.o + 1); }, false); });
    View* v = line("Move pad");
    v->add<Button>("←", [this] { move(-1); })->grow();
    v->add<Button>("→", [this] { move(1); })->grow();
    fClr = c->add<Button>("Clear this pad", [this] { fH.cm.editable().has[(size_t)fH.padSel] = false; changed(); });
  }
  // ---- the old window's "More settings": the whole preset
  static constexpr const char* kSpread[4][2] = {{"close", "Close"}, {"drop2", "Drop 2"}, {"open", "Open"}, {"bass", "+ Bass"}};
  View* setLine(View* c, const char* n) { View* v = c->add<View>(); v->row().alignItems(1).gap(4); v->add<Label>(n, 1, Label::Lab)->width(74); return v; }
  Slider* msLine(View* v, int lo, int def, int SetCfg::*field, Label** out) {
    Slider* s = v->add<Slider>(110);
    s->grow();
    s->defaultValue = (float)(def - lo) / (250 - lo);
    s->onChange = [this, lo, field](float f) {
      const int ms = lo + (int)std::lround(f * (250 - lo) / 5) * 5;
      if (fH.cm.current().cfg.*field == ms) return;
      fH.cm.editable().cfg.*field = ms;
      changed();
    };
    *out = v->add<Label>("", 1, Label::Ink);
    (*out)->width(44);
    return s;
  }
  static void showMs(Slider* s, Label* l, int ms, int lo) {
    if (!s->dragging()) s->setValue((float)(ms - lo) / (250 - lo));
    l->setText(ms ? std::to_string(ms) + " ms" : "Off");
  }
  void moreCard(View* to) {
    View* c = fMoreCard = to->add<View>();
    c->width(kCard).gap(6);
    c->add<Label>("All chord pads", 2, Label::Ink, 600);
    c->add<Label>("Spread", 1, Label::Mut);
    View* v = c->add<View>();
    v->row().gap(4);
    for (int k = 0; k < 4; ++k) {
      fVo[k] = v->add<Button>(kSpread[k][1], [this, k] { fH.cm.editable().cfg.vo = kSpread[k][0]; changed(); });
      fVo[k]->grow().padding(0, 2);
    }
    fCs = msLine(setLine(c, "Strum"), 0, 0, &SetCfg::cs, &fCsT);
    fCs->tip = "Chord strum: the notes of a chord come one after the other";
    c->add<Label>("Note pads", 2, Label::Ink, 600);
    c->add<Label>("Higher / lower", 1, Label::Mut);
    v = c->add<View>();
    v->row().gap(4);
    for (int k = 0; k < 5; ++k) {
      fMo[k] = v->add<Button>((k > 2 ? "+" : "") + std::to_string(k - 2), [this, k] { fH.cm.editable().cfg.mo = k - 2; changed(); });
      fMo[k]->grow().padding(0, 2);
      fMo[k]->tip = "Octaves";
    }
    fMsLine = setLine(c, "Strum speed");
    fMs = msLine(fMsLine, 5, 40, &SetCfg::ms, &fMsT);
    fSdLine = setLine(c, "Strum");
    for (int k = 0; k < 2; ++k) {
      fSd[k] = fSdLine->add<Button>(k ? "Down" : "Up", [this, k] { fH.cm.editable().cfg.sd = k ? "down" : "up"; changed(); });
      fSd[k]->grow();
    }
    v = setLine(c, "Key");
    fKs = choice(v, "", [this] {
      std::vector<ui::MenuItem> m;
      std::vector<std::string> names = scaleNames();
      names.insert(names.begin(), "");
      for (const std::string& n : names) {
        ui::MenuItem it;
        it.label = scaleLabel(n);
        it.check = true;
        it.checked = fH.cm.current().cfg.ks == n;
        it.run = [this, n] { fH.cm.editable().cfg.ks = n; changed(); };
        m.push_back(it);
      }
      return m;
    });
    fKs->grow();
    fKr = choice(v, "", [this] {
      std::vector<ui::MenuItem> m;
      for (int k = 0; k < 12; ++k) {
        ui::MenuItem it;
        it.label = noteName(k, flatNames(fH.cm.current().cfg));
        it.check = true;
        it.checked = fH.cm.current().cfg.kr == k;
        it.run = [this, k] { fH.cm.editable().cfg.kr = k; changed(); };
        m.push_back(it);
      }
      return m;
    });
    c->add<Label>("Whole set", 2, Label::Ink, 600);
    v = setLine(c, "Move all");
    for (int d : {-1, 1}) {
      Button* b = v->add<Button>(d < 0 ? "All lower" : "All higher", [this, d] { fH.cm.step(d); changed(); });
      b->grow();
      b->tip = d < 0 ? "Every chord and the key one step down" : "Every chord and the key one step up";
    }
  }
  static std::string scaleLabel(std::string n) {
    if (n.empty()) return "Same as the Push";
    n[0] = (char)std::toupper((unsigned char)n[0]);
    return n;
  }
  void refreshMore() {
    const SetCfg& g = fH.cm.current().cfg;
    fMore->setOn(fH.cmbMore);
    fMore->setText(fH.cmbMore ? "Back to the pad" : "More settings");
    fPadCard->setHidden(fH.cmbMore);
    fMoreCard->setHidden(!fH.cmbMore);
    for (int k = 0; k < 4; ++k) fVo[k]->setOn(g.vo == kSpread[k][0]);
    for (int k = 0; k < 5; ++k) fMo[k]->setOn(g.mo == k - 2);
    showMs(fCs, fCsT, g.cs, 0);
    showMs(fMs, fMsT, g.ms, 5);
    const bool strum = g.fit == "strum";
    fMsLine->setHidden(!strum);
    fSdLine->setHidden(!strum);
    for (int k = 0; k < 2; ++k) fSd[k]->setOn((g.sd == "down") == (k == 1));
    fKs->setText(scaleLabel(g.ks) + " ▾");
    fKr->setHidden(g.ks.empty());
    fKr->setText(noteName(g.kr, flatNames(g)) + " ▾");
  }
  static std::string invName(int i) { static const char* n[] = {"Auto", "Root", "1st", "2nd", "3rd", "4th"}; return n[std::clamp(i + 1, 0, 5)]; }
  const Chord* cur() const { const ChordSet& s = fH.cm.current(); return s.has[(size_t)fH.padSel] ? &s.ch[(size_t)fH.padSel] : nullptr; }
  void changed() { fH.saveCmb(); fH.cmbChanged(); fH.repaintPush(); }
  template <class F> void edit(F f, bool create) {
    const size_t i = (size_t)fH.padSel;
    if (!create && !cur()) return;
    ChordSet& s = fH.cm.editable();
    Chord c = s.has[i] ? s.ch[i] : Chord{};
    f(c);
    s.ch[i] = c;
    s.has[i] = true;
    s.job[i] = 0;  // its colour follows the chord's place in the key
    changed();
  }
  void move(int d) {
    const int i = fH.padSel, j = i + d;
    if (j < 0 || j >= fH.cm.rows() * 8) return;
    ChordSet& s = fH.cm.editable();
    std::swap(s.ch[(size_t)i], s.ch[(size_t)j]);
    std::swap(s.has[(size_t)i], s.has[(size_t)j]);
    std::swap(s.job[(size_t)i], s.job[(size_t)j]);
    fH.padSel = j;
    changed();
  }
  void refreshCard() {
    if (fH.padSel >= fH.cm.rows() * 8) fH.padSel = 0;
    const ChordSet& s = fH.cm.current();
    const Chord* c = cur();
    fPadName->setText("Pad " + std::to_string(fH.padSel + 1) + (c ? ": " + chordName(*c, s.cfg) + ", " + chordType(c->q).name : ": empty, pick a note"));
    const bool fl = flatNames(s.cfg);
    for (int k = 0; k < 12; ++k) { fRoot[k]->setText(noteName(k, fl)); fRoot[k]->setOn(c && c->r == k); }
    for (int k = 0; k < 8; ++k) fMood[k]->setOn(c && c->q == fMoodId[k]);
    fType->setText((c ? std::string(chordType(c->q).name) : "–") + " ▾");
    fInv->setText((c ? invName(c->inv) : "–") + " ▾");
    fOct->setText(c ? std::to_string(c->o) : "–");
    for (Button* b : {fType, fInv, fLow, fHigh, fClr}) b->setEnabled(c != nullptr);
  }

  Hub& fH;
  Label *fPadName = nullptr, *fOct = nullptr;
  Button *fRoot[12] = {}, *fMood[8] = {}, *fUse = nullptr, *fType = nullptr, *fInv = nullptr, *fLow = nullptr, *fHigh = nullptr, *fClr = nullptr;
  std::string fMoodId[8];
  View *fPadCard = nullptr, *fMoreCard = nullptr, *fMsLine = nullptr, *fSdLine = nullptr;
  Button *fMore = nullptr, *fVo[4] = {}, *fMo[5] = {}, *fSd[2] = {}, *fKs = nullptr, *fKr = nullptr, *fStar = nullptr;
  Slider *fCs = nullptr, *fMs = nullptr;
  Label *fCsT = nullptr, *fMsT = nullptr;
  TextField* fName = nullptr;
  Label *fKey = nullptr, *fFoot = nullptr;
  Button *fSet = nullptr, *fRows = nullptr, *fFit = nullptr, *fTop = nullptr, *fBot = nullptr, *fHint = nullptr;
  CmbPads* fPads = nullptr;
};

// one picker item
class PickItem : public View {
 public:
  PickItem(std::string name, std::string sub, SkColor col, bool cur, std::function<void()> click)
      : fName(std::move(name)), fSub(std::move(sub)), fCol(col), fCur(cur), fClick(std::move(click)) { cursor = Cursor::Point; width(142).height(40); }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(fCur ? withAlpha(x.th.accentFill, 0.8f) : hovered() ? withAlpha(x.th.ink, 0.08f) : withAlpha(x.th.ink, 0.03f));
    c->drawRRect(SkRRect::MakeRectXY(bounds(), 5, 5), p);
    p.setColor(fCol);
    c->drawRoundRect(SkRect::MakeXYWH(0, 4, 3, bounds().height() - 8), 1.5f, 1.5f, p);
    if (bounds().height() < 36) {
      drawText(c, x, fName, 10, bounds().height() / 2 + 4, 11.5f, x.th.ink);
      return;
    }
    drawText(c, x, fName, 10, 17, 11.5f, x.th.ink);
    drawText(c, x, fSub, 10, 32, 9.5f, x.th.mut);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Up && e.button == 0 && fClick) {
      auto f = fClick;  // the click may rebuild the list this item is in
      f();
      return true;
    }
    return e.kind == PointerEvent::Down;
  }
  std::string describe() const override { return fName; }

 private:
  std::string fName, fSub;
  SkColor fCol;
  bool fCur;
  std::function<void()> fClick;
};

class PickBox : public Panel {
 public:
  PickBox(Hub& h) : Panel(660), fH(h) {}
  bool docked = false;  // stage 9b: the devices dock's "Chord sets" drawer (lower lists, no closing)
  void build() {
    View* top = add<View>();
    top->row().alignItems(1).gap(8);
    if (docked) top->add<Label>("Chord Match presets", 3, Label::Ink, 600)->grow();
    TextField* q = top->add<TextField>("", "Search presets", 200);
    if (!docked) ui::addWinTab(this, top, "Chord Match presets");
    q->onChange = [this](const std::string& s) { fQ = s; fill(); };
    View* body = add<View>();
    body->row().gap(10);
    ScrollView* gl = body->add<ScrollView>();
    gl->width(170).height(docked ? 200 : 470);
    fGroups = gl->content();
    fGroups->gap(1);
    ScrollView* il = body->add<ScrollView>();
    il->grow().height(docked ? 200 : 470);
    fItems = il->content();
    fItems->row().wrap().gap(6);
    fG = -1;
    // start on the group of the set in use
    auto G = pickGroups(fH.cm);
    for (size_t g = 0; g < G.size() && fG < 0; ++g)
      if (G[g].heading != "Yours" && std::count(G[g].items.begin(), G[g].items.end(), fH.cm.selected())) fG = (int)g;
    if (fG < 0) fG = 3;
    fill();
  }
  void fill() {
    fGroups->clearChildren();
    fItems->clearChildren();
    auto G = pickGroups(fH.cm, fQ);
    if (G.empty()) { fItems->add<Label>("No preset matches.", 2, Label::Mut); relayout(); return; }
    if (fG >= (int)G.size() || !fQ.empty()) fG = std::min<int>(fG, (int)G.size() - 1);
    std::string last;
    for (size_t g = 0; g < G.size(); ++g) {
      if (G[g].heading != last) { last = G[g].heading; fGroups->add<Label>(last, 1, Label::Mut, 600); }
      int gi = (int)g;
      auto* it = fGroups->add<PickItem>(G[g].name, std::to_string(G[g].items.size()) + " presets", G[g].color, gi == fG, [this, gi] { fG = gi; fill(); });
      it->height(26);
    }
    const PickGroup& P = G[std::max(0, fG)];
    for (int i : P.items) {
      const ChordSet& s = fH.cm.set(i);
      std::string sub = keyText(s.cfg);
      if (sub.empty()) sub = s.builtin ? "built-in" : "your preset";
      if (fH.cm.pinned(i)) sub = "★ " + sub;
      fItems->add<PickItem>(s.name, sub, P.color, i == fH.cm.selected(), [this, i] {
        fH.cm.load(i);
        fH.saveCmb();
        fH.cmbChanged();
        fH.repaintPush();
        if (!docked) window()->closeLayer(this);  // in the dock's drawer it stays open (no rebuild inside this click)
      });
    }
    relayout();
  }

 private:
  Hub& fH;
  View *fGroups = nullptr, *fItems = nullptr;
  std::string fQ;
  int fG = 0;
};

}  // namespace

// ---------------------------------------------------------------- public: windows

View* openCapture(Window& w, Hub& h) {
  auto box = std::make_unique<Panel>(640);
  Panel* b = box.get();
  Hub* hp = &h;
  View* top = b->add<View>();
  top->row().alignItems(1).gap(8);
  top->add<Label>("always listening: what you played, on one timeline", 1, Label::Mut)->grow();
  Button* lenB = choice(top, "Keeps " + lenText(clampLength(h.ring.set.lengthSec)) + " ▾", [hp] {
    std::vector<ui::MenuItem> m;
    for (double s : {30.0, 60.0, 120.0, 180.0, 300.0}) {
      ui::MenuItem it;
      it.label = lenText(s);
      it.check = true;
      it.checked = std::fabs(hp->ring.set.lengthSec - s) < 0.5;
      it.run = [hp, s] { hp->ring.set.lengthSec = s; if (hp->prefs) hp->prefs->set("midi.capLength", frame::Json(s)); };
      m.push_back(it);
    }
    return m;
  });
  (void)lenB;
  ui::addWinTab(b, top, "Capture", {}, [hp, b] { return captureItems(*b->window(), *hp); });
  CapLanes* lanes = b->add<CapLanes>(h);
  SoundLane* snd = b->add<SoundLane>(h);
  View* sr = b->add<View>();
  sr->row().alignItems(1).gap(6);
  sr->add<Label>("Sound from", 1, Label::Mut);
  std::vector<std::pair<SoundBuffer::Source, Button*>> src;
  const std::pair<SoundBuffer::Source, const char*> kSrc[] = {{SoundBuffer::Off, "Off"}, {SoundBuffer::Mix, "Mix"}, {SoundBuffer::Input, "Input"}};
  for (auto& k : kSrc) {
    src.push_back({k.first, sr->add<Button>(k.second)});
    src.back().second->onClick = [hp, s = k.first] { hp->sound.listen(s); };
  }
  sr->add<Label>("Drag across the lane to choose a part.", 1, Label::Mut)->grow();
  Button* keepS = sr->add<Button>("Keep");
  keepS->onClick = [hp, snd] {
    const bool some = snd->chosen();
    hp->sound.keep(some ? snd->selA : hp->sound.oldest(), some ? snd->selB : hp->sound.now());
    if (some) snd->clear();
  };
  snd->onState = [hp, snd, src, keepS, was = std::string()]() mutable {
    for (auto& k : src) k.second->setOn(k.first == hp->sound.source());
    const double all = hp->sound.source() == SoundBuffer::Off ? 0 : hp->sound.now() - hp->sound.oldest();
    keepS->setEnabled(all > 0);
    const std::string t = snd->chosen() ? "Keep " + clockText(std::fabs(snd->selB - snd->selA)) : all > 0 ? "Keep all " + clockText(all) : "Keep";
    if (t != was) keepS->setText(was = t);
  };
  snd->onDropped = [b] { b->window()->closeLayer(b); };
  View* foot = b->add<View>();
  foot->row().alignItems(1).gap(8);
  Label* info = foot->add<Label>("Drag across a lane to choose notes, then Keep this or drag them onto the arrangement.", 1, Label::Mut);
  info->grow();
  Button* keep = foot->add<Button>("Keep this");
  keep->setEnabled(false);
  lanes->onSel = [hp, lanes, info, keep] {
    auto ids = selNotes(*hp, lanes);
    keep->setEnabled(!ids.empty());
    info->setText(ids.empty() ? "Nothing played in that part." : std::to_string(ids.size()) + " notes chosen on " + trackLabel(*hp, lanes->selTrack) + ".");
  };
  keep->onClick = [hp, lanes, b] {
    auto ids = selNotes(*hp, lanes);
    if (ids.empty()) return;
    b->window()->notify(hp->place(ids, hp->ring.set.atPlayhead, lanes->selTrack), 1);
    lanes->selA = lanes->selB = NAN;
    lanes->onSel();
  };
  lanes->onDropped = [b](const std::string& msg) { Window* win = b->window(); win->notify(msg, 1); win->closeLayer(b); };
  foot->add<Button>("Capture MIDI now")->onClick = [hp, b] { b->window()->notify(hp->captureNow(), 1); };
  foot->add<Button>("History…")->onClick = [hp, b] { openCaptureHistory(*b->window(), *hp); };
  foot->add<Button>("⋯")->onClick = [hp, b] { captureMenu(*b->window(), *hp, {b->winRect().right() - 240, b->winRect().top() + 40}); };
  View* layer = w.openLayer(std::move(box), {std::max(20.f, w.size().width() / 2 - 320), 80}, false, false);
  lanes->animate();
  snd->changed();
  return layer;
}

View* openCaptureHistory(Window& w, Hub& h) {
  auto box = std::make_unique<Panel>(420);
  Panel* b = box.get();
  Hub* hp = &h;
  std::string tid = h.currentTrack();
  View* top = b->add<View>();
  top->row().alignItems(1).gap(8);
  top->add<Label>(trackLabel(h, tid), 2, Label::Ink, 600)->oneLine();
  ui::addWinTab(b, top, "Capture history");
  b->add<Label>("Takes split at a silence of " + std::to_string((int)h.ring.set.gapSec) + " s. Click takes to choose them, or drag them onto the arrangement.", 1, Label::Mut);
  ScrollView* sv = b->add<ScrollView>();
  sv->height(260);
  View* c = sv->content();
  c->gap(2);
  auto takes = std::make_shared<std::vector<Take>>(h.ring.takes(tid));
  auto sel = std::make_shared<std::vector<bool>>(takes->size(), false);
  if (!takes->empty()) (*sel)[0] = true;
  Label* info = nullptr;
  auto chosen = [takes, sel] {
    std::vector<uint64_t> ids;
    for (size_t i = 0; i < takes->size(); ++i) if ((*sel)[i]) ids.insert(ids.end(), (*takes)[i].notes.begin(), (*takes)[i].notes.end());
    return ids;
  };
  double now = h.now();
  for (size_t i = 0; i < takes->size(); ++i) {
    const Take& T = (*takes)[i];
    std::string t = noteCount(T.notes.size());
    if (!T.keys.empty()) {
      t += " · ";
      for (size_t k = 0; k < T.keys.size() && k < 3; ++k) t += (k ? ", " : "") + T.keys[k];
    }
    char d[24];
    std::snprintf(d, sizeof d, "%.0f s", T.b - T.a);
    t += " · " + std::string(d) + " · " + ago(now - T.b) + (T.used ? " · placed" : "");
    TakeRow* r = c->add<TakeRow>(h, t, dragClip(h, T.notes));
    r->setOn((*sel)[i]);
    r->onClick = [sel, i, r] { (*sel)[i] = !(*sel)[i]; r->setOn((*sel)[i]); };
    auto ids = [takes, sel, i, chosen] { return (*sel)[i] ? chosen() : (*takes)[i].notes; };  // not chosen: it alone
    r->out().make = [hp, ids](double& beats) -> std::unique_ptr<CapGhost> {
      CapturedClip C = dragClip(*hp, ids());
      if (C.notes.empty()) return nullptr;
      beats = C.len;
      return std::make_unique<CapGhost>(C);
    };
    r->onDrop = [hp, ids, b, tid](const Hub::DropSpot& d) {
      Window* win = b->window();
      win->notify(hp->placeAt(ids(), d.track, d.beat, tid), 1);
      win->closeLayer(b);
    };
  }
  if (takes->empty()) c->add<Label>("Nothing played yet. Play something; every note is kept here for a while.", 2, Label::Mut);
  info = b->add<Label>("", 1, Label::Mut);
  View* foot = b->add<View>();
  foot->row().gap(8);
  foot->add<Button>("Place at the playhead")->onClick = [hp, chosen, b, tid] { b->window()->notify(hp->place(chosen(), true, tid), 1); };
  foot->add<Button>("Where I played it")->onClick = [hp, chosen, b, tid] { b->window()->notify(hp->place(chosen(), false, tid), 1); };
  foot->add<Button>("Close")->onClick = [b] { b->window()->closeLayer(b); };
  (void)info;
  return w.openLayer(std::move(box), {std::max(20.f, w.size().width() / 2 - 210), 90}, false, true);
}

std::vector<ui::MenuItem> captureItems(Window& w, Hub& h) {
  Hub* hp = &h;
  Window* win = &w;
  auto head = [](const std::string& s) { ui::MenuItem m; m.label = s; m.disabled = true; return m; };
  auto chk = [](const std::string& l, bool on, std::function<void()> f) { ui::MenuItem m; m.label = l; m.check = true; m.checked = on; m.run = std::move(f); return m; };
  auto setP = [hp](const char* id, frame::Json v) { if (hp->prefs) hp->prefs->set(id, v); };
  std::vector<ui::MenuItem> m;
  m.push_back(head("Capture"));
  ui::MenuItem now;
  now.label = "Capture MIDI now";
  now.shortcut = frame::Registry::shortcutText(Key::C, kPrimary | kShift) + "  · " + std::to_string(h.waiting()) + " notes waiting";
  now.disabled = h.waiting() == 0;
  now.run = [hp, win] { win->notify(hp->captureNow(), 1); };
  m.push_back(now);
  ui::MenuItem op;
  op.label = "Open the capture panel";
  op.run = [hp, win] { openCapture(*win, *hp); };
  m.push_back(op);
  ui::MenuItem hi;
  hi.label = "Capture history…";
  hi.run = [hp, win] { openCaptureHistory(*win, *hp); };
  m.push_back(hi);
  m.push_back({"-"});
  m.push_back(head("A phrase ends after a silence of"));
  for (double v : {4.0, 10.0, 30.0})
    m.push_back(chk(std::to_string((int)v) + " seconds", std::fabs(h.ring.set.gapSec - v) < 0.01, [hp, v, setP] { hp->ring.set.gapSec = v; setP("midi.capGap", frame::Json(v)); }));
  m.push_back(head("Look back at most"));
  for (double v : {1.0, 5.0, 30.0})
    m.push_back(chk(v == 1 ? "1 minute" : std::to_string((int)v) + " minutes", std::fabs(h.ring.set.lookBackMin - v) < 0.01,
                    [hp, v, setP] { hp->ring.set.lookBackMin = v; setP("midi.capLookBack", frame::Json(v)); }));
  m.push_back(head("Quantize the capture"));
  const std::pair<double, const char*> qs[] = {{0, "Off: keep my timing"}, {0.25, "1/16 notes"}, {0.5, "1/8 notes"}, {1, "1/4 notes"}};
  const char* qid[] = {"off", "1/16", "1/8", "1/4"};
  for (int i = 0; i < 4; ++i) {
    double v = qs[i].first;
    std::string id = qid[i];
    m.push_back(chk(qs[i].second, std::fabs(h.ring.set.quant - v) < 1e-9, [hp, v, id, setP] { hp->ring.set.quant = v; setP("midi.capQuantize", frame::Json(id)); }));
  }
  m.push_back(head("Place it"));
  m.push_back(chk("Where I played it (when the song was running)", !h.ring.set.atPlayhead, [hp, setP] { hp->ring.set.atPlayhead = false; setP("midi.capPlace", frame::Json("played")); }));
  m.push_back(chk("At the playhead", h.ring.set.atPlayhead, [hp, setP] { hp->ring.set.atPlayhead = true; setP("midi.capPlace", frame::Json("playhead")); }));
  m.push_back(head("The capture window keeps"));
  for (double v : {30.0, 60.0, 120.0, 180.0, 300.0})
    m.push_back(chk(lenText(v), std::fabs(h.ring.set.lengthSec - v) < 0.5, [hp, v, setP] { hp->ring.set.lengthSec = v; setP("midi.capLength", frame::Json(v)); }));
  m.push_back({"-"});
  ui::MenuItem fg;
  fg.label = "Forget the notes played so far";
  fg.danger = true;
  fg.disabled = h.ring.notes().empty();
  fg.run = [hp, win] { hp->ring.forget(); ++hp->version; win->notify("Captured notes cleared.", 0); };
  m.push_back(fg);
  return m;
}

View* captureMenu(Window& w, Hub& h, SkPoint at) { return openMenu(w, captureItems(w, h), at); }

View* openChordMatch(Window& w, Hub& h) {
  auto box = std::make_unique<CmbBox>(h);
  CmbBox* b = box.get();
  b->build();
  return w.openLayer(std::move(box), {std::max(20.f, w.size().width() / 2 - 250), 50}, false, false);
}

View* openChordPicker(Window& w, Hub& h, SkPoint at) {
  auto box = std::make_unique<PickBox>(h);
  box->build();
  return w.openLayer(std::move(box), at, false, true);
}

std::unique_ptr<View> makeChordPicker(Hub& h) {
  auto box = std::make_unique<PickBox>(h);
  box->docked = true;
  box->build();
  return box;
}

View* chordPadMenu(Window& w, Hub& h, int pad, SkPoint at) {
  Hub* hp = &h;
  const ChordSet& s = h.cm.current();
  const int x = pad % 8, y = pad / 8, i = h.cm.chordIndex(x, y);
  const PadStyle now = h.cm.padStyle(pad);
  auto set = [hp, pad](PadStyle st) {
    hp->cm.setPadStyle(pad, st);
    hp->saveCmb();
    hp->cmbChanged();
    hp->repaintPush();
  };
  auto item = [&](const std::string& label, bool on, PadStyle st) {
    ui::MenuItem m;
    m.label = label;
    m.check = true;
    m.checked = on;
    m.run = [set, st] { set(st); };
    return m;
  };
  std::vector<ui::MenuItem> m;
  ui::MenuItem head;
  head.disabled = true;
  if (!h.cm.isChordPad(x, y)) head.label = "Note pad, row " + std::to_string(y + 1) + ", column " + std::to_string(x + 1);
  else head.label = "Chord " + std::to_string(i + 1) + (s.has[i] ? ": " + chordName(s.ch[i], s.cfg) : " (empty)");
  m.push_back(head);
  ui::MenuItem col, fx, br, one, all;
  col.label = "Colour";
  PadStyle st = now;
  st.color = 0;
  col.kids.push_back(item("Automatic", !now.color, st));
  for (auto& [c, name] : padColours()) { st.color = c; col.kids.push_back(item(name, now.color == c, st)); }
  fx.label = "Effect";
  st = now;
  for (int k = 0; k < (int)padEffects().size(); ++k) { st.fx = k; fx.kids.push_back(item(padEffects()[k], now.fx == k, st)); }
  br.label = "Brightness";
  st = now;
  const char* bn[3] = {"Full", "Medium", "Low"};
  for (int k = 0; k < 3; ++k) { st.bright = k; br.kids.push_back(item(bn[k], now.bright == k, st)); }
  one.label = "Reset this pad";
  one.disabled = now.plain();
  one.run = [set] { set({}); };
  all.label = "Reset every pad of this preset";
  all.disabled = s.pads.empty();
  all.run = [hp] { hp->cm.clearPadStyles(); hp->saveCmb(); hp->cmbChanged(); hp->repaintPush(); };
  m.push_back(col);
  m.push_back(fx);
  m.push_back(br);
  m.push_back({"-"});
  m.push_back(one);
  m.push_back(all);
  return openMenu(w, std::move(m), at);
}

std::vector<ui::MenuItem> chordMatchItems(Window& w, Hub& h) {
  Hub* hp = &h;
  auto done = [hp] { hp->saveCmb(); hp->cmbChanged(); hp->repaintPush(); };
  std::vector<ui::MenuItem> m;
  ui::MenuItem nw;
  nw.label = "New preset (filled from the key)";
  nw.run = [hp, done] {
    ChordSet s;
    s.name = "My preset " + std::to_string(hp->cm.own.size() + 1);
    ScaleKey k = keyOf(hp->cm.current());
    s.cfg.kr = k.r;
    s.cfg.ks = k.sn;
    fillRows(s, 4);
    hp->cm.own.push_back(s);
    hp->cm.load((int)hp->cm.own.size() - 1);
    done();
  };
  m.push_back(nw);
  ui::MenuItem cp;
  cp.label = "Copy this preset";
  cp.run = [hp, done] {
    ChordSet s = hp->cm.current();
    s.name = utf8::cut(s.name + " copy", 24);
    s.builtin = false;
    s.group = -1;
    s.pin = false;
    hp->cm.own.push_back(s);
    hp->cm.load((int)hp->cm.own.size() - 1);
    done();
  };
  m.push_back(cp);
  ui::MenuItem del;
  del.label = "Delete this preset";
  del.danger = true;
  del.disabled = hp->cm.selected() >= (int)hp->cm.own.size() || hp->cm.own.size() < 2;
  del.run = [hp, done] {
    int i = hp->cm.selected();
    if (i >= (int)hp->cm.own.size() || hp->cm.own.size() < 2) return;
    hp->cm.own.erase(hp->cm.own.begin() + i);
    hp->cm.recent.clear();
    hp->cm.load(0);
    done();
  };
  m.push_back(del);
  m.push_back({"-"});
  ui::MenuItem hn;
  hn.label = "Hint the next chords";
  hn.check = true;
  hn.checked = h.cm.hintsOn;
  hn.run = [hp, done] { hp->cm.hintsOn = !hp->cm.hintsOn; done(); };
  m.push_back(hn);
  ui::MenuItem fill;
  fill.label = "Fill empty pads from the key";
  fill.run = [hp, done] { fillRows(hp->cm.editable(), 4); done(); };
  m.push_back(fill);
  for (int dir : {-1, 1}) {
    ui::MenuItem t;
    t.label = dir < 0 ? "Every chord a step lower" : "Every chord a step higher";
    t.run = [hp, dir, done] {
      hp->cm.step(dir);
      done();
    };
    m.push_back(t);
  }
  ui::MenuItem pin;
  pin.label = "Favourite (pin) this preset";
  pin.check = true;
  pin.checked = h.cm.pinned(h.cm.selected());
  pin.run = [hp, done] { hp->cm.setPin(hp->cm.selected(), !hp->cm.pinned(hp->cm.selected())); done(); };
  m.push_back(pin);
  m.push_back({"-"});
  ui::MenuItem on;
  on.label = "Presets on the Push pads (as holding Note)";
  on.check = true;
  on.checked = h.presetsOnPads && h.presetsOnPads();
  on.disabled = !h.showPresetsOnPads;
  on.run = [hp] { if (hp->showPresetsOnPads) hp->showPresetsOnPads(!hp->presetsOnPads()); };
  m.push_back(on);
  if (h.prefs) {
    ui::MenuItem pg;
    pg.label = "Holding Note on the Push shows";
    const std::string cur = h.prefs->text("cmb.padPage");
    for (auto& [id, name] : std::vector<std::pair<std::string, std::string>>{{"groups", "Groups on the top pads, then their presets"}, {"grid", "Everything at once"}}) {
      ui::MenuItem it;
      it.label = name;
      it.check = true;
      it.checked = cur == id;
      it.run = [hp, id = id] { hp->prefs->set("cmb.padPage", frame::Json(id)); hp->repaintPush(); };
      pg.kids.push_back(it);
    }
    m.push_back(pg);
  }
  return m;
}

View* chordMatchMenu(Window& w, Hub& h, SkPoint at) { return openMenu(w, chordMatchItems(w, h), at); }

}  // namespace fn::midiwin
