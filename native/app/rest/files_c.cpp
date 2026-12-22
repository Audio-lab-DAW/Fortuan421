// Fortuan Native (task NGP7 part C): DAWproject export / import, the send bundle with notes pinned to bars, signing the
// files you save, OSC remote control, a device from a file, the Sampler's zones and round robin, the warp tool.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <random>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#undef min
#undef max
#undef near
#undef far
#undef small
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif

#include "arrange/arrange.h"
#include "devices/catalog.h"
#include "devices/song_link.h"
#include "edits.h"
#include "files/audio.h"
#include "frame/frame.h"
#include "frame/json.h"
#include "json.h"
#include "rest/dawproject.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "sha256.h"
#include "zip.h"

namespace fn::rest {

namespace fs = std::filesystem;
using fm::Value;
using frame::Json;

namespace {
Value parse(const std::string& t) { Value v; std::string e; fm::json::read(t, v, e); return v; }
std::string readFile(const std::string& p) { std::ifstream f(fs::u8path(p), std::ios::binary); return std::string((std::istreambuf_iterator<char>(f)), {}); }

// ---------------------------------------------------------------- DAWproject
void exportDaw(AppCore& app) {
  song::Song* S = songOf(app);
  if (!S) return needSong(app);
  AppCore* ap = &app;
  app.host().saveFileDialog((S->name.empty() ? std::string("Song") : S->name) + ".dawproject", [ap](std::string path) {
    song::Song* S = songOf(*ap);
    if (!S || path.empty()) return;
    if (fs::path(path).extension() != ".dawproject") path += ".dawproject";
    std::string err;
    const bool ok = exportDawproject(*S, path, err);
    ap->ui().notify(ok ? "Exported " + fs::path(path).filename().string() + (err.empty() ? "" : " (" + err + ")") : "DAWproject export failed: " + err,
                    ok ? 1 : 3);
  });
}
}  // namespace

bool importDawprojectFile(AppCore& app, const std::string& path, std::string& err) {
  Value v;
  std::vector<DawAudioClip> audio;
  const std::string tmp = (fs::temp_directory_path() / ("fortuan-daw-" + fm::edits::newId())).string();
  std::error_code ec;
  fs::create_directories(tmp, ec);
  if (!readDawproject(path, tmp, v, audio, err)) return false;
  auto s = std::make_unique<song::Song>();
  if (!s->openValue(v, fs::path(path).stem().string())) { err = "cannot read the song"; return false; }
  std::string e2;
  s->writeAudio(tmp + "/audio", e2);  // the song's audio folder: the imported audio goes there
  int added = 0;
  for (auto& a : audio) {
    files::Pcm p;
    if (!files::readAudio(a.file, p, e2)) continue;
    std::string buf = s->addAudio(p.L, p.R, p.sr, e2);
    if (buf.empty()) continue;
    std::string id = s->addAudioClip(a.track, buf, a.start, a.name);
    if (id.empty()) continue;
    s->editClip(id, "Import", [&](Value& c) {
      c = fm::objWith(c, fm::key("len"), Value::num(a.len));
      c = fm::objWith(c, fm::key("off"), Value::num(a.off));
      return true;
    });
    ++added;
  }
  s->setUnsaved();  // no .421 holds it yet
  ui::ArrangeScreen* A = app.arrangement();
  if (!A || !app.openInNewTab(std::move(s))) { err = "cannot open the song"; return false; }
  return true;
}

namespace {
// ---------------------------------------------------------------- the bundle and notes per bar
// S.barNotes = [{bar (1 = the first), text}]
std::vector<Value> barNotes(const song::Song& s) {
  std::vector<Value> v;
  Value N = s.value().get("barNotes");
  for (size_t i = 0; i < N.size(); ++i) v.push_back(N.at(i));
  return v;
}
void fillBundle(AppCore& app, Sheet* sh);
void fillBundle(AppCore& app, Sheet* sh) {
  AppCore* ap = &app;
  sh->body->clearChildren();
  song::Song* S = songOf(app);
  if (!S) return;
  const int bar = (int)std::floor(app.arrangement()->cursor() / 4) + 1;
  View* r = sh->body->add<View>();
  r->row().alignItems(1).gap(6);
  auto* tf = r->add<ui::TextField>("", "A note for bar " + std::to_string(bar), 260);
  auto pin = [ap, sh, tf, bar] {
    song::Song* S = songOf(*ap);
    if (!S || tf->value().empty()) return;
    auto v = barNotes(*S);
    fm::ObjBuilder b;
    b.set(fm::key("bar"), Value::num(bar));
    b.set(fm::key("text"), Value::str(tf->value()));
    v.push_back(b.build());
    std::stable_sort(v.begin(), v.end(), [](const Value& x, const Value& y) { return x.get("bar").num() < y.get("bar").num(); });
    S->setSongKey("barNotes", fm::makeArr(std::move(v)));
    ap->arrangement()->edited(false);
    fillBundle(*ap, sh);
  };
  tf->onEnter = [pin](const std::string&) { pin(); };
  r->add<ui::Button>("Pin to bar " + std::to_string(bar), pin);
  auto notes = barNotes(*S);
  for (int i = 0; i < (int)notes.size(); ++i) {
    View* n = sh->body->add<View>();
    n->row().alignItems(1).gap(6);
    n->add<ui::Label>("Bar " + std::to_string((int)notes[i].get("bar").num()) + ": " + std::string(notes[i].get("text").str()), 2, ui::Label::Ink)->grow();
    n->add<ui::Button>("Remove", [ap, sh, i] {
      song::Song* S = songOf(*ap);
      if (!S) return;
      auto v = barNotes(*S);
      if (i < (int)v.size()) v.erase(v.begin() + i);
      S->setSongKey("barNotes", fm::makeArr(std::move(v)));
      ap->arrangement()->edited(false);
      fillBundle(*ap, sh);
    });
  }
  sh->body->add<ui::Button>("Save the bundle…", [ap] {
    song::Song* S = songOf(*ap);
    if (!S) return;
    if (S->path.empty() || S->dirty()) { ap->ui().notify("Save the song first: the bundle takes the saved file.", 2); return; }
    ap->host().saveFileDialog(fs::path(S->path).stem().string() + " bundle.zip", [ap](std::string out) {
      std::string err;
      if (!out.empty() && !saveBundle(*ap, out, err)) ap->ui().notify("The bundle failed: " + err, 3);
      else if (!out.empty()) ap->ui().notify("Bundle saved: " + fs::path(out).filename().string(), 1);
    });
  });
  sh->note->setText("Notes are pinned to bars and saved in the song. The bundle is one ZIP: the song with all its audio, and the notes as text.");
}
}  // namespace

bool saveBundle(AppCore& app, const std::string& out, std::string& err) {
  song::Song* S = songOf(app);
  if (!S || S->path.empty()) { err = "the song has no file yet"; return false; }
  const std::string bytes = readFile(S->path);
  if (bytes.empty()) { err = "cannot read " + S->path; return false; }
  std::string name = fs::path(S->path).filename().string(), txt = "Notes per bar · " + fs::path(S->path).stem().string() + "\n\n";
  for (char& c : name) if (!(std::isalnum((unsigned char)c) || c == '.' || c == '_' || c == '-')) c = '_';
  for (auto& n : barNotes(*S)) txt += "Bar " + std::to_string((int)n.get("bar").num()) + ": " + std::string(n.get("text").str()) + "\n";
  fm::zip::Writer w;
  if (!w.add(name, bytes, false) || !w.add("notes.txt", txt, true) || !w.add("notes.json", fm::json::toText(fm::makeArr(barNotes(*S))), true)) {
    err = "cannot pack";
    return false;
  }
  w.finish();
  std::ofstream o(fs::u8path(out), std::ios::binary);
  o.write(w.bytes().data(), (std::streamsize)w.bytes().size());
  if (!o) { err = "cannot write " + out; return false; }
  return true;
}

// ---------------------------------------------------------------- signing the files you save
std::string hmacHex(const std::string& key, const std::string& msg) {
  std::string k = key;
  if (k.size() > 64) { fm::Sha256 h; h.update(k.data(), k.size()); uint8_t d[32]; h.digest(d); k.assign((const char*)d, 32); }
  k.resize(64, '\0');
  std::string ip(64, 0), op(64, 0);
  for (int i = 0; i < 64; ++i) { ip[i] = (char)(k[i] ^ 0x36); op[i] = (char)(k[i] ^ 0x5c); }
  fm::Sha256 a;
  a.update(ip.data(), 64);
  a.update(msg.data(), msg.size());
  uint8_t inner[32];
  a.digest(inner);
  fm::Sha256 b;
  b.update(op.data(), 64);
  b.update(inner, 32);
  uint8_t d[32];
  b.digest(d);
  static const char* x = "0123456789abcdef";
  std::string o(64, '0');
  for (int i = 0; i < 32; ++i) { o[2 * i] = x[d[i] >> 4]; o[2 * i + 1] = x[d[i] & 15]; }
  return o;
}

std::string signingKey(const std::string& settingsDir) {
  const std::string p = settingsDir + "/sign-key.txt";
  std::string k = readFile(p);
  if (k.size() >= 64) return k.substr(0, 64);
  std::random_device rd;
  static const char* x = "0123456789abcdef";
  k.clear();
  for (int i = 0; i < 64; ++i) k += x[rd() & 15];
  std::ofstream(fs::u8path(p)) << k;
  return k;
}

std::string signatureJson(const song::Song& s, const std::string& key) {
  const std::string body = fm::json::toText(s.value()), sha = fm::Sha256::hex(body);
  char at[32];
  std::time_t t = std::time(nullptr);
  std::strftime(at, sizeof at, "%Y-%m-%dT%H:%M:%SZ", std::gmtime(&t));
  return "{\"kind\":\"fortuan-signature\",\"v\":1,\"at\":\"" + std::string(at) + "\",\"sha256\":\"" + sha + "\",\"hmac\":\"" + hmacHex(key, sha) +
         "\",\"key\":\"" + fm::Sha256::hex(key).substr(0, 16) + "\"}";
}

bool signatureOk(const song::Song& s, const std::string& sigJson, const std::string& key) {
  Value v = parse(sigJson);
  const std::string sha = fm::Sha256::hex(fm::json::toText(s.value()));
  return std::string(v.get("sha256").str()) == sha && std::string(v.get("hmac").str()) == hmacHex(key, sha);
}

namespace {
// ---------------------------------------------------------------- OSC
struct OscMsg { std::string addr; std::vector<double> nums; };
bool oscString(const char* p, size_t n, size_t& i, std::string& out) {
  const size_t a = i;
  while (i < n && p[i]) ++i;
  if (i >= n) return false;
  out.assign(p + a, i - a);
  i = (i + 4) & ~(size_t)3;
  return i <= n;
}
void oscParse(const char* p, size_t n, std::vector<OscMsg>& out, int depth = 0) {
  if (n < 8 || depth > 4) return;
  if (std::strncmp(p, "#bundle", 8) == 0) {
    size_t i = 16;
    while (i + 4 <= n) {
      const uint32_t len = (uint32_t)((uint8_t)p[i] << 24 | (uint8_t)p[i + 1] << 16 | (uint8_t)p[i + 2] << 8 | (uint8_t)p[i + 3]);
      i += 4;
      if (len > n - i) return;
      oscParse(p + i, len, out, depth + 1);
      i += len;
    }
    return;
  }
  size_t i = 0;
  OscMsg m;
  std::string tags;
  if (!oscString(p, n, i, m.addr) || m.addr.empty() || m.addr[0] != '/') return;
  if (i < n && p[i] == ',') {
    if (!oscString(p, n, i, tags)) return;
    for (size_t k = 1; k < tags.size(); ++k) {
      auto be32 = [&](uint32_t& v) {
        if (i + 4 > n) return false;
        v = (uint32_t)((uint8_t)p[i] << 24 | (uint8_t)p[i + 1] << 16 | (uint8_t)p[i + 2] << 8 | (uint8_t)p[i + 3]);
        i += 4;
        return true;
      };
      uint32_t v;
      if (tags[k] == 'f') { if (!be32(v)) return; float f; std::memcpy(&f, &v, 4); m.nums.push_back(f); }
      else if (tags[k] == 'i') { if (!be32(v)) return; m.nums.push_back((int32_t)v); }
      else if (tags[k] == 'T') m.nums.push_back(1);
      else if (tags[k] == 'F') m.nums.push_back(0);
      else if (tags[k] == 's') { std::string s; if (!oscString(p, n, i, s)) return; }
      else return;
    }
  }
  out.push_back(std::move(m));
}
}  // namespace

std::vector<std::pair<std::string, double>> oscDecode(const std::string& packet) {
  std::vector<OscMsg> ms;
  oscParse(packet.data(), packet.size(), ms);
  std::vector<std::pair<std::string, double>> out;
  for (auto& m : ms) out.push_back({m.addr, m.nums.empty() ? 1.0 : m.nums[0]});
  return out;
}

namespace {
class OscServer {
 public:
  ~OscServer() { stop(); }
  bool start(int port, std::string& err) {
    stop();
#ifdef _WIN32
    WSADATA wd;
    WSAStartup(MAKEWORD(2, 2), &wd);
#endif
    fSock = (long long)socket(AF_INET, SOCK_DGRAM, 0);
    if (fSock < 0) { err = "no socket"; return false; }
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)port);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
#ifdef _WIN32
    DWORD tv = 200;
    setsockopt((SOCKET)fSock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&tv, sizeof tv);
#else
    timeval tv{0, 200000};
    setsockopt((int)fSock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
#endif
    if (bind((decltype(socket(0, 0, 0)))fSock, (sockaddr*)&a, sizeof a) != 0) { err = "port " + std::to_string(port) + " is taken"; closeSock(); return false; }
    fRun = true;
    fT = std::thread([this] { loop(); });
    return true;
  }
  void stop() {
    fRun = false;
    if (fT.joinable()) fT.join();
    closeSock();
  }
  bool running() const { return fRun; }
  std::vector<std::pair<std::string, double>> take() {
    std::lock_guard<std::mutex> l(fM);
    std::vector<std::pair<std::string, double>> v(fQ.begin(), fQ.end());
    fQ.clear();
    return v;
  }
  int received = 0;

