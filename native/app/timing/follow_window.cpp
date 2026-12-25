// Fortuan Native: "Make the tempo follow this clip": a recording that was played freely stays as it is, the song's beats and bars go
// onto what was played. The window shows the beats that were found before anything is changed: half or double speed, which one is
// beat 1, a beat dragged to where it belongs, and what it sounds like with clicks. Keep writes it as one undo step.
// docs/native-ui/tempo-lineup.md; what it hears: timing/beats.h; what it writes: song/tempo_follow.cpp.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

#include "arrange/arrange.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"
#include "rest/analysis.h"
#include "timing/beats.h"
#include "timing/timing_util.h"

namespace fn::timing {
using fm::Value;
using rest::drawText;
using ui::Ctx;
using ui::Label;
using ui::View;

namespace {
constexpr float kW = 720, kWave = 118, kTop = 20, kCurve = 74;  // the picture: bar numbers, the recording, the tempo

class Follow : public rest::Sheet {
 public:
  Follow(ui::ArrangeScreen* a, const std::string& id, Hooks h) : Sheet("Make the tempo follow this clip", kW + 28), fScreen(a), fHooks(std::move(h)), fId(id) {
    View* top = body->add<View>();
    top->row().alignItems(1).gap(6);
    fHead = top->add<Label>("Listening…", 2, Label::Ink);
    fHead->lines(1);
    top->add<View>()->grow();
    fHalf = top->add<ui::Button>("Half speed", [this] { speed(.5); });
    fHalf->tip = "Every second beat only: the song's tempo is half as fast";
    fDouble = top->add<ui::Button>("Double speed", [this] { speed(2); });
    fDouble->tip = "A beat between every two: the song's tempo is twice as fast";
    fPic = body->add<Canvas>(kW, kTop + kWave + kCurve);
    fPic->tip = "Click a beat to make it beat 1 of a bar. Drag a beat to where it belongs. Scroll to move along, with Cmd or Ctrl to zoom.";
    fPic->hint = "Click a beat: beat 1 of a bar is here · Drag a beat: put it where it belongs · Scroll: move along · Mod+Scroll: zoom";
    fPic->draw = [this](SkCanvas* c, const SkRect& r, const Ctx& x) { paintAll(c, r, x); };
    fPic->press = [this](const PointerEvent& e, SkPoint p) { return press(e, p); };
    fPic->wheel = [this](const ScrollEvent& e, SkPoint p) { return wheel(e, p); };
    fPic->head = [this] { const double t = fPlayA + seconds() - fPlay; return fPlay > 0 && t < fPlayZ ? std::max(0.f, X(t)) : (stopped(), -1.f); };
    View* r = body->add<View>();
    r->row().alignItems(1).gap(14);
    r->add<Pick>("Tempo changes", [] { return Pick::Items{{"beat", "On every beat"}, {"bar", "On every bar"}}; }, "beat", [this](const std::string& k) { fBars = k == "bar"; plan(); });
    fOthersRow = r->add<View>();
    fOthersRow->row().alignItems(1).gap(6);
    fOthersRow->tip = "Audio clips that play at the same moment keep sounding as they do, like this clip. Off: they move with the song's beats.";
    fOthers = fOthersRow->add<ui::Toggle>(true, [this](bool) { plan(); });
    fOthersText = fOthersRow->add<Label>("", 1, Label::Lab);
    fOthersText->lines(1);
    View* b = body->add<View>();
    b->row().alignItems(1).gap(6);
    fListen = b->add<ui::Button>("▶ Listen with clicks", [this] { listen(); });
    fListen->tip = "The recording with a click on every beat, from where the picture starts";
    b->add<View>()->grow();
    b->add<ui::Button>("Cancel", [this] { close(); });
    fKeep = b->add<ui::Button>("Keep", [this] { keep(); });
    fKeep->tip = "Writes the tempo into the song; the clip keeps sounding as it was played";
    fKeep->setOn(true);
    ready(false);
  }
  ~Follow() override { if (fPlay > 0 && ui::View::alive(fScreen)) fScreen->engine().previewStop(); }
  std::string describe() const override { return "Make the tempo follow this clip"; }

