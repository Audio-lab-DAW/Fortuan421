// Fortuan Native: the Mixer's Focus view (see focus.h; docs/native-ui/mixer.md, "The Focus view"): the panel, and what the
// Mixer needs for it (which view is on, how wide the slim channels and the panel are, the menus the panel opens).
#include "mixer/focus.h"
#include "mixer/stage.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "devices/pictures.h"
#include "devices/song_link.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPictureRecorder.h"
#include "include/core/SkRRect.h"
#include "mixer/mixer.h"
#include "mixer/strip_draw.h"

namespace fn::ui {
using namespace strip;

namespace {
constexpr float kPad = 12, kTop = 40, kGap = 14;    // inside the panel; where the parts begin under the name
constexpr float kHeadH = 18, kHeadStep = 22, kLabelH = 18, kDialH = 60, kDialW = 48, kSendW = 66;
constexpr float kPickH = 20, kPickGap = 4;
constexpr float kEdge = 5, kGapMaster = 6, kRowEnd = 8;   // the Mixer's edge, the room around the Master and after the last channel (mixer.cpp)
constexpr SkColor kPaneBg = 0xff191c22;

SkColor mutInk() { return pageC(0xff8a8e9b); }  // for marks only: what is read stands in labC() or inkC()

DialLook lookOf(const ArrangeScreen::KnobLook& k) {
  DialLook l;
  l.lane = k.lane;
  l.on = k.on;
  l.v = (float)k.v;
  l.mod = k.mod.any;
  l.lo = (float)k.mod.lo;
  l.hi = (float)k.mod.hi;
  l.live = k.mod.live;
  l.shown = k.mod.shown;
  l.now = (float)k.mod.now;
  l.wave = k.mod.wave;
  for (int i = 0; i < DialLook::kWave; ++i) l.w[i] = k.mod.w[i];
  l.color = 0xff4cc9f0;
  return l;
}

// the words of a note in lines of at most `room` points; what does not fit in `most` lines ends in an ellipsis (drawTxt)
std::vector<std::string> wrapped(const Ctx& x, const std::string& s, float size, float room, int most) {
  std::vector<std::string> out;
  std::string line;
  size_t at = 0;
  while (at < s.size()) {
    size_t end = s.find(' ', at);
    if (end == std::string::npos) end = s.size();
    const std::string word = s.substr(at, end - at), next = line.empty() ? word : line + " " + word;
    if (!line.empty() && txtW(x, next, size) > room) {
      if ((int)out.size() + 1 >= most) { out.push_back(line + " " + s.substr(at)); return out; }
      out.push_back(line);
      line = word;
    } else line = next;
    at = end + 1;
  }
  if (!line.empty()) out.push_back(line);
  return out;
}

// how wide a dial stands, so that its name and its read-out are whole wherever it is turned to
float dialRoom(const song::Knob& k) {
  float w = Slider::nameRoom(k.label);
  for (float n : {0.f, 0.2f, 0.4f, 0.6f, 0.8f, 1.f}) w = std::max(w, Slider::nameRoom(k.text(n)));
  return std::clamp(std::ceil(w * 1.1f), kDialW, 90.f);
}

bool isMix(const std::string& label) { return label == "Mix" || label == "Wet" || label == "Dry/Wet"; }
}  // namespace

FocusPane::FocusPane(MixerPanel* p) : fP(p) {
  outset = 0;
  shrink(0);
}

// ============================================================================================ which channel, made of what

// the selected channel (the Master too); with none selected the one that was shown stays
int FocusPane::choose() const {
  song::Song* S = fP->song();
  const ArrangeScreen* A = fP->screen();
  if (!S) return -2;
  if (A->masterSelected()) return -1;
  if (A->selTrack >= 0 && A->selTrack < (int)S->tracks.size() && A->trackShown(A->selTrack)) return A->selTrack;
  if (fId == "@master") return -1;
  if (const int i = fId.empty() ? -1 : S->trackIndex(fId); i >= 0) return i;
  for (size_t i = 0; i < S->tracks.size(); ++i) if (!S->tracks[i].hidden) return (int)i;
  return -1;
}

std::string FocusPane::plan() const {
  song::Song* S = fP->song();
  if (!S || fTrack < -1) return "-";
  std::string s = fId;
  if (fTrack >= 0 && S->tracks[(size_t)fTrack].split) s += "|split";
  const std::vector<song::Fx>& fx = fTrack < 0 ? S->masterFx : S->tracks[(size_t)fTrack].fx;
  for (const song::Fx& f : fx) s += "|" + f.id + ":" + f.type;
  if (fTrack >= 0 && S->tracks[(size_t)fTrack].kind != "return")
    for (int r : returnsFor(S, fTrack)) s += "|>" + S->tracks[(size_t)r].id + S->tracks[(size_t)r].name;
  return s;
}

bool FocusPane::held() const {
  auto h = [](const Knob& k) { return k.d && k.d->held(); };
  for (const Fx& f : fFx) for (const Knob& k : f.knobs) if (h(k)) return true;
  for (const Knob& k : fSends) if (h(k)) return true;
  return h(fPan) || (fSplit && fSplit->held()) || (fWide && fWide->held());
}

void FocusPane::place(float w, float h) {
  const bool same = w == fW && h == fH;
  fW = w;
  fH = h;
  width(w).height(h);
  const std::string was = fMade;
  sync();
  if (!same || was == fMade) layout();  // (new parts were laid out when they were made)
  invalidate();
}

void FocusPane::sync() {
  if (hidden() || fW <= 0) return;
  if (held()) { fLate = true; values(); return; }  // the dial in the hand stays; the rest follows when it is let go
  fLate = false;
  const int t = choose();
  song::Song* S = fP->song();
  const std::string id = t == -1 ? "@master" : t >= 0 ? S->tracks[(size_t)t].id : "";
  const bool other = id != fId;
  if (other && fWideTo >= 0) setWidth(true);  // turned by the wheel just now: into the channel it was turned for
  fTrack = t;
  fId = id;
  if (const std::string want = plan(); other || want != fMade) {
    fMade = want;
    build();
    if (other) { fRival = -1; fP->clashCheck(); }
  }
  values();
  invalidate();
}

// ---- a split pan in the dial's place, with its name under it like the dials
SplitPan::Sides SplitPanBox::sides() const {
  song::Song* S = fP->song();
  return S && fTrack < (int)S->tracks.size() ? fP->screen()->sidesNow(S->tracks[(size_t)fTrack]) : SplitPan::Sides{};
}
SkRect SplitPanBox::box() const { return SkRect::MakeXYWH(3, 8, bounds().width() - 6, 18); }
void SplitPanBox::paint(SkCanvas* c, const Ctx& x) {
  hdrWell(c, x.th, box());
  SplitPan::draw(c, x, box(), fSeen = sides(), fHand.held(fTrack));
  drawTxt(c, x, "Pan", bounds().centerX(), 42, 11, labC(), bounds().width(), true);
  drawTxt(c, x, panNumber(fSeen.l) + "  " + panNumber(fSeen.r), bounds().centerX(), 55, 11, inkC(), bounds().width(), true);
}
void SplitPanBox::follow() {
  const SplitPan::Sides s = sides();
  if (std::fabs(s.l - fSeen.l) > .005 || std::fabs(s.r - fSeen.r) > .005) invalidate();
}
bool SplitPanBox::pointer(const PointerEvent& e, SkPoint p) {
  MixerPanel* P = fP;
  song::Song* S = P->song();
  if (!S || fTrack >= (int)S->tracks.size()) return false;
  if (e.kind == PointerEvent::Down && e.button == 1) {
    const SkRect w = winRect();
    P->screen()->panMenu(fTrack, {w.left() + p.x() * winScale(), w.top() + p.y() * winScale()});
    return true;
  }
  const bool down = e.kind == PointerEvent::Down && e.button == 0;
  if (!down && !fHand.held()) return false;
  P->holdStrips = true;  // a lane may start or go off: that reports a changed song
  if (down) fHand.down(P->screen(), fTrack, box(), p, e);
  else fHand.drag(e, p);
  P->holdStrips = false;
  invalidate();
  if (e.kind == PointerEvent::Up) P->noteStep();
  return true;
}

Dial* FocusPane::wire(const song::Knob& k, SkColor col, const std::string& name) {
  Dial* d = add<Dial>(name, Dial::kStd);
  const std::string pid = k.pid;
  d->color = col;
  if (k.def) {
    d->defaultValue = (float)k.def->toNorm(k.def->def);
    d->bipolar = k.def->lo < 0 && k.def->hi > 0;
    if (k.def->count && k.def->hi - k.def->lo < 128) d->steps = (int)std::lround(k.def->hi - k.def->lo) + 1;
    d->dryWet = isMix(k.def->label);
  } else if (k.kind == song::Knob::Pan) {
    d->defaultValue = 0.5f;
    d->bipolar = true;
    d->setSides("L", "R");
  } else d->defaultValue = 0;
  d->format = [k](float n) { return k.text(n); };
  d->tip = k.device.empty() ? k.label : k.name();
  ArrangeScreen* A = fP->screen();
  MixerPanel* P = fP;
  const bool pan = k.kind == song::Knob::Pan;  // the other selected channels go along (arrange/many_tracks.cpp)
  d->onPress = [this, A, pid, pan] { A->noteKnob(pid); if (pan) A->withStart(fTrack, "pan", A->knobNow(pid)); A->holdKnob(pid, true); };
  d->onChange = [this, A, P, pid, pan](float n) {
    if (fSyncing) return;
    P->holdStrips = true;  // a lane may start or go off: that reports a changed song
    A->turnKnob(pid, n);
    if (pan) A->withMove(n);
    P->holdStrips = false;
  };
  d->onRelease = [this, A, P, pid, pan] {
    P->holdStrips = true;
    A->holdKnob(pid, false);
    if (pan) A->withEnd();
    P->holdStrips = false;
    P->noteStep();
    if (fLate) wakeAt(now());
  };
  d->refresh();
  return d;
}

void FocusPane::build() {
  ++builds;
  clearChildren();
  fPicView = nullptr;
  fHist = nullptr;
  fFx.clear();
  fSends.clear();
  fPan = {};
  fSplit = nullptr;
  fWide = nullptr;
  fEqPic = nullptr;
  fFxOf = fm::Value();
  fHot = {};
  fDragFx = -1;
  fDragging = false;
  song::Song* S = fP->song();
  if (!S || fTrack < -1) return;
  placePicture(true);
  const bool mast = fTrack < 0;
  const std::vector<song::Fx>& fx = mast ? S->masterFx : S->tracks[(size_t)fTrack].fx;
  const std::string pre = "f:" + fId + ":";
  const fm::Value T = mast ? song::knobTracks(S->shown(), pre + "x:y") : S->shown().get("tracks");
  const std::vector<song::Knob> knobs = song::knobsOf(T, mast ? (int)T.size() - 1 : fTrack);
  for (const song::Fx& f : fx) {
    Fx e;
    e.id = f.id;
    e.type = f.type;
    const std::string mine = pre + f.id + ":";
    for (const song::Knob& k : knobs)
      if (k.kind == song::Knob::Fx && k.pid.compare(0, mine.size(), mine) == 0 && e.knobs.size() < kMost) e.knobs.push_back({wire(k, 0, k.label), k, dialRoom(k)});
    if (song::signOf(f.type) != song::Sign::None) {
      e.sign = add<MeterView>(MeterView::Sign, 10, 2);
      e.sign->mixer = true;
      e.sign->setColumn(signColor(song::signOf(f.type)), 0);
    }
    fFx.push_back(std::move(e));
  }
  if (!mast) {
    for (const song::Knob& k : knobs) {
      if (k.kind == song::Knob::Pan && k.key == "pan") {
        fPan = {wire(k, 0, "Pan"), k};
        fPan.d->onMenu = [this](SkPoint at) { fP->screen()->panMenu(fTrack, at); };
        if (S->tracks[(size_t)fTrack].split) fSplit = add<SplitPanBox>(fP, fTrack);  // it stands where the dial would
      }
      if (k.kind != song::Knob::Send) continue;
      const int r = S->trackIndex(k.key);
      fSends.push_back({wire(k, r >= 0 ? shownCol(S->tracks[(size_t)r].color) : 0, r >= 0 ? S->tracks[(size_t)r].name : k.label), k});
      Dial* d = fSends.back().d;
      const std::string ret = k.key;
      d->format = [this, ret](float n) {
        song::Song* S = fP->song();
        const bool pre = S && fTrack >= 0 && fTrack < (int)S->tracks.size() && sendPre(S->tracks[(size_t)fTrack], ret);
        return n < 0.005f ? std::string("off") : std::to_string((int)std::lround(n * 100)) + (pre ? "% pre" : "%");
      };
      d->onMenu = [this, ret](SkPoint at) { fP->sendMenu(fTrack, ret, at); };
      d->tip = "Send to " + k.label + ". Right-click: before or after the fader, remove";
    }
    fWide = add<Dial>("Width", Dial::kStd);
    fWide->bipolar = true;
    fWide->defaultValue = 0.5f;
    fWide->format = [](float n) { return std::to_string((int)std::lround(n * 200)) + "%"; };
    fWide->tip = "Stereo width of the channel: 0% is mono, 100% leaves it as it is. Heard when you let go";
    // the width is part of the channel's scene in the engine, so it goes into the song when the turn is over
    fWide->onChange = [this](float n) {
      if (fSyncing) return;
      fWideTo = n;
      if (!fWide->held()) { fWideAt = now() + 0.3; wakeAt(fWideAt); }  // the wheel or a double-click
    };
    fWide->onRelease = [this] { fWideAt = 0; wakeAt(now()); };
    fWide->refresh();
  }
  layout();
  looks(true);
}

void FocusPane::setWidth(bool) {
  song::Song* S = fP->song();
  const double v = std::round(std::exchange(fWideTo, -1.f) * 200);
  const int t = S && !fId.empty() ? S->trackIndex(fId) : -1;
  if (t < 0 || v < 0) return;
  const fm::Value w = S->trackValue(t).get("width");
  if ((w.isNum() ? w.num() : 100) == v) return;
  S->label("Track width");
  S->setMixValue(t, "width", fm::Value::num(v));
  fP->commit(true);
}

void FocusPane::wake(double t) {
  if (fWideTo >= 0 && !(fWide && fWide->held())) {
    if (t >= fWideAt - 0.01) setWidth(true);
    else wakeAt(fWideAt);
  }
  if (fLate && !held()) sync();
}

// the values as the song has them (a dial in the hand keeps its own)
void FocusPane::values() {
  song::Song* S = fP->song();
  if (!S || fTrack < -1 || fMade.empty()) return;
  const ArrangeScreen* A = fP->screen();
  fSyncing = true;
  const std::vector<song::Fx>& fx = fTrack < 0 ? S->masterFx : S->tracks[(size_t)std::min<int>(fTrack, (int)S->tracks.size() - 1)].fx;
  auto take = [&](Knob& k) {
    if (!k.d || k.d->held()) return;
    const double n = A->knobNow(k.k.pid);
    if (n >= 0 && std::fabs(n - k.d->value()) > 1e-5) k.d->setValue((float)n);
  };
  for (size_t i = 0; i < fFx.size() && i < fx.size(); ++i)
    for (Knob& k : fFx[i].knobs) {
      take(k);
      if (const SkColor c = fx[i].on ? 0 : mutInk(); k.d->color != c) { k.d->color = c; k.d->invalidate(); }  // an effect that is off: grey dials
    }
  for (Knob& k : fSends) { take(k); if (k.d) k.d->refresh(); }  // (before or after the fader may have changed)
  take(fPan);
  if (fSplit) fSplit->invalidate();
  if (fWide && fTrack >= 0 && fWideTo < 0 && !fWide->held()) {
    const fm::Value w = S->trackValue(fTrack).get("width");
    fWide->setValue((float)std::clamp((w.isNum() ? w.num() : 100) / 200, 0.0, 1.0));
  }
  fSyncing = false;
  looks(true);
  // the bands of its Pro EQs, for the EQ curve and the small curves of those that react
  const fm::Value now = fTrack < 0 ? S->value().get("mfx") : S->trackValue(fTrack).get("fx");
  if (now.sameNode(fFxOf)) return;
  fFxOf = now;
  fEqPic = nullptr;
  fm::Value T = fTrack < 0 ? fm::Value() : S->trackValue(fTrack);
  if (fTrack < 0) { const fm::Value all = dev::tracksAndMaster(S->shown()); T = all.at(all.size() - 1); }
  for (const dev::DeviceState& d : dev::devicesOfTrack(T))
    for (Fx& f : fFx) if (f.id == d.id && d.type == "eq") { f.bands = d.bands; f.moves.resize(d.bands.size(), 0); }
  if (fEqOn) invalidate(fPic);
}

// Lanes and modulators: all dials after a change, only those that have one while the song plays. A modulated dial goes on
// moving while the song stands (Ilja, 22 Dec 2026), as in the devices: then the panel asks for frames itself (tick), 30
// times a second and only while such a dial shows.
void FocusPane::looks(bool all) {
  ArrangeScreen* A = fP->screen();
  fMoving = false;
  auto one = [&](Knob& k) {
    if (!k.d || k.d->hidden() || (!all && !k.d->look().lane && !k.d->look().mod)) return;
    k.d->setLook(lookOf(A->knobLook(k.k.pid)));
    fMoving = fMoving || (k.d->look().mod && (k.d->look().live || k.d->look().shown));
  };
  for (Fx& f : fFx) for (Knob& k : f.knobs) one(k);
  for (Knob& k : fSends) one(k);
  one(fPan);
  if (fSplit && !fSplit->hidden()) fSplit->follow();
  if (fMoving) animate();
}

void FocusPane::stopped() {
  if (std::exchange(fPlayed, false)) looks(true);  // the lanes' values where the song stands now
}

bool FocusPane::tick(double t) {
  if (hidden() || !fMoving) return false;
  if (fP->screen()->playing()) return true;  // the meter lines do it (meter)
  if (t >= fLookT && t - fLookT < 1 / 31.0) return true;
  fLookT = t;
  looks(false);
  return fMoving;
}

// ============================================================================================ where the parts are

void FocusPane::layout() {
  fPic = fAdd = fNote = fAddRet = SkRect::MakeEmpty();
  fPick.clear();
  fFxAt = fSendAt = fPlaceAt = fNoteAt = {0, 0};
  fFxShown = fSendShown = 0;
  song::Song* S = fP->song();
  if (!S || fTrack < -1 || fW < 40 || fH < 40) return;
  const bool mast = fTrack < 0;
  const float L = kPad, R = fW - kPad, B = fH - kPad, avail = R - L;
  // three columns: the picture, the effects, the sends with the place and the note. The last two share one in a narrow
  // panel, and a very narrow one has only the picture
  const bool three = !mast && avail >= 470, two = !three && avail >= 300;
  float c1 = avail, c2 = 0, c3 = 0;
  if (three) {
    const float in = avail - 2 * kGap;
    c2 = std::clamp(std::floor(in * 0.325f), 3 * kDialW, 330.f);
    c3 = std::clamp(std::floor(in * 0.26f), 2 * kSendW, 240.f);
    c1 = in - c2 - c3;
  } else if (two) {
    c2 = std::clamp(std::floor((avail - kGap) * 0.44f), 2 * kSendW, 330.f);
    c1 = avail - kGap - c2;
  }
  // ---- the picture and, under it, the nine to choose from (a low Mixer leaves the picker out)
  const float picker = 3 * kPickH + 2 * kPickGap;
  const bool picks = B - kTop - picker - 8 >= 60 && c1 >= 150;
  const float picB = picks ? B - picker - 8 : B;
  if (picB - kTop >= 20) fPic = SkRect::MakeLTRB(L, kTop, L + c1, picB);
  if (picks)
    for (int i = 0; i < 9; ++i) {
      const float w = (c1 - 2 * kPickGap) / 3, x = L + (i % 3) * (w + kPickGap), y = picB + 8 + (i / 3) * (kPickH + kPickGap);
      fPick.push_back(SkRect::MakeXYWH(x, y, w, kPickH));
    }
  placePicture(false);

  auto put = [&](Dial* d, float x, float y, float w) {
    d->setHidden(false);
    placeAt(d, SkRect::MakeXYWH(x, y, w, kDialH - 2));
  };
  auto hide = [](Dial* d) { if (d && !d->hidden()) d->setHidden(true); };
  // ---- the third column (in two columns: the lower part of the second)
  float sideTop = kTop, fxBottom = B;
  const float sx = three ? L + c1 + kGap + c2 + kGap : L + c1 + kGap, sw = three ? c3 : c2;
  fSideW = sw;
  const int nSends = (int)fSends.size();
  const bool isReturn = !mast && S->tracks[(size_t)std::min<int>(fTrack, (int)S->tracks.size() - 1)].kind == "return";
  const int cols = std::max(1, (int)(sw / kSendW));  // room for a return's name and for a pan's needle
  const float cell = sw / (float)cols;
  bool place = !mast && (three || two), note = place;
  int rows = place && nSends ? (nSends + cols - 1) / cols : 0;
  auto sideH = [&] { return (isReturn || !place ? 0 : kLabelH + (rows ? rows * kDialH : 16) + 8) + (place ? kLabelH + kDialH + 8 : 0) + (note ? kLabelH + 30 : 0); };
  const float sideRoom = three ? B - kTop : (B - kTop) * 0.55f;
  while (sideH() > sideRoom) {
    if (rows > 1) --rows;
    else if (note) note = false;
    else if (rows > 0) rows = 0;
    else if (place) place = false;
    else break;
  }
  if (two && !mast) { sideTop = B - sideH(); fxBottom = sideTop - 8; }
  float y = sideTop;
  if (place && !isReturn) {
    fSendAt = {sx, y + 9};
    fAddRet = SkRect::MakeLTRB(sx + sw - 54, y - 3, sx + sw, y + 13);
    y += kLabelH;
    fSendShown = std::min(nSends, rows * cols);
    for (int i = 0; i < fSendShown; ++i) put(fSends[(size_t)i].d, sx + (i % cols) * cell, y + (i / cols) * kDialH, cell);
    y += (rows ? rows * kDialH : 16) + 8;
  }
  for (int i = fSendShown; i < nSends; ++i) hide(fSends[(size_t)i].d);
  if (place) {
    fPlaceAt = {sx, y + 9};
    y += kLabelH;
    const float w = cell;
    if (fPan.d) { fPan.d->setStyle(sw >= 105 ? Dial::Auto : Dial::Cap); put(fPan.d, sx, y, w); }
    if (fSplit) {
      hide(fPan.d);
      fSplit->setHidden(false);
      placeAt(fSplit, SkRect::MakeXYWH(sx, y, w, kDialH - 2));
    }
    if (fWide) put(fWide, sx + w, y, w);
    y += kDialH + 8;
  } else { hide(fPan.d); hide(fWide); if (fSplit) fSplit->setHidden(true); }
  if (note) {
    fNoteAt = {sx, y + 9};
    fNote = SkRect::MakeLTRB(sx, y + kLabelH - 4, sx + sw, std::min(B, y + kLabelH + 62));
  }
  // ---- the effects: every one with its name; as many as fit show their dials, the one clicked last first
  const bool fxCol = three || two;
  const float fx = L + c1 + kGap;
  fFxW = c2;
  const int n = (int)fFx.size();
  std::vector<char> open((size_t)n, 0);
  if (fxCol && fxBottom - kTop >= kLabelH + kHeadStep) {
    fFxAt = {fx, kTop + 9};
    float room = fxBottom - kTop - kLabelH - kHeadStep;  // the row "+ effect" is always there
    fFxShown = std::min(n, (int)(room / kHeadStep));
    room -= fFxShown * kHeadStep;
    auto openOne = [&](int i) { if (!open[(size_t)i] && !fFx[(size_t)i].knobs.empty() && room >= kDialH + 4) { open[(size_t)i] = 1; room -= kDialH + 4; } };
    for (int i = 0; i < fFxShown; ++i) if (fFx[(size_t)i].id == fOpenFx) openOne(i);
    for (int i = 0; i < fFxShown; ++i) openOne(i);
    y = kTop + kLabelH;
    for (int i = 0; i < fFxShown; ++i) {
      Fx& f = fFx[(size_t)i];
      f.head = SkRect::MakeXYWH(fx, y, c2, kHeadH);
      y += kHeadStep;
      int shown = 0;
      if (open[(size_t)i]) {
        // a mix dial is a needle where its two names have room beside the others
        const int least = std::min(3, (int)f.knobs.size());
        float need = 0;
        for (int k = 0; k < least; ++k) need += f.knobs[(size_t)k].d->dryWet ? Dial::room(Dial::Needle, Dial::kStd) : f.knobs[(size_t)k].w;
        const bool needles = need <= c2;
        float left = c2;
        std::vector<float> wide;
        for (Knob& k : f.knobs) {
          const bool needle = needles && k.d->dryWet;
          const float w = needle ? Dial::room(Dial::Needle, Dial::kStd) : k.w;
          if (w > left + 0.5f) break;
          k.d->setStyle(k.d->dryWet && !needles ? Dial::Cap : Dial::Auto);
          wide.push_back(w);
          left -= w;
          ++shown;
        }
        const float more = std::min(14.f, left / (float)std::max(1, shown));  // the rest of the row, shared
        float x = fx;
        for (int k = 0; k < shown; ++k) { put(f.knobs[(size_t)k].d, x, y, wide[(size_t)k] + more); x += wide[(size_t)k] + more; }
        y += kDialH + 4;
      }
      for (size_t k = (size_t)shown; k < f.knobs.size(); ++k) hide(f.knobs[k].d);
    }
    fAdd = SkRect::MakeXYWH(fx, y, c2, kHeadH);
  }
  ArrangeScreen* A = fP->screen();
  for (int i = 0; i < n; ++i) {
    Fx& f = fFx[(size_t)i];
    if (i >= fFxShown) { f.head = SkRect::MakeEmpty(); for (Knob& k : f.knobs) hide(k.d); }
    if (!f.sign) continue;
    const bool on = !f.head.isEmpty() && fP->opts.signs && A->signed_(f.id);
    f.sign->setHidden(!on);
    if (on) {
      f.sign->setColumn(signColor(A->signKind(f.id)), 0);
      placeAt(f.sign, SkRect::MakeLTRB(f.head.left() + 4, f.head.bottom() - 2, f.head.right() - 4, f.head.bottom()));
    }
    else f.sign->setLevel(0);
  }
  looks(true);
  signsIn();
  relayout();
  invalidate();
}

// ============================================================================================ the picture

int FocusPane::picture() const {
  song::Song* S = fP->song();
  if (!S || fTrack < -1 || fTrack >= (int)S->tracks.size()) return MixerOpts::kWave;
  const int own = MixerPanel::picOf(fTrack < 0 ? S->masterMxv : S->tracks[(size_t)fTrack].mxv);
  return own >= 0 ? own : MixerOpts::picLive(fP->opts.pic);
}

// The picker chooses for the whole Mixer, so the picture stays while one goes from channel to channel; a channel with a
// picture of its own (right-click) changes that one.
void FocusPane::pick(int pic) {
  song::Song* S = fP->song();
  if (!S || fTrack < -1) return;
  const bool own = MixerPanel::picOf(fTrack < 0 ? S->masterMxv : S->tracks[(size_t)fTrack].mxv) >= 0;
  if (own) { fP->choosePicture(fTrack, pic); return; }
  fP->opts.pic = pic;
  fP->optsChanged();
}

void FocusPane::placePicture(bool fresh) {
  if (fresh) {  // another channel: nothing of the last one stays in the picture
    fHist = add<HistoryView>(HistoryView::Wave, 60, 30);
    fHist->mixer = true;
    fPicView = add<PicView>();
    fHitAvg = 0;
    fHitGap = 0;
  }
  if (!fPicView || !fHist) return;
  using P = PicView;
  const MixerOpts& o = fP->opts;
  song::Song* S = fP->song();
  const int pic = picture();
  const SkColor tint = fTrack < 0 || !S ? 0xffcfd3db : shownCol(S->tracks[(size_t)std::min<int>(fTrack, (int)S->tracks.size() - 1)].color);
  const bool scrolls = pic == MixerOpts::kWave || pic == MixerOpts::kSgram, eq = pic == MixerOpts::kEq;
  if (eq != fEqOn) invalidate(fPic);
  fEqOn = eq;
  fEqPic = nullptr;
  fHist->setHidden(!scrolls || fPic.isEmpty());
  fPicView->setHidden(scrolls || eq || fPic.isEmpty());
  if (!fHist->hidden()) {
    fHist->setKind(pic == MixerOpts::kWave ? HistoryView::Wave : HistoryView::Spectrum);
    fHist->setColors(o.picCol[pic] == PicScheme::Default ? PicScheme::Track : o.picCol[pic], tint, o.waveStyle);
    fHist->setMarks(o.waveHits, o.waveClip, o.waveCentre);
    placeAt(fHist, fPic.makeInset(2, 2));
  }
  if (!fPicView->hidden()) {
    P::Look l;
    l.track = tint;
    l.ground = pageC(kWell);
    l.scope = std::clamp(o.scope, 0, P::kScopes - 1);
    l.colors = o.picCol[pic];
    l.grid = o.stGrid;
    l.trail = o.stTrail;
    l.phase = o.stPhase;
    fPicView->set(pic == MixerOpts::kStereo ? P::Stereo : pic == MixerOpts::kSpec ? P::Spectrum : pic == MixerOpts::kTone ? P::Tone
                  : pic == MixerOpts::kClash ? P::Clash : pic == MixerOpts::kPunch ? P::Punch : P::Ride, l);
    placeAt(fPicView, fPic.makeInset(2, 2));
  }
  if (pic != MixerOpts::kClash) fPicView->setRival({});
}

void FocusPane::drawEq(SkCanvas* c, const Ctx& x) {
  if (!fEqPic) {
    ++eqDrawn;
    song::Song* S = fP->song();
    const std::vector<song::Fx>& fx = fTrack < 0 ? S->masterFx : S->tracks[(size_t)fTrack].fx;
    const SkColor tint = fTrack < 0 ? 0xffcfd3db : shownCol(S->tracks[(size_t)fTrack].color);
    std::vector<dev::Band> bands;  // every Pro EQ that is on, one after the other, its reacting bands where they are now
    for (size_t i = 0; i < fFx.size() && i < fx.size(); ++i) {
      if (!fx[i].on) continue;
      for (size_t b = 0; b < fFx[i].bands.size(); ++b) {
        if (!fFx[i].bands[b].on) continue;
        bands.push_back(fFx[i].bands[b]);
        bands.back().g += fFx[i].moves[b];
      }
    }
    SkPictureRecorder rec;
    dev::drawEqCurve(rec.beginRecording(fPic), fPic.makeInset(2, 2), bands, mix(tint, pageC(SK_ColorWHITE), 0.8f), x.th);
    fEqPic = rec.finishRecordingAsPicture();
  }
  c->drawPicture(fEqPic);
}

void FocusPane::setRival(const PicView::Rival& r, int fights) {
  if (fPicView) fPicView->setRival(r);
  if (fights == fRival) return;
  fRival = fights;
  if (!fPic.isEmpty()) invalidate(SkRect::MakeLTRB(fPic.left(), fPic.top(), fPic.right(), std::min(fPic.bottom(), fPic.top() + 22)));
}

void FocusPane::meter(int track, const song::Meter& m) {
  if (track != fTrack || hidden()) return;
  if (fHist && !fHist->hidden()) {
    auto mark = [this](float l, float r) -> uint8_t {  // an onset, and the sides that reached 0 dB (as on a channel)
      const float p = std::max(l, r);
      uint8_t k = (l >= .995f ? HistoryView::kClipL : 0) | (r >= .995f ? HistoryView::kClipR : 0);
      fHitAvg = fHitAvg * .88f + p * .12f;
      if (++fHitGap >= 3 && p > .04f && p > fHitAvg * 1.55f + .01f) { k |= HistoryView::kHit; fHitGap = 0; }
      return k;
    };
    if (m.cols.empty()) fHist->push(m.l, m.r, m.scope, mark(m.l, m.r));
    else for (const song::Meter::Col& c : m.cols) fHist->push(c.l, c.r, c.scope, mark(c.l, c.r));
  }
  if (fPicView && !fPicView->hidden()) fPicView->push(m.l, m.r, m.rms, m.scope);
  if (const double t = now(); fP->screen()->playing() && (fLookT < 0 || t < fLookT || t - fLookT >= 1 / 31.0)) { fLookT = t; fPlayed = true; looks(false); }
}

void FocusPane::signsIn() {
  if (hidden()) return;
  ArrangeScreen* A = fP->screen();
  for (Fx& f : fFx) {
    if (!f.sign || f.sign->hidden()) continue;
    f.sign->setLevel(A->sign(f.id));
    if (f.type != "eq") continue;
    const std::vector<float>* m = A->eqMoves(f.id);
    bool moved = false;
    for (size_t b = 0; b < f.moves.size(); ++b) {
      const float v = m && b < m->size() ? std::round((*m)[b] * 2) / 2 : 0;
      if (v != f.moves[b]) { f.moves[b] = v; moved = true; }
    }
    if (!moved) continue;
    invalidate(f.head);
    if (fEqOn) { fEqPic = nullptr; invalidate(fPic); }
  }
}

// ============================================================================================ drawing

void FocusPane::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  song::Song* S = fP->song();
  const SkRect b = bounds();
  c->drawRect(b, fillP(pageC(kSlate)));
  c->drawRRect(SkRRect::MakeRectXY(b, corner(8, kBoxR), corner(8, kBoxR)), fillP(pageC(kPaneBg)));
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(.5f, .5f), corner(7.5f, kBoxR), corner(7.5f, kBoxR)), strokeP(pageC(kSlateLine)));
  if (!S || fTrack < -1 || fTrack >= (int)S->tracks.size()) return;
  const song::Track* t = fTrack < 0 ? nullptr : &S->tracks[(size_t)fTrack];
  const SkColor col = t ? shownCol(t->color) : pageC(kMasterKey), lab = labC(), mut = mutInk(), ink = inkC();
  const float rad = corner(4, kCtlR);
  auto hotAt = [&](What w, int i = -1) { return fHot == Hit{w, i}; };
  // a redraw of the picture (it moves with the levels) reaches nothing else here
  const SkRect clip = c->getLocalClipBounds();
  const bool picOnly = !fPic.isEmpty() && fPic.contains(clip);
  if (!fPic.isEmpty() && !c->quickReject(fPic)) {
    c->drawRRect(SkRRect::MakeRectXY(fPic, rad, rad), fillP(pageC(kWell)));
    c->drawRRect(SkRRect::MakeRectXY(fPic.makeInset(.5f, .5f), corner(3.5f, kCtlR), corner(3.5f, kCtlR)), strokeP(pageC(kWellLine)));
    if (fEqOn) drawEq(c, x);
  }
  if (picOnly) return;
  // ---- its number, its name and where it goes
  {
    float px = kPad;
    const float base = 27;
    if (t && fP->opts.number) {
      const std::string num = std::to_string(fTrack + 1);
      drawTxt(c, x, num, px, base, 13, col, 60, false, true, true);
      px += txtW(x, num, 13, true, true) + 8;
    }
    std::string to = "the final mix";
    if (t) {
      int ti = -1;
      if (!t->out.empty() && t->out != "master") ti = S->trackIndex(t->out);
      else if (t->out.empty() && !t->grp.empty()) ti = S->trackIndex(t->grp);
      to = "to " + (ti >= 0 ? S->tracks[(size_t)ti].name : std::string("Master"));
      if (t->kind == "group") {
        int n = 0;
        for (const song::Track& k : S->tracks) n += k.grp == t->id;
        to = "Group of " + std::to_string(n) + "  \xC2\xB7  " + to;
      }
    }
    const std::string name = t ? t->name : "Master";
    const float right = b.right() - kPad, tw = std::min(txtW(x, to, 11), std::max(40.f, (right - px) * 0.5f));
    const float nw = std::min(txtW(x, name, 17, true), std::max(20.f, right - px - tw - 24));
    drawTxt(c, x, name, px, base, 17, ink, nw + 0.5f, false, false, true);
    px += nw + 10;
    fOutR = t && right - px >= 30 ? SkRect::MakeLTRB(px - 4, base - 14, std::min(right, px + tw + 16), base + 5) : SkRect::MakeEmpty();
    if (hotAt(Out)) c->drawRRect(SkRRect::MakeRectXY(fOutR, rad, rad), fillP(pageC(kRow)));
    if (right - px >= 30) {
      drawTxt(c, x, to, px, base - 0.5f, 11, hotAt(Out) ? ink : lab, tw + 0.5f);
      if (t) tri(c, px + tw + 8, base - 4, 2.6f, true, mut);
    }
  }
  auto head = [&](SkPoint at, const char* s) { if (at.x() > 0) drawTxt(c, x, s, at.x(), at.y(), 11, lab, 200, false, false, true); };
  // ---- the nine pictures: the one that shows is filled
  static constexpr int kN = 9;
  const int pic = picture();
  for (int i = 0; i < kN && i < (int)fPick.size(); ++i) {
    const SkRect r = fPick[(size_t)i];
    if (c->quickReject(r)) continue;
    const bool on = MixerOpts::kPicOrder[i] == pic;
    c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fillP(on ? th.accentFill : hotAt(Pick, i) ? mix(pageC(kRow), lab, 0.86f) : pageC(kRow)));
    drawTxt(c, x, MixerPanel::picName(MixerOpts::kPicOrder[i]), r.centerX(), r.centerY() + 3.6f, 10, on ? th.onAccent : lab, r.width() - 4, true, false, on);
  }
  // ---- the effects
  if (fFxAt.x() > 0) {
    head(fFxAt, "Effects");
    const std::vector<song::Fx>& fx = t ? t->fx : S->masterFx;
    if (fFxShown < (int)fFx.size()) {
      const std::string more = "+" + std::to_string((int)fFx.size() - fFxShown) + " more";
      drawTxt(c, x, more, fFxAt.x() + fFxW - txtW(x, more, 10), fFxAt.y(), 10, lab);
    }
    for (int i = 0; i < fFxShown && i < (int)fx.size(); ++i) {
      const Fx& e = fFx[(size_t)i];
      const SkRect h = e.head;
      if (c->quickReject(h)) continue;
      const bool on = fx[(size_t)i].on;
      if (hotAt(FxHead, i) || (fDragging && fDragFx == i)) c->drawRRect(SkRRect::MakeRectXY(h, rad, rad), fillP(pageC(kRow)));
      c->drawCircle(h.left() + 6, h.centerY(), hotAt(FxDot, i) ? 3.4f : 2.4f, fillP(on ? th.ok : th.dis));
      const FxInfo* info = fxInfo(e.type);
      drawTxt(c, x, info ? std::string(info->name) : fxShortName(e.type), h.left() + 14, h.centerY() + 4, 11.5f, on ? ink : lab, h.width() - 14 - 26, false, false, true);
      const SkRect g = SkRect::MakeXYWH(h.right() - 21, h.centerY() - 4.5f, 17, 9);
      if (e.sign && !e.sign->hidden() && e.type == "eq") drawBands(c, g, e.bands, e.moves, on);  // a Pro EQ whose bands react: its real curve
      else MixerStrip::glyph(c, e.type, g, withAlpha(mut, on ? 1.f : 0.5f));
    }
    if (!fAdd.isEmpty()) drawTxt(c, x, fFx.empty() ? "No effects yet  \xC2\xB7  + effect" : "+ effect", fAdd.left() + 4, fAdd.centerY() + 3.8f, 10.5f, hotAt(AddFx) ? ink : lab, fAdd.width() - 6);
    if (fDragging && fGap >= 0 && fFxShown > 0) {  // where the effect in the hand lands
      const float gy = fGap < fFxShown ? fFx[(size_t)fGap].head.top() - 2 : fAdd.top() - 2;
      c->drawRect(SkRect::MakeLTRB(fFxAt.x(), gy - 1, fFxAt.x() + fFxW, gy + 1), fillP(th.accent));
    }
  }
  // ---- its sends, its place, its note
  if (fSendAt.x() > 0) {
    std::string s = "Sends";
    if (fSendShown < (int)fSends.size()) s += "  " + std::to_string(fSendShown) + " of " + std::to_string(fSends.size());
    head(fSendAt, s.c_str());
    const std::string add = "+ return";
    drawTxt(c, x, add, fAddRet.right() - txtW(x, add, 10), fSendAt.y(), 10, hotAt(AddReturn) ? ink : lab);
    if (fSends.empty()) drawTxt(c, x, "No returns yet", fSendAt.x(), fSendAt.y() + 17, 10.5f, lab, fSideW);
  }
  head(fPlaceAt, "Place");
  if (fNoteAt.x() > 0 && t) {
    head(fNoteAt, "Note");
    if (hotAt(Note)) c->drawRRect(SkRRect::MakeRectXY(fNote.makeOutset(4, 0), rad, rad), fillP(pageC(kRow)));
    if (t->note.empty()) drawTxt(c, x, "+ note", fNote.left(), fNote.top() + 13, 10.5f, hotAt(Note) ? ink : lab, fNote.width());
    else {
      float ny = fNote.top() + 13;
      for (const std::string& l : wrapped(x, t->note, 11, fNote.width(), std::max(1, (int)(fNote.height() / 15)))) { drawTxt(c, x, l, fNote.left(), ny, 11, ink, fNote.width()); ny += 15; }
    }
  }
}

