// Fortuan Native (task NGP7 part B): views over the whole song: phrases and the DJ check (arr.phrases), the build
// designer (arr.build), the energy arc and the drawn target line (ni.energyArc, ni.drawArc), the harmonic ruler
// (ni.harmonicRuler) and the guided tour (help.tour). The frequency map, kick and bass and the levels are pages of the Mix
// check (mixcheck.cpp).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

#include "arrange/arrange.h"
#include "frame/frame.h"
#include "frame/json.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPath.h"
#include "json.h"
#include "rest/analysis.h"
#include "rest/mixstore.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "spectral/view.h"

namespace fn::rest {

using fm::Value;
using frame::Json;
using ui::withAlpha;

namespace {
SkPaint fillP(SkColor c) { SkPaint p; p.setColor(c); p.setAntiAlias(true); return p; }
SkPaint lineP(SkColor c, float w = 1.5f) { SkPaint p; p.setColor(c); p.setAntiAlias(true); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(w); return p; }

// ---------------------------------------------------------------- what the timeline shows over the clips
struct Over {
  bool phrases = false, arc = false;
  int len = 16, off = 0;
  // the measured energy (0..1) per segment from beat `from`, segments of `segBeats`
  std::vector<double> energy, count, bright;
  double from = 0, segBeats = 4;
  bool measuring = false;
};
Over& over() { static Over o; return o; }

// the drawn target: S.eArc = [64 values 0..1] over the whole song
std::vector<double> target(const song::Song& s) {
  std::vector<double> v;
  Value A = s.value().get("eArc");
  for (size_t i = 0; i < A.size(); ++i) v.push_back(std::clamp(A.at(i).num(), 0.0, 1.0));
  return v;
}
double targetAt(const std::vector<double>& t, double u) {  // u 0..1 over the song
  if (t.empty()) return -1;
  const double x = std::clamp(u, 0.0, 1.0) * (t.size() - 1);
  const size_t i = std::min(t.size() - 2, (size_t)x);
  return t.size() == 1 ? t[0] : t[i] + (t[i + 1] - t[i]) * (x - i);
}

void redraw(AppCore& app) { if (app.arrangement()) app.arrangement()->viewChanged(); }

void paintOver(const song::Song& s, SkCanvas* c, const SkRect& r, double x0, double ppb, SkColor accent, SkColor warn) {
  Over& o = over();
  auto X = [&](double beat) { return (float)((beat - x0) * ppb); };
  if (o.phrases) {
    const double end = songEndBeat(s);
    int n = 0;
    for (double b = o.off * 4.0; b <= end + 1e-9; b += o.len * 4.0, ++n) {
      const float x = X(b);
      if (x < -2 || x > r.width() + 2) continue;
      c->drawRect(SkRect::MakeXYWH(std::round(x) - 0.5f, 0, n % 4 == 0 ? 2.f : 1.f, r.height()), fillP(withAlpha(accent, 0.45f)));
    }
  }
  if (o.arc && !o.energy.empty()) {
    const float h = r.height(), top = h * 0.12f, bot = h - 6;
    auto Y = [&](double v) { return bot - (float)v * (bot - top); };
    SkPath line, fill;
    for (size_t i = 0; i < o.energy.size(); ++i) {
      const float x = X(o.from + (i + 0.5) * o.segBeats), y = Y(o.energy[i]);
      if (!i) { line.moveTo(x, y); fill.moveTo(x, bot); fill.lineTo(x, y); } else { line.lineTo(x, y); fill.lineTo(x, y); }
      if (i + 1 == o.energy.size()) fill.lineTo(x, bot);
    }
    fill.close();
    c->drawPath(fill, fillP(withAlpha(accent, 0.08f)));
    c->drawPath(line, lineP(withAlpha(accent, 0.9f), 2));
    // tracks playing, as steps
    SkPath cnt;
    double mx = 1;
    for (double v : o.count) mx = std::max(mx, v);
    for (size_t i = 0; i < o.count.size(); ++i) {
      const float xa = X(o.from + i * o.segBeats), xb = X(o.from + (i + 1) * o.segBeats), y = Y(o.count[i] / mx * 0.9);
      if (!i) cnt.moveTo(xa, y); else cnt.lineTo(xa, y);
      cnt.lineTo(xb, y);
    }
    c->drawPath(cnt, lineP(withAlpha(accent, 0.35f), 1));
    // the drawn target and where the song falls short of it
    auto t = target(s);
    if (!t.empty()) {
      const double end = songEndBeat(s);
      SkPath tp;
      for (int i = 0; i <= 128; ++i) {
        const double b = end * i / 128;
        const float x = X(b), y = Y(targetAt(t, (double)i / 128));
        if (!i) tp.moveTo(x, y); else tp.lineTo(x, y);
      }
      c->drawPath(tp, lineP(withAlpha(warn, 0.8f), 1.5f));
      for (size_t i = 0; i < o.energy.size(); ++i) {
        const double mid = o.from + (i + 0.5) * o.segBeats;
        if (o.energy[i] + 0.12 < targetAt(t, mid / std::max(1.0, end)))
          c->drawRect(SkRect::MakeLTRB(X(o.from + i * o.segBeats), bot - 4, X(o.from + (i + 1) * o.segBeats), bot), fillP(withAlpha(warn, 0.85f)));
      }
    }
  }
}

// measure the whole song (the shared store's pass, mixstore.h), one bar per segment: loudness, how many tracks play, how
// bright the mix is
void measureArc(AppCore& app, std::function<void()> then) {
  song::Song* S = songOf(app);
  if (!S) return needSong(app);
  Over& o = over();
  if (o.measuring) return;
  if (app.arrangement()->playing()) { app.ui().notify("Stop first: the song is measured while nothing plays.", 2); return; }
  o.measuring = true;
  AppCore* ap = &app;
  app.ui().notify("Measuring the energy over the song…", 0);
  std::vector<std::string> own = playingTracks(*S);
  MixStore::of(app).pass(0, songEndBeat(*S), "the whole song", [ap, then, own](MixStore::Snap m, bool again) {
    Over& o = over();
    o.measuring = false;
    if (!m) { ap->ui().notify(again ? "Measuring stopped because the song played or changed." : "The song could not be measured.", 2); return; }
    const int mi = m->find("@master");
    if (mi < 0) return;
    const al::mm::Track& M = m->r.tracks[mi];
    const double bar = 240 / m->bpm;
    const int n = (int)std::floor(m->r.seconds / bar + 1e-6);
    auto level = [&](const al::mm::Track& t, int b) {  // dB over bar b, after the fader
      double s = 0;
      int c = 0;
      for (size_t i = (size_t)(b * bar / al::mm::kPowSec); i < std::min(t.powOut.size(), (size_t)((b + 1) * bar / al::mm::kPowSec)); ++i) { s += t.powOut[i]; ++c; }
      return c && s > 0 ? 10 * std::log10(s / c / 2) : -140.0;
    };
    o.from = 0;
    o.segBeats = 4;
    o.energy.clear();
    o.count.clear();
    o.bright.clear();
    double mc = 1;
    std::vector<double> db;
    for (int b = 0; b < n; ++b) {
      db.push_back(level(M, b));
      int c = 0;
      for (auto& id : own) { const int k = m->find(id); c += k >= 0 && level(m->r.tracks[k], b) > -50; }
      o.count.push_back(c);
      mc = std::max(mc, (double)c);
      double num = 0, den = 0;
      for (int s = (int)(b * bar / al::mm::kSpecSec); s < std::min(M.specs(), (int)((b + 1) * bar / al::mm::kSpecSec)); ++s)
        for (int q = 0; q < al::mm::kBandsN; ++q) { const double a = std::pow(10, M.mid[(size_t)s * al::mm::kBandsN + q] / 20); num += a * al::mm::bandHz(q + 0.5); den += a; }
      o.bright.push_back(den > 1e-9 ? num / den : 0);
    }
    for (int b = 0; b < n; ++b)
      o.energy.push_back(std::clamp(0.6 * std::clamp((db[b] + 48) / 42, 0.0, 1.0) + 0.25 * o.count[b] / mc +
                                    0.15 * std::clamp(std::log2(std::max(1.0, o.bright[b]) / 200) / 6, 0.0, 1.0), 0.0, 1.0));
    redraw(*ap);
    if (then) then();
  }, "", true);
}

// ---------------------------------------------------------------- draw your energy line
class ArcView : public View {
 public:
  explicit ArcView(AppCore& app) : fApp(app) { height(180); }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect r = bounds();
    c->drawRoundRect(r, 6, 6, fillP(x.th.display));
    song::Song* S = songOf(fApp);
    if (!S) return;
    const double end = songEndBeat(*S);
    // the measured energy
    Over& o = over();
    auto Y = [&](double v) { return r.height() - 8 - (float)v * (r.height() - 16); };
    if (!o.energy.empty()) {
      SkPath p;
      for (size_t i = 0; i < o.energy.size(); ++i) {
        const float xx = (float)((o.from + (i + 0.5) * o.segBeats) / end) * r.width();
        if (!i) p.moveTo(xx, Y(o.energy[i])); else p.lineTo(xx, Y(o.energy[i]));
      }
      c->drawPath(p, lineP(withAlpha(x.th.accent, 0.9f), 2));
    }
    auto t = fDraw.empty() ? target(*S) : fDraw;
    if (!t.empty()) {
      SkPath p;
      for (size_t i = 0; i < t.size(); ++i) {
        const float xx = (float)i / (t.size() - 1) * r.width();
        if (!i) p.moveTo(xx, Y(t[i])); else p.lineTo(xx, Y(t[i]));
      }
      c->drawPath(p, lineP(x.th.warn, 2));
    }
    for (auto& sec : S->sections) {
      const float xx = (float)(sec.start / end) * r.width();
      c->drawLine(xx, 0, xx, r.height(), lineP(withAlpha(x.th.ink, 0.15f), 1));
      drawText(c, x, sec.name, xx + 3, 12, 10, withAlpha(x.th.ink, 0.6f));
    }
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    song::Song* S = songOf(fApp);
    if (!S) return false;
    if (e.kind == PointerEvent::Down && e.button == 0) {
      fDraw = target(*S);
      if (fDraw.size() != 64) fDraw.assign(64, 0.5);
      fLast = -1;
    }
    if ((e.kind == PointerEvent::Down && e.button == 0) || (e.kind == PointerEvent::Move && !fDraw.empty())) {
      const int i = std::clamp((int)std::lround(p.x() / std::max(1.f, bounds().width()) * 63), 0, 63);
      const double v = std::clamp(1.0 - (p.y() - 8) / std::max(1.f, bounds().height() - 16), 0.0, 1.0);
      if (fLast >= 0) {  // fill the cells between two pointer points
        for (int k = std::min(fLast, i); k <= std::max(fLast, i); ++k)
          fDraw[k] = fLast == i ? v : fLastV + (v - fLastV) * (double)(k - fLast) / (i - fLast);
      } else fDraw[i] = v;
      fLast = i;
      fLastV = v;
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Up && !fDraw.empty()) {
      setTarget(fApp, fDraw);
      fDraw.clear();
      return true;
    }
    return e.kind == PointerEvent::Down;
  }
  static void setTarget(AppCore& app, const std::vector<double>& t) {
    song::Song* S = songOf(app);
    if (!S) return;
    std::vector<Value> v;
    for (double d : t) v.push_back(Value::num(std::round(d * 1000) / 1000));
    S->setSongKey("eArc", fm::makeArr(std::move(v)));
    app.arrangement()->edited(false);
    over().arc = true;
    redraw(app);
  }

