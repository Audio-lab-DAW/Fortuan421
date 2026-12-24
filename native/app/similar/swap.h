// Fortuan Native: similar sounds, the swap (Ilja, 24 Dec 2026: "press the button and then you can swap all the sounds
// for similar ones ... in the whole DAW"). What can be swapped (a target):
//   a pad of the Drum kit     for another drum sound of the app (kit pads, kicks, Kick designer presets) or a one-shot
//                             of the sample library
//   an instrument             for another of its presets
//   a Sampler, Emit or Vector Grain   for another sample of the library
//   an audio clip             for another sample of the library
// Every target remembers its first sound (the reference), with the song and without an undo step. "Next" walks away
// from it along the list of the most similar sounds, "Previous" walks back and ends at the first sound itself. A sound
// set by hand in between becomes the new first sound. The pads and instruments are those of the track the device
// panel shows; a swap is one undo step, also when it changes sixteen pads.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "similar/listener.h"
#include "similar/prints.h"
#include "similar/sounds.h"
#include "value.h"

namespace fn {
class AppCore;
}
namespace fn::smp {
class Library;
struct Info;
}
namespace fn::sim {

struct Target {
  enum Kind { Pad, Preset, Sample, Clip } kind = Preset;
  int pad = -1;       // Pad: which of the 16
  std::string clip;   // Clip: its id
};

// a row of the "Most similar" list
struct Shown {
  std::string key, name, from;
  double score = 0;   // 0..1
  bool now = false;   // this one sounds now
};

class Swapper {
 public:
  Swapper(AppCore& app, Book& book, Listener& listener);
  // ---- what there is to swap
  bool instTarget(Target& out, std::string* why = nullptr);  // the shown track's instrument: its preset or its sample
  bool isKit();                                // the shown track plays the Drum kit
  std::vector<Target> pads();                  // its pads a swap changes: not empty, not locked
  std::vector<Target> clips();                 // the selected audio clips
  // ---- the swap. dir +1 = the next similar sound, -1 = the one before
  void step(const std::vector<Target>& ts, int dir);
  void first(const std::vector<Target>& ts);   // back to the first sound
  void keep(const std::vector<Target>& ts);    // what sounds now is the first sound from here on
  void choose(const Target& t, const std::string& key);  // a row of the list
  // the most similar sounds as far as they are known now (pending: the app is still listening, ask again)
  std::vector<Shown> list(const Target& t, size_t n, bool* pending = nullptr);
  bool away(const Target& t);                  // it has a first sound and something else sounds now
  std::string firstName(const Target& t);      // "" = none
  bool locked(int pad);
  void lock(int pad, bool on);
  // ---- what the app hears of it
  std::function<void(const std::string& text, int kind)> say;         // one small line
  std::function<void(const std::string& track, int pitch)> hear;      // play the new sound once (the song stands)
  std::function<void(const std::string& buf)> hearAudio;              // or the beginning of a recording of the song
  int swaps = 0;                               // how many sounds were changed so far (tests)

 private:
  struct Choice {
    std::string key, name, from, path, preset;
    Print print;
    fm::Value v;   // a pad's sound / nothing
  };
  struct Session {
    std::string k, n, p, kind;   // the first sound: key, name, preset id, "one-shot" | "loop" | "long"
    fm::Value v;                 // ... and all of it, to come back to
    Print fp;
    std::vector<std::string> seen;
    bool has(const std::string& key) const;
  };
  struct Plan {
    Target t;
    bool ok = false;             // there is something to swap
    std::string why;             // ... or why not
    std::string id, track, label;
    std::string curKey, curName, curPreset, curKind;
    fm::Value cur;
    Print curPrint;
    Session s;
    std::vector<Choice> choices;
    std::vector<Sound> hear;     // what has to be listened to before the list is whole
    std::vector<std::pair<int, double>> order;  // the choices, most similar first
    int pos = -1;                // where the current sound stands in it, -1 = it is the first sound
  };
  struct Move { Plan p; int to = -2; };  // to: a place in p.order, -1 = the first sound, -2 = stay
  Plan plan(const Target& t);
  void go(std::vector<Target> ts, int dir, const std::string& key, bool waited);
  bool commit(std::vector<Move>& ms, const char* label);
  std::string import(const std::string& path, const std::string& name, double maxSecs, double* secs);
  bool printOfBuf(const std::string& buf, double s, double e, const std::string& name, Print& out, std::string& kind, std::string& key);
  std::string pathOfBuf(const std::string& buf) const;
  fm::Value store() const;
  void load();
  void save();
  Session* session(const std::string& id);
  fm::Value kitPads(const fm::Value& inst) const;
  AppCore& fApp;
  Book& fBook;
  Listener& fListener;
  // kept with the song (its view values, no undo step): the first sounds by target, and which library file is which
  // recording of the song
  const void* fOf = nullptr;
  int fOfN = -1;
  std::map<std::string, Session> fRefs;
  std::map<std::string, std::string> fBufs;   // library path -> the song's buffer id
  struct Own { Print print; std::string kind; };
  std::unordered_map<std::string, Own> fOwn;  // recordings of the song that were listened to (until the app closes)
  std::shared_ptr<int> fAlive = std::make_shared<int>(0);
};

}  // namespace fn::sim