 private:
  void closeSock() {
    if (fSock < 0) return;
#ifdef _WIN32
    closesocket((SOCKET)fSock);
#else
    close((int)fSock);
#endif
    fSock = -1;
  }
  void loop() {
    char buf[2048];
    while (fRun) {
      const auto n = recv((decltype(socket(0, 0, 0)))fSock, buf, sizeof buf, 0);
      if (n <= 0) continue;
      auto ms = oscDecode(std::string(buf, (size_t)n));
      std::lock_guard<std::mutex> l(fM);
      for (auto& m : ms) if (fQ.size() < 512) fQ.push_back(m);
    }
  }
  long long fSock = -1;
  std::atomic<bool> fRun{false};
  std::thread fT;
  std::mutex fM;
  std::deque<std::pair<std::string, double>> fQ;
};
OscServer& osc() { static OscServer s; return s; }

// drains the OSC queue on the frame clock, 20 times a second while OSC is on (no own timer or thread on the UI side)
class OscPump;
OscPump* gOscPump = nullptr;
class OscPump : public View {
 public:
  explicit OscPump(AppCore& app) : fApp(app) { width(0).height(0); setHidden(true); }
  ~OscPump() override { if (gOscPump == this) gOscPump = nullptr; osc().stop(); }
  void startPolling() { wakeAt(0); }
  void wake(double now) override {
    if (!osc().running()) return;
    for (auto& m : osc().take()) oscApply(fApp, m.first, m.second);
    wakeAt(now + 0.05);
  }
  bool hitSelf(SkPoint) const override { return false; }