 private:
  AppCore& fApp;
  std::vector<double> fDraw;
  int fLast = -1;
  double fLastV = 0;
};

void openDrawArc(AppCore& app) {
  if (!songOf(app)) return needSong(app);
  AppCore* ap = &app;
  Sheet* sh = openSheet(app, "drawArc", std::make_unique<Sheet>("Draw your energy line", 620));
  auto* v = sh->body->add<ArcView>(app);
  View* r = sh->body->add<View>();
  r->row().gap(6);
  r->add<ui::Button>("Clear", [ap, v] {
    if (song::Song* S = songOf(*ap)) { S->setSongKey("eArc", Value()); ap->arrangement()->edited(false); }
    v->invalidate();
    redraw(*ap);
  });
  r->add<ui::Button>("Measure again", [ap, v] { measureArc(*ap, [v] { v->invalidate(); }); });
  sh->note->setText("Drag the energy you want over the song (amber). The song's measured energy is the blue line; on the arrangement the "
                    "parts that fall short of your line are marked red.");
  over().arc = true;
  if (over().energy.empty()) measureArc(app, [v] { v->invalidate(); });
  redraw(app);
}

// ---------------------------------------------------------------- phrases and the DJ check
void fillPhrases(AppCore& app, Sheet* sh) {
  AppCore* ap = &app;
  sh->body->clearChildren();
  song::Song* S = songOf(app);
  if (!S) return;
  Over& o = over();
  View* r = sh->body->add<View>();
  r->row().alignItems(1).gap(6);
  r->add<ui::Label>("Phrase", 1, ui::Label::Mut);
  for (int L : {8, 16, 32}) {
    auto* b = r->add<ui::Button>(std::to_string(L) + " bars", [ap, sh, L] { over().len = L; fillPhrases(*ap, sh); redraw(*ap); });
    b->setOn(o.len == L);
  }
  r->add<ui::Label>("first line at bar", 1, ui::Label::Mut);
  auto* f = r->add<ui::NumberField>(o.off + 1, 1, 64, "", 0);
  f->step = 1;
  f->onChange = [ap, sh](double v) { over().off = (int)std::lround(v) - 1; fillPhrases(*ap, sh); redraw(*ap); };
  for (auto& c : phraseChecks(*S, o.len, o.off)) {
    View* row = sh->body->add<View>();
    row->add<ui::Label>(std::string(c.ok ? "\xE2\x9C\x93 " : "\xE2\x9C\x97 ") + c.what, 2, c.ok ? ui::Label::Ink : ui::Label::Accent, 600);
    row->add<ui::Label>(c.why, 1, ui::Label::Mut);
  }
  sh->note->setText("Phrase lines show on the arrangement while this window is open (every fourth one thicker).");
}

// ---------------------------------------------------------------- the build designer
struct BuildOpts { bool roll = true, swell = true; int pitch = 38; };
BuildOpts& buildOpts() { static BuildOpts b; return b; }
bool buildRange(AppCore& app, double& a, double& b) {
  song::Song* S = songOf(app);
  if (!S) return false;
  if (S->loopOn && S->loopB > S->loopA) { a = S->loopA; b = S->loopB; return true; }
  b = std::max(32.0, std::ceil(app.arrangement()->cursor() / 4 - 1e-9) * 4);
  a = b - 32;
  return true;
}
}  // namespace

