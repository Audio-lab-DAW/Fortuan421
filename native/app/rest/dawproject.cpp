// Fortuan Native (task NGP7 part C): DAWproject export and import, see dawproject.h.
#include "rest/dawproject.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "devices/catalog.h"
#include "devices/song_link.h"
#include "edits.h"
#include "json.h"
#include "song/song.h"
#include "zip.h"

namespace fn::rest {

namespace fs = std::filesystem;
using fm::Value;

// ---------------------------------------------------------------- XML
std::string XmlNode::attr(const std::string& k, const std::string& def) const {
  for (auto& a : attrs) if (a.first == k) return a.second;
  return def;
}
double XmlNode::num(const std::string& k, double def) const {
  const std::string v = attr(k);
  if (v.empty()) return def;
  char* e = nullptr;
  const double d = std::strtod(v.c_str(), &e);
  return e && e != v.c_str() ? d : def;
}
const XmlNode* XmlNode::child(const std::string& n) const {
  for (auto& k : kids) if (k.name == n) return &k;
  return nullptr;
}

std::string xmlEsc(const std::string& s) {
  std::string o;
  for (char c : s) {
    switch (c) {
      case '&': o += "&amp;"; break;
      case '<': o += "&lt;"; break;
      case '>': o += "&gt;"; break;
      case '"': o += "&quot;"; break;
      default: o += c;
    }
  }
  return o;
}

namespace {
std::string unesc(const std::string& s) {
  std::string o;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] != '&') { o += s[i]; continue; }
    const size_t e = s.find(';', i);
    if (e == std::string::npos) { o += s[i]; continue; }
    const std::string ent = s.substr(i + 1, e - i - 1);
    if (ent == "amp") o += '&';
    else if (ent == "lt") o += '<';
    else if (ent == "gt") o += '>';
    else if (ent == "quot") o += '"';
    else if (ent == "apos") o += '\'';
    else if (!ent.empty() && ent[0] == '#') {
      const long cp = ent.size() > 1 && ent[1] == 'x' ? std::strtol(ent.c_str() + 2, nullptr, 16) : std::strtol(ent.c_str() + 1, nullptr, 10);
      if (cp < 0x80) o += (char)cp;
      else if (cp < 0x800) { o += (char)(0xC0 | (cp >> 6)); o += (char)(0x80 | (cp & 63)); }
      else { o += (char)(0xE0 | (cp >> 12)); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); }
    } else { o += s.substr(i, e - i + 1); }
    i = e;
  }
  return o;
}
struct XmlParser {
  const std::string& s;
  size_t i = 0;
  int depth = 0;
  std::string err;
  void ws() { while (i < s.size() && std::isspace((unsigned char)s[i])) ++i; }
  bool skipMisc() {  // comments, <? ?>, <!DOCTYPE>
    for (;;) {
      ws();
      if (s.compare(i, 4, "<!--") == 0) { size_t e = s.find("-->", i); if (e == std::string::npos) return false; i = e + 3; }
      else if (s.compare(i, 2, "<?") == 0) { size_t e = s.find("?>", i); if (e == std::string::npos) return false; i = e + 2; }
      else if (s.compare(i, 2, "<!") == 0 && s.compare(i, 9, "<![CDATA[") != 0) { size_t e = s.find('>', i); if (e == std::string::npos) return false; i = e + 1; }
      else return true;
    }
  }
  std::string name() {
    size_t a = i;
    while (i < s.size() && !std::isspace((unsigned char)s[i]) && s[i] != '>' && s[i] != '/' && s[i] != '=') ++i;
    return s.substr(a, i - a);
  }
  bool element(XmlNode& n) {
    if (++depth > 200) { err = "nested too deep"; return false; }
    if (i >= s.size() || s[i] != '<') { err = "expected <"; return false; }
    ++i;
    n.name = name();
    for (;;) {
      ws();
      if (i >= s.size()) { err = "unexpected end"; return false; }
      if (s[i] == '/') { if (s.compare(i, 2, "/>") != 0) { err = "bad />"; return false; } i += 2; --depth; return true; }
      if (s[i] == '>') { ++i; break; }
      std::string k = name();
      ws();
      if (i >= s.size() || s[i] != '=') { err = "attribute without value: " + k; return false; }
      ++i;
      ws();
      if (i >= s.size() || (s[i] != '"' && s[i] != '\'')) { err = "attribute value without quotes"; return false; }
      const char q = s[i++];
      const size_t e = s.find(q, i);
      if (e == std::string::npos) { err = "unclosed attribute"; return false; }
      n.attrs.push_back({k, unesc(s.substr(i, e - i))});
      i = e + 1;
    }
    for (;;) {  // content
      const size_t lt = s.find('<', i);
      if (lt == std::string::npos) { err = "unclosed <" + n.name + ">"; return false; }
      n.text += unesc(s.substr(i, lt - i));
      i = lt;
      if (s.compare(i, 9, "<![CDATA[") == 0) {
        const size_t e = s.find("]]>", i);
        if (e == std::string::npos) { err = "unclosed CDATA"; return false; }
        n.text += s.substr(i + 9, e - i - 9);
        i = e + 3;
      } else if (s.compare(i, 4, "<!--") == 0 || s.compare(i, 2, "<?") == 0) {
        if (!skipMisc()) { err = "unclosed comment"; return false; }
      } else if (s.compare(i, 2, "</") == 0) {
        const size_t e = s.find('>', i);
        if (e == std::string::npos) { err = "unclosed end tag"; return false; }
        i = e + 1;
        --depth;
        return true;
      } else {
        n.kids.emplace_back();
        if (!element(n.kids.back())) return false;
      }
    }
  }
};

