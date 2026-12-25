// Fortuan Native: Rename several (Ilja, 24 Dec 2026, number 37): with two or more tracks or clips selected, Rename names all of
// them: one name with numbers, or one word replaced in every name. The names change on the tracks and clips while typing.
#pragma once
#include <string>
#include <vector>

namespace fn::ui {
class ArrangeScreen;
class View;

struct NamePlan {
  bool replace = false;      // false = one name for all, true = `find` becomes `with` in every name
  std::string name;          // "Vocal": Vocal 1, Vocal 2 …; "Vocal 3" begins at 3
  bool numbers = true;
  std::string find, with;
};
// the new names, in the order of the old ones; a name that would end up empty stays as it is
std::vector<std::string> newNames(const std::vector<std::string>& old, const NamePlan& p, size_t most = 40);

// opens the window for these tracks or clips (ids); null = fewer than two
View* renameMany(ArrangeScreen* a, bool clips, const std::vector<std::string>& ids);
// what Rename means now: the selected clips (a clip with its repeats counts once), each with all the ids it stands for
std::vector<std::vector<std::string>> clipUnits(ArrangeScreen* a);
bool renameSelection(ArrangeScreen* a, bool clips);  // false = one thing or none is selected: the caller renames that one

}  // namespace fn::ui
