// Fortuan Native: similar sounds, the listener (see listener.h).
#include "similar/listener.h"

#include <algorithm>
#include <filesystem>
#include <thread>

#include "core/app_core.h"
#include "edits.h"
#include "files/audio.h"
#include "rest/analysis.h"
#include "song/song.h"

namespace fn::sim {
using fm::Value;

namespace {
constexpr int kPadsPerRender = 16;
constexpr double kPadSlot = 4;     // seconds between two pads of one render: a crash has rung out by then
constexpr double kRate = 48000;

Value track(const Value& inst, const std::vector<song::Song::ENote>& notes, double beats) {
  fm::ObjBuilder c, t;
  c.set(fm::key("id"), Value::str("similar"));
  c.set(fm::key("name"), Value::str("Similar"));
  c.set(fm::key("start"), Value::num(0));
  c.set(fm::key("len"), Value::num(beats));
  c.set(fm::key("off"), Value::num(0));
  c.set(fm::key("notes"), song::Song::notesValue(notes));
  t.set(fm::key("id"), Value::str("similar"));
  t.set(fm::key("kind"), Value::str("inst"));
  t.set(fm::key("name"), Value::str("Similar"));
  t.set(fm::key("vol"), Value::num(0.8));
  t.set(fm::key("pan"), Value::num(0));
  t.set(fm::key("mute"), Value::boolean(false));
  t.set(fm::key("solo"), Value::boolean(false));
  t.set(fm::key("fx"), fm::makeArr({}));
  t.set(fm::key("inst"), inst);
  t.set(fm::key("clips"), fm::makeArr({c.build()}));
  return t.build();
}

// the song with nothing but this one track: its tempo and its recordings stay, so a slice pad finds its recording
std::string sceneOf(song::Song& S, const Value& tr) {
  Value s = fm::objWith(S.value(), fm::key("tracks"), fm::makeArr({tr}));
  s = fm::objWith(s, fm::key("mfx"), fm::makeArr({}));
  s = fm::objWith(s, fm::key("master"), Value::num(1));
  return S.sceneJsonOf(s, kRate, S.audioDir());
}

song::Song::ENote note(double s, double l, int p, double v) {
  song::Song::ENote n;
  n.s = s; n.l = l; n.p = p; n.v = v;
  return n;
}

bool steppedAside(const std::string& answer) {
  for (const char* k : {"busy", "cancel", "playing"}) if (answer.find(k) != std::string::npos) return true;
  return false;
}
}  // namespace

Listener::Listener(AppCore& app, Book& book) : fApp(app), fBook(book) {}
Listener::~Listener() { forget(); }

void Listener::forget() {
  fAlive = std::make_shared<int>(0);  // answers that still come find nobody
  fQ.clear();
  fQueued.clear();
  fFlying.clear();
  fWaits.clear();
}

void Listener::want(const std::vector<Sound>& sounds, bool front) {
  std::vector<Sound> add;
  for (auto& s : sounds) {
    if (s.key.empty() || fBook.known(s.key)) continue;
    if (fQueued.count(s.key)) {
      if (!front) continue;
      auto it = std::find_if(fQ.begin(), fQ.end(), [&](const Sound& q) { return q.key == s.key; });
      if (it == fQ.end()) continue;  // in flight already
      add.push_back(*it);
      fQ.erase(it);
      continue;
    }
    fQueued.insert(s.key);
    add.push_back(s);
  }
  if (front) fQ.insert(fQ.begin(), add.begin(), add.end());
  else fQ.insert(fQ.end(), add.begin(), add.end());
  pump();
}

void Listener::when(const std::vector<std::string>& keys, std::function<void()> then) {
  Wait w;
  for (auto& k : keys) if (!k.empty() && !fBook.known(k)) w.keys.push_back(k);
  if (w.keys.empty()) { if (then) then(); return; }
  w.then = std::move(then);
  fWaits.push_back(std::move(w));
}

void Listener::settle() {
  for (size_t i = 0; i < fWaits.size();) {
    auto& k = fWaits[i].keys;
    k.erase(std::remove_if(k.begin(), k.end(), [&](const std::string& x) { return fBook.known(x) || !fQueued.count(x); }), k.end());
    if (!k.empty()) { ++i; continue; }
    auto then = std::move(fWaits[i].then);
    fWaits.erase(fWaits.begin() + (long)i);
    if (then) then();
    i = 0;  // then() may have added or taken waits
  }
}

void Listener::pump() {
  if (!fFlying.empty() || fQ.empty()) return;
  ui::ArrangeScreen* A = fApp.arrangement();
  song::Song* S = A ? A->song() : nullptr;
  if (!S) return;
  if (A->playing() || A->recording()) { if (later) later(1.0); return; }  // never while the song sounds
  const bool pads = !fQ.front().inst.isObj();
  const bool alone = fTried.count(fQ.front().key) > 0;  // it failed in company once: by itself this time
  const int most = alone ? 1 : pads ? kPadsPerRender : std::clamp((int)std::thread::hardware_concurrency() - 2, 1, 6);
  std::vector<Sound> batch;
  for (auto it = fQ.begin(); it != fQ.end() && (int)batch.size() < most;) {
    if (it->inst.isObj() == pads || (!batch.empty() && fTried.count(it->key))) { ++it; continue; }
    batch.push_back(std::move(*it));
    it = fQ.erase(it);
  }
  song::Engine::BounceJob j;
  std::vector<std::string> files;
  const std::string dir = rest::renderDir();
  auto out = [&] { files.push_back(dir + "/similar-" + fm::edits::newId() + ".wav"); return files.back(); };
  auto beat = [&](double sec) { return S->tempo.beatOf(sec); };
  double secs = kListenSecs;
  if (pads) {
    // one kit that holds them all, hit one after the other
    std::vector<Value> kit;
    std::vector<song::Song::ENote> notes;
    for (size_t i = 0; i < batch.size(); ++i) {
      kit.push_back(padWith(Value(), batch[i].pad, "Pad"));
      notes.push_back(note(beat(i * kPadSlot), beat(i * kPadSlot + 0.2) - beat(i * kPadSlot), 36 + (int)i, 0.9));
    }
    secs = batch.size() * kPadSlot;
    fm::ObjBuilder inst;
    inst.set(fm::key("preset"), Value::str("drums"));
    inst.set(fm::key("gain"), Value::num(0.8));
    inst.set(fm::key("pads"), fm::makeArr(std::move(kit)));
    j.scene = sceneOf(*S, track(inst.build(), notes, beat(secs)));
    j.out = out();
  } else {
    for (size_t i = 0; i < batch.size(); ++i) {
      const Sound& s = batch[i];
      std::vector<song::Song::ENote> notes;
      if (s.kit) {
        static const int hits[] = {36, 42, 38, 42, 36, 46, 38, 42};  // kick, hat, snare, hat ...
        for (int h = 0; h < 8; ++h) notes.push_back(note(beat(h * 0.25), beat(h * 0.25 + s.hold) - beat(h * 0.25), hits[h], 0.9));
      } else {
        notes.push_back(note(0, beat(s.hold), s.pitch, 0.9));
      }
      const std::string scene = sceneOf(*S, track(s.inst, notes, beat(secs)));
      if (i == 0) { j.scene = scene; j.out = out(); }
      else j.more.push_back({scene, out(), "[]"});
    }
  }
  j.autoList = "[]";  // none of the song's lanes and modulators
  j.from = 0;
  j.to = beat(secs);
  j.tail = 0.3;
  j.rate = kRate;
  j.background = true;
  fFlying = batch;
  ++renders;
  std::weak_ptr<int> alive = fAlive;
  A->engine().bounce(j, dir, [this, alive, batch = std::move(batch), files, pads](bool ok, std::string answer) mutable {
    if (alive.expired()) { std::error_code ec; for (auto& f : files) std::filesystem::remove(f, ec); return; }
    done(ok, answer, std::move(batch), std::move(files), pads);
  });
}

void Listener::done(bool ok, const std::string& answer, std::vector<Sound> batch, std::vector<std::string> files, bool pads) {
  if (!ok) {
    std::error_code ec;
    for (auto& f : files) std::filesystem::remove(f, ec);
    fFlying.clear();
    const bool aside = steppedAside(answer);
    for (auto it = batch.rbegin(); it != batch.rend(); ++it) {
      if (aside) { fQ.push_front(*it); continue; }  // somebody played: the same again later
      if (fTried.insert(it->key).second) { fQ.push_back(*it); continue; }
      fBook.fail(it->key);
      fQueued.erase(it->key);
    }
    settle();
    if (later) later(aside ? 1.0 : 0.05);
    return;
  }
  std::weak_ptr<int> alive = fAlive;
  // the listening itself is maths: off the UI thread
  rest::background(fApp, [this, alive, batch = std::move(batch), files = std::move(files), pads]() -> std::function<void()> {
    std::vector<Print> got(batch.size());
    std::error_code ec;
    if (pads) {
      files::Pcm a;
      std::string err;
      if (!files.empty() && files::readAudio(files[0], a, err) && a.sr > 0) {
        const size_t slot = (size_t)(kPadSlot * a.sr), len = (size_t)(kListenSecs * a.sr);
        for (size_t i = 0; i < batch.size(); ++i) {
          const size_t from = i * slot;
          if (from >= a.L.size()) break;
          const size_t to = std::min(a.L.size(), from + len);
          std::vector<float> L(a.L.begin() + (long)from, a.L.begin() + (long)to), R;
          if (a.R.size() >= to) R.assign(a.R.begin() + (long)from, a.R.begin() + (long)to);
          got[i] = printOfAudio(L, R, a.sr);
        }
      }
    } else {
      for (size_t i = 0; i < batch.size() && i < files.size(); ++i) {
        files::Pcm a;
        std::string err;
        if (!files::readAudio(files[i], a, err) || a.sr <= 0) continue;
        const size_t len = std::min(a.L.size(), (size_t)(kListenSecs * a.sr));
        a.L.resize(len);
        if (a.R.size() > len) a.R.resize(len);
        got[i] = printOfAudio(a.L, a.R, a.sr);
      }
    }
    for (auto& f : files) std::filesystem::remove(f, ec);
    return [this, alive, batch, got = std::move(got)] {
      if (alive.expired()) return;
      fFlying.clear();
      for (size_t i = 0; i < batch.size(); ++i) {
        if (got[i].ok()) { fBook.put(batch[i].key, got[i]); ++heard; }
        else fBook.fail(batch[i].key);  // silent: nothing to compare
        fQueued.erase(batch[i].key);
      }
      if (onHeard) onHeard();
      settle();
      pump();
    };
  });
}

}  // namespace fn::sim
