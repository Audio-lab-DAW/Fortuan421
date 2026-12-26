// Fortuan Native: the hand of a tutorial. "Do it for me" does the step slowly in the song, as one undo step; "Show me" does the
// same and puts everything back, then it is the user's turn. What is missing for a step (a track, a clip) is added first and
// stays. The hand only shows the way: the step itself is done by its Work (runner.h), so it works in any song and at any size.
#include "arrange/arrange.h"
#include "devices/dock.h"
#include "lessons/guide.h"
#include "lessons/runner.h"
#include "mixer/mixer.h"
#include "pianoroll/piano_roll.h"

namespace fn::lessons {

Place Runner::place() {
  if (!S() || !A()) return {};
  const Work* w = work();
  Place p = w && w->place ? w->place(*this) : Place{};
  ui::PianoRoll* P = A()->pianoRoll();
  if (p.r.isEmpty() || p.inNotes || ok || !p.around.isEmpty() || !P->isOpen()) return p;
  // the note editor may lie over it
  const ui::View* v = app.ui().viewUnder({p.r.centerX(), p.r.centerY()}, guide);
  while (v && v != P) v = v->parent();
  if (!v) return p;
  Place q;
  auto shut = [](ui::View* k) { return k->tip.rfind("Close the note editor", 0) == 0; };
  q.r = viewRect(*this, findView(app.ui().root(), shut));
  if (q.r.isEmpty()) for (ui::View* l : app.ui().layers()) if (q.r.isEmpty()) q.r = viewRect(*this, findView(l, shut));
  q.first = "First close the note editor: it lies over the place";
  q.inNotes = true;
  q.go = [this] { A()->pianoRoll()->close(); };
  return q.r.isEmpty() ? p : q;
}

Runner::Look Runner::look() const {
  Look k;
  ui::ArrangeScreen* a = A();
  dev::DevicesDock* d = app.devicesDock();
  frame::Prefs& p = app.frame().prefs;
  k.play = playing();
  k.mixer = a->mixer() && !a->mixer()->hidden();
  k.devices = app.devicesOn() && d && !d->folded();
  k.browser = d && d->browserShows();
  k.chords = a->chordRow && !a->chordRow->hidden();
  k.diff = d && d->differs();
  k.count = p.flag("midi.countIn");
  k.stems = p.flag("export.stems");
  k.preset = p.text("export.preset");
  k.exporting = exportWindow(const_cast<Runner&>(*this)) != nullptr;
  k.write = (int)a->autoRec;
  if (ui::PianoRoll* r = a->pianoRoll(); r->isOpen()) k.clip = r->clipId;
  for (auto& t : S()->tracks) if (a->armed(t.id)) k.armed.push_back(t.id);
  return k;
}

void Runner::lookBack(const Look& was) {
  const Look is = look();
  ui::ArrangeScreen* a = A();
  dev::DevicesDock* d = app.devicesDock();
  frame::Prefs& p = app.frame().prefs;
  if (d && is.diff && !was.diff) d->endDifference();
  if (is.play != was.play) { if (was.play) a->play(a->cursor()); else a->stop(); }
  if (is.mixer != was.mixer) a->toggleMixer();
  if (d && is.browser != was.browser) { if (was.browser) d->toggleBrowser(); else d->closeBrowser(); }
  if (d && is.devices && !was.devices) d->setFolded(true);
  if (is.chords != was.chords) a->pianoRoll()->showChordRow(was.chords);
  if (is.write != was.write) a->setAutoRec((ui::ArrangeScreen::AutoRec)was.write);
  if (is.clip != was.clip) { if (was.clip.empty()) a->pianoRoll()->close(); else a->openPianoRoll(was.clip); }
  for (auto& id : is.armed) if (std::find(was.armed.begin(), was.armed.end(), id) == was.armed.end()) a->arm(id, false);
  for (auto& id : was.armed) a->arm(id, true);
  if (is.count != was.count) p.set("midi.countIn", frame::Json(was.count));
  if (is.stems != was.stems) p.set("export.stems", frame::Json(was.stems));
  if (is.preset != was.preset) p.set("export.preset", frame::Json(was.preset));
  if (is.exporting && !was.exporting) if (ui::View* v = exportWindow(*this)) app.ui().closeLayer(v);
}

bool Runner::startHand(bool show) {
  if (!les || ended || hand.on || !S()) return false;
  if (backAt >= 0) pumpBack();
  level = 0;
  turn = false;
  if (show) ok = false;
  hand = Hand{};
  hand.on = true;
  hand.show = show;
  hand.t0 = now();
  hand.at = hand.from = app.ui().pointerPos();
  doing = std::string("Tutorial: ") + step().title;
  steps0 = S()->history().undoSteps().size();
  if (const Work* w = work(); w && w->prepare && !(w->points && show)) {
    w->prepare(*this);
    if (S()->history().undoSteps().size() > steps0) {
      const Snap n = snap();  // the track it works on is there only now
      if (s0.cut <= 0) s0.cut = n.cut;
      if (s0.clip.empty()) s0.clip = n.clip;
      if (show) { S()->squashSince(steps0, "Tutorial: get ready"); steps0 = S()->history().undoSteps().size(); }
    }
  }
  if (!quick && guide) { guide->refresh(); guide->animate(); return true; }
  // at once
  for (int k = 0; k < 6; ++k) {
    const Place p = place();
    if (p.first.empty() || !p.go) break;
    p.go();
  }
  begin();
  if (hand.slide) hand.slide(1);
  handAct();
  const bool did = hand.did;
  if (show) handBack();
  hand.on = false;
  turn = show;
  pass();
  return did;
}

// what the song and the app were just before the step itself
void Runner::begin() {
  const Work* w = work();
  if (hand.show) steps0 = S()->history().undoSteps().size();
  hand.base = S()->history().undoSteps().size();
  hand.was = look();
  hand.s0 = s0;
  hand.tog = tog;
  hand.slide = w && w->slide && !(w->points && hand.show) ? w->slide(*this) : nullptr;
}

void Runner::handAct() {
  hand.acted = true;
  if (const Work* w = work(); w && w->points && hand.show) { hand.did = true; hand.after = hand.base; return; }
  hand.did = fix(step().check);
  S()->squashSince(steps0, doing);
  hand.after = S()->history().undoSteps().size();
}

void Runner::handBack() {
  level = 0;
  backAt = -1;
  if (!S()) return;
  // only what it did itself: a change the user made meanwhile stays, and so does what is under it
  if (hand.after > hand.base && S()->history().undoSteps().size() == hand.after) A()->undo();
  pk.clear();  // measured while the hand held it
  lookBack(hand.was);
  s0 = hand.s0;
  tog = hand.tog;
  pumpWas = -1;
}

void Runner::stopHand() {
  if (!hand.on) return;
  if (S()) {
    if (hand.ph == Hand::Act && !hand.acted) {
      if (hand.slide) hand.slide(1);
      handAct();
    }
    if (hand.show && hand.acted) handBack();
  }
  hand.on = false;
  turn = hand.show;
  if (guide) guide->refresh();
}

namespace {
float ease(double k) { k = std::clamp(k, 0.0, 1.0); return (float)(k * k * (3 - 2 * k)); }
SkPoint between(SkPoint a, SkPoint b, float k) { return {a.x() + (b.x() - a.x()) * k, a.y() + (b.y() - a.y()) * k}; }
SkPoint centre(const SkRect& r) { return {r.centerX(), r.centerY()}; }
// where the hand takes hold of a thing
SkPoint grip(const Place& p) {
  if (p.act == Place::Draw && !p.ghost.empty()) return centre(p.ghost[0]);
  if (p.hold.x() >= 0) return p.hold;
  if (p.act == Place::Sweep) return {p.r.left() + 4, p.r.top() + 6};
  const SkPoint c = centre(p.dial.isEmpty() ? p.r : p.dial);
  if (p.act != Place::Drag) return {p.r.left() + std::min(p.r.width() / 2, 60.f), c.y()};
  return std::fabs(p.by.x()) > 1 ? SkPoint{c.x() - p.by.x() / 2, c.y()} : c;
}
}  // namespace

bool Runner::handStep(double t) {
  Hand& h = hand;
  if (!h.on || !S()) { h.on = false; return false; }
  const double dt = t - h.t0;
  auto next = [&](Hand::Ph ph) { h.ph = ph; h.t0 = t; };
  switch (h.ph) {
    case Hand::Aim: {
      if (dt < (h.hops ? .4 : .05)) return true;  // what it opened comes to rest
      h.pl = place();
      if (!h.pl.r.isEmpty()) {
        h.from = h.at;
        h.to = grip(h.pl);
        h.secs = std::clamp(SkPoint::Distance(h.from, h.to) / 900.0, .3, .8);
        next(Hand::Go);
        return true;
      }
      if (!h.pl.first.empty() && h.pl.go && ++h.hops <= 6) { h.pl.go(); next(Hand::Aim); return true; }
      begin();
      h.secs = work() ? work()->secs : .9;
      next(Hand::Act);
      return true;
    }
    case Hand::Go:
      h.at = between(h.from, h.to, ease(dt / h.secs));
      if (dt < h.secs) return true;
      next(Hand::Click);
      return true;
    case Hand::Click:  // a short rest on it, then the press
      if (dt < .18) return true;
      h.down = true;
      if (h.downAt < h.t0) h.downAt = t;
      if (!h.pl.first.empty() && h.pl.go && h.hops < 6) {
        if (dt < .32) return true;
        h.down = false;
        ++h.hops;
        h.pl.go();
        next(Hand::Aim);
        return true;
      }
      begin();
      h.secs = h.slide || h.pl.act == Place::Drag || h.pl.act == Place::Sweep || h.pl.act == Place::Draw ? (work() ? work()->secs : .9) : h.pl.act == Place::Twice ? .3 : .14;
      next(Hand::Act);
      return true;
    case Hand::Act: {
      const double k = std::clamp(dt / std::max(.05, h.secs), 0.0, 1.0);
      if (h.pl.act == Place::Draw && !h.pl.ghost.empty()) {
        const size_t n = h.pl.ghost.size();
        const double x = k * (double)n;
        const size_t i = std::min(n - 1, (size_t)x);
        h.at = i ? between(centre(h.pl.ghost[i - 1]), centre(h.pl.ghost[i]), ease((x - (double)i) * 2)) : centre(h.pl.ghost[0]);
        if (x - (double)i >= .5 && h.downAt < h.t0 + (double)i / (double)n * h.secs) h.downAt = t;
      } else if (h.pl.act == Place::Sweep) {
        h.at = between(h.to, {h.pl.r.right() - 4, h.pl.r.bottom() - 6}, ease(k));
      } else if (h.pl.act == Place::Drag) {
        h.at = {h.to.x() + h.pl.by.x() * ease(k), h.to.y() + h.pl.by.y() * ease(k)};
      } else if (h.pl.act == Place::Twice && dt > .16 && h.downAt < h.t0 + .1) {
        h.downAt = t;
      }
      if (h.slide) h.slide(ease(k));
      if (k < 1) return true;
      if (h.slide) h.slide(1);
      h.slide = nullptr;
      h.down = false;
      handAct();
      next(Hand::Rest);
      return true;
    }
    case Hand::Rest: {
      const double rest = !h.show ? .3 : backAt >= 0 ? 1e9 : level ? 4 : std::string(step().check) == "sweep" ? 3 : 1.4;
      if (dt < rest) { goOn(t); if (backAt < 0 && h.show && rest > 1e8) h.t0 = t; return true; }
      if (h.show) handBack();
      const bool did = h.did;
      h.on = false;
      turn = h.show;
      if (!did) app.ui().notify("This did not work here. Skip goes on.", 0);
      pass();
      return false;
    }
  }
  return false;
}

}  // namespace fn::lessons
