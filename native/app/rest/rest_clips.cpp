// Fortuan Native (task NGP7): linked clips, Shift-drag copies, MIDI clips bounced onto audio tracks, note chance and slide
// windows, automation over a range, fair compare, record the launcher to the arrangement, CPU per track; the Sheet window.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>
#include <thread>

#include "arrange/arrange.h"
#include "core/live_parts.h"
#include "edits.h"
#include "files/audio.h"
#include "frame/frame.h"
#include "frame/json.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPaint.h"
#include "json.h"
#include "pianoroll/piano_roll.h"
#include "arrange/lane_hand.h"
#include "rest/clip_menu.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "rest/groove_window.h"
#include "scene.h"
#include "song/launcher.h"
#include "core/ui/value_table.h"
#include "core/ui/win_tab.h"
#include "core/safe_text.h"

namespace fn::rest {

namespace fs = std::filesystem;
using fm::Value;
using frame::Json;

// ---------------------------------------------------------------- the sheet window
namespace {
std::map<std::string, Sheet*>& sheets() { static std::map<std::string, Sheet*> m; return m; }
}  // namespace

Sheet::Sheet(const std::string& title, float w) : ui::Box(ui::Box::Panel2, 8, true) {
  width(w).padding(14).gap(8);
  outset = 14;
  View* top = add<View>();
  top->row().alignItems(1).gap(8);
  ui::addWinTab(this, top, title, [this] { close(); });
  body = add<View>();
  body->gap(6);
  View* foot = add<View>();
  foot->row().alignItems(1).gap(8);
  sign = foot->add<ui::SignView>(ui::Sign::Press, 24);
  sign->setHidden(true);
  note = foot->add<ui::Label>("", 1, ui::Label::Mut);
  note->lines(3).grow().shrink(1);
}
Sheet::~Sheet() {
  for (auto it = sheets().begin(); it != sheets().end(); ++it) if (it->second == this) { sheets().erase(it); break; }
}
bool Sheet::key(const KeyEvent& e) {
  if (e.key == Key::Escape) { close(); return true; }
  return false;
}
void Sheet::close() {
  for (auto it = sheets().begin(); it != sheets().end(); ++it) if (it->second == this) { sheets().erase(it); break; }
  if (window()) window()->closeLayer(this);
}
Sheet* findSheet(const std::string& id) { auto it = sheets().find(id); return it == sheets().end() ? nullptr : it->second; }
Sheet* openSheet(AppCore& app, const std::string& id, std::unique_ptr<Sheet> s) {
  if (Sheet* old = findSheet(id)) old->close();
  Sheet* p = s.get();
  ui::Window& w = app.ui();
  const float down = 26.f * (float)(sheets().size() % 8);  // each a little lower, so the title of the one before stays in sight
  w.openLayer(std::move(s), {std::max(8.f, w.size().width() - 520 - down), 48 + down}, false, false);
  sheets()[id] = p;
  return p;
}
void drawText(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, float size, SkColor col, bool right) {
  SkFont f = x.text.inter(400, size);
  SkPaint p;
  p.setColor(col);
  p.setAntiAlias(true);
  if (right) px -= utf8::width(f, s);
  utf8::draw(c, s, px, py, f, p);
}

bool workRange(AppCore& app, double& a, double& b, std::string* from) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = songOf(app);
  if (!S) return false;
  if (A->timeRange(a, b)) { if (from) *from = "the range"; return true; }
  if (S->loopOn && S->loopB > S->loopA) { a = S->loopA; b = S->loopB; if (from) *from = "the loop"; return true; }
  double lo = 1e300, hi = -1e300;
  for (auto& id : A->selected()) {
    int t, c;
    if (!S->findClip(id, t, c)) continue;
    lo = std::min(lo, S->tracks[t].clips[c].start);
    hi = std::max(hi, S->tracks[t].clips[c].start + S->tracks[t].clips[c].len);
  }
  if (hi > lo) { a = lo; b = hi; if (from) *from = "the selected clips"; return true; }
  return false;
}

