// Fortuan Native (task NUI stage 3): text for the skeleton. One font collection per app (Skia paragraph + HarfBuzz + ICU)
// and one plain UI font for short labels (drawn through Skia's glyph cache, no shaping per frame).
// Stage 4 replaces the system font with the page's bundled fonts.
#pragma once
#include <memory>
#include <string>

#include "include/core/SkFont.h"
#include "include/core/SkFontMgr.h"
#include "modules/skparagraph/include/FontCollection.h"
#include "modules/skparagraph/include/Paragraph.h"

namespace fn {

class TextKit {
 public:
  explicit TextKit(sk_sp<SkFontMgr> mgr);
  const SkFont& ui() const { return fUi; }     // 12 pt label font
  const SkFont& mono() const { return fMono; }  // 11 pt numbers (HUD)
  // A laid-out paragraph (multi-line, any script, emoji fallback by the font manager).
  std::unique_ptr<skia::textlayout::Paragraph> paragraph(const std::string& utf8, float size, SkColor color, float width,
                                                         bool bold = false) const;

 private:
  sk_sp<SkFontMgr> fMgr;
  sk_sp<skia::textlayout::FontCollection> fFonts;
  SkFont fUi, fMono;
};

}  // namespace fn
