// Fortuan Native: Tutorial mode, the ? button as in the old app. While it is on, a click changes nothing: every control
// that has an explanation gets a dashed frame, and the one under the pointer is explained on a card with an arrow.
// The words are the controls' own tooltips (View::helpAt); views that paint several controls answer for each of them.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/frame_bars.h"
#include "devices/dock.h"
#include "include/effects/SkDashPathEffect.h"
#include "mixer/mixer.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {

constexpr SkColor kCyan = 0xff4cc9f0, kPale = 0xff8fe3ff;

SkPaint line(SkColor c, float w) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  p.setColor(c);
  return p;
}

// "Mute: silences the track" = a title and its text; a tooltip without one is all title
void splitHelp(const std::string& t, std::string& title, std::string& body) {
  size_t cut = std::string::npos, skip = 0;
  for (const char* sep : {"|", ": ", ". ", " ("}) {
    const size_t i = t.find(sep);
    if (i != std::string::npos && i > 0 && i <= 44 && i < cut) { cut = i; skip = sep[0] == ' ' ? 1 : std::string(sep).size(); }
  }
  title = t.substr(0, cut);
  body = cut == std::string::npos ? "" : t.substr(cut + skip);
  if (!body.empty() && body[0] >= 'a' && body[0] <= 'z') body[0] = char(body[0] - 32);
}

class HelpCard : public Box {
 public:
  HelpCard() : Box(Box::None) {
    padding(11, 14).gap(4);
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    YGNodeStyleSetMaxWidth(node(), 340);
    outset = 2;
    fTitle = add<Label>("", 3, Label::Custom, 600);
    fTitle->colorFn = [](const Theme& th) { return th.flat ? th.ink : kPale; };
    fTitle->lines(2);
    fBody = add<Label>("", 2, Label::Custom);
    fBody->colorFn = [](const Theme& th) { return th.flat ? th.lab : 0xffd6dae4; };
    fBody->lines(7);
  }
  void set(const std::string& text) {
    std::string a, b;
    splitHelp(text, a, b);
    fTitle->setText(a);
    fBody->setText(b);
    fBody->setHidden(b.empty());
  }
  void paint(SkCanvas* c, const Ctx&) override {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(winBody(0xf50e1016));
    c->drawRRect(SkRRect::MakeRectXY(bounds(), winCorner(13), winCorner(13)), p);
    c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), winCorner(13), winCorner(13)), line(winEdge(SkColorSetA(kCyan, 128)), 1));
  }
  bool hitSelf(SkPoint) const override { return false; }

 private:
  Label *fTitle, *fBody;
};

class HelpBar : public Box {
 public:
  HelpBar(std::function<void()> tips, std::function<void()> learn, std::function<void()> done) : Box(Box::None) {
    row().alignItems(1).gap(12);
    padding(8, 12);
    auto* t = add<Label>("Tutorial mode", 2, Label::Custom, 600);
    t->colorFn = [](const Theme& th) { return th.flat ? th.ink : kPale; };
    auto* s = add<Label>("Point at any button or area to see what it does. Nothing you click changes anything.", 2, Label::Custom);
    s->colorFn = [](const Theme& th) { return th.flat ? th.lab : 0xffcfd6e6; };
    t->shrink(0);
    s->shrink(1);  // a narrow window: the text breaks over lines, the buttons stay whole
    s->minWidth(0);
    auto* q = add<Button>("Tips", std::move(tips));
    q->tip = "";
    q->shrink(0);
    auto* l = add<Button>("Learn", std::move(learn));
    l->tip = "";
    l->shrink(0);
    auto* d = add<Button>("Done", std::move(done));
    d->setOn(true);
    d->shrink(0);
  }
  void paint(SkCanvas* c, const Ctx&) override {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(winBody(0xf50e1016));
    c->drawRRect(SkRRect::MakeRectXY(bounds(), winCorner(12), winCorner(12)), p);
    c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), winCorner(12), winCorner(12)), line(winEdge(SkColorSetA(kCyan, 128)), 1));
  }
};

}  // namespace

