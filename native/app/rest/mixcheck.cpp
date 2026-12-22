// Fortuan Native (task W1-E): Check my mix: everything the measurements find in one sorted list, with Show me and Fix; the
// Clashes and the Fit to headroom windows are the same list with one kind of finding. The other checks: mixwin.cpp.
#include "rest/mixcheck.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

#include "ai/ai.h"
#include "arrange/arrange.h"
#include "devices/catalog.h"
#include "devices/song_link.h"
#include "frame/frame.h"
#include "rest/analysis.h"
#include "rest/mixstore.h"
#include "rest/mixwin.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "samples/install.h"

namespace fn::rest {

using fm::Value;
using ui::withAlpha;

namespace {
constexpr float kW = 640, kPageH = 392;

SkPaint fillP(SkColor c) { SkPaint p; p.setColor(c); p.setAntiAlias(true); return p; }
SkPaint lineP(SkColor c, float w = 1.5f) { SkPaint p = fillP(c); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(w); return p; }
double db20(double v) { return v > 1e-7 ? 20 * std::log10(v) : -140; }
std::string dbs(double v) { char b[24]; std::snprintf(b, sizeof b, "%.1f", v); return v <= -120 ? "-inf" : b; }
std::string fit(const Ctx& x, std::string s, float size, float w) {  // the text, shortened to w points
  const SkFont f = x.text.inter(400, size);
  auto W = [&](const std::string& t) { return f.measureText(t.data(), t.size(), SkTextEncoding::kUTF8); };
  if (W(s) <= w) return s;
  while (s.size() > 1 && W(s + "\xE2\x80\xA6") > w) { while (s.size() > 1 && (s.back() & 0xC0) == 0x80) s.pop_back(); s.pop_back(); }
  return s + "\xE2\x80\xA6";
}
std::string barOf(double beat) { char b[32]; std::snprintf(b, sizeof b, "bar %d.%d", (int)std::floor(beat / 4) + 1, (int)std::floor(std::fmod(beat, 4)) + 1); return b; }

std::vector<Clip0> clipped(AppCore& app) {
  std::vector<Clip0> out;
  if (!app.samples()) return out;
  for (auto& p : app.samples()->clipLog.places()) {
    auto it = std::find_if(out.begin(), out.end(), [&](const Clip0& c) { return c.track == p.track; });
    if (it == out.end()) { out.push_back({p.track, p.hits, p.firstBeat, p.peak}); continue; }
    it->hits += p.hits;
    if (p.peak > it->peak) { it->peak = p.peak; it->beat = p.firstBeat; }
  }
  return out;
}

// ---- one line of the list
class FindingRow : public ui::Box {
 public:
  FindingRow(AppCore& app, const Finding& f) : ui::Box(ui::Box::Panel, 6, true) {
    AppCore* ap = &app;
    row().alignItems(1).gap(10).padding(8, 10);
    View* l = add<View>();
    l->gap(2).grow().shrink(1);
    l->add<ui::Label>(f.title, 2, ui::Label::Ink, 600)->lines(2);
    if (!f.detail.empty()) l->add<ui::Label>(f.detail, 1, ui::Label::Lab)->lines(3);
    if (f.fix != Finding::None) l->add<ui::Label>("Fix: " + f.fixText, 1, ui::Label::Accent)->lines(2);
    if (f.beat >= 0 || (!f.tracks.empty() && !f.tracks[0].empty()))
      add<ui::Button>("Show me", [ap, f] { showFinding(*ap, f); })->tip = f.beat >= 0 ? "Go to " + barOf(f.beat) : "Select the track";
    if (f.fix != Finding::None) add<ui::Button>("Fix", [ap, f] { applyFix(*ap, f); })->tip = f.fixText + " (one undo step)";
  }
};

// ======================================================================= the window
class MixSheet : public Sheet {
 public:
  // `kind` "" = everything, with a button for each kind; else a window of that kind alone
  MixSheet(AppCore& app, const std::string& title, const std::string& kind) : Sheet(title, kW), fApp(app), fKind(kind), fAll(kind.empty()) {
    fPage = body->add<View>();
    fPage->height(kPageH).gap(6);
    fAgain = add<ui::Button>("Measure again", [this] { MixStore::of(fApp).want(); });
    fAgain->setHidden(true);
    MixStore& st = MixStore::of(app);
    fHad = st.latest();
    st.listen(this, [this] { changed(); }, true);
    if (!st.fresh()) st.want();
  }
  ~MixSheet() override { if (fApp.ui().root()) MixStore::of(fApp).forget(this); }
  void hoverChanged() override { MixStore::of(fApp).look(); }  // the loop's borders were dragged: no edit tells about that
  void show() { MixStore::of(fApp).look(); fill(); }
  void wake(double) override { fill(); }  // a chip was clicked: the page is made anew after the click, not inside it

