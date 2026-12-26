// Fortuan Native: the panel beside the picked channel in the Mixer's Stage view (stage.h).
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "core/ui/materials.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "song/knobs.h"
#include "mixer/mixer.h"
#include "mixer/stage.h"
#include "mixer/strip_draw.h"
#include "scene.h"

namespace fn::ui {
using namespace strip;
using namespace stage;

namespace {
constexpr float kPad = 12, kStep = 24, kTick = 22, kFact = 18, kBtn = 22, kFs = 11, kHead = 20;
constexpr SkColor kPaneBg = 0xff191c22, kLab = 0xffb9bcc8, kMut = 0xff8a8e9b, kInk = 0xffececf1, kRecRed = 0xffff4b5a;
constexpr double kAmtLo = -24, kAmtHi = 12;  // the room's amount and a sound's own share, dB (song.h)

float amtPos(double db) { return (float)std::clamp((db - kAmtLo) / (kAmtHi - kAmtLo), 0.0, 1.0); }
double amtAt(float n) { return std::round((kAmtLo + n * (kAmtHi - kAmtLo)) * 2) / 2; }
std::string amtText(float n) {
  char s[24];
  std::snprintf(s, sizeof s, "%+.1f dB", amtAt(n));
  return amtAt(n) == 0 ? "0 dB" : s;
}
double tailAt(float n) { return std::round(100 * std::pow(2.0, 2 * n - 1)); }  // 50 to 200 %, 100 in the middle
float tailPos(double pc) { return (float)std::clamp((std::log2(std::max(1.0, pc) / 100) + 1) / 2, 0.0, 1.0); }
double numOf(const fm::Value& v, double d) { return v.isNum() ? v.num() : d; }
}  // namespace

StagePanel::StagePanel(MixerPanel* p, StagePane* s) : fP(p), fS(s) {
  outset = 0;
  shrink(0);
  const float col = std::max({Slider::nameRoom("Height"), Slider::nameRoom("Amount"), Slider::nameRoom("Width")}) + 4;
  auto make = [&](const char* name, const char* tip_) {
    Slider* k = add<Slider>(kWide - 2 * kPad);
    k->setLook(Slider::Named, name);
    k->nameWidth = col;
    k->tip = tip_;
    k->setHidden(true);
    return k;
  };
  ArrangeScreen* A = p->screen();
  // the height is a knob of the song: a lane, a modulator or a recording has its say
  fHeight = make("Height", "How high the sound stands, from the floor");
  auto pid = [this] { song::Song* S = fP->song(); return S && fTrack >= 0 && fTrack < (int)S->tracks.size() ? axisPid(*S, fTrack, 2) : std::string(); };
  auto turnTo = [this, A, pid](float n) {
    if (fSyncing || pid().empty()) return;
    const double m = .15 + n * (sizeOf(fS->room()).h - .3) - al::stage::kEar;
    fP->holdStrips = true;
    A->noteKnob(pid());
    A->turnKnob(pid(), al::stage::metresToLane(2, m));
    fP->holdStrips = false;
  };
  fHeight->format = [this](float n) { char s[16]; std::snprintf(s, sizeof s, "%.1f m", .15 + n * (sizeOf(fS->room()).h - .3)); return std::string(s); };
  fHeight->onPress = [A, pid] { if (!pid().empty()) A->holdKnob(pid(), true); };
  fHeight->onChange = turnTo;
  fHeight->onLetGo = [this, A, pid] {
    if (pid().empty()) return;
    fP->holdStrips = true;
    A->holdKnob(pid(), false);
    fP->holdStrips = false;
    fP->noteStep();
  };
  // its width and its share of the room are heard at once and written into the song when the hand lets go
  fWidth = make("Width", "How wide the sound is: a point, or as wide as it was recorded");
  fWidth->format = [](float n) { return std::string(n < .2f ? "point" : n > .7f ? "wide" : "medium"); };
  fWidth->onChange = [this](float n) { live("w", std::round(n * 100) / 100); };
  fTrim = make("Room", "How much of the room this sound brings along");
  fTrim->format = amtText;
  fTrim->bipolar = false;
  fTrim->defaultValue = amtPos(0);
  fTrim->onChange = [this](float n) { live("amt", amtAt(n)); };
  for (Slider* s : {fWidth, fTrim})
    s->onLetGo = [this] { if (song::Song* S = fP->song()) { S->endGesture(); fP->commit(false); } };
  // the whole room
  fAmount = make("Amount", "How much of the room is heard, for every sound. Heard when you let go");
  fAmount->format = amtText;
  fAmount->defaultValue = amtPos(0);
  fTail = make("Tail", "How long the room rings out. Heard when you let go");
  fTail->format = [](float n) { return std::to_string((int)tailAt(n)) + "%"; };
  fTail->defaultValue = .5f;
  auto wire = [this](Slider* s, const char* key, double (*real)(float)) {
    s->onChange = [this, s, key, real](float n) {
      if (fSyncing) return;
      if (song::Song* S = fP->song()) S->setSpace(key, fm::Value::num(real(n)), true);
      if (!s->dragging()) { if (song::Song* S = fP->song()) S->endGesture(); fS->roomChanged(); }  // the wheel or a double-click
    };
    s->onLetGo = [this] { if (song::Song* S = fP->song()) S->endGesture(); fS->roomChanged(); };
  };
  wire(fAmount, "amt", amtAt);
  wire(fTail, "tail", tailAt);
}

void StagePanel::live(const char* key, double v) {
  song::Song* S = fP->song();
  if (fSyncing || !S || fTrack < 0 || fTrack >= (int)S->tracks.size()) return;
  S->setPlace(fTrack, key, fm::Value::num(v), true);
  if (const song::Knob k = song::findKnob(S->shown().get("tracks"), axisPid(*S, fTrack, 0)); k && k.fx >= 0) {
    char b[160];
    std::snprintf(b, sizeof b, "[{\"n\":\"%s\",\"k\":\"fx\",\"d\":\"%s\",\"p\":{\"%s\":%.6g}}]", S->tracks[(size_t)fTrack].id.c_str(), fm::scene::kStageFx, key, v);
    fP->engine().params(b);
  }
  fS->sync();
  if (readFacts()) invalidate();
  if (!fWidth->dragging() && !fTrim->dragging()) { S->endGesture(); fP->commit(false); }
}

void StagePanel::place(float w, float h) {
  fW = w;
  fH = h;
  width(w).height(h);
  sync();
}

void StagePanel::sync() {
  if (hidden() || fW <= 0) return;
  song::Song* S = fP->song();
  fTrack = fS->picked();
  fSpace = S && fS->spaceOn();
  const song::Track* t = S && fTrack >= 0 ? &S->tracks[(size_t)fTrack] : nullptr;
  const StagePane::Facts f = fS->facts(fTrack);
  fIn = f.in;
  fMove = false;
  for (int a = 0; t && a < 3; ++a) if (auto i = S->pauto.find(axisPid(*S, fTrack, a)); i != S->pauto.end() && !i->second.empty()) fMove = true;
  // what cannot be put into the room says why
  fCan = false;
  fSay.clear();
  if (!fSpace) fSay = {"The stage is a picture of", "pan and level. Nothing is", "added to the sound."};
  else if (!t) fSay = {"Pick a sound to move it."};
  else if (t->kind == "return") fSay = {"A return has no place:", "it comes from everywhere."};
  else {
    int above = -1;
    for (int g = fTrack, n = 0; n < 12 && !S->tracks[(size_t)g].grp.empty(); ++n) {
      g = S->trackIndex(S->tracks[(size_t)g].grp);
      if (g < 0) break;
      if (S->place(g).on) above = g;
    }
    if (above >= 0) fSay = {"It stands in the room with", "its group."};
    else {
      fCan = true;
      if (!fIn) fSay = t->kind == "group" ? std::vector<std::string>{"Its channels stand in the", "room by themselves. Put in,", "the group is one sound."}
                                          : std::vector<std::string>{"Stays dry and in front of", "you, as in the Console."};
    }
  }
  layout();
  fSyncing = true;
  if (S) {
    const fm::Value sp = S->space();
    auto set = [](Slider* s, float v) { if (!s->dragging() && std::fabs(s->value() - v) > 1e-4f) s->setValue(v); };
    set(fAmount, amtPos(numOf(sp.get("amt"), 0)));
    set(fTail, tailPos(numOf(sp.get("tail"), 100)));
    if (t) {
      const song::Song::Spot p = S->place(fTrack);
      set(fWidth, (float)p.w);
      set(fTrim, amtPos(p.amt));
      if (fIn) {
        set(fHeight, (float)std::clamp((f.height - .15) / (sizeOf(fS->room()).h - .3), 0.0, 1.0));
        const ArrangeScreen::KnobLook k = fP->screen()->knobLook(axisPid(*S, fTrack, 2));
        DialLook l;
        l.lane = k.lane;
        l.on = k.on;
        l.color = t->color;
        fHeight->setMarks(l);
      }
    }
  }
  fSyncing = false;
  readFacts();
  invalidate();
}

bool StagePanel::readFacts() {
  const StagePane::Facts f = fS->facts(fTrack);
  char s[32];
  std::string now[3];
  std::snprintf(s, sizeof s, "%.1f m", f.metres);
  now[0] = s;
  const double a = std::fabs(f.turn);
  if (a < 4) now[1] = "in front";
  else if (a > 176) now[1] = "behind";
  else { std::snprintf(s, sizeof s, "%d\xC2\xB0 %s", (int)std::lround(a), f.turn < 0 ? "left" : "right"); now[1] = s; }
  now[2] = std::to_string((int)std::lround(f.share * 100)) + "%";
  bool other = false;
  for (int i = 0; i < 3; ++i) if (now[i] != fFact[i]) { fFact[i] = now[i]; other = true; }
  return other;
}

void StagePanel::step() {
  if (hidden() || !fIn) return;
  const double t = now();
  if (fStepT >= 0 && t >= fStepT && t - fStepT < 1 / 8.0) return;
  fStepT = t;
  if (!readFacts()) return;
  if (fFactsY > 0) invalidate(SkRect::MakeXYWH(kPad, fFactsY, fW - 2 * kPad, 3 * kFact));
  if (fMove && !fHeight->hidden() && !fHeight->dragging()) {
    fSyncing = true;
    fHeight->setValue((float)std::clamp((fS->facts(fTrack).height - .15) / (sizeOf(fS->room()).h - .3), 0.0, 1.0));
    fSyncing = false;
  }
}

// From the top: the sound. From the bottom: the room. A low Mixer leaves out what is said elsewhere too, from the middle.
void StagePanel::layout() {
  for (SkRect& r : fR) r = SkRect::MakeEmpty();
  fFactsY = fMoveY = fTextY = fRoomY = 0;
  const float L = kPad, R = fW - kPad, B = fH - 10, w = R - L;
  std::vector<Slider*> shown;
  auto slide = [&](Slider* s, float y) { placeAt(s, SkRect::MakeXYWH(L, y + 2, w, 18)); shown.push_back(s); };
  float y = 38, bottom = B;
  auto btn = [&](What k, float x, float yy, float ww) { fR[k] = SkRect::MakeXYWH(x, yy, ww, kBtn); };
  if (!fSpace) {
    fTextY = y + 18;
    if (y + 80 + kBtn <= B) btn(SpaceOn, L, y + 18 + 3 * 15 + 8, Slider::nameRoom("Turn Space on") + 18);
    else if (y + kBtn <= B) { fTextY = 0; btn(SpaceOn, L, y - 4, Slider::nameRoom("Turn Space on") + 18); }
  } else {
    // ---- the sound: how much of it fits decides what the room gets
    const bool full = fCan && fIn;
    float need = fCan ? kTick : 0;
    if (!full) need += (float)fSay.size() * 15 + 10;
    const float room = B - y;
    const bool facts = full && need + kTick + 3 * kFact <= room;
    if (full && need + kTick <= room) need += kTick;
    if (facts) need += 3 * kFact + 6;
    int sliders = 0;
    while (full && sliders < 3 && need + kStep <= room) { ++sliders; need += kStep; }
    const bool move = full && need + 6 + kHead + kBtn <= room, move2 = move && need + 6 + kHead + 2 * kBtn + 4 <= room;
    if (move) need += 6 + kHead + kBtn + (move2 ? kBtn + 4 : 0);
    if (fCan && y + kTick <= B) { fR[In] = SkRect::MakeXYWH(L, y, w, 20); y += kTick; }
    if (full && y + kTick <= B) { fR[Follow] = SkRect::MakeXYWH(L, y, w, 20); y += kTick; }
    if (!full) { fTextY = y + 14; y += (float)fSay.size() * 15 + 10; }
    if (facts) { fFactsY = y + 2; y += 3 * kFact + 6; }
    Slider* const own[3] = {fHeight, fWidth, fTrim};
    for (int i = 0; i < sliders; ++i) { slide(own[i], y); y += kStep; }
    if (move) {
      fMoveY = y + 6;
      y += 6 + kHead;
      const float dw = Slider::nameRoom("Draw a path") + 16, rw = Slider::nameRoom("Record") + 28;
      btn(DrawB, L, y, dw);
      btn(RecB, L + dw + 4, y, std::min(rw, w - dw - 4));
      y += kBtn + 4;
      if (move2) {
        const float bw = Slider::nameRoom("16 bars") + 24, pw = Slider::nameRoom("Repeat") + 20;
        btn(BarsB, L, y, bw);
        btn(RepeatSw, L + bw + 8, y, pw);
        if (fMove) btn(ClearB, R - Slider::nameRoom("Clear") - 12, y, Slider::nameRoom("Clear") + 12);
        y += kBtn + 4;
      }
    }
    // ---- the room, from the bottom up, in what is left
    const float left = B - y - 10;
    if (left >= kBtn) {
      const float hw = (w - 4) / 2;
      btn(Phones, L, B - kBtn, hw);
      btn(Speakers, L + hw + 4, B - kBtn, hw);
      bottom = B - kBtn - 6;
      if (left >= kBtn + 6 + 2 * kStep && !fS->room().open) { slide(fTail, bottom - kStep); slide(fAmount, bottom - 2 * kStep); bottom -= 2 * kStep + 2; }
      else if (left >= kBtn + 6 + kStep) { slide(fAmount, bottom - kStep); bottom -= kStep + 2; }
      if (bottom - y - 10 >= 40) fRoomY = bottom - 34;
    }
  }
  for (Slider* s : {fHeight, fWidth, fTrim, fAmount, fTail}) {
    const bool show = std::find(shown.begin(), shown.end(), s) != shown.end();
    if (s->hidden() == show) s->setHidden(!show);
  }
  relayout();
}

void StagePanel::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const SkRect b = bounds();
  const float rad = cardCorner(8), L = kPad, R = b.right() - kPad;
  c->drawRect(b, fillP(pageC(kSlate)));
  c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), fillP(pageC(kPaneBg)));
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(.5f, .5f), rad - .5f, rad - .5f), strokeP(pageC(kSlateLine)));
  song::Song* S = fP->song();
  const bool phones = S && S->space().get("out").str() == "headphones";
  Lit lit(this, c, x);
  if (S && fMoveY > 0 && fS->drawing()) lit.lamp(fR[DrawB], th.onTop);
  if (S && fMoveY > 0 && fS->recording()) lit.lamp(fR[RecB], th.onTop);
  if (S) lit.lamp(fR[phones ? Phones : Speakers], th.onTop);
  lit.ready();
  if (!S) return;
  const SkColor lab = pageC(kLab), mut = pageC(kMut), ink = pageC(kInk);
  const song::Track* t = fTrack >= 0 && fTrack < (int)S->tracks.size() ? &S->tracks[(size_t)fTrack] : nullptr;
  if (!fSpace) drawTxt(c, x, "Space is off", L, 25, 13, ink, R - L, false, false, true);
  else if (t) {
    c->drawRect(SkRect::MakeXYWH(L, 15, 10, 10), fillP(t->color));
    drawTxt(c, x, t->name, L + 17, 25, 13, ink, R - L - 17, false, false, true);
  }
  auto tick = [&](What w, const char* s, bool on) {
    const SkRect r = fR[w];
    if (r.isEmpty()) return;
    const bool hot = fHotW == w;
    drawTick(c, th, SkRect::MakeXYWH(r.left(), r.centerY() - 7, 14, 14), on ? 1.f : 0.f, hot);
    drawTxt(c, x, s, r.left() + 20, r.centerY() + 3.9f, kFs, on || hot ? ink : lab);
  };
  auto button = [&](What w, const std::string& s, bool on, bool dot = false, bool arrow = false) {
    const SkRect r = fR[w];
    if (r.isEmpty()) return;
    lit.button(r, {.on = on, .hot = fHotW == w});
    const SkColor in = on ? th.onAccent : th.btnInk;
    if (dot) { c->drawCircle(r.left() + 11, r.centerY(), 3.2f, fillP(on ? SK_ColorWHITE : kRecRed)); drawTxt(c, x, s, r.left() + 20, r.centerY() + 3.9f, kFs, in, r.width() - 22); }
    else if (arrow) { drawTxt(c, x, s, r.left() + 8, r.centerY() + 3.9f, kFs, in, r.width() - 20); tri(c, r.right() - 9, r.centerY(), 3, true, in); }
    else drawTxt(c, x, s, r.centerX(), r.centerY() + 3.9f, kFs, in, r.width() - 4, true);
  };
  button(SpaceOn, "Turn Space on", false);
  tick(In, "In the room", fIn);
  tick(Follow, "Fader moves it", fTrack >= 0 && follows(*S, fTrack));
  if (fTextY > 0) for (size_t i = 0; i < fSay.size(); ++i) drawTxt(c, x, fSay[i], L, fTextY + (float)i * 15, kFs, lab, R - L);
  if (fFactsY > 0) {
    static const char* const kNames[3] = {"Distance", "Direction", "Room sound"};
    for (int i = 0; i < 3; ++i) {
      const float y = fFactsY + (float)i * kFact + 12;
      drawTxt(c, x, kNames[i], L, y, kFs, lab);
      drawTxt(c, x, fFact[i], R - txtW(x, fFact[i], kFs), y, kFs, ink);
    }
  }
  if (fMoveY > 0) {
    drawTxt(c, x, "Move through the song", L, fMoveY + 11, kFs, mut);
    button(DrawB, "Draw a path", fS->drawing());
    button(RecB, "Record", fS->recording(), true);
    const int n = fS->pathBars();
    button(BarsB, std::to_string(n) + (n == 1 ? " bar" : " bars"), false, false, true);
    tick(RepeatSw, "Repeat", fS->pathRepeats());
    button(ClearB, "Clear", false);
  }
  if (fRoomY > 0) {
    const al::stage::Room& r = fS->room();
    int n;
    std::string s = al::stage::rooms(n)[r.room].name;
    if (!r.open) s += std::string(", ") + al::stage::wallMaterials(n)[r.wall].name;
    c->drawRect(SkRect::MakeLTRB(L, fRoomY - 8, R, fRoomY - 7), fillP(pageC(kSlateLine)));
    drawTxt(c, x, s, L, fRoomY + 9, 12, ink, R - L, false, false, true);
    drawTxt(c, x, fS->roomWords(), L, fRoomY + 25, kFs, mut, R - L);
  }
  button(Phones, "Headphones", phones);
  button(Speakers, "Speakers", !phones);
}

