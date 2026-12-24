// Fortuan Native (task NUI stage 9): devices <-> the song value and the engine.
// A track's instrument is t.inst = {preset: <type>, ...flat params}; its effects are t.fx = [{id, type, on, p:{...}}]
// (the Pro EQ keeps p.bands = [{t,f,g,q,on,sl,pl}]). These functions turn those into DeviceStates and back, and make the
// engine's live 'params' entries ({"n":track id,"k":"fx"|"inst","i":scene fx index,"p":{key:value}}).
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "devices/catalog.h"
#include "value.h"

namespace fn::dev {

// the instrument (id "inst", when the track has one) then the effects, in song order
std::vector<DeviceState> devicesOfTrack(const fm::Value& track);

// the Master in the dock: it stands behind the song's tracks as one more "track" (kind "master", id "@master" like in the
// engine) whose effects are the song's mfx, whose vol is the master level as a gain and whose bmono is the song's
constexpr const char* kMasterId = "@master";
fm::Value tracksAndMaster(const fm::Value& song);
inline bool isMaster(const fm::Value& track) { return track.get("id").str() == kMasterId; }
// the song values back: the old value keeps the keys the panel does not know
fm::Value instValue(const fm::Value& old, const DeviceState& s);
fm::Value stateB(const DeviceState& s);  // what "Set B" keeps of an instrument, the other end of its Morph
fm::Value fxValue(const fm::Value& old, const DeviceState& s);
// a fresh effect / instrument value for the browser's live add (new id from the clock)
fm::Value newFx(const DeviceDef& d, const std::string& id);
fm::Value newInst(const DeviceDef& d);
fm::Value newDevice(const DeviceDef& d, const std::string& id, const Preset& p);  // a new one with one of its presets
// what a VST3 device of the song names: {path, uid, name, key} (an effect's p, an instrument's "vst3"); null = no plug-in.
// key = this one instance in the engine; the song keeps its settings beside the tracks under it (Song::plugState)
fm::Value songPlug(const fm::Value& device);
std::string deviceType(const fm::Value& device);  // its type in the catalog: a plug-in's own one (plugType), else what the song says
// Copy device / Paste: one clipboard for the devices dock and the Mixer's slots (null = nothing copied)
fm::Value& deviceClip();
// the same clipboard with every device in it (Copy with several picked: marks of their group stay on them)
const std::vector<fm::Value>& devicesClip();
void setDevicesClip(std::vector<fm::Value> v);
extern std::function<fm::Value(const fm::Value& device)> plugLeaves;  // a plug-in device with its settings inside (Song::withPlugStates)
fm::Value cloneFx(const fm::Value& fx);         // the same device with all its settings and a new id
std::string fxTitle(const fm::Value& fx);       // its name: "Pro EQ", a plug-in's own name
// the scene's index of effect slot `slot` (the scene skips switched-off and empty slots), -1 = not in the scene
int sceneFxIndex(const fm::Value& fxList, int slot, bool byp = false);  // byp: the track's FX are off (t.fxByp)
// one 'params' list entry (JSON) for a value change; "" when the key is not a number (choices need a new scene)
bool liveText(const DeviceState& s, const std::string& key);  // a text the engine takes while it plays (Fractal's drawing)
std::string paramsEntry(const std::string& trackId, int sceneFx, const DeviceState& s, const std::string& key);

}  // namespace fn::dev
