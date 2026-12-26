// Fortuan Native (task NUI stage 15): headless checks of analysis and AI.
//   fortuan_native_ai_test --out DIR [--song F.421]
// Stems (STFT, HTDemucs and RoFormer chunking with stand-in models, Quick), archives, SHA-256, sample listening
// (similar, fits), Generate, Sing to notes, MIDI files, the assistant's conversation with a fake AI (Claude
// and OpenAI formats, tool calls, local answers), and screenshots of every screen. Optional, real model (not in CI):
//   FN_ORT_LIB=/path/libonnxruntime.so FN_STEM_MODEL=/path/htdemucs_fp16weights.onnx FN_STEM_WAV=song.wav
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>
#include <thread>

#include "ai/ai.h"
#include "ai/gen_maker.h"
#include "ai/studio.h"
#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/ui/live_sign.h"
#include "frame/axolotl.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "miniz/miniz.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::ai;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  if (!ok || std::getenv("FN_VERBOSE")) std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
std::string f1s(double v) { char b[32]; std::snprintf(b, sizeof b, "%.1f", v); return b; }
double ms(std::chrono::steady_clock::time_point t0) {
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

Audio tone(double hz, double secs, double amp = .5, double sr = 44100, double hz2 = 0) {
  Audio a;
  a.sr = sr;
  const size_t n = (size_t)(secs * sr);
  a.ch.assign(2, std::vector<float>(n));
  for (size_t i = 0; i < n; ++i) {
    double v = amp * std::sin(2 * kPi * hz * i / sr);
    if (hz2 > 0) v += amp * .5 * std::sin(2 * kPi * hz2 * i / sr);
    a.ch[0][i] = a.ch[1][i] = (float)v;
  }
  return a;
}
Audio noise(double secs, double amp, uint32_t seed, double sr = 44100) {
  Audio a;
  a.sr = sr;
  std::mt19937 r(seed);
  std::uniform_real_distribution<float> d(-1, 1);
  a.ch.assign(2, std::vector<float>((size_t)(secs * sr)));
  for (size_t i = 0; i < a.frames(); ++i) { a.ch[0][i] = (float)(amp * d(r)); a.ch[1][i] = (float)(amp * d(r)); }
  return a;
}
Audio drums(double bpm, int beats, double sr = 44100) {  // kick on every beat, noise hat on the off beats
  Audio a;
  a.sr = sr;
  const size_t spb = (size_t)(60 / bpm * sr);
  a.ch.assign(2, std::vector<float>(spb * beats, 0.f));
  std::mt19937 r(3);
  std::uniform_real_distribution<float> d(-1, 1);
  for (int b = 0; b < beats; ++b) {
    for (size_t i = 0; i < spb / 3; ++i) {
      const double t = (double)i / sr, v = .8 * std::exp(-t * 18) * std::sin(2 * kPi * (50 + 120 * std::exp(-t * 40)) * t);
      a.ch[0][b * spb + i] += (float)v;
      a.ch[1][b * spb + i] += (float)v;
    }
    for (size_t i = 0; i < spb / 8; ++i) {
      const double v = .3 * std::exp(-(double)i / sr * 60) * d(r);
      a.ch[0][b * spb + spb / 2 + i] += (float)v;
      a.ch[1][b * spb + spb / 2 + i] += (float)v;
    }
  }
  return a;
}
double maxDiff(const Audio& a, const Audio& b, size_t skip = 0) {
  double m = 0;
  for (size_t c = 0; c < a.ch.size(); ++c)
    for (size_t i = skip; i + skip < a.frames(); ++i) m = std::max(m, (double)std::fabs(a.ch[c][i] - b.ch[c][i]));
  return m;
}
Audio sumOf(const std::vector<Audio>& v, size_t n) {
  Audio s;
  s.sr = 44100;
  s.ch.assign(2, std::vector<float>(n, 0.f));
  for (auto& a : v) for (int c = 0; c < 2 && !a.ch.empty(); ++c) for (size_t i = 0; i < n; ++i) s.ch[c][i] += a.ch[c][i];
  return s;
}

struct FakeHttp : Http {
  std::vector<std::string> answers;  // bodies, in order
  std::vector<HttpRequest> seen;
  HttpResponse send(const HttpRequest& r) override {
    seen.push_back(r);
    HttpResponse res;
    if (answers.empty()) { res.status = 500; res.body = "{}"; return res; }
    res.status = 200;
    res.body = answers.front();
    answers.erase(answers.begin());
    return res;
  }
};

struct TestHost : Host {
  std::string dir, pick;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done(pick.empty() ? std::vector<std::string>{} : std::vector<std::string>{pick}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  std::string out;
  double now = 0;
  int W = 1280, H = 820;
  Rig(const std::string& dir, const std::string& o) : out(o) {
    fs::create_directories(dir);
    host.dir = dir;
    app = std::make_unique<AppCore>(host, 50, false);
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  }
  ui::Window& win() { return app->ui(); }
  void frame(double dt = 1 / 60.0) {
    now += dt;
    if (!app->needsFrame(now)) return;
    app->draw(surf->getCanvas(), W, H, 1, now);
  }
  void settle(double s = 0.5) { for (double t = 0; t < s; t += 1 / 60.0) frame(); }
  void waitJobs(double maxS = 60) {
    for (double t = 0; t < maxS && app->ai()->jobs.busy(); t += 0.02) {
      frame(0.02);
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    settle(0.3);
  }
  void shot(const std::string& name) {
    settle(0.3);
    auto t0 = std::chrono::steady_clock::now();
    app->draw(surf->getCanvas(), W, H, 1, now, true);
    std::printf("%s: full redraw %.2f ms (CPU raster)\n", name.c_str(), ms(t0));
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  }
  ui::View* find(ui::View* v, const std::string& t) {
    if (v->hidden()) return nullptr;
    if (v->describe() == t) return v;
    for (auto& k : v->children()) if (ui::View* f = find(k.get(), t)) return f;
    return nullptr;
  }
  void closeAll() { for (ui::View* l : win().layers()) win().closeLayer(l); settle(0.2); }
};

// a gzip'd tar with one member, made here (so the archive reader is tested without the network)
std::string makeTgz(const std::string& name, const std::string& body) {
  std::string tar(512, '\0');
  std::memcpy(&tar[0], name.data(), name.size());
  char sz[12];
  std::snprintf(sz, sizeof sz, "%011o", (unsigned)body.size());
  std::memcpy(&tar[124], sz, 11);
  tar[156] = '0';
  std::memcpy(&tar[257], "ustar", 5);
  std::memset(&tar[148], ' ', 8);
  unsigned sum = 0;
  for (int i = 0; i < 512; ++i) sum += (unsigned char)tar[i];
  std::snprintf(&tar[148], 8, "%06o", sum);
  tar += body;
  tar.append((512 - body.size() % 512) % 512, '\0');
  tar.append(1024, '\0');
  size_t clen = 0;
  void* c = tdefl_compress_mem_to_heap(tar.data(), tar.size(), &clen, TDEFL_DEFAULT_MAX_PROBES);
  std::string gz = std::string("\x1f\x8b\x08\0\0\0\0\0\0\x03", 10) + std::string((const char*)c, clen) + std::string(8, '\0');
  mz_free(c);
  return gz;
}
// ---- the production skills (ai/skills_*.cpp) on a made-up eight bar loop
std::vector<GNote> hits(std::initializer_list<double> at, int bars, int pitch, double len = .25) {
  std::vector<GNote> n;
  for (int b = 0; b < bars; ++b) for (double x : at) n.push_back({b * 4 + x, len, pitch, .8});
  return n;
}
Value loopSong(const Value& empty) {
  Edit e(empty);
  auto put = [&](const char* inst, const char* name, const std::vector<GNote>& n) {
    const int t = e.addInstrument(inst, name);
    e.addClip(t, 0, 32, name, n);
    return t;
  };
  put("drums", "Kick", hits({0, 1, 2, 3}, 8, 36));
  put("drums", "Snare", hits({1, 3}, 8, 38));
  put("drums", "Hats", hits({.5, 1.5, 2.5, 3.5}, 8, 42));
  put("bass", "Bass", hits({0, .75, 2, 2.5}, 8, 33, .5));
  std::vector<GNote> pad;
  for (int b = 0; b < 8; ++b) for (int p : (b % 2 ? std::vector<int>{53, 57, 60} : std::vector<int>{57, 60, 64})) pad.push_back({b * 4.0, 4, p, .7});
  put("pad", "Pads", pad);
  put("pluck", "Lead", hits({0, 1.5, 3}, 8, 76, .5));
  put("saw", "Vocal", hits({0, 2}, 8, 69, 1.5));
  e.addReturn("hall", "Reverb", {});
  return e.build();
}
bool overlaps(const Value& song) {
  const Edit e(song);
  for (auto& t : e.tracks) {
    std::vector<std::pair<double, double>> c;
    for (auto& x : listOf(t.get("clips"))) c.push_back({numOf(x.get("start")), numOf(x.get("start")) + numOf(x.get("len"))});
    std::sort(c.begin(), c.end());
    for (size_t i = 1; i < c.size(); ++i) if (c[i].first < c[i - 1].second - 1e-6) return true;
  }
  return false;
}
void skillsTest(const std::string& dir, const std::string& out) {
  Rig r(dir, out);
  AiServices* ai = r.app->ai();
  Assistant& a = ai->assistant;
  check(r.app->newSong("empty"), "a new song for the skills");
  r.settle();
  song::Song* s = r.app->arrangement()->song();
  s->restore(loopSong(s->store().root()), "Loop");
  r.app->arrangement()->edited(true);
  r.settle();
  const Value start = s->store().root();
  auto root = [&] { return s->store().root(); };
  auto text = [](const Value& v) { return fm::json::toText(v); };
  const std::string startText = text(start);
  auto ask = [&](const std::string& t) { a.send(t); r.waitJobs(60); return a.messages().empty() ? std::string() : a.messages().back().text; };
  auto reset = [&] { while (text(root()) != startText && r.app->arrangement()->undo()) {} a.clear(); };

  // tools: one owner each, a good schema
  std::set<std::string> names;
  bool unique = true, shaped = true;
  for (auto& k : ai->skills.list()) for (auto& t : k.tools) {
    unique = unique && names.insert(t.name).second;
    shaped = shaped && t.schema.get("type") == "object" && t.run && !t.description.empty() && t.name.size() <= 64;
  }
  check(unique && shaped && names.count("sidechain") && names.count("write_drums"), "every tool has one name and a schema (" + std::to_string(names.size()) + ")");

  // every sentence of the lists: answered here, one undo step, no clip over another, and undo brings the song back
  int lines = 0;
  for (auto& k : ai->skills.list())
    for (auto& m : k.menu) {
      if (m.section == "Check") continue;  // measures; tested above
      ++lines;
      if (k.id == "listen" || k.id == "checks" || k.id == "fixit") {  // these listen first (what they hear and do: listen_test); here a test tone
        const std::string was = text(root());
        const size_t before = s->store().undoSteps().size();
        r.app->arrangement()->selectTrack(0);
        const std::string said = ask(m.phrase);
        const size_t steps = s->store().undoSteps().size() - before;
        std::string why;
        if (said.find("Add an API key") != std::string::npos || said.find("no network") != std::string::npos) why += " not answered";
        if (a.waiting() || said.find("…") == said.size() - 3) why += " never finished";
        if (steps > 1) why += " " + std::to_string(steps) + " undo steps";
        if (steps) a.undoLast();
        if (text(root()) != was) why += " undo leaves something";
        check(why.empty(), "\"" + m.phrase + "\"" + why + " -> " + said.substr(0, 160));
        r.closeAll();
        reset();
        continue;
      }
      // transitions need a longer song than the loop, a B version needs a clip
      if (m.section == "Transitions") {
        Edit e(start);
        for (size_t t = 0; t < e.tracks.size(); ++t) if (e.kind((int)t) != "return")
          e.editClips((int)t, [](std::vector<Value>& c) {
            if (c.empty()) return;
            for (double at : {32.0, 64.0}) c.push_back(fm::objWith(fm::objWith(c[0], fm::key("start"), vNum(at)), fm::key("id"), vStr(textOf(c[0].get("id")) + std::to_string((int)at))));
          });
        s->restore(e.build(), "Longer");
      }
      const std::string was = text(root());
      r.app->arrangement()->selectTrack(0);
      if (m.section == "Variations") for (auto& t : s->tracks) if (t.name == "Lead") r.app->arrangement()->select({t.clips[0].id}, false);
      const size_t before = s->store().undoSteps().size();
      a.send(m.phrase);
      const std::string said = a.messages().back().text;
      const size_t steps = s->store().undoSteps().size() - before;
      const bool local = said.find("Add an API key") == std::string::npos && said.find("no network") == std::string::npos;
      const bool list = m.phrase.rfind("Ways", 0) == 0 || m.phrase.rfind("List", 0) == 0 || m.phrase.rfind("What", 0) == 0;
      std::string why;
      if (!local) why += " not answered";
      if (steps != (list ? 0u : 1u)) why += " " + std::to_string(steps) + " undo steps";
      if (overlaps(root())) why += " clips overlap";
      if (a.canUndo() != (steps == 1)) why += " undo button wrong";
      if (steps) { a.undoLast(); if (text(root()) != was) why += " undo leaves something"; }
      check(why.empty(), "\"" + m.phrase + "\"" + why + " -> " + said.substr(0, 160));
      if (std::getenv("FN_VERBOSE")) std::printf("  [%s / %s] %s\n    %s\n", m.tab.c_str(), m.section.c_str(), m.phrase.c_str(), said.c_str());
      reset();
    }
  check(lines > 70, "the lists hold " + std::to_string(lines) + " sentences");

  // questions never change the song
  for (const char* q : {"What is sidechaining?", "Should I sidechain the bass to the kick?", "How do I glue the drums?", "Why is my mix muddy?", "What is a B version?",
                        "How do I write house drums?", "When should I arrange my loop?", "What are transitions?"}) {
    ask(q);
    check(text(root()) == startText, std::string("a question changes nothing: ") + q);
    a.clear();
  }

  // versions: switching keeps what was changed by hand in between; keep and off
  ask("Sidechain the bass to the kick, 3 ways");
  VariantSet* vs = ai->studio->set();
  check(vs && vs->v.size() == 3 && vs->cur == 0, "three versions, A is on");
  const std::string withA = text(root());
  const size_t count = Edit(start).tracks.size();
  r.app->frame().cmds.run("help.assistant");
  r.shot("assistant-versions");
  auto* tab = static_cast<ui::Button*>(r.find(ai->assistantView, "Write"));
  const size_t layers = r.win().layers().size();
  if (tab) tab->onClick();
  check(tab && r.win().layers().size() == layers + 1 && r.find(ai->assistantView, "Teach me"), "a list opens from its button and the old buttons are still there");
  r.shot("assistant-list");
  if (r.win().layers().size() > layers) r.win().closeLayer(r.win().layers().back());
  s->setTrackNum(1, "vol", .5);
  ask("Switch to B");
  vs = ai->studio->set();
  check(vs && vs->cur == 1 && text(root()) != withA && std::fabs(s->tracks[1].vol - .5) < 1e-6, "B is on and the fader moved by hand stays");
  ask("Compare off");
  check(ai->studio->set() && ai->studio->set()->cur == -1 && s->tracks.size() == count, "off: the song without them");
  ask("Switch to C");
  ask("Keep C");
  check(!ai->studio->set() && text(root()) != startText, "kept: the set is gone, the change stays");
  s->setTrackNum(2, "vol", .4);
  check(!a.undoLast() && std::fabs(s->tracks[2].vol - .4) < 1e-6, "the undo button leaves a later change by hand alone");
  r.closeAll();
  reset();

  // drums, chords, melody, bass lock
  auto clipNotes = [&](const std::string& track) { size_t n = 0; for (auto& t : s->tracks) if (t.name == track) for (auto& c : t.clips) n += c.notes.size(); return n; };
  size_t all0 = 0, all1 = 0;
  for (auto& t : s->tracks) all0 += clipNotes(t.name);
  ask("Write techno drums");
  for (auto& t : s->tracks) all1 += clipNotes(t.name);
  check(all1 > all0 + 60, "techno drums: " + std::to_string(all1 - all0) + " notes");
  ask("Chords in A minor for 8 bars");
  ask("Melody over the chords");
  check(!overlaps(root()), "drums, chords and a melody one after the other: nothing is written over");
  const std::string one = text(root());
  ask("Another one");
  check(text(root()) != one, "another one: a new melody (" + a.messages().back().text.substr(0, 90) + ")");
  reset();
  ask("Lock the bass to the kick");
  check(ai->studio->set() && text(root()) != startText, "bass lock gives versions");
  reset();
  const double end0 = s->endBeat;
  ask("Arrange my loop");
  r.settle(1);
  check(s->endBeat > end0 * 4 && s->sections.size() > 3, "arranged: " + std::to_string((int)s->endBeat / 4) + " bars, " + std::to_string(s->sections.size()) + " sections");
  r.shot("assistant-arranged");
  // it saves and opens again as it was
  std::string err;
  const std::string file = out + "/arranged.421";
  const std::string saved = text(root());
  check(s->save(file, err) && r.app->openSong(file), "the arranged song saves and opens " + err);
  r.settle();
  check(r.app->arrangement()->song()->endBeat > end0 * 4, "and is as long as before");
}

// ---- the conversation with an AI: history only grows, steps join, a cut answer never runs half a tool
void talkTest() {
  Jobs jobs(1);
  FakeHttp http;
  MemoryKeyStore keys;
  Skills sk;
  int steps = 0, ran = 0;
  bool teach = false;
  Skill k;
  k.id = "t";
  k.local = [](const std::string& t) { return t == "local" ? std::string("done here") : std::string(); };
  k.sys = [&] { return teach ? std::string("Teach.") : std::string("Work."); };
  k.tools = {{"do_it", "x", Json::object(), [&](const Json&) { steps += 2; ++ran; return std::string("did"); }}};
  sk.add(k);
  Assistant a(&http, &keys, jobs, sk);
  a.undoSteps = [&] { return (size_t)steps; };
  a.joinSteps = [&](size_t since) { steps = (int)since + 1; };
  a.undo = [&] { --steps; return true; };
  check(a.setKey("sk-ant-0123456789012345678901234567890"), "a key for the test");
  auto body = [](const char* stop, const char* blocks) { return std::string("{\"stop_reason\":\"") + stop + "\",\"content\":" + blocks + ",\"usage\":{\"input_tokens\":10,\"output_tokens\":5}}"; };
  const std::string think = "{\"type\":\"thinking\",\"thinking\":\"\",\"signature\":\"sig/+=\"}";
  auto turn = [&](const std::string& t) { a.send(t); for (int i = 0; i < 400 && a.busy(); ++i) { jobs.pump(); std::this_thread::sleep_for(std::chrono::milliseconds(1)); } };
  http.answers = {body("tool_use", ("[" + think + ",{\"type\":\"tool_use\",\"id\":\"1\",\"name\":\"do_it\",\"input\":{}}]").c_str()),
                  body("tool_use", "[{\"type\":\"tool_use\",\"id\":\"2\",\"name\":\"do_it\",\"input\":{}}]"), body("end_turn", "[{\"type\":\"text\",\"text\":\"ok\"}]"),
                  body("end_turn", "[{\"type\":\"text\",\"text\":\"ok 2\"}]"), body("max_tokens", "[{\"type\":\"tool_use\",\"id\":\"3\",\"name\":\"do_it\",\"input\":{}}]"),
                  body("refusal", "[]"), body("end_turn", "[{\"type\":\"text\",\"text\":\"ok 3\"}]")};
  turn("go");
  check(ran == 2 && steps == 1 && a.canUndo(), "two rounds of tools are one undo step (" + std::to_string(steps) + ")");
  a.undoLast();
  check(steps == 0 && !a.canUndo(), "undone once");
  turn("local");
  teach = true;
  turn("next");
  const Json b1 = Json::parse(http.seen[2].body), b2 = Json::parse(http.seen[3].body);
  const Json *m1 = b1.find("messages"), *m2 = b2.find("messages");
  bool same = b1.get("system") == b2.get("system") && m2->a.size() > m1->a.size();
  for (size_t i = 0; same && i < m1->a.size(); ++i) same = m1->a[i].dump() == m2->a[i].dump();
  check(same && http.seen[3].body.find("sig/+=") != std::string::npos, "earlier turns, the thinking and the system text are sent again unchanged");
  const std::string last = m2->a.back().dump();
  check(last.find("done here") != std::string::npos && last.find("Teach.") != std::string::npos && last.find("took your last change back") != std::string::npos,
        "what happened in between goes with the new message");
  check(b1.getNum("max_tokens") >= 16000 && b1.get("model") == "claude-opus-5-6", "Opus 5.6 with room to think");
  turn("long");
  check(ran == 2 && a.messages().back().role == "error", "a cut-off answer runs nothing");
  turn("no");
  check(a.messages().back().text.find("declined") != std::string::npos, "a declined question says so");
  turn("again");
  const Json b3 = Json::parse(http.seen.back().body);
  bool alt = true;
  const auto& ms = b3.find("messages")->a;
  for (auto& m : ms) alt = alt && !m.find("content")->a.empty();
  check(alt && a.messages().back().text == "ok 3" && http.seen.back().body.find("\"no\"") == std::string::npos, "and the talk goes on without it");
}

}  // namespace

// ---------------------------------------------------------------- the Generate window (gen_maker, generate_window)
static void generateTests(const fs::path& root, const std::string& out) {
  using namespace gen;
  Target t;
  t.start = 8;
  t.off = 0;
  t.len = 16;
  t.key = {9, 2};
  const auto minorPc = MusicKey{9, true}.pcs();
  auto inKey = [&](const std::vector<GNote>& n) { return std::all_of(n.begin(), n.end(), [&](auto& x) { return std::find(minorPc.begin(), minorPc.end(), x.p % 12) != minorPc.end(); }); };
  // every genre with every instrument: notes inside the clip, no two of one pitch on top of each other
  int empty = 0, outside = 0, over = 0, all = 0;
  for (auto& g : genres())
    for (auto& r : roles()) {
      State s;
      s.genre = g.name;
      s.role = r.id;
      preset(s, t.key);
      const auto n = make(s, t);
      ++all;
      empty += n.empty();
      std::map<int, double> end;
      for (auto& x : n) {
        if (x.s < -1e-6 || x.s >= t.len || x.s + x.l > t.len + .02 || !(x.l > 0) || x.p < 0 || x.p > 127) ++outside;
        if (end.count(x.p) && end[x.p] > x.s + 1e-3) ++over;
        end[x.p] = std::max(end[x.p], x.s + x.l);
      }
    }
  check(all == 380 && !empty && !outside && !over, "every genre with every instrument makes clean notes (" + std::to_string(empty) + " empty, " + std::to_string(outside) + " outside, " + std::to_string(over) + " overlapping)");
  State s = fresh(t.key);
  s.role = "kick";
  preset(s, t.key);
  s.eu.hum = 0;
  auto k = make(s, t);
  check(k.size() == 16 && k[1].s == 1 && k[1].p == 36, "House kick: four on the floor");
  s.eu.steps = 7; s.eu.hits = 3; s.eu.tie = true;
  k = make(s, t);
  check(k.size() > 2 && std::fabs(k[0].s + k[0].l - k[1].s) < 1e-3, "Euclid: 3 of 7 held until the next hit");
  s.role = "lead";
  preset(s, t.key);
  const auto m1 = make(s, t), m2 = make(s, t);
  check(!m1.empty() && inKey(m1) && m1.size() == m2.size(), "melody stays in the key and is the same for the same settings");
  s.role = "pad";
  preset(s, t.key);
  s.ch.prog = "c:pop";
  s.ch.ext = "tri";
  const auto cl = laneFor(s, t, nullptr);
  check(cl.size() == 4 && cl[0].b == 8 && pr::chordName(cl[0].r, cl[0].q) == "C" && pr::chordName(cl[2].r, cl[2].q) == "Am", "Chords: I V vi IV on the song's lane at the clip's place");
  t.lane = cl;
  s.role = "sub";
  preset(s, t.key);
  bool roots = true;
  for (auto& n : make(s, t)) roots &= n.p % 12 == cl[(size_t)(n.s / 4)].r;
  check(roots, "the bass follows the song's chords");
  check(std::fabs(lenFrom(lenTo(3.5, .25), .25) - 3.5) < 1e-6 && lenText(lenFrom(1, .25), .25) == "4 bars" && lenText(.05, .25) == "5%", "note length: 5% of a step to 4 bars");
  // settings survive a round trip as text
  s.kit[2].hits = 9; s.ch.voi = "drop2"; s.eu.res = 1 / 6.0;
  check(toJson(fromJson(Json::parse(toJson(s).dump()), State())).dump() == toJson(s).dump(), "a preset reads back as it was saved");
  {  // steps set by hand, busy and loose
    State b = fresh(t.key);
    Eu& hat = b.kit[2];
    const auto even = pattern(hat);
    setStep(hat, 1, !even[1]);
    auto by = pattern(hat);
    check(hat.hand && by[1] != even[1] && hat.hits == (int)std::count(by.begin(), by.end(), true), "a step set by hand changes that step only");
    setTurn(hat, hat.rot + 1);
    const auto turned = pattern(hat);
    bool moved = true;
    for (size_t i = 0; i < 16; ++i) moved &= turned[(i + 1) % 16] == by[i];
    check(moved, "a turn moves the steps set by hand");
    setSteps(hat, 20);
    check(pattern(hat).size() == 20 && !pattern(hat)[19] && pattern(hat)[5] == turned[5], "more steps keep them");
    check(toJson(fromJson(Json::parse(toJson(b).dump()), State())).dump() == toJson(b).dump() && pattern(fromJson(Json::parse(toJson(b).dump()), State()).kit[2]) == pattern(hat), "a preset keeps steps set by hand");
    const auto mine = pattern(hat);
    const int kick = b.kit[0].hits, perc = b.kit[4].hits;
    setBusy(b, 1);
    check(pattern(hat) == mine && b.kit[0].hits == kick && b.kit[4].hits > perc, "busy adds percussion, the kick and the steps set by hand stay");
    const auto pc = pattern(b.kit[4]);
    int other = 0;
    for (uint32_t i = 2; i < 6; ++i) { vary(b, i * 7919u); other += pattern(b.kit[4]) != pc; }
    check(pattern(hat) == mine && b.kit[0].hits == kick && other > 1, "so they do in a new take");
    setHits(hat, 5);
    by = pattern(hat);
    check(!hat.hand && std::count(by.begin(), by.end(), true) == 5, "Hits spreads them evenly again");
    int off = 0;
    for (const char* id : {"kit", "sub", "lead", "pad"}) {
      State k2 = fresh(t.key);
      k2.role = id;
      preset(k2, t.key);
      setLoose(k2, .6);
      for (double x : {0., .5, 1.}) {
        setBusy(k2, x);
        if (std::fabs(busy(k2) - x) > .2 || std::fabs(loose(k2) - .6) > 1e-6) ++off;
        const auto n = make(k2, t);
        if (n.empty()) ++off;
        for (auto& g : n) off += g.s < -1e-9 || g.s + g.l > t.len + .02;
      }
    }
    check(!off, "busy and loose read back what was set and stay in the clip, for every kind (" + std::to_string(off) + ")");
  }
  // Match: two bars of A minor / F, then the key moves to E major
  std::vector<pr::Note> src;
  auto chord = [&](double b, std::vector<int> ps) { for (int p : ps) { pr::Note n; n.s = b; n.l = 4; n.p = p; src.push_back(n); } };
  for (int i = 0; i < 4; ++i) { chord(i * 16, {57, 60, 64}); chord(i * 16 + 4, {53, 57, 60}); chord(i * 16 + 8, {55, 59, 62}); chord(i * 16 + 12, {57, 60, 64}); }
  for (int i = 4; i < 8; ++i) { chord(i * 16, {52, 56, 59}); chord(i * 16 + 4, {57, 61, 64}); chord(i * 16 + 8, {59, 63, 66}); chord(i * 16 + 12, {52, 56, 59}); }
  const Heard h = hearNotes(src, 0, 0, 128);
  const Found f = find(h, 1, false);
  check(f.keys.size() == 32 && f.keys[2].minor && f.keys[2].r == 9 && !f.keys[28].minor && f.keys[28].r == 4, "Match hears the key change (" + keyText(f) + ")");
  check(f.chords.size() == 32 && pr::chordName(f.chords[1].r, f.chords[1].q) == "F" && pr::chordName(f.chords[30].r, f.chords[30].q) == "B", "Match hears a chord per bar");
  Audio a;
  a.sr = 44100;
  a.ch.assign(1, {});
  for (auto& c : std::vector<std::vector<int>>{{57, 60, 64}, {53, 57, 60}, {55, 59, 62}, {60, 64, 67}})
    for (size_t i = 0; i < 88200; ++i) {
      double v = 0;
      for (int p : c) for (int o = 1; o < 4; ++o) v += .1 / o * std::sin(2 * kPi * 440 * std::pow(2, (p - 69) / 12.0) * o * (double)i / 44100);
      a.ch[0].push_back((float)v);
    }
  const Found fa = find(hearAudio(a, 0, 16, [](double sec) { return sec * 2; }), 1, false);
  std::string names;
  for (auto& c : fa.chords) names += pr::chordName(c.r, c.q) + " ";
  check(names == "Am F G C ", "Match hears the chords of audio (" + names + ")");
  for (const char* mk : {"pad", "keys", "stab", "bass", "ctr"}) {
    s.tab = Match;
    s.ma.make = mk;
    Target q = t;
    q.start = 0;
    q.len = 16;
    q.lane.clear();
    Heard hh = hearNotes({src.begin(), src.begin() + 6}, 0, 0, 16);  // it rests in the second half
    const auto n = make(s, q, &hh);
    check(!n.empty() && inKey(n), std::string("Match makes a ") + mk + " in the key (" + std::to_string(n.size()) + " notes)");
  }
  // Change
  std::vector<pr::Note> cn(4);
  for (int i = 0; i < 4; ++i) { cn[(size_t)i].s = i; cn[(size_t)i].l = .5; cn[(size_t)i].p = 60 + i; }
  auto c2 = cn;
  for (auto& c : changes()) { auto x = cn; check(change(x, {}, c.id, 0, 4, .25, 60, t.key, 3) == 4, std::string("Change: ") + c.name); }
  change(c2, {1}, "up", 0, 4, .25, 60, t.key, 1);
  check(c2[1].p == 73 && c2[0].p == 60, "Change works on the selected notes only");

  // ---- the window, on a song
  Rig r((root / "gen-state").string(), out);
  AiServices* ai = r.app->ai();
  check(r.app->newSong("empty"), "a new song for Generate");
  song::Song* S = ai->bridge.song();
  if (!S) S = r.app->arrangement()->song();
  ai->bridge.addDevice(-2, "poly");
  S = ai->bridge.song();
  int tr = -1;
  for (int i = 0; i < (int)S->tracks.size(); ++i) if (S->tracks[(size_t)i].kind != "audio" && !S->tracks[(size_t)i].bus && !S->tracks[(size_t)i].group) tr = i;
  const std::string clip = S->addMidiClip(tr, 8, 8);
  pr::Note one;
  one.s = 1; one.p = 50;
  S->setClipNotes(clip, {one}, false);
  r.app->arrangement()->edited(true);
  r.settle();
  double from = -1;
  bool on = false;
  ai->bridge.openClip = [clip] { return clip; };
  ai->bridge.selectedNotes = [] { return std::vector<int>(); };
  ai->bridge.play = [&](double b) { from = b; on = true; };
  ai->bridge.stop = [&] { on = false; };
  ai->bridge.playing = [&] { return on; };
  ui::View* g = ai->openGenerate();
  r.settle();
  std::string item;  // menu entries take no focus
  std::function<ui::View*(ui::View*, const std::string&)> part = [&](ui::View* v, const std::string& w) -> ui::View* {
    if (v->hidden()) return nullptr;
    if (v->describe().rfind(w, 0) == 0 && (v->canFocus() || w == item)) return v;
    for (auto& c : v->children()) if (ui::View* x = part(c.get(), w)) return x;
    return nullptr;
  };
  auto press = [&](ui::View* in, const std::string& w) {
    ui::View* v = in ? part(in, w) : nullptr;
    if (!v) { check(false, "there is a button " + w); return; }
    const SkRect b = v->winRect();
    PointerEvent e{};
    e.x = b.centerX() * r.win().theme().zoom; e.y = b.centerY() * r.win().theme().zoom; e.clicks = 1;
    for (auto kind : {PointerEvent::Move, PointerEvent::Down, PointerEvent::Up}) { e.kind = kind; r.win().pointer(e); }
    r.settle(.2);
  };
  auto notes = [&] { return S->clipNotes(clip); };
  auto steps = [&] { return S->history().undoSteps().size(); };
  r.shot("generate-drums");
  const size_t s0 = steps();
  // live: a change is in the clip and heard without Play, all of it one undo step, until Apply or closing
  check(notes().size() == 1 && !on && steps() == s0, "opening the window changes nothing");
  std::function<ui::View*(ui::View*, const std::string&)> named = [&](ui::View* v, const std::string& w) -> ui::View* {  // also what takes no focus
    if (v->hidden()) return nullptr;
    if (v->describe() == w || (v->describe() == "Slider" && static_cast<ui::Slider*>(v)->name() == w)) return v;
    for (auto& c : v->children()) if (ui::View* x = named(c.get(), w)) return x;
    return nullptr;
  };
  auto clickAt = [&](ui::View* v, float fx, float fy, int clicks = 1) {
    if (!v) { check(false, "there is something to click"); return; }
    const SkRect b = v->winRect();
    PointerEvent e{};
    e.x = (b.left() + b.width() * fx) * r.win().theme().zoom; e.y = (b.top() + b.height() * fy) * r.win().theme().zoom; e.clicks = clicks;
    for (auto kind : {PointerEvent::Move, PointerEvent::Down, PointerEvent::Up}) { e.kind = kind; r.win().pointer(e); }
    r.settle(.2);
  };
  check(g->winRect().bottom() <= r.win().size().height() && g->winRect().width() > 990, "the window is wide and all of it is on the screen");
  clickAt(named(g, "Snare"), .5f, .5f);
  check(notes().size() == 1 && !on && named(g, "Snare length"), "looking at another drum changes nothing, and its own settings show");
  press(g, "New take");
  check(from == 8 && on && notes().size() > 20 && S->loopOn && S->loopA == 8 && S->loopB == 16, "a change goes into the clip at once and plays in its loop");
  check(steps() == s0 + 1, "it is one undo step");
  const auto before = notes();
  press(g, "New take");
  r.settle(.4);
  check(steps() == s0 + 1 && notes().size() && (notes().size() != before.size() || !std::equal(before.begin(), before.end(), notes().begin(), [](auto& x, auto& y) { return x.s == y.s && x.p == y.p; })), "the next change is heard too, still one undo step");
  r.shot("generate-playing");
  {  // a slider that is still held: the clip follows it
    std::function<ui::View*(ui::View*)> hits = [&](ui::View* w) -> ui::View* {
      if (w->hidden()) return nullptr;
      if (w->describe() == "Slider" && static_cast<ui::Slider*>(w)->name() == "Hits") return w;
      for (auto& k : w->children()) if (ui::View* f = hits(k.get())) return f;
      return nullptr;
    };
    ui::View* v = hits(g);
    check(v != nullptr, "there is a Hits slider");
    if (v) {
      const SkRect b = v->winRect();
      const float z = r.win().theme().zoom;
      const auto was = notes();
      PointerEvent e{};
      e.x = b.left() + 4; e.y = b.centerY(); e.x *= z; e.y *= z; e.clicks = 1;
      for (auto kind : {PointerEvent::Move, PointerEvent::Down}) { e.kind = kind; r.win().pointer(e); }
      e.kind = PointerEvent::Move;
      for (int i = 1; i <= 6; ++i) { e.x = (b.left() + 4 + b.width() * .12f * (float)i) * z; r.win().pointer(e); r.settle(.05); }
      check(notes().size() != was.size(), "the clip follows a slider while it is held");
      e.kind = PointerEvent::Up;
      r.win().pointer(e);
      r.settle(.2);
      check(steps() == s0 + 1, "the whole drag is in the same undo step");
    }
  }
  {  // takes: back and forth
    const auto now = notes();
    auto like = [](const std::vector<pr::Note>& a, const std::vector<pr::Note>& b) { return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](auto& x, auto& y) { return x.s == y.s && x.p == y.p && x.l == y.l; }); };
    check(r.find(g, "Take 3 of 3") != nullptr, "every new take is counted");
    press(g, "◀");
    r.settle(.2);
    check(r.find(g, "Take 2 of 3") && !like(notes(), now), "the take before is back in the clip");
    press(g, "▶");
    r.settle(.2);
    check(r.find(g, "Take 3 of 3") && like(notes(), now), "and the next one, as it was left");
    press(g, "Before");
    check(notes().size() == 1 && notes()[0].p == 50 && on, "Before: the clip as it was, while it plays on");
    r.shot("generate-before");
    press(g, "After");
    check(like(notes(), now) && steps() == s0 + 1, "After: the new notes again, still one undo step");
    clickAt(named(g, "Keep my notes"), .5f, .5f);
    check(notes().size() == now.size() + 1, "Keep my notes adds to the clip's own note");
    clickAt(named(g, "Keep my notes"), .5f, .5f);
    check(like(notes(), now), "and without it they are replaced");
    // a step by hand: the kick's second one
    auto kicks = [&] { std::vector<double> v; for (auto& n : notes()) if (n.p == 36) v.push_back(n.s); return v; };
    const size_t k0 = kicks().size();
    clickAt(named(g, "steps"), 1.5f / 16, .5f);
    check(kicks().size() == k0 + 2, "a click on a step sets it, in both bars");
    clickAt(named(g, "steps"), 1.5f / 16, .5f);
    check(kicks().size() == k0, "another click takes it away");
    // the pad: more to the right, looser at the top
    const size_t n0 = notes().size();
    clickAt(named(g, "Busy and loose"), .98f, .9f);
    const size_t n1 = notes().size();
    clickAt(named(g, "Busy and loose"), .02f, .9f);
    check(n1 > n0 && notes().size() < n0, "the pad: busy has more notes than calm (" + std::to_string(notes().size()) + ", " + std::to_string(n0) + ", " + std::to_string(n1) + ")");
    clickAt(named(g, "Busy and loose"), .5f, .05f);
    int late = 0;
    for (auto& n : notes()) late += std::fabs(n.s * 4 - std::round(n.s * 4)) > 1e-3;
    check(late > 5 && steps() == s0 + 1, "at the top the notes are off the grid (" + std::to_string(late) + ")");
    clickAt(named(g, "Busy and loose"), .5f, .5f, 2);
    press(g, "▸ More");
    check(named(g, "Turn") && g->winRect().bottom() <= r.win().size().height(), "More shows the rest, and the window stays on the screen");
    r.shot("generate-more");
    press(g, "▾ Less");
    check(!named(g, "Turn"), "Less hides it");
  }
  const auto kept = notes();
  press(g, "■ Stop");
  check(!on && notes().size() == kept.size() && steps() == s0 + 1, "Stop ends the sound, the notes stay");
  press(g, "New take");
  check(!on && steps() == s0 + 1, "after Stop a change is written but stays silent");
  press(g, "▶ Play");
  check(on, "Play plays it again");
  r.settle(.4);
  on = false;  // the song's own Stop
  r.settle(.6);
  check(part(g, "▶ Play") && notes().size() > 1, "the song's Stop leaves the notes");
  r.win().focus(g);
  auto shut = [&] {
    KeyEvent k{};
    k.key = fn::Key::Escape;
    g->key(k);
    r.settle(.3);
  };
  ui::View* menu = nullptr;
  auto open = [&](const std::string& b) { press(g, b); menu = r.win().topLayer() != g ? r.win().topLayer() : nullptr; return menu; };
  auto choose = [&](const std::string& w) { item = w; press(menu, w); item.clear(); };
  auto kind = [&](const std::string& w) { open("Make: "); choose(w); };
  auto reopen = [&] { g = ai->openGenerate(); r.settle(.3); };
  shut();
  check(!r.win().hasLayer(ai->generateView) && notes().size() == 1 && notes()[0].p == 50 && !S->loopOn && steps() == s0, "closing without Apply puts the clip and the loop back");
  reopen();
  press(g, "New take");
  S->setBpm(99);  // another edit meanwhile
  press(g, "New take");
  r.settle(.4);
  shut();
  check(!on && notes().size() == 1 && S->bpm == 99 && !S->loopOn, "an edit made meanwhile stays, the clip goes back");
  reopen();
  press(g, "New take");
  check(on && notes().size() > 1, "live again");
  r.win().closeLayer(g);  // closed from outside, not by its own button
  r.settle(.2);
  r.waitJobs(5);
  check(!on && notes().size() == 1 && notes()[0].p == 50, "closed by something else, the clip goes back and the sound ends as well");
  reopen();
  const size_t s1 = steps();
  kind("Chords");
  r.settle(.3);
  r.shot("generate-chords");
  check(on && notes().size() > 4 && S->chords().empty(), "another kind is heard at once; the song's chords wait for Apply");
  press(g, "Apply");
  check(!r.win().hasLayer(ai->generateView), "Apply closes the window");
  check(!on && notes().size() > 4 && !S->loopOn && steps() == s1 + 1 && !S->chords().empty() && S->chords()[0].b == 8, "Apply keeps the notes, gives the loop back and writes the song's chords, one undo step");
  check(ai->bridge.undo() && notes().size() == 1 && S->chords().empty(), "one undo takes all of it back");
  reopen();
  // Change is live as well
  kind("Edit");
  const size_t s2 = steps();
  press(g, "Octave up");
  check(notes().size() == 1 && notes()[0].p == 62 && on && steps() == s2 + 1, "a button of Change is in the clip and heard at once");
  press(g, "Octave up");
  check(notes()[0].p == 74 && steps() == s2 + 1, "the next one joins it");
  shut();
  check(notes()[0].p == 50 && steps() == s2 && !on, "closing takes both back");
  reopen();
  press(g, "Octave up");
  press(g, "Apply");
  check(notes()[0].p == 62 && steps() == s2 + 1 && !r.win().hasLayer(ai->generateView), "Apply keeps what Change did");
  ai->bridge.undo();
  reopen();
  kind("Chords");
  press(g, "New take");
  press(g, "Apply");
  check(notes().size() > 4 && !r.win().hasLayer(ai->generateView), "Apply without a change writes what the picture shows");
  const auto stored = notes();
  reopen();
  // Match, with audio
  S->setBpm(120);
  const std::string wav = S->addAudio(a.ch[0], {}, a.sr, names);
  int at = -1;
  const std::string ac = S->addAudioClip(-1, wav, 8, "Vocals", &at);
  r.app->arrangement()->edited(true);
  int asked = 0;
  ai->bridge.hearClip = [&](const std::string& id, std::function<void(Audio)> done) { asked += id == ac; done(a); };
  kind("Follow");
  if (part(g, "Listen to: Vocals")) check(true, "Match picks the clip that plays at the same time");
  else check(false, "Match picks the clip that plays at the same time");
  r.waitJobs();
  check(asked == 1 && (r.find(g, "Bars 3–6: C major") || r.find(g, "Bars 3–6: A minor")) && !ai->generated.empty(), "Match listens once and says the key");
  r.shot("generate-match");
  kind("Melody");
  r.shot("generate-melody");
  // own presets
  open("⋯");
  choose("Save as my preset");
  auto* nf = static_cast<ui::TextField*>(part(g, "Name of your preset"));
  if (nf) nf->setValue("My hook");
  press(g, "Save");
  check(nf && part(g, "Sound: My hook"), "own preset saved and shown");
  open("Sound: My hook");
  r.shot("generate-instruments");
  choose("Pluck");
  check(part(g, "Sound: Pluck") != nullptr, "an instrument replaces it");
  open("Sound: Pluck");
  choose("My hook");
  check(part(g, "Sound: My hook") != nullptr, "the own preset is in the menu and loads");
  kind("Bass");
  r.shot("generate-bass");
  kind("Edit");
  r.shot("generate-edit");
  const auto w0 = notes();
  press(g, "Octave up");
  check(notes().size() == w0.size() && notes()[0].p == w0[0].p + 12, "Change: Octave up writes into the clip");
  kind("Drums");
  press(g, "Cancel");
  check(!r.win().hasLayer(g) && notes().size() == stored.size() && notes()[0].p == stored[0].p && !on, "the Cancel button puts the clip back as well");
  g = ai->openGenerate();
  r.settle();
  check(g == ai->openGenerate() && part(g, "Style: House"), "Generate opens once and keeps its settings");
  r.closeAll();
}