 private:
  AppCore& fApp;
};
}  // namespace

// what one OSC message does (the addresses the OSC window lists)
bool oscApply(AppCore& app, const std::string& addr, double v) {
  ui::ArrangeScreen* A = app.arrangement();
  frame::Registry& R = app.frame().cmds;
  if (!A) return false;
  if (addr == "/play") { if (!A->playing()) R.run("transport.play"); return true; }
  if (addr == "/stop") { R.run("transport.stop"); return true; }
  if (addr == "/record") { R.run("transport.record"); return true; }
  if (addr == "/loop") { if ((v > 0.5) != (A->song() && A->song()->loopOn)) R.run("transport.loop"); return true; }
  song::Song* S = songOf(app);
  if (!S) return false;
  if (addr == "/tempo") { S->setBpm(std::clamp(v, 20.0, 999.0)); A->edited(true); return true; }
  int n = 0;
  char what[32] = {0};
  if (std::sscanf(addr.c_str(), "/track/%d/%31s", &n, what) == 2 && n >= 1 && n <= (int)S->tracks.size()) {
    const int t = n - 1;
    const std::string w = what;
    if (w == "volume") {
      const double g = std::clamp(v, 0.0, 1.0) * 1.0;
      char b[160];
      std::snprintf(b, sizeof b, "[{\"n\":\"%s\",\"k\":\"vol\",\"v\":%.5f}]", S->tracks[t].id.c_str(), g * S->vcaGain(S->tracks[t]));
      A->engine().params(b);
      S->setTrackNum(t, "vol", g);
      A->edited(false);
      return true;
    }
    if (w == "mute" || w == "solo") { S->setTrackFlag(t, w.c_str(), v > 0.5); A->edited(true); return true; }
  }
  return false;
}

