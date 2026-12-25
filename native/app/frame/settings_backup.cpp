#include "frame/settings_backup.h"

#include <cstdio>
#include <ctime>
#include <set>

#include "frame/settings.h"

namespace fn::frame {
namespace {
const char* kKind = "audiolab-settings-backup";  // the web app's files have the same mark
Json toJson(const SettingsBackup& b) {
  Json j = Json::object();
  j.set("kind", kKind).set("native", Json(true)).set("v", b.version).set("at", Json((double)b.at)).set("why", b.why).set("values", b.values);
  return j;
}
bool soundCard(const std::string& id) { return id == "audio.output" || id == "audio.input"; }
}  // namespace

bool ownData(const Prefs& p, const std::string& id) {
  if (id == "audio.deviceVolume") return true;  // read from the sound card: no backup or reset may make it loud
  if (id == "workshop.commands" || findSetting(id)) return false;
  // hidden and renamed controls, and choices made in a window of their own
  if (id.rfind("ui.hide.", 0) == 0 || id.rfind("ui.name.", 0) == 0 || id.rfind("ui.order.", 0) == 0 || id.rfind("ui.space.", 0) == 0 || id.rfind("ui.picture.", 0) == 0 || id == "ui.extras" || id == "ui.bars") return false;
  if (id == "automation.mode" || id == "automation.glide" || id == "loud.target" || id == "transport.flash") return false;
  if (id == "arrange.masterScale") return true;  // the Master row's height: part of the arrangement, not a setting
  const Json* d = p.defaultOf(id);
  return !d || (d->type != Json::Bool && d->type != Json::Num) || id.rfind("window.", 0) == 0;
}

std::string backupTime(long long at) {
  const std::time_t t = (std::time_t)at;
  const std::tm* l = std::localtime(&t);
  char b[48] = "";
  if (l) std::strftime(b, sizeof b, "%d %b %Y, %H:%M", l);
  return b[0] == '0' ? b + 1 : b;
}

Json SettingsBackups::now() const {
  Json v = Json::object();
  for (auto& id : fP.changedIds()) if (!ownData(fP, id)) v.set(id, fP.get(id));
  return v;
}

std::vector<SettingsBackup> SettingsBackups::list() const {
  std::vector<SettingsBackup> out;
  std::string t;
  if (!readFile(path(), &t)) return out;
  bool ok = false;
  const Json j = Json::parse(t, &ok);
  if (ok) for (auto& x : j.a) {
    SettingsBackup b;
    if (fromText(x.dump(), b, nullptr)) { b.fromFile = false; out.push_back(std::move(b)); }
  }
  return out;
}

bool SettingsBackups::keep(const std::string& why, long long at) {
  std::vector<SettingsBackup> all = list();
  SettingsBackup b;
  b.at = at; b.why = why; b.version = fVersion; b.values = now();
  all.insert(all.begin(), std::move(b));
  if (all.size() > KEEP) all.resize(KEEP);
  Json j = Json::array();
  for (auto& x : all) j.push(toJson(x));
  return writeFileAtomic(path(), j.dump(true));
}

std::vector<std::string> SettingsBackups::differences(const SettingsBackup& b) const {
  std::vector<std::string> out;
  std::set<std::string> ids;
  for (auto& id : fP.changedIds()) ids.insert(id);
  for (auto& kv : b.values.o) ids.insert(kv.first);
  for (auto& id : ids) {
    if (ownData(fP, id) || (b.fromFile && soundCard(id))) continue;
    const Json* v = b.values.find(id);
    const Json* d = fP.defaultOf(id);
    const Json then = v ? *v : d ? *d : Json(), is = fP.get(id);
    if (then.dump() == is.dump()) continue;
    out.push_back(settingName(id) + ": " + (id == "workshop.commands" ? "different" : settingText(id, is) + " now, " + settingText(id, then) + " in the backup"));
  }
  return out;
}

int SettingsBackups::restore(const SettingsBackup& b) {
  int n = 0;
  auto put = [&](const std::string& id, const Json* v) {
    if (ownData(fP, id) || (b.fromFile && soundCard(id))) return;
    const std::string was = fP.get(id).dump();
    const Json* d = fP.defaultOf(id);
    if (v && (!d || d->type == v->type)) fP.set(id, *v); else fP.reset(id);
    n += fP.get(id).dump() != was;
  };
  for (auto& id : fP.changedIds()) if (!b.values.find(id)) put(id, nullptr);
  for (auto& kv : b.values.o) put(kv.first, &kv.second);
  return n;
}

int SettingsBackups::resetAll(bool shortcutsToo) {
  int n = 0;
  for (auto& id : fP.changedIds()) {
    if (ownData(fP, id) || (id == "workshop.commands" && !shortcutsToo)) continue;
    fP.reset(id);
    ++n;
  }
  return n;
}

std::string SettingsBackups::fileText(const SettingsBackup& b) const {
  SettingsBackup f = b;
  f.values = Json::object();
  for (auto& kv : b.values.o) if (!soundCard(kv.first)) f.values.set(kv.first, kv.second);
  return toJson(f).dump(true);
}

bool SettingsBackups::fromText(const std::string& text, SettingsBackup& b, std::string* why) {
  bool ok = false;
  const Json j = Json::parse(text, &ok);
  auto no = [&](const char* t) { if (why) *why = t; return false; };
  if (!ok) return no("It is not a settings file, or it is damaged");
  if (j.get("kind") != kKind) return no("It is not a settings file of Fortuan");
  const Json* v = j.find("values");
  if (!v || v->type != Json::Obj) return no("It comes from the old app, whose settings have other names");
  b.at = (long long)j.getNum("at"); b.why = j.get("why"); b.version = j.get("v"); b.values = *v; b.fromFile = true;
  return true;
}

}  // namespace fn::frame
