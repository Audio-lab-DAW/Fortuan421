// Fortuan Native (task NUI stage 12, made whole 22 Dec 2026): ctl::Model over the open song. Everything a controller does is
// the app's own action: knobs turn through ArrangeScreen::turnKnob (automation, modulators, one undo step per turn), the
// selection, arm button, Mixer, clip launcher, key and undo are the ones on the screen, notes also go to Capture.
#pragma once
#include <functional>
#include <map>
#include <set>

#include "ctl/model.h"
#include "value.h"

namespace fn::ui { class ArrangeScreen; }
namespace fn::song { struct Knob; }

namespace fn::ctl {

class SongModel : public Model {
 public:
  explicit SongModel(ui::ArrangeScreen& arr);
  ~SongModel() override;

  // what only the app (AppCore) knows
  struct App {
    std::function<void(const std::string& id)> run;      // a command of the registry
    std::function<bool(const std::string& id)> on;       // its checked state
    std::function<bool()> recording;
    std::function<void(const std::string& type, const fm::Value& inst)> addInstrument;  // a new track after the selected one, in its group
    std::function<void(const std::string& text)> notify;
    std::function<int(bool* on)> fixedBars;               // files/record.cpp: recordings that end by themselves
    std::function<void(int bars, bool on)> setFixedBars;
    std::function<void(const std::string& kind, int first, int count, int device)> focus;
    std::function<double()> metroLevel;                   // the click's volume, 0..1
    std::function<void(double v)> setMetroLevel;
  } app;

