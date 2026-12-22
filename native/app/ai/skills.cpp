// Fortuan Native (task NUI stage 15): the assistant's built-in skills (the page's AIS registry entries, rebuilt once):
//   song      read the song, set track level/pan/mute/solo, tempo
//   mix       measure the mix (only when asked), gain staging, clashes, mono loss, high-pass hints
//   music     drums by genre, bass that follows the chords, chords, melodies (the Generate engine)
//   devices   list devices, add one to a track
//   commands  anything the app can do: the command registry is the assistant's tool list too
//   teach     teaching mode (explains each step and why)
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

#include "ai/ai.h"
#include "devices/catalog.h"
#include "frame/commands.h"
#include "frame/frame.h"
#include "song/song.h"

namespace fn::ai {

namespace {
std::string lower(std::string s) {
  for (auto& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
bool has(const std::string& text, std::initializer_list<const char*> words) {
  const std::string t = lower(text);
  for (const char* w : words) if (t.find(w) != std::string::npos) return true;
  return false;
}
Json schema(std::initializer_list<std::tuple<const char*, const char*, const char*>> props, std::initializer_list<const char*> req = {}) {
  Json s = Json::object(), p = Json::object(), r = Json::array();
  for (auto& [name, type, desc] : props) {
    Json x = Json::object();
    x.set("type", type).set("description", desc);
    p.set(name, x);
  }
  for (const char* q : req) r.push(q);
  s.set("type", "object").set("properties", p);
  if (!r.a.empty()) s.set("required", r);
  return s;
}
std::string f1(double v) { char b[32]; std::snprintf(b, sizeof b, "%.1f", v); return b; }
int findTrack(song::Song* s, const Json& in) {
  if (!s) return -1;
  if (const Json* t = in.find("track")) {
    if (t->type == Json::Num) return (int)t->n >= 0 && (int)t->n < (int)s->tracks.size() ? (int)t->n : -1;
    const std::string want = lower(t->str());
    for (size_t i = 0; i < s->tracks.size(); ++i) if (lower(s->tracks[i].name) == want || s->tracks[i].id == t->str()) return (int)i;
    for (size_t i = 0; i < s->tracks.size(); ++i) if (lower(s->tracks[i].name).find(want) != std::string::npos) return (int)i;
  }
  return -1;
}
MusicKey keyFrom(const std::string& k0, const MusicKey& def) {
  std::string k = lower(k0);
  while (!k.empty() && k[0] == ' ') k.erase(k.begin());
  if (k.empty() || k[0] < 'a' || k[0] > 'g') return def;
  static const int base[7] = {9, 11, 0, 2, 4, 5, 7};  // a b c d e f g
  MusicKey out = def;
  out.root = base[k[0] - 'a'];
  size_t i = 1;
  if (i < k.size() && k[i] == '#') { out.root = (out.root + 1) % 12; ++i; }
  else if (i < k.size() && k[i] == 'b') { out.root = (out.root + 11) % 12; ++i; }
  const std::string rest = k.substr(i);
  if (rest.find("maj") != std::string::npos) out.minor = false;
  else if (rest.find("min") != std::string::npos || rest.find('m') != std::string::npos) out.minor = true;
  return out;
}
}  // namespace


void addBuiltInSkills(Skills& sk, SongBridge& b, frame::Registry& cmds, AiServices& ai) {
  SongBridge* B = &b;
  // ---- song
  {
    Skill s;
    s.id = "song";
    s.title = "The song";
    ToolDef get{"get_song", "The open song: tempo, length, sections and every track (index, name, kind, volume dB, pan, mute, solo, clips).",
                schema({}), [B](const Json&) {
                  song::Song* so = B->song ? B->song() : nullptr;
                  if (!so || so->empty()) return std::string("No song is open.");
                  Json j = Json::object(), tr = Json::array(), se = Json::array();
                  j.set("name", so->name).set("bpm", so->bpm).set("lengthBeats", so->endBeat);
                  for (auto& x : so->sections) { Json q = Json::object(); q.set("name", x.name).set("start", x.start).set("len", x.len); se.push(q); }
                  for (size_t i = 0; i < so->tracks.size(); ++i) {
                    auto& t = so->tracks[i];
                    Json q = Json::object();
                    q.set("index", (int)i).set("name", t.name).set("kind", t.kind).set("volumeDb", std::round(20 * std::log10(std::max(1e-6, t.vol)) * 10) / 10);
                    q.set("pan", t.pan).set("mute", t.mute).set("solo", t.solo).set("clips", (int)t.clips.size());
                    if (!t.grp.empty()) q.set("group", t.grp);
                    tr.push(q);
                  }
                  j.set("sections", se).set("tracks", tr);
                  return j.dump();
                }};
    ToolDef set{"set_track", "Change one track: volume_db (fader, -60..+2), pan (-1 left .. 1 right), mute, solo. Track by name or index.",
                schema({{"track", "string", "track name (or index)"}, {"volume_db", "number", "fader level in dB"}, {"pan", "number", "-1..1"},
                        {"mute", "boolean", ""}, {"solo", "boolean", ""}},
                       {"track"}),
                [B](const Json& in) {
                  song::Song* so = B->song ? B->song() : nullptr;
                  const int t = findTrack(so, in);
                  if (t < 0) return std::string("No such track.");
                  std::string did;
                  auto& tr = so->tracks[t];
                  const std::string name = tr.name;
                  for (const char* k : {"mute", "solo"})
                    if (const Json* v = in.find(k))
                      if (v->boolean() != (std::string(k) == "mute" ? tr.mute : tr.solo) && B->toggle) {
                        B->toggle(t, k);
                        did += std::string(k) + (v->boolean() ? " on; " : " off; ");
                      }
                  if (const Json* v = in.find("volume_db")) {
                    const double lin = std::clamp(std::pow(10, v->num() / 20), 0.0, 1.25);
                    did += B->setNum && B->setNum(t, "vol", lin) ? "fader " + f1(v->num()) + " dB; " : "the fader can't be set from here yet; ";
                  }
                  if (const Json* v = in.find("pan"))
                    did += B->setNum && B->setNum(t, "pan", std::clamp(v->num(), -1.0, 1.0)) ? "pan " + f1(v->num()) + "; " : "pan can't be set from here yet; ";
                  return name + ": " + (did.empty() ? "nothing to change" : did);
                }};
    ToolDef tempo{"set_tempo", "Set the song tempo in BPM (20..999).", schema({{"bpm", "number", "tempo"}}, {"bpm"}), [B](const Json& in) {
                    const double v = std::clamp(in.getNum("bpm", 120), 20.0, 999.0);
                    if (!B->setBpm) return std::string("No song is open.");
                    B->setBpm(v);
                    return "Tempo " + f1(v) + " BPM.";
                  }};
    s.tools = {get, set, tempo};
    sk.add(std::move(s));
  }
  // ---- mix (only when asked)
  {
    Skill s;
    s.id = "mix";
    s.title = "Mix checks";
    s.chips = {"Check my mix", "Gain staging", "What clashes?", "Mono check"};
    AiServices* A = &ai;
    auto ask = [A](const std::string& kind) { return A->mixAnswer ? A->mixAnswer(kind) : std::string("No song is open: open one and ask again."); };
    s.local = [ask](const std::string& t) -> std::string {
      if (has(t, {"check my mix", "mix check", "analyse the mix", "analyze the mix"})) return ask("");
      if (has(t, {"gain staging"})) return ask("hot");
      if (has(t, {"what clashes", "clashes"})) return ask("clash");
      if (has(t, {"mono check", "in mono"})) return ask("mono");
      return {};
    };
    ToolDef an{"analyse_mix", "What the Mix check finds: every track (instruments too) measured after its effects, as one list, the most important "
                              "first: headroom, clipping, tracks too hot, clashes in the low end, mono loss, rumble, kick and bass tuning. Each with its "
                              "place in the song and the fix. Only when asked.",
               schema({{"focus", "string", "'' for all, or headroom | clipped | hot | clash | mono | highpass | tune | balance | quiet"}}), [ask](const Json& in) { return ask(in.get("focus")); }};
    s.tools = {an};
    sk.add(std::move(s));
  }
  // ---- music (the Generate engine)
  {
    Skill s;
    s.id = "music";
    s.title = "Write music";
    s.chips = {"Write a house beat", "Chords in A minor"};
    AiServices* A = &ai;
    auto write = [A, B](const std::vector<GNote>& n, const std::string& name) {
      A->generated = n;
      const std::string w = B->writeNotes ? B->writeNotes(n, name) : "";
      return std::to_string(n.size()) + " notes (" + name + "). " + w;
    };
    auto songKey = [B]() {
      MusicKey k;
      song::Song* so = B->song ? B->song() : nullptr;
      if (so) {
        std::vector<GNote> all;
        for (auto& t : so->tracks) for (auto& c : t.clips) for (auto& n : c.notes) all.push_back({n.s, n.l, n.p, n.v});
        if (all.size() >= 8) k = matchKey(all);
      }
      return k;
    };
    s.local = [write, songKey](const std::string& t) -> std::string {
      const std::string l = lower(t);
      if (l.find("beat") != std::string::npos && l.find("write") != std::string::npos) {
        for (auto& g : genres()) if (l.find(lower(g.name)) != std::string::npos) return "Wrote a " + g.name + " beat: " + write(genKit(g, 4, 1), g.name + " beat");
        return "Wrote a House beat: " + write(genKit(genres()[0], 4, 1), "House beat");
      }
      if (l.rfind("chords in ", 0) == 0) {
        MusicKey k = keyFrom(t.substr(10), songKey());
        auto prog = progression(genres()[0], k, 4);
        std::string names;
        for (auto& c : prog) names += chordName(c) + " ";
        return "Chords in " + k.name() + ": " + names + "— " + write(genChords(prog), "Chords");
      }
      return {};
    };
    ToolDef drums{"write_drums", "Write a drum pattern (General MIDI pads: kick 36, snare 38, hats 42/46, perc 37) for a genre.",
                  schema({{"genre", "string", "House, Techno, Eurotechno, Trap, Phonk, Drum & bass, Afrobeats, Lo-fi hip-hop, Pop, Psytrance, Hardcore / hardstyle"},
                          {"bars", "number", "1..16"}, {"seed", "number", "variation"}}),
                  [write](const Json& in) {
                    const Genre* g = genre(in.get("genre", "House"));
                    if (!g) g = &genres()[0];
                    return write(genKit(*g, (int)std::clamp(in.getNum("bars", 4), 1.0, 16.0), (uint32_t)in.getNum("seed", 1)), g->name + " beat");
                  }};
    ToolDef chords{"write_chords", "Write a chord progression (one chord per bar, voice-led) in a key, from a genre's progression.",
                   schema({{"key", "string", "e.g. 'A minor', 'F# major' ('' = the song's key)"}, {"genre", "string", ""}, {"bars", "number", ""}}),
                   [write, songKey](const Json& in) {
                     const Genre* g = genre(in.get("genre", "Pop"));
                     if (!g) g = &genres()[0];
                     MusicKey k = keyFrom(in.get("key"), songKey());
                     auto prog = progression(*g, k, (int)std::clamp(in.getNum("bars", 4), 1.0, 32.0));
                     std::string names;
                     for (auto& c : prog) names += chordName(c) + " ";
                     return k.name() + ": " + names + "— " + write(genChords(prog), "Chords");
                   }};
    ToolDef mel{"write_melody", "Write a melody: role lead | pluck | arp | bassl | hook, form AABA | ABAB | AAAA, over the genre's chords.",
                schema({{"key", "string", ""}, {"role", "string", ""}, {"form", "string", ""}, {"genre", "string", ""}, {"bars", "number", ""},
                        {"density", "number", "% 10..100"}, {"seed", "number", ""}}),
                [write, songKey](const Json& in) {
                  MelOpts o;
                  o.key = keyFrom(in.get("key"), songKey());
                  o.role = in.get("role", "lead");
                  o.form = in.get("form", "AABA");
                  o.bars = (int)std::clamp(in.getNum("bars", 4), 1.0, 32.0);
                  o.density = (int)std::clamp(in.getNum("density", 55), 10.0, 100.0);
                  o.seed = (uint32_t)in.getNum("seed", 1);
                  const Genre* g = genre(in.get("genre", "Pop"));
                  o.chords = progression(g ? *g : genres()[0], o.key, o.bars);
                  return write(genMelody(o), "Melody");
                }};
    s.tools = {drums, chords, mel};
    sk.add(std::move(s));
  }
  // ---- devices
  {
    Skill s;
    s.id = "devices";
    s.title = "Devices";
    ToolDef list{"list_devices", "Built-in effects and instruments matching a word (type, name, group, what it does).",
                 schema({{"query", "string", "word to match; '' = all"}, {"instruments", "boolean", ""}}), [](const Json& in) {
                   const auto& cat = dev::Catalog::get();
                   const std::string q = lower(in.get("query"));
                   const bool inst = in.find("instruments") && in.find("instruments")->boolean();
                   std::string out;
                   int n = 0;
                   for (auto& d : inst ? cat.instruments() : cat.effects())
                     if (d.offered && (q.empty() || lower(d.name + " " + d.group + " " + d.desc + " " + d.type).find(q) != std::string::npos)) {
                       if (++n > 40) break;
                       out += d.type + " | " + d.name + " | " + d.group + " | " + d.desc.substr(0, 90) + "\n";
                     }
                   return out.empty() ? "Nothing matches." : out;
                 }};
    ToolDef add{"add_device", "Add a built-in effect (or instrument) to a track by its type id (see list_devices).",
                schema({{"track", "string", "track name or index"}, {"type", "string", "device type id"}}, {"track", "type"}), [B](const Json& in) {
                  song::Song* so = B->song ? B->song() : nullptr;
                  const int t = findTrack(so, in);
                  const std::string type = in.get("type");
                  const auto& cat = dev::Catalog::get();
                  if (!cat.fx(type) && !cat.inst(type)) return "Unknown device type " + type + ".";
                  if (const auto* fx = cat.fx(type); fx && !fx->offered) return fx->name + " does not work as an effect yet.";
                  if (t < 0) return std::string("No such track.");
                  if (!B->addDevice || !B->addDevice(t, type)) return std::string("Adding devices from the assistant comes with the track device chain.");
                  return "Added " + type + " to " + so->tracks[t].name + ".";
                }};
    s.tools = {list, add};
    sk.add(std::move(s));
  }
  // ---- commands: the registry is a skill
  {
    Skill s;
    s.id = "commands";
    s.title = "App commands";
    frame::Registry* R = &cmds;
    ToolDef find{"list_commands", "Search the app's commands (menus, palette): returns id and title.", schema({{"query", "string", ""}}),
                 [R](const Json& in) {
                   std::string out;
                   for (auto& m : R->search(in.get("query"), 30)) out += m.cmd->id + " | " + m.cmd->title + "\n";
                   return out.empty() ? "No command matches." : out;
                 }};
    ToolDef run{"run_command", "Run one app command by id (see list_commands).", schema({{"id", "string", ""}}, {"id"}), [R](const Json& in) {
                  const std::string id = in.get("id");
                  if (id == "help.assistant") return std::string("The assistant is already open.");
                  return R->run(id) ? "Ran " + id + "." : "Could not run " + id + " (unknown or not possible now).";
                }};
    s.tools = {find, run};
    sk.add(std::move(s));
  }
  // ---- teaching mode
  {
    Skill s;
    s.id = "teach";
    s.title = "Teach me";
    s.chips = {"Teach me"};
    AiServices* A = &ai;
    s.local = [A](const std::string& t) -> std::string {
      if (lower(t) != "teach me") return {};
      const bool on = !A->frame.prefs.flag("assistant.teach");
      A->frame.prefs.set("assistant.teach", Json(on));
      return on ? "Teaching mode on: I explain each step, why it helps and what to listen for." : "Teaching mode off.";
    };
    s.sys = [A]() -> std::string {
      return A->frame.prefs.flag("assistant.teach")
                 ? "Teaching mode: explain each step you take, why it helps, and what to listen for, in a few sentences."
                 : "";
    };
    sk.add(std::move(s));
  }
}

}  // namespace fn::ai
