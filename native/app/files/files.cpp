// Fortuan Native (task NUI stage 16): see files.h.
#include "files/files.h"
#include "pianoroll/midi_file.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <random>
#include <fstream>
#include <set>

#include "arrange/arrange.h"
#include "clips/clips.h"
#include "core/ui/view.h"
#include "core/ui/widgets.h"
#include "frame/frame.h"
#include "frame/settings.h"
#include "include/codec/SkCodec.h"
#include "include/codec/SkJpegDecoder.h"
#include "include/codec/SkPngDecoder.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkData.h"
#include "include/core/SkImage.h"
#include "include/core/SkRRect.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkJpegEncoder.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/platform.h"
#include "samples/library.h"
#include "song/engine.h"
#include "song/song.h"
#include "core/ui/win_tab.h"
#include "core/safe_text.h"

namespace fn::files {
namespace fs = std::filesystem;
using frame::Json;

// ------------------------------------------------------------------------------------------------ settings

static double choiceNum(const frame::Prefs& p, const char* id, double def) {
  Json v = p.get(id);
  if (v.type == Json::Num) return v.num();
  std::string s = v.str();
  if (s.empty() || s == "off" || s == "project") return def;
  char* e = nullptr;
  double d = std::strtod(s.c_str(), &e);
  return e && e != s.c_str() ? d : def;
}

ExportSettings ExportSettings::fromPrefs(const frame::Prefs& p) {
  ExportSettings e;
  std::string f = p.text("export.format");
  e.format = f == "flac" ? Format::Flac : f == "mp3" ? Format::Mp3 : Format::Wav;
  e.bits = (int)choiceNum(p, "export.bitDepth", 24);
  if (e.format == Format::Flac) e.bits = std::min(e.bits, 24);
  e.mp3Kbps = (int)choiceNum(p, "export.mp3", 320);
  e.rate = choiceNum(p, "export.rate", 48000);
  if (e.format == Format::Mp3 && e.rate != 44100 && e.rate != 48000) e.rate = 48000;
  e.range = p.text("export.range");
  if (e.range.empty()) e.range = "song";
  e.tail = choiceNum(p, "export.tail", 2);
  e.lufs = choiceNum(p, "export.loudness", 0);
  e.normPeak = choiceNum(p, "export.normalize", 1);
  e.limiter = p.get("export.truePeak").boolean(true);
  e.ceiling = choiceNum(p, "export.ceiling", -1);
  e.dither = p.text("export.dither");
  if (e.dither.empty()) e.dither = "tpdf";
  e.flacBest = p.text("export.flac") != "fast";
  e.report = p.get("export.report").boolean(true);
  e.stems = p.flag("export.stems");
  e.midi = p.flag("export.midi");
  e.stemsByGroup = p.flag("export.stemsByGroup");
  e.fileName = p.text("export.fileName");
  if (e.fileName.empty()) e.fileName = "{song}";
  return e;
}

namespace {
using Values = std::vector<std::pair<std::string, Json>>;
const char* const kKept[] = {"export.format", "export.bitDepth", "export.mp3", "export.rate", "export.range", "export.tail", "export.loudness",
                             "export.normalize", "export.truePeak", "export.ceiling", "export.dither"};
constexpr const char* kOwn = "own:";  // a preset of your own: "own:<name>", its rows in the pref "export.own"

Values presetValues(const frame::Prefs& p, const std::string& preset) {
  if (preset == "streaming") return {{"export.format", "wav"}, {"export.bitDepth", "24"}, {"export.rate", "44100"}, {"export.loudness", "-14"}, {"export.truePeak", true}, {"export.ceiling", "-1"}};
  if (preset == "apple") return {{"export.format", "wav"}, {"export.bitDepth", "24"}, {"export.rate", "48000"}, {"export.loudness", "-16"}, {"export.truePeak", true}, {"export.ceiling", "-1"}};
  if (preset == "club") return {{"export.format", "wav"}, {"export.bitDepth", "24"}, {"export.rate", "48000"}, {"export.loudness", "-9"}, {"export.truePeak", true}, {"export.ceiling", "-0.5"}};
  if (preset == "cd") return {{"export.format", "wav"}, {"export.bitDepth", "16"}, {"export.rate", "44100"}, {"export.dither", "shaped"}, {"export.truePeak", true}, {"export.ceiling", "-1"}};
  if (preset == "archive") return {{"export.format", "wav"}, {"export.bitDepth", "32"}, {"export.rate", "project"}, {"export.loudness", "off"}, {"export.normalize", "off"}, {"export.truePeak", false}};
  if (preset.rfind(kOwn, 0) == 0) {
    const Json all = p.get("export.own");
    if (const Json* one = all.find(preset.substr(4))) return one->o;
  }
  return {};
}
}  // namespace

void applyExportPreset(frame::Prefs& p, const std::string& preset) {
  for (auto& [id, v] : presetValues(p, preset)) p.set(id, v);
}

void listExportPresets(const frame::Prefs& p) {
  std::vector<std::string> o;
  for (auto& t : frame::settingsSchema()) for (auto& r : t.rows) if (r.id == "export.preset") o = r.options;
  for (auto& kv : p.get("export.own").o) o.push_back(kOwn + kv.first + "|" + kv.first);
  frame::settingChoices()["export.preset"] = std::move(o);
}

void saveExportPreset(frame::Prefs& p, const std::string& typed) {
  std::string name;
  for (char c : utf8::cut(typed, 60)) if (c != '|') name += c;  // '|' parts a choice's value from its name
  if (name.empty()) return;
  Json all = p.get("export.own"), one = Json::object();
  for (const char* id : kKept) one.set(id, p.get(id));
  all.set(name, one);
  p.set("export.own", all);
  listExportPresets(p);
  p.set("export.preset", kOwn + name);
}

bool deleteExportPreset(frame::Prefs& p) {
  const std::string cur = p.text("export.preset");
  if (cur.rfind(kOwn, 0) != 0) return false;
  Json all = p.get("export.own"), left = Json::object();
  for (auto& kv : all.o) if (kv.first != cur.substr(4)) left.set(kv.first, kv.second);
  p.set("export.own", left);
  p.set("export.preset", "custom");
  listExportPresets(p);
  return true;
}

// picking a preset fills the rows; changing one of its rows by hand makes it "Your own choices" again
void watchExportPresets(frame::Prefs& p) {
  listExportPresets(p);
  auto busy = std::make_shared<bool>(false);
  p.observe([&p, busy](const std::string& id) {
    if (*busy || id.rfind("export.", 0) != 0) return;
    const std::string cur = p.text("export.preset");
    if (id == "export.preset") {
      *busy = true;
      applyExportPreset(p, cur);
      *busy = false;
      return;
    }
    for (auto& [k, v] : presetValues(p, cur))
      if (k == id && p.get(id).dump() != v.dump()) { p.set("export.preset", "custom"); return; }
  });
}

std::string exportFileName(const std::string& pattern, const std::string& songName) {
  std::string out, pat = pattern.empty() ? "{song}" : pattern;
  char date[16];
  std::time_t t = std::time(nullptr);
  std::strftime(date, sizeof date, "%Y-%m-%d", std::localtime(&t));
  for (size_t i = 0; i < pat.size();) {
    if (pat.compare(i, 6, "{song}") == 0) { out += songName.empty() ? "Song" : songName; i += 6; }
    else if (pat.compare(i, 6, "{date}") == 0) { out += date; i += 6; }
    else out += pat[i++];
  }
  for (char& c : out) if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') c = '-';
  return out.empty() ? "Song" : out;
}

static void exportRange(const song::Song& s, const ExportSettings& es, double cursor, double& from, double& to) {
  if (es.range == "loop" && s.loopB > s.loopA) { from = s.loopA; to = s.loopB; }
  else if (es.range == "playhead") { from = std::max(0.0, cursor); to = std::max(from + 1, s.endBeat); }
  else { from = 0; to = std::max(1.0, s.endBeat); }
}

std::vector<std::string> exportCheck(const song::Song& s, const ExportSettings& es, double cursor, const std::string& outDir) {
  std::vector<std::string> o;
  auto n = [](size_t k, const char* one, const char* many) { return std::to_string(k) + " " + (k == 1 ? one : many); };
  double from = 0, to = 0;
  exportRange(s, es, cursor, from, to);
  size_t inside = 0, lost = 0, muted = 0, stems = 0;
  std::string solo;
  size_t solos = 0;
  std::set<std::string> gone;
  std::error_code ec;
  for (auto& t : s.tracks) {
    if (t.solo) { ++solos; if (solo.empty()) solo = t.name; }
    if (t.bus) continue;
    if (t.mute && !t.clips.empty()) ++muted;
    if (!t.mute && !t.clips.empty()) ++stems;
    for (auto& c : t.clips) {
      if (c.mute || c.start + c.len <= from || c.start >= to) continue;
      ++inside;
      if (c.midi || c.buf.empty() || t.mute) continue;
      const std::string w = s.wavPath(c.buf);
      if ((w.empty() || !fs::exists(fs::u8path(w), ec)) && gone.insert(c.buf).second) ++lost;
    }
  }
  if (!inside) o.push_back(es.range == "song" ? "The song has no clips yet" : es.range == "loop" ? "There is nothing inside the loop" : "There is nothing after the playhead");
  if (solos) o.push_back(solos == 1 ? "“" + solo + "” is on solo: only what it lets through is exported" : n(solos, "track is", "tracks are") + " on solo: only those are exported");
  if (muted) o.push_back(n(muted, "track with clips is", "tracks with clips are") + " muted and will not be heard");
  if (lost) o.push_back(n(lost, "sample is", "samples are") + " missing and will be silent");
  if (s.masterDb <= -59.9) o.push_back("The master fader is all the way down");
  if (!es.limiter && es.lufs == 0 && es.normPeak > 0 && es.bits < 32) o.push_back("No limiter and no loudness target: peaks above 0 dB will clip");
  if (!outDir.empty()) {
    const double secs = (to - from) * 60 / std::max(20.0, s.bpm) + es.tail;
    const double per = es.format == Format::Mp3 ? es.mp3Kbps * 125.0 : es.rate * 2 * es.bits / 8 * (es.format == Format::Flac ? 0.7 : 1);
    const double need = secs * per * (double)((es.mix || !es.stems ? 1 : 0) + (es.stems ? stems : 0)) + secs * es.rate * 8;
    const fs::space_info sp = fs::space(fs::u8path(outDir), ec);
    if (!ec && (double)sp.available < need) {
      char b[96];
      std::snprintf(b, sizeof b, "The disk has %.1f GB left, this export needs about %.1f GB", (double)sp.available / 1e9, need / 1e9);
      o.push_back(b);
    }
  }
  return o;
}

std::string nextVersion(const std::string& path) {
  const fs::path p = fs::u8path(path);
  auto u = [](const fs::path& x) { auto s = x.u8string(); return std::string(s.begin(), s.end()); };
  std::string stem = u(p.stem());
  int v = 1;
  size_t k = stem.size();
  while (k > 0 && std::isdigit((unsigned char)stem[k - 1])) --k;
  if (k < stem.size() && stem.size() - k < 6 && k >= 2 && stem[k - 1] == 'v' && stem[k - 2] == ' ') { v = std::atoi(stem.c_str() + k); stem.resize(k - 2); }
  std::error_code ec;
  for (;;) {
    const fs::path f = p.parent_path() / fs::u8path(stem + " v" + std::to_string(++v) + u(p.extension()));
    if (!fs::exists(f, ec)) return u(f);
  }
}

// ------------------------------------------------------------------------------------------------ exporter

Exporter::Exporter(song::Song& s, song::Engine& e, std::string workDir) : fSong(s), fEngine(e), fWork(std::move(workDir)) {}
Exporter::~Exporter() {
  if (fState == Bouncing) fEngine.cancelBounce();
  if (fWorker.joinable()) fWorker.join();
}

static std::string withExt(const std::string& path, Format f) {
  fs::path p(path);
  p.replace_extension(formatExt(f));
  return p.string();
}

bool Exporter::start(const ExportSettings& es, const std::string& outPath, double cursor, std::string& err) {
  if (busy()) { err = "an export is already running"; return false; }
  if (fSong.tracks.empty()) { err = "the song is empty"; return false; }
  fES = es;
  exportRange(fSong, es, cursor, fFrom, fTo);
  fMain = withExt(outPath, es.format);
  fJobs.clear();
  fWritten.clear();
  fSummary.clear();
  fOk = false;
  fCancel = false;
  const std::string main = withExt(outPath, es.format);
  if (es.mix || !es.stems) fJobs.push_back({"the song", main, {}});
  const size_t first = fJobs.size();
  if (es.stems) {
    fs::path base(main);
    const std::string dir = (base.parent_path() / (base.stem().string() + " stems")).string();
    std::error_code ec;
    fs::create_directories(dir, ec);
    // which tracks each stem keeps: one per playing track, or one per top-level group (its members) and loose track
    std::vector<std::pair<std::string, std::vector<std::string>>> stems;
    auto rootOf = [&](const song::Track& t) {
      std::string g = t.grp, top;
      for (int guard = 0; !g.empty() && guard < 64; ++guard) {
        top = g;
        int gi = fSong.trackIndex(g);
        g = gi >= 0 ? fSong.tracks[gi].grp : "";
      }
      return top;
    };
    for (const song::Track& t : fSong.tracks) {
      if (t.bus || t.mute || t.clips.empty()) continue;
      std::string key = es.stemsByGroup ? rootOf(t) : "";
      std::string name = t.name;
      if (!key.empty()) { int gi = fSong.trackIndex(key); name = gi >= 0 ? fSong.tracks[gi].name : key; }
      else key = t.id;
      auto it = std::find_if(stems.begin(), stems.end(), [&](auto& s) { return s.first == key; });
      if (it == stems.end()) {
        stems.push_back({key, {t.id}});
        fJobs.push_back({name, "", {}});
      } else {
        it->second.push_back(t.id);
      }
    }
    // file names (unique) and the kept tracks
    std::set<std::string> used;
    for (size_t i = 0; i < stems.size(); ++i) {
      Job& j = fJobs[first + i];
      std::string n = exportFileName(j.name, ""), u = n;
      for (int k = 2; used.count(u); ++k) u = n + " " + std::to_string(k);
      used.insert(u);
      j.out = withExt((fs::path(dir) / (std::to_string(i + 1) + " " + u)).string(), es.format);
      j.only = stems[i].second;
    }
  }
  if (fJobs.empty()) { err = "no track has clips to export"; return false; }
  std::error_code ec;
  fs::create_directories(fWork, ec);
  fAt = 0;
  next();
  return true;
}

void Exporter::next() {
  if (fCancel) { finish(false, "Export cancelled"); return; }
  if (fAt >= fJobs.size()) {
    if (fES.midi) {
      const std::string notes = pr::midiFile(fSong, {}), out = fs::path(fMain).replace_extension(".mid").string();
      if (!notes.empty()) {
        std::ofstream o(out, std::ios::binary);
        o << notes;
        o.close();
        if (!o) { finish(false, "Could not write " + out); return; }
        fWritten.push_back(out);
      }
    }
    char b[160];
    std::snprintf(b, sizeof b, "Exported %zu file%s", fWritten.size(), fWritten.size() == 1 ? "" : "s");
    finish(true, b + (fSummary.empty() ? "" : "\n" + fSummary));
    return;
  }
  const Job& j = fJobs[fAt];
  song::Engine::BounceJob b;
  auto lanes = [&](const Job& x) { song::Song::AutoArgs a; a.only = x.only; return fSong.autoListJson(a); };  // a stem: no lane opens a muted track
  b.scene = j.only.empty() ? fSong.sceneJson(fES.rate, fSong.audioDir()) : fSong.sceneJsonOnly(fES.rate, fSong.audioDir(), j.only);
  b.autoList = lanes(j);
  b.out = bounceFile(0);
  // stems are made side by side, one on each core but one. A plug-in has one copy in the whole app: then one after the other
  fN = 1;
  const size_t side = std::clamp<size_t>(std::thread::hardware_concurrency(), 2, 9) - 1;
  if (!j.only.empty() && b.scene.find("\"vst3\"") == std::string::npos)
    for (; fN < side && fAt + fN < fJobs.size(); ++fN) {
      const Job& x = fJobs[fAt + fN];
      b.more.push_back({fSong.sceneJsonOnly(fES.rate, fSong.audioDir(), x.only), bounceFile(fN), lanes(x)});
    }
  b.from = fFrom;
  b.to = fTo;
  b.tail = fES.tail;
  b.rate = fES.rate;
  b.seed = fSong.exportSeed();
  fState = Bouncing;
  fWave.start(b.out, fSong.tempo.span(fFrom, fTo) * fES.rate + fES.tail * fES.rate);
  fEngine.bounce(b, fWork, [this](bool ok, std::string res) { bounced(ok, res); });
}

void Exporter::bounced(bool ok, const std::string& res) {
  fWave.done();
  if (!ok) { finish(false, "421Thalamus could not render " + fJobs[fAt].name + ": " + utf8::cut(res, 200)); return; }
  if (fCancel) { finish(false, "Export cancelled"); return; }
  fState = Processing;
  fWorkDone = false;
  if (fWorker.joinable()) fWorker.join();
  std::vector<Job> js(fJobs.begin() + (long)fAt, fJobs.begin() + (long)(fAt + fN));
  std::vector<std::string> srcs;
  for (size_t k = 0; k < fN; ++k) srcs.push_back(bounceFile(k));
  const ExportSettings es = fES;
  const long long seed = fSong.exportSeed();
  fWorker = std::thread([this, js, es, srcs, seed] {
    // one file: read, finished and written; "" = done, else what went wrong
    auto write = [&](size_t k) -> std::string {
      const Job& j = js[k];
      const std::string& src = srcs[k];
      const bool mainFile = j.only.empty();
      Pcm pcm;
      std::string err;
      bool ok = readAudio(src, pcm, err);
      std::error_code ec;
      fs::remove(src, ec);
      if (ok) {
        PostOpts po;
        // the loudness target and normalise act on the song only: stems keep their share of the mix
        po.lufsTarget = mainFile ? es.lufs : 0;
        po.normalizePeak = mainFile ? es.normPeak : 1;
        po.limiter = es.limiter && mainFile;
        po.ceiling = es.ceiling;
        PostReport r = postProcess(pcm, po);
        WriteOpts wo;
        wo.format = es.format;
        wo.bits = es.bits;
        wo.mp3Kbps = es.mp3Kbps;
        wo.dither = es.dither != "off";
        wo.shape = es.dither == "shaped";
        wo.flacBest = es.flacBest;
        // the dither's noise: the song's own, or another one each time
        if (seed != 1) wo.seed = seed < 0 ? std::random_device{}() | 1u : (uint32_t)(seed * 2654435761u) | 1u;
        ok = writeAudio(j.out, pcm, wo, err);
        if (ok && mainFile && es.report) {
          std::string t = reportText("Fortuan export report", r, fs::path(j.out).filename().string());
          FILE* f = std::fopen((fs::path(j.out).replace_extension("").string() + " report.txt").c_str(), "wb");
          if (f) { std::fwrite(t.data(), 1, t.size(), f); std::fclose(f); }
        }
        if (ok && mainFile) {
          char b[160];
          std::snprintf(b, sizeof b, "%.1f LUFS, true peak %.1f dBTP", r.after.integrated, r.after.truePeak);
          fWorkErr = b;
        }
      }
      return ok ? "" : j.out + ": " + (err.empty() ? "it did not work" : err);
    };
    std::atomic<size_t> next{0};
    std::vector<std::string> errs(js.size());
    auto work = [&] { for (size_t k; (k = next++) < js.size();) errs[k] = write(k); };
    std::vector<std::thread> team;
    for (size_t t = 1; t < std::min<size_t>({js.size(), 4, std::max(1u, std::thread::hardware_concurrency())}); ++t) team.emplace_back(work);  // at most 4: each holds its whole file in memory
    work();
    for (auto& t : team) t.join();
    fWorkOk = true;
    for (auto& e : errs) if (!e.empty() && fWorkOk) { fWorkOk = false; fWorkErr = e; }
    fWorkDone = true;
  });
}

// the wave of the file being rendered, read from the part that is on disk already (a float WAV, two channels)
void BounceWave::start(const std::string& path, double frames) {
  if (fFile) std::fclose(fFile);
  fFile = nullptr;
  fPath = path;
  fFrames = std::max(1.0, frames);
  fAt = 0;
  peaks.assign(kBins, 0);
  std::error_code ec;
  fs::remove(path, ec);  // never the wave of the file before
}
void BounceWave::done() {
  if (fFile) std::fclose(fFile);
  fFile = nullptr;
}
bool BounceWave::read() {
  if (!fFile) {
    fFile = fPath.empty() ? nullptr : std::fopen(fPath.c_str(), "rb");
    if (!fFile) return false;
  }
  float buf[2 * 8192];
  bool any = false;
  for (int k = 0; k < 24; ++k) {  // at most 1.5 MB a call: it catches up over the next frames
    std::fseek(fFile, (long)(kHead + fAt * 8), SEEK_SET);
    const size_t n = std::fread(buf, 8, 8192, fFile);
    if (!n) break;
    for (size_t i = 0; i < n; ++i) {
      const size_t bin = std::min((size_t)kBins - 1, (size_t)((double)(fAt + i) / fFrames * kBins));
      const float a = std::max(std::fabs(buf[2 * i]), std::fabs(buf[2 * i + 1]));
      if (a > peaks[bin]) peaks[bin] = a;
    }
    fAt += n;
    any = true;
  }
  return any;
}

void Exporter::poll() {
  fEngine.poll();  // the engine's answers (the bounce) come through its poll
  if (fState == Processing && fWorkDone.load()) {
    fWorker.join();
    fState = Idle;
    if (!fWorkOk) { finish(false, "Could not write " + fWorkErr); return; }
    for (size_t k = 0; k < fN; ++k) fWritten.push_back(fJobs[fAt + k].out);
    if (fJobs[fAt].only.empty()) fSummary = fWorkErr;
    fAt += fN;
    fN = 1;
    next();
  }
}

void Exporter::finish(bool ok, const std::string& msg) {
  fState = Idle;
  fOk = ok;
  fSummary = msg;
  if (onDone) onDone();
}

double Exporter::progress() const {
  if (fJobs.empty()) return 0;
  double part = fState == Bouncing ? 0.8 * std::clamp(fEngine.bounceProgress(), 0.0, 1.0) : fState == Processing ? 0.9 : 0;
  return std::min(1.0, (fAt + part * fN) / (double)fJobs.size());
}

std::string Exporter::status() const {
  if (!busy()) return fSummary;
  char b[200];
  const Job& j = fJobs[std::min(fAt, fJobs.size() - 1)];
  const char* what = fState == Bouncing ? "Rendering" : "Writing";
  const int pct = (int)std::round(progress() * 100);
  if (fN > 1) std::snprintf(b, sizeof b, "%s %zu to %zu of %zu at once · %d%%", what, fAt + 1, fAt + fN, fJobs.size(), pct);
  else std::snprintf(b, sizeof b, "%s %s (%zu of %zu) · %d%%", what, j.name.c_str(), fAt + 1, fJobs.size(), pct);
  return b;
}

void Exporter::cancel() {
  fCancel = true;
  if (fState == Bouncing) fEngine.cancelBounce();
}

// ------------------------------------------------------------------------------------------------ the Export window
namespace {
using namespace ui;

// the picture of the render: what is done so far, from left to right
class WaveView : public ui::View {
 public:
  explicit WaveView(Exporter& ex) : fEx(ex) { height(64); }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    const SkRect b = bounds();
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(x.th.display);
    c->drawRoundRect(b, 6, 6, p);
    const auto& w = fEx.wave().peaks;
    if (w.empty()) return;
    p.setColor(x.th.accent);
    const float step = b.width() / (float)w.size(), mid = b.centerY(), half = b.height() / 2 - 4;
    for (size_t i = 0; i < w.size(); ++i) {
      const float h = std::min(1.f, w[i]) * half;
      if (w[i] > 0) c->drawRect(SkRect::MakeLTRB(b.left() + step * i, mid - h - 0.5f, b.left() + step * (i + 1) - 0.4f, mid + h + 0.5f), p);
    }
  }
  std::string describe() const override { return "export wave"; }

