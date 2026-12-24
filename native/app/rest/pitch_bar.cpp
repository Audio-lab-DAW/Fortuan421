// Fortuan Native: the Pitch tool on the clip (see pitch_bar.h).
#include "rest/pitch_bar.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "arrange/audio_bar.h"
#include "arrange/draw_util.h"
#include "clipfx/audio.h"
#include "clipfx/pitch.h"
#include "clipfx/settings.h"
#include "include/core/SkPath.h"
#include "include/effects/SkDashPathEffect.h"
#include "json.h"
#include "pianoroll/note_ops.h"
#include "pianoroll/pic_look.h"
#include "pianoroll/piano_roll.h"
#include "rest/analysis.h"
#include "rest/rest_util.h"
#include "yoga/Yoga.h"

namespace fn::rest {

using fm::Value;
using namespace fn::ui;
using MenuItem = fn::ui::MenuItem;

namespace {
constexpr float kBarH = 30, kHead = 16, kKeys = 44, kTall = 340;
const char* const kNames[12] = {"C", "C♯", "D", "E♭", "E", "F", "F♯", "G", "A♭", "A", "B♭", "B"};
const double kNone = std::numeric_limits<double>::quiet_NaN();
double r3(double v) { return std::round(v * 1e3) / 1e3; }
double r4(double v) { return std::round(v * 1e4) / 1e4; }
bool black(int m) { const int p = ((m % 12) + 12) % 12; return p == 1 || p == 3 || p == 6 || p == 8 || p == 10; }
std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
std::string fmt(const char* f, double v) { char t[48]; std::snprintf(t, sizeof t, f, v); return t; }
// "A4 +12 ct"
std::string pitchText(double v) {
  const int m = (int)std::lround(v), ct = (int)std::lround((v - m) * 100);
  return pr::noteName(m) + (ct ? (ct > 0 ? " +" : " −") + std::to_string(std::abs(ct)) + " ct" : "");
}
al::aj::CpeNote engineNote(const PeNote& n, double p, double scale) {
  al::aj::CpeNote e{n.s * scale, n.e * scale, p, n.d, n.dr, n.vb, n.fm, n.g};
  e.hasPl = !n.pl.empty();
  e.pl = n.pl;
  return e;
}
}  // namespace

PitchBar::PitchBar(AppCore& app, ArrangeScreen* s) : fApp(app), fS(s) {
  row().alignItems(1).gap(4).padding(4, 6);
  height(kBarH);
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  outset = 6;
  setHidden(true);
  auto pill = [this](const char* text, bool drop, const char* tip, std::function<void()> run) {
    PicPill* b = add<PicPill>(Ic::None, text, drop, std::move(run));
    b->tip = tip;
    fPills.push_back(b);
    return b;
  };
  auto sep = [this] { fSeps.push_back(add<PicSep>()); };
  auto list = [this](PicPill* b, std::vector<MenuItem> items) {
    const SkRect r = b->winRect();
    if (window()) openMenu(*window(), std::move(items), {r.left(), r.bottom() + 4});
  };
  fWait = add<Label>("Finding the notes…", 2, Label::Custom, 600);
  fWait->colorFn = [](const Theme& t) { return t.flat ? t.lab : kPillInk; };
  fWait->lines(1).shrink(0);
  fPitchB = pill("Pitch", false, "Drag a note up or down to retune it, sideways to move it in time, its ends to make it shorter or longer (Alt = free)", [this] { setMode(Mode::Pitch); });
  fSnapB = pill("Snap: C chromatic", true, "Pull notes onto the key (the note editor's key unless you pick one)", nullptr);
  fSnapB->onClick = [this, list] { list(fSnapB, snapMenu()); };
  fFlatB = pill("Flatten drift", false, "Takes the slow wandering out of the pitch inside each note (vibrato stays)", [this] { flatten(); });
  fVibB = pill("Vibrato 100%", true, "How much of the sung vibrato stays", nullptr);
  fVibB->onClick = [this, list] { list(fVibB, vibratoMenu()); };
  fPenB = pill("Pen", false, "Draw the pitch line inside a note by hand (Alt + drag rubs it out)", [this] { setMode(Mode::Pen); });
  fFormB = pill("Formant", false, "Drag a note up or down to change its voice colour (formant), pitch stays", [this] { setMode(Mode::Formant); });
  fGainB = pill("Note gain", false, "Drag a note up or down to change its loudness", [this] { setMode(Mode::Gain); });
  sep();
  pill("Split", false, "Splits the picked note at the playhead (or in the middle); double-click a note does the same where you click", [this] { split(); });
  pill("Join", false, "Joins the picked notes that follow each other", [this] { join(); });
  sep();
  fAbB = pill("A/B", false, "Hear the clip without the pitch edits", [this] { ab(); });
  fDoneB = pill("Done ✓", false, "Close the Pitch tool on this clip (Esc)", [this] { close(); });
}

void PitchBar::paint(SkCanvas* c, const Ctx&) {
  paintPicBar(c, bounds());
}

void PitchBar::say(const std::string& s) { fApp.ui().notify(s, 0); }

// ---------------------------------------------------------------------------------------------- open, close, read the audio

const song::Clip* PitchBar::clip(int* ti) const {
  song::Song* S = fS->song();
  int t, c;
  if (fId.empty() || !S || !S->findClip(fId, t, c)) return nullptr;
  if (ti) *ti = t;
  return &S->tracks[t].clips[c];
}
// the notes count in seconds of the recording (warped: of its warped sound); the song may change its tempo along the way
double PitchBar::beatAt(const song::Clip& c, double t) const {
  const song::TempoMap& T = fS->song()->tempo;
  return T.beatOf(T.secOf(c.start) - fS->song()->offSec(c) + t);
}
double PitchBar::secAt(const song::Clip& c, double beat) const { return fS->song()->offSec(c) + fS->song()->tempo.span(c.start, beat); }
std::string PitchBar::tempoOf(const song::Clip& c) const {
  return fS->song()->tempo.on() ? clipfx::tempoKey(clipfx::parseClip(fS->song()->clipValue(c.id), fS->song()->bpm, &fS->song()->tempo)) : "";
}
double PitchBar::shift() const {
  const Value cd = fS->song()->clipValue(fId).get("cd");
  return cd.get("st").num() + cd.get("ct").num() / 100;
}
float PitchBar::rowH() const {
  const float L = fS->timeline()->frame().height() > 50 ? fS->timeline()->frame().height() : 700;
  return std::round(std::min(kTall, std::max(fS->view().rowH, L * .8f)) * fS->view().scale / fScale0);
}

bool PitchBar::open(const std::string& id) {
  song::Song* S = fS->song();
  int t, ci;
  if (!S || !S->findClip(id, t, ci)) return false;
  if (S->tracks[t].clips[ci].midi || S->tracks[t].clips[ci].buf.empty()) { say("The Pitch tool works on audio clips"); return false; }
  if (id == fId) return true;
  if (PianoRoll* R = fS->pianoRoll(); R && R->isOpen() && R->inClip) R->close();  // one editor in a clip at a time
  if (fS->audioBar()) fS->audioBar()->close();
  if (fS->tool == ArrangeScreen::Tool::Warp) fS->setTool(ArrangeScreen::Tool::Pointer);
  if (fS->inClip && fS->inClip != this) fS->inClip->close();
  fS->inClip = this;
  fScale0 = fS->view().scale;
  fId = id;
  fTrack = t;
  fKey.clear();
  fA.reset();
  fSel.clear();
  fN.clear();
  fDrag = Drag::None;
  fP0 = fP1 = 0;
  fS->select({id}, false);
  fS->rowsChanged();
  // the grown track stays in view
  const float lane = fS->timeline()->frame().height(), top = fS->rowTop(t) - fS->view().y0, h = fS->rowHeight(t);
  if (lane > 50) {
    float dy = 0;
    if (top + h + kBarH + 12 > lane) dy = top + h + kBarH + 12 - lane;
    if (top - dy < 0) dy = top;
    fS->scrollBy(0, dy);
  }
  sync();
  return true;
}

void PitchBar::close() {
  if (fId.empty()) return;
  fId.clear();
  fTrack = -1;
  fDrag = Drag::None;
  fSel.clear();
  fN.clear();
  fA.reset();
  fKey.clear();
  fBusy = false;
  ++fJob;
  setHidden(true);
  fS->rowsChanged();
}

// the song changed: the notes as they are now; another part of the recording or other warp markers: read the audio again
void PitchBar::sync() {
  if (fId.empty() || (fDrag != Drag::None && fDrag != Drag::Wait)) return;
  int t;
  const song::Clip* c = clip(&t);
  if (!c || c->midi) { close(); return; }
  if (t != fTrack) { fTrack = t; fS->rowsChanged(); }
  const Value v = fS->song()->clipValue(fId), pe = v.get("cd").get("pe");
  std::vector<PeNote> N = peNotes(v);
  if (N.size() != fN.size()) fSel.clear();
  fN = std::move(N);
  fOn = !(pe.get("on").isBool() && !pe.get("on").boolean());
  const std::string k = c->buf + "|" + std::to_string(c->off) + "|" + std::to_string(c->len) + "|" + std::to_string(fS->song()->bpm) + tempoOf(*c) + "|" +
                        std::to_string(c->warpOn) + "|" + c->warpMode + "|" + (c->warpOn ? fm::json::toText(v.get("warp")) : "");
  if (k != fKey) { fKey = k; load(!pe.get("f").num(), false); }
  paintBar();
  place();
  redraw();
}

void PitchBar::load(bool find, bool again) {
  song::Song* S = fS->song();
  const song::Clip* c = clip();
  if (!c) return;
  const std::string path = S->wavPath(c->buf), id = fId;
  const clipfx::ClipJob job = clipfx::parseClip(S->clipValue(id), S->bpm, &S->tempo);
  const double a = std::max(0.0, job.offSec() - .25), b = job.offSec() + job.lenSec() + .25;
  const int n = ++fJob;
  fBusy = true;
  background(fApp, [this, path, job, a, b, n, id, find, again]() -> std::function<void()> {
    auto A = std::make_shared<PitchAudio>();
    std::vector<PeNote> found;
    std::string err;
    clipfx::Buf w;
    if (clipfx::readWav(path, w, &err) && w.frames()) {
      if (job.warp.on) w = clipfx::warpRender(w, job);
      const size_t N = w.frames(), s0 = (size_t)std::min<double>((double)N, a * w.sr), s1 = (size_t)std::min<double>((double)N, b * w.sr);
      A->sr = w.sr;
      A->s0 = (double)s0 / w.sr;
      A->dur = w.seconds();
      A->mono.assign(s1 > s0 ? s1 - s0 : 0, 0.f);
      for (auto& ch : w.ch) for (size_t i = 0; i < A->mono.size(); ++i) A->mono[i] += ch[s0 + i] / (float)w.ch.size();
      A->peaks.assign(A->mono.size() / 256 + 1, 0.f);
      for (size_t i = 0; i < A->mono.size(); ++i) A->peaks[i / 256] = std::max(A->peaks[i / 256], std::fabs(A->mono[i]));
      if (A->mono.size() >= 4096) {
        A->curve = al::aj::cpeCurve(al::aj::a2m(A->mono.data(), A->mono.size(), w.sr), (double)s0, 1, w.sr);
        if (find) for (const auto& q : al::aj::cpeSeg(A->curve)) { PeNote o; o.s = q.s; o.e = q.e; o.p = q.p; found.push_back(o); }
      }
    }
    return [this, A, found, err, n, id, find, again] {
      if (n != fJob || id != fId) return;  // closed or another clip meanwhile
      fBusy = false;
      fA = A;
      if (!err.empty()) say("Can't read the clip's audio: " + err);
      else if (find && found.empty()) say("No sung or played notes found in this clip (the Pitch tool works on one voice or instrument at a time)");
      else if (find) {
        fS->song()->editClip(id, again ? "Find the notes again" : "Find the notes", [&](Value& v) { v = peWithFound(v, found); return true; });
        fSel.clear();
        fP0 = fP1 = 0;
        fS->edited(false);
      }
      sync();
    };
  });
}

// ---------------------------------------------------------------------------------------------- geometry

float PitchBar::xOf(const song::Clip& c, double t) const { return float((beatAt(c, t) - fS->view().x0) * fS->view().ppb); }
double PitchBar::tOf(const song::Clip& c, float x) const { return secAt(c, x / fS->view().ppb + fS->view().x0); }

bool PitchBar::geo(Geo& g) const {
  int t;
  const song::Clip* c = clip(&t);
  if (!c) return false;
  const ArrView& v = fS->view();
  const float y = fS->rowTop(t) - v.y0;
  g.body = SkRect::MakeLTRB(float((c->start - v.x0) * v.ppb) + .5f, y + 1.5f + kHead, float((c->start + c->len - v.x0) * v.ppb) - .5f, y + fS->rowHeight(t) - 1.5f);
  double lo = fP0, hi = fP1;
  if (hi <= lo) {
    lo = 1e9; hi = -1e9;
    const double sh = shift();
    for (const PeNote& n : fN) { lo = std::min(lo, n.p + n.d + sh); hi = std::max(hi, n.p + n.d + sh); }
    if (lo > hi) { lo = 55; hi = 69; }
    const double span = std::max(16.0, std::ceil(hi - lo) + 6), mid = std::round((lo + hi) / 2);
    lo = mid - span / 2; hi = mid + span / 2;
  }
  g.p0 = lo;
  g.rh = std::max(1.f, g.body.height()) / (hi - lo);
  return true;
}

SkPoint PitchBar::spot(int i, double part) const {
  Geo g;
  if (!geo(g) || i < 0 || i >= (int)fN.size()) return {0, 0};
  const PeNote& n = fN[(size_t)i];
  return {xOf(*clip(), n.at(n.s + (n.e - n.s) * part)), float(g.body.bottom() - (n.p + n.d + shift() - g.p0) * g.rh)};
}

PitchBar::Hit PitchBar::hit(SkPoint p) const {
  Hit h;
  Geo g;
  const song::Clip* c = clip();
  if (!c || !geo(g)) return h;
  h.t = tOf(*c, p.x());
  h.key = p.x() < std::max(g.body.left(), 0.f) + kKeys;
  const double sh = shift();
  double best = 1e9;
  const bool pen = fMode == Mode::Pen;
  for (int i = 0; i < (int)fN.size(); ++i) {
    const PeNote& n = fN[(size_t)i];
    if (h.t < n.at(n.s) || h.t > n.at(n.e)) continue;
    const double d = std::fabs(g.body.bottom() - (n.p + n.d + sh - g.p0) * g.rh - p.y());
    if ((pen || d < std::max(g.rh * .9, 7.0)) && d < best) { best = d; h.n = i; }
  }
  if (h.n >= 0 && !pen) {
    const PeNote& n = fN[(size_t)h.n];
    const float a = xOf(*c, n.at(n.s)), b = xOf(*c, n.at(n.e));
    if (b - a >= 14) h.edge = p.x() - a < 5 ? -1 : b - p.x() < 5 ? 1 : 0;
  }
  return h;
}

void PitchBar::redraw() {
  Geo g;
  if (geo(g)) fS->timeline()->invalidate(g.body.makeOutset(3, 3));
}

PitchBar::Key PitchBar::key() const {
  const Value pe = fS->song()->clipValue(fId).get("cd").get("pe");
  PianoRoll* R = fS->pianoRoll();
  Key k{pe.get("key").isNum() ? (int)pe.get("key").num() : R ? R->root : 0, pe.get("sc").isStr() ? lower(std::string(pe.get("sc").str())) : R ? lower(R->scaleKey()) : "chromatic", 0xFFF};
  for (const pr::Scale& s : pr::scales()) if (lower(s.name) == k.scale) k.mask = s.mask;
  k.root = ((k.root % 12) + 12) % 12;
  return k;
}
std::vector<int> PitchBar::targets() const {
  std::vector<int> L(fSel.begin(), fSel.end());
  if (L.empty()) for (int i = 0; i < (int)fN.size(); ++i) L.push_back(i);
  return L;
}

// ---------------------------------------------------------------------------------------------- drawing on the clip

// a note's outline: as thick as it is loud, with rounded ends
void PitchBar::blob(SkPath& path, const song::Clip& c, const PeNote& n, float y, double rh, long fa, long fb, bool org) const {
  const al::aj::CpeCurve& A = fA->curve;
  auto X = [&](double t) { return xOf(c, org ? t : n.at(t)); };
  const float x0 = X(n.s), x1 = X(n.e), w = std::max(2.f, x1 - x0), r = std::max(.5f, std::min(float(rh * .55), w / 2));
  const long st = std::max(1L, (long)std::floor((fb - fa) / std::max(4.f, w / 3)));
  std::vector<SkPoint> bot;
  path.moveTo(x0, y);
  int k = 0;
  for (long f = fa; f <= fb; f += st, ++k) {
    const float x = X(al::aj::cpeT(A, (double)f));
    const double a = std::clamp((A.rms[(size_t)f] - (A.rmax - 40)) / 40, 0.0, 1.0), e = std::min(1.f, std::min(x - x0, x1 - x) / r);
    const float hh = std::max(2.f, float((.35 + .65 * a) * rh * .95 * std::sqrt(std::max(0.0, e))));
    path.lineTo(x, y - hh);
    bot.push_back({x, y + hh});
  }
  if (k < 2) { path.reset(); const float q = std::min(float(rh * .45), w / 2); path.addRoundRect(SkRect::MakeXYWH(x0, y - float(rh * .45), w, float(rh * .9)), q, q); return; }
  path.lineTo(x1, y);
  for (size_t i = bot.size(); i-- > 0;) path.lineTo(bot[i]);
  path.close();
}

void PitchBar::paintClip(SkCanvas* cv, const Ctx& x) {
  Geo g;
  int ti;
  const song::Clip* c = clip(&ti);
  if (!c || !geo(g)) return;
  const SkRect area = fS->timeline()->bounds();
  const float vx0 = std::max(g.body.left(), 0.f), vx1 = std::min(g.body.right(), area.width()), top = g.body.top(), bot = g.body.bottom(), rh = float(g.rh);
  if (vx1 - vx0 < 4 || bot < 0 || top > area.height()) return;
  const Theme& th = x.th;
  const SkColor col = th.trackCol(fS->song()->tracks[ti].color);
  const Key K = key();
  auto ys = [&](double m) { return float(bot - (m - g.p0) * g.rh); };
  const int m0 = (int)std::floor(g.p0), m1 = (int)std::ceil(g.p0 + (bot - top) / g.rh);
  cv->save();
  cv->clipRect(SkRect::MakeLTRB(vx0, top, vx1, bot));
  cv->drawRect(SkRect::MakeLTRB(vx0, top, vx1, bot), fillP(th.flat ? th.display : 0xff0d0f15));
  for (int m = m0; m <= m1; ++m) {
    const SkRect r = SkRect::MakeXYWH(vx0, ys(m + .5), vx1 - vx0, std::max(1.f, rh - 1));
    cv->drawRect(r, fillP(th.flat ? (black(m) ? th.display : th.bg) : black(m) ? 0xff0b0c12 : 0xff12141b));
    if (((m % 12) + 12) % 12 == K.root) cv->drawRect(r, fillP(th.flat ? withAlpha(th.accent, 0.14f) : 0x1a63ccff));
  }
  const ArrView& v = fS->view();
  const double step = v.ppb < 6 ? 4 : 1, b0 = std::max(c->start, v.x0 + vx0 / v.ppb), b1 = std::min(c->start + c->len, v.x0 + vx1 / v.ppb);
  for (double b = std::ceil(b0 / step) * step; b <= b1; b += step) {
    const bool bar = std::fabs(std::remainder(b, 4.0)) < 1e-6;
    cv->drawRect(SkRect::MakeXYWH(std::round(float((b - v.x0) * v.ppb)), top, 1, bot - top), fillP(bar ? 0x1affffff : 0x09ffffff));
  }
  if (fA && !fA->peaks.empty()) {  // the wave, a faint hint that follows notes moved in time
    std::vector<std::pair<double, double>> tm = peTimeMap(fN, 0, fA->dur, 1);
    size_t j = 0;
    auto src = [&](double t) {
      if (tm.empty()) return t;
      while (j + 2 < tm.size() && t >= tm[j + 1].second) ++j;
      const double d = tm[j + 1].second - tm[j].second;
      return tm[j].first + (d > 0 ? (t - tm[j].second) * (tm[j + 1].first - tm[j].first) / d : 0);
    };
    const float mid = (top + bot) / 2, bh = bot - top;
    SkPaint p = fillP(withAlpha(col, .07f));
    p.setAntiAlias(false);
    SkPath w;
    for (float px = std::floor(vx0); px < vx1; px += 2) {
      const double a = (src(tOf(*c, px)) - fA->s0) * fA->sr / 256, z = (src(tOf(*c, px + 2)) - fA->s0) * fA->sr / 256;
      float mx = 0;
      for (long q = std::max(0L, (long)std::floor(a)); q < std::min<long>((long)fA->peaks.size(), std::max((long)std::floor(a) + 1, (long)std::floor(z))); ++q) mx = std::max(mx, fA->peaks[(size_t)q]);
      if (mx > 0) w.addRect(SkRect::MakeXYWH(px, mid - mx * bh * .45f, 2, std::max(1.f, mx * bh * .9f)));
    }
    cv->drawPath(w, p);
  }
  if (fBusy || !fA || fA->curve.F <= 0) {
    if (fBusy) textAt(cv, x, fN.empty() ? "Finding the notes…" : "Reading the pitch…", vx0 + kKeys + 10, top + 20, 12, 0x99ffffff, false, true);
  } else {
    const al::aj::CpeCurve& A = fA->curve;
    const double sh = shift();
    const long R = std::max(1L, std::lround(.075 * A.sr / A.hop));
    const SkScalar dash[2] = {2, 3};
    SkPaint ghost = picStroke(0x99ffffff, 1), line = picStroke(0xbf0a0c13, 1.3f);
    ghost.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(dash, 2), 0));
    int tag = -1;
    for (int i = 0; i < (int)fN.size(); ++i) {
      const PeNote& n = fN[(size_t)i];
      if (std::max(xOf(*c, n.e), xOf(*c, n.at(n.e))) < vx0 || std::min(xOf(*c, n.s), xOf(*c, n.at(n.s))) > vx1) continue;
      const long fa = std::max(0L, (long)std::ceil((n.s * A.sr - A.o0) / A.hop)), fb = std::min((long)A.F - 1, (long)std::floor((n.e * A.sr - A.o0) / A.hop));
      if (fb < fa) continue;
      const bool on = fSel.count(i) > 0, moved = std::fabs(n.d) >= .01 || n.t != 0 || n.k != 1;
      const float y = ys(n.p + n.d + sh);
      SkPath b;
      if (moved) { blob(b, *c, n, ys(n.p + sh), rh, fa, fb, true); cv->drawPath(b, ghost); b.reset(); }  // where it was
      blob(b, *c, n, y, rh, fa, fb, false);
      cv->drawPath(b, fillP(withAlpha(on ? (th.flat ? mix(col, SK_ColorWHITE, 0.35f) : 0xfffff3cf) : col, fOn ? 1.f : .4f)));
      if (on) cv->drawPath(b, picStroke(0xffffffff, 2));
      std::vector<float> off((size_t)(fb - fa + 1));  // the pitch line as it will sound
      al::aj::cpeOff(A.cv, fa, fb, (double)R, engineNote(n, n.p, 1), off);
      SkPath l;
      bool pen = false;
      for (long f = fa; f <= fb; ++f) {
        const float cu = A.cv[(size_t)f], o = off[(size_t)(f - fa)];
        if (std::isnan(cu) || std::isnan(o)) { pen = false; continue; }
        const double t = al::aj::cpeT(A, (double)f);
        const SkPoint q{xOf(*c, fOn ? n.at(t) : t), ys((fOn ? cu + o : cu) + sh)};
        pen ? l.lineTo(q) : l.moveTo(q);
        pen = true;
      }
      cv->save();
      cv->clipPath(b, true);
      cv->drawPath(l, line);
      cv->restore();
      if (on && (std::fabs(n.d) >= .01 || (fDrag != Drag::None && fDragN == i))) tag = i;
    }
    if (tag >= 0) {  // what the picked note is now
      const PeNote& n = fN[(size_t)tag];
      std::string s = pitchText(n.p + n.d + sh) + " · was " + pitchText(n.p + sh);
      const bool mine = fDragN == tag;
      if (mine && fDrag == Drag::Time) { const int ms = (int)std::lround(n.t * 1000); s = (ms > 0 ? "+" : ms < 0 ? "−" : "") + std::to_string(std::abs(ms)) + " ms · " + pr::noteName((int)std::lround(n.p + n.d + sh)); }
      else if (mine && fDrag == Drag::Stretch) s = "Length ×" + fmt("%.2f", n.k) + " · " + std::to_string((int)std::lround((n.e - n.s) * n.k * 1000)) + " ms";
      else if (mine && fDrag == Drag::Pen) s = "Pen · " + pr::noteName((int)std::lround(n.p + n.d + sh)) + (fRub ? " · rubbing out" : "");
      else if (fMode == Mode::Formant) s = "Formant " + fmt("%+.1f", n.fm) + " st";
      else if (fMode == Mode::Gain) s = "Gain " + fmt("%+.1f", n.g) + " dB";
      const float w = textW(x, s, 11) + 16, tx = std::max(vx0 + kKeys + 2, std::min(xOf(*c, n.at(n.s)), vx1 - w - 2)), ty = std::max(top + 2, ys(n.p + n.d + sh) - rh * 1.05f - 20);
      cv->drawRoundRect(SkRect::MakeXYWH(tx, ty, w, 18), ctlCorner(9), ctlCorner(9), fillP(th.flat ? th.tip : 0xe0080a12));
      textAt(cv, x, s, tx + 7, ty + 12.5f, 11, 0xffffffff, false, true);
    }
  }
  if (fDrag == Drag::Box) {
    const SkRect q = SkRect::MakeLTRB(std::min(fAt.x(), fLast.x()), std::min(fAt.y(), fLast.y()), std::max(fAt.x(), fLast.x()), std::max(fAt.y(), fLast.y()));
    const SkScalar dash[2] = {4, 3};
    SkPaint p = picStroke(0xbfffffff, 1);
    p.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(dash, 2), 0));
    cv->drawRect(q, fillP(0x14ffffff));
    cv->drawRect(q, p);
  }
  if (vx1 - vx0 > kKeys + 20) {  // the keys
    cv->drawRect(SkRect::MakeXYWH(vx0, top, kKeys, bot - top), fillP(th.flat ? th.panel : 0xdb0d0f15));
    for (int m = m0; m <= m1; ++m) {
      const float y = ys(m + .5), h = std::max(1.f, rh - 1);
      cv->drawRect(SkRect::MakeXYWH(vx0 + 2, y, black(m) ? 9 : 14, h), fillP(th.flat ? (black(m) ? th.display : th.ink) : black(m) ? 0xff15171d : 0xffe9ebf0));
      if (rh >= 9) textAt(cv, x, pr::noteName(m), vx0 + 18, y + h / 2 + 3.5f, 9.5f, ((m % 12) + 12) % 12 == K.root ? col : 0x80ffffff);
    }
  }
  cv->restore();
  cv->drawRect(SkRect::MakeLTRB(vx0 + .5f, top + .5f, vx1 - .5f, bot - .5f), picStroke(withAlpha(col, .55f), 1));
}

