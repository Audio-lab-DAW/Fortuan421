#include "arrange/bar_extras.h"

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <sstream>
#include <thread>

#include "yoga/Yoga.h"
#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/frame_bars.h"

namespace fn::ui {

const std::vector<ExtraKind>& extraKinds() {
  static const std::vector<ExtraKind> k = {
      {"gap", "Flexible gap", "Takes the free space: what follows moves to the right", 4},
      {"space", "Fixed space", "A little room between two buttons", 16},
      {"line", "Divider line", "A thin line between two buttons", 9},
      {"tod", "Time of day", "The clock of this computer", 52},
      {"prog", "Song progress", "How far the playhead is, in percent", 126},
      {"tap", "Tap tempo", "Click in time with the music", 40},
      {"sel", "Loop length", "The loop's length in bars", 86},
      {"work", "Work timer", "How long you worked on this song. It pauses after a minute without input. Double-click: also how long it was open", 92},
      {"sect", "Section", "The section at the playhead, and the next one", 104},
      {"nav", "Previous and next section", "Two buttons that jump from section to section", 52},
      {"midi", "MIDI light", "Lights up when a note comes in, and names it", 50},
      {"clip", "Clip counter", "How often the master went over 0 dB. Click: back to 0", 52}};
  return k;
}
const ExtraKind* extraKind(const std::string& id) {
  for (auto& k : extraKinds()) if (id == k.id) return &k;
  return nullptr;
}

namespace {
std::string hm(double s) {
  const long t = (long)s, h = t / 3600, m = t / 60 % 60;
  char b[32];
  if (h) std::snprintf(b, sizeof b, "%ld:%02ldh", h, m);
  else std::snprintf(b, sizeof b, "%ld min", m);
  return b;
}
std::string noteName(int n) {
  static const char* const k[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  return n < 0 ? "–" : std::string(k[n % 12]) + std::to_string(n / 12 - 1);
}
}  // namespace

BarExtra::BarExtra(ArrangeScreen* s, const ExtraKind& k) : fS(s), fKind(k) {
  height(28);
  const std::string id = k.id;
  if (id == "gap") minWidth(4).grow(); else width(k.width);
  if (id == "tap" || id == "nav" || id == "clip") cursor = Cursor::Point;
  if (id != "gap" && id != "space" && id != "line") tip = std::string(k.name) + ": " + k.hint;
}

void BarExtra::wake(double) { step(window()->now()); }

void BarExtra::step(double now) {
  const std::string id = fKind.id;
  std::string t, sub;
  float part = 0;
  bool hot = false;
  SkColor ink = 0;
  const song::Song* S = fS->song();
  const double beat = fS->beatNow();
  if (id == "tod") {
    const std::time_t c = std::time(nullptr);
    char b[16] = "";
    if (const std::tm* l = std::localtime(&c)) std::strftime(b, sizeof b, "%H:%M", l);
    t = b;
  } else if (id == "prog") {
    const double end = S ? std::max(1.0, S->endBeat) : 1;
    part = std::round((float)std::clamp(beat / end, 0.0, 1.0) * 220) / 220;  // half a point of the bar
    t = std::to_string((int)std::lround(part * 100)) + " %";
  } else if (id == "tap") {
    t = "TAP";
  } else if (id == "sel" && S) {
    const double bars = S->sigs.flat() ? (S->loopB - S->loopA) / 4 : S->sigs.pos(S->loopB).bar - S->sigs.pos(S->loopA).bar + S->sigs.pos(S->loopB).in / S->sigs.pos(S->loopB).len - S->sigs.pos(S->loopA).in / S->sigs.pos(S->loopA).len;
    char b[32];
    std::snprintf(b, sizeof b, "%.2f", bars);
    t = b;
    while (t.back() == '0') t.pop_back();
    if (t.back() == '.') t.pop_back();
    t = "Loop " + t + (t == "1" ? " bar" : " bars");
  } else if (id == "work") {
    t = hm(fS->extraState.worked);
    if (fBig) sub = hm(fS->extraState.open);
  } else if (id == "sect" && S) {
    const song::Section *cur = nullptr, *next = nullptr;
    for (auto& x : S->sections) {
      if (beat >= x.start && beat < x.start + x.len) cur = &x;
      if (x.start > beat && (!next || x.start < next->start)) next = &x;
    }
    t = cur ? cur->name : "–";
    ink = cur ? (SkColor)cur->color : 0;
    if (next) sub = "Next: " + next->name;
  } else if (id == "midi") {
    t = noteName(fS->extraState.midiNote);
    hot = now - fS->extraState.midiAt < 0.14;
    if (hot) wakeAt(fS->extraState.midiAt + 0.15);
  } else if (id == "clip") {
    t = std::to_string(fS->extraState.clips);
    hot = fS->extraState.clips > 0;
  }
  if (t == fText && sub == fSub && part == fPart && hot == fHot && ink == fInk) return;
  fText = t; fSub = sub; fPart = part; fHot = hot; fInk = ink;
  invalidate();
}

void BarExtra::paint(SkCanvas* c, const Ctx& x) {
  const std::string id = fKind.id;
  const SkRect b = bounds();
  const float cy = b.centerY();
  if (id == "gap" || id == "space") return;
  if (id == "line") { c->drawLine(std::floor(b.centerX()) + 0.5f, 5, std::floor(b.centerX()) + 0.5f, b.bottom() - 5, lineP(SkColorSetARGB(40, 255, 255, 255))); return; }
  auto fit = [&](std::string t, float size, float room) {
    if (textW(x, t, size) <= room) return t;
    while (!t.empty() && textW(x, t + "…", size) > room) { t.pop_back(); while (!t.empty() && ((unsigned char)t.back() & 0xC0) == 0x80) t.pop_back(); }
    return t + "…";
  };
  if (id == "tap" || id == "nav") {
    for (int i = 0; i < (id == "nav" ? 2 : 1); ++i) {
      const SkRect r = id == "nav" ? SkRect::MakeXYWH(i * 26.f, 1, 24, 26) : b.makeInset(0, 1);
      c->drawRRect(SkRRect::MakeRectXY(r, 6, 6), fillP(fOver == (id == "nav" ? (i ? 1 : -1) : 1) ? 0xff3a3d46 : 0xff2b2d34));
      if (id == "tap") { textAt(c, x, "TAP", r.centerX() - textW(x, "TAP", 10) / 2, cy + 3.5f, 10, 0xffdcdee6, false, true); continue; }
      SkPath p;
      const float d = i ? 3.5f : -3.5f;
      p.moveTo(r.centerX() + d, cy); p.lineTo(r.centerX() - d, cy - 4.5f); p.lineTo(r.centerX() - d, cy + 4.5f); p.close();
      SkPaint q = fillP(0xffc9ccd4);
      q.setAntiAlias(true);
      c->drawPath(p, q);
    }
    return;
  }
  if (id == "prog") {
    const SkRect r = SkRect::MakeXYWH(8, cy - 6, 110, 6);
    c->drawRRect(SkRRect::MakeRectXY(r, 3, 3), fillP(SkColorSetARGB(28, 255, 255, 255)));
    if (fPart > 0) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(r.left(), r.top(), std::max(3.f, r.width() * fPart), 6), 3, 3), fillP(0xff4c8dff));
    textAt(c, x, fText, r.right() - textW(x, fText, 9), cy + 11, 9, 0xff7d8292);
    return;
  }
  drawLcd(c, b.makeInset(0, 1), 6);
  if (id == "work") {
    const float w = textW(x, fText, 11, true);
    textAt(c, x, fText, 8, cy + 4, 11, 0xff9fe0c0, true);
    textAt(c, x, "worked", 11 + w, cy + 4, 9, 0xff7d8292);
    if (!fSub.empty()) {
      const float x2 = 92, w2 = textW(x, fSub, 11, true);
      textAt(c, x, fSub, x2, cy + 4, 11, 0xff9fb4d6, true);
      textAt(c, x, "open", x2 + 3 + w2, cy + 4, 9, 0xff7d8292);
    }
  } else if (id == "sect") {
    textAt(c, x, fit(fText, 11, b.width() - 14), 7, fSub.empty() ? cy + 4 : cy - 1, 11, fInk ? fInk : 0xffdcdee6, false, true);
    if (!fSub.empty()) textAt(c, x, fit(fSub, 9, b.width() - 14), 7, cy + 9, 9, 0xff7d8292);
  } else if (id == "midi" || id == "clip") {
    SkPaint p = fillP(fHot ? (id == "midi" ? 0xff3ecf8e : 0xffff5a6e) : 0xff34363f);
    p.setAntiAlias(true);
    c->drawCircle(12, cy, 4, p);
    textAt(c, x, fit(fText, 11, b.width() - 26), 21, cy + 4, 11, fHot && id == "clip" ? 0xffff5a6e : 0xff9aa0ad);
  } else {
    textAt(c, x, fText, b.centerX() - textW(x, fText, 11, id == "tod") / 2, cy + 4, 11, 0xff9fb4d6, id == "tod");
  }
}