 private:
  Exporter& fEx;
};

// Settings > Look > Sunrise on long jobs: a sun that rises over the horizon while the file is rendered, a tick every 10 %
class SunView : public ui::View {
 public:
  explicit SunView(Exporter& ex) : fEx(ex) { height(76); }
  void step() {  // drawn again only when the sun has moved
    const double q = fEx.progress();
    if (std::fabs(q - fQ) >= 0.004) { fQ = q; invalidate(); }
  }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    const SkRect b = bounds();
    const float r = 46, cx = b.centerX(), cy = b.bottom() - 8;
    SkPaint p;
    p.setAntiAlias(true);
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1);
    p.setColor(ui::withAlpha(x.th.mut, 0.6f));
    c->drawLine(cx - r - 16, cy, cx + r + 16, cy, p);
    p.setColor(x.th.mut);
    for (int i = 0; i <= 10; ++i) {
      const float a = 3.14159265f * i / 10, k = r + 5, l = k + (i % 5 ? 4 : 8);
      c->drawLine(cx - k * std::cos(a), cy - k * std::sin(a), cx - l * std::cos(a), cy - l * std::sin(a), p);
    }
    const SkRect o = SkRect::MakeLTRB(cx - r, cy - r, cx + r, cy + r);
    p.setStrokeWidth(2);
    p.setColor(ui::withAlpha(x.th.unit, 0.18f));
    c->drawArc(o, 180, 180, false, p);
    p.setColor(x.th.unit);
    c->drawArc(o, 180, (float)(180 * fQ), false, p);
    p.setStyle(SkPaint::kFill_Style);
    p.setColor(x.th.unit);
    const float a = (float)(3.14159265 * fQ);
    c->drawCircle(cx - r * std::cos(a), cy - r * std::sin(a), 5, p);
  }
  std::string describe() const override { return "export sunrise"; }

 private:
  Exporter& fEx;
  double fQ = 0;
};

