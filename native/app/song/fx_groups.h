// Fortuan Native: devices of a track in a group (Ilja, 24 Dec 2026: select devices, Cmd+G). A group is nothing the engine
// knows: its effects stand side by side in the track's list and each carries the same small mark, so the sound, the knobs'
// ids and their automation stay as they are, and a group works on the Master too.
//   effect.dg = {id, name, inst, w}   inst: the track's instrument is in the group; w: the effect was on when the group was
//   switched off
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "value.h"

namespace fn::song {

struct FxTag {
  std::string id, name;
  bool inst = false;
  bool operator==(const FxTag& o) const { return id == o.id; }
};
FxTag fxTag(const fm::Value& fx);                         // id "" = in no group
fm::Value fxTagged(const fm::Value& fx, const FxTag& t);  // id "" = out of its group
std::string newFxGroup();                                 // an id for a new group

// an effect that changes the notes: it acts before the instrument, wherever it stands in the list (set by the devices' catalog)
extern std::function<bool(const fm::Value& fx)> fxIsNote;

// The n effects from `at` on have just been put there. Between two devices of one group they join it, at the edge of their own
// group they stay in it, anywhere else they leave it; a whole group that stands alone stays one.
void fxSettle(std::vector<fm::Value>& fx, size_t at, size_t n);

// is any of them on; and all of them off or on again (the ones that were off before stay off)
bool fxAnyOn(const std::vector<fm::Value>& fx, const std::vector<std::string>& ids);
void fxSwitch(std::vector<fm::Value>& fx, const std::vector<std::string>& ids, bool on);

}  // namespace fn::song