// ---------------------------------------------------------------- MIDI clip -> audio
bool bounceClipToAudio(AppCore& app, const std::string& clipId, int dstTrack, double at) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = songOf(app);
  int ti, ci;
  if (!S || !S->findClip(clipId, ti, ci) || !S->tracks[ti].clips[ci].midi) return false;
  const song::Clip& k = S->tracks[ti].clips[ci];
  const std::string tid = S->tracks[ti].id, name = (k.name.empty() ? S->tracks[ti].name : k.name) + " (audio)";
  const double start = k.start, len = k.len;
  Value sc;
  std::string err;
  if (!fm::json::read(S->sceneJsonOnly(48000, S->audioDir(), {tid}), sc, err)) return false;
  sc = fm::scene::withoutTiming(sc);
  Value N = sc.get("nodes");
  std::vector<Value> ns;
  for (size_t i = 0; i < N.size(); ++i) {
    Value n = N.at(i);
    if (n.get("clips").isArr()) {
      std::vector<Value> keep;
      if (std::string(n.get("id").str()) == tid) {
        Value C = n.get("clips");
        for (size_t j = 0; j < C.size(); ++j) if (std::fabs(C.at(j).get("s").num() - start) < 1e-6) keep.push_back(C.at(j));
      }
      n = fm::objWith(n, fm::key("clips"), fm::makeArr(std::move(keep)));
    }
    ns.push_back(n);
  }
  sc = fm::objWith(sc, fm::key("nodes"), fm::makeArr(std::move(ns)));
  const std::string work = (fs::temp_directory_path() / "fortuan-render").string();
  fs::create_directories(work);
  song::Engine::BounceJob j;
  j.scene = fm::json::toText(sc);
  { song::Song::AutoArgs a; a.only = {tid}; j.autoList = S->autoListJson(a); }
  j.out = work + "/" + clipId + "-bounce.wav";
  j.from = start;
  j.to = start + len;
  j.tail = 1;
  j.rate = 48000;
  j.seed = S->exportSeed();
  const std::string dstId = dstTrack >= 0 && dstTrack < (int)S->tracks.size() ? S->tracks[dstTrack].id : "";
  AppCore* ap = &app;
  const std::string out = j.out;
  const double place = at >= 0 ? at : start;
  bouncePending(app, 1);
  A->engine().bounce(j, work, [ap, out, name, dstId, place](bool ok, std::string res) {
    ui::ArrangeScreen* A = ap->arrangement();
    song::Song* S = songOf(*ap);
    files::Pcm pcm;
    std::string err;
    bouncePending(*ap, -1);
    if (!ok || !S || !files::readAudio(out, pcm, err)) { ap->ui().notify("The bounce failed: " + (ok ? err : res), 3); return; }
    std::string buf = S->addAudio(pcm.L, pcm.R, pcm.sr, err);
    int tr = -1;
    if (buf.empty() || S->addAudioClip(dstId.empty() ? -1 : S->trackIndex(dstId), buf, place, name, &tr).empty()) { ap->ui().notify(err, 3); return; }
    A->edited(true);
    ap->ui().notify("The MIDI clip is audio now: " + name, 1);
  });
  return true;
}

// ---------------------------------------------------------------- engine polling while a bounce runs
namespace {
class Poller;
Poller* gPoller = nullptr;
class Poller : public ui::View {
 public:
  explicit Poller(AppCore& app) : fApp(app) { setHidden(true); }
  ~Poller() override { if (gPoller == this) gPoller = nullptr; }
  int pending = 0;
  bool tick(double) override {
    if (pending <= 0 || !fApp.arrangement()) return false;
    fApp.arrangement()->engine().poll();
    return pending > 0;
  }
 private:
  AppCore& fApp;
};
}  // namespace
int pendingBounces() { return gPoller ? gPoller->pending : 0; }
void bouncePending(AppCore& app, int delta) {
  if (!gPoller || gPoller->window() != &app.ui()) gPoller = app.ui().root()->add<Poller>(app);
  gPoller->pending = std::max(0, gPoller->pending + delta);
  if (gPoller->pending > 0) gPoller->animate();
}

// ---------------------------------------------------------------- CPU per track and device
namespace {
struct CpuJob {
  std::atomic<bool> done{false};
  std::string json;
  std::thread th;
  ~CpuJob() { if (th.joinable()) th.join(); }
};
class CpuSheet : public Sheet {
 public:
  CpuSheet(AppCore& app) : Sheet("CPU per track and device", 420), fApp(app) {
    fList = body->add<ui::ValueTable>(18);
    View* r = body->add<View>();
    r->row().gap(8);
    r->add<ui::Button>("Measure again", [this] { measure(); });
    note->setText("Average render time per device buffer since the last measure, from 421Thalamus. Play the song for real numbers.");
    measure();
  }
  void measure() {
    if (fJob && !fJob->done) return;
    fJob = std::make_shared<CpuJob>();
    std::shared_ptr<CpuJob> j = fJob;
    song::Engine* e = &fApp.arrangement()->engine();
    j->th = std::thread([j, e] { j->json = e->statusJson(); j->done = true; });
    fList->setText("Measuring…");
    if (window()) wakeAt(window()->now() + 0.1);
  }
  void wake(double now) override {
    if (!fJob) return;
    if (!fJob->done) { wakeAt(now + 0.1); return; }
    show(fJob->json);
  }
  void show(const std::string& status) {
    Json st = Json::parse(status);
    const Json* costs = st.find("costs");
    song::Song* S = songOf(fApp);
    std::map<std::string, double> perTrack;
    std::vector<std::pair<double, std::string>> devs;
    if (costs)
      for (auto& c : costs->a) {
        std::string tr = c.get("track"), dv = c.get("device");
        double us = c.getNum("us");
        perTrack[tr] += us;
        std::string tn = tr;
        if (S) { int t = S->trackIndex(tr); if (t >= 0) tn = S->tracks[t].name; }
        if (dv != "track") devs.push_back({us, tn + " > " + devName(S, tr, dv)});
      }
    std::vector<std::pair<double, std::string>> tr;
    for (auto& [id, us] : perTrack) { std::string n = id; if (S) { int t = S->trackIndex(id); if (t >= 0) n = S->tracks[t].name; } tr.push_back({us, n}); }
    std::sort(tr.rbegin(), tr.rend());
    std::sort(devs.rbegin(), devs.rend());
    std::string t;
    char b[48];
    if (tr.empty()) t = status.empty() ? "This engine reports no costs (no sound in this build)." : "Nothing measured yet: play the song, then Measure again.";
    else {
      t = "Tracks\n";
      for (size_t i = 0; i < tr.size() && i < 8; ++i) { std::snprintf(b, sizeof b, "  %.1f us\n", tr[i].first); t += tr[i].second + b; }
      t += "Devices\n";
      for (size_t i = 0; i < devs.size() && i < 8; ++i) { std::snprintf(b, sizeof b, "  %.1f us\n", devs[i].first); t += devs[i].second + b; }
    }
    fList->setText(t);
    shown = (int)tr.size();
  }
  static std::string devName(song::Song* S, const std::string& tr, const std::string& dv) {
    if (dv == "instrument" || !S) return dv;
    int t = S->trackIndex(tr);
    if (t >= 0) for (auto& f : S->tracks[t].fx) if (f.id == dv) return f.type;
    return dv;
  }
  int shown = -1;