namespace {
void fillOsc(AppCore& app, Sheet* sh) {
  AppCore* ap = &app;
  frame::Prefs& P = app.frame().prefs;
  sh->body->clearChildren();
  View* r = sh->body->add<View>();
  r->row().alignItems(1).gap(8);
  r->add<ui::Toggle>(osc().running(), [ap, sh](bool on) {
    frame::Prefs& P = ap->frame().prefs;
    P.set("osc.on", Json(on));
    std::string err;
    if (on) {
      if (!osc().start((int)P.number("osc.port"), err)) { ap->ui().notify("OSC: " + err, 3); P.set("osc.on", Json(false)); }
      else {
        if (!gOscPump || gOscPump->window() != &ap->ui()) gOscPump = ap->ui().root()->add<OscPump>(*ap);
        gOscPump->startPolling();
      }
    } else osc().stop();
    fillOsc(*ap, sh);
  });
  r->add<ui::Label>(osc().running() ? "Listening on UDP port" : "Off · port", 2, ui::Label::Lab);
  auto* port = r->add<ui::NumberField>(P.number("osc.port"), 1024, 65535, "", 0);
  port->step = 1;
  port->onChange = [ap](double v) { ap->frame().prefs.set("osc.port", Json(std::round(v))); };
  for (const char* l : {"/play  /stop  /record  /loop 0|1", "/tempo 128", "/track/1/volume 0..1   /track/1/mute 0|1   /track/1/solo 0|1"})
    sh->body->add<ui::Label>(l, 1, ui::Label::Ink)->mono();
  sh->note->setText("Send OSC from a phone, a tablet or another program on the same network to this computer's address and port. "
                    "Tracks count from 1 in the arrangement's order.");
}

// ---------------------------------------------------------------- a device from a file
bool importDevice(AppCore& app, const std::string& path, std::string& err) {
  song::Song* S = songOf(app);
  ui::ArrangeScreen* A = app.arrangement();
  if (!S) { err = "no song"; return false; }
  Value v = parse(readFile(path));
  if (v.get("device").isObj()) v = v.get("device");
  if (!v.isObj()) { err = "not a device file (JSON)"; return false; }
  const std::string type = v.get("type").isStr() ? std::string(v.get("type").str()) : std::string(v.get("preset").str());
  const dev::Catalog& C = dev::Catalog::get();
  const int t = A->selTrack;
  if (t < 0 || t >= (int)S->tracks.size()) { err = "select a track first"; return false; }
  if (const dev::DeviceDef* d = C.fx(type); d && d->offered) {
    Value fx = dev::newFx(*d, "fx" + fm::edits::newId());
    if (v.get("p").isObj()) fx = fm::objWith(fx, fm::key("p"), v.get("p"));
    const bool ok = S->editTrack(t, "Add a device from a file", [&](Value& tr) {
      std::vector<Value> xs;
      Value F = tr.get("fx");
      for (size_t i = 0; i < F.size(); ++i) xs.push_back(F.at(i));
      xs.push_back(fx);
      tr = fm::objWith(tr, fm::key("fx"), fm::makeArr(std::move(xs)));
      return true;
    });
    if (ok) A->edited(true);
    return ok;
  }
  if (const dev::DeviceDef* d = C.inst(type)) {
    if (S->tracks[t].kind == "audio" || S->tracks[t].bus || S->tracks[t].group) { err = "select an instrument track for an instrument"; return false; }
    Value inst = dev::newInst(*d);
    if (const auto* r = v.obj())
      for (uint32_t i = 0; i < r->size(); ++i)
        if (fm::keyText(r->keyAt(i)) != "type") inst = fm::objWith(inst, r->keyAt(i), r->valAt(i));
    inst = fm::objWith(inst, fm::key("preset"), Value::str(type));
    const bool ok = S->editTrack(t, "Add a device from a file", [&](Value& tr) { tr = fm::objWith(tr, fm::key("inst"), inst); return true; });
    if (ok) A->edited(true);
    return ok;
  }
  err = "unknown device type '" + type + "'";
  return false;
}
}  // namespace

