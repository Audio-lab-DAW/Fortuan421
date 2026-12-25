// Fortuan Native: the checks of "Make the tempo follow this clip" and "Line up with the lead" (timing/, song/tempo_follow.cpp).
// Part of clip_menu_test.cpp (--only timing), which brings the Rig.
#pragma once
#include "timing/beats.h"
#include "timing/lineup.h"
#include "timing/windows.h"
#include "tips/demo_song.h"

struct FreePlay { std::vector<float> x; std::vector<double> beat; };  // a player without a click: the tempo wanders 12 % both ways
FreePlay freePlay(int beats, double bpm) {
  FreePlay k;
  double t = .5;
  for (int i = 0; i < beats; ++i) { k.beat.push_back(t); t += 60 / (bpm * (1 + .12 * std::sin(i * .21))); }
  k.x.assign((size_t)((t + .4) * 48000), 0.f);
  uint32_t r = 7;
  auto hit = [&](double at, double amp, double hz) {
    for (size_t i = 0, a = (size_t)(at * 48000); i < 6000 && a + i < k.x.size(); ++i) {
      r = r * 1664525u + 1013904223u;
      k.x[a + i] += (float)(amp * (std::sin(kTau * hz * (double)i / 48000) * std::exp(-(double)i / 2200) + .5 * (((r >> 8) / 16777216.0) - .5) * std::exp(-(double)i / 300)));
    }
  };
  for (int i = 0; i < beats; ++i) {
    hit(k.beat[(size_t)i], i % 4 ? .45 : .8, i % 4 ? 220 : 65);
    if (i + 1 < beats && i % 2) hit((k.beat[(size_t)i] + k.beat[(size_t)i + 1]) / 2, .25, 330);
  }
  return k;
}
// sung words: (start, length, pitch)
struct SungWord { double a, len, hz; };
std::vector<float> sung(const std::vector<SungWord>& W, double secs, double pitch) {
  std::vector<float> o((size_t)(secs * 48000), 0.f);
  int j = 0;
  for (const SungWord& w : W) {
    const double f1 = 350 + 90 * (j * 5 % 7), f2 = 1100 + 230 * (j * 3 % 8);
    ++j;
    double ph = 0;
    for (size_t i = 0, a = (size_t)(w.a * 48000), n = (size_t)(w.len * 48000); i < n && a + i < o.size(); ++i) {
      const double t = (double)i / 48000, hz = w.hz * pitch;
      ph += kTau * hz / 48000;
      double v = 0;
      for (int h = 1; h <= 12; ++h) v += std::sin(h * ph) / h * (.15 + std::exp(-std::pow((h * hz - f1) / 160, 2)) + .7 * std::exp(-std::pow((h * hz - f2) / 260, 2)));
      o[a + i] += (float)(.25 * v * std::min({1.0, t / .02, (w.len - t) / .05}));
    }
  }
  return o;
}

void openTiming(Rig& R, const std::string& text, const std::vector<std::pair<std::string, std::vector<float>>>& sounds) {
  Value v;
  std::string err;
  if (!fm::json::read(text, v, err)) { check(false, "the timing song reads: " + err); return; }
  R.closeAll();
  auto s = std::make_unique<song::Song>();
  s->openValue(v, "timing test " + std::to_string(++R.songs));
  R.A->openSong(std::move(s));
  R.S = R.A->song();
  if (R.S->audioDir().empty()) R.S->writeAudio(R.dir + "/audio" + std::to_string(R.songs), err);
  for (auto& [id, x] : sounds) if (R.S->addAudioAs(id, x, x, 48000, err).empty()) check(false, "the test audio: " + err);  // into the open song's own folder: the engine warps from there
  R.A->edited();
  R.settle();
}
double lineAt(const std::vector<std::pair<double, double>>& L, double x) {
  size_t i = 1;
  while (i + 1 < L.size() && L[i].first < x) ++i;
  return L[i - 1].second + (L[i].second - L[i - 1].second) * (x - L[i - 1].first) / (L[i].first - L[i - 1].first);
}
files::Pcm heardFrom(Rig& R, const std::string& track, const std::string& clip) {
  files::Pcm out;
  song::Song::BouncePart p;
  p.tracks = {track};
  p.clips = {clip};
  p.fx = false;
  p.level = false;
  const song::Clip* c = R.clip(clip);
  bool done = false;
  if (c->warpOn) check(R.until([&] { return (R.S->playAs.count(clip) || R.S->warpWav.count(clip)) > 0; }, 60), "the warped sound of " + clip + " is made");
  rest::renderPart(*R.app, p, c->start, c->start + c->len, 0, [&](files::Pcm a) { out = std::move(a); done = true; }, [&] { done = true; });
  R.until([&] { return done; }, 60);
  return out;
}