 private:
  AppCore& fApp;
  ui::ValueTable* fList;
  std::shared_ptr<CpuJob> fJob;
};
}  // namespace

void openCpuPer(AppCore& app) {
  if (!app.arrangement()) return;
  openSheet(app, "cpuPer", std::make_unique<CpuSheet>(app));
}

// ---------------------------------------------------------------- note chance / slide windows
namespace {
const char* kCd[][2] = {{"", "Always"},          {"1:2", "1st of every 2"}, {"2:2", "2nd of every 2"}, {"1:3", "1st of every 3"},
                        {"2:3", "2nd of every 3"}, {"3:3", "3rd of every 3"}, {"1:4", "1st of every 4"}, {"2:4", "2nd of every 4"},
                        {"3:4", "3rd of every 4"}, {"4:4", "4th of every 4"}, {"first", "Only the first pass"}, {"!first", "Every pass but the first"}};

// the open piano roll's selected notes, edited in their raw values (one undo step)
int editSelNotes(AppCore& app, const char* label, const std::function<Value(Value)>& f) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = songOf(app);
  ui::PianoRoll* pr = A ? A->pianoRoll() : nullptr;
  if (!S || !pr || !pr->isOpen()) { app.ui().notify("Open a MIDI clip in the piano roll and select notes first", 2); return 0; }
  std::vector<int> ix = pr->selected();
  if (ix.empty()) { app.ui().notify("Select notes in the piano roll first", 2); return 0; }
  std::vector<song::Song::ENote> ns = S->clipNotes(pr->clipId);
  int n = 0;
  for (int i : ix) {
    if (i < 0 || i >= (int)ns.size()) continue;
    Value r = ns[i].raw.isObj() ? ns[i].raw : fm::ObjBuilder().build();
    ns[i].raw = f(r);
    ++n;
  }
  if (n && S->setClipNotes(pr->clipId, ns, false, label)) { pr->loadNotes(); A->edited(true); }
  return n;
}

std::vector<std::pair<double, double>> slidePts(const std::string& k, double a) {
  a = std::clamp(a, 0.25, 24.0);
  if (k == "up") return {{0, 0}, {1, a}};
  if (k == "down") return {{0, 0}, {1, -a}};
  if (k == "scoop") return {{0, -a}, {0.25, 0}, {1, 0}};
  if (k == "drop") return {{0, a}, {0.25, 0}, {1, 0}};
  if (k == "fall") return {{0, 0}, {0.6, 0}, {1, -a}};
  if (k == "lift") return {{0, 0}, {0.6, 0}, {1, a}};
  return {};
}
std::vector<std::pair<double, double>> pressPts(const std::string& k, double d) {
  d = std::clamp(d, 0.0, 1.0);
  const double lo = std::round((1 - d) * 1000) / 1000;
  if (k == "in") return {{0, lo}, {1, 1}};
  if (k == "out") return {{0, 1}, {1, lo}};
  if (k == "hump") return {{0, lo}, {0.5, 1}, {1, lo}};
  if (k == "dip") return {{0, 1}, {0.5, lo}, {1, 1}};
  return {};
}
Value ptsValue(const std::vector<std::pair<double, double>>& P) {
  std::vector<Value> xs;
  for (auto& [t, v] : P) xs.push_back(fm::makeArr({Value::num(t), Value::num(v)}));
  return fm::makeArr(std::move(xs));
}
}  // namespace