// ---------------------------------------------------------------- the Sampler's zones and round robin
// 421Thalamus reads a zone's sample as <its key>.wav next to the scene (the arrangement's work folder, the song's audio
// folder's parent); the song keeps it as an audio buffer. Copies the missing ones; returns how many it wrote.
int ensureZoneFiles(const song::Song& s) {
  if (s.audioDir().empty()) return 0;
  const fs::path dir = fs::path(s.audioDir()).parent_path();
  int n = 0;
  for (size_t t = 0; t < s.tracks.size(); ++t) {
    Value Z = s.trackValue((int)t).get("inst").get("npz");
    for (size_t i = 0; i < Z.size(); ++i) {
      std::string k = std::string(Z.at(i).get("f").str());
      if (k.empty()) continue;
      const std::string src = s.wavPath(k);
      for (char& ch : k) if (!(std::isalnum((unsigned char)ch) || ch == '_' || ch == '.' || ch == '-')) ch = '_';
      const fs::path dst = dir / (k + ".wav");
      std::error_code ec;
      if (src.empty() || fs::exists(dst, ec)) continue;
      fs::copy_file(fs::u8path(src), dst, ec);
      n += !ec;
    }
  }
  return n;
}

// t.inst.npz = [{f (buffer id), lo, hi, root, vlo, vhi}], t.inst.zrr = "turn" | "rand"
bool addZone(AppCore& app, int track, const std::string& file, int lo, int hi, int root, std::string& err) {
  song::Song* S = songOf(app);
  if (!S || track < 0 || track >= (int)S->tracks.size()) { err = "no track"; return false; }
  Value inst = S->trackValue(track).get("inst");
  if (std::string(inst.get("preset").str()) != "sampler") { err = "the track's instrument is not the Sampler"; return false; }
  files::Pcm p;
  if (!files::readAudio(file, p, err)) return false;
  const std::string buf = S->addAudio(p.L, p.R, p.sr, err);
  if (buf.empty()) return false;
  std::vector<Value> zs;
  Value Z = inst.get("npz");
  for (size_t i = 0; i < Z.size(); ++i) zs.push_back(Z.at(i));
  fm::ObjBuilder z;
  z.set(fm::key("f"), Value::str(buf));
  z.set(fm::key("lo"), Value::num(std::clamp(lo, 0, 127)));
  z.set(fm::key("hi"), Value::num(std::clamp(std::max(lo, hi), 0, 127)));
  z.set(fm::key("root"), Value::num(std::clamp(root, 0, 127)));
  z.set(fm::key("vlo"), Value::num(0));
  z.set(fm::key("vhi"), Value::num(127));
  z.set(fm::key("name"), Value::str(fs::path(file).stem().string()));
  zs.push_back(z.build());
  const bool ok = S->editTrack(track, "Add a zone", [&](Value& t) {
    t = fm::objWith(t, fm::key("inst"), fm::objWith(t.get("inst"), fm::key("npz"), fm::makeArr(std::move(zs))));
    return true;
  });
  ensureZoneFiles(*S);
  if (ok) app.arrangement()->edited(true);
  return ok;
}

