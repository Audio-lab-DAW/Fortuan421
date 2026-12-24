// Fortuan Native: Settings > Arrange > Playhead (Ilja, 23 Dec 2026: "as visual as possible with a mini playhead that shows
// animations and stuff that you are changing"). A small arrangement with a playhead that does what the row under the pointer
// says, drawn with the app's own playhead parts (arrange/playhead.h); the markers and the colours are pictures to click,
// every switch is one line in a strip. The settings are the schema's (arrange.ph…), as everywhere.
#pragma once
#include <functional>
#include <string>

#include "arrange/playhead.h"
#include "frame/settings.h"

namespace fn::frame {

// the playhead's look as the settings have it
ui::ph::Look playheadLook(const Prefs& p);
SkColor playheadColor(const std::string& name);  // "white", "green", … ; an unknown name = white
// the page; addRow makes the one-line view of a row of the schema
void addPlayheadPage(ui::View* page, Prefs& p, const std::function<ui::View*(ui::View*, const SettingRow&)>& addRow);
// Settings, open on that page
ui::View* openPlayheadSettings(ui::Window& w, Prefs& p, std::function<void(const std::string&)> run = {});
// the row the pointer is on in the Settings window (null = none), and the option of a choice that stands side by side:
// a page that shows what a row does listens here
std::function<void(const SettingRow*, const std::string& option)>& settingPointWatch();

}  // namespace fn::frame