// one of the large choices at the top of the window: lit while its preset is the picked one
class BigChoice : public View {
 public:
  BigChoice(frame::Prefs& p, std::string preset, std::string title, std::string what) : fPrefs(p), fPreset(std::move(preset)), fTitle(std::move(title)) {
    height(56).padding(9).gap(2).grow();
    add<Label>(fTitle, 3, Label::Ink, 600);
    add<Label>(std::move(what), 1, Label::Lab);
  }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    ui::Face f;
    f.on = lit();
    f.hot = hovered();
    f.down = fDown;
    ui::flatFace(c, x.th, bounds(), f);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down && e.button == 0) { fDown = true; invalidate(); return true; }
    if (e.kind == PointerEvent::Up && fDown) {
      fDown = false;
      invalidate();
      if (bounds().contains(p.x(), p.y())) fPrefs.set("export.preset", Json(fPreset));
      return true;
    }
    return false;
  }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Enter) return false;
    fPrefs.set("export.preset", Json(fPreset));
    return true;
  }
  bool canFocus() const override { return true; }
  bool lit() const { return fPrefs.text("export.preset") == fPreset; }
  std::string describe() const override { return fTitle; }

 private:
  frame::Prefs& fPrefs;
  std::string fPreset, fTitle;
  bool fDown = false;
};

