// Fortuan Native (task RECB): Capture's sound buffer in the app: the engine's line, the input it listens to, and a kept
// part's way into the song (midiwin/sound.h).
#include <cmath>
#include <filesystem>

#include "arrange/arrange.h"
#include "arrange/bar_buttons.h"
#include "core/ui/view.h"
#include "files/audio.h"
#include "files/files.h"
#include "frame/frame.h"
#include "midiwin/midiwin.h"
#include "song/engine.h"
#include "song/song.h"

namespace fn::files {
namespace fs = std::filesystem;
using frame::Json;
using midiwin::SoundBuffer;

void FileServices::installSound() {
  SoundBuffer& b = midiwin::hub().sound;
  fFrame.prefs.define("capture.sound", Json("mix"));
  b.send = [this](const std::string& l, std::function<void(const std::string&)> done) {
    fArr->engine().send(l, [map = fArr->engine().tempoMap(), done = std::move(done)](const std::string& a) {
      if (done) done(song::unlineTakes(a, map));  // tempo changes: the beat as the song counts it
    });
  };
  b.inputArgs = [this] {
    const std::string uid = fFrame.prefs.text("audio.input");
    const int a = std::max(1, std::atoi(inputDefault.c_str()));
    const size_t plus = inputDefault.find('+');
    const int c = plus == std::string::npos ? a : std::max(1, std::atoi(inputDefault.c_str() + plus + 1));
    return ",\"uid\":" + Json(uid).dump() + ",\"c0\":" + std::to_string(a - 1) + ",\"c1\":" + std::to_string(c - 1);
  };
  b.microphone = [this](bool ask) { return fArr->engine().microphone(ask); };
  b.folder = [this] {
    song::Song* s = fArr->song();
    const std::string dir = (!s || s->audioDir().empty() ? fs::temp_directory_path().string() : fs::path(s->audioDir()).parent_path().string()) + "/takes";
    std::error_code ec;
    fs::create_directories(dir, ec);
    return dir;
  };
  b.play = [this](const std::string& path) {
    Pcm a;
    std::string err;
    if (!readAudio(path, a, err) || a.L.empty()) return false;
    fArr->engine().previewStop();  // one at a time
    fArr->engine().preview(a.L, a.R, a.sr, 1.f);
    return true;
  };
  b.stopPlay = [this] { fArr->engine().previewStop(); };
  b.notify = [this](const std::string& m, int kind) { fWin.notify(m, kind); };
  b.chosen = [this](SoundBuffer::Source s) { fFrame.prefs.set("capture.sound", Json(s == SoundBuffer::Mix ? "mix" : s == SoundBuffer::Input ? "in" : "off")); };
  b.place = [this](const SoundBuffer::Part& p, int track, double at) { return placeSound(p, track, at); };
  ui::CaptureButton* cap = fArr->captureButton();
  cap->keeps = [&b] { return b.source() == SoundBuffer::Mix ? ui::CaptureButton::Mix : b.source() == SoundBuffer::Input ? ui::CaptureButton::Input : ui::CaptureButton::NoSound; };
  cap->inputPeak = [&b] { return b.fresh(); };
  b.onSource = [this, cap, alive = std::weak_ptr<bool>(cap->alive)] { if (alive.expired()) return; cap->listen(); hear(); };
  const std::string was = fFrame.prefs.text("capture.sound");
  b.start(was == "mix" ? SoundBuffer::Mix : was == "in" ? SoundBuffer::Input : SoundBuffer::Off);
}

void FileServices::uninstallSound() { midiwin::hub().sound = SoundBuffer(); }

std::string FileServices::placeSound(const SoundBuffer::Part& p, int track, double at) {
  song::Song* s = fArr->song();
  if (!s) { fWin.notify("Open a song first", 2); return ""; }
  Pcm a;
  std::string err;
  if (!readAudio(p.path, a, err)) { fWin.notify("The sound could not be kept: " + err, 3); return ""; }
  float top = 0;
  for (size_t i = 0; i < a.L.size(); ++i) top = std::max({top, std::fabs(a.L[i]), a.R.empty() ? 0.f : std::fabs(a.R[i])});
  if (top < 1e-4f) { fWin.notify("That part is silent: nothing to keep.", 0); return ""; }
  const std::string buf = s->addRecording(a.L, a.R, a.sr, err);
  if (buf.empty()) { fWin.notify("The sound could not be kept: " + err, 3); return ""; }
  const std::string len = midiwin::clockText(p.seconds), name = (p.input ? "Input · " : "Mix · ") + len;
  int on = -1;
  if (track >= 0 && track < (int)s->tracks.size() && onAudioTrack(track)) {
    if (s->addAudioClip(track, buf, at, name, &on).empty()) return "";
  } else {
    // dropped: on a new track under the one it was dropped on. Kept: a new track after the selected one, where it was
    // heard while the song played, else at the cursor
    double start = track >= 0 ? at : std::isfinite(p.beat) ? s->tempo.beatOf(std::max(0.0, s->tempo.secOf(p.beat) - p.ago)) : fArr->cursor();
    if (s->addAudioTrack(track >= 0 ? track : fArr->selTrack, p.input ? "Captured input" : "Captured mix", buf, start, name, "Capture sound", &on).empty()) return "";
  }
  fArr->edited(true);
  if (on >= 0) fArr->selectTrack(on);
  return "Kept " + len + " of sound as a clip on " + (on >= 0 ? s->tracks[(size_t)on].name : "a new track") + ".";
}

}  // namespace fn::files
