// Fortuan Native (task NGP clipfx): see effects.h.
#include "clipfx/effects.h"

#include <mutex>

#include "devices/song_link.h"
#include "json.h"

namespace fn::clipfx {
namespace {
std::mutex gM;
FxRenderer gRender;
}  // namespace

void setFxRenderer(FxRenderer r) { std::lock_guard<std::mutex> g(gM); gRender = std::move(r); }
bool hasFxRenderer() { std::lock_guard<std::mutex> g(gM); return (bool)gRender; }

void runFxChain(const std::vector<FxSpec>& fx, Buf& b, double bpm) {
  FxRenderer r;
  { std::lock_guard<std::mutex> g(gM); r = gRender; }
  bool any = false;
  for (const FxSpec& f : fx) any |= f.on;
  if (!any || !r || b.frames() == 0 || b.ch.empty()) return;
  b.stereo();
  r(fm::json::toText(fxValue(fx)), b.ch[0], b.ch[1], b.sr, bpm);
}

bool clipFxDevice(const dev::DeviceDef& d) {
  if (d.inst || d.midi || d.plug() || d.family == dev::Family::Analysis || d.family == dev::Family::Midi) return false;
  for (const char* t : {"vst3", "duck", "ftrack", "cortex", "rmat", "sdly"}) if (d.type == t) return false;
  return true;
}

std::vector<dev::DeviceState> fxStates(const std::vector<FxSpec>& fx) {
  fm::ObjBuilder t;  // the panels read a track's fx list; the clip's has the same shape
  t.set(fm::key("fx"), fxValue(fx));
  return dev::devicesOfTrack(t.build());
}

bool putFxState(std::vector<FxSpec>& fx, const dev::DeviceState& s) {
  for (FxSpec& f : fx) {
    if (f.id != s.id) continue;
    f.on = s.on;
    fm::ObjBuilder old;
    old.set(fm::key("p"), f.p);
    f.p = dev::fxValue(old.build(), s).get("p");
    return true;
  }
  return false;
}

}  // namespace fn::clipfx
