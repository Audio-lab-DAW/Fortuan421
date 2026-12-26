// Fortuan Native (task VMN, Ilja 22 Dec 2026: menus you can read by their pictures). One table of small line pictures for
// menu entries, found by what the entry says ("Delete track" = the bin), so every menu of the app gets them without a line
// of code at the place that opens it. An entry that brings its own picture (MenuItem::icon) keeps it.
// Each picture belongs to a family, which gives it a quiet colour: what removes is red, what adds is green, time is amber,
// sound is the accent, view is violet, the rest is plain.
#pragma once
#include <string>

#include "core/ui/theme.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"

namespace fn::ui {

enum class Family : uint8_t { Plain, Danger, Add, Time, Sound, View, File };

struct Glyph {
  const SkPath* path = nullptr;  // 16 x 16, stroked; nullptr = no picture for this entry
  Family family = Family::Plain;
  bool solid = false;            // filled instead of stroked: another company's logo, whose shape is not ours to draw again
  const SkPath* body = nullptr;   // the tabs' pictures ("tab.*"): a closed shape filled `bodyFill` strong under the lines
  const SkPath* parts = nullptr;  // and solid pieces
  float bodyFill = 0;
  explicit operator bool() const { return path != nullptr; }
};

Glyph menuGlyph(const std::string& label);          // by the entry's words; cached per label
Glyph glyphNamed(const std::string& name);          // by its name in the table ("bin", "plus", "eye")
SkColor familyColor(const Theme& t, Family f);      // the quiet colour of a family in this theme
// centre and size in points (16 = as drawn)
void drawGlyph(SkCanvas* c, const Glyph& g, SkPoint centre, SkColor col, float size = 16);

}  // namespace fn::ui