StagePanel::What StagePanel::hit(SkPoint p) const {
  for (int i = 1; i < kWhats; ++i) if (!fR[i].isEmpty() && fR[i].contains(p.x(), p.y())) return (What)i;
  return Nothing;
}
void StagePanel::hoverChanged() {
  if (hovered() || fHotW == Nothing) return;
  invalidate(fR[fHotW]);
  fHotW = Nothing;
}
Cursor StagePanel::cursorAt(SkPoint p, uint32_t) const { return hit(p) == Nothing ? Cursor::None : Cursor::Point; }

bool StagePanel::pointer(const PointerEvent& e, SkPoint p) {
  const What w = hit(p);
  if (e.kind == PointerEvent::Move) {
    if (w != fHotW) { if (fHotW != Nothing) invalidate(fR[fHotW]); fHotW = w; if (w != Nothing) invalidate(fR[w]); }
    return false;
  }
  if (e.kind != PointerEvent::Down || e.button != 0 || w == Nothing) return false;
  song::Song* S = fP->song();
  if (!S) return false;
  switch (w) {
    case SpaceOn: fS->space(true); break;
    case In: fS->putIn(fTrack, !fIn); break;
    case Follow: fS->setFollow(fTrack, !follows(*S, fTrack)); break;
    case DrawB: fS->setDrawing(!fS->drawing()); break;
    case RecB: fS->setRecording(!fS->recording()); break;
    case ClearB: fS->clear(); break;
    case RepeatSw: fS->setPathRepeats(!fS->pathRepeats()); break;
    case Phones: fS->setOut(true); break;
    case Speakers: fS->setOut(false); break;
    case BarsB: {
      std::vector<MenuItem> items;
      for (int n : {1, 2, 4, 8, 16}) {
        MenuItem m;
        m.label = std::to_string(n) + (n == 1 ? " bar" : " bars");
        m.check = true;
        m.checked = n == fS->pathBars();
        m.run = [this, n] { fS->setPathBars(n); };
        items.push_back(std::move(m));
      }
      const SkRect a = winRect();
      if (window()) fP->lastLayer = openMenu(*window(), std::move(items), {a.left() + fR[BarsB].left() * winScale(), a.top() + (fR[BarsB].bottom() + 3) * winScale()});
      break;
    }
    default: break;
  }
  return true;
}

