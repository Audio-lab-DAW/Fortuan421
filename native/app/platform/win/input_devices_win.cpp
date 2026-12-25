#include <windows.h>

#include <algorithm>
#include <cwctype>
#include <string>

#include "platform/input_devices.h"
#include "platform/logi_receiver.h"

namespace fn::platform {
namespace {
std::string utf8Of(const wchar_t* w, int n = -1) {
  const int len = WideCharToMultiByte(CP_UTF8, 0, w, n, nullptr, 0, nullptr, nullptr);
  std::string s((size_t)std::max(0, len), 0);
  WideCharToMultiByte(CP_UTF8, 0, w, n, s.data(), len, nullptr, nullptr);
  if (n < 0 && !s.empty()) s.pop_back();
  return s;
}
// "HID#VID_046D&PID_C08B..." by cable or receiver, "..._VID&02046D_PID&B034..." by Bluetooth
uint16_t idIn(const std::wstring& path, const wchar_t* usb, const wchar_t* bluetooth) {
  size_t at = path.find(usb);
  if (at != std::wstring::npos) at += 4;
  else if (at = path.find(bluetooth); at != std::wstring::npos) {
    at += 4;
    size_t n = 0;
    while (at + n < path.size() && std::iswxdigit(path[at + n])) ++n;
    if (n > 4) at += n - 4;  // in front of the maker: who gave out the number
  } else return 0;
  return (uint16_t)std::wcstoul(path.substr(at, 4).c_str(), nullptr, 16);
}
std::string productName(const std::wstring& path) {
  static const auto get = (BOOLEAN(WINAPI*)(HANDLE, PVOID, ULONG))(void*)GetProcAddress(LoadLibraryW(L"hid.dll"), "HidD_GetProductString");
  if (!get) return {};
  HANDLE h = CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);  // no access asked for: only its name
  if (h == INVALID_HANDLE_VALUE) return {};
  wchar_t b[128] = {};
  const bool ok = get(h, b, sizeof b - sizeof(wchar_t));
  CloseHandle(h);
  return ok ? utf8Of(b) : std::string();
}
std::vector<RAWINPUTDEVICELIST> devices() {
  UINT n = 0;
  if (GetRawInputDeviceList(nullptr, &n, sizeof(RAWINPUTDEVICELIST)) != 0 || !n) return {};
  std::vector<RAWINPUTDEVICELIST> all(n);
  n = GetRawInputDeviceList(all.data(), &n, sizeof(RAWINPUTDEVICELIST));
  if (n == (UINT)-1) return {};
  all.resize(std::min<size_t>(n, all.size()));
  return all;
}
std::wstring pathOf(HANDLE dev) {
  UINT len = 0;
  GetRawInputDeviceInfoW(dev, RIDI_DEVICENAME, nullptr, &len);
  std::wstring path(len, 0);
  if (!len || GetRawInputDeviceInfoW(dev, RIDI_DEVICENAME, path.data(), &len) == (UINT)-1) return {};
  path.resize(wcsnlen(path.c_str(), path.size()));
  return path;
}
std::wstring upper(std::wstring s) {
  for (wchar_t& c : s) c = (wchar_t)std::towupper(c);
  return s;
}
std::vector<MouseDevice> connected(DWORD type) {
  std::vector<MouseDevice> out;
  for (const RAWINPUTDEVICELIST& d : devices()) {
    if (d.dwType != type) continue;
    const std::wstring path = pathOf(d.hDevice), up = upper(path);
    MouseDevice m{idIn(up, L"VID_", L"VID&"), idIn(up, L"PID_", L"PID&"), {}};
    if (!m.vendor) continue;  // the one of a remote desktop
    m.name = productName(path);
    if (std::find(out.begin(), out.end(), m) == out.end()) out.push_back(m);
  }
  return out;
}
// a read or a write that waits no longer than this
bool within(HANDLE h, OVERLAPPED& o, BOOL now, DWORD ms, DWORD* n) {
  if (!now && GetLastError() != ERROR_IO_PENDING) return false;
  if (WaitForSingleObject(o.hEvent, ms) != WAIT_OBJECT_0) CancelIoEx(h, &o);
  return GetOverlappedResult(h, &o, n, TRUE) != 0;  // TRUE: nothing is still using the buffer
}
}  // namespace

