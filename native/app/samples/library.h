// Fortuan Native (task NGP, worker "samples"): the sample library behind the Sample browser window and the drawer's Samples
// tab (the page's ftsb* + SBX listening engine, FT-F31 / SBX / SBD).
//   - Folders the user adds are scanned for audio files (WAV, AIFF/AIFC, FLAC: the decoders in the repo; no MP3 decoder).
//   - Every sample is listened to once on a background thread, only while the transport is stopped (Ilja's rule: never
//     while playing): tempo, key, kind, sound words and a 34-number fingerprint (native/engine/jobs/aj_listen.h, the
//     engine's port of the page's maths, used directly).
//   - Find similar = z-scored, weighted fingerprint distance over the user's own library.
//   - Fits this song = the sample's key against the song's key, its tempo within 3 % (or half / double).
//   - Typed search by sound: a second pass of the same thread asks a SoundListener (sound_model.h) what each sample sounds
//     like; soundMatches() ranks by it. The library itself knows no model. SoundSearch (sound_search.h) ties it together.
//   - The index (folders, tags, colours, favourites, the listening results) is samples.json in the app's settings folder.
#pragma once
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "frame/json.h"
#include "samples/sound_math.h"

namespace fn::smp {

// ---- decoded audio (at most `maxSecs` are read; `frames` is the whole file's length)
struct Pcm {
  double sr = 48000;
  int ch = 0;
  int64_t frames = 0;              // the whole file
  std::vector<float> L, R;         // what was read (R = L for mono)
};
bool isAudioFile(const std::string& path);  // .wav .wave .aif .aiff .aifc .flac .mp3 .ogg .oga .m4a .aac
bool decodeFile(const std::string& path, Pcm& out, double maxSecs, std::string* err = nullptr);
bool writeWav(const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr);  // tests

// ---- what listening found
struct Info {
  int v = 0;                        // 0 = not listened yet, 1 = listened, -1 = could not be read
  double d = 0, bpm = 0;            // seconds, tempo (0 = none)
  std::string kind;                 // "one-shot" | "loop" | "long"
  int keyRoot = -1, keyMode = 0;    // -1 = no key heard; 0 major, 1 minor, 2 one clear note
  double keyConf = 0;
  double br = 0, pu = 0, nz = 0, lo = 0, tn = 0, ai = 0;  // bright punchy noisy bassy tonal airy (0..1)
  int hits = 0;                     // onsets heard
  std::vector<double> fp;           // the 34-number fingerprint
  std::vector<std::string> words;   // up to 3 sound words
  std::string peaks;                // 48 characters 0..z: the mini waveform
};
Info analyse(const Pcm& a, const std::string& name);
std::vector<double> fingerprintWeights();          // how much each of the 34 numbers counts in Find similar
double tempoFromName(const std::string& name);   // "128bpm", "_128_" ... 0 = none
std::string keyName(int root, int mode);         // "A minor", "C major", "F#" (one note), "" = none

struct Sample {
  std::string path, name, folder;
  double size = 0, mtime = 0;
  std::vector<std::string> tags;
  uint32_t color = 0;               // 0 = no colour (ARGB); the first one when it has several
  std::vector<uint32_t> more;       // its other colours
  bool has(uint32_t c) const;
  void put(uint32_t c, bool on);
  bool fav = false;
  Info a;
  std::shared_ptr<const SoundVec> snd;  // what it sounds like to the listening model; null = not heard yet
};

// a sample that a typed search found
struct SoundMatch {
  Sample s;
  bool bySound = false;             // found by its sound, not by its name
  double score = 0;                 // how much it sounds like the words (0 for one that was not heard yet)
};

// hears what a sample sounds like (sound_model.h; tests have their own). Called on the listening thread.
class SoundListener {
 public:
  enum class Heard { Yes, Unreadable, Later, Broken };  // Later = stopped half-way; Broken = give up on all of them
  virtual ~SoundListener() = default;
  // stop() is asked between two pieces of a file: true = the transport plays or the app closes
  virtual Heard hear(const std::string& path, const std::function<bool()>& stop, SoundVec& out) = 0;
  virtual void rest() {}            // nothing is left to hear: what it holds in memory can go
};

// ---- the song as Fits this song needs it
struct SongInfo {
  double bpm = 120;
  int keyRoot = -1, keyMode = 0;    // -1 = the song has no key (yet)
};
// the song's key from its MIDI notes (pitch, length in beats): Krumhansl profiles; root -1 when unclear
SongInfo songKeyFromNotes(const std::vector<std::pair<int, double>>& notes, double bpm);

struct Fit {
  int key = -1, tempo = -1;         // -1 unknown, 0 clashes, 1 fits
  bool ok = false;                  // shown under Fits this song: nothing clashes and something fits
  double rate = 1;                  // playback rate that puts the sample at the song's tempo (1 = none)
  std::string why;
};
Fit fits(const Info& a, const SongInfo& song);

struct Query {
  std::string text;                 // words: all must match (name, folder, tags, kind, key, sound words, "fav")
  bool favOnly = false, fitsOnly = false;
  std::string kind;                 // "" = any
  uint32_t color = 0;               // 0 = any
  SongInfo song;
  size_t limit = 500;
};

class Library {
 public:
  explicit Library(std::string indexPath = "");  // "" = not saved (tests)
  ~Library();

