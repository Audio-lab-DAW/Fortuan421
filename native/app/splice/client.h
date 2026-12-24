// Fortuan Native: Splice (Ilja, 24 Dec 2026: "so we can use Splice. Any user that uses Splice can just drag in samples").
// The connection is Splice's own official one, https://mcp.splice.com/mcp (beta; made for AI tools, open to any program that
// speaks MCP over HTTP): the user signs in on splice.com in the web browser, Fortuan never sees the password.
//   - sign-in: OAuth 2.1 with PKCE, the answer comes back to a port of this computer (loopback.h). The refresh token is
//     in the Keychain / Credential Manager, the access token only in memory;
//   - search, sounds like one, sounds that fit one: ten a page, as text that parseSounds reads. Splice sends no sound to
//     listen to before it is bought;
//   - get: buys a sound (one credit, free when the user has it already; needs a paid plan) and saves the file. Never called
//     without a drag or a click of the user;
//   - the sounds that are on this computer already: the Splice app's folder and what Fortuan fetched. No sign-in needed.
// Every request runs on a worker thread; answers come on the UI thread in pump() (AppCore::engineReady).
#pragma once
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "ai/net.h"
#include "frame/json.h"

namespace fn::splice {

struct Sound {
  std::string uuid, name, pack, key, type, tags, link;  // type: "loop", "oneshot"
  std::string fits;        // sounds that fit another: how far it has to be pitched ("+2 semitones")
  double bpm = 0, secs = 0;
  std::string path;        // on this computer; "" = not yet
};

struct Found {
  bool ok = false, more = false;
  bool signIn = false;     // the sign-in has run out
  std::string err;
  int total = 0;
  std::vector<Sound> sounds;
};

struct Query {
  std::string text, type;  // type "" = both
  int bpmMin = 0, bpmMax = 0;
  int page = 1;
};

// ---- the parts, for the tests
Found parseSounds(const std::string& text);
std::string downloadUrl(const std::string& text);     // the file's address in the answer of download_asset, "" = none
std::string plainError(const std::string& text);      // Splice's own words, without the hints for an AI
bool spliceHost(const std::string& url);              // https and splice.com or a part of it
std::string base64url(const void* p, size_t n);
std::string challengeOf(const std::string& verifier); // PKCE, S256
std::string safeName(const std::string& name);        // as a file name on every system
bool soundBytes(const std::string& head);             // the first bytes of a WAV, AIFF, FLAC, MP3, OGG or M4A
std::string rpcReply(const std::string& body);        // the JSON of an answer that may come as an event stream

extern std::unique_ptr<ai::Http> (*testHttp)();        // tests: a stand-in for Splice in the whole app, on every system

struct Setup {
  std::function<std::unique_ptr<ai::Http>()> http;    // null result = no network in this build
  std::function<std::unique_ptr<ai::KeyStore>()> keys;
  std::function<bool(const std::string& url)> openUrl;
  std::function<void()> wake;                         // from a worker: something waits for pump()
  std::string index;                                  // which sound is which file: <settings>/splice.json
  std::string downloads;                              // where fetched sounds go
};

class Client {
 public:
  explicit Client(Setup s);
  ~Client();
  bool available() const { return fHttp != nullptr; }
  // the sign-in. known: it was signed in when the app last ran (asking the Keychain waits until the first request)
  void setKnown(bool on) { fSigned = on; }
  bool signedIn() const { return fSigned; }
  bool signingIn() const { return fSigning; }
  void signIn(std::function<void(const std::string& err)> done);  // opens the web browser; err "" = signed in
  void cancelSignIn();
  void signOut();
  // the shop
  void search(const Query& q, std::function<void(Found)> done);
  void similar(const std::string& uuid, std::function<void(Found)> done);
  void goesWith(const std::string& uuid, std::function<void(Found)> done);
  void get(const Sound& s, std::function<void(const std::string& path, const std::string& err)> done);
  // this computer
  void setFolder(const std::string& dir) { fFolder = dir; }
  const std::string& folder() const { return fFolder; }
  const std::string& downloads() const { return fS.downloads; }
  void scan(std::function<void()> done);
  const std::vector<Sound>& local() const { return fLocal; }
  std::string pathOf(const Sound& s) const;  // "" = not on this computer
  void pump() { fJobs.pump(); }
  bool busy() const { return fJobs.pending(); }
  void finish() { fJobs.wait(); }            // tests

 private:
  struct Call { bool ok = false, signIn = false; std::string text; };
  using Reply = ai::HttpResponse;
  void tool(const std::string& name, frame::Json args, std::function<void(Call)> done);
  void sounds(const std::string& name, frame::Json args, std::function<void(Found)> done);
  // on a worker, fNet held
  Call call(const std::string& name, const frame::Json& args);
  Reply rpc(const frame::Json& body);
  bool refresh();
  bool token(const std::string& form, std::string& err);
  bool endpoints(std::string& err);
  std::string login();
  void done(std::function<void()> ui);       // from a worker
  void saveIndex() const;

  Setup fS;
  std::unique_ptr<ai::Http> fHttp;
  std::unique_ptr<ai::KeyStore> fKeys;
  bool fSigned = false, fSigning = false;
  std::atomic<bool> fStop{false}, fQuit{false};
  std::mutex fNet;                           // one request at a time: the session and the tokens
  std::string fClientId, fAccess, fRefresh, fSession, fAuthorize, fToken, fRegister;
  bool fAsked = false;                       // the Keychain was read
  int fCallNo = 0;
  std::string fFolder;
  std::map<std::string, Sound> fMine;        // by uuid: what Fortuan fetched
  std::vector<Sound> fLocal;
  std::map<std::string, std::string> fByName;  // file name in lower case -> path
  std::map<std::string, std::vector<std::function<void(const std::string&, const std::string&)>>> fGetting;
  ai::Jobs fJobs{2};                         // last: its threads end before the rest goes
};

}  // namespace fn::splice
