// Fortuan Native: Tutorials (see lessons.h): their texts, the runner's course and the commands. The marks and the box on the
// screen are guide.cpp, the hand hand.cpp, where things are places.cpp, the list and the ? menu help_menu.cpp.
#include "lessons/lessons.h"

#include "lessons/guide.h"
#include "lessons/runner.h"

namespace fn::lessons {

const std::vector<LessonDef>& all() {
  static const std::vector<LessonDef> L = [] {
    std::vector<LessonDef> v = {
      {"lm.rollingBass", "A rolling bass", 3, "Sound", {
        {"tempo", "Set the tempo to 145", "Drag the big digits, or double-click and type 145."},
        {"playing", "Press Play and keep it playing", "Space does it, too. Every step is heard at once."},
        {"roll", "Fill the three 16ths after each kick", "Double-click each green place. The kick plays on the beat, the bass between."},
        {"decay", "Make each note shorter than a 16th", "Turn Decay down. Longer notes run into each other."},
        {"cutoff", "Shape the tone with Cutoff", "Lower is rounder, higher brings out the bite.", true, true}}},
      {"lm.sidechain", "Sidechain kick and bass", 2, "Sound", {
        {"playing", "Press Play", "Kick and bass share the low end. Listen to both."},
        {"pumpOn", "Turn the pump on", "Switch on Sidechain on the Bass track: each kick lowers the bass."},
        {"depth", "Duck the bass under the kick", "Turn Depth to 50 to 80 %. It is the room the kick gets."},
        {"release", "Let it come back in time", "Turn Shape until the bass is back after one 16th."},
        {"compare", "Compare: off, then on", "Switch Sidechain off and on again.", true, true}}},
      {"lm.filterBuild", "A build with a filter sweep", 3, "Automation", {
        {"loopBuild", "Loop the Build", "Double-click the Build section above the tracks."},
        {"dark", "Start dark", "Turn Cutoff of the Bass under 200 Hz."},
        {"writeOn", "Turn on Automation write", "Every knob you move while the song plays is written now."},
        {"playing", "Press Play", "It writes from the moment you move a knob."},
        {"sweep", "Sweep Cutoff up across the Build", "Turn it slowly from low to high while the Build plays."},
        {"writeOff", "Turn write off and listen", "Click Automation again. Cutoff now moves by itself."}}},
      {"lm.mixDrop", "Mixing a drop", 4, "Mixing", {
        {"loopDrop", "Loop the Drop and play it", "Double-click the Drop section above the tracks, then press Play."},
        {"soloKick", "Solo the kick", "Everything else is set against it."},
        {"kickLevel", "Kick peaks near -6 dBFS", "Drag its level until Master peaks between -8 and -4."},
        {"unsolo", "Unsolo the kick", "Click Solo again: the whole drop is back."},
        {"bassFit", "Fit the bass under the kick", "Pull the bass 2 dB or more under the kick."},
        {"pumpCheck", "Check the pump", "Sidechain on, Depth at 30 % or more."}}},
    };
    addMoreLessons(v);
    return v;
  }();
  return L;
}
const std::vector<const char*>& goals() {
  static const std::vector<const char*> G = {"First steps", "Writing", "Sound", "Arranging", "Automation", "Mixing"};
  return G;
}
const LessonDef* find(const std::string& id) {
  for (auto& l : all()) if (id == l.id || "lm." + id == l.id) return &l;
  return nullptr;
}
std::vector<const LessonDef*> ordered() {
  std::vector<const LessonDef*> v;
  for (auto* g : goals()) for (auto& l : all()) if (std::string(l.goal) == g) v.push_back(&l);
  return v;
}

bool quick = false;

namespace { Runner* gRun = nullptr; }
Runner* runner() { return gRun; }
Runner* theRunner() { return gRun; }

const Work* workOf(const std::string& check) {
  static const std::map<std::string, Work> W = [] {
    std::map<std::string, Work> w;
    addFirstWorks(w);
    addMoreWorks(w);
    return w;
  }();
  auto it = W.find(check);
  return it == W.end() ? nullptr : &it->second;
}

// ---- the course of a tutorial
void Runner::show() { if (guide) guide->refresh(); }
void Runner::leaveStep() {
  stopHand();
  if (backAt >= 0) pumpBack();
  level = 0;
  turn = false;
  if (inWork && inWork->leave && S()) inWork->leave(*this);
  inWork = nullptr;
}
void Runner::stepIn() {
  leaveStep();
  ok = false;
  if (!S()) return;
  inWork = work();
  note.erase("aim");
  s0 = snap();
  if (inWork && inWork->enter) inWork->enter(*this);
  const StepDef& st = step();
  if (!st.mustAct && check(st.check)) { ok = true; did.insert(i); }
  saveProgress(les->id, i);
  show();
}
void Runner::pass() {
  if (!les) return;
  if (ended || !S()) { show(); return; }
  // pump switches for the compare step
  Pump P;
  const int b = trk("bass");
  const int on = pump(b, P) ? (P.on ? 1 : 0) : -1;
  if (pumpWas >= 0 && on >= 0 && on != pumpWas) ++tog;
  pumpWas = on;
  const double t = now();
  if (auto* c = clipById(s0.clip); !c && step().check == std::string("roll"))  // a clip drawn during the step counts
    if (auto* n = clipOf(b)) s0.clip = n->id;
  goOn(t);
  while (!pk.empty() && pk.front().first < t - 3) pk.pop_front();
  if (!ok && !hand.on && check(step().check)) { ok = true; turn = false; did.insert(i); }
  show();
}
void Runner::saveProgress(const std::string& id, int n) {
  frame::Prefs& P = app.frame().prefs;
  frame::Json j = frame::Json::parse(P.text("lessons.progress"));
  if (j.type != frame::Json::Obj) j = frame::Json::object();
  const frame::Json* cur = j.find(id);
  if (cur && cur->str() == "done") return;
  if (n < 0) j.set(id, frame::Json("done"));
  else if (!cur || cur->num(-1) < n) j.set(id, frame::Json(n));
  else return;
  P.set("lessons.progress", frame::Json(j.dump()));
}
void Runner::finish() {
  leaveStep();
  saveProgress(les->id, -1);
  ended = finished = true;
  show();
}

bool start(const std::string& id, int at) {
  Runner* R = gRun;
  const LessonDef* les = find(id);
  if (!R || !les) return false;
  if (!R->S()) R->app.frame().cmds.run("project.new");  // the first steps are for somebody without a song
  if (!R->S()) { R->app.ui().notify("Open a song first", 0); return false; }
  if (R->les) end();
  // what the last tutorial opened (Export, the window of a track that follows the chords) would lie over the places of this one
  auto* x = R->app.fileServices().exporter();
  for (ui::View* l : R->windows()) if (R->opened.count(l) && !(x && x->busy())) R->app.ui().closeLayer(l);
  R->opened.clear();
  R->stood = R->windows();
  R->les = les;
  R->i = std::clamp(at, 0, (int)les->steps.size() - 1);
  R->pk.clear();
  R->pumpWas = -1;
  R->backAt = -1;
  R->level = 0;
  R->mine.clear();
  R->note.clear();
  R->num.clear();
  R->did.clear();
  for (int k = 0; k < R->i; ++k) R->did.insert(k);  // gone on with later
  R->ended = R->finished = R->answered = false;
  R->atStart.clear();
  R->clips0.clear();
  for (auto& t : R->S()->tracks) { R->atStart.insert(t.id); for (auto& c : t.clips) R->clips0.insert(c.id); }
  Guide::open(*R);
  R->stepIn();
  return true;
}
void end() {
  Runner* R = gRun;
  if (!R || !R->les) return;
  if (!R->ended) R->leaveStep();
  R->opened.clear();
  for (ui::View* l : R->windows()) if (!R->stood.count(l)) R->opened.insert(l);
  R->les = nullptr;
  R->ended = false;
  if (Guide* g = R->guide) { R->guide = nullptr; R->app.ui().closeLayer(g); }
}
void close() {
  if (!running()) return;
  if (!gRun->ended && !gRun->added().empty()) { gRun->leaveStep(); gRun->ended = true; gRun->show(); return; }  // asks what to do with them first
  end();
}
bool running() { return gRun && gRun->les; }
bool atEnd() { return running() && gRun->ended; }
std::string current() { return running() ? gRun->les->id : ""; }
int stepIndex() { return running() ? gRun->i : -1; }
bool stepOk() { return running() && gRun->ok; }
std::string liveLine() { return running() ? gRun->live(gRun->step().check) : ""; }
bool doIt() {
  if (!running() || gRun->ended || !gRun->step().fix) return false;
  return gRun->startHand(false);
}
bool showMe() {
  if (!running() || gRun->ended || !gRun->step().fix) return false;
  return gRun->startHand(true);
}
bool handBusy() { return running() && gRun->hand.on; }
void next() {
  if (!running() || gRun->ended) return;
  Runner* R = gRun;
  if (R->i + 1 >= (int)R->les->steps.size()) { R->finish(); return; }
  jump(R->i + 1);
}
void back() { if (running() && gRun->i > 0) jump(gRun->i - 1); }
void jump(int i) {
  if (!running() || gRun->ended || i < 0 || i >= (int)gRun->les->steps.size()) return;
  gRun->leaveStep();
  gRun->i = i;
  gRun->stepIn();
}
void tick() { if (running()) gRun->pass(); }
void keep(bool yes) {
  if (!atEnd() || gRun->answered) return;
  Runner* R = gRun;
  R->answered = true;
  R->kept = yes;
  if (!yes && R->S()) {
    const size_t before = R->S()->history().undoSteps().size();
    for (auto& id : R->added()) if (const int t = R->trackOf(id); t >= 0) R->S()->deleteTrack(t);
    R->S()->squashSince(before, "Tutorial: take its tracks away");
    R->A()->edited(true);
  }
  R->show();
}
const LessonDef* nextOf(const std::string& id) {  // the next one that is not done yet, in the order of the list
  const auto L = ordered();
  size_t at = 0;
  for (size_t k = 0; k < L.size(); ++k) if (id == L[k]->id) at = k;
  for (size_t k = 1; k < L.size(); ++k) {
    const LessonDef* l = L[(at + k) % L.size()];
    if (progress(l->id) < (int)l->steps.size()) return l;
  }
  return nullptr;
}
void notePeak(double dbfs) { if (gRun && gRun->les) gRun->pk.push_back({gRun->now(), dbfs}); }

int progress(const std::string& id) {
  const LessonDef* les = find(id);
  if (!gRun || !les) return 0;
  const frame::Json all = frame::Json::parse(gRun->app.frame().prefs.text("lessons.progress"));
  const frame::Json* j = all.find(les->id);
  if (!j) return 0;
  if (j->str() == "done") return (int)les->steps.size();
  return std::min((int)les->steps.size(), (int)j->num(0));
}
int doneCount() { int n = 0; for (auto& l : all()) if (progress(l.id) == (int)l.steps.size()) ++n; return n; }

Runner* install(AppCore& app) {
  if (gRun) return gRun;
  gRun = new Runner(app);  // lives with the app (one per process; tests make one app)
  frame::AppFrame& F = app.frame();
  F.prefs.define("lessons.progress", frame::Json("{}"));
  frame::Registry& R = F.cmds;
  auto C = [&](const std::string& id, const std::string& title, const std::string& kw, std::function<void()> run) {
    if (R.find(id)) return;
    frame::CommandDef d;
    d.id = id;
    d.title = title;
    d.group = "Help";
    d.keywords = kw;
    d.run = std::move(run);
    R.add(std::move(d));
  };
  AppCore* ap = &app;
  C("help.lessons", "Tutorials…", "learn lesson tutorial course", [ap] { openList(*ap); });
  C("help.tour", "Look around", "tour tutorial start help welcome guided", [] { start("lm.lookAround"); });
  C("help.menu", "Help menu", "question mark search help", [ap] { openHelpMenu(*ap); });
  for (auto& l : all()) {
    std::string id = l.id;
    C(id, std::string("Tutorial: ") + l.title, std::string("learn lesson ") + l.goal, [id] { start(id); });
  }
  if (ui::ArrangeScreen* A = app.arrangement()) {
    A->onHelp = [ap] { openHelpMenu(*ap); };
    auto old = A->onMeters;
    A->onMeters = [old](double beat, bool pl, const std::vector<std::pair<std::string, song::Meter>>* m) {
      if (old) old(beat, pl, m);
      if (!m) return;
      for (auto& [id, v] : *m)
        if (id == "@master") notePeak(20 * std::log10(std::max(1e-6, (double)std::max(v.l, v.r))));
    };
  }
  return gRun;
}

}  // namespace fn::lessons
