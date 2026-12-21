// Fortuan Native (task NGP, worker spectral): SpectralModel over today's song::Song and the arrangement's selection, and
// the one call AppCore makes (install). c.cd.sp is written into the song value as one undo step; the clip's audio is the
// decoded buffer (Song::writeAudio's float WAV). Not yet in the song layer: putting an extracted buffer on a new audio
// track (it is saved as a WAV and announced) and playing a preview (saved as a WAV): both need a song / engine API.
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <filesystem>
#include <fstream>

#include "arrange/arrange.h"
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

bool writeWavF32(const std::string& path, const Chans& x, double sr) {
  if (x.empty()) return false;
  std::ofstream f(path, std::ios::binary);
  if (!f) return false;
  const uint32_t ch = (uint32_t)x.size(), n = (uint32_t)x[0].size(), data = n * ch * 4;
  auto u32 = [&](uint32_t v) { f.write((const char*)&v, 4); };
  auto u16 = [&](uint16_t v) { f.write((const char*)&v, 2); };
  f.write("RIFF", 4); u32(36 + data); f.write("WAVEfmt ", 8); u32(16); u16(3); u16((uint16_t)ch); u32((uint32_t)sr);
  u32((uint32_t)sr * ch * 4); u16((uint16_t)(ch * 4)); u16(32); f.write("data", 4); u32(data);
  for (uint32_t i = 0; i < n; ++i)
    for (uint32_t c = 0; c < ch; ++c) f.write((const char*)&x[c][i], 4);
  return bool(f);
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
    return c && !c->name.empty() ? c->name : "Audio clip";
  }
  bool clipAudio(const std::string& id, Chans& out, double& sr, double& spb) override {
    int ti, ci;
    const song::Clip* c = clip(id, ti, ci);
    if (!c) return false;
    std::string err;
    std::filesystem::create_directories(fDir);
    song()->writeAudio(fDir, err);
    std::string fname;
    for (char ch : c->buf) fname += std::isalnum((unsigned char)ch) || ch == '_' || ch == '-' ? ch : '_';
    if (!readWavF32(fDir + "/a_" + fname + ".wav", out, sr)) return false;
    spb = sr * 60.0 / std::max(1.0, song()->bpm);
    return true;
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
    std::filesystem::create_directories(fDir);
    std::string p = fDir + "/extract-" + std::to_string(++fN) + ".wav";
    writeWavF32(p, buf, sr);
    (void)id; (void)start;
    fWin->notify("Extracted audio saved as " + p + " (a new track for it comes with the song layer)", 0);
  }
  void preview(const Chans& buf, double sr) override {
    std::filesystem::create_directories(fDir);
    writeWavF32(fDir + "/preview.wav", buf, sr);
    fWin->notify("Selection rendered for listening (" + std::to_string((int)std::lround(buf.empty() ? 0 : buf[0].size() * 1000.0 / sr)) + " ms)", 0);
  }

 private:
  ui::ArrangeScreen* fArr;
  ui::Window* fWin;
  std::string fDir;
  int fN = 0;
};

}  // namespace

void install(frame::Registry& r, ui::Window& w, ui::ArrangeScreen* arr) {
  auto m = std::make_shared<SongModel>(arr, w);
  registerCommands(r, w, [m]() -> SpectralModel* { return m.get(); });
}

}  // namespace fn::spectral