void FocusPane::paintOver(SkCanvas* c, const Ctx& x) {
  // a Clash mark: the channel that fights this one for the same part of the sound (the Clash picture says it itself)
  if (fRival >= 0 && fP->opts.clashMarks && !fPic.isEmpty() && picture() != MixerOpts::kClash) {
    const std::string s = "fights " + fP->rivalName(fRival);
    const float w = txtW(x, s, 11, true) + 10;
    const SkRect r = SkRect::MakeXYWH(fPic.right() - w - 4, fPic.top() + 4, w, 15);
    c->drawRect(r, fillP(0xe60b0c10));
    drawTxt(c, x, s, r.centerX(), r.bottom() - 3.6f, 11, 0xffff4b6a, w, true, false, true);
  }
  if (fP->refShown() && fTrack >= 0) c->drawRRect(SkRRect::MakeRectXY(bounds(), corner(8, kBoxR), corner(8, kBoxR)), fillP(withAlpha(pageC(kSlate), 0.6f)));  // the reference sounds in the mix's place
}

// ============================================================================================ its controls

FocusPane::Hit FocusPane::hit(SkPoint p) const {
  auto in = [&](const SkRect& r) { return !r.isEmpty() && r.contains(p.x(), p.y()); };
  if (in(fOutR)) return {Out, -1};
  for (int i = 0; i < (int)fPick.size(); ++i) if (in(fPick[(size_t)i])) return {Pick, i};
  if (in(fPic)) return {Pic, -1};
  for (int i = 0; i < (int)fFx.size(); ++i) if (in(fFx[(size_t)i].head)) return {p.x() < fFx[(size_t)i].head.left() + 12 ? FxDot : FxHead, i};
  if (in(fAdd)) return {AddFx, -1};
  if (in(fAddRet)) return {AddReturn, -1};
  if (in(fNote)) return {Note, -1};
  return {};
}