  bool load() {
    song::Song* S = songIn(fScreen);
    int t, c;
    if (!S || !S->findClip(fId, t, c)) return false;
    const song::Clip& k = S->tracks[(size_t)t].clips[(size_t)c];
    fWas = S->clipValue(fId);
    fColor = S->tracks[(size_t)t].color;
    fMidi = k.midi;
    fA = S->tempo.secOf(k.start);
    fZ = S->tempo.secOf(k.start + k.len);
    const auto sig = S->sigs.at(k.start);
    fUnit = sig.d == 8 && sig.n % 3 == 0 ? 1.5 : sig.d == 8 ? .5 : sig.d == 2 ? 2 : 1;
    fBar = std::max(1, (int)std::lround(sig.barLen() / fUnit));
    fPins.clear();
    fPresses.clear();
    // the recordings made at the same moment, and what else is picked
    fMine = S->chainOf(fId);
    std::set<std::string> in(fMine.begin(), fMine.end());
    for (const std::string& s : fScreen->selected()) if (in.insert(s).second) fMine.push_back(s);
    fWith.clear();
    for (const song::Track& T : S->tracks)
      for (const song::Clip& q : T.clips)
        if (!q.midi && !q.warpOn && !in.count(q.id) && q.start < k.start + k.len - 1e-6 && q.start + q.len > k.start + 1e-6) fWith.push_back(q.id);
    fOthersRow->setHidden(fWith.empty());
    fOthersText->setText(fWith.size() == 1 ? "The other recording at this moment stays with it" : std::to_string(fWith.size()) + " other recordings at this moment stay with it");
    fV0 = fA;
    fV1 = fZ;
    if (k.midi) {
      fNotes = S->clipNotes(fId);
      std::vector<Press> P;
      for (const auto& n : fNotes) {
        if (n.m || n.s < k.off - 1e-6 || n.s >= k.off + k.len) continue;
        P.push_back({S->tempo.secOf(k.start + n.s - k.off), .3 + n.v, n.p < 52 ? 1. : 0.});
      }
      std::sort(P.begin(), P.end(), [](const Press& a, const Press& b) { return a.t < b.t; });
      for (auto& n : fNotes) { const double s = n.s - k.off; n.l = S->tempo.secOf(k.start + s + n.l); n.s = S->tempo.secOf(k.start + s); }  // for the picture: seconds
      heard(std::move(P));
      return true;
    }
    if (!partOf(*S, fId, fPart)) { say(fHooks, "This clip's audio is not loaded", 2); return false; }
    ui::View* me = this;
    const int gen = ++fGen;
    work(fHooks, [this, me, gen, part = fPart]() -> std::function<void()> {
      const TimeLine back = turned(part.line);
      const double sr = part.buf->sr;
      const size_t a = (size_t)std::max(0.0, along(back, part.a) * sr), z = std::min(part.buf->frames(), (size_t)std::max(0.0, along(back, part.z) * sr));
      auto P = std::make_shared<std::vector<Press>>();
      // from a little before the clip: a clip cut out of a sound that goes on does not start with a press
      const size_t b = a - std::min(a, (size_t)(sr / 5));
      if (z > a + (size_t)(sr / 4)) *P = pressesIn(part.buf->ch[0].data() + b, part.buf->ch.back().data() + b, z - b, sr);
      for (Press& p : *P) p.t = along(part.line, p.t + (double)b / sr);
      std::erase_if(*P, [&](const Press& p) { return p.t < part.a - .02; });
      for (Press& p : *P) p.t = std::max(p.t, part.a);
      auto W = std::make_shared<Wave>(waveOf({part}, part.a, part.z));
      return [this, me, gen, P, W] { if (ui::View::alive(me) && gen == fGen) { fWave = std::move(*W); heard(std::move(*P)); } };
    });
    return true;
  }