// ---------------------------------------------------------------------------------------------- gestures on the clip

void PitchBar::listen(int i) {
  if (!fA || i < 0 || i >= (int)fN.size()) return;
  const PeNote& n = fN[(size_t)i];
  const double sr = fA->sr;
  const long N = (long)fA->mono.size(), a = std::clamp((long)((n.s - fA->s0 - .06) * sr), 0L, N), b = std::clamp((long)((std::min(n.e, n.s + 4) - fA->s0 + .06) * sr), a, N);
  if (b - a < 256) return;
  std::vector<std::vector<float>> w{std::vector<float>(fA->mono.begin() + a, fA->mono.begin() + b)};
  const double st = shift(), at = fA->s0 * sr + (double)a;
  if ((fOn && peEdited(n)) || st != 0) {
    al::aj::CpeNote e = engineNote(fOn ? n : PeNote{n.s, n.e, n.p}, n.p, sr);
    e.a -= at; e.b -= at; e.d += st;
    al::aj::cpeRender(w, sr, fA->curve.cv, fA->curve.hop, fA->curve.o0 - at, {e}, {});
  }
  const size_t f = std::min<size_t>(w[0].size() / 2, (size_t)(.01 * sr));
  for (size_t k = 0; k < f; ++k) { w[0][k] *= (float)k / f; w[0][w[0].size() - 1 - k] *= (float)k / f; }
  fS->engine().previewStop();
  fS->engine().preview(w[0], {}, sr);
}

