// Fortuan Native: the Mixer's picture menu, in two halves (Ilja's pick, 23 Dec 2026). On the left the four pictures that
// tell you something (Tone, Clash, Punch, Ride), on the right the five that show the sound (Wave, Spectrum, Spectrogram,
// EQ curve, Stereoscope) and "None". Each entry is a small picture, its name and one line on what it is for. Under them:
// the colours and the look of the picture in use and the stereo picture as drop-downs. It opens from the Picture button
// on the Mixer's pill (every channel) and with a right-click on one channel's picture (that channel's own).
#include <algorithm>
#include <string>

#include "core/safe_text.h"
#include "core/ui/win_tab.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "mixer/mixer.h"
#include "mixer/mixer_look.h"
#include "mixer/pic_view.h"
#include "pianoroll/tick_line.h"
#include "yoga/Yoga.h"

namespace fn::ui {
namespace {

// one picture: a click chooses it
class PicRow : public View {
 public:
  PicRow(std::string look, const std::string& name, const std::string& what) : fLook(std::move(look)), fName(name) {
    row().alignItems(1).gap(9).padding(6, 8);
    outset = 0;
    add<View>()->width(34).height(24);  // the picture's room (painted here)
    View* t = add<View>();
    t->grow().shrink(1).gap(1);
    t->add<Label>(name, 2, Label::Ink, 600)->oneLine();
    t->add<Label>(what, 1, Label::Lab)->lines(3);
    tip = what;
  }
  std::function<bool()> on;
  std::function<void()> click;
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds();
    const bool lit = on && on();
    SkPaint p;
    p.setAntiAlias(true);
    const float rad = x.th.flat ? x.th.radius + 1 : 6;
    if (lit || hovered() || fDown) {  // the chosen one has the face of every chosen picture tile (LookTile)
      p.setColor(lit ? mix(x.th.accentFill, x.th.panel2, 0.34f) : withAlpha(x.th.ink, fDown ? 0.11f : 0.07f));
      c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), p);
    }
    if (lit) {
      p.setStyle(SkPaint::kStroke_Style);
      p.setColor(x.th.accent);
      c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), rad, rad), p);
      p.setStyle(SkPaint::kFill_Style);
    }
    drawMixerLook(c, x, fLook, SkRect::MakeXYWH(8, std::round(b.centerY() - 12), 34, 24), true);
    if (focused()) {
      p.setStyle(SkPaint::kStroke_Style);
      p.setColor(withAlpha(x.th.accent, 0.8f));
      c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), rad, rad), p);
    }
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) {
      if (e.button == 1) return true;
      fDown = true;
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Up && std::exchange(fDown, false)) {
      invalidate();
      if (bounds().contains(p.x(), p.y()) && click) { auto f = click; f(); }  // (it closes the menu this row is in)
      return true;
    }
    return e.kind == PointerEvent::Up;
  }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Enter && e.key != Key::Space) return false;
    if (click) { auto f = click; f(); }
    return true;
  }
  bool canFocus() const override { return true; }
  void hoverChanged() override { invalidate(); }
  std::string describe() const override { return fName; }

 private:
  std::string fLook, fName;
  bool fDown = false;
};

