// Fortuan Native: the Presets window on the computer's screen. It shows the lists the Push shows (presets with Browse; devices,
// effects and instruments with Add), with the same rows picked: turning on the Push moves the rows here, a click here moves
// the Push. It opens and closes with the list on the Push (Controllers::syncPushList).
#pragma once
#include <string>

#include "core/ui/widgets.h"

namespace fn::ctl {

class Hub;
class PushListColumn;

class PushList : public ui::Box {
 public:
  static constexpr float kW = 600;
  explicit PushList(Hub& hub);
  std::string describe() const override { return "Push list"; }
  void sync();  // the Push's list moved
  bool pointer(const PointerEvent& e, SkPoint p) override;  // drag it by any empty place
  bool key(const KeyEvent& e) override;                     // Enter = use, Esc = back
  PushListColumn* column(int level) const { return fCol[level]; }

 private:
  Hub& fHub;
  ui::Label* fTitle;
  ui::Button* fUse;
  PushListColumn* fCol[3];
  bool fDrag = false;
  SkPoint fDown{0, 0};
};

// one list: rows with their colour, the picked one lit
class PushListColumn : public ui::View {
 public:
  static constexpr float kRow = 22, kTop = 22;
  PushListColumn(Hub& hub, int level);
  void sync();
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  SkRect rowRect(int i) const { return SkRect::MakeXYWH(0, kTop + i * kRow - fOff, bounds().width(), kRow); }
  int rows() const { return (int)fItems.size(); }
  int picked() const { return fSel; }

 private:
  void clamp();
  Hub& fHub;
  int fLevel, fSel = 0;
  bool fActive = false;
  float fOff = 0;
  std::string fTitle;
  std::vector<std::string> fItems;
  std::vector<uint32_t> fColors;
};

}  // namespace fn::ctl
