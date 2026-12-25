// Fortuan Native (task NUI stage 13): VST3 plug-ins in the native app (see plugins.h).
#include "plugins/plugins.h"

#include "yoga/Yoga.h"
#include "core/safe_text.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <set>
#include <sstream>
#include <utility>

#include "core/ui/materials.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRRect.h"
#include "core/ui/win_tab.h"
#include "devices/plug_face.h"
#include "devices/plug_presets.h"
#include "song/song.h"

namespace fn::plug {
using namespace fn::ui;

namespace {
std::string lower(std::string s) {
  for (auto& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
std::string baseName(const std::string& p) {
  size_t i = p.find_last_of("/\\");
  std::string b = i == std::string::npos ? p : p.substr(i + 1);
  if (b.size() > 5 && (lower(b.substr(b.size() - 5)) == ".vst3" || lower(b.substr(b.size() - 5)) == ".clap")) b.resize(b.size() - 5);
  return b;
}
bool okOf(const Json& a) { auto* o = a.find("ok"); return o && o->boolean(); }
std::string errOf(const Json& a) { return a.get("error", "no answer"); }
std::vector<Value> valsOf(const Json* v) {
  std::vector<Value> out;
  if (!v || v->type != Json::Arr) return out;
  for (auto& e : v->a)
    if (e.type == Json::Arr && e.a.size() >= 2) out.push_back({(uint32_t)e.a[0].num(), e.a[1].num(), e.a.size() > 2 ? e.a[2].str() : ""});
  return out;
}
}  // namespace

// =============================================================================================== scan list
const char* failKindName(Failed::Kind k) {
  switch (k) {
    case Failed::Intel: return "Intel only";
    case Failed::Slow: return "too slow to load";
    case Failed::Crash: return "crashed while loading";
    default: return "did not load";
  }
}

std::string formatOf(const std::string& path) {
  if (path.compare(0, 3, "au:") == 0) return "au";
  return path.size() > 5 && lower(path.substr(path.size() - 5)) == ".clap" ? "clap" : "vst3";
}
const char* formatName(const std::string& f) { return f == "au" ? "AU" : f == "clap" ? "CLAP" : "VST3"; }
std::vector<std::string> formatsHere() {
#ifdef __APPLE__
  return {"vst3", "clap", "au"};
#else
  return {"vst3", "clap"};
#endif
}

ScanList parseScan(const Json& a, const ScanList* before) {
  ScanList l;
  l.looked = (int)a.getNum("looked");
  l.hostArch = a.get("hostArch");
  if (auto* f = a.find("folders")) for (auto& x : f->a) l.folders.push_back(x.str());
  if (auto* b = a.find("bundles")) {
    for (auto& r : b->a) {
      const std::string path = r.get("path");
      l.seconds += r.getNum("seconds");
      if (const std::string st = r.get("stamp"); !st.empty()) l.files[path] = st;
      if (auto* same = r.find("same"); same && same->boolean() && before) {
        for (auto& p : before->plugins) if (p.path == path) l.plugins.push_back(p);
        for (auto& f : before->bad) if (f.path == path) l.bad.push_back(f);
        continue;
      }
      bool ok = r.find("ok") && r.find("ok")->boolean();
      if (!ok) {
        Failed f;
        f.path = path;
        f.why = r.get("error");
        auto flag = [&](const char* k) { auto* j = r.find(k); return j && j->boolean(); };
        f.kind = flag("wrongArch") ? Failed::Intel : flag("timedOut") ? Failed::Slow : flag("crashed") ? Failed::Crash : Failed::Other;
        l.bad.push_back(f);
        continue;
      }
      if (auto* ps = r.find("plugins")) {
        for (auto& p : ps->a) {
          Found x;
          x.path = path;
          x.name = p.get("name");
          x.vendor = p.get("vendor");
          x.version = p.get("version");
          x.uid = p.get("uid");
          x.cats = p.get("categories");
          auto* i = p.find("instrument"); x.inst = i && i->boolean();
          auto* e = p.find("effect"); x.fx = e && e->boolean();
          x.ara = p.find("ara") && p.find("ara")->type == Json::Obj;
          if (x.name.empty()) x.name = baseName(path);
          l.plugins.push_back(x);
        }
      }
    }
  }
  std::sort(l.plugins.begin(), l.plugins.end(), [](const Found& a, const Found& b) { return lower(a.name) < lower(b.name); });
  return l;
}

Json scanToJson(const ScanList& l) {
  Json j = Json::object();
  j.set("hostArch", Json(l.hostArch)).set("seconds", Json(l.seconds)).set("when", Json((double)l.when)).set("looked", Json(l.looked));
  Json files = Json::object();
  for (auto& f : l.files) files.set(f.first, Json(f.second));
  j.set("files", files);
  Json f = Json::array();
  for (auto& s : l.folders) f.push(Json(s));
  j.set("folders", f);
  Json ps = Json::array();
  for (auto& p : l.plugins) {
    Json o = Json::object();
    o.set("name", Json(p.name)).set("vendor", Json(p.vendor)).set("version", Json(p.version)).set("path", Json(p.path))
        .set("uid", Json(p.uid)).set("cats", Json(p.cats)).set("inst", Json(p.inst)).set("fx", Json(p.fx)).set("ara", Json(p.ara));
    ps.push(o);
  }
  j.set("plugins", ps);
  Json bad = Json::array();
  for (auto& b : l.bad) {
    Json o = Json::object();
    o.set("path", Json(b.path)).set("why", Json(b.why)).set("kind", Json((int)b.kind));
    bad.push(o);
  }
  j.set("bad", bad);
  return j;
}

ScanList scanFromJson(const Json& j) {
  ScanList l;
  l.hostArch = j.get("hostArch");
  l.seconds = j.getNum("seconds");
  l.when = (int64_t)j.getNum("when");
  l.looked = (int)j.getNum("looked");
  if (auto* f = j.find("files")) for (auto& kv : f->o) l.files[kv.first] = kv.second.str();
  if (auto* f = j.find("folders")) for (auto& x : f->a) l.folders.push_back(x.str());
  if (auto* ps = j.find("plugins"))
    for (auto& p : ps->a) {
      Found x;
      x.name = p.get("name"); x.vendor = p.get("vendor"); x.version = p.get("version"); x.path = p.get("path");
      x.uid = p.get("uid"); x.cats = p.get("cats");
      auto b = [&](const char* k) { auto* v = p.find(k); return v && v->boolean(); };
      x.inst = b("inst"); x.fx = b("fx"); x.ara = b("ara");
      l.plugins.push_back(x);
    }
  if (auto* bs = j.find("bad"))
    for (auto& b : bs->a) {
      Failed f;
      f.path = b.get("path"); f.why = b.get("why");
      f.kind = (Failed::Kind)std::clamp((int)b.getNum("kind", 3), 0, 3);
      l.bad.push_back(f);
    }
  return l;
}

// =============================================================================================== PluginHost
namespace { PluginHost* gHost = nullptr; }
PluginHost* PluginHost::current() { return gHost; }

PluginHost::PluginHost(song::Engine& e, std::string dir) : fE(e), fDir(std::move(dir)) {
  gHost = this;
  for (auto& f : formatsHere()) fFormats.insert(f);
  fE.onEvent = [this](const std::string& l) { event(l); };
  if (!fDir.empty()) {
    std::ifstream f(fDir + "/plugins.json", std::ios::binary);
    if (f) {
      std::stringstream ss;
      ss << f.rdbuf();
      bool ok = false;
      Json j = Json::parse(ss.str(), &ok);
      if (ok) fList = scanFromJson(j);
      offer();
    }
  }
}

PluginHost::~PluginHost() {
  if (gHost == this) gHost = nullptr;
  fE.onEvent = nullptr;
  song::setAraFilter(nullptr);
}

void PluginHost::save() {
  if (fDir.empty()) return;
  std::string tmp = fDir + "/plugins.json.tmp";
  { std::ofstream f(tmp, std::ios::binary); f << scanToJson(fList).dump(true); }
  std::rename(tmp.c_str(), (fDir + "/plugins.json").c_str());
}

void PluginHost::setSafeMode(bool on) {
  fSafe = on;
  fE.setPluginsOff(on);
  if (on) setAraClips(false);
}

void PluginHost::send(Json cmd, std::function<void(const Json&)> done) {
  ++fSent;
  fLast = cmd.dump();
  fE.send(fLast, [done](const std::string& line) {
    bool ok = false;
    Json a = Json::parse(line, &ok);
    if (!ok) { a = Json::object(); a.set("ok", Json(false)).set("error", Json("the engine's answer was not JSON")); }
    if (done) done(a);
  });
}

namespace {
std::string joined(const std::vector<std::string>& v, char sep) {
  std::string s;
  for (auto& x : v) s += (s.empty() ? "" : std::string(1, sep)) + x;
  return s;
}
}  // namespace

void PluginHost::scan(Done done, const std::vector<std::string>& folders) {
  Json c = Json::object();
  if (!folders.empty()) c.set("folders", Json(joined(folders, '|')));
  start(std::move(c), {}, std::move(done));
}

void PluginHost::look(Done done, const std::string& again) {
  if (fScanning && again.empty()) { fNext = done ? std::move(done) : [](const std::string&) {}; return; }
  auto known = fList.files;
  known.erase(again);
  start(Json::object(), known, std::move(done));
}

void PluginHost::start(Json c, const std::map<std::string, std::string>& known, Done done) {
  if (fSafe) { if (done) done("safe mode: plug-ins are off"); return; }
  if (fScanning) { if (done) done("a scan is already running"); return; }
  fScanning = true;
  fProg = {};
  std::string k;
  for (auto& f : known) k += f.first + "\t" + f.second + "\n";
  c.set("cmd", Json("plugins")).set("timeout", Json(30)).set("formats", Json(joined({fFormats.begin(), fFormats.end()}, ',')));
  if (!k.empty()) c.set("known", Json(k));
  if (!fMore.empty()) c.set("more", Json(joined(fMore, '|')));
  send(c, [this, done, asked = fFormats](const Json& a) {
    fScanning = false;
    if (!okOf(a)) { moved(); if (done) done(errOf(a)); return; }
    ScanList l = parseScan(a, &fList);
    // a format that is switched off keeps what was found of it, so it is there at once when it is switched on again
    for (auto& p : fList.plugins) if (!asked.count(formatOf(p.path))) l.plugins.push_back(p);
    for (auto& b : fList.bad) if (!asked.count(formatOf(b.path))) l.bad.push_back(b);
    for (auto& f : fList.files) if (!asked.count(formatOf(f.first))) l.files.insert(f);
    std::stable_sort(l.plugins.begin(), l.plugins.end(), [](const Found& x, const Found& y) { return lower(x.name) < lower(y.name); });
    l.when = (int64_t)std::time(nullptr);
    fNews.clear();
    if (!fList.plugins.empty()) {  // what the browser offers now and did not offer before (not the AU of a VST3 that was there)
      std::set<std::string> had;
      for (auto& p : fList.plugins) had.insert(lower(p.name));
      for (auto& d : browserDefs(l, fFormats, fEvery)) if (had.insert(lower(d.name)).second) fNews.push_back(d.name);
    }
    const ScanList was = std::exchange(fList, std::move(l));
    offer();
    save();
    moved();
    if (onList) onList(was);
    if (done) done("");
    if (fNext) look(std::exchange(fNext, nullptr));
  });
  moved();
}

void PluginHost::offer() { dev::Catalog::setPlugins(browserDefs(fList, fFormats, fEvery), browserDefs(fList, {}, true)); }

void PluginHost::choose(std::set<std::string> formats, std::vector<std::string> more, bool every) {
  if (formats == fFormats && more == fMore && every == fEvery) return;
  fFormats = std::move(formats);
  fMore = std::move(more);
  fEvery = every;
  offer();
  moved();
}

void PluginHost::setList(ScanList l) {
  fList = std::move(l);
  offer();
  save();
  moved();
}

const Found* PluginHost::find(const std::string& path, const std::string& uid) const {
  for (auto& p : fList.plugins) if (p.path == path && (uid.empty() || p.uid == uid)) return &p;
  return nullptr;
}

void PluginHost::setAraClips(bool on) {
  fAra = on && !fSafe;
  if (fAra) song::setAraFilter([this](const std::string& path, const std::string& uid) { auto* f = find(path, uid); return f && f->ara; });
  else song::setAraFilter(nullptr);
}

void PluginHost::loaded(std::function<void(std::vector<Loaded>, std::string)> done) {
  Json c = Json::object();
  c.set("cmd", Json("pluglist"));
  send(c, [done](const Json& a) {
    std::vector<Loaded> out;
    if (!okOf(a)) { done(out, errOf(a)); return; }
    if (auto* l = a.find("loaded"))
      for (auto& e : l->a) {
        Loaded x;
        x.key = e.get("key");
        x.name = e.get("name");
        x.vendor = e.get("vendor");
        auto* i = e.find("instrument");
        x.inst = i && i->boolean();
        if (!x.key.empty()) out.push_back(x);
      }
    done(out, "");
  });
}

void PluginHost::params(const std::string& key, std::function<void(std::vector<Param>, std::vector<PresetRef>, std::string, std::string)> done) {
  Json c = Json::object();
  c.set("cmd", Json("plugparams")).set("key", Json(key));
  send(c, [done](const Json& a) {
    std::vector<Param> ps;
    std::vector<PresetRef> pr;
    if (!okOf(a)) { done(ps, pr, errOf(a), ""); return; }
    if (auto* l = a.find("params"))
      for (auto& e : l->a) {
        Param p;
        p.id = (uint32_t)e.getNum("id");
        p.name = e.get("n");
        p.unit = e.get("u");
        p.def = e.getNum("d");
        p.steps = (int)e.getNum("s");
        p.v = e.getNum("v");
        p.text = e.get("t");
        p.automatable = e.getNum("na", 0) == 0;
        p.ro = e.getNum("ro", 0) != 0;
        p.bypass = e.getNum("byp", 0) != 0;
        ps.push_back(p);
      }
    if (auto* l = a.find("presets"))
      for (auto& e : l->a) pr.push_back({(int)e.getNum("i"), e.get("n"), e.get("src") == "file", e.get("ref")});
    done(ps, pr, "", a.get("prs"));
  });
}

void PluginHost::set(const std::string& key, uint32_t id, double v, std::function<void(std::vector<Value>)> done) {
  Json c = Json::object();
  c.set("cmd", Json("plugset")).set("key", Json(key)).set("id", Json((double)id)).set("v", Json(std::clamp(v, 0.0, 1.0)));
  send(c, [this, key, done](const Json& a) {
    if (okOf(a)) touched(key);
    if (done) done(valsOf(a.find("vals")));
  });
}

void PluginHost::values(const std::string& key, std::function<void(std::vector<Value>, bool)> done) {
  Json c = Json::object();
  c.set("cmd", Json("plugvals")).set("key", Json(key));
  send(c, [done](const Json& a) {
    auto* all = a.find("all");
    done(valsOf(a.find("vals")), all && all->boolean());
  });
}

void PluginHost::preset(const std::string& key, const std::string& ref, std::function<void(std::vector<Value>, std::string)> done) {
  Json c = Json::object();
  c.set("cmd", Json("plugpreset")).set("key", Json(key)).set("ref", Json(ref));
  send(c, [this, key, done](const Json& a) {
    if (okOf(a)) touched(key);
    done(valsOf(a.find("vals")), okOf(a) ? "" : errOf(a));
  });
}

void PluginHost::state(const std::string& key, std::function<void(std::string)> done) {
  Json c = Json::object();
  c.set("cmd", Json("plugstate")).set("key", Json(key));
  send(c, [key, done](const Json& a) {
    const Json* s = a.find("states");
    const Json* x = s ? s->find(key) : nullptr;
    done(x ? x->get("state") : "");
  });
}

void PluginHost::load(const std::string& key, const std::string& state, std::function<void(std::string)> done) {
  Json c = Json::object();
  c.set("cmd", Json("plugload")).set("key", Json(key)).set("state", Json(state));
  send(c, [this, key, done](const Json& a) {
    if (okOf(a)) touched(key);
    done(okOf(a) ? "" : errOf(a));
  });
}

void PluginHost::editor(const std::string& key, const std::string& action, Json args, std::function<void(const Json&)> done) {
  if (fSafe && (action == "open" || action == "frame")) {
    if (done) { Json a = Json::object(); a.set("ok", Json(false)).set("error", Json("safe mode: plug-ins are off")); done(a); }
    return;
  }
  Json c = Json::object();
  c.set("cmd", Json("editor")).set("key", Json(key)).set("action", Json(action));
  if (args.type == Json::Obj) for (auto& kv : args.o) c.set(kv.first, kv.second);
  if (action == "open")
    done = [this, key, done = std::move(done)](const Json& a) {
      if (okOf(a)) { fWindows.insert(key); if (onWindow) onWindow(key); }
      if (done) done(a);
    };
  else if (action == "close" && fWindows.erase(key)) windowGone(key);  // (not every plug-in says what was changed in its window)
  send(c, std::move(done));
}

void PluginHost::windowGone(const std::string& key) {
  if (!fQuiet.erase(key)) { touched(key); return; }
  if (fTouched.count(key)) return;  // a hand was on it: that read comes anyway
  fItself.insert(key);              // read once more, as its own doing
  fTouched.insert(key);
  if (onTouched) onTouched();
}

void PluginHost::touched(const std::string& key) {
  fItself.erase(key);
  if (key.empty() || !fTouched.insert(key).second) return;
  if (onTouched) onTouched();
}

void PluginHost::readState(const std::string& key) {
  Json c = Json::object();
  c.set("cmd", Json("plugstate")).set("key", Json(key));
  ++fReading;
  // (still true when the answer comes: a hand on it meanwhile makes it an edit)
  send(c, [this, key, own = fItself.erase(key) > 0 && !handOn(key)](const Json& a) {
    --fReading;
    const Json* s = a.find("states");
    const Json* x = s ? s->find(key) : nullptr;
    if (x && onState && !x->get("state").empty()) onState(key, x->get("state"), own && byItself(key));
  });
}

void PluginHost::readTouched() {
  const auto keys = std::move(fTouched);
  fTouched.clear();
  for (auto& k : keys) readState(k);
}

bool PluginHost::settle(double seconds) {
  if (fSafe) return true;
  for (const std::string& k : fWindows) if (fTouched.insert(k).second && fQuiet.count(k)) fItself.insert(k);  // (one the app opened: its own doing)
  if (fTouched.empty() && !fReading) return true;
  readTouched();
  return fE.waitFor([this] { return fReading == 0; }, seconds);
}

void PluginHost::listen(const std::string& key, void* owner, Listener l) { fListen.push_back({key, owner, std::move(l)}); }
void PluginHost::unlisten(void* owner) {
  fListen.erase(std::remove_if(fListen.begin(), fListen.end(), [owner](const L& x) { return x.owner == owner; }), fListen.end());
}

void PluginHost::event(const std::string& line) {
  bool ok = false;
  Json e = Json::parse(line, &ok);
  if (!ok) return;
  const std::string ev = e.get("ev"), key = e.get("key");
  if (key == kListenKey) return;
  if (ev == "ara") { if (onAra) onAra(e); return; }  // task ARA
  if (ev == "scan") {
    fProg = {(int)e.getNum("done"), (int)e.getNum("all"), e.get("name")};
    moved();
    return;
  }
  if (ev == "plugstate") {  // the engine let a plug-in go: how it was left
    const bool own = fItself.count(key) && byItself(key);
    fTouched.erase(key);
    fItself.erase(key);
    if (onState && !e.get("state").empty()) onState(key, e.get("state"), own);
    return;
  }
  if (ev == "plug" && (e.get("k") == "end" || e.get("k") == "preset")) {
    const bool own = e.getNum("new", 0) != 0 && byItself(key);
    touched(key);
    if (own) fItself.insert(key);
  }
  // a click, key or scroll went into its own window: from here a window the app opened by itself is a hand on it too
  // and it is asked for its settings once it rests: many plug-ins do not report a knob that is no parameter (Phase Plant)
  if (ev == "editor" && e.find("hand")) { fQuiet.erase(key); touched(key); return; }
  if (ev == "editor" && e.find("open") && !e.find("open")->boolean() && fWindows.erase(key)) windowGone(key);
  auto copy = fListen;  // a listener may unlisten
  for (auto& x : copy) {
    if (x.key != key) continue;
    if (ev == "plug" && x.l.plug) x.l.plug(e.get("k"), (uint32_t)e.getNum("id"));
    if (ev == "editor" && x.l.editor) {
      auto* o = e.find("open");
      x.l.editor(o && o->boolean(), (int)e.getNum("width"), (int)e.getNum("height"));
    }
  }
}

void PluginHost::setAppShown(bool shown) {
  if (shown == fShown) return;
  fShown = shown;
  Json a = Json::object();
  a.set("shown", Json(shown));
  editor("", "app", a);
}

// =============================================================================================== description
// the group a parameter belongs to: its name's prefix before ':' '|' '/' ' - ', or its first word when >= 3 share it
std::string groupOf(const std::string& n, const std::vector<std::string>& names) {
  for (const char* sep : {":", "|", "/", " - "}) {
    size_t i = n.find(sep);
    if (i != std::string::npos && i > 0 && i < 24) {
      std::string g = n.substr(0, i);
      while (!g.empty() && g.back() == ' ') g.pop_back();
      if (!g.empty()) return g;
    }
  }
  size_t sp = n.find(' ');
  if (sp != std::string::npos && sp > 1) {
    std::string w = n.substr(0, sp);
    int same = 0;
    for (auto& m : names) if (m.compare(0, w.size() + 1, w + " ") == 0 && ++same >= 3) return w;
  }
  return "";
}

std::vector<dev::DeviceDef> browserDefs(const ScanList& l, const std::set<std::string>& formats, bool every) {
  std::vector<dev::DeviceDef> out;
  // the same plug-in as VST3, CLAP and AU: once, in the first format of formatsHere(). "FabFilter Pro-Q 4" is "Pro-Q 4"
  auto rank = [](const std::string& f) { const auto h = formatsHere(); return (int)(std::find(h.begin(), h.end(), f) - h.begin()); };
  auto same = [](const Found& p) {
    std::string n = lower(p.name), v = lower(p.vendor);
    if (!v.empty() && n.size() > v.size() + 1 && n.compare(0, v.size() + 1, v + " ") == 0) n.erase(0, v.size() + 1);
    return n + (p.inst ? "|i" : "|f");
  };
  auto used = [&](const Found& p) { return formats.empty() || formats.count(formatOf(p.path)); };
  std::map<std::string, int> best;
  if (!every)
    for (auto& p : l.plugins)
      if (used(p)) {
        const int r = rank(formatOf(p.path));
        auto it = best.emplace(same(p), r).first;
        it->second = std::min(it->second, r);
      }
  for (auto& p : l.plugins) {
    const std::string f = formatOf(p.path);
    if (!used(p) || (!every && best[same(p)] != rank(f))) continue;
    dev::DeviceDef d = pluginDef(p.name, p.vendor, p.inst, {}, {});
    d.type = dev::plugType(p.path, p.uid);
    d.path = p.path;
    d.uid = p.uid;
    d.group = dev::plugGroup(p.cats);
    d.cats = p.cats;
    d.desc = p.vendor + (p.vendor.empty() ? "" : " \xC2\xB7 ") + formatName(f) + (p.version.empty() ? "" : " \xC2\xB7 version " + p.version) + (p.ara ? " \xC2\xB7 ARA" : "");
    out.push_back(std::move(d));
  }
  return out;
}

void takePresets(dev::DeviceDef& d, const std::vector<dev::PlugPreset>& v) {
  std::set<std::string> had;
  for (auto& p : d.presets) had.insert(p.id);
  for (auto& p : v) {
    if (!had.insert(p.id).second) continue;
    dev::Preset q;
    q.id = p.id;
    q.name = p.name;
    q.folder = p.folder;
    d.presets.push_back(std::move(q));
  }
}

dev::DeviceDef pluginDef(const std::string& name, const std::string& vendor, bool inst, const std::vector<Param>& ps,
                         const std::vector<PresetRef>& presets) {
  dev::DeviceDef d;
  d.type = "vst3";
  d.name = name.empty() ? "Plug-in" : name;
  d.group = "Plug-ins";
  d.desc = vendor;
  d.inst = inst;
  d.family = dev::Family::Plugin;
  d.color = inst ? 0xff5f8fd8 : 0xff9a7bd0;
  std::vector<std::string> names;
  for (auto& p : ps) names.push_back(p.name);
  // groups in the order they first appear; parameters without a group go to "Main"
  std::vector<std::pair<std::string, std::vector<const Param*>>> groups;
  // a plug-in may offer every MIDI controller of every channel as a parameter ("CC 1", "MIDI CC 0|1"): no dials for those
  auto cc = [](const std::string& n) {
    size_t i = n.compare(0, 5, "MIDI ") == 0 ? 5 : 0;
    if (n.compare(i, 2, "CC") != 0) return false;
    i += 2;
    if (i < n.size() && n[i] == ' ') ++i;
    return i < n.size() && n[i] >= '0' && n[i] <= '9';
  };
  const bool noCc = std::count_if(names.begin(), names.end(), cc) >= 100;
  for (auto& p : ps) {
    if (p.ro || (noCc && cc(p.name))) continue;
    std::string g = groupOf(p.name, names);
    if (g.empty()) g = "Main";
    auto it = std::find_if(groups.begin(), groups.end(), [&](auto& x) { return x.first == g; });
    if (it == groups.end()) { groups.push_back({g, {}}); it = groups.end() - 1; }
    it->second.push_back(&p);
  }
  // small groups fold into "Main" so the tab bar stays short
  if (groups.size() > 1) {
    std::vector<std::pair<std::string, std::vector<const Param*>>> merged;
    std::vector<const Param*> rest;
    for (auto& g : groups) {
      if (g.second.size() < 3 && g.first != "Main") rest.insert(rest.end(), g.second.begin(), g.second.end());
      else merged.push_back(g);
    }
    if (!rest.empty()) {
      auto it = std::find_if(merged.begin(), merged.end(), [](auto& x) { return x.first == "Main"; });
      if (it == merged.end()) merged.insert(merged.begin(), {"Main", rest});
      else it->second.insert(it->second.end(), rest.begin(), rest.end());
    }
    groups.swap(merged);
  }
  constexpr size_t kPerTab = 24;  // four rows of six dials
  for (auto& [g, list] : groups) {
    for (size_t at = 0; at < list.size(); at += kPerTab) {
      dev::Tab t;
      size_t n = (list.size() + kPerTab - 1) / kPerTab;
      t.name = n > 1 ? g + " " + std::to_string(at / kPerTab + 1) : g;
      dev::Section s;
      for (size_t i = at; i < std::min(list.size(), at + kPerTab); ++i) {
        const Param& p = *list[i];
        std::string k = "p" + std::to_string(p.id);
        std::string label = p.name;
        if (g != "Main" && label.compare(0, g.size(), g) == 0) {  // "Osc 1: Pitch" in tab "Osc 1" -> "Pitch"
          label = label.substr(g.size());
          while (!label.empty() && (label[0] == ' ' || label[0] == ':' || label[0] == '|' || label[0] == '/' || label[0] == '-')) label.erase(0, 1);
          if (label.empty()) label = p.name;
        }
        if (p.steps == 1) {
          dev::ChoiceDef c;
          c.k = k;
          c.label = label;
          c.check = true;
          d.choices.push_back(c);
          s.choices.push_back(k);
        } else {
          dev::ParamDef q;
          q.k = k;
          q.label = label;
          q.unit = p.unit;
          q.lo = 0;
          q.hi = 1;
          q.def = p.def;
          d.params.push_back(q);
          s.params.push_back(k);
        }
      }
      t.sections.push_back(s);
      d.tabs.push_back(t);
    }
  }
  if (d.tabs.empty()) d.tabs.push_back(dev::Tab{"Main", "", {dev::Section{}}});
  std::vector<dev::RawPreset> raw;
  for (auto& p : presets) raw.push_back(dev::rawPreset(p.ref, p.name));
  takePresets(d, dev::showPresets(raw, name, vendor, inst, dev::presetsTidied()));
  return d;
}

// =============================================================================================== Remote Controls
Json RcState::toJson() const {
  Json j = Json::object();
  j.set("pg", Json(pg));
  Json ps = Json::array();
  for (auto& p : pages) {
    Json o = Json::object();
    o.set("n", Json(p.name));
    Json s = Json::array();
    for (int id : p.ids) s.push(id < 0 ? Json() : Json((double)id));
    o.set("s", s);
    ps.push(o);
  }
  j.set("pages", ps);
  return j;
}

RcState RcState::fromJson(const Json& j) {
  RcState r;
  r.pg = (int)j.getNum("pg");
  if (auto* ps = j.find("pages"))
    for (auto& p : ps->a) {
      RcPage q;
      q.name = p.get("n");
      if (auto* s = p.find("s"))
        for (size_t i = 0; i < s->a.size() && i < 8; ++i) q.ids[i] = s->a[i].type == Json::Num ? (int)s->a[i].n : -1;
      r.pages.push_back(q);
    }
  if (r.pages.empty()) r.pages.push_back({"Page 1", {-1, -1, -1, -1, -1, -1, -1, -1}});
  r.pg = std::clamp(r.pg, 0, (int)r.pages.size() - 1);
  return r;
}

RcState RcState::defaults(const std::vector<Param>& ps) {
  RcState r;
  std::vector<std::string> names;
  for (auto& p : ps) names.push_back(p.name);
  for (auto& p : ps) {
    if (p.ro || p.bypass || !p.automatable) continue;
    std::string g = groupOf(p.name, names);
    if (g.empty()) g = "Main";
    auto it = std::find_if(r.pages.begin(), r.pages.end(), [&](const RcPage& x) { return x.name == g; });
    if (it == r.pages.end()) {
      if (r.pages.size() >= 8) continue;
      r.pages.push_back({g, {-1, -1, -1, -1, -1, -1, -1, -1}});
      it = r.pages.end() - 1;
    }
    for (int& s : it->ids) if (s < 0) { s = (int)p.id; break; }
  }
  if (r.pages.empty()) r.pages.push_back({"Page 1", {-1, -1, -1, -1, -1, -1, -1, -1}});
  return r;
}

// =============================================================================================== PluginDevice
PluginDevice::PluginDevice(PluginHost& host, Loaded who) : fH(host), fWho(std::move(who)) {
  padding(6).gap(6).alignItems(3);
  View* top = add<View>();
  top->row().alignItems(1).gap(6);
  auto* name = top->add<Label>(fWho.name.empty() ? "Plug-in" : fWho.name, 3, Label::Ink, 600);
  name->grow(1).shrink(1);
  if (!fWho.vendor.empty()) top->add<Label>(fWho.vendor, 1, Label::Mut);
  auto* ed = top->add<Button>("Plug-in window", [this] { openEditor(); });
  ed->tip = fH.windows() ? "Show the plug-in's own window in the app" : "Plug-in windows open in the Mac and Windows apps";
  fRcBtn = top->add<Button>("Remote Controls", [this] { showRc(!fRcOn); });
  fRcBtn->tip = "Pages of 8 dials you choose (Bitwig style)";
  fStatus = add<Label>("Reading the plug-in's parameters…", 1, Label::Mut);
  fDH.changed = [this](const dev::DeviceState& s, const std::string& k) {
    if (k == "preset") {
      if (s.preset.empty()) return;
      fH.preset(fWho.key, s.preset, [this](std::vector<Value> v, std::string err) {
        if (!err.empty()) { if (window()) window()->notify("Preset: " + err, 2); return; }
        applyValues(v);
      });
      return;
    }
    std::string pk = k.rfind("c:", 0) == 0 ? k.substr(2) : k;
    if (pk.size() < 2 || pk[0] != 'p') return;
    uint32_t id = (uint32_t)std::strtoul(pk.c_str() + 1, nullptr, 10);
    double v = k[0] == 'c' ? ((s.s.count(pk) && s.s.at(pk) == "1") ? 1.0 : 0.0) : s.get(*fDef, pk);
    if (fMapping && !fRc.pages.empty()) {  // Map: this parameter goes into the selected slot
      fRc.pages[fRc.pg].ids[fSlot] = (int)id;
      setMapping(false);
      refreshRc();
      if (onRcChanged) onRcChanged(fRc);
    }
    fH.set(fWho.key, id, v, [this](std::vector<Value> vals) {
      for (auto& x : vals) if (fIdx.count(x.id)) { fParams[fIdx[x.id]].v = x.v; fParams[fIdx[x.id]].text = x.text; }
      if (fPanel) for (auto& x : vals) if (auto* d = fPanel->dial("p" + std::to_string(x.id))) d->refresh();
      refreshRc();
    });
  };
  fH.listen(fWho.key, this, {
      [this](const std::string& k, uint32_t) {
        // the plug-in edited itself (its own window, a preset, a restart): read what changed; while a gesture runs,
        // once per display frame until it ends (no timer: the frame clock)
        if (k == "begin") { fEditing = true; animate(); }
        else if (k == "end") fEditing = false;
        fH.values(fWho.key, [this](std::vector<Value> v, bool) { applyValues(v); });
      },
      {}});
  fH.params(fWho.key, [this](std::vector<Param> ps, std::vector<PresetRef> pr, std::string err, std::string) { build(std::move(ps), std::move(pr), err); });
}

PluginDevice::~PluginDevice() { fH.unlisten(this); }

bool PluginDevice::tick(double) {
  if (!fEditing) return false;
  fH.values(fWho.key, [this](std::vector<Value> v, bool) { applyValues(v); });
  return true;
}

std::string PluginDevice::dialText(uint32_t id, double v) const {
  auto it = fIdx.find(id);
  if (it == fIdx.end()) return "";
  const Param& p = fParams[it->second];
  if (std::fabs(p.v - v) < 1e-6 && !p.text.empty()) return p.text + (p.unit.empty() ? "" : " " + p.unit);
  return std::to_string((int)std::lround(v * 100)) + " %";
}

void PluginDevice::build(std::vector<Param> ps, std::vector<PresetRef> pr, const std::string& err) {
  if (!err.empty()) {
    fStatus->setText("The plug-in's parameters could not be read: " + err);
    return;
  }
  fParams = std::move(ps);
  fIdx.clear();
  for (size_t i = 0; i < fParams.size(); ++i) fIdx[fParams[i].id] = i;
  fDef = std::make_unique<dev::DeviceDef>(pluginDef(fWho.name, fWho.vendor, fWho.inst, fParams, pr));
  dev::DeviceState s = dev::DeviceState::fresh(*fDef, fWho.key);
  s.preset.clear();
  for (auto& p : fParams) {
    std::string k = "p" + std::to_string(p.id);
    if (p.steps == 1) s.s[k] = p.v >= 0.5 ? "1" : "0";
    else s.v[k] = p.v;
  }
  fStatus->setText(std::to_string(fParams.size()) + " parameters, " + std::to_string(pr.size()) + " presets");
  fPanel = add<dev::DevicePanel>(*fDef, s, &fDH);
  for (auto& p : fParams) {
    if (auto* d = fPanel->dial("p" + std::to_string(p.id))) {
      d->format = [this, id = p.id](float t) { return dialText(id, t); };
      d->refresh();
    }
  }
  fRc = RcState::defaults(fParams);
  buildRc();
  relayout();
}

void PluginDevice::applyValues(const std::vector<Value>& vals) {
  if (!fPanel || vals.empty()) return;
  dev::DeviceState s = fPanel->state();
  for (auto& x : vals) {
    auto it = fIdx.find(x.id);
    if (it == fIdx.end()) continue;
    Param& p = fParams[it->second];
    p.v = x.v;
    p.text = x.text;
    std::string k = "p" + std::to_string(x.id);
    if (p.steps == 1) s.s[k] = x.v >= 0.5 ? "1" : "0";
    else s.v[k] = x.v;
  }
  fPanel->setState(s);  // no echo back to the plug-in
  refreshRc();
}

void PluginDevice::buildRc() {
  if (fRcView) removeChild(fRcView);
  fRcView = add<View>();
  fRcView->gap(4).padding(4);
  View* bar = fRcView->add<View>();
  bar->row().alignItems(1).gap(4);
  bar->add<Label>("Remote Controls", 1, Label::Lab, 600);
  fRcPages = bar->add<View>();
  fRcPages->row().gap(2);
  View* sp = bar->add<View>();
  sp->grow(1);
  bar->add<Button>("+ Page", [this] {
    fRc.pages.push_back({"Page " + std::to_string(fRc.pages.size() + 1), {-1, -1, -1, -1, -1, -1, -1, -1}});
    setRcPage((int)fRc.pages.size() - 1);
    if (onRcChanged) onRcChanged(fRc);
  });
  fMapBtn = bar->add<Button>("Map", [this] { setMapping(!fMapping); });
  fMapBtn->tip = "Pick a slot, press Map, then move a parameter of the plug-in";
  auto* row = fRcView->add<DialRow>();
  row->row().padding(4, 4).gap(2);
  fRcDials = row;
  fRcD.clear();
  for (int i = 0; i < 8; ++i) {
    Dial* d = row->addDial("—", 0xff9a7bd0, 34);
    d->onChange = [this, i](float t) {
      if (fRc.pages.empty()) return;
      selectSlot(i);
      int id = fRc.pages[fRc.pg].ids[i];
      if (id < 0) return;
      fH.set(fWho.key, (uint32_t)id, t, [this](std::vector<Value> v) { applyValues(v); });
    };
    fRcD.push_back(d);
  }
  fRcView->setHidden(!fRcOn);
  fRcBtn->setOn(fRcOn);
  refreshRc();
}

void PluginDevice::refreshRc() {
  if (!fRcView || fRc.pages.empty()) return;
  fRc.pg = std::clamp(fRc.pg, 0, (int)fRc.pages.size() - 1);
  fRcPages->clearChildren();
  for (int i = 0; i < (int)fRc.pages.size(); ++i) {
    auto* b = fRcPages->add<Button>(fRc.pages[i].name, [this, i] { setRcPage(i); });
    b->setOn(i == fRc.pg);
  }
  const RcPage& p = fRc.pages[fRc.pg];
  for (int i = 0; i < 8; ++i) {
    Dial* d = fRcD[i];
    auto it = p.ids[i] < 0 ? fIdx.end() : fIdx.find((uint32_t)p.ids[i]);
    if (it == fIdx.end()) {
      d->setName("—");
      d->tip = "Empty: select it, press Map, move a parameter";
      d->format = [](float) { return std::string(); };
      d->setValue(0);
    } else {
      const Param& q = fParams[it->second];
      d->setName(q.name.size() > 12 ? utf8::cut(q.name, 11) + "…" : q.name);
      d->tip = q.name;
      d->format = [this, id = q.id](float t) { return dialText(id, t); };
      d->setValue((float)q.v);
    }
    d->color = (fMapping && i == fSlot) ? 0xffe0a040 : 0xff9a7bd0;
    d->refresh();
    d->invalidate();
  }
  fMapBtn->setOn(fMapping);
  fRcView->relayout();
}

void PluginDevice::showRc(bool on) {
  fRcOn = on;
  if (fRcView) fRcView->setHidden(!on);
  if (fRcBtn) fRcBtn->setOn(on);
  relayout();
}
void PluginDevice::setMapping(bool on) { fMapping = on; refreshRc(); }
void PluginDevice::selectSlot(int s) {
  if (s == fSlot) return;
  fSlot = std::clamp(s, 0, 7);
  if (fMapping) refreshRc();
}
void PluginDevice::setRcPage(int p) {
  fRc.pg = std::clamp(p, 0, (int)fRc.pages.size() - 1);
  refreshRc();
  if (onRcChanged) onRcChanged(fRc);
}

void PluginDevice::openEditor() {
  if (window()) openPluginEditor(*window(), fH, fWho);
}

void openPluginEditor(Window& w, PluginHost& h, const Loaded& who, std::function<void(EditorFrame*)> opened, std::function<void()> failed) {
  Json a = Json::object();
  a.set("inapp", Json(true));
  h.editor(who.key, "open", a, [&w, &h, who, opened, failed](const Json& r) {
    if (!r.find("ok") || !r.find("ok")->boolean()) { w.notify(who.name + ": " + r.get("error", "the window did not open"), 2); if (failed) failed(); return; }
    for (View* l : w.layers())
      if (l->describe() == "editor " + who.name && static_cast<EditorFrame*>(l)->key() == who.key) { w.closeLayer(l); break; }
    auto* rz = r.find("room");
    auto f = std::make_unique<EditorFrame>(h, who.key, who.name, (int)r.getNum("width", 400), (int)r.getNum("height", 300), rz && rz->boolean());
    EditorFrame* shown = f.get();
    SkPoint at{60, 60};  // each next one a little further, or it would hide the one before
    for (bool taken = true; taken && at.x() < 340;) {
      taken = false;
      for (View* l : w.layers())
        if (l != shown && l->describe().compare(0, 7, "editor ") == 0 && std::hypot(l->winRect().left() - at.x(), l->winRect().top() - at.y()) < 14) taken = true;
      if (taken) at.offset(28, 28);
    }
    w.openLayer(std::move(f), at, false, false);
    if (opened) opened(shown);  // (it puts the window where it stood before: begin() fits it in from there)
    if (View::alive(shown)) shown->begin(h.zoomOf ? h.zoomOf(who.key) : 0);
  });
}

void PluginDevice::paint(SkCanvas* c, const Ctx& x) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(ui::winBody(mix(x.th.chrome, x.th.bg, 0.5f)));
  c->drawRRect(SkRRect::MakeRectXY(bounds(), ui::cardCorner(8), ui::cardCorner(8)), p);
}

// =============================================================================================== EditorFrame
namespace {
// Ilja, 23 Dec 2026: no header of its own over a plug-in. The window is the plug-in and the strip with the corner under it;
// its name, gear and X stand on the upper edge and go away with the pointer.
constexpr float kTabH = 0, kGrip = 11, kKeepTop = 48;
}

EditorFrame::EditorFrame(PluginHost& host, std::string key, std::string name, int w, int h, bool room)
    : fH(host), fKey(std::move(key)), fName(std::move(name)), fPW(std::max(1, w)), fPH(std::max(1, h)), fRoom(room) {
  ownSize = true;
  if (fH.lookOf) {
    const Json l = fH.lookOf(fName);
    fDragZooms = l.get("drag") == "zoom";
    fLookZ = l.getNum("z");
    fKeptW = l.getNum("w");
    fKeptH = l.getNum("h");
  }
  fPill = addFloatPill(this, fName, [this] { close(); }, [this] { return sizes(); });
  fPill->aboveLine();  // the plug-in's own view fills the window and lies over everything in it
  // Ilja, 23 Dec 2026: three pieces. The one next to the name has on/off, and the presets of a plug-in that has some.
  if (fH.onOf && fH.setOn && fH.onOf(fKey) >= 0) {
    TabTool t;
    t.name = "On or off";
    t.icon = ui::tabIconPower;
    t.tip = "Turn " + fName + " on or off";
    t.lit = [this] { return fH.onOf(fKey) == 1; };
    t.run = [this] { if (const int on = fH.onOf(fKey); on >= 0) fH.setOn(fKey, !on); if (fPill) fPill->invalidate(); };
    fPill->addSideTool(std::move(t));
  }
  addPresets();
  fBarW = fPill->fullWidth() + 2 * WinTab::kEnds;
  fitTo({0, 0});
  fH.listen(fKey, this, {{}, [this](bool open, int w2, int h2) {
                           if (!open) { fH.unlisten(this); if (onClosed) onClosed(); if (window()) window()->closeLayer(this); return; }
                           if (w2 > 0 && h2 > 0) { setHoleSize(w2, h2); refit(); }
                         }});
}

EditorFrame::~EditorFrame() {
  *fAlive = false;
  fH.unlisten(this);
}

// Ilja, 23 Dec 2026: the scaling of a plug-in is under the gear of its window's pill, also for one that only gets more room.
std::vector<ui::MenuItem> EditorFrame::sizes() {
  auto pct = [](double z) { return std::to_string((int)std::lround(z * 100)) + " %"; };
  auto head = [](std::string t) { ui::MenuItem m{std::move(t)}; m.head = true; return m; };
  std::vector<ui::MenuItem> out;
  out.push_back(head("Scale: " + pct(fZoom)));
  ui::MenuItem row;
  row.chips = true;
  for (double z : {0.5, 0.75, 1.0, 1.25, 1.5, 2.0, 2.5}) {
    ui::MenuItem m{std::to_string((int)std::lround(z * 100)), [this, z] { setZoom(z); }};
    m.check = true;
    m.checked = std::fabs(z - fZoom) < 0.005;
    m.tip = fName + " at " + pct(z);
    row.kids.push_back(std::move(m));
  }
  out.push_back(std::move(row));
  if (const double z = window() ? std::clamp((double)window()->zoom(), 0.5, 3.0) : 1; std::fabs(z - 1) > 0.01) {
    ui::MenuItem m{"As big as the interface, " + pct(z), [this, z] { setZoom(z); }};
    m.check = true;
    m.checked = std::fabs(z - fZoom) < 0.005;
    out.push_back(std::move(m));
  }
  if (fRoom) {
    out.push_back(head("Dragging the corner"));
    ui::MenuItem two;
    two.chips = true;
    for (bool zooms : {false, true}) {
      ui::MenuItem m{zooms ? "Scales it" : "Gives more room", [this, zooms] { setDragZooms(zooms); }};
      m.check = true;
      m.checked = fDragZooms == zooms;
      m.tip = zooms ? "The whole plug-in gets bigger or smaller" : "The plug-in decides: most show more, some zoom";
      two.kids.push_back(std::move(m));
    }
    out.push_back(std::move(two));
  }
  return out;
}

namespace {
const dev::PlugFace* presetsOf(const std::string& key) {
  const dev::PlugFace* f = dev::plugFace(key);
  return f && f->def && !f->def->presets.empty() ? f : nullptr;
}
}  // namespace

bool EditorFrame::addPresets() {
  if (fPresets) return true;
  if (!presetsOf(fKey)) return false;
  fPresets = true;
  TabTool prev, name, next;
  prev.name = "Previous preset";
  prev.icon = ui::tabIconPrev;
  prev.tip = prev.name;
  prev.run = [this] { stepPreset(-1); };
  name.name = "Presets";
  name.tip = "The presets of " + fName;
  name.wide = 104;
  name.live = [this]() -> std::string {
    const dev::PlugFace* f = presetsOf(fKey);
    if (f) for (const auto& p : f->def->presets) if (p.id == f->preset) return p.name;
    return "Presets";
  };
  name.run = [this] {
    const dev::PlugFace* f = presetsOf(fKey);
    if (!f || !window() || !fPill) return;
    std::vector<ui::MenuItem> items;
    const bool many = f->def->presets.size() > 40;  // then under their sound groups
    std::map<std::string, size_t> at;
    for (const auto& p : f->def->presets) {
      ui::MenuItem m{p.name, [this, id = p.id] { if (dev::plugPreset) dev::plugPreset(fKey, id); if (fPill) fPill->invalidate(); }};
      m.check = true;
      m.checked = p.id == f->preset;
      if (!many) { items.push_back(std::move(m)); continue; }
      auto [g, first] = at.emplace(p.folder, items.size());
      if (first) items.push_back({p.folder});
      items[g->second].kids.push_back(std::move(m));
    }
    if (many) std::stable_sort(items.begin(), items.end(), [](auto& a, auto& b) { return (a.label == "Other") != (b.label == "Other") ? b.label == "Other" : a.label < b.label; });
    const SkRect r = fPill->winRect();
    ui::openMenu(*window(), std::move(items), {r.left() + 40, r.bottom() + 4}, this);
  };
  next.name = "Next preset";
  next.icon = ui::tabIconNext;
  next.tip = next.name;
  next.run = [this] { stepPreset(1); };
  fPill->addSideTool(std::move(prev));
  fPill->addSideTool(std::move(name));
  fPill->addSideTool(std::move(next));
  fBarW = fPill->fullWidth() + 2 * WinTab::kEnds;
  fitTo({0, 0});
  relayout();
  return true;
}

void EditorFrame::stepPreset(int d) {
  const dev::PlugFace* f = presetsOf(fKey);
  if (!f || !dev::plugPreset) return;
  const auto& ps = f->def->presets;
  int at = d > 0 ? -1 : 0;
  for (size_t i = 0; i < ps.size(); ++i) if (ps[i].id == f->preset) at = (int)i;
  const int n = (int)ps.size();
  dev::plugPreset(fKey, ps[(size_t)(((at + d) % n + n) % n)].id);
  if (fPill) fPill->invalidate();
}

// A plug-in nobody has shown yet is read first: its presets come a moment after its window.
void EditorFrame::wake(double) {
  if (fPresetTries <= 0 || addPresets()) { fPresetTries = 0; return; }
  if (--fPresetTries > 0) wakeAt(now() + 0.5);
}

void EditorFrame::setDragZooms(bool on) {
  fDragZooms = on;
  keepLook();
}

void EditorFrame::keepLook() {
  if (!fH.keepLook) return;
  Json l = Json::object();
  l.set("z", Json(fZoom));
  if (fDragZooms) l.set("drag", Json(std::string("zoom")));
  if (fKeptW > 0 && fKeptH > 0) l.set("w", Json(fKeptW)).set("h", Json(fKeptH));
  fH.keepLook(fName, l);
}

// A window opens as the user left it: the scale (this song's, else the last one used), then the size. Melodyne opened at twice
// the width of the app (Ilja's Mac, 23 Dec 2026): what is bigger than the app gets a size that fits, or a smaller scale when
// the plug-in has only one size and nobody chose a scale.
void EditorFrame::begin(double songZoom) {
  const double z = songZoom > 0 ? songZoom : fLookZ;
  fChosen = z > 0;
  fOpening = 1;
  if (!fPresets && window()) {
    if (dev::plugWanted) dev::plugWanted(fKey);
    fPresetTries = 6;
    wakeAt(now() + 0.5);
  }
  if (z > 0 && std::fabs(z - 1) > 0.01) setZoom(z, false); else opened();
}

SkSize EditorFrame::roomInApp() const {
  const float z = window()->zoom();
  const SkRect r = winRect();
  const SkSize s = window()->size();
  return {std::max(200.f, (s.width() - r.left() - 12) * z), std::max(150.f, (s.height() - r.top() - kTabH - kGrip - 12) * z)};
}

// The biggest view a window of the app can hold, wherever it stands: under the app's top row, so its pills never lie on the
// app's own window buttons (Mac mini, 23 Dec 2026: Melodyne filled the app and could be neither moved nor resized).
SkSize EditorFrame::mostInApp() const {
  const float z = window()->zoom();
  const SkSize s = window()->size();
  return {std::max(200.f, (s.width() - 8) * z), std::max(150.f, (s.height() - kKeepTop - kTabH - kGrip - 4) * z)};
}

// the plug-in made its view bigger, or the app's window got smaller: it is fitted in again (once per size: it may refuse)
void EditorFrame::refit() {
  if (!window() || fGrip || fOpening) return;
  const SkSize most = mostInApp(), is = hole();
  if (is.width() <= most.width() + 1 && is.height() <= most.height() + 1) { tuckIn(); return; }
  if (is == fRefitted.first && window()->size() == fRefitted.second) return;
  fRefitted = {is, window()->size()};
  fKeptW = fKeptH = 0;
  fChosen = false;
  fOpening = 1;
  opened();
}

// its corner back into the app, when all of it has room there
void EditorFrame::tuckIn() {
  const SkRect r = winRect();
  const SkSize s = window()->size(), is = fSized;
  const SkPoint to{std::min(r.left(), std::max(4.f, s.width() - is.width() - 4)), std::min(r.top(), std::max(4.f + headRoom, s.height() - is.height() - 4))};
  if (to != SkPoint{r.left(), r.top()}) window()->placeLayer(this, to);
}

void EditorFrame::opened() {
  if (!window()) { fOpening = 0; return; }
  const SkSize room = mostInApp();
  if (fOpening == 1) {
    fOpening = 2;
    const double w = fKeptW > 0 ? fKeptW * fZoom : fPW, h = fKeptH > 0 ? fKeptH * fZoom : fPH;
    const double tw = std::min(w, (double)room.width()), th = std::min(h, (double)room.height());
    if (fRoom && (std::fabs(tw - fPW) > 1 || std::fabs(th - fPH) > 1)) {
      Json a = Json::object();
      a.set("w", Json(std::floor(tw))).set("h", Json(std::floor(th)));
      ask("size", a, false);
      return;
    }
  }
  fOpening = 0;
  const double k = std::min(room.width() / fPW, room.height() / fPH);
  if (!fChosen && k < 0.99) setZoom(std::clamp(std::floor(fZoom * k * 50) / 50, 0.5, 3.0), false);
  else tuckIn();
}

void EditorFrame::keepSize() {
  fKeptW = fPW / std::max(0.1, fZoom);
  fKeptH = fPH / std::max(0.1, fZoom);
  keepLook();
}

void EditorFrame::setHoleSize(int w, int h) {
  if (w == fPW && h == fPH) return;
  fPW = std::max(1, w);
  fPH = std::max(1, h);
  fitTo({0, 0});
  relayout();
  place();
}

// The plug-in's view has the screen's points. This view's points are the Interface size times as big, so the hole is that
// much smaller in them (Ilja, 23 Dec 2026: Kick 3 stood in a big black box, at an Interface size of 190 %).
void EditorFrame::fitTo(SkSize) {
  const float z = window() ? window()->zoom() : 1;
  const SkSize to{std::max(fPW / z, fBarW), kTabH + fPH / z + kGrip};
  if (window() && fPill) {  // a plug-in wider than the app: the pill with X and gear stays where it can be clicked
    fPillAt = winRect().left();
    const float over = std::clamp(fPillAt + to.width() - window()->size().width(), 0.f, to.width() - fBarW);
    YGNodeStyleSetPosition(fPill->node(), YGEdgeRight, WinTab::kEnds + over);
    YGNodeStyleSetPosition(fPill->node(), YGEdgeLeft, WinTab::kEnds + std::clamp(-fPillAt, 0.f, to.width() - fBarW - over));  // and its name when it stands out on the left
  }
  if (to == fSized) return;
  fSized = to;
  width(to.width()).height(to.height());
}

SkRect EditorFrame::holeRect() const {
  const float z = window() ? window()->zoom() : 1, w = fPW / z;
  return SkRect::MakeXYWH(std::max(0.f, (fSized.width() - w) / 2), kTabH, w, fPH / z);
}

void EditorFrame::setZoom(double z, bool keep) {
  if (window()) {  // never bigger than the app: its corner and its pills would be out of reach
    const SkSize most = mostInApp();
    const double k = std::min(most.width() / fPW, most.height() / fPH) * fZoom;
    if (z > k) z = std::clamp(std::floor(k * 50) / 50, 0.5, 3.0);
  }
  Json a = Json::object();
  a.set("zoom", Json(z));
  ask("zoom", a, keep);
}

// A drag asks for a size at every move of the mouse, and a plug-in may take long to lay itself out.
void EditorFrame::ask(const std::string& action, Json a, bool keep) {
  if (fAsked) {
    fWaits = true;
    fNext = action;
    fNextArgs = std::move(a);
    fNextKeep = keep;
    return;
  }
  fAsked = true;
  const bool zooms = action == "zoom";
  fH.editor(fKey, action, a, [this, alive = fAlive, zooms, keep](const Json& r) {
    if (!*alive) return;
    fAsked = false;
    if (r.find("ok") && r.find("ok")->boolean()) {
      fZoom = r.getNum("zoom", zooms ? 1 : fZoom);
      setHoleSize((int)r.getNum("width", fPW), (int)r.getNum("height", fPH));
      if (zooms && keep) {
        if (fH.keepZoom) fH.keepZoom(fKey, fZoom);
        keepLook();
      }
    } else if (zooms && keep && window()) {
      window()->notify(fName + ": " + r.get("error", "it cannot be scaled"), 2);
    }
    if (!fWaits) {
      if (std::exchange(fKeepSize, false)) keepSize();
      if (fOpening) opened();
      else if (!fGrip) tuckIn();
      return;
    }
    fWaits = false;
    ask(fNext, std::move(fNextArgs), fNextKeep);
  });
}

void EditorFrame::place() {
  if (!window()) return;
  SkRect r = winRect();
  const SkRect hole = holeRect();
  float zx = window()->zoom();  // window points -> the platform's points
  double sx = (r.left() + hole.left()) * zx, sy = (r.top() + hole.top()) * zx;
  bool screen = window()->host().screenPoint((float)sx, (float)sy, sx, sy);
  Json a = Json::object();
  a.set("x", Json(sx)).set("y", Json(sy)).set("w", Json((double)fPW)).set("h", Json((double)fPH)).set("show", Json(!hidden() && !fFly));
  std::string cuts;
  for (SkRect o : fOver) {
    if (!o.intersect(r)) continue;
    o.offset(-r.left() - hole.left(), -r.top() - hole.top());
    if (!SkRect::Intersects(o, SkRect::MakeWH(hole.width(), hole.height()))) continue;
    char b[96];
    std::snprintf(b, sizeof b, "%d,%d,%d,%d;", (int)std::lround(o.left() * zx), (int)std::lround(o.top() * zx), (int)std::lround(o.width() * zx), (int)std::lround(o.height() * zx));
    cuts += b;
  }
  if (!cuts.empty()) a.set("cuts", Json(cuts));
  if (fSentFrame.type == Json::Obj && fSentFrame.dump() == a.dump()) return;  // the same place: nothing to say
  fSentFrame = a;
  if (!screen && fH.windows()) return;  // no screen yet (window not shown)
  fH.editor(fKey, "frame", a, [this](const Json& r) {
    if (r.find("ok") && r.find("ok")->boolean() && r.getNum("width") > 0) setHoleSize((int)r.getNum("width"), (int)r.getNum("height"));
  });
}

void EditorFrame::setOver(std::vector<SkRect> over) {
  if (fAppSize != window()->size()) {
    if (!fAppSize.isEmpty()) refit();  // the app's window has another size
    fAppSize = window()->size();
  }
  if (winRect().left() != fPillAt) relayout();  // it stands somewhere else since: so does its pill
  if (over == fOver) return;
  fOver = std::move(over);
  place();
}

void EditorFrame::fly(bool on) {
  if (on == fFly) return;
  fFly = on;
  if (fPill) fPill->setHidden(on);
  invalidate();
  if (!on) place();
}

void EditorFrame::hideAway() {
  onShut = nullptr;
  close();
}

void EditorFrame::close() {
  if (auto f = std::exchange(onShut, nullptr)) f();
  fH.editor(fKey, "close", Json::object());
  fH.unlisten(this);
  if (onClosed) onClosed();
  if (window()) window()->closeLayer(this);
}

void EditorFrame::paint(SkCanvas* c, const Ctx& x) {
  if (fFly) { place(); return; }  // the opening animation draws it
  SkRect b = bounds();
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(ui::winBody(mix(x.th.chrome, x.th.bg, 0.4f)));
  c->drawRRect(SkRRect::MakeRectXY(b, windowCorner(), windowCorner()), p);
  p.setColor(0xff000000);  // the hole the plug-in's view covers
  const SkRect hole = holeRect();
  c->drawRect(hole, p);
  if (!fH.windows()) {
    auto t = x.text.paragraph("The plug-in's own window shows here in the Mac and Windows apps", x.th.fs2, x.th.mut, b.width() - 20);
    t->paint(c, 10, hole.centerY() - t->getHeight() / 2);
  }
  place();  // laid out / moved: the plug-in's panel follows (sends only when the place changed)
}

void EditorFrame::paintOver(SkCanvas* c, const Ctx& x) {
  if (fFly) return;
  SkRect b = bounds();
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(withAlpha(x.th.ink, 0.5f));
  for (int i = 0; i < 3; ++i) {
    float o = 3 + i * 3.f;
    c->drawLine(b.right() - o, b.bottom() - 2, b.right() - 2, b.bottom() - o, p);
  }
}

// the strip under the plug-in moves the window (its corner resizes), as the pills and the ring around it do
Cursor EditorFrame::cursorAt(SkPoint p, uint32_t) const {
  const SkRect b = bounds();
  return fMove ? Cursor::Grabbing : p.y() > b.bottom() - kGrip && p.x() < b.right() - 16 ? Cursor::Grab : Cursor::None;
}

bool EditorFrame::pointer(const PointerEvent& e, SkPoint pt) {
  SkRect b = bounds();
  if (e.kind == PointerEvent::Down && e.button == 0) {
    fDown = {e.x, e.y};
    fOpening = 0;  // the user's hand decides from here
    if (pt.x() > b.right() - 16 && pt.y() > b.bottom() - kGrip - 4) { fGrip = true; fGripStart = {(float)fPW, (float)fPH}; fGripZoom = fGripAt = fZoom; return true; }
    if (pt.y() > b.bottom() - kGrip) { fMove = true; return true; }
    return true;
  }
  if (e.kind == PointerEvent::Move && (fGrip || fMove) && window()) {
    float dx = e.x - fDown.x(), dy = e.y - fDown.y();
    if (fMove) {
      SkRect r = winRect();
      window()->placeLayer(this, {r.left() + dx, r.top() + dy}, true);
      fDown = {e.x, e.y};
      return true;
    }
    const float z0 = window()->zoom();
    const SkSize room = roomInApp();  // the corner stays in the app
    const int w = std::max(80, (int)std::lround(std::min(fGripStart.width() + dx * z0, std::max(room.width(), fGripStart.width()))));
    const int h = std::max(60, (int)std::lround(std::min(fGripStart.height() + dy * z0, std::max(room.height(), fGripStart.height()))));
    if (!dragZooms()) {
      Json a = Json::object();
      a.set("w", Json((double)w)).set("h", Json((double)h));
      ask("size", a, false);
    } else {
      const double zw = (double)w / fGripStart.width(), zh = (double)h / fGripStart.height();  // the side pulled further decides
      double z = std::clamp(fGripZoom * (std::fabs(zw - 1) >= std::fabs(zh - 1) ? zw : zh), 0.5, 3.0);
      z = std::fabs(z - 1) < 0.03 ? 1 : std::round(z * 50) / 50;  // at its own size it is sharpest
      if (std::fabs(z - fGripAt) > 0.001) setZoom(fGripAt = z, false);
    }
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    if (fGrip && dragZooms() && std::fabs(fGripAt - fGripZoom) > 0.001) setZoom(fGripAt);  // and now it is kept
    if (fGrip && !dragZooms() && (fPW != (int)fGripStart.width() || fPH != (int)fGripStart.height() || fAsked)) {
      if (fAsked) fKeepSize = true; else keepSize();
    }
    fGrip = fMove = false;
    return true;
  }
  return false;
}

// ---- the opening animation (Ilja, 23 Dec 2026: "a tactile simple animation coming from it"): the window grows out of its
// device's picture, a touch past its size and back, in a fifth of a second. One view that ticks only while it runs
// (docs/perf/cpu-rules.md); the plug-in's own view comes when it has landed.
namespace {
class OpenFly : public View {
 public:
  OpenFly(SkRect from, EditorFrame* to, std::function<void(SkCanvas*, const SkRect&)> pic) : fFrom(from), fTo(to), fDraw(std::move(pic)) {
    ownSize = true;
    movable = false;
    outset = 0;
  }
  std::string describe() const override { return "plug-in opening"; }
  bool hitSelf(SkPoint) const override { return false; }
  void fitTo(SkSize) override { if (window()) { const SkSize s = window()->size(); width(s.width()).height(s.height()); } }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (fT0 < 0) { fT0 = now(); animate(); }
    if (!View::alive(fTo)) return;
    const float t = std::clamp(fAt, 0.f, 1.f), u = t - 1, e = 1 + 2.2f * u * u * u + 1.2f * u * u;  // ease out, a little past and back
    const SkRect o = winRect(), d = fTo->winRect().makeOffset(-o.left(), -o.top()), s = fFrom.makeOffset(-o.left(), -o.top());
    const SkRect r = SkRect::MakeLTRB(s.left() + (d.left() - s.left()) * e, s.top() + (d.top() - s.top()) * e, s.right() + (d.right() - s.right()) * e, s.bottom() + (d.bottom() - s.bottom()) * e);
    const float q = ui::ctlCorner(6) + (ui::windowCorner() - ui::ctlCorner(6)) * t;
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(withAlpha(SK_ColorBLACK, 0.45f * (1 - t)));  // its shadow comes with it
    c->drawRRect(SkRRect::MakeRectXY(r.makeOffset(0, 5).makeOutset(3, 3), q + 3, q + 3), p);
    p.setColor(withAlpha(SK_ColorBLACK, 0.35f + 0.65f * t));
    c->drawRRect(SkRRect::MakeRectXY(r, q, q), p);
    if (fDraw && t < 0.8f) {
      c->saveLayerAlphaf(&r, 1 - t / 0.8f);
      c->clipRRect(SkRRect::MakeRectXY(r, q, q), true);
      fDraw(c, r);
      c->restore();
    }
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1.5f);
    p.setColor(withAlpha(x.th.accent, 0.9f * (1 - t * t)));
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.75f, 0.75f), q, q), p);
  }
  bool tick(double now) override {
    fAt = (float)((now - fT0) / 0.2);
    invalidate();
    if (fAt < 1) return true;
    if (View::alive(fTo)) fTo->fly(false);
    if (window()) window()->closeLayer(this);
    return false;
  }

 private:
  SkRect fFrom;
  EditorFrame* fTo;
  std::function<void(SkCanvas*, const SkRect&)> fDraw;
  double fT0 = -1;
  float fAt = 0;
};
}  // namespace

