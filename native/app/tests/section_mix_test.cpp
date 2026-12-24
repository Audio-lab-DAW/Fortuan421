// Fortuan Native: a mix of its own for a section (song/section_mix.h), headless.
//   fortuan_native_section_mix_test --out DIR   (exit code 0 = every check passed; PNGs in DIR)
// The song's side (what a section's mix changes, undo, saving), what 421Thalamus renders of it (with the engine built), and the
// app with the real pointer: the menu, the mark, faders that follow the playhead, a fader moved in a section.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "arrange/sections.h"
#include "core/app_core.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "mixer/mixer.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
#include "song/knobs.h"
#include "song/section_mix.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  std::fflush(stdout);
  if (!ok) ++gFails;
}
bool eq(double a, double b, double t = 1e-6) { return std::fabs(a - b) < t; }
std::string n3(double v) { char b[32]; std::snprintf(b, sizeof b, "%.3f", v); return b; }

struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

// four steady tones; t1 has a -6 dB Utility, t3 a send that is closed, t4 a volume lane. Verse [0,8) Drop [8,16) Out [16,24)
std::string tone(const char* id, const char* name, double vol, const std::string& more) {
  return std::string("{\"id\":\"") + id + "\",\"name\":\"" + name + "\",\"kind\":\"audio\",\"color\":\"#4cc9f0\",\"vol\":" + n3(vol) + ",\"pan\":0" + more +
         ",\"clips\":[{\"id\":\"c" + id + "\",\"start\":0,\"len\":24,\"off\":0,\"buf\":\"w" + id + "\",\"dur\":12,\"gain\":0}]}";
}
fm::Value songValue() {
  const std::string s = "{\"bpm\":120,\"master\":0,\"tracks\":[" + tone("t1", "Drums", 0.5, ",\"fx\":[{\"id\":\"u1\",\"type\":\"util\",\"on\":false,\"p\":{\"gain\":-6}}]") + "," +
                        tone("t2", "Bass", 0.5, "") + "," + tone("t3", "Keys", 0.5, "") + "," + tone("t4", "Lead", 0.5, "") +
                        ",{\"id\":\"r1\",\"name\":\"Echo\",\"kind\":\"return\",\"color\":\"#7a8bff\",\"vol\":1,\"pan\":0,\"clips\":[]}],"
                        "\"pauto\":{\"t:t4:vol\":[{\"b\":0,\"v\":0.5}]},"
                        "\"sections\":[{\"id\":\"sA\",\"name\":\"Verse\",\"start\":0,\"len\":8,\"color\":\"#4cc9f0\"},{\"id\":\"sB\",\"name\":\"Drop\",\"start\":8,\"len\":8,\"color\":\"#7a8bff\"},"
                        "{\"id\":\"sC\",\"name\":\"Out\",\"start\":16,\"len\":8,\"color\":\"#f472b6\"}]}";
  fm::Value v;
  std::string err;
  check(fm::json::read(s, v, err), "the test song reads " + err);
  return v;
}
// the Drop's mix: Drums half as loud with their Utility on, Bass muted, Keys into the echo, Lead muted or up, the Master -6 dB
void dropMix(song::Song& S) {
  check(!S.newSectionMix(1).empty(), "the Drop gets a mix of its own");
  S.showMixAt(10);
  S.setTrackNum(0, "vol", 0.25);
  S.setKnob("f:t1:u1:gain", -6, false);
  S.setFxOn(0, 0, true);
  S.setTrackFlag(1, "mute", true);
  S.setSend(2, "r1", 1);
  S.setMasterDb(-6);
}

