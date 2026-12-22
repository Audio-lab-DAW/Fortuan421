// Fortuan Native: controller targets that follow the app (see follow.h).
#include "ctl/follow.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace fn::ctl {

namespace {
const std::pair<const char*, const char*> kCommands[] = {
    {"play", "Play or pause"},       {"stop", "Stop"},          {"rec", "Record"},                {"loop", "Loop on or off"},
    {"click", "Metronome"},          {"undo", "Undo"},          {"redo", "Redo"},                 {"devPrev", "Previous device"},
    {"devNext", "Next device"},      {"bankPrev", "Previous 8 knobs"}, {"bankNext", "Next 8 knobs"}, {"tbPrev", "Faders: 8 tracks back"},
    {"tbNext", "Faders: next 8 tracks"}, {"trkPrev", "Select the track above"}, {"trkNext", "Select the track below"}};
int number(const std::string& t) {
  const size_t c = t.find(':');
  return c == std::string::npos ? 0 : std::atoi(t.c_str() + c + 1);
}
bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }
}  // namespace

std::string Follow::label(const std::string& t) {
  const std::string k = std::to_string(number(t) + 1);
  if (starts(t, "@dev:")) return "Selected device, knob " + k;
  if (starts(t, "@vol:")) return "Track " + k + " of the 8, volume";
  if (starts(t, "@pan:")) return "Track " + k + " of the 8, pan";
  if (t == "@ms") return "Master level";
  if (starts(t, "@pad:")) return "Drum kit pad " + k;
  if (starts(t, "@cmd:"))
    for (auto& [id, name] : kCommands)
      if (t.substr(5) == id) return name;
  return t;
}

Follow::Dev Follow::device() {
  Dev d;
  const auto ts = fM.tracks();
  const int t = fM.selectedTrack();
  if (t < 0 || t >= (int)ts.size()) return d;
  d.all = fM.devices(t);
  if (d.all.empty()) return d;
  auto it = fDev.find(ts[t].id);
  if (it != fDev.end()) d.i = it->second;
  else {
    d.i = 0;  // the first real device, else the track's own controls
    for (int k = (int)d.all.size() - 1; k >= 0; --k)
      if (!d.all[k].track) d.i = k;
  }
  d.i = std::clamp(d.i, 0, (int)d.all.size() - 1);
  const auto& ps = d.all[d.i].params;
  d.banks = ((int)ps.size() + 7) / 8;
  d.bank = std::clamp(fBank[ts[t].id + ":" + std::to_string(d.i)], 0, std::max(0, d.banks - 1));
  for (int k = d.bank * 8; k < std::min((int)ps.size(), d.bank * 8 + 8); ++k) d.ids.push_back(ps[k]);
  return d;
}

int Follow::firstTrack() {
  const int n = (int)fM.tracks().size();
  return fFirst = std::clamp(fFirst, 0, std::max(0, (n - 1) / 8 * 8));
}

std::string Follow::resolve(const std::string& t) {
  if (!follows(t)) return t;
  if (t == "@ms") return "ms";
  const int k = number(t);
  if (starts(t, "@dev:")) {
    const Dev d = device();
    return k >= 0 && k < (int)d.ids.size() ? d.ids[k] : "";
  }
  if (starts(t, "@vol:") || starts(t, "@pan:")) {
    const auto ts = fM.tracks();
    const int i = firstTrack() + k;
    return i < (int)ts.size() ? (t[1] == 'v' ? "hd:" : "hp:") + ts[i].id : "";
  }
  return {};
}

void Follow::command(const std::string& c) {
  auto tell = [&](const std::string& s) { if (say) say(s); };
  auto knobs = [&](const Dev& d) { return "knobs " + std::to_string(d.bank * 8 + 1) + " to " + std::to_string(d.bank * 8 + (int)d.ids.size()); };
  const int dir = c.size() > 4 && c.compare(c.size() - 4, 4, "Next") == 0 ? 1 : -1;
  const auto ts = fM.tracks();
  const int sel = fM.selectedTrack();
  if (c == "devPrev" || c == "devNext" || c == "bankPrev" || c == "bankNext") {
    Dev d = device();
    if (d.i < 0) { tell("The selected track shows no devices."); return; }
    const std::string id = ts[sel].id;
    if (c[0] == 'd') fDev[id] = std::clamp(d.i + dir, 0, (int)d.all.size() - 1);
    else fBank[id + ":" + std::to_string(d.i)] = std::clamp(d.bank + dir, 0, std::max(0, d.banks - 1));
    d = device();
    tell("Knobs: " + d.name() + (c[0] == 'd' ? " (" + std::to_string(d.i + 1) + " of " + std::to_string(d.all.size()) + ")" : "") +
         (d.banks > 1 || c[0] == 'b' ? ", " + knobs(d) : "") + ".");
  } else if (c == "tbPrev" || c == "tbNext") {
    fFirst = firstTrack() + dir * 8;
    const int a = firstTrack();
    tell("Faders: tracks " + std::to_string(a + 1) + " to " + std::to_string(std::min((int)ts.size(), a + 8)) + ".");
  } else if (c == "trkPrev" || c == "trkNext") {
    if (!ts.empty()) fM.selectTrack(std::clamp(std::max(0, sel) + dir, 0, (int)ts.size() - 1));
  } else if (c == "play") {
    if (fM.playing()) fM.stop(); else fM.play();
  } else if (c == "stop") {
    if (fM.playing()) fM.stop(); else fM.setBeat(0);
  } else if (c == "rec") {
    fM.record();
  } else if (c == "loop") {
    fM.setLoop(!fM.loop());
  } else if (c == "click") {
    fM.setMetronome(!fM.metronome());
  } else if (c == "undo") {
    fM.undo();
  } else if (c == "redo") {
    fM.redo();
  }
}

}  // namespace fn::ctl
