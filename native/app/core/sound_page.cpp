#include "core/sound_page.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <sstream>

#include "arrange/arrange.h"
#include "frame/frame.h"
#include "frame/settings.h"
#include "json.h"
#include "song/input_peak.h"
#include "song/song.h"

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
const char* kAuto = "*";  // a part of the Recording setup nobody chose

bool has(const std::string& text, std::initializer_list<const char*> words) {
  std::string l;
  for (char c : text) l += (char)std::tolower((unsigned char)c);
  for (const char* w : words) if (l.find(w) != std::string::npos) return true;
  return false;
}
// the name a card has on both sides and systems: "Speakers (Zoom AMS-24)" and "Zoom AMS-24" both give "zoom ams 24"
std::string core(std::string n) {
  const size_t o = n.rfind('(');
  if (o != std::string::npos && o > 0 && n.back() == ')') n = n.substr(o + 1, n.size() - o - 2);
  std::string r;
  for (unsigned char c : n) {
    if (std::isalnum(c) || c > 127) r += (char)std::tolower(c);
    else if (!r.empty() && r.back() != ' ') r += ' ';
  }
  while (!r.empty() && r.back() == ' ') r.pop_back();
  return r;
}
bool bluetooth(const std::string& transport, const std::string& name) {
  return has(transport, {"bluetooth"}) || has(name, {"airpods", "bluetooth", "hands-free", "handsfree", "soundlink"});
}
bool passesOn(const std::string& transport, const std::string& name) {  // a virtual device: other software in between
  return has(transport, {"virtual", "aggregate"}) || has(name, {"eqmac", "background music", "blackhole", "soundflower", "loopback", "sound link", "vb-audio", "voicemeeter", "krisp"});
}
}  // namespace