std::string StagePanel::hintAt(SkPoint p) const {
  switch (hit(p)) {
    case DrawB: return "Click, then draw the way on the floor of the room";
    case RecB: return "Click, then drag the sound while the song plays";
    case BarsB: return "How long one way takes";
    default: return {};
  }
}

std::string StagePanel::helpAt(SkPoint p, SkRect* area) const {
  const What w = hit(p);
  if (w != Nothing) *area = fR[w];
  switch (w) {
    case SpaceOn: return "Space|Puts the song into a room.";
    case In: return "In the room|On, the sound is heard from its place in the room. Off, it stays dry, with its pan. Kick and bass are often better dry.";
    case Follow: return "Fader moves it|On, a quieter sound stands further away and a louder one nearer, and dragging it nearer makes it louder: 6 dB for half the distance.";
    case DrawB: return "Draw a path|Draw a line on the floor and the sound walks along it with the song. It becomes automation in the arrangement.";
    case RecB: return "Record|Drag the sound while the song plays: its move becomes automation.";
    case ClearB: return "Clear|Takes the sound's move out of the song. It stands still again.";
    case BarsB: return "Length|How many bars one way along a drawn path takes.";
    case RepeatSw: return "Repeat|On, the path is walked again and again. Off, once.";
    case Phones: return "Headphones|The room as two ears hear it. Best on headphones only.";
    case Speakers: return "Speakers|The room for two loudspeakers.";
    default: return "Place|Where the picked sound stands, how it moves, and the room it is in.";
  }
}

