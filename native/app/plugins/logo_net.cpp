// Fortuan Native: the makers' logos from the web (logo_net.h).
#include "plugins/logo_net.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <condition_variable>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <thread>
#include <utility>

#include "devices/plug_marks.h"
#include "frame/json.h"
#include "plugins/pics.h"

namespace fn::plug {
namespace fs = std::filesystem;
using frame::Json;

const char* const kPlugListUrl = "https://raw.githubusercontent.com/Audio-lab-DAW/Fortuan421/main/native/app/plugins/plug_catalog.txt";

namespace {
constexpr int64_t kDay = 24 * 3600;
constexpr int64_t kAgain = 30 * kDay;     // a site without a usable icon is asked again after a month
constexpr int64_t kListEvery = 7 * kDay;  // the list on GitHub
constexpr size_t kMost = 3u << 20;        // no page or icon is larger
constexpr int kBox = 128;                 // the kept logo, pixels

fs::path u8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string bytesOf(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}
std::string str(const fs::path& p) { const auto u = p.u8string(); return std::string(u.begin(), u.end()); }
std::string lower(std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; }

// attr="value" or attr='value' or attr=value inside one tag
std::string attr(const std::string& tag, const std::string& low, const char* name) {
  const std::string n = std::string(name) + "=";
  for (size_t at = low.find(n); at != std::string::npos; at = low.find(n, at + 1)) {
    if (at && !std::isspace((unsigned char)low[at - 1])) continue;
    size_t a = at + n.size();
    if (a >= tag.size()) return "";
    if (tag[a] == '"' || tag[a] == '\'') {
      const size_t e = tag.find(tag[a], a + 1);
      return e == std::string::npos ? "" : tag.substr(a + 1, e - a - 1);
    }
    size_t e = a;
    while (e < tag.size() && !std::isspace((unsigned char)tag[e]) && tag[e] != '>') ++e;
    return tag.substr(a, e - a);
  }
  return "";
}

std::string absolute(std::string href, const std::string& site) {
  while (!href.empty() && std::isspace((unsigned char)href.front())) href.erase(0, 1);
  while (!href.empty() && std::isspace((unsigned char)href.back())) href.pop_back();
  for (size_t a; (a = href.find("&amp;")) != std::string::npos;) href.replace(a, 5, "&");
  const std::string l = lower(href);
  if (href.empty() || l.compare(0, 5, "data:") == 0 || href.find_first_of(" \"<>\n\r") != std::string::npos) return "";
  if (l.compare(0, 8, "https://") == 0) return href;
  if (l.compare(0, 7, "http://") == 0) return "https://" + href.substr(7);
  if (href.compare(0, 2, "//") == 0) return "https:" + href;
  if (const size_t colon = href.find(':'); colon != std::string::npos && colon < href.find('/')) return "";  // another scheme
  return "https://" + site + (href[0] == '/' ? "" : "/") + href;
}
}  // namespace

std::vector<std::string> iconLinks(const std::string& html, const std::string& site) {
  std::vector<std::pair<int, std::string>> found;
  const std::string low = lower(html);
  const size_t headEnd = std::min(low.size(), low.find("</head") == std::string::npos ? (size_t)400000 : low.find("</head"));
  for (size_t at = low.find("<link"); at != std::string::npos && at < headEnd; at = low.find("<link", at + 5)) {
    const size_t e = low.find('>', at);
    if (e == std::string::npos) break;
    const std::string tag = html.substr(at, e - at), tl = low.substr(at, e - at);
    const std::string rel = lower(attr(tag, tl, "rel"));
    if (rel.find("icon") == std::string::npos || rel.find("mask") != std::string::npos) continue;
    const std::string url = absolute(attr(tag, tl, "href"), site);
    if (url.empty()) continue;
    const std::string ul = lower(url.substr(0, url.find('?')));
    if (ul.size() > 4 && ul.compare(ul.size() - 4, 4, ".svg") == 0) continue;  // (not read here)
    int score = std::atoi(attr(tag, tl, "sizes").c_str());                     // "180x180"
    if (rel.find("apple-touch") != std::string::npos) score = std::max(score, 180) + 300;
    if (ul.size() > 4 && ul.compare(ul.size() - 4, 4, ".png") == 0) score += 40;
    found.push_back({score, url});
  }
  std::stable_sort(found.begin(), found.end(), [](auto& a, auto& b) { return a.first > b.first; });
  std::vector<std::string> out;
  auto add = [&](const std::string& u) { if (out.size() < 5 && std::find(out.begin(), out.end(), u) == out.end()) out.push_back(u); };
  for (size_t i = 0; i < found.size() && i < 3; ++i) add(found[i].second);
  add("https://" + site + "/apple-touch-icon.png");
  add("https://" + site + "/favicon.ico");
  return out;
}

struct LogoNet::Shared {
  std::string dir;
  MakeHttp makeHttp;
  std::function<void()> wake;
  mutable std::mutex m;
  std::condition_variable cv;
  struct Job { std::vector<LogoWant> makers; bool online = false; int number = 0; };
  std::vector<Job> jobs;
  std::vector<LogoGot> got;
  std::string list;
  int keptCount = 0;
  bool running = false, quit = false;
  std::unique_ptr<ai::Http> http;  // the request that runs, to end it

