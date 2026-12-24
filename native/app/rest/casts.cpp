// Fortuan Native: Ballistic's casts in the song (casts.h).
#include "rest/casts.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <memory>
#include <utility>

#include "arrange/arrange.h"
#include "cmds/more_commands.h"
#include "devices/dock.h"
#include "edits.h"
#include "files/files.h"
#include "rest/analysis.h"
#include "rest/rest.h"
#include "rest/rest_util.h"

namespace fn::rest {
namespace fs = std::filesystem;
namespace cast = dev::cast;
using fm::Value;

namespace {
// what is being listened to for an oscillator (track id, osc), and how many at once
std::map<std::pair<std::string, int>, int>& atWork() {
  static std::map<std::pair<std::string, int>, int> m;
  return m;
}

std::string fileStem(const std::string& path) {
  const auto u = fs::u8path(path).stem().u8string();
  return std::string(u.begin(), u.end());
}

bool ballistic(song::Song* S, const std::string& track, int* at = nullptr) {
  const int t = S ? S->trackIndex(track) : -1;
  if (at) *at = t;
  return t >= 0 && S->trackValue(t).get("inst").get("preset").str() == "venom";
}
}  // namespace

bool listening(const std::string& track, int osc) {
  auto it = atWork().find({track, osc});
  return it != atWork().end() && it->second > 0;
}

void listenToSound(AppCore& app, CastSource from, cast::Settings how, std::function<void(CastMade)> done, std::function<void()> failed) {
  AppCore* ap = &app;
  song::Song* S = songOf(app);
  if (!S) { needSong(app); if (failed) failed(); return; }
  if (!from.audio.empty()) {
    from.file = S->wavPath(from.audio);
    if (from.name.empty() && app.devicesDock()->samples) for (auto& [id, name] : app.devicesDock()->samples()) if (id == from.audio) from.name = name;
  } else if (from.name.empty()) from.name = fileStem(from.file);
  // opened another song meanwhile: its tracks and its audio are not the ones that asked
  const std::string home = S->audioDir();
  background(app, [ap, from = std::move(from), how, done = std::move(done), failed = std::move(failed), home]() mutable -> std::function<void()> {
    auto made = std::make_shared<CastMade>();
    auto p = std::make_shared<files::Pcm>(std::move(from.pcm));
    std::string err;
    if (p->L.empty() && (from.file.empty() || !ap->fileServices().readForSong(from.file, *p, err))) err = "Could not read that sound" + (err.empty() ? std::string() : ": " + err);
    else {
      const bool longer = (double)p->L.size() > p->sr * cast::kLongest;
      if (longer) {  // only what is heard goes into the song
        p->L.resize((size_t)(p->sr * cast::kLongest));
        if (!p->R.empty()) p->R.resize(p->L.size());
      }
      std::vector<float> mono = p->L;
      for (size_t i = 0; i < mono.size() && i < p->R.size(); ++i) mono[i] = (mono[i] + p->R[i]) * .5f;
      made->heard = cast::analyse(mono, p->sr, how);
      made->heard.cut = made->heard.cut || longer;
      err = made->heard.error;
    }
    return [ap, made, p, err, audio = from.audio, name = from.name, done = std::move(done), failed = std::move(failed), home] {
      song::Song* S = songOf(*ap);
      if (!S || S->audioDir() != home) { if (failed) failed(); return; }
      if (!err.empty()) {
        ap->ui().notify(err, 3);
        if (failed) failed();
        return;
      }
      made->cast = std::move(made->heard.cast);
      made->cast.name = name.empty() ? "Sound" : name;
      made->cast.audio = audio;
      if (audio.empty()) {  // kept in the song, so that it can be listened to again
        std::string no;
        made->cast.audio = S->addAudio(p->L, p->R, p->sr, no);
      }
      if (made->heard.cut) ap->ui().notify("Only the first " + std::to_string((int)cast::kLongest) + " seconds were used", 0);
      done(std::move(*made));
    };
  });
}

Value playedFresh(const Value& inst, long long n, int osc, bool back, double loopStart, double loopSize) {
  const std::string o = osc ? "bc" : "ac";
  Value v = cast::play(inst, n, osc);
  for (auto& [key, x] : {std::pair<const char*, double>{"b", 0}, {"e", 1}, {"o", back ? 2 : 0}, {"j", loopStart}, {"z", loopSize}})
    v = fm::objWith(v, fm::key(o + key), Value::num(x));
  const char* lev = osc ? "bl" : "al";
  if (const Value l = v.get(lev); osc ? !l.isNum() || l.num() <= 0 : l.isNum() && l.num() <= 0) v = fm::objWith(v, fm::key(lev), Value::num(.8));
  return v;
}

long long playCast(AppCore& app, const std::string& track, int osc, CastMade made, const char* label) {
  app.devicesDock()->flush();  // a dial that was just turned goes first
  song::Song* S = songOf(app);
  int at = -1;
  if (!ballistic(S, track, &at)) return 0;
  const Value all = S->value().get("casts");
  const long long n = made.cast.number = cast::newNumber(all);
  std::vector<Value> list;
  for (size_t i = 0; i < all.size(); ++i) list.push_back(all.at(i));
  list.push_back(cast::write(made.cast));
  int nth = 0;  // setCasts asks for every track that has an instrument, in their order
  for (int i = 0; i < at; ++i) nth += S->trackValue(i).get("inst").isObj();
  S->setCasts(fm::makeArr(std::move(list)), label, [&, k = 0](const Value& I) mutable {
    if (k++ != nth) return Value();
    return playedFresh(I, n, osc, made.heard.loops, made.heard.loopStart, made.heard.loopSize);
  });
  app.arrangement()->edited(true);
  app.devicesDock()->tablesChanged();
  return n;
}

void castFromSound(AppCore& app, const std::string& track, int osc, CastSource from) {
  AppCore* ap = &app;
  if (!ballistic(songOf(app), track)) return;
  const std::pair<std::string, int> who{track, osc};
  ++atWork()[who];
  app.devicesDock()->tablesChanged();
  auto over = [ap, who] {
    if (--atWork()[who] <= 0) atWork().erase(who);
    ap->devicesDock()->tablesChanged();
  };
  listenToSound(app, std::move(from), {}, [ap, who, over](CastMade m) {
    over();
    playCast(*ap, who.first, who.second, std::move(m), "Play a sound in Ballistic");
  }, over);
}

bool playBuiltIn(AppCore& app, const std::string& track, int osc, long long n) {
  app.devicesDock()->flush();
  song::Song* S = songOf(app);
  const Value r = cast::builtIn(n), loop = r.get("loop");
  int at = -1;
  if (!r.isObj() || !ballistic(S, track, &at)) return false;
  int nth = 0;
  for (int i = 0; i < at; ++i) nth += S->trackValue(i).get("inst").isObj();
  S->setCasts(Value(), "Play a sound in Ballistic", [&, k = 0](const Value& I) mutable {  // the song's own list stays
    if (k++ != nth) return Value();
    return loop.size() == 2 ? playedFresh(I, n, osc, true, loop.at(0).num(), loop.at(1).num()) : playedFresh(I, n, osc, false);
  });
  app.arrangement()->edited(true);
  app.devicesDock()->tablesChanged();
  return true;
}

void castOnNewTrack(AppCore& app, CastSource from) {
  AppCore* ap = &app;
  listenToSound(app, std::move(from), {}, [ap](CastMade m) {
    song::Song* S = songOf(*ap);
    const char* label = "Play a sound in Ballistic";
    const size_t steps = S->history().undoSteps().size();
    const int t = cmds::addInstrumentTrack(*ap, "venom");
    if (t < 0) return;
    playCast(*ap, S->tracks[(size_t)t].id, 0, std::move(m), label);
    S->squashSince(steps, label);
    ap->arrangement()->edited(true);
    ap->arrangement()->selectTrack(t);
  });
}

void installCasts(AppCore& app) {
  AppCore* ap = &app;
  dev::DevicesDock* D = app.devicesDock();
  D->casts = [ap] {
    std::vector<std::pair<std::string, std::string>> o;
    song::Song* S = songOf(*ap);
    const Value C = S ? S->value().get("casts") : Value();
    for (size_t i = 0; i < C.size(); ++i) o.push_back({std::to_string((long long)C.at(i).get("k").num()), std::string(C.at(i).get("name").str())});
    return o;
  };
  D->castBusy = [](const std::string& track, int osc) { return listening(track, osc); };
  D->castFile = [ap](const std::string& track, int osc, const std::string& path) {
    CastSource s;
    s.file = path;
    castFromSound(*ap, track, osc, std::move(s));
  };
  D->castAsk = [ap](const std::string& track, int osc, const std::string& what) {
    if (what.rfind("audio:", 0) == 0) {
      CastSource s;
      s.audio = what.substr(6);
      castFromSound(*ap, track, osc, std::move(s));
    } else if (what == "file") {
      ap->host().openFileDialog([ap, track, osc](std::vector<std::string> p) {
        if (!p.empty()) ap->devicesDock()->castFile(track, osc, p[0]);
      });
    } else if (what.rfind("own:", 0) == 0) playBuiltIn(*ap, track, osc, std::atoll(what.c_str() + 4));
    else if (what == "edit") editCast(*ap, track, osc);
    else if (what == "blend") blendCasts(*ap, track, osc);
  };
  D->castCan = [](const std::string& what) { return what == "edit" || what == "blend"; };
}

}  // namespace fn::rest
