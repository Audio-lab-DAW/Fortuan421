// Fortuan Native: the box, the ring, the green result and the hand of a tutorial (guide.h).
#include "lessons/guide.h"

#include "core/safe_text.h"
#include "include/core/SkPathBuilder.h"
#include "tips/stage.h"
#include "yoga/Yoga.h"

namespace fn::lessons {

using namespace fn::ui;

namespace {
constexpr float kBox = 324, kGap = 14;

SkPaint fillOf(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint lineOf(SkColor c, float w) { SkPaint p = fillOf(c); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(w); p.setStrokeCap(SkPaint::kRound_Cap); p.setStrokeJoin(SkPaint::kRound_Join); return p; }
void tickIn(SkCanvas* c, const SkRect& r, SkColor col) {
  SkPathBuilder b;
  b.moveTo(r.left() + r.width() * .27f, r.top() + r.height() * .53f).lineTo(r.left() + r.width() * .44f, r.top() + r.height() * .69f).lineTo(r.left() + r.width() * .74f, r.top() + r.height() * .33f);
  c->drawPath(b.detach(), lineOf(col, 1.6f));
}

// one step in the list: a dot (green with a tick when it is done, the accent for the one now) and its name
class StepRow : public View {
 public:
  StepRow(Guide* g, int at, const char* title) : fG(g), fAt(at) {
    row().alignItems(1).gap(7);
    height(20);
    YGNodeStyleSetPadding(node(), YGEdgeLeft, 21);
    cursor = Cursor::Point;
    fL = add<Label>(title, 1, Label::Custom);
    fL->oneLine();
    fL->shrink(1);
    fL->colorFn = [this](const Theme& t) { return fNow || hovered() ? t.ink : t.mut; };
  }
  void set(bool done, bool now) {
    if (done == fDone && now == fNow) return;
    fDone = done;
    fNow = now;
    fL->setWeight(now ? 600 : 400);
    fL->refresh();
    invalidate();
  }
  void hoverChanged() override { fL->refresh(); invalidate(); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect r = SkRect::MakeXYWH(1, bounds().height() / 2 - 6.5f, 13, 13);
    if (fDone) { c->drawOval(r, fillOf(x.th.ok)); tickIn(c, r, inkOn(x.th.ok)); if (fNow) c->drawOval(r.makeOutset(1.5f, 1.5f), lineOf(x.th.accent, 1.2f)); }
    else if (fNow) c->drawOval(r, fillOf(x.th.accent));
    else c->drawOval(r.makeInset(.5f, .5f), lineOf(x.th.mut, 1));
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down && e.button == 0) return true;
    if (e.kind == PointerEvent::Up && bounds().contains(p.x(), p.y())) { fG->jumpTo(fAt); return true; }
    return e.kind == PointerEvent::Up;
  }
  std::string describe() const override { return fL->text(); }

 private:
  Guide* fG;
  int fAt;
  Label* fL;
  bool fDone = false, fNow = false;
};

class Shut : public Button {
 public:
  explicit Shut(std::function<void()> go) : Button("", std::move(go)) { width(24).height(22); tip = "Close"; menuMark = false; label()->setHidden(true); YGNodeStyleSetMinHeight(node(), 22); }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (hovered()) c->drawRRect(SkRRect::MakeRectXY(bounds(), ctlCorner(5), ctlCorner(5)), fillOf(withAlpha(x.th.ink, .1f)));
    const SkPoint m{bounds().centerX(), bounds().centerY()};
    const SkPaint p = lineOf(hovered() ? x.th.ink : x.th.lab, 1.4f);
    c->drawLine(m.x() - 4, m.y() - 4, m.x() + 4, m.y() + 4, p);
    c->drawLine(m.x() + 4, m.y() - 4, m.x() - 4, m.y() + 4, p);
  }
  std::string describe() const override { return "Close tutorial"; }
};
}  // namespace