bool BarExtra::pointer(const PointerEvent& e, SkPoint p) {
  const std::string id = fKind.id;
  if (e.kind == PointerEvent::Move || e.kind == PointerEvent::Leave) {
    const int o = e.kind == PointerEvent::Leave ? 0 : id == "nav" && p.x() < 25 ? -1 : 1;
    if (o != fOver) { fOver = o; if (id == "tap" || id == "nav") invalidate(); }
    return false;
  }
  if (e.kind != PointerEvent::Down) return e.kind == PointerEvent::Up;
  if (e.button == 1) {
    std::vector<MenuItem> m;
    fS->addControlItems(m, fS->controlAt(this));
    fS->openBarMenu(this, std::move(m));
    return true;
  }
  if (id == "tap") { if (fS->runCmd) fS->runCmd("transport.tapTempo"); }
  else if (id == "clip") { fS->extraState.clips = 0; step(window()->now()); }
  else if (id == "work" && e.clicks == 2) { fBig = !fBig; width(fBig ? 176.f : fKind.width); step(window()->now()); relayout(); }
  else if (id == "nav" && fS->song()) {
    const double at = fS->beatNow();
    double to = -1;
    for (auto& s : fS->song()->sections) {
      if (p.x() < 25 ? s.start < at - 0.5 && s.start > to : s.start > at + 0.01 && (to < 0 || s.start < to)) to = s.start;
    }
    if (to < 0 && p.x() < 25) to = 0;
    if (to >= 0) fS->locate(to);
  } else return false;
  return true;
}

