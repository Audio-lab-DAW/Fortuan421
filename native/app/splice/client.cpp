// Fortuan Native: see client.h.
#include "splice/client.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>

#include "../model/sha256.h"
#include "fn_version.h"
#include "samples/library.h"
#include "splice/loopback.h"

namespace fn::splice {
namespace fs = std::filesystem;
using frame::Json;

namespace {
const char* const kServer = "https://mcp.splice.com/mcp";
const char* const kAccount = "splice";  // in the key store
constexpr size_t kMostFiles = 20000;

fs::path u8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string str(const fs::path& p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); }
std::string lower(std::string s) {
  for (auto& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
std::string trim(const std::string& s) {
  const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
  return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
bool starts(const std::string& s, const char* w) { return s.rfind(w, 0) == 0; }
std::string randomText() {
  std::random_device rd;
  unsigned char b[32];
  for (auto& c : b) c = (unsigned char)(rd() & 0xff);
  return base64url(b, sizeof b);
}
std::string keyWords(std::string k) {  // "f# minor" -> "F# minor"
  k = trim(k);
  if (!k.empty()) k[0] = (char)std::toupper((unsigned char)k[0]);
  return k;
}
Json toJson(const Sound& s) {
  Json j = Json::object();
  for (auto& [k, v] : std::initializer_list<std::pair<const char*, const std::string&>>{{"name", s.name}, {"pack", s.pack}, {"key", s.key}, {"type", s.type}, {"tags", s.tags}, {"link", s.link}, {"path", s.path}})
    if (!v.empty()) j.set(k, Json(v));
  if (s.bpm > 0) j.set("bpm", Json(s.bpm));
  if (s.secs > 0) j.set("secs", Json(s.secs));
  return j;
}
}  // namespace

// ------------------------------------------------------------------------------------------------- reading the answers
// One sound as Splice writes it:
//   ### 1. PLX_ATE_140_bass_loop_dirtydeep_Amin.wav
//   **Fits when pitched +2 semitones** (to d)        <- only sounds that fit another
//   BPM: 140 | Key: a minor | Duration: 1.7s | Type: loop
//   **Pack:** Parallax
//   **Tags:** synth, bass, trance
//   **Link:** https://splice.com/sounds/sample/...
//   **Asset UUID:** 1a53d31f-...
Found parseSounds(const std::string& text) {
  Found f;
  f.ok = true;
  Sound s;
  bool in = false;
  auto put = [&] { if (in && !s.uuid.empty() && !s.name.empty()) f.sounds.push_back(s); s = Sound(); in = false; };
  size_t i = 0;
  while (i < text.size()) {
    const size_t e = std::min(text.find('\n', i), text.size());
    const std::string l = trim(text.substr(i, e - i));
    i = e + 1;
    auto after = [&](const char* w) { return trim(l.substr(std::char_traits<char>::length(w))); };
    if (starts(l, "### ")) {
      put();
      const size_t dot = l.find(". ");
      in = true;
      s.name = trim(dot == std::string::npos ? l.substr(4) : l.substr(dot + 2));
    } else if (starts(l, "Showing ")) {
      if (const size_t of = l.find(" of "); of != std::string::npos) f.total = std::atoi(l.c_str() + of + 4);
    } else if (starts(l, "More results are available")) {
      f.more = true;
    } else if (!in) {
      continue;
    } else if (starts(l, "**Fits ")) {
      const size_t p = l.find("pitched "), q = l.find("**", 2);
      s.fits = p != std::string::npos && q != std::string::npos && q > p ? l.substr(p + 8, q - p - 8) : "as it is";
    } else if (starts(l, "**Pack:**")) s.pack = after("**Pack:**");
    else if (starts(l, "**Tags:**")) s.tags = after("**Tags:**");
    else if (starts(l, "**Link:**")) { s.link = after("**Link:**"); if (!spliceHost(s.link)) s.link.clear(); }
    else if (starts(l, "**Asset UUID:**")) s.uuid = lower(after("**Asset UUID:**"));
    else if (l.find("Duration:") != std::string::npos || l.find("Type:") != std::string::npos || starts(l, "BPM:")) {
      size_t a = 0;
      while (a < l.size()) {
        const size_t b = std::min(l.find('|', a), l.size());
        const std::string part = trim(l.substr(a, b - a));
        a = b + 1;
        const size_t c = part.find(':');
        if (c == std::string::npos) continue;
        const std::string k = part.substr(0, c), v = trim(part.substr(c + 1));
        if (k == "BPM") s.bpm = std::atof(v.c_str());
        else if (k == "Key") s.key = keyWords(v);
        else if (k == "Duration") s.secs = std::atof(v.c_str());
        else if (k == "Type") s.type = v;
      }
    }
  }
  put();
  return f;
}

bool spliceHost(const std::string& url) {
  if (!starts(url, "https://")) return false;
  const std::string h = lower(url.substr(8, url.find_first_of("/?#:", 8) - 8));
  return h == "splice.com" || (h.size() > 11 && h.compare(h.size() - 11, 11, ".splice.com") == 0);
}

std::string downloadUrl(const std::string& t) {
  // the file lies on a store of Splice's under a signed address; a link to a page of splice.com is not it
  std::string second;
  for (size_t i = t.find("https://"); i != std::string::npos; i = t.find("https://", i + 8)) {
    size_t e = t.find_first_of(" \t\r\n\"'<>)]`", i);
    std::string u = t.substr(i, e == std::string::npos ? e : e - i);
    while (!u.empty() && std::string(".,;*").find(u.back()) != std::string::npos) u.pop_back();
    const std::string l = lower(u);
    if (l.find("signature=") != std::string::npos || l.find("x-amz-") != std::string::npos || l.find("x-goog-") != std::string::npos) return u;
    if (second.empty() && (!spliceHost(u) || !(starts(l, "https://splice.com/") || starts(l, "https://www.splice.com/") || starts(l, "https://support.splice.com/")))) second = u;
  }
  return second;
}

std::string plainError(const std::string& text) {
  std::string t = trim(text);
  for (const char* cut : {" Offer the user", " Tell the user", " Ask the user", "\n"})
    if (const size_t p = t.find(cut); p != std::string::npos) t = trim(t.substr(0, p));
  if (starts(t, "Download blocked: ")) {
    t = t.substr(18);
    if (!t.empty()) t[0] = (char)std::toupper((unsigned char)t[0]);
  }
  if (t.size() > 300) t = t.substr(0, t.find_last_of(' ', 300));
  return t;
}

std::string base64url(const void* p, size_t n) {
  static const char* x = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
  const unsigned char* b = (const unsigned char*)p;
  std::string o;
  for (size_t i = 0; i < n; i += 3) {
    const uint32_t v = (uint32_t)b[i] << 16 | (i + 1 < n ? (uint32_t)b[i + 1] << 8 : 0) | (i + 2 < n ? b[i + 2] : 0);
    o += x[v >> 18];
    o += x[(v >> 12) & 63];
    if (i + 1 < n) o += x[(v >> 6) & 63];
    if (i + 2 < n) o += x[v & 63];
  }
  return o;
}

std::string challengeOf(const std::string& verifier) {
  fm::Sha256 h;
  h.update(verifier.data(), verifier.size());
  uint8_t d[32];
  h.digest(d);
  return base64url(d, 32);
}

std::string safeName(const std::string& name) {
  std::string o;
  for (unsigned char c : name) o += c < 32 || std::string("/\\:*?\"<>|").find((char)c) != std::string::npos ? '_' : (char)c;
  while (!o.empty() && (o.front() == '.' || o.front() == ' ')) o.erase(0, 1);
  while (!o.empty() && (o.back() == '.' || o.back() == ' ')) o.pop_back();
  return o.empty() ? "sound.wav" : o;
}

bool soundBytes(const std::string& h) {
  return starts(h, "RIFF") || starts(h, "RF64") || starts(h, "FORM") || starts(h, "fLaC") || starts(h, "ID3") || starts(h, "OggS") ||
         (h.size() > 8 && h.compare(4, 4, "ftyp") == 0) || (h.size() > 1 && (unsigned char)h[0] == 0xff && ((unsigned char)h[1] & 0xe0) == 0xe0);
}

std::string rpcReply(const std::string& body) {
  const std::string t = trim(body);
  if (t.empty() || t[0] == '{') return t;
  // server-sent events: the last event that is an answer (one with an id), not a notice on the way
  std::string out, data;
  size_t i = 0;
  auto event = [&] {
    if (!data.empty()) {
      bool ok = false;
      const Json j = Json::parse(data, &ok);
      if (ok && (j.find("result") || j.find("error"))) out = data;
    }
    data.clear();
  };
  while (i < body.size()) {
    const size_t e = std::min(body.find('\n', i), body.size());
    std::string l = body.substr(i, e - i);
    i = e + 1;
    if (!l.empty() && l.back() == '\r') l.pop_back();
    if (l.empty()) event();
    else if (starts(l, "data:")) { if (!data.empty()) data += '\n'; data += l.substr(l.size() > 5 && l[5] == ' ' ? 6 : 5); }
  }
  event();
  return out;
}

// ------------------------------------------------------------------------------------------------- the client
std::unique_ptr<ai::Http> (*testHttp)() = nullptr;

Client::Client(Setup s) : fS(std::move(s)) {
  if (fS.http) fHttp = fS.http();
  if (fS.keys) fKeys = fS.keys();
  std::ifstream f(u8(fS.index), std::ios::binary);
  const std::string t((std::istreambuf_iterator<char>(f)), {});
  bool ok = false;
  const Json j = Json::parse(t, &ok);
  if (!ok) return;
  for (auto& [id, v] : j.o) {
    Sound q;
    q.uuid = id;
    q.name = v.get("name"); q.pack = v.get("pack"); q.key = v.get("key"); q.type = v.get("type");
    q.tags = v.get("tags"); q.link = v.get("link"); q.path = v.get("path");
    q.bpm = v.getNum("bpm"); q.secs = v.getNum("secs");
    if (!q.path.empty()) fMine[id] = std::move(q);
  }
}

Client::~Client() {
  fQuit = true;
  if (fHttp) fHttp->stop = true;
}

void Client::saveIndex() const {
  Json j = Json::object();
  for (auto& [id, s] : fMine) j.set(id, toJson(s));
  const std::string part = fS.index + ".part";
  std::error_code ec;
  fs::create_directories(u8(fS.index).parent_path(), ec);
  { std::ofstream f(u8(part), std::ios::binary); f << j.dump(true); if (!f) return; }
  fs::rename(u8(part), u8(fS.index), ec);
}

void Client::done(std::function<void()> ui) {
  if (fQuit) return;
  fJobs.post(std::move(ui));
  if (fS.wake) fS.wake();
}

// ---- requests (on a worker)
bool Client::endpoints(std::string& err) {
  if (!fToken.empty()) return true;
  ai::HttpRequest r;
  r.url = "https://mcp.splice.com/.well-known/oauth-authorization-server";
  r.timeoutS = 20;
  const Reply a = fHttp->send(r);
  bool ok = false;
  const Json j = Json::parse(a.body, &ok);
  const std::string au = j.get("authorization_endpoint"), to = j.get("token_endpoint"), re = j.get("registration_endpoint");
  if (a.status != 200 || !ok || !spliceHost(au) || !spliceHost(to) || !spliceHost(re)) {
    err = a.status == 0 ? "Splice cannot be reached" : "Splice's sign-in did not answer as expected";
    return false;
  }
  fAuthorize = au;
  fToken = to;
  fRegister = re;
  return true;
}

bool Client::token(const std::string& form, std::string& err) {
  ai::HttpRequest r;
  r.method = "POST";
  r.url = fToken;
  r.timeoutS = 30;
  r.headers = {{"Content-Type", "application/x-www-form-urlencoded"}, {"Accept", "application/json"}};
  r.body = form + "&client_id=" + urlEncode(fClientId) + "&resource=" + urlEncode(kServer);
  const Reply a = fHttp->send(r);
  bool ok = false;
  const Json j = Json::parse(a.body, &ok);
  const std::string got = j.get("access_token");
  if (a.status != 200 || !ok || got.empty()) {
    err = a.status == 0 ? "Splice cannot be reached" : "Splice did not accept the sign-in";
    if (a.status / 100 == 4) fRefresh.clear();  // it has run out; a network that is away is no reason to forget it
    return false;
  }
  fAccess = got;
  if (const std::string n = j.get("refresh_token"); !n.empty()) fRefresh = n;
  if (fKeys && !fRefresh.empty()) {
    Json k = Json::object();
    k.set("client", Json(fClientId));
    k.set("refresh", Json(fRefresh));
    fKeys->set(kAccount, k.dump());
  }
  return true;
}

bool Client::refresh() {
  if (!fAsked) {
    fAsked = true;
    if (fRefresh.empty() && fKeys) {
      bool ok = false;
      const Json k = Json::parse(fKeys->get(kAccount), &ok);
      if (ok) { fClientId = k.get("client"); fRefresh = k.get("refresh"); }
    }
  }
  std::string err;
  if (fRefresh.empty() || !endpoints(err)) return false;
  return token("grant_type=refresh_token&refresh_token=" + urlEncode(fRefresh), err);
}

Client::Reply Client::rpc(const Json& body) {
  ai::HttpRequest r;
  r.method = "POST";
  r.url = kServer;
  r.timeoutS = 60;
  r.headers = {{"Content-Type", "application/json"}, {"Accept", "application/json, text/event-stream"},
               {"MCP-Protocol-Version", "2025-06-18"}, {"Authorization", "Bearer " + fAccess}};
  if (!fSession.empty()) r.headers.push_back({"Mcp-Session-Id", fSession});
  r.body = body.dump();
  return fHttp->send(r);
}

Client::Call Client::call(const std::string& name, const Json& args) {
  Call c;
  std::lock_guard<std::mutex> l(fNet);
  if (fAccess.empty() && !refresh()) {
    c.signIn = fRefresh.empty();
    c.text = c.signIn ? "Sign in to Splice again" : "Splice cannot be reached";
    return c;
  }
  auto message = [this](const char* method, bool answer) {
    Json m = Json::object();
    m.set("jsonrpc", Json("2.0"));
    if (answer) m.set("id", Json(++fCallNo));
    m.set("method", Json(method));
    return m;
  };
  bool renewed = false, again = false;
  for (int turn = 0; turn < 4; ++turn) {
    Reply a;
    bool greeted = true;  // a session from before needs no greeting
    if (fSession.empty()) {  // the greeting; a server without sessions gives no number and needs no more of it
      Json m = message("initialize", true), p = Json::object(), who = Json::object();
      p.set("protocolVersion", Json("2025-06-18"));
      p.set("capabilities", Json::object());
      who.set("name", Json("Fortuan"));
      who.set("version", Json(FN_DAW_VERSION));
      p.set("clientInfo", who);
      m.set("params", p);
      a = rpc(m);
      greeted = a.status / 100 == 2;
      if (greeted) {
        for (auto& h : a.headers) if (lower(h.first) == "mcp-session-id") fSession = h.second;
        rpc(message("notifications/initialized", false));
      }
    }
    if (greeted) {
      Json m = message("tools/call", true), p = Json::object();
      p.set("name", Json(name));
      p.set("arguments", args);
      m.set("params", p);
      a = rpc(m);
    }
    if (a.status == 401) {
      fAccess.clear();
      fSession.clear();
      if (!renewed && refresh()) { renewed = true; continue; }
      c.signIn = fRefresh.empty() || renewed;
      c.text = c.signIn ? "Sign in to Splice again" : "Splice cannot be reached";
      return c;
    }
    if (a.status == 404 && !fSession.empty() && !again) { fSession.clear(); again = true; continue; }  // the session is over
    if (a.status / 100 != 2) {
      c.text = a.status == 0 ? "Splice cannot be reached" : a.status == 429 ? "Splice asks to wait a moment before the next search" : "Splice answered with an error (" + std::to_string(a.status) + ")";
      return c;
    }
    bool ok = false;
    const Json j = Json::parse(rpcReply(a.body), &ok);
    const Json* res = ok ? j.find("result") : nullptr;
    if (!res) {
      const Json* e = ok ? j.find("error") : nullptr;
      c.text = e && !e->get("message").empty() ? plainError(e->get("message")) : "Splice's answer could not be read";
      return c;
    }
    if (const Json* parts = res->find("content"))
      for (auto& q : parts->a) if (q.get("type") == "text") c.text += (c.text.empty() ? "" : "\n") + q.get("text");
    const Json* bad = res->find("isError");
    c.ok = !(bad && bad->boolean());
    return c;
  }
  c.text = "Splice cannot be reached";
  return c;
}

void Client::tool(const std::string& name, Json args, std::function<void(Call)> then) {
  if (!fHttp) { then({false, false, "This build has no network"}); return; }
  fJobs.run([this, name, args = std::move(args), then = std::move(then)](ai::Jobs::Cancel) -> std::function<void()> {
    if (fQuit) return {};
    Call c = call(name, args);
    done([this, c = std::move(c), then] { if (c.signIn) fSigned = false; then(c); });
    return {};
  });
}

void Client::sounds(const std::string& name, Json args, std::function<void(Found)> then) {
  tool(name, std::move(args), [then = std::move(then)](Call c) {
    Found f;
    if (c.ok) f = parseSounds(c.text);
    else { f.err = plainError(c.text); f.signIn = c.signIn; }
    then(std::move(f));
  });
}

void Client::search(const Query& q, std::function<void(Found)> then) {
  Json a = Json::object();
  a.set("query", Json(q.text));
  if (!q.type.empty()) a.set("type", Json(q.type));
  if (q.bpmMin > 0) a.set("bpm_min", Json(q.bpmMin));
  if (q.bpmMax > 0) a.set("bpm_max", Json(q.bpmMax));
  if (q.page > 1) a.set("page", Json(q.page));
  sounds("describe_a_sound", std::move(a), std::move(then));
}

void Client::similar(const std::string& uuid, std::function<void(Found)> then) {
  Json a = Json::object();
  a.set("asset_uuid", Json(uuid));
  sounds("find_similar_sounds", std::move(a), std::move(then));
}

void Client::goesWith(const std::string& uuid, std::function<void(Found)> then) {
  Json a = Json::object(), v = Json::array();
  v.push(Json(uuid));
  a.set("seed_asset_uuids", v);
  sounds("find_compatible_sounds", std::move(a), std::move(then));
}

void Client::get(const Sound& s, std::function<void(const std::string&, const std::string&)> then) {
  if (const std::string p = pathOf(s); !p.empty()) { then(p, ""); return; }
  auto& waiting = fGetting[s.uuid];  // asked for twice at once: bought and fetched once
  waiting.push_back(std::move(then));
  if (waiting.size() > 1) return;
  auto end = [this, s](const std::string& path, const std::string& err) {
    if (!path.empty()) {
      Sound q = s;
      q.path = path;
      q.fits.clear();
      fMine[s.uuid] = q;
      fByName[lower(s.name)] = path;
      fLocal.insert(fLocal.begin(), q);
      saveIndex();
    }
    auto all = std::move(fGetting[s.uuid]);
    fGetting.erase(s.uuid);
    for (auto& f : all) f(path, err);
  };
  Json a = Json::object();
  a.set("asset_uuid", Json(s.uuid));
  tool("download_asset", std::move(a), [this, s, end](Call c) {
    if (!c.ok) { end("", plainError(c.text)); return; }
    const std::string url = downloadUrl(c.text);
    if (url.empty()) { end("", "Splice sent no file for this sound"); return; }
    fJobs.run([this, s, end, url](ai::Jobs::Cancel) -> std::function<void()> {
      std::string err, path;
      std::error_code ec;
      const fs::path dir = u8(fS.downloads) / u8(safeName(s.pack.empty() ? "Splice" : s.pack));
      fs::create_directories(dir, ec);
      fs::path to = dir / u8(safeName(s.name));
      if (fs::exists(to, ec)) to = dir / u8(s.uuid.substr(0, 8) + " " + safeName(s.name));  // another sound of that name
      const fs::path raw = u8(str(to) + ".new");
      for (int turn = 0; turn < 2 && path.empty() && !fQuit; ++turn) {  // it is paid for: one more try when the line breaks
        const Reply r = fHttp->download(url, str(raw), {});
        if (r.status / 100 != 2) { err = "The file could not be fetched from Splice" + (r.err.empty() ? std::string() : " (" + r.err + ")"); continue; }
        std::ifstream f(raw, std::ios::binary);
        std::string head(16, 0);
        f.read(head.data(), 16);
        head.resize((size_t)f.gcount());
        f.close();
        if (!soundBytes(head)) { err = "What Splice sent is not a sound"; fs::remove(raw, ec); continue; }
        fs::rename(raw, to, ec);
        if (ec) { err = "The file could not be saved in " + str(dir); break; }
        path = str(to);
        err.clear();
      }
      done([end, path, err] { end(path, err); });
      return {};
    });
  });
}

// ------------------------------------------------------------------------------------------------- the sign-in
std::string Client::login() {
  std::string err, auth, client;
  Loopback back;
  if (!back.port()) return "No port could be opened for the sign-in";
  const std::string redirect = "http://127.0.0.1:" + std::to_string(back.port()) + "/callback";
  {
    std::lock_guard<std::mutex> l(fNet);
    if (!endpoints(err)) return err;
    auth = fAuthorize;
    // this copy of Fortuan introduces itself; the port is a new one each time, so it does that each time
    Json j = Json::object(), uris = Json::array(), grants = Json::array(), kinds = Json::array();
    uris.push(Json(redirect));
    grants.push(Json("authorization_code"));
    grants.push(Json("refresh_token"));
    kinds.push(Json("code"));
    j.set("client_name", Json("Fortuan"));
    j.set("redirect_uris", uris);
    j.set("grant_types", grants);
    j.set("response_types", kinds);
    j.set("token_endpoint_auth_method", Json("none"));
    ai::HttpRequest r;
    r.method = "POST";
    r.url = fRegister;
    r.timeoutS = 20;
    r.headers = {{"Content-Type", "application/json"}, {"Accept", "application/json"}};
    r.body = j.dump();
    const Reply a = fHttp->send(r);
    bool ok = false;
    client = Json::parse(a.body, &ok).get("client_id");
    if (a.status / 100 != 2 || client.empty()) return a.status == 0 ? "Splice cannot be reached" : "Splice does not let this program sign in (" + std::to_string(a.status) + ")";
  }
  const std::string verifier = randomText(), state = randomText();
  const std::string url = auth + (auth.find('?') == std::string::npos ? "?" : "&") + "response_type=code&client_id=" + urlEncode(client) + "&redirect_uri=" + urlEncode(redirect) +
                          "&code_challenge=" + challengeOf(verifier) + "&code_challenge_method=S256&state=" + state + "&scope=" + urlEncode("openid offline_access") + "&resource=" + urlEncode(kServer);
  done([this, url] { if (!fS.openUrl || !fS.openUrl(url)) fStop = true; });
  const auto until = std::chrono::steady_clock::now() + std::chrono::minutes(5);
  std::string code;
  while (code.empty()) {
    const double left = std::chrono::duration<double>(until - std::chrono::steady_clock::now()).count();
    const std::string q = left > 0 ? back.wait(left, [this] { return fStop || fQuit; }) : "";
    if (q.empty()) return fStop || fQuit ? "stopped" : "The sign-in took too long";
    if (queryValue(q, "state") != state) continue;  // not the answer to our question
    code = queryValue(q, "code");
    if (code.empty()) return "Splice did not sign you in";
  }
  std::lock_guard<std::mutex> l(fNet);
  fClientId = client;
  fRefresh.clear();
  fSession.clear();
  fAsked = true;
  return token("grant_type=authorization_code&code=" + urlEncode(code) + "&redirect_uri=" + urlEncode(redirect) + "&code_verifier=" + verifier, err) ? "" : err;
}

void Client::signIn(std::function<void(const std::string&)> then) {
  if (fSigning) return;
  if (!fHttp) { then("This build has no network"); return; }
  fSigning = true;
  fStop = false;
  fJobs.run([this, then = std::move(then)](ai::Jobs::Cancel) -> std::function<void()> {
    const std::string err = login();
    done([this, err, then] {
      fSigning = false;
      if (err.empty()) fSigned = true;
      then(err);
    });
    return {};
  });
}

void Client::cancelSignIn() { fStop = true; }

void Client::signOut() {
  fSigned = false;
  fJobs.run([this](ai::Jobs::Cancel) -> std::function<void()> {
    std::lock_guard<std::mutex> l(fNet);
    fAccess.clear();
    fRefresh.clear();
    fSession.clear();
    fAsked = true;
    if (fKeys) fKeys->remove(kAccount);
    return {};
  });
}

// ------------------------------------------------------------------------------------------------- this computer
std::string Client::pathOf(const Sound& s) const {
  std::error_code ec;
  if (!s.path.empty() && fs::exists(u8(s.path), ec)) return s.path;
  if (auto it = fMine.find(s.uuid); it != fMine.end() && fs::exists(u8(it->second.path), ec)) return it->second.path;
  if (auto it = fByName.find(lower(s.name)); it != fByName.end() && fs::exists(u8(it->second), ec)) return it->second;
  return "";
}

void Client::scan(std::function<void()> then) {
  std::vector<Sound> mine;
  for (auto& [id, s] : fMine) mine.push_back(s);
  fJobs.run([this, mine = std::move(mine), folder = fFolder, own = fS.downloads, then = std::move(then)](ai::Jobs::Cancel) -> std::function<void()> {
    struct At { Sound s; fs::file_time_type t; };
    std::vector<At> v;
    std::set<std::string> have;
    std::error_code ec;
    for (auto& s : mine) if (fs::exists(u8(s.path), ec)) { v.push_back({s, fs::last_write_time(u8(s.path), ec)}); have.insert(s.path); }
    for (const std::string& dir : {folder, own}) {
      if (dir.empty()) continue;
      fs::recursive_directory_iterator it(u8(dir), fs::directory_options::skip_permission_denied, ec), end;
      for (; !ec && it != end && v.size() < kMostFiles && !fQuit; it.increment(ec)) {
        std::error_code e2;
        const std::string p = str(it->path());
        if (!it->is_regular_file(e2) || !smp::isAudioFile(p) || str(it->path().filename())[0] == '.' || !have.insert(p).second) continue;
        Sound s;
        s.path = p;
        s.name = str(it->path().filename());
        s.bpm = smp::tempoFromName(s.name);
        // .../packs/<the pack>/...; anywhere else the folder it lies in
        const fs::path rel = it->path().lexically_relative(u8(dir));
        std::vector<std::string> parts;
        for (const auto& q : rel.parent_path()) parts.push_back(str(q));
        for (size_t i = 0; i + 1 < parts.size() && s.pack.empty(); ++i) if (lower(parts[i]) == "packs") s.pack = parts[i + 1];
        if (s.pack.empty() && !parts.empty()) s.pack = parts.back();
        const std::string low = lower(p);
        s.type = low.find("one_shot") != std::string::npos || low.find("oneshot") != std::string::npos || low.find("one-shot") != std::string::npos || low.find("one shot") != std::string::npos ? "oneshot" : low.find("loop") != std::string::npos ? "loop" : "";
        v.push_back({std::move(s), it->last_write_time(e2)});
      }
      ec.clear();
    }
    std::stable_sort(v.begin(), v.end(), [](const At& a, const At& b) { return a.t > b.t; });  // the newest first
    std::vector<Sound> out;
    out.reserve(v.size());
    for (auto& a : v) out.push_back(std::move(a.s));
    done([this, out = std::move(out), then] {
      fLocal = out;
      fByName.clear();
      for (auto& s : fLocal) fByName[lower(s.name)] = s.path;
      then();
    });
    return {};
  });
}

}  // namespace fn::splice
