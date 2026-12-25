#include <Carbon/Carbon.h>
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/hid/IOHIDKeys.h>

#include <algorithm>

#include "platform/input_devices.h"

namespace fn::platform {
namespace {
std::string textOf(CFTypeRef v) {
  if (!v || CFGetTypeID(v) != CFStringGetTypeID()) return {};
  char b[256];
  return CFStringGetCString((CFStringRef)v, b, sizeof b, kCFStringEncodingUTF8) ? b : "";
}
int numberOf(CFTypeRef v) {
  int n = 0;
  if (v && CFGetTypeID(v) == CFNumberGetTypeID()) CFNumberGetValue((CFNumberRef)v, kCFNumberIntType, &n);
  return n;
}
}  // namespace

std::vector<MouseDevice> connectedMice() {
  std::vector<MouseDevice> out;
  CFMutableDictionaryRef want = IOServiceMatching(kIOHIDDeviceKey);
  if (!want) return out;
  const int page = kHIDPage_GenericDesktop, usage = kHIDUsage_GD_Mouse;
  CFNumberRef p = CFNumberCreate(nullptr, kCFNumberIntType, &page), u = CFNumberCreate(nullptr, kCFNumberIntType, &usage);
  CFDictionarySetValue(want, CFSTR(kIOHIDDeviceUsagePageKey), p);
  CFDictionarySetValue(want, CFSTR(kIOHIDDeviceUsageKey), u);
  CFRelease(p);
  CFRelease(u);
  io_iterator_t it = 0;
  if (IOServiceGetMatchingServices(MACH_PORT_NULL, want, &it) != KERN_SUCCESS) return out;  // takes the dictionary
  while (io_object_t s = IOIteratorNext(it)) {
    auto prop = [&](CFStringRef k) { return IORegistryEntryCreateCFProperty(s, k, nullptr, 0); };
    CFTypeRef v = prop(CFSTR(kIOHIDVendorIDKey)), d = prop(CFSTR(kIOHIDProductIDKey)), n = prop(CFSTR(kIOHIDProductKey));
    MouseDevice m{(uint16_t)numberOf(v), (uint16_t)numberOf(d), textOf(n)};
    for (CFTypeRef r : {v, d, n}) if (r) CFRelease(r);
    IOObjectRelease(s);
    if (std::find(out.begin(), out.end(), m) == out.end()) out.push_back(m);
  }
  IOObjectRelease(it);
  return out;
}

KeyboardInfo connectedKeyboard() {
  KeyboardInfo k;
  const UInt8 type = LMGetKbdType();
  const auto shape = KBGetLayoutType(type);
  k.shape = shape == kKeyboardISO ? KeyboardInfo::Iso : shape == kKeyboardJIS ? KeyboardInfo::Jis : KeyboardInfo::Ansi;
  TISInputSourceRef in = TISCopyCurrentKeyboardLayoutInputSource();
  if (!in) return k;
  k.name = textOf((CFTypeRef)TISGetInputSourceProperty(in, kTISPropertyLocalizedName));
  if (auto data = (CFDataRef)TISGetInputSourceProperty(in, kTISPropertyUnicodeKeyLayoutData)) {
    const bool iso = k.shape == KeyboardInfo::Iso;
    // the places of KeyboardInfo::label; on a European keyboard the keys left of 1 and left of Z have changed codes
    const uint8_t code[49] = {0, uint8_t(iso ? 10 : 50), 18, 19, 20, 21, 23, 22, 26, 28, 25, 29, 27, 24, 12, 13, 14, 15, 17, 16, 32, 34, 31, 35, 33, 30,
                              0, 1, 2, 3, 5, 4, 38, 40, 37, 41, 39, 6, 7, 8, 9, 11, 45, 46, 43, 47, 44, 42, uint8_t(iso ? 50 : 10)};
    for (int i = 1; i < 49; ++i) {
      UInt32 dead = 0;
      UniChar b[4];
      UniCharCount n = 0;
      if (UCKeyTranslate((const UCKeyboardLayout*)CFDataGetBytePtr(data), code[i], kUCKeyActionDisplay, 0, type, kUCKeyTranslateNoDeadKeysMask, &dead, 4, &n, b) != noErr || !n || b[0] < 32) continue;
      if (CFStringRef s = CFStringCreateWithCharacters(nullptr, b, (CFIndex)n)) {
        k.label[i] = textOf(s);
        CFRelease(s);
      }
    }
  }
  CFRelease(in);
  return k;
}
}  // namespace fn::platform
