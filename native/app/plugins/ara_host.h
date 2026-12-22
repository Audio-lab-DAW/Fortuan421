// Fortuan Native: ARA plug-ins (Melodyne, VocAlign, SpectraLayers...) and the song (task ARA, docs/ara-plan.md).
// 421Thalamus keeps one ARA document per plug-in for the whole song (engine/plug/ara_link.h). What the user edits in the
// plug-in lives in that document; here it finds its way into the song file and back:
//   - the song keeps the documents as view value "ara" = {docs: [{factory, id, name, data (base64)}]}: no undo steps (the
//     plug-in has an undo of its own), written with every save, autosave and version;
//   - a song that goes to the engine for the first time (opened, another tab) sends its documents first; the song that
//     was playing before gets what was edited in it;
//   - the plug-in says when its content changed: read a moment later (the owner's clock), and right before a file is made.
// Nothing runs for a song without an ARA plug-in.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "plugins/plugins.h"

namespace fn::song { class Song; }

namespace fn::plug {

class AraHost {
 public:
  explicit AraHost(PluginHost& h);
  ~AraHost();
  // `s` is about to be loaded into the engine and is not the song it plays (null: no song). alive: is this song still open?
  void open(song::Song* s);
  std::function<bool(const song::Song*)> alive;
  // an ARA plug-in works in the open song (it reported, or the song came with saved edits)
  bool live() const { return fLive || (fCur && (!alive || alive(fCur)) && has(*fCur)); }
  // an audio track of the song carries a plug-in the scan knows as ARA
  bool has(const song::Song& s) const;
  // asks the engine for the documents and puts them into the open song when they differ; done(changed)
  void read(std::function<void(bool)> done = {});
  // the same, waited for (a file is about to be written). False = the engine took too long: the song keeps what it had.
  bool settle(double seconds = 3);
  // the clips (their ids) selected on the track of the ARA plug-in `key`: its editor shows them
  void select(const std::string& key, const std::vector<std::string>& clips);
  // the notes the plug-in found in a clip: done(ok, pending, notes [[start s, length s, pitch, volume, Hz]...] as JSON, error)
  void notes(const std::string& key, const std::string& clip, std::function<void(bool, bool, const Json&, std::string)> done);

  std::function<void()> onChanged;                       // the plug-in's content changed: read() in a moment
  std::function<void(song::Song&)> onStored;             // a song got newer edits (it has something to save now)
  std::function<void(const std::string& what, double a, double b)> onTransport;  // play, stop, locate (a = seconds), cycle (a, b = seconds), cycleOn (a = 0/1)
  std::function<void(const std::string& src, double v)> onProgress;              // analysis of a sound file: 0..1, 2 = done

  int reads = 0, loads = 0;  // for the checks

 private:
  PluginHost& fH;
  song::Song* fCur = nullptr;
  bool fLive = false;
  int fAsking = 0;
  void event(const Json& e);
  bool store(song::Song& s, const Json& answer);
};

// the song's ARA documents as the engine's 'ara load' takes them (a JSON array, "[]" when none)
std::string araDocsText(const song::Song& s);

}  // namespace fn::plug
