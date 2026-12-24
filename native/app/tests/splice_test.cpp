// Fortuan Native: the Browser's Splice tab, with a stand-in for Splice (nothing here reaches the real one, no plan or credit
// is needed): the texts Splice really sends (taken from its answers on 24 Dec 2026), the whole sign-in with its way back from
// the web browser, a search, a sound bought and placed by dragging it in, and the pictures of the tab.
// Not from the real Splice: the words of a download that went well. Only a blocked one has been seen.
//   fortuan_native_splice_test --out DIR [--theme NAME]     (exit 0 = every check passed)
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/ui/widgets.h"
#include "devices/dock.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "song/song.h"
#include "splice/client.h"
#include "splice/loopback.h"
#include "splice/page.h"

void visit(int port, const std::string& path);  // splice_visit.cpp
namespace fs = std::filesystem;
using namespace fn;
using frame::Json;
using splice::SplicePage;

namespace {
int gFails = 0, gChecks = 0;
std::string gTheme;
std::function<void(const std::string&)> gBrowser;  // what the user does on the page that opens
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}

struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void saveFileDialog(const std::string& s, std::function<void(std::string)> done) override { done(dir + "/" + fs::path(s).filename().string()); }
  std::vector<std::string> opened;  // the web browser
  bool openUrl(const std::string& url) override { opened.push_back(url); if (gBrowser) gBrowser(url); return true; }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

struct App {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  std::string out;
  double now = 0;
  const int W = 1500, H = 1240;
  App(const std::string& o, const std::string& file) : out(o) {
    host.dir = o + "/state";
    app = std::make_unique<AppCore>(host, 0, false);
    if (!gTheme.empty()) app->frame().prefs.set("look.theme", frame::Json(gTheme));
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 2, H * 2, SkColorSpace::MakeSRGB()));
    settle(0.2);
    check(app->openSong(file), "the app opens the song");
    app->frame().session.addRecent(file);
    app->showArrangement(true);
    app->showDevices(true);
    settle(0.4);
  }
  void frame() {
    now += 1 / 60.0;
    if (!app->needsFrame(now)) return;
    app->draw(surf->getCanvas(), W * 2, H * 2, 2, now);
    app->frameDone({2.0, -1, 1000 / 60.0});
  }
  void settle(double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); }
  // Splice's answers are in the page
  void read() { for (int i = 0; i < 4; ++i) { app->spliceClient()->finish(); settle(0.1); } }
  void png(const std::string& n) {
    SkPixmap pm;
    SkFILEWStream f((out + "/" + n).c_str());
    if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  }
  song::Song* song() { return app->arrangement()->song(); }
  ui::ArrangeScreen* arr() { return app->arrangement(); }
  dev::BrowserDrawer* B() { return app->devicesDock()->browser(); }
  SplicePage* page() { return app->splicePage(); }
  void click(SkPoint p, int button = 0, int times = 1) {
    app->pointer({PointerEvent::Move, p.x(), p.y()});
    for (int k = 1; k <= times; ++k) {
      app->pointer({PointerEvent::Down, p.x(), p.y(), button, k, 0});
      app->pointer({PointerEvent::Up, p.x(), p.y(), button, k, 0});
    }
    settle(0.25);
  }
  ui::View* in(ui::View* v, const std::string& label) {
    if (v->hidden()) return nullptr;
    if (v->describe() == label) return v;
    for (auto& k : v->children()) if (ui::View* r = in(k.get(), label)) return r;
    return nullptr;
  }
  ui::View* find(const std::string& label) {
    auto L = app->ui().layers();
    for (size_t i = L.size(); i-- > 0;) if (ui::View* r = in(L[i], label)) return r;
    return nullptr;
  }
  bool pick(const std::string& label) {
    ui::View* v = find(label);
    if (!v) { std::printf("     no \"%s\" open\n", label.c_str()); return false; }
    click({v->winRect().centerX(), v->winRect().centerY()});
    return true;
  }
  bool press(const std::string& label) {
    ui::View* v = in(B(), label);
    if (!v) { std::printf("     no \"%s\" in the Browser\n", label.c_str()); return false; }
    click({v->winRect().centerX(), v->winRect().centerY()});
    return true;
  }
  int row(const std::string& name) { return page()->rowOf(name); }
  SkPoint at(int row) { const SkRect r = page()->rowRect(row); return {r.left() + 150, r.centerY()}; }
  // a row of the page dragged to a place of the window; the mark's text while it hangs there
  std::string drag(int row, SkPoint to, const std::string& pic = "", bool letGo = true) { return dragFrom(at(row), to, pic, letGo); }
  std::string dragFrom(SkPoint a, SkPoint to, const std::string& pic = "", bool letGo = true) {
    app->pointer({PointerEvent::Move, a.x(), a.y()});
    app->pointer({PointerEvent::Down, a.x(), a.y(), 0, 1, 0});
    for (int i = 1; i <= 6; ++i) app->pointer({PointerEvent::Move, a.x() + (to.x() - a.x()) * i / 6, a.y() + (to.y() - a.y()) * i / 6});
    settle(0.15);
    std::string mark;
    for (ui::View* l : app->ui().layers()) if (l->describe().rfind("device drag: ", 0) == 0) mark = l->describe().substr(13);
    if (!pic.empty()) png(pic);
    if (letGo) app->pointer({PointerEvent::Up, to.x(), to.y(), 0, 1, 0});
    settle(0.4);
    return mark;
  }
  // a place on the arrangement: the row of a track (part = 0 its top edge .. 1 its bottom edge) at a beat
  SkPoint spot(int track, float part, double beat) {
    const SkRect t = arr()->timeline()->winRect();
    const auto& V = arr()->view();
    const float y0 = arr()->rowTop(track), y1 = arr()->rowTop(track + 1);
    return {t.left() + (float)((beat - V.x0) * V.ppb), t.top() + y0 + (y1 - y0) * part - V.y0};
  }
};

