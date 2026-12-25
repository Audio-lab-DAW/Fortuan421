// Fortuan Native: new songs (templates.h).
#include "core/templates.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <set>

#include "clips/clips.h"
#include "core/app_core.h"
#include "devices/catalog.h"
#include "devices/song_link.h"
#include "edits.h"
#include "files/audio.h"

namespace fn::tpl {
namespace fs = std::filesystem;
using fm::Value;
const char* const kMine = "my:";

namespace {
constexpr const char *kRed = "#ff6b6b", *kOrange = "#ff9a3c", *kYellow = "#f5c84c", *kGreen = "#3ecf8e", *kBlue = "#4c8dff",
                     *kSky = "#4cc9f0", *kPink = "#ff7ac8";

fs::path u8(const std::string& s) { return fs::u8path(s); }
std::string str(const fs::path& p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); }
Value N(double v) { return Value::num(v); }
Value S(const std::string& s) { return Value::str(s); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }

struct Fx { const char* type; std::vector<std::pair<const char*, double>> p; bool on = true; };

Value makeFx(const Fx& f) {
  const dev::DeviceDef* d = dev::Catalog::get().fx(f.type);
  if (!d) return Value();
  Value v = dev::newFx(*d, "fx" + fm::edits::newId());
  Value p = v.get("p");
  for (auto& [k, x] : f.p) {
    if (std::string(k) == "lowcutBand") {  // the Pro EQ's first band as a low cut at x Hz
      Value B = p.get("bands");
      std::vector<Value> b;
      for (size_t i = 0; i < B.size(); ++i) b.push_back(i ? B.at(i) : with(with(with(B.at(i), "t", S("highpass")), "f", N(x)), "on", Value::boolean(true)));
      p = with(p, "bands", fm::makeArr(std::move(b)));
    } else {
      p = with(p, k, N(x));
    }
  }
  v = with(v, "p", p);
  return f.on ? v : with(v, "on", Value::boolean(false));
}
Value fxList(const std::vector<Fx>& l) {
  std::vector<Value> v;
  for (auto& f : l) if (Value x = makeFx(f); x.isObj()) v.push_back(x);
  return fm::makeArr(std::move(v));
}

Value track(const char* kind, const std::string& name, const char* color, const std::string& inst = "") {
  fm::ObjBuilder t;
  t.set(fm::key("id"), S("t" + fm::edits::newId()));
  t.set(fm::key("kind"), S(kind));
  t.set(fm::key("name"), S(name));
  t.set(fm::key("color"), S(color));
  t.set(fm::key("vol"), N(.8));
  t.set(fm::key("pan"), N(0));
  t.set(fm::key("mute"), Value::boolean(false));
  t.set(fm::key("solo"), Value::boolean(false));
  if (!inst.empty())
    if (const dev::DeviceDef* d = dev::Catalog::get().inst(inst)) t.set(fm::key("inst"), dev::newInst(*d));
  t.set(fm::key("fx"), fm::makeArr({}));
  t.set(fm::key("clips"), fm::makeArr({}));
  return t.build();
}

Value withNotes(const Value& t, double start, int bars, const std::vector<ai::GNote>& notes) {
  std::vector<Value> ns;
  const double len = bars * 4;
  for (auto& n : notes) {
    if (n.s >= len - 1e-6) continue;  // swing can push the last step over the end
    fm::ObjBuilder b;
    b.set(fm::key("p"), N(n.p));
    b.set(fm::key("s"), N(std::round(n.s * 1e4) / 1e4));
    b.set(fm::key("l"), N(std::round(std::min(n.l, len - n.s) * 1e4) / 1e4));
    b.set(fm::key("v"), N(std::round(n.v * 1e3) / 1e3));
    ns.push_back(b.build());
  }
  fm::ObjBuilder c;
  c.set(fm::key("id"), S(fm::edits::newId()));
  c.set(fm::key("name"), t.get("name"));
  c.set(fm::key("start"), N(start));
  c.set(fm::key("len"), N(len));
  c.set(fm::key("off"), N(0));
  c.set(fm::key("notes"), fm::makeArr(std::move(ns)));
  return with(t, "clips", fm::makeArr({c.build()}));
}

Value loopRange(double a, double b) {
  fm::ObjBuilder r;
  r.set(fm::key("a"), N(a));
  r.set(fm::key("b"), N(b));
  return r.build();
}

struct Layout {
  std::vector<Value> tracks, rets;
  std::string grp;  // the open group's id
  void ret(const char* name, const char* color, const Fx& fx) {
    rets.push_back(with(track("return", name, color), "fx", fxList({fx})));
  }
  void group(const char* name, const char* color, const std::vector<Fx>& fx = {}) {
    Value g = with(track("group", name, color), "vol", N(1));
    if (!fx.empty()) g = with(g, "fx", fxList(fx));
    grp = std::string(g.get("id").str());
    tracks.push_back(g);
  }
  void end() { grp.clear(); }
  Value& add(Value t, const std::vector<std::pair<int, double>>& sends = {}, const std::vector<Fx>& fx = {}) {
    if (!grp.empty()) t = with(t, "grp", S(grp));
    if (!fx.empty()) t = with(t, "fx", fxList(fx));
    if (!sends.empty()) {
      Value s = fm::emptyObj();
      for (auto& [r, lv] : sends) s = fm::objWith(s, fm::key(std::string(rets[r].get("id").str()).c_str()), N(lv));
      t = with(t, "sends", s);
    }
    tracks.push_back(std::move(t));
    return tracks.back();
  }
  Value& audio(const char* name, const char* color, const std::vector<std::pair<int, double>>& sends = {}, const std::vector<Fx>& fx = {}) {
    return add(track("audio", name, color), sends, fx);
  }
  Value& inst(const char* name, const char* color, const char* type, const std::vector<std::pair<int, double>>& sends = {}) {
    return add(track("inst", name, color, type), sends);
  }
};
}  // namespace

