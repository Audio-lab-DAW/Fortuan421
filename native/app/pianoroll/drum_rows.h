// Fortuan Native: drum mode of the note editor (Ilja's pick D3 of 23 Dec 2026, kit groups): what the pads of a kit are called,
// which colour and group they have, and which rows the editor shows for them. Pure; drawing and the hand: canvas_drums.cpp.
#pragma once
#include <array>
#include <set>
#include <string>
#include <vector>

#include "include/core/SkColor.h"
#include "value.h"

namespace fn::pr {

enum class KitGroup { Drums, Slices, Percussion, Cymbals, Other };  // from the lowest row up; Other = notes beside the pads
const char* kitGroupName(KitGroup g);
SkColor kitGroupColor(KitGroup g);

struct DrumPad {
  int p = 36;                // the note that plays it
  std::string name;
  SkColor color = SK_ColorGRAY;
  KitGroup group = KitGroup::Drums;
  int order = 0;             // inside its group, the kick lowest
  bool mute = false, empty = false;
};
std::vector<DrumPad> padsOf(const fm::Value& inst);  // empty: the instrument is no drum kit

struct DrumRow {
  int p = 36;                // what a new hit in this row plays
  KitGroup group = KitGroup::Drums;
  bool closed = false;       // the whole group in one row
  std::vector<int> pitches;  // all it shows
};
// from the top row down. `has` = the notes of the clip; hide = only pads with notes (every pad while the clip is empty)
std::vector<DrumRow> drumRows(const std::vector<DrumPad>& pads, const std::array<bool, 128>& has, const std::set<int>& closed, bool hide);

}  // namespace fn::pr
