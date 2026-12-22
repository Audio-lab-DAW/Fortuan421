// Fortuan Native: sound for a slot of the Clips view (clips/slot_rec.h). The same recorder as Record (record.cpp), with the
// track's own input; the take is handed over instead of being placed in the song.
#include <filesystem>

#include "arrange/arrange.h"
#include "files/files.h"
#include "frame/frame.h"
#include "song/engine.h"
#include "song/song.h"

namespace fn::files {
namespace fs = std::filesystem;
using frame::Json;

void FileServices::slotSoundStart(const std::string& track, std::function<void(bool)> started) {
  song::Song* s = fArr->song();
  const int ti = s ? s->trackIndex(track) : -1;
  if (ti < 0 || !onAudioTrack(ti)) { started(false); return; }
  if (fRec != RecOff || fSlotSound) { fWin.notify("A recording is running already. End it first.", 1); started(false); return; }
  song::Engine& e = fArr->engine();
  e.refreshLatency();
  const std::string dir = (s->audioDir().empty() ? fs::temp_directory_path().string() : fs::path(s->audioDir()).parent_path().string()) + "/takes";
  std::error_code ec;
  fs::create_directories(dir, ec);
  std::string id;
  fm::json::writeString(id, track);
  fSlotSound = true;
  e.recordInput = fFrame.prefs.text("audio.input");
  e.recordStart("[{\"id\":" + id + ",\"ch\":" + inputChannels(trackInput(ti)) + "}]", dir, [this, started](bool ok, std::string res) {
    if (!ok) {
      fSlotSound = false;
      fWin.notify("Recording did not start. " + recordProblem(res), 3);
    }
    started(ok);
  });
}

void FileServices::slotSoundStop(std::function<void(ui::SlotSound&&)> done) {
  if (!fSlotSound) return;
  fArr->engine().recordStop([this, done](bool ok, std::string res) {
    fSlotSound = false;
    fArr->engine().recordInput.clear();
    ui::SlotSound out;
    bool parsed = false;
    const Json j = Json::parse("{" + res + "}", &parsed);
    const Json* takes = ok && parsed ? j.find("takes") : nullptr;
    if (!ok) out.err = recordProblem(res);
    if (takes && !takes->a.empty()) {
      Pcm p;
      if (readAudio(takes->a[0].get("path"), p, out.err)) {
        out.L = std::move(p.L);
        out.R = std::move(p.R);
        out.sr = p.sr;
        out.beat = takes->a[0].getNum("beat");
      }
    }
    done(std::move(out));
  });
}

}  // namespace fn::files