std::string genreFor(double bpm) {
  static const std::pair<double, const char*> t[] = {{96, "Lo-fi hip-hop"}, {112, "Afrobeats"}, {120, "Pop"}, {130, "House"}, {138, "Techno"},
                                                     {144, "Psytrance"}, {150, "Trap"}, {165, "Hardcore / hardstyle"}};
  for (auto& [to, g] : t) if (bpm < to) return g;
  return "Drum & bass";
}

Value builtin(const std::string& key, double bpm) {
  Layout L;
  Value song = fm::emptyObj();
  song = with(song, "bpm", N(std::round(bpm)));
  const Fx rev{"reverb", {{"decay", 2.2}, {"mix", 100}}},
           dly{"delay", {{"time", 30 / std::max(20.0, bpm)}, {"feedback", 35}, {"mix", 100}, {"lowcut", 250}, {"highcut", 6000}}},
           glue{"comp", {{"threshold", -12}, {"ratio", 2}, {"attack", 30}, {"release", 200}, {"makeup", 0}}, false},
           safe{"limit", {{"gain", 0}, {"ceil", -1}, {"rel", 150}, {"look", 3}}};
  if (key == "beat") {
    L.ret("Reverb", "#7fd0ff", rev);
    L.ret("Delay", "#c39bff", dly);
    L.group("Drums", kRed);
    L.inst("Drum kit", kRed, "drums");
    L.audio("Drum loops", kRed);
    L.audio("Percussion", kRed);
    L.end();
    L.inst("Bass", kOrange, "sub");
    L.group("Music", kGreen);
    L.inst("Chords", kGreen, "pad", {{0, .15}});
    L.inst("Lead", kGreen, "saw", {{0, .15}, {1, .12}});
    L.inst("Pluck", kGreen, "pluck", {{1, .12}});
    L.end();
    L.audio("Vocal chops", kBlue, {{0, .15}});
    L.audio("FX and risers", kPink, {{0, .2}});
    song = with(with(song, "loop", Value::boolean(true)), "loopRange", loopRange(0, 16));
  } else if (key == "band") {
    L.ret("Reverb", "#7fd0ff", rev);
    L.ret("Delay", "#c39bff", dly);
    L.group("Drums", kRed);
    for (const char* n : {"Kick", "Snare", "Toms", "Overheads", "Room"}) L.audio(n, kRed);
    L.end();
    L.audio("Bass", kOrange);
    L.group("Guitars", kYellow);
    for (const char* n : {"Guitar 1", "Guitar 2", "Acoustic"}) L.audio(n, kYellow);
    L.end();
    L.audio("Keys", kGreen);
    L.group("Vocals", kBlue);
    L.audio("Lead vocal", kBlue, {{0, .18}, {1, .1}});
    L.audio("Backing vocal 1", kBlue, {{0, .22}});
    L.audio("Backing vocal 2", kBlue, {{0, .22}});
    L.end();
  } else if (key == "song") {
    L.ret("Reverb", "#7fd0ff", rev);
    L.audio("Lead vocal", kBlue, {{0, .18}});
    L.audio("Harmony", kBlue, {{0, .22}});
    L.audio("Guitar", kYellow);
    L.inst("Piano", kGreen, "keys", {{0, .1}});
    L.inst("Drums", kRed, "drums");
    L.inst("Bass", kOrange, "bass");
    static const std::pair<const char*, int> form[] = {{"Intro", 4}, {"Verse 1", 8}, {"Pre-chorus", 4}, {"Chorus", 8}, {"Verse 2", 8},
                                                       {"Pre-chorus", 4}, {"Chorus", 8}, {"Bridge", 8}, {"Chorus", 8}, {"Outro", 4}};
    static const char* col[] = {kSky, kGreen, kYellow, kOrange, "#b583ff", kPink};
    std::vector<Value> sec;
    double at = 0;
    for (auto& [name, bars] : form) {
      Value s = fm::emptyObj();
      s = with(with(with(with(with(s, "id", S(fm::edits::newId())), "name", S(name)), "start", N(at)), "len", N(bars * 4)), "color", S(col[sec.size() % 6]));
      sec.push_back(s);
      at += bars * 4;
    }
    song = with(song, "sections", fm::makeArr(std::move(sec)));
  } else if (key == "voice") {
    const std::vector<Fx> chain = {{"eq", {{"lowcutBand", 80}}}, {"comp", {{"threshold", -20}, {"ratio", 3}, {"attack", 8}, {"release", 150}, {"makeup", 3}}}};
    L.group("Voices", kBlue);
    L.audio("Host", kBlue, {}, chain);
    L.audio("Guest 1", kSky, {}, chain);
    L.audio("Guest 2", kSky, {}, chain);
    L.end();
    L.audio("Music", kGreen);
    L.audio("Sound effects", kPink);
    song = with(song, "mfx", fxList({safe}));
  } else if (key == "mix") {
    L.ret("Short reverb", "#7fd0ff", {"reverb", {{"decay", .9}, {"predelay", 10}, {"mix", 100}}});
    L.ret("Long reverb", "#c39bff", {"reverb", {{"decay", 3.2}, {"predelay", 30}, {"mix", 100}}});
    L.ret("Delay", "#ffb36b", dly);
    L.group("Drum bus", kRed, {glue});
    L.audio("Drums 1", kRed);
    L.audio("Drums 2", kRed);
    L.group("Bass bus", kOrange, {glue});
    L.audio("Bass", kOrange);
    L.group("Music bus", kGreen, {glue});
    for (const char* n : {"Music 1", "Music 2", "Music 3"}) L.audio(n, kGreen);
    L.group("Vocal bus", kBlue, {glue});
    L.audio("Lead vocal", kBlue, {{0, .15}, {2, .08}});
    L.audio("Backing vocals", kBlue, {{1, .2}});
    L.end();
    song = with(song, "mfx", fxList({{"eq", {}}, {"comp", {{"threshold", -10}, {"ratio", 1.5}, {"attack", 30}, {"release", 250}, {"makeup", 0}}, false}, safe}));
  } else {
    L.inst("Instrument", kSky, "keys");
    L.audio("Audio", "#f72585");
  }
  for (Value& r : L.rets) L.tracks.push_back(r);
  return with(song, "tracks", fm::makeArr(std::move(L.tracks)));
}