// tests: the selected notes' chance/ratchet/condition, slide and pressure (what the windows' buttons do)
int setNoteChance(AppCore& app, double ch, int rt, const std::string& cd, int which) {
  return editSelNotes(app, "Note chance", [&](Value n) {
    if (which & 1) n = ch >= 1 ? fm::objWithout(n, fm::key("ch")) : fm::objWith(n, fm::key("ch"), Value::num(std::round(std::clamp(ch, 0.0, 1.0) * 100) / 100));
    if (which & 2) n = rt < 2 ? fm::objWithout(n, fm::key("rt")) : fm::objWith(n, fm::key("rt"), Value::num(std::min(8, rt)));
    if (which & 4) n = cd.empty() ? fm::objWithout(n, fm::key("cd")) : fm::objWith(n, fm::key("cd"), Value::str(cd));
    return n;
  });
}
int setNoteExpr(AppCore& app, const std::string& slide, double semis, const std::string& press, double depth) {
  return editSelNotes(app, "Note slide and pressure", [&](Value n) {
    Value e = n.get("nex").isObj() ? n.get("nex") : fm::ObjBuilder().build();
    auto s = slidePts(slide, semis);
    auto p = pressPts(press, depth);
    e = s.empty() ? fm::objWithout(e, fm::key("ps")) : fm::objWith(e, fm::key("ps"), ptsValue(s));
    e = p.empty() ? fm::objWithout(e, fm::key("pp")) : fm::objWith(e, fm::key("pp"), ptsValue(p));
    return e.obj()->size() ? fm::objWith(n, fm::key("nex"), e) : fm::objWithout(n, fm::key("nex"));
  });
}

namespace {
void openChance(AppCore& app) {
  auto s = std::make_unique<Sheet>("Note chance, ratchet and condition", 400);
  AppCore* ap = &app;
  View* b = s->body;
  b->add<ui::Label>("Chance (the selected notes play this often)", 1, ui::Label::Lab);
  View* r1 = b->add<View>();
  r1->row().gap(6).wrap();
  for (int v : {100, 90, 75, 50, 25, 10}) r1->add<ui::Button>(std::to_string(v) + " %", [ap, v] { setNoteChance(*ap, v / 100.0, 1, "", 1); });
  b->add<ui::Label>("Ratchet (quick hits in the note's length)", 1, ui::Label::Lab);
  View* r2 = b->add<View>();
  r2->row().gap(6).wrap();
  for (int v : {1, 2, 3, 4, 6, 8}) r2->add<ui::Button>(v == 1 ? std::string("Off") : "×" + std::to_string(v), [ap, v] { setNoteChance(*ap, 1, v, "", 2); });
  b->add<ui::Label>("Condition (which passes of the loop)", 1, ui::Label::Lab);
  View* r3 = b->add<View>();
  r3->row().gap(6).wrap();
  for (auto& c : kCd) { std::string id = c[0]; r3->add<ui::Button>(c[1], [ap, id] { setNoteChance(*ap, 1, 1, id, 4); }); }
  View* r4 = b->add<View>();
  r4->row().gap(6);
  r4->add<ui::Button>("Re-roll the song's chance", [ap] {
    song::Song* S = songOf(*ap);
    if (!S) return;
    S->setSongKey("chSeed", Value::num(1 + (double)(std::hash<std::string>()(fm::edits::newId()) % 2147483000u)));
    ap->arrangement()->edited(true);
    ap->ui().notify("Chance rolled again: this song now plays a different set of the chancy notes.", 0);
  });
  s->note->setText("The roll comes from the song's seed, the note and the pass: the song plays and exports the same until you re-roll.");
  openSheet(app, "noteChance", std::move(s));
}
void openExpr(AppCore& app) {
  auto s = std::make_unique<Sheet>("Note slide and pressure", 420);
  AppCore* ap = &app;
  auto st = std::make_shared<std::pair<std::string, std::string>>("", "");
  View* b = s->body;
  b->add<ui::Label>("Slide (pitch over the note, 2 semitones)", 1, ui::Label::Lab);
  View* r1 = b->add<View>();
  r1->row().gap(6).wrap();
  const char* sk[][2] = {{"", "No slide"}, {"up", "Up"}, {"down", "Down"}, {"scoop", "Scoop"}, {"drop", "Drop"}, {"fall", "Fall off"}, {"lift", "Lift"}};
  for (auto& k : sk) { std::string id = k[0]; r1->add<ui::Button>(k[1], [ap, st, id] { st->first = id; setNoteExpr(*ap, st->first, 2, st->second, 0.7); }); }
  b->add<ui::Label>("Pressure (loudness over the note)", 1, ui::Label::Lab);
  View* r2 = b->add<View>();
  r2->row().gap(6).wrap();
  const char* pk[][2] = {{"", "Flat"}, {"in", "Swell in"}, {"out", "Swell out"}, {"hump", "Hump"}, {"dip", "Dip"}};
  for (auto& k : pk) { std::string id = k[0]; r2->add<ui::Button>(k[1], [ap, st, id] { st->second = id; setNoteExpr(*ap, st->first, 2, st->second, 0.7); }); }
  s->note->setText("421Thalamus plays the slide and pressure of each note (its nex paths).");
  openSheet(app, "noteExpr", std::move(s));
}
}  // namespace

