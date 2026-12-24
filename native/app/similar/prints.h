// Fortuan Native: similar sounds (Ilja, 24 Dec 2026: "swap all the sounds for similar ones ... in the whole DAW").
// A print is what the app remembers of a sound it has listened to once: the 34-number fingerprint the sample library
// uses (native/engine/jobs/aj_listen.h, aj::feat) and its length. Samples of the library have theirs already; the sounds
// the app makes itself (a preset of an instrument, a drum pad) get one by being played once in the background
// (listener.h). This file is the part without the app: the print, the ranking, and the book the prints are kept in.
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "value.h"

namespace fn::smp {
struct Info;
}
namespace fn::sim {

struct Print {
  std::vector<double> fp;  // 34 numbers, or empty = nothing heard
  double d = 0;            // seconds until it has rung out
  bool ok() const { return fp.size() == 34; }
};

Print printOf(const smp::Info& a);
// a sound the app rendered: its silent end is left off first (a hit rendered into two seconds is as long as it rings),
// so it compares with a sample file that was cut the same way. R empty = mono. Not ok when it is silent.
Print printOfAudio(const std::vector<float>& L, const std::vector<float>& R, double sr);

// The pool ordered by how close each one sounds to `to`: (place in the pool, score 0..1), best first. Every number of the
// fingerprint counts by how unusual it is in this pool (z-scores), with the sample library's weights. Prints that are
// not ok are left out. Equal scores keep the pool's order, so the list is the same every time.
std::vector<std::pair<int, double>> rank(const Print& to, const std::vector<const Print*>& pool);

// a name for a sound that depends on nothing but its settings: the same settings give the same key on every computer.
// Keys are sorted and numbers rounded to six digits first, so two values that only differ in their order are one sound.
std::string canon(const fm::Value& v, const std::unordered_set<std::string>* skip = nullptr);
std::string hashText(std::string_view text);  // 16 hex digits (FNV-1a, 64 bit)

// The prints by key. Two layers: the ones that came with the app (read only) and the ones this computer made, which are
// saved in `path` (similar.json in the settings folder). A key that could not be heard (silence) is remembered until the
// app closes, so nobody asks for it again and again.
class Book {
 public:
  explicit Book(std::string path = "");
  const Print* find(const std::string& key) const;
  bool has(const std::string& key) const { return find(key) != nullptr; }
  bool failed(const std::string& key) const { return fFailed.count(key) > 0; }
  bool known(const std::string& key) const { return has(key) || failed(key); }  // nothing more to find out
  void put(const std::string& key, Print p);
  void fail(const std::string& key) { fFailed.insert(key); }
  size_t size() const { return fOwn.size() + fBuiltIn.size(); }
  size_t own() const { return fOwn.size(); }
  bool dirty() const { return fDirty; }
  bool load();
  bool save();
  int readBuiltIn(std::string_view json);  // how many it holds
  std::string text(bool all) const;        // the saved form: the own ones, or all (to make the built-in file)
  const std::string& path() const { return fPath; }

 private:
  static int read(std::string_view json, std::unordered_map<std::string, Print>& into);
  std::string fPath;
  std::unordered_map<std::string, Print> fOwn, fBuiltIn;
  std::unordered_set<std::string> fFailed;
  bool fDirty = false;
};

}  // namespace fn::sim