void testFollow(Rig& R) {
  const FreePlay k = freePlay(48, 97);
  const double dur = (double)k.x.size() / 48000;
  auto song = [&](bool before) {
    char s[2600];
    std::snprintf(s, sizeof s, R"({"bpm":120,"tracks":[
      {"id":"t1","kind":"audio","name":"Guitar","color":"#f72585","vol":0.8,"pan":0,"fx":[],"clips":[{"id":"g1","name":"Free","buf":"b1","start":9,"len":%.4f,"off":0.5,"dur":%.4f,"fi":0.2,"fo":0.5,"env":{"vol":[{"b":0,"v":0.2},{"b":10,"v":0.8}]}}]},
      {"id":"t2","kind":"audio","name":"Room","color":"#4cc9f0","vol":0.8,"pan":0,"fx":[],"clips":[{"id":"g2","name":"Room","buf":"b1","start":9,"len":%.4f,"off":0.5,"dur":%.4f}]},
      {"id":"t3","kind":"inst","name":"Keys","color":"#80ed99","vol":0.8,"pan":0,"fx":[],"inst":{"type":"pluck","p":{}},"clips":[{"id":"n1","name":"Later","start":%d,"len":8,"off":0,"notes":[{"s":0,"l":1,"p":60,"v":0.8},{"s":3,"l":1,"p":64,"v":0.8}]}]},
      {"id":"t4","kind":"audio","name":"Shot","color":"#ffd166","vol":0.8,"pan":0,"fx":[],"clips":[{"id":"h1","name":"Shot","buf":"b1","start":120,"len":4,"off":3,"dur":%.4f}]}]})",
      (dur - .25) * 2, dur, (dur - .25) * 2, dur, before ? 0 : 80, dur);
    openTiming(R, s, {{"b1", k.x}});
  };
  for (bool before : {false, true}) {
    const std::string which = before ? " (something plays before it)" : " (nothing before it)";
    song(before);
    song::Song* S = R.S;
    const auto g0 = S->recordingLine("g1");
    const double cut0 = S->offSec(*R.clip("h1")), n0 = R.clip("n1")->start, early = before ? S->tempo.secOf(8) : 0;
    const Value was = S->value();
    files::Pcm a;
    if (gEngine && !before) a = heardFrom(R, "t1", "g1");
    const size_t steps = S->history().undoSteps().size();
    R.run("g1", "Make the tempo follow this clip…");
    rest::Sheet* w = rest::findSheet("tempoFollow");
    check(w != nullptr, "the window opens from the clip's menu");
    if (!w) return;
    auto text = [&](const char* part) { return Rig::find(w, part); };
    R.until([&] { return !text("Listening…"); });
    check(S->value().sameNode(was) || fm::equal(S->value(), was), "nothing is changed before Keep");
    if (!before) R.shot("follow_window");
    R.click("Keep");
    R.settle();
    check(!rest::findSheet("tempoFollow") && S->tempo.on() && S->history().undoSteps().size() == steps + 1, "Keep: a tempo map, one undo step, the window is closed" + which);
    const auto g1 = S->recordingLine("g1"), g2 = S->recordingLine("g2");
    const double shift = lineAt(g1, 1) - lineAt(g0, 1);
    double off = 0, other = 0, beats = 0;
    int bars = 0;
    for (size_t i = 0; i < k.beat.size(); ++i) {
      const double t = lineAt(g1, k.beat[i]), b = S->tempo.beatOf(t);
      off = std::max(off, std::fabs(t - lineAt(g0, k.beat[i]) - shift));
      other = std::max(other, std::fabs(lineAt(g2, k.beat[i]) - t));
      beats = std::max(beats, std::fabs(S->tempo.secOf(std::round(b)) - t));
      if (i % 4 == 0) bars += std::fabs(b / 4 - std::round(b / 4)) < .02;
    }
    check(off < 1e-4, "the clip sounds as it was played: every beat of it by the same distance" + which);
    check(other < 1e-4, "the recording made at the same moment stays with it" + which);
    check(beats < .02, "every played beat is on a beat of the song (at most " + std::to_string(beats * 1000) + " ms)" + which);
    check(bars == 12, "beat 1 of every bar is on a bar line (" + std::to_string(bars) + " of 12)" + which);
    check(std::fabs(R.clip("n1")->start - n0) < 1e-9 && std::fabs(S->offSec(*R.clip("h1")) - cut0) < 1e-6 && std::fabs(R.clip("h1")->start - 120) < 1e-9, "the other clips stay on their beats, and at their place in their recording" + which);
    if (before) check(std::fabs(S->tempo.secOf(8) - early) < 1e-6 && std::fabs(S->bpm - 120) < 1e-9, "the tempo before the clip is the old one");
    check(std::fabs(S->tempo.bpmAt(119) - 120) < 1e-6, "after the clip the old tempo comes back" + which);
    const song::Clip* c = R.clip("g1");
    const auto env = c->env.at("vol");
    const double dot = S->tempo.span(c->start, c->start + env.back().b);
    check(std::fabs(dot - 5) < 1e-3 && std::fabs(S->tempo.span(c->start, c->start + c->fi) - .1) < 1e-3, "its fade and its volume envelope keep their seconds (" + std::to_string(dot) + ")" + which);
    if (!before) R.shot("follow_after");
    if (gEngine && !before) {
      const files::Pcm b = heardFrom(R, "t1", "g1");
      // the loudness in steps of 5 ms: the clip starts between two samples, so the samples themselves differ
      auto steps5 = [](const std::vector<float>& x) { std::vector<double> o; for (size_t i = 0; i + 240 <= x.size(); i += 240) { double e = 0; for (size_t q = i; q < i + 240; ++q) e += x[q] * x[q]; o.push_back(std::sqrt(e / 240)); } return o; };
      const auto p = steps5(a.L), q = steps5(b.L);
      double sum = 0, d = 0;
      for (size_t i = 0; i < std::min(p.size(), q.size()); ++i) { sum += p[i] * p[i]; d += (p[i] - q[i]) * (p[i] - q[i]); }
      check(p.size() > 5000 && sum > 1 && d < sum * .001, "421Thalamus plays the clip as before (difference " + std::to_string(sum > 0 ? d / sum : 1) + ")");
    }
    const std::string saved = fm::json::toText(S->value());
    Value again;
    std::string err;
    song::Song T;
    check(fm::json::read(saved, again, err), "the song reads again");
    T.openValue(again, "again");
    check(T.tempo == S->tempo && fm::equal(T.clipValue("g1"), S->clipValue("g1")), "saved and opened again: the same tempo map and clip" + which);
    S->undo();
    check(fm::equal(S->value(), was), "one Undo brings everything back" + which);
    R.A->edited(true);
  }
  // half and double speed, beat 1 somewhere else, bars only
  song(false);
  R.run("g1", "Make the tempo follow this clip…");
  rest::Sheet* w = rest::findSheet("tempoFollow");
  R.until([&] { return !Rig::find(w, "Listening…"); });
  R.click("Half speed");
  R.click("On every beat ▾");
  R.click("On every bar");
  R.click("Keep");
  R.settle();
  check(R.S->tempo.on() && R.S->tempo.bpmAt(20) > 38 && R.S->tempo.bpmAt(20) < 60, "Half speed: the tempo is half as fast (" + std::to_string(R.S->tempo.bpmAt(20)) + ")");
  for (size_t i = 1; i < R.S->tempo.pts.size(); ++i) if (const double b = R.S->tempo.pts[i].b / 4; std::fabs(b - std::round(b)) > 1e-6 && i + 1 < R.S->tempo.pts.size()) { check(false, "On every bar: a change beside a bar line at beat " + std::to_string(b * 4)); break; }
  // notes
  {
    std::string ns;
    for (size_t i = 0; i < k.beat.size(); ++i) { char q[120]; std::snprintf(q, sizeof q, "%s{\"s\":%.5f,\"l\":0.5,\"p\":%d,\"v\":0.8}", i ? "," : "", k.beat[i] * 2, i % 4 ? 64 : 40); ns += q; }
    openTiming(R, "{\"bpm\":120,\"tracks\":[{\"id\":\"t1\",\"kind\":\"inst\",\"name\":\"Piano\",\"color\":\"#80ed99\",\"vol\":0.8,\"pan\":0,\"fx\":[],\"inst\":{\"type\":\"pluck\",\"p\":{}},\"clips\":[{\"id\":\"m1\",\"name\":\"Free\",\"start\":0,\"len\":72,\"off\":0,\"notes\":[" + ns + "]}]}]}", {});
    song::Song* S = R.S;
    auto secs = [&] { std::vector<double> o; const song::Clip* c = R.clip("m1"); for (auto& n : S->clipNotes("m1")) { o.push_back(S->tempo.secOf(c->start - c->off + n.s)); o.push_back(S->tempo.secOf(c->start - c->off + n.s + n.l)); } return o; };
    const auto a = secs();
    R.run("m1", "Make the tempo follow this clip…");
    R.shot("follow_notes");
    R.click("Keep");
    R.settle();
    const auto b = secs();
    double d = 0, grid = 0;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) d = std::max(d, std::fabs(b[i] - a[i] - (b[0] - a[0])));
    const song::Clip* c = R.clip("m1");
    for (auto& n : S->clipNotes("m1")) { const double at = c->start - c->off + n.s; grid = std::max(grid, std::fabs(at - std::round(at))); }
    check(a.size() == b.size() && a.size() == 96 && d < 1e-4, "a MIDI clip plays as it was played (" + std::to_string(d) + " s)");
    check(S->tempo.on() && grid < .02, "and its notes stand on the beats now (" + std::to_string(grid) + ")");
  }
}