SoundPage::SoundPage(ui::ArrangeScreen& a, frame::AppFrame& f, ui::Window& w, std::function<void(bool)> openOutput)
    : fArr(a), fFrame(f), fUi(w), fOpen(std::move(openOutput)) {
  frame::settingChoices()["audio.output"] = {"|System default"};
  frame::settingChoices()["audio.input"] = {"|System default"};
  frame::settingChoices()["audio.outPair"] = {"0|1 + 2"};
  std::vector<std::string> prof = {"|Automatic"};
  for (auto& [id, name] : deviceProfiles()) prof.push_back(id + "|" + name);
  frame::settingChoices()["audio.profile"] = prof;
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
  command("audio.testInput", "Test the input", "microphone level", [this] { testInput(!fTesting); });
  command("audio.normalLevel", "Output: normal level", "safe volume quiet", [this] { normalLevel(); });
  command("audio.setupListen", "Use the Listening setup", "output device", [this] { fFrame.prefs.set("audio.setup", frame::Json("listen")); });
  command("audio.setupRecord", "Use the Recording setup", "input interface", [this] { fFrame.prefs.set("audio.setup", frame::Json("rec")); });
  command("audio.setupAuto", "Fill the Recording setup by itself", "interface", [this] {
    store("rec", {kAuto, kAuto});
    if (fSetup == "rec") setup("rec");
    fUi.notify("The Recording setup: " + nameOf(recording().in, false) + " in, " + nameOf(recording().out, true) + " out", 1);
  });
  command("audio.recommended", "Use the recommended sound card settings", "dac interface buffer", [this] { recommended(); });
  command("audio.volumeFull", "Sound card's own volume at 100 %", "dac loud", [this] { setDeviceVolume(100); });
  fSetup = fFrame.prefs.text("audio.setup");
  setLive();
  findDevices(false, [this] {  // the output the app starts with is no news: it plays at its normal level
    fOn = outputNow();
    if (fFrame.prefs.text("state.audio.known").empty()) for (auto& d : fDevices) if (d.outs > 0) heardBefore(d.uid);
    heardBefore(fOn);
    if (const double v = keptLevel(fOn); v < 0.995) ownLevel(v, 0.05);  // as loud as it was left
    // the Recording setup an armed track chose last time, with nothing armed now
    if (!fArmed && fSetup == "rec" && fFrame.prefs.flag("state.audio.byArming")) setup("listen", true, false);
    checkOutput();
  });
  changed("audio.outPair");
  changed("audio.recOffset");
  if (!f.prefs.isDefault("audio.threads")) changed("audio.threads");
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
    return num(fNow.rate / 1000) + " kHz, " + std::to_string(fNow.buffer) + " samples (" + num(fNow.buffer / fNow.rate * 1000) + " ms)" + (fNow.low ? ", small while you play or record" : "");
  };
  live("audio.nowDelay").value = [this] {
    return fNow.open && fNow.rate > 0 ? num(fNow.latency / fNow.rate * 1000) + " ms" : std::string("–");
  };
  live("audio.nowDrops").value = [this] {
    // the sound was ready, but the device left time out (a late block of Fortuan's own makes it do so too: those are the drops)
    const long long skips = fNow.skips - fNow.drops;
    const std::string own = skips > 0 ? ". The sound device itself skipped " + std::to_string(skips) + (skips == 1 ? " time" : " times") : "";
    return !fNow.open ? std::string("–") : (fNow.drops == 0 ? std::string("None since the output opened") : std::to_string(fNow.drops) + " since the output opened" + (fDropWho.empty() ? "" : ", the last one with " + fDropWho)) + own;
  };
  live("audio.restartEngine").button = [] { return std::string("Restart"); };
  live("audio.panic").button = [] { return std::string("Stop"); };
  live("audio.refresh").button = [] { return std::string("Look"); };
  frame::SettingLive& in = live("audio.testInput");
  in.button = [this] { return std::string(fTesting ? "Stop" : "Test"); };
  in.hint = [this] { return inputHint(); };
  live("audio.tone").button = [this] { return std::string(fTone ? "Stop" : "Play"); };
  frame::SettingLive& m = live("audio.measure");
  m.button = [this] { return std::string(fMeasuring ? "Listening…" : fHeard ? "Again" : "Measure"); };
  m.hint = [this] { return measureHint(); };
  live("audio.normalLevel").button = [this] { return std::string(fLow ? "Normal level" : "It is normal"); };
  live("audio.setupAuto").button = [] { return std::string("Fill"); };
  live("audio.setupUses").value = [this] {
    const bool rec = fSetup == "rec";
    const Pair o = rec ? stored("listen") : recording();
    return std::string(rec ? "Listening: " : "Recording: ") + nameOf(o.out, true) + " out, " + nameOf(o.in, false) + " in";
  };
  live("audio.useMeasured").button = [this] { return fHeard ? "Use " + num(fExtra) + " ms" : std::string("Not measured"); };
  live("audio.deviceIs").value = [this] {
    if (fUi.now() - fLookT > 5) { fLookT = fUi.now(); findDevices(false); }  // the page is open: its rate, volume and owner as they are now
    return whatItIs();
  };
  live("audio.profile").hint = [this] { return tipsText(); };
  live("audio.deviceMode").hint = [this] { return modeText(); };
  frame::SettingLive& rec = live("audio.recommended");
  rec.button = [] { return std::string("Apply"); };
  rec.hint = [this] { return recommendedText(); };
  live("audio.checkDevice").hint = [this] {
    const Device* d = device(outputNow(), true);
    const std::string w = d ? trouble(*d, false) : "";
    return w.empty() ? std::string("Says so once when the sound goes through Bluetooth, another program such as eqMac or BlackHole, or a headset in call mode, and offers a better output") : d->name + " " + w;
  };
  live("audio.buffer").hint = [this] { return bufferText(); };
  live("audio.keepRate").hint = [this] { return rateText(); };
  live("audio.deviceVolume").hint = [this] { return volumeText(); };
  live("audio.volumeFull").button = [this] {
    const Device* d = device(outputNow(), true);
    return std::string(!d || !d->volumeSettable ? "Fixed" : d->volume >= 0.995 ? "It is at 100 %" : "Set 100 %");
  };
  frame::SettingLive& bp = live("audio.bitCheck");
  bp.value = [this] { return bitCheck(nullptr); };
  bp.hint = [this] { std::string w; bitCheck(&w); return w; };
  frame::settingsClosed() = [this] { if (fTone) toneOn(false); if (fTesting) testInput(false); };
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
  if (id == "audio.output" || id == "audio.sampleRate" || id == "audio.keepRate") fLoose = false;
  if (id == "audio.volumeKeys") {
    if (onKeys) onKeys();
    if (p.flag(id) && keysWanted() && askKeys && keysAllowed && !keysAllowed()) askKeys();
  }
  else if (id == "audio.deviceVolume") { if (!fShowing) setDeviceVolume(p.isDefault(id) ? -1 : p.number(id)); }  // a reset: what the device has
  else if (id == "audio.keepRate") {  // on again after another program moved it
    const Device* d = device(outputNow(), true);
    if (p.flag(id) && wantedRate() > 0 && d && d->rate > 0 && std::fabs(d->rate - wantedRate()) > 0.5) fOpen(false);
  }
  else if (id == "audio.setup") { if (!fBusy && p.text(id) != fSetup) setup(p.text(id)); }
  else if (id == "audio.outPair") e.send("{\"cmd\":\"outpair\",\"pair\":" + std::to_string(std::atoi(p.text(id).c_str())) + "}", nullptr);
  else if (id == "audio.threads") e.send("{\"cmd\":\"twobuf\",\"threads\":" + std::to_string(std::atoi(p.text(id).c_str())) + "}", nullptr);
  else if (id == "audio.recOffset") e.send("{\"cmd\":\"recoffset\",\"ms\":" + num(p.number(id), 2) + "}", nullptr);
  else if (id == "audio.toneKind" || id == "audio.toneHz" || id == "audio.toneDb") { if (fTone) sendTone(); }
  else if (id == "audio.output" || id == "audio.input") {  // another card: its own pairs, its own delay
    fHeard = false;
    fMeasured.clear();
    if (id == "audio.output") { fGone.clear(); fUi.dropNote("unplug"); }
    if (id == "audio.input") { fTested.clear(); if (fTesting) testInput(false); }
    if (!fBusy) keepChoice();
    findDevices(false, [this] { checkOutput(); });
  }
  else if (id == "audio.buffer" || id == "audio.sampleRate") { fHeard = false; fMeasured.clear(); }
}

