// Fortuan Native: HTTP through libcurl and API keys on Linux. libcurl is opened when it is first needed, under the names the
// distributions give it, so the app starts without it too. The keys are in <settings>/keys.json, a file only the user can read.
// Called from worker threads.
#include "ai/net.h"

#include <curl/curl.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>

#include "frame/json.h"
#include "platform/linux/settings_dir.h"

namespace fn::ai {
namespace {

struct Curl {
  decltype(&curl_global_init) globalInit = nullptr;
  decltype(&curl_easy_init) init = nullptr;
  decltype(&curl_easy_setopt) set = nullptr;
  decltype(&curl_easy_perform) perform = nullptr;
  decltype(&curl_easy_getinfo) info = nullptr;
  decltype(&curl_easy_cleanup) cleanup = nullptr;
  decltype(&curl_easy_strerror) text = nullptr;
  decltype(&curl_slist_append) append = nullptr;
  decltype(&curl_slist_free_all) freeAll = nullptr;
  bool ok = false;
  Curl() {
    void* l = nullptr;
    for (const char* n : {"libcurl.so.4", "libcurl-gnutls.so.4", "libcurl.so"}) if (!l) l = dlopen(n, RTLD_NOW | RTLD_LOCAL);
    if (!l) return;
    auto get = [&](auto& f, const char* n) { f = (std::decay_t<decltype(f)>)dlsym(l, n); return f != nullptr; };
    ok = get(globalInit, "curl_global_init") && get(init, "curl_easy_init") && get(set, "curl_easy_setopt") && get(perform, "curl_easy_perform") && get(info, "curl_easy_getinfo") &&
         get(cleanup, "curl_easy_cleanup") && get(text, "curl_easy_strerror") && get(append, "curl_slist_append") && get(freeAll, "curl_slist_free_all") && globalInit(CURL_GLOBAL_DEFAULT) == CURLE_OK;
  }
};
const Curl& curl() { static const Curl c; return c; }

using Sink = std::function<bool(const char*, size_t, int64_t total)>;
struct Run {
  CURL* c;
  const Sink& sink;
  const std::atomic<bool>& stop;
  std::vector<std::pair<std::string, std::string>>* headers;
  bool refused = false;
};
size_t onBody(char* p, size_t one, size_t n, void* u) {
  auto& r = *(Run*)u;
  curl_off_t total = -1;
  curl().info(r.c, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &total);
  if (r.sink(p, one * n, (int64_t)total)) return one * n;
  r.refused = true;
  return 0;
}
size_t onHeader(char* p, size_t one, size_t n, void* u) {
  auto& r = *(Run*)u;
  std::string s(p, one * n);
  while (!s.empty() && (s.back() == '\r' || s.back() == '\n')) s.pop_back();
  if (s.rfind("HTTP/", 0) == 0) r.headers->clear();  // the answer after a redirect counts
  else if (const size_t c = s.find(':'); c != std::string::npos) r.headers->push_back({s.substr(0, c), s.substr(std::min(s.size(), s.find_first_not_of(' ', c + 1)))});
  return one * n;
}
int onProgress(void* u, curl_off_t, curl_off_t, curl_off_t, curl_off_t) { return ((Run*)u)->stop ? 1 : 0; }

// returns the status (0 = failed, err says why)
int run(const HttpRequest& r, const Sink& sink, const std::atomic<bool>& stop, std::string& err, std::vector<std::pair<std::string, std::string>>* headers) {
  const Curl& C = curl();
  if (!C.ok) { err = "Fortuan needs libcurl to go online. Install it with your software store"; return 0; }
  CURL* c = C.init();
  if (!c) { err = "network not available"; return 0; }
  std::vector<std::pair<std::string, std::string>> none;
  Run ctx{c, sink, stop, headers ? headers : &none};
  curl_slist* list = nullptr;
  bool expect = false;
  for (auto& [k, v] : r.headers) { list = C.append(list, (k + ": " + v).c_str()); expect |= k == "Expect"; }
  if (!expect) list = C.append(list, "Expect:");  // no waiting for a "100 Continue"
  C.set(c, CURLOPT_URL, r.url.c_str());
  C.set(c, CURLOPT_USERAGENT, "Fortuan Native");
  C.set(c, CURLOPT_NOSIGNAL, 1L);
  C.set(c, CURLOPT_FOLLOWLOCATION, 1L);
  C.set(c, CURLOPT_MAXREDIRS, 10L);
  C.set(c, CURLOPT_ACCEPT_ENCODING, headers ? "" : nullptr);  // a download is kept as it comes
  C.set(c, CURLOPT_CONNECTTIMEOUT, 30L);
  C.set(c, CURLOPT_LOW_SPEED_LIMIT, 1L);  // the time limit is for silence, not for the whole answer
  C.set(c, CURLOPT_LOW_SPEED_TIME, (long)std::max(1.0, r.timeoutS));
  C.set(c, CURLOPT_HTTPHEADER, list);
  if (r.method != "GET" || !r.body.empty()) {
    C.set(c, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)r.body.size());
    C.set(c, CURLOPT_POSTFIELDS, r.body.data());
    C.set(c, CURLOPT_CUSTOMREQUEST, r.method.c_str());
  }
  C.set(c, CURLOPT_WRITEFUNCTION, onBody);
  C.set(c, CURLOPT_WRITEDATA, &ctx);
  C.set(c, CURLOPT_HEADERFUNCTION, onHeader);
  C.set(c, CURLOPT_HEADERDATA, &ctx);
  C.set(c, CURLOPT_NOPROGRESS, 0L);
  C.set(c, CURLOPT_XFERINFOFUNCTION, onProgress);
  C.set(c, CURLOPT_XFERINFODATA, &ctx);
  const CURLcode e = C.perform(c);
  long status = 0;
  if (e == CURLE_OK) C.info(c, CURLINFO_RESPONSE_CODE, &status);
  else err = ctx.refused ? "could not write" : std::string("no answer (") + C.text(e) + ")";
  C.freeAll(list);
  C.cleanup(c);
  return (int)status;
}

class CurlHttp : public Http {
 public:
  HttpResponse send(const HttpRequest& r) override {
    HttpResponse out;
    out.status = run(r, [&](const char* p, size_t n, int64_t) { out.body.append(p, n); return !stop; }, stop, out.err, &out.headers);
    return out;
  }
  HttpResponse download(const std::string& url, const std::string& path, const std::function<void(int64_t, int64_t)>& progress) override {
    HttpResponse out;
    const std::string part = path + ".part";
    FILE* f = std::fopen(part.c_str(), "wb");
    if (!f) { out.err = "could not write " + part; return out; }
    int64_t got = 0;
    HttpRequest r;
    r.url = url;
    r.timeoutS = 30;
    out.status = run(r, [&](const char* p, size_t n, int64_t total) {
      got += (int64_t)n;
      if (progress) progress(got, total);
      return !stop && std::fwrite(p, 1, n, f) == n;
    }, stop, out.err, nullptr);
    if (std::fclose(f) != 0 && out.status) { out.status = 0; out.err = "could not write"; }
    std::error_code ec;
    if (out.status / 100 == 2) {
      std::filesystem::rename(part, path, ec);
      if (ec) { out.status = 0; out.err = ec.message(); }
    } else {
      std::filesystem::remove(part, ec);
    }
    return out;
  }
};

class FileKeys : public KeyStore {
 public:
  std::string where() const override { return "a file only you can read"; }
  std::string get(const std::string& a) override { std::lock_guard g(fM); return read().get(a); }
  bool set(const std::string& a, const std::string& s) override {
    std::lock_guard g(fM);
    frame::Json j = read();
    j.set(a, frame::Json(s));
    return save(j);
  }
  bool remove(const std::string& a) override {
    std::lock_guard g(fM);
    frame::Json j = read(), kept = frame::Json::object();
    for (auto& [k, v] : j.o) if (k != a) kept.set(k, v);
    return save(kept);
  }

 private:
  static std::string path() { return platform::settingsFolder() + "/keys.json"; }
  static frame::Json read() {
    std::ifstream f(path());
    std::stringstream s;
    s << f.rdbuf();
    frame::Json j = frame::Json::parse(s.str());
    return j.type == frame::Json::Obj ? j : frame::Json::object();
  }
  static bool save(const frame::Json& j) {  // beside it first: a full disk never costs the keys that are there
    const std::string p = path(), n = p + ".new", text = j.dump();
    std::remove(n.c_str());
    const int fd = ::open(n.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0) return false;
    bool ok = ::write(fd, text.data(), text.size()) == (ssize_t)text.size() && fsync(fd) == 0;
    ok = ::close(fd) == 0 && ok;
    return ok && std::rename(n.c_str(), p.c_str()) == 0;
  }
  std::mutex fM;
};

}  // namespace

std::unique_ptr<Http> makePlatformHttp() { return std::make_unique<CurlHttp>(); }
std::unique_ptr<KeyStore> makePlatformKeyStore() { return std::make_unique<FileKeys>(); }

}  // namespace fn::ai