void testLineUp(Rig& R) {
  std::vector<SungWord> A, B;
  double t = .6;
  for (int i = 0; i < 16; ++i) { const double len = .22 + .05 * (i * 3 % 6); A.push_back({t, len, 170 + 25.0 * (i * 5 % 7)}); t += len + (i % 4 == 3 ? .45 : .09); }
  for (int i = 0; i < 16; ++i) { SungWord w = A[(size_t)i]; w.a += .11 * std::sin(i * .7) + .03; w.len *= 1 + .1 * std::sin(i * 1.9); B.push_back(w); }
  const double dur = t + .6;
  const auto xa = sung(A, dur, 1), xb = sung(B, dur, 1.26);
  auto open = [&](const char* tempo) {
    char s[1800];
    std::snprintf(s, sizeof s, R"({"bpm":100,%s"tracks":[
      {"id":"t1","kind":"audio","name":"Lead","color":"#f72585","vol":0.8,"pan":0,"fx":[],"clips":[{"id":"a1","name":"Lead","buf":"v1","start":4,"len":%.4f,"off":0,"dur":%.4f}]},
      {"id":"t2","kind":"audio","name":"Double","color":"#4cc9f0","vol":0.8,"pan":0,"fx":[],"clips":[{"id":"d1","name":"Double","buf":"v2","start":4,"len":%.4f,"off":0,"dur":%.4f}]}]})",
      tempo, dur * 100 / 60, dur, dur * 100 / 60, dur);
    openTiming(R, s, {{"v1", xa}, {"v2", xb}});
  };
  auto apart = [&] {
    const auto a = R.S->recordingLine("a1"), b = R.S->recordingLine("d1");
    double s = 0;
    for (size_t i = 0; i < A.size(); ++i) s += std::fabs(lineAt(b, B[i].a) - lineAt(a, A[i].a));
    return s / (double)A.size() * 1000;
  };
  for (const char* tempo : {"", "\"tempo\":[{\"b\":8,\"bpm\":130,\"ramp\":true},{\"b\":14,\"bpm\":90,\"ramp\":false}],"}) {
    const std::string which = *tempo ? " (the tempo changes)" : "";
    open(tempo);
    song::Song* S = R.S;
    const Value lead = S->clipValue("a1"), was = S->clipValue("d1");
    const double before = apart();
    const size_t steps = S->history().undoSteps().size();
    R.run("d1", "Line up with the lead…");
    rest::Sheet* w = rest::findSheet("lineUp");
    check(w != nullptr, "the window opens from the clip's menu");
    if (!w) return;
    R.until([&] { return !Rig::find(w, "Listening…"); });
    check(fm::equal(S->clipValue("d1"), was), "nothing is changed before Line up");
    if (!*tempo) R.shot("lineup_window");
    R.click("Line up");
    R.settle();
    const double after = apart();
    check(after < 20 && before > 50, "the words are on the lead's: " + std::to_string(before) + " ms apart before, " + std::to_string(after) + " after" + which);
    check(fm::equal(S->clipValue("a1"), lead), "the lead is not changed" + which);
    check(R.clip("d1")->warpOn && R.clip("d1")->warp.size() > 10 && S->history().undoSteps().size() == steps + 1, "warp markers in the second clip, one undo step" + which);
    if (gEngine && !*tempo) {
      const files::Pcm a = heardFrom(R, "t1", "a1"), b = heardFrom(R, "t2", "d1");
      const double d = S->tempo.secOf(R.clip("d1")->start) - S->tempo.secOf(R.clip("a1")->start);
      std::vector<float> y((size_t)a.L.size(), 0.f);
      for (size_t i = 0; i < y.size(); ++i) if (const long q = (long)i - std::lround(d * a.sr); q >= 0 && (size_t)q < b.L.size()) y[i] = b.L[(size_t)q];
      double s = 0;
      int n = 0;
      if (a.L.size() > 48000) for (const auto& p : timing::lineUp(timing::framesOf(a.L.data(), nullptr, a.L.size(), a.sr), timing::framesOf(y.data(), nullptr, y.size(), a.sr), .3)) if (p.start) { s += std::fabs(p.from - p.to); ++n; }
      check(n > 10 && s / n < .025, "421Thalamus plays them together (" + std::to_string(n ? s / n * 1000 : 0) + " ms apart in " + std::to_string(n) + " places)");
    }
    // half as tight: the same undo step
    ui::View* sl = nullptr;
    std::function<void(ui::View*)> seek = [&](ui::View* v) { if (v->tip.rfind("100 %: every word", 0) == 0) sl = v; for (auto& q : v->children()) seek(q.get()); };
    seek(w);
    check(sl != nullptr, "there is a slider for how tight");
    if (sl) {
      const SkRect r = sl->winRect();
      R.at(PointerEvent::Move, r.right() - 4, r.centerY());
      R.at(PointerEvent::Down, r.right() - 4, r.centerY());
      R.at(PointerEvent::Move, r.centerX() + 20, r.centerY());
      R.at(PointerEvent::Move, r.centerX(), r.centerY());
      R.frame();
      R.at(PointerEvent::Up, r.centerX(), r.centerY());
      R.settle();
      const double half = apart();
      check(half > before * .3 && half < before * .75, "How tight at half: about half as far apart (" + std::to_string(half) + ")" + which);
      check(S->history().undoSteps().size() == steps + 1, "still one undo step");
      if (!*tempo) R.shot("lineup_half");
    }
    S->undo();
    R.A->edited(true);
    check(fm::equal(S->clipValue("d1"), was) && fm::equal(S->clipValue("a1"), lead), "one Undo brings the clip back" + which);
    R.click("Line up");
    check(S->history().undoSteps().size() == steps + 1 && !fm::equal(S->clipValue("d1"), was), "Line up works again after Undo" + which);
    R.click("Close");
  }
}

