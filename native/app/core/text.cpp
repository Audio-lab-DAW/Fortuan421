// Fortuan Native (task NUI stage 3): see text.h.
#include "core/text.h"

#include "include/core/SkFontStyle.h"
#include "include/core/SkTypeface.h"
#include "modules/skparagraph/include/ParagraphBuilder.h"
#include "modules/skparagraph/include/ParagraphStyle.h"
#include "modules/skparagraph/include/TextStyle.h"
#include "modules/skunicode/include/SkUnicode_icu.h"

namespace fn {
using namespace skia::textlayout;

static const char* kSans[] = {"Inter", "SF Pro Text", ".AppleSystemUIFont", "Helvetica Neue", "Segoe UI", "Noto Sans",
                              "DejaVu Sans", "Arial", "sans-serif"};
static const char* kMono[] = {"JetBrains Mono", "SF Mono", "Menlo", "Consolas", "DejaVu Sans Mono", "Noto Sans Mono", "monospace"};

static sk_sp<SkTypeface> firstOf(SkFontMgr* mgr, const char* const* names, size_t n, SkFontStyle style) {
  for (size_t i = 0; i < n; ++i) {
    if (auto tf = mgr->matchFamilyStyle(names[i], style)) return tf;
  }
  if (auto tf = mgr->legacyMakeTypeface(nullptr, style)) return tf;
  return nullptr;  // SkFont falls back to the empty typeface: labels vanish but nothing crashes
}

TextKit::TextKit(sk_sp<SkFontMgr> mgr) : fMgr(std::move(mgr)) {
  fFonts = sk_make_sp<FontCollection>();
  fFonts->setDefaultFontManager(fMgr);
  fFonts->enableFontFallback();
  fUi = SkFont(firstOf(fMgr.get(), kSans, std::size(kSans), SkFontStyle::Normal()), 12);
  fMono = SkFont(firstOf(fMgr.get(), kMono, std::size(kMono), SkFontStyle::Normal()), 11);
  for (SkFont* f : {&fUi, &fMono}) {
    f->setSubpixel(true);
    f->setEdging(SkFont::Edging::kAntiAlias);
    f->setHinting(SkFontHinting::kSlight);
  }
}

std::unique_ptr<Paragraph> TextKit::paragraph(const std::string& utf8, float size, SkColor color, float width,
                                              bool bold) const {
  TextStyle ts;
  ts.setColor(color);
  ts.setFontSize(size);
  std::vector<SkString> fams;
  for (const char* n : kSans) fams.emplace_back(n);
  ts.setFontFamilies(fams);
  if (bold) ts.setFontStyle(SkFontStyle::Bold());
  ParagraphStyle ps;
  ps.setTextStyle(ts);
  auto b = ParagraphBuilder::make(ps, fFonts, SkUnicodes::ICU::Make());
  b->addText(utf8.c_str(), utf8.size());
  auto p = b->Build();
  p->layout(width);
  return p;
}

}  // namespace fn