 private:
  float X(double t) const { return (float)((t - fV0) / (fV1 - fV0) * kW); }
  double T(float x) const { return fV0 + x / kW * (fV1 - fV0); }
  void ready(bool on) { for (ui::Button* b : {fHalf, fDouble, fListen, fKeep}) b->setEnabled(on); }

  void heard(std::vector<Press> P) {
    fPresses = std::move(P);
    find(0);
    if (fB.at.size() > 40) { fV1 = fB.at[32]; fPic->invalidate(); }  // long ones start at a size where every beat can be read
  }
  // the beats again: bpm = the speed they are looked for at (0 = found in the playing)
  void find(double bpm) {
    const double one = fOneSet && fOne < (int)fB.at.size() ? fB.at[(size_t)fOne] : NAN;
    fB = findBeats(fPresses, {bpm, fBar, fPins});
    fOne = fB.one;
    if (!std::isnan(one)) fOne = closest(one);
    if (fB.at.size() < 3) {
      fHead->setText("No beat found");
      note->setText(fMidi ? "This clip has too few notes to follow a beat." : "There are too few clear hits or notes in this recording to follow a beat.");
      ready(false);
      fPlan = {};
      fPic->invalidate();
      return;
    }
    ready(true);
    plan();
  }
  int closest(double t) const {
    int k = 0;
    for (size_t i = 0; i < fB.at.size(); ++i) if (std::fabs(fB.at[i] - t) < std::fabs(fB.at[(size_t)k] - t)) k = (int)i;
    return k;
  }
  song::FollowAsk ask() const {
    song::FollowAsk q;
    q.stay = fMine;
    if (fOthers->on()) q.stay.insert(q.stay.end(), fWith.begin(), fWith.end());
    q.beats = fB.at;
    q.one = fOne;
    q.unit = fUnit;
    q.bars = fBars;
    return q;
  }
  void plan() {
    song::Song* S = songIn(fScreen);
    if (!S || fB.at.size() < 3) return;
    fPlan = S->followPlan(ask());
    fKeep->setEnabled(fPlan.ok);
    char s[200];
    if (!fPlan.ok) { fHead->setText("These beats make no tempo"); note->setText("A tempo goes from 20 to 999. Try Half speed or Double speed."); }
    else {
      std::snprintf(s, sizeof s, "%d beats, %.0f to %.0f BPM, %.1f on average", (int)fB.at.size(), fPlan.slow, fPlan.fast, fPlan.average);
      fHead->setText(s);
      std::string n = fB.found ? "" : "The beat is hard to hear in this one: check it with Listen, and drag beats that are wrong. ";
      n += "Beat 1 goes on bar " + S->sigs.bar(fPlan.one) + ".";
      if (std::fabs(fPlan.shift) > .0005) { std::snprintf(s, sizeof s, " The clip moves %.2f s %s so that its beats fall on the bars.", std::fabs(fPlan.shift), fPlan.shift > 0 ? "later" : "earlier"); n += s; }
      note->setText(n);
    }
    fPic->invalidate();
  }
  void speed(double k) {
    if (fB.at.size() < 3) return;
    const double was = fB.bpm;
    find(std::clamp(was * k, 20.0, 480.0));
  }

