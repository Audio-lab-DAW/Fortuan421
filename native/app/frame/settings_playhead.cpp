// Fortuan Native: Settings > Arrange > Playhead (frame/settings_playhead.h).
// The small playhead plays one short scene for the row the pointer is on or that was just changed, then stands still on a
// telling moment: an open Settings page asks for no frames while nothing moves (docs/perf/cpu-rules.md). A click on the
// picture plays the scene again. With "Fewer animations" it only shows the still.
#include "frame/settings_playhead.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "arrange/draw_util.h"
#include "arrange/loop_hand.h"
#include "core/ui/anim.h"
#include "frame/settings_look.h"
#include "include/core/SkPath.h"
#include "mixer/mixer_look.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;

namespace {
const std::pair<const char*, SkColor> kColors[] = {{"white", 0xffe8eaef}, {"green", 0xff3ecf8e}, {"blue", 0xff4c8dff}, {"yellow", 0xfff5c84c},
                                                   {"orange", 0xffff9f43}, {"red", 0xffff5a5a}, {"pink", 0xffff7ab8}, {"violet", 0xffa78bfa}};
std::string optionName(const char* id, const std::string& value) {
  if (const SettingRow* r = findSetting(id))
    for (auto& o : r->options) {
      const size_t bar = o.find('|');
      if (o.substr(0, bar) == value) return bar == std::string::npos ? o : o.substr(bar + 1);
    }
  return value;
}
}  // namespace

SkColor playheadColor(const std::string& name) {
  for (auto& [id, c] : kColors) if (name == id) return c;
  return kColors[0].second;
}

ph::Look playheadLook(const Prefs& p) {
  ph::Look l;
  auto text = [&](const char* id, const std::string& def) { const std::string v = p.text(id); return v.empty() ? def : v; };
  l.head = text("arrange.phHead", "shield");
  l.info = text("arrange.phFlag", "bar");
  l.style = text("arrange.phStyle", "logic");
  l.color = playheadColor(p.text("arrange.phColor"));
  const double w = std::atof(p.text("arrange.phWidth").c_str());
  l.width = float(std::clamp(w > 0 ? w : 1.0, 1.0, 6.0));
  l.clipColor = p.flag("arrange.phClipColor");
  l.contrast = p.flag("arrange.phContrast");
  l.levels = p.flag("arrange.phLevels");
  l.wash = p.flag("arrange.phWash");
  l.playLook = p.flag("arrange.phPlayLook");
  l.recLook = p.flag("arrange.phRecLook");
  l.loopLook = p.flag("arrange.phLoopLook");
  l.startMark = p.flag("arrange.phStartMark");
  l.countIn = p.flag("arrange.phCountIn");
  l.offscreen = p.flag("arrange.phOffscreen");
  l.readout = p.flag("arrange.phReadout");
  l.skim = p.flag("arrange.phSkim");
  l.actions = p.flag("arrange.phActions");
  l.streak = p.flag("arrange.phStreak");
  return l;
}

std::function<void(const SettingRow*, const std::string&)>& settingPointWatch() {
  static std::function<void(const SettingRow*, const std::string&)> f;
  return f;
}