std::vector<MouseDevice> connectedMice() {
  std::vector<MouseDevice> out;
  for (MouseDevice& m : connected(RIM_TYPEMOUSE)) {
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

// the receiver's own channel (usage page ff00): short reports go out on the first of its two devices, long ones come in on the second
void withReceiver(uint16_t product, const std::function<void(const std::function<HidAnswer(const HidQuestion&)>&)>& talk) {
  HANDLE io[2] = {INVALID_HANDLE_VALUE, INVALID_HANDLE_VALUE};
  for (const RAWINPUTDEVICELIST& d : devices()) {
    if (d.dwType != RIM_TYPEHID) continue;
    RID_DEVICE_INFO info{};
    info.cbSize = sizeof info;
    UINT n = sizeof info;
    if (GetRawInputDeviceInfoW(d.hDevice, RIDI_DEVICEINFO, &info, &n) == (UINT)-1) continue;
    const int k = info.hid.usUsage - 1;
    if (info.hid.dwVendorId != 0x046d || info.hid.dwProductId != product || info.hid.usUsagePage != 0xff00 || (k != 0 && k != 1) || io[k] != INVALID_HANDLE_VALUE) continue;
    io[k] = CreateFileW(pathOf(d.hDevice).c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
  }
  const HANDLE event[2] = {CreateEventW(nullptr, TRUE, FALSE, nullptr), CreateEventW(nullptr, TRUE, FALSE, nullptr)};
  if (io[0] != INVALID_HANDLE_VALUE && io[1] != INVALID_HANDLE_VALUE && event[0] && event[1]) {
    talk([&](const HidQuestion& q) {
      OVERLAPPED w{};
      w.hEvent = event[0];
      ResetEvent(event[0]);
      DWORD n = 0;
      if (!within(io[0], w, WriteFile(io[0], q.data(), (DWORD)q.size(), nullptr, &w), 300, &n)) return HidAnswer();
      const ULONGLONG until = GetTickCount64() + 400;
      // an answer is long, an error or a ping's answer is short: both are read, whichever comes first
      uint8_t in[2][64] = {};
      OVERLAPPED r[2] = {};
      bool open[2] = {};
      HidAnswer got;
      auto start = [&](int k) {
        r[k] = {};
        r[k].hEvent = event[k];
        ResetEvent(event[k]);
        open[k] = ReadFile(io[k], in[k], k ? 20 : 7, nullptr, &r[k]) || GetLastError() == ERROR_IO_PENDING;
      };
      start(0);
      start(1);
      while (got.empty() && (open[0] || open[1])) {
        const ULONGLONG t = GetTickCount64();
        if (t >= until) break;
        const DWORD which = WaitForMultipleObjects(2, event, FALSE, (DWORD)(until - t));
        if (which != WAIT_OBJECT_0 && which != WAIT_OBJECT_0 + 1) break;
        const int k = (int)(which - WAIT_OBJECT_0);
        if (!open[k]) break;
        n = 0;
        open[k] = false;
        if (!GetOverlappedResult(io[k], &r[k], &n, FALSE)) break;
        if (answers(q, in[k], n)) got.assign(in[k], in[k] + n);
        else start(k);
      }
      for (int k : {0, 1})
        if (open[k]) {
          CancelIoEx(io[k], &r[k]);
          GetOverlappedResult(io[k], &r[k], &n, TRUE);
        }
      return got;
    });
  }
  for (HANDLE h : io) if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
  for (HANDLE h : event) if (h) CloseHandle(h);
}

KeyboardInfo connectedKeyboard() {
  KeyboardInfo k;
  const std::vector<MouseDevice> mice = connected(RIM_TYPEMOUSE);
  for (const MouseDevice& d : connected(RIM_TYPEKEYBOARD))  // a mouse that sends keys is a keyboard too: that one is not meant
    if (!d.name.empty() && std::none_of(mice.begin(), mice.end(), [&](auto& m) { return m.vendor == d.vendor && m.product == d.product; })) { k.device = d.name; break; }
  const HKL lay = GetKeyboardLayout(0);
  const LANGID lang = LOWORD((DWORD_PTR)lay);
  wchar_t name[128] = {};
  if (GetLocaleInfoW(MAKELCID(lang, SORT_DEFAULT), LOCALE_SLOCALIZEDDISPLAYNAME, name, 128)) k.name = utf8Of(name);
  // Windows does not say which shape the keyboard has; the layout does, but for a few people
  k.shape = PRIMARYLANGID(lang) == LANG_JAPANESE ? KeyboardInfo::Jis
          : lang == MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_UK) || lang == MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_EIRE) ? KeyboardInfo::Iso
          : PRIMARYLANGID(lang) == LANG_ENGLISH || PRIMARYLANGID(lang) == LANG_KOREAN || PRIMARYLANGID(lang) == LANG_CHINESE || PRIMARYLANGID(lang) == LANG_THAI ? KeyboardInfo::Ansi
                                                                                                                                                            : KeyboardInfo::Iso;
  static const uint8_t scan[49] = {0,    0x29, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A,
                                   0x1B, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x2B, 0x56};
  const BYTE none[256] = {};
  for (int i = 1; i < 49; ++i) {
    const UINT vk = MapVirtualKeyExW(scan[i], MAPVK_VSC_TO_VK_EX, lay);
    wchar_t b[5] = {};
    if (!vk) continue;
    const int got = ToUnicodeEx(vk, scan[i], none, b, 4, 1 << 2, lay);  // 1 << 2: what is being typed stays as it is
    if (got != 0 && b[0] >= 32) k.label[i] = utf8Of(b, got < 0 ? 1 : got);
  }
  return k;
}
}  // namespace fn::platform