class PicMenu : public View {
 public:
  PicMenu(MixerPanel* p, int track) : fP(p), fTrack(track) {
    padding(10).gap(8);
    outset = 8;
    width(500);
    const song::Song* S = fP->song();
    const bool own = track > -2 && S && MixerPanel::picOf(track < 0 ? S->masterMxv : track < (int)S->tracks.size() ? S->tracks[track].mxv : "") >= 0;
    const std::string who = track == -2 ? "every channel" : track < 0 ? "the Master" : S && track < (int)S->tracks.size() ? S->tracks[track].name : "";
    add<Label>("Picture of " + who + (own ? " (its own)" : ""), 1, Label::Lab)->oneLine();
    View* halves = add<View>();
    halves->row().gap(10);
    auto half = [&](const char* title) {
      View* h = halves->add<View>();
      h->grow().shrink(1).width(0).gap(2);  // both halves the same width
      lookHead(h, title);
      return h;
    };
    auto put = [&](View* to, int pic) {
      PicRow* r = to->add<PicRow>("pic." + std::to_string(pic + 1), MixerPanel::picName(pic), MixerPanel::picTip(pic));
      r->on = [this, pic] { return fP->pictureOf(fTrack) == pic; };
      r->click = [this, pic] { choose(pic); };
      fRows.push_back(r);
    };
    View* left = half("Tells you something");
    for (int i = 0; i < 4; ++i) put(left, MixerOpts::kPicOrder[i]);
    View* right = half("Shows the sound");
    for (int i = 4; i < 9; ++i) put(right, MixerOpts::kPicOrder[i]);
    if (track == -2) {  // every channel: no picture at all
      PicRow* off = left->add<PicRow>("pic.0", "None", MixerPanel::picTip(-1));
      off->on = [this] { return fP->pictureOf(-2) < 0; };
      off->click = [this] { choose(-1); };
      fRows.push_back(off);
    } else {  // one channel: what the Mixer shows everywhere
      PicRow* like = left->add<PicRow>("pic.0", track < 0 ? "No picture" : "Like the Mixer", track < 0 ? "The Master shows no picture" : "Follows the picture chosen for every channel");
      like->on = [own] { return !own; };
      like->click = [this] { choose(-1); };
      fRows.push_back(like);
    }
    // under the first half: the Clash mark on every other picture (the number of the channel that fights this one)
    fMarks = left->add<TickLine>("Clash marks on every picture", [this] {
      fP->opts.clashMarks = !fP->opts.clashMarks;
      fP->optsChanged();
      fMarks->setOn(fP->opts.clashMarks);
    });
    fMarks->setOn(fP->opts.clashMarks);
    fMarks->tip = "On every picture: the number of the channel that fights this one for the same part of the sound, in red";
    YGNodeStyleSetMargin(fMarks->node(), YGEdgeTop, 4);
    YGNodeStyleSetMargin(fMarks->node(), YGEdgeLeft, 8);
    View* foot = add<View>();
    foot->row().alignItems(1).gap(6);
    fLook = foot->add<Button>("Colours and look  \u25BE", [this] { more(false); });
    fLook->tip = "Colours of the picture in use, its lines, and channels with a picture of their own";
    fScope = foot->add<Button>("", [this] { more(true); });
    fScope->tip = "The stereo picture: small in every pan screen, and large as the Stereoscope picture";
    foot->add<View>()->grow();
    if (track > -2) foot->add<Button>("Mixer settings\u2026", [this] { const SkRect r = winRect(); MixerPanel* q = fP; window()->closeLayer(this); q->openSettings({r.left(), r.top()}); });
    sync();
  }
  PicRow* row(int i) const { return i >= 0 && i < (int)fRows.size() ? fRows[(size_t)i] : nullptr; }
  int rows() const { return (int)fRows.size(); }

  void paint(SkCanvas* c, const Ctx& x) override {  // like every menu: a drawn shadow, no blur
    const Theme& t = x.th;
    const SkRect r = bounds();
    const float q = WinTab::corner();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(SkColorSetARGB(70, 0, 0, 0));
    c->drawRRect(SkRRect::MakeRectXY(r.makeOffset(0, 3).makeOutset(1, 1), q + 1, q + 1), p);
    p.setColor(winBody(mix(t.panel2, t.glass, 0.5f)));
    c->drawRRect(SkRRect::MakeRectXY(r, q, q), p);
    p.setColor(winEdge(withAlpha(t.ink, 0.16f)));
    p.setStyle(SkPaint::kStroke_Style);
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), q, q), p);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down) window()->closeLayersAbove(this);
    return e.kind == PointerEvent::Down || e.kind == PointerEvent::Up;
  }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Escape) return false;
    window()->closeLayer(this);
    return true;
  }
  std::string describe() const override { return "Picture menu"; }

 private:
  void choose(int pic) {
    MixerPanel* p = fP;
    const int track = fTrack;
    window()->closeLayer(this);  // (this is gone now)
    p->choosePicture(track, pic);
  }
  void sync() {
    fScope->setText(std::string("Stereo picture: ") + PicView::scopeName(fP->opts.scope) + "  \u25BE");
    invalidate();
  }
  // the drop-downs under the pictures: the eight stereo pictures, or the colours and the look
  void more(bool scope) {
    std::vector<MenuItem> items = scope ? fP->scopeItems() : fP->picLookItems(fTrack == -2 ? -1 : fTrack, fTrack == -2);
    if (!scope)  // (the stereo picture has its own button here)
      items.erase(std::remove_if(items.begin(), items.end(), [](const MenuItem& m) { return m.label == "Stereo picture"; }), items.end());
    std::function<void(MenuItem&)> then = [&](MenuItem& m) {  // this menu shows what it did
      if (m.run) m.run = [this, w = window(), run = m.run] { run(); if (w->hasLayer(this)) sync(); };
      for (MenuItem& k : m.kids) then(k);
    };
    for (MenuItem& m : items) then(m);
    const SkRect r = (scope ? fScope : fLook)->winRect();
    openMenu(*window(), std::move(items), {r.left(), r.bottom() + 2}, this);
  }

  MixerPanel* fP;
  int fTrack;
  std::vector<PicRow*> fRows;
  Button *fLook = nullptr, *fScope = nullptr;
  TickLine* fMarks = nullptr;
};

}  // namespace

View* MixerPanel::openPictures(int track, SkPoint at) {
  if (!song() || !window()) return nullptr;
  if (track >= (int)song()->tracks.size()) return nullptr;
  return lastLayer = window()->openLayer(std::make_unique<PicMenu>(this, track), at, false, true);
}

}  // namespace fn::ui
