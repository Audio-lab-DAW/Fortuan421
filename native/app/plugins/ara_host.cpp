// Fortuan Native: ARA plug-ins and the song (plugins/ara_host.h).
#include "plugins/ara_host.h"

#include "devices/song_link.h"
#include "song/song.h"

namespace fn::plug {
namespace {

std::string text(const fm::Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }

Json docsJson(const song::Song& s) {
  Json out = Json::array();
  const fm::Value D = s.viewValue("ara").get("docs");
  for (size_t i = 0; i < D.size(); ++i) {
    const fm::Value d = D.at(i);
    if (text(d.get("factory")).empty() || text(d.get("data")).empty()) continue;
    Json j = Json::object();
    j.set("factory", Json(text(d.get("factory")))).set("id", Json(text(d.get("id")))).set("name", Json(text(d.get("name")))).set("data", Json(text(d.get("data"))));
    out.a.push_back(std::move(j));
  }
  return out;
}

bool okOf(const Json& a) { return a.find("ok") && a.find("ok")->boolean(); }
}  // namespace

std::string araDocsText(const song::Song& s) { return docsJson(s).dump(); }

AraHost::AraHost(PluginHost& h) : fH(h) {
  fH.onAra = [this](const Json& e) { event(e); };
}
AraHost::~AraHost() { fH.onAra = nullptr; }

bool AraHost::has(const song::Song& s) const {
  if (!fH.araClips()) return false;
  const fm::Value T = s.value().get("tracks");
  for (size_t i = 0; i < T.size(); ++i) {
    const fm::Value F = T.at(i).get("fx");
    if (T.at(i).get("inst").isObj()) continue;
    for (size_t k = 0; k < F.size(); ++k) {
      const fm::Value p = dev::songPlug(F.at(k));
      if (!p.isObj()) continue;
      const Found* f = fH.find(text(p.get("path")), text(p.get("uid")));
      if (f && f->ara) return true;
    }
  }
  return false;
}

void AraHost::event(const Json& e) {
  const std::string k = e.get("k");
  if (k == "changed") {
    fLive = true;
    if (onChanged) onChanged();
  } else if (k == "progress") {
    fLive = true;
    if (onProgress) onProgress(e.get("src"), e.getNum("v", 0));
  } else if (onTransport) {
    if (k == "play" || k == "stop") onTransport(k, 0, 0);
    else if (k == "locate") onTransport(k, e.getNum("t", 0), 0);
    else if (k == "cycle") onTransport(k, e.getNum("t", 0), e.getNum("d", 0));
    else if (k == "cycleOn") onTransport(k, e.find("on") && e.find("on")->boolean() ? 1 : 0, 0);
  }
}

bool AraHost::store(song::Song& s, const Json& a) {
  const Json* D = a.find("docs");
  if (!okOf(a) || !D || D->type != Json::Arr) return false;
  std::vector<fm::Value> docs;
  for (const Json& d : D->a) {
    if (d.get("factory").empty() || d.get("data").empty()) continue;
    fm::ObjBuilder b;
    b.set(fm::key("factory"), fm::Value::str(d.get("factory")));
    b.set(fm::key("id"), fm::Value::str(d.get("id")));
    b.set(fm::key("name"), fm::Value::str(d.get("name")));
    b.set(fm::key("data"), fm::Value::str(d.get("data")));
    docs.push_back(b.build());
  }
  const fm::Value was = s.viewValue("ara").get("docs");
  bool same = was.size() == docs.size();
  for (size_t i = 0; same && i < docs.size(); ++i)
    same = text(was.at(i).get("factory")) == text(docs[i].get("factory")) && text(was.at(i).get("id")) == text(docs[i].get("id")) && text(was.at(i).get("data")) == text(docs[i].get("data"));
  if (same) return false;
  s.setViewValue("ara", fm::objWith(fm::emptyObj(), fm::key("docs"), fm::makeArr(std::move(docs))));
  if (onStored) onStored(s);
  return true;
}

void AraHost::open(song::Song* s) {
  if (fH.safeMode()) { fCur = s; return; }
  if (fCur && fCur != s && (fLive || (alive && alive(fCur) && has(*fCur)))) {  // what was edited in the song that played until now stays with that song
    song::Song* prev = fCur;
    Json c = Json::object();
    c.set("cmd", Json("ara")).set("action", Json("save"));
    ++reads;
    fH.send(c, [this, prev](const Json& a) { if (alive && alive(prev)) store(*prev, a); });
  }
  const bool other = fCur != s;
  fCur = s;
  if (!s) return;
  const Json docs = docsJson(*s);
  if (!other && docs.a.empty() && !fLive) return;  // the same song again and nothing ARA about it
  Json c = Json::object();
  c.set("cmd", Json("ara")).set("action", Json("load")).set("docs", Json(docs.dump()));
  ++loads;
  fLive = !docs.a.empty();
  fH.send(c, {});
}

void AraHost::read(std::function<void(bool)> done) {
  if (!fCur || !live() || fH.safeMode()) { if (done) done(false); return; }
  song::Song* cur = fCur;
  Json c = Json::object();
  c.set("cmd", Json("ara")).set("action", Json("save"));
  ++reads; ++fAsking;
  fH.send(c, [this, cur, done](const Json& a) {
    --fAsking;
    const bool ch = cur == fCur && store(*cur, a);
    if (done) done(ch);
  });
}

bool AraHost::settle(double seconds) {
  if (!fCur || !live() || fH.safeMode()) return true;
  read();
  return fH.engine().waitFor([this] { return fAsking == 0; }, seconds);
}

void AraHost::select(const std::string& key, const std::vector<std::string>& clips) {
  if (key.empty() || fH.safeMode()) return;
  Json ids = Json::array();
  for (auto& id : clips) ids.a.push_back(Json(id));
  Json c = Json::object();
  c.set("cmd", Json("ara")).set("action", Json("select")).set("key", Json(key)).set("clips", Json(ids.dump()));
  fH.send(c, {});
}

void AraHost::notes(const std::string& key, const std::string& clip, std::function<void(bool, bool, const Json&, std::string)> done) {
  Json c = Json::object();
  c.set("cmd", Json("ara")).set("action", Json("notes")).set("key", Json(key)).set("clip", Json(clip));
  fH.send(c, [done](const Json& a) {
    const Json* n = a.find("notes");
    const Json* p = a.find("pending");
    if (done) done(okOf(a), p && p->boolean(), n ? *n : Json::array(), a.get("error"));
  });
}

}  // namespace fn::plug
