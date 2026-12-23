// Fortuan Native: the icon macOS has for an Audio Unit (pics.h). It comes from the unit's bundle or its maker's app; none of
// the unit's code runs. A unit without an icon gets macOS's plain one, which many makers' units then share (pics.cpp drops it).
#import <AppKit/AppKit.h>
#import <AudioToolbox/AudioToolbox.h>

#include <cstdlib>

#include "plugins/pics.h"

namespace fn::plug {
std::string audioUnitIcon(const std::string& path) {
  if (path.size() != 27 || path.compare(0, 3, "au:") != 0) return "";
  @autoreleasepool {
    auto code = [&](size_t at) { return (OSType)std::strtoul(path.substr(at, 8).c_str(), nullptr, 16); };
    AudioComponentDescription d = {};
    d.componentType = code(3);
    d.componentSubType = code(11);
    d.componentManufacturer = code(19);
    AudioComponent c = AudioComponentFindNext(nullptr, &d);
    if (!c) return "";
    NSImage* im = nil;
    if (@available(macOS 11.0, *)) im = AudioComponentCopyIcon(c);
    if (!im) return "";
    NSBitmapImageRep* rep = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr pixelsWide:256 pixelsHigh:256 bitsPerSample:8 samplesPerPixel:4
                                                                     hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
    if (!rep) return "";
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithBitmapImageRep:rep];
    [im drawInRect:NSMakeRect(0, 0, 256, 256) fromRect:NSZeroRect operation:NSCompositingOperationCopy fraction:1];
    [NSGraphicsContext restoreGraphicsState];
    NSData* png = [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    return png ? std::string((const char*)png.bytes, png.length) : std::string();
  }
}
}  // namespace fn::plug
