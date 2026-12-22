// Fortuan Native (task W1-C): the arrangement's newer commands (sections, markers, scenes as a song, bars).
#pragma once
namespace fn {
class AppCore;
namespace cmds {
void installArrangeCommands(AppCore& app);  // before rest::install, after installMoreCommands
}
}  // namespace fn