void flyOpen(Window& w, SkRect from, EditorFrame* to, std::function<void(SkCanvas*, const SkRect&)> pic) {
  if (from.isEmpty() || !to || w.host().reduceMotion() == 1) return;
  to->fly(true);
  w.openLayer(std::make_unique<OpenFly>(from, to, std::move(pic)), {0, 0}, false, false);
}

// =============================================================================================== PluginsWindow
namespace {
// the flat look's line around a window
void windowLine(SkCanvas* c, const Ctx& x, const SkRect& b) {
  if (!x.th.flat) return;
  SkPaint p;
  p.setAntiAlias(true);
  p.setStroke(true);
  p.setStrokeWidth(1);
  p.setColor(x.th.tipEdge);
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), x.th.radiusW, x.th.radiusW), p);
}

class Row : public View {  // one line of the list: name, small text on the right, optional button
 public:
  Row(const std::string& name, const std::string& right, SkColor dot) : fDot(dot) {
    row().alignItems(1).height(30).padding(0, 8).gap(8);
    auto* n = add<Label>(name, 2, Label::Ink);
    n->grow(1).shrink(1);
    if (!right.empty()) add<Label>(right, 1, Label::Mut);
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkPaint p;
    p.setAntiAlias(true);
    if (hovered()) { p.setColor(withAlpha(x.th.ink, 0.06f)); c->drawRRect(SkRRect::MakeRectXY(bounds(), ui::ctlCorner(4), ui::ctlCorner(4)), p); }
    if (fDot) { p.setColor(fDot); c->drawCircle(3, bounds().centerY(), 2.5f, p); }
  }