Guide::Guide(Runner& r) : R(r) {
  ownSize = wholeWindow = true;
  movable = false;
  onTop = stays = true;
  dimsUnder = false;
  outset = 0;
  winId = "tutorial";
  fBox = add<Box>(Box::Panel2, kWindowCorner, true);
  fBox->width(kBox).padding(11).gap(5);
  YGNodeStyleSetPositionType(fBox->node(), YGPositionTypeAbsolute);
  fBox->alpha = 0;  // until it has its place
  View* head = fBox->add<View>();
  head->row().alignItems(1).gap(6);
  fName = head->add<Label>("", 1, Label::Mut, 600);
  fName->grow();
  fName->oneLine();
  head->add<Shut>([this] { act(Close); });
  fSteps = fBox->add<View>();
  View* t = fBox->add<View>();
  t->row().gap(6);
  YGNodeStyleSetMargin(t->node(), YGEdgeTop, 3);
  fTick = t->add<Label>("✓", 3, Label::Custom, 700);
  fTick->colorFn = [](const Theme& th) { return th.ok; };
  fTitle = t->add<Label>("", 3, Label::Ink, 600);
  fTitle->shrink(1);
  fTitle->lines(2);
  fHow = fBox->add<Label>("", 2, Label::Lab);
  fHow->lines(3);
  fLive = fBox->add<Label>("", 2, Label::Custom);
  fLive->colorFn = [this](const Theme& th) { return R.ok ? th.ok : th.accent; };
  fLive->lines(2);
  fRow = fBox->add<View>();
  fRow->row().gap(6).alignItems(1);
  YGNodeStyleSetMargin(fRow->node(), YGEdgeTop, 5);
  auto b = [&](const char* text, Do a, bool lit = false) {
    Button* q = fRow->add<Button>(text, [this, a] { act(a); });
    q->glows = false;
    q->menuMark = false;
    q->setOn(lit);
    return q;
  };
  fSkip = b("Skip", Skip);
  fList = b("Tutorials", List);
  fRow->add<View>()->grow();
  fShow = b("Show me", Show);
  fDoIt = b("Do it for me", DoIt);
  fStop = b("Stop", Stop);
  fTake = b("Take away", Take);
  fKeep = b("Keep", Keep, true);
  fNext = b("Next", Next, true);
  fMore = b("", Next, true);
}
Guide::~Guide() {
  if (R.guide != this) return;
  R.guide = nullptr;  // closed with all windows: the tutorial is over
  R.les = nullptr;
  R.ended = false;
  R.hand.on = false;
}

void Guide::open(Runner& r) {
  ui::Window& W = r.app.ui();
  Guide* was = r.guide;
  auto g = std::make_unique<Guide>(r);
  Guide* p = g.get();
  r.guide = p;
  if (was) W.closeLayer(was);
  W.openLayer(std::move(g), {0, 0}, false, false);
  p->refresh();
  p->wakeAt(W.now());
  if (r.hand.on) p->animate();
}

// ---- keys: the window under it has them, as if it were not here
ui::View* Guide::below() const {
  bool past = false;
  const std::vector<View*> L = window()->layers();
  for (auto it = L.rbegin(); it != L.rend(); ++it) {
    if (*it == this) { past = true; continue; }
    if (!past || window()->isNotice(*it) || *it == window()->tooltip()) continue;
    return window()->behindOver(*it) ? nullptr : *it;
  }
  return nullptr;
}
bool Guide::key(const KeyEvent& e) {
  if (e.key == Key::Escape && R.hand.on) { act(Stop); return true; }
  View* b = below();
  if (!b) return false;
  if (b->key(e)) return true;
  if (e.key == Key::Escape && !b->stays) { window()->closeLayer(b); return true; }
  return false;
}
bool Guide::text(const TextEvent& e) { View* b = below(); return b && b->text(e); }
bool Guide::ownsSpace() const { View* b = below(); return b && b->ownsSpace(); }

