// Fortuan Native: the Capture window (Ilja, 25 Dec 2026: "make it more simple and straightforward, and make the graphics a
// little bit more visible ... there are a lot of ticks going on"). What was played and what was heard are clips on two
// shelves, drawn as clips are in the arrangement, the newest on the right: no lanes per track, no time axis, no ticks. A
// clip has a play button; a drag takes it onto a track; a click chooses it and gives it two handles, which pull it shorter,
// as a clip's ends do. The shelves have one height, however many tracks were played.
// Before: lanes on a scrolling clock (task CPH, 21 Dec) with the phrases as blocks (24 Dec). docs/native-ui/capture-chordmatch.md.
#include <set>

#include "include/core/SkPath.h"
#include "core/ui/win_tab.h"
#include "frame/store.h"
#include "midiwin/capture_parts.h"

namespace fn::midiwin {

namespace {

const SkColor kKnobCols[] = {0xffffb36b, 0xff7fd0ff, 0xffc49bff, 0xffff8fb1, 0xff9be38a, 0xffffd76b};  // colour: one per knob, apart from each other and from the notes, in every theme

// how long ago, in steps coarse enough to stand still while one reads it
std::string about(double s) {
  if (s < 8) return "just now";
  if (s < 60) return std::to_string((int)(s / 10) * 10 + (s < 10 ? 10 : 0)) + " s ago";
  return ago(s);
}

// text that ends in "…" where it is too long
std::string fitted(const SkFont& f, const std::string& s, float room) {
  if (utf8::width(f, s) <= room) return s;
  std::string t = s;
  while (!t.empty() && utf8::width(f, t + "…") > room) utf8::pop(t);
  return t.empty() ? t : t + "…";
}

// ---------------------------------------------------------------- a shelf of clips
// What both shelves share: where the clips lie, the pointer, the choice, the handles, the drag onto a track, scrolling.
class Shelf : public View {
 public:
  struct Card {
    uint64_t id = 0;
    double a = 0, b = 0;      // its own time, seconds: the track's play clock (notes) or written sound
    float w = 100, x = 0;
    std::string track;        // "" on the sound shelf
    std::string title, foot;
    SkColor col = 0;          // 0 = the accent
    bool used = false;        // placed already
    bool live = false;        // being played now
    bool grab = true;         // there is something to take
  };
  enum Zone { Off, Body, Play, EdgeL, EdgeR };
  struct Hit { int i = -1; Zone z = Off; };
  static constexpr float kHead = 19, kCard = 96, kFoot = 17, kBar = 7, kGap = 8, kIn = 7, kMin = 96;

  explicit Shelf(Hub& h) : fH(h), fOut(h, this) {
    height(kCard + kFoot + kBar);
    fOut.make = [this](double& beats) { return ghost(beats); };
  }

  std::function<void()> onSel;                        // the choice, the pointer's place or the clips changed
  std::function<void(const std::string&)> onDropped;  // a drop placed something (the message, "" = said elsewhere)
  std::function<void()> onKeep;                       // a double-click: keep the choice
  std::set<uint64_t> chosen;
  double pa = NAN, pb = NAN;                          // the only chosen clip pulled shorter: this part of it

  const std::vector<Card>& cards() const { return fCards; }
  const Card* cardOf(uint64_t id) const {
    for (const Card& c : fCards) if (c.id == id) return &c;
    return nullptr;
  }
  const Card* only() const { return chosen.size() == 1 ? cardOf(*chosen.begin()) : nullptr; }
  bool part() const { return !std::isnan(pa); }
  void clear() {
    if (chosen.empty() && !part()) return;
    chosen.clear();
    pa = pb = NAN;
    fAnchor = 0;
    invalidate();
  }
  std::string places() const {  // for the checks: every clip's track, left edge and width
    std::string r;
    char t[48];
    for (const Card& c : fCards) { std::snprintf(t, sizeof t, ":%.1f:%.1f", rectOf(c).left(), c.w); r += " [" + c.track + t + "]"; }
    return r;
  }
  const Card* hot() const { return fHot.i >= 0 && fHot.i < (int)fCards.size() ? &fCards[(size_t)fHot.i] : nullptr; }

  // ---- places
  float total() const { return fCards.empty() ? 0 : fCards.back().x + fCards.back().w; }
  float backMax() const { return std::max(0.f, total() - bounds().width()); }
  float left() const { return -backMax() + std::min(fBack, backMax()); }  // where the first clip starts
  SkRect rectOf(const Card& c) const { return SkRect::MakeXYWH(c.x + left(), 0, c.w, kCard); }
  float xAt(const Card& c, double t) const { const SkRect r = rectOf(c); return r.left() + kIn + (float)((t - c.a) / std::max(1e-6, c.b - c.a)) * (r.width() - 2 * kIn); }
  double timeAt(const Card& c, float x) const {
    const SkRect r = rectOf(c);
    return c.a + std::clamp((x - r.left() - kIn) / std::max(1.f, r.width() - 2 * kIn), 0.f, 1.f) * (c.b - c.a);
  }
  Hit hit(SkPoint p) const {
    if (p.y() < 0 || p.y() >= kCard + kFoot) return {};
    if (const Card* c = only(); c && c->grab && p.y() < kCard) {  // the handles of the chosen clip come first
      const float l = part() ? xAt(*c, pa) : rectOf(*c).left() + 3, r = part() ? xAt(*c, pb) : rectOf(*c).right() - 3;
      const int i = (int)(c - fCards.data());
      if (std::fabs(p.x() - r) <= 7) return {i, EdgeR};
      if (std::fabs(p.x() - l) <= 7 && p.y() > kHead) return {i, EdgeL};
    }
    for (int i = (int)fCards.size(); i-- > 0;) {
      const SkRect r = rectOf(fCards[(size_t)i]);
      if (p.x() < r.left() || p.x() >= r.right()) continue;
      return {i, fCards[(size_t)i].grab && p.y() < kHead + 3 && p.x() < r.left() + 24 ? Play : Body};
    }
    return {};
  }

