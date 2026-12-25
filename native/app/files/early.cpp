// Fortuan Native: recordings start before you pressed Record (Ilja, 24 Dec 2026). While audio tracks are armed 421Thalamus keeps the
// last seconds of their inputs (parts/early.inc). A take then begins with them, hidden left of the clip's start (hideEarly);
// "Keep what was just played or sung" makes a clip of them when nothing was recorded. The app only says which tracks and how long.
#include <algorithm>
#include <cmath>
#include <filesystem>

#include "arrange/arrange.h"
#include "arrange/takes.h"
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

namespace {
std::string quoted(const std::string& s) { return Json(s).dump(); }
}  // namespace

int FileServices::earlySeconds() const { return std::clamp(std::atoi(fFrame.prefs.text("rec.early").c_str()), 0, 120); }

std::string FileServices::armedInputs() const {
  const song::Song* s = fArr ? fArr->song() : nullptr;
  std::string list;
  for (int i = 0; s && i < (int)s->tracks.size(); ++i)
    if (const std::string& id = s->tracks[(size_t)i].id; fArr->armed(id) && onAudioTrack(i))
      list += std::string(list.empty() ? "" : ",") + "{\"id\":" + quoted(id) + ",\"ch\":" + inputChannels(trackInput(i)) + "}";
  return list.empty() ? list : "[" + list + "]";
}

void FileServices::syncEarly() {
  if (!fArr) return;
  const int sec = earlySeconds();
  // arming a track alone never asks for the microphone: the first recording does
  const std::string list = sec && fArr->engine().microphone(false) == 1 ? armedInputs() : "";
  const std::string line = list.empty() ? "" : "{\"cmd\":\"early\",\"sec\":" + std::to_string(sec) + ",\"tracks\":" + quoted(list) +
                                                   ",\"uid\":" + quoted(fFrame.prefs.text("audio.input")) + "}";
  if (line == fEarlySent) return;
  fEarlySent = line;
  hear();
  fEarlyWhy.clear();
  fArr->engine().send(line.empty() ? "{\"cmd\":\"early\",\"sec\":0}" : line, [this, line](const std::string& a) {
    if (line.empty() || line != fEarlySent) return;
    bool ok = false;
    const Json j = Json::parse(a, &ok);
    if (ok && j.get("why") == "bluetooth") fEarlyWhy = "A Bluetooth microphone is only opened while you record, so nothing from before is kept.";
    else if (const Json* o = j.find("ok"); !ok || !o || !o->boolean()) fEarlyWhy = "The input did not open. " + recordProblem("\"error\":" + quoted(j.get("error")));
  });
}

void FileServices::hideEarly(const std::string& clip, double seconds) {
  song::Song* s = fArr->song();
  int ti, ci;
  if (!s || seconds <= 0 || !s->findClip(clip, ti, ci)) return;
  s->editTrack(ti, "Record a take", [&](fm::Value& t) {
    std::vector<fm::Value> cl;
    const fm::Value C = t.get("clips");
    for (size_t i = 0; i < C.size(); ++i) {
      fm::Value c = C.at(i);
      if (c.get("id").str() == clip) {
        const double at = c.get("start").num(), full = c.get("dur").num();
        c = fm::objWith(c, fm::key("off"), fm::Value::num(seconds * s->bpm / 60));  // counted in beats of the first tempo (Song::setClipEdges)
        c = fm::objWith(c, fm::key("len"), fm::Value::num(std::max(1 / 16.0, s->tempo.beatOf(s->tempo.secOf(at) + full - seconds) - at)));
        c = fm::objWith(c, fm::key("early"), fm::Value::num(seconds));
      }
      cl.push_back(c);
    }
    t = fm::objWith(t, fm::key("clips"), fm::makeArr(std::move(cl)));
    return true;
  });
}

void FileServices::keepPlayed() {
  song::Song* s = fArr ? fArr->song() : nullptr;
  if (!s) { fWin.notify("Open a song first", 2); return; }
  if (!earlySeconds()) { fWin.notify("Nothing is kept: switch on \"Keep sound before Record\" in Settings > Audio.", 0); return; }
  const std::string list = armedInputs();
  if (list.empty()) { fWin.notify("Arm an audio track first. From then on its last " + std::to_string(earlySeconds()) + " seconds can be kept.", 0); return; }
  if (recording()) { fWin.notify("This is being recorded already", 0); return; }
  if (!fEarlyWhy.empty()) { fWin.notify(fEarlyWhy, 2); return; }
  const std::string dir = (s->audioDir().empty() ? fs::temp_directory_path().string() : fs::path(s->audioDir()).parent_path().string()) + "/takes";
  std::error_code ec;
  fs::create_directories(dir, ec);
  fArr->engine().send("{\"cmd\":\"early\",\"keep\":" + quoted(list) + ",\"dir\":" + quoted(dir) + "}", [this, s, map = fArr->engine().tempoMap()](const std::string& a) {
    if (fArr->song() != s) return;
    bool ok = false;
    const Json j = Json::parse(song::unlineTakes(a, map), &ok);
    const Json* T = j.find("takes");
    if (!ok || !T) { fWin.notify("The sound could not be kept. " + recordProblem("\"error\":" + quoted(j.get("error"))), 3); return; }
    int n = 0, first = -1;
    double secs = 0;
    std::string err, clip;
    NoteRec one;  // several tracks: one undo step
    for (const Json& t : T->a) {
      const int track = s->trackIndex(t.get("id"));
      Pcm p;
      if (track < 0 || !readAudio(t.get("path"), p, err)) continue;
      const std::string buf = s->addRecording(p.L, p.R, p.sr, err);
      if (buf.empty()) continue;
      // where it was heard while the song played, else at the cursor
      double at = t.find("beat") ? t.getNum("beat") : fArr->cursor();
      const double before = at < 0 ? -at * 60 / s->bpm : 0;  // it began before the song did: that part is hidden
      at = std::max(0.0, at);
      const double len = p.frames() / p.sr;
      if (before > len - 0.05) continue;
      one.joinUndo(*s);
      clip = s->addAudioClip(track, buf, at, "Kept " + midiwin::clockText(len));
      one.wrote(*s);
      if (clip.empty()) continue;
      if (before > 0) { one.joinUndo(*s); hideEarly(clip, before); one.wrote(*s); }
      one.joinUndo(*s);
      takes::recorded(*s, track, clip, false, 0, 0, "Keep what was just played");  // what lay there stays as a take
      one.wrote(*s);
      ++n;
      secs = std::max(secs, len);
      if (first < 0) first = track;
    }
    if (!n) { fWin.notify(err.empty() ? "The armed tracks heard nothing in the last " + std::to_string(earlySeconds()) + " seconds." : "The sound could not be kept: " + err, err.empty() ? 0 : 3); return; }
    one.finish(*s, "Keep what was just played");
    fArr->edited(true);
    fWin.notify("Kept the last " + midiwin::clockText(secs) + " on " + (n == 1 ? s->tracks[(size_t)first].name : std::to_string(n) + " tracks") + ".", 1);
  });
}

}  // namespace fn::files
