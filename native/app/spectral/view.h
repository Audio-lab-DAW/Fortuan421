// Fortuan Native (task NGP, worker spectral): the Spectrum view of an audio clip: a spectrogram with zoom, selection
// tools (time, frequency, box, harmonics, brush), Delete / Extract / Heal / Hear, the list of edits (kept as shapes) and
// the repair panel with the five devices. It talks to the song through SpectralModel (song_model.cpp adapts song::Song).
// Commands: audio.spectral (open for the selected audio clip), audio.spectralDelete / Extract / Heal.
#pragma once
#include <functional>
#include <memory>
#include <string>

#include "core/ui/widgets.h"
#include "frame/commands.h"
#include "frame/json.h"
#include "spectral/edits.h"
#include "spectral/repair.h"

namespace fn::ui { class ArrangeScreen; }

namespace fn::spectral {

class SpectralModel {
 public:
  virtual ~SpectralModel() = default;
  virtual std::string selectedAudioClip() const = 0;  // "" = no audio clip selected
  virtual std::string clipName(const std::string& id) const { return id; }
  // the clip's whole audio buffer (time 0 = the buffer's start, as the edits' beats), its rate, samples per beat
  virtual bool clipAudio(const std::string& id, Chans& out, double& sr, double& spb) = 0;
  virtual frame::Json sp(const std::string& id) const = 0;  // c.cd.sp ({} when none)
  virtual void setSp(const std::string& id, const frame::Json& sp, const std::string& label) = 0;  // one undo step
  // Extract: the selection as a new buffer, for a new audio track below the clip's track
  virtual void extracted(const std::string& id, const Chans& buf, double sr, int64_t startSample) = 0;
  virtual void preview(const Chans& buf, double sr) = 0;  // Hear the selection
};

class SpectralEditor;  // the open window (one at a time)

SpectralEditor* openSpectral(ui::Window& w, SpectralModel& m, const std::string& clipId);
SpectralEditor* currentEditor();
// the spectrogram alone, inside `parent` (the clip editor in place lays it over the clip); its bar calls the actions below.
// onState: the tool or the selection changed. Takes the place of an open window.
SpectralEditor* embedSpectral(ui::View* parent, SpectralModel& m, const std::string& clipId, std::function<void()> onState);
void editorSync(SpectralEditor* e);       // the clip changed elsewhere (undo): read it again
ui::View* editorView(SpectralEditor* e);
std::string editorTool(SpectralEditor* e);
double& editorDepth(SpectralEditor* e);
SpectralModel* installedModel();          // the model install() made
// task NGP7 (ni.harmonicRuler): note names (every C, and A) along the frequency axis, on the right
bool& noteRuler();

// editor actions (also what the commands and tests call)
bool editorHasSelection(SpectralEditor* e);
void editorSelect(SpectralEditor* e, const Edit& sel);   // set the selection (tests, the assistant later)
bool editorApply(SpectralEditor* e, const std::string& op);  // "att" (Delete), "erase", "heal": adds an edit
bool editorExtract(SpectralEditor* e);
bool editorHear(SpectralEditor* e);
void editorSetTool(SpectralEditor* e, const std::string& tool);  // time | freq | box | harm | brush | lasso
void editorZoom(SpectralEditor* e, double b0, double b1);        // visible beats
double editorLastMs(SpectralEditor* e);                          // the last render (repair + edits + picture), ms
ui::View* editorCanvas(SpectralEditor* e);                       // the spectrogram (pointer tests)
void editorFlush(SpectralEditor* e);                             // apply a pending re-render now (tests)
frame::Json editorSp(SpectralEditor* e);

void registerCommands(frame::Registry& r, ui::Window& w, std::function<SpectralModel*()> model);
// App wiring: one call from AppCore (the model over the arrangement's song)
void install(frame::Registry& r, ui::Window& w, ui::ArrangeScreen* arr);

}  // namespace fn::spectral