// ---- the words
namespace {
std::string withKeys(AppCore& app, std::string s) {  // {file.export} = its key now
  for (size_t a; (a = s.find('{')) != std::string::npos;) {
    const size_t b = s.find('}', a);
    if (b == std::string::npos) break;
    const std::string id = s.substr(a + 1, b - a - 1), key = app.frame().cmds.keyText(id);
    const frame::CommandDef* d = app.frame().cmds.find(id);
    s.replace(a, b - a + 1, !key.empty() ? key : d ? "\"" + d->title + "\"" : id);
  }
  return s;
}
std::string wayOf(Runner& R, const Place& p) {
  if (!p.way.empty()) return p.way;
  if (!p.type.empty()) return "Type " + p.type;
  switch (p.act) {
    case Place::Twice: case Place::Draw: return "Double-click";
    case Place::Right: return "Right-click";
    case Place::Sweep: return "Right-drag";
    case Place::Keys: {
      std::string s;
      for (auto& id : p.keys) if (const std::string k = R.app.frame().cmds.keyText(id); !k.empty()) s += (s.empty() ? "" : ", then ") + k;
      return s;
    }
    default: return "";
  }
}
}  // namespace

void Guide::build() {
  fFor = R.les;
  fSteps->clearChildren();
  for (size_t k = 0; k < R.les->steps.size(); ++k) fSteps->add<StepRow>(this, (int)k, R.les->steps[k].title);
}
void Guide::words() {
  if (fFor != R.les) build();
  const bool busy = R.hand.on, end = R.ended, ask = end && !R.answered && !R.added().empty();
  fName->setText(R.les->title);
  for (size_t k = 0; k < fSteps->children().size(); ++k) static_cast<StepRow*>(fSteps->children()[k].get())->set(R.did.count((int)k) > 0, !end && (int)k == R.i);
  fSteps->setHidden(end);
  const StepDef& st = R.step();
  fTick->setHidden(end ? !R.finished : !R.ok);
  if (end) {
    const size_t n = R.added().size();
    fTitle->setText(R.finished ? "Done" : "Tutorial closed");
    fHow->setText(ask ? (n == 1 ? "It added one track to your song. Keep it?" : "It added " + std::to_string(n) + " tracks to your song. Keep them?")
                  : R.answered ? (R.kept ? "What it added stays in your song." : "What it added is gone. Undo brings it back.") : "Every step stays in your song.");
    fHow->setHidden(false);
    fLive->setHidden(true);
  } else {
    fTitle->setText(st.title);
    const bool first = !fPlace.first.empty() && !R.ok;
    fHow->setText(first ? fPlace.first : withKeys(R.app, st.body));
    fHow->setRole(first ? Label::Ink : Label::Lab);
    const std::string l = R.live(st.check);
    fLive->setText(R.shows() ? "Watch the hand. It is put back after this" : (R.turn && !R.ok ? "Your turn · " : "") + l);
    fLive->setHidden(fLive->text().empty());
    fLive->refresh();
  }
  const LessonDef* more = end && !ask && R.finished ? nextOf(R.les->id) : nullptr;
  fSkip->setHidden(end || R.ok || busy);
  fShow->setHidden(end || R.ok || busy || !st.fix);
  fDoIt->setHidden(end || R.ok || busy || !st.fix);
  fStop->setHidden(end || !busy);
  fNext->setHidden(end || !R.ok || busy);
  fNext->setText(R.i + 1 == (int)R.les->steps.size() ? "Finish" : "Next");
  fKeep->setHidden(!ask);
  fTake->setHidden(!ask);
  fList->setHidden(!end || ask);
  fMore->setHidden(!more);
  if (more) fMore->setText(std::string("Next: ") + more->title);
}