// ---------------------------------------------------------------- automation over the range
namespace {
// the selected track's first shown parameter lane, else its volume lane is shown and used
int paramLane(AppCore& app, int t, std::string& key) {
  song::Song* S = songOf(app);
  if (!S || t < 0 || t >= (int)S->tracks.size()) return -1;
  for (size_t i = 0; i < S->tracks[t].lanes.size(); ++i) if (S->tracks[t].lanes[i].param) { key = S->tracks[t].lanes[i].key; return (int)i; }
  key = "p:t:" + S->tracks[t].id + ":vol";
  S->showLane(t, key, true);
  return 0;
}
double valueAt(const std::vector<song::Pt>& P, double b, double def) {
  if (P.empty()) return def;
  if (b <= P.front().b) return P.front().v;
  for (size_t i = 1; i < P.size(); ++i)
    if (b < P[i].b) return P[i - 1].v + (P[i].v - P[i - 1].v) * (b - P[i - 1].b) / std::max(1e-9, P[i].b - P[i - 1].b);
  return P.back().v;
}
std::vector<song::Pt> clipboardPts;
double clipboardLen = 0;
}  // namespace

// tests: shape = fadeIn fadeOut swell dip hold ramp; piece = repeat stretch cut copy paste
bool autoRange(AppCore& app, const std::string& shape) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = songOf(app);
  double a, b;
  if (!S) { needSong(app); return false; }
  if (!workRange(app, a, b)) { app.ui().notify("Turn the loop on over the range (or select clips), then draw automation over it", 2); return false; }
  std::string key;
  const int t = A->selTrack;
  if (paramLane(app, t, key) < 0) return false;
  const std::vector<song::Pt>* cur = S->lanePoints(t, key, "");
  std::vector<song::Pt> P = cur ? *cur : std::vector<song::Pt>{};
  const double from = valueAt(P, a, 0.8), to = valueAt(P, b, 0.8);
  std::vector<song::Pt> out;
  for (auto& p : P) if (p.b < a - 1e-9 || p.b > b + 1e-9) out.push_back(p);
  for (auto& r : rangeShape(shape, a, b, from, to)) { song::Pt q; q.b = r.b; q.v = std::clamp(r.v, 0.0, 1.0); out.push_back(q); }
  std::sort(out.begin(), out.end(), [](const song::Pt& x, const song::Pt& y) { return x.b < y.b; });
  if (!S->setPoints(t, key, "", out, false, "Automation over the range")) return false;
  A->autoChanged();
  return true;
}
bool autoPiece(AppCore& app, const std::string& op) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = songOf(app);
  double a, b;
  if (!S) { needSong(app); return false; }
  const int t = A->selTrack;
  std::string key;
  if (paramLane(app, t, key) < 0) return false;
  const std::vector<song::Pt>* cur = S->lanePoints(t, key, "");
  std::vector<song::Pt> P = cur ? *cur : std::vector<song::Pt>{};
  if (op == "paste") {
    if (clipboardPts.empty()) { app.ui().notify("Copy an automation piece first", 2); return false; }
    a = A->cursor(); b = a + clipboardLen;
  } else if (!workRange(app, a, b)) { app.ui().notify("Turn the loop on over the range (or select clips) first", 2); return false; }
  const double L = b - a;
  std::vector<song::Pt> in, out;
  for (auto& p : P) (p.b >= a - 1e-9 && p.b <= b + 1e-9 ? in : out).push_back(p);
  auto edge = [&](double x) { song::Pt q; q.b = x; q.v = valueAt(P, x, 0.8); return q; };
  if (op == "copy") {
    clipboardPts.clear();
    clipboardPts.push_back(edge(a));
    for (auto p : in) { p.b -= a; clipboardPts.push_back(p); }
    clipboardPts[0].b = 0;
    clipboardLen = L;
    app.ui().notify("Automation piece copied", 0);
    return true;
  }
  std::vector<song::Pt> res;
  if (op == "repeat") {  // the piece once more right after the range; later points move on by its length
    for (auto p : out) { if (p.b > b) p.b += L; res.push_back(p); }
    res.push_back(edge(a));
    for (auto& p : in) res.push_back(p);
    for (auto p : in) { p.b += L; res.push_back(p); }
    { song::Pt q = edge(a); q.b = b + 1e-4; res.push_back(q); }
  } else if (op == "stretch") {  // twice as long
    for (auto p : out) { if (p.b > b) p.b += L; res.push_back(p); }
    for (auto p : in) { p.b = a + (p.b - a) * 2; res.push_back(p); }
  } else if (op == "cut") {
    res = out;
    res.push_back(edge(a));
    res.push_back(edge(b));
  } else if (op == "paste") {
    for (auto& p : out) res.push_back(p);
    for (auto p : clipboardPts) { p.b += a; res.push_back(p); }
  } else return false;
  std::sort(res.begin(), res.end(), [](const song::Pt& x, const song::Pt& y) { return x.b < y.b; });
  if (!S->setPoints(t, key, "", res, false, "Automation piece")) return false;
  A->autoChanged();
  return true;
}

