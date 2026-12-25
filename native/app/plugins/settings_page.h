// Fortuan Native: Settings > Plug-ins (Ilja, 22 Dec 2026: "a whole intuitive VST scanning thing in the settings").
// What was found of each format (a click switches a format off and on), how far a running look is, the folders, and what did not
// load and why. The look itself is PluginHost's (plugins.h). The page is drawn again only when something was found or changed.
#pragma once
#include <functional>

#include "core/ui/view.h"
#include "frame/settings.h"

namespace fn::plug {
// addRow makes the one-line view of a row of the schema
void addPluginsPage(ui::View* page, frame::Prefs& p, const std::function<ui::View*(ui::View*, const frame::SettingRow&)>& addRow);
}
