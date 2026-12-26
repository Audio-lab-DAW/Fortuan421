// Fortuan Native: reference tracks, as in the old app (references.h). Up to eight finished songs, each brought to one loudness
// (the mix's, -14 or -9 LUFS) with a trim on top. Shift+X flips between the mix and the last one, at the same place in the song
// or at its own cue. The engine plays the reference before the listening modes, in place of the mix, which keeps running
// (native/engine/mix/np_reference.h): the meters and the mix's spectrum still read it.
// Song: S.refs = [{path, name, lufs, trim (dB), at ("pos" | "cue"), cue (s)}], S.refT = {t: "mix" | "a" | "b", mix: LUFS}.
#include "rest/references.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <set>

#include "arrange/arrange.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"
#include "frame/frame.h"
#include "json.h"
#include "mixer/mixer.h"
#include "rest/analysis.h"
#include "rest/mixstore.h"
#include "rest/rest_util.h"
#include "../../dsp/al_fft.h"

namespace fn::rest {

namespace fs = std::filesystem;
using fm::Value;

// ================================================================================================ pure
constexpr int kN = 8192;
double thirdHz(int k) { return 31.25 * std::pow(2, k / 3.0); }
namespace {
double lowEdge(int k) { return thirdHz(k) * std::pow(2, -1 / 6.0); }
struct Group { const char* name; int a, b; const char* range; };
const Group kGroups[] = {{"Low", 0, 6, "31 to 125 Hz"}, {"Low-mid", 7, 12, "160 to 500 Hz"}, {"Mid", 13, 21, "630 Hz to 4 kHz"}, {"High", 22, 27, "5 to 16 kHz"}};
double dbOf(double p) { return 10 * std::log10(p + 1e-12); }
std::string fmt(const char* f, double v) { char b[64]; std::snprintf(b, sizeof b, f, v); return b; }
std::string timeText(double s) { char b[32]; const int t = (int)std::lround(s * 10); std::snprintf(b, sizeof b, "%d:%02d.%d", t / 600, t / 10 % 60, t % 10); return b; }
}  // namespace

Thirds thirdsOf(const std::vector<float>& mag, double rate) {
  Thirds o{};
  const double bw = rate / kN;
  for (int k = 0; k < kThirds; ++k) {
    // the bins of the band, a part of a bin at its edges: the lowest bands are not much wider than one
    const double a = lowEdge(k) / bw + 0.5, b = lowEdge(k + 1) / bw + 0.5;
    for (int i = (int)a; i <= (int)b && i < (int)mag.size(); ++i) o[(size_t)k] += (double)mag[(size_t)i] * mag[(size_t)i] * (std::min(b, i + 1.0) - std::max(a, (double)i));
  }
  return o;
}
Thirds thirdsOf(const song::LiveSpectrum& s) {
  Thirds o{};
  constexpr int P = song::LiveSpectrum::P;
  if ((int)s.db.size() < P) return o;
  // each point is the mean power of the bins around it, 20 Hz to 20 kHz: times the bins the point stands for (at 48 kHz)
  const double step = std::log(1000.0) / (P - 1), bw = 48000.0 / kN;
  for (int i = 0; i < P; ++i) {
    const double f = 20 * std::exp(step * i);
    const int k = (int)std::floor(std::log2(f / lowEdge(0)) * 3);
    if (k >= 0 && k < kThirds) o[(size_t)k] += std::pow(10, s.db[(size_t)i] / 10) * f * step / bw;
  }
  return o;
}
bool magsAt(const files::Pcm& p, double sec, std::vector<float>& mag) {
  static const std::vector<float> win = [] {
    std::vector<float> w(kN);
    for (int i = 0; i < kN; ++i) { const double a = 2 * 3.14159265358979323846 * i / kN; w[(size_t)i] = (float)(.42 - .5 * std::cos(a) + .08 * std::cos(2 * a)); }
    return w;
  }();
  static thread_local al::dsp::RealFft<float> fft(kN);
  const long end = std::lround(sec * p.sr), from = end - kN;
  if (from < 0 || end > (long)p.frames()) return false;
  std::vector<float> x(kN);
  std::vector<std::complex<float>> X(kN / 2 + 1);
  for (int i = 0; i < kN; ++i) { const size_t k = (size_t)(from + i); x[(size_t)i] = .5f * (p.L[k] + (p.R.empty() ? p.L[k] : p.R[k])) * win[(size_t)i]; }
  fft.forward(x.data(), X.data());
  mag.assign(kN / 2, 0);
  for (int i = 1; i < kN / 2; ++i) mag[(size_t)i] = std::abs(X[(size_t)i]) / kN;
  return true;
}
std::vector<BandLight> bandLights(const Thirds& mix, const Thirds& ref) {
  std::vector<BandLight> out;
  for (auto& g : kGroups) {
    BandLight b;
    b.name = g.name;
    b.range = g.range;
    double s = 0;
    int n = 0;
    for (int k = g.a; k <= g.b; ++k) if (mix[(size_t)k] > 1e-10 && ref[(size_t)k] > 1e-10) { s += dbOf(mix[(size_t)k]) - dbOf(ref[(size_t)k]); ++n; }
    b.ok = n > 0;
    b.db = n ? s / n : 0;
    const double a = std::fabs(b.db);
    b.state = !n ? 0 : a < 1.5 ? 1 : a < 3.5 ? 2 : 3;
    b.text = !n ? "no data" : fmt("%+.1f dB", b.db) + (a < 1.5 ? ", equal" : b.db > 0 ? ", mix louder" : ", mix quieter");
    out.push_back(b);
  }
  return out;
}
double parseTime(const std::string& t) {
  double m = 0, s = 0;
  char junk = 0;
  if (std::sscanf(t.c_str(), " %lf:%lf %c", &m, &s, &junk) == 2 && m >= 0 && s >= 0 && s < 60) return m * 60 + s;
  if (t.find(':') == std::string::npos && std::sscanf(t.c_str(), " %lf %c", &s, &junk) == 1 && s >= 0) return s;
  return -1;
}
double refGainDb(double target, double lufs, double trim) { return std::clamp(target - lufs + trim, -30.0, 24.0); }

// ================================================================================================ the app
namespace {
constexpr int kMax = 8;
const char* kModes[] = {"stereo", "mono", "side", "sub", "small"};
const char* kModeNames[] = {"Stereo", "Mono", "Side only", "Sub only", "Small speaker"};
const char* kModeShort[] = {"Stereo", "Mono", "Side", "Sub only", "Small speaker"};
const char* kModeTips[] = {"Both sides as they are", "Left and right added: what a phone or a club mono system plays", "Only what differs between left and right (L minus R): the width of the mix",
                           "Mono and only below 100 Hz: what the sub speakers play", "Mono, 300 Hz to 4.5 kHz: a phone, a laptop, a radio"};

struct File {
  std::shared_ptr<const files::Pcm> pcm;            // shared with the engine while it plays
  double peak = 0;
  bool averaging = false, hasAvg = false, arcing = false;
  std::vector<double> arc;                          // its energy over its length (the energy arc's comparison)
  Thirds avg{};                                     // the long-term average
};
using FileP = std::shared_ptr<File>;
struct Run {
  int act = -1, last = -1, mode = 0;
  bool target = false;                              // the spectra compare to the average of all references
  std::map<std::string, FileP> files;
  bool sounds = false;
  double t0 = 0, off = 0, len = 0;                  // the sounding reference: it was at `off` at the time t0
  std::string msg;
  const void* song = nullptr;
  double live = -99;                                // the mix as it sounded when a reference was switched on (LUFS), -99 = not known
  double backAt = -1e9;                             // when the mix came back: the Master's short-term loudness still holds the reference for 3 s
};
Run& run() { static Run r; return r; }

std::vector<Value> refList(const song::Song& s) {
  std::vector<Value> v;
  const Value R = s.value().get("refs");
  for (size_t i = 0; i < R.size(); ++i) if (R.at(i).get("path").isStr()) v.push_back(R.at(i));
  return v;
}
std::function<void()>& lineMoved() { static std::function<void()> f; return f; }  // another reference, or none: the Map's thin line follows
void setRefs(AppCore& app, std::vector<Value> v) {
  songOf(app)->setSongKey("refs", fm::makeArr(std::move(v)));
  app.arrangement()->edited(false);
  if (lineMoved()) lineMoved()();
}
void setRef(AppCore& app, int i, const char* k, Value v) {
  auto r = refList(*songOf(app));
  if (i < 0 || i >= (int)r.size()) return;
  r[(size_t)i] = fm::objWith(r[(size_t)i], fm::key(k), std::move(v));
  setRefs(app, std::move(r));
}
FileP keep(const std::string& path, files::Pcm&& p) {
  if (p.L.empty()) return nullptr;
  auto f = std::make_shared<File>();
  for (auto* c : {&p.L, &p.R}) for (float x : *c) f->peak = std::max(f->peak, (double)std::fabs(x));
  f->pcm = std::make_shared<const files::Pcm>(std::move(p));
  return run().files[path] = f;
}
FileP fileOf(const std::string& path) {
  auto it = run().files.find(path);
  if (it != run().files.end()) return it->second;
  files::Pcm p;
  std::string e;
  return files::readAudio(path, p, e) ? keep(path, std::move(p)) : nullptr;
}
std::string pathOf(const Value& r) { return std::string(r.get("path").str()); }
// the long-term average of a reference: up to 240 windows spread over the file, the quiet ones left out
void average(AppCore& app, const FileP& f, std::function<void()> done) {
  if (f->averaging || f->hasAvg) return;
  f->averaging = true;
  background(app, [f, done = std::move(done)]() -> std::function<void()> {
    const files::Pcm& p = *f->pcm;
    const double len = p.frames() / p.sr, w = kN / p.sr;
    const int n = std::clamp((int)(len / 0.5), 1, 240);
    Thirds sum{};
    int c = 0;
    std::vector<float> mag;
    for (int i = 0; i < n; ++i) {
      if (!magsAt(p, w + (i + 0.5) / n * std::max(0.0, len - w), mag)) continue;
      const Thirds t = thirdsOf(mag, p.sr);
      double e = 0;
      for (double v : t) e += v;
      if (e < 1e-7) continue;
      for (int k = 0; k < kThirds; ++k) sum[(size_t)k] += t[(size_t)k];
      ++c;
    }
    if (c) for (double& v : sum) v /= c;
    return [f, sum, c, done] { f->averaging = false; f->hasAvg = true; if (c) f->avg = sum; done(); };
  });
}
// The reference as a thin line in the Map's spectrum (Ilja, 25 Dec 2026). A file that is not there yet is read and measured on
// a thread of its own; the Map asks again when it is done.
bool lineOf(AppCore& app, ui::MapSpectrum::Ref& out) {
  const song::Song* S = songOf(app);
  if (!S) return false;
  const auto refs = refList(*S);
  const Run& r = run();
  const int i = r.song != S ? 0 : r.act >= 0 ? r.act : std::max(0, r.last);
  if (i >= (int)refs.size()) return false;
  const std::string path = pathOf(refs[(size_t)i]);
  static std::set<std::string> reading;
  if (!r.files.count(path) && reading.insert(path).second)
    background(app, [path]() -> std::function<void()> {
      auto p = std::make_shared<files::Pcm>();
      std::string e;
      const bool ok = files::readAudio(path, *p, e);
      return [path, p, ok] {
        reading.erase(path);
        if (ok && !run().files.count(path)) keep(path, std::move(*p));
        if (ok && lineMoved()) lineMoved()();
      };
    });
  const auto it = r.files.find(path);
  if (it == r.files.end() || !it->second) return false;
  average(app, it->second, [] { if (lineMoved()) lineMoved()(); });
  if (!it->second->hasAvg) return false;
  out.name = std::string(refs[(size_t)i].get("name").str());
  out.db.clear();
  for (double v : it->second->avg) out.db.push_back((float)dbOf(v));
  return true;
}

// ---- the loudness they are brought to
// The mix itself is measured by rendering it, which waits while the song plays. Until then the reference is matched to the
// mix as it sounds (`live`: the Mixer's own measure of the mix that is on, else the Master's short-term loudness, else its
// momentary one). Only with none of them is -14 LUFS assumed: a quiet mix then gets a reference that is far too loud
// (hands-on test of 1.845: 17 dB).
struct Target { double v = -14; std::string kind = "mix", text; bool unmeasured = false, live = false; };
Target target(const song::Song& S) {
  Target t;
  const Value T = S.value().get("refT");
  if (T.get("t").isStr()) t.kind = std::string(T.get("t").str());
  if (t.kind == "a") { t.v = -14; t.text = "-14 LUFS"; }
  else if (t.kind == "b") { t.v = -9; t.text = "-9 LUFS"; }
  else if (T.get("mix").isNum()) { t.v = T.get("mix").num(); t.text = "the mix, " + fmt("%.1f LUFS", t.v); }
  else if (run().song == &S && run().live > -70) {
    t.unmeasured = t.live = true;
    t.v = std::round(run().live * 10) / 10;
    t.text = "the mix as it plays, " + fmt("%.1f LUFS", t.v);
  } else { t.unmeasured = true; t.text = "-14 LUFS (the mix is not measured yet)"; }
  return t;
}
void setTarget(AppCore& app, const char* k, Value v) {
  song::Song* S = songOf(app);
  S->setSongKey("refT", fm::objWith(S->value().get("refT").isObj() ? S->value().get("refT") : fm::ObjBuilder().build(), fm::key(k), std::move(v)));
  app.arrangement()->edited(false);
}
double gainOf(const song::Song& S, const Value& r) { return refGainDb(target(S).v, r.get("lufs").num(), r.get("trim").isNum() ? r.get("trim").num() : 0); }

// ---- what sounds
double beatOf(AppCore& app) {  // straight from the engine: the arrangement's own number is one frame old after a start or a jump
  ui::ArrangeScreen* A = app.arrangement();
  return A->playing() ? A->engine().beat(app.ui().now()) : A->beatNow();
}
double songSec(AppCore& app) { return std::max(0.0, songOf(app)->tempo.secOf(beatOf(app))); }
bool atCue(const Value& r) { return r.get("at").isStr() ? r.get("at").str() == "cue" : r.get("cue").num() > 0; }  // songs from before: a cue was always used
double startOf(AppCore& app, const Value& r) { return atCue(r) ? r.get("cue").num() : songSec(app); }
void hush(AppCore& app) {
  if (!run().sounds) return;
  run().sounds = false;
  app.arrangement()->engine().referencePlay(nullptr, nullptr, 48000, 0);
}
void sound(AppCore& app) {
  Run& r = run();
  const auto refs = refList(*songOf(app));
  if (r.act < 0 || r.act >= (int)refs.size()) return hush(app);
  const FileP f = fileOf(pathOf(refs[(size_t)r.act]));
  const double at = startOf(app, refs[(size_t)r.act]);
  if (!f || at >= f->pcm->frames() / f->pcm->sr) return hush(app);
  using V = const std::vector<float>;
  app.arrangement()->engine().referencePlay(std::shared_ptr<V>(f->pcm, &f->pcm->L), f->pcm->R.empty() ? nullptr : std::shared_ptr<V>(f->pcm, &f->pcm->R), f->pcm->sr, at);
  r.sounds = true;
  r.off = at;
  r.t0 = app.ui().now();
  r.len = f->pcm->frames() / f->pcm->sr;
}
void level(AppCore& app) {
  const auto refs = refList(*songOf(app));
  const int a = run().act;
  app.arrangement()->engine().referenceLevel(a >= 0, a >= 0 && a < (int)refs.size() ? (float)std::pow(10, gainOf(*songOf(app), refs[(size_t)a]) / 20) : 1.f);
}

// follows the song while a reference is on: starts it with the song, again after a jump or at the loop's start, stops it with
// the song. No reference on = no wake-ups.
class RefClock : public ui::View {
 public:
  explicit RefClock(AppCore& app) : fApp(app) { setHidden(true); }
  ~RefClock() override { if (gThe == this) gThe = nullptr; }
  static RefClock& of(AppCore& app) {
    if (!gThe || gThe->window() != &app.ui()) gThe = app.ui().root()->add<RefClock>(app);
    return *gThe;
  }
  void look() { wakeAt(now() + 0.05); }  // the engine takes a play, a stop or a jump on its own thread
  void begin() { ui::ArrangeScreen* A = fApp.arrangement(); fWas = A->playing(); fBeat = beatOf(fApp); fT = now(); wakeAt(now() + 1 / 15.0); }
  void wake(double t) override {
    Run& r = run();
    ui::ArrangeScreen* A = fApp.arrangement();
    song::Song* S = songOf(fApp);
    if (r.song != S) {  // another song: its mix is heard
      r.song = S;
      r.act = r.last = -1;
      if (A) { A->engine().referenceLevel(false, 1); hush(fApp); }
      if (Sheet* s = findSheet("refs")) s->close();
      return;
    }
    if (r.act < 0 || !S) return;
    const bool on = A->playing();
    const double beat = beatOf(fApp), want = S->tempo.beatOf(S->tempo.secOf(fBeat) + t - fT);
    if (on && (!fWas || std::fabs(beat - want) > 0.5)) sound(fApp);
    if (!on && fWas) hush(fApp);
    if (r.sounds && r.off + t - r.t0 > r.len) r.sounds = false;
    fWas = on; fBeat = beat; fT = t;
    wakeAt(t + (on ? 1 / 15.0 : 0.5));
  }