void SoundPage::findDevices(bool say, std::function<void()> then) {
  fArr.engine().send("{\"cmd\":\"devices\"}", [this, say, then = std::move(then)](const std::string& a) {
    bool ok = false;
    frame::Json j = frame::Json::parse(a, &ok);
    const frame::Json* d = ok ? j.find("devices") : nullptr;
    if (!d) return;
    std::vector<std::string> out = {"|System default"}, in = out, pairs;
    const std::string chosen = fFrame.prefs.text("audio.output");
    int chans = 2;
    fDevices.clear();
    for (auto& x : d->a) {
      const std::string uid = x.get("uid"), name = x.get("name", uid);
      const int n = (int)x.getNum("outChannels");
      const frame::Json* def = x.find("defaultOutput");
      const frame::Json* defIn = x.find("defaultInput");
      if (x.getNum("inChannels") > 0) {
        frame::inputChannels()[uid] = (int)x.getNum("inChannels");
        if (defIn && defIn->boolean()) frame::inputChannels()[""] = (int)x.getNum("inChannels");
      }
      Device v;
      v.uid = uid; v.name = name; v.transport = x.get("transport");
      v.outs = n; v.ins = (int)x.getNum("inChannels");
      v.defOut = def && def->boolean(); v.defIn = defIn && defIn->boolean();
      v.pretend = x.find("null") != nullptr;
      v.rate = x.getNum("rate");
      if (v.rate > 0) v.delayMs = (x.getNum("latencyFrames") + x.getNum("safetyOffsetFrames") + x.getNum("streamLatencyFrames") + x.getNum("buffer")) / v.rate * 1000;
      if (const frame::Json* r = x.find("rates")) for (auto& k : r->a) if (k.num() > 0) v.rates.push_back(k.num());
      v.bufMin = (int)x.getNum("bufferMin"); v.bufMax = (int)x.getNum("bufferMax");
      auto yes = [&x](const char* k) { const frame::Json* b = x.find(k); return b && b->boolean(); };
      v.rateSettable = yes("rateSettable");
      v.volumeSettable = yes("volumeSettable");
      v.volume = yes("hasVolume") ? x.getNum("volume", -1) : -1;
      v.owner = (int)x.getNum("hogPid", -1);
      v.wire = x.get("physicalFormat");
      if (uid.empty() || uid.find('|') != std::string::npos) continue;
      fDevices.push_back(v);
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
    {  // the input channels: pairs, then single ones
      auto& n = frame::inputChannels();
      auto it = n.find(fFrame.prefs.text("audio.input"));
      const int c = std::clamp(it == n.end() ? 2 : it->second, 1, 32);
      std::vector<std::string> ch;
      if (c == 1) ch = {"1+2|Input 1"};  // a one-channel microphone: both sides get it
      for (int i = 1; c > 1 && i + 1 <= c; i += 2) ch.push_back(std::to_string(i) + "+" + std::to_string(i + 1) + "|Stereo: inputs " + std::to_string(i) + " + " + std::to_string(i + 1));
      for (int i = 1; c > 1 && i <= c; ++i) ch.push_back(std::to_string(i) + "|Input " + std::to_string(i) + " only");
      keep("audio.inputChannels", ch, fFrame.prefs.text("audio.inputChannels"));
      frame::settingChoices()["audio.inputChannels"] = ch;
    }
    {  // the sample rates: the usual ones, and what the card offers beyond them
      std::vector<double> r = {44100, 48000, 96000};
      const Device* o = device(outputNow(), true);
      if (o) for (double x : o->rates) if (x >= 44100 && x <= 192000) r.push_back(x);
      const double w = std::atof(fFrame.prefs.text("audio.sampleRate").c_str());
      if (w > 0) r.push_back(w);
      std::sort(r.begin(), r.end());
      r.erase(std::unique(r.begin(), r.end()), r.end());
      std::vector<std::string> c = {"auto|Follow the device"};
      for (double x : r) {
        const bool can = !o || o->rates.empty() || std::find(o->rates.begin(), o->rates.end(), x) != o->rates.end();
        c.push_back(num(x, 0) + "|" + num(x / 1000) + " kHz" + (can ? "" : " (not offered by this sound card)"));
      }
      frame::settingChoices()["audio.sampleRate"] = c;
      showVolume(o ? o->volume : -1);
    }
    if (then) then();
    if (onVolume) onVolume();
    if (onKeys) onKeys();
  });
}

// ---- the devices by name, and the two setups

const SoundPage::Device* SoundPage::device(const std::string& uid, bool out) const {
  for (auto& d : fDevices) if ((out ? d.outs : d.ins) > 0 && (uid.empty() ? (out ? d.defOut : d.defIn) : d.uid == uid)) return &d;
  return nullptr;
}

std::string SoundPage::nameOf(const std::string& uid, bool out) const {
  const Device* d = device(uid, out);
  if (uid.empty()) return d ? "the system default (" + d->name + ")" : "the system default";
  return d ? d->name : std::string(out ? "an output" : "an input") + " that is not connected";
}

std::string SoundPage::outputNow() const {
  const std::string want = fFrame.prefs.text("audio.output");
  const Device* d = device(want, true);
  if (!d) d = device("", true);  // the engine falls back to the default
  return d ? d->uid : want;
}

SoundPage::Pair SoundPage::stored(const char* which) const {
  const std::string t = fFrame.prefs.text(std::string("state.audio.") + which);
  const size_t bar = t.find('|');
  if (bar == std::string::npos) return std::string(which) == "rec" ? Pair{kAuto, kAuto} : Pair{};
  return {t.substr(0, bar), t.substr(bar + 1)};
}
void SoundPage::store(const char* which, const Pair& p) { fFrame.prefs.set(std::string("state.audio.") + which, frame::Json(p.out + "|" + p.in)); }

std::string SoundPage::sameCard(const std::string& input) const {
  const Device* i = device(input, false);
  if (!i || input.empty()) return "";
  if (i->outs > 0) return i->uid;  // the Mac: one device for both sides
  for (auto& d : fDevices) if (d.outs > 0 && core(d.name) == core(i->name)) return d.uid;
  return "";
}

SoundPage::Pair SoundPage::recording() const {
  Pair p = stored("rec"), l = fSetup == "rec" ? stored("listen") : Pair{fFrame.prefs.text("audio.output"), fFrame.prefs.text("audio.input")};
  if (p.in == kAuto) {  // an audio interface before anything built in, never Bluetooth or a virtual device
    p.in = l.in;
    int best = 0;
    for (auto& d : fDevices) {
      if (d.ins <= 0) continue;
      int s = (has(d.transport, {"usb", "thunderbolt", "firewire", "pci"}) ? 4 : 0) + (sameCard(d.uid).empty() ? 0 : 2);
      if (has(d.name, {"built-in", "macbook", "imac", "internal", "realtek", "webcam", "camera", "facetime", "array", "headset"}) || has(d.transport, {"built-in"})) s -= 5;
      if (bluetooth(d.transport, d.name) || passesOn(d.transport, d.name)) s -= 8;
      if (s > best) { best = s; p.in = d.uid; }
    }
  }
  if (p.out == kAuto) { p.out = sameCard(p.in); if (p.out.empty()) p.out = l.out; }
  return p;
}

void SoundPage::keepChoice() {
  auto& p = fFrame.prefs;
  const Pair now{p.text("audio.output"), p.text("audio.input")};
  if (fSetup != "rec") { store("listen", now); return; }
  Pair r = stored("rec"), was = recording();  // only the part that was changed by hand is a choice
  if (now.out != was.out) r.out = now.out;
  if (now.in != was.in) r.in = now.in;
  store("rec", r);
}

void SoundPage::setup(const std::string& mode, bool byArming, bool say) {
  auto& p = fFrame.prefs;
  const Pair now{p.text("audio.output"), p.text("audio.input")};
  if (mode != fSetup && fSetup != "rec") store("listen", now);
  const Pair to = mode == "rec" ? recording() : stored("listen");
  fSetup = mode;
  fBusy = true;
  p.set("audio.setup", frame::Json(mode));
  p.set("state.audio.byArming", frame::Json(byArming && mode == "rec"));
  if (to.in != now.in) p.set("audio.input", frame::Json(to.in));
  if (to.out != now.out) p.set("audio.output", frame::Json(to.out));
  fBusy = false;
  if (mode != "rec") fUi.dropNote("setup");
  if (!say || (byArming && to.in == now.in && to.out == now.out)) return;
  if (mode != "rec") { fUi.notify("Listening setup: " + nameOf(to.out, true), 1); return; }
  const std::string t = "Recording setup: from " + nameOf(to.in, false) + ", listening through " + nameOf(to.out, true);
  if (byArming) fUi.notify("setup", t, 1, {{"Back to Listening", [this] { fFrame.prefs.set("audio.setup", frame::Json("listen")); }}}, 7);
  else fUi.notify(t, 1);
}

void SoundPage::armed(bool any) {
  const bool was = fArmed;
  fArmed = any;
  if (any && !was && fSetup != "rec") setup("rec", true);
  else if (!any && fSetup == "rec" && fFrame.prefs.flag("state.audio.byArming")) setup("listen", true);
}

// ---- the input test: its level for 8 seconds, read while the page is on screen

void SoundPage::testInput(bool on) {
  if (on == fTesting) return;
  const bool used = inputInUse && inputInUse();
  fTesting = on;
  if (!on) {
    if (!used) fArr.engine().send("{\"cmd\":\"input\",\"on\":false}", nullptr);
    return;
  }
  fTestT = fUi.now(); fTestPeak = fTestNow = 0;
  fTested.clear();
  auto fail = [this](const std::string& why) { fTesting = false; fTested = "The input did not open: " + why; };
  if (fArr.engine().microphone(true) < 0) { fail("this computer does not let Fortuan use the microphone"); return; }
  if (used) return;
  const std::string uid = fFrame.prefs.text("audio.input");
  fArr.engine().send("{\"cmd\":\"input\",\"on\":true" + (uid.empty() ? std::string() : ",\"uid\":" + quoted(uid)) + "}", [this, fail](const std::string& a) {
    bool ok = false;
    const frame::Json j = frame::Json::parse(a, &ok);
    if (ok && fTesting && j.find("ok") && !j.find("ok")->boolean()) fail(j.get("error"));
  });
}

std::string SoundPage::inputHint() {
  if (!fTesting) return fTested.empty() ? "Shows for 8 seconds how loud it is. Nothing is recorded" : fTested;
  if (fUi.now() - fTestT > 8) {
    testInput(false);
    return fTested = fTestPeak > 0.003 ? "Working: this input hears you. Loudest " + num(20 * std::log10(fTestPeak)) + " dB"
                                       : "No signal: check the cable, the channel, or pick another input";
  }
  fArr.engine().send("{\"cmd\":\"status\"}", [this](const std::string& a) {
    if (!fTesting) return;
    fTestNow = song::inputPeak(song::InReader::Test, frame::Json::parse(a).getNum("inPeak"));
    fTestPeak = std::max(fTestPeak, fTestNow);
  });
  const double db = fTestNow > 1e-5 ? 20 * std::log10(fTestNow) : -100;
  std::string bar;
  for (int k = 0; k < 20; ++k) bar += db > -60 + 3 * k ? "▮" : "▯";
  return bar + (db > -99 ? "  " + num(db, 0) + " dB" : std::string("  silence"));
}

// ---- safe volume: Fortuan's own level at the output; the device's volume is not touched

bool SoundPage::heardBefore(const std::string& uid) {
  if (uid.empty()) return true;
  std::string k = fFrame.prefs.text("state.audio.known");
  if (("\n" + k).find("\n" + uid + "\n") != std::string::npos) return true;
  fFrame.prefs.set("state.audio.known", frame::Json(k + uid + "\n"));
  return false;
}

void SoundPage::opening() {
  const std::string to = outputNow();
  if (fOn.empty() || to.empty() || (to == fOn && fGone.empty())) return;  // the start, or the same device again
  const bool back = to == fGone, isNew = !heardBefore(to) && !back;
  fOn = to;
  auto& p = fFrame.prefs;
  const double level = std::clamp(p.number("audio.newDeviceLevel") / 100, 0.0, 1.0);
  fQuiet = isNew && level < 1;
  fLevel = fQuiet ? level : keptLevel(to);
  fLow = fLevel < 0.995;
  if (fQuiet && volume().bluetooth) keepLevel(to, level);  // and no louder after a restart
  const bool fade = p.flag("audio.fadeIn");
  fUi.dropNote("quiet");
  fArr.engine().send("{\"cmd\":\"outlevel\",\"from\":0,\"level\":" + num(fLevel, 3) + ",\"sec\":" + (fade ? "1.5" : "0.05") + "}", nullptr);
  if (fQuiet) fUi.notify("quiet", nameOf(to, true) + " is new here: it starts at " + num(level * 100) + " %", 0, {{"Normal level", [this] { normalLevel(); }}}, 10);
}

void SoundPage::normalLevel() {
  fUi.dropNote("quiet");
  if (!fLow) return;
  ownLevel(1, 1.5);
  if (onVolume) onVolume();
}

void SoundPage::lost() {
  auto& p = fFrame.prefs;
  const std::string mode = p.text("audio.unplug");
  fGone = fOn;
  if (mode == "keep") { fOpen(false); return; }  // the default output, brought in softly; it says so itself
  if (fArr.playing()) fArr.stop();
  const Device* next = device("", true);
  if (!next) for (auto& d : fDevices) if (d.outs > 0) { next = &d; break; }
  std::vector<ui::Window::NoteButton> b;
  const std::string t = fGoneName + " was unplugged. Playback stopped";
  if (next) b.push_back({"Play through " + next->name, [this, uid = next->uid] { fFrame.prefs.set("audio.output", frame::Json(uid)); }});
  if (mode == "ask") b.push_back({"Wait for it", nullptr});
  fUi.notify("unplug", mode == "wait" ? t + " until it is back" : t, 2, std::move(b), mode == "wait" ? 10 : 0);  // "ask" is a question: it stays
}

void SoundPage::cameBack() {
  fUi.dropNote("unplug");
  fOpen(false);
  fGone.clear();
  fUi.notify(fGoneName + (fArr.playing() ? " is back and plays again" : " is back. Playback stays stopped; press Play when you are ready"), 0);
}

std::string SoundPage::trouble(const Device& d, bool brief) {
  if (d.rate > 0 && d.rate <= 16000) return brief ? "Headset in call mode: music loses its highs" : "runs at " + num(d.rate / 1000) + " kHz, the call mode of a headset while a program uses its microphone: music loses its highs";
  if (bluetooth(d.transport, d.name)) return brief ? "Bluetooth output: about 150 ms delay" : "is Bluetooth, which adds about 150 ms or more";
  if (!d.pretend && passesOn(d.transport, d.name)) return brief ? "The sound goes through other software first" : "passes the sound through other software before it reaches a speaker";
  if (d.delayMs > 40) return brief ? "This output has " + num(d.delayMs, 0) + " ms of delay" : "reports " + num(d.delayMs, 0) + " ms of delay";
  return "";
}

// Bluetooth, other software in between, a headset in call mode, a long delay: one small line, once for each output (call
// mode comes and goes, so it has its own once). Settings > Audio > Check the output device keeps saying it
void SoundPage::checkOutput() {
  if (!fFrame.prefs.flag("audio.checkDevice")) return;
  const Device* d = device(outputNow(), true);
  const std::string w = d ? trouble(*d, true) : "";
  if (w.empty()) return;
  const std::string told = fFrame.prefs.text("state.audio.fine"), id = d->uid + (d->rate > 0 && d->rate <= 16000 ? "|call" : "");
  if (("\n" + told).find("\n" + id + "\n") != std::string::npos) return;
  fFrame.prefs.set("state.audio.fine", frame::Json(told + id + "\n"));
  const Device* better = nullptr;
  for (auto& x : fDevices)
    if (x.outs > 0 && x.uid != d->uid && trouble(x, true).empty() && (!better || (has(better->transport, {"built-in"}) && !has(x.transport, {"built-in", "hdmi", "displayport", "airplay"})))) better = &x;
  std::vector<ui::Window::NoteButton> b;
  if (better) b.push_back({"Use " + better->name, [this, uid = better->uid] { fFrame.prefs.set("audio.output", frame::Json(uid)); }});
  fUi.notify("output", w, 0, std::move(b), 6);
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
      fNow.buffer = (int)j.getNum("buffer"); fNow.low = j.getNum("lowBuffer") > 0; fNow.outs = (int)j.getNum("outChannels", 2); fNow.first = (int)j.getNum("outFirst", 1);
      fNow.drops = (long long)j.getNum("overloads");
      fNow.skips = (long long)j.getNum("deviceSkips");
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
  fArr.engine().hush();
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
    if (const Device* d = device(fOn, true)) fGoneName = d->name;  // its name, while the list still has it
    findDevices(false, [this] {
      const std::string chosen = fFrame.prefs.text("audio.output");
      if (chosen.empty()) return;  // the system default follows the computer
      const bool here = device(chosen, true) != nullptr;
      if (!here && chosen == fOn && fGone.empty()) lost();
      else if (here && chosen == fGone) cameBack();
    });
  } else if (ev == "default-output") {
    findDevices(false, [this] {
      // Linux without a sound server: "default" keeps its name when it goes to another card, and has to be opened again
      if (!fFrame.prefs.text("audio.output").empty() || (outputNow() == fOn && fOn != "default")) return;
      fOpen(false);  // "System default" follows the computer
      if (!fQuiet) fUi.notify("Fortuan plays through " + nameOf(fOn, true) + " now", 0);
      checkOutput();
    });
  } else if (ev == "rate") {  // another program changed the sound card's rate: the song is made for the new one
    rateChanged();
  } else if (ev == "dropout") {
    dropped(j);
  } else if (ev == "volume") {
    const double v = j.getNum("value", -1);
    for (auto& d : fDevices) if (d.outs > 0 && d.uid == outputNow()) d.volume = v;
    showVolume(v);
    if (onVolume) onVolume();
    offerKeys();
  }
}