namespace {

// ============================================================================================ the small playhead

enum class Scene { Play, Rec, Loop, Count, Off, Read, Skim, Act, Streak };

struct SceneDef { Scene s; const char* row; double period, still; const char* says; };
const SceneDef kScenes[] = {
    {Scene::Play, "", 6.4, 2.9, "Play, Stop, back to the start mark"},
    {Scene::Rec, "arrange.phRecLook", 6.0, 3.0, "Recording"},
    {Scene::Loop, "arrange.phLoopLook", 4.0, 1.78, "In the loop"},
    {Scene::Count, "arrange.phCountIn", 5.0, 1.7, "Count-in"},
    {Scene::Off, "arrange.phOffscreen", 6.2, 3.7, "Out of sight"},
    {Scene::Read, "arrange.phReadout", 5.0, 1.2, "Dragging it"},
    {Scene::Skim, "arrange.phSkim", 6.0, 1.5, "The pointer in the ruler"},
    {Scene::Act, "arrange.phActions", 5.0, 2.6, "The pointer rests on the marker"},
    {Scene::Streak, "arrange.phStreak", 3.2, 0.9, "Jumps"},
};
const SceneDef& sceneOf(const std::string& row) {
  for (auto& d : kScenes) if (row == d.row) return d;
  return kScenes[0];
}

// one moment of a scene
struct Shot {
  double beat = 4, start = 4, x0 = 0;   // the playhead, where Play starts from, the view's left edge
  float play = 0, grab = 0, act = 0;
  bool rec = false, held = false, loopOn = false, counting = false;
  double recFrom = -1, recTo = -1;       // the take (it stays after the stop)
  int cinAt = -1, actHot = -1;
  double skim = -1;
  double jumpFrom = 0, jumpTo = 0;
  float jump = 0;                        // 1 = it has just jumped, 0 = over
  float ptrX = -1e6f, ptrY = 0;          // the mouse pointer in the picture (beats, points down from the top); none = far left
};

float ramp(double t, double t0, double d) { return float(std::clamp((t - t0) / d, 0.0, 1.0)); }
float smooth(float k) { return k * k * (3 - 2 * k); }

Shot shotAt(Scene s, double t) {
  Shot q;
  switch (s) {
    case Scene::Play: {
      const double A = 4, B = 26, tp = 0.7, ts = 4.7, tj = 5.6;
      q.start = A;
      q.beat = t < tp ? A : t < ts ? A + (t - tp) * 5.5 : t < tj ? B : A;
      q.play = ramp(t, tp, 0.14) * (1 - ramp(t, ts, 0.14));
      if (t >= tj) { q.jumpFrom = B; q.jumpTo = A; q.jump = 1 - ramp(t, tj, 0.36); }
      break;
    }
    case Scene::Rec: {
      const double A = 6, tp = 0.6, ts = 4.6;
      q.start = A;
      q.beat = A + std::clamp(t - tp, 0.0, ts - tp) * 5;
      q.play = ramp(t, tp, 0.14) * (1 - ramp(t, ts, 0.14));
      q.rec = t >= tp && t < ts;
      if (t >= tp) { q.recFrom = A; q.recTo = q.beat; }
      break;
    }
    case Scene::Loop:
      q.loopOn = true;
      q.start = 8;
      q.beat = 8 + std::fmod(t * 4, 8.0);
      q.play = 1;
      break;
    case Scene::Count: {
      const double A = 8;
      q.start = A;
      q.counting = t >= 0.5 && t < 2.5;
      q.cinAt = q.counting ? int((t - 0.5) / 0.5) : -1;
      q.beat = A + std::clamp(t - 2.5, 0.0, 2.0) * 5;
      q.play = ramp(t, 2.5, 0.14) * (1 - ramp(t, 4.5, 0.14));
      break;
    }
    case Scene::Off: {
      q.start = 20;
      q.beat = 20 + std::clamp(t - 0.4, 0.0, 4.2) * 5;
      q.play = ramp(t, 0.4, 0.14) * (1 - ramp(t, 4.6, 0.14));
      q.x0 = t < 5.1 ? 0 : 24;  // a click on the pointer brings the view there
      if (t >= 4.2 && t < 5.4) { q.ptrX = float(q.x0 + 30.2 - (1 - smooth(ramp(t, 4.2, 0.6))) * 8); q.ptrY = 19 + (1 - smooth(ramp(t, 4.2, 0.6))) * 30; }
      break;
    }
    case Scene::Read:
      q.held = true;
      q.grab = 1;
      q.beat = std::round((15 + 7 * std::sin(t * 1.25)) * 2) / 2;
      q.start = q.beat;
      q.ptrX = float(q.beat + 0.15);
      q.ptrY = 20;
      break;
    case Scene::Skim: {
      const double A = 6, B = 22;
      const bool back = t >= 3.0;
      const double tc = back ? 5.4 : 2.4, t0 = back ? 3.0 : 0, from = back ? B : A + 2, to = back ? A : B;
      const double at = from + (to - from) * smooth(ramp(t, t0, 2.2));
      q.beat = t < 2.4 ? A : t < 5.4 ? B : A;
      q.start = q.beat;
      q.ptrX = float(at + 0.1);
      q.ptrY = 18;
      if (t < tc) q.skim = std::round(at);
      else { q.jumpFrom = back ? B : A; q.jumpTo = back ? A : B; q.jump = 1 - ramp(t, tc, 0.36); }
      break;
    }
    case Scene::Act: {
      q.beat = q.start = 12;
      q.grab = ramp(t, 0.7, 0.12) * (1 - ramp(t, 4.5, 0.12));
      q.act = ramp(t, 1.2, 0.14) * (1 - ramp(t, 4.3, 0.14));
      q.actHot = t >= 1.7 && t < 4.1 ? std::min(3, int((t - 1.7) / 0.6)) : -1;
      const float in = smooth(ramp(t, 0, 0.8));
      q.ptrX = float(12.1 + (1 - in) * 7);
      q.ptrY = 20 + (1 - in) * 26;
      break;
    }
    case Scene::Streak: {
      static const double seq[4] = {6, 20, 12, 26};
      const int k = int(t / 0.8) % 4;
      q.beat = q.start = seq[k];
      q.jumpFrom = seq[(k + 3) % 4];
      q.jumpTo = seq[k];
      q.jump = 1 - ramp(std::fmod(t, 0.8), 0, 0.36);
      break;
    }
  }
  return q;
}

// the picture's song: four tracks, a few clips (beats), three parts
struct MiniClip { double a, e; };
const SkColor kTrackCol[4] = {0xff4f8dff, 0xffff9d3c, 0xff35c48d, 0xffb583ff};
const std::vector<MiniClip> kClips[4] = {{{0, 12}, {16, 32}, {36, 52}}, {{4, 20}, {24, 40}, {44, 56}}, {{0, 8}, {12, 28}, {32, 44}}, {{8, 24}, {28, 48}}};
bool clipAt(int track, double b) {
  for (auto& k : kClips[track]) if (b >= k.a && b < k.e) return true;
  return false;
}
float levelAt(int track, double b) {
  if (!clipAt(track, b)) return 0;
  const float s = std::sin(float(b) * (1.3f + 0.41f * track) * 1.5708f);
  return 0.25f + 0.7f * s * s;
}
std::string flagText(const ph::Look& l, double b) {
  const std::string bar = ph::barText(int(b / 4) + 1, int(std::fmod(b, 4.0)) + 1);
  if (l.info == "time") return ph::timeText(b * 0.5);
  if (l.info == "both") return bar + "  " + ph::timeText(b * 0.5, false);
  if (l.info == "part") return b < 8 ? "Intro" : b < 24 ? "Verse" : "Chorus";
  if (l.info == "tempo") return "120 bpm";
  if (l.info == "left") {
    const double to = b < 8 ? 8 : b < 24 ? 24 : 48, r = to - b;
    return "-" + std::to_string(int(r / 4)) + "." + std::to_string(int(std::fmod(r, 4.0)));
  }
  return bar;
}

class PlayheadPreview : public View {
 public:
  static constexpr float kHigh = 164;
  explicit PlayheadPreview(Prefs& p) : fP(p) {
    height(kHigh);
    clips = true;
    cursor = Cursor::Point;
    tip = "Click to play it again";
  }
  std::string describe() const override { return "Playhead picture"; }
  const char* says() const { return fDef->says; }
  // the row under the pointer, or the one that was changed: its scene plays once
  void show(const std::string& row, bool again = false) {
    const SceneDef& d = sceneOf(row);
    if (&d == fDef && fLeft > 0 && !again) return;  // it is playing already
    fDef = &d;
    play();
  }
  void play() {
    if (Tween::instant) { fT = fDef->still; fLeft = 0; invalidate(); return; }
    fT = 0;
    fLeft = fDef->period;
    fLast = -1;
    animate();
    invalidate();
  }
  bool tick(double now) override {
    const double dt = fLast < 0 ? 0 : std::clamp(now - fLast, 0.0, 0.1);
    fLast = now;
    fT += dt;
    fLeft -= dt;
    if (fLeft <= 0) {  // over: a telling moment stays
      fT = fDef->still;
      fLeft = 0;
      invalidate();
      return false;
    }
    invalidate();
    return true;
  }
  void stilled() override { fLeft = 0; fT = fDef->still; }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down) { play(); return true; }
    return false;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& th = x.th;
    const ph::Look L = playheadLook(fP);
    const Shot q = shotAt(fDef->s, fT);
    const SkRect b = bounds();
    const float W = b.width(), H = b.height();
    const ph::Rows R{12, 26, 30};
    const float ppb = W / 32, rowH = (H - R.h) / 4;
    auto X = [&](double beat) { return LinePos::snap(this, float((beat - q.x0) * ppb)); };
    const SkRRect frame = SkRRect::MakeRectXY(b, ui::cardCorner(7), ui::cardCorner(7));
    c->save();
    c->clipRRect(frame, true);
    // the tracks
    c->drawRect(SkRect::MakeLTRB(0, R.h, W, H), fillP(th.lk ? th.lkPage : pageC(0xff17181c)));
    const bool taking = fDef->s == Scene::Rec;
    for (int i = 0; i < 4; ++i) {
      const float y = R.h + i * rowH;
      c->drawRect(SkRect::MakeLTRB(0, y + rowH - 0.5f, W, y + rowH), fillP(withAlpha(th.ink, 0.07f)));
      if (taking && i == 1) continue;  // the armed track is empty: the take goes there
      const SkColor col = th.clipCol(kTrackCol[i]);
      for (auto& k : kClips[i]) {
        const float xa = float((k.a - q.x0) * ppb) + 0.5f, xb = float((k.e - q.x0) * ppb) - 0.5f;
        if (xb < 0 || xa > W) continue;
        const SkRRect box = SkRRect::MakeRectXY(SkRect::MakeLTRB(xa, y + 1.5f, xb, y + rowH - 2), ui::ctlCorner(3), ui::ctlCorner(3));
        c->drawRRect(box, fillP(withAlpha(col, 0.42f)));
        c->save();
        c->clipRRect(box, true);
        c->drawRect(SkRect::MakeLTRB(xa, y + 1.5f, xb, y + 6), fillP(withAlpha(col, 0.9f)));
        for (float nx = xa + 4; nx < xb - 4; nx += 9) {  // a few notes, so the clip is not a blank box
          const float k2 = std::fabs(std::sin(nx * 0.37f + i * 1.9f + float(k.a)));
          c->drawRect(SkRect::MakeXYWH(nx, y + 9 + k2 * (rowH - 16), 6, 2), fillP(withAlpha(mix(col, SK_ColorWHITE, 0.45f), 0.85f)));
        }
        c->restore();
      }
    }
    // the take, as the app draws it
    if (q.recFrom >= 0 && q.recTo > q.recFrom) {
      const float y = R.h + rowH + 2, h = rowH - 4, a = q.rec ? 1.f : 0.8f;
      c->drawRect(SkRect::MakeLTRB(X(q.recFrom), y, X(q.recTo), y + h), fillP(withAlpha(0xffd8404a, 0.26f * a)));
      c->drawRect(SkRect::MakeLTRB(X(q.recFrom), y, X(q.recTo), y + 3), fillP(withAlpha(0xffd8404a, 0.78f * a)));
    }
    // the ruler: bar numbers over a row for the time, the loop on top
    c->drawRect(SkRect::MakeLTRB(0, 0, W, R.a), fillP(th.lk ? th.lkRuler : pageC(0xff2b2d32)));
    c->drawRect(SkRect::MakeLTRB(0, R.a, W, R.h), fillP(th.lk ? th.lkRuler : pageC(0xff24262a)));
    c->drawRect(SkRect::MakeLTRB(0, R.h - 0.5f, W, R.h), fillP(pageC(0xff0f1113)));
    LoopSpan loop;
    loop.has = loop.on = q.loopOn;
    loop.a = 8; loop.b = 16; loop.x1 = X(8); loop.x2 = X(16);
    if (q.loopOn) {
      drawLoopHatch(c, th, 0, loop.x1, 0, R.a - 1, q.x0, ppb);
      drawLoopHatch(c, th, loop.x2, W, 0, R.a - 1, q.x0, ppb);
      drawLoopBand(c, th, this, loop, 0, R.a - 1, {});
      drawLoopFill(c, th, this, loop, q.beat, 0, R.a - 1);
    }
    for (int bar = int(q.x0 / 4); bar * 4 < q.x0 + 33; ++bar) {
      const float gx = std::floor(float((bar * 4 - q.x0) * ppb)) + 0.5f;
      const float share = loopShare(loop, bar * 4);
      c->drawRect(SkRect::MakeXYWH(gx - 0.5f, 0, 1, R.a - 1), fillP(withAlpha(th.ink, 0.22f * share)));
      textAt(c, x, std::to_string(bar + 1), gx + loopLabelAt(loop, {}, bar * 4, 3), R.a - 3, 8.5f, withAlpha(th.ink, 0.6f * share), false, true);
      for (int k = 1; k < 4; ++k) c->drawRect(SkRect::MakeXYWH(gx - 0.5f + k * ppb, R.b - 3, 1, 3), fillP(withAlpha(th.ink, 0.14f)));
    }