void StagePanel::knobSpots(std::vector<KnobSpot>& out) const {
  song::Song* S = fP->song();
  if (!S || fHeight->hidden() || fTrack < 0 || fTrack >= (int)S->tracks.size()) return;
  const SkRect w = winRect(), r = fHeight->winRect().makeOffset(-w.left(), -w.top());
  const float s = std::max(.01f, winScale());
  out.push_back({axisPid(*S, fTrack, 2), SkRect::MakeLTRB(r.left() / s, r.top() / s, r.right() / s, r.bottom() / s)});
}

// ============================================================================================ the Mixer's side of it

namespace {
constexpr float kEdge = 5, kGapMaster = 6, kPaneTop = 8.5f;  // the Mixer's edge, the room around the Master, the outlines' top (mixer.cpp)

// how far a sound can stand in a direction before it meets a wall (metres from the ears, 15 cm in front of it)
double toWall(const al::stage::Room& r, double ux, double uy) {
  const RoomSize s = sizeOf(r);
  const double m = r.open ? .5 : .15, ex = r.open ? 0 : r.ear.x, ey = r.open ? 0 : r.ear.y;
  double d = 1e9;
  if (std::fabs(ux) > 1e-9) d = std::min(d, ((ux > 0 ? s.w / 2 - m - ex : -s.w / 2 + m - ex)) / ux);
  if (std::fabs(uy) > 1e-9) d = std::min(d, ((uy > 0 ? s.d / 2 - m - ey : -s.d / 2 + m - ey)) / uy);
  return d;
}
}  // namespace

