// Fortuan Native: how the assistant listens (ear.h).
#include "ai/ear.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>

#include "ai/ai.h"
#include "ai/studio.h"
#include "scene.h"
#include "song/song.h"

namespace fn::ai {

int barOf(double beat) { return (int)std::floor(beat / 4 + 1e-6) + 1; }
double beatSec(const Ear& ear, double beats) { return beats * 60 / ear.bpm; }

void Ear::giveUp(const std::string& why) {
  {
    std::lock_guard<std::mutex> l(fM);
    if (fWhy.empty()) fWhy = why;
    fOff = true;
  }
  fCv.notify_all();
}

void Ear::say(const std::string& t) {
  if (off() || t == fTold) return;
  fTold = t;
  fAi->jobs.post([me = fSelf.lock(), t] { if (me && !me->off()) me->fAi->assistant.progress(t); });
}

Audio Ear::render(const Value& s, const std::vector<std::string>& ids, double from, double to, bool master, double tail) {
  Audio a;
  if (off() || to <= from) return a;
  const Value heard = master ? s : fm::objWith(s, fm::key("mfx"), fm::emptyArr());
  struct Got { bool done = false; std::string wav; };
  auto got = std::make_shared<Got>();
  auto me = fSelf.lock();
  fAi->jobs.post([me, got, heard, ids, from, to, tail] {  // on the UI thread: the engine renders, the sound of the song is not touched
    if (me->off()) return;
    const SongBridge& b = me->fAi->bridge;
    if (b.playing && b.playing()) return me->giveUp("I stopped listening because the song plays. Nothing was changed. Ask again when it is stopped.");
    b.listen(heard, ids, from, to, tail, [me, got](const std::string& wav) {
      {
        std::lock_guard<std::mutex> l(me->fM);
        got->done = true;
        got->wav = wav;
      }
      me->fCv.notify_all();
    });
  });
  {
    std::unique_lock<std::mutex> l(fM);
    while (!got->done && !off()) fCv.wait_for(l, std::chrono::milliseconds(200), [&] { return got->done || off(); });
  }
  if (off()) return a;
  std::string err;
  if (got->wav.empty() || !readWav(got->wav, a, err) || !a.frames()) giveUp("I could not listen to the song: the engine gave no sound" + (err.empty() ? "" : " (" + err + ")") + ". Nothing was changed.");
  std::error_code ec;
  if (!got->wav.empty()) std::filesystem::remove(std::filesystem::u8path(got->wav), ec);
  return a;
}

std::vector<std::string> Ear::sounding(const Edit& e, double from, double to) const {
  bool solo = false;
  for (auto& t : e.tracks) solo = solo || fm::scene::truthy(t.get("solo"));
  std::vector<std::string> out;
  for (size_t i = 0; i < e.tracks.size(); ++i) {
    const Value& t = e.tracks[i];
    if (e.kind((int)i) == "group" || e.kind((int)i) == "return") continue;
    // muted, or in a muted group; with a solo somewhere, only that (or what is in a soloed group)
    bool mute = false, alone = false;
    int at = (int)i;
    for (int deep = 0; at >= 0 && deep < 32; ++deep) {
      mute = mute || fm::scene::truthy(e.tracks[(size_t)at].get("mute"));
      alone = alone || fm::scene::truthy(e.tracks[(size_t)at].get("solo"));
      at = e.track(textOf(e.tracks[(size_t)at].get("grp")));
    }
    if (mute || (solo && !alone)) continue;
    for (auto& c : listOf(t.get("clips"))) {
      const double a = numOf(c.get("start")), b = a + numOf(c.get("len"));
      if (fm::scene::truthy(c.get("mute")) || a >= to - 1e-6 || b <= from + 1e-6) continue;
      out.push_back(e.id((int)i));
      break;
    }
  }
  return out;
}

Ear::Span Ear::busiest(int bars, const std::vector<std::string>& ids) const {
  const Edit e(song);
  const int N = std::max(1, (int)std::ceil(end / 4 - 1e-6));
  std::vector<int> count((size_t)N, 0);
  for (auto& id : sounding(e, 0, end)) {
    if (!ids.empty() && !std::count(ids.begin(), ids.end(), id)) continue;
    std::vector<uint8_t> on((size_t)N, 0);
    for (auto& c : listOf(e.tracks[(size_t)e.track(id)].get("clips"))) {
      if (fm::scene::truthy(c.get("mute"))) continue;
      const double a = numOf(c.get("start")), b = a + numOf(c.get("len"));
      for (int x = std::max(0, (int)std::floor(a / 4)); x < N && x < std::ceil(b / 4 - 1e-6); ++x) on[(size_t)x] = 1;
    }
    for (int x = 0; x < N; ++x) count[(size_t)x] += on[(size_t)x];
  }
  const int need = (int)ids.size();
  if (loop && loopB > loopA) {
    bool there = true;  // for named tracks: only when they play in it
    for (int x = (int)(loopA / 4); x < N && x < std::ceil(loopB / 4 - 1e-6); ++x) there = there && count[(size_t)x] >= need;
    if (there) return {loopA, std::min(loopB, loopA + bars * 4), "the loop range"};
  }
  const int L = std::min(bars, N);
  int best = 0, most = -1;
  for (int i = 0; i + L <= N; ++i) {
    int s = 0;
    for (int j = i; j < i + L; ++j) s += need && count[(size_t)j] >= need ? 2 * need : count[(size_t)j];
    if (s > most) { most = s; best = i; }
  }
  return {best * 4., (best + L) * 4., L == 1 ? "bar " + std::to_string(best + 1) : "bars " + std::to_string(best + 1) + " to " + std::to_string(best + L)};
}

Heard Ear::bus(const Value& s, const Span& at) { return hear(render(s, {}, at.from, at.to, false)); }

std::shared_ptr<const MixHeard> Ear::mix(int bars) {
  const Span w = busiest(bars);
  if (fMix && fMix->from == w.from && fMix->to == w.to) return fMix;
  auto m = std::make_shared<MixHeard>();
  m->from = w.from;
  m->to = w.to;
  m->where = w.where;
  const Edit e(song);
  const std::vector<std::string> ids = sounding(e, w.from, w.to);
  for (size_t i = 0; i < ids.size() && !off(); ++i) {
    const int t = e.track(ids[i]);
    say("Listening… " + e.name(t) + " (" + std::to_string(i + 1) + " of " + std::to_string(ids.size()) + ")");
    Heard h = hear(render(song, {ids[i]}, w.from, w.to, false));
    if (h.silent()) continue;
    h.id = ids[i];
    h.name = e.name(t);
    h.role = roleOf(e.tracks[(size_t)t]);
    if (h.role == "audio" || h.role == "synth")  // the name says nothing, the sound does
      h.role = h.cent < 200 ? "bass" : h.cent > 5500 ? "hats" : h.crest > 15 && h.cent < 1500 ? "drums" : h.role == "audio" ? "other" : "synth";
    m->tracks.push_back(std::move(h));
  }
  say("Listening to the whole mix…");
  m->bus = bus(song, w);
  bool fx = false;
  for (auto& f : listOf(song.get("mfx"))) fx = fx || f.get("on").isNull() || fm::scene::truthy(f.get("on"));
  m->out = fx ? hear(render(song, {}, w.from, w.to, true)) : m->bus;
  m->clash = clashes(m->tracks);
  if (!off()) fMix = m;
  return m;
}

// ---------------------------------------------------------------------------------------------------- Studio
std::string Studio::listen(const std::string& first, std::function<Then(Ear&)> work) {
  song::Song* s = song();
  if (!s) return "Open a song first, then I can listen to it.";
  if (!ai.bridge.listen) return "This build has no sound engine, so I cannot listen here.";
  if (playing()) return "I listen while the song is stopped, so playback stays smooth. Press Stop and ask again.";
  auto ear = std::make_shared<Ear>();
  ear->fSelf = ear;
  ear->fAi = &ai;
  ear->song = s->value();
  ear->bpm = bpm();
  ear->loop = s->loopOn && s->loopB > s->loopA;
  ear->loopA = s->loopA;
  ear->loopB = s->loopB;
  ear->end = 4;
  for (auto& t : s->tracks) for (auto& c : t.clips) ear->end = std::max(ear->end, c.start + c.len);
  if (fMixOf.sameNode(ear->song)) ear->fMix = fMix;
  const Assistant::Answer answer = ai.assistant.later();
  fEar = ear;
  ai.assistant.stopped = [this] { if (auto e = fEar.lock()) e->giveUp("Stopped."); };
  ai.work([this, ear, answer, work](Jobs::Cancel cancel) -> std::function<void()> {
    (void)cancel;
    const Then then = work(*ear);
    return [this, ear, answer, then] {
      const bool off = ear->off();
      if (ear->fMix) { fMix = ear->fMix; fMixOf = ear->song; }
      answer([&]() -> std::string {
        if (off) return ear->fWhy;
        if (!sameSong(ear->song)) return "Another song was opened while I listened, so I changed nothing.";
        return then ? then() : std::string("Done.");
      });
    };
  });
  return first;
}

Studio::~Studio() {
  if (auto e = fEar.lock()) e->giveUp("");  // the app closes while somebody listens
}

bool Studio::sameSong(const Value& was) const {
  song::Song* s = song();
  if (!s) return false;
  if (s->value().sameNode(was)) return true;
  const auto& steps = s->history().undoSteps();
  for (size_t i = steps.size(); i-- > 0;) if (steps[i].before.sameNode(was) || steps[i].after.sameNode(was)) return true;
  return false;
}

void Studio::apply(const Value& was, const Value& want, const std::string& label) {
  const Value live = song()->value();
  commit(live.sameNode(was) ? want : mergeChange(was, want, live), label);
}

}  // namespace fn::ai