    // ---- the playhead, part by part as the arrangement draws it
    ph::Now n;
    n.play = q.play;
    n.rec = q.rec && L.recLook;
    n.loop = q.loopOn && q.beat >= 8 && q.beat < 16;
    n.grab = q.grab;
    n.held = q.held;
    const SkColor base = ph::baseColor(th, L), col = ph::lineColor(th, L, n), hc = ph::headColor(th, L, n);
    const float px = X(q.beat);
    const bool seen = px >= -1 && px <= W + 1, counting = q.counting && L.countIn;
    if (L.wash && n.play > 0.01f) ph::wash(c, th, std::max(0.f, X(q.beat >= q.start ? q.start : 8)), std::min(W, px), R.h, H, n.play);
    if (n.rec) ph::recStrip(c, R, std::max(0.f, X(q.recFrom)), std::min(W, px));
    if (L.streak && q.jump > 0.01f) {
      ph::streak(c, base, R, X(q.jumpFrom), X(q.jumpTo), q.jump);
      ph::streakLine(c, this, base, X(q.jumpFrom), R.h, H, q.jump);
    }
    if (L.startMark && !q.held && std::fabs((q.start - q.beat) * ppb) > 3) ph::startMark(c, this, base, th.lk ? th.lkRuler : pageC(0xff24262a), R, X(q.start));
    if (L.skim && q.skim >= 0) {
      const bool bar = std::fmod(q.skim, 4.0) < 1e-6;
      ph::skimLine(c, this, th, X(q.skim), R.a, R.h, true, bar);
      ph::skimLine(c, this, th, X(q.skim), R.h, H, false, bar);
      ph::skimText(c, x, R, X(q.skim), W, ph::barText(int(q.skim / 4) + 1, int(std::fmod(q.skim, 4.0)) + 1), bar);
    }
    if (L.loopLook && n.loop && n.play > 0.5f && 16 - q.beat < 2) {
      const float ga = smooth(1 - float((16 - q.beat) / 2));
      ph::ghostLine(c, this, X(8), ph::lineTop(L, R), H, ga);
      ph::Now g;
      g.loop = true;
      g.alpha = ga * 0.85f;
      g.hollow = true;
      if (L.head == "flag") g.flag = flagText(L, 8);
      ph::head(c, x, L, g, R, X(8), W);
    }
    if (seen) {
      const float a = ph::lineAlpha(L, n);
      ph::line(c, this, L, withAlpha(col, a), px, ph::lineTop(L, R), H, counting);
      if (!counting)
        for (int i = 0; i < 4; ++i) {
          if (taking && i == 1) continue;
          const float y = R.h + i * rowH;
          const SkColor tc = th.clipCol(kTrackCol[i]);
          if (L.clipColor && clipAt(i, q.beat) && !n.rec) ph::clipPiece(c, this, L, tc, a, px, y + 1.5f, y + rowH - 2);
          if (L.contrast && clipAt(i, q.beat)) {  // over the clip's light head: the darker shade the app would draw
            const SkColor own = L.clipColor && !n.rec ? ph::clipTint(tc) : col;
            ph::line(c, this, L, ph::seenOn(own, tc, ph::seenShare(L, n)), px, y + 1.5f, y + 6);
          }
          if (L.levels && n.play > 0.01f) ph::levelTick(c, tc, px, y + rowH / 2, levelAt(i, q.beat) * n.play);
        }
      if (L.head == "flag") n.flag = flagText(L, q.beat);
      ph::head(c, x, L, n, R, px, W);
      if (counting) ph::countIn(c, x, col, R, px, W, 4, q.cinAt);
      else if (q.held && L.readout) {
        const std::string bar = ph::barText(int(q.beat / 4) + 1, int(std::fmod(q.beat, 4.0)) + 1), time = ph::timeText(q.beat * 0.5);
        const bool flag = L.head == "flag";
        ph::readout(c, x, hc, R, px, W, flag && L.info == "both" ? "" : flag && L.info == "bar" ? time : flag && L.info == "time" ? bar : bar + "   " + time, std::fmod(q.beat, 4.0) < 1e-6);
      }
      if (L.actions && q.act > 0.01f) ph::actions(c, th, ph::actionsRect(R, px, W), px, q.act, q.actHot);
    } else if (L.offscreen) {
      const bool left = px < 0;
      const int bars = std::max(1, (int)std::lround(std::fabs(q.beat - (left ? q.x0 : q.x0 + 32)) / 4));
      const std::string t = std::to_string(bars) + (bars == 1 ? " bar" : " bars");
      const SkRect at = ph::offRect(x, R, left, W, t);
      ph::offPointer(c, x, hc, at, left, t, q.ptrX > -1e5f && at.contains(float((q.ptrX - q.x0) * ppb), q.ptrY));
    }
    // the mouse pointer of the scene
    if (q.ptrX > -1e5f) {
      const float mx = float((q.ptrX - q.x0) * ppb), my = q.ptrY;
      SkPath a;
      a.moveTo(mx, my);
      a.lineTo(mx, my + 11.5f);
      a.lineTo(mx + 3, my + 8.8f);
      a.lineTo(mx + 5.3f, my + 13.2f);
      a.lineTo(mx + 7.1f, my + 12.3f);
      a.lineTo(mx + 4.9f, my + 8);
      a.lineTo(mx + 8.6f, my + 8);
      a.close();
      c->drawPath(a, fillP(0xfff4f5f8));
      SkPaint edge;
      edge.setAntiAlias(true);
      edge.setStroke(true);
      edge.setStrokeWidth(1);
      edge.setStrokeJoin(SkPaint::kRound_Join);
      edge.setColor(0xff0c0d10);
      c->drawPath(a, edge);
    }
    // what plays, and that a click plays it again
    const std::string says = fDef->says;
    const float tw = textW(x, says, 9.5f);
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(6, H - 19, tw + 26, 14), ui::cardCorner(7), ui::cardCorner(7)), fillP(withAlpha(0xff0e0f12, 0.72f)));
    if (fLeft > 0) {  // a small bar that runs out while the scene plays
      c->drawCircle(14, H - 12, 3.4f, fillP(withAlpha(SK_ColorWHITE, 0.25f)));
      SkPaint arc;
      arc.setAntiAlias(true);
      arc.setStroke(true);
      arc.setStrokeWidth(1.6f);
      arc.setColor(withAlpha(SK_ColorWHITE, 0.9f));
      c->drawArc(SkRect::MakeLTRB(10.6f, H - 15.4f, 17.4f, H - 8.6f), -90, 360 * float(1 - fLeft / fDef->period), false, arc);
    } else {  // at rest: a small play sign
      SkPath tri;
      tri.moveTo(11.5f, H - 15.5f);
      tri.lineTo(17.5f, H - 12);
      tri.lineTo(11.5f, H - 8.5f);
      tri.close();
      c->drawPath(tri, fillP(withAlpha(SK_ColorWHITE, 0.85f)));
    }
    textAt(c, x, says, 23, H - 8.6f, 9.5f, withAlpha(SK_ColorWHITE, 0.88f));
    c->restore();
    SkPaint rim;
    rim.setAntiAlias(true);
    rim.setStroke(true);
    rim.setStrokeWidth(1);
    rim.setColor(withAlpha(th.ink, 0.14f));
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), ui::cardCorner(7), ui::cardCorner(7)), rim);
  }

 private:
  Prefs& fP;
  const SceneDef* fDef = &kScenes[0];
  double fT = kScenes[0].still, fLeft = 0, fLast = -1;
};