SkRect FocusPane::rectOf(const Hit& h) const {
  switch (h.what) {
    case Out: return fOutR;
    case Pick: return pickRect(h.i);
    case FxDot: case FxHead: return headRect(h.i);
    case AddFx: return fAdd;
    case AddReturn: return fAddRet;
    case Note: return fNote.makeOutset(5, 1);
    default: return SkRect::MakeEmpty();
  }
}

void FocusPane::hot(const Hit& h) {
  if (h == fHot) return;
  if (const SkRect r = rectOf(fHot); !r.isEmpty()) invalidate(r);
  fHot = h;
  if (const SkRect r = rectOf(fHot); !r.isEmpty()) invalidate(r);
}

void FocusPane::hoverChanged() { if (!hovered()) hot({}); }

Cursor FocusPane::cursorAt(SkPoint p, uint32_t) const {
  const What w = hit(p).what;
  return w == Nothing || w == Pic ? Cursor::None : Cursor::Point;
}

int FocusPane::gapAt(float y) const {
  for (int i = 0; i < fFxShown; ++i) {
    const float next = i + 1 < fFxShown ? fFx[(size_t)i + 1].head.top() : fAdd.top();
    if (y < (fFx[(size_t)i].head.top() + next) / 2) return i;
  }
  return fFxShown;
}

