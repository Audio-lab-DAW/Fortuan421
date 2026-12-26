// Fortuan Native (task NUI stage 16): files, export and recording checks.
//   fortuan_native_files_test --out DIR [--song FILE]       (exit 0 = every check passed; PNGs and exported files in DIR)
// Codecs (FLAC / WAV round trips, MP3 frames), loudness (BS.1770 on a sine), the export's post-processing, new audio in a
// saved .421, the Export window driven with pointer clicks (test clock: the engine's bounce writes a tone), stems, Save
// As, recording (test clock takes), the Electron hand-over folder. Builds with FN_ENGINE also render Fractals through
// the linked 421Thalamus (--engine).
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <thread>

#include "cmds/more_commands.h"
#include "tests/sound_samples.h"
#include "core/app_core.h"
#include "files/audio.h"
#include "arrange/takes.h"
#include "devices/catalog.h"
#include "devices/dock.h"
#include "devices/mouth_kit.h"
#include "devices/song_link.h"
#include "core/ui/live_sign.h"
#include "files/files.h"
#include "files/voice_in.h"
#include "json.h"
#include "value.h"
#include "pianoroll/midi_file.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "pianoroll/piano_roll.h"
#include "platform/fontmgr.h"
#include "samples/library.h"
#include "song/engine.h"
#include "song/song.h"
#include "zip.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
struct TestHost : Host {
  std::string dir, nextSave;
  std::vector<std::string> nextOpen;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done(nextOpen); }
  void saveFileDialog(const std::string& suggested, std::function<void(std::string)> done) override {
    done(nextSave.empty() ? dir + "/" + fs::path(suggested).filename().string() : nextSave);
  }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

files::Pcm sine(double hz, double amp, double secs, double sr = 48000, bool stereo = true) {
  files::Pcm p;
  p.sr = sr;
  size_t n = (size_t)(secs * sr);
  p.L.resize(n);
  for (size_t i = 0; i < n; ++i) p.L[i] = (float)(amp * std::sin(2 * 3.14159265358979323846 * hz * (double)i / sr));
  if (stereo) p.R = p.L;
  return p;
}
double maxDiff(const files::Pcm& a, const files::Pcm& b) {
  double d = 0;
  for (size_t i = 0; i < std::min(a.L.size(), b.L.size()); ++i) d = std::max(d, (double)std::fabs(a.L[i] - b.L[i]));
  for (size_t i = 0; i < std::min(a.R.size(), b.R.size()); ++i) d = std::max(d, (double)std::fabs(a.R[i] - b.R[i]));
  return d;
}
double rms(const files::Pcm& p) {
  double s = 0;
  for (float v : p.L) s += (double)v * v;
  return p.L.empty() ? 0 : std::sqrt(s / (double)p.L.size());
}
std::string fmt(double v) { char b[32]; std::snprintf(b, sizeof b, "%.2f", v); return b; }
}  // namespace