  // ---- only the worker's thread
  std::map<std::string, std::pair<int64_t, bool>> asked;  // key -> when, with a logo
  int64_t listAt = 0;
  bool read = false, listRead = false;
  std::map<std::string, bool> given;

  bool quits() const { std::lock_guard<std::mutex> g(m); return quit; }
  fs::path makers() const { return u8(dir) / "makers"; }
  void readIndex() {
    if (read) return;
    read = true;
    std::error_code ec;
    fs::create_directories(makers(), ec);
    bool ok = false;
    const Json j = Json::parse(bytesOf(makers() / "index.json"), &ok);
    if (!ok) return;
    listAt = (int64_t)j.getNum("listAt");
    if (auto* l = j.find("makers")) for (auto& [k, x] : l->o) asked[k] = {(int64_t)x.getNum("at"), x.getNum("ok") != 0};
  }
  void writeIndex() {
    Json l = Json::object();
    for (auto& [k, x] : asked) { Json o = Json::object(); o.set("at", Json((double)x.first)).set("ok", Json(x.second ? 1 : 0)); l.set(k, o); }
    Json j = Json::object();
    j.set("listAt", Json((double)listAt)).set("makers", l);
    const fs::path p = makers() / "index.json", tmp = makers() / "index.json.tmp";
    { std::ofstream f(tmp, std::ios::binary); f << j.dump(true); }
    std::error_code ec;
    fs::rename(tmp, p, ec);
  }
  void give(LogoGot g) {
    std::lock_guard<std::mutex> l(m);
    if (quit) return;
    keptCount += g.logo && !given[g.key];
    given[g.key] = (bool)g.logo;
    got.push_back(std::move(g));
    if (wake) wake();
  }
  void giveList(std::string text) {
    std::lock_guard<std::mutex> l(m);
    if (quit) return;
    list = std::move(text);
    if (wake) wake();
  }

  ai::HttpResponse get(const std::string& url) {
    ai::Http* h;
    { std::lock_guard<std::mutex> l(m); if (quit || !http) return {}; h = http.get(); }
    ai::HttpRequest r;
    r.url = url;
    r.timeoutS = 12;
    r.headers = {{"User-Agent", "Fortuan"}, {"Accept", "text/html,image/png,image/*;q=0.9,*/*;q=0.5"}};
    ai::HttpResponse a = h->send(r);
    if (a.body.size() > kMost) { a.status = 0; a.body.clear(); }
    return a;
  }

  // the icon of a maker's site: square enough, not one plain colour, 32 pixels at least (64 and more ends the search)
  sk_sp<SkImage> fetch(const std::string& site) {
    std::string host = site;
    ai::HttpResponse page = get("https://" + host + "/");
    if (page.status < 200 || page.status >= 400) { host = "www." + site; page = get("https://" + host + "/"); }
    if (quits()) return nullptr;
    sk_sp<SkImage> best;
    for (auto& u : iconLinks(page.status >= 200 && page.status < 400 ? page.body : std::string(), host)) {
      if (quits()) return nullptr;
      const ai::HttpResponse a = get(u);
      if (a.status < 200 || a.status >= 300 || a.body.empty()) continue;
      sk_sp<SkImage> im = decodePic(a.body);
      if (!im || std::min(im->width(), im->height()) < 32 || plainImage(im.get())) continue;
      const float ratio = (float)im->width() / (float)im->height();
      if (ratio < 0.75f || ratio > 1.34f) continue;
      if (!best || im->width() > best->width()) best = im;
      if (best->width() >= 64) break;
    }
    return best ? fitPic(best, kBox, kBox) : nullptr;
  }

