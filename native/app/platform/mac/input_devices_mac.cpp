#include <Carbon/Carbon.h>
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/hid/IOHIDKeys.h>
#include <IOKit/hid/IOHIDManager.h>

#include <algorithm>

#include "platform/input_devices.h"
#include "platform/logi_receiver.h"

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

std::vector<MouseDevice> connected(int usage) {
  std::vector<MouseDevice> out;
  CFMutableDictionaryRef want = IOServiceMatching(kIOHIDDeviceKey);
  if (!want) return out;
  const int page = kHIDPage_GenericDesktop;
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

struct Talk {
  HidQuestion q{};
  HidAnswer a;
};
void cameIn(void* t, IOReturn, void*, IOHIDReportType, uint32_t, uint8_t* r, CFIndex n) {
  Talk& k = *(Talk*)t;
  if (k.a.empty() && answers(k.q, r, (size_t)n)) k.a.assign(r, r + n);
}
}  // namespace

std::vector<MouseDevice> connectedMice() {
  std::vector<MouseDevice> out;
  for (MouseDevice& m : connected(kHIDUsage_GD_Mouse)) {
    if (logiReceiver(m.vendor, m.product)) {
      bool done = false;
      const std::vector<MouseDevice> own = miceOfReceiver(m.product, &done);
      if (!done) m.asking = true;
      if (!own.empty()) { out.insert(out.end(), own.begin(), own.end()); continue; }
    }
    out.push_back(std::move(m));
  }
  return out;
}

// Only the receiver's own channel (usage page ff00) is opened: it carries no keys and no moves, so the Mac asks for no permission
void withReceiver(uint16_t product, const std::function<void(const std::function<HidAnswer(const HidQuestion&)>&)>& talk) {
  IOHIDManagerRef all = IOHIDManagerCreate(nullptr, kIOHIDOptionsTypeNone);
  if (!all) return;
  CFMutableDictionaryRef want = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
  auto set = [&](CFStringRef k, int v) {
    CFNumberRef n = CFNumberCreate(nullptr, kCFNumberIntType, &v);
    CFDictionarySetValue(want, k, n);
    CFRelease(n);
  };
  set(CFSTR(kIOHIDVendorIDKey), 0x046d);
  set(CFSTR(kIOHIDProductIDKey), product);
  set(CFSTR(kIOHIDPrimaryUsagePageKey), 0xff00);
  IOHIDManagerSetDeviceMatching(all, want);
  CFRelease(want);
  if (CFSetRef found = IOHIDManagerCopyDevices(all)) {
    std::vector<const void*> v((size_t)CFSetGetCount(found));
    CFSetGetValues(found, v.data());
    const CFStringRef mode = CFSTR("fortuan.receiver");
    for (const void* d : v) {
      IOHIDDeviceRef dev = (IOHIDDeviceRef)d;
      if (IOHIDDeviceOpen(dev, kIOHIDOptionsTypeNone) != kIOReturnSuccess) continue;
      Talk t;
      uint8_t in[64] = {};
      IOHIDDeviceScheduleWithRunLoop(dev, CFRunLoopGetCurrent(), mode);
      IOHIDDeviceRegisterInputReportCallback(dev, in, sizeof in, cameIn, &t);
      talk([&](const HidQuestion& q) {
        t.q = q;
        t.a.clear();
        if (IOHIDDeviceSetReport(dev, kIOHIDReportTypeOutput, q[0], q.data(), (CFIndex)q.size()) != kIOReturnSuccess) return HidAnswer();
        const CFAbsoluteTime until = CFAbsoluteTimeGetCurrent() + 0.4;
        while (t.a.empty() && CFAbsoluteTimeGetCurrent() < until) CFRunLoopRunInMode(mode, 0.05, true);
        return t.a;
      });
      IOHIDDeviceRegisterInputReportCallback(dev, in, sizeof in, nullptr, nullptr);
      IOHIDDeviceUnscheduleFromRunLoop(dev, CFRunLoopGetCurrent(), mode);
      IOHIDDeviceClose(dev, kIOHIDOptionsTypeNone);
    }
    CFRelease(found);
  }
  CFRelease(all);
}

KeyboardInfo connectedKeyboard() {
  KeyboardInfo k;
  const std::vector<MouseDevice> mice = connected(kHIDUsage_GD_Mouse);
  for (const MouseDevice& d : connected(kHIDUsage_GD_Keyboard)) {  // a mouse that sends keys is a keyboard too: that one is not meant
    if (d.name.empty() || std::any_of(mice.begin(), mice.end(), [&](auto& m) { return m.vendor == d.vendor && m.product == d.product; })) continue;
    const bool built = d.name.find("Internal") != std::string::npos;
    if (k.device.empty() || !built) k.device = d.name;
    if (!built) break;
  }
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