  // ---- drawing
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    if (fCards.empty()) {
      p.setColor(x.th.well);
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeWH(b.width(), kCard), ui::cardCorner(4), ui::cardCorner(4)), p);
      drawText(c, x, empty(), b.width() / 2, kCard / 2 + 4, x.th.fs2, x.th.mut, true);
      return;
    }
    c->save();
    c->clipRect(b);
    for (size_t i = 0; i < fCards.size(); ++i) {
      const SkRect r = rectOf(fCards[i]);
      if (r.right() > 0 && r.left() < b.width()) drawCard(c, x, fCards[i], r, (int)i == fHot.i);
    }
    if (backMax() > 0.5f) {  // there is more: how much, and where one is in it
      const float w = std::max(24.f, b.width() * b.width() / total()), at = (b.width() - w) * (1 - std::min(fBack, backMax()) / backMax());
      p.setColor(withAlpha(x.th.ink, 0.28f));
      c->drawRoundRect(SkRect::MakeXYWH(at, kCard + kFoot + 3, w, 3), ui::markCorner(1.5f), ui::markCorner(1.5f), p);
    }
    c->restore();
  }
  void drawCard(SkCanvas* c, const Ctx& x, const Card& k, SkRect r, bool hot) {
    const Theme& th = x.th;
    const bool sel = chosen.count(k.id) > 0;
    const SkColor base = k.col ? th.clipCol(k.col) : th.accent, ground = th.lk ? th.lkLane : th.display;
    const float fill = (th.lk ? th.lkClipA : 0.3f) + (sel ? 0.15f : hot ? 0.1f : 0);
    SkPaint p;
    p.setAntiAlias(true);
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(r, ui::cardCorner(4), ui::cardCorner(4)), true);
    if (k.used && !sel && !hot) c->saveLayerAlphaf(&r, 0.5f);
    p.setColor(mix(base, ground, std::min(1.f, fill)));
    c->drawRect(r, p);
    const SkColor head = sel ? mix(base, SK_ColorWHITE, 0.35f) : shade(base, th.lk && th.lkHead < 8 ? th.lkHead : -0.38f), ink = inkOn(head);
    p.setColor(head);
    c->drawRect(SkRect::MakeXYWH(r.left(), r.top(), r.width(), kHead), p);
    if (k.grab) {  // play, or stop while it is heard
      const float cx = r.left() + 12, cy = r.top() + kHead / 2;
      p.setColor(ink);
      if (heard(k)) c->drawRect(SkRect::MakeLTRB(cx - 3.5f, cy - 3.5f, cx + 3.5f, cy + 3.5f), p);
      else {
        SkPath t;
        t.moveTo(cx - 3.5f, cy - 4.5f);
        t.lineTo(cx + 5, cy);
        t.lineTo(cx - 3.5f, cy + 4.5f);
        t.close();
        c->drawPath(t, p);
      }
    }
    SkFont f = x.text.ui();
    f.setSize(th.fs1);
    const float tx = r.left() + (k.grab ? 23 : 8);
    drawText(c, x, fitted(f, k.title, r.right() - 6 - tx), tx, r.top() + 13.5f, th.fs1, ink);
    const SkRect in = SkRect::MakeLTRB(r.left() + kIn, r.top() + kHead + 7, r.right() - kIn, r.bottom() - 7);
    const SkColor pen = sel || hot ? shade(base, th.light ? -0.75f : 0.62f) : th.light && th.lkDarkInk ? shade(base, -0.74f) : shade(base, 0.45f);
    drawInside(c, x, k, in, pen);
    if (sel && part() && only()) {  // what is left out
      p.setColor(withAlpha(ground, 0.72f));
      c->drawRect(SkRect::MakeLTRB(r.left(), r.top() + kHead, xAt(k, pa), r.bottom()), p);
      c->drawRect(SkRect::MakeLTRB(xAt(k, pb), r.top() + kHead, r.right(), r.bottom()), p);
    }
    if (const double at = heardAt(k); !std::isnan(at)) {
      p.setColor(th.ink);
      const float lx = xAt(k, std::clamp(at, k.a, k.b));
      c->drawRect(SkRect::MakeXYWH(lx - 0.75f, r.top() + kHead, 1.5f, r.height() - kHead), p);
    }
    if (sel && k.grab && only()) {  // the handles
      p.setColor(inkOn(ground));
      const float l = part() ? xAt(k, pa) : r.left() + 3, q = part() ? xAt(k, pb) : r.right() - 3, m = (r.top() + kHead + r.bottom()) / 2;
      for (float e : {l, q}) {
        if (part()) c->drawRect(SkRect::MakeLTRB(e - 0.75f, r.top() + kHead, e + 0.75f, r.bottom()), p);
        c->drawRoundRect(SkRect::MakeLTRB(e - 2, m - 12, e + 2, m + 12), ui::markCorner(2), ui::markCorner(2), p);
      }
    }
    if (k.used && !sel && !hot) c->restore();
    c->restore();
    f.setSize(th.fs1);
    drawText(c, x, fitted(f, k.foot, r.width()), r.left() + 1, r.bottom() + 13, th.fs1, k.live ? th.ink : th.lab);
  }

  // ---- input
  std::string hintAt(SkPoint p) const override {
    switch (hit(p).z) {
      case Play: return "Click: listen";
      case EdgeL: case EdgeR: return "Drag: take only a part of it";
      case Body: return "Drag: onto a track · Click: choose · Shift: choose up to here · Double-click: keep · Right-click: more";
      default: return backMax() > 0 ? "Scroll: older ones" : std::string();
    }
  }
  Cursor cursorAt(SkPoint p, uint32_t mods) const override {
    if (fOut.shown()) return Cursor::Grabbing;
    const Hit h = hit(p);
    if (fEdge || h.z == EdgeL || h.z == EdgeR) return Cursor::SizeH;
    if (h.i < 0 || !fCards[(size_t)h.i].grab || h.z == Play) return Cursor::None;
    return mods & kAlt ? Cursor::Cross : Cursor::Grab;
  }
  void hoverChanged() override { if (!hovered()) setHot({}); }
  bool scroll(const ScrollEvent& e, SkPoint p) override {
    if (backMax() <= 0) return false;
    fBack = std::clamp(fBack + (std::fabs(e.dx) > std::fabs(e.dy) ? e.dx : -e.dy), 0.f, backMax());  // wheel down / swipe right = older
    setHot(hit(p));
    invalidate();
    return true;
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) {
      const Hit h = hit(p);
      if (h.i < 0) {  // beside the clips: nothing chosen; twice: back to the newest
        if (e.button != 0) return false;
        clear();
        if (e.clicks >= 2 && fBack > 0) { fBack = 0; invalidate(); }
        if (onSel) onSel();
        return false;
      }
      const Card k = fCards[(size_t)h.i];
      if (!k.grab) return true;
      if (e.button == 1) { menu(k, h, timeAt(k, p.x()), {e.x, e.y}); return true; }
      if (e.button != 0) return false;
      if (h.z == Play) { if (heard(k)) quiet(); else listen(k); return true; }
      if (h.z == EdgeL || h.z == EdgeR) {
        if (!part()) { pa = k.a; pb = k.b; }
        fEdge = h.z == EdgeL ? -1 : 1;
        return true;
      }
      if (e.clicks >= 2) {
        if (!chosen.count(k.id)) { clear(); chosen.insert(k.id); }
        if (onKeep) onKeep();
        return true;
      }
      if (e.mods & kAlt) {  // a part by hand in one go
        clear();
        chosen.insert(k.id);
        fAnchor = k.id;
        pa = pb = fFrom = timeAt(k, p.x());
        fEdge = 2;
        invalidate();
        return true;
      }
      fClick = k.id;
      fClickMods = e.mods;
      fGrab = chosen.count(k.id) ? chosen : std::set<uint64_t>{k.id};
      fGa = chosen.count(k.id) ? pa : NAN;
      fGb = chosen.count(k.id) ? pb : NAN;
      fOut.press({e.x, e.y});
      return true;
    }
    if (e.kind == PointerEvent::Move && fEdge) {
      const Card* k = only();
      if (!k) { fEdge = 0; return true; }
      const double t = timeAt(*k, p.x()), least = std::min(0.05, k->b - k->a);
      if (fEdge == 2) { pa = std::min(fFrom, t); pb = std::max(fFrom, t); }
      else if (fEdge < 0) pa = std::clamp(t, k->a, std::max(k->a, pb - least));
      else pb = std::clamp(t, std::min(k->b, pa + least), k->b);
      invalidate();
      if (onSel) onSel();
      return true;
    }
    if (e.kind == PointerEvent::Up && fEdge) {
      fEdge = 0;
      if (const Card* k = only(); !k || pb - pa < 0.05 || (pa <= k->a + 1e-6 && pb >= k->b - 1e-6)) pa = pb = NAN;  // nothing, or all of it
      invalidate();
      if (onSel) onSel();
      return true;
    }
    if (e.kind == PointerEvent::Move && fOut.on()) { fOut.move({e.x, e.y}); return true; }
    if (e.kind == PointerEvent::Up && fOut.on()) {
      const bool was = fOut.shown();
      Hub::DropSpot d;
      const bool ok = fOut.release({e.x, e.y}, d);
      if (was) {  // dropped outside the arrangement: nothing changes
        if (!ok) return true;
        const std::string msg = drop(d);
        clear();
        if (onDropped) onDropped(msg);
        if (onSel) onSel();
        return true;
      }
      choose(fClick, fClickMods);
      return true;
    }
    if (e.kind == PointerEvent::Move) setHot(hit(p));
    return false;
  }

 protected:
  virtual std::vector<Card> collect() = 0;                            // the clips as they are now, oldest first, with their widths
  virtual void drawInside(SkCanvas* c, const Ctx& x, const Card& k, SkRect in, SkColor pen) = 0;
  virtual std::string empty() const = 0;
  virtual std::unique_ptr<CapGhost> ghost(double& beats) = 0;         // of fGrab, fGa..fGb
  virtual std::string drop(const Hub::DropSpot& d) = 0;
  virtual void listen(const Card& k) = 0;
  virtual void quiet() = 0;
  virtual bool heard(const Card& k) const = 0;
  virtual double heardAt(const Card& k) const = 0;                    // in the clip's time, NaN = it is not heard
  virtual void menu(const Card& k, const Hit& h, double at, SkPoint win) = 0;
  virtual bool runs() const { return false; }                         // only neighbours can be chosen together

  // true = something is different from what is shown
  bool renew() {
    std::vector<Card> n = collect();
    float x = 0;
    for (Card& c : n) { c.x = x; x += c.w + kGap; }
    bool same = n.size() == fCards.size();
    for (size_t i = 0; same && i < n.size(); ++i)
      same = n[i].id == fCards[i].id && n[i].foot == fCards[i].foot && n[i].title == fCards[i].title && n[i].col == fCards[i].col && n[i].used == fCards[i].used &&
             n[i].live == fCards[i].live && std::fabs(n[i].x - fCards[i].x) < 0.01f && std::fabs(n[i].w - fCards[i].w) < 0.01f && n[i].a == fCards[i].a && n[i].b == fCards[i].b;
    if (same) return false;
    if (fBack > 0 && !fCards.empty() && !n.empty()) fBack = std::max(0.f, fBack + (n.back().x + n.back().w) - total());  // looking at older ones: they stay where they are
    fCards = std::move(n);
    for (auto it = chosen.begin(); it != chosen.end();) it = cardOf(*it) ? std::next(it) : chosen.erase(it);
    if (const Card* k = only(); part() && k) { pa = std::max(pa, k->a); if (pb - pa < 0.05) pa = pb = NAN; }
    if (chosen.empty()) { pa = pb = NAN; fEdge = 0; }
    if (!fOut.on()) setHot(window() && hovered() ? hit(toLocal(window()->pointerPos())) : Hit{}, true);
    invalidate();
    return true;
  }
  void setHot(Hit h, bool quietly = false) {
    if (h.i == fHot.i && h.z == fHot.z) return;
    fHot = h;
    invalidate();
    if (onSel && !quietly) onSel();
  }
  void choose(uint64_t id, uint32_t mods) {
    const Card* k = cardOf(id);
    if (!k) return;
    const Card* from = cardOf(fAnchor);
    if (!from || from->track != k->track) { if (mods & (kShift | kPrimary)) clear(); from = nullptr; }
    pa = pb = NAN;
    if (from && ((mods & kShift) || (runs() && (mods & kPrimary)))) {  // up to here
      const size_t a = std::min(from - fCards.data(), k - fCards.data()), b = std::max(from - fCards.data(), k - fCards.data());
      for (size_t i = a; i <= b; ++i) if (fCards[i].track == k->track && fCards[i].grab) chosen.insert(fCards[i].id);
    } else if (mods & kPrimary) {  // one more, or one less
      if (!chosen.erase(id)) chosen.insert(id);
      fAnchor = id;
    } else {
      const bool was = chosen.size() == 1 && chosen.count(id);
      chosen.clear();
      if (!was) chosen.insert(id);
      fAnchor = was ? 0 : id;
    }
    invalidate();
    if (onSel) onSel();
  }

  Hub& fH;
  OutDrag fOut;
  std::vector<Card> fCards;
  std::set<uint64_t> fGrab;   // what the drag takes out, and the part of it
  double fGa = NAN, fGb = NAN;
  float fBack = 0;            // how far back one has scrolled, points; 0 = the newest are seen

 private:
  Hit fHot;
  int fEdge = 0;              // a handle is held: -1 the left, 1 the right, 2 a part drawn with Alt
  double fFrom = 0;
  uint64_t fClick = 0, fAnchor = 0;
  uint32_t fClickMods = 0;
};