// the open song: two instruments, an audio track, a return
const char* kHere = R"({"bpm":120,"master":0.8,"mfx":[],"tracks":[
 {"id":"ta","name":"Lead","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],"fx":[]},
 {"id":"tb","name":"Pad","kind":"inst","color":"#4cc9f0","vol":0.8,"pan":0,"inst":{"preset":"pad"},"sends":{},"lanes":[],"clips":[],"fx":[]},
 {"id":"tc","name":"Takes","kind":"audio","color":"#46a758","vol":0.8,"pan":0,"sends":{},"lanes":[],"clips":[],"fx":[]},
 {"id":"rh","name":"Space","kind":"return","color":"#f29bd4","vol":0.8,"pan":0,"sends":{},"lanes":[],"clips":[],"fx":[{"id":"hr","type":"reverb","on":true,"p":{"mix":100}}]}]})";


// ------------------------------------------------------------------------------------------------- Splice's texts
const char* kSearch = R"(## Search results for: "punchy techno kick"
Showing 3 of 7694 total results

### 1. 08_UT2_Kick.wav
Duration: 0.5s | Type: oneshot
**Pack:** Sample Tools by Cr2
**Tags:** drums, kicks, techno, punchy
**Link:** https://splice.com/sounds/sample/abc/08-ut2-kick-wav
**Asset UUID:** 054dbf79-ab71-4419-a021-b136e498d172

### 2. PLX_ATE_140_bass_loop_dirtydeep_Amin.wav
BPM: 140 | Key: a minor | Duration: 1.7s | Type: loop
**Pack:** Parallax
**Tags:** synth, bass, trance
**Link:** https://splice.com/sounds/sample/def/plx-ate-140
**Asset UUID:** 1a53d31f-e89d-4682-a277-1e5448d0d85f

### 3. FX #7. rise__long.wav
BPM: 120 | Key: b | Duration: 13.7s | Type: loop
**Pack:** Risers
**Tags:** fx
**Link:** https://evil.example/splice.com/x
**Asset UUID:** 99999999-e89d-4682-a277-1e5448d0d85f

More results are available: call describe_a_sound again with the same arguments and page=2.
)";
const char* kPage2 = R"(## Search results for: "punchy techno kick"
Showing 1 of 7694 total results

### 4. Second Page Kick.wav
Duration: 0.4s | Type: oneshot
**Pack:** Sample Tools by Cr2
**Tags:** drums
**Link:** https://splice.com/sounds/sample/ghi/second
**Asset UUID:** 22222222-ab71-4419-a021-b136e498d172
)";
const char* kFits = R"(## Sounds that fit with your selection: "08_UT2_Kick.wav"
Best fit first

