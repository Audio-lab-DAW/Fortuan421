// Fortuan Native: macro devices on the Mac (decks/link.h): HID devices through IOKit, serial ones (Loupedeck, TourBox) through
// their /dev/cu file. The system says when something is plugged in or out; nothing looks around by itself.
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/hid/IOHIDDevice.h>
#include <IOKit/hid/IOHIDKeys.h>
#include <IOKit/serial/IOSerialKeys.h>
#include <IOKit/serial/ioss.h>
#include <dispatch/dispatch.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <deque>

#include "decks/link.h"

namespace fn::decks {
namespace {
std::string textOf(CFTypeRef v) {
  char b[1024];
  return v && CFGetTypeID(v) == CFStringGetTypeID() && CFStringGetCString((CFStringRef)v, b, sizeof b, kCFStringEncodingUTF8) ? b : "";
}
int numberOf(CFTypeRef v) {
  int n = 0;
  if (v && CFGetTypeID(v) == CFNumberGetTypeID()) CFNumberGetValue((CFNumberRef)v, kCFNumberIntType, &n);
  return n;
}
// a property of this entry, or of the ones it hangs on
template <class F> auto prop(io_object_t s, CFStringRef k, bool above, F read) {
  CFTypeRef v = above ? IORegistryEntrySearchCFProperty(s, kIOServicePlane, k, nullptr, kIORegistryIterateRecursively | kIORegistryIterateParents)
                      : IORegistryEntryCreateCFProperty(s, k, nullptr, 0);
  auto r = read(v);
  if (v) CFRelease(v);
  return r;
}

class HidWire : public Wire {
 public:
  explicit HidWire(IOHIDDeviceRef d) : fDev(d) {
    CFRunLoopSourceContext c{};
    c.perform = [](void*) {};
    fSource = CFRunLoopSourceCreate(nullptr, 0, &c);
    const int n = numberOf(IOHIDDeviceGetProperty(d, CFSTR(kIOHIDMaxInputReportSizeKey)));
    fIn.resize((size_t)std::clamp(n, 64, 8192));
  }
  ~HidWire() override {  // after its thread has ended
    IOHIDDeviceRegisterInputReportCallback(fDev, fIn.data(), (CFIndex)fIn.size(), nullptr, nullptr);
    IOHIDDeviceRegisterRemovalCallback(fDev, nullptr, nullptr);
    if (fLoop) IOHIDDeviceUnscheduleFromRunLoop(fDev, fLoop, mode());
    if (!fGone) IOHIDDeviceClose(fDev, kIOHIDOptionsTypeNone);
    CFRelease(fDev);
    CFRelease(fSource);
    if (fLoop) CFRelease(fLoop);
  }
  bool write(Packet::To to, const uint8_t* b, size_t n) override {
    if (fGone || !n) return false;
    const IOHIDReportType t = to == Packet::To::Feature ? kIOHIDReportTypeFeature : kIOHIDReportTypeOutput;
    const size_t skip = b[0] ? 0 : 1;  // a report without a number goes out without that byte
    const IOReturn r = IOHIDDeviceSetReport(fDev, t, b[0], b + skip, (CFIndex)(n - skip));
    return r != kIOReturnNoDevice && r != kIOReturnNotOpen && r != kIOReturnNotAttached;  // one that it did not like is no reason to let go
  }
  int read(uint8_t* b, size_t cap, int ms) override {
    listen();
    if (fCame.empty()) {
      if (fGone) return -1;
      if (fWoken.exchange(false)) return 0;
      CFRunLoopRunInMode(mode(), ms < 0 ? 1e9 : ms / 1000.0, true);
      fWoken = false;
    }
    if (fCame.empty()) return fGone ? -1 : 0;
    const std::vector<uint8_t> v = std::move(fCame.front());
    fCame.pop_front();
    const size_t n = std::min(cap, v.size());
    std::memcpy(b, v.data(), n);
    return (int)n;
  }
  void wake() override {
    fWoken = true;
    CFRunLoopSourceSignal(fSource);
    if (CFRunLoopRef l = fLoop) CFRunLoopWakeUp(l);
  }