bool FocusPane::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fP->song();
  if (!S || fTrack < -1) return false;
  MixerPanel* P = fP;
  const int tr = fTrack;
  const SkRect w = winRect();
  const SkPoint at{w.left() + p.x() * winScale(), w.top() + p.y() * winScale()};
  if (e.kind == PointerEvent::Move && fDragFx < 0) { hot(hit(p)); return false; }
  if (e.kind == PointerEvent::Down) {
    const Hit h = hit(p);
    const std::vector<song::Fx>& fx = tr < 0 ? S->masterFx : S->tracks[(size_t)tr].fx;
    const bool onFx = (h.what == FxDot || h.what == FxHead) && h.i < (int)fx.size();
    auto under = [&](const SkRect& r) { return SkPoint{w.left() + r.left() * winScale(), w.top() + (r.bottom() + 3) * winScale()}; };
    if (e.button == 1) {
      if (onFx) P->effectMenu(tr, h.i, at);
      else if (h.what == Pic || h.what == Pick) P->openPictures(tr, at);
      else if (tr >= 0) P->screen()->trackMenu(tr, at);
      else return false;
      return true;
    }
    if (e.button != 0) return false;
    switch (h.what) {
      case Out: P->outputMenu(tr, under(fOutR)); return true;
      case Pick: pick(MixerOpts::kPicOrder[h.i]); return true;
      case Pic: return true;
      case FxDot:
        if (!onFx) return true;
        if ((e.mods & kAlt) && tr >= 0 && P->screen()->onFair) { P->screen()->onFair(tr, fx[(size_t)h.i].id); return true; }
        S->setFxOn(tr, h.i, !fx[(size_t)h.i].on);
        P->commit(true);
        return true;
      case FxHead:
        if (!onFx) return true;
        if (e.clicks >= 2 && tr >= 0 && P->goDevice) { P->goDevice(tr, fx[(size_t)h.i].id); return true; }
        fDragFx = h.i;
        fDragging = false;
        fDown = p;
        return true;
      case AddFx: P->openAddEffect(tr, at); return true;
      case AddReturn: if (tr >= 0) P->lastLayer = openMenu(*window(), P->newReturnItems(tr), at); return true;
      case Note: { const SkPoint q = under(fNote); P->editNote(tr, &q); return true; }
      default: return false;  // an empty place: it moves the Mixer
    }
  }
  if (fDragFx < 0) return false;
  if (e.kind == PointerEvent::Move) {
    if (!fDragging && std::hypot(p.x() - fDown.x(), p.y() - fDown.y()) > 5) fDragging = true;
    if (const int g = gapAt(p.y()); fDragging && g != fGap) { fGap = g; invalidate(SkRect::MakeLTRB(fFxAt.x() - 2, kTop, fFxAt.x() + fFxW + 2, fAdd.bottom())); }
    return true;
  }
  const int from = std::exchange(fDragFx, -1), gap = std::exchange(fGap, -1);
  const bool dragged = std::exchange(fDragging, false);
  invalidate();
  if (from >= (int)fFx.size()) return true;
  if (!dragged) {  // a click: this effect shows its dials, when there is no room for everyone's
    fOpenFx = fFx[(size_t)from].id;
    layout();
    return true;
  }
  const int to = gap > from ? gap - 1 : gap;
  if (gap >= 0 && to != from) {
    S->moveFx(tr, from, to);
    P->commit(true);
  }
  return true;
}

