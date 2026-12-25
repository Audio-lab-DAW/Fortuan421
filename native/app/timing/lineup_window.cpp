// Fortuan Native: "Line up with the lead": the words of a second voice (a double, a backing vocal, an amp next to its DI) go onto the
// words of the lead. Only the second clip gets warp markers; the lead is never touched. The window shows both, with a line from every
// word to its twin; "How tight" pulls them together before and after they are written, as the same undo step.
// docs/native-ui/tempo-lineup.md; what it hears: timing/lineup.h; what it writes: song/tempo_follow.cpp.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

#include "arrange/arrange.h"
#include "include/core/SkCanvas.h"
#include "rest/analysis.h"
#include "timing/lineup.h"
#include "timing/timing_util.h"

namespace fn::timing {
using fm::Value;
using rest::drawText;
using ui::Ctx;
using ui::Label;
using ui::View;

namespace {
constexpr float kW = 720, kRow = 92, kGap = 34;
constexpr double kReach = .5;  // how far apart the same word may be, seconds

bool reversed(const Value& c) { const Value v = c.get("cd").get("rev"); return v.isBool() ? v.boolean() : v.isNum() && v.num() != 0; }

class Lineup : public rest::Sheet {
 public:
  Lineup(ui::ArrangeScreen* a, std::vector<std::string> ids, const std::string& lead, Hooks h) : Sheet("Line up with the lead", kW + 28), fScreen(a), fHooks(std::move(h)), fIds(std::move(ids)), fLead(lead) {
    View* top = body->add<View>();
    top->row().alignItems(1).gap(10);
    fPick = top->add<Pick>("Lead", [this] { return leads(); }, fLead, [this](const std::string& k) { again(k); });
    fPick->tip = "The track the words are taken from. It is never changed.";
    top->add<View>()->grow();
    fHead = top->add<Label>("Listening…", 2, Label::Ink);
    fHead->lines(1);
    fPic = body->add<Canvas>(kW, 2 * kRow + kGap);
    fPic->tip = "Above the lead, below the clip that moves. Scroll to move along, with Cmd or Ctrl to zoom.";
    fPic->hint = "Scroll: move along · Mod+Scroll: zoom";
    fPic->draw = [this](SkCanvas* c, const SkRect& r, const Ctx& x) { paintAll(c, r, x); };
    fPic->wheel = [this](const ScrollEvent& e, SkPoint p) { return wheel(e, p); };
    fPic->head = [this] { const double t = fPlayA + seconds() - fPlay; return fPlay > 0 && t < fPlayZ ? std::max(0.f, X(t)) : (stopped(), -1.f); };
    View* b = body->add<View>();
    b->row().alignItems(1).gap(6);
    b->add<Label>("How tight", 1, Label::Lab)->lines(1).shrink(0);
    fTight = b->add<ui::Slider>(170.f);
    fTight->tip = "100 %: every word starts and ends with the lead. Less: some of the second voice's own timing stays.";
    fTight->defaultValue = 1;
    fTight->setValue(1);
    fTight->onRelease = true;  // the sound is made anew for every value: when the mouse lets go
    fTight->onDrag = [this](float v) { show(v); };
    fTight->onChange = [this](float v) { show(v); if (applied()) write(); };
    fPct = b->add<Label>("100 %", 1, Label::Ink);
    fPct->mono().lines(1).width(44);
    b->add<View>()->grow();
    fListen = b->add<ui::Button>("▶ Both", [this] { listen(); });
    fListen->tip = "The lead on the left, the second voice as it is in the song now on the right";
    b->add<ui::Button>("Close", [this] { close(); });
    fGo = b->add<ui::Button>("Line up", [this] { go(); });
    fGo->setOn(true);
    fGo->setEnabled(false);
  }
  ~Lineup() override { if (fPlay > 0 && ui::View::alive(fScreen)) fScreen->engine().previewStop(); }
  std::string describe() const override { return "Line up with the lead"; }