int MixerPanel::pickedSound() const {
  const song::Song* S = song();
  if (!S) return -1;
  if (!fS->masterSelected() && fS->selTrack >= 0 && fS->selTrack < (int)S->tracks.size() && fS->trackShown(fS->selTrack)) return fS->selTrack;
  if (const int i = fSoundId.empty() ? -1 : S->trackIndex(fSoundId); i >= 0) return i;
  for (size_t i = 0; i < S->tracks.size(); ++i) if (isSound(S->tracks[i])) return (int)i;
  return -1;
}

float MixerPanel::sideWidth() const {
  if (!stageView()) return 0;
  const float in = panelWidth() - 2 * kEdge - (fMaster && fPinned ? masterWidth() + 2 * kGapMaster : 0);
  return in >= StagePanel::kWide + 260 ? StagePanel::kWide : 0;
}

// The Stage shows one channel, the picked one, while there is room for it; the other views all that no folded group hides.
void MixerPanel::showChannels() {
  song::Song* S = song();
  if (!S) return;
  const bool st = stageView();
  const int picked = st ? pickedSound() : -1;
  if (st) {
    fSoundId = picked >= 0 ? S->tracks[(size_t)picked].id : "";
    const float in = panelWidth() - 2 * kEdge - (fMaster && fPinned ? masterWidth() + 2 * kGapMaster : 0);
    fStripThere = picked >= 0 && in - sideWidth() - handWidth(picked) - 11 >= StagePane::kLeast;
    if (fOpenAt >= 0 && fOpenAt != picked) { fOpenId.clear(); fOpenSec = 0; fOpenFxAt = fOpenAt = -1; }
  }
  for (size_t i = 0; i < fStrips.size() && i < S->tracks.size(); ++i) {
    const bool hide = st ? !fStripThere || (int)i != picked : S->tracks[i].hidden;
    if (fStrips[i]->hidden() != hide) fStrips[i]->setHidden(hide);
  }
}

