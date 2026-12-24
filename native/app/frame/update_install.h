// Fortuan Native: putting a downloaded update in place (task IAU, 22 Dec 2026). Everything between "the zip is checked" and
// "the new app is open", the same code on Mac and Windows:
//   1. in the running app, on a worker: unpackUpdate -> findPayload -> probeUpdate (the new program is started once and must
//      say the version the manifest names: a package that does not run here never replaces a working app);
//   2. when the user has clicked and the app closes: startFinish starts the NEW program from the unpacked folder with
//      --update-finish; it waits until the old one is gone, swaps the files and opens the app;
//   3. swapFiles copies beside the old files first and then only renames, so a failure leaves the old app as it was.
// The outcome goes into a small result file that the app reads and shows at its next start.
#pragma once
#include <string>
#include <vector>

namespace fn::frame {

// Can the app at `app` (Mac: the .app, Windows: the folder of the exe) be replaced? "" = yes, else why not, in plain words.
std::string whyNotReplaceable(const std::string& app);

bool unpackUpdate(const std::string& zip, const std::string& dir, std::string* err);
// the .app / the program's folder inside an unpacked package ("" = none), and the program inside that
std::string findPayload(const std::string& dir);
std::string programIn(const std::string& payload);
bool probeUpdate(const std::string& payload, const std::string& version, int build, std::string* err);

struct SwapPair { std::string from, to; };
// what replaces what: the whole .app on the Mac; on Windows only the entries the package holds, so files the user keeps in
// the same folder stay
std::vector<SwapPair> swapList(const std::string& payload, const std::string& app);
bool swapFiles(const std::vector<SwapPair>& list, std::string* err, double retrySeconds = 10);

bool startFinish(const std::string& payload, const std::string& app, const std::string& resultFile, const std::string& label);

struct UpdateResult { bool found = false, ok = false; std::string label, error; };
UpdateResult takeUpdateResult(const std::string& resultFile);  // reads it and deletes it

// One Fortuan (Ilja, 24 Dec 2026): other copies of the app in the Applications folders, no newer than the one that runs. Native
// copies only when that one stands in one of `dirs` itself. Known by their bundle id, never by their name; the live preview is not one.
struct AppCopy { std::string path, version; };
std::vector<AppCopy> olderCopies(const std::string& app, const std::vector<std::string>& dirs, const std::string& version, int build);
// what an interrupted swap left beside the app's files; `app` as in whyNotReplaceable
void removeSwapLeftovers(const std::string& app);

// First thing in main(): true = this process was started for an update step; return `code`. argv is UTF-8.
bool updateChild(int argc, const char* const* argv, int& code);

}  // namespace fn::frame