class ExportPanel : public Box {
 public:
  ExportPanel(FileServices& fsv, frame::AppFrame& fr, Exporter& ex, bool stemsOnly, std::function<void(ExportPanel*)> go,
              std::function<std::vector<std::string>()> look, std::string again)
      : Box(Box::Panel2, 8, true), fFr(fr), fEx(ex), fGo(std::move(go)), fLook(std::move(look)) {
    width(560).padding(14).gap(8);
    outset = 14;
    View* top = add<View>();
    top->row().alignItems(1).gap(10);
    if (stemsOnly) top->add<Label>("One file per track", 2, Label::Lab);
    ui::addWinTab(this, top, stemsOnly ? "Export stems" : "Export", [this] {
      if (fEx.busy()) fEx.cancel();
      else window()->closeLayer(this);
    }, [this] {
      return std::vector<ui::MenuItem>{{"Save as preset…", [this] { fFr.cmds.run("export.savePreset"); }},
                                       {"Delete preset", [this] { fFr.cmds.run("export.deletePreset"); }}};
    });
    View* big = add<View>();
    big->row().gap(8);
    fBig = {big->add<BigChoice>(fr.prefs, "streaming", "Streaming", "Spotify, YouTube: -14 LUFS"),
            big->add<BigChoice>(fr.prefs, "club", "Club", "Loud and full: -9 LUFS"),
            big->add<BigChoice>(fr.prefs, "archive", "Archive", "Exactly as mixed, 32 bit")};
    auto* sv = add<ScrollView>();
    sv->height(330);
    sv->content()->addChild(frame::makeSettingsList(fr.prefs, {"export.preset", "export.format", "export.bitDepth", "export.flac", "export.mp3", "export.rate", "export.range",
                                                             "export.tail", "export.loudness", "export.normalize", "export.truePeak", "export.ceiling",
                                                             "export.dither", "export.seedOn", "export.seed", "export.midi", "export.stems", "export.stemsByGroup", "export.report", "export.fileName"},
                                                       [this](const std::string& id) { fFr.cmds.run(id); }));
    View* pre = add<View>();
    pre->row().gap(8);
    pre->add<Button>("Save as preset…", [this] { fFr.cmds.run("export.savePreset"); });
    pre->add<Button>("Delete preset", [this] { fFr.cmds.run("export.deletePreset"); });
    fSun = add<SunView>(fEx);
    fSun->setHidden(true);
    fWave = add<WaveView>(fEx);
    fWave->setHidden(true);
    fCheck = add<View>();
    fCheck->gap(2);
    fStatus = add<Label>("", 2, Label::Lab);
    View* row = add<View>();
    row->row().alignItems(1).gap(8);
    row->add<View>()->grow();
    fClose = row->add<Button>("Close", [this] {
      if (fEx.busy()) fEx.cancel();
      else window()->closeLayer(this);
    });
    fAgain = row->add<Button>("Export again", [this, &fsv] { if (!fEx.busy()) fsv.exportAgain(); });
    fAgain->tip = again.empty() ? "Once more with these choices, as the next version" : "Once more with these choices, as " + again;
    fAgain->setHidden(again.empty());  // this song was not exported yet
    fStart = row->add<Button>("Export…", [this] { if (!fEx.busy() && fGo) fGo(this); });
    fStart->setOn(true);
    lookNow();
    fObs = fr.prefs.observe([this](const std::string& id) {
      if (id.rfind("export.", 0) != 0) return;
      for (BigChoice* b : fBig) b->invalidate();
      if (!fEx.busy()) lookNow();
    });
  }
  ~ExportPanel() override { fFr.prefs.unobserve(fObs); }
  // the short check: what this export would do that may not be meant
  void lookNow() {
    fCheck->clearChildren();
    for (auto& l : fLook ? fLook() : std::vector<std::string>{}) fCheck->add<Label>("⚠ " + l, 2, Label::Ink);
    fCheck->setHidden(fCheck->children().empty());
  }
  void running() {
    fClose->setText("Cancel");
    fWave->setHidden(false);
    fAgain->setHidden(false);
    fAgain->tip = "Once more with these choices, as the next version";
    fSun->setHidden(!fFr.prefs.flag("look.sunrise"));
    fStatus->setText(fEx.status());
    animate();
  }
  bool tick(double now) override {
    fEx.poll();
    if (fStatus->text() != fEx.status()) fStatus->setText(fEx.status());
    if (!fSun->hidden()) fSun->step();
    if (fEx.busy()) {
      if (now - fWaveT > 0.1 && fEx.wave().read()) { fWaveT = now; fWave->invalidate(); }
      return true;
    }
    fClose->setText("Close");
    fSun->setHidden(true);
    return false;
  }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape && !fEx.busy()) { window()->closeLayer(this); return true; }
    return false;
  }
  Label* status() const { return fStatus; }

 private:
  frame::AppFrame& fFr;
  Exporter& fEx;
  std::function<void(ExportPanel*)> fGo;
  std::function<std::vector<std::string>()> fLook;
  std::vector<BigChoice*> fBig;
  int fObs = 0;
  View* fCheck;
  Label* fStatus;
  Button *fClose, *fStart, *fAgain;
  WaveView* fWave;
  SunView* fSun;
  double fWaveT = 0;
};