// ---------------------------------------------------------------- record the launcher to the arrangement
namespace {
struct LaunchRec {
  bool armed = false, wasPlaying = false;
  struct Seg { std::string track, scene; double a = 0, b = -1; };
  std::vector<Seg> segs;
};
class LaunchWatch : public ui::View {
 public:
  LaunchWatch(AppCore& app, std::shared_ptr<LaunchRec> r) : fApp(app), fR(std::move(r)) { setHidden(true); }
  bool tick(double) override {
    ui::ArrangeScreen* A = fApp.arrangement();
    if (!fR->armed || !A) return false;
    const bool pl = A->playing();
    if (fR->wasPlaying && !pl) finish(A->beatNow());
    fR->wasPlaying = pl;
    return true;
  }
  void finish(double end) {
    song::Song* S = songOf(fApp);
    if (!S) return;
    const size_t before = S->history().undoSteps().size();
    int made = 0;
    for (auto& g : fR->segs) {
      const double b = g.b >= 0 ? g.b : end;
      const song::Clip* slot = S->ses.slot(g.track, g.scene);
      const int t = S->trackIndex(g.track);
      if (!slot || t < 0 || b - g.a < 1e-3 || slot->len <= 0) continue;
      if (!slot->midi || !slot->env.empty()) { made += S->layLoop(g.track, g.scene, g.a, b) ? 1 : 0; continue; }
      const double len = slot->len;
      const auto notes = slot->notes;  // the new clip rebuilds the song, and the slot with it
      std::string id = S->addMidiClip(t, g.a, b - g.a);
      if (id.empty()) continue;
      std::vector<song::Song::ENote> ns;
      for (double o = 0; o < b - g.a - 1e-9; o += len)
        for (auto& n : notes) {
          if (o + n.s >= b - g.a - 1e-9) continue;
          song::Song::ENote e;
          e.s = o + n.s; e.l = n.l; e.v = n.v; e.p = n.p;
          ns.push_back(e);
        }
      S->setClipNotes(id, ns, false, "Launcher recording");
      ++made;
    }
    fR->segs.clear();
    if (made) {
      S->squashSince(before, "Record the launcher to the arrangement");
      fApp.arrangement()->edited(true);
      fApp.ui().notify("What the launcher played is in the arrangement now", 1);
    }
  }

 private:
  AppCore& fApp;
  std::shared_ptr<LaunchRec> fR;
};
}  // namespace

