// Fortuan Native: Pointing (the ? menu, "Point at things"; F1). The app works as always, and a card at the pointer says what is
// under it: its name and key, one line, and its value, which follows. Ilja's pick PT1, 26 Dec 2026 (before that Tutorial mode
// froze the app). The words are the controls' own tooltips (View::helpAt); views that paint several controls answer for each.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/frame_bars.h"
#include "devices/dock.h"
#include "mixer/mixer.h"
#include "song/knobs.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {

SkPaint line(SkColor c, float w) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  p.setColor(c);
  return p;
}
SkPaint solid(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }

// "Mute: silences the track" = a title and its text; a tooltip without one is all title. Of the text the first sentence
void splitHelp(const std::string& t, std::string& title, std::string& body) {
  size_t cut = std::string::npos, skip = 0;
  for (const char* sep : {"|", ": ", ". ", " ("}) {
    const size_t i = t.find(sep);
    if (i != std::string::npos && i > 0 && i <= 44 && i < cut) { cut = i; skip = sep[0] == ' ' ? 1 : std::string(sep).size(); }
  }
  title = t.substr(0, cut);
  body = cut == std::string::npos ? "" : t.substr(cut + skip);
  if (!body.empty() && body[0] >= 'a' && body[0] <= 'z') body[0] = char(body[0] - 32);
  if (const size_t dot = body.find(". "); dot != std::string::npos && dot > 12) body.resize(dot + 1);
}

// The card: one view without children, so that it follows the pointer without a layout of the window
class HelpCard : public View {
 public:
  HelpCard() {
    YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
    outset = 2;
  }
  std::string title, cap, body, value;
  bool set(const std::string& t, const std::string& k, const std::string& b, const std::string& v) {
    if (t == title && k == cap && b == body && v == value) return false;
    title = t; cap = k; body = b; value = v;
    lay();
    return true;
  }
  SkSize size() const { return fSize; }
  bool hitSelf(SkPoint) const override { return false; }
  std::string describe() const override { return title; }
  void themeChanged() override { fT.reset(); }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (!fT) lay();
    if (!fT) return;
    const float r = winCorner(9);
    c->drawRRect(SkRRect::MakeRectXY(bounds(), r, r), solid(x.th.tip | 0xff000000));
    c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(.5f, .5f), r, r), line(x.th.tipEdge, 1));
    float y = 9;
    fT->paint(c, 12, y);
    if (fK) {
      const float kx = 12 + fT->getMaxIntrinsicWidth() + 9, kw = fK->getMaxIntrinsicWidth() + 10;
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(kx, y, kw, 17), 4, 4), solid(withAlpha(x.th.tipInk, .14f)));
      fK->paint(c, kx + 5, y + 1.5f);
    }
    y += fT->getHeight() + 3;
    if (fB) { fB->paint(c, 12, y); y += fB->getHeight() + 3; }
    if (fV) fV->paint(c, 12, y);
  }

 private:
  void lay() {
    if (!window()) return;
    const Theme& t = window()->theme();
    auto text = [&](const std::string& s, float size, int weight, SkColor col, float w, int lines) {
      TextStyle st;
      st.size = size;
      st.weight = weight;
      st.color = col;
      st.maxLines = lines;
      return window()->text().layout(s, st, w);
    };
    fT = text(title, t.fs2, 600, t.tipInk, 250, 1);
    fK = cap.empty() ? nullptr : text(cap, t.fs1, 500, t.tipInk, 120, 1);
    fB = body.empty() ? nullptr : text(body, t.fs2, 400, withAlpha(t.tipInk, .82f), 270, 3);
    fV = value.empty() ? nullptr : text(value, t.fs2, 600, t.tipInk, 270, 1);
    float w = fT->getMaxIntrinsicWidth() + (fK ? fK->getMaxIntrinsicWidth() + 19 : 0), h = 18 + fT->getHeight();
    if (fB) { w = std::max(w, std::min(270.f, fB->getMaxIntrinsicWidth())); h += fB->getHeight() + 3; }
    if (fV) { w = std::max(w, fV->getMaxIntrinsicWidth()); h += fV->getHeight() + 3; }
    fSize = {std::ceil(std::min(w, 380.f)) + 25, std::ceil(h)};
  }
  std::unique_ptr<skia::textlayout::Paragraph> fT, fK, fB, fV;
  SkSize fSize{0, 0};
};

// says at the top that it is on, and ends it
class PointChip : public Button {
 public:
  explicit PointChip(std::function<void()> done) : Button("Pointing · Esc ends it", std::move(done)) { menuMark = false; glows = false; setOn(true); }
};

}  // namespace

