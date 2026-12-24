// Fortuan Native: updates inside the app (task IAU, 22 Dec 2026). Connects frame/updater.h (what the window shows and
// checks) with the network and the worker threads (ai/net.h) and with the file work (frame/update_install.h).
// Only the real app does this: Host::appPath() is empty in tests, self-tests and the browser.
#include <atomic>
#include <filesystem>
#include <memory>

#include "fn_version.h"
#include "ai/ai.h"
#include "bench/b1.h"
#include "core/app_core.h"
#include "files/files.h"
#include "frame/update_install.h"
#include "places/scan.h"

namespace fn {
namespace fs = std::filesystem;

void AppCore::wireUpdates() {
  auto& u = fFrame->updater;
  u.setBuild(std::atoi(FN_BUILD_NUMBER));
  fFrame->updateBusy = [this] { return fArr->playing() || fFiles2->recording() || fB1->running(); };
  const std::string app = fHost.appPath();
  if (app.empty() || !fAi || !fAi->http) return;
  const std::string dir = fHost.settingsDir() + "/updates", resultFile = dir + "/result.json";

  // how the last one went, then its leftovers go
  const auto last = frame::takeUpdateResult(resultFile);
  if (last.found && last.ok) fFrame->notices.post("Updated to Fortuan " + last.label, 1, frame::Notices::Loud);
  else if (last.found) fFrame->notices.post("The update to " + last.label + " did not work. " + last.error + " Your Fortuan was not changed.", 3, frame::Notices::Loud);
  // and only one Fortuan stays: older copies in the Applications folders go to the Trash
  fAi->work([this, dir, app](ai::Jobs::Cancel) -> std::function<void()> {
    std::error_code ec;
    fs::remove_all(fs::u8path(dir), ec);
    frame::removeSwapLeftovers(app);
    if (std::atoi(FN_BUILD_NUMBER) <= 0) return {};  // a copy built by hand tidies nothing
    const std::string home = places::homeFolder();
    std::vector<std::string> dirs = {"/Applications"};
    if (!home.empty()) dirs.push_back(home + "/Applications");
    auto old = frame::olderCopies(app, dirs, FN_DAW_VERSION, std::atoi(FN_BUILD_NUMBER));
    if (old.empty()) return {};
    return [this, old] { trashOlderCopies(old); };
  });

  frame::UpdateIO io;
  io.fetch = [this](const std::string& url, std::function<void(bool, std::string)> done) {
    fAi->work([http = fAi->http.get(), url, done](ai::Jobs::Cancel) -> std::function<void()> {
      ai::HttpRequest r;
      r.url = url;
      r.timeoutS = 15;
      r.headers = {{"Cache-Control", "no-cache"}};
      auto res = std::make_shared<ai::HttpResponse>(http->send(r));
      return [res, done] { done(res->status / 100 == 2, res->body); };
    });
  };
  io.download = [this](const std::string& url, const std::string& dest, std::function<void(double)> progress, frame::UpdateIO::Done done) {
    const double size = fFrame->updater.manifest().size;
    fAi->work([this, http = fAi->http.get(), url, dest, progress, done, size](ai::Jobs::Cancel) -> std::function<void()> {
      int shown = 0;
      auto res = std::make_shared<ai::HttpResponse>(http->download(url, dest, [&](int64_t got, int64_t) {
        const int pct = size > 0 ? (int)(100.0 * got / size) : 0;
        if (pct <= shown) return;  // at most a hundred of these reach the screen
        shown = pct;
        fAi->jobs.post([progress, pct] { progress(pct / 100.0); });
      }));
      return [res, done] {
        const bool ok = res->status / 100 == 2;
        done(ok, ok ? "" : res->status ? "the server answered " + std::to_string(res->status) + "." : res->err);
      };
    });
  };
  io.background = [this](std::function<std::function<void()>()> work) { fAi->work([work](ai::Jobs::Cancel) { return work(); }); };
  io.prepare = [dir](const std::string& zip, const frame::Manifest& m, std::string* payload, std::string* err) {
    const std::string to = dir + "/unpacked";
    if (!frame::unpackUpdate(zip, to, err)) return false;
    *payload = frame::findPayload(to);
    if (payload->empty()) { *err = "The download does not hold Fortuan."; return false; }
    return frame::probeUpdate(*payload, m.version, m.build, err);
  };
  io.appSize = [app] {
    double b = 0;
    const auto name = fs::u8path(app).filename();
    if (name.extension() != ".app" && name != "Fortuan Native") return b;  // Windows: a folder with other files in it
    std::error_code ec, e2;
    for (fs::recursive_directory_iterator it(fs::u8path(app), ec), end; !ec && it != end; it.increment(ec))
      if (it->is_regular_file(e2) && !it->is_symlink(e2)) b += (double)it->file_size(e2);
    return b;
  };
  io.whyNot = [app] { return frame::whyNotReplaceable(app); };
  io.notNow = [this]() -> std::string {
    if (fFiles2->recording()) return "Stop the recording first.";
    if (fB1->running()) return "Wait until the benchmark is done.";
    return "";
  };
  io.beforeInstall = [this] {
    const std::string s = fFrame->snapshotProject ? fFrame->snapshotProject() : "";
    if (!s.empty()) fFrame->timeMachine.add("Before update", s, (double)std::time(nullptr));
  };
  io.quit = [this] { fFrame->cmds.run("app.quit"); };  // the normal way out, with the unsaved song looked after
  io.install = [app, resultFile](const std::string& payload, const std::string& label) { frame::startFinish(payload, app, resultFile, label); };
  u.setIO(std::move(io));
}

void AppCore::trashOlderCopies(const std::vector<frame::AppCopy>& old) {
  std::string gone, stayed;
  for (auto& c : old) {
    if (fHost.appRunning(c.path)) continue;  // it is open: the next start looks again
    const auto stem = fs::u8path(c.path).stem().u8string();
    const std::string name = std::string(stem.begin(), stem.end()) + (c.version.empty() ? "" : " " + c.version);
    std::string& s = fHost.moveToTrash(c.path) ? gone : stayed;
    s += (s.empty() ? "" : ", ") + name;
  }
  if (!gone.empty()) fFrame->notices.post("Older Fortuan moved to the Trash: " + gone, 0, frame::Notices::Loud);
  auto& p = fFrame->prefs;
  if (!stayed.empty() && p.text("updates.olderStayed") != stayed) {  // said once
    p.set("updates.olderStayed", frame::Json(stayed));
    fFrame->notices.post("There is an older Fortuan in Applications that could not be moved: " + stayed + ". Drag it to the Trash in the Finder.", 2, frame::Notices::Loud);
  }
}

}  // namespace fn