// an audio file as the song's own: WAV, FLAC, OGG, M4A and MP3 by their bytes, AIFF through the Sample browser's reader. It keeps its
// own sample rate; the engine converts it when the song is loaded.
bool loadForSong(const std::string& path, Pcm& p, std::string& err) {
  std::string low = path;
  for (char& c : low) c = (char)std::tolower((unsigned char)c);
  if (fs::path(low).extension().string().rfind(".aif", 0) == 0) {
    smp::Pcm a;
    if (!smp::decodeFile(path, a, 1e9, &err)) return false;
    p.sr = a.sr;
    p.L = std::move(a.L);
    if (a.ch > 1) p.R = std::move(a.R); else p.R.clear();
    return true;
  }
  return readAudio(path, p, err);
}
}  // namespace

// ------------------------------------------------------------------------------------------------ services

FileServices::FileServices(Host& host, ui::Window& win, frame::AppFrame& frame, ui::ArrangeScreen* arr)
    : fHost(host), fWin(win), fFrame(frame), fArr(arr) {
  sk_sp<SkFontMgr> fonts = host.fontMgr();
  song::Song::previews = [fonts, this](const song::Song& s) -> std::vector<std::pair<std::string, std::string>> {
    if (!fFrame.prefs.flag("project.pictures")) return {{"preview/icon.png", ""}, {"preview/wide.png", ""}};
    return songPreviews(s, fonts);
  };
  watchExportPresets(fFrame.prefs);
  registerCommands();
  installRecord();
  if (fArr) installSound();
}
FileServices::~FileServices() { frame::settingLive()["export.seed"] = {}; uninstallRecord(); uninstallSound(); }

void FileServices::registerCommands() {
  auto C = [this](const char* id, const char* title, const char* group, std::function<void()> run, Key key = Key::Unknown, uint32_t mods = 0,
                  const char* kw = "") {
    frame::CommandDef d;
    d.id = id; d.title = title; d.group = group; d.run = std::move(run); d.key = key; d.mods = mods; d.keywords = kw;
    fFrame.cmds.add(std::move(d));
  };
  C("file.saveAs", "Save As…", "File", [this] { saveAs(); }, Key::S, kPrimary | kShift, "save copy new name");
  C("file.export", "Export…", "File", [this] { openExport(false); }, Key::E, kPrimary | kShift, "bounce render mixdown wav flac mp3");
  C("file.quickMix", "Quick export: mixdown", "File", [this] { quickExport(false); }, Key::Unknown, 0, "bounce render fast");
  C("file.quickStems", "Quick export: stems", "File", [this] { quickExport(true); }, Key::Unknown, 0, "bounce render tracks fast");
  C("file.exportStems", "Export stems…", "File", [this] { openExport(true); }, Key::Unknown, 0, "bounce render tracks separately");
  if (fArr) fArr->importAudioAt = [this](int track, double beat) {  // a double-click on an empty audio track
    fHost.openFileDialog([this, track, beat](std::vector<std::string> paths) {
      if (addAudio) { addAudio(std::move(paths), track, beat); return; }
      int n = 0;
      std::string err;
      for (auto& p : paths) if (placeAudioAt(p, track, beat, err)) ++n;
      if (!n && !paths.empty()) fWin.notify("Could not place the audio: " + err, 3);
    });
  };
  C("file.exportStemsOnly", "Export stems (one file per track)…", "File", [this] { openExport(true, true); }, Key::Unknown, 0, "bounce render tracks only");
  C("file.exportAgain", "Export again (the next version)", "File", [this] { exportAgain(); }, Key::E, kPrimary | kAlt, "bounce render repeat version last");
  C("export.savePreset", "Save the export choices as a preset…", "File", [this] {
    ui::askText(fWin, "Name this export preset", "My export", [this](const std::string& n) {
      if (n.empty()) return;
      saveExportPreset(fFrame.prefs, n);
      fWin.notify("Export preset “" + n + "” saved on this computer", 1);
    });
  }, Key::Unknown, 0, "mixdown settings");
  C("export.seed", "New seed for this song's renders", "File", [this] {
    song::Song* s = fArr ? fArr->song() : nullptr;
    if (!s) { fWin.notify("Open a song first", 0); return; }
    s->setSongKey("seed", fm::Value::num((double)(std::random_device{}() % 1000000000u)));
    fArr->edited(false);
    fWin.notify("New seed: " + std::to_string((long long)s->value().get("seed").num()) + ". Reverbs and dither come out a little differently, then stay that way", 1);
  }, Key::Unknown, 0, "random export same sound reverb dither");
  frame::settingLive()["export.seed"].button = [] { return std::string("New seed"); };
  frame::settingLive()["export.seed"].hint = [this] {
    const song::Song* s = fArr ? fArr->song() : nullptr;
    const long long n = s ? s->exportSeed() : -1;
    return n < 0 ? std::string("Fixed seed is off: every export draws new random numbers") : "Now " + std::to_string(n) + ", saved in the song. The same song with the same seed gives the same file";
  };
  C("export.deletePreset", "Delete the picked export preset", "File", [this] {
    if (deleteExportPreset(fFrame.prefs)) fWin.notify("Preset deleted", 1);
    else fWin.notify("Pick one of your own presets to delete it. The built-in ones stay", 0);
  }, Key::Unknown, 0, "mixdown settings");
  C("arr.placeAudio", "Place an audio file at the playhead…", "File", [this] { importAudio(); }, Key::I, kPrimary | kShift, "import wav flac mp3 aiff ogg m4a aac");
  C("transport.record", "Record", "Transport", [this] { toggleRecord(); }, Key::R, 0, "record take input microphone notes midi overdub");
  if (auto* r = fFrame.cmds.find("transport.record")) {
    frame::CommandDef d = *r;
    d.checked = [this] { return recording(); };
    fFrame.cmds.add(std::move(d));
  }
  C("file.importElectron", "Bring over projects from the old Fortuan app", "File", [this] {
      std::string msg;
      importFromElectron(electronMigrateDir(), msg);
      fWin.notify(msg, 0);
    }, Key::Unknown, 0, "migrate electron import projects");
}