// ---------------------------------------------------------------- what you played: one clip per phrase, all tracks together
class NoteShelf : public Shelf {
 public:
  explicit NoteShelf(Hub& h) : Shelf(h) {}
  void start() { renew(); wakeAt(now()); }

  // the notes a clip stands for, or the part of it between a and b
  std::vector<uint64_t> notesOf(const std::set<uint64_t>& ids, double a, double b) const {
    std::vector<uint64_t> r;
    for (const Phrase& P : fPh) {
      if (!ids.count(P.id())) continue;
      for (uint64_t id : P.notes)
        if (const PlayedNote* n = fH.ring.note(id)) if (std::isnan(a) || (n->c0 >= a - 1e-6 && n->c0 <= b + 1e-6)) r.push_back(id);
    }
    return r;
  }
  std::vector<uint64_t> ids() const { return notesOf(chosen, pa, pb); }
  // the newest phrase that is not placed yet: what Keep means with nothing chosen
  std::vector<uint64_t> latest() const {
    for (size_t i = fPh.size(); i-- > 0;) if (fPh[i].unused > 0 && !fPh[i].notes.empty()) return fPh[i].notes;
    return {};
  }
  std::string trackOf(const std::vector<uint64_t>& ids) const {
    const PlayedNote* n = ids.empty() ? nullptr : fH.ring.note(ids.back());
    return n ? n->track : std::string();
  }
  // one line about the clip under the pointer or the choice, "" = neither
  std::string say() const {
    auto line = [&](const std::vector<uint64_t>& n) { return trackLabel(fH, trackOf(n)) + " · " + noteCount(n.size()) + tempoText(fH, n); };
    if (const Card* k = hot(); k && k->grab && !chosen.count(k->id)) return line(notesOf({k->id}, NAN, NAN)) + (k->used ? " · placed already" : "");
    if (chosen.empty()) return {};
    const auto n = ids();
    if (n.empty()) return "No notes in that part.";
    return (chosen.size() > 1 ? std::to_string(chosen.size()) + " phrases · " : part() ? "A part of it · " : "") + line(n);
  }

