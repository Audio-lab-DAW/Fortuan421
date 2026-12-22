// Fortuan Native (task NUI stage 6): the arrangement's link to the sound engine.
// The window apps link 421Thalamus in-process (libthalamus, thal_engine.cpp, CMake option FN_ENGINE); the headless tests
// and the browser build use SimEngine, a clock with the same contract and no sound. The UI never waits on the engine:
// a song loads on a worker thread, the playhead and meters are read from atomics on display frames.
#pragma once
#include <algorithm>
#include <functional>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "song/tempo.h"

namespace al::mm {
struct Result;
}
namespace fn::song {

struct Meter {
  float l = 0, r = 0;  // peak 0..1+ (linear) over the meter periods since the last call
  // every meter line since the last call, oldest first: the scrolling pictures take one column from each, so none is lost
  // when the UI polls slower than the engine measures (empty = the one line in l, r and scope)
  struct Col { float l = 0, r = 0; std::vector<int8_t> scope; };
  std::vector<Col> cols;
  float corr = 0;      // left/right correlation -1..1 (stage 8: the Mixer's stereo screens)
  std::vector<int8_t> scope;
  float lufsI = -70, lra = 0, tpMax = 0;   // the master, since the last loudnessReset(): integrated (gated) LUFS, range LU, highest true peak (linear)
  float tp = 0, lufsM = -70, lufsS = -70;  // the master only: true peak (linear), loudness momentary / short-term (LUFS)  // the node's last frames, interleaved L R (-127..127, scaled to its own peak); empty = none
};

// one report of the analyser's live picture of a track or "@master" (about 30 a second; native/engine/core/spec_taps.h)
struct Spectrum {
  static constexpr int P = 320;    // log-spaced points, 20 Hz to 20 kHz
  std::string id;
  std::vector<float> db;           // P levels in dB
  std::vector<int8_t> frames;      // the last frames, interleaved L R (127 = scale)
  float scale = 0, corr = 0;
  float col[6] = {0, 0, 0, 0, 0, 0};  // lowest, highest sample of the time since the last report, in three parts
};

class Engine {
 public:
  virtual ~Engine() = default;
  virtual std::string name() const = 0;       // "421Thalamus" / "no sound (test clock)"
  virtual bool hasSound() const = 0;
  // Loads a scene (JSON text, fm::scene) on a worker; done(ok, error or summary) is called later from poll().
  virtual void load(const std::string& sceneJson, const std::string& workDir, std::function<void(bool, std::string)> done) = 0;
  virtual bool loading() const = 0;
  // task RST-A: the song's tempo changes. Set just before load(); from then on every beat given to this class is a song beat
  // and every beat it gives back too: the engine link puts them on 421Thalamus' straight line (song/tempo.h).
  void setTempo(const TempoMap& m) { fMap = m; }
  const TempoMap& tempoMap() const { return fMap; }
  virtual void play(double beat) = 0;
  // task NGP6: play after a head start of inMs (the count-in clicks a 'cin' line armed play in it); the test clock counts it
  virtual void playIn(double beat, double inMs) { lastCountInMs = inMs; play(beat); }
  double lastCountInMs = 0;
  virtual void stop() = 0;
  virtual void hush() { ++hushes; }           // every sound ends now: held notes, pedals and tails
  int hushes = 0;
  virtual void setLoop(bool on, double a, double b) = 0;
  // Settings > Audio: the sound card ("" = the system's default), its rate and buffer (0 = as they are). Before the first
  // song loads it is only kept; later the output opens again. done(ok, what went wrong) from poll(). A card that is not
  // there: the default plays instead and ok is false.
  virtual void setOutput(const std::string& uid, double rate, int buffer, std::function<void(bool, std::string)> done) {
    outputUid = uid; outputRate = rate; outputBuffer = buffer;
    if (done) done(true, "");
  }
  std::string outputUid;
  double outputRate = 0;
  int outputBuffer = 0;
  virtual bool playing() const = 0;
  virtual double beat(double now) = 0;        // the beat heard now (now = the UI frame clock, seconds)
  virtual double bpm() const = 0;
  // Per track id, the meters since the last call; false when nothing new arrived. The master comes as id "@master".
  virtual bool meters(std::vector<std::pair<std::string, Meter>>& out) = 0;
  virtual void poll() = 0;                    // UI thread, every frame: runs finished load callbacks

