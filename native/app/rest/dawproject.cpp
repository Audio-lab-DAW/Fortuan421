// Fortuan Native (task NGP7 part C): DAWproject export and import, see dawproject.h.
#include "rest/dawproject.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <unordered_map>

#include "devices/catalog.h"
#include "devices/song_link.h"
#include "edits.h"
#include "json.h"
#include "song/knobs.h"
#include "song/shape.h"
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

// a line between two dots of f, as straight pieces that stay within `tol` of it
namespace {
void straight(const std::function<double(double)>& f, double a, double b, double tol, std::vector<double>& at, int depth = 0) {
  const double m = (a + b) / 2, fa = f(a), fb = f(b);
  bool ok = depth >= 7 || b - a < 1 / 64.0;
  if (!ok) {
    ok = true;
    for (double t : {0.25, 0.5, 0.75}) ok = ok && std::fabs(f(a + (b - a) * t) - (fa + (fb - fa) * t)) <= tol;
  }
  if (ok) { at.push_back(b); return; }
  straight(f, a, m, tol, at, depth + 1);
  straight(f, m, b, tol, at, depth + 1);
}
std::string count(size_t n, const char* one, const char* many) { return std::to_string(n) + " " + (n == 1 ? one : many); }
std::string some(const std::set<std::string>& names) {  // "A, B, C and 4 more"
  std::string o;
  size_t i = 0;
  for (auto& n : names) {
    if (i == 4 && names.size() > 5) return o + " and " + std::to_string(names.size() - 4) + " more";
    o += (i ? (i + 1 == names.size() ? " and " : ", ") : "") + n;
    ++i;
  }
  return o;
}
}  // namespace

