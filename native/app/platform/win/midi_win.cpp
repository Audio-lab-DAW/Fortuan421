// Fortuan Native (task NUI stage 12): Windows MIDI (WinMM) for ctl::MidiSystem. WinMM calls back on its own thread;
// messages go into a small queue and a message-only window on the UI thread drains it at once (PostMessage), so the app
// handles them on the UI thread. Hot-plug: RegisterDeviceNotification on that window; a device change rescans after
// 0.4 s (WinMM's list lags the notification). Ports are named by their WinMM name ("#2" for a second one).
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dbt.h>
#include <mmsystem.h>

#include <map>
#include <memory>
#include <mutex>
#include <vector>

#include "ctl/midi.h"

#pragma comment(lib, "winmm.lib")

namespace fn::ctl {
namespace {

constexpr UINT kDrain = WM_APP + 41;
constexpr UINT_PTR kRescan = 41;

std::string narrow(const wchar_t* w) {
  char b[256];
  const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, b, sizeof b, nullptr, nullptr);
  return n > 0 ? std::string(b) : std::string();
}

class WinMidi;

struct InCtx {
  WinMidi* sys;
  std::string id;
  HMIDIIN h = nullptr;
  MIDIHDR hdr{};
  std::vector<char> buf = std::vector<char>(1024);
};

class WinMidi : public MidiSystem {
 public:
  WinMidi() {
    WNDCLASSW wc{};
    wc.lpfnWndProc = &WinMidi::proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"FortuanMidiSink";
    RegisterClassW(&wc);
    fWnd = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, wc.hInstance, nullptr);
    SetWindowLongPtrW(fWnd, GWLP_USERDATA, (LONG_PTR)this);
    DEV_BROADCAST_DEVICEINTERFACE_W f{};
    f.dbcc_size = sizeof f;
    f.dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
    fNotify = RegisterDeviceNotificationW(fWnd, &f, DEVICE_NOTIFY_WINDOW_HANDLE | DEVICE_NOTIFY_ALL_INTERFACE_CLASSES);
  }
  ~WinMidi() override {
    for (auto& [id, c] : fIn) stopIn(*c);
    for (auto& [id, h] : fOut) midiOutClose(h);
    if (fNotify) UnregisterDeviceNotification(fNotify);
    SetWindowLongPtrW(fWnd, GWLP_USERDATA, 0);
    DestroyWindow(fWnd);
  }
  std::string name() const override { return "Windows MIDI"; }

  std::vector<MidiPort> ports() override {
    std::vector<MidiPort> r;
    std::map<std::string, int> seen;
    auto nameOf = [&](std::string n, bool input) {
      const std::string k = (input ? "i" : "o") + n;
      const int c = ++seen[k];
      return c > 1 ? n + " #" + std::to_string(c) : n;
    };
    for (UINT i = 0, n = midiInGetNumDevs(); i < n; i++) {
      MIDIINCAPSW caps{};
      if (midiInGetDevCapsW(i, &caps, sizeof caps) != MMSYSERR_NOERROR) continue;
      MidiPort p;
      p.name = nameOf(narrow(caps.szPname), true);
      p.id = "in:" + p.name;
      p.input = true;
      r.push_back(p);
    }
    for (UINT i = 0, n = midiOutGetNumDevs(); i < n; i++) {
      MIDIOUTCAPSW caps{};
      if (midiOutGetDevCapsW(i, &caps, sizeof caps) != MMSYSERR_NOERROR) continue;
      if (caps.wTechnology == MOD_SWSYNTH) continue;  // the Microsoft GS Wavetable Synth is not a controller
      MidiPort p;
      p.name = nameOf(narrow(caps.szPname), false);
      p.id = "out:" + p.name;
      p.input = false;
      r.push_back(p);
    }
    return r;
  }

