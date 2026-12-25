// Fortuan Native: headless checks of the plug-ins' presets (devices/plug_presets.h, plugins/preset_files.h): how names are tidied and
// sorted, which preset files belong to which plug-in, what is kept for the next start.
//   fortuan_native_plug_presets_test --out DIR        Exit code 0 = every check passed.
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <thread>
#include <vector>

#include "devices/plug_presets.h"
#include "plugins/preset_files.h"

namespace fs = std::filesystem;
using namespace fn::dev;
using namespace fn::plug;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}

// "Shown|Group" of each, in order
std::vector<std::string> shown(const std::vector<std::string>& names, const char* plugin = "Zed", bool inst = true, bool tidy = true) {
  std::vector<RawPreset> r;
  for (auto& n : names) r.push_back(rawPreset("list:" + n, n));
  std::vector<std::string> v;
  for (auto& p : showPresets(r, plugin, "Maker", inst, tidy)) v.push_back(p.name + "|" + p.folder);
  return v;
}
std::string text(const std::vector<std::string>& v) { std::string s; for (auto& x : v) s += (s.empty() ? "" : ", ") + x; return s; }
void list(const char* what, const std::vector<std::string>& in, const std::vector<std::string>& want, const char* plugin = "Zed", bool inst = true) {
  const auto got = shown(in, plugin, inst);
  check(got == want, std::string("list: ") + what + (got == want ? "" : " [" + text(got) + "]"));
}