  // Nothing is drawn while nothing moves: a look four times a second finds a new "20 s ago" or a renamed track; while a key
  // is held or a clip is heard, 30 pictures a second.
  void wake(double t) override {
    look();
    if (busy()) animate(); else wakeAt(t + 0.25);
  }
  bool tick(double t) override {
    if (!busy()) { look(); invalidate(); wakeAt(t + 0.25); return false; }
    if (t - fLast >= 1 / 30.0 - 0.002) { fLast = t; look(); if (fH.listening()) invalidate(); }
    return true;
  }
  std::string describe() const override {
    char t[64];
    std::snprintf(t, sizeof t, "capture notes %d back %.0f", (int)fCards.size(), fBack);
    return t + places();
  }

 protected:
  bool busy() const { return fH.listening() || !fH.ring.openNotes(0).empty(); }
  void look() { if (renew() && onSel) onSel(); }
  std::vector<Card> collect() override {
    const double now = fH.now();
    const auto open = fH.ring.openNotes(now);
    if (fSeen != fH.version) {  // phrases are worked out again only when something was played, placed or forgotten
      fSeen = fH.version;
      fDone.clear();
      for (const std::string& t : fH.ring.tracks()) for (Phrase& P : fH.ring.phrases(t)) fDone.push_back({std::move(P), 0});
    }
    // how many bars a phrase is, as it would be kept (its tempo is looked for in the playing: half a millisecond each). The
    // newest first and a few at a time; a finished phrase keeps its length until a tempo or a pick changes
    const std::string rules = std::to_string(fH.tempoPicks) + "|" + std::to_string(fH.sink ? fH.sink->bpm() : 120) + "|" + std::to_string(fH.ring.set.findTempo) + std::to_string(fH.sink && fH.sink->blank());
    if (rules != fRules || fLen.size() > 4000) { fRules = rules; fLen.clear(); }
    int few = 6;
    for (size_t i = fDone.size(); i-- > 0;) {
      const Phrase& P = fDone[i].first;
      const std::pair<uint64_t, size_t> key{P.id(), P.notes.size()};
      auto it = fLen.find(key);
      if (it == fLen.end() && few-- > 0) {
        const song::SigMap bars = fH.sink && fH.sink->sigs() ? *fH.sink->sigs() : song::SigMap();
        it = fLen.emplace(key, dragClip(fH, P.notes).len / std::max(1.0, bars.at(0).barLen())).first;
      }
      fDone[i].second = it == fLen.end() ? 0 : it->second;
    }
    struct Row { Phrase P; double bars; bool live; };
    std::vector<Row> rows;
    for (auto& d : fDone) rows.push_back({d.first, d.second, false});
    for (const PlayedNote& n : open) {  // keys held now: they go on with the last phrase of their track, or start one
      Row* r = nullptr;
      for (Row& q : rows) if (q.P.track == n.track && (!r || q.P.b > r->P.b)) r = &q;
      if (r && (r->live || n.t0 - r->P.b < fH.ring.pause(0))) {
        r->P.b = now;
        r->P.c1 = std::max(r->P.c1, n.c1);
        r->live = true;
      } else {
        Phrase P;
        P.track = n.track;
        P.a = n.t0;
        P.b = now;
        P.c0 = n.c0;
        P.c1 = n.c1;
        rows.push_back({P, 0, true});
      }
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.P.b < b.P.b; });
    std::vector<Card> out;
    fPh.clear();
    for (Row& r : rows) {
      Card k;
      k.id = r.P.id();
      k.grab = !r.P.notes.empty();
      k.a = r.P.c0;
      k.b = std::max(r.P.c0 + 0.2, r.P.c1);
      k.track = r.P.track;
      k.w = std::clamp(56 + 17 * (float)(k.b - k.a), kMin, 380.f);
      k.title = trackLabel(fH, r.P.track);
      if (fH.sink) if (const int i = fH.sink->indexOf(r.P.track); i >= 0) k.col = fH.sink->trackColor(i);
      k.live = r.live;
      k.used = k.grab && !r.live && r.P.unused == 0;
      const int bars = std::max(1, (int)std::lround(r.bars));
      k.foot = r.live ? "playing now" : k.used ? "✓ placed" : (r.bars > 0 ? std::to_string(bars) + (bars == 1 ? " bar · " : " bars · ") : "") + about(now - r.P.b);
      out.push_back(k);
      fPh.push_back(std::move(r.P));
    }
    return out;
  }
  void drawInside(SkCanvas* c, const Ctx& x, const Card& k, SkRect in, SkColor pen) override {
    std::vector<PlayedNote> N;
    const Phrase* P = nullptr;
    for (const Phrase& q : fPh) if (q.track == k.track && q.c0 == k.a) P = &q;
    if (P) for (uint64_t id : P->notes) if (const PlayedNote* n = fH.ring.note(id)) N.push_back(*n);
    const size_t done = N.size();
    if (k.live) for (const PlayedNote& n : fH.ring.openNotes(fH.now())) if (n.track == k.track) N.push_back(n);
    if (N.empty()) return;
    int lo = 127, hi = 0;
    for (const PlayedNote& n : N) { lo = std::min(lo, n.p); hi = std::max(hi, n.p); }
    const int rows = std::max(8, hi - lo + 1);  // at least 8, so that neighbours stay neighbours
    const float nh = std::clamp(in.height() / (float)rows, 2.5f, 8.f), step = (in.height() - nh) / (float)(rows - 1);
    const float off = (float)(rows - (hi - lo + 1)) / 2;
    SkPaint p;
    p.setAntiAlias(true);
    for (size_t i = 0; i < N.size(); ++i) {
      const float xa = xAt(k, N[i].c0), xb = std::max(xa + 2.5f, xAt(k, std::min(N[i].c1, k.b)) - 0.5f), y = in.top() + ((float)(hi - N[i].p) + off) * step;
      p.setColor(i < done ? pen : x.th.ink);  // held now: bright
      c->drawRoundRect(SkRect::MakeLTRB(xa, y, xb, y + nh), ui::markCorner(1.5f), ui::markCorner(1.5f), p);
    }
    std::vector<std::string> knobs;  // the knobs turned meanwhile: a line of dots each, along the foot
    for (const CtlMove& m : fH.ring.moves()) {
      if (m.track != k.track || m.c < k.a || m.c > k.b) continue;
      auto it = std::find(knobs.begin(), knobs.end(), m.label);
      if (it == knobs.end()) { knobs.push_back(m.label); it = knobs.end() - 1; }
      p.setColor(kKnobCols[(it - knobs.begin()) % 6]);
      c->drawCircle(xAt(k, m.c), in.bottom() + 3 - (float)std::clamp(m.value, 0.0, 1.0) * 12, 1.3f, p);
    }
  }
  std::string empty() const override { return "Play something. Every phrase you play becomes a clip here."; }
  std::unique_ptr<CapGhost> ghost(double& beats) override {
    CapturedClip C = dragClip(fH, notesOf(fGrab, fGa, fGb));
    if (C.notes.empty()) return nullptr;
    beats = C.len;
    return std::make_unique<CapGhost>(C);
  }
  std::string drop(const Hub::DropSpot& d) override {
    const auto n = notesOf(fGrab, fGa, fGb);
    return fH.placeAt(n, d.track, d.beat, trackOf(n));
  }
  void listen(const Card& k) override {
    fH.sound.stopHear();
    fH.listen(chosen.count(k.id) ? ids() : notesOf({k.id}, NAN, NAN));
  }
  void quiet() override { fH.stopListen(); }
  bool heard(const Card& k) const override {
    if (!fH.listening() || !k.grab) return false;
    for (const Phrase& P : fPh)
      if (P.id() == k.id) for (uint64_t id : fH.listenIds()) if (std::find(P.notes.begin(), P.notes.end(), id) != P.notes.end()) return true;
    return false;
  }
  double heardAt(const Card& k) const override {
    const double t = fH.listenAt();
    if (std::isnan(t) || !k.grab) return NAN;
    const PlayedNote* at = nullptr;
    for (uint64_t id : fH.listenIds()) if (const PlayedNote* n = fH.ring.note(id)) if (n->t0 <= t + 1e-6 && (!at || n->t0 > at->t0)) at = n;
    if (!at || at->track != k.track || at->c0 < k.a - 1e-6 || at->c0 > k.b + 1e-6) return NAN;
    return at->c0 + (t - at->t0);
  }
  void menu(const Card& k, const Hit& h, double clock, SkPoint at) override {
    const bool mine = chosen.count(k.id) && (chosen.size() > 1 || part());  // the entries mean the whole choice
    const std::vector<uint64_t> take = mine ? ids() : notesOf({k.id}, NAN, NAN);
    if (take.empty()) return;
    const std::string track = k.track;
    Hub* hp = &fH;
    Window* win = window();
    std::vector<ui::MenuItem> m;
    auto item = [&](const std::string& label, std::function<void()> run, bool off = false) {
      ui::MenuItem i;
      i.label = label;
      i.run = std::move(run);
      i.disabled = off;
      m.push_back(std::move(i));
    };
    auto head = [&](const std::string& label) {
      ui::MenuItem i;
      i.label = label;
      i.head = true;
      m.push_back(std::move(i));
    };
    head((chosen.size() > 1 && mine ? std::to_string(chosen.size()) + " phrases · " : "") + noteCount(take.size()));
    item("Listen", [hp, take] { hp->sound.stopHear(); hp->listen(take); });
    item("Keep where I played it", [hp, win, take, track] { win->notify(hp->place(take, false, track), 1); });
    item("Keep at the playhead", [hp, win, take, track] { win->notify(hp->place(take, true, track), 1); });
    // task CPT: played with the song stopped and a beat was found: which tempo it counts as
    if (const Hub::Tempo T = fH.tempoOf(take); T.free && T.found) {
      const double found = T.pick == Hub::Beat::Half ? T.bpm * 2 : T.pick == Hub::Beat::Double ? T.bpm / 2 : T.bpm;
      auto whole = [](double bpm) { char t[24]; snprintf(t, sizeof t, "%.0f", bpm); return std::string(t); };
      auto tempo = [&](Hub::Beat b, const std::string& label) {
        ui::MenuItem i;
        i.label = label;
        i.check = true;
        i.checked = T.pick == b;
        i.run = [hp, take, b] { hp->pickTempo(take, b); };
        m.push_back(std::move(i));
      };
      m.push_back({"-"});
      head(T.blank ? "The tempo you played: the song takes it" : "The tempo you played: laid onto the song's beat");
      tempo(Hub::Beat::Auto, "About " + whole(found) + " bpm");
      if (T.blank && found / 2 >= 30) tempo(Hub::Beat::Half, "Half: " + whole(found / 2) + " bpm");
      if (T.blank && found * 2 <= 300) tempo(Hub::Beat::Double, "Twice: " + whole(found * 2) + " bpm");
      tempo(Hub::Beat::AsPlayed, "Not used: as played, at the song's " + whole(T.song) + " bpm");
    }
    m.push_back({"-"});
    bool before = false, canCut = false;  // a phrase of this track lies before it; a note of it starts after the pointer
    for (const Phrase& P : fPh) if (P.track == track && P.c0 < k.a) before = true;
    for (uint64_t id : notesOf({k.id}, NAN, NAN)) if (const PlayedNote* n = fH.ring.note(id)) canCut = canCut || (n->c0 >= clock && id != k.id);
    item("Join with the phrase before", [hp, id = k.id] { if (hp->ring.joinBefore(id)) hp->changed(); }, !before);
    item("Split here", [hp, track, clock] { if (hp->ring.cutAt(track, clock)) hp->changed(); }, !canCut);
    m.push_back({"-"});
    ui::MenuItem fg;
    fg.label = mine && chosen.size() > 1 ? "Forget these phrases" : mine ? "Forget this part" : "Forget this phrase";
    fg.danger = true;
    fg.run = [hp, take] { hp->forgetNotes(take); };
    m.push_back(fg);
    openMenu(*win, std::move(m), at);
    (void)h;
  }

 private:
  std::vector<Phrase> fPh;                             // as fCards
  std::vector<std::pair<Phrase, double>> fDone;        // the finished ones, with their length in bars
  std::map<std::pair<uint64_t, size_t>, double> fLen;  // lengths by first note and number of notes
  std::string fRules;                                  // what those lengths were worked out with
  uint64_t fSeen = ~0ull;
  double fLast = -1;
};

