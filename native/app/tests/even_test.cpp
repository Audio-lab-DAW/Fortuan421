// Fortuan Native: notes and waves true to their place at every zoom (Ilja, 23 Dec 2026).
//   fortuan_native_even_test --out DIR [--shots 1] [--time 1]     (exit 0 = every check passed)
// 16th notes over 8 bars in the arrangement at two pixels a point, from far out to far in: every note has to show with the
// same strength at its own place, and where notes are closer than two pixels they have to be one even tone.
// --time 1: how long zooming through a large song takes. --shots 1: pictures at some zooms and a run of frames.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "arrange/song_grid.h"
#include "arrange/song_overview.h"
#include "core/app_core.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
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

std::string track(int t, const char* name, const std::string& clips) {
  return (t ? "," : "") + ("{\"id\":\"t" + std::to_string(t) + "\",\"name\":\"" + name + "\",\"kind\":\"inst\",\"color\":\"#6fcf97\",\"vol\":0.8,\"pan\":0,\"inst\":{\"preset\":\"saw\"},\"fx\":[],\"sends\":{},\"lanes\":[],\"clips\":[" + clips + "]}");
}
std::string clip(int t, int c, const std::string& notes) {
  return (c ? "," : "") + ("{\"id\":\"c" + std::to_string(t) + "_" + std::to_string(c) + "\",\"name\":\"Closed hat\",\"start\":" + std::to_string(c * 32) + ",\"len\":32,\"off\":0,\"notes\":[" + notes + "]}");
}
std::string note(bool first, double s, double l, int p) {
  char b[96];
  std::snprintf(b, sizeof b, "%s{\"s\":%.5f,\"l\":%.5f,\"p\":%d,\"v\":0.8}", first ? "" : ",", s, l, p);
  return b;
}
// a track of straight 16ths, one that leaves out every fourth, one with chords, one with slow hits
std::string hats() {
  std::string rows[4];
  for (int c = 0; c < 8; ++c) {
    std::string n[4];
    for (int i = 0; i < 128; ++i) {
      n[0] += note(n[0].empty(), i * 0.25, 0.12, 42);
      if (i % 4 != 1) n[1] += note(n[1].empty(), i * 0.25, 0.12, 42);
      n[2] += note(n[2].empty(), i * 0.25, 0.2, 48 + (i * 5) % 12);
      if (i % 8 == 0) n[3] += note(n[3].empty(), i * 0.25, 0.05, 36);
    }
    for (int t = 0; t < 4; ++t) rows[t] += clip(t, c, n[t]);
  }
  std::string all;
  for (int t = 0; t < 4; ++t) all += track(t, "Closed hat", rows[t]);
  return "{\"bpm\":140,\"master\":-3,\"tracks\":[" + all + "],\"pauto\":{}}";
}
// 40 tracks with 16 clips of 8 bars, 256 notes each: 160 000 notes
std::string large() {
  std::string all;
  for (int t = 0; t < 40; ++t) {
    std::string cl;
    for (int c = 0; c < 16; ++c) {
      std::string n;
      for (int i = 0; i < 256; ++i) n += note(!i, i * 0.125, 0.1, t % 2 ? 42 : 40 + (i * 7 + t) % 24);
      cl += clip(t, c, n);
    }
    all += track(t, "Part", cl);
  }
  return "{\"bpm\":140,\"master\":-3,\"tracks\":[" + all + "],\"pauto\":{}}";
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "even-out";
  bool shots = false, timing = false;
  for (int i = 1; i + 1 < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    if (a == "--shots") shots = argv[i + 1][0] == '1';
    if (a == "--time") timing = argv[i + 1][0] == '1';
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  TestHost host;
  host.dir = out + "/state";
  const float K = 2;
  const int W = 1400, H = 1000;
  auto save = [&](const std::string& name, const std::string& text) {
    const std::string f = out + "/" + name + ".421";
    song::Song song;
    fm::Value v;
    std::string err;
    fm::json::read(text, v, err);
    song.openValue(v, name);
    if (!song.save(f, err)) std::printf("%s\n", err.c_str());
    return f;
  };
  AppCore app(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(int(W * K), int(H * K), SkColorSpace::MakeSRGB()));
  double now = 0;
  auto draw = [&](bool all) { app.draw(surf->getCanvas(), int(W * K), int(H * K), K, now, all); };
  auto settle = [&](double s) { for (double t = 0; t < s; t += 1 / 60.0) { now += 1 / 60.0; if (app.needsFrame(now)) { draw(false); app.frameDone({2, -1, 16}); } } };
  auto shot = [&](const std::string& n) {
    SkPixmap pm;
    SkFILEWStream f((out + "/" + n + ".png").c_str());
    SkPngEncoder::Options o;
    o.fZLibLevel = 1;
    if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, o);
  };
  settle(0.2);
  check(app.openSong(save("hats", hats())), "the song opens");
  settle(0.6);
  ui::ArrangeScreen* A = app.arrangement();
  auto look = [&](double x0, double ppb) {
    A->view().x0 = x0;
    A->view().ppb = ppb;
    A->viewChanged();
    now += 1 / 60.0;
    draw(true);
  };
  // the light of a row of pixels through the notes of a track, without what lies under them
  auto light = [&](int ti, std::vector<float>& v) {
    const SkRect r = A->timeline()->clipRect(ti, 0), w = A->timeline()->winRect();
    const float top = r.top() + 19, bot = r.bottom() - 3, at = w.top() + (top + bot) / 2;
    SkPixmap pm;
    surf->peekPixels(&pm);
    v.assign((size_t)(W * K), 0);
    for (int x = 0; x < int(W * K); ++x) v[(size_t)x] = float(SkColorGetG(pm.getColor(x, int(at * K)))) - float(SkColorGetG(pm.getColor(x, int((at + 7) * K))));
  };
  auto sum = [](const std::vector<float>& v, double a, double b) {  // the light between two places, parts of pixels too
    double s = 0;
    for (int x = std::max(0, (int)std::floor(a)); x < b && x < (int)v.size(); ++x) s += v[(size_t)x] * (std::min(b, x + 1.0) - std::max(a, (double)x));
    return s;
  };

  ui::songGridLook.bright = 0;  // the song's grid shines through the notes
  double worstPlace = 0, worstStrength = 0, worstTone = 0, atPlace = 0, atStrength = 0, atTone = 0;
  std::vector<float> v;
  for (double ppb = 1.6; ppb < 60; ppb *= 1.037) {
    look(0.31, ppb);
    light(0, v);
    const double step = 0.25 * ppb * K, left = A->timeline()->winRect().left() * K;
    auto X = [&](double beat) { return left + A->timeline()->xOf(beat) * K; };
    const double limit = std::min<double>((A->timeline()->winRect().right() - 30) * K, X(31));
    std::vector<double> s, m;
    if (step < 2) {  // one tone: each pixel like the next
      double lo = 1e9, hi = -1e9;
      for (int x = (int)X(3); x < limit - 6; ++x) { lo = std::min<double>(lo, v[(size_t)x]); hi = std::max<double>(hi, v[(size_t)x]); }
      const double e = (hi - lo) / std::max(1.0, (hi + lo) / 2);
      if (e > worstTone) { worstTone = e; atTone = step; }
      continue;
    }
    if (step < 4) continue;
    for (int i = 4; X(i * 0.25 + 0.25) < limit; ++i) {
      const double a = X(i * 0.25 - 0.065), b = a + step, t = sum(v, a, b);  // from the middle of the gap before to the one after
      double c = 0;
      for (int x = (int)std::floor(a); x < b; ++x) c += v[(size_t)x] * (std::min(b, x + 1.0) - std::max(a, (double)x)) * ((std::min(b, x + 1.0) + std::max(a, (double)x)) / 2);
      s.push_back(t);
      m.push_back(t > 0 ? c / t - X(i * 0.25 + 0.06) : step);
    }
    double mean = 0;
    for (double q : s) mean += q / s.size();
    for (double q : s) if (std::fabs(q / mean - 1) > worstStrength) { worstStrength = std::fabs(q / mean - 1); atStrength = step; }
    for (double q : m) if (std::fabs(q) > worstPlace) { worstPlace = std::fabs(q); atPlace = step; }
  }
  auto num = [](double q) { char b[32]; std::snprintf(b, sizeof b, "%.2f", q); return std::string(b); };
  check(worstPlace < 0.3, "every 16th note stands at its place: at most " + num(worstPlace) + " pixels off (notes " + num(atPlace) + " pixels apart)");
  check(worstStrength < 0.12, "every 16th note is as strong as the others: at most " + num(worstStrength * 100) + " % apart (notes " + num(atStrength) + " pixels apart)");
  check(worstTone < 0.12, "notes closer than two pixels are one even tone: at most " + num(worstTone * 100) + " % apart (notes " + num(atTone) + " pixels apart)");

  // slowly zooming out: a slow hit (every 2 beats) never vanishes and never jumps in strength
  double weakest = 1e9, strongest = 0;
  for (double ppb = 3; ppb < 12; ppb *= 1.021) {
    look(0.31, ppb);
    light(3, v);
    const double left = A->timeline()->winRect().left() * K;
    for (int i = 1; i < 14; ++i) {
      const double a = left + A->timeline()->xOf(i * 2) * K;
      const double t = sum(v, a - 2, a + 4);
      weakest = std::min(weakest, t);
      strongest = std::max(strongest, t);
    }
  }
  check(weakest > 0.6 * strongest, "short hits stay as visible as each other at every zoom (" + num(weakest / strongest) + ")");

  ui::songGridLook.bright = 50;
  if (shots) {
    for (double ppb : {2.6, 3.4, 5.1, 7.3, 14.0}) { look(0, ppb); shot("hats-" + num(ppb)); }
    fs::create_directories(out + "/zoom");
    for (int i = 0; i < 100; ++i) { look(0, 2.2 * std::pow(9.0, 0.5 - 0.5 * std::cos(i / 99.0 * 3.14159265))); char b[32]; std::snprintf(b, sizeof b, "zoom/%03d", i); shot(b); }
  }
  // a recording with short clicks: every click shows in its waveform at every zoom
  {
    song::Song* N = A->song();
    const int sr = 48000;
    std::vector<float> L((size_t)(sr * 60 / 140.0 * 64)), R;
    for (int i = 0; i < 64; ++i) for (int k = 0; k < 60; ++k) if (const size_t q = (size_t)(i * sr * 60 / 140.0) + 9000 + (size_t)k; q < L.size()) L[q] = k % 2 ? 0.8f : -0.8f;
    R = L;
    std::string err;
    N->writeAudio(out + "/state/audio", err);
    const std::string buf = N->addAudio(L, R, sr, err), id = buf.empty() ? "" : N->addAudioClip(-1, buf, 0, "Clicks");
    A->edited(true);
    settle(0.3);
    int ti = -1, ci = -1;
    N->findClip(id, ti, ci);
    check(ti >= 0, "a recording with clicks " + err);
    if (ti >= 0) {
      double least = 1e9, most = 0;
      A->view().y0 += A->timeline()->clipRect(ti, ci).top() - 60;
      int frames = 0;
      for (double ppb = 6; ppb < 200; ppb *= 1.043, ++frames) {
        look(0.013 * frames, ppb);
        const SkRect r = A->timeline()->clipRect(ti, ci), w = A->timeline()->winRect();
        const float y = w.top() + r.top() + 16 + (r.height() - 19) * 0.32f;  // above the loudness, through the peaks
        SkPixmap pm;
        surf->peekPixels(&pm);
        for (int i = 1; i < 60; ++i) {
          const double at = (w.left() + A->timeline()->xOf(i + 9000 / (sr * 60 / 140.0))) * K;
          if (at > (w.right() - 40) * K || at < (w.left() + 8) * K) continue;
          double top = 0;
          for (int x = (int)at - 3; x <= (int)at + 3; ++x) top = std::max(top, double(SkColorGetG(pm.getColor(x, int(y * K)))) - double(SkColorGetG(pm.getColor((int)at - 9, int(y * K)))));
          least = std::min(least, top);
          most = std::max(most, top);
        }
      }
      check(most > 10 && least > 0.6 * most, "every click shows in the waveform at every zoom (" + num(least) + " to " + num(most) + ")");
      if (shots) { look(0, 20); shot("clicks"); }
    }
  }
  if (timing) {
    using clk = std::chrono::steady_clock;
    check(app.openSong(save("large", large())), "the large song opens");
    settle(0.6);
    auto run = [&](const char* what, double from, double to, int n, bool scroll) {
      std::vector<double> ms;
      for (int i = 0; i < n; ++i) {
        const double ppb = from * std::pow(to / from, i / double(n - 1));
        A->view().x0 = scroll ? i * 0.7 : 0; A->view().ppb = ppb;
        A->viewChanged();
        A->timeline()->invalidate();
        now += 1 / 60.0;
        const auto t0 = clk::now();
        draw(false);
        ms.push_back(std::chrono::duration<double, std::milli>(clk::now() - t0).count());
      }
      std::sort(ms.begin(), ms.end());
      double mean = 0;
      for (double q : ms) mean += q / ms.size();
      std::printf("time %-28s mean %.2f ms, median %.2f, 95 %% %.2f, longest %.2f\n", what, mean, ms[ms.size() / 2], ms[ms.size() * 95 / 100], ms.back());
    };
    run("first", 3, 3, 3, false);
    run("zoom 3..30 in 60 frames", 3, 30, 60, false);
    run("zoom 30..3 in 60 frames", 30, 3, 60, false);
    run("slow zoom 6..12, 120 frames", 6, 12, 120, false);
    run("scroll at 3", 3, 3, 60, true);
    run("scroll at 12", 12, 12, 60, true);
    auto pass = [&](const char* what) {
      double t = 0; int n = 0;
      for (int i = 0; i < 40; ++i) { now += 1 / 60.0; if (!app.needsFrame(now)) continue; const auto t0 = clk::now(); draw(false); t += std::chrono::duration<double, std::milli>(clk::now() - t0).count(); ++n; app.frameDone({2, -1, 16}); }
      std::printf("time %-28s %d frames, mean %.2f ms\n", what, n, n ? t / n : 0);
    };
    app.key({true, false, Key::O, kShift});
    pass("into the overview");
    if (shots) shot("overview");
    app.key({true, false, Key::Escape, 0});
    pass("and back");
  }
  std::printf("%s (%d failed)\n", gFails ? "FAILED" : "all passed", gFails);
  return gFails ? 1 : 0;
}
