// Fortuan Native: Canvas's sheet as the app paints on it (inst_pics8.cpp). The sheet itself, its text and the brush are the engine's
// (native/engine/core/canvas_pic.h), so the picture is always what sounds.
#pragma once
#include <string>

#include "devices/catalog.h"

namespace fn::dev {
// a photo (PNG or JPEG bytes) as the text of a sheet: light is loud, a drawing on white paper is turned round by itself, warm colours
// stand left and cool ones right. "" = no picture we can read
std::string canvasPhoto(const std::string& bytes);
bool canvasPhotoFile(const std::string& path);  // by its name: a picture we can read
}  // namespace fn::dev