 private:
  // something about the measurements changed: the page again when they are new, else only the line below
  void changed() {
    auto s = MixStore::of(fApp).latest();
    if (s != fHad) { fHad = s; wakeAt(now()); return; }
    say();
  }
  void say() {
    MixStore& st = MixStore::of(fApp);
    std::string m = st.status();
    if (m.empty() && fHad) m = "Measured over " + fHad->what + ", every track after its devices.";
    if (!st.wanted() && fHad && !st.fresh()) m += ".";
    if (m != fSaid) { fSaid = m; note->setText(m); }
    const bool again = fHad && !st.fresh() && !st.wanted();
    if (again == fAgain->hidden()) fAgain->setHidden(!again);
  }
  void fill() {
    fPage->clearChildren();
    if (!songOf(fApp)) wait("Open a song first.");
    else if (!fHad) wait("Listening to every track once. This runs quietly in the background and stops when you press Play.");
    else fillFix();
    say();
    fPage->relayout();
    invalidate();
  }
  void wait(const std::string& t) { fPage->add<ui::Label>(t, 2, ui::Label::Mut)->lines(3); }

  void fillFix() {
    const auto all = mixFindings(fApp);
    std::vector<std::pair<std::string, int>> kinds;
    for (auto& f : all) {
      auto it = std::find_if(kinds.begin(), kinds.end(), [&](auto& k) { return k.first == f.kind; });
      if (it == kinds.end()) kinds.push_back({f.kind, 1}); else ++it->second;
    }
    if (fAll) {
      if (!fKind.empty() && std::none_of(kinds.begin(), kinds.end(), [&](auto& k) { return k.first == fKind; })) kinds.push_back({fKind, 0});
      View* chips = fPage->add<View>();
      chips->row().wrap().gap(6);
      auto chip = [&](const std::string& k, const std::string& t) {
        ui::Button* b = chips->add<ui::Button>(t, [this, k] { fKind = k; wakeAt(now()); });
        b->setOn(fKind == k);
      };
      chip("", "All " + std::to_string(all.size()));
      for (auto& k : kinds) chip(k.first, std::string(kindName(k.first)) + " " + std::to_string(k.second));
    }
    auto* sc = fPage->add<ui::ScrollView>();
    sc->grow().shrink(1);
    View* list = sc->content();
    list->gap(6);
    int n = 0;
    for (auto& f : all) if (fKind.empty() || f.kind == fKind) { list->add<FindingRow>(fApp, f); ++n; }
    if (!n) list->add<ui::Label>(fKind.empty() ? "Nothing to fix: levels, low end and mono look fine." : "Nothing found here.", 2, ui::Label::Mut);
  }

  AppCore& fApp;
  std::string fKind;
  bool fAll;
  View* fPage = nullptr;
  ui::Button* fAgain = nullptr;
  MixStore::Snap fHad;
  std::string fSaid;
};
}  // namespace

std::vector<Finding> mixFindings(AppCore& app) {
  auto s = MixStore::of(app).latest();
  return s && songOf(app) ? findAll(*s, trackInfos(app), clipped(app)) : std::vector<Finding>();
}

void showFinding(AppCore& app, const Finding& f) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = songOf(app);
  if (!A || !S) return;
  const int t = f.tracks.empty() ? -1 : S->trackIndex(f.tracks[0]);
  if (t >= 0) { A->selectTrack(t); app.showDevices(true); }
  if (f.beat >= 0) A->locate(std::floor(f.beat));
  A->viewChanged();
}

namespace {
// the track's devices with one more Pro EQ at the end, with this one band
Value withBand(song::Song& S, int t, const dev::Band& b) {
  Value F = S.trackValue(t).get("fx");
  std::vector<Value> xs;
  for (size_t i = 0; i < F.size(); ++i) xs.push_back(F.at(i));
  const dev::DeviceDef* d = dev::Catalog::get().fx("eq");
  if (!d) return Value();
  dev::DeviceState st = dev::DeviceState::fresh(*d, "mx" + std::to_string(S.history().seq()) + "-" + std::to_string(t));
  st.bands = {b};
  xs.push_back(dev::fxValue(Value(), st));
  return fm::makeArr(std::move(xs));
}
}  // namespace

