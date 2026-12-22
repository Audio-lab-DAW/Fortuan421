// Fortuan Native (task NGP, worker spectral): SpectralModel over today's song::Song and the arrangement's selection, and
// the one call AppCore makes (install). c.cd.sp is written into the song value as one undo step; the clip's audio is the
// decoded buffer (Song::writeAudio's float WAV). Extract puts the sound on a new audio track (Song::addAudio, saved in the
// .421); Hear plays the selection through 421Thalamus's preview voice (task NGP2).
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <filesystem>
#include <fstream>

#include "arrange/arrange.h"
#include "clipfx/pitch.h"
#include "clipfx/settings.h"
#include "json.h"
#include "song/song.h"
#include "spectral/view.h"

namespace fn::spectral {
namespace {

bool readWavF32(const std::string& path, Chans& out, double& sr) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  std::string b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  if (b.size() < 44 || b.compare(0, 4, "RIFF") != 0 || b.compare(8, 4, "WAVE") != 0) return false;
  size_t p = 12;
  int ch = 0, fmt = 0, bits = 0;
  uint32_t rate = 0;
  while (p + 8 <= b.size()) {
    uint32_t sz;
    std::memcpy(&sz, b.data() + p + 4, 4);
    std::string id = b.substr(p, 4);
    if (id == "fmt ") {
      uint16_t v16;
      std::memcpy(&v16, b.data() + p + 8, 2); fmt = v16;
      std::memcpy(&v16, b.data() + p + 10, 2); ch = v16;
      std::memcpy(&rate, b.data() + p + 12, 4);
      std::memcpy(&v16, b.data() + p + 22, 2); bits = v16;
    } else if (id == "data") {
      if (fmt != 3 || bits != 32 || ch < 1) return false;
      size_t frames = std::min<size_t>(sz, b.size() - p - 8) / (4 * ch);
      out.assign(std::min(ch, 2), std::vector<float>(frames));
      const char* d = b.data() + p + 8;
      for (size_t i = 0; i < frames; ++i)
        for (int c = 0; c < (int)out.size(); ++c) std::memcpy(&out[c][i], d + (i * ch + c) * 4, 4);
      sr = rate;
      return true;
    }
    p += 8 + sz + (sz & 1);
  }
  return false;
}


class SongModel : public SpectralModel {
 public:
  SongModel(ui::ArrangeScreen* a, ui::Window& w) : fArr(a), fWin(&w) {
    std::error_code ec;
    fDir = (std::filesystem::temp_directory_path(ec) / "fortuan-spectral").string();
  }
  song::Song* song() const { return fArr ? fArr->song() : nullptr; }
  const song::Clip* clip(const std::string& id, int& ti, int& ci) const {
    song::Song* s = song();
    if (!s || !s->findClip(id, ti, ci)) return nullptr;
    return &s->tracks[ti].clips[ci];
  }
  std::string selectedAudioClip() const override {
    if (!fArr) return "";
    int ti, ci;
    for (auto& id : fArr->selected())
      if (const song::Clip* c = clip(id, ti, ci); c && !c->midi && !c->buf.empty()) return id;
    return "";
  }
  std::string clipName(const std::string& id) const override {
    int ti, ci;
    const song::Clip* c = clip(id, ti, ci);
    if (!c) return "";  // gone
    return !c->name.empty() ? c->name : "Audio clip";
  }
  bool clipAudio(const std::string& id, Chans& out, double& sr, double& spb) override {
    int ti, ci;
    const song::Clip* c = clip(id, ti, ci);
    if (!c) return false;
    // the song's own WAV of the buffer; decoded into the song's audio folder first if it is not there yet (task NGP2:
    // never move the song's audio folder, the engine and new audio use it)
    std::string err, p = song()->wavPath(c->buf);
    if (p.empty()) {
      std::string dir = song()->audioDir();
      if (dir.empty()) { std::filesystem::create_directories(fDir); dir = fDir; }
      song()->writeAudio(dir, err);
      p = song()->wavPath(c->buf);
    }
    if (p.empty() || !readWavF32(p, out, sr)) return false;
    spb = sr * 60.0 / std::max(1.0, song()->bpm);
    // a warped clip as it plays: its edits are laid on the warped sound
    const clipfx::ClipJob j = clipfx::parseClip(song()->value().get("tracks").at(ti).get("clips").at(ci), std::max(1.0, song()->bpm), &song()->tempo);
    if (j.warp.on) {
      clipfx::Buf raw;
      raw.sr = sr;
      raw.ch = std::move(out);
      clipfx::Buf w = clipfx::warpRender(raw, j);
      sr = w.sr;
      out = std::move(w.ch);
      spb = sr * j.spb();
    }
    return true;
  }
  // the song beat at a time of the clip's audio
  double inSong(const song::Clip& c, double sec) const { return c.start + song()->beatsFor(c.start, sec - song()->offSec(c)); }
  void clipRange(const std::string& id, double& b0, double& b1) const override {
    int ti, ci;
    if (const song::Clip* c = clip(id, ti, ci); c && c->len > 0) { const double bps = song()->bpm / 60; b0 = song()->offSec(*c) * bps; b1 = b0 + song()->tempo.span(c->start, c->start + c->len) * bps; }  // beats of the audio, at the first tempo
  }
  std::string barText(const std::string& id, double beat) const override {
    int ti, ci;
    const song::Clip* c = clip(id, ti, ci);
    if (!c) return "";
    return song()->sigs.barBeat(inSong(*c, beat * 60 / song()->bpm));
  }
  SkColor color(const std::string& id) const override {
    int ti, ci;
    return clip(id, ti, ci) ? song()->tracks[(size_t)ti].color : 0xfff0c060;
  }
  double gainDb(const std::string& id) const override {
    int ti, ci;
    const song::Clip* c = clip(id, ti, ci);
    return c ? c->gain : 0;
  }
  void heard(bool live) override {
    if (!live) { fArr->edited(true); return; }
    fArr->liveEdited();  // a drag step: the render waits for the drag to pause
    if (fArr->onClipsChanged) fArr->onClipsChanged();
  }
  frame::Json sp(const std::string& id) const override {
    int ti, ci;
    if (!clip(id, ti, ci)) return frame::Json::object();
    fm::Value v = song()->value().get("tracks").at(ti).get("clips").at(ci).get("cd").get("sp");
    if (!v.isObj()) return frame::Json::object();
    bool ok = false;
    frame::Json j = frame::Json::parse(fm::json::toText(v), &ok);
    return ok ? j : frame::Json::object();
  }
  void setSp(const std::string& id, const frame::Json& sp, const std::string& label) override {
    int ti, ci;
    if (!clip(id, ti, ci)) return;
    fm::Value spv;
    std::string err;
    if (!fm::json::read(sp.dump(), spv, err)) return;
    fm::Tx t = song()->store().begin(label);
    fm::Value c = t.root().get("tracks").at(ti).get("clips").at(ci);
    fm::Value cd = c.get("cd");
    if (!cd.isObj()) cd = fm::emptyObj();
    cd = fm::objWith(cd, fm::key("sp"), spv);
    c = fm::objWith(c, fm::key("cd"), cd);
    t.set({fm::Seg::key(fm::key("tracks")), fm::Seg::idx((uint32_t)ti), fm::Seg::key(fm::key("clips")), fm::Seg::idx((uint32_t)ci)}, c);
    t.commit();
  }
  void extracted(const std::string& id, const Chans& buf, double sr, int64_t start) override {
    // task NGP2: the extracted sound goes into the song (saved in the .421) on a new audio track, where it played
    int ti, ci;
    const song::Clip* c = clip(id, ti, ci);
    song::Song* s = song();
    if (!c || !s || buf.empty() || buf[0].empty()) return;
    const double beat = std::max(0.0, inSong(*c, start / sr));
    const std::string name = clipName(id) + " (extract)";
    std::string err;
    std::string b = s->addAudio(buf[0], buf.size() > 1 ? buf[1] : std::vector<float>(), sr, err);
    if (b.empty()) { fWin->notify("Could not add the extracted audio: " + err, 3); return; }
    int t = -1;
    if (s->addAudioClip(-1, b, beat, name, &t).empty()) { fWin->notify("Could not add the extracted clip", 3); return; }
    if (fArr) fArr->edited(true);
  }
  void previewStop() override { fArr->engine().previewStop(); }
  void preview(const Chans& buf, double sr) override {
    // task NGP2: heard through 421Thalamus's preview voice
    if (!fArr || buf.empty() || buf[0].empty()) return;
    fArr->engine().previewStop();
    fArr->engine().preview(buf[0], buf.size() > 1 ? buf[1] : std::vector<float>(), sr);
  }

 private:
  ui::ArrangeScreen* fArr;
  ui::Window* fWin;
  std::string fDir;
};

std::weak_ptr<SongModel> gModel;
}  // namespace

SpectralModel* installedModel() { return gModel.lock().get(); }

void install(frame::Registry& r, ui::Window& w, ui::ArrangeScreen* arr) {
  auto m = std::make_shared<SongModel>(arr, w);
  gModel = m;
  registerCommands(r, w, [m]() -> SpectralModel* { return m.get(); });
  auto before = arr->onSongChanged;
  arr->onSongChanged = [before, m] { if (before) before(); editorSongChanged(m.get()); };
}

}  // namespace fn::spectral
