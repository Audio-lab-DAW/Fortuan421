// libthalamus: 421Thalamus as a library (task NUI1, C++ stage 1, 21 Dec 2026).
//
// One engine per process (the engine's state is one object inside the library). Two ways in:
//   - the line protocol (docs/native-state-protocol.md, the notes at the top of thalamus/engine.cpp): command() takes one
//     JSON line and the answer and every event come out through the sink, exactly as alengine says them on stdout. This
//     is what alengine (alengine_main.cpp) does for the Electron app.
//   - typed calls for an app that links the engine in-process (the native app, tests): play, stop, loop, a project,
//     parameters by handle, the playhead. They run the same code as the matching commands.
// Calls are safe from any one thread at a time except where noted; the typed calls and command() take the same lock.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace al { struct SceneDoc; }
namespace thal {

// ---- lines out ---------------------------------------------------------------------------------------------------
// Every answer and event is one line of JSON. The engine's writer thread hands them to 'line' in order and calls 'flush'
// after each batch. Default: stdout (alengine). Set before start().
void setSink(std::function<void(const std::string&)> line, std::function<void()> flush);
// task W2-C: the meters as plain data, about 60 times a second while they are on (four while nothing sounds). With a sink set
// (before start()) the {"ev":"meters"} line is not written at all. Called on the engine's meter thread; take what you need.
struct MeterFrame {
    double rate = 48000;
    bool playing = false;
    std::vector<float> t;             // per track, in the scene's order: peak L, R, RMS L, R, correlation (empty: a new song is not measured yet)
    bool newIds = false;              // ids is filled: with each new scene and every 2 s
    std::vector<std::string> ids;
    float m[9] = {};                  // the master: the same five, true peak L, R, momentary and short-term LUFS
    float li[3] = {};                 // since the last reset: integrated loudness, range, highest true peak
    struct Scope { int node = 0; std::vector<int8_t> lr; };   // a track's last 256 frames, interleaved, scaled to its own peak
    std::vector<Scope> scopes;
    std::vector<int16_t> pcm;         // the master's samples since the last frame, interleaved, at most 4096 frames
    struct Watched { std::string id; std::vector<int16_t> mono; };
    std::vector<Watched> watched;
    struct Eq { std::string id; std::vector<uint8_t> post, pre; };   // 200 points, 10 Hz to 22 kHz, dB = 12 - b / 2
    std::vector<Eq> eqs;
    struct Spectrum { std::string id; std::vector<int16_t> db256; float scale = 0; std::vector<int8_t> frames; float corr = 0; float col[6] = {}; };
    std::vector<Spectrum> spectra;
    struct Report { std::string id; bool instrument = false; int count = 1; std::vector<float> v; };   // what a device's or a track's instrument's picture shows
    std::vector<Report> reports;
    // the devices of the track that {"cmd":"levels"} names: the peak of what comes out, the energy going in and coming out (about a second)
    struct DeviceLevel { std::string id; float v[3] = {}; };
    std::vector<DeviceLevel> levels;
    // the measuring devices (engine/core/dev_tap.h): Loudness and Meter one reading per 100 ms, always; Spectrum, Tuner and Meter
    // the samples since the last frame (interleaved, at most 8192 frames), only the ones asked for with {"cmd":"tap","want":"a,b"}
    struct Reading { float M, S, I, LRA, tpL, tpR, pkL, pkR, corr, btL, btR, msL, msR; std::vector<float> dots, wave; };
    struct Tap { std::string id; std::vector<Reading> readings; std::vector<float> lr; };
    std::vector<Tap> taps;
};
void setMeters(std::function<void(MeterFrame&)> sink);
void say(const std::string& line);   // an event line through the same writer (any thread)

// ---- life ----------------------------------------------------------------------------------------------------------
// A VST3 scan runs each plug-in bundle in a child process that is this same program: call first thing in main().
// True when this process is such a child; then return 'code' from main.
bool scannerChild(int argc, char** argv, int& code);
// A picture of a plug-in's window, taken in such a child (engine/plug/plug_snap.h); waits for it, so call it on a worker.
bool plugWindowPicture(const std::string& path, const std::string& uid, const std::string& file, int seconds, const std::function<bool()>& stopped);
// The names of a plug-in's own presets, read in such a child into a file (plugPresets there); waits as well.
bool plugPresetNames(const std::string& path, const std::string& uid, const std::string& file, int seconds, const std::function<bool()>& stopped);
// Before start(): the VST3 host, the plug-in windows' key and size events (as lines), the program's own path (scanner child).
void init(const char* argv0);
// On the Mac the main thread must run the plug-in windows: body runs on a thread and its code ends the process there.
// Elsewhere body runs here. Without the VST3 SDK it is just body().
int hostMain(const std::function<int()>& body);
// task NUI13: an app that runs the system's window loop on its own main thread (Fortuan Native) calls this once, on that
// thread, after init(), instead of hostMain: plug-in windows then open in the app. Never call a typed call or command()
// on that thread while another thread may be inside one: plug-in calls wait for the main thread (run them on a worker).
void attachWindows();
#ifdef AL_ALSA
// Linux, before attachWindows(): the app's X11 window (0 = it has none), how many of its pixels a point is, and what wakes the
// main thread (called from any thread), which then calls runWindows()
void windowHost(unsigned long window, std::function<double()> scale, std::function<void()> wake);
void runWindows();
#endif
// the main thread waits for an answer of the engine: runs the plug-in calls that wait for this thread, for at most ms
void pumpWindows(int ms);
// task NUI13: safe mode (the app started after a crash): no plug-in is loaded from now on (a project's plug-ins are left out).
void pluginsOff(bool off);
void start();               // threads (formats, pending output, device watcher, meters, latency), then the "ready" line
bool command(const std::string& line);   // one protocol line; false after "quit" (then call shutdown)
bool pingLine(const std::string& line);  // any thread, never waits on a command: answers a {"cmd":"ping"} line; false if not one
void shutdown();            // every engine thread ends, the device closes, every line said so far reaches the sink
int selftest();             // the checks that need no sound card; says its line; 0 = all passed
std::string devicesLine();  // {"backend":..,"defaultOutput":..,"devices":[..]}

// ---- typed calls (the native app) ------------------------------------------------------------------------------------
// Each returns the body of the matching command's answer ("\"ok\":true,..." without the braces) where there is one.
std::string loadProject(const std::string& scenePath);   // as {"cmd":"project","path":..}
// task W2-C: the song after an edit, in memory (mix/scene_load.h: SceneDoc; the nodes an edit left alone are the same pointers as in
// the call before). The engine takes over only what differs and keeps everything else playing: "way" in the answer says how
// (none, values, clips, part, whole; parts/edit.inc). fresh: another song.
std::string applyScene(const al::SceneDoc& doc, bool fresh = false);
std::string openOutput(const std::string& uid, double rate = 0, int buffer = 0);   // as {"cmd":"open"}; 0 = the device's own
void closeOutput();                                       // as {"cmd":"close"}
std::string play(double beat = 0, double inMs = 0);       // as {"cmd":"play"}
void stop(bool hush = false);                              // as {"cmd":"stop"}
bool loop(bool on, double aBeat = 0, double bBeat = 0);  // as {"cmd":"loop"}; false when b <= a or out of range
std::string status();                                      // as {"cmd":"status"}

// A parameter by handle (the value engine's table, 'pmap'): base 0..1, raw in the parameter's own unit when hasRaw.
// gen = the table's generation from the pmap answer. Takes the command lock as the 'pv' command; the audio thread reads lock-free.
// Returns 1 when posted, 0 for an unknown handle, -1 for a stale or missing table, -2 for a bad value.
int setParam(uint64_t gen, int handle, double base, double raw = 0, bool hasRaw = false);

// Values as they move (faders, pans, sends, knobs), by name: the list of the 'params' command. No answer line. Returns the body.
std::string setValues(const std::string& list);

// task NGP2: a one-shot sound outside the song (the Sample browser's preview, the spectral editor's Hear): mono when R is
// empty, at its own rate (the engine resamples), mixed past every meter whether the song plays or not; up to 8 at once.
// Returns the sound's id (0 = refused). Any thread; never waits on the command lock (the hand-over is lock-free).
uint64_t previewPlay(std::vector<float> L, std::vector<float> R, double rate, float gain = 0.8f);
// the same from `at` seconds, with the caller's own samples (not copied: long sounds, such as split stems)
uint64_t previewPlay(std::shared_ptr<const std::vector<float>> L, std::shared_ptr<const std::vector<float>> R, double rate, double at, float gain);
// The reference track: it plays before the listening stage in place of the mix, which keeps running (np_reference.h). Play:
// from `at` seconds, the one before stops; L null = stop. Level: which of the two is heard, and the reference's gain.
void referencePlay(std::shared_ptr<const std::vector<float>> L, std::shared_ptr<const std::vector<float>> R, double rate, double at);
void referenceLevel(bool on, float gain);
void previewStop();          // every preview fades out
// Scrubbing (mix/pv_scrub.h): a stretch of the song's own sound, whose first sample stands at `from` seconds, is played under a
// hand that moves over it: scrubTo says where the hand is (seconds, any thread, as often as it moves), the sound runs there
// forwards or backwards and is silent while the hand rests. Another stretch may come while it plays; L null = none.
void scrubSound(std::shared_ptr<const std::vector<float>> L, std::shared_ptr<const std::vector<float>> R, double rate, double from);
void scrubTo(double sec);
void scrubStop();
bool previewPlaying();       // also lets go of the samples of finished previews
// The Stage's test sound (mix/sp_test.h, docs/stage-space.md): one of the room's own sounds (dsp/al_stage_test.h: testSounds)
// stands in the room at x, y, z (metres from the listener's ears: right, front, up) or goes round the listener, with a room
// of its own, so it sounds whether the song's Space is on or the song plays, past every meter and never in an export.
// A call with on and other values moves it or changes the room while it plays (no steps); another sound, or again, starts
// its loop from the beginning; on false fades it out and lets the room ring out. room and wall are places in
// al_stage_room.h's lists, tailPct 50..200, amtDb the room's amount. Returns "" or what is wrong (no output is open).
// Any thread; never waits on the command lock.
struct RoomTest {
    bool on = false, again = false;
    int sound = 0;
    double x = 0, y = 2, z = 0;
    bool round = false; double turnSec = 8;
    double db = -6;
    int room = 1, wall = 0; double size = 1, tailPct = 100, amtDb = 0; bool headphones = false;
};
std::string roomTest(const RoomTest& t);
// where it is now (it glides to where it is put, and moves when it goes round); false: nothing of it sounds
bool roomTestWhere(double& x, double& y, double& z);
// task NTE: what the microphone heard since the last call ({"cmd":"hear"} switches it on), mono, in blocks with the song beat
// that was heard when each block's first sample came in (NAN while the song stands still). One reader; never waits.
struct HearBlock { int frames = 0; double beat = 0; };
double hearTake(std::vector<float>& mono, std::vector<HearBlock>& blocks);   // appends; returns the input's rate
// Clip FX: an effects chain ([{"type":..,"on":..,"p":{..}}, ..], as in a scene) rendered over a finished piece of audio, in
// place: same length, each device's own lateness taken out, beat 0 at the first frame. Any thread, any time (no project
// needed, no lock, the playing graph is untouched). Returns the devices it could not render, "" when all ran.
std::string renderFx(const std::string& chainJson, std::vector<float>& L, std::vector<float>& R, double rate, double bpm);
// task NGP8: MIDI clock and time code out, timed to the sample the device plays (np_sync.h). syncDrain hands over the messages
// made since the last call (UI thread or a MIDI thread): ns = steady-clock time the message's sample leaves for the device.
struct SyncEvent { int64_t ns = 0; std::vector<unsigned char> bytes; };
void syncOut(bool on, bool clock, bool mtc, double fps);
size_t syncDrain(std::vector<SyncEvent>& out);

struct Position {
    bool playing = false;
    long long frame = 0;         // the graph's next frame to render
    long long heardFrame = -1;   // the graph frame of the next sample handed to the device (-1 when unknown)
    double rate = 0;             // the device's rate
    double framesPerBeat = 0;
    int block = 0;               // frames the device takes at once (0 before the first)
};
Position position();        // atomics only: any thread, any time
// which pass of the song plays (core/rand_range.h): a new number at Play, at a jump and with every round of the loop. The picks of
// automation dots with a random range follow from it. Any thread
uint32_t pass();
// Live with parts (parts/live.inc has the text and the rules): the whole state in one text, as {"cmd":"parts","list":".."}; the answer's
// body. partsNow: what is heard at steady-clock time ns (0: now): the part by the app's number, how many times it plays now, the beat;
// tick: beats since Live runs (it never jumps); rest: a rule said stop. made: the part that is rendered now, a little ahead of the ear.
// partHeld: the beat a held track is heard at, by partsNow's tick (false: not held). Both from any thread, no waiting for a command
struct PartsNow { bool on = false, rest = false; uint32_t id = 0, pass = 0, made = 0; double beat = 0, tick = 0; };
std::string parts(const std::string& state);
PartsNow partsNow(long long ns = 0);
bool partHeld(const std::string& track, double tick, double& beat);
bool partHeldRound(const std::string& track, double tick, uint32_t& no, uint32_t& round);   // which part (its number) and which round of it
// Live's set list: the next song without a gap (parts/setlist.inc has the whole story). setPrepare loads it beside the one that plays:
// its scene, its automation list ('auto') and its parts ('parts': the part it starts with). When the song that plays comes to rest at
// a waiting part {"id":id,"stop":1}, the next one starts at that sample by itself; setNext then says Plays, and setTake (within a
// second) puts it in the place of the old song, which rings out. From then on every call means the new song. Prepared again: the one
// before is dropped. clash: it shares a plug-in with the song that plays and can only be loaded after it. setNext: any thread.
struct SetNext { enum State { None, Loading, Ready, Failed, Plays, Taken } state = None; uint32_t id = 0; bool clash = false; std::string why; };
void setPrepare(const al::SceneDoc& doc, const std::string& autoList, const std::string& parts, uint32_t id);
void setDrop();
SetNext setNext();
std::string setTake(uint32_t id);
// The song beat that was heard at steady-clock time ns (the way out to the speakers taken off, as for a take): where a note
// played then belongs. Before a loop's wrap is taken into account it may lie before the loop start by the output's latency;
// NaN = not playing. latencyRefresh() reads the output's latency again (asks the driver: when a recording starts).
double heardBeat(long long ns);
void latencyRefresh();

// The notes one track's instrument gets while it plays (the song's, after its MIDI devices, and keys played live), for its picture.
// Lock-free; one reader. vel 0 = the key was let go; seconds = the note's length when it is known, else 0.
struct PlayedNote { int pitch = 0; float vel = 0, seconds = 0; };
void watchNotes(const std::string& track);   // "" = none; notes not yet read are dropped
void playedNotes(std::vector<PlayedNote>& out);

// How much time making the sound takes, as running totals (compare two readings): the device's thread (renderNs for
// `frames` frames at `rate`) and the playback path's own thread when it runs (aheadNs for aheadFrames). The device's totals
// start again when an output opens. Atomics only: any thread, any time.
struct Load { uint64_t renderNs = 0, frames = 0, aheadNs = 0, aheadFrames = 0, overloads = 0; double rate = 0; };
Load load();

// The same for each track and bus of the playing song and for the master ("@master"): time in its instrument, in each of its
// devices (by the song's effect id) and in the rest (gain, pan, sends, sums), as running totals over `frames` frames. `gen`
// changes with a new graph, whose totals start at 0. frozen = it plays the engine's own background recording. false = no
// song, or the engine is busy with a command: ask again later (it never waits). Any thread; not for the audio thread.
struct TrackCost { std::string id; bool inst = false, frozen = false; uint64_t instNs = 0, restNs = 0, frames = 0; std::vector<std::pair<std::string, uint64_t>> devs; };
struct TrackCosts { uint64_t gen = 0; double rate = 0; std::vector<TrackCost> tracks; };
bool trackCosts(TrackCosts& out);

}  // namespace thal
