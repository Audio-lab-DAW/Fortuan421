// Fortuan Native (task NGP clipfx): wires the clip devices into the app (one call from AppCore): the commands in the frame
// registry (group "Clip"), the clip right-click entries, the gain line drawn on clips, renders after every song change
// (on the window's frame clock, no timer of its own), and the rendered audio into the engine's scene (Song::playAs).
#pragma once
#include <memory>
#include <string>

namespace fn::frame { class Registry; }
namespace fn::ui { class ArrangeScreen; class Window; }

namespace fn::clipfx {
class ClipFx;
// cacheDir "" = <temp>/fortuan-clipfx. The controller lives as long as the window's view tree.
std::shared_ptr<ClipFx> install(frame::Registry& cmds, ui::Window& w, ui::ArrangeScreen& arr, std::string cacheDir = "");
}  // namespace fn::clipfx
