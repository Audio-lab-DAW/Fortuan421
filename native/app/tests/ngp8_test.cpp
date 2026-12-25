// Fortuan Native (task NGP8): the features that needed 421Thalamus first: racks, the Pitch tool, MIDI clock and time code,
// recording the computer's own sound.
//   fortuan_native_ngp8_test --out DIR [--song FILE] [--engine]      (exit 0 = every check passed)
// --engine: also 421Thalamus itself on this machine's sound device (Linux: the null device; the Windows and Mac CI
// machines have no sound output, so their CI runs without it)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkSurface.h"
#include "clipfx/pipeline.h"
#include "clipfx/settings.h"
#include "devices/catalog.h"
#include "json.h"
#include "../../engine/jobs/aj_pitch.h"
#include "../../engine/mix/np_sync.h"
#include "platform/fontmgr.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "files/files.h"
#include "song/engine.h"
#include "song/song.h"
#include "../../engine/core/graph.h"

namespace fs = std::filesystem;
using namespace fn;
using fm::Value;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
struct TestHost : Host {
  std::string dir;
  std::vector<std::string> nextOpen;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done(nextOpen); }
  void saveFileDialog(const std::string& suggested, std::function<void(std::string)> done) override { done(dir + "/" + fs::path(suggested).filename().string()); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
Value parse(const std::string& t) { Value v; std::string e; fm::json::read(t, v, e); return v; }

// a rack (or any device) run on a sine through the engine's own chain: the output's peak per channel
struct Run { double l = 0, r = 0; bool ok = false; };
Run runChain(const std::string& type, const std::string& pJson, const std::function<void(al::Chain&)>& between = nullptr) {
  Run o;
  al::RenderContext ctx;
  ctx.sampleRate = 48000;
  al::Chain ch(ctx);
  al::JValue p; std::string err;
  if (!al::parseJson(pJson, p, err)) return o;
  if (!ch.add(type, p, err)) { std::printf("  (%s)\n", err.c_str()); return o; }
  std::vector<float> L(512), R(512);
  for (int b = 0; b < 40; ++b) {
    if (b == 20 && between) between(ch);
    for (int i = 0; i < 512; ++i) { const double t = (b * 512 + i) / 48000.0; L[(size_t)i] = R[(size_t)i] = (float)(0.25 * std::sin(2 * 3.14159265358979 * 220 * t)); }
    ctx.currentFrame = b * 512.0;
    ch.process(L.data(), R.data(), 512);
    if (b == 19 || b == 39) {
      double l = 0, r = 0;
      for (int i = 0; i < 512; ++i) { l = std::max(l, (double)std::fabs(L[(size_t)i])); r = std::max(r, (double)std::fabs(R[(size_t)i])); }
      o.l = l; o.r = r;
      if (b == 19 && between) { o.ok = true; }
    }
  }
  o.ok = true;
  return o;
}
// Bass mono (the track utility's bmf): a tone that is only in the sides (or only in the middle), its level after the filter
double bassMono(double hz, bool side) {
  al::RenderContext ctx;
  ctx.sampleRate = 48000;
  al::Chain ch(ctx);
  al::JValue p; std::string err;
  if (!al::parseJson("{\"gain\":0,\"width\":100,\"bmf\":120}", p, err) || !ch.add("util", p, err)) return -1;
  std::vector<float> L(512), R(512);
  double peak = 0;
  for (int b = 0; b < 100; ++b) {
    for (int i = 0; i < 512; ++i) {
      const double t = (b * 512 + i) / 48000.0;
      L[(size_t)i] = (float)(0.25 * std::sin(2 * 3.14159265358979 * hz * t));
      R[(size_t)i] = side ? -L[(size_t)i] : L[(size_t)i];
    }
    ctx.currentFrame = b * 512.0;
    ch.process(L.data(), R.data(), 512);
    if (b >= 90) for (float v : L) peak = std::max(peak, (double)std::fabs(v));
  }
  return peak / 0.25;
}
void testBassMono() {
  check(bassMono(40, true) < 0.001, "Bass mono: a 40 Hz side signal is gone at 120 Hz");
  check(std::fabs(bassMono(1000, true) - 1) < 0.01, "Bass mono: the sides at 1 kHz are untouched");
  check(std::fabs(bassMono(120, false) - 1) < 0.01 && std::fabs(bassMono(40, false) - 1) < 0.01, "Bass mono: the middle keeps its level");
}
// a sung-like melody: notes (MIDI, seconds) with a little vibrato and gaps between them
std::vector<float> melody(const std::vector<std::pair<double, double>>& notes, double sr, double gap = 0.08) {
  std::vector<float> x;
  double ph = 0;
  for (auto& [p, len] : notes) {
    const size_t n = (size_t)(len * sr);
    for (size_t i = 0; i < n; ++i) {
      const double t = i / sr, f = 440 * std::pow(2, (p - 69) / 12) * (1 + 0.003 * std::sin(2 * 3.14159265358979 * 5 * t));
      ph += 2 * 3.14159265358979 * f / sr;
      const double env = std::min(1.0, std::min(t, len - t) / 0.02);
      x.push_back((float)(0.4 * env * (std::sin(ph) + 0.4 * std::sin(2 * ph) + 0.2 * std::sin(3 * ph))));
    }
    x.insert(x.end(), (size_t)(gap * sr), 0.f);
  }
  return x;
}
// the median sung pitch (MIDI) of x between two times
double pitchOf(const std::vector<float>& x, double sr, double a, double b) {
  const size_t s0 = (size_t)(a * sr), s1 = std::min(x.size(), (size_t)(b * sr));
  if (s1 <= s0 + 4096) return NAN;
  const al::aj::A2m A = al::aj::a2m(x.data() + s0, s1 - s0, sr);
  std::vector<double> v;
  for (int f = 0; f < A.F; ++f) if (A.f0[f] > 50 && A.ap[f] < .3) v.push_back(69 + 12 * std::log2(A.f0[f] / 440));
  if (v.empty()) return NAN;
  std::sort(v.begin(), v.end());
  return v[v.size() / 2];
}
}  // namespace