 private:
  SkColor fDot;
};
}  // namespace

PluginsWindow::PluginsWindow(PluginHost& host) : fH(host) {
  width(620).height(520).padding(10).gap(8).alignItems(3);
  View* bar = add<View>();
  bar->row().alignItems(1).gap(6);
  fScanBtn = bar->add<Button>("Scan again", [this] {
    fScanBtn->setText("Scanning…");
    fRadar->work(ui::Sign::Radar);
    fInfo->setText("Each plug-in is opened in a separate helper, so a bad one cannot take the app down. This can take a minute.");
    fH.scan([this](const std::string& err) {
      fScanBtn->setText("Scan again");
      fRadar->rest();
      if (!err.empty() && window()) window()->notify("Scan: " + err, 2);
      refresh();
    });
  });
  fRadar = bar->add<ui::SignView>(ui::Sign::Radar, 20);
  fRadar->setHidden(true);
  addWinTab(this, bar, "Plug-ins", [this] { if (onClose) onClose(); });
  fInfo = add<Label>("", 1, Label::Mut);
  fInfo->lines(2);
  fScroll = add<ScrollView>();
  fScroll->grow(1);
  fScroll->content()->gap(1);
  refresh();
}

void PluginsWindow::paint(SkCanvas* c, const Ctx& x) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(ui::winBody(mix(x.th.chrome, x.th.bg, 0.6f)));
  c->drawRRect(SkRRect::MakeRectXY(bounds(), ui::winCorner(8), ui::winCorner(8)), p);
  windowLine(c, x, bounds());
}

