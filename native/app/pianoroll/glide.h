// Fortuan Native: notes that glide up or down (Ilja's picks of 23 Dec 2026: G2 join two notes, G3 points on the note, G4 draw
// it). A glide is the note's own path, n.nex.ps = [[t, semitones, 1?], ...]: t 0..1 along the note, straight between its points,
// or eased (a soft S) into a point that has the third value. 421Thalamus plays every point (scene_load.h reads the same shape).
// Pure functions; drawing and gestures: canvas_glide.cpp.
#pragma once
#include <vector>

#include "pianoroll/note_ops.h"

namespace fn::pr {

struct GlidePt { double t = 0, v = 0; bool soft = false; };
using Glide = std::vector<GlidePt>;

constexpr double kGlideMost = 48;               // semitones either way, what the engine bends

bool hasGlide(const Note& n);
Glide glideOf(const Note& n);                   // empty = none
double glideAt(const Glide& g, double t);       // semitones from the note's pitch
void setGlide(Note& n, Glide g);                // sorted and tidied; a drawn path is no ready-made shape any more
void glideSpan(const Note& n, int& lo, int& hi);  // widens lo..hi by the pitches the note reaches
// the pad slide: how high on its pad the finger stands along the note, 0..1 (song/pad_slide.h); empty = in the middle
Glide padOf(const Note& n);
double padAt(const Glide& g, double t);
void setPad(Note& n, Glide g);
double glidePeak(const Glide& g);               // the value furthest from the note's pitch
// the note gets another place and length; its points stay where they are in time (what is past the ends goes)
void reframe(Note& n, double s, double l);
// a note cut in two at `at` (clip beats): both keep their part of the path, the right one starts at the pitch it had reached
Note splitNote(Note& n, double at);
// one note that slides from a to b and arrives at b's start; `slide` beats long. False: b does not start after a, or has a's pitch
bool joinNotes(Note& a, const Note& b, double slide, bool soft = true);
bool canJoin(const Note& a, const Note& b);
// b, of the same pitch, goes on in a: both paths stay (Glue)
void glueNotes(Note& a, const Note& b);
void turnGlide(Note& n);                        // up becomes down
void backGlide(Note& n);                        // the end comes first, the pressure too
// drawn from outside into the note: from v at beat b0 to where the note is at b1; b0 before the note: it starts there
void scoop(Note& n, double b0, double v, double b1, bool soft = true);
// drawn out of the note: from where it is at b0 to v at b1, and it stays there; b1 past its end: it gets longer
void fall(Note& n, double b0, double v, double b1, bool soft = true);

}  // namespace fn::pr
