// Fortuan Native: the recordings an own preset needs (preset_sounds.h).
#include "core/preset_sounds.h"

#include <filesystem>
#include <map>
#include <vector>

#include "core/templates.h"
#include "files/audio.h"
#include "pf421.h"
#include "song/song.h"

namespace fn::presetsounds {
namespace fs = std::filesystem;
using fm::Value;

namespace {
std::string str(const fs::path& p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); }

// v with every text that names one of the song's sounds under a new name
Value renamed(const Value& v, const song::Song& song, std::map<std::string, std::string>& names) {
  if (v.isStr()) {
    const std::string s(v.str());
    if (s.empty() || song.wavPath(s).empty()) return v;
    std::string& to = names[s];
    if (to.empty()) to = "p" + fm::pf::uuid().substr(0, 8) + fm::pf::uuid().substr(9, 4);
    return Value::str(to);
  }
  if (v.isArr()) {
    std::vector<Value> xs;
    for (size_t i = 0; i < v.size(); ++i) xs.push_back(renamed(v.at(i), song, names));
    return fm::makeArr(std::move(xs));
  }
  Value out = v;
  if (const fm::ObjRep* o = v.obj())
    for (uint32_t i = 0; i < o->size(); ++i) {
      const Value a = o->valAt(i), b = renamed(a, song, names);
      if (!b.sameNode(a)) out = fm::objWith(out, o->keyAt(i), b);
    }
  return out;
}

Value obj(std::vector<std::pair<const char*, Value>> kv) {
  fm::ObjBuilder o;
  for (auto& [k, x] : kv) o.set(fm::key(k), std::move(x));
  return o.build();
}

struct Clean {  // the unpacked sounds, away again at the end
  std::string d;
  ~Clean() { std::error_code e; fs::remove_all(fs::u8path(d), e); }
};
bool plain(const std::string& file) { return !file.empty() && file.find_first_of("/\\") == std::string::npos && file[0] != '.'; }
}  // namespace

std::string keep(const std::string& dir, const song::Song& song, bool inst, Value& v, std::string& err) {
  err.clear();
  std::map<std::string, std::string> names;
  const Value own = renamed(v, song, names);
  if (names.empty()) return "";
  std::error_code ec;
  fs::create_directories(fs::u8path(dir), ec);
  const std::string id = fm::pf::uuid(), file = id + ".421";
  Clean tmp{str(fs::u8path(dir) / ("tmp-" + id))};
  const Value track = obj({{"id", Value::str("p")}, {"name", Value::str("Preset")}, {"kind", Value::str("inst")},
                           {"inst", inst ? own : obj({{"preset", Value::str("saw")}})},
                           {"fx", inst ? fm::emptyArr() : fm::makeArr({obj({{"id", Value::str("f")}, {"p", own}})})},
                           {"clips", fm::emptyArr()}});
  song::Song out;
  if (!out.openValue(obj({{"bpm", Value::num(120)}, {"tracks", fm::makeArr({track})}}), "Preset")) { err = "the preset's sounds could not be written"; return ""; }
  std::string e;
  out.writeAudio(tmp.d, e);
  for (auto& [from, to] : names) {
    files::Pcm p;
    if (!files::readAudio(song.wavPath(from), p, err) || out.addAudioAs(to, p.L, p.R, p.sr, err).empty()) return "";
  }
  if (!out.saveCopy(str(fs::u8path(dir) / file), err)) return "";
  err.clear();
  v = own;
  return file;
}

bool bring(const std::string& dir, const std::string& file, song::Song& song, std::string& err) {
  if (!plain(file)) { err = "the preset names no sounds"; return false; }
  song::Song in;
  if (!in.open(str(fs::u8path(dir) / file), err)) return false;
  Clean tmp{str(fs::u8path(dir) / ("tmp-" + fm::pf::uuid()))};
  std::string e;
  in.writeAudio(tmp.d, e);
  return tpl::copySounds(in, song, in.value().get("tracks"), err);
}

void drop(const std::string& dir, const std::string& file) {
  std::error_code e;
  if (plain(file)) fs::remove(fs::u8path(dir) / file, e);
}

}  // namespace fn::presetsounds