int main(int argc, char** argv) {
  std::string out = "files-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  bool engine = false;
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--out" && i + 1 < argc) out = argv[++i];
    else if (a == "--song" && i + 1 < argc) songPath = argv[++i];
    else if (a == "--engine") engine = true;
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");

  // ---- codecs
  {
    files::Pcm a = sine(441, 0.5, 1.0);
    for (int bits : {16, 24}) {
      std::string flac = files::encodeFlac(a, bits), wav;
      files::Pcm b;
      std::string err;
      bool ok = files::readAudioBytes(flac, b, err);
      double lsb = 1.0 / std::ldexp(1.0, bits - 1);
      check(ok && b.frames() == a.frames() && b.channels() == 2 && maxDiff(a, b) <= 2.5 * lsb,
            "FLAC " + std::to_string(bits) + " bit reads back through dr_flac (max diff " + std::to_string(maxDiff(a, b) / lsb) + " LSB)");
      files::WriteOpts wo;
      wo.bits = bits;
      files::encodeAudio(a, wo, wav, err);
      check(flac.size() < wav.size() * 0.8, "FLAC " + std::to_string(bits) + " bit is smaller than WAV (" + std::to_string(flac.size()) + " vs " + std::to_string(wav.size()) + ")");
    }
    for (double sr : {8000., 22050., 44100., 48000., 96000., 192000., 37800.}) {  // macOS decodes nothing when the blocks don't say the rate
      files::Pcm r = a, b;
      r.sr = sr;
      std::string err;
      const std::string f = files::encodeFlac(r, 24);
      const size_t at = 4 + 4 + 34;  // the first block, after the file's head
      check((uint8_t)f[at] == 0xFF && (f[at + 2] & 15) != 0 && files::readAudioBytes(f, b, err) && b.sr == sr && b.frames() == r.frames(),
            "FLAC at " + std::to_string((int)sr) + " Hz: every block says the rate, and it reads back");
    }
    {  // Best: smaller than Fast, the same samples; odd lengths, two channels alike, two that differ, a loud one that jumps
      std::mt19937 g(7);
      std::uniform_real_distribution<float> n(-1, 1);
      std::string err;
      for (int kind = 0; kind < 4; ++kind) for (int bits : {16, 24}) {
        files::Pcm m;
        for (int i = 0; i < 4096 * 5 + 777 + kind; ++i) {
          const float s = 0.5f * std::sin(i * 0.031f) + 0.02f * n(g) * (i / 700 % 3);
          m.L.push_back(kind == 2 ? n(g) : kind == 3 ? (i / 50 % 2 ? 0.9999f : -1.f) : s);
          m.R.push_back(kind == 0 ? s * 0.98f : kind == 3 ? -m.L.back() : 0.3f * n(g));
        }
        files::WriteOpts wo;
        wo.format = files::Format::Flac; wo.bits = bits;
        std::string best, fast;
        files::Pcm b, f;
        files::encodeAudio(m, wo, best, err);
        wo.flacBest = false;
        files::encodeAudio(m, wo, fast, err);
        const bool ok = files::readAudioBytes(best, b, err) && files::readAudioBytes(fast, f, err);
        check(ok && b.L == f.L && b.R == f.R && b.frames() == m.frames() && maxDiff(m, b) <= 2.5 / std::ldexp(1.0, bits - 1) && best.size() <= fast.size(),
              "FLAC Best " + std::to_string(bits) + " bit, sound " + std::to_string(kind) + ": the same samples in " + std::to_string(best.size()) + " bytes, Fast takes " + std::to_string(fast.size()));
      }
      files::WriteOpts wo;
      wo.format = files::Format::Flac; wo.dither = false;
      std::string x, y;
      files::encodeAudio(a, wo, x, err);
      wo.seed = 99;
      files::encodeAudio(a, wo, y, err);
      check(x == y, "FLAC without dither: no random numbers in it");
      wo.dither = true;
      files::encodeAudio(a, wo, x, err);
      check(x != y, "FLAC with dither");
    }
    files::Pcm silent;
    silent.sr = 44100;
    silent.L.assign(10000, 0.f);
    files::Pcm sb;
    std::string err;
    check(files::readAudioBytes(files::encodeFlac(silent, 16), sb, err) && sb.frames() == 10000 && sb.channels() == 1, "FLAC mono silence (constant subframes)");
    for (int bits : {16, 24, 32}) {
      files::WriteOpts wo;
      wo.bits = bits;
      wo.dither = false;
      std::string w;
      files::encodeAudio(a, wo, w, err);
      files::Pcm b;
      bool ok = files::parseWav(w, b, err);
      check(ok && b.frames() == a.frames() && maxDiff(a, b) < (bits == 32 ? 1e-7 : 1.0 / std::ldexp(1.0, bits - 1)), "WAV " + std::to_string(bits) + " bit round trip");
    }
    files::WriteOpts mo;
    mo.format = files::Format::Mp3;
    std::string mp3;
    bool ok = files::encodeAudio(a, mo, mp3, err);
    check(ok && mp3.size() > 30000 && mp3.size() < 50000 && (uint8_t)mp3[0] == 0xFF && ((uint8_t)mp3[1] & 0xE0) == 0xE0,
          "MP3 320 kbit/s: frames with a sync word, about 40 KB a second (" + std::to_string(mp3.size()) + ")");
    {  // and back: length, level and pitch of the tone, also behind an ID3 tag; the Sample browser reads the same file
      files::Pcm b;
      const bool rd = files::readAudioBytes(mp3, b, err);
      files::Pcm mid = b, want = a;
      if (rd && b.frames() > 40000) { mid.L.assign(b.L.begin() + 8000, b.L.begin() + 40000); want.L.assign(a.L.begin() + 8000, a.L.begin() + 40000); }
      int cross = 0;
      for (size_t i = 1; i < mid.L.size(); ++i) cross += mid.L[i - 1] < 0 && mid.L[i] >= 0;
      check(rd && b.sr == 48000 && b.channels() == 2 && std::fabs((double)b.frames() - a.frames()) < 3000 && std::fabs(rms(mid) - rms(want)) < 0.003 && std::abs(cross - 294) <= 1,
            "MP3 reads back: " + std::to_string(b.frames()) + " frames, level " + fmt(rms(mid)) + ", " + std::to_string(cross) + " cycles " + err);
      std::string tag("ID3\x03\x00\x00\x00\x00\x00\x0a", 10);
      files::Pcm c;
      check(files::readAudioBytes(tag + std::string(10, '\0') + mp3, c, err) && c.frames() == b.frames(), "MP3 behind an ID3 tag");
      check(!files::readAudioBytes(std::string("ID3") + std::string(40, 'x'), c, err) && !err.empty(), "a broken MP3 is refused with a sentence (" + err + ")");
      std::ofstream(out + "/tone.mp3", std::ios::binary) << mp3;
      smp::Pcm q;
      check(smp::isAudioFile("x/Loop.MP3") && smp::decodeFile(out + "/tone.mp3", q, 0.5, &err) && q.L.size() == 24000 && std::fabs((double)q.frames - b.frames()) < 2,
            "the Sample browser reads MP3, the first half second only " + err);
    }
    files::Pcm odd = sine(441, 0.5, 0.2, 96000);
    auto fromBase64 = [](const char* q) {
      std::string o;
      uint32_t acc = 0;
      int bits = 0;
      for (; *q && *q != '='; ++q) {
        const char* abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        acc = acc << 6 | (uint32_t)(std::strchr(abc, *q) - abc);
        if ((bits += 6) >= 8) o += (char)(acc >> (bits -= 8));
      }
      return o;
    };
    for (const std::string kind : {"ogg", "m4a"}) {
      const std::string s = fromBase64(kind == "ogg" ? kOggSample : kM4aSample);
      files::Pcm o;
      err.clear();
      const bool rd = files::readAudioBytes(s, o, err);
      int ups = 0;
      for (size_t i = 1; i < o.L.size(); ++i) ups += o.L[i - 1] < 0 && o.L[i] >= 0;
      check(rd && o.sr == 44100 && o.frames() == 22050 && o.R.size() == o.L.size() && std::abs(ups - 500) < 5, kind + " reads: " + std::to_string(o.frames()) + " frames, " + std::to_string(ups) + " cycles " + err);
      bool safe = true;  // cut or damaged anywhere: a sentence or less sound, never a crash
      for (size_t n = 4; n < s.size(); n += 97) {
        std::string cut = s.substr(0, n), hurt = s;
        hurt[n] = (char)~hurt[n];
        err.clear();
        safe &= files::readAudioBytes(cut, o, err) || !err.empty();
        err.clear();
        safe &= files::readAudioBytes(hurt, o, err) || !err.empty();
      }
      check(safe, "damaged " + kind + " files are refused with a sentence");
      std::ofstream(out + "/tone." + kind, std::ios::binary) << s;
      smp::Pcm q;
      err.clear();
      check(smp::isAudioFile("x/Loop." + kind) && smp::decodeFile(out + "/tone." + kind, q, 0.25, &err) && q.L.size() == 11025 && q.frames == 22050, "the Sample browser reads " + kind + ", the first quarter second only " + err);
    }
    bool refused = !files::encodeAudio(odd, mo, mp3, err);
    check(refused && !err.empty(), "MP3 refuses 96 kHz with a sentence (" + err + ")");
  }

  // ---- loudness and post-processing
  {
    files::Pcm s = sine(997, 0.1, 5.0);
    files::Loudness l = files::measure(s);
    // EBU Tech 3341 case 1: a stereo 1 kHz sine at -23 dBFS in each channel reads -23 LUFS
    check(std::fabs(l.integrated - (-20.0)) < 0.1, "BS.1770: a -20 dBFS 997 Hz sine on both channels reads -20 LUFS (" + fmt(l.integrated) + ")");
    check(std::fabs(l.samplePeak + 20) < 0.05 && std::fabs(l.truePeak + 20) < 0.3, "peaks of the sine: -20 dBFS, true peak -20 (" + fmt(l.truePeak) + ")");
    files::PostOpts po;
    po.lufsTarget = -14;
    files::PostReport r = files::postProcess(s, po);
    check(std::fabs(r.after.integrated + 14) < 0.3 && std::fabs(r.gainDb - 6) < 0.3, "loudness target -14 LUFS: +6 dB (" + fmt(r.after.integrated) + ")");
    files::Pcm hot = sine(1000, 1.4, 3.0);
    files::PostOpts lim;
    lim.ceiling = -1;
    files::PostReport r2 = files::postProcess(hot, lim);
    check(r2.after.truePeak <= -0.85 && r2.limitedDb < -3, "true-peak limiter: +3 dBFS comes out at or under -1 dBTP (" + fmt(r2.after.truePeak) + ", " + fmt(r2.limitedDb) + " dB)");
    files::Pcm n = sine(997, 0.5, 2.0);
    files::PostOpts np;
    np.normalizePeak = -0.1;
    np.limiter = false;
    files::PostReport r3 = files::postProcess(n, np);
    check(std::fabs(r3.after.samplePeak + 0.1) < 0.02, "peak normalise to -0.1 dBFS (" + fmt(r3.after.samplePeak) + ")");
  }

  // ---- the app: Fractals open, export window, stems, save as, new audio, recording (test clock)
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
  auto settle = [&](double s = 0.5) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
  auto shot = [&](const std::string& name) {
    settle(0.3);
    app->draw(surf->getCanvas(), W, H, 1, now, true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  };
  std::function<ui::View*(ui::View*, const std::string&)> find = [&](ui::View* v, const std::string& t) -> ui::View* {
    if (v->hidden()) return nullptr;
    if (v->describe() == t) return v;
    for (auto& k : v->children()) if (ui::View* f = find(k.get(), t)) return f;
    return nullptr;
  };
  auto findAny = [&](const std::string& t) -> ui::View* {
    auto ls = app->ui().layers();
    for (auto it = ls.rbegin(); it != ls.rend(); ++it) if (ui::View* f = find(*it, t)) return f;
    return find(app->ui().root(), t);
  };
  auto click = [&](ui::View* v) {
    SkRect r = v->winRect();
    float z = app->ui().zoom();
    float x = r.centerX() * z, y = r.centerY() * z;
    app->pointer({PointerEvent::Move, x, y});
    app->pointer({PointerEvent::Down, x, y, 0, 1, 0});
    app->pointer({PointerEvent::Up, x, y, 0, 1, 0});
    frame();
  };
  auto until = [&](std::function<bool()> f, double secs) {
    for (double t = 0; t < secs && !f(); t += 1 / 60.0) { frame(); std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
    return f();
  };

  settle(0.2);
  check(app->openSong(songPath), "the song opens (" + songPath + ")");
  settle(0.5);
  ui::ArrangeScreen* A = app->arrangement();
  song::Song* S = A->song();
  check(S && !S->tracks.empty(), "it has tracks");
  auto& fr = app->frame();
  files::FileServices& FS = app->fileServices();

  // Save As: a .421 beside the state, with the arrangement picture inside
  host.nextSave = out + "/Saved As.421";
  check(fr.cmds.run("file.saveAs"), "Save As runs");
  check(fs::exists(out + "/Saved As.421") && S->path == out + "/Saved As.421", "Save As wrote the .421 and the song now lives there");
  check(A->tabText() == "Saved As", "the window and its tab say the new name, without the unsaved dot (" + A->tabText() + ")");
  {  // the work timer writes the time into the song every minute
    const double open = S->viewValue("work").get("o").num();
    A->stepExtras(app->ui().now() + 130);
    check(S->viewValue("work").get("o").num() >= open + 60 && !S->dirty(), "a saved song that only stays open for two minutes is still saved");
  }
  {
    std::ifstream f(out + "/Saved As.421", std::ios::binary);
    std::string bytes((std::istreambuf_iterator<char>(f)), {}), e;
    fm::zip::Reader z;
    std::string png;
    for (const char* n : {"preview/icon.png", "preview/wide.png"}) {
      bool ok = z.open(bytes, e) && z.get(n, 1 << 22, png, e);
      check(ok && png.size() > 1000 && png.compare(1, 3, "PNG") == 0, std::string("the .421 carries ") + n + " (" + std::to_string(png.size()) + " bytes)");
      if (ok) { std::ofstream p(out + "/" + fs::path(n).filename().string(), std::ios::binary); p << png; }
    }
    sk_sp<SkImage> pic = files::songPicture(out + "/Saved As.421", 612);
    check(pic && pic->width() == 612 && pic->height() == 344, "the start screen reads the wide picture out of the song's file");
    // the Finder / Explorer extensions read only the front of the file: mimetype, then the pictures
    size_t at = bytes.find("preview/icon.png");
    check(at != std::string::npos && at < 200, "the pictures come right after mimetype (" + std::to_string(at) + ")");
  }

  // task WLP: the Master map drawn for the whole song without playing (the test clock's bounce writes a tone)
  A->drawMapNow();
  for (int i = 0; i < 2000 && A->mapRendering; ++i) { settle(0.05); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }  // measured on a thread of its own
  {
    int lit = 0;
    for (int i = 0; i < A->master.cells(); ++i) lit += A->master.state(i) == ui::MasterMap::Measured && A->master.cell(i).pk > 0;
    check(!A->mapRendering && A->master.cells() > 0 && A->master.count(ui::MasterMap::Measured) == A->master.cells() && lit > 0,
          "the Map menu draws the whole song's map (" + std::to_string(A->mapRendering) + " " + std::to_string(A->master.cells()) + " cells, " + std::to_string(lit) + " lit)");
  }

  // Export window: rows, then the Export button (the save dialog gives a path), the test clock's bounce, the post-processing
  fr.prefs.set("export.format", frame::Json("flac"));
  fr.prefs.set("export.bitDepth", frame::Json("16"));
  fr.prefs.set("export.loudness", frame::Json("-14"));
  fr.prefs.set("export.range", frame::Json("loop"));
  S->setLoop(false, 0, 8);
  host.nextSave = out + "/Fractals export.flac";
  check(fr.cmds.run("file.export"), "File > Export… opens the Export window");
  settle(0.3);
  ui::View* go = findAny("Export…");
  check(go != nullptr, "the Export window has its Export button");
  shot("export-window");
  if (go) click(go);
  settle(0.1);
  { ui::View* sun = findAny("export sunrise"); check(sun && !sun->hidden(), "a sun rises while it exports"); }
  shot("export-sunrise");
  auto exportSign = [&] { return static_cast<ui::SignView*>(findAny("moving sign")); };
  { ui::SignView* s = exportSign(); check(s && !s->hidden() && s->value() < 1, "a cartouche winds while it exports"); }
  files::Exporter* ex = FS.exporter();
  check(ex && until([&] { return !ex->busy(); }, 20), "the export finishes");
  check(ex && ex->ok(), "the export went well (" + (ex ? ex->summary() : std::string()) + ")");
  {
    files::Pcm p;
    std::string err;
    bool ok = files::readAudio(out + "/Fractals export.flac", p, err);
    double secs = p.frames() / p.sr, want = 8 * 60.0 / S->bpm + 2;
    check(ok && std::fabs(secs - want) < 0.05, "the FLAC holds the loop plus the 2 s tail (" + fmt(secs) + " s, want " + fmt(want) + ")");
    files::Loudness l = files::measure(p);
    check(ok && std::fabs(l.integrated + 14) < 0.5, "and it was brought to -14 LUFS (" + fmt(l.integrated) + ")");
    check(fs::exists(out + "/Fractals export report.txt"), "a loudness report is beside it");
  }
  { ui::SignView* s = exportSign(); check(s && !s->hidden() && s->value() == 1, "it is wound to the end"); }
  shot("export-done");
  { ui::View* sun = findAny("export sunrise"); check(!sun || sun->hidden(), "and it is gone when the file is there"); }
  S = A->song();
  const long long seed0 = S->exportSeed();  // the old app wrote one into its songs: it counts here too
  fr.cmds.run("export.seed");
  check(S->exportSeed() != seed0 && frame::settingLive()["export.seed"].hint().find(std::to_string(S->exportSeed())) != std::string::npos, "New seed: kept in the song, " + frame::settingLive()["export.seed"].hint());
  const bool undone = S->undo();
  check(undone && S->exportSeed() == seed0, "New seed: one undo step (" + std::to_string(S->exportSeed()) + ", " + std::to_string(undone) + ")");
  ui::View* closeBtn = findAny("Close");
  if (closeBtn) click(closeBtn);
  settle(0.3);

  {  // the large choices, the check, Export again and the MIDI file
    host.nextSave = "";
    fr.prefs.set("export.preset", frame::Json("custom"));
    fr.cmds.run("file.export");
    settle(0.3);
    ui::View* club = findAny("Club");
    check(club && findAny("Streaming") && findAny("Archive") && findAny("Save as preset…") && findAny("Export…"), "Streaming, Club and Archive sit above the rows");
    if (club) click(club);
    check(fr.prefs.text("export.preset") == "club" && fr.prefs.text("export.loudness") == "-9", "Club picks the club preset");
    settle(0.3);
    shot("export-club");
    fr.prefs.set("export.format", frame::Json("mp3"));
    fr.prefs.set("export.midi", frame::Json(true));
    fr.prefs.set("export.range", frame::Json("loop"));
    ui::View* again = findAny("Export again");
    check(again != nullptr, "Export again is there after the first export");
    if (again) click(again);
    files::Exporter* ex = FS.exporter();
    check(ex && until([&] { return !ex->busy(); }, 30) && ex->ok(), "it exports without asking for a name (" + (ex ? ex->summary() : std::string()) + ")");
    check(fs::exists(out + "/Fractals export v2.mp3") && fs::exists(out + "/Fractals export.flac"), "as version 2, the first file stays");
    double bpm = 0;
    std::string mid;
    check(frame::readFile(out + "/Fractals export v2.mid", &mid) && !pr::readMidi(mid, &bpm).empty() && std::fabs(bpm - S->bpm) < 0.1, "with the notes as a MIDI file");
    if (ui::View* c = findAny("Close")) click(c);
    settle(0.3);
    fr.cmds.run("file.exportAgain");
    ex = FS.exporter();
    check(ex && ex->busy() && until([&] { return !ex->busy(); }, 30) && ex->ok() && fs::exists(out + "/Fractals export v3.mp3"), "the key makes version 3");
    if (ui::View* c = findAny("Close")) click(c);
    settle(0.3);
    fr.prefs.set("export.midi", frame::Json(false));
    fr.prefs.set("export.preset", frame::Json("custom"));

    song::Song q;
    fm::Value v;
    std::string e;
    fm::json::read(R"({"bpm":120,"master":-60,"tracks":[{"id":"a","kind":"audio","name":"Voice","solo":true,"clips":[{"id":"c","start":0,"len":4,"buf":"nofile"}]},
      {"id":"b","kind":"inst","name":"Pad","mute":true,"clips":[{"id":"d","start":0,"len":4,"notes":[]}]}]})", v, e);
    q.openValue(v, "q");
    files::ExportSettings es;
    auto l = files::exportCheck(q, es, 0, out);
    for (auto& x : l) std::printf("     check: %s\n", x.c_str());
    check(l.size() == 4 && l[0].find("Voice") != std::string::npos, "the check names solo, muted tracks, missing samples and a closed master");
    es.range = "playhead";
    check(files::exportCheck(q, es, 8, "").front() == "There is nothing after the playhead", "and an empty range");
    es = {};
    q.openValue(fm::objWithout(v, fm::key("master")), "q");
    es.limiter = false;
    check(files::exportCheck(q, es, 0, "").back().find("will clip") != std::string::npos, "and peaks that would clip");
    check(fs::path(files::nextVersion("/none/Song.wav")) == fs::path("/none/Song v2.wav") && fs::path(files::nextVersion("/none/Song v9.wav")) == fs::path("/none/Song v10.wav") && fs::path(files::nextVersion("/none/Rev7.wav")) == fs::path("/none/Rev7 v2.wav"),
          "version numbers count on");
  }

  // stems: one file per playing track, WAV 24
  fr.prefs.set("export.format", frame::Json("wav"));
  fr.prefs.set("export.bitDepth", frame::Json("24"));
  fr.prefs.set("export.loudness", frame::Json("off"));
  host.nextSave = out + "/Stems.wav";
  fr.cmds.run("file.exportStems");
  settle(0.2);
  if (ui::View* g = findAny("Export…")) click(g);
  ex = FS.exporter();
  check(ex && until([&] { return !ex->busy(); }, 60) && ex->ok(), "stems export finishes (" + (ex ? ex->summary() : std::string()) + ")");
  int playing = 0;
  for (auto& t : S->tracks) if (!t.bus && !t.mute && !t.clips.empty()) ++playing;
  int stems = 0;
  std::error_code ec;
  for (auto& e : fs::directory_iterator(out + "/Stems stems", ec)) stems += e.path().extension() == ".wav";
  check(stems == playing && ex && (int)ex->written().size() == playing + 1, "one stem per playing track (" + std::to_string(stems) + " of " + std::to_string(playing) + ")");
  {
    // the stem scene mutes every other track
    std::vector<std::string> only;
    for (auto& t : S->tracks) if (!t.bus && !t.clips.empty()) { only.push_back(t.id); break; }
    std::string sc = S->sceneJsonOnly(48000, "", only);
    check(sc.find("\"vol\":0,") != std::string::npos, "a stem's scene silences the other tracks");
  }
  if (ui::View* c = findAny("Close")) click(c);
  settle(0.2);

  // new audio: placed at the playhead on a new track, kept in the file after a save and a reopen
  {
    files::Pcm a = sine(330, 0.3, 1.5);
    files::WriteOpts wo;
    std::string err;
    files::writeAudio(out + "/placed.wav", a, wo, err);
    A->locate(4);
    A->selTrack = -1;
    const size_t before = S->tracks.size();
    check(FS.placeAudio(out + "/placed.wav", err), "an audio file is placed at the playhead (" + err + ")");
    S = A->song();
    check(S->tracks.size() == before + 1 && S->tracks.back().clips.size() == 1 && std::fabs(S->tracks.back().clips[0].start - 4) < 1e-9,
          "on a new audio track at beat 4");
    check(S->undo() && S->tracks.size() == before && S->redo() && S->tracks.size() == before + 1, "one undo step");
    std::string buf = S->tracks.back().clips[0].buf;
    check(S->save("", err), "the song saves with the new audio (" + err + ")");
    song::Song again;
    bool ok = again.open(out + "/Saved As.421", err);
    check(ok && again.audio.count(buf) && again.audio[buf].enc == "flac", "after reopening, the file lists the new audio part");
    int n = again.writeAudio(out + "/reopen-audio", err);
    files::Pcm back;
    bool rd = files::readAudio(out + "/reopen-audio/a_" + buf + ".wav", back, err);
    check(n >= 1 && rd && back.frames() == a.frames() && maxDiff(a, back) < 1e-4, "and its audio decodes to what was placed");
    // Melodyne's edits are found by the sound's name in the engine: the same in every run, whatever the work folder is called
    const std::string s1 = S->sceneJson(48000, out + "/one"), s2 = again.sceneJson(48000, out + "/reopen-audio"), nm = "\"src\":\"" + buf + "\"";
    check(s1.find(nm) != std::string::npos && s2.find(nm) != std::string::npos, "and keeps its name for ARA plug-ins after reopening");
  }

  // recording (test clock): R starts, R stops, the take lands on a new audio track at the start position
  {
    A->locate(8);
    A->selTrack = -1;
    const size_t before = S->tracks.size();
    fr.cmds.run("transport.record");
    check(until([&] { return FS.recording() && A->playing(); }, 2), "Record starts the take and plays");
    settle(0.5);
    fr.cmds.run("transport.record");
    check(until([&] { return !FS.recording(); }, 2), "Record again stops");
    S = A->song();
    check(S->tracks.size() == before + 1 && !S->tracks.back().clips.empty() && std::fabs(S->tracks.back().clips[0].start - 8) < 0.01,
          "the take is a clip on a new audio track where the recording started");
    // closing the app in the middle of a take keeps the take: it stops first, and the next Quit asks about the changes
    const size_t takes = S->tracks.size();
    A->selTrack = -1;
    fr.cmds.run("transport.record");
    check(until([&] { return FS.recording() && A->playing(); }, 2), "Record starts again");
    settle(0.5);
    check(!app->closeAsked(), "Quit while recording does not close the app yet");
    check(until([&] { return !FS.recording(); }, 2) && A->song()->tracks.size() == takes + 1, "Quit while recording: the take is kept");
    check(app->ui().dialogOpen(), "Quit while recording: then the question about saving");
    app->key({true, false, Key::Escape, 0});
    check(!app->ui().dialogOpen(), "Escape: the app stays open");
    S = A->song();
  }

  // ---- what Settings offers since 25 Dec 2026: Stop, bit depth, short fades at clip edges, clips that warp by themselves
  {
    auto set = [&](const char* k, frame::Json v) { fr.prefs.set(k, v); };
    std::string err;
    // Stop: back to where Play began, or stay
    A->locate(8);
    fr.cmds.run("transport.play");
    settle(0.5);
    fr.cmds.run("transport.play");
    settle(0.1);
    check(!A->playing() && A->cursor() == 8, "Stop: the next Play begins where the last one did");
    set("arrange.stop", frame::Json("stay"));
    fr.cmds.run("transport.play");
    settle(0.5);
    fr.cmds.run("transport.play");
    settle(0.1);
    const double at = A->cursor();
    check(at > 8.5 && at < 10 && A->playBeat() == at, "Where it stopped: the next Play goes on from there (" + fmt(at) + ")");
    fr.cmds.run("transport.play");
    settle(0.3);
    A->stop();
    check(A->cursor() == at, "a stop of the app's own leaves the start alone");
    fr.cmds.run("transport.play");
    settle(0.2);
    fr.cmds.run("transport.stop");
    fr.cmds.run("transport.stop");
    check(A->cursor() == 0, "Stop twice still goes to the song's start");
    set("arrange.stop", frame::Json("start"));

    // bit depth: 16 is what a 16-bit file holds, 32 keeps every bit through a save
    files::Pcm in = sine(317, 0.25, 0.4);
    for (size_t i = 0; i < in.L.size(); ++i) { in.L[i] = in.L[i] * 1.0000001f + 1e-7f; in.R[i] *= i % 1000 < 3 ? 5.f : 1.f; }
    std::map<std::string, std::string> kept;
    for (const char* bits : {"16", "24", "32"}) {
      set("rec.bits", frame::Json(bits));
      kept[bits] = S->addRecording(in.L, in.R, in.sr, err);
      check(S->addAudioClip(-1, kept[bits], 0, bits).size() > 0, std::string("a recording at ") + bits);
    }
    set("rec.bits", frame::Json("24"));
    check(S->audio[kept["16"]].enc == "flac" && S->audio[kept["24"]].enc == "flac" && S->audio[kept["32"]].enc == "f32z", "32 float is kept as floating point");
    files::Pcm live;
    check(files::readAudio(S->wavPath(kept["16"]), live, err), "the 16-bit take plays");
    bool whole = true;
    float off = 0;
    for (size_t i = 0; i < live.L.size(); ++i) { const float v = live.L[i] * 32768; whole &= v == std::round(v); off = std::max(off, std::fabs(live.L[i] - in.L[i])); }
    check(whole && off < 2.1f / 32768, "16 bits: every sample is a whole step, less than two steps away");
    check(S->save("", err), "saved " + err);
    song::Song again;
    check(again.open(out + "/Saved As.421", err) && again.writeAudio(out + "/bits-audio", err) > 0, "and opened again " + err);
    auto back = [&](const char* bits) { files::Pcm p; files::readAudio(out + "/bits-audio/a_" + kept[bits] + ".wav", p, err); return p; };
    const files::Pcm p16 = back("16"), p24 = back("24"), p32 = back("32");
    check(p16.L == live.L && p16.R == live.R, "16 bits: what comes back is what played");
    check(p32.L == in.L && p32.R == in.R, "32 float: every bit comes back, also above 0 dB");
    check(p24.L.size() == in.L.size() && p24.L != in.L && maxDiff(p24, files::Pcm{in.L, p24.R, in.sr}) < 3e-7, "24 bits: as before");

    // short fades at the edges of new clips
    auto sceneOf = [&] { std::string e; fm::Value v; fm::json::read(S->sceneJson(48000, S->audioDir()), v, e); return v.get("nodes"); };
    auto fades = [&](const std::string& id) {  // what the engine gets for this clip: fade in, fade out in ms
      const fm::Value N = sceneOf();
      for (size_t i = 0; i < N.size(); ++i) {
        const fm::Value a = N.at(i).get("aclips");
        for (size_t k = 0; k < a.size(); ++k)
          if (a.at(k).get("id").str() == id) return fmt(a.at(k).get("fi").isNum() ? a.at(k).get("fi").num() * 1000 : 0) + " " + fmt(a.at(k).get("fo").isNum() ? a.at(k).get("fo").num() * 1000 : 0);
      }
      return std::string("none");
    };
    const files::Pcm tone = sine(200, 0.4, 4);  // 8 beats at 120
    S->setBpm(120);
    const std::string file = S->addAudio(tone.L, tone.R, tone.sr, err);
    int on = -1;
    const std::string c1 = S->addAudioClip(-1, file, 0, "tone", &on);
    check(fades(c1) == fmt(0) + " " + fmt(5), "a whole file: its beginning is untouched, its end is safe: " + fades(c1));
    check(S->splitClips({c1}, 3), "split");
    std::vector<std::string> part;
    for (auto& c : S->tracks[(size_t)on].clips) part.push_back(c.id);
    check(part.size() == 2 && fades(part[0]) == fmt(0) + " " + fmt(0) && fades(part[1]) == fmt(0) + " " + fmt(5), "a split alone changes nothing in the sound: " + fades(part[0]) + " | " + fades(part[1]));
    S->moveClips({{part[1], 6, on}}, false, false);
    check(fades(part[0]) == fmt(0) + " " + fmt(5) && fades(part[1]) == fmt(2) + " " + fmt(5), "pulled apart: both cuts fade: " + fades(part[0]) + " | " + fades(part[1]));
    S->setFades(part[1], 1, 0, false);
    check(fades(part[1]) == fmt(500) + " " + fmt(5), "a fade of one's own stays as it is: " + fades(part[1]));
    check(S->setEdgeFades(part, false) && fades(part[0]) == fmt(0) + " " + fmt(0) && S->undoLabel() == "No short fades at the edges", "switched off for these clips");
    check(S->setEdgeFades(part, true) && fades(part[0]) == fmt(0) + " " + fmt(5), "and on");
    const std::string take = S->addAudioClip(on, S->addRecording(tone.L, tone.R, tone.sr, err), 40, "take");
    check(fades(take) == fmt(2) + " " + fmt(5), "a recording fades at its own ends too: " + fades(take));
    set("arrange.edgeFades", frame::Json(false));
    const std::string plain = S->addAudioClip(on, file, 60, "plain");
    S->setClipEdges(plain, 61, 3, false);
    check(fades(plain) == fmt(0) + " " + fmt(0), "with the setting off, and in older songs: hard edges as before");
    set("arrange.edgeFades", frame::Json(true));

    // new clips warp by themselves
    auto beatFile = [&](double bpm, double secs, double first, const std::string& name) {  // kick on every beat, a hat between
      files::Pcm a;
      a.sr = 48000;
      a.L.assign((size_t)std::lround(secs * a.sr), 0.f);
      uint32_t seed = 7;
      for (int k = 0;; ++k) {
        const double t = first + k * 30 / bpm;
        const size_t i0 = (size_t)std::lround(t * a.sr);
        if (i0 >= a.L.size()) break;
        for (size_t i = i0; i < a.L.size() && i < i0 + 7000; ++i) {
          const double x = (double)(i - i0) / a.sr;
          seed = seed * 1664525u + 1013904223u;
          a.L[i] += k % 2 ? 0.2f * (float)std::exp(-x * 90) * ((float)(seed >> 8) / 8388608.f - 1) : 0.8f * (float)(std::exp(-x * 22) * std::sin(6.2832 * (50 * x + 6 * (1 - std::exp(-x * 40)))));
        }
      }
      a.R = a.L;
      files::WriteOpts wo;
      files::writeAudio(out + "/" + name + ".wav", a, wo, err);
      return out + "/" + name + ".wav";
    };
    auto newest = [&]() -> const song::Clip& { return A->song()->tracks[(size_t)A->selTrack].clips.back(); };
    const std::string loop = beatFile(100, 4.8, 0, "Beat");
    A->selTrack = -1;
    A->locate(0);
    check(FS.placeAudio(loop, err) && !newest().warpOn && std::fabs(newest().len - 9.6) < 1e-6, "off as it comes: a loop at 100 keeps its own speed");
    set("arrange.autoWarp", frame::Json(true));
    A->selTrack = -1;
    const size_t steps = S->history().undoSteps().size();
    check(FS.placeAudio(loop, err), "on: the same loop");
    check(newest().warpOn && std::fabs(newest().len - 8) < 1e-6 && newest().warp.size() == 2 && std::fabs(newest().warp[1].b - 8) < 1e-6 && newest().warpMode == "beats",
          "two bars at 100 are two bars at 120: " + fmt(newest().len) + " beats, " + newest().warpMode);
    check(S->history().undoSteps().size() == steps + 1 && S->undoLabel() == "Add audio", "one undo step");
    A->selTrack = -1;
    const bool slow = FS.placeAudio(beatFile(61, 16 * 60 / 61., 0, "Slow_61bpm"), err);
    check(slow && std::fabs(newest().len - 32) < 1e-6, "61 in a song at 120 counts as 122: " + fmt(newest().len));
    A->selTrack = -1;
    const auto t0 = std::chrono::steady_clock::now();
    const bool longOk = FS.placeAudio(beatFile(93, 70, 0.35, "Song"), err);
    const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    const song::Clip& L = newest();
    const double firstAt = L.warp.size() == 2 ? 0.35 * (L.warp[1].b / L.warp[1].s) - L.off : -9;  // the first kick, in beats from the clip's start
    check(longOk && L.warpOn && std::fabs(L.warp[1].b / L.warp[1].s * 60 - 93) < 0.05 && std::fabs(firstAt - std::round(firstAt)) < 0.03,
          "a whole song at 93 with a bit of silence before it: its beats lie on the grid (" + fmt(L.warp.size() == 2 ? L.warp[1].b / L.warp[1].s * 60 : 0) + ", " + fmt(firstAt) + ", " + fmt(took) + " s)");
    files::WriteOpts wo;
    files::writeAudio(out + "/Pad.wav", sine(220, 0.3, 6), wo, err);
    A->selTrack = -1;
    check(FS.placeAudio(out + "/Pad.wav", err) && !newest().warpOn && std::fabs(newest().len - 12) < 1e-6, "a sound without a beat stays as it is");
    set("arrange.autoWarp", frame::Json(false));
    S = A->song();
  }

  // a recording that does not start says why in plain words
  {
    auto why = [](const char* e) { return files::recordProblem(std::string("\"ok\":false,\"error\":\"") + e + "\""); };
    check(why("microphone refused").find("not allowed to use the microphone") != std::string::npos && why("no input is connected").find("No microphone") == 0 &&
              why("the chosen input is not connected").find("Settings > Audio") != std::string::npos && why("something odd").find("something odd") != std::string::npos,
          "why a recording did not start, in plain words");
    bool raw = false;
    for (const char* e : {"microphone asked", "microphone refused", "no input is connected", "track new: the input has 1 channels", ""}) raw |= why(e).find("\"ok\"") != std::string::npos || why(e).empty();
    check(!raw, "never the engine's own answer line");
  }

  // ---- task RECB: notes with Record, loop overdub, quantize, several armed tracks, monitoring (test clock, 120 bpm)
  {
    auto mk = [&](const char* cmd) {
      if (std::string(cmd) == "track.newInstrument") cmds::addInstrumentTrack(*app, "keys"); else fr.cmds.run(cmd);  // the command itself asks for the instrument
      settle(0.1);
      S = A->song();
      return S->tracks[(size_t)A->selTrack].id;
    };
    const std::string a = mk("track.newInstrument"), b = mk("track.newInstrument");
    auto clips = [&](const std::string& id) -> const std::vector<song::Clip>& { return A->song()->tracks[(size_t)A->song()->trackIndex(id)].clips; };
    auto key = [&](const std::string& id, int p, bool on) { A->played(id, p, 0.7f, on, 0); };
    app->showDevices(false);
    A->scrollBy(0, A->rowTop(S->trackIndex(a)) - 60);
    S->setBpm(120);
    S->setLoop(false, 0, 4);
    A->edited(true);
    settle(0.3);
    const size_t undo0 = S->history().undoSteps().size();
    fr.prefs.set("midi.takesOverdub", frame::Json(true));  // every pass into one clip
    // nothing armed: the selected instrument track
    A->selectTrack(S->trackIndex(a));
    A->locate(41);
    fr.cmds.run("transport.record");
    check(FS.recording() && A->playing(), "R with an instrument track selected records and plays at once (no microphone): " + S->tracks[(size_t)A->selTrack].kind + " " + S->tracks[(size_t)A->selTrack].name);
    settle(0.5);  // beat 42
    check(A->recLevel(a) >= 0 && A->recLevel(b) < 0, "the track that records shows the microphone, the other one does not");
    key(a, 60, true);
    settle(0.5);  // 43
    key(a, 60, false);
    key(b, 40, true); key(b, 40, false);
    check(FS.noteTake().notes().size() == 1 && clips(a).empty(), "the played note waits for the end of the take; the other track's note is not taken");
    shot("record-notes");
    settle(0.5);
    key(a, 64, true);
    settle(1.2);
    fr.cmds.run("transport.record");
    check(!FS.recording() && !A->playing(), "R again stops the recording and the song");
    S = A->song();
    {
      const auto& c = clips(a);
      check(c.size() == 1 && c[0].midi && c[0].start == 40 && std::fmod(c[0].len, 4) == 0, "the notes are in one new clip from the bar's start");
      auto n = c.empty() ? std::vector<song::Song::ENote>() : S->clipNotes(c[0].id);
      check(n.size() == 2 && std::fabs(n[0].s - 2) < 0.1 && std::fabs(n[0].l - 1) < 0.1 && n[1].p == 64 && n[1].l > 1.5,
            "two notes where they were played, the held one ends with the take" + (n.empty() ? std::string() : " (" + fmt(n[0].s) + ", " + fmt(n[0].l) + ")"));
    }
    check(clips(b).empty() && S->history().undoSteps().size() == undo0 + 1 && S->undoLabel() == "Record notes", "one undo step: " + S->undoLabel());
    // again inside the clip: the notes join it
    A->locate(40);
    fr.cmds.run("transport.record");
    settle(0.25);
    key(a, 72, true); settle(0.1); key(a, 72, false);
    app->key({true, false, Key::Space, 0});
    settle(0.3);
    if (A->playing()) { A->stop(); settle(0.2); }
    check(!FS.recording(), "stopping the song ends the recording");
    S = A->song();
    check(clips(a).size() == 1 && S->clipNotes(clips(a)[0].id).size() == 3, "notes played over a clip go into that clip");
    check(A->undo() && S->clipNotes(clips(a)[0].id).size() == 2, "Undo takes only the last recording back");

    // loop overdub with quantize, two armed tracks
    S->setLoop(true, 80, 84);
    A->edited(true);
    settle(0.2);
    fr.prefs.set("midi.recQuantize", frame::Json(true));
    if (A->pianoRoll()) { A->pianoRoll()->q = pr::QOpts(); A->pianoRoll()->q.g = 4; }
    A->arm(a, true);
    A->arm(b, true);
    A->selectTrack(0);
    A->locate(80);
    const size_t undo1 = S->history().undoSteps().size();
    fr.cmds.run("transport.record");
    settle(0.55);  // 81.1
    key(a, 60, true); key(b, 36, true);
    settle(0.1);
    key(a, 60, false); key(b, 36, false);
    settle(1.2);   // 83.7
    key(a, 62, true);  // snaps to 84 = the loop's first beat, held over the wrap
    settle(0.4);   // 80.5, pass 2
    key(a, 62, false);
    auto count = [&](const std::string& id) { return clips(id).size() < 1 ? 0 : (int)A->song()->clipNotes(clips(id).back().id).size(); };
    check(count(a) >= 1 && count(b) == 1 && clips(b).back().start == 80 && clips(b).back().len == 4, "the first pass is in the song while the second one records (a clip as long as the loop)");
    settle(0.3);
    shot("record-overdub");  // 81.7
    key(b, 38, true); settle(0.1); key(b, 38, false);
    settle(1.8);
    check(count(b) == 2, "the second pass is added to the first");
    fr.cmds.run("transport.record");
    settle(0.2);
    S = A->song();
    {
      auto n = S->clipNotes(clips(a).back().id);
      bool grid = n.size() == 2;
      for (auto& x : n) grid &= std::fabs(x.s - std::round(x.s)) < 1e-6 && std::fabs(x.qo) > 1e-4;
      check(grid && n[0].s == 0 && n[0].p == 62 && n[1].s == 1, "quantized while recording; a note just before the loop's end lands on its first beat; the played timing is kept");
    }
    check(S->history().undoSteps().size() == undo1 + 1, "both tracks and every pass are one undo step");
    A->undo();
    S = A->song();
    check(clips(b).empty() && clips(a).size() == 1, "one Undo takes the whole recording back");
    fr.prefs.set("midi.recQuantize", frame::Json(false));
    S->setLoop(false, 80, 84);

    fr.prefs.set("midi.takesOverdub", frame::Json(false));
    // audio and notes together
    const std::string mic = mk("track.newAudio");
    A->arm(mic, true);
    A->locate(100);
    const size_t undo2 = S->history().undoSteps().size();
    fr.cmds.run("transport.record");
    check(until([&] { return FS.recording() && A->playing(); }, 2), "an armed audio track and armed instruments record together");
    FS.testInput = 0.25f;
    settle(0.3);
    check(std::fabs(A->recLevel(mic) - 0.8f) < 0.06f, "an input at -12 dB fills the microphone to four fifths (" + fmt(A->recLevel(mic)) + ")");
    shot("record-mic");
    FS.testInput = 0;
    settle(0.3);
    check(A->recLevel(mic) == 0, "a silent input: it is empty");
    FS.testInput = -1;
    key(b, 50, true); settle(0.2); key(b, 50, false);
    fr.cmds.run("transport.record");
    until([&] { return !FS.recording(); }, 2);
    check(A->recLevel(mic) < 0 && A->recLevel(b) < 0, "the recording is over: no microphone is left");
    S = A->song();
    check(clips(mic).size() == 1 && std::fabs(clips(mic)[0].start - 100) < 0.05 && clips(b).size() == 1 && S->history().undoSteps().size() == undo2 + 1 && S->undoLabel() == "Record",
          "the take and the notes land on their own tracks as one undo step (" + S->undoLabel() + ", " + std::to_string(S->history().undoSteps().size() - undo2) + " step, clips " + std::to_string(clips(mic).size()) + " and " + std::to_string(clips(b).size()) + ")");

    // monitoring: only tracks that ask for it, saved with the song
    const int mi = S->trackIndex(mic);
    check(FS.monitorLine().empty(), "no track hears the input until it is asked for");
    FS.setMonitoring(mi, "auto");
    FS.setTrackInput(mi, "2");
    check(FS.monitorLine() == "{\"id\":\"" + mic + "\",\"ch\":[1,1],\"mode\":\"auto\",\"armed\":true}", "monitoring reaches the engine: " + FS.monitorLine());
    A->arm(mic, false);
    check(FS.monitorLine().find("\"armed\":false") != std::string::npos, "disarming follows");
    check(std::string(S->trackValue(mi).get("mon").str()) == "auto" && std::string(S->trackValue(mi).get("recIn").str()) == "2", "input and monitoring are part of the song");
    A->arm(mic, true);
    FS.armMenu(mi, {260, 300});
    shot("record-menu");
    app->key({true, false, Key::Escape, 0});
    app->key({false, false, Key::Escape, 0});
    FS.setMonitoring(mi, "");
    check(FS.monitorLine().empty(), "Off closes it");
    FS.monitorDefault = "auto";
    check(FS.monitoring(mi).empty() && FS.monitoring(0) == "auto", "a track's own Off wins over the default");
    FS.monitorDefault = "";
    A->disarmAll();
    settle(0.2);

    // ---- fixed length: a recording ends by itself after so many bars, the song plays on
    {
      fr.prefs.set("rec.fixed", frame::Json(true));
      fr.prefs.set("rec.fixedBars", frame::Json("1"));
      fr.prefs.set("midi.takesOverdub", frame::Json(true));
      const std::string f = mk("track.newInstrument");
      A->selectTrack(A->song()->trackIndex(f));
      A->locate(400);
      fr.cmds.run("transport.record");
      settle(0.5);
      key(f, 60, true); settle(0.1); key(f, 60, false);
      settle(1.2);
      key(f, 62, true);  // held over the end
      check(FS.recording(), "fixed length: it still records in the last beat");
      settle(0.5);
      check(!FS.recording() && A->playing(), "after one bar the recording is over and the song plays on");
      key(f, 62, false);
      key(f, 65, true); key(f, 65, false);
      A->stop();
      settle(0.2);
      S = A->song();
      auto n = clips(f).empty() ? std::vector<song::Song::ENote>() : S->clipNotes(clips(f)[0].id);
      check(clips(f).size() == 1 && clips(f)[0].start == 400 && clips(f)[0].len == 4 && n.size() == 2 && std::fabs(n[1].s + n[1].l - 4) < 0.02,
            "the clip is exactly one bar, a held note ends with it, later notes are not in it (" + std::to_string(n.size()) + " notes)");
      // sound: the take is cut to the length
      const std::string mic2 = mk("track.newAudio");
      A->arm(mic2, true);
      S = A->song();
      S->setBpm(300);  // the made-up take is 1 s long, a bar is 0.8 s: it must be cut
      A->edited(true);
      settle(0.2);
      A->locate(420);
      fr.cmds.run("transport.record");
      until([&] { return FS.recording() && A->playing(); }, 2);
      settle(3);
      until([&] { return !FS.recording(); }, 2);
      check(!FS.recording() && A->playing(), "a sound recording ends by itself too");
      A->stop();
      settle(0.2);
      S = A->song();
      check(clips(mic2).size() == 1 && clips(mic2)[0].start + clips(mic2)[0].len <= 424.02 && clips(mic2)[0].len > 3.9, "and its take is cut to exactly the bar" + (clips(mic2).empty() ? std::string() : " (" + fmt(clips(mic2)[0].start) + ", " + fmt(clips(mic2)[0].len) + ")"));
      A->disarmAll();
      S->setBpm(120);
      A->edited(true);
      // a loop shorter than the length: it counts on through the passes
      fr.prefs.set("rec.fixedBars", frame::Json("2"));
      S->setLoop(true, 440, 444);
      A->edited(true);
      A->selectTrack(A->song()->trackIndex(f));
      A->locate(440);
      fr.cmds.run("transport.record");
      settle(2.5);
      check(FS.recording(), "in a loop of one bar, two bars are two passes");
      settle(2);
      check(!FS.recording() && A->playing(), "then it ends");
      A->stop();
      settle(0.2);
      S = A->song();
      S->setLoop(false, 80, 84);
      A->edited(true);
      fr.prefs.set("rec.fixed", frame::Json(false));
      fr.prefs.set("midi.takesOverdub", frame::Json(false));
    }

    // ---- the microphone for instruments. The engine's lines come in by hand here (inst_pics_test hears the real ones)
    {
      files::VoiceIn& V = *FS.voice();
      auto& E = A->engine();
      auto inst = [&](const std::string& id) { return A->song()->trackValue(A->song()->trackIndex(id)).get("inst"); };
      auto give = [&](const std::string& id, const char* type) {
        S = A->song();
        S->editTrack(S->trackIndex(id), "Instrument", [&](fm::Value& t) { t = fm::objWith(t, fm::key("inst"), dev::newInst(*dev::Catalog::get().inst(type))); return true; });
        A->edited(true);
        settle(0.2);
      };
      const std::string sing = mk("track.newInstrument"), kit = mk("track.newInstrument"), ctx = mk("track.newInstrument");
      give(sing, "vxsyn");
      give(kit, "vxkit");
      give(ctx, "cortex");
      check(V.listens(ctx) && inst(ctx).get("src").str() == "Audio" && FS.monitorLine().find("\"id\":\"" + ctx + "\"") != std::string::npos, "a new Cortex has its microphone on at once: " + FS.monitorLine());
      V.ask(ctx, dev::VoiceAsk::Listen, {});
      settle(0.1);
      check(!V.listens(ctx) && inst(ctx).get("src").str() == "MIDI" && FS.monitorLine().empty(), "its button switches it off: only notes");
      check(V.kind(*A->song(), A->song()->trackIndex(sing)) == "vxsyn" && !V.live(a) && V.live(kit), "Sing Synth, Mouth Kit and Cortex can listen, others not");

      // Sing Synth: arming it listens; what it plays is recorded
      fr.prefs.set("midi.takesOverdub", frame::Json(true));
      A->locate(200);
      A->arm(sing, true);
      settle(0.1);
      check(V.listens(sing) && FS.monitorLine().find("\"id\":\"" + sing + "\"") != std::string::npos && FS.monitorLine().find("\"mode\":\"in\"") != std::string::npos,
            "arming a Sing Synth turns Listen on: " + FS.monitorLine());
      auto sung = [&](int note, double raw) {
        E.onVoice("{\"ev\":\"vxs\",\"n\":\"" + sing + "\",\"r\":" + fmt(raw) + ",\"o\":" + std::to_string(note) + ",\"c\":" + std::to_string(note) + ",\"m\":-18,\"ago\":0}", 0);
      };
      fr.cmds.run("transport.record");
      check(until([&] { return FS.recording() && A->playing(); }, 2), "and Record records its notes");
      settle(0.5);
      sung(57, 57.2);
      check(V.live(sing)->note == 57 && V.live(sing)->sung.size() == 1, "the picture follows the voice");
      settle(0.5);
      sung(60, 59.8);
      settle(0.5);
      sung(0, 0);
      settle(0.3);
      fr.cmds.run("transport.record");
      settle(0.2);
      S = A->song();
      {
        auto n = clips(sing).size() == 1 ? S->clipNotes(clips(sing)[0].id) : std::vector<song::Song::ENote>();
        check(n.size() == 2 && n[0].p == 57 && n[1].p == 60 && std::fabs(n[0].l - 1) < 0.15 && std::fabs(n[1].s - n[0].s - 1) < 0.15,
              "two sung notes, as long as they were sung (" + std::to_string(n.size()) + ")");
      }
      A->arm(sing, false);
      V.listen(sing, false);
      check(!V.listens(sing) && FS.monitorLine().empty() && V.live(sing)->sung.empty(), "Listen off closes the input");

      // Mouth Kit: teach a pad, forget it, play and record, on its own pads and on another track
      V.ask(kit, dev::VoiceAsk::Listen, {});
      check(V.listens(kit) && V.sentKit().find("\"def\":[0,1,2,3]") != std::string::npos, "Mouth Kit starts with the built-in sounds: " + V.sentKit());
      V.ask(kit, dev::VoiceAsk::Teach, {});
      check(V.live(kit)->teach == 0 && V.sentKit().find("\"teach\":1") != std::string::npos, "Teach waits for the chosen pad's sound");
      std::string f21 = "[0";
      for (int i = 1; i < 21; ++i) f21 += ",0.5";
      f21 += "]";
      for (int i = 0; i < 8; ++i)
        E.onVoice("{\"ev\":\"vxk\",\"n\":\"" + kit + "\",\"h\":" + std::to_string(i + 1) + ",\"pk\":-14,\"ago\":0,\"fs\":{\"12\":" + f21 + ",\"20\":" + f21 + ",\"30\":" + f21 + "}}", 0);
      check(V.live(kit)->teach < 0 && V.live(kit)->known[0] == 8 && V.sentKit().find("\"def\":[1,2,3]") != std::string::npos && V.sentKit().find("\"teach\":0") != std::string::npos,
            "eight hits teach it; its built-in example goes");
      const frame::Json kept = fr.prefs.get("voice.mouthKit");
      check(kept.find("kick") && kept.find("kick")->a.size() == 8, "what it learned is kept on this computer");
      auto hit = [&](int id, const char* cls, bool played) {
        E.onVoice("{\"ev\":\"vxk\",\"n\":\"" + kit + "\",\"h\":" + std::to_string(id) + ",\"pk\":-14,\"ago\":0,\"cls\":\"" + cls + "\",\"conf\":0.9,\"v\":0.7,\"played\":" + (played ? "true" : "false") + "}", 0);
      };
      auto beatbox = [&](double at) {
        A->locate(at);
        A->arm(kit, true);
        fr.cmds.run("transport.record");
        until([&] { return FS.recording() && A->playing(); }, 2);
        settle(0.5);
        hit(21, "kick", true);
        settle(0.5);
        hit(22, "chat", true);
        E.onVoice("{\"ev\":\"vxk\",\"n\":\"" + kit + "\",\"tl\":22,\"r\":-9}", 0);  // still rings: the open hat
        settle(0.3);
        fr.cmds.run("transport.record");
        settle(0.2);
        A->arm(kit, false);
        S = A->song();
      };
      beatbox(220);
      {
        auto n = clips(kit).size() == 1 ? S->clipNotes(clips(kit)[0].id) : std::vector<song::Song::ENote>();
        check(n.size() == 2 && n[0].p == dev::mouth::kNotes[0] && n[1].p == dev::mouth::kNotes[3], "a kick and an open hat are recorded (" + std::to_string(n.size()) + ")");
      }
      check(V.live(kit)->hits.size() >= 2 && V.live(kit)->hits.back().pad == 3, "the picture shows the open hat");
      S->editTrack(S->trackIndex(kit), "Mouth Kit plays", [&](fm::Value& t) { t = fm::objWith(t, fm::key("inst"), fm::objWith(t.get("inst"), fm::key("tgt"), fm::Value::str(b))); return true; });
      A->edited(false);
      settle(0.1);
      check(V.target(*A->song(), A->song()->trackIndex(kit)) == b && V.sentKit().find("\"play\":0") != std::string::npos, "it can play another track instead");
      const size_t nb = clips(b).size();
      beatbox(240);
      check(clips(b).size() == nb + 1 && clips(kit).size() == 1, "and the take is on that track");
      V.ask(kit, dev::VoiceAsk::Forget, {});
      check(V.live(kit)->known[0] == 0 && V.sentKit().find("\"def\":[0,1,2,3]") != std::string::npos, "Forget: the built-in kick is back");

      // Cortex: its button switches the microphone on and off
      V.ask(ctx, dev::VoiceAsk::Listen, {});
      check(V.listens(ctx) && inst(ctx).get("src").str() == "Audio" && V.listens(kit), "on again: Cortex plays from the input");
      app->showDevices(true);
      A->selectTrack(A->song()->trackIndex(ctx));
      shot("voice-cortex");
      auto* cp = app->devicesDock()->chain()->panel("inst");
      check(cp && cp->voiceButton(dev::VoiceAsk::Listen) && cp->voiceButton(dev::VoiceAsk::Listen)->describe() == "Microphone on", "its button says that the microphone is on");
      A->selectTrack(A->song()->trackIndex(kit));
      hit(31, "snare", true);
      shot("voice-kit");
      V.listen(sing, true);
      A->selectTrack(A->song()->trackIndex(sing));
      for (int i = 0; i < 40; ++i) { sung(i < 20 ? 57 : 60, (i < 20 ? 57 : 60) + 0.4 * std::sin(i * 0.7)); settle(0.02); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
      shot("voice-sing");
      V.ask(ctx, dev::VoiceAsk::Listen, {});
      check(!V.listens(ctx) && inst(ctx).get("src").str() == "MIDI", "off: Cortex plays only its notes");
      S->deleteTrack(S->trackIndex(kit));
      A->edited(true);
      settle(0.1);
      check(!V.listens(kit) && V.listens(sing), "a deleted track no longer listens");
      V.listen(sing, false);

      // Sing, an effect: it plays the instrument of its track with the voice
      const std::string saw = mk("track.newInstrument");
      give(saw, "saw");
      check(V.kind(*A->song(), A->song()->trackIndex(saw)).empty() && !V.live(saw), "a track without Sing has nothing to listen with");
      auto singWith = [&](std::vector<std::pair<const char*, fm::Value>> p) {
        S = A->song();
        S->editTrack(S->trackIndex(saw), "Sing", [&](fm::Value& t) {
          fm::Value f = dev::newFx(*dev::Catalog::get().fx("sing"), "sng1"), P = f.get("p");
          for (auto& [k, v] : p) P = fm::objWith(P, fm::key(k), v);
          t = fm::objWith(t, fm::key("fx"), fm::makeArr({fm::objWith(f, fm::key("p"), P)}));
          return true;
        });
        A->edited(true);
        settle(0.2);
      };
      singWith({{"harm", fm::Value::str("35")}, {"hlev", fm::Value::num(50)}});
      check(V.kind(*A->song(), A->song()->trackIndex(saw)) == "sing" && V.live(saw) && !V.listens(saw), "with Sing it can listen, and waits for the button");
      app->showDevices(true);
      A->selectTrack(A->song()->trackIndex(saw));
      settle(0.2);
      auto* sp = app->devicesDock()->chain()->panel("sng1");
      check(sp && sp->voiceButton(dev::VoiceAsk::Listen) && !app->devicesDock()->chain()->panel("inst")->voiceButton(dev::VoiceAsk::Listen), "the button stands on Sing, not on the instrument");
      A->locate(260);
      A->arm(saw, true);
      settle(0.1);
      check(V.listens(saw) && V.sings() && FS.monitorLine().find("\"id\":\"" + saw + "\"") != std::string::npos, "arming its track turns Listen on: " + FS.monitorLine());
      auto heard = [&](int note, int count, const char* with, double vel = 0.8) {
        E.onVoice("{\"ev\":\"vxp\",\"n\":\"" + saw + "\",\"r\":" + (note ? fmt(note + 0.1) : "0") + ",\"c\":" + std::to_string(note) + ",\"k\":" + std::to_string(count) + ",\"v\":" + fmt(vel) + ",\"h\":[" + with + "],\"m\":-20,\"ago\":0}", 0);
      };
      const size_t before = clips(saw).size();
      fr.cmds.run("transport.record");
      until([&] { return FS.recording() && A->playing(); }, 2);
      settle(0.5);
      for (int i = 0; i < 5; ++i) { heard(57, 1, "60,64"); settle(0.1); }  // one long note is told many times
      heard(57, 2, "60,64", 0.4);                                         // the same note sung again
      settle(0.5);
      heard(0, 2, "");
      settle(0.3);
      fr.cmds.run("transport.record");
      settle(0.2);
      S = A->song();
      {
        auto n = clips(saw).size() == before + 1 ? S->clipNotes(clips(saw).back().id) : std::vector<song::Song::ENote>();
        int lead = 0, with = 0;
        bool loud = true, length = true;
        for (auto& q : n) {
          (q.p == 57 ? lead : with)++;
          loud = loud && (q.p == 57 ? q.v > 0.35 : q.v < 0.45);
          length = length && std::fabs(q.l - 1) < 0.2;
        }
        check(n.size() == 6 && lead == 2 && with == 4 && loud && length, "two sung notes with third and fifth, these half as loud (" + std::to_string(n.size()) + " notes)");
      }
      check(V.live(saw)->sung.size() >= 7 && V.live(saw)->note == 0, "the picture has the voice of the last seconds");
      for (int i = 0; i < 60; ++i) {
        const int q = i < 25 ? 57 : i < 40 ? 60 : 64;
        heard(i % 20 == 19 ? 0 : q, 3 + i / 20, i < 25 ? "60,64" : "64,67");
        settle(0.02);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
      }
      shot("voice-sing-fx");
      // its Drums mode: hits come as the Mouth Kit's do and are recorded on the pads of the drum instruments
      singWith({{"mode", fm::Value::str("drums")}, {"vel", fm::Value::num(0)}, {"gate", fm::Value::num(-40)}});
      check(V.listens(saw) && V.sentKit().find(saw) == 0 && V.sentKit().find("\"thr\":-40") != std::string::npos && V.sentKit().find("\"play\":1") != std::string::npos, "Drums: the ear gets Sing's Gate: " + V.sentKit().substr(0, 90));
      A->locate(280);
      fr.cmds.run("transport.record");
      until([&] { return FS.recording() && A->playing(); }, 2);
      settle(0.5);
      auto mouth = [&](int id, const char* cls, double vel) {
        E.onVoice("{\"ev\":\"vxk\",\"n\":\"" + saw + "\",\"h\":" + std::to_string(id) + ",\"pk\":-14,\"ago\":0,\"cls\":\"" + cls + "\",\"conf\":0.9,\"v\":" + fmt(vel) + ",\"played\":true}", 0);
      };
      mouth(1, "kick", 0.9);
      settle(0.4);
      mouth(2, "snare", 0.35);
      settle(0.3);
      fr.cmds.run("transport.record");
      settle(0.2);
      S = A->song();
      {
        auto n = clips(saw).size() == before + 2 ? S->clipNotes(clips(saw).back().id) : std::vector<song::Song::ENote>();
        check(n.size() == 2 && n[0].p == dev::mouth::kNotes[0] && n[1].p == dev::mouth::kNotes[1] && std::fabs(n[0].v - 0.85) < 0.02 && std::fabs(n[1].v - 0.85) < 0.02,
              "a kick and a snare are recorded, equally loud with Loudness 0 (" + std::to_string(n.size()) + ")");
      }
      shot("voice-sing-drums");
      A->arm(saw, false);
      S->editTrack(S->trackIndex(saw), "No Sing", [&](fm::Value& t) { t = fm::objWith(t, fm::key("fx"), fm::emptyArr()); return true; });
      A->edited(true);
      settle(0.2);
      check(!V.listens(saw), "without Sing the track no longer listens");
      check(FS.monitorLine().empty(), "nothing listens at the end: " + FS.monitorLine());
      app->showDevices(false);
      fr.prefs.set("midi.takesOverdub", frame::Json(false));
      A->disarmAll();
      settle(0.2);
    }

    // ---- take lanes. Audio round a loop: 11 beats from beat 2 of a 4-beat loop = half a pass, two whole ones, one beat
    const std::string loopT = mk("track.newAudio");
    S->setLoop(true, 120, 124);
    A->edited(true);
    A->locate(122);
    song::setSimTakeSeconds(5.5);
    const size_t undo3 = S->history().undoSteps().size();
    auto record = [&](double secs) {
      fr.cmds.run("transport.record");
      until([&] { return FS.recording() && A->playing(); }, 2);
      settle(secs);
      fr.cmds.run("transport.record");
      until([&] { return !FS.recording(); }, 2);
      settle(0.2);
      S = A->song();
    };
    record(1);
    const int lt = S->trackIndex(loopT);
    auto takesLanes = [&](int t) { std::string r; for (auto& l : S->tracks[(size_t)t].lanes) if (l.take >= 0) r += l.label + ","; return r; };
    auto piece = [&](const std::string& id) { std::string r; for (auto& c : clips(id)) { char b[80]; std::snprintf(b, sizeof b, "%g-%g@%g ", c.start, c.start + c.len, c.off); r += b; } return r; };
    check(piece(loopT) == "120-124@6 " && takesLanes(lt) == "Take 4,Take 3,Take 2,Take 1,", "a loop recording: a lane per pass, newest on top, the last full pass plays: " + piece(loopT) + takesLanes(lt));
    check(S->history().undoSteps().size() == undo3 + 1, "the recording and its takes are one undo step");
    A->view().ppb = 40;
    A->view().x0 = 116;
    A->scrollBy(0, A->rowTop(lt) - A->view().y0 - 60);
    settle(0.2);
    auto at = [&](double beat, int lane, bool header = false) {
      const SkRect w = header ? A->headers()->winRect() : A->timeline()->winRect();
      const float z = app->ui().zoom();
      return SkPoint{(header ? w.left() + 60 : w.left() + A->timeline()->xOf(beat)) * z, (w.top() + A->laneTop(lt, lane) - A->view().y0 + 20) * z};
    };
    auto swipe = [&](SkPoint p, SkPoint q, int button = 0) {
      app->pointer({PointerEvent::Move, p.x(), p.y()});
      app->pointer({PointerEvent::Down, p.x(), p.y(), button, 1, 0});
      if (p != q) for (int i = 1; i <= 6; ++i) { app->pointer({PointerEvent::Move, p.x() + (q.x() - p.x()) * i / 6, q.y(), button, 1, 0}); frame(); }
      app->pointer({PointerEvent::Up, q.x(), q.y(), button, 1, 0});
      settle(0.1);
      S = A->song();
    };
    swipe(at(121, 2), at(122, 2));  // take 2 for beat 2
    check(piece(loopT) == "120-121@6 121-122@3 122-124@8 ", "a swipe across take 2 plays that part of it: " + piece(loopT));
    {
      const auto& c = clips(loopT);
      check(c.size() == 3 && c[0].fo > 0 && c[1].fi > 0 && c[1].fo > 0 && c[2].fi > 0 && c[0].fi == 0, "short fades where the takes meet");
      check(c.size() == 3 && c[1].name.find("take 2") != std::string::npos, "the clip says which take it is: " + (c.size() > 1 ? c[1].name : ""));
      // an edit of a comp clip stays through more comping
      S->editClip(c[1].id, "Gain", [](fm::Value& v) { v = fm::objWith(v, fm::key("gain"), fm::Value::num(-6)); return true; });
    }
    shot("take-lanes");
    swipe(at(120.5, 0), at(120.5, 0));  // a click on take 4 (one beat long)
    check(piece(loopT) == "120-121@10 121-122@3 122-124@8 " && clips(loopT)[1].gain == -6, "a click uses all of a take; the edited piece is kept: " + piece(loopT));
    swipe(at(0, 1, true), at(0, 1, true));  // the header of take 3
    check(piece(loopT) == "120-124@6 ", "a click on the lane's header plays the whole take: " + piece(loopT));
    swipe(at(0, 2, true), at(0, 2, true));
    {
      const auto& c = clips(loopT);
      check(piece(loopT) == "120-121@2 121-122@3 122-124@4 " && c[1].gain == -6 && c[0].gain == 0, "take 2 comes back with the edit made in it: " + piece(loopT));
      std::vector<song::Song::ClipMove> mv;  // the comp dragged two bars on: its takes come along
      for (auto& k : c) mv.push_back({k.id, k.start + 8, lt});
      S->moveClips(mv, false, false);
      A->edited(true);
    }
    swipe(at(130, 1), at(131, 1));
    check(piece(loopT) == "128-129@2 129-130@3 130-131@8 131-132@5 ", "a moved comp keeps its takes: " + piece(loopT));
    swipe(at(130, 1), at(130, 1), 1);
    shot("take-menu");
    app->key({true, false, Key::Escape, 0});
    app->key({false, false, Key::Escape, 0});
    check(takes::show(*S, lt, false) && takesLanes(lt).empty() && takes::show(*S, lt, true) && !takesLanes(lt).empty(), "the lanes hide and come back");
    const std::string set = takes::of(*S, lt)[0].id;
    check(takes::drop(*S, lt, set, takes::of(*S, lt)[0].P[2].k) && takes::of(*S, lt)[0].P.size() == 3 && std::fabs(clips(loopT).back().start + clips(loopT).back().len - 132) < 1e-6, "a deleted take's part is filled by another: " + piece(loopT));
    A->edited(true);

    // recorded over older audio (no loop): the older clip becomes take 1, what sticks out stays
    S->setLoop(false, 120, 124);
    const std::string over = mk("track.newAudio");
    song::setSimTakeSeconds(4);
    A->locate(140);
    record(0.3);
    song::setSimTakeSeconds(1);
    A->locate(142);
    record(0.3);
    const int ot = S->trackIndex(over);
    check(piece(over) == "140-142@0 144-148@4 142-144@0 " && takes::of(*S, ot).size() == 1 && takes::of(*S, ot)[0].P.size() == 2, "recording over a clip keeps it as a take, the new one plays: " + piece(over));
    A->locate(142);
    record(0.3);
    check(takes::of(*S, ot)[0].P.size() == 3 && clips(over).size() == 3, "again: one take more");
    const std::string saved = piece(over);
    { std::string err; const std::string path = out + "/takes.421"; S->saveCopy(path, err); song::Song r; check(r.open(path, err) && takes::of(r, ot).size() == 1 && takes::of(r, ot)[0].P.size() == 3 && r.tracks[(size_t)ot].lanes.size() == 3, "takes and their lanes are saved with the song " + err); }
    check(takes::flatten(*S, ot) && piece(over) == saved && takesLanes(ot).empty() && takes::of(*S, ot).empty(), "keep the comp, drop the takes");

    // notes round a loop: a lane per pass
    const std::string nt = mk("track.newInstrument");
    S->setLoop(true, 160, 164);
    A->edited(true);
    settle(0.2);
    A->selectTrack(S->trackIndex(nt));
    A->locate(160);
    fr.cmds.run("transport.record");
    settle(0.5); key(nt, 60, true); settle(0.2); key(nt, 60, false);
    settle(2); key(nt, 64, true); settle(0.2); key(nt, 64, false);
    settle(2); key(nt, 67, true); settle(0.2); key(nt, 67, false);
    fr.cmds.run("transport.record");
    settle(0.3);
    S = A->song();
    const int nti = S->trackIndex(nt);
    auto pitches = [&](const std::string& id) { std::string r; for (auto& c : clips(id)) for (auto& n : c.notes) r += std::to_string(n.p) + " "; return r; };
    check(takesLanes(nti) == "Take 3,Take 2,Take 1," && pitches(nt) == "64 ", "notes round a loop: a lane per pass, the last full one plays: " + takesLanes(nti) + " " + pitches(nt));
    {
      const auto T = takes::of(*S, nti);
      check(T.size() == 1 && takes::use(*S, nti, T[0].id, T[0].P[0].k) && pitches(nt) == "60 ", "take 1 instead");
      A->edited(true);
      A->view().x0 = 156;
      A->scrollBy(0, A->rowTop(nti) - A->view().y0 - 60);
    }
    app->showDevices(false);
    shot("take-lanes-notes");
    // over notes without a loop: takes too; the notes' switch turns it into overdub (tested above)
    S->setLoop(false, 160, 164);
    A->edited(true);
    A->locate(160);
    fr.cmds.run("transport.record");
    settle(0.5); key(nt, 72, true); settle(0.2); key(nt, 72, false);
    settle(0.8);
    fr.cmds.run("transport.record");
    settle(0.3);
    S = A->song();
    check(takes::of(*S, nti)[0].P.size() == 4 && pitches(nt) == "72 ", "recording over notes adds a take: " + pitches(nt) + piece(nt));
    A->undo();
    S = A->song();
    check(takes::of(*S, nti)[0].P.size() == 3 && pitches(nt) == "60 ", "Undo takes it back");
    // ---- punch: only what lies between the locators is kept, on the audio and the note tracks
    {
      const std::string pa = mk("track.newAudio"), pn = mk("track.newInstrument");
      app->showDevices(false);
      A->arm(pa, true);
      A->arm(pn, true);
      S->setLoop(false, 202, 204);
      A->edited(true);
      fr.cmds.run("rec.punch");
      song::setSimTakeSeconds(4);
      A->view().x0 = 196;
      A->scrollBy(0, A->rowTop(S->trackIndex(pa)) - A->view().y0 - 60);
      A->locate(200);
      fr.cmds.run("transport.record");
      until([&] { return FS.recording() && A->playing(); }, 2);
      settle(0.3); key(pn, 60, true); settle(0.1); key(pn, 60, false);  // 200.8: before the punch
      settle(0.9); key(pn, 64, true);                                    // 202.6
      settle(0.2);
      shot("record-punch");
      settle(0.8);
      check(!FS.recording() && A->playing(), "the recording ends by itself after the punch, the song plays on");
      A->stop();
      settle(0.2);
      S = A->song();
      check(piece(pa) == "202-204@2 ", "the audio take is cut to the punch, the rest stays in its file: " + piece(pa));
      auto n = clips(pn).empty() ? std::vector<song::Song::ENote>() : S->clipNotes(clips(pn)[0].id);
      const double ns = n.empty() ? 0 : clips(pn)[0].start + n[0].s;
      check(n.size() == 1 && n[0].p == 64 && ns > 202 && std::fabs(ns + n[0].l - 204) < 0.01, "only the note played inside it is there, and it ends with the punch");
      // again over it: takes over exactly that range, notes and audio
      A->locate(210);  // past the punch out: it starts a bar before the punch
      fr.cmds.run("transport.record");
      until([&] { return FS.recording() && A->playing(); }, 2);
      settle(2.2); key(pn, 67, true); settle(0.1); key(pn, 67, false);
      settle(1.2);
      A->stop();
      settle(0.2);
      S = A->song();
      const auto T = takes::of(*S, S->trackIndex(pn));
      check(T.size() == 1 && T[0].P.size() == 2 && T[0].a == 202 && T[0].L == 2 && pitches(pn) == "67 " && takes::of(*S, S->trackIndex(pa)).size() == 1, "a second punch over the same range makes takes: " + pitches(pn));
      fr.cmds.run("rec.menu");
      shot("record-settings");
      app->key({true, false, Key::Escape, 0});
      app->key({false, false, Key::Escape, 0});
      fr.cmds.run("rec.punch");
      song::setSimTakeSeconds(1);
    }
    // ---- a song with tempo changes: a recording runs at its own speed. 120, from beat 300 on 240 BPM: 2 s are 8 beats there,
    // and 4 beats of the first tempo in the clip's offset
    {
      const double bpm0 = S->bpm;
      const std::vector<song::TempoPt> was = S->tempo.pts;
      S->setTempoMap({{0, 120}, {300, 240}}, false);
      std::string err;
      const std::string tt = mk("track.newAudio"), five = S->addAudio(std::vector<float>(5 * 8000, 0.2f), {}, 8000, err);
      const int ti = S->trackIndex(tt);
      const std::string id = S->addAudioClip(ti, five, 300, "Take", nullptr);
      check(piece(tt) == "300-320@0 ", "a take is as long as it lasts at the tempo there: " + piece(tt));
      takes::recorded(*S, ti, id, true, 300, 308, "Record takes");
      check(piece(tt) == "300-308@4 " && takes::of(*S, ti)[0].P.size() == 3, "its loop passes start where each pass began: " + piece(tt));
      const auto T = takes::of(*S, ti);
      check(takes::use(*S, ti, T[0].id, T[0].P[0].k, 304, 308) && piece(tt) == "300-304@4 304-308@2 ", "half of take 1: its sound from there on: " + piece(tt));
      takes::flatten(*S, ti);
      S->setClipEdges(clips(tt)[0].id, 302, 2, false);
      check(piece(tt) == "302-304@5 304-308@2 ", "a dragged left edge keeps the sound in its place: " + piece(tt));
      S->splitClips({clips(tt)[1].id}, 306);
      check(piece(tt) == "302-304@5 304-306@2 306-308@3 ", "a cut too: " + piece(tt));
      S->setTempoMap(was, false);
      check(S->bpm == bpm0, "the test's tempo changes are gone");
    }
    // the old app's three shapes of t.tk open
    {
      auto js = [](const std::string& t) { fm::Value v; std::string e; fm::json::Reader(t.data(), t.size(), {}).parse(v, e); return v; };
      const pr::Takes a1 = pr::takesFrom(js("{\"id\":\"x\",\"buf\":\"b1\",\"dur\":9,\"a\":8,\"L\":4,\"o\":2,\"name\":\"Mic take\",\"P\":[{\"k\":0,\"x0\":2,\"x1\":4},{\"k\":1,\"x0\":0,\"x1\":4}],\"comp\":[{\"x0\":0,\"x1\":4,\"k\":1}]}"));
      check(a1.P.size() == 2 && a1.P[0].cl[0].get("off").num() == 0 && a1.P[1].cl[0].get("off").num() == 2 && a1.P[1].cl[0].get("buf").str() == "b1", "the old app's audio takes open");
      const pr::Takes a2 = pr::takesFrom(js("{\"id\":\"y\",\"midi\":1,\"a\":8,\"L\":4,\"P\":[{\"k\":1,\"x0\":1,\"x1\":4,\"n\":[{\"p\":60,\"s\":2,\"l\":1,\"v\":1}]}],\"comp\":[{\"x0\":1,\"x1\":4,\"k\":1}]}"));
      const song::Clip c = song::Song::clipFrom(a2.P[0].cl[0]);
      check(c.midi && c.notes.size() == 1 && c.start == 1 && c.notes[0].s == 1, "and its note takes");
    }
    A->disarmAll();
    S->setLoop(false, 0, 4);
    A->edited(true);
    settle(0.2);
  }

  // the hand-over from the Electron app (its migrate folder)
  {
    std::string mig = out + "/AudioLab/migrate";
    fs::create_directories(mig + "/projects");
    fs::copy_file(songPath, mig + "/projects/open-001-Fractals.audiolab", fs::copy_options::overwrite_existing);
    { std::ofstream r(mig + "/READY"); r << "2026-12-21T04:00:00Z"; }
    std::string msg;
    const char* oldHome = std::getenv("HOME");
    std::string keep = oldHome ? oldHome : "";
#ifndef _WIN32
    setenv("HOME", (out + "/home").c_str(), 1);
#endif
    int n = FS.importFromElectron(mig, msg);
#ifndef _WIN32
    setenv("HOME", keep.c_str(), 1);
#endif
    check(n == 1 && fr.session.recent.size() && fr.session.recent[0].find("From the old app") != std::string::npos,
          "the old app's projects come over into the recent list (" + msg + ")");
  }

  // the real engine: Fractals' first 8 beats rendered by 421Thalamus in-process
#if defined(FN_ENGINE)
  if (engine) {
    song::useThalamus();
    auto e = song::makeEngine();
    song::Song s;
    std::string err;
    s.open(songPath, err);
    std::string dir = out + "/engine";
    fs::create_directories(dir);
    s.writeAudio(dir + "/audio", err);
    files::Exporter x(s, *e, dir);
    files::ExportSettings es;
    es.range = "loop";
    s.setLoop(false, 0, 8);
    es.format = files::Format::Wav;
    es.bits = 24;
    bool sawWave = false;
    fs::remove_all(out + "/Only stems stems");
    fs::remove(out + "/Only stems.wav");
    bool ok = x.start(es, out + "/Fractals 421Thalamus.wav", 0, err);
    for (int i = 0; i < 6000 && x.busy(); ++i) { e->poll(); x.poll(); sawWave = x.wave().read() || sawWave; std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
    files::Pcm p;
    bool rd = ok && x.ok() && files::readAudio(out + "/Fractals 421Thalamus.wav", p, err);
    {  // the seed: a big reverb, whose echoes are random numbers
      song::Song r;
      fm::Value rv;
      fm::json::read(R"({"bpm":120,"master":0,"tracks":[{"id":"ts","name":"Saw","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},
        "sends":{},"lanes":[],"fx":[{"id":"r1","type":"reverb","on":true,"p":{"mix":60}}],
        "clips":[{"id":"cs","name":"S","start":0,"len":8,"off":0,"notes":[{"s":0,"l":2,"p":48,"v":0.8}]}]}]})", rv, err);
      r.openValue(rv, "Seed");
      auto render = [&](const char* name) {
        files::Exporter y(r, *e, dir);
        files::ExportSettings q;
        q.limiter = false; q.report = false;
        y.start(q, out + "/" + name + ".wav", 0, err);
        for (int i = 0; i < 3000 && y.busy(); ++i) { e->poll(); y.poll(); std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
        files::Pcm o;
        if (!y.ok() || !files::readAudio(out + "/" + name + ".wav", o, err)) std::printf("  (%s %s)\n", y.summary().c_str(), err.c_str());
        return o;
      };
      const files::Pcm a1 = render("seed-a"), a2 = render("seed-b");
      double loud = 0;
      for (float v : a1.L) loud = std::max(loud, (double)std::fabs(v));
      check(loud > 0.01 && a1.L == a2.L && a1.R == a2.R, "Fixed seed: two exports of a song with a reverb are the same, sample for sample (peak " + fmt(loud) + ", " + std::to_string(a1.L.size()) + " and " + std::to_string(a2.L.size()) + " samples, apart by " + std::to_string(maxDiff(a1, a2)) + ")");
      r.setSongKey("seed", fm::Value::num(12345));
      const files::Pcm b1 = render("seed-c"), b2 = render("seed-d");
      check(r.exportSeed() == 12345 && b1.L == b2.L && b1.L != a1.L, "Another seed: another reverb, the same each time");
      song::fixedSeed = false;
      const files::Pcm c1 = render("seed-e"), c2 = render("seed-f");
      check(c1.L != c2.L, "Fixed seed off: each export is a little different");
      song::fixedSeed = true;
    }
#ifndef _WIN32
    // a one-channel 44.1 kHz microphone beside a 48 kHz output: records, both sides get it
    {
      setenv("AL_NULL_INPUT_RATE", "44100", 1);
      setenv("AL_NULL_INPUT_TONE", "440", 1);
      setenv("AL_NULL_INPUT_CHANNELS", "1", 1);
      auto spin = [&](double sec) { for (int i = 0; i < (int)(sec * 100); ++i) { e->poll(); std::this_thread::sleep_for(std::chrono::milliseconds(10)); } };
      bool loaded = false, started = false, stopped = false;
      std::string ans;
      e->load(s.sceneJson(48000, dir + "/audio"), dir, [&](bool k, std::string) { loaded = k; });
      for (int i = 0; i < 80 && !loaded; ++i) spin(0.1);
      e->recordStart("[{\"id\":\"new\",\"ch\":[0,1]}]", dir, [&](bool k, std::string a) { started = k; ans = a; });
      for (int i = 0; i < 50 && ans.empty(); ++i) spin(0.05);
      check(started, "recording starts from a one-channel microphone at another rate than the output: " + ans.substr(0, 120));
      e->play(0);
      spin(1.2);
      ans.clear();
      e->recordStop([&](bool k, std::string a) { stopped = k; ans = a; });
      for (int i = 0; i < 50 && ans.empty(); ++i) spin(0.05);
      e->stop();
      const frame::Json j = frame::Json::parse("{" + ans + "}");
      files::Pcm t;
      const frame::Json* tk = j.find("takes");
      const bool got = stopped && tk && tk->a.size() == 1 && files::readAudio(tk->a[0].get("path"), t, err);
      check(got && t.sr == 44100 && t.frames() > 30000 && rms(t) > 0.1 && t.R == t.L && std::fabs(tk->a[0].getNum("beat")) < 0.3,
            "the take is there: " + std::to_string(got ? t.frames() : 0) + " frames at " + fmt(t.sr) + " Hz from beat " + fmt(got ? tk->a[0].getNum("beat") : -1));
      unsetenv("AL_NULL_INPUT_RATE");
      unsetenv("AL_NULL_INPUT_TONE");
      unsetenv("AL_NULL_INPUT_CHANNELS");
    }
#endif
    const auto& wave = x.wave().peaks;
    const long filled = std::count_if(wave.begin(), wave.end(), [](float v) { return v > 0; });
    check(sawWave && filled > 100, "The wave of the render is read while it is written (" + std::to_string(filled) + " of " + std::to_string(wave.size()) + " columns)");
    es.stems = true;
    es.mix = false;
    es.tail = 0;
    s.setLoop(false, 0, 1);
    ok = x.start(es, out + "/Only stems.wav", 0, err);
    for (int i = 0; i < 6000 && x.busy(); ++i) { e->poll(); x.poll(); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
    check(ok && x.ok() && !fs::exists(out + "/Only stems.wav") && x.written().size() > 1, "Stems alone: one file per track, no mix (" + std::to_string(x.written().size()) + " files)");
#ifndef _WIN32
    // Capture's sound buffer in the engine: what plays, at the beat it was heard; it stands still in silence; the input too
    {
      setenv("AL_NULL_INPUT_TONE", "440", 1);
      auto spin = [&](double sec) { for (int i = 0; i < (int)(sec * 100); ++i) { e->poll(); std::this_thread::sleep_for(std::chrono::milliseconds(10)); } };
      auto ask = [&](const std::string& l) { std::string a; e->send(l, [&](const std::string& r) { a = r; }); for (int i = 0; i < 60 && a.empty(); ++i) spin(0.05); return frame::Json::parse(a); };
      bool loaded = false;
      e->load(s.sceneJson(48000, dir + "/audio"), dir, [&](bool k, std::string) { loaded = k; });
      for (int i = 0; i < 80 && !loaded; ++i) spin(0.1);
      frame::Json j = ask("{\"cmd\":\"retro\",\"sec\":30,\"src\":\"mix\"}");
      const double gen = j.getNum("gen");
      e->play(4);
      spin(2.2);
      const std::string part = dir + "/part.wav";
      const double h0 = e->heardBeat(0);
      j = ask("{\"cmd\":\"retro\",\"sec\":30,\"since\":0,\"per\":8,\"out\":\"" + part + "\",\"n\":48000}");
      const double h1 = e->heardBeat(0);
      files::Pcm t;
      const double beats = j.getNum("beat", -1), w = j.getNum("w");
      const bool rd2 = files::readAudio(part, t, err);
      check(rd2 && t.frames() == 48000 && rms(t) > 1e-3 && j.getNum("gen") == gen && std::fabs((double)j.find("p")->a.size() - w / 1024) < 3, "the sound buffer keeps the mix: the last second as a file, its peaks");
      check(h0 > 6 && beats > h0 - 0.05 && beats < h1 + 0.3, "and knows the song's beat there: " + fmt(beats) + ", heard " + fmt(h0) + " to " + fmt(h1));
      e->stop();
      spin(2.5);
      const double w1 = ask("{\"cmd\":\"retro\"}").getNum("w");
      spin(0.5);
      j = ask("{\"cmd\":\"retro\",\"out\":\"" + part + "\",\"n\":4800,\"end\":" + std::to_string((long long)(w - 48000)) + "}");
      check(j.getNum("w") == w1 && !j.find("live")->boolean() && !j.find("beat") && j.getNum("frames") == 4800, "in silence it stands still; an older part can still be had");
      j = ask("{\"cmd\":\"retro\",\"sec\":30,\"src\":\"input\",\"c0\":0,\"c1\":1}");
      check(j.find("ok")->boolean() && j.getNum("gen") > gen, "the input as the source: a new, empty buffer");
      spin(0.6);
      j = ask("{\"cmd\":\"retro\",\"out\":\"" + part + "\",\"n\":9600}");
      check(files::readAudio(part, t, err) && t.frames() > 4800 && rms(t) > 0.1, "it keeps what the input hears");
      // recording and monitoring beside it leave it listening
      bool rec = false, done = false;
      e->recordStart("[{\"id\":\"new\",\"ch\":[0,1]}]", dir, [&](bool k, std::string) { rec = k; });
      spin(0.3);
      e->recordStop([&](bool, std::string) { done = true; });
      spin(0.4);
      ask("{\"cmd\":\"vxin\",\"tracks\":\"[]\"}");
      const double w2 = ask("{\"cmd\":\"retro\"}").getNum("w");
      spin(0.3);
      check(rec && done && ask("{\"cmd\":\"retro\"}").getNum("w") > w2, "a recording beside it ends, the buffer listens on");
      j = ask("{\"cmd\":\"retro\",\"sec\":0}");
      check(j.getNum("sec") == 0 && ask("{\"cmd\":\"input\"}").find("ok")->boolean(), "off");
      unsetenv("AL_NULL_INPUT_TONE");
    }
#endif
    // task RECB: where a note played now belongs, and the loop's passes; the input list reaches the engine
    {
      bool loaded = false;
      e->load(s.sceneJson(48000, dir + "/audio"), dir, [&](bool k, std::string) { loaded = k; });
      auto wall = [] { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
      auto spin = [&](double sec) { for (double t = wall(); wall() - t < sec;) { e->poll(); e->beat(wall()); std::this_thread::sleep_for(std::chrono::milliseconds(8)); } };
      for (int i = 0; i < 60 && !loaded; ++i) spin(0.1);
      e->refreshLatency();
      e->setLoop(true, 0, 2);
      int pass = -1, pass2 = -1;
      check(std::isnan(e->heardBeat(0)), "nothing is heard while the song stands");
      e->play(0);
      spin(0.5);
      const double b0 = e->beat(wall()), h0 = e->heardBeat(0, &pass), h1 = e->heardBeat(0.1);
      check(pass == 0 && h0 > 0 && h0 <= b0 + 0.05 && b0 - h0 < 0.4 && std::fabs(h0 - h1 - 0.1 * s.bpm / 60) < 0.02,
            "the beat heard now is just behind the playhead (" + fmt(h0) + " of " + fmt(b0) + "); a key pressed 0.1 s ago lies 0.1 s earlier");
      spin(2 * 60 / s.bpm);
      const double h2 = e->heardBeat(0, &pass2);
      check(pass2 == 1 && h2 >= 0 && h2 < 2, "one loop later it is the second pass (" + std::to_string(pass2) + ", beat " + fmt(h2) + ")");
      std::string ans;
      e->send("{\"cmd\":\"vxin\",\"tracks\":\"[{\\\"id\\\":\\\"" + s.tracks[1].id + "\\\",\\\"ch\\\":[0,1],\\\"mode\\\":\\\"auto\\\",\\\"armed\\\":true}]\"}", [&](const std::string& a) { ans = a; });
      spin(0.3);
      check(ans.find("\"ok\":true") != std::string::npos && ans.find("\"monitoring\":1") != std::string::npos, "the engine takes the monitoring list: " + ans.substr(0, 120));
      e->send("{\"cmd\":\"vxin\",\"tracks\":\"[]\"}", nullptr);
      e->stop();
      spin(0.1);
    }
    check(rd && rms(p) > 0.001, "421Thalamus renders Fractals' first 8 beats into a WAV with sound (rms " + fmt(rms(p) * 1000) + "e-3; " + x.summary() + ")");
    e.reset();
  }
#else
  if (engine) check(false, "--engine needs a build with FN_ENGINE");
#endif

  app.reset();
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