std::string fmt(double d) { char b[40]; std::snprintf(b, sizeof b, "%.6g", d); return b; }
std::string hexColor(SkColor c) { char b[16]; std::snprintf(b, sizeof b, "#%02x%02x%02x", (int)SkColorGetR(c), (int)SkColorGetG(c), (int)SkColorGetB(c)); return b; }
}  // namespace

bool parseXml(const std::string& text, XmlNode& root, std::string& err) {
  XmlParser p{text};
  if (!p.skipMisc() || p.i >= text.size()) { err = "no XML element"; return false; }
  if (!p.element(root)) { err = p.err; return false; }
  return true;
}

// ---------------------------------------------------------------- export
bool exportDawproject(const song::Song& s, const std::string& path, std::string& err) {
  int nid = 0;
  auto id = [&] { return "id" + std::to_string(nid++); };
  std::ostringstream x;
  x << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Project version=\"1.0\">\n";
  x << "  <Application name=\"Fortuan\" version=\"native\"/>\n";
  x << "  <Transport>\n    <Tempo max=\"666\" min=\"20\" unit=\"bpm\" value=\"" << fmt(s.bpm) << "\" id=\"" << id() << "\" name=\"Tempo\"/>\n";
  x << "    <TimeSignature denominator=\"4\" numerator=\"4\" id=\"" << id() << "\"/>\n  </Transport>\n  <Structure>\n";
  const std::string master = id();
  std::vector<std::string> trackIds;
  struct File { std::string zipName, disk; };
  std::vector<File> files;
  for (auto& t : s.tracks) {
    trackIds.push_back(id());
    if (t.bus || t.group) continue;
    const bool audio = t.kind == "audio";
    x << "    <Track contentType=\"" << (audio ? "audio" : "notes") << "\" loaded=\"true\" id=\"" << trackIds.back() << "\" name=\""
      << xmlEsc(t.name) << "\" color=\"" << hexColor(t.color) << "\">\n";
    x << "      <Channel audioChannels=\"2\" destination=\"" << master << "\" role=\"regular\" solo=\"" << (t.solo ? "true" : "false") << "\" id=\""
      << id() << "\">\n";
    x << "        <Mute value=\"" << (t.mute ? "true" : "false") << "\" id=\"" << id() << "\" name=\"Mute\"/>\n";
    x << "        <Pan max=\"1\" min=\"0\" unit=\"normalized\" value=\"" << fmt((t.pan + 1) / 2) << "\" id=\"" << id() << "\" name=\"Pan\"/>\n";
    x << "        <Volume max=\"2\" min=\"0\" unit=\"linear\" value=\"" << fmt(t.vol) << "\" id=\"" << id() << "\" name=\"Volume\"/>\n";
    x << "      </Channel>\n    </Track>\n";
  }
  x << "    <Track contentType=\"audio notes\" loaded=\"true\" id=\"" << id() << "\" name=\"Master\">\n      <Channel audioChannels=\"2\" role=\"master\" solo=\"false\" id=\""
    << master << "\">\n        <Volume max=\"2\" min=\"0\" unit=\"linear\" value=\"" << fmt(std::pow(10, s.masterDb / 20)) << "\" id=\"" << id()
    << "\" name=\"Volume\"/>\n      </Channel>\n    </Track>\n  </Structure>\n";
  x << "  <Arrangement id=\"" << id() << "\">\n    <Lanes timeUnit=\"beats\" id=\"" << id() << "\">\n";
  int missing = 0;
  for (size_t ti = 0; ti < s.tracks.size(); ++ti) {
    const song::Track& t = s.tracks[ti];
    if (t.bus || t.group || t.clips.empty()) continue;
    x << "      <Lanes track=\"" << trackIds[ti] << "\" id=\"" << id() << "\">\n        <Clips id=\"" << id() << "\">\n";
    for (auto& c : t.clips) {
      if (c.midi || c.buf.empty()) {
        x << "          <Clip time=\"" << fmt(c.start) << "\" duration=\"" << fmt(c.len) << "\" playStart=\"" << fmt(c.off) << "\" name=\""
          << xmlEsc(c.name) << "\"" << (c.mute ? " enable=\"false\"" : "") << ">\n            <Notes id=\"" << id() << "\">\n";
        for (auto& n : c.notes)
          x << "              <Note time=\"" << fmt(n.s + c.off) << "\" duration=\"" << fmt(n.l) << "\" channel=\"0\" key=\"" << (int)n.p
            << "\" vel=\"" << fmt(n.v) << "\" rel=\"" << fmt(n.v) << "\"/>\n";
        x << "            </Notes>\n          </Clip>\n";
        continue;
      }
      const std::string wav = s.wavPath(c.buf);
      auto au = s.audio.find(c.buf);
      if (wav.empty() || !fs::exists(wav) || au == s.audio.end()) { ++missing; continue; }
      std::string zn = "audio/" + c.buf + ".wav";
      for (char& ch : zn) if (!(std::isalnum((unsigned char)ch) || ch == '/' || ch == '.' || ch == '_' || ch == '-')) ch = '_';
      bool have = false;
      for (auto& f : files) have = have || f.zipName == zn;
      if (!have) files.push_back({zn, wav});
      const double secs = (double)au->second.len / std::max(1.0, au->second.sr), beats = secs * s.bpm / 60.0;
      x << "          <Clip time=\"" << fmt(c.start) << "\" duration=\"" << fmt(c.len) << "\" playStart=\"" << fmt(c.off) << "\" name=\""
        << xmlEsc(c.name) << "\"" << (c.mute ? " enable=\"false\"" : "") << ">\n";
      x << "            <Warps contentTimeUnit=\"seconds\" timeUnit=\"beats\" id=\"" << id() << "\">\n";
      x << "              <Audio algorithm=\"stretch\" channels=\"" << au->second.ch << "\" duration=\"" << fmt(secs) << "\" sampleRate=\""
        << (int)au->second.sr << "\" id=\"" << id() << "\">\n                <File path=\"" << zn << "\"/>\n              </Audio>\n";
      x << "              <Warp time=\"0\" contentTime=\"0\"/>\n              <Warp time=\"" << fmt(beats) << "\" contentTime=\"" << fmt(secs) << "\"/>\n";
      x << "            </Warps>\n          </Clip>\n";
    }
    x << "        </Clips>\n      </Lanes>\n";
  }
  x << "    </Lanes>\n  </Arrangement>\n</Project>\n";
  const std::string meta = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<MetaData>\n  <Title>" + xmlEsc(s.name) +
                           "</Title>\n  <Comment>Exported from Fortuan</Comment>\n</MetaData>\n";
  fm::zip::Writer w;
  if (!w.add("project.xml", x.str(), true) || !w.add("metadata.xml", meta, true)) { err = "cannot pack the project"; return false; }
  for (auto& f : files) {
    std::ifstream in(fs::u8path(f.disk), std::ios::binary);
    std::string b((std::istreambuf_iterator<char>(in)), {});
    if (b.empty() || !w.add(f.zipName, b, false)) { err = "cannot read " + f.disk; return false; }
  }
  w.finish();
  std::ofstream o(fs::u8path(path), std::ios::binary);
  o.write(w.bytes().data(), (std::streamsize)w.bytes().size());
  if (!o) { err = "cannot write " + path; return false; }
  if (missing) err = std::to_string(missing) + " audio clip(s) had no audio file and were left out";
  return true;
}