// ---------------------------------------------------------------- install
void installClips(AppCore& app, Reg& C) {
  ui::ArrangeScreen* A = app.arrangement();
  AppCore* ap = &app;

  // grooves (groove_window.h)
  installGroove(app);
  auto picked = [ap]() -> std::vector<std::string> {
    if (!songOf(*ap)) { needSong(*ap); return {}; }
    auto s = ap->arrangement()->selected();
    if (s.empty()) ap->ui().notify("Select a clip first.", 2);
    return s;
  };
  C("groove.extract", "Extract groove from the selected clip", "Edit", "groove swing feel template pool shuffle", [ap, picked] { if (const auto s = picked(); !s.empty()) extractGroove(*ap, s[0]); });
  C("groove.window", "Groove window", "Edit", "groove pool swing feel apply shuffle", [ap] { openGroove(*ap); });
  C("groove.onOff", "Groove on or off (selected clips)", "Edit", "groove bypass before after compare", [ap, picked] { if (const auto s = picked(); !s.empty() && !grooveOnOff(*ap, s)) ap->ui().notify("The selected clip has no groove", 0); });
  C("groove.remove", "Take the groove off the selected clips", "Edit", "groove remove undo straight", [ap, picked] { if (const auto s = picked(); !s.empty() && !takeGrooveOff(*ap, s)) ap->ui().notify("The selected clip has no groove", 0); });

  // linked clips
  C("clip.linkedDup", "Duplicate as linked copy", "Edit", "linked duplicate alias ghost copy", [ap] {
    ui::ArrangeScreen* a = ap->arrangement();
    song::Song* S = songOf(*ap);
    if (!S) return needSong(*ap);
    auto sel = a->selected();
    if (sel.empty()) { ap->ui().notify("Select a clip first.", 2); return; }
    const size_t before = S->history().undoSteps().size();
    std::vector<std::string> nids = S->duplicateClips(sel);
    if (nids.size() != sel.size()) { a->edited(true); return; }
    S->linkClips(sel, nids);
    S->squashSince(before, "Duplicate as linked copy");
    a->edited(true);
    a->select(nids, false);
    ap->ui().notify(nids.size() == 1 ? "Linked copy: editing the notes, gain, warp or envelopes of one changes all " + std::to_string(linkedClips(*S, nids[0]).size()) + "." : std::to_string(nids.size()) + " linked copies", 0);
  });
  C("clip.unique", "Make unique (break the link)", "Edit", "unlink unique linked", [ap] {
    song::Song* S = songOf(*ap);
    if (!S) return needSong(*ap);
    int n = S->unlinkClips(ap->arrangement()->selected());
    if (!n) { ap->ui().notify("No linked clip selected.", 2); return; }
    ap->arrangement()->edited(false);
    ap->ui().notify(n == 1 ? "The clip is unique now: its edits stay its own." : std::to_string(n) + " clips are unique now.", 0);
  });
  // ties, locks, rotating, and automation that follows the clips (song/clip_hold.cpp, song/rotate.cpp, song/lane_carry.cpp)
  song::Song::onHeld = [ap] { if (ap->arrangement()) ap->arrangement()->heldNote(); };
  auto one = [ap](auto f) {  // the first selected clip, for the check marks
    song::Song* S = songOf(*ap);
    const auto sel = ap->arrangement()->selected();
    int t, k;
    return S && !sel.empty() && S->findClip(sel[0], t, k) && f(S->tracks[(size_t)t].clips[(size_t)k]);
  };
  C("clip.tie", "Tie the selected clips together (again: untie)", "Edit", "tie untie group clips together link bind", [ap] { ap->arrangement()->tieSelection(); },
    [one] { return one([](const song::Clip& c) { return c.tied; }); });
  C("clip.lock", "Lock the selected clips (again: unlock)", "Edit", "lock unlock clip protect freeze position", [ap] { ap->arrangement()->lockSelection(); },
    [one] { return one([](const song::Clip& c) { return c.held; }); });
  C("clip.rotateLater", "Rotate what is in the clip later by a step", "Edit", "rotate shift content wrap around loop notes audio right", [ap] { ap->arrangement()->rotateSelection(1); });
  C("clip.rotateEarlier", "Rotate what is in the clip earlier by a step", "Edit", "rotate shift content wrap around loop notes audio left", [ap] { ap->arrangement()->rotateSelection(-1); });
  C("auto.stay", "Lock automation to the song (moving a clip leaves it in place)", "Edit", "lock envelopes automation follows clips move with clip", [ap] {
    song::Song* S = songOf(*ap);
    if (!S) return needSong(*ap);
    if (!S->setAutoStays(!S->autoStays())) return;
    ap->arrangement()->edited(false);
    ap->ui().notify(S->autoStays() ? "Automation is locked to the song: it stays in place when clips move." : "Automation follows the clips: it moves, copies and pastes with them.", 0);
  }, [ap] { song::Song* S = songOf(*ap); return S && S->autoStays(); });
  C("clip.dragCopy", "Duplicate clips: start dragging with Shift held", "Edit", "copy drag shift alt duplicate",
    [ap] { ap->ui().notify("Shift-drag (or Alt-drag) a clip to copy it; Shift+Cmd/Ctrl-drag makes a linked copy.", 0); });
  C("clip.marquee", "Select clips with a rectangle", "Edit", "marquee box select rectangle",
    [ap] { ap->ui().notify("Drag on an empty part of the arrangement (or right-drag anywhere) to select the clips in the box.", 0); });
  C("clip.dropToAudio", "Drop, copy or paste a MIDI clip on an audio track: it is bounced to audio", "Edit", "bounce midi audio render",
    [ap] {
      ui::ArrangeScreen* a = ap->arrangement();
      song::Song* S = songOf(*ap);
      if (!S) return needSong(*ap);
      int dst = a->selTrack >= 0 && a->selTrack < (int)S->tracks.size() && S->tracks[a->selTrack].kind == "audio" ? a->selTrack : -1;
      int n = 0;
      for (auto& id : a->selected()) n += bounceClipToAudio(*ap, id, dst) ? 1 : 0;
      if (!n) ap->ui().notify("Select a MIDI clip to bounce; drag a MIDI clip onto an audio track to do the same.", 0);
    });
  A->onMidiOnAudio = [ap](const std::string& clipId, int dst, double beat) { bounceClipToAudio(*ap, clipId, dst, beat); };
  A->onStretched = [ap](const std::vector<std::string>& ids) { warpFit(*ap, ids); };

  // note chance and slide (the open piano roll's selected notes)
  C("note.chance", "Note chance, ratchet and condition…", "Edit", "probability ratchet condition random", [ap] { openChance(*ap); });
  C("note.expr", "Note slide and pressure…", "Edit", "glide slide pressure expression mpe", [ap] { openExpr(*ap); });

  // automation over the range
  C("auto.range", "Draw automation over the range (fade, swell, dip, hold)", "Edit", "automation range fade swell dip", [ap] {
    std::vector<ui::MenuItem> items;
    const char* sh[][2] = {{"fadeIn", "Fade in"}, {"fadeOut", "Fade out"}, {"swell", "Swell"}, {"dip", "Dip"}, {"hold", "Hold"}, {"ramp", "Straight line"}};
    for (auto& s : sh) { ui::MenuItem m; m.label = s[1]; std::string k = s[0]; m.run = [ap, k] { autoRange(*ap, k); }; items.push_back(m); }
    ui::openMenu(ap->ui(), items, {240, 80});
  });
  C("auto.piece", "Repeat, stretch, cut or copy the automation piece of the range", "Edit", "automation piece repeat stretch copy", [ap] {
    std::vector<ui::MenuItem> items;
    const char* sh[][2] = {{"repeat", "Repeat after the range"}, {"stretch", "Stretch to twice as long"}, {"cut", "Cut (flat over the range)"},
                           {"copy", "Copy"}, {"paste", "Paste at the playhead"}};
    for (auto& s : sh) { ui::MenuItem m; m.label = s[1]; std::string k = s[0]; m.run = [ap, k] { autoPiece(*ap, k); }; items.push_back(m); }
    ui::openMenu(ap->ui(), items, {240, 80});
  });

  // the box around a piece of a curve, and random dots (arrange/lane_box.cpp)
  C("auto.curve", "Scale, tilt or stretch the automation curve in the range", "Edit", "automation curve box stronger weaker tilt stretch longer shorter", [ap] {
    if (ui::ArrangeScreen* a = ap->arrangement()) ui::openMenu(ap->ui(), a->curveItems(), {240, 80});
  });
  C("auto.box", "Put a box around the selected automation dots", "Edit", "automation box dots scale tilt stretch range", [ap] {
    if (ui::ArrangeScreen* a = ap->arrangement()) a->timeline()->hand().boxSelected();
  });
  C("auto.random", "Random range of the selected automation dots", "Edit", "automation random range dot chance variation every pass", [ap] {
    if (ui::ArrangeScreen* a = ap->arrangement()) ui::openMenu(ap->ui(), a->timeline()->hand().randomItems(), {240, 80});
  });

  // record the launcher to the arrangement
  auto rec = std::make_shared<LaunchRec>();
  LaunchWatch* watch = app.ui().root()->add<LaunchWatch>(app, rec);
  A->launcher().onChange = [rec](const std::string& track, const std::string& scene, double beat) {
    if (!rec->armed) return;
    for (auto& g : rec->segs) if (g.track == track && g.b < 0) g.b = beat;
    if (!scene.empty()) rec->segs.push_back({track, scene, beat, -1});
  };
  if (liveParts) {  // put away with the Clips view (core/live_parts.h)
    C("ses.record", "Clip launcher: record to arrangement (on or off)", "Clips", "record launcher arrangement session", [ap, rec, watch] {
      ui::ArrangeScreen* a = ap->arrangement();
      rec->armed = !rec->armed;
      if (rec->armed) {
        rec->segs.clear();
        // what plays now counts from here
        if (song::Song* S = songOf(*ap))
          for (auto& t : S->tracks)
            if (const song::LaunchState* st = a->launcher().state(t.id); st && !st->playing.empty()) rec->segs.push_back({t.id, st->playing, a->beatNow(), -1});
        rec->wasPlaying = a->playing();
        watch->animate();
        ap->ui().notify("Record to arrangement is on: what the launcher plays is written into the arrangement when you stop.", 0);
      } else {
        if (a->playing()) watch->finish(a->beatNow());
        ap->ui().notify("Record to arrangement is off", 0);
      }
    }, [rec] { return rec->armed; });
  }
}