### 1. Deep Bass.wav
**Fits when pitched +2 semitones** (to d)
BPM: 128 | Key: c minor | Duration: 3.8s | Type: loop
**Pack:** Lows
**Tags:** bass
**Link:** https://splice.com/sounds/sample/jkl/deep
**Asset UUID:** 33333333-ab71-4419-a021-b136e498d172

### 2. Straight Bass.wav
**Fits at its original pitch** (a)
BPM: 128 | Key: a# minor | Duration: 3.8s | Type: loop
**Pack:** Lows
**Tags:** bass
**Link:** https://splice.com/sounds/sample/mno/straight
**Asset UUID:** 44444444-ab71-4419-a021-b136e498d172
)";
const char* kBlocked = "Download blocked: the Sounds+ plan is no longer active. Offer the user a Splice plan to start again: https://splice.com/plans";

// ------------------------------------------------------------------------------------------------- a stand-in for Splice
struct Server {
  std::mutex m;
  std::string redirect, challenge, wrong;  // wrong: the first thing that was not as Splice asks for it
  std::string token = "tok1", refresh = "ref1";
  int tokens = 0, bought = 0, searches = 0, fetched = 0;
  bool plan = true, away = false, badFile = false, revoked = false;
  std::vector<Json> asks;
} gS;

std::string wavBytes(double hz, double secs) {
  const int sr = 44100, n = (int)(sr * secs);
  std::string f;
  auto u32 = [&](uint32_t v) { f.append((const char*)&v, 4); };
  auto u16 = [&](uint16_t v) { f.append((const char*)&v, 2); };
  f += "RIFF"; u32(36 + n * 2); f += "WAVEfmt "; u32(16); u16(1); u16(1); u32(sr); u32(sr * 2); u16(2); u16(16);
  f += "data"; u32(n * 2);
  for (int i = 0; i < n; ++i) u16((uint16_t)(int16_t)(12000 * std::sin(i * hz * 6.283185307 / sr) * std::exp(-3.0 * i / n)));
  return f;
}
void file(const fs::path& p, const std::string& bytes) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary) << bytes;
}