// ---- where everything stands
SkRect Guide::chipRect() const {
  if (fChip.empty() || fPlace.r.isEmpty() || R.ok) return SkRect::MakeEmpty();
  const float w = 6.6f * (float)fChip.size() + 16;
  const SkSize s = window()->size();
  float x = fPlace.r.right() + 9, y = fPlace.r.centerY() - 10;
  if (!fPlace.around.isEmpty()) x = fPlace.around.right() + 6;  // beside the menu, not over it
  if (x + w > s.width() - 6) x = std::min(fPlace.r.left(), fPlace.around.isEmpty() ? 1e9f : fPlace.around.left()) - 9 - w;
  return SkRect::MakeXYWH(std::max(4.f, x), std::clamp(y, 4.f, std::max(4.f, s.height() - 24)), w, 20);
}
SkRect Guide::reach() const {
  SkRect r = fPlace.r;
  for (auto& g : fPlace.ghost) r.join(g);
  r.join(chipRect());
  r.join(fPlace.around);
  return r;
}
SkRect Guide::handRect() const { return R.hand.on ? SkRect::MakeXYWH(R.hand.at.x() - 24, R.hand.at.y() - 24, 56, 60) : SkRect::MakeEmpty(); }

void Guide::stand() {
  const SkRect f = fBox->frame();
  const float w = f.width(), h = f.height();
  if (w < 10 || h < 10) { fFresh = window()->now(); return; }
  const SkSize W = window()->size();
  const SkRect keep = reach(), screen = SkRect::MakeLTRB(7, 7, W.width() - 7, W.height() - 7);
  struct Spot { SkRect r; char side; };
  std::vector<Spot> L;
  auto put = [&](float x, float y, char s) { L.push_back({SkRect::MakeXYWH(std::round(x), std::round(y), w, h), s}); };
  if (!fPlace.r.isEmpty()) {
    const SkRect t = keep;
    const float ax = std::clamp(fPlace.r.centerX() - w / 2, 8.f, std::max(8.f, W.width() - w - 8)), ay = std::clamp(fPlace.r.centerY() - h / 2, 8.f, std::max(8.f, W.height() - h - 8));
    std::string order = "brla";
    if (t.top() > W.height() * .55f) order = "arlb";                                       // the bars and devices at the foot: above them
    else if (t.width() < 260 && t.left() < W.width() * .35f && t.top() > 90) order = "rbal";  // the headers: beside them
    if (fSide) order.insert(order.begin(), fSide);                                         // where it stands, as long as it can
    for (char s : order) {
      if (s == 'b') put(ax, t.bottom() + kGap, s);
      if (s == 'a') put(ax, t.top() - kGap - h, s);
      if (s == 'r') put(t.right() + kGap, ay, s);
      if (s == 'l') put(t.left() - kGap - w, ay, s);
    }
  } else if (!fStands.isEmpty()) {
    put(fStands.left(), std::min(fStands.top(), W.height() - h - 8), 0);
  }
  put(W.width() - w - 14, W.height() - h - 60, 0);
  put(14, W.height() - h - 60, 0);
  put(W.width() - w - 14, 50, 0);
  put(14, 50, 0);
  const Spot* best = nullptr;
  for (auto& s : L)
    if (screen.contains(s.r) && !(s.r.makeOutset(4, 4)).intersects(keep.isEmpty() ? SkRect::MakeXYWH(-9, -9, 1, 1) : keep)) { best = &s; break; }
  if (!best) {  // it is everywhere: the corner that hides least of it
    float least = 1e9f;
    for (size_t k = L.size() - 4; k < L.size(); ++k) {
      SkRect over = L[k].r.makeOutset(4, 4), on = over;
      const float a = (over.intersect(keep) ? over.width() * over.height() : 0) + (on.intersect(fPlace.r) ? 1e6f : 0);
      if (a < least) { least = a; best = &L[k]; }
    }
  }
  const bool shown = fBox->alpha > 0;
  if (best->r == fStands && best->side == fSide && shown) return;
  invalidate(fStands.makeOutset(20, 20));
  fStands = best->r;
  fSide = best->side;
  YGNodeStyleSetPosition(fBox->node(), YGEdgeLeft, fStands.left());
  YGNodeStyleSetPosition(fBox->node(), YGEdgeTop, fStands.top());
  fBox->alpha = 1;
  fBox->relayout();
  invalidate(fStands.makeOutset(20, 20));
}

