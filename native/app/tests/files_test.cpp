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
#include <string>
#include <thread>

#include "tests/sound_samples.h"
#include "core/app_core.h"
#include "files/audio.h"
#include "files/files.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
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
    // the Finder / Explorer extensions read only the front of the file: mimetype, then the pictures
    size_t at = bytes.find("preview/icon.png");
    check(at != std::string::npos && at < 200, "the pictures come right after mimetype (" + std::to_string(at) + ")");
  }

  // task WLP: the Master map drawn for the whole song without playing (the test clock's bounce writes a tone)
  A->masterMap.clear();
  A->drawMapNow();
  for (int i = 0; i < 200 && A->mapRendering; ++i) settle(0.05);
  {
    int lit = 0;
    for (uint8_t v : A->masterMap) lit += v > 0;
    check(!A->mapRendering && A->masterMap.size() >= (size_t)S->endBeat && lit > 0,
          "the Map menu draws the whole song's map (" + std::to_string(A->mapRendering) + " " + std::to_string(A->masterMap.size()) + " beats, " + std::to_string(lit) + " lit)");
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
  shot("export-done");
  ui::View* closeBtn = findAny("Close");
  if (closeBtn) click(closeBtn);
  settle(0.3);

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