// the roll's notes over `len` beats: quarters, then eighths, sixteenths and thirty-seconds, louder toward the drop
std::vector<RollNote> rollPlan(double len, int pitch) {
  std::vector<RollNote> v;
  const double parts[4][2] = {{0, 1}, {0.5, 0.5}, {0.75, 0.25}, {0.875, 0.125}};  // where each speed starts, its step
  for (int k = 0; k < 4; ++k) {
    const double s0 = parts[k][0] * len, s1 = k < 3 ? parts[k + 1][0] * len : len, st = parts[k][1];
    for (double s = s0; s < s1 - 1e-9; s += st) {
      v.push_back({s, std::min(st * 0.9, 0.25), 0.35 + 0.6 * s / std::max(1e-9, len), pitch});
    }
  }
  return v;
}

bool buildIt(AppCore& app) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = songOf(app);
  double a, b;
  if (!S || !buildRange(app, a, b)) { needSong(app); return false; }
  const int t = A->selTrack;
  if (t < 0 || t >= (int)S->tracks.size() || S->tracks[t].bus || S->tracks[t].group || S->tracks[t].kind == "audio") {
    app.ui().notify("Select the instrument track for the roll (a drum kit) first.", 2);
    return false;
  }
  for (auto& c : S->tracks[t].clips)
    if (c.start < b - 1e-9 && c.start + c.len > a + 1e-9 && buildOpts().roll) {
      app.ui().notify("That track already plays in the build: pick a free track for the roll, or turn the roll off.", 2);
      return false;
    }
  BuildOpts& o = buildOpts();
  const size_t before = S->history().undoSteps().size();
  if (o.roll) {
    std::string id = S->addMidiClip(t, a, b - a);
    std::vector<song::Song::ENote> ns;
    for (auto& r : rollPlan(b - a, o.pitch)) { song::Song::ENote n; n.s = r.s; n.l = r.l; n.v = r.v; n.p = r.p; ns.push_back(n); }
    if (id.empty() || !S->setClipNotes(id, ns, false, "Snare roll")) return false;
  }
  if (o.swell) {
    const bool lo = S->loopOn;
    const double la = S->loopA, lb = S->loopB;
    S->loopOn = true; S->loopA = a; S->loopB = b;
    autoRange(app, "swell");
    S->loopOn = lo; S->loopA = la; S->loopB = lb;
  }
  S->squashSince(before, "Build designer");
  A->edited(true);
  char m[96];
  std::snprintf(m, sizeof m, "Build from bar %d to the drop at bar %d (one undo step)", (int)(a / 4) + 1, (int)(b / 4) + 1);
  app.ui().notify(m, 1);
  return true;
}