std::string FileServices::electronMigrateDir() const {
  // the Electron app's MG1 export: <appData>/AudioLab/migrate (docs/native-migration.md section 4); our settings
  // folder is <appData>/Fortuan Native
  return (fs::path(fHost.settingsDir()).parent_path() / "AudioLab" / "migrate").string();
}

void FileServices::openExport(bool stems, bool only) {
  if (!fArr || !fArr->song()) { fWin.notify("Open a song first", 2); return; }
  if (stems && !only) fFrame.prefs.set("export.stems", Json(true));
  song::Song& s = *fArr->song();
  const std::string work = s.audioDir().empty() ? (fs::temp_directory_path() / "fortuan-export").string() : fs::path(s.audioDir()).parent_path().string();
  if (!fExp || fExp->busy() == false) fExp = std::make_unique<Exporter>(s, fArr->engine(), work);
  Exporter* ex = fExp.get();
  auto settings = [this, only] {
    ExportSettings es = ExportSettings::fromPrefs(fFrame.prefs);
    if (only) { es.stems = true; es.mix = false; }
    return es;
  };
  auto panel = std::make_unique<ExportPanel>(*this, fFrame, *ex, only, [this, ex, only, settings](ExportPanel* p) {
    ExportSettings es = settings();
    song::Song& s = *fArr->song();
    std::string name = exportFileName(es.fileName, s.name) + formatExt(es.format);
    std::string dir = s.path.empty() ? "" : fs::path(s.path).parent_path().string();
    fHost.saveFileDialog(dir.empty() ? name : (fs::path(dir) / name).string(), [this, ex, p, es, only](std::string out) {
      if (!out.empty()) runExport(ex, p, es, out, only);
    });
  }, [this, settings]() -> std::vector<std::string> {
    if (!fArr->song()) return {};
    const std::string last = lastExport(), dir = !last.empty() ? last : fArr->song()->path;
    return exportCheck(*fArr->song(), settings(), fArr->cursor(), dir.empty() ? "" : fs::path(dir).parent_path().string());
  }, [this] { const std::string l = lastExport(); return l.empty() ? l : "“" + fs::path(nextVersion(l)).filename().string() + "”"; }());
  fPanel = fWin.openLayer(std::move(panel), {0, 0}, true);
}

void FileServices::runExport(Exporter* ex, ui::View* panel, const ExportSettings& es, const std::string& out, bool only) {
  auto* p = static_cast<ExportPanel*>(panel);
  if (fArr->playing()) fArr->stop();
  std::string err;
  if (!ex->start(es, out, fArr->cursor(), err)) { p->status()->setText("Could not start: " + err); return; }
  rememberExport(out, only);
  ex->onDone = [this, ex] { fWin.notify(ex->summary(), ex->ok() ? 1 : 3); };
  p->running();
}

// where each song was exported to last, by its file (or its name while it has none): the newest 40
static std::string exportKey(const song::Song& s) { return s.path.empty() ? s.name : s.path; }
void FileServices::rememberExport(const std::string& out, bool only) {
  const std::string key = exportKey(*fArr->song());
  Json all = fFrame.prefs.get("export.last"), next = Json::object(), one = Json::object();
  size_t skip = all.o.size() >= 40 ? all.o.size() - 39 : 0;
  for (auto& kv : all.o) { if (skip) { --skip; continue; } if (kv.first != key) next.set(kv.first, kv.second); }
  one.set("out", out);
  one.set("only", only);
  next.set(key, one);
  fFrame.prefs.set("export.last", next);
}
std::string FileServices::lastExport(bool* only) const {
  if (!fArr || !fArr->song()) return "";
  const Json all = fFrame.prefs.get("export.last");
  const Json* one = all.find(exportKey(*fArr->song()));
  if (!one) return "";
  if (only) *only = one->find("only") && one->find("only")->boolean(false);
  return one->get("out");
}

void FileServices::exportAgain() {
  if (!fArr || !fArr->song()) { fWin.notify("Open a song first", 2); return; }
  if (fExp && fExp->busy()) { fWin.notify("An export is still running", 2); return; }
  bool only = false;
  const std::string last = lastExport(&only);
  std::error_code ec;
  if (last.empty() || !fs::is_directory(fs::path(last).parent_path(), ec)) { openExport(false); return; }  // not exported yet, or its folder is gone
  bool open = false;
  for (ui::View* l : fWin.layers()) open = open || l == fPanel;
  if (!open) openExport(only, only);
  ExportSettings es = ExportSettings::fromPrefs(fFrame.prefs);
  if (only) { es.stems = true; es.mix = false; }
  runExport(fExp.get(), fPanel, es, nextVersion(withExt(last, es.format)), only);
}

void FileServices::quickExport(bool stems) {
  if (!fArr || !fArr->song()) { fWin.notify("Open a song first", 2); return; }
  if (fExp && fExp->busy()) { fWin.notify("An export is running already", 2); return; }
  song::Song& s = *fArr->song();
  ExportSettings es = ExportSettings::fromPrefs(fFrame.prefs);
  es.stems = stems;
  const std::string work = s.audioDir().empty() ? (fs::temp_directory_path() / "fortuan-export").string() : fs::path(s.audioDir()).parent_path().string();
  const std::string name = exportFileName(es.fileName, s.name) + formatExt(es.format);
  const std::string dir = s.path.empty() ? "" : fs::path(s.path).parent_path().string();
  fHost.saveFileDialog(dir.empty() ? name : (fs::path(dir) / name).string(), [this, es, work](std::string out) {
    if (out.empty() || !fArr->song()) return;
    if (fArr->playing()) fArr->stop();
    fExp = std::make_unique<Exporter>(*fArr->song(), fArr->engine(), work);
    Exporter* ex = fExp.get();
    ex->onDone = [this, ex] { fWin.notify(ex->summary(), ex->ok() ? 1 : 3); };
    std::string err;
    if (!ex->start(es, out, fArr->cursor(), err)) { fWin.notify("Could not start the export: " + err, 3); return; }
    rememberExport(out, false);
    fWin.notify(es.stems ? "Exporting the stems…" : "Exporting the song…", 0);
  });
}