void songSide(const std::string& out) {
  song::Song S;
  S.openValue(songValue(), "mixes");
  const std::string before = S.autoListJson();
  dropMix(S);
  check(eq(S.tracks[0].vol, 0.25) && S.tracks[1].mute && eq(S.masterDb, -6) && S.tracks[0].fx[0].on, "in the Drop its own values show");
  const fm::Value T = S.value().get("tracks");
  check(eq(T.at(0).get("vol").num(), 0.5) && !T.at(1).get("mute").boolean() && eq(S.value().get("master").num(), 0), "and the song keeps its own underneath");
  S.showMixAt(2);
  check(eq(S.tracks[0].vol, 0.5) && !S.tracks[1].mute && eq(S.masterDb, 0) && !S.tracks[0].fx[0].on, "outside the Drop the song's own values show");
  S.setTrackNum(3, "pan", 0.5);
  S.showMixAt(10);
  check(eq(S.tracks[3].pan, 0), "a move outside stays outside");
  S.showMixAt(16);
  check(eq(S.tracks[0].vol, 0.5), "the section ends where the next one starts");
  check(S.sectionRuled("t:t1:vol") && !S.sectionRuled("t:t2:pan"), "only what differs is moved by the sections");
  double v = 0;
  S.setMixFade(1);
  check(S.sectionValue("t:t1:vol", 10, v) && eq(v, 0.375) && S.sectionValue("t:t1:vol", 13, v) && eq(v, 0.25), "with a fade of one bar the fader is half way after two beats (" + n3(v) + ")");
  S.setMixFade(0);
  check(S.sectionValue("t:t1:vol", 8, v) && eq(v, 0.25), "without one it jumps");
  // undo: one step to tie, one to change
  song::Song U;
  U.openValue(songValue(), "undo");
  U.newSectionMix(1);
  check(!U.sectionMix(1).empty() && U.value().get("snaps").size() == 1, "one mix is kept");
  check(U.undo() && U.sectionMix(1).empty() && U.value().get("snaps").size() == 0 && U.autoListJson() == before, "one undo step takes all of it back");
  U.redo();
  // a second section with the same mix, a duplicated section, a deleted snapshot
  check(U.setSectionMix({2}, U.sectionMix(1)) && U.sectionMix(2) == U.sectionMix(1), "two sections can share a mix");
  U.editTime(2, 8, 16);
  int n = 0;
  for (size_t i = 0; i < U.sections.size(); ++i) n += !U.sectionMix((int)i).empty();
  check(U.sections.size() == 4 && n == 3, "a duplicated section keeps its mix");
  U.setSongKey("snaps", fm::makeArr({}));
  check(U.sectionMix(1).empty() && !U.mixesOn(), "a deleted snapshot leaves the song's own mix");
  // the song goes to another key: an effect with a root of its own goes along in the section's mix too
  {
    song::Song P;
    fm::Value v;
    std::string err;
    check(fm::json::read(R"({"bpm":120,"tracks":[{"id":"m1","name":"Keys","kind":"midi","vol":0.5,"clips":[],"fx":[{"id":"x1","type":"mutil","on":true,"p":{"scale":"minor","root":2}}]}],"sections":[{"id":"sA","name":"Verse","start":0,"len":8},{"id":"sB","name":"Drop","start":8,"len":8}]})", v, err), "a song with a scale on a track reads " + err);
    P.openValue(v, "key");
    P.newSectionMix(1);
    P.showMixAt(10);
    P.setKnob("f:m1:x1:root", 5, false);
    auto root = [&](double beat) { P.showMixAt(beat); return P.shown().get("tracks").at(0).get("fx").at(0).get("p").get("root").num(); };
    check(eq(root(2), 2) && eq(root(10), 5), "the Drop has a root of its own");
    check(P.moveKey({{"m1", 3}}, 3, false) && eq(root(2), 5) && eq(root(10), 8), "with the song in another key both roots move along");
    check(P.undo() && eq(root(2), 2) && eq(root(10), 5), "and one undo step takes both back");
  }
  // a split pan: its two sides belong to the mix, split or not to the song
  {
    song::Song P;
    P.openValue(songValue(), "split");
    P.newSectionMix(1);
    P.showMixAt(10);
    P.setTrackNum(0, "pan", 0.5);
    P.setSplit({{0, true, -0.4, 0.2, 0}}, "Split");
    check(P.tracks[0].split && eq(P.tracks[0].panL, -0.4) && eq(P.tracks[0].panR, 0.2), "the Drop has the split's places");
    P.showMixAt(2);
    check(P.tracks[0].split && eq(P.tracks[0].panL, -1) && eq(P.tracks[0].panR, 1) && eq(P.tracks[0].pan, 0), "outside it the track is split too and as wide as it was");
    P.setTrackValue(0, "panl", 0.1, false);
    check(eq(P.tracks[0].panL, 0.1) && P.sectionValue("t:t1:panl", 10, v) && eq(v, -0.4), "one side moved outside stays outside");
    P.showMixAt(10);
    P.setSplit({{0, false, -0.4, 0.2, -0.1}}, "Not split");
    check(!P.tracks[0].split && eq(P.tracks[0].pan, -0.1), "not split any more: the Drop's place");
    P.showMixAt(2);
    check(!P.tracks[0].split && eq(P.tracks[0].pan, 0.55), "and the song's own in the middle of its two sides (" + n3(P.tracks[0].pan) + ")");
  }
  // several tracks at once
  {
    song::Song P;
    P.openValue(songValue(), "many");
    P.newSectionMix(1);
    P.showMixAt(10);
    P.setTrackFlags({{0, true}, {1, true}}, "mute", "Mute tracks", false);
    P.setTrackValues({{2, 0.1}, {3, 0.2}}, "vol", {}, false);
    const fm::Value O = P.value().get("tracks");
    check(P.tracks[0].mute && P.tracks[1].mute && eq(P.tracks[2].vol, 0.1) && eq(O.at(2).get("vol").num(), 0.5) && O.at(0).get("mute").isNull(), "Mute and volume of several tracks go into the Drop too");
  }
  // saved and opened again
  const std::string f = out + "/mixes.421";
  std::string err;
  const std::string list = S.autoListJson();
  check(S.save(f, err), "saved " + err);
  song::Song R;
  check(R.open(f, err) && R.autoListJson() == list && R.sectionMix(1) == S.sectionMix(1) && eq(R.mixFade(), 0), "opened again it plays the same mixes " + err);
  R.showMixAt(9);
  check(eq(R.tracks[0].vol, 0.25), "and shows them");
}

