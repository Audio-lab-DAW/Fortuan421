// Fortuan Native: the Workshop's settings side, as in the web app: every setting by its id (also the ones without a
// normal control), what is changed (each with its own way back, a reset of everything that can be undone), and the
// settings backups. Commands: view.workshop, view.whatIsChanged, settings.backups, settings.backupNow, customise.save,
// customise.open, help.resetAll.
#pragma once
#include <string>

#include "platform/platform.h"

namespace fn {
namespace ui { class Window; }
namespace frame {

class AppFrame;
enum class ToolsTab { All, Changed, Backups, Controls };
void addSettingsTools(AppFrame& f, Host& host, ui::Window& w);  // the commands
void openSettingsTools(AppFrame& f, Host& host, ui::Window& w, ToolsTab tab, const std::string& search = "");

}  // namespace frame
}  // namespace fn