bool PitchBar::press(int phase, SkPoint p, uint32_t mods, int clicks) {
  Geo g;
  const song::Clip* c = clip();
  if (!c || !geo(g)) return false;
  if (phase == 0) {
    if (!g.body.contains(p.x(), p.y())) return false;
    if (fBusy || !fA) return true;
    const Hit h = hit(p);
    if (h.key) return true;
    fAt = fLast = p;
    fDragN = h.n;
    fEdge = 0;
    fN0 = fN;
    if (h.n < 0) {
      if (!(mods & (kShift | kPrimary))) fSel.clear();
      fDrag = Drag::Box;
      redraw();
      return true;
    }
    if (clicks >= 2 && fMode != Mode::Pen) {
      fDrag = Drag::None;
      if (splitAt(h.n, fN[(size_t)h.n].from(h.t))) commit("Split a note");
      return true;
    }
    if (mods & (kShift | kPrimary)) { if (!fSel.erase(h.n)) fSel.insert(h.n); }
    else if (!fSel.count(h.n)) fSel = {h.n};
    if (fMode == Mode::Pen) { fDrag = Drag::Pen; penAt(p, fRub = mods & kAlt); redraw(); return true; }
    fDrag = Drag::Wait;
    if (fMode == Mode::Pitch) {
      if (fSel.size() == 1 && fSel.count(h.n)) fEdge = h.edge;
      // how far the picked notes may move: never over a neighbour (5 ms between them), never out of the audio
      std::vector<int> O(fN.size());
      for (size_t i = 0; i < O.size(); ++i) O[i] = (int)i;
      std::sort(O.begin(), O.end(), [&](int a, int b) { return fN[(size_t)a].s < fN[(size_t)b].s; });
      fLo = -1e9; fHi = 1e9;
      for (size_t i = 0; i < O.size(); ++i) {
        if (!fSel.count(O[i])) continue;
        const PeNote& q = fN[(size_t)O[i]];
        const PeNote *pv = nullptr, *nx = nullptr;
        for (size_t j = i; j-- > 0;) if (!fSel.count(O[j])) { pv = &fN[(size_t)O[j]]; break; }
        for (size_t j = i + 1; j < O.size(); ++j) if (!fSel.count(O[j])) { nx = &fN[(size_t)O[j]]; break; }
        fLo = std::max(fLo, (pv ? pv->at(pv->e) : 0) + .005 - q.at(q.s));
        fHi = std::min(fHi, (nx ? nx->at(nx->s) : fA->dur) - .005 - q.at(q.e));
      }
      fLo = std::min(0.0, fLo); fHi = std::max(0.0, fHi);
    }
    redraw();
    return true;
  }
  if (phase == 1) {
    const float dx = p.x() - fAt.x(), dy = p.y() - fAt.y();
    if (fDrag == Drag::Wait) {
      if (std::fabs(dx) < 3 && std::fabs(dy) < 3) return true;
      fDrag = fMode == Mode::Formant ? Drag::Formant : fMode == Mode::Gain ? Drag::Gain : fEdge ? Drag::Stretch : std::fabs(dx) > std::fabs(dy) * 1.2f ? Drag::Time : Drag::Pitch;
    }
    if (fDrag == Drag::Box) { fLast = {std::clamp(p.x(), g.body.left(), g.body.right()), std::clamp(p.y(), g.body.top(), g.body.bottom())}; redraw(); return true; }
    if (fDrag == Drag::Pen) {
      fRub = mods & kAlt;
      const SkPoint a = fLast;
      const int st = std::max(1, (int)std::ceil(std::fabs(p.x() - a.x()) / 2));
      for (int i = 1; i <= st; ++i) penAt({a.x() + (p.x() - a.x()) * i / st, a.y() + (p.y() - a.y()) * i / st}, fRub);
      fLast = p;
      redraw();
      return true;
    }
    const bool free = mods & kAlt;
    if (fDrag == Drag::Time || fDrag == Drag::Stretch) moveTime(dx / fS->view().ppb * 60 / fS->song()->tempo.bpmAt(clip() ? clip()->start : 0), free);
    else for (int i : fSel) {
      PeNote& n = fN[(size_t)i];
      const PeNote& o = fN0[(size_t)i];
      if (fDrag == Drag::Pitch) {
        double d = o.d - dy / g.rh;
        if (!free) d = std::round(n.p + d) - n.p;
        n.d = std::fabs(d) < .005 ? 0 : r3(d);
      } else if (fDrag == Drag::Formant) { const double q = std::clamp(o.fm - dy * .08, -12.0, 12.0); n.fm = std::fabs(q) < .05 ? 0 : std::round(q * 10) / 10; }
      else if (fDrag == Drag::Gain) { const double q = std::clamp(o.g - dy * .2, -24.0, 12.0); n.g = std::fabs(q) < .05 ? 0 : std::round(q * 10) / 10; }
    }
    redraw();
    return true;
  }
  const Drag d = fDrag;
  fDrag = Drag::None;
  if (d == Drag::Wait) listen(fDragN);
  else if (d == Drag::Box) {
    if (std::fabs(fLast.x() - fAt.x()) > 3 || std::fabs(fLast.y() - fAt.y()) > 3) {
      const double ta = tOf(*c, std::min(fAt.x(), fLast.x())), tb = tOf(*c, std::max(fAt.x(), fLast.x())), sh = shift();
      const double pa = g.p0 + (g.body.bottom() - std::max(fAt.y(), fLast.y())) / g.rh, pb = g.p0 + (g.body.bottom() - std::min(fAt.y(), fLast.y())) / g.rh;
      for (int i = 0; i < (int)fN.size(); ++i) {
        const PeNote& n = fN[(size_t)i];
        const double m = n.p + n.d + sh;
        if (n.at(n.e) > ta && n.at(n.s) < tb && m > pa - .5 && m < pb + .5) fSel.insert(i);
      }
    }
  } else if (d != Drag::None) {
    commit(d == Drag::Pitch ? "Retune notes" : d == Drag::Time ? "Move notes in time" : d == Drag::Stretch ? "Stretch a note" : d == Drag::Formant ? "Note formant" : d == Drag::Gain ? "Note gain" : "Draw the pitch");
  }
  paintBar();
  redraw();
  return true;
}

