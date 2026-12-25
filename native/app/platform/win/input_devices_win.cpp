#include <windows.h>

#include <algorithm>
#include <cwctype>
#include <string>

#include "platform/input_devices.h"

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
}  // namespace

std::vector<MouseDevice> connectedMice() {
  std::vector<MouseDevice> out;
  UINT n = 0;
  if (GetRawInputDeviceList(nullptr, &n, sizeof(RAWINPUTDEVICELIST)) != 0 || !n) return out;
  std::vector<RAWINPUTDEVICELIST> all(n);
  n = GetRawInputDeviceList(all.data(), &n, sizeof(RAWINPUTDEVICELIST));
  if (n == (UINT)-1) return out;
  for (UINT i = 0; i < n && i < all.size(); ++i) {
    if (all[i].dwType != RIM_TYPEMOUSE) continue;
    UINT len = 0;
    GetRawInputDeviceInfoW(all[i].hDevice, RIDI_DEVICENAME, nullptr, &len);
    std::wstring path(len, 0);
    if (!len || GetRawInputDeviceInfoW(all[i].hDevice, RIDI_DEVICENAME, path.data(), &len) == (UINT)-1) continue;
    path.resize(wcsnlen(path.c_str(), path.size()));
    std::wstring up = path;
    for (wchar_t& c : up) c = (wchar_t)std::towupper(c);
    MouseDevice m{idIn(up, L"VID_", L"VID&"), idIn(up, L"PID_", L"PID&"), {}};
    if (!m.vendor) continue;  // the mouse of a remote desktop
    m.name = productName(path);
    if (std::find(out.begin(), out.end(), m) == out.end()) out.push_back(m);
  }
  return out;
}

KeyboardInfo connectedKeyboard() {
  KeyboardInfo k;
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
