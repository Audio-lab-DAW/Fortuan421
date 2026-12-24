// Fortuan Native: picking notes by a rule (Pick notes in the bar over the selection box and in the Select tool's menu).
#pragma once
#include <functional>
#include <vector>

#include "pianoroll/note_ops.h"

namespace fn::pr {

enum class PickBy { Top, Low, Second, Louder, OffBeats, SamePitch };

// The notes of `from` (indexes into ns) the rule picks, in order.
//   Top, Low   no other of them sounds higher (lower) where the note starts
//   Second     every second start; notes that start together count as one
//   Louder     louder than `v` (0..1); v < 0 = than their average
//   OffBeats   `onBeat` says no for their start
//   SamePitch  every note of ns with a pitch that is in `from`
std::vector<int> pickNotes(const std::vector<Note>& ns, const std::vector<int>& from, PickBy by, double v = -1,
                           const std::function<bool(double)>& onBeat = {});

}  // namespace fn::pr
