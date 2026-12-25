#include "midiwin/sound.h"

#include <cstdio>
#include <filesystem>

#include "frame/store.h"

namespace fn::midiwin {
using frame::Json;

namespace {
bool good(const Json& j) { const Json* o = j.find("ok"); return o && o->boolean(); }
std::string quoted(const std::string& s) { return Json(s).dump(); }
}  // namespace

std::string clockText(double s) {
  const int n = (int)std::lround(std::max(0.0, s));
  char b[24];
  std::snprintf(b, sizeof b, "%d:%02d", n / 60, n % 60);
  return b;
}

void SoundBuffer::forget() {
  fPeaks.clear();
  fFirst = 0;
  fW = 0;
  fLive = false;
  fSeen = -1;
}

void SoundBuffer::start(Source s) {
  if (s == Input && (!microphone || microphone(false) != 1)) s = Off;
  if (s == Off) return;
  fSrc = s;
  apply(true);
}

void SoundBuffer::listen(Source s) {
  if (s == Input && microphone) {
    const int m = microphone(true);
    if (m <= 0) {
      if (notify) notify(m < 0 ? "Fortuan is not allowed to use the microphone. Switch it on in the system's privacy settings, then choose Input again."
                               : "Allow the microphone in the question on the screen, then choose Input again.", m < 0 ? 3 : 2);
      return;
    }
  }
  if (chosen) chosen(s);
  if (s == fSrc) return;
  fSrc = s;
  apply(false);
}

void SoundBuffer::setLength(double sec) {
  sec = std::clamp(sec, 10.0, 600.0);
  if (std::fabs(sec - fSec) < 0.5) return;
  fSec = sec;
  if (fSrc != Off) apply(true);
}

void SoundBuffer::apply(bool quiet) {
  forget();
  fPer = std::max(1, (int)std::lround(fSec * 48000 / 128 / 1000));  // about a thousand peaks across the lane
  if (onChange) onChange();
  if (onSource) onSource();
  if (!send) return;
  const int ask = ++fAsk;  // answers to older lines no longer count
  fBusy = false;
  std::string l = "{\"cmd\":\"retro\",\"sec\":" + std::to_string(fSrc == Off ? 0 : (int)std::lround(fSec)) + ",\"src\":\"" + (fSrc == Input ? "input" : "mix") + "\"";
  if (fSrc == Input && inputArgs) l += inputArgs();
  send(l + "}", [this, ask, quiet](const std::string& a) {
    if (ask != fAsk) return;
    const Json j = Json::parse(a);
    if (good(j) || fSrc == Off) return;
    fSrc = Off;
    if (onChange) onChange();
    if (!quiet && notify) notify("The sound buffer did not start: " + j.get("error", "the sound engine gave no answer") + ".", 3);
  });
}

void SoundBuffer::poll() {
  if (fSrc == Off || fBusy || !send) return;
  fBusy = true;
  const int ask = fAsk;
  // "sec" again: a sound card that changed its rate gets a ring at the new one
  send("{\"cmd\":\"retro\",\"sec\":" + std::to_string((int)std::lround(fSec)) + ",\"since\":" + std::to_string(fFirst + (int64_t)fPeaks.size()) + ",\"per\":" + std::to_string(fPer) + "}",
       [this, ask](const std::string& a) {
         if (ask != fAsk) return;
         fBusy = false;
         const Json j = Json::parse(a);
         if (!good(j)) return;
         const int gen = (int)j.getNum("gen");
         if (gen != fGen) {  // another ring: what was drawn is gone, the next answer brings its start
           fGen = gen;
           const bool had = !fPeaks.empty();
           forget();
           if (had) { if (onChange) onChange(); return; }
         }
         const uint64_t w = (uint64_t)j.getNum("w");
         const bool live = j.find("live") && j.find("live")->boolean(), changed = w != fW || live != fLive;
         fW = w;
         fLive = live;
         fRate = std::max(1.0, j.getNum("rate", 48000));
         const int64_t first = (int64_t)j.getNum("first");
         if (first > fFirst + (int64_t)fPeaks.size()) fPeaks.clear();
         if (fPeaks.empty()) fFirst = first;
         if (const Json* p = j.find("p")) for (const Json& v : p->a) fPeaks.push_back((float)v.num());
         while (fPeaks.size() > 2 && (double)(fPeaks.size() - 2) * step() > fSec) { fPeaks.pop_front(); ++fFirst; }
         if (changed && onChange) onChange();
       });
}

float SoundBuffer::fresh() {
  const int64_t end = fFirst + (int64_t)fPeaks.size();
  float top = 0;
  if (fSeen >= 0) for (int64_t i = std::max(fSeen, fFirst); i < end; ++i) top = std::max(top, peak(i));
  if (end > 0) fSeen = end;  // what the buffer held before the first look is not new
  poll();
  return top;
}

std::vector<SoundPart> SoundBuffer::parts() const {
  std::vector<SoundPart> out;
  const double st = step();
  if (fPeaks.empty() || !(st > 0)) return out;
  float loud = 0;
  for (float p : fPeaks) loud = std::max(loud, p);
  const float quiet = std::max(0.002f, loud * 0.04f);
  const int64_t n = (int64_t)fPeaks.size(), rest = std::max<int64_t>(1, (int64_t)std::ceil(1.0 / st));
  int64_t a = -1, last = -1;
  auto close = [&] {  // one peak of room at each end, inside what the buffer still holds
    const SoundPart p{std::max(oldest(), (double)(fFirst + a - 1) * st), std::min(now(), (double)(fFirst + last + 2) * st)};
    if (p.b - p.a >= 0.1 && p.b > oldest() + 0.05) out.push_back(p);
    a = -1;
  };
  for (int64_t i = 0; i < n; ++i) {
    if (fPeaks[(size_t)i] >= quiet) { if (a < 0) a = i; last = i; }
    else if (a >= 0 && i - last >= rest) close();
  }
  if (a >= 0) close();
  return out;
}

bool SoundBuffer::write(double& a, double& b, std::function<void(const std::string&, uint64_t, const std::string&)> done) {
  auto no = [this](const char* why) { if (notify) notify(why, 0); return false; };
  if (fSrc == Off || !send) return no("Choose Mix or Input first, then keep what you heard.");
  if (a > b) std::swap(a, b);
  a = std::max(a, oldest());
  b = std::min(b, now());
  if (now() <= 0) return no("The sound buffer is still empty.");
  if (b - a < 0.05) return no("That part is too short.");
  static int count = 0;
  const std::string path = (folder ? folder() : std::string(".")) + "/capture-" + std::to_string(++count) + ".wav";
  const uint64_t end = (uint64_t)std::llround(b * fRate), n = (uint64_t)std::llround((b - a) * fRate);
  send("{\"cmd\":\"retro\",\"out\":" + quoted(path) + ",\"n\":" + std::to_string(n) + ",\"end\":" + std::to_string(end) + "}",
       [path, end, done = std::move(done)](const std::string& ans) {
         done(path, end, ans);
         std::error_code ec;
         std::filesystem::remove(path, ec);
       });
  return true;
}

void SoundBuffer::keep(double a, double b, int track, double at) {
  const bool input = fSrc == Input;
  write(a, b, [this, input, track, at](const std::string& path, uint64_t end, const std::string& ans) {
    auto say = [this](const std::string& s, int k) { if (notify) notify(s, k); };
    const Json j = Json::parse(ans);
    const double rate = std::max(1.0, j.getNum("fileRate", 48000)), frames = j.getNum("frames");
    if (!good(j) || frames < 1) { say(good(j) ? "Nothing was left of that part." : "The sound could not be kept: " + j.get("error") + ".", 3); return; }
    Part p;
    p.path = path;
    p.seconds = frames / rate;
    p.ago = (j.getNum("w") - (double)end) / rate + p.seconds;
    if (j.find("beat")) p.beat = j.getNum("beat");
    p.input = input;
    const std::string msg = place ? place(p, track, at) : std::string();
    if (!msg.empty()) say(msg, 1);
  });
}

void SoundBuffer::hear(double a, double b) {
  stopHear();
  const int mine = ++fHear;
  double qa = a, qb = b;
  if (a > b) std::swap(qa, qb);
  qa = std::max(qa, oldest());
  qb = std::min(qb, now());
  write(a, b, [this, mine, qa, qb](const std::string& path, uint64_t, const std::string& ans) {
    if (mine != fHear) return;  // stopped, or another part was asked for meanwhile
    const Json j = Json::parse(ans);
    if (!good(j) || j.getNum("frames") < 1 || !play || !play(path)) { if (notify) notify("That part could not be played.", 3); return; }
    fHa = qa;
    fHb = qb;
    if (onHear) onHear();
  });
}

void SoundBuffer::stopHear() {
  ++fHear;
  if (hearing() && stopPlay) stopPlay();
  fHa = fHb = 0;
}

}  // namespace fn::midiwin
