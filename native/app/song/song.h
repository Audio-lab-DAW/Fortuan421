// Fortuan Native (task NUI stage 6): the open song as the arrangement screen reads it.
// The song itself stays the stage 2 model's immutable value (fm::Value, native/model/); this file keeps a small typed
// copy of what the arrangement draws (tracks, clips, notes, sections, peaks), rebuilt from that value after each change.
// Changes stage 6 makes (mute, solo, tempo, loop) go into the value, so the engine's scene and a later save see them.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "include/core/SkColor.h"
#include "value.h"

namespace fn::song {

struct Note {
  float s = 0, l = 0, v = 1;  // beats from the clip's start (after its offset), length in beats, velocity 0..1
  uint8_t p = 60;
};

struct Clip {
  std::string id, name, buf;  // buf = the audio clip's buffer id ("" for MIDI)
  double start = 0, len = 4, off = 0, dur = 0, gain = 0;
  bool mute = false, midi = false;
  std::vector<Note> notes;
  int lo = 127, hi = 0;  // the notes' pitch range
};

struct Track {
  std::string id, name, kind, grp;
  SkColor color = 0xff7a8bff;
  int depth = 0;  // how many groups it sits in
  bool mute = false, solo = false, bus = false;
  double vol = 0.8, pan = 0;
  std::vector<Clip> clips;
};

struct Section {
  std::string name;
  double start = 0, len = 4;
  SkColor color = 0xff4cc9f0;
};

// a waveform overview: N min/max pairs over the whole buffer (the .421's peaks/<id>.pk, or made from decoded audio)
struct Peaks {
  std::vector<int16_t> mm;  // 2N: min, max (value = sample * 32767)
  double frames = 0, sr = 48000;
  int n() const { return (int)mm.size() / 2; }
};

// Audio a song file carries (a .421's audio/ parts), decoded to float on demand.
struct Audio {
  std::string id, part, enc;
  double sr = 48000;
  int ch = 1;
  int64_t len = 0;
};

class Song {
 public:
  bool open(const std::string& path, std::string& err);
  bool openValue(const fm::Value& song, const std::string& name);  // a song value (tests, templates)
  bool empty() const { return tracks.empty(); }

  std::string path, name;
  double bpm = 120, endBeat = 64;
  bool loopOn = false;
  double loopA = 0, loopB = 16;
  std::vector<Track> tracks;
  std::vector<Section> sections;
  std::unordered_map<std::string, Peaks> peaks;  // by buffer id
  std::unordered_map<std::string, Audio> audio;  // by buffer id
  std::string fileBytes;                         // the .421 (zip) for reading audio parts later
  uint64_t version = 0;                          // grows with every change (screens compare it)

  // ---- changes (into the song value, then the typed copy is rebuilt)
  void setTrackFlag(int track, const char* key, bool on);  // "mute" | "solo"
  void setBpm(double bpm);
  void setLoop(bool on, double a, double b);

  // The engine's scene (fm::scene, the C++ nbScene) as JSON text. audioDir: where the WAV files of the audio clips are
  // (written by writeAudio); "" = audio tracks go without clips.
  std::string sceneJson(double sampleRate, const std::string& audioDir) const;
  // Decodes the song's audio parts (FLAC, f32z) into WAV files in dir (once per buffer); returns how many are there.
  int writeAudio(const std::string& dir, std::string& err);
  const fm::Value& value() const { return fRoot; }

 private:
  void rebuild();
  void setTrackKey(int track, const char* key, fm::Value v);
  fm::Value fRoot;
  std::unordered_map<std::string, std::string> fWav;  // buffer id -> wav file name in the audio dir
};

SkColor parseColor(std::string_view css, SkColor fallback);

// task NUI13 (ARA, as the page's nbAraFx): when set, the first plug-in on an audio track that the filter says offers ARA
// (by its bundle path and uid) gets "ara":true in the scene and plays the track's clips. Null = off (the default).
void setAraFilter(std::function<bool(const std::string& path, const std::string& uid)> ok);

}  // namespace fn::song