// ---------------------------------------------------------------- export
bool exportDawproject(const song::Song& s, const std::string& path, std::string& err, std::vector<std::string>* left) {
  int nid = 0;
  auto id = [&] { return "id" + std::to_string(nid++); };
  const Value& S = s.value();
  const Value T = S.get("tracks");
  std::ostringstream x;
  const std::string tempoId = id();
  auto whole = [](const Value& v, int def) { return v.isNum() && v.num() >= 1 && v.num() <= 64 ? (int)v.num() : def; };
  x << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Project version=\"1.0\">\n";
  x << "  <Application name=\"Fortuan\" version=\"native\"/>\n";
  x << "  <Transport>\n    <Tempo max=\"666\" min=\"20\" unit=\"bpm\" value=\"" << fmt(s.bpm) << "\" id=\"" << tempoId << "\" name=\"Tempo\"/>\n";
  const std::string sigId = id();
  x << "    <TimeSignature denominator=\"" << whole(S.get("sigD"), 4) << "\" numerator=\"" << whole(S.get("sigN"), 4) << "\" id=\"" << sigId
    << "\"/>\n  </Transport>\n  <Structure>\n";
  const std::string master = id();
  std::vector<std::string> trackIds, chanIds;
  std::unordered_map<std::string, size_t> byId;
  for (size_t i = 0; i < s.tracks.size(); ++i) { trackIds.push_back(id()); chanIds.push_back(id()); byId[s.tracks[i].id] = i; }
  std::map<std::string, std::string> paramIds;  // knob id -> the parameter's id in the file
  std::vector<bool> written(s.tracks.size(), false);
  std::function<void(size_t, std::string)> track = [&](size_t i, std::string in) {
    const song::Track& t = s.tracks[i];
    written[i] = true;
    const char* what = t.group ? "tracks" : t.kind == "audio" || t.kind == "return" ? "audio" : "notes";
    const char* role = t.group ? "submix" : t.kind == "return" ? "effect" : "regular";
    std::string dest = master;
    if (auto o = byId.find(t.out); o != byId.end() && o->second != i) dest = chanIds[o->second];
    else if (auto g = byId.find(t.grp); t.out != "master" && g != byId.end() && g->second != i) dest = chanIds[g->second];
    x << in << "<Track contentType=\"" << what << "\" loaded=\"true\" id=\"" << trackIds[i] << "\" name=\"" << xmlEsc(t.name) << "\" color=\""
      << hexColor(t.color) << "\">\n";
    x << in << "  <Channel audioChannels=\"2\" destination=\"" << dest << "\" role=\"" << role << "\" solo=\"" << (t.solo ? "true" : "false")
      << "\" id=\"" << chanIds[i] << "\">\n";
    x << in << "    <Mute value=\"" << (t.mute ? "true" : "false") << "\" id=\"" << id() << "\" name=\"Mute\"/>\n";
    x << in << "    <Pan max=\"1\" min=\"0\" unit=\"normalized\" value=\"" << fmt((t.panMid() + 1) / 2) << "\" id=\""
      << (paramIds["t:" + t.id + ":pan"] = id()) << "\" name=\"Pan\"/>\n";
    // sends: the levels, and those only automation opens
    std::map<std::string, double> sends;
    if (t.kind != "return") {
      for (auto& [rid, v] : t.sends) sends[rid] = v;
      const std::string sd = "t:" + t.id + ":sd-";
      for (auto& [pid, pts] : s.pauto) if (pid.rfind(sd, 0) == 0 && !pts.empty()) sends.emplace(pid.substr(sd.size()), 0);
    }
    for (auto it = sends.begin(); it != sends.end();) it = byId.count(it->first) ? std::next(it) : sends.erase(it);
    if (!sends.empty()) {
      x << in << "    <Sends>\n";
      for (auto& [rid, v] : sends) {
        const bool pre = std::find(t.sendPre.begin(), t.sendPre.end(), rid) != t.sendPre.end();
        x << in << "      <Send destination=\"" << chanIds[byId[rid]] << "\" type=\"" << (pre ? "pre" : "post") << "\" id=\"" << id()
          << "\">\n" << in << "        <Volume max=\"1\" min=\"0\" unit=\"linear\" value=\"" << fmt(v) << "\" id=\""
          << (paramIds["t:" + t.id + ":sd-" + rid] = id()) << "\" name=\"Send\"/>\n" << in << "      </Send>\n";
      }
      x << in << "    </Sends>\n";
    }
    x << in << "    <Volume max=\"2\" min=\"0\" unit=\"linear\" value=\"" << fmt(t.vol) << "\" id=\"" << (paramIds["t:" + t.id + ":vol"] = id())
      << "\" name=\"Volume\"/>\n" << in << "  </Channel>\n";
    if (t.group)
      for (size_t k = 0; k < s.tracks.size(); ++k) if (!written[k] && s.tracks[k].grp == t.id) track(k, in + "  ");
    x << in << "</Track>\n";
  };
  for (size_t i = 0; i < s.tracks.size(); ++i) {
    auto g = byId.find(s.tracks[i].grp);
    if (!written[i] && (g == byId.end() || !s.tracks[g->second].group)) track(i, "    ");
  }
  for (size_t i = 0; i < s.tracks.size(); ++i) if (!written[i]) track(i, "    ");
  x << "    <Track contentType=\"audio notes\" loaded=\"true\" id=\"" << id() << "\" name=\"Master\">\n      <Channel audioChannels=\"2\" role=\"master\" solo=\"false\" id=\""
    << master << "\">\n        <Volume max=\"2\" min=\"0\" unit=\"linear\" value=\"" << fmt(std::pow(10, s.masterDb / 20)) << "\" id=\"" << id()
    << "\" name=\"Volume\"/>\n      </Channel>\n    </Track>\n  </Structure>\n";
  x << "  <Arrangement id=\"" << id() << "\">\n    <Lanes timeUnit=\"beats\" id=\"" << id() << "\">\n";
  struct File { std::string zipName, disk; };
  std::vector<File> files;
  int missing = 0;
  size_t shapes = 0, edited = 0, autoOther = 0, autoOff = 0;
  std::set<std::string> devices, instruments;
  const Value tempoMap = S.get("tempo");
  for (size_t ti = 0; ti < s.tracks.size(); ++ti) {
    const song::Track& t = s.tracks[ti];
    std::vector<std::string> lanes;
    for (const std::string& pid : {"t:" + t.id + ":vol", "t:" + t.id + ":pan"}) lanes.push_back(pid);
    for (auto& [pid, p] : paramIds) if (pid.rfind("t:" + t.id + ":sd-", 0) == 0) lanes.push_back(pid);
    std::erase_if(lanes, [&](const std::string& pid) {
      auto a = s.pauto.find(pid);
      const Value off = S.get("pautoOff").get(pid);
      return a == s.pauto.end() || a->second.empty() || (off.isBool() && off.boolean()) || (off.isNum() && off.num() != 0);
    });
    if (t.clips.empty() && lanes.empty()) continue;
    x << "      <Lanes track=\"" << trackIds[ti] << "\" id=\"" << id() << "\">\n";
    if (!t.clips.empty()) x << "        <Clips id=\"" << id() << "\">\n";
    for (auto& c : t.clips) {
      if (!c.env.empty()) ++shapes;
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
      if (wav.empty() || !fs::exists(fs::u8path(wav)) || au == s.audio.end()) { ++missing; continue; }
      if (c.pitchEdit || c.gain != 0) ++edited;
      std::string zn = "audio/" + c.buf + ".wav";
      for (char& ch : zn) if (!(std::isalnum((unsigned char)ch) || ch == '/' || ch == '.' || ch == '_' || ch == '-')) ch = '_';
      bool have = false;
      for (auto& f : files) have = have || f.zipName == zn;
      if (!have) files.push_back({zn, wav});
      const double secs = (double)au->second.len / std::max(1.0, au->second.sr);
      std::vector<song::WarpPt> warp;
      if (c.warpOn && c.warp.size() >= 2) warp = c.warp;
      else { song::Clip k = c; k.warpOn = false; k.dur = secs; warp = s.plainWarp(k); }  // its own speed, through every tempo change
      const double from = c.warpOn ? c.off : c.start - s.recStart(c);
      x << "          <Clip time=\"" << fmt(c.start) << "\" duration=\"" << fmt(c.len) << "\" playStart=\"" << fmt(from) << "\" name=\""
        << xmlEsc(c.name) << "\"" << (c.mute ? " enable=\"false\"" : "");
      if (c.fi > 0 || c.fo > 0) x << " fadeTimeUnit=\"beats\" fadeInTime=\"" << fmt(c.fi) << "\" fadeOutTime=\"" << fmt(c.fo) << "\"";
      x << ">\n            <Warps contentTimeUnit=\"seconds\" timeUnit=\"beats\" id=\"" << id() << "\">\n";
      x << "              <Audio algorithm=\"stretch\" channels=\"" << au->second.ch << "\" duration=\"" << fmt(secs) << "\" sampleRate=\""
        << (int)au->second.sr << "\" id=\"" << id() << "\">\n                <File path=\"" << zn << "\"/>\n              </Audio>\n";
      for (auto& w : warp) x << "              <Warp time=\"" << fmt(w.b) << "\" contentTime=\"" << fmt(w.s) << "\"/>\n";
      x << "            </Warps>\n          </Clip>\n";
    }
    if (!t.clips.empty()) x << "        </Clips>\n";
    for (auto& pid : lanes) {
      const song::Knob k = song::findKnob(T, pid);
      const std::vector<song::Pt>& P = s.pauto.at(pid);
      if (!k || k.key == "panl" || k.key == "panr") continue;  // a DAWproject has one pan per channel: a split one goes out as its middle
      const bool pan = k.kind == song::Knob::Pan;
      auto out = [&](double n) { return pan ? n : k.real(n); };
      auto f = [&](double b) { return out(song::ptsAt(P, b, 0)); };
      x << "        <Points unit=\"" << (pan ? "normalized" : "linear") << "\" id=\"" << id() << "\">\n          <Target parameter=\"" << paramIds[pid] << "\"/>\n";
      auto point = [&](double b, double v, bool hold) {
        x << "          <RealPoint time=\"" << fmt(b) << "\" value=\"" << fmt(v) << "\" interpolation=\"" << (hold ? "hold" : "linear") << "\"/>\n";
      };
      for (size_t i = 0; i < P.size(); ++i) {
        const bool hold = P[i].s == "h";
        point(P[i].b, out(P[i].v), hold);
        if (hold || i + 1 >= P.size() || P[i + 1].b - P[i].b < 1e-6) continue;
        // inside the piece only: at its end the next dot is written by itself
        auto g = [&](double b) { return b >= P[i + 1].b - 1e-9 ? out(P[i + 1].v) : f(b); };
        std::vector<double> at;
        straight(g, P[i].b, P[i + 1].b, 0.004, at);
        at.pop_back();
        for (double b : at) point(b, g(b), false);
      }
      x << "        </Points>\n";
    }
    x << "      </Lanes>\n";
  }
  x << "    </Lanes>\n";
  // sections and markers, in time order
  struct Mark { double b; std::string name; std::string color; };
  std::vector<Mark> marks;
  for (auto& c : s.sections) marks.push_back({c.start, c.name, hexColor(c.color)});
  const Value M = S.get("markers");
  for (uint32_t i = 0; i < M.size(); ++i) marks.push_back({M.at(i).get("b").num(), std::string(M.at(i).get("name").str()), std::string(M.at(i).get("color").str())});
  std::stable_sort(marks.begin(), marks.end(), [](const Mark& a, const Mark& b) { return a.b < b.b; });
  if (!marks.empty()) {
    x << "    <Markers timeUnit=\"beats\" id=\"" << id() << "\">\n";
    for (auto& m : marks) x << "      <Marker time=\"" << fmt(m.b) << "\" name=\"" << xmlEsc(m.name) << "\"" << (m.color.empty() ? "" : " color=\"" + xmlEsc(m.color) + "\"") << "/>\n";
    x << "    </Markers>\n";
  }
  if (tempoMap.size()) {
    auto on = [](const Value& v) { return v.isBool() && v.boolean(); };
    x << "    <TempoAutomation unit=\"bpm\" timeUnit=\"beats\" id=\"" << id() << "\">\n      <Target parameter=\"" << tempoId << "\"/>\n";
    x << "      <RealPoint time=\"0\" value=\"" << fmt(s.bpm) << "\" interpolation=\"" << (on(S.get("tempoRamp0")) ? "linear" : "hold") << "\"/>\n";
    for (uint32_t i = 0; i < tempoMap.size(); ++i)
      x << "      <RealPoint time=\"" << fmt(tempoMap.at(i).get("b").num()) << "\" value=\"" << fmt(tempoMap.at(i).get("bpm").num()) << "\" interpolation=\""
        << (on(tempoMap.at(i).get("ramp")) ? "linear" : "hold") << "\"/>\n";
    x << "    </TempoAutomation>\n";
  }
  const Value sigs = S.get("sigs");
  if (sigs.size()) {
    x << "    <TimeSignatureAutomation timeUnit=\"beats\" id=\"" << id() << "\">\n      <Target parameter=\"" << sigId << "\"/>\n";
    for (uint32_t i = 0; i < sigs.size(); ++i)
      x << "      <TimeSignaturePoint time=\"" << fmt(sigs.at(i).get("b").num()) << "\" numerator=\"" << whole(sigs.at(i).get("n"), 4) << "\" denominator=\""
        << whole(sigs.at(i).get("d"), 4) << "\"/>\n";
    x << "    </TimeSignatureAutomation>\n";
  }
  x << "  </Arrangement>\n</Project>\n";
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
  o.close();
  if (!o) { err = "cannot write " + path; return false; }
  // what the format or this export does not carry
  if (!left) return true;
  auto deviceName = [](const std::string& type) { const dev::DeviceDef* d = dev::Catalog::get().fx(type); return d ? d->name : type; };
  for (size_t i = 0; i < s.tracks.size(); ++i) {
    for (auto& f : s.tracks[i].fx) devices.insert(deviceName(f.type));
    const Value I = T.at((uint32_t)i).get("inst");
    if (I.isObj()) {
      const dev::DeviceDef* d = dev::Catalog::get().inst(std::string(I.get("preset").str()));
      instruments.insert(d ? d->name : "an instrument");
    }
  }
  for (auto& f : s.masterFx) devices.insert(deviceName(f.type));
  for (auto& [pid, pts] : s.pauto) {
    if (pts.empty()) continue;
    const Value off = S.get("pautoOff").get(pid);
    if ((off.isBool() && off.boolean()) || (off.isNum() && off.num() != 0)) ++autoOff;
    else if (!paramIds.count(pid)) ++autoOther;
  }
  size_t launch = 0;
  for (auto& [tid, row] : s.ses.slots) launch += row.size();
  if (missing) left->push_back(count((size_t)missing, "audio clip has", "audio clips have") + " no audio file");
  if (!instruments.empty()) left->push_back("The sound of the instruments (" + some(instruments) + "): the notes are there, pick an instrument in the other app");
  if (!devices.empty()) left->push_back("Effects: " + some(devices));
  if (autoOther) left->push_back("Automation of " + count(autoOther, "instrument or effect knob", "instrument and effect knobs"));
  if (autoOff) left->push_back(count(autoOff, "automation lane that is", "automation lanes that are") + " switched off");
  if (shapes) left->push_back("Envelopes inside " + count(shapes, "clip", "clips"));
  if (edited) left->push_back("Gain or pitch edits of " + count(edited, "audio clip", "audio clips"));
  if (launch) left->push_back(count(launch, "clip", "clips") + " in the clip launcher");
  return true;
}

