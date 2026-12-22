// Fortuan Native (task NGP clipfx): ClipModel over song::Song (see model.h). Edits are transactions on the song's store
// (one undo step each, live drags merged), so undo, the engine's scene and a save all see them.
#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>

#include "clipfx/model.h"
#include "song/song.h"

namespace fn::clipfx {
using fm::Seg;
using fm::Value;

namespace {
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
fm::Path clipP(int t, int c) {
  return {Seg::key(fm::key("tracks")), Seg::idx((uint32_t)t), Seg::key(fm::key("clips")), Seg::idx((uint32_t)c)};
}

class SongModel : public ClipModel {
 public:
  explicit SongModel(SongHooks h) : fH(std::move(h)) {}
  song::Song* S() const { return fH.song ? fH.song() : nullptr; }
  double bpm() const override { return S() ? S()->bpm : 120; }
  const song::TempoMap* tempo() const override { return S() ? &S()->tempo : nullptr; }
  const song::SigMap* sigs() const override { return S() ? &S()->sigs : nullptr; }
  std::vector<Value> plainWarp(const std::string& id) const override {
    int t, c;
    std::vector<Value> o;
    if (!S() || !S()->findClip(id, t, c)) return o;
    for (const song::WarpPt& q : S()->plainWarp(S()->tracks[(size_t)t].clips[(size_t)c]))
      o.push_back(fm::objWith(fm::objWith(fm::emptyObj(), fm::key("s"), Value::num(q.s)), fm::key("b"), Value::num(q.b)));
    return o;
  }
  std::vector<std::string> audioClips() const override {
    std::vector<std::string> r;
    if (song::Song* s = S())
      for (auto& t : s->tracks) for (auto& c : t.clips) if (!c.midi && !c.buf.empty()) r.push_back(c.id);
    return r;
  }
  bool find(const std::string& id, int& t, int& c) const {
    song::Song* s = S();
    if (!s) return false;
    Value T = s->value().get("tracks");
    for (size_t i = 0; i < T.size(); ++i) {
      Value C = T.at(i).get("clips");
      for (size_t j = 0; j < C.size(); ++j) if (text(C.at(j).get("id")) == id) { t = (int)i; c = (int)j; return true; }
    }
    return false;
  }
  Value clip(const std::string& id) const override {
    int t, c;
    if (!find(id, t, c)) return Value();
    return S()->value().get("tracks").at(t).get("clips").at(c);
  }
  std::string trackColor(const std::string& id) const override {
    int t, c;
    if (!find(id, t, c)) return "";
    return text(S()->value().get("tracks").at(t).get("color"));
  }
  std::vector<std::string> selection() const override { return fH.selection ? fH.selection() : std::vector<std::string>{}; }
  bool setClip(const std::string& id, const KeyEdits& keys, const char* label, bool live) override {
    int t, c;
    song::Song* s = S();
    if (!s || !find(id, t, c)) return false;
    fm::Tx tx = live && fLive ? s->store().amend() : s->store().begin(label);
    Value v = tx.root().get("tracks").at(t).get("clips").at(c);
    const Value v0 = v;
    for (auto& [k, x] : keys) v = x.isNull() ? fm::objWithout(v, fm::key(k)) : fm::objWith(v, fm::key(k), x);
    v = song::Song::warpSwitched(v0, v, s->tempo);
    tx.set(clipP(t, c), v);
    bool ok = tx.commit();
    fLive = live;
    if (fH.edited) fH.edited(!live);
    return ok;
  }
  void endGesture() override {
    if (song::Song* s = S()) s->endGesture();
    fLive = false;
    if (fH.edited) fH.edited(true);
  }
  bool replaceClips(const std::vector<std::string>& ids, const std::vector<Value>& with, const char* label) override {
    song::Song* s = S();
    int t0, c0;
    if (!s || ids.empty() || !find(ids[0], t0, c0)) return false;
    fm::Tx tx = s->store().begin(label);
    Value C = tx.root().get("tracks").at(t0).get("clips");
    std::vector<Value> out;
    for (size_t j = 0; j < C.size(); ++j)
      if (std::find(ids.begin(), ids.end(), text(C.at(j).get("id"))) == ids.end()) out.push_back(C.at(j));
    for (const Value& v : with) out.push_back(v);
    tx.set({Seg::key(fm::key("tracks")), Seg::idx((uint32_t)t0), Seg::key(fm::key("clips"))}, fm::makeArr(std::move(out)));
    bool ok = tx.commit();
    if (fH.edited) fH.edited(true);
    return ok;
  }
  bool keepParts(const std::vector<std::pair<std::string, std::vector<std::pair<double, double>>>>& parts, const char* label) override {
    song::Song* s = S();
    if (!s || s->keepParts(parts, label).empty()) return false;
    if (fH.edited) fH.edited(true);
    return true;
  }
  bool addTrack(const Value& track, const char* label) override {
    song::Song* s = S();
    if (!s) return false;
    int at = 0, t, c;
    std::vector<std::string> sel = selection();
    if (!sel.empty() && find(sel[0], t, c)) at = t + 1;
    fm::Tx tx = s->store().begin(label);
    Value T = tx.root().get("tracks");
    std::vector<Value> out;
    for (size_t i = 0; i < T.size(); ++i) { out.push_back(T.at(i)); if ((int)i + 1 == at) out.push_back(track); }
    if (at == 0 || at > (int)T.size()) out.push_back(track);
    tx.set({Seg::key(fm::key("tracks"))}, fm::makeArr(std::move(out)));
    bool ok = tx.commit();
    if (fH.edited) fH.edited(true);
    return ok;
  }
  std::string sourcePath(const std::string& buf) const override { song::Song* s = S(); return s ? s->wavPath(buf) : ""; }
  bool addAudio(const std::string& buf, const std::string& file, const Buf& a) override {
    song::Song* s = S();
    if (!s || a.ch.empty() || !a.frames()) return false;
    // task NGP2: into the song itself (a FLAC part of the .421 at the next save, a WAV in the song's audio folder now)
    std::string err;
    if (!s->audioDir().empty()) return !s->addAudioAs(buf, a.ch[0], a.ch.size() > 1 ? a.ch[1] : std::vector<float>(), a.sr, err).empty();
    // a song without an audio folder (tests, a song never opened from a file): only the WAV beside it, not saved
    if (!writeWav(file, a)) return false;
    s->setWav(buf, file);
    // a waveform overview for the arrangement (min/max pairs, 2048 bins)
    song::Peaks P;
    P.sr = a.sr;
    P.frames = (double)a.frames();
    const int n = 2048;
    size_t per = std::max<size_t>(1, a.frames() / n);
    for (size_t i = 0; i < a.frames(); i += per) {
      float lo = 0, hi = 0;
      for (auto& c : a.ch) for (size_t k = i; k < std::min(a.frames(), i + per); ++k) { lo = std::min(lo, c[k]); hi = std::max(hi, c[k]); }
      P.mm.push_back((int16_t)std::clamp(lo * 32767.f, -32767.f, 32767.f));
      P.mm.push_back((int16_t)std::clamp(hi * 32767.f, -32767.f, 32767.f));
    }
    s->peaks[buf] = std::move(P);
    return true;
  }
  void setPlayAs(const std::string& id, const std::string& file) override {
    song::Song* s = S();
    if (!s) return;
    if (file.empty()) s->playAs.erase(id);
    else s->playAs[id] = file;
  }
  void played() override { if (fH.edited) fH.edited(true); }
  void notify(const std::string& t, int k) override { if (fH.notify) fH.notify(t, k); }

 private:
  SongHooks fH;
  bool fLive = false;
};

std::mutex gSrcM;
std::map<std::string, std::shared_ptr<const Buf>> gSrc;
}  // namespace

std::shared_ptr<const Buf> loadSource(const std::string& p) {
  if (p.empty()) return nullptr;
  {
    std::lock_guard<std::mutex> g(gSrcM);
    auto it = gSrc.find(p);
    if (it != gSrc.end()) return it->second;
  }
  auto b = std::make_shared<Buf>();
  if (!readWav(p, *b)) return nullptr;
  std::lock_guard<std::mutex> g(gSrcM);
  if (gSrc.size() > 24) gSrc.clear();
  gSrc[p] = b;
  return b;
}
std::shared_ptr<const Buf> ClipModel::source(const std::string& buf) const { return loadSource(sourcePath(buf)); }

std::unique_ptr<ClipModel> makeSongModel(SongHooks h) { return std::make_unique<SongModel>(std::move(h)); }

}  // namespace fn::clipfx
