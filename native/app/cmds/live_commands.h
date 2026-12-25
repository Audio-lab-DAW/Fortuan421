// Fortuan Native: Live's commands (song/live_play.h). Keys, menus, the Push and the tests all go through these.
#pragma once

namespace fn {
class AppCore;
namespace cmds {
void installLiveCommands(AppCore& app);  // nothing while fn::partsLive is false
}
}  // namespace fn