// the pointer moved dt seconds: the note's start (or the dragged end) lands on the song's grid unless Alt
void PitchBar::moveTime(double dt, bool free) {
  const song::Clip* c = clip();
  if (!c || fDragN < 0 || fDragN >= (int)fN.size()) return;
  auto snap = [&](double t) { return free ? t : secAt(*c, fS->snapBeat(beatAt(*c, t), false)); };
  const PeNote& o = fN0[(size_t)fDragN];
  PeNote& n = fN[(size_t)fDragN];
  const double len = n.e - n.s, a0 = o.at(o.s), b0 = o.at(o.e);
  if (fDrag == Drag::Time) {
    const double d = std::clamp(snap(a0 + dt) - a0, fLo, fHi);
    for (int i : fSel) { const double t = fN0[(size_t)i].t + d; fN[(size_t)i].t = std::fabs(t) < 1e-4 ? 0 : r4(t); }
    return;
  }
  auto fac = [&](double q) { const double k = std::clamp(q / len, .25, 4.0); return std::fabs(k - 1) < 1e-3 ? 1 : r4(k); };
  if (fEdge > 0) { n.k = fac(std::clamp(snap(b0 + dt), a0 + .03, std::max(a0 + .03, b0 + fHi)) - a0); return; }
  n.k = fac(b0 - std::clamp(snap(a0 + dt), std::min(a0 + fLo, b0 - .03), b0 - .03));
  const double t = b0 - len * n.k - n.s;
  n.t = std::fabs(t) < 1e-4 ? 0 : r4(t);
}

