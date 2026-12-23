// Fortuan Native: the hand-made layouts of the devices (design.h).
#include "devices/design.h"

#include <map>
#include <set>

namespace fn::dev {
namespace {

struct Line {
  const char* type;
  bool inst;
  const char* text;
};

// The order inside a line is the order the sound takes, left to right. The first group holds what you reach for first.
const Line kLines[] = {
    // ---- dynamics
    {"comp", false,
     "Level: threshold! + ratio* / knee | Reaction: attack release / rms hpf | ~Output: makeup* / mix"},
    {"limit", false,
     "Limit: gain! + ceil* | Style: c:style / c:tp | Timing: rel look | ~Output: out"},
    {"gate", false,
     "Gate: c:mode / thr! + floor ratio hyst | Timing: att hold / rel look | Key filter: c:listen / hpf lpf"},
    {"glue", false,
     "Squeeze: thr! + range | Character: c:ratio / c:att / c:rel | Detector: c:clip / hpf | ~Output: makeup* / mix"},
    {"ott", false,
     "Amount: depth! + time | Direction: up* down* | Bands: lo= mid= hi= | ~Output: out"},
    {"mband", false,
     "Bands: c:mode / c:solo / x1 x2 | Low: t1* r1 g1 / a1 l1 | Mid: t2* r2 g2 / a2 l2 | High: t3* r3 g3 / a3 l3 | ~Output: out"},
    {"trans", false,
     "Shape: attack! + sustain! | Detection: c:focus / speed= sens= look= | Times: atime= rtime= | Bands: c:bands / x1 x2 | ~Output: c:clip / mix* out"},
    {"deess", false,
     "Sibilance: c:mode / freq! + q | Reduce: thr* ratio range | Timing: att= rel= | ~Output: c:listen / out"},
    {"dbus", false,
     "Drive: c:shape / drive! + crunch | Shape: c:comp / trans damp | Boom: boom* freq decay | ~Output: mix* / out"},
    {"duck", false,
     "Duck: amt! + cv | Trigger: c:fo / th gain ff | Timing: at= hd= / rl= la= | Listen: c:ls / c:bd"},
    {"side", false,
     "Pump: depth! + shape* | Feel: punch sustain"},
    {"reson", false,
     "Suppress: c:mode / depth! + max | Detail: sel sharp | Range: lo hi | Timing: att rel"},
    // ---- echoes
    {"delay", false,
     "Echo: time! + feedback* / diff | Tone: lowcut highcut | ~Output: mix* / duck"},
    {"tdelay", false,
     "Echo: time! + feedback* / diff | Tape: drive wow / rate tape | Tone: lowcut highcut | ~Output: mix* / duck width"},
    // ---- rooms
    {"reverb", false,
     "Space: decay! + predelay | Tone: lowcut damp | ~Output: mix* / duck"},
    {"hall", false,
     "Type: c:mode / c:freeze | Space: decay! + size pdl diff | Tone: lowcut= damp= | Motion: mod= rate= shim= | ~Output: mix* + width / duck out"},
    {"conv", false,
     "Space: c:type / c:ts | Time: decay! + size pdel | Tone: lowcut= damp= | ~Output: mix* + width / out"},
    // ---- filters
    {"filter", false,
     "Filter: freq! + q*"},
    {"afilt", false,
     "Filter: c:type / c:q | Cutoff: freq! + res* / drive vowel | LFO: c:lshape / c:lsync / lamt lrate | Follow the level: env erel | ~Output: mix*"},
    {"filter2", false,
     "Model: c:model / c:mode / c:os | Cutoff: freq! + res* / drive vowel | ~Output: mix* / out"},
    // ---- dirt
    {"drive", false,
     "Drive: drive! + bias | Tone: tone | ~Output: mix*"},
    {"sat", false,
     "Low: c:m1 / d1* l1 | Mid: c:m2 / d2* l2 | High: c:m3 / d3* l3 | Splits: x1 x2 | Colour: bias tone | ~Output: mix* / out"},
    {"crush", false,
     "Crush: c:shape / bits! + rate* | Dirt: jit dith drive | Filters: aa post | ~Output: mix* / out"},
    {"clip", false,
     "Clip: gain! + ceil* / knee | Quality: c:os / c:ph / c:tp | Listen: c:match / c:delta | ~Output: mix* / out"},
    // ---- movement and pitch
    {"phaser", false,
     "Sweep: rate! + depth* | Colour: fb | ~Output: mix*"},
    {"chorus", false,
     "Mode: c:mode / c:shape / c:sync | Motion: rate! + depth* / delay | Colour: fb width | Wet tone: lowcut highcut | ~Output: mix*"},
    {"fshift", false,
     "Mode: c:mode / c:dir | Shift: shift! + fb | LFO: lfoRate lfoDepth | ~Output: mix* / out"},
    {"pshift", false,
     "Pitch: pitch! + fine | Formant: c:keep / formant*"},
    {"pcorr", false,
     "Scale: c:key / c:scaleN / c:keep | Correction: amount! + speed* / tune"},
    {"vocoder", false,
     "Carrier: c:carrier / c:chordName / pitch* detune oct noise | Bands: bands! + bw formant / sib | Envelope: att rel | ~Output: mix* / out"},
    {"prism", false,
     "Sweep: c:dir / c:sync / c:band | Prism: amt! + pitch* spread* / fb tone | Detail: sdepth= trans= / xlo= xhi= | ~Output: mix*"},
    {"tstop", false,
     "Effect: c:fx / c:rate / c:slen | Stop: stop!"},
    // ---- stereo and tools
    {"imager", false,
     "Width: w1* w2* w3* w4* | Splits: x1= x2= x3= | Mid and side: mg= sg= | Listen: c:bmono / c:solo | ~Output: out"},
    {"util", false,
     "Level: gain! + pan* width* | Phase: c:mono / c:phl / c:phr"},
    {"ftrot", false,
     "Phase: deg! + hz"},
    {"sdly", false,
     "Delay: c:u / ms!"},
    // ---- clouds and resonators
    {"blur", false,
     "Blur: blur! + size* / hold | Tone: tone | ~Output: mix*"},
    {"clouds", false,
     "Grains: c:freeze / pos! + size* dens* | Pitch: pitch pj | Scatter: scat= chaos= / rev= smooth= | Space: spread fb | ~Output: mix* / out"},
    {"comb", false,
     "Type: c:mode / c:chord / c:psrc / c:ptrk | Pitch: freq! + fb* / damp | Motion: mod rate | Colour: spread drive | ~Output: mix* / out"},
    {"bdelay", false,
     "Bounce: c:shape / c:sync / c:fit | Ball: time! + bounce* taps* / decay | Colour: pan fb / tone | ~Output: mix*"},
    {"kstone", false,
     "Key: c:src / c:root / c:scale / c:srcT | Space: decay! + size* pdly / early | Tone: lo damp | Harmony: strength* shimmer / width duck | Hold: c:hold / c:freeze | ~Output: mix*"},
    // ---- drums and small instruments
    {"kick", true,
     "Pitch: tune! + start* sweep* / bend | Body: len* tail | Click: c:kclk / click | Drive: drive | ~Output: gain*"},
    {"zsnare", true,
     "Drum: tune! + sweep body / tone dec | Snares: snap* nhp / nd rattle | Hit: click drive | Feel: vt rr | ~Output: gain*"},
    {"zclap", true,
     "Hands: bursts! + spread bd / tail | Tone: freq* q / room drive | Feel: vt rr | ~Output: gain*"},
    {"zhat", true,
     "Metal: pitch! + tone hp | Noise: noise dec* | Drive: drive | Feel: vt rr | ~Output: gain*"},
    {"ztom", true,
     "Drum: tune! + sweep body / skin dec* | Hit: click noise / drive | Feel: vt rr | ~Output: gain*"},
    {"perc", true,
     "Body: c:rt / tune! + decay* | Material: mat stiff / inh bright | Noise: noise | ~Output: gain*"},
    {"acid", true,
     "Filter: cut! + res* env* / dec trk | Accent: acc ad / slide sa | Tone: dist sub | ~Output: gain*"},
    {"sfx", true,
     "Effect: c:kind / tone! + len* wob | Space: space | ~Output: gain*"},
    {"plant", true,
     "Oscillators: c:w1 / c:w2 | Blend: morph! + uni det | Filter: fenv* res | Layers: sub noise / fm ratio | Space: space width | ~Output: gain*"},
    {"fm6", true,
     "Operators: l1* l2* l3* l4* l5* l6*"},
    // ---- the analog synths: one layout for all nine
    {"saw", true, "Wave: c:wave / det | Filter: cutoff! + res* | Envelope: a d / s r | ~Output: gain*"},
    {"square", true, "Wave: c:wave / det | Filter: cutoff! + res* | Envelope: a d / s r | ~Output: gain*"},
    {"sub", true, "Wave: c:wave / det | Filter: cutoff! + res* | Envelope: a d / s r | ~Output: gain*"},
    {"bass", true, "Wave: c:wave / det | Filter: cutoff! + res* | Envelope: a d / s r | ~Output: gain*"},
    {"reese", true, "Wave: c:wave / det | Filter: cutoff! + res* | Envelope: a d / s r | ~Output: gain*"},
    {"pad", true, "Wave: c:wave / det | Filter: cutoff! + res* | Envelope: a d / s r | ~Output: gain*"},
    {"strings", true, "Wave: c:wave / det | Filter: cutoff! + res* | Envelope: a d / s r | ~Output: gain*"},
    {"pluck", true, "Wave: c:wave / det | Filter: cutoff! + res* | Envelope: a d / s r | ~Output: gain*"},
    {"keys", true, "Wave: c:wave / det | Filter: cutoff! + res* | Envelope: a d / s r | ~Output: gain*"},
};

std::vector<std::string> split(const std::string& s, const std::string& by) {
  std::vector<std::string> o;
  size_t at = 0;
  for (;;) {
    const size_t e = s.find(by, at);
    o.push_back(s.substr(at, e == std::string::npos ? e : e - at));
    if (e == std::string::npos) break;
    at = e + by.size();
  }
  return o;
}
std::string trim(const std::string& s) {
  const size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
  return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
std::vector<std::string> words(const std::string& s) {
  std::vector<std::string> o;
  for (auto& w : split(s, " ")) if (!w.empty()) o.push_back(w);
  return o;
}

// the line as tabs; bad: what it names that the device does not have, or names twice
std::vector<Tab> parse(const DeviceDef& d, const std::string& text, std::vector<std::string>* bad) {
  std::vector<Tab> tabs;
  std::set<std::string> seen;
  for (auto& tabText : split(text, "||")) {
    Tab tab;
    std::string body = tabText;
    if (const size_t gt = body.find('>'); gt != std::string::npos) {
      tab.name = trim(body.substr(0, gt));
      body = body.substr(gt + 1);
    }
    for (auto& groupText : split(body, "|")) {
      Section sec;
      std::string cols = groupText;
      if (const size_t c = cols.find(": "); c != std::string::npos) {
        sec.name = trim(cols.substr(0, c));
        if (!sec.name.empty() && sec.name[0] == '~') { sec.floats = true; sec.name = sec.name.substr(1); }
        cols = cols.substr(c + 2);
      }
      for (auto& colText : split(cols, " + ")) {
        std::vector<std::vector<Cell>> col;
        for (auto& rowText : split(colText, " / ")) {
          std::vector<Cell> row;
          for (std::string w : words(rowText)) {
            Cell cell;
            if (w.rfind("c:", 0) == 0) { cell.choice = true; w = w.substr(2); }
            cell.job = 2;  // small unless marked (Ilja, 23 Dec 2026: more of the small dials)
            if (!w.empty() && w.back() == '!') { cell.job = 1; w.pop_back(); }
            else if (!w.empty() && w.back() == '*') { cell.job = 0; w.pop_back(); }
            else if (!w.empty() && w.back() == '=') { cell.job = 3; w.pop_back(); }  // a one-line slider
            else if (!w.empty() && w.back() == '-') w.pop_back();
            cell.k = w;
            const bool there = cell.choice ? d.choice(w) != nullptr : d.param(w) != nullptr;
            const std::string id = (cell.choice ? "c:" : "") + w;
            if (!there) { if (bad) bad->push_back(d.type + ": no control '" + id + "'"); continue; }
            if (!seen.insert(id).second) { if (bad) bad->push_back(d.type + ": '" + id + "' stands twice"); continue; }
            (cell.choice ? sec.choices : sec.params).push_back(w);
            row.push_back(cell);
          }
          if (!row.empty()) col.push_back(row);
        }
        if (!col.empty()) sec.cols.push_back(col);
      }
      if (!sec.cols.empty()) tab.sections.push_back(sec);
    }
    if (!tab.sections.empty()) tabs.push_back(tab);
  }
  // what the line forgot is never hidden: a last group holds it
  Section more;
  more.name = "More";
  std::vector<Cell> dials, picks;
  for (auto& p : d.params)
    if (!seen.count(p.k)) { dials.push_back({p.k, 2, false}); more.params.push_back(p.k); if (bad) bad->push_back(d.type + ": '" + p.k + "' has no place"); }
  for (auto& c : d.choices) {
    if (c.presets()) continue;  // the instrument's preset list: the presets button at the card's top left is that list
    if (!seen.count("c:" + c.k)) { picks.push_back({c.k, 0, true}); more.choices.push_back(c.k); if (bad) bad->push_back(d.type + ": 'c:" + c.k + "' has no place"); }
  }
  if (!dials.empty() || !picks.empty()) {
    std::vector<std::vector<Cell>> col;
    for (size_t i = 0; i < dials.size(); i += 4) col.push_back({dials.begin() + (long)i, dials.begin() + (long)std::min(dials.size(), i + 4)});
    if (!picks.empty()) col.push_back(picks);
    more.cols.push_back(col);
    if (tabs.empty()) tabs.push_back(Tab{});
    tabs.back().sections.push_back(more);
  }
  if (tabs.size() > 1)
    for (size_t i = 0; i < tabs.size(); ++i) if (tabs[i].name.empty()) tabs[i].name = i ? "More" : "Main";
  return tabs;
}

}  // namespace

const char* designOf(const std::string& type, bool inst) {
  for (auto& l : kLines) if (l.inst == inst && type == l.type) return l.text;
  return nullptr;
}

void applyDesign(DeviceDef& d) {
  const char* text = designOf(d.type, d.inst);
  if (!text) return;
  auto tabs = parse(d, text, nullptr);
  if (tabs.empty()) return;
  d.tabs = std::move(tabs);
  d.designed = true;
}

std::vector<std::string> designProblems(const std::vector<DeviceDef>& fx, const std::vector<DeviceDef>& inst) {
  std::vector<std::string> bad;
  for (auto& l : kLines) {
    const DeviceDef* d = nullptr;
    for (auto& x : l.inst ? inst : fx) if (x.type == l.type) d = &x;
    if (!d) { bad.push_back(std::string(l.type) + ": no such device"); continue; }
    parse(*d, l.text, &bad);
  }
  return bad;
}

}  // namespace fn::dev
