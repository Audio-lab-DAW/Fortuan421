// Fortuan Native (task NGP clipfx): the repair (50) and spectral (55) stages of native/app/spectral/ (worker spectral)
// registered into the render pipeline. Their settings live in c.cd.sp, which the render key already holds.
#include "clipfx/pipeline.h"
#include "frame/json.h"
#include "json.h"
#include "spectral/edits.h"
#include "spectral/repair.h"

namespace fn::clipfx {

namespace {
frame::Json spOf(const fm::Value& clip) {
  fm::Value sp = clip.get("cd").get("sp");
  if (!sp.isObj()) return frame::Json();
  return frame::Json::parse(fm::json::toText(sp));
}
}  // namespace

void registerSpectralStages() {
  registerStage(50, "repair", [](Buf& b, const StageCtx& c) { spectral::repairStage(b.ch, b.sr, spOf(c.clip)); },
                [](const fm::Value& clip) { frame::Json sp = spOf(clip); return !sp.isNull() && spectral::parseRepair(sp).any(); });
  registerStage(55, "spectral", [](Buf& b, const StageCtx& c) { spectral::spectralStage(b.ch, b.sr, spOf(c.clip), b.sr * c.spb()); },
                [](const fm::Value& clip) { frame::Json sp = spOf(clip); return !sp.isNull() && !spectral::parseEdits(sp).empty(); });
}

}  // namespace fn::clipfx