 private:
  static CFStringRef mode() { return CFSTR("fortuan.decks"); }
  void listen() {  // on the thread that reads
    if (fLoop) return;
    CFRunLoopRef l = (CFRunLoopRef)CFRetain(CFRunLoopGetCurrent());
    CFRunLoopAddSource(l, fSource, mode());
    IOHIDDeviceRegisterInputReportCallback(fDev, fIn.data(), (CFIndex)fIn.size(), [](void* me, IOReturn, void*, IOHIDReportType, uint32_t id, uint8_t* r, CFIndex n) {
      auto& came = ((HidWire*)me)->fCame;
      std::vector<uint8_t> v;
      if (!id) v.push_back(0);  // a report with a number brings it along
      v.insert(v.end(), r, r + n);
      if (came.size() < 512) came.push_back(std::move(v));
    }, this);
    IOHIDDeviceRegisterRemovalCallback(fDev, [](void* me, IOReturn, void*) { ((HidWire*)me)->fGone = true; }, this);
    IOHIDDeviceScheduleWithRunLoop(fDev, l, mode());
    fLoop = l;
  }
  IOHIDDeviceRef fDev;
  CFRunLoopSourceRef fSource;
  std::atomic<CFRunLoopRef> fLoop{nullptr};
  std::atomic<bool> fWoken{false};
  bool fGone = false;
  std::vector<uint8_t> fIn;
  std::deque<std::vector<uint8_t>> fCame;
};

class LineWire : public Wire {
 public:
  explicit LineWire(int fd) : fFd(fd) {
    if (pipe(fPipe) == 0) for (int p : fPipe) fcntl(p, F_SETFL, O_NONBLOCK), fcntl(p, F_SETFD, FD_CLOEXEC);
  }
  ~LineWire() override {
    close(fFd);
    for (int p : fPipe) if (p >= 0) close(p);
  }
  bool write(Packet::To, const uint8_t* b, size_t n) override {
    while (n) {
      const ssize_t k = ::write(fFd, b, n);
      if (k > 0) { b += k; n -= (size_t)k; continue; }
      if (k < 0 && errno != EAGAIN && errno != EINTR) return false;
      pollfd p{fFd, POLLOUT, 0};
      if (poll(&p, 1, 2000) == 0 || p.revents & (POLLHUP | POLLERR | POLLNVAL)) return false;
    }
    return true;
  }
  int read(uint8_t* b, size_t cap, int ms) override {
    pollfd p[2] = {{fFd, POLLIN, 0}, {fPipe[0], POLLIN, 0}};
    if (poll(p, 2, ms) < 0) return errno == EINTR ? 0 : -1;
    if (p[1].revents) {
      char c[64];
      while (::read(fPipe[0], c, sizeof c) > 0) {}
    }
    if (p[0].revents & POLLIN) {
      const ssize_t n = ::read(fFd, b, cap);
      return n > 0 ? (int)n : n < 0 && (errno == EAGAIN || errno == EINTR) ? 0 : -1;
    }
    return p[0].revents ? -1 : 0;
  }
  void wake() override {
    const char c = 1;
    (void)!::write(fPipe[1], &c, 1);  // a full pipe wakes just as well
  }

 private:
  int fFd, fPipe[2] = {-1, -1};
};

class MacDecks : public DeckSystem {
 public:
  ~MacDecks() override {
    for (io_iterator_t i : fIters) IOObjectRelease(i);
    if (fNotes) IONotificationPortDestroy(fNotes);
  }
  std::vector<Port> ports() override {
    std::vector<Port> out;
    each(IOServiceMatching(kIOHIDDeviceKey), [&](io_object_t s) {
      Port p;
      p.vendor = (uint16_t)prop(s, CFSTR(kIOHIDVendorIDKey), false, numberOf);
      p.product = (uint16_t)prop(s, CFSTR(kIOHIDProductIDKey), false, numberOf);
      uint64_t id = 0;
      if (!modelOf(p.vendor, p.product) || IORegistryEntryGetRegistryEntryID(s, &id) != KERN_SUCCESS) return;
      p.path = std::to_string(id);
      p.serial = prop(s, CFSTR(kIOHIDSerialNumberKey), false, textOf);
      p.page = prop(s, CFSTR(kIOHIDPrimaryUsagePageKey), false, numberOf);
      p.usage = prop(s, CFSTR(kIOHIDPrimaryUsageKey), false, numberOf);
      // the Mac gives everything one plug of a device can do as one: its own channel may be behind another
      prop(s, CFSTR(kIOHIDDeviceUsagePairsKey), false, [&](CFTypeRef v) {
        if (!v || CFGetTypeID(v) != CFArrayGetTypeID()) return 0;
        for (CFIndex i = 0; i < CFArrayGetCount((CFArrayRef)v); ++i) {
          CFTypeRef d = CFArrayGetValueAtIndex((CFArrayRef)v, i);
          if (CFGetTypeID(d) != CFDictionaryGetTypeID()) continue;
          const int page = numberOf(CFDictionaryGetValue((CFDictionaryRef)d, CFSTR(kIOHIDDeviceUsagePageKey)));
          if (page < 0xff00 || p.page >= 0xff00) continue;
          p.page = page;
          p.usage = numberOf(CFDictionaryGetValue((CFDictionaryRef)d, CFSTR(kIOHIDDeviceUsageKey)));
        }
        return 0;
      });
      out.push_back(std::move(p));
    });
    each(IOServiceMatching(kIOSerialBSDServiceValue), [&](io_object_t s) {
      Port p;
      p.line = true;
      p.vendor = (uint16_t)prop(s, CFSTR("idVendor"), true, numberOf);
      p.product = (uint16_t)prop(s, CFSTR("idProduct"), true, numberOf);
      p.path = prop(s, CFSTR(kIOCalloutDeviceKey), false, textOf);
      p.serial = prop(s, CFSTR("USB Serial Number"), true, textOf);
      if (!p.path.empty() && modelOf(p.vendor, p.product)) out.push_back(std::move(p));
    });
    return out;
  }
  std::unique_ptr<Wire> open(const Port& p, int baud, Why& why) override { return p.line ? line(p, baud, why) : hid(p, why); }
  void watch() override {
    fNotes = IONotificationPortCreate(MACH_PORT_NULL);
    if (!fNotes) return;
    IONotificationPortSetDispatchQueue(fNotes, dispatch_get_main_queue());
    for (const char* kind : {kIOHIDDeviceKey, kIOSerialBSDServiceValue})
      for (const char* what : {kIOFirstMatchNotification, kIOTerminatedNotification}) {
        io_iterator_t it = 0;
        if (IOServiceAddMatchingNotification(fNotes, what, IOServiceMatching(kind), [](void* me, io_iterator_t i) {
              drain(i);
              if (((MacDecks*)me)->changed) ((MacDecks*)me)->changed();
            }, this, &it) != KERN_SUCCESS) continue;
        drain(it);  // it tells of the next one only after these were taken
        fIters.push_back(it);
      }
  }

