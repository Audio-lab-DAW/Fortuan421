// Fortuan Native: the sample library as the tree of its folders (Ilja, 26 Dec 2026: "pick the folder and then the whole map
// tree will appear on the browser"). Every folder the user added is a row at the top; it folds open into the folders in it
// and its sounds. Only folders with sounds in them are there: the library is what is shown, nothing is read from the disk.
// One view that paints the rows in sight; what a sound's row says is asked from the library when it is first painted.
#pragma once
#include <functional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/ui/live_sign.h"
#include "core/ui/widgets.h"
#include "devices/browse_part.h"
#include "devices/browser_list.h"
#include "samples/library.h"

namespace fn::smp {

// one sound's line, the same in the flat list and in the tree (views.cpp): star, name, tempo, key, its small wave
struct SampleLine {
  const Sample& s;
  const Fit& fit;
  const ui::HeardSound& heard;
  bool compact = false, selected = false, hot = false;
  double score = -1;  // how close it is, -1 = not asked
  float indent = 0;
  bool bySound = false;  // the search found it by its sound: a small wave before the name
};
void drawSampleLine(SkCanvas* c, const ui::Ctx& x, const SkRect& row, const SampleLine& l);
SkRect sampleSignBox(const SkRect& row, float indent);  // where the cassette of a heard sound turns

class FolderTree : public ui::View {
 public:
  FolderTree(const Library& lib, const ui::HeardSound& heard, bool compact);
  void refresh(const SongInfo& song);        // what changed in the library since
  void show(const std::string& path);        // a folder, opened, or a sound: folds open what it lies in and brings it into view
  void select(const std::string& path);
  const std::string& selected() const { return fSel; }
  bool folder(const std::string& path) const;
  std::function<void()> onWhere;             // something else is chosen
  struct Row { std::string name, path; int depth = 0, count = 0; bool folder = false, open = false, note = false; };
  std::vector<Row> where() const;            // the folders down to what is chosen, itself too when it is one
  int count() const { return (int)fRows.size(); }
  Row row(int i) const;
  int rowOf(const std::string& name) const;  // -1 = not there, or folded away
  SkRect rowRect(int i) const;               // window points
  SkPoint foldAt(int i) const;               // its arrow, window points
  void toggle(int i);
  std::vector<Row> inside(const std::string* dir) const;  // Columns: what is in a folder; none = the folders at the top
  bool keyDown(const KeyEvent& e);
  void heardMoved(bool all);                 // draws the heard sound's row again, or only the cassette in it
  std::function<void(const std::string& path, bool sound)> onPick;
  std::function<void(const std::string& path)> onHear, onUse, onStar;
  std::function<void(const std::string& path, SkPoint at)> onMenu;
  std::function<void(const Sample& s, int phase, SkPoint win)> onDrag;
  std::function<void(SkRect row, bool top)> onReveal;  // bring it into sight; top: it goes to the upper edge
  std::function<void()> onLookAgain;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override { if (!hovered() && fHot >= 0) { fHot = -1; invalidate(); } }
  void wake(double now) override;
  std::string helpAt(SkPoint p, SkRect* area) const override;
  std::string describe() const override { return "sample folders"; }

 private:
  struct Node {
    std::string name, path;
    int parent = -1, depth = 0, count = 0;  // count: the sounds in it and in the folders in it
    bool folder = false;
    std::vector<int> kids;
  };
  struct Known { Sample s; Fit fit; };
  struct Ref { int node; bool note; };
  void build();
  void flatten();
  int at(SkPoint p) const;
  int find(const std::string& path) const;   // the first node with this path, -1
  bool open(const Node& n) const { return n.folder && fOpen.count(n.path) > 0; }
  SkRect box(int r) const { return SkRect::MakeXYWH(0, (float)r * fH, bounds().width(), fH); }
  float indent(const Node& n) const { return (float)n.depth * kStep; }
  const Known* known(const std::string& path);
  Row rowFor(const Node& n) const { return {n.name, n.path, n.depth, n.count, n.folder, open(n), false}; }
  void pick(int r);
  static constexpr float kStep = 16;
  const Library& fLib;
  const ui::HeardSound& fHeard;
  bool fCompact, fFirst = true;
  float fH;
  SongInfo fSong;
  uint64_t fSeen = 0, fFiles = 0;
  std::vector<Node> fNodes;
  std::vector<int> fTop;
  std::vector<Ref> fRows;
  std::set<std::string> fOpen;
  std::unordered_map<std::string, Known> fKnown;
  std::string fSel, fReveal;
  int fHot = -1, fTries = 0;
  dev::Grab fGrab;
  Sample fHeld;
};

}  // namespace fn::smp
