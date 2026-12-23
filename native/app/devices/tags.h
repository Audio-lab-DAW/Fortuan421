// Fortuan Native: favourites and colour tags of the Browser (Ilja, 23 Dec 2026).
// Anything the Browser lists can be a favourite and can carry several colours at once. Every colour is a tag with a name of
// its own ("Blue" until the user names it), and all eight have their own tab in the Browser, beside the favourites' tab.
// A thing's tags are a set of bits: tagBit(1) = the first colour.
// What is marked is named by a key: a device "inst:saw" / "fx:comp", a preset "inst:saw/bright" (a preset id, or "my:" and
// the name for one of the user's own). A plug-in's key is its catalog type. Samples keep their mark in their own library
// (samples/library.h: the same eight colours).
// Kept in the prefs: devices.favourites (devices, words) as before, browser.tags for the rest as JSON:
//   {"names": [8 texts], "favs": [preset keys], "items": [[key, 1..8, more...], ...]}
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace fn::dev {

constexpr int kTags = 8;
extern const uint32_t kTagColors[kTags];
extern const char* const kTagColorNames[kTags];
int tagOfColor(uint32_t argb);  // 1..8, 0 = none of them
constexpr unsigned tagBit(int tag) { return tag >= 1 && tag <= kTags ? 1u << (tag - 1) : 0u; }
constexpr unsigned kAllTags = (1u << kTags) - 1;
int tagsIn(unsigned bits);      // how many
int firstTag(unsigned bits);    // the lowest, 0 = none

class Tags {
 public:
  void fromText(const std::string& json);  // a damaged text = nothing marked
  std::string toText() const;
  unsigned of(const std::string& key) const;  // bits, 0 = none
  bool has(const std::string& key, int tag) const { return of(key) & tagBit(tag); }
  void set(const std::string& key, unsigned bits);
  bool fav(const std::string& key) const;
  void setFav(const std::string& key, bool on);
  const std::vector<std::string>& favs() const { return fFavs; }
  std::string name(int tag) const;         // the user's name, else the colour's
  bool named(int tag) const { return tag > 0 && tag <= kTags && !fNames[(size_t)tag - 1].empty(); }
  void rename(int tag, const std::string& name);  // "" or the colour's own name = unnamed again
  int count(int tag) const;                // things that have it (without samples)
  void clear(int tag);                     // the tag goes from everything; it keeps its name
  void moved(const std::string& from, const std::string& to);  // a preset of the user's got another name; "" = it is gone

 private:
  std::array<std::string, kTags> fNames;
  std::vector<std::string> fFavs;
  std::map<std::string, unsigned> fItems;
};

}  // namespace fn::dev
