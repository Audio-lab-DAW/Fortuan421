// Fortuan Native (task NGP7): the features behind the last parity commands (docs/native-ui/last-gaps-2.md).
//  rest_a.cpp: device A/B states and renders, the Quality switch for the whole song, timing nudge, linked clips,
//  drag-copy / marquee hints, MIDI clips bounced onto audio tracks, note chance and slide windows, automation over a range,
//  fair compare, settings toggles (Extra light, half resolution, Dual Path, pressure, MPE, CPU per track, take mode,
//  auto track zoom, MIDI In/Out), stems by group.
// One call from AppCore (install) registers every command in the frame's one Registry (menus, palette, keys).
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "value.h"

namespace fn {
class AppCore;
}
namespace fn::song {
class Song;
}

namespace fn::rest {

void install(AppCore& app);
const std::vector<std::string>& ids();  // every command id this part registers

// ---- pure helpers (tested on their own)
// the knobs of a device value as state B: every key but the ones that are not sound (b, morph, preset, names, buffers)
fm::Value snapB(const fm::Value& knobs);
// A/B: morph to 0 or 100 (the engine morphs every knob toward b); false when no B is stored
bool flipAB(fm::Value& knobs);
// plays the track ms later (negative: earlier) through its first Sample Delay, added at the start of the chain when there is none
bool setTiming(fm::Value& track, double ms);
// its timing: per track id the delay in frames the scene gives it (negatives make every other track wait)
std::vector<std::pair<std::string, int>> nudgePlan(const fm::Value& song, double sr);
// automation shapes over [a, b): fade in, fade out, swell, dip, hold (points in song beats, values 0..1)
struct RangePt { double b, v; };
std::vector<RangePt> rangeShape(const std::string& shape, double a, double b, double from, double to);
// the linked copies of a clip (same "link"), the clip itself included
std::vector<std::string> linkedClips(const song::Song& s, const std::string& clipId);

// ---- what the windows' buttons do (tests drive these)
int setNoteChance(AppCore& app, double ch, int rt, const std::string& cd, int which);  // which: 1 chance, 2 ratchet, 4 condition
int setNoteExpr(AppCore& app, const std::string& slide, double semis, const std::string& press, double depth);
bool autoRange(AppCore& app, const std::string& shape);  // fadeIn fadeOut swell dip hold ramp over the loop / selected clips
bool autoPiece(AppCore& app, const std::string& op);     // repeat stretch cut copy paste

// ---- part B (listen.cpp, song_views.cpp, analysis.h)
struct RollNote { double s, l, v; int p; };
std::vector<RollNote> rollPlan(double len, int pitch);  // the build's snare roll: quarters to 32nds, louder toward the drop
bool buildIt(AppCore& app);                              // the build designer's Build it (loop or the 8 bars before the playhead)
// kick and bass in tune? (the same note, a fourth or a fifth); fixSemis = how far to tune the kick
std::string kickBassVerdict(double kickHz, double bassHz, double* fixSemis);

// ---- part C (files_c.cpp, dawproject.h)
bool importDawprojectFile(AppCore& app, const std::string& path, std::string& err);  // opens it as a new song
std::vector<std::pair<std::string, double>> oscDecode(const std::string& packet);      // address, first number (1 when none)
bool oscApply(AppCore& app, const std::string& addr, double v);
std::string hmacHex(const std::string& key, const std::string& msg);                   // HMAC-SHA256, lower-case hex
std::string signingKey(const std::string& settingsDir);                                // this computer's key (made once)
std::string signatureJson(const song::Song& s, const std::string& key);
bool signatureOk(const song::Song& s, const std::string& sigJson, const std::string& key);
int ensureZoneFiles(const song::Song& s);  // the zones' samples where 421Thalamus reads them
bool addZone(AppCore& app, int track, const std::string& file, int lo, int hi, int root, std::string& err);

// ---- the instruments' windows (inst_windows.cpp)
void openZones(AppCore& app, const std::string& trackId);   // the Sampler's key and velocity zones
void openTables(AppCore& app, const std::string& trackId);  // the song's own wavetables, for Wavetable and Ballistic
int zoneRootFromName(const std::string& fileName);          // "Piano C#3" or "Piano 49": the note it was recorded at; -1 = it does not say
int noteFromText(const std::string& s);                     // "C3" as the piano roll says it, or 60; -1 = neither

// task NGP8: racks (racks.cpp)
bool rackDeviceOk(const std::string& type);
fm::Value rackChain(const std::string& name);
fm::Value newRack(const std::string& id);
fm::Value rackWrap(const fm::Value& fxList, const std::string& rackId, int* moved);
fm::Value rackFresh(const fm::Value& p);
fm::Value rackMap(const std::string& devId, const std::string& devType, const std::string& knob, int macro, double lo, double hi);
bool rackWrapTrack(AppCore& app, int track, int* moved);
bool rackAddPreset(AppCore& app, int track, const fm::Value& preset);
// task NGP8: the Pitch tool's notes (pitch_tool.cpp): c.cd.pe.n, seconds of the recording
// s, e: where it was sung; p its pitch; d semitones up or down, dr drift taken out (0..1), vb vibrato (1 = as sung), fm formant,
// g dB, t seconds later, k times as long, pl a drawn pitch line (points spread over the note, semitones from p + d, NaN = not drawn)
struct PeNote {
  double s = 0, e = 0, p = 60, d = 0, dr = 0, vb = 1, fm = 0, g = 0, t = 0, k = 1;
  std::vector<double> pl;
  double at(double sec) const { return s + t + (sec - s) * k; }     // where a second of the recording sounds now
  double from(double sec) const { return s + (sec - s - t) / k; }   // and back
};
std::vector<PeNote> peNotes(const fm::Value& clip);
bool peEdited(const PeNote& n);
bool peActive(const fm::Value& clip);
fm::Value peWithNotes(const fm::Value& clip, const std::vector<PeNote>& notes);
// [source, output] anchors when notes were moved or stretched in time (empty = none were), for audio from second t0 of `len` seconds
std::vector<std::pair<double, double>> peTimeMap(const std::vector<PeNote>& notes, double t0, double len, double sr);
fm::Value peWithFound(const fm::Value& clip, const std::vector<PeNote>& found);
fm::Value peSetShift(const fm::Value& clip, int note, double semitones);
std::vector<PeNote> peFind(const std::vector<float>& mono, double sr);
// task NGP8: MIDI clock and time code (midi_sync.cpp). The platform's MIDI layer lists its outputs here (send: bytes due at a
// steady-clock time in ns) and passes what its inputs receive to syncInput (seconds of a steady clock)
struct SyncPort { std::string name; std::function<void(const unsigned char* b, int n, int64_t atNs)> send; };
std::vector<SyncPort>& syncPorts();
void syncInput(const std::string& port, const unsigned char* b, int n, double tSec);
uint64_t syncSent();  // clock and time code messages that went out so far (the MIDI Out light)
void syncShutdown();  // the clock sender thread stops (AppCore teardown: before the MIDI system and the engine go)
int syncFollowApply(AppCore& app);   // what the followed device did since the last call, applied (bits of SyncFollow)
// task NGP8: Record computer audio (rec_computer.cpp)
int computerTrack(const song::Song& s);   // the track marked for the computer's sound, -1 none
bool recComputerStart(AppCore& app);      // starts recording what the computer plays (false: no song or already recording)
}  // namespace fn::rest