void Guide::refresh() {
  if (!R.les || !window()) return;
  Place p = R.ended ? Place{} : R.place();
  // nothing to point at behind a dialog, and nothing to open first for a step that is right already
  if (!p.r.isEmpty() && window()->dialogOpen() && !window()->viewUnder({p.r.centerX(), p.r.centerY()}, this)) p = Place{};
  if (R.ok && !p.first.empty()) p = Place{};
  if (!(p == fPlace)) {
    invalidate(reach().makeOutset(16, 16));
    fPlace = p;
    fChip = p.goal.empty() ? wayOf(R, p) : p.goal;
    invalidate(reach().makeOutset(16, 16));
    fFresh = window()->now();
  }
  words();
  const SkSize s{fBox->frame().width(), fBox->frame().height()};
  if (s != fSized) { fSized = s; fFresh = window()->now(); }
  stand();
  if (window()->now() - fFresh < .3) animate();
}

bool Guide::tick(double now) {
  if (!R.les) return false;
  if (R.hand.on) {
    const SkRect was = fHandWas;
    R.handStep(now);
    if (!R.les || R.guide != this) return false;
    fHandWas = handRect();
    if (!was.isEmpty()) invalidate(was);
    if (!fHandWas.isEmpty()) invalidate(fHandWas);
    if (!R.hand.on) refresh();
    return true;
  }
  if (!fHandWas.isEmpty()) { invalidate(fHandWas); fHandWas = SkRect::MakeEmpty(); }
  if (now - fFresh >= .3) return false;
  refresh();
  return true;
}

void Guide::wake(double now) {
  const Do a = fDo;
  const int j = fJump;
  fDo = None;
  fJump = -1;
  Runner& r = R;
  if (!r.les || r.guide != this) return;
  AppCore& app = r.app;
  switch (a) {  // some of them close this: only r and app from there on
    case Close: lessons::close(); break;
    case Skip: lessons::next(); break;
    case Show: lessons::showMe(); break;
    case DoIt: lessons::doIt(); break;
    case Stop: r.stopHand(); break;
    case Keep: case Take: lessons::keep(a == Keep); break;
    case List: lessons::end(); openList(app); return;
    case Next:
      if (!r.ended) { lessons::next(); break; }
      if (const LessonDef* l = nextOf(r.les->id)) { const std::string id = l->id; const int p = progress(id); lessons::start(id, p); return; }
      break;
    case None: break;
  }
  if (!r.les || r.guide != this) return;
  if (j >= 0) lessons::jump(j);
  r.pass();
  if (!r.les || r.guide != this) return;
  // a window that was opened over it: in front of that one again. A menu closes by itself
  ui::Window* W = window();
  bool above = false, past = false;
  for (View* l : W->layers()) {
    if (past && !W->isNotice(l) && l != W->tooltip()) above = true;
    if (l == this) past = true;
  }
  if (above && (!W->menuOpen(this) || !fPlace.around.isEmpty())) { open(r); return; }  // the row of a menu it shows: in front of that
  wakeAt(now + .15);
}

