// Fortuan Native (task NUI stage 3): the platform's system font manager (Core Text, DirectWrite, fontconfig).
#pragma once
#include "include/core/SkFontMgr.h"

namespace fn {
sk_sp<SkFontMgr> makeSystemFontMgr();
}
