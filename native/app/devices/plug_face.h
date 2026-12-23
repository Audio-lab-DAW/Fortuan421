// Fortuan Native: what the devices, the lanes and the modulators know of a plug-in in the song. A plug-in keeps its own values
// (song/plugs.cpp), so they are not in the song: a face holds its parameters as a device description, where each one stands and
// the plug-in's own text for it. The app fills it from the engine (plugins/faces.h); everything here is the UI thread's.
#pragma once
#include <functional>
#include <map>
#include <string>

#include "devices/catalog.h"
#include "value.h"

namespace fn::dev {

struct PlugFace {
  const DeviceDef* def = nullptr;          // null: not read yet. An older one stays valid while a panel still shows it
  std::map<std::string, double> v;         // "p<id>" -> 0..1
  std::map<std::string, std::string> s;    // on/off parameters: "1" or "0"
  std::map<std::string, std::string> text; // the plug-in's words for the value in v
  std::map<std::string, double> base;      // what a modulator moves: where the hand left it (the plug-in itself only knows where it is now)
  std::string preset;                      // the one picked last ("" = none, or something was turned since)
  std::string why;                         // it could not be read
};

PlugFace* plugFace(const std::string& key);          // null: nobody asked for it yet
PlugFace& makePlugFace(const std::string& key);
void setFaceDef(const std::string& key, DeviceDef d);
void clearPlugFaces();

bool plugParam(const std::string& key);              // "p12": a parameter of a plug-in (its id behind the p)
std::string plugText(const std::string& plug, const std::string& key, double n);  // how the plug-in writes it; unknown = percent
std::string plugKind(const DeviceState& s);          // the browser's type of it ("vst3~..."): its presets are kept under this

// the description of a device: a plug-in's from its face (null while it is not read), any other from the catalog
const DeviceDef* defOf(const DeviceState& s);
const DeviceDef* defOf(const fm::Value& device, bool inst);
// a plug-in's parameter for a lane or a modulator, also while its face is not read (then a plain 0..1 one)
const ParamDef* plugKnob(const std::string& plug, const std::string& key);

// what the app does with it (all optional)
extern std::function<void(const std::string& plug)> plugWanted;                                    // a panel shows it: read it (again)
extern std::function<void(const std::string& plug, const std::string& key, double v)> plugSet;     // the engine's plug-in gets a value
extern std::function<void(const std::string& plug, const std::string& preset)> plugPreset;         // one of its own list (a preset id)
extern std::function<void(const std::string& plug, std::function<void(std::string)> done)> plugSettings;  // all it is set to, as the song keeps it
extern std::function<void(const std::string& plug, const std::string& state)> plugLoad;            // and back into it
void turnPlug(const std::string& plug, const std::string& key, double v);                          // the hand turned it: the face and the engine

}  // namespace fn::dev