 private:
  inline static RefClock* gThe = nullptr;
  AppCore& fApp;
  bool fWas = false;
  double fBeat = 0, fT = 0;
};

void refresh();
void select(AppCore& app, int i, bool standing) {
  Run& r = run();
  song::Song* S = songOf(app);
  if (!S || i >= (int)refList(*S).size()) return;
  if (r.song != S) r.live = -99;
  r.song = S;
  r.msg.clear();
  if (i >= 0 && r.act < 0) {  // from the mix to a reference: how loud the mix sounds right now
    ui::ArrangeScreen* A = app.arrangement();
    const ui::MixerPanel* M = A->mixer();
    double l = M && !M->hidden() ? M->mixLufs(M->mixAB()) : -99;
    if (l <= -70 && A->playing() && app.ui().now() - r.backAt > 3.2) {
      l = A->masterNow().lufsS;
      if (l <= -70) l = A->masterNow().lufsM;  // the first seconds of playing: the short-term measure is not there yet
    }
    if (l > -70) r.live = l;
  }
  if (i < 0 && r.act >= 0) r.backAt = app.ui().now();
  if (i >= 0 && !fileOf(pathOf(refList(*S)[(size_t)i]))) { app.ui().notify("Can't read " + std::string(refList(*S)[(size_t)i].get("name").str()), 3); return; }
  if (i >= 0) r.last = i;
  r.act = i;
  level(app);
  if (i >= 0 && (app.arrangement()->playing() || standing)) sound(app); else hush(app);
  if (i >= 0) RefClock::of(app).begin();
  refresh();
}

SkPaint fillP(SkColor c) { SkPaint p; p.setColor(c); p.setAntiAlias(true); return p; }
SkPaint lineP(SkColor c, float w) { SkPaint p = fillP(c); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(w); return p; }

// ---- the window
class RefWin : public Sheet {
 public:
  explicit RefWin(AppCore& app) : Sheet("Reference tracks", 640), fApp(app) {
    MixStore::of(app).listen(this, [this] { measured(); }, false);
    app.arrangement()->analysers.onMaster = [this](const song::LiveSpectrum& s) { report(s); };
  }
  ~RefWin() override {
    if (fApp.arrangement()) fApp.arrangement()->analysers.onMaster = nullptr;
    MixStore::of(fApp).forget(this);
  }
  void begin() {
    fill();
    const Target t = target(*songOf(fApp));
    if (t.unmeasured && !refList(*songOf(fApp)).empty()) match();
  }
  void match() {
    if (refList(*songOf(fApp)).empty()) { run().msg = "Add a reference first."; return fill(); }
    fAsk = true;
    if (target(*songOf(fApp)).kind != "mix") setTarget(fApp, "t", Value::str("mix"));
    MixStore& st = MixStore::of(fApp);
    if (st.fresh()) return measured();
    st.want();
    fill();
  }
  void measured() {
    MixStore& st = MixStore::of(fApp);
    song::Song* S = songOf(fApp);
    if (!S) return;
    if (fAsk && st.fresh()) {
      fAsk = false;
      const auto m = st.latest();
      const int k = m->find("@master");
      if (k >= 0 && m->per[(size_t)k].outLufs > -70) setTarget(fApp, "mix", Value::num(std::round(m->per[(size_t)k].outLufs * 10) / 10));
      else run().msg = "The mix is silent there: nothing to match.";
      if (run().act >= 0) level(fApp);
      fill();
    } else if (fState) fState->setText(state());
  }
  std::string state() const {
    const Target t = target(*songOf(fApp));
    const std::string m = fAsk ? MixStore::of(fApp).status() : "";
    if (!m.empty()) return m;
    return t.kind != "mix" ? "" : t.live ? fmt("as it plays: %.1f LUFS", t.v) : t.unmeasured ? "unmeasured: -14 LUFS" : fmt("%.1f LUFS", t.v);
  }
  void fill() {
    song::Song* S = songOf(fApp);
    if (!S) return;
    AppCore* ap = &fApp;
    body->clearChildren();
    const auto refs = refList(*S);
    const Target T = target(*S);
    Run& r = run();
    auto rowOf = [](ui::View* in) { ui::View* v = in->add<ui::View>(); v->row().alignItems(1).gap(6); return v; };

    ui::View* top = rowOf(body);
    top->add<ui::Label>("Match loudness to", 1, ui::Label::Mut);
    static const char* tk[] = {"mix", "a", "b"};
    static const char* tn[] = {"The mix (measured)", "-14 LUFS (streaming)", "-9 LUFS (loud master)"};
    const int ti = T.kind == "a" ? 1 : T.kind == "b" ? 2 : 0;
    ui::Button* tb = nullptr;
    tb = top->add<ui::Button>(std::string(tn[ti]) + "  \xE2\x96\xBE", [this, ap, ti] {
      std::vector<ui::MenuItem> items;
      for (int k = 0; k < 3; ++k) {
        ui::MenuItem m;
        m.label = tn[k];
        m.check = true;
        m.checked = k == ti;
        m.run = [this, ap, k] {
          setTarget(*ap, "t", Value::str(tk[k]));
          if (run().act >= 0) level(*ap);
          if (k == 0 && target(*songOf(*ap)).unmeasured) match(); else fill();
        };
        items.push_back(m);
      }
      const SkRect w = fTarget->winRect();
      ui::openMenu(ap->ui(), items, {w.left(), w.bottom() + 2});
    });
    fTarget = tb;
    tb->tip = "Every reference is turned up or down to this loudness, so you judge the sound and not the volume";
    fState = top->add<ui::Label>(state(), 1, ui::Label::Mut);
    fState->lines(1).grow().shrink(1);
    top->add<ui::Button>("Match loudness", [this] { MixStore::of(fApp).look(); match(); })->tip = "Measure the mix as it is now and match the references to it";
    top->add<ui::Button>("Loudest 8 bars", [ap] { ap->frame().cmds.run("ref.loopLoud"); })->tip = "Loop the loudest 8 bars and cue each reference at its loudest part";

    ui::View* mix = rowOf(body);
    auto* mb = mix->add<ui::Button>("Mix", [ap] { select(*ap, -1, false); });
    mb->width(40);
    mb->setOn(r.act < 0);
    mb->tip = "Listen to your mix (Shift+X flips)";
    ui::View* mc = mix->add<ui::View>();
    mc->grow();
    mc->add<ui::Label>("Your mix", 2, r.act < 0 ? ui::Label::Accent : ui::Label::Ink, 600);
    mc->add<ui::Label>("always keeps playing underneath", 1, ui::Label::Mut);

    ui::View* head = rowOf(body);
    head->add<ui::View>()->width(40);
    head->add<ui::Label>("Reference", 1, ui::Label::Mut)->grow();
    head->add<ui::Label>("Loudness", 1, ui::Label::Mut)->width(66);
    head->add<ui::Label>("Trim dB", 1, ui::Label::Mut)->width(62);
    head->add<ui::Label>("Start at", 1, ui::Label::Mut)->width(96 + 6 + 26);
    if (refs.empty()) body->add<ui::Label>("No references yet. Add a finished track you like (WAV, FLAC or MP3).", 2, ui::Label::Mut);
    for (int i = 0; i < (int)refs.size(); ++i) {
      const Value& q = refs[(size_t)i];
      const bool on = r.act == i, cue = atCue(q);
      ui::View* w = rowOf(body);
      auto* n = w->add<ui::Button>(std::to_string(i + 1), [ap, i] { select(*ap, i, true); });
      n->width(40);
      n->setOn(on);
      n->tip = "Listen to this reference (Shift+X flips)";
      ui::View* c = w->add<ui::View>();
      c->grow().shrink(1);
      c->add<ui::Label>(std::string(q.get("name").str()), 2, on ? ui::Label::Accent : ui::Label::Ink, 600)->lines(1);
      const double g = gainOf(*S, q);
      const auto f = r.files.find(pathOf(q));
      const bool clip = f != r.files.end() && f->second->peak > 0 && 20 * std::log10(f->second->peak) + g > -0.1;
      c->add<ui::Label>(fmt("%+.1f dB to match", g) + (clip ? ", would clip" : ""), 1, ui::Label::Mut);
      auto* lu = w->add<ui::Label>(fmt("%.1f LUFS", q.get("lufs").num()), 1, ui::Label::Lab);
      lu->width(66);
      auto* tr = w->add<ui::NumberField>(q.get("trim").isNum() ? q.get("trim").num() : 0, -12, 12, "", 1);
      tr->step = 0.5;
      tr->width(62);
      tr->tip = "Fine trim on top of the match, for taste (reset to 0 to stay matched)";
      tr->onChange = [ap, i](double v) { setRef(*ap, i, "trim", Value::num(v)); if (run().act == i) level(*ap); };
      auto* at = w->add<ui::Button>(cue ? "Cue" : "Same place", [ap, i, cue] {
        setRef(*ap, i, "at", Value::str(cue ? "pos" : "cue"));
        if (run().act == i && run().sounds) sound(*ap);
        refresh();
      });
      at->width(96);
      at->tip = "Where the reference starts when you flip to it: the same place as the song, or its own cue (a drop, say)";
      auto* rm = w->add<ui::Button>("\xE2\x9C\x95", [ap, i] { remove(*ap, i); });
      rm->width(26);
      rm->tip = "Remove this reference";
      if (!cue) continue;
      ui::View* u = rowOf(body);
      u->add<ui::View>()->width(40);
      u->add<ui::Label>("Cue", 1, ui::Label::Mut);
      auto* tf = u->add<ui::TextField>(timeText(q.get("cue").num()), "1:32", 80);
      tf->tip = "Time in the reference where it starts, like 1:32 (Enter)";
      tf->onEnter = [ap, i](const std::string& t) {
        const double v = parseTime(t);
        if (v < 0) run().msg = "Type a time like 1:32 or 92.5";
        else { run().msg.clear(); setRef(*ap, i, "cue", Value::num(v)); if (run().act == i && run().sounds) sound(*ap); }
        refresh();
      };
      u->add<ui::Button>("Cue = now", [ap, i] {
        const double p = refPosition(*ap);
        if (run().act == i && p >= 0) { run().msg.clear(); setRef(*ap, i, "cue", Value::num(std::round(p * 10) / 10)); setRef(*ap, i, "at", Value::str("cue")); }
        else run().msg = "Play the song and flip to this reference, then press Cue = now at the moment you want.";
        refresh();
      })->tip = "While this reference plays, press to take the place it is at now";
    }
    if (!r.msg.empty()) body->add<ui::Label>(r.msg, 1, ui::Label::Mut)->lines(2);

    ui::View* modes = rowOf(body);
    modes->add<ui::Label>("Listen as", 1, ui::Label::Mut);
    for (int k = 0; k < 5; ++k) {
      auto* b = modes->add<ui::Button>(kModeShort[k], [ap, k] { run().mode = k; ap->setListenMode(kModes[k]); refresh(); });
      b->setOn(r.mode == k);
      b->tip = kModeTips[k];
    }
    fPic = body->add<Paint>([this](SkCanvas* c, const SkRect& b, const Ctx& x) { picture(c, b, x); }, 196);
    ui::View* key = rowOf(body);
    key->add<ui::Label>("\xE2\x96\xA0 Your mix", 1, ui::Label::Custom)->colorFn = [](const ui::Theme& t) { return t.accent; };
    key->add<ui::Label>("\xE2\x96\xA0 Reference", 1, ui::Label::Custom)->colorFn = [](const ui::Theme& t) { return t.warn; };
    key->add<ui::Label>("Compare to", 1, ui::Label::Mut);
    for (int k = 0; k < 2; ++k) {
      auto* b = key->add<ui::Button>(k ? "the target of my references" : "the reference", [this, k] { run().target = k; fHasR = false; averages(); fill(); });
      b->setOn(r.target == (k == 1));
      b->tip = k ? "The average of all your references: your own target" : "The reference you listen to";
    }
    ui::View* foot = rowOf(body);
    foot->add<ui::Label>("Up to eight. Shift+X flips between the mix and the last reference, at the same place in the song.", 1, ui::Label::Mut)->lines(2).grow().shrink(1);
    foot->add<ui::Button>("Add reference\xE2\x80\xA6", [ap] { add(*ap); })->tip = "Choose one or more audio files (WAV, FLAC or MP3)";
    ui::View* line = rowOf(body);
    line->add<ui::Toggle>(fApp.arrangement()->mapPanel()->refLine, [ap](bool) { ap->frame().cmds.run("ref.line"); })->tip = "Off: the Map shows your mix alone";
    line->add<ui::Label>("Reference as a thin line in the Map's spectrum", 1, ui::Label::Mut);
    note->setText("");
    if (r.target) averages();
  }
  static void add(AppCore& app);
  static void place(AppCore& app, const std::vector<std::string>& paths);  // read, measured and switched on
  static void remove(AppCore& app, int i) {
    song::Song* S = songOf(app);
    auto v = refList(*S);
    if (i >= (int)v.size()) return;
    Run& r = run();
    if (r.act == i) select(app, -1, false);
    v.erase(v.begin() + i);
    if (r.act > i) --r.act;
    if (r.last == i) r.last = -1; else if (r.last > i) --r.last;
    setRefs(app, std::move(v));
    refresh();
  }

