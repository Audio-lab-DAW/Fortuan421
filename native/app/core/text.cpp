// Fortuan Native (task NUI stage 3/4): see text.h.
#include "core/text.h"
#include "core/safe_text.h"

#include <cstring>

#include "core/ui/resources.h"
#include "include/core/SkData.h"
#include "include/core/SkFontStyle.h"
#include "include/core/SkTypeface.h"
#include "modules/skparagraph/include/ParagraphBuilder.h"
#include "modules/skparagraph/include/ParagraphStyle.h"
#include "modules/skparagraph/include/TextStyle.h"
#include "modules/skparagraph/include/TypefaceFontProvider.h"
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
  fUnicode = SkUnicodes::ICU::Make();
  // the embedded fonts first (same text everywhere), the system's after them for anything they lack
  auto prov = sk_make_sp<TypefaceFontProvider>();
  sk_sp<SkTypeface> inter, jbm;
  for (const char* f : {"fonts/Inter-Regular.ttf", "fonts/Inter-SemiBold.ttf", "fonts/Inter-Bold.ttf", "fonts/JetBrainsMono-Regular.ttf"}) {
    const res::Blob* b = res::find(f);
    if (!b || !fMgr) continue;
    if (auto tf = fMgr->makeFromData(SkData::MakeWithoutCopy(b->data, b->size))) {
      SkString fam;
      tf->getFamilyName(&fam);
      prov->registerTypeface(tf, fam);
      if (!inter && fam.equals("Inter")) inter = tf;
      if (fam.equals("Inter")) fInter[std::strstr(f, "SemiBold") ? 1 : std::strstr(f, "Bold") ? 2 : 0] = tf;
      if (!jbm && fam.equals("JetBrains Mono")) jbm = tf;
      fBundled = true;
    }
  }
  if (fBundled) fFonts->setAssetFontManager(prov);
  fFonts->setDefaultFontManager(fMgr);
  fFonts->enableFontFallback();
  fUi = SkFont(inter ? inter : firstOf(fMgr.get(), kSans, std::size(kSans), SkFontStyle::Normal()), 12);
  fType = SkFont(jbm ? jbm : firstOf(fMgr.get(), kMono, std::size(kMono), SkFontStyle::Normal()), 11);
  // The number font: the text typeface once more, as a typeface object of its own. Its id tells fn::utf8::draw and
  // width that a text is a number or a value, and they set its digits in cells of one width.
  sk_sp<SkTypeface> num;
  if (const res::Blob* b = fMgr ? res::find("fonts/Inter-Regular.ttf") : nullptr) num = fMgr->makeFromData(SkData::MakeWithoutCopy(b->data, b->size));
  if (!num && fUi.getTypeface()) num = fUi.getTypeface()->makeClone(SkFontArguments());
  if (num && fUi.getTypeface() && num->uniqueID() == fUi.getTypeface()->uniqueID()) num = nullptr;  // not told apart: plain text must not be set as numbers
  fMono = SkFont(num ? num : fUi.refTypeface(), 11);
  if (num) fn::utf8::numberFace().store(num->uniqueID());
  for (SkFont* f : {&fUi, &fMono, &fType}) {
    f->setSubpixel(true);
    f->setEdging(SkFont::Edging::kAntiAlias);
    f->setHinting(SkFontHinting::kSlight);
  }
}

SkFont TextKit::inter(int weight, float size) const {
  int i = weight >= 650 ? 2 : weight >= 550 ? 1 : 0;
  sk_sp<SkTypeface> tf = fInter[i] ? fInter[i] : fInter[0];
  if (!tf && fMgr) tf = firstOf(fMgr.get(), kSans, std::size(kSans), SkFontStyle((SkFontStyle::Weight)weight, SkFontStyle::kNormal_Width, SkFontStyle::kUpright_Slant));
  SkFont f = tf ? SkFont(tf, size) : SkFont(fUi.refTypeface(), size);
  f.setSubpixel(true);
  f.setEdging(SkFont::Edging::kAntiAlias);
  f.setHinting(SkFontHinting::kNone);
  return f;
}

std::unique_ptr<Paragraph> TextKit::paragraph(const std::string& utf8, float size, SkColor color, float width,
                                              bool bold) const {
  fn::TextStyle st;
  st.size = size;
  st.color = color;
  st.weight = bold ? 700 : 400;
  return layout(utf8, st, width);
}

std::unique_ptr<Paragraph> TextKit::layout(const std::string& utf8, const fn::TextStyle& st, float width) const {
  if (!fn::utf8::valid(utf8)) { ++fn::utf8::broken(); return layout(fn::utf8::fix(utf8), st, width); }
  skia::textlayout::TextStyle ts;
  ts.setColor(st.color);
  ts.setFontSize(st.size);
  std::vector<SkString> fams;
  if (st.typewriter)
    for (const char* n : kMono) fams.emplace_back(n);
  else
    for (const char* n : kSans) fams.emplace_back(n);
  ts.setFontFamilies(fams);
  ts.setFontStyle(SkFontStyle((SkFontStyle::Weight)st.weight, SkFontStyle::kNormal_Width, SkFontStyle::kUpright_Slant));
  if ((st.tabular || st.mono) && !st.typewriter) ts.addFontFeature(SkString("tnum"), 1);  // a number always has digits of equal width
  ParagraphStyle ps;
  ps.setTextStyle(ts);
  ps.setTextAlign(st.align == 1 ? TextAlign::kCenter : st.align == 2 ? TextAlign::kRight : TextAlign::kLeft);
  if (st.maxLines > 0) {
    ps.setMaxLines(st.maxLines);
    ps.setEllipsis(SkString("…"));
  }
  auto b = ParagraphBuilder::make(ps, fFonts, fUnicode);
  b->addText(utf8.c_str(), utf8.size());
  auto p = b->Build();
  p->layout(width);
  return p;
}

}  // namespace fn