namespace {
void eachText(const Value& v, const std::function<void(const std::string&)>& f) {
  if (v.isStr()) f(std::string(v.str()));
  else if (v.isArr()) for (size_t i = 0; i < v.size(); ++i) eachText(v.at(i), f);
  else if (const fm::ObjRep* o = v.obj()) for (uint32_t i = 0; i < o->size(); ++i) eachText(o->valAt(i), f);
}
}  // namespace

bool copySounds(const song::Song& from, song::Song& to, const Value& v, std::string& err) {
  std::set<std::string> ids;
  eachText(v, [&](const std::string& s) { if (!s.empty() && !from.wavPath(s).empty() && to.wavPath(s).empty()) ids.insert(s); });
  for (auto& id : ids) {
    files::Pcm p;
    if (!files::readAudio(from.wavPath(id), p, err) || to.addAudioAs(id, p.L, p.R, p.sr, err).empty()) return false;
  }
  return true;
}

Value empty(double bpm, int audio, int inst, const std::function<std::string(int)>& colour) {
  std::vector<Value> t;
  for (int i = 0; i < audio; ++i) t.push_back(track("audio", "Audio " + std::to_string(i + 1), colour((int)t.size()).c_str()));
  for (int i = 0; i < inst; ++i) t.push_back(track("inst", inst > 1 ? "Instrument " + std::to_string(i + 1) : "Instrument", colour((int)t.size()).c_str(), "saw"));
  return with(with(fm::emptyObj(), "bpm", N(std::round(bpm))), "tracks", fm::makeArr(std::move(t)));
}

