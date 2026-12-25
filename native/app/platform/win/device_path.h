// Fortuan Native: what Windows' name of a device tells: "HID#VID_046D&PID_C08B..." by cable or receiver, "..._VID&02046D_PID&B034..."
// by Bluetooth (platform/win/input_devices_win.cpp, deck_io_win.cpp).
#pragma once
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cwctype>
#include <string>

namespace fn::platform {
inline std::string utf8Of(const wchar_t* w, int n = -1) {
  const int len = WideCharToMultiByte(CP_UTF8, 0, w, n, nullptr, 0, nullptr, nullptr);
  std::string s((size_t)std::max(0, len), 0);
  WideCharToMultiByte(CP_UTF8, 0, w, n, s.data(), len, nullptr, nullptr);
  if (n < 0 && !s.empty()) s.pop_back();
  return s;
}
inline std::wstring upper(std::wstring s) {
  for (wchar_t& c : s) c = (wchar_t)std::towupper(c);
  return s;
}
inline uint16_t idIn(const std::wstring& path, const wchar_t* usb, const wchar_t* bluetooth) {  // path: upper()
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
}  // namespace fn::platform
