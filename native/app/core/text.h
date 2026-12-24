// Fortuan Native (task NUI stage 3/4): text. One font collection per app (Skia paragraph + HarfBuzz + ICU). Stage 4: the
// page's fonts are compiled into the program (Inter 400/600/700 for the UI, JetBrains Mono for tables and code), so every
// platform lays text out the same; system fonts stay as fallback for scripts and emoji the bundled fonts lack.
// Numbers (Ilja, 24 Dec 2026, his pick NU1: "the font will be more of a normal font ... That will change on all of them"):
// values and read-outs are set in the text typeface, Inter, with digits of equal width. `TextStyle::mono` and
// `TextKit::mono()` mean "a number or a value" and give that; the callers did not change. The typewriter face is left
// for text set in columns with spaces and for code (`typewriter`).
#pragma once
#include <memory>
#include <string>

#include "include/core/SkFont.h"
#include "include/core/SkFontMgr.h"
#include "modules/skparagraph/include/FontCollection.h"
#include "modules/skparagraph/include/Paragraph.h"
#include "modules/skunicode/include/SkUnicode.h"

namespace fn {

struct TextStyle {
  float size = 12;
  SkColor color = SK_ColorWHITE;
  int weight = 400;         // 400, 600 (the page's --fw6), 700
  bool mono = false;        // a value or a number: the text typeface with digits of equal width
  bool typewriter = false;  // JetBrains Mono: a table made with spaces in one text, or code
  int align = 0;            // 0 left, 1 centre, 2 right
  int maxLines = 0;         // 0 = no limit; with a limit the last line ends in an ellipsis
  bool tabular = true;      // equal-width digits (LOOK.digits 'tabular')
};

class TextKit {
 public:
  explicit TextKit(sk_sp<SkFontMgr> mgr);
  const SkFont& ui() const { return fUi; }      // 12 pt label font (Inter)
  // 11 pt numbers: Inter under an id of its own, so that fn::utf8::draw and width give its digits one width
  // (core/safe_text.h, "the number font"); draw and measure it with those two
  const SkFont& mono() const { return fMono; }
  const SkFont& typewriter() const { return fType; }  // 11 pt JetBrains Mono (the HUD, tables made with spaces)
  // task SPN: the bundled Inter at a weight (400, 600, 700; others round to the nearest) and size, for text drawn glyph by glyph
  SkFont inter(int weight, float size) const;
  bool bundled() const { return fBundled; }     // the embedded fonts loaded
  std::unique_ptr<skia::textlayout::Paragraph> paragraph(const std::string& utf8, float size, SkColor color, float width,
                                                         bool bold = false) const;
  std::unique_ptr<skia::textlayout::Paragraph> layout(const std::string& utf8, const TextStyle& st, float width) const;

 private:
  sk_sp<SkFontMgr> fMgr;
  sk_sp<skia::textlayout::FontCollection> fFonts;
  sk_sp<SkUnicode> fUnicode;  // one ICU instance for every paragraph
  SkFont fUi, fMono, fType;
  sk_sp<SkTypeface> fInter[3];  // 400, 600, 700 (task SPN)
  bool fBundled = false;
};

}  // namespace fn
