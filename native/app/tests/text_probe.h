// Fortuan Native (task CTX): a canvas that draws nothing and writes down where every text lands: the ink box, the clip it
// is drawn under, and the view that drew it. findings() then says which texts are cut, spill out of the window or lie over
// each other. Used by layout_test.cpp.
#pragma once
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "core/ui/view.h"
#include "core/ui/widgets.h"
#include "include/core/SkFont.h"
#include "include/core/SkPicture.h"
#include "include/core/SkRRect.h"
#include "include/core/SkTextBlob.h"
#include "include/core/SkTypeface.h"
#include "include/utils/SkNoDrawCanvas.h"

namespace fn {

struct Finding {
  std::string kind, text, where;
  SkRect at;
};

class TextProbe : public SkNoDrawCanvas {
 public:
  TextProbe() : SkNoDrawCanvas(8000, 5000) {}
  struct Run {
    std::string s;
    SkRect ink, vis;       // pixels: the whole ink, and what the clip leaves of it
    const ui::View* v;
    int layer;
  };
  std::vector<Run> runs;
  void begin(ui::Window& w, float k) {
    runs.clear();
    fK = k;
    fLayer = 0;
    fV = nullptr;
    w.probe = this;
    w.onPaint = [this](const ui::View* v) { if (v) fV = v; else ++fLayer; };
  }
  static void end(ui::Window& w) { w.probe = nullptr; w.onPaint = nullptr; }

  // Skia's list of glyph runs has no public reader; this test links the one pinned Skia (skia.lock), so it reads the
  // fields by their place. selfCheck() fails loudly when a new Skia moves them.
  static bool selfCheck(const SkFont& f) {
    TextProbe p;
    p.drawSimpleText("Hxg 12", 6, SkTextEncoding::kUTF8, 100, 50, f, SkPaint());
    SkRect want;
    f.measureText("Hxg 12", 6, SkTextEncoding::kUTF8, &want);
    want.offset(100, 50);
    return p.runs.size() == 1 && p.runs[0].s == "Hxg 12" && std::fabs(p.runs[0].ink.left() - want.left()) < 1.5f &&
           std::fabs(p.runs[0].ink.right() - want.right()) < 1.5f && std::fabs(p.runs[0].ink.top() - want.top()) < 1.5f;
  }

 protected:
  // as a real canvas does it: into a list of glyph runs, with a place for every glyph
  void onDrawTextBlob(const SkTextBlob* b, SkScalar x, SkScalar y, const SkPaint& p) override { SkCanvas::onDrawTextBlob(b, x, y, p); }
  void onDrawGlyphRunList(const sktext::GlyphRunList& l, const SkPaint& p) override {
    if (p.getAlphaf() < 0.03f) return;
    struct List { const char* runs; size_t n; const void* blob; SkRect src; SkPoint origin; };
    const List& L = reinterpret_cast<const List&>(l);
    constexpr size_t kRun = 24 + 16 + 16 + 16 + sizeof(SkFont);  // glyphs and places, text, clusters, turns, font
    for (size_t i = 0; i < L.n; ++i) {
      const char* r = L.runs + i * kRun;
      // the glyphs and their places lie in a std::tuple; its own type knows the order (libstdc++, libc++ and Microsoft's differ)
      std::tuple<const SkGlyphID*, const SkPoint*> a;
      static_assert(sizeof a == 16);
      size_t n;
      std::memcpy((void*)&a, r, 16);
      std::memcpy(&n, r + 16, 8);
      const SkGlyphID* g = std::get<0>(a);
      const SkPoint* q = std::get<1>(a);
      add(*reinterpret_cast<const SkFont*>(r + 72), g, q, (int)n, L.origin.x(), L.origin.y());
    }
  }
  // an opaque box hides the texts painted before it
  void onDrawRect(const SkRect& r, const SkPaint& p) override { cover(r, p); }
  void onDrawRRect(const SkRRect& r, const SkPaint& p) override { cover(r.rect(), p); }
  void onDrawPaint(const SkPaint& p) override { cover(this->getLocalClipBounds(), p); }
  void onDrawPicture(const SkPicture* pic, const SkMatrix* m, const SkPaint*) override {
    this->save();
    if (m) this->concat(*m);
    pic->playback(this);
    this->restore();
  }

