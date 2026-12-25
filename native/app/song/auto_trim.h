// Fortuan Native: the trim of an automation lane (Ilja, 25 Dec 2026): one amount that lifts or lowers the whole line (the fader
// in the lane's header), and dots of its own that bend that amount over time (the faint yellow line in the lane).
//   S.pautoT["<knob>"] = {l: the fader, d: [dots of the trim line], o: [the lane as it was drawn, without its trim]}
// S.pauto always holds the line as it is heard, trim included, so the engine, the Mixer, exports and every edit work on one
// line and need not know about trims. `o` is there so that a line pushed flat against the top comes back when the trim goes
// down again. When a line was edited since (o with its trim is no longer the line), the drawn line is worked out from it.
// Amounts are dB for a volume and parts of the knob's travel (-1..1) for everything else.
#pragma once
#include <string>
#include <vector>

#include "song/song.h"

namespace fn::song {

bool trimInDb(const std::string& pid);               // a volume lane
double trimMost(const std::string& pid);             // how far a trim can go
double trimFader(const std::string& pid);            // how far the fader's travel goes (typing goes on to trimMost)
double trimmed(double v, double by, bool db);        // a lane's value 0..1, moved
double trimFor(double from, double to, bool db);     // the amount that takes one lane value to another
std::string trimText(double by, bool db);            // "+3.0 dB", "-12 %"
std::vector<Pt> trimBake(const std::vector<Pt>& base, const AutoTrim& t, bool db);
std::vector<Pt> trimLift(const std::vector<Pt>& line, const AutoTrim& t, bool db);  // the other way: the lane without it
bool sameLine(const std::vector<Pt>& a, const std::vector<Pt>& b);

fm::Value trimValue(const AutoTrim& t, bool db);
AutoTrim readTrim(const fm::Value& v, bool db);

}  // namespace fn::song
