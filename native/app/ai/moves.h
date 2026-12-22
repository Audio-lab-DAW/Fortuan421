// Fortuan Native: the single mix moves the assistant's measured skills are made of (gain, fader, low cut, bell), on an Edit.
// Its own devices carry a mark (`ax`), so asking twice corrects the first answer instead of stacking a second one on it.
#pragma once
#include <string>

#include "ai/song_edit.h"

namespace fn::ai {

// what each kind of track may lose at the bottom (Hz; 0 = nothing), and who gives way when two want the same band
double lowCutFor(const std::string& role);
int priorityOf(const std::string& role);
bool isLow(const std::string& role);                        // kick, sub, bass, drums
bool livesLow(const std::string& role, const std::string& name);  // or toms, booms, impacts: their lows are meant

std::string marked(const Edit& e, int t, const char* type, const char* mark);        // its effect with that mark ("" = none)
std::string ownFx(Edit& e, int t, const char* type, const char* mark, int at = -1);  // that, or a new one (at: its place)
double fxNum(const Edit& e, int t, const std::string& fx, const char* key, double def = 0);
bool fxOn(const Value& fx);
Value fxOf(const Edit& e, int t, const std::string& fx);    // null = none

double addGain(Edit& e, int t, double db);                  // the track's Gain, -24 to 24; the change that was possible
double addFader(Edit& e, int t, double db);                 // the fader; the change that was possible
double gainOf(const Edit& e, int t);
double faderDb(const Edit& e, int t);

int eqAt(const Edit& e, int t);                             // behind the MIDI effects
bool lowCut(Edit& e, int t, double hz, int slope = 24);     // false = there is one already
double bell(Edit& e, int t, double hz, double db, double q); // on a free bell of its Pro EQ; the gain it has now

// a sound effect clip (riser downer impact zap reverse sweep boom) on the FX track: the first one with room there, else a new one
void fxHit(Edit& e, const char* kind, double start, double len, const std::string& idHint);

}  // namespace fn::ai