// ---------------------------------------------------------------- what you heard: one clip per stretch of sound
// Asks for new peaks about seven times a second while the window is open and the buffer listens (task RECB), and paints only
// when some came. All of it fits the shelf: the buffer is never longer than it was told to be.
class SoundShelf : public Shelf {
 public:
  explicit SoundShelf(Hub& h) : Shelf(h) {
    fH.sound.onChange = [this] { changed(); };
    fH.sound.onHear = [this] { fT0 = fH.now(); invalidate(); animate(); };
  }
  ~SoundShelf() override {
    fH.sound.onChange = nullptr;
    fH.sound.onHear = nullptr;
    fH.sound.stopHear();
  }
  // the chosen stretch of sound, from the first chosen clip to the last; false = nothing chosen
  bool span(double& a, double& b) const { return spanOf(chosen, pa, pb, a, b); }
  bool latest(double& a, double& b) const {
    if (fCards.empty()) return false;
    a = fCards.back().a;
    b = fCards.back().b;
    return true;
  }
  std::string say() const {
    double a, b;
    if (const Card* k = hot(); k && !chosen.count(k->id)) return clockText(k->b - k->a) + " of sound";
    if (!span(a, b)) return {};
    return (part() ? "A part of it · " : "") + clockText(b - a) + " of sound";
  }
  void changed() {
    const bool on = fH.sound.source() != SoundBuffer::Off;
    if (hidden() == on) { setHidden(!on); relayout(); }
    if (!fAwake && window() && on) { fAwake = true; wakeAt(window()->now()); }
    renew();
    invalidate();
    if (onSel) onSel();
  }
  void wake(double t) override {
    if (fH.sound.source() == SoundBuffer::Off) { fAwake = false; return; }
    fH.sound.poll();
    if (renew() && onSel) onSel();  // also when the shelf has its width only now
    wakeAt(t + 0.14);
  }
  bool tick(double) override {
    if (!fH.sound.hearing()) { invalidate(); return false; }
    if (fH.sound.hearFrom() + (fH.now() - fT0) >= fH.sound.hearTo()) { fH.sound.stopHear(); return false; }
    invalidate();
    return true;
  }
  void stilled() override { fAwake = false; }
  std::string describe() const override { return "capture sound " + std::to_string(fCards.size()) + " " + clockText(fH.sound.now()) + places(); }

