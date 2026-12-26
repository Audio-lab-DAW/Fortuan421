// Fortuan Native: the macro device of a track (the web app's t.macro). Dials, sliders, XY pads and buttons on a grid of six
// rows; each moves any number of knobs, in the whole song, each knob over its own range. Design adds, moves, sizes, names and
// colours them. What a macro does to the knobs is in arrange/macro_turn.cpp.
//   macro = {items: [{id, kind: dial | hs | vs | xy | btn | label, x, y, w, h, name, col, v, v2, tog, routes: [{pid, a, b, inv, ax}]}]}
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "value.h"

namespace fn::ui { class Lit; }
namespace fn::dev {

fm::Value macroNew();                                                 // four dials
double macroRouteAt(const fm::Value& route, double v, double v2);     // where the route's knob goes (0..1)
fm::Value macroWith(const fm::Value& macro, const std::string& item, const std::function<fm::Value(const fm::Value& item)>& f);
fm::Value macroItem(const fm::Value& macro, const std::string& item);

class MacroPanel : public ui::View {
 public:
  MacroPanel();
  void set(const fm::Value& macro, const fm::Value& tracks, const std::string& trackId);
  void setClosed(bool c);  // only a slim bar with the name
  bool closed() const { return fClosed; }
  void setLearning(const std::string& item);
  void setDesign(bool on);
  bool design() const { return fEdit; }
  const std::string& selected() const { return fSel; }

  std::function<void(const std::string& item, double v, double v2, int phase)> onTurn;  // 0 press, 1 move, 2 let go
  std::function<void(const fm::Value& macro, bool live)> write;                          // Design; live = a drag goes on
  std::function<void(const std::string& item)> onLearn;                                  // the link button
  std::function<void()> onRemove;
  std::function<void(bool closed)> onClosed;

  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override { fHot = {}; invalidate(); }
  std::string describe() const override { return "macros"; }

  // the places of the parts, in this view (tests click them)
  enum Part { None, Close, Title, Design, Remove, Add, Item, Name, Link, Body, Corner };
  struct Hit {
    Part part = None;
    int i = -1;  // Add: which kind; the item's parts: which item
    bool operator==(const Hit& o) const { return part == o.part && i == o.i; }
  };
  SkRect rect(Hit h) const;
  Hit hitAt(SkPoint p) const;
  int items() const { return (int)fItems.size(); }
  static const std::vector<std::pair<std::string, std::string>>& kinds();  // id, name

 private:
  struct It { std::string id, kind, name; int x = 0, y = 0, w = 1, h = 1; SkColor col = 0; double v = 0, v2 = .5; bool tog = false; int routes = 0; };
  SkRect cell(const It& t) const;
  int cols() const;
  bool free(int x, int y, int w, int h, int but) const;
  void place(int w, int h, int& x, int& y) const;
  void read();
  void resize();
  void turn(int i, SkPoint p, int phase, uint32_t mods);
  static bool pad(const It& t) { return t.kind == "btn" || (t.tog && (t.kind == "hs" || t.kind == "vs")); }  // drawn as an On / Off button
  void paintItem(SkCanvas* c, const ui::Ctx& x, int i, ui::Lit& light);
  void inspector();
  void later();
  void wake(double now) override;
  void edit(const std::string& item, const char* key, fm::Value v, bool live);
  void editRoute(int r, const char* key, fm::Value v, bool live);
  std::string knobName(const std::string& pid) const;
  fm::Value fMacro, fTracks;
  std::string fTid, fSel, fLearn, fShown;
  std::vector<It> fItems;
  bool fClosed = false, fEdit = false, fDirty = false;
  Hit fHot, fHeld;
  SkPoint fFrom{0, 0};
  double fV0 = 0;
  It fWas;
  bool fMoved = false;
  std::pair<std::string, std::string> fTyped;  // a name being typed: item, text
  double fTypedAt = 0;
  void typed();
  ui::ScrollView* fInsp = nullptr;
};

}  // namespace fn::dev