// ============================================================================================ pictures to click

// one marker: a piece of ruler with it, its name under it
class HeadTile : public View {
 public:
  HeadTile(Prefs& p, std::string value, std::string name, std::function<void()> pointed) : fP(p), fValue(std::move(value)), fName(std::move(name)), fPointed(std::move(pointed)) {
    width(76);
    height(52);
    shrink(0);
    cursor = Cursor::Point;
  }
  std::string describe() const override { return "Marker in the ruler: " + fName; }
  bool canFocus() const override { return false; }
  void hoverChanged() override { invalidate(); if (hovered() && fPointed) fPointed(); }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind != PointerEvent::Down) return false;
    if (e.button == 0) fP.set("arrange.phHead", Json(fValue));
    return true;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& th = x.th;
    const bool on = fP.text("arrange.phHead") == fValue;
    const SkRect pic = SkRect::MakeXYWH(0.5f, 0.5f, bounds().width() - 1, 34);
    const SkRRect box = SkRRect::MakeRectXY(pic, ui::ctlCorner(5), ui::ctlCorner(5));
    c->save();
    c->clipRRect(box, true);
    c->drawRect(SkRect::MakeLTRB(pic.left(), pic.top(), pic.right(), pic.top() + 8), fillP(pageC(0xff2b2d32)));
    c->drawRect(SkRect::MakeLTRB(pic.left(), pic.top() + 8, pic.right(), pic.top() + 25), fillP(pageC(0xff24262a)));
    c->drawRect(SkRect::MakeLTRB(pic.left(), pic.top() + 25, pic.right(), pic.bottom()), fillP(pageC(0xff17181c)));
    for (float gx = 9.5f; gx < pic.right(); gx += 18) c->drawRect(SkRect::MakeXYWH(gx, pic.top() + 21, 1, 4), fillP(withAlpha(th.ink, 0.2f)));
    ph::Look l = playheadLook(fP);
    l.head = fValue;
    l.info = "bar";
    ph::Now n;
    n.play = 1;
    n.flag = "5.3";
    const ph::Rows R{pic.top() + 8, pic.top() + 22, pic.top() + 25};
    const float px = fValue == "flag" ? pic.left() + 14 : pic.centerX();
    ph::line(c, this, l, ph::lineColor(th, l, n), px, ph::lineTop(l, R), pic.bottom());
    ph::head(c, x, l, n, R, px, pic.right());
    c->restore();
    SkPaint rim;
    rim.setAntiAlias(true);
    rim.setStroke(true);
    rim.setStrokeWidth(on ? 1.6f : 1);
    rim.setColor(on ? th.accent : withAlpha(th.ink, hovered() ? 0.4f : 0.16f));
    c->drawRRect(SkRRect::MakeRectXY(pic.makeInset(on ? 0.3f : 0, on ? 0.3f : 0), ui::ctlCorner(5), ui::ctlCorner(5)), rim);
    const float tw = textW(x, fName, 9.5f);
    textAt(c, x, fName, std::round((bounds().width() - tw) / 2), 47, 9.5f, on ? th.ink : th.mut, false, on);
  }

 private:
  Prefs& fP;
  std::string fValue, fName;
  std::function<void()> fPointed;
};