// ---------------------------------------------------------------- import
namespace {
bool yes(const std::string& v) { return v == "true" || v == "1"; }
// a level in the unit the file names: linear gain
double gainOf(double v, const std::string& unit) {
  if (unit == "decibel") return v <= -100 ? 0 : std::pow(10, v / 20);
  return unit == "percent" ? v / 100 : v;
}
struct Lane {  // one timeline of one track, its times in beats after x * mul
  const XmlNode* n;
  std::string track;
  double mul;
};
// Clips and Points under the arrangement; the track and the time unit come from the Lanes around them. Stops at them: a
// clip's own content is read with the clip.
void lanesOf(const XmlNode& n, std::string track, double mul, double secToBeat, std::vector<Lane>& out) {
  if (!n.attr("track").empty()) track = n.attr("track");
  const std::string u = n.attr("timeUnit");
  if (!u.empty()) mul = u == "seconds" ? secToBeat : 1;
  if (n.name == "Clips" || n.name == "Points") { out.push_back({&n, track, mul}); return; }
  if (n.name == "Lanes" || n.name == "Arrangement") for (auto& k : n.kids) lanesOf(k, track, mul, secToBeat, out);
}
// one stretch of a clip on the song's time line: content beats [off, off + len) play from `start`
struct Piece { double start, len, off; };
std::vector<Piece> pieces(const XmlNode& c, double mul, double contentMul) {
  const double start = c.num("time") * mul, len = std::max(0.0625, c.num("duration", 4) * mul), off = c.num("playStart") * contentMul;
  const double a = c.num("loopStart") * contentMul, b = c.num("loopEnd") * contentMul;
  std::vector<Piece> r;
  if (c.attr("loopEnd").empty() || b - a < 1 / 32.0 || off >= b || off + len <= b + 1e-6) return {{start, len, off}};
  double at = 0, from = off;
  while (at < len - 1e-6 && r.size() < 2000) {
    const double l = std::min(b - from, len - at);
    r.push_back({start + at, l, from});
    at += l;
    from = a;
  }
  return r;
}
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

bool readDawproject(const std::string& path, const std::string& tempDir, Value& song, std::vector<DawAudioClip>& audio, std::string& err,
                    std::vector<std::string>* left) {
  std::ifstream in(fs::u8path(path), std::ios::binary);
  std::string bytes((std::istreambuf_iterator<char>(in)), {});
  fm::zip::Reader z;
  if (!z.open(bytes, err)) return false;
  std::string xml;
  if (!z.get("project.xml", (size_t)64 << 20, xml, err)) return false;
  XmlNode P;
  if (!parseXml(xml, P, err)) { err = "project.xml: " + err; return false; }
  if (P.name != "Project") { err = "not a DAWproject"; return false; }
  auto K = [](const char* k) { return fm::key(k); };
  double bpm = 120;
  int sigN = 4, sigD = 4;
  std::string tempoId;
  if (const XmlNode* tr = P.child("Transport")) {
    if (const XmlNode* t = tr->child("Tempo")) { bpm = std::clamp(t->num("value", 120), 20.0, 999.0); tempoId = t->attr("id"); }
    if (const XmlNode* t = tr->child("TimeSignature")) { sigN = std::clamp((int)t->num("numerator", 4), 1, 64); sigD = std::clamp((int)t->num("denominator", 4), 1, 64); }
  }
  // the tempo changes first: they say where a recording that plays at its own speed lies
  std::vector<song::TempoPt> tempo;
  bool ramp0 = false;
  if (const XmlNode* ar = P.child("Arrangement"); const XmlNode* A = ar ? ar->child("TempoAutomation") : nullptr) {
    const double unit = A->attr("timeUnit") == "seconds" ? bpm / 60 : 1;
    double first = bpm;
    for (auto& q : A->kids) {
      if (q.name != "RealPoint") continue;
      const double b = q.num("time") * unit, v = std::clamp(q.num("value", bpm), 20.0, 999.0);
      const bool ramp = q.attr("interpolation", "linear") != "hold";
      if (b <= 1e-6) { first = v; ramp0 = ramp; continue; }
      tempo.push_back({b, v, ramp, 0});
    }
    if (!tempo.empty()) bpm = first;
  }
  song::TempoMap map;
  map.set(bpm, ramp0, tempo);
  const double bps = bpm / 60;

  // ---- tracks: groups keep the tracks inside them, returns come last
  struct Tr { const XmlNode* n; std::string id, grp; const char* kind; };
  std::vector<Tr> order, returns;
  std::unordered_map<std::string, std::string> byTrack, byChannel;  // the file's ids -> ours
  std::string masterChannel;
  double masterGain = 1;
  std::set<std::string> devices;
  size_t vcas = 0;
  std::function<void(const XmlNode&, const std::string&)> walk = [&](const XmlNode& t, const std::string& grp) {
    const XmlNode* ch = t.child("Channel");
    const std::string role = ch ? ch->attr("role") : "", ct = t.attr("contentType");
    if (ch) if (const XmlNode* D = ch->child("Devices"))
      for (auto& d : D->kids) { std::string n = d.attr("deviceName", d.attr("name", d.name)); if (!n.empty()) devices.insert(n); }
    const bool folder = t.child("Track") || ct == "tracks";
    if (role == "vca") { ++vcas; return; }
    if (role == "master" && !folder) {
      masterChannel = ch->attr("id");
      if (const XmlNode* v = ch->child("Volume")) masterGain = gainOf(v->num("value", 1), v->attr("unit"));
      return;
    }
    Tr r{&t, "t" + fm::edits::newId(), grp, ""};
    r.kind = folder || role == "submix" ? "group" : role == "effect" ? "return" : ct.find("notes") == std::string::npos ? "audio" : "inst";
    byTrack[t.attr("id")] = r.id;
    if (ch) byChannel[ch->attr("id")] = r.id;
    if (role == "effect" && !folder) r.grp.clear();
    (role == "effect" && !folder ? returns : order).push_back(r);
    for (auto& k : t.kids) if (k.name == "Track") walk(k, r.id);
  };
  if (const XmlNode* st = P.child("Structure")) for (auto& t : st->kids) if (t.name == "Track") walk(t, "");
  order.insert(order.end(), returns.begin(), returns.end());
  if (order.empty()) { err = "the project has no tracks"; return false; }

  struct Param { std::string pid; song::Knob::Kind kind; std::string unit; double lo = 0, hi = 1; };
  std::unordered_map<std::string, Param> params;  // the file's parameter id -> our knob
  auto panOf = [](double v, const std::string& unit, double lo, double hi) {  // -1 .. 1
    if (unit == "percent") return std::clamp(v / 50 - 1, -1.0, 1.0);
    return std::clamp((v - lo) / std::max(1e-9, hi - lo) * 2 - 1, -1.0, 1.0);
  };
  std::vector<Value> tracks;
  std::vector<std::string> ids;
  const dev::DeviceDef* keys = dev::Catalog::get().inst("keys");
  for (const Tr& r : order) {
    const XmlNode* ch = r.n->child("Channel");
    const std::string kind = r.kind;
    const bool inst = kind == "inst";
    fm::ObjBuilder b;
    b.set(K("id"), Value::str(r.id));
    b.set(K("kind"), Value::str(kind));
    b.set(K("name"), Value::str(r.n->attr("name", kind == "group" ? "Group" : kind == "return" ? "Return" : inst ? "Instrument" : "Audio")));
    b.set(K("color"), Value::str(r.n->attr("color", inst ? "#7a8bff" : "#4cc9f0").substr(0, 7)));
    if (!r.grp.empty()) b.set(K("grp"), Value::str(r.grp));
    double vol = 0.8, pan = 0;
    bool mute = false, solo = false;
    if (ch) {
      if (const XmlNode* v = ch->child("Volume")) {
        vol = std::clamp(gainOf(v->num("value", 0.8), v->attr("unit")), 0.0, 2.0);
        params[v->attr("id")] = {"t:" + r.id + ":vol", song::Knob::Vol, v->attr("unit")};
      }
      if (const XmlNode* p = ch->child("Pan")) {
        const double lo = p->num("min", 0), hi = p->num("max", 1);
        pan = panOf(p->num("value", (lo + hi) / 2), p->attr("unit"), lo, hi);
        params[p->attr("id")] = {"t:" + r.id + ":pan", song::Knob::Pan, p->attr("unit"), lo, hi};
      }
      if (const XmlNode* m = ch->child("Mute")) mute = yes(m->attr("value"));
      solo = yes(ch->attr("solo"));
      const std::string dest = ch->attr("destination");
      if (auto o = byChannel.find(dest); o != byChannel.end() && o->second != r.grp && o->second != r.id) b.set(K("out"), Value::str(o->second));
      else if (!r.grp.empty() && !dest.empty() && dest == masterChannel) b.set(K("out"), Value::str("master"));
      if (const XmlNode* L = ch->child("Sends"); L && kind != "return") {
        fm::ObjBuilder lv, pre;
        bool anyPre = false;
        for (auto& sn : L->kids) {
          auto to = byChannel.find(sn.attr("destination"));
          const XmlNode* v = sn.child("Volume");
          if (sn.name != "Send" || to == byChannel.end() || !v) continue;
          const XmlNode* en = sn.child("Enable");
          const bool on = !en || en->attr("value").empty() || yes(en->attr("value"));
          lv.set(K(to->second.c_str()), Value::num(on ? std::clamp(gainOf(v->num("value"), v->attr("unit")), 0.0, 1.0) : 0));
          params[v->attr("id")] = {"t:" + r.id + ":sd-" + to->second, song::Knob::Send, v->attr("unit")};
          if (sn.attr("type") == "pre") { pre.set(K(to->second.c_str()), Value::boolean(true)); anyPre = true; }
        }
        b.set(K("sends"), lv.build());
        if (anyPre) b.set(K("sendPre"), pre.build());
      }
    }
    b.set(K("vol"), Value::num(vol));
    b.set(K("pan"), Value::num(pan));
    b.set(K("mute"), Value::boolean(mute));
    b.set(K("solo"), Value::boolean(solo));
    b.set(K("fx"), fm::emptyArr());
    b.set(K("clips"), fm::emptyArr());
    if (inst && keys) b.set(K("inst"), dev::newInst(*keys));
    tracks.push_back(b.build());
    ids.push_back(r.id);
  }

  // ---- the arrangement
  const XmlNode* ar = P.child("Arrangement");
  std::vector<Lane> lanes;
  if (ar) lanesOf(*ar, "", 1, bps, lanes);
  std::vector<std::vector<Value>> clips(tracks.size());
  std::vector<std::vector<std::string>> shown(tracks.size());
  std::unordered_map<std::string, std::string> unpacked;  // a file in the ZIP -> where it was put
  Value pauto = fm::emptyObj();
  size_t otherAuto = 0, noFile = 0, video = 0, other = 0;
  double end = 16;

  // a clip's content, where it plays: `win` in the song, `off` content beats at its start
  std::function<void(const XmlNode&, int, const Piece&, bool, const std::string&, double, double)> content;
  content = [&](const XmlNode& c, int ti, const Piece& p, bool mute, const std::string& name, double fi, double fo) {
    end = std::max(end, p.start + p.len);
    if (const XmlNode* inner = c.child("Clips")) {  // clips inside the clip (Bitwig): each one, cut to what the outer one shows
      const double mul = inner->attr("timeUnit") == "seconds" ? bps : 1;
      std::vector<const XmlNode*> in;
      for (auto& k : inner->kids) if (k.name == "Clip") in.push_back(&k);
      for (const XmlNode* k : in)
        for (Piece q : pieces(*k, mul, k->attr("contentTimeUnit") == "seconds" ? bps : 1)) {
          const double a = std::max(q.start, p.off), b = std::min(q.start + q.len, p.off + p.len);
          if (b - a < 1e-4) continue;
          const bool only = in.size() == 1;
          content(*k, ti, {p.start + a - p.off, b - a, q.off + a - q.start}, mute || k->attr("enable") == "false", k->attr("name", name), only ? fi : 0, only ? fo : 0);
        }
      return;
    }
    if (const XmlNode* L = c.child("Lanes")) {  // notes with expressions beside them
      bool any = false;
      for (auto& k : L->kids) any = any || k.name == "Notes" || k.name == "Clips";
      if (any) { content(*L, ti, p, mute, name, fi, fo); return; }
    }
    if (const XmlNode* ns = c.child("Notes")) {
      const double mul = ns->attr("timeUnit") == "seconds" ? bps : 1;
      std::vector<song::Song::ENote> notes;
      for (auto& n : ns->kids) {
        if (n.name != "Note") continue;
        song::Song::ENote e;
        e.s = n.num("time") * mul;
        e.l = std::max(1 / 64.0, n.num("duration", 0.25) * mul);
        e.p = std::clamp((int)n.num("key", 60), 0, 127);
        e.v = std::clamp(n.num("vel", 0.8), 0.0, 1.0);
        if (e.s + e.l > p.off + 1e-6 && e.s < p.off + p.len - 1e-6) notes.push_back(e);
      }
      fm::ObjBuilder b;
      b.set(K("id"), Value::str(fm::edits::newId()));
      b.set(K("name"), Value::str(name.empty() ? "Clip" : name));
      b.set(K("start"), Value::num(p.start));
      b.set(K("len"), Value::num(p.len));
      b.set(K("off"), Value::num(p.off));
      b.set(K("notes"), song::Song::notesValue(notes));
      if (mute) b.set(K("mute"), Value::boolean(true));
      clips[ti].push_back(b.build());
      return;
    }
    const XmlNode* W = c.child("Warps");
    const XmlNode* au = W ? W->child("Audio") : c.child("Audio");
    if (!au) { if (find(c, "Video")) ++video; else ++other; return; }
    const XmlNode* f = au->child("File");
    const std::string part = f ? f->attr("path") : "";
    if (part.empty() || yes(f->attr("external"))) { ++noFile; return; }
    auto have = unpacked.find(part);
    if (have == unpacked.end()) {
      std::string data, e2;
      if (!z.get(part, (size_t)2 << 30, data, e2)) { ++noFile; return; }
      const std::string ext = fs::u8path(part).extension().string();
      const std::string tmp = (fs::u8path(tempDir) / ("daw-" + std::to_string(unpacked.size()) + (ext.empty() ? ".wav" : ext))).string();
      std::ofstream o(fs::u8path(tmp), std::ios::binary);
      o.write(data.data(), (std::streamsize)data.size());
      have = unpacked.emplace(part, tmp).first;
    }
    DawAudioClip a;
    a.track = ti;
    a.file = have->second;
    a.name = name.empty() ? fs::u8path(part).stem().string() : name;
    a.start = p.start;
    a.len = p.len;
    a.off = p.off;
    a.mute = mute;
    a.fi = fi;
    a.fo = fo;
    if (W) {
      const double tm = W->attr("timeUnit") == "seconds" ? bps : 1, cm = W->attr("contentTimeUnit") == "beats" ? 1 / bps : 1;
      for (auto& k : W->kids) if (k.name == "Warp") a.warp.push_back({k.num("contentTime") * cm, k.num("time") * tm});
      std::sort(a.warp.begin(), a.warp.end());
      // the song's own speed all the way: no stretching
      bool plain = true;
      const double og = a.start - a.off;
      for (auto& w : a.warp) plain = plain && std::fabs((map.on() ? map.line(og + w.second) - map.line(og) : w.second) - w.first * bps) < 0.002 * std::max(1.0, w.second);
      if (plain || a.warp.size() < 2) a.warp.clear();
      if (plain && map.on()) a.off = std::max(0.0, map.line(a.start) - map.line(og));  // it counts beats of the first tempo
    }
    audio.push_back(a);
  };

  auto trackIndex = [&](const std::string& fileId) {
    auto it = byTrack.find(fileId);
    if (it != byTrack.end()) for (size_t i = 0; i < ids.size(); ++i) if (ids[i] == it->second) return (int)i;
    return -1;
  };
  for (const Lane& L : lanes) {
    if (L.n->name == "Clips") {
      const int ti = trackIndex(L.track);
      if (ti < 0) continue;
      for (auto& c : L.n->kids) {
        if (c.name != "Clip") continue;
        const double cm = c.attr("contentTimeUnit") == "seconds" ? bps : 1, fm_ = c.attr("fadeTimeUnit") == "seconds" ? bps : 1;
        const auto ps = pieces(c, L.mul, cm);
        for (size_t i = 0; i < ps.size(); ++i)
          content(c, ti, ps[i], c.attr("enable") == "false", c.attr("name"), i ? 0 : std::max(0.0, c.num("fadeInTime") * fm_),
                  i + 1 < ps.size() ? 0 : std::max(0.0, c.num("fadeOutTime") * fm_));
      }
      continue;
    }
    const XmlNode* tg = L.n->child("Target");
    auto k = params.find(tg ? tg->attr("parameter") : "");
    if (k == params.end() || k->first.empty()) { if (tg && tg->attr("parameter") != tempoId) ++otherAuto; continue; }
    song::Knob knob;
    knob.kind = k->second.kind;
    const std::string unit = L.n->attr("unit", k->second.unit);
    auto real = [&](double v) { return knob.kind == song::Knob::Pan ? panOf(v, unit, k->second.lo, k->second.hi) : gainOf(v, unit); };
    std::vector<song::Pt> pts;
    auto put = [&](double b, double v, bool hold) { song::Pt q; q.b = std::max(0.0, b); q.v = knob.norm(real(v)); if (hold) q.s = "h"; pts.push_back(q); };
    const XmlNode* was = nullptr;
    for (auto& q : L.n->kids) {
      if (q.name != "RealPoint") continue;
      const double b = q.num("time") * L.mul, v = q.num("value");
      if (was && was->attr("interpolation", "linear") != "hold") {  // straight in the file's unit, so bent on a fader's scale
        const double a = was->num("time") * L.mul, va = was->num("value");
        if (b - a > 1e-6) {
          std::vector<double> at;
          auto line = [&](double t) { return va + (v - va) * (t - a) / (b - a); };
          straight([&](double t) { return knob.norm(real(line(t))); }, a, b, 0.01, at);
          at.pop_back();
          for (double t : at) put(t, line(t), false);
        }
      }
      put(b, v, q.attr("interpolation", "linear") == "hold");
      was = &q;
    }
    if (pts.empty()) continue;
    std::vector<Value> out;
    for (auto& q : pts) {
      fm::ObjBuilder o;
      o.set(K("b"), Value::num(q.b));
      o.set(K("v"), Value::num(std::round(q.v * 1e4) / 1e4));
      if (!q.s.empty()) o.set(K("s"), Value::str(q.s));
      out.push_back(o.build());
      end = std::max(end, q.b);
    }
    pauto = fm::objWith(pauto, K(k->second.pid.c_str()), fm::makeArr(std::move(out)));
    const std::string tid = song::pidTrack(k->second.pid);
    for (size_t i = 0; i < ids.size(); ++i) if (ids[i] == tid) shown[i].push_back("p:" + k->second.pid);
  }
  for (size_t i = 0; i < tracks.size(); ++i) {
    tracks[i] = fm::objWith(tracks[i], K("clips"), fm::makeArr(std::move(clips[i])));
    if (shown[i].empty()) continue;
    std::vector<Value> L;
    for (auto& k : shown[i]) L.push_back(Value::str(k));
    tracks[i] = fm::objWith(tracks[i], K("lanes"), fm::makeArr(std::move(L)));
  }
  fm::ObjBuilder S;
  S.set(K("bpm"), Value::num(bpm));
  if (sigN != 4 || sigD != 4) { S.set(K("sigN"), Value::num(sigN)); S.set(K("sigD"), Value::num(sigD)); }
  if (masterGain != 1) S.set(K("master"), Value::num(masterGain <= 0.001 ? -60 : std::clamp(20 * std::log10(masterGain), -60.0, 6.0)));
  S.set(K("tracks"), fm::makeArr(std::move(tracks)));
  if (pauto.size()) S.set(K("pauto"), pauto);
  if (ar) {
    auto unit = [&](const XmlNode& n) { return n.attr("timeUnit") == "seconds" ? bps : 1.0; };
    if (!tempo.empty()) {
      std::vector<Value> out;
      for (auto& q : tempo) {
        fm::ObjBuilder o;
        o.set(K("b"), Value::num(q.b));
        o.set(K("bpm"), Value::num(q.bpm));
        o.set(K("ramp"), Value::boolean(q.ramp));
        out.push_back(o.build());
      }
      S.set(K("tempo"), fm::makeArr(std::move(out)));
      S.set(K("tempoRamp0"), Value::boolean(ramp0));
    }
    if (const XmlNode* A = ar->child("TimeSignatureAutomation")) {
      std::vector<Value> out;
      for (auto& q : A->kids) {
        if (q.name != "TimeSignaturePoint") continue;
        const double b = q.num("time") * unit(*A);
        const int n = std::clamp((int)q.num("numerator", 4), 1, 64), d = std::clamp((int)q.num("denominator", 4), 1, 64);
        if (b <= 1e-6) { S.set(K("sigN"), Value::num(n)); S.set(K("sigD"), Value::num(d)); continue; }  // the song's first one
        fm::ObjBuilder o;
        o.set(K("b"), Value::num(b));
        o.set(K("n"), Value::num(n));
        o.set(K("d"), Value::num(d));
        out.push_back(o.build());
      }
      if (!out.empty()) S.set(K("sigs"), fm::makeArr(std::move(out)));
    }
    if (const XmlNode* A = ar->child("Markers")) {  // each one is a section up to the next
      std::vector<const XmlNode*> ms;
      for (auto& q : A->kids) if (q.name == "Marker") ms.push_back(&q);
      std::stable_sort(ms.begin(), ms.end(), [](const XmlNode* a, const XmlNode* b) { return a->num("time") < b->num("time"); });
      for (auto& a : audio) end = std::max(end, a.start + a.len);
      std::vector<Value> out;
      for (size_t i = 0; i < ms.size(); ++i) {
        const double b = ms[i]->num("time") * unit(*A), to = i + 1 < ms.size() ? ms[i + 1]->num("time") * unit(*A) : std::max(end, b + 4);
        if (to - b < 0.25) continue;
        fm::ObjBuilder o;
        o.set(K("id"), Value::str(fm::edits::newId()));
        o.set(K("name"), Value::str(ms[i]->attr("name", "Marker")));
        o.set(K("start"), Value::num(b));
        o.set(K("len"), Value::num(to - b));
        o.set(K("color"), Value::str(ms[i]->attr("color", "#4cc9f0").substr(0, 7)));
        out.push_back(o.build());
      }
      if (!out.empty()) S.set(K("sections"), fm::makeArr(std::move(out)));
    }
  }
  song = S.build();
  if (!left) return true;
  size_t launch = 0;
  if (const XmlNode* sc = P.child("Scenes")) {
    std::vector<const XmlNode*> v;
    collect(*sc, "ClipSlot", v);
    for (const XmlNode* c : v) launch += c->child("Clip") != nullptr;
  }
  if (!devices.empty()) left->push_back("Instruments and effects: " + some(devices) + ". Instrument tracks play the Keys instrument");
  if (otherAuto) left->push_back("Automation of " + count(otherAuto, "instrument or effect knob", "instrument and effect knobs"));
  if (noFile) left->push_back(count(noFile, "audio clip whose sound is", "audio clips whose sound is") + " not in the file");
  if (video) left->push_back(count(video, "video clip", "video clips"));
  if (other) left->push_back(count(other, "clip", "clips") + " of a kind this app does not have");
  if (launch) left->push_back(count(launch, "clip", "clips") + " from the clip launcher");
  if (vcas) left->push_back(count(vcas, "VCA fader", "VCA faders"));
  return true;
}

}  // namespace fn::rest
