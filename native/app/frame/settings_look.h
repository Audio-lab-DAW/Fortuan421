// Fortuan Native: the drawn parts of the Settings window (task WLP, 22 Dec 2026): tab icons, the cards rows sit in, and
// small previews that show what the rows below them do. Everything is drawn from the theme; nothing here moves by itself.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/ui/widgets.h"
#include "frame/settings.h"
#include "frame/store.h"

namespace fn::frame {

// a 16-point line icon of a Settings tab ("general", "look", ...); an unknown id draws nothing
void drawTabIcon(SkCanvas* c, const std::string& tab, const SkRect& r, SkColor col);
// task VMN: every page has a colour of its own, in the tab list and the page's title
SkColor tabColor(const std::string& tab, const ui::Theme& t);
// the page's title: its picture on a tile of its colour, the name, one line about it; `right` = a control at the right end
ui::View* addPageHead(ui::View* page, const std::string& tab, const std::string& title, const std::string& about);
// the same in one line, for the window's fixed head: the picture and the name change with the tab (setTab)
class PageTitle : public ui::View {
 public:
  PageTitle();
  void setTab(const std::string& tab, const std::string& title);
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  std::string describe() const override { return "Page title"; }

 private:
  std::string fTab;
  ui::Label* fName;
};
// a section title inside a page, as over the rows of the other pages
void addSectionHead(ui::View* page, const std::string& tab, const std::string& title);
// one line under the page's title
std::string tabAbout(const std::string& tab);

// a group of rows
class Card : public ui::View {
 public:
  Card();
  void paint(SkCanvas* c, const ui::Ctx& x) override;
};

// A choice of two to five short things side by side in one sunk-in row (the step chooser of the devices, without a title):
// the chosen one is lit. Every option is a view of its own that says "said: Option", so a test or a screen reader finds it.
// (sideBySide: this row's choices stand so; the effect tiles' five looks are pictures in a drop-down list instead)
bool sideBySide(const SettingRow& r, const std::vector<std::pair<std::string, std::string>>& opts);
class SegRow : public ui::View {
 public:
  SegRow(std::vector<std::pair<std::string, std::string>> opts, std::string said, std::function<void(const std::string&)> pick, float h = 22);
  void setValue(const std::string& v);
  const std::string& value() const { return fValue; }
  std::function<void(const std::string& value)> onPoint;  // the pointer came onto that option ("" = it left)
  std::function<void(SkPoint)> onMenu;                    // right-click, window point
  bool quiet = false;                                     // in a row: a faint tint instead of the dark well (ui::quietFace)
  std::function<SkColor(const ui::Theme&)> color;         // the lit option's colour (none = the theme's accent)
  static bool fits(const std::vector<std::pair<std::string, std::string>>& opts);  // few and short enough to stand side by side
  static float widthOf(const std::vector<std::pair<std::string, std::string>>& opts);
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  std::string describe() const override { return "choice " + fSaid; }
  void pick(const std::string& v) { if (fPick) fPick(v); }
  const std::string& said() const { return fSaid; }

 private:
  std::string fSaid, fValue;
  std::function<void(const std::string&)> fPick;
};

// The rows of the Settings pages (settings_visual.cpp): the small picture at the left, the name beside it, the control behind
// the column of names. What belongs together is the ROW: nothing is drawn around the pictures or around a section, only a
// hair-thin line stands between any two rows, from the name to the right edge (Ilja, 25 Dec 2026: with "a box around every icon together as a
// group, it's hard to see which icon is which with what text and what toggle"; then "a more cleaner design for each line
// and have it more subtle"). Pictures and controls are quiet until the pointer is on their row (ui::quietFace).
// kStripW = the room of the picture, kStripGap = from there to the name (the ↺ of a changed row stands in it).
constexpr float kStripW = 36, kStripGap = 16, kRowH = 30;
// The names of a column of sections stand in one column of their own, as wide as the longest of them, and every control
// begins right behind it (Ilja, 24 Dec 2026: the controls at the far right edge were "way too far from the text", "a lot of
// work for your eye to go from left to right the whole time"; Live's and Bitwig's settings are built the same way: a column
// of names, the controls beside it). A name longer than kNameMost goes onto two lines.
constexpr float kNameMost = 176;
struct NameGroup;
class NameLabel : public ui::Label {
 public:
  NameLabel(std::string text, int size, Role role);
  ~NameLabel() override;
  void join(std::shared_ptr<NameGroup> g);  // the rows it stands in a column with
  SkSize measure(float maxW, bool wExact, float maxH, bool hExact) override;
  void themeChanged() override;

 private:
  std::shared_ptr<NameGroup> fGroup;
};
// the name of a row made by addRow (none: a row of another kind)
NameLabel* nameOfRow(ui::View* row);
// the pages inside a tab ("tabs inside tabs"): their names; none = the tab is one page
std::vector<std::string> settingSubPages(const std::string& tab);
// which of them holds this row (0 when the tab is one page)
int settingSubPage(const std::string& tab, const std::string& rowId);
// one section in that shape for rows picked by their ids (Settings > Mixer); addRow makes the view of a row
ui::View* addStripSection(ui::View* to, const std::string& tab, const std::string& title, const std::vector<const char*>& ids, Prefs& p,
                          const std::function<ui::View*(ui::View*, const SettingRow&)>& addRow);
ui::View* addThemeDrop(ui::View* to, Prefs& p);  // the theme as one drop-down that shows the theme in use as a picture of itself

// settings_pics.cpp: the small picture and the short name of a switch ("general.splash"), of one option of a choice
// ("look.density=roomy") or of a button ("project.saveCopy"); a key without a picture has none of the three
bool hasSettingPic(const std::string& key);
std::string settingPicName(const std::string& key);
void drawSettingPic(SkCanvas* c, const ui::Ctx& x, const std::string& key, const SkRect& r, bool lit);
void drawThemePic(SkCanvas* c, const ui::Theme& th, const SkRect& r);  // a theme: a few tracks in its colours
std::string layoutPresetName(const Prefs& p);  // "Classic", or "Your own"

// the preview at the top of a page, if it has one: "look" a small arrangement in the theme's colours
void addLayoutPreview(ui::View* page, Prefs& p);  // settings_layout.cpp: the small window whose blocks can be dragged, and the presets
void addPreview(ui::View* page, const std::string& tab, Prefs& p);
// Settings > Mixer, all of it (settings_mixer.cpp); addRow makes the one-line view of a row of the schema
void addMixerPage(ui::View* page, Prefs& p, const std::function<ui::View*(ui::View*, const SettingRow&)>& addRow);

}  // namespace fn::frame