std::string FocusPane::hintAt(SkPoint p) const {
  switch (hit(p).what) {
    case Pic: return "Picture \xC2\xB7 Right-click: a picture of its own, colours and look";
    case Pick: return "Picture \xC2\xB7 Click: show it \xC2\xB7 Right-click: a picture of its own";
    case Out: return "Output \xC2\xB7 Click: where the sound goes";
    case FxDot: return "Effect \xC2\xB7 Click: on or off";
    case FxHead: return "Effect \xC2\xB7 Double-click: open it \xC2\xB7 Drag: move it \xC2\xB7 Right-click: menu";
    case Note: return "Note \xC2\xB7 Click: write one";
    default: return {};
  }
}

std::string FocusPane::helpAt(SkPoint p, SkRect* area) const {
  const Hit h = hit(p);
  if (h.what == Pic) { *area = fPic; return "Picture|The sound of this channel, large. Choose what it shows with the buttons under it."; }
  if (const SkRect r = rectOf(h); !r.isEmpty()) *area = r;
  switch (h.what) {
    case Pick: return std::string(MixerPanel::picName(MixerOpts::kPicOrder[h.i])) + "|" + MixerPanel::picTip(MixerOpts::kPicOrder[h.i]);
    case Out: return "Output|Where this channel's sound goes: the Master, a group or a return.";
    case FxDot: case FxHead: return "Effect|The dot switches it on and off. Double-click its name to open it, drag the name to move it.";
    case Note: return "Note|A note to yourself about this channel.";
    default: return "Focus|The selected channel, large. Click another channel at the left to show that one.";
  }
}