  void paintAll(SkCanvas* c, const SkRect& r, const Ctx& x) {
    const ui::Theme& th = x.th;
    const float y0 = kTop, y1 = kTop + kWave;
    const SkColor body = ui::withAlpha(th.clipCol(fColor), .85f);
    if (fMidi) {
      int lo = 127, hi = 0;
      for (auto& n : fNotes) { lo = std::min(lo, n.p); hi = std::max(hi, n.p); }
      const float h = (kWave - 8) / (float)std::max(12, hi - lo + 1);
      for (auto& n : fNotes) if (n.l > fV0 && n.s < fV1) c->drawRect(SkRect::MakeXYWH(X(n.s), y0 + 4 + (float)(hi - n.p) * h, std::max(2.f, X(n.l) - X(n.s) - 1), std::max(2.f, h - 1)), fillOf(body));
    } else {
      float top = 1e-3f;
      for (float v : fWave.v) top = std::max(top, v);
      const SkPaint p = fillOf(body);
      for (int i = 0; i < (int)kW; ++i) {
        const float h = fWave.at(T((float)i), T((float)i + 1)) / top * (kWave * .47f);
        if (h > .2f) c->drawRect(SkRect::MakeLTRB((float)i, (y0 + y1) / 2 - h, (float)i + 1, (y0 + y1) / 2 + h), p);
      }
    }
    c->drawRect(SkRect::MakeLTRB(0, y1, r.width(), y1 + 1), fillOf(th.line));
    if (fB.at.size() < 3) return;
    // the beats; the bars are the thick ones with a number
    const double gap = (fB.at.back() - fB.at.front()) / (double)(fB.at.size() - 1) / (fV1 - fV0) * kW;
    song::Song* S = songIn(fScreen);
    const int bar1 = S && fPlan.ok ? S->sigs.pos(fPlan.one + 1e-6).bar + 1 : 1;
    float free = -100;
    for (size_t i = 0; i < fB.at.size(); ++i) {
      const float px = X(fB.at[i]);
      if (px < -2 || px > r.width() + 2) continue;
      const int k = (int)i - fOne, in = ((k % fBar) + fBar) % fBar;
      const bool bar = in == 0, one = (int)i == fOne;
      if (!bar && gap < 5) continue;
      const SkColor col = one ? th.accent : bar ? th.ink : ui::withAlpha(th.lab, .7f);
      c->drawRect(SkRect::MakeXYWH(px - (bar ? 1.f : .5f), bar ? 4.f : y0, bar ? 2.f : 1.f, y1 - (bar ? 4 : y0)), fillOf(col));
      if ((int)i == fGrab || std::count(fPins.begin(), fPins.end(), fB.at[i])) c->drawCircle(px, y1 - 5, 4, fillOf(th.accent));  // set by hand
      if (bar && px > free) {
        const int no = bar1 + (k - in) / fBar;
        const std::string t = no > 0 ? std::to_string(no) : "·";
        drawText(c, x, t, px + 5, 14, 11, one ? th.accent : th.lab);
        free = px + 12 + 8 * (float)t.size();
      }
    }
    // the tempo, from beat to beat
    double lo = 1e9, hi = 0;
    std::vector<double> v;
    for (size_t i = 0; i + 1 < fB.at.size(); ++i) { v.push_back(60 * fUnit / (fB.at[i + 1] - fB.at[i])); lo = std::min(lo, v.back()); hi = std::max(hi, v.back()); }
    const double mid = (lo + hi) / 2, half = std::max({(hi - lo) / 2 * 1.15, mid * .04, 1.0});
    auto Y = [&](double b) { return y1 + 8 + (float)((mid + half - b) / (2 * half)) * (kCurve - 16); };
    SkPath path;
    for (size_t i = 0; i < v.size(); ++i) {
      const float a = X(fB.at[i]), z = X(fB.at[i + 1]), y = Y(v[i]);
      if (z < -50 || a > r.width() + 50) continue;
      if (path.isEmpty()) path.moveTo(a, y); else path.lineTo(a, y);
      path.lineTo(z, y);
    }
    SkPaint l = fillOf(th.accent);
    l.setStyle(SkPaint::kStroke_Style);
    l.setStrokeWidth(1.5f);
    c->drawPath(path, l);
    char s[32];
    std::snprintf(s, sizeof s, "%.0f", hi);
    drawText(c, x, s, r.width() - 6, y1 + 13, 10, th.mut, true);
    std::snprintf(s, sizeof s, "%.0f BPM", lo);
    drawText(c, x, s, r.width() - 6, y1 + kCurve - 4, 10, th.mut, true);
  }

