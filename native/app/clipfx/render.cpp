// Fortuan Native (task NGP clipfx): see render.h.
#include "clipfx/render.h"

#include <chrono>
#include <cstdio>
#include <filesystem>

#include "clipfx/pipeline.h"

namespace fn::clipfx {

RenderCache::RenderCache(ClipModel& m, std::string dir) : fM(m), fDir(std::move(dir)) {
  std::error_code ec;
  std::filesystem::create_directories(fDir, ec);
}

RenderCache::~RenderCache() {
  { std::lock_guard<std::mutex> g(fMx); fQuit = true; }
  fCv.notify_all();
  if (fT.joinable()) fT.join();
}

const RenderCache::State* RenderCache::state(const std::string& id) const {
  auto it = fS.find(id);
  return it == fS.end() ? nullptr : &it->second;
}

void RenderCache::forget() {
  std::lock_guard<std::mutex> g(fMx);
  fQ.clear();
  fS.clear();
  fPendingJob.clear();
}

void RenderCache::changed(double now) {
  bool reload = false;
  std::map<std::string, bool> seen;
  for (const std::string& id : fM.audioClips()) {
    seen[id] = true;
    ClipJob j = parseClip(fM.clip(id), fM.bpm());
    State& s = fS[id];
    if (!needsRender(j)) {
      s.key.clear();
      s.due = -1;
      fPendingJob.erase(id);
      if (!s.playing.empty()) { s.playing.clear(); s.file.clear(); fM.setPlayAs(id, ""); reload = true; }
      continue;
    }
    std::string k = renderKey(j);
    if (k == s.key) continue;  // already playing or asked for
    s.key = k;
    std::string f = fileFor(k);
    std::error_code ec;
    if (std::filesystem::exists(f, ec)) {  // rendered before (undo, redo, a copy of the clip)
      ++hits;
      s.playing = k; s.file = f; s.due = -1;
      fPendingJob.erase(id);
      fM.setPlayAs(id, f);
      reload = true;
      continue;
    }
    s.due = now + debounce;  // the old render keeps playing meanwhile
    fPendingJob[id] = std::move(j);
  }
  for (auto it = fS.begin(); it != fS.end();) {  // clips that are gone
    if (!seen.count(it->first)) { fPendingJob.erase(it->first); it = fS.erase(it); }
    else ++it;
  }
  if (reload) fM.played();
}

double RenderCache::nextDue() const {
  double d = -1;
  for (auto& [id, s] : fS) if (s.due >= 0 && (d < 0 || s.due < d)) d = s.due;
  return d;
}

bool RenderCache::poll(double now) {
  // start what is due
  for (auto& [id, s] : fS) {
    if (s.due < 0 || s.due > now || s.busy) continue;
    auto pj = fPendingJob.find(id);
    if (pj == fPendingJob.end()) { s.due = -1; continue; }
    Job j{id, s.key, fileFor(s.key), pj->second, fM.sourcePath(pj->second.buf)};
    fPendingJob.erase(pj);
    s.due = -1;
    s.busy = true;
#ifdef __EMSCRIPTEN__
    {  // the browser build has no threads: render right here (the preview only)
      bool ok = false;
      if (auto src = loadSource(j.srcPath)) ok = writeWav(j.file, renderClip(j.job, *src));
      fDone.push_back({j.clipId, j.key, j.file, ok, 0});
    }
#else
    {
      std::lock_guard<std::mutex> g(fMx);
      fQ.push_back(std::move(j));
      ++fRunning;
      if (!fT.joinable()) fT = std::thread([this] { worker(); });
    }
    fCv.notify_one();
#endif
  }
  // take what finished
  std::deque<Done> done;
  int running;
  { std::lock_guard<std::mutex> g(fMx); done.swap(fDone); running = fRunning; }
  bool reload = false;
  for (Done& d : done) {
    auto it = fS.find(d.clipId);
    if (it == fS.end()) continue;
    State& s = it->second;
    s.busy = false;
    if (!d.ok) { fM.notify("A clip render failed: its recording could not be read", 2); continue; }
    ++renders;
    lastMs = d.ms;
    if (s.key != d.key) continue;  // changed again meanwhile: the newer render follows
    s.playing = d.key;
    s.file = d.file;
    fM.setPlayAs(d.clipId, d.file);
    reload = true;
  }
  // a clip that changed while it rendered: render again once that one is in
  for (auto& [id, s] : fS)
    if (!s.busy && s.due < 0 && fPendingJob.count(id)) s.due = now;
  if (reload) fM.played();
  return running > 0 || nextDue() >= 0;
}

void RenderCache::worker() {
  for (;;) {
    Job j;
    {
      std::unique_lock<std::mutex> g(fMx);
      fCv.wait(g, [this] { return fQuit || !fQ.empty(); });
      if (fQuit) return;
      j = std::move(fQ.front());
      fQ.pop_front();
    }
    auto t0 = std::chrono::steady_clock::now();
    bool ok = false;
    if (auto src = loadSource(j.srcPath)) {
      Buf out = renderClip(j.job, *src);
      ok = writeWav(j.file, out);
    }
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::lock_guard<std::mutex> g(fMx);
    fDone.push_back({j.clipId, j.key, j.file, ok, ms});
    --fRunning;
  }
}

void RenderCache::waitIdle(double now) {
  for (int i = 0; i < 20000; ++i) {
    if (!poll(now + 1e6)) return;
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
}

}  // namespace fn::clipfx
