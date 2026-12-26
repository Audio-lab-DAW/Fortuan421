// Fortuan Native: every named place of the song in one list (Ilja's pick LS2, 26 Dec 2026): sections, markers and the loops kept by
// name, by their position. Opened by the list button over the track headers and by arr.places.
#pragma once
#include <string>
#include <vector>

#include "core/ui/widgets.h"

namespace fn::song { class Song; }

namespace fn::ui {
class ArrangeScreen;

struct Place {
  enum Kind { Section, Marker, Loop } kind = Section;
  double a = 0, b = 0;                 // a marker: b = a
  std::string id, name;                // a section without an id: its number is in i
  int i = 0;
  SkColor color = 0;                   // 0 = the loop's
  std::string bars, what, time;        // "1 to 49", "48 bars", "1:36"
};
std::vector<Place> placesOf(const song::Song& s);

class PlacesList : public View {
 public:
  explicit PlacesList(ArrangeScreen* s);
  static constexpr float kRow = 24, kPad = 5;
  static constexpr int kMost = 18;     // more than these: it scrolls
  void paint(SkCanvas* c, const Ctx& x) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  void focusChanged() override {}      // no ring: the lit row says enough
  std::string describe() const override { return "Places"; }
  const std::vector<Place>& rows() const { return fRows; }
  SkRect rowRect(int i) const;         // in the window

 private:
  class Rows;
  float barRoom() const { return (int)fRows.size() > kMost ? 9 : 0; }  // the scroll bar stands beside the rows
  void go(int i);
  void menu(int i, SkPoint at);
  void setHot(int i, bool show);
  ArrangeScreen* fS;
  std::vector<Place> fRows;
  float fBarsW = 0, fWhatW = 0, fTimeW = 0;
  int fHot = -1;
  ScrollView* fScroll = nullptr;
  Rows* fList = nullptr;
};

}  // namespace fn::ui