void FocusPane::knobSpots(std::vector<KnobSpot>& out) const {
  const SkRect w = winRect();
  auto one = [&](const Knob& k) {
    if (!k.d || k.d->hidden()) return;
    const float s = std::max(0.01f, winScale());
    const SkRect r = k.d->winRect().makeOffset(-w.left(), -w.top());
    out.push_back({k.k.pid, SkRect::MakeLTRB(r.left() / s, r.top() / s, r.right() / s, r.bottom() / s)});
  };
  for (const Fx& f : fFx) for (const Knob& k : f.knobs) one(k);
  for (const Knob& k : fSends) one(k);
  one(fPan);
}

Dial* FocusPane::dial(const std::string& pid) const {
  auto ok = [](Dial* d) { return d && !d->hidden() ? d : nullptr; };
  if (pid == "width") return ok(fWide);
  if (fPan.d && fPan.k.pid == pid) return ok(fPan.d);
  for (const Knob& k : fSends) if (k.k.pid == pid) return ok(k.d);
  for (const Fx& f : fFx) for (const Knob& k : f.knobs) if (k.k.pid == pid) return ok(k.d);
  return nullptr;
}
int FocusPane::dialsOf(int fx) const {
  int n = 0;
  if (fx >= 0 && fx < (int)fFx.size()) for (const Knob& k : fFx[(size_t)fx].knobs) n += k.d && !k.d->hidden();
  return n;
}
MeterView* FocusPane::signView(int fx) const {
  MeterView* m = fx >= 0 && fx < (int)fFx.size() ? fFx[(size_t)fx].sign : nullptr;
  return m && !m->hidden() ? m : nullptr;
}

