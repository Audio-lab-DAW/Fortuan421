// Fortuan Native: a song change put together from many small ones (the assistant's skills build whole setups: groups, returns,
// effects, sends, clips, volume lines). An Edit starts from the song's value, changes its own copy and gives one new value
// back, so the song takes it as ONE undo step (Song::restore) and nothing happens when a skill gives up half way.
#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "ai/generate.h"
#include "value.h"

namespace fn::ai {

using fm::Value;
using Params = std::vector<std::pair<const char*, Value>>;
inline Value vNum(double v) { return Value::num(v); }
inline Value vStr(const std::string& s) { return Value::str(s); }
inline Value vBool(bool b) { return Value::boolean(b); }
std::string textOf(const Value& v);                          // "" when it is no text
double numOf(const Value& v, double def = 0);

class Edit {
 public:
  explicit Edit(const Value& song);
  Value build() const;                                       // the changed song

  std::vector<Value> tracks;                                 // the track values, in song order
  int track(const std::string& id) const;                    // -1 = none
  std::string id(int t) const { return textOf(tracks[(size_t)t].get("id")); }
  std::string name(int t) const { return textOf(tracks[(size_t)t].get("name")); }
  std::string kind(int t) const { return textOf(tracks[(size_t)t].get("kind")); }
  void set(int t, const char* key, Value v);                 // a track key; a null value takes it out
  Value top(const char* key) const { return fRoot.get(key); }
  void setTop(const char* key, Value v);                     // a song key; null takes it out

  // tracks. The id may be given (the same id in every variant of one set keeps the shared part in place)
  int addTrack(const std::string& kind, const std::string& name, const std::string& color, const std::string& id = "");
  int addInstrument(const std::string& type, const std::string& name, const std::string& id = "");  // -1 = no such instrument
  int addReturn(const std::string& fxType, const std::string& name, const Params& p, const std::string& id = "");
  int group(const std::vector<std::string>& ids, const std::string& name, const std::string& id = "");  // the new group's index
  void removeTrack(const std::string& id);                   // and every send to it; members of a group move out of it
  bool feeds(const std::string& from, const std::string& to) const;  // does `from` play into `to` (output, group, sends)?

  // effects; t = -1 is the master. addFx returns the effect's id ("" = no such effect); preset "" = the defaults
  std::string addFx(int t, const std::string& type, const std::string& preset, const Params& p, bool first = false);
  bool editFx(int t, const std::string& fxId, const std::function<void(Value& fx)>& f);  // the whole {id,type,on,p}
  void setParam(int t, const std::string& fxId, const char* key, Value v);
  void setBand(int t, const std::string& fxId, int band, const Params& p);  // a Pro EQ band's fields
  void removeFx(int t, const std::string& fxId);

  void send(int t, const std::string& ret, double level);
  // clips
  std::string addClip(int t, double start, double len, const std::string& name, const std::vector<GNote>& notes);
  void editClips(int t, const std::function<void(std::vector<Value>& clips)>& f);
  // a part of an automation line: the points between a and b (song beats) are replaced by `mid`, outside it stays as it is.
  // pid as the song names lines ("t:<track>:vol"), values 0..1; own = the knob's own place, used where there is no line
  bool line(const std::string& pid, const std::string& label, double a, double b, const std::vector<std::pair<double, double>>& mid, double own);
  double lineAt(const std::string& pid, double beat, double own) const;

 private:
  std::vector<Value> fxOf(int t) const;
  void putFx(int t, std::vector<Value> fx);
  Value fRoot;
};

// the notes of a clip that sound (inside its window), in song beats
struct SongNote { double s = 0, l = 0, v = .8; int p = 60; };
std::vector<SongNote> notesOf(const Value& clip);
Value noteValue(const GNote& n);
std::vector<Value> listOf(const Value& arr);

double faderPos(double gain);  // a fader's gain as its travel 0..1 (how volume lines are written)
double faderGain(double pos);

// The change from `was` to `want`, made on `live`: what the two have in common keeps the value it has in `live`, so switching
// between two versions of a song keeps everything done to it in the meantime. Lists go by the ids of their members.
Value mergeChange(const Value& was, const Value& want, const Value& live);

}  // namespace fn::ai