 private:
  static void drain(io_iterator_t it) {
    while (io_object_t s = IOIteratorNext(it)) IOObjectRelease(s);
  }
  template <class F> static void each(CFMutableDictionaryRef want, F f) {
    io_iterator_t it = 0;
    if (!want || IOServiceGetMatchingServices(MACH_PORT_NULL, want, &it) != KERN_SUCCESS) return;  // takes the dictionary
    while (io_object_t s = IOIteratorNext(it)) {
      f(s);
      IOObjectRelease(s);
    }
    IOObjectRelease(it);
  }
  static std::unique_ptr<Wire> hid(const Port& p, Why& why) {
    why = Why::Busy;
    io_service_t s = IOServiceGetMatchingService(MACH_PORT_NULL, IORegistryEntryIDMatching(std::strtoull(p.path.c_str(), nullptr, 10)));
    if (!s) return nullptr;
    IOHIDDeviceRef d = IOHIDDeviceCreate(nullptr, s);
    IOObjectRelease(s);
    if (!d) return nullptr;
    const IOReturn r = IOHIDDeviceOpen(d, kIOHIDOptionsTypeNone);
    if (r != kIOReturnSuccess) {
      if (r == kIOReturnNotPermitted) why = Why::NotAllowed;
      CFRelease(d);
      return nullptr;
    }
    why = Why::Ok;
    return std::make_unique<HidWire>(d);
  }
  static std::unique_ptr<Wire> line(const Port& p, int baud, Why& why) {
    why = Why::Busy;
    const int fd = ::open(p.path.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
      if (errno == EACCES || errno == EPERM) why = Why::NotAllowed;
      return nullptr;
    }
    termios t{};
    speed_t speed = (speed_t)baud;
    if (ioctl(fd, TIOCEXCL) != 0 || tcgetattr(fd, &t) != 0) {
      ::close(fd);
      return nullptr;
    }
    cfmakeraw(&t);
    t.c_cflag |= CLOCAL | CREAD;
    t.c_cflag &= ~(tcflag_t)CRTSCTS;
    t.c_cc[VMIN] = 1;
    t.c_cc[VTIME] = 0;
    cfsetspeed(&t, B9600);
    tcsetattr(fd, TCSANOW, &t);
    ioctl(fd, IOSSIOSPEED, &speed);  // any speed, also the ones termios has no name for
    tcflush(fd, TCIOFLUSH);
    why = Why::Ok;
    return std::make_unique<LineWire>(fd);
  }
  IONotificationPortRef fNotes = nullptr;
  std::vector<io_iterator_t> fIters;
};
}  // namespace

std::unique_ptr<DeckSystem> makeDeckSystem() { return std::make_unique<MacDecks>(); }

}  // namespace fn::decks
