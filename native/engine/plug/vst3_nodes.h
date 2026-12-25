// VST3 plug-ins in alengine (task NB, N4): see vst3_nodes.cpp and plug_hooks.h. Only with AL_WITH_VST3.
#pragma once
#include <functional>
#include <atomic>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "plug_frame.h"

namespace al {
void vst3Install();                 // fills plugHooks()
void vst3BeginLoad();               // before a project load: marks every cached instance unused
void vst3Ahead(bool on);            // the next song of a set, loaded beside the one that plays (parts/setlist.inc)
bool vst3AheadClash();
void vst3AheadOver(bool take);
int vst3Sweep();                    // after the swap: lets go of instances the new project does not use
std::string vst3TakeLog();          // JSON array: what was loaded, states not taken
std::string vst3StateJson(const std::string& key, bool all = false);   // "states":{key:{state,latency}} (every instance when key is ""; without all, only those that changed)
extern std::atomic<long long> vst3Skipped;
extern std::atomic<int> vst3Busy;
extern std::atomic<bool> vst3Off;   // task NUI13: safe mode: no plug-in loads (projects name them as left out)
std::string vst3ListJson();         // JSON array of the loaded instances
struct PlugScan {
    std::vector<std::string> folders;            // instead of the usual ones (tests)
    std::vector<std::string> more;               // besides the usual ones, for every format
    std::set<std::string> formats;               // "vst3", "clap", "au"; none = all
    std::map<std::string, std::string> known;    // path -> stamp: a file that has not changed since is not looked at again
    int timeoutS = 30;
    std::function<void(int done, int all, const std::string& name)> onStep;   // from the scan's threads, one at a time
};
std::string vst3ScanJson(const std::string& selfExe, const PlugScan& what);
// 0.9 (VST3 part 3): the plug-in's window ("open", "close", "list"; onClosed when the user closes it) and latency changes
// task NB N1 part 2: also "frame" (ex.fr: where the in-app panel goes, shown or not), "app" (ex.shown) and "open" with ex.inApp
std::string vst3EditorJson(const std::string& key, const std::string& action, std::function<void(const std::string&)> onClosed,
                           const PlugEditorArgs& ex = PlugEditorArgs());
void vst3CloseAllWindows();
std::string vst3TakeLatencyJson();
// task NB RL1: set a plug-in up again (device thread off the graph); plug-ins that asked to be reloaded; how many are loaded
std::string vst3Renew(const std::string& key);
std::vector<std::string> vst3TakeReload();
int vst3Count();
bool vst3ScannerChild(int argc, char** argv, int& code);
// task VRC (alengine 1.55): parameters and presets on the device panel; plug-in events ({"ev":"plug",...}) go to f
void vst3SetEventOut(std::function<void(const std::string&)> f);
std::string vst3ParamsJson(const std::string& key);
std::string vst3LoadJson(const std::string& key, const std::string& state);
std::string vst3SetJson(const std::string& key, bool hasId, double id, double v, const std::string& list);
std::string vst3ValsJson(const std::string& key);
std::string vst3PresetJson(const std::string& key, int index, const std::string& ref = "");
// task ARA (docs/ara-plan.md): {"cmd":"ara"} (save, load, select, notes) and the ARA plug-ins' reports a few times a second
std::string vst3AraJson(const std::string& action, const std::string& key, const std::string& arg, const std::string& clip);
std::vector<std::string> vst3AraPump(bool timer);
void vst3AraShutdown();   // task ARA: the engine ends; ARA plug-ins are let go and ARA is closed in them
}  // namespace al
