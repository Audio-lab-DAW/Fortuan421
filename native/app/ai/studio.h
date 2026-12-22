// Fortuan Native: what the assistant's production skills share. They read the song (which track is the kick, the bass, the
// vocal), change it in one step, offer up to four versions to compare (A / B / C, off, keep) and say why when teaching is on.
// Rules for all of them: a question never changes the song; nothing is rendered or measured unless asked for; notes are never
// written over another clip.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "ai/assistant.h"
#include "ai/song_edit.h"

namespace fn::song { class Song; }

namespace fn::ai {

struct AiServices;
class Ear;
struct MixHeard;

std::string lowerText(std::string s);
std::string trimText(const std::string& s);
// "what is mastering?", "should I sidechain the bass?": answered in words. "can you ...", "please ..." are requests.
bool isQuestion(const std::string& text);
std::string fmtNum(double v, int digits = 1);   // "2.5", "3"
std::string fmtDb(double v);                    // "-3.0", "+1.5"
std::string fmtHz(double hz);                   // "120 Hz", "3.5 kHz"
std::string joinText(const std::vector<std::string>& v, const char* sep = ", ");

// what a track is in the mix, from its name, else its instrument: kick snare hats perc drums sub bass vocal lead pluck pad
// chords keys fx, return, group, audio, synth
std::string roleOf(const Value& track);
bool isDrumRole(const std::string& role);
bool isKit(const Value& track);                 // a Drum kit instrument
// the drum kit's note for a part: k kick s snare c clap r rim h closed hat o open hat sh shaker cg conga cb cowbell rd ride
// cr crash t1 t2 t3 toms
int padOf(const Value& track, const std::string& part);

// repeatable random numbers 0..1
struct Rand {
  uint32_t s;
  explicit Rand(int seed) : s(seed ? (uint32_t)seed : 1) {}
  double operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s % 100000) / 100000.0; }
};

struct Variant {
  std::string name, note;                       // "Ducker", what it does in numbers
  std::string id;                               // the recipe ("S2")
  Value song;                                   // the whole song with this version on
};
struct VariantSet {
  std::string kind, title;                      // "sidechain", "Bass under Kick"
  Value off;                                    // the song before
  std::vector<Variant> v;
  int cur = 0;                                  // -1 = off
};

// a list of things to fix (the mix, against a reference, the energy of the arrangement): numbered, each done and taken back alone
struct FixItem {
  int level = 1;                                // 0 = first to fix, 2 = small
  std::string text, fix, why;
  std::function<void(Edit&)> move;              // null = by ear, or `run`
  std::function<std::string()> run;             // an answer of its own instead (mastering)
  Value before, after, stamp;                   // the song around the change, and the step that holds it
};
struct FixList {
  std::string kind;                             // "fix", "ref", "nrg"
  std::vector<FixItem> items;
};

class Studio {
 public:
  explicit Studio(AiServices& a) : ai(a) {}
  ~Studio();
  AiServices& ai;

  song::Song* song() const;                     // the open song (null = none)
  bool playing() const;
  double bpm() const;
  int selectedTrack() const;
  // one undo step; the screen and the engine follow
  void commit(const Value& song, const std::string& label);

  // ---- listening (ear.h). `work` runs on a job thread and returns what to do on the UI thread when it is ready: change the
  // song and say what was found. Answers with `first` meanwhile, or with why it cannot listen now
  using Then = std::function<std::string()>;
  std::string listen(const std::string& first, std::function<Then(Ear&)> work);
  // a change worked out on the song as it was, made on the song as it is now
  void apply(const Value& was, const Value& want, const std::string& label);

  // tracks a word means: a track's name first, then its role ("the bass"); not = a track id to leave out
  std::vector<std::string> find(const Edit& e, const std::string& words, const std::string& notId = "") const;
  std::string trigger(const Edit& e, const std::string& words) const;     // the track to duck under ("" = none)
  std::string trackArg(const Edit& e, const Json& v) const;               // a tool's track: id, name or index
  std::vector<std::string> trackArgs(const Json& in, const char* key) const;

  // ---- versions to compare. make() turns the first one on (one undo step) and answers with the list
  std::string make(VariantSet s, const std::string& extra);
  VariantSet* set();                            // the newest set; gone when the song was replaced or its step undone
  std::string pick(int i);                      // -1 = off
  std::string keep(int i);
  std::string drop();                           // the song as before the set
  std::string compareRule(const std::string& s);  // "hear B", "switch to C", "keep B", "compare off" ("" = something else)
  std::shared_ptr<FixList> fixes;               // the newest list
  bool isDone(const FixItem& it) const;         // its change is in the song (Undo takes the tick away)
  void restamp();                               // the song's newest step was rewritten (several steps became one)

  // ---- teaching: what was done and why
  void did(const std::string& what, const std::string& why);
  std::string why();                            // " Why: ..." while teaching is on, else ""; starts a new list
  std::vector<std::pair<std::string, std::string>> lastWhy;
  bool teaching() const;
  std::string lastSkill;                        // which skill answered last ("another one")

 private:
  bool sameSong(const Value& was) const;
  std::weak_ptr<Ear> fEar;                      // the one that listens now
  std::shared_ptr<const MixHeard> fMix;         // the newest measurements, and the song they are of
  Value fMixOf;
  VariantSet fSet;
  Value fStamp;                                 // the song right after the set's newest change
  std::vector<std::pair<std::string, std::string>> fWhy;
};

// the skills, in the order they get a sentence (each adds itself to the registry)
void addMixSkills(Studio& st);                  // skills_mix.cpp: sidechain, glue, routing
void addArrangeSkills(Studio& st);              // skills_arrange.cpp: transitions, bass lock, variations, shared spaces, arrangement
void addWriteSkills(Studio& st);                // skills_write.cpp: drums, chords, melodies, sound recipes, short answers
void addListenSkills(Studio& st);               // skills_listen.cpp: mix check, levels, balance, EQ space, mastering
void addCheckSkills(Studio& st);                // skills_checks.cpp: kick and bass, mono, width, vocal chain, rides, export
void addFixSkills(Studio& st);                  // skills_fixit.cpp: fix-it list, reference match, energy map

std::string masterTo(Studio& st, double lufs, double tp);  // skills_listen.cpp

// tool input helpers
Json toolSchema(std::initializer_list<std::tuple<const char*, const char*, const char*>> props, std::initializer_list<const char*> req = {});
bool argOn(const Json& in, const char* key, bool def = false);

}  // namespace fn::ai
