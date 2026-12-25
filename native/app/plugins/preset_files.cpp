// Fortuan Native: finds the presets of plug-ins (preset_files.h).
#include "plugins/preset_files.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <thread>
#include <unordered_map>

#include "plugins/pics.h"
#include "plugins/plugins.h"

#ifdef __APPLE__
#include <pthread.h>
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace fn::plug {
namespace fs = std::filesystem;
using dev::RawPreset;

namespace {
constexpr int kReadSeconds = 25;
constexpr size_t kMaxFiles = 200000;  // a folder that leads somewhere else entirely ends here
constexpr const char* kNames = "1";   // the version of the kept lists: another number = everything is read once more

fs::path u8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string str(const fs::path& p) { const auto u = p.u8string(); return std::string(u.begin(), u.end()); }
std::string lower(std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
std::string env(const char* k) { const char* v = std::getenv(k); return v ? v : ""; }
std::string line(std::string s) { for (char& c : s) if ((unsigned char)c < 32) c = ' '; return s; }

uint32_t le32(const char* p) { uint32_t v = 0; for (int i = 3; i >= 0; --i) v = v << 8 | (unsigned char)p[i]; return v; }
uint64_t le64(const char* p) { return (uint64_t)le32(p + 4) << 32 | le32(p); }

// value="..." of <Attribute id="MusicalCategory" ...>
std::string attribute(const std::string& xml, const char* id) {
  size_t at = xml.find(std::string("\"") + id + "\"");
  if (at == std::string::npos) return "";
  const size_t end = xml.find('>', at);
  at = xml.find("value=\"", at);
  if (at == std::string::npos || at > end) return "";
  at += 7;
  const size_t q = xml.find('"', at);
  std::string v = q == std::string::npos ? "" : xml.substr(at, q - at);
  std::replace(v.begin(), v.end(), '|', ' ');
  return line(v.substr(0, 60));
}
}  // namespace

std::vector<std::string> presetFolders() {
  std::vector<std::string> v;
  auto put = [&](const std::string& base, const char* rest) { if (!base.empty()) v.push_back(base + rest); };
#if defined(__APPLE__)
  put(env("HOME"), "/Library/Audio/Presets");
  v.push_back("/Library/Audio/Presets");
#elif defined(_WIN32)
  put(env("USERPROFILE"), "\\Documents\\VST3 Presets");
  put(env("APPDATA"), "\\VST3 Presets");
  put(env("ProgramData"), "\\VST3 Presets");
#else
  put(env("HOME"), "/.vst3/presets");
  v.push_back("/usr/share/vst3/presets");
  v.push_back("/usr/local/share/vst3/presets");
#endif
  return v;
}

// "VST3", the version, the plug-in's id as 32 letters, where the list of its parts begins; there "List", how many, and for each
// its four letters, its place and its size. The part "Info" is a little XML
bool readVstPreset(const std::string& file, PresetFileInfo& out) {
  std::ifstream f(u8(file), std::ios::binary);
  char h[48];
  if (!f.read(h, sizeof h) || std::memcmp(h, "VST3", 4)) return false;
  out.uid = lower(std::string(h + 8, 32));
  out.kind.clear();
  const uint64_t at = le64(h + 40);
  char l[8];
  if (at > (1u << 30) || !f.seekg((std::streamoff)at) || !f.read(l, 8) || std::memcmp(l, "List", 4)) return true;
  const uint32_t n = std::min<uint32_t>(le32(l + 4), 32);
  std::vector<char> e(n * 20);
  if (!f.read(e.data(), (std::streamsize)e.size())) return true;
  for (uint32_t i = 0; i < n; ++i) {
    const char* x = e.data() + i * 20;
    if (std::memcmp(x, "Info", 4)) continue;
    const uint64_t from = le64(x + 4), size = le64(x + 12);
    if (from > (1u << 30) || size > (1u << 16) || !f.seekg((std::streamoff)from)) return true;
    std::string xml((size_t)size, '\0');
    if (f.read(xml.data(), (std::streamsize)size)) out.kind = attribute(xml, "MusicalCategory");
  }
  return true;
}

struct PresetWork::Shared {
  struct Job {
    enum K { Look, Read, Show } k;
    std::vector<PresetWant> all;
    bool tidy = true, afresh = false;
    std::string type;
    std::shared_ptr<std::atomic<bool>> stop;
  };
  struct Item { PresetWant w; std::vector<RawPreset> own, files; bool unread = false; };
  std::string dir;
  Reader reader;
  std::function<void()> wake;
  std::vector<std::string> folders = presetFolders();
  std::mutex m;
  std::condition_variable cv;
  std::deque<Job> jobs;
  std::vector<PresetGot> got;
  bool running = false, quit = false, reading = false;
  // the worker's
  std::map<std::string, Item> items;
  bool tidy = true;

  bool quits() { std::lock_guard<std::mutex> g(m); return quit; }
  fs::path file(const std::string& type) const { return u8(dir) / u8(type.substr(type.find('~') + 1) + ".txt"); }

  // the kept list of a plug-in: "1 <tab> its stamp <tab> ok|no", then a line for each preset, as the process wrote it
  void load(Item& i) {
    i.own.clear();
    i.unread = (bool)reader && !i.w.leaveOut;
    std::ifstream f(file(i.w.type), std::ios::binary);
    std::string l;
    if (!std::getline(f, l) || (l != std::string(kNames) + "\t" + line(i.w.stamp) + "\tok" && l != std::string(kNames) + "\t" + line(i.w.stamp) + "\tno")) return;
    i.unread = false;
    lines(f, i.own);
  }
  static void lines(std::istream& f, std::vector<RawPreset>& to) {
    for (std::string l; std::getline(f, l);)
      if (const size_t t = l.find('\t'); t != std::string::npos) to.push_back({l.substr(0, t), l.substr(t + 1), "", ""});
  }

  // all preset files of the system's folders, each to its plug-in. What a file says is kept, so later starts only list the folders
  void walk() {
    struct Known { long long when = 0; std::string uid, kind; };
    std::unordered_map<std::string, Known> known;
    const fs::path keep = u8(dir) / "files.txt";
    {
      std::ifstream f(keep, std::ios::binary);
      std::string l;
      if (std::getline(f, l) && l == kNames)
        while (std::getline(f, l)) {
          std::stringstream s(l);
          std::string when, uid, kind, path;
          if (std::getline(s, when, '\t') && std::getline(s, uid, '\t') && std::getline(s, kind, '\t') && std::getline(s, path)) known[path] = {std::atoll(when.c_str()), uid, kind};
        }
    }
    std::unordered_map<std::string, Item*> byUid, byName;
    for (auto& [t, i] : items) {
      i.files.clear();
      const std::string f = formatOf(i.w.path);
      if (f == "vst3") byUid[lower(i.w.uid)] = &i;
      if (f == "au") byName[plainName(i.w.vendor) + "/" + plainName(i.w.name)] = &i;
    }
    std::ostringstream out;
    out << kNames << '\n';
    size_t n = 0, fresh = 0;
    for (const std::string& root : folders) {
      std::error_code ec;
      const fs::path r = u8(root);
      if (!fs::is_directory(r, ec)) continue;
      for (fs::recursive_directory_iterator it(r, fs::directory_options::skip_permission_denied | fs::directory_options::follow_directory_symlink, ec), end; !ec && it != end; it.increment(ec)) {
        if (it.depth() > 8) it.disable_recursion_pending();  // (a folder that leads back into itself)
        if ((++n & 255) == 0 && quits()) return;
        if (n > kMaxFiles) break;
        const std::string ext = lower(it->path().extension().string());
        if (ext != ".vstpreset" && ext != ".aupreset") continue;
        const std::string path = str(it->path());
        if (path.find_first_of("\t\n\r") != std::string::npos) continue;
        std::vector<std::string> in;  // the folders between the root and the file
        for (const auto& part : it->path().parent_path().lexically_relative(r)) if (part != ".") in.push_back(str(part));
        Item* to = nullptr;
        std::string kind;
        if (ext == ".aupreset") {
          if (in.size() < 2) continue;
          auto k = byName.find(plainName(in[0]) + "/" + plainName(in[1]));
          if (k != byName.end()) to = k->second;
        } else {
          std::error_code e2;
          const long long when = (long long)it->last_write_time(e2).time_since_epoch().count();
          auto k = known.find(path);
          if (k == known.end() || k->second.when != when) {
            PresetFileInfo x;
            if (!readVstPreset(path, x)) x.uid = "-";
            k = known.insert_or_assign(path, Known{when, x.uid, x.kind}).first;
            ++fresh;
          }
          out << when << '\t' << k->second.uid << '\t' << k->second.kind << '\t' << path << '\n';
          if (auto u = byUid.find(k->second.uid); u != byUid.end()) to = u->second;
          kind = k->second.kind;
        }
        if (!to) continue;
        std::string folder;  // below the plug-in's own folder
        for (size_t i = 2; i < in.size(); ++i) folder += (folder.empty() ? "" : " ") + in[i];
        to->files.push_back({"file:" + path, str(it->path().stem()), folder, kind});
      }
    }
    if (fresh) { std::ofstream f(keep, std::ios::binary); f << out.str(); }
    for (auto& [t, i] : items) std::sort(i.files.begin(), i.files.end(), [](auto& a, auto& b) { return a.id < b.id; });
  }

  PresetGot answer(const Item& i) const {
    std::vector<RawPreset> v = i.own;
    v.insert(v.end(), i.files.begin(), i.files.end());
    return {i.w.type, dev::showPresets(v, i.w.name, i.w.vendor, i.w.inst, tidy), i.unread, false};
  }
  void give(std::vector<PresetGot> v) {
    std::function<void()> w;
    {
      std::lock_guard<std::mutex> g(m);
      if (quit) return;
      for (auto& x : v) got.push_back(std::move(x));
      w = wake;
    }
    if (w) w();
  }
  void giveAll() {
    std::vector<PresetGot> v;
    for (auto& [t, i] : items) v.push_back(answer(i));
    give(std::move(v));
  }

  void look(Job& j) {
    std::error_code ec;
    if (j.afresh) fs::remove_all(u8(dir), ec);
    fs::create_directories(u8(dir), ec);
    items.clear();
    for (auto& w : j.all) { Item& i = items[w.type]; i.w = w; load(i); }
    walk();
    if (!quits()) giveAll();
  }

  void read(Job& j) {
    auto it = items.find(j.type);
    if (it == items.end()) { PresetGot g; g.type = j.type; g.ended = true; give({std::move(g)}); return; }
    Item& i = it->second;
    const fs::path f = file(j.type);
    fs::path tmp = f;
    tmp += ".new";
    { std::lock_guard<std::mutex> g(m); reading = true; }
    const bool ok = reader && reader(i.w.path, i.w.uid, str(tmp), kReadSeconds, [s = j.stop] { return s->load(); });
    { std::lock_guard<std::mutex> g(m); reading = false; if (quit) return; }
    std::error_code ec;
    if (!*j.stop) {  // one the user stopped is read another time
      i.own.clear();
      if (ok) { std::ifstream s(tmp, std::ios::binary); lines(s, i.own); }
      i.unread = false;
      std::ofstream o(f, std::ios::binary);
      o << kNames << '\t' << line(i.w.stamp) << '\t' << (ok ? "ok" : "no") << '\n';
      for (auto& p : i.own) o << p.id << '\t' << p.name << '\n';
    }
    fs::remove(tmp, ec);
    PresetGot g = answer(i);
    g.ended = true;
    give({std::move(g)});
  }

  void run() {
#ifdef __APPLE__
    pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0);
#elif defined(_WIN32)
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
    for (;;) {
      Job j;
      {
        std::lock_guard<std::mutex> g(m);
        if (quit || jobs.empty()) { running = false; cv.notify_all(); return; }
        j = std::move(jobs.front());
        jobs.pop_front();
      }
      if (j.k == Job::Look) { tidy = j.tidy; look(j); }
      else if (j.k == Job::Show) { tidy = j.tidy; giveAll(); }
      else read(j);
    }
  }
  static void add(const std::shared_ptr<Shared>& s, Job j) {
    std::lock_guard<std::mutex> g(s->m);
    s->jobs.push_back(std::move(j));
    if (s->running) return;
    s->running = true;
    std::thread([s] { s->run(); }).detach();  // (the destructor waits for it, but not for a plug-in that hangs)
  }
};

PresetWork::PresetWork(std::string dir, Reader reader, std::function<void()> wake) : fS(std::make_shared<Shared>()) {
  fS->dir = std::move(dir);
  fS->reader = std::move(reader);
  fS->wake = std::move(wake);
}
PresetWork::~PresetWork() {
  std::unique_lock<std::mutex> l(fS->m);
  fS->quit = true;
  fS->wake = nullptr;
  fS->cv.wait_for(l, std::chrono::seconds(2), [&] { return !fS->running || fS->reading; });
}
void PresetWork::look(std::vector<PresetWant> all, bool tidy, bool afresh) { Shared::add(fS, {Shared::Job::Look, std::move(all), tidy, afresh, "", {}}); }
void PresetWork::read(const std::string& type, std::shared_ptr<std::atomic<bool>> stop) { Shared::add(fS, {Shared::Job::Read, {}, true, false, type, std::move(stop)}); }
void PresetWork::show(bool tidy) { Shared::add(fS, {Shared::Job::Show, {}, tidy, false, "", {}}); }
std::vector<PresetGot> PresetWork::take() {
  std::lock_guard<std::mutex> g(fS->m);
  return std::exchange(fS->got, {});
}
bool PresetWork::wait(double s) {
  std::unique_lock<std::mutex> l(fS->m);
  return fS->cv.wait_for(l, std::chrono::duration<double>(s), [&] { return !fS->running; });
}
void PresetWork::setFolders(std::vector<std::string> f) { std::lock_guard<std::mutex> g(fS->m); fS->folders = std::move(f); }

}  // namespace fn::plug