void FileServices::saveAs(std::function<void(bool)> done) {
  if (!fArr || !fArr->song()) { fWin.notify("Open a song first", 2); return; }
  song::Song& s = *fArr->song();
  std::string name = (s.name.empty() ? std::string("Song") : s.name) + ".421";
  std::string dir = s.path.empty() ? fFrame.prefs.text("project.folder") : fs::path(s.path).parent_path().string();
  fHost.saveFileDialog(dir.empty() ? name : (fs::path(dir) / name).string(), [this, done](std::string p) {
    if (p.empty() || !fArr->song()) { if (done) done(false); return; }
    if (fs::path(p).extension() != ".421") p += ".421";
    std::string err;
    song::Song& s = *fArr->song();
    if (!s.save(p, err)) { fWin.notify("Could not save: " + err, 3); if (done) done(false); return; }
    s.name = fs::path(p).stem().string();
    fFrame.session.project = p;
    fFrame.session.addRecent(p);
    fWin.notify("Saved " + fm::pf::baseOf(p), 1);
    if (done) done(true);
  });
}

bool FileServices::placeAudio(const std::string& path, std::string& err) {
  return fArr ? placeAudioAt(path, fArr->selTrack, fArr->cursor(), err) : (err = "no song is open", false);
}

bool FileServices::placeAudioAt(const std::string& path, int track, double beat, std::string& err, bool livePage) {
  if (!fArr || !fArr->song()) { err = "no song is open"; return false; }
  Pcm p;
  return loadForSong(path, p, err) && !placePcm(p, fs::path(path).stem().string(), track, beat, err, livePage).empty();
}

bool FileServices::readForSong(const std::string& path, Pcm& p, std::string& err) { return loadForSong(path, p, err); }

std::string FileServices::placePcm(const Pcm& p, const std::string& name, int track, double beat, std::string& err, bool livePage) {
  if (!fArr || !fArr->song()) { err = "no song is open"; return ""; }
  song::Song& s = *fArr->song();
  std::string buf = s.addAudio(p.L, p.R, p.sr, err);
  if (buf.empty()) return "";
  int t = -1;
  const size_t steps = s.history().undoSteps().size();
  std::string id = s.addAudioClip(track, buf, beat, name, &t);
  if (id.empty()) { err = "the clip could not be added"; return ""; }
  if (livePage && s.songClipToLivePage(id, beat)) s.squashSince(steps, "Add audio to Live");
  fArr->selTrack = t;
  fArr->edited(true);
  return id;
}

void FileServices::importAudio() {
  if (!fArr || !fArr->song()) { fWin.notify("Open a song first", 2); return; }
  fHost.openFileDialog([this](std::vector<std::string> paths) {
    if (addAudio) { addAudio(std::move(paths), fArr->selTrack, fArr->cursor()); return; }
    int n = 0;
    std::string err;
    for (auto& p : paths) if (placeAudio(p, err)) ++n;
    if (n) fWin.notify("Placed " + std::to_string(n) + " audio file" + (n == 1 ? "" : "s") + " at the playhead", 1);
    else if (!paths.empty()) fWin.notify("Could not place the audio: " + err, 3);
  });
}

std::string recordProblem(const std::string& answer) {
  bool ok = false;
  const Json j = Json::parse("{" + answer + "}", &ok);
  const std::string e = ok ? j.get("error") : answer;
  auto has = [&](const char* w) { return e.find(w) != std::string::npos; };
#ifdef _WIN32
  const char* privacy = "Turn it on in Windows Settings > Privacy & security > Microphone, then press Record again.";
#else
  const char* privacy = "Turn Fortuan on in System Settings > Privacy & Security > Microphone, then start Fortuan again.";
#endif
  if (has("microphone asked")) return "macOS asks if Fortuan may use the microphone. Allow it, then press Record again.";
  if (has("microphone refused") || has("0x80070005")) return std::string("Fortuan is not allowed to use the microphone. ") + privacy;
  if (has("no input is connected")) return "No microphone or audio input is connected. Connect one, then press Record again.";
  if (has("the chosen input is not connected")) return "The input chosen in Settings > Audio is not connected. Connect it or choose another one there.";
  if (has("has no inputs")) return "The input chosen in Settings > Audio has no inputs. Choose another one there.";
  if (has("the input has ")) return "This input has fewer channels than the track asks for. Choose another input channel for the track.";
  if (has("exporting")) return "An export is running. Record again when it is finished.";
  if (has("already recording")) return "The last recording is still being finished. Press Record again in a moment.";
  return e.empty() ? "The sound engine gave no reason. Check the input in Settings > Audio." : "The input could not be opened (" + utf8::cut(e, 160) + "). Check it in Settings > Audio.";
}

void FileServices::importSample(std::function<void(const std::string&)> done) {
  if (!fArr || !fArr->song()) { fWin.notify("Open a song first", 2); return; }
  fHost.openFileDialog([this, done = std::move(done)](std::vector<std::string> paths) {
    if (paths.empty() || !fArr->song()) return;
    Pcm p;
    std::string err, id;
    if (loadForSong(paths[0], p, err)) id = fArr->song()->addAudio(p.L, p.R, p.sr, err);
    if (id.empty()) { fWin.notify("Could not read that file: " + err, 3); return; }
    done(id);
    fWin.notify(fs::path(paths[0]).filename().string() + " loaded into the instrument", 1);
  });
}

// ---- the Electron app's migrate folder (first start)
void FileServices::autoImportFromElectron() {
  std::string dir = electronMigrateDir(), ready, done;
  if (!frame::readFile(dir + "/READY", &ready)) return;
  frame::readFile(fHost.settingsDir() + "/migrated-from-electron.txt", &done);
  if (done == ready) return;
  std::string msg;
  importFromElectron(dir, msg);
  fWin.notify(msg, 0);
}

int FileServices::importFromElectron(const std::string& dir, std::string& msg) {
  std::error_code ec;
  if (!fs::exists(fs::path(dir) / "READY", ec)) { msg = "The old app has not handed over any projects"; return 0; }
  std::string idx;
  frame::readFile(dir + "/projects/index.json", &idx);
  // the projects go into Music/Fortuan/From the old app (as .audiolab files, which open as they are; a save makes a .421)
  fs::path home = fs::path(fHost.settingsDir()).parent_path().parent_path().parent_path();
  const char* h = std::getenv("HOME");
  if (h && *h) home = h;
  else if (const char* u = std::getenv("USERPROFILE")) home = u;
  fs::path to = home / "Music" / "Fortuan" / "From the old app";
  fs::create_directories(to, ec);
  int n = 0;
  for (auto& e : fs::directory_iterator(fs::path(dir) / "projects", ec)) {
    if (e.path().extension() != ".audiolab" && e.path().extension() != ".421") continue;
    fs::path dst = to / e.path().filename();
    if (!fs::exists(dst, ec)) fs::copy_file(e.path(), dst, ec);
    if (!ec) { fFrame.session.addRecent(dst.string()); ++n; }
  }
  // remember that this hand-over was taken (the READY stamp), so a later start does not import it again
  std::string ready;
  frame::readFile(dir + "/READY", &ready);
  frame::writeFileAtomic(fHost.settingsDir() + "/migrated-from-electron.txt", ready);
  msg = n ? "Brought over " + std::to_string(n) + " project" + (n == 1 ? "" : "s") + " from the old Fortuan app into " + to.string()
          : "The old app's hand-over had no projects";
  return n;
}