int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IONBF, 0);  // a crash on CI still shows how far it got
  std::string out = "ai-out", songPath;
  for (int i = 1; i + 1 < argc; ++i) {
    if (!std::strcmp(argv[i], "--out")) out = argv[++i];
    else if (!std::strcmp(argv[i], "--song")) songPath = argv[++i];
  }
  fs::create_directories(out);
  const fs::path root = fs::absolute(out);
  std::atomic<bool> no{false};
  if (argc > 1 && !std::strcmp(argv[argc - 1], "--skills")) {  // only the assistant's skills (a few seconds)
    talkTest();
    skillsTest((root / "skills").string(), out);
    std::printf("%d checks, %d failed\n", gChecks, gFails);
    return gFails ? 1 : 0;
  }

  // ---- SHA-256 and archives
  check(sha256("abc", 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256 of 'abc'");
  {
    std::string got, err;
    const std::string body(70000, 'x');
    check(extractMember(makeTgz("pkg/lib/libonnxruntime.so", body), "pkg/lib/libonnxruntime.so", got, err) && got == body, "tar.gz member extracted");
    check(!extractMember(makeTgz("a/b", "1"), "a/c", got, err), "missing member reported: " + err);
    for (auto& p : {"linux-x64", "mac-arm64", "mac-x64", "win-x64"}) {
      ModelFile f = ModelStore::onnxRuntime(p);
      check(f.sha256.size() == 64 && !f.member.empty() && f.url.find("v1.22.0") != std::string::npos, std::string("ONNX Runtime pinned for ") + p);
    }
  }

  // ---- STFT round trip, stem pipelines with stand-in models
  {
    Stft S(2048, 441, 352800);
    Audio x = noise(352800 / 44100.0, .3, 5);
    std::vector<float> re((size_t)S.F * S.T), im(re.size()), y(352800);
    S.forward(x.ch[0].data(), re.data(), im.data());
    S.inverse(re.data(), im.data(), y.data());
    double e = 0;
    for (size_t i = 0; i < y.size(); ++i) e = std::max(e, (double)std::fabs(y[i] - x.ch[0][i]));
    check(e < 1e-4, "STFT -> iSTFT gives the input back (max error " + std::to_string(e) + ")");
  }
  check(stemModels().size() == 6 && stemModel("n4") && stemModel("kar") && stemModel("quick"), "six stem choices in the drop-down");
  {
    const StemModel& m = *stemModel("n4");
    Audio in = noise(20, .3, 7);
    // stand-in HTDemucs: each stem = mix / 4 (so the stems add up to the input)
    ModelRun run = [](const std::vector<std::pair<std::string, const Tensor*>>& x, std::vector<Tensor>& o, std::string&) {
      const Tensor& t = *x[0].second;
      const int64_t N = t.shape[2];
      Tensor s;
      s.shape = {1, 4, 2, N};
      s.data.resize((size_t)8 * N);
      for (int k = 0; k < 4; ++k) for (size_t i = 0; i < (size_t)(2 * N); ++i) s.data[(size_t)k * 2 * N + i] = t.data[i] * .25f;
      o = {s};
      return true;
    };
    std::vector<Audio> st;
    std::string err;
    const auto t0 = std::chrono::steady_clock::now();
    bool ok = StemSplitter::demucs(m, run, in, {}, st, nullptr, no, err, 44100 * 4);
    check(ok && st.size() == 4, "HTDemucs chunking runs (" + std::to_string((int)ms(t0)) + " ms)");
    check(ok && maxDiff(sumOf(st, in.frames()), in, 1) < 1e-4, "HTDemucs overlap-add: the stems add up to the input");
  }
  {
    // stand-in RoFormer with comp (vocals = half the spectrum): vocals + instrumental = input
    StemModel m = *stemModel("vox");
    m.L = 44100 * 2;
    Audio in = noise(9, .3, 9);
    ModelRun run = [](const std::vector<std::pair<std::string, const Tensor*>>& x, std::vector<Tensor>& o, std::string&) {
      Tensor r = *x[0].second, i = *x[1].second;
      for (auto& v : r.data) v *= .5f;
      for (auto& v : i.data) v *= .5f;
      o = {r, i};
      return true;
    };
    std::vector<Audio> st;
    std::string err;
    bool ok = StemSplitter::roformer(m, run, in, {}, st, nullptr, no, err);
    check(ok && st.size() == 2, "RoFormer chunking runs");
    check(ok && maxDiff(sumOf(st, in.frames()), in) < 2e-3, "RoFormer: vocals + instrumental = input");
    check(ok && maxDiff(st[0], [&] { Audio h = in; for (auto& c : h.ch) for (auto& v : c) v *= .5f; return h; }(), 4096) < 2e-3,
          "RoFormer: a half mask gives half the signal");
    // karaoke packing: a mask of 1 + 0i keeps everything in the lead
    StemModel k = *stemModel("kar");
    k.L = 44100 * 2;
    ModelRun kr = [](const std::vector<std::pair<std::string, const Tensor*>>& x, std::vector<Tensor>& o, std::string&) {
      const Tensor& t = *x[0].second;
      Tensor mk;
      mk.shape = {1, 1, t.shape[2] / 2, t.shape[1], 2};
      mk.data.assign(t.data.size(), 0.f);
      for (size_t q = 0; q < mk.data.size(); q += 2) mk.data[q] = 1;
      o = {mk};
      return true;
    };
    ok = StemSplitter::roformer(k, kr, in, {}, st, nullptr, no, err);
    check(ok && maxDiff(st[0], in, 4096) < 2e-3, "karaoke mask packing (lead = input with a unit mask)");
  }
  {
    Audio in = drums(120, 16);
    Audio t = tone(220, in.seconds(), .2);
    for (int c = 0; c < 2; ++c) for (size_t i = 0; i < in.frames(); ++i) in.ch[c][i] += t.ch[c][i];
    std::vector<Audio> st;
    const auto t0 = std::chrono::steady_clock::now();
    StemSplitter::quick(in, {}, st, no);
    const double q = ms(t0);
    check(st.size() == 4 && maxDiff(sumOf(st, in.frames()), in, 2048) < 0.02, "Quick split: the four parts add up to the input (" + std::to_string((int)q) + " ms for 8 s)");
    check(peakOf(st[0]) > peakOf(st[3]) * 0.5, "Quick split: the drums land in Drums");
  }

  // ---- AI voices (stage 15b) with stand-in graphs
  {
    // encoder: the mean of the first 256 spectrogram bins over the frames; converter: frame t's first noise value for
    // its 256 samples (the noise is fixed per song frame, so this shows the chunks join in the right place)
    ModelRun enc = [](const std::vector<std::pair<std::string, const Tensor*>>& in, std::vector<Tensor>& o, std::string&) {
      const Tensor& s = *in[0].second;
      Tensor t;
      t.shape = {1, 256};
      t.data.assign(256, 0.f);
      const int64_t n = s.shape[1];
      for (int64_t j = 0; j < n; ++j) for (int k = 0; k < 256; ++k) t.data[k] += s.data[j * VoiceAi::NB + k] / n;
      o = {t};
      return true;
    };
    int convCalls = 0;
    ModelRun conv = [&convCalls](const std::vector<std::pair<std::string, const Tensor*>>& in, std::vector<Tensor>& o, std::string& e) {
      ++convCalls;
      const Tensor* nz = nullptr;
      for (auto& [k, v] : in) if (k == "noise") nz = v;
      if (!nz || in.size() != 4) { e = "inputs"; return false; }
      const int64_t T = nz->shape[2];
      Tensor t;
      t.shape = {1, 1, T * 256};
      t.data.resize((size_t)T * 256);
      for (int64_t f = 0; f < T; ++f) for (int k = 0; k < 256; ++k) t.data[f * 256 + k] = nz->data[f];
      o = {t};
      return true;
    };
    int T = 0;
    std::vector<float> x(kVoiceSr, 0.f);
    (void)VoiceAi::spectrogram(x, T);
    check(T == 86, "voice spectrogram frames for 1 s (" + std::to_string(T) + ")");
    check(VoiceAi::noise(40, 3)[1] == VoiceAi::noise(39, 4)[2], "voice noise is fixed per song frame");
    VoiceAi va(*new ModelStore((root / "vstore").string(), nullptr), "linux-x64", (root / "vstate").string());
    auto vs = va.voices();
    check(vs.size() == 3 && vs[0].builtin && vs[0].se.size() == 256 && std::fabs(vs[0].se[0]) < 1, "three built-in voices with 256-number colours");
    check(!va.installed() && va.downloadMb() > 60, "voice model not here yet (" + f1s(va.downloadMb()) + " MB to download)");
    va.encRun = enc;
    va.convRun = conv;
    std::string err;
    Voice v;
    Audio ex = tone(180, 4, .4, 48000, 360);
    check(va.makeVoice("Ex", "test", ex, v, err) && !v.id.empty() && v.se.size() == 256, "voice made from a 4 s example " + err);
    Voice v2;
    check(!va.makeVoice("Short", "", tone(180, 1, .4), v2, err), "a 1 s example is refused: " + err);
    vs = va.voices();
    check(vs.size() == 4 && vs[3].id == v.id && std::fabs(vs[3].se[5] - v.se[5]) < 1e-5, "the made voice is saved and read back");
    Audio rec = tone(220, 9.3, .4, 44100), outA;
    convCalls = 0;
    check(va.sing(rec, vs[0], outA, nullptr, no, err) && outA.sr == 44100 && outA.frames() == rec.frames(), "sing: same rate and length as the recording " + err);
    check(convCalls == 3, "sing: 9.3 s converted in three 4 s chunks (" + std::to_string(convCalls) + ")");
    {
      std::vector<float> x22 = mono(resample(rec, kVoiceSr)), y;
      check(VoiceAi::convert(conv, x22, v.se, v.se, y, nullptr, no, err), "convert runs");
      int Tn = 0;
      (void)VoiceAi::spectrogram(x22, Tn);
      std::vector<float> nz = VoiceAi::noise(0, Tn);
      double worst = 0;
      for (size_t j = 0; j < std::min(y.size(), (size_t)Tn * 256); ++j) worst = std::max(worst, (double)std::fabs(y[j] - nz[j / 256]));
      check(worst < 1e-6, "convert: the chunks join without a seam");
    }
    check(va.removeVoice(v.id) && va.voices().size() == 3, "a made voice can be forgotten");
  }

  // ---- sample listening
  {
    fs::path sd = root / "samples";
    fs::create_directories(sd);
    std::string err;
    writeWav((sd / "pad A 1.wav").string(), tone(440, 2, .4, 44100, 660), err);
    writeWav((sd / "pad A 2.wav").string(), tone(440, 2.2, .35, 44100, 660), err);
    writeWav((sd / "noise hit.wav").string(), noise(.6, .5, 1), err);
    writeWav((sd / "drum loop 120bpm.wav").string(), drums(120, 8), err);
    writeWav((sd / "bass C.wav").string(), tone(65.4, 1.2, .6), err);
    SampleLibrary lib;
    lib.addFolder(sd.string());
    check(lib.samples().size() == 5 && lib.todo() == 5, "library finds the 5 WAV files");
    const auto t0 = std::chrono::steady_clock::now();
    lib.runIdle(100, no);
    check(lib.todo() == 0, "every sample listened to (" + std::to_string((int)ms(t0)) + " ms)");
    const Sample* pad1 = nullptr;
    const Sample* loop = nullptr;
    for (auto& s : lib.samples()) { if (s.name == "pad A 1") pad1 = &s; if (s.name == "drum loop 120bpm") loop = &s; }
    check(pad1 && pad1->a.fp.size() == 34 && !pad1->a.peaks.empty(), "fingerprint (34 numbers) and mini waveform");
    check(loop && loop->a.kind == "loop" && std::fabs(loop->a.bpm - 120) < .5, "the loop's tempo from its name");
    if (pad1) {
      auto sim = lib.similar(pad1->a, 10, pad1->path);
      check(!sim.empty() && sim[0].first->name == "pad A 2", "Find similar: the other pad comes first (" + (sim.empty() ? "" : sim[0].first->name) + ")");
    }
    SongKey sk = songKeyFromNotes({{57, 1}, {60, 1}, {64, 1}, {57, 1}, {59, 1}, {60, 2}, {62, 1}, {64, 2}, {65, 1}, {67, 1}, {69, 2}}, 120);
    check(sk.root >= 0, "song key from its notes: " + keyName(sk.root, sk.mode));
    if (loop) { Fit f = SampleLibrary::fits(loop->a, sk); check(f.tempo == 1, "Fits this song: the 120 BPM loop matches (" + f.why + ")"); }
    SampleLibrary back;
    back.load(lib.save());
    check(back.samples().size() == 5 && back.todo() == 0, "listening results saved and read back");
  }


  // ---- Generate
  {
    auto e = euclid(16, 4);
    check(e[0] && e[4] && e[8] && e[12] && std::count(e.begin(), e.end(), true) == 4, "Euclid 4 in 16 = four on the floor");
    check(genres().size() == 20 && genre("Psytrance") && genre("Dubstep"), "20 genres");
    auto kit = genKit(*genre("Techno"), 4);
    check(kit.size() > 60, "full kit, 4 bars of Techno (" + std::to_string(kit.size()) + " notes)");
    MusicKey k{9, true};
    auto prog = progression(*genre("House"), k, 4);
    check(chordName(prog[0]) == "Am7", "House in A minor starts on Am7 (" + chordName(prog[0]) + ")");
    auto ch = genChords(prog);
    int jump = 0;
    for (size_t i = 3; i < ch.size(); ++i) jump = std::max(jump, std::abs(ch[i].p - ch[i - 3].p));
    check(jump <= 12, "chords voice-led (largest move " + std::to_string(jump) + " semitones)");
    MelOpts mo;
    mo.key = k;
    mo.chords = prog;
    auto mel = genMelody(mo);
    const auto pcs = k.pcs();
    bool inScale = !mel.empty();
    for (auto& n : mel) inScale &= std::find(pcs.begin(), pcs.end(), n.p % 12) != pcs.end();
    check(inScale, "melody stays in A minor (" + std::to_string(mel.size()) + " notes)");
    std::vector<GNote> cmaj;
    for (int p : {60, 62, 64, 65, 67, 69, 71, 72, 64, 67, 60, 60}) cmaj.push_back({(double)cmaj.size(), 1, p, .8});
    MusicKey mk = matchKey(cmaj);
    check(mk.root == 0 && !mk.minor, "Match: C major scale -> " + mk.name());
    auto rev = transform(mel, "reverse", 0, k);
    check(rev.size() == mel.size(), "transform reverse keeps the notes");
    std::string err;
    check(writeMidiFile((root / "kit.mid").string(), kit, 128, err) && fs::file_size(root / "kit.mid") > 100, "MIDI file written");
    std::ifstream mf(root / "kit.mid", std::ios::binary);
    char hd[4];
    mf.read(hd, 4);
    check(!std::memcmp(hd, "MThd", 4), "MIDI file header");
  }

  generateTests(root, out);

  // ---- Sing to notes
  {
    Audio a;
    a.sr = 44100;
    a.ch.assign(1, {});
    for (int p : {60, 64, 67}) {
      const double hz = 440 * std::pow(2, (p - 69) / 12.0);
      for (size_t i = 0; i < 44100 / 2; ++i) a.ch[0].push_back((float)(.4 * std::sin(2 * kPi * hz * i / 44100) + .1 * std::sin(4 * kPi * hz * i / 44100)));
      for (size_t i = 0; i < 4410; ++i) a.ch[0].push_back(0);
    }
    auto n = singToNotes(a, 120);
    std::string ps;
    for (auto& x : n) ps += std::to_string(x.p) + " ";
    check(n.size() >= 3 && n[0].p == 60 && n[n.size() - 1].p == 67, "Sing to notes: C E G heard (" + ps + ")");
  }

  // ---- assistant with a fake AI
  {  // a job being picked up counts as busy: otherwise the pump stops and its result never arrives (a stuck Split, 22 Dec)
    Jobs jobs(2);
    int missed = 0;
    for (int i = 0; i < 40000; ++i) {
      bool done = false;
      jobs.run([&done](Jobs::Cancel) -> std::function<void()> { return [&done] { done = true; }; });
      while (!done) {
        const bool idle = !jobs.busy();
        jobs.pump();
        if (idle && !done) { ++missed; jobs.wait(); }
      }
    }
    check(missed == 0, "jobs: never idle while a result is still to come (" + std::to_string(missed) + " of 40000)");
  }
  {
    Jobs jobs(1);
    Skills sk;
    FakeHttp http;
    MemoryKeyStore keys;
    Assistant as(&http, &keys, jobs, sk);
    int ran = 0;
    Skill s;
    s.id = "t";
    s.tools.push_back({"get_song", "song", Json::object(), [&](const Json&) { ++ran; return std::string("{\"bpm\":128}"); }});
    s.chips = {"Check my mix"};
    s.local = [](const std::string& t) { return t == "Check my mix" ? std::string("local answer") : std::string(); };
    sk.add(s);
    check(!as.hasKey(), "no key at first");
    as.send("Check my mix");
    check(as.messages().size() == 2 && as.messages()[1].text == "local answer", "a skill answers locally without the AI");
    check(!as.setKey("nonsense"), "a wrong key shape is refused");
    check(as.setKey("sk-ant-api03-" + std::string(40, 'a')) && as.hasKey(), "key saved in the key store");
    http.answers = {
        R"({"content":[{"type":"tool_use","id":"tu1","name":"get_song","input":{}}],"stop_reason":"tool_use","usage":{"input_tokens":1000,"output_tokens":50}})",
        R"({"content":[{"type":"text","text":"It runs at 128 BPM."}],"stop_reason":"end_turn","usage":{"input_tokens":1200,"output_tokens":20}})"};
    as.send("How fast is it?");
    for (int i = 0; i < 500 && as.busy(); ++i) { jobs.pump(); std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
    jobs.wait();
    check(ran == 1, "the AI's tool call ran on our side");
    check(!as.messages().empty() && as.messages().back().text == "It runs at 128 BPM.", "the AI's answer after the tool");
    check(http.seen.size() == 2 && http.seen[0].url == "https://api.anthropic.com/v1/messages", "two Claude API requests");
    bool keyHdr = false;
    for (auto& h : http.seen[0].headers) keyHdr |= h.first == "x-api-key" && h.second.rfind("sk-ant-", 0) == 0;
    check(keyHdr, "the key goes only in the header");
    Json body2 = Json::parse(http.seen[1].body);
    check(body2.find("messages") && body2.find("messages")->a.size() == 3 && body2.find("tools"), "second request carries the tool result");
    check(as.monthUsd() > 0, "spend counted (" + std::to_string(as.monthUsd()) + " $)");
    // OpenAI-compatible (Ollama: no key)
    as.clear();
    as.settings.provider = "ollama";
    http.seen.clear();
    http.answers = {
        R"({"choices":[{"message":{"content":"","tool_calls":[{"id":"c1","type":"function","function":{"name":"get_song","arguments":"{}"}}]}}],"usage":{"prompt_tokens":10,"completion_tokens":5}})",
        R"({"choices":[{"message":{"content":"128 BPM."}}]})"};
    as.send("Tempo?");
    jobs.wait();
    for (int i = 0; i < 500 && as.busy(); ++i) { jobs.pump(); std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
    check(ran == 2 && !as.messages().empty() && as.messages().back().text == "128 BPM.", "OpenAI-compatible provider with function calls");
    check(!http.seen.empty() && http.seen[0].url == "http://127.0.0.1:11434/v1/chat/completions", "Ollama address");
    Json b2 = http.seen.size() > 1 ? Json::parse(http.seen[1].body) : Json();
    bool toolMsg = false;
    if (auto* m = b2.find("messages")) for (auto& x : m->a) toolMsg |= x.get("role") == "tool" && x.get("tool_call_id") == "c1";
    check(toolMsg, "tool result sent back as a 'tool' message");
    check(redact("key sk-ant-api03-abcdefghijklmnop here").find("abcdefgh") == std::string::npos, "keys are redacted from errors");
  }

  // ---- the app's screens
  {
    Rig r((root / "state").string(), out);
    AiServices* ai = r.app->ai();
    check(ai != nullptr, "AppCore made the AI services");
    for (const char* id : {"help.assistant", "note.generate", "note.sing", "audio.splitStems", "smp.panel", "inst.cortex.models", 
                           "audio.voiceAi", "fx.snps.add", "inst.cortex.add"})
      check(r.app->frame().cmds.find(id) != nullptr, std::string("command ") + id);
    if (!songPath.empty()) {
      check(r.app->openSong(songPath), "song opened for the screens");
      r.settle(1);
    }
    // assistant: greeting, a local answer, a key-less answer
    r.app->frame().cmds.run("help.assistant");
    r.settle();
    check(ai->assistantView && r.find(ai->assistantView, "Hi, I'm axolotl."), "assistant opens with the greeting");
    r.shot("assistant-welcome");
    // the axolotl turning behind the chat (Ilja, 24 Dec 2026)
    auto* axo = static_cast<frame::AxolotlCard*>(r.find(ai->assistantView, "axolotl behind the chat"));
    check(axo != nullptr, "assistant: the turning axolotl is behind the chat");
    if (!axo) return 1;
    const SkRect chat = ai->assistantView->winRect();
    auto spot = [&] {  // where it shows: the area its overlay may draw in, window points
      return axo->overlayArea().makeOffset(chat.left(), chat.top());
    };
    auto pixels = [&](const SkRect& in) {
      SkBitmap b;
      b.allocN32Pixels((int)in.width(), (int)in.height());
      r.surf->readPixels(b, (int)in.left(), (int)in.top());
      std::vector<SkColor> v;
      for (int y = 0; y < b.height(); ++y) for (int x = 0; x < b.width(); ++x) v.push_back(b.getColor(x, y));
      return v;
    };
    const SkRect home = spot();
    {
      ui::View* hi = r.find(ai->assistantView, "Hi, I'm axolotl.");
      check(hi && home.height() > 200 && home.top() > hi->winRect().bottom(), "assistant: it swims under the greeting");
      double clock = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count() + 1;  // on from the real one: it turned by that so far
      frame::axolotlHost().clock = [&] { return clock; };
      frame::axolotlTurn();
      for (int i = 0; i < 2; ++i) { clock += 0.05; r.app->timeUp(); r.settle(0.05); }
      check(axo->moves() && axo->waiting(), "assistant: it asks for its next picture");
      const float a0 = axo->turn();
      const auto before = pixels(home);
      const uint64_t drawn = r.win().stats().framesDrawn;
      const auto t0 = std::chrono::steady_clock::now();
      for (int i = 0; i < 20; ++i) { clock += 0.05; r.app->timeUp(); r.settle(0.02); }
      std::printf("     one step of the assistant's axolotl, the window's copy included: %.2f ms (CPU raster)\n", ms(t0) / 20);
      check(std::fabs(axo->turn() - a0 - 30) < 0.5, "assistant: a twelfth of a turn in a second");
      check(pixels(home) != before && r.win().stats().framesDrawn == drawn, "assistant: while it turns nothing under it is painted again");
      check(!r.app->needsFrame(r.now + 5), "assistant: the frame clock sleeps while it turns");
      frame::axolotlHost().clock = nullptr;
    }
    auto clipCount = [&] {
      size_t n = 0;
      if (song::Song* s = ai->bridge.song ? ai->bridge.song() : nullptr) for (auto& t : s->tracks) n += t.clips.size();
      return n;
    };
    const size_t clipsBefore = clipCount();
    ai->assistant.send("Write a techno beat");
    r.settle();
    if (!songPath.empty()) {
      check(clipCount() == clipsBefore + 1, "the beat is written into a new clip of the song (" + ai->assistant.messages()[1].text + ")");
      check(ai->bridge.undo && ai->bridge.undo() && clipCount() == clipsBefore, "undo takes the written clip back");
      ai->assistant.send("Write a techno beat");
      r.settle();
      ai->assistant.clear();
      ai->assistant.send("Write a techno beat");
      r.settle();
    }
    check(!ai->generated.empty() && ai->assistant.messages().size() == 2, "assistant writes a beat locally (" + std::to_string(ai->generated.size()) + " notes)");
    ai->assistant.send("Check my mix");
    r.waitJobs(120);
    check(ai->assistant.messages().size() == 4, "assistant: Check my mix answers");
    std::printf("mix answer: %s\n", ai->assistant.messages()[3].text.c_str());
    r.settle(2);
    r.shot("assistant-chat");
    check(spot().top() > home.top() + 90 && spot().height() > 60 && spot().height() < home.height() * 0.7f, "assistant: once the chat talks the axolotl is out of the way, its head looks out from behind the buttons");
    if (ui::View* b = r.find(ai->assistantView, "Mix")) {  // a button in front of it hides it
      const SkRect at = b->winRect().makeInset(3, 3);
      const auto with = pixels(at);
      axo->alpha = 0;
      r.app->draw(r.surf->getCanvas(), r.W, r.H, 1, r.now, true);
      const bool same = pixels(at) == with;
      axo->alpha = 1;
      check(same, "assistant: it never shows over a button");
    }
    {
      ai->assistant.clear();
      r.frame();
      for (int i = 0; i < 20; ++i) r.frame();
      const float mid = spot().top();
      check(mid > home.top() + 2 && mid < chat.bottom() - 60, "assistant: Clear, and it glides back, not in one jump");
      r.settle(2);
      check(std::fabs(spot().top() - home.top()) < 2, "assistant: after Clear it swims where it was");
      r.shot("assistant-cleared");
    }
    r.closeAll();
    // Generate
    r.app->frame().cmds.run("note.generate");
    r.settle();
    check(!ai->generated.empty(), "Generate shows a full kit");
    r.shot("generate");
    {  // Genre, Phonk with real presses: the window stays and the app lives (crash of 22 Dec: the menu's entry ran in a freed window)
      ui::Window& w = r.win();
      ui::View* g = w.topLayer();
      auto part = [&](ui::View* v, const std::string& t) -> ui::View* {
        std::function<ui::View*(ui::View*)> go = [&](ui::View* x) -> ui::View* {
          if (x->hidden()) return nullptr;
          if (x->describe().rfind(t, 0) == 0) return x;
          for (auto& k : x->children()) if (ui::View* f = go(k.get())) return f;
          return nullptr;
        };
        return go(v);
      };
      auto click = [&](ui::View* v) {
        if (!v) return;
        const SkRect b = v->winRect();
        PointerEvent e{};
        e.x = b.centerX() * w.theme().zoom; e.y = b.centerY() * w.theme().zoom; e.clicks = 1;
        for (auto k : {PointerEvent::Move, PointerEvent::Down, PointerEvent::Up}) { e.kind = k; w.pointer(e); r.settle(0.1); }
      };
      auto open = [&](const std::string& button) { click(part(g, button)); r.settle(); return w.hasLayer(g) && w.topLayer() != g ? w.topLayer() : nullptr; };
      ui::View* m = open("Style: House");
      check(m && part(g, "Style: House"), "Generate stays open while the Genre menu is open");
      r.shot("generate-genre-menu");
      click(m ? part(m, "Phonk") : nullptr);
      check(m && w.topLayer() == g && part(g, "Style: Phonk"), "picking Phonk closes only the menu, and Generate shows Phonk");
      r.shot("generate-phonk");
      m = open("Style: Phonk");
      click(part(g, "Busy and loose"));  // beside the menu
      check(m && w.topLayer() == g, "a press in the window closes its open menu");
      const std::string key = ai->generated.empty() ? "" : "D major";
      m = open("Make: Drums");
      click(m ? part(m, "Melody") : nullptr);
      m = nullptr;
      for (const char* n : {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"})
        for (const char* q : {" minor", " major"}) if (!m && part(g, "Key: " + std::string(n) + q)) m = open("Key: " + std::string(n) + q);
      click(m ? part(m, key) : nullptr);
      check(m && w.topLayer() == g && part(g, "Key: " + key), "the key menu works the same way");
      m = open("Style: Phonk");
      w.closeLayer(g);
      check(m && !w.hasLayer(m), "closing the window closes its open menu");
      r.settle();
    }
    r.closeAll();
    // Split (Quick, on a made-up song) — no download needed
    std::string err;
    Audio mixA = drums(124, 16);
    Audio t = tone(330, mixA.seconds(), .2);
    for (int c = 0; c < 2; ++c) for (size_t i = 0; i < mixA.frames(); ++i) mixA.ch[c][i] += t.ch[c][i];
    writeWav((root / "song.wav").string(), mixA, err);
    const size_t tracksAtSplit = !songPath.empty() && ai->bridge.song() ? ai->bridge.song()->tracks.size() : 0;
    ui::View* sp = ai->openSplit((root / "song.wav").string());
    r.settle();
    r.shot("split");
    for (auto& k : sp->children()) (void)k;
    // pick Quick and run it through the screen's own button path
    {
      std::function<ui::View*(ui::View*, const std::string&)> byText = [&](ui::View* v, const std::string& s) -> ui::View* {
        if (v->describe() == s) return v;
        for (auto& k : v->children()) if (auto* f = byText(k.get(), s)) return f;
        return nullptr;
      };
      auto* quick = static_cast<ui::Button*>(byText(sp, "Quick (sketch)"));
      auto* go = static_cast<ui::Button*>(byText(sp, "Split"));
      std::printf("split: quick %p go %p\n", (void*)quick, (void*)go);
      if (quick && quick->onClick) quick->onClick();
      std::printf("split: quick picked\n");
      if (go && go->onClick) go->onClick();
      std::printf("split: started\n");
      auto* sign = static_cast<ui::SignView*>(byText(sp, "moving sign"));
      check(sign && sign->hidden(), "Split sheet: no sign before the work");
      r.waitJobs(60);
      // the split runs as chained jobs (read, split, write): the pool can be idle for a moment between them
      for (int i = 0; i < 300 && ai->lastSplitInfo.empty(); ++i) r.waitJobs(0.2);
      check(ai->lastSplitInfo.rfind("4 stems", 0) == 0, "Split sheet: Quick split wrote 4 stems (" + ai->lastSplitInfo + ")");
      check(sign && sign->hidden() && !sign->running(), "Split sheet: the prism is gone when the stems are there");
      sign->work(ui::Sign::Prism, 0.6f);
      r.settle();
      r.shot("split-prism");
      sign->rest();
      r.settle();
      r.shot("split-listen");
      if (!songPath.empty() && ai->bridge.song()) {
        song::Song& s = *ai->bridge.song();
        song::Engine& en = r.app->arrangement()->engine();
        auto button = [&](size_t row) {  // the play button in the row of the nth lane
          static const char* L[] = {"lane Original", "lane Drums", "lane Bass", "lane Vocals", "lane Other"};
          ui::View* lane = r.find(sp, L[row]);
          return lane ? static_cast<ui::Button*>(lane->parent()->children()[1].get()) : nullptr;
        };
        auto toggle = [&](size_t row) { return static_cast<ui::Toggle*>(button(row)->parent()->children()[0].get()); };
        check(s.tracks.size() == tracksAtSplit && button(0) && button(4), "after the split nothing is added yet: a row for the original and each stem");
        const int p0 = en.previewsPlayed;
        button(1)->onClick();
        check(en.previewsPlayed == p0 + 1 && en.previewAt == 0 && button(1)->describe() == "■" && s.tracks.size() == tracksAtSplit, "Drums plays from the start");
        r.settle(1);
        button(2)->onClick();
        check(en.previewsPlayed == p0 + 2 && std::fabs(en.previewAt - 1) < .1 && button(1)->describe() == "▶" && button(2)->describe() == "■",
              "Bass goes on from the same place (" + std::to_string(en.previewAt) + " s), Drums stops");
        r.shot("split-playing");
        button(0)->onClick();
        check(std::fabs(en.previewAt - 1) < .3 && button(0)->describe() == "■", "so does the original");
        const SkRect lr = r.find(sp, "lane Vocals")->winRect();
        r.app->pointer({PointerEvent::Down, lr.centerX(), lr.centerY(), 0, 1, 0});
        r.app->pointer({PointerEvent::Up, lr.centerX(), lr.centerY(), 0, 1, 0});
        check(std::fabs(en.previewAt - mixA.seconds() / 2) < .1 && button(3)->describe() == "■", "a click in the waveform plays it from there");
        button(3)->onClick();
        check(button(3)->describe() == "▶", "the button stops it");
        button(3)->onClick();
        r.settle(mixA.seconds() / 2 + .3);
        check(button(3)->describe() == "▶", "at its end it stops by itself");
        for (size_t i = 1; i < 5; ++i) if (!toggle(i)->on()) { toggle(i)->setOn(true); toggle(i)->onChange(true); }
        // two of the four, then all of them
        for (size_t i : {2, 4}) { toggle(i)->setOn(false); toggle(i)->onChange(false); }
        auto* add2 = static_cast<ui::Button*>(r.find(sp, "Add 2 tracks"));
        check(add2 != nullptr, "the button says how many become tracks");
        for (size_t i : {2, 4}) { toggle(i)->setOn(true); toggle(i)->onChange(true); }
        button(1)->onClick();
        const int stops = en.previewStops;
        if (auto* add = static_cast<ui::Button*>(r.find(sp, "Add 4 tracks"))) add->onClick();
        r.settle();
        check(en.previewStops > stops && !r.win().hasLayer(sp), "Add stops the sound and closes the window");
        bool named = s.tracks.size() == tracksAtSplit + 4;
        for (size_t i = tracksAtSplit; named && i < s.tracks.size(); ++i)
          named = s.tracks[i].kind == "audio" && s.tracks[i].clips.size() == 1 && s.tracks[i].clips[0].start == 0 && !s.tracks[i].clips[0].buf.empty() &&
                  s.audio.count(s.tracks[i].clips[0].buf);
        check(named && s.tracks[tracksAtSplit].name == "Drums", "split stems became 4 new audio tracks from the start (" +
                                                                    (s.tracks.empty() ? "" : s.tracks.back().name) + ")");
        // save + reopen keeps them (the stems go into the .421 as FLAC parts)
        std::string err2;
        const std::string sp421 = (root / "with-stems.421").string();
        check(s.save(sp421, err2), "song with stems saved " + err2);
        song::Song back;
        check(back.open(sp421, err2) && back.tracks.size() == tracksAtSplit + 4 && back.tracks.back().kind == "audio" &&
                  back.audio.count(back.tracks.back().clips[0].buf),
              "reopened: the stem tracks and their audio are in the file " + err2);
        check(ai->bridge.undo() && s.tracks.size() == tracksAtSplit, "one undo takes all 4 stem tracks back");
      }
      r.shot("split-done");
    }
    r.closeAll();
    // AI voices: sing the song.wav with a built-in voice through the screen (stand-in graphs, no download)
    {
      ai->voice.encRun = [](const std::vector<std::pair<std::string, const Tensor*>>&, std::vector<Tensor>& o, std::string&) {
        Tensor t;
        t.shape = {1, 256};
        t.data.assign(256, .1f);
        o = {t};
        return true;
      };
      ai->voice.convRun = [](const std::vector<std::pair<std::string, const Tensor*>>& in, std::vector<Tensor>& o, std::string&) {
        Tensor t;
        t.shape = {1, 1, in[0].second->shape[2] * 256};
        t.data.assign((size_t)t.shape[2], 0.f);
        for (size_t i = 0; i < t.data.size(); ++i) t.data[i] = (float)(.3 * std::sin(i * .05));
        o = {t};
        return true;
      };
      const size_t tracksBefore = !songPath.empty() && ai->bridge.song() ? ai->bridge.song()->tracks.size() : 0;
      ui::View* vv = ai->openVoices((root / "song.wav").string());
      r.settle();
      r.shot("voices");
      std::function<ui::View*(ui::View*, const std::string&)> byText = [&](ui::View* v, const std::string& s) -> ui::View* {
        if (v->describe() == s) return v;
        for (auto& k : v->children()) if (auto* f = byText(k.get(), s)) return f;
        return nullptr;
      };
      auto* go = static_cast<ui::Button*>(byText(vv, "Sing with this voice"));
      check(go && byText(vv, "Low blend"), "AI voices screen lists the built-in voices");
      if (go && go->onClick) go->onClick();
      r.waitJobs(60);
      check(ai->lastVoiceInfo.rfind("sung with Low blend", 0) == 0, "AI voices: the recording is sung with Low blend (" + ai->lastVoiceInfo + ")");
      if (!songPath.empty() && ai->bridge.song()) {
        song::Song& s = *ai->bridge.song();
        check(s.tracks.size() == tracksBefore + 1 && s.tracks.back().name == "Low blend voice" && s.tracks.back().kind == "audio" &&
                  s.tracks.back().clips.size() == 1,
              "AI voices: the sung take is a new audio track");
        check(ai->bridge.undo() && s.tracks.size() == tracksBefore, "undo takes the sung track back");
      }
      r.shot("voices-done");
      ai->voice.encRun = nullptr;
      ai->voice.convRun = nullptr;
    }
    r.closeAll();
    // samples
    ai->samples.addFolder((root / "samples").string());
    r.app->frame().cmds.run("smp.panel");
    r.settle();
    r.waitJobs(60);
    check(ai->samples.todo() == 0 && fs::exists(root / "state" / "samples.json"), "Samples: listened in the background and saved");
    r.shot("samples");
    r.closeAll();
    // Cortex (no network in this build: says so)
    r.app->frame().cmds.run("inst.cortex.models");
    r.waitJobs(10);
    r.shot("cortex");
    r.closeAll();
    // idle: no frames once everything closed and no job runs
    r.settle(1);
    int drawn = 0;
    for (int i = 0; i < 60; ++i) { r.now += 1 / 60.0; drawn += r.app->needsFrame(r.now); }
    check(drawn == 0, "idle afterwards: no frames (" + std::to_string(drawn) + ")");
  }

  talkTest();
  skillsTest((root / "skills").string(), out);

  // ---- optional: a real model through ONNX Runtime
  if (const char* lib = std::getenv("FN_ORT_LIB")) {
    std::string err;
    OnnxRuntime* rt = OnnxRuntime::load(lib, err);
    check(rt != nullptr, "ONNX Runtime loads (" + (rt ? rt->version() : err) + ")");
    const char* model = std::getenv("FN_STEM_MODEL");
    const char* wav = std::getenv("FN_STEM_WAV");
    if (rt && model && wav) {
      auto sess = rt->open(model, 4, err);
      check(sess != nullptr, "HTDemucs opens: " + err);
      Audio in;
      readWav(wav, in, err);
      in = resample(stereo(in), 44100);
      for (auto& c : in.ch) c.resize(std::min(c.size(), (size_t)44100 * 12));
      ModelRun run = [&](const std::vector<std::pair<std::string, const Tensor*>>& x, std::vector<Tensor>& o, std::string& e) {
        auto named = x;
        named[0].first = sess->inputs().at(0);
        return sess->run(named, {sess->outputs().at(0)}, o, e);
      };
      std::vector<Audio> st;
      const auto t0 = std::chrono::steady_clock::now();
      bool ok = sess && StemSplitter::demucs(*stemModel("n4"), run, in, {}, st, nullptr, no, err);
      const double t = ms(t0);
      check(ok, "HTDemucs splits 12 s (" + std::to_string((int)t) + " ms) " + err);
      if (ok) {
        for (size_t k = 0; k < st.size(); ++k) writeWav((root / ("real-" + stemModel("n4")->stems[k] + ".wav")).string(), st[k], err);
        check(maxDiff(sumOf(st, in.frames()), in) < .25, "HTDemucs stems add up to about the mix");
      }
    }
  }

  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