  bool load() {
    song::Song* S = songIn(fScreen);
    if (!S) return false;
    fSecond.clear();
    fList.clear();
    fNow.clear();
    fA = 1e300;
    fZ = -1e300;
    std::set<std::string> own;
    for (const std::string& id : fIds) {
      Part p;
      int t, c;
      if (!S->findClip(id, t, c)) continue;
      if (!partOf(*S, id, p)) { say(fHooks, "This clip's audio is not loaded", 2); return false; }
      own.insert(id);
      fTrack = S->tracks[(size_t)t].id;
      fColor2 = S->tracks[(size_t)t].color;
      fName2 = S->tracks[(size_t)t].name;
      fA = std::min(fA, p.a);
      fZ = std::max(fZ, p.z);
      fList.push_back({id, S->clipValue(id), {}});
      fNow.push_back(fList.back().was);
      fSecond.push_back(std::move(p));
    }
    if (fSecond.empty()) return false;
    fA = std::max(0.0, fA - kReach);
    fZ += kReach;
    fV0 = fA;
    fV1 = std::min(fZ, fA + 12);  // a few phrases to begin with
    if (fZ - fA < 16) fV1 = fZ;
    fLeads.clear();
    const int li = S->trackIndex(fLead);
    if (li < 0) return false;
    fColor1 = S->tracks[(size_t)li].color;
    fName1 = S->tracks[(size_t)li].name;
    for (const song::Clip& k : S->tracks[(size_t)li].clips) {
      Part p;
      if (k.midi || k.mute || own.count(k.id) || S->tempo.secOf(k.start) > fZ || S->tempo.secOf(k.start + k.len) < fA) continue;
      if (reversed(S->clipValue(k.id))) continue;
      if (partOf(*S, k.id, p)) fLeads.push_back(std::move(p));
    }
    fShown = 0;  // the words where they are now
    fGo->setEnabled(false);
    if (fLeads.empty()) { fHead->setText("No lead here"); note->setText("There is no audio on \"" + fName1 + "\" where this clip plays. Pick another lead."); fWave1 = {}; fPic->invalidate(); return true; }
    fHead->setText("Listening…");
    note->setText("");
    ui::View* me = this;
    const int gen = ++fGen;
    work(fHooks, [this, me, gen, L = fLeads, R = fSecond, a = fA, z = fZ]() -> std::function<void()> {
      struct Heard { Wave w1, w2; std::vector<Pull> pulls; };
      auto H = std::make_shared<Heard>();
      H->pulls = lineUp(framesIn(L, a, z), framesIn(R, a, z), kReach);
      H->w1 = waveOf(L, a, z);
      H->w2 = waveOf(R, a, z);
      return [this, me, gen, H] {
        if (!ui::View::alive(me) || gen != fGen) return;
        fWave1 = std::move(H->w1);
        fWave2 = std::move(H->w2);
        heard(H->pulls);
      };
    });
    return true;
  }

