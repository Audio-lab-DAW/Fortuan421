#include "core/sound_page.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "frame/frame.h"
#include "frame/settings.h"
#include "json.h"

namespace fn {
namespace {
std::string quoted(const std::string& s) {
  std::string o = "\"";
  for (char c : s) { if (c == '"' || c == '\\') o += '\\'; o += c; }
  return o + "\"";
}
std::string num(double v, int digits = 1) {  // 9.9, 48, 44.1
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  std::string s = b;
  if (s.find('.') != std::string::npos) { while (s.back() == '0') s.pop_back(); if (s.back() == '.') s.pop_back(); }
  return s == "-0" ? "0" : s;
}
}  // namespace

SoundPage::SoundPage(ui::ArrangeScreen& a, frame::AppFrame& f, ui::Window& w, std::function<void(bool)> openOutput)
    : fArr(a), fFrame(f), fUi(w), fOpen(std::move(openOutput)) {
  frame::settingChoices()["audio.output"] = {"|System default"};
  frame::settingChoices()["audio.input"] = {"|System default"};
  frame::settingChoices()["audio.outPair"] = {"0|1 + 2"};
  fArr.engine().onDevice = [this](const std::string& l) { event(l); };
  command("audio.refresh", "Look for sound cards again", "device output input refresh", [this] { findDevices(true); });
  command("audio.panic", "Stop all sound", "panic hanging note silence tail", [this] { panic(); });
  command("audio.restartEngine", "Restart the audio engine", "sound reset crackle", [this] { restart(); });
  command("audio.tone", "Test tone on or off", "sine noise sweep speaker check", [this] { toneOn(!fTone); });
  command("audio.measure", "Measure the recording delay", "latency round trip loopback", [this] { measure(); });
  command("audio.useMeasured", "Set the recording delay to what was measured", "latency offset", [this] {
    if (!fHeard) { fUi.notify("Measure the delay first", 0); return; }
    fFrame.prefs.set("audio.recOffset", frame::Json(std::round(fExtra * 10) / 10));
    fUi.notify("Recordings now land " + num(std::fabs(fExtra)) + (fExtra < 0 ? " ms later" : " ms earlier"), 1);
  });
  setLive();
  findDevices(false);
  changed("audio.outPair");
  changed("audio.recOffset");
}

SoundPage::~SoundPage() {
  for (auto& id : fLive) frame::settingLive()[id] = {};
  frame::settingsClosed() = nullptr;
}

void SoundPage::command(const char* id, const char* title, const char* keywords, std::function<void()> run) {
  frame::CommandDef d;
  d.id = id; d.title = title; d.group = "Sound"; d.keywords = keywords; d.run = std::move(run);
  fFrame.cmds.add(std::move(d));
}

void SoundPage::setLive() {
  auto live = [this](const char* id) -> frame::SettingLive& { fLive.push_back(id); return frame::settingLive()[id] = {}; };
  live("audio.nowDevice").value = [this] {
    askNow();  // the page is open: new numbers for the next look
    if (!fNow.known) return std::string("–");
    if (!fNow.open) return std::string("Nothing: no output is open");
    return fNow.device + (fNow.outs > 2 ? ", outputs " + std::to_string(fNow.first) + " + " + std::to_string(fNow.first + 1) : "");
  };
  live("audio.nowRate").value = [this] {
    if (!fNow.open || fNow.rate <= 0) return std::string("–");
    return num(fNow.rate / 1000) + " kHz, " + std::to_string(fNow.buffer) + " samples (" + num(fNow.buffer / fNow.rate * 1000) + " ms)";
  };
  live("audio.nowDelay").value = [this] {
    return fNow.open && fNow.rate > 0 ? num(fNow.latency / fNow.rate * 1000) + " ms" : std::string("–");
  };
  live("audio.nowDrops").value = [this] {
    return !fNow.open ? std::string("–") : fNow.drops == 0 ? std::string("None since the output opened") : std::to_string(fNow.drops) + " since the output opened";
  };
  live("audio.restartEngine").button = [] { return std::string("Restart"); };
  live("audio.panic").button = [] { return std::string("Stop"); };
  live("audio.refresh").button = [] { return std::string("Look"); };
  live("audio.tone").button = [this] { return std::string(fTone ? "Stop" : "Play"); };
  frame::SettingLive& m = live("audio.measure");
  m.button = [this] { return std::string(fMeasuring ? "Listening…" : fHeard ? "Again" : "Measure"); };
  m.hint = [this] { return measureHint(); };
  live("audio.useMeasured").button = [this] { return fHeard ? "Use " + num(fExtra) + " ms" : std::string("Not measured"); };
  frame::settingsClosed() = [this] { if (fTone) toneOn(false); };
}

std::string SoundPage::measureHint() const {
  if (fMeasuring) return "Six short clicks play now…";
  if (!fTrouble.empty()) return fTrouble;
  if (!fMeasured.empty()) return fMeasured;
  return "Plays six short clicks and listens for them: a cable from output to input is exact, a microphone close to the speaker works too";
}

void SoundPage::changed(const std::string& id) {
  auto& p = fFrame.prefs;
  song::Engine& e = fArr.engine();
  if (id == "audio.outPair") e.send("{\"cmd\":\"outpair\",\"pair\":" + std::to_string(std::atoi(p.text(id).c_str())) + "}", nullptr);
  else if (id == "audio.recOffset") e.send("{\"cmd\":\"recoffset\",\"ms\":" + num(p.number(id), 2) + "}", nullptr);
  else if (id == "audio.toneKind" || id == "audio.toneHz" || id == "audio.toneDb") { if (fTone) sendTone(); }
  else if (id == "audio.output") { findDevices(false); fHeard = false; fMeasured.clear(); }  // another card: its own pairs, its own delay
  else if (id == "audio.input" || id == "audio.buffer" || id == "audio.sampleRate") { fHeard = false; fMeasured.clear(); }
}

void SoundPage::findDevices(bool say) {
  fArr.engine().send("{\"cmd\":\"devices\"}", [this, say](const std::string& a) {
    bool ok = false;
    frame::Json j = frame::Json::parse(a, &ok);
    const frame::Json* d = ok ? j.find("devices") : nullptr;
    if (!d) return;
    std::vector<std::string> out = {"|System default"}, in = out, pairs;
    const std::string chosen = fFrame.prefs.text("audio.output");
    int chans = 2;
    for (auto& x : d->a) {
      const std::string uid = x.get("uid"), name = x.get("name", uid);
      const int n = (int)x.getNum("outChannels");
      const frame::Json* def = x.find("defaultOutput");
      if (def && def->boolean()) fDefaultName = name;
      if (uid.empty() || uid.find('|') != std::string::npos) continue;
      if (n > 0) out.push_back(uid + "|" + name);
      if (x.getNum("inChannels") > 0) in.push_back(uid + "|" + name);
      if (n > 2 && (chosen.empty() ? def && def->boolean() : uid == chosen)) chans = n;
    }
    for (int k = 0; k < std::min(32, chans / 2); ++k) pairs.push_back(std::to_string(k) + "|" + std::to_string(2 * k + 1) + " + " + std::to_string(2 * k + 2));
    if (say) fUi.notify(std::to_string(out.size() - 1) + (out.size() == 2 ? " output and " : " outputs and ") + std::to_string(in.size() - 1) + (in.size() == 2 ? " input found" : " inputs found"), 1);
    // a chosen card that is not connected stays in its list by name, so the choice is not lost
    auto keep = [](const std::string& id, std::vector<std::string>& now, const std::string& uid) {
      for (auto& o : now) if (o.substr(0, o.find('|')) == uid) return;
      for (auto& o : frame::settingChoices()[id]) if (o.substr(0, o.find('|')) == uid) {
        static const std::string gone = " (not connected)";
        now.push_back(o.size() > gone.size() && o.compare(o.size() - gone.size(), gone.size(), gone) == 0 ? o : o + gone);
        return;
      }
      now.push_back(uid + "|Not connected");
    };
    keep("audio.output", out, chosen);
    keep("audio.input", in, fFrame.prefs.text("audio.input"));
    keep("audio.outPair", pairs, fFrame.prefs.text("audio.outPair"));
    frame::settingChoices()["audio.output"] = out;
    frame::settingChoices()["audio.input"] = in;
    frame::settingChoices()["audio.outPair"] = pairs;
  });
}

void SoundPage::askNow(std::function<void()> then) {
  const double t = fUi.now();
  if (!then && fAsking && t - fAskT < 3) return;
  fAsking = true;
  fAskT = t;
  fArr.engine().send("{\"cmd\":\"running\"}", [this, then = std::move(then)](const std::string& a) {
    fAsking = false;
    bool ok = false;
    frame::Json j = frame::Json::parse(a, &ok);
    fNow = {};
    fNow.known = true;
    if (ok && j.find("open") && j.find("open")->boolean()) {
      fNow.open = true;
      fNow.device = j.get("device");
      fNow.rate = j.getNum("rate"); fNow.songRate = j.getNum("songRate"); fNow.latency = j.getNum("latencyFrames");
      fNow.buffer = (int)j.getNum("buffer"); fNow.outs = (int)j.getNum("outChannels", 2); fNow.first = (int)j.getNum("outFirst", 1);
      fNow.drops = (long long)j.getNum("overloads");
    }
    if (then) then();
  });
}

void SoundPage::sendTone() {
  auto& p = fFrame.prefs;
  fArr.engine().send("{\"cmd\":\"tone\",\"on\":" + std::string(fTone ? "true" : "false") + ",\"type\":" + quoted(p.text("audio.toneKind")) +
                     ",\"hz\":" + num(std::clamp(p.number("audio.toneHz"), 20.0, 20000.0), 2) + ",\"db\":" + num(std::clamp(p.number("audio.toneDb"), -60.0, 0.0), 2) + "}", nullptr);
}

void SoundPage::toneOn(bool on) {
  fTone = on;
  sendTone();
}

void SoundPage::panic() {
  if (fArr.playing()) fArr.stop();
  if (fTone) toneOn(false);
  fArr.engine().previewStop();
  fArr.engine().send("{\"cmd\":\"stop\",\"hush\":true}", nullptr);
}

void SoundPage::restart() {
  const bool was = fArr.playing();
  const double at = fArr.beatNow();
  if (was) fArr.stop();
  if (fTone) toneOn(false);
  fArr.engine().send("{\"cmd\":\"close\"}", nullptr);
  fOpen(false);
  fArr.soundChanged(true);  // the song goes in fresh
  if (was) fArr.play(at);
  askNow([this] {
    if (fNow.open) fUi.notify("The audio engine started again at " + num(fNow.rate / 1000) + " kHz", 1);
    else fUi.notify("The audio engine did not find an output to play on", 2);
  });
}

void SoundPage::measure() {
  if (fMeasuring) return;
  if (fArr.playing()) fArr.stop();
  if (fTone) toneOn(false);
  fMeasuring = true;
  fHeard = false;
  fMeasured.clear(); fTrouble.clear();
  const std::string in = fFrame.prefs.text("audio.input");
  fArr.engine().send("{\"cmd\":\"roundtrip\"" + (in.empty() ? std::string() : ",\"uid\":" + quoted(in)) + "}", [this](const std::string& a) {
    bool ok = false;
    frame::Json j = frame::Json::parse(a, &ok);
    if (ok && j.find("ok") && j.find("ok")->boolean()) return;  // the result comes as an event in about 4 s
    fMeasuring = false;
    fTrouble = "Not measured: " + (ok ? j.get("error", "the engine did not answer") : std::string("the engine did not answer"));
  });
}

void SoundPage::event(const std::string& l) {
  bool ok = false;
  frame::Json j = frame::Json::parse(l, &ok);
  if (!ok) return;
  const std::string ev = j.get("ev");
  if (ev == "roundtrip") {
    fMeasuring = false;
    if (j.find("ok") && j.find("ok")->boolean()) {
      fHeard = true;
      fExtra = j.getNum("extraMs");
      fMeasured = "Out and back in: " + num(j.getNum("ms")) + " ms. The sound card reports " + num(j.getNum("deviceMs")) + " ms of it, so " + num(fExtra) + " ms is left for the recording delay";
    } else if (j.getNum("level") < 1e-4) {
      fTrouble = "Nothing came in. Check the input device, its cable or microphone, and that this computer lets Fortuan use the microphone";
    } else {
      fTrouble = "Sound came in, but not the clicks (" + j.get("error") + "). Turn the output up or bring the microphone closer, and try again";
    }
  } else if (ev == "devices") {
    findDevices(false);
  } else if (ev == "default-output") {
    findDevices(false);
    if (fFrame.prefs.text("audio.output").empty()) {  // "System default" follows the computer
      fOpen(false);
      const std::string name = j.get("name");
      if (!name.empty()) fUi.notify("Fortuan plays through " + name + " now", 0);
    }
  } else if (ev == "rate") {  // another program changed the sound card's rate: the song is made for the new one
    if (fUi.now() - fFollowT < 2) return;  // never in a loop with a program that sets it back
    askNow([this] {
      if (!fNow.open || fNow.songRate <= 0 || std::fabs(fNow.songRate - fNow.rate) < 0.5) return;
      fFollowT = fUi.now();
      fOpen(false);
    });
  }
}

}  // namespace fn