  bool press(const PointerEvent& e, SkPoint p) {
    if (e.kind == PointerEvent::Leave || fB.at.size() < 3) return false;
    if (e.kind == PointerEvent::Down) {
      if (e.button != 0) return false;
      const int k = closest(T(p.x()));
      if (std::fabs(X(fB.at[(size_t)k]) - p.x()) > 9) return true;
      fGrab = k;
      fDownX = p.x();
      fMoved = false;
      fPic->invalidate();
      return true;
    }
    if (fGrab < 0) return false;
    if (e.kind == PointerEvent::Move) {
      if (!fMoved && std::fabs(p.x() - fDownX) < 3) return true;
      if (!fMoved) { fMoved = true; fGrabT = fB.at[(size_t)fGrab]; }
      const size_t g = (size_t)fGrab;
      fB.at[g] = std::clamp(T(p.x()), g ? fB.at[g - 1] + .05 : fA, g + 1 < fB.at.size() ? fB.at[g + 1] - .05 : fZ);
      fPic->invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Up) {
      const int g = fGrab;
      fGrab = -1;
      if (!fMoved) { fOne = g; fOneSet = true; plan(); return true; }
      const double t = fB.at[(size_t)g], beat = 60 / fB.bpm;
      fPins.erase(std::remove_if(fPins.begin(), fPins.end(), [&](double q) { return std::fabs(q - fGrabT) < .001 || std::fabs(q - t) < beat * .4; }), fPins.end());
      fPins.push_back(t);
      std::sort(fPins.begin(), fPins.end());
      find(fB.bpm);
      return true;
    }
    return false;
  }
  bool wheel(const ScrollEvent& e, SkPoint p) {
    const double len = fV1 - fV0, all = fZ - fA;
    if (all <= 0) return true;
    double a = fV0, l = len;
    if (e.pinch || (e.mods & (kCmd | kCtrl))) {
      const double at = T(p.x());
      l = std::clamp(len * std::exp(-(double)e.dy * .01), std::min(1.0, all), all);
      a = at - (at - fV0) * l / len;
    } else a -= (std::fabs(e.dx) > std::fabs(e.dy) ? e.dx : e.dy) / kW * len;
    a = std::clamp(a, fA, std::max(fA, fZ - l));
    if (a == fV0 && l == len) return true;
    fV0 = a;
    fV1 = a + l;
    fPic->invalidate();
    return true;
  }

  void stopped() { if (fPlay > 0) { fPlay = 0; fListen->setText("▶ Listen with clicks"); } }
  void listen() {
    song::Engine& en = fScreen->engine();
    en.previewStop();
    if (fPlay > 0) { stopped(); return; }
    const double sr = 48000;
    fPlayA = fV0;
    fPlayZ = std::min(fZ, fV0 + 90);
    std::vector<float> L((size_t)((fPlayZ - fPlayA) * sr) + 1, 0.f), R = L;
    if (fMidi) {
      for (auto& n : fNotes) {  // plain tones: only the timing counts here
        if (n.m || n.s < fPlayA || n.s >= fPlayZ) continue;
        const double w = 2 * 3.14159265358979 * 440 * std::pow(2, (n.p - 69) / 12.0) / sr;
        const size_t a = (size_t)((n.s - fPlayA) * sr), len = (size_t)(std::clamp(n.l - n.s, .08, 1.5) * sr);
        for (size_t i = 0; i < len && a + i < L.size(); ++i) L[a + i] += (float)(.16 * n.v * std::sin(w * (double)i) * std::min(1.0, (double)i / 96) * std::exp(-3.0 * (double)i / (double)len));
      }
      R = L;
    } else soundInto(fPart, fPlayA, L, R, sr);
    float top = 0;
    for (size_t i = 0; i < L.size(); ++i) top = std::max({top, std::fabs(L[i]), std::fabs(R[i])});
    const float g = top > .6f ? .6f / top : 1;
    for (size_t i = 0; i < L.size(); ++i) { L[i] *= g; R[i] *= g; }
    for (size_t k = 0; k < fB.at.size(); ++k) {
      if (fB.at[k] < fPlayA || fB.at[k] >= fPlayZ) continue;
      const bool bar = ((int)k - fOne) % fBar == 0;
      const size_t a = (size_t)((fB.at[k] - fPlayA) * sr);
      for (size_t i = 0; i < 1400 && a + i < L.size(); ++i) {
        const float s = (float)((bar ? .38 : .24) * std::sin(2 * 3.14159265358979 * (bar ? 1760 : 1175) * (double)i / sr) * std::exp(-(double)i / 260));
        L[a + i] += s;
        R[a + i] += s;
      }
    }
    en.preview(L, R, sr);
    fPlay = seconds();
    fListen->setText("■ Stop");
    fPic->play();
  }