bool PluginsWindow::key(const KeyEvent& e) {
  if (e.down && e.key == Key::Escape) { if (onClose) onClose(); return true; }
  return false;
}

void PluginsWindow::refresh() {
  fH.loaded([this](std::vector<Loaded> l, std::string err) { rebuild(l, err); });
}

void PluginsWindow::rebuild(const std::vector<Loaded>& loaded, const std::string& err) {
  View* c = fScroll->content();
  c->clearChildren();
  const ScanList& L = fH.list();
  int inst = 0, fx = 0, ara = 0;
  for (auto& p : L.plugins) { inst += p.inst; fx += p.fx && !p.inst; ara += p.ara; }
  std::string info = fH.safeMode() ? "Safe mode: plug-ins are off until the next normal start. "
                                   : "";
  info += L.empty() ? "Not looked yet: press Scan again." :
          std::to_string(L.plugins.size()) + " plug-ins (" + std::to_string(inst) + " instruments, " + std::to_string(fx) +
          " effects" + (ara ? ", " + std::to_string(ara) + " with ARA" : "") + "), " + std::to_string(L.bad.size()) + " did not load.";
  fInfo->setText(info);
  fScanBtn->setEnabled(!fH.safeMode());
  // the open song's plug-ins first: click opens the device panel
  c->add<Label>("In this song", 1, Label::Lab, 600);
  if (loaded.empty()) c->add<Label>(err.empty() || err == "not loaded" ? "No plug-in in the open song." : "No plug-in in the open song (" + err + ").", 1, Label::Mut);
  for (auto& x : loaded) {
    auto* r = c->add<Row>(x.name, x.inst ? "instrument" : "effect", x.inst ? 0xff5f8fd8 : 0xff9a7bd0);
    auto* b = r->add<Button>("Open", [this, x] { if (onOpen) onOpen(x); });
    b->tip = "Its parameters, presets and Remote Controls";
  }
  c->add<Label>("Found on this computer", 1, Label::Lab, 600);
  for (auto& p : L.plugins) {
    std::string kind = std::string(formatName(formatOf(p.path))) + "  \xC2\xB7  " + (p.inst ? "instrument" : "effect");
    if (p.ara) kind += " \xC2\xB7 ARA";
    auto* r = c->add<Row>(p.name, p.vendor + "  \xC2\xB7  " + kind, p.inst ? 0xff5f8fd8 : 0xff9a7bd0);
    r->tip = p.path;
    if (onAdd && !fH.safeMode())
      r->add<Button>("Add", [this, p] { if (onAdd) onAdd(p); })->tip = p.inst ? "A new track with " + p.name : p.name + " on the selected track";
  }
  if (!L.bad.empty()) {
    c->add<Label>("Did not load", 1, Label::Lab, 600);
    for (auto& b : L.bad) {
      auto* r = c->add<Row>(baseName(b.path), failKindName(b.kind), 0xffd06a5a);
      r->tip = b.why.empty() ? b.path : b.path + ": " + b.why;
    }
    bool intel = std::any_of(L.bad.begin(), L.bad.end(), [](const Failed& f) { return f.kind == Failed::Intel; });
    if (intel) c->add<Label>("Intel-only plug-ins cannot load in the Apple Silicon app.", 1, Label::Mut);
  }
  fScroll->scrollTo(0);
  relayout();
}