class TutorialLayer : public View {
 public:
  TutorialLayer(ArrangeScreen* s, std::shared_ptr<View*> cell) : fS(s), fCell(std::move(cell)) {
    dimsUnder = false;
    outset = 0;
    View* top = add<View>();
    top->row().justify(1);
    top->widthPct(100);
    top->padding(44, 0);
    auto leave = [this](const char* cmd) { return [this, cmd] { auto run = fS->runCmd; window()->closeLayer(this); if (run) run(cmd); }; };
    fBar = top->add<HelpBar>(leave("help.tips"), leave("help.lessons"),
                             [this] { window()->closeLayer(this); });
    fBar->shrink(1);
    fBar->minWidth(0);
    fCard = add<HelpCard>();
    fCard->setHidden(true);
  }
  ~TutorialLayer() override { *fCell = nullptr; }
  void fitTo(SkSize s) override { width(s.width()); height(s.height()); }
  std::string describe() const override { return "Tutorial mode"; }

  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) {
      if (fS->helpButton() && fS->helpButton()->winRect().contains(p.x(), p.y())) window()->closeLayer(this);
      return true;
    }
    if (e.kind == PointerEvent::Move) look(p);
    return true;
  }
  bool scroll(const ScrollEvent&, SkPoint) override { return true; }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    // keys that would change the song are swallowed; the app's own (F1, Cmd / Ctrl with a letter) still work
    return !(e.mods & kPrimary) && e.key != Key::Unknown && e.key <= Key::Minus;
  }
  bool ownsSpace() const override { return true; }  // here everything explains itself and nothing acts, Play too
  void wake(double) override { scan(); }

  // the explanation under a point of the window ("" = none) and the area it is about
  std::string helpFor(SkPoint p, SkRect& area) {
    View* v = window()->viewUnder(p, this);
    if (v) {  // painted controls say what is under the pointer after a plain move
      PointerEvent m;
      m.x = p.x();
      m.y = p.y();
      for (View* q = v; q; q = q->parent()) if (q->enabled() && q->pointer(m, q->toLocal(p))) break;
    }
    for (; v; v = v->parent()) {
      SkRect a = v->bounds();
      std::string t = v->helpAt(v->toLocal(p), &a);
      if (t.empty()) continue;
      const SkRect w = v->winRect();
      area = a.makeOffset(w.left(), w.top());
      if (!area.intersect(w)) area = w;
      return t;
    }
    return {};
  }

  void paint(SkCanvas* c, const Ctx&) override {
    SkPaint d = line(SkColorSetA(kCyan, 110), 1);
    const SkScalar gaps[2] = {4, 3};
    d.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(gaps, 2), 0));
    for (const SkRect& r : fBoxes) c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), ctlCorner(5), ctlCorner(5)), d);
    if (fText.empty()) return;
    c->drawRRect(SkRRect::MakeRectXY(fArea.makeOutset(2, 2), ctlCorner(6), ctlCorner(6)), line(accentInk(kCyan), 2));
    const SkRect k = fCard->frame();
    SkPoint a{std::clamp(fArea.centerX(), k.left() + 14, k.right() - 14), fBelow ? k.top() : k.bottom()};
    SkPoint b{fArea.centerX(), fBelow ? fArea.bottom() + 5 : fArea.top() - 5};
    if (std::fabs(a.y() - b.y()) < 8 || (fBelow ? a.y() < b.y() : a.y() > b.y())) return;
    c->drawLine(a, b, line(kCyan, 2));
    const SkPoint u = b - a;
    const float n = std::max(1.f, u.length()), dx = u.x() / n, dy = u.y() / n;
    c->drawLine(b, {b.x() - dx * 9 - dy * 5, b.y() - dy * 9 + dx * 5}, line(kCyan, 2));
    c->drawLine(b, {b.x() - dx * 9 + dy * 5, b.y() - dy * 9 - dx * 5}, line(kCyan, 2));
  }

  void scan() {  // the frames follow what is on the screen: looked at again about once a second
    std::vector<SkRect> now;
    const SkRect all = bounds();
    if (window()->root()) collect(window()->root(), all, now);
    for (View* l : window()->layers()) if (l != this) collect(l, all, now);
    if (now != fBoxes) { fBoxes = std::move(now); invalidate(); }
    wakeAt(window()->now() + 0.9);
  }
  size_t boxes() const { return fBoxes.size(); }

 private:
  void collect(View* v, const SkRect& clip, std::vector<SkRect>& out) {
    if (v->hidden()) return;
    SkRect r = v->winRect();
    SkRect in = clip;
    if (v->clips && !in.intersect(r)) return;
    if (!v->tip.empty() && r.width() >= 10 && r.height() >= 9 && r.intersect(in) && r.width() < bounds().width() * 0.7f) out.push_back(r);
    for (auto& k : v->children()) collect(k.get(), in, out);
  }
  void look(SkPoint p) {
    SkRect area = SkRect::MakeEmpty();
    const std::string t = helpFor(p, area);
    if (t == fText && area == fArea) return;
    fText = t;
    fArea = area;
    fCard->setHidden(t.empty());
    if (!t.empty()) {
      fCard->set(t);
      // below the control when there is room for the card, else above it
      const float W = bounds().width(), H = bounds().height(), cw = 340, ch = 150;
      fBelow = H - area.bottom() >= ch + 50 || H - area.bottom() >= area.top();
      YGNodeRef n = fCard->node();
      YGNodeStyleSetPosition(n, YGEdgeLeft, std::clamp(area.centerX() - cw / 2, 8.f, std::max(8.f, W - cw - 8)));
      if (fBelow) {
        YGNodeStyleSetPosition(n, YGEdgeBottom, YGUndefined);
        YGNodeStyleSetPosition(n, YGEdgeTop, std::clamp(area.bottom() + 44, 8.f, std::max(8.f, H - ch)));
      } else {
        YGNodeStyleSetPosition(n, YGEdgeTop, YGUndefined);
        YGNodeStyleSetPosition(n, YGEdgeBottom, std::clamp(H - area.top() + 44, 8.f, std::max(8.f, H - ch)));
      }
      fCard->relayout();
    }
    invalidate();
  }
  ArrangeScreen* fS;
  std::shared_ptr<View*> fCell;
  HelpBar* fBar;
  HelpCard* fCard;
  std::vector<SkRect> fBoxes;
  std::string fText;
  SkRect fArea = SkRect::MakeEmpty();
  bool fBelow = true;
};

