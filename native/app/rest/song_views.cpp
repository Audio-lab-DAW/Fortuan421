// Fortuan Native (task NGP7 part B): views over the whole song: phrases and the DJ check (arr.phrases), the build
// designer (arr.build), the energy arc and the drawn target line (ni.energyArc, ni.drawArc), the frequency map
// (ni.freqMap), the kick and bass lab (ni.kickBass), the level journey (ni.levelJourney), the harmonic ruler
// (ni.harmonicRuler) and the guided tour (help.tour).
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

// measure the whole song: the mix and each track, one bar per segment
void measureArc(AppCore& app, std::function<void()> then) {
  song::Song* S = songOf(app);
  if (!S) return needSong(app);
  Over& o = over();
  if (o.measuring) return;
  o.measuring = true;
  const double end = songEndBeat(*S);
  auto ids = playingTracks(*S);
  std::vector<RenderReq> reqs{{mixScene(*S), renderDir() + "/arc-mix.wav", 0, end, 0, 24000}};
  for (size_t i = 0; i < ids.size(); ++i) reqs.push_back({trackScene(*S, ids[i]), renderDir() + "/arc-" + std::to_string(i) + ".wav", 0, end, 0, 24000, ids[i]});
  AppCore* ap = &app;
  app.ui().notify("Measuring the energy over the song…", 0);
  const double spb = 60.0 / std::max(1.0, S->bpm);
  renderAll(app, std::move(reqs), [ap, then, spb](std::vector<std::string> got) {
    background(*ap, [ap, then, spb, got]() -> std::function<void()> {
      ai::Audio mix;
      if (got.empty() || !loadWav(got[0], mix)) return [ap] { over().measuring = false; ap->ui().notify("The render failed.", 3); };
      std::vector<ai::Audio> st(got.size() - 1);
      for (size_t i = 1; i < got.size(); ++i) loadWav(got[i], st[i - 1]);
      auto e = std::make_shared<Energy>(energyCurve(mix, st, 4 * spb));
      return [ap, then, e] {
        Over& o = over();
        o.measuring = false;
        double mc = 1;
        for (double v : e->count) mc = std::max(mc, v);
        o.from = 0;
        o.segBeats = 4;
        o.count = e->count;
        o.bright = e->bright;
        o.energy.clear();
        for (size_t i = 0; i < e->db.size(); ++i)
          o.energy.push_back(std::clamp(0.6 * std::clamp((e->db[i] + 48) / 42, 0.0, 1.0) + 0.25 * e->count[i] / mc +
                                        0.15 * std::clamp(std::log2(std::max(1.0, e->bright[i]) / 200) / 6, 0.0, 1.0), 0.0, 1.0));
        redraw(*ap);
        if (then) then();
      };
    });
  });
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
    // each part's name in the room up to the next part (task CTX: the names lay over each other)
    const SkFont f = x.text.inter(400, 10);
    auto wide = [&](const std::string& s) { return f.measureText(s.data(), s.size(), SkTextEncoding::kUTF8); };
    for (auto& sec : S->sections) {
      const float xx = (float)(sec.start / end) * r.width();
      float next = r.width();
      for (auto& o2 : S->sections)
        if (o2.start > sec.start) next = std::min(next, (float)(o2.start / end) * r.width());
      c->drawLine(xx, 0, xx, r.height(), lineP(withAlpha(x.th.ink, 0.15f), 1));
      const float room = next - xx - 6;
      std::string name = sec.name;
      if (wide(name) > room) {
        while (!name.empty() && wide(name + "\xE2\x80\xA6") > room) {
          do name.pop_back(); while (!name.empty() && (name.back() & 0xC0) == 0x80);  // whole UTF-8 characters
          if (!name.empty() && (unsigned char)name.back() >= 0xC0) name.pop_back();
        }
        if (name.empty()) continue;
        name += "\xE2\x80\xA6";
      }
      drawText(c, x, name, xx + 3, 12, 10, withAlpha(x.th.ink, 0.6f));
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

// ---------------------------------------------------------------- frequency map
SkColor trackColor(int i) {
  static const SkColor pal[] = {0xff6fa8ff, 0xffffb15c, 0xff6fe0a0, 0xffff6f91, 0xffc59bff, 0xfff2e35a, 0xff5ce1e6, 0xffff8f6b, 0xff9be35a, 0xffe08fd6};
  return pal[i % 10];
}
void openFreqMap(AppCore& app) {
  song::Song* S = songOf(app);
  if (!S) return needSong(app);
  AppCore* ap = &app;
  Sheet* sh = openSheet(app, "freqMap", std::make_unique<Sheet>("Frequency map", 660));
  auto ids = playingTracks(*S);
  double a, b;
  std::string what;
  analysisRange(*S, a, b, &what);
  sh->note->setText("Rendering each track over " + what + "…");
  std::vector<RenderReq> reqs;
  for (size_t i = 0; i < ids.size(); ++i) reqs.push_back({trackScene(*S, ids[i]), renderDir() + "/fm-" + std::to_string(i) + ".wav", a, b, 0, 24000, ids[i]});
  renderAll(app, std::move(reqs), [ap, sh, ids, what](std::vector<std::string> got) {
    background(*ap, [ap, sh, ids, what, got]() -> std::function<void()> {
    std::vector<ai::Audio> st(got.size());
    for (size_t i = 0; i < got.size(); ++i) loadWav(got[i], st[i]);
    double secs = 0;
    for (auto& s : st) secs = std::max(secs, s.seconds());
    auto map = std::make_shared<FreqMap>(freqMap(st, std::max(0.25, secs / 160), 40));
    return [ap, sh, ids, what, map] {
    if (findSheet("freqMap") != sh) return;
    song::Song* S = songOf(*ap);
    if (!S) return;
    sh->body->add<Paint>([map](SkCanvas* c, const SkRect& r, const Ctx& x) {
      c->drawRoundRect(r, 6, 6, fillP(x.th.display));
      if (!map->nt) return;
      const float cw = r.width() / map->nt, ch = (r.height() - 14) / map->nb;
      for (int t = 0; t < map->nt; ++t)
        for (int bnd = 0; bnd < map->nb; ++bnd) {
          const size_t k = (size_t)t * map->nb + bnd;
          if (map->own[k] < 0) continue;
          const float al = std::clamp((map->lvl[k] + 80) / 60, 0.08f, 1.f);
          c->drawRect(SkRect::MakeXYWH(t * cw, r.height() - 14 - (bnd + 1) * ch, cw + 0.5f, ch + 0.5f), fillP(withAlpha(trackColor(map->own[k]), al)));
        }
      for (double hz : {50.0, 100.0, 250.0, 500.0, 1000.0, 2500.0, 5000.0, 10000.0}) {
        const float y = r.height() - 14 - (float)(std::log(hz / 30) / std::log(16000.0 / 30)) * (r.height() - 14);
        c->drawLine(0, y, r.width(), y, lineP(withAlpha(x.th.ink, 0.12f), 1));
        drawText(c, x, hz >= 1000 ? std::to_string((int)(hz / 1000)) + "k" : std::to_string((int)hz), 3, y - 2, 9, withAlpha(x.th.ink, 0.6f));
      }
    }, 280);
    View* leg = nullptr;
    for (size_t i = 0; i < ids.size(); ++i) {
      if (i % 7 == 0) { leg = sh->body->add<View>(); leg->row().gap(10); }  // seven names a row
      const int ti = S->trackIndex(ids[i]);
      auto* l = leg->add<ui::Label>("\xE2\x96\xA0 " + (ti >= 0 ? S->tracks[ti].name : ids[i]), 1, ui::Label::Custom);
      l->setColor(trackColor((int)i));
    }
    sh->note->setText("Each cell: the track with the most energy in that band at that time (brighter = louder), over " + what + ".");
    };
    });
  });
}

// ---------------------------------------------------------------- kick and bass lab
int findTrack(const song::Song& s, std::initializer_list<const char*> words, std::initializer_list<const char*> notWords) {
  for (size_t i = 0; i < s.tracks.size(); ++i) {
    if (s.tracks[i].bus || s.tracks[i].group || s.tracks[i].clips.empty()) continue;
    std::string n = s.tracks[i].name;
    for (auto& ch : n) ch = (char)std::tolower((unsigned char)ch);
    bool bad = false;
    for (auto* w : notWords) bad = bad || n.find(w) != std::string::npos;
    if (bad) continue;
    for (auto* w : words) if (n.find(w) != std::string::npos) return (int)i;
  }
  return -1;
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
void openKickBass(AppCore& app) {
  song::Song* S = songOf(app);
  if (!S) return needSong(app);
  const int k = findTrack(*S, {"kick", "bd", "bassdrum", "bass drum"}, {}), bs = findTrack(*S, {"bass", "sub", "808"}, {"drum", "kick"});
  if (k < 0 || bs < 0) { app.ui().notify("Name the tracks Kick and Bass (or Sub / 808) so the lab finds them.", 2); return; }
  AppCore* ap = &app;
  Sheet* sh = openSheet(app, "kickBass", std::make_unique<Sheet>("Kick and bass lab", 460));
  double a, b;
  std::string what;
  analysisRange(*S, a, b, &what);
  sh->note->setText("Listening to " + S->tracks[k].name + " and " + S->tracks[bs].name + " over " + what + "…");
  const std::string kn = S->tracks[k].name, bn = S->tracks[bs].name;
  renderAll(app, {{trackScene(*S, S->tracks[k].id), renderDir() + "/kb-kick.wav", a, b, 0, 48000, S->tracks[k].id},
                  {trackScene(*S, S->tracks[bs].id), renderDir() + "/kb-bass.wav", a, b, 0, 48000, S->tracks[bs].id}},
            [ap, sh, kn, bn](std::vector<std::string> got) {
              background(*ap, [sh, kn, bn, got]() -> std::function<void()> {
              ai::Audio ka, ba;
              if (got.size() < 2 || !loadWav(got[0], ka) || !loadWav(got[1], ba))
                return [sh] { if (findSheet("kickBass") == sh) sh->note->setText("The render failed."); };
              const double kh = fundamentalHz(ka, 30, 120), bh = fundamentalHz(ba, 30, 250);
              return [sh, kn, bn, kh, bh] {
              if (findSheet("kickBass") != sh) return;
              double kc = 0, bc = 0;
              char l1[96], l2[96];
              noteName(kh, &kc);
              std::snprintf(l1, sizeof l1, "%s: %.1f Hz = %s (%+.0f cents)", kn.c_str(), kh, noteName(kh).c_str(), kc);
              noteName(bh, &bc);
              std::snprintf(l2, sizeof l2, "%s: %.1f Hz = %s (%+.0f cents)", bn.c_str(), bh, noteName(bh).c_str(), bc);
              sh->body->add<ui::Label>(l1, 2, ui::Label::Ink, 600);
              sh->body->add<ui::Label>(l2, 2, ui::Label::Ink, 600);
              sh->body->add<ui::Label>(kickBassVerdict(kh, bh, nullptr), 2, ui::Label::Lab)->lines(3);
              sh->note->setText("The strongest low pitch of each, over the loudest 0.4 s.");
              };
              });
            });
}

// ---------------------------------------------------------------- level journey
void openJourney(AppCore& app) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = songOf(app);
  if (!S) return needSong(app);
  const int t = A->selTrack;
  if (t < 0 || t >= (int)S->tracks.size() || S->tracks[t].clips.empty()) { app.ui().notify("Select a track with clips first.", 2); return; }
  const song::Track& T = S->tracks[t];
  AppCore* ap = &app;
  Sheet* sh = openSheet(app, "journey", std::make_unique<Sheet>("Level journey · " + T.name, 460));
  double a, b;
  std::string what;
  analysisRange(*S, a, b, &what);
  std::vector<RenderReq> reqs;
  std::vector<std::string> names{"Into the devices"};
  for (size_t k = 0; k <= T.fx.size(); ++k) {
    reqs.push_back({trackScene(*S, T.id, (int)k), renderDir() + "/lj-" + std::to_string(k) + ".wav", a, b, 0, 24000, T.id});
    if (k) names.push_back("after " + T.fx[k - 1].type + (T.fx[k - 1].on ? "" : " (off)"));
  }
  sh->note->setText("Rendering the track after each device (" + std::to_string(reqs.size()) + " renders over " + what + ")…");
  renderAll(app, std::move(reqs), [ap, sh, names](std::vector<std::string> got) {
    background(*ap, [sh, names, got]() -> std::function<void()> {
    auto rows = std::make_shared<std::vector<std::pair<double, double>>>();  // peak, rms dB
    for (auto& g : got) {
      ai::Audio au;
      if (!loadWav(g, au)) { rows->push_back({-120, -120}); continue; }
      float pk = 0;
      for (auto& c : au.ch) for (float v : c) pk = std::max(pk, std::fabs(v));
      std::vector<float> m = ai::mono(au);
      rows->push_back({pk > 0 ? 20 * std::log10((double)pk) : -120, ai::rmsDb(m.data(), m.size())});
    }
    return [sh, names, rows] {
    if (findSheet("journey") != sh) return;
    auto nm = std::make_shared<std::vector<std::string>>(names);
    sh->body->add<Paint>([rows, nm](SkCanvas* c, const SkRect& r, const Ctx& x) {
      const float rh = 26;
      for (size_t i = 0; i < rows->size(); ++i) {
        const float y = i * rh;
        auto W = [&](double db) { return (float)std::clamp((db + 60) / 66, 0.0, 1.0) * (r.width() - 200); };
        const double pk = (*rows)[i].first, rm = (*rows)[i].second;
        c->drawRoundRect(SkRect::MakeXYWH(150, y + 6, r.width() - 200, 12), 3, 3, fillP(x.th.display));
        c->drawRoundRect(SkRect::MakeXYWH(150, y + 6, W(rm), 12), 3, 3, fillP(withAlpha(x.th.accent, 0.8f)));
        c->drawRect(SkRect::MakeXYWH(150 + W(pk) - 1, y + 4, 2, 16), fillP(pk > -0.1 ? x.th.warn : x.th.ink));
        drawText(c, x, i < nm->size() ? (*nm)[i] : "", 0, y + 17, 11, x.th.lab);
        char b[32];
        std::snprintf(b, sizeof b, "%.1f / %.1f", rm, pk);
        drawText(c, x, b, r.width(), y + 17, 11, x.th.mut, true);
      }
    }, 26.f * rows->size() + 4);
    sh->note->setText("Bars: loudness (RMS dB); tick: peak (dBFS). A device that changes the level a lot is worth a look.");
    };
    });
  });
}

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
  C("ni.freqMap", "Frequency map of the whole song", "View", "frequency map masking spectrum tracks", [ap] { openFreqMap(*ap); });
  C("ni.kickBass", "Kick and bass lab (is the kick in tune with the bass?)", "View", "kick bass tune pitch low end", [ap] { openKickBass(*ap); });
  C("ni.levelJourney", "Level journey of the selected track (level after each device)", "View", "gain staging level device chain",
    [ap] { openJourney(*ap); });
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