class ColorDot : public View {
 public:
  ColorDot(Prefs& p, std::string value, std::string name, SkColor col) : fP(p), fValue(std::move(value)), fName(std::move(name)), fCol(col) {
    width(26);
    height(26);
    shrink(0);
    cursor = Cursor::Point;
    tip = fName;
  }
  std::string describe() const override { return "Playhead colour: " + fName; }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind != PointerEvent::Down) return false;
    if (e.button == 0) fP.set("arrange.phColor", Json(fValue));
    return true;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const bool on = fP.text("arrange.phColor") == fValue;
    const SkPoint m{bounds().centerX(), bounds().centerY()};
    c->drawCircle(m.x(), m.y(), hovered() || on ? 8 : 7, fillP(pageC(fCol)));
    if (on) {
      SkPaint ring;
      ring.setAntiAlias(true);
      ring.setStroke(true);
      ring.setStrokeWidth(1.6f);
      ring.setColor(x.th.ink);
      c->drawCircle(m.x(), m.y(), 11, ring);
    }
  }

 private:
  Prefs& fP;
  std::string fValue, fName;
  SkColor fCol;
};

// ============================================================================================ the page

class PlayheadPage : public View {
 public:
  PlayheadPage(Prefs& p, const std::function<View*(View*, const SettingRow&)>& addRow) : fP(p) {
    gap(14);
    View* two = add<View>();
    two->row().wrap().gap(16);
    // the picture and what is clicked in pictures at the left, the switches in strips at the right
    View* left = two->add<View>();
    left->gap(14).shrink(0);
    left->width(262);  // beside the switches, so that the picture stays in sight while a switch is pointed at
    Card* c = left->add<Card>();
    c->padding(9, 10).gap(7);
    lookHead(c, "The playhead", [&p] { return optionName("arrange.phHead", p.text("arrange.phHead")) + ", " + optionName("arrange.phColor", p.text("arrange.phColor")); }, true);
    fPrev = c->add<PlayheadPreview>(p);
    c->add<Label>("Point at a setting and the playhead shows it. A click on the picture plays it again", 1, Label::Mut)->lines(2);

    c = left->add<Card>();
    c->padding(9, 10).gap(7);
    lookHead(c, "Marker", [&p] { return optionName("arrange.phHead", p.text("arrange.phHead")); }, true);
    View* tiles = c->add<View>();
    tiles->row().wrap().gap(4);
    if (const SettingRow* r = findSetting("arrange.phHead"))
      for (auto& o : r->options) {
        const size_t bar = o.find('|');
        tiles->add<HeadTile>(p, o.substr(0, bar), o.substr(bar + 1), [this] { fPrev->show("arrange.phHead"); });
      }

    c = left->add<Card>();
    c->padding(9, 10).gap(5);
    lookHead(c, "Colour", [&p] { return optionName("arrange.phColor", p.text("arrange.phColor")); }, true);
    View* dots = c->add<View>();
    dots->row().wrap().gap(4);
    for (auto& [id, col] : kColors) dots->add<ColorDot>(p, id, optionName("arrange.phColor", id), col);

    View* col = two->add<View>();
    col->gap(14).grow(1).shrink(1);
    YGNodeStyleSetFlexBasis(col->node(), 300);
    YGNodeStyleSetMinWidth(col->node(), 300);
    // how the view follows it stands first: it is what is changed most (it was on the Arrangement page until 24 Dec 2026)
    addStripSection(col, "arrange", "Following", {"arrange.follow", "arrange.followResume", "arrange.followMode"}, p, addRow);
    addStripSection(col, "arrange", "Line", {"arrange.phStyle", "arrange.phWidth", "arrange.phClipColor", "arrange.phContrast", "arrange.phLevels", "arrange.phWash"}, p, addRow);
    addStripSection(col, "arrange", "It shows", {"arrange.phPlayLook", "arrange.phRecLook", "arrange.phLoopLook", "arrange.phStartMark", "arrange.phCountIn", "arrange.phOffscreen"}, p, addRow);
    addStripSection(col, "arrange", "With the mouse", {"arrange.phReadout", "arrange.phSkim", "arrange.phActions", "arrange.phStreak"}, p, addRow);
    addStripSection(col, "arrange", "The flag", {"arrange.phFlag"}, p, addRow);

    fObs = p.observe([this](const std::string& id) {
      if (id.rfind("arrange.ph", 0) != 0) return;
      invalidate();
      fPrev->show(id, true);  // what was changed plays
    });
    settingPointWatch() = [this](const SettingRow* r, const std::string&) {
      if (r && r->id.rfind("arrange.ph", 0) == 0) fPrev->show(r->id);
    };
  }
  ~PlayheadPage() override {
    fP.unobserve(fObs);
    settingPointWatch() = nullptr;
  }
  std::string describe() const override { return "Playhead page"; }

 private:
  Prefs& fP;
  PlayheadPreview* fPrev = nullptr;
  int fObs = 0;
};

}  // namespace

void addPlayheadPage(View* page, Prefs& p, const std::function<View*(View*, const SettingRow&)>& addRow) { page->add<PlayheadPage>(p, addRow); }

View* openPlayheadSettings(Window& w, Prefs& p, std::function<void(const std::string&)> run) {
  const auto& sch = settingsSchema();
  const auto subs = settingSubPages("arrange");
  for (size_t i = 0; i < sch.size(); ++i) {
    if (sch[i].id != "arrange") continue;
    for (size_t k = 0; k < subs.size(); ++k)
      if (subs[k] == "Playhead") p.run["settings.page." + std::to_string(i)] = (int)k;
  }
  return openSettings(w, p, std::move(run), "arrange");
}

}  // namespace fn::frame