void ArrangeScreen::toggleTutorial() {
  Window* w = window();
  if (!w) return;
  if (*fTutorial) { w->closeLayer(*fTutorial); return; }
  auto v = std::make_unique<TutorialLayer>(this, fTutorial);
  TutorialLayer* t = v.get();
  *fTutorial = t;
  w->openLayer(std::move(v), {0, 0}, true);
  w->focus(nullptr);
  t->wakeAt(w->now());
}

// ---- the views that paint their controls themselves

std::string ArrHeaders::helpAt(SkPoint p, SkRect* area) const {
  const song::Song* S = fS->song();
  if (!S) return {};
  auto in = [&](const SkRect& r) { if (!r.makeOutset(1, 1).contains(p.x(), p.y())) return false; *area = r; return true; };
  if (in(masterRect(6))) return "+ Audio|Adds an audio track.";
  if (in(masterRect(7))) return "+ Instrument|Adds an instrument track.";
  if (in(masterRect(8))) return "Write|Records the movements of every track's controls as automation while the song plays.";
  if (in(masterRect(9))) return "Lanes|Opens or closes the automation lanes of every track.";
  if (in(masterRect(1))) return "Master volume|Drag it. Double-click for 0 dB.";
  if (in(masterRect(2))) return "Master effects|Shows the effects of the whole mix in the devices area. Click again to go back to the track.";
  if (in(masterRect(3))) return "Mixer|Opens the Mixer.";
  if (in(masterRect(4))) return "Master loudness map|How loud the whole mix is over time.";
  if (in(masterRect(0))) return "Master|The whole mix goes through here.";
  static const char* what[7] = {
      "Mute|Silences this track.",
      "Solo|Only soloed tracks are heard. Click again to bring everything back.",
      "Record arm|Armed tracks record what you play or what comes into the audio input when you press Record.",
      "Devices|Shows this track's instrument and effects.",
      "Automation read|Lets the automation lanes of this track move its controls during playback.",
      "Automation write|Records your movements of this track's controls as automation.",
      "Automation lanes|Opens or closes this track's automation lanes."};
  for (int t = 0; t < (int)S->tracks.size(); ++t) {
    if (!S->tracks[t].hidden) for (int l = 0; l < (int)S->tracks[t].lanes.size(); ++l) {
      if (S->tracks[t].lanes[l].take >= 0) continue;
      const SkRect r = SkRect::MakeXYWH(0, laneTopV(t, l), bounds().width(), fS->laneHeight(t, l));
      if (!r.contains(p.x(), p.y())) continue;
      if (l == 0 && in(laneButton(t, 0, -1))) return "Add automation|A list of everything on this track that can be automated.";
      if (in(trimRect(t, l))) return "Trim|Moves the whole automation up or down. Drag it, or click the number and type. Double-click for 0.";
      if (in(laneButton(t, l, 0))) return "Lane on or off|Off: the lane keeps its line, but does not move the control.";
      if (in(laneButton(t, l, 1))) return "Remove lane|Removes the lane or puts its automation away.";
      *area = r;
      return laneName(t, l) + "|An automation lane of " + S->tracks[t].name + ". Right-click for more.";
    }
    const SkRect row = SkRect::MakeXYWH(0, fS->fRowY[t] - fS->fV.y0, bounds().width(), fS->rowHeight(t));
    if (!row.contains(p.x(), p.y())) continue;
    for (int b = 0; b < 7; ++b) if (in(buttonRect(t, b))) return what[b];
    if (in(volRect(t))) return "Track volume|Drag sideways, or click and type. Double-click for 0 dB.";
    if (in(panRect(t))) return "Pan|Drag to move the track left or right. Double-click for the centre.";
    if (in(meterRect(t))) return "Level|How loud the track is. The small arrow shows the last peak. A red mark at the top: it went over 0 dB. Click it away, with Alt on every track.";
    if (in(iconRect(t))) return "Instrument|The track's instrument. Click it to see its devices.";
    *area = row;
    return S->tracks[t].name + "|The track's header. Click it to pick the track, double-click the name to change it, drag it to another place. Right-click for more.";
  }
  return {};
}