namespace {
void fillZones(AppCore& app, Sheet* sh);
void editZone(AppCore& app, int track, int zi, const char* k, double v, Sheet* sh) {
  song::Song* S = songOf(app);
  if (!S) return;
  S->editTrack(track, "Edit a zone", [&](Value& t) {
    Value inst = t.get("inst"), Z = inst.get("npz");
    std::vector<Value> zs;
    for (size_t i = 0; i < Z.size(); ++i) zs.push_back((int)i == zi ? (k ? fm::objWith(Z.at(i), fm::key(k), Value::num(v)) : Value()) : Z.at(i));
    zs.erase(std::remove_if(zs.begin(), zs.end(), [](const Value& x) { return x.isNull(); }), zs.end());
    t = fm::objWith(t, fm::key("inst"), fm::objWith(inst, fm::key("npz"), fm::makeArr(std::move(zs))));
    return true;
  });
  app.arrangement()->edited(true);
  if (!k) fillZones(app, sh);
}
void fillZones(AppCore& app, Sheet* sh) {
  AppCore* ap = &app;
  sh->body->clearChildren();
  song::Song* S = songOf(app);
  const int t = app.arrangement()->selTrack;
  if (!S || t < 0 || t >= (int)S->tracks.size() || std::string(S->trackValue(t).get("inst").get("preset").str()) != "sampler") {
    sh->body->add<ui::Label>("Select a track with the Sampler.", 2, ui::Label::Mut);
    return;
  }
  Value inst = S->trackValue(t).get("inst"), Z = inst.get("npz");
  View* top = sh->body->add<View>();
  top->row().alignItems(1).gap(6);
  top->add<ui::Button>("Add samples…", [ap, sh, t] {
    ap->host().openFileDialog([ap, sh, t](std::vector<std::string> paths) {
      song::Song* S = songOf(*ap);
      if (!S) return;
      // each file one key up from the last zone's top (a quick chromatic map; edit the ranges after)
      int at = 36;
      Value Z = S->trackValue(t).get("inst").get("npz");
      for (size_t i = 0; i < Z.size(); ++i) at = std::max(at, (int)Z.at(i).get("hi").num() + 1);
      std::string err;
      for (auto& p : paths) { if (!addZone(*ap, t, p, at, at, at, err)) ap->ui().notify(err, 3); ++at; }
      fillZones(*ap, sh);
    });
  });
  top->add<View>()->grow();
  const bool rnd = std::string(inst.get("zrr").str()) == "rand";
  auto* rr = top->add<ui::Button>(rnd ? "Round robin: random" : "Round robin: in turn", [ap, sh, t, rnd] {
    song::Song* S = songOf(*ap);
    if (!S) return;
    S->editTrack(t, "Round robin", [&](Value& tr) { tr = fm::objWith(tr, fm::key("inst"), fm::objWith(tr.get("inst"), fm::key("zrr"), Value::str(rnd ? "turn" : "rand"))); return true; });
    ap->arrangement()->edited(true);
    fillZones(*ap, sh);
  });
  (void)rr;
  if (!Z.size()) sh->body->add<ui::Label>("No zones: the Sampler plays its one sample over every key.", 2, ui::Label::Mut);
  for (int i = 0; i < (int)Z.size(); ++i) {
    View* r = sh->body->add<View>();
    r->row().alignItems(1).gap(4);
    Value z = Z.at(i);
    r->add<ui::Label>(z.get("name").isStr() ? std::string(z.get("name").str()) : "Zone " + std::to_string(i + 1), 2, ui::Label::Ink)->width(140);
    r->add<View>()->grow();
    for (const char* k : {"lo", "hi", "root", "vlo", "vhi"}) {
      r->add<ui::Label>(std::string(k) == "lo" ? "keys" : std::string(k) == "root" ? "root" : std::string(k) == "vlo" ? "vel" : "", 1, ui::Label::Mut);
      auto* f = r->add<ui::NumberField>(z.get(k).num(), 0, 127, "", 0);
      f->width(52);
      f->step = 1;
      std::string key = k;
      f->onChange = [ap, t, i, key, sh](double v) { editZone(*ap, t, i, key.c_str(), std::round(v), sh); };
    }
    r->add<ui::Button>("Remove", [ap, t, i, sh] { editZone(*ap, t, i, nullptr, 0, sh); });
  }
  sh->note->setText("Zones that share a key and velocity range take turns (round robin), in turn or at random.");
}
}  // namespace

