// Fortuan Native: every automation's own colour, kept with the song (S.acol, "p:<id>" -> "#rrggbb").
#pragma once
#include <cstdint>
#include <map>
#include <string>

#include "../../model/store.h"

namespace fn::song {
using AutoColours = std::map<std::string, uint32_t>;  // the id of a parameter lane with dots -> its colour (ARGB)
// The colours of a song: the saved ones. A song from before they were saved gets the palette in the order of the ids,
// switched off lanes last: the colours it always had over the clips.
AutoColours autoColours(const fm::Value& root);
// what the next automation of a track gets: the first colour none of its others has
uint32_t nextAutoColour(const AutoColours& c, const std::string& track);
// Before an edit goes in: when the automations change, every one keeps the colour it had, new ones get one, and all are saved
void keepAutoColours(fm::Tx& tx, const fm::Value& before);
}  // namespace fn::song
