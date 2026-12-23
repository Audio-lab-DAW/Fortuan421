// The plug-ins' windows where alengine has none (the Linux build of the core): see plug_ui.h.
#include "plug_ui.h"

#include <chrono>
#include <thread>

namespace al {
int plugUiMain(const std::function<int()>& body) { return body(); }
void plugUiSync(const std::function<void()>& f) { f(); }
bool plugUiWindows() { return false; }
void plugUiAttach() {}
void plugUiPump(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
bool plugUiOpen(const std::string&, const std::string&, std::shared_ptr<PluginInstance>, std::function<void()>, int&, int&, std::string& err, bool) {
    err = "plug-in windows open in the Mac app only";
    return false;
}
bool plugUiClose(const std::string&) { return false; }
void plugUiCloseAll() {}
std::vector<std::string> plugUiOpenKeys() { return {}; }
int plugUiBehind(bool) { return 0; }
void plugUiKeySink(std::function<void(const PlugKey&)>) {}
bool plugUiFrame(const std::string&, const PlugFrame&, int&, int&, std::string& err) { err = "plug-in windows open in the Mac app only"; return false; }
int plugUiApp(bool) { return 0; }
bool plugUiResize(const std::string&, int&, int&, std::string& err) { err = "plug-in windows open in the Mac app only"; return false; }
bool plugUiCanResize(const std::string&) { return false; }
bool plugUiZoom(const std::string&, double, int&, int&, std::string& err) { err = "plug-in windows open in the Mac app only"; return false; }
double plugUiZoomOf(const std::string&) { return 1; }
void plugUiSizeSink(std::function<void(const std::string&, int, int)>) {}
}  // namespace al