  // ---- task NUI13: plug-ins (VST3) through the engine's line protocol (plugins, plugparams, plugset, plugvals,
  // plugpreset, plugstate, pluglist, editor). send() never waits: done gets the answer line on the UI thread (from
  // poll()). Plug-in events ({"ev":"editor"}, {"ev":"plug"}) reach onEvent on the UI thread. Builds without a plug-in
  // host answer {"ok":false,"error":...} at once.
  virtual void send(const std::string& line, std::function<void(const std::string& answer)> done) {
    if (done) done("{\"ok\":false,\"error\":\"this build has no plug-in host\"}");
  }
  std::function<void(const std::string& line)> onEvent;
  virtual bool pluginWindows() const { return false; }  // plug-in windows can open here (the Mac and Windows apps)
  virtual void setPluginsOff(bool) {}                   // safe mode: no plug-in loads from now on
  // the automation lanes the engine plays itself (its 'auto' command; Song::autoListJson)
  // Clip launching (the 'clips' command, switched on the frame, no reload): a track's clips replaced by nodeJson
  // ({"clips":[...]}) from `atBeat` on. false = refused (the caller reloads the scene instead). The test clock logs them.
  virtual bool launch(const std::string& track, const std::string& nodeJson, double atBeat) { (void)track; (void)nodeJson; (void)atBeat; return false; }
  // params: a 'params' list applied right after it (the knobs that left the list go to their own value). The test clock keeps both.
  virtual void setAuto(const std::string& listJson, const std::string& params = "") { lastAuto = listJson; lastAutoParams = params; ++autosSent; }
  // a knob that modulators move is in the hand: its new own value ({..address..,"b":0..1}, song/knobs.h), without a new list
  virtual void autoBase(const std::string& json) { lastBase = json; }
  std::string lastAuto, lastAutoParams, lastBase, lastParams;
  uint64_t autosSent = 0;
  // task NBM: the engine's status as one JSON object (render time, callbacks, overloads, device); "" when it has none.
  // Takes the engine's locks: the benchmark asks at step edges only, never per frame.
  virtual std::string statusJson() { return ""; }
  // How much of the time it has the engine needs to make the sound: % since the last call, 100 = the sound breaks up; the
  // busier of its two threads (device, playback). -1 = nothing to measure (no engine, no output). One caller, about once a
  // second (the CPU meter); atomics only.
  virtual double engineLoad() { return -1; }
  virtual long long dropouts() { return 0; }  // buffers the engine was late for since the output opened
  // stage 7b: a job line (the engine's 'ajob' command, e.g. a warp render); runs on the engine's job threads, this call
  // waits for the answer (call it from a worker thread). "" = this engine runs no jobs.
  virtual std::string runJob(const std::string& jobJson) { (void)jobJson; return ""; }
  // stage 8 (Mixer): live values while a fader, pan or send moves, without a new scene. The list is the engine's
  // 'params' command list as JSON text: [{"n":"<track id>"|"@master","k":"vol"|"pan"|"gain"|"send","v":..,"from":..}].
  virtual void params(const std::string& listJson) { lastParams = listJson; ++paramsSent; }
  // stage 8: the stereo pictures (scopes) in the meter lines, only while the Mixer shows them
  virtual void scopes(bool on) { scopesOn = on; }
  // task SPB: the tracks that must answer at once (selected, armed, played from the keyboard). While a song plays, the engine
  // renders every other track a little ahead on its own thread (two buffers), so a busy screen or a heavy track cannot
  // break the sound; these tracks stay in the device's own short buffer. Cheap to call often: sent only when it changed.
  void liveTracks(std::vector<std::string> ids) {
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    if (ids == liveIds) return;
    liveIds = std::move(ids);
    ++liveSent;
    sendLiveTracks();
  }
  std::vector<std::string> liveIds;
  int liveSent = 0;
  // the analyser: the tracks it shows ("@master,t3"; asked again every second or two, "" = none), and the reports since the
  // last call, oldest first (false = none)
  virtual void spectrum(const std::string& ids) { spectrumIds = ids; }
  virtual bool spectra(std::vector<Spectrum>& out) { (void)out; return false; }
  std::string spectrumIds;
  virtual void loudnessReset() {}  // the integrated loudness, its range and the highest true peak start again
  uint64_t paramsSent = 0;
  bool scopesOn = false;
  // stage 10: a note played live on a track's instrument (the piano roll's keys, note sound, keyboard piano).
  // Counted here so the headless tests see what would sound.
  void note(const std::string& track, bool on, int pitch, float vel) {
    (on ? notesOn : notesOff)++;
    liveNote(track, on, pitch, vel);
  }
  int notesOn = 0, notesOff = 0;
  // task NGP2: a one-shot sound outside the song (Sample browser preview, the spectral editor's Hear): R empty = mono,
  // rate = the sound's own rate (the engine resamples). Never waits. Counted here so the headless tests see what would sound.
  void preview(const std::vector<float>& L, const std::vector<float>& R, double rate, float gain = 0.8f) {
    ++previewsPlayed;
    previewFrames += (int64_t)L.size();
    previewRate = rate;
    playPreview(L, R, rate, gain);
  }
  void previewStop() { ++previewStops; stopPreviews(); }
  int previewsPlayed = 0, previewStops = 0;
  int64_t previewFrames = 0;
  double previewRate = 0;
  virtual void playPreview(const std::vector<float>& L, const std::vector<float>& R, double rate, float gain) { (void)L; (void)R; (void)rate; (void)gain; }
  virtual void stopPreviews() {}
  // the reference track (rest/references.cpp): from `at` seconds, past the meters and before the listening modes; L null = stop.
  // referenceLevel: true = the reference is heard and the mix runs on unheard
  using Samples = std::shared_ptr<const std::vector<float>>;
  virtual void referencePlay(Samples L, Samples R, double rate, double at) { (void)R; (void)rate; if (L) { ++refPlays; refAt = at; } else ++refStops; }
  virtual void referenceLevel(bool on, float gain) { refOn = on; refGain = gain; }
  int refPlays = 0, refStops = 0;
  double refAt = 0;
  bool refOn = false;
  float refGain = 1;
  // task NGP8: MIDI clock and time code out (421Thalamus times them to the sample, np_sync.h); syncDrain: the messages made
  // since the last call, each with the steady-clock time (ns) its sample left for the device. Any thread.
  struct SyncMsg { int64_t ns = 0; std::vector<unsigned char> bytes; };
  virtual void syncOut(bool on, bool clock, bool mtc, double fps) { (void)on; (void)clock; (void)mtc; (void)fps; }
  virtual size_t syncDrain(std::vector<SyncMsg>& out) { (void)out; return 0; }
  virtual void liveNote(const std::string& track, bool on, int pitch, float vel) { (void)track; (void)on; (void)pitch; (void)vel; }                    // UI thread, every frame: runs finished load callbacks
  // ---- export (stage 16): renders a scene offline into a stereo 32-bit float WAV (out) at `rate`, from beat `from` to beat
  // `to` plus `tail` seconds. Playback stops first. done(ok, the engine's answer as JSON text) comes from poll().
  // autoList: the automation and modulators it plays (Song::autoListJson); "" = the ones that play now
  struct BounceJob { std::string scene, out, autoList; double from = 0, to = 0, tail = 0, rate = 48000; };
  // task W1-E (Mix check): what a measuring pass writes instead of a sound (`measure` in place of `out`): every track's level,
  // loudness and spectrum (dsp/al_mixmeasure.h). It is a render that steps aside: it does not start while something plays
  // (the answer has "busy") and gives up ("cancelled") as soon as somebody plays, records, exports or changes the song.
  virtual void measure(const BounceJob& job, const std::string& workDir,
                       std::function<void(bool, std::string)> done) {
    (void)job; (void)workDir; done(false, "this engine cannot measure");
  }
  // one device of the playing song (fx = the scene's fx index): on = start listening; off = done(ok, energy going in, coming
  // out) since then. Not ok when the song was loaded again in between.
  virtual void watchDevice(const std::string& track, int fx, bool on, std::function<void(bool, double, double)> done) {
    (void)track; (void)fx; (void)on; if (done) done(false, 0, 0);
  }
  virtual void bounce(const BounceJob& job, const std::string& workDir, std::function<void(bool, std::string)> done) {
    (void)job; (void)workDir; done(false, "this engine cannot export");
  }
  virtual double bounceProgress() const { return 0; }  // 0..1 of the running export
  virtual void cancelBounce() {}
  // ---- recording (stage 16): tracksJson = [{"id","name","ch":[l,r]}], takes go into dir as WAV files. done(ok, answer):
  // start answers when the input is open, stop with {"takes":[{"id","path","beat","frames","rate"}]}.
  virtual void recordStart(const std::string& tracksJson, const std::string& dir, std::function<void(bool, std::string)> done) {
    (void)tracksJson; (void)dir; done(false, "this engine cannot record");
  }
  std::string recordInput;   // task NGP8: the input recordStart records from ("" = the default, "computer" = the computer's sound)
  virtual void recordStop(std::function<void(bool, std::string)> done) { done(false, "not recording"); }
  // A note played live by a controller (stage 12): kind "on" | "off" | "press" | "bend" | "cc"; the engine's live queue.
  virtual void live(const std::string& trackId, const char* kind, int p, double v) { (void)trackId; (void)kind; (void)p; (void)v; }

 protected:
  TempoMap fMap;
  virtual void sendLiveTracks() {}
};

std::unique_ptr<Engine> makeSimEngine();
// tests: the test clock makes up meters (and scopes) for every track while it plays
void setSimMeters(bool on);
// tests: what the test clock's measuring passes find (null = a tone per track)
void setSimMeasure(std::function<void(const std::string& scene, double seconds, al::mm::Result&)> f);
// The real engine when the program was built with it (FN_ENGINE), else the sim. argv0 = the program (plug-in scanner).
using EngineFactory = std::unique_ptr<Engine> (*)();
void setEngineFactory(EngineFactory f);
std::unique_ptr<Engine> makeEngine();
// FN_ENGINE builds (thal_engine.cpp): makeEngine() gives 421Thalamus from now on. Call before the AppCore is made.
void useThalamus(const char* argv0 = nullptr);  // argv0: this program (the VST3 scanner runs it as a child)
// First thing in main() of FN_ENGINE builds: true when this process is a VST3 scanner child; then return code.
bool pluginScannerChild(int argc, char** argv, int& code);

}  // namespace fn::song