struct FakeSplice : ai::Http {
  static std::string head(const ai::HttpRequest& r, const std::string& n) {
    for (auto& h : r.headers) if (h.first == n) return h.second;
    return "";
  }
  void need(bool ok, const std::string& what) { if (!ok && gS.wrong.empty()) gS.wrong = what; }
  ai::HttpResponse send(const ai::HttpRequest& r) override {
    std::lock_guard<std::mutex> l(gS.m);
    ai::HttpResponse a;
    if (gS.away) { a.err = "offline"; return a; }
    if (r.url.find("splice.com") == std::string::npos) return a;
    a.status = 200;
    bool ok = false;
    if (r.url == "https://mcp.splice.com/.well-known/oauth-authorization-server") {
      a.body = R"({"issuer":"https://mcp.splice.com","authorization_endpoint":"https://mcp.splice.com/oauth/authorize","token_endpoint":"https://mcp.splice.com/oauth/token","registration_endpoint":"https://mcp.splice.com/oauth/register"})";
    } else if (r.url == "https://mcp.splice.com/oauth/register") {
      const Json j = Json::parse(r.body, &ok);
      const Json* u = j.find("redirect_uris");
      need(ok && u && u->a.size() == 1 && j.get("token_endpoint_auth_method") == "none", "registration");
      if (u && !u->a.empty()) gS.redirect = u->a[0].str();
      a.status = 201;
      a.body = R"({"client_id":"client-7"})";
    } else if (r.url == "https://mcp.splice.com/oauth/token") {
      auto q = [&](const char* k) { return splice::queryValue(r.body, k); };
      need(q("client_id") == "client-7" && q("resource") == "https://mcp.splice.com/mcp", "token: client and resource");
      ++gS.tokens;
      if (q("grant_type") == "authorization_code") need(q("code") == "the+code/1" && q("redirect_uri") == gS.redirect && splice::challengeOf(q("code_verifier")) == gS.challenge, "token: code, way back, PKCE");
      else {
        need(q("grant_type") == "refresh_token" && q("refresh_token") == gS.refresh, "token: refresh");
        if (gS.revoked) { a.status = 400; a.body = R"({"error":"invalid_grant"})"; return a; }
        gS.token = "tok" + std::to_string(gS.tokens);
        gS.refresh = "ref" + std::to_string(gS.tokens);
      }
      a.body = "{\"access_token\":\"" + gS.token + "\",\"token_type\":\"Bearer\",\"expires_in\":3600,\"refresh_token\":\"" + gS.refresh + "\"}";
    } else if (r.url == "https://mcp.splice.com/mcp") {
      if (head(r, "Authorization") != "Bearer " + gS.token) { a.status = 401; return a; }
      need(head(r, "Accept").find("text/event-stream") != std::string::npos, "accept");
      const Json j = Json::parse(r.body, &ok);
      const std::string m = j.get("method");
      if (m == "initialize") {
        a.headers.push_back({"mcp-session-id", "s-1"});
        a.body = R"({"jsonrpc":"2.0","id":1,"result":{"protocolVersion":"2025-06-18","capabilities":{}}})";
        return a;
      }
      need(head(r, "Mcp-Session-Id") == "s-1", "session");
      if (m == "notifications/initialized") { a.status = 202; return a; }
      const Json* p = j.find("params");
      const Json* args = p ? p->find("arguments") : nullptr;
      need(m == "tools/call" && args, "call");
      if (!args) return a;
      const std::string t = p->get("name");
      std::string text;
      bool bad = false;
      gS.asks.push_back(*args);
      if (t == "describe_a_sound") { ++gS.searches; text = args->getNum("page") == 2 ? kPage2 : kSearch; }
      else if (t == "find_compatible_sounds") text = kFits;
      else if (t == "download_asset") {
        if (!gS.plan) { bad = true; text = kBlocked; }
        else { ++gS.bought; text = "Downloaded 08_UT2_Kick.wav.\nURL: https://spliceproduction.s3.amazonaws.com/x/08.wav?X-Amz-Signature=ab12&X-Amz-Expires=900"; }
      }
      Json part = Json::object(), parts = Json::array(), res = Json::object(), all = Json::object();
      part.set("type", Json("text"));
      part.set("text", Json(text));
      parts.push(part);
      res.set("content", parts);
      res.set("isError", Json(bad));
      all.set("jsonrpc", Json("2.0"));
      all.set("id", Json(2));
      all.set("result", res);
      a.body = "event: message\r\ndata: {\"jsonrpc\":\"2.0\",\"method\":\"notifications/progress\"}\r\n\r\nevent: message\r\ndata: " + all.dump() + "\r\n\r\n";
    } else a.status = 404;
    return a;
  }
  ai::HttpResponse download(const std::string& url, const std::string& path, const std::function<void(int64_t, int64_t)>&) override {
    std::lock_guard<std::mutex> l(gS.m);
    ai::HttpResponse a;
    ++gS.fetched;
    need(url == "https://spliceproduction.s3.amazonaws.com/x/08.wav?X-Amz-Signature=ab12&X-Amz-Expires=900", "download address: " + url);
    a.status = 200;
    std::ofstream(fs::path(std::u8string(path.begin(), path.end())), std::ios::binary) << (gS.badFile ? std::string("<html>expired</html>") : wavBytes(60, 0.5));
    return a;
  }
};
std::unique_ptr<ai::Http> fake() { return std::make_unique<FakeSplice>(); }

// the user signs in: first a stray request and an answer with a wrong state, which must not count
std::thread gVisit;
void signsIn(const std::string& url) {
  const std::string q = url.substr(url.find('?') + 1), back = splice::queryValue(q, "redirect_uri"), state = splice::queryValue(q, "state");
  { std::lock_guard<std::mutex> l(gS.m); gS.challenge = splice::queryValue(q, "code_challenge"); }
  check(url.rfind("https://mcp.splice.com/oauth/authorize?", 0) == 0 && splice::queryValue(q, "code_challenge_method") == "S256" && back.rfind("http://127.0.0.1:", 0) == 0, "the web browser opens Splice's own sign-in page");
  const int port = std::atoi(back.c_str() + 17);
  if (gVisit.joinable()) gVisit.join();
  gVisit = std::thread([port, state] {
    visit(port, "/favicon.ico");
    visit(port, "/callback?code=stolen&state=wrong");
    visit(port, "/callback?code=the%2Bcode%2F1&state=" + state);
  });
}