void PitchBar::penAt(SkPoint p, bool rub) {
  Geo g;
  const song::Clip* c = clip();
  if (!c || !geo(g)) return;
  const double t = tOf(*c, p.x()), m = g.p0 + (g.body.bottom() - p.y()) / g.rh, sh = shift();
  for (PeNote& n : fN) {
    if (t < n.at(n.s) || t > n.at(n.e)) continue;
    const int N = std::clamp((int)std::lround((n.e - n.s) / .02), 8, 128);
    if ((int)n.pl.size() != N + 1) {
      const std::vector<double> o = n.pl;
      n.pl.assign((size_t)N + 1, kNone);
      if (o.size() > 1) for (int i = 0; i <= N; ++i) n.pl[(size_t)i] = o[(size_t)std::lround((double)i / N * (double)(o.size() - 1))];
    }
    const int i = (int)std::lround((n.from(t) - n.s) / (n.e - n.s) * N);
    if (i < 0 || i > N) continue;
    n.pl[(size_t)i] = rub ? kNone : std::round((m - (n.p + n.d + sh)) * 100) / 100;
    if (std::all_of(n.pl.begin(), n.pl.end(), [](double v) { return std::isnan(v); })) n.pl.clear();
  }
}

bool PitchBar::wheel(SkPoint p, float dy) {
  Geo g;
  if (!geo(g) || !g.body.contains(p.x(), p.y()) || dy == 0) return false;
  if (fP1 <= fP0) { fP0 = g.p0; fP1 = g.p0 + g.body.height() / g.rh; }
  const double d = dy / g.rh, lo = std::clamp(fP0 + d, 0.0, 127 - (fP1 - fP0));
  fP1 += lo - fP0;
  fP0 = lo;
  redraw();
  return true;
}

