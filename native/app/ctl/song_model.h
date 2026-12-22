// Fortuan Native (task NUI stage 12): ctl::Model over the open song (stage 6's ArrangeScreen: song + engine). Notes go to
// the engine's live queue; transport, tempo, mute / solo and meters are the arrangement's. What the song layer does not
// own yet (selection, arm, the key, volume / pan changes until the Mixer stage) is kept here, so the Push works today.
#pragma once
#include <map>
#include <set>

#include "ctl/model.h"

namespace fn::ui { class ArrangeScreen; }

namespace fn::ctl {

class SongModel : public Model {
 public:
  explicit SongModel(ui::ArrangeScreen& arr) : fArr(arr) {}
  std::vector<CTrack> tracks() override;
  void liveTracks(std::vector<std::string>& ids);  // task SPB: the tracks the controllers play: armed and selected
  int selectedTrack() override;
  void selectTrack(int i) override { fSel = i; fPicked = true; }
  void setArm(int i, bool on) override;
  void setMute(int i, bool on) override;
  void setSolo(int i, bool on) override;
  CParam param(const std::string& id) override;
  void setParam(const std::string& id, double norm) override { fVals[id] = norm; }
  std::vector<CDevice> devices(int track) override;
  void note(int track, bool on, int pitch, float vel) override;
  void pressure(int track, int pitch, float v) override;
  void bend(int track, float v) override;
  void cc(int track, int num, float v) override;
  int keyRoot() override { return fRoot; }
  std::string scaleName() override { return fScale; }
  std::vector<int> scale() override;
  std::vector<std::string> scaleNames() override;
  void setKey(int root, const std::string& s) override { fRoot = root; fScale = s; }
  bool playing() override;
  void play() override;
  void stop() override;
  double beat() override;
  void setBeat(double b) override;
  double bpm() override;
  void setBpm(double b) override;
  float levelDb(int track) override;
  float masterDb() override;
  std::vector<CDrumPad> drumPads(int track) override;
  std::vector<bool> steps(int track, int pitch, int count, double stepBeats, int* playStep) override;
  void setStep(int track, int pitch, int step, double stepBeats, bool on, float vel) override;
  midiwin::Hub* chordMatch() override;
  bool mixerOpen() override { return fMixer; }
  void openMixer(bool o) override { fMixer = o; }

 private:
  std::string idOf(int i);
  std::string stepClip(int track, bool make);  // the MIDI clip the step lane edits ("" none)
  ui::ArrangeScreen& fArr;
  int fSel = 0, fRoot = 0;
  bool fPicked = false;  // a controller chose a track (until then its selection is only the default)
  std::string fScale = "major";
  std::set<std::string> fArmed;
  std::map<std::string, double> fVals;
  bool fMixer = false;
};

}  // namespace fn::ctl