bool applyFix(AppCore& app, const Finding& f) {
  song::Song* S = songOf(app);
  if (!S || f.fix == Finding::None || f.tracks.empty()) return false;
  const size_t before = S->history().undoSteps().size();
  const int t = S->trackIndex(f.tracks[0]);
  if (t < 0) return false;
  const std::string name = S->tracks[t].name;
  const double g = std::pow(10, f.amount / 20);
  switch (f.fix) {
    case Finding::Fit:
      for (auto& id : f.tracks) { const int i = S->trackIndex(id); if (i >= 0) S->setTrackNum(i, "vol", S->tracks[i].vol / g); }
      break;
    case Finding::TrimDown: {
      const Value v = S->trackValue(t).get("trim");
      const double vol = S->tracks[t].vol;
      S->setMixValue(t, "trim", Value::num(std::round(((v.isNum() ? v.num() : 0) - f.amount) * 100) / 100));
      S->setTrackNum(t, "vol", std::min(1.25, vol * g));
      break;
    }
    case Finding::Width: S->setMixValue(t, "width", Value::num(f.amount)); break;
    case Finding::LowCut: { dev::Band b; b.t = "highpass"; b.f = f.hz; b.q = .7; S->setTrackDevices(t, "fx", withBand(*S, t, b), false); break; }
    case Finding::Dip: { dev::Band b; b.t = "peaking"; b.f = f.hz; b.q = 1.4; b.g = -f.amount; S->setTrackDevices(t, "fx", withBand(*S, t, b), false); break; }
    default: return false;
  }
  if (S->history().undoSteps().size() <= before) return false;
  S->squashSince(before, "Mix check: " + (f.fix == Finding::Fit ? std::string("fit to headroom") : name));
  app.arrangement()->edited(true);
  app.ui().notify(f.fixText, 1);
  MixStore::of(app).want();
  return true;
}

void lowCut(AppCore& app, const std::string& track, double hz) {
  Finding f;
  f.kind = "highpass";
  f.tracks = {track};
  f.fix = Finding::LowCut;
  f.hz = hz;
  song::Song* S = songOf(app);
  const int t = S ? S->trackIndex(track) : -1;
  if (t < 0) return;
  // a Pro EQ of the track that has a cut already keeps it when it is at least that high; a switched-off one is used
  Value F = S->trackValue(t).get("fx");
  for (size_t i = 0; i < F.size(); ++i) {
    const Value d = F.at(i), B = d.get("p").get("bands");
    if (d.get("type").str() != "eq" || (d.get("on").isBool() && !d.get("on").boolean()) || !B.isArr()) continue;
    for (size_t q = 0; q < B.size(); ++q) {
      const Value b = B.at(q);
      if (b.get("t").str() != "highpass") continue;
      const bool on = !(b.get("on").isBool() && !b.get("on").boolean());
      if (on && b.get("f").num() >= hz) { app.ui().notify(S->tracks[t].name + " is already cut under " + std::to_string((int)b.get("f").num()) + " Hz.", 0); return; }
      const Value nb = fm::objWith(fm::objWith(fm::objWith(b, fm::key("on"), Value::boolean(true)), fm::key("f"), Value::num(hz)), fm::key("q"), Value::num(.7071));
      auto with = [](const Value& arr, size_t at, const Value& v) { std::vector<Value> xs; for (size_t k = 0; k < arr.size(); ++k) xs.push_back(k == at ? v : arr.at(k)); return fm::makeArr(std::move(xs)); };
      S->setTrackDevices(t, "fx", with(F, i, fm::objWith(d, fm::key("p"), fm::objWith(d.get("p"), fm::key("bands"), with(B, q, nb)))), false);
      app.arrangement()->edited(true);
      app.ui().notify(S->tracks[t].name + ": a gentle high-pass at " + std::to_string((int)hz) + " Hz on its Pro EQ. Undo takes it back.", 1);
      return;
    }
  }
  f.fixText = S->tracks[t].name + ": a gentle high-pass at " + std::to_string((int)hz) + " Hz on a new Pro EQ. Undo takes it back.";
  applyFix(app, f);
}