// ------------------------------------------------------------------------------------------------ arrangement picture

namespace {
void drawMap(SkCanvas* c, const song::Song& s, SkRect r) {
  std::vector<const song::Track*> rows;
  for (auto& t : s.tracks) if (!t.bus && !t.hidden) rows.push_back(&t);
  if (rows.empty()) return;
  const double end = std::max(4.0, s.endBeat);
  const float rh = std::min(r.height() / 6.f, r.height() / (float)rows.size());
  SkPaint p;
  p.setAntiAlias(true);
  for (size_t i = 0; i < rows.size(); ++i) {
    const float y = r.top() + rh * (float)i;
    for (auto& cl : rows[i]->clips) {
      const float x0 = r.left() + (float)(cl.start / end) * r.width(), x1 = r.left() + (float)((cl.start + cl.len) / end) * r.width();
      p.setColor(cl.mute ? 0xff3a3d44 : rows[i]->color);
      p.setAlphaf(cl.mute ? 1.f : 0.9f);
      c->drawRoundRect(SkRect::MakeLTRB(x0, y + rh * 0.08f, std::max(x0 + 1.5f, x1 - rh * 0.05f), y + rh * 0.92f), rh * 0.15f, rh * 0.15f, p);
    }
  }
}
std::string png(sk_sp<SkSurface> surf) {
  SkPixmap pm;
  if (!surf->peekPixels(&pm)) return "";
  SkDynamicMemoryWStream out;
  if (!SkPngEncoder::Encode(&out, pm, {})) return "";
  sk_sp<SkData> d = out.detachAsData();
  return std::string((const char*)d->data(), d->size());
}
}  // namespace

sk_sp<SkImage> decodePicture(const std::string& bytes) {
  auto data = SkData::MakeWithCopy(bytes.data(), bytes.size());
  SkCodec::Result r;
  std::unique_ptr<SkCodec> c = SkPngDecoder::IsPng(bytes.data(), bytes.size()) ? SkPngDecoder::Decode(data, &r)
                             : SkJpegDecoder::IsJpeg(bytes.data(), bytes.size()) ? SkJpegDecoder::Decode(data, &r) : nullptr;
  if (!c || c->dimensions().width() > 8192 || c->dimensions().height() > 8192) return nullptr;
  return SkCodecs::DeferredImage(std::move(c));
}

bool prepCover(std::string& bytes, std::string& err) {
  constexpr size_t kMax = 8u << 20;
  if (bytes.size() > kMax) { err = "The picture is bigger than 8 MB"; return false; }
  sk_sp<SkImage> im = decodePicture(bytes);
  if (!im) { err = "Pick a JPEG or PNG picture, 8192 pixels at most"; return false; }
  const int big = std::max(im->width(), im->height());
  if (big > 2048) {
    const float k = 2048.f / (float)big;
    sk_sp<SkSurface> surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(std::max(1, (int)std::lround(im->width() * k)), std::max(1, (int)std::lround(im->height() * k))));
    if (!surf) { err = "Not enough memory for the picture"; return false; }
    surf->getCanvas()->drawImageRect(im, SkRect::MakeWH((float)surf->width(), (float)surf->height()), SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear));
    SkPixmap pm;
    SkDynamicMemoryWStream out;
    const bool isPng = bytes[0] != '\xff';
    SkJpegEncoder::Options jo;
    jo.fQuality = 90;
    if (!surf->peekPixels(&pm) || !(isPng ? SkPngEncoder::Encode(&out, pm, {}) : SkJpegEncoder::Encode(&out, pm, jo))) { err = "That picture could not be used"; return false; }
    sk_sp<SkData> d = out.detachAsData();
    bytes.assign((const char*)d->data(), d->size());
    if (bytes.size() > kMax) { err = "The picture is bigger than 8 MB"; return false; }
  }
  return true;
}

std::vector<std::pair<std::string, std::string>> songPreviews(const song::Song& s, sk_sp<SkFontMgr> fonts) {
  const fm::Value I = s.value().get("info");
  auto infoText = [&](const char* k) { fm::Value v = I.get(k); return v.isStr() ? std::string(v.str()) : std::string(); };
  const std::string coverBytes = s.cover(infoText("coverId"));
  const sk_sp<SkImage> cover = coverBytes.empty() ? nullptr : decodePicture(coverBytes);
  std::vector<std::pair<std::string, std::string>> out;
  sk_sp<SkTypeface> tf = fonts ? fonts->legacyMakeTypeface(nullptr, SkFontStyle::Bold()) : nullptr;
  int tracks = 0;
  for (auto& t : s.tracks) tracks += !t.bus;
  const double secs = s.tempo.secOf(s.endBeat);
  char info[128];
  std::snprintf(info, sizeof info, "%.0f BPM  ·  %d:%02d  ·  %d tracks", s.bpm, (int)secs / 60, (int)secs % 60, tracks);
  std::string line = info;  // artist and key as in the web app's picture
  if (!infoText("key").empty()) line += "  ·  " + infoText("key");
  if (!infoText("artist").empty()) line = infoText("artist") + "  ·  " + line;
  const std::string title = !infoText("title").empty() ? infoText("title") : s.name.empty() ? "Fortuan song" : s.name;
  auto text = [&](SkCanvas* c, const std::string& t, float x, float y, float size, SkColor col) {
    if (!tf) return;
    SkFont f(tf, size);
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(col);
    utf8::draw(c, t, x, y, f, p);
  };
  for (int k = 0; k < 2; ++k) {
    const int W = k ? 1280 : 512, H = k ? 720 : 512;
    sk_sp<SkSurface> surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H));
    if (!surf) continue;
    SkCanvas* c = surf->getCanvas();
    SkPaint bg;
    bg.setAntiAlias(true);
    bg.setColor(0xff15171c);
    c->clear(SK_ColorTRANSPARENT);
    c->drawRoundRect(SkRect::MakeWH((float)W, (float)H), k ? 0.f : 56.f, k ? 0.f : 56.f, bg);
    const float pad = k ? 56.f : 40.f;
    if (cover) {  // top right, over the end of a long title
      const float w = k ? 120.f : 76.f;
      const SkRect to = SkRect::MakeXYWH(W - pad - w, pad - 6, w, w);
      const float side = (float)std::min(cover->width(), cover->height());
      const SkRect from = SkRect::MakeXYWH((cover->width() - side) / 2, (cover->height() - side) / 2, side, side);
      c->save();
      c->clipRect(SkRect::MakeWH(to.left() - 16, (float)H));
      text(c, title, pad, pad + (k ? 52.f : 40.f), k ? 56.f : 40.f, 0xffeef0f5);
      text(c, line, pad, pad + (k ? 100.f : 80.f), k ? 28.f : 22.f, 0xff9aa3b5);
      c->restore();
      c->save();
      c->clipRRect(SkRRect::MakeRectXY(to, 12, 12), true);
      c->drawImageRect(cover, from, to, SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear), nullptr, SkCanvas::kStrict_SrcRectConstraint);
      c->restore();
    } else {
    text(c, title, pad, pad + (k ? 52.f : 40.f), k ? 56.f : 40.f, 0xffeef0f5);
    text(c, line, pad, pad + (k ? 100.f : 80.f), k ? 28.f : 22.f, 0xff9aa3b5);
    }
    drawMap(c, s, SkRect::MakeLTRB(pad, pad + (k ? 140.f : 110.f), W - pad, H - pad));
    out.push_back({k ? "preview/wide.png" : "preview/icon.png", png(surf)});
  }
  return out;
}

}  // namespace fn::files