#ifdef FN_WITH_ENGINE
constexpr double kHz[4] = {440, 660, 880, 1210};
std::string sine(const std::string& dir, int k) {
  const std::string wav = dir + "/tone" + std::to_string(k) + ".wav";
  const uint32_t n = 48000 * 12, dl = n * 8;
  std::string b = "RIFF";
  auto p32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) b += (char)(v >> (8 * i)); };
  auto p16 = [&](uint16_t v) { b += (char)v; b += (char)(v >> 8); };
  p32(36 + dl); b += "WAVEfmt "; p32(16); p16(3); p16(2); p32(48000); p32(48000 * 8); p16(8); p16(32); b += "data"; p32(dl);
  for (uint32_t i = 0; i < n; ++i) { const float v = float(0.2 * std::sin(6.283185307179586 * kHz[k] * i / 48000)); b.append((const char*)&v, 4); b.append((const char*)&v, 4); }
  std::ofstream(wav, std::ios::binary) << b;
  return wav;
}
// what an export of the song holds: how loud each tone is between two beats, against 0.2
struct Heard {
  std::vector<float> l;
  double tone(int k, double a, double b) const {
    double s = 0, c = 0;
    const size_t i0 = size_t(a * 24000), i1 = std::min(l.size(), size_t(b * 24000));
    for (size_t i = i0; i < i1; ++i) { const double w = 6.283185307179586 * kHz[k] * double(i) / 48000; s += l[i] * std::sin(w); c += l[i] * std::cos(w); }
    return i1 > i0 ? 2 * std::sqrt(s * s + c * c) / double(i1 - i0) / 0.2 : 0;
  }
};
Heard render(song::Engine& e, const song::Song& S, const std::string& dir, const std::vector<std::string>& only = {}) {
  song::Engine::BounceJob j;
  song::Song::AutoArgs a;
  a.only = only;
  j.scene = only.empty() ? S.sceneJson(48000, dir) : S.sceneJsonOnly(48000, dir, only);
  j.autoList = S.autoListJson(a);
  static int n = 0;
  j.out = dir + "/mix" + std::to_string(++n) + ".wav";
  j.from = 0; j.to = 24; j.rate = 48000;
  bool done = false, ok = false;
  std::string res;
  e.bounce(j, dir, [&](bool o, std::string r) { done = true; ok = o; res = r; });
  for (int i = 0; i < 3000 && !done; ++i) { e.poll(); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
  Heard h;
  std::ifstream in(j.out, std::ios::binary);
  const std::string b((std::istreambuf_iterator<char>(in)), {});
  const size_t d = b.find("data");
  if (!ok || d == std::string::npos) { check(false, "rendered " + res); return h; }
  for (size_t i = d + 8; i + 8 <= b.size(); i += 8) { float v; std::memcpy(&v, b.data() + i, 4); h.l.push_back(v); }
  return h;
}
void soundSide(const std::string& dir) {
  song::useThalamus();
  auto e = song::makeEngine();
  song::Song S;
  S.openValue(songValue(), "sound");
  for (int k = 0; k < 4; ++k) S.setWav("wt" + std::to_string(k + 1), sine(dir, k));
  const Heard h0 = render(*e, S, dir);
  dropMix(S);
  S.setMixFade(1 / 16.0);
  const Heard h = render(*e, S, dir);
  auto close1 = [&](double got, double want, const std::string& what) { check(std::fabs(got - want) < 0.03 * std::max(want, 0.05), what + " (" + n3(got) + ", expected " + n3(want) + ")"); };
  const double m = std::pow(10, -6 / 20.0);
  for (int k = 0; k < 4; ++k) {
    const double own = h0.tone(k, 2, 6);
    check(own > 0.05, "tone " + std::to_string(k + 1) + " is heard");
    close1(h.tone(k, 2, 6), own, "the Verse sounds as the song did, tone " + std::to_string(k + 1));
    close1(h.tone(k, 18, 22), own, "and the part after the Drop too");
  }
  close1(h.tone(0, 10, 14), h0.tone(0, 10, 14) * 0.5 * m * m, "in the Drop: half the fader, the Utility's -6 dB, the Master's -6 dB");
  close1(h.tone(1, 10, 14), 0, "a track muted there is silent");
  close1(h.tone(2, 10, 14), h0.tone(2, 10, 14) * 2 * m, "a send opened there adds the echo's track");
  close1(h.tone(3, 10, 14), h0.tone(3, 10, 14) * m, "a volume lane goes on in it");
  check(h.tone(1, 7, 7.9) > 0.9 * h0.tone(1, 7, 7.9) && h.tone(1, 8.3, 8.6) < 0.02, "the change starts at the section's first beat and is over after a sixteenth of a bar");
  // a split pan that swaps its sides in the Drop: a tone on the left alone goes over to the right
  {
    song::Song P;
    P.openValue(songValue(), "swap");
    for (int k = 0; k < 4; ++k) P.setWav("wt" + std::to_string(k + 1), sine(dir, k));
    P.setSplit({{0, true, -1, -1, 0}}, "Left");
    P.newSectionMix(1);
    P.showMixAt(10);
    P.setTrackValues({{0, 1}}, "panl", {}, false);
    P.setTrackValues({{0, 1}}, "panr", {}, false);
    const Heard q = render(*e, P, dir);
    check(q.tone(0, 2, 6) > 0.1 && q.tone(0, 10, 14) < 0.005 && q.tone(0, 18, 22) > 0.1, "a split pan goes to the other side in the Drop (left " + n3(q.tone(0, 2, 6)) + ", then " + n3(q.tone(0, 10, 14)) + ")");
  }
  // the lane against the section
  S.showMixAt(10);
  S.setTrackNum(3, "vol", 0.05);
  close1(render(*e, S, dir).tone(3, 10, 14), h0.tone(3, 10, 14) * m, "a lane wins over the section's fader");
  S.setTrackFlag(3, "mute", true);
  { const Heard q = render(*e, S, dir); close1(q.tone(3, 10, 14), 0, "but a Mute there silences the track"); close1(q.tone(3, 18, 22), h0.tone(3, 18, 22), "and only there"); }
  S.undo();
  // stems, the Utility's switch alone
  { const Heard q = render(*e, S, dir, {"t1"}); close1(q.tone(0, 10, 14), h.tone(0, 10, 14), "a stem of the Drums has the same mix"); check(q.tone(1, 2, 6) < 0.002, "and nothing else"); }
  {  // an effect that looks ahead: switched off by a section it still keeps its track in time with the others
    song::Song L;
    const std::string t = "{\"bpm\":120,\"tracks\":[" + tone("t4", "A", 0.4, ",\"fx\":[{\"id\":\"l1\",\"type\":\"limiter\",\"on\":false,\"p\":{}}]") + "," + tone("t5", "B", 0.4, "") +
                          "],\"sections\":[{\"id\":\"sB\",\"name\":\"Drop\",\"start\":8,\"len\":8,\"color\":\"#7a8bff\"}]}";
    fm::Value v;
    std::string err;
    check(fm::json::read(t, v, err), "a song with a limiter reads " + err);
    L.openValue(v, "limiter");
    for (const char* w : {"wt4", "wt5"}) L.setWav(w, sine(dir, 3));
    const double own = render(*e, L, dir).tone(3, 2, 6);
    L.newSectionMix(0);
    L.showMixAt(10);
    L.setFxOn(0, 0, true);
    const Heard q = render(*e, L, dir);
    close1(q.tone(3, 2, 6), own, "a limiter that only plays in the Drop leaves the rest in time");
    close1(q.tone(3, 10, 14), own, "and the Drop too");
  }
  // where the playhead stands does not change what an export holds
  S.showMixAt(2);
  const Heard a = render(*e, S, dir);
  S.showMixAt(10);
  const Heard b = render(*e, S, dir);
  double d = a.l.size() == b.l.size() ? 0 : 1;
  for (size_t i = 0; i < a.l.size() && i < b.l.size(); ++i) d = std::max(d, (double)std::fabs(a.l[i] - b.l[i]));
  check(d < 1e-4, "an export is the same wherever the playhead stands (" + std::to_string(d) + ")");
}
// the app as it plays: the tracks' meters from 421Thalamus while the playhead stands, plays into the Drop, and with a fader held
void liveSide(const std::string& dir) {
  TestHost host;
  host.dir = dir + "/state-live";
  fs::create_directories(host.dir);
  AppCore app(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(1200, 700, SkColorSpace::MakeSRGB()));
  const auto t0 = std::chrono::steady_clock::now();
  auto run = [&](double s, const std::function<void()>& each = {}) {
    const auto z = std::chrono::steady_clock::now() + std::chrono::duration<double>(s);
    while (std::chrono::steady_clock::now() < z) {
      const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
      if (app.needsFrame(now)) { app.draw(surf->getCanvas(), 1200, 700, 1, now); app.frameDone({1, -1, 16}); }
      if (each) each();
      std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }
  };
  run(0.2);
  const std::string path = dir + "/live.421";
  {
    song::Song q;
    q.openValue(songValue(), "live");
    dropMix(q);
    std::string err;
    check(q.save(path, err), "the live song is saved " + err);
  }
  check(app.openSong(path), "and opens");
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = A->song();
  for (int k = 0; k < 4; ++k) S->setWav("wt" + std::to_string(k + 1), dir + "/tone" + std::to_string(k) + ".wav");
  A->edited(true);
  for (int i = 0; i < 100 && (A->engine().loading() || !A->stats.loadOk); ++i) run(0.1);
  check(A->stats.loadOk, "421Thalamus has the song");
  auto level = [&](double beat, double s) {  // the tracks' loudest meters in the last part of a stretch played from there
    std::vector<double> m(5, 0);
    A->play(beat);
    run(s * 0.6);
    run(s * 0.4, [&] { for (size_t i = 0; i < 5 && i < A->meters().size(); ++i) m[i] = std::max(m[i], (double)A->meters()[i].l); });
    A->stop();
    run(0.2);
    return m;
  };
  const auto v = level(1, 1.0), d = level(9, 1.0);
  check(v[0] > 0.02 && std::fabs(d[0] / v[0] - 0.25) < 0.03, "played live the Drums are at a quarter in the Drop: fader and Utility (" + n3(v[0] > 0 ? d[0] / v[0] : 0) + ")");
  check(v[1] > 0.02 && d[1] < 0.002, "the Bass is silent there (" + n3(d[1]) + ")");
  check(v[4] < 0.002 && d[4] > 0.02, "the echo gets the Keys there (" + n3(d[4]) + ")");
  A->play(6.5);  // over the border, with the Drums' fader taken in the Verse
  run(0.3);
  A->touchParam(0, "vol", 0.5, 0);
  A->touchParam(0, "vol", 0.4, 1);
  run(1.0);
  check(A->beatNow() > 8.2 && std::fabs(A->meters()[0].l / v[0] - 0.4) < 0.05, "a fader in the hand is not pulled away by the next section (" + n3(A->meters()[0].l / v[0]) + ")");
  A->touchParam(0, "vol", 0.4, 2);
  run(0.5);
  check(std::fabs(A->meters()[0].l / v[0] - 0.25) < 0.03, "let go, the Drop has its own level again (" + n3(A->meters()[0].l / v[0]) + ")");
  A->stop();
  run(0.2);
}
#endif

void screenSide(const std::string& out) {
  song::setEngineFactory({});  // the test clock: every frame is a sixtieth of a second
  TestHost host;
  host.dir = out + "/state";
  const int W = 1440, H = 900;
  AppCore app(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  auto settle = [&](double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) { now += 1 / 60.0; if (app.needsFrame(now)) { app.draw(surf->getCanvas(), W, H, 1, now); app.frameDone({1, -1, 16}); } } };
  auto shot = [&](const std::string& name) {
    app.draw(surf->getCanvas(), W, H, 1, now, true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  };
  settle();
  const std::string path = out + "/screen.421";
  {
    song::Song q;
    q.openValue(songValue(), "screen");
    std::string err;
    check(q.save(path, err), "the test song is saved " + err);
  }
  check(app.openSong(path), "and opens");
  ui::ArrangeScreen* A = app.arrangement();
  settle(0.6);
  auto down = [&](float x, float y, int button = 0) { app.pointer({PointerEvent::Move, x, y, 0, 1, 0}); app.pointer({PointerEvent::Down, x, y, button, 1, 0}); };
  auto move = [&](float x, float y) { app.pointer({PointerEvent::Move, x, y, 0, 1, 0}); };
  auto up = [&](float x, float y, int button = 0) { app.pointer({PointerEvent::Up, x, y, button, 1, 0}); };
  auto items = [&](int i) { return A->sectionMixItems(i); };
  A->setSectionRow(true);
  A->view().ppb = 24;
  A->view().x0 = 0;
  A->viewChanged();
  settle();
  auto at = [&](int i, float fx) { const SkRect w = A->sectionRow->winRect(), r = A->sectionRow->sectionRect(i); return SkPoint{w.left() + r.left() + r.width() * fx, w.top() + r.centerY()}; };
  check(A->sectionRow->mixMark(1).isEmpty(), "no mark yet");
  const size_t L0 = app.ui().layers().size();
  SkPoint p = at(1, 0.4f);
  down(p.x(), p.y(), 1);
  up(p.x(), p.y(), 1);
  settle();
  check(app.ui().layers().size() == L0 + 1, "a right-click on the section opens its menu");
  shot("1-menu");
  app.ui().closeLayersAbove(nullptr);
  check(items(1)[0].label == "Use this mix here", "with Use this mix here");
  items(1)[0].run();
  settle();
  song::Song* S = A->song();
  check(!S->sectionMix(1).empty() && !A->sectionRow->mixMark(1).isEmpty(), "the section has a mix and a mark");
  check(app.frame().cmds.find("arr.secMix") && app.frame().cmds.find("arr.secMixOff"), "both commands are there");
  A->mixer()->open(true);
  settle(0.6);
  auto fader = [&](int t) { ui::MixerStrip* s = A->mixer()->strips()[(size_t)t]; const SkRect w = s->winRect(), f = s->faderRect(); return SkPoint{w.left() + f.centerX(), w.top() + f.bottom() - ui::faderPos(A->mixer()->gainNow(t)) * f.height()}; };
  auto drag = [&](int t, float dy) { const SkPoint c = fader(t); down(c.x(), c.y()); move(c.x(), c.y() + dy / 2); settle(0.1); move(c.x(), c.y() + dy); settle(0.1); up(c.x(), c.y() + dy); settle(); };
  A->locate(10);
  settle();
  check(items(1)[0].label == "Mix of this section", "a section with its own mix needs no second one");
  A->tieMix(2, S->sectionMix(1));
  check(items(1)[0].label == "Give it a copy of its own", "two sections with one mix: a copy is offered");
  A->undo();
  settle();
  S = A->song();
  // standing in the Drop: the fader writes into its mix
  A->locate(10);
  settle();
  drag(0, 60);
  S = A->song();
  const double low = S->tracks[0].vol;
  check(low < 0.4 && eq(S->value().get("tracks").at(0).get("vol").num(), 0.5), "a fader dragged in the Drop changes only its mix (" + n3(low) + ")");
  A->locate(2);
  settle();
  check(eq(S->tracks[0].vol, 0.5) && eq(A->mixer()->gainNow(0), 0.5), "in the Verse the fader stands where it was");
  shot("2-verse");
  A->locate(10);
  settle();
  check(eq(A->mixer()->gainNow(0), low), "back in the Drop it moves to its place");
  shot("3-drop");
  check(A->undo(), "undo");
  settle();
  check(eq(A->song()->tracks[0].vol, 0.5) && !A->song()->sectionMix(1).empty(), "one step takes the drag back, the section keeps its mix");
  A->redo();
  settle();
  // Mute with the Mixer's strips following
  A->toggleTrack(1, "mute");
  settle();
  S = A->song();
  check(S->tracks[1].mute && !S->value().get("tracks").at(1).get("mute").boolean(), "Mute in the Drop belongs to the Drop");
  // the song plays from the Verse into the Drop
  S->setMixFade(0.25);  // one beat
  A->edited(false);
  A->locate(6.5);
  settle();
  check(!A->song()->tracks[1].mute, "not muted in the Verse");
  A->play(6.5);
  double glide = -1;
  for (int i = 0; i < 400 && A->beatNow() < 12; ++i) {
    settle(1 / 60.0);
    const double b = A->beatNow(), g = A->mixer()->gainNow(0);
    if (glide < 0 && b > 8.3 && b < 8.8) glide = g;
  }
  check(glide > low + 0.01 && glide < 0.49, "while it plays into the Drop the fader glides (" + n3(glide) + ")");
  check(eq(A->mixer()->gainNow(0), low) && A->song()->tracks[1].mute, "and stands at the Drop's place then");
  // a fader held while the section ends stays in the hand; what it writes belongs to where it was taken
  {
    const SkPoint c = fader(2);
    down(c.x(), c.y());
    move(c.x(), c.y() + 20);
    for (int i = 0; i < 300 && A->beatNow() < 17; ++i) settle(1 / 60.0);
    move(c.x(), c.y() + 40);
    settle(0.1);
    check(A->beatNow() > 16, "the song played on into the next section");
    up(c.x(), c.y() + 40);
    settle(0.2);
    S = A->song();
    check(eq(S->value().get("tracks").at(2).get("vol").num(), 0.5) && eq(S->tracks[2].vol, 0.5), "a fader held over the section's end changed the Drop, and shows the song's own place after it");
  }
  A->stop();
  settle();
  A->locate(10);
  settle();
  check(A->song()->tracks[2].vol < 0.45, "the Drop has the held fader's place (" + n3(A->song()->tracks[2].vol) + ")");
  // the snapshots window
  ui::View* snaps = A->mixer()->openSnapshots();
  settle();
  shot("4-snapshots");
  check(snaps && app.ui().hasLayer(snaps), "the Snapshots window opens");
  if (snaps) app.ui().closeLayer(snaps);
  settle();
  // the mark opens the menu; the song's own again
  const SkRect mk = A->sectionRow->mixMark(1), w = A->sectionRow->winRect();
  A->mixer()->open(false);
  settle();
  const size_t L1 = app.ui().layers().size();
  down(w.left() + mk.centerX(), w.top() + mk.centerY());
  up(w.left() + mk.centerX(), w.top() + mk.centerY());
  check(app.ui().layers().size() == L1 + 1, "a click on the mark opens the section's menu");
  settle();
  shot("5-mark");
  app.ui().closeLayersAbove(nullptr);
  check(app.frame().cmds.run("arr.secMixOff"), "the command runs");
  settle();
  check(A->song()->sectionMix(1).empty() && eq(A->song()->tracks[0].vol, 0.5) && A->sectionRow->mixMark(1).isEmpty(), "without its mix the section plays the song's own again");
  check(A->song()->value().get("snaps").size() == 1, "and the snapshot is kept");
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "section-mix-out";
  for (int i = 1; i + 1 < argc; ++i) if (!std::strcmp(argv[i], "--out")) out = argv[i + 1];
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();
  songSide(out);
#ifdef FN_WITH_ENGINE
  soundSide(out);
  liveSide(out);
#endif
  screenSide(out);
  std::printf("%s: %d failed\n", gFails ? "FAILED" : "ok", gFails);
  return gFails ? 1 : 0;
}
