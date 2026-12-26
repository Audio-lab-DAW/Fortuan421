// Fortuan Native: the Grid's patch (the instrument's part "g": modules and cables), as the old web app kept and laid it out.
// The 42 modules with their knobs, where every knob, socket and small screen of a module sits, and the edits of a patch.
// Nothing here draws or keeps a window: grid_view.h does.
#pragma once
#include <map>
#include <string>
#include <vector>

#include "devices/catalog.h"
#include "include/core/SkRect.h"

namespace fn::dev::grid {

constexpr float kCell = 30;  // a module's place and size are whole cells (Alt = any place)

struct Knob {
  ParamDef p;                          // a number
  std::vector<std::string> opts;       // or a list of words (then p only has its key and name)
  bool list() const { return !opts.empty(); }
};
struct Kind {
  std::string type, name;
  int cat = 0;                         // index into cats()
  std::vector<std::string> ins, outs;  // the sockets' names
  std::vector<Knob> knobs;
  int w = 4, h = 3;                    // cells
  const char* icon = "";
  const Knob* knob(const std::string& k) const;
};
struct Cat { const char* name; SkColor color; };
const std::vector<Cat>& cats();
constexpr int kSounds = 7;                    // the category of Rosetta's sounds
const std::vector<Kind>& kinds();             // in the order of the "+ Module" list
const Kind* kind(const std::string& type);    // null: unknown (kept in the song, not shown)

struct Mod {
  std::string id, type;
  double x = 0, y = 0;  // cells
  fm::Value raw;        // the module as the song has it
  double num(const Knob& k) const;        // the value, or the module's default
  std::string word(const Knob& k) const;
};
struct Cable { std::string a, b; int ao = 0, bi = 0; };

struct Patch {
  std::vector<Mod> mods;
  std::vector<Cable> cables;
  static Patch read(const fm::Value& g);  // patches of older versions had rows of equal modules: they are spread out
  fm::Value write() const;
  int find(const std::string& id) const;  // -1 = none
  void set(int m, const std::string& k, const fm::Value& v);
  int add(const std::string& type, double x, double y);  // at the nearest free place; its index
  int copy(int m);                                       // under the module; its index
  void remove(int m);                                    // with its cables
  void plug(const std::string& a, int ao, const std::string& b, int bi);  // an input takes one cable
  SkRect bounds() const;  // of every module, points
};

// where the parts of a module sit, points of the patch
struct Ctl {
  enum What { Opt, Big, Med, Text } what = Big;
  const Knob* k = nullptr;
  std::string word;                    // Opt: what a click chooses
  float x = 0, y = 0, r = 0;           // the dial's middle
  SkRect hit = SkRect::MakeEmpty();
};
struct Layout {
  SkRect box = SkRect::MakeEmpty(), screen = SkRect::MakeEmpty();  // screen empty: none
  std::vector<SkPoint> ins, outs;
  std::vector<Ctl> ctls;
};
Layout layout(const Mod& m, const Kind& k);

// the value of a live key "gk:<module>:<knob>" and the name the engine has for it ("g3_cut"); false: no such number
bool liveNumber(const fm::Value& g, const std::string& key, std::string& name, double& v);

}  // namespace fn::dev::grid