// the sound had a gap: which track took the longest then. The note comes only when it keeps happening.
void SoundPage::dropped(const frame::Json& j) {
  const std::string id = j.get("track");
  std::string name = id == "master" ? "Master" : "";
  if (fArr.song()) for (auto& t : fArr.song()->tracks) if (t.id == id) name = t.name;
  const int share = (int)j.getNum("share");
  fDropWho = !name.empty() && share >= 15 ? "\xE2\x80\x9C" + name + "\xE2\x80\x9D at " + std::to_string(share) + " %" : "";
  const double now = fUi.now();
  if (now - fDropT > 3) fDrops = 0;
  fDropT = now;
  fDrops += (int)j.getNum("n");
  if (fDrops < 3 || now - fDropNoteT < 60) return;
  fDropNoteT = now;
  if (fDropWho.empty()) fUi.notify("dropout", "The sound drops out: the computer is busy with something else", 0, {}, 8);
  else fUi.notify("dropout", "The sound drops out. The heaviest track is \xE2\x80\x9C" + name + "\xE2\x80\x9D: it needs " + std::to_string(share) + " % of the time" + (j.find("live") && j.find("live")->boolean() ? " while it plays live" : " of one core"), 0, {}, 8);
}

void SoundPage::rateChanged() {
  if (fUi.now() - fFollowT < 2 && wantedRate() <= 0) return;  // never in a loop with a program that sets it back
  askNow([this] {
    if (!fNow.open || fNow.songRate <= 0) return;
    for (auto& d : fDevices) if (d.uid == outputNow()) d.rate = fNow.rate;
    if (std::fabs(fNow.songRate - fNow.rate) < 0.5) return;
    fFollowT = fUi.now();
    const double chosen = std::atof(fFrame.prefs.text("audio.sampleRate").c_str());
    if (chosen > 0 && !fLoose) {
      // set back, but a program that insists wins: the second time within half a minute the song follows it
      const bool insists = fUi.now() - fKeepT < 30;
      fLoose = !fFrame.prefs.flag("audio.keepRate") || insists;
      fKeepT = fUi.now();
      fUi.notify("Another program set the sound card to " + num(fNow.rate / 1000) + " kHz. " +
                     (fLoose ? "Fortuan follows it" : "Fortuan set it back to " + num(chosen / 1000) + " kHz"), 0);
    }
    fOpen(false);
  });
}

