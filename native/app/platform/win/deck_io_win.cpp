// Fortuan Native: macro devices on Windows (decks/link.h): HID devices, and serial ones (Loupedeck, TourBox) through their COM port.
// Windows says when something is plugged in or out; nothing looks around by itself.
#include <windows.h>
#include <cfgmgr32.h>
extern "C" {
#include <hidsdi.h>
}

#include <algorithm>
#include <cwctype>
#include <set>

#include "decks/link.h"
#include "platform/win/device_path.h"

namespace fn::decks {
namespace {
using platform::idIn;
using platform::upper;
using platform::utf8Of;

constexpr GUID kComPorts = {0x86e0d1e0, 0x8089, 0x11d0, {0x9c, 0xe4, 0x08, 0x00, 0x3e, 0x30, 0x1f, 0x73}};  // colour: none, a number of Windows
GUID hidGuid() {
  GUID g;
  HidD_GetHidGuid(&g);
  return g;
}
std::vector<std::wstring> paths(GUID kind) {
  ULONG n = 0;
  if (CM_Get_Device_Interface_List_SizeW(&n, &kind, nullptr, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS || n < 2) return {};
  std::wstring all(n, 0);
  if (CM_Get_Device_Interface_ListW(&kind, nullptr, all.data(), n, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS) return {};
  std::vector<std::wstring> out;
  for (size_t at = 0; at < all.size() && all[at];) {
    out.emplace_back(all.c_str() + at);
    at += out.back().size() + 1;
  }
  return out;
}
// Windows gives each channel of one plug a path of its own: "...&MI_00&COL02#8&1A2B&0&0001#{...}". This is what they have in common
std::wstring plugOf(const std::wstring& up) {
  const size_t col = up.find(L"&COL"), a = up.find(L'#', up.find(L'#') + 1);
  if (col == std::wstring::npos || a == std::wstring::npos) return up;
  const size_t b = up.find(L'#', a + 1), last = up.rfind(L'&', b);
  return up.substr(0, col) + up.substr(a, last > a && last < b ? last - a : b - a);
}

struct Channel {
  HANDLE h = INVALID_HANDLE_VALUE;
  OVERLAPPED in{};
  std::vector<uint8_t> buf;
  bool asked = false;                   // a read is under way
  DWORD outSize = 0, featureSize = 0;   // 0 = it takes none; a serial line takes any
  std::set<uint8_t> outs, features;     // the reports it knows
};

// a read or a write that waits no longer than this
bool within(HANDLE h, OVERLAPPED& o, BOOL now, DWORD ms, DWORD* n) {
  if (!now && GetLastError() != ERROR_IO_PENDING) return false;
  if (WaitForSingleObject(o.hEvent, ms) != WAIT_OBJECT_0) CancelIoEx(h, &o);
  return GetOverlappedResult(h, &o, n, TRUE) != 0;  // TRUE: nothing is still using the buffer
}

class WinWire : public Wire {
 public:
  WinWire(std::vector<std::unique_ptr<Channel>> c, bool line) : fCh(std::move(c)), fLine(line), fWake(CreateEventW(nullptr, FALSE, FALSE, nullptr)), fSent(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {
    for (auto& k : fCh) k->in.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  }
  ~WinWire() override {
    for (auto& k : fCh) {
      if (k->asked) {
        DWORD n = 0;
        CancelIoEx(k->h, &k->in);
        GetOverlappedResult(k->h, &k->in, &n, TRUE);
      }
      CloseHandle(k->h);
      CloseHandle(k->in.hEvent);
    }
    CloseHandle(fWake);
    CloseHandle(fSent);
  }
  bool write(Packet::To to, const uint8_t* b, size_t n) override {
    if (!n) return false;
    const bool feature = to == Packet::To::Feature;
    Channel* c = nullptr;
    for (auto& k : fCh) if (!c && (fCh.size() == 1 || (feature ? k->features : k->outs).count(b[0]))) c = k.get();
    if (!c) return true;  // it has no such thing
    std::vector<uint8_t> v(b, b + n);
    if (!fLine) v.resize(feature ? c->featureSize : c->outSize);  // Windows takes a report only in its full length
    if (v.empty()) return true;
    if (feature) return HidD_SetFeature(c->h, v.data(), (ULONG)v.size()) || !lost();
    OVERLAPPED o{};
    o.hEvent = fSent;
    ResetEvent(fSent);
    DWORD done = 0;
    return within(c->h, o, WriteFile(c->h, v.data(), (DWORD)v.size(), nullptr, &o), 2000, &done) || !lost();
  }
  int read(uint8_t* b, size_t cap, int ms) override {
    std::vector<HANDLE> on{fWake};
    for (auto& k : fCh) {
      if (!k->asked) {
        ResetEvent(k->in.hEvent);
        if (!ReadFile(k->h, k->buf.data(), (DWORD)k->buf.size(), nullptr, &k->in) && GetLastError() != ERROR_IO_PENDING) return -1;
        k->asked = true;  // also when it is done at once: the event is set then
      }
      on.push_back(k->in.hEvent);
    }
    const DWORD r = WaitForMultipleObjects((DWORD)on.size(), on.data(), FALSE, ms < 0 ? INFINITE : (DWORD)ms);
    // what came is taken before a wake: the event of the wake is used up by the wait
    for (auto& k : fCh) {
      if (WaitForSingleObject(k->in.hEvent, 0) != WAIT_OBJECT_0) continue;
      DWORD n = 0;
      k->asked = false;
      if (!GetOverlappedResult(k->h, &k->in, &n, FALSE)) return -1;
      if (!n) continue;
      if (r == WAIT_OBJECT_0) SetEvent(fWake);
      const size_t take = std::min<size_t>(cap, n);
      std::copy_n(k->buf.data(), take, b);
      return (int)take;
    }
    return 0;
  }
  void wake() override { SetEvent(fWake); }

 private:
  static bool lost() {
    const DWORD e = GetLastError();
    return e == ERROR_DEVICE_NOT_CONNECTED || e == ERROR_GEN_FAILURE || e == ERROR_INVALID_HANDLE || e == ERROR_BAD_COMMAND || e == ERROR_OPERATION_ABORTED;
  }
  std::vector<std::unique_ptr<Channel>> fCh;
  bool fLine;
  HANDLE fWake, fSent;
};

// what a HID channel is and which reports it knows
bool capsOf(HANDLE h, HIDP_CAPS& c, Channel* to) {
  PHIDP_PREPARSED_DATA d = nullptr;
  if (!HidD_GetPreparsedData(h, &d)) return false;
  const bool ok = HidP_GetCaps(d, &c) == HIDP_STATUS_SUCCESS;
  if (ok && to) {
    to->outSize = c.OutputReportByteLength;
    to->featureSize = c.FeatureReportByteLength;
    to->buf.resize(std::max<size_t>(64, c.InputReportByteLength));
    auto know = [&](HIDP_REPORT_TYPE t, USHORT values, USHORT buttons, std::set<uint8_t>& ids) {
      std::vector<HIDP_VALUE_CAPS> v(values);
      if (values && HidP_GetValueCaps(t, v.data(), &values, d) == HIDP_STATUS_SUCCESS) for (USHORT i = 0; i < values; ++i) ids.insert(v[i].ReportID);
      std::vector<HIDP_BUTTON_CAPS> k(buttons);
      if (buttons && HidP_GetButtonCaps(t, k.data(), &buttons, d) == HIDP_STATUS_SUCCESS) for (USHORT i = 0; i < buttons; ++i) ids.insert(k[i].ReportID);
    };
    know(HidP_Output, c.NumberOutputValueCaps, c.NumberOutputButtonCaps, to->outs);
    know(HidP_Feature, c.NumberFeatureValueCaps, c.NumberFeatureButtonCaps, to->features);
  }
  HidD_FreePreparsedData(d);
  return ok;
}

class WinDecks : public DeckSystem {
 public:
  ~WinDecks() override {
    for (HCMNOTIFICATION n : fNotes) CM_Unregister_Notification(n);
  }
  std::vector<Port> ports() override {
    std::vector<Port> out;
    std::vector<std::wstring> plugs;
    for (const std::wstring& path : paths(hidGuid())) {
      Port p;
      if (!known(path, p)) continue;
      HANDLE h = CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);  // no access asked for: only what it is
      if (h == INVALID_HANDLE_VALUE) continue;
      HIDP_CAPS c{};
      if (capsOf(h, c, nullptr)) {
        p.page = c.UsagePage;
        p.usage = c.Usage;
      }
      wchar_t s[128] = {};
      if (HidD_GetSerialNumberString(h, s, sizeof s - sizeof(wchar_t))) p.serial = utf8Of(s);
      CloseHandle(h);
      // one line for each plug: its own channel stands for the others
      const std::wstring plug = plugOf(upper(path));
      const auto it = std::find(plugs.begin(), plugs.end(), plug);
      if (it == plugs.end()) {
        plugs.push_back(plug);
        out.push_back(std::move(p));
      } else if (Port& had = out[(size_t)(it - plugs.begin())]; had.page < 0xff00 && p.page >= 0xff00) had = std::move(p);
    }
    for (const std::wstring& path : paths(kComPorts)) {
      Port p;
      p.line = true;
      if (known(path, p)) out.push_back(std::move(p));
    }
    return out;
  }
  std::unique_ptr<Wire> open(const Port& p, int baud, Why& why) override {
    why = Why::Busy;
    std::vector<std::unique_ptr<Channel>> all;
    std::vector<std::wstring> which{wide(p.path)};
    if (!p.line && p.page >= 0xff00)  // some send their pictures on another channel than the one the keys come from
      for (const std::wstring& o : paths(hidGuid())) if (o != which[0] && plugOf(upper(o)) == plugOf(upper(which[0]))) which.push_back(o);
    for (size_t i = 0; i < which.size(); ++i) {
      auto c = std::make_unique<Channel>();
      c->h = CreateFileW(which[i].c_str(), GENERIC_READ | GENERIC_WRITE, p.line ? 0 : FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
      if (c->h == INVALID_HANDLE_VALUE) {
        if (i) continue;
        return nullptr;
      }
      HIDP_CAPS caps{};
      const bool ok = p.line ? line(*c, baud) : capsOf(c->h, caps, c.get()) && (!i || caps.UsagePage >= 0xff00);
      if (!ok) {
        CloseHandle(c->h);
        if (i) continue;
        return nullptr;
      }
      all.push_back(std::move(c));
    }
    why = Why::Ok;
    return std::make_unique<WinWire>(std::move(all), p.line);
  }
  void watch() override {
    for (const GUID& g : {hidGuid(), kComPorts}) {
      CM_NOTIFY_FILTER f{};
      f.cbSize = sizeof f;
      f.FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE;
      f.u.DeviceInterface.ClassGuid = g;
      HCMNOTIFICATION n = nullptr;
      if (CM_Register_Notification(&f, this, [](HCMNOTIFICATION, PVOID me, CM_NOTIFY_ACTION a, PCM_NOTIFY_EVENT_DATA, DWORD) -> DWORD {
            if ((a == CM_NOTIFY_ACTION_DEVICEINTERFACEARRIVAL || a == CM_NOTIFY_ACTION_DEVICEINTERFACEREMOVAL) && ((WinDecks*)me)->changed) ((WinDecks*)me)->changed();
            return ERROR_SUCCESS;
          }, &n) == CR_SUCCESS) fNotes.push_back(n);
    }
  }

 private:
  static std::wstring wide(const std::string& s) {
    std::wstring w((size_t)std::max(0, MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0)), 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), (int)w.size());
    return w;
  }
  static bool known(const std::wstring& path, Port& p) {
    const std::wstring up = upper(path);
    p.vendor = idIn(up, L"VID_", L"VID&");
    p.product = idIn(up, L"PID_", L"PID&");
    p.path = utf8Of(path.c_str());
    return modelOf(p.vendor, p.product) != nullptr;
  }
  static bool line(Channel& c, int baud) {
    DCB d{};
    d.DCBlength = sizeof d;
    if (!GetCommState(c.h, &d)) return false;
    d.BaudRate = (DWORD)baud;
    d.ByteSize = 8;
    d.Parity = NOPARITY;
    d.StopBits = ONESTOPBIT;
    d.fBinary = TRUE;
    d.fOutxCtsFlow = d.fOutxDsrFlow = d.fDsrSensitivity = d.fOutX = d.fInX = d.fNull = d.fAbortOnError = FALSE;
    d.fDtrControl = DTR_CONTROL_ENABLE;
    d.fRtsControl = RTS_CONTROL_ENABLE;
    if (!SetCommState(c.h, &d)) return false;
    COMMTIMEOUTS t{MAXDWORD, MAXDWORD, MAXDWORD - 1, 0, 0};  // a read ends with the first bytes that come
    SetCommTimeouts(c.h, &t);
    PurgeComm(c.h, PURGE_RXCLEAR | PURGE_TXCLEAR);
    c.buf.resize(4096);
    return true;
  }
  std::vector<HCMNOTIFICATION> fNotes;
};
}  // namespace

std::unique_ptr<DeckSystem> makeDeckSystem() { return std::make_unique<WinDecks>(); }

}  // namespace fn::decks
