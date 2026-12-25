// Fortuan Native (task NGP8): Record computer audio (the page's rec.computer, task SAR): what this computer plays (YouTube,
// another app) recorded onto an audio track. 421Thalamus opens the computer's sound as its input (uid "computer":
// native/common: Windows WASAPI loopback, macOS 14.2+ process tap, the null device's own output) and records it as any take.
// While it records the song is quiet (the master at silence, live, nothing saved), so the take holds only the computer's sound
// (setting rec.computer.song keeps it audible). After Stop: silence trimmed off both ends, the clip named "Computer audio 17:42"
// on the track "Computer audio" (made the first time, marked sar), and a WAV of it in the Sample browser folder
// <settings>/Computer recordings. The same command stops it; R stops it too.
#include <cmath>
#include <ctime>
#include <filesystem>
#include <string>

#include "arrange/arrange.h"
#include "files/files.h"
#include "frame/frame.h"
#include "frame/json.h"
#include "rest/rest.h"
#include "rest/rest_util.h"

namespace fn::rest {

namespace fs = std::filesystem;
using fm::Value;
using frame::Json;

namespace {
double masterGainOf(const song::Song& s) { return song::masterGainAt(s.masterDb); }
void masterLive(AppCore& app, double g) {
  char b[96];
  std::snprintf(b, sizeof b, "[{\"n\":\"@master\",\"k\":\"gain\",\"v\":%.6f}]", g);
  app.arrangement()->holdMaster(g, g <= 0);  // a section's mix does not open it meanwhile
  app.arrangement()->engine().params(b);
}
}  // namespace

int computerTrack(const song::Song& s) {
  for (int i = 0; i < (int)s.tracks.size(); ++i) {
    Value t = s.trackValue(i);
    if (t.get("sar").num() == 1 || (t.get("sar").isBool() && t.get("sar").boolean())) return i;
  }
  return -1;
}

bool recComputerStart(AppCore& app) {
  song::Song* S = songOf(app);
  if (!S) return false;
  files::FileServices& F = app.fileServices();
  if (F.recording()) return false;
  ui::ArrangeScreen* A = app.arrangement();
  const int ct = computerTrack(*S);
  if (ct >= 0) A->selectTrack(ct);
  char hm[16];
  const std::time_t now = std::time(nullptr);
  std::strftime(hm, sizeof hm, "%H:%M", std::localtime(&now));
  F.recInput = "computer";
  F.recTakeName = std::string("Computer audio ") + hm;
  F.recTrim = true;
  F.recNewTrack = ct < 0;
  const bool quiet = !app.frame().prefs.flag("rec.computer.song");
  if (quiet) masterLive(app, 0);
  AppCore* ap = &app;
  const bool made = ct < 0;
  F.onRecorded = [ap, quiet, made](int track) {
    song::Song* S = songOf(*ap);
    if (!S) return;
    if (quiet) masterLive(*ap, masterGainOf(*S));
    if (track < 0 || track >= (int)S->tracks.size()) return;
    if (made) {
      S->editTrack(track, "Computer audio track", [](Value& t) {
        t = fm::objWith(t, fm::key("name"), Value::str("Computer audio"));
        t = fm::objWith(t, fm::key("sar"), Value::num(1));
        return true;
      });
      ap->arrangement()->edited(true);
    }
    // the newest take: a copy for the Sample browser
    const song::Track& tr = S->tracks[(size_t)track];
    if (tr.clips.empty()) return;
    const song::Clip* last = &tr.clips[0];
    for (const song::Clip& c : tr.clips) if (c.start >= last->start) last = &c;
    std::error_code ec;
    const fs::path dir = fs::path(ap->host().settingsDir()) / "Computer recordings";
    fs::create_directories(dir, ec);
    std::string nm = last->name;
    for (char& ch : nm) if (ch == ':' || ch == '/' || ch == '\\') ch = '-';
    const std::string src = S->wavPath(last->buf);
    if (!src.empty()) fs::copy_file(src, dir / (nm + ".wav"), fs::copy_options::overwrite_existing, ec);
  };
  F.toggleRecord();
  return true;
}

void installRecComputer(AppCore& app, Reg& C) {
  AppCore* ap = &app;
  app.frame().prefs.define("rec.computer.song", Json(false));
  C("rec.computer", "Record computer audio", "Transport", "record computer audio youtube loopback system sound what plays", [ap] {
    if (!songOf(*ap)) return needSong(*ap);
    files::FileServices& F = ap->fileServices();
    if (F.recording()) { F.toggleRecord(); return; }
    if (recComputerStart(*ap)) {
      const std::string key = ap->ui().keyOf ? ap->ui().keyOf("transport.record") : "";
      ap->ui().notify("Recording what the computer plays (the song is quiet meanwhile). Run it again" + (key.empty() ? "" : ", or press " + key + ",") + " to stop.", 2);
    }
  }, [ap] { return ap->fileServices().recording() && !ap->fileServices().recInput.empty(); });
}

}  // namespace fn::rest