namespace {
std::string safeName(std::string s) {
  while (!s.empty() && (s.back() == ' ' || s.back() == '.')) s.pop_back();
  while (!s.empty() && s.front() == ' ') s.erase(s.begin());
  for (char& c : s) if (std::string("/\\:*?\"<>|").find(c) != std::string::npos || (unsigned char)c < 32) c = '-';
  return s;
}
fs::path folder(AppCore& app) { return u8(app.host().settingsDir()) / "templates"; }

std::vector<frame::Template> mine(AppCore& app) {
  std::vector<frame::Template> v;
  std::error_code ec;
  for (auto& e : fs::directory_iterator(folder(app), ec))
    if (e.path().extension() == ".421") v.push_back({kMine + str(e.path().filename()), str(e.path().stem()), "Your template", 0});
  std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.name < b.name; });
  return v;
}

// Settings > Project > New songs lists them all
void offer(AppCore& app) {
  std::vector<std::string> o = {"|Empty song"};
  for (auto& t : frame::builtinTemplates()) o.push_back(t.key + "|" + t.name);
  for (auto& t : mine(app)) o.push_back(t.key + "|" + t.name);
  frame::settingChoices()["project.newTemplate"] = std::move(o);
}

void save(AppCore& app, const std::string& typed, bool clips) {
  song::Song* s = app.arrangement()->song();
  const std::string name = safeName(typed);
  if (!s || name.empty()) return;
  auto write = [&app, name, clips] {
    song::Song* s = app.arrangement()->song();
    if (!s) return;
    song::Song setup;
    if (!clips) {  // the web app's "Tracks, devices and mixer": no clips, automation, sections or loop
      Value v = s->value(), T = v.get("tracks");
      std::vector<Value> out;
      for (size_t i = 0; i < T.size(); ++i) out.push_back(fm::objWithout(with(with(T.at(i), "clips", fm::makeArr({})), "lanes", fm::makeArr({})), fm::key("tv")));
      v = with(with(v, "tracks", fm::makeArr(std::move(out))), "sections", fm::makeArr({}));
      for (const char* k : {"pauto", "pautoL", "loopRange", "ses", "arch"}) v = fm::objWithout(v, fm::key(k));
      if (!setup.openValue(s->withPlugStates(v), name)) return;
    }
    std::error_code ec;
    fs::create_directories(folder(app), ec);
    std::string err;
    const std::string tmp = str(folder(app) / "sounds");
    struct Clean { std::string d; ~Clean() { std::error_code e; fs::remove_all(u8(d), e); } } clean{tmp};
    if (!clips && (setup.writeAudio(tmp, err), !copySounds(*s, setup, setup.value(), err))) { app.ui().notify("The template could not be saved: " + err, 3); return; }
    if (!(clips ? s : &setup)->saveCopy(str(folder(app) / u8(name + ".421")), err, false)) { app.ui().notify("The template could not be saved: " + err, 3); return; }
    offer(app);
    app.ui().notify("Saved the template “" + name + "”. It is in New project and on the Start screen; right-click it there to use it for every new song", 1);
  };
  std::error_code ec;
  if (!fs::exists(folder(app) / u8(name + ".421"), ec)) { write(); return; }
  ui::openDialog(app.ui(), "Replace the template “" + name + "”?", "You have one with this name already.", {"Cancel", "Replace"},
                 [write](int i) { if (i == 1) write(); });
}
}  // namespace

