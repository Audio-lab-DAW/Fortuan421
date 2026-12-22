// Fortuan Native (task NUI stage 15): download-on-first-use store, archive members, Cortex models (models.h).
#include "ai/models.h"

#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>

#include "miniz/miniz.h"

namespace fs = std::filesystem;

namespace {
std::string U8(const fs::path& p) { auto u = p.u8string(); return std::string(u.begin(), u.end()); }
}  // namespace

namespace fn::ai {

namespace {
fs::path P(const std::string& s) { return fs::u8path(s); }
std::string readAll(const std::string& p) {
  std::ifstream f(P(p), std::ios::binary);
  return f ? std::string((std::istreambuf_iterator<char>(f)), {}) : std::string();
}
bool writeAll(const std::string& p, const std::string& d) {
  std::ofstream f(P(p), std::ios::binary);
  f.write(d.data(), (std::streamsize)d.size());
  return (bool)f;
}
uint32_t le32(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
uint16_t le16(const unsigned char* p) { return (uint16_t)(p[0] | p[1] << 8); }
double secondsNow() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// streamed tar parsing over inflated bytes: keeps only `want`
struct TarSink {
  std::string want, out;
  bool found = false;
  unsigned char hdr[512];
  size_t hdrUsed = 0;
  uint64_t left = 0, pad = 0;
  bool inWant = false, end = false;
  std::string longName;
  bool longNext = false;
  void feed(const unsigned char* p, size_t n) {
    while (n && !end) {
      if (left) {
        size_t k = (size_t)std::min<uint64_t>(left, n);
        if (inWant) out.append((const char*)p, k);
        else if (longNext) longName.append((const char*)p, k);
        left -= k; p += k; n -= k;
        if (!left && inWant) found = true;
        continue;
      }
      if (pad) {
        size_t k = (size_t)std::min<uint64_t>(pad, n);
        pad -= k; p += k; n -= k;
        continue;
      }
      size_t k = std::min<size_t>(512 - hdrUsed, n);
      std::memcpy(hdr + hdrUsed, p, k);
      hdrUsed += k; p += k; n -= k;
      if (hdrUsed < 512) return;
      hdrUsed = 0;
      if (!hdr[0]) { end = found; continue; }
      uint64_t size = 0;
      for (int i = 124; i < 136 && hdr[i]; ++i) if (hdr[i] >= '0' && hdr[i] <= '7') size = size * 8 + (hdr[i] - '0');
      std::string name((const char*)hdr, strnlen((const char*)hdr, 100));
      std::string prefix((const char*)hdr + 345, strnlen((const char*)hdr + 345, 155));
      if (!prefix.empty() && std::memcmp(hdr + 257, "ustar", 5) == 0) name = prefix + "/" + name;
      const char type = (char)hdr[156];
      bool wasLong = longNext;
      if (wasLong) { name = longName.c_str(); longName.clear(); longNext = false; }
      if (type == 'L') { longNext = true; longName.clear(); inWant = false; }
      else inWant = (type == '0' || type == 0) && name == want;
      if (type == 'L') { left = size; pad = (512 - size % 512) % 512; continue; }
      left = size;
      pad = (512 - size % 512) % 512;
      if (inWant) out.clear();
    }
  }
};
int tarCb(const void* buf, int len, void* user) {
  ((TarSink*)user)->feed((const unsigned char*)buf, (size_t)len);
  return 1;
}
}  // namespace

bool extractMember(const std::string& a, const std::string& member, std::string& out, std::string& err) {
  const auto* b = (const unsigned char*)a.data();
  const size_t n = a.size();
  if (n > 18 && b[0] == 0x1f && b[1] == 0x8b) {  // gzip: skip its header, raw deflate follows
    size_t p = 10;
    const unsigned flg = b[3];
    if (flg & 4) p += 2 + le16(b + p);
    if (flg & 8) while (p < n && b[p++]) {}
    if (flg & 16) while (p < n && b[p++]) {}
    if (flg & 2) p += 2;
    TarSink t;
    t.want = member;
    size_t inLen = n - p - 8;
    tinfl_decompress_mem_to_callback(b + p, &inLen, tarCb, &t, 0);
    if (!t.found) { err = member + " is not in the archive"; return false; }
    out = std::move(t.out);
    return true;
  }
  if (n > 22 && b[0] == 'P' && b[1] == 'K') {  // zip: central directory from the end record
    size_t e = n - 22;
    while (e > 0 && le32(b + e) != 0x06054b50) --e;
    if (!e) { err = "damaged zip"; return false; }
    size_t cd = le32(b + e + 16), cnt = le16(b + e + 10);
    for (size_t i = 0; i < cnt && cd + 46 <= n; ++i) {
      if (le32(b + cd) != 0x02014b50) break;
      const unsigned method = le16(b + cd + 10);
      const size_t csize = le32(b + cd + 20), usize = le32(b + cd + 24), nl = le16(b + cd + 28), xl = le16(b + cd + 30),
                   cl = le16(b + cd + 32), lho = le32(b + cd + 42);
      std::string name((const char*)b + cd + 46, nl);
      cd += 46 + nl + xl + cl;
      if (name != member) continue;
      if (lho + 30 > n) break;
      const size_t data = lho + 30 + le16(b + lho + 26) + le16(b + lho + 28);
      if (data + csize > n) break;
      if (method == 0) { out.assign((const char*)b + data, csize); return true; }
      if (method != 8) { err = "unsupported zip method"; return false; }
      out.resize(usize);
      size_t got = tinfl_decompress_mem_to_mem(out.data(), usize, b + data, csize, 0);
      if (got != usize) { err = "damaged zip member"; return false; }
      return true;
    }
    err = member + " is not in the archive";
    return false;
  }
  err = "unknown archive type";
  return false;
}

std::string ModelStore::pathOf(const ModelFile& f) const { return U8(P(fRoot) / P(f.id) / P(f.file)); }

bool ModelStore::installed(const ModelFile& f) const {
  std::error_code ec;
  return fs::is_regular_file(P(pathOf(f)), ec) && fs::file_size(P(pathOf(f)), ec) > 0;
}

bool ModelStore::remove(const ModelFile& f) {
  std::error_code ec;
  return fs::remove(P(pathOf(f)), ec);
}

bool ModelStore::fetch(const ModelFile& f, const Progress& prog, const std::atomic<bool>& cancel, std::string& err) {
  if (installed(f)) return true;
  if (!fHttp) { err = "this build cannot download (no network layer)"; return false; }
  std::error_code ec;
  const fs::path dir = P(fRoot) / P(f.id);
  fs::create_directories(dir, ec);
  const std::string dl = U8(dir / P(f.member.empty() ? f.file : f.file + ".download"));
  HttpResponse r = fHttp->download(f.url, dl, [&](int64_t got, int64_t total) {
    if (prog) prog(total > 0 ? (double)got / total : 0, got / 1048576.0);
  });
  if (cancel) { fs::remove(P(dl), ec); err = "stopped"; return false; }
  if (r.status / 100 != 2) {
    fs::remove(P(dl), ec);
    err = r.status ? "the server answered " + std::to_string(r.status) : (r.err.empty() ? "you seem to be offline" : r.err);
    return false;
  }
  if (!f.sha256.empty() && sha256File(dl) != f.sha256) {
    fs::remove(P(dl), ec);
    err = f.file + " did not match its checksum, so it was not used";
    return false;
  }
  if (!f.member.empty()) {
    std::string arc = readAll(dl), one;
    fs::remove(P(dl), ec);
    if (!extractMember(arc, f.member, one, err)) return false;
    const std::string part = pathOf(f) + ".part";
    if (!writeAll(part, one)) { err = "could not write " + part; return false; }
    fs::rename(P(part), P(pathOf(f)), ec);
    if (ec) { err = ec.message(); return false; }
  }
  if (prog) prog(1, f.mb);
  return installed(f);
}

ModelFile ModelStore::onnxRuntime(const std::string& plat) {
  const std::string base = "https://github.com/microsoft/onnxruntime/releases/download/v1.22.0/";
  ModelFile f;
  f.id = "onnxruntime-1.22.0";
  f.licence = "MIT";
  if (plat == "mac-arm64") {
    f.url = base + "onnxruntime-osx-arm64-1.22.0.tgz"; f.mb = 26;
    f.sha256 = "cab6dcbd77e7ec775390e7b73a8939d45fec3379b017c7cb74f5b204c1a1cc07";
    f.member = "onnxruntime-osx-arm64-1.22.0/lib/libonnxruntime.1.22.0.dylib"; f.file = "libonnxruntime.dylib";
  } else if (plat == "mac-x64") {
    f.url = base + "onnxruntime-osx-x86_64-1.22.0.tgz"; f.mb = 28;
    f.sha256 = "e4ec94a7696de74fb1b12846569aa94e499958af6ffa186022cfde16c9d617f0";
    f.member = "onnxruntime-osx-x86_64-1.22.0/lib/libonnxruntime.1.22.0.dylib"; f.file = "libonnxruntime.dylib";
  } else if (plat == "win-x64") {
    f.url = base + "onnxruntime-win-x64-1.22.0.zip"; f.mb = 72;
    f.sha256 = "174c616efc0271194488642a72f1a514e01487da4dfe84c49296d66e40ebe0da";
    f.member = "onnxruntime-win-x64-1.22.0/lib/onnxruntime.dll"; f.file = "onnxruntime.dll";
  } else {
    f.url = base + "onnxruntime-linux-x64-1.22.0.tgz"; f.mb = 8;
    f.sha256 = "8344d55f93d5bc5021ce342db50f62079daf39aaafb5d311a451846228be49b3";
    f.member = "onnxruntime-linux-x64-1.22.0/lib/libonnxruntime.so.1.22.0"; f.file = "libonnxruntime.so";
  }
  return f;
}

// ---- Cortex
std::string CortexStore::dir() const { return U8(P(fS.root()) / "cortex"); }

std::vector<std::string> CortexStore::releaseUrls() const {
  return {"https://api.github.com/repos/Audio-lab-DAW/Fortuan421/releases/tags/cortex-models",
          "https://api.github.com/repos/Audio-lab-DAW/Audio-Lab-Pro-Alpha/releases/tags/cortex-models"};
}

bool CortexStore::readManifest(const frame::Json& m) {
  const frame::Json* list = m.find("models");
  if (!list || list->type != frame::Json::Arr) return false;
  fModels.clear();
  for (auto& md : list->a) {
    CortexModel c;
    c.id = md.get("id");
    if (c.id.empty() || c.id.find_first_of("/\\.") != std::string::npos) continue;
    c.name = md.get("name", c.id);
    c.group = md.get("g", "Real instruments");
    c.note = md.get("note");
    c.licence = md.get("licence");
    const frame::Json* files = md.find("files");
    bool hasLight = false;
    if (files) for (auto& f : files->a) hasLight |= f.get("role") == "light";
    const std::string want = fLight && hasLight ? "light" : "full";
    if (files)
      for (auto& f : files->a) {
        const std::string role = f.get("role");
        if (role != want && role != "perf") continue;
        ModelFile mf;
        mf.id = "cortex/" + c.id;
        mf.file = role == "perf" ? c.id + ".perf.cortex" : c.id + ".cortex";
        mf.url = f.get("url");
        mf.sha256 = f.get("sha256");
        mf.mb = f.getNum("size") / 1048576.0;
        mf.licence = c.licence;
        c.bytes += f.getNum("size");
        c.files.push_back(mf);
      }
    c.have = installed(c.id);
    fModels.push_back(std::move(c));
  }
  return true;
}

bool CortexStore::refresh(std::string& err, bool* online) {
  const std::string cache = U8(P(dir()) / "manifest.json");
  if (online) *online = false;
  const double t = secondsNow();
  if (fS.http() && t - fAskedAt > 60) {
    fAskedAt = t;
    for (auto& u : releaseUrls()) {
      HttpRequest r;
      r.url = u;
      r.timeoutS = 15;
      r.headers = {{"Accept", "application/json"}, {"User-Agent", "Fortuan-Native"}};
      HttpResponse res = fS.http()->send(r);
      if (res.status / 100 != 2) { err = res.status ? "the server answered " + std::to_string(res.status) : "offline"; continue; }
      frame::Json rel = frame::Json::parse(res.body);
      std::string murl;
      std::vector<std::pair<std::string, std::string>> assets;
      if (auto* as = rel.find("assets"))
        for (auto& a : as->a) assets.emplace_back(a.get("name"), a.get("browser_download_url"));
      for (auto& a : assets) if (a.first == "cortex-models.json") murl = a.second;
      if (murl.empty()) { err = "the model list is not published yet"; continue; }
      r.url = murl;
      res = fS.http()->send(r);
      frame::Json m = frame::Json::parse(res.body);
      auto* list = m.find("models");
      if (res.status / 100 != 2 || !list) { err = "the model list is damaged"; continue; }
      for (auto& md : const_cast<frame::Json*>(list)->a)
        if (auto* fl = md.find("files"))
          for (auto& f : const_cast<frame::Json*>(fl)->a) {
            std::string url;
            for (auto& a : assets) if (a.first == f.get("name")) url = a.second;
            f.set("url", url);
          }
      std::error_code ec;
      fs::create_directories(P(dir()), ec);
      writeAll(cache + ".part", m.dump());
      fs::rename(P(cache + ".part"), P(cache), ec);
      if (online) *online = true;
      return readManifest(m);
    }
  }
  bool ok = false;
  frame::Json m = frame::Json::parse(readAll(cache), &ok);
  if (ok && readManifest(m)) return true;
  if (err.empty()) err = "the model list could not be read";
  return false;
}

bool CortexStore::offers(const std::string& id) {
  for (const char* k : {"strings", "brass", "flute", "reed", "voice"}) if (id == k) return true;
  return false;
}
bool CortexStore::installed(const std::string& id) const {
  std::error_code ec;
  return fs::is_regular_file(P(decoderPath(id)), ec);
}
std::string CortexStore::decoderPath(const std::string& id) const {
  return U8(P(fS.root()) / "cortex" / P(id) / P(id + ".cortex"));
}

bool CortexStore::download(const std::string& id, const Progress& p, const std::atomic<bool>& cancel, std::string& err) {
  for (auto& m : fModels) {
    if (m.id != id) continue;
    if (m.files.empty()) { err = "the store lists no files for this model"; return false; }
    double done = 0;
    for (auto& f : m.files) {
      if (f.url.empty()) { err = "a file of this model is missing on the server"; return false; }
      if (!fS.fetch(f, [&](double fr, double) { if (p) p((done + fr * f.mb) / std::max(1e-9, m.bytes / 1048576.0), done + fr * f.mb); },
                    cancel, err)) return false;
      done += f.mb;
    }
    m.have = true;
    return true;
  }
  err = "this model is not in the store";
  return false;
}

}  // namespace fn::ai