// ---- the group "Interface and DAC": the old app's page for sound cards and converters

double SoundPage::wantedRate() const { return fLoose ? 0 : std::atof(fFrame.prefs.text("audio.sampleRate").c_str()); }

const DeviceProfile* SoundPage::known() const {
  const Device* d = device(outputNow(), true);
  const std::string id = fFrame.prefs.text("audio.profile"), key = (d ? d->name : "") + "|" + id;
  if (key != fKnownFor) {  // the names are matched once for each device
    fKnownFor = key;
    fIsKnown = d && deviceProfile(d->name, id, fKnown);
  }
  return fIsKnown ? &fKnown : nullptr;
}

bool SoundPage::interfaceMode() const {
  const std::string m = fFrame.prefs.text("audio.deviceMode");
  if (m == "dac" || m == "int") return m == "int";
  const Device* d = device(outputNow(), true);
  return d && deviceKind(d->name, d->transport, d->ins, d->outs, known()) == DeviceKind::Interface;
}

std::string SoundPage::whatItIs() const {
  const Device* d = device(outputNow(), true);
  if (!d) return "No output found";
  const DeviceProfile* p = known();
  std::string t = p ? p->name : d->name;
  double top = p ? p->maxRate : 0;
  if (!p) for (double r : d->rates) top = std::max(top, r);
  if (top > 0) t += ", up to " + num(top / 1000) + " kHz";
  if (p) t += ", " + std::to_string(p->bits) + " bit";
  if (d->ins > 0) t += ", " + std::to_string(d->ins) + " in";
  t += ", " + std::to_string(d->outs) + " out";
  return d->owner > 0 && !has(d->transport, {"exclusive"}) ? t + ". Another program has taken it for itself" : t;
}

