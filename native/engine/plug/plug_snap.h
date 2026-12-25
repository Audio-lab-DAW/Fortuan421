// A small picture of a plug-in's own window, for the Browser (native/app/plugins/pics.h).
//  - plugUiSnap: of a window that is open in the app (editor action "snap").
//  - plugShot...: a plug-in is loaded in a process of its own, its window opened out of sight, pictured and thrown away.
//    One that crashes, hangs or asks something takes only that process with it. The user starts this (Settings > Plug-ins).
// The picture is a plain file: "FNPX", width and height (uint32, this machine's order), then RGBA rows; at most 640 wide.
#pragma once
#include <functional>
#include <string>
#include <vector>

namespace al {
inline constexpr const char* kPlugCovered = "something lies over this plug-in's window";   // plugUiSnap: worth another try later
bool plugUiSnap(const std::string& key, const std::string& file, std::string& err);   // main thread; the window must be open and whole
// The Mac can also ask the window server for one of the app's own windows, as it is on the screen: this sees what OpenGL and
// Metal drew, which a view that draws itself once more leaves out. window 0 = not here (Windows, macOS before 14.4).
struct PlugSnapSpot { unsigned long window = 0; double x = 0, y = 0, w = 0, h = 0; };   // the plug-in's part of its window: points, y down
bool plugUiSnapSpot(const std::string& key, PlugSnapSpot& s, std::string& err);         // main thread
bool plugSnapWindow(const PlugSnapSpot& s, const std::string& file, std::string& err);  // waits up to a second, so not the app's main thread
// both ways, the second when the first gives nothing; onMain runs what it is given on the main thread and waits for it
bool plugSnapOpen(const std::string& key, const std::string& file, std::string& err, const std::function<void(const std::function<void()>&)>& onMain);
bool plugSnapWrite(const std::string& file, int w, int h, const std::vector<unsigned char>& rgba);

// first thing in main(): "--al-shot-one <path> <uid> <file> <seconds>"
bool plugShotChild(int argc, char** argv, int& code);
bool plugShot(const std::string& selfExe, const std::string& path, const std::string& uid, const std::string& file, int seconds,
              const std::function<bool()>& stopped);   // waits; any thread. stopped() is asked all the time: true ends the process

// The names of a plug-in's own presets, read in such a process too: "--al-presets-one <path> <uid> <file> <seconds>". The file:
// a line for each, its name for songs (plugin_api.h presetRefs), a tab, the name as the plug-in writes it. Preset files are not
// in it: the app finds those by itself (native/app/plugins/preset_files.h). No window of the plug-in is opened.
bool plugPresetsChild(int argc, char** argv, int& code);
bool plugPresets(const std::string& selfExe, const std::string& path, const std::string& uid, const std::string& file, int seconds,
                 const std::function<bool()>& stopped);

// the platform's part
bool plugSnapView(void* view, int w, int h, const std::string& file, std::string& err);   // NSView* of w x h points, or HWND
void plugShotStart();                 // the child gets a window loop, no Dock icon, and none of its windows is seen
void plugShotRun(double seconds);     // runs it for a while
}  // namespace al