  // folders
  int addFolder(const std::string& dir);  // scans it (recursively); returns how many audio files it has
  void removeFolder(const std::string& dir);
  int rescan();                           // all folders again: new files queued, gone files dropped
  std::vector<std::string> folders() const;

  // the samples (copies: the listening thread writes results)
  size_t size() const;
  struct File { std::string path, name; };
  std::vector<File> files() const;        // all of them by path: what the tree of folders is made from
  std::vector<Sample> search(const Query& q) const;
  bool get(const std::string& path, Sample* out) const;
  std::vector<Sample> all() const;
  int todo() const;                       // not listened to yet
  uint64_t version() const { return fVersion.load(); }  // grows with every change (views compare it)
  uint64_t filesVersion() const { return fFilesVersion.load(); }  // grows when folders or files come or go
  uint64_t soundVersion() const { return fSoundVersion.load(); }  // how many of those only said that more samples were heard

  // the user's marks
  void setFav(const std::string& path, bool on);
  void setColor(const std::string& path, uint32_t c);
  void putColor(const std::string& path, uint32_t c, bool on);  // one of several
  void clearColor(uint32_t c);                              // off every sample that has it
  int marked(bool fav, uint32_t c) const;                   // how many favourites, or with this colour
  std::vector<Sample> allMarked(bool fav, uint32_t c) const;
  void addTag(const std::string& path, const std::string& tag);
  void removeTag(const std::string& path, const std::string& tag);

  // Find similar: the closest samples to `path` by z-scored fingerprint distance (score 0..1, best first)
  std::vector<std::pair<Sample, double>> similar(const std::string& path, size_t n = 40, bool sameKind = false) const;
  std::vector<std::pair<Sample, double>> similarTo(const Info& a, size_t n = 40) const;  // to a sound that is not in the library

  // Typed search by sound: every sample that passes q's filters and sounds like `ask`, the closest first. They end `cut`
  // under the best one and at `most`. Samples whose name already matches q.text are left out.
  std::vector<SoundMatch> soundMatches(const Query& q, const SoundAsk& ask, double cut = kSoundCut, size_t most = kSoundMost) const;
  // What samples sound like. The listener is asked by the idle thread once every sample has its fingerprint; null = none.
  // The vectors are in samples.sound next to samples.json, written every few hundred samples and when the pass ends.
  void setSoundListener(std::shared_ptr<SoundListener> l, const std::string& model);  // reads the side file of that model
  struct SoundCount { int done = 0, total = 0; };  // samples that can be read
  SoundCount soundCount() const;
  int soundTodo() const { const SoundCount c = soundCount(); return c.total - c.done; }
  int hearNow(int max = 1 << 30);         // synchronously (tests); returns how many
  std::string soundPath() const;          // "" = not saved
  void touch() { changed(); }             // something a view shows about the samples changed elsewhere

  // listening: synchronously (tests, a command) or on the idle thread
  int listenNow(int max = 1 << 30);       // returns how many were listened to
  // The background listener: one thread, sleeps on a condition; before each file it asks busy() (the transport plays)
  // and waits while it says yes. Safe to call start again after stop.
  void startIdle(std::function<bool()> busy);
  void stopIdle();
  bool idleRunning() const { return fThread.joinable(); }
  uint64_t idleWaits() const { return fWaits.load(); }  // times the listener waited because the transport played

  bool save() const;
  bool load();
  frame::Json toJson() const;
  void fromJson(const frame::Json& j);
  const std::string& indexPath() const { return fPath; }

 private:
  int scanFolder(const std::string& dir, std::vector<Sample>& into) const;
  bool listenOne();
  SoundListener::Heard hearOne();         // Later also when there is nothing to do
  bool saveSounds();
  std::vector<std::pair<Sample, double>> closest(const Sample& to, size_t n, bool sameKind) const;  // fM is held
  void changed(bool files = false) { if (files) fFilesVersion.fetch_add(1); fVersion.fetch_add(1); }
  std::vector<Sample>::const_iterator at(const std::string& path) const;  // fM is held; fS.end() = not there
  void moreHeard() { fSoundVersion.fetch_add(1); changed(); }
  void idleLoop();
  std::string fPath;
  mutable std::mutex fM;
  std::vector<std::string> fFolders;
  std::vector<Sample> fS;  // by path
  std::atomic<uint64_t> fVersion{1}, fFilesVersion{1}, fSoundVersion{0};
  // idle listener
  std::thread fThread;
  std::condition_variable fCv;
  std::atomic<bool> fStop{false};
  std::atomic<uint64_t> fWaits{0};
  std::function<bool()> fBusy;
  bool fDirtySave = false;
  // sounds
  std::shared_ptr<SoundListener> fSound;
  std::string fSoundModel;                // whose vectors fS holds; "" = the side file was not read yet
};

}  // namespace fn::smp
