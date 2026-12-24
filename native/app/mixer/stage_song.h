// Fortuan Native: what the Mixer's Stage view asks of the song and writes into it (docs/native-ui/mixer.md, "The Stage
// view"): the ready-made placements, another room with everybody in it, the first time Space goes on, and a sound's move
// through the room as three lanes. No drawing here. Places are metres from the listener's ears (docs/stage-space.md).
#pragma once
#include <string>
#include <vector>

#include "../../dsp/al_stage_room.h"
#include "song/song.h"

namespace fn::ui::stage {

// ---- the room as it is shown and as sounds are dragged in it. Open air has no walls: its picture is a piece of ground.
struct RoomSize {
  float w = 8, d = 9, h = 3.2f;
  bool open = false;
};
RoomSize sizeOf(const al::stage::Room& r);
al::stage::Room roomOf(const song::Song& S);  // the song's room, its walls and its tail length
// how much of what is heard of a sound is the room's ring, 0..1 (its first echoes are not counted)
double roomShare(const al::stage::Room& r, double metres, double amtDb, double trimDb);

// ---- where a sound stands in the picture while it is not in the room (or Space is off): sideways its pan, nearer is louder
struct Spot2 { double x = 0, y = 0; };
constexpr double kUse = 0.88;                                  // how much of the way to a wall the placements use
Spot2 mixSpot(double pan, double gain, const RoomSize& r);
void mixOf(Spot2 p, const RoomSize& r, double& pan, double& gain);  // and back

// ---- ready-made placements
enum Place { kAsMixed = 0, kAround, kOnStage, kWall, kWide, kPlaces };
const char* placeName(int p);
const char* placeTip(int p);
bool isSound(const song::Track& t);                            // a channel that stands on the Stage by itself: no group, no return
bool staysDry(const song::Song& S, int track);                 // a kick or a bass: the placements leave it out of the room
std::vector<song::Song::PlaceAt> placement(const song::Song& S, int place, const al::stage::Room& room);
bool usePlace(song::Song& S, int place);                       // one undo step
int placeNow(const song::Song& S);                             // the placement the sounds stand in, -1 = none of them

// ---- the room's switches (each one undo step)
bool setRoom(song::Song& S, const std::string& id);            // everybody keeps their place in it: nearer to the wall stays nearer to the wall
bool spaceSwitch(song::Song& S, bool on);                      // the first time, the sounds are placed as they are mixed
// "Fader moves it": a sound's volume and its distance go together (6 dB for twice as far). On until it is switched off.
bool follows(const song::Song& S, int track);
double nearFar(double metres, double gainFrom, double gainTo);  // where a sound at this distance goes when its volume changes
double louder(double gain, double from, double to);             // and its volume when it is taken nearer or further

// ---- a move through the song
struct Move { double beat = 0, x = 0, y = 0, z = 0; };
extern const char* const kAxis[3];                             // "sx", "sy", "sz"
std::string axisPid(const song::Song& S, int track, int axis);
bool hasMove(const song::Song& S, int track);                  // one of its three lanes holds a line that is on
// writes it into the lanes of the axes asked for; what the lanes held outside that stretch stays. One undo step.
bool writeMove(song::Song& S, int track, const std::vector<Move>& m, bool across, bool height, const char* label);
bool clearMove(song::Song& S, int track);
// a line drawn on the floor, walked at an even pace: `beats` for all of it, from `from` to `to`; round = it is closed and
// walked again and again, else once
std::vector<Move> alongPath(const std::vector<Spot2>& line, double from, double to, double beats, bool round);

}  // namespace fn::ui::stage
