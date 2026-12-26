// The numbers of the Python original that tests/sound_search_test.cpp holds the port to (docs/native-ui/sound-search.md).
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// the part of the RoBERTa vocabulary (MIT) that the texts below touch: enough for exactly the same answers
inline const char* const kSmallVocab =
    "{\"<s>\":0,\"</s>\":2,\"A\":250,\"\304\240sound\":2369,\"\304\240clip\":7200,\"\304\240of\":9"
    ",\"\304\240car\":512,\"\304\240alarm\":8054,\".\":4,\"Kick\":44545,\"_\":1215,\"808\":31731,\"\304\240(\":36"
    ",\"dry\":16864,\")\":43,\"\304\240\303\203\302\251\":7935,\"car\":5901,\"This\":713,\"\304\240is\":16"
    ",\"\304\240a\":10,\"\304\240dog\":2335,\"\304\240barking\":35828,\"hi\":3592,\"-\":12,\"hat\":8849"
    ",\"\304\240\":1437,\"\304\240two\":80,\"\304\240spaces\":5938,\"don\":7254,\"'t\":75,\"UP\":9673,\"PER\":21260"
    ",\"\304\240lower\":795,\"\304\240123\":17072,\"sn\":22617,\"are\":1322,\"/\":73,\"cl\":3998,\"ap\":1115"
    ",\"+\":2744,\"rim\":6103,\"\303\246\304\271\":47954,\"\302\245\":8210,\"\303\246\304\276\":44636"
    ",\"\302\254\":11582,\"aaaa\":44172,\"aa\":6621,\"it\":405,\"'s\":18,\"\304\2404\":204,\"x\":1178,\"4\":306"
    ",\"\304\240&\":359,\"\304\2407\":262,\"8\":398"
    "}";
inline const char* const kSmallMerges =
    "#version: 0.2\n"
    "\304\240 t\n\304\240 a\ni n\nr e\no n\ne r\n\304\240 s\na t\n\304\240 o\n\304\240 c\ni t\ni s\ne s\n\304\240 b\n"
    "in g\no u\na l\na r\n\304\240o f\n\304\240 d\ni c\n\304\240 l\n\304\240 is\ni m\no w\na c\n' s\nc e\n"
    "\304\240 1\n\304\240 (\nn d\nr i\nu n\n\304\240a l\n\304\240d o\n' t\na p\no g\n\304\240s o\na re\n\304\240c l\n"
    "i p\nr y\nc l\ns o\n\304\240s p\n\304\240 4\nic k\nou nd\n\304\240t w\nar k\nc k\nc es\nw e\n\304\240tw o\n"
    "\304\240 7\nn g\now er\nT h\nou n\n1 2\n\304\240c ar\n\304\2401 2\nE R\nTh is\n\304\240 &\n\304\240c a\n"
    "\304\240 i\no f\nar m\n8 0\n\304\240l ow\n2 3\nac es\n\304\240s ound\n\304\240b ar\n\304\240l o\nn a\n"
    "\303\203 \302\251\ns p\n\304\240l ower\n0 8\nr im\nh a\n\304\240do g\nk ing\nk i\nt w\nl i\nd o\nl a\nk in\n"
    "h at\nh i\nl o\n\304\240 \303\203\nc a\nb a\nd r\na a\nc ar\nU P\np a\n\304\240sp aces\nd on\nP P\n"
    "\304\240al arm\n\304\240cl ip\nP E\nh is\nw er\ns n\n\304\24012 3\n\303\246 \304\276\nP ER\n\304\240b ark\nw o\n"
    "l ar\n\304\240s ou\naa aa\nr m\n\304\240b a\n80 8\np ac\n\303\246 \304\271\n\304\240sp ac\nl ap\n"
    "\304\240 \303\203\302\251\nd ry\nK ick\n\304\240bark ing\n";
inline const std::vector<std::pair<std::string, std::vector<int64_t>>> kTokens = {
    {"A sound clip of car alarm.", {0, 250, 2369, 7200, 9, 512, 8054, 4, 2}},
    {"Kick_808 (dry) \303\251", {0, 44545, 1215, 31731, 36, 16864, 43, 7935, 2}},
    {"car", {0, 5901, 2}},
    {"This is a sound of dog barking.", {0, 713, 16, 10, 2369, 9, 2335, 35828, 4, 2}},
    {"hi-hat", {0, 3592, 12, 8849, 2}},
    {"  two  spaces", {0, 1437, 80, 1437, 5938, 2}},
    {"don't", {0, 7254, 75, 2}},
    {"UPPER lower 123", {0, 9673, 21260, 795, 17072, 2}},
    {"snare/clap+rim", {0, 22617, 1322, 73, 3998, 1115, 2744, 6103, 2}},
    {"\346\227\245\346\234\254", {0, 47954, 8210, 44636, 11582, 2}},
    {"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", {0, 44172, 44172, 44172, 44172, 44172, 44172, 44172, 6621, 2}},
    {"it's 4x4 & 7/8", {0, 405, 18, 204, 1178, 306, 359, 262, 73, 398, 2}},
};

struct MelPoint { int frame, mel; double db; };
constexpr double kMelMean = -65.74334716796875, kMelMin = -100.0, kMelMax = 25.003337860107422;
inline const MelPoint kMelPoints[] = {
    {0, 0, 19.784759521484375},
    {0, 63, -55.670753479003906},
    {10, 5, 10.313451766967773},
    {100, 20, -17.40546226501465},
    {250, 40, -14.457836151123047},
    {499, 10, -41.75383377075195},
    {500, 33, -10.241914749145508},
    {777, 60, -100.0},
    {1000, 0, -2.320363759994507},
    {1000, 63, -31.531034469604492},
    {333, 1, -87.60961151123047},
    {640, 50, -100.0},
};

// the real model: the first 8 numbers of the test signal's vector and of three texts', and how close they are
inline const float kAudio8[8] = {0.074463f, -0.018018f, 0.097747f, 0.025005f, 0.031461f, -0.012863f, 0.000044f, -0.005231f};
struct RealText { const char* text; double cos; float first8[8]; };
inline const RealText kRealTexts[] = {
    {"A sound clip of a sine sweep.", 0.577115, {0.074000f, 0.013040f, 0.081998f, 0.075347f, 0.045541f, -0.039141f, -0.048032f, -0.076170f}},
    {"A sound clip of dog barking.", 0.216152, {-0.012531f, -0.023866f, 0.041114f, 0.031840f, 0.040480f, 0.001801f, -0.017285f, -0.034662f}},
    {"A sound clip of a beep.", 0.349422, {0.035654f, -0.015403f, 0.100451f, 0.061080f, 0.079215f, -0.020736f, -0.063108f, -0.035890f}},
};
