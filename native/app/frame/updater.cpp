#include "frame/updater.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "frame/store.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;

int compareVersions(const std::string& a, const std::string& b) {
  auto parts = [](const std::string& s) {
    std::vector<int> v;
    std::string cur;
    for (char c : s + ".") {
      if (c == '.') { v.push_back(cur.empty() ? 0 : std::atoi(cur.c_str())); cur.clear(); }
      else if (c >= '0' && c <= '9') cur += c;
    }
    return v;
  };
  auto x = parts(a), y = parts(b);
  for (size_t i = 0; i < std::max({x.size(), y.size(), (size_t)3}); ++i) {
    int d = (i < x.size() ? x[i] : 0) - (i < y.size() ? y[i] : 0);
    if (d) return d > 0 ? 1 : -1;
  }
  return 0;
}

// ---- SHA-256 (FIPS 180-4)
namespace {
struct Sha {
  uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  uint8_t buf[64];
  size_t n = 0;
  uint64_t total = 0;
  static uint32_t rr(uint32_t x, int k) { return (x >> k) | (x << (32 - k)); }
  void block(const uint8_t* p) {
    static const uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
        0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
        0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
        0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
        0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
        0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t w[64];
    for (int i = 0; i < 16; ++i) w[i] = uint32_t(p[i * 4]) << 24 | uint32_t(p[i * 4 + 1]) << 16 | uint32_t(p[i * 4 + 2]) << 8 | p[i * 4 + 3];
    for (int i = 16; i < 64; ++i) {
      uint32_t s0 = rr(w[i - 15], 7) ^ rr(w[i - 15], 18) ^ (w[i - 15] >> 3), s1 = rr(w[i - 2], 17) ^ rr(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; ++i) {
      uint32_t t1 = hh + (rr(e, 6) ^ rr(e, 11) ^ rr(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
      uint32_t t2 = (rr(a, 2) ^ rr(a, 13) ^ rr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
      hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
  }
  void add(const uint8_t* p, size_t len) {
    total += len;
    while (len) {
      size_t k = std::min(len, 64 - n);
      std::copy(p, p + k, buf + n);
      n += k; p += k; len -= k;
      if (n == 64) { block(buf); n = 0; }
    }
  }
  std::string done() {
    uint64_t bits = total * 8;
    uint8_t pad = 0x80;
    add(&pad, 1);
    uint8_t z = 0;
    while (n != 56) add(&z, 1);
    uint8_t l[8];
    for (int i = 0; i < 8; ++i) l[i] = uint8_t(bits >> (56 - 8 * i));
    add(l, 8);
    char out[65];
    for (int i = 0; i < 8; ++i) std::snprintf(out + i * 8, 9, "%08x", h[i]);
    return out;
  }
};
}  // namespace

std::string sha256Hex(const std::string& s) {
  Sha h;
  h.add((const uint8_t*)s.data(), s.size());
  return h.done();
}

bool sha256File(const std::string& path, std::string* hex) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  Sha h;
  std::vector<char> b(1 << 16);
  while (f) {
    f.read(b.data(), b.size());
    h.add((const uint8_t*)b.data(), (size_t)f.gcount());
  }
  *hex = h.done();
  return true;
}

// ---- manifest

Manifest Manifest::parse(const Json& j, const std::string& platform) {
  Manifest m;
  if (j.type != Json::Obj) return m;
  const Json* src = &j;
  const char* alt = platform == "win-x64" ? "win" : platform == "mac-x64" ? "macx64" : nullptr;
  if (alt) {  // an Intel Mac or Windows app reads only its own block, never the Apple Silicon zip
    src = j.find(alt);
    if (!src || src->type != Json::Obj) return m;
  }
  m.version = j.get("version");
  m.notes = j.get("notes");
  m.url = src->get("url", j.get("url"));
  m.sha256 = src->get("sha256", j.get("sha256"));
  m.size = src->getNum("size", j.getNum("size"));
  bool hex = m.sha256.size() == 64;
  for (char c : m.sha256) if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) hex = false;
  m.valid = !m.version.empty() && !m.url.empty() && hex && m.size > 0;  // an incomplete manifest = "still being published"
  return m;
}

// ---- updater

Updater::Updater(std::string cur, std::string plat, std::string dir, UpdateIO io)
    : fCur(std::move(cur)), fPlat(std::move(plat)), fDir(std::move(dir)), fIO(std::move(io)) {}

const char* Updater::stateName(State s) {
  static const char* n[] = {"idle", "checking", "up to date", "update available", "downloading", "ready to install", "failed"};
  return n[s];
}

void Updater::check() {
  if (fState == Checking || fState == Downloading) return;
  fError.clear();
  if (!fIO.fetch || fFeeds.empty()) { fError = "No update feed is set"; set(Failed); return; }
  set(Checking);
  tryFeed(0);
}

void Updater::tryFeed(size_t i) {
  if (i >= fFeeds.size()) { fError = "Could not reach the update feed"; set(Failed); return; }
  fIO.fetch(fFeeds[i], [this, i](bool ok, std::string body) {
    bool parsed = false;
    Json j = ok ? Json::parse(body, &parsed) : Json();
    if (!ok || !parsed) { tryFeed(i + 1); return; }  // the next of the repo's names
    fMan = Manifest::parse(j, fPlat);
    if (!fMan.valid) { fError = "The new version is still being published"; set(UpToDate); return; }
    set(compareVersions(fMan.version, fCur) > 0 ? Available : UpToDate);
  });
}

void Updater::download() {
  if (fState != Available || !fIO.download) return;
  std::filesystem::create_directories(fDir + "/updates");
  std::string ext = fMan.url.substr(fMan.url.find_last_of('.') == std::string::npos ? fMan.url.size() : fMan.url.find_last_of('.'));
  if (ext.size() > 6) ext.clear();
  fFile = fDir + "/updates/Fortuan-Native-" + fMan.version + ext;
  set(Downloading);
  fIO.download(fMan.url, fFile, [this](bool ok) {
    std::error_code ec;
    std::string hex;
    if (!ok) { fError = "The download did not finish"; set(Failed); return; }
    if ((double)std::filesystem::file_size(fFile, ec) != fMan.size) { fError = "The downloaded file has the wrong size"; std::filesystem::remove(fFile, ec); set(Failed); return; }
    if (!sha256File(fFile, &hex) || hex != fMan.sha256) { fError = "The downloaded file did not pass the check"; std::filesystem::remove(fFile, ec); set(Failed); return; }
    set(Ready);
  });
}

void Updater::installNow() {
  if (fState != Ready) return;
  if (fIO.beforeInstall) fIO.beforeInstall();
  if (fIO.install) fIO.install(fFile);
}

std::vector<std::string> Updater::newSince() const {
  std::vector<std::string> r;
  std::istringstream is(fMan.notes);
  for (std::string l; std::getline(is, l);) {
    size_t i = l.find_first_not_of('v');
    std::string rest = l.substr(i == std::string::npos ? 0 : i);
    std::string ver = rest.substr(0, rest.find_first_of(" :"));
    if (!ver.empty() && ver[0] >= '0' && ver[0] <= '9' && compareVersions(ver, fCur) > 0) r.push_back(l);
  }
  return r;
}

// ---- window

namespace {
class UpdateView : public Box {
 public:
  UpdateView(Updater& u) : Box(Box::Panel2, 8, true), fU(u) {
    width(460).padding(18).gap(10);
    outset = 14;
    fTitle = add<Label>("", 4, Label::Ink, 600);
    fBody = add<Label>("", 2, Label::Lab);
    fBody->lines(8);
    View* row = add<View>();
    row->row().gap(8).justify(2);
    fLater = row->add<Button>("Later", [this] { window()->closeLayer(this); });
    fGo = row->add<Button>("Update now", [this] { act(); });
    fGo->setOn(true);
    fU.onChange = [this] { refresh(); };
    refresh();
  }
  ~UpdateView() override { fU.onChange = nullptr; }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    if (e.key == Key::Enter) { act(); return true; }
    return true;
  }
  Label* title() const { return fTitle; }
  Button* go() const { return fGo; }

 private:
  void act() {
    switch (fU.state()) {
      case Updater::Available: fU.download(); break;
      case Updater::Ready: fU.installNow(); break;
      case Updater::Failed: case Updater::Idle: case Updater::UpToDate: fU.check(); break;
      default: break;
    }
  }
  void refresh() {
    std::string t, b, g = "Update now";
    switch (fU.state()) {
      case Updater::Idle: t = "Check for updates"; b = "You have version " + std::string("the running build") + "."; g = "Check now"; break;
      case Updater::Checking: t = "Looking for a new version…"; g = "…"; break;
      case Updater::UpToDate: t = "Fortuan is up to date"; b = fU.error().empty() ? "" : fU.error(); g = "Check again"; break;
      case Updater::Available: {
        t = "New update available";
        b = "Version " + fU.manifest().version + " is ready.\n";
        auto lines = fU.newSince();
        for (size_t i = 0; i < lines.size() && i < 3; ++i) b += "• " + lines[i].substr(0, 90) + "\n";
        break;
      }
      case Updater::Downloading: t = "Downloading " + fU.manifest().version + "…"; g = "…"; break;
      case Updater::Ready: t = "Ready to install"; b = "Your work is saved first, then Fortuan restarts."; g = "Restart and update"; break;
      case Updater::Failed: t = "Update did not work"; b = fU.error(); g = "Try again"; break;
    }
    fTitle->setText(t);
    fBody->setText(b);
    fGo->setText(g);
    fGo->setEnabled(fU.state() != Updater::Checking && fU.state() != Updater::Downloading);
    relayout();
  }
  Updater& fU;
  Label *fTitle, *fBody;
  Button *fLater, *fGo;
};
}  // namespace

View* openUpdates(Window& w, Updater& u) {
  return w.openLayer(std::make_unique<UpdateView>(u), {0, 0}, true);
}

}  // namespace fn::frame
