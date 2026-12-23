// A small picture of a plug-in's own window, for the Browser (native/app/plugins/pics.h).
//  - plugUiSnap: of a window that is open in the app (editor action "snap").
//  - plugShot...: a plug-in is loaded in a process of its own, its window opened off the screen, pictured and thrown away.
//    One that crashes, hangs or asks something takes only that process with it. The user starts this (Settings > Plug-ins).
// The picture is a plain file: "FNPX", width and height (uint32, this machine's order), then RGBA rows; at most 640 wide.
#pragma once
#include <string>
#include <vector>

namespace al {
inline constexpr const char* kPlugCovered = "something lies over this plug-in's window";   // plugUiSnap: worth another try later
bool plugUiSnap(const std::string& key, const std::string& file, std::string& err);   // main thread; the window must be open and whole
bool plugSnapWrite(const std::string& file, int w, int h, const std::vector<unsigned char>& rgba);

// first thing in main(): "--al-shot-one <path> <uid> <file> <seconds>"
bool plugShotChild(int argc, char** argv, int& code);
bool plugShot(const std::string& selfExe, const std::string& path, const std::string& uid, const std::string& file, int seconds);   // waits; any thread

// the platform's part
bool plugSnapView(void* view, int w, int h, const std::string& file, std::string& err);   // NSView* of w x h points, or HWND
void plugShotStart();                 // the child gets a window loop, no Dock icon
void plugShotRun(double seconds);     // runs it for a while
}  // namespace al