// ============================================================================================ the Mixer's side of it

const char* MixerOpts::viewId(int v) { return v == kFocus ? "focus" : v == kStage ? "stage" : "console"; }
const char* MixerOpts::viewName(int v) { return v == kFocus ? "Focus" : v == kStage ? "Stage" : "Console"; }
int MixerOpts::viewOf(const std::string& id) {
  for (int v = 0; v < kViews; ++v) if (id == viewId(v)) return v;
  return kConsole;
}

void MixerPanel::setView(int v) {
  v = std::clamp(v, 0, MixerOpts::kViews - 1);
  if (v == view()) return;
  opts.view = v;
  opts.meters = false;  // the Level meters view stands over the views: choosing one leaves it
  if (!fOpenId.empty()) openSection(-1, kSecNone);
  if (v != MixerOpts::kStage) fStage->close();  // the test sound stops, a drag ends
  fShowTrack = stageView() ? -1 : pickedSound();
  optsChanged();
  fitWidth();
}

// The slim channels of the Focus view: the name, the level with its fader, the volume, M and S. The rest of a channel is
// in the panel, for the one that is selected.
void MixerPanel::slimOpts() {
  fSlim = opts;
  fSlim.fx = fSlim.sends = fSlim.out = fSlim.picture = fSlim.pan = fSlim.scale = fSlim.peak = fSlim.reduction = false;
  fSlim.notes = fSlim.signs = fSlim.groupBand = false;
  fSlim.fader = 7;  // Column
  fSlim.faderH = 0;
}

