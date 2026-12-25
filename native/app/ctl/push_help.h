// Fortuan Native: one table that says what every control of the Push 1 does: a tap, a hold, with Shift. The Push's own display reads
// it (hold User and press anything), the Push window and the tutorial too, so they can never tell different things.
#pragma once
#include <string>
#include <vector>

#include "ctl/push_pics.h"

namespace fn::ctl {

struct PushHelp {
  const char* id;      // the control's id in push_map.h; "pads", "knobs", "up", "lo" and "sc" stand for the whole group
  const char* name;
  pic::Id pic;
  const char* tap;     // plain sentences without a full stop, at most 60 letters: one line of the Push's display
  const char* hold = "";
  const char* shift = "";
  const char* dial = "";  // the left dial turned while it is held
};
const std::vector<PushHelp>& pushHelp();
// what one does on a page: the control and a few words, four at most
struct PageTip { const char* id; const char* say; };
const std::vector<PageTip>& pageTips(pic::Id page);
const PushHelp* pushHelpFor(const std::string& controlId);  // never null for a control of the Push

}  // namespace fn::ctl