std::string SoundPage::tipsText() const {
  const DeviceProfile* p = known();
  if (!p) return "This sound card is not in the list of known models, so general settings are used. You can choose one yourself";
  std::string t = p->name + ".";
  const Device* d = device(outputNow(), true);
  if (d && d->rate > p->maxRate + 0.5) t += " It runs at " + num(d->rate / 1000) + " kHz, more than this model supports: choose another sample rate.";
  for (auto& s : p->tips) t += " " + s;
  return t;
}

std::string SoundPage::modeText() const {
  const bool in = interfaceMode();
  const Device* d = device(outputNow(), true);
  std::string t;
  if (fFrame.prefs.text("audio.deviceMode") == "auto" && d) {
    const DeviceProfile* p = known();
    const DeviceKind k = deviceKind(d->name, d->transport, d->ins, d->outs, p);
    t = std::string("Automatic chose ") + (in ? "Interface mode" : "DAC mode") + " because this " +
        (p ? "is recognised as " + p->name : k == DeviceKind::Interface ? "device has inputs and outputs" : std::string("looks like ") + deviceKindName(k)) + ". ";
  }
  return t + (in ? "For recording and playing live: short delays" : "For listening and mixing: the steadiest path from the mix to your ears");
}

std::string SoundPage::recommendedText() const {
  return interfaceMode() ? "For Interface mode: a buffer of 128 samples, so you hear yourself with little delay"
                         : "For DAC mode: a steady buffer of 1024 samples, and the sample rate follows the sound card";
}