bool PitchBar::escape() {
  if (fId.empty()) return false;
  if (!fSel.empty()) { fSel.clear(); paintBar(); redraw(); }
  else close();
  return true;
}

// ---------------------------------------------------------------------------------------------- commands

void PitchBar::commit(const char* label) {
  fS->song()->editClip(fId, label, [&](Value& v) { v = peWithNotes(v, fN); return true; });
  fS->edited(false);
  sync();
}
void PitchBar::setPe(const char* label, const std::function<Value(const Value&)>& f) {
  fS->song()->editClip(fId, label, [&](Value& v) {
    const Value cd = v.get("cd");
    v = fm::objWith(v, fm::key("cd"), fm::objWith(cd, fm::key("pe"), f(cd.get("pe"))));
    return true;
  });
  fS->edited(false);
  sync();
}

void PitchBar::setMode(Mode m) { fMode = m; paintBar(); redraw(); }

void PitchBar::flatten() {
  const std::vector<int> L = targets();
  if (L.empty()) return;
  const bool on = std::all_of(L.begin(), L.end(), [&](int i) { return fN[(size_t)i].dr > 0; });
  for (int i : L) fN[(size_t)i].dr = on ? 0 : 1;
  commit("Flatten drift");
}

void PitchBar::ab() {
  setPe("Compare the pitch edits", [this](const Value& pe) { return fOn ? fm::objWith(pe, fm::key("on"), Value::boolean(false)) : fm::objWith(pe, fm::key("on"), Value::boolean(true)); });
}