// ---------------------------------------------------------------- import
namespace {
void collect(const XmlNode& n, const std::string& name, std::vector<const XmlNode*>& out) {
  if (n.name == name) out.push_back(&n);
  for (auto& k : n.kids) collect(k, name, out);
}
const XmlNode* find(const XmlNode& n, const std::string& name) {
  if (n.name == name) return &n;
  for (auto& k : n.kids) if (const XmlNode* r = find(k, name)) return r;
  return nullptr;
}
}  // namespace

bool readDawproject(const std::string& path, const std::string& tempDir, Value& song, std::vector<DawAudioClip>& audio, std::string& err) {
  std::ifstream in(fs::u8path(path), std::ios::binary);
  std::string bytes((std::istreambuf_iterator<char>(in)), {});
  fm::zip::Reader z;
  if (!z.open(bytes, err)) return false;
  std::string xml;
  if (!z.get("project.xml", (size_t)64 << 20, xml, err)) return false;
  XmlNode P;
  if (!parseXml(xml, P, err)) { err = "project.xml: " + err; return false; }
  if (P.name != "Project") { err = "not a DAWproject"; return false; }
  double bpm = 120;
  if (const XmlNode* t = find(P, "Tempo")) bpm = std::clamp(t->num("value", 120), 20.0, 999.0);
  // tracks by id (Structure, folders included)
  std::vector<const XmlNode*> trs;
  if (const XmlNode* st = P.child("Structure")) collect(*st, "Track", trs);
  std::vector<Value> tracks;
  std::vector<std::string> ids;
  const dev::DeviceDef* keys = dev::Catalog::get().inst("keys");
  for (const XmlNode* t : trs) {
    const XmlNode* ch = t->child("Channel");
    if (ch && ch->attr("role") == "master") continue;
    if (ch && (ch->attr("role") == "effect" || ch->attr("role") == "submix")) continue;
    const std::string ct = t->attr("contentType");
    if (ct.empty() && !t->kids.empty() && t->child("Track")) continue;  // a folder
    const bool isAudio = ct.find("notes") == std::string::npos;
    fm::ObjBuilder b;
    b.set(fm::key("id"), Value::str("t" + fm::edits::newId()));
    b.set(fm::key("kind"), Value::str(isAudio ? "audio" : "inst"));
    b.set(fm::key("name"), Value::str(t->attr("name", isAudio ? "Audio" : "Instrument")));
    b.set(fm::key("color"), Value::str(t->attr("color", isAudio ? "#4cc9f0" : "#7a8bff")));
    double vol = 0.8, pan = 0;
    bool mute = false, solo = false;
    if (ch) {
      if (const XmlNode* v = ch->child("Volume")) vol = std::clamp(v->num("value", 0.8), 0.0, 2.0);
      if (const XmlNode* p = ch->child("Pan")) pan = std::clamp(p->num("value", 0.5) * 2 - 1, -1.0, 1.0);
      if (const XmlNode* m = ch->child("Mute")) mute = m->attr("value") == "true";
      solo = ch->attr("solo") == "true";
    }
    b.set(fm::key("vol"), Value::num(vol));
    b.set(fm::key("pan"), Value::num(pan));
    b.set(fm::key("mute"), Value::boolean(mute));
    b.set(fm::key("solo"), Value::boolean(solo));
    b.set(fm::key("fx"), fm::emptyArr());
    b.set(fm::key("clips"), fm::emptyArr());
    if (!isAudio && keys) b.set(fm::key("inst"), dev::newInst(*keys));
    tracks.push_back(b.build());
    ids.push_back(t->attr("id"));
  }
  auto trackIndex = [&](const std::string& id) { for (size_t i = 0; i < ids.size(); ++i) if (ids[i] == id) return (int)i; return -1; };
  std::vector<std::vector<Value>> clips(tracks.size());
  int audioN = 0;
  std::vector<const XmlNode*> lanes;
  if (const XmlNode* ar = P.child("Arrangement")) collect(*ar, "Lanes", lanes);
  for (const XmlNode* L : lanes) {
    const int ti = trackIndex(L->attr("track"));
    if (ti < 0) continue;
    std::vector<const XmlNode*> cs;
    collect(*L, "Clip", cs);
    for (const XmlNode* c : cs) {
      const double start = c->num("time"), len = std::max(0.0625, c->num("duration", 4)), off = c->num("playStart");
      if (const XmlNode* ns = find(*c, "Notes")) {
        std::vector<song::Song::ENote> notes;
        for (auto& n : ns->kids) {
          if (n.name != "Note") continue;
          song::Song::ENote e;
          e.s = n.num("time");
          e.l = std::max(1 / 64.0, n.num("duration", 0.25));
          e.p = std::clamp((int)n.num("key", 60), 0, 127);
          e.v = std::clamp(n.num("vel", 0.8), 0.0, 1.0);
          notes.push_back(e);
        }
        fm::ObjBuilder b;
        b.set(fm::key("id"), Value::str(fm::edits::newId()));
        b.set(fm::key("name"), Value::str(c->attr("name", "Clip")));
        b.set(fm::key("start"), Value::num(start));
        b.set(fm::key("len"), Value::num(len));
        b.set(fm::key("off"), Value::num(off));
        b.set(fm::key("notes"), song::Song::notesValue(notes));
        if (c->attr("enable") == "false") b.set(fm::key("mute"), Value::boolean(true));
        clips[ti].push_back(b.build());
      } else if (const XmlNode* au = find(*c, "Audio")) {
        const XmlNode* f = au->child("File");
        std::string part = f ? f->attr("path") : "";
        std::string data, e2;
        if (part.empty() || f->attr("external") == "true" || !z.get(part, (size_t)2 << 30, data, e2)) continue;
        // seconds of audio per beat: from the warps when there are two, else the tempo
        double secPerBeat = 60.0 / bpm;
        if (const XmlNode* w = find(*c, "Warps")) {
          std::vector<const XmlNode*> ws;
          for (auto& k : w->kids) if (k.name == "Warp") ws.push_back(&k);
          if (ws.size() >= 2 && ws.back()->num("time") > ws.front()->num("time"))
            secPerBeat = (ws.back()->num("contentTime") - ws.front()->num("contentTime")) / (ws.back()->num("time") - ws.front()->num("time"));
        }
        std::string ext = fs::path(part).extension().string();
        const std::string tmp = (fs::path(tempDir) / ("daw-" + std::to_string(audioN++) + (ext.empty() ? ".wav" : ext))).string();
        std::ofstream o(fs::u8path(tmp), std::ios::binary);
        o.write(data.data(), (std::streamsize)data.size());
        o.close();
        DawAudioClip a;
        a.track = ti;
        a.file = tmp;
        a.name = c->attr("name", fs::path(part).stem().string());
        a.start = start;
        a.len = len;
        a.off = off * (secPerBeat / (60.0 / bpm));  // beats of the clip at the song's tempo
        audio.push_back(a);
      }
    }
  }
  for (size_t i = 0; i < tracks.size(); ++i) tracks[i] = fm::objWith(tracks[i], fm::key("clips"), fm::makeArr(std::move(clips[i])));
  fm::ObjBuilder S;
  S.set(fm::key("bpm"), Value::num(bpm));
  S.set(fm::key("tracks"), fm::makeArr(std::move(tracks)));
  song = S.build();
  if (ids.empty()) { err = "the project has no tracks"; return false; }
  return true;
}

}  // namespace fn::rest