// both windows on a screen with no app around it, as the Tips show them, with the Tips' own song
void testTimingAlone(Rig& R) {
  ui::Window win(R.host, R.app->ui().text());
  win.setTheme(R.app->ui().theme().id);
  auto root = std::make_unique<ui::View>();
  ui::ArrangeScreen* A = root->add<ui::ArrangeScreen>(song::makeSimEngine());
  win.setRoot(std::move(root));
  A->openSong(tips::demoSong());
  tips::fillDemo(*A->song());
  A->edited(true);
  double now = 1;
  auto draw = [&](const char* name) {
    for (int i = 0; i < 20; ++i) { win.prepare(1000, 700, 1, now); now += 1 / 60.0; }
    win.draw(R.surf->getCanvas(), 1000, 700, 1, now);
    if (!name) return;
    SkPixmap pm;
    R.surf->peekPixels(&pm);
    SkFILEWStream f((gOut + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  };
  auto press = [&](const char* what) {
    for (ui::View* l : win.layers())
      if (ui::View* b = Rig::find(l, what); b && b->enabled()) {
        PointerEvent e;
        e.x = b->winRect().centerX();
        e.y = b->winRect().centerY();
        for (auto k : {PointerEvent::Move, PointerEvent::Down, PointerEvent::Up}) { e.kind = k; e.clicks = 1; win.pointer(e); }
        return true;
      }
    return false;
  };
  song::Song* S = A->song();
  auto id = [&](int track) { return S->tracks[(size_t)track].clips[0].id; };
  std::string said;
  timing::Hooks h;
  h.say = [&](const std::string& t, int) { said = t; };

  auto L = timing::lineUpWindow(A, id(tips::kGuitar), h);
  check(L != nullptr, "without an app: Line up with the lead can be made" + (said.empty() ? "" : ": " + said));
  if (L) {
    win.openLayer(std::move(L), {120, 60}, false, false);
    draw("lineup_alone");
    const size_t steps = S->history().undoSteps().size();
    check(press("Line up") && S->history().undoSteps().size() == steps + 1, "without an app: Line up writes its step at once, with nothing to wait for");
    press("Close");
    draw(nullptr);
    S->undo();
    A->edited(true);
  }
  auto F = timing::followWindow(A, id(tips::kDrums));  // no functions given at all
  check(F != nullptr, "without an app: Make the tempo follow this clip can be made");
  if (F) {
    win.openLayer(std::move(F), {120, 60}, false, false);
    draw("follow_alone");
    std::string head;
    std::function<void(ui::View*)> seek = [&](ui::View* v) { if (const std::string d = v->describe(); d.find(" on average") != std::string::npos) head = d; for (auto& q : v->children()) seek(q.get()); };
    for (ui::View* l : win.layers()) seek(l);  // the last layer may be a tip: the pointer is where the X of the window before was
    check(head.rfind("8 beats, 120 to 1", 0) == 0, "a recording that starts right on its first hit keeps that beat: " + head);
    const size_t steps = S->history().undoSteps().size();
    const bool kept = press("Keep");
    draw(nullptr);
    check(kept && (win.layers().empty() || S->history().undoSteps().size() == steps), "without an app: Keep closes the window or says that there is nothing to change");
  }
  S->lockClips({id(tips::kGuitar), id(tips::kDrums)}, true);
  check(!timing::lineUpWindow(A, id(tips::kGuitar), h) && !timing::followWindow(A, id(tips::kDrums), h), "a locked clip is neither lined up nor moved for the tempo");
  check(!timing::lineUpWindow(A, id(tips::kBass), h) && !said.empty(), "without an app: a clip with notes is turned down with the reason");
}