void installC(AppCore& app, Reg& C) {
  AppCore* ap = &app;
  frame::Prefs& P = app.frame().prefs;
  frame::Prefs* pp = &P;
  P.define("osc.on", Json(false));
  P.define("osc.port", Json(9000.0));
  P.define("files.sign", Json(false));

  C("file.exportDawproject", "Export as DAWproject (for Bitwig, Studio One, Cubase and other apps)…", "File", "dawproject export bitwig studio one cubase",
    [ap] { exportDaw(*ap); });
  C("file.importDawproject", "Open a DAWproject (from Bitwig, Studio One, Cubase and other apps)…", "File", "dawproject import open bitwig",
    [ap] {
      ap->host().openFileDialog([ap](std::vector<std::string> paths) {
        if (paths.empty()) return;
        std::string err;
        if (importDawprojectFile(*ap, paths[0], err)) ap->ui().notify("Opened " + fs::path(paths[0]).filename().string() + " as a new song", 1);
        else ap->ui().notify("Can't open the DAWproject: " + err, 3);
      });
    });
  C("file.bundle", "Send bundle and notes per bar", "File", "bundle send share notes bar collaborate", [ap] {
    if (!songOf(*ap)) return needSong(*ap);
    fillBundle(*ap, openSheet(*ap, "bundle", std::make_unique<Sheet>("Bundle and notes per bar", 480)));
  });

  // signing: every save adds sign/signature.json (an HMAC of the song's SHA-256 with this computer's own key)
  const std::string key = signingKey(app.host().settingsDir());
  auto prev = song::Song::previews;
  song::Song::previews = [prev, pp, key](const song::Song& s) {
    std::vector<std::pair<std::string, std::string>> v = prev ? prev(s) : std::vector<std::pair<std::string, std::string>>{};
    if (pp->flag("files.sign")) v.push_back({"sign/signature.json", signatureJson(s, key)});
    return v;
  };
  C("share.sign", "Sign the files I save (on or off)", "File", "sign signature trust verify", [ap, pp] {
    const bool v = !pp->flag("files.sign");
    pp->set("files.sign", Json(v));
    ap->ui().notify(v ? "Saved songs are signed by this computer (sign/signature.json in the file)" : "Saved songs are not signed", 0);
  }, [pp] { return pp->flag("files.sign"); });

  C("osc.panel", "OSC remote control…", "View", "osc remote control phone tablet network touchosc", [ap] {
    fillOsc(*ap, openSheet(*ap, "osc", std::make_unique<Sheet>("OSC remote control", 460)));
  });
  C("device.import", "Add a device from a file", "Insert", "import device preset file", [ap] {
    ap->host().openFileDialog([ap](std::vector<std::string> paths) {
      if (paths.empty()) return;
      std::string err;
      if (importDevice(*ap, paths[0], err)) ap->ui().notify("Added from " + fs::path(paths[0]).filename().string(), 1);
      else ap->ui().notify("Can't add the device: " + err, 3);
    });
  });
  // a song opened with zones: their samples next to the scene, then the engine loads again
  auto before = app.arrangement()->onSongChanged;
  app.arrangement()->onSongChanged = [ap, before] {
    if (before) before();
    if (song::Song* S = songOf(*ap)) if (ensureZoneFiles(*S)) ap->arrangement()->edited(true);  // once: the files exist after
  };
  C("smp.zones", "Sampler zones and round robin…", "Devices", "sampler zones multisample round robin velocity keys", [ap] {
    if (!songOf(*ap)) return needSong(*ap);
    fillZones(*ap, openSheet(*ap, "zones", std::make_unique<Sheet>("Sampler zones", 600)));
  });
  C("wz.tool", "Warp tool: widen an audio clip in place and drag its hits", "Edit", "warp tool hits stretch", [ap] {
    ui::ArrangeScreen* A = ap->arrangement();
    const bool on = A->tool != ui::ArrangeScreen::Tool::Warp;
    A->setTool(on ? ui::ArrangeScreen::Tool::Warp : ui::ArrangeScreen::Tool::Pointer);
    ap->ui().notify(on ? "Warp tool (W): press an audio clip to warp it, drag to move the nearest hit" : "Pointer tool", 0);
  }, [ap] { return ap->arrangement()->tool == ui::ArrangeScreen::Tool::Warp; });
}

}  // namespace fn::rest