void MixerPanel::placeStage(float bodyH) {
  const bool st = stageView();
  const float side = sideWidth();
  fStage->setHidden(!st);
  fSide->setHidden(!st || side <= 0);
  if (!st) return;
  for (View* v : {(View*)fStage, (View*)fSide}) YGNodeStyleSetMargin(v->node(), YGEdgeTop, kPaneTop);  // as high as the Master's outline
  const float in = panelWidth() - 2 * kEdge - (fMaster && fPinned ? masterWidth() + 2 * kGapMaster : 0);
  const float row = fStripThere ? rowWidth() : 6;  // a Master that is not kept in view is scrolled to
  fStageW = std::max(120.f, std::floor(in - row - side));
  fStage->place(fStageW, bodyH + 13);
  if (side > 0) fSide->place(side, bodyH + 13);
}

void MixerPanel::stageFacts() { if (stageView()) fSide->sync(); }
void MixerPanel::playheadMoved() { if (!hidden() && stageView()) fStage->playheadMoved(); }

double MixerPanel::gainNow(int track) const { return track >= 0 && track < (int)fStrips.size() ? fStrips[(size_t)track]->gain() : 1; }
double MixerPanel::panNow(int track) const {
  if (track < 0 || track >= (int)fStrips.size()) return 0;
  const MixerStrip* s = fStrips[(size_t)track];
  const song::Track* t = s->trk();
  return !t ? 0 : s->fLivePan > -2 ? t->split ? song::panSide((t->panL + t->panR) / 2, s->fLivePan) : s->fLivePan : t->split ? t->panMid() : fS->mixValue("t:" + t->id + ":pan", t->pan);
}
void MixerPanel::showLive(int track, double gain, double pan) {
  if (track < 0 || track >= (int)fStrips.size()) return;
  MixerStrip* s = fStrips[(size_t)track];
  s->fLiveGain = gain;
  s->fLivePan = pan > -2 && s->trk() ? s->trk()->panFor(pan) : pan;
  s->invalidate();
}
float MixerPanel::levelNow(int track) const {
  return track >= 0 && track < (int)fStrips.size() ? std::max(fStrips[(size_t)track]->fL, fStrips[(size_t)track]->fR) : 0;
}

