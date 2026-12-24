// A small table of names and values: the names in one column, the values right-aligned in the next, both in the text
// typeface (Ilja, 24 Dec 2026, his pick NU1). It takes lines whose value stands after two or more spaces, as a report for
// the clipboard writes them; a line without such a value is a heading or a sentence of its own.
#pragma once
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "core/ui/widgets.h"

namespace fn::ui {
// "Dropped frames       3" -> {"Dropped frames", "3"}
inline std::pair<std::string, std::string> nameAndValue(const std::string& line) {
  const size_t gap = line.rfind("  "), name = gap == std::string::npos ? gap : line.find_last_not_of(' ', gap);
  if (name == std::string::npos || gap + 2 >= line.size()) return {line, ""};
  return {line.substr(0, name + 1), line.substr(gap + 2)};
}

// One row a line. The rows stay while the text changes, so a table that is refreshed only moves when a line comes or goes.
class ValueTable : public View {
 public:
  explicit ValueTable(size_t most) : fMost(most) { gap(2); }
  void setText(const std::string& t) {
    size_t n = 0;
    for (size_t at = 0; at < t.size() && n < fMost; ++n) {
      const size_t end = std::min(t.find('\n', at), t.size());
      const auto [name, value] = nameAndValue(t.substr(at, end - at));
      at = end + 1;
      if (n == fRows.size()) {
        View* r = add<View>();
        r->row().gap(18);
        Row q{r, r->add<Label>("", 2, Label::Lab), r->add<Label>("", 2, Label::Ink)};
        q.name->grow().shrink(1);
        q.value->mono().shrink(0);
        fRows.push_back(q);
      }
      const Row& q = fRows[n];
      q.name->setText(name);
      q.value->setText(value);
      q.value->setHidden(value.empty());
      q.row->setHidden(false);
    }
    for (size_t i = n; i < fRows.size(); ++i) fRows[i].row->setHidden(true);
  }

 private:
  struct Row { View* row; Label *name, *value; };
  std::vector<Row> fRows;
  size_t fMost;
};
}  // namespace fn::ui