// ---- the marks
void Guide::paint(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  if (!fPlace.r.isEmpty()) {
    const SkColor col = R.ok ? t.ok : t.accent;
    for (auto& g : fPlace.ghost) {
      const float r = std::min(3.f, g.height() / 3);
      c->drawRRect(SkRRect::MakeRectXY(g, r, r), fillOf(withAlpha(t.ok, .3f)));
      c->drawRRect(SkRRect::MakeRectXY(g.makeInset(.75f, .75f), r, r), lineOf(t.ok, 1.5f));
    }
    if (fPlace.zoneA >= 0 && fPlace.zoneB > fPlace.zoneA && !R.ok) {
      const SkRect& r = fPlace.dial.isEmpty() ? fPlace.r : fPlace.dial;
      const float a = std::clamp(fPlace.zoneA, 0.f, 1.f), b = std::clamp(fPlace.zoneB, 0.f, 1.f);
      const SkPaint p = lineOf(t.ok, 3);
      if (r.width() > 2.2f * r.height()) c->drawLine(r.left() + r.width() * a, r.bottom() + 1, r.left() + r.width() * b, r.bottom() + 1, p);
      else if (r.height() > 2.2f * r.width()) c->drawLine(r.right() + 1, r.bottom() - r.height() * a, r.right() + 1, r.bottom() - r.height() * b, p);
      else {
        const float k = std::min(r.width(), r.height()) / 2 + 2.5f;
        c->drawArc(SkRect::MakeLTRB(r.centerX() - k, r.centerY() - k, r.centerX() + k, r.centerY() + k), 135 + 270 * a, 270 * (b - a), false, p);
      }
    }
    const SkRect ring = fPlace.r.makeOutset(4, 4);
    const float q = ctlCorner(7);
    c->drawRRect(SkRRect::MakeRectXY(ring, q, q), lineOf(withAlpha(col, .22f), 7));
    c->drawRRect(SkRRect::MakeRectXY(ring, q, q), lineOf(col, 2));
    if (const SkRect k = chipRect(); !k.isEmpty()) {
      const SkColor back = fPlace.goal.empty() ? t.accent : t.ok;  // how to press it, or the number it should reach
      c->drawRRect(SkRRect::MakeRectXY(k, 5, 5), fillOf(back));
      const SkFont f = x.text.inter(600, 11.5f);
      utf8::draw(c, fChip, k.centerX() - utf8::width(f, fChip) / 2, k.centerY() + 4, f, fillOf(inkOn(back)));
    }
  }
  // the arrow from the box to it, half of it under the box
  if (fSide && !fPlace.r.isEmpty() && fBox->alpha > 0) {
    const SkRect b = fBox->winRect();
    SkPoint m;
    const float cx = std::clamp(fPlace.r.centerX(), b.left() + 20, b.right() - 20), cy = std::clamp(fPlace.r.centerY(), b.top() + 20, b.bottom() - 20);
    if (fSide == 'b') m = {cx, b.top()};
    else if (fSide == 'a') m = {cx, b.bottom()};
    else if (fSide == 'r') m = {b.left(), cy};
    else m = {b.right(), cy};
    SkPathBuilder d;
    d.moveTo(m.x(), m.y() - 8).lineTo(m.x() + 8, m.y()).lineTo(m.x(), m.y() + 8).lineTo(m.x() - 8, m.y()).close();
    const SkPath dp = d.detach();
    c->drawPath(dp, fillOf(t.flat ? t.panel : t.panel2));
    c->drawPath(dp, lineOf(t.flat ? t.tipEdge : t.line, 1));
  }
}
void Guide::paintOver(SkCanvas* c, const Ctx& x) {
  if (!R.hand.on) return;
  const Runner::Hand& h = R.hand;
  const double dt = x.now - h.downAt;
  if (dt >= 0 && dt < .45) c->drawCircle(h.at, 6 + 14 * (float)(dt / .45), lineOf(withAlpha(x.th.accent, 1 - (float)(dt / .45)), 2.5f));
  if (h.down) c->drawCircle(h.at, 7, fillOf(withAlpha(x.th.accent, .4f)));
  tips::drawHand(c, Cursor::Arrow, h.at, 1.35f, pixelScale());
}

}  // namespace fn::lessons