// ---- the time above the playhead

PlayheadTime::PlayheadTime(ArrangeScreen* s) : fS(s) {
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(node(), YGEdgeLeft, 0);
  YGNodeStyleSetPosition(node(), YGEdgeRight, 0);
  YGNodeStyleSetPosition(node(), YGEdgeTop, 0);
  YGNodeStyleSetPosition(node(), YGEdgeBottom, 0);
  cursor = Cursor::Point;
  tip = "Playhead time: where the playhead is, in minutes and seconds. Click: the Time Machine";
}

void PlayheadTime::step() {
  bool show = on && !hidden() && fS->song();
  SkRect at = SkRect::MakeEmpty();
  std::string t;
  if (show) {
    const float px = fS->playheadWinX() - winRect().left();
    const SkRect free = fS->topFree();  // between the song tabs and the first button, in this view's points
    at = SkRect::MakeXYWH(std::round(px) - 24, 4, 48, 18);
    show = free.width() > 0 && at.left() >= free.left() && at.right() <= free.right();
  }
  if (show) {
    const long s = (long)std::max(0.0, fS->song()->tempo.secOf(fS->beatNow()));
    char b[32];
    if (s >= 3600) std::snprintf(b, sizeof b, "%ld:%02ld:%02ld", s / 3600, s / 60 % 60, s % 60);
    else std::snprintf(b, sizeof b, "%ld:%02ld", s / 60, s % 60);
    t = b;
  }
  if (show == fShown && (!show || (at == fAt && t == fText))) return;
  fShown = show; fAt = at; fText = t;
  overlayMoved();  // drawn over the finished picture, like the playhead itself: nothing under it is painted again
}

