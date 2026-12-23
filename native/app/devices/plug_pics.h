// Fortuan Native: the small pictures of plug-ins (VST3, CLAP, AU), so they are easy to tell apart in the Browser. The app
// finds them by itself (plugins/pics.h): a picture the plug-in ships, its logo, or a picture of its own window. A plug-in
// without one gets a tile with its initials in its maker's colour, so no place is ever empty.
// This half only keeps the finished small images and draws them: no files, no threads, nothing runs while nothing changes.
// UI thread.
#pragma once
#include <cstdint>
#include <functional>
#include <string>

#include "include/core/SkColor.h"
#include "include/core/SkImage.h"
#include "include/core/SkRect.h"

class SkCanvas;
namespace fn { class TextKit; }

namespace fn::dev {

struct DeviceDef;

struct PlugPic {
  enum Kind { None, Window, Logo, MakerLogo };  // Window: of its window (its own or taken here); MakerLogo: several of its maker's have it
  Kind kind = None;
  sk_sp<SkImage> small, large;  // the large one comes when something draws it large (askLargePlugPic)
  SkColor back = 0xff14161c;    // the quiet background around it
};

// fills r with the picture of plug-in d; round = the corners
void drawPlugPic(SkCanvas* c, const SkRect& r, const DeviceDef& d, float round = 6);

uint64_t plugPicVersion();                                   // goes up when pictures changed: draw kept ones again
void setPlugPic(const std::string& type, PlugPic p);         // type: DeviceDef::type; then plugPicsMoved()
void plugPicsMoved();
const PlugPic* plugPic(const std::string& type);
void clearPlugPics();
void setPlugPicText(const TextKit* text);                    // the letters of the tiles (null: tiles without letters)
extern std::function<void(const std::string& type)> askLargePlugPic;  // asked once per plug-in, from inside a paint

std::string plugInitials(const std::string& name, const std::string& maker);  // "ValhallaDelay" -> "VD", "Pro-Q 4" -> "PQ4"
std::string plugMaker(const DeviceDef& d);
SkColor makerColor(const std::string& maker);
constexpr int kPlugPicSmallW = 136, kPlugPicSmallH = 80, kPlugPicW = 256, kPlugPicH = 168;  // the boxes the images fit in, pixels

}  // namespace fn::dev