// ---- "Fader moves it": distance times volume stays the same, so half as loud (-6 dB) is twice as far away. A wall stops the
// sound; where the volume would have put it is kept with its place (fk, and fd: the distance it was stopped at), so that
// the same fader brings it back to where it was.
void MixerPanel::alongBegin(int track) {
  song::Song* S = song();
  if (!S || track < 0 || track >= (int)S->tracks.size()) return;
  for (const Along& a : fAlong) if (a.track == track) return;
  if (!S->placed(track) || fStage->holding(track) || hasMove(*S, track)) return;  // a move in the song has the say
  const song::Song::Spot p = S->place(track);
  const fm::Value sp = S->trackValue(track).get("sp"), fk = sp.get("fk"), fd = sp.get("fd");
  const double d = std::hypot(p.x, p.y), g = S->tracks[(size_t)track].vol;
  const bool kept = fk.isNum() && fd.isNum() && std::fabs(fd.num() - d) < .01;
  Along a;
  a.track = track;
  a.x = a.x1 = p.x;
  a.y = a.y1 = p.y;
  a.z = p.z;
  a.k = kept ? fk.num() : g < .01 ? d : d * g;  // a silent channel: its place counts as the one at 0 dB
  a.vol = follows(*S, track);
  a.stop = kept;
  fAlong.push_back(a);
}