namespace {
void openBuild(AppCore& app) {
  if (!songOf(app)) return needSong(app);
  AppCore* ap = &app;
  Sheet* sh = openSheet(app, "build", std::make_unique<Sheet>("Build designer", 440));
  BuildOpts& o = buildOpts();
  auto row = [&](const char* text, bool on, std::function<void(bool)> f) {
    View* r = sh->body->add<View>();
    r->row().alignItems(1).gap(8);
    r->add<ui::Toggle>(on, std::move(f));
    r->add<ui::Label>(text, 2, ui::Label::Lab)->grow();
  };
  row("Snare roll: quarters to thirty-seconds, louder toward the drop", o.roll, [](bool v) { buildOpts().roll = v; });
  row("Volume swell on that track", o.swell, [](bool v) { buildOpts().swell = v; });
  View* r = sh->body->add<View>();
  r->row().alignItems(1).gap(8);
  r->add<ui::Label>("Roll note", 2, ui::Label::Lab);
  auto* p = r->add<ui::NumberField>(o.pitch, 24, 96, "", 0);
  p->step = 1;
  p->onChange = [](double v) { buildOpts().pitch = (int)std::lround(v); };
  r->add<View>()->grow();
  r->add<ui::Button>("Build it", [ap] { buildIt(*ap); });
  double a, b;
  buildRange(app, a, b);
  char m[160];
  std::snprintf(m, sizeof m, "The build runs %s: bars %d to %d, the drop at bar %d. The roll goes on the selected track.",
                songOf(app)->loopOn ? "over the loop" : "over the 8 bars before the playhead", (int)(a / 4) + 1, (int)(b / 4), (int)(b / 4) + 1);
  sh->note->setText(m);
}

}  // namespace