// The panel takes what the slim channels leave; with many channels it keeps its width and they scroll.
float MixerPanel::focusWidth() const {
  if (!focusView()) return 0;
  const float in = panelWidth() - 2 * kEdge - (fMaster && fPinned ? masterWidth() + 2 * kGapMaster : 0);
  const float row = rowWidth() + (fMaster && !fPinned ? masterWidth() + kGapMaster + kRowEnd : 0);
  const float least = std::max(120.f, std::min(FocusPane::kLeast, in - 3 * kSlimW - 22));
  return std::floor(std::max(least, in - row));
}

void MixerPanel::effectMenu(int track, int slot, SkPoint at) {
  if (MixerStrip* s = track < 0 ? fMaster : track < (int)fStrips.size() ? fStrips[(size_t)track] : nullptr) s->fxMenu(slot, at);
}
void MixerPanel::outputMenu(int track, SkPoint at) {
  if (std::vector<MenuItem> items = outputItems(track); !items.empty() && window()) lastLayer = openMenu(*window(), std::move(items), at);
}

void MixerPanel::sendMenu(int track, const std::string& ret, SkPoint at) {
  song::Song* S = song();
  if (!S || track < 0 || track >= (int)S->tracks.size() || !window()) return;
  const bool pre = sendPre(S->tracks[(size_t)track], ret);
  auto item = [&](const char* label, bool on, std::function<void()> run) { MenuItem m; m.label = label; m.check = true; m.checked = on; m.run = std::move(run); return m; };
  MenuItem x;
  x.label = "Remove send";
  x.danger = true;
  x.disabled = sendLevel(S->tracks[(size_t)track], ret) <= 0;
  x.run = [this, track, ret] { song()->removeSend(track, ret); commit(true); };
  lastLayer = openMenu(*window(), {item("Before the fader (pre)", pre, [this, track, ret] { song()->setSendPre(track, ret, true); commit(true); }),
                                   item("After the fader (post)", !pre, [this, track, ret] { song()->setSendPre(track, ret, false); commit(true); }), {"-"}, x}, at);
}

}  // namespace fn::ui