// both halves keep their place in time, the pitch they were moved to and their share of a drawn line
bool PitchBar::splitAt(int i, double t) {
  if (!fA || i < 0 || i >= (int)fN.size()) return false;
  PeNote& n = fN[(size_t)i];
  if (t - n.s < .03 || n.e - t < .03) return false;
  PeNote b = n;
  b.s = r4(t);
  const double bt = n.t + (t - n.s) * (n.k - 1);
  b.t = std::fabs(bt) > 1e-5 ? r4(bt) : 0;
  if (n.pl.size() > 1) {
    const double m = (double)(n.pl.size() - 1) * (t - n.s) / (n.e - n.s);
    b.pl.assign(n.pl.begin() + (long)std::floor(m), n.pl.end());
    n.pl.resize(std::min(n.pl.size(), (size_t)std::ceil(m) + 1));
    for (PeNote* q : {&n, &b}) if (q->pl.size() < 2 || std::all_of(q->pl.begin(), q->pl.end(), [](double v) { return std::isnan(v); })) q->pl.clear();
  }
  n.e = r4(t);
  const double pa = al::aj::cpeMed(fA->curve, n.s, n.e), pb = al::aj::cpeMed(fA->curve, b.s, b.e), tg = n.p + n.d;
  const bool moved = n.d != 0;
  if (!std::isnan(pa)) n.p = r3(pa);
  if (!std::isnan(pb)) b.p = r3(pb);
  if (moved) { n.d = r3(tg - n.p); b.d = r3(tg - b.p); }
  fN.insert(fN.begin() + i + 1, b);
  fSel = {i + 1};
  return true;
}

bool PitchBar::split() {
  const song::Clip* c = clip();
  if (!c || fBusy) return false;
  if (fSel.empty()) { say("Pick a note first (click it), then Split. Or double-click a note where it should be cut."); return false; }
  const double at = secAt(*c, fS->playBeat());
  const std::vector<int> L(fSel.begin(), fSel.end());
  bool ok = false;
  for (size_t k = L.size(); k-- > 0;) {  // from the last, so the places before stay the same
    const PeNote& n = fN[(size_t)L[k]];
    const double u = n.from(at);
    ok = splitAt(L[k], u > n.s + .03 && u < n.e - .03 ? u : (n.s + n.e) / 2) || ok;
  }
  if (!ok) { say("That note is too short to split"); return false; }
  const std::set<int> keep = fSel;
  commit("Split a note");
  fSel = keep;
  redraw();
  return true;
}

bool PitchBar::join() {
  if (fBusy || !fA) return false;
  std::vector<int> L(fSel.begin(), fSel.end());
  std::sort(L.begin(), L.end(), [&](int a, int b) { return fN[(size_t)a].s < fN[(size_t)b].s; });
  if (L.size() < 2) { say("Pick two or more notes that follow each other (Shift-click), then Join."); return false; }
  int k = 0, timed = 0;
  std::set<int> gone;
  for (size_t i = L.size(); i-- > 1;) {
    PeNote &p = fN[(size_t)L[i - 1]], &q = fN[(size_t)L[i]];
    if (q.s - p.e > .15) continue;
    if (std::fabs(p.t - q.t) > .001 || std::fabs(p.k - q.k) > .001) { ++timed; continue; }
    const double tg = p.p + p.d;
    p.e = q.e;
    p.pl.clear();
    const double m = al::aj::cpeMed(fA->curve, p.s, p.e);
    if (!std::isnan(m)) p.p = r3(m);
    if (p.d != 0) p.d = r3(tg - p.p);
    gone.insert(L[i]);
    ++k;
  }
  if (!k) { say(timed ? "Those notes were moved in time differently: reset their timing first (Snap > Reset timing)." : "Those notes are too far apart to join."); return false; }
  for (auto it = gone.rbegin(); it != gone.rend(); ++it) fN.erase(fN.begin() + *it);
  fSel.clear();
  commit("Join notes");
  return true;
}

std::vector<MenuItem> PitchBar::vibratoMenu() {
  std::vector<MenuItem> M;
  MenuItem h;
  h.label = fSel.empty() ? "Vibrato of every note" : "Vibrato of the picked notes";
  h.head = true;
  M.push_back(h);
  const std::vector<int> L = targets();
  for (int v : {0, 25, 50, 100, 150, 200}) {
    MenuItem m;
    m.label = std::to_string(v) + "%" + (v == 100 ? " (as sung)" : v == 0 ? " (none)" : "");
    m.check = true;
    m.checked = !L.empty() && std::lround(fN[(size_t)L[0]].vb * 100) == v;
    m.run = [this, v] { for (int i : targets()) fN[(size_t)i].vb = v / 100.0; commit("Vibrato"); };
    M.push_back(m);
  }
  return M;
}