  void keep() {
    song::Song* S = songIn(fScreen);
    if (!S || !fPlan.ok) return;
    if (!fm::equal(S->clipValue(fId), fWas)) {  // changed meanwhile: what is shown here is not in the song any more
      if (!load()) { close(); return; }
      note->setText("The clip was changed, so it was listened to again. Have a look, then press Keep.");
      return;
    }
    const song::FollowAsk q = ask();
    plan();
    if (!fPlan.ok || !S->followClip(q)) { note->setText("Nothing to change: the song's tempo follows it already."); return; }
    // does a clip that stays reach over the next one on its track now?
    std::string over;
    const std::set<std::string> stay(q.stay.begin(), q.stay.end());
    for (const song::Track& T : S->tracks)
      for (const song::Clip& a : T.clips)
        if (stay.count(a.id))
          for (const song::Clip& b : T.clips) if (!stay.count(b.id) && b.start < a.start + a.len - 1e-3 && b.start + b.len > a.start + 1e-3) over = T.name;
    char s[220];
    std::snprintf(s, sizeof s, "The song follows your playing: %.0f to %.0f BPM.%s", fPlan.slow, fPlan.fast, over.empty() ? "" : (" On \"" + over + "\" it reaches over another clip now.").c_str());
    ui::ArrangeScreen* a = fScreen;
    const Hooks h = fHooks;
    const std::string text = s;
    close();
    a->edited(true);
    timing::say(h, text, over.empty() ? 1 : 2);
  }

  ui::ArrangeScreen* fScreen;
  Hooks fHooks;
  std::string fId;
  Value fWas;
  Part fPart;
  Wave fWave;
  std::vector<song::Song::ENote> fNotes;  // s and l = where a note starts and ends, seconds of the song
  std::vector<Press> fPresses;
  std::vector<std::string> fMine, fWith;
  std::vector<double> fPins;
  Beats fB;
  song::FollowPlan fPlan;
  SkColor fColor = 0;
  bool fMidi = false, fBars = false, fMoved = false, fOneSet = false;
  int fBar = 4, fOne = 0, fGrab = -1, fGen = 0;
  float fDownX = 0;
  double fUnit = 1, fA = 0, fZ = 1, fV0 = 0, fV1 = 1, fGrabT = 0, fPlay = 0, fPlayA = 0, fPlayZ = 0;
  Label *fHead, *fOthersText;
  ui::Button *fHalf, *fDouble, *fListen, *fKeep;
  View* fOthersRow;
  ui::Toggle* fOthers;
  Canvas* fPic;
};
}  // namespace

std::unique_ptr<rest::Sheet> followWindow(ui::ArrangeScreen* a, const std::string& id, Hooks h) {
  song::Song* S = songIn(a);
  int t, c;
  if (!S || !S->findClip(id, t, c)) return nullptr;
  if (S->freeOf({id}).empty()) return nullptr;  // locked: its note says so
  const Value rev = S->clipValue(id).get("cd").get("rev");
  if (rev.isBool() ? rev.boolean() : rev.isNum() && rev.num() != 0) { say(h, "Turn Reverse off first: the beats are found in the recording as it was played", 2); return nullptr; }
  auto w = std::make_unique<Follow>(a, id, std::move(h));
  if (!w->load()) return nullptr;
  return w;
}

}  // namespace fn::timing