 private:
  float X(double t) const { return (float)((t - fV0) / (fV1 - fV0) * kW); }
  Pick::Items leads() const {
    Pick::Items o;
    song::Song* S = songIn(fScreen);
    if (!S) return o;
    for (const song::Track& t : S->tracks) {
      if (t.id == fTrack || (fTrack.empty() && !fIds.empty() && std::any_of(t.clips.begin(), t.clips.end(), [&](const song::Clip& c) { return c.id == fIds[0]; }))) continue;
      if (std::any_of(t.clips.begin(), t.clips.end(), [](const song::Clip& c) { return !c.midi; })) o.push_back({t.id, t.name});
    }
    return o;
  }
  void again(const std::string& lead) {
    if (applied()) {  // another lead: from the clip as it was before
      song::Song* S = songIn(fScreen);
      S->amendNext();
      S->lineUpClips(fList, 0);
      fScreen->edited();
      fSteps = 0;
    }
    fLead = lead;
    if (!load()) close();
  }
  void heard(const std::vector<Pull>& pulls) {
    double most = 0, sum = 0;
    int words = 0;
    fPulls = pulls;
    for (Pull& p : fPulls) { p.from += fA; p.to += fA; if (p.start) { const double d = std::fabs(p.from - p.to); most = std::max(most, d); sum += d; ++words; } }
    for (size_t i = 0; i < fList.size(); ++i)
      for (const Pull& p : fPulls) if (p.from > fSecond[i].a - .02 && p.from < fSecond[i].z + .02) fList[i].ties.push_back({p.from, p.to});
    if (!words) {
      fHead->setText("Nothing to line up");
      note->setText("No words were found that both recordings have.");
    } else {
      char s[160];
      std::snprintf(s, sizeof s, "%d places, up to %.0f ms apart, %.0f on average", words, most * 1000, sum / words * 1000);
      fHead->setText(s);
      note->setText("Line up sets warp markers in \"" + fName2 + "\" only. \"" + fName1 + "\" stays as it is.");
      fGo->setEnabled(true);
    }
    fPic->invalidate();
  }
  void show(float v) {
    char s[16];
    std::snprintf(s, sizeof s, "%d %%", (int)std::lround(v * 100));
    fPct->setText(s);
    fAmount = fShown = v;
    fPic->invalidate();
  }
  // what this window wrote is the song's newest step and nobody changed it since
  bool applied() const {
    song::Song* S = songIn(fScreen);
    return S && fSteps && S->history().undoSteps().size() == fSteps && S->undoLabel() == "Line up with the lead" && same();
  }
  bool same() const {
    song::Song* S = songIn(fScreen);
    for (size_t i = 0; S && i < fList.size(); ++i) if (!fm::equal(S->clipValue(fList[i].id), fNow[i])) return false;
    return S != nullptr;
  }
  void go() {
    if (!applied()) {
      song::Song* S = songIn(fScreen);
      bool before = S != nullptr;
      for (const auto& u : fList) before = before && fm::equal(S->clipValue(u.id), u.was);
      if (!before) {  // changed meanwhile: what is shown here is not in the song any more
        fSteps = 0;
        if (!load()) { close(); return; }
        note->setText("The clip was changed, so it is listened to again. Have a look, then press Line up.");
        return;
      }
      fSteps = 0;
    }
    write();
  }
  void write() {
    song::Song* S = songIn(fScreen);
    const bool amend = applied();
    if (amend) S->amendNext();
    if (!S->lineUpClips(fList, fAmount)) { S->amendNext(false); if (!amend) note->setText("They are together already."); return; }
    fSteps = S->history().undoSteps().size();
    for (size_t i = 0; i < fList.size(); ++i) fNow[i] = S->clipValue(fList[i].id);
    fScreen->edited();
    fShown = fAmount;
    note->setText("Lined up. How tight changes it further; Undo brings the clip back as it was.");
    fPic->invalidate();
  }

  // where a second of the second clip is with the slider where it stands
  double moved(double t) const {
    if (fPulls.empty()) return t;
    auto to = [&](const Pull& p) { return p.from + fShown * (p.to - p.from); };
    if (t <= fPulls.front().from) return t + to(fPulls.front()) - fPulls.front().from;
    if (t >= fPulls.back().from) return t + to(fPulls.back()) - fPulls.back().from;
    size_t i = 1;
    while (i + 1 < fPulls.size() && fPulls[i].from < t) ++i;
    const Pull &a = fPulls[i - 1], &z = fPulls[i];
    return to(a) + (to(z) - to(a)) * (t - a.from) / std::max(1e-6, z.from - a.from);
  }
  void paintAll(SkCanvas* c, const SkRect& r, const Ctx& x) {
    const ui::Theme& th = x.th;
    auto row = [&](float y, const Wave& w, SkColor col, const std::string& name, bool second) {
      float top = 1e-3f;
      for (float v : w.v) top = std::max(top, v);
      const SkPaint p = fillOf(ui::withAlpha(th.clipCol(col), .85f));
      std::vector<float> h((size_t)kW + 1, 0.f);
      const double bin = w.bin, per = (fV1 - fV0) / kW;
      for (size_t i = 0; i < w.v.size(); ++i) {
        const double t0 = w.a + (double)i * bin;
        if (w.v[i] <= 0 || t0 < fV0 - 2 * kReach || t0 > fV1 + 2 * kReach) continue;
        const double a = second ? moved(t0) : t0, z = second ? moved(t0 + bin) : t0 + bin;
        for (int k = std::max(0, (int)((a - fV0) / per)), e = std::min((int)kW - 1, (int)((z - fV0) / per)); k <= e; ++k) h[(size_t)k] = std::max(h[(size_t)k], w.v[i] / top);
      }
      for (int i = 0; i < (int)kW; ++i) if (const float q = h[(size_t)i] * kRow * .46f; q > .2f) c->drawRect(SkRect::MakeLTRB((float)i, y + kRow / 2 - q, (float)i + 1, y + kRow / 2 + q), p);
      drawText(c, x, name, 6, y + 13, 11, th.lab);
    };
    row(0, fWave1, fColor1, fName1, false);
    row(kRow + kGap, fWave2, fColor2, fName2, true);
    c->drawRect(SkRect::MakeLTRB(0, kRow, r.width(), kRow + 1), fillOf(th.line));
    c->drawRect(SkRect::MakeLTRB(0, kRow + kGap - 1, r.width(), kRow + kGap), fillOf(th.line));
    // every word to its twin: green where they are together
    float free = -10;
    for (const Pull& p : fPulls) {
      const double now = p.from + fShown * (p.to - p.from);
      const float a = X(p.to), z = X(now);
      if (std::max(a, z) < 0 || std::min(a, z) > r.width() || (!p.start && a - free < 3)) continue;
      const bool there = std::fabs(now - p.to) < .012;
      SkPaint l = fillOf(ui::withAlpha(there ? th.ok : th.ink, p.start ? .95f : .45f));
      l.setStyle(SkPaint::kStroke_Style);
      l.setStrokeWidth(p.start ? 1.5f : 1.f);
      c->drawLine(a, kRow - 14, a, kRow, l);
      c->drawLine(a, kRow, z, kRow + kGap, l);
      c->drawLine(z, kRow + kGap, z, kRow + kGap + 14, l);
      free = a;
    }
  }
  bool wheel(const ScrollEvent& e, SkPoint p) {
    const double len = fV1 - fV0, all = fZ - fA;
    if (all <= 0) return true;
    double a = fV0, l = len;
    if (e.pinch || (e.mods & (kCmd | kCtrl))) {
      const double at = fV0 + p.x() / kW * len;
      l = std::clamp(len * std::exp(-(double)e.dy * .01), std::min(.5, all), all);
      a = at - (at - fV0) * l / len;
    } else a -= (std::fabs(e.dx) > std::fabs(e.dy) ? e.dx : e.dy) / kW * len;
    a = std::clamp(a, fA, std::max(fA, fZ - l));
    if (a == fV0 && l == len) return true;
    fV0 = a;
    fV1 = a + l;
    fPic->invalidate();
    return true;
  }

