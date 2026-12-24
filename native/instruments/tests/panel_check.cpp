// panel_check: can the app's panels set everything the instruments play?
//
// Nine instruments had settings that their presets carried and their engines played, but no panel offered: FM6 showed its six
// levels and nothing else, Plant had no dial for its filter or its envelope (24 Dec 2026). This holds the two sides together:
//   1. every setting an engine lists (Instrument::params) is a dial or a choice of native/app/devices/catalog.json, or is set
//      on the instrument's picture (kElsewhere says which and where);
//   2. every word and every on/off switch in native/app/devices/inst_presets.json is a choice there too (an engine takes
//      those with setText, which no list shows).
// A new setting needs a control (tools/native-lab/inst_controls_more.py adds them) and a place in devices/design.cpp.
//   panel_check [the repository's native/ folder]
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include "../instrument.h"

using al::JValue;

namespace {
int gChecks = 0, gFailed = 0;
void check(bool ok, const std::string& what) {
    gChecks++;
    if (!ok) { gFailed++; std::printf("FAIL %s\n", what.c_str()); }
}

// type ("*" = every one): settings that are not on the panel, and why that is right
const std::map<std::string, std::map<std::string, const char*>> kElsewhere = {
    {"*", {{"og", "the device's output level, in its frame"}, {"preset", "the preset's name"}}},
    {"drums", {{"psel", "which pad is shown"}}},
    {"psyb", {{"pat", "the roll, drawn on the picture"}, {"poc", "the roll's octaves, drawn on the picture"}}},
    {"crk", {{"cd", "a step has its own length or shape (dragged on the picture)"}, {"fd", "a drawn round"}, {"ctab", "the old app's open tab"},
             {"d1", "a step's length, on the picture"}, {"d2", "same"}, {"d3", "same"}, {"d4", "same"}, {"d5", "same"}, {"d6", "same"}, {"d7", "same"}, {"d8", "same"},
             {"h1", "a step's shape, on the picture"}, {"h2", "same"}, {"h3", "same"}, {"h4", "same"}, {"h5", "same"}, {"h6", "same"}, {"h7", "same"}, {"h8", "same"}}},
    {"emit", {{"rx1", "the emitter's place, on the picture"}, {"ry1", "same"}, {"rw1", "same"}, {"rh1", "same"}, {"rx2", "same"}, {"ry2", "same"},
              {"rw2", "same"}, {"rh2", "same"}, {"etab", "the old app's open tab"}}},
    {"vgrain", {{"x0", "where particles may go, on the picture"}, {"x1", "same"}, {"y0", "same"}, {"y1", "same"}, {"lock", "the old app's"}, {"vtab", "the old app's open tab"}}},
    {"vfm", {{"x0", "where particles may go, on the picture"}, {"x1", "same"}, {"y0", "same"}, {"y1", "same"}, {"lock", "the old app's"}, {"vtab", "the old app's open tab"},
             {"pre", "Orbit's (one engine plays both)"}, {"dust", "Orbit's"}, {"trn", "Orbit's"}, {"dsz", "Orbit's"}, {"clk", "Orbit's"}, {"png", "Orbit's"}, {"std", "Orbit's"}}},
    {"orb", {{"x0", "Vector FM's (one engine plays both)"}, {"x1", "Vector FM's"}, {"y0", "Vector FM's"}, {"y1", "Vector FM's"}, {"flow", "Vector FM's"},
             {"det", "Vector FM's"}, {"dri", "Vector FM's"}, {"mot", "Vector FM's"}, {"lock", "the old app's"}, {"otab", "the old app's open tab"}}},
    {"vxsyn", {{"kr", "the song's key (model/scene.h singInst)"}, {"vtab", "the old app's open tab"}}},
    {"fm6", {{"kf", "the old app's"}, {"ftab", "the old app's open tab"}}},
    {"bball", {{"btab", "the old app's open tab"}}},
    {"sbass", {{"stab", "the old app's open tab"}}},
    {"plant", {{"pp", "the preset's old name"}}},
    {"perc", {{"pk", "the preset's old name"}}},
    {"sampler", {{"sp", "the preset's old name"}}},
    {"kick", {{"kp", "the preset's name"}}},
    {"latt", {{"mode", "an instrument is always one"}}},
    {"acen", {{"sname", "the loaded sample's name"}}},
};
bool elsewhere(const std::string& type, const std::string& key) {
    for (const std::string& t : {std::string("*"), type})
        if (auto it = kElsewhere.find(t); it != kElsewhere.end() && it->second.count(key)) return true;
    // a pad's own settings ("p3.tune", "v2.dec") are the pad's dials; Grid's modules ("g1_cut") have them on the picture
    return ((type == "drums" || type == "vxkit") && key.find('.') != std::string::npos) || (type == "grid" && key.find('_') != std::string::npos);
}
JValue read(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    JValue v;
    std::string err;
    if (!al::parseJson(s.str(), v, err)) { std::printf("%s: %s\n", path.c_str(), err.c_str()); std::exit(2); }
    return v;
}
}  // namespace

int main(int argc, char** argv) {
    const std::string dir = std::string(argc > 1 ? argv[1] : AL_NATIVE_DIR) + "/app/devices/";
    const JValue cat = read(dir + "catalog.json"), presets = read(dir + "inst_presets.json");
    int types = 0;
    for (const JValue& d : cat["inst"].a) {
        const std::string type = d["type"].str("");
        auto in = al::inst::makeInstrument(type);
        if (!in) continue;   // a plug-in
        types++;
        std::set<std::string> have;
        for (const char* list : {"p", "sel"}) for (const JValue& q : d[list].a) have.insert(q["k"].str(""));
        for (const al::inst::ParamInfo& q : in->params())
            check(have.count(q.key) || elsewhere(type, q.key), type + " plays " + q.key + " (" + q.label + "), its panel has no control for it");
        std::set<std::string> words;
        for (const JValue& p : presets[type]["list"].a)
            for (const auto& kv : p["p"].o)
                if (kv.second.t == JValue::String || kv.second.t == JValue::Bool) words.insert(kv.first);
        for (const std::string& k : words) check(have.count(k) || elsewhere(type, k), type + ": its presets choose " + k + ", its panel does not");
    }
    check(types >= 40, "the catalog was read (" + std::to_string(types) + " instruments)");
    std::printf("panel_check: %d instruments, %d checks, %d failed\n", types, gChecks, gFailed);
    return gFailed ? 1 : 0;
}