  void run() {
    for (;;) {
      Job job;
      {
        std::lock_guard<std::mutex> l(m);
        if (quit || jobs.empty()) { running = false; http.reset(); cv.notify_all(); return; }
        job = std::move(jobs.front());
        jobs.erase(jobs.begin());
        if (job.online && !http && makeHttp) http = makeHttp();
        if (!http) job.online = false;
      }
      readIndex();
      const int64_t now = (int64_t)std::time(nullptr);
      if (!listRead) {  // the list a former run fetched
        listRead = true;
        const std::string kept = bytesOf(u8(dir) / "catalogue.txt");
        if (dev::plugCatalogueNumberOf(kept) > job.number) { job.number = dev::plugCatalogueNumberOf(kept); giveList(kept); }
      }
      bool wrote = false;
      for (auto& w : job.makers) {
        if (quits()) break;
        if (w.key.empty() || given.count(w.key)) continue;
        const fs::path file = makers() / u8(w.key + ".png");
        if (sk_sp<SkImage> im = decodePic(bytesOf(file))) { give({w.key, im}); continue; }
        auto a = asked.find(w.key);
        if (!job.online || w.site.empty() || (a != asked.end() && now - a->second.first < kAgain)) continue;
        sk_sp<SkImage> im = fetch(w.site);
        if (quits()) break;
        const bool ok = im && writePicPng(str(file), im.get());
        asked[w.key] = {now, ok};
        wrote = true;
        if (ok) give({w.key, im});
      }
      if (job.online && !quits() && now - listAt >= kListEvery) {
        const ai::HttpResponse a = get(kPlugListUrl);
        if (a.status) { listAt = now; wrote = true; }  // (no answer at all: asked again at the next look)
        if (a.status >= 200 && a.status < 300 && dev::plugCatalogueNumberOf(a.body) > job.number) {
          const fs::path p = u8(dir) / "catalogue.txt", tmp = u8(dir) / "catalogue.txt.tmp";
          { std::ofstream f(tmp, std::ios::binary); f.write(a.body.data(), (std::streamsize)a.body.size()); }
          std::error_code ec;
          fs::rename(tmp, p, ec);
          giveList(a.body);
        }
      }
      if (wrote && !quits()) writeIndex();
    }
  }
};

LogoNet::LogoNet(std::string dir, std::function<void()> wake, MakeHttp http) : fS(std::make_shared<Shared>()) {
  fS->dir = std::move(dir);
  fS->wake = std::move(wake);
  fS->makeHttp = http ? std::move(http) : MakeHttp([] { return ai::makePlatformHttp(); });
}
LogoNet::~LogoNet() {
  std::unique_lock<std::mutex> l(fS->m);
  fS->quit = true;
  fS->wake = nullptr;
  if (fS->http) fS->http->stop = true;
  fS->cv.wait_for(l, std::chrono::seconds(2), [&] { return !fS->running; });
}
void LogoNet::look(std::vector<LogoWant> makers, bool online, int number) {
  std::lock_guard<std::mutex> l(fS->m);
  if (fS->quit) return;
  fS->jobs.push_back({std::move(makers), online, number});
  if (fS->running) return;
  fS->running = true;
  std::thread([s = fS] { s->run(); }).detach();  // (the destructor waits for it, but not for a network that hangs)
}
std::vector<LogoGot> LogoNet::take() {
  std::lock_guard<std::mutex> g(fS->m);
  return std::exchange(fS->got, {});
}
std::string LogoNet::takeList() {
  std::lock_guard<std::mutex> g(fS->m);
  return std::exchange(fS->list, {});
}
int LogoNet::kept() const { std::lock_guard<std::mutex> g(fS->m); return fS->keptCount; }
bool LogoNet::wait(double s) {
  std::unique_lock<std::mutex> l(fS->m);
  return fS->cv.wait_for(l, std::chrono::duration<double>(s), [&] { return !fS->running; });
}

}  // namespace fn::plug
