// Fortuan Native: Settings > Plug-ins (Ilja, 22 Dec 2026: "a whole intuitive VST scanning thing in the settings").
// What was found of each format (a click switches a format off and on), how far a running look is, the folders, and what did not
// load and why. The look itself is PluginHost's (plugins.h). The page is drawn again only when something was found or changed.
#pragma once
#include <functional>

#include "core/ui/view.h"
#include "frame/store.h"

namespace fn::plug {
// addRow puts one of the schema's rows into a card
void addPluginsPage(ui::View* page, frame::Prefs& p, const std::function<void(ui::View*, const char*)>& addRow);
}