std::vector<MenuItem> PitchBar::snapMenu() {
  std::vector<MenuItem> M;
  const std::string of = fSel.empty() ? "" : " of the picked notes";
  const Key K = key();
  auto add = [](std::vector<MenuItem>& to, const std::string& label, std::function<void()> run, int check = -1) {
    MenuItem m;
    m.label = label;
    m.run = std::move(run);
    m.check = check >= 0;
    m.checked = check > 0;
    to.push_back(m);
  };
  auto snap = [this, K](double amt) {
    for (int i : targets()) {
      PeNote& n = fN[(size_t)i];
      const double m = n.p + n.d;
      double best = std::round(m), bd = 99;
      for (int d = -6; d <= 6; ++d) { const int q = (int)std::lround(m) + d; if (pr::inScale(q, K.root, K.mask) && std::fabs(q - m) < bd) { bd = std::fabs(q - m); best = q; } }
      n.d = r3((best - n.p) * amt);
    }
  };
  auto each = [this](const char* label, std::function<void(PeNote&)> f) { return [this, label, f] { for (int i : targets()) f(fN[(size_t)i]); commit(label); }; };
  add(M, fSel.empty() ? "Snap every note now" : "Snap the picked notes now", [this, snap] { snap(1); commit("Snap to the key"); });
  add(M, "Reset pitch" + of, each("Reset pitch", [](PeNote& n) { n.d = 0; }));
  add(M, "Reset timing" + of, each("Reset timing", [](PeNote& n) { n.t = 0; n.k = 1; }));
  add(M, "Clear drawn pitch" + of, each("Clear drawn pitch", [](PeNote& n) { n.pl.clear(); }));
  add(M, "-", nullptr);
  auto kids = [&](const std::string& label, std::vector<MenuItem> k) { MenuItem m; m.label = label; m.kids = std::move(k); M.push_back(m); };
  std::vector<MenuItem> ks, ss, ps;
  for (int i = 0; i < 12; ++i)
    add(ks, kNames[i], [this, i, K] { setPe("Key of the pitch snap", [&](const Value& pe) {
      Value v = fm::objWith(pe, fm::key("key"), Value::num(i));
      return pe.get("sc").isStr() ? v : fm::objWith(v, fm::key("sc"), Value::str(K.scale)); }); }, i == K.root);
  for (const pr::Scale& s : pr::scales()) {
    const std::string n = lower(s.name);
    add(ss, n, [this, n, K] { setPe("Scale of the pitch snap", [&](const Value& pe) {
      Value v = fm::objWith(pe, fm::key("sc"), Value::str(n));
      return pe.get("key").isNum() ? v : fm::objWith(v, fm::key("key"), Value::num(K.root)); }); }, n == K.scale);
  }
  kids(std::string("Key: ") + kNames[K.root], ks);
  kids("Scale: " + K.scale, ss);
  const Value pe = fS->song()->clipValue(fId).get("cd").get("pe");
  if (pe.get("key").isNum() || pe.get("sc").isStr())
    add(M, "Follow the note editor's key", [this] { setPe("Key of the pitch snap", [](const Value& pe) { return fm::objWithout(fm::objWithout(pe, fm::key("key")), fm::key("sc")); }); });
  add(M, "-", nullptr);
  // the old Pitch Editor's presets
  add(ps, "Natural", each("Natural", [](PeNote& n) { n.d = n.dr = 0; n.vb = 1; }));
  add(ps, "Gentle tune", [this, snap] { snap(.5); for (int i : targets()) fN[(size_t)i].dr = .3; commit("Gentle tune"); });
  add(ps, "Tight tune", [this, snap] { snap(1); for (int i : targets()) { fN[(size_t)i].dr = .8; fN[(size_t)i].vb = .7; } commit("Tight tune"); });
  add(ps, "Robot", [this, snap] { snap(1); for (int i : targets()) { fN[(size_t)i].dr = 1; fN[(size_t)i].vb = 0; } commit("Robot"); });
  add(ps, "Wide vibrato", each("Wide vibrato", [](PeNote& n) { n.vb = 1.6; }));
  add(ps, "Reset every note", [this] { for (PeNote& n : fN) { PeNote q; q.s = n.s; q.e = n.e; q.p = n.p; n = q; } commit("Reset every note"); });
  kids("Presets", ps);
  add(M, "Find the notes again", [this] { load(true, true); paintBar(); redraw(); });
  return M;
}

// ---------------------------------------------------------------------------------------------- the bar

void PitchBar::paintBar() {
  if (fId.empty()) return;
  const Key K = key();
  const std::vector<int> L = targets();
  const bool wait = fBusy || fN.empty();
  for (PicPill* b : fPills) b->setHidden(wait && b != fDoneB);
  for (PicSep* s : fSeps) s->setHidden(wait);
  fWait->setHidden(!wait);
  fWait->setText(fBusy ? "Finding the notes…" : "No notes found");
  fSnapB->setText(std::string("Snap: ") + kNames[K.root] + " " + K.scale);
  fVibB->setText("Vibrato " + std::to_string(L.empty() ? 100 : (int)std::lround(fN[(size_t)L[0]].vb * 100)) + "%");
  fPitchB->setOn(fMode == Mode::Pitch);
  fPenB->setOn(fMode == Mode::Pen);
  fFormB->setOn(fMode == Mode::Formant);
  fGainB->setOn(fMode == Mode::Gain);
  fFlatB->setOn(!L.empty() && std::all_of(L.begin(), L.end(), [&](int i) { return fN[(size_t)i].dr > 0; }));
  fAbB->setOn(!fOn);
  fAbB->setText(fOn ? "A/B" : "A/B: original");
  place();
}

void PitchBar::place() {
  Geo g;
  if (fId.empty() || !geo(g)) return;
  const SkRect ar = fS->winRect(), tl = fS->timeline()->winRect();
  const bool seen = g.body.right() > 8 && g.body.left() < tl.width() - 8 && g.body.bottom() > 0 && g.body.top() < tl.height();
  if (hidden() == seen) setHidden(!seen);
  if (!seen) return;
  const bool wait = !fWait->hidden();
  const float W = picBarWidth(fPills, wait ? 0 : (int)fSeps.size()) + (wait ? fWait->measure(1e4f, false, 1e4f, false).width() + 8 : 0);
  const float cx = (std::max(g.body.left(), 0.f) + std::min(g.body.right(), tl.width())) / 2;
  float T = g.body.bottom() + 6;
  if (T > tl.height() - 38) T = std::max(4.f, g.body.top() + 4);
  YGNodeStyleSetPosition(node(), YGEdgeLeft, tl.left() - ar.left() + std::clamp(cx - W / 2, 4.f, std::max(4.f, tl.width() - W - 4)));
  YGNodeStyleSetPosition(node(), YGEdgeTop, tl.top() - ar.top() + T);
  width(W);
  relayout();
}

}  // namespace fn::rest
