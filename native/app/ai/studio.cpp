// Fortuan Native: what the assistant's production skills share (studio.h).
#include "ai/studio.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

#include "ai/ai.h"
#include "ai/rx.h"
#include "frame/frame.h"
#include "song/song.h"

namespace fn::ai {

std::string lowerText(std::string s) {
  for (auto& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
std::string trimText(const std::string& s) {
  const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
  return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
std::string fmtNum(double v, int digits) {
  char b[40];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  std::string s = b;
  if (s.find('.') != std::string::npos) {
    while (s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
  }
  return s == "-0" ? "0" : s;
}
std::string fmtDb(double v) {
  char b[40];
  std::snprintf(b, sizeof b, "%+.1f", v);
  return std::string(b) == "-0.0" || std::string(b) == "+0.0" ? "0.0" : b;
}
std::string fmtHz(double hz) { return hz >= 1000 ? fmtNum(std::round(hz / 100) / 10) + " kHz" : fmtNum(std::round(hz), 0) + " Hz"; }
std::string joinText(const std::vector<std::string>& v, const char* sep) {
  std::string o;
  for (auto& x : v) o += (o.empty() ? "" : sep) + x;
  return o;
}

bool isQuestion(const std::string& text) {
  const std::string s = trimText(lowerText(text));
  if (rx(s, "^(can|could|would|will) you\\b|^(how|what) about\\b|^please\\b")) return false;
  return rx(s, "^(what|whats|what's|why|how|when|where|which|who|explain|define|tell me (about|why|how|what)|describe)\\b") ||
         rx(s, "^(is|are|was|were|does|do|did|should|shall|can|could|would|must|may)\\s+(i|we|it|my|the|this|that|these|those|there|a|an|one)\\b") ||
         rx(s, "\\?\\s*$");
}

std::string roleOf(const Value& t) {
  const std::string kind = textOf(t.get("kind"));
  if (kind == "return" || kind == "group") return kind;
  static const std::pair<const char*, const char*> names[] = {
      {"\\bkick|\\bbd\\b|bass ?drum", "kick"}, {"\\bsnare|\\bclap|\\brim", "snare"}, {"\\bhat|\\bhh\\b|hihat|cymbal|\\bride|shaker|tamb", "hats"},
      {"\\bperc|conga|bongo|tom\\b|cowbell", "perc"}, {"\\bdrum|\\bbeat|\\bkit\\b|break", "drums"}, {"\\b808|\\bsub\\b", "sub"},
      {"\\bbass|reese|growl|wobble", "bass"}, {"\\bvox|vocal|voice|sing|acapella", "vocal"}, {"\\blead|melod|hook|topline", "lead"},
      {"\\bpluck|\\barp", "pluck"}, {"\\bpad|string|choir|atmo|drone", "pad"}, {"\\bchord|\\bstab|organ", "chords"},
      {"\\bkeys|piano|rhodes|\\bep\\b|\\bkey\\b", "keys"}, {"\\bfx\\b|riser|sweep|impact|noise|sfx", "fx"}};
  const std::string n = lowerText(textOf(t.get("name")));
  for (auto& [p, r] : names) if (rx(n, p)) return r;
  static const std::pair<const char*, const char*> insts[] = {
      {"drums", "drums"}, {"vxkit", "drums"}, {"quasar", "drums"}, {"kick", "kick"}, {"zsnare", "snare"}, {"zclap", "snare"}, {"zhat", "hats"},
      {"ztom", "perc"}, {"perc", "perc"}, {"sub", "sub"}, {"sbass", "sub"}, {"bass", "bass"}, {"reese", "bass"}, {"acid", "bass"}, {"growl", "bass"},
      {"psyb", "bass"}, {"acen", "bass"}, {"pad", "pad"}, {"strings", "pad"}, {"pluck", "pluck"}, {"keys", "keys"}, {"pno", "keys"}, {"saw", "lead"},
      {"square", "lead"}, {"sfx", "fx"}, {"vxsyn", "vocal"}};
  const std::string preset = textOf(t.get("inst").get("preset"));
  for (auto& [p, r] : insts) if (preset == p) return r;
  return kind == "audio" ? "audio" : "synth";
}
bool isDrumRole(const std::string& r) { return r == "kick" || r == "snare" || r == "hats" || r == "perc" || r == "drums"; }
bool isKit(const Value& t) { return textOf(t.get("inst").get("preset")) == "drums"; }

int padOf(const Value& t, const std::string& part) {
  struct P { const char* part; int gm; std::vector<const char*> types; };
  static const std::vector<P> all = {
      {"k", 36, {"kick", "kd"}}, {"s", 38, {"snare"}}, {"c", 39, {"clap", "snare"}}, {"r", 37, {"rim", "snare"}}, {"h", 42, {"chat"}}, {"o", 46, {"ohat", "chat"}},
      {"sh", 48, {"shaker", "perc"}}, {"cg", 47, {"perc", "conga", "tom"}}, {"cb", 50, {"cowbell", "perc"}}, {"rd", 51, {"ride", "chat"}},
      {"cr", 49, {"crash", "ride"}}, {"t1", 45, {"tom"}}, {"t2", 43, {"tom"}}, {"t3", 41, {"tom"}}};
  const P* q = &all[0];
  for (auto& x : all) if (part == x.part) q = &x;
  const Value pads = t.get("inst").get("pads");  // a kit without its own pads plays the standard ones
  if (!isKit(t) || !pads.isArr() || !pads.size()) return q->gm;
  auto type = [&](size_t i) { return textOf(pads.at(i).get("type")); };
  if (part[0] == 't') {
    std::vector<int> toms;
    for (size_t i = 0; i < pads.size(); ++i) if (type(i) == "tom") toms.push_back((int)i);
    if (!toms.empty()) return 36 + toms[part == "t1" ? toms.size() - 1 : part == "t2" ? toms.size() / 2 : 0];
  }
  for (const char* ty : q->types)
    for (size_t i = 0; i < pads.size(); ++i) if (type(i) == ty && !pads.at(i).get("mute").boolean()) return 36 + (int)i;
  return q->gm;
}

// ---------------------------------------------------------------------------------------------------- the song
song::Song* Studio::song() const {
  song::Song* s = ai.bridge.song ? ai.bridge.song() : nullptr;
  return s && !s->empty() ? s : nullptr;
}
bool Studio::playing() const { return ai.bridge.playing && ai.bridge.playing(); }
double Studio::bpm() const { song::Song* s = song(); return s ? std::max(40.0, s->bpm) : 120; }
int Studio::selectedTrack() const {
  song::Song* s = song();
  const int t = s && ai.bridge.selectedTrack ? ai.bridge.selectedTrack() : -1;
  return s && t < (int)s->tracks.size() ? t : -1;
}
void Studio::commit(const Value& v, const std::string& label) {
  song::Song* s = song();
  if (!s) return;
  s->restore(v, label);
  if (ai.bridge.edited) ai.bridge.edited();
}

std::vector<std::string> Studio::find(const Edit& e, const std::string& words, const std::string& notId) const {
  const std::string w = trimText(lowerText(words));
  std::vector<std::string> out;
  if (w.empty()) return out;
  const int n = (int)e.tracks.size();
  for (int pass = 0; pass < 2 && out.empty(); ++pass)  // the very name, then a name inside the words or the words inside a name
    for (int i = 0; i < n; ++i) {
      const std::string nm = trimText(lowerText(e.name(i)));
      if (e.id(i) == notId || nm.size() < 2 || (pass && e.kind(i) == "group")) continue;
      if (pass ? w.find(nm) != std::string::npos || nm.find(w) != std::string::npos : nm == w) out.push_back(e.id(i));
    }
  if (!out.empty()) return out;
  if (rx(w, "^(the )?(whole |rest of the )?(music|everything( else)?|rest|others?|instruments|all( tracks)?)$")) {  // all but drums and voice
    for (int i = 0; i < n; ++i) {
      const std::string x = roleOf(e.tracks[(size_t)i]);
      if (e.id(i) != notId && e.kind(i) != "group" && e.kind(i) != "return" && x != "vocal" && !isDrumRole(x) && listOf(e.tracks[(size_t)i].get("clips")).size()) out.push_back(e.id(i));
    }
    return out;
  }
  static const std::pair<const char*, const char*> roles[] = {
      {"\\bkick|bass ?drum|\\bbd\\b", "kick"}, {"\\bsnare|\\bclap", "snare"}, {"\\bhats?\\b|hi.?hats?", "hats"}, {"\\bdrums?|\\bbeat\\b|\\bkit\\b|\\bpercussion", "drums"},
      {"\\b808|\\bsub\\b", "sub"}, {"\\bbass(line)?\\b", "bass"}, {"\\bvocals?|\\bvox|\\bvoice", "vocal"}, {"\\blead\\b|\\bmelody", "lead"},
      {"\\bpads?\\b|\\bstrings", "pad"}, {"\\bchords?|\\bstabs?", "chords"}, {"\\bkeys|\\bpiano", "keys"}, {"\\bplucks?|\\barps?\\b", "pluck"},
      {"\\breverb|\\bhall|\\broom|\\bspace", "reverb"}, {"\\bdelays?|\\becho", "delay"}};
  for (auto& [p, role] : roles) {
    if (!rx(w, p)) continue;
    const std::string r = role;
    for (int i = 0; i < n; ++i) {
      if (e.id(i) == notId || e.kind(i) == "group") continue;
      const std::string x = roleOf(e.tracks[(size_t)i]);
      if (r == "reverb" || r == "delay") {
        if (x != "return") continue;
        for (auto& f : listOf(e.tracks[(size_t)i].get("fx")))
          if (rx(textOf(f.get("type")), r == "reverb" ? "hall|reverb|conv|room" : "delay|echo|etape")) { out.push_back(e.id(i)); break; }
      } else if (x == r || (r == "drums" && isDrumRole(x)) || (r == "bass" && x == "sub")) out.push_back(e.id(i));
    }
    if (!out.empty()) return out;
  }
  return out;
}

std::string Studio::trigger(const Edit& e, const std::string& words) const {
  auto role = [&](const std::string& id) { return roleOf(e.tracks[(size_t)e.track(id)]); };
  const std::vector<std::string> l = find(e, words.empty() ? "kick" : words);
  for (auto& id : l) if (role(id) == "kick") return id;
  if (!l.empty()) return l[0];
  if (words.empty() || rx(lowerText(words), "kick"))
    for (int i = 0; i < (int)e.tracks.size(); ++i) if (roleOf(e.tracks[(size_t)i]) == "drums") return e.id(i);
  return "";
}

std::string Studio::trackArg(const Edit& e, const Json& v) const {
  if (v.type == Json::Num) return v.n >= 0 && v.n < (double)e.tracks.size() ? e.id((int)v.n) : "";
  if (e.track(v.str()) >= 0) return v.str();
  const auto l = find(e, v.str());
  return l.empty() ? "" : l[0];
}
std::vector<std::string> Studio::trackArgs(const Json& in, const char* k) const {
  std::vector<std::string> out;
  song::Song* s = song();
  const Json* j = in.find(k);
  if (!s || !j) return out;
  const Edit e(s->value());
  auto add = [&](const Json& x) {
    const std::string id = trackArg(e, x);
    if (!id.empty() && !std::count(out.begin(), out.end(), id)) out.push_back(id);
  };
  if (j->type == Json::Arr) for (auto& x : j->a) add(x);
  else add(*j);
  return out;
}

// ---------------------------------------------------------------------------------------------------- versions to compare
namespace {
std::string letter(int i) { return std::string(1, (char)('A' + i)); }
}  // namespace

std::string Studio::make(VariantSet s, const std::string& extra) {
  fSet = std::move(s);
  fSet.cur = 0;
  commit(fSet.v[0].song, fSet.title);
  fStamp = song()->value();
  std::string out = fSet.title + ": ";
  for (size_t i = 0; i < fSet.v.size(); ++i)
    out += (i ? ", " : "") + (fSet.v.size() > 1 ? letter((int)i) + " " : "") + fSet.v[i].name + (fSet.v[i].note.empty() ? "" : " (" + fSet.v[i].note + ")");
  out += fSet.v.size() > 1 ? ". A is on: say “hear B” or “off” to compare, “keep B” to choose, or use the buttons below." : ". It is on.";
  return out + (extra.empty() ? "" : " " + extra) + why();
}

VariantSet* Studio::set() {
  if (fSet.v.empty()) return nullptr;
  song::Song* s = song();
  if (s) {
    const auto& steps = s->history().undoSteps();
    for (size_t i = steps.size(); i-- > 0;) if (steps[i].after.sameNode(fStamp)) return &fSet;
  }
  fSet = {};  // another song, or the step was undone: the versions belong to a song that is not there any more
  return nullptr;
}
void Studio::restamp() {
  if (!song()) return;
  if (!fSet.v.empty()) fStamp = song()->value();
  // steps became one: what was done in them is held by the new step
  if (fixes) for (auto& it : fixes->items) if (!it.stamp.isNull() && !isDone(it)) it.stamp = song()->value();
}
bool Studio::isDone(const FixItem& it) const {
  song::Song* s = song();
  if (!s || it.stamp.isNull()) return false;
  if (s->value().sameNode(it.stamp)) return true;
  for (auto& step : s->history().undoSteps()) if (step.after.sameNode(it.stamp)) return true;
  return false;
}

std::string Studio::pick(int i) {
  VariantSet* s = set();
  if (!s) return "There are no versions to compare right now.";
  if (i >= (int)s->v.size()) return "This set has " + std::to_string(s->v.size()) + " version" + (s->v.size() == 1 ? "." : "s.");
  i = std::max(-1, i);
  if (i != s->cur) {
    const Value &was = s->cur < 0 ? s->off : s->v[(size_t)s->cur].song, &want = i < 0 ? s->off : s->v[(size_t)i].song;
    commit(mergeChange(was, want, song()->value()), i < 0 ? s->title + ": off" : s->title + ": " + letter(i));
    fStamp = song()->value();
    s->cur = i;
  }
  return i < 0 ? s->title + ": off, the song as it was." : s->title + ": " + letter(i) + " " + s->v[(size_t)i].name + " is on.";
}
std::string Studio::keep(int i) {
  VariantSet* s = set();
  if (!s) return "There are no versions to keep right now.";
  if (i < 0) i = s->cur;
  if (i < 0 || i >= (int)s->v.size()) return "Say which one to keep, for example “keep A”.";
  pick(i);
  const std::string out = "Kept " + letter(i) + " " + fSet.v[(size_t)i].name + ".";
  fSet = {};
  return out;
}
std::string Studio::drop() {
  VariantSet* s = set();
  if (!s) return "There are no versions to remove right now.";
  const std::string t = s->title;
  pick(-1);
  fSet = {};
  return t + ": removed.";
}

std::string Studio::compareRule(const std::string& text) {
  const std::string s = rxErase(trimText(lowerText(text)), "^please\\s+|[.!]+$");
  if (!set()) return "";
  RxGroups m;
  if (rx(s, "^(?:compare:?|switch(?: back)? to|try|use|hear|listen to|play|go to|turn on)\\s+(?:variant |version |option )?([a-d])$", m) ||
      rx(s, "^(?:variant |version |option )?([a-d])$", m))
    return pick(m[1][0] - 'a');
  if (rx(s, "^(?:keep|take|go with|i(?:'ll| will)? take)\\s+(?:variant |version |option )?([a-d])$", m)) return keep(m[1][0] - 'a');
  if (rx(s, "^keep (it|this( one)?|that( one)?|the current one)$")) return keep(-1);
  if (rx(s, "^(?:compare |hear |play |all )?(?:it )?(?:off|dry|without)$|^none$")) return pick(-1);
  if (rx(s, "^(?:remove|delete|undo|discard|clear)\\s+(?:the |all )*(?:compare|variants?|versions?|transitions?|variations?|sidechain|glue)$")) return drop();
  return "";
}

// ---------------------------------------------------------------------------------------------------- teaching
bool Studio::teaching() const { return ai.frame.prefs.flag("assistant.teach"); }
void Studio::did(const std::string& what, const std::string& w) { fWhy.push_back({what, w}); }
std::string Studio::why() {
  if (fWhy.empty()) return "";
  lastWhy = fWhy;
  fWhy.clear();
  if (!teaching()) return "";
  std::string out;
  for (size_t i = 0; i < lastWhy.size(); ++i) {
    bool seen = lastWhy[i].second.empty();
    for (size_t j = 0; j < i; ++j) seen = seen || lastWhy[j].second == lastWhy[i].second;
    if (!seen) out += " " + lastWhy[i].second;
  }
  return out.empty() ? "" : " Why:" + out;
}

// ---------------------------------------------------------------------------------------------------- tool input
Json toolSchema(std::initializer_list<std::tuple<const char*, const char*, const char*>> props, std::initializer_list<const char*> req) {
  Json s = Json::object(), p = Json::object(), r = Json::array();
  for (auto& [name, type, desc] : props) {
    const std::string ty = type;
    Json x = Json::object();
    if (ty == "strings" || ty == "numbers") {
      Json item = Json::object();
      item.set("type", ty == "strings" ? "string" : "number");
      x.set("type", "array").set("items", item);
    } else x.set("type", ty);
    p.set(name, x.set("description", desc));
  }
  for (const char* q : req) r.push(q);
  s.set("type", "object").set("properties", p);
  if (!r.a.empty()) s.set("required", r);
  return s;
}
bool argOn(const Json& in, const char* k, bool def) { const Json* j = in.find(k); return j ? j->boolean(def) : def; }

}  // namespace fn::ai
