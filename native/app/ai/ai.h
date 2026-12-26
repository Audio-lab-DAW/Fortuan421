// Fortuan Native (task NUI stage 15): analysis and AI, tied together for the app. AppCore makes one AiServices; it owns
// the job threads, the network and key store, the model store (stems, ONNX Runtime, Cortex), the sample library, the
// skills registry and the assistant, registers their commands in the ONE command registry and opens their screens:
//   Assistant (axolotl chat), Generate window, Split into stems, Sample listening, Cortex models, Check my mix.
// The song is reached only through SongBridge (filled by AppCore), so this module never wraps another one: where a song
// change is not built yet (stage 7/8/10 own them) the bridge function is empty and the feature says what it did instead.
#pragma once
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "ai/assistant.h"
#include "value.h"
#include "ai/generate.h"
#include "ai/listen.h"
#include "ai/models.h"
#include "ai/net.h"
#include "ai/stems.h"
#include "ai/train.h"
#include "ai/voice.h"
#include "core/ui/view.h"
#include "song/song.h"

namespace fn::frame { class AppFrame; class Registry; }

namespace fn::ai {

// a split stem (or the audio it came from), held in memory while the user listens to it
struct StemPart {
  std::string name;
  uint32_t color = 0;  // ARGB
  std::shared_ptr<const std::vector<float>> L, R;
  double rate = 44100;
};

struct SongBridge {
  std::function<song::Song*()> song;                                   // the open song (null = none)
  std::function<void(int track, const char* key)> toggle;              // "mute" | "solo"
  std::function<bool(int track, const char* key, double v)> setNum;    // "vol" (0..1.25) | "pan" (-1..1); false = not built yet
  std::function<void(double bpm)> setBpm;
  std::function<bool(int track, const std::string& type)> addDevice;   // false = not built yet
  std::function<bool()> undo;
  std::function<bool()> playing;
  std::function<int()> selectedTrack;                                  // -1 = none
  // MIDI notes into the song (a new clip on the selected / a new track); returns what happened in words
  std::function<std::string(const std::vector<GNote>&, const std::string& name)> writeNotes;
  // task W1-A: drums, bass and chords as new looped tracks, one undo step; returns what happened in words
  std::function<std::string(const std::string& genre, const MusicKey& key, int bars, uint32_t seed)> startLoop;
  // new audio tracks from files (stems); returns what happened in words
  std::function<std::string(const std::vector<std::string>& wavs, const std::string& name)> addAudio;
  // the chosen stems as tracks, one undo step, in place of the clip they were split from ("" = a file: from the song's
  // start). said = what happened in words; false = nothing was added (said "" = no song is open)
  std::function<bool(const std::string& clip, const std::vector<StemPart>&, const std::string& name, std::string& said)> addStems;
  // listening outside the song: a stem from `at` seconds, the one before stops; returns its number. hearing(number) =
  // nothing else was started or stopped since
  std::function<int(const StemPart&, double at)> hear;
  std::function<bool(int)> hearing;
  std::function<void()> hush;
  // the production skills (studio.h)
  std::function<void()> edited;                                        // the song was changed: screen and engine follow
  std::function<std::vector<int>()> selectedTracks;                    // the tracks of the selection, in song order
  std::function<void(int track)> selectTrack;
  std::function<std::vector<std::string>()> selectedClips;             // clip ids
  // a render of `song` (a changed copy of the open one) to a WAV file, off the speakers: these tracks (none = all), beats
  std::function<void(const fm::Value& song, const std::vector<std::string>& tracks, double from, double to, double tail,
                     std::function<void(const std::string& wav)> done)> listen;  // "" = it did not work
  std::function<std::string()> openClip;                               // the clip in the piano roll ("" = closed)
  // the Generate window (generate_window.cpp)
  std::function<std::pair<int, int>()> noteKey;                        // the note editor's key: root, index in pr::scales() (0 = none)
  std::function<std::vector<int>()> selectedNotes;                     // of the clip in the piano roll, indexes in Song::clipNotes()
  std::function<SkRect()> notesRect;                                   // the note editor on the screen, window points (empty = closed)
  std::function<void(double beat)> play;                               // from this song beat
  std::function<void()> stop;
  std::function<std::vector<song::Song::LaneChord>()> chordSet;        // the Chord Match set in use
  std::function<void()> chordsChanged;                                 // the song's chord lane was written
  std::function<void(const std::string& clip, std::function<void(Audio)> done)> hearClip;  // one clip alone, without effects; empty = it did not work
};

// The notes as a Standard MIDI File (type 0, 480 ticks per beat).
bool writeMidiFile(const std::string& path, const std::vector<GNote>& notes, double bpm, std::string& err);
// writes notes as a new MIDI clip on `track` (or the first instrument track when that one can't hold notes), after the
// track's last clip, as one undo step; returns the track index used, -1 when the song has no instrument track
int writeNotesClip(song::Song& s, int track, const std::vector<GNote>& notes, const std::string& name, double& atBeat);
// Sing to notes: pitch track (the engine's a2m) -> notes in beats at `bpm`.
std::vector<GNote> singToNotes(const Audio& a, double bpm);

void addBuiltInSkills(Skills& sk, SongBridge& b, frame::Registry& cmds, struct AiServices& ai);

class JobPump;
class Studio;
struct GenMemory;  // what the Generate window keeps while the app runs (generate_window.cpp)

struct AiServices {
  AiServices(ui::Window& w, frame::AppFrame& f, SongBridge bridge, std::unique_ptr<Http> http = makePlatformHttp(),
             std::unique_ptr<KeyStore> keys = makePlatformKeyStore());
  ~AiServices();

  ui::Window& win;
  frame::AppFrame& frame;
  SongBridge bridge;
  std::unique_ptr<Http> http;
  std::unique_ptr<KeyStore> keys;
  Jobs jobs;
  ModelStore store;
  StemSplitter splitter;
  VoiceAi voice;  // stage 15b: AI voices
  CortexStore cortex;
  CortexTrainer trainer;  // Cortex's Train page
  SampleLibrary samples;
  Skills skills;
  std::unique_ptr<Studio> studio;  // the production skills' shared part
  Assistant assistant;
  std::string platform, dir;  // settings folder of the app

  // background work with the result on the UI thread (the pump drains it on frames, no timer)
  void work(std::function<std::function<void()>(Jobs::Cancel)> w);
  void kick();

  ui::View* openAssistant(const std::string& text = "");  // text: put in its field, not sent
  ui::View* openGenerate();
  ui::View* openSplit(const std::string& wavPath = "", const std::string& clip = "");  // clip: the one that plays that file
  ui::View* openVoices(const std::string& wavPath = "");
  ui::View* openSamples();
  ui::View* openCortex();
  // task W1-E: the Mix check answers (rest/mixcheck.cpp sets it); kind: "" = everything, or headroom hot clash mono highpass
  std::function<std::string(const std::string& kind)> mixAnswer;
  // a song plays a real-instrument model that is not on this computer yet: downloaded once, then modelsChanged
  void needCortex(const std::string& id);
  std::function<void()> modelsChanged;
  void singToNotesFrom(const std::string& wavPath);
  void saveSamples();

  // what the screens show (tests read these)
  std::string lastSplitInfo, lastMixReport, lastVoiceInfo;
  std::vector<GNote> generated;
  ui::View* assistantView = nullptr;
  ui::View* generateView = nullptr;
  std::shared_ptr<GenMemory> genMemory;

 private:
  std::set<std::string> fNeeded;  // asked for since the app started
  void registerCommands();
  JobPump* fPump = nullptr;
};

}  // namespace fn::ai