  std::vector<CTrack> tracks() override;
  int selectedTrack() override;
  void selectTrack(int i) override;
  void setArm(int i, bool on) override;
  void setMute(int i, bool on) override;
  void setSolo(int i, bool on) override;
  void pressSolo(int i, bool other) override;
  void pressArm(int i, bool other) override;
  void newTrack() override;
  CParam param(const std::string& id) override;
  void setParam(const std::string& id, double norm) override;
  void gestureBegin(const std::string& id) override;
  void gestureEnd(const std::string& id) override;
  std::string paramLabel(const std::string& id) override;
  double paramDefault(const std::string& id) override;
  std::string paramText(const std::string& id, double norm) override;
  std::string songMaps() override;
  void setSongMaps(const std::string& json) override;
  std::vector<CDevice> devices(int track) override;
  void note(int track, bool on, int pitch, float vel) override;
  void pressure(int track, int pitch, float v) override;
  void bend(int track, float v) override;
  void cc(int track, int num, float v) override;
  void mpe(int track, const char* kind, int channel, int pitch, float v) override;
  void mpeTracks(const std::vector<int>& tracks) override;
  int keyRoot() override { syncKey(); return fRoot; }
  std::string scaleName() override;
  std::vector<int> scale() override;
  std::vector<std::string> scaleNames() override;
  void setKey(int root, const std::string& s) override;
  bool playing() override;
  bool recording() override { return app.recording && app.recording(); }
  void play() override;
  void stop() override;
  void runCommand(const std::string& id) override { run(id.c_str()); }
  bool commandOn(const std::string& id) override { return app.on && app.on(id.c_str()); }
  std::vector<std::pair<std::string, std::string>> returns() override;
  void record() override { run("transport.record"); }
  double beat() override;
  void setBeat(double b) override;
  double bpm() override;
  double tempoNow() override;
  BarPos barAt(double b) override;
  void setBpm(double b) override;
  bool metronome() override { return app.on && app.on("transport.metronome"); }
  void setMetronome(bool on) override { if (on != metronome()) run("transport.metronome"); }
  bool loop() override;
  void setLoop(bool on) override;
  void undo() override { run("edit.undo"); }
  void redo() override { run("edit.redo"); }
  void save() override { run("project.save"); }
  void duplicate() override { run("clip.duplicate"); }
  void deleteSel() override { run("edit.delete"); }
  void quantize(int perBeat, double amount) override;
  float levelDb(int track) override;
  float masterDb() override;
  std::vector<CDrumPad> drumPads(int track) override;
  std::vector<bool> steps(int track, int pitch, int count, double stepBeats, int* playStep, int first) override;
  double stepBeats(int track) override;
  CClip clip(int track) override;
  std::string doubleClip(int track) override;
  void turnClip(int track, ClipPart part, int steps, double stepBeats) override;
  void clipDone() override;
  std::vector<std::string> masterParams() override;
  void showMaster(bool on) override;
  std::string nextAutoMode() override;
  bool autoRecording() override;
  int fixedBars(bool* on) override { return app.fixedBars ? app.fixedBars(on) : Model::fixedBars(on); }
  void setFixedBars(int bars, bool on) override { if (app.setFixedBars) app.setFixedBars(bars, on); }
  void setStep(int track, int pitch, int step, double stepBeats, bool on, float vel) override;
  CStep step(int track, int pitch, int step, double stepBeats) override;
  void shapeStep(int track, int pitch, int step, double stepBeats, const CStep& to) override;
  bool clearPitch(int track, int pitch) override;
  std::vector<CSection> sections() override;
  double songBeats() override;
  std::vector<CNote> clipNotes(int track, double* len, double* at) override;
  int undoSteps(std::string* last) override;
  int redoSteps() override;
  int countIn(double* part) override;
  double metroLevel() override { return app.metroLevel ? app.metroLevel() : .7; }
  void setMetroLevel(double v) override { if (app.setMetroLevel) app.setMetroLevel(v); }
  bool loopRange(double* a, double* b) override;
  void setLoopRange(double a, double b) override;
  bool deleteTrack(int track) override;
  midiwin::Hub* chordMatch() override;
  bool mixerOpen() override;
  void openMixer(bool o) override;
  int scenes() override;
  Slot slot(int track, int scene) override;
  uint32_t slotColor(int track, int scene) override;
  void launch(int track, int scene) override;
  void launchScene(int scene) override;
  void stopTrack(int track) override;
  CLive live() override;
  CLiveRow liveRow(int track) override;
  void setLive(bool on) override;
  std::string livePart(int part, bool copy) override;
  void liveHold(int track) override;
  void nextSong() override { run("set.next"); }
  CList browse(int kind, int level, const std::vector<int>& path) override;
  std::vector<int> browseStart(int kind, int device, int row) override;
  void browseAdd(int kind, const std::vector<int>& path) override;
  void browsePreview(int kind, const std::vector<int>& path) override;
  void browseCancel() override;
  void focus(const std::string& kind, int first, int count, int device) override { if (app.focus) app.focus(kind, first, count, device); }

  static std::string pid(const std::string& id);  // the Push's "hd:<track>" / "hp:<track>" -> song/knobs.h ids

 private:
  void run(const char* id) { if (app.run) app.run(id); }
  void addPressure(int track, const std::string& id);
  std::map<std::string, std::map<int, float>> fPress;  // each track's pressed pads and keys (-1: the whole channel)
  std::set<std::string> fPressAsked;           // tracks that were offered a Pressure modulator in this run
  void syncKey();                              // the piano roll's key, when it has one
  std::string sceneId(int row);
  std::string idOf(int i);
  std::string workClip(int track);             // the clip Double and the clip page work on ("" none)
  std::string fTurned;                         // the clip whose start, length or repeats a knob is turning
  std::string stepClip(int track, bool make);  // the MIDI clip the step lane edits ("" none)
  bool applyPreset(const std::vector<int>& path, bool live);
  ui::ArrangeScreen& fArr;
  int fRoot = 0, fScale = 1;                   // fScale: index into pr::scales()
  // devices(): the last answer, while the song has not changed (asked several times per repaint)
  uint64_t fDevVersion = 0;
  bool fDevLive = false;
  std::string fDevTrack;
  std::vector<CDevice> fDevs;
  // Browse: the track's device value before the first preset was tried on it
  struct Try { bool on = false; std::string track; const char* key = "inst"; fm::Value was; size_t steps = 0; } fTry;
};

}  // namespace fn::ctl