  bool open(const std::string& id) override {
    const bool input = id.rfind("in:", 0) == 0;
    const int idx = indexOf(id);
    if (idx < 0) return false;
    if (!input) {
      std::lock_guard<std::mutex> g(fOutM);  // the clock sender thread sends too
      if (fOut.count(id)) return true;
      HMIDIOUT h = nullptr;
      if (midiOutOpen(&h, (UINT)idx, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) return false;
      fOut[id] = h;
      return true;
    }
    if (fIn.count(id)) return true;
    auto c = std::make_unique<InCtx>();
    c->sys = this;
    c->id = id;
    if (midiInOpen(&c->h, (UINT)idx, (DWORD_PTR)&WinMidi::inProc, (DWORD_PTR)c.get(), CALLBACK_FUNCTION) != MMSYSERR_NOERROR)
      return false;
    c->hdr.lpData = c->buf.data();
    c->hdr.dwBufferLength = (DWORD)c->buf.size();
    midiInPrepareHeader(c->h, &c->hdr, sizeof c->hdr);
    midiInAddBuffer(c->h, &c->hdr, sizeof c->hdr);
    midiInStart(c->h);
    fIn[id] = std::move(c);
    return true;
  }
  void close(const std::string& id) override {
    auto i = fIn.find(id);
    if (i != fIn.end()) { stopIn(*i->second); fIn.erase(i); }
    std::lock_guard<std::mutex> g(fOutM);
    auto o = fOut.find(id);
    if (o != fOut.end()) { midiOutClose(o->second); fOut.erase(o); }
  }
  bool send(const std::string& outId, const uint8_t* b, size_t n) override {
    std::lock_guard<std::mutex> g(fOutM);
    auto it = fOut.find(outId);
    if (it == fOut.end() || !n) return false;
    if (b[0] != 0xF0) {
      DWORD m = b[0] | (n > 1 ? b[1] << 8 : 0) | (n > 2 ? b[2] << 16 : 0);
      return midiOutShortMsg(it->second, m) == MMSYSERR_NOERROR;
    }
    std::vector<char> data(b, b + n);
    MIDIHDR h{};
    h.lpData = data.data();
    h.dwBufferLength = (DWORD)n;
    if (midiOutPrepareHeader(it->second, &h, sizeof h) != MMSYSERR_NOERROR) return false;
    const bool ok = midiOutLongMsg(it->second, &h, sizeof h) == MMSYSERR_NOERROR;
    for (int i = 0; ok && !(h.dwFlags & MHDR_DONE) && i < 200; i++) Sleep(0);  // a display line takes well under 1 ms on USB
    midiOutUnprepareHeader(it->second, &h, sizeof h);
    return ok;
  }

 private:
  int indexOf(const std::string& id) {
    auto ps = ports();
    const bool input = id.rfind("in:", 0) == 0;
    int k = 0;
    for (auto& p : ps) {
      if (p.input != input) continue;
      if (p.id == id) return k;
      k++;
    }
    return -1;
  }
  void stopIn(InCtx& c) {
    midiInStop(c.h);
    midiInReset(c.h);
    midiInUnprepareHeader(c.h, &c.hdr, sizeof c.hdr);
    midiInClose(c.h);
  }
  void queue(const std::string& id, std::vector<uint8_t> b) {
    {
      std::lock_guard<std::mutex> g(fQm);
      fQ.push_back({id, std::move(b), midiNowNs()});
    }
    PostMessageW(fWnd, kDrain, 0, 0);
  }
  void drain() {
    std::vector<Msg> q;
    {
      std::lock_guard<std::mutex> g(fQm);
      q.swap(fQ);
    }
    for (auto& [id, b, at] : q) {
      if (!fIn.count(id)) continue;
      MidiEventTime when(at);
      if (isSyncMessage(b.data(), b.size())) {
        if (onSync) onSync(id, b.data(), b.size());
      } else if (onMessage) {
        onMessage(id, b.data(), b.size());
      }
    }
  }
  static void CALLBACK inProc(HMIDIIN h, UINT msg, DWORD_PTR inst, DWORD_PTR p1, DWORD_PTR) {
    auto* c = (InCtx*)inst;
    if (msg == MIM_DATA) {
      const uint8_t s = p1 & 0xFF;
      if (s >= 0xF8) {  // real time: only clock / start / continue / stop are used (onSync)
        if (s == 0xF8 || s == 0xFA || s == 0xFB || s == 0xFC) c->sys->queue(c->id, {s});
        return;
      }
      if (s == 0xF1 || s == 0xF3) { c->sys->queue(c->id, {s, uint8_t((p1 >> 8) & 0x7F)}); return; }
      c->sys->queue(c->id, {s, uint8_t((p1 >> 8) & 0x7F), uint8_t((p1 >> 16) & 0x7F)});  // the hub reads only the bytes a message has
    } else if (msg == MIM_LONGDATA) {
      auto* hd = (MIDIHDR*)p1;
      if (hd->dwBytesRecorded) c->sys->queue(c->id, std::vector<uint8_t>(hd->lpData, hd->lpData + hd->dwBytesRecorded));
      if (hd->dwBytesRecorded) midiInAddBuffer(h, hd, sizeof *hd);  // 0 bytes = the input is being reset
    }
  }
  static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    auto* s = (WinMidi*)GetWindowLongPtrW(w, GWLP_USERDATA);
    if (s && m == kDrain) { s->drain(); return 0; }
    if (s && m == WM_DEVICECHANGE && (wp == DBT_DEVICEARRIVAL || wp == DBT_DEVICEREMOVECOMPLETE)) {
      SetTimer(w, kRescan, 400, nullptr);
      return TRUE;
    }
    if (s && m == WM_TIMER && wp == kRescan) {
      KillTimer(w, kRescan);
      if (s->onPortsChanged) s->onPortsChanged();
      return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
  }

  HWND fWnd = nullptr;
  HDEVNOTIFY fNotify = nullptr;
  std::map<std::string, std::unique_ptr<InCtx>> fIn;
  std::map<std::string, HMIDIOUT> fOut;
  std::mutex fOutM;
  std::mutex fQm;
  struct Msg { std::string id; std::vector<uint8_t> b; int64_t at; };
  std::vector<Msg> fQ;
};

}  // namespace

std::unique_ptr<MidiSystem> makePlatformMidi() { return std::make_unique<WinMidi>(); }

}  // namespace fn::ctl