 private:
  void averages() {
    for (auto& q : refList(*songOf(fApp))) if (const FileP f = fileOf(pathOf(q))) average(fApp, f, refresh);
  }
  bool reference(Thirds& out) {
    song::Song* S = songOf(fApp);
    const auto refs = refList(*S);
    Run& r = run();
    auto times = [](Thirds t, double db) { for (double& v : t) v *= std::pow(10, db / 10); return t; };
    if (r.target) {
      int n = 0;
      out = {};
      for (auto& q : refs) {
        const FileP f = fileOf(pathOf(q));
        if (!f || !f->hasAvg) continue;
        const Thirds t = times(f->avg, gainOf(*S, q));
        for (int k = 0; k < kThirds; ++k) out[(size_t)k] += t[(size_t)k];
        ++n;
      }
      if (n) for (double& v : out) v /= n;
      return n > 0;
    }
    const int i = r.act >= 0 ? r.act : r.last >= 0 ? r.last : 0;
    if (i >= (int)refs.size()) return false;
    const FileP f = fileOf(pathOf(refs[(size_t)i]));
    const double p = r.act == i && r.sounds ? refPosition(fApp) : startOf(fApp, refs[(size_t)i]) + (atCue(refs[(size_t)i]) ? 0.2 : 0);
    std::vector<float> m;
    if (!f || !magsAt(*f->pcm, p, m)) { fMag.clear(); return false; }
    if (fMag.size() != m.size() || fMagOf != i) { fMag = m; fMagOf = i; }
    else for (size_t k = 0; k < m.size(); ++k) fMag[k] = .67f * fMag[k] + .33f * m[k];  // as the engine smooths the mix's
    out = times(thirdsOf(fMag, f->pcm->sr), gainOf(*S, refs[(size_t)i]));
    return true;
  }
  void report(const song::LiveSpectrum& s) {  // 30 a second while the song plays
    if (!songOf(fApp) || refList(*songOf(fApp)).empty()) return;
    const Thirds m = thirdsOf(s);
    Thirds q;
    const bool ok = reference(q);
    const double a = 1 - std::exp(-1 / (30 * .6));
    auto into = [a](Thirds& to, const Thirds& v, bool had) { for (int k = 0; k < kThirds; ++k) to[(size_t)k] = had ? to[(size_t)k] + (v[(size_t)k] - to[(size_t)k]) * a : v[(size_t)k]; };
    into(fM, m, fHasM);
    fHasM = true;
    if (ok) into(fR, q, fHasR);
    fHasR = ok;
    if (fPic) fPic->invalidate();
  }
  void picture(SkCanvas* c, const SkRect& b, const Ctx& x) {
    const float w = b.width(), T = 104, D0 = 126, D1 = 172, mid = (D0 + D1) / 2;
    c->drawRoundRect(SkRect::MakeWH(w, 176), ui::ctlCorner(4), ui::ctlCorner(4), fillP(x.th.display));
    auto X = [&](int k) { return 8 + (float)k / (kThirds - 1) * (w - 16); };
    for (double f : {100.0, 1000.0, 10000.0}) {
      const float px = 8 + (float)(std::log2(f / 31.25) * 3 / (kThirds - 1)) * (w - 16);
      c->drawLine(px, 4, px, T, lineP(x.th.line, 1));
      drawText(c, x, f >= 1000 ? fmt("%.0fk", f / 1000) : fmt("%.0f", f), px + 3, T + 11, 9, x.th.mut);
    }
    c->drawLine(8, mid, w - 8, mid, lineP(x.th.line, 1));
    drawText(c, x, "+9", w - 8, D0 + 8, 9, x.th.mut, true);
    drawText(c, x, "0 dB", w - 8, mid - 3, 9, x.th.mut, true);
    drawText(c, x, "-9", w - 8, D1, 9, x.th.mut, true);
    drawText(c, x, "Mix minus reference", 10, D1, 9, x.th.mut);
    double top = -200;
    if (fHasM) for (double v : fM) top = std::max(top, dbOf(v));
    if (fHasR) for (double v : fR) top = std::max(top, dbOf(v));
    top = top < -110 ? 0 : std::ceil((top + 2) / 6) * 6;
    auto curve = [&](const Thirds& p, SkColor col, bool fill) {
      SkPath q;
      for (int k = 0; k < kThirds; ++k) {
        const float y = T - (float)std::clamp((dbOf(p[(size_t)k]) - (top - 60)) / 60, 0.0, 1.0) * (T - 6);
        if (k) q.lineTo(X(k), y); else q.moveTo(X(k), y);
      }
      c->drawPath(q, lineP(col, 1.5f));
      if (fill) { q.lineTo(X(kThirds - 1), T); q.lineTo(X(0), T); q.close(); c->drawPath(q, fillP(ui::withAlpha(col, .14f))); }
    };
    if (fHasM) curve(fM, x.th.accent, true);
    if (fHasR) curve(fR, x.th.warn, false);
    if (fHasM && fHasR) {
      SkPath q;
      bool pen = false;
      for (int k = 0; k < kThirds; ++k) {
        if (fM[(size_t)k] < 1e-10 || fR[(size_t)k] < 1e-10) { pen = false; continue; }
        const float y = mid - (float)std::clamp((dbOf(fM[(size_t)k]) - dbOf(fR[(size_t)k])) / 9, -1.0, 1.0) * (D1 - D0) / 2;
        if (pen) q.lineTo(X(k), y); else q.moveTo(X(k), y);
        pen = true;
      }
      c->drawPath(q, lineP(x.th.ink, 1.5f));
    } else {
      const bool none = refList(*songOf(fApp)).empty();
      drawText(c, x, none ? "Add a reference to compare" : !fApp.arrangement()->playing() ? "Press play to see the spectra" : run().target ? "Measuring the references\xE2\x80\xA6" : "The reference is silent here", 14, 20, 11, x.th.mut);
    }
    const auto L = bandLights(fHasM && fHasR ? fM : Thirds{}, fR);
    const SkColor st[] = {x.th.mut, x.th.ok, x.th.warn, x.th.over};
    for (int k = 0; k < 4; ++k) {
      static const float col[] = {0, .23f, .5f, .74f};  // the longest name gets the most room
      const float px = 4 + col[k] * w;
      c->drawCircle(px + 4, 187, 4, fillP(st[L[(size_t)k].state]));
      drawText(c, x, std::string(L[(size_t)k].name) + " " + L[(size_t)k].text, px + 12, 191, 10, x.th.lab);
    }
  }
  AppCore& fApp;
  ui::Label* fState = nullptr;
  ui::Button* fTarget = nullptr;
  Paint* fPic = nullptr;
  bool fAsk = false, fHasM = false, fHasR = false;
  Thirds fM{}, fR{};
  std::vector<float> fMag;
  int fMagOf = -1;
};
void refresh() {
  if (Sheet* s = findSheet("refs")) static_cast<RefWin*>(s)->fill();
  if (lineMoved()) lineMoved()();
}

void RefWin::add(AppCore& app) {
  AppCore* ap = &app;
  app.host().openFileDialog([ap](std::vector<std::string> paths) { place(*ap, paths); });
}
void RefWin::place(AppCore& app, const std::vector<std::string>& paths) {
    AppCore* ap = &app;
    song::Song* S = songOf(*ap);
    if (!S || paths.empty()) return;
    if (run().song != S) { run().song = S; run().act = run().last = -1; run().live = -99; }
    run().msg = "Reading\xE2\x80\xA6";
    refresh();
    background(*ap, [ap, S, paths]() -> std::function<void()> {
      struct One { std::string path; files::Pcm pcm; double lufs = -70; };
      auto got = std::make_shared<std::vector<One>>();
      for (auto& p : paths) {
        One o;
        std::string e;
        o.path = p;
        if (files::readAudio(p, o.pcm, e)) o.lufs = files::measure(o.pcm).integrated;
        got->push_back(std::move(o));
      }
      return [ap, S, got] {
        run().msg.clear();
        if (songOf(*ap) != S) return;
        auto refs = refList(*S);
        const size_t had = refs.size();
        for (auto& o : *got) {
          const std::string file = fs::path(o.path).filename().string();
          if (refs.size() >= (size_t)kMax) { ap->ui().notify("Eight references is the most. Remove one first.", 2); break; }
          if (!keep(o.path, std::move(o.pcm))) { ap->ui().notify("Can't read " + file + " (WAV, FLAC or MP3)", 3); continue; }
          fm::ObjBuilder b;
          b.set(fm::key("path"), Value::str(o.path));
          b.set(fm::key("name"), Value::str(fs::path(o.path).stem().string()));
          b.set(fm::key("lufs"), Value::num(std::round(o.lufs * 10) / 10));
          b.set(fm::key("trim"), Value::num(0));
          b.set(fm::key("cue"), Value::num(0));
          b.set(fm::key("at"), Value::str("pos"));
          refs.push_back(b.build());
        }
        if (refs.size() == had) return refresh();
        const std::string nm(refs.back().get("name").str());
        const int last = (int)refs.size() - 1;
        setRefs(*ap, std::move(refs));
        select(*ap, last, false);
        ap->ui().notify("Reference \"" + nm + "\" is on, matched to " + target(*S).text + ". Shift+X flips back to the mix.", 0);
        if (target(*S).unmeasured) if (Sheet* s = findSheet("refs")) static_cast<RefWin*>(s)->match();
      };
    });
}

// the mix rendered over the analysis range at 24 kHz; done(audio, from beat) on the UI thread
void renderMix(AppCore& app, std::function<void(const ai::Audio*, double)> done) {
  song::Song* S = songOf(app);
  if (!S) return done(nullptr, 0);
  double a, b;
  analysisRange(*S, a, b);
  RenderReq r{mixScene(*S), renderDir() + "/mix.wav", a, b, 0, 24000};
  AppCore* ap = &app;
  renderAll(app, {r}, [ap, done, a](std::vector<std::string> got) {
    background(*ap, [done, a, got]() -> std::function<void()> {
      auto m = std::make_shared<ai::Audio>();
      if (got.empty() || !loadWav(got[0], *m)) return [done, a] { done(nullptr, a); };
      return [done, a, m] { done(m.get(), a); };
    });
  });
}
void loopLoud(AppCore& app) {
  song::Song* S = songOf(app);
  if (!S) return needSong(app);
  AppCore* ap = &app;
  // the whole song, whatever the loop says
  const bool lo = S->loopOn;
  const double la = S->loopA, lb = S->loopB;
  S->loopOn = false;
  run().msg = "Finding the loudest 8 bars\xE2\x80\xA6";
  refresh();
  renderMix(app, [ap, lo, la, lb](const ai::Audio* m, double from) {
    run().msg.clear();
    song::Song* S = songOf(*ap);
    if (!S) return;
    S->loopOn = lo; S->loopA = la; S->loopB = lb;
    if (!m) { refresh(); ap->ui().notify("The mix render failed.", 3); return; }
    const double win = 32 * 60.0 / std::max(1.0, S->tempo.bpmAt(from));
    double beat = S->tempo.beatOf(S->tempo.secOf(from) + loudestStart(*m, win));
    beat = S->sigs.nearestBar(beat);
    S->setLoop(true, beat, S->sigs.barStart(S->sigs.pos(beat).bar + 8));
    ap->arrangement()->edited(false);
    auto refs = refList(*S);
    for (auto& r : refs)
      if (const FileP f = fileOf(pathOf(r))) {  // a reference shorter than the window: its loudest half
        ai::Audio au;
        au.sr = f->pcm->sr;
        au.ch.push_back(f->pcm->L);
        if (!f->pcm->R.empty()) au.ch.push_back(f->pcm->R);
        r = fm::objWith(fm::objWith(r, fm::key("cue"), Value::num(std::round(loudestStart(au, std::min(win, au.seconds() / 2)) * 10) / 10)), fm::key("at"), Value::str("cue"));
      }
    if (!refs.empty()) setRefs(*ap, std::move(refs));
    refresh();
    ap->ui().notify("Looping the loudest 8 bars (from bar " + S->sigs.bar(beat) + "); the references start at their loudest part.", 0);
  });
}
}  // namespace

double refPosition(AppCore& app) {
  const Run& r = run();
  const double p = r.off + app.ui().now() - r.t0;
  return r.act >= 0 && r.sounds && p < r.len ? p : -1;
}
static int refCompared(AppCore& app, const std::vector<Value>& refs) {
  (void)app;
  const Run& r = run();
  const int i = r.act >= 0 ? r.act : r.last >= 0 ? r.last : 0;
  return i < (int)refs.size() ? i : -1;
}
bool refName(AppCore& app, std::string& name) {
  song::Song* S = songOf(app);
  const auto refs = S ? refList(*S) : std::vector<Value>{};
  const int i = refCompared(app, refs);
  name = i < 0 ? "" : std::string(refs[(size_t)i].get("name").str());
  return i >= 0;
}
std::vector<double> refArc(AppCore& app, std::string& name) {
  if (!refName(app, name)) return {};
  const auto refs = refList(*songOf(app));
  const std::string path = pathOf(refs[(size_t)refCompared(app, refs)]);
  AppCore* ap = &app;
  if (!run().files.count(path)) {  // called while painting: the file is read in the background
    static std::map<std::string, int> asked;  // 1 reading, 2 can't be read
    if (asked[path] == 2) { name.clear(); return {}; }
    if (!asked[path]) {
      asked[path] = 1;
      background(app, [path, ap]() -> std::function<void()> {
        auto p = std::make_shared<files::Pcm>();
        std::string e;
        const bool ok = files::readAudio(path, *p, e);
        return [path, ap, p, ok] { asked[path] = ok && keep(path, std::move(*p)) ? 0 : 2; if (ap->arrangement()) ap->arrangement()->viewChanged(); };
      });
    }
    return {};
  }
  const FileP f = fileOf(path);
  if (!f->arc.empty() || f->arcing) return f->arc;
  f->arcing = true;
  background(app, [f, ap]() -> std::function<void()> {
    const files::Pcm& p = *f->pcm;
    constexpr int N = 200;
    std::vector<double> v, sorted;
    std::vector<float> mag;
    for (int i = 0; i < N; ++i) {
      const size_t a = p.frames() * (size_t)i / N, b = std::max(a + 1, p.frames() * (size_t)(i + 1) / N);
      double s = 0, u = 0, d = 0;
      for (size_t k = a; k < std::min(b, p.frames()); ++k) s += (double)p.L[k] * p.L[k] + (p.R.empty() ? (double)p.L[k] * p.L[k] : (double)p.R[k] * p.R[k]);
      if (magsAt(p, std::max(kN / p.sr, (a + b) / 2 / p.sr), mag))
        for (size_t k = 1; k < mag.size(); ++k) { const double e = (double)mag[k] * mag[k]; u += e * k * p.sr / kN; d += e; }
      const double L = s > 0 ? 10 * std::log10(s / (double)(b - a)) : -120, br = d > 1e-12 ? u / d : 0;
      v.push_back(.75 * std::clamp((L + 36) / 30, 0.0, 1.0) + .25 * (br > 0 ? std::clamp(std::log2(br / 150) / std::log2(40.0), 0.0, 1.0) : 0));
    }
    sorted = v;
    std::sort(sorted.begin(), sorted.end());
    const double lo = sorted[N / 20], hi = std::max(lo + .05, sorted[N - 1 - N / 20]);  // its own range: the shape counts, not the height
    for (double& e : v) e = std::clamp((e - lo) / (hi - lo), 0.0, 1.0);
    return [f, v, ap] { f->arcing = false; f->arc = v; if (ap->arrangement()) ap->arrangement()->viewChanged(); };
  });
  return {};
}
void refSelect(AppCore& app, int i) { select(app, i, true); }
void refFlip(AppCore& app) {
  song::Song* S = songOf(app);
  if (!S) return needSong(app);
  Run& r = run();
  if (r.song != S) { r.song = S; r.act = r.last = -1; r.live = -99; }
  if (r.act >= 0) { select(app, -1, false); app.ui().notify("The mix", 0); return; }
  const auto refs = refList(*S);
  if (refs.empty()) {
    app.frame().cmds.run("ref.panel");
    app.ui().notify("Load a reference song first (Add reference), then Shift+X flips", 0);
    return;
  }
  const int i = r.last >= 0 && r.last < (int)refs.size() ? r.last : 0;
  select(app, i, true);
  if (r.act == i) app.ui().notify("Reference: " + std::string(refs[(size_t)i].get("name").str()), 0);
}
void refsPlaced(AppCore& app) { if (run().act >= 0) RefClock::of(app).look(); }

void installRefs(AppCore& app, Reg& C) {
  AppCore* ap = &app;
  C("ref.panel", "Reference tracks\xE2\x80\xA6", "View", "reference compare a/b loudness match", [ap] {
    song::Song* S = songOf(*ap);
    if (!S) return needSong(*ap);
    if (run().song != S) { run().song = S; run().act = run().last = -1; run().live = -99; }
    static_cast<RefWin*>(openSheet(*ap, "refs", std::make_unique<RefWin>(*ap)))->begin();
  });
  C("ref.flip", "Flip between mix and reference", "Transport", "reference flip a/b compare", [ap] { refFlip(*ap); });
  if (const frame::CommandDef* f = ap->frame().cmds.find("ref.flip")) {
    frame::CommandDef d = *f;
    d.acts = true;
    d.shut = [ap] {  // without a reference it only shows their window: a second press closes that
      song::Song* S = songOf(*ap);
      return S && refList(*S).empty() && ap->ui().again(ap->ui().openedBy("ref.panel"));
    };
    ap->frame().cmds.add(std::move(d));
  }
  C("ref.mode", "Next listening mode (stereo, mono, side, sub, small speaker)", "Transport", "mono side sub small speaker listen", [ap] {
    Run& r = run();
    r.mode = (r.mode + 1) % 5;
    ap->setListenMode(kModes[r.mode]);
    ap->ui().notify(std::string("Listening: ") + kModeNames[r.mode] + (r.mode ? " (only what you hear; exports are untouched)" : ""), 0);
    refresh();
  });
  C("ref.loopLoud", "Loop the loudest 8 bars (and cue each reference at its loudest part)", "Transport", "loudest loop reference chorus drop", [ap] { loopLoud(*ap); });
  C("ref.add", "Load a reference song\xE2\x80\xA6", "View", "reference add load wav flac", [ap] { if (!songOf(*ap)) return needSong(*ap); RefWin::add(*ap); });
  C("ref.remove", "Remove the reference", "View", "reference remove delete", [ap] {
    song::Song* S = songOf(*ap);
    if (!S) return needSong(*ap);
    const auto refs = refList(*S);
    if (refs.empty()) { ap->ui().notify("No reference is loaded", 0); return; }
    const Run& r = run();
    RefWin::remove(*ap, std::clamp(r.act >= 0 ? r.act : r.last, 0, (int)refs.size() - 1));
  });
  C("ref.line", "Map: reference song as a line", "View", "reference line spectrum map compare shape", [ap] {
    ui::ArrMapPanel* M = ap->arrangement()->mapPanel();
    M->setRefLine(!M->refLine);
    const song::Song* S = songOf(*ap);
    if (M->refLine && (!S || refList(*S).empty())) ap->ui().notify("The line shows once you load a reference song", 0);
    refresh();
  }, [ap] { return ap->arrangement() && ap->arrangement()->mapPanel()->refLine; });
  if (ui::ArrangeScreen* A = app.arrangement()) {
    A->mapPanel()->refAsk = [ap](ui::MapSpectrum::Ref& r) { return lineOf(*ap, r); };
    lineMoved() = [A] { if (ui::View::alive(A)) for (ui::ArrMapPanel* M : A->maps()) M->refChanged(); };  // a file may be ready after the window is gone
    A->mapPanel()->refChanged();
    A->refIsOn = [] { return run().act >= 0; };
    if (A->mixer()) A->mixer()->refName = [ap] { std::string n; return refName(*ap, n) ? n : std::string(); };  // the Master's key while it sounds
    A->onReference = [ap](const std::vector<std::string>& paths) { RefWin::place(*ap, paths); };
  }
}

}  // namespace fn::rest