void SoundPage::recommended() {
  auto& p = fFrame.prefs;
  const bool in = interfaceMode();
  const bool was = fBusy;
  fBusy = true;  // said once, below
  if (!in) p.set("audio.sampleRate", frame::Json("auto"));
  p.set("audio.buffer", frame::Json(in ? "128" : "1024"));
  fBusy = was;
  fUi.notify(in ? "Set for recording: a buffer of 128 samples" : "Set for listening: a steady buffer, the rate follows the sound card", 1);
}

std::string SoundPage::bufferText() const {
  const frame::SettingRow* r = frame::findSetting("audio.buffer");
  const std::string usual = r ? r->hint : std::string();
  const Device* d = device(outputNow(), true);
  const int want = std::atoi(fFrame.prefs.text("audio.buffer").c_str());
  if (!d || d->bufMax <= 0 || want <= 0 || (want >= d->bufMin && want <= d->bufMax)) return usual;
  return d->name + (d->bufMin == d->bufMax ? " has one size here, " + std::to_string(d->bufMax)
                                           : " takes " + std::to_string(d->bufMin) + " to " + std::to_string(d->bufMax)) +
         " samples: it runs with " + std::to_string(std::clamp(want, d->bufMin, d->bufMax));
}

std::string SoundPage::rateText() const {
  const Device* d = device(outputNow(), true);
  std::string t;
  if (d && !d->rates.empty()) {
    for (double r : d->rates) t += (t.empty() ? "It offers " : ", ") + num(r / 1000);
    t += " kHz. ";
  }
  if (d && !d->rateSettable) return t + "The computer's sound settings decide its rate, Fortuan can't change it here";
  if (std::atof(fFrame.prefs.text("audio.sampleRate").c_str()) <= 0) return t + "Matters once you choose a sample rate above; now Fortuan follows the sound card";
  return t + "On: when another program changes the rate, Fortuan sets it back. Off: Fortuan follows the other program";
}

void SoundPage::showVolume(double v) {
  const double shown = v < 0 ? 100 : std::round(v * 100);
  if (fFrame.prefs.number("audio.deviceVolume") == shown) return;
  fShowing = true;
  fFrame.prefs.set("audio.deviceVolume", frame::Json(shown));
  fShowing = false;
}

void SoundPage::setDeviceVolume(double percent) {
  const Device* d = device(outputNow(), true);
  if (!d || !d->volumeSettable || percent < 0) { showVolume(d ? d->volume : -1); return; }
  fHandT = fUi.now();
  // moved by hand: it may get louder than the device has been. The engine glides there and says so when it has arrived
  fArr.engine().send("{\"cmd\":\"volume\",\"value\":" + num(std::clamp(percent / 100, 0.0, 1.0), 3) + ",\"confirm\":true}", nullptr);
}

SoundPage::Volume SoundPage::volume() const {
  const Device* d = device(outputNow(), true);
  const bool bt = d && bluetooth(d->transport, d->name);
  if (d && !bt && d->volumeSettable && d->volume >= 0) return {d->name, d->volume, false, false};
  return {d ? d->name : "No output found", fLevel, true, bt};
}

void SoundPage::setVolume(double v) {
  v = std::clamp(v, 0.0, 1.0);
  if (!volume().own) { setDeviceVolume(v * 100); return; }
  fUi.dropNote("quiet");
  ownLevel(v, 0.05);
}

void SoundPage::ownLevel(double v, double sec) {
  fLevel = v;
  fLow = v < 0.995;  // Settings > Audio offers the normal level again
  if (!fLow) fQuiet = false;
  fArr.engine().send("{\"cmd\":\"outlevel\",\"level\":" + num(v, 4) + ",\"sec\":" + num(sec, 2) + "}", nullptr);
  if (volume().bluetooth) keepLevel(outputNow(), v);
}