class TutorialLayer : public View {
 public:
  TutorialLayer(ArrangeScreen* s, std::shared_ptr<View*> cell) : fS(s), fCell(std::move(cell)) {
    ownSize = wholeWindow = true;
    movable = false;
    onTop = true;
    dimsUnder = false;
    outset = 0;
    View* top = add<View>();
    top->row().justify(1);
    top->widthPct(100);
    top->padding(44, 0);
    top->add<PointChip>([this] { window()->closeLayer(this); });
    fCard = add<HelpCard>();
    fCard->setHidden(true);
  }
  ~TutorialLayer() override {
    if (*fCell == this) *fCell = nullptr;
    if (fWin) fWin->tipsOn = fTips;
  }
  void begin() {
    fWin = window();
    fTips = fWin->tipsOn;
    fWin->tipsOn = false;  // the card says it
    fWin->watchPointer(this);
    pointerAt(fWin->pointerPos());
    wakeAt(fWin->now());
  }
  void fitTo(SkSize s) override {
    width(s.width());
    height(s.height());
    if (s != fFit) { fFit = s; place(s); }
  }
  bool hitSelf(SkPoint) const override { return false; }
  std::string describe() const override { return "Pointing"; }
  void pointerAt(SkPoint p) override {
    if (p == fAt) return;
    fAt = p;
    look();
  }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Escape) return false;
    window()->closeLayer(this);
    return true;
  }
  void wake(double now) override {  // a value that moves by itself, a window that opened
    look();
    wakeAt(now + .15);
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (fArea.isEmpty()) return;
    c->drawRRect(SkRRect::MakeRectXY(fArea.makeOutset(2, 2), ctlCorner(6), ctlCorner(6)), line(x.th.accent, 2));
  }

 private:
  // what stands under the pointer: its words, its key, its value and the piece it is about
  bool find(std::string& text, std::string& cap, std::string& value, SkRect& area) {
    Window* w = window();
    View* v = w->captured() && View::alive(w->captured()) ? w->captured() : w->viewUnder(fAt, this);  // held: it stays on what is dragged
    for (View* q = v; q; q = q->parent()) if (q == this) return false;
    const View* hit = v;
    for (; v; v = v->parent()) {
      SkRect a = v->bounds();
      const std::string t = v->helpAt(v->toLocal(fAt), &a);
      if (t.empty()) continue;
      const SkRect r = v->winRect();
      const float k = v->winScale();
      area = SkRect::MakeXYWH(r.left() + a.left() * k, r.top() + a.top() * k, a.width() * k, a.height() * k);
      if (!area.intersect(v->winArea())) area = r;
      text = t;
      if (!v->cmd.empty() && w->keyOf) cap = w->keyOf(v->cmd);
      break;
    }
    if (text.empty()) return false;
    value = valueOf(hit);
    return true;
  }
  std::string valueOf(const View* hit) const {
    song::Song* S = fS->song();
    if (!S) return {};
    for (const View* v = hit; v; v = v->parent()) {
      std::vector<View::KnobSpot> spots;
      v->knobSpots(spots);
      const SkPoint p = v->toLocal(fAt);
      for (auto& s : spots)
        if (s.r.contains(p.x(), p.y()))
          if (const song::Knob k = song::findKnob(song::knobTracks(S->shown(), s.pid), s.pid)) return k.text(k.base());
    }
    const std::string id = fS->controlAt(hit);
    if (id == "transport.tempo") { char b[32]; std::snprintf(b, sizeof b, "%.5g bpm", S->bpm); return b; }
    if (id == "transport.play") return fS->playing() ? "Playing" : "Stopped";
    if (id == "transport.loop") return S->loopOn ? "On" : "Off";
    if (const BarControl* c = id.empty() ? nullptr : fS->findControl(id); c && c->button && c->button->on()) return "On";
    if (const ArrHeaders* h = fS->headers(); hit == h) {
      const SkPoint p = h->toLocal(fAt);
      for (int t = 0; t < (int)S->tracks.size(); ++t)
        for (int b = 0; b < 3; ++b)
          if (h->buttonRect(t, b).contains(p.x(), p.y())) return (b == 0 ? S->tracks[t].mute : b == 1 ? S->tracks[t].solo : fS->armed(S->tracks[t].id)) ? "On" : "Off";
    }
    return {};
  }
  void look() {
    if (!window()) return;
    std::string text, cap, value, title, body;
    SkRect area = SkRect::MakeEmpty();
    const bool any = find(text, cap, value, area);
    if (any) splitHelp(text, title, body);
    if (area != fArea) {
      if (!fArea.isEmpty()) invalidate(fArea.makeOutset(5, 5));
      fArea = area;
      if (!fArea.isEmpty()) invalidate(fArea.makeOutset(5, 5));
    }
    if (!any) { fCard->setHidden(true); return; }
    if (const size_t k = cap.empty() ? std::string::npos : title.find(" (" + cap + ")"); k != std::string::npos) title.resize(k);
    const bool changed = fCard->set(title, cap, body, value);
    if (fCard->hidden()) fCard->setHidden(false);
    place(window()->size());
    if (changed) fCard->invalidate();
  }
  void place(SkSize W) {  // the card beside the pointer, always inside the window
    if (!fCard || fCard->hidden()) return;
    const SkSize s = fCard->size();
    float x = fAt.x() + 16, y = fAt.y() + 20;
    if (x + s.width() > W.width() - 6) x = std::max(6.f, std::min(fAt.x() - 12, W.width() - 6) - s.width());
    if (y + s.height() > W.height() - 6) y = std::max(6.f, std::min(fAt.y() - 12, W.height() - 6) - s.height());
    const SkRect r = SkRect::MakeXYWH(std::round(x), std::round(y), s.width(), s.height());
    if (r != fCard->frame()) fCard->placeNow(r);
  }
  ArrangeScreen* fS;
  std::shared_ptr<View*> fCell;
  Window* fWin = nullptr;
  bool fTips = true;
  HelpCard* fCard = nullptr;
  SkSize fFit{0, 0};
  SkPoint fAt{-1e6f, -1e6f};
  SkRect fArea = SkRect::MakeEmpty();
};

void ArrangeScreen::toggleTutorial() {
  Window* w = window();
  if (!w) return;
  if (*fTutorial) { w->closeLayer(*fTutorial); return; }
  auto v = std::make_unique<TutorialLayer>(this, fTutorial);
  TutorialLayer* t = v.get();
  *fTutorial = t;
  w->openLayer(std::move(v), {0, 0}, false, false);
  t->begin();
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