void PlayheadTime::paintOverlay(SkCanvas* c, const Ctx& x) {
  if (!fShown) return;
  const float half = textW(x, fText, 10.5f) / 2 + 6;  // a hint may stand here: the time covers its piece of the bar
  if (!fS->hintLine()->hint().empty()) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(fAt.centerX() - half, fAt.top(), fAt.centerX() + half, fAt.bottom()), 4, 4), fillP(pageC(0xff14161a)));
  textAt(c, x, fText, fAt.centerX() - textW(x, fText, 10.5f) / 2, fAt.centerY() + 4, 10.5f, 0xffa9afbe);
}

bool PlayheadTime::pointer(const PointerEvent& e, SkPoint) {
  if (e.kind != PointerEvent::Down || e.button != 0) return e.kind == PointerEvent::Up;
  if (fS->runCmd) fS->runCmd("project.timeMachine");
  return true;
}

// ---- on the screen

float ArrangeScreen::playheadWinX() const { return fRuler->winRect().left() + float((fBeat - fV.x0) * fV.ppb); }

SkRect ArrangeScreen::topFree() const {
  const SkRect r = fStatus->winRect(), t = fPhTime->winRect();
  if (!r.contains(r.centerX(), r.centerY())) return SkRect::MakeEmpty();
  const float x = fRuler->winRect().left();
  return SkRect::MakeLTRB(std::max(r.left() + fStatus->statusWidth(), x) - t.left(), 0, r.right() - t.left(), t.height());
}

void ArrangeScreen::showPlayheadTime(bool on) { if (fPhTime) { fPhTime->on = on; fPhTime->step(); } }

// wakes the app once a minute while a part shows the time: nothing is drawn unless the minute is a new one
class MinuteWaker {
 public:
  explicit MinuteWaker(std::function<void()> wake) : fWake(std::move(wake)), fThread([this] {
    std::unique_lock<std::mutex> l(fM);
    while (!fEnd) {
      const std::time_t t = std::time(nullptr);
      fC.wait_for(l, std::chrono::seconds(60 - t % 60), [this] { return fEnd; });
      if (!fEnd) fWake();
    }
  }) {}
  ~MinuteWaker() {
    { std::lock_guard<std::mutex> l(fM); fEnd = true; }
    fC.notify_all();
    fThread.join();
  }

 private:
  std::function<void()> fWake;
  std::mutex fM;
  std::condition_variable fC;
  bool fEnd = false;
  std::thread fThread;
};