void parts() {
  const splice::Found f = splice::parseSounds(kSearch);
  check(f.sounds.size() == 3 && f.total == 7694 && f.more, "a page of results is read");
  if (f.sounds.size() == 3) {
    const splice::Sound &a = f.sounds[0], &b = f.sounds[1], &c = f.sounds[2];
    check(a.name == "08_UT2_Kick.wav" && a.type == "oneshot" && a.secs == 0.5 && a.bpm == 0 && a.key.empty() && a.pack == "Sample Tools by Cr2", "a one-shot without tempo and key");
    check(b.bpm == 140 && b.key == "A minor" && b.type == "loop" && b.tags == "synth, bass, trance" && b.uuid == "1a53d31f-e89d-4682-a277-1e5448d0d85f", "a loop with both");
    check(c.name == "FX #7. rise__long.wav" && c.key == "B" && c.link.empty(), "a name with # and dots; a link that is not Splice's is left out");
  }
  const splice::Found g = splice::parseSounds(kFits);
  check(g.sounds.size() == 2 && g.sounds[0].fits == "+2 semitones" && g.sounds[1].fits == "as it is" && g.sounds[1].key == "A# minor" && !g.more, "sounds that fit say how far to pitch them");
  check(splice::parseSounds("").sounds.empty() && splice::parseSounds("### 1. x\nno id").sounds.empty(), "rubbish gives no sounds");
  check(splice::downloadUrl(kBlocked).empty(), "the plans page is not taken for the file");
  check(splice::downloadUrl("Get it [here](https://cdn.example.com/a.wav?Signature=x). More: https://splice.com/plans") == "https://cdn.example.com/a.wav?Signature=x", "the file's address out of a sentence");
  check(splice::plainError(kBlocked) == "The Sounds+ plan is no longer active.", "a blocked download in plain words");
  check(splice::spliceHost("https://mcp.splice.com/x") && !splice::spliceHost("http://splice.com") && !splice::spliceHost("https://splice.com.evil.org/") && !splice::spliceHost("https://notsplice.com") && !splice::spliceHost("https://splice.com@evil.org/"), "only Splice's own https pages");
  check(splice::challengeOf("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk") == "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM", "PKCE as in RFC 7636");
  check(splice::safeName("../a/b:c?.wav") == "_a_b_c_.wav" && splice::safeName("..") == "sound.wav", "file names are safe on every system");
  check(splice::queryValue("a=1&b=x%20y%2", "b") == "x y%2" && splice::queryValue("a=%41", "a") == "A" && splice::urlEncode("a b/ü") == "a%20b%2F%C3%BC", "addresses are coded and read");
  check(splice::rpcReply("data: {\"id\":1,\"result\":{}}") == "{\"id\":1,\"result\":{}}", "an event stream without its last empty line");
}

