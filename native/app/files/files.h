// Fortuan Native (task NUI stage 16): files, export and recording.
//  - Exporter: the song (or stems) rendered by 421Thalamus offline (the engine's 'bounce'), then loudness / limiter /
//    dither on a worker thread, written as WAV, FLAC or MP3, with a loudness report beside the file.
//  - the Export window (the Settings › Export rows + where to + progress), Save As, Import audio (places the file at the
//    playhead), Record (takes into the selected audio track, or a new one), the first-start import from the Electron app
//    (its migrate folder, docs/native-migration.md section 4) and the arrangement picture saved in every .421 (preview/).
// FileServices is owned by AppCore and registers its commands in the app frame's one command registry.
#pragma once
#include <atomic>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "files/audio.h"
#include "include/core/SkFontMgr.h"
#include "include/core/SkImage.h"
#include "include/core/SkRefCnt.h"

namespace fn {
class Host;
namespace ui { class Window; class View; class ArrangeScreen; }
namespace frame { class AppFrame; class Prefs; }
namespace song { class Song; class Engine; }
}  // namespace fn

namespace fn::files {

struct ExportSettings {
  Format format = Format::Wav;
  int bits = 24, mp3Kbps = 320;
  double rate = 48000;
  std::string range = "song";  // song | loop | playhead
  double tail = 2;
  double lufs = 0;             // 0 = off
  double normPeak = 1;         // 1 = off
  bool limiter = true;
  double ceiling = -1;
  std::string dither = "tpdf"; // tpdf | shaped | off
  bool mix = true;             // false = the stems alone
  bool report = true, stems = false, stemsByGroup = false;
  std::string fileName = "{song}";
  static ExportSettings fromPrefs(const frame::Prefs& p);
};
// presets of your own, kept in this computer's settings: under a name, deleted (false = none of yours is picked)
void saveExportPreset(frame::Prefs& p, const std::string& name);
bool deleteExportPreset(frame::Prefs& p);
// a preset's values into the Export rows (custom = nothing changes)
void applyExportPreset(frame::Prefs& p, const std::string& preset);
// "{song}" / "{date}" filled in, characters a file name cannot hold replaced
std::string exportFileName(const std::string& pattern, const std::string& song);

// reads the bounce file while the engine still writes it
struct BounceWave {
  static constexpr int kBins = 300;
  static constexpr size_t kHead = 44;  // the engine's WAV header
  std::vector<float> peaks;
  void start(const std::string& path, double frames);
  bool read();  // true = more of the wave is there
  void done();
  ~BounceWave() { done(); }

 private:
  std::FILE* fFile = nullptr;
  std::string fPath;
  double fFrames = 1;
  size_t fAt = 0;
};

class Exporter {
 public:
  Exporter(song::Song& s, song::Engine& e, std::string workDir);
  ~Exporter();
  // outPath = the main file (its extension is set from the format); stems go into "<name> stems/" beside it
  bool start(const ExportSettings& es, const std::string& outPath, double cursorBeat, std::string& err);
  void poll();  // UI thread: steps the jobs (call on display frames while busy())
  bool busy() const { return fState != Idle; }
  double progress() const;
  std::string status() const;
  void cancel();
  BounceWave& wave() { return fWave; }
  bool ok() const { return fOk; }
  const std::vector<std::string>& written() const { return fWritten; }
  const std::string& summary() const { return fSummary; }
  std::function<void()> onDone;

 private:
  struct Job { std::string name, out; std::vector<std::string> only; };
  void next();
  void bounced(bool ok, const std::string& res);
  void finish(bool ok, const std::string& msg);
  enum State { Idle, Bouncing, Processing };
  song::Song& fSong;
  song::Engine& fEngine;
  std::string fWork;
  BounceWave fWave;
  ExportSettings fES;
  std::vector<Job> fJobs;
  size_t fAt = 0;
  double fFrom = 0, fTo = 0;
  State fState = Idle;
  std::thread fWorker;
  std::atomic<bool> fWorkDone{false};
  bool fWorkOk = false, fOk = false, fCancel = false;
  std::string fWorkErr, fSummary;
  std::vector<std::string> fWritten;
};

// why a recording did not start, in plain words, from the engine's answer ("\"ok\":false,\"error\":\"...\"")
std::string recordProblem(const std::string& answer);

class FileServices {
 public:
  FileServices(Host& host, ui::Window& win, frame::AppFrame& frame, ui::ArrangeScreen* arr);
  ~FileServices();
  void openExport(bool stems, bool only = false);  // only = the stems without the mix
  void quickExport(bool stems);  // straight to the save dialog, with the settings the Export window has now
  void saveAs(std::function<void(bool saved)> done = nullptr);
  void importAudio();
  bool placeAudio(const std::string& path, std::string& err);  // at the play position, on the selected track
  bool placeAudioAt(const std::string& path, int track, double beat, std::string& err);  // task NGP2: a drop on a track row
  std::string placePcm(const Pcm& p, const std::string& name, int track, double beat, std::string& err);  // the clip's id, "" = failed
  bool readForSong(const std::string& path, Pcm& p, std::string& err);
  // asks what to do with the files first (rest/add_audio.cpp); not set = they are placed as they are
  std::function<void(std::vector<std::string> paths, int track, double beat)> addAudio;
  void toggleRecord();
  bool recording() const { return fRec != RecOff; }
  std::function<void()> onRecording;  // a recording begins or ended (the metronome follows)
  // task NGP8 (rec.computer): how the next recording goes; reset after it ends
  std::string recInput;        // "" = the default input, "computer" = what the computer plays
  std::string recTakeName;     // "" = "Take N"
  bool recTrim = false;        // silence trimmed off both ends of each take
  bool recNewTrack = false;    // the takes go on a new track
  std::function<void(int track)> onRecorded;   // after the takes are placed (the first take's track, -1 none)
  // first start: projects and the recent list from the Electron app's migrate folder; returns how many projects came
  int importFromElectron(const std::string& migrateDir, std::string& msg);
  std::string electronMigrateDir() const;
  // at start: takes the old app's hand-over when it is new (READY differs from the stamp we kept); shows a notice
  void autoImportFromElectron();
  Exporter* exporter() { return fExp.get(); }  // tests

 private:
  void registerCommands();
  Host& fHost;
  ui::Window& fWin;
  frame::AppFrame& fFrame;
  ui::ArrangeScreen* fArr;
  std::unique_ptr<Exporter> fExp;
  enum Rec { RecOff, RecStarting, RecOn, RecStopping } fRec = RecOff;
  std::vector<std::pair<std::string, int>> fRecTracks;  // take id -> track index (-1 = a new track)
};

// the pictures a .421 carries at its front: {"preview/icon.png" 512x512, "preview/wide.png" 1280x720}: the song's name,
// tempo, length, track count and a map of its clips (what Finder / Explorer show)
std::vector<std::pair<std::string, std::string>> songPreviews(const song::Song& s, sk_sp<SkFontMgr> fonts);

// a JPEG or PNG for the song's cover (null = not one); prepCover also makes it at most 2048 pixels wide or high
sk_sp<SkImage> decodePicture(const std::string& bytes);
bool prepCover(std::string& bytes, std::string& err);

}  // namespace fn::files