int main(int argc, char** argv) {
  bool engine = false;
  std::string out = "ngp8-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--out" && i + 1 < argc) out = argv[++i];
    else if (a == "--song" && i + 1 < argc) songPath = argv[++i];
    else if (a == "--engine") engine = true;
  }
  {
    int code = 0;
    if (song::pluginScannerChild(argc, argv, code)) return code;
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();
  const auto t0 = std::chrono::steady_clock::now();

  testBassMono();

  // ---- racks in 421Thalamus (native/engine/core/dev_rack.h)
  {
    const double in = 0.25;
    Run a = runChain("ftrack", "{\"ch\":[]}");
    check(a.ok && std::fabs(a.l - in) < 1e-3, "a rack with no chains passes its input (" + std::to_string(a.l) + ")");
    Run b = runChain("ftrack", "{\"ch\":[{\"id\":\"a\",\"g\":0,\"fx\":[]},{\"id\":\"b\",\"g\":0,\"fx\":[]}]}");
    check(b.ok && std::fabs(b.l - 2 * in) < 2e-3 && std::fabs(b.r - 2 * in) < 2e-3, "two empty chains add up: twice the input (" + std::to_string(b.l) + ")");
    Run c = runChain("ftrack", "{\"ch\":[{\"id\":\"a\",\"g\":0,\"fx\":[]},{\"id\":\"b\",\"g\":0,\"m\":true,\"fx\":[]}]}");
    check(std::fabs(c.l - in) < 2e-3, "a muted chain is silent");
    Run d = runChain("ftrack", "{\"ch\":[{\"id\":\"a\",\"g\":0,\"fx\":[]},{\"id\":\"b\",\"g\":-6.0206,\"s\":true,\"fx\":[]}]}");
    check(std::fabs(d.l - in / 2) < 2e-3, "solo plays only the soloed chain, at its level (" + std::to_string(d.l) + ")");
    Run e = runChain("ftrack", "{\"out\":-6.0206,\"ch\":[{\"id\":\"a\",\"g\":0,\"pan\":1,\"fx\":[]}]}");
    check(e.l < 1e-4 && std::fabs(e.r - in) < 3e-3, "pan right and the rack's output: the left side empty (" + std::to_string(e.l) + " / " + std::to_string(e.r) + ")");
    Run f = runChain("ftrack", "{\"ch\":[{\"id\":\"a\",\"g\":0,\"fx\":[{\"id\":\"u\",\"type\":\"util\",\"on\":true,\"p\":{\"gain\":-6.0206}}]}]}");
    Run f0 = runChain("util", "{\"gain\":-6.0206}");
    check(f.ok && f0.ok && std::fabs(f.l - f0.l) < 1e-4, "a chain runs its devices (Utility in a rack = Utility alone: " + std::to_string(f.l) + " / " + std::to_string(f0.l) + ")");
    const std::string mapped = "{\"m1\":0,\"mm\":[{\"d\":\"u\",\"k\":\"gain\",\"m\":1,\"lo\":0,\"hi\":1,\"s\":[-24,0,0]}],"
                               "\"ch\":[{\"id\":\"a\",\"fx\":[{\"id\":\"u\",\"type\":\"util\",\"p\":{\"gain\":0}}]}]}";
    Run g0 = runChain("ftrack", mapped);
    Run g1 = runChain("ftrack", mapped, [](al::Chain& ch) { al::JValue v; std::string e; al::parseJson("{\"m1\":100}", v, e); ch.slot(0).dev->set(v); });
    check(g0.l < in * 0.1 && std::fabs(g1.l - in) < 3e-3, "macro 1 moves the mapped knob, live too (Utility gain -24 dB -> 0 dB: " + std::to_string(g0.l) + " -> " + std::to_string(g1.l) + ")");
    Run h = runChain("ftrack", "{\"ch\":[{\"id\":\"a\",\"fx\":[{\"id\":\"x\",\"type\":\"duck\"},{\"id\":\"y\",\"type\":\"arp\"},{\"id\":\"z\",\"type\":\"ftrack\"}]}]}");
    check(h.ok && std::fabs(h.l - in) < 2e-3, "the Ducker, MIDI devices and racks inside racks are left out");
  }

  // ---- effects offered in the app = effects 421Thalamus has a processor for
  {
    al::registerCoreDevices();
    std::string wrong;
    for (const dev::DeviceDef& d : dev::Catalog::get().effects())
      if (d.type != "vst3" && d.offered != (al::deviceRegistry().count(d.type) != 0 || al::timingDevice(d.type))) wrong += " " + d.type;
    check(wrong.empty(), "every offered effect has a processor, every hidden one has none (devices/catalog.cpp silentEffect):" + wrong);
  }

  // ---- racks in the song (rest/racks.cpp)
  {
    Value fx = parse("[{\"id\":\"i1\",\"type\":\"chord\",\"on\":true,\"p\":{}},{\"id\":\"c1\",\"type\":\"comp\",\"on\":true,\"p\":{}},"
                     "{\"id\":\"d1\",\"type\":\"duck\",\"on\":true,\"p\":{}},{\"id\":\"e1\",\"type\":\"delay\",\"on\":true,\"p\":{}}]");
    int moved = 0;
    Value w = rest::rackWrap(fx, "r1", &moved);
    check(moved == 2 && w.size() == 3 && std::string(w.at(1).get("type").str()) == "ftrack" &&
          w.at(1).get("p").get("ch").at(0).get("fx").size() == 2 && std::string(w.at(1).get("p").get("ch").at(0).get("n").str()) == "Chain 1",
          "Put the effects in a rack: Compressor and Echo become chain 1, the Chord device and the Ducker stay");
    Value p = parse("{\"m1\":50,\"ch\":[{\"id\":\"c\",\"fx\":[{\"id\":\"old\",\"type\":\"comp\",\"p\":{}}]}],\"mm\":[{\"d\":\"old\",\"k\":\"ratio\",\"m\":1}]}");
    Value q = rest::rackFresh(p);
    const std::string nid(q.get("ch").at(0).get("fx").at(0).get("id").str());
    check(nid != "old" && std::string(q.get("mm").at(0).get("d").str()) == nid && q.get("m1").num() == 50, "a saved rack gets new ids; the macro follows its device");
    Value m = rest::rackMap("x", "comp", "ratio", 2, 0, 1);
    check(m.get("s").size() == 3 && m.get("s").at(1).num() == 20, "a macro mapping carries the knob's range for 421Thalamus");
  }

  // ---- the Pitch tool's notes (421Thalamus: a2m, cpeCurve, cpeSeg)
  const double sr = 48000;
  const std::vector<float> mel = melody({{69, 0.5}, {72, 0.5}, {67, 0.6}}, sr);
  std::vector<rest::PeNote> found = rest::peFind(mel, sr);
  {
    std::string got;
    for (auto& n : found) got += std::to_string((int)std::lround(n.p)) + "@" + std::to_string(n.s).substr(0, 4) + " ";
    check(found.size() == 3 && std::lround(found[0].p) == 69 && std::lround(found[1].p) == 72 && std::lround(found[2].p) == 67,
          "the notes of a sung line: A4, C5, G4 (" + got + ")");
    check(found.size() == 3 && std::fabs(found[1].s - 0.58) < 0.06 && std::fabs(found[1].e - 1.08) < 0.06, "the second note's start and end");
    Value clip = parse("{\"id\":\"c1\",\"buf\":\"b\",\"off\":0,\"len\":4,\"dur\":1.9}");
    Value c2 = rest::peWithFound(clip, found);
    check(rest::peNotes(c2).size() == 3 && !rest::peActive(c2), "notes found: stored in the clip, nothing to render yet");
    Value c3 = rest::peSetShift(c2, 1, 2);
    check(rest::peActive(c3) && rest::peNotes(c3)[1].d == 2, "a note moved up two semitones: the clip renders");
    Value c4 = rest::peWithFound(c3, found);
    check(rest::peNotes(c4)[1].d == 2, "finding the notes again keeps the edit on its note");
  }

  // ---- MIDI clock and time code (421Thalamus: np_sync.h)
  {
    using al::sync::Msg;
    std::vector<Msg> ev;
    auto emit = [&](const Msg& m) { ev.push_back(m); };
    al::sync::SyncGen g;
    const double fpb = 24000, rate = 48000;   // 120 bpm
    for (int b = 0; b < 375; ++b) g.block(true, (long long)b * 128, fpb, rate, 128, emit);   // a second
    int clocks = 0;
    for (auto& m : ev) if (m.b[0] == 0xF8) ++clocks;
    check(!ev.empty() && ev[0].b[0] == 0xFA && clocks == 48, "Play from the start: Start, then 24 clocks a beat (" + std::to_string(clocks) + " in 2 beats)");
    long long at = -1; bool spaced = true;
    { // the clocks sit every 1000 frames
      al::sync::SyncGen h; std::vector<long long> fr;
      for (int b = 0; b < 20; ++b) h.block(true, (long long)b * 300, fpb, rate, 300, [&](const Msg& m) { if (m.b[0] == 0xF8) fr.push_back((long long)b * 300 + m.off); });
      for (size_t i = 0; i < fr.size(); ++i) spaced = spaced && fr[i] == (long long)i * 1000;
      at = (long long)fr.size();
    }
    check(spaced && at == 6, "each clock at its own sample (every 1000 frames at 120 bpm, 48 kHz)");
    ev.clear();
    g.block(false, -1, fpb, rate, 512, emit);
    check(ev.size() == 1 && ev[0].b[0] == 0xFC, "Stop");
    ev.clear();
    al::sync::SyncGen g2;
    g2.block(true, (long long)(4.5 * fpb), fpb, rate, 512, emit);
    check(ev.size() >= 2 && ev[0].b[0] == 0xF2 && (ev[0].b[1] | (ev[0].b[2] << 7)) == 18 && ev[1].b[0] == 0xFB, "Play from beat 4.5: Song Position 18 sixteenths, then Continue");
    ev.clear();
    g2.block(true, (long long)(16 * fpb), fpb, rate, 512, emit);
    check(ev.size() >= 3 && ev[0].b[0] == 0xFC && ev[1].b[0] == 0xF2 && ev[2].b[0] == 0xFB, "a jump while playing: Stop, Song Position, Continue");
    { // task W2-F: 4 beats at 120, then 60: the line counts at 120, so song beat 4 + n sits at line beat 4 + 2n
      al::sync::BeatMap bm; bm.w = {0, 4 - 1e-6, 4}; bm.b = {0, 4 - 1e-6, 4}; bm.end = 0.5;
      al::sync::SyncGen h; h.map = &bm;
      std::vector<long long> fr;
      for (int b = 0; b < 480; ++b) h.block(true, (long long)b * 400, fpb, rate, 400, [&](const Msg& m) { if (m.b[0] == 0xF8) fr.push_back((long long)b * 400 + m.off); });
      bool ok = fr.size() == 96 + 48;  // 8 line beats = 4 fast and 2 slow beats
      for (size_t i = 0; ok && i < fr.size(); ++i) ok = std::llabs(fr[i] - (i <= 96 ? (long long)i * 1000 : 96000 + (long long)(i - 96) * 2000)) <= 1;
      check(ok, "the clock follows a tempo change: 24 clocks a beat at 120, then at 60 (" + std::to_string(fr.size()) + ")");
      std::vector<Msg> q; al::sync::SyncGen k; k.map = &bm;
      k.block(true, (long long)(8 * fpb), fpb, rate, 64, [&](const Msg& m) { q.push_back(m); });
      check(q.size() >= 2 && q[0].b[0] == 0xF2 && (q[0].b[1] | (q[0].b[2] << 7)) == 24, "Song Position after a tempo change is the song's beat (6), not the time's");
    }
    // time code: 25 fps from 10 s; a follower reads the time back, and the clock's tempo
    al::sync::SyncGen m; m.clock = true; m.mtc = true; m.fps = 25;
    al::sync::SyncFollow f;
    std::vector<Msg> mt;
    for (int b = 0; b < 200; ++b) {
      mt.clear();
      const long long f0 = (long long)(10 * rate) + (long long)b * 480;
      m.block(true, f0, fpb, rate, 480, [&](const Msg& x) { mt.push_back(x); });
      for (auto& x : mt) f.bytes(x.b, x.len, (f0 + x.off) / rate);
    }
    int hh, mm, ss, ff; al::sync::timecode(3723.5, 25, hh, mm, ss, ff);
    check(hh == 1 && mm == 2 && ss == 3 && ff == 12, "time code of 1:02:03.5 at 25 fps is 01:02:03:12");
    al::sync::timecode(600.0, 29.97, hh, mm, ss, ff);
    check(hh == 0 && mm == 10 && ss == 0 && (ff == 0 || ff == 1 || ff == 2), "29.97 drop-frame stays on the clock after ten minutes (" + std::to_string(mm) + ":" + std::to_string(ss) + ":" + std::to_string(ff) + ")");
    const int ch = f.take();
    check((ch & al::sync::SyncFollow::kTime) && f.timeSec >= 11.5 && f.timeSec <= 12.0, "following: the time code reads back the song's time (" + std::to_string(f.timeSec) + " s)");
    check((ch & al::sync::SyncFollow::kTempo) && std::fabs(f.bpm - 120) < 0.05, "following: the tempo from the clock (" + std::to_string(f.bpm) + " bpm)");
  }

  TestHost host;
  host.dir = out + "/state";
  const int W = 1280, H = 800;
  auto app = std::make_unique<AppCore>(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  auto frame = [&](double dt = 1 / 60.0) {
    now += dt;
    if (!app->needsFrame(now)) return;
    app->draw(surf->getCanvas(), W, H, 1, now);
    app->frameDone({2.0, -1, dt * 1000});
  };
  auto settle = [&](double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
  auto& R = app->frame().cmds;
  auto& P = app->frame().prefs;
  for (const char* id : {"fx.rack", "fx.rackPreset", "fx.rackPanel"}) check(R.find(id) != nullptr, std::string("command ") + id);
  check(app->openSong(songPath), "the song opens");
  settle(0.4);
  ui::ArrangeScreen* A = app->arrangement();
  song::Song* S = A->song();
  if (!S) return 1;

  // ---- racks through the commands
  {
    int t = -1;
    for (int i = 0; i < (int)S->tracks.size() && t < 0; ++i) {
      Value fx = S->trackValue(i).get("fx");
      int ok = 0;
      for (size_t k = 0; k < fx.size(); ++k) ok += rest::rackDeviceOk(std::string(fx.at(k).get("type").str())) ? 1 : 0;
      if (ok >= 1 && !S->tracks[(size_t)i].bus) t = i;
    }
    check(t >= 0, "a track with effects");
    if (t >= 0) {
      A->selectTrack(t);
      const size_t n0 = S->trackValue(t).get("fx").size();
      R.run("fx.rack");
      settle(0.1);
      Value fx = S->trackValue(t).get("fx");
      int rk = -1;
      for (size_t k = 0; k < fx.size(); ++k) if (std::string(fx.at(k).get("type").str()) == "ftrack") rk = (int)k;
      check(rk >= 0 && fx.size() < n0 + 1, "fx.rack: the track's effects are in a rack (" + std::to_string(n0) + " -> " + std::to_string(fx.size()) + " slots)");
      const std::string sc = S->sceneJson(48000, "");
      check(sc.find("\"ftrack\"") != std::string::npos, "the scene sends the rack to 421Thalamus as one device");
      R.run("fx.rackPanel");
      settle(0.2);
      check(rest::findSheet("rack") != nullptr, "the Rack window opens");
      S->undo();
      settle(0.1);
      check(S->trackValue(t).get("fx").size() == n0, "one undo puts the effects back");
      P.set("rack.presets", frame::Json(std::string("[{\"id\":\"p\",\"n\":\"Wide\",\"p\":{\"ch\":[{\"id\":\"a\",\"fx\":[{\"id\":\"q\",\"type\":\"chorus\",\"p\":{}}]},{\"id\":\"b\",\"fx\":[]}]}}]")));
      check(rest::rackAddPreset(*app, t, parse(P.text("rack.presets")).at(0)) && S->trackValue(t).get("fx").size() == n0 + 1,
            "Add a saved rack: a rack with its two chains at the end of the track");
      // the effects inside Serpent
      const dev::DeviceDef* se = dev::Catalog::get().fx("serp");
      const dev::Preset* tunnel = nullptr;
      for (auto& p : se->presets) if (p.id == "tunnelb") tunnel = &p;
      S->editTrack(t, "Add Serpent", [&](Value& tr) {
        std::vector<Value> L;
        for (size_t k = 0; k < tr.get("fx").size(); ++k) L.push_back(tr.get("fx").at(k));
        L.push_back(dev::newDevice(*se, "snake", *tunnel));
        tr = fm::objWith(tr, fm::key("fx"), fm::makeArr(std::move(L)));
        return true;
      });
      A->edited(true);
      settle(0.3);
      dev::DevicesDock* D = app->devicesDock();
      const std::string tid(S->trackValue(t).get("id").str());
      D->rackWindow(tid, "snake");
      settle(0.3);
      check(rest::findSheet("serpent") != nullptr, "a click on Serpent opens the window with the effects inside");
      const Value ch = D->fxList(tid, "snake", "ch");
      check(ch.size() == 1 && ch.at(0).get("fx").size() == 1, "it holds the phaser of the preset");
      if (ch.size()) {
        const Value inside = ch.at(0).get("fx").at(0), louder = fm::objWith(inside, fm::key("p"), fm::objWith(inside.get("p"), fm::key("mix"), Value::num(77)));
        check(D->setFxList(tid, "snake", "ch", fm::makeArr({fm::objWith(ch.at(0), fm::key("fx"), fm::makeArr({louder}))})), "a dial inside is turned");
        settle(0.8);
        const Value F = S->trackValue(t).get("fx");
        check(F.at(F.size() - 1).get("p").get("ch").at(0).get("fx").at(0).get("p").get("mix").num() == 77, "the song has it once the hand rests");
        check(rest::findSheet("serpent") != nullptr, "and the window is still open");
      }
    }
  }

  // ---- the Pitch tool's render stage and command
  {
    check(R.find("cpt.tool") != nullptr, "command cpt.tool");
    Value clip = parse("{\"id\":\"c1\",\"buf\":\"b\",\"off\":0,\"len\":3.8,\"dur\":1.9}");
    clip = rest::peSetShift(rest::peWithFound(clip, found), 1, 2);
    clipfx::Buf rec; rec.sr = sr; rec.ch = {mel, mel};
    const clipfx::ClipJob j = clipfx::parseClip(clip, 120);
    check(clipfx::needsRender(j), "a clip with a retuned note renders");
    const clipfx::Buf out = clipfx::renderClip(j, rec);
    const std::vector<float>& o = out.ch[0];
    const double p0 = pitchOf(o, sr, 0.1, 0.45), p1 = pitchOf(o, sr, 0.65, 1.0), p2 = pitchOf(o, sr, 1.2, 1.6);
    check(std::fabs(p1 - 74) < 0.35, "the retuned note sings D5 (" + std::to_string(p1) + ")");
    check(std::fabs(p0 - 69) < 0.2 && std::fabs(p2 - 67) < 0.2, "the notes around it keep their pitch (" + std::to_string(p0) + ", " + std::to_string(p2) + ")");
    double same = 0;
    for (size_t i = 0; i < (size_t)(0.4 * sr); ++i) same = std::max(same, (double)std::fabs(o[i] - mel[i]));
    check(same < 1e-6, "untouched audio stays as it was");
    R.run("cpt.tool");
    check(A->tool == ui::ArrangeScreen::Tool::Pitch && A->toolGesture != nullptr, "cpt.tool: the Pitch tool is on");
    R.run("cpt.tool");
    check(A->tool == ui::ArrangeScreen::Tool::Pointer, "and off again");
  }

  // ---- MIDI clock window, ports and follow
  {
    std::vector<std::vector<unsigned char>> got;
    rest::syncPorts().push_back({"Virtual out", [&got](const unsigned char* b, int n, int64_t) { got.emplace_back(b, b + n); }});
    check(R.find("midi.sync") != nullptr, "command midi.sync");
    R.run("midi.sync");
    settle(0.1);
    check(rest::findSheet("midisync") != nullptr, "the MIDI clock window opens");
    P.set("midi.sync.follow", frame::Json(true));
    R.run("midi.sync");   // the window again: settings applied through it
    if (A->playing()) A->stop();
    const double bpm0 = S->bpm;
    // a device that plays at 100 bpm: clock, then Start
    double t = 0;
    for (int i = 0; i < 48; ++i, t += 60.0 / 100 / 24) { unsigned char c = 0xF8; rest::syncInput("Virtual in", &c, 1, t); }
    { unsigned char c = 0xFA; rest::syncInput("Virtual in", &c, 1, t); }
    const int c = rest::syncFollowApply(*app);
    check(c != 0 && std::fabs(S->bpm - 100) < 0.05, "following: the song takes the other device's tempo (" + std::to_string(S->bpm) + ", was " + std::to_string(bpm0) + ")");
    check(A->playing(), "following: Start plays the song");
    { unsigned char c2 = 0xFC; rest::syncInput("Virtual in", &c2, 1, t + 0.1); }
    rest::syncFollowApply(*app);
    check(!A->playing(), "following: Stop stops it");
    { unsigned char sp[3] = {0xF2, 32, 0}; rest::syncInput("Virtual in", sp, 3, t + 0.2); }
    rest::syncFollowApply(*app);
    settle(0.05);
    P.set("midi.sync.follow", frame::Json(false));
    rest::syncPorts().clear();
  }

  // ---- Record computer audio (the test clock's recording: a second of tone per take)
  {
    check(R.find("rec.computer") != nullptr, "command rec.computer");
    const size_t n0 = S->tracks.size();
    R.run("rec.computer");
    A->engine().poll();
    settle(0.2);
    check(app->fileServices().recording() && A->engine().recordInput == "computer", "rec.computer records from the computer's sound (input \"computer\")");
    check(R.find("rec.computer")->checked(), "the command shows it is on");
    A->engine().beat(now);
    settle(0.5);
    R.run("rec.computer");
    for (int i = 0; i < 40 && app->fileServices().recording(); ++i) { A->engine().poll(); settle(0.05); }
    settle(0.2);
    const int ct = rest::computerTrack(*S);
    check(!app->fileServices().recording() && S->tracks.size() == n0 + 1 && ct >= 0 && S->tracks[(size_t)ct].name == "Computer audio",
          "Stop: a new track \"Computer audio\" holds the take");
    check(ct >= 0 && !S->tracks[(size_t)ct].clips.empty() && S->tracks[(size_t)ct].clips[0].name.rfind("Computer audio ", 0) == 0,
          "the clip is named with the time (" + (ct >= 0 && !S->tracks[(size_t)ct].clips.empty() ? S->tracks[(size_t)ct].clips[0].name : std::string()) + ")");
    int wavs = 0;
    std::error_code ec;
    for (auto& e : fs::directory_iterator(out + "/state/Computer recordings", ec)) wavs += e.path().extension() == ".wav" ? 1 : 0;
    check(wavs == 1, "a WAV of it in the Sample browser folder Computer recordings");
    check(A->engine().recordInput.empty() && app->fileServices().recInput.empty(), "the next recording uses the normal input again");
    R.run("rec.computer");
    A->engine().poll();
    settle(0.2);
    check(app->fileServices().recording() && A->selTrack == ct, "the next one records onto the same track");
    R.run("rec.computer");
    for (int i = 0; i < 40 && app->fileServices().recording(); ++i) { A->engine().poll(); settle(0.05); }
    settle(0.2);
    check(S->tracks.size() == n0 + 1 && S->tracks[(size_t)ct].clips.size() == 1 && S->tracks[(size_t)ct].lanes.size() == 2, "a second take over the first: two take lanes, the new one plays");
  }

  const double ms_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  app.reset();
  // ---- 421Thalamus itself (the null device on Linux): the computer's sound as an input, MIDI clock while a song plays
  if (engine) {
    song::Song s;
    std::string err;
    if (s.open(songPath, err)) {
      std::string dir = out + "/thal";
      fs::create_directories(dir);
      s.writeAudio(dir + "/audio", err);
      song::useThalamus(argv[0]);
      auto e = song::makeEngine();
      bool done = false, ok = false;
      e->load(s.sceneJson(48000, dir + "/audio"), dir, [&](bool o, std::string) { done = true; ok = o; });
      for (int i = 0; i < 600 && !done; ++i) { e->poll(); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
      check(done && ok, "421Thalamus loads the song");
      std::string ans;
      e->send("{\"cmd\":\"input\",\"on\":true,\"uid\":\"computer\"}", [&](const std::string& a) { ans = a; });
      for (int i = 0; i < 200 && ans.empty(); ++i) { e->poll(); std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
      check(ans.find("\"ok\":true") != std::string::npos && ans.find("Computer audio") != std::string::npos, "421Thalamus opens the computer's sound as its input (" + ans.substr(0, 120) + ")");
      ans.clear();
      e->send("{\"cmd\":\"input\",\"on\":false}", [&](const std::string& a) { ans = a; });
      for (int i = 0; i < 200 && ans.empty(); ++i) { e->poll(); std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
      e->syncOut(true, true, true, 25);
      std::vector<song::Engine::SyncMsg> ev;
      e->play(0);
      const auto t0 = std::chrono::steady_clock::now();
      bool again = false;  // task SPB: a reload in the middle (what mute does): the clock goes on, no Stop, no jump
      while (std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(1500)) {
        if (!again && std::chrono::steady_clock::now() - t0 > std::chrono::milliseconds(700)) { again = true; e->load(s.sceneJson(48000, dir + "/audio"), dir, [](bool, std::string) {}); }
        e->poll(); e->syncDrain(ev); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
      e->stop();
      std::this_thread::sleep_for(std::chrono::milliseconds(150));
      e->syncDrain(ev);
      int clocks = 0, qf = 0, start = 0, stop = 0, cont = 0;
      std::vector<int64_t> at;
      for (auto& m : ev) {
        if (m.bytes.empty()) continue;
        if (m.bytes[0] == 0xF8) { ++clocks; at.push_back(m.ns); }
        if (m.bytes[0] == 0xF1) ++qf;
        if (m.bytes[0] == 0xFA) ++start;
        if (m.bytes[0] == 0xFC) ++stop;
        if (m.bytes[0] == 0xFB) ++cont;
      }
      double mean = 0;
      if (at.size() > 10) mean = (at.back() - at[5]) / 1e9 / (double)(at.size() - 6);
      const double want = 60.0 / s.bpm / 24;
      check(cont == 0, "the clock goes on through a reload while playing (" + std::to_string(cont) + " jumps)");
      check(start == 1 && stop == 1, "421Thalamus sends Start with Play and Stop with Stop (" + std::to_string(start) + "/" + std::to_string(stop) + ")");
      check(clocks > 30 && std::fabs(mean - want) < want * 0.05, "the clock at the song's tempo: " + std::to_string(clocks) + " clocks, every " +
            std::to_string(mean * 1000).substr(0, 5) + " ms (want " + std::to_string(want * 1000).substr(0, 5) + ")");
      check(qf > 60, "MIDI Time Code quarter frames (" + std::to_string(qf) + ")");
      e->syncOut(false, true, false, 25);
    } else check(false, "the song opens for 421Thalamus (" + err + ")");
  }

  std::printf("%d checks, %d failed, %.1f s\n", gChecks, gFails, ms_ / 1000);
  return gFails ? 1 : 0;
}
