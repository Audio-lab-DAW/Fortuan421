#include "frame/store.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fn::frame {
namespace fs = std::filesystem;

bool readFile(const std::string& path, std::string* out) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  std::ostringstream ss;
  ss << f.rdbuf();
  *out = ss.str();
  return true;
}

bool writeFileAtomic(const std::string& path, const std::string& data) {
  std::error_code ec;
  fs::create_directories(fs::path(path).parent_path(), ec);
  std::string tmp = path + ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f << data;
    f.flush();
    if (!f) return false;
  }
  fs::rename(tmp, path, ec);
  return !ec;
}

// ---- Prefs

Prefs::Prefs(std::string dir) : fDir(std::move(dir)) {}

Json Prefs::get(const std::string& id) const {
  auto v = fVals.find(id);
  if (v != fVals.end()) return v->second;
  auto d = fDefs.find(id);
  return d != fDefs.end() ? d->second : Json();
}

static bool same(const Json& a, const Json& b) { return a.dump() == b.dump(); }

void Prefs::set(const std::string& id, Json v) {
  auto d = fDefs.find(id);
  bool isDef = same(d != fDefs.end() ? d->second : Json(), v);  // an id nobody defined counts as empty
  auto it = fVals.find(id);
  if (isDef) {
    if (it == fVals.end()) return;
    fVals.erase(it);
  } else {
    if (it != fVals.end() && same(it->second, v)) return;
    fVals[id] = std::move(v);
  }
  fDirty = true;
  for (auto& o : std::vector<std::pair<int, std::function<void(const std::string&)>>>(fObs)) o.second(id);
}

void Prefs::reset(const std::string& id) {
  auto d = fDefs.find(id);
  set(id, d != fDefs.end() ? d->second : Json());
}

std::vector<std::string> Prefs::changedIds() const {
  std::vector<std::string> r;
  for (auto& kv : fVals) r.push_back(kv.first);
  return r;
}

std::vector<std::string> Prefs::definedIds() const {
  std::vector<std::string> r;
  for (auto& kv : fDefs) r.push_back(kv.first);
  return r;
}

int Prefs::observe(std::function<void(const std::string&)> f) {
  fObs.emplace_back(fNext, std::move(f));
  return fNext++;
}

void Prefs::unobserve(int token) {
  fObs.erase(std::remove_if(fObs.begin(), fObs.end(), [&](auto& o) { return o.first == token; }), fObs.end());
}

bool Prefs::save() {
  if (!fDirty) return true;
  Json j = Json::object();
  j.set("version", 1);
  Json v = Json::object();
  for (auto& kv : fVals) v.set(kv.first, kv.second);
  j.set("values", std::move(v));
  if (!writeFileAtomic(fDir + "/settings.json", j.dump(true))) return false;
  fDirty = false;
  return true;
}

bool Prefs::load() {
  std::string t;
  fVals.clear();
  if (!readFile(fDir + "/settings.json", &t)) return false;
  bool ok = false;
  Json j = Json::parse(t, &ok);
  if (!ok || j.type != Json::Obj) {
    std::error_code ec;
    fs::rename(fDir + "/settings.json", fDir + "/settings.json.bad", ec);
    return false;
  }
  if (const Json* v = j.find("values"))
    for (auto& kv : v->o) {
      auto d = fDefs.find(kv.first);
      if (d != fDefs.end() && d->second.type != kv.second.type) continue;  // a value of the wrong kind is ignored
      if (d != fDefs.end() && same(d->second, kv.second)) continue;  // it became the default since: no change any more
      fVals[kv.first] = kv.second;
    }
  fDirty = false;
  return true;
}

// ---- Session

void Session::addRecent(const std::string& path) {
  removeRecent(path);
  recent.insert(recent.begin(), path);
  if (recent.size() > 12) recent.resize(12);
}

void Session::removeRecent(const std::string& path) {
  recent.erase(std::remove(recent.begin(), recent.end(), path), recent.end());
}

Json Session::toJson() const {
  Json j = Json::object();
  j.set("project", project);
  Json r = Json::array();
  for (auto& p : recent) r.push(p);
  j.set("recent", std::move(r));
  j.set("view", view);
  j.set("scroll", scroll);
  j.set("zoom", zoom);
  j.set("playhead", playhead);
  j.set("extra", extra);
  return j;
}

Session Session::fromJson(const Json& j) {
  Session s;
  s.project = j.get("project");
  if (const Json* r = j.find("recent"))
    for (auto& p : r->a) if (p.type == Json::Str) s.recent.push_back(p.s);
  s.view = j.get("view");
  s.scroll = j.getNum("scroll");
  s.zoom = j.getNum("zoom");
  s.playhead = j.getNum("playhead");
  if (const Json* e = j.find("extra")) if (e->type == Json::Obj) s.extra = *e;
  return s;
}

bool saveSession(const std::string& dir, const Session& s) { return writeFileAtomic(dir + "/session.json", s.toJson().dump(true)); }

Session loadSession(const std::string& dir, bool* found) {
  std::string t;
  bool ok = false;
  if (readFile(dir + "/session.json", &t)) {
    Json j = Json::parse(t, &ok);
    if (ok && j.type == Json::Obj) {
      if (found) *found = true;
      return Session::fromJson(j);
    }
  }
  if (found) *found = false;
  return {};
}

// ---- CrashGuard

bool CrashGuard::start() {
  std::error_code ec;
  fs::create_directories(fDir, ec);
  std::string lock = fDir + "/running.lock", cnt = fDir + "/crash-count.txt", t;
  bool crashed = fs::exists(lock, ec);
  fCrashes = 0;
  if (readFile(cnt, &t)) fCrashes = std::atoi(t.c_str());
  fCrashes = crashed ? fCrashes + 1 : 0;
  writeFileAtomic(cnt, std::to_string(fCrashes));
  if (crashed) note("previous run did not end cleanly (" + std::to_string(fCrashes) + " in a row)");
  writeFileAtomic(lock, "running");
  return crashed;
}

void CrashGuard::finish() {
  std::error_code ec;
  fs::remove(fDir + "/running.lock", ec);
  writeFileAtomic(fDir + "/crash-count.txt", "0");
}

void CrashGuard::note(const std::string& line) {
  std::string t;
  readFile(fDir + "/crash-notes.txt", &t);
  t += line + "\n";
  std::vector<std::string> lines;
  std::istringstream is(t);
  for (std::string l; std::getline(is, l);) lines.push_back(l);
  if (lines.size() > 200) lines.erase(lines.begin(), lines.end() - 200);
  t.clear();
  for (auto& l : lines) t += l + "\n";
  writeFileAtomic(fDir + "/crash-notes.txt", t);
}

std::string CrashGuard::notes() const {
  std::string t;
  readFile(fDir + "/crash-notes.txt", &t);
  return t;
}

}  // namespace fn::frame
