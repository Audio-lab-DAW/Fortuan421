// Fortuan Native: the small pictures of plug-ins (VST3, CLAP, AU), so they are easy to tell apart in the Browser.
// In the Browser every plug-in shows a logo (Ilja, 24 Dec 2026: "an actual logo or anything that is related to what the VST
// does", not a small picture of its window): its own logo when it has one (plugins/pics.h finds it), else a tile in its
// maker's colour with the mark of what it does (plug_marks.h), and its maker's logo beside it when there is one (shared by
// the maker's plug-ins, or found online, plugins/logo_net.h). No place is ever empty.
// The device in the song (the door to its window) shows the picture of its window when there is one.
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
enum class PlugTile { Window, Logo };  // Window: the picture of its window when there is one; Logo: never that
void drawPlugPic(SkCanvas* c, const SkRect& r, const DeviceDef& d, float round = 6, PlugTile tile = PlugTile::Window);
std::string plugKindOf(const DeviceDef& d);                  // "reverb", "synth", ...: what its tile's mark shows (plug_marks.h)

// a maker's logo, for all of the maker's plug-ins. key: PlugMaker::key (plug_marks.h); null takes it away
void setMakerLogo(const std::string& key, sk_sp<SkImage> logo);
const SkImage* makerLogo(const std::string& key);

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
