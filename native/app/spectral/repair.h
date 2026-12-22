// Fortuan Native (task NGP, worker spectral): the five repair devices of an audio clip (the page's task CDR, stage
// 'repair', order 50): De-click, De-hum, De-noise, De-reverb, De-ess. Pure functions on float channels.
// Data = the page's c.cd.sp.rp = {click,hum,noise,verb,ess}: {on, ab (1 = Before: not heard), amt (0..1 wet, native extra,
// default 1), p: {params}}. Parameter names and defaults are the page's (CDRDEV in tools/edits/cdr/cdr_page.js).
#pragma once
#include <string>
#include <vector>

#include "frame/json.h"
#include "spectral/dsp.h"

namespace fn::spectral {

struct ParamDef {
  const char* key;
  const char* name;
  double lo, hi, def;
  const char* unit;
};
struct ModuleDef {
  const char* key;    // "click" "hum" "noise" "verb" "ess" (the order they run in)
  const char* title;  // "De-click"
  const char* what;   // one line
  std::vector<ParamDef> params;
};
const std::vector<ModuleDef>& repairModules();

struct Module {
  bool on = false;
  double amt = 1;                     // wet share 0..1
  std::vector<std::pair<std::string, double>> p;
  std::vector<float> np;              // De-noise: the learned noise print (64 bands, dB), empty = auto
  double get(const std::string& k) const;
};
struct Repair {
  Module click, hum, noise, verb, ess;
  bool any() const { return click.on || hum.on || noise.on || verb.on || ess.on; }
};
// from c.cd.sp (the object holding rp); a module sounds when present, on != false and not ab
Repair parseRepair(const frame::Json& sp);
// a module's JSON with defaults (what "add" puts into rp[key])
frame::Json defaultModuleJson(const std::string& key);

struct RepairInfo {
  int clicks = 0;     // clicks found and filled
  double humHz = 0;   // the hum's fundamental used
};

// the pieces (each also usable alone)
std::vector<std::pair<int64_t, int64_t>> findClicks(const Chans& ch, double sr, double sens, double maxMs);
int declick(Chans& ch, double sr, const Module& m);
double detectHum(const Chans& ch, double sr);  // 50 or 60
double dehum(Chans& ch, double sr, const Module& m);
void spectralRepair(Chans& ch, double sr, const Module* noise, const Module* verb, const Module* ess);
std::vector<float> learnNoise(const Chans& ch, double sr);  // 64-band noise print (dB) of the whole buffer given
std::vector<float> autoNoise(const Chans& ch, double sr);   // the print of the quietest tenth of the frames

RepairInfo repair(Chans& ch, double sr, const Repair& r);
// The pipeline stage (clipfx registerStage order 50): buffer in/out, sample rate, the clip's c.cd.sp.
RepairInfo repairStage(Chans& ch, double sr, const frame::Json& sp);

}  // namespace fn::spectral