  void stopped() { if (fPlay > 0) { fPlay = 0; fListen->setText("▶ Both"); } }
  void listen() {
    song::Engine& en = fScreen->engine();
    en.previewStop();
    if (fPlay > 0) { stopped(); return; }
    fPlayA = fV0;
    fPlayZ = std::min(fZ, fV0 + 90);
    const double sr = 48000;
    const size_t n = (size_t)((fPlayZ - fPlayA) * sr) + 1;
    std::vector<float> L(n, 0.f), R(n, 0.f), none(n, 0.f);
    auto one = [&](const std::vector<Part>& ps, std::vector<float>& to) {
      std::vector<float> l(n, 0.f), r(n, 0.f);
      for (const Part& p : ps) soundInto(p, fPlayA, l, r, sr);
      float top = 1e-3f;
      for (size_t i = 0; i < n; ++i) { l[i] = .5f * (l[i] + r[i]); top = std::max(top, std::fabs(l[i])); }
      for (size_t i = 0; i < n; ++i) to[i] = l[i] * .5f / top;
    };
    one(fLeads, L);
    std::vector<Part> now;
    if (song::Song* S = songIn(fScreen)) for (const Part& q : fSecond) { Part p; if (partOf(*S, q.id, p)) now.push_back(std::move(p)); }
    one(now, R);
    en.preview(L, R, sr);
    fPlay = seconds();
    fListen->setText("■ Stop");
    fPic->play();
  }