std::string kickBassVerdict(double kickHz, double bassHz, double* fixSemis) {
  if (fixSemis) *fixSemis = 0;
  if (kickHz <= 0 || bassHz <= 0) return "Can't hear a clear pitch in one of them.";
  double kc, bc;
  const std::string kn = noteName(kickHz, &kc), bn = noteName(bassHz, &bc);
  const double semis = 12 * std::log2(kickHz / bassHz);
  double d = std::fmod(semis, 12.0);
  if (d < -6) d += 12;
  if (d > 6) d -= 12;
  // in tune: the same note (any octave), a fifth or a fourth away, within 30 cents
  for (double ok : {0.0, 7.0, -5.0, 5.0, -7.0})
    if (std::fabs(d - ok) < 0.3) return "In tune: the kick's " + kn + " sits with the bass's " + bn + ".";
  if (fixSemis) *fixSemis = -d;
  char b[160];
  std::snprintf(b, sizeof b, "Out of tune: the kick is %s, the bass %s. Tune the kick %+.2f semitones to land on the bass's note.", kn.c_str(), bn.c_str(), -d);
  return b;
}

namespace {
// ---------------------------------------------------------------- guided tour
struct TourStep { const char* title; const char* body; const char* cmd; };
const TourStep kTour[] = {
    {"Play and the clock", "Space plays and stops. The clock and the tempo are at the top; click the tempo to type a new one, or tap it.", "transport.play"},
    {"Tracks and clips", "Each row is a track. Double-click an empty part of a track to make a clip; drag clips to move them, Shift-drag to copy.", nullptr},
    {"The piano roll", "Double-click a MIDI clip (or use this button) to edit its notes: draw, slice, quantize, chance.", "view.pianoRoll"},
    {"Devices", "Instruments and effects of the selected track sit in the devices dock at the bottom.", "view.devices"},
    {"The browser", "Instruments, effects and samples come from the browser drawer: drag one onto a track, or double-click.", "view.instrumentBrowser"},
    {"The Mixer", "Levels, pan, sends and routing for every track.", "view.mixer"},
    {"Every command", "The command palette finds every command by name, with its key.", "help.palette"},
    {"Lessons", "Short lessons that check your song while you work. Have fun!", "help.lessons"},
};
constexpr int kTourN = (int)(sizeof kTour / sizeof kTour[0]);
int& tourAt() { static int i = 0; return i; }

void fillTour(AppCore& app, Sheet* sh) {
  AppCore* ap = &app;
  sh->body->clearChildren();
  const int i = std::clamp(tourAt(), 0, kTourN - 1);
  const TourStep& s = kTour[i];
  sh->body->add<ui::Label>(std::to_string(i + 1) + " of " + std::to_string(kTourN) + " · " + s.title, 3, ui::Label::Ink, 600);
  sh->body->add<ui::Label>(s.body, 2, ui::Label::Lab)->lines(4);
  View* r = sh->body->add<View>();
  r->row().gap(6);
  if (i > 0) r->add<ui::Button>("Back", [ap, sh] { --tourAt(); fillTour(*ap, sh); });
  if (s.cmd) {
    std::string c = s.cmd;
    r->add<ui::Button>("Show me", [ap, c] { ap->frame().cmds.run(c); });
  }
  r->add<View>()->grow();
  if (i + 1 < kTourN) r->add<ui::Button>("Next", [ap, sh] { ++tourAt(); fillTour(*ap, sh); });
  else r->add<ui::Button>("Done", [sh] { sh->close(); });
}
}  // namespace

