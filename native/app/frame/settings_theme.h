// Fortuan Native: Settings > Look > Theme (docs/native-ui/themes.md): the saved themes, the five sliders that change the
// whole app while they are dragged, the theme code, and the switches laid over a theme. Also the person's own saved themes.
#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "core/ui/theme_maker.h"
#include "frame/settings.h"
#include "frame/store.h"

namespace fn::frame {

// ---- the person's own themes (pref look.ownThemes: a list of {name, code})
struct OwnTheme { std::string name, code; };
std::vector<OwnTheme> ownThemes(const Prefs& p);
void saveOwnTheme(Prefs& p, const std::string& name, const ui::ThemeCode& code);  // the same name: its code is replaced
void removeOwnTheme(Prefs& p, const std::string& name);
// "Dark", "Blue evening", or "Your own" for a code nobody named
std::string themeName(const Prefs& p, const std::string& idOrCode);
// "id|name" of every saved theme, the own ones too: what the day and night lists offer
std::vector<std::string> themeChoices(const Prefs& p);

// A code for the theme that a picture suggests: how light it is, how warm its greys are, its strongest colour. Encoded
// bytes (PNG, JPEG, WebP); false = no picture.
bool themeFromPicture(const std::string& bytes, ui::ThemeCode& out);

// The page is open and this window point is on it (a picture dropped there becomes a theme).
bool onThemePage(SkPoint at);
void addGlassSection(ui::View* page, Prefs& p);  // the foot of the Theme page: which windows are glass (settings_glass.cpp)
// the page; addRow makes the one-line view of a row of the schema
void addThemePage(ui::View* page, Prefs& p, const std::function<ui::View*(ui::View*, const SettingRow&)>& addRow);

}  // namespace fn::frame