std::string ArrTimeline::helpAt(SkPoint p, SkRect* area) const {
  const song::Song* S = fS->song();
  if (!S) return {};
  const ArrHit h = hitAt(p);
  if (h.zone == ArrHit::Lane) return "Automation lane|The line moves a control during playback. Click to add a point, drag points to move them.";
  if (h.track >= 0 && h.clip >= 0 && h.track < (int)S->tracks.size() && h.clip < (int)S->tracks[h.track].clips.size()) {
    const song::Clip& c = S->tracks[h.track].clips[h.clip];
    *area = clipRect(h.track, h.clip);
    return (c.midi ? "MIDI clip · " : "Audio clip · ") + c.name + "|" +
           (c.midi ? "Double-click to edit its notes. " : "Double-click to edit its warp and gain. ") +
           "Drag to move it, drag its edges to resize it. Right-click for more.";
  }
  return "Arrangement|Your clips on a timeline, one row per track. Drag clips to move them. Double-click an empty spot of a track to make a clip.";
}

std::string ArrRuler::helpAt(SkPoint, SkRect*) const {
  return "Ruler|Bars and time. Click to put the playhead there. Drag in the strip to set the loop.";
}

std::string ArrOverview::helpAt(SkPoint, SkRect*) const {
  return "Song overview|The whole song at a glance. Drag the frame to move, pull its edges to zoom. Click a part's name to see it.";
}

std::string MixerStrip::helpAt(SkPoint p, SkRect* area) const {
  switch (hit(p).part) {
    case Name: return "Track name|Click it to pick the track.";
    case FxSlot: return "Effect|One of the effects of this track. Click it to open it.";
    case FxAdd: return "Add an effect|Puts an effect on this track.";
    case Send: return "Send|How much of this track goes to a return.";
    case SendPre: return "Pre or post fader|Pre: the send does not follow the track's fader.";
    case Out: return "Output|Where this track's sound goes.";
    case Pan: *area = panRect(); return "Pan|Drag to move the track left or right.";
    case Peak: *area = peakRect(); return "Highest level|The loudest moment so far. Red is too loud. Click it to start again.";
    case Fader:
      if (fP->opts.meters) { *area = volumeRect(); return "Volume|Drag the number up or down. Double-click for 0 dB."; }
      *area = faderRect();
      if (slim()) return "Volume|Drag up or down. A click shows this channel large.";
      return "Volume|Drag the fader. Double-click for 0 dB.";
    case Impact_: *area = impactRect(); return "Performance impact|How much of the processor this channel needs, and the device in it that needs the most. Click it for the whole list.";
    case Mute: return "Mute|Silences this track.";
    case Solo: return "Solo|Only soloed tracks are heard. Click again to bring everything back.";
    case Grip: return "Strip width|Drag to make the strip wider or narrower.";
    case GuardReset: return "Headroom guard|How far it turned the master down. Click to put the master back to its own level.";
    case None: break;
  }
  return "Mixer strip|Effects, sends, pan and volume of one track.";
}

}  // namespace fn::ui

namespace fn::dev {
std::string DevicesDock::helpAt(SkPoint, SkRect*) const {
  return "Device chain|The instrument and effects of the selected track, left to right.";
}
}  // namespace fn::dev