 private:
  void add(const SkFont& f, const SkGlyphID* g, const SkPoint* at, int n, float x, float y) {
    if (n <= 0) return;
    std::vector<SkRect> b(n);
    f.getBounds({g, (size_t)n}, {b.data(), (size_t)n}, nullptr);
    SkRect ink = SkRect::MakeEmpty();
    for (int i = 0; i < n; ++i) if (!b[i].isEmpty()) ink.join(b[i].makeOffset(at[i].x() + x, at[i].y() + y));
    if (ink.isEmpty()) return;
    Run r{read(f, g, n), this->getLocalToDeviceAs3x3().mapRect(ink), {}, fV, fLayer};
    r.vis = r.ink;
    if (!r.vis.intersect(SkRect::Make(this->getDeviceClipBounds()))) return;  // scrolled away completely
    runs.push_back(r);
  }
  void cover(const SkRect& r, const SkPaint& p) {
    if (p.getStyle() != SkPaint::kFill_Style || p.getAlphaf() < 0.97f || p.getShader() || !p.isSrcOver()) return;
    SkRect d = this->getLocalToDeviceAs3x3().mapRect(r);
    if (!d.intersect(SkRect::Make(this->getDeviceClipBounds()))) return;
    for (size_t i = runs.size(); i-- > 0;)
      if (SkRect::Intersects(runs[i].vis, d)) runs.erase(runs.begin() + i);
  }
  // glyphs back to letters (Latin, punctuation, arrows: what the app's own texts use)
  std::string read(const SkFont& f, const SkGlyphID* g, int n) {
    auto& m = fRead[f.getTypeface()->uniqueID()];
    if (m.empty()) {
      auto put = [&](int a, int z) { for (int u = a; u < z; ++u) { SkGlyphID id = f.getTypeface()->unicharToGlyph(u); if (id) m.emplace(id, u); } };
      put(32, 0x250);
      put(0x2010, 0x2300);
      put(0x25a0, 0x2700);
      m.emplace(0, '?');
    }
    std::string s;
    for (int i = 0; i < n; ++i) {
      auto it = m.find(g[i]);
      int u = it == m.end() ? '?' : it->second;
      if (u < 0x80) s += (char)u;
      else if (u < 0x800) { s += (char)(0xC0 | u >> 6); s += (char)(0x80 | (u & 63)); }
      else { s += (char)(0xE0 | u >> 12); s += (char)(0x80 | (u >> 6 & 63)); s += (char)(0x80 | (u & 63)); }
    }
    return s;
  }
  float fK = 1;
  int fLayer = 0;
  const ui::View* fV = nullptr;
  std::map<uint32_t, std::map<int, int>> fRead;

 public:
  static std::string pathOf(const ui::View* v) {
    std::string s;
    for (int i = 0; v && i < 60; ++i, v = v->parent()) {
      std::string d = v->describe();
      if (!d.empty() && d.size() < 60 && s.size() < 90) s = d + (s.empty() ? "" : " < " + s);
    }
    return s;
  }
  std::vector<Finding> findings(const ui::Window& w) const {
    std::vector<Finding> out;
    const float k = fK, tol = std::max(1.f, 1.2f * 1);  // points
    const SkRect win = SkRect::MakeWH(w.size().width() * k, w.size().height() * k);
    auto pts = [&](const SkRect& r) { return SkRect::MakeLTRB(r.left() / k, r.top() / k, r.right() / k, r.bottom() / k); };
    for (auto& r : runs) {
      int sc = 0;
      for (const ui::View* v = r.v; v; v = v->parent()) sc |= v->scrolls;
      const std::string who = pathOf(r.v);
      SkRect vis = r.vis;
      if (!vis.intersect(win)) vis = SkRect::MakeXYWH(r.ink.left(), r.ink.top(), 0, 0);
      const float dx = std::max(vis.left() - r.ink.left(), r.ink.right() - vis.right()) / k;
      const float dy = std::max(vis.top() - r.ink.top(), r.ink.bottom() - vis.bottom()) / k;
      if ((dx > tol && !(sc & 1)) || (dy > tol && !(sc & 2))) out.push_back({"cut", r.s, who, pts(r.ink)});
// a control's own text that was shortened. Names on a picture (tracks, parts of the song) may be, a menu's "Open…" is written so
      const ui::Label* l = r.v ? r.v->asLabel() : nullptr;
      if (l && l->cut() && !(sc & 4)) out.push_back({"short", r.s, who, pts(r.ink)});
    }
    for (size_t i = 0; i < runs.size(); ++i)
      for (size_t j = i + 1; j < runs.size(); ++j) {
        const Run &a = runs[i], &b = runs[j];
        if (a.layer != b.layer) continue;
        SkRect x = a.vis;
        if (!x.intersect(b.vis) || x.width() / k <= tol || x.height() / k <= tol) continue;
        if (a.s == b.s && std::fabs(a.ink.left() - b.ink.left()) < 3 * k && std::fabs(a.ink.top() - b.ink.top()) < 3 * k) continue;  // its shadow
        int sc = 0;
        for (const ui::View* v = a.v; v; v = v->parent()) sc |= v->scrolls;
        if (sc & 4) continue;
        out.push_back({"overlap", a.s + "\" and \"" + b.s, pathOf(a.v) + " / " + pathOf(b.v), pts(x)});
      }
    return out;
  }
};

}  // namespace fn
