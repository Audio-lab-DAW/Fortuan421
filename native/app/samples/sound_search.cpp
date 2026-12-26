// Fortuan Native: typed search that also finds samples by how they sound (see sound_search.h).
#include "samples/sound_search.h"

#include <algorithm>

namespace fn::smp {

namespace {
#if defined(__EMSCRIPTEN__)
constexpr bool kThreads = false;  // the browser build: no threads, no ONNX Runtime
#else
constexpr bool kThreads = true;
#endif
constexpr size_t kRemember = 32;
}  // namespace

SoundSearch::SoundSearch(Library& lib, Setup s) : fLib(lib), fS(std::move(s)) {
  fModel = makeModel();
  if (!kThreads || (!fS.http && !fModel->installed())) fState = State::Unavailable;
}

std::shared_ptr<SoundModel> SoundSearch::makeModel() const {
  return testSoundModel ? testSoundModel() : std::make_shared<SoundModel>(fS.models, fS.platform, fS.http.get());
}

SoundSearch::~SoundSearch() {
  stopWork();
  fJobs.reset();
  fLib.setSoundListener(nullptr, SoundModel::kId);
}

SoundSearch::State SoundSearch::state() const {
  if (fState == State::Downloading && fOpening.load()) return State::Preparing;
  if (fState == State::Ready && !fModel->broken().empty()) return State::Failed;  // the listening thread gave up
  return fState;
}

const std::string& SoundSearch::error() const {
  fSaid = fState == State::Ready ? fModel->broken() : fError;
  return fSaid;
}

double SoundSearch::downloadMb() const { return fState == State::Downloading ? fMb : fModel->missingMb(); }

SoundSearch::Progress SoundSearch::progress() const {
  const Library::SoundCount c = fLib.soundCount();
  return {c.done, c.total};
}

void SoundSearch::enable() {
  if (fState == State::Unavailable) return;
  if (!fOn && fS.keep) fS.keep(true);
  start();
}

void SoundSearch::start() {
  const State now = state();
  if (now == State::Unavailable || (fOn && now != State::Failed)) return;
  fOn = true;
  begin();
}

void SoundSearch::disable() {
  if (!fOn) return;
  fOn = false;
  if (fS.keep) fS.keep(false);
  stopWork();
  fState = State::Off;
  fError.clear();
  fLib.setSoundListener(nullptr, SoundModel::kId);
  tell();
}

void SoundSearch::stopWork() {
  if (fCancel) *fCancel = true;
  if (fS.http) fS.http->stop = true;  // a running download ends now, not when it is whole
  fWant.clear();
  fReading.clear();
}

void SoundSearch::begin() {
  if (!fJobs) fJobs = std::make_unique<ai::Jobs>(1);
  if (!fModel->broken().empty()) fModel = makeModel();
  fError.clear();
  fState = State::Downloading;
  fMb = fModel->missingMb();
  fFrac = 0;
  fOpening = fMb <= 0;
  fCancel = std::make_shared<std::atomic<bool>>(false);
  fJobs->run([this, cancel = fCancel, model = fModel](ai::Jobs::Cancel) -> std::function<void()> {
    if (fS.http) fS.http->stop = false;  // of a download that was stopped before
    std::string err = "stopped";
    bool ok = false;
    if (!*cancel) {
      ok = model->ready([this](double f, double) { fFrac = f; if (f > 0.99999) fOpening = true; }, *cancel, err);
      if (ok && !*cancel) fLib.setSoundListener(model, SoundModel::kId);  // reads the side file: not on the UI thread
    }
    return [this, cancel, ok, err] {
      if (*cancel) { if (!fOn) fLib.setSoundListener(nullptr, SoundModel::kId); return; }
      fState = ok ? State::Ready : State::Failed;
      fError = ok ? std::string() : err;
      tell();
    };
  });
  // the job's answer waits until pump(): the thread says so when it is through
  fJobs->run([this](ai::Jobs::Cancel) -> std::function<void()> { if (fS.wake) fS.wake(); return {}; });
  tell();
}

const SoundAsk* SoundSearch::known(const std::string& words) {
  for (auto it = fKnown.begin(); it != fKnown.end(); ++it)
    if (it->first == words) {
      fKnown.splice(fKnown.begin(), fKnown, it);
      return &fKnown.front().second;
    }
  return nullptr;
}

SoundResults SoundSearch::search(const Query& q) {
  SoundResults r;
  for (auto& s : fLib.search(q)) r.list.push_back({std::move(s), false, 0});
  r.byName = r.list.size();
  if (state() != State::Ready) return r;
  const std::string words = soundQuery(q.text);
  if (words.empty()) return r;
  const SoundAsk* ask = known(words);
  if (!ask) {
    read(words);
    r.waiting = true;
    return r;
  }
  for (auto& m : r.list) if (m.s.snd && m.s.snd->heard) m.score = ask->score(*m.s.snd);
  for (auto& m : fLib.soundMatches(q, *ask)) r.list.push_back(std::move(m));
  return r;
}

void SoundSearch::warm() {
  if (state() == State::Ready && fKnown.empty() && fReading.empty()) read(soundBank()[0]);
}

// one at a time; while somebody types, only the newest words wait
void SoundSearch::read(const std::string& words) {
  fWant = words;
  if (!fReading.empty()) return;
  fReading = words;
  fJobs->run([this, words, cancel = fCancel, model = fModel](ai::Jobs::Cancel) -> std::function<void()> {
    std::string err;
    std::vector<float> v;
    const bool ok = !*cancel && model->readQuery(words, v, err);
    return [this, words, cancel, ok, err, ask = SoundAsk(ok ? v : std::vector<float>())] {
      if (*cancel) return;
      fReading.clear();
      if (!ok) { fState = State::Failed; fError = err; tell(); return; }
      fKnown.emplace_front(words, ask);
      if (fKnown.size() > kRemember) fKnown.pop_back();
      if (fWant != words && !known(fWant)) read(fWant);
      tell();
    };
  });
  fJobs->run([this](ai::Jobs::Cancel) -> std::function<void()> { if (fS.wake) fS.wake(); return {}; });
}

int SoundSearch::observe(std::function<void()> f) {
  fObs.push_back({fNext, std::move(f)});
  return fNext++;
}
void SoundSearch::unobserve(int token) {
  fObs.erase(std::remove_if(fObs.begin(), fObs.end(), [&](auto& o) { return o.first == token; }), fObs.end());
}
void SoundSearch::tell() {
  fLib.touch();
  std::vector<int> ids;  // one may leave while another is told
  for (auto& o : fObs) ids.push_back(o.first);
  for (int id : ids)
    for (auto& o : fObs)
      if (o.first == id) { if (const auto f = o.second) f(); break; }
}

void SoundSearch::pump() { if (fJobs) fJobs->pump(); }

}  // namespace fn::smp