 protected:
  bool runs() const override { return true; }
  bool spanOf(const std::set<uint64_t>& ids, double qa, double qb, double& a, double& b) const {
    if (!std::isnan(qa) && ids.size() == 1) { a = qa; b = qb; return true; }
    a = 1e300;
    b = -1e300;
    for (const Card& k : fCards) if (ids.count(k.id)) { a = std::min(a, k.a); b = std::max(b, k.b); }
    return b > a;
  }
  std::vector<Card> collect() override {
    const SoundBuffer& S = fH.sound;
    std::vector<Card> out;
    fLoud = 0;
    if (S.source() == SoundBuffer::Off || S.now() <= 0) { fKnown.clear(); return out; }
    std::vector<std::pair<uint64_t, SoundPart>> known;
    double all = 0;
    for (const SoundPart& q : S.parts()) {
      Card k;
      for (auto& o : fKnown)  // the same stretch as before: its start may leave the buffer, its end may grow
        if (o.second.a < q.b && o.second.b > q.a) { k.id = o.first; break; }
      for (auto& o : known) if (o.first == k.id) k.id = 0;
      if (!k.id) k.id = ++fNext;
      known.push_back({k.id, q});
      k.a = std::max(q.a, S.oldest());
      k.b = q.b;
      k.title = S.source() == SoundBuffer::Input ? "Input" : "Mix";
      k.live = S.live() && S.now() - q.b < 0.5;
      k.foot = clockText(k.b - k.a) + (k.live ? " · now" : "");
      all += k.b - k.a;
      out.push_back(k);
    }
    fKnown = std::move(known);
    // as wide as they are long, never under kMin, together as wide as the shelf (at most 40 points a second)
    const float room = std::max(100.f, bounds().width()) - kGap * (float)(out.empty() ? 0 : out.size() - 1);
    double rest = all, free = room;
    std::vector<bool> least(out.size(), false);
    for (bool again = true; again;) {
      again = false;
      const double k = rest > 0 ? std::min(40.0, free / rest) : 40;
      for (size_t i = 0; i < out.size(); ++i) {
        if (least[i]) continue;
        out[i].w = (float)std::max(0.0, (out[i].b - out[i].a) * k);
        if (out[i].w < kMin) { out[i].w = kMin; least[i] = true; rest -= out[i].b - out[i].a; free -= kMin; again = true; }
      }
    }
    for (const Card& k : out) fLoud = std::max(fLoud, top(k.a, k.b));
    return out;
  }
  // the highest peak of each point, faint, and the usual height around it, full: hits and body can be told apart. The
  // loudest moment fills the clip, however quiet the song is.
  void drawInside(SkCanvas* c, const Ctx& x, const Card& k, SkRect in, SkColor pen) override {
    const float half = in.height() / 2, mid = in.centerY(), k1 = fLoud > 1e-5f ? 1 / fLoud : 0;
    SkPaint tips, body;
    tips.setColor(withAlpha(pen, 0.45f));
    body.setColor(pen);
    const double st = fH.sound.step();
    const SkRect see = SkRect::MakeLTRB(std::max(in.left(), 0.f), in.top(), std::min(in.right(), bounds().width()), in.bottom());
    for (float px = see.left(); px < see.right(); px += 1) {
      const double t = timeAt(k, px), t1 = timeAt(k, px + 1);
      const float h = std::max(0.75f, std::pow(std::min(1.f, top(t, t1) * k1), 0.8f) * half);
      float sum = 0;
      int n = 0;
      for (int64_t i = (int64_t)std::floor(t / st) - 3, e = (int64_t)std::floor(t1 / st) + 3; i <= e; ++i, ++n) sum += fH.sound.peak(i);
      const float m = std::min(h, std::max(0.75f, std::pow(std::min(1.f, sum / (float)std::max(1, n) * k1), 0.8f) * half * 0.8f));
      c->drawRect(SkRect::MakeXYWH(px, mid - h, 1, 2 * h), tips);
      c->drawRect(SkRect::MakeXYWH(px, mid - m, 1, 2 * m), body);
    }
    (void)x;
  }
  std::string empty() const override { return "Waiting for sound."; }
  std::unique_ptr<CapGhost> ghost(double& beats) override {
    double a, b;
    if (!spanOf(fGrab, fGa, fGb, a, b)) return nullptr;
    fDa = a;
    fDb = b;
    beats = (b - a) * (fH.sink ? fH.sink->bpm() : 120) / 60;
    std::vector<float> p(60);
    for (size_t i = 0; i < p.size(); ++i) p[i] = top(a + (b - a) * (double)i / 60, a + (b - a) * (double)(i + 1) / 60) * (fLoud > 1e-5f ? 1 / fLoud : 0);
    return std::make_unique<CapGhost>(std::move(p), clockText(b - a));
  }
  std::string drop(const Hub::DropSpot& d) override { fH.sound.keep(fDa, fDb, d.track, d.beat); return {}; }  // it says so itself when it is there
  void listen(const Card& k) override {
    fH.stopListen();
    double a = k.a, b = k.b;
    if (chosen.count(k.id)) span(a, b);
    fH.sound.hear(a, b);
  }
  void quiet() override { fH.sound.stopHear(); invalidate(); }
  bool heard(const Card& k) const override { return fH.sound.hearing() && fH.sound.hearFrom() < k.b && fH.sound.hearTo() > k.a; }
  double heardAt(const Card& k) const override {
    if (!fH.sound.hearing()) return NAN;
    const double t = fH.sound.hearFrom() + (fH.now() - fT0);
    return t >= k.a && t <= k.b ? t : NAN;
  }
  void menu(const Card& k, const Hit&, double, SkPoint at) override {
    double a = k.a, b = k.b;
    if (chosen.count(k.id)) span(a, b);
    Hub* hp = &fH;
    std::vector<ui::MenuItem> m;
    auto item = [&](const std::string& label, std::function<void()> run) {
      ui::MenuItem i;
      i.label = label;
      i.run = std::move(run);
      m.push_back(std::move(i));
    };
    item("Listen", [hp, a, b] { hp->stopListen(); hp->sound.hear(a, b); });
    item("Keep " + clockText(b - a) + " as a clip", [hp, a, b] { hp->sound.keep(a, b); });
    item("Keep all the sound, " + clockText(fH.sound.now() - fH.sound.oldest()), [hp] { hp->sound.keep(hp->sound.oldest(), hp->sound.now()); });
    openMenu(*window(), std::move(m), at);
  }