void openMixCheck(AppCore& app, const std::string& kind) {
  if (kind == "hot" || kind == "quiet") return openGainStaging(app);
  if (kind == "mono") return openMonoLoss(app);
  if (kind == "highpass") return openHighPass(app);
  if (kind == "tune") return openKickBass(app);
  if (!songOf(app)) return needSong(app);
  const std::string id = kind == "clash" || kind == "headroom" ? "mix." + kind : "mixCheck";
  auto* s = static_cast<MixSheet*>(findSheet(id));
  if (!s) s = static_cast<MixSheet*>(openSheet(app, id, std::make_unique<MixSheet>(app, kind == "clash" ? "Clashes between tracks" : kind == "headroom" ? "Fit to headroom" : "Check my mix", id == "mixCheck" ? "" : kind)));
  s->show();
}

std::string mixAnswer(AppCore& app, const std::string& kind) {
  if (!songOf(app)) return "No song is open: open one and ask again.";
  MixStore& st = MixStore::of(app);
  auto s = st.latest();
  if (!s || !st.fresh()) {
    openMixCheck(app);
    return "I am measuring every track after its effects now. Check my mix lists what I find, with Show me and Fix; ask again when it is done and I go through it with you.";
  }
  const auto tr = trackInfos(app);
  const int m = s->find("@master");
  std::string out = "Measured every track over " + s->what + ", after its effects.";
  if (m >= 0) out += " Mix: peak " + dbs(s->per[m].outPeakDb) + " dBFS, " + dbs(s->per[m].outLufs) + " LUFS.";
  out += "\n";
  int n = 0;
  for (auto& f : mixFindings(app)) {
    if (!kind.empty() && f.kind != kind) continue;
    if (++n > 12) continue;
    out += "\xE2\x80\xA2 " + f.title + ". " + f.detail + (f.fix != Finding::None ? " Fix: " + f.fixText + "." : "") + (f.beat >= 0 ? " (" + barOf(f.beat) + ")" : "") + "\n";
  }
  if (n > 12) out += "and " + std::to_string(n - 12) + " more in Check my mix.\n";
  if (!n) out += kind.empty() ? "Nothing to fix: levels, low end and mono look fine.\n" : "Nothing found for this check.\n";
  if (app.ai()) app.ai()->lastMixReport = mixReport(*s, tr);
  return out;
}

// every check has its own window under the name it always had (Ilja, 22 Dec 2026)
void installMix(AppCore& app, Reg& C) {
  AppCore* ap = &app;
  C("ni.mixCheck", "Check my mix (levels, clashes, mono, high-pass)", "View", "check my mix analyse loudness lufs levels", [ap] { openMixCheck(*ap); });
  C("ni.gainStaging", "Gain staging check (tracks too hot or too quiet, the master's headroom)", "View", "gain level headroom hot", [ap] { openGainStaging(*ap); });
  C("ni.clashes", "Show clashes between tracks", "View", "masking clash frequency", [ap] { openMixCheck(*ap, "clash"); });
  C("ni.monoLoss", "Mono loss map (what each track loses in mono)", "View", "mono phase width", [ap] { openMonoLoss(*ap); });
  C("ni.hpHints", "High-pass hints (tracks with low end they do not need)", "View", "high pass low cut rumble", [ap] { openHighPass(*ap); });
  C("mix.mfit", "Fit to headroom (the song's loudest moments and the tracks that make them)", "Mix", "headroom loudest peak fit limiter", [ap] { openMixCheck(*ap, "headroom"); });
  C("ni.levelJourney", "Level journey of the selected track (level after each device)", "View", "gain staging level device chain journey", [ap] { openJourney(*ap); });
  C("ni.freqMap", "Frequency map of the whole song", "View", "frequency map masking spectrum tracks", [ap] { openFreqMap(*ap); });
  C("ni.kickBass", "Kick and bass lab (is the kick in tune with the bass?)", "View", "kick bass tune pitch low end lab", [ap] { openKickBass(*ap); });
  C("ni.clipExplain", "Why is this clipping? (where it clipped)", "View", "clipping explain overs", [ap] { openClipWhy(*ap); });
  if (app.ai()) app.ai()->mixAnswer = [ap](const std::string& kind) { return mixAnswer(*ap, kind); };
}

}  // namespace fn::rest