  ui::ArrangeScreen* fScreen;
  Hooks fHooks;
  std::vector<std::string> fIds;
  std::string fLead, fTrack, fName1, fName2;
  std::vector<Part> fLeads, fSecond;
  std::vector<song::Song::LineUp> fList;  // the clips that move, as they were, with where their words go
  std::vector<Value> fNow;                // as this window left them in the song
  std::vector<Pull> fPulls;               // seconds of the song
  Wave fWave1, fWave2;
  SkColor fColor1 = 0, fColor2 = 0;
  double fA = 0, fZ = 1, fV0 = 0, fV1 = 1, fAmount = 1, fShown = 0, fPlay = 0, fPlayA = 0, fPlayZ = 0;
  size_t fSteps = 0;  // the undo steps there were after this window's own one
  int fGen = 0;
  Pick* fPick;
  Label *fHead, *fPct;
  Canvas* fPic;
  ui::Slider* fTight;
  ui::Button *fListen, *fGo;
};
}  // namespace

std::unique_ptr<rest::Sheet> lineUpWindow(ui::ArrangeScreen* a, const std::string& id, Hooks h) {
  song::Song* S = songIn(a);
  int t, c;
  if (!S || !S->findClip(id, t, c)) return nullptr;
  const song::Track& T = S->tracks[(size_t)t];
  const song::Clip& k = T.clips[(size_t)c];
  if (k.midi) { say(h, "Line up works on audio clips", 2); return nullptr; }
  if (S->freeOf({id}).empty()) return nullptr;  // locked: its note says so
  // the clips that move: this one, its repeats, and what else is picked on its track. The lead: another picked clip's track
  std::vector<std::string> ids = S->chainOf(id);
  std::set<std::string> in(ids.begin(), ids.end());
  int lead = -1;
  for (const std::string& s : a->selected()) {
    int i, k2;
    if (!S->findClip(s, i, k2) || S->tracks[(size_t)i].clips[(size_t)k2].midi) continue;
    if (i == t) { if (!S->held(s) && in.insert(s).second) ids.push_back(s); }
    else if (lead < 0 || i < lead) lead = i;
  }
  auto plays = [&](int i) {
    for (const song::Clip& q : S->tracks[(size_t)i].clips) if (!q.midi && !q.mute && q.start < k.start + k.len - 1e-6 && q.start + q.len > k.start + 1e-6) return true;
    return false;
  };
  const int n = (int)S->tracks.size();
  for (int d = 1; d < n && lead < 0; ++d) {  // the closest track that has audio there, the one above first
    if (t - d >= 0 && plays(t - d)) lead = t - d;
    else if (t + d < n && plays(t + d)) lead = t + d;
  }
  if (lead < 0) { say(h, "No other audio plays at this moment: put the lead on a track of its own", 2); return nullptr; }
  for (const std::string& s : ids) if (reversed(S->clipValue(s))) { say(h, "Turn Reverse off first: the words are matched in the recording as it was sung or played", 2); return nullptr; }
  auto w = std::make_unique<Lineup>(a, ids, S->tracks[(size_t)lead].id, std::move(h));
  if (!w->load()) return nullptr;
  return w;
}

namespace {
Hooks hooksOf(AppCore& app) {
  AppCore* ap = &app;
  return {[ap](const std::string& text, int kind) { ap->ui().notify(text, kind); }, [ap](std::function<std::function<void()>()> w) { rest::background(*ap, std::move(w)); }};
}
}  // namespace
void openFollow(AppCore& app, const std::string& id) {
  if (auto w = followWindow(app.arrangement(), id, hooksOf(app))) rest::openSheet(app, "tempoFollow", std::move(w));
}
void openLineUp(AppCore& app, const std::string& id) {
  if (auto w = lineUpWindow(app.arrangement(), id, hooksOf(app))) rest::openSheet(app, "lineUp", std::move(w));
}

void install(AppCore& app, rest::Reg& C) {
  AppCore* ap = &app;
  auto one = [ap](bool audio) -> std::string {  // the picked clip the command means
    song::Song* S = rest::songOf(*ap);
    if (!S) { rest::needSong(*ap); return ""; }
    std::string best;
    int low = -1;
    for (const std::string& s : ap->arrangement()->selected()) {
      int t, c;
      if (!S->findClip(s, t, c) || (audio && S->tracks[(size_t)t].clips[(size_t)c].midi)) continue;
      if (t > low) { low = t; best = s; }  // of several, the lowest: a second voice stands below its lead
    }
    if (best.empty()) ap->ui().notify(audio ? "Select an audio clip first." : "Select a clip first.", 2);
    return best;
  };
  C("clip.tempoFollow", "Make the tempo follow this clip…", "Edit", "tempo map follow playing free time beat detect click recording rubato", [ap, one] { if (const std::string id = one(false); !id.empty()) openFollow(*ap, id); });
  C("clip.lineUp", "Line up with the lead…", "Edit", "align vocals doubles backing vocalign lead warp tight words di amp", [ap, one] { if (const std::string id = one(true); !id.empty()) openLineUp(*ap, id); });
}

}  // namespace fn::timing