void put64(std::string& s, uint64_t v) { for (int i = 0; i < 8; ++i) s += (char)(v >> (8 * i)); }
// a .vstpreset as the VST3 SDK writes it: the head, a part with the sound, the part "Info", the list of the parts
void writePreset(const fs::path& f, const std::string& uid, const std::string& category) {
  fs::create_directories(f.parent_path());
  std::string s = "VST3";
  s += std::string("\x01\0\0\0", 4) + uid;
  const std::string sound = "settings", info = category.empty() ? "" : "<?xml version=\"1.0\"?><MetaInfo><Attribute id=\"PlugInName\" value=\"Zed\"/><Attribute id=\"MusicalCategory\" value=\"" + category + "\" type=\"string\"/></MetaInfo>";
  put64(s, 48 + sound.size() + info.size());
  s += sound + info + "List" + std::string(info.empty() ? "\x01\0\0\0" : "\x02\0\0\0", 4);
  s += "Comp"; put64(s, 48); put64(s, sound.size());
  if (!info.empty()) { s += "Info"; put64(s, 48 + sound.size()); put64(s, info.size()); }
  std::ofstream(f, std::ios::binary) << s;
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "plug-presets-out";
  for (int i = 1; i + 1 < argc; ++i) if (std::string(argv[i]) == "--out") out = argv[i + 1];
  fs::remove_all(out);
  fs::create_directories(out);

  // ---- one name
  const std::vector<std::pair<const char*, const char*>> one{
      {"FAT_REESE_01", "Fat Reese 01"}, {"DarkDrone.vstpreset", "Dark Drone"}, {"FAT BASS", "Fat Bass"}, {"deep space", "Deep Space"}, {"big-fat-lead", "Big Fat Lead"}, {"Big.Bass.01", "Big Bass 01"},
      {"Pad%20Two", "Pad Two"}, {"  __Init__ ", "Init"}, {"THE END OF TIME", "The End of Time"}, {"DON'T STOP", "Don't Stop"}, {"WOBBLE (SOFT)", "Wobble (Soft)"}, {"80S SYNTH BRASS", "80s Synth Brass"},
      {"SuperSaw01", "Super Saw 01"}, {"PAD II", "Pad II"}, {"50/50 MIX", "50/50 Mix"}, {"\xC3\x9C" "BER BASS", "\xC3\x9C" "ber Bass"},
      // short forms and names of machines keep their capitals
      {"DX7 KEYS", "DX7 Keys"}, {"TB-303 ACID LINE", "TB-303 Acid Line"}, {"LFO WUB", "LFO Wub"}, {"MS20 LEAD", "MS20 Lead"},
      // these are fine as they are
      {"McFly", "McFly"}, {"LoFi Keys", "LoFi Keys"}, {"Lo-Fi", "Lo-Fi"}, {"v1.2 Pad", "v1.2 Pad"}, {"iPhone", "iPhone"}, {"12 String Guitar", "12 String Guitar"}, {"1984", "1984"}, {"Kick...", "Kick..."}, {"SUB", "SUB"}, {"Bright EP", "Bright EP"}, {"X", "X"}};
  for (auto& [raw, want] : one) check(tidyName(raw) == want, std::string("name: ") + raw + " -> " + want + (tidyName(raw) == want ? "" : " [" + tidyName(raw) + "]"));
  check(tidyName("bad\xff\xfe name") == "Bad Name", "name: bytes that are no text go");

  // ---- a whole list
  list("the numbers a list is counted with go", {"001 Fat Bass", "002 Warm Pad", "003 808 Kick", "004 Soft Lead"}, {"Fat Bass|Bass", "Warm Pad|Pads", "808 Kick|Drums", "Soft Lead|Leads"});
  list("numbers that belong to the name stay", {"808 Kick", "909 Kick", "Warm Pad", "Soft Lead"}, {"808 Kick|Drums", "909 Kick|Drums", "Warm Pad|Pads", "Soft Lead|Leads"});
  list("a maker's codes become groups", {"BA_FAT REESE", "BA_SUB_ONE", "LD_SCREAMER", "PD_WARM", "PL_GLASS", "FX_RISER"}, {"Fat Reese|Bass", "Sub One|Bass", "Screamer|Leads", "Warm|Pads", "Glass|Plucks", "Riser|FX"});
  list("the plug-in's own name in front goes", {"Diva - Bass One", "Diva - Lead", "Diva - Pad", "Diva - Key Two"}, {"Bass One|Bass", "Lead|Leads", "Pad|Pads", "Key Two|Keys"}, "Diva");
  list("a pack's sign in front goes", {"KSHMR_LEAD_1", "KSHMR_BASS_DEEP", "KSHMR_PAD_AIR", "KSHMR_KEYS"}, {"Lead 1|Leads", "Bass Deep|Bass", "Pad Air|Pads", "Keys|Keys"});
  list("a word that is the name stays", {"Bass 1", "Bass 2", "Bass 3", "Bass 4"}, {"Bass 1|Bass", "Bass 2|Bass", "Bass 3|Bass", "Bass 4|Bass"});
  list("short words in a loud list", {"SUB", "PAD", "BIG", "HOT KEYS"}, {"Sub|Bass", "Pad|Pads", "Big|Other", "Hot Keys|Keys"});
  list("what only counts is no preset", {"Program 1", "Program 2", "Default", "-", "", "Preset 7"}, {});
  list("the presets of an effect", {"LARGE HALL", "SMALL ROOM", "VOCAL PLATE", "TAPE ECHO"}, {"Large Hall|Halls", "Small Room|Rooms", "Vocal Plate|Plates", "Tape Echo|Echo"}, "Zed", false);
  list("two that would look the same keep their own names", {"Fat_Bass", "Fat Bass", "Pad"}, {"Fat_Bass|Bass", "Fat Bass|Bass", "Pad|Pads"});
  check(shown({"BA_FAT REESE", "003 warm pad"}, "Zed", true, false) == std::vector<std::string>{"BA_FAT REESE|Bass", "003 warm pad|Pads"}, "switched off: the plug-in's own names [" + text(shown({"BA_FAT REESE", "003 warm pad"}, "Zed", true, false)) + "]");
  check(rawPreset("file:/A/Zed/Bass Station/X.vstpreset", "X").folder == "Bass Station", "a file's folder");
  {
    const auto v = showPresets({rawPreset("file:/A/Bass Station/One.vstpreset", "One")}, "Bass Station", "", true, true);
    check(v.size() == 1 && v[0].folder == "Other" && v[0].id == "file:/A/Bass Station/One.vstpreset" && v[0].raw.empty(), "the plug-in's own folder says nothing about the sound");
  }

  // ---- the files, the lists, what is kept
  const std::string A = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA", B = "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";
  const fs::path root = fs::path(out) / "Presets";
  writePreset(root / "Maker" / "Zed" / "WARM_ONE.vstpreset", A, "Synth|Pad");
  writePreset(root / "Maker" / "Zed" / "01 Basses" / "deep_one.vstpreset", A, "");
  writePreset(root / "Somebody" / "Another name" / "Lost.vstpreset", A, "");
  writePreset(root / "Maker" / "Yon" / "Hall.vstpreset", "BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB", "");
  writePreset(root / "Maker" / "Gone" / "Nobody's.vstpreset", "CCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCC", "");
  std::ofstream(root / "Maker" / "Zed" / "broken.vstpreset") << "nothing";
  fs::create_directories(root / "Apple Inc" / "AU Thing" / "Leads");
  std::ofstream(root / "Apple Inc" / "AU Thing" / "Leads" / "Hot.aupreset") << "x";
  PresetFileInfo x;
  check(readVstPreset((root / "Maker" / "Zed" / "WARM_ONE.vstpreset").string(), x) && x.uid == std::string(32, 'a') && x.kind == "Synth Pad", "file: its plug-in and its kind of sound");
  check(!readVstPreset((root / "Maker" / "Zed" / "broken.vstpreset").string(), x), "file: one that is none");

  std::vector<PresetWant> W{{"vst3~a", "/V/Zed.vst3", A, "Zed", "Maker", "1", true, false}, {"vst3~b", "/V/Yon.vst3", B, "Yon", "Maker", "1", false, false}, {"vst3~c", "au:1", "au:1", "AU Thing", "Apple Inc", "1", true, true}, {"vst3~d", "/V/Bad.vst3", "D", "Bad", "", "1", true, false}};
  std::atomic<int> opened{0};
  const auto reader = [&](const std::string& path, const std::string&, const std::string& file, int, const std::function<bool()>& stopped) {
    ++opened;
    if (path == "/V/Bad.vst3") return false;
    if (path == "/V/Yon.vst3") { while (!stopped()) std::this_thread::sleep_for(std::chrono::milliseconds(2)); return false; }
    std::ofstream(file, std::ios::binary) << "list:LD_HOT\tLD_HOT\nlist:Init\tInit\n";
    return true;
  };
  auto run = [](PresetWork& w) { std::map<std::string, PresetGot> m; w.wait(20); for (auto& g : w.take()) m[g.type] = std::move(g); return m; };
  const std::string dir = out + "/kept";
  {
    PresetWork w(dir, reader, {});
    w.setFolders({root.string(), out + "/not there"});
    w.look(W, true);
    auto m = run(w);
    check(m.size() == 4 && opened == 0 && m["vst3~a"].unread && !m["vst3~c"].unread, "files first: no plug-in is opened for them");
    std::map<std::string, std::string> n;
    for (auto& p : m["vst3~a"].presets) n[p.name] = p.folder;
    check(n == std::map<std::string, std::string>{{"Deep One", "Bass"}, {"Lost", "Other"}, {"Warm One", "Pads"}}, "files: found in any folder, sorted by what they or their folders say");
    check(m["vst3~b"].presets.size() == 1 && m["vst3~b"].presets[0].folder == "Halls", "files: a plug-in's id in small or capital letters");
    check(m["vst3~c"].presets.size() == 1 && m["vst3~c"].presets[0].name == "Hot" && m["vst3~c"].presets[0].folder == "Leads", "files: an Audio Unit's by its folders");
    auto go = std::make_shared<std::atomic<bool>>(false);
    w.read("vst3~a", go);
    w.read("vst3~d", go);
    m = run(w);
    check(opened == 2 && m["vst3~a"].ended && !m["vst3~a"].unread && m["vst3~a"].presets.size() == 5 && m["vst3~a"].presets[1].id == "list:Init", "lists: a plug-in is opened once, its own list comes to its files");
    check(m["vst3~d"].ended && m["vst3~d"].presets.empty() && !m["vst3~d"].unread, "lists: one that crashes has none");
    auto stop = std::make_shared<std::atomic<bool>>(false);
    w.read("vst3~b", stop);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    *stop = true;
    m = run(w);
    check(m["vst3~b"].ended && m["vst3~b"].unread, "lists: one that was stopped is read another time");
    w.show(false);
    m = run(w);
    bool own = false;
    for (auto& p : m["vst3~a"].presets) own = own || p.name == "WARM_ONE";
    check(own && opened == 3, "the plug-in's own names, without opening anything");
  }
  opened = 0;
  {
    PresetWork w(dir, reader, {});
    w.setFolders({root.string()});
    auto U = W;
    w.look(U, true);
    auto m = run(w);
    check(m["vst3~a"].presets.size() == 5 && !m["vst3~a"].unread && !m["vst3~d"].unread && m["vst3~b"].unread && opened == 0, "the next start: everything is there at once");
    U[0].stamp = "2";
    w.look(U, true);
    m = run(w);
    check(m["vst3~a"].unread && m["vst3~a"].presets.size() == 3, "an updated plug-in is read again");
    w.look(W, true, true);
    m = run(w);
    check(m["vst3~a"].unread && m["vst3~d"].unread, "Read again forgets what was kept");
  }

  // ---- many
  {
    std::vector<RawPreset> r;
    const char* a[] = {"BA", "LD", "PD", "PL"};
    for (int i = 0; i < 50000; ++i) { const std::string n = std::string(a[i % 4]) + "_SOUND NUMBER_" + std::to_string(i); r.push_back({"list:" + n, n, "", ""}); }
    const auto t = std::chrono::steady_clock::now();
    const size_t n = showPresets(r, "Zed", "", true, true).size();
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
    check(n == 50000 && ms < 5000, "50,000 names tidied in " + std::to_string((int)ms) + " ms (on the worker)");
  }
  std::printf("%d failed\n", gFails);
  return gFails ? 1 : 0;
}
