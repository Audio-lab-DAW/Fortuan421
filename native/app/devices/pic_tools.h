// Fortuan Native: the buttons that change what a device's picture shows in one go: Invert, Reverse, Double, Flat, Random
// for a drawn curve, Earlier, Later, Random, Clear for a row of steps (InstPic::tools). They stand side by side in one row
// under the shape, each with a drawn sign; a design line places them with "c:@tools" (design.h). A right-click on the
// picture lists the same by name.
#pragma once
#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#include "core/ui/view.h"
#include "devices/inst_pics.h"
#include "include/core/SkColor.h"

namespace fn::dev {

double toolChance();  // 0..1, for Random

void drawToolSign(SkCanvas* c, const std::string& id, SkPoint mid, SkColor ink);

// the tools of everything that has steps (Step FX, Tape Stop, Step Sequencer, Arpeggiator): the first n move along and come back at the other
// end, or all of them are made anew or go
inline constexpr PicTool kEarlier = {"shl", "Earlier", "every step one place to the left, the first goes to the end"};
inline constexpr PicTool kLater = {"shr", "Later", "every step one place to the right, the last goes to the start"};
template <class T, class R> bool stepTool(std::vector<T>& st, const std::string& id, size_t n, const T& none, R random) {
  n = std::min(n, st.size());
  if (!n) return false;
  if (id == "shl") std::rotate(st.begin(), st.begin() + 1, st.begin() + (long)n);
  else if (id == "shr") std::rotate(st.begin(), st.begin() + (long)n - 1, st.begin() + (long)n);
  else if (id == "clr") st.assign(st.size(), none);
  else if (id == "rnd") for (auto& q : st) q = random();
  else return false;
  return true;
}

class PicTools : public ui::View {
 public:
  static constexpr float kH = 22, kCell = 28;
  explicit PicTools(const std::vector<PicTool>* tools);
  std::function<void(const std::string& id)> onPick;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override { fHot = -1; invalidate(); }
  std::string hintAt(SkPoint p) const override;
  std::string describe() const override { return "picture tools"; }

 private:
  int at(SkPoint p) const;
  SkRect cell(int i) const;
  const std::vector<PicTool>* fTools;
  int fHot = -1, fDown = -1;
};

}  // namespace fn::dev
