// Fortuan Native: the note editor's calm colours (Ilja's picks of 24 Dec 2026: GD3, GR3 + GR4, NT2, KC1, CT1). Everything
// comes from the clip's colour: a note is carried by its filled body, its hairline is a little lighter and never near white.
#pragma once
#include "core/ui/theme.h"
#include "include/core/SkColor.h"

namespace fn::song { struct Track; struct Clip; }

namespace fn::ui {

// Settings > Look > Note editor (look.noteContrast): 0 Soft (the standard), 1 Medium, 2 Strong
extern int noteContrast;
SkColor solidBody(const Theme& th);  // the note window's body where it is not glass: under the notes and the boxes

struct CalmNotes {
  SkColor body0, body1;   // a note's fill at velocity 0 and 1
  SkColor edge, flag;     // its hairline; the flags of the lane under the notes
  SkColor picked;         // a selected note
  SkColor text, onPicked; // what is written on them
};
// ground: what the notes stand on, opaque. Every clip colour gets the same contrast against it
CalmNotes calmNotes(SkColor clip, SkColor ground, bool inClip, bool light);

struct CalmGrid {         // how strong each kind of line is, 0..1 of white (black on a light ground)
  float band, row, fine, beat, bar;
};
CalmGrid calmGrid(bool inClip);

SkColor calmGround(SkColor clip, bool light);  // the window's ground, opaque
struct CalmKeys { SkColor ground, name, c, root, white, black, lamp; };
CalmKeys calmKeys(const Theme& th, bool inClip);
SkColor calmAmber(bool light);                 // the chord names

// the colour an open clip's face ends up as (the arrangement paints it in see-through layers)
SkColor clipGround(const Theme& th, const song::Track& t, const song::Clip& k);

}  // namespace fn::ui
