// Fortuan Native (task NGP, worker spectral): spectral edits of an audio clip (the page's task CDR, stage 'spectral',
// order 55). Edits stay shapes in c.cd.sp.edits: {id, on, op: att | erase | heal, db, k: box | harm | brush | lasso | sel,
// t0, t1 (beats of the clip's audio), f0, f1 (Hz), f, n, w (harmonics: fundamental Hz, count, half-width in semitones),
// parts [shape...] for k = sel: several shapes as one, in order; one with sub = true is taken away from those before it,
// pts [[beat, Hz]...], rt (brush radius, beats), rf (brush radius, octaves)}. sp.eab = true: hear the clip without them.
// sp.n = the FFT size (1024 | 2048 | 4096 | 8192, default 2048). Pure functions on float channels.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "frame/json.h"
#include "spectral/dsp.h"

namespace fn::spectral {

struct Edit {
  std::string id;
  bool on = true;
  std::string op = "att";  // att (Delete = turn down by db) | erase (take out) | heal (fill from the level before/after)
  double db = 24;
  std::string k = "box";   // box (time range x frequency band; a time-only or band-only selection is a box) | harm | brush | lasso
  double t0 = 0, t1 = 0;   // beats of the clip's audio
  double f0 = 20, f1 = 20000;
  double f = 100, w = 0.5;
  int n = 8;
  std::vector<std::pair<double, double>> pts;  // [beat, Hz]
  double rt = 0.05, rf = 0.15;
  bool sub = false;          // as a part of a sel: takes away
  std::vector<Edit> parts;   // k = sel
  // bounding box (beats, Hz) for drawing and hit tests
  void bounds(double& b0, double& b1, double& h0, double& h1, double sr) const;
};

// the shapes of a selection, and a selection of shapes (one shape stays itself)
std::vector<Edit> partsOf(const Edit& e);
Edit joined(std::vector<Edit> parts);
void moveShape(Edit& e, double beats, double ratio);                    // in time, and in frequency by a factor
bool insideShape(const Edit& e, double beat, double hz, double tol);    // tol: beats of slack

Edit parseEdit(const frame::Json& j);
frame::Json editJson(const Edit& e);
std::vector<Edit> parseEdits(const frame::Json& sp, bool soundingOnly = true);  // soundingOnly: on, and not sp.eab
int fftSizeOf(const frame::Json& sp);

// the mask of an edit over bins 0..n/2 at sample s (1 = fully inside; soft edges of 1.5 bins)
void maskRow(const Edit& e, double spb, double s, int n, double sr, std::vector<float>& row);
std::pair<double, double> sampleSpan(const Edit& e, double spb, double sr);  // first / last sample the shape touches

// spb = samples per beat of the clip's audio (sr * 60 / bpm without warp)
void applyEdits(Chans& ch, double sr, double spb, const std::vector<Edit>& ed, int n = 2048);
// Extract: only what the selection holds, as a new buffer as long as the clip (trim = false) or trimmed to the selection's
// time span (trim = true, *start = its first sample). Delete (erase) + Extract = the clip again.
Chans extract(const Chans& ch, double sr, double spb, const Edit& sel, int n = 2048, bool trim = false, int64_t* start = nullptr);
// Hear the selection: the selection only, trimmed, with 5 ms fades (for the preview player)
Chans renderSelection(const Chans& ch, double sr, double spb, const Edit& sel, int n = 2048);

// The pipeline stage (clipfx registerStage order 55): buffer in/out, sample rate, the clip's c.cd.sp, samples per beat.
void spectralStage(Chans& ch, double sr, const frame::Json& sp, double spb);

}  // namespace fn::spectral