void installViews(AppCore& app, Reg& C) {
  AppCore* ap = &app;
  ui::ArrangeScreen* A = app.arrangement();
  frame::Prefs& P = app.frame().prefs;
  frame::Prefs* pp = &P;
  A->timelineOver = [ap](SkCanvas* c, const SkRect& r, double x0, double ppb) {
    Over& o = over();
    if (!o.phrases && !o.arc) return;
    if (o.phrases && !findSheet("phrases")) o.phrases = false;
    song::Song* S = songOf(*ap);
    if (!S) return;
    const ui::Theme& th = ap->ui().theme();
    paintOver(*S, c, r, x0, ppb, th.accent, th.warn);
  };

  C("arr.phrases", "Phrases and DJ check", "Arrange", "phrase dj mix intro outro 8 16 32 bars", [ap] {
    if (!songOf(*ap)) return needSong(*ap);
    Sheet* sh = openSheet(*ap, "phrases", std::make_unique<Sheet>("Phrases and DJ check", 460));
    over().phrases = true;
    fillPhrases(*ap, sh);
    redraw(*ap);
  });
  C("arr.build", "Build designer…", "Arrange", "build riser roll snare swell drop", [ap] { openBuild(*ap); });
  C("ni.energyArc", "Energy arc on / off (loudness, tracks playing and brightness over the song)", "View", "energy arc loudness intensity", [ap] {
    Over& o = over();
    o.arc = !o.arc;
    if (o.arc && o.energy.empty()) measureArc(*ap, nullptr);
    redraw(*ap);
    ap->ui().notify(o.arc ? "Energy arc on: the blue line over the song (steps: how many tracks play)" : "Energy arc off", 0);
  }, [] { return over().arc; });
  C("ni.drawArc", "Draw your energy line", "View", "energy target draw arc", [ap] { openDrawArc(*ap); });
  P.define("view.harmonicRuler", Json(false));
  spectral::noteRuler() = P.flag("view.harmonicRuler");
  C("ni.harmonicRuler", "Harmonic ruler on / off (note names along every spectrum view)", "View", "note names spectrum ruler", [ap, pp] {
    const bool v = !pp->flag("view.harmonicRuler");
    pp->set("view.harmonicRuler", Json(v));
    spectral::noteRuler() = v;
    ap->ui().notify(v ? "Harmonic ruler on: note names along the Spectrum view" : "Harmonic ruler off", 0);
  }, [pp] { return pp->flag("view.harmonicRuler"); });
  C("help.tour", "Guided tour", "Help", "tour tutorial start help welcome", [ap] {
    tourAt() = 0;
    fillTour(*ap, openSheet(*ap, "tour", std::make_unique<Sheet>("Tour", 420)));
  });
}

}  // namespace fn::rest
