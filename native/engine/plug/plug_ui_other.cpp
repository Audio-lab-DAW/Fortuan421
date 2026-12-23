// The plug-ins' windows where alengine has none (the Linux build of the core): see plug_ui.h.
#include "plug_ui.h"
#include "plug_snap.h"

#include <chrono>
#include <mutex>
#include <thread>

namespace al {
int plugUiMain(const std::function<int()>& body) { return body(); }
// no window loop: what was posted waits for the next call that would be on the main thread
static std::mutex gLaterM;
static std::vector<std::function<void()>> gLater;
static void runLater() {
    std::vector<std::function<void()>> l;
    { std::lock_guard<std::mutex> g(gLaterM); l.swap(gLater); }
    for (auto& f : l) f();
}
void plugUiPost(std::function<void()> f) { std::lock_guard<std::mutex> g(gLaterM); gLater.push_back(std::move(f)); }
void plugUiSync(const std::function<void()>& f) { runLater(); f(); }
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
bool plugUiHasRoom(const std::string&) { return false; }
bool plugUiZoom(const std::string&, double, int&, int&, std::string& err) { err = "plug-in windows open in the Mac app only"; return false; }
double plugUiZoomOf(const std::string&) { return 1; }
bool plugUiSnapSpot(const std::string&, PlugSnapSpot&, std::string& err) { err = "plug-in windows open in the Mac app only"; return false; }
bool plugUiSnap(const std::string&, const std::string&, std::string& err) { err = "plug-in windows open in the Mac app only"; return false; }
void plugUiSizeSink(std::function<void(const std::string&, int, int)>) {}
}  // namespace al
