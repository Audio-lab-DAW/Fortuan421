// Fortuan Native (task NUI stage 3): see fontmgr.h.
#include "platform/fontmgr.h"

#if defined(__EMSCRIPTEN__)
#include <filesystem>
#include <vector>

#include "include/core/SkData.h"
#include "include/ports/SkFontMgr_data.h"
#elif defined(__APPLE__)
#include "include/ports/SkFontMgr_mac_ct.h"
#elif defined(_WIN32)
#include "include/ports/SkTypeface_win.h"
#else
#include "include/ports/SkFontMgr_fontconfig.h"
#include "include/ports/SkFontScanner_FreeType.h"
#endif

namespace fn {
static std::string gFontDir = "/fonts";
void setFontDir(const std::string& dir) { gFontDir = dir; }

sk_sp<SkFontMgr> makeSystemFontMgr() {
#if defined(__EMSCRIPTEN__)
  std::vector<sk_sp<SkData>> fonts;
  std::error_code ec;
  for (const auto& e : std::filesystem::directory_iterator(gFontDir, ec)) {
    const std::string p = e.path().string();
    if (p.size() > 4 && (p.ends_with(".ttf") || p.ends_with(".otf")))
      if (auto d = SkData::MakeFromFileName(p.c_str())) fonts.push_back(std::move(d));
  }
  return SkFontMgr_New_Custom_Data(SkSpan(fonts));
#elif defined(__APPLE__)
  return SkFontMgr_New_CoreText(nullptr);
#elif defined(_WIN32)
  return SkFontMgr_New_DirectWrite();
#else
  return SkFontMgr_New_FontConfig(nullptr, SkFontScanner_Make_FreeType());
#endif
}
}  // namespace fn