std::string startLoop(AppCore& app, LoopOpts o) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* Sg = A ? A->song() : nullptr;
  if (!Sg) return "Open a song first";
  const song::SigMap::Pos bar = Sg->sigs.pos(std::max(0.0, A->cursor()) + 1e-6);  // the real bar, also after time signature changes
  const double at = bar.start;
  if (o.genre.empty()) o.genre = genreFor(Sg->tempo.bpmAt(at));
  const ai::Genre* g = ai::genre(o.genre);
  if (!g) g = &ai::genres()[0];
  o.bars = std::clamp(o.bars, 1, 32);
  const auto prog = ai::progression(*g, o.key, o.bars);
  std::vector<Value> add = {withNotes(track("inst", "Drums", kRed, "drums"), at, o.bars, ai::genKit(*g, o.bars, o.seed)),
                            withNotes(track("inst", "Bass", kOrange, "sub"), at, o.bars, ai::genBass(prog, g->bass, o.bars, o.seed)),
                            withNotes(track("inst", "Chords", kGreen, "pad"), at, o.bars, ai::genChords(prog))};
  fm::Tx tx = Sg->store().begin("Start me a loop");
  Value T = tx.root().get("tracks");
  std::vector<Value> out;
  size_t ins = T.size();  // before the returns at the end
  while (ins > 0 && T.at(ins - 1).get("kind").isStr() && T.at(ins - 1).get("kind").str() == "return") --ins;
  for (size_t i = 0; i < T.size(); ++i) {
    if (i == ins) out.insert(out.end(), add.begin(), add.end());
    out.push_back(T.at(i));
  }
  if (ins == T.size()) out.insert(out.end(), add.begin(), add.end());
  tx.set({fm::Seg::key(fm::key("tracks"))}, fm::makeArr(std::move(out)));
  tx.set({fm::Seg::key(fm::key("loop"))}, Value::boolean(true));
  tx.set({fm::Seg::key(fm::key("loopRange"))}, loopRange(at, at + o.bars * 4));
  if (!tx.commit()) return "The loop could not be written";
  A->edited(true);
  A->selectTrack((int)ins);
  return g->name + " loop in " + o.key.name() + ": drums, bass and chords, " + std::to_string(o.bars) + (bar.len == 4 ? " bars" : " bars of four beats") + " from bar " +
         std::to_string(bar.bar + 1) + ". Undo takes it all back";
}

void install(AppCore& app) {
  frame::AppFrame& F = app.frame();
  AppCore* ap = &app;
  F.myTemplates = [ap] { return mine(*ap); };
  offer(app);
  F.removeTemplate = [ap](const std::string& key) {
    if (key.rfind(kMine, 0) != 0) return;
    const std::string file = key.substr(3);
    ui::openDialog(ap->ui(), "Delete the template “" + str(u8(file).stem()) + "”?", "Songs you made from it stay as they are.", {"Cancel", "Delete"}, [ap, file, key](int i) {
      if (i != 1) return;
      std::error_code ec;
      fs::remove(folder(*ap) / u8(file), ec);
      offer(*ap);
      if (ap->frame().prefs.text("project.newTemplate") == key) ap->frame().prefs.set("project.newTemplate", frame::Json(std::string()));
    });
  };
  auto C = [&](const char* id, const char* title, const char* group, const char* kw, std::function<void()> run) {
    frame::CommandDef d;
    d.id = id; d.title = title; d.group = group; d.keywords = kw; d.run = std::move(run);
    F.cmds.add(std::move(d));
  };
  C("project.saveTemplate", "Save as template…", "File", "template own new song start default", [ap] {
    song::Song* s = ap->arrangement()->song();
    if (!s || s->empty()) { ap->ui().notify("Open a song first", 0); return; }
    ui::askText(ap->ui(), "Save this song as a template", s->path.empty() ? "My template" : s->name, [ap](const std::string& n) {
      if (n.empty()) return;
      ui::openDialog(ap->ui(), "What goes into the template?", "Most templates keep the tracks, instruments, effects, routing and mixer, and start without clips.",
                     {"Cancel", "Everything, with clips", "Tracks, devices and mixer"}, [ap, n](int i) { if (i > 0) save(*ap, n, i == 1); });
    });
  });
  C("project.newDefault", "New song", "File", "new empty default template", [ap] { ap->newDefault(); });
  C("project.startLoop", "Start me a loop", "Edit", "loop beat drums bass chords idea generate start", [ap] {
    LoopOpts o;
    static uint32_t seed = 0;
    o.seed = ++seed;  // again = another one
    if (song::Song* s = ap->arrangement()->song()) {
      std::vector<ai::GNote> all;
      for (auto& t : s->tracks) for (auto& c : t.clips) for (auto& n : c.notes) all.push_back({n.s, n.l, n.p, n.v});
      if (all.size() >= 8) o.key = ai::matchKey(all);
    }
    ap->ui().notify(startLoop(*ap, o), 1);
  });
}

}  // namespace fn::tpl