// ---------------------------------------------------------------- the whole part
const std::vector<std::string>& ids() {
  static const std::vector<std::string> v = {
    "xlt.toggle", "bma.half", "midi.pressure", "midi.mpe", "view.midiio", "rec.midiTakes", "mx.dualPath", "view.autozoom", "view.cpuPer",
    "sq.cleanAll", "sq.classicAll", "lt.nudgeEarly", "lt.nudgeLate", "lt.nudgeReset", "inst.acen.setB", "inst.acen.ab", "inst.quasar.setB",
    "inst.quasar.ab", "fx.blackHole.setB", "fx.blackHole.ab", "inst.acen.abduct", "inst.acen.loadSample", "inst.fila.render",
    "inst.rmat.render", "inst.latt.render", "inst.mlth.render", "inst.topo.render", "inst.acen.render", "inst.cortex.render",
    "export.groupStems", "clip.linkedDup", "clip.unique", "clip.tie", "clip.lock", "clip.rotateLater", "clip.rotateEarlier", "auto.stay", "clip.dragCopy", "clip.marquee", "clip.dropToAudio", "edit.bounce", "edit.pasteAudio", "note.chance", "note.expr",
    "auto.range", "auto.piece", "auto.curve", "auto.box", "auto.random", "song.key", "clip.splitVoices", "fx.fair", "fx.fairOff", "ses.record",
    // part B
    "ref.panel", "ref.flip", "ref.mode", "ref.loopLoud", "album.page", "album.export", "mix.mfit", "arr.phrases", "arr.build",
    "ni.energyArc", "ni.drawArc", "ni.mixCheck", "ni.gainStaging", "ni.clashes", "ni.monoLoss", "ni.hpHints", "ni.freqMap", "ni.kickBass", "ni.levelJourney", "ni.clipExplain", "ni.harmonicRuler", "help.tour",
    // part C
    "file.exportDawproject", "file.importDawproject", "file.bundle", "share.sign", "osc.panel", "device.import", "smp.zones", "wz.tool",
    "fx.rack", "fx.rackPreset", "fx.rackPanel", "cpt.tool", "midi.sync", "rec.computer",
  };
  return v;
}

void install(AppCore& app) {
  frame::Registry& R = app.frame().cmds;
  if (!app.arrangement() || !app.ui().root()) return;
  Reg C;
  C.add = [&R](const char* id, const char* title, const char* group, const char* kw, std::function<void()> run, std::function<bool()> checked) {
    if (R.find(id)) return;
    frame::CommandDef d;
    d.id = id;
    d.title = title;
    d.group = group;
    d.keywords = kw;
    d.run = std::move(run);
    d.checked = std::move(checked);
    R.add(std::move(d));
  };
  installA(app, C);
  installB(app, C);
  installC(app, C);
  installMix(app, C);
  installFair(app, C);
  installRacks(app, C);
  installPitch(app, C);
  installClipMenu(app);
  installBounce(app, C);
  installSongKey(app, C);
  installVoices(app, C);
  installSync(app, C);
  installRecComputer(app, C);
}

}  // namespace fn::rest