void ArrangeScreen::stepExtras(double now) {
  // the work timer, as in the old app: it counts while the song plays and for a minute after every click, key and wheel turn
  if (fSong) {
    if (fSong.get() != fWorkSong) {
      fWorkSong = fSong.get();
      fm::Value w = fSong->viewValue("work");
      if (!w.isObj()) w = fSong->value().get("work");  // a song of the old app
      extraState.worked = w.isObj() ? w.get("a").num() : 0;
      extraState.open = w.isObj() ? w.get("o").num() : 0;
      fWorkAt = now;
    }
    const double d = std::max(0.0, now - fWorkAt), w = playing() ? d : std::clamp(fActedAt + 60 - fWorkAt, 0.0, d);
    fWorkAt = now;
    const long before = (long)(extraState.open / 60);
    extraState.open += d;
    extraState.worked += w;
    if ((long)(extraState.open / 60) != before)
      fSong->setViewValue("work", fm::objWith(fm::objWith(fm::emptyObj(), fm::key("a"), fm::Value::num(std::floor(extraState.worked))), fm::key("o"), fm::Value::num(std::floor(extraState.open))));
  }
  for (BarExtra* e : fExtras) if (!e->hidden()) e->step(now);
  if (fPhTime) fPhTime->step();
}

void ArrangeScreen::midiSeen(int note) {
  if (!window()) return;
  extraState.midiNote = note;
  extraState.midiAt = window()->now();
  for (BarExtra* e : fExtras) if (std::string(e->kind().id) == "midi") e->step(window()->now());
}

void ArrangeScreen::addExtra(const std::string& kind) {
  if (!extraKind(kind) || !setPref) return;
  const std::string now = pref("ui.extras");
  int n = 1;
  while (("," + now + ",").find("," + kind + "." + std::to_string(n) + ",") != std::string::npos) ++n;
  setPref("ui.extras", now + (now.empty() ? "" : ",") + kind + "." + std::to_string(n));
}

void ArrangeScreen::removeExtra(const std::string& id) {  // "transport.extra.tod.1"
  std::string out;
  std::stringstream in(pref("ui.extras"));
  for (std::string t; std::getline(in, t, ',');) if (!t.empty() && "transport.extra." + t != id) out += (out.empty() ? "" : ",") + t;
  resetControl(id);
  setPref("ui.extras", out);
}

// the bar gets the parts the setting names, and loses the others
void ArrangeScreen::buildExtras() {
  if (!pref || !fTransport) return;
  std::vector<std::string> want;
  std::stringstream in(pref("ui.extras"));
  for (std::string t; std::getline(in, t, ',');)
    if (extraKind(t.substr(0, t.find('.'))) && !std::count(want.begin(), want.end(), "transport.extra." + t)) want.push_back("transport.extra." + t);
  auto rowOf = [&]() -> BarRow* { for (auto& r : fRows) if (r.row == fTransport) return &r; return nullptr; };
  BarRow* row = rowOf();
  for (size_t i = fExtras.size(); i-- > 0;) {
    const std::string id = controlAt(fExtras[i]);
    if (std::count(want.begin(), want.end(), id)) continue;
    View* v = fExtras[i];
    fBarControls.erase(std::remove_if(fBarControls.begin(), fBarControls.end(), [&](auto& k) { return k.view == v; }), fBarControls.end());
    if (row) row->built.erase(std::remove(row->built.begin(), row->built.end(), v), row->built.end());
    fExtras.erase(fExtras.begin() + (long)i);
    fTransport->removeChild(v);
  }
  for (auto& id : want) {
    if (findControl(id)) continue;
    const std::string t = id.substr(16);
    const ExtraKind& k = *extraKind(t.substr(0, t.find('.')));
    auto* e = fTransport->add<BarExtra>(this, k);
    fExtras.push_back(e);
    std::string name = k.name;
    if (t.substr(t.find('.') + 1) != "1") name += " " + t.substr(t.find('.') + 1);
    barControl(id, name, e, k.width);
    fBarControls.back().rename = false;
    if (row) row->built.push_back(e);
    if (window()) e->step(window()->now());
  }
  bool time = false;
  for (BarExtra* e : fExtras) time |= std::string(e->kind().id) == "tod" || std::string(e->kind().id) == "work";
#ifndef __EMSCRIPTEN__
  if (!time) fMinute.reset();
  else if (!fMinute && wakeApp) fMinute = std::make_shared<MinuteWaker>(wakeApp);
#endif
}

}  // namespace fn::ui