void whole(const std::string& out) {
  const fs::path disk = fs::absolute(fs::path(out) / "Splice");
  fs::remove_all(disk);
  file(disk / "sounds" / "packs" / "House Tools" / "Loops" / "HT_124_drum_loop.wav", wavBytes(100, 1));
  file(disk / "sounds" / "packs" / "House Tools" / "One_Shots" / "HT_clap.wav", wavBytes(900, 0.3));
  file(disk / "sounds" / "packs" / "Deep Keys" / "DK_pad_Cmin.wav", wavBytes(220, 1));
  song::Song s0;
  fm::Value v;
  std::string err;
  check(fm::json::read(kHere, v, err), "a test song reads");
  s0.openValue(v, "");
  check(s0.save(out + "/here.421", err), "and saves " + err);

  splice::testHttp = fake;
  gBrowser = signsIn;
  App a(out, out + "/here.421");
  SplicePage* P = a.page();
  check(P != nullptr, "the app has the Splice page");
  if (!P) return;
  // what comes in goes to the test's own folder, not to the user's Music folder
  check(a.app->spliceClient()->downloads().rfind(fs::absolute(out).string(), 0) == 0, "the test saves in its own folder: " + a.app->spliceClient()->downloads());
  a.app->spliceClient()->setFolder(disk.string());
  a.app->devicesDock()->openBrowser(true);
  a.settle();
  check(a.press("Splice") && a.B()->tab() == dev::BrowserDrawer::Splice && !P->hidden(), "the Browser has a Splice tab");
  a.read();
  a.png("01-signed-out.png");

  // ---- the sounds that are here, without a sign-in
  a.press("On this computer");
  a.read();
  check(P->sounds().size() == 3 && a.row("HT_124_drum_loop.wav") >= 0, "the Splice app's sounds are listed without a sign-in");
  if (const int r = a.row("HT_124_drum_loop.wav"); r >= 0) check(P->sounds()[(size_t)r].bpm == 124 && P->sounds()[(size_t)r].pack == "House Tools" && P->sounds()[(size_t)r].type == "loop", "with tempo, pack and kind");
  a.png("02-this-computer.png");
  P->setQuery("clap house");
  a.settle();
  check(P->sounds().size() == 1 && a.row("HT_clap.wav") == 0, "the search looks at names and packs");
  int clips = (int)a.song()->tracks[2].clips.size();
  std::string mark = a.drag(0, a.spot(2, 0.5f, 4));
  check((int)a.song()->tracks[2].clips.size() == clips + 1 && mark.find("credit") == std::string::npos, "a sound that is here is dragged onto a track: " + mark);
  P->setQuery("");
  check(gS.tokens == 0 && gS.searches == 0, "nothing was asked of Splice for that");

  // ---- the sign-in
  a.press("On Splice");
  a.press("Sign in to Splice");
  for (int i = 0; i < 200 && !a.app->spliceClient()->signedIn(); ++i) { a.app->engineReady(); a.settle(0.02); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
  if (gVisit.joinable()) gVisit.join();
  check(a.app->spliceClient()->signedIn(), "the sign-in comes back from the web browser");
  a.settle();
  a.png("03-signed-in.png");

  // ---- the search
  P->setQuery("punchy techno kick");
  a.read();
  check(P->sounds().size() == 3 && P->note() == "Show more (7,694 found)", "a search lists what Splice found: " + P->note());
  a.png("04-search.png");
  if (P->sounds().size() != 3) return;
  const SkRect last = P->rowRect(3);
  a.click({last.left() + 60, last.centerY()});
  a.read();
  check(P->sounds().size() == 4 && a.row("Second Page Kick.wav") == 3 && P->note().empty(), "Show more brings the next page");
  a.press("At song tempo");
  a.read();
  check(!gS.asks.empty() && gS.asks.back().getNum("bpm_min") == 117 && gS.asks.back().getNum("bpm_max") == 123 && gS.asks.back().get("type") == "loop", "At song tempo asks for loops at 117 to 123 BPM");
  a.press("At song tempo");
  a.read();

  // ---- a click and a double-click never buy
  a.click(a.at(0), 0, 2);
  a.read();
  check(gS.bought == 0, "a double-click on a sound that is not here buys nothing");
  const SkRect r0 = P->rowRect(0);
  const size_t pages = a.host.opened.size();
  gBrowser = nullptr;
  a.click({r0.right() - 14, r0.centerY()});
  check(a.host.opened.size() == pages + 1 && a.host.opened.back() == "https://splice.com/sounds/sample/abc/08-ut2-kick-wav", "the headphones open it on splice.com");

  // ---- dragged in: asked first, bought, saved, placed
  clips = (int)a.song()->tracks[2].clips.size();
  mark = a.drag(0, a.spot(2, 0.5f, 8), "05-drag.png");
  check(mark.find("1 credit") != std::string::npos && mark.find("on Takes") != std::string::npos, "the mark says what it costs and where it lands: " + mark);
  a.png("06-ask.png");
  check(gS.bought == 0 && a.find("Get it") != nullptr, "the drop asks before it uses a credit");
  a.pick("Cancel");
  a.read();
  check(gS.bought == 0 && (int)a.song()->tracks[2].clips.size() == clips, "Cancel leaves everything as it was");
  a.drag(0, a.spot(2, 0.5f, 8));
  a.pick("Get it");
  a.read();
  check(gS.bought == 1 && (int)a.song()->tracks[2].clips.size() == clips + 1, "Get it buys the sound once and places it on the track");
  if ((int)a.song()->tracks[2].clips.size() == clips + 1) {
    double start = -1;
    for (auto& c : a.song()->tracks[2].clips) if (c.name.find("08_UT2_Kick") != std::string::npos) start = c.start;
    check(std::fabs(start - 8) < 0.3, "at the beat where it was let go: " + std::to_string(start));
  }
  const std::string saved = a.app->spliceClient()->pathOf(P->sounds()[0]);
  check(!saved.empty() && fs::exists(saved) && saved.find("Sample Tools by Cr2") != std::string::npos, "the file is kept in its pack's folder: " + saved);
  a.png("07-placed.png");
  a.drag(0, a.spot(0, 0.5f, 0));
  a.read();
  check(gS.bought == 1 && a.song()->tracks.size() == 5, "a second drag takes the file that is here; on an instrument it gets an audio track");

  // ---- a plan that has ended, a file that is none, a network that is away
  gS.plan = false;
  const size_t tracks = a.song()->tracks.size();
  a.drag(1, a.spot(0, 0.5f, 0));
  a.pick("Get it");
  a.read();
  a.png("08-no-plan.png");
  check(gS.bought == 1 && a.song()->tracks.size() == tracks, "without a plan nothing is placed");
  gS.plan = true;
  gS.badFile = true;
  a.drag(1, a.spot(0, 0.5f, 0));
  a.pick("Always get, don't ask");
  a.read();
  check(a.song()->tracks.size() == tracks && a.app->spliceClient()->pathOf(P->sounds()[1]).empty(), "a file that is no sound is not kept");
  gS.badFile = false;
  a.drag(1, a.spot(0, 0.5f, 0));
  a.read();
  check(a.song()->tracks.size() == tracks + 1, "once told not to ask it comes in on the drop");
  gS.away = true;
  P->setQuery("something else");
  a.read();
  check(P->note() == "Splice cannot be reached. Click to try again" && a.app->spliceClient()->signedIn(), "without a network it says so and stays signed in: " + P->note());
  gS.away = false;

  // ---- the token runs out: renewed without a word
  P->setQuery("punchy techno kick");
  a.read();
  { std::lock_guard<std::mutex> l(gS.m); gS.token = "gone"; }
  const int tokens = gS.tokens;
  P->setQuery("punchy techno kicks");
  a.read();
  check(P->sounds().size() == 3 && gS.tokens == tokens + 1, "a token that ran out is renewed");

  // ---- what goes with it
  a.click(a.at(0), 1);
  check(a.pick("Goes with this"), "the menu has Goes with this");
  a.read();
  check(P->sounds().size() == 2 && P->sounds()[0].fits == "+2 semitones", "sounds that go with it");
  a.png("09-goes-with.png");

  // ---- the sign-in has ended for good
  { std::lock_guard<std::mutex> l(gS.m); gS.token = "gone"; gS.revoked = true; }
  P->setQuery("kick");
  a.read();
  check(!a.app->spliceClient()->signedIn() && a.in(a.B(), "Sign in to Splice"), "a sign-in that has ended asks for a new one");
  a.png("10-signed-out-again.png");
  check(gS.wrong.empty(), "every request was as Splice asks for it " + gS.wrong);
  a.app->frame().prefs.save();
}
}  // namespace

int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  std::string out = "splice-out";
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--out" && i + 1 < argc) out = argv[++i];
    else if (std::string(argv[i]) == "--theme" && i + 1 < argc) gTheme = argv[++i];
  }
  out = fs::absolute(out).string();
  fs::remove_all(out + "/state");
  fs::remove_all(out + "/home");
  fs::create_directories(out + "/state");
  fs::create_directories(out + "/home");
#ifdef _WIN32
  _putenv_s("USERPROFILE", (out + "/home").c_str());
  _putenv_s("HOME", (out + "/home").c_str());
#else
  setenv("HOME", (out + "/home").c_str(), 1);
#endif
  parts();
  whole(out);
  if (gVisit.joinable()) gVisit.join();
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