// one line per Bluetooth output: its level, a space, its uid
double SoundPage::keptLevel(const std::string& uid) const {
  const Device* d = device(uid, true);
  if (uid.empty() || !d || !bluetooth(d->transport, d->name)) return 1;
  std::istringstream in(fFrame.prefs.text("state.audio.levels"));
  for (std::string l; std::getline(in, l);) {
    const size_t sp = l.find(' ');
    if (sp != std::string::npos && l.substr(sp + 1) == uid) return std::clamp(std::atof(l.c_str()), 0.0, 1.0);
  }
  return 1;
}

void SoundPage::keepLevel(const std::string& uid, double v) {
  if (uid.empty()) return;
  std::string all;
  std::istringstream in(fFrame.prefs.text("state.audio.levels"));
  for (std::string l; std::getline(in, l);) {
    const size_t sp = l.find(' ');
    if (sp != std::string::npos && l.substr(sp + 1) != uid) all += l + "\n";
  }
  if (v < 0.995) all += num(v, 4) + " " + uid + "\n";
  fFrame.prefs.set("state.audio.levels", frame::Json(all));
}

// Only for the output that the computer's keys would move as well: with another one chosen in Fortuan they stay the computer's
bool SoundPage::keysWanted() const {
  const Device* d = device(outputNow(), true);
  return d && d->defOut && bluetooth(d->transport, d->name) && fFrame.prefs.flag("audio.volumeKeys");
}

// 16 steps as the computer's own, on a curve that sounds even; `fine` a quarter of one. Louder than Fortuan's full level is
// the speaker's own volume: the computer gets that key.
bool SoundPage::volumeKey(int dir, bool fine) {
  if (!keysWanted() || dir == 0 || (dir > 0 && fLevel >= 0.995)) return false;
  const double n = fine ? 64 : 16;
  const double pos = std::clamp((std::round(std::cbrt(fLevel) * n) + (dir > 0 ? 1 : -1)) / n, 0.0, 1.0);
  setVolume(pos * pos * pos);
  const double shown = fLevel * 100;
  fUi.notify("level", "Fortuan's volume: " + (shown > 0 && shown < 1 ? std::string("under 1") : num(shown, 0)) + " %", 0, {}, 1.5);
  if (onVolume) onVolume();
  return true;
}

void SoundPage::offerKeys() {
  if (fKeysOffered || !keysWanted() || fUi.now() - fHandT < 3 || !askKeys || !keysAllowed || keysAllowed()) return;
  fKeysOffered = true;
  fUi.notify("keys", "Volume keys without gaps on Bluetooth: allow Fortuan under Accessibility", 0,
             {{"Allow", [this] { askKeys(); }}, {"Don't use the keys", [this] { fFrame.prefs.set("audio.volumeKeys", frame::Json(false)); }}}, 20);
}

std::string SoundPage::volumeText() const {
  const Device* d = device(outputNow(), true);
  if (!d) return "No output found";
  if (!d->volumeSettable) return d->name + " has a fixed level: the computer can't change it. Use the knob on the device";
  if (bluetooth(d->transport, d->name)) return "Moves the volume of " + d->name + " itself. Each change can drop a bit of sound on Bluetooth; the speaker button on the Mixer moves Fortuan's own level without that";
  return "Moves the volume of " + d->name + " itself, not the mix";
}

std::string SoundPage::bitCheck(std::string* why) const {
  const Device* d = device(outputNow(), true);
  std::string no, fine;
  auto row = [&](bool ok, const std::string& t) { std::string& s = ok ? fine : no; s += (s.empty() ? "" : " ") + t; };
  const bool on = fFrame.prefs.flag("audio.bitPerfect");
  row(on, on ? "Nothing is changed after the master." : "Bit-perfect is off, so headroom and the limiter are on the way out (switch it on under Listening).");
  const double m = fArr.song() ? fArr.song()->masterDb : 0;
  row(std::fabs(m) < 0.005, std::fabs(m) < 0.005 ? "The master fader is at 0 dB." : "The master fader is at " + num(m) + " dB, set it to 0.");
  if (fNow.open && fNow.rate > 0) {
    const bool same = fNow.songRate <= 0 || std::fabs(fNow.rate - fNow.songRate) < 0.5;
    row(same, same ? "Song and sound card both run at " + num(fNow.rate / 1000) + " kHz" + (d && !d->wire.empty() ? " (" + d->wire + ")." : ".") : "The sound card runs at " + num(fNow.rate / 1000) + " kHz, the song at " + num(fNow.songRate / 1000) + ".");
  }
  if (d && d->volume >= 0) row(d->volume >= 0.995, d->volume >= 0.995 ? "Its volume is at 100 %." : "Its volume is at " + num(d->volume * 100, 0) + " %, which many converters apply before they convert.");
  else if (d) row(true, "Its level is fixed.");
  if (fLow) row(false, "Fortuan's own level is at " + num(fLevel * 100, 0) + " %.");
  if (why) *why = no + (no.empty() || fine.empty() ? "" : " ") + fine + " Sounds of other programs are mixed in by the computer.";
  return !fNow.open ? "Nothing plays" : no.empty() ? "Yes, as far as Fortuan can check" : "No";
}

}  // namespace fn