 private:
  float top(double a, double b) const {
    const double st = fH.sound.step();
    float m = 0;
    for (int64_t i = (int64_t)std::floor(a / st), e = std::max(i, (int64_t)std::ceil(b / st) - 1); i <= e; ++i) m = std::max(m, fH.sound.peak(i));
    return m;
  }
  bool fAwake = false;
  float fLoud = 0;                                    // the highest peak shown
  double fDa = 0, fDb = 0, fT0 = 0;                   // what a drag takes; when Listen began
  std::vector<std::pair<uint64_t, SoundPart>> fKnown;  // which stretch has which number
  uint64_t fNext = 0;
};

View* gCapture = nullptr;  // the open Capture window: asking for it again brings it to the front

}  // namespace

View* openCapture(Window& w, Hub& h) {
  if (gCapture && w.hasLayer(gCapture)) { w.raise(gCapture); return gCapture; }
  auto box = std::make_unique<Panel>(720);
  Panel* b = box.get();
  Hub* hp = &h;
  View* top = b->add<View>();
  top->row().alignItems(1).gap(8);
  top->add<Label>("What you played", 2, Label::Ink)->oneLine().grow();
  ui::addWinTab(b, top, "Capture", {}, [hp, b] { return captureItems(*b->window(), *hp); });
  NoteShelf* notes = b->add<NoteShelf>(h);

  View* mid = b->add<View>();
  mid->row().alignItems(1).gap(6);
  mid->add<Label>("What you heard", 2, Label::Ink)->oneLine();
  mid->add<View>()->width(6);
  std::vector<std::pair<SoundBuffer::Source, Button*>> src;
  const std::pair<SoundBuffer::Source, const char*> kSrc[] = {{SoundBuffer::Off, "Off"}, {SoundBuffer::Mix, "Mix"}, {SoundBuffer::Input, "Input"}};
  for (auto& k : kSrc) {
    src.push_back({k.first, mid->add<Button>(k.second)});
    src.back().second->onClick = [hp, s = k.first] { hp->sound.listen(s); };
  }
  src[1].second->tip = "Remembers what comes out of the song";
  src[2].second->tip = "Remembers what comes into your sound card";
  mid->add<View>()->grow();
  Button* lenB = mid->add<Button>("The last " + lenText(clampLength(h.ring.set.lengthSec)) + " ▾");
  lenB->onClick = [hp, lenB] {
    std::vector<ui::MenuItem> m;
    for (double s : {30.0, 60.0, 120.0, 180.0, 300.0}) {
      ui::MenuItem it;
      it.label = lenText(s);
      it.check = true;
      it.checked = std::fabs(hp->ring.set.lengthSec - s) < 0.5;
      it.run = [hp, s, lenB] {
        hp->ring.set.lengthSec = s;
        if (hp->prefs) hp->prefs->set("midi.capLength", frame::Json(s));
        if (View::alive(lenB)) lenB->setText("The last " + lenText(s) + " ▾");
      };
      m.push_back(it);
    }
    openMenu(*lenB->window(), std::move(m), {lenB->winRect().left(), lenB->winRect().bottom() + 2});
  };
  SoundShelf* snd = b->add<SoundShelf>(h);

  View* foot = b->add<View>();
  foot->row().alignItems(1).gap(8);
  // what is under the pointer or chosen, in one line; with nothing of either, how it works
  Label* info = foot->add<Label>("", 1, Label::Mut);
  info->oneLine().grow();
  Button* keep = foot->add<Button>("Keep the latest");
  keep->tip = "Makes a clip of it in the song";

  // one choice in the window: choosing on one shelf lets go of the other. Keep means it, or else the newest phrase
  struct State { std::string say, keep = "Keep the latest"; bool in = false; };
  auto st = std::make_shared<State>();
  auto refresh = [hp, notes, snd, info, keep, src, lenB, st](int from) {
    if (st->in) return;
    st->in = true;
    if (from == 1 && !notes->chosen.empty()) snd->clear();
    if (from == 2 && !snd->chosen.empty()) notes->clear();
    st->in = false;
    const bool on = hp->sound.source() != SoundBuffer::Off;
    for (auto& k : src) k.second->setOn(k.first == hp->sound.source());
    if (lenB->hidden() == on) lenB->setHidden(!on);
    double a, c;
    const bool own = !notes->chosen.empty() || !snd->chosen.empty();
    const bool can = !notes->chosen.empty() ? !notes->ids().empty() : !snd->chosen.empty() || !notes->latest().empty() || (notes->cards().empty() && snd->latest(a, c));
    keep->setEnabled(can);
    const size_t n = notes->chosen.size();
    const std::string k = !own ? "Keep the latest" : n > 1 ? "Keep these " + std::to_string(n) : notes->part() || snd->part() ? "Keep this part" : "Keep this";
    std::string s = notes->hot() || snd->chosen.empty() ? notes->say() : std::string();
    if (snd->hot() || s.empty()) if (const std::string q = snd->say(); !q.empty()) s = q;
    if (s.empty()) s = notes->cards().empty() && snd->cards().empty() ? "" : "Drag a clip onto a track.";
    if (k != st->keep) keep->setText(st->keep = k);
    if (s != st->say) info->setText(st->say = s);
  };
  notes->onSel = [refresh] { refresh(1); };
  snd->onSel = [refresh] { refresh(2); };
  hp->onListen = [notes] { notes->invalidate(); notes->animate(); };
  b->onClose = [hp] { gCapture = nullptr; hp->onListen = nullptr; hp->stopListen(); };
  auto keepNow = [hp, notes, snd, b] {
    double a, c;
    if (!snd->chosen.empty() || (notes->cards().empty() && snd->latest(a, c))) {
      if (!snd->chosen.empty()) snd->span(a, c);
      hp->sound.stopHear();
      hp->sound.keep(a, c);
      snd->clear();
      snd->onSel();
      return;
    }
    const auto ids = notes->chosen.empty() ? notes->latest() : notes->ids();
    if (ids.empty()) return;
    hp->stopListen();
    b->window()->notify(hp->place(ids, hp->ring.set.atPlayhead, notes->trackOf(ids)), 1);
    notes->clear();
    notes->onSel();
  };
  keep->onClick = keepNow;
  notes->onKeep = [notes, keepNow] { notes->onSel(); keepNow(); };
  snd->onKeep = [snd, keepNow] { snd->onSel(); keepNow(); };
  // a drop leaves the window open: the clip is dimmed (placed), the next one can follow
  notes->onDropped = [hp, b](const std::string& msg) { hp->stopListen(); b->window()->notify(msg, 1); };
  snd->onDropped = [hp](const std::string&) { hp->sound.stopHear(); };
  View* layer = w.openLayer(std::move(box), {std::max(20.f, w.size().width() / 2 - 360), 80}, false, false);
  gCapture = layer;
  notes->start();
  snd->changed();
  refresh(0);
  return layer;
}

}  // namespace fn::midiwin
