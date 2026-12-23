// Fortuan Native: the drawn parts of the Settings window (task WLP, 22 Dec 2026): tab icons, the cards rows sit in, and
// small previews that show what the rows below them do. Everything is drawn from the theme; nothing here moves by itself.
#pragma once
#include <functional>
#include <memory>
#include <string>

#include "core/ui/widgets.h"
#include "frame/store.h"

namespace fn::frame {

// a 16-point line icon of a Settings tab ("general", "look", ...); an unknown id draws nothing
void drawTabIcon(SkCanvas* c, const std::string& tab, const SkRect& r, SkColor col);
// task VMN: every page has a colour of its own, in the tab list, the page's title and its section marks
SkColor tabColor(const std::string& tab, const ui::Theme& t);
// the page's title: its picture on a tile of its colour, the name, one line about it; `right` = a control at the right end
ui::View* addPageHead(ui::View* page, const std::string& tab, const std::string& title, const std::string& about);
// a section title inside a page, with a mark in the page's colour
void addSectionHead(ui::View* page, const std::string& tab, const std::string& title);
// one line under the page's title
std::string tabAbout(const std::string& tab);

// a group of rows
class Card : public ui::View {
 public:
  Card();
  void paint(SkCanvas* c, const ui::Ctx& x) override;
};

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
// Settings > Mixer, all of it (settings_mixer.cpp); addRow puts one of the schema's rows into a card
void addMixerPage(ui::View* page, Prefs& p, const std::function<void(ui::View*, const char*)>& addRow);

}  // namespace fn::frame