View* openPluginsWindow(Window& w, PluginHost& h, std::function<void(const Found&)> add) {
  for (View* l : w.layers()) if (l->describe() == "plug-ins window") { static_cast<PluginsWindow*>(l)->refresh(); return l; }
  auto p = std::make_unique<PluginsWindow>(h);
  PluginsWindow* pw = p.get();
  pw->onAdd = std::move(add);
  pw->onClose = [&w, pw] { w.closeLayer(pw); };
  pw->onOpen = [&w, &h](const Loaded& x) { openPluginDevice(w, h, x); };
  SkSize s = w.size();
  return w.openLayer(std::move(p), {std::max(10.f, (s.width() - 620) / 2), std::max(10.f, (s.height() - 520) / 2)}, false, false);
}

namespace {
class DeviceLayer : public View {  // a plug-in's device panel as a floating layer with a close button
 public:
  DeviceLayer(PluginHost& h, const Loaded& x) {
    width(900).padding(4).gap(2).alignItems(3);
    View* bar = add<View>();
    bar->row();
    addWinTab(this, bar, x.name);
    setGlass("plugin");
    dev = add<PluginDevice>(h, x);
  }
  PluginDevice* dev;
  std::string describe() const override { return "plug-in layer"; }
  float cornerRadius() const override { return ui::winCorner(10); }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(ui::winBody(x.th.bg));
    c->drawRRect(SkRRect::MakeRectXY(bounds(), ui::winCorner(10), ui::winCorner(10)), p);
    windowLine(c, x, bounds());
  }
};
}  // namespace

View* openPluginDevice(Window& w, PluginHost& h, const Loaded& x) {
  SkSize s = w.size();
  return w.openLayer(std::make_unique<DeviceLayer>(h, x), {std::max(10.f, (s.width() - 900) / 2), 60}, false, false);
}

}  // namespace fn::plug
