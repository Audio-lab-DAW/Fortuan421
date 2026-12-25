// Fortuan Native: a long list to choose one thing from, with a search field above it and a picture in front of each row: all the
// mice and all the keyboards of Settings > Shortcuts > Mouse tools. The arrows walk it, Enter takes the marked row.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"

namespace fn::frame {

struct PickRow {
  std::string label, sub;
  std::string head;                                          // the heading it stands under ("" = none)
  std::function<void(SkCanvas*, const SkRect&, const ui::Ctx&)> picture;
  std::function<void()> run;
  bool checked = false;
  std::vector<std::string> groups;                           // the groups it belongs to
  bool found = false;                                        // it shows only when it is searched for
};
// it opens at `at` (window points), over the window of `from`; `groups` are buttons over the list, one of them shows only its own rows
ui::View* openPickList(ui::Window& w, const std::string& title, const std::string& hint, std::vector<PickRow> rows, SkPoint at, ui::View* from,
                       std::vector<std::string> groups = {});

}  // namespace fn::frame