void MixerPanel::along(int track, double gain, double pan, int how) {
  song::Song* S = song();
  auto it = std::find_if(fAlong.begin(), fAlong.end(), [&](const Along& a) { return a.track == track; });
  if (S && it != fAlong.end()) {
    Along& a = *it;
    const al::stage::Room r = roomOf(*S);
    const double d0 = std::hypot(a.x, a.y);
    double ux = d0 > 1e-6 ? a.x / d0 : 0, uy = d0 > 1e-6 ? a.y / d0 : 1, d = d0;
    if (pan > -2) { ux = std::clamp(pan, -1.0, 1.0); uy = (a.y < 0 ? -1 : 1) * std::sqrt(std::max(0.0, 1 - ux * ux)); }
    if (gain > -2 && a.vol) d = a.k / std::max(gain, 1e-3);
    const double want = d;
    d = std::min(std::max(d, std::min(d0, .5)), toWall(r, ux, uy));
    const bool moves = pan > -2 || (gain > -2 && a.vol), stop = std::fabs(d - want) > 1e-3 || a.stop;
    a.x1 = moves ? ux * d : a.x;
    a.y1 = moves ? uy * d : a.y;
    const bool other = std::hypot(a.x1 - a.x, a.y1 - a.y) > 1e-4;
    if (moves && (other || how < 2)) {
      if (how < 2) { fS->hearKnob("t:" + S->tracks[(size_t)track].id + ":sx", al::stage::metresToLane(0, a.x1)); fS->hearKnob("t:" + S->tracks[(size_t)track].id + ":sy", al::stage::metresToLane(1, a.y1)); }
      if (how > 0) {
        const bool now = how == 1;
        auto join = [&] { if (!now) S->amendNext(); };
        join();
        S->movePlace(track, a.x1, a.y1, a.z, now);
        if (stop) {
          join();
          S->setPlace(track, "fk", fm::Value::num(a.k), now);
          join();
          S->setPlace(track, "fd", fm::Value::num(d), now);
        }
      }
    }
    if (how == 2) fAlong.erase(it);
  }
  if (how < 2 && stageView()) { fStage->moved(track); fSide->step(); }
}

void MixerPanel::alongEnd(int track) {
  if (track < 0) fAlong.clear();
  else fAlong.erase(std::remove_if(fAlong.begin(), fAlong.end(), [&](const Along& a) { return a.track == track; }), fAlong.end());
}

bool MixerPanel::alongAt(int track, double& x, double& y) const {
  for (const Along& a : fAlong) if (a.track == track) { x = a.x1; y = a.y1; return true; }
  return false;
}

}  // namespace fn::ui
