// Fortuan Native (task NGP, worker midiwin): what the Capture window (capture_window.cpp) and the Capture history (windows.cpp)
// share: the window's box, small texts, and a captured part on its way onto a track.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkRRect.h"
#include "core/safe_text.h"
#include "midiwin/midiwin.h"

namespace fn::midiwin {
using namespace ui;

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

inline void drawText(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, float size, SkColor col, bool center = false) {
  SkFont f = x.text.ui();
  f.setSize(size);
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(col);
  float w = center ? utf8::width(f, s) : 0;
  utf8::draw(c, s, px - w / 2, py, f, p);
}

inline std::string ago(double s) {
  s = std::max(0.0, s);
  char b[32];
  if (s < 60) std::snprintf(b, sizeof b, "%d s ago", (int)std::lround(s));
  else if (s < 3600) std::snprintf(b, sizeof b, "%d min ago", (int)std::lround(s / 60));
  else std::snprintf(b, sizeof b, "%d h ago", (int)std::lround(s / 3600));
  return b;
}

inline std::string noteCount(size_t n) { return std::to_string(n) + (n == 1 ? " note" : " notes"); }

inline std::string trackLabel(Hub& h, const std::string& id) {
  if (h.sink) { int i = h.sink->indexOf(id); if (i >= 0) return h.sink->trackName(i); }
  return id.empty() ? "Played notes" : id;
}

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
    c->drawRRect(SkRRect::MakeRectXY(b, ui::ctlCorner(4), ui::ctlCorner(4)), p);
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1.5f);
    p.setColor(withAlpha(x.th.accent, fOver ? 1.f : 0.6f));
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.75f, 0.75f), ui::ctlCorner(4), ui::ctlCorner(4)), p);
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
inline CapturedClip dragClip(Hub& h, const std::vector<uint64_t>& ids) { return h.clipOf(ids, true); }

// task CPT: the tempo found in notes played with the song stopped, for the line at the window's top ("" = none)
inline std::string tempoText(Hub& h, const std::vector<uint64_t>& ids) {
  const Hub::Tempo T = h.tempoOf(ids);
  if (!T.free || !T.found) return "";
  char b[32];
  snprintf(b, sizeof b, "%.0f", T.bpm);
  return " · about " + std::string(b) + (T.pick == Hub::Beat::AsPlayed ? " bpm, not used" : " bpm");
}

inline std::string barsText(double beats, double barLen) {
  const double b = beats / std::max(1.0, barLen);
  const int n = std::max(1, (int)std::lround(b));
  return std::to_string(n) + (n == 1 ? " bar" : " bars");
}

inline std::string lenText(double s) {
  return s < 60 ? std::to_string((int)s) + " seconds" : std::to_string((int)(s / 60)) + (s > 60 ? " minutes" : " minute");
}

}  // namespace fn::midiwin
